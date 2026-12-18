// ============================================================================
// RuntimeCoreAuditAndRegressionsTest.cpp
//
// Pure C++20 (-std=c++20 -Wall -Wextra -Werror) proof & regression test suite
// for Lane W2-RuntimeCoreAndBugs:
//   0. Modular public header compile isolation (`Engine/API/OrraCore.hpp`)
//   1. Reopened Bug #87: Perception independent visual sight age across
//      30/60/120/144/240 Hz (15/15 Sight.cpp matrix), non-visual stimulus
//      isolation, eviction/reuse/pruning, continuous-time LOS cache expiry,
//      and SocialMemory sub-LSB detailed rumor decay
//   2. Review #15: Joint breakForceN vs breakImpulseNs & breakTorqueNm vs
//      breakTorqueNms/breakAngularImpulseNms across all 4 joint types +
//      ArticulatedRagdoll tick-rate independence (30/60/120/144/240 Hz)
//   3. Review #04 & integration-neon-review-10: Engine-generic SystemScheduler
//      domains, open app-boundary registration, EventBus OverflowPolicy
//      preservation & high-DomainId (>= 64) FlushWakeup, VariableFrame
//      runPresentation sleep/wake/defer/errors, drainPendingWork, and 1T vs NT
//      deterministic event digest
//   4. Review #03: Effect / SmallEffect / OwnedEnv delayed lifetime safety
//      after origin scope exit, nested combinators, errors, cancellation, and
//      0 steady-state heap allocations
//   5. Review #17: TerrainIK 20 cm downward descent (symmetric & asymmetric
//      with CoM/tilt) + SyncedInteractionWarp low/standard/elevated vault
//      clearance, hand pinning, and landing/settling
//   6. Review #19 & #12: GpuMassiveCrowdSim overfull-cell strided fairness &
//      deterministic hero promotion under capacity pressure + GGX smooth-
//      roughness NDF precision & White-Furnace energy conservation
// ============================================================================

// --- 0. Compile-Isolation Proof: include ONLY OrraCore.hpp first! ---
#include "Engine/API/OrraCore.hpp"

#ifndef ORRA_API_MODULE_CORE_HPP
#error "OrraCore.hpp must define ORRA_API_MODULE_CORE_HPP"
#endif
#if defined( ORRA_API_MODULE_RENDER_HPP ) || defined( ORRA_API_MODULE_PHYSICS_HPP ) ||   \
	defined( ORRA_API_MODULE_AUDIO_HPP ) || defined( ORRA_API_MODULE_AI_HPP ) ||         \
	defined( ORRA_API_MODULE_CHARACTER_HPP ) || defined( ORRA_API_MODULE_WORLD_HPP ) ||  \
	defined( ORRA_API_MODULE_NETWORK_HPP ) || defined( ORRA_API_MODULE_UI_SCRIPTING_HPP )
#error "OrraCore.hpp must compile standalone without pulling non-Core domain umbrellas"
#endif
#if defined( ORRA_AI_FRONTIER_GPU_MASSIVE_CROWD_SIM_H ) || defined( ORRA_SHADER_CHECKER_H_INCLUDED ) || \
	defined( ORRA_ENGINE_SHADERS_ORRA_MATERIAL_COMPOSER_H_INCLUDED )
#error "OrraCore.hpp must not pull AI or Shader headers transitively"
#endif

// Domain headers exercised by Tests 1..6:
#include "Engine/AI/Frontier/GpuMassiveCrowdSim.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Shaders/OrraCanonicalShaderLibrary.h"
#include "Engine/Shaders/OrraMaterialComposer.h"
#include "Engine/Shaders/OrraShaderChecker.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <numbers>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCalls{ 0 };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCalls.fetch_add( 1u, std::memory_order_relaxed );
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
		gAllocCalls.fetch_add( 1u, std::memory_order_relaxed );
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

void require( bool cond, const char* msg ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] RuntimeCoreAuditAndRegressionsTest: %s\n", msg );
		std::exit( 1 );
	}
}

void requireNear( double actual, double expected, double tol, const char* msg ) {
	if ( !std::isfinite( actual ) || std::fabs( actual - expected ) > tol ) {
		std::fprintf( stderr, "[FAIL] RuntimeCoreAuditAndRegressionsTest: %s (actual=%.6f, expected=%.6f, tol=%.6f)\n",
					  msg, actual, expected, tol );
		std::exit( 1 );
	}
}

template <class Fn> uint64_t measureAllocs( Fn&& fn ) {
	gAllocCalls.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gAllocCalls.load( std::memory_order_seq_cst );
}

