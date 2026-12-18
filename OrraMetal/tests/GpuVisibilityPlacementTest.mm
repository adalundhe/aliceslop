// Live Metal GPU test & Apple Silicon performance benchmark for Wave 6:
//   - OrraMetal/Render/GpuVisibility.{h,metal,hpp}
//   - OrraMetal/World/ProceduralPlacement.{h,metal,hpp}
//
// Verifies:
//   1. Reversed-Z Hi-Z pyramid exact conservative MIN (including odd dimensions)
//   2. Two-Phase Occlusion: stale prevHiZ cull -> fresh Hi-Z rebuild -> Phase 2
//      same-frame recovery of all 50 newly unoccluded boxes (0 pop-in!) +
//      live GPU Metal ICB rasterization + Temporal Persistent Bitfield hit rate
//   3. Bitmask filtering, 15 km remote 1 m precision, smooth parent/child LOD
//      cross-fade, Nanite normal-cone backface culling, sub-pixel projection
//      culling, 32x SIMD-group atomic reduction, and dynamic actor culling
//   4. Procedural Placement North vs South bit-exact determinism + Stratified
//      Owen-Scrambled Sobol / R2 blue-noise anti-clumping distribution
//   5. Hierarchical Parent->Child R8Unorm exclusion + Layer Dithering +
//      Ecological Microclimate masking (0 overlaps across 10,000+ instances!)
//   6. Double-buffered diff-emitting GPU->CPU inner-ring readback & ECS
//      entity spawn/keep/despawn lifecycle on engine::ecs::Registry
//   7. Live GPU execution timing benchmarks (roofline: <15 us visibility, <30 us placement)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Entity.hpp"
#include "Engine/Render/Visibility/GpuVisibility.hpp"
#include "Engine/World/Placement/ProceduralPlacement.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace {

using namespace engine::ecs;
using namespace engine::render::visibility;
using namespace engine::world::placement;

void require( bool ok, const char* what, NSError* err = nil ) {
	if ( !ok ) {
		std::string msg( what );
		if ( err ) {
			msg += ": ";
			msg += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( msg );
	}
}

std::string readShaderFile( const char* relPath ) {
	std::ifstream f( relPath );
	if ( !f ) {
		std::string alt = std::string( "../" ) + relPath;
		f.open( alt );
	}
	require( bool( f ), ( std::string( "Missing shader file: " ) + relPath ).c_str() );
	std::string content{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
	if ( content.starts_with( "#pragma once" ) ) {
		const size_t nl = content.find( '\n' );
		if ( nl != std::string::npos ) {
			content.erase( 0, nl + 1 );
		}
	}
	return content + "\n";
}

id<MTLLibrary> compileMetalLibrary( id<MTLDevice> gpu, const std::string& source, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	NSString* src = [NSString stringWithUTF8String:source.c_str()];
	id<MTLLibrary> lib = [gpu newLibraryWithSource:src options:opts error:&err];
	require( lib != nil, label, err );
	return lib;
}

uint16_t floatToHalf( float value ) {
	uint32_t bits = 0;
	std::memcpy( &bits, &value, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = int32_t( ( bits >> 23u ) & 0xffu ) - 127;
	const uint32_t mant = bits & 0x007fffffu;
	if ( exp <= -15 ) {
		return uint16_t( sign );
	}
	if ( exp >= 16 ) {
		return uint16_t( sign | 0x7bffu );
	}
	return uint16_t( sign | ( uint32_t( exp + 15 ) << 10u ) | ( mant >> 13u ) );
}

template <class T>
std::vector<T> readbackPrivateBuffer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLBuffer> privBuf,
									  size_t count ) {
	const size_t bytes = count * sizeof( T );
	id<MTLBuffer> shared = [gpu newBufferWithLength:std::max<size_t>( bytes, 16 )
											options:MTLResourceStorageModeShared];
	require( shared != nil, "Failed to allocate shared readback buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	GpuVisibilityPipeline::encodeReadbackBuffer( cmd, privBuf, shared, bytes );
	[cmd commit];
	[cmd waitUntilCompleted];
	std::vector<T> out( count );
	if ( bytes > 0 ) {
		std::memcpy( out.data(), shared.contents, bytes );
	}
	return out;
}

std::vector<float> readbackTextureMipR32F( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
										   uint32_t mip, uint32_t w, uint32_t h ) {
	const size_t rowBytes = size_t( w ) * sizeof( float );
	const size_t totalBytes = rowBytes * size_t( h );
	id<MTLBuffer> shared = [gpu newBufferWithLength:std::max<size_t>( totalBytes, 16 )
											options:MTLResourceStorageModeShared];
	require( shared != nil, "Failed to allocate texture mip readback buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0
					 sourceLevel:mip
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( w, h, 1 )
						toBuffer:shared
			   destinationOffset:0
		  destinationBytesPerRow:rowBytes
		destinationBytesPerImage:totalBytes];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];

	std::vector<float> out( size_t( w ) * size_t( h ) );
	std::memcpy( out.data(), shared.contents, totalBytes );
	return out;
}

// Unit cube mesh [-1, +1]^3 scaled by localTransform in test vertex shader.
struct TestCubeMesh {
	id<MTLBuffer> vertices = nil;
	id<MTLBuffer> indices = nil;
	uint32_t indexCount = 36;

	void build( id<MTLDevice> gpu ) {
		const simd_float4 verts[8] = {
			{ -1.0f, -1.0f, -1.0f, 1.0f }, { +1.0f, -1.0f, -1.0f, 1.0f }, { +1.0f, +1.0f, -1.0f, 1.0f },
			{ -1.0f, +1.0f, -1.0f, 1.0f }, { -1.0f, -1.0f, +1.0f, 1.0f }, { +1.0f, -1.0f, +1.0f, 1.0f },
			{ +1.0f, +1.0f, +1.0f, 1.0f }, { -1.0f, +1.0f, +1.0f, 1.0f },
		};
		const uint32_t idx[36] = {
			0, 1, 2, 0, 2, 3, // -Z
			4, 6, 5, 4, 7, 6, // +Z
			0, 4, 5, 0, 5, 1, // -Y
			3, 2, 6, 3, 6, 7, // +Y
			0, 3, 7, 0, 7, 4, // -X
			1, 5, 6, 1, 6, 2, // +X
		};
		vertices = [gpu newBufferWithBytes:verts length:sizeof( verts ) options:MTLResourceStorageModeShared];
		indices = [gpu newBufferWithBytes:idx length:sizeof( idx ) options:MTLResourceStorageModeShared];
		require( vertices && indices, "Failed to build test cube mesh" );
	}
};

QueryInstance makeBoxInstance( double xCm, double yCm, double zCm, simd_float3 halfExtCm, uint32_t setupIdx,
							   uint32_t objIdx, uint32_t filterMask = kVisFilterMain ) {
	QueryInstance inst{};
	GpuVisibilityPipeline::splitWorldPosCm( xCm, yCm, zCm, inst.worldCellM, inst.localOffsetCm );
	const float r = simd_length( halfExtCm );
	inst.localBoundsCenterRadius = simd_make_float4( 0.0f, 0.0f, 0.0f, r );
	inst.localBoundsExtent = halfExtCm;
	inst.normalConeAxisCutoff = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ); // omnidirectional box
	inst.setupIndex = setupIdx;
	inst.objectIndex = objIdx;
	inst.filterMask = filterMask;
	inst.parentLodDistCm = 0.0f;
	inst.childLodDistCm = 0.0f;
	inst.parentInstanceId = kVisNoParent;
	inst.lodTransitionWidthCm = 0.0f;
	return inst;
}

QueryObject makeScaleObject( simd_float3 halfExtCm, uint32_t entityIdx = 0u, uint32_t flags = kVisObjNone ) {
	QueryObject obj{};
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0].x = halfExtCm.x;
	m.columns[1].y = halfExtCm.y;
	m.columns[2].z = halfExtCm.z;
	obj.localTransform = m;
	obj.prevLocalTransform = m;
	obj.entityIndex = entityIdx;
	obj.flags = flags;
	return obj;
}

// ----------------------------------------------------------------------------
// Test 1: Reversed-Z Hi-Z Mip Pyramid Exact Conservative Minimum (Odd Dims!)
// ----------------------------------------------------------------------------
// The first visibility level is a configurable footprint. Exercise the two
// production source types independently, including gaps smaller than a cell.
void testScaledDepth( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> visLib ) {
	struct Extent {
		uint32_t srcW, srcH, dstW, dstH;
	};
	constexpr Extent sizes[] = { { 17, 13, 17, 13 }, { 20, 18, 10, 9 }, { 61, 17, 30, 8 },
								 { 45, 13, 45, 7 }, { 127, 95, 16, 10 }, { 11, 19, 25, 21 },
								 { 1, 31, 8, 9 }, { 3840, 2160, 512, 256 } };
	uint64_t checked = 0, missed = 0, falseOccluders = 0;
	for ( auto [w,h,dx,dy] : sizes ) {
		@autoreleasepool {
			GpuVisibilityPipeline vis;
			GpuVisibilityPipeline::Config cfg{};
			cfg.maxInstances = cfg.maxObjects = 4;
			cfg.maxSetups = 1;
			cfg.hiZWidth = dx;
			cfg.hiZHeight = dy;
			cfg.enableICB = false;
			vis.initialize( gpu, visLib, cfg );
			const NSUInteger stride = ( w + 63u ) & ~63u;
			id<MTLBuffer> src = [gpu newBufferWithLength:stride * h * sizeof( float )
												options:MTLResourceStorageModeShared];
			require( src != nil, "Missing depth fixture" );
			auto* values = static_cast<float*>( src.contents );
			// Scatter full-resolution samples into every intersected cell in
			// double precision. This is independent of the GPU gather.
			std::vector<float> expected( size_t( dx ) * dy, 1.f );
			for ( uint32_t y = 0; y < h; ++y ) {
				const auto top = uint32_t( std::floor( double( y ) * dy / h ) );
				const auto bot = uint32_t( std::ceil( double( y + 1 ) * dy / h ) );
				for ( uint32_t x = 0; x < w; ++x ) {
					const auto left = uint32_t( std::floor( double( x ) * dx / w ) );
					const auto right = uint32_t( std::ceil( double( x + 1 ) * dx / w ) );
					const bool gap = ( ( x + y * 19u ) % 211u == 0 ) || ( x + 1 == w && y + 1 == h );
					const float z = gap ? 0.f : float( 1u + ( ( x * 73u + y * 31u ) & 255u ) ) / 256.f;
					values[size_t( y ) * stride + x] = z;
					for ( uint32_t b = top; b < bot; ++b ) {
						for ( uint32_t a = left; a < right; ++a ) {
							auto& value = expected[size_t( b ) * dx + a];
							value = std::min( value, z );
						}
					}
				}
			}
			for ( auto type : { MTLPixelFormatDepth32Float, MTLPixelFormatR32Float } ) {
				MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:type
																					 width:w height:h mipmapped:NO];
				desc.storageMode = MTLStorageModePrivate;
				desc.usage = MTLTextureUsageShaderRead;
				id<MTLTexture> tex = [gpu newTextureWithDescriptor:desc];
				require( tex != nil, "Missing depth texture" );
				id<MTLCommandBuffer> command = [queue commandBuffer];
				id<MTLBlitCommandEncoder> copy = [command blitCommandEncoder];
				require( copy != nil, "Missing depth upload" );
				[copy copyFromBuffer:src sourceOffset:0 sourceBytesPerRow:stride * sizeof(float)
					 sourceBytesPerImage:stride * h * sizeof(float) sourceSize:MTLSizeMake( w, h, 1 )
					 toTexture:tex destinationSlice:0 destinationLevel:0 destinationOrigin:MTLOriginMake(0,0,0)];
				[copy endEncoding];
				vis.encodeHiZ( command, tex, false );
				[command commit];
				[command waitUntilCompleted];
				require( command.status == MTLCommandBufferStatusCompleted, "Depth check failed", command.error );
				const auto actual = readbackTextureMipR32F( gpu, queue, vis.currHiZTexture(), 0, dx, dy );
				require( actual.size() == expected.size(), "Incomplete base depth" );
				for ( size_t i = 0; i < expected.size(); ++i ) {
					++checked;
					missed += actual[i] != expected[i];
					falseOccluders += actual[i] > expected[i];
				}
				const auto last = readbackTextureMipR32F( gpu, queue, vis.currHiZTexture(), vis.hiZMipCount() - 1u, 1, 1 );
				require( last[0] == 0.f, "Open pixel missing from final visibility level" );
			}
		}
	}
	std::printf( "Visibility base, %llu cells, %llu mismatches, %llu false occluders\n",
				 checked, missed, falseOccluders );
	std::fflush( stdout );
	require( missed == 0, "Scaled depth does not cover its source" );
}

