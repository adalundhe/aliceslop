#pragma once
#ifndef ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_H_INCLUDED
#define ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_H_INCLUDED

// ============================================================================
// OrraMetal Cutting-Edge Pillar 8 — Crash, Memory & Perfetto Diagnostics
// Shared Pure C++20 Domain POD Types & Strict Mirrored JSON Config Schema
//
// Components:
//   1. Unified CPU+GPU Perfetto / Chrome-Trace Timeline Records (64 B POD)
//   2. Live Heap & VRAM Allocation / Leak-Diff / External Fragmentation Model
//   3. Wait-Free Flight Recorder Breadcrumbs & Async-Signal-Safe Crash Snapshot
//
// Zero Game/ dependencies. Zero __OBJC__ dependencies in this header.
// All policy limits load via engine::core::ConfigRegistry / ConfigReader.
// ============================================================================

#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::telemetry::frontier {

// ============================================================================
// Immutable Fixed-Width ABI Constants (Not Policy Limits)
// ============================================================================

inline constexpr size_t kTraceEventNameBytes = 32u;
inline constexpr size_t kAllocationTagBytes = 24u;
inline constexpr size_t kFlightBreadcrumbMessageBytes = 40u;
inline constexpr uint32_t kCrashMaxStackFrames = 32u;
inline constexpr size_t kCrashActiveGpuPassBytes = 64u;
inline constexpr uint32_t kCrashMaxInlineBreadcrumbs = 64u;
inline constexpr size_t kMemoryDomainCount = 9u;
inline constexpr uint32_t kFnv1aOffsetBasis32 = 2166136261u;
inline constexpr uint32_t kFnv1aPrime32 = 16777619u;

static_assert( sizeof( bool ) == 1u, "LP64/ARM64 ABI expects 1-byte bool for compact POD records" );

// ============================================================================
// Deterministic Inline String & Hash Helpers (Zero Heap Allocation)
// ============================================================================

[[nodiscard]] constexpr uint32_t hashDiagnosticsString32( std::string_view text ) noexcept {
	uint32_t h = kFnv1aOffsetBasis32;
	for ( const char ch : text ) {
		h ^= static_cast<uint32_t>( static_cast<unsigned char>( ch ) );
		h *= kFnv1aPrime32;
	}
	return h;
}

template <size_t N>
inline bool copyFixedCString( char ( &dst )[N], std::string_view src ) noexcept {
	static_assert( N >= 2u, "Fixed C-string buffer must hold at least 1 char + NUL" );
	const size_t maxCopy = N - 1u;
	const bool truncated = src.size() > maxCopy;
	size_t copyLen = truncated ? maxCopy : src.size();
	// Truncate strictly on a UTF-8 code-point boundary so we never split a multibyte sequence.
	if ( truncated && copyLen > 0u ) {
		size_t leadIdx = copyLen - 1u;
		while ( leadIdx > 0u && ( static_cast<unsigned char>( src[leadIdx] ) & 0xC0u ) == 0x80u ) {
			--leadIdx;
		}
		const unsigned char lead = static_cast<unsigned char>( src[leadIdx] );
		size_t seqLen = 1u;
		if ( ( lead & 0x80u ) == 0x00u ) {
			seqLen = 1u;
		} else if ( ( lead & 0xE0u ) == 0xC0u ) {
			seqLen = 2u;
		} else if ( ( lead & 0xF0u ) == 0xE0u ) {
			seqLen = 3u;
		} else if ( ( lead & 0xF8u ) == 0xF0u ) {
			seqLen = 4u;
		} else {
			// Trailing stray continuation byte with no lead byte in prefix: drop it.
			copyLen = leadIdx;
			seqLen = 0u;
		}
		if ( seqLen > 1u && ( leadIdx + seqLen ) > copyLen ) {
			copyLen = leadIdx;
		}
	}
	if ( copyLen > 0u ) {
		std::memcpy( dst, src.data(), copyLen );
	}
	dst[copyLen] = '\0';
	if ( copyLen + 1u < N ) {
		std::memset( dst + copyLen + 1u, 0, N - copyLen - 1u );
	}
	return truncated;
}

template <size_t N>
[[nodiscard]] inline std::string_view viewFixedCString( const char ( &src )[N] ) noexcept {
	size_t len = 0u;
	while ( len < N && src[len] != '\0' ) {
		++len;
	}
	return std::string_view( src, len );
}

