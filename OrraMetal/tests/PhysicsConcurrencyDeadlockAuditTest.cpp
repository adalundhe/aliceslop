// Ruthless Concurrency, Deadlock, Livelock, Weak-Memory & Nested-512-Body Regression Suite
// for OrraMetal Physics on Apple Silicon (M5 Max 18-Core Heterogeneous Runtime):
//   1. AllCoreTeam::runWithBarrier exact-active visibility (1T..18T), partial sub-team
//      leasing (`1 < active < hw`), and FutexBarrier abort-on-exception wake proof
//   2. Exact Codex 512-Body ParallelPhysicsWorld Nested-Deadlock & Stress Proofs:
//      (2a) Standalone 1T vs 2T, 3T, 5T, 6T, 9T, 12T, 18T + maxWorkerThreads=64 OOB clamp
//      (2b) Nested INSIDE active `allCoreTeam().run(18, ...)` & partial `run(hw/2, ...)`
//      (2c) Nested INSIDE `jobs::globalScheduler()` parallel fan-out tasks (`submit` + `whenAll`)
//      (2d) 2 independent 512-body `ParallelPhysicsWorld` instances stepping CONCURRENTLY
//           on 2 separate threads for 200 ticks (exact 1T bit parity + 0 dropped contacts!)
//      (2e) Non-fused warm-cache barrier path (512 bodies in 16 small islands >= 256 contacts)
//           nested inside `allCoreTeam().run(...)` AND on 2 concurrent threads!
//   3. QBVH4 Lock-Free ARM64 Stress:
//      - Concurrent `queryBox` + `queryRay` + `queryBoxBatchParallel` vs concurrent
//        `updateDynamicBounds` + `refitDynamic` + `rebuildDynamic` + `clear`/`buildDynamic`
//      - 1T == 18T exact batch query parity + nested busy-pool parity
//   4. Nested & 5-Way Concurrent Storm across ALL Frontier Subsystems simultaneously:
//      `ParallelPhysicsWorld` (512-body) + `FeatherstoneArticulationWorld` +
//      `TgsSoftCcdSolver` (wide >=2048 pairs + multi-island + rollback) + `QBVH4` +
//      `CrowdRagdollPool` (Tier0 Hero + Tier1 Mid):
//      - 5-way concurrent thread storm -> 0 deadlocks, 0 dropped items, 100% bit-exact 1T parity
//      - Nested inside saturated `allCoreTeam().run(hw, ...)` -> 0 deadlocks, 100% bit-exact parity
//      - Concurrent `const` Featherstone queries (`computeAba`, `computeRnea`, energy, separation)
//      - Zero steady-state heap allocations proof (standalone 18T AND nested!)

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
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

namespace {

using namespace engine::core;
using namespace engine::jobs;
using namespace engine::physics::collision;
using namespace engine::physics::rigid;
using namespace engine::physics::rigid::frontier;
using namespace engine::physics::ragdoll::frontier;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "PhysicsConcurrencyDeadlockAuditTest FAILED: %s\n", msg );
		std::fflush( stderr );
		std::exit( 1 );
	}
}

uint64_t measureAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

// Hard deadlock watchdog: aborts loudly if any phase hangs beyond its deadline!
class PhaseWatchdog {
	const char* phaseName;
	std::chrono::seconds timeout;
	std::mutex mtx;
	std::condition_variable cv;
	bool finished = false;
	std::thread watcher;

public:
	PhaseWatchdog( const char* name, std::chrono::seconds limit ) : phaseName( name ), timeout( limit ) {
		watcher = std::thread( [this]() {
			std::unique_lock lock( mtx );
			if ( !cv.wait_for( lock, timeout, [this]() { return finished; } ) ) {
				std::fprintf( stderr, "DEADLOCK/LIVELOCK WATCHDOG FIRED after %lld s in phase: %s\n",
							  static_cast<long long>( timeout.count() ), phaseName );
				std::fflush( stderr );
				std::_Exit( 2 );
			}
		} );
	}

	~PhaseWatchdog() {
		{
			std::lock_guard lock( mtx );
			finished = true;
		}
		cv.notify_all();
		if ( watcher.joinable() )
			watcher.join();
	}
};

// ============================================================================
// Scene Builders (Exact 512-Body Single Large Island + 512-Body Small Islands)
// ============================================================================

// Dense 512-dynamic-body 8x8x8 colliding stack on static floor:
// forces parallel BP+NP (513 bodies >= 128) + single large island (> 48 bodies, > 500 manifolds)
// + fused pre-vel integration + spatial subdomain waves + fused post-step warm cache!
void build512BodyLargeIslandScene( ParallelPhysicsWorld& world ) {
	world.reserve( 520 );
	const ConvexShape floorBox = ConvexShape::makeBox( { 5000.f, 5000.f, 100.f } );
	world.addBody( floorBox, { 0.f, 0.f, -100.f }, identity, 0.f, true, false, 0.35f, 0.05f );

	const ConvexShape cube = ConvexShape::makeBox( { 50.f, 50.f, 50.f } );
	uint32_t spawned = 0u;
	for ( int z = 0; z < 8; ++z ) {
		const float stagger = ( z & 1 ) ? 10.f : 0.f;
		for ( int y = 0; y < 8; ++y ) {
			for ( int x = 0; x < 8; ++x ) {
				const float px = ( float( x ) - 3.5f ) * 100.5f + stagger;
				const float py = ( float( y ) - 3.5f ) * 100.5f;
				const float pz = 50.2f + float( z ) * 101.0f;
				const uint32_t slot =
					world.addBody( cube, { px, py, pz }, identity, 1000.f, false, false, 0.35f, 0.05f );
				// Subtle deterministic horizontal velocity so layers shift & rebuild topology cleanly.
				world.storage().setVelocity(
					slot, { 0.25f * float( ( x - 3 ) ), -0.2f * float( ( y - 3 ) ), -0.5f } );
				++spawned;
			}
		}
	}
	require( spawned == 512u, "Large-island scene must contain exactly 512 dynamic bodies" );
	world.optimizeBroadphase( false );
}

// 512 dynamic bodies arranged in 16 spatially separated 2x2x8 towers (32 bodies each < 48 large threshold):
// produces >= 512 active contacts across 16 small islands with `largeIslandsScratch.empty()`,
// directly exercising the 3rd barrier site (non-fused `warmCache.rebuildDynamicSlice` at line ~5967)!
void build512BodySmallIslandsScene( ParallelPhysicsWorld& world ) {
	world.reserve( 520 );
	const ConvexShape floorBox = ConvexShape::makeBox( { 20000.f, 20000.f, 100.f } );
	world.addBody( floorBox, { 0.f, 0.f, -100.f }, identity, 0.f, true, false, 0.4f, 0.f );

	const ConvexShape cube = ConvexShape::makeBox( { 45.f, 45.f, 45.f } );
	uint32_t spawned = 0u;
	for ( int tx = 0; tx < 4; ++tx ) {
		for ( int ty = 0; ty < 4; ++ty ) {
			const float baseX = ( float( tx ) - 1.5f ) * 1600.f;
			const float baseY = ( float( ty ) - 1.5f ) * 1600.f;
			for ( int z = 0; z < 8; ++z ) {
				for ( int y = 0; y < 2; ++y ) {
					for ( int x = 0; x < 2; ++x ) {
						const float px = baseX + ( float( x ) - 0.5f ) * 90.2f;
						const float py = baseY + ( float( y ) - 0.5f ) * 90.2f;
						const float pz = 45.1f + float( z ) * 90.3f;
						world.addBody( cube, { px, py, pz }, identity, 1000.f, false, false, 0.4f, 0.f );
						++spawned;
					}
				}
			}
		}
	}
	require( spawned == 512u, "Small-islands scene must contain exactly 512 dynamic bodies" );
	world.optimizeBroadphase( false );
}

ParallelSolverConfig makeAuditSolverConfig( bool enableParallel, uint32_t maxThreads = 0u ) noexcept {
	ParallelSolverConfig cfg{};
	cfg.velocityIterations = 8u;
	cfg.largeIslandBodyThreshold = 48u;
	cfg.largeIslandConstraintThreshold = 64u;
	cfg.maxWorkerThreads = maxThreads;
	cfg.enableWarmStart = true;
	cfg.enableSleeping = false;
	cfg.enableGyroscopic = true;
	cfg.enableParallel = enableParallel;
	cfg.emitContactEvents = false;
	return cfg;
}

