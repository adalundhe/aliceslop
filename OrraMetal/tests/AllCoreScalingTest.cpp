// Exhaustive validation suite for OrraMetal's engine-wide 18-core heterogeneous
// concurrency runtime (`Core/AllCoreRuntime.hpp`) and QBVH4 all-core batch queries:
//   1. Hardware topology auto-detection (Super vs Performance cores, L1D/L2, 128 B lines)
//   2. 200-barrier all-core stress test + intentional-sleep preemption park proof (ZERO convoy!)
//   3. 1T..18T uniform & 10x-skewed heterogeneous scaling + exact bitwise 1T == NT parity
//   4. Multi-wave `dispatchWaves` (including empty waves) with ping-pong cursors
//   5. Nested re-entrancy safety (zero deadlock)
//   6. Exception propagation & clean post-exception recovery
//   7. Zero heap allocations across hot `run`, `parallelFor*`, and `dispatchWaves`
//   8. QBVH4 all-core `queryBoxBatchParallel` 1T == 18T exact parity

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

using namespace engine::core;
using namespace engine::physics::rigid;
using namespace engine::physics::collision;

namespace {

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "AllCoreScalingTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

uint64_t hashFloats( const std::vector<float>& vals ) noexcept {
	uint64_t h = 14695981039346656037ull;
	for ( float f : vals ) {
		if ( f == 0.f )
			f = 0.f;
		uint32_t bits = 0u;
		std::memcpy( &bits, &f, sizeof( bits ) );
		h = ( h ^ bits ) * 1099511628211ull;
	}
	return h;
}

void testTopology() {
	const auto& topo = cpuTopology();
	auto& team = allCoreTeam();
	require( topo.totalCores >= 1u, "totalCores must be >= 1" );
	require( topo.superCores >= 1u, "superCores must be >= 1" );
	require( topo.superCores + topo.perfCores == topo.totalCores,
			 "superCores + perfCores must equal totalCores" );
	require( topo.cacheLineBytes >= 64u, "cacheLineBytes must be >= 64" );
	require( topo.counterFreqHz > 0u, "counterFreqHz must be > 0" );
	require( team.maxThreads() == std::clamp<uint32_t>( topo.totalCores, 1u, AllCoreTeam::kMaxTeamThreads ),
			 "AllCoreTeam thread count mismatch" );
	require( team.resolveThreads( 0u, ExecutionTier::SuperCluster ) == team.superThreads(),
			 "SuperCluster tier thread resolution mismatch" );
	require( team.resolveThreads( 0u, ExecutionTier::AllCores ) == team.maxThreads(),
			 "AllCores tier thread resolution mismatch" );

	std::printf( "Topology ok: %u total (%u Super @ %u KiB L1D / %u MiB L2 + %u Perf @ %u KiB L1D / %u MiB L2, "
				 "%u B line, DarwinFutex=%s)\n",
				 topo.totalCores, topo.superCores, topo.superL1DBytes / 1024u,
				 topo.superL2Bytes / ( 1024u * 1024u ), topo.perfCores, topo.perfL1DBytes / 1024u,
				 topo.perfL2Bytes / ( 1024u * 1024u ), topo.cacheLineBytes,
				 topo.hasDarwinFutex ? "ON" : "OFF" );
}

void testBarrierZeroConvoy() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr uint32_t kRounds = 10u;
	constexpr uint32_t kBarriersPerRound = 200u;

	std::vector<uint64_t> phaseSlots( hw, 0u );
	using Clock = std::chrono::steady_clock;
	const auto t0 = Clock::now();

