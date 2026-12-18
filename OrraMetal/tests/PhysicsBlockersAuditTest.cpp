// ============================================================================
// PhysicsBlockersAuditTest.cpp — Pure C++20 Verification Suite Closing All
// Physics Blockers Audited in Physics.md:
//   1. Cold-Start Joint Impulse Clearing & Variable-dt Warm-Start Rescaling
//      - Exact Physics.md SixDofJoint counterexample (300 N held load vs
//        400 N break threshold over 10 cold steps -> unbroken, 300 N reported)
//      - Cold-start non-accumulation across Hinge, ConeTwist & Slider joints
//      - Bounded variable-dt warm-start step-ratio rescaling (30 Hz -> 120 Hz)
//      - ArticulatedRig default JointConfig propagation & detach impulse clear
//   2. Euclidean 3-4-5 Resultant Norm & Angular Unit Separation
//      - HingeJoint, SliderJoint & ConeTwistJoint: sqrt(3^2 + 4^2) = 5 stays
//        unbroken against 6, breaks against 4.5 (not Manhattan 7)
//      - breakTorqueNm (N*m, scaled by dt) vs breakAngularImpulseNms (N*m*s)
//   3. TGS-Soft Loss-of-Contact Friction Clearing & Tangent Basis Flip
//      - Jn -> 0 projects tangent impulse to 0 and applies -oldJt (0 residual)
//      - Tangent basis flip across |n.x| == 0.7 preserves physical 3D world
//        friction direction (zero 90-degree cross-slope kick)
//   4. Tick-Rate Independent Physical Sleep Timers (0.5 s at 30 Hz & 240 Hz)
//      - Verified on BOTH TgsSoftCcdSolver and ParallelPhysicsWorld
//   5. Exact Continuous Accel + Linear Drag ODE (30 Hz vs 240 Hz < 1e-5)
//      - Verified on BOTH ParallelPhysicsWorld and TgsSoftCcdSolver + c = 0
//   6. ExactIsland Preflight Capacity Rejection, Non-Convergence Atomic
//      Rollback & Zero Steady-State Heap Allocations
//
// Standalone compile:
//   xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal \
//     OrraMetal/tests/PhysicsBlockersAuditTest.cpp \
//     -o Saved/OrraMetal/PhysicsBlockersAuditTest -lz -lcompression -framework Accelerate
// ============================================================================

#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp"
#include "Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Physics/Rigid/Joints.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <numbers>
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

namespace core = engine::core;
namespace col = engine::physics::collision;
namespace rigid = engine::physics::rigid;
namespace tgs = engine::physics::rigid::frontier;
namespace exact = engine::physics::frontier;
namespace ragdoll = engine::physics::ragdoll;

using core::V3;
using core::V4;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "PhysicsBlockersAuditTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

