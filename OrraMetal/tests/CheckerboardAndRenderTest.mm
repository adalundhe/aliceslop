// Live Metal GPU verification & 4K Apple Silicon benchmark for Wave 8:
// - 45-deg Rotated Checkerboard 2x MSAA (Memoryless) + YCoCg 3x3 TAA (>40 dB PSNR)
// - Moving occluder disocclusion + Structure-Tensor 4-diagonal fallback (zero ghosting)
// - PID-smoothed predictive DRS controller (18 ms spike -> downscale, 8 ms -> 1.0x recovery)
// - Decoupled native-4K UI quads verified pixel-exact sharp at 3840x2160 under 0.70x DRS
// - Half-res Stochastic Hi-Z SSR + On-Chip 64B TBDR K-Buffer Hair OIT + 4K Resolve (<4 ms)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "SharedFacets.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace engine::render::taa;

constexpr uint32_t kDisplayW = 3840u;
constexpr uint32_t kDisplayH = 2160u;
constexpr float kNearCm = 2.0f;
constexpr float kFarCm = 100000.0f;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file " + path );
	std::string text{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
	return text;
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string preprocessShaderWithHeader( const std::string& headerPath, const std::string& shaderPath ) {
	const std::string header = stripPragmaOnce( readTextFile( headerPath ) );
	std::string body = render_test::reflectedSource(
		shaderPath, stripPragmaOnce( readTextFile( shaderPath ) ),
		[]( const auto& path ) { return stripPragmaOnce( readTextFile( path ) ); } );
	const std::string inc1 = "#include \"CheckerboardTAA.h\"";
	const std::string inc2 = "#include \"Engine/Render/TAA/CheckerboardTAA.h\"";
	size_t pos = body.find( inc2 );
	if ( pos != std::string::npos ) {
		body.replace( pos, inc2.size(), header );
	} else if ( ( pos = body.find( inc1 ) ) != std::string::npos ) {
		body.replace( pos, inc1.size(), header );
	} else {
		body = header + "\n" + body;
	}
	return body;
}

id<MTLLibrary> compileMetalSource( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	NSError* err = nil;
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	return lib;
}

simd_float4x4 makeIdentity() {
	return matrix_identity_float4x4;
}

simd_float4x4 makeTranslation( float x, float y, float z ) {
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[3] = simd_float4{ x, y, z, 1.0f };
	return m;
}

// Reversed-Z camera matching OrraMetal/Runtime.mm (Z-up, +X forward).
simd_float4x4 makeLookAtReversedZ( simd_float3 eye, simd_float3 target, float focalScale, float aspect,
								   float nearCm, float farCm, simd_float4x4* outView = nullptr ) {
	const simd_float3 f = simd_normalize( target - eye );
	const simd_float3 up =
		std::abs( f.z ) > 0.9999f ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
	const simd_float3 r = simd_normalize( simd_cross( up, f ) );
	const simd_float3 u = simd_cross( f, r );
	const simd_float4x4 view = simd_transpose(
		simd_matrix( simd_make_float4( r, -simd_dot( r, eye ) ), simd_make_float4( u, -simd_dot( u, eye ) ),
					 simd_make_float4( f, -simd_dot( f, eye ) ), simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f } ) );
	if ( outView ) {
		*outView = view;
	}
	const float q = -nearCm / ( farCm - nearCm );
	const simd_float4x4 proj = simd_matrix(
		simd_float4{ focalScale, 0.0f, 0.0f, 0.0f }, simd_float4{ 0.0f, focalScale * aspect, 0.0f, 0.0f },
		simd_float4{ 0.0f, 0.0f, q, 1.0f }, simd_float4{ 0.0f, 0.0f, -farCm * q, 0.0f } );
	return simd_mul( proj, view );
}

void extractFrustumPlanesReversedZ( simd_float4x4 vp, Float4 outPlanes[6] ) {
	auto row = [&]( int r ) {
		return simd_float4{ vp.columns[0][r], vp.columns[1][r], vp.columns[2][r], vp.columns[3][r] };
	};
	const simd_float4 r0 = row( 0 );
	const simd_float4 r1 = row( 1 );
	const simd_float4 r2 = row( 2 );
	const simd_float4 r3 = row( 3 );
	const simd_float4 raw[6] = {
		r3 + r0, // Left
		r3 - r0, // Right
		r3 + r1, // Bottom
		r3 - r1, // Top
		r2,		 // Far (z >= 0)
		r3 - r2, // Near (w - z >= 0)
	};
	for ( int i = 0; i < 6; ++i ) {
		const float len = std::max( simd_length( raw[i].xyz ), 1e-6f );
		outPlanes[i] = raw[i] / len;
	}
}

// Exact IEEE-754 unpack for MTLPixelFormatRG11B10Float (11R, 11G, 10B unsigned floats).
float unpackFloat11( uint32_t bits ) {
	const uint32_t exp = ( bits >> 6u ) & 0x1fu;
	const uint32_t mant = bits & 0x3fu;
	if ( exp == 0u ) {
		return std::ldexp( static_cast<float>( mant ), -20 );
	}
	if ( exp == 31u ) {
		return 0.0f;
	}
	return std::ldexp( 1.0f + static_cast<float>( mant ) / 64.0f, static_cast<int>( exp ) - 15 );
}

float unpackFloat10( uint32_t bits ) {
	const uint32_t exp = ( bits >> 5u ) & 0x1fu;
	const uint32_t mant = bits & 0x1fu;
	if ( exp == 0u ) {
		return std::ldexp( static_cast<float>( mant ), -19 );
	}
	if ( exp == 31u ) {
		return 0.0f;
	}
	return std::ldexp( 1.0f + static_cast<float>( mant ) / 32.0f, static_cast<int>( exp ) - 15 );
}

simd_float3 unpackRG11B10F( uint32_t packed ) {
	return simd_float3{ unpackFloat11( packed & 0x7ffu ), unpackFloat11( ( packed >> 11u ) & 0x7ffu ),
						unpackFloat10( ( packed >> 22u ) & 0x3ffu ) };
}

// Blits a private 2D texture into a shared buffer for CPU verification.
id<MTLBuffer> readbackTextureToBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
									   uint32_t bytesPerPixel ) {
	const NSUInteger bpr = tex.width * bytesPerPixel;
	const NSUInteger totalBytes = bpr * tex.height;
	id<MTLBuffer> staging = [gpu newBufferWithLength:totalBytes options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed to allocate readback staging buffer" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( tex.width, tex.height, 1u )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:bpr
		destinationBytesPerImage:totalBytes];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Readback blit failed", cmd.error );
	return staging;
}

// Use the actual stage interfaces so dropping one qualifier breaks the test.
// The previous clip coordinate deliberately stays at the pixel centre for
// motion vectors. It doubles as the unprotected control here.
void testSurfaceCoverage( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const std::string& base ) {
	auto declaration = [&]( const std::string& file, const std::string& name ) {
		const auto src = readTextFile( base + "/Game/" + file );
		const auto start = src.find( "struct " + name + " {" );
		const auto end = src.find( "};", start );
		need( end != std::string::npos, "Missing shader interface " + name );
		return src.substr( start, end + 2 - start ) + "\n";
	};
	// Exercise the same texture gradients as material(), including its selection
	// of the raster site. Testing a second copy would miss a wiring regression.
	const auto shader = readTextFile( base + "/Game/Characters/Nell/Glass.metal" );
	const auto first = shader.find( "const float2 planX=" );
	const auto last = shader.find( ";", first );
	need( last != std::string::npos, "Missing projected paving gradients" );
	const auto gradients = shader.substr( first, last + 1 - first );
	const auto src = std::string( "#include <metal_stdlib>\nusing namespace metal;\n" ) +
					 declaration( "Characters/Nell/Glass.metal", "Out" ) +
					 declaration( "Characters/Nell/Glass.metal", "Varying" ) +
					 declaration( "Physics/Particles.metal", "SolidVarying" ) + R"metal(
float4 point(uint id) {
    // A sliver less than one pixel high, crossing several pixel centres.
    float2 p = id == 0 ? float2(0,0) : id == 1 ? float2(60,15) : float2(0,.75);
    return float4(p*float2(2.f/64,-2.f/16)+float2(-1,1),.5,1);
}
vertex Out surfaceProbe(uint id [[vertex_id]]) {
    Out a={};
    a.retained[0]=1.f;
    float t=float(id==2);
    a.clip=point(id);
    a.prev=t;
    a.world=t; a.bindCm=t; a.n=t; a.c=t; a.uv=t; a.planeCm=t;
    a.restNormal=half(t); a.filmSite=half(t); a.section=half(t);
    a.exposure=half(t); a.stress=half(t); a.creases=half(t); a.oil=half(t); a.ashCm=t;
    return a;
}
vertex SolidVarying solidProbe(uint id [[vertex_id]]) {
    SolidVarying a={};
    float t=float(id==2);
    a.clip=point(id);
    a.prior=t;
    a.p=t; a.normal=t; a.local=t; a.tint=t;
    return a;
}
bool outside(float t) { return !(t >= -.002f && t <= 1.002f); }
fragment float4 surfaceCheck(Varying a [[stage_in]]) {
    bool bad=outside(a.world.x)||outside(a.bindCm.x)||outside(a.n.x)||outside(a.c.x)||
        outside(a.uv.x)||outside(a.restNormal.x)||outside(a.filmSite.x)||outside(a.section.x)||
        outside(a.exposure.x)||outside(a.stress.x)||outside(a.creases.x)||outside(a.oil)||outside(a.ashCm);
    )metal" + gradients +
					 R"metal(
    // Here t=(y-.25*x)/.75. The pitch of a pixel stays fixed even when
    // the covered sample moves between neighbouring pixels on the sliver.
    bool pitch=any(abs(planX+1.f/3.f)>.004f)||any(abs(planY-4.f/3.f)>.004f);
    return float4(bad||pitch,outside(a.prev.x),abs(a.c.x-a.prev.x),1);
}
fragment float4 solidCheck(SolidVarying a [[stage_in]]) {
    bool bad=outside(a.p.x)||outside(a.normal.x)||outside(a.local.x)||outside(a.tint.x);
    return float4(bad,outside(a.prior.x),abs(a.tint.x-a.prior.x),1);
}
)metal";
	auto lib = compileMetalSource( gpu, src, "MSAA surface probe" );
	for ( bool solid : { false, true } ) {
		for ( unsigned samples : { 1u, 2u, 4u, 8u } ) {
			if ( samples == 8 && ![gpu supportsTextureSampleCount:samples] )
				continue;
			auto desc = [MTLRenderPipelineDescriptor new];
			desc.vertexFunction = [lib newFunctionWithName:solid ? @"solidProbe" : @"surfaceProbe"];
			desc.fragmentFunction = [lib newFunctionWithName:solid ? @"solidCheck" : @"surfaceCheck"];
			desc.rasterSampleCount = samples;
			desc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
			NSError* error = nil;
			auto pipe = [gpu newRenderPipelineStateWithDescriptor:desc error:&error];
			need( pipe != nil, "MSAA probe pipeline", error );
			auto tex = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																		  width:64
																		 height:16
																	  mipmapped:NO];
			tex.usage = MTLTextureUsageRenderTarget;
			tex.storageMode = MTLStorageModePrivate;
			auto result = [gpu newTextureWithDescriptor:tex];
			auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
			auto target = pass.colorAttachments[0];
			target.loadAction = MTLLoadActionClear;
			target.clearColor = MTLClearColorMake( 0, 0, 0, 0 );
			target.storeAction = MTLStoreActionStore;
			target.texture = result;
			if ( samples > 1 ) {
				tex.textureType = MTLTextureType2DMultisample;
				tex.sampleCount = samples;
				target.texture = [gpu newTextureWithDescriptor:tex];
				target.resolveTexture = result;
				target.storeAction = MTLStoreActionMultisampleResolve;
			}
			auto cmd = [queue commandBuffer];
			auto enc = [cmd renderCommandEncoderWithDescriptor:pass];
			[enc setRenderPipelineState:pipe];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "MSAA probe", cmd.error );
			auto buf = readbackTextureToBuffer( gpu, queue, result, 4 );
			auto pixels = static_cast<const uint8_t*>( buf.contents );
			unsigned bad = 0, control = 0, changed = 0, covered = 0;
			for ( int i = 0; i < 64 * 16 * 4; i += 4 ) {
				bad += pixels[i] != 0;
				control += pixels[i + 1] != 0;
				changed += pixels[i + 2] != 0;
				covered += pixels[i + 3] != 0;
			}
			std::printf( "%s %ux: %u covered, %u centre violations, %u material violations\n",
						 solid ? "solid" : "surface", samples, covered, control, bad );
			need( covered && ( samples == 1 ? !control && !changed : control > 0 ), "Invalid MSAA control" );
			need( !bad, "Material extrapolation or unstable projected paving gradients" );
		}
	}
}