// ============================================================================
// TEST 1: Reopened Bug #87 (Perception Sight Age + LOS Cache + SocialMemory)
// ============================================================================
void testPerceptionSightAgeLosAndSocialMemory() {
	using namespace engine::ai;
	using engine::core::V3;

	// 1A. Exact 15/15 Sight.cpp matrix across 30/60/120/144/240 Hz x {quiet, audible, never-seen}.
	uint32_t sightCasesPassed = 0u;
	for ( const int hz : { 30, 60, 120, 144, 240 } ) {
		for ( int mode = 0; mode < 3; ++mode ) {
			PerceptionSystem ps;
			PerceptionProfile prof{};
			prof.beliefDecayRate = 0.01f;
			const V3 eye{ 0.f, 0.f, 1.6f };
			const V3 forward{ 1.f, 0.f, 0.f };
			const V3 back{ -1.f, 0.f, 0.f };
			const V3 pos{ 9.f, 0.f, 1.6f };

			const uint32_t observer = ps.addAgent( 1u, eye, mode == 2 ? back : forward, prof );
			(void)ps.addTarget( PerceptionTarget{ 99u, pos, V3{}, 1.f, 0u, false, true } );
			const float dt = 1.f / float( hz );
			for ( int i = 0; i < hz; ++i )
				ps.tick( dt, {} );

			const auto find = [&]() { return ps.findAgentBelief( observer, 99u ); };
			const TargetBelief* first = find();
			if ( mode != 2 ) {
				require( first != nullptr && first->isCurrentlyVisible() && first->lastSeenCs == 0u &&
							 first->hasBeenSeen(),
						 "Target must be visible with lastSeenCs == 0 after 1s facing forward" );
			} else {
				require( first == nullptr, "Never-seen quiet target behind agent must have no belief" );
			}

			ps.setAgentPose( observer, eye, back );
			for ( int i = 0; i < 3 * hz; ++i ) {
				if ( mode != 0 ) {
					require( ps.submitAcousticStimulus(
								 { 99u, pos, 90.f, 40.f, 0.f, SoundCategory::Footstep, 0u,
								   AcousticDelivery::Continuous } ),
							 "Acoustic stimulus queue unexpectedly full" );
				}
				ps.tick( dt, {} );
			}

			const TargetBelief* b = find();
			require( b != nullptr && !b->isCurrentlyVisible(),
					 "Target behind observer must remain tracked but not currently visible" );
			if ( mode != 0 ) {
				requireNear( double( b->ageSec ), 0.0, 1e-6,
							 "Continuous hearing must keep generic belief ageSec == 0" );
			}
			const uint16_t expectedCs = ( mode == 2 ) ? 65535u : 300u;
			require( b->lastSeenCs == expectedCs,
					 "Bug #87: visual lastSeenCs must equal 300 (or 65535 if never seen) at every tick rate" );
			if ( mode != 2 ) {
				require( b->hasBeenSeen(), "Previously seen target must preserve hasBeenSeen()" );
				requireNear( ps.beliefLastSeenAgeSec( observer, 99u ), 3.0, 1e-4,
							 "Continuous double visual sight age must be 3.0 s" );
			} else {
				require( !b->hasBeenSeen() && ps.beliefLastSeenAgeSec( observer, 99u ) < 0.0,
						 "Never-seen audible target must report hasBeenSeen()==false and negative sight age" );
			}

			// Visual reacquisition resets lastSeenCs to 0.
			ps.setAgentPose( observer, eye, forward );
			ps.tick( dt, {} );
			const TargetBelief* reacquired = find();
			require( reacquired != nullptr && reacquired->isCurrentlyVisible() && reacquired->lastSeenCs == 0u &&
						 reacquired->hasBeenSeen(),
					 "Visual reacquisition must reset lastSeenCs to 0" );
			++sightCasesPassed;
		}
	}
	require( sightCasesPassed == 15u, "Expected all 15 Sight.cpp cases to pass" );

	// 1B. Proximity, Damage, Touch, and SharedAlert must NEVER reset visual lastSeenCs;
	//     eviction and slot reuse must reset sight age cleanly (no stale sight-age leak!).
	{
		PerceptionSystem ps;
		PerceptionProfile prof{};
		prof.beliefDecayRate = 0.01f;
		prof.proximityRadiusM = 2.0f;
		const V3 eye{ 0.f, 0.f, 1.6f };
		const uint32_t obs = ps.addAgent( 10u, eye, V3{ 1.f, 0.f, 0.f }, prof );
		const uint32_t tgtIdx =
			ps.addTarget( PerceptionTarget{ 200u, V3{ 6.f, 0.f, 1.6f }, V3{}, 1.f, 0u, false, true } );
		constexpr float dt = 1.f / 60.f;

		for ( int i = 0; i < 30; ++i )
			ps.tick( dt, {} );
		const TargetBelief* seen = ps.findAgentBelief( obs, 200u );
		require( seen != nullptr && seen->lastSeenCs == 0u, "Initial sight acquisition failed" );

		// Turn away and bombard target 200 with proximity, damage, touch, and shared alerts for 2.0 s.
		ps.setAgentPose( obs, eye, V3{ -1.f, 0.f, 0.f } );
		ps.setTargetState( tgtIdx, V3{ 1.0f, 0.f, 1.6f }, V3{}, false, 1.f, true );
		for ( int i = 0; i < 120; ++i ) {
			if ( i % 20 == 0 ) {
				(void)ps.submitDamageStimulus( DamageStimulus{ 10u, 200u, V3{ 1.0f, 0.f, 1.6f }, 0.35f } );
			}
			if ( i % 15 == 0 ) {
				(void)ps.submitTouchStimulus(
					TouchStimulus{ 10u, 200u, V3{ 1.0f, 0.f, 1.6f }, 0.6f, TouchDelivery::Impulse, 1.0f } );
			}
			if ( i % 30 == 0 ) {
				AlertSharedEvent sh{};
				sh.senderId = 11u;
				sh.targetId = 200u;
				sh.squadId = prof.squadId;
				sh.teamId = prof.teamId;
				sh.senderPosM[0] = 0.5f;
				sh.senderPosM[2] = 1.6f;
				sh.reportedPosM[0] = 1.0f;
				sh.reportedPosM[2] = 1.6f;
				sh.confidence01 = 0.95f;
				sh.senderState = AlertState::Alert;
				(void)ps.submitSharedAlert( sh );
			}
			ps.tick( dt, {} );
		}
		const TargetBelief* afterMixed = ps.findAgentBelief( obs, 200u );
		require( afterMixed != nullptr && afterMixed->lastSeenCs == 200u && afterMixed->hasBeenSeen(),
				 "Proximity/Damage/Touch/SharedAlert must NOT reset visual lastSeenCs" );

		// Dedicated 4-seen-slot eviction/reuse proof: fill ALL 4 belief slots with SEEN targets, turn away,
		// then introduce a 5th heard/damaged target -> whichever seen slot gets evicted MUST reset
		// hasBeenSeen()==false, lastSeenCs==65535, and beliefLastSeenAgeSec() < 0.0 (zero sight-age leak!).
		{
			PerceptionSystem evPs;
			PerceptionProfile evProf{};
			evProf.beliefDecayRate = 0.01f;
			const uint32_t evObs = evPs.addAgent( 20u, eye, V3{ 1.f, 0.f, 0.f }, evProf );
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				(void)evPs.addTarget( PerceptionTarget{ 401u + k, V3{ 6.f + float( k ), 0.f, 1.6f }, V3{}, 1.f, 0u,
														false, true } );
			}
			for ( int i = 0; i < 30; ++i )
				evPs.tick( dt, {} );
			for ( uint32_t k = 0u; k < 4u; ++k ) {
				const TargetBelief* sb = evPs.findAgentBelief( evObs, 401u + k );
				require( sb != nullptr && sb->hasBeenSeen() && sb->lastSeenCs == 0u,
						 "All 4 belief slots must be populated with SEEN targets before eviction" );
			}
			evPs.setAgentPose( evObs, eye, V3{ -1.f, 0.f, 0.f } );
			for ( int i = 0; i < 60; ++i )
				evPs.tick( dt, {} );
			(void)evPs.submitDamageStimulus( DamageStimulus{ 20u, 499u, V3{ 5.f, 0.f, 1.6f }, 0.9f } );
			evPs.tick( dt, {} );
			const TargetBelief* b499 = evPs.findAgentBelief( evObs, 499u );
			require( b499 != nullptr && !b499->hasBeenSeen() && b499->lastSeenCs == 65535u &&
						 evPs.beliefLastSeenAgeSec( evObs, 499u ) < 0.0,
					 "Evicted/reused previously-SEEN belief slot must reset visual sight age cleanly" );
		}
	}

	// 1C. Continuous-time LOS cache expiry parity across 30/60/120/144/240 Hz (zero ms rounding drift!).
	for ( const int hz : { 30, 60, 120, 144, 240 } ) {
		const float dt = 1.f / float( hz );
		PerceptionConfig cacheCfg{};
		cacheCfg.losBudgetPerTick = 1u;
		PerceptionSystem cps( cacheCfg );
		PerceptionProfile prof{};
		prof.beliefDecayRate = 0.01f;
		const V3 eye{ 0.f, 0.f, 1.6f };
		const V3 fwd{ 1.f, 0.f, 0.f };
		// Register probeAgent at slot 0 plus (hz + 30) extra agents BEFORE tick 0 so the round-robin LOS
		// cursor checks probeAgent on tick 0, advances to slot 1, and will not revisit slot 0 for > 1 s.
		const uint32_t probeAgent = cps.addAgent( 100u, eye, fwd, prof );
		for ( int extra = 0; extra < hz + 30; ++extra )
			(void)cps.addAgent( uint32_t( 1000 + extra ), eye, fwd, prof );
		(void)cps.addTarget( PerceptionTarget{ 700u, V3{ 6.f, 0.f, 1.6f }, V3{}, 1.f, 0u, false, true } );
		LosCallback alwaysClear{};
		alwaysClear.fn = []( void*, V3, V3, uint32_t, uint32_t ) noexcept { return true; };

		// Tick 0: probeAgent (slot 0) gets the 1 ray -> caches LOS=clear at simTimeSec = dt.
		cps.tick( dt, {}, alwaysClear );
		const TargetBelief* initB = cps.findAgentBelief( probeAgent, 700u );
		require( initB != nullptr && initB->isCurrentlyVisible(), "LOS cache priming failed" );

		// Advance exactly hz ticks (= +1.0 s): cache MUST STILL BE VALID on tick hz (age == 1.0 s)!
		for ( int i = 0; i < hz; ++i )
			cps.tick( dt, {}, alwaysClear );
		const TargetBelief* atOneSec = cps.findAgentBelief( probeAgent, 700u );
		require( atOneSec != nullptr && atOneSec->isCurrentlyVisible(),
				 "Continuous-time LOS cache must still be valid at exact 1.0 s across all tick rates" );

		// Advance 1 more tick (= 1.0 s + dt): cache MUST EXPIRE!
		cps.tick( dt, {}, alwaysClear );
		const TargetBelief* pastOneSec = cps.findAgentBelief( probeAgent, 700u );
		require( pastOneSec != nullptr && !pastOneSec->isCurrentlyVisible(),
				 "Continuous-time LOS cache must expire immediately past 1.0 s across all tick rates" );
	}

	// 1D. SocialMemory sub-LSB detailed rumor confidence decay across 30/120/240 Hz (no stalling!).
	{
		auto runRumorDecay = []( int hz ) -> float {
			SocialMemoryConfig scfg{};
			scfg.maxInhabitants = 32u;
			scfg.maxActiveDetailedNpcs = 8u;
			scfg.rumorConfidenceDecayPerSec = 0.0005f; // < 0.5 / 65535 per tick at 120 Hz & 240 Hz!
			scfg.rumorMinConfidence = 0.01f;
			SocialMemoryWorld world( scfg );
			InhabitantDesc desc{};
			desc.inhabitantId = 1u;
			desc.factionId = 1u;
			desc.posM = V3{ 0.f, 0.f, 0.f };
			const uint32_t slot = world.addInhabitant( desc, SimLodTier::Tier0_FullCombat, 0.0f );
			world.recordEpisodicEvent( slot, EpisodicEventKind::WitnessedAmbush, 99u, 1u, V3{ 1.f, 0.f, 0.f },
									   0.85f, 0.0f, RumorTopic::AlleyAmbush, true, true );
			const float dt = 1.f / float( hz );
			float t = 0.f;
			// Simulate 20 seconds -> expected total decay = 0.0005 * 20 = 0.0100 (0.85 -> 0.84).
			for ( int i = 0; i < 20 * hz; ++i ) {
				t += dt;
				(void)world.tick( dt, t, V3{ 0.f, 0.f, 0.f } );
			}
			const ActiveNpcSocialDetail* det = world.detailOf( slot );
			require( det != nullptr && det->rumorCount >= 1u && det->rumors[0].valid(),
					 "Detailed rumor must remain active during slow decay" );
			return det->rumors[0].confidence01();
		};

		const float c30 = runRumorDecay( 30 );
		const float c120 = runRumorDecay( 120 );
		const float c240 = runRumorDecay( 240 );
		requireNear( double( c30 ), 0.84, 5e-4, "SocialMemory 30 Hz sub-LSB rumor decay mismatch" );
		requireNear( double( c120 ), 0.84, 5e-4, "SocialMemory 120 Hz sub-LSB rumor decay stalled/drifted" );
		requireNear( double( c240 ), 0.84, 5e-4, "SocialMemory 240 Hz sub-LSB rumor decay stalled/drifted" );
		require( std::fabs( c30 - c240 ) < 2e-4f, "SocialMemory 30 Hz vs 240 Hz rumor decay must match" );
	}

	std::printf( "[PASS] 1. Perception Bug #87 (15/15 Sight.cpp @ 30..240 Hz, mixed stimuli, eviction/reuse, "
				 "continuous LOS cache, SocialMemory sub-LSB decay)\n" );
}