bool vec3dExactEqual( const exact::Vec3d& a, const exact::Vec3d& b ) noexcept {
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

bool quatdExactEqual( const exact::Quatd& a, const exact::Quatd& b ) noexcept {
	return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

template <std::size_t N>
bool bodiesExactEqual( const std::array<exact::ExactRigidBody, N>& a,
					   const std::array<exact::ExactRigidBody, N>& b ) noexcept {
	for ( std::size_t i = 0u; i < N; ++i ) {
		if ( a[i].bodyId != b[i].bodyId || !vec3dExactEqual( a[i].positionM, b[i].positionM ) ||
			 !quatdExactEqual( a[i].orientation, b[i].orientation ) ||
			 !vec3dExactEqual( a[i].linearVelocityMps, b[i].linearVelocityMps ) ||
			 !vec3dExactEqual( a[i].angularVelocityWorldRadS, b[i].angularVelocityWorldRadS ) )
			return false;
	}
	return true;
}

template <std::size_t N>
bool constraintsExactEqual( const std::array<exact::ExactIslandConstraint, N>& a,
							const std::array<exact::ExactIslandConstraint, N>& b ) noexcept {
	for ( std::size_t i = 0u; i < N; ++i ) {
		if ( !vec3dExactEqual( a[i].normal, b[i].normal ) ||
			 !vec3dExactEqual( a[i].tangent1, b[i].tangent1 ) ||
			 !vec3dExactEqual( a[i].tangent2, b[i].tangent2 ) ||
			 a[i].normalImpulse != b[i].normalImpulse || a[i].tangentImpulse1 != b[i].tangentImpulse1 ||
			 a[i].tangentImpulse2 != b[i].tangentImpulse2 ||
			 a[i].splitPositionImpulse != b[i].splitPositionImpulse )
			return false;
	}
	return true;
}

template <class Fn> uint64_t measureAllocs( Fn&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	fn();
	gTrackAllocs.store( false, std::memory_order_release );
	return gTrackedAllocs.load( std::memory_order_acquire );
}

// ============================================================================
// Suite 1: Cold-Start Joint Impulse Clearing & Variable-dt Warm-Start Rescaling
// ============================================================================
void testColdStartAndWarmStartRescaling() {
	std::printf( "[1/6] Testing Cold-Start Joint Impulse Clearing & Variable-dt Warm-Start Rescaling...\n" );

	// 1A. Exact Physics.md SixDofJoint Counterexample:
	//     Hard-locked SixDofJoint under 300 N held load vs 400 N threshold over 10 cold steps.
	//     Must NEVER accumulate across cold steps (reported force == 300 N, NOT 600 N!).
	{
		rigid::ParallelPhysicsWorld world;
		const auto baseShape = col::ConvexShape::makeBox( { 50.f, 50.f, 50.f } );
		const auto dynShape = col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ); // 0.125 m^3
		const uint32_t slotA = world.addBody( baseShape, { 0.f, 0.f, 0.f }, rigid::identity, 1000.f, true );
		const uint32_t slotB = world.addBody( dynShape, { 0.f, 0.f, 100.f }, rigid::identity, 80.f, false );

		rigid::SixDofJoint j{};
		j.id = 1u;
		j.bodyA = slotA;
		j.bodyB = slotB;
		j.localAnchorACm = { 0.f, 0.f, 50.f };
		j.localAnchorBCm = { 0.f, 0.f, -50.f };
		for ( int k = 0; k < 3; ++k ) {
			j.linear[k].mode = rigid::AxisMode::Locked;
			j.angular[k].mode = rigid::AxisMode::Locked;
		}
		j.compliance = 0.f;
		j.cfm = 0.f;
		j.erp = 0.2f;
		j.breakForceN = 400.f;
		const uint32_t jIdx = world.addSixDofJoint( j );

		rigid::ParallelSolverConfig cfg{};
		cfg.enableWarmStart = false; // Cold start!
		cfg.enableSleeping = false;
		cfg.enableParallel = false;
		cfg.linearDamping = 0.f;
		cfg.angularDamping = 0.f;
		cfg.velocityIterations = 8u;

		constexpr float dt = 1.f / 60.f;
		constexpr float heldLoadN = 300.f;
		float maxForceErrN = 0.f;
		for ( int step = 0; step < 10; ++step ) {
			world.applyImpulse( slotB, V3{ 0.f, 0.f, -heldLoadN * dt }, world.storage().position( slotB ) );
			world.step( dt, V3{ 0.f, 0.f, 0.f }, cfg );

			const auto& sj = world.sixDof( jIdx );
			require( !sj.broken,
					 "Cold-start SixDofJoint falsely broke under 300 N held load vs 400 N threshold!" );
			const float reportedForceN = simd_length( sj.linImpulseNs ) / dt;
			maxForceErrN = std::max( maxForceErrN, std::abs( reportedForceN - heldLoadN ) );
			require( std::abs( reportedForceN - heldLoadN ) < 1.0f,
					 "Cold-start SixDofJoint reported force drifted from exact 300 N held load!" );
		}

		// Positive overload control: 500 N (> 400 N threshold) must break and zero cached impulses.
		world.applyImpulse( slotB, V3{ 0.f, 0.f, -500.f * dt }, world.storage().position( slotB ) );
		world.step( dt, V3{ 0.f, 0.f, 0.f }, cfg );
		require( world.sixDof( jIdx ).broken, "SixDofJoint failed to break under 500 N overload vs 400 N!" );
		require( simd_length( world.sixDof( jIdx ).linImpulseNs ) == 0.f,
				 "Broken SixDofJoint must zero residual linear impulse!" );

		std::printf( "  PASS 1A [Cold-Start SixDofJoint 10 steps]: 300 N held load unbroken (maxErr=%.4f N), "
					 "500 N overload broke cleanly\n",
					 maxForceErrN );
	}

	// 1B. Cold-start non-accumulation across HingeJoint, ConeTwistJoint & SliderJoint.
	{
		constexpr float dt = 1.f / 60.f;
		constexpr float heldLoadN = 300.f;
		rigid::ParallelSolverConfig cfg{};
		cfg.enableWarmStart = false;
		cfg.enableSleeping = false;
		cfg.enableParallel = false;
		cfg.linearDamping = 0.f;
		cfg.angularDamping = 0.f;
		cfg.velocityIterations = 8u;

		// HingeJoint
		{
			rigid::ParallelPhysicsWorld w;
			const uint32_t a =
				w.addBody( col::ConvexShape::makeBox( { 50.f, 50.f, 50.f } ), { 0.f, 0.f, 0.f }, rigid::identity,
						   1000.f, true );
			const uint32_t b =
				w.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 100.f }, rigid::identity,
						   80.f, false );
			rigid::HingeJoint hj{};
			hj.bodyA = a;
			hj.bodyB = b;
			hj.localAnchorACm = { 0.f, 0.f, 50.f };
			hj.localAnchorBCm = { 0.f, 0.f, -50.f };
			hj.compliance = 0.f;
			hj.cfm = 0.f;
			hj.breakForceN = 400.f;
			const uint32_t idx = w.addHingeJoint( hj );
			for ( int s = 0; s < 10; ++s ) {
				w.applyImpulse( b, V3{ 0.f, 0.f, -heldLoadN * dt }, w.storage().position( b ) );
				w.step( dt, V3{}, cfg );
				require( !w.hinge( idx ).broken, "Cold-start HingeJoint falsely broke under 300 N held load!" );
				const float fN = simd_length( w.hinge( idx ).anchorImpulseNs ) / dt;
				require( std::abs( fN - heldLoadN ) < 1.5f,
						 "Cold-start HingeJoint reaction force accumulated across steps!" );
			}
		}

		// ConeTwistJoint
		{
			rigid::ParallelPhysicsWorld w;
			const uint32_t a =
				w.addBody( col::ConvexShape::makeBox( { 50.f, 50.f, 50.f } ), { 0.f, 0.f, 0.f }, rigid::identity,
						   1000.f, true );
			const uint32_t b =
				w.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 100.f }, rigid::identity,
						   80.f, false );
			rigid::ConeTwistJoint cj{};
			cj.bodyA = a;
			cj.bodyB = b;
			cj.localAnchorACm = { 0.f, 0.f, 50.f };
			cj.localAnchorBCm = { 0.f, 0.f, -50.f };
			cj.compliance = 0.f;
			cj.cfm = 0.f;
			cj.breakForceN = 400.f;
			const uint32_t idx = w.addConeTwistJoint( cj );
			for ( int s = 0; s < 10; ++s ) {
				w.applyImpulse( b, V3{ 0.f, 0.f, -heldLoadN * dt }, w.storage().position( b ) );
				w.step( dt, V3{}, cfg );
				require( !w.coneTwist( idx ).broken,
						 "Cold-start ConeTwistJoint falsely broke under 300 N held load!" );
				const float fN = simd_length( w.coneTwist( idx ).anchorImpulseNs ) / dt;
				require( std::abs( fN - heldLoadN ) < 1.5f,
						 "Cold-start ConeTwistJoint reaction force accumulated across steps!" );
			}
		}

		// SliderJoint (load perpendicular to X slide axis -> carried by perpImpulse)
		{
			rigid::ParallelPhysicsWorld w;
			const uint32_t a =
				w.addBody( col::ConvexShape::makeBox( { 50.f, 50.f, 50.f } ), { 0.f, 0.f, 0.f }, rigid::identity,
						   1000.f, true );
			const uint32_t b =
				w.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 100.f }, rigid::identity,
						   80.f, false );
			rigid::SliderJoint sj{};
			sj.bodyA = a;
			sj.bodyB = b;
			sj.localAnchorACm = { 0.f, 0.f, 50.f };
			sj.localAnchorBCm = { 0.f, 0.f, -50.f };
			sj.localAxisA = { 1.f, 0.f, 0.f };
			sj.enableLimits = false;
			sj.compliance = 0.f;
			sj.cfm = 0.f;
			sj.breakForceN = 400.f;
			const uint32_t idx = w.addSliderJoint( sj );
			for ( int s = 0; s < 10; ++s ) {
				w.applyImpulse( b, V3{ 0.f, 0.f, -heldLoadN * dt }, w.storage().position( b ) );
				w.step( dt, V3{}, cfg );
				require( !w.slider( idx ).broken, "Cold-start SliderJoint falsely broke under 300 N held load!" );
				const float fN = std::hypot( w.slider( idx ).perpImpulse[0], w.slider( idx ).perpImpulse[1] ) / dt;
				require( std::abs( fN - heldLoadN ) < 1.5f,
						 "Cold-start SliderJoint reaction force accumulated across steps!" );
			}
		}

		std::printf( "  PASS 1B [Cold-Start Hinge / ConeTwist / Slider]: zero impulse accumulation over 10 steps\n" );
	}

	// 1C. Variable-dt Warm-Start Step-Ratio Rescaling (30 Hz -> 120 Hz, ratio = 0.25)
	//     and ArticulatedRig default JointsConfig propagation + detach impulse clear.
	{
		// Direct prepare() contract check: warmStartRatio rescales cached impulses; warmStart=false zeroes them.
		{
			rigid::JointBodyState stA{};
			stA.invMass = 0.f;
			rigid::JointBodyState stB{};
			stB.posCm = { 0.f, 0.f, 100.f };
			stB.invMass = 0.1f;
			stB.invInertiaWorld = col::gjk_math::diag3x3( V3{ 1.f, 1.f, 1.f } );

			rigid::SixDofJoint dj{};
			for ( int k = 0; k < 3; ++k ) {
				dj.linear[k].mode = rigid::AxisMode::Locked;
				dj.angular[k].mode = rigid::AxisMode::Locked;
			}
			dj.linImpulseNs = { 4.f, -8.f, 12.f };
			dj.angImpulseNms = { -2.f, 6.f, 10.f };
			dj.prepare( stA, stB, 1.f / 120.f, true, 0.25f );
			require( simd_distance( dj.linImpulseNs, V3{ 1.f, -2.f, 3.f } ) < 1e-5f &&
						 simd_distance( dj.angImpulseNms, V3{ -0.5f, 1.5f, 2.5f } ) < 1e-5f,
					 "SixDofJoint::prepare did not rescale warm-start impulses by warmStartRatio!" );
			dj.prepare( stA, stB, 1.f / 120.f, false, 1.f );
			require( simd_length( dj.linImpulseNs ) == 0.f && simd_length( dj.angImpulseNms ) == 0.f,
					 "SixDofJoint::prepare did not zero impulses on cold start!" );
		}

		// Coupled 2-body hanging chain (A --j1-- B --j2-- C) with velocityIterations = 1:
		// without warmDtRatio rescaling, a 30 Hz -> 120 Hz step shrink leaves a huge Gauss-Seidel velocity
		// and force spike on B; with step-ratio rescaling (0.25), exact equilibrium holds seamlessly!
		rigid::ParallelPhysicsWorld w;
		const uint32_t a =
			w.addBody( col::ConvexShape::makeBox( { 50.f, 50.f, 50.f } ), { 0.f, 0.f, 200.f }, rigid::identity,
					   1000.f, true );
		const uint32_t b =
			w.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 100.f }, rigid::identity,
					   80.f, false ); // mass = 10 kg
		const uint32_t c =
			w.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 0.f }, rigid::identity,
					   80.f, false ); // mass = 10 kg
		auto makeLock = []( uint32_t bodyA, uint32_t bodyB, float breakN ) {
			rigid::SixDofJoint j{};
			j.bodyA = bodyA;
			j.bodyB = bodyB;
			j.localAnchorACm = { 0.f, 0.f, -50.f };
			j.localAnchorBCm = { 0.f, 0.f, 50.f };
			for ( int k = 0; k < 3; ++k ) {
				j.linear[k].mode = rigid::AxisMode::Locked;
				j.angular[k].mode = rigid::AxisMode::Locked;
			}
			j.compliance = 1e-4f;
			j.cfm = 0.f;
			j.breakForceN = breakN;
			return j;
		};
		const uint32_t j1Idx = w.addSixDofJoint( makeLock( a, b, 300.f ) );
		const uint32_t j2Idx = w.addSixDofJoint( makeLock( b, c, 200.f ) );

		rigid::ParallelSolverConfig cfg{};
		cfg.enableWarmStart = true;
		cfg.enableSleeping = false;
		cfg.enableParallel = false;
		cfg.linearDamping = 0.f;
		cfg.angularDamping = 0.f;
		cfg.velocityIterations = 8u;

		const V3 grav{ 0.f, 0.f, -9.80665f };
		const float weight1N = ( w.storage().massKg[b] + w.storage().massKg[c] ) * 9.80665f;
		const float weight2N = w.storage().massKg[c] * 9.80665f;
		// Settle into steady equilibrium at 30 Hz.
		for ( int s = 0; s < 120; ++s )
			w.step( 1.f / 30.f, grav, cfg );
		require( !w.sixDof( j1Idx ).broken && !w.sixDof( j2Idx ).broken,
				 "Compliant 2-body SixDofJoint chain broke while settling at 30 Hz" );

		// Abrupt 4x step shrink: 30 Hz -> 120 Hz (warmDtRatio = 0.25) with 1 iteration!
		cfg.velocityIterations = 1u;
		constexpr float dtFast = 1.f / 120.f;
		w.step( dtFast, grav, cfg );
		const auto& sj1 = w.sixDof( j1Idx );
		const auto& sj2 = w.sixDof( j2Idx );
		require( !sj1.broken && !sj2.broken,
				 "Variable-dt 30->120 Hz transition falsely broke warm-started SixDofJoint chain!" );
		const float postForce1N = simd_length( sj1.linImpulseNs ) / dtFast;
		const float postForce2N = simd_length( sj2.linImpulseNs ) / dtFast;
		const float postSpeed =
			std::max( simd_length( w.storage().velocity( b ) ), simd_length( w.storage().velocity( c ) ) );
		require( std::abs( postForce1N - weight1N ) < 3.0f && std::abs( postForce2N - weight2N ) < 3.0f,
				 "Variable-dt warm-start step-ratio rescaling failed to preserve coupled chain equilibrium force!" );
		require( postSpeed < 0.02f,
				 "Variable-dt warm-start step-ratio rescaling injected velocity spike on 30->120 Hz transition!" );

		// Direct ArticulatedRig config propagation & detach impulse clear verification.
		rigid::ParallelPhysicsWorld rigWorld;
		rigid::JointsConfig customJointCfg{};
		customJointCfg.defaultErp = 0.35f;
		customJointCfg.defaultCfm = 1e-5f;
		customJointCfg.defaultCompliance = 2e-4f;
		rigWorld.setDefaultJointConfig( customJointCfg );

		std::array<ragdoll::BoneDef, 2> boneDefs{};
		boneDefs[0].boneIndex = 0u;
		boneDefs[0].parentBone = -1;
		boneDefs[0].massKg = 12.f;
		boneDefs[1].boneIndex = 1u;
		boneDefs[1].parentBone = 0;
		boneDefs[1].massKg = 4.f;
		boneDefs[1].detachable = true;
		boneDefs[1].joint.type = ragdoll::RagdollJointType::Hinge;
		std::array<col::Transform, 2> initPoses{
			col::Transform{ { 0.f, 0.f, 100.f }, rigid::identity },
			col::Transform{ { 0.f, 0.f, 125.f }, rigid::identity },
		};
		ragdoll::ArticulatedRig rig{};
		rig.rigId = 1u;
		rig.build( rigWorld, boneDefs, initPoses );
		const uint32_t rigJointIdx = rig.bones[1].jointIndex;
		require( std::abs( rigWorld.hinge( rigJointIdx ).erp - 0.35f ) < 1e-6f &&
					 std::abs( rigWorld.hinge( rigJointIdx ).compliance - 2e-4f ) < 1e-7f,
				 "ArticulatedRig::build did not inherit ParallelPhysicsWorld::defaultJointConfig()!" );
		rigWorld.hinge( rigJointIdx ).anchorImpulseNs = { 10.f, 0.f, 0.f };
		(void)rig.detachPart( rigWorld, nullptr, 0u, V3{} );
		require( rigWorld.hinge( rigJointIdx ).broken &&
					 simd_length( rigWorld.hinge( rigJointIdx ).anchorImpulseNs ) == 0.f,
				 "ArticulatedRig::detachPart must break joint and clear accumulated impulses!" );

		std::printf( "  PASS 1C [Variable-dt 30->120 Hz Warm-Start & Ragdoll Config]: "
					 "chainF=(%.2f, %.2f) N (expected %.2f, %.2f N), postSpeed=%.5f m/s\n",
					 postForce1N, postForce2N, weight1N, weight2N, postSpeed );
	}
}