void testHiZConservativeMin( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> visLib ) {
	const uint32_t W = 17;
	const uint32_t H = 13;

	GpuVisibilityPipeline vis;
	GpuVisibilityPipeline::Config cfg{};
	cfg.maxInstances = 64;
	cfg.maxSetups = 4;
	cfg.maxObjects = 64;
	cfg.hiZWidth = W;
	cfg.hiZHeight = H;
	cfg.enableICB = false;
	vis.initialize( gpu, visLib, cfg );

	// Fill odd-dimension depth texture with 0.85 everywhere except:
	//   - far gap at bottom-right odd border texel (16, 12) = 0.15
	//   - far gap at interior texel (3, 5) = 0.25
	std::vector<float> srcDepth( size_t( W ) * size_t( H ), 0.85f );
	srcDepth[size_t( 12 ) * W + 16] = 0.15f;
	srcDepth[size_t( 5 ) * W + 3] = 0.25f;

	MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
																					width:W
																				   height:H
																				mipmapped:NO];
	desc.storageMode = MTLStorageModeShared;
	desc.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> srcTex = [gpu newTextureWithDescriptor:desc];
	[srcTex replaceRegion:MTLRegionMake2D( 0, 0, W, H )
			  mipmapLevel:0
				withBytes:srcDepth.data()
			  bytesPerRow:W * sizeof( float )];

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	vis.encodeHiZ( cmd, srcTex, false );
	[cmd commit];
	[cmd waitUntilCompleted];

	// Verify CPU reference conservative MIN across every mip level including odd border taps.
	std::vector<float> expected = srcDepth;
	uint32_t curW = W;
	uint32_t curH = H;
	for ( uint32_t mip = 0; mip < vis.hiZMipCount(); ++mip ) {
		const auto gpuMip = readbackTextureMipR32F( gpu, queue, vis.currHiZTexture(), mip, curW, curH );
		require( gpuMip.size() == expected.size(), "Hi-Z mip size mismatch" );
		for ( size_t i = 0; i < expected.size(); ++i ) {
			require( std::abs( gpuMip[i] - expected[i] ) < 1e-6f,
					 "Hi-Z conservative MIN value mismatch on odd-dimension mip" );
		}

		if ( mip + 1 < vis.hiZMipCount() ) {
			const uint32_t nextW = std::max( 1u, curW >> 1u );
			const uint32_t nextH = std::max( 1u, curH >> 1u );
			std::vector<float> nextExp( size_t( nextW ) * size_t( nextH ), 1.0f );
			const bool oddX = ( ( curW & 1u ) != 0u ) && ( curW > 1u );
			const bool oddY = ( ( curH & 1u ) != 0u ) && ( curH > 1u );
			for ( uint32_t y = 0; y < nextH; ++y ) {
				for ( uint32_t x = 0; x < nextW; ++x ) {
					float m = 1.0f;
					const uint32_t maxDx = oddX ? 3u : 2u;
					const uint32_t maxDy = oddY ? 3u : 2u;
					for ( uint32_t dy = 0; dy < maxDy; ++dy ) {
						for ( uint32_t dx = 0; dx < maxDx; ++dx ) {
							const uint32_t sx = std::min( x * 2u + dx, curW - 1u );
							const uint32_t sy = std::min( y * 2u + dy, curH - 1u );
							m = std::min( m, expected[size_t( sy ) * curW + sx] );
						}
					}
					nextExp[size_t( y ) * nextW + x] = m;
				}
			}
			expected = std::move( nextExp );
			curW = nextW;
			curH = nextH;
		}
	}

	// Top 1x1 mip must equal 0.15 (proving rightmost/bottommost odd border texel was preserved!)
	require( curW == 1 && curH == 1 && std::abs( expected[0] - 0.15f ) < 1e-6f,
			 "Hi-Z top mip lost odd-dimension border minimum" );
	std::printf(
		"[PASS] Test 1: Reversed-Z Hi-Z conservative MIN (%ux%u, %u mips, odd-border 0.15 preserved)\n", W, H,
		vis.hiZMipCount() );
}