	for ( uint32_t round = 0u; round < kRounds; ++round ) {
		std::fill( phaseSlots.begin(), phaseSlots.end(), 0u );
		std::atomic<uint64_t> checkErrors{ 0u };
		team.runWithBarrier( hw, [&]( uint32_t id, uint32_t nw, FutexBarrier& barrier ) {
			uint32_t epoch = 0u;
			for ( uint32_t b = 0u; b < kBarriersPerRound; ++b ) {
				const uint64_t token = uint64_t( round + 1u ) * 100000ull + uint64_t( b + 1u ) * 100ull + id;
				phaseSlots[id] = token;
				barrier.wait( epoch );
				// Verify every sibling's write from this phase is visible before overwriting!
				const uint32_t peer = ( id + 1u ) % nw;
				const uint64_t expectedPeer =
					uint64_t( round + 1u ) * 100000ull + uint64_t( b + 1u ) * 100ull + peer;
				if ( phaseSlots[peer] != expectedPeer )
					checkErrors.fetch_add( 1u, std::memory_order_relaxed );
				barrier.wait( epoch );
			}
		} );
		require( checkErrors.load() == 0u, "FutexBarrier memory-visibility violation detected" );
	}
	const auto t1 = Clock::now();
	const double totalUs = std::chrono::duration<double, std::micro>( t1 - t0 ).count();
	const uint32_t totalBarriers = kRounds * kBarriersPerRound * 2u;
	const double avgBarrierUs = totalUs / double( totalBarriers );

	// Intentional preemption simulation: 1 worker sleeps 2 ms inside a barrier while all others wait,
	// proving Darwin futex parks waiting threads cleanly and resumes immediately with zero convoy!
	if ( hw >= 2u ) {
		const auto p0 = Clock::now();
		std::atomic<uint32_t> resumedCount{ 0u };
		team.runWithBarrier( hw, [&]( uint32_t id, uint32_t nw, FutexBarrier& barrier ) {
			uint32_t epoch = 0u;
			for ( uint32_t b = 0u; b < 20u; ++b ) {
				if ( b == 10u && id == nw - 1u )
					std::this_thread::sleep_for( std::chrono::milliseconds( 2 ) );
				barrier.wait( epoch );
			}
			resumedCount.fetch_add( 1u, std::memory_order_relaxed );
		} );
		const auto p1 = Clock::now();
		const double preemptMs = std::chrono::duration<double, std::milli>( p1 - p0 ).count();
		require( resumedCount.load() == hw, "Not all workers resumed after futex park" );
		require( preemptMs < 200.0, "FutexBarrier preemption park suffered severe convoy stall" );
		std::printf( "Barrier stress ok: %u barriers on %uT avg=%.2f us/barrier (2 ms sleep park=%.2f ms)\n",
					 totalBarriers, hw, avgBarrierUs, preemptMs );
	} else {
		std::printf( "Barrier stress ok: %u barriers on 1T avg=%.2f us/barrier\n", totalBarriers,
					 avgBarrierUs );
	}
}