// A narrow triangle covers the active diagonal sample but misses y + 0.5.
// The motion attachment preserves raw vertex alpha before temporal resolve.
void testCheckerboardCoverage( id<MTLDevice> gpu, id<MTLCommandQueue> queue, CheckerboardRenderer& renderer ) {
	auto cb = renderer.makeFrameUniforms( false );
	CbDrawUniforms draw{};
	draw.model = draw.prevModel = draw.viewProj = draw.prevViewProj = makeIdentity();
	auto vertex = [&]( float x, float y, float alpha ) {
		CbVertexIn v{};
		v.posMat = { 2 * x / cb.cbW - 1, 1 - 2 * y / cb.cbH, .5f, 0 };
		v.normRough = { 0, 0, 1, 1 };
		v.albedoAlpha = { 1, 1, 1, alpha };
		return v;
	};
	const CbVertexIn verts[] = { vertex( 0, 0, 0 ), vertex( 32, 0, 0 ), vertex( 0, .375f, 1 ),
								 vertex( 0, 2, 0 ), vertex( 32, 2, 0 ), vertex( 0, 1.625f, 1 ) };
	auto buf = [gpu newBufferWithBytes:verts length:sizeof( verts ) options:MTLResourceStorageModeShared];
	auto cmd = [queue commandBuffer];
	renderer.encodeCheckerboardPass( cmd, cb, draw, buf, 6 );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Checkerboard coverage", cmd.error );
	auto motion = renderer.checkerboardMotion();
	auto result = readbackTextureToBuffer( gpu, queue, motion, 8 );
	auto values = static_cast<const __fp16*>( result.contents );
	for ( unsigned y : { 0u, 1u } ) {
		const float alpha = values[4 * ( y * motion.width + 1 ) + 3];
		std::printf( "Checkerboard sample %u alpha %f\n", y, alpha );
		need( std::abs( alpha - 2.f / 3 ) < .002f, "Checkerboard missed the covered sample" );
	}
}

void pushQuad( std::vector<CbVertexIn>& verts, simd_float3 p00, simd_float3 p10, simd_float3 p11,
			   simd_float3 p01, simd_float3 n, simd_float4 albedoAlpha, float rough, float wet,
			   float reactive ) {
	auto makeV = [&]( simd_float3 p, simd_float2 uv ) {
		CbVertexIn v{};
		v.posMat = simd_make_float4( p, 0.0f );
		v.normRough = simd_make_float4( n, rough );
		v.albedoAlpha = albedoAlpha;
		v.uvAux = simd_float4{ uv.x, uv.y, wet, reactive };
		return v;
	};
	const CbVertexIn v00 = makeV( p00, simd_float2{ 0.0f, 1.0f } );
	const CbVertexIn v10 = makeV( p10, simd_float2{ 1.0f, 1.0f } );
	const CbVertexIn v11 = makeV( p11, simd_float2{ 1.0f, 0.0f } );
	const CbVertexIn v01 = makeV( p01, simd_float2{ 0.0f, 0.0f } );
	verts.push_back( v00 );
	verts.push_back( v10 );
	verts.push_back( v11 );
	verts.push_back( v00 );
	verts.push_back( v11 );
	verts.push_back( v01 );
}

// ============================================================================
// TEST 1: 45-deg Rotated Checkerboard 2x MSAA + YCoCg 3x3 TAA > 40 dB PSNR
// ============================================================================
void testCheckerboardPSNR( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> cbLib,
						   CheckerboardRenderer& renderer ) {
	// Verify storage modes & formats mandated for Apple Silicon TBDR bandwidth savings.
	need( renderer.checkerboardColorMSAA().storageMode == MTLStorageModeMemoryless,
		  "2x MSAA checkerboard color attachment must be MTLStorageModeMemoryless" );
	need( renderer.checkerboardColorMSAA().sampleCount == 2u, "Checkerboard attachment must be 2x MSAA" );
	need( renderer.checkerboardColorMSAA().width == kDisplayW / 2u &&
			  renderer.checkerboardColorMSAA().height == kDisplayH,
		  "Checkerboard buffer must be half-width (W/2 x H)" );
	need( renderer.currentResolvedColor().storageMode == MTLStorageModePrivate,
		  "Resolved history target must be MTLStorageModePrivate" );
	need( renderer.currentResolvedColor().pixelFormat == MTLPixelFormatRG11B10Float,
		  "Resolved history target must be MTLPixelFormatRG11B10Float" );

	// Build native 4K ground-truth pipeline sharing exact cbVertex + cbShadeSurface.
	NSError* err = nil;
	MTLRenderPipelineDescriptor* gtDesc = [MTLRenderPipelineDescriptor new];
	gtDesc.vertexFunction = [cbLib newFunctionWithName:@"cbVertex"];
	gtDesc.fragmentFunction = [cbLib newFunctionWithName:@"cbNativeGroundTruthFragment"];
	gtDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRG11B10Float;
	gtDesc.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	id<MTLRenderPipelineState> gtPipe = [gpu newRenderPipelineStateWithDescriptor:gtDesc error:&err];
	need( gtPipe != nil, "Failed to create native 4K ground truth pipeline", err );

	MTLDepthStencilDescriptor* dsDesc = [MTLDepthStencilDescriptor new];
	dsDesc.depthCompareFunction = MTLCompareFunctionGreaterEqual;
	dsDesc.depthWriteEnabled = YES;
	id<MTLDepthStencilState> dsState = [gpu newDepthStencilStateWithDescriptor:dsDesc];

	MTLTextureDescriptor* gtColorDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG11B10Float
														   width:kDisplayW
														  height:kDisplayH
													   mipmapped:NO];
	gtColorDesc.storageMode = MTLStorageModePrivate;
	gtColorDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	id<MTLTexture> gtColor = [gpu newTextureWithDescriptor:gtColorDesc];

	MTLTextureDescriptor* gtDepthDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
														   width:kDisplayW
														  height:kDisplayH
													   mipmapped:NO];
	gtDepthDesc.storageMode = MTLStorageModeMemoryless;
	gtDepthDesc.usage = MTLTextureUsageRenderTarget;
	id<MTLTexture> gtDepth = [gpu newTextureWithDescriptor:gtDepthDesc];

	// Build 4K test geometry: full-frame high-frequency vertical + 45-deg diagonal
	// checkerboard backdrop + vertical columns + 45-deg diagonal diamond geometry.
	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const simd_float3 target{ 500.0f, 0.0f, 150.0f };
	const float focal = 1.25f;
	const float aspect = static_cast<float>( kDisplayW ) / static_cast<float>( kDisplayH );
	const simd_float4x4 vp = makeLookAtReversedZ( eye, target, focal, aspect, kNearCm, kFarCm );

	std::vector<CbVertexIn> verts;
	// Full-frame high-frequency vertical + diagonal backdrop at x = 500 cm.
	const float halfW = 500.0f / focal * 1.1f;
	const float halfH = 500.0f / ( focal * aspect ) * 1.1f;
	pushQuad( verts, simd_float3{ 500.0f, -halfW, 150.0f - halfH },
			  simd_float3{ 500.0f, halfW, 150.0f - halfH }, simd_float3{ 500.0f, halfW, 150.0f + halfH },
			  simd_float3{ 500.0f, -halfW, 150.0f + halfH }, simd_float3{ -1.0f, 0.0f, 0.0f },
			  simd_float4{ 0.78f, 0.80f, 0.84f, 1.0f }, 0.45f, 0.0f, 0.0f );

	// Vertical architectural pillars at x = 320 cm.
	for ( float cy : { -140.0f, 140.0f } ) {
		pushQuad( verts, simd_float3{ 320.0f, cy - 22.0f, 40.0f }, simd_float3{ 320.0f, cy + 22.0f, 40.0f },
				  simd_float3{ 320.0f, cy + 22.0f, 260.0f }, simd_float3{ 320.0f, cy - 22.0f, 260.0f },
				  simd_float3{ -1.0f, 0.0f, 0.0f }, simd_float4{ 0.65f, 0.60f, 0.52f, 1.0f }, 0.35f, 0.1f,
				  0.0f );
	}

	// 45-degree rotated diamond geometry at x = 260 cm.
	const float diagR = 55.0f;
	pushQuad( verts, simd_float3{ 260.0f, 0.0f, 150.0f - diagR }, simd_float3{ 260.0f, diagR, 150.0f },
			  simd_float3{ 260.0f, 0.0f, 150.0f + diagR }, simd_float3{ 260.0f, -diagR, 150.0f },
			  simd_float3{ -1.0f, 0.0f, 0.0f }, simd_float4{ 0.86f, 0.74f, 0.56f, 1.0f }, 0.28f, 0.2f, 0.0f );

	id<MTLBuffer> vbuf = [gpu newBufferWithBytes:verts.data()
										  length:verts.size() * sizeof( CbVertexIn )
										 options:MTLResourceStorageModeShared];

	CbDrawUniforms draw{};
	draw.model = makeIdentity();
	draw.prevModel = makeIdentity();
	draw.viewProj = vp;
	draw.prevViewProj = vp;
	draw.cameraPos = simd_make_float4( eye, 0.0f );
	draw.lightDirIntensity = simd_float4{ -0.6f, 0.35f, 0.71f, 0.85f };
	draw.lightColorAmbient = simd_float4{ 1.0f, 0.96f, 0.90f, 0.25f };
	draw.flags =
		simd_float4{ 1.0f, 0.0f, 24.0f, 0.0f }; // patternMode=1 (high-freq vertical + diagonal + checker)

	// 1. Render Native 4K Ground Truth
	{
		CheckerboardUniforms gtCb = renderer.makeFrameUniforms( false );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		MTLRenderPassDescriptor* pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.colorAttachments[0].texture = gtColor;
		pass.colorAttachments[0].loadAction = MTLLoadActionClear;
		pass.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 );
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		pass.depthAttachment.texture = gtDepth;
		pass.depthAttachment.loadAction = MTLLoadActionClear;
		pass.depthAttachment.clearDepth = 0.0;
		pass.depthAttachment.storeAction = MTLStoreActionDontCare;

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
		[enc setRenderPipelineState:gtPipe];
		[enc setDepthStencilState:dsState];
		[enc setVertexBuffer:vbuf offset:0 atIndex:0];
		[enc setVertexBytes:&draw length:sizeof( draw ) atIndex:1];
		[enc setVertexBytes:&gtCb length:sizeof( gtCb ) atIndex:2];
		[enc setFragmentBytes:&draw length:sizeof( draw ) atIndex:1];
		[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:verts.size()];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Ground truth 4K render failed", cmd.error );
	}

	// 2. Render 2 Checkerboard Frames (Parity 0 -> black squares, Parity 1 -> white squares)
	renderer.drs().reset( 1.0f );
	for ( uint32_t frame = 0u; frame < 2u; ++frame ) {
		CheckerboardUniforms cb = renderer.makeFrameUniforms( frame > 0u );
		need( cb.frameParity == ( frame & 1u ), "Checkerboard frame parity must alternate 0/1" );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeCheckerboardPass( cmd, cb, draw, vbuf, static_cast<uint32_t>( verts.size() ) );
		renderer.encodeResolveAndUpscale( cmd, cb );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Checkerboard frame failed", cmd.error );
		if ( frame == 0u ) {
			renderer.advanceFrame();
		}
	}

	// 3. Compute exact full-4K PSNR vs Native 4K Ground Truth
	id<MTLBuffer> gtBuf = readbackTextureToBuffer( gpu, queue, gtColor, 4u );
	id<MTLBuffer> cbBuf = readbackTextureToBuffer( gpu, queue, renderer.currentResolvedColor(), 4u );

	const auto* gtPixels = static_cast<const uint32_t*>( gtBuf.contents );
	const auto* cbPixels = static_cast<const uint32_t*>( cbBuf.contents );
	const size_t pixelCount = static_cast<size_t>( kDisplayW ) * kDisplayH;

	double sumSqErr = 0.0;
	double maxVal = 0.0;
	for ( size_t i = 0u; i < pixelCount; ++i ) {
		const simd_float3 a = unpackRG11B10F( gtPixels[i] );
		const simd_float3 b = unpackRG11B10F( cbPixels[i] );
		const simd_float3 d = a - b;
		sumSqErr += static_cast<double>( d.x ) * d.x + static_cast<double>( d.y ) * d.y +
					static_cast<double>( d.z ) * d.z;
		maxVal = std::max(
			{ maxVal, static_cast<double>( a.x ), static_cast<double>( a.y ), static_cast<double>( a.z ) } );
	}
	const double mse = sumSqErr / ( static_cast<double>( pixelCount ) * 3.0 );
	const double peak = std::max( maxVal, 1.0 );
	const double psnr = ( mse > 1e-12 ) ? ( 10.0 * std::log10( ( peak * peak ) / mse ) ) : 99.0;

	std::printf( "[Wave8 Test 1] 4K Rotated Checkerboard 2-Frame PSNR: %.2f dB (MSE %.6g, peak %.3f)\n", psnr,
				 mse, peak );
	need( psnr > 40.0, "Checkerboard 4K 2-frame PSNR must exceed 40 dB" );
	renderer.advanceFrame();
}