// ----------------------------------------------------------------------------
// Test 2: Two-Phase Occlusion Zero Pop-In + Live GPU ICB Rasterization +
//         Temporal Persistent Bitfield Hit Rate
// ----------------------------------------------------------------------------
void testTwoPhaseOcclusionAndICB( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> visLib ) {
	const uint32_t W = 256;
	const uint32_t H = 256;

	// Build minimal render pipeline with supportIndirectCommandBuffers = YES
	const std::string renderSrc = R"METAL(
#include <metal_stdlib>
using namespace metal;
struct TestVisibleInstance {
	float4x4 cameraRelativeTransform;
	float lodFade;
	uint setupIndex;
	uint objectIndex;
	uint instanceIndex;
};
struct TestDrawUniforms {
	float4x4 viewProj;
};
struct TestVertOut {
	float4 pos [[position]];
	float fade;
};
vertex TestVertOut testVisVert( const device float4* positions [[buffer(0)]],
								const device TestVisibleInstance* visible [[buffer(1)]],
								constant TestDrawUniforms& du [[buffer(2)]],
								uint vid [[vertex_id]],
								uint iid [[instance_id]] ) {
	const TestVisibleInstance inst = visible[iid];
	const float4 camRelPos = inst.cameraRelativeTransform * float4( positions[vid].xyz, 1.0f );
	TestVertOut out;
	out.pos = du.viewProj * camRelPos;
	out.fade = inst.lodFade;
	return out;
}
fragment float4 testVisFrag( TestVertOut in [[stage_in]] ) {
	return float4( in.fade, 0.5f, 1.0f, 1.0f );
}
)METAL";
	id<MTLLibrary> renderLib = compileMetalLibrary( gpu, renderSrc, "Failed to compile test render shader" );

	MTLRenderPipelineDescriptor* rpd = [MTLRenderPipelineDescriptor new];
	rpd.vertexFunction = [renderLib newFunctionWithName:@"testVisVert"];
	rpd.fragmentFunction = [renderLib newFunctionWithName:@"testVisFrag"];
	rpd.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;
	rpd.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
	rpd.supportIndirectCommandBuffers = YES;
	NSError* err = nil;
	id<MTLRenderPipelineState> renderPso = [gpu newRenderPipelineStateWithDescriptor:rpd error:&err];
	require( renderPso != nil, "Failed to create ICB-capable render pipeline", err );

	MTLDepthStencilDescriptor* dsDesc = [MTLDepthStencilDescriptor new];
	dsDesc.depthCompareFunction = MTLCompareFunctionGreaterEqual; // Reversed-Z!
	dsDesc.depthWriteEnabled = YES;
	id<MTLDepthStencilState> depthState = [gpu newDepthStencilStateWithDescriptor:dsDesc];

	MTLTextureDescriptor* colorDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
														   width:W
														  height:H
													   mipmapped:NO];
	colorDesc.storageMode = MTLStorageModeShared;
	colorDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	id<MTLTexture> colorTex = [gpu newTextureWithDescriptor:colorDesc];

	MTLTextureDescriptor* depthDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float
														   width:W
														  height:H
													   mipmapped:NO];
	depthDesc.storageMode = MTLStorageModePrivate;
	depthDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	id<MTLTexture> depthTex = [gpu newTextureWithDescriptor:depthDesc];

	TestCubeMesh cube;
	cube.build( gpu );

	GpuVisibilityPipeline vis;
	GpuVisibilityPipeline::Config cfg{};
	cfg.maxInstances = 256;
	cfg.maxSetups = 4;
	cfg.maxObjects = 256;
	cfg.hiZWidth = W;
	cfg.hiZHeight = H;
	cfg.enableICB = true;
	vis.initialize( gpu, visLib, cfg );
	vis.bindIndexBuffer( cube.indices );

	// Instance 0 = giant occluder wall at x=300 cm covering 100% of frustum.
	// Instances 1..50 = 50 boxes behind the wall at x=1200..1920 cm.
	QuerySetup setup{};
	setup.indexOffset = 0u;
	setup.indexCount = cube.indexCount;
	setup.baseVertex = 0;
	setup.materialSlot = 0u;
	setup.surfaceDomain = 0u;
	setup.lodLevel = 0u;
	setup.drawArgsIndex = 0u;
	const std::vector<QuerySetup> setups = { setup };

	std::vector<QueryInstance> instances;
	std::vector<QueryObject> objects;
	instances.reserve( 51 );
	objects.reserve( 51 );

	const simd_float3 wallExt = simd_make_float3( 10.0f, 400.0f, 400.0f );
	instances.push_back( makeBoxInstance( 300.0, 0.0, 0.0, wallExt, 0u, 0u, kVisFilterMain ) );
	objects.push_back( makeScaleObject( wallExt, 0u, kVisObjOccluder ) );

	const simd_float3 boxExt = simd_make_float3( 25.0f, 25.0f, 25.0f );
	for ( int i = 0; i < 50; ++i ) {
		const int col = i % 10;
		const int row = i / 10;
		const double x = 1200.0 + double( col ) * 80.0;
		const double y = -360.0 + double( col ) * 80.0;
		const double z = -160.0 + double( row ) * 80.0;
		// Notice: cube vertices are [-1, +1], scale = boxExt -> AABB half-extents = boxExt,
		// so QueryInstance localBoundsExtent = (1, 1, 1) since localTransform scales by boxExt!
		QueryInstance qi{};
		GpuVisibilityPipeline::splitWorldPosCm( x, y, z, qi.worldCellM, qi.localOffsetCm );
		qi.localBoundsCenterRadius = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.7320508f );
		qi.localBoundsExtent = simd_make_float3( 1.0f, 1.0f, 1.0f );
		qi.normalConeAxisCutoff = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
		qi.setupIndex = 0u;
		qi.objectIndex = uint32_t( i + 1 );
		qi.filterMask = kVisFilterMain;
		qi.parentInstanceId = kVisNoParent;
		instances.push_back( qi );
		objects.push_back( makeScaleObject( boxExt, uint32_t( i + 1 ) ) );
	}
	// Fix wall localBoundsExtent to match unit cube scaled by localTransform!
	instances[0].localBoundsCenterRadius = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.7320508f );
	instances[0].localBoundsExtent = simd_make_float3( 1.0f, 1.0f, 1.0f );

	const simd_float4x4 vp = GpuVisibilityPipeline::makeCameraRelativeViewProj(
		simd_make_float3( 1.0f, 0.0f, 0.0f ), 1.0f, 1.0f, 20.0f, 20000.0f );

	VisibilityFrameUniforms u{};
	u.viewProj = vp;
	u.prevViewProj = vp;
	GpuVisibilityPipeline::extractFrustumPlanes( vp, u.frustumPlanes );
	u.cameraCellM = simd_make_int3( 0, 0, 0 );
	u.cameraLocalCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	u.viewportSizePx = simd_make_float2( float( W ), float( H ) );
	u.passFilterMask = kVisFilterMain;
	u.instanceCount = uint32_t( instances.size() );
	u.lodBias = 1.0f;
	u.setupCount = uint32_t( setups.size() );
	u.hiZDepthBias = 0.0f;
	u.minSubPixelExtentPx = 0.5f;
	u.prevHiZAvailable = 0u;

	const auto encodeRenderICB = [&]( id<MTLCommandBuffer> cmd, id<MTLIndirectCommandBuffer> icb,
									  id<MTLBuffer> icbRangeBuf, id<MTLBuffer> visibleBuf, bool clearTargets ) {
		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.colorAttachments[0].texture = colorTex;
		rp.colorAttachments[0].loadAction = clearTargets ? MTLLoadActionClear : MTLLoadActionLoad;
		rp.colorAttachments[0].storeAction = MTLStoreActionStore;
		rp.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 );
		rp.depthAttachment.texture = depthTex;
		rp.depthAttachment.loadAction = clearTargets ? MTLLoadActionClear : MTLLoadActionLoad;
		rp.depthAttachment.storeAction = MTLStoreActionStore;
		rp.depthAttachment.clearDepth = 0.0; // Reversed-Z far plane = 0.0

		id<MTLRenderCommandEncoder> renc = [cmd renderCommandEncoderWithDescriptor:rp];
		[renc setRenderPipelineState:renderPso];
		[renc setDepthStencilState:depthState];
		[renc setCullMode:MTLCullModeNone];
		[renc setVertexBuffer:cube.vertices offset:0 atIndex:0];
		[renc setVertexBuffer:visibleBuf offset:0 atIndex:1];
		[renc setVertexBytes:&vp length:sizeof( vp ) atIndex:2];
		[renc useResource:cube.indices usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
		[renc executeCommandsInBuffer:icb indirectBuffer:icbRangeBuf indirectBufferOffset:0];
		[renc endEncoding];
	};

	const auto profile = VisibilityPassProfile::mainPass( true );

	// --- FRAME N: Occluder wall hides all 50 boxes ---
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.uploadScene( cmd, instances, setups, objects );
		// Seed only wall (bit 0) as previously visible
		const uint32_t seedBits[2] = { 1u, 0u };
		vis.seedPreviousVisibilityBits( cmd, seedBits );

		vis.encodePhase1Cull( cmd, u, profile );
		encodeRenderICB( cmd, vis.phase1ICB(), vis.phase1IcbRangeBuffer(), vis.phase1VisibleBuffer(), true );
		vis.encodeHiZ( cmd, depthTex, false );
		vis.encodePhase2Cull( cmd, u, profile );
		encodeRenderICB( cmd, vis.phase2ICB(), vis.phase2IcbRangeBuffer(), vis.phase2VisibleBuffer(), false );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		require( st.phase1VisibleCount == 1u, "Frame N: only wall should pass Phase 1" );
		require( st.phase2CandidateCount == 50u, "Frame N: all 50 boxes should enter Phase 2 candidates" );
		require( st.phase2VisibleCount == 0u, "Frame N: wall must occlude all 50 boxes in Phase 2" );
		vis.advanceFrame();
	}

	// --- FRAME N+1 (Stale Hi-Z Path): Move occluder wall behind camera! ---
	// Explicitly seed all 50 boxes as prevVisible=1 while prevHiZ STILL has the stale wall,
	// proving Phase 1 culls all 50 via stale prevHiZ -> Hi-Z regenerates -> Phase 2 recovers all 50
	// in the EXACT SAME FRAME (0 pop-in)!
	{
		GpuVisibilityPipeline::splitWorldPosCm( -5000.0, 0.0, 0.0, instances[0].worldCellM,
												instances[0].localOffsetCm );
		u.prevHiZAvailable = 1u;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.uploadScene( cmd, instances, setups, objects );
		vis.seedAllPreviousVisible( cmd, uint32_t( instances.size() ) );

		vis.encodePhase1Cull( cmd, u, profile );
		encodeRenderICB( cmd, vis.phase1ICB(), vis.phase1IcbRangeBuffer(), vis.phase1VisibleBuffer(), true );
		vis.encodeHiZ( cmd, depthTex, false );
		vis.encodePhase2Cull( cmd, u, profile );
		encodeRenderICB( cmd, vis.phase2ICB(), vis.phase2IcbRangeBuffer(), vis.phase2VisibleBuffer(), false );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		const auto p2Args =
			readbackPrivateBuffer<DrawIndexedIndirectArgs>( gpu, queue, vis.phase2DrawArgsBuffer(), 1 )[0];
		const auto p2IcbRange =
			readbackPrivateBuffer<VisibilityIcbRange>( gpu, queue, vis.phase2IcbRangeBuffer(), 1 )[0];

		require( st.phase1VisibleCount == 0u,
				 "Frame N+1: Phase 1 must cull all 50 boxes via stale prevHiZ (wall moved away)" );
		require( st.hiZCulledCount == 50u, "Frame N+1: all 50 boxes should register stale prevHiZ occlusion" );
		require( st.phase2CandidateCount == 50u,
				 "Frame N+1: all 50 stale-Hi-Z-culled boxes must enter Phase 2 candidates" );
		require( st.phase2VisibleCount == 50u,
				 "Frame N+1: Phase 2 MUST recover all 50 newly unoccluded boxes in exact same frame!" );
		require( p2Args.instanceCount == 50u, "Frame N+1: Phase 2 DrawIndexedIndirectArgs must equal 50" );
		require( p2IcbRange.length == 50u, "Frame N+1: Phase 2 Metal ICB range length must equal 50" );

		// Verify live GPU Metal ICB actually rasterized the 50 boxes into colorTex!
		std::vector<uint8_t> pixels( size_t( W ) * size_t( H ) * 4 );
		[colorTex getBytes:pixels.data()
			   bytesPerRow:W * 4
				fromRegion:MTLRegionMake2D( 0, 0, W, H )
			   mipmapLevel:0];
		uint32_t litPixels = 0;
		for ( size_t i = 0; i < size_t( W ) * size_t( H ); ++i ) {
			if ( pixels[i * 4 + 0] > 0 && pixels[i * 4 + 2] > 0 ) {
				++litPixels;
			}
		}
		require( litPixels > 200u, "Frame N+1: GPU-encoded Phase 2 ICB must rasterize visible box pixels" );

		// Rebuild fresh Hi-Z including Phase 2 depth before advancing to Frame N+2
		id<MTLCommandBuffer> cmdHiz = [queue commandBuffer];
		vis.encodeHiZ( cmdHiz, depthTex, false );
		[cmdHiz commit];
		[cmdHiz waitUntilCompleted];
		vis.advanceFrame();
	}

	// --- FRAME N+2: Temporal Persistent Bitfield hits 100% in Phase 1! ---
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.encodePhase1Cull( cmd, u, profile );
		[cmd commit];
		[cmd waitUntilCompleted];
		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		require( st.phase1VisibleCount == 50u && st.phase2CandidateCount == 0u,
				 "Frame N+2: Temporal persistent bitfield must hit 50/50 in Phase 1 with 0 Phase 2 work" );
	}

	std::printf( "[PASS] Test 2: Two-Phase Occlusion (stale Hi-Z cull -> 50/50 same-frame Phase 2 recovery + "
				 "live Metal ICB draw + 50/50 Frame N+2 temporal hit)\n" );
}