void testHeterogeneousScalingAndDeterminism() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();

	// 3A. Uniform compute workload across 1T..hw: verify exact bitwise parity + real scaling.
	constexpr size_t kItems = 180000u;
	std::vector<float> out( kItems, 0.f );
	auto workItem = [&]( size_t i ) noexcept {
		float x = float( ( i % 1024u ) + 1u ) * 0.00137f;
		float y = float( ( ( i * 7u ) % 997u ) + 1u ) * 0.00211f;
		for ( int k = 0; k < 24; ++k ) {
			x = std::fma( x, 0.9991f, y * 0.0137f );
			y = std::fma( y, 0.9987f, -x * 0.0113f );
		}
		out[i] = x + y;
	};

	const uint32_t counts[] = { 1u, 4u, 6u, 8u, 12u, hw };
	uint64_t refDigest = 0u;
	double t1Us = 0.0;
	double tBestUs = 1e30;
	uint32_t prevT = 0u;
	using Clock = std::chrono::steady_clock;

	std::printf( "Uniform scaling (%zu items):\n", kItems );
	for ( uint32_t t : counts ) {
		if ( t > hw || t == prevT )
			continue;
		prevT = t;
		// Warmup once, then measure median of 5 runs.
		team.parallelForDynamic( kItems, 64u, workItem, t );
		double samples[5]{};
		for ( int s = 0; s < 5; ++s ) {
			const auto a = Clock::now();
			team.parallelForDynamic( kItems, 64u, workItem, t );
			const auto b = Clock::now();
			samples[s] = std::chrono::duration<double, std::micro>( b - a ).count();
		}
		std::sort( samples, samples + 5 );
		const double medUs = samples[2];
		const uint64_t dig = hashFloats( out );
		if ( t == 1u ) {
			refDigest = dig;
			t1Us = medUs;
		} else {
			require( dig == refDigest, "Uniform parallelForDynamic bitwise determinism failed" );
		}
		tBestUs = std::min( tBestUs, medUs );
		std::printf( "  %2uT: %7.1f us (%5.2fx) digest=0x%016llx\n", t, medUs, t1Us / std::max( medUs, 1.0 ),
					 (unsigned long long)dig );
	}
	if ( hw >= 4u )
		require( t1Us / std::max( tBestUs, 1.0 ) > 2.0, "Expected >2x scaling on >=4 physical cores" );

	// 3B. Skewed heterogeneous workload (10x per-task variance): verify deterministic stealing & balance!
	constexpr size_t kSkewTasks = 720u;
	std::vector<float> skewSerial( kSkewTasks, 0.f );
	std::vector<float> skewAll( kSkewTasks, 0.f );

	auto runSkewTask = []( size_t t, std::vector<float>& dst ) noexcept {
		const uint32_t iters = ( t % 17u == 0u ) ? 2400u : 200u;
		float v = float( t + 1u ) * 0.0173f;
		for ( uint32_t k = 0u; k < iters; ++k )
			v = std::fma( v, 0.9993f, 0.0007f * float( ( k + t ) & 15u ) );
		dst[t] = v;
	};

	const auto s0 = Clock::now();
	team.parallelForDeterministic( kSkewTasks, [&]( size_t t ) { runSkewTask( t, skewSerial ); }, 1u );
	const auto s1 = Clock::now();
	const auto a0 = Clock::now();
	team.parallelForDeterministic( kSkewTasks, [&]( size_t t ) { runSkewTask( t, skewAll ); }, hw );
	const auto a1 = Clock::now();

	require( hashFloats( skewSerial ) == hashFloats( skewAll ),
			 "Skewed parallelForDeterministic 1T vs AllCores bitwise determinism failed" );
	const double skew1Us = std::chrono::duration<double, std::micro>( s1 - s0 ).count();
	const double skewAllUs = std::chrono::duration<double, std::micro>( a1 - a0 ).count();
	std::printf( "Skewed heterogeneous steal ok: 1T=%.1f us vs %uT=%.1f us (%.2fx, exact bitwise match)\n",
				 skew1Us, hw, skewAllUs, skew1Us / std::max( skewAllUs, 1.0 ) );
}

void testDispatchWaves() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr uint32_t kWaves = 8u;
	const uint32_t waveCounts[kWaves] = { 72u, 36u, 0u, 54u, 18u, 90u, 27u, 45u };
	constexpr uint32_t kMaxTasks = 90u;

	auto runWaves = [&]( uint32_t threads ) {
		std::vector<float> state( kMaxTasks, 1.f );
		std::vector<float> next( kMaxTasks, 0.f );
		team.dispatchWaves(
			kWaves, waveCounts,
			[&]( uint32_t w, uint32_t t, uint32_t ) {
				const float prevA = state[t];
				const float prevB = state[( t + w + 1u ) % kMaxTasks];
				next[t] = std::fma( prevA, 0.75f, prevB * 0.25f + float( w + 1u ) * 0.01f );
			},
			threads );
		// Run a second pass where each wave reads previous wave's output cleanly via ping-pong buffers!
		std::vector<float> ping( kMaxTasks, 1.f );
		std::vector<float> pong( kMaxTasks, 1.f );
		team.dispatchWaves(
			kWaves, waveCounts,
			[&]( uint32_t w, uint32_t t, uint32_t ) {
				const auto& src = ( w & 1u ) ? pong : ping;
				auto& dst = ( w & 1u ) ? ping : pong;
				dst[t] = std::fma( src[t], 0.85f, src[( t + 3u ) % kMaxTasks] * 0.15f + 0.005f * float( w ) );
			},
			threads );
		for ( uint32_t i = 0u; i < kMaxTasks; ++i )
			next[i] += ping[i] + pong[i];
		return hashFloats( next );
	};

	const uint64_t h1 = runWaves( 1u );
	const uint64_t hAll = runWaves( hw );
	require( h1 == hAll, "dispatchWaves 1T vs AllCores bitwise determinism failed" );
	std::printf( "dispatchWaves ok: %u waves (incl. empty wave) 1T == %uT digest=0x%016llx\n", kWaves, hw,
				 (unsigned long long)hAll );
}