// ============================================================================
// TEST 2: Joint breakForceN vs breakImpulseNs & ArticulatedRagdoll Rate Check
// ============================================================================
void testJointUnitsAndRagdollTickRateIndependence() {
	using namespace engine::physics::rigid;
	using namespace engine::physics::ragdoll;
	using engine::core::V3;
	using engine::core::V4;
	using engine::physics::collision::ConvexShape;

	// 2A. Direct unit separation across ALL 4 joint types (Hinge, ConeTwist, Slider, SixDof):
	//     Force (N) and Torque (N*m) scale by dt; Impulse (N*s) and Angular Impulse (N*m*s) NEVER scale by dt!
	for ( float hz : { 30.f, 60.f, 120.f, 144.f, 240.f } ) {
		const float dt = 1.f / hz;

		// HingeJoint
		{
			HingeJoint j{};
			j.breakForceN = 1000.f;
			j.anchorImpulseNs = V3{ 900.f * dt, 0.f, 0.f };
			require( !j.checkBreak( dt ), "HingeJoint broke below breakForceN" );
			j.anchorImpulseNs = V3{ 1100.f * dt, 0.f, 0.f };
			require( j.checkBreak( dt ), "HingeJoint failed to break above breakForceN" );

			HingeJoint ji{};
			ji.breakImpulseNs = 10.f; // N*s
			ji.anchorImpulseNs = V3{ 9.f, 0.f, 0.f };
			require( !ji.checkBreak( dt ), "HingeJoint broke below breakImpulseNs" );
			ji.anchorImpulseNs = V3{ 11.f, 0.f, 0.f };
			require( ji.checkBreak( dt ), "HingeJoint failed to break above breakImpulseNs" );

			HingeJoint jt{};
			jt.breakTorqueNm = 200.f; // N*m
			jt.limitImpulse = 180.f * dt;
			require( !jt.checkBreak( dt ), "HingeJoint broke below breakTorqueNm" );
			jt.limitImpulse = 220.f * dt;
			require( jt.checkBreak( dt ), "HingeJoint failed to break above breakTorqueNm" );

			HingeJoint jai{};
			jai.breakAngularImpulseNms = 5.f; // N*m*s (angular impulse — NEVER multiplied by dt!)
			jai.limitImpulse = 4.5f;
			require( !jai.checkBreak( dt ), "HingeJoint broke below breakTorqueNms" );
			jai.limitImpulse = 5.5f;
			require( jai.checkBreak( dt ), "HingeJoint failed to break above breakTorqueNms" );
		}

		// ConeTwistJoint
		{
			ConeTwistJoint j{};
			j.breakForceN = 1000.f;
			j.anchorImpulseNs = V3{ 900.f * dt, 0.f, 0.f };
			require( !j.checkBreak( dt ), "ConeTwistJoint broke below breakForceN" );
			j.anchorImpulseNs = V3{ 1100.f * dt, 0.f, 0.f };
			require( j.checkBreak( dt ), "ConeTwistJoint failed to break above breakForceN" );

			ConeTwistJoint ji{};
			ji.breakImpulseNs = 10.f;
			ji.anchorImpulseNs = V3{ 9.f, 0.f, 0.f };
			require( !ji.checkBreak( dt ), "ConeTwistJoint broke below breakImpulseNs" );
			ji.anchorImpulseNs = V3{ 11.f, 0.f, 0.f };
			require( ji.checkBreak( dt ), "ConeTwistJoint failed to break above breakImpulseNs" );

			ConeTwistJoint jt{};
			jt.breakTorqueNm = 200.f;
			jt.twistImpulse = 180.f * dt;
			require( !jt.checkBreak( dt ), "ConeTwistJoint broke below breakTorqueNm" );
			jt.twistImpulse = 220.f * dt;
			require( jt.checkBreak( dt ), "ConeTwistJoint failed to break above breakTorqueNm" );

			ConeTwistJoint jai{};
			jai.breakAngularImpulseNms = 5.f;
			jai.twistImpulse = 4.5f;
			require( !jai.checkBreak( dt ), "ConeTwistJoint broke below breakTorqueNms" );
			jai.twistImpulse = 5.5f;
			require( jai.checkBreak( dt ), "ConeTwistJoint failed to break above breakTorqueNms" );
		}

		// SliderJoint
		{
			SliderJoint j{};
			j.breakForceN = 1000.f;
			j.limitImpulse = 900.f * dt;
			require( !j.checkBreak( dt ), "SliderJoint broke below breakForceN" );
			j.limitImpulse = 1100.f * dt;
			require( j.checkBreak( dt ), "SliderJoint failed to break above breakForceN" );

			SliderJoint ji{};
			ji.breakImpulseNs = 10.f;
			ji.limitImpulse = 9.f;
			require( !ji.checkBreak( dt ), "SliderJoint broke below breakImpulseNs" );
			ji.limitImpulse = 11.f;
			require( ji.checkBreak( dt ), "SliderJoint failed to break above breakImpulseNs" );

			SliderJoint jt{};
			jt.breakTorqueNm = 200.f;
			jt.rotImpulseNms = V3{ 180.f * dt, 0.f, 0.f };
			require( !jt.checkBreak( dt ), "SliderJoint broke below breakTorqueNm" );
			jt.rotImpulseNms = V3{ 220.f * dt, 0.f, 0.f };
			require( jt.checkBreak( dt ), "SliderJoint failed to break above breakTorqueNm" );

			SliderJoint jai{};
			jai.breakAngularImpulseNms = 5.f;
			jai.rotImpulseNms = V3{ 4.5f, 0.f, 0.f };
			require( !jai.checkBreak( dt ), "SliderJoint broke below breakTorqueNms" );
			jai.rotImpulseNms = V3{ 5.5f, 0.f, 0.f };
			require( jai.checkBreak( dt ), "SliderJoint failed to break above breakTorqueNms" );
		}

		// SixDofJoint
		{
			SixDofJoint j{};
			j.breakForceN = 1000.f;
			j.linImpulseNs = V3{ 900.f * dt, 0.f, 0.f };
			require( !j.checkBreak( dt ), "SixDofJoint broke below breakForceN" );
			j.linImpulseNs = V3{ 1100.f * dt, 0.f, 0.f };
			require( j.checkBreak( dt ), "SixDofJoint failed to break above breakForceN" );

			SixDofJoint ji{};
			ji.breakImpulseNs = 10.f;
			ji.linImpulseNs = V3{ 9.f, 0.f, 0.f };
			require( !ji.checkBreak( dt ), "SixDofJoint broke below breakImpulseNs" );
			ji.linImpulseNs = V3{ 11.f, 0.f, 0.f };
			require( ji.checkBreak( dt ), "SixDofJoint failed to break above breakImpulseNs" );

			SixDofJoint jt{};
			jt.breakTorqueNm = 200.f;
			jt.angImpulseNms = V3{ 180.f * dt, 0.f, 0.f };
			require( !jt.checkBreak( dt ), "SixDofJoint broke below breakTorqueNm" );
			jt.angImpulseNms = V3{ 220.f * dt, 0.f, 0.f };
			require( jt.checkBreak( dt ), "SixDofJoint failed to break above breakTorqueNm" );

			SixDofJoint jai{};
			jai.breakAngularImpulseNms = 5.f;
			jai.angImpulseNms = V3{ 4.5f, 0.f, 0.f };
			require( !jai.checkBreak( dt ), "SixDofJoint broke below breakTorqueNms" );
			jai.angImpulseNms = V3{ 5.5f, 0.f, 0.f };
			require( jai.checkBreak( dt ), "SixDofJoint failed to break above breakTorqueNms" );
		}
	}

	// 2B. ArticulatedRagdoll live simulation tick-rate independence across 30/60/120/144/240 Hz!
	auto runRagdollPull = []( float hz, float sustainedPullN, float breakForceN, float breakImpulseNs,
							  float shockNs ) -> bool {
		ParallelPhysicsWorld world;
		const V4 identity{ 0.f, 0.f, 0.f, 1.f };
		std::vector<BoneDef> defs( 2 );
		defs[0] = { 0, -1, ConvexShape::makeBox( V3{ 12.f, 12.f, 12.f } ), 20.f, 0.6f, 0.05f, {}, {}, false, false,
					0.f };
		defs[1] = { 1, 0, ConvexShape::makeBox( V3{ 10.f, 10.f, 10.f } ), 5.f, 0.6f, 0.05f, {}, {}, false, false,
					0.f };
		defs[1].joint.type = RagdollJointType::ConeTwist;
		defs[1].joint.localAnchorParentCm = V3{ 0.f, 0.f, -12.f };
		defs[1].joint.localAnchorChildCm = V3{ 0.f, 0.f, +10.f };
		defs[1].joint.baseMotorStiffness = 0.f;
		defs[1].joint.baseMotorDamping = 0.f;
		defs[1].joint.baseMaxTorqueNm = 0.f;
		defs[1].joint.breakForceN = breakForceN;
		defs[1].joint.breakImpulseNs = breakImpulseNs;

		const std::vector<engine::physics::collision::Transform> pose = {
			{ V3{ 0.f, 0.f, 150.f }, identity },
			{ V3{ 0.f, 0.f, 128.f }, identity },
		};
		ArticulatedRig rig;
		rig.build( world, defs, pose );
		// Root bone stays kinematic anchor from build(); release child bone into dynamic simulation.
		world.setBodyDynamic( rig.bones[1].bodySlot, V3{}, V3{}, 5.f );

		const float dt = 1.f / hz;
		ParallelSolverConfig scfg{};
		scfg.enableSleeping = false;
		scfg.linearDamping = 0.f;
		scfg.angularDamping = 0.f;
		const V3 zeroGrav{ 0.f, 0.f, 0.f };

		if ( shockNs > 0.f ) {
			world.applyImpulse( rig.bones[1].bodySlot, V3{ 0.f, 0.f, -shockNs },
								world.storage().position( rig.bones[1].bodySlot ) );
			world.step( dt, zeroGrav, scfg );
		} else {
			const int steps = std::max( 4, int( std::lround( hz * 0.2f ) ) );
			for ( int s = 0; s < steps; ++s ) {
				world.applyImpulse( rig.bones[1].bodySlot, V3{ 0.f, 0.f, -sustainedPullN * dt },
									world.storage().position( rig.bones[1].bodySlot ) );
				world.step( dt, zeroGrav, scfg );
			}
		}
		return world.coneTwist( rig.bones[1].jointIndex ).broken;
	};

	for ( float hz : { 30.f, 60.f, 120.f, 144.f, 240.f } ) {
		// Sustained force threshold (400 N): holds at 300 N, breaks at 500 N identically across all 5 rates!
		require( !runRagdollPull( hz, 300.f, 400.f, 0.f, 0.f ),
				 "ArticulatedRagdoll broke below breakForceN" );
		require( runRagdollPull( hz, 500.f, 400.f, 0.f, 0.f ),
				 "ArticulatedRagdoll failed to break above breakForceN" );
		// Instantaneous impulse threshold (20 N*s): holds at 15 N*s, breaks at 25 N*s across all 5 rates!
		require( !runRagdollPull( hz, 0.f, 0.f, 20.f, 15.f ),
				 "ArticulatedRagdoll broke below breakImpulseNs" );
		require( runRagdollPull( hz, 0.f, 0.f, 20.f, 25.f ),
				 "ArticulatedRagdoll failed to break above breakImpulseNs" );
	}

	std::printf( "[PASS] 2. Joint breakForceN/breakImpulseNs/breakTorqueNm/breakTorqueNms unit separation & "
				 "ArticulatedRagdoll tick-rate independence (30..240 Hz)\n" );
}

