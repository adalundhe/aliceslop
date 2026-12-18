// Telemetry, frontier: what the memory tracker makes of the allocations it is told about.
//
// Only the tracker is run. The crash handler installs signal handlers and writes the machine's own stack, and
// the flight recorder stamps the machine's time and thread on every breadcrumb, so neither is bound.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp"

#include <string>
#include <vector>

using namespace engine::telemetry::frontier;

namespace {

// --- Fragmentation -----------------------------------------------------------------------------------------

// The engine test's megabyte of video memory in sixteen blocks, every second of which is freed again.
struct Arena {
	uint32_t blocks = 16;
	uint64_t blockBytes = 65536;
	uint32_t freeEvery = 2;
};

// --- Leaks -------------------------------------------------------------------------------------------------

// Buffers taken after a mark, by turns on the heap and in video memory. Every so many are never given back.
struct Session {
	uint32_t allocationsAfterMark = 12, leakEvery = 3;
	uint64_t bytesEach = 16384;
};

// A leaked allocation, without the time it was made at, which is the machine's.
struct Leak {
	uint64_t address = 0, sizeBytes = 0;
	uint32_t allocSequence = 0, callsiteHash = 0;
	MemoryDomainTag domain = kMemGeneral;
	bool isVram = false;
	std::string tag;
};

struct Leaks {
	uint32_t sequenceMark = 0, liveAllocationCountAtMark = 0;
	uint64_t liveBytesAtMark = 0;
	uint64_t leakedBytes = 0, leakedCpuBytes = 0, leakedVramBytes = 0;
	uint32_t leakedAllocationCount = 0;
	std::vector<Leak> leakedAllocations;
};

// --- Budgets -----------------------------------------------------------------------------------------------

// Allocations of one size in one domain, and how many of the newest are freed again afterwards.
struct Demand {
	MemoryDomainTag domain = kMemAudio;
	uint32_t allocations = 20;
	uint64_t bytesEach = 1048576;
	uint32_t freedAfterwards = 0;
};

struct Budgeted {
	MemoryDomainStats stats;
	uint64_t totalBudgetAlarmCount = 0;
	uint32_t budgetExceededDomainMask = 0;
	uint64_t droppedTrackingCount = 0;
};

const orra::bench::Bound bound{ []( orra::bench::Bindings& bind ) {
	static constexpr const char* header = "OrraMetal/Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp";

	bind.at( header, "External fragmentation of a tracked memory arena" )
		.config<CrashMemoryAndPerfettoDiagnosticsConfig>()
		.input<Arena>()
		.limit( "blocks", 1, 256 )
		.limit( "blockBytes", 4096, 16777216 )
		.limit( "freeEvery", 0, 64 )
		.answer( []( const Arena& in, const CrashMemoryAndPerfettoDiagnosticsConfig& config ) {
			constexpr uint64_t base = 0x4000'0000ull;
			MemoryAndVramLeakProfiler profiler( config );
			profiler.configureArenaRange( base, in.blockBytes * in.blocks );
			for ( uint32_t i = 0; i < in.blocks; ++i )
				profiler.recordAllocation( base + in.blockBytes * i, in.blockBytes, 256u, kMemVramBuffer, "ArenaBlock", 0x5000u + i, true );
			for ( uint32_t i = 0; in.freeEvery && i < in.blocks; i += in.freeEvery )
				profiler.recordFree( base + in.blockBytes * i );
			return profiler.computeFragmentationReport();
		} )
		.sweep( "freeEvery", 1, 16 );

	bind.at( header, "Leaked allocations since a snapshot mark", "Leaks" )
		.config<CrashMemoryAndPerfettoDiagnosticsConfig>()
		.input<Session>()
		.limit( "allocationsAfterMark", 0, 512 )
		.limit( "leakEvery", 0, 64 )
		.limit( "bytesEach", 1, 16777216 )
		.answer( []( const Session& in, const CrashMemoryAndPerfettoDiagnosticsConfig& config ) {
			constexpr uint64_t heap = 0x1000'0000'0000ull, vram = 0x2000'0000'0000ull;
			MemoryAndVramLeakProfiler profiler( config );
			profiler.recordAllocation( heap + 0x1000ull, 8192ull, 64u, kMemGeneral, "EngineBaseline", 0x1111u, false );
			const MemorySnapshotMark mark = profiler.captureMark();
			const auto addressOf = [&]( uint32_t i ) { return ( i % 2 ? vram : heap ) + 0x100'0000ull * ( i + 1 ); };
			for ( uint32_t i = 0; i < in.allocationsAfterMark; ++i ) {
				if ( i % 2 )
					profiler.recordAllocation( addressOf( i ), in.bytesEach, 256u, kMemVramTexture, "TempShadowRT", 0x3000u + i, true );
				else
					profiler.recordAllocation( addressOf( i ), in.bytesEach, 64u, kMemPhysics, "TempSolverBuf", 0x2000u + i, false );
			}
			for ( uint32_t i = 0; i < in.allocationsAfterMark; ++i )
				if ( !in.leakEvery || i % in.leakEvery != in.leakEvery - 1 )
					profiler.recordFree( addressOf( i ) );

			const MemoryLeakDiffReport diff = profiler.diffLeaksSince( mark );
			Leaks out{ diff.mark.sequenceMark, diff.mark.liveAllocationCountAtMark, diff.mark.liveBytesAtMark, diff.leakedBytes,
					   diff.leakedCpuBytes,	   diff.leakedVramBytes,				diff.leakedAllocationCount,	  {} };
			for ( const AllocationRecord& each : diff.leakedAllocations )
				out.leakedAllocations.push_back( { each.address, each.sizeBytes, each.allocSequence, each.callsiteHash, each.domain,
												   each.isVram, std::string( each.tagView() ) } );
			return out;
		} )
		.sweep( "allocationsAfterMark", 0, 64 );

	bind.at( header, "Memory domain budget and alarm count", "Budget" )
		.config<CrashMemoryAndPerfettoDiagnosticsConfig>()
		.input<Demand>()
		.limit( "allocations", 0, 1024 )
		.limit( "bytesEach", 1, 268435456 )
		.limit( "freedAfterwards", 0, 1024 )
		.answer( []( const Demand& in, const CrashMemoryAndPerfettoDiagnosticsConfig& config ) {
			constexpr uint64_t base = 0x9000'0000'0000ull;
			MemoryAndVramLeakProfiler profiler( config );
			for ( uint32_t i = 0; i < in.allocations; ++i )
				profiler.recordAllocation( base + 0x1'0000'0000ull * ( i + 1 ), in.bytesEach, 64u, in.domain, {}, 0xA000u + i, false );
			for ( uint32_t i = in.allocations; i > 0 && in.allocations - i < in.freedAfterwards; --i )
				profiler.recordFree( base + 0x1'0000'0000ull * i );
			return Budgeted{ profiler.domainStats( in.domain ), profiler.totalBudgetAlarmCount(), profiler.budgetExceededDomainMask(),
							 profiler.droppedTrackingCount() };
		} )
		.sweep( "allocations", 0, 32 );
} };

} // namespace