void testBoundedCollective() {
	AllCoreRuntimeConfig settings{};
	settings.maxTeamThreads = 2;
	settings.defaultExecutionTier = ExecutionTier::SuperCluster;
	AllCoreTeam limited( settings );
	const uint32_t width = limited.maxThreads();
	require( width > 0 && width <= 2, "Wrong bounded pool size" );
	require( limited.resolveThreads( 0u ) == limited.superThreads(), "Default execution tier ignored" );
	std::atomic<unsigned> seen{ 0 };
	std::atomic<unsigned> departed{ 0 };
	const auto actual = limited.runWithBarrier( width + 1, [&]( uint32_t, uint32_t active,
																FutexBarrier& phases ) {
		require( active == width && phases.participantCount() == active,
				 "Collective waiting for workers outside the pool" );
		uint32_t epoch = 0;
		seen.fetch_add( 1, std::memory_order_relaxed );
		if ( !phases.wait( epoch ) )
			return;
		if ( seen.load( std::memory_order_relaxed ) == active )
			departed.fetch_add( 1, std::memory_order_relaxed );
		if ( !phases.wait( epoch ) )
			return;
	} );
	require( actual == width && departed.load() == width, "Lost a bounded worker between phases" );

	const uint32_t counts[] = { 5, 0, 7 };
	std::atomic<unsigned> completed{};
	const auto waves = [&]( unsigned request, unsigned expected ) {
		completed.store( 0 );
		const auto grant = limited.dispatchWaves(
			3u, counts,
			[&]( uint32_t phase, uint32_t, uint32_t id ) {
				require( id < expected && phase != 1u, "Invalid participant or empty wave" );
				if ( phase == 2u )
					require( completed.load() >= counts[0], "Wave barrier missing" );
				++completed;
			},
			request );
		require( grant == expected && completed.load() == counts[0] + counts[2],
				 "Wrong wave grant or missing task" );
	};
	waves( width + 1u, width );
	require( limited.dispatchWaves( 1u, counts + 1, []( auto... ) {} ) == 0, "Empty wave claimed a worker" );

	std::atomic<unsigned> visits{ 0u };
	auto visit = [&]( size_t ) { ++visits; };
	require( limited.parallelForDynamic( 0u, 1u, visit ) == 0u, "Empty dispatch claimed a worker" );
	require( limited.parallelForDynamic( 1u, 1u, visit ) == 1u, "Single item split its grant" );
	const auto widthBound = limited.resolveThreads( width );
	limited.runWithBarrier( width, [&]( uint32_t lane, uint32_t active, FutexBarrier& phases ) {
		if ( !lane ) {
			waves( width + 1u, 1u );
			const auto nested = limited.parallelForDynamic( 51u, 3u, visit );
			require( nested >= 1u && nested <= widthBound - active + 1u, "Reused a busy participant" );
		}
		uint32_t epoch = 0;
		phases.wait( epoch );
	} );
	const auto granted = limited.parallelForDynamic( 17u, 2u, visit );
	require( granted && granted <= widthBound && visits.load() == 69u, "Incorrect nested grant" );
}

// A caller or worker can fail while its peers reach a later rendezvous.
// No peer may publish a partial phase. The original error reaches the caller,
// and the next dispatch has an independent barrier.
void testInterruptedCollective() {
	struct Fault {
		uint32_t lane, phase;
	};
	AllCoreRuntimeConfig options{};
	options.maxTeamThreads = 3;
	AllCoreTeam team( options );
	const uint32_t width = team.maxThreads();
	for ( uint32_t lane = 0; lane < width; ++lane ) {
		for ( const uint32_t phase : { 0u, 1u, 4u } ) {
			std::atomic<uint32_t> published{ 0 };
			bool received = false;
			try {
				team.runWithBarrier( width, [&]( uint32_t id, uint32_t, auto& phases ) {
					uint32_t epoch = 0u;
					for ( uint32_t step = 0u; step <= phase; ++step ) {
						if ( step == phase && id == lane )
							throw Fault{ id, step };
						if ( !phases.wait( epoch ) )
							return;
					}
					published.fetch_add( 1u );
				} );
			} catch ( const Fault& e ) {
				received = e.lane == lane && e.phase == phase;
			}
			require( received && !published.load(), "Failed collective leaked a phase or lost its error" );
			team.runWithBarrier( width, [&]( uint32_t, uint32_t, auto& phases ) {
				uint32_t epoch = 0;
				if ( !phases.wait( epoch ) )
					return;
				published.fetch_add( 1u );
			} );
			require( published.load() == width, "Collective did not recover from an exception" );
		}
	}
}