// ============================================================================
// Suite 2: Euclidean 3-4-5 Resultant Norm & Angular Break Unit Separation
// ============================================================================
void testEuclideanJointBreakNorms() {
	std::printf( "[2/6] Testing Hinge, Slider & ConeTwist Euclidean 3-4-5 Resultant Norms & Unit Separation...\n" );
	constexpr float dt60 = 1.f / 60.f;
	constexpr float dt120 = 1.f / 120.f;

	// 2A. HingeJoint: alignImpulse = (3, 0), limitImpulse = 4 -> Euclidean norm = 5 (NOT Manhattan 7!).
	{
		rigid::HingeJoint hj{};
		hj.alignImpulse[0] = 3.f;
		hj.alignImpulse[1] = 0.f;
		hj.limitImpulse = 4.f;
		hj.breakAngularImpulseNms = 6.f;
		require( !hj.checkBreak( dt60 ) && !hj.broken,
				 "HingeJoint 3-4-5 Euclidean norm (5) falsely broke against threshold 6 (Manhattan bug)!" );

		// 3D Euclidean triple (2, 3, 6) -> norm = 7 (Manhattan = 11).
		hj.alignImpulse[0] = 2.f;
		hj.alignImpulse[1] = 3.f;
		hj.limitImpulse = 6.f;
		hj.breakAngularImpulseNms = 7.5f;
		require( !hj.checkBreak( dt60 ) && !hj.broken,
				 "HingeJoint 2-3-6 Euclidean norm (7) falsely broke against threshold 7.5!" );

		// Must break against 4.5 for 3-4-5 and clear impulses.
		hj.alignImpulse[0] = 3.f;
		hj.alignImpulse[1] = 0.f;
		hj.limitImpulse = 4.f;
		hj.breakAngularImpulseNms = 4.5f;
		require( hj.checkBreak( dt60 ) && hj.broken,
				 "HingeJoint 3-4-5 Euclidean norm (5) failed to break against threshold 4.5!" );
		require( hj.alignImpulse[0] == 0.f && hj.alignImpulse[1] == 0.f && hj.limitImpulse == 0.f,
				 "Broken HingeJoint must zero angular impulses!" );

		// Unit separation: breakTorqueNm [N*m] scales with dt, breakAngularImpulseNms [N*m*s] does not.
		rigid::HingeJoint torqueJoint{};
		torqueJoint.alignImpulse[0] = 3.f;
		torqueJoint.limitImpulse = 4.f; // 5.0 N*m*s
		torqueJoint.breakTorqueNm = 400.f; // 400/60 = 6.67 N*m*s (> 5), 400/120 = 3.33 N*m*s (< 5)
		require( !torqueJoint.checkBreak( dt60 ), "breakTorqueNm should scale by dt (unbroken at 60 Hz)" );
		require( torqueJoint.checkBreak( dt120 ), "breakTorqueNm should scale by dt (breaks at 120 Hz)" );

		// Motor impulse excluded from structural break by default, included when includeMotorInBreak = true.
		rigid::HingeJoint motorJoint{};
		motorJoint.motorImpulse = 10.f;
		motorJoint.breakAngularImpulseNms = 5.f;
		require( !motorJoint.checkBreak( dt60 ), "Motor impulse should not break joint unless opted in" );
		motorJoint.includeMotorInBreak = true;
		require( motorJoint.checkBreak( dt60 ), "Opt-in includeMotorInBreak should break joint" );
	}

	// 2B. SliderJoint: perpImpulse = (3, 0), limitImpulse = 4 -> Euclidean norm = 5 (NOT Manhattan 7!).
	{
		rigid::SliderJoint sj{};
		sj.perpImpulse[0] = 3.f;
		sj.perpImpulse[1] = 0.f;
		sj.limitImpulse = 4.f;
		sj.breakImpulseNs = 6.f;
		require( !sj.checkBreak( dt60 ) && !sj.broken,
				 "SliderJoint 3-4-5 Euclidean norm (5) falsely broke against threshold 6 (Manhattan bug)!" );

		sj.breakImpulseNs = 4.5f;
		require( sj.checkBreak( dt60 ) && sj.broken,
				 "SliderJoint 3-4-5 Euclidean norm (5) failed to break against threshold 4.5!" );
		require( sj.perpImpulse[0] == 0.f && sj.perpImpulse[1] == 0.f && sj.limitImpulse == 0.f,
				 "Broken SliderJoint must zero linear impulses!" );
	}

	// 2C. ConeTwistJoint: swingImpulse = 3, twistImpulse = 4 (orthogonal axes) -> Euclidean norm = 5.
	{
		rigid::ConeTwistJoint cj{};
		cj.swingAxisWorld = { 0.f, 1.f, 0.f };
		cj.twistAxisWorld = { 1.f, 0.f, 0.f };
		cj.swingImpulse = 3.f;
		cj.twistImpulse = 4.f;
		cj.breakAngularImpulseNms = 6.f;
		require( !cj.checkBreak( dt60 ) && !cj.broken,
				 "ConeTwistJoint 3-4-5 Euclidean norm (5) falsely broke against threshold 6!" );

		cj.breakAngularImpulseNms = 4.5f;
		require( cj.checkBreak( dt60 ) && cj.broken,
				 "ConeTwistJoint 3-4-5 Euclidean norm (5) failed to break against threshold 4.5!" );
		require( cj.swingImpulse == 0.f && cj.twistImpulse == 0.f,
				 "Broken ConeTwistJoint must zero swing & twist impulses!" );
	}

	std::printf( "  PASS 2 [Euclidean 3-4-5 Norms & Units]: Hinge/Slider/ConeTwist all exact (5 < 6, 5 > 4.5)\n" );
}