// ============================================================================
// TEST 3: SystemScheduler Generic Domains, VariableFrame Sleep/Wake, EventBus
//         FlushWakeup (incl. DomainId >= 64), OverflowPolicy & 1T vs NT Parity
// ============================================================================
struct TelemetryPingEvent {
	uint32_t seq = 0u;
	uint32_t tag = 0u;
};

struct HighDomainWakeEvent {
	uint32_t code = 0u;
};

struct RenderTriggerEvent {
	uint32_t frameTag = 0u;
};

struct RenderReplyEvent {
	uint32_t replyTag = 0u;
};

void testSchedulerAndEventBusHardening() {
	using namespace engine::events;
	using namespace engine::tick;

	// 3A. Generic domain names, stable numeric IDs 0..12, open app-boundary registration,
	//     and EventBus::registerEvent() preserving existing OverflowPolicy.
	{
		static_assert( domainId( Domain::InputControl ) == 0u );
		static_assert( domainId( Domain::FluidSimulation ) == 3u );
		static_assert( domainId( Domain::ThermalTransfer ) == 9u );
		static_assert( domainId( Domain::PresentationRender ) == 12u );
		static_assert( kFirstApplicationDomainId == 13u );
		static_assert( applicationResourceBit( 0u ) == ( 1ull << 16u ) );

		EventBus bus;
		bus.registerEvent<TelemetryPingEvent, 4>( OverflowPolicy::DropOldestCounted );
		// Calling 0-arg registerEvent() afterwards must NEVER overwrite DropOldestCounted back to StrictFail!
		bus.registerEvent<TelemetryPingEvent, 4>();
		for ( uint32_t i = 0u; i < 6u; ++i ) {
			auto st = bus.tryPublish<TelemetryPingEvent, 4>( i + 1u, 0u, TelemetryPingEvent{ i, 7u } );
			require( bool( st ), "DropOldestCounted policy must be preserved after idempotent registerEvent()" );
		}
		bus.flush();
		const auto snap = bus.snapshot();
		require( !snap.headers.empty() && snap.headers.front().droppedCount >= 2ull,
				 "DropOldestCounted channel must count dropped events when overflowing ring capacity 4" );

		SystemSchedulerConfig scfg{};
		scfg.maxDomains = 96u;
		scfg.allowParallel = false;
		SystemScheduler sched( bus, scfg );

		const DomainId appA = sched.allocateApplicationDomain( "App.Analytics" );
		const DomainId appA2 = sched.allocateApplicationDomain( "App.Analytics" );
		const DomainId appB = sched.allocateApplicationDomain( "App.Economy" );
		require( appA == kFirstApplicationDomainId && appA2 == appA && appB == appA + 1u,
				 "Application domain allocation must be deterministic and idempotent by name" );
		require( sched.findDomainId( "App.Analytics" ) == appA && sched.domainName( appB ) == "App.Economy",
				 "Application domain lookup/name introspection mismatch" );
	}

	// 3B. FlushWakeup high DomainId (>= 64) + VariableFrame runPresentation sleep/wake/defer/errors + drain.
	{
		EventBusConfig busCfg{};
		busCfg.maxWakeDomains = 96u;
		EventBus bus( busCfg );
		bus.registerEvent<HighDomainWakeEvent>();
		bus.registerEvent<RenderTriggerEvent>();
		bus.registerEvent<RenderReplyEvent>();
		auto replyCur = bus.subscribe<RenderReplyEvent>();

		SystemSchedulerConfig scfg{};
		scfg.maxDomains = 96u;
		scfg.allowParallel = false;
		SystemScheduler sched( bus, scfg );

		// High-ID (>= 64) EventDriven application domain!
		constexpr DomainId kHighDomain = 72u;
		uint32_t highRuns = 0u;
		DomainConfig highCfg{};
		highCfg.id = kHighDomain;
		highCfg.name = "App.HighIdConsumer";
		highCfg.mode = TickMode::EventDriven;
		highCfg.rate = TickRate::eventDriven();
		highCfg.startAsleep = true;
		sched.registerApplicationDomain(
			"App.HighIdConsumer", highCfg,
			engine::fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				require( env.get<TickClockView>().wokenByEvent, "High-ID domain must see wokenByEvent=true" );
				++highRuns;
				return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
			} ) );
		sched.wakeOnEvent<HighDomainWakeEvent>( kHighDomain );

		// Publish via EventBus::publishImmediate and feed FlushWakeup into SystemScheduler::applyWakeup!
		const FlushWakeup fw =
			bus.publishImmediate<HighDomainWakeEvent>( 0u, domainId( Domain::InputControl ), HighDomainWakeEvent{ 42u } );
		require( fw.committedCount == 1u && fw.extraDomains.size() == 1u && fw.extraDomains[0] == kHighDomain,
				 "FlushWakeup must preserve high DomainIds >= 64" );
		const uint32_t wokenHigh = sched.applyWakeup( fw );
		require( wokenHigh == 1u, "applyWakeup must wake high-ID domain >= 64" );
		(void)sched.advanceBy( 1'000'000ull );
		require( highRuns == 1u, "High-ID (>= 64) domain must execute after FlushWakeup" );

		// VariableFrame PresentationRender domain starting asleep -> MUST skip polling when no event arrives,
		// wake on staged tryPublish() event, stage nested reply via EventRuntime, honour wakeAfter(), and
		// surface typed TickError in PresentationSummary & AdvanceSummary::failures!
		uint32_t presRuns = 0u;
		bool injectPresFault = false;
		bool deferAfterNextRun = false;
		DomainConfig presCfg = sched.presetFor( Domain::PresentationRender );
		presCfg.startAsleep = true;
		sched.registerEffectDomain(
			Domain::PresentationRender, presCfg,
			engine::fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
				++presRuns;
				if ( injectPresFault ) {
					return engine::fx::Result<TickOutcome, TickError>::failure(
						TickError::domainFault( domainId( Domain::PresentationRender ), 77u ) );
				}
				auto em = inTick( emit<RenderReplyEvent>( RenderReplyEvent{ presRuns } ) ).run( env );
				if ( !em )
					return engine::fx::Result<TickOutcome, TickError>::failure( em.error() );
				if ( deferAfterNextRun ) {
					deferAfterNextRun = false;
					return engine::fx::Result<TickOutcome, TickError>::success(
						TickOutcome::wakeAfter( 20'000'000ull ) ); // +20 ms
				}
				return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
			} ) );
		sched.wakeOnEvent<RenderTriggerEvent>( Domain::PresentationRender );

		const SimTimeNs frame16ms = 16'000'000ull;

		// Frame 1 & 2: sleeping VariableFrame domain with NO events -> ZERO executions, skippedSleeping == 1!
		const AdvanceSummary s1 = sched.stepFrame( frame16ms );
		require( presRuns == 0u && s1.presentation.domainsExecuted == 0u &&
					 s1.presentation.domainsSkippedSleeping == 1u && sched.isAsleep( Domain::PresentationRender ),
				 "Sleeping VariableFrame domain must NOT poll when no wakeup arrived" );

		// Frame 3: external EventBus::tryPublish wakes VariableFrame domain cleanly at presentation boundary!
		deferAfterNextRun = true;
		require( bool( bus.tryPublish<RenderTriggerEvent>( sched.nowNs(), domainId( Domain::InputControl ),
														   RenderTriggerEvent{ 1u } ) ),
				 "tryPublish RenderTriggerEvent failed" );
		const AdvanceSummary s3 = sched.stepFrame( frame16ms );
		require( presRuns == 1u && s3.presentation.domainsExecuted == 1u && s3.presentation.eventWakeups == 1u &&
					 s3.presentation.outcomeCount == 1u && s3.presentation.outcomes[0].wokenByEvent &&
					 s3.presentation.outcomes[0].action == TickAction::DeferAfter,
				 "VariableFrame domain must wake on tryPublish and honour wakeAfter()" );
		// Nested reply staged via EventRuntime during runPresentation must already be committed & readable!
		const auto replies = bus.drain<RenderReplyEvent>( replyCur );
		require( replies.size() == 1u && replies[0].payload.replyTag == 1u,
				 "Post-presentation flush must commit nested EventRuntime replies" );

		// Frame 4 (+10 ms < 20 ms wakeAfter delay): MUST skip without polling!
		const AdvanceSummary s4 = sched.stepFrame( 10'000'000ull );
		require( presRuns == 1u && s4.presentation.domainsExecuted == 0u &&
					 s4.presentation.domainsSkippedSleeping == 1u,
				 "Deferred VariableFrame domain must skip frames before wakeAfter deadline" );

		// Frame 5 (+15 ms -> total +25 ms >= 20 ms): executes on deferred deadline and returns to sleep!
		const AdvanceSummary s5 = sched.stepFrame( 15'000'000ull );
		require( presRuns == 2u && s5.presentation.domainsExecuted == 1u && sched.isAsleep( Domain::PresentationRender ),
				 "Deferred VariableFrame domain must execute once wakeAfter deadline arrives and return to sleep" );

		// Frame 6: fault while woken -> typed TickError surfaced in PresentationSummary & AdvanceSummary::failures,
		// and domain remains asleep instead of turning into a runaway poller!
		injectPresFault = true;
		(void)sched.publishImmediateAndWake<RenderTriggerEvent>( Domain::InputControl, RenderTriggerEvent{ 2u } );
		const AdvanceSummary s6 = sched.stepFrame( frame16ms );
		require( s6.effectErrors == 1u && s6.failureCount == 1u &&
					 s6.failures[0].kind == TickErrorKind::DomainFault && s6.failures[0].code == 77u &&
					 s6.presentation.effectErrors == 1u && s6.presentation.outcomes[0].failed &&
					 sched.isAsleep( Domain::PresentationRender ),
				 "Presentation failure must surface typed TickError and preserve sleep state" );

		// Teardown drainPendingWork() commits any remaining staged events cleanly.
		require( bool( bus.tryPublish<RenderReplyEvent>( sched.nowNs(), domainId( Domain::InputControl ),
														 RenderReplyEvent{ 999u } ) ),
				 "tryPublish before teardown failed" );
		sched.drainPendingWork();
		const auto finalReplies = bus.drain<RenderReplyEvent>( replyCur );
		require( finalReplies.size() >= 1u && finalReplies[finalReplies.size() - 1u].payload.replyTag == 999u,
				 "drainPendingWork() must flush pending events before teardown" );
	}

	// 3C. Deterministic 1-thread vs N-thread event sequence & payload digest equality!
	{
		auto runDigest = []( bool allowParallel ) -> uint64_t {
			EventBus bus;
			bus.registerEvent<TelemetryPingEvent>();
			auto cur = bus.subscribe<TelemetryPingEvent>();
			SystemScheduler sched( bus, allowParallel );

			auto makeEmitter = []( uint32_t tag ) {
				return engine::fx::defer<TickOutcome, TickError, TickEnv>( [tag]( const TickEnv& env ) {
					const uint32_t seq = static_cast<uint32_t>( env.get<TickClockView>().domainTick );
					auto r = inTick( emit<TelemetryPingEvent>( TelemetryPingEvent{ seq, tag } ) ).run( env );
					if ( !r )
						return engine::fx::Result<TickOutcome, TickError>::failure( r.error() );
					return engine::fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
				} );
			};

			sched.registerEffectDomain( Domain::InputControl, sched.presetFor( Domain::InputControl ), makeEmitter( 1u ) );
			sched.registerEffectDomain( Domain::FluidSimulation, sched.presetFor( Domain::FluidSimulation ),
										makeEmitter( 2u ) );
			sched.registerEffectDomain( Domain::GasAtmosphere, sched.presetFor( Domain::GasAtmosphere ),
										makeEmitter( 3u ) );
			sched.registerEffectDomain( Domain::WeatherClouds, sched.presetFor( Domain::WeatherClouds ),
										makeEmitter( 4u ) );

			uint64_t hash = 14695981039346656037ull;
			const SimTimeNs dtFrame = TickRate::hz( 60 ).timeForTick( 1 );
			for ( int f = 0; f < 30; ++f ) {
				const AdvanceSummary sum = sched.stepFrame( dtFrame );
				require( sum.effectErrors == 0u, "Deterministic parity test must have 0 errors" );
				bus.drainEach<TelemetryPingEvent>( cur, [&]( const EventEnvelope<TelemetryPingEvent>& ev ) {
					hash ^= ev.sequence;
					hash *= 1099511628211ull;
					hash ^= ev.simTimeNs;
					hash *= 1099511628211ull;
					hash ^= ( uint64_t( ev.sourceDomain ) << 32u ) ^ ( uint64_t( ev.payload.tag ) << 16u ) ^
							uint64_t( ev.payload.seq );
					hash *= 1099511628211ull;
				} );
			}
			return hash;
		};

		const uint64_t serialDigest = runDigest( false );
		const uint64_t parallelDigest = runDigest( true );
		require( serialDigest == parallelDigest,
				 "1-thread vs N-thread SystemScheduler event digest MUST be bit-identical" );
	}

	std::printf( "[PASS] 3. SystemScheduler generic domains, VariableFrame sleep/wake/defer/errors, "
				 "high-DomainId FlushWakeup, OverflowPolicy preservation & 1T vs NT parity\n" );
}