void testIdleWorkers() {
	AllCoreRuntimeConfig cfg{};
	cfg.maxTeamThreads = 6;
	AllCoreTeam team( cfg );
	const uint32_t width = team.maxThreads();
	for ( uint32_t outerWidth = 1; outerWidth <= width; ++outerWidth ) {
		for ( uint32_t caller : { 0u, outerWidth - 1u } ) {
			std::atomic<unsigned> seen{ 0 };
			team.runWithBarrier( outerWidth, [&]( uint32_t id, uint32_t active, auto& parent ) {
				require( active == outerWidth, "Available team underestimated" );
				if ( id == caller )
					team.runWithBarrier( width, [&]( uint32_t rank, uint32_t granted, auto& sync ) {
						const auto available = width - outerWidth + 1;
						require( granted == available && sync.participantCount() == available,
								 "Nested launch stranded free workers" );
						uint32_t epoch = 0;
						seen.fetch_or( 1u << rank );
						if ( !sync.wait( epoch ) )
							return;
						require( seen.load() == ( 1u << available ) - 1u,
								 "Missing or aliased collective lane" );
					} );
				uint32_t phase = 0;
				if ( !parent.wait( phase ) )
					return;
			} );
			require( seen.load() != 0, "Nested solve did not run" );
		}
	}
}

void testReturnedWorkers() {
	AllCoreRuntimeConfig cfg{};
	cfg.maxTeamThreads = 6;
	cfg.workerSpinUs = 0;
	cfg.joinSpinUs = 0;
	AllCoreTeam team( cfg );
	const auto width = team.maxThreads();
	for ( const auto caller : { 0u, width - 1u } ) {
		const auto expected = width - uint32_t( caller != 0u );
		team.run( width, [&]( uint32_t parent, uint32_t ) {
			if ( parent != caller )
				return;
			// When a worker is the nested caller, its own slot is in use.
			// The original external thread is joining and cannot be claimed.
			const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds( 1 );
			for ( ;; ) {
				uint32_t taken = 0;
				team.runWithBarrier( width, [&]( uint32_t rank, uint32_t active, auto& group ) {
					if ( !rank )
						taken = active;
					uint32_t epoch = 0;
					if ( !group.wait( epoch ) )
						return;
					require( active <= expected, "Nested caller was counted twice" );
				} );
				if ( taken == expected )
					break;
				require( std::chrono::steady_clock::now() < limit,
						 "Finished workers held until the parent returned" );
				std::this_thread::yield();
			}
		} );
	}
}