// ============================================================================
// 1. Unified CPU+GPU Perfetto / Chrome-Trace Domain Types
// ============================================================================

enum TraceEventKind : uint8_t {
	kTraceCompleteX = 0u,
	kTraceBeginB = 1u,
	kTraceEndE = 2u,
	kTraceInstantI = 3u,
	kTraceCounterC = 4u,
	kTraceGpuPass = 5u,
};

[[nodiscard]] constexpr std::string_view traceEventKindPhase( TraceEventKind kind ) noexcept {
	switch ( kind ) {
		case kTraceCompleteX:
			return "X";
		case kTraceBeginB:
			return "B";
		case kTraceEndE:
			return "E";
		case kTraceInstantI:
			return "i";
		case kTraceCounterC:
			return "C";
		case kTraceGpuPass:
			return "X";
	}
	return "i";
}

[[nodiscard]] constexpr std::string_view traceEventKindCategory( TraceEventKind kind ) noexcept {
	switch ( kind ) {
		case kTraceCompleteX:
		case kTraceBeginB:
		case kTraceEndE:
			return "cpu";
		case kTraceInstantI:
			return "instant";
		case kTraceCounterC:
			return "counter";
		case kTraceGpuPass:
			return "gpu";
	}
	return "cpu";
}

enum TraceEventFlags : uint16_t {
	kTraceFlagNone = 0u,
	kTraceFlagGpu = 1u << 0u,
	kTraceFlagTruncatedName = 1u << 1u,
	kTraceFlagCounterFloat = 1u << 2u,
	kTraceFlagSyntheticTimestamp = 1u << 3u,
};

// 64-byte trivially copyable trace event record with inline 32-byte name buffer
// (zero heap pointers -> zero dangling pointer risk across frames or threads).
struct TraceEventRecord {
	uint64_t timestampNs = 0ull;
	uint64_t durationNs = 0ull;
	uint32_t threadOrQueueId = 0u;
	uint32_t categoryHash = 0u;
	float counterValue = 0.0f;
	TraceEventKind kind = kTraceCompleteX;
	uint8_t pad0 = 0u;
	uint16_t flags = kTraceFlagNone;
	char namePtr[kTraceEventNameBytes]{};

	void setName( std::string_view name ) noexcept {
		if ( copyFixedCString( namePtr, name ) ) {
			flags = static_cast<uint16_t>( flags | kTraceFlagTruncatedName );
		}
	}

	[[nodiscard]] std::string_view nameView() const noexcept { return viewFixedCString( namePtr ); }
};
static_assert( sizeof( TraceEventRecord ) == 64u, "TraceEventRecord ABI must be exactly 64 bytes" );
static_assert( std::is_trivially_copyable_v<TraceEventRecord>, "TraceEventRecord must be trivially copyable" );

// ============================================================================
// 2. Live Heap & VRAM Allocation, Leak Diff & External Fragmentation Types
// ============================================================================

enum MemoryDomainTag : uint8_t {
	kMemRender = 0u,
	kMemPhysics = 1u,
	kMemAudio = 2u,
	kMemStreaming = 3u,
	kMemAnimation = 4u,
	kMemWeather = 5u,
	kMemVramTexture = 6u,
	kMemVramBuffer = 7u,
	kMemGeneral = 8u,
};

[[nodiscard]] constexpr bool isValidMemoryDomain( MemoryDomainTag tag ) noexcept {
	return static_cast<size_t>( tag ) < kMemoryDomainCount;
}

[[nodiscard]] constexpr std::string_view memoryDomainName( MemoryDomainTag tag ) noexcept {
	switch ( tag ) {
		case kMemRender:
			return "Render";
		case kMemPhysics:
			return "Physics";
		case kMemAudio:
			return "Audio";
		case kMemStreaming:
			return "Streaming";
		case kMemAnimation:
			return "Animation";
		case kMemWeather:
			return "Weather";
		case kMemVramTexture:
			return "VramTexture";
		case kMemVramBuffer:
			return "VramBuffer";
		case kMemGeneral:
			return "General";
	}
	return "Unknown";
}

[[nodiscard]] constexpr bool isDefaultVramDomain( MemoryDomainTag tag ) noexcept {
	return tag == kMemVramTexture || tag == kMemVramBuffer;
}