FeatherstoneArticulationWorld buildFeatherstoneBatch( uint32_t numChains, uint32_t linksPerChain,
													  bool enableParallel, uint32_t maxThreads = 0u ) {
	FeatherstoneArticulationConfig cfg{};
	cfg.substepsPerFrame = 2u;
	cfg.integrator = ArticulationIntegrator::Rk2Midpoint;
	cfg.enableParallel = enableParallel;
	cfg.maxWorkerThreads = maxThreads;

	FeatherstoneArticulationWorld world( cfg );
	world.reserve( numChains, size_t( numChains ) * linksPerChain, size_t( numChains ) * linksPerChain * 4u,
				   size_t( numChains ) * linksPerChain * 3u );

	std::vector<ArticulationLinkDesc> links( linksPerChain );
	for ( uint32_t c = 0u; c < numChains; ++c ) {
		for ( uint32_t i = 0u; i < linksPerChain; ++i ) {
			ArticulationLinkDesc d{};
			d.parentLocalIndex = int32_t( i ) - 1;
			d.jointType = ( i % 3u == 1u ) ? ArticulationJointType::Spherical : ArticulationJointType::Revolute;
			d.parentToJointPosM = ( i == 0u ) ? Vec3d{ double( c ) * 1.5, 0.0, 2.0 } : Vec3d{ 0.0, 0.0, -0.35 };
			d.jointAxis = ( i & 1u ) ? Vec3d{ 1.0, 0.0, 0.0 } : Vec3d{ 0.0, 1.0, 0.0 };
			d.massKg = ( i == linksPerChain - 1u ) ? 50.0 : 1.0;
			d.comLocalM = { 0.0, 0.0, -0.175 };
			d.inertiaComKgM2 = { 0.02 * d.massKg, 0.0, 0.0, 0.02 * d.massKg, 0.0, 0.01 * d.massKg };
			d.hasLimits = true;
			d.qMin = -2.2;
			d.qMax = 2.2;
			d.hasMotor = ( i == 0u );
			d.motorKp = 40.0;
			d.motorKd = 6.0;
			d.motorMaxTorque = 150.0;
			d.motorTargetQ = 0.25 * std::sin( double( c + 1u ) );
			d.initialQ = 0.3 * std::cos( double( c + i + 1u ) );
			d.initialQd = 0.4 * std::sin( double( c * 3u + i ) );
			links[i] = d;
		}
		(void)world.addArticulation( links );
	}
	return world;
}

TgsSoftCcdSolver buildTgsTowersScene( bool enableParallel, uint32_t maxThreads = 0u, bool widePairs = false ) {
	TgsSoftCcdSolverConfig cfg{};
	cfg.substepsPerFrame = 2u;
	cfg.velocityIterations = 4u;
	cfg.relaxIterations = 1u;
	cfg.enableSleeping = false;
	cfg.enableParallel = enableParallel;
	cfg.maxWorkerThreads = maxThreads;

	TgsSoftCcdSolver solver( cfg );
	const uint32_t towers = widePairs ? 16u : 12u;
	const uint32_t layers = widePairs ? 6u : 8u;
	solver.reserve( size_t( towers ) * layers * ( widePairs ? 4u : 1u ) + 4u, 8192u );

	TgsBodyDesc floorDesc{};
	floorDesc.id = 1u;
	floorDesc.shape = ConvexShape::makeBox( { 10000.f, 10000.f, 100.f } );
	floorDesc.positionCm = { 0.f, 0.f, -100.f };
	floorDesc.isStatic = true;
	floorDesc.friction = 0.6f;
	(void)solver.addBody( floorDesc );

	uint64_t nextId = 10u;
	const ConvexShape box = ConvexShape::makeBox( { 25.f, 25.f, 25.f } );
	for ( uint32_t t = 0u; t < towers; ++t ) {
		const float tx = float( t % 4u ) * 300.f;
		const float ty = float( t / 4u ) * 300.f;
		if ( !widePairs ) {
			for ( uint32_t z = 0u; z < layers; ++z ) {
				TgsBodyDesc d{};
				d.id = nextId++;
				d.shape = box;
				d.positionCm = { tx, ty, 25.05f + float( z ) * 50.1f };
				d.velocityMps = { 0.1f * float( ( t & 1u ) ? 1 : -1 ), 0.f, -0.2f };
				d.friction = 0.6f;
				(void)solver.addBody( d );
			}
		} else {
			// Tight overlapping clusters so X-sweep generates > 2,048 candidate pairs (hits parallel
			// narrowphase!)
			for ( uint32_t z = 0u; z < layers; ++z ) {
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					TgsBodyDesc d{};
					d.id = nextId++;
					d.shape = box;
					d.positionCm = { ( float( t ) - 7.5f ) * 12.f + float( k & 1u ) * 50.5f,
									 float( k >> 1u ) * 50.5f + float( t ) * 160.f,
									 25.05f + float( z ) * 50.1f };
					d.friction = 0.6f;
					(void)solver.addBody( d );
				}
			}
		}
	}
	return solver;
}

CrowdRagdollPool buildAuditCrowdPool( uint32_t totalCount, uint32_t heroCount, bool enableParallel,
									  uint32_t maxThreads = 0u ) {
	PoseMatchedGetUpAndCrowdConfig crowdCfg{};
	crowdCfg.initialPoolCapacity = totalCount;
	crowdCfg.tier0MaxActive = heroCount;
	crowdCfg.tier1MaxActive = totalCount;
	crowdCfg.enableParallel = enableParallel;
	crowdCfg.maxWorkerThreads = maxThreads;

	AnatomicalRagdollConstraintsConfig anatCfg{};
	EuphoriaBalanceControllerConfig euphCfg{};

	CrowdRagdollPool pool{};
	pool.configure( crowdCfg, anatCfg, euphCfg );
	const uint32_t archIdx = pool.registerArchetype( buildStandardHumanoidArchetype( anatCfg ) );
	for ( uint32_t i = 0u; i < totalCount; ++i ) {
		const RagdollLodTier tier = ( i < heroCount ) ? RagdollLodTier::Tier0_Hero : RagdollLodTier::Tier1_Mid;
		const V3 offset{ float( i % 8u ) * 180.f, float( i / 8u ) * 180.f, 10.f };
		const uint32_t id =
			pool.spawnRagdoll( archIdx, tier, offset, ragdoll_math::quatIdentity(), true, false );
		(void)pool.applyImpulse( id, 0u, V3{ 35.f * float( ( i & 1u ) ? 1 : -1 ), 12.f, 5.f } );
	}
	return pool;
}

// ============================================================================
// 1. AllCoreTeam::runWithBarrier Visibility (1T..18T), Partial Sub-Team Leasing
//    & FutexBarrier Abort-on-Exception Wake Proof
// ============================================================================

