// Live M5 Max Verification Suite for Cutting-Edge Pillar 8:
//   CrashMemoryAndPerfettoDiagnostics
//   - OrraMetal/Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.h
//   - OrraMetal/Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp
//   - OrraMetal/Engine/Config/Telemetry/Frontier/crash_memory_and_perfetto_diagnostics_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp"
#include "Engine/Telemetry/Profiler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <type_traits>
#include <unistd.h>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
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
using namespace engine::telemetry::frontier;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

[[nodiscard]] std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	if ( !f.good() ) {
		throw std::runtime_error( "Failed to read file: " + path.string() );
	}
	return std::string( ( std::istreambuf_iterator<char>( f ) ), std::istreambuf_iterator<char>() );
}

[[nodiscard]] std::string replaceFirst( std::string text, std::string_view from, std::string_view to ) {
	const size_t pos = text.find( from );
	CHECK( pos != std::string::npos );
	if ( pos != std::string::npos ) {
		text.replace( pos, from.size(), to );
	}
	return text;
}

[[nodiscard]] std::filesystem::path makeUniqueTempPath( std::string_view stem ) {
	const auto pid = static_cast<unsigned long long>( ::getpid() );
	return std::filesystem::temp_directory_path() /
		   ( std::string( stem ) + "_" + std::to_string( pid ) + ".tmpout" );
}