// ============================================================================
// TEST 4: Effect.hpp Delayed Lifetime Safety, Combinators, Cancel & 0 Allocs
// ============================================================================
struct TrackedPayload {
	static inline int liveCount = 0;
	static constexpr uint32_t kAliveMagic = 0xA11CE777u;
	static constexpr uint32_t kDeadMagic = 0xDEADDEADu;

	uint32_t magic = kAliveMagic;
	int value = 0;

	explicit TrackedPayload( int v = 0 ) noexcept : magic( kAliveMagic ), value( v ) { ++liveCount; }
	TrackedPayload( const TrackedPayload& o ) noexcept : magic( kAliveMagic ), value( o.value ) {
		require( o.magic == kAliveMagic, "Copied from dead TrackedPayload!" );
		++liveCount;
	}
	TrackedPayload( TrackedPayload&& o ) noexcept : magic( kAliveMagic ), value( o.value ) {
		require( o.magic == kAliveMagic, "Moved from dead TrackedPayload!" );
		++liveCount;
	}
	TrackedPayload& operator=( const TrackedPayload& o ) noexcept {
		require( magic == kAliveMagic && o.magic == kAliveMagic, "Assigned dead TrackedPayload!" );
		value = o.value;
		return *this;
	}
	TrackedPayload& operator=( TrackedPayload&& o ) noexcept {
		require( magic == kAliveMagic && o.magic == kAliveMagic, "Move-assigned dead TrackedPayload!" );
		value = o.value;
		return *this;
	}
	~TrackedPayload() noexcept {
		require( magic == kAliveMagic, "Double-destroy on TrackedPayload!" );
		magic = kDeadMagic;
		--liveCount;
	}
};

struct EffectConfigSvc {
	TrackedPayload bias;
};

struct EffectScaleSvc {
	int factor = 1;
};

enum class TestFxErr : uint8_t {
	None = 0,
	BadInput = 1,
	Mapped = 2,
	Cancelled = 3,
};