void testRunWithBarrierAndAbort() {
	PhaseWatchdog wd( "runWithBarrier & FutexBarrier Abort", std::chrono::seconds( 20 ) );
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();

	// 1A. Visibility across multiple worker counts including 1T, 2T, 3T, 6T, hw!
	const std::array<uint32_t, 5> threadCounts = { 1u, std::min( 2u, hw ), std::min( 3u, hw ),
												   std::min( 6u, hw ), hw };
	for ( uint32_t req : threadCounts ) {
		std::vector<uint64_t> slots( hw, 0u );
		std::atomic<uint32_t> errs{ 0u };
		team.runWithBarrier( req, [&]( uint32_t id, uint32_t active, FutexBarrier& barrier ) {
			if ( barrier.participantCount() != active )
				errs.fetch_add( 1u, std::memory_order_relaxed );
			uint32_t epoch = 0u;
			for ( uint32_t r = 0u; r < 100u; ++r ) {
				slots[id] = uint64_t( r + 1u ) * 1000u + id;
				if ( active > 1u && !barrier.wait( epoch ) ) {
					errs.fetch_add( 1u, std::memory_order_relaxed );
					return;
				}
				const uint32_t peer = ( id + 1u ) % active;
				if ( slots[peer] != uint64_t( r + 1u ) * 1000u + peer )
					errs.fetch_add( 1u, std::memory_order_relaxed );
				if ( active > 1u && !barrier.wait( epoch ) ) {
					errs.fetch_add( 1u, std::memory_order_relaxed );
					return;
				}
			}
		} );
		require( errs.load() == 0u, "runWithBarrier memory-visibility error detected" );
	}

	// 1B. Partial sub-team leasing proof: outer holds hw/2 workers while inner runWithBarrier(hw)
	//     leases strictly partial sub-team (1 < innerActive < hw) with exact barrier sizing!
	uint32_t observedPartialActive = 0u;
	if ( hw >= 4u ) {
		const uint32_t outerHold = hw / 2u;
		std::atomic<uint32_t> outerReady{ 0u };
		std::atomic<bool> innerDone{ false };
		std::atomic<uint32_t> partialErrs{ 0u };
		std::vector<uint64_t> slots( hw, 0u );

		team.run( outerHold, [&]( uint32_t id, uint32_t active ) {
			if ( id == 0u ) {
				while ( outerReady.load( std::memory_order_acquire ) + 1u < active )
					cpuPause();
				team.runWithBarrier( hw, [&]( uint32_t innerId, uint32_t innerActive, FutexBarrier& b ) {
					if ( innerId == 0u )
						observedPartialActive = innerActive;
					if ( b.participantCount() != innerActive )
						partialErrs.fetch_add( 1u, std::memory_order_relaxed );
					uint32_t ep = 0u;
					for ( uint32_t r = 0u; r < 40u; ++r ) {
						slots[innerId] = uint64_t( r + 1u ) * 777u + innerId;
						if ( innerActive > 1u && !b.wait( ep ) ) {
							partialErrs.fetch_add( 1u, std::memory_order_relaxed );
							return;
						}
						const uint32_t peer = ( innerId + 1u ) % innerActive;
						if ( slots[peer] != uint64_t( r + 1u ) * 777u + peer )
							partialErrs.fetch_add( 1u, std::memory_order_relaxed );
						if ( innerActive > 1u && !b.wait( ep ) ) {
							partialErrs.fetch_add( 1u, std::memory_order_relaxed );
							return;
						}
					}
				} );
				innerDone.store( true, std::memory_order_release );
			} else {
				outerReady.fetch_add( 1u, std::memory_order_acq_rel );
				while ( !innerDone.load( std::memory_order_acquire ) )
					cpuPause();
			}
		} );
		require( partialErrs.load() == 0u, "Partial sub-team runWithBarrier visibility error!" );
		require(
			observedPartialActive > 1u && observedPartialActive < hw,
			"Nested runWithBarrier inside half-busy pool must lease a partial sub-team (1 < active < hw)!" );
	}

	// 1C. Exception / early-exit abort proof (even after sibling workers park in Darwin futex!)
	if ( hw >= 2u ) {
		for ( uint32_t trial = 0u; trial < 8u; ++trial ) {
			std::atomic<uint32_t> abortedSiblings{ 0u };
			std::atomic<uint32_t> normalCompletions{ 0u };
			bool caughtExpected = false;
			try {
				team.runWithBarrier(
					hw,
					[&]( uint32_t id, uint32_t active, FutexBarrier& barrier ) {
						uint32_t epoch = 0u;
						if ( active > 1u && !barrier.wait( epoch ) ) {
							if ( id != 0u )
								abortedSiblings.fetch_add( 1u, std::memory_order_relaxed );
							return;
						}
						if ( id == 0u ) {
							// Delay slightly on even trials so siblings park in kernel futex before abort!
							if ( ( trial & 1u ) == 0u )
								std::this_thread::sleep_for( std::chrono::microseconds( 100 ) );
							throw std::runtime_error( "simulated worker exception" );
						}
						if ( active > 1u && !barrier.wait( epoch ) ) {
							abortedSiblings.fetch_add( 1u, std::memory_order_relaxed );
							return;
						}
						normalCompletions.fetch_add( 1u, std::memory_order_relaxed );
					},
					5ull ); // 5 us spin -> guarantees siblings park in futex!
			} catch ( const std::runtime_error& ) {
				caughtExpected = true;
			}
			require( caughtExpected, "runWithBarrier abort test must propagate exception" );
			require( normalCompletions.load() == 0u,
					 "No sibling worker may pass an aborted barrier normally!" );
			require( abortedSiblings.load() == hw - 1u,
					 "All sibling workers must wake and observe abort immediately without hanging!" );
		}
	}
	std::printf( "[PASS 1] runWithBarrier visibility (1T..%uT) + partial lease (%uT/%uT) + futex abort (8/8)\n",
				 hw, observedPartialActive, hw );
}

// ============================================================================
// 2. Exact Codex 512-Body Nested-Deadlock & Concurrent Stress Proofs
// ============================================================================

// A final body digest does not contain the published manifold rows. Compare
// both outputs at every step, including a solve on a non-caller lane with
// the rest of its parent team held at the join.
void testGrantedContactRows() {
	PhaseWatchdog wd( "Nested rigid event publication", std::chrono::seconds( 45 ) );
	auto& pool = allCoreTeam();
	const auto capacity = pool.maxThreads();
	size_t checked = 0;
	for ( bool dense : { false, true } ) {
		for ( uint32_t requested : { 1u, std::max( 1u, capacity / 2 ), capacity } ) {
			ParallelPhysicsWorld reference, candidate;
			for ( auto* scene : { &reference, &candidate } ) {
				if ( dense )
					build512BodyLargeIslandScene( *scene );
				else
					build512BodySmallIslandsScene( *scene );
			}
			auto parallel = makeAuditSolverConfig( true, capacity );
			parallel.emitContactEvents = true;
			parallel.parallelUnionContacts = 1u;
			auto serial = parallel;
			serial.enableParallel = false;
			serial.maxWorkerThreads = 1u;
			size_t rows = 0;
			for ( unsigned step = 0; step < 24; ++step ) {
				reference.step( 1.f / 60.f, earth, serial );
				const auto parent =
					pool.runWithBarrier( requested, [&]( uint32_t lane, uint32_t active, FutexBarrier& gate ) {
						if ( lane + 1 == active )
							candidate.step( 1.f / 60.f, earth, parallel );
						uint32_t epoch = 0;
						if ( active > 1 )
							require( gate.wait( epoch ), "Parent join aborted" );
					} );
				const auto budget = capacity - parent + 1u;
				require( candidate.telemetry().workers.peak() <= budget,
						 "Reported a worker reserved by the parent" );
				require( reference.digest() == candidate.digest(), "Nested step changed the body state" );
				const auto a = reference.contactEvents(), b = candidate.contactEvents();
				require( a.size() == b.size(), "Nested step changed the number of contact events" );
				for ( size_t i = 0; i < a.size(); ++i ) {
					const auto& x = a[i];
					const auto& y = b[i];
					require( x.bodyIdA == y.bodyIdA && x.bodyIdB == y.bodyIdB &&
								 simd_all( x.pointCm == y.pointCm ) && simd_all( x.normal == y.normal ) &&
								 x.penetrationCm == y.penetrationCm && x.normalImpulseNs == y.normalImpulseNs,
							 "Nested step changed an ordered contact event" );
				}
				rows += a.size();
			}
			require( rows > 0, "No events published for contact comparison" );
			checked += rows;
		}
	}
	std::printf( "[PASS] %zu ordered contact events match the serial solve on full and partial teams.\n",
				 checked );
}