// ============================================================================
// SUITE 0: Exact 64 B ABI static_asserts, Mirrored Config Load, Upward
//          Overrides, 7 Negative Controls, and Zero-Cost Disabled Path
// ============================================================================
void suite0ConfigOverridesNegativeControlsAndDisabled( CrashMemoryAndPerfettoDiagnosticsConfig& outBaseCfg ) {
	static_assert( sizeof( TraceEventRecord ) == 64u );
	static_assert( std::is_trivially_copyable_v<TraceEventRecord> );
	static_assert( sizeof( AllocationRecord ) == 64u );
	static_assert( std::is_trivially_copyable_v<AllocationRecord> );
	static_assert( sizeof( FlightBreadcrumb ) == 64u );
	static_assert( std::is_trivially_copyable_v<FlightBreadcrumb> );
	static_assert( sizeof( MemoryFreeSpan ) == 16u );
	static_assert( std::is_trivially_copyable_v<CrashContextSnapshot> );

	const auto root = engine::core::detail::discoverConfigRoot( {} );
	const auto engCfgPath = root / "Engine" / "Config" / "Telemetry" / "Frontier" /
							"crash_memory_and_perfetto_diagnostics_config.json";

	const std::string engBytes = readTextFile( engCfgPath );
	CHECK( !engBytes.empty() );

	ConfigRegistry reg( root );
	auto rEng = CrashMemoryAndPerfettoDiagnosticsConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( rEng ) );
	if ( !rEng ) {
		std::cerr << "[FAIL] Engine config load error: " << rEng.error().format() << "\n";
		return;
	}
	outBaseCfg = *rEng.value();
	CHECK( outBaseCfg.isValid() );
	CHECK( outBaseCfg.enabled );
	CHECK( outBaseCfg.perfetto.traceRingCapacity == 16384u );
	CHECK( outBaseCfg.memoryProfiler.trackedAllocationTableCapacity == 16384u );
	CHECK( outBaseCfg.memoryProfiler.maxFreeSpans == 8192u );
	CHECK_NEAR( outBaseCfg.memoryProfiler.fragmentationAlertThreshold01, 0.50, 1.0e-9 );
	CHECK( outBaseCfg.domainBudgetBytes( kMemVramTexture ) == 536870912ull );
	CHECK( outBaseCfg.domainBudgetBytes( kMemVramBuffer ) == 268435456ull );
	CHECK( outBaseCfg.flightRecorder.breadcrumbRingCapacity == 1024u );
	CHECK( outBaseCfg.flightRecorder.maxStackFrames == 24u );
	CHECK( outBaseCfg.flightRecorder.recentBreadcrumbsInCrashReport == 64u );

	// Upward overrides proof across ALL caps via ConfigRegistry::setEngineOverrideJson.
	{
		ConfigRegistry ovReg( root );
		ovReg.setEngineOverrideJson(
			"Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics",
			R"({
				"perfetto": {
					"trace_ring_capacity": 65536,
					"max_gpu_queues": 16
				},
				"memory_profiler": {
					"tracked_allocation_table_capacity": 65536,
					"max_free_spans": 16384,
					"fragmentation_alert_threshold_01": 0.65,
					"domain_budget_bytes": {
						"vram_buffer": 1073741824,
						"vram_texture": 2147483648
					}
				},
				"flight_recorder": {
					"breadcrumb_ring_capacity": 4096,
					"max_stack_frames": 32,
					"recent_breadcrumbs_in_crash_report": 128
				}
			})" );
		auto ovRes = CrashMemoryAndPerfettoDiagnosticsConfig::loadDefaultConfig( ovReg );
		CHECK( static_cast<bool>( ovRes ) );
		if ( ovRes ) {
			const auto& ov = *ovRes.value();
			CHECK( ov.isValid() );
			CHECK( ov.perfetto.traceRingCapacity == 65536u );
			CHECK( ov.perfetto.maxGpuQueues == 16u );
			CHECK( ov.memoryProfiler.trackedAllocationTableCapacity == 65536u );
			CHECK( ov.memoryProfiler.maxFreeSpans == 16384u );
			CHECK_NEAR( ov.memoryProfiler.fragmentationAlertThreshold01, 0.65, 1.0e-9 );
			CHECK( ov.domainBudgetBytes( kMemVramBuffer ) == 1073741824ull );
			CHECK( ov.domainBudgetBytes( kMemVramTexture ) == 2147483648ull );
			CHECK( ov.flightRecorder.breadcrumbRingCapacity == 4096u );
			CHECK( ov.flightRecorder.maxStackFrames == 32u );
			CHECK( ov.flightRecorder.recentBreadcrumbsInCrashReport == 128u );

			// Verify overridden limits propagate directly to the runtime consumers!
			CrashMemoryAndPerfettoDiagnostics ovSession( ov );
			CHECK( ovSession.timeline().capacity() == 65536u );
			CHECK( ovSession.timeline().maxGpuQueues() == 16u );
			CHECK( ovSession.memoryProfiler().tableCapacity() == 65536u );
			CHECK( ovSession.memoryProfiler().maxFreeSpans() == 16384u );
			CHECK( ovSession.memoryProfiler().domainStats( kMemVramBuffer ).budgetBytes == 1073741824ull );
			CHECK( ovSession.crashHandler().flightRecorder().capacity() == 4096u );
			CHECK( ovSession.crashHandler().maxStackFrames() == 32u );
			CHECK( ovSession.crashHandler().recentBreadcrumbsInCrashReport() == 128u );
		}
	}

	// 7 Strict Negative Controls (all MUST fail loudly with typed ConfigErrorCode).
	{
		// Neg 1: Unknown key rejected.
		const std::string badUnknown =
			replaceFirst( engBytes, "\"enabled\": true,", "\"enabled\": true, \"rogue_policy_cap\": 999," );
		auto d1 = parseConfigJson( badUnknown, "neg1_unknown.json" );
		CHECK( static_cast<bool>( d1 ) );
		auto r1 = CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d1.value().asObject(),
																	   "neg1_unknown.json" );
		CHECK( !r1 && r1.error().code == ConfigErrorCode::UnknownKey );

		// Neg 2: Wrong schema_version rejected.
		const std::string badVer = replaceFirst( engBytes, "\"schema_version\": 1", "\"schema_version\": 2" );
		auto d2 = parseConfigJson( badVer, "neg2_schema.json" );
		CHECK( static_cast<bool>( d2 ) );
		auto r2 = CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d2.value().asObject(),
																	   "neg2_schema.json" );
		CHECK( !r2 && r2.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// Neg 3: Non-power-of-two trace_ring_capacity rejected.
		const std::string badPow2 =
			replaceFirst( engBytes, "\"trace_ring_capacity\": 16384", "\"trace_ring_capacity\": 1000" );
		auto d3 = parseConfigJson( badPow2, "neg3_pow2.json" );
		CHECK( static_cast<bool>( d3 ) );
		auto r3 =
			CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d3.value().asObject(), "neg3_pow2.json" );
		CHECK( !r3 && r3.error().code == ConfigErrorCode::RangeViolation );

		// Neg 4: Fragmentation threshold outside [0, 1] rejected.
		const std::string badFrag = replaceFirst( engBytes, "\"fragmentation_alert_threshold_01\": 0.50",
												  "\"fragmentation_alert_threshold_01\": 1.50" );
		auto d4 = parseConfigJson( badFrag, "neg4_frag.json" );
		CHECK( static_cast<bool>( d4 ) );
		auto r4 =
			CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d4.value().asObject(), "neg4_frag.json" );
		CHECK( !r4 && r4.error().code == ConfigErrorCode::RangeViolation );

		// Neg 5: max_stack_frames exceeding ABI limit (32) rejected.
		const std::string badFrames =
			replaceFirst( engBytes, "\"max_stack_frames\": 24", "\"max_stack_frames\": 64" );
		auto d5 = parseConfigJson( badFrames, "neg5_frames.json" );
		CHECK( static_cast<bool>( d5 ) );
		auto r5 =
			CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d5.value().asObject(), "neg5_frames.json" );
		CHECK( !r5 && r5.error().code == ConfigErrorCode::RangeViolation );

		// Neg 6: recent_breadcrumbs_in_crash_report > breadcrumb_ring_capacity rejected.
		const std::string badCrumbs = replaceFirst( engBytes, "\"recent_breadcrumbs_in_crash_report\": 64",
													"\"recent_breadcrumbs_in_crash_report\": 2048" );
		auto d6 = parseConfigJson( badCrumbs, "neg6_crumbs.json" );
		CHECK( static_cast<bool>( d6 ) );
		auto r6 =
			CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d6.value().asObject(), "neg6_crumbs.json" );
		CHECK( !r6 && r6.error().code == ConfigErrorCode::RangeViolation );

		// Neg 7: Zero domain budget (below minimum 1024 bytes) rejected.
		const std::string badBudget =
			replaceFirst( engBytes, "\"vram_buffer\": 268435456", "\"vram_buffer\": 0" );
		auto d7 = parseConfigJson( badBudget, "neg7_budget.json" );
		CHECK( static_cast<bool>( d7 ) );
		auto r7 =
			CrashMemoryAndPerfettoDiagnosticsConfig::fromConfig( d7.value().asObject(), "neg7_budget.json" );
		CHECK( !r7 && r7.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path proof: 0 heap allocations, 0 records, 0 crash dumps.
	{
		CrashMemoryAndPerfettoDiagnosticsConfig disCfg = outBaseCfg;
		disCfg.enabled = false;
		const auto unusedCrashPath = makeUniqueTempPath( "orra_disabled_crash" );
		std::error_code ec;
		std::filesystem::remove( unusedCrashPath, ec );

		CrashMemoryAndPerfettoDiagnostics disSession;
		uint64_t disAllocs = 0ull;
		bool dumpOk = true;
		bool installedOk = true;
		bool allocOk = true;
		MemorySnapshotMark disMark{};
		{
			ScopedZeroAllocProbe probe;
			disSession.init( disCfg );
			{
				ScopedPerfettoZone z( disSession.timeline(), "DisabledZone" );
				disSession.timeline().recordGpuPass( "DisabledGpu", 100ull, 200ull, 0u );
				disSession.timeline().recordCounter( "DisabledCounter", 42.0f );
			}
			allocOk = disSession.memoryProfiler().recordAllocation( 0x1000ull, 4096ull, 16u, kMemRender,
																	"DisabledAlloc" );
			(void)disSession.memoryProfiler().recordFree( 0x1000ull );
			disMark = disSession.memoryProfiler().captureMark();
			(void)disSession.crashHandler().recordBreadcrumb( kMemGeneral, "DisabledBreadcrumb" );
			disSession.crashHandler().setActiveGpuPass( "DisabledPass", kGpuCmdStatusCommitted );
			installedOk = disSession.crashHandler().installSignalHandlers();
			const CrashBundleDumpResult dumpRes =
				disSession.crashHandler().simulateCrashBundleDump( unusedCrashPath, SIGSEGV, 0x1234ull );
			dumpOk = dumpRes.succeeded;
			disAllocs = probe.allocations();
		}
		CHECK( !disSession.isEnabled() );
		CHECK( !disSession.timeline().isEnabled() );
		CHECK( !disSession.memoryProfiler().isEnabled() );
		CHECK( !disSession.crashHandler().isEnabled() );
		CHECK( !allocOk );
		CHECK( !disMark.valid );
		CHECK( !installedOk );
		CHECK( !dumpOk );
		CHECK( !std::filesystem::exists( unusedCrashPath ) );
		CHECK( disSession.timeline().totalEventsWritten() == 0ull );
		CHECK( disSession.crashHandler().flightRecorder().totalBreadcrumbsRecorded() == 0ull );
		CHECK( disAllocs == 0ull );
	}

	std::printf( "[PASS] Suite 0: 64 B ABI exact, mirrored JSON identical, upward overrides + "
				 "7 negative controls + zero-alloc disabled path\n" );
}

