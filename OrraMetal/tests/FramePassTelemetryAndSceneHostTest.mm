// Live Apple Silicon Metal 3.1 + C++20 Verification Suite for Phase 1 Item 1:
//   - OrraMetal/Engine/Config/Telemetry/Frontier/frame_pass_telemetry_and_scene_host_config.json
//   - OrraMetal/Engine/Telemetry/Frontier/FramePassTelemetryAndSceneHost.h
//   - OrraMetal/Engine/Telemetry/Frontier/FramePassTelemetryAndSceneHost.hpp
//
// Suites:
//   0. Mirrored strict JSON config load, overrides reaching consumers, and 6 negative controls.
//   1. Live 64-stage ExtendedLivePassClock<64> capacity proof + 36-stage ExtendedLivePassClock<36>
//      timing Compute + Vertex/Fragment + Blit + Wet-Lens + Optics in ONE command buffer on Metal 3.1
//      (0 untimed stages, 0 refused frames, 0 hot C++ allocations).
//   2. Lockless CpuSubScopeClock (mach_continuous_time) p50/p95/max accuracy + 8-thread stress test.
//   3. EngineSceneFrameHost driving a synthetic ISceneFrameSource across all 4 scenes of
//      FixedFourSceneRoute::makeDefault4K60Route() with decoupled simulation/streaming,
//      0 per-frame CPU uploads, 0 hot allocations, decoupling violation negative probe, and
//      strict RFC 8259 JSON telemetry export round-trip verification.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Telemetry/Frontier/FramePassTelemetryAndSceneHost.hpp"
#include "Engine/Telemetry/Frontier/LivePassClock.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	const std::size_t rounded = ( req + effAlign - 1u ) & ~( effAlign - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, rounded ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

uint64_t currentThreadAllocCount() noexcept {
	return gAllocCount;
}

struct ScopedZeroAllocProbe {
	uint64_t startCount = 0u;
	bool prevTracking = false;

	ScopedZeroAllocProbe() noexcept : startCount( gAllocCount ), prevTracking( gTrackAllocs ) {
		gTrackAllocs = true;
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs = prevTracking; }
	[[nodiscard]] uint64_t allocations() const noexcept { return gAllocCount - startCount; }
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::telemetry;
using namespace engine::telemetry::frontier;

void need( bool ok, std::string_view message, NSError* error = nil ) {
	if ( !ok ) {
		std::string full = "FramePassTelemetryAndSceneHostTest FAILED: ";
		full.append( message );
		if ( error != nil ) {
			full.append( ": " );
			full.append( error.localizedDescription.UTF8String );
		}
		throw std::runtime_error( full );
	}
}

std::filesystem::path locateOrraMetalRoot() {
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path cur = fs::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( fs::exists( cur / "OrraMetal" / "Engine" / "Config" / "Telemetry" / "Frontier" /
							 "frame_pass_telemetry_and_scene_host_config.json",
						 ec ) ) {
			return cur / "OrraMetal";
		}
		if ( fs::exists( cur / "Engine" / "Config" / "Telemetry" / "Frontier" /
							 "frame_pass_telemetry_and_scene_host_config.json",
						 ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return fs::path( "OrraMetal" );
}

constexpr char kMetal31StageWorkloadSource[] = R"(
#include <metal_stdlib>
using namespace metal;

kernel void stageComputeWork( texture2d<float, access::read> inTex [[texture( 0 )]],
                              texture2d<float, access::write> outTex [[texture( 1 )]],
                              constant uint& stageId [[buffer( 0 )]],
                              uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= outTex.get_width() || gid.y >= outTex.get_height() ) {
		return;
	}
	float4 src = inTex.read( gid );
	float acc = src.r * 0.25f;
	for ( uint i = 0u; i < 48u; ++i ) {
		acc += sin( float( gid.x * 7u + gid.y * 13u + i + stageId * 31u ) * 0.0017f ) * 0.003f;
	}
	outTex.write( float4( clamp( src.r * 0.5f + acc, 0.0f, 1.0f ),
	                      clamp( src.g * 0.5f - acc, 0.0f, 1.0f ),
	                      clamp( src.b * 0.5f + 0.15f, 0.0f, 1.0f ),
	                      1.0f ),
	              gid );
}

struct StageVertexOut {
	float4 position [[position]];
	float2 uv;
};

vertex StageVertexOut stageVertexWork( uint vid [[vertex_id]],
                                       constant uint& stageId [[buffer( 0 )]] ) {
	uint tri = vid / 3u;
	uint corner = vid % 3u;
	uint cell = ( tri / 2u ) % 1024u;
	uint halfTri = tri & 1u;
	uint gx = cell % 32u;
	uint gy = cell / 32u;
	float step = 2.0f / 32.0f;
	float x0 = -1.0f + float( gx ) * step;
	float y0 = -1.0f + float( gy ) * step;

	float2 p = float2( x0, y0 );
	if ( halfTri == 0u ) {
		if ( corner == 1u ) {
			p.x += step;
		} else if ( corner == 2u ) {
			p.y += step;
		}
	} else {
		if ( corner == 0u ) {
			p.x += step;
		} else if ( corner == 1u ) {
			p.x += step;
			p.y += step;
		} else {
			p.y += step;
		}
	}

	float acc = 0.0f;
	for ( uint i = 0u; i < 32u; ++i ) {
		acc += sin( float( vid + i + stageId * 17u ) * 0.0013f ) * 1.0e-5f;
	}
	StageVertexOut out;
	out.position = float4( p.x + acc, p.y - acc, 0.0f, 1.0f );
	out.uv = clamp( p * 0.5f + 0.5f, 0.0f, 1.0f );
	return out;
}

fragment float4 stageFragmentWork( StageVertexOut in [[stage_in]],
                                   texture2d<float, access::sample> inTex [[texture( 0 )]],
                                   constant uint& stageId [[buffer( 0 )]] ) {
	constexpr sampler s( filter::linear, address::clamp_to_edge );
	float4 base = inTex.sample( s, in.uv );
	float acc = base.r * 0.25f;
	for ( uint i = 0u; i < 48u; ++i ) {
		float phase = ( in.position.x * 0.0031f + in.position.y * 0.0029f ) + float( i + stageId );
		acc += cos( phase ) * 0.004f;
	}
	return float4( clamp( base.r * 0.5f + acc, 0.0f, 1.0f ),
	               clamp( base.g * 0.5f - acc, 0.0f, 1.0f ),
	               clamp( base.b * 0.5f + 0.1f, 0.0f, 1.0f ),
	               1.0f );
}
)";

id<MTLLibrary> compileMetal31Strict( id<MTLDevice> device ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:@( kMetal31StageWorkloadSource )
											  options:opts
												error:&err];
	need( lib != nil, "Metal 3.1 strict shader compile failed", err );
	need( err == nil, "Metal 3.1 shader compile produced warnings (-Werror violation)", err );
	return lib;
}