// ============================================================================
// Suite 3: TGS-Soft Loss-of-Contact Friction Clearing & Tangent Basis Flip
// ============================================================================
void testTgsFrictionClearingAndBasisFlip() {
	std::printf( "[3/6] Testing TGS-Soft Loss-of-Contact Friction Clearing & |nx|=0.7 Basis Flip...\n" );

	// 3A. Loss-of-contact friction clearing:
	//     Frame 1 builds strong warm-cached normal + tangent friction on a sliding box.
	//     Frame 2 lifts the box upward (+10 m/s) while still inside the 2 mm warm-start window so
	//     warm-start applies cached (Jn, Jt), velocity iterations unload Jn -> 0, and tangent impulse
	//     MUST project to 0 and apply -oldJt leaving ZERO residual slide deceleration!
	{
		tgs::TgsSoftCcdSolverConfig cfg{};
		cfg.substepsPerFrame = 1u;
		cfg.velocityIterations = 8u;
		cfg.relaxIterations = 2u;
		cfg.warmStartScale = 1.f;
		cfg.gravityMps2 = -9.80665f;
		cfg.linearDamping = 0.f;
		cfg.angularDamping = 0.f;
		cfg.enableSleeping = false;
		cfg.enableCcd = false;
		cfg.enableParallel = false;

		tgs::TgsSoftCcdSolver solver( cfg );

		tgs::TgsBodyDesc floor{};
		floor.id = 1u;
		floor.shape = col::ConvexShape::makeBox( { 2000.f, 2000.f, 50.f } );
		floor.positionCm = { 0.f, 0.f, -50.f };
		floor.friction = 0.8f;
		floor.restitution = 0.f;
		floor.isStatic = true;
		(void)solver.addBody( floor );

		tgs::TgsBodyDesc block{};
		block.id = 2u;
		block.shape = col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } );
		block.positionCm = { 0.f, 0.f, 25.f };
		block.velocityMps = { 5.f, 0.f, 0.f };
		block.explicitMassKg = 10.f;
		block.friction = 0.8f;
		block.restitution = 0.f;
		const uint32_t blockIdx = solver.addBody( block );

		constexpr float dt = 1.f / 60.f;
		solver.step( dt );

		// Verify Frame 1 populated strong normal & world tangent warm cache entries.
		float cachedNormalSum = 0.f;
		V3 cachedWorldTanSum{};
		for ( const auto& e : solver.warmCacheEntries() ) {
			cachedNormalSum += e.normalImpulse;
			cachedWorldTanSum += V3{ e.worldTangentImpulse[0], e.worldTangentImpulse[1], e.worldTangentImpulse[2] };
		}
		require( !solver.warmCacheEntries().empty() && cachedNormalSum > 1.0f &&
					 simd_length( cachedWorldTanSum ) > 0.5f,
				 "Frame 1 setup failed to establish warm-cached normal & friction impulses!" );

		// Frame 2: lift block abruptly upward while still touching floor so warm-start injects cached Jt.
		const V3 liftVel{ 4.f, 0.f, 10.f };
		solver.setVelocityMps( blockIdx, liftVel );
		solver.setAngularVelocityRadS( blockIdx, V3{} );
		solver.step( dt );

		// Every manifold point must have unloaded Jn == 0 AND Jt == (0, 0), leaving vx untouched!
		for ( const auto& mf : solver.lastManifolds() ) {
			for ( uint32_t k = 0u; k < mf.pointCount; ++k ) {
				const auto& pt = mf.points[k];
				require( pt.normalImpulse == 0.f, "Unloaded contact must have normalImpulse == 0" );
				require( pt.tangentImpulse0 == 0.f && pt.tangentImpulse1 == 0.f,
						 "Unloaded contact retained non-zero tangent friction impulse!" );
			}
		}
		require( solver.warmCacheEntries().empty(), "Unloaded contacts must not be written to warm cache!" );
		const V3 postVel = solver.velocityMps( blockIdx );
		const V3 postAng = solver.angularVelocityRadS( blockIdx );
		const float vxDrift = std::abs( postVel.x - liftVel.x );
		require( vxDrift < 1e-4f && std::abs( postVel.y ) < 1e-4f && simd_length( postAng ) < 1e-3f,
				 "Phantom friction impulse survived loss of contact in TgsSoftCcdSolver!" );

		std::printf( "  PASS 3A [TGS Loss-of-Contact Friction Clear]: cached|Jt|=%.3f N*s -> unloaded vxDrift=%.2e "
					 "m/s (zero phantom drag!)\n",
					 simd_length( cachedWorldTanSum ), vxDrift );
	}

	// 3B. Tangent basis flip across |n.x| == 0.7:
	//     Ramp normal rotates from n.x = 0.695 to n.x = 0.705 (0.8 deg tilt), triggering an exact
	//     90-degree flip in gjk_math::anyPerp(n). Storing & reprojecting 3D worldTangentImpulse
	//     must preserve the physical friction direction with zero 90-degree cross-slope kick!
	{
		const auto runBasisFlip = [&]( uint32_t frame2VelIters, uint32_t frame2RelaxIters,
									   float& outBasisDot, float& outWorldDirDot, float& outCrossSlopeVel ) {
			tgs::TgsSoftCcdSolverConfig cfg{};
			cfg.substepsPerFrame = 1u;
			cfg.velocityIterations = 8u;
			cfg.relaxIterations = 2u;
			cfg.warmStartScale = 1.f;
			cfg.gravityMps2 = 0.f;
			cfg.linearDamping = 0.f;
			cfg.angularDamping = 0.f;
			cfg.enableSleeping = false;
			cfg.enableCcd = false;
			cfg.enableParallel = false;

			tgs::TgsSoftCcdSolver solver( cfg );

			const float theta1 = std::asin( 0.695f );
			const float theta2 = std::asin( 0.705f );
			const V4 q1 = simd_quaternion( theta1, V3{ 0.f, 1.f, 0.f } ).vector;
			const V4 q2 = simd_quaternion( theta2, V3{ 0.f, 1.f, 0.f } ).vector;
			const V3 n1 = col::gjk_math::quatRotate( q1, V3{ 0.f, 0.f, 1.f } );
			const V3 n2 = col::gjk_math::quatRotate( q2, V3{ 0.f, 0.f, 1.f } );
			const V3 upSlope1 = col::gjk_math::quatRotate( q1, V3{ 1.f, 0.f, 0.f } );
			const V3 upSlope2 = col::gjk_math::quatRotate( q2, V3{ 1.f, 0.f, 0.f } );
			// Place sphere strictly inside ramp's (+X, +Y, +Z) local octant so cacheKey is invariant.
			const V3 contact1Cm = 15.f * upSlope1 + V3{ 0.f, 15.f, 0.f };
			const V3 contact2Cm = 15.f * upSlope2 + V3{ 0.f, 15.f, 0.f };

			tgs::TgsBodyDesc ramp{};
			ramp.id = 10u;
			ramp.shape = col::ConvexShape::makeBox( { 500.f, 500.f, 20.f } );
			ramp.positionCm = -20.f * n1;
			ramp.rotation = q1;
			ramp.friction = 0.6f;
			ramp.restitution = 0.f;
			ramp.isStatic = true;
			const uint32_t rampIdx = solver.addBody( ramp );

			tgs::TgsBodyDesc sphere{};
			sphere.id = 11u;
			sphere.shape = col::ConvexShape::makeSphere( 25.f );
			sphere.positionCm = contact1Cm + 24.95f * n1;
			sphere.velocityMps = -2.f * n1 + V3{ 0.f, 5.f, 0.f }; // Pure +Y slide + approach into ramp
			sphere.explicitMassKg = 10.f;
			sphere.friction = 0.6f;
			sphere.restitution = 0.f;
			const uint32_t sphIdx = solver.addBody( sphere );

			constexpr float dt = 1.f / 60.f;
			solver.step( dt );

			require( solver.lastManifolds().size() == 1u && solver.lastManifolds()[0].pointCount == 1u,
					 "Frame 1 ramp-sphere must generate 1 contact point" );
			const auto mf1 = solver.lastManifolds()[0];
			const V3 t0Frame1 = mf1.tangent0;
			const V3 worldTan1 =
				mf1.points[0].tangentImpulse0 * mf1.tangent0 + mf1.points[0].tangentImpulse1 * mf1.tangent1;
			const float mag1 = simd_length( worldTan1 );
			require( mag1 > 1.0f, "Frame 1 ramp-sphere failed to establish strong tangential friction impulse" );
			const V3 dir1 = worldTan1 / mag1;

			// Frame 2: tilt ramp across |n.x| = 0.7 (0.695 -> 0.705) -> 90-degree flip in anyPerp(n)!
			tgs::TgsSoftCcdSolverConfig cfg2 = cfg;
			cfg2.velocityIterations = frame2VelIters;
			cfg2.relaxIterations = frame2RelaxIters;
			solver.setConfig( cfg2 );
			solver.setTransform( rampIdx, -20.f * n2, q2 );
			solver.setTransform( sphIdx, contact2Cm + 24.95f * n2, rigid::identity );
			solver.setVelocityMps( sphIdx, -2.f * n2 + V3{ 0.f, 5.f, 0.f } );
			solver.setAngularVelocityRadS( sphIdx, V3{} );

			solver.step( dt );

			require( solver.lastManifolds().size() == 1u && solver.lastManifolds()[0].pointCount == 1u,
					 "Frame 2 ramp-sphere must generate 1 contact point" );
			const auto mf2 = solver.lastManifolds()[0];
			const V3 worldTan2 =
				mf2.points[0].tangentImpulse0 * mf2.tangent0 + mf2.points[0].tangentImpulse1 * mf2.tangent1;
			const float mag2 = simd_length( worldTan2 );
			require( mag2 > 1.0f, "Frame 2 warm-start lost tangential friction impulse across |nx|=0.7 flip!" );
			const V3 dir2 = worldTan2 / mag2;

			outBasisDot = std::abs( simd_dot( t0Frame1, mf2.tangent0 ) );
			outWorldDirDot = simd_dot( dir1, dir2 );
			outCrossSlopeVel = std::abs( simd_dot( solver.velocityMps( sphIdx ), upSlope2 ) );
		};

		// Pure warm-start probe (0 velocity iterations on Frame 2 so only reprojection acts!).
		float warmBasisDot = 1.f, warmDirDot = 0.f, warmCrossVel = 999.f;
		runBasisFlip( 0u, 0u, warmBasisDot, warmDirDot, warmCrossVel );
		require( warmBasisDot < 0.05f, "Test setup did not trigger 90-degree tangent basis flip at |nx|=0.7!" );
		require( warmDirDot > 0.999f,
				 "Warm-start world tangent impulse rotated across |nx|=0.7 basis flip!" );
		require( warmCrossVel < 1e-3f,
				 "Warm-start injected phantom cross-slope kick across |nx|=0.7 basis flip!" );

		// Full solved pass (8 velocity iterations + 2 relax iterations on Frame 2).
		float fullBasisDot = 1.f, fullDirDot = 0.f, fullCrossVel = 999.f;
		runBasisFlip( 8u, 2u, fullBasisDot, fullDirDot, fullCrossVel );
		require( fullBasisDot < 0.05f && fullDirDot > 0.999f && fullCrossVel < 1e-3f,
				 "Full TGS solve failed to preserve world friction direction across |nx|=0.7 basis flip!" );

		std::printf( "  PASS 3B [TGS |nx|=0.7 Basis Flip]: |dot(t0_1,t0_2)|=%.4f (90 deg flip), "
					 "worldDirDot=%.6f (warm) / %.6f (full), crossSlopeVel=%.2e m/s\n",
					 warmBasisDot, warmDirDot, fullDirDot, warmCrossVel );
	}
}