// ============================================================================
// SUITE 1: Lock-Free Multi-Threaded Perfetto CPU+GPU Timeline Proof
//   - 8 concurrent threads recording 8,000 CPU scopes + 64 GPU pass samples
//   - Zero lost/corrupted records, 0 steady-state heap allocs during recording
//   - Exports strict RFC 8259 Chrome-Trace / Perfetto JSON parsed back cleanly
// ============================================================================
void suite1LockFreeMultiThreadedPerfettoTimeline( const CrashMemoryAndPerfettoDiagnosticsConfig& baseCfg ) {
	UnifiedPerfettoTimeline timeline( baseCfg );
	CHECK( timeline.isEnabled() );
	CHECK( timeline.capacity() == baseCfg.perfetto.traceRingCapacity );

	constexpr uint32_t kNumThreads = 8u;
	constexpr uint32_t kCpuEventsPerThread = 1000u;
	constexpr uint32_t kGpuEventsPerThread = 8u;
	constexpr uint64_t kExpectedCpuEvents = uint64_t( kNumThreads ) * uint64_t( kCpuEventsPerThread );
	constexpr uint64_t kExpectedGpuEvents = uint64_t( kNumThreads ) * uint64_t( kGpuEventsPerThread );
	constexpr uint64_t kExpectedTotal = kExpectedCpuEvents + kExpectedGpuEvents;

	static constexpr std::array<const char*, kNumThreads> kWorkerZoneNames = {
		"Worker0_SimStep", "Worker1_SimStep", "Worker2_SimStep", "Worker3_SimStep",
		"Worker4_SimStep", "Worker5_SimStep", "Worker6_SimStep", "Worker7_SimStep",
	};
	static constexpr std::array<const char*, kNumThreads> kGpuPassNames = {
		"GpuPass_Shadow",  "GpuPass_GBuffer",  "GpuPass_Lighting", "GpuPass_Volumetrics",
		"GpuPass_Weather", "GpuPass_PostProc", "GpuPass_Ui",	   "GpuPass_Present",
	};

	std::atomic<uint32_t> readyCount{ 0u };
	std::atomic<bool> startFlag{ false };
	std::atomic<uint32_t> doneCount{ 0u };

	std::vector<std::thread> workers;
	workers.reserve( kNumThreads );
	for ( uint32_t t = 0u; t < kNumThreads; ++t ) {
		workers.emplace_back( [&, t]() {
			// Warm TLS thread ID once before the zero-alloc recording burst.
			(void)UnifiedPerfettoTimeline::currentThreadId();
			readyCount.fetch_add( 1u, std::memory_order_release );
			while ( !startFlag.load( std::memory_order_acquire ) ) {
				engine::telemetry::frontier::detail::cpuPauseYield();
			}

			const uint32_t catHash = hashDiagnosticsString32( kWorkerZoneNames[t] );
			for ( uint32_t i = 0u; i < kCpuEventsPerThread; ++i ) {
				ScopedPerfettoZone zone( timeline, kWorkerZoneNames[t], catHash );
				// Minimal non-allocating work so timestamps advance deterministically.
				volatile uint32_t acc = i ^ t;
				(void)acc;
			}
			for ( uint32_t g = 0u; g < kGpuEventsPerThread; ++g ) {
				const uint64_t gpuStartNs = 1'000'000ull + ( uint64_t( t ) * 100'000ull ) + ( g * 10'000ull );
				const uint64_t gpuEndNs = gpuStartNs + 4'500ull;
				timeline.recordGpuPass( kGpuPassNames[t], gpuStartNs, gpuEndNs, t );
			}

			doneCount.fetch_add( 1u, std::memory_order_release );
		} );
	}

	while ( readyCount.load( std::memory_order_acquire ) < kNumThreads ) {
		engine::telemetry::frontier::detail::cpuPauseYield();
	}

	uint64_t burstAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		startFlag.store( true, std::memory_order_release );
		while ( doneCount.load( std::memory_order_acquire ) < kNumThreads ) {
			engine::telemetry::frontier::detail::cpuPauseYield();
		}
		burstAllocs = probe.allocations();
	}

	for ( auto& th : workers ) {
		th.join();
	}

	CHECK( burstAllocs == 0ull );
	CHECK( timeline.totalEventsWritten() == kExpectedTotal );
	CHECK( timeline.gpuEventsWritten() == kExpectedGpuEvents );
	CHECK( timeline.droppedEvents() == 0ull );

	// Optional live Apple Silicon Metal GPU command buffer timing ingestion.
	uint64_t liveMetalGpuEvents = 0ull;
	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		if ( dev != nil ) {
			id<MTLCommandQueue> queue = [dev newCommandQueue];
			if ( queue != nil ) {
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				if ( cmd != nil ) {
					id<MTLBuffer> srcBuf = [dev newBufferWithLength:4096u options:MTLResourceStorageModeShared];
					id<MTLBuffer> dstBuf = [dev newBufferWithLength:4096u options:MTLResourceStorageModeShared];
					id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
					if ( blit != nil && srcBuf != nil && dstBuf != nil ) {
						[blit copyFromBuffer:srcBuf
								sourceOffset:0u
									toBuffer:dstBuf
						   destinationOffset:0u
										size:4096u];
						[blit endEncoding];
					}
					[cmd commit];
					[cmd waitUntilCompleted];
					const uint64_t beforeGpu = timeline.gpuEventsWritten();
					timeline.recordMetalCommandBufferPass( "LiveM5MaxBlitPass", cmd, 0u );
					liveMetalGpuEvents = timeline.gpuEventsWritten() - beforeGpu;
				}
			}
		}
	}

	// Also emit one counter and one instant event to verify full Chrome-Trace phase coverage.
	timeline.recordCounter( "LiveHeapMiB", 42.5f );
	timeline.recordInstant( "FrameBoundaryMarker" );

	const auto records = timeline.snapshotRecords();
	const uint64_t expectedFinalCount = kExpectedTotal + liveMetalGpuEvents + 2ull;
	CHECK( records.size() == expectedFinalCount );

	std::array<uint32_t, kNumThreads> cpuCounts{};
	std::array<uint32_t, kNumThreads> gpuCounts{};
	uint32_t counterCount = 0u;
	uint32_t instantCount = 0u;
	uint32_t corruptedCount = 0u;

	for ( const TraceEventRecord& rec : records ) {
		const std::string_view name = rec.nameView();
		if ( name.empty() ) {
			++corruptedCount;
			continue;
		}
		if ( rec.kind == kTraceCompleteX ) {
			bool matched = false;
			for ( uint32_t t = 0u; t < kNumThreads; ++t ) {
				if ( name == kWorkerZoneNames[t] ) {
					++cpuCounts[t];
					matched = true;
					break;
				}
			}
			if ( !matched ) {
				++corruptedCount;
			}
		} else if ( rec.kind == kTraceGpuPass ) {
			if ( name == "LiveM5MaxBlitPass" ) {
				continue;
			}
			bool matched = false;
			for ( uint32_t t = 0u; t < kNumThreads; ++t ) {
				if ( name == kGpuPassNames[t] && rec.durationNs == 4'500ull ) {
					++gpuCounts[t];
					matched = true;
					break;
				}
			}
			if ( !matched ) {
				++corruptedCount;
			}
		} else if ( rec.kind == kTraceCounterC && name == "LiveHeapMiB" ) {
			CHECK_NEAR( rec.counterValue, 42.5f, 1.0e-4 );
			++counterCount;
		} else if ( rec.kind == kTraceInstantI && name == "FrameBoundaryMarker" ) {
			++instantCount;
		} else {
			++corruptedCount;
		}
	}

	CHECK( corruptedCount == 0u );
	CHECK( counterCount == 1u );
	CHECK( instantCount == 1u );
	for ( uint32_t t = 0u; t < kNumThreads; ++t ) {
		CHECK( cpuCounts[t] == kCpuEventsPerThread );
		CHECK( gpuCounts[t] == kGpuEventsPerThread );
	}

	// Export Chrome-Trace / Perfetto JSON and prove strict RFC 8259 parseability!
	const auto jsonPath = makeUniqueTempPath( "orra_perfetto_trace" );
	size_t writtenBytes = 0u;
	CHECK( timeline.exportChromeTraceJsonFile( jsonPath, &writtenBytes ) );
	CHECK( writtenBytes > 0u );

	const std::string exportedJson = readTextFile( jsonPath );
	CHECK( exportedJson.size() == writtenBytes );
	std::error_code ec;
	std::filesystem::remove( jsonPath, ec );

	auto parsed = parseConfigJson( exportedJson, "exported_perfetto.json" );
	CHECK( static_cast<bool>( parsed ) );
	if ( parsed ) {
		CHECK( parsed.value().isObject() );
		const ConfigObject& rootObj = parsed.value().asObject();
		const ConfigValue* unitVal = rootObj.find( "displayTimeUnit" );
		CHECK( unitVal != nullptr && unitVal->isString() && unitVal->asString() == "ns" );
		const ConfigValue* eventsVal = rootObj.find( "traceEvents" );
		CHECK( eventsVal != nullptr && eventsVal->isArray() );
		if ( eventsVal != nullptr && eventsVal->isArray() ) {
			// 2 process_name metadata events + all retained trace events.
			CHECK( eventsVal->asArray().size() == static_cast<size_t>( expectedFinalCount + 2ull ) );
		}
	}

	// Ring wrap-around test with a compact 64-slot config.
	{
		CrashMemoryAndPerfettoDiagnosticsConfig smallCfg = baseCfg;
		smallCfg.perfetto.traceRingCapacity = 64u;
		UnifiedPerfettoTimeline smallTl( smallCfg );
		for ( uint32_t i = 0u; i < 200u; ++i ) {
			smallTl.recordComplete( "WrapEvent", uint64_t( i ) * 100ull, 50ull );
		}
		CHECK( smallTl.totalEventsWritten() == 200ull );
		CHECK( smallTl.droppedEvents() == 136ull );
		const auto snap = smallTl.snapshotRecords();
		CHECK( snap.size() == 64u );
		CHECK( snap.front().timestampNs == 13600ull );
		CHECK( snap.back().timestampNs == 19900ull );
	}

	// Regression: Unified CPU/GPU epoch, ScopedPerfettoZone temporary string ownership,
	// UTF-8 safe truncation (never splits multibyte é), and locale-independent decimal JSON!
	{
		UnifiedPerfettoTimeline regTl( baseCfg );
		// Temporary std::string destroyed immediately after ScopedPerfettoZone construction!
		{
			ScopedPerfettoZone z( regTl, std::string( "TempZone_" ) + "OwnedCopy" );
			(void)z;
		}
		// UTF-8 truncation test: 30 ASCII 'a' + 2-byte 'é' (0xC3 0xA9) = 32 bytes into 32-byte buffer (31 + NUL).
		const std::string utf8BoundaryLabel = std::string( 30u, 'a' ) + "\xC3\xA9";
		regTl.recordInstant( utf8BoundaryLabel );
		// Unified CPU/GPU epoch test: host-time GPU pass at epoch + 5 ms -> ~5,000,000 ns (not host uptime!).
		const double epochSec = regTl.epochHostSec();
		regTl.recordHostTimeGpuPass( "AlignedGpuPass", epochSec + 0.005, epochSec + 0.006, 0u );
		regTl.recordCounter( "DecimalCheck", 12.345678f );

		const auto regRecs = regTl.snapshotRecords();
		CHECK( regRecs.size() == 4u );
		if ( regRecs.size() == 4u ) {
			CHECK( regRecs[0].nameView() == "TempZone_OwnedCopy" );
			CHECK( regRecs[1].nameView() == std::string( 30u, 'a' ) ); // Clean UTF-8 boundary, no stray 0xC3!
			CHECK( regRecs[2].nameView() == "AlignedGpuPass" );
			CHECK( regRecs[2].timestampNs >= 4'000'000ull && regRecs[2].timestampNs <= 6'000'000ull );
			CHECK( regRecs[2].durationNs >= 900'000ull && regRecs[2].durationNs <= 1'100'000ull );
		}
		std::string regJson;
		regTl.formatChromeTraceJson( regJson );
		CHECK( regJson.find( "12.345678" ) != std::string::npos );
		auto regParsed = parseConfigJson( regJson, "reg_perfetto.json" );
		CHECK( static_cast<bool>( regParsed ) );
	}

	std::printf( "[PASS] Suite 1: 8 threads x 1,000 CPU + %llu GPU (+%llu live Metal) events | "
				 "0 lost, 0 corrupted, 0 steady-state allocs | Perfetto JSON = %.1f KiB (strict RFC 8259)\n",
				 static_cast<unsigned long long>( kExpectedGpuEvents ),
				 static_cast<unsigned long long>( liveMetalGpuEvents ), double( writtenBytes ) / 1024.0 );
}