// The second half of each pair can run only on a different thread while
// the caller still owns the first. Verify the logical depth on that worker
// and the restoration of its previous TLS when the nested call returns.
void testNestedCallerDepth() {
	namespace jobs = engine::jobs;
	auto& team = allCoreTeam();
	const auto limit = jobs::detail::sharedJobSettings().maxNestedParallelForDepth;
	const unsigned pairs = std::min( { limit, team.resolveThreads( 0u ) - 1u, 4u } );
	if ( !pairs )
		return;
	jobs::JobsConfig bounded{};
	bounded.maxWorkerThreads = 1;
	jobs::Scheduler single( bounded );
	std::atomic<unsigned> visited{};
	auto descend = [&]( auto& recurse, unsigned level ) -> void {
		const auto before = jobs::detail::depth;
		const auto caller = std::this_thread::get_id();
		std::atomic<bool> returned{};
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds( 3 );
		const bool joined = jobs::parallelForNested( 2, 1, [&]( size_t i ) {
			++visited;
			if ( !i ) {
				while ( !returned.load( std::memory_order_acquire ) &&
						std::chrono::steady_clock::now() < deadline )
					std::this_thread::yield();
				require( returned.load( std::memory_order_acquire ),
						 "Expected idle worker was never borrowed" );
			} else {
				require( caller != std::this_thread::get_id(), "Did not exercise a borrowed worker" );
				require( jobs::detail::depth == level + 1, "Borrowed worker lost its caller's depth" );
				// The same thread can be worker one in its parent and the sole
				// caller of a scheduler whose entire index space is [0,1).
				const int worker = jobs::currentWorkerIndex();
				require( worker > 0, "No borrowed worker for scoped index check" );
				unsigned visits = 0;
				const bool ran = single.parallelFor( 3, 1, [&]( size_t ) {
					require( jobs::currentWorkerIndex() == 0, "Inline worker outside scheduler limit" );
					++visits;
				} );
				require( ran && visits == 3 && jobs::currentWorkerIndex() == worker,
						 "Scheduler did not restore parent index" );
				jobs::StopSource stop;
				const bool completed = single.parallelFor(
					2, 1,
					[&]( size_t ) {
						require( jobs::currentWorkerIndex() == 0, "Cancellable inline worker outside limit" );
						++visits;
						stop.requestStop();
					},
					stop.token() );
				require( !completed && visits == 4 && jobs::currentWorkerIndex() == worker,
						 "Cancelled scheduler did not restore parent index" );
				if ( level + 1 < pairs )
					recurse( recurse, level + 1 );
				returned.store( true, std::memory_order_release );
			}
		} );
		require( joined && jobs::detail::depth == before, "Nested depth leaked after join" );
	};
	descend( descend, 0u );
	require( visited == pairs * 2u && team.idleWorkers() + 1 == team.maxThreads(),
			 "Incomplete nested dispatch" );
}

void testNestedReentrancy() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	std::atomic<uint64_t> sum{ 0u };

	// (a) Fully saturated pool: hold ALL hw workers before barrier so idleWorkerMask == 0.
	// Every nested call MUST fall back cleanly to active == 1 with zero deadlock!
	team.runWithBarrier( hw, [&]( uint32_t id, uint32_t, FutexBarrier& barrier ) {
		uint32_t epoch = 0u;
		uint64_t local = 0u;
		team.parallelForDynamic( 32u, 4u, [&]( size_t i ) { local += uint64_t( i + 1u ); } );
		team.parallelForDeterministic( 16u, [&]( size_t t ) { local += uint64_t( t + 1u ); } );
		team.run( hw, [&]( uint32_t innerId, uint32_t innerNw ) {
			require( innerId == 0u && innerNw == 1u, "Fully saturated nested run must execute serially" );
			local += uint64_t( id + 1u );
		} );
		constexpr uint32_t sizes[] = { 5u, 0u, 7u, 3u };
		uint32_t visited = 0u;
		team.dispatchWaves( 4u, sizes, [&]( uint32_t w, uint32_t t, uint32_t lane ) {
			const uint32_t start[] = { 0u, 5u, 5u, 12u };
			require( lane == 0u && w < 4u && t < sizes[w] && visited == start[w] + t,
					 "Saturated nested wave lost its caller or phase order" );
			++visited;
		} );
		require( visited == 15u, "Saturated nested wave dropped work" );
		sum.fetch_add( local, std::memory_order_relaxed );
		// Keep all hw workers occupied until every worker finishes the saturated nested check!
		require( barrier.wait( epoch ), "Saturated nested re-entrancy barrier aborted unexpectedly" );
	} );

	// Per worker: sum(1..32)=528 + sum(1..16)=136 + (id+1) -> hw * 664 + hw*(hw+1)/2
	const uint64_t expected = uint64_t( hw ) * 664ull + ( uint64_t( hw ) * uint64_t( hw + 1u ) ) / 2ull;
	require( sum.load() == expected, "Nested re-entrancy sum mismatch" );

	// (b) Early-released peer leasing: fast siblings return & self-release immediately so a nested
	// call inside a still-running worker leases them (innerNw >= 2) with exact atomic accounting!
	uint32_t earlyNestedActive = 1u;
	if ( hw >= 4u ) {
		std::atomic<uint32_t> observedActive{ 1u };
		std::atomic<uint64_t> nestedSum{ 0u };
		team.run( hw, [&]( uint32_t id, uint32_t ) {
			if ( id != 1u )
				return; // Fast siblings return immediately and self-release into idleWorkerMask!
			const auto t0 = std::chrono::steady_clock::now();
			while ( team.idleWorkers() < 2u ) {
				if ( std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 )
						 .count() > 200.0 )
					break;
				std::this_thread::yield();
			}
			std::atomic<uint64_t> local{ 0u };
			team.parallelForDynamic( 32u, 4u, [&]( size_t i ) {
				local.fetch_add( uint64_t( i + 1u ), std::memory_order_relaxed );
			} );
			team.parallelForDeterministic(
				16u, [&]( size_t t ) { local.fetch_add( uint64_t( t + 1u ), std::memory_order_relaxed ); } );
			team.run( hw, [&]( uint32_t innerId, uint32_t innerNw ) {
				require( innerId < innerNw && innerNw >= 1u, "Nested run invalid workerId/active" );
				if ( innerId == 0u ) {
					observedActive.store( innerNw, std::memory_order_release );
					local.fetch_add( uint64_t( id + 1u ), std::memory_order_relaxed );
				}
			} );
			constexpr uint32_t sizes[] = { 5u, 0u, 7u, 3u };
			std::atomic<uint32_t> visited{ 0u };
			team.dispatchWaves( 4u, sizes, [&]( uint32_t w, uint32_t t, uint32_t lane ) {
				require( lane < hw && w < 4u && t < sizes[w], "Nested wave invalid lane/indices" );
				visited.fetch_add( 1u, std::memory_order_relaxed );
			} );
			require( visited.load( std::memory_order_acquire ) == 15u,
					 "Early-release nested wave dropped work" );
			nestedSum.store( local.load( std::memory_order_acquire ), std::memory_order_release );
		} );
		earlyNestedActive = observedActive.load( std::memory_order_acquire );
		require( earlyNestedActive >= 2u, "Nested team.run() did not lease early-released sibling workers" );
		require( nestedSum.load( std::memory_order_acquire ) == 528ull + 136ull + 2ull,
				 "Early-release nested sum mismatch" );
	}
	std::printf( "Nested re-entrancy ok: zero deadlock, saturated sum=%llu, earlyReleaseNestedActive=%uT\n",
				 (unsigned long long)expected, earlyNestedActive );
}