// ============================================================================
// Suite 4: Tick-Rate Independent Sleep Timers (0.5 s at BOTH 30 Hz & 240 Hz)
// ============================================================================
void testTickRateIndependentSleepTimers() {
	std::printf( "[4/6] Testing Tick-Rate Independent Physical Sleep Timers (0.5 s at 30 Hz vs 240 Hz)...\n" );

	// 4A. TgsSoftCcdSolver (default sleepQuietTimeSec = 0.5 s)
	auto measureTgsSleepTime = []( float hz ) -> float {
		tgs::TgsSoftCcdSolverConfig cfg{};
		cfg.enableSleeping = true;
		cfg.enableParallel = false;
		cfg.enableCcd = false;
		require( std::abs( cfg.effectiveSleepQuietTimeSec() - 0.5f ) < 1e-6f,
				 "TgsSoftCcdSolverConfig default sleepQuietTimeSec must be 0.5 s" );
		tgs::TgsSoftCcdSolver solver( cfg );

		tgs::TgsBodyDesc floor{};
		floor.id = 1u;
		floor.shape = col::ConvexShape::makeBox( { 2000.f, 2000.f, 50.f } );
		floor.positionCm = { 0.f, 0.f, -50.f };
		floor.isStatic = true;
		(void)solver.addBody( floor );

		tgs::TgsBodyDesc box{};
		box.id = 2u;
		box.shape = col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } );
		box.positionCm = { 0.f, 0.f, 24.98f };
		const uint32_t boxIdx = solver.addBody( box );

		const float dt = 1.f / hz;
		const int maxSteps = int( std::lround( 2.0f * hz ) );
		for ( int s = 1; s <= maxSteps; ++s ) {
			solver.step( dt );
			if ( solver.isAsleep( boxIdx ) )
				return float( s ) * dt;
		}
		return -1.f;
	};

	const float tgs30 = measureTgsSleepTime( 30.f );
	const float tgs240 = measureTgsSleepTime( 240.f );
	require( tgs30 > 0.f && tgs240 > 0.f, "TgsSoftCcdSolver resting box failed to sleep within 2.0 s" );
	require( std::abs( tgs30 - 0.5f ) <= ( 1.f / 30.f ) + 0.04f,
			 "TgsSoftCcdSolver 30 Hz sleep duration deviated from 0.5 s!" );
	require( std::abs( tgs240 - 0.5f ) <= 0.04f,
			 "TgsSoftCcdSolver 240 Hz sleep duration deviated from 0.5 s!" );
	require( std::abs( tgs30 - tgs240 ) <= 0.05f,
			 "TgsSoftCcdSolver sleep duration was not tick-rate independent (30 Hz vs 240 Hz)!" );

	// 4B. ParallelPhysicsWorld (default sleepTicksRequired = 45 -> 0.5 s physical quiet time)
	auto measureParallelSleepTime = []( float hz ) -> float {
		rigid::ParallelPhysicsWorld world;
		(void)world.addBody( col::ConvexShape::makeBox( { 2000.f, 2000.f, 50.f } ), { 0.f, 0.f, -50.f },
							 rigid::identity, 1000.f, true );
		const uint32_t boxIdx =
			world.addBody( col::ConvexShape::makeBox( { 25.f, 25.f, 25.f } ), { 0.f, 0.f, 24.98f },
						   rigid::identity, 1000.f, false );

		rigid::ParallelSolverConfig cfg{};
		cfg.enableSleeping = true;
		cfg.enableParallel = false;
		require( std::abs( world.sleepQuietTimeSec( cfg ) - 0.5f ) < 1e-6f,
				 "ParallelPhysicsWorld default physical sleep quiet time must be 0.5 s" );

		const float dt = 1.f / hz;
		const int maxSteps = int( std::lround( 2.0f * hz ) );
		for ( int s = 1; s <= maxSteps; ++s ) {
			world.step( dt, rigid::earth, cfg );
			if ( world.storage().asleep[boxIdx] != 0u )
				return float( s ) * dt;
		}
		return -1.f;
	};

	const float par30 = measureParallelSleepTime( 30.f );
	const float par240 = measureParallelSleepTime( 240.f );
	require( par30 > 0.f && par240 > 0.f, "ParallelPhysicsWorld resting box failed to sleep within 2.0 s" );
	require( std::abs( par30 - 0.5f ) <= ( 1.f / 30.f ) + 0.04f,
			 "ParallelPhysicsWorld 30 Hz sleep duration deviated from 0.5 s!" );
	require( std::abs( par240 - 0.5f ) <= 0.04f,
			 "ParallelPhysicsWorld 240 Hz sleep duration deviated from 0.5 s!" );
	require( std::abs( par30 - par240 ) <= 0.05f,
			 "ParallelPhysicsWorld sleep duration was not tick-rate independent (30 Hz vs 240 Hz)!" );

	std::printf( "  PASS 4 [Tick-Rate Independent Sleep 0.5 s]: TGS 30Hz=%.4f s vs 240Hz=%.4f s | "
				 "Parallel 30Hz=%.4f s vs 240Hz=%.4f s\n",
				 tgs30, tgs240, par30, par240 );
}