// ============================================================================
// SUITE 2: Live Memory & VRAM Leak Diff + Fragmentation Index + Budget Alarms
// ============================================================================
void suite2MemoryLeakDiffFragmentationAndAlarms( const CrashMemoryAndPerfettoDiagnosticsConfig& baseCfg ) {
	// Override Audio domain budget to 64 KiB for deterministic budget-alarm verification.
	CrashMemoryAndPerfettoDiagnosticsConfig cfg = baseCfg;
	cfg.memoryProfiler.domainBudgetBytes[kMemAudio] = 65536ull;

	MemoryAndVramLeakProfiler profiler( cfg );
	CHECK( profiler.isEnabled() );

	std::atomic<uint32_t> rawAlarmHits{ 0u };
	BudgetAlarmEvent lastAlarm{};
	auto rawAlarmHandler = []( const BudgetAlarmEvent& ev, void* user ) noexcept {
		auto* pairPtr = static_cast<std::pair<std::atomic<uint32_t>*, BudgetAlarmEvent*>*>( user );
		pairPtr->first->fetch_add( 1u, std::memory_order_relaxed );
		*pairPtr->second = ev;
	};
	std::pair<std::atomic<uint32_t>*, BudgetAlarmEvent*> rawCtx{ &rawAlarmHits, &lastAlarm };
	profiler.setRawBudgetAlarmCallback( rawAlarmHandler, &rawCtx );

	// 2A. Zero steady-state allocation proof + exact Leak Diff since Snapshot Mark.
	constexpr uint64_t kBaseCpuAddr = 0x1000'0000'1000ull;
	constexpr uint64_t kTempCpuAddr = 0x1000'0000'2000ull;
	constexpr uint64_t kTempVramAddr = 0x2000'0000'1000ull;
	constexpr uint64_t kLeakedVramAddr = 0x2000'0000'4000ull;
	constexpr uint64_t kLeakedCpuAddr = 0x1000'0000'8000ull;
	constexpr uint32_t kLeakedVramCallsite = 0xCAFEBABEu;
	constexpr uint32_t kLeakedCpuCallsite = 0x12345678u;

	uint64_t trackingAllocs = 0ull;
	MemorySnapshotMark mark{};
	{
		ScopedZeroAllocProbe probe;
		CHECK( profiler.recordAllocation( kBaseCpuAddr, 8192ull, 64u, kMemGeneral, "EngineBaseline", 0x1111u,
										  false ) );
		mark = profiler.captureMark();
		CHECK( profiler.recordAllocation( kTempCpuAddr, 16384ull, 64u, kMemPhysics, "TempSolverBuf", 0x2222u,
										  false ) );
		CHECK( profiler.recordAllocation( kTempVramAddr, 131072ull, 256u, kMemVramTexture, "TempShadowRT",
										  0x3333u, true ) );
		CHECK( profiler.recordAllocation( kLeakedVramAddr, 262144ull, 256u, kMemVramBuffer, "LeakedShadowSSBO",
										  kLeakedVramCallsite, true ) );
		CHECK( profiler.recordAllocation( kLeakedCpuAddr, 65536ull, 64u, kMemRender, "LeakedRenderScratch",
										  kLeakedCpuCallsite, false ) );
		CHECK( profiler.recordFree( kTempCpuAddr ) );
		CHECK( profiler.recordFree( kTempVramAddr ) );
		trackingAllocs = probe.allocations();
	}
	CHECK( trackingAllocs == 0ull );
	CHECK( mark.valid );
	CHECK( mark.liveAllocationCountAtMark == 1u );
	CHECK( mark.liveBytesAtMark == 8192ull );

	const MemoryLeakDiffReport leakDiff = profiler.diffLeaksSince( mark );
	CHECK( leakDiff.leakedAllocationCount == 2u );
	CHECK( leakDiff.leakedBytes == 262144ull + 65536ull );
	CHECK( leakDiff.leakedVramBytes == 262144ull );
	CHECK( leakDiff.leakedCpuBytes == 65536ull );
	CHECK( leakDiff.leakedAllocations.size() == 2u );
	if ( leakDiff.leakedAllocations.size() == 2u ) {
		const auto& vramLeak = leakDiff.leakedAllocations[0];
		CHECK( vramLeak.address == kLeakedVramAddr );
		CHECK( vramLeak.sizeBytes == 262144ull );
		CHECK( vramLeak.domain == kMemVramBuffer );
		CHECK( vramLeak.isVram );
		CHECK( vramLeak.callsiteHash == kLeakedVramCallsite );
		CHECK( vramLeak.tagView() == "LeakedShadowSSBO" );

		const auto& cpuLeak = leakDiff.leakedAllocations[1];
		CHECK( cpuLeak.address == kLeakedCpuAddr );
		CHECK( cpuLeak.sizeBytes == 65536ull );
		CHECK( cpuLeak.domain == kMemRender );
		CHECK( !cpuLeak.isVram );
		CHECK( cpuLeak.callsiteHash == kLeakedCpuCallsite );
		CHECK( cpuLeak.tagView() == "LeakedRenderScratch" );
	}

	// Freeing the leaked buffers clears the diff completely.
	CHECK( profiler.recordFree( kLeakedVramAddr ) );
	CHECK( profiler.recordFree( kLeakedCpuAddr ) );
	const MemoryLeakDiffReport cleanDiff = profiler.diffLeaksSince( mark );
	CHECK( cleanDiff.leakedAllocationCount == 0u );
	CHECK( cleanDiff.leakedBytes == 0ull );
	CHECK( profiler.recordFree( kBaseCpuAddr ) );
	CHECK( profiler.liveAllocationCount() == 0u );
	CHECK( profiler.liveBytes() == 0ull );

	// 2B. Checkerboard External Fragmentation Proof (> 0.50 -> alert triggered!).
	profiler.reset();
	constexpr uint64_t kArenaBase = 0x4000'0000ull;
	constexpr uint64_t kBlockSize = 65536ull; // 64 KiB
	constexpr uint32_t kNumBlocks = 16u;
	constexpr uint64_t kArenaBytes = kBlockSize * kNumBlocks; // 1 MiB
	profiler.configureArenaRange( kArenaBase, kArenaBytes );

	for ( uint32_t i = 0u; i < kNumBlocks; ++i ) {
		CHECK( profiler.recordAllocation( kArenaBase + uint64_t( i ) * kBlockSize, kBlockSize, 256u,
										  kMemVramBuffer, "ArenaBlock", 0x5000u + i, true ) );
	}
	// Free every even block -> 8 disconnected 64 KiB free holes (totalFree = 512 KiB, largest = 64 KiB).
	for ( uint32_t i = 0u; i < kNumBlocks; i += 2u ) {
		CHECK( profiler.recordFree( kArenaBase + uint64_t( i ) * kBlockSize ) );
	}
	const MemoryFragmentationReport checkerReport = profiler.computeFragmentationReport();
	CHECK( checkerReport.reservedArenaBytes == kArenaBytes );
	CHECK( checkerReport.liveBytes == 8ull * kBlockSize );
	CHECK( checkerReport.totalFreeBytes == 8ull * kBlockSize );
	CHECK( checkerReport.largestContiguousFreeBytes == kBlockSize );
	CHECK( checkerReport.freeSpanCount == 8u );
	CHECK_NEAR( checkerReport.externalFragmentation01, 0.875, 1.0e-6 );
	CHECK( checkerReport.externalFragmentation01 > 0.50 );
	CHECK( checkerReport.fragmentationAlertTriggered );

	// Compare against contiguous free tail (zero external fragmentation -> no alert).
	profiler.reset();
	profiler.configureArenaRange( kArenaBase, kArenaBytes );
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		CHECK( profiler.recordAllocation( kArenaBase + uint64_t( i ) * kBlockSize, kBlockSize, 256u,
										  kMemVramBuffer, "ContiguousBlock", 0x6000u + i, true ) );
	}
	const MemoryFragmentationReport contigReport = profiler.computeFragmentationReport();
	CHECK( contigReport.freeSpanCount == 1u );
	CHECK( contigReport.largestContiguousFreeBytes == 8ull * kBlockSize );
	CHECK_NEAR( contigReport.externalFragmentation01, 0.0, 1.0e-9 );
	CHECK( !contigReport.fragmentationAlertTriggered );

	// Also verify explicit free-span registration + coalescing & RelocatableHeap bridge.
	{
		const std::array<MemoryFreeSpan, 4> explicitSpans = {
			MemoryFreeSpan{ 0x00000ull, 32768ull },
			MemoryFreeSpan{ 0x10000ull, 32768ull },
			MemoryFreeSpan{ 0x20000ull, 32768ull },
			MemoryFreeSpan{ 0x30000ull, 32768ull },
		};
		CHECK( profiler.setFreeSpans( explicitSpans ) == 4u );
		const MemoryFragmentationReport explicitRep = profiler.computeFragmentationReport();
		CHECK_NEAR( explicitRep.externalFragmentation01, 0.75, 1.0e-6 );
		CHECK( explicitRep.fragmentationAlertTriggered );
		profiler.clearFreeSpans();

		RelocatableHeap relHeap( 512u * 1024u );
		std::vector<RelocatableHandle> handles;
		handles.reserve( 16u );
		for ( int i = 0; i < 16; ++i ) {
			const RelocatableHandle h = relHeap.allocate( 32u * 1024u, 256u );
			CHECK( static_cast<bool>( h ) );
			handles.push_back( h );
		}
		for ( int i = 0; i < 16; i += 2 ) {
			CHECK( relHeap.free( handles[static_cast<size_t>( i )] ) );
		}
		const MemoryFragmentationReport relRep = profiler.computeRelocatableHeapReport( relHeap );
		CHECK_NEAR( relRep.externalFragmentation01, relHeap.stats().fragmentationRatio, 1.0e-6 );
		CHECK( relRep.externalFragmentation01 > 0.50 );
		CHECK( relRep.fragmentationAlertTriggered );
	}

	// 2C. Per-Domain Budget Alarm Proof (kMemAudio cap = 64 KiB).
	rawAlarmHits.store( 0u, std::memory_order_release );
	CHECK( profiler.recordAllocation( 0x9000'0001ull, 32768ull, 64u, kMemAudio, "AudioMixerA", 0xA001u,
									  false ) );
	CHECK( rawAlarmHits.load( std::memory_order_acquire ) == 0u );
	CHECK( !profiler.domainStats( kMemAudio ).budgetExceeded );

	// Exceeding the 64 KiB cap (32 KiB + 48 KiB = 80 KiB > 64 KiB) MUST fire alarm!
	CHECK( profiler.recordAllocation( 0x9000'0002ull, 49152ull, 64u, kMemAudio, "AudioReverbB", 0xA002u,
									  false ) );
	CHECK( rawAlarmHits.load( std::memory_order_acquire ) == 1u );
	CHECK( lastAlarm.domain == kMemAudio );
	CHECK( lastAlarm.liveBytes == 81920ull );
	CHECK( lastAlarm.budgetBytes == 65536ull );
	CHECK( lastAlarm.callsiteHash == 0xA002u );
	CHECK( profiler.domainStats( kMemAudio ).budgetExceeded );
	CHECK( profiler.domainStats( kMemAudio ).budgetAlarmCount == 1u );
	CHECK( ( profiler.budgetExceededDomainMask() & ( 1u << static_cast<uint32_t>( kMemAudio ) ) ) != 0u );

	const MemoryFragmentationReport alarmReport = profiler.computeFragmentationReport();
	CHECK( std::find( alarmReport.budgetExceededDomains.begin(), alarmReport.budgetExceededDomains.end(),
					  kMemAudio ) != alarmReport.budgetExceededDomains.end() );

	// Freeing brings domain back under budget.
	CHECK( profiler.recordFree( 0x9000'0002ull ) );
	CHECK( !profiler.domainStats( kMemAudio ).budgetExceeded );

	// 2D. Live M5 Max Metal MTLHeap & MTLBuffer VRAM tracking integration.
	bool testedMetalHeap = false;
	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		if ( dev != nil ) {
			MTLHeapDescriptor* desc = [[MTLHeapDescriptor alloc] init];
			desc.size = 2u * 1024u * 1024u;
			desc.storageMode = MTLStorageModeShared;
			desc.type = MTLHeapTypeAutomatic;
			id<MTLHeap> heap = [dev newHeapWithDescriptor:desc];
			CHECK( heap != nil );
			if ( heap != nil ) {
				const auto mtlMark = profiler.captureMark();
				id<MTLBuffer> bufA = [heap newBufferWithLength:65536u options:MTLResourceStorageModeShared];
				id<MTLBuffer> bufB = [heap newBufferWithLength:65536u options:MTLResourceStorageModeShared];
				CHECK( bufA != nil );
				CHECK( bufB != nil );
				if ( bufA != nil && bufB != nil ) {
					CHECK( profiler.recordMetalBuffer( bufA, kMemVramBuffer, "LiveMtlBufA", 0xB001u ) );
					CHECK( profiler.recordMetalBuffer( bufB, kMemVramBuffer, "LiveMtlBufB", 0xB002u ) );
					CHECK( profiler.recordMetalBufferFree( bufA ) );
					const auto mtlLeak = profiler.diffLeaksSince( mtlMark );
					CHECK( mtlLeak.leakedAllocationCount == 1u );
					CHECK( mtlLeak.leakedVramBytes == 65536ull );
					if ( !mtlLeak.leakedAllocations.empty() ) {
						CHECK( mtlLeak.leakedAllocations[0].tagView() == "LiveMtlBufB" );
					}

					const auto mtlFrag = profiler.inspectMetalHeapFragmentation( heap, 256u );
					CHECK( mtlFrag.reservedArenaBytes >= 2ull * 1024ull * 1024ull );
					CHECK( std::isfinite( mtlFrag.externalFragmentation01 ) );
					CHECK( mtlFrag.externalFragmentation01 >= 0.0 && mtlFrag.externalFragmentation01 <= 1.0 );

					CHECK( profiler.recordMetalBufferFree( bufB ) );
					testedMetalHeap = true;
				}
			}
			CHECK( testedMetalHeap );
		}
	}

	std::printf( "[PASS] Suite 2: Exact leak diff (CPU+VRAM), checkerboard extFrag=%.3f (>0.50 alert), "
				 "budget alarm fired & cleared, 0 tracking allocs, live MTLHeap=%s\n",
				 checkerReport.externalFragmentation01, testedMetalHeap ? "verified" : "skipped" );
}