// ============================================================================
// TEST 2: Moving Occluder Disocclusion + Structure-Tensor 4-Diagonal Fallback
// ============================================================================
void testDisocclusionAndEdges( id<MTLDevice> gpu, id<MTLCommandQueue> queue, CheckerboardRenderer& renderer ) {
	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const simd_float3 target{ 500.0f, 0.0f, 150.0f };
	const float focal = 1.0f;
	const float aspect = static_cast<float>( kDisplayW ) / static_cast<float>( kDisplayH );
	const simd_float4x4 vp = makeLookAtReversedZ( eye, target, focal, aspect, kNearCm, kFarCm );

	// Static background at x = 500 cm spanning exactly NDC [-1, 1] => UV [0, 1].
	const float bgHalfW = 500.0f / focal;
	const float bgHalfH = 500.0f / ( focal * aspect );
	std::vector<CbVertexIn> bgVerts;
	pushQuad( bgVerts, simd_float3{ 500.0f, -bgHalfW, 150.0f - bgHalfH },
			  simd_float3{ 500.0f, bgHalfW, 150.0f - bgHalfH },
			  simd_float3{ 500.0f, bgHalfW, 150.0f + bgHalfH },
			  simd_float3{ 500.0f, -bgHalfW, 150.0f + bgHalfH }, simd_float3{ -1.0f, 0.0f, 0.0f },
			  simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f }, 0.90f, 0.0f, 0.0f );

	// Bright-red moving occluder quad at x = 140 cm (much closer in reversed-Z!).
	// On Frame 0 covers UV.x in [0.30, 0.55], UV.y in [0.15, 0.85].
	// On Frame 1 moves rapidly right by +0.35 in UV.x -> [0.65, 0.90], disoccluding edges!
	const float occHalfW = 140.0f / focal;
	const float occHalfH = 140.0f / ( focal * aspect );
	auto uvToY = [&]( float u ) { return ( u * 2.0f - 1.0f ) * occHalfW; };
	auto uvToZ = [&]( float v ) { return 150.0f + ( 1.0f - v * 2.0f ) * occHalfH; };

	std::vector<CbVertexIn> occVerts;
	pushQuad( occVerts, simd_float3{ 140.0f, uvToY( 0.30f ), uvToZ( 0.85f ) },
			  simd_float3{ 140.0f, uvToY( 0.55f ), uvToZ( 0.85f ) },
			  simd_float3{ 140.0f, uvToY( 0.55f ), uvToZ( 0.15f ) },
			  simd_float3{ 140.0f, uvToY( 0.30f ), uvToZ( 0.15f ) }, simd_float3{ -1.0f, 0.0f, 0.0f },
			  simd_float4{ 1.0f, 0.02f, 0.02f, 1.0f }, 0.85f, 0.0f, 0.0f );

	id<MTLBuffer> bgBuf = [gpu newBufferWithBytes:bgVerts.data()
										   length:bgVerts.size() * sizeof( CbVertexIn )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> occBuf = [gpu newBufferWithBytes:occVerts.data()
											length:occVerts.size() * sizeof( CbVertexIn )
										   options:MTLResourceStorageModeShared];

	CbDrawUniforms bgDraw{};
	bgDraw.model = makeIdentity();
	bgDraw.prevModel = makeIdentity();
	bgDraw.viewProj = vp;
	bgDraw.prevViewProj = vp;
	bgDraw.cameraPos = simd_make_float4( eye, 0.0f );
	bgDraw.lightDirIntensity = simd_float4{ -1.0f, 0.0f, 0.0f, 0.9f };
	bgDraw.lightColorAmbient = simd_float4{ 1.0f, 1.0f, 1.0f, 0.1f };
	bgDraw.flags =
		simd_float4{ 2.0f, 0.0f, 1.0f, 0.0f }; // patternMode=2: sharp vertical + 45-deg diagonal edges

	const float shiftY = uvToY( 0.65f ) - uvToY( 0.30f );
	CbDrawUniforms occDraw = bgDraw;
	occDraw.flags = simd_float4{ 0.0f, 0.0f, 1.0f, 0.0f };

	// Frame 0: occluder covers the vertical + diagonal edges (historyValid = false)
	{
		occDraw.model = makeIdentity();
		occDraw.prevModel = makeIdentity();
		CheckerboardUniforms cb = renderer.makeFrameUniforms( false );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeCheckerboardPassCustom( cmd, cb, [&]( id<MTLRenderCommandEncoder> enc ) {
			[enc setVertexBuffer:bgBuf offset:0 atIndex:0];
			[enc setVertexBytes:&bgDraw length:sizeof( bgDraw ) atIndex:1];
			[enc setFragmentBytes:&bgDraw length:sizeof( bgDraw ) atIndex:1];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:bgVerts.size()];

			[enc setVertexBuffer:occBuf offset:0 atIndex:0];
			[enc setVertexBytes:&occDraw length:sizeof( occDraw ) atIndex:1];
			[enc setFragmentBytes:&occDraw length:sizeof( occDraw ) atIndex:1];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:occVerts.size()];
		} );
		renderer.encodeResolveAndUpscale( cmd, cb );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Disocclusion frame 0 failed", cmd.error );
		renderer.advanceFrame();
	}

	// Frame 1: occluder rapidly slides right, exposing vertical edge (x=1536) and 45-deg diagonal edge!
	{
		occDraw.prevModel = makeIdentity();
		occDraw.model = makeTranslation( 0.0f, shiftY, 0.0f );
		CheckerboardUniforms cb = renderer.makeFrameUniforms( true );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeCheckerboardPassCustom( cmd, cb, [&]( id<MTLRenderCommandEncoder> enc ) {
			[enc setVertexBuffer:bgBuf offset:0 atIndex:0];
			[enc setVertexBytes:&bgDraw length:sizeof( bgDraw ) atIndex:1];
			[enc setFragmentBytes:&bgDraw length:sizeof( bgDraw ) atIndex:1];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:bgVerts.size()];

			[enc setVertexBuffer:occBuf offset:0 atIndex:0];
			[enc setVertexBytes:&occDraw length:sizeof( occDraw ) atIndex:1];
			[enc setFragmentBytes:&occDraw length:sizeof( occDraw ) atIndex:1];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:occVerts.size()];
		} );
		renderer.encodeResolveAndUpscale( cmd, cb );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Disocclusion frame 1 failed", cmd.error );
	}

	id<MTLBuffer> buf = readbackTextureToBuffer( gpu, queue, renderer.currentResolvedColor(), 4u );
	const auto* px = static_cast<const uint32_t*>( buf.contents );
	auto readRgb = [&]( uint32_t x, uint32_t y ) {
		return unpackRG11B10F( px[static_cast<size_t>( y ) * kDisplayW + x] );
	};

	// 1. Zero-ghosting audit across the newly disoccluded region (was red occluder, now neutral greyscale).
	float maxRedGhost = 0.0f;
	for ( uint32_t y = 450u; y <= 1650u; y += 2u ) {
		for ( uint32_t x = 1280u; x <= 1980u; x += 2u ) {
			const simd_float3 c = readRgb( x, y );
			maxRedGhost = std::max( maxRedGhost, std::abs( c.x - c.y ) );
		}
	}

	// 2. Vertical edge sharpness right across x = 1536 (uv.x = 0.40) on BOTH shaded & unshaded rows!
	float minVertContrast = 1e9f;
	for ( uint32_t y : { 600u, 601u } ) {
		const float leftLuma = readRgb( 1534u, y ).y;
		const float rightLuma = readRgb( 1537u, y ).y;
		minVertContrast = std::min( minVertContrast, rightLuma - leftLuma );
	}

	// 3. 45-degree diagonal edge sharpness across uv.x - uv.y = -0.23 at y = 1404 (uv.y = 0.65 => x ~ 1613)!
	float minDiagContrast = 1e9f;
	for ( uint32_t y : { 1404u, 1405u } ) {
		const float uvY = ( static_cast<float>( y ) + 0.5f ) / static_cast<float>( kDisplayH );
		const uint32_t edgeX = static_cast<uint32_t>( ( uvY - 0.23f ) * static_cast<float>( kDisplayW ) );
		const float leftLuma = readRgb( edgeX - 2u, y ).y;
		const float rightLuma = readRgb( edgeX + 2u, y ).y;
		minDiagContrast = std::min( minDiagContrast, rightLuma - leftLuma );
	}

	std::printf( "[Wave8 Test 2] Disocclusion Ghosting & Edges: maxRedGhost=%.5f, vertContrast=%.3f, "
				 "diagContrast=%.3f\n",
				 maxRedGhost, minVertContrast, minDiagContrast );
	need( maxRedGhost < 0.015f, "Moving occluder left red ghosting trail after disocclusion" );
	need( minVertContrast > 0.65f, "Disoccluded vertical edge blurred across boundary" );
	need( minDiagContrast > 0.65f, "Disoccluded 45-deg diagonal edge blurred across boundary" );
	renderer.advanceFrame();
}

