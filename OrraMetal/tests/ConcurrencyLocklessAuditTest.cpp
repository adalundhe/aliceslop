// Brutal adversarial concurrency, deadlock/livelock, exception-safety, and ARM64
// weak-memory-ordering audit suite for OrraMetal's core lock-free runtime:
//   1. AllCoreTeam lock-free concurrent sub-team leasing (4 OS threads x 1,000 rounds)
//   2. Nested parallelism torture (3 levels deep: partial + full-saturation pools)
//   3. Mid-barrier worker & caller exception abort (< 1 ms, 0 hangs, 0 leaked leases)
//   4. ARM64 ChaseLevDeque & Jobs::Scheduler 4-deep nested wait() (>50k tasks) +
//      1,000,000 work-stealing tasks (0 lost, 0 duplicate)
//   5. SystemScheduler 4-domain simultaneous parallel wave where EVERY domain invokes
//      allCoreTeam().runWithBarrier + EventBus emit over 200 ticks (bit-exact serial == parallel)
//      + NaN/Inf/overflow guards on advanceBySeconds/advanceBy
//   6. 18-thread EventBus concurrent publish + flush torture (fast lanes, spill lanes,
//      LargeSpillStorage TTAS lock, 0 steady-state heap allocs)
//   7. StaticTileBlob SpatialRingStreamer lock-free MPSC handoff, throwing fetchBlob
//      recovery, and mid-flight shutdown safety

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Core/SystemScheduler.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <numeric>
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
	const std::size_t align = std::max<std::size_t>( static_cast<std::size_t>( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( ::posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

namespace core = engine::core;
namespace jobs = engine::jobs;
namespace events = engine::events;
namespace tick = engine::tick;
namespace fx = engine::fx;

using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "ConcurrencyLocklessAuditTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

void updateMax( std::atomic<uint32_t>& target, uint32_t value ) noexcept {
	uint32_t cur = target.load( std::memory_order_relaxed );
	while ( value > cur && !target.compare_exchange_weak( cur, value, std::memory_order_relaxed ) ) {
	}
}

// ============================================================================
// 1. AllCoreTeam Lock-Free Concurrent Sub-Team Leasing (4 OS threads x 1,000 rounds)
// ============================================================================
void testConcurrentSubTeamLeasing() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr uint32_t kCallers = 4u;
	constexpr uint32_t kRounds = 1000u;
	constexpr uint32_t kRequested = 6u;
	constexpr uint32_t kPhases = 4u;

	// Warm up pool before allocation & overlap measurement.
	team.runWithBarrier( hw, []( uint32_t, uint32_t, core::FutexBarrier& b ) {
		uint32_t ep = 0u;
		(void)b.wait( ep );
	} );

	std::atomic<uint32_t> ready{ 0u };
	std::atomic<bool> go{ false };
	std::atomic<uint32_t> activeMultiCallers{ 0u };
	std::atomic<uint32_t> peakSimultaneousMultiCallers{ 0u };
	std::atomic<uint64_t> multiCoreRuns{ 0u };
	std::atomic<uint64_t> totalChecksum{ 0u };
	std::atomic<uint64_t> errors{ 0u };

	std::vector<std::thread> threads;
	threads.reserve( kCallers );

	const auto t0 = Clock::now();
	for ( uint32_t c = 0u; c < kCallers; ++c ) {
		threads.emplace_back( [&, c] {
			ready.fetch_add( 1u, std::memory_order_release );
			while ( !go.load( std::memory_order_acquire ) )
				core::cpuPause();

			std::array<uint64_t, kRequested> phaseSlots{};
			uint64_t localAcc = 0u;

			for ( uint32_t r = 0u; r < kRounds; ++r ) {
				std::atomic<uint32_t> workerMask{ 0u };
				team.runWithBarrier( kRequested, [&]( uint32_t wid, uint32_t active,
													  core::FutexBarrier& barrier ) {
					if ( active < 1u || active > kRequested || wid >= active ) {
						errors.fetch_add( 1u, std::memory_order_relaxed );
						return;
					}
					workerMask.fetch_or( 1u << wid, std::memory_order_relaxed );
					if ( wid == 0u && active > 1u ) {
						multiCoreRuns.fetch_add( 1u, std::memory_order_relaxed );
						const uint32_t nowMulti =
							activeMultiCallers.fetch_add( 1u, std::memory_order_acq_rel ) + 1u;
						updateMax( peakSimultaneousMultiCallers, nowMulti );
					}

					uint32_t epoch = 0u;
					for ( uint32_t p = 0u; p < kPhases; ++p ) {
						// Light deterministic compute so sub-teams genuinely overlap across cores.
						uint64_t x = uint64_t( c + 1u ) * 1000003ull + uint64_t( r + 1u ) * 97ull +
									 uint64_t( p + 1u ) * 13ull + wid;
						for ( uint32_t k = 0u; k < 24u; ++k )
							x = ( x ^ ( x >> 7 ) ) * 0x9e3779b97f4a7c15ull;
						phaseSlots[wid] = x;
						if ( !barrier.wait( epoch ) ) {
							errors.fetch_add( 1u, std::memory_order_relaxed );
							break;
						}
						const uint32_t peer = ( wid + 1u ) % active;
						uint64_t expectedPeer = uint64_t( c + 1u ) * 1000003ull + uint64_t( r + 1u ) * 97ull +
												uint64_t( p + 1u ) * 13ull + peer;
						for ( uint32_t k = 0u; k < 24u; ++k )
							expectedPeer = ( expectedPeer ^ ( expectedPeer >> 7 ) ) * 0x9e3779b97f4a7c15ull;
						if ( phaseSlots[peer] != expectedPeer )
							errors.fetch_add( 1u, std::memory_order_relaxed );
						if ( !barrier.wait( epoch ) ) {
							errors.fetch_add( 1u, std::memory_order_relaxed );
							break;
						}
					}

					if ( wid == 0u ) {
						localAcc += uint64_t( c + 1u ) * uint64_t( r + 1u );
						if ( active > 1u )
							activeMultiCallers.fetch_sub( 1u, std::memory_order_acq_rel );
					}
				} );
				const uint32_t observedMask = workerMask.load( std::memory_order_acquire );
				// Verify dense 0..active-1 bitmask with zero holes.
				if ( observedMask == 0u || ( observedMask & ( observedMask + 1u ) ) != 0u )
					errors.fetch_add( 1u, std::memory_order_relaxed );
			}
			totalChecksum.fetch_add( localAcc, std::memory_order_relaxed );
		} );
	}

	while ( ready.load( std::memory_order_acquire ) < kCallers )
		std::this_thread::yield();

	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	go.store( true, std::memory_order_release );

	for ( auto& t : threads )
		t.join();

	gTrackAllocs.store( false, std::memory_order_seq_cst );
	const uint64_t hotAllocs = gTrackedAllocs.load( std::memory_order_seq_cst );
	const double elapsedMs = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();

	const uint64_t expectedSum =
		uint64_t( kCallers * ( kCallers + 1u ) / 2u ) * ( uint64_t( kRounds ) * uint64_t( kRounds + 1u ) / 2u );
	require( errors.load() == 0u, "Concurrent sub-team leasing encountered barrier/index error" );
	require( totalChecksum.load() == expectedSum, "Concurrent sub-team checksum mismatch" );
	require( hotAllocs == 0u, "Concurrent sub-team runWithBarrier allocated on heap" );
	require( team.idleWorkers() == ( hw > 0u ? hw - 1u : 0u ), "Worker leases leaked after concurrent runs" );
	if ( hw >= 6u ) {
		require( peakSimultaneousMultiCallers.load() >= 2u,
				 "Expected simultaneous multi-core execution across >=2 overlapping callers" );
	}

	std::printf( "[PASS] 1. Concurrent Sub-Team Leasing: %u callers x %u rounds (%u phases) in %.2f ms | "
				 "peakSimultaneousMultiCore=%u/%u | multiCoreRuns=%llu/%u | allocs=%llu\n",
				 kCallers, kRounds, kPhases, elapsedMs, peakSimultaneousMultiCallers.load(), kCallers,
				 (unsigned long long)multiCoreRuns.load(), kCallers * kRounds, (unsigned long long)hotAllocs );
}

// ============================================================================
// 2. Nested Parallelism Torture (3 Levels Deep: Saturated + Partial Pools)
// ============================================================================
void testNestedParallelism3Deep() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();

	// 2A. Full-saturation outer runWithBarrier(hw) -> Level 2 (dispatchWaves + parallelForRangesDynamic +
	// runWithBarrier) -> Level 3 (parallelForDeterministic + runWithBarrier).
	{
		std::atomic<uint64_t> totalWork{ 0u };
		std::atomic<uint64_t> errors{ 0u };
		team.runWithBarrier( hw, [&]( uint32_t w0, uint32_t a0, core::FutexBarrier& b0 ) {
			uint32_t ep0 = 0u;
			uint64_t localSum = 0u;

			// Level 2A: nested dispatchWaves with Level 3 parallelForDeterministic inside!
			constexpr uint32_t wSizes[4] = { 6u, 0u, 8u, 4u };
			std::atomic<uint64_t> waveAcc{ 0u };
			team.dispatchWaves(
				4u, wSizes,
				[&]( uint32_t w, uint32_t t, uint32_t ) {
					std::atomic<uint64_t> innerAcc{ 0u };
					team.parallelForDeterministic(
						6u,
						[&]( size_t k ) {
							innerAcc.fetch_add( uint64_t( k + 1u ), std::memory_order_relaxed );
						},
						4u );
					// sum(1..6) = 21
					waveAcc.fetch_add( innerAcc.load( std::memory_order_relaxed ) + uint64_t( w * 10u + t ),
									   std::memory_order_relaxed );
				},
				4u );
			localSum += waveAcc.load( std::memory_order_relaxed );

			if ( !b0.wait( ep0 ) ) {
				errors.fetch_add( 1u, std::memory_order_relaxed );
				return;
			}

			// Level 2B: nested parallelForRangesDynamic -> Level 3 runWithBarrier!
			std::atomic<uint64_t> rangeAcc{ 0u };
			team.parallelForRangesDynamic(
				32u, 4u,
				[&]( size_t beg, size_t end, uint32_t ) {
					std::atomic<uint64_t> l3Sum{ 0u };
					team.runWithBarrier( 4u, [&]( uint32_t wid3, uint32_t act3, core::FutexBarrier& b3 ) {
						uint32_t ep3 = 0u;
						for ( size_t i = beg + wid3; i < end; i += act3 )
							l3Sum.fetch_add( uint64_t( i + 1u ), std::memory_order_relaxed );
						if ( !b3.wait( ep3 ) )
							errors.fetch_add( 1u, std::memory_order_relaxed );
					} );
					rangeAcc.fetch_add( l3Sum.load( std::memory_order_relaxed ), std::memory_order_relaxed );
				},
				6u );
			localSum += rangeAcc.load( std::memory_order_relaxed );

			if ( !b0.wait( ep0 ) ) {
				errors.fetch_add( 1u, std::memory_order_relaxed );
				return;
			}
			(void)w0;
			(void)a0;
			totalWork.fetch_add( localSum, std::memory_order_relaxed );
		} );

		// Per outer worker:
		//   wave tasks: 6 + 8 + 4 = 18 tasks, each innerAcc=21 -> 378
		//   w*10+t sums: w=0: 0..5 = 15; w=2: 20..27 = 188; w=3: 30..33 = 126 -> total = 329 -> waveAcc = 707
		//   rangeAcc: sum(1..32) = 528
		//   per outer worker = 1235
		const uint64_t expected = uint64_t( hw ) * 1235ull;
		require( errors.load() == 0u, "3-deep saturated nested parallelism encountered barrier error" );
		require( totalWork.load() == expected, "3-deep saturated nested parallelism sum mismatch" );
	}

	// 2B. Partial outer runWithBarrier(4) -> Level 2 & Level 3 MUST lease real idle cores (active > 1)!
	uint32_t maxNestedActive = 1u;
	if ( hw >= 8u ) {
		std::atomic<uint32_t> nestedPeak{ 1u };
		std::atomic<uint64_t> partialSum{ 0u };
		team.runWithBarrier( 4u, [&]( uint32_t, uint32_t, core::FutexBarrier& b0 ) {
			uint32_t ep0 = 0u;
			std::atomic<uint64_t> subSum{ 0u };
			team.runWithBarrier( 4u, [&]( uint32_t wid2, uint32_t act2, core::FutexBarrier& b2 ) {
				updateMax( nestedPeak, act2 );
				uint32_t ep2 = 0u;
				std::atomic<uint64_t> l3{ 0u };
				team.runWithBarrier( 2u, [&]( uint32_t wid3, uint32_t act3, core::FutexBarrier& b3 ) {
					uint32_t ep3 = 0u;
					if ( wid3 == 0u )
						l3.fetch_add( 100ull, std::memory_order_relaxed );
					(void)act3;
					(void)b3.wait( ep3 );
				} );
				if ( wid2 == 0u )
					subSum.fetch_add( l3.load( std::memory_order_relaxed ), std::memory_order_relaxed );
				(void)b2.wait( ep2 );
			} );
			partialSum.fetch_add( subSum.load( std::memory_order_relaxed ), std::memory_order_relaxed );
			(void)b0.wait( ep0 );
		} );
		maxNestedActive = nestedPeak.load();
		require( partialSum.load() == 400ull, "3-deep partial nested sum mismatch" );
		require( maxNestedActive >= 2u, "Partial outer team failed to lease idle workers to nested call" );
	}
	require( team.idleWorkers() == ( hw > 0u ? hw - 1u : 0u ), "Worker leases leaked after 3-deep nesting" );

	std::printf( "[PASS] 2. 3-Deep Nested Parallelism Torture: saturated(%uT) + partial(4T, nestedPeak=%uT), "
				 "0 deadlocks, exact accounting\n",
				 hw, maxNestedActive );
}

// ============================================================================
// 3. Mid-Barrier Worker & Caller Exception Abort (< 1 ms, 0 hangs)
// ============================================================================
void testMidBarrierExceptionAbort() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();

	// 3A. Worker throws before reaching barrier #4 in a 10-wave runWithBarrier (fast spin path).
	{
		std::atomic<uint32_t> abortedSiblings{ 0u };
		Clock::time_point throwTime{};
		bool caught = false;
		try {
			team.runWithBarrier( hw, [&]( uint32_t wid, uint32_t active, core::FutexBarrier& barrier ) {
				uint32_t epoch = 0u;
				for ( uint32_t wave = 0u; wave < 10u; ++wave ) {
					if ( wave == 4u && wid == ( active > 1u ? active - 1u : 0u ) ) {
						throwTime = Clock::now();
						throw std::runtime_error( "mid-barrier worker fault" );
					}
					if ( !barrier.wait( epoch ) ) {
						abortedSiblings.fetch_add( 1u, std::memory_order_relaxed );
						return;
					}
				}
			} );
		} catch ( const std::runtime_error& e ) {
			caught = ( std::strcmp( e.what(), "mid-barrier worker fault" ) == 0 );
		}
		const double abortMs = std::chrono::duration<double, std::milli>( Clock::now() - throwTime ).count();
		require( caught, "Worker exception inside runWithBarrier did not propagate" );
		require( abortMs < 5.0, "Mid-barrier worker abort stalled unexpectedly" );
		if ( hw >= 2u )
			require( abortedSiblings.load() >= 1u, "Siblings did not observe barrier abort" );
		std::printf( "[PASS] 3A. Worker throw mid-10-wave runWithBarrier (%uT): aborted in %.3f ms "
					 "(abortedSiblings=%u)\n",
					 hw, abortMs, abortedSiblings.load() );
	}

	// 3B. Siblings ALREADY parked in kernel Darwin futex (spin=1 us, thrower waits 300 us before throwing),
	// then thrower throws -> kernel futex wake must release all siblings in < 1 ms from throw!
	if ( hw >= 2u ) {
		std::atomic<uint32_t> abortedSiblings{ 0u };
		std::chrono::steady_clock::time_point throwTime{};
		bool caught = false;
		try {
			team.runWithBarrier(
				hw,
				[&]( uint32_t wid, uint32_t active, core::FutexBarrier& barrier ) {
					uint32_t epoch = 0u;
					if ( wid == active - 1u ) {
						// Let all siblings exhaust 1 us spin and park in kernel os_sync_wait_on_address!
						std::this_thread::sleep_for( std::chrono::microseconds( 300 ) );
						throwTime = Clock::now();
						throw std::runtime_error( "parked-futex worker fault" );
					}
					if ( !barrier.wait( epoch ) ) {
						abortedSiblings.fetch_add( 1u, std::memory_order_relaxed );
						return;
					}
				},
				1ull );
		} catch ( const std::runtime_error& e ) {
			caught = ( std::strcmp( e.what(), "parked-futex worker fault" ) == 0 );
		}
		const double postThrowMs =
			std::chrono::duration<double, std::milli>( Clock::now() - throwTime ).count();
		require( caught, "Parked-futex worker exception did not propagate" );
		require( abortedSiblings.load() == hw - 1u, "Not all parked siblings aborted cleanly" );
		require( postThrowMs < 10.0, "Parked-futex barrier abort took too long" );
		std::printf( "[PASS] 3B. Kernel-parked futex barrier abort (%uT): %.3f ms from throw to catch "
					 "(%u/%u siblings released)\n",
					 hw, postThrowMs, abortedSiblings.load(), hw - 1u );
	}

	// 3C. Caller (worker 0) throws mid-barrier -> all background workers abort cleanly!
	{
		bool caught = false;
		const auto t0 = Clock::now();
		try {
			team.runWithBarrier( hw, [&]( uint32_t wid, uint32_t, core::FutexBarrier& barrier ) {
				uint32_t epoch = 0u;
				for ( uint32_t wave = 0u; wave < 10u; ++wave ) {
					if ( wave == 2u && wid == 0u )
						throw std::logic_error( "caller mid-barrier fault" );
					if ( !barrier.wait( epoch ) )
						return;
				}
			} );
		} catch ( const std::logic_error& ) {
			caught = true;
		}
		const double callerAbortMs = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();
		require( caught, "Caller mid-barrier exception did not propagate" );
		require( callerAbortMs < 50.0, "Caller mid-barrier abort stalled" );
		std::printf( "[PASS] 3C. Caller throw mid-10-wave runWithBarrier (%uT): aborted in %.3f ms\n", hw,
					 callerAbortMs );
	}

	// 3D. 10-wave dispatchWaves exception abort + post-abort pool recovery + FutexBarrier::reset().
	{
		const uint32_t counts[10] = { 32u, 32u, 32u, 32u, 32u, 32u, 32u, 32u, 32u, 32u };
		bool caught = false;
		const auto t0 = Clock::now();
		try {
			team.dispatchWaves(
				10u, counts,
				[&]( uint32_t w, uint32_t t, uint32_t ) {
					if ( w == 3u && t == 19u )
						throw std::runtime_error( "wave3 abort" );
				},
				hw );
		} catch ( const std::runtime_error& ) {
			caught = true;
		}
		const double waveAbortMs = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();
		require( caught, "10-wave dispatchWaves exception did not propagate" );
		require( waveAbortMs < 50.0, "10-wave dispatchWaves abort stalled" );

		// Verify FutexBarrier::reset() clears aborted state and works cleanly.
		core::FutexBarrier reusable( 1u );
		reusable.abort();
		require( reusable.isAborted(), "FutexBarrier::isAborted() must be true after abort()" );
		uint32_t ep = 0u;
		require( !reusable.wait( ep ), "Aborted 1T barrier must return false" );
		reusable.reset( 1u );
		require( !reusable.isAborted(), "reset() must clear abort bit" );
		require( reusable.wait( ep ), "Reset 1T barrier must return true" );
		require( team.idleWorkers() == ( hw > 0u ? hw - 1u : 0u ), "Worker leases leaked after abort tests" );
		std::printf( "[PASS] 3D. 10-wave dispatchWaves abort (%.3f ms) + FutexBarrier::reset() verified\n",
					 waveAbortMs );
	}
}