// 64-byte trivially copyable live allocation tracking record.
struct AllocationRecord {
	uint64_t address = 0ull;
	uint64_t sizeBytes = 0ull;
	uint64_t timestampNs = 0ull;
	uint32_t allocSequence = 0u;
	uint32_t callsiteHash = 0u;
	uint32_t alignment = 16u;
	MemoryDomainTag domain = kMemGeneral;
	bool isVram = false;
	uint16_t flags = 0u;
	char tagStr[kAllocationTagBytes]{};

	void setTag( std::string_view tag ) noexcept { (void)copyFixedCString( tagStr, tag ); }

	[[nodiscard]] std::string_view tagView() const noexcept { return viewFixedCString( tagStr ); }
};
static_assert( sizeof( AllocationRecord ) == 64u, "AllocationRecord ABI must be exactly 64 bytes" );
static_assert( std::is_trivially_copyable_v<AllocationRecord>, "AllocationRecord must be trivially copyable" );

struct MemoryFreeSpan {
	uint64_t address = 0ull;
	uint64_t sizeBytes = 0ull;

	[[nodiscard]] constexpr bool operator==( const MemoryFreeSpan& ) const noexcept = default;
};
static_assert( sizeof( MemoryFreeSpan ) == 16u, "MemoryFreeSpan ABI must be exactly 16 bytes" );
static_assert( std::is_trivially_copyable_v<MemoryFreeSpan>, "MemoryFreeSpan must be trivially copyable" );

struct MemorySnapshotMark {
	uint32_t sequenceMark = 0u;
	uint32_t liveAllocationCountAtMark = 0u;
	uint64_t liveBytesAtMark = 0ull;
	uint64_t timestampNs = 0ull;
	bool valid = false;

	[[nodiscard]] constexpr bool operator==( const MemorySnapshotMark& ) const noexcept = default;
};

struct MemoryDomainStats {
	MemoryDomainTag domain = kMemGeneral;
	uint64_t liveBytes = 0ull;
	uint64_t peakBytes = 0ull;
	uint64_t budgetBytes = 0ull;
	uint64_t totalAllocCount = 0ull;
	uint64_t totalFreeCount = 0ull;
	uint32_t liveAllocCount = 0u;
	uint32_t budgetAlarmCount = 0u;
	bool budgetExceeded = false;
};

struct BudgetAlarmEvent {
	MemoryDomainTag domain = kMemGeneral;
	uint64_t liveBytes = 0ull;
	uint64_t budgetBytes = 0ull;
	uint64_t timestampNs = 0ull;
	uint32_t callsiteHash = 0u;
	bool isVram = false;
};

struct MemoryLeakDiffReport {
	MemorySnapshotMark mark{};
	uint64_t leakedBytes = 0ull;
	uint64_t leakedCpuBytes = 0ull;
	uint64_t leakedVramBytes = 0ull;
	uint32_t leakedAllocationCount = 0u;
	std::vector<AllocationRecord> leakedAllocations{};
};

struct MemoryFragmentationReport {
	uint64_t liveBytes = 0ull;
	uint64_t peakBytes = 0ull;
	uint64_t reservedArenaBytes = 0ull;
	uint64_t totalFreeBytes = 0ull;
	uint64_t largestContiguousFreeBytes = 0ull;
	double externalFragmentation01 = 0.0; // 1.0 - (largestContiguousFreeBytes / totalFreeBytes)
	uint32_t liveAllocationCount = 0u;
	uint32_t freeSpanCount = 0u;
	uint32_t budgetExceededDomainMask = 0u;
	bool fragmentationAlertTriggered = false;
	std::vector<MemoryDomainTag> budgetExceededDomains{};
};

// ============================================================================
// 3. Wait-Free Flight Recorder & Async-Signal-Safe Crash Snapshot Types
// ============================================================================

enum FlightBreadcrumbFlags : uint8_t {
	kBreadcrumbFlagNone = 0u,
	kBreadcrumbFlagGpuPass = 1u << 0u,
	kBreadcrumbFlagMemoryAlarm = 1u << 1u,
	kBreadcrumbFlagFatal = 1u << 2u,
};

// 64-byte trivially copyable flight-recorder breadcrumb safe for signal-handler reads.
struct FlightBreadcrumb {
	uint64_t timestampNs = 0ull;
	uint64_t sequence = 0ull;
	uint32_t threadId = 0u;
	MemoryDomainTag domain = kMemGeneral;
	uint8_t flags = kBreadcrumbFlagNone;
	uint16_t pad0 = 0u;
	char message[kFlightBreadcrumbMessageBytes]{};