// ============================================================================
// TEST 3: PID-Smoothed Predictive DRS Controller (18 ms -> down, 8 ms -> 1.0x)
// ============================================================================
void testDrsSettings( const std::string& base, CheckerboardRenderer& renderer ) {
	constexpr auto path = "Render/TAA/checkerboard_taa_config.json";
	auto read = [&]( const std::string& patch, bool valid = true ) {
		engine::core::ConfigRegistry registry( base );
		if ( !patch.empty() )
			registry.setEngineOverrideJson( path, patch );
		auto result = registry.loadEngine<CheckerboardTaaConfig>( path );
		need( bool( result ) == valid, "Unexpected acceptance of DRS override " + patch );
		return result ? *result.value() : CheckerboardTaaConfig{};
	};
	const auto saved = renderer.config();
	const auto defaults = read( "" );
	auto& drs = renderer.drs();
	for ( const float a : { .01f, .02f, .05f, .25f, .95f, .99f, 1.f } ) {
		const auto profile = read( "{\"drs\":{\"ema_alpha\":" + std::to_string( a ) + "}}" );
		renderer.setConfig( profile );
		drs.reset();
		const auto first = drs.update( 8.f );
		const auto rise = drs.update( 20.f );
		const auto fall = drs.update( 9.f );
		const float expected = 8.f + 12.f * a;
		need( profile.drs.emaAlpha == a && first.smoothedGpuMs == 8.f &&
				  std::abs( rise.smoothedGpuMs - expected ) < 5.e-6f &&
				  std::abs( fall.smoothedGpuMs - ( expected + ( 9.f - expected ) * a ) ) < 5.e-6f,
			  "Configured DRS response clipped" );
	}
	const auto baseStep = read( R"({"drs":{"downstep_rate":0.5,"min_scale":0.25}})" );
	const auto ceiling = read( R"({"drs":{"downstep_rate":0.07,"adaptive_downstep_limit":0.11}})" );
	const auto fixed = read( R"({"drs":{"downstep_rate":0.07,"adaptive_downstep_limit":0.0}})" );
	auto drop = [&]( const CheckerboardTaaConfig& profile, float expected ) {
		renderer.setConfig( profile );
		drs.reset();
		const auto sample = drs.update( 80.f );
		need( sample.scaleDownEvents == 1u && std::abs( sample.currentScale - expected ) < 2.e-6f,
			  "Configured downstep or adaptive ceiling lost" );
	};
	drop( baseStep, .5f );
	drop( ceiling, .89f );
	drop( fixed, .93f );
	drop( defaults, .84f );
	read( R"({"drs":{"ema_alpha":0.009}})", false );
	read( R"({"drs":{"ema_alpha":1.01}})", false );
	read( R"({"drs":{"min_scale":0.8,"max_scale":0.7}})", false );
	read( R"({"drs":{"adaptive_downstep_limit":-0.01}})", false );
	read( R"({"drs":{"adaptive_downstep_limit":1.01}})", false );
	renderer.setConfig( saved );
	drs.reset();
	std::puts( "DRS honors registered alpha .01..1 and base/peak steps, restores defaults and rejects five bad "
			   "settings" );
}

void testDrsController() {
	DrsController drs( kDisplayW, kDisplayH, defaultDrsConfig( 13.5f ) );
	need( drs.telemetry().internalW == kDisplayW && drs.telemetry().cbW == kDisplayW / 2u,
		  "DRS must start at full native 4K checkerboard" );

	// 1. Inject sustained 18 ms combat spike frames
	for ( int i = 0; i < 15; ++i ) {
		PassTimingsMs p{};
		p.checkerboardMs = 9.5f;
		p.resolveMs = 1.5f;
		p.hiZReflectMs = 3.0f;
		p.tileHairMs = 2.5f;
		p.composite4KMs = 1.5f;
		p.totalGpuMs = 18.0f;
		drs.updateWithPasses( p );
	}
	const DrsTelemetry afterSpike = drs.telemetry();
	need( afterSpike.scaleDownEvents > 0u, "DRS failed to downscale under 18 ms load" );
	need( afterSpike.currentScale <= 0.70f && afterSpike.currentScale >= 0.667f - 1e-4f,
		  "DRS scale did not converge smoothly toward 0.667x floor under 18 ms spikes" );
	need( afterSpike.internalW == 2560u && afterSpike.cbW == 1280u && afterSpike.internalH == kDisplayH,
		  "DRS horizontal-only downscale dimensions mismatch (~1440p horizontal)" );

	// 2. Inject comfortable 8 ms exploration frames -> hysteresis + smooth recovery to 1.0x
	const uint32_t upBefore = afterSpike.scaleUpEvents;
	for ( int i = 0; i < 4; ++i ) {
		drs.update( 8.0f );
	}
	need( drs.telemetry().scaleUpEvents == upBefore,
		  "DRS pumped upward prematurely before hysteresis completed" );

	for ( int i = 0; i < 60; ++i ) {
		drs.update( 8.0f );
	}
	const DrsTelemetry afterRecovery = drs.telemetry();
	need( afterRecovery.scaleUpEvents > upBefore, "DRS did not record scale-up recovery events at 8 ms" );
	need( std::abs( afterRecovery.currentScale - 1.0f ) < 1e-4f && afterRecovery.internalW == kDisplayW &&
			  afterRecovery.cbW == kDisplayW / 2u,
		  "DRS failed to recover cleanly to 1.0x native 4K at 8 ms" );

	// 3. Deadband stability check (13.0 ms within 13.5 ms target -> zero pumping!)
	const uint32_t downsSteady = afterRecovery.scaleDownEvents;
	const uint32_t upsSteady = afterRecovery.scaleUpEvents;
	for ( int i = 0; i < 20; ++i ) {
		drs.update( 13.0f );
	}
	need( drs.telemetry().scaleDownEvents == downsSteady && drs.telemetry().scaleUpEvents == upsSteady,
		  "DRS exhibited resolution pumping inside deadband" );

	// 4. Verify 120 fps preset (6.8 ms budget)
	DrsController drs120( kDisplayW, kDisplayH, defaultDrsConfig( 6.8f ) );
	for ( int i = 0; i < 12; ++i ) {
		drs120.update( 9.5f );
	}
	need( drs120.telemetry().currentScale < 0.75f, "120 fps DRS failed to downscale at 9.5 ms" );
	for ( int i = 0; i < 65; ++i ) {
		drs120.update( 4.2f );
	}
	need( std::abs( drs120.telemetry().currentScale - 1.0f ) < 1e-4f,
		  "120 fps DRS failed to recover at 4.2 ms" );

	std::printf( "[Wave8 Test 3] PID Predictive DRS: 18ms -> %.3fx (%ux%u, cb=%u), 8ms -> %.3fx (%ux%u), "
				 "downEvents=%u, upEvents=%u, deadband=stable\n",
				 afterSpike.currentScale, afterSpike.internalW, afterSpike.internalH, afterSpike.cbW,
				 afterRecovery.currentScale, afterRecovery.internalW, afterRecovery.internalH,
				 afterRecovery.scaleDownEvents, afterRecovery.scaleUpEvents );
}

// ============================================================================
// TEST 4: Decoupled Native-4K UI Quad Sharpness under 0.70x DRS Scene Scale
// ============================================================================
void testNative4KUiUnderDrs( id<MTLDevice> gpu, id<MTLCommandQueue> queue, CheckerboardRenderer& renderer ) {
	renderer.drs().setManualScale( 0.70f );
	const DrsTelemetry t = renderer.drs().telemetry();
	need( t.internalW < kDisplayW && t.internalW >= 2672u && t.internalW <= 2704u,
		  "Expected ~2688 internal width at 0.70x DRS" );

	// Render a uniform dark backdrop at 0.70x DRS scale.
	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const simd_float3 target{ 500.0f, 0.0f, 150.0f };
	const float aspect = static_cast<float>( kDisplayW ) / static_cast<float>( kDisplayH );
	const simd_float4x4 vp = makeLookAtReversedZ( eye, target, 1.0f, aspect, kNearCm, kFarCm );

	std::vector<CbVertexIn> verts;
	pushQuad( verts, simd_float3{ 500.0f, -600.0f, -200.0f }, simd_float3{ 500.0f, 600.0f, -200.0f },
			  simd_float3{ 500.0f, 600.0f, 500.0f }, simd_float3{ 500.0f, -600.0f, 500.0f },
			  simd_float3{ -1.0f, 0.0f, 0.0f }, simd_float4{ 0.03f, 0.03f, 0.04f, 1.0f }, 0.9f, 0.0f, 0.0f );
	id<MTLBuffer> vbuf = [gpu newBufferWithBytes:verts.data()
										  length:verts.size() * sizeof( CbVertexIn )
										 options:MTLResourceStorageModeShared];

	CbDrawUniforms draw{};
	draw.model = makeIdentity();
	draw.prevModel = makeIdentity();
	draw.viewProj = vp;
	draw.prevViewProj = vp;
	draw.cameraPos = simd_make_float4( eye, 0.0f );
	draw.lightDirIntensity = simd_float4{ -1.0f, 0.0f, 0.0f, 0.5f };
	draw.lightColorAmbient = simd_float4{ 1.0f, 1.0f, 1.0f, 0.2f };
	draw.flags = simd_float4{ 0.0f, 0.0f, 1.0f, 0.0f };

	// Two pixel-exact native-4K UI quads composited strictly AFTER DRS upscale.
	std::array<UiQuad, 2> quads{};
	quads[0].rectPx = Float4{ 1200.0f, 800.0f, 128.0f, 32.0f };
	quads[0].color = Float4{ 0.0f, 1.0f, 1.0f, 1.0f };
	quads[0].borderColor = Float4{ 0.0f, 1.0f, 1.0f, 1.0f };
	quads[0].params = Float4{ 0.0f, 0.0f, 0.0f, 1.0f }; // crisp axis-aligned SDF box

	quads[1].rectPx = Float4{ 1904.0f, 1064.0f, 32.0f, 32.0f };
	quads[1].color = Float4{ 1.0f, 1.0f, 1.0f, 1.0f };
	quads[1].params = Float4{ 4.0f, 2.0f, 1.0f, 1.0f }; // crisp native-4K reticle crosshair

	id<MTLBuffer> uiBuf = [gpu newBufferWithBytes:quads.data()
										   length:sizeof( quads )
										  options:MTLResourceStorageModeShared];

	CheckerboardUniforms cb = renderer.makeFrameUniforms( false );
	cb.uiQuadCount = static_cast<uint32_t>( quads.size() );
	cb.filmGrainStrength = 0.0f; // deterministic check

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	renderer.encodeCheckerboardPass( cmd, cb, draw, vbuf, static_cast<uint32_t>( verts.size() ) );
	renderer.encodeResolveAndComposite( cmd, cb, uiBuf );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Native 4K composite pass failed", cmd.error );

	id<MTLBuffer> outBuf = readbackTextureToBuffer( gpu, queue, renderer.displayOutput(), 8u );
	const auto* rgba = static_cast<const __fp16*>( outBuf.contents );
	auto readDisplay = [&]( uint32_t x, uint32_t y ) {
		const size_t idx = ( static_cast<size_t>( y ) * kDisplayW + x ) * 4u;
		return simd_float3{ float( rgba[idx + 0u] ), float( rgba[idx + 1u] ), float( rgba[idx + 2u] ) };
	};

	const simd_float3 inLeft = readDisplay( 1200u, 800u );
	const simd_float3 outLeft = readDisplay( 1199u, 800u );
	const simd_float3 inRight = readDisplay( 1327u, 831u );
	const simd_float3 outRight = readDisplay( 1328u, 831u );
	const simd_float3 reticleCenter = readDisplay( 1920u, 1080u );
	const simd_float3 reticleArm = readDisplay( 1928u, 1080u );
	const simd_float3 reticleGap = readDisplay( 1922u, 1080u );

	need( inLeft.x < 0.02f && inLeft.y > 0.98f && inLeft.z > 0.98f,
		  "UI quad interior left edge not crisp cyan" );
	need( outLeft.y < 0.25f && outLeft.z < 0.25f, "UI quad leaked blur outside left native-4K pixel boundary" );
	need( inRight.x < 0.02f && inRight.y > 0.98f && inRight.z > 0.98f,
		  "UI quad interior right edge not crisp cyan" );
	need( outRight.y < 0.25f && outRight.z < 0.25f,
		  "UI quad leaked blur outside right native-4K pixel boundary" );
	need( reticleCenter.x > 0.98f && reticleArm.x > 0.98f && reticleGap.x < 0.25f,
		  "Native-4K reticle not pixel-exact sharp under 0.70x DRS" );

	std::printf( "[Wave8 Test 4] Decoupled Native-4K UI under 0.70x DRS (%ux%u -> %ux%u): "
				 "in=(%.3f,%.3f,%.3f) out1px=(%.3f,%.3f,%.3f) reticle=(%.2f/%.2f)\n",
				 t.internalW, t.internalH, kDisplayW, kDisplayH, inLeft.x, inLeft.y, inLeft.z, outLeft.x,
				 outLeft.y, outLeft.z, reticleArm.x, reticleGap.x );

	renderer.drs().reset( 1.0f );
	renderer.advanceFrame();
}