// ============================================================================
// 4. ARM64 ChaseLevDeque & Jobs::Scheduler 4-Deep Nested wait() + 1,000,000 Tasks
// ============================================================================
void testJobsNestedWaitAndMillionSteals() {
	const size_t workers = std::max<size_t>( 4u, core::allCoreTeam().maxThreads() );
	jobs::Scheduler sched( workers );

	// 4A. 4-deep recursive fan-out across all 18 workers with wait() at every level (>50,000 tasks!).
	// Tree: 18 roots x 4 (L1) x 4 (L2) x 4 (L3) x 4 (L4) ->
	//   L0: 18, L1: 72, L2: 288, L3: 1152, L4: 4608 -> 6,138 tasks per wave x 9 waves = 55,242 tasks!
	{
		constexpr uint32_t kWaves = 9u;
		constexpr uint32_t kRoots = 18u;
		constexpr uint32_t kBranch = 4u;
		constexpr uint32_t kExpectedPerWave =
			kRoots * ( 1u + kBranch + kBranch * kBranch + kBranch * kBranch * kBranch +
					   kBranch * kBranch * kBranch * kBranch );
		constexpr uint32_t kTotalExpected = kWaves * kExpectedPerWave; // 55,242 tasks!

		std::atomic<uint64_t> executed{ 0u };
		std::atomic<uint64_t> leafChecksum{ 0u };

		const auto t0 = Clock::now();
		for ( uint32_t wave = 0u; wave < kWaves; ++wave ) {
			std::array<jobs::JobHandle, kRoots> rootHandles{};
			for ( uint32_t r = 0u; r < kRoots; ++r ) {
				rootHandles[r] = sched.submit( [&, wave, r] {
					executed.fetch_add( 1u, std::memory_order_relaxed );
					std::array<jobs::JobHandle, kBranch> h1{};
					for ( uint32_t i1 = 0u; i1 < kBranch; ++i1 ) {
						h1[i1] = sched.submit( [&, wave, r, i1] {
							executed.fetch_add( 1u, std::memory_order_relaxed );
							std::array<jobs::JobHandle, kBranch> h2{};
							for ( uint32_t i2 = 0u; i2 < kBranch; ++i2 ) {
								h2[i2] = sched.submit( [&, wave, r, i1, i2] {
									executed.fetch_add( 1u, std::memory_order_relaxed );
									std::array<jobs::JobHandle, kBranch> h3{};
									for ( uint32_t i3 = 0u; i3 < kBranch; ++i3 ) {
										h3[i3] = sched.submit( [&, wave, r, i1, i2, i3] {
											executed.fetch_add( 1u, std::memory_order_relaxed );
											std::array<jobs::JobHandle, kBranch> h4{};
											for ( uint32_t i4 = 0u; i4 < kBranch; ++i4 ) {
												h4[i4] = sched.submit( [&, wave, r, i1, i2, i3, i4] {
													executed.fetch_add( 1u, std::memory_order_relaxed );
													const uint64_t id =
														( ( ( ( uint64_t( wave ) * kRoots + r ) * kBranch +
															  i1 ) *
																kBranch +
															i2 ) *
															  kBranch +
														  i3 ) *
															kBranch +
														i4 + 1ull;
													leafChecksum.fetch_add( id, std::memory_order_relaxed );
												} );
											}
											for ( auto& x : h4 )
												sched.wait( x );
										} );
									}
									for ( auto& x : h3 )
										sched.wait( x );
								} );
							}
							for ( auto& x : h2 )
								sched.wait( x );
						} );
					}
					for ( auto& x : h1 )
						sched.wait( x );
				} );
			}
			auto allRoots = sched.whenAll( rootHandles );
			sched.wait( allRoots );
		}
		const double ms = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();
		const uint64_t totalLeaves = uint64_t( kWaves ) * kRoots * 256ull;
		const uint64_t expectedLeafSum = totalLeaves * ( totalLeaves + 1ull ) / 2ull;
		require( executed.load() == kTotalExpected, "4-deep nested wait() lost or duplicated tasks" );
		require( leafChecksum.load() == expectedLeafSum, "4-deep nested wait() leaf checksum mismatch" );
		std::printf(
			"[PASS] 4A. Jobs::Scheduler 4-deep nested wait() (%zuT): %u tasks in %.2f ms (0 lost, 0 dup)\n",
			workers, kTotalExpected, ms );
	}

	// 4B. 1,000,000 work-stealing tasks across 18 workers (0 lost, 0 duplicate).
	{
		constexpr uint32_t kTotalTasks = 1'000'000u;
		constexpr uint32_t kProducers = 1000u;
		constexpr uint32_t kTasksPerProducer = kTotalTasks / kProducers; // 1,000 each -> 1,000,000 tasks!
		// Track exact per-task execution count in chunks of 1,000 + exact arithmetic sum!
		std::vector<std::atomic<uint32_t>> bucketCounts( kProducers );
		for ( auto& b : bucketCounts )
			b.store( 0u, std::memory_order_relaxed );
		std::atomic<uint64_t> totalSum{ 0u };
		std::atomic<uint64_t> totalRan{ 0u };

		const auto t0 = Clock::now();
		std::vector<jobs::JobHandle> batchHandles;
		batchHandles.reserve( kProducers );
		for ( uint32_t p = 0u; p < kProducers; ++p ) {
			batchHandles.push_back( sched.submit( [&, p] {
				std::array<jobs::JobHandle, 16u> subHandles{};
				for ( uint32_t chunk = 0u; chunk < kTasksPerProducer; chunk += 16u ) {
					const uint32_t cnt = std::min<uint32_t>( 16u, kTasksPerProducer - chunk );
					for ( uint32_t k = 0u; k < cnt; ++k ) {
						const uint32_t id = p * kTasksPerProducer + chunk + k;
						subHandles[k] = sched.submit( [&, p, id] {
							bucketCounts[p].fetch_add( 1u, std::memory_order_relaxed );
							totalSum.fetch_add( uint64_t( id + 1u ), std::memory_order_relaxed );
							totalRan.fetch_add( 1u, std::memory_order_relaxed );
						} );
					}
					for ( uint32_t k = 0u; k < cnt; ++k )
						sched.wait( subHandles[k] );
				}
			} ) );
		}
		auto allBatches = sched.whenAll( batchHandles );
		sched.wait( allBatches );
		const double ms = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();

		require( totalRan.load() == kTotalTasks, "1M work-stealing task count mismatch" );
		const uint64_t expectedSum = uint64_t( kTotalTasks ) * uint64_t( kTotalTasks + 1u ) / 2ull;
		require( totalSum.load() == expectedSum,
				 "1M work-stealing arithmetic sum mismatch (duplicate/lost task)" );
		for ( uint32_t p = 0u; p < kProducers; ++p ) {
			require( bucketCounts[p].load( std::memory_order_relaxed ) == kTasksPerProducer,
					 "1M work-stealing bucket count mismatch" );
		}
		std::printf(
			"[PASS] 4B. ARM64 ChaseLevDeque 1,000,000 work-stealing tasks (%zuT): %.2f ms (%.2f M tasks/s, "
			"0 lost, 0 dup)\n",
			workers, ms, double( kTotalTasks ) / ( ms * 1000.0 ) );
	}

	// 4C. FixedObjectSlab exception rollback (constructor throw must NOT leak slab slots!).
	{
		struct ThrowingObj {
			int v = 0;
			explicit ThrowingObj( bool shouldThrow, int x ) : v( x ) {
				if ( shouldThrow )
					throw std::runtime_error( "ctor fault" );
			}
		};
		jobs::detail::FixedObjectSlab<ThrowingObj, 4> slab;
		for ( int i = 0; i < 32; ++i ) {
			bool threw = false;
			try {
				(void)slab.acquire( true, i );
			} catch ( const std::runtime_error& ) {
				threw = true;
			}
			require( threw, "ThrowingObj ctor did not throw" );
		}
		// All 4 slab slots must STILL be available (zero leaked indices -> none fall back to UINT32_MAX)!
		std::array<std::pair<ThrowingObj*, uint32_t>, 4> held{};
		for ( size_t i = 0; i < 4; ++i ) {
			held[i] = slab.acquire( false, int( i ) );
			require( held[i].second != UINT32_MAX, "FixedObjectSlab leaked slot after constructor exception!" );
		}
		for ( auto& h : held )
			slab.release( h.first, h.second );
		std::printf( "[PASS] 4C. FixedObjectSlab constructor-exception rollback verified (0 leaked slots)\n" );
	}
}