	void setMessage( std::string_view msg ) noexcept { (void)copyFixedCString( message, msg ); }

	[[nodiscard]] std::string_view messageView() const noexcept { return viewFixedCString( message ); }
};
static_assert( sizeof( FlightBreadcrumb ) == 64u, "FlightBreadcrumb ABI must be exactly 64 bytes" );
static_assert( std::is_trivially_copyable_v<FlightBreadcrumb>, "FlightBreadcrumb must be trivially copyable" );

enum GpuCommandBufferStatusCode : uint32_t {
	kGpuCmdStatusNotEnqueued = 0u,
	kGpuCmdStatusEnqueued = 1u,
	kGpuCmdStatusCommitted = 2u,
	kGpuCmdStatusScheduled = 3u,
	kGpuCmdStatusCompleted = 4u,
	kGpuCmdStatusError = 5u,
	kGpuCmdStatusUnknown = 0xFFFFFFFFu,
};

[[nodiscard]] constexpr std::string_view gpuCommandBufferStatusName( uint32_t status ) noexcept {
	switch ( status ) {
		case kGpuCmdStatusNotEnqueued:
			return "NotEnqueued";
		case kGpuCmdStatusEnqueued:
			return "Enqueued";
		case kGpuCmdStatusCommitted:
			return "Committed";
		case kGpuCmdStatusScheduled:
			return "Scheduled";
		case kGpuCmdStatusCompleted:
			return "Completed";
		case kGpuCmdStatusError:
			return "Error";
		default:
			return "Unknown";
	}
}

// 100% static/inline POD crash snapshot (zero heap allocations inside POSIX signal handlers).
struct CrashContextSnapshot {
	int32_t signalNumber = 0;
	uint32_t gpuCommandBufferStatus = kGpuCmdStatusNotEnqueued;
	uint64_t faultAddress = 0ull;
	uint64_t crashTimestampNs = 0ull;
	uint32_t crashingThreadId = 0u;
	uint32_t stackFrameCount = 0u;
	uint32_t recentBreadcrumbCount = 0u;
	uint32_t truncatedBreadcrumbCount = 0u;
	char activeGpuPassName[kCrashActiveGpuPassBytes]{};
	uint64_t stackAddresses[kCrashMaxStackFrames]{};
	FlightBreadcrumb recentBreadcrumbs[kCrashMaxInlineBreadcrumbs]{};

	void setActiveGpuPassName( std::string_view passName ) noexcept {
		(void)copyFixedCString( activeGpuPassName, passName );
	}

	[[nodiscard]] std::string_view activeGpuPassView() const noexcept {
		return viewFixedCString( activeGpuPassName );
	}
};
static_assert( std::is_trivially_copyable_v<CrashContextSnapshot>,
			   "CrashContextSnapshot must be trivially copyable for async-signal-safe static capture" );

struct CrashBundleDumpResult {
	bool succeeded = false;
	int32_t errnoCode = 0;
	uint64_t bytesWritten = 0ull;
	CrashContextSnapshot snapshot{};
};

// ============================================================================
// 4. Strict Mirrored JSON Configuration Schema (Zero Hardcoded Policy Caps)
// Mirrors:
//   Engine/Config/Telemetry/Frontier/crash_memory_and_perfetto_diagnostics_config.json
// ============================================================================

struct PerfettoTimelineConfig {
	bool enabled = true;
	uint32_t traceRingCapacity = 16384u;
	uint32_t maxGpuQueues = 8u;
	uint32_t cpuProcessId = 1u;
	uint32_t gpuProcessId = 2u;
	size_t defaultExportReserveBytes = 65536u;
	bool enableCounterEvents = true;
	bool enableGpuEvents = true;

	[[nodiscard]] bool operator==( const PerfettoTimelineConfig& ) const noexcept = default;
};

struct MemoryProfilerConfig {
	bool enabled = true;
	uint32_t trackedAllocationTableCapacity = 16384u;
	uint32_t maxFreeSpans = 8192u;
	uint64_t defaultArenaReservedBytes = 268435456ull;
	double fragmentationAlertThreshold01 = 0.50;
	bool enableBudgetAlarms = true;
	std::array<uint64_t, kMemoryDomainCount> domainBudgetBytes{
		67108864ull,  // kMemRender
		33554432ull,  // kMemPhysics
		16777216ull,  // kMemAudio
		134217728ull, // kMemStreaming
		33554432ull,  // kMemAnimation
		16777216ull,  // kMemWeather
		536870912ull, // kMemVramTexture
		268435456ull, // kMemVramBuffer
		67108864ull,  // kMemGeneral
	};