// ============================================================================
// TEST 5: Half-Res Hi-Z Reflections + 64B TBDR K-Buffer Hair + 4K Resolve
// End-to-End Correctness & Sub-4 ms Apple M5 Max GPU Timing Benchmark
// ============================================================================
void testHiZReflectionsTileHairAnd4KTiming( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											CheckerboardRenderer& renderer ) {
	// 1. Verify On-Chip TBDR Imageblock K-Buffer fits strictly in Apple Silicon's 32 KiB tile SRAM!
	const NSUInteger sampleBytes = renderer.hairImageblockSampleLength();
	const NSUInteger tileBytes = renderer.hairTileMemoryBytes();
	need( sampleBytes >= 64u && sampleBytes <= 80u, "Hair K-buffer imageblockSampleLength outside 64B target" );
	need( tileBytes <= 32768u, "Hair TBDR imageblock exceeds Apple Silicon 32 KiB on-chip tile memory" );

	// 2. Compile tiny GPU setup kernel to populate realistic 4K wet-street G-buffer & Hi-Z mip 0.
	const std::string setupSrc = R"MSL(
#include <metal_stdlib>
using namespace metal;

struct StreetSetup {
	float4x4 viewProj;
	float4x4 invViewProj;
	float4 eye;
	uint width;
	uint height;
	float nearCm;
	float farCm;
};

kernel void fillWetStreetGbuffer( uint2 gid [[thread_position_in_grid]],
								  constant StreetSetup& s [[buffer(0)]],
								  texture2d<float, access::write> outDepth0 [[texture(0)]],
								  texture2d<half, access::write> outScene [[texture(1)]],
								  texture2d<half, access::write> outNormalRough [[texture(2)]],
								  texture2d<half, access::write> outWetMotion [[texture(3)]] ) {
	if ( gid.x >= s.width || gid.y >= s.height ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( s.width ), float( s.height ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 farW = s.invViewProj * float4( ndc, 0.0f, 1.0f );
	const float3 dir = normalize( farW.xyz / max( abs( farW.w ), 1e-6f ) - s.eye.xyz );

	// Intersect wet cobblestone floor z = 0 and dry vertical street facade wall x = 1200 cm.
	float tFloor = ( dir.z < -1e-4f ) ? ( -s.eye.z / dir.z ) : 1e9f;
	float tWall = ( dir.x > 1e-4f ) ? ( ( 1200.0f - s.eye.x ) / dir.x ) : 1e9f;

	bool isFloor = ( tFloor > 2.0f && tFloor < tWall && tFloor < 3000.0f );
	float tHit = isFloor ? tFloor : tWall;
	float3 hitPos = s.eye.xyz + dir * tHit;
	float4 clip = s.viewProj * float4( hitPos, 1.0f );
	float revZ = clamp( clip.z / max( clip.w, 1e-5f ), 0.0f, 1.0f );

	if ( isFloor ) {
		// Wet reflective cobblestone street floor (roughness 0.06, wetness 0.92).
		outDepth0.write( float4( revZ, 0.0f, 0.0f, 1.0f ), gid );
		outScene.write( half4( 0.05h, 0.06h, 0.08h, 1.0h ), gid );
		outNormalRough.write( half4( 0.0h, 0.0h, 1.0h, 0.06h ), gid );
		outWetMotion.write( half4( 0.92h, 0.0h, 0.0h, 0.04h ), gid );
	} else {
		// Dry rough masonry facade (roughness 0.78, wetness 0.0 -> early-out!) with bright warm gaslamps!
		const float lamp = smoothstep( 70.0f, 110.0f, hitPos.z ) * ( 1.0f - smoothstep( 290.0f, 340.0f, hitPos.z ) );
		const float3 wallRgb = mix( float3( 0.14f, 0.15f, 0.18f ), float3( 4.2f, 2.7f, 1.35f ), lamp );
		outDepth0.write( float4( revZ, 0.0f, 0.0f, 1.0f ), gid );
		outScene.write( half4( half3( wallRgb ), 1.0h ), gid );
		outNormalRough.write( half4( -1.0h, 0.0h, 0.0h, 0.78h ), gid );
		outWetMotion.write( half4( 0.0h, 0.0h, 0.0h, 0.04h ), gid );
	}
}
)MSL";

	id<MTLLibrary> setupLib = compileMetalSource( gpu, setupSrc, "WetStreetSetup" );
	NSError* err = nil;
	id<MTLComputePipelineState> setupPipe =
		[gpu newComputePipelineStateWithFunction:[setupLib newFunctionWithName:@"fillWetStreetGbuffer"]
										   error:&err];
	need( setupPipe != nil, "Failed to build WetStreetSetup pipeline", err );

	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const simd_float3 target{ 450.0f, 0.0f, 150.0f };
	const float focal = 1.15f;
	const float aspect = static_cast<float>( kDisplayW ) / static_cast<float>( kDisplayH );
	simd_float4x4 viewMat{};
	const simd_float4x4 vp = makeLookAtReversedZ( eye, target, focal, aspect, kNearCm, kFarCm, &viewMat );
	const simd_float4x4 invVp = simd_inverse( vp );

	id<MTLTexture> hiZDepth = CheckerboardRenderer::createHiZDepthPyramid( gpu, kDisplayW, kDisplayH );
	auto makePrivTex = [&]( MTLPixelFormat fmt ) {
		MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																					 width:kDisplayW
																					height:kDisplayH
																				 mipmapped:NO];
		d.storageMode = MTLStorageModePrivate;
		d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		return [gpu newTextureWithDescriptor:d];
	};
	id<MTLTexture> sceneColor = makePrivTex( MTLPixelFormatRG11B10Float );
	id<MTLTexture> gbufNR = makePrivTex( MTLPixelFormatRGBA16Float );
	id<MTLTexture> gbufWM = makePrivTex( MTLPixelFormatRGBA16Float );

	// 32x32x16 3D Irradiance Volumes (key-time pair)
	auto makeIrrVol = [&]( simd_float4 val ) {
		MTLTextureDescriptor* d = [MTLTextureDescriptor new];
		d.textureType = MTLTextureType3D;
		d.pixelFormat = MTLPixelFormatRGBA16Float;
		d.width = 32u;
		d.height = 32u;
		d.depth = 16u;
		d.storageMode = MTLStorageModeShared;
		d.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> t = [gpu newTextureWithDescriptor:d];
		std::vector<__fp16> data( 32u * 32u * 16u * 4u );
		for ( size_t i = 0u; i < 32u * 32u * 16u; ++i ) {
			data[i * 4u + 0u] = __fp16( val.x );
			data[i * 4u + 1u] = __fp16( val.y );
			data[i * 4u + 2u] = __fp16( val.z );
			data[i * 4u + 3u] = __fp16( val.w );
		}
		[t replaceRegion:MTLRegionMake3D( 0u, 0u, 0u, 32u, 32u, 16u )
			  mipmapLevel:0u
					slice:0u
				withBytes:data.data()
			  bytesPerRow:32u * 8u
			bytesPerImage:32u * 32u * 8u];
		return t;
	};
	id<MTLTexture> irrVol0 = makeIrrVol( simd_float4{ 0.12f, 0.16f, 0.24f, 1.0f } );
	id<MTLTexture> irrVol1 = makeIrrVol( simd_float4{ 0.18f, 0.20f, 0.28f, 1.0f } );

	// 64x64x64 4-mip 3D Hair Transmittance Volume for 4-tap pre-filtered mip queries
	id<MTLTexture> transVol = nil;
	{
		MTLTextureDescriptor* d = [MTLTextureDescriptor new];
		d.textureType = MTLTextureType3D;
		d.pixelFormat = MTLPixelFormatR16Float;
		d.width = 64u;
		d.height = 64u;
		d.depth = 64u;
		d.mipmapLevelCount = 4u;
		d.storageMode = MTLStorageModeShared;
		d.usage = MTLTextureUsageShaderRead;
		transVol = [gpu newTextureWithDescriptor:d];
		for ( uint32_t mip = 0u; mip < 4u; ++mip ) {
			const uint32_t side = 64u >> mip;
			std::vector<__fp16> vox( side * side * side, __fp16( 0.08f ) );
			[transVol replaceRegion:MTLRegionMake3D( 0u, 0u, 0u, side, side, side )
						mipmapLevel:mip
							  slice:0u
						  withBytes:vox.data()
						bytesPerRow:side * 2u
					  bytesPerImage:side * side * 2u];
		}
	}

	// Fill 4K wet street G-buffer + Hi-Z mip 0
	struct StreetSetup {
		simd_float4x4 viewProj;
		simd_float4x4 invViewProj;
		simd_float4 eye;
		uint32_t width;
		uint32_t height;
		float nearCm;
		float farCm;
	} setup{ vp, invVp, simd_make_float4( eye, 0.0f ), kDisplayW, kDisplayH, kNearCm, kFarCm };

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:setupPipe];
		[enc setBytes:&setup length:sizeof( setup ) atIndex:0];
		id<MTLTexture> depthMip0 = [hiZDepth newTextureViewWithPixelFormat:hiZDepth.pixelFormat
															   textureType:MTLTextureType2D
																	levels:NSMakeRange( 0u, 1u )
																	slices:NSMakeRange( 0u, 1u )];
		[enc setTexture:depthMip0 atIndex:0];
		[enc setTexture:sceneColor atIndex:1];
		[enc setTexture:gbufNR atIndex:2];
		[enc setTexture:gbufWM atIndex:3];
		[enc dispatchThreads:MTLSizeMake( kDisplayW, kDisplayH, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
		renderer.encodeHiZBuild( cmd, hiZDepth );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Wet street setup failed", cmd.error );
	}

	// Build 256 hair meshlets (192 visible overlapping groom meshlets + 64 off-frustum culled meshlets)
	constexpr uint32_t kVisibleMeshlets = 192u;
	constexpr uint32_t kCulledMeshlets = 64u;
	constexpr uint32_t kTotalMeshlets = kVisibleMeshlets + kCulledMeshlets;
	constexpr uint32_t kStrandsPerMeshlet = 8u;
	constexpr uint32_t kKnotsPerStrand = 5u;

	std::vector<HairMeshletDesc> meshlets;
	std::vector<HairStrandKnot> knots;
	meshlets.reserve( kTotalMeshlets );
	knots.reserve( static_cast<size_t>( kTotalMeshlets ) * kStrandsPerMeshlet * kKnotsPerStrand );

	for ( uint32_t m = 0u; m < kTotalMeshlets; ++m ) {
		const bool offscreen = ( m >= kVisibleMeshlets );
		const uint32_t firstKnot = static_cast<uint32_t>( knots.size() );
		const float row = static_cast<float>( m % 16u ) - 7.5f;
		const float col = static_cast<float>( ( m / 16u ) % 12u ) - 5.5f;
		const float layerDepth =
			155.0f + static_cast<float>( m % 6u ) * 1.8f; // 6 overlapping layers -> tests K-buffer + tail!
		const simd_float3 baseCenter = offscreen ? simd_float3{ -250.0f, 600.0f, 150.0f }
												 // strictly behind camera -> culled in object shader!
												 : simd_float3{ layerDepth, col * 3.8f, 155.0f + row * 1.4f };

		HairMeshletDesc desc{};
		desc.boundSphere = simd_make_float4( baseCenter, 12.0f );
		desc.rootColor = Float4{ 0.14f, 0.08f, 0.05f, 0.18f }; // Nell dark auburn-brown melanin
		desc.firstKnot = firstKnot;
		desc.strandCount = kStrandsPerMeshlet;
		desc.knotsPerStrand = kKnotsPerStrand;
		desc.flags = 0u;
		meshlets.push_back( desc );

		for ( uint32_t s = 0u; s < kStrandsPerMeshlet; ++s ) {
			const float sy = ( static_cast<float>( s ) - 3.5f ) * 0.45f;
			for ( uint32_t k = 0u; k < kKnotsPerStrand; ++k ) {
				const float arc = static_cast<float>( k ) / static_cast<float>( kKnotsPerStrand - 1u );
				const simd_float3 pos =
					baseCenter + simd_float3{ std::sin( arc * 2.5f ) * 0.6f,
											  sy + std::sin( arc * 3.14f ) * 0.8f, -arc * 18.0f };
				HairStrandKnot knot{};
				knot.posWidth = simd_make_float4( pos, 0.09f * ( 1.0f - 0.35f * arc ) );
				knot.prevPosArc = simd_make_float4( pos + simd_float3{ 0.0f, -0.05f, 0.0f }, arc );
				knot.tangentUptake = simd_float4{ 0.05f, 0.08f, -0.995f, 0.92f };
				knots.push_back( knot );
			}
		}
	}

	id<MTLBuffer> meshletBuf = [gpu newBufferWithBytes:meshlets.data()
												length:meshlets.size() * sizeof( HairMeshletDesc )
											   options:MTLResourceStorageModeShared];
	id<MTLBuffer> knotBuf = [gpu newBufferWithBytes:knots.data()
											 length:knots.size() * sizeof( HairStrandKnot )
											options:MTLResourceStorageModeShared];

	HiZReflectUniforms hiz{};
	hiz.viewProj = vp;
	hiz.invViewProj = invVp;
	hiz.viewMat = viewMat;
	hiz.prevViewProj = vp;
	hiz.cameraPosTime = simd_make_float4( eye, 0.35f );
	hiz.viewportFullHalf =
		Float4{ float( kDisplayW ), float( kDisplayH ), float( kDisplayW / 2u ), float( kDisplayH / 2u ) };
	engine::core::ConfigRegistry registry;
	const auto profile = engine::render::visuals::AaaShadingModelsConfig::loadDefaultConfig( registry );
	need( bool( profile ), "No reflection film configuration" );
	hiz.skyZenithFilm = hiZSkyFilm( Float3{ 0.08f, 0.14f, 0.28f }, profile.value()->liquidFilmRoughness );
	hiz.skyHorizon = Float4{ 0.24f, 0.26f, 0.32f, 1.0f };
	hiz.irradianceOriginInvSpan = Float4{ -500.0f, -500.0f, 0.0f, 1.0f / 1200.0f };
	hiz.nearPlaneCm = kNearCm;
	hiz.farPlaneCm = kFarCm;
	hiz.roughnessCutoff = 0.55f;
	hiz.wetnessFloor = 0.05f;
	hiz.thicknessCm = 18.0f;
	hiz.maxRayDistCm = 1800.0f;
	hiz.temporalWeight = 0.80f;
	hiz.spatialSigmaDepth = 0.04f;
	hiz.hiZMipCount = static_cast<uint32_t>( hiZDepth.mipmapLevelCount );
	hiz.maxSteps = 32u;
	hiz.frameIndex = 0u;
	hiz.historyValid = 0u;

	TileHairUniforms hair{};
	hair.viewProj = vp;
	hair.prevViewProj = vp;
	hair.invViewProj = invVp;
	hair.cameraPosFocal = simd_make_float4( eye, focal * float( kDisplayH ) * 0.5f );
	extractFrustumPlanesReversedZ( vp, hair.frustumPlanes );
	hair.lightDirIntensity = Float4{ -0.45f, 0.35f, 0.82f, 2.2f };
	hair.lightColorAmbient = Float4{ 1.0f, 0.88f, 0.72f, 0.35f };
	hair.skyAmbientColor = Float4{ 0.22f, 0.28f, 0.42f, 1.0f };
	hair.volumeOriginInvExtent = Float4{ 100.0f, -40.0f, 110.0f, 1.0f / 80.0f };
	hair.viewportFocus = Float4{ float( kDisplayW ), float( kDisplayH ), 160.0f, 1.5f };
	hair.meshletCount = kTotalMeshlets;
	hair.frameIndex = 0u;
	hair.transmittanceScale = 0.75f;
	hair.nearPlaneCm = kNearCm;

	// Keep the submitted texture. The renderer rotates targets before the readback.
	id<MTLTexture> submittedReflection = nil;
	// Warmup 3 frames so M5 Max GPU clocks & caches are fully active.
	for ( uint32_t w = 0u; w < 3u; ++w ) {
		hiz.frameIndex = w;
		hiz.historyValid = w > 0u ? 1u : 0u;
		hair.frameIndex = w;
		CheckerboardUniforms cb = renderer.makeFrameUniforms( true );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto target = renderer.currentReflection();
		submittedReflection =
			renderer.encodeHiZReflections( cmd, hiz, hiZDepth, sceneColor, gbufNR, gbufWM, irrVol0, irrVol1 );
		need( submittedReflection != nil && submittedReflection == target,
			  "Reflection destination disagrees with submitted texture" );
		renderer.encodeTileHairPass( cmd, hair, meshletBuf, knotBuf, transVol );
		renderer.encodeResolveAndComposite( cmd, cb );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Benchmark warmup failed", cmd.error );
		renderer.advanceFrame();
		need( submittedReflection != renderer.currentReflection(), "Reflection target didn't rotate" );
	}

	// Verify Hi-Z Reflections functional outputs (wet street hits bright wall; dry wall takes early-out!).
	{
		id<MTLBuffer> reflBuf = readbackTextureToBuffer( gpu, queue, submittedReflection, 8u );
		const auto* refl = static_cast<const __fp16*>( reflBuf.contents );
		const uint32_t halfW = kDisplayW / 2u;
		const uint32_t halfH = kDisplayH / 2u;

		uint32_t wetHits = 0u;
		float maxWetLuma = 0.0f;
		uint32_t dryEarlyOuts = 0u;
		float sumDryFallback = 0.0f;

		// Lower half: wet cobblestone street floor (uv.y in [0.68, 0.92])
		for ( uint32_t y = halfH * 68u / 100u; y < halfH * 92u / 100u; y += 4u ) {
			for ( uint32_t x = halfW / 4u; x < halfW * 3u / 4u; x += 4u ) {
				const size_t idx = ( static_cast<size_t>( y ) * halfW + x ) * 4u;
				const float r = float( refl[idx + 0u] );
				const float g = float( refl[idx + 1u] );
				const float b = float( refl[idx + 2u] );
				const float conf = float( refl[idx + 3u] );
				need( std::isfinite( r + g + b + conf ), "Non-finite reflection pixel on wet street" );
				if ( conf > 0.35f ) {
					++wetHits;
					maxWetLuma = std::max( maxWetLuma, 0.2126f * r + 0.7152f * g + 0.0722f * b );
				}
			}
		}

		// Upper half: dry rough masonry facade (roughness 0.78 > 0.55, wetness 0.0 < 0.05 -> early-out)
		for ( uint32_t y = halfH * 15u / 100u; y < halfH * 40u / 100u; y += 8u ) {
			for ( uint32_t x = halfW / 4u; x < halfW * 3u / 4u; x += 8u ) {
				const size_t idx = ( static_cast<size_t>( y ) * halfW + x ) * 4u;
				const float r = float( refl[idx + 0u] );
				const float g = float( refl[idx + 1u] );
				const float b = float( refl[idx + 2u] );
				const float conf = float( refl[idx + 3u] );
				need( std::isfinite( r + g + b + conf ), "Non-finite reflection pixel on dry facade" );
				if ( conf < 0.02f ) {
					++dryEarlyOuts;
					sumDryFallback += r + g + b;
				}
			}
		}

		need( wetHits > 500u && maxWetLuma > 1.2f,
			  "Wet street Hi-Z SSR failed to capture bright overhead facade reflection" );
		need( dryEarlyOuts > 200u && sumDryFallback > 10.0f,
			  "Dry rough facade did not early-out to 3D voxel irradiance fallback" );
		std::printf(
			"[Wave8 Test 5a] Half-Res Hi-Z SSR verified: wetHits=%u (peakLuma=%.2f), dryEarlyOuts=%u\n",
			wetHits, maxWetLuma, dryEarlyOuts );
	}

	// Verify TBDR On-Chip K-Buffer Hair outputs (lit Marschner strands, finite radiance, zero off-frustum
	// leaks).
	{
		id<MTLBuffer> hairBuf = readbackTextureToBuffer( gpu, queue, renderer.hairLitOutput(), 8u );
		const auto* hairPx = static_cast<const __fp16*>( hairBuf.contents );
		uint32_t litHairPixels = 0u;
		float peakHair = 0.0f;
		for ( uint32_t y = 0u; y < kDisplayH; y += 2u ) {
			for ( uint32_t x = 0u; x < kDisplayW; x += 2u ) {
				const size_t idx = ( static_cast<size_t>( y ) * kDisplayW + x ) * 4u;
				const float r = float( hairPx[idx + 0u] );
				const float g = float( hairPx[idx + 1u] );
				const float b = float( hairPx[idx + 2u] );
				const float a = float( hairPx[idx + 3u] );
				need( std::isfinite( r + g + b + a ), "Non-finite TBDR hair pixel" );
				if ( a > 0.05f && ( r + g + b ) > 0.005f ) {
					++litHairPixels;
					peakHair = std::max( peakHair, std::max( r, std::max( g, b ) ) );
				}
			}
		}
		need( litHairPixels > 2000u && peakHair > 0.05f,
			  "TBDR K-Buffer Mesh Hair produced insufficient lit pixels" );
		std::printf( "[Wave8 Test 5b] TBDR On-Chip 64B K-Buffer Hair verified: litSamples=%u, peak=%.3f, "
					 "imageblockSampleLength=%luB, tileSRAM=%luB (<=32768B)\n",
					 litHairPixels, peakHair, static_cast<unsigned long>( sampleBytes ),
					 static_cast<unsigned long>( tileBytes ) );
	}

	// Timed 10-iteration M5 Max GPU benchmark (individual pass medians + combined end-to-end 4K stack!).
	constexpr size_t kIters = 10u;
	std::array<double, kIters> hizTimes{};
	std::array<double, kIters> hairTimes{};
	std::array<double, kIters> resolveTimes{};
	std::array<double, kIters> totalTimes{};

	auto measureCmdMs = [&]( auto&& encodeFn ) -> double {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		encodeFn( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Timed GPU command failed", cmd.error );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	};

	for ( size_t i = 0u; i < kIters; ++i ) {
		hiz.frameIndex = static_cast<uint32_t>( i + 4u );
		hiz.historyValid = 1u;
		hair.frameIndex = static_cast<uint32_t>( i + 4u );
		CheckerboardUniforms cb = renderer.makeFrameUniforms( true );

		hizTimes[i] = measureCmdMs( [&]( id<MTLCommandBuffer> cmd ) {
			renderer.encodeHiZReflections( cmd, hiz, hiZDepth, sceneColor, gbufNR, gbufWM, irrVol0, irrVol1 );
		} );
		hairTimes[i] = measureCmdMs( [&]( id<MTLCommandBuffer> cmd ) {
			renderer.encodeTileHairPass( cmd, hair, meshletBuf, knotBuf, transVol );
		} );
		resolveTimes[i] =
			measureCmdMs( [&]( id<MTLCommandBuffer> cmd ) { renderer.encodeResolveAndComposite( cmd, cb ); } );
		totalTimes[i] = measureCmdMs( [&]( id<MTLCommandBuffer> cmd ) {
			renderer.encodeHiZReflections( cmd, hiz, hiZDepth, sceneColor, gbufNR, gbufWM, irrVol0, irrVol1 );
			renderer.encodeTileHairPass( cmd, hair, meshletBuf, knotBuf, transVol );
			renderer.encodeResolveAndComposite( cmd, cb );
		} );
		renderer.advanceFrame();
	}

	auto medianOf = []( std::array<double, kIters> a ) {
		std::sort( a.begin(), a.end() );
		return 0.5 * ( a[kIters / 2u - 1u] + a[kIters / 2u] );
	};
	const double hizMed = medianOf( hizTimes );
	const double hairMed = medianOf( hairTimes );
	const double resolveMed = medianOf( resolveTimes );
	const double totalMed = medianOf( totalTimes );

	PassTimingsMs passReport{};
	passReport.hiZReflectMs = static_cast<float>( hizMed );
	passReport.tileHairMs = static_cast<float>( hairMed );
	passReport.resolveMs = static_cast<float>( resolveMed );
	passReport.totalGpuMs = static_cast<float>( totalMed );
	renderer.drs().updateWithPasses( passReport );

	std::printf( "[Wave8 Test 5c] Synthetic 4K components, prebuilt depth, separate outputs (%s): HiZSSR=%.3f "
				 "ms, TileHair=%.3f ms, "
				 "Resolve+4KComp=%.3f ms, OneCommandBuffer=%.3f ms (budget < 4.000 ms)\n",
				 gpu.name.UTF8String, hizMed, hairMed, resolveMed, totalMed );
	need( totalMed < 4.0, "4K synthetic component sequence exceeded 4.0 ms GPU budget" );

	// Verify 4 KiB dirty-tile bitmask cleanly zeroes previously active hair tiles when hair leaves them.
	{
		TileHairUniforms emptyHair = hair;
		emptyHair.meshletCount = 0u;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		renderer.encodeTileHairPass( cmd, emptyHair, meshletBuf, knotBuf, transVol );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Dirty-tile hair eviction pass failed",
			  cmd.error );

		id<MTLBuffer> clearedBuf = readbackTextureToBuffer( gpu, queue, renderer.hairLitOutput(), 8u );
		const auto* clearedPx = static_cast<const __fp16*>( clearedBuf.contents );
		float maxResidual = 0.0f;
		for ( uint32_t y = 0u; y < kDisplayH; y += 2u ) {
			for ( uint32_t x = 0u; x < kDisplayW; x += 2u ) {
				const size_t idx = ( static_cast<size_t>( y ) * kDisplayW + x ) * 4u;
				maxResidual = std::max( { maxResidual, std::abs( float( clearedPx[idx + 0u] ) ),
										  std::abs( float( clearedPx[idx + 1u] ) ),
										  std::abs( float( clearedPx[idx + 2u] ) ),
										  std::abs( float( clearedPx[idx + 3u] ) ) } );
			}
		}
		need( maxResidual == 0.0f, "Dirty-tile bitmask left stale residual pixels after hair left tiles" );
	}
}

// Check the production trace target that supplies BRDF width to the denoiser.
// A polished base under rough water and the reverse must both work.
void testHiZFilmWidths( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
	constexpr NSUInteger w = 32, height = 2;
	using Pixel = std::array<__fp16, 4>;
	constexpr std::array substrates{ 0.f, .02f, .35f, 1.f };
	constexpr std::array coverage{ 0.f, .125f, .5f, 1.f };
	std::array<Pixel, w * height> normals{}, water{};
	std::array<float, w * height> z{};
	for ( NSUInteger i = 0; i < w * height; ++i ) {
		const NSUInteger x = ( i % w ) / 2;
		normals[i] = { 0, 0, 1, static_cast<__fp16>( substrates[x / coverage.size()] ) };
		water[i] = { static_cast<__fp16>( coverage[x % coverage.size()] ), 0, 0, 0 };
		z[i] = .5f;
	}
	auto texture = [&]( MTLPixelFormat fmt, NSUInteger width, NSUInteger rows, bool output,
						bool volume = false ) {
		auto d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																	width:width
																   height:rows
																mipmapped:NO];
		if ( volume )
			d.textureType = MTLTextureType3D;
		d.storageMode = MTLStorageModeShared;
		d.usage = output ? MTLTextureUsageShaderWrite : MTLTextureUsageShaderRead;
		auto t = [gpu newTextureWithDescriptor:d];
		need( t != nil, "No Hi-Z width attachment" );
		return t;
	};
	auto depth = texture( MTLPixelFormatR32Float, w, height, false );
	auto nr = texture( MTLPixelFormatRGBA16Float, w, height, false );
	auto wm = texture( MTLPixelFormatRGBA16Float, w, height, false );
	auto vol = texture( MTLPixelFormatRGBA16Float, 1, 1, false, true );
	auto frame = texture( MTLPixelFormatRGBA16Float, w / 2, 1, true );
	auto metadata = texture( MTLPixelFormatRG16Float, w / 2, 1, true );
	auto rect = MTLRegionMake2D( 0, 0, w, height );
	[depth replaceRegion:rect mipmapLevel:0 withBytes:z.data() bytesPerRow:w * sizeof( float )];
	[nr replaceRegion:rect mipmapLevel:0 withBytes:normals.data() bytesPerRow:w * sizeof( Pixel )];
	[wm replaceRegion:rect mipmapLevel:0 withBytes:water.data() bytesPerRow:w * sizeof( Pixel )];
	[vol replaceRegion:MTLRegionMake3D( 0, 0, 0, 1, 1, 1 )
		   mipmapLevel:0
				 slice:0
			 withBytes:water.data()
		   bytesPerRow:sizeof( Pixel )
		 bytesPerImage:sizeof( Pixel )];
	NSError* error = nil;
	auto trace = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"hiZReflectKernel"]
													error:&error];
	need( trace != nil, "Missing Hi-Z reflection entry", error );
	HiZReflectUniforms u{};
	u.viewProj = u.invViewProj = u.viewMat = u.prevViewProj = matrix_identity_float4x4;
	u.cameraPosTime = { 0, 0, 2, 0 };
	u.viewportFullHalf = { float( w ), float( height ), float( w / 2 ), 1 };
	u.nearPlaneCm = .1f;
	u.farPlaneCm = 10.f;
	u.hiZMipCount = 1;
	u.maxSteps = 8;
	u.maxRayDistCm = 2.f;
	u.thicknessCm = .1f;
	u.roughnessCutoff = .55f;
	u.wetnessFloor = .05f;
	double worst = 0;
	size_t count = 0;
	for ( float r : { 0.f, .02f, .032f, .05f, .06f, .30f, 1.f } )
		@autoreleasepool {
			engine::core::ConfigRegistry registry;
			registry.setEngineOverrideJson( "Render/Visuals/AaaShadingModels",
											std::string( "{\"liquid_film_roughness\":" ) + std::to_string( r ) +
												"}" );
			const auto profile = engine::render::visuals::AaaShadingModelsConfig::loadDefaultConfig( registry );
			need( bool( profile ) && profile.value()->liquidFilmRoughness == r,
				  "Hi-Z width override rejected" );
			u.skyZenithFilm = hiZSkyFilm( Float3{ .01f, .02f, .03f }, profile.value()->liquidFilmRoughness );
			auto cmd = [queue commandBuffer];
			auto pass = [cmd computeCommandEncoder];
			[pass setComputePipelineState:trace];
			[pass setBytes:&u length:sizeof( u ) atIndex:0];
			[pass setTexture:depth atIndex:0];
			[pass setTexture:nr atIndex:1];
			[pass setTexture:nr atIndex:2];
			[pass setTexture:wm atIndex:3];
			[pass setTexture:vol atIndex:4];
			[pass setTexture:vol atIndex:5];
			[pass setTexture:frame atIndex:6];
			[pass setTexture:metadata atIndex:7];
			[pass dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[pass endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Hi-Z width trace failed", cmd.error );
			std::array<__fp16, w> data;
			[metadata getBytes:data.data()
				   bytesPerRow:sizeof( data )
					fromRegion:MTLRegionMake2D( 0, 0, w / 2, 1 )
				   mipmapLevel:0];
			for ( NSUInteger x = 0; x < w / 2; ++x ) {
				const double cover = water[x * 2][0];
				const double expected = normals[x * 2][3] * ( 1. - cover ) + double( r ) * cover;
				const double actual = data[x * 2 + 1];
				const double delta = std::abs( actual - expected );
				worst = std::max( worst, delta );
				need( std::isfinite( actual ) && delta <= .0005 * expected + 3.e-8 &&
						  ( cover != 0 || actual == normals[x * 2][3] ) &&
						  ( cover != 1 || actual == static_cast<__fp16>( r ) ),
					  "Hi-Z ignored registered wet width or altered exposed stock" );
				++count;
			}
		}
	std::printf( "[HiZ] %zu wet, partial and dry samples, worst width error %.7g\n", count, worst );
}

// A strictly increasing reversed-depth ramp gives each cell a unique maximum.
// Exercise the actual reduction and traversal addresses, including odd edges.
constexpr char gridProbe[] = R"MSL(
// Exercise the actual function used after a successful screen-space query.
// Keep the center and near queries free of edge and distance attenuation.
kernel void hiZConfidenceProbe(uint2 p [[thread_position_in_grid]],
                             constant HiZReflectUniforms* profiles [[buffer(0)]],
                             constant float4* queries [[buffer(1)]],
                             device float* output [[buffer(2)]],
                             uint2 size [[threads_per_grid]]) {
    const float4 q=queries[p.x];
    output[p.y*size.x+p.x]=float(hizSurfaceConfidence(q.xy,q.z,q.w,profiles[p.y]));
}
kernel void gridRamp(uint2 q [[thread_position_in_grid]], texture2d<float,access::write> z [[texture(0)]]) {
    z.write(float4(float(q.y*z.get_width()+q.x+1u)/16777216.f),q);
}
kernel void gridRead(uint2 q [[thread_position_in_grid]], texture2d<float,access::read> z [[texture(0)]],
                     device atomic_uint* result [[buffer(0)]]) {
    uint2 full=uint2(z.get_width(),z.get_height()), p=q.x%full;
    uint level=q.y+1u, span=1u<<level;
    uint2 dim=max(uint2(1),full/span), expected=min(p/span,dim-1u);
    uint2 low=span*expected;
    uint2 high=select(low+span,full,expected+1u==dim);
    float2 uv=(float2(p)+.5f)/float2(full);
    HiZGrid grid=hizGrid(full,level);
    uint2 cell=hizCell(grid,uv);
    float2 lo=float2(full)*hizBoundary(grid,cell,float2(0));
    float2 hi=float2(full)*hizBoundary(grid,cell,float2(1));
    float wanted=float((high.y-1u)*full.x+high.x)/16777216.f;
    bool fail=any(cell!=expected)||any(abs(lo-float2(low))>.002f)||any(abs(hi-float2(high))>.002f)
        ||z.read(cell,level).r!=wanted;
    if(fail)atomic_fetch_add_explicit(result,1u,memory_order_relaxed);
    if(any(uint2(uv*float2(dim))!=expected))atomic_fetch_add_explicit(result+1,1u,memory_order_relaxed);
}
)MSL";

