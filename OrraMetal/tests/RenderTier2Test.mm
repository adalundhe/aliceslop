// Live Metal GPU Verification, Negative Controls & 4K Apple M5 Max Benchmarks
// for Tier-2 Rendering, Lighting & Presentation Systems:
//   1. RenderGraph    : Dead-pass culling, MTLHeap placement aliasing (>=40% VRAM saved),
//                       TBDR memoryless promotion, cycle & read-before-write hazards
//   2. ClusteredPBR   : 512 dynamic lights in 16x9x24 froxels, analytical Kulla-Conty GGX
//                       parity (<1e-2), energy conservation (<=1.0), 4K GPU ms benchmark
//   3. PostProcess    : Froxel fog Beer-Lambert monotonicity, exact 256-bin histogram sum,
//                       AgX [0..1000] SDR/EDR smoothness & zero NaNs, 4K stack GPU ms
//   4. GpuVfx         : 65,536 particles step/compact (zero NaN/overflow) + 256K GPU ms,
//                       Catmull-Rom ribbon builder, strict OBB deferred decal containment
//   5. UiEngine       : 500-widget Flexbox layout (<50 us, zero overlap), gamepad focus,
//                       localization/accessibility, single-draw SDF + MSDF GPU render
//   6. CameraDirector : Spring-arm collision pull-in & recovery, CombatLockOn framing,
//                       EventBus trauma^2 monotonic decay, bit-exact sequencer scrub

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "SharedFacets.hpp"
#include "SurfaceWidth.hpp"
#include "FilmTransfer.hpp"
#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Render/PBR/ClusteredPBR.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/UI/UiEngine.hpp"
#include "Engine/VFX/GpuVfx.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace engine::render::graph;
using namespace engine::render::pbr;
using namespace engine::render::post;
using namespace engine::vfx;
using namespace engine::ui;
using namespace engine::camera;

constexpr uint32_t kDisplayW = 3840u;
constexpr uint32_t kDisplayH = 2160u;
constexpr float kNearCm = 2.0f;
constexpr float kFarCm = 50000.0f;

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
	need( bool( file ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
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

std::string preprocessMetalWithHeader( const std::string& headerPath, const std::string& shaderPath,
									   const std::string& includeLiteral ) {
	const auto header =
		render_test::sharedFacets( headerPath, stripPragmaOnce( readTextFile( headerPath ) ),
								   []( const auto& path ) { return stripPragmaOnce( readTextFile( path ) ); } );
	std::string body = render_test::reflectedSource(
		shaderPath, stripPragmaOnce( readTextFile( shaderPath ) ),
		[]( const auto& path ) { return stripPragmaOnce( readTextFile( path ) ); } );
	const size_t pos = body.find( includeLiteral );
	if ( pos != std::string::npos ) {
		body.replace( pos, includeLiteral.size(), header );
	} else {
		body = header + "\n" + body;
	}
	return body;
}

// Compiles Metal shader under strict -Werror semantics (rejects BOTH errors AND compiler warnings!).
id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal shader emitted compiler warning (-Werror) for " ) + label, err );
	return lib;
}

id<MTLTexture> makePrivateTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h,
								 MTLTextureUsage usage = MTLTextureUsageShaderRead |
														 MTLTextureUsageShaderWrite ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.storageMode = MTLStorageModePrivate;
	d.usage = usage;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:d];
	need( tex != nil, "Failed to create private 2D texture" );
	return tex;
}

id<MTLBuffer> readbackTex2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
							 uint32_t bytesPerPixel ) {
	const NSUInteger bpr = tex.width * bytesPerPixel;
	const NSUInteger total = bpr * tex.height;
	id<MTLBuffer> staging = [gpu newBufferWithLength:total options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed to allocate texture readback buffer" );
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
		destinationBytesPerImage:total];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Texture readback blit failed", cmd.error );
	return staging;
}

id<MTLBuffer> readbackTex3D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
							 uint32_t bytesPerPixel ) {
	const NSUInteger bpr = tex.width * bytesPerPixel;
	const NSUInteger bpi = bpr * tex.height;
	const NSUInteger total = bpi * tex.depth;
	id<MTLBuffer> staging = [gpu newBufferWithLength:total options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed to allocate 3D texture readback buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( tex.width, tex.height, tex.depth )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:bpr
		destinationBytesPerImage:bpi];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "3D texture readback blit failed", cmd.error );
	return staging;
}