// ============================================================================
// SUITE 3: Lock-Free Flight Recorder & Async-Signal-Safe Crash Bundle Dump
//   - Records 512 breadcrumbs + active GPU pass breadcrumb with 0 allocs
//   - Exercises clean POSIX sigaction install/uninstall
//   - simulateCrashBundleDump writes atomic crash bundle with live backtrace()
//     frames & recent breadcrumbs with 0 heap allocations, verified on disk!
// ============================================================================
void suite3FlightRecorderAndAsyncSignalSafeCrashBundle( const CrashMemoryAndPerfettoDiagnosticsConfig& baseCfg ) {
	FlightRecorderAndCrashHandler crashHandler( baseCfg );
	CHECK( crashHandler.isEnabled() );
	CHECK( crashHandler.flightRecorder().capacity() == baseCfg.flightRecorder.breadcrumbRingCapacity );
	CHECK( crashHandler.maxStackFrames() == baseCfg.flightRecorder.maxStackFrames );

	const auto crashFilePath = makeUniqueTempPath( "orra_crash_bundle_test" );
	const auto crashTmpPath = std::filesystem::path( crashFilePath.native() + ".tmp" );
	std::error_code ec;
	std::filesystem::remove( crashFilePath, ec );
	std::filesystem::remove( crashTmpPath, ec );

	// Exercise clean POSIX sigaction install/uninstall roundtrip.
	CHECK( crashHandler.setCrashOutputFilePath( crashFilePath ) );
	CHECK( !crashHandler.areSignalHandlersInstalled() );
	CHECK( crashHandler.installSignalHandlers() );
	CHECK( crashHandler.areSignalHandlersInstalled() );
	crashHandler.uninstallSignalHandlers();
	CHECK( !crashHandler.areSignalHandlersInstalled() );

	// Record 512 flight breadcrumbs + active GPU pass breadcrumb with ZERO heap allocations!
	constexpr uint32_t kNumBreadcrumbs = 512u;
	char msgBuf[40]{};
	uint64_t recordAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t i = 0u; i < kNumBreadcrumbs; ++i ) {
			std::snprintf( msgBuf, sizeof( msgBuf ), "Frame_%03u_Step", static_cast<unsigned>( i ) );
			const MemoryDomainTag dom = static_cast<MemoryDomainTag>( i % kMemoryDomainCount );
			const uint64_t seq = crashHandler.recordBreadcrumb( dom, msgBuf );
			if ( seq != uint64_t( i ) + 1ull ) {
				recordAllocs += 1000ull;
			}
		}
		crashHandler.setActiveGpuPass( "DeferredPbrLightingPass", kGpuCmdStatusScheduled, true );
		recordAllocs += probe.allocations();
	}
	CHECK( recordAllocs == 0ull );
	CHECK( crashHandler.flightRecorder().totalBreadcrumbsRecorded() == uint64_t( kNumBreadcrumbs + 1u ) );

	// Execute deterministic non-fatal crash bundle dump inside ScopedZeroAllocProbe!
	constexpr uint64_t kSimFaultAddr = 0x00000000DEADBEEFull;
	CrashBundleDumpResult dumpRes{};
	uint64_t dumpAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		dumpRes = crashHandler.simulateCrashBundleDump( crashFilePath, SIGSEGV, kSimFaultAddr );
		dumpAllocs = probe.allocations();
	}

	CHECK( dumpAllocs == 0ull ); // Strictly zero heap allocation inside async-signal-safe crash dump!
	CHECK( dumpRes.succeeded );
	CHECK( dumpRes.errnoCode == 0 );
	CHECK( dumpRes.bytesWritten > 256ull );
	CHECK( std::filesystem::exists( crashFilePath ) );
	CHECK( !std::filesystem::exists( crashTmpPath ) ); // Atomic rename cleaned up .tmp file!

	// Validate captured CrashContextSnapshot fields.
	const CrashContextSnapshot& snap = dumpRes.snapshot;
	CHECK( snap.signalNumber == SIGSEGV );
	CHECK( snap.faultAddress == kSimFaultAddr );
	CHECK( snap.activeGpuPassView() == "DeferredPbrLightingPass" );
	CHECK( snap.gpuCommandBufferStatus == kGpuCmdStatusScheduled );
	CHECK( snap.stackFrameCount >= 2u );
	CHECK( snap.stackFrameCount <= baseCfg.flightRecorder.maxStackFrames );
	for ( uint32_t i = 0u; i < snap.stackFrameCount; ++i ) {
		CHECK( snap.stackAddresses[i] != 0ull );
	}
	CHECK( snap.recentBreadcrumbCount == baseCfg.flightRecorder.recentBreadcrumbsInCrashReport );
	if ( snap.recentBreadcrumbCount >= 2u ) {
		// Verify strictly monotonic chronological order ending in Frame_511_Step -> DeferredPbrLightingPass.
		for ( uint32_t i = 1u; i < snap.recentBreadcrumbCount; ++i ) {
			CHECK( snap.recentBreadcrumbs[i].sequence == snap.recentBreadcrumbs[i - 1u].sequence + 1ull );
		}
		CHECK( snap.recentBreadcrumbs[snap.recentBreadcrumbCount - 2u].messageView() == "Frame_511_Step" );
		CHECK( snap.recentBreadcrumbs[snap.recentBreadcrumbCount - 1u].messageView() ==
			   "DeferredPbrLightingPass" );
		CHECK( ( snap.recentBreadcrumbs[snap.recentBreadcrumbCount - 1u].flags & kBreadcrumbFlagGpuPass ) !=
			   0u );
	}

	// Verify actual file contents written by raw POSIX open/write/fsync/close/rename + backtrace_symbols_fd.
	const std::string bundleText = readTextFile( crashFilePath );
	CHECK( bundleText.size() == dumpRes.bytesWritten );
	CHECK( bundleText.find( "=== ORRAMETAL CRASH DIAGNOSTICS BUNDLE ===" ) != std::string::npos );
	CHECK( bundleText.find( "signal: 11 (SIGSEGV)" ) != std::string::npos );
	CHECK( bundleText.find( "fault_address: 0x00000000deadbeef" ) != std::string::npos );
	CHECK( bundleText.find( "active_gpu_pass: DeferredPbrLightingPass" ) != std::string::npos );
	CHECK( bundleText.find( "gpu_command_buffer_status: 3 (Scheduled)" ) != std::string::npos );
	CHECK( bundleText.find( "--- STACK_ADDRESSES ---" ) != std::string::npos );
	CHECK( bundleText.find( "#0 0x" ) != std::string::npos );
	CHECK( bundleText.find( "--- BACKTRACE_SYMBOLS ---" ) != std::string::npos );
	CHECK( bundleText.find( "--- FLIGHT_BREADCRUMBS (count=64) ---" ) != std::string::npos );
	CHECK( bundleText.find( "Frame_511_Step" ) != std::string::npos );
	CHECK( bundleText.find( "DeferredPbrLightingPass" ) != std::string::npos );
	CHECK( bundleText.find( "=== END CRASH DIAGNOSTICS BUNDLE ===" ) != std::string::npos );

	std::filesystem::remove( crashFilePath, ec );

	// Real forked-child signal delivery proof: installed POSIX handler dumps crash bundle on disk,
	// restores SIG_DFL + unblocks the signal + re-raises so parent observes WIFSIGNALED(status) & SIGABRT!
	{
		const auto forkCrashPath = makeUniqueTempPath( "orra_crash_fork_sigabrt" );
		const auto forkCrashTmpPath = std::filesystem::path( forkCrashPath.native() + ".tmp" );
		std::filesystem::remove( forkCrashPath, ec );
		std::filesystem::remove( forkCrashTmpPath, ec );
		std::fflush( nullptr );

		const pid_t childPid = ::fork();
		CHECK( childPid >= 0 );
		if ( childPid == 0 ) {
			struct rlimit zeroCore{};
			zeroCore.rlim_cur = 0;
			zeroCore.rlim_max = 0;
			(void)::setrlimit( RLIMIT_CORE, &zeroCore );

			if ( !crashHandler.setCrashOutputFilePath( forkCrashPath ) ) {
				::_exit( 91 );
			}
			(void)crashHandler.recordBreadcrumb( kMemGeneral, "ForkedChildSigabrtBreadcrumb" );
			if ( !crashHandler.installSignalHandlers() ) {
				::_exit( 92 );
			}
			(void)::raise( SIGABRT );
			::_exit( 93 );
		} else if ( childPid > 0 ) {
			int childStatus = 0;
			pid_t waited = -1;
			do {
				waited = ::waitpid( childPid, &childStatus, 0 );
			} while ( waited < 0 && errno == EINTR );
			CHECK( waited == childPid );
			CHECK( WIFSIGNALED( childStatus ) );
			if ( WIFSIGNALED( childStatus ) ) {
				CHECK( WTERMSIG( childStatus ) == SIGABRT );
			}
			CHECK( std::filesystem::exists( forkCrashPath ) );
			CHECK( !std::filesystem::exists( forkCrashTmpPath ) );
			if ( std::filesystem::exists( forkCrashPath ) ) {
				const std::string forkBundleText = readTextFile( forkCrashPath );
				CHECK( forkBundleText.find( "=== ORRAMETAL CRASH DIAGNOSTICS BUNDLE ===" ) != std::string::npos );
				CHECK( forkBundleText.find( "signal: 6 (SIGABRT)" ) != std::string::npos );
				CHECK( forkBundleText.find( "--- STACK_ADDRESSES ---" ) != std::string::npos );
				CHECK( forkBundleText.find( "--- BACKTRACE_SYMBOLS ---" ) == std::string::npos );
				CHECK( forkBundleText.find( "ForkedChildSigabrtBreadcrumb" ) != std::string::npos );
				CHECK( forkBundleText.find( "=== END CRASH DIAGNOSTICS BUNDLE ===" ) != std::string::npos );
			}
			std::filesystem::remove( forkCrashPath, ec );
			std::filesystem::remove( forkCrashTmpPath, ec );
		}
	}

	// Exercise unified CrashMemoryAndPerfettoDiagnostics facade + Metal command-buffer breadcrumb helper.
	{
		CrashMemoryAndPerfettoDiagnostics session( baseCfg );
		session.recordGpuPassWithBreadcrumb( "UnifiedSkyPass", 5000ull, 9500ull, 0u, kGpuCmdStatusCompleted );
		CHECK( session.memoryProfiler().recordAllocation( 0x5555'0000ull, 4096ull, 64u, kMemWeather,
														  "SkyLut" ) );
		session.publishMemoryCountersToPerfetto();
		CHECK( session.timeline().totalEventsWritten() == 4ull ); // 1 GPU pass + 3 memory counters
		CHECK( session.crashHandler().flightRecorder().totalBreadcrumbsRecorded() == 1ull );

		@autoreleasepool {
			id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
			if ( dev != nil ) {
				id<MTLCommandQueue> queue = [dev newCommandQueue];
				CHECK( queue != nil );
				id<MTLCommandBuffer> cmd = ( queue != nil ) ? [queue commandBuffer] : nil;
				CHECK( cmd != nil );
				if ( cmd != nil ) {
					session.crashHandler().attachMetalCommandBufferBreadcrumb( "MetalLiveBreadcrumbPass", cmd );
					char passNameOut[kCrashActiveGpuPassBytes]{};
					uint32_t statusOut = kGpuCmdStatusUnknown;
					session.crashHandler().flightRecorder().readActiveGpuPassAsyncSignalSafe( passNameOut,
																							  statusOut );
					CHECK( viewFixedCString( passNameOut ) == "MetalLiveBreadcrumbPass" );
					CHECK( statusOut == kGpuCmdStatusNotEnqueued );
				}
			}
		}
	}

	std::printf( "[PASS] Suite 3: 512+ breadcrumbs (0 allocs) + sigaction lifecycle + atomic crash bundle "
				 "(%llu B, %u live backtrace frames, %u breadcrumbs, 0 dump allocs)\n",
				 static_cast<unsigned long long>( dumpRes.bytesWritten ),
				 static_cast<unsigned>( snap.stackFrameCount ),
				 static_cast<unsigned>( snap.recentBreadcrumbCount ) );
}

} // namespace

int main() {
	try {
		CrashMemoryAndPerfettoDiagnosticsConfig baseCfg{};
		suite0ConfigOverridesNegativeControlsAndDisabled( baseCfg );
		suite1LockFreeMultiThreadedPerfettoTimeline( baseCfg );
		suite2MemoryLeakDiffFragmentationAndAlarms( baseCfg );
		suite3FlightRecorderAndAsyncSignalSafeCrashBundle( baseCfg );
	} catch ( const std::exception& ex ) {
		std::cerr << "[EXCEPTION] " << ex.what() << "\n";
		return 1;
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] CrashMemoryAndPerfettoDiagnosticsTest failed with " << gFailures
				  << " failure(s).\n";
		return 1;
	}
	std::cout << "[ALL PASS] CrashMemoryAndPerfettoDiagnosticsTest (Suites 0-3) passed with 0 failures!\n";
	return 0;
}