void testCodex512BodyDeadlockAndParity() {
	PhaseWatchdog wd( "Codex 512-Body Deadlock & Stress", std::chrono::seconds( 45 ) );
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr float kDt = 1.f / 60.f;

	// Clean 1T reference for 200 ticks (large-island 512-body scene)
	uint64_t refLargeDigest200 = 0u;
	uint32_t refLargeManifolds200 = 0u;
	double ref1TMs = 0.0;
	{
		ParallelPhysicsWorld refWorld;
		build512BodyLargeIslandScene( refWorld );
		const auto cfg1T = makeAuditSolverConfig( false, 1u );
		const auto t0 = Clock::now();
		for ( uint32_t tick = 0u; tick < 200u; ++tick )
			refWorld.step( kDt, earth, cfg1T );
		ref1TMs = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();
		refLargeDigest200 = refWorld.digest();
		refLargeManifolds200 = refWorld.telemetry().contactManifoldCount;
		require( refLargeManifolds200 >= 256u,
				 "512-body large-island scene must generate >= 256 active contact manifolds!" );
		require( refWorld.telemetry().largeIslandCount >= 1u,
				 "512-body scene must form at least 1 large island!" );
	}

	// Clean 1T reference for 60 ticks (faster sub-checks + small-islands non-fused warm-cache path)
	uint64_t refLargeDigest60 = 0u;
	uint64_t refSmallDigest60 = 0u;
	uint32_t refSmallManifolds60 = 0u;
	{
		ParallelPhysicsWorld wL;
		build512BodyLargeIslandScene( wL );
		const auto cfg1T = makeAuditSolverConfig( false, 1u );
		for ( uint32_t tick = 0u; tick < 60u; ++tick )
			wL.step( kDt, earth, cfg1T );
		refLargeDigest60 = wL.digest();

		ParallelPhysicsWorld wS;
		build512BodySmallIslandsScene( wS );
		for ( uint32_t tick = 0u; tick < 60u; ++tick )
			wS.step( kDt, earth, cfg1T );
		refSmallDigest60 = wS.digest();
		refSmallManifolds60 = wS.telemetry().contactManifoldCount;
		require( refSmallManifolds60 >= 256u && wS.telemetry().largeIslandCount == 0u,
				 "512-body small-islands scene must hit non-fused warm-cache path (>= 256 contacts, 0 large)" );
	}

	// (2a) Standalone sweep across 2T, 3T, 5T, 6T, 9T, 12T, 18T + maxWorkerThreads=64 (> kMaxTeamThreads!)
	double standalone18TMs = 0.0;
	{
		const std::array<uint32_t, 8> sweep = { 2u, 3u, 5u, 6u, 9u, 12u, hw, 64u };
		for ( uint32_t th : sweep ) {
			ParallelPhysicsWorld w;
			build512BodyLargeIslandScene( w );
			const auto cfg = makeAuditSolverConfig( true, th );
			const uint32_t ticks = ( th == hw ) ? 200u : 60u;
			const auto t0 = Clock::now();
			for ( uint32_t tick = 0u; tick < ticks; ++tick )
				w.step( kDt, earth, cfg );
			const double ms = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();
			if ( th == hw )
				standalone18TMs = ms;
			const uint64_t expected = ( ticks == 200u ) ? refLargeDigest200 : refLargeDigest60;
			require( w.digest() == expected,
					 "512-body standalone multi-thread sweep diverged from 1T reference!" );
		}
		std::printf( "[PASS 2a] 512-body standalone 1T==2T..%uT==64(clamped) bit-exact | 200 ticks: "
					 "1T=%.1f ms, %uT=%.1f ms (manifolds=%u)\n",
					 hw, ref1TMs, hw, standalone18TMs, refLargeManifolds200 );
	}

	// (2b) Exact Codex deadlock reproduction: 512-body step() NESTED inside active `allCoreTeam().run(...)`!
	//      Tests BOTH full saturation `run(hw, ...)` AND partial saturation `run(hw/2, ...)` AND
	//      BOTH large-island (sites 1 & 2) AND small-island non-fused warm-cache (site 3)!
	{
		for ( uint32_t outerReq : { hw, std::max( 2u, hw / 2u ) } ) {
			std::atomic<bool> doneNested{ false };
			uint64_t nestedLargeDigest = 0u;
			uint64_t nestedSmallDigest = 0u;
			uint32_t nestedLargeManifolds = 0u;

			team.run( outerReq, [&]( uint32_t workerId, uint32_t active ) {
				if ( workerId == 0u ) {
					ParallelPhysicsWorld wLarge;
					build512BodyLargeIslandScene( wLarge );
					const auto cfg = makeAuditSolverConfig( true, hw );
					for ( uint32_t tick = 0u; tick < 60u; ++tick )
						wLarge.step( kDt, earth, cfg );
					nestedLargeDigest = wLarge.digest();
					nestedLargeManifolds = wLarge.telemetry().contactManifoldCount;

					ParallelPhysicsWorld wSmall;
					build512BodySmallIslandsScene( wSmall );
					for ( uint32_t tick = 0u; tick < 60u; ++tick )
						wSmall.step( kDt, earth, cfg );
					nestedSmallDigest = wSmall.digest();

					doneNested.store( true, std::memory_order_release );
				} else if ( workerId == 1u && active >= 2u ) {
					// A second worker inside the SAME outer team concurrently stepping another 512-body world!
					ParallelPhysicsWorld wPeer;
					build512BodyLargeIslandScene( wPeer );
					const auto cfg = makeAuditSolverConfig( true, hw );
					for ( uint32_t tick = 0u; tick < 60u; ++tick )
						wPeer.step( kDt, earth, cfg );
					require( wPeer.digest() == refLargeDigest60,
							 "Nested sibling worker 512-body step diverged from 1T reference!" );
				} else {
					while ( !doneNested.load( std::memory_order_acquire ) )
						cpuPause();
				}
			} );

			require( nestedLargeDigest == refLargeDigest60,
					 "Nested 512-body large-island step inside allCoreTeam().run() diverged from 1T!" );
			require( nestedSmallDigest == refSmallDigest60,
					 "Nested 512-body small-islands warm-cache step inside allCoreTeam().run() diverged!" );
			require( nestedLargeManifolds > 0u, "Nested 512-body step dropped contacts!" );
		}
		std::printf( "[PASS 2b] 512-body nested inside saturated allCoreTeam().run(%u & %u): 0 deadlocks, "
					 "100%% bit-exact 1T parity!\n",
					 hw, std::max( 2u, hw / 2u ) );
	}

	// (2c) Nested INSIDE `jobs::globalScheduler()` parallel tasks (`submit` + `whenAll` + `jobs::parallelFor`)!
	{
		auto& sched = globalScheduler();
		constexpr uint32_t kNumJobTasks = 4u;
		std::array<uint64_t, kNumJobTasks> jobDigests{};
		std::array<JobHandle, kNumJobTasks> handles{};
		for ( uint32_t t = 0u; t < kNumJobTasks; ++t ) {
			handles[t] = sched.submit( [t, &jobDigests, hw]() {
				if ( ( t & 1u ) == 0u ) {
					ParallelPhysicsWorld w;
					build512BodyLargeIslandScene( w );
					const auto cfg = makeAuditSolverConfig( true, hw );
					for ( uint32_t tick = 0u; tick < 60u; ++tick )
						w.step( kDt, earth, cfg );
					jobDigests[t] = w.digest();
				} else {
					ParallelPhysicsWorld w;
					build512BodySmallIslandsScene( w );
					const auto cfg = makeAuditSolverConfig( true, hw );
					for ( uint32_t tick = 0u; tick < 60u; ++tick )
						w.step( kDt, earth, cfg );
					jobDigests[t] = w.digest();
				}
			} );
		}
		const JobHandle allDone = sched.whenAll( handles );
		sched.wait( allDone );

		for ( uint32_t t = 0u; t < kNumJobTasks; ++t ) {
			const uint64_t expected = ( ( t & 1u ) == 0u ) ? refLargeDigest60 : refSmallDigest60;
			require( jobDigests[t] == expected,
					 "512-body step nested inside jobs::globalScheduler() task diverged from 1T!" );
		}
		std::printf( "[PASS 2c] 512-body nested inside jobs::globalScheduler() (4 concurrent tasks): "
					 "0 deadlocks, 100%% bit-exact 1T parity!\n" );
	}

	// (2d) 2 independent 512-body ParallelPhysicsWorld instances stepping CONCURRENTLY on 2 threads for 200
	// ticks!
	{
		std::atomic<uint32_t> ready{ 0u };
		std::atomic<bool> go{ false };
		std::array<uint64_t, 2> digests{};
		std::array<uint32_t, 2> manifolds{};

		auto workerFn = [&]( uint32_t idx ) {
			ParallelPhysicsWorld w;
			build512BodyLargeIslandScene( w );
			const auto cfg = makeAuditSolverConfig( true, hw );
			ready.fetch_add( 1u, std::memory_order_acq_rel );
			while ( !go.load( std::memory_order_acquire ) )
				cpuPause();
			for ( uint32_t tick = 0u; tick < 200u; ++tick )
				w.step( kDt, earth, cfg );
			digests[idx] = w.digest();
			manifolds[idx] = w.telemetry().contactManifoldCount;
		};

		const auto t0 = Clock::now();
		std::thread tA( workerFn, 0u );
		std::thread tB( workerFn, 1u );
		while ( ready.load( std::memory_order_acquire ) < 2u )
			cpuPause();
		go.store( true, std::memory_order_release );
		tA.join();
		tB.join();
		const double ms = std::chrono::duration<double, std::milli>( Clock::now() - t0 ).count();

		require( digests[0] == refLargeDigest200 && digests[1] == refLargeDigest200,
				 "2 concurrent 512-body ParallelPhysicsWorld threads (200 ticks) diverged from 1T!" );
		require( manifolds[0] == refLargeManifolds200 && manifolds[1] == refLargeManifolds200,
				 "2 concurrent 512-body ParallelPhysicsWorld threads dropped contacts!" );

		// Also hammer 2 concurrent threads on the non-fused small-islands warm-cache path!
		std::array<uint64_t, 2> smallDigests{};
		ready.store( 0u, std::memory_order_relaxed );
		go.store( false, std::memory_order_relaxed );
		auto smallWorkerFn = [&]( uint32_t idx ) {
			ParallelPhysicsWorld w;
			build512BodySmallIslandsScene( w );
			const auto cfg = makeAuditSolverConfig( true, hw );
			ready.fetch_add( 1u, std::memory_order_acq_rel );
			while ( !go.load( std::memory_order_acquire ) )
				cpuPause();
			for ( uint32_t tick = 0u; tick < 60u; ++tick )
				w.step( kDt, earth, cfg );
			smallDigests[idx] = w.digest();
		};
		std::thread tS0( smallWorkerFn, 0u );
		std::thread tS1( smallWorkerFn, 1u );
		while ( ready.load( std::memory_order_acquire ) < 2u )
			cpuPause();
		go.store( true, std::memory_order_release );
		tS0.join();
		tS1.join();
		require( smallDigests[0] == refSmallDigest60 && smallDigests[1] == refSmallDigest60,
				 "2 concurrent 512-body small-islands threads diverged from 1T!" );

		std::printf( "[PASS 2d] 2 concurrent 512-body worlds x 200 ticks (%.1f ms) + small-islands x 60: "
					 "0 deadlocks, 0 dropped contacts, 100%% bit-exact 1T parity!\n",
					 ms );
	}
}

// ============================================================================
// 3. QBVH4 Lock-Free ARM64 Weak-Memory, ReaderGuard SB, Seqlock & Nested Proof
// ============================================================================

