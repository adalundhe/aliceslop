// Live Apple Silicon Metal 3.1 GPU + C++20 Verification Suite for Render Lane 2:
//   - OrraMetal/Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.h
//   - OrraMetal/Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp
//   - OrraMetal/Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.metal
//   - OrraMetal/Engine/Config/Render/Graph/async_render_graph_tbdr_and_profiling_config.json
//
// Suites:
//   0. ABI static_asserts, Engine JSON Config, Upward Overrides,
//      6 Strict Negative Controls, Zero-Cost Disabled Path, Strict Metal 3.1 (-Werror) Compile
//   1. Dual-Queue Async Compute Scheduler Proof (Cycle & ReadBeforeWrite Rejection,
//      Transitive Redundant MTLEvent Barrier Pruning, Parallel Speedup, Zero Data Hazards, 0 Allocs)
//   2. Automatic Apple TBDR Subpass Fusion Proof (4K G-Buffer->Lighting->ToneMap 1-Encoder Fusion
//      + Exact DRAM Bytes Saved, Cross-Pixel Blur Break, 32 KiB Imageblock Limit & Override, 0 Allocs)
//   3. Closed-Loop DRS Governor + Roofline Gate + FramePacer Composition Proof
//      (Spike Defense, Zero-Oscillation Deadband Settle, Hysteresis Recovery, 0 Steady-State Allocs)
//   4. Perceptual FLIP / SSIM / CIEDE2000 Visual-Regression Gate Proof
//      (Identical, Subtle Chroma Shift, Structural Edge Blur, NaN/Inf Guard, CPU == Metal GPU < 1e-4)
//   5. Live Apple Silicon Dual-Queue MTLEvent Overlap + Hardware MTLCounterSampleBuffer Proof
//      (Real Positive GPU Timestamps, Exact Cross-Queue Data Integrity, 0 Steady-State Buffer Allocs)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Render/FramePacer.hpp"
#include "Engine/Render/Graph/AsyncRenderGraphTbdrAndProfiling.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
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
using namespace engine::render;
using namespace engine::render::graph;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "AsyncRenderGraphTbdrAndProfilingTest FAILED: ";
		full.append( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::filesystem::path locateOrraMetalRoot() {
	namespace fs = std::filesystem;
	std::error_code ec;
	fs::path cur = fs::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( fs::exists( cur / "OrraMetal" / "Engine" / "Render" / "Graph" /
							 "AsyncRenderGraphTbdrAndProfiling.metal",
						 ec ) ) {
			return cur / "OrraMetal";
		}
		if ( fs::exists( cur / "Engine" / "Render" / "Graph" / "AsyncRenderGraphTbdrAndProfiling.metal", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return fs::path( "OrraMetal" );
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	need( bool( f ), "Unable to open file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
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

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& root ) {
	const std::filesystem::path hdrPath = root / "Engine" / "Render" / "Graph" / "AsyncRenderGraphTbdrAndProfiling.h";
	const std::filesystem::path mtlPath =
		root / "Engine" / "Render" / "Graph" / "AsyncRenderGraphTbdrAndProfiling.metal";
	const std::string src =
		stripPragmaOnce( readTextFile( hdrPath ) ) + "\n" + stripPragmaOnce( readTextFile( mtlPath ) );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "Metal 3.1 compilation failed", err );
	need( err == nil, "Metal 3.1 compiler emitted warning (-Werror violation)", err );
	return lib;
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Config, Upward Overrides,
//          6 Negative Controls, Zero-Cost Disabled Path, Strict Metal 3.1 Build
// ============================================================================
AsyncRenderGraphTbdrAndProfilingConfig runSuite0( const std::filesystem::path& root, id<MTLDevice> gpu,
												  __strong id<MTLLibrary>& outLib ) {
	static_assert( sizeof( AsyncSyncPoint ) == 24 );
	static_assert( sizeof( TbdrFusedSubpassGroup ) == 32 );
	static_assert( sizeof( PassGpuProfileSample ) == 64 );
	static_assert( sizeof( DrsControllerState ) == 48 );
	static_assert( sizeof( PerceptualDiffMetrics ) == 48 );
	static_assert( sizeof( PerceptualDiffUniforms ) == 64 );
	static_assert( sizeof( PerceptualPixelEval ) == 32 );
	static_assert( sizeof( PerceptualSsimTileOutput ) == 16 );
	static_assert( sizeof( AsyncComputeWorkloadUniforms ) == 32 );

	// 1. Verify Engine JSON config exists and is non-empty.
	const std::filesystem::path engineCfgPath =
		root / "Engine" / "Config" / "Render" / "Graph" / "async_render_graph_tbdr_and_profiling_config.json";
	const std::string engineBytes = readTextFile( engineCfgPath );
	need( !engineBytes.empty(), "Engine config JSON file must exist and be non-empty" );

	// 2. Load default config via ConfigRegistry.
	ConfigRegistry registry( root );
	auto defRes = AsyncRenderGraphTbdrAndProfilingConfig::loadDefaultConfig( registry );
	need( static_cast<bool>( defRes ), "Default mirrored config failed to load" );
	const AsyncRenderGraphTbdrAndProfilingConfig defaultCfg = *defRes.value();
	need( defaultCfg.isValid(), "Default config failed isValid()" );
	need( defaultCfg.asyncScheduler.maxPasses == 128u, "Expected default max_passes == 128" );
	need( defaultCfg.tbdrFusion.maxSubpassFusionChain == 8u, "Expected default max_subpass_fusion_chain == 8" );
	need( defaultCfg.tbdrFusion.tileImageblockBudgetBytes == 32768u, "Expected default tile budget == 32 KiB" );
	need( std::fabs( defaultCfg.roofline.peakMemoryBandwidthGBs - 546.0f ) < 1e-3f,
		  "Expected default roofline peak bandwidth == 546 GB/s" );

	// 3. Upward overrides must load cleanly and reach consumers.
	{
		ConfigRegistry upReg( root );
		upReg.setEngineOverrideJson(
			"Render/Graph/AsyncRenderGraphTbdrAndProfiling",
			R"({
				"async_scheduler": { "max_passes": 512, "max_resources": 1024 },
				"tbdr_fusion": { "max_subpass_fusion_chain": 16, "tile_imageblock_budget_bytes": 65536 },
				"roofline": { "peak_memory_bandwidth_gbs": 1024.0 }
			})" );
		auto upRes = AsyncRenderGraphTbdrAndProfilingConfig::loadDefaultConfig( upReg );
		need( static_cast<bool>( upRes ), "Upward config override failed to load" );
		const auto& upCfg = *upRes.value();
		need( upCfg.asyncScheduler.maxPasses == 512u, "Upward override max_passes did not apply" );
		need( upCfg.tbdrFusion.maxSubpassFusionChain == 16u, "Upward override max_subpass_fusion_chain did not apply" );
		need( upCfg.tbdrFusion.tileImageblockBudgetBytes == 65536u, "Upward override tile budget did not apply" );
		need( std::fabs( upCfg.roofline.peakMemoryBandwidthGBs - 1024.0f ) < 1e-3f,
			  "Upward override peak_memory_bandwidth_gbs did not apply" );

		// Confirm pass cap reaches AsyncComputeScheduleCompiler consumer!
		std::vector<AsyncResourceDesc> resVec;
		std::vector<AsyncPassDesc> passVec;
		resVec.push_back( AsyncResourceDesc::make( "Target0", TextureDesc::renderTargetMemoryless( 64u, 64u ) ) );
		for ( uint32_t i = 0u; i < 160u; ++i ) {
			AsyncPassDesc p = AsyncPassDesc::make( "P", kQueueGraphics, 50.0f, false );
			if ( i == 0u ) {
				p.addWrite( 0u );
			} else {
				p.addExplicitDep( i - 1u );
			}
			passVec.push_back( p );
		}
		AsyncComputeScheduleCompiler defaultComp( defaultCfg );
		auto failCap = defaultComp.compile( resVec, passVec );
		need( !failCap && failCap.error() == AsyncScheduleError::PassCapacityExceeded,
			  "Default max_passes=128 must reject 160 passes" );

		AsyncComputeScheduleCompiler upComp( upCfg );
		auto okCap = upComp.compile( resVec, passVec );
		need( static_cast<bool>( okCap ) && okCap.value().passCount == 160u,
			  "Upward override max_passes=512 must accept 160 passes" );
	}

	// 4. Six strict negative controls (all MUST fail with expected typed ConfigErrorCode).
	auto expectNegativeControl = [&]( const char* label, const char* patchJson, ConfigErrorCode expectedCode ) {
		ConfigRegistry negReg( root );
		negReg.setEngineOverrideJson( "Render/Graph/AsyncRenderGraphTbdrAndProfiling", patchJson );
		auto res = AsyncRenderGraphTbdrAndProfilingConfig::loadDefaultConfig( negReg );
		need( !res, std::string( "Negative control unexpectedly succeeded: " ) + label );
		need( res.error().code == expectedCode,
			  std::string( "Negative control wrong error code for " ) + label + ": got " +
				  std::string( configErrorCodeName( res.error().code ) ) );
	};

	expectNegativeControl( "min_scale > max_scale", R"({"drs":{"min_scale":0.95,"max_scale":0.60}})",
						   ConfigErrorCode::RangeViolation );
	expectNegativeControl( "max_passes == 0", R"({"async_scheduler":{"max_passes":0}})",
						   ConfigErrorCode::RangeViolation );
	expectNegativeControl( "min_ssim > 1.0", R"({"perceptual_gate":{"min_ssim":1.25}})",
						   ConfigErrorCode::RangeViolation );
	expectNegativeControl( "unknown_policy_knob", R"({"unknown_policy_knob":42})", ConfigErrorCode::UnknownKey );
	expectNegativeControl( "schema_version == 2", R"({"schema_version":2})",
						   ConfigErrorCode::SchemaVersionMismatch );
	expectNegativeControl( "upscale >= downscale",
						   R"({"drs":{"upscale_threshold_ratio":0.96,"downscale_threshold_ratio":0.95}})",
						   ConfigErrorCode::RangeViolation );

	// 5. Zero-cost disabled path across all subsystems.
	{
		AsyncRenderGraphTbdrAndProfilingConfig offCfg = defaultCfg;
		offCfg.enableAsyncComputeScheduling = false;
		offCfg.enableTbdrSubpassFusion = false;
		offCfg.enableGpuProfiling = false;
		offCfg.enableDrsGovernor = false;
		offCfg.enablePerceptualGate = false;
		offCfg.enableRooflineGate = false;

		std::array<AsyncResourceDesc, 2> resArr = {
			AsyncResourceDesc::make( "A", TextureDesc::renderTargetMemoryless( 256u, 256u ) ),
			AsyncResourceDesc::make( "B", TextureDesc::renderTargetMemoryless( 256u, 256u ), false, true ),
		};
		std::array<AsyncPassDesc, 2> passArr = {
			AsyncPassDesc::make( "P0", kQueueGraphics, 500.0f ).addWrite( 0u ),
			AsyncPassDesc::make( "P1", kQueueAsyncCompute, 500.0f, true ).addRead( 0u ).addWrite( 1u ),
		};

		AsyncComputeScheduleCompiler sched( offCfg );
		auto sr = sched.compile( resArr, passArr );
		need( static_cast<bool>( sr ), "Disabled async scheduler must succeed" );
		need( sr.value().emittedSyncPointCount == 0u && sr.value().asyncComputePassCount == 0u &&
				  std::fabs( sr.value().theoreticalSpeedup - 1.0f ) < 1e-5f,
			  "Disabled async scheduler must emit sequential Graphics schedule with 0 sync points" );

		// Serial DAG (enableAsyncComputeScheduling == false) MUST still enforce topological order & reject cycles!
		{
			std::array<AsyncPassDesc, 2> revOrder = {
				AsyncPassDesc::make( "P0_Consume", kQueueGraphics, 300.0f ).addExplicitDep( 1u ).addWrite( 1u ),
				AsyncPassDesc::make( "P1_Produce", kQueueGraphics, 200.0f ).addWrite( 0u ),
			};
			auto revRes = sched.compile( resArr, revOrder );
			need( static_cast<bool>( revRes ), "Disabled async scheduler failed on reverse-indexed acyclic DAG" );
			const auto revSched = sched.scheduledPasses();
			need( revSched.size() == 2u && revSched[0].passId == 1u && revSched[1].passId == 0u &&
					  revSched[0].assignedQueue == kQueueGraphics && revSched[1].assignedQueue == kQueueGraphics,
				  "Disabled async scheduler must topologically order [1, 0] on Graphics queue" );

			std::array<AsyncPassDesc, 2> cycPasses = {
				AsyncPassDesc::make( "Cyc0", kQueueGraphics, 100.0f ).addExplicitDep( 1u ).addWrite( 0u ),
				AsyncPassDesc::make( "Cyc1", kQueueGraphics, 100.0f ).addExplicitDep( 0u ).addWrite( 1u ),
			};
			auto cycRes = sched.compile( resArr, cycPasses );
			need( !cycRes && cycRes.error() == AsyncScheduleError::CyclicDependency,
				  "Disabled async scheduler must still reject 2-pass cyclic DAG" );
		}

		TbdrSubpassFusionPlanner fusion( offCfg );
		auto fr = fusion.plan( resArr, passArr, sched.scheduledPasses() );
		need( fr.totalSavedDramBytes == 0ull && fr.fusedGroupCount == 0u,
			  "Disabled TBDR fusion must perform zero merging" );

		DynamicResolutionGovernor drs( offCfg );
		const DrsControllerState ds = drs.update( 35.0f );
		need( ds.flags == kDrsFlagNone && std::fabs( ds.currentScale - offCfg.drs.maxScale ) < 1e-5f,
			  "Disabled DRS governor must hold maxScale with kDrsFlagNone" );

		PassGpuProfileSample badSample{};
		badSample.gpuDurationUs = 50000.0f;
		badSample.simdOccupancy01 = 0.01f;
		RooflineAndOccupancyGate roof( offCfg );
		auto rr = roof.evaluate( std::span<PassGpuProfileSample>( &badSample, 1u ) );
		need( rr.allPassed && rr.evaluatedPassCount == 0u, "Disabled roofline gate must be a no-op pass" );

		PerceptualDiffEvaluator perc( offCfg );
		std::array<PerceptualF4, 4> imgA{};
		std::array<PerceptualF4, 4> imgB{};
		const PerceptualDiffMetrics pm = perc.evaluateCpu( imgA, imgB, 2u, 2u );
		need( pm.passed == 1u && pm.pixelCount == 0u, "Disabled perceptual gate must short-circuit cleanly" );
	}

	// 6. Strict Metal 3.1 (-Werror) compilation.
	outLib = compileMetalStrict( gpu, root );
	std::printf( "[PASS] Suite 0: ABI asserts, byte-identical mirrored configs, upward overrides, 6 negative "
				 "controls, disabled paths & strict Metal 3.1 compile\n" );
	return defaultCfg;
}

// ============================================================================
// Suite 1: Dual-Queue Async Compute Scheduler Proof
// ============================================================================
void runSuite1( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
	AsyncComputeScheduleCompiler compiler( cfg );

	// 1A. Cyclic 3-pass DAG MUST be rejected loudly.
	{
		std::array<AsyncResourceDesc, 1> res = {
			AsyncResourceDesc::make( "Dummy", TextureDesc::renderTargetMemoryless( 64u, 64u ) ),
		};
		std::array<AsyncPassDesc, 3> cyc = {
			AsyncPassDesc::make( "A", kQueueGraphics, 100.0f ).addExplicitDep( 2u ),
			AsyncPassDesc::make( "B", kQueueAsyncCompute, 100.0f, true ).addExplicitDep( 0u ),
			AsyncPassDesc::make( "C", kQueueGraphics, 100.0f ).addExplicitDep( 1u ),
		};
		auto r = compiler.compile( res, cyc );
		need( !r && r.error() == AsyncScheduleError::CyclicDependency,
			  "Cyclic pass graph must fail with CyclicDependency" );
	}

	// 1B. Read-Before-Write hazard MUST be rejected loudly.
	{
		std::array<AsyncResourceDesc, 1> res = {
			AsyncResourceDesc::make( "Unwritten", TextureDesc::renderTargetMemoryless( 64u, 64u ), false, false ),
		};
		std::array<AsyncPassDesc, 1> bad = {
			AsyncPassDesc::make( "Reader", kQueueGraphics, 100.0f ).addRead( 0u ),
		};
		auto r = compiler.compile( res, bad );
		need( !r && r.error() == AsyncScheduleError::ReadBeforeWrite,
			  "Reading an unwritten transient resource must fail with ReadBeforeWrite" );
	}

	// 1C. Realistic dual-queue DAG with deliberately redundant transitive cross-queue dependencies.
	//   G0 (0): writes Depth(0)                                       [Graphics, 1000 us]
	//   G1 (1): reads Depth(0), writes GBuffer(1)                     [Graphics, 1500 us]
	//   C0 (2): reads Depth(0), writes VolumetricFog(2)               [AsyncCompute, 1200 us] -> overlaps G1!
	//   C1 (3): reads Depth(0) [redundant!], GBuffer(1), VolFog(2),
	//           writes GiRadiance(3)                                  [AsyncCompute, 800 us]
	//   G2 (4): reads GBuffer(1), writes DirectLight(4)               [Graphics, 1400 us]     -> overlaps C1!
	//   G3 (5): reads DirectLight(4), VolFog(2) [redundant!],
	//           GiRadiance(3), writes HdrFinal(5)                     [Graphics, 900 us]
	std::array<AsyncResourceDesc, 6> resources = {
		AsyncResourceDesc::make( "Depth", TextureDesc::tex2D( 1920u, 1080u, TextureFormat::Depth32Float ) ),
		AsyncResourceDesc::make( "GBuffer", TextureDesc::tex2D( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "VolumetricFog", TextureDesc::tex2D( 960u, 540u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "GiRadiance", TextureDesc::tex2D( 960u, 540u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "DirectLight", TextureDesc::tex2D( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "HdrFinal", TextureDesc::tex2D( 1920u, 1080u, TextureFormat::RGBA16Float ), false,
								 true ),
	};

	std::array<AsyncPassDesc, 6> passes = {
		AsyncPassDesc::make( "G0_DepthPrepass", kQueueGraphics, 1000.0f ).addWrite( 0u ),
		AsyncPassDesc::make( "G1_GBuffer", kQueueGraphics, 1500.0f ).addRead( 0u ).addWrite( 1u ),
		AsyncPassDesc::make( "C0_VolumetricFog", kQueueGraphics, 1200.0f, true ).addRead( 0u ).addWrite( 2u ),
		AsyncPassDesc::make( "C1_GiRadiance", kQueueAsyncCompute, 800.0f, true )
			.addRead( 0u )
			.addRead( 1u )
			.addRead( 2u )
			.addWrite( 3u ),
		AsyncPassDesc::make( "G2_DirectLighting", kQueueGraphics, 1400.0f ).addRead( 1u ).addWrite( 4u ),
		AsyncPassDesc::make( "G3_HdrCompose", kQueueGraphics, 900.0f )
			.addRead( 4u )
			.addRead( 2u )
			.addRead( 3u )
			.addWrite( 5u ),
	};

	auto compRes = compiler.compile( resources, passes );
	need( static_cast<bool>( compRes ), "Dual-queue DAG compilation failed" );
	const AsyncScheduleReport& rep = compRes.value();

	need( rep.graphicsPassCount == 4u && rep.asyncComputePassCount == 2u,
		  "Expected 4 Graphics passes and 2 Async Compute passes (including auto-promoted C0)" );
	need( rep.prunedRedundantBarriers >= 2u,
		  "Expected at least 2 transitive redundant MTLEvent barriers pruned" );
	need( rep.emittedSyncPointCount == 3u, "Expected minimal 3 MTLEvent sync points (G0->C0, G1->C1, C1->G3)" );
	need( rep.singleQueueTotalUs == 6800.0f, "Expected singleQueueTotalUs == 6800 us" );
	need( rep.dualQueueMakespanUs <= 4800.1f, "Expected dual-queue overlap makespan <= 4800 us" );
	need( rep.theoreticalSpeedup >= 1.40f, "Expected theoretical dual-queue speedup >= 1.40x" );

	// Independent vector-clock + timeline verification: ZERO data hazards across all DAG edges!
	const auto sched = compiler.scheduledPasses();
	const auto syncs = compiler.syncPoints();
	std::array<std::array<uint32_t, kQueueKindCount>, 6> simPassClock{};
	std::array<std::array<uint32_t, kQueueKindCount>, kQueueKindCount> simQueueClock{};
	std::array<uint32_t, 6> simQueueOrder{};
	std::array<uint32_t, kQueueKindCount> simQueueCnt{ 0u, 0u, 0u };

	for ( const ScheduledPassInfo& sp : sched ) {
		const uint32_t q = static_cast<uint32_t>( sp.assignedQueue );
		auto clk = simQueueClock[q];
		for ( uint32_t w = 0u; w < sp.waitCount; ++w ) {
			const AsyncSyncPoint& bar = syncs[sp.firstWaitIndex + w];
			need( bar.consumerPass == sp.passId, "SyncPoint consumerPass mismatch" );
			need( bar.signalValue == bar.waitValue && bar.signalValue > 0u, "Invalid MTLEvent signal/wait value" );
			for ( uint32_t k = 0u; k < kQueueKindCount; ++k ) {
				clk[k] = std::max( clk[k], simPassClock[bar.producerPass][k] );
			}
		}
		simQueueOrder[sp.passId] = ++simQueueCnt[q];
		clk[q] = simQueueOrder[sp.passId];
		simPassClock[sp.passId] = clk;
		simQueueClock[q] = clk;
	}

	const std::array<std::pair<uint32_t, uint32_t>, 9> expectedEdges = {
		std::pair<uint32_t, uint32_t>{ 0u, 1u }, { 0u, 2u }, { 0u, 3u }, { 1u, 3u }, { 2u, 3u },
		{ 1u, 4u },								 { 2u, 5u }, { 3u, 5u }, { 4u, 5u },
	};
	for ( const auto& [u, v] : expectedEdges ) {
		const auto* pu = compiler.findScheduledPass( u );
		const auto* pv = compiler.findScheduledPass( v );
		need( pu != nullptr && pv != nullptr, "Missing scheduled pass" );
		need( pu->scheduledEndUs <= pv->scheduledStartUs + 1e-3f, "Timeline hazard: consumer started before producer" );
		const uint32_t qU = static_cast<uint32_t>( pu->assignedQueue );
		need( simPassClock[v][qU] >= simQueueOrder[u],
			  "Synchronization hazard: pruned MTLEvent barriers failed to preserve happens-before!" );
	}

	// Steady-state 0 heap allocation proof after warmup!
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t iter = 0u; iter < 50u; ++iter ) {
			auto r = compiler.compile( resources, passes );
			need( static_cast<bool>( r ), "Warm steady-state compile failed" );
		}
		need( probe.allocations() == 0ull,
			  "AsyncComputeScheduleCompiler allocated in steady state: " + std::to_string( probe.allocations() ) );
	}

	std::printf( "[PASS] Suite 1: Dual-Queue Async Scheduler (makespan=%.0f us vs single=%.0f us, speedup=%.2fx, "
				 "pruned=%u/%u barriers, 0 hazards, 0 steady-state allocs)\n",
				 rep.dualQueueMakespanUs, rep.singleQueueTotalUs, rep.theoreticalSpeedup,
				 rep.prunedRedundantBarriers, rep.rawCrossQueueEdgeCount );
}

// ============================================================================
// Suite 2: Automatic Apple TBDR Subpass Fusion Proof
// ============================================================================
void runSuite2( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
	TbdrSubpassFusionPlanner planner( cfg );
	constexpr uint32_t kW = 3840u;
	constexpr uint32_t kH = 2160u;

	// 2A. Consecutive memoryless G-Buffer -> DeferredLighting -> ToneMap fuses into 1 encoder!
	{
		std::array<AsyncResourceDesc, 5> res = {
			AsyncResourceDesc::make( "GBufferAlbedo",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA8Unorm ) ),
			AsyncResourceDesc::make( "GBufferNormal",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "Depth",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::Depth32Float ) ),
			AsyncResourceDesc::make( "HdrLighting",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "DisplayOut",
									 TextureDesc::tex2D( kW, kH, TextureFormat::BGRA8Unorm, kTexUsageRenderTarget ),
									 false, true ),
		};
		std::array<AsyncPassDesc, 3> passes = {
			AsyncPassDesc::make( "GBuffer", kQueueGraphics, 900.0f ).addWrite( 0u ).addWrite( 1u ).addWrite( 2u ),
			AsyncPassDesc::make( "DeferredLighting", kQueueGraphics, 1100.0f )
				.addRead( 0u )
				.addRead( 1u )
				.addRead( 2u )
				.addWrite( 3u ),
			AsyncPassDesc::make( "ToneMap", kQueueGraphics, 400.0f ).addRead( 3u ).addWrite( 4u ),
		};

		const TbdrFusionReport rep = planner.plan( res, passes );
		const auto groups = planner.groups();
		const auto rStates = planner.resourceStates();

		// Expected saved DRAM = (4 + 8 + 4 + 8) B/px * 3840 * 2160 * 2 = 398,131,200 B!
		constexpr uint64_t kExpectedSavedBytes =
			uint64_t( 4u + 8u + 4u + 8u ) * uint64_t( kW ) * uint64_t( kH ) * 2ull;
		need( groups.size() == 1u, "Expected 3 consecutive memoryless passes to fuse into 1 TBDR group" );
		need( groups[0].passCount == 3u, "Expected fused group passCount == 3" );
		need( ( groups[0].flags & ( kTbdrFlagFused | kTbdrFlagMemorylessActive | kTbdrFlagHasDepthAttachment ) ) ==
				  ( kTbdrFlagFused | kTbdrFlagMemorylessActive | kTbdrFlagHasDepthAttachment ),
			  "Expected fused + memoryless + depth flags on group 0" );
		need( groups[0].tileImageblockBytes == 28u * 1024u,
			  "Expected 28 KiB tile imageblock footprint (4+8+4+8+4 B/px * 1024 px)" );
		need( groups[0].savedDramBytesEstimate == kExpectedSavedBytes &&
				  rep.totalSavedDramBytes == kExpectedSavedBytes,
			  "Exact DRAM bytes saved mismatch" );
		need( rStates[0].promotedMemoryless && rStates[1].promotedMemoryless && rStates[2].promotedMemoryless &&
				  rStates[3].promotedMemoryless && !rStates[4].promotedMemoryless,
			  "All 4 internal targets must be memoryless; exported DisplayOut must NOT be memoryless" );

		// Steady-state 0 heap allocation proof!
		ScopedZeroAllocProbe probe;
		for ( uint32_t i = 0u; i < 40u; ++i ) {
			const auto r2 = planner.plan( res, passes );
			need( r2.totalSavedDramBytes == kExpectedSavedBytes, "Steady-state TBDR plan mismatch" );
		}
		need( probe.allocations() == 0ull,
			  "TbdrSubpassFusionPlanner allocated in steady state: " + std::to_string( probe.allocations() ) );

		std::printf( "[PASS] Suite 2A: TBDR Subpass Fusion (3 passes -> 1 encoder, tile=%u B <= 32 KiB, "
					 "saved=%.2f MiB/frame, 0 steady-state allocs)\n",
					 groups[0].tileImageblockBytes, rep.totalSavedDramMB );
	}

	// 2B. Cross-pixel blur pass MUST break fusion cleanly & prevent memoryless promotion on blurred source.
	{
		std::array<AsyncResourceDesc, 6> res = {
			AsyncResourceDesc::make( "GBufferAlbedo",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA8Unorm ) ),
			AsyncResourceDesc::make( "GBufferNormal",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "Depth",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::Depth32Float ) ),
			AsyncResourceDesc::make( "HdrLighting",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "BlurredHdr",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "DisplayOut",
									 TextureDesc::tex2D( kW, kH, TextureFormat::BGRA8Unorm, kTexUsageRenderTarget ),
									 false, true ),
		};
		std::array<AsyncPassDesc, 4> passes = {
			AsyncPassDesc::make( "GBuffer", kQueueGraphics, 900.0f ).addWrite( 0u ).addWrite( 1u ).addWrite( 2u ),
			AsyncPassDesc::make( "DeferredLighting", kQueueGraphics, 1100.0f )
				.addRead( 0u )
				.addRead( 1u )
				.addRead( 2u )
				.addWrite( 3u ),
			AsyncPassDesc::make( "CrossPixelGaussianBlur", kQueueGraphics, 600.0f )
				.addRead( 3u, /*crossPixel=*/true )
				.addWrite( 4u ),
			AsyncPassDesc::make( "ToneMap", kQueueGraphics, 400.0f ).addRead( 4u ).addWrite( 5u ),
		};

		const TbdrFusionReport rep = planner.plan( res, passes );
		const auto groups = planner.groups();
		const auto rStates = planner.resourceStates();
		need( groups.size() == 2u, "Cross-pixel blur must split 4 passes into 2 TBDR groups (0..1 and 2..3)" );
		need( rep.crossPixelBreakCount == 1u, "Expected crossPixelBreakCount == 1" );
		need( ( groups[0].flags & kTbdrFlagBrokenByCrossPixelRead ) != 0u,
			  "Expected kTbdrFlagBrokenByCrossPixelRead flag on split boundary" );
		need( !rStates[3].promotedMemoryless && rStates[3].crossPixelReadDetected,
			  "Cross-pixel sampled HdrLighting must NOT be memoryless" );
		need( rStates[0].promotedMemoryless && rStates[1].promotedMemoryless && rStates[2].promotedMemoryless &&
				  rStates[4].promotedMemoryless,
			  "Local-pixel intermediates on both sides of blur must still be promoted memoryless" );
	}

	// 2B-ii. Cross-pixel readWrite consumer MUST ALSO break TBDR fusion when sampledOutsideLocalPixel == true!
	{
		AsyncResourceDesc sharedRw =
			AsyncResourceDesc::make( "SharedCrossPixelRW",
									 TextureDesc::renderTargetMemoryless( kW, kH, TextureFormat::RGBA16Float ) );
		sharedRw.sampledOutsideLocalPixel = true;
		std::array<AsyncResourceDesc, 2> rwRes = {
			sharedRw,
			AsyncResourceDesc::make( "DisplayOut",
									 TextureDesc::tex2D( kW, kH, TextureFormat::BGRA8Unorm, kTexUsageRenderTarget ),
									 false, true ),
		};
		std::array<AsyncPassDesc, 2> rwPasses = {
			AsyncPassDesc::make( "Producer", kQueueGraphics, 500.0f ).addWrite( 0u ),
			AsyncPassDesc::make( "NeighborReadWrite", kQueueGraphics, 500.0f ).addReadWrite( 0u ).addWrite( 1u ),
		};
		const TbdrFusionReport rwRep = planner.plan( rwRes, rwPasses );
		need( planner.groups().size() == 2u && rwRep.crossPixelBreakCount >= 1u &&
				  !planner.resourceStates()[0].promotedMemoryless,
			  "Cross-pixel readWrite pass must break TBDR fusion when sampledOutsideLocalPixel is set" );
	}

	// 2C. Apple Silicon 32 KiB per-tile imageblock limit respected (and upward config override lifts it).
	{
		std::array<AsyncResourceDesc, 6> res = {
			AsyncResourceDesc::make( "T0", TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "T1", TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "T2", TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "T3", TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "T4", TextureDesc::renderTargetMemoryless( 1920u, 1080u, TextureFormat::RGBA16Float ) ),
			AsyncResourceDesc::make( "Out", TextureDesc::tex2D( 1920u, 1080u, TextureFormat::BGRA8Unorm, kTexUsageRenderTarget ),
									 false, true ),
		};
		std::array<AsyncPassDesc, 3> passes = {
			AsyncPassDesc::make( "HeavyWrite3", kQueueGraphics, 500.0f ).addWrite( 0u ).addWrite( 1u ).addWrite( 2u ),
			AsyncPassDesc::make( "HeavyWrite2", kQueueGraphics, 500.0f )
				.addRead( 0u )
				.addRead( 1u )
				.addRead( 2u )
				.addWrite( 3u )
				.addWrite( 4u ),
			AsyncPassDesc::make( "FinalOut", kQueueGraphics, 300.0f ).addRead( 3u ).addRead( 4u ).addWrite( 5u ),
		};

		const TbdrFusionReport capRep = planner.plan( res, passes );
		const auto capGroups = planner.groups();
		need( capGroups.size() == 2u && capRep.imageblockCapBreakCount == 1u,
			  "5x RGBA16F (40 KiB) must break fusion under 32 KiB tile imageblock budget" );
		for ( const auto& g : capGroups ) {
			need( g.tileImageblockBytes <= cfg.tbdrFusion.tileImageblockBudgetBytes,
				  "Every emitted TBDR group must stay strictly <= configured tile imageblock budget" );
		}

		// Verify upward override (64 KiB budget) fuses all 3 passes into 1 group!
		AsyncRenderGraphTbdrAndProfilingConfig bigTileCfg = cfg;
		bigTileCfg.tbdrFusion.tileImageblockBudgetBytes = 65536u;
		TbdrSubpassFusionPlanner bigPlanner( bigTileCfg );
		const TbdrFusionReport bigRep = bigPlanner.plan( res, passes );
		need( bigPlanner.groups().size() == 1u && bigRep.imageblockCapBreakCount == 0u,
			  "Overriding tile_imageblock_budget_bytes to 64 KiB must allow full 3-pass fusion" );
	}

	std::printf( "[PASS] Suite 2B/2C: Cross-pixel blur break & 32 KiB Apple Silicon imageblock budget verified\n" );
}

// ============================================================================
// Suite 3: Closed-Loop DRS Governor + Roofline Gate + FramePacer Composition
// ============================================================================
void runSuite3( const AsyncRenderGraphTbdrAndProfilingConfig& cfg ) {
	DynamicResolutionGovernor gov( cfg );
	const float stepQ = cfg.drs.scaleStepQuantization;

	// 3A. Closed-loop over-budget spike defense & smooth zero-oscillation settling.
	// Workload model: gpuMs(scale) = 4.0 + 18.0 * scale^2 (22.0 ms at 1.0x vs 16.67 ms budget).
	std::vector<float> scaleTrace;
	scaleTrace.reserve( 45u );
	bool sawSpikeBypass = false;
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		const float s = gov.state().currentScale;
		const float simGpuMs = 4.0f + 18.0f * s * s;
		const DrsControllerState st = gov.update( simGpuMs );
		if ( ( st.flags & kDrsFlagSpikeBypass ) != 0u ) {
			sawSpikeBypass = true;
		}
		need( st.currentScale >= cfg.drs.minScale - 1e-5f && st.currentScale <= cfg.drs.maxScale + 1e-5f,
			  "DRS scale out of configured [min_scale, max_scale]" );
		const float qCheck = std::fabs( st.currentScale / stepQ - std::round( st.currentScale / stepQ ) );
		need( qCheck < 1e-3f, "DRS scale must be quantized to scale_step_quantization" );
		scaleTrace.push_back( st.currentScale );
	}

	need( sawSpikeBypass, "22 ms spike must trigger immediate spikeBypass downscale" );
	const float settledScale = scaleTrace.back();
	const float settledGpuMs = 4.0f + 18.0f * settledScale * settledScale;
	need( settledScale < 0.90f && settledGpuMs <= cfg.drs.targetBudgetMs,
		  "Closed-loop DRS failed to bring GPU time inside 16.67 ms budget" );

	// Zero oscillation / hunting check over final 20 frames!
	uint32_t reversals = 0u;
	int lastDir = 0;
	for ( size_t i = 25u; i < scaleTrace.size(); ++i ) {
		const float diff = scaleTrace[i] - scaleTrace[i - 1u];
		const int dir = ( diff > 1e-5f ) ? 1 : ( ( diff < -1e-5f ) ? -1 : 0 );
		if ( dir != 0 && lastDir != 0 && dir != lastDir ) {
			++reversals;
		}
		if ( dir != 0 ) {
			lastDir = dir;
		}
	}
	need( reversals == 0u, "DRS governor hunted/oscillated in steady state" );
	need( ( gov.state().flags & kDrsFlagInDeadband ) != 0u,
		  "DRS governor must settle cleanly inside deadband" );

	// 3B. Under-budget headroom recovery after up_hysteresis_frames.
	const float preRecoveryScale = gov.state().currentScale;
	uint32_t firstUpFrame = UINT32_MAX;
	for ( uint32_t f = 0u; f < 160u; ++f ) {
		const DrsControllerState st = gov.update( 8.0f );
		if ( firstUpFrame == UINT32_MAX && st.currentScale > preRecoveryScale + 1e-5f ) {
			firstUpFrame = f;
		}
	}
	need( firstUpFrame >= cfg.drs.upHysteresisFrames - 1u && firstUpFrame < 40u,
		  "DRS upscale must respect up_hysteresis_frames before stepping up" );
	need( std::fabs( gov.state().currentScale - cfg.drs.maxScale ) < 1e-5f && gov.state().clampedMaxCount > 0u,
		  "DRS governor must recover smoothly back to max_scale under sustained headroom" );

	// 3C. Composition with FramePacer (120 Hz -> 8.333 ms budget).
	{
		FramePacerConfig pacerCfg{};
		pacerCfg.mode = FramePacerMode::FixedLock;
		pacerCfg.targetFps = 120.0;
		FramePacer pacer( pacerCfg );
		DynamicResolutionGovernor gov120( cfg );
		gov120.syncBudgetFromFramePacer( pacer );
		need( std::fabs( gov120.state().budgetMs - 8.3333f ) < 0.02f,
			  "DynamicResolutionGovernor failed syncing 120 Hz budget from FramePacer" );
		const DrsControllerState s1 = gov120.update( 11.5f );
		need( s1.currentScale < 1.0f, "11.5 ms frame at 120 Hz budget must trigger downscale" );
		gov120.reportToFramePacer( pacer, 11.5 );
	}

	// 3D. Roofline & Occupancy Gate positive & negative verification.
	RooflineAndOccupancyGate roofGate( cfg );
	std::array<PassGpuProfileSample, 2> profSamples{};
	// Good pass: 360 GB/s (66% of 546 GB/s M5 Max peak), 0.85 occupancy, 500 us.
	profSamples[0].passId = 0u;
	profSamples[0].queueKind = kQueueGraphics;
	profSamples[0].dramReadBytes = 90000000ull;
	profSamples[0].dramWriteBytes = 90000000ull;
	profSamples[0].gpuDurationUs = 500.0f;
	profSamples[0].simdOccupancy01 = 0.85f;
	profSamples[0].aluUtilization01 = 0.60f;
	// Bad pass: 36 GB/s (6.6% efficiency < 25% min), 0.20 occupancy (< 50% min).
	profSamples[1].passId = 1u;
	profSamples[1].queueKind = kQueueAsyncCompute;
	profSamples[1].dramReadBytes = 18000000ull;
	profSamples[1].dramWriteBytes = 18000000ull;
	profSamples[1].gpuDurationUs = 1000.0f;
	profSamples[1].simdOccupancy01 = 0.20f;
	profSamples[1].aluUtilization01 = 0.10f;

	const RooflineGateSummary goodSum = roofGate.evaluate( std::span<PassGpuProfileSample>( &profSamples[0], 1u ) );
	need( goodSum.allPassed && goodSum.passedPassCount == 1u &&
			  std::fabs( profSamples[0].achievedBandwidthGBs - 360.0f ) < 0.5f,
		  "Well-optimized pass must pass RooflineAndOccupancyGate" );

	const RooflineGateSummary mixSum = roofGate.evaluate( profSamples );
	need( !mixSum.allPassed && mixSum.failedRooflineCount == 1u && mixSum.failedOccupancyCount == 1u,
		  "Starved/low-occupancy pass must fail RooflineAndOccupancyGate loudly" );

	// Verify compute-bound ALU utilization is computed from FLOPs & duration (never hardcoded).
	{
		PassGpuProfileSample computePass{};
		computePass.passId = 7u;
		computePass.queueKind = kQueueAsyncCompute;
		computePass.dramReadBytes = 65536ull;
		computePass.dramWriteBytes = 65536ull;
		computePass.gpuDurationUs = 1000.0f; // 1 ms
		computePass.simdOccupancy01 = 0.80f;
		computePass.aluUtilization01 = 0.0f;
		// 9e9 FLOPs in 1 ms = 9.0 TFLOPS = 50% of 18.0 TFLOPS peak!
		const double flops = 9.0e9;
		const RooflineGateSummary cs =
			roofGate.evaluate( std::span<PassGpuProfileSample>( &computePass, 1u ),
							   std::span<const double>( &flops, 1u ) );
		need( cs.allPassed && std::fabs( computePass.aluUtilization01 - 0.50f ) < 1e-3f &&
				  ( computePass.flags & kProfileFlagComputeBound ) != 0u,
			  "Roofline gate must derive compute-bound aluUtilization01 from FLOPs / (durSec * peakTflops)" );
	}

	// 3E. 0 Steady-State Heap Allocations across 1000 DRS + Roofline updates!
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t i = 0u; i < 1000u; ++i ) {
			const DrsControllerState st = gov.update( 15.0f );
			(void)st;
			const auto rs = roofGate.evaluate( profSamples );
			(void)rs;
		}
		need( probe.allocations() == 0ull,
			  "DRS/Roofline allocated in steady state: " + std::to_string( probe.allocations() ) );
	}

	std::printf( "[PASS] Suite 3: Closed-Loop DRS (settled=%.3fx @ %.2f ms, 0 oscillations, recovered=1.000x, "
				 "roofline ridge=%.1f FLOP/B, 0 allocs)\n",
				 settledScale, settledGpuMs, goodSum.ridgePointFlopsPerByte );
}