// ============================================================================
// Suite 5: Exact Continuous Acceleration + Linear Drag ODE (30 Hz vs 240 Hz)
// ============================================================================
void testExactAccelAndDragOde() {
	std::printf( "[5/6] Testing Exact Combined Accel + Linear Drag Continuous ODE (30 Hz vs 240 Hz < 1e-5)...\n" );

	constexpr float T = 2.0f;
	constexpr float dragC = 1.5f;
	const V3 v0{ 4.0f, -2.5f, 6.0f };

	auto exactSolution = [&]( V3 accel, float c ) -> V3 {
		if ( c <= 0.f )
			return v0 + accel * T;
		const double e = std::exp( -double( c ) * double( T ) );
		const double gain = -std::expm1( -double( c ) * double( T ) ) / double( c );
		return V3{
			float( e * double( v0.x ) + gain * double( accel.x ) ),
			float( e * double( v0.y ) + gain * double( accel.y ) ),
			float( e * double( v0.z ) + gain * double( accel.z ) ),
		};
	};

	// 5A. ParallelPhysicsWorld (general 3D constant acceleration + linear drag + c = 0 limit)
	{
		const V3 accel{ 1.5f, -0.75f, -9.80665f };
		auto runParallel = [&]( int steps, float c ) -> V3 {
			rigid::ParallelPhysicsWorld world;
			const uint32_t b =
				world.addBody( col::ConvexShape::makeSphere( 20.f ), { 0.f, 0.f, 10000.f }, rigid::identity,
							   1000.f, false );
			world.storage().setVelocity( b, v0 );
			rigid::ParallelSolverConfig cfg{};
			cfg.enableSleeping = false;
			cfg.enableParallel = false;
			cfg.linearDamping = c;
			cfg.angularDamping = 0.f;
			const float dt = T / float( steps );
			for ( int s = 0; s < steps; ++s )
				world.step( dt, accel, cfg );
			return world.storage().velocity( b );
		};

		const V3 vExact = exactSolution( accel, dragC );
		const V3 v30 = runParallel( 60, dragC );	// 30 Hz
		const V3 v240 = runParallel( 480, dragC );	// 240 Hz
		const float normExact = simd_length( vExact );
		const float rel30vs240 = simd_length( v30 - v240 ) / normExact;
		const float rel30vsExact = simd_length( v30 - vExact ) / normExact;
		const float rel240vsExact = simd_length( v240 - vExact ) / normExact;

		require( rel30vs240 < 1e-5f, "ParallelPhysicsWorld 30 Hz vs 240 Hz accel+drag error exceeded 1e-5!" );
		require( rel30vsExact < 1e-5f && rel240vsExact < 1e-5f,
				 "ParallelPhysicsWorld accel+drag diverged from exact continuous ODE!" );

		// Zero-drag c -> 0 limit must smoothly reduce to v0 + a * T without NaN.
		const V3 vZero = runParallel( 60, 0.f );
		const V3 vZeroExact = exactSolution( accel, 0.f );
		require( simd_length( vZero - vZeroExact ) < 1e-4f,
				 "ParallelPhysicsWorld c=0 limit failed to match v0 + a * T!" );

		std::printf( "  PASS 5A [ParallelPhysicsWorld Accel+Drag ODE]: 30v240=%.2e, err30=%.2e, err240=%.2e\n",
					 rel30vs240, rel30vsExact, rel240vsExact );
	}

	// 5B. TgsSoftCcdSolver (vertical gravity + linear drag + c = 0 limit)
	{
		const V3 accel{ 0.f, 0.f, -9.80665f };
		auto runTgs = [&]( int steps, float c ) -> V3 {
			tgs::TgsSoftCcdSolverConfig cfg{};
			cfg.substepsPerFrame = 1u;
			cfg.enableSleeping = false;
			cfg.enableCcd = false;
			cfg.enableParallel = false;
			cfg.gravityMps2 = accel.z;
			cfg.linearDamping = c;
			cfg.angularDamping = 0.f;
			tgs::TgsSoftCcdSolver solver( cfg );

			tgs::TgsBodyDesc b{};
			b.id = 1u;
			b.shape = col::ConvexShape::makeSphere( 20.f );
			b.positionCm = { 0.f, 0.f, 10000.f };
			b.velocityMps = v0;
			const uint32_t idx = solver.addBody( b );

			const float dt = T / float( steps );
			for ( int s = 0; s < steps; ++s )
				solver.step( dt );
			return solver.velocityMps( idx );
		};

		const V3 vExact = exactSolution( accel, dragC );
		const V3 v30 = runTgs( 60, dragC );		// 30 Hz
		const V3 v240 = runTgs( 480, dragC );	// 240 Hz
		const float normExact = simd_length( vExact );
		const float rel30vs240 = simd_length( v30 - v240 ) / normExact;
		const float rel30vsExact = simd_length( v30 - vExact ) / normExact;
		const float rel240vsExact = simd_length( v240 - vExact ) / normExact;

		require( rel30vs240 < 1e-5f, "TgsSoftCcdSolver 30 Hz vs 240 Hz accel+drag error exceeded 1e-5!" );
		require( rel30vsExact < 1e-5f && rel240vsExact < 1e-5f,
				 "TgsSoftCcdSolver accel+drag diverged from exact continuous ODE!" );

		const V3 vZero = runTgs( 60, 0.f );
		const V3 vZeroExact = exactSolution( accel, 0.f );
		require( simd_length( vZero - vZeroExact ) < 1e-4f,
				 "TgsSoftCcdSolver c=0 limit failed to match v0 + a * T!" );

		std::printf( "  PASS 5B [TgsSoftCcdSolver Accel+Drag ODE]:     30v240=%.2e, err30=%.2e, err240=%.2e\n",
					 rel30vs240, rel30vsExact, rel240vsExact );
	}
}