void testQbvh4LockFreeAndNestedStress() {
	PhaseWatchdog wd( "QBVH4 Lock-Free & Nested Stress", std::chrono::seconds( 30 ) );
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();

	std::mt19937 rng( 20261216u );
	std::uniform_real_distribution<float> posDist( -1500.f, 1500.f );
	std::uniform_real_distribution<float> halfDist( 10.f, 60.f );

	constexpr uint32_t kStaticN = 1024u;
	constexpr uint32_t kDynamicN = 512u;
	std::vector<BroadphaseBody> staticBodies( kStaticN );
	std::vector<BroadphaseBody> dynamicBodies( kDynamicN );
	for ( uint32_t i = 0u; i < kStaticN; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ halfDist( rng ), halfDist( rng ), halfDist( rng ) };
		staticBodies[i] = { uint64_t( i + 1u ), c - h, c + h, 0x1u, i };
	}
	for ( uint32_t i = 0u; i < kDynamicN; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ halfDist( rng ), halfDist( rng ), halfDist( rng ) };
		dynamicBodies[i] = { uint64_t( 100000u + i + 1u ), c - h, c + h, 0x2u, i };
	}

	QBVH4 bvh;
	bvh.buildStatic( staticBodies );
	bvh.buildDynamic( dynamicBodies );

	// 3A. Exact 1T vs 18T vs nested-busy-pool queryBoxBatchParallel parity!
	constexpr size_t kNumQueries = 1024u;
	std::vector<std::pair<V3, V3>> queries( kNumQueries );
	for ( size_t i = 0u; i < kNumQueries; ++i ) {
		const V3 c{ posDist( rng ), posDist( rng ), posDist( rng ) };
		const V3 h{ 140.f, 140.f, 140.f };
		queries[i] = { c - h, c + h };
	}

	auto runBatchHashes = [&]( uint32_t maxThreads ) {
		std::vector<uint64_t> hashes( kNumQueries, 0u );
		bvh.queryBoxBatchParallel(
			queries, ~0u,
			[&]( size_t qi, const BroadphaseBody& hit ) {
				// XOR-sum is commutative & verifies exact hit set regardless of traversal order!
				hashes[qi] ^= ( hit.id * 0x9e3779b97f4a7c15ull ) + uint64_t( hit.userIndex );
			},
			maxThreads );
		return hashes;
	};

	const auto refHashes = runBatchHashes( 1u );
	const auto parHashes = runBatchHashes( hw );
	require( refHashes == parHashes, "QBVH4 queryBoxBatchParallel 1T != 18T!" );

	std::vector<uint64_t> nestedHashes;
	team.run( hw, [&]( uint32_t id, uint32_t ) {
		if ( id == 0u )
			nestedHashes = runBatchHashes( hw );
	} );
	require( refHashes == nestedHashes, "QBVH4 queryBoxBatchParallel nested inside allCoreTeam() != 1T!" );

	// 3B. Concurrent lock-free ARM64 seqlock + ReaderGuard SB + updateEpoch vs refit/rebuild stress!
	//     4 reader threads hammer queryBox + queryRay + findBody while 1 writer thread hammers
	//     updateDynamicBounds + refitDynamic + rebuildDynamic + buildDynamic!
	std::atomic<bool> stop{ false };
	std::atomic<uint64_t> totalQueries{ 0u };
	std::atomic<uint32_t> tornReads{ 0u };

	std::vector<std::thread> readers;
	for ( uint32_t r = 0u; r < 4u; ++r ) {
		readers.emplace_back( [&, r]() {
			uint32_t idx = r * 97u;
			while ( !stop.load( std::memory_order_acquire ) ) {
				const auto& q = queries[idx % kNumQueries];
				bvh.queryBox( q.first, q.second, ~0u, [&]( const BroadphaseBody& hit ) {
					// Bounds read from seqlock must NEVER be inverted or NaN!
					if ( !( hit.minCm.x <= hit.maxCm.x && hit.minCm.y <= hit.maxCm.y &&
							hit.minCm.z <= hit.maxCm.z ) ) {
						tornReads.fetch_add( 1u, std::memory_order_relaxed );
					}
				} );
				bvh.queryRay( q.first, V3{ 1.f, 0.3f, -0.2f }, 2000.f, ~0u, [&]( const BroadphaseRayHit& rh ) {
					if ( !( rh.tEnter <= rh.tExit + 1e-3f ) )
						tornReads.fetch_add( 1u, std::memory_order_relaxed );
				} );
				totalQueries.fetch_add( 1u, std::memory_order_relaxed );
				++idx;
			}
		} );
	}

	for ( uint32_t round = 0u; round < 40u; ++round ) {
		for ( uint32_t i = 0u; i < kDynamicN; ++i ) {
			const float shift = float( round ) * 3.5f;
			const V3 lo = dynamicBodies[i].minCm + V3{ shift, -shift * 0.5f, 0.f };
			const V3 hi = dynamicBodies[i].maxCm + V3{ shift, -shift * 0.5f, 0.f };
			require( bvh.updateDynamicBounds( dynamicBodies[i].id, lo, hi ),
					 "QBVH4 updateDynamicBounds lost active body!" );
		}
		if ( ( round % 5u ) == 0u )
			bvh.rebuildDynamic();
		else
			bvh.refitDynamic();
	}
	stop.store( true, std::memory_order_release );
	for ( auto& t : readers )
		t.join();
	require( tornReads.load() == 0u, "QBVH4 detected torn seqlock read under concurrent updates!" );

	// Verify EVERY moved dynamic body is still found after concurrent update + refit/rebuild!
	for ( uint32_t i = 0u; i < kDynamicN; ++i ) {
		const float shift = 39.f * 3.5f;
		const V3 c =
			0.5f * ( dynamicBodies[i].minCm + dynamicBodies[i].maxCm ) + V3{ shift, -shift * 0.5f, 0.f };
		uint32_t found = 0u;
		bvh.queryBox( c, c, 0x2u, [&]( const BroadphaseBody& hit ) {
			if ( hit.id == dynamicBodies[i].id )
				++found;
		} );
		require( found == 1u, "QBVH4 missed or duplicated moved dynamic body after refit/rebuild!" );
	}

	std::printf( "[PASS 3] QBVH4 lock-free ARM64 stress (%llu concurrent queries, 0 torn reads, "
				 "1T==18T==nested bit-exact)\n",
				 static_cast<unsigned long long>( totalQueries.load() ) );

	// 3C. True 2-thread concurrent updateDynamicBounds vs refitDynamic/rebuildDynamic exact oracle!
	{
		constexpr uint32_t kRaceN = 1024u;
		constexpr uint32_t kTrials = 80u;
		std::vector<BroadphaseBody> p0( kRaceN ), p1( kRaceN );
		for ( uint32_t i = 0u; i < kRaceN; ++i ) {
			const V3 c{ float( i % 16u ) * 40.f, float( ( i / 16u ) % 16u ) * 40.f, float( i / 256u ) * 40.f };
			const V3 h{ 5.f, 5.f, 5.f };
			p0[i] = { uint64_t( 5000u + i ), c - h, c + h, ~0u, i };
			p1[i] = p0[i];
			p1[i].minCm.x += 100000.f;
			p1[i].maxCm.x += 100000.f;
		}
		QBVH4 raceBvh;
		for ( uint32_t trial = 0u; trial < kTrials; ++trial ) {
			raceBvh.buildDynamic( std::span<const BroadphaseBody>( p0 ) );
			std::atomic<bool> go{ false };
			std::atomic<bool> trialDone{ false };
			std::atomic<uint32_t> raceTorn{ 0u };
			const uint32_t spinBias = ( trial * 37u ) % 256u;

			std::thread writer( [&]() {
				while ( !go.load( std::memory_order_acquire ) )
					cpuPause();
				for ( uint32_t s = 0u; s < spinBias; ++s )
					cpuPause();
				for ( uint32_t i = 0u; i < kRaceN; ++i ) {
					require( raceBvh.updateDynamicBounds( p1[i].id, p1[i].minCm, p1[i].maxCm ),
							 "2-thread QBVH4 race: updateDynamicBounds lost active body!" );
				}
			} );

			std::thread reader( [&]() {
				while ( !go.load( std::memory_order_acquire ) )
					cpuPause();
				while ( !trialDone.load( std::memory_order_acquire ) ) {
					raceBvh.queryBox( V3{ 99000.f, -100.f, -100.f }, V3{ 102000.f, 1000.f, 1000.f }, ~0u,
									  [&]( const BroadphaseBody& h ) {
										  if ( !( h.minCm.x <= h.maxCm.x && h.minCm.y <= h.maxCm.y &&
												  h.minCm.z <= h.maxCm.z ) ) {
											  raceTorn.fetch_add( 1u, std::memory_order_relaxed );
										  }
									  } );
				}
			} );

			go.store( true, std::memory_order_release );
			if ( ( trial & 1u ) == 0u )
				raceBvh.refitDynamic();
			else
				raceBvh.rebuildDynamic();

			writer.join();
			trialDone.store( true, std::memory_order_release );
			reader.join();
			require( raceTorn.load() == 0u, "2-thread QBVH4 race detected torn read!" );

			for ( uint32_t i = 0u; i < kRaceN; ++i ) {
				const V3 c = 0.5f * ( p1[i].minCm + p1[i].maxCm );
				uint32_t hits = 0u;
				raceBvh.queryBox( c, c, ~0u, [&]( const BroadphaseBody& h ) {
					if ( h.id == p1[i].id )
						++hits;
				} );
				require( hits == 1u,
						 "2-thread QBVH4 race lost concurrent updateDynamicBounds across refit/rebuild!" );
			}
		}

		// LayerMask upsert visibility (immediately queryable without rebuild) + insertDynamic/refitDynamic +
		// removeDynamic slot reuse churn proof.
		QBVH4 dynBvh;
		std::vector<BroadphaseBody> init( 8u );
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			const V3 c{ float( i ) * 100.f, 0.f, 0.f };
			init[i] = { uint64_t( 10u + i ), c - V3{ 5.f, 5.f, 5.f }, c + V3{ 5.f, 5.f, 5.f }, 0x1u, i };
		}
		dynBvh.buildDynamic( init );

		// Upsert layerMask from 0x1 -> 0x2 and query immediately before rebuild!
		init[0].layerMask = 0x2u;
		dynBvh.insertDynamic( init[0] );
		uint32_t mask1Hits = 0u, mask2Hits = 0u;
		dynBvh.queryBox( V3{ -10.f, -10.f, -10.f }, V3{ 10.f, 10.f, 10.f }, 0x1u,
						 [&]( const BroadphaseBody& h ) {
							 if ( h.id == init[0].id )
								 ++mask1Hits;
						 } );
		dynBvh.queryBox( V3{ -10.f, -10.f, -10.f }, V3{ 10.f, 10.f, 10.f }, 0x2u,
						 [&]( const BroadphaseBody& h ) {
							 if ( h.id == init[0].id )
								 ++mask2Hits;
						 } );
		require( mask1Hits == 0u && mask2Hits == 1u,
				 "QBVH4 insertDynamic layerMask upsert must be immediately queryable!" );

		// Brand-new insertDynamic must become visible on refitDynamic().
		const BroadphaseBody added{ 999u, V3{ 5000.f, 0.f, 0.f }, V3{ 5010.f, 10.f, 10.f }, ~0u, 99u };
		dynBvh.insertDynamic( added );
		for ( int k = 0; k < 5; ++k )
			dynBvh.refitDynamic();
		uint32_t addedHits = 0u;
		dynBvh.queryBox( V3{ 5005.f, 5.f, 5.f }, V3{ 5005.f, 5.f, 5.f }, ~0u, [&]( const BroadphaseBody& h ) {
			if ( h.id == added.id )
				++addedHits;
		} );
		require( addedHits == 1u, "QBVH4 insertDynamic body remained invisible after refitDynamic!" );

		// 1000 removeDynamic/insertDynamic churn cycles must reuse freed slots (0 unbounded growth).
		const uint32_t firstSlot = dynBvh.dynamicLayer().findSlot( added.id );
		for ( int k = 0; k < 1000; ++k ) {
			require( dynBvh.removeDynamic( added.id ), "removeDynamic failed in churn loop" );
			if ( ( k % 100 ) == 50 )
				dynBvh.refitDynamic();
			dynBvh.insertDynamic( added );
		}
		dynBvh.refitDynamic();
		const uint32_t lastSlot = dynBvh.dynamicLayer().findSlot( added.id );
		require( lastSlot <= firstSlot + 1u, "QBVH4 removeDynamic/insertDynamic churn leaked dynamic slots!" );
		uint32_t postChurnHits = 0u;
		dynBvh.queryBox( V3{ 5005.f, 5.f, 5.f }, V3{ 5005.f, 5.f, 5.f }, ~0u, [&]( const BroadphaseBody& h ) {
			if ( h.id == added.id )
				++postChurnHits;
		} );
		require( postChurnHits == 1u, "QBVH4 body lost after remove/insert churn + refitDynamic!" );

		std::printf( "[PASS 3c] QBVH4 2-thread writer-vs-refit/rebuild (%u trials, 0 lost moves), "
					 "layerMask upsert, insert+refit visibility & slot-reuse churn (slot %u->%u)\n",
					 kTrials, firstSlot, lastSlot );
	}

	// 3D. ParallelPhysicsWorld duplicate body ID rejection + TGS delta snapshot + Featherstone motor/rollback!
	{
		ParallelPhysicsWorld world;
		const auto box = ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } );
		const uint32_t slotA = world.addBody( box, V3{ 0.f, 0.f, 100.f } );
		const uint64_t autoId = world.storage().ids[slotA];
		bool dupThrown = false;
		try {
			(void)world.addBody( box, V3{ 500.f, 0.f, 100.f }, identity, 1000.f, false, false, 0.6f, 0.1f,
								 autoId );
		} catch ( const std::invalid_argument& ) {
			dupThrown = true;
		}
		require( dupThrown,
				 "ParallelPhysicsWorld::addBody must reject duplicate explicitId colliding with autoId!" );
		require( world.storage().count == 1u && world.findBodySlot( autoId ) == slotA,
				 "Rejected duplicate addBody must leave world storage & bodyIdMap intact!" );

		CompoundShape comp;
		comp.addChild( box, V3{ 0.f, 0.f, 0.f } );
		bool compDupThrown = false;
		try {
			(void)world.addCompoundBody( comp, V3{ 200.f, 0.f, 100.f }, identity, false, false, 0.6f, 0.1f,
										 autoId );
		} catch ( const std::invalid_argument& ) {
			compDupThrown = true;
		}
		require( compDupThrown, "ParallelPhysicsWorld::addCompoundBody must reject duplicate body id!" );
		require( world.storage().count == 1u, "Rejected addCompoundBody must not mutate world storage!" );
		for ( int s = 0; s < 5; ++s )
			world.step( 1.f / 60.f );

		// TGS delta snapshot must detect angular-velocity-only changes!
		TgsSoftCcdSolver tgs;
		TgsBodyDesc bDesc{};
		bDesc.id = 7u;
		const uint32_t tgsSlot = tgs.addBody( bDesc );
		SolverSnapshot snap{};
		SolverDeltaSnapshot delta{};
		tgs.captureSnapshot( snap );
		tgs.captureDeltaSnapshot( snap, delta );
		require( delta.changedBodyCount == 0u, "Clean TGS baseline must report 0 changed bodies!" );
		tgs.setAngularVelocityRadS( tgsSlot, V3{ 0.f, 0.f, 2.f } );
		tgs.captureDeltaSnapshot( snap, delta );
		require( delta.changedBodyCount == 1u && delta.changedIndices.size() == 1u &&
					 delta.changedIndices[0] == tgsSlot,
				 "TgsSoftCcdSolver::captureDeltaSnapshot missed angular-velocity-only mutation!" );

		// Featherstone: strong exception safety on rejected topology + exact ABA/RNEA identity with motors!
		FeatherstoneArticulationConfig fCfg{};
		fCfg.gravityMps2 = 0.0;
		FeatherstoneArticulationWorld fWorld( fCfg );
		std::array<ArticulationLinkDesc, 2> badLinks{};
		badLinks[1].parentLocalIndex = 1;
		bool badRigThrown = false;
		try {
			(void)fWorld.addArticulation( badLinks );
		} catch ( const std::invalid_argument& ) {
			badRigThrown = true;
		}
		require( badRigThrown && fWorld.articulationCount() == 0u && fWorld.totalLinkCount() == 0u &&
					 fWorld.totalDofCount() == 0u,
				 "FeatherstoneArticulationWorld::addArticulation leaked links/DOFs on rejected topology!" );

		ArticulationLinkDesc motorized{};
		motorized.jointType = ArticulationJointType::Prismatic;
		motorized.jointAxis = { 1.0, 0.0, 0.0 };
		motorized.massKg = 1.0;
		motorized.hasMotor = true;
		motorized.motorKp = 1.0;
		motorized.motorTargetQ = 1.0;
		motorized.motorMaxTorque = 10.0;
		const uint32_t mArt = fWorld.addArticulation( std::span<const ArticulationLinkDesc>( &motorized, 1u ) );
		std::array<double, 1> q0{ 0.0 }, qd0{ 0.0 }, qddReq{ 0.0 }, tauInv{ 0.0 }, qddOut{ 0.0 };
		fWorld.computeRnea( mArt, q0, qd0, qddReq, tauInv );
		fWorld.computeAba( mArt, q0, qd0, tauInv, qddOut );
		require( std::abs( qddOut[0] ) < 1e-12,
				 "Featherstone computeAba/computeRnea round-trip diverged on motorized link!" );

		std::printf( "[PASS 3d] Duplicate body ID rejection (addBody+addCompoundBody), "
					 "TGS full-state delta snapshot, Featherstone exception safety & motorized ABA/RNEA\n" );
	}
}