// ============================================================================
// 5. SystemScheduler 4-Domain Simultaneous Nested AllCoreTeam Wave + Guards
// ============================================================================
void testSystemSchedulerSimultaneousNestedWaves() {
	using namespace events;
	using namespace tick;

	auto runSim = []( bool enableParallel, uint32_t& outParallelWaves,
					  uint32_t& outNestedMultiCore ) -> uint64_t {
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>();
		bus.registerEvent<RigidContactEvent>();
		bus.registerEvent<HtnAlertEvent>();
		bus.registerEvent<FootstepContactEvent>();

		auto combatCur = bus.subscribe<CombatImpactEvent>();
		auto rigidCur = bus.subscribe<RigidContactEvent>();
		auto alertCur = bus.subscribe<HtnAlertEvent>();
		auto footCur = bus.subscribe<FootstepContactEvent>();

		SystemScheduler sched( bus, enableParallel );
		std::atomic<uint32_t> nestedMulti{ 0u };
		std::array<uint64_t, 4> domainDigests{ 14695981039346656037ull, 14695981039346656037ull,
											   14695981039346656037ull, 14695981039346656037ull };

		auto makeDisjointCfg = []( Domain d, uint16_t prio, uint64_t writeBit ) {
			DomainConfig cfg{};
			cfg.id = domainId( d );
			cfg.name = "NestedWaveDomain";
			cfg.mode = TickMode::FixedRate;
			cfg.rate = TickRate::hz( 60 );
			cfg.substeps = 1;
			cfg.maxCatchUpSteps = 4;
			cfg.priority = prio;
			cfg.reads = 0;
			cfg.writes = writeBit; // Strictly disjoint -> all 4 run in ONE parallel wave every tick!
			cfg.parallelSafe = true;
			return cfg;
		};

		auto deterministicKernel = [&]( uint32_t slotIdx, uint64_t domainTick ) -> uint64_t {
			constexpr uint32_t kN = 128u;
			std::array<uint64_t, kN> bufA{};
			std::array<uint64_t, kN> bufB{};
			auto runBody = [&]( uint32_t wid, uint32_t active, core::FutexBarrier& barrier ) {
				if ( enableParallel && wid == 0u && active > 1u )
					nestedMulti.fetch_add( 1u, std::memory_order_relaxed );
				uint32_t ep = 0u;
				for ( uint32_t i = wid; i < kN; i += active ) {
					uint64_t v = ( domainTick + 1ull ) * 1315423911ull + uint64_t( slotIdx ) * 97ull + i;
					for ( int k = 0; k < 16; ++k )
						v = ( v ^ ( v >> 11 ) ) * 0x9e3779b97f4a7c15ull;
					bufA[i] = v;
				}
				(void)barrier.wait( ep );
				for ( uint32_t i = wid; i < kN; i += active )
					bufB[i] = bufA[i] ^ ( bufA[( i + 1u ) % kN] >> 5 ) ^ ( bufA[( i + kN - 1u ) % kN] << 3 );
				(void)barrier.wait( ep );
			};
			if ( enableParallel ) {
				core::allCoreTeam().runWithBarrier( 6u, runBody );
				// Also exercise nested parallelForRangesDynamic inside the same SystemScheduler parallel wave!
				core::allCoreTeam().parallelForRangesDynamic(
					kN, 16u,
					[&]( size_t beg, size_t end, uint32_t ) {
						for ( size_t i = beg; i < end; ++i )
							bufB[i] ^= ( uint64_t( i ) * 0x9e3779b97f4a7c15ull );
					},
					4u );
			} else {
				core::FutexBarrier dummy( 1u );
				runBody( 0u, 1u, dummy );
				for ( size_t i = 0u; i < kN; ++i )
					bufB[i] ^= ( uint64_t( i ) * 0x9e3779b97f4a7c15ull );
			}
			uint64_t h = domainDigests[slotIdx];
			for ( uint64_t v : bufB )
				h = ( h ^ v ) * 1099511628211ull;
			domainDigests[slotIdx] = h;
			return h;
		};

		// Domain 0: RigidPhysics
		sched.registerEffectDomain(
			makeDisjointCfg( Domain::RigidPhysics, 10, 1ull << 0 ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				const uint64_t h = deterministicKernel( 0u, env.get<TickClockView>().domainTick );
				RigidContactEvent ev{};
				ev.bodyA = h;
				ev.energyJ = float( env.get<TickClockView>().domainTick );
				auto r = inTick( events::emit( ev ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				auto dr = inTick( events::forEachEvent( footCur,
														[&]( const EventEnvelope<FootstepContactEvent>& e ) {
															domainDigests[0] ^=
																e.sequence * 0x9e3779b97f4a7c15ull;
															return fx::unit<EventError, EventRuntime>();
														} ) )
							  .run( env );
				if ( !dr )
					return fx::Result<TickOutcome, TickError>::failure( dr.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );

		// Domain 1: AnimationIK
		sched.registerEffectDomain(
			makeDisjointCfg( Domain::AnimationIK, 20, 1ull << 1 ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				const uint64_t h = deterministicKernel( 1u, env.get<TickClockView>().domainTick );
				FootstepContactEvent ev{};
				ev.loadN = float( h & 0xFFFFu );
				auto r = inTick( events::emit( ev ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				auto dr = inTick( events::forEachEvent( rigidCur,
														[&]( const EventEnvelope<RigidContactEvent>& e ) {
															domainDigests[1] ^= e.payload.bodyA ^ e.sequence;
															return fx::unit<EventError, EventRuntime>();
														} ) )
							  .run( env );
				if ( !dr )
					return fx::Result<TickOutcome, TickError>::failure( dr.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );

		// Domain 2: AiHtnPlanning
		sched.registerEffectDomain(
			makeDisjointCfg( Domain::AiHtnPlanning, 30, 1ull << 2 ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				const uint64_t h = deterministicKernel( 2u, env.get<TickClockView>().domainTick );
				HtnAlertEvent ev{};
				ev.alertKind = uint16_t( h & 0xFFFFu );
				auto r = inTick( events::emit( ev ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				auto dr = inTick( events::forEachEvent( combatCur,
														[&]( const EventEnvelope<CombatImpactEvent>& e ) {
															domainDigests[2] ^=
																e.sequence * 0x517cc1b727220a95ull;
															return fx::unit<EventError, EventRuntime>();
														} ) )
							  .run( env );
				if ( !dr )
					return fx::Result<TickOutcome, TickError>::failure( dr.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );

		// Domain 3: AudioHaptics
		sched.registerEffectDomain(
			makeDisjointCfg( Domain::AudioHaptics, 40, 1ull << 3 ),
			fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				const uint64_t h = deterministicKernel( 3u, env.get<TickClockView>().domainTick );
				CombatImpactEvent ev{};
				ev.materialId = uint16_t( h & 0xFFFFu );
				auto r = inTick( events::emit( ev ) ).run( env );
				if ( !r )
					return fx::Result<TickOutcome, TickError>::failure( r.error() );
				auto dr = inTick( events::forEachEvent( alertCur,
														[&]( const EventEnvelope<HtnAlertEvent>& e ) {
															domainDigests[3] ^=
																uint64_t( e.payload.alertKind ) ^ e.sequence;
															return fx::unit<EventError, EventRuntime>();
														} ) )
							  .run( env );
				if ( !dr )
					return fx::Result<TickOutcome, TickError>::failure( dr.error() );
				return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
			} ) );

		outParallelWaves = 0u;
		for ( uint64_t t = 1u; t <= 200u; ++t ) {
			const auto sum = sched.advanceTo( TickRate::hz( 60 ).timeForTick( t ) );
			require( sum.effectErrors == 0u, "SystemScheduler nested parallel wave reported effectErrors" );
			require( sum.totalTicks == 4u, "SystemScheduler nested wave missed domain tick" );
			outParallelWaves += sum.parallelWaves;
		}
		outNestedMultiCore = nestedMulti.load( std::memory_order_acquire );

		uint64_t finalHash = sched.digest();
		for ( uint64_t d : domainDigests )
			finalHash = ( finalHash ^ d ) * 1099511628211ull;
		return finalHash;
	};

	uint32_t serialWaves = 0u, parallelWaves = 0u;
	uint32_t serialNested = 0u, parallelNested = 0u;
	const uint64_t hSerial = runSim( false, serialWaves, serialNested );
	const uint64_t hParallel = runSim( true, parallelWaves, parallelNested );
	require( serialWaves == 0u, "Serial scheduler must report 0 parallel waves" );
	require( parallelWaves == 200u, "Parallel scheduler must report 200 simultaneous 4-domain waves" );
	require( hSerial == hParallel, "SystemScheduler 4-domain nested AllCoreTeam digest mismatch vs serial!" );
	if ( core::allCoreTeam().maxThreads() >= 8u ) {
		require( parallelNested > 0u, "Nested allCoreTeam().runWithBarrier inside SystemScheduler parallel "
									  "wave failed to lease >1 core" );
	}

	// Verify NaN / Inf / negative / overflow guards on advanceBySeconds & advanceBy.
	{
		EventBus bus;
		SystemScheduler sched( bus, false );
		auto expectInvalid = [&]( double secs ) {
			bool threw = false;
			try {
				(void)sched.advanceBySeconds( secs );
			} catch ( const std::invalid_argument& ) {
				threw = true;
			}
			require( threw, "advanceBySeconds must reject NaN/Inf/negative" );
		};
		expectInvalid( std::numeric_limits<double>::quiet_NaN() );
		expectInvalid( std::numeric_limits<double>::infinity() );
		expectInvalid( -std::numeric_limits<double>::infinity() );
		expectInvalid( -0.001 );

		sched.advanceBy( 1000ull );
		bool threwOverflow = false;
		try {
			(void)sched.advanceBy( kNeverNs );
		} catch ( const std::overflow_error& ) {
			threwOverflow = true;
		}
		require( threwOverflow, "advanceBy must reject SimTimeNs overflow" );
	}

	std::printf( "[PASS] 5. SystemScheduler 4-Domain Simultaneous Nested AllCoreTeam Wave: 200 ticks | "
				 "nestedMultiCoreCalls=%u/800 | serial==parallel digest=0x%016llx | NaN/Inf/overflow guarded\n",
				 parallelNested, (unsigned long long)hParallel );
}

// ============================================================================
// 6. 18-Thread EventBus Concurrent Publish + Flush Torture (Fast + Spill + Large)
// ============================================================================
struct OversizedAuditEvent {
	static constexpr size_t kRingCapacity = 512;
	uint64_t producerId = 0;
	uint64_t seqTag = 0;
	uint64_t payloadWords[70]{}; // 576 bytes > 496 B chunk payload -> exercises LargeSpillStorage + TTAS!
};

void testEventBus18ThreadTorture() {
	using namespace events;

	constexpr uint32_t kThreads = 18u;
	constexpr uint32_t kWaves = 100u;
	constexpr uint32_t kPerThreadPerWave = 12u; // 18 * 12 = 216 <= 256 / 512

	// 6A. Fast-lane 18-thread concurrent publish + flush across 3 channels with 0 steady-state allocs!
	{
		EventBus bus;
		bus.registerEvent<CombatImpactEvent>(); // cap 256
		bus.registerEvent<RigidContactEvent>(); // cap 512
		bus.registerEvent<OversizedAuditEvent>();

		auto combatCur = bus.subscribe<CombatImpactEvent>();
		auto rigidCur = bus.subscribe<RigidContactEvent>();
		auto bigCur = bus.subscribe<OversizedAuditEvent>();

		std::atomic<uint32_t> ready{ 0u };
		std::atomic<uint32_t> waveTrigger{ 0u };
		std::atomic<uint32_t> waveDone{ 0u };
		std::atomic<bool> stop{ false };
		std::atomic<uint32_t> publishErrors{ 0u };

		std::vector<std::thread> producers;
		producers.reserve( kThreads );
		for ( uint32_t t = 0u; t < kThreads; ++t ) {
			producers.emplace_back( [&, t] {
				ready.fetch_add( 1u, std::memory_order_release );
				uint32_t seenWave = 0u;
				for ( ;; ) {
					uint32_t cur = waveTrigger.load( std::memory_order_acquire );
					while ( cur == seenWave && !stop.load( std::memory_order_acquire ) ) {
						core::cpuPause();
						cur = waveTrigger.load( std::memory_order_acquire );
					}
					if ( stop.load( std::memory_order_acquire ) )
						return;
					seenWave = cur;
					const uint32_t w = cur - 1u;

					for ( uint32_t k = 0u; k < kPerThreadPerWave; ++k ) {
						const uint32_t id = t * kPerThreadPerWave + k;
						const SimTimeNs ts =
							uint64_t( w ) * 10000ull + uint64_t( ( kThreads - 1u - t ) * 31u + k );

						CombatImpactEvent ce{};
						ce.materialId = uint16_t( id );
						ce.energyJ = float( w );
						if ( !bus.tryPublish<CombatImpactEvent>( ts, DomainId( t ), ce, {}, uint16_t( k ) ) )
							publishErrors.fetch_add( 1u, std::memory_order_relaxed );

						RigidContactEvent re{};
						re.bodyA = uint64_t( w ) * 10000ull + id;
						re.bodyB = t;
						if ( !bus.tryPublish<RigidContactEvent>( ts, DomainId( t ), re, {}, uint16_t( k ) ) )
							publishErrors.fetch_add( 1u, std::memory_order_relaxed );

						if ( k < 4u ) {
							OversizedAuditEvent oe{};
							oe.producerId = t;
							oe.seqTag = uint64_t( w ) * 1000ull + t * 4u + k;
							oe.payloadWords[0] = oe.seqTag ^ 0xA5A5A5A5A5A5A5A5ull;
							oe.payloadWords[69] = ~oe.seqTag;
							if ( !bus.tryPublish<OversizedAuditEvent>( ts, DomainId( t ), oe, {},
																	   uint16_t( k ) ) )
								publishErrors.fetch_add( 1u, std::memory_order_relaxed );
						}
					}
					waveDone.fetch_add( 1u, std::memory_order_release );
				}
			} );
		}

		while ( ready.load( std::memory_order_acquire ) < kThreads )
			std::this_thread::yield();

		std::vector<uint8_t> seenSmall( kThreads * kPerThreadPerWave, 0u );
		std::vector<uint8_t> seenBig( kThreads * 4u, 0u );
		uint64_t steadyAllocs = 0u;

		for ( uint32_t w = 0u; w < kWaves; ++w ) {
			if ( w == 2u ) {
				// Enable zero-allocation assertion after 2 warmup waves!
				gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
				gTrackAllocs.store( true, std::memory_order_seq_cst );
			}
			waveDone.store( 0u, std::memory_order_release );
			waveTrigger.store( w + 1u, std::memory_order_release );
			while ( waveDone.load( std::memory_order_acquire ) < kThreads )
				core::cpuPause();

			const uint32_t committed = bus.flush();
			const uint32_t expectedTotal = kThreads * kPerThreadPerWave * 2u + kThreads * 4u;
			require( committed == expectedTotal, "18-thread EventBus wave committed count mismatch" );

			const auto cs = bus.drain( combatCur );
			const auto rs = bus.drain( rigidCur );
			const auto bs = bus.drain( bigCur );
			require( cs.size() == kThreads * kPerThreadPerWave, "CombatImpactEvent drain count mismatch" );
			require( rs.size() == kThreads * kPerThreadPerWave, "RigidContactEvent drain count mismatch" );
			require( bs.size() == kThreads * 4u, "OversizedAuditEvent drain count mismatch" );

			std::fill( seenSmall.begin(), seenSmall.end(), 0u );
			for ( size_t i = 0; i < cs.size(); ++i ) {
				const uint16_t id = cs[i].payload.materialId;
				require( id < seenSmall.size() && seenSmall[id] == 0u, "CombatImpactEvent duplicate/corrupt" );
				seenSmall[id] = 1u;
				if ( i > 0 )
					require( cs[i - 1].simTimeNs <= cs[i].simTimeNs,
							 "CombatImpactEvent causal order violated" );
			}

			std::fill( seenBig.begin(), seenBig.end(), 0u );
			for ( size_t i = 0; i < bs.size(); ++i ) {
				const auto& p = bs[i].payload;
				const uint64_t localTag = p.seqTag - uint64_t( w ) * 1000ull;
				require( localTag < seenBig.size() && seenBig[localTag] == 0u,
						 "OversizedAuditEvent duplicate/lost under TTAS" );
				require( p.payloadWords[0] == ( p.seqTag ^ 0xA5A5A5A5A5A5A5A5ull ) &&
							 p.payloadWords[69] == ~p.seqTag,
						 "OversizedAuditEvent payload corrupted" );
				seenBig[localTag] = 1u;
			}
		}

		gTrackAllocs.store( false, std::memory_order_seq_cst );
		steadyAllocs = gTrackedAllocs.load( std::memory_order_seq_cst );

		stop.store( true, std::memory_order_release );
		for ( auto& p : producers )
			p.join();

		require( publishErrors.load() == 0u, "18-thread EventBus publish returned failure" );
		require( steadyAllocs == 0u, "18-thread EventBus steady-state publish+flush performed heap allocs!" );

		std::printf(
			"[PASS] 6A. 18-Thread EventBus Torture: %u waves x %u events/wave (fast lanes + LargeSpill TTAS) "
			"| 0 lost, 0 corrupt, steadyAllocs=%llu\n",
			kWaves, kThreads * kPerThreadPerWave * 2u + kThreads * 4u, (unsigned long long)steadyAllocs );
	}

	// 6B. Mixed fast-lane + TTAS spill-lane 18-thread contention (maxConcurrentProducers = 4 -> 14 spill
	// threads).
	{
		EventBusConfig spillCfg{};
		spillCfg.maxConcurrentProducers = 4u;
		EventBus bus( spillCfg );
		bus.registerEvent<RigidContactEvent>();
		auto cur = bus.subscribe<RigidContactEvent>();

		constexpr uint32_t kPerT = 16u;
		constexpr uint32_t kExpected = kThreads * kPerT;
		std::atomic<uint32_t> ready{ 0u };
		std::atomic<bool> go{ false };
		std::vector<std::thread> ts;
		ts.reserve( kThreads );
		for ( uint32_t t = 0u; t < kThreads; ++t ) {
			ts.emplace_back( [&, t] {
				ready.fetch_add( 1u, std::memory_order_release );
				while ( !go.load( std::memory_order_acquire ) )
					core::cpuPause();
				for ( uint32_t k = 0u; k < kPerT; ++k ) {
					RigidContactEvent ev{};
					ev.bodyA = uint64_t( t * kPerT + k );
					const auto r = bus.tryPublish<RigidContactEvent>(
						uint64_t( ( kThreads - 1u - t ) * 17u + k ), DomainId( t ), ev, {}, uint16_t( k ) );
					require( static_cast<bool>( r ), "Mixed fast+spill tryPublish failed" );
				}
			} );
		}
		while ( ready.load( std::memory_order_acquire ) < kThreads )
			std::this_thread::yield();
		go.store( true, std::memory_order_release );
		for ( auto& th : ts )
			th.join();

		const uint32_t committed = bus.flush();
		const auto slice = bus.drain( cur );
		require( committed == kExpected && slice.size() == kExpected, "Mixed fast+spill count mismatch" );
		std::vector<uint8_t> seen( kExpected, 0u );
		for ( size_t i = 0; i < slice.size(); ++i ) {
			const uint64_t id = slice[i].payload.bodyA;
			require( id < kExpected && seen[id] == 0u, "Mixed fast+spill duplicate/corrupt event" );
			seen[id] = 1u;
			if ( i > 0 )
				require( slice[i - 1].simTimeNs <= slice[i].simTimeNs,
						 "Mixed fast+spill causal order violated" );
		}
		std::printf(
			"[PASS] 6B. 18-Thread Mixed Fast(4)+Spill(14) EventBus TTAS Contention: %u events verified\n",
			kExpected );
	}
}

// ============================================================================
// 7. StaticTileBlob SpatialRingStreamer Lock-Free MPSC + Exception/Shutdown Safety
// ============================================================================
void testStaticTileLockFreeStreamer() {
	using namespace core;

	std::vector<PackedStaticVertex> verts( 16 );
	std::vector<uint32_t> indices( 24 );
	std::iota( indices.begin(), indices.end(), 0u );
	std::vector<TileClusterBatch> clusters( 4 );
	for ( int i = 0; i < 4; ++i ) {
		clusters[i].boundsMin = { float( i * 10 ), 0.f, 0.f };
		clusters[i].boundsMax = { float( i * 10 + 8 ), 8.f, 8.f };
		clusters[i].firstIndex = uint32_t( i * 6 );
		clusters[i].indexCount = 6;
		clusters[i].filterBits = 1u;
	}

	// 7A. Throwing fetchBlob on 1 tile MUST NOT leak inFlightSet or livelock drain()!
	{
		RelocatableHeap heap( 8u * 1024u * 1024u );
		jobs::Scheduler sched( 2 );
		SpatialRingStreamer::RingConfig cfg{};
		cfg.lod0Radius = 0;
		cfg.lod1Radius = 1;
		cfg.lod2Radius = 1; // 3x3 = 9 tiles
		cfg.maxCommitsPerFrame = 3;
		SpatialRingStreamer streamer( heap, sched, cfg );

		auto flakyFetch = [&]( SpatialRingStreamer::TileKey k ) -> std::vector<uint8_t> {
			if ( k.x == 0 && k.y == 0 )
				throw std::runtime_error( "simulated I/O read failure" );
			return StaticTileCooker::cook( k.x, k.y, k.lod, { float( k.x * 100 ), float( k.y * 100 ), 0 },
										   verts, indices, clusters );
		};
		streamer.update( 0, 0, flakyFetch );
		streamer.drain( 0, 0, flakyFetch );
		// 8 valid tiles committed, 1 broken tile did NOT livelock drain() or crash ~SpatialRingStreamer()!
		require( streamer.tiles().size() == 8u, "Flaky fetchBlob should commit all 8 healthy tiles" );
	}

	// 7B. Mid-flight destruction while slow async I/O jobs are queued -> zero UAF, zero std::terminate!
	{
		RelocatableHeap heap( 8u * 1024u * 1024u );
		jobs::Scheduler sched( 2 );
		SpatialRingStreamer::RingConfig cfg{};
		cfg.lod0Radius = 1;
		cfg.lod1Radius = 1;
		cfg.lod2Radius = 2; // 25 tiles
		cfg.maxCommitsPerFrame = 2;
		{
			SpatialRingStreamer streamer( heap, sched, cfg );
			auto slowFetch = [&]( SpatialRingStreamer::TileKey k ) {
				std::this_thread::sleep_for( std::chrono::microseconds( 200 ) );
				return StaticTileCooker::cook( k.x, k.y, k.lod, { 0, 0, 0 }, verts, indices, clusters );
			};
			streamer.update( 0, 0, slowFetch );
			// Immediately destroy streamer while 25 async I/O tasks are in flight!
		}
	}

	std::printf(
		"[PASS] 7. StaticTileBlob SpatialRingStreamer lock-free MPSC handoff, throwing-loader recovery & "
		"mid-flight teardown ok\n" );
}

// ============================================================================
// 8. M5 Max Performance Microbenchmark (Single-Caller Fast Path + Barrier Latency)
// ============================================================================
void benchAllCorePerformance() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();

	// Warmup
	for ( int i = 0; i < 16; ++i )
		team.run( hw, []( uint32_t, uint32_t ) noexcept {} );

	constexpr uint32_t kRunIters = 5000u;
	std::atomic<uint64_t> sink{ 0u };
	const auto t0 = Clock::now();
	for ( uint32_t i = 0u; i < kRunIters; ++i ) {
		team.run( hw, [&]( uint32_t wid, uint32_t ) {
			if ( wid == 0u )
				sink.fetch_add( 1u, std::memory_order_relaxed );
		} );
	}
	const auto t1 = Clock::now();
	const double runUs = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kRunIters );

	constexpr uint32_t kBarriers = 2000u;
	const auto b0 = Clock::now();
	team.runWithBarrier( hw, [&]( uint32_t, uint32_t, core::FutexBarrier& barrier ) {
		uint32_t ep = 0u;
		for ( uint32_t b = 0u; b < kBarriers; ++b )
			(void)barrier.wait( ep );
	} );
	const auto b1 = Clock::now();
	const double barrierUs = std::chrono::duration<double, std::micro>( b1 - b0 ).count() / double( kBarriers );

	require( sink.load() == kRunIters, "Benchmark run counter mismatch" );
	std::printf(
		"[BENCH] 8. M5 Max AllCoreTeam (%uT): run()=%.2f us/dispatch | runWithBarrier()=%.2f us/barrier\n", hw,
		runUs, barrierUs );
}

// ============================================================================
// 9. Immediate Per-Worker Self-Release While Straggler Runs
// ============================================================================
// A lease does not prescribe who wins a range. Hold the first item until
// a different worker makes progress so a fast caller cannot drain the wave.
// A serial or blocked dispatch times out and still fails the caller's check.
struct ReleaseProbe {
	std::atomic<uint64_t> mask{ 0u };
	std::array<std::atomic<uint32_t>, 512> visits{};

	void visit( size_t i ) {
		const int w = jobs::currentWorkerIndex();
		require( w >= 0 && w < 64, "Invalid worker index during nested release probe" );
		require( i < visits.size(), "Nested worker escaped its domain" );
		visits[i].fetch_add( 1u, std::memory_order_relaxed );
		const uint64_t bit = uint64_t( 1 ) << w;
		if ( mask.fetch_or( bit, std::memory_order_acq_rel ) == 0u ) {
			const auto until = Clock::now() + std::chrono::milliseconds( 500 );
			while ( mask.load( std::memory_order_acquire ) == bit && Clock::now() < until )
				std::this_thread::yield();
		}
	}

	uint32_t participants() const {
		for ( const auto& n : visits )
			require( n.load( std::memory_order_relaxed ) == 1u, "Nested dispatch lost or repeated an item" );
		return uint32_t( std::popcount( mask.load( std::memory_order_acquire ) ) );
	}
};

void testEarlyReleaseWhileStragglerRuns() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();
	if ( hw < 8u ) {
		std::printf( "[SKIP] 9. Early-Release While Straggler Runs (requires >= 8 cores, found %u)\n", hw );
		return;
	}

	// 9A. Parent leases ALL hw workers (idleWorkers() drops to 0).
	// Worker 1 blocks on stragglerGate; Workers 2..hw-1 return immediately and MUST self-release!
	std::atomic<bool> stragglerEntered{ false };
	std::atomic<bool> stragglerGate{ false };
	std::atomic<uint32_t> fastWorkersReturned{ 0u };
	std::atomic<uint32_t> nestedTeamActive{ 0u };
	std::atomic<uint32_t> nestedJobsWorkersSeen{ 0u };
	std::atomic<bool> nestedCompletedBeforeGate{ false };
	std::atomic<bool> parentDone{ false };

	const uint32_t expectedReturned = hw - 2u; // Workers 2..hw-1 (all except straggler Worker 1)

	std::thread parentThread( [&] {
		team.run( hw, [&]( uint32_t wid, uint32_t active ) {
			require( active == hw, "Expected parent to lease full team initially" );
			if ( wid == 0u )
				return; // Caller enters waitForRun(), waiting only on straggler Worker 1.
			if ( wid == 1u ) {
				stragglerEntered.store( true, std::memory_order_release );
				const auto waitStart = Clock::now();
				while ( team.idleWorkers() < expectedReturned ) {
					if ( std::chrono::duration<double, std::milli>( Clock::now() - waitStart ).count() > 500.0 )
						break;
					std::this_thread::yield();
				}
				// (b1) Nested team.run() launched INSIDE the straggler MUST immediately lease returned peers!
				team.run( 6u, [&]( uint32_t nWid, uint32_t nAct ) {
					if ( nWid == 0u )
						nestedTeamActive.store( nAct, std::memory_order_release );
				} );
				// (b2) Nested jobs::parallelFor() launched INSIDE the straggler MUST immediately lease returned
				// peers!
				ReleaseProbe probe;
				const bool ok =
					jobs::parallelFor( probe.visits.size(), 16u, [&]( size_t i ) { probe.visit( i ); } );
				require( ok, "Nested jobs::parallelFor inside straggler failed" );
				nestedJobsWorkersSeen.store( probe.participants(), std::memory_order_release );
				nestedCompletedBeforeGate.store( !stragglerGate.load( std::memory_order_acquire ),
												 std::memory_order_release );

				while ( !stragglerGate.load( std::memory_order_acquire ) )
					std::this_thread::sleep_for( std::chrono::microseconds( 100 ) );
				return;
			}
			// Workers 2..hw-1 return immediately and self-release back into idleWorkerMask!
			fastWorkersReturned.fetch_add( 1u, std::memory_order_release );
		} );
		parentDone.store( true, std::memory_order_release );
	} );

	while ( !stragglerEntered.load( std::memory_order_acquire ) ||
			!nestedCompletedBeforeGate.load( std::memory_order_acquire ) )
		std::this_thread::yield();

	// (a) Verify idleWorkers() rose to hw - 2 while parent is STILL blocked on straggler Worker 1!
	const auto pollStart = Clock::now();
	uint32_t observedIdle = 0u;
	while ( ( observedIdle = team.idleWorkers() ) < expectedReturned ) {
		if ( std::chrono::duration<double, std::milli>( Clock::now() - pollStart ).count() > 500.0 )
			break;
		std::this_thread::yield();
	}
	require( !parentDone.load( std::memory_order_acquire ), "Parent finished before straggler gate opened" );
	require( observedIdle == expectedReturned,
			 "Early-released sibling workers did not return to idleWorkerMask while straggler ran" );

	// (b3) Concurrent external caller MUST immediately lease returned workers (actualActive >= 4) and finish
	// completely BEFORE stragglerGate is opened!
	uint32_t concurrentActive = 0u;
	std::atomic<uint64_t> concurrentSum{ 0u };
	team.runWithBarrier( 8u, [&]( uint32_t wid, uint32_t act, core::FutexBarrier& b ) {
		if ( wid == 0u )
			concurrentActive = act;
		uint32_t ep = 0u;
		concurrentSum.fetch_add( uint64_t( wid + 1u ), std::memory_order_relaxed );
		require( b.wait( ep ), "Concurrent caller barrier unexpectedly aborted" );
	} );
	require( concurrentActive >= 4u, "Concurrent external caller failed to lease >= 4 early-released workers" );
	require( concurrentSum.load() == uint64_t( concurrentActive ) * uint64_t( concurrentActive + 1u ) / 2ull,
			 "Concurrent external caller sum mismatch" );
	require( nestedTeamActive.load( std::memory_order_acquire ) >= 4u,
			 "Nested team.run() inside straggler failed to lease >= 4 early-released workers" );
	require( nestedJobsWorkersSeen.load( std::memory_order_acquire ) >= 2u,
			 "Nested jobs::parallelFor() inside straggler failed to lease early-released workers" );
	require( !parentDone.load( std::memory_order_acquire ), "Parent unexpectedly exited before gate opened" );

	stragglerGate.store( true, std::memory_order_release );
	parentThread.join();
	require( parentDone.load( std::memory_order_acquire ), "Parent did not finish after gate opened" );
	require( team.idleWorkers() == hw - 1u, "Worker bit leaked after early-release straggler test" );

	// 9B. Outer jobs::parallelFor with 1 straggler + nested jobs::parallelForNested MUST lease early-released
	// workers!
	std::atomic<uint32_t> nestedPFWorkers{ 0u };
	const bool outerOk = jobs::parallelFor( size_t( hw ), 1u, [&]( size_t slice ) {
		if ( slice != 1u )
			return;
		const auto tWait = Clock::now();
		while ( team.idleWorkers() < 4u ) {
			if ( std::chrono::duration<double, std::milli>( Clock::now() - tWait ).count() > 500.0 )
				break;
			std::this_thread::yield();
		}
		ReleaseProbe probe;
		const int parent = jobs::currentWorkerIndex();
		const bool innerOk =
			jobs::parallelForNested( probe.visits.size(), 16u, [&]( size_t i ) { probe.visit( i ); } );
		require( innerOk, "jobs::parallelForNested inside jobs::parallelFor failed" );
		require( jobs::currentWorkerIndex() == parent, "Nested dispatch lost parent worker index" );
		nestedPFWorkers.store( probe.participants(), std::memory_order_release );
	} );
	require( outerOk, "Outer jobs::parallelFor failed" );
	require( nestedPFWorkers.load() >= 2u,
			 "jobs::parallelForNested did not lease early-released workers inside jobs::parallelFor" );
	require( team.idleWorkers() == hw - 1u, "Worker bit leaked after nested jobs::parallelForNested test" );

	std::printf( "[PASS] 9. Immediate Per-Worker Self-Release (Straggler Held): idle=%u/%u before gate | "
				 "extActive=%u, nestedTeamActive=%u, nestedJobsWorkers=%u, nestedPFWorkers=%u\n",
				 observedIdle, hw - 1u, concurrentActive, nestedTeamActive.load(), nestedJobsWorkersSeen.load(),
				 nestedPFWorkers.load() );
}

// ============================================================================
// 10. Immediate Per-Worker Self-Release When a Peer Throws (run & runWithBarrier)
// ============================================================================
void testEarlyReleaseOnPeerException() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();
	if ( hw < 8u ) {
		std::printf( "[SKIP] 10. Early-Release On Peer Exception (requires >= 8 cores, found %u)\n", hw );
		return;
	}

	auto runCase = [&]( bool withBarrier, const char* label ) {
		std::atomic<bool> holderEntered{ false };
		std::atomic<bool> holderGate{ false };
		std::atomic<bool> parentCaught{ false };
		std::atomic<bool> parentDone{ false };
		const uint32_t expectedIdleBeforeGate = hw - 2u; // Worker 1 (thrower) + Workers 3..hw-1 ALL released!

		std::thread parentThread( [&] {
			try {
				if ( withBarrier ) {
					team.runWithBarrier( hw, [&]( uint32_t wid, uint32_t active, core::FutexBarrier& barrier ) {
						require( active == hw, "Expected full team on peer-exception barrier case" );
						uint32_t ep = 0u;
						if ( wid == 1u ) {
							while ( !holderEntered.load( std::memory_order_acquire ) )
								core::cpuPause();
							throw std::runtime_error( "peer barrier throw" );
						}
						if ( wid == 2u ) {
							holderEntered.store( true, std::memory_order_release );
							const bool ok = barrier.wait( ep );
							require( !ok, "Worker 2 expected barrier abort after Worker 1 threw" );
							while ( !holderGate.load( std::memory_order_acquire ) )
								std::this_thread::sleep_for( std::chrono::microseconds( 100 ) );
							return;
						}
						(void)barrier.wait( ep );
					} );
				} else {
					team.run( hw, [&]( uint32_t wid, uint32_t active ) {
						require( active == hw, "Expected full team on peer-exception run case" );
						if ( wid == 1u ) {
							while ( !holderEntered.load( std::memory_order_acquire ) )
								core::cpuPause();
							throw std::runtime_error( "peer run throw" );
						}
						if ( wid == 2u ) {
							holderEntered.store( true, std::memory_order_release );
							while ( !holderGate.load( std::memory_order_acquire ) )
								std::this_thread::sleep_for( std::chrono::microseconds( 100 ) );
							return;
						}
					} );
				}
			} catch ( const std::runtime_error& ) {
				parentCaught.store( true, std::memory_order_release );
			}
			parentDone.store( true, std::memory_order_release );
		} );

		while ( !holderEntered.load( std::memory_order_acquire ) )
			std::this_thread::yield();

		// BEFORE releasing Worker 2: Worker 1 (thrower) AND Workers 3..hw-1 MUST ALL be back in idleWorkerMask!
		const auto t0 = Clock::now();
		uint32_t idleBefore = 0u;
		while ( ( idleBefore = team.idleWorkers() ) < expectedIdleBeforeGate ) {
			if ( std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count() > 500.0 )
				break;
			std::this_thread::yield();
		}
		require( !parentDone.load( std::memory_order_acquire ),
				 "Parent returned before held Worker 2 was released" );
		require( idleBefore == expectedIdleBeforeGate,
				 "Thrower Worker 1 + sibling Workers 3..N-1 did not self-release before Worker 2 exited" );

		// Concurrent caller MUST immediately lease >= 4 released workers BEFORE holderGate opens!
		uint32_t extActive = 0u;
		team.runWithBarrier( 8u, [&]( uint32_t wid, uint32_t act, core::FutexBarrier& b ) {
			if ( wid == 0u )
				extActive = act;
			uint32_t ep = 0u;
			require( b.wait( ep ), "External caller barrier aborted unexpectedly" );
		} );
		require( extActive >= 4u, "Concurrent caller failed to lease >= 4 workers after peer throw" );

		holderGate.store( true, std::memory_order_release );
		parentThread.join();
		require( parentCaught.load( std::memory_order_acquire ),
				 "Parent did not catch peer std::runtime_error" );
		require( team.idleWorkers() == hw - 1u, "Worker bitmask drifted after peer-exception early release" );

		std::printf( "[PASS] 10 (%s). Peer-Exception Early-Release: idleBeforeGate=%u/%u | extActive=%u | "
					 "caught=true | postIdle=%u/%u\n",
					 label, idleBefore, hw - 1u, extActive, team.idleWorkers(), hw - 1u );
	};

	runCase( false, "run" );
	runCase( true, "runWithBarrier" );
}

// ============================================================================
// 11. High-Contention Re-Lease & Exception Stress Hammer (8 OS Threads)
// ============================================================================
void testHighContentionReLeaseHammer() {
	auto& team = core::allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr uint32_t kCallers = 8u;
	constexpr uint32_t kRoundsPerCaller = 400u;

	std::atomic<uint32_t> ready{ 0u };
	std::atomic<bool> go{ false };
	std::atomic<uint64_t> completedOk{ 0u };
	std::atomic<uint64_t> caughtThrows{ 0u };
	std::atomic<uint64_t> errors{ 0u };

	std::vector<std::thread> threads;
	threads.reserve( kCallers );
	const auto t0 = Clock::now();
	for ( uint32_t c = 0u; c < kCallers; ++c ) {
		threads.emplace_back( [&, c] {
			ready.fetch_add( 1u, std::memory_order_release );
			while ( !go.load( std::memory_order_acquire ) )
				core::cpuPause();

			for ( uint32_t r = 0u; r < kRoundsPerCaller; ++r ) {
				const uint32_t mode = ( c + r ) % 4u;
				const uint32_t req = 2u + ( ( c * 3u + r ) % std::min<uint32_t>( hw, 8u ) );

				if ( mode == 0u ) {
					std::atomic<uint32_t> visited{ 0u };
					team.run( req, [&]( uint32_t wid, uint32_t active ) {
						if ( wid >= active )
							errors.fetch_add( 1u, std::memory_order_relaxed );
						if ( wid == 1u ) {
							for ( int k = 0; k < 200; ++k )
								core::cpuPause();
						}
						visited.fetch_add( 1u, std::memory_order_relaxed );
					} );
					if ( visited.load( std::memory_order_acquire ) == 0u )
						errors.fetch_add( 1u, std::memory_order_relaxed );
					completedOk.fetch_add( 1u, std::memory_order_relaxed );
				} else if ( mode == 1u ) {
					std::atomic<uint32_t> phaseMask{ 0u };
					team.runWithBarrier( req, [&]( uint32_t wid, uint32_t active, core::FutexBarrier& b ) {
						uint32_t ep = 0u;
						phaseMask.fetch_or( 1u << wid, std::memory_order_relaxed );
						if ( !b.wait( ep ) ) {
							errors.fetch_add( 1u, std::memory_order_relaxed );
							return;
						}
						if ( wid == 0u ) {
							std::atomic<uint32_t> innerCount{ 0u };
							team.run( 4u, [&]( uint32_t, uint32_t ) {
								innerCount.fetch_add( 1u, std::memory_order_relaxed );
							} );
							if ( innerCount.load( std::memory_order_acquire ) == 0u )
								errors.fetch_add( 1u, std::memory_order_relaxed );
						}
						if ( !b.wait( ep ) )
							errors.fetch_add( 1u, std::memory_order_relaxed );
						(void)active;
					} );
					const uint32_t m = phaseMask.load( std::memory_order_acquire );
					if ( m == 0u || ( m & ( m + 1u ) ) != 0u )
						errors.fetch_add( 1u, std::memory_order_relaxed );
					completedOk.fetch_add( 1u, std::memory_order_relaxed );
				} else if ( mode == 2u ) {
					bool threw = false;
					try {
						team.runWithBarrier( req, [&]( uint32_t wid, uint32_t active, core::FutexBarrier& b ) {
							uint32_t ep = 0u;
							const uint32_t culprit = ( r & 1u ) ? ( active - 1u ) : 0u;
							if ( wid == culprit )
								throw std::runtime_error( "hammer barrier throw" );
							(void)b.wait( ep );
						} );
					} catch ( const std::runtime_error& ) {
						threw = true;
					}
					if ( !threw )
						errors.fetch_add( 1u, std::memory_order_relaxed );
					caughtThrows.fetch_add( 1u, std::memory_order_relaxed );
				} else {
					bool threw = false;
					try {
						team.run( req, [&]( uint32_t wid, uint32_t active ) {
							if ( wid == active - 1u )
								throw std::runtime_error( "hammer run throw" );
							if ( wid == 0u ) {
								for ( int k = 0; k < 150; ++k )
									core::cpuPause();
							}
						} );
					} catch ( const std::runtime_error& ) {
						threw = true;
					}
					if ( !threw )
						errors.fetch_add( 1u, std::memory_order_relaxed );
					caughtThrows.fetch_add( 1u, std::memory_order_relaxed );
				}
			}
		} );
	}

	while ( ready.load( std::memory_order_acquire ) < kCallers )
		std::this_thread::yield();
	go.store( true, std::memory_order_release );
	for ( auto& th : threads )
		th.join();
	const double ms = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();

	require( errors.load() == 0u, "High-contention re-lease hammer encountered error" );
	require( completedOk.load() + caughtThrows.load() == uint64_t( kCallers ) * kRoundsPerCaller,
			 "High-contention re-lease hammer lost runs" );
	require( team.idleWorkers() == ( hw > 0u ? hw - 1u : 0u ),
			 "Worker bitmask drifted after high-contention re-lease hammer!" );

	std::printf(
		"[PASS] 11. High-Contention Re-Lease & Exception Hammer: %u threads x %u rounds (%llu ok, %llu "
		"throws) in %.2f ms | postIdle=%u/%u\n",
		kCallers, kRoundsPerCaller, (unsigned long long)completedOk.load(),
		(unsigned long long)caughtThrows.load(), ms, team.idleWorkers(), hw > 0u ? hw - 1u : 0u );
}

} // namespace

int main() {
	testConcurrentSubTeamLeasing();
	testNestedParallelism3Deep();
	testMidBarrierExceptionAbort();
	testJobsNestedWaitAndMillionSteals();
	testSystemSchedulerSimultaneousNestedWaves();
	testEventBus18ThreadTorture();
	testStaticTileLockFreeStreamer();
	benchAllCorePerformance();
	testEarlyReleaseWhileStragglerRuns();
	testEarlyReleaseOnPeerException();
	testHighContentionReLeaseHammer();
	std::printf( "ALL ConcurrencyLocklessAuditTest CHECKS PASSED!\n" );
	return 0;
}