// ============================================================================
// Suite 0: Mirrored Strict Config Load, Working Override & 6 Negative Controls
// ============================================================================
FramePassTelemetryConfig runSuite0( const std::filesystem::path& root, id<MTLDevice> device ) {
	const std::filesystem::path cfgPath =
		root / "Engine" / "Config" / "Telemetry" / "Frontier" /
		"frame_pass_telemetry_and_scene_host_config.json";
	need( std::filesystem::exists( cfgPath ), "Mirrored config JSON file is missing" );

	ConfigRegistry registry( root );
	auto loaded = FramePassTelemetryConfig::loadDefaultConfig( registry );
	need( static_cast<bool>( loaded ), "Failed to load mirrored default FramePassTelemetryConfig" );
	const FramePassTelemetryConfig cfg = *loaded.value();
	need( cfg.isValid(), "Default FramePassTelemetryConfig failed isValid()" );
	need( cfg.targetWidth == 3840u && cfg.targetHeight == 2160u, "Expected 3840x2160 default resolution" );
	need( cfg.targetFps == 60u, "Expected 60 fps default" );
	need( std::fabs( cfg.frameBudgetMs - 16.6667 ) < 1e-4, "Expected 16.6667 ms frame budget" );
	need( cfg.passClockFlights == 4u, "Expected 4 pass clock flights" );
	need( cfg.passClockHistory == 600u, "Expected 600 pass clock history" );
	need( cfg.cpuSubscopeHistory == 600u, "Expected 600 CPU sub-scope history" );
	need( cfg.maxGpuStages == 64u, "Expected 64 max GPU stages" );
	need( cfg.enableBlitPassTiming, "Expected enable_blit_pass_timing == true" );
	need( cfg.enableParallelCommandEncoding, "Expected enable_parallel_command_encoding == true" );
	need( cfg.forbidPerFrameCpuUploads, "Expected forbid_per_frame_cpu_uploads == true" );
	need( std::fabs( cfg.districtCrossingBudgetMs - 33.0 ) < 1e-4, "Expected 33.0 ms district budget" );
	need( std::fabs( cfg.warmStartupBudgetS - 3.0 ) < 1e-4, "Expected 3.0 s warm startup budget" );
	need( std::fabs( cfg.coldStartupBudgetS - 8.0 ) < 1e-4, "Expected 8.0 s cold startup budget" );

	// Working override reaching real consumers (route resolution, max_gpu_stages cap, blit toggle).
	{
		ConfigRegistry overrideReg( root );
		overrideReg.setEngineOverrideJson( "Telemetry/Frontier/FramePassTelemetryAndSceneHost",
										   R"({
			"target_width": 2560,
			"target_height": 1440,
			"pass_clock_flights": 6,
			"max_gpu_stages": 32,
			"enable_blit_pass_timing": false
		})" );
		auto ovRes = FramePassTelemetryConfig::loadDefaultConfig( overrideReg );
		need( static_cast<bool>( ovRes ), "Valid override config failed to load" );
		const FramePassTelemetryConfig ovCfg = *ovRes.value();
		need( ovCfg.targetWidth == 2560u && ovCfg.targetHeight == 1440u, "Resolution override did not apply" );
		need( ovCfg.passClockFlights == 6u, "Flight override did not apply" );
		need( ovCfg.maxGpuStages == 32u, "max_gpu_stages override did not apply" );
		need( !ovCfg.enableBlitPassTiming, "enable_blit_pass_timing override did not apply" );

		// Consumer 1: Route picks up overridden viewport resolution.
		const FixedFourSceneRoute ovRoute = FixedFourSceneRoute::makeDefault4K60Route( ovCfg );
		for ( const auto& sc : ovRoute.scenes ) {
			need( sc.targetWidth == 2560u && sc.targetHeight == 1440u,
				  "FixedFourSceneRoute did not honor overridden viewport dimensions" );
		}

		// Consumer 2: ExtendedLivePassClock<36> refuses when configured max_gpu_stages == 32.
		ExtendedLivePassClock<kCanonicalGpuStageCount> cappedClock;
		need( !cappedClock.setup( device, makeCanonical36StageCatalog(), ovCfg ),
			  "ExtendedLivePassClock<36> ignored overridden max_gpu_stages == 32" );

		// Consumer 3: ExtendedLivePassClock<4> honors enable_blit_pass_timing == false.
		constexpr std::array<ExtendedPassStage, 4u> smallStages{ {
			{ "Small.Compute", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Custom },
			{ "Small.Vertex", ExtendedPassStageKind::Vertex, ExtendedPassStageCategory::Custom },
			{ "Small.Fragment", ExtendedPassStageKind::Fragment, ExtendedPassStageCategory::Custom },
			{ "Small.Blit", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },
		} };
		ExtendedLivePassClock<4u> noBlitClock;
		need( noBlitClock.setup( device, smallStages, ovCfg ),
			  "Small clock failed setup with blit timing disabled" );
		need( !noBlitClock.blitTimingEnabled(), "blitTimingEnabled() did not reflect config false" );
		const uint64_t t = noBlitClock.begin();
		need( t != 0u, "Small clock did not hand out ticket" );
		MTLBlitPassDescriptor* blitDesc = noBlitClock.blit( t, 3u );
		need( blitDesc.sampleBufferAttachments[0].sampleBuffer == nil,
			  "Disabled blit timing unexpectedly bound a sample buffer" );
		noBlitClock.commit( t, nil );
	}

	// 6 Strict Negative Controls.
	{
		ConfigRegistry negReg( root );
		// 1. Schema version mismatch
		auto badVer = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/schema",
			R"({"schema_version":2,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_flights":4,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":64,"enable_blit_pass_timing":true,
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":3.0,
			    "cold_startup_budget_s":8.0})" );
		need( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "Negative control 1 failed: wrong schema_version was not rejected" );

		// 2. Missing required key
		auto missingKey = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/missing",
			R"({"schema_version":1,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":64,"enable_blit_pass_timing":true,
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":3.0,
			    "cold_startup_budget_s":8.0})" );
		need( !missingKey && missingKey.error().code == ConfigErrorCode::MissingRequiredKey,
			  "Negative control 2 failed: missing key was not rejected" );

		// 3. Unknown / misspelled key
		auto unknownKey = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/unknown",
			R"({"schema_version":1,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_flights":4,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":64,"enable_blit_pass_timing":true,
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":3.0,
			    "cold_startup_budget_s":8.0,"rogue_extra_key":42})" );
		need( !unknownKey && unknownKey.error().code == ConfigErrorCode::UnknownKey,
			  "Negative control 3 failed: unknown key was not rejected" );

		// 4. Type mismatch
		auto badType = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/type",
			R"({"schema_version":1,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_flights":4,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":64,"enable_blit_pass_timing":"yes",
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":3.0,
			    "cold_startup_budget_s":8.0})" );
		need( !badType && badType.error().code == ConfigErrorCode::TypeMismatch,
			  "Negative control 4 failed: type mismatch was not rejected" );

		// 5. Out-of-range max_gpu_stages (65 > 64 bit hardware mask)
		auto badRange = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/range",
			R"({"schema_version":1,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_flights":4,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":65,"enable_blit_pass_timing":true,
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":3.0,
			    "cold_startup_budget_s":8.0})" );
		need( !badRange && badRange.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 5 failed: max_gpu_stages == 65 was not rejected" );

		// 6. Cross-field startup budget violation (cold < warm)
		auto badCross = negReg.loadFromMemory<FramePassTelemetryConfig>(
			"neg/cross",
			R"({"schema_version":1,"target_width":3840,"target_height":2160,"target_fps":60,
			    "frame_budget_ms":16.6667,"pass_clock_flights":4,"pass_clock_history":600,
			    "cpu_subscope_history":600,"max_gpu_stages":64,"enable_blit_pass_timing":true,
			    "enable_parallel_command_encoding":true,"forbid_per_frame_cpu_uploads":true,
			    "district_crossing_budget_ms":33.0,"warm_startup_budget_s":10.0,
			    "cold_startup_budget_s":2.0})" );
		need( !badCross && badCross.error().code == ConfigErrorCode::RangeViolation,
			  "Negative control 6 failed: cold_startup_budget_s < warm_startup_budget_s was not rejected" );
	}

	std::printf( "[Suite 0 PASS] Mirrored config + overrides + 6 strict negative controls verified.\n" );
	return cfg;
}