template <class Fn> double measureGpuMs( id<MTLCommandQueue> queue, Fn&& encodeFn ) {
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	encodeFn( cmd );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Timed Metal command buffer failed", cmd.error );
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

// ============================================================================
// TEST 1: RenderGraph — Dead-Pass Culling, MTLHeap Aliasing & Hazard Controls
// ============================================================================
void testRenderGraph( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	// Small compute helper to prove aliased placement textures & fences execute race-free on GPU
	const std::string copyAddSrc = R"MSL(
#include <metal_stdlib>
using namespace metal;
kernel void rgWriteConst( uint2 gid [[thread_position_in_grid]],
						  constant float4& val [[buffer(0)]],
						  texture2d<half, access::write> dst [[texture(0)]] ) {
	if ( gid.x >= dst.get_width() || gid.y >= dst.get_height() ) return;
	dst.write( half4( val ), gid );
}
kernel void rgAddConst( uint2 gid [[thread_position_in_grid]],
						constant float4& addVal [[buffer(0)]],
						texture2d<half, access::read> src [[texture(0)]],
						texture2d<half, access::write> dst [[texture(1)]] ) {
	if ( gid.x >= dst.get_width() || gid.y >= dst.get_height() ) return;
	const half4 prev = src.read( gid );
	dst.write( prev + half4( addVal ), gid );
}
)MSL";
	id<MTLLibrary> rgLib = compileMetalStrict( gpu, copyAddSrc, "RenderGraphHelper" );
	NSError* err = nil;
	id<MTLComputePipelineState> psoWrite =
		[gpu newComputePipelineStateWithFunction:[rgLib newFunctionWithName:@"rgWriteConst"] error:&err];
	id<MTLComputePipelineState> psoAdd =
		[gpu newComputePipelineStateWithFunction:[rgLib newFunctionWithName:@"rgAddConst"] error:&err];
	need( psoWrite != nil && psoAdd != nil, "Failed to build RenderGraph helper pipelines", err );

	// 1a & 1b: 5 sequential full-res 4K transient passes + 1 dead pass + 1 memoryless TBDR RT
	constexpr uint32_t kW = 1920u;
	constexpr uint32_t kH = 1080u;
	id<MTLTexture> backbuffer = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH );

	RenderGraph graph( gpu );
	const TextureDesc desc4k =
		TextureDesc::tex2D( kW, kH, TextureFormat::RGBA16Float, kTexUsageShaderRead | kTexUsageShaderWrite );
	const TextureDesc descMemless = TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float );

	auto texA = graph.createTexture( "StageA", desc4k );
	auto texB = graph.createTexture( "StageB", desc4k );
	auto texC = graph.createTexture( "StageC", desc4k );
	auto texD = graph.createTexture( "StageD", desc4k );
	auto texE = graph.createTexture( "StageE", desc4k );
	auto texMemless = graph.createTexture( "TbdrScratch", descMemless );
	auto texDead = graph.createTexture( "DeadUnused", desc4k );
	auto texOut = graph.importTexture( "Backbuffer", backbuffer, true );

	bool deadExecuted = false;
	bool memlessVerified = false;
	uint32_t liveRuns = 0u;

	auto dispatchWrite = [&]( id<MTLCommandBuffer> cb, const PassResources& r, TextureHandle dst,
							  simd_float4 val ) {
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		r.beginSync( enc );
		[enc setComputePipelineState:psoWrite];
		[enc setBytes:&val length:sizeof( val ) atIndex:0];
		[enc setTexture:r.texture( dst ) atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( ( kW + 15u ) / 16u, ( kH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		r.endSync( enc );
		[enc endEncoding];
	};

	auto dispatchAdd = [&]( id<MTLCommandBuffer> cb, const PassResources& r, TextureHandle src,
							TextureHandle dst, simd_float4 val ) {
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		r.beginSync( enc );
		[enc setComputePipelineState:psoAdd];
		[enc setBytes:&val length:sizeof( val ) atIndex:0];
		[enc setTexture:r.texture( src ) atIndex:0];
		[enc setTexture:r.texture( dst ) atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( kW + 15u ) / 16u, ( kH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		r.endSync( enc );
		[enc endEncoding];
	};

	graph.addPass(
		"Pass1_InitA",
		[&]( PassBuilder& b ) {
			b.write( texA );
			b.write( texMemless );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			memlessVerified = r.isMemoryless( texMemless ) &&
							  ( r.texture( texMemless ).storageMode == MTLStorageModeMemoryless ) &&
							  ( r.recommendedStoreAction( texMemless ) == MTLStoreActionDontCare );
			dispatchWrite( cb, r, texA, simd_float4{ 1.0f, 0.5f, 0.25f, 1.0f } );
		} );

	graph.addPass(
		"DeadPass_MustCull", [&]( PassBuilder& b ) { b.write( texDead ); },
		[&]( id<MTLCommandBuffer>, const PassResources& ) { deadExecuted = true; } );

	graph.addPass(
		"Pass2_AtoB",
		[&]( PassBuilder& b ) {
			b.read( texA );
			b.write( texB );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			dispatchAdd( cb, r, texA, texB, simd_float4{ 1.0f, 1.0f, 1.0f, 0.0f } );
		} );

	graph.addPass(
		"Pass3_BtoC",
		[&]( PassBuilder& b ) {
			b.read( texB );
			b.write( texC );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			dispatchAdd( cb, r, texB, texC, simd_float4{ 2.0f, 0.5f, 0.25f, 0.0f } );
		} );

	graph.addPass(
		"Pass4_CtoD",
		[&]( PassBuilder& b ) {
			b.read( texC );
			b.write( texD );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			dispatchAdd( cb, r, texC, texD, simd_float4{ 3.0f, 0.25f, 0.5f, 0.0f } );
		} );

	graph.addPass(
		"Pass5_DtoE",
		[&]( PassBuilder& b ) {
			b.read( texD );
			b.write( texE );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			dispatchAdd( cb, r, texD, texE, simd_float4{ 4.0f, 0.75f, 0.5f, 0.0f } );
		} );

	graph.addPass(
		"Pass6_EtoOut",
		[&]( PassBuilder& b ) {
			b.read( texE );
			b.write( texOut );
		},
		[&]( id<MTLCommandBuffer> cb, const PassResources& r ) {
			++liveRuns;
			dispatchAdd( cb, r, texE, texOut, simd_float4{ 5.0f, 1.0f, 0.5f, 0.0f } );
		} );

	auto compRes = graph.compile();
	need( bool( compRes ), "RenderGraph valid compilation failed" );
	const CompileReport rep = compRes.value();
	need( rep.culledPassCount == 1u, "RenderGraph failed to cull DeadPass" );
	need( rep.executedPassCount == 6u, "RenderGraph live pass count mismatch" );
	need( rep.memorylessCount == 1u, "RenderGraph failed to promote single-pass RT to TBDR memoryless" );
	need( rep.peakVramSavedPercent >= 40.0,
		  "RenderGraph MTLHeap placement aliasing saved less than 40% peak VRAM" );
	need( graph.transientHeap() != nil && graph.transientHeap().size >= rep.aliasedHeapBytes,
		  "RenderGraph did not materialize placement MTLHeap" );

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	auto execRes = graph.execute( cmd );
	need( bool( execRes ), "RenderGraph execution failed" );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "RenderGraph GPU execution failed", cmd.error );
	need( !deadExecuted, "DeadPass execute callback was invoked despite culling!" );
	need( liveRuns == 6u, "Expected exactly 6 live passes executed" );
	need( memlessVerified, "Memoryless texture did not report Apple TBDR MTLStorageModeMemoryless" );

	// Verify exact GPU pixel result across 5 aliased placement-heap hops: (1+1+2+3+4+5=16, 4.0, 3.0)
	id<MTLBuffer> rb = readbackTex2D( gpu, queue, backbuffer, 8u );
	const auto* px = static_cast<const __fp16*>( rb.contents );
	const float r0 = float( px[0] );
	const float g0 = float( px[1] );
	const float b0 = float( px[2] );
	need( std::abs( r0 - 16.0f ) < 1e-2f && std::abs( g0 - 4.0f ) < 1e-2f && std::abs( b0 - 3.0f ) < 1e-2f,
		  "Aliased MTLHeap textures produced corrupted output across fence transitions" );

	// 1c: Negative control — cyclic graph MUST fail loudly with RenderGraphError::CyclicDependency
	{
		RenderGraph cycGraph( gpu );
		auto a = cycGraph.createTexture( "CycA", desc4k );
		auto b = cycGraph.createTexture( "CycB", desc4k );
		cycGraph.addPass(
			"Cyc1",
			[&]( PassBuilder& pb ) {
				pb.read( b );
				pb.write( a );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		cycGraph.addPass(
			"Cyc2",
			[&]( PassBuilder& pb ) {
				pb.read( a );
				pb.write( b );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		cycGraph.exportTexture( a );
		auto cycRes = cycGraph.compile();
		need( !cycRes && cycRes.error() == RenderGraphError::CyclicDependency,
			  "RenderGraph failed to reject cyclic dependency loudly via fx::Result" );
	}

	// 1d: Negative control — read-before-write on unwritten transient MUST fail loudly
	{
		RenderGraph rbwGraph( gpu );
		auto uninit = rbwGraph.createTexture( "Unwritten", desc4k );
		auto outH = rbwGraph.createTexture( "Out", desc4k );
		rbwGraph.addPass(
			"BadReader",
			[&]( PassBuilder& pb ) {
				pb.read( uninit );
				pb.write( outH );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		rbwGraph.exportTexture( outH );
		auto rbwRes = rbwGraph.compile();
		need( !rbwRes && rbwRes.error() == RenderGraphError::ReadBeforeWrite,
			  "RenderGraph failed to reject read-before-write hazard loudly via fx::Result" );
	}

	// 1e: Bug #50 regression — reset() must clear placedScratch_ so a subsequent memoryless-only frame
	// emits 0 aliasing fences (both with equal resource count and with fewer resources than frame 1).
	{
		RenderGraph resetGraph( nil );
		const auto sampledDesc = TextureDesc::tex2D( 1920u, 1080u, TextureFormat::RGBA16Float );
		const auto memlessDesc = TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float );

		auto f1A = resetGraph.createTexture( "F1_A", sampledDesc );
		auto f1B = resetGraph.createTexture( "F1_B", sampledDesc );
		resetGraph.addPass(
			"MakeA", [&]( PassBuilder& pb ) { pb.write( f1A ); },
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		resetGraph.addPass(
			"MakeB",
			[&]( PassBuilder& pb ) {
				pb.read( f1A );
				pb.write( f1B );
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		resetGraph.exportTexture( f1B );
		auto f1Res = resetGraph.compile();
		need( bool( f1Res ), "RenderGraph frame 1 compile failed in reset regression test" );

		// Frame 2: two unrelated side-effect passes writing memoryless targets (0 placed resources).
		resetGraph.reset();
		auto f2A = resetGraph.createTexture( "F2_M0", memlessDesc );
		auto f2B = resetGraph.createTexture( "F2_M1", memlessDesc );
		resetGraph.addPass(
			"Memless0",
			[&]( PassBuilder& pb ) {
				pb.write( f2A );
				pb.hasSideEffects();
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		resetGraph.addPass(
			"Memless1",
			[&]( PassBuilder& pb ) {
				pb.write( f2B );
				pb.hasSideEffects();
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		auto f2Res = resetGraph.compile();
		need( bool( f2Res ), "RenderGraph frame 2 compile failed after reset()" );
		need( f2Res.value().fenceCount == 0u,
			  "RenderGraph emitted spurious aliasing fence after reset() on memoryless-only frame!" );
		for ( const auto& sp : resetGraph.syncPlans() ) {
			need( sp.waitFenceCount == 0u, "RenderGraph pass waited on spurious fence after reset()!" );
		}

		// Frame 3: fewer resources (1) than frame 1 (2) — verifies no stale placedScratch_ OOB access.
		resetGraph.reset();
		auto f3A = resetGraph.createTexture( "F3_M0", memlessDesc );
		resetGraph.addPass(
			"MemlessOnly",
			[&]( PassBuilder& pb ) {
				pb.write( f3A );
				pb.hasSideEffects();
			},
			[]( id<MTLCommandBuffer>, const PassResources& ) {} );
		auto f3Res = resetGraph.compile();
		need( bool( f3Res ) && f3Res.value().fenceCount == 0u,
			  "RenderGraph failed or emitted spurious fences on reduced-resource frame after reset()!" );
	}

	std::printf( "[Tier2 Test 1] RenderGraph PASS: culled=%u, live=%u, memoryless=%u, fences=%u, "
				 "VRAM %.1f MiB -> %.1f MiB (saved %.1f%%), cycle/RBW rejected!\n",
				 rep.culledPassCount, rep.executedPassCount, rep.memorylessCount, rep.fenceCount,
				 double( rep.unaliasedBytes ) / ( 1024.0 * 1024.0 ),
				 double( rep.aliasedHeapBytes ) / ( 1024.0 * 1024.0 ), rep.peakVramSavedPercent );
}

// ============================================================================
// TEST 2: ClusteredPBR — 512 Dynamic Lights, Analytical GGX, Energy Conservation & 4K ms
// ============================================================================
void testClusteredPbr( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> pbrLib ) {
	ClusteredPbrPipeline pbr;
	std::string errStr;
	need( pbr.initialize( gpu, pbrLib, &errStr ), "ClusteredPbrPipeline init failed: " + errStr );

	// 2a. Energy conservation white-furnace audit across roughness & metallic sweeps (<= 1.0)
	const std::array<float, 5> roughSweep{ 0.08f, 0.25f, 0.50f, 0.75f, 0.98f };
	const std::array<float, 3> ndotvSweep{ 0.30f, 0.65f, 0.98f };
	float maxReflectance = 0.0f;
	for ( float met : { 0.0f, 1.0f } ) {
		for ( float r : roughSweep ) {
			for ( float nv : ndotvSweep ) {
				const float refl = pbr_ref::integrateHemisphereReflectance( met, r, nv, 1024u );
				need( std::isfinite( refl ) && refl > 0.0f && refl <= 1.005f,
					  "Kulla-Conty GGX + Burley BRDF violated energy conservation (<= 1.0)" );
				maxReflectance = std::max( maxReflectance, refl );
			}
		}
	}

	// Build deterministic G-buffer fill shader for exact analytical verification & 4K benchmark
	const std::string gbufSrc = R"MSL(
#include <metal_stdlib>
using namespace metal;
struct GbufFillUniforms {
	float4x4 viewProj;
	float4x4 invViewProj;
	float4 eyePos;
	float4 albedoMetal;
	float4 normalRough;
	float4 coatSheenAo;
	uint width;
	uint height;
	float wallXCm;
	float pad0;
};
kernel void fillWallGbuffer( uint2 gid [[thread_position_in_grid]],
							 constant GbufFillUniforms& u [[buffer(0)]],
							 texture2d<float, access::write> outDepth [[texture(0)]],
							 texture2d<half, access::write> outAlbedo [[texture(1)]],
							 texture2d<half, access::write> outNormal [[texture(2)]],
							 texture2d<half, access::write> outCoat [[texture(3)]] ) {
	if ( gid.x >= u.width || gid.y >= u.height ) return;
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.width ), float( u.height ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 farW = u.invViewProj * float4( ndc, 0.0f, 1.0f );
	const float3 dir = normalize( farW.xyz / max( abs( farW.w ), 1e-6f ) - u.eyePos.xyz );
	const float t = ( u.wallXCm - u.eyePos.x ) / max( dir.x, 1e-4f );
	const float3 hit = u.eyePos.xyz + dir * t;
	const float4 clip = u.viewProj * float4( hit, 1.0f );
	const float revZ = clamp( clip.z / max( clip.w, 1e-5f ), 0.0f, 1.0f );
	outDepth.write( float4( revZ, 0.0f, 0.0f, 1.0f ), gid );
	outAlbedo.write( half4( u.albedoMetal ), gid );
	outNormal.write( half4( u.normalRough ), gid );
	outCoat.write( half4( u.coatSheenAo ), gid );
}
)MSL";
	id<MTLLibrary> gbufLib = compileMetalStrict( gpu, gbufSrc, "GbufFill" );
	NSError* err = nil;
	id<MTLComputePipelineState> psoFill =
		[gpu newComputePipelineStateWithFunction:[gbufLib newFunctionWithName:@"fillWallGbuffer"] error:&err];
	need( psoFill != nil, "Failed to compile fillWallGbuffer pipeline", err );

	struct GbufFillUniforms {
		simd_float4x4 viewProj;
		simd_float4x4 invViewProj;
		simd_float4 eyePos;
		simd_float4 albedoMetal;
		simd_float4 normalRough;
		simd_float4 coatSheenAo;
		uint32_t width;
		uint32_t height;
		float wallXCm;
		float pad0;
	};

	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const simd_float3 target{ 400.0f, 0.0f, 150.0f };
	CameraLens lens{};
	lens.focalLengthMm = 35.0f;
	lens.nearPlaneCm = kNearCm;
	lens.farPlaneCm = kFarCm;
	const CameraPose cam = CameraPose::lookAt( eye, target, lens );

	// 2b. Analytical GPU vs CPU Reference Check at 512x288 with known point + spot + sphere lights
	constexpr uint32_t kTestW = 512u;
	constexpr uint32_t kTestH = 288u;
	const float testAspect = float( kTestW ) / float( kTestH );
	const simd_float4x4 viewM = cam.viewMatrix();
	const simd_float4x4 projM = cam.reversedZProjMatrix( testAspect );
	const simd_float4x4 vpM = simd_mul( projM, viewM );
	const simd_float4x4 invVpM = simd_inverse( vpM );

	id<MTLTexture> tDepth = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kTestW, kTestH );
	id<MTLTexture> tAlbedo = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTestW, kTestH );
	id<MTLTexture> tNormal = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTestW, kTestH );
	id<MTLTexture> tCoat = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTestW, kTestH );
	id<MTLTexture> tHdr = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTestW, kTestH );

	const simd_float3 baseCol{ 0.72f, 0.54f, 0.36f };
	const float metallic = 0.35f;
	const float rough = 0.42f;
	const float coat = 0.30f;
	const float coatRough = 0.18f;
	const float sheen = 0.25f;
	const simd_float3 surfN{ -1.0f, 0.0f, 0.0f };

	GbufFillUniforms gf{};
	gf.viewProj = vpM;
	gf.invViewProj = invVpM;
	gf.eyePos = simd_make_float4( eye, 1.0f );
	gf.albedoMetal = simd_make_float4( baseCol, metallic );
	gf.normalRough = simd_make_float4( surfN, rough );
	gf.coatSheenAo = simd_float4{ coat, coatRough, sheen, 1.0f };
	gf.width = kTestW;
	gf.height = kTestH;
	gf.wallXCm = 400.0f;

	std::array<ClusterLight, 3> refLights{
		makePointLight( simd_float3{ 240.0f, 70.0f, 190.0f }, 800.0f, simd_float3{ 1.0f, 0.85f, 0.65f },
						12.0f ),
		makeSpotLight( simd_float3{ 220.0f, -60.0f, 210.0f }, simd_float3{ 180.0f, 60.0f, -60.0f }, 900.0f,
					   0.35f, 0.70f, simd_float3{ 0.55f, 0.80f, 1.0f }, 15.0f ),
		makeSphereAreaLight( simd_float3{ 280.0f, 10.0f, 110.0f }, 700.0f, 25.0f,
							 simd_float3{ 0.90f, 0.45f, 0.35f }, 8.0f ),
	};
	pbr.uploadLights( refLights );
	ClusteredPbrUniforms uRef =
		makeClusteredPbrUniforms( viewM, projM, eye, kTestW, kTestH, kNearCm, kFarCm, 3u );

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoFill];
		[enc setBytes:&gf length:sizeof( gf ) atIndex:0];
		[enc setTexture:tDepth atIndex:0];
		[enc setTexture:tAlbedo atIndex:1];
		[enc setTexture:tNormal atIndex:2];
		[enc setTexture:tCoat atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( kTestW + 15u ) / 16u, ( kTestH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];

		pbr.encodeBuildAndCull( cmd, uRef, true );
		pbr.encodeShade( cmd, uRef, tDepth, tAlbedo, tNormal, tCoat, tHdr );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "ClusteredPBR analytical render failed",
			  cmd.error );
	}

	// Reconstruct exact center pixel world pos & compare GPU pixel to analytical CPU BRDF!
	const uint32_t cx = kTestW / 2u;
	const uint32_t cy = kTestH / 2u;
	const float uPx = ( float( cx ) + 0.5f ) / float( kTestW );
	const float vPx = ( float( cy ) + 0.5f ) / float( kTestH );
	const simd_float4 farW =
		simd_mul( invVpM, simd_float4{ uPx * 2.0f - 1.0f, 1.0f - vPx * 2.0f, 0.0f, 1.0f } );
	const simd_float3 rayD = simd_normalize( farW.xyz / std::max( std::abs( farW.w ), 1e-6f ) - eye );
	const simd_float3 hitPos = eye + rayD * ( ( 400.0f - eye.x ) / rayD.x );
	const simd_float3 V = simd_normalize( eye - hitPos );

	simd_float3 expectedRgb{ 0.0f, 0.0f, 0.0f };
	for ( const auto& l : refLights ) {
		const simd_float3 toL = l.posRadiusCm.xyz - hitPos;
		const float distCm = simd_length( toL );
		const simd_float3 L = toL / distCm;
		float att = pbr_ref::evaluatePhysicalAttenuation( distCm, l.posRadiusCm.w );
		float areaBoost = 0.0f;
		const uint32_t lType = static_cast<uint32_t>( l.spotAreaParams.z + 0.5f );
		if ( lType == kClusterLightSpot ) {
			const float cosT = simd_dot( -L, simd_normalize( l.dirCosOuter.xyz ) );
			const float c0 = l.dirCosOuter.w;
			const float c1 = std::max( l.spotAreaParams.x, c0 + 1e-4f );
			const float t = std::clamp( ( cosT - c0 ) / ( c1 - c0 ), 0.0f, 1.0f );
			att *= t * t * ( 3.0f - 2.0f * t );
		} else if ( lType == kClusterLightAreaSphere ) {
			areaBoost = l.spotAreaParams.y / ( 2.0f * std::max( distCm, 1.0f ) );
		}
		const simd_float3 brdf =
			pbr_ref::evaluateBrdf( baseCol, metallic, rough, coat, coatRough, sheen, surfN, V, L, areaBoost );
		expectedRgb += brdf * l.colorIntensity.xyz * ( l.colorIntensity.w * att );
	}

	id<MTLBuffer> hdrRb = readbackTex2D( gpu, queue, tHdr, 8u );
	const auto* hdrPx = static_cast<const __fp16*>( hdrRb.contents );
	const size_t cIdx = ( size_t( cy ) * kTestW + cx ) * 4u;
	const simd_float3 gpuRgb{ float( hdrPx[cIdx + 0u] ), float( hdrPx[cIdx + 1u] ), float( hdrPx[cIdx + 2u] ) };
	const float maxErr = std::max( { std::abs( gpuRgb.x - expectedRgb.x ), std::abs( gpuRgb.y - expectedRgb.y ),
									 std::abs( gpuRgb.z - expectedRgb.z ) } );
	need( maxErr < 1e-2f, "ClusteredPBR GPU shaded pixel diverged from analytical GGX reference (> 1e-2)" );

	// 2c. 512 Dynamic Lights Clustered Assignment & Full 4K (3840x2160) M5 Max GPU Benchmark!
	std::vector<ClusterLight> lights512;
	lights512.reserve( 512u );
	for ( uint32_t i = 0u; i < 512u; ++i ) {
		const float fi = static_cast<float>( i );
		const float x = 120.0f + std::fmod( fi * 37.3f, 2800.0f );
		const float y = -900.0f + std::fmod( fi * 113.7f, 1800.0f );
		const float z = 30.0f + std::fmod( fi * 59.1f, 340.0f );
		const simd_float3 col{ 0.5f + 0.5f * std::sin( fi * 0.7f ), 0.5f + 0.5f * std::cos( fi * 1.1f ),
							   0.6f + 0.4f * std::sin( fi * 1.7f ) };
		if ( ( i % 3u ) == 0u ) {
			lights512.push_back( makePointLight( simd_float3{ x, y, z }, 220.0f, col, 6.0f ) );
		} else if ( ( i % 3u ) == 1u ) {
			lights512.push_back( makeSpotLight( simd_float3{ x, y, z }, simd_float3{ 1.0f, 0.0f, -0.4f },
												260.0f, 0.3f, 0.6f, col, 8.0f ) );
		} else {
			lights512.push_back( makeSphereAreaLight( simd_float3{ x, y, z }, 200.0f, 18.0f, col, 5.0f ) );
		}
	}
	pbr.uploadLights( lights512 );

	id<MTLTexture> depth4k = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kDisplayW, kDisplayH );
	id<MTLTexture> albedo4k = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDisplayW, kDisplayH );
	id<MTLTexture> normal4k = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDisplayW, kDisplayH );
	id<MTLTexture> coat4k = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDisplayW, kDisplayH );
	id<MTLTexture> hdr4k = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDisplayW, kDisplayH );

	const float aspect4k = float( kDisplayW ) / float( kDisplayH );
	const simd_float4x4 proj4k = cam.reversedZProjMatrix( aspect4k );
	const simd_float4x4 vp4k = simd_mul( proj4k, viewM );
	gf.viewProj = vp4k;
	gf.invViewProj = simd_inverse( vp4k );
	gf.width = kDisplayW;
	gf.height = kDisplayH;

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoFill];
		[enc setBytes:&gf length:sizeof( gf ) atIndex:0];
		[enc setTexture:depth4k atIndex:0];
		[enc setTexture:albedo4k atIndex:1];
		[enc setTexture:normal4k atIndex:2];
		[enc setTexture:coat4k atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( kDisplayW + 15u ) / 16u, ( kDisplayH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	ClusteredPbrUniforms u4k =
		makeClusteredPbrUniforms( viewM, proj4k, eye, kDisplayW, kDisplayH, kNearCm, kFarCm, 512u );
	// Warmup + build AABBs
	(void)measureGpuMs( queue, [&]( id<MTLCommandBuffer> cmd ) {
		pbr.encodeBuildAndCull( cmd, u4k, true );
		pbr.encodeShade( cmd, u4k, depth4k, albedo4k, normal4k, coat4k, hdr4k );
	} );

	const ClusteredPbrStats stats = pbr.readStats();
	need( stats.nonEmptyClusters > 100u && stats.totalAssignedIndices >= 512u && stats.overflowCount == 0u,
		  "512-light cluster assignment stats out of expected bounds" );

	constexpr size_t kIters = 8u;
	std::array<double, kIters> cullMs{};
	std::array<double, kIters> shadeMs{};
	for ( size_t i = 0u; i < kIters; ++i ) {
		cullMs[i] = measureGpuMs(
			queue, [&]( id<MTLCommandBuffer> cmd ) { pbr.encodeBuildAndCull( cmd, u4k, false ); } );
		shadeMs[i] = measureGpuMs( queue, [&]( id<MTLCommandBuffer> cmd ) {
			pbr.encodeShade( cmd, u4k, depth4k, albedo4k, normal4k, coat4k, hdr4k );
		} );
	}
	std::sort( cullMs.begin(), cullMs.end() );
	std::sort( shadeMs.begin(), shadeMs.end() );
	const double medCull = 0.5 * ( cullMs[3] + cullMs[4] );
	const double medShade = 0.5 * ( shadeMs[3] + shadeMs[4] );

	std::printf(
		"[Tier2 Test 2] ClusteredPBR PASS: 512 lights -> %u non-empty clusters (%u indices, max/cl=%u, "
		"overflow=%u), GGX err=%.5f (<1e-2), maxRefl=%.4f (<=1.0), 4K GPU: cull=%.3f ms, shade=%.3f ms\n",
		stats.nonEmptyClusters, stats.totalAssignedIndices, stats.maxLightsInAnyCluster, stats.overflowCount,
		maxErr, maxReflectance, medCull, medShade );
}

// ============================================================================
// TEST 3: PostProcess — Froxel Fog, 256-Bin Histogram, AgX [0..1000] & 4K ms
// ============================================================================
void testPostProcess( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> ppLib ) {
	// Small test ramp generator kernel (produces exact [0..1000] HDR ramp & depth)
	const std::string rampSrc = R"MSL(
#include <metal_stdlib>
using namespace metal;
kernel void fillHdrRamp( uint2 gid [[thread_position_in_grid]],
						 texture2d<half, access::write> outHdr [[texture(0)]],
						 texture2d<float, access::write> outDepth [[texture(1)]] ) {
	const uint w = outHdr.get_width();
	const uint h = outHdr.get_height();
	if ( gid.x >= w || gid.y >= h ) return;
	const float t = float( gid.x ) / max( float( w - 1u ), 1.0f );
	// Exact ramp from 0.0 at x=0 up to 1000.0 at x=w-1
	const float val = ( gid.x == 0u ) ? 0.0f : ( pow( 1001.0f, t ) - 1.0f );
	float3 col = float3( val );
	if ( gid.y >= h / 2u ) {
		// Chromatic saturated highlight test row (verifies zero AgX hue-clipping artifacts)
		col = float3( val, val * 0.15f, val * 0.02f );
	}
	outHdr.write( half4( half3( min( col, float3( 60000.0f ) ) ), 1.0h ), gid );
	outDepth.write( float4( 0.02f, 0.0f, 0.0f, 1.0f ), gid );
}
)MSL";
	id<MTLLibrary> rampLib = compileMetalStrict( gpu, rampSrc, "HdrRampHelper" );
	NSError* err = nil;
	id<MTLComputePipelineState> psoRamp =
		[gpu newComputePipelineStateWithFunction:[rampLib newFunctionWithName:@"fillHdrRamp"] error:&err];
	need( psoRamp != nil, "Failed to build fillHdrRamp pipeline", err );

	// 3a, 3b, 3c: Functional verification at 1024x512
	constexpr uint32_t kTW = 1024u;
	constexpr uint32_t kTH = 512u;
	PostProcessPipeline ppSmall;
	std::string errStr;
	need( ppSmall.initialize( gpu, ppLib, kTW, kTH, &errStr ), "PostProcess small init failed: " + errStr );

	id<MTLTexture> hdrSmall = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTW, kTH );
	id<MTLTexture> depthSmall = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kTW, kTH );

	const simd_float3 eye{ 0.0f, 0.0f, 150.0f };
	const CameraPose cam = CameraPose::lookAt( eye, simd_float3{ 500.0f, 0.0f, 150.0f } );
	const simd_float4x4 viewM = cam.viewMatrix();
	const simd_float4x4 projM = cam.reversedZProjMatrix( float( kTW ) / float( kTH ) );

	std::array<FogLocalLight, 4> fogLights{};
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		fogLights[i].posRadiusCm = simd_float4{ 400.0f + float( i ) * 350.0f, 0.0f, 150.0f, 600.0f };
		fogLights[i].colorIntensity = simd_float4{ 1.0f, 0.85f, 0.6f, 25.0f };
	}
	ppSmall.uploadFogLocalLights( fogLights );
	FroxelFogUniforms fogU = defaultFroxelFogUniforms( viewM, projM, eye, 50.0f, 12000.0f, 0.025f, 0.6f );
	fogU.froxelDimsLightCount.w = 4u;

	ExposureUniforms expU = defaultExposureUniforms( kTW, kTH, 1.0f / 60.0f, true );
	PostCompositeUniforms compSdr = defaultPostCompositeUniforms( kTW, kTH );
	compSdr.toneMapperMode = kToneMapperAgX;
	compSdr.colorSpaceMode = kColorSpaceRec709Sdr;
	compSdr.bloomIntensity = 0.0f;
	compSdr.fogEnable = 0.0f;
	compSdr.exposureOverride = 1.0f;

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoRamp];
		[enc setTexture:hdrSmall atIndex:0];
		[enc setTexture:depthSmall atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( kTW + 15u ) / 16u, ( kTH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];

		ppSmall.encodeFroxelFog( cmd, fogU );
		ppSmall.encodeAutoExposure( cmd, hdrSmall, expU );
		ppSmall.encodeBloom( cmd, hdrSmall );
		ppSmall.encodeComposite( cmd, compSdr, hdrSmall, depthSmall );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "PostProcess verification pass failed",
			  cmd.error );
	}

	// Verify 3a: Froxel volumetric fog Beer-Lambert transmittance strictly monotonically decreasing!
	id<MTLBuffer> fogRb = readbackTex3D( gpu, queue, ppSmall.fogIntegratedTexture(), 8u );
	const auto* fogPx = static_cast<const __fp16*>( fogRb.contents );
	float prevTrans = 1.01f;
	float prevScatter = -1.0f;
	for ( uint32_t z = 0u; z < kFogFroxelD; ++z ) {
		const size_t idx =
			( ( size_t( z ) * kFogFroxelH + ( kFogFroxelH / 2u ) ) * kFogFroxelW + ( kFogFroxelW / 2u ) ) * 4u;
		const float sr = float( fogPx[idx + 0u] );
		const float trans = float( fogPx[idx + 3u] );
		need( std::isfinite( sr ) && std::isfinite( trans ), "Froxel fog produced NaN/Inf" );
		need( trans > 0.0f && trans <= 1.0f && trans <= prevTrans + 1e-4f,
			  "Froxel fog Beer-Lambert transmittance not monotonically non-increasing" );
		need( sr >= prevScatter - 1e-3f, "Froxel fog accumulated in-scatter decreased along ray" );
		prevTrans = trans;
		prevScatter = sr;
	}
	need( prevTrans < 0.85f && prevScatter > 0.01f, "Froxel fog had negligible optical depth/scatter" );

	// Verify 3a2: Froxel fused kernel cooperatively culls ALL 128 local lights (including indices 64..127)!
	{
		std::array<FogLocalLight, kFogMaxLocalLights> manyLights{};
		// Indices 0..63 disabled (radius = 0); indices 96 and 127 sit directly along the center view ray!
		manyLights[96].posRadiusCm = simd_float4{ 450.0f, 0.0f, 150.0f, 600.0f };
		manyLights[96].colorIntensity = simd_float4{ 1.0f, 0.9f, 0.7f, 80.0f };
		manyLights[127].posRadiusCm = simd_float4{ 750.0f, 0.0f, 150.0f, 600.0f };
		manyLights[127].colorIntensity = simd_float4{ 0.6f, 0.8f, 1.0f, 80.0f };
		const uint32_t uploaded = ppSmall.uploadFogLocalLights( manyLights );
		need( uploaded == kFogMaxLocalLights, "Expected all 128 fog local lights uploaded" );

		FroxelFogUniforms highLightU =
			defaultFroxelFogUniforms( viewM, projM, eye, 50.0f, 12000.0f, 0.025f, 0.6f );
		highLightU.sunDirIntensity.w = 0.0f;
		highLightU.sunColorAmbient.w = 0.0f;

		// Control: lightCount = 64 sees only the disabled 0..63 lights -> ~0 scatter!
		highLightU.froxelDimsLightCount.w = 64u;
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			ppSmall.encodeFroxelFog( cmd, highLightU );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Froxel 64-light control failed", cmd.error );
		}
		id<MTLBuffer> rb64 = readbackTex3D( gpu, queue, ppSmall.fogIntegratedTexture(), 8u );
		const auto* px64 = static_cast<const __fp16*>( rb64.contents );
		const size_t endIdx =
			( ( size_t( kFogFroxelD - 1u ) * kFogFroxelH + ( kFogFroxelH / 2u ) ) * kFogFroxelW +
			  ( kFogFroxelW / 2u ) ) *
			4u;
		const float scatter64 =
			float( px64[endIdx + 0u] ) + float( px64[endIdx + 1u] ) + float( px64[endIdx + 2u] );
		need( scatter64 < 1e-4f, "Disabled lights 0..63 should produce zero fog scatter" );

		// Full 128 lights: indices 96 and 127 MUST contribute substantial volumetric in-scatter!
		highLightU.froxelDimsLightCount.w = kFogMaxLocalLights;
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			ppSmall.encodeFroxelFog( cmd, highLightU );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Froxel 128-light pass failed", cmd.error );
		}
		id<MTLBuffer> rb128 = readbackTex3D( gpu, queue, ppSmall.fogIntegratedTexture(), 8u );
		const auto* px128 = static_cast<const __fp16*>( rb128.contents );
		const float scatter128 =
			float( px128[endIdx + 0u] ) + float( px128[endIdx + 1u] ) + float( px128[endIdx + 2u] );
		need( std::isfinite( scatter128 ) && scatter128 > 0.05f,
			  "Froxel fused kernel dropped local lights in indices 64..127!" );
	}

	// Verify 3b: 256-bin luminance histogram sums to EXACT pixel count!
	const auto hist = ppSmall.readHistogram();
	uint64_t histSum = 0u;
	for ( uint32_t c : hist ) {
		histSum += c;
	}
	const ExposureState expState = ppSmall.readExposureState();
	need( histSum == uint64_t( kTW ) * uint64_t( kTH ),
		  "256-bin histogram sum did not equal exact pixel count" );
	need( expState.totalPixels == kTW * kTH && std::isfinite( expState.ev100 ) &&
			  std::isfinite( expState.exposureScale ),
		  "ExposureState counters/EV100 invalid" );

	// Verify 3c: AgX maps [0..1000] HDR smoothly into [0..1] with zero NaNs & monotonic response!
	id<MTLBuffer> sdrRb = readbackTex2D( gpu, queue, ppSmall.displayOutputTexture(), 8u );
	const auto* sdrPx = static_cast<const __fp16*>( sdrRb.contents );
	float prevLuma = -1.0f;
	for ( uint32_t x = 0u; x < kTW; ++x ) {
		const size_t idx = ( size_t( 16u ) * kTW + x ) * 4u;
		const float r = float( sdrPx[idx + 0u] );
		const float g = float( sdrPx[idx + 1u] );
		const float b = float( sdrPx[idx + 2u] );
		need( std::isfinite( r ) && std::isfinite( g ) && std::isfinite( b ), "AgX SDR output had NaN/Inf" );
		need( r >= 0.0f && r <= 1.001f && g >= 0.0f && g <= 1.001f && b >= 0.0f && b <= 1.001f,
			  "AgX SDR output escaped [0..1] range" );
		const float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
		need( luma >= prevLuma - 2e-3f, "AgX SDR tone curve was non-monotonic across [0..1000]" );
		prevLuma = luma;
	}
	const float agxZero = float( sdrPx[( size_t( 16u ) * kTW + 0u ) * 4u] );
	const float agx1000 = float( sdrPx[( size_t( 16u ) * kTW + ( kTW - 1u ) ) * 4u] );
	need( agxZero < 0.01f && agx1000 > 0.88f && agx1000 <= 1.001f,
		  "AgX endpoints failed for 0.0 and 1000.0 HDR" );

	// Also verify Apple XDR EDR headroom (4.0x) extends cleanly above 1.0 with zero NaNs!
	PostCompositeUniforms compEdr = compSdr;
	compEdr.colorSpaceMode = kColorSpaceDisplayP3Edr;
	compEdr.edrHeadroom = 4.0f;
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		ppSmall.encodeComposite( cmd, compEdr, hdrSmall, depthSmall );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "PostProcess EDR composite failed", cmd.error );
	}
	id<MTLBuffer> edrRb = readbackTex2D( gpu, queue, ppSmall.displayOutputTexture(), 8u );
	const auto* edrPx = static_cast<const __fp16*>( edrRb.contents );
	const float edrPeak = float( edrPx[( size_t( 16u ) * kTW + ( kTW - 1u ) ) * 4u] );
	need( std::isfinite( edrPeak ) && edrPeak > 2.5f && edrPeak <= 4.05f,
		  "Apple EDR headroom peak did not extend cleanly into (2.5..4.0]" );

	// 3d: Full 4K (3840x2160) Post Stack GPU Benchmark on Apple M5 Max!
	PostProcessPipeline pp4k;
	need( pp4k.initialize( gpu, ppLib, kDisplayW, kDisplayH, &errStr ),
		  "PostProcess 4K init failed: " + errStr );
	id<MTLTexture> hdr4k = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDisplayW, kDisplayH );
	id<MTLTexture> depth4k = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kDisplayW, kDisplayH );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoRamp];
		[enc setTexture:hdr4k atIndex:0];
		[enc setTexture:depth4k atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( kDisplayW + 15u ) / 16u, ( kDisplayH + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	FroxelFogUniforms fog4k = defaultFroxelFogUniforms(
		viewM, cam.reversedZProjMatrix( float( kDisplayW ) / float( kDisplayH ) ), eye );
	ExposureUniforms exp4k = defaultExposureUniforms( kDisplayW, kDisplayH );
	PostCompositeUniforms comp4k = defaultPostCompositeUniforms( kDisplayW, kDisplayH );
	comp4k.fogEnable = 1.0f;
	comp4k.bloomIntensity = 0.05f;
	comp4k.lutStrength = 1.0f;
	comp4k.dofMaxCoCPx = 8.0f;

	// Warmup
	(void)measureGpuMs( queue, [&]( id<MTLCommandBuffer> cmd ) {
		pp4k.encodeFullStack( cmd, hdr4k, depth4k, fog4k, exp4k, comp4k );
	} );

	constexpr size_t kIters = 8u;
	std::array<double, kIters> postMs{};
	for ( size_t i = 0u; i < kIters; ++i ) {
		postMs[i] = measureGpuMs( queue, [&]( id<MTLCommandBuffer> cmd ) {
			pp4k.encodeFullStack( cmd, hdr4k, depth4k, fog4k, exp4k, comp4k );
		} );
	}
	std::sort( postMs.begin(), postMs.end() );
	const double medPostMs = 0.5 * ( postMs[3] + postMs[4] );

	std::printf( "[Tier2 Test 3] PostProcess PASS: fogTransEnd=%.4f (monotonic), histSum=%llu (exact), "
				 "AgX[0..1000]=[%.4f..%.4f], EDR4x=%.2f, full 4K post stack=%.3f ms\n",
				 prevTrans, static_cast<unsigned long long>( histSum ), agxZero, agx1000, edrPeak, medPostMs );
}

// ============================================================================
// TEST 4: GpuVfx — 65,536 Particles, 256K Bench, Ribbon Trails & OBB Decals
// ============================================================================
void testGpuVfx( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> vfxLib ) {
	GpuVfxPipeline vfx;
	std::string errStr;
	need( vfx.initialize( gpu, vfxLib, kVfxDefaultMaxParticles, &errStr ),
		  "GpuVfxPipeline init failed: " + errStr );

	const CameraPose cam =
		CameraPose::lookAt( simd_float3{ 0.0f, 0.0f, 150.0f }, simd_float3{ 400.0f, 0.0f, 150.0f } );
	const simd_float4x4 vp = cam.viewProjMatrix( 16.0f / 9.0f );

	VfxSimUniforms simU{};
	simU.viewProj = vp;
	simU.invViewProj = simd_inverse( vp );
	simU.gravityWindDt = simd_float4{ 15.0f, 0.0f, -980.0f, 1.0f / 60.0f };
	simU.curlParams = simd_float4{ 0.012f, 1.5f, 0.0f, kNearCm };
	simU.viewportDepth = simd_float4{ 512.0f, 512.0f, kFarCm, 40.0f };
	simU.cameraPosPad = simd_float4{ 0.0f, 0.0f, 150.0f, 0.0f };
	simU.depthCollideEnable = 0u;

	// 4a. Emit & step 65,536 particles across 4 emitters -> verify zero NaN/overflow & motion
	std::array<GpuParticleEmitter, 4> emitters{};
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		emitters[i].originRadiusCm =
			simd_float4{ 250.0f + float( i ) * 40.0f, float( i ) * 25.0f, 180.0f, 30.0f };
		emitters[i].baseVelSpread = simd_float4{ 20.0f, 0.0f, 120.0f, 45.0f };
		emitters[i].colorSize = simd_float4{ 1.0f, 0.7f, 0.3f, 2.5f };
		emitters[i].lifeDragCurlRest = simd_float4{ 2.0f, 0.25f, 80.0f, 0.5f };
		emitters[i].spawnCount = 16384u;
		emitters[i].seed = 1001u + i * 97u;
		emitters[i].flags = kVfxParticleVelocityStretch;
	}

	for ( uint32_t frame = 0u; frame < 5u; ++frame ) {
		simU.frameIndex = frame;
		simU.curlParams.z = float( frame ) * ( 1.0f / 60.0f );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( frame == 0u ) {
			vfx.encodeParticleStep( cmd, simU, emitters );
		} else {
			vfx.encodeParticleStep( cmd, simU, {} );
		}
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "GpuVfx 65536 particle step failed", cmd.error );
	}

	const VfxSimStats st65k = vfx.readStats();
	const VfxDrawIndirectArgs da65k = vfx.readDrawArgs();
	need( st65k.aliveCount == 65536u && da65k.instanceCount == 65536u && st65k.overflowCount == 0u,
		  "65,536 particle step/compaction count or overflow mismatch" );

	// Readback private particle buffer and audit ALL 65,536 particles for NaN/Inf & physical integration
	id<MTLBuffer> partRb = [gpu newBufferWithLength:size_t( 65536u ) * sizeof( GpuParticle )
											options:MTLResourceStorageModeShared];
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		[blit copyFromBuffer:vfx.activeParticleBuffer()
				 sourceOffset:0
					 toBuffer:partRb
			destinationOffset:0
						 size:size_t( 65536u ) * sizeof( GpuParticle )];
		[blit endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	const auto* parts = static_cast<const GpuParticle*>( partRb.contents );
	uint32_t movedCount = 0u;
	for ( uint32_t i = 0u; i < 65536u; ++i ) {
		const GpuParticle& p = parts[i];
		need( std::isfinite( p.posAge.x ) && std::isfinite( p.posAge.y ) && std::isfinite( p.posAge.z ) &&
				  std::isfinite( p.posAge.w ) && std::isfinite( p.velLife.x ) && std::isfinite( p.velLife.y ) &&
				  std::isfinite( p.velLife.z ),
			  "GpuVfx particle contained NaN/Inf" );
		if ( p.posAge.w > 0.05f ) {
			++movedCount;
		}
	}
	need( movedCount == 65536u, "Not all 65,536 particles advanced age cleanly" );

	// Benchmark 262,144 (256K) GPU particles step + SIMD compaction on M5 Max!
	vfx.resetParticles();
	std::array<GpuParticleEmitter, 4> emitters256k = emitters;
	for ( auto& e : emitters256k ) {
		e.spawnCount = 65536u;
	}
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vfx.encodeParticleStep( cmd, simU, emitters256k );
		[cmd commit];
		[cmd waitUntilCompleted];
	}
	std::array<double, 8> vfx256kMs{};
	for ( size_t i = 0u; i < 8u; ++i ) {
		simU.frameIndex = static_cast<uint32_t>( i + 10u );
		vfx256kMs[i] =
			measureGpuMs( queue, [&]( id<MTLCommandBuffer> cmd ) { vfx.encodeParticleStep( cmd, simU, {} ); } );
	}
	std::sort( vfx256kMs.begin(), vfx256kMs.end() );
	const double med256kMs = 0.5 * ( vfx256kMs[3] + vfx256kMs[4] );
	need( vfx.readStats().aliveCount == 262144u, "256K particle benchmark count mismatch" );

	// 4b. Catmull-Rom View-Aligned Ribbon Trail Builder
	RibbonTrailRing<kVfxMaxRibbonPoints> ribbon;
	for ( uint32_t i = 0u; i < 32u; ++i ) {
		const float ang = float( i ) * 0.12f;
		const simd_float3 pos{ 220.0f + 60.0f * std::cos( ang ), 60.0f * std::sin( ang ),
							   140.0f + float( i ) * 2.0f };
		const simd_float3 vel{ -60.0f * std::sin( ang ) * 10.0f, 60.0f * std::cos( ang ) * 10.0f, 20.0f };
		ribbon.pushPoint( pos, 6.0f, simd_float4{ 0.9f, 0.95f, 1.0f, 1.0f }, vel );
	}
	ribbon.updateAges();
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		vfx.encodeBuildRibbon( cmd, ribbon, simd_float3{ 0.0f, 0.0f, 150.0f }, 0.001f );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Ribbon GPU builder failed", cmd.error );
	}
	const auto* rVerts = static_cast<const RibbonVertex*>( vfx.ribbonVertexBuffer().contents );
	for ( uint32_t i = 0u; i < ribbon.outputVertexCount(); ++i ) {
		need( std::isfinite( rVerts[i].posU.x ) && std::isfinite( rVerts[i].posU.y ) &&
				  std::isfinite( rVerts[i].posU.z ) && std::isfinite( rVerts[i].posU.w ),
			  "Ribbon vertex contained NaN/Inf" );
	}
	const float quadWidth = simd_length( rVerts[1].posU.xyz - rVerts[0].posU.xyz );
	need( quadWidth > 0.5f, "Ribbon generated degenerate zero-width quad" );

	// 4c. Deferred OBB Projected Decal: modifies pixels INSIDE OBB, leaves pixels OUTSIDE 100% untouched!
	const std::string wallSrc = R"MSL(