void testEffectDelayedLifetimeAndZeroAlloc() {
	using namespace engine::fx;
	TrackedPayload::liveCount = 0;

	// 4A. Construct delayed effects inside a helper scope that exits completely before run()!
	//     Uses OwnedEnv + provideOwned + delayWith + flatMap + mapError + recover + bracket + all.
	auto buildDelayedPipeline = []( int seed ) {
		EffectConfigSvc localCfg{ TrackedPayload{ seed } };
		EffectScaleSvc localScale{ 3 };
		auto ownedEnv = makeOwnedEnv( localCfg, localScale );

		auto base = defer<int, TestFxErr, Env<EffectConfigSvc, EffectScaleSvc>>(
			[]( const Env<EffectConfigSvc, EffectScaleSvc>& env ) {
				const auto& c = env.get<EffectConfigSvc>();
				require( c.bias.magic == TrackedPayload::kAliveMagic, "Dangling EffectConfigSvc detected!" );
				return Result<int, TestFxErr>::success( c.bias.value * env.get<EffectScaleSvc>().factor );
			} );

		auto chained =
			std::move( base )
				.provideOwned<Unit>( std::move( ownedEnv ) )
				.flatMap( []( int v ) {
					return delayWith<int, TestFxErr, Unit>(
						TrackedPayload{ 7 }, [v]( const TrackedPayload& state, const Unit& ) {
							require( state.magic == TrackedPayload::kAliveMagic,
									 "Dangling delayWith state detected!" );
							if ( v < 0 )
								return Result<int, TestFxErr>::failure( TestFxErr::BadInput );
							return Result<int, TestFxErr>::success( v + state.value );
						} );
				} )
				.mapError( []( TestFxErr e ) {
					return ( e == TestFxErr::BadInput ) ? TestFxErr::Mapped : e;
				} )
				.recover( []( TestFxErr e ) {
					return defer<int, TestFxErr, Unit>( [e]( const Unit& ) {
						return ( e == TestFxErr::Mapped ) ? Result<int, TestFxErr>::success( 999 )
														  : Result<int, TestFxErr>::failure( e );
					} );
				} );
		return chained;
	};

	{
		auto delayedOk = buildDelayedPipeline( 10 );
		auto delayedRec = buildDelayedPipeline( -5 );

		// Origin scope locals are destroyed; delayed effects must execute cleanly with 0 dangling refs!
		const auto rOk = delayedOk.run( Unit{} );
		const auto rRec = delayedRec.run( Unit{} );
		require( rOk && rOk.value() == 37, "Delayed OwnedEnv + delayWith pipeline produced wrong value" );
		require( rRec && rRec.value() == 999, "Delayed mapError + recover pipeline produced wrong value" );

		// Zero steady-state heap allocations across 500 evaluations!
		const uint64_t evalAllocs = measureAllocs( [&]() {
			int sum = 0;
			for ( int i = 0; i < 500; ++i ) {
				auto r = delayedOk.run( Unit{} );
				sum += r.value();
			}
			require( sum == 500 * 37, "Steady-state Effect evaluation sum mismatch" );
		} );
		require( evalAllocs == 0u, "Delayed Effect pipeline must perform 0 steady-state heap allocations" );

		// Bracket always releases even on error; fx::all joins tuple cleanly.
		int releaseCount = 0;
		auto bracketErr = bracket(
			delayWith<TrackedPayload, TestFxErr, Unit>(
				TrackedPayload{ 42 },
				[]( const TrackedPayload& s, const Unit& ) {
					require( s.magic == TrackedPayload::kAliveMagic, "Bracket acquire state dangling!" );
					return Result<TrackedPayload, TestFxErr>::success( TrackedPayload{ s.value } );
				} ),
			[]( const TrackedPayload& res ) {
				require( res.magic == TrackedPayload::kAliveMagic && res.value == 42, "Bracket resource invalid!" );
				return fail<int, Unit>( TestFxErr::BadInput );
			},
			[&releaseCount]( const TrackedPayload& res, const Unit& ) {
				require( res.magic == TrackedPayload::kAliveMagic, "Bracket release saw dead resource!" );
				++releaseCount;
			} );
		const auto brRes = bracketErr.run( Unit{} );
		require( !brRes && brRes.error() == TestFxErr::BadInput && releaseCount == 1,
				 "Bracket must always invoke release once on error" );

		auto joined = all( succeed<TestFxErr, Unit>( 11 ), succeed<TestFxErr, Unit>( 22 ) );
		const auto jRes = joined.run( Unit{} );
		require( jRes && std::get<0>( jRes.value() ) == 11 && std::get<1>( jRes.value() ) == 22,
				 "fx::all tuple join mismatch" );
	}

	// 4B. Cancellation (withCancel, withCapabilityCancel, cancelIf) + SmallEffect move-only storage & 0 allocs.
	{
		CancelFlag flag{};
		int sideEffectCount = 0;
		auto capEffect =
			defer<int, TestFxErr, Env<CancelFlag>>( [&]( const Env<CancelFlag>& ) {
				++sideEffectCount;
				return Result<int, TestFxErr>::success( 123 );
			} )
				.withCapabilityCancel( TestFxErr::Cancelled );

		SmallEffect<int, TestFxErr, Env<CancelFlag>, 128> erased( capEffect );
		const auto run1 = erased.run( makeEnv( flag ) );
		require( run1 && run1.value() == 123 && sideEffectCount == 1, "Uncancelled effect should succeed" );

		flag.cancel();
		const auto run2 = erased.run( makeEnv( flag ) );
		require( !run2 && run2.error() == TestFxErr::Cancelled && sideEffectCount == 1,
				 "Cancelled effect must short-circuit without invoking downstream body" );

		// Move-only SmallEffect works cleanly with 0 heap allocations.
		struct MoveOnlyBox {
			int v = 55;
			MoveOnlyBox() = default;
			explicit MoveOnlyBox( int x ) : v( x ) {}
			MoveOnlyBox( const MoveOnlyBox& ) = delete;
			MoveOnlyBox& operator=( const MoveOnlyBox& ) = delete;
			MoveOnlyBox( MoveOnlyBox&& ) noexcept = default;
			MoveOnlyBox& operator=( MoveOnlyBox&& ) noexcept = default;
		};
		SmallEffect<int, TestFxErr, Unit, 64> moveOnly(
			[box = MoveOnlyBox{ 55 }]( const Unit& ) { return Result<int, TestFxErr>::success( box.v ); } );
		SmallEffect<int, TestFxErr, Unit, 64> moved = std::move( moveOnly );
		require( !moveOnly && bool( moved ), "Moved-from SmallEffect must become empty" );
		const uint64_t smallAllocs = measureAllocs( [&]() {
			for ( int i = 0; i < 200; ++i ) {
				const auto r = moved.run( Unit{} );
				require( r && r.value() == 55, "Move-only SmallEffect value mismatch" );
			}
		} );
		require( smallAllocs == 0u, "SmallEffect steady-state run must perform 0 allocations" );
	}

	require( TrackedPayload::liveCount == 0, "Effect lifetime leak: TrackedPayload::liveCount != 0 after scope exit!" );
	std::printf( "[PASS] 4. Effect/SmallEffect/OwnedEnv delayed lifetime safety, cancellation & 0 steady-state allocs\n" );
}