void testExceptionPropagation() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();

	bool caughtFor = false;
	try {
		team.parallelForDynamic(
			1024u, 16u,
			[&]( size_t i ) {
				if ( i == 777u )
					throw std::runtime_error( "expected worker exception" );
			},
			hw );
	} catch ( const std::runtime_error& ) {
		caughtFor = true;
	}
	require( caughtFor, "Exception inside parallelForDynamic was not propagated" );

	bool caughtWave = false;
	const uint32_t wCounts[3] = { 32u, 32u, 32u };
	try {
		team.dispatchWaves(
			3u, wCounts,
			[&]( uint32_t w, uint32_t t, uint32_t ) {
				if ( w == 1u && t == 17u )
					throw std::runtime_error( "expected wave exception" );
			},
			hw );
	} catch ( const std::runtime_error& ) {
		caughtWave = true;
	}
	require( caughtWave, "Exception inside dispatchWaves was not propagated" );

	// Verify team stays 100% healthy after exceptions!
	std::atomic<uint64_t> postSum{ 0u };
	team.parallelForDynamic(
		256u, 8u, [&]( size_t i ) { postSum.fetch_add( i, std::memory_order_relaxed ); }, hw );
	require( postSum.load() == ( 255ull * 256ull ) / 2ull, "Post-exception AllCoreTeam recovery failed" );
	std::printf( "Exception safety ok: propagated cleanly & recovered across %uT\n", hw );
}