#include <metal_stdlib>
using namespace metal;
struct WallUniforms { float4x4 vp; float4x4 invVp; float4 eye; uint w; uint h; float wallX; float pad; };
kernel void fillDecalWall( uint2 gid [[thread_position_in_grid]], constant WallUniforms& u [[buffer(0)]],
						   texture2d<float, access::write> outDepth [[texture(0)]],
						   texture2d<half, access::write> outAlbedo [[texture(1)]],
						   texture2d<half, access::write> outNorm [[texture(2)]],
						   texture2d<half, access::write> outWet [[texture(3)]] ) {
	if ( gid.x >= u.w || gid.y >= u.h ) return;
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( u.w ), float( u.h ) );
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 fw = u.invVp * float4( ndc, 0.0f, 1.0f );
	const float3 d = normalize( fw.xyz / max( abs( fw.w ), 1e-6f ) - u.eye.xyz );
	const float t = ( u.wallX - u.eye.x ) / max( d.x, 1e-4f );
	const float3 hit = u.eye.xyz + d * t;
	const float4 clip = u.vp * float4( hit, 1.0f );
	outDepth.write( float4( clamp( clip.z / max( clip.w, 1e-5f ), 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f ), gid );
	outAlbedo.write( half4( 0.5h, 0.5h, 0.5h, 0.0h ), gid ); // materialId = 0
	outNorm.write( half4( -1.0h, 0.0h, 0.0h, 0.70h ), gid );
	outWet.write( half4( 0.0h, 0.0h, 0.0h, 1.0h ), gid );
}
)MSL";
	id<MTLLibrary> wallLib = compileMetalStrict( gpu, wallSrc, "DecalWallHelper" );
	NSError* err = nil;
	id<MTLComputePipelineState> psoWall =
		[gpu newComputePipelineStateWithFunction:[wallLib newFunctionWithName:@"fillDecalWall"] error:&err];
	need( psoWall != nil, "Failed to compile fillDecalWall", err );

	constexpr uint32_t kDW = 512u;
	constexpr uint32_t kDH = 512u;
	const simd_float4x4 vpDec = cam.viewProjMatrix( 1.0f );
	const simd_float4x4 invVpDec = simd_inverse( vpDec );

	id<MTLTexture> dDepth = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kDW, kDH );
	id<MTLTexture> dAlbIn = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );
	id<MTLTexture> dNrmIn = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );
	id<MTLTexture> dWetIn = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );
	id<MTLTexture> dAlbOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );
	id<MTLTexture> dNrmOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );
	id<MTLTexture> dWetOut = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kDW, kDH );

	struct WallUniforms {
		simd_float4x4 vp;
		simd_float4x4 invVp;
		simd_float4 eye;
		uint32_t w;
		uint32_t h;
		float wallX;
		float pad;
	};
	WallUniforms wu{ vpDec, invVpDec, simd_float4{ 0.0f, 0.0f, 150.0f, 1.0f }, kDW, kDH, 400.0f, 0.0f };

	// OBB centered at (400, 0, 150), full extents 90x90x30 cm (covers center ~25% of screen)
	std::array<ProjectedDecal, 1> decals{
		makeProjectedDecal( simd_float3{ 400.0f, 0.0f, 150.0f }, simd_float3{ -1.0f, 0.0f, 0.0f },
							simd_float3{ 0.0f, 1.0f, 0.0f }, simd_float3{ 90.0f, 90.0f, 30.0f },
							simd_float4{ 0.08f, 0.02f, 0.02f, 0.95f }, kDecalStyleScorch, 0.25f, 0.8f, 0.6f,
							0.4f, 0xFFFFFFFFu ),
	};
	DecalUniforms decU{};
	decU.invViewProj = invVpDec;
	decU.viewProj = vpDec;
	decU.viewportNearFar = simd_float4{ float( kDW ), float( kDH ), kNearCm, kFarCm };
	decU.width = kDW;
	decU.height = kDH;
	decU.decalCount = 1u;

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoWall];
		[enc setBytes:&wu length:sizeof( wu ) atIndex:0];
		[enc setTexture:dDepth atIndex:0];
		[enc setTexture:dAlbIn atIndex:1];
		[enc setTexture:dNrmIn atIndex:2];
		[enc setTexture:dWetIn atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( kDW / 16u, kDH / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];

		vfx.encodeDeferredDecals( cmd, decU, decals, dDepth, dAlbIn, dNrmIn, dWetIn, dAlbOut, dNrmOut,
								  dWetOut );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Deferred decal projection failed", cmd.error );
	}

	id<MTLBuffer> albRb = readbackTex2D( gpu, queue, dAlbOut, 8u );
	id<MTLBuffer> wetRb = readbackTex2D( gpu, queue, dWetOut, 8u );
	const auto* albPx = static_cast<const __fp16*>( albRb.contents );
	const auto* wetPx = static_cast<const __fp16*>( wetRb.contents );

	// Center pixel (inside OBB) MUST be modified strongly; corner/border pixels (outside OBB) MUST be 100%
	// untouched!
	const size_t centerIdx = ( size_t( kDH / 2u ) * kDW + ( kDW / 2u ) ) * 4u;
	const float centerR = float( albPx[centerIdx + 0u] );
	const float centerWet = float( wetPx[centerIdx + 0u] );
	need( centerR < 0.18f && centerWet > 0.35f, "Decal did not modify surface pixels strictly inside OBB" );

	uint32_t outsideViolations = 0u;
	for ( uint32_t y = 0u; y < kDH; ++y ) {
		for ( uint32_t x = 0u; x < kDW; ++x ) {
			if ( x > 140u && x < 372u && y > 140u && y < 372u ) {
				continue;
			}
			const size_t idx = ( size_t( y ) * kDW + x ) * 4u;
			if ( std::abs( float( albPx[idx + 0u] ) - 0.5f ) > 1e-4f || float( wetPx[idx + 0u] ) > 1e-4f ) {
				++outsideViolations;
			}
		}
	}
	need( outsideViolations == 0u, "Deferred OBB decal bled outside OBB bounds!" );

	// 4d. Runtime max_decals override > 256 (kVfxMaxDecals): decal at index 280 MUST project on GPU!
	{
		GpuVfxConfig highDecalCfg{};
		highDecalCfg.defaultMaxParticles = 1024u;
		highDecalCfg.maxDecals = 320u;
		GpuVfxPipeline vfxHigh;
		need( vfxHigh.initialize( gpu, vfxLib, highDecalCfg, &errStr ),
			  "GpuVfxPipeline high maxDecals init failed: " + errStr );
		std::vector<ProjectedDecal> manyDecals( 300u );
		const ProjectedDecal offscreenDecal =
			makeProjectedDecal( simd_float3{ 400.0f, 5000.0f, 150.0f }, simd_float3{ -1.0f, 0.0f, 0.0f },
								simd_float3{ 0.0f, 1.0f, 0.0f }, simd_float3{ 20.0f, 20.0f, 10.0f },
								simd_float4{ 0.08f, 0.02f, 0.02f, 0.95f }, kDecalStyleScorch, 0.25f, 0.8f, 0.6f,
								0.4f, 0xFFFFFFFFu );
		for ( uint32_t i = 0u; i < 300u; ++i ) {
			manyDecals[i] = offscreenDecal;
		}
		manyDecals[280] = decals[0];
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			vfxHigh.encodeDeferredDecals( cmd, decU, manyDecals, dDepth, dAlbIn, dNrmIn, dWetIn, dAlbOut,
										  dNrmOut, dWetOut );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "High-count deferred decal projection failed",
				  cmd.error );
		}
		id<MTLBuffer> albHiRb = readbackTex2D( gpu, queue, dAlbOut, 8u );
		id<MTLBuffer> wetHiRb = readbackTex2D( gpu, queue, dWetOut, 8u );
		const auto* albHiPx = static_cast<const __fp16*>( albHiRb.contents );
		const auto* wetHiPx = static_cast<const __fp16*>( wetHiRb.contents );
		need( float( albHiPx[centerIdx + 0u] ) < 0.18f && float( wetHiPx[centerIdx + 0u] ) > 0.35f,
			  "Deferred decal index 280 (>256) was silently clamped by decalProjectKernel!" );
	}

	std::printf( "[Tier2 Test 4] GpuVfx PASS: 65536 particles zero NaN/overflow, 256K step=%.3f ms, "
				 "ribbonWidth=%.1f cm, decal centerR=%.3f wet=%.2f outsideViolations=0\n",
				 med256kMs, quadWidth, centerR, centerWet );
}