// ----------------------------------------------------------------------------
// Test 3: Filtering, 15 km 1m Precision, Smooth LOD Cross-Fade, Normal-Cone,
//         Sub-Pixel Culling, 32x SIMD Atomic Reduction, Dynamic Actor Culling
// ----------------------------------------------------------------------------
void testVisibilityFeaturesAndSimdCompaction( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											  id<MTLLibrary> visLib ) {
	GpuVisibilityPipeline vis;
	GpuVisibilityPipeline::Config cfg{};
	cfg.maxInstances = 8192;
	cfg.maxSetups = 8;
	cfg.maxObjects = 8192;
	cfg.maxDynamicActors = 64;
	cfg.hiZWidth = 256;
	cfg.hiZHeight = 256;
	cfg.enableICB = false;
	vis.initialize( gpu, visLib, cfg );

	QuerySetup setup{};
	setup.indexCount = 36u;
	setup.drawArgsIndex = 0u;
	const std::vector<QuerySetup> setups = { setup };

	// Camera at 17.2 km from origin!
	const double camX = 1500012.345;
	const double camY = -842167.89;
	const double camZ = 250.25;
	simd_int3 camCell{};
	simd_float3 camLocal{};
	GpuVisibilityPipeline::splitWorldPosCm( camX, camY, camZ, camCell, camLocal );

	const simd_float4x4 vp = GpuVisibilityPipeline::makeCameraRelativeViewProj(
		simd_make_float3( 1.0f, 0.0f, 0.0f ), 1.0f, 16.0f / 9.0f, 20.0f, 50000.0f );

	std::vector<QueryInstance> insts;
	std::vector<QueryObject> objs;
	const auto pushInst = [&]( double dx, double dy, double dz, simd_float3 ext, uint32_t filterMask,
							   float childDist, float parentDist, float band, simd_float4 cone,
							   uint32_t objFlags = kVisObjNone ) {
		const uint32_t idx = uint32_t( objs.size() );
		QueryInstance qi = makeBoxInstance( camX + dx, camY + dy, camZ + dz, ext, 0u, idx, filterMask );
		qi.childLodDistCm = childDist;
		qi.parentLodDistCm = parentDist;
		qi.lodTransitionWidthCm = band;
		qi.normalConeAxisCutoff = cone;
		insts.push_back( qi );
		QueryObject qo{};
		qo.localTransform = matrix_identity_float4x4;
		qo.prevLocalTransform = matrix_identity_float4x4;
		qo.entityIndex = idx;
		qo.flags = objFlags;
		objs.push_back( qo );
	};

	const simd_float4 noCone = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	// 0: Remote precision witness (+500.0, +25.125, -10.375)
	pushInst( 500.0, 25.125, -10.375, simd_make_float3( 50.0f, 50.0f, 50.0f ),
			  kVisFilterMain | kVisFilterShadow, 0.0f, 0.0f, 0.0f, noCone );
	// 1: Shadow-only instance
	pushInst( 800.0, 0.0, 0.0, simd_make_float3( 50.0f, 50.0f, 50.0f ), kVisFilterShadow, 0.0f, 0.0f, 0.0f,
			  noCone );
	// 2: Main-only instance
	pushInst( 900.0, 0.0, 0.0, simd_make_float3( 50.0f, 50.0f, 50.0f ), kVisFilterMain, 0.0f, 0.0f, 0.0f,
			  noCone );
	// 3: Child LOD0 inside transition band (dist=4900, parentLod=5000, band=500 -> expected lodFade = 0.70)
	pushInst( 4900.0, 0.0, 0.0, simd_make_float3( 100.0f, 100.0f, 100.0f ), kVisFilterMain, 0.0f, 5000.0f,
			  500.0f, noCone );
	// 4: Parent LOD1 inside transition band (dist=4900, childLod=5000, band=500 -> expected lodFade = 0.30)
	pushInst( 4900.0, 0.0, 0.0, simd_make_float3( 100.0f, 100.0f, 100.0f ), kVisFilterMain, 5000.0f, 20000.0f,
			  500.0f, noCone );
	// 5: Backfacing normal-cone cluster (normal +X away from camera, sin(20 deg) = 0.342) -> CONE CULLED
	pushInst( 1000.0, 0.0, 0.0, simd_make_float3( 30.0f, 30.0f, 30.0f ), kVisFilterMain, 0.0f, 0.0f, 0.0f,
			  simd_make_float4( 1.0f, 0.0f, 0.0f, 0.342f ) );
	// 6: Frontfacing normal-cone cluster (normal -X toward camera) -> VISIBLE
	pushInst( 1000.0, 0.0, 0.0, simd_make_float3( 30.0f, 30.0f, 30.0f ), kVisFilterMain, 0.0f, 0.0f, 0.0f,
			  simd_make_float4( -1.0f, 0.0f, 0.0f, 0.342f ) );
	// 7: Backfacing normal-cone cluster marked TwoSided -> VISIBLE
	pushInst( 1000.0, 0.0, 0.0, simd_make_float3( 30.0f, 30.0f, 30.0f ), kVisFilterMain, 0.0f, 0.0f, 0.0f,
			  simd_make_float4( 1.0f, 0.0f, 0.0f, 0.342f ), kVisObjTwoSided );
	// 8: Sub-pixel pebble (0.5 cm half-ext at 20,000 cm -> ~0.05 px on 1920x1080) -> SUB-PIXEL CULLED
	pushInst( 20000.0, 0.0, 0.0, simd_make_float3( 0.5f, 0.5f, 0.5f ), kVisFilterMain, 0.0f, 0.0f, 0.0f,
			  noCone );

	VisibilityFrameUniforms u{};
	u.viewProj = vp;
	u.prevViewProj = vp;
	GpuVisibilityPipeline::extractFrustumPlanes( vp, u.frustumPlanes );
	u.cameraCellM = camCell;
	u.cameraLocalCm = camLocal;
	u.viewportSizePx = simd_make_float2( 1920.0f, 1080.0f );
	u.passFilterMask = kVisFilterMain;
	u.instanceCount = uint32_t( insts.size() );
	u.lodBias = 1.0f;
	u.setupCount = 1u;
	u.minSubPixelExtentPx = 1.0f;
	u.prevHiZAvailable = 0u;

	// Main pass
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.uploadScene( cmd, insts, setups, objs );
		vis.seedAllPreviousVisible( cmd, uint32_t( insts.size() ) );
		vis.encodePhase1Cull( cmd, u, VisibilityPassProfile::mainPass( false ) );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		require( st.filterCulledCount == 1u, "Main pass must filter-cull shadow-only instance" );
		require( st.coneCulledCount == 1u, "Normal-cone backface culling must cull backfacing cluster" );
		require( st.subPixelCulledCount == 1u, "Sub-pixel culling must cull <1px distant pebble" );
		require( st.phase1VisibleCount == 6u, "Main pass expected exactly 6 surviving instances" );

		const auto out = readbackPrivateBuffer<VisibleInstance>( gpu, queue, vis.phase1VisibleBuffer(),
																 st.phase1VisibleCount );
		bool foundPrecision = false;
		float childFade = -1.0f;
		float parentFade = -1.0f;
		for ( const auto& v : out ) {
			if ( v.instanceIndex == 0u ) {
				foundPrecision = true;
				const simd_float3 p = v.cameraRelativeTransform.columns[3].xyz;
				require( std::abs( p.x - 500.0f ) < 1e-4f && std::abs( p.y - 25.125f ) < 1e-4f &&
							 std::abs( p.z - ( -10.375f ) ) < 1e-4f,
						 "15 km remote 1m precision error exceeded 1 micron!" );
			} else if ( v.instanceIndex == 3u ) {
				childFade = v.lodFade;
			} else if ( v.instanceIndex == 4u ) {
				parentFade = v.lodFade;
			}
		}
		require( foundPrecision, "Remote precision witness instance missing" );
		require( std::abs( childFade - 0.70f ) < 1e-3f && std::abs( parentFade - 0.30f ) < 1e-3f &&
					 std::abs( ( childFade + parentFade ) - 1.0f ) < 1e-4f,
				 "Smooth parent/child LOD cross-fade must complementarily sum to 1.0" );
	}

	// Shadow pass (specialized shadowPass profile: only instances 0 & 1 carry kVisFilterShadow!)
	{
		u.passFilterMask = kVisFilterShadow;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.encodePhase1Cull( cmd, u, VisibilityPassProfile::shadowPass( false ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		require( st.phase1VisibleCount == 2u, "Shadow pass must emit exactly 2 shadow-casting instances" );
	}

	// Verify 32x SIMD-group atomic reduction on 4,096 visible instances!
	{
		std::vector<QueryInstance> batchInsts( 4096 );
		std::vector<QueryObject> batchObjs( 1 );
		batchObjs[0].localTransform = matrix_identity_float4x4;
		batchObjs[0].prevLocalTransform = matrix_identity_float4x4;
		for ( uint32_t i = 0; i < 4096; ++i ) {
			batchInsts[i] = makeBoxInstance( camX + 600.0 + double( i % 64 ) * 10.0,
											 camY + double( int( i / 64 ) - 32 ) * 10.0, camZ,
											 simd_make_float3( 20.0f, 20.0f, 20.0f ), 0u, 0u, kVisFilterMain );
		}
		u.passFilterMask = kVisFilterMain;
		u.instanceCount = 4096u;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.uploadScene( cmd, batchInsts, setups, batchObjs );
		vis.seedAllPreviousVisible( cmd, 4096u );
		vis.encodePhase1Cull( cmd, u, VisibilityPassProfile::mainPass( false ) );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		require( st.phase1VisibleCount == 4096u, "SIMD compaction test expected 4096 visible" );
		require( st.simdAtomicBatches == 128u, "SIMD-group compaction must execute exactly 128 coalesced "
											   "atomics for 4096 lanes (32x reduction)!" );
	}

	// Dynamic Articulated Actor Culling (frustum + Hi-Z)
	{
		// Fill currHiZ with a half-screen wall on right side (u >= 0.5, depth = 0.8), left side open (depth =
		// 0.0)
		std::vector<float> halfWall( 256u * 256u, 0.0f );
		for ( uint32_t y = 0; y < 256; ++y ) {
			for ( uint32_t x = 128; x < 256; ++x ) {
				halfWall[y * 256 + x] = 0.8f;
			}
		}
		MTLTextureDescriptor* td =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:256
															  height:256
														   mipmapped:NO];
		td.storageMode = MTLStorageModeShared;
		td.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> wallTex = [gpu newTextureWithDescriptor:td];
		[wallTex replaceRegion:MTLRegionMake2D( 0, 0, 256, 256 )
				   mipmapLevel:0
					 withBytes:halfWall.data()
				   bytesPerRow:256 * sizeof( float )];

		std::vector<DynamicActorQuery> actors;
		const auto addActor = [&]( double dx, double dy, double dz, uint32_t id ) {
			DynamicActorQuery a{};
			simd_float3 loc{};
			GpuVisibilityPipeline::splitWorldPosCm( camX + dx, camY + dy, camZ + dz, a.worldCellM, loc );
			a.localMinCm = loc - simd_make_float3( 40.0f, 40.0f, 90.0f );
			a.localMaxCm = loc + simd_make_float3( 40.0f, 40.0f, 90.0f );
			a.actorIndex = id;
			a.filterMask = kVisFilterMain | kVisFilterDynamic;
			actors.push_back( a );
		};
		// 4 visible on left half (y < 0 -> ndc.x < 0 -> u < 0.5)
		for ( uint32_t i = 0; i < 4; ++i ) {
			addActor( 1000.0 + double( i ) * 100.0, -400.0, 0.0, 100u + i );
		}
		// 3 behind camera (frustum culled)
		for ( uint32_t i = 0; i < 3; ++i ) {
			addActor( -600.0, 0.0, 0.0, 200u + i );
		}
		// 3 occluded behind right-half wall (y > 0 -> ndc.x > 0 -> u > 0.5, boxMaxZ ~0.02 < 0.8)
		for ( uint32_t i = 0; i < 3; ++i ) {
			addActor( 1200.0 + double( i ) * 100.0, +400.0, 0.0, 300u + i );
		}

		u.passFilterMask = kVisFilterMain | kVisFilterDynamic;
		u.instanceCount = 0u;
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vis.uploadDynamicActors( cmd, actors );
		vis.encodeHiZ( cmd, wallTex, false );
		// Reset stats via empty Phase 1 pass before dynamic actor dispatch
		vis.encodePhase1Cull( cmd, u, VisibilityPassProfile::mainPass( false ) );
		vis.encodeDynamicActorCull( cmd, u, uint32_t( actors.size() ), true, true );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto st = readbackPrivateBuffer<VisibilityStats>( gpu, queue, vis.statsBuffer(), 1 )[0];
		const auto mask =
			readbackPrivateBuffer<uint8_t>( gpu, queue, vis.dynamicVisibleMaskBuffer(), actors.size() );
		require( st.dynamicVisibleCount == 4u, "Dynamic actor culling expected exactly 4 visible actors" );
		for ( size_t i = 0; i < 4; ++i ) {
			require( mask[i] == 1u, "Expected left-side dynamic actor visible" );
		}
		for ( size_t i = 4; i < 10; ++i ) {
			require( mask[i] == 0u, "Expected behind-camera and occluded dynamic actors culled" );
		}
	}

	std::printf( "[PASS] Test 3: Filtering, 15km precision (<1um), LOD cross-fade (0.7+0.3=1.0), "
				 "Normal-Cone, Sub-Pixel, 32x SIMD compaction (128/4096), Dynamic Actors (4/10)\n" );
}