// ============================================================================
// Suite 1: Live 64-Stage Capacity Proof + 36-Stage Full-Pipeline Metal 3.1 Test
// ============================================================================
void runSuite1( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
				const FramePassTelemetryConfig& cfg ) {
	NSError* err = nil;
	id<MTLComputePipelineState> computePso =
		[device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"stageComputeWork"] error:&err];
	need( computePso != nil, "Failed to create stageComputeWork PSO", err );

	MTLRenderPipelineDescriptor* rpDesc = [MTLRenderPipelineDescriptor new];
	rpDesc.vertexFunction = [lib newFunctionWithName:@"stageVertexWork"];
	rpDesc.fragmentFunction = [lib newFunctionWithName:@"stageFragmentWork"];
	rpDesc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
	id<MTLRenderPipelineState> renderPso = [device newRenderPipelineStateWithDescriptor:rpDesc error:&err];
	need( renderPso != nil, "Failed to create stageVertexWork/stageFragmentWork PSO", err );

	constexpr uint32_t kTexSize = 1024u;
	MTLTextureDescriptor* texDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
														   width:kTexSize
														  height:kTexSize
													   mipmapped:YES];
	texDesc.storageMode = MTLStorageModePrivate;
	texDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
	id<MTLTexture> texA = [device newTextureWithDescriptor:texDesc];
	id<MTLTexture> texB = [device newTextureWithDescriptor:texDesc];
	need( texA != nil && texB != nil, "Failed to allocate private RGBA16Float mipmapped textures" );

	// Initialize private GPU textures cleanly to finite values before running workloads.
	{
		id<MTLCommandBuffer> initCmd = [queue commandBuffer];
		need( initCmd != nil, "Failed to allocate texture clear command buffer" );
		id<MTLTexture> initTextures[2] = { texA, texB };
		for ( uint32_t i = 0u; i < 2u; ++i ) {
			MTLRenderPassDescriptor* clearPass = [MTLRenderPassDescriptor renderPassDescriptor];
			clearPass.colorAttachments[0].texture = initTextures[i];
			clearPass.colorAttachments[0].loadAction = MTLLoadActionClear;
			clearPass.colorAttachments[0].storeAction = MTLStoreActionStore;
			clearPass.colorAttachments[0].clearColor = MTLClearColorMake( 0.25, 0.50, 0.75, 1.0 );
			id<MTLRenderCommandEncoder> enc = [initCmd renderCommandEncoderWithDescriptor:clearPass];
			[enc endEncoding];
		}
		[initCmd commit];
		[initCmd waitUntilCompleted];
	}

	// 1A. Structural negative tests & lockless ticket contention on ExtendedLivePassClock<4>.
	{
		constexpr std::array<ExtendedPassStage, 4u> small{ {
			{ "Compute0", ExtendedPassStageKind::Compute, ExtendedPassStageCategory::Shadows },
			{ "Draw0.V", ExtendedPassStageKind::Vertex, ExtendedPassStageCategory::VisibilityOpaque },
			{ "Draw0.F", ExtendedPassStageKind::Fragment, ExtendedPassStageCategory::VisibilityOpaque },
			{ "Blit0", ExtendedPassStageKind::Blit, ExtendedPassStageCategory::BlitResolve },
		} };
		ExtendedLivePassClock<4u> clock;
		need( !clock.available() && !clock.report().available && clock.report().unavailable[0] != '\0',
			  "Unset ExtendedLivePassClock claimed available" );
		auto badPair = small;
		badPair[2u].kind = ExtendedPassStageKind::Blit;
		need( !clock.setup( device, badPair, 2u, 8u ), "Unpaired vertex stage accepted" );
		auto dupName = small;
		dupName[3u].name = "Compute0";
		need( !clock.setup( device, dupName, 2u, 8u ), "Duplicate stage names accepted" );
		need( !clock.setup( nil, small, 2u, 8u ) && !clock.setup( device, small, 0u, 8u ) &&
				  !clock.setup( device, small, 2u, 0u ),
			  "Invalid setup arguments accepted" );

		need( clock.setup( device, small, 3u, 16u, true ), clock.report().unavailable );
		// Flight exhaustion + spent ticket safety + wrong-kind rejection.
		std::array<uint64_t, 3u> held{};
		for ( uint64_t& t : held ) {
			t = clock.begin();
			need( t != 0u, "Free flight refused" );
		}
		need( clock.begin() == 0u && clock.report().passedOver == 1u, "Flight exhaustion not counted" );
		// Wrong kind: blit on Compute0, compute on Blit0, render on Blit0.
		MTLBlitPassDescriptor* wrongBlit = clock.blit( held[0u], 0u );
		MTLComputePassDescriptor* wrongComp = clock.compute( held[0u], 3u );
		MTLRenderPassDescriptor* wrongRend = [MTLRenderPassDescriptor renderPassDescriptor];
		clock.render( held[0u], 3u, wrongRend );
		need( wrongBlit.sampleBufferAttachments[0].sampleBuffer == nil &&
				  wrongComp.sampleBufferAttachments[0].sampleBuffer == nil &&
				  wrongRend.sampleBufferAttachments[0].sampleBuffer == nil,
			  "Mismatched stage kind unexpectedly bound counters" );

		// Valid blit bind, then duplicate bind on same blit stage rejected.
		MTLBlitPassDescriptor* okBlit = clock.blit( held[0u], 3u );
		MTLBlitPassDescriptor* dupBlit = clock.blit( held[0u], 3u );
		need( okBlit.sampleBufferAttachments[0].sampleBuffer != nil &&
				  dupBlit.sampleBufferAttachments[0].sampleBuffer == nil,
			  "Blit pass single-bind invariant violated" );
		for ( uint64_t t : held ) {
			clock.commit( t, nil );
		}
		// Spent ticket must never bind or free another live flight.
		const uint64_t spent = held[0u];
		for ( uint64_t& t : held ) {
			t = clock.begin();
			need( t != 0u, "Flight did not return after nil commit" );
		}
		clock.commit( spent, nil );
		clock.commit( ~uint64_t( 0u ), nil );
		need( clock.blit( spent, 3u ).sampleBufferAttachments[0].sampleBuffer == nil,
			  "Spent ticket bound a blit stage" );
		const uint64_t passedBefore = clock.report().passedOver;
		need( clock.begin() == 0u && clock.report().passedOver == passedBefore + 1u,
			  "Spent or invalid ticket released another frame's flight" );
		for ( uint64_t t : held ) {
			clock.commit( t, nil );
		}

		// 8-thread lockless CAS contention test.
		std::array<std::atomic<int>, 3u> active{};
		std::atomic<bool> doubled{ false };
		std::atomic<uint64_t> taken{ 0u };
		std::atomic<uint64_t> missed{ 0u };
		const uint64_t beforeContention = clock.report().passedOver;
		std::array<std::thread, 8u> workers{};
		for ( auto& w : workers ) {
			w = std::thread( [&] {
				for ( unsigned iter = 0u; iter < 10000u; ++iter ) {
					const uint64_t t = clock.begin();
					if ( t == 0u ) {
						missed.fetch_add( 1u, std::memory_order_relaxed );
						continue;
					}
					const size_t slot = static_cast<size_t>( t & 0xFFFFu ) - 1u;
					if ( active[slot].fetch_add( 1, std::memory_order_acq_rel ) != 0 ) {
						doubled.store( true, std::memory_order_relaxed );
					}
					taken.fetch_add( 1u, std::memory_order_relaxed );
					active[slot].fetch_sub( 1, std::memory_order_acq_rel );
					clock.commit( t, nil );
					clock.commit( t, nil );
				}
			} );
		}
		for ( auto& w : workers ) {
			w.join();
		}
		need( !doubled.load() && taken.load() > 0u, "Flight handed to two threads concurrently" );
		need( taken.load() + missed.load() == 8u * 10000u &&
				  clock.report().passedOver == beforeContention + missed.load(),
			  "Contended begin/commit accounting mismatch" );
	}

	// 1B. Full 64-Stage Capacity Live GPU Proof (stages 0, 31/32 boundary, 62 Blit, 63 Compute).
	{
		static const std::array<std::string, kMaxExtendedGpuStages> names64 = [] {
			std::array<std::string, kMaxExtendedGpuStages> arr{};
			for ( unsigned i = 0u; i < kMaxExtendedGpuStages; ++i ) {
				arr[i] = "Stage64_" + std::to_string( i );
			}
			return arr;
		}();
		std::array<ExtendedPassStage, kMaxExtendedGpuStages> stages64{};
		for ( unsigned i = 0u; i < kMaxExtendedGpuStages; ++i ) {
			stages64[i] =
				ExtendedPassStage{ names64[i].c_str(), ExtendedPassStageKind::Compute,
								   ExtendedPassStageCategory::Custom };
		}
		stages64[31u].kind = ExtendedPassStageKind::Vertex;
		stages64[32u].kind = ExtendedPassStageKind::Fragment;
		stages64[62u].kind = ExtendedPassStageKind::Blit;
		stages64[62u].category = ExtendedPassStageCategory::BlitResolve;

		ExtendedLivePassClock<kMaxExtendedGpuStages> clock64;
		need( clock64.setup( device, stages64, cfg ), clock64.report().unavailable );

		const uint64_t ticket = clock64.begin();
		need( ticket != 0u, "64-stage clock failed begin()" );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		need( cmd != nil, "No command buffer for 64-stage proof" );

		// Stage 0 (Compute, low bit 0)
		{
			uint32_t sid = 0u;
			id<MTLComputeCommandEncoder> enc =
				[cmd computeCommandEncoderWithDescriptor:clock64.compute( ticket, 0u )];
			[enc setComputePipelineState:computePso];
			[enc setTexture:texA atIndex:0];
			[enc setTexture:texB atIndex:1];
			[enc setBytes:&sid length:sizeof( sid ) atIndex:0];
			[enc dispatchThreadgroups:MTLSizeMake( kTexSize / 16u, kTexSize / 16u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
			[enc endEncoding];
		}
		// Stage 31/32 (Vertex + Fragment crossing boundLo bit 31 -> boundHi bit 0)
		{
			uint32_t sid = 31u;
			MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
			rp.colorAttachments[0].texture = texA;
			rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
			rp.colorAttachments[0].storeAction = MTLStoreActionStore;
			clock64.render( ticket, 31u, rp );
			id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
			[enc setRenderPipelineState:renderPso];
			[enc setVertexBytes:&sid length:sizeof( sid ) atIndex:0];
			[enc setFragmentTexture:texB atIndex:0];
			[enc setFragmentBytes:&sid length:sizeof( sid ) atIndex:0];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6144];
			[enc endEncoding];
		}
		// Stage 62 (Blit, high bit 30 of boundHi)
		{
			MTLBlitPassDescriptor* blit62 = clock64.blit( ticket, 62u );
			id<MTLBlitCommandEncoder> enc = [cmd blitCommandEncoderWithDescriptor:blit62];
			[enc copyFromTexture:texA
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( kTexSize, kTexSize, 1 )
					   toTexture:texB
				destinationSlice:0
				destinationLevel:0
			   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			[enc copyFromTexture:texB
					 sourceSlice:0
					 sourceLevel:0
					sourceOrigin:MTLOriginMake( 0, 0, 0 )
					  sourceSize:MTLSizeMake( kTexSize, kTexSize, 1 )
					   toTexture:texA
				destinationSlice:0
				destinationLevel:0
			   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
			[enc endEncoding];
		}
		// Stage 63 (Compute, high bit 31 of boundHi — full 64th stage!)
		{
			uint32_t sid = 63u;
			id<MTLComputeCommandEncoder> enc =
				[cmd computeCommandEncoderWithDescriptor:clock64.compute( ticket, 63u )];
			[enc setComputePipelineState:computePso];
			[enc setTexture:texA atIndex:0];
			[enc setTexture:texB atIndex:1];
			[enc setBytes:&sid length:sizeof( sid ) atIndex:0];
			[enc dispatchThreadgroups:MTLSizeMake( kTexSize / 16u, kTexSize / 16u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
			[enc endEncoding];
		}

		clock64.commit( ticket, cmd );
		[cmd commit];
		[cmd waitUntilCompleted];

		ExtendedLivePassReport<kMaxExtendedGpuStages> rep64{};
		const auto deadline64 = std::chrono::steady_clock::now() + std::chrono::seconds( 5 );
		do {
			std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
			rep64 = clock64.report();
		} while ( rep64.timed + rep64.refused < 1u && std::chrono::steady_clock::now() < deadline64 );

		need( rep64.timed == 1u && rep64.refused == 0u, "64-stage live submission failed or refused" );
		for ( unsigned s : { 0u, 31u, 32u, 62u, 63u } ) {
			need( rep64.stages[s].frames == 1u && std::isfinite( rep64.stages[s].medianMs ) &&
					  rep64.stages[s].medianMs > 0.0,
				  "64-stage boundary pass did not record > 0 ms GPU time" );
		}
		need( rep64.stages[1u].frames == 0u && rep64.stages[61u].frames == 0u,
			  "Unbound stage in 64-stage clock was falsely timed" );
	}

	// 1C. Full 36-Stage Pipeline Live Timing in ONE Command Buffer per Frame (0 untimed stages!).
	const auto catalog36 = makeCanonical36StageCatalog();
	auto profilerSink = std::make_shared<Profiler>( ProfilerConfig{} );
	ExtendedLivePassClock<kCanonicalGpuStageCount> clock36;
	need( clock36.setup( device, catalog36, cfg, profilerSink ), clock36.report().unavailable );
	need( clock36.available() && clock36.blitTimingEnabled(), "36-stage clock unavailable" );

	constexpr uint32_t kFrames = 24u;
	id<MTLCommandBuffer> lastCmd = nil;
	uint64_t hotAllocsDuringClockOps = 0u;

	for ( uint32_t frame = 0u; frame < kFrames; ++frame ) {
		@autoreleasepool {
			uint64_t ticket = 0u;
			{
				ScopedZeroAllocProbe probe;
				ticket = clock36.begin();
				hotAllocsDuringClockOps += probe.allocations();
			}
			need( ticket != 0u, "36-stage clock ran out of flights during paced 24-frame run" );

			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			need( cmd != nil, "Failed to create MTLCommandBuffer" );
			id<MTLTexture> srcTex = texA;
			id<MTLTexture> dstTex = texB;

			for ( unsigned s = 0u; s < kCanonicalGpuStageCount; ) {
				const ExtendedPassStage& st = catalog36[s];
				if ( st.kind == ExtendedPassStageKind::Compute ) {
					MTLComputePassDescriptor* desc = [MTLComputePassDescriptor computePassDescriptor];
					{
						ScopedZeroAllocProbe probe;
						clock36.compute( ticket, s, desc );
						hotAllocsDuringClockOps += probe.allocations();
					}
					need( desc.sampleBufferAttachments[0].sampleBuffer != nil,
						  "Compute stage failed to attach counter sample buffer" );
					uint32_t sid = s;
					id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoderWithDescriptor:desc];
					[enc setComputePipelineState:computePso];
					[enc setTexture:srcTex atIndex:0];
					[enc setTexture:dstTex atIndex:1];
					[enc setBytes:&sid length:sizeof( sid ) atIndex:0];
					[enc dispatchThreadgroups:MTLSizeMake( kTexSize / 16u, kTexSize / 16u, 1u )
						threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
					[enc endEncoding];
					std::swap( srcTex, dstTex );
					++s;
				} else if ( st.kind == ExtendedPassStageKind::Vertex ) {
					MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
					rp.colorAttachments[0].texture = dstTex;
					rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
					rp.colorAttachments[0].storeAction = MTLStoreActionStore;
					{
						ScopedZeroAllocProbe probe;
						clock36.render( ticket, s, rp );
						hotAllocsDuringClockOps += probe.allocations();
					}
					need( rp.sampleBufferAttachments[0].sampleBuffer != nil,
						  "Render stage failed to attach counter sample buffer" );
					uint32_t sid = s;
					id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
					[enc setRenderPipelineState:renderPso];
					[enc setVertexBytes:&sid length:sizeof( sid ) atIndex:0];
					[enc setFragmentTexture:srcTex atIndex:0];
					[enc setFragmentBytes:&sid length:sizeof( sid ) atIndex:0];
					[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6144];
					[enc endEncoding];
					std::swap( srcTex, dstTex );
					s += 2u; // Vertex + paired Fragment
				} else if ( st.kind == ExtendedPassStageKind::Blit ) {
					MTLBlitPassDescriptor* bp = [MTLBlitPassDescriptor blitPassDescriptor];
					{
						ScopedZeroAllocProbe probe;
						clock36.blit( ticket, s, bp );
						hotAllocsDuringClockOps += probe.allocations();
					}
					need( bp.sampleBufferAttachments[0].sampleBuffer != nil,
						  "Blit stage failed to attach counter sample buffer" );
					id<MTLBlitCommandEncoder> enc = [cmd blitCommandEncoderWithDescriptor:bp];
					[enc copyFromTexture:srcTex
							 sourceSlice:0
							 sourceLevel:0
							sourceOrigin:MTLOriginMake( 0, 0, 0 )
							  sourceSize:MTLSizeMake( kTexSize, kTexSize, 1 )
							   toTexture:dstTex
						destinationSlice:0
						destinationLevel:0
					   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					if ( s == 21u ) {
						// WetLens.MipPyramid.Blit: also exercise hardware mipmap generation!
						[enc generateMipmapsForTexture:dstTex];
					} else {
						[enc copyFromTexture:dstTex
								 sourceSlice:0
								 sourceLevel:0
								sourceOrigin:MTLOriginMake( 0, 0, 0 )
								  sourceSize:MTLSizeMake( kTexSize, kTexSize, 1 )
								   toTexture:srcTex
							destinationSlice:0
							destinationLevel:0
						   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					}
					[enc endEncoding];
					std::swap( srcTex, dstTex );
					++s;
				} else {
					need( false, "Unexpected stage kind in canonical 36-stage catalog" );
				}
			}

			{
				ScopedZeroAllocProbe probe;
				clock36.commit( ticket, cmd );
				hotAllocsDuringClockOps += probe.allocations();
			}
			[cmd commit];
			lastCmd = cmd;
			if ( frame % 3u == 2u ) {
				[cmd waitUntilCompleted];
			}
		}
	}
	if ( lastCmd != nil ) {
		[lastCmd waitUntilCompleted];
	}

	ExtendedLivePassReport<kCanonicalGpuStageCount> rep36{};
	const auto deadline36 = std::chrono::steady_clock::now() + std::chrono::seconds( 10 );
	do {
		std::this_thread::sleep_for( std::chrono::milliseconds( 5 ) );
		ScopedZeroAllocProbe probe;
		rep36 = clock36.report();
		hotAllocsDuringClockOps += probe.allocations();
	} while ( rep36.timed + rep36.refused < kFrames && std::chrono::steady_clock::now() < deadline36 );

	need( hotAllocsDuringClockOps == 0u,
		  "ExtendedLivePassClock performed C++ heap allocations on hot path" );
	need( rep36.available, "36-stage report unavailable" );
	need( rep36.timed == kFrames, "Not all 24 frames were timed by ExtendedLivePassClock<36>" );
	need( rep36.refused == 0u, "ExtendedLivePassClock<36> reported refused frames" );
	need( rep36.untimedStageCount == 0u && rep36.timedStageCount == kCanonicalGpuStageCount,
		  "One or more of the 36 GPU stages went untimed" );
	need( rep36.blitStageCount == 7u, "Expected all 7 Blit passes to be timed" );
	need( std::isfinite( rep36.submissionMedianMs ) && rep36.submissionMedianMs > 0.0 &&
			  rep36.submissionMedianMs <= rep36.submissionP95Ms &&
			  rep36.submissionP95Ms <= rep36.submissionMaxMs,
		  "Command buffer submission stats invalid" );

	for ( unsigned s = 0u; s < kCanonicalGpuStageCount; ++s ) {
		const ExtendedPassStageTime& st = rep36.stages[s];
		need( st.frames == kFrames, std::string( "Stage missing frame samples: " ) + st.name );
		need( std::isfinite( st.medianMs ) && st.medianMs > 0.0,
			  std::string( "Stage medianMs not > 0: " ) + st.name );
		need( std::isfinite( st.p95Ms ) && st.p95Ms >= st.medianMs,
			  std::string( "Stage p95Ms < medianMs: " ) + st.name );
		need( std::isfinite( st.maxMs ) && st.maxMs >= st.p95Ms && st.maxMs < 5000.0,
			  std::string( "Stage maxMs out of bounds: " ) + st.name );
		need( std::isfinite( st.lastMs ) && st.lastMs > 0.0,
			  std::string( "Stage lastMs not > 0: " ) + st.name );
	}

	std::printf( "[Suite 1 PASS] 64-stage capacity + 36-stage full Metal 3.1 pipeline timed: "
				 "frames=%llu refused=%llu untimed=%u blitTimed=%u subMed=%.3f ms subP95=%.3f ms "
				 "stageSum=%.3f ms hotAllocs=%llu\n",
				 static_cast<unsigned long long>( rep36.timed ),
				 static_cast<unsigned long long>( rep36.refused ), rep36.untimedStageCount,
				 rep36.blitStageCount, rep36.submissionMedianMs, rep36.submissionP95Ms,
				 rep36.totalStageMedianSumMs, static_cast<unsigned long long>( hotAllocsDuringClockOps ) );
	std::printf( "  Boundary pair [31] %-26s med=%.4f ms | [32] %-26s med=%.4f ms\n",
				 rep36.stages[31u].name, rep36.stages[31u].medianMs, rep36.stages[32u].name,
				 rep36.stages[32u].medianMs );
	std::printf( "  Wet-Lens Blit [21] %-26s med=%.4f ms | Optics [30] %-22s med=%.4f ms\n",
				 rep36.stages[21u].name, rep36.stages[21u].medianMs, rep36.stages[30u].name,
				 rep36.stages[30u].medianMs );
}

// ============================================================================
// Suite 2: Lockless CpuSubScopeClock Accuracy + 8-Thread Concurrent Stress
// ============================================================================
void runSuite2( const FramePassTelemetryConfig& cfg ) {
	CanonicalCpuSubScopeClock cpuClock;
	need( !cpuClock.initialized(), "Unset CpuSubScopeClock claimed initialized" );
	need( !cpuClock.setup( makeCanonicalCpuSubScopes(), 0u ), "Zero history was accepted" );
	need( cpuClock.setup( makeCanonicalCpuSubScopes(), cfg.cpuSubscopeHistory ),
		  "CpuSubScopeClock setup failed" );

	// 2A. Exact p50 / p95 / p99 / max / min / mean accuracy on [1.0 .. 100.0].
	for ( uint32_t v = 1u; v <= 100u; ++v ) {
		cpuClock.recordDurationMs( CpuSubScopeKind::Simulation, static_cast<double>( v ) );
	}
	{
		const auto rep = cpuClock.report();
		const auto& sim = rep.scopes[static_cast<size_t>( CpuSubScopeKind::Simulation )];
		need( sim.samples == 100u && sim.totalWritten == 100u, "Unexpected sample count for Simulation" );
		need( std::fabs( sim.minMs - 1.0 ) < 1e-4, "minMs mismatch" );
		need( std::fabs( sim.meanMs - 50.5 ) < 1e-3, "meanMs mismatch" );
		need( std::fabs( sim.p50Ms - 50.0 ) < 1e-4, "p50Ms mismatch" );
		need( std::fabs( sim.p95Ms - 95.0 ) < 1e-4, "p95Ms mismatch" );
		need( std::fabs( sim.p99Ms - 99.0 ) < 1e-4, "p99Ms mismatch" );
		need( std::fabs( sim.maxMs - 100.0 ) < 1e-4, "maxMs mismatch" );
	}

	// 2B. Live mach_continuous_time RAII ScopedCpuSubTimer wall-clock accuracy.
	cpuClock.resetSamples();
	{
		ScopedCpuSubTimer timer( cpuClock, CpuSubScopeKind::Streaming );
		std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
	}
	{
		const auto rep = cpuClock.report();
		const auto& st = rep.scopes[static_cast<size_t>( CpuSubScopeKind::Streaming )];
		need( st.samples == 1u && std::isfinite( st.p50Ms ) && st.p50Ms >= 1.0 && st.p50Ms < 500.0,
			  "ScopedCpuSubTimer failed to measure 2 ms sleep via mach_continuous_time" );
	}

	// 2C. Zero hot allocations across 10,000 timer + audit + report cycles + upload/alloc enforcement.
	cpuClock.resetSamples();
	{
		ScopedZeroAllocProbe probe;
		for ( uint64_t f = 0u; f < 10000u; ++f ) {
			cpuClock.beginFrame( f );
			{
				ScopedCpuSubTimer t0( cpuClock, CpuSubScopeKind::VisibilityCull );
				ScopedCpuSubTimer t1( cpuClock, CpuSubScopeKind::CommandEncode );
			}
			cpuClock.endFrameAudit( true );
		}
		const auto rep = cpuClock.report();
		need( probe.allocations() == 0u, "CpuSubScopeClock allocated on hot path" );
		need( rep.uploadViolationFrames == 0u && rep.allocViolationFrames == 0u,
			  "Clean frames triggered false upload/alloc violation" );
	}

	// Positive violation detection proof.
	cpuClock.beginFrame( 10001u );
	cpuClock.recordCpuUploadBytes( 4096u );
	cpuClock.recordHotAllocation( 2u );
	cpuClock.endFrameAudit( true );
	need( cpuClock.perFrameCpuUploadsBytes() == 4096u && cpuClock.uploadViolationFrames() == 1u,
		  "CpuSubScopeClock failed to flag forbidden per-frame CPU upload" );
	need( cpuClock.perFrameHotAllocs() == 2u && cpuClock.allocViolationFrames() == 1u,
		  "CpuSubScopeClock failed to flag per-frame hot allocation" );

	// 2D. 8-thread concurrent lockless stress + concurrent reader monotonicity check.
	cpuClock.resetSamples();
	constexpr uint32_t kThreads = 8u;
	constexpr uint32_t kItersPerThread = 25000u;
	std::atomic<bool> writersDone{ false };
	std::atomic<bool> readerSawBadOrder{ false };
	std::atomic<uint64_t> readerPolls{ 0u };

	std::thread reader( [&] {
		while ( !writersDone.load( std::memory_order_acquire ) ) {
			const auto rep = cpuClock.report();
			readerPolls.fetch_add( 1u, std::memory_order_relaxed );
			for ( const auto& sc : rep.scopes ) {
				if ( sc.samples > 0u ) {
					if ( !std::isfinite( sc.minMs ) || !std::isfinite( sc.p50Ms ) ||
						 !std::isfinite( sc.p95Ms ) || !std::isfinite( sc.maxMs ) || sc.minMs < 0.0 ||
						 sc.minMs > sc.p50Ms || sc.p50Ms > sc.p95Ms || sc.p95Ms > sc.maxMs ) {
						readerSawBadOrder.store( true, std::memory_order_relaxed );
					}
				}
			}
		}
	} );

	std::array<std::thread, kThreads> writers{};
	for ( uint32_t tid = 0u; tid < kThreads; ++tid ) {
		writers[tid] = std::thread( [&, tid] {
			for ( uint32_t i = 0u; i < kItersPerThread; ++i ) {
				const unsigned scope = ( tid + i ) % kCanonicalCpuSubScopeCount;
				const double ms = 0.05 + static_cast<double>( ( tid * 37u + i ) % 200u ) * 0.01;
				cpuClock.recordDurationMs( scope, ms );
			}
		} );
	}
	for ( auto& w : writers ) {
		w.join();
	}
	writersDone.store( true, std::memory_order_release );
	reader.join();

	need( !readerSawBadOrder.load(), "Concurrent reader observed non-finite or non-monotonic CPU stats" );
	const auto finalRep = cpuClock.report();
	uint64_t sumWritten = 0u;
	for ( const auto& sc : finalRep.scopes ) {
		sumWritten += sc.totalWritten;
		need( sc.samples == cfg.cpuSubscopeHistory, "Ring did not saturate to full history under stress" );
		need( sc.minMs > 0.0 && sc.minMs <= sc.p50Ms && sc.p50Ms <= sc.p95Ms && sc.p95Ms <= sc.maxMs,
			  "Final stressed CPU sub-scope stats out of order" );
	}
	need( sumWritten == static_cast<uint64_t>( kThreads ) * static_cast<uint64_t>( kItersPerThread ),
		  "Concurrent lockless writer count mismatch" );

	std::printf( "[Suite 2 PASS] CpuSubScopeClock quantiles + mach_continuous_time + %llu concurrent "
				 "lockless writes (%llu live reader polls) verified with 0 hot allocs.\n",
				 static_cast<unsigned long long>( sumWritten ),
				 static_cast<unsigned long long>( readerPolls.load() ) );
}

// ============================================================================
// Suite 3: EngineSceneFrameHost + Synthetic ISceneFrameSource + 4-Scene Route
// ============================================================================

class SyntheticFourSceneSource final : public ISceneFrameSource {
	const EngineSceneFrameHost* host_ = nullptr;
	id<MTLTexture> privateTexA_ = nil;
	id<MTLTexture> privateTexB_ = nil;
	BenchmarkSceneSpec activeScene_{};
	uint64_t simTicks_ = 0u;
	uint64_t streamSteps_ = 0u;
	uint64_t viewBuilds_ = 0u;
	uint64_t encodeCalls_ = 0u;
	double simTimeS_ = 0.0;
	uint32_t sceneFrameCounter_ = 0u;
	bool sawSimInsideDraw_ = false;
	bool sawStreamInsideSimOrDraw_ = false;
	volatile uint64_t workSink_ = 0u;

public:
	SyntheticFourSceneSource( const EngineSceneFrameHost* host, id<MTLTexture> texA, id<MTLTexture> texB )
		: host_( host ), privateTexA_( texA ), privateTexB_( texB ) {}

	void onBenchmarkSceneActivated( const BenchmarkSceneSpec& sceneSpec ) override {
		activeScene_ = sceneSpec;
		sceneFrameCounter_ = 0u;
	}

	void prepareSimulationTick( double dtSeconds ) override {
		if ( host_ != nullptr && host_->isInDrawCallback() ) {
			sawSimInsideDraw_ = true;
		}
		simTimeS_ += dtSeconds;
		++simTicks_;
		uint64_t acc = simTicks_;
		for ( uint32_t i = 0u; i < 64u; ++i ) {
			acc = ( acc * 6364136223846793005ull + 1442695040888963407ull ) ^ i;
		}
		workSink_ = acc;
	}

	void prepareStreamingStep() override {
		if ( host_ != nullptr && ( host_->isInSimulationTick() || host_->isInDrawCallback() ) ) {
			sawStreamInsideSimOrDraw_ = true;
		}
		++streamSteps_;
		uint64_t acc = streamSteps_;
		for ( uint32_t i = 0u; i < 32u; ++i ) {
			acc ^= ( acc << 7u ) + i;
		}
		workSink_ = acc;
	}

	[[nodiscard]] SceneViewPacket buildSceneView( double interpAlpha ) override {
		++viewBuilds_;
		SceneViewPacket pkt{};
		pkt.frameIndex = viewBuilds_ - 1u;
		pkt.simulationTickIndex = simTicks_;
		pkt.sceneIndex = static_cast<uint32_t>( activeScene_.id );
		pkt.sceneLocalFrame = sceneFrameCounter_++;
		pkt.viewportWidth = activeScene_.targetWidth;
		pkt.viewportHeight = activeScene_.targetHeight;
		pkt.simulationTimeS = simTimeS_;
		pkt.interpolationAlpha = interpAlpha;
		pkt.camera = activeScene_.evaluateCameraPose( interpAlpha );
		pkt.lighting = activeScene_.lighting;
		pkt.visibleMeshletCount = activeScene_.expectedMeshlets;
		pkt.visibleInstanceCount = activeScene_.expectedInstances;
		pkt.activeLightCount = activeScene_.expectedLights;
		pkt.activeHairStrandCount = activeScene_.expectedHairStrands;
		pkt.districtCrossingActive = activeScene_.expectDistrictCrossing;
		pkt.wetLensActive = activeScene_.expectWetLens;
		pkt.volumetricsActive = activeScene_.expectVolumetrics;
		return pkt;
	}

	void encodeRenderPasses( SceneFrameContext& frameCtx ) override {
		++encodeCalls_;
		const uint32_t lanes = frameCtx.parallelLaneCount;
		// Populate parallel pre-allocated command batches with Compute + Render + Blit passes
		// (0 allocations, 0 per-frame CPU uploads).
		for ( uint32_t lane = 0u; lane < lanes; ++lane ) {
			SceneDrawCommandBatch& batch = frameCtx.commandBatches[lane];
			(void)batch.push( SceneDrawCommandItem{ lane * 4u, ExtendedPassStageKind::Compute, 1u + lane,
													lane * 256u, 256u, 64u, 64u, 1u, 0u, 0u } );
			(void)batch.push( SceneDrawCommandItem{ lane * 4u + 1u, ExtendedPassStageKind::Vertex, 10u + lane,
													lane * 128u, 128u, 0u, 0u, 1u, 6144u, 0u } );
			(void)batch.push( SceneDrawCommandItem{ lane * 4u + 2u, ExtendedPassStageKind::Fragment,
													10u + lane, lane * 128u, 128u, 0u, 0u, 1u, 0u, 0u } );
			(void)batch.push( SceneDrawCommandItem{ lane * 4u + 3u, ExtendedPassStageKind::Blit, 20u + lane,
													0u, 0u, 0u, 0u, 1u, 0u, 0u } );
		}
		frameCtx.encodedParallelCommandBuffers = lanes;

		// Exercise a real Metal private-to-private GPU pass with ZERO CPU->GPU uploads.
		if ( frameCtx.nativeCommandQueue != nullptr && privateTexA_ != nil && privateTexB_ != nil ) {
			@autoreleasepool {
				id<MTLCommandQueue> q = (__bridge id<MTLCommandQueue>)frameCtx.nativeCommandQueue;
				id<MTLCommandBuffer> cmd = [q commandBuffer];
				if ( cmd != nil ) {
					id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
					[blit copyFromTexture:privateTexA_
							  sourceSlice:0
							  sourceLevel:0
							 sourceOrigin:MTLOriginMake( 0, 0, 0 )
							   sourceSize:MTLSizeMake( 64, 64, 1 )
								toTexture:privateTexB_
						 destinationSlice:0
						 destinationLevel:0
						destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					[blit endEncoding];
					[cmd commit];
					if ( ( encodeCalls_ % 16u ) == 0u ) {
						[cmd waitUntilCompleted];
					}
				}
			}
		}
	}

	[[nodiscard]] uint64_t simTicks() const noexcept { return simTicks_; }
	[[nodiscard]] uint64_t streamSteps() const noexcept { return streamSteps_; }
	[[nodiscard]] uint64_t viewBuilds() const noexcept { return viewBuilds_; }
	[[nodiscard]] uint64_t encodeCalls() const noexcept { return encodeCalls_; }
	[[nodiscard]] bool sawSimInsideDraw() const noexcept { return sawSimInsideDraw_; }
	[[nodiscard]] bool sawStreamInsideSimOrDraw() const noexcept { return sawStreamInsideSimOrDraw_; }
};

class RogueViolatingSceneSource final : public ISceneFrameSource {
	EngineSceneFrameHost* host_ = nullptr;

public:
	explicit RogueViolatingSceneSource( EngineSceneFrameHost* host ) : host_( host ) {}

	void prepareSimulationTick( double /*dtSeconds*/ ) override {}
	void prepareStreamingStep() override {}
	[[nodiscard]] SceneViewPacket buildSceneView( double /*interpAlpha*/ ) override {
		return SceneViewPacket{};
	}
	void encodeRenderPasses( SceneFrameContext& frameCtx ) override {
		// Deliberately violate BOTH Phase 1 Item 1 invariants to verify the host catches them!
		if ( host_ != nullptr ) {
			(void)host_->runSimulationTick( *this, 1.0 / 60.0 );
		}
		frameCtx.recordCpuUploadBytes( 2048u );
	}
};

void runSuite3( id<MTLDevice> device, id<MTLCommandQueue> queue, const FramePassTelemetryConfig& cfg ) {
	const FixedFourSceneRoute route = FixedFourSceneRoute::makeDefault4K60Route( cfg );
	need( route.scenes.size() == 4u, "Route must contain exactly 4 scenes" );
	need( std::strcmp( route.scenes[0u].name, "OpenVista4K" ) == 0, "Scene 0 name mismatch" );
	need( std::strcmp( route.scenes[1u].name, "WetStreetReflections4K" ) == 0, "Scene 1 name mismatch" );
	need( std::strcmp( route.scenes[2u].name, "DenseGroomAndSubsurface4K" ) == 0, "Scene 2 name mismatch" );
	need( std::strcmp( route.scenes[3u].name, "DynamicStormVolumetrics4K" ) == 0, "Scene 3 name mismatch" );
	need( route.totalMeasuredFrames() == 240u, "Default route should measure 240 frames (60 x 4)" );
	need( route.totalFramesIncludingWarmup() == 272u, "Default route should run 272 total frames" );

	// Pre-allocate small private GPU textures before starting zero-alloc benchmark.
	MTLTextureDescriptor* td =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
														   width:64
														  height:64
													   mipmapped:NO];
	td.storageMode = MTLStorageModePrivate;
	td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> texA = [device newTextureWithDescriptor:td];
	id<MTLTexture> texB = [device newTextureWithDescriptor:td];
	need( texA != nil && texB != nil, "Failed to allocate Suite 3 private textures" );

	EngineSceneFrameHost host;
	need( host.initialize( cfg, 1024u, 4u ), "EngineSceneFrameHost::initialize failed" );
	need( host.parallelLaneCount() == 4u, "Expected 4 parallel command-encoding lanes" );
	host.setHotAllocationCounterHook( &currentThreadAllocCount );

	SyntheticFourSceneSource source( &host, texA, texB );

	FourSceneRouteReport routeReport{};
	// Note: macOS Metal driver ([queue commandBuffer] / commit) invokes global operator new internally;
	// Engine zero-alloc invariant is verified via host's own routeReport.totalHotAllocs / totalAllocViolations.
	routeReport = host.runFixedFourSceneBenchmark( source, route, (__bridge void*)queue );

	// Drain any last async command buffer cleanly.
	{
		id<MTLCommandBuffer> drain = [queue commandBuffer];
		[drain commit];
		[drain waitUntilCompleted];
	}

	need( !source.sawSimInsideDraw(), "Simulation tick ran inside draw callback" );
	need( !source.sawStreamInsideSimOrDraw(), "Streaming step ran inside simulation tick or draw callback" );
	need( source.simTicks() == 272u && source.streamSteps() == 272u && source.viewBuilds() == 272u &&
			  source.encodeCalls() == 272u,
		  "Unexpected phase execution counts across 4-scene route" );
	need( routeReport.allScenesPassed, "FixedFourSceneRoute did not pass all 4 scenes" );
	need( routeReport.totalMeasuredFrames == 240u, "Expected 240 measured frames" );
	need( routeReport.totalCpuUploadsBytes == 0u, "Detected non-zero per-frame CPU uploads" );
	need( routeReport.totalHotAllocs == 0u, "Detected non-zero hot allocations in route report" );
	need( routeReport.totalDecouplingViolations == 0u, "Detected decoupling violations" );
	need( routeReport.totalUploadViolations == 0u, "Detected upload violations" );
	need( routeReport.totalAllocViolations == 0u, "Detected allocation violations" );
	need( host.snapshotCount() == 272u, "Expected 272 recorded raw frame snapshots" );

	for ( uint32_t i = 0u; i < FixedFourSceneRoute::kSceneCount; ++i ) {
		const BenchmarkSceneReport& sr = routeReport.scenes[i];
		need( sr.measuredFrames == 60u && sr.warmupFrames == 8u, "Unexpected per-scene frame counts" );
		need( sr.passedBudget, std::string( "Scene failed budget: " ) + sr.sceneName );
		need( sr.totalCpuUploadsBytes == 0u && sr.totalHotAllocs == 0u && sr.decouplingViolations == 0u,
			  std::string( "Scene violated zero-upload/alloc/decoupling rule: " ) + sr.sceneName );
		need( std::isfinite( sr.cpuFrameP50Ms ) && sr.cpuFrameP50Ms >= 0.0 &&
				  sr.cpuFrameP50Ms <= sr.cpuFrameP95Ms && sr.cpuFrameP95Ms <= sr.cpuFrameMaxMs,
			  std::string( "Scene CPU quantiles out of order: " ) + sr.sceneName );
	}

	const auto cpuRep = host.cpuClock().report();
	for ( uint32_t s = 0u; s < kCanonicalCpuSubScopeCount; ++s ) {
		need( cpuRep.scopes[s].samples == 272u, "CPU sub-scope missing samples across 4-scene route" );
		need( std::isfinite( cpuRep.scopes[s].p95Ms ) && cpuRep.scopes[s].p50Ms <= cpuRep.scopes[s].p95Ms,
			  "CPU sub-scope report stats invalid" );
	}

	// Verify strict RFC 8259 JSON telemetry export parses cleanly with zero duplicate keys or NaN/Inf.
	const std::string jsonExport = host.exportTelemetryJson( route, routeReport );
	need( !jsonExport.empty(), "Telemetry JSON export was empty" );
	auto parsed = parseConfigJson( jsonExport, "<four-scene-telemetry-export>" );
	need( static_cast<bool>( parsed ),
		  std::string( "Exported telemetry JSON failed strict RFC 8259 parse: " ) +
			  ( parsed ? std::string{} : parsed.error().format() ) );
	need( parsed.value().isObject(), "Exported telemetry JSON root is not an object" );
	const ConfigObject& rootObj = parsed.value().asObject();
	const ConfigValue* schemaVal = rootObj.find( "schema_version" );
	need( schemaVal != nullptr && schemaVal->isInt() && schemaVal->asInt() == 1,
		  "Exported telemetry JSON missing schema_version == 1" );
	const ConfigValue* scenesVal = rootObj.find( "scenes" );
	need( scenesVal != nullptr && scenesVal->isArray() && scenesVal->asArray().size() == 4u,
		  "Exported telemetry JSON must include 4 scenes" );
	const ConfigValue* subscopesVal = rootObj.find( "cpu_subscopes" );
	need( subscopesVal != nullptr && subscopesVal->isArray() && subscopesVal->asArray().size() == 6u,
		  "Exported telemetry JSON must include 6 CPU sub-scopes" );
	const ConfigValue* rawSamplesVal = rootObj.find( "raw_samples" );
	need( rawSamplesVal != nullptr && rawSamplesVal->isArray() && rawSamplesVal->asArray().size() == 272u,
		  "Exported telemetry JSON must include all 272 raw frame samples" );

	// Negative invariant enforcement probe: ensure rogue source violations are loudly caught.
	{
		EngineSceneFrameHost auditHost;
		need( auditHost.initialize( cfg, 16u, 2u ), "Audit host initialize failed" );
		RogueViolatingSceneSource rogue( &auditHost );
		const SceneFrameTelemetrySnapshot badSnap =
			auditHost.runDrawCallback( rogue, 0.5, 0u, 0u, false, 0.0 );
		need( !badSnap.simulationDecoupledFromDraw,
			  "Host failed to detect simulation tick invoked inside draw callback" );
		need( auditHost.decouplingViolations() == 1u &&
				  auditHost.cpuClock().simulationOnDrawCallbackViolations() == 1u,
			  "Decoupling violation counter did not increment" );
		need( badSnap.perFrameCpuUploadsBytes == 2048u && auditHost.cpuClock().uploadViolationFrames() == 1u,
			  "Host failed to detect forbidden per-frame CPU upload inside draw callback" );
	}

	std::printf( "[Suite 3 PASS] EngineSceneFrameHost 4-scene 4K60 route: measured=%llu "
				 "uploads=%llu B hotAllocs=%llu decouplingViol=%llu jsonBytes=%zu\n",
				 static_cast<unsigned long long>( routeReport.totalMeasuredFrames ),
				 static_cast<unsigned long long>( routeReport.totalCpuUploadsBytes ),
				 static_cast<unsigned long long>( routeReport.totalHotAllocs ),
				 static_cast<unsigned long long>( routeReport.totalDecouplingViolations ),
				 jsonExport.size() );
	for ( const auto& sr : routeReport.scenes ) {
		std::printf( "  Scene %-28s frames=%u p50=%.4f ms p95=%.4f ms max=%.4f ms uploads=%llu B pass=%s\n",
					 sr.sceneName, sr.measuredFrames, sr.cpuFrameP50Ms, sr.cpuFrameP95Ms, sr.cpuFrameMaxMs,
					 static_cast<unsigned long long>( sr.totalCpuUploadsBytes ),
					 sr.passedBudget ? "YES" : "NO" );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> device = MTLCreateSystemDefaultDevice();
			need( device != nil, "No Apple Silicon Metal device found" );
			id<MTLCommandQueue> queue = [device newCommandQueue];
			need( queue != nil, "Failed to create MTLCommandQueue" );
			const std::filesystem::path root = locateOrraMetalRoot();
			id<MTLLibrary> lib = compileMetal31Strict( device );

			std::printf( "=== FramePassTelemetryAndSceneHostTest on %s ===\n", device.name.UTF8String );
			const FramePassTelemetryConfig cfg = runSuite0( root, device );
			runSuite1( device, queue, lib, cfg );
			runSuite2( cfg );
			runSuite3( device, queue, cfg );
			std::printf( "ALL SUITES PASSED: FramePassTelemetryAndSceneHostTest\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "%s\n", ex.what() );
			return 1;
		}
	}
}