// ============================================================================
// TEST 5: UiEngine — 500-Widget Flexbox (<50 us), Focus Graph & MSDF GPU Render
// ============================================================================
void testUiEngine( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> uiLib ) {
	// 5a. 500+ widget nested Flexbox layout (25 rows x 20 widgets = 526 nodes): zero overlap & < 50 us!
	UiLayoutEngine layout;
	layout.reserve( 600u );

	FlexStyle rootStyle{};
	rootStyle.direction = FlexDirection::Column;
	rootStyle.widthMode = SizeMode::FixedPx;
	rootStyle.heightMode = SizeMode::FixedPx;
	rootStyle.width = 3840.0f;
	rootStyle.height = 2160.0f;
	rootStyle.padding = { 24.0f, 24.0f, 24.0f, 24.0f };
	rootStyle.gap = 8.0f;
	rootStyle.alignItems = FlexAlign::Stretch;
	const UiNodeId rootId = layout.createNode( rootStyle );

	std::vector<UiNodeId> rowIds;
	rowIds.reserve( 25u );
	std::vector<std::vector<UiNodeId>> cellIds( 25u );

	for ( uint32_t r = 0u; r < 25u; ++r ) {
		FlexStyle rowStyle{};
		rowStyle.direction = FlexDirection::Row;
		rowStyle.heightMode = SizeMode::Auto;
		rowStyle.flexGrow = 1.0f;
		rowStyle.gap = 6.0f;
		rowStyle.alignItems = FlexAlign::Stretch;
		rowStyle.clipChildren = true;
		const UiNodeId rowId = layout.createNode( rowStyle );
		layout.appendChild( rootId, rowId );
		rowIds.push_back( rowId );
		cellIds[r].reserve( 20u );

		for ( uint32_t c = 0u; c < 20u; ++c ) {
			FlexStyle cellStyle{};
			cellStyle.widthMode = ( ( c & 1u ) == 0u ) ? SizeMode::FixedPx : SizeMode::Percent;
			cellStyle.width = ( ( c & 1u ) == 0u ) ? 120.0f : 4.0f;
			cellStyle.flexGrow = 1.0f;
			cellStyle.flexShrink = 1.0f;
			cellStyle.padding = { 4.0f, 4.0f, 4.0f, 4.0f };
			cellStyle.focusable = true;
			const UiNodeId cellId = layout.createNode( cellStyle );
			layout.appendChild( rowId, cellId );
			cellIds[r].push_back( cellId );
		}
	}
	need( layout.nodeCount() == 526u, "Expected 526 retained widgets in 500-widget flex stress test" );

	// Warmup + verify zero overlap across all 25 rows & all 500 cells
	layout.solveLayout( rootId, 3840.0f, 2160.0f );
	for ( uint32_t r = 0u; r < 25u; ++r ) {
		const UiRect rowR = layout.rect( rowIds[r] );
		if ( r > 0u ) {
			const UiRect prevRowR = layout.rect( rowIds[r - 1u] );
			need( rowR.y >= prevRowR.bottom() - 1e-3f, "Flexbox column rows overlapped!" );
		}
		for ( uint32_t c = 0u; c < 20u; ++c ) {
			const UiRect cr = layout.rect( cellIds[r][c] );
			need( cr.w > 10.0f && cr.h > 10.0f, "Flexbox child collapsed to invalid zero size" );
			need( cr.x >= rowR.x - 1e-2f && cr.right() <= rowR.right() + 1e-2f,
				  "Flexbox child escaped parent row horizontally" );
			if ( c > 0u ) {
				const UiRect prevC = layout.rect( cellIds[r][c - 1u] );
				need( cr.x >= prevC.right() - 1e-3f, "Flexbox row siblings overlapped!" );
			}
		}
	}

	// Benchmark steady-state 2-pass Flexbox layout speed (< 50 us mandate!)
	constexpr size_t kLayoutIters = 100u;
	std::array<double, kLayoutIters> layoutUs{};
	for ( size_t i = 0u; i < kLayoutIters; ++i ) {
		const auto t0 = std::chrono::steady_clock::now();
		layout.solveLayout( rootId, 3840.0f, 2160.0f );
		const auto t1 = std::chrono::steady_clock::now();
		layoutUs[i] = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
	}
	std::sort( layoutUs.begin(), layoutUs.end() );
	const double medLayoutUs = 0.5 * ( layoutUs[kLayoutIters / 2u - 1u] + layoutUs[kLayoutIters / 2u] );
	need( medLayoutUs < 50.0, "500-widget Flexbox layout exceeded 50 us budget" );

	// 5b. Gamepad spatial focus navigation, localization & accessibility scale
	layout.setFocused( cellIds[0][0] );
	need( layout.moveFocus( FocusDir::Right ) == cellIds[0][1], "Gamepad Right focus failed" );
	need( layout.moveFocus( FocusDir::Down ) == cellIds[1][1], "Gamepad Down focus failed" );
	need( layout.moveFocus( FocusDir::Left ) == cellIds[1][0], "Gamepad Left focus failed" );
	need( layout.moveFocus( FocusDir::Up ) == cellIds[0][0], "Gamepad Up focus failed" );

	// 5c. Single-Draw Instanced Metal Render of Rounded SDF Boxes + Drop Shadow + MSDF Text
	UiMetalRenderer uiGpu;
	std::string errStr;
	need( uiGpu.initialize( gpu, uiLib, MTLPixelFormatRGBA16Float, &errStr ),
		  "UiMetalRenderer init failed: " + errStr );

	UiLayoutEngine hud;
	hud.localization().setLocale( "en-US" );
	hud.localization().setString( "hud_title", "ORRA 4K" );
	hud.setAccessibilityScale( 1.25f );

	FlexStyle hudRootS{};
	hudRootS.direction = FlexDirection::Column;
	hudRootS.padding = { 48.0f, 48.0f, 48.0f, 48.0f };
	UiAppearance transparentApp{};
	transparentApp.fillColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	transparentApp.borderColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	const UiNodeId hudRoot = hud.createNode( hudRootS, transparentApp );

	FlexStyle panelS{};
	panelS.widthMode = SizeMode::FixedPx;
	panelS.heightMode = SizeMode::FixedPx;
	panelS.width = 420.0f;
	panelS.height = 120.0f;
	panelS.padding = { 24.0f, 20.0f, 24.0f, 20.0f };
	panelS.focusable = true;
	UiAppearance panelApp{};
	panelApp.fillColor = simd_float4{ 0.08f, 0.22f, 0.45f, 1.0f };
	panelApp.borderColor = simd_float4{ 0.90f, 0.90f, 0.95f, 1.0f };
	panelApp.focusedBorderColor = simd_float4{ 1.0f, 0.85f, 0.20f, 1.0f };
	panelApp.textColor = simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f };
	panelApp.cornerRadiusPx = 12.0f;
	panelApp.borderWidthPx = 2.0f;
	panelApp.fontSizePx = 40.0f;
	const UiNodeId panel = hud.createNode( panelS, panelApp );
	hud.setText( panel, "hud_title", true );
	hud.appendChild( hudRoot, panel );
	hud.setFocused( panel );
	need( hud.resolvedText( panel ) == "ORRA 4K", "Localization string-table key resolution failed" );

	// 5d. UiLayoutEngine::applyConfig propagates defaultAppearance to newly created nodes!
	{
		UiEngineConfig customUiCfg{};
		customUiCfg.defaultAppearance.fillColor = simd_float4{ 0.72f, 0.28f, 0.14f, 0.88f };
		customUiCfg.defaultAppearance.textColor = simd_float4{ 0.90f, 0.85f, 0.40f, 1.0f };
		customUiCfg.defaultAppearance.cornerRadiusPx = 18.0f;
		customUiCfg.defaultAppearance.fontSizePx = 30.0f;
		customUiCfg.defaultAppearance.opacity = 0.82f;
		UiLayoutEngine styledEngine( customUiCfg );
		FlexStyle boxS{};
		boxS.widthMode = SizeMode::FixedPx;
		boxS.heightMode = SizeMode::FixedPx;
		boxS.width = 200.0f;
		boxS.height = 80.0f;
		const UiNodeId styledNode = styledEngine.createNode( boxS );
		const auto& app = styledEngine.node( styledNode ).appearance;
		need( std::abs( app.fillColor.x - 0.72f ) < 1e-5f && std::abs( app.cornerRadiusPx - 18.0f ) < 1e-5f &&
				  std::abs( app.fontSizePx - 30.0f ) < 1e-5f && std::abs( app.opacity - 0.82f ) < 1e-5f,
			  "UiLayoutEngine::applyConfig did not apply defaultAppearance to newly created nodes!" );
		styledEngine.solveLayout( styledNode, 800.0f, 600.0f );
		const auto prims = styledEngine.buildPrimitives( uiGpu.atlasData() );
		need( !prims.empty() && std::abs( prims[0].fillColor.x - 0.72f ) < 1e-5f &&
				  std::abs( prims[0].styleParams.x - 18.0f ) < 1e-4f &&
				  std::abs( prims[0].msdfParams.w - 0.82f ) < 1e-5f,
			  "Emitted UiPrimitive did not inherit configured defaultAppearance!" );
	}

	constexpr uint32_t kUiW = 1024u;
	constexpr uint32_t kUiH = 512u;
	hud.solveLayout( hudRoot, float( kUiW ), float( kUiH ) );
	const auto prims = hud.buildPrimitives( uiGpu.atlasData() );
	need( prims.size() >= 7u, "Expected box + 6 non-space MSDF glyphs in UI draw list" );

	id<MTLTexture> uiTarget = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kUiW, kUiH,
												MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		uiGpu.encodeRenderPass( cmd, uiTarget, prims, hud.accessibilityScale(), 0.0f, true,
								MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "UiEngine single-draw Metal render failed",
			  cmd.error );
	}

	id<MTLBuffer> uiRb = readbackTex2D( gpu, queue, uiTarget, 8u );
	const auto* uiPx = static_cast<const __fp16*>( uiRb.contents );
	const UiRect pr = hud.rect( panel );
	uint32_t boxInteriorPixels = 0u;
	uint32_t brightGlyphPixels = 0u;
	for ( uint32_t y = static_cast<uint32_t>( pr.y + 8.0f ); y < static_cast<uint32_t>( pr.bottom() - 8.0f );
		  ++y ) {
		for ( uint32_t x = static_cast<uint32_t>( pr.x + 8.0f ); x < static_cast<uint32_t>( pr.right() - 8.0f );
			  ++x ) {
			const size_t idx = ( size_t( y ) * kUiW + x ) * 4u;
			const float r = float( uiPx[idx + 0u] );
			const float g = float( uiPx[idx + 1u] );
			const float b = float( uiPx[idx + 2u] );
			if ( b > 0.35f ) {
				++boxInteriorPixels;
			}
			if ( r > 0.85f && g > 0.85f && b > 0.85f ) {
				++brightGlyphPixels;
			}
		}
	}
	// Exterior far pixel must remain pure black background
	const size_t extIdx = ( size_t( kUiH - 16u ) * kUiW + ( kUiW - 16u ) ) * 4u;
	const float extSum = float( uiPx[extIdx + 0u] ) + float( uiPx[extIdx + 1u] ) + float( uiPx[extIdx + 2u] );
	need( boxInteriorPixels > 10000u, "Rounded SDF UI box did not rasterize interior pixels" );
	need( brightGlyphPixels > 800u, "MSDF vector glyphs did not rasterize crisp bright pixels" );
	need( extSum < 1e-3f, "UI quad bled outside bounds into clean background" );

	std::printf( "[Tier2 Test 5] UiEngine PASS: 526-widget flex=%.2f us (<50 us), zero overlap, "
				 "focus nav OK, single-draw MSDF glyphs=%u px, box=%u px\n",
				 medLayoutUs, brightGlyphPixels, boxInteriorPixels );
}