void testReflectionGrid( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> library,
						 CheckerboardRenderer& renderer ) {
	auto make = [&]( NSString* name ) {
		NSError* err = nil;
		auto f = [library newFunctionWithName:name];
		need( f != nil, "Missing reflection grid probe" );
		auto p = [gpu newComputePipelineStateWithFunction:f error:&err];
		need( p != nil, "Failed to build reflection grid probe", err );
		return p;
	};
	auto setup = make( @"gridRamp" ), read = make( @"gridRead" );
	unsigned tests = 0, control = 0;
	for ( auto dims : std::array<simd_uint2, 9>{ { { 1u, 15u },
												   { 16u, 1u },
												   { 7u, 5u },
												   { 64u, 32u },
												   { 129u, 67u },
												   { 1919u, 1079u },
												   { 1920u, 1080u },
												   { 3840u, 2160u },
												   { 7u, 5u } } } ) {
		@autoreleasepool {
			auto z = renderer.createHiZDepthPyramid( gpu, dims.x, dims.y );
			need( z != nil, "Depth pyramid missing" );
			uint32_t counts[2] = {};
			auto results = [gpu newBufferWithBytes:counts
											length:sizeof( counts )
										   options:MTLResourceStorageModeShared];
			need( results != nil, "Reflection probe counter missing" );
			auto cmd = [queue commandBuffer];
			auto e = [cmd computeCommandEncoder];
			[e setComputePipelineState:setup];
			[e setTexture:z atIndex:0];
			[e dispatchThreads:MTLSizeMake( dims.x, dims.y, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			[e endEncoding];
			renderer.encodeHiZBuild( cmd, z );
			e = [cmd computeCommandEncoder];
			[e setComputePipelineState:read];
			[e setTexture:z atIndex:0];
			[e setBuffer:results offset:0 atIndex:0];
			const uint32_t length = std::max( dims.x, dims.y ), mips = uint32_t( z.mipmapLevelCount ) - 1u;
			[e dispatchThreads:MTLSizeMake( length, mips, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[e endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Reflection grid command failed", cmd.error );
			auto n = static_cast<const uint32_t*>( results.contents );
			need( n[0] == 0u, "Reflection cell, boundary or nearest depth mismatch at " +
								  std::to_string( dims.x ) + " by " + std::to_string( dims.y ) + " on " +
								  std::to_string( n[0] ) + " addresses" );
			if ( dims.x == 64u )
				need( n[1] == 0u, "Unexpected control failure on a power-of-two pyramid" );
			if ( dims.x == 1920u || dims.x == 3840u )
				need( n[1] > 0u, "Probe missed truncation in the comparison calculation" );
			control += n[1];
			tests += length * mips;
		}
	}
	std::printf( "[Hi-Z] %u addresses and depth maxima verified, %u wrong addresses with truncated scale\n",
				 tests, control );
}

// H lies at the supplied tangent from the normal. Keep a fixed key and
// vary the eye. The two raster rates use the same shading function.
constexpr auto widthProbe = R"MSL(
kernel void cbWidthCheck( uint i [[thread_position_in_grid]], constant CbDrawUniforms& draw [[buffer(0)]],
                          const device float4* input [[buffer(1)]], device float* out [[buffer(2)]] ) {
    const float3 q=input[i].xyz;
    const float3 eye=float3(2.f*q.y,0.f,1.f-q.y*q.y);
    out[i]=cbShadeSurface(-eye,float3(0,0,1),float3(0),float2(0),q.x,q.z,draw).x;
}
)MSL";

// Only the calibrated default profile reaches a full-width shoulder near .4.
// Exercise valid cutoffs below it without changing the ordinary fade.
void testHiZConfidence( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
	using namespace engine::render::taa;
	std::vector<HiZReflectUniforms> profiles;
	for ( float cutoff : { 0.f, .02f, .032f, .05f, .15f, .20f, .55f, 1.f } ) {
		HiZReflectUniforms u{};
		u.maxRayDistCm = 800.f;
		u.roughnessCutoff = cutoff;
		profiles.push_back( u );
	}
	std::vector<simd_float4> queries;
	for ( float roughness : { 0.f, .005f, .02f, .032f, .05f, .064f, .10f, .18f, .4f, .55f, .61f, 1.f } )
		for ( float u : { 0.f, .04f, .5f, .99f } )
			for ( float cm : { 30.f, 700.f, 800.f } )
				queries.push_back( simd_make_float4( u, .5f, roughness, cm ) );
	NSError* error = nil;
	auto state = [gpu newComputePipelineStateWithFunction:[library newFunctionWithName:@"hiZConfidenceProbe"]
													error:&error];
	need( state != nil, "Missing Hi-Z confidence probe", error );
	const auto n = queries.size() * profiles.size();
	auto result = [gpu newBufferWithLength:n * sizeof( float ) options:MTLResourceStorageModeShared];
	need( result != nil, "Missing Hi-Z confidence buffer" );
	auto cmd = [queue commandBuffer];
	auto pass = [cmd computeCommandEncoder];
	[pass setComputePipelineState:state];
	[pass setBytes:profiles.data() length:profiles.size() * sizeof( HiZReflectUniforms ) atIndex:0];
	[pass setBytes:queries.data() length:queries.size() * sizeof( simd_float4 ) atIndex:1];
	[pass setBuffer:result offset:0 atIndex:2];
	[pass dispatchThreads:MTLSizeMake( queries.size(), profiles.size(), 1 )
		threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[pass endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Hi-Z confidence dispatch failed", cmd.error );
	auto output = static_cast<const float*>( result.contents );
	const auto ramp = []( double low, double high, double x ) {
		const double t = std::clamp( ( x - low ) / ( high - low ), 0., 1. );
		return t * t * ( 3. - 2. * t );
	};
	double worst = 0., ordinary = 0.;
	for ( size_t i = 0; i < n; ++i ) {
		const auto q = queries[i % queries.size()];
		const auto u = profiles[i / queries.size()];
		const double c = u.roughnessCutoff;
		const auto expected = ramp( 0., .08, std::min( double( q.x ), 1. - q.x ) ) *
							  ( 1. - ramp( std::max( 0., c - .15 ), c + .05, q.z ) ) *
							  ( 1. - ramp( .75 * u.maxRayDistCm, u.maxRayDistCm, q.w ) );
		need( std::isfinite( output[i] ), "Hi-Z reflection confidence is not finite" );
		const double difference = std::abs( output[i] - expected );
		worst = std::max( worst, difference );
		if ( u.roughnessCutoff == .55f )
			ordinary = std::max( ordinary, difference );
	}
	std::printf( "[HiZ confidence] %zu endpoints and interior samples, worst %.8g, default %.8g\n", n, worst,
				 ordinary );
	need( worst <= .00025, "Hi-Z reflection confidence lost a narrow cutoff" );
}

void testDrawWidths( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> library ) {
	using namespace engine::render::taa;
	CbDrawUniforms draw{};
	draw.lightDirIntensity = simd_make_float4( 0, 0, 1, 1 );
	draw.lightColorAmbient = simd_make_float4( 1, 1, 1, 0 );
	std::vector<simd_float4> inputs;
	for ( float wet : { 0.f, .4f, 1.f } )
		for ( float rough : { 0.f, .02f, .025f, .032f, .05f, .08f, .12f, .29f, .59f, .98f, 1.f } )
			for ( float t : { 0.f, .0004f, .0009f, .0025f, .025f, .10f, .40f } )
				inputs.push_back( simd_make_float4( rough, t, wet, 0.f ) );
	NSError* error = nil;
	auto pipeline = [gpu newComputePipelineStateWithFunction:[library newFunctionWithName:@"cbWidthCheck"]
													   error:&error];
	need( pipeline != nil, "Cannot initialize comparison light probe" );
	auto result = [gpu newBufferWithLength:inputs.size() * sizeof( float )
								   options:MTLResourceStorageModeShared];
	need( result != nil, "Missing comparison light readback" );
	auto command = [queue commandBuffer];
	auto pass = [command computeCommandEncoder];
	[pass setComputePipelineState:pipeline];
	[pass setBytes:&draw length:sizeof( draw ) atIndex:0];
	[pass setBytes:inputs.data() length:inputs.size() * sizeof( simd_float4 ) atIndex:1];
	[pass setBuffer:result offset:0 atIndex:2];
	[pass dispatchThreads:MTLSizeMake( inputs.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[pass endEncoding];
	[command commit];
	[command waitUntilCompleted];
	need( command.status == MTLCommandBufferStatusCompleted, "Comparison light execution failed" );
	auto output = static_cast<const float*>( result.contents );
	double worst = 0.;
	for ( size_t i = 0; i < inputs.size(); ++i ) {
		const auto q = inputs[i];
		const double square = std::max( 0x1p-46, std::pow( double( q.x ), 4. ) );
		const double t = double( q.y ) * q.y;
		const double expected = ( .04 + .2 * q.z ) * std::pow( square * ( 1. + t ) / ( square + t ), 2. );
		need( std::isfinite( output[i] ), "Non-finite comparison light" );
		worst = std::max( worst, std::abs( double( output[i] ) - expected ) );
	}
	std::printf( "[Checkerboard width] %zu native GPU samples, peak error %.8g, widths .020/.032/.050 = %.6g "
				 "%.6g %.6g\n",
				 inputs.size(), worst, output[8], output[22], output[29] );
	need( worst < .000003, "Checkerboard lost the supplied material roughness" );
}

} // namespace

int main( int argc, char** argv ) {
	const std::string base =
		( argc > 1 && argv[1] != nullptr ) ? std::string( argv[1] ) : std::string( "OrraMetal" );
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed to create Metal command queue" );

			testSurfaceCoverage( gpu, queue, base );
			const std::string headerPath = base + "/Engine/Render/TAA/CheckerboardTAA.h";
			const std::string cbSrc =
				preprocessShaderWithHeader( headerPath, base + "/Engine/Render/TAA/CheckerboardTAA.metal" );
			const std::string hizSrc = preprocessShaderWithHeader(
				headerPath, base + "/Engine/Render/Reflections/HiZReflections.metal" );

			id<MTLLibrary> cbLib = compileMetalSource( gpu, cbSrc + widthProbe, "CheckerboardTAA.metal" );
			testDrawWidths( gpu, queue, cbLib );
			id<MTLLibrary> hizLib = compileMetalSource( gpu, hizSrc + gridProbe, "HiZReflections.metal" );

			testHiZFilmWidths( gpu, queue, hizLib );
			testHiZConfidence( gpu, queue, hizLib );
			const bool coverageOnly = argc == 3 && std::string( argv[2] ) == "--coverage";
			CheckerboardRenderer renderer;
			std::string initErr;
			need( renderer.initialize( gpu, cbLib, hizLib, coverageOnly ? 256 : kDisplayW,
									   coverageOnly ? 128 : kDisplayH, defaultDrsConfig( 13.5f ), &initErr ),
				  "CheckerboardRenderer initialize failed: " + initErr );

			testDrsSettings( base, renderer );
			testCheckerboardCoverage( gpu, queue, renderer );
			if ( coverageOnly )
				return 0;
			testReflectionGrid( gpu, queue, hizLib, renderer );
			testCheckerboardPSNR( gpu, queue, cbLib, renderer );
			testDisocclusionAndEdges( gpu, queue, renderer );
			testDrsController();
			testNative4KUiUnderDrs( gpu, queue, renderer );
			testHiZReflectionsTileHairAnd4KTiming( gpu, queue, renderer );

			std::printf( "[Wave8] ALL CHECKERBOARD TAA, DRS, HIZ-SSR & TBDR K-BUFFER HAIR TESTS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[Wave8 FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