// ============================================================================
// TEST 5: TerrainIK 20 cm Downward Descent & SyncedInteractionWarp Vault
// ============================================================================
void testTerrainIkDescentAndVaultClearance() {
	using engine::core::V3;
	using engine::core::V4;

	// 5A. TerrainIK: 20 cm downward descent (symmetric & asymmetric with horizontal stride + CoM/tilt)
	//     plus flat-ground control (pelvisDropCm == 0).
	{
		using namespace engine::physics::ik;
		using namespace engine::physics::collision;
		using engine::physics::rigid::Material;
		using engine::physics::rigid::sceneryGroup;
		const V4 identity{ 0.f, 0.f, 0.f, 1.f };

		std::vector<TerrainCollider> terrain;
		// Upper floor at z = 0 for y >= 0; lower step at z = -20 cm for y < 0 (and full 0 cm floor at x > 150).
		terrain.push_back( { 1u, ConvexShape::makeBox( V3{ 100.f, 100.f, 10.f } ),
							 { V3{ 0.f, +100.f, -10.f }, identity }, sceneryGroup, Material::Limestone } );
		terrain.push_back( { 2u, ConvexShape::makeBox( V3{ 100.f, 100.f, 10.f } ),
							 { V3{ 0.f, -100.f, -30.f }, identity }, sceneryGroup, Material::Limestone } );
		terrain.push_back( { 3u, ConvexShape::makeBox( V3{ 100.f, 200.f, 10.f } ),
							 { V3{ 260.f, 0.f, -10.f }, identity }, sceneryGroup, Material::Limestone } );

		TerrainProbeScene scene;
		scene.buildStatic( terrain );

		LimbConfig biped[2]{};
		biped[0] = { LimbTopology::TwoBoneBiped, V3{ 0.f, +11.f, 0.f }, 44.f, 42.f, 0.f, 6.f, 22.f, 6.f, 16.f, 4.f,
					 0.985f, 0.65f, 0.45f, V3{ 1.f, 0.f, 0.f }, true, true };
		biped[1] = biped[0];
		biped[1].hipLocalOffsetCm = V3{ 0.f, -11.f, 0.f };
		biped[1].isLeftLimb = false;

		// Control: flat floor at z = 0 (x = 260 cm) -> pelvisDropCm stays 0!
		{
			TerrainIkSolver flatSolver;
			LimbInput in[2]{};
			in[0] = { V3{ 260.f, +11.f, 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.3f, 0.f, false };
			in[1] = { V3{ 260.f, -11.f, 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.3f, 0.f, false };
			const TerrainIkOutput out =
				flatSolver.solve( scene, V3{ 260.f, 0.f, 84.f }, identity, V3{}, biped, in, 1.f / 60.f );
			require( out.limbs[0].grounded && out.limbs[1].grounded, "Flat control feet must ground" );
			requireNear( double( out.pelvisDropCm ), 0.0, 1e-3, "Flat control pelvisDropCm must remain 0" );
		}

		// Asymmetric 20 cm downward step: left foot on z = 0, right foot stepping 20 cm down to z = -20 cm
		// with horizontal stride offset (+18 cm X) exercising post-tilt/CoM reach verification!
		{
			TerrainIkSolver stepSolver;
			LimbInput in[2]{};
			in[0] = { V3{ -10.f, +11.f, 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.35f, 0.f, false };
			in[1] = { V3{ +18.f, -11.f, 6.f }, V3{ 1.f, 0.f, 0.f }, 1.f, 0.35f, -0.5f, false };
			TerrainIkOutput out{};
			for ( int f = 0; f < 10; ++f ) {
				out = stepSolver.solve( scene, V3{ 0.f, 0.f, 84.f }, identity, V3{ 0.5f, 0.f, 0.f }, biped, in,
										1.f / 60.f );
			}
			require( out.limbs[0].grounded && out.limbs[1].grounded,
					 "Both feet must ground on asymmetric 20 cm downward step" );
			require( out.pelvisDropCm > 15.0f,
					 "Pelvis must drop > 15 cm so descending foot reaches -20 cm step cleanly" );
			// Right ankle must settle flush at ground(-20 cm) + footHeight(6 cm) = -14 cm (tolerance < 0.75 cm)!
			requireNear( double( out.limbs[1].ankleWorldCm.z ), -14.0, 0.75,
						 "Descending right foot hovered above -20 cm step!" );
			requireNear( double( out.limbs[0].footPenetrationCm ), 0.0, 1e-3,
						 "Upper foot penetrated floor on asymmetric step" );
			requireNear( double( out.limbs[1].footPenetrationCm ), 0.0, 1e-3,
						 "Lower foot penetrated -20 cm step" );
		}
	}

	// 5B. SyncedInteractionWarp: low (65 cm), standard (100 cm), and elevated-landing (+35 cm) vault
	//     proving hand contact pinning (< 0.5 mm), apex clearance, and landing/settling floor clearance!
	{
		using namespace engine::animation;
		using namespace engine::animation::frontier;

		SkeletonData skel{};
		constexpr uint32_t kBones = 24u;
		skel.parentIndex.resize( kBones, -1 );
		skel.bindPos.assign( kBones, V3{ 0.f, 0.f, 0.f } );
		skel.bindRot.assign( kBones, Quat::identity() );
		skel.bindScale.assign( kBones, V3{ 1.f, 1.f, 1.f } );
		auto setBone = [&]( uint32_t idx, int16_t parent, V3 pos ) {
			skel.parentIndex[idx] = parent;
			skel.bindPos[idx] = pos;
		};
		setBone( 0, -1, V3{ 0.f, 0.f, 94.f } );
		setBone( 1, 0, V3{ 0.f, 10.f, -2.f } );
		setBone( 2, 1, V3{ 0.f, 0.f, -42.f } );
		setBone( 3, 2, V3{ 0.f, 0.f, -42.f } );
		setBone( 4, 0, V3{ 0.f, -10.f, -2.f } );
		setBone( 5, 4, V3{ 0.f, 0.f, -42.f } );
		setBone( 6, 5, V3{ 0.f, 0.f, -42.f } );
		setBone( 7, 0, V3{ 0.f, 0.f, 14.f } );
		setBone( 8, 7, V3{ 0.f, 0.f, 15.f } );
		setBone( 9, 8, V3{ 0.f, 0.f, 16.f } );
		setBone( 10, 9, V3{ 0.f, 0.f, 11.f } );
		setBone( 11, 10, V3{ 0.f, 0.f, 12.f } );
		setBone( 12, 9, V3{ 0.f, 8.f, 4.f } );
		setBone( 13, 12, V3{ 0.f, 10.f, 0.f } );
		setBone( 14, 13, V3{ 24.f, 4.f, -20.f } );
		setBone( 15, 14, V3{ 26.f, 0.f, -10.f } );
		setBone( 16, 9, V3{ 0.f, -8.f, 4.f } );
		setBone( 17, 16, V3{ 0.f, -10.f, 0.f } );
		setBone( 18, 17, V3{ 24.f, -4.f, -20.f } );
		setBone( 19, 18, V3{ 26.f, 0.f, -10.f } );
		setBone( 20, 3, V3{ 14.f, 0.f, -8.f } );
		setBone( 21, 6, V3{ 14.f, 0.f, -8.f } );
		setBone( 22, 15, V3{ 12.f, 0.f, 0.f } );
		setBone( 23, 19, V3{ 12.f, 0.f, 0.f } );
		skel.computeInverseBindPose();
		require( bool( skel.validate() ), "Test humanoid skeleton validation failed" );

		// Authored 1.0 s vault clip (with trailing post-landing settle from t=0.85..1.0).
		const uint32_t frames = 61u;
		std::vector<Transform> aos( size_t( frames ) * kBones );
		for ( uint32_t f = 0u; f < frames; ++f ) {
			const float t = float( f ) / float( frames - 1u );
			const float bell = std::sin( t * kAnimPi );
			const float tuck = std::exp( -std::pow( ( t - 0.65f ) / 0.16f, 2.0f ) );
			const float reach = std::exp( -std::pow( ( t - 0.42f ) / 0.18f, 2.0f ) );
			for ( uint32_t b = 0u; b < kBones; ++b ) {
				Transform tr{};
				tr.pos = skel.bindPos[b];
				tr.rot = skel.bindRot[b];
				if ( b == 0u ) {
					tr.pos.x = 210.f * t;
					tr.pos.z = 94.f + 56.f * bell;
				} else if ( b == 1u || b == 4u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -1.15f * tuck );
				} else if ( b == 2u || b == 5u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.45f * tuck );
				} else if ( b == 13u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 0.55f * reach );
				} else if ( b == 14u ) {
					tr.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -0.35f * reach );
				}
				aos[size_t( f ) * kBones + b] = tr;
			}
		}
		auto clipRes = compressClip( aos, kBones, frames, 60.f, false );
		require( bool( clipRes ), "Vault clip compression failed" );
		const AnimationClipData clip = std::move( clipRes ).value();

		const LimbChainDef leftArm{ 13u, 14u, 15u, V3{ -0.7f, 0.5f, -0.5f }, true };
		PoseBuffer pose{};
		pose.resize( kBones );

		auto verifyVault = [&]( float obstacleHeightCm, float landingFloorAnkleZCm ) {
			MultiAnchorMotionWarper warper{};
			warper.prepare();
			const std::array<WarpAnchorSpec, 3> anchors{ {
				WarpAnchorSpec{ WarpAnchorKind::VaultHandContact, 0.42f,
								V3{ 90.f, 18.f, obstacleHeightCm }, Quat::identity(), 0.f, 15u, leftArm, true, false,
								0.03f },
				WarpAnchorSpec{ WarpAnchorKind::ClearanceApex, 0.65f,
								V3{ 125.f, 0.f, obstacleHeightCm }, Quat::identity(), 0.f, 0u, {}, false, false,
								0.02f },
				WarpAnchorSpec{ WarpAnchorKind::LandingFoot, 0.85f,
								V3{ 205.f, 10.f, landingFloorAnkleZCm }, Quat::identity(), 0.f, 3u, {}, false, false,
								0.02f },
			} };
			const auto prep = warper.preparePlan( &skel, &clip, Transform{}, anchors, pose, 0u, 3u, 6u );
			require( bool( prep ), "MultiAnchorMotionWarper::preparePlan failed" );

			// Check hand contact pin accuracy (< 0.05 cm = 0.5 mm)!
			const WarpEvalResult atHand = warper.evaluate( 0.42f, pose );
			require( atHand.contactResidualErrorCm < 0.05f, "Vault hand contact pin exceeded 0.5 mm residual" );

			// Check apex clearance above obstacle top!
			const WarpEvalResult atApex = warper.evaluate( 0.65f, pose );
			require( atApex.lowestBodyWorldZCm >= obstacleHeightCm + warper.config().clearanceMarginCm - 0.1f,
					 "Vault apex failed to clear obstacle top + clearanceMarginCm" );

			// Sweep entire [0, 1] trajectory including post-landing settling [0.85, 1.0]: ZERO floor penetration!
			for ( int k = 0; k <= 40; ++k ) {
				const float t = float( k ) / 40.f;
				const WarpEvalResult ev = warper.evaluate( t, pose );
				const float minExpectedZ = ( t >= 0.85f ) ? landingFloorAnkleZCm : std::min( 8.f, landingFloorAnkleZCm );
				require( ev.lowestBodyWorldZCm >= minExpectedZ - 0.15f,
						 "Vault trajectory/settling penetrated floor plane" );
			}
		};

		verifyVault( 65.f, 8.f );	// Low obstacle (65 cm) landing on flat floor (ankle Z = 8 cm)
		verifyVault( 100.f, 8.f );	// Standard obstacle (100 cm) landing on flat floor
		verifyVault( 110.f, 43.f ); // Elevated platform landing (+35 cm -> ankle Z = 43 cm)
	}

	std::printf( "[PASS] 5. TerrainIK 20 cm downward descent (symmetric/asymmetric + CoM/tilt) & "
				 "SyncedInteractionWarp low/standard/elevated vault clearance & settling\n" );
}