// Synthetic terrain/biome/SDF helper textures for Procedural Placement tests.
struct TestEnvironmentTextures {
	id<MTLTexture> terrainHeightNormal = nil; // RGBA16Float
	id<MTLTexture> biomeSplat = nil;		  // RGBA8Unorm
	id<MTLTexture> roadRiverSdf = nil;		  // R16Float
	simd_float2 originCm = simd_make_float2( -16000.0f, -16000.0f );
	simd_float2 extentCm = simd_make_float2( 32000.0f, 32000.0f );

	void build( id<MTLDevice> gpu, uint32_t size = 128 ) {
		std::vector<uint16_t> hn( size_t( size ) * size_t( size ) * 4 );
		std::vector<uint8_t> splat( size_t( size ) * size_t( size ) * 4 );
		std::vector<uint16_t> sdf( size_t( size ) * size_t( size ) );

		for ( uint32_t y = 0; y < size; ++y ) {
			for ( uint32_t x = 0; x < size; ++x ) {
				const float u = ( float( x ) + 0.5f ) / float( size );
				const float v = ( float( y ) + 0.5f ) / float( size );
				const float wx = originCm.x + u * extentCm.x;
				const float wy = originCm.y + v * extentCm.y;

				// Gentle rolling terrain with subtle slope
				const float h = 40.0f * std::sin( wx * 0.0005f ) * std::cos( wy * 0.0005f );
				const float dhdX = 40.0f * 0.0005f * std::cos( wx * 0.0005f ) * std::cos( wy * 0.0005f );
				const float dhdY = -40.0f * 0.0005f * std::sin( wx * 0.0005f ) * std::sin( wy * 0.0005f );
				const simd_float3 n = simd_normalize( simd_make_float3( -dhdX, -dhdY, 1.0f ) );

				const size_t idx = size_t( y ) * size + x;
				hn[idx * 4 + 0] = floatToHalf( h );
				hn[idx * 4 + 1] = floatToHalf( n.x );
				hn[idx * 4 + 2] = floatToHalf( n.y );
				hn[idx * 4 + 3] = floatToHalf( n.z );

				// Rich biome splat everywhere
				splat[idx * 4 + 0] = 255u;
				splat[idx * 4 + 1] = 255u;
				splat[idx * 4 + 2] = 255u;
				splat[idx * 4 + 3] = 255u;

				// Road corridor along x = 9000 cm (well away from test center 0,0)
				const float roadDist = std::abs( wx - 9000.0f ) - 250.0f;
				sdf[idx] = floatToHalf( roadDist );
			}
		}

		MTLTextureDescriptor* hnDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:size
															  height:size
														   mipmapped:NO];
		hnDesc.storageMode = MTLStorageModeShared;
		hnDesc.usage = MTLTextureUsageShaderRead;
		terrainHeightNormal = [gpu newTextureWithDescriptor:hnDesc];
		[terrainHeightNormal replaceRegion:MTLRegionMake2D( 0, 0, size, size )
							   mipmapLevel:0
								 withBytes:hn.data()
							   bytesPerRow:size * 4 * sizeof( uint16_t )];

		MTLTextureDescriptor* spDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:size
															  height:size
														   mipmapped:NO];
		spDesc.storageMode = MTLStorageModeShared;
		spDesc.usage = MTLTextureUsageShaderRead;
		biomeSplat = [gpu newTextureWithDescriptor:spDesc];
		[biomeSplat replaceRegion:MTLRegionMake2D( 0, 0, size, size )
					  mipmapLevel:0
						withBytes:splat.data()
					  bytesPerRow:size * 4];

		MTLTextureDescriptor* sdDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Float
															   width:size
															  height:size
														   mipmapped:NO];
		sdDesc.storageMode = MTLStorageModeShared;
		sdDesc.usage = MTLTextureUsageShaderRead;
		roadRiverSdf = [gpu newTextureWithDescriptor:sdDesc];
		[roadRiverSdf replaceRegion:MTLRegionMake2D( 0, 0, size, size )
						mipmapLevel:0
						  withBytes:sdf.data()
						bytesPerRow:size * sizeof( uint16_t )];
	}
};

PlacementLayerDesc makeBaseLayer( uint32_t id, uint32_t flags, uint32_t offset, uint32_t maxInst ) {
	PlacementLayerDesc l{};
	l.layerId = id;
	l.flags = flags;
	l.cellSizeCm = 1600.0f;
	l.maxDistanceCm = 12000.0f;
	l.innerRingRadiusCm = 1200.0f;
	l.footprintRadiusCm = 20.0f;
	l.exclusionRadiusCm = 0.0f;
	l.exclusionSoftBandCm = 0.0f;
	l.minScale = 0.85f;
	l.maxScale = 1.25f;
	l.minSlopeCos = 0.5f;
	l.maxSlopeCos = 1.0f;
	l.minHeightCm = -1000.0f;
	l.maxHeightCm = 1000.0f;
	l.biomeChannelWeight[0] = 1.0f;
	l.minRoadDistCm = 0.0f;
	l.baseDensity = 0.55f;
	l.noiseFrequency = 0.0008f;
	l.noiseWeight = 0.35f;
	l.jitterAmount = 0.40f;
	l.boundsRadiusCm = 50.0f;
	l.variantCount = 4u;
	l.indexCount = 36u;
	l.maxInstances = maxInst;
	l.instanceOffset = offset;
	return l;
}