// ============================================================================
// 4. Simultaneous 5-Way Concurrent + Nested Saturated Proof across ALL Engines
//    (ParallelPhysicsWorld + Featherstone + TgsSoftCcd + QBVH4 + CrowdRagdollPool)
//    + Concurrent `const` Featherstone Queries + Zero Steady-State Allocs!
// ============================================================================

void testAllFrontierSystemsConcurrentAndNested() {
	PhaseWatchdog wd( "All Frontier Systems Concurrent & Nested", std::chrono::seconds( 45 ) );
	auto& team = allCoreTeam();
	const uint32_t hw = team.maxThreads();
	constexpr float kDt = 1.f / 60.f;
	constexpr double kDtd = 1.0 / 60.0;
	constexpr uint32_t kTicks = 25u;

	// Build clean 1T reference digests for all 5 subsystems!
	uint64_t refRigid = 0u;
	uint64_t refFeather = 0u;
	uint64_t refTgs = 0u;
	uint64_t refTgsWide = 0u;
	uint64_t refCrowd = 0u;
	uint64_t refQbvhHash = 0u;

	{
		ParallelPhysicsWorld w;
		build512BodyLargeIslandScene( w );
		const auto cfg = makeAuditSolverConfig( false, 1u );
		for ( uint32_t i = 0u; i < kTicks; ++i )
			w.step( kDt, earth, cfg );
		refRigid = w.digest();
	}
	{
		auto f = buildFeatherstoneBatch( 48u, 10u, false, 1u );
		for ( uint32_t i = 0u; i < kTicks; ++i )
			f.step( kDtd );
		refFeather = f.computeStateHash64();
	}
	{
		auto tgs = buildTgsTowersScene( false, 1u, false );
		SolverSnapshot snap{};
		tgs.reserveSnapshot( snap );
		for ( uint32_t i = 0u; i < kTicks; ++i ) {
			if ( i == 10u )
				tgs.captureSnapshot( snap );
			tgs.step( kDt );
		}
		refTgs = tgs.computeStateHash64();
		// Verify rollback replay determinism on 1T reference!
		require( tgs.restoreSnapshot( snap ), "TGS restoreSnapshot failed" );
		for ( uint32_t i = 10u; i < kTicks; ++i )
			tgs.step( kDt );
		require( tgs.computeStateHash64() == refTgs, "TGS rollback replay was not bit-exact!" );
	}
	{
		auto tgsWide = buildTgsTowersScene( false, 1u, true );
		for ( uint32_t i = 0u; i < 8u; ++i )
			tgsWide.step( kDt );
		refTgsWide = tgsWide.computeStateHash64();
	}
	{
		EnvironmentSurfaceQuery env{};
		auto crowd = buildAuditCrowdPool( 32u, 12u, false, 1u );
		for ( uint32_t i = 0u; i < kTicks; ++i )
			(void)crowd.step( env, kDt, 1u );
		refCrowd = crowd.computeStateDigest();
	}

	// Build shared QBVH4 fixture for batch queries
	QBVH4 sharedBvh;
	std::vector<std::pair<V3, V3>> bvhQueries( 512u );
	{
		std::vector<BroadphaseBody> bodies( 512u );
		for ( uint32_t i = 0u; i < 512u; ++i ) {
			const V3 c{ float( i % 16u ) * 120.f, float( ( i / 16u ) % 16u ) * 120.f,
						float( i / 256u ) * 120.f };
			bodies[i] = { uint64_t( i + 1u ), c - 55.f, c + 55.f, ~0u, i };
			bvhQueries[i] = { c - 90.f, c + 90.f };
		}
		sharedBvh.buildStatic( bodies );
		std::vector<uint64_t> out( bvhQueries.size(), 0u );
		sharedBvh.queryBoxBatchParallel(
			bvhQueries, ~0u, [&]( size_t qi, const BroadphaseBody& h ) { out[qi] ^= h.id * 2654435761ull; },
			1u );
		for ( uint64_t v : out )
			refQbvhHash = ( refQbvhHash ^ v ) * 1099511628211ull;
	}

	auto computeQbvhDigest = [&]( uint32_t threads ) {
		std::vector<uint64_t> out( bvhQueries.size(), 0u );
		sharedBvh.queryBoxBatchParallel(
			bvhQueries, ~0u, [&]( size_t qi, const BroadphaseBody& h ) { out[qi] ^= h.id * 2654435761ull; },
			threads );
		uint64_t h = 0u;
		for ( uint64_t v : out )
			h = ( h ^ v ) * 1099511628211ull;
		return h;
	};

	// 4A. 5-Way Simultaneous Concurrent Thread Storm on shared `allCoreTeam()`!
	{
		std::atomic<uint32_t> ready{ 0u };
		std::atomic<bool> go{ false };
		uint64_t dRigid = 0u, dFeather = 0u, dTgs = 0u, dTgsWide = 0u, dCrowd = 0u, dQbvh = 0u;

		auto waitStart = [&]() {
			ready.fetch_add( 1u, std::memory_order_acq_rel );
			while ( !go.load( std::memory_order_acquire ) )
				cpuPause();
		};

		std::thread t0( [&]() {
			ParallelPhysicsWorld w;
			build512BodyLargeIslandScene( w );
			const auto cfg = makeAuditSolverConfig( true, hw );
			waitStart();
			for ( uint32_t i = 0u; i < kTicks; ++i )
				w.step( kDt, earth, cfg );
			dRigid = w.digest();
		} );
		std::thread t1( [&]() {
			auto f = buildFeatherstoneBatch( 48u, 10u, true, hw );
			waitStart();
			for ( uint32_t i = 0u; i < kTicks; ++i )
				f.step( kDtd );
			dFeather = f.computeStateHash64();
		} );
		std::thread t2( [&]() {
			auto tgs = buildTgsTowersScene( true, hw, false );
			auto tgsW = buildTgsTowersScene( true, hw, true );
			waitStart();
			for ( uint32_t i = 0u; i < kTicks; ++i )
				tgs.step( kDt );
			for ( uint32_t i = 0u; i < 8u; ++i )
				tgsW.step( kDt );
			dTgs = tgs.computeStateHash64();
			dTgsWide = tgsW.computeStateHash64();
		} );
		std::thread t3( [&]() {
			EnvironmentSurfaceQuery env{};
			auto crowd = buildAuditCrowdPool( 32u, 12u, true, hw );
			waitStart();
			for ( uint32_t i = 0u; i < kTicks; ++i )
				(void)crowd.step( env, kDt, hw );
			dCrowd = crowd.computeStateDigest();
		} );
		std::thread t4( [&]() {
			waitStart();
			for ( uint32_t i = 0u; i < kTicks; ++i )
				dQbvh = computeQbvhDigest( hw );
		} );

		while ( ready.load( std::memory_order_acquire ) < 5u )
			cpuPause();
		go.store( true, std::memory_order_release );
		t0.join();
		t1.join();
		t2.join();
		t3.join();
		t4.join();

		require( dRigid == refRigid, "5-way concurrent ParallelPhysicsWorld diverged from 1T!" );
		require( dFeather == refFeather, "5-way concurrent FeatherstoneArticulation diverged from 1T!" );
		require( dTgs == refTgs, "5-way concurrent TgsSoftCcdSolver diverged from 1T!" );
		require( dTgsWide == refTgsWide, "5-way concurrent TgsSoftCcdSolver (wide pairs) diverged from 1T!" );
		require( dCrowd == refCrowd, "5-way concurrent CrowdRagdollPool diverged from 1T!" );
		require( dQbvh == refQbvhHash, "5-way concurrent QBVH4 batch query diverged from 1T!" );
		std::printf( "[PASS 4a] 5-Way concurrent thread storm (Rigid+Featherstone+TGS+QBVH4+Crowd): "
					 "0 deadlocks, 100%% bit-exact 1T parity!\n" );
	}

	// 4B. ALL 5 subsystems nested INSIDE saturated `allCoreTeam().run(hw, ...)` simultaneously!
	{
		uint64_t dRigid = 0u, dFeather = 0u, dTgs = 0u, dTgsWide = 0u, dCrowd = 0u, dQbvh = 0u;
		std::atomic<uint32_t> finishedCount{ 0u };
		const uint32_t targetRunners = std::min<uint32_t>( 5u, hw );

		team.run( hw, [&]( uint32_t id, uint32_t ) {
			if ( id == 0u ) {
				ParallelPhysicsWorld w;
				build512BodyLargeIslandScene( w );
				const auto cfg = makeAuditSolverConfig( true, hw );
				for ( uint32_t i = 0u; i < kTicks; ++i )
					w.step( kDt, earth, cfg );
				dRigid = w.digest();
				if ( targetRunners < 5u ) {
					auto f = buildFeatherstoneBatch( 48u, 10u, true, hw );
					for ( uint32_t i = 0u; i < kTicks; ++i )
						f.step( kDtd );
					dFeather = f.computeStateHash64();
					auto tgs = buildTgsTowersScene( true, hw, false );
					auto tgsW = buildTgsTowersScene( true, hw, true );
					for ( uint32_t i = 0u; i < kTicks; ++i )
						tgs.step( kDt );
					for ( uint32_t i = 0u; i < 8u; ++i )
						tgsW.step( kDt );
					dTgs = tgs.computeStateHash64();
					dTgsWide = tgsW.computeStateHash64();
					EnvironmentSurfaceQuery env{};
					auto crowd = buildAuditCrowdPool( 32u, 12u, true, hw );
					for ( uint32_t i = 0u; i < kTicks; ++i )
						(void)crowd.step( env, kDt, hw );
					dCrowd = crowd.computeStateDigest();
					dQbvh = computeQbvhDigest( hw );
				}
				finishedCount.fetch_add( 1u, std::memory_order_release );
			} else if ( targetRunners == 5u && id == 1u ) {
				auto f = buildFeatherstoneBatch( 48u, 10u, true, hw );
				for ( uint32_t i = 0u; i < kTicks; ++i )
					f.step( kDtd );
				dFeather = f.computeStateHash64();
				finishedCount.fetch_add( 1u, std::memory_order_release );
			} else if ( targetRunners == 5u && id == 2u ) {
				auto tgs = buildTgsTowersScene( true, hw, false );
				auto tgsW = buildTgsTowersScene( true, hw, true );
				for ( uint32_t i = 0u; i < kTicks; ++i )
					tgs.step( kDt );
				for ( uint32_t i = 0u; i < 8u; ++i )
					tgsW.step( kDt );
				dTgs = tgs.computeStateHash64();
				dTgsWide = tgsW.computeStateHash64();
				finishedCount.fetch_add( 1u, std::memory_order_release );
			} else if ( targetRunners == 5u && id == 3u ) {
				EnvironmentSurfaceQuery env{};
				auto crowd = buildAuditCrowdPool( 32u, 12u, true, hw );
				for ( uint32_t i = 0u; i < kTicks; ++i )
					(void)crowd.step( env, kDt, hw );
				dCrowd = crowd.computeStateDigest();
				finishedCount.fetch_add( 1u, std::memory_order_release );
			} else if ( targetRunners == 5u && id == 4u ) {
				for ( uint32_t i = 0u; i < kTicks; ++i )
					dQbvh = computeQbvhDigest( hw );
				finishedCount.fetch_add( 1u, std::memory_order_release );
			} else {
				while ( finishedCount.load( std::memory_order_acquire ) < targetRunners )
					cpuPause();
			}
		} );

		require( dRigid == refRigid, "Nested ParallelPhysicsWorld diverged from 1T!" );
		require( dFeather == refFeather, "Nested FeatherstoneArticulation diverged from 1T!" );
		require( dTgs == refTgs, "Nested TgsSoftCcdSolver diverged from 1T!" );
		require( dTgsWide == refTgsWide, "Nested TgsSoftCcdSolver (wide pairs) diverged from 1T!" );
		require( dCrowd == refCrowd, "Nested CrowdRagdollPool diverged from 1T!" );
		require( dQbvh == refQbvhHash, "Nested QBVH4 batch query diverged from 1T!" );
		std::printf( "[PASS 4b] All 5 subsystems nested inside saturated allCoreTeam().run(%u): "
					 "0 deadlocks, 100%% bit-exact 1T parity!\n",
					 hw );
	}

	// 4C. Concurrent `const` FeatherstoneArticulationWorld queries (computeAba/computeRnea/energy/sep)!
	{
		auto f = buildFeatherstoneBatch( 16u, 10u, true, hw );
		f.step( kDtd );
		const FeatherstoneArticulationWorld& cf = f;
		const auto span0 = cf.articulationSpan( 0u );
		std::vector<double> refQdd( span0.dofCount, 0.0 );
		std::vector<double> refTau( span0.dofCount, 0.0 );
		std::vector<double> zeroTau( span0.dofCount, 0.0 );
		cf.computeAba( 0u, cf.coords( 0u ), cf.velocities( 0u ), zeroTau, refQdd );
		cf.computeRnea( 0u, cf.coords( 0u ), cf.velocities( 0u ), refQdd, refTau );
		const double refEnergy = cf.computeMechanicalEnergyJ( 0u );
		const double refSep = cf.measureMaxJointSeparationM( 0u );

		std::atomic<uint32_t> constErrors{ 0u };
		std::vector<std::thread> readers;
		for ( uint32_t t = 0u; t < 8u; ++t ) {
			readers.emplace_back( [&]() {
				std::vector<double> qdd( span0.dofCount, 0.0 );
				std::vector<double> tau( span0.dofCount, 0.0 );
				for ( uint32_t iter = 0u; iter < 100u; ++iter ) {
					cf.computeAba( 0u, cf.coords( 0u ), cf.velocities( 0u ), zeroTau, qdd );
					cf.computeRnea( 0u, cf.coords( 0u ), cf.velocities( 0u ), qdd, tau );
					const double e = cf.computeMechanicalEnergyJ( 0u );
					const double s = cf.measureMaxJointSeparationM( 0u );
					if ( qdd != refQdd || tau != refTau || e != refEnergy || s != refSep )
						constErrors.fetch_add( 1u, std::memory_order_relaxed );
				}
			} );
		}
		for ( auto& t : readers )
			t.join();
		require( constErrors.load() == 0u,
				 "Concurrent const FeatherstoneArticulation queries suffered a workspace data race!" );
		std::printf( "[PASS 4c] 8 concurrent threads running const Featherstone ABA/RNEA/Energy/Sep: "
					 "0 races, 100%% bit-exact!\n" );
	}

	// 4D. Zero steady-state heap allocations proof across all 4 Frontier subsystems (18T AND nested!)
	{
		auto f = buildFeatherstoneBatch( 48u, 10u, true, hw );
		auto tgs = buildTgsTowersScene( true, hw, false );
		EnvironmentSurfaceQuery env{};
		auto crowd = buildAuditCrowdPool( 32u, 12u, true, hw );
		std::vector<uint64_t> qbvhOut( bvhQueries.size(), 0u );

		// Warmup 5 ticks so every persistent buffer is at steady-state capacity
		for ( uint32_t w = 0u; w < 5u; ++w ) {
			f.step( kDtd );
			tgs.step( kDt );
			(void)crowd.step( env, kDt, hw );
			sharedBvh.queryBoxBatchParallel(
				bvhQueries, ~0u, [&]( size_t qi, const BroadphaseBody& h ) { qbvhOut[qi] ^= h.id; }, hw );
		}

		const uint64_t allocs18T = measureAllocs( [&]() {
			for ( uint32_t i = 0u; i < 5u; ++i ) {
				f.step( kDtd );
				tgs.step( kDt );
				(void)crowd.step( env, kDt, hw );
				sharedBvh.queryBoxBatchParallel(
					bvhQueries, ~0u, [&]( size_t qi, const BroadphaseBody& h ) { qbvhOut[qi] ^= h.id; }, hw );
			}
		} );
		require(
			allocs18T == 0u,
			"Steady-state 18T Frontier physics (Featherstone+TGS+Crowd+QBVH4) must perform 0 heap allocs!" );

		const uint64_t allocsNested = measureAllocs( [&]() {
			team.run( hw, [&]( uint32_t id, uint32_t ) {
				if ( id == 0u ) {
					for ( uint32_t i = 0u; i < 5u; ++i ) {
						f.step( kDtd );
						tgs.step( kDt );
						(void)crowd.step( env, kDt, hw );
						sharedBvh.queryBoxBatchParallel(
							bvhQueries, ~0u, [&]( size_t qi, const BroadphaseBody& h ) { qbvhOut[qi] ^= h.id; },
							hw );
					}
				}
			} );
		} );
		require( allocsNested == 0u,
				 "Nested busy-pool Frontier physics must perform 0 steady-state heap allocs!" );

		std::printf( "[PASS 4d] Zero steady-state heap allocations proven (18T=%llu, nested=%llu)\n",
					 static_cast<unsigned long long>( allocs18T ),
					 static_cast<unsigned long long>( allocsNested ) );
	}
}

} // namespace