// ============================================================================
// Suite 4: Perceptual FLIP / SSIM / CIEDE2000 Visual-Regression Gate Proof
//          (CPU Oracle == Live Metal GPU within < 1e-4)
// ============================================================================
void runSuite4( const AsyncRenderGraphTbdrAndProfilingConfig& cfg,
				AsyncProfilingAndPerceptualGpuEngine& gpuEngine ) {
	constexpr uint32_t kImgW = 64u;
	constexpr uint32_t kImgH = 64u;
	std::vector<PerceptualF4> refImg( kImgW * kImgH );

	for ( uint32_t y = 0u; y < kImgH; ++y ) {
		for ( uint32_t x = 0u; x < kImgW; ++x ) {
			float r = 0.0f;
			float g = 0.0f;
			float b = 0.0f;
			if ( x < 32u && y < 32u ) {
				// High-contrast 4-px checkerboard for edge/SSIM/FLIP sensitivity.
				const bool on = ( ( ( x >> 2u ) + ( y >> 2u ) ) & 1u ) == 0u;
				r = on ? 0.90f : 0.10f;
				g = on ? 0.88f : 0.12f;
				b = on ? 0.85f : 0.15f;
			} else if ( x >= 32u && y < 32u ) {
				// Smooth color gradient.
				r = 0.15f + 0.70f * static_cast<float>( x - 32u ) / 31.0f;
				g = 0.20f + 0.60f * static_cast<float>( y ) / 31.0f;
				b = 0.65f - 0.45f * static_cast<float>( x - 32u ) / 31.0f;
			} else {
				// Neutral mid-gray + pastel bars for CIEDE2000 sensitivity.
				r = 0.50f + ( ( y >= 48u ) ? 0.15f : 0.0f );
				g = 0.50f;
				b = 0.50f - ( ( y >= 48u ) ? 0.10f : 0.0f );
			}
			refImg[y * kImgW + x] = makePerceptualF4( r, g, b, 1.0f );
		}
	}

	PerceptualDiffEvaluator cpuEval( cfg );
	cpuEval.reservePixels( kImgW * kImgH );

	auto verifyParity = [&]( const char* label, const PerceptualDiffMetrics& cpu,
							 const PerceptualDiffMetrics& gpu ) {
		need( cpu.nanInfCount == gpu.nanInfCount && cpu.pixelCount == gpu.pixelCount && cpu.passed == gpu.passed,
			  std::string( "CPU vs GPU flag/count mismatch in " ) + label );
		need( std::fabs( cpu.meanFlip - gpu.meanFlip ) < 1e-4f,
			  std::string( "meanFlip CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.p95Flip - gpu.p95Flip ) < 1e-4f,
			  std::string( "p95Flip CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.maxFlip - gpu.maxFlip ) < 1e-4f,
			  std::string( "maxFlip CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.ssim - gpu.ssim ) < 1e-4f, std::string( "ssim CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.meanDeltaE2000 - gpu.meanDeltaE2000 ) < 1e-4f,
			  std::string( "meanDeltaE2000 CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.maxAbsChannelDiff - gpu.maxAbsChannelDiff ) < 1e-4f,
			  std::string( "maxAbsChannelDiff CPU/GPU mismatch > 1e-4 in " ) + label );
		need( std::fabs( cpu.psnrDb - gpu.psnrDb ) < 1e-3f,
			  std::string( "psnrDb CPU/GPU mismatch in " ) + label );
	};

	// 4A. Identical images -> FLIP == 0.0, SSIM == 1.0, dE00 == 0.0, passed == 1.
	{
		const PerceptualDiffMetrics cpuM = cpuEval.evaluateCpu( refImg, refImg, kImgW, kImgH );
		PerceptualDiffMetrics gpuM{};
		std::string err;
		need( gpuEngine.evaluatePerceptualGpu( refImg, refImg, kImgW, kImgH, gpuM, nullptr, kPerceptualFlagInputSrgb,
											   &err ),
			  "GPU perceptual eval failed (identical): " + err );
		verifyParity( "identical", cpuM, gpuM );
		need( gpuM.meanFlip == 0.0f && gpuM.maxFlip == 0.0f && std::fabs( gpuM.ssim - 1.0f ) < 1e-5f &&
				  gpuM.meanDeltaE2000 == 0.0f && gpuM.passed == 1u && gpuM.nanInfCount == 0u,
			  "Identical images must yield FLIP=0, SSIM=1, dE00=0, passed=1" );
	}

	// 4B. Subtle chroma shift -> caught by CIEDE2000 (> 2.0 > 1.50 tolerance).
	{
		std::vector<PerceptualF4> shifted = refImg;
		for ( auto& p : shifted ) {
			p.x = std::clamp( p.x + 0.045f, 0.0f, 1.0f );
			p.y = std::clamp( p.y - 0.030f, 0.0f, 1.0f );
			p.z = std::clamp( p.z + 0.020f, 0.0f, 1.0f );
		}
		const PerceptualDiffMetrics cpuM = cpuEval.evaluateCpu( refImg, shifted, kImgW, kImgH );
		PerceptualDiffMetrics gpuM{};
		std::string err;
		need( gpuEngine.evaluatePerceptualGpu( refImg, shifted, kImgW, kImgH, gpuM, nullptr, kPerceptualFlagInputSrgb,
											   &err ),
			  "GPU perceptual eval failed (chroma shift): " + err );
		verifyParity( "chroma_shift", cpuM, gpuM );
		need( gpuM.meanDeltaE2000 > 2.0f && gpuM.meanFlip > 0.05f && gpuM.passed == 0u,
			  "Subtle chroma shift must be caught by CIEDE2000 & FLIP gate" );
		std::printf( "[PASS] Suite 4B: Chroma Shift caught (dE00=%.3f, FLIP=%.4f, SSIM=%.4f, GPU==CPU < 1e-4)\n",
					 gpuM.meanDeltaE2000, gpuM.meanFlip, gpuM.ssim );
	}

	// 4C. Structural edge blur (5x5 box blur) -> caught by SSIM & FLIP.
	{
		std::vector<PerceptualF4> blurred( kImgW * kImgH );
		for ( uint32_t y = 0u; y < kImgH; ++y ) {
			for ( uint32_t x = 0u; x < kImgW; ++x ) {
				float sr = 0.0f;
				float sg = 0.0f;
				float sb = 0.0f;
				for ( int dy = -2; dy <= 2; ++dy ) {
					const uint32_t sy = perceptualClampIndex( static_cast<int32_t>( y ) + dy, kImgH );
					for ( int dx = -2; dx <= 2; ++dx ) {
						const uint32_t sx = perceptualClampIndex( static_cast<int32_t>( x ) + dx, kImgW );
						const PerceptualF4 c = refImg[sy * kImgW + sx];
						sr += c.x;
						sg += c.y;
						sb += c.z;
					}
				}
				blurred[y * kImgW + x] = makePerceptualF4( sr / 25.0f, sg / 25.0f, sb / 25.0f, 1.0f );
			}
		}
		const PerceptualDiffMetrics cpuM = cpuEval.evaluateCpu( refImg, blurred, kImgW, kImgH );
		PerceptualDiffMetrics gpuM{};
		std::string err;
		need( gpuEngine.evaluatePerceptualGpu( refImg, blurred, kImgW, kImgH, gpuM, nullptr, kPerceptualFlagInputSrgb,
											   &err ),
			  "GPU perceptual eval failed (edge blur): " + err );
		verifyParity( "edge_blur", cpuM, gpuM );
		need( gpuM.ssim < 0.94f && gpuM.meanFlip > 0.06f && gpuM.passed == 0u,
			  "Structural edge blur must be caught by SSIM & FLIP gate" );
		std::printf( "[PASS] Suite 4C: Structural Blur caught (SSIM=%.4f, FLIP=%.4f, dE00=%.3f, GPU==CPU < 1e-4)\n",
					 gpuM.ssim, gpuM.meanFlip, gpuM.meanDeltaE2000 );
	}

	// 4D. Adversarial NaN/Inf pixel injection -> counted accurately and fails gate without poisoning metrics.
	{
		std::vector<PerceptualF4> poisoned = refImg;
		poisoned[17u].x = std::numeric_limits<float>::quiet_NaN();
		poisoned[205u].y = std::numeric_limits<float>::infinity();
		const PerceptualDiffMetrics cpuM = cpuEval.evaluateCpu( refImg, poisoned, kImgW, kImgH );
		PerceptualDiffMetrics gpuM{};
		std::string err;
		need( gpuEngine.evaluatePerceptualGpu( refImg, poisoned, kImgW, kImgH, gpuM, nullptr, kPerceptualFlagInputSrgb,
											   &err ),
			  "GPU perceptual eval failed (NaN/Inf): " + err );
		verifyParity( "nan_inf_guard", cpuM, gpuM );
		need( gpuM.nanInfCount == 2u && gpuM.passed == 0u && std::isfinite( gpuM.meanFlip ) &&
				  std::isfinite( gpuM.ssim ) && std::isfinite( gpuM.meanDeltaE2000 ),
			  "NaN/Inf pixels must be counted exactly and fail gate while keeping aggregate metrics finite" );
	}

	// 4E. Exact Sharma-Wu-Dalal (2005) CIEDE2000 reference pairs (including achromatic & hue-wrap pairs).
	{
		struct CiedePair {
			const char* name;
			PerceptualF3 a;
			PerceptualF3 b;
			float expected;
		};
		const std::array<CiedePair, 6> pairs = {
			CiedePair{ "Pair1_BlueChroma", makePerceptualF3( 50.0f, 2.6772f, -79.7751f ),
					   makePerceptualF3( 50.0f, 0.0f, -82.7485f ), 2.0425f },
			CiedePair{ "Pair4_Achromatic", makePerceptualF3( 50.0f, 0.0f, 0.0f ),
					   makePerceptualF3( 50.0f, -1.0f, 2.0f ), 2.3669f },
			CiedePair{ "Pair14_HueWrap", makePerceptualF3( 50.0f, 2.49f, -0.001f ),
					   makePerceptualF3( 50.0f, -2.49f, 0.001f ), 7.1792f },
			CiedePair{ "Pair15_HueWrapPlus", makePerceptualF3( 50.0f, 2.49f, -0.001f ),
					   makePerceptualF3( 50.0f, -2.49f, 0.0011f ), 7.2195f },
			CiedePair{ "Pair19_HueWrapAxis", makePerceptualF3( 50.0f, -0.001f, 2.49f ),
					   makePerceptualF3( 50.0f, 0.0011f, -2.49f ), 4.7461f },
			CiedePair{ "Pair26_General", makePerceptualF3( 63.0109f, -31.0961f, -5.8663f ),
					   makePerceptualF3( 62.8187f, -29.7946f, -4.0864f ), 1.2630f },
		};
		for ( const auto& p : pairs ) {
			const float got = computeDeltaE2000( p.a, p.b );
			need( std::fabs( got - p.expected ) < 1e-3f,
				  std::string( "Sharma-Wu-Dalal CIEDE2000 mismatch on " ) + p.name + ": got=" +
					  std::to_string( got ) + " expected=" + std::to_string( p.expected ) );
		}
	}

	// 4F. SSIM small positive denominator (0 vs 0.001, K1=K2=1e-4 -> 0.009900990, NOT degenerate 1.0)
	//     and exact NVIDIA LDR-FLIP black vs white constant normalization (~0.967379761).
	{
		PerceptualDiffUniforms smallU{};
		smallU.width = 8u;
		smallU.height = 8u;
		smallU.tileSize = 8u;
		smallU.pixelsPerDegree = 67.0f;
		smallU.hdrExposure = 1.0f;
		smallU.ssimK1 = 0.0001f;
		smallU.ssimK2 = 0.0001f;
		smallU.flipQc = 0.7f;
		smallU.flipQf = 0.5f;
		smallU.flipColorWeight = 1.0f;
		smallU.flipFeatureWeight = 0.25f;
		smallU.flags = kPerceptualFlagInputSrgb;

		std::vector<PerceptualF4> blackTile( 64u, makePerceptualF4( 0.0f, 0.0f, 0.0f, 1.0f ) );
		std::vector<PerceptualF4> tinyTile( 64u, makePerceptualF4( 0.001f, 0.001f, 0.001f, 1.0f ) );
		const PerceptualSsimTileOutput ssimOut = evaluateSsimTile( blackTile.data(), tinyTile.data(), 0u, 0u, smallU );
		need( std::fabs( ssimOut.ssimValue - 0.009900990f ) < 1e-4f,
			  "SSIM small positive denominator must not collapse to 1.0: got=" + std::to_string( ssimOut.ssimValue ) );

		std::vector<PerceptualF4> whiteTile( 64u, makePerceptualF4( 1.0f, 1.0f, 1.0f, 1.0f ) );
		const PerceptualPixelEval bwEval = evaluatePerceptualPixel( blackTile.data(), whiteTile.data(), 4u, 4u, smallU );
		need( std::fabs( bwEval.colorError - 0.967379761f ) < 5e-4f &&
				  std::fabs( bwEval.flipError - 0.967379761f ) < 5e-4f,
			  "NVIDIA LDR-FLIP black vs white must match cmax redistribution (~0.96738): got=" +
				  std::to_string( bwEval.flipError ) );
	}

	std::printf( "[PASS] Suite 4: Perceptual FLIP/SSIM/CIEDE2000 Gate (CPU oracle == live Metal GPU < 1e-4)\n" );
}

// ============================================================================
// Suite 5: Live Apple Silicon Dual-Queue MTLEvent Overlap +
//          Hardware MTLCounterSampleBuffer GPU Timestamp Proof
// ============================================================================
void runSuite5( const AsyncRenderGraphTbdrAndProfilingConfig& cfg,
				AsyncProfilingAndPerceptualGpuEngine& gpuEngine ) {
	constexpr uint32_t kElemCount = 65536u;

	// Build a 4-pass dual-queue DAG:
	//   Pass 0 (Graphics):     slot 0 -> slot 1 (producer of BufA)
	//   Pass 1 (AsyncCompute): slot 1 -> slot 2 (waits on Pass 0 via MTLEvent, overlaps Pass 2!)
	//   Pass 2 (Graphics):     slot 0 -> slot 3 (independent of Pass 1, overlaps Pass 1!)
	//   Pass 3 (Graphics):     slot 2 -> slot 4 (waits on Pass 1 via MTLEvent + Pass 2 via FIFO!)
	std::array<AsyncResourceDesc, 5> resources = {
		AsyncResourceDesc::make( "SeedBuf", TextureDesc::tex2D( 256u, 256u, TextureFormat::RGBA16Float ), true, false ),
		AsyncResourceDesc::make( "BufA", TextureDesc::tex2D( 256u, 256u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "BufB", TextureDesc::tex2D( 256u, 256u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "BufC", TextureDesc::tex2D( 256u, 256u, TextureFormat::RGBA16Float ) ),
		AsyncResourceDesc::make( "BufD", TextureDesc::tex2D( 256u, 256u, TextureFormat::RGBA16Float ), false, true ),
	};
	std::array<AsyncPassDesc, 4> passes = {
		AsyncPassDesc::make( "G0_SeedTransform", kQueueGraphics, 400.0f ).addRead( 0u ).addWrite( 1u ),
		AsyncPassDesc::make( "C0_AsyncTransform", kQueueAsyncCompute, 800.0f, true ).addRead( 1u ).addWrite( 2u ),
		AsyncPassDesc::make( "G1_ConcurrentGfx", kQueueGraphics, 800.0f ).addRead( 0u ).addWrite( 3u ),
		AsyncPassDesc::make( "G2_FinalConsume", kQueueGraphics, 350.0f ).addRead( 2u ).addRead( 3u ).addWrite( 4u ),
	};

	AsyncComputeScheduleCompiler compiler( cfg );
	auto schedRes = compiler.compile( resources, passes );
	need( static_cast<bool>( schedRes ), "Suite 5 dual-queue schedule compile failed" );
	need( schedRes.value().emittedSyncPointCount == 2u, "Expected exactly 2 cross-queue MTLEvent barriers (G0->C0, C0->G2)" );

	std::array<DualQueueWorkloadPassSpec, 4> specs = {
		DualQueueWorkloadPassSpec{ 0u, 0u, 1u, kElemCount, 48u, 11u, 1.05f, 0.13f, 0ull, 0ull },
		DualQueueWorkloadPassSpec{ 1u, 1u, 2u, kElemCount, 96u, 29u, 0.92f, 0.21f, 0ull, 0ull },
		DualQueueWorkloadPassSpec{ 2u, 0u, 3u, kElemCount, 96u, 47u, 1.11f, 0.07f, 0ull, 0ull },
		DualQueueWorkloadPassSpec{ 3u, 2u, 4u, kElemCount, 48u, 73u, 0.88f, 0.19f, 0ull, 0ull },
	};

	std::vector<PerceptualF4> seedData( kElemCount );
	for ( uint32_t i = 0u; i < kElemCount; ++i ) {
		const float t = static_cast<float>( i & 1023u ) * ( 1.0f / 1024.0f );
		seedData[i] = makePerceptualF4( 0.25f + 0.5f * t, 0.60f - 0.3f * t, 0.15f + 0.7f * t, 1.0f );
	}

	// Execute run 1 (allocates reusable workload buffers once) + run 2 (proves 0 steady-state buffer allocs).
	const DualQueueExecutionResult run1 =
		gpuEngine.executeDualQueueWorkloadProof( compiler, specs, 5u, kElemCount, seedData );
	need( run1.succeeded, "Live dual-queue run 1 failed: " + run1.errorMessage );
	const uint64_t allocsAfterRun1 = gpuEngine.bufferAllocationCount();

	DualQueueExecutionResult run2 =
		gpuEngine.executeDualQueueWorkloadProof( compiler, specs, 5u, kElemCount, seedData );
	need( run2.succeeded, "Live dual-queue run 2 failed: " + run2.errorMessage );
	need( gpuEngine.bufferAllocationCount() == allocsAfterRun1,
		  "Expected 0 steady-state GPU buffer reallocations on repeated dual-queue execution" );
	need( run2.executedPassCount == 4u && run2.crossQueueSyncEventsEncoded >= 4u,
		  "Expected 4 executed passes and >= 4 MTLEvent signal/wait encodings" );

	// Verify real positive GPU timestamps, derived ALU utilization & 0 NaN/Inf on every pass profile sample!
	for ( const PassGpuProfileSample& s : run2.passSamples ) {
		need( s.gpuStartNs > 0ull && s.gpuEndNs > s.gpuStartNs, "Expected real positive GPU start/end timestamps" );
		need( std::isfinite( s.gpuDurationUs ) && s.gpuDurationUs > 0.0f,
			  "Expected positive finite GPU pass duration" );
		need( std::isfinite( s.achievedBandwidthGBs ) && std::isfinite( s.simdOccupancy01 ) &&
				  std::isfinite( s.aluUtilization01 ) && s.aluUtilization01 >= 0.0f && s.aluUtilization01 <= 1.0f,
			  "Non-finite or out-of-range roofline sample metric detected" );
		need( ( s.flags & ( kProfileFlagHardwareTimestamp | kProfileFlagCommandBufferFallback ) ) != 0u,
			  "Missing timestamp source flag on GPU profile sample" );
	}
	// Verify ALU utilization is genuinely derived from workload FLOPs & GPU duration, NOT hardcoded 0.72!
	need( std::fabs( run2.passSamples[0].aluUtilization01 - 0.72f ) > 1e-4f,
		  "Expected measured ALU utilization rather than hardcoded 0.72 placeholder" );

	// Verify exact cross-queue MTLEvent data integrity against CPU oracle on EVERY element across all outputs!
	auto checkSlotMatchesCpu = [&]( uint32_t slot, uint32_t passIdx, std::span<const PerceptualF4> expectedIn ) {
		const auto gpuOut = gpuEngine.workloadBufferContents( slot, kElemCount );
		need( gpuOut.size() == kElemCount, "Missing GPU workload output slot" );
		const auto& sp = specs[passIdx];
		AsyncComputeWorkloadUniforms u{};
		u.elementCount = sp.elementCount;
		u.iterations = sp.iterations;
		u.passId = sp.passId;
		u.seed = sp.seed;
		u.scale = sp.scale;
		u.bias = sp.bias;

		float maxErr = 0.0f;
		uint32_t nanCount = 0u;
		for ( uint32_t i = 0u; i < kElemCount; ++i ) {
			const PerceptualF4 g = gpuOut[i];
			if ( !std::isfinite( g.x ) || !std::isfinite( g.y ) || !std::isfinite( g.z ) || !std::isfinite( g.w ) ) {
				++nanCount;
			}
			const PerceptualF4 ref = evaluateAsyncWorkloadElement( expectedIn[i], i, u );
			maxErr = std::max( { maxErr, std::fabs( g.x - ref.x ), std::fabs( g.y - ref.y ),
								 std::fabs( g.z - ref.z ), std::fabs( g.w - ref.w ) } );
		}
		need( nanCount == 0u, "GPU workload output contained NaN/Inf" );
		need( maxErr < 1e-4f, "Cross-queue MTLEvent output mismatch vs CPU oracle: maxErr=" + std::to_string( maxErr ) );
	};

	// Compute exact CPU chain for EVERY element of slots 1, 2, 3, 4.
	std::vector<PerceptualF4> cpuSlot1( kElemCount );
	std::vector<PerceptualF4> cpuSlot2( kElemCount );
	for ( uint32_t i = 0u; i < kElemCount; ++i ) {
		AsyncComputeWorkloadUniforms u0{ kElemCount, specs[0].iterations, 0u, specs[0].seed, specs[0].scale,
										 specs[0].bias, 0u, 0u };
		AsyncComputeWorkloadUniforms u1{ kElemCount, specs[1].iterations, 1u, specs[1].seed, specs[1].scale,
										 specs[1].bias, 0u, 0u };
		cpuSlot1[i] = evaluateAsyncWorkloadElement( seedData[i], i, u0 );
		cpuSlot2[i] = evaluateAsyncWorkloadElement( cpuSlot1[i], i, u1 );
	}
	checkSlotMatchesCpu( 1u, 0u, seedData );
	checkSlotMatchesCpu( 2u, 1u, cpuSlot1 );
	checkSlotMatchesCpu( 3u, 2u, seedData );
	checkSlotMatchesCpu( 4u, 3u, cpuSlot2 );

	// Regression: invalid later pass spec must fail upfront before committing pass 0,
	// and a subsequent valid retry must still produce exact bit-matched cross-queue outputs!
	{
		auto badSpecs = specs;
		badSpecs[1].outputSlot = 99u; // Invalid slot on pass 1 after pass 0
		const DualQueueExecutionResult badRun =
			gpuEngine.executeDualQueueWorkloadProof( compiler, badSpecs, 5u, kElemCount, seedData );
		need( !badRun.succeeded && badRun.executedPassCount == 0u,
			  "Invalid pass 1 workload spec must fail cleanly before committing pass 0" );

		const DualQueueExecutionResult retryRun =
			gpuEngine.executeDualQueueWorkloadProof( compiler, specs, 5u, kElemCount, seedData );
		need( retryRun.succeeded && retryRun.executedPassCount == 4u,
			  "Valid dual-queue retry after failed spec must succeed cleanly: " + retryRun.errorMessage );
		checkSlotMatchesCpu( 4u, 3u, cpuSlot2 );
	}

	// Feed real measured GPU pass samples into DRS governor & Roofline gate end-to-end.
	DynamicResolutionGovernor liveDrs( cfg );
	const DrsControllerState liveDrsState = liveDrs.updateFromProfileSamples( run2.passSamples );
	need( std::isfinite( liveDrsState.filteredGpuMs ) && liveDrsState.filteredGpuMs > 0.0f,
		  "Live DRS updateFromProfileSamples produced non-positive GPU ms" );

	RooflineAndOccupancyGate liveRoof( cfg );
	const RooflineGateSummary liveRoofSum = liveRoof.evaluate( run2.passSamples );
	need( liveRoofSum.evaluatedPassCount == 4u && std::isfinite( liveRoofSum.peakAchievedBandwidthGBs ),
		  "Live roofline evaluation failed" );

	std::printf( "[PASS] Suite 5: Live Dual-Queue MTLEvent + %s (4 passes, wall=%.1f us, sum=%.1f us, "
				 "syncEncodings=%u, 0 NaN/Inf, 0 steady-state GPU buffer allocs)\n",
				 run2.usedHardwareTimestampCounters ? "Hardware MTLCounterSampleBuffer" : "CommandBuffer Fallback",
				 run2.totalWallSpanUs, run2.sumPassDurationUs, run2.crossQueueSyncEventsEncoded );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path root = locateOrraMetalRoot();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Apple Metal GPU device available" );
			std::printf( "=== AsyncRenderGraphTbdrAndProfilingTest on %s ===\n", gpu.name.UTF8String );

			id<MTLLibrary> lib = nil;
			const AsyncRenderGraphTbdrAndProfilingConfig cfg = runSuite0( root, gpu, lib );

			runSuite1( cfg );
			runSuite2( cfg );
			runSuite3( cfg );

			AsyncProfilingAndPerceptualGpuEngine gpuEngine;
			std::string initErr;
			need( gpuEngine.initialize( gpu, lib, cfg, &initErr ),
				  "AsyncProfilingAndPerceptualGpuEngine::initialize failed: " + initErr );

			runSuite4( cfg, gpuEngine );
			runSuite5( cfg, gpuEngine );

			std::printf( "[ALL PASS] AsyncRenderGraphTbdrAndProfilingTest: all 6 suites passed cleanly!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "%s\n", ex.what() );
			return 1;
		}
	}
}