// ----------------------------------------------------------------------------
// Test 4: North vs South Bit-Exact Determinism + Owen-Sobol/R2 Blue-Noise Spacing
// ----------------------------------------------------------------------------
void testPlacementDeterminismAndBlueNoise( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										   id<MTLLibrary> placeLib, const TestEnvironmentTextures& env ) {
	ProceduralPlacementPipeline pp;
	ProceduralPlacementPipeline::Config cfg{};
	cfg.gridRes = 32;
	cfg.maxActiveCells = 64;
	cfg.maxLayers = 4;
	cfg.maxTotalInstances = 32768;
	cfg.maxReadback = 1024;
	pp.initialize( gpu, placeLib, cfg );

	PlacementLayerDesc boulders = makeBaseLayer(
		0u, kPlacementWritesExclusion | kPlacementWritesMicroclimate | kPlacementAlignToSlope, 0u, 8192u );
	boulders.baseDensity = 0.08f;
	boulders.footprintRadiusCm = 65.0f;
	boulders.exclusionRadiusCm = 95.0f;
	boulders.canopyRadiusCm = 200.0f;
	boulders.ditherMask = 3u;
	boulders.ditherSlot = 0u;

	PlacementLayerDesc grass = makeBaseLayer(
		1u, kPlacementReadsExclusion | kPlacementReadsMicroclimate | kPlacementAlignToSlope, 8192u, 24576u );
	grass.baseDensity = 0.85f;
	grass.footprintRadiusCm = 15.0f;
	grass.shadeAffinity = 0.15f;
	grass.windLeanStrength = 0.30f;
	grass.ditherMask = 3u;
	grass.ditherSlot = 1u;

	const std::vector<PlacementLayerDesc> layers = { boulders, grass };
	pp.setLayers( layers );

	const auto runFromCamera = [&]( simd_float3 camPos, simd_float3 lookDir ) {
		PlacementFrameUniforms u{};
		u.viewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj( lookDir, 0.8f, 1.0f, 20.0f, 20000.0f );
		GpuVisibilityPipeline::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
		u.cameraPosCm = camPos;
		u.playerPosCm = camPos;
		u.terrainOriginCm = env.originCm;
		u.terrainInvExtentCm = 1.0f / env.extentCm;
		u.windDirXY = simd_make_float2( 1.0f, 0.0f );
		u.cellSizeCm = 1600.0f;
		u.maxGlobalDistanceCm = 4800.0f;
		u.terrainMinZCm = -200.0f;
		u.terrainMaxZCm = 200.0f;
		u.windStrength = 0.8f;
		u.ambientMoisture = 0.4f;
		u.worldSeed = 0x5A170AA1u;
		u.enableHiZ = 0u;
		u.enableFrustumCull = 1u;
		ProceduralPlacementPipeline::fillCandidateWindow( u );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pp.encodePlacement( cmd, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto args =
			readbackPrivateBuffer<PlacementDrawIndexedArgs>( gpu, queue, pp.drawArgsBuffer(), layers.size() );
		const auto allInst = readbackPrivateBuffer<ProceduralInstance>( gpu, queue, pp.instancesBuffer(),
																		cfg.maxTotalInstances );

		// Extract instances inside shared overlap square [-1200, +1200]^2 visible from BOTH North and South!
		std::vector<ProceduralInstance> overlap;
		for ( size_t l = 0; l < layers.size(); ++l ) {
			const uint32_t cnt = args[l].instanceCount;
			const uint32_t off = layers[l].instanceOffset;
			for ( uint32_t i = 0; i < cnt; ++i ) {
				const auto& inst = allInst[off + i];
				if ( inst.positionCm.x >= -1200.0f && inst.positionCm.x <= 1200.0f &&
					 inst.positionCm.y >= -1200.0f && inst.positionCm.y <= 1200.0f ) {
					overlap.push_back( inst );
				}
			}
		}
		std::sort( overlap.begin(), overlap.end(),
				   []( const ProceduralInstance& a, const ProceduralInstance& b ) {
					   return a.stableId < b.stableId;
				   } );
		return overlap;
	};

	// Approach from North (0, +2400) looking South vs South (0, -2400) looking North
	const auto fromNorth =
		runFromCamera( simd_make_float3( 0.0f, +2400.0f, 300.0f ), simd_make_float3( 0.0f, -1.0f, 0.0f ) );
	const auto fromSouth =
		runFromCamera( simd_make_float3( 0.0f, -2400.0f, 300.0f ), simd_make_float3( 0.0f, +1.0f, 0.0f ) );

	require( fromNorth.size() > 200, "Expected >200 overlap instances in North/South determinism region" );
	require( fromNorth.size() == fromSouth.size(),
			 "North vs South approach produced different instance counts in overlap region!" );

	// Verify BIT-EXACT equality of position, yaw, pitch, roll, scale, variantId, layerId, stableId!
	for ( size_t i = 0; i < fromNorth.size(); ++i ) {
		const auto& a = fromNorth[i];
		const auto& b = fromSouth[i];
		require( a.stableId == b.stableId && a.layerId == b.layerId && a.variantId == b.variantId &&
					 std::memcmp( &a.positionCm, &b.positionCm, sizeof( float ) * 3 ) == 0 &&
					 std::memcmp( &a.yaw, &b.yaw, sizeof( float ) ) == 0 &&
					 std::memcmp( &a.pitch, &b.pitch, sizeof( float ) ) == 0 &&
					 std::memcmp( &a.roll, &b.roll, sizeof( float ) ) == 0 &&
					 std::memcmp( &a.scale, &b.scale, sizeof( float ) ) == 0,
				 "North vs South approach violated bit-exact transform determinism!" );
	}

	// Verify Stratified Owen-Scrambled Sobol / R2 Blue-Noise minimum spacing among layer-1 grass!
	std::vector<simd_float2> grassPts;
	for ( const auto& inst : fromNorth ) {
		if ( inst.layerId == 1u ) {
			grassPts.push_back( inst.positionCm.xy );
		}
	}
	float minNearestDist = std::numeric_limits<float>::max();
	for ( size_t i = 0; i < grassPts.size(); ++i ) {
		for ( size_t j = i + 1; j < grassPts.size(); ++j ) {
			const float d = simd_distance( grassPts[i], grassPts[j] );
			if ( d < minNearestDist ) {
				minNearestDist = d;
			}
		}
	}
	const float texelSize = 1600.0f / 32.0f; // 50 cm
	require( minNearestDist > 0.35f * texelSize, "Owen-Sobol/R2 blue-noise sampling produced clumped points!" );

	std::printf( "[PASS] Test 4: North vs South bit-exact determinism (%zu instances, 0-bit diff) + "
				 "Owen-Sobol/R2 blue-noise min spacing = %.1f cm\n",
				 fromNorth.size(), minNearestDist );
}

// ----------------------------------------------------------------------------
// Test 5: Hierarchical Parent->Child Exclusion + Layer Dithering +
//         Ecological Microclimate (0 Overlaps across 10,000+ Instances!)
// ----------------------------------------------------------------------------
void testHierarchicalExclusionDitheringMicroclimate( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													 id<MTLLibrary> placeLib,
													 const TestEnvironmentTextures& env ) {
	ProceduralPlacementPipeline pp;
	ProceduralPlacementPipeline::Config cfg{};
	cfg.gridRes = 32;
	cfg.maxActiveCells = 128;
	cfg.maxLayers = 4;
	cfg.maxTotalInstances = 65536;
	cfg.maxReadback = 1024;
	pp.initialize( gpu, placeLib, cfg );

	// 4 hierarchical layers with mutually exclusive 4-way dithering slots (0, 1, 2, 3):
	// Layer 0: Boulders (Parent, writes R8Unorm exclusion + RGBA8Unorm microclimate)
	PlacementLayerDesc boulders =
		makeBaseLayer( 0u, kPlacementWritesExclusion | kPlacementWritesMicroclimate, 0u, 8192u );
	boulders.baseDensity = 0.14f;
	boulders.footprintRadiusCm = 70.0f;
	boulders.exclusionRadiusCm = 125.0f; // >= 70*1.25 (scaled boulder) + 25*1.25 (scaled child) + margin
	boulders.canopyRadiusCm = 200.0f;
	boulders.ditherMask = 3u;
	boulders.ditherSlot = 0u;

	// Layer 1: Trees (Parent, reads boulder exclusion + writes tree exclusion & canopy shade/wind-shelter)
	PlacementLayerDesc trees = makeBaseLayer(
		1u, kPlacementReadsExclusion | kPlacementWritesExclusion | kPlacementWritesMicroclimate, 8192u, 8192u );
	trees.baseDensity = 0.12f;
	trees.footprintRadiusCm = 60.0f;
	trees.exclusionRadiusCm = 115.0f; // >= 60*1.25 (scaled tree) + 25*1.25 (scaled child) + margin
	trees.canopyRadiusCm = 300.0f;
	trees.competitionRadiusCm = 180.0f;
	trees.ditherMask = 3u;
	trees.ditherSlot = 1u;

	// Layer 2: Shade Ferns / Shrubs (Child, reads exclusion + loves canopy shade)
	PlacementLayerDesc ferns =
		makeBaseLayer( 2u, kPlacementReadsExclusion | kPlacementReadsMicroclimate, 16384u, 24576u );
	ferns.baseDensity = 0.85f;
	ferns.footprintRadiusCm = 25.0f;
	ferns.shadeAffinity = 0.75f;
	ferns.moistureAffinity = 0.35f;
	ferns.windLeanStrength = 0.28f;
	ferns.competitionStrength = 0.25f;
	ferns.ditherMask = 3u;
	ferns.ditherSlot = 2u;

	// Layer 3: Sun Grass (Child, reads exclusion + hates deep shade + leans with wind)
	PlacementLayerDesc grass =
		makeBaseLayer( 3u, kPlacementReadsExclusion | kPlacementReadsMicroclimate, 40960u, 24576u );
	grass.baseDensity = 0.92f;
	grass.footprintRadiusCm = 15.0f;
	grass.shadeAffinity = -0.65f;
	grass.windLeanStrength = 0.40f;
	grass.competitionStrength = 0.20f;
	grass.ditherMask = 3u;
	grass.ditherSlot = 3u;

	const std::vector<PlacementLayerDesc> layers = { boulders, trees, ferns, grass };
	pp.setLayers( layers );

	PlacementFrameUniforms u{};
	u.viewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj( simd_make_float3( 1.0f, 0.0f, 0.0f ), 1.0f,
																	1.0f, 20.0f, 30000.0f );
	GpuVisibilityPipeline::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
	u.cameraPosCm = simd_make_float3( 0.0f, 0.0f, 300.0f );
	u.playerPosCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	u.terrainOriginCm = env.originCm;
	u.terrainInvExtentCm = 1.0f / env.extentCm;
	u.windDirXY = simd_make_float2( 1.0f, 0.0f );
	u.cellSizeCm = 1600.0f;
	u.maxGlobalDistanceCm = 7200.0f; // 9x9 = 81 cells -> 10,000+ instances!
	u.terrainMinZCm = -200.0f;
	u.terrainMaxZCm = 200.0f;
	u.windStrength = 0.9f;
	u.ambientMoisture = 0.55f;
	u.worldSeed = 0x1337C0DEu;
	u.enableHiZ = 0u;
	u.enableFrustumCull = 0u;
	ProceduralPlacementPipeline::fillCandidateWindow( u );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	pp.encodePlacement( cmd, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
	[cmd commit];
	[cmd waitUntilCompleted];

	const auto counters = readbackPrivateBuffer<PlacementCounters>( gpu, queue, pp.countersBuffer(), 1 )[0];
	const auto args =
		readbackPrivateBuffer<PlacementDrawIndexedArgs>( gpu, queue, pp.drawArgsBuffer(), layers.size() );
	const auto allInst =
		readbackPrivateBuffer<ProceduralInstance>( gpu, queue, pp.instancesBuffer(), cfg.maxTotalInstances );

	const uint32_t totalSpawned =
		args[0].instanceCount + args[1].instanceCount + args[2].instanceCount + args[3].instanceCount;
	require( totalSpawned >= 10000u,
			 "Overlap test must span >= 10,000 spawned instances across 4 hierarchical layers" );
	require( counters.exclusionRejected > 0u,
			 "Parent exclusion mask must actively reject overlapping child texels" );
	require( counters.microclimateModulated > 0u,
			 "Ecological microclimate mask must actively modulate child density" );

	// Build spatial hash of ALL parents (Boulders + Trees) for fast O(N) exact overlap check!
	struct ParentDisk {
		simd_float2 pos;
		float radius;
		uint32_t layerId;
	};
	constexpr float kBinCm = 200.0f;
	auto binKey = []( int32_t bx, int32_t by ) -> uint64_t {
		return ( uint64_t( uint32_t( bx ) ) << 32u ) | uint64_t( uint32_t( by ) );
	};
	std::unordered_map<uint64_t, std::vector<ParentDisk>> parentGrid;
	for ( uint32_t l = 0; l < 2; ++l ) {
		for ( uint32_t i = 0; i < args[l].instanceCount; ++i ) {
			const auto& p = allInst[layers[l].instanceOffset + i];
			const int32_t bx = int32_t( std::floor( p.positionCm.x / kBinCm ) );
			const int32_t by = int32_t( std::floor( p.positionCm.y / kBinCm ) );
			parentGrid[binKey( bx, by )].push_back(
				{ p.positionCm.xy, layers[l].footprintRadiusCm * p.scale, l } );
		}
	}

	uint64_t overlapViolations = 0;
	double shelteredLeanSum = 0.0;
	uint32_t shelteredCount = 0;
	double exposedLeanSum = 0.0;
	uint32_t exposedCount = 0;

	for ( uint32_t l = 2; l < 4; ++l ) {
		const float baseChildR = layers[l].footprintRadiusCm;
		for ( uint32_t i = 0; i < args[l].instanceCount; ++i ) {
			const auto& c = allInst[layers[l].instanceOffset + i];
			const float childR = baseChildR * c.scale;
			const int32_t bx = int32_t( std::floor( c.positionCm.x / kBinCm ) );
			const int32_t by = int32_t( std::floor( c.positionCm.y / kBinCm ) );
			bool inLeeShadow = false;
			bool nearAnyUpwindParent = false;
			for ( int32_t dy = -2; dy <= 2; ++dy ) {
				for ( int32_t dx = -2; dx <= 2; ++dx ) {
					const auto it = parentGrid.find( binKey( bx + dx, by + dy ) );
					if ( it == parentGrid.end() ) {
						continue;
					}
					for ( const auto& p : it->second ) {
						const simd_float2 delta = c.positionCm.xy - p.pos;
						const float dist = simd_length( delta );
						if ( dist < ( p.radius + childR ) ) {
							++overlapViolations;
						}
						const float canopyR = layers[p.layerId].canopyRadiusCm;
						if ( delta.x > 0.0f && delta.x < canopyR * 1.5f && std::abs( delta.y ) < canopyR ) {
							nearAnyUpwindParent = true;
							if ( p.layerId == 1u && delta.x < canopyR &&
								 std::abs( delta.y ) < canopyR * 0.6f ) {
								inLeeShadow = true;
							}
						}
					}
				}
			}
			if ( l == 3u ) {
				const float leanMag = std::hypot( c.pitch, c.roll );
				if ( inLeeShadow ) {
					shelteredLeanSum += leanMag;
					++shelteredCount;
				} else if ( !nearAnyUpwindParent ) {
					exposedLeanSum += leanMag;
					++exposedCount;
				}
			}
		}
	}
	require( overlapViolations == 0u,
			 "Hierarchical Parent->Child R8Unorm exclusion violated: found parent/child overlap!" );

	// Verify downwind wind-shelter reduces grass lean compared to open wind-exposed grass!
	require( shelteredCount > 20u && exposedCount > 20u,
			 "Expected both wind-sheltered and wind-exposed grass samples" );
	const double avgShelteredLean = shelteredLeanSum / double( shelteredCount );
	const double avgExposedLean = exposedLeanSum / double( exposedCount );
	require( avgShelteredLean < avgExposedLean,
			 "Microclimate wind-shelter lee shadow must reduce downwind grass lean!" );

	// Verify Cell-Level Frustum Culling skips off-screen cells completely!
	const uint32_t allCells = counters.activeCellCount;
	u.enableFrustumCull = 1u;
	id<MTLCommandBuffer> cmdCull = [queue commandBuffer];
	pp.encodePlacement( cmdCull, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
	[cmdCull commit];
	[cmdCull waitUntilCompleted];
	const auto culledCounters =
		readbackPrivateBuffer<PlacementCounters>( gpu, queue, pp.countersBuffer(), 1 )[0];
	require( culledCounters.activeCellCount > 0u && culledCounters.activeCellCount < allCells / 2u,
			 "cullPlacementCells must skip off-screen cells completely!" );

	std::printf( "[PASS] Test 5: Hierarchical Exclusion + Dithering + Microclimate (%u instances, "
				 "0 overlaps, wind-lean sheltered %.3f < exposed %.3f rad, cell cull %u -> %u)\n",
				 totalSpawned, avgShelteredLean, avgExposedLean, allCells, culledCounters.activeCellCount );
}

// ----------------------------------------------------------------------------
// Test 6: Double-Buffered Diff-Emitting GPU->CPU Inner-Ring Readback & ECS
// ----------------------------------------------------------------------------
void testInnerRingReadbackAndEcsLifecycle( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										   id<MTLLibrary> placeLib, const TestEnvironmentTextures& env ) {
	ProceduralPlacementPipeline pp;
	ProceduralPlacementPipeline::Config cfg{};
	cfg.gridRes = 32;
	cfg.maxActiveCells = 64;
	cfg.maxLayers = 3;
	cfg.maxTotalInstances = 16384;
	cfg.maxReadback = 1024;
	pp.initialize( gpu, placeLib, cfg );

	PlacementLayerDesc colliderRocks =
		makeBaseLayer( 0u, kPlacementPhysicsCollider | kPlacementWritesExclusion, 0u, 4096u );
	colliderRocks.baseDensity = 0.08f;
	colliderRocks.footprintRadiusCm = 65.0f;
	colliderRocks.exclusionRadiusCm = 90.0f;
	colliderRocks.innerRingRadiusCm = 1100.0f;
	colliderRocks.ditherMask = 3u;
	colliderRocks.ditherSlot = 0u;

	PlacementLayerDesc harvestHerbs =
		makeBaseLayer( 1u, kPlacementGameplayInteractive | kPlacementReadsExclusion, 4096u, 4096u );
	harvestHerbs.baseDensity = 0.14f;
	harvestHerbs.footprintRadiusCm = 20.0f;
	harvestHerbs.innerRingRadiusCm = 1100.0f;
	harvestHerbs.ditherMask = 3u;
	harvestHerbs.ditherSlot = 1u;

	PlacementLayerDesc audioReeds =
		makeBaseLayer( 2u, kPlacementAudioEmitter | kPlacementReadsExclusion, 8192u, 4096u );
	audioReeds.baseDensity = 0.06f;
	audioReeds.footprintRadiusCm = 20.0f;
	audioReeds.innerRingRadiusCm = 1100.0f;
	audioReeds.ditherMask = 3u;
	audioReeds.ditherSlot = 2u;

	const std::vector<PlacementLayerDesc> layers = { colliderRocks, harvestHerbs, audioReeds };
	pp.setLayers( layers );

	Registry registry;
	uint32_t spawnCallbackCount = 0;
	uint32_t despawnCallbackCount = 0;
	auto onSpawn = [&]( const SpawnedInstance& ) { ++spawnCallbackCount; };
	auto onDespawn = [&]( const DespawnedInstance& ) { ++despawnCallbackCount; };

	const auto stepAtPlayer = [&]( simd_float3 playerPos ) -> PlacementStreamingDiff {
		PlacementFrameUniforms u{};
		u.viewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj( simd_make_float3( 1.0f, 0.0f, 0.0f ),
																		1.0f, 1.0f, 20.0f, 20000.0f );
		GpuVisibilityPipeline::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
		u.cameraPosCm = playerPos + simd_make_float3( 0.0f, 0.0f, 200.0f );
		u.playerPosCm = playerPos;
		u.terrainOriginCm = env.originCm;
		u.terrainInvExtentCm = 1.0f / env.extentCm;
		u.windDirXY = simd_make_float2( 1.0f, 0.0f );
		u.cellSizeCm = 1600.0f;
		u.maxGlobalDistanceCm = 3200.0f;
		u.innerRingKeepRadiusCm = 1200.0f;
		u.terrainMinZCm = -200.0f;
		u.terrainMaxZCm = 200.0f;
		u.worldSeed = 0xCAFEBABEu;
		u.enableHiZ = 0u;
		u.enableFrustumCull = 1u;
		ProceduralPlacementPipeline::fillCandidateWindow( u );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		pp.encodePlacement( cmd, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
		[cmd commit];
		[cmd waitUntilCompleted];
		pp.waitForCompletedReadback();

		auto diff = pp.pollInnerRingDiff( registry, onSpawn, onDespawn );
		require( diff.has_value(), "Expected completed double-buffered readback diff" );
		return *diff;
	};

	// Step 1: Enter origin inner ring -> spawns physics, interactable, and audio ECS entities
	const auto diff1 = stepAtPlayer( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	require( !diff1.spawned.empty() && diff1.despawned.empty(), "Step 1 must spawn inner-ring ECS entities" );
	require( registry.size() == diff1.liveCount, "Registry size must match live inner-ring entity count" );

	uint32_t colliders = 0, interactables = 0, emitters = 0;
	std::unordered_set<uint64_t> originStableIds;
	for ( const auto& ev : diff1.spawned ) {
		originStableIds.insert( ev.stableId );
		require( registry.alive( ev.entity ) && registry.has<ProceduralTransformComponent>( ev.entity ),
				 "Spawned ECS entity missing ProceduralTransformComponent" );
		if ( registry.has<ProceduralPhysicsColliderComponent>( ev.entity ) ) {
			++colliders;
		}
		if ( registry.has<ProceduralInteractableComponent>( ev.entity ) ) {
			++interactables;
		}
		if ( registry.has<ProceduralAudioEmitterComponent>( ev.entity ) ) {
			++emitters;
		}
	}
	require( colliders > 0 && interactables > 0 && emitters > 0,
			 "Expected collider, interactable, and audio emitter ECS entities in inner ring" );

	// Step 2: Stay stationary (next double-buffer slot!) -> 0 spawns, 0 despawns, 100% kept!
	const auto diff2 = stepAtPlayer( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	require( diff2.spawned.empty() && diff2.despawned.empty() && diff2.keptCount == diff1.liveCount,
			 "Stationary frame must produce zero ECS spawn/despawn churn" );

	// Step 3: Move 50m away -> all origin entities despawn cleanly, new ring entities spawn!
	const auto diff3 = stepAtPlayer( simd_make_float3( 5000.0f, 0.0f, 0.0f ) );
	require( diff3.despawned.size() == originStableIds.size(),
			 "Moving 50m away must despawn every previous inner-ring entity" );
	for ( const auto& ev : diff3.despawned ) {
		require( !registry.alive( ev.entity ), "Despawned ECS entity must be destroyed in Registry" );
	}
	require( !diff3.spawned.empty() && registry.size() == diff3.liveCount,
			 "New ring must spawn fresh ECS entities" );

	// Step 4: Return to origin -> exact same deterministic stableIds respawn!
	const auto diff4 = stepAtPlayer( simd_make_float3( 0.0f, 0.0f, 0.0f ) );
	std::unordered_set<uint64_t> returnedIds;
	for ( const auto& ev : diff4.spawned ) {
		returnedIds.insert( ev.stableId );
	}
	require( returnedIds == originStableIds,
			 "Returning to origin must deterministically respawn the exact same stableIds!" );
	require( spawnCallbackCount > 0 && despawnCallbackCount > 0,
			 "Streaming diff callbacks must fire on spawn and despawn" );

	pp.clearInnerRingEntities( registry );
	require( registry.size() == 0, "clearInnerRingEntities must leave Registry empty" );

	std::printf( "[PASS] Test 6: Double-buffered diff-emitting GPU->CPU readback & ECS lifecycle "
				 "(origin=%u [%u col, %u int, %u aud], 0 churn stationary, clean despawn & exact return)\n",
				 diff1.liveCount, colliders, interactables, emitters );
}

// ----------------------------------------------------------------------------
// Test 7: Live Apple Silicon GPU Execution Time Benchmarks
//   Hard budget: <200 us visibility, <250 us placement (Decima)
//   M5 Max roofline targets: <15 us GPU visibility culling, <30 us GPU procedural placement
// ----------------------------------------------------------------------------
void testGpuPerformanceBenchmarks( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> visLib,
								   id<MTLLibrary> placeLib, const TestEnvironmentTextures& env ) {
	// 1. Visibility Culling Benchmark: 16,384 instances + 512x256 Hi-Z + SIMD compaction + ICB
	{
		TestCubeMesh cube;
		cube.build( gpu );

		GpuVisibilityPipeline vis;
		GpuVisibilityPipeline::Config cfg{};
		cfg.maxInstances = 16384;
		cfg.maxSetups = 8;
		cfg.maxObjects = 64;
		cfg.hiZWidth = 512;
		cfg.hiZHeight = 256;
		cfg.enableICB = true;
		vis.initialize( gpu, visLib, cfg );
		vis.bindIndexBuffer( cube.indices );

		QuerySetup setup{};
		setup.indexCount = cube.indexCount;
		setup.drawArgsIndex = 0u;
		const std::vector<QuerySetup> setups = { setup };

		std::vector<QueryObject> objs( 1 );
		objs[0].localTransform = matrix_identity_float4x4;
		objs[0].prevLocalTransform = matrix_identity_float4x4;

		std::vector<QueryInstance> insts( 16384 );
		for ( uint32_t i = 0; i < 16384; ++i ) {
			const double x = 400.0 + double( i % 128 ) * 120.0;
			const double y = double( int( i / 128 ) - 64 ) * 120.0;
			insts[i] =
				makeBoxInstance( x, y, 0.0, simd_make_float3( 35.0f, 35.0f, 35.0f ), 0u, 0u, kVisFilterMain );
		}

		// Populate empty prevHiZ
		MTLTextureDescriptor* dDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:512
															  height:256
														   mipmapped:NO];
		dDesc.storageMode = MTLStorageModeShared;
		dDesc.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> emptyDepth = [gpu newTextureWithDescriptor:dDesc];
		std::vector<float> zeros( 512u * 256u, 0.0f );
		[emptyDepth replaceRegion:MTLRegionMake2D( 0, 0, 512, 256 )
					  mipmapLevel:0
						withBytes:zeros.data()
					  bytesPerRow:512 * sizeof( float )];

		{
			id<MTLCommandBuffer> initCmd = [queue commandBuffer];
			vis.uploadScene( initCmd, insts, setups, objs );
			vis.seedAllPreviousVisible( initCmd, 16384u );
			vis.encodeHiZ( initCmd, emptyDepth, true );
			[initCmd commit];
			[initCmd waitUntilCompleted];
		}

		VisibilityFrameUniforms u{};
		u.viewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj( simd_make_float3( 1.0f, 0.0f, 0.0f ),
																		1.0f, 16.0f / 9.0f, 20.0f, 30000.0f );
		u.prevViewProj = u.viewProj;
		GpuVisibilityPipeline::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
		u.viewportSizePx = simd_make_float2( 1920.0f, 1080.0f );
		u.passFilterMask = kVisFilterMain;
		u.instanceCount = 16384u;
		u.lodBias = 1.0f;
		u.setupCount = 1u;
		u.minSubPixelExtentPx = 1.0f;
		u.prevHiZAvailable = 1u;

		const auto profile = VisibilityPassProfile::mainPass( true );
		std::vector<double> gpuMicros;
		gpuMicros.reserve( 20 );
		for ( int iter = 0; iter < 25; ++iter ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			vis.encodePhase1Cull( cmd, u, profile );
			[cmd commit];
			[cmd waitUntilCompleted];
			if ( iter >= 5 ) {
				const double us = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1e6;
				if ( us > 0.0 ) {
					gpuMicros.push_back( us );
				}
			}
		}
		std::sort( gpuMicros.begin(), gpuMicros.end() );
		require( !gpuMicros.empty(), "Expected valid GPU timing samples for visibility benchmark" );
		const double medianUs = gpuMicros[gpuMicros.size() / 2];
		const double minUs = gpuMicros.front();
		std::printf( "[BENCH] GPU Visibility (16,384 inst, 512x256 Hi-Z + Cone + SubPx + SIMD + ICB): "
					 "median = %.1f us, min = %.1f us (budget < 200 us, roofline < 15 us)\n",
					 medianUs, minUs );
		require( medianUs < 200.0, "GPU Visibility culling exceeded 200 us target!" );
	}

	// 2. Procedural Placement Benchmark: 4-layer hierarchical placement with frustum cell culling
	{
		ProceduralPlacementPipeline pp;
		ProceduralPlacementPipeline::Config cfg{};
		cfg.gridRes = 32;
		cfg.maxActiveCells = 64;
		cfg.maxLayers = 4;
		cfg.maxTotalInstances = 65536;
		cfg.maxReadback = 1024;
		pp.initialize( gpu, placeLib, cfg );

		PlacementLayerDesc boulders = makeBaseLayer(
			0u, kPlacementWritesExclusion | kPlacementWritesMicroclimate | kPlacementPhysicsCollider, 0u,
			8192u );
		boulders.baseDensity = 0.14f;
		boulders.footprintRadiusCm = 70.0f;
		boulders.exclusionRadiusCm = 100.0f;
		boulders.canopyRadiusCm = 160.0f;
		boulders.ditherMask = 3u;
		boulders.ditherSlot = 0u;

		PlacementLayerDesc trees = makeBaseLayer(
			1u, kPlacementReadsExclusion | kPlacementWritesExclusion | kPlacementWritesMicroclimate, 8192u,
			8192u );
		trees.baseDensity = 0.12f;
		trees.footprintRadiusCm = 60.0f;
		trees.exclusionRadiusCm = 90.0f;
		trees.canopyRadiusCm = 200.0f;
		trees.ditherMask = 3u;
		trees.ditherSlot = 1u;

		PlacementLayerDesc ferns = makeBaseLayer(
			2u, kPlacementReadsExclusion | kPlacementReadsMicroclimate | kPlacementGameplayInteractive, 16384u,
			24576u );
		ferns.baseDensity = 0.70f;
		ferns.shadeAffinity = 0.7f;
		ferns.windLeanStrength = 0.25f;
		ferns.ditherMask = 3u;
		ferns.ditherSlot = 2u;

		PlacementLayerDesc grass =
			makeBaseLayer( 3u, kPlacementReadsExclusion | kPlacementReadsMicroclimate, 40960u, 24576u );
		grass.baseDensity = 0.85f;
		grass.shadeAffinity = -0.6f;
		grass.windLeanStrength = 0.35f;
		grass.ditherMask = 3u;
		grass.ditherSlot = 3u;

		const std::vector<PlacementLayerDesc> layers = { boulders, trees, ferns, grass };
		pp.setLayers( layers );

		PlacementFrameUniforms u{};
		u.viewProj = GpuVisibilityPipeline::makeCameraRelativeViewProj( simd_make_float3( 1.0f, 0.0f, 0.0f ),
																		1.2f, 16.0f / 9.0f, 20.0f, 20000.0f );
		GpuVisibilityPipeline::extractFrustumPlanes( u.viewProj, u.frustumPlanes );
		u.cameraPosCm = simd_make_float3( 0.0f, 0.0f, 250.0f );
		u.playerPosCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
		u.terrainOriginCm = env.originCm;
		u.terrainInvExtentCm = 1.0f / env.extentCm;
		u.windDirXY = simd_make_float2( 1.0f, 0.0f );
		u.cellSizeCm = 1600.0f;
		u.maxGlobalDistanceCm = 6400.0f;
		u.innerRingKeepRadiusCm = 1200.0f;
		u.terrainMinZCm = -200.0f;
		u.terrainMaxZCm = 200.0f;
		u.windStrength = 0.8f;
		u.ambientMoisture = 0.5f;
		u.worldSeed = 0xDECA0006u;
		u.enableHiZ = 0u;
		u.enableFrustumCull = 1u;
		ProceduralPlacementPipeline::fillCandidateWindow( u );

		// 16-pass back-to-back GPU warmup so Apple Silicon exits idle P-state before timing.
		{
			id<MTLCommandBuffer> lastWarmup = nil;
			for ( int w = 0; w < 16; ++w ) {
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				pp.encodePlacement( cmd, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
				[cmd commit];
				lastWarmup = cmd;
			}
			[lastWarmup waitUntilCompleted];
		}

		// 32 back-to-back GPU-timestamped command buffers (pure hardware GPUStartTime/GPUEndTime
		// without inter-commit CPU idle downclock artifacts, plus amortized wall time per pass).
		constexpr size_t kTimedPasses = 32;
		std::array<id<MTLCommandBuffer>, kTimedPasses> timedCmds{};
		for ( size_t iter = 0; iter < kTimedPasses; ++iter ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			pp.encodePlacement( cmd, u, env.terrainHeightNormal, env.biomeSplat, env.roadRiverSdf );
			timedCmds[iter] = cmd;
		}

		const auto wallStart = std::chrono::steady_clock::now();
		for ( size_t iter = 0; iter < kTimedPasses; ++iter ) {
			[timedCmds[iter] commit];
		}
		[timedCmds.back() waitUntilCompleted];
		const auto wallEnd = std::chrono::steady_clock::now();
		pp.waitForCompletedReadback();

		const double wallUs = std::chrono::duration<double, std::micro>( wallEnd - wallStart ).count();
		const double wallAvgUs = wallUs / double( kTimedPasses );

		std::vector<double> gpuMicros;
		gpuMicros.reserve( kTimedPasses );
		for ( size_t iter = 0; iter < kTimedPasses; ++iter ) {
			const double us = ( timedCmds[iter].GPUEndTime - timedCmds[iter].GPUStartTime ) * 1e6;
			if ( us > 0.0 ) {
				gpuMicros.push_back( us );
			}
		}
		std::sort( gpuMicros.begin(), gpuMicros.end() );
		require( !gpuMicros.empty(), "Expected valid GPU timing samples for placement benchmark" );
		const double medianUs = gpuMicros[gpuMicros.size() / 2];
		const double minUs = gpuMicros.front();
		std::printf( "[BENCH] GPU Procedural Placement (4 layers, 16x16 tiled SRAM mega-kernel, "
					 "exclusion + microclimate + Owen-Sobol/R2 + readback): median = %.1f us, "
					 "min = %.1f us, wall = %.1f us (budget < 250 us, roofline < 30 us)\n",
					 medianUs, minUs, wallAvgUs );
		require( medianUs < 250.0, "GPU Procedural Placement exceeded 250 us target!" );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "Metal device required for GpuVisibilityPlacementTest" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "Failed to create Metal command queue" );

		std::printf( "Running Wave 6 GPU Visibility & Procedural Placement tests on: %s\n",
					 gpu.name.UTF8String );

		// Compile live Metal shaders directly from Wave 6 deliverables with safe math + fast fp32
		const std::string visSrc = readShaderFile( "OrraMetal/Engine/Render/Visibility/GpuVisibility.h" ) +
								   readShaderFile( "OrraMetal/Engine/Render/Visibility/GpuVisibility.metal" );
		const std::string placeSrc =
			readShaderFile( "OrraMetal/Engine/World/Placement/ProceduralPlacement.h" ) +
			readShaderFile( "OrraMetal/Engine/World/Placement/ProceduralPlacement.metal" );

		id<MTLLibrary> visLib = compileMetalLibrary( gpu, visSrc, "Failed to compile GpuVisibility.metal" );
		id<MTLLibrary> placeLib =
			compileMetalLibrary( gpu, placeSrc, "Failed to compile ProceduralPlacement.metal" );

		TestEnvironmentTextures env;
		env.build( gpu, 128 );

		testHiZConservativeMin( gpu, queue, visLib );
		testScaledDepth( gpu, queue, visLib );
		testTwoPhaseOcclusionAndICB( gpu, queue, visLib );
		testVisibilityFeaturesAndSimdCompaction( gpu, queue, visLib );
		testPlacementDeterminismAndBlueNoise( gpu, queue, placeLib, env );
		testHierarchicalExclusionDitheringMicroclimate( gpu, queue, placeLib, env );
		testInnerRingReadbackAndEcsLifecycle( gpu, queue, placeLib, env );
		testGpuPerformanceBenchmarks( gpu, queue, visLib, placeLib, env );

		// Verify ProceduralPlacementConfig::loadDefaultConfig matches C++ defaults 1-to-1!
		{
			engine::core::ConfigRegistry reg{};
			auto ppCfgRes = ProceduralPlacementConfig::loadDefaultConfig( reg );
			require( static_cast<bool>( ppCfgRes ), "ProceduralPlacementConfig::loadDefaultConfig failed!" );
			const ProceduralPlacementConfig defs{};
			const auto& loaded = *ppCfgRes.value();
			require( loaded.gridRes == defs.gridRes && loaded.maxActiveCells == defs.maxActiveCells &&
						 loaded.maxLayers == defs.maxLayers && loaded.maxLayers == 8u &&
						 loaded.maxTotalInstances == defs.maxTotalInstances &&
						 loaded.maxReadback == defs.maxReadback && loaded.maxReadback == 4096u,
					 "ProceduralPlacementConfig defaults must match procedural_placement_config.json 1-to-1!" );
		}

		std::printf( "ALL WAVE 6 GPU VISIBILITY & PROCEDURAL PLACEMENT TESTS PASSED.\n" );
		return 0;
	}
}