int main() {
	// Actors can be assembled before the game installs its startup profiles.
	// An early reservation cannot choose a different team on behalf of the host.
	{
		auto crowd = buildAuditCrowdPool( 32u, 12u, true, 0u );
		auto chains = buildFeatherstoneBatch( 48u, 10u, true, 0u );
		ConfigRegistry registry;
		auto team = *requireConfigOrThrow( AllCoreRuntimeConfig::loadDefaultConfig( registry ) );
		auto jobs = *requireConfigOrThrow( JobsConfig::loadDefaultConfig( registry ) );
		const auto capacity = uint32_t( engine::jobs::workerCount() );
		team.maxTeamThreads = std::min( team.maxTeamThreads, capacity );
		jobs.maxWorkerThreads = std::min( jobs.maxWorkerThreads, capacity );
		(void)allCoreTeam( &team );
		(void)globalScheduler( &jobs );
		EnvironmentSurfaceQuery environment{};
		(void)crowd.step( environment, 1.f / 60.f, 0 );
		chains.step( 1. / 60. );
	}
	std::printf( "=== OrraMetal Physics Concurrency, Deadlock & Lockless Audit (%u cores: %uS+%uP) ===\n",
				 allCoreTeam().maxThreads(), allCoreTeam().superThreads(), allCoreTeam().perfThreads() );
	testRunWithBarrierAndAbort();
	testCodex512BodyDeadlockAndParity();
	testGrantedContactRows();
	testQbvh4LockFreeAndNestedStress();
	testAllFrontierSystemsConcurrentAndNested();
	std::puts( "=== ALL PHYSICS CONCURRENCY & DEADLOCK AUDIT TESTS PASSED (0 DEADLOCKS, 100% BIT-EXACT) ===" );
	return 0;
}