	[[nodiscard]] bool operator==( const MemoryProfilerConfig& ) const noexcept = default;
};

struct FlightRecorderConfig {
	bool enabled = true;
	uint32_t breadcrumbRingCapacity = 1024u;
	uint32_t maxStackFrames = 24u;
	uint32_t recentBreadcrumbsInCrashReport = 64u;
	bool installPosixSignalHandlers = true;
	bool fsyncCrashBundle = true;
	std::string crashReportPrefix = "orra_crash_";

	[[nodiscard]] bool operator==( const FlightRecorderConfig& ) const noexcept = default;
};

struct CrashMemoryAndPerfettoDiagnosticsConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	PerfettoTimelineConfig perfetto{};
	MemoryProfilerConfig memoryProfiler{};
	FlightRecorderConfig flightRecorder{};

	[[nodiscard]] bool operator==( const CrashMemoryAndPerfettoDiagnosticsConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t domainBudgetBytes( MemoryDomainTag tag ) const noexcept {
		const size_t idx = static_cast<size_t>( tag );
		return ( idx < kMemoryDomainCount ) ? memoryProfiler.domainBudgetBytes[idx] : 0ull;
	}

	[[nodiscard]] bool isValid() const noexcept {
		if ( schemaVersion != 1u ) {
			return false;
		}
		if ( !std::has_single_bit( perfetto.traceRingCapacity ) || perfetto.traceRingCapacity < 64u ) {
			return false;
		}
		if ( perfetto.maxGpuQueues == 0u || perfetto.cpuProcessId == 0u || perfetto.gpuProcessId == 0u ||
			 perfetto.cpuProcessId == perfetto.gpuProcessId || perfetto.defaultExportReserveBytes < 1024u ) {
			return false;
		}
		if ( !std::has_single_bit( memoryProfiler.trackedAllocationTableCapacity ) ||
			 memoryProfiler.trackedAllocationTableCapacity < 64u ) {
			return false;
		}
		if ( memoryProfiler.maxFreeSpans < 16u || memoryProfiler.defaultArenaReservedBytes < 4096ull ) {
			return false;
		}
		if ( !std::isfinite( memoryProfiler.fragmentationAlertThreshold01 ) ||
			 memoryProfiler.fragmentationAlertThreshold01 < 0.0 ||
			 memoryProfiler.fragmentationAlertThreshold01 > 1.0 ) {
			return false;
		}
		for ( const uint64_t b : memoryProfiler.domainBudgetBytes ) {
			if ( b < 1024ull ) {
				return false;
			}
		}
		if ( !std::has_single_bit( flightRecorder.breadcrumbRingCapacity ) ||
			 flightRecorder.breadcrumbRingCapacity < 16u ) {
			return false;
		}
		if ( flightRecorder.maxStackFrames == 0u || flightRecorder.maxStackFrames > kCrashMaxStackFrames ) {
			return false;
		}
		if ( flightRecorder.recentBreadcrumbsInCrashReport == 0u ||
			 flightRecorder.recentBreadcrumbsInCrashReport > flightRecorder.breadcrumbRingCapacity ) {
			return false;
		}
		if ( flightRecorder.crashReportPrefix.empty() ||
			 flightRecorder.crashReportPrefix.find( '/' ) != std::string::npos ||
			 flightRecorder.crashReportPrefix.find( '\\' ) != std::string::npos ||
			 flightRecorder.crashReportPrefix.find( ".." ) != std::string::npos ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] static engine::core::ConfigResult<CrashMemoryAndPerfettoDiagnosticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CrashMemoryAndPerfettoDiagnosticsConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "perfetto", [&]( engine::core::ConfigReader& p ) {
			cfg.perfetto.enabled = p.requireBool( "enabled" );
			cfg.perfetto.traceRingCapacity = p.requirePowerOfTwoUint( "trace_ring_capacity", 64u, 1u << 26u );
			cfg.perfetto.maxGpuQueues = p.requireUintAtLeast( "max_gpu_queues", 1u );
			cfg.perfetto.cpuProcessId = p.requireUintAtLeast( "cpu_process_id", 1u );
			cfg.perfetto.gpuProcessId = p.requireUintAtLeast( "gpu_process_id", 1u );
			cfg.perfetto.defaultExportReserveBytes = p.requireSizeAtLeast( "default_export_reserve_bytes", 1024u );
			cfg.perfetto.enableCounterEvents = p.requireBool( "enable_counter_events" );
			cfg.perfetto.enableGpuEvents = p.requireBool( "enable_gpu_events" );
			if ( p.ok() && cfg.perfetto.cpuProcessId == cfg.perfetto.gpuProcessId ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "gpu_process_id",
						"gpu_process_id must be distinct from cpu_process_id" );
			}
		} );

		r.requireObject( "memory_profiler", [&]( engine::core::ConfigReader& m ) {
			cfg.memoryProfiler.enabled = m.requireBool( "enabled" );
			cfg.memoryProfiler.trackedAllocationTableCapacity =
				m.requirePowerOfTwoUint( "tracked_allocation_table_capacity", 64u, 1u << 26u );
			cfg.memoryProfiler.maxFreeSpans = m.requireUintAtLeast( "max_free_spans", 16u );
			cfg.memoryProfiler.defaultArenaReservedBytes =
				static_cast<uint64_t>( m.requireSizeAtLeast( "default_arena_reserved_bytes", 4096u ) );
			cfg.memoryProfiler.fragmentationAlertThreshold01 =
				m.requireDouble( "fragmentation_alert_threshold_01", 0.0, 1.0 );
			cfg.memoryProfiler.enableBudgetAlarms = m.requireBool( "enable_budget_alarms" );
			m.requireObject( "domain_budget_bytes", [&]( engine::core::ConfigReader& d ) {
				cfg.memoryProfiler.domainBudgetBytes[kMemRender] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "render", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemPhysics] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "physics", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemAudio] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "audio", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemStreaming] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "streaming", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemAnimation] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "animation", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemWeather] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "weather", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemVramTexture] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "vram_texture", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemVramBuffer] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "vram_buffer", 1024u ) );
				cfg.memoryProfiler.domainBudgetBytes[kMemGeneral] =
					static_cast<uint64_t>( d.requireSizeAtLeast( "general", 1024u ) );
			} );
		} );

		r.requireObject( "flight_recorder", [&]( engine::core::ConfigReader& f ) {
			cfg.flightRecorder.enabled = f.requireBool( "enabled" );
			cfg.flightRecorder.breadcrumbRingCapacity =
				f.requirePowerOfTwoUint( "breadcrumb_ring_capacity", 16u, 1u << 22u );
			cfg.flightRecorder.maxStackFrames = f.requireUint( "max_stack_frames", 1u, kCrashMaxStackFrames );
			cfg.flightRecorder.recentBreadcrumbsInCrashReport =
				f.requireUintAtLeast( "recent_breadcrumbs_in_crash_report", 1u );
			cfg.flightRecorder.installPosixSignalHandlers = f.requireBool( "install_posix_signal_handlers" );
			cfg.flightRecorder.fsyncCrashBundle = f.requireBool( "fsync_crash_bundle" );
			cfg.flightRecorder.crashReportPrefix = f.requireString( "crash_report_prefix", false );

			if ( f.ok() && cfg.flightRecorder.recentBreadcrumbsInCrashReport >
							   cfg.flightRecorder.breadcrumbRingCapacity ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "recent_breadcrumbs_in_crash_report",
						"recent_breadcrumbs_in_crash_report must not exceed breadcrumb_ring_capacity" );
			}
			if ( f.ok() && ( cfg.flightRecorder.crashReportPrefix.find( '/' ) != std::string::npos ||
							 cfg.flightRecorder.crashReportPrefix.find( '\\' ) != std::string::npos ||
							 cfg.flightRecorder.crashReportPrefix.find( ".." ) != std::string::npos ) ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "crash_report_prefix",
						"crash_report_prefix must be a plain filename prefix without path separators" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CrashMemoryAndPerfettoDiagnosticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CrashMemoryAndPerfettoDiagnosticsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CrashMemoryAndPerfettoDiagnosticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CrashMemoryAndPerfettoDiagnosticsConfig>(
			"Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics" );
	}
};

} // namespace engine::telemetry::frontier

#endif // ORRA_ENGINE_TELEMETRY_FRONTIER_CRASH_MEMORY_AND_PERFETTO_DIAGNOSTICS_H_INCLUDED