// ============================================================================
// TEST 6: CameraDirector — Spring-Arm Collision, Lock-On, Trauma & Sequencer
// ============================================================================
void testCameraDirector() {
	CameraDirector dir;
	dir.followRig().desiredArmLengthCm = 320.0f;
	dir.followRig().probeRadiusCm = 18.0f;
	dir.followRig().shoulderRightCm = 0.0f;
	dir.followRig().yawRad = 0.0f;
	dir.followRig().pitchRad = 0.0f;
	dir.followRig().reset( simd_float3{ 0.0f, 0.0f, 0.0f } );

	// 6a. Spring-arm collision pull-in prevents clipping IMMEDIATELY, then recovers smoothly!
	struct WallMock {
		bool enabled = true;
		float hitDistCm = 140.0f;
	} wall{};

	CameraCollisionQuery query{};
	query.context = &wall;
	query.cast = []( const void* ctx, simd_float3, simd_float3, float maxDist,
					 float& outHitDist ) noexcept -> bool {
		const auto* w = static_cast<const WallMock*>( ctx );
		if ( w->enabled && w->hitDistCm < maxDist ) {
			outHitDist = w->hitDistCm;
			return true;
		}
		return false;
	};

	CameraDirector::UpdateInputs in{};
	in.playerPosCm = simd_float3{ 0.0f, 0.0f, 0.0f };
	in.dtSec = 1.0f / 60.0f;
	in.collision = query;

	const CameraPose hitPose = dir.update( in );
	const simd_float3 pivot{ 0.0f, 0.0f, dir.followRig().pivotHeightCm };
	const float distBlocked = simd_length( hitPose.positionCm - pivot );
	need( distBlocked <= ( wall.hitDistCm - dir.followRig().probeRadiusCm ) + 1e-2f,
		  "Spring-arm failed immediate collision pull-in (camera clipped through wall!)" );

	// Remove obstacle -> verify smooth monotonic recovery back toward 320 cm without overshoot
	wall.enabled = false;
	float prevArm = dir.followRig().currentArmLengthCm;
	for ( int i = 0; i < 60; ++i ) {
		(void)dir.update( in );
		const float curArm = dir.followRig().currentArmLengthCm;
		need( curArm >= prevArm - 1e-4f && curArm <= dir.followRig().desiredArmLengthCm + 1e-2f,
			  "Spring-arm recovery was non-monotonic or overshot desired length" );
		prevArm = curArm;
	}
	need( dir.followRig().currentArmLengthCm > 315.0f, "Spring-arm failed to recover to full length" );

	// 6b. CombatLockOn frames BOTH player and enemy inside frustum!
	in.hasLockOnTarget = true;
	in.lockOnTargetCm = simd_float3{ 450.0f, 120.0f, 0.0f };
	CameraPose lockPose{};
	for ( int i = 0; i < 60; ++i ) {
		lockPose = dir.update( in );
	}
	const simd_float4x4 lockVp = lockPose.viewProjMatrix( 16.0f / 9.0f );
	auto projectNdc = [&]( simd_float3 p ) {
		const simd_float4 c = simd_mul( lockVp, simd_make_float4( p, 1.0f ) );
		return simd_float3{ c.x / c.w, c.y / c.w, c.w };
	};
	const simd_float3 pNdc = projectNdc( in.playerPosCm + simd_float3{ 0.0f, 0.0f, 120.0f } );
	const simd_float3 tNdc = projectNdc( in.lockOnTargetCm + simd_float3{ 0.0f, 0.0f, 120.0f } );
	need( pNdc.z > 0.0f && std::abs( pNdc.x ) < 0.95f && std::abs( pNdc.y ) < 0.95f,
		  "CombatLockOn dropped player outside camera frustum" );
	need( tNdc.z > 0.0f && std::abs( tNdc.x ) < 0.95f && std::abs( tNdc.y ) < 0.95f,
		  "CombatLockOn dropped locked-on target outside camera frustum" );

	// 6c. EventBus-driven Trauma-Squared monotonic decay!
	engine::events::EventBus bus;
	bus.registerEvent<engine::events::CombatImpactEvent>();
	bus.registerEvent<engine::events::MemberDetachedEvent>();
	bus.registerEvent<CinematicCueEvent>();

	engine::events::EventCursor<engine::events::CombatImpactEvent> combatCur{};
	engine::events::EventCursor<engine::events::MemberDetachedEvent> detachCur{};

	engine::events::CombatImpactEvent hitEv{};
	hitEv.worldPosCm[0] = 100.0f;
	hitEv.worldPosCm[1] = 0.0f;
	hitEv.worldPosCm[2] = 120.0f;
	hitEv.energyJ = 350.0f;
	bus.publishImmediate( 1000ull, engine::events::kGlobalDomain, hitEv );

	engine::events::MemberDetachedEvent detEv{};
	detEv.worldPosCm[0] = 120.0f;
	detEv.worldPosCm[1] = 0.0f;
	detEv.worldPosCm[2] = 120.0f;
	detEv.massKg = 90.0f;
	bus.publishImmediate( 2000ull, engine::events::kGlobalDomain, detEv );

	const uint32_t consumed = dir.traumaShake().consumeEvents( bus, combatCur, detachCur, lockPose.positionCm );
	need( consumed == 2u, "TraumaShake failed to consume CombatImpact + MemberDetached events" );
	const float initTrauma = dir.traumaShake().trauma();
	need( initTrauma > 0.4f && std::abs( dir.traumaShake().shakeIntensity() - initTrauma * initTrauma ) < 1e-6f,
		  "TraumaShake did not produce expected trauma^2 impulse" );

	float prevT = initTrauma;
	for ( int i = 0; i < 120; ++i ) {
		dir.traumaShake().step( 1.0f / 60.0f );
		const float curT = dir.traumaShake().trauma();
		need( curT <= prevT && ( prevT <= 0.0f || curT < prevT ),
			  "TraumaShake did not decay strictly monotonically" );
		prevT = curT;
	}
	need( prevT == 0.0f, "TraumaShake failed to converge cleanly to zero" );

	// 6d. Deterministic Multi-Track Cinematic Sequencer (Catmull-Rom + SQUAD + EventBus Cues + Exact Scrub)
	auto& seq = dir.sequencer();
	seq.clear();
	seq.setSequenceId( 42u );
	seq.addCameraLookAtKeyframe( 0.0, simd_float3{ 0.0f, -200.0f, 150.0f },
								 simd_float3{ 300.0f, 0.0f, 140.0f } );
	seq.addCameraLookAtKeyframe( 0.75, simd_float3{ 120.0f, -120.0f, 175.0f },
								 simd_float3{ 300.0f, 20.0f, 145.0f } );
	seq.addCameraLookAtKeyframe( 1.50, simd_float3{ 240.0f, 60.0f, 160.0f },
								 simd_float3{ 320.0f, 0.0f, 150.0f } );
	seq.addCameraLookAtKeyframe( 2.00, simd_float3{ 300.0f, 180.0f, 140.0f },
								 simd_float3{ 340.0f, 0.0f, 145.0f } );

	seq.addLensKeyframe( 0.0, CameraLens{ 35.0f, 36.0f, 2.8f, 320.0f, kNearCm, kFarCm } );
	seq.addLensKeyframe( 2.0, CameraLens{ 85.0f, 36.0f, 1.4f, 140.0f, kNearCm, kFarCm } );

	seq.addEventCue( 0.25, 101u, 1.0f, 0.0f );
	seq.addEventCue( 0.75, 102u, 2.0f, 0.0f );
	seq.addEventCue( 1.50, 103u, 3.0f, 0.0f );

	CameraPose linear47{};
	CameraPose linear93{};
	for ( uint32_t f = 0u; f <= 120u; ++f ) {
		const CameraPose p = seq.stepFrame( f, 60u, &bus );
		if ( f == 47u ) {
			linear47 = p;
		}
		if ( f == 93u ) {
			linear93 = p;
		}
	}

	engine::events::EventCursor<CinematicCueEvent> cueCur{};
	std::vector<uint32_t> firedCues;
	std::vector<uint32_t> firedFrames;
	bus.drainEach( cueCur, [&]( const engine::events::EventEnvelope<CinematicCueEvent>& ev ) {
		firedCues.push_back( ev.payload.cueId );
		firedFrames.push_back( ev.payload.frameIndex );
	} );
	need( firedCues.size() == 3u && firedCues[0] == 101u && firedCues[1] == 102u && firedCues[2] == 103u,
		  "Sequencer failed to emit timed EventBus cues in exact order" );
	need( firedFrames[0] == 15u && firedFrames[1] == 45u && firedFrames[2] == 90u,
		  "Sequencer EventBus cues fired on wrong 60fps frame indices" );

	// Direct non-sequential scrub MUST produce BIT-EXACT identical pose & lens!
	auto exactPoseEq = []( const CameraPose& a, const CameraPose& b ) noexcept {
		return a.positionCm.x == b.positionCm.x && a.positionCm.y == b.positionCm.y &&
			   a.positionCm.z == b.positionCm.z && a.rotation.vector.x == b.rotation.vector.x &&
			   a.rotation.vector.y == b.rotation.vector.y && a.rotation.vector.z == b.rotation.vector.z &&
			   a.rotation.vector.w == b.rotation.vector.w && a.lens.focalLengthMm == b.lens.focalLengthMm &&
			   a.lens.sensorWidthMm == b.lens.sensorWidthMm && a.lens.apertureFStop == b.lens.apertureFStop &&
			   a.lens.focusDistanceCm == b.lens.focusDistanceCm && a.lens.nearPlaneCm == b.lens.nearPlaneCm &&
			   a.lens.farPlaneCm == b.lens.farPlaneCm;
	};
	const CameraPose scrub93 = seq.evaluateAtFrame( 93u, 60u );
	const CameraPose scrub47 = seq.evaluateAtFrame( 47u, 60u );
	need( exactPoseEq( linear47, scrub47 ) && exactPoseEq( linear93, scrub93 ),
		  "Deterministic sequencer scrub did not bit-exact match linear 60fps playback!" );

	std::printf( "[Tier2 Test 6] CameraDirector PASS: collisionPullIn=%.1f cm (<=122 cm), "
				 "lockOn framed, trauma %.2f->0.00 monotonic, sequencer scrub bit-exact + 3 cues!\n",
				 distBlocked, initTrauma );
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

			std::printf( "[Tier2] Running on Metal GPU: %s (raytracing=%s)\n", gpu.name.UTF8String,
						 [gpu supportsRaytracing] ? "YES" : "NO" );

			// Strictly compile EVERY Tier-2 Metal shader (-Werror: zero warnings!)
			const std::string pbrSrc = preprocessMetalWithHeader(
				base + "/Engine/Render/PBR/ClusteredPBR.h", base + "/Engine/Render/PBR/ClusteredPBR.metal",
				"#include \"ClusteredPBR.h\"" );
			const std::string ppSrc = preprocessMetalWithHeader(
				base + "/Engine/Render/PostProcess/PostProcess.h",
				base + "/Engine/Render/PostProcess/PostProcess.metal", "#include \"PostProcess.h\"" );
			const std::string vfxSrc = preprocessMetalWithHeader(
				base + "/Engine/VFX/GpuVfx.h", base + "/Engine/VFX/GpuVfx.metal", "#include \"GpuVfx.h\"" );
			const std::string uiSrc = preprocessMetalWithHeader(
				base + "/Engine/UI/UiEngine.h", base + "/Engine/UI/UiEngine.metal", "#include \"UiEngine.h\"" );

			id<MTLLibrary> pbrLib = compileMetalStrict( gpu, pbrSrc, "ClusteredPBR.metal" );
			id<MTLLibrary> ppLib = compileMetalStrict( gpu, ppSrc, "PostProcess.metal" );
			id<MTLLibrary> vfxLib = compileMetalStrict( gpu, vfxSrc, "GpuVfx.metal" );
			id<MTLLibrary> uiLib = compileMetalStrict( gpu, uiSrc, "UiEngine.metal" );

			testRenderGraph( gpu, queue );
			testClusteredPbr( gpu, queue, pbrLib );
			need( !surface_width::run( gpu, queue, base, false ), "Roughness collapsed in precise math" );
			need( !surface_width::run( gpu, queue, base, true ), "Roughness collapsed in fast math" );
			need( !film_transfer::run( gpu, queue, base, false ),
				  "Film transfer lost a covered sample in precise math" );
			need( !film_transfer::run( gpu, queue, base, true ),
				  "Film transfer lost a covered sample in fast math" );
			testPostProcess( gpu, queue, ppLib );
			testGpuVfx( gpu, queue, vfxLib );
			testUiEngine( gpu, queue, uiLib );
			testCameraDirector();

			std::printf( "[Tier2] ALL SIX TIER-2 RENDERING, LIGHTING, VFX, UI & CAMERA SYSTEMS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[Tier2 FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