// ============================================================================
// Suite 6: ExactIsland Preflight Capacity Rejection, Non-Convergence Atomic
//          Rollback & Zero Steady-State Heap Allocations
// ============================================================================
void testExactIslandPreflightAndNonConvergenceGuard() {
	std::printf( "[6/6] Testing ExactIsland Preflight Capacity Rejection, Non-Convergence Guard & 0 Allocs...\n" );
	constexpr double dt = 1.0 / 60.0;

	// 6A. Body capacity overflow explicit rejection (configured cap AND hard 64-body cap), 0 mutations, 0 allocs.
	{
		exact::ExactIslandAndSymplecticSolverConfig cfg{};
		cfg.maxIslandBodies = 4u;
		exact::ExactIslandAndSymplecticSolver solver( cfg );

		std::array<exact::ExactRigidBody, 5> bodies{};
		for ( uint32_t i = 0u; i < 5u; ++i ) {
			bodies[i] = exact::ExactRigidBody::makeBox(
				i + 1u, exact::Vec3d{ double( i ) * 2.0, 0.0, 0.5 }, exact::Vec3d{ 0.4, 0.4, 0.5 }, 10.0, 0.6 );
			bodies[i].linearVelocityMps = exact::Vec3d{ 1.25, -0.5, -0.2 };
		}
		const auto before = bodies;

		exact::ExactIslandStepResult resStep{};
		exact::ExactIslandStepResult resSolve{};
		const uint64_t allocs = measureAllocs( [&]() {
			resStep = solver.tryStepIsland( bodies, dt, true, 0.0, 0.6, 0.0 );
			resSolve = solver.trySolveIsland( bodies, {}, dt );
		} );

		require( allocs == 0u, "ExactIsland body-overflow preflight must perform 0 heap allocations!" );
		require( resStep.status == exact::ExactIslandStatus::BodyCapacityExceeded && !resStep.ok() &&
					 !resStep.stateCommitted && resStep.metrics.converged == 0u && resStep.requiredBodies == 5u,
				 "tryStepIsland failed to explicitly reject body capacity overflow!" );
		require( resSolve.status == exact::ExactIslandStatus::BodyCapacityExceeded && !resSolve.stateCommitted &&
					 resSolve.requiredBodies == 5u,
				 "trySolveIsland failed to explicitly reject body capacity overflow!" );
		require( solver.lastStatus() == exact::ExactIslandStatus::BodyCapacityExceeded,
				 "solver.lastStatus() must reflect BodyCapacityExceeded!" );
		require( bodiesExactEqual( bodies, before ),
				 "Body capacity overflow mutated body state instead of rejecting before mutation!" );

		// Hard kExactIslandMaxBodies (64) overflow with 65 bodies.
		exact::ExactIslandAndSymplecticSolver defaultSolver{};
		std::array<exact::ExactRigidBody, exact::kExactIslandMaxBodies + 1u> bigBodies{};
		for ( uint32_t i = 0u; i < bigBodies.size(); ++i ) {
			bigBodies[i] = exact::ExactRigidBody::makeSphere(
				100u + i, exact::Vec3d{ double( i ) * 3.0, 0.0, 1.0 }, 0.5, 5.0 );
		}
		const auto bigBefore = bigBodies;
		exact::ExactIslandStepResult bigRes{};
		const uint64_t bigAllocs = measureAllocs( [&]() { bigRes = defaultSolver.tryStepIsland( bigBodies, dt ); } );
		require( bigAllocs == 0u, "ExactIsland 65-body overflow preflight must perform 0 heap allocations!" );
		require( bigRes.status == exact::ExactIslandStatus::BodyCapacityExceeded && !bigRes.stateCommitted &&
					 bigRes.requiredBodies == exact::kExactIslandMaxBodies + 1u,
				 "ExactIsland failed to reject 65 bodies against 64-body capacity!" );
		require( bodiesExactEqual( bigBodies, bigBefore ),
				 "65-body overflow mutated body state!" );
	}

	// 6B. Constraint capacity overflow explicit rejection (explicit constraints AND generated contacts!).
	{
		exact::ExactIslandAndSymplecticSolverConfig cfg{};
		cfg.maxIslandConstraints = 4u;
		exact::ExactIslandAndSymplecticSolver solver( cfg );

		// 2 stacked boxes resting on ground generate 4 (ground) + 4 (box-box) = 8 contacts > cap (4)!
		std::array<exact::ExactRigidBody, 2> stack{
			exact::ExactRigidBody::makeBox( 1u, exact::Vec3d{ 0.0, 0.0, 0.5 }, exact::Vec3d{ 0.5, 0.5, 0.5 }, 10.0 ),
			exact::ExactRigidBody::makeBox( 2u, exact::Vec3d{ 0.0, 0.0, 1.5 }, exact::Vec3d{ 0.5, 0.5, 0.5 }, 10.0 ),
		};
		const auto stackBefore = stack;

		std::array<exact::ExactIslandConstraint, 5> explicitConstraints{};
		for ( uint32_t k = 0u; k < 5u; ++k ) {
			explicitConstraints[k].kind = exact::ExactConstraintContact;
			explicitConstraints[k].bodyA = 0u;
			explicitConstraints[k].bodyB = exact::kExactStaticBodyIndex;
			explicitConstraints[k].normal = exact::Vec3d{ 0.0, 0.0, 1.0 };
			explicitConstraints[k].pointWorldM = exact::Vec3d{ 0.0, 0.0, 0.0 };
		}
		const auto explicitBefore = explicitConstraints;

		exact::ExactIslandStepResult resGen{};
		exact::ExactIslandStepResult resExp{};
		const uint64_t allocs = measureAllocs( [&]() {
			resGen = solver.tryStepIsland( stack, dt, true, 0.0, 0.6, 0.0 );
			resExp = solver.trySolveIsland( stack, explicitConstraints, dt );
		} );

		require( allocs == 0u, "ExactIsland constraint-overflow preflight must perform 0 heap allocations!" );
		require( resGen.status == exact::ExactIslandStatus::ConstraintCapacityExceeded && !resGen.stateCommitted &&
					 resGen.metrics.converged == 0u && resGen.requiredConstraints == 8u,
				 "tryStepIsland failed to detect generated-contact capacity overflow (8 > 4)!" );
		require( resExp.status == exact::ExactIslandStatus::ConstraintCapacityExceeded && !resExp.stateCommitted &&
					 resExp.requiredConstraints == 5u,
				 "trySolveIsland failed to detect explicit constraint capacity overflow (5 > 4)!" );
		require( solver.lastGeneratedConstraints().empty(),
				 "Rejected step must not expose clipped generated constraints!" );
		require( bodiesExactEqual( stack, stackBefore ),
				 "Generated-contact overflow mutated body state (preflight must run before gravity integration)!" );
		require( constraintsExactEqual( explicitConstraints, explicitBefore ),
				 "Explicit constraint overflow mutated constraint array!" );
	}

	// 6C. Non-convergence atomic rollback guard (0 mutations on strict reject, explicit status, 0 allocs).
	{
		exact::ExactIslandAndSymplecticSolverConfig strictCfg{};
		strictCfg.activeSetMaxIterations = 1u;
		strictCfg.frictionPolishIterations = 0u;
		strictCfg.lcpResidualTolerance = 1.0e-14;
		strictCfg.rejectNonConvergedCommit = true;
		exact::ExactIslandAndSymplecticSolver strictSolver( strictCfg );

		auto makeSlidingSphere = []() {
			std::array<exact::ExactRigidBody, 1> s{
				exact::ExactRigidBody::makeSphere( 10u, exact::Vec3d{ 0.0, 0.0, 0.5 }, 0.5, 10.0, 0.6, 0.0, false ),
			};
			// Oblique horizontal slip exceeds static cone on iter 0 -> active-set transitions stick->slip,
			// so activeSetMaxIterations=1 is guaranteed DidNotConverge while default budget converges in 2 iters!
			s[0].linearVelocityMps = exact::Vec3d{ 5.0, 3.0, 0.0 };
			return s;
		};

		auto bodiesStrict = makeSlidingSphere();
		const auto bodiesBefore = bodiesStrict;

		exact::ExactIslandStepResult strictRes{};
		const uint64_t strictAllocs = measureAllocs( [&]() {
			strictRes = strictSolver.tryStepIsland( bodiesStrict, dt, true, 0.0, 0.6, 0.0 );
		} );
		require( strictAllocs == 0u, "ExactIsland strict non-convergence rollback must perform 0 heap allocs!" );
		require( strictRes.status == exact::ExactIslandStatus::DidNotConverge && !strictRes.ok() &&
					 !strictRes.stateCommitted && strictRes.metrics.converged == 0u,
				 "Strict ExactIsland must return DidNotConverge with stateCommitted=false on iteration cap!" );
		require( strictRes.metrics.constraintCount == 1u && strictRes.metrics.scalarRowCount == 3u,
				 "Rejected non-converged solve must still report assembled constraint & row counts!" );
		require( bodiesExactEqual( bodiesStrict, bodiesBefore ),
				 "Strict non-converged tryStepIsland failed to atomically roll back body state!" );

		// Also verify trySolveIsland strict non-convergence leaves both bodies and constraints untouched.
		auto solveBodies = makeSlidingSphere();
		solveBodies[0].linearVelocityMps.z = -9.80665 * dt;
		const auto solveBodiesBefore = solveBodies;
		std::array<exact::ExactIslandConstraint, 1> solveCons{};
		solveCons[0].kind = exact::ExactConstraintContact;
		solveCons[0].bodyA = 0u;
		solveCons[0].bodyB = exact::kExactStaticBodyIndex;
		solveCons[0].pointWorldM = exact::Vec3d{ 0.0, 0.0, 0.0 };
		solveCons[0].normal = exact::Vec3d{ 0.0, 0.0, 1.0 };
		solveCons[0].friction = 0.6;
		const auto solveConsBefore = solveCons;
		exact::ExactIslandStepResult strictSolveRes{};
		const uint64_t strictSolveAllocs = measureAllocs( [&]() {
			strictSolveRes = strictSolver.trySolveIsland( solveBodies, solveCons, dt );
		} );
		require( strictSolveAllocs == 0u &&
					 strictSolveRes.status == exact::ExactIslandStatus::DidNotConverge &&
					 !strictSolveRes.stateCommitted && bodiesExactEqual( solveBodies, solveBodiesBefore ) &&
					 constraintsExactEqual( solveCons, solveConsBefore ),
				 "Strict non-converged trySolveIsland mutated body or constraint state!" );

		// Opt-out control (rejectNonConvergedCommit = false): still reports DidNotConverge, commits best iterate.
		exact::ExactIslandAndSymplecticSolverConfig softCfg = strictCfg;
		softCfg.rejectNonConvergedCommit = false;
		exact::ExactIslandAndSymplecticSolver softSolver( softCfg );
		auto bodiesSoft = makeSlidingSphere();
		const auto softRes = softSolver.tryStepIsland( bodiesSoft, dt, true, 0.0, 0.6, 0.0 );
		require( softRes.status == exact::ExactIslandStatus::DidNotConverge && softRes.metrics.converged == 0u &&
					 softRes.stateCommitted,
				 "Non-strict ExactIsland must still flag DidNotConverge while committing best iterate!" );

		// Converged control with standard iteration budget -> Ok + committed + 0 allocs!
		exact::ExactIslandAndSymplecticSolver okSolver{};
		auto bodiesOk = makeSlidingSphere();
		exact::ExactIslandStepResult okRes{};
		const uint64_t okAllocs = measureAllocs( [&]() {
			okRes = okSolver.tryStepIsland( bodiesOk, dt, true, 0.0, 0.6, 0.0 );
		} );
		require( okAllocs == 0u, "Converged ExactIsland tryStepIsland must perform 0 heap allocations!" );
		require( okRes.ok() && okRes.stateCommitted && okRes.metrics.converged == 1u,
				 "Converged ExactIsland control must return Ok with stateCommitted=true!" );

		std::printf( "  PASS 6 [ExactIsland Preflight & Non-Convergence Guard, 0 allocs]: "
					 "body/constraint overflows rejected pre-mutation, non-convergence rolled back bit-exact\n" );
	}
}

} // namespace

int main() {
	std::printf( "=== OrraMetal Physics Blockers Audit Proof Suite ===\n" );
	testColdStartAndWarmStartRescaling();
	testEuclideanJointBreakNorms();
	testTgsFrictionClearingAndBasisFlip();
	testTickRateIndependentSleepTimers();
	testExactAccelAndDragOde();
	testExactIslandPreflightAndNonConvergenceGuard();
	std::printf( "=== ALL PHYSICS BLOCKERS AUDIT TESTS PASSED! ===\n" );
	return 0;
}