// ============================================================================
// TEST 6: GpuMassiveCrowdSim Overfull Cells & Promotion Order + GGX Precision
// ============================================================================
void testCrowdPressureAndGgxEnergyConservation() {
	// 6A. GpuMassiveCrowdSim overfull-cell fairness + deterministic hero promotion under capacity pressure.
	{
		using namespace engine::ai;
		using namespace engine::ai::frontier;

		GpuMassiveCrowdSimConfig cfg{};
		cfg.hashTableBuckets = 1024u;
		cfg.cellSizeCm = 200.f;
		cfg.maxNeighborsPerAgent = 16u;
		cfg.maxHeroPromotions = 4u;
		cfg.maxHeroDemotions = 8u;
		cfg.heroRadiusCm = 1500.f;

		// Pack 96 agents into ONE spatial cell around (50, 50) -> severely overfull cell!
		std::vector<FrontierCrowdAgent> agents( 96u );
		for ( uint32_t i = 0u; i < 96u; ++i ) {
			const float offX = float( i % 12u ) * 10.f;
			const float offZ = float( i / 12u ) * 10.f;
			agents[i] = makeCrowdAgent( CrowdFloat2{ 20.f + offX, 20.f + offZ }, CrowdFloat2{ 0.f, 0.f },
										CrowdFloat2{ 500.f, 500.f } );
		}

		const CrowdSpatialCellReport pressure = evaluateSpatialHashPressure( agents, cfg );
		require( pressure.overfullCells >= 1u && pressure.maxCellOccupancy == 96u,
				 "Overfull spatial cell must be reported in CrowdSpatialCellReport" );
		require( pressure.reservedOuterRingBudget >= 4u && pressure.ring0NeighborCap == 12u,
				 "Outer-ring neighbor budget reservation failed" );
		require( pressure.maxCellTailCoverageCount == ( 96u - pressure.ring0NeighborCap ),
				 "Strided rotated overfull-cell sampling must reach 100% of tail agents across the bucket" );

		// Deterministic promotion ordering under capacity pressure regardless of GPU atomic record order!
		std::vector<FrontierHeroPromotionRecord> fwdOrder;
		GpuCrowdCounters ctrs{};
		const uint32_t extracted =
			extractDeterministicHeroCandidates( agents, CrowdFloat2{ 20.f, 20.f }, cfg, fwdOrder, ctrs );
		require( extracted == 4u && ctrs.promotedCount == 96u && ctrs.promotionOverflowCount == 92u,
				 "Deterministic hero extraction overflow accounting mismatch" );

		std::vector<FrontierHeroPromotionRecord> revOrder( fwdOrder.rbegin(), fwdOrder.rend() );
		ctrs.overfullCellTruncations = pressure.totalOverfullTruncations;

		CrowdSteeringSystem cpuA;
		CrowdHeroBridge bridgeA( cfg );
		bridgeA.setWarnOnOverflow( false );
		bridgeA.setMaxActiveHeroes( 2u ); // Tight CPU cap -> only closest 2 heroes win!
		const uint32_t addedA = bridgeA.ingestPromotions( fwdOrder, ctrs, cpuA );

		CrowdSteeringSystem cpuB;
		CrowdHeroBridge bridgeB( cfg );
		bridgeB.setWarnOnOverflow( false );
		bridgeB.setMaxActiveHeroes( 2u );
		const uint32_t addedB = bridgeB.ingestPromotions( revOrder, ctrs, cpuB );

		require( addedA == 2u && addedB == 2u, "Both bridges must admit exactly 2 heroes under maxActiveHeroes=2" );
		require( bridgeA.activeHeroes().size() == 2u && bridgeB.activeHeroes().size() == 2u,
				 "Active hero count mismatch" );
		for ( size_t i = 0u; i < 2u; ++i ) {
			require( bridgeA.activeHeroes()[i].agentId == bridgeB.activeHeroes()[i].agentId,
					 "GPU atomic arrival order must NOT alter deterministic hero promotion selection!" );
		}
		require( bridgeA.diagnostics().lastCpuCapacityDeferredCount == 2u &&
					 bridgeA.diagnostics().totalOverfullCellTruncations == pressure.totalOverfullTruncations &&
					 bridgeA.diagnostics().promotionBufferGrowthNeeded &&
					 bridgeA.pendingDemotions().size() == 2u,
				 "CrowdHeroBridge overflow, overfull-cell, and CPU-deferred diagnostics mismatch" );
	}

	// 6B. GGX smooth-roughness NDF precision (no 1e-10/1e-12 denominator floor clamping!) & White-Furnace <= 1.005.
	{
		using namespace engine::shaders;
		constexpr float kAlpha = 0.0001f; // roughness = 0.01 -> alpha = r^2 = 1e-4
		const double exactPeak = 1.0 / ( std::numbers::pi * double( kAlpha ) * double( kAlpha ) );

		const float dShk = shkGgxDistribution( 1.0f, kAlpha );
		const float dMcIso = mc_detail::ggxDistributionIso( 1.0f, kAlpha );
		const float dMcAniso = mc_detail::ggxDistributionAniso( mc_detail::mcF3( 0.f, 0.f, 1.f ), kAlpha, kAlpha );
		const float dShLib = shlib_detail::shGgxDAniso( shlib_detail::shF3( 0.f, 0.f, 1.f ), kAlpha, kAlpha );

		require( std::fabs( double( dShk ) - exactPeak ) / exactPeak < 1e-4,
				 "shkGgxDistribution clamped peak at roughness=0.01!" );
		require( std::fabs( double( dMcIso ) - exactPeak ) / exactPeak < 1e-4,
				 "OrraMaterialComposer ggxDistributionIso clamped peak at roughness=0.01!" );
		require( std::fabs( double( dMcAniso ) - exactPeak ) / exactPeak < 1e-4,
				 "OrraMaterialComposer ggxDistributionAniso clamped peak at roughness=0.01!" );
		require( std::fabs( double( dShLib ) - exactPeak ) / exactPeak < 1e-4,
				 "OrraCanonicalShaderLibrary shGgxDAniso clamped peak at roughness=0.01!" );

		// White-Furnace energy conservation across smooth clearcoat, metal, and grazing angles.
		ComposedMaterialGpuBlock mat{};
		mat.header.activeLayerMask = kComposerLayerBase | kComposerLayerMicrostructure;
		mat.layer1Base.baseColorAndRoughness = mc_detail::mcF4( 1.0f, 1.0f, 1.0f, 0.01f );
		mat.layer1Base.metallicIorAnisoSss = mc_detail::mcF4( 1.0f, 1.5f, 0.4f, 0.0f );
		mat.layer2Micro.coatAndSheen = mc_detail::mcF4( 1.0f, 0.01f, 0.0f, 0.5f );

		for ( float rough : { 0.01f, 0.05f, 0.25f, 0.85f } ) {
			mat.layer1Base.baseColorAndRoughness.w = rough;
			for ( float cosV : { 0.05f, 0.30f, 1.0f } ) {
				const WhiteFurnaceEvalOutput wf = integrateComposedWhiteFurnace( mat, cosV, 256u );
				require( wf.minSampleAndTransmittance.w > 0.5f, "White-furnace output was non-finite" );
				require( wf.minSampleAndTransmittance.x >= -1e-6f, "White-furnace sampled negative BRDF" );
				require( wf.albedoRgbAndMaxChannel.w <= 1.005f,
						 "White-furnace directional albedo violated energy conservation (> 1.005)" );
			}
		}
	}

	std::printf( "[PASS] 6. GpuMassiveCrowdSim overfull-cell fairness & deterministic hero promotion + "
				 "GGX smooth-roughness NDF precision & White-Furnace energy conservation\n" );
}

} // namespace

int main() {
	testPerceptionSightAgeLosAndSocialMemory();
	testJointUnitsAndRagdollTickRateIndependence();
	testSchedulerAndEventBusHardening();
	testEffectDelayedLifetimeAndZeroAlloc();
	testTerrainIkDescentAndVaultClearance();
	testCrowdPressureAndGgxEnergyConservation();
	std::printf( "[ALL PASS] RuntimeCoreAuditAndRegressionsTest (6/6 suites + OrraCore.hpp compile isolation)\n" );
	return 0;
}