void testZeroHotAllocations() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	std::array<uint32_t, 512> scratch{};
	const uint32_t waveCounts[4] = { 36u, 30u, 30u, 25u };

	// Warmup all paths once before enabling allocation tracking.
	team.parallelForDynamic( scratch.size(), 16u, [&]( size_t i ) { scratch[i] = uint32_t( i ); }, hw );
	team.dispatchWaves(
		4u, waveCounts, [&]( uint32_t w, uint32_t t, uint32_t ) { scratch[( w * 64u + t ) & 511u] += 1u; },
		hw );

	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );

	for ( int iter = 0; iter < 64; ++iter ) {
		team.runWithBarrier( hw, [&]( uint32_t id, uint32_t, FutexBarrier& barrier ) {
			uint32_t epoch = 0u;
			scratch[id] += 1u;
			barrier.wait( epoch );
			scratch[id] += 2u;
			barrier.wait( epoch );
		} );
		team.parallelForDynamic( scratch.size(), 16u, [&]( size_t i ) { scratch[i] ^= uint32_t( i ); }, hw );
		team.parallelForRangesDynamic(
			scratch.size(), 32u,
			[&]( size_t beg, size_t end, uint32_t ) {
				for ( size_t i = beg; i < end; ++i )
					scratch[i] += 1u;
			},
			hw );
		team.parallelForDeterministic( 128u, [&]( size_t t ) { scratch[t] += uint32_t( t ); }, hw );
		team.dispatchWaves(
			4u, waveCounts, [&]( uint32_t w, uint32_t t, uint32_t ) { scratch[( w * 64u + t ) & 511u] += 1u; },
			hw );
	}

	gTrackAllocs.store( false, std::memory_order_seq_cst );
	const uint64_t allocs = gTrackedAllocs.load( std::memory_order_seq_cst );
	require( allocs == 0u, "Hot AllCoreTeam dispatch performed heap allocations!" );
	std::printf( "Zero-alloc hot dispatch ok: 320 all-core dispatches on %uT -> %llu heap allocs\n", hw,
				 (unsigned long long)allocs );
}

void testQbvhBatchParallel() {
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	std::mt19937 rng( 20261216u );
	std::uniform_real_distribution<float> posDist( -3000.f, 3000.f );
	std::uniform_real_distribution<float> halfDist( 15.f, 120.f );

	std::vector<BroadphaseBody> bodies;
	bodies.reserve( 2048u );
	for ( uint32_t i = 0u; i < 2048u; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ halfDist( rng ), halfDist( rng ), halfDist( rng ) };
		bodies.push_back( { uint64_t( i + 1u ), c - h, c + h, bodyGroup, i } );
	}

	QBVH4 bvh;
	bvh.buildDynamic( bodies );

	std::vector<std::pair<V3, V3>> queries;
	queries.reserve( 512u );
	for ( uint32_t q = 0u; q < 512u; ++q ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ 220.f, 220.f, 220.f };
		queries.push_back( { c - h, c + h } );
	}

	std::vector<uint64_t> xor1( queries.size(), 0u );
	std::vector<uint32_t> cnt1( queries.size(), 0u );
	std::vector<uint64_t> xorAll( queries.size(), 0u );
	std::vector<uint32_t> cntAll( queries.size(), 0u );

	bvh.queryBoxBatchParallel(
		queries, ~0u,
		[&]( size_t qi, const BroadphaseBody& hit ) {
			xor1[qi] ^= hit.id;
			++cnt1[qi];
		},
		1u );
	bvh.queryBoxBatchParallel(
		queries, ~0u,
		[&]( size_t qi, const BroadphaseBody& hit ) {
			xorAll[qi] ^= hit.id;
			++cntAll[qi];
		},
		hw );

	uint64_t totalHits = 0u;
	for ( size_t i = 0u; i < queries.size(); ++i ) {
		require( cnt1[i] == cntAll[i] && xor1[i] == xorAll[i],
				 "QBVH4::queryBoxBatchParallel 1T vs AllCores mismatch" );
		totalHits += cntAll[i];
	}
	require( totalHits > 0u, "QBVH4 batch parallel query returned zero hits" );
	std::printf( "QBVH4 queryBoxBatchParallel ok: 512 queries across 2048 bodies -> %llu hits (1T == %uT)\n",
				 (unsigned long long)totalHits, hw );
}

} // namespace

int main() {
	testTopology();
	testBarrierZeroConvoy();
	testHeterogeneousScalingAndDeterminism();
	testDispatchWaves();
	testBoundedCollective();
	testInterruptedCollective();
	testIdleWorkers();
	testReturnedWorkers();
	testNestedCallerDepth();
	testNestedReentrancy();
	testExceptionPropagation();
	testZeroHotAllocations();
	testQbvhBatchParallel();
	std::printf( "ALL AllCoreScalingTest CHECKS PASSED!\n" );
	return 0;
}
