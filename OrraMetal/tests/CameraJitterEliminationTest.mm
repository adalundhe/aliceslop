// ============================================================================
// Engine Camera Jitter Elimination Regression Suite
//
// Verifies all four root-cause camera jitter fixes with zero steady-state
// heap allocations and zero Game/ dependencies:
//   1. MultiWhiskerOcclusionSolver:
//        - Smooth C2 corner sweep (no +/-29 cm minCornerBoost step jump)
//        - Zero boundary chatter across the old 5.0 cm slide threshold
//        - Exact state preservation on dtSec <= 0.0f redraws (delta == 0.0f)
//   2. CinemaRigController (SteadicamGimbal & TechnocraneJib):
//        - Analytical damped spring & RK4 step-size invariance across
//          60 Hz vs 120 Hz vs 240 Hz (< 1e-4)
//   3. FixedTickCameraInterpolator:
//        - 120 Hz constant-velocity camera viewed at uneven CVDisplayLink
//          intervals (1 / 2 / 3-tick cadence): raw ticks > 30% velocity
//          variance vs interpolated < 1e-4 variance
//        - Bit-exact currTickPose at alpha == 1.0f
//        - Zero angular velocity spike on 0-tick redraws & hard cuts
//        - Seamless floating-origin rebase via shiftOrigin()
//   4. OrbitInputFilter:
//        - Quantized HID burst drag smoothing: strictly monotonic, zero
//          overshoot, smooth peak step, and 0 steady-state allocations
// ============================================================================

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/TracksAndFollow/SmartFollowAndFraming.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <simd/simd.h>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
std::atomic<bool> gCountAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gCountAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::camera;
using namespace engine::camera::tracks;
using namespace engine::camera::cinema_frontier;

// Zero-allocation assertion helper when condition holds (std::string_view).
void need( bool ok, std::string_view msg ) {
	if ( !ok ) {
		throw std::runtime_error( std::string( msg ) );
	}
}

struct AabbWall {
	simd_float3 minCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 maxCm{ 0.0f, 0.0f, 0.0f };

	static bool raycast( const void* ctx, simd_float3 origin, simd_float3 dir, float maxDist,
						 float& outHitDist ) noexcept {
		const auto& b = *static_cast<const AabbWall*>( ctx );
		float tMin = 0.0f;
		float tMax = maxDist;
		const float orig[3] = { origin.x, origin.y, origin.z };
		const float d[3] = { dir.x, dir.y, dir.z };
		const float lo[3] = { b.minCm.x, b.minCm.y, b.minCm.z };
		const float hi[3] = { b.maxCm.x, b.maxCm.y, b.maxCm.z };
		for ( int axis = 0; axis < 3; ++axis ) {
			if ( std::abs( d[axis] ) < 1e-7f ) {
				if ( orig[axis] < lo[axis] || orig[axis] > hi[axis] ) {
					return false;
				}
			} else {
				const float invD = 1.0f / d[axis];
				float t0 = ( lo[axis] - orig[axis] ) * invD;
				float t1 = ( hi[axis] - orig[axis] ) * invD;
				if ( t0 > t1 ) {
					std::swap( t0, t1 );
				}
				tMin = std::max( tMin, t0 );
				tMax = std::min( tMax, t1 );
				if ( tMin > tMax ) {
					return false;
				}
			}
		}
		if ( tMin >= 0.0f && tMin <= maxDist ) {
			outHitDist = tMin;
			return true;
		}
		return false;
	}
};

bool bitExactPose( const CameraPose& a, const CameraPose& b ) noexcept {
	auto bitEqF = []( float x, float y ) noexcept -> bool {
		uint32_t bx = 0u;
		uint32_t by = 0u;
		std::memcpy( &bx, &x, sizeof( float ) );
		std::memcpy( &by, &y, sizeof( float ) );
		return bx == by;
	};
	return bitEqF( a.positionCm.x, b.positionCm.x ) && bitEqF( a.positionCm.y, b.positionCm.y ) &&
		   bitEqF( a.positionCm.z, b.positionCm.z ) && bitEqF( a.rotation.vector.x, b.rotation.vector.x ) &&
		   bitEqF( a.rotation.vector.y, b.rotation.vector.y ) &&
		   bitEqF( a.rotation.vector.z, b.rotation.vector.z ) &&
		   bitEqF( a.rotation.vector.w, b.rotation.vector.w ) &&
		   bitEqF( a.lens.focalLengthMm, b.lens.focalLengthMm ) &&
		   bitEqF( a.lens.sensorWidthMm, b.lens.sensorWidthMm ) &&
		   bitEqF( a.lens.apertureFStop, b.lens.apertureFStop ) &&
		   bitEqF( a.lens.focusDistanceCm, b.lens.focusDistanceCm ) &&
		   bitEqF( a.lens.nearPlaneCm, b.lens.nearPlaneCm ) && bitEqF( a.lens.farPlaneCm, b.lens.farPlaneCm );
}

struct MultiWallScene {
	AabbWall walls[3]{};
	uint32_t count = 0u;

	static bool raycast( const void* ctx, simd_float3 origin, simd_float3 dir, float maxDist,
						 float& outHitDist ) noexcept {
		const auto& s = *static_cast<const MultiWallScene*>( ctx );
		bool any = false;
		float best = maxDist;
		for ( uint32_t i = 0u; i < s.count; ++i ) {
			float t = best;
			if ( AabbWall::raycast( &s.walls[i], origin, dir, best, t ) ) {
				best = t;
				any = true;
			}
		}
		if ( any ) {
			outHitDist = best;
		}
		return any;
	}
};

// ============================================================================
// Test 1: MultiWhiskerOcclusionSolver Smooth Corner Sweep, Zero Boundary
//         Chatter & Zero-dt State Preservation
// ============================================================================
void testMultiWhiskerSmoothnessAndZeroDt() {
	const SmartFollowAndFramingConfig defaultCfg{};
	const auto& cfg = defaultCfg.multiWhiskerOcclusion;
	MultiWhiskerOcclusionSolver solver( cfg );

	const simd_float3 pivot{ 0.0f, 0.0f, 150.0f };
	const simd_float3 desiredEye{ -300.0f, 0.0f, 150.0f };
	const simd_float3 rightDir{ 0.0f, 1.0f, 0.0f };
	const simd_float3 upDir{ 0.0f, 0.0f, 1.0f };
	const float dt60 = 1.0f / 60.0f;

	// 1A. Smooth corner sweep: wall edge glides continuously into the left whisker fan
	//     and back out. Old binary minCornerBoost jumped targetLateralSlide by +29.25 cm
	//     the instant the first outer whisker grazed the corner.
	solver.reset( 300.0f );
	AabbWall cornerWall{ { -320.0f, -260.0f, 0.0f }, { -210.0f, -135.0f, 400.0f } };
	const CameraCollisionQuery wallQuery{ &AabbWall::raycast, &cornerWall };

	float prevLateral = 0.0f;
	float prevLateralDelta = 0.0f;
	float maxSingleFrameLateralDelta = 0.0f;
	float maxSingleFrameLateralAccel = 0.0f;
	float firstGrazeDelta = 0.0f;
	float peakLateralSlide = 0.0f;
	bool sawFirstGraze = false;

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );

	constexpr uint32_t kHalfSweepFrames = 240u;
	for ( uint32_t f = 0u; f < kHalfSweepFrames * 2u; ++f ) {
		const float u = ( f < kHalfSweepFrames )
							? ( static_cast<float>( f ) / static_cast<float>( kHalfSweepFrames - 1u ) )
							: ( static_cast<float>( kHalfSweepFrames * 2u - 1u - f ) /
								static_cast<float>( kHalfSweepFrames - 1u ) );
		cornerWall.maxCm.y = -135.0f + 120.0f * u; // -135 cm (clear) -> -15 cm (blocked) -> -135 cm

		const OcclusionSolveResult res =
			solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt60, wallQuery );
		const float signedDelta = res.lateralSlideCm - prevLateral;
		const float delta = std::abs( signedDelta );
		const float accel = std::abs( signedDelta - prevLateralDelta );
		maxSingleFrameLateralDelta = std::max( maxSingleFrameLateralDelta, delta );
		maxSingleFrameLateralAccel = std::max( maxSingleFrameLateralAccel, accel );
		peakLateralSlide = std::max( peakLateralSlide, res.lateralSlideCm );

		if ( !sawFirstGraze && res.leftBlockedCount > 0u ) {
			sawFirstGraze = true;
			firstGrazeDelta = delta;
		}
		prevLateral = res.lateralSlideCm;
		prevLateralDelta = signedDelta;
	}

	gCountAllocs.store( false, std::memory_order_release );
	const uint64_t sweepAllocs = gAllocCount.load( std::memory_order_relaxed );

	need( sweepAllocs == 0u, "MultiWhiskerOcclusionSolver performed heap allocations during solve()" );
	need( sawFirstGraze, "Corner sweep fixture never grazed left whisker fan" );
	need( peakLateralSlide > 18.0f, "Smooth corner sweep failed to produce substantial lateral corner slide" );
	need( firstGrazeDelta < 0.10f, "Whisker edge graze triggered a step jump instead of smooth ramp" );
	// With slideOmega=14 rad/s and maxLateralSlideCm=65 cm, tracking the continuous ~27.4 cm
	// inner-flank sweep over 17 frames peaks smoothly at ~1.52 cm/frame (d2 <= 0.15 cm/frame^2),
	// whereas the old discontinuous minCornerBoost jumped targetLateralSlide by +29.25 cm instantly.
	need( maxSingleFrameLateralDelta < 2.0f,
		  "MultiWhiskerOcclusionSolver single-frame lateral slide delta exceeded 2.0 cm C2 bound" );
	need( maxSingleFrameLateralAccel < 0.25f,
		  "MultiWhiskerOcclusionSolver lateral slide second derivative exceeded 0.25 cm/frame^2 C2 bound" );

	// 1B. Grazing wall sweep crossing the old 5.0 cm lateral slide boundary:
	//     Center ray hits a corner slab at x = -170 cm (y <= +3 cm) while left whiskers
	//     push the camera rightward past y = +5 cm and up to > +20 cm.
	//     Verify smooth arm recovery (no discontinuous 5.0 cm switch chatter) AND zero wall clip.
	solver.reset( 300.0f );
	AabbWall grazingCorner{ { -320.0f, -260.0f, 0.0f }, { -170.0f, 3.0f, 400.0f } };
	const CameraCollisionQuery grazeQuery{ &AabbWall::raycast, &grazingCorner };

	float prevArmLen = 300.0f;
	float prevArmDiff = 0.0f;
	uint32_t armChatterReversals = 0u;
	bool crossedFiveCmBoundary = false;
	float maxWallPenetrationCm = 0.0f;

	for ( uint32_t f = 0u; f < 180u; ++f ) {
		const OcclusionSolveResult res =
			solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt60, grazeQuery );
		const simd_float3 eyeOffset = res.resolvedEyeCm - pivot;
		const float eyeDist = simd_length( eyeOffset );
		if ( eyeDist > 1e-4f && !res.thinObstacleRejected ) {
			float hitDist = 0.0f;
			if ( grazeQuery.raycast( pivot, eyeOffset / eyeDist, 400.0f, hitDist ) ) {
				maxWallPenetrationCm = std::max( maxWallPenetrationCm, eyeDist + cfg.probeRadiusCm - hitDist );
			}
		}
		if ( res.lateralSlideCm > 5.0f ) {
			crossedFiveCmBoundary = true;
		}
		const float armDiff = res.effectiveArmLengthCm - prevArmLen;
		if ( f >= 4u && res.lateralSlideCm >= 2.0f && res.lateralSlideCm <= 18.0f ) {
			if ( prevArmDiff * armDiff < -0.25f ) {
				++armChatterReversals;
			}
		}
		prevArmDiff = armDiff;
		prevArmLen = res.effectiveArmLengthCm;
	}

	need( crossedFiveCmBoundary, "Grazing corner fixture did not cross the 5.0 cm slide region" );
	need( armChatterReversals == 0u, "Grazing wall sweep exhibited arm oscillation chatter around 5.0 cm" );
	need( maxWallPenetrationCm <= 1e-3f, "Grazing wall sweep breached probe clearance" );

	// 1C. Zero-dt redraw preservation: solver mid-transition (non-zero lateral, vertical & pulled-in arm)
	//     must leave all internal spring states bit-identical when dtSec <= 0.0f!
	solver.reset( 300.0f );
	MultiWallScene crampedCorner{};
	crampedCorner.count = 3u;
	crampedCorner.walls[0] = AabbWall{ { -320.0f, -260.0f, 0.0f }, { -90.0f, -12.0f, 400.0f } };  // Left wall
	crampedCorner.walls[1] = AabbWall{ { -320.0f, -260.0f, 0.0f }, { 40.0f, 260.0f, 138.0f } };	  // High floor
	crampedCorner.walls[2] = AabbWall{ { -320.0f, -260.0f, 0.0f }, { -220.0f, 260.0f, 400.0f } }; // Back wall
	const CameraCollisionQuery crampedQuery{ &MultiWallScene::raycast, &crampedCorner };

	OcclusionSolveResult midRes{};
	for ( uint32_t f = 0u; f < 3u; ++f ) {
		midRes = solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt60, crampedQuery );
	}
	// At this wall the visible stop is also the spring's initial reach.
	// A held draw must leave the exact contact state in place.
	const float stopped = solver.currentArmDistCm();
	const auto held = solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, 0.f, crampedQuery );
	need( stopped > 0.f && stopped < 206.f && std::abs( stopped + midRes.resolvedEyeCm.x ) < .001f &&
			  solver.currentArmDistCm() == stopped && simd_equal( held.resolvedEyeCm, midRes.resolvedEyeCm ),
		  "Clamped arm must agree with the visible stop, including on a repeated draw" );
	// Open only the back wall to put the arm in motion. Leave both
	// slide contacts active and require the same mid-spring interval.
	crampedCorner.count = 2u;
	for ( uint32_t f = 0u; f < 3u; ++f )
		midRes = solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, dt60, crampedQuery );
	const float armBefore = solver.currentArmDistCm();
	const float latBefore = solver.currentLateralSlideCm();
	const float vertBefore = solver.currentVerticalSlideCm();
	need( std::abs( latBefore ) > 1.0f && std::abs( vertBefore ) > 0.5f && armBefore < 295.0f &&
			  armBefore > 206.0f,
		  "Zero-dt fixture did not establish active lateral, vertical, and releasing arm spring motion" );

	// Repeated dtSec = 0.0f calls (same query, empty query, and negative dt) must never teleport state.
	const OcclusionSolveResult zeroSame =
		solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, 0.0f, crampedQuery );
	need( std::abs( solver.currentLateralSlideCm() - latBefore ) == 0.0f,
		  "dtSec == 0.0f mutated lateral slide spring state" );
	need( std::abs( solver.currentVerticalSlideCm() - vertBefore ) == 0.0f,
		  "dtSec == 0.0f mutated vertical slide spring state" );
	need( std::abs( solver.currentArmDistCm() - armBefore ) == 0.0f,
		  "dtSec == 0.0f mutated arm distance spring state" );
	need( std::abs( zeroSame.lateralSlideCm - midRes.lateralSlideCm ) == 0.0f &&
			  std::abs( zeroSame.verticalSlideCm - midRes.verticalSlideCm ) == 0.0f &&
			  std::abs( zeroSame.effectiveArmLengthCm - midRes.effectiveArmLengthCm ) == 0.0f,
		  "dtSec == 0.0f altered occlusion output on identical redraw" );

	(void)solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, 0.0f, CameraCollisionQuery{} );
	(void)solver.solve( pivot, desiredEye, rightDir, upDir, 38.0f, -0.01f, CameraCollisionQuery{} );
	need( std::abs( solver.currentLateralSlideCm() - latBefore ) == 0.0f &&
			  std::abs( solver.currentVerticalSlideCm() - vertBefore ) == 0.0f &&
			  std::abs( solver.currentArmDistCm() - armBefore ) == 0.0f,
		  "Non-positive dtSec teleported solver spring state when obstacle visibility changed" );

	std::printf(
		"  [PASS] Test 1 (MultiWhiskerOcclusionSolver): maxSlideDelta=%.4f cm (<2 cm), accel=%.4f cm/frame^2, firstGraze=%.5f cm, "
		"peakSlide=%.2f cm, chatter=%u, zeroDtDelta=0.0000 cm, allocs=%llu\n",
		maxSingleFrameLateralDelta, maxSingleFrameLateralAccel, firstGrazeDelta, peakLateralSlide, armChatterReversals,
		static_cast<unsigned long long>( sweepAllocs ) );
}

// ============================================================================
// Test 2: CinemaRigController Step-Size Invariance (60 Hz vs 120 Hz vs 240 Hz)
// ============================================================================
void testCinemaRigStepSizeInvariance() {
	// 2A. Direct verification of stepAnalyticalDampedSpring across all 3 damping regimes
	for ( double zeta : { 0.65, 1.0, 1.45 } ) {
		auto runSpring = [&]( uint32_t steps ) noexcept -> std::array<double, 2> {
			double x = 0.25;
			double v = -0.8;
			const double dt = 1.0 / static_cast<double>( steps );
			for ( uint32_t i = 0u; i < steps; ++i ) {
				stepAnalyticalDampedSpring( x, v, 3.75, 5.2, zeta, dt );
			}
			return { x, v };
		};
		const auto s1 = runSpring( 1u );
		const auto s60 = runSpring( 60u );
		const auto s120 = runSpring( 120u );
		const auto s240 = runSpring( 240u );
		need( std::abs( s60[0] - s1[0] ) < 1e-11 && std::abs( s120[0] - s1[0] ) < 1e-11 &&
				  std::abs( s240[0] - s1[0] ) < 1e-11,
			  "stepAnalyticalDampedSpring position was not step-size invariant" );
		need( std::abs( s60[1] - s1[1] ) < 1e-11 && std::abs( s120[1] - s1[1] ) < 1e-11 &&
				  std::abs( s240[1] - s1[1] ) < 1e-11,
			  "stepAnalyticalDampedSpring velocity was not step-size invariant" );
	}

	// 2B. SteadicamGimbal 1.0 s step-size invariance across 60 / 120 / 240 Hz
	CinemaRigController steadyRig{};
	auto runSteadicam = []( CinemaRigController& rig, uint32_t hz ) noexcept -> CinemaCameraPose {
		rig.setMountType( CameraMountType::SteadicamGimbal );
		rig.resetState( CinemaCameraPose{ simd_make_double3( 0.0, 0.0, 1.65 ),
										  simd_make_double3( 0.0, 0.0, 0.0 ), 50.0, 3.5, 2.8 } );
		CameraMountTargetInput in{};
		in.targetPositionM = simd_make_double3( 3.2, -1.7, 2.15 );
		in.targetEulerRad = simd_make_double3( 0.18, -0.65, 0.12 );
		in.externalAccelMps2 = simd_make_double3( 1.5, -0.4, 0.2 );
		const double dt = 1.0 / static_cast<double>( hz );
		for ( uint32_t i = 0u; i < hz; ++i ) {
			(void)rig.stepMount( in, dt );
		}
		return rig.currentPose();
	};

	// 2C. TechnocraneJib 1.0 s step-size invariance across 60 / 120 / 240 Hz
	CinemaRigController craneRig{};
	auto runTechnocrane = []( CinemaRigController& rig, uint32_t hz ) noexcept -> CinemaCameraPose {
		rig.setMountType( CameraMountType::TechnocraneJib );
		rig.setCranePivotWorldM( simd_make_double3( 1.0, -0.5, 1.2 ) );
		rig.resetState( CinemaCameraPose{ simd_make_double3( 5.5, -0.5, 2.3 ),
										  simd_make_double3( 0.0, 0.0, 0.0 ), 50.0, 3.5, 2.8 } );
		CameraMountTargetInput in{};
		in.craneAzimuthRad = 0.85;
		in.craneElevationRad = 0.48;
		in.craneBoomLengthM = 7.2;
		in.targetEulerRad = simd_make_double3( -0.15, 0.92, 0.05 );
		const double dt = 1.0 / static_cast<double>( hz );
		for ( uint32_t i = 0u; i < hz; ++i ) {
			(void)rig.stepMount( in, dt );
		}
		return rig.currentPose();
	};

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );

	const CinemaCameraPose steady60 = runSteadicam( steadyRig, 60u );
	const CinemaCameraPose steady120 = runSteadicam( steadyRig, 120u );
	const CinemaCameraPose steady240 = runSteadicam( steadyRig, 240u );

	const CinemaCameraPose crane60 = runTechnocrane( craneRig, 60u );
	const CinemaCameraPose crane120 = runTechnocrane( craneRig, 120u );
	const CinemaCameraPose crane240 = runTechnocrane( craneRig, 240u );

	gCountAllocs.store( false, std::memory_order_release );
	const uint64_t rigAllocs = gAllocCount.load( std::memory_order_relaxed );

	const double steadyPosErr = std::max( simd_length( steady60.positionM - steady240.positionM ),
										  simd_length( steady120.positionM - steady240.positionM ) );
	const double steadyAngErr = std::max( simd_length( steady60.eulerRad - steady240.eulerRad ),
										  simd_length( steady120.eulerRad - steady240.eulerRad ) );
	const double cranePosErr = std::max( simd_length( crane60.positionM - crane240.positionM ),
										 simd_length( crane120.positionM - crane240.positionM ) );
	const double craneAngErr = std::max( simd_length( crane60.eulerRad - crane240.eulerRad ),
										 simd_length( crane120.eulerRad - crane240.eulerRad ) );

	need( rigAllocs == 0u, "CinemaRigController::stepMount allocated on the heap" );
	need( steadyPosErr < 1e-4 && steadyAngErr < 1e-4,
		  "SteadicamGimbal exceeded 1e-4 step-size invariance across 60 / 120 / 240 Hz" );
	need( cranePosErr < 1e-4 && craneAngErr < 1e-4,
		  "TechnocraneJib exceeded 1e-4 step-size invariance across 60 / 120 / 240 Hz" );

	std::printf(
		"  [PASS] Test 2 (CinemaRigController 60/120/240 Hz): Steadicam posErr=%.2e m angErr=%.2e rad | "
		"Technocrane posErr=%.2e m angErr=%.2e rad (<1e-4), allocs=%llu\n",
		steadyPosErr, steadyAngErr, cranePosErr, craneAngErr, static_cast<unsigned long long>( rigAllocs ) );
}

// ============================================================================
// Test 3: FixedTickCameraInterpolator Cadence Beat Jitter Elimination,
//         Bit-Exact alpha==1.0f, 0-Tick & Cut Angular Velocity Safety
// ============================================================================
void testFixedTickCameraInterpolator() {
	constexpr double kSimHz = 120.0;
	constexpr float kSpeedCmPerSec = 240.0f; // 2.0 cm per 120 Hz tick
	constexpr float kYawRateRadPerSec = 1.2f;

	auto makeTickPose = [&]( uint64_t tick ) noexcept -> CameraPose {
		const float tSec = static_cast<float>( static_cast<double>( tick ) / kSimHz );
		CameraPose p{};
		p.positionCm = simd_make_float3( kSpeedCmPerSec * tSec, 0.0f, 150.0f );
		p.rotation = simd_quaternion( kYawRateRadPerSec * tSec, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		p.lens.focalLengthMm = 35.0f;
		p.lens.focusDistanceCm = 300.0f;
		return p;
	};

	FixedTickCameraInterpolator interp{};
	uint64_t simTick = 0u;
	interp.reset( makeTickPose( 0u ) );
	interp.pushTickPose( makeTickPose( 1u ), false );
	interp.pushTickPose( makeTickPose( 2u ), false );
	simTick = 2u;

	// Uneven CVDisplayLink frame intervals (in 120 Hz ticks) creating a true 1 / 2 / 3-tick cadence!
	constexpr std::array<double, 6> kFrameDeltaTicks = { 1.45, 2.60, 2.10, 1.40, 2.55, 1.90 };
	double wallTicks = 2.0;

	simd_float3 dummyAngVel{};
	CameraPose prevInterpPose = interp.present( 0.0f, 0.0f, true, dummyAngVel );
	CameraPose prevRawPose = makeTickPose( simTick );

	double rawMinVel = 1e9;
	double rawMaxVel = 0.0;
	double interpNormSum = 0.0;
	double interpNormSqSum = 0.0;
	double maxAngVelErr = 0.0;
	uint32_t frameCount = 0u;
	bool saw1Tick = false;
	bool saw2Tick = false;
	bool saw3Tick = false;

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );

	for ( uint32_t f = 0u; f < 60u; ++f ) {
		const double deltaTicks = kFrameDeltaTicks[f % kFrameDeltaTicks.size()];
		const float frameDtSec = static_cast<float>( deltaTicks / kSimHz );
		wallTicks += deltaTicks;

		const uint64_t dueTick = static_cast<uint64_t>( std::floor( wallTicks ) );
		const uint64_t stepped = dueTick - simTick;
		if ( stepped == 1u )
			saw1Tick = true;
		else if ( stepped == 2u )
			saw2Tick = true;
		else if ( stepped == 3u )
			saw3Tick = true;

		for ( uint64_t t = simTick + 1u; t <= dueTick; ++t ) {
			interp.pushTickPose( makeTickPose( t ), false );
		}
		simTick = dueTick;

		const float alpha = static_cast<float>( std::clamp( wallTicks - static_cast<double>( simTick ), 0.0, 1.0 ) );
		simd_float3 angVel{};
		const CameraPose presented = interp.present( alpha, frameDtSec, false, angVel );
		const CameraPose rawPose = makeTickPose( simTick );

		const double rawDisp = static_cast<double>( simd_distance( rawPose.positionCm, prevRawPose.positionCm ) );
		const double rawVel = rawDisp / static_cast<double>( frameDtSec );
		rawMinVel = std::min( rawMinVel, rawVel );
		rawMaxVel = std::max( rawMaxVel, rawVel );

		const double interpDisp =
			static_cast<double>( simd_distance( presented.positionCm, prevInterpPose.positionCm ) );
		const double expectedDisp = static_cast<double>( kSpeedCmPerSec ) * static_cast<double>( frameDtSec );
		const double normRatio = interpDisp / expectedDisp;
		interpNormSum += normRatio;
		interpNormSqSum += normRatio * normRatio;
		++frameCount;

		const double angErr =
			static_cast<double>( simd_length( angVel - simd_make_float3( 0.0f, 0.0f, kYawRateRadPerSec ) ) );
		maxAngVelErr = std::max( maxAngVelErr, angErr );

		prevInterpPose = presented;
		prevRawPose = rawPose;
	}

	gCountAllocs.store( false, std::memory_order_release );
	const uint64_t interpAllocs = gAllocCount.load( std::memory_order_relaxed );

	const double rawVelSpread = ( rawMaxVel - rawMinVel ) / static_cast<double>( kSpeedCmPerSec );
	const double meanNorm = interpNormSum / static_cast<double>( frameCount );
	const double interpVariance = std::max( 0.0, ( interpNormSqSum / static_cast<double>( frameCount ) ) -
													 ( meanNorm * meanNorm ) );

	need( interpAllocs == 0u, "FixedTickCameraInterpolator allocated on the heap" );
	need( saw1Tick && saw2Tick && saw3Tick, "Uneven CVDisplayLink schedule did not exercise 1/2/3-tick pattern" );
	need( rawVelSpread > 0.30, "Uninterpolated baseline did not reproduce > 30% velocity jitter" );
	need( interpVariance < 1e-4 && std::abs( meanNorm - 1.0 ) < 1e-4,
		  "FixedTickCameraInterpolator failed to reduce per-frame displacement variance below 1e-4" );
	need( maxAngVelErr < 1e-3, "FixedTickCameraInterpolator continuous angular velocity diverged" );

	// 3B. Bit-exact determinism at alpha == 1.0f (replay / offline contract)
	const CameraPose currTickPose = makeTickPose( simTick );
	const CameraPose atOne = interp.sampleAtAlpha( 1.0f );
	const CameraPose aboveOne = interp.sampleAtAlpha( 1.25f );
	need( bitExactPose( atOne, currTickPose ),
		  "FixedTickCameraInterpolator::sampleAtAlpha(1.0f) was not bit-identical to currTickPose" );
	need( bitExactPose( aboveOne, currTickPose ),
		  "FixedTickCameraInterpolator::sampleAtAlpha(>1.0f) was not bit-identical to currTickPose" );

	// 3C. 0-tick frame (constant pose held at alpha == 1.0f & sub-tick advance) + hard cut safety
	simd_float3 angVelHold{};
	(void)interp.present( 1.0f, 1.0f / 60.0f, false, angVelHold );
	// Second consecutive draw with 0 new ticks at alpha == 1.0f -> angular velocity MUST be exact 0!
	(void)interp.present( 1.0f, 1.0f / 60.0f, false, angVelHold );
	need( simd_length( angVelHold ) == 0.0f,
		  "0-tick held frame leaked non-zero phantom rolling-shutter angular velocity" );

	// 0-tick frame during sub-tick interpolation: advance 1 tick, present twice at alpha=0.25 then 0.75
	++simTick;
	interp.pushTickPose( makeTickPose( simTick ), false );
	simd_float3 angVelSubA{};
	simd_float3 angVelSubB{};
	(void)interp.present( 0.25f, 1.0f / 120.0f, true, angVelSubA );
	need( simd_length( angVelSubA ) == 0.0f, "Cut presentation frame did not zero angular velocity" );
	// 0.50 ticks elapsed in 0.50 / 120 s = 1 / 240 s -> exact kYawRateRadPerSec, zero spike!
	(void)interp.present( 0.75f, 1.0f / 240.0f, false, angVelSubB );
	need( simd_length( angVelSubB - simd_make_float3( 0.0f, 0.0f, kYawRateRadPerSec ) ) < 1e-3f,
		  "0-tick sub-tick interpolation frame produced erroneous angular velocity spike" );

	// Hard cut (180-degree instant flip): angular velocity MUST be exact 0!
	CameraPose flippedCut = makeTickPose( simTick );
	flippedCut.positionCm = simd_make_float3( -5000.0f, 4000.0f, 200.0f );
	flippedCut.rotation = simd_quaternion( kCamPi, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	interp.pushTickPose( flippedCut, true );
	simd_float3 angVelCut{};
	const CameraPose cutPresented = interp.present( 0.35f, 1.0f / 60.0f, true, angVelCut );
	need( simd_length( angVelCut ) == 0.0f, "Camera cut spiked angular velocity instead of zeroing" );
	need( bitExactPose( cutPresented, flippedCut ), "Camera cut did not snap immediately to cut pose" );

	// 3D. Floating-origin shift preserves seamless sub-tick blend across origin snap
	FixedTickCameraInterpolator originInterp{};
	CameraPose beforeSnap = makeTickPose( 10u );
	CameraPose afterSnap = makeTickPose( 11u );
	const simd_float3 originShift{ 2000.0f, -1000.0f, 0.0f };
	originInterp.reset( beforeSnap );
	originInterp.shiftOrigin( originShift );
	afterSnap.positionCm -= originShift;
	originInterp.pushTickPose( afterSnap, false );
	const CameraPose midSnap = originInterp.sampleAtAlpha( 0.5f );
	const simd_float3 expectedMid =
		0.5f * ( ( beforeSnap.positionCm - originShift ) + afterSnap.positionCm );
	need( simd_distance( midSnap.positionCm, expectedMid ) < 1e-4f,
		  "shiftOrigin failed to preserve seamless sub-tick interpolation across floating-origin snap" );

	std::printf(
		"  [PASS] Test 3 (FixedTickCameraInterpolator): rawVelSpread=%.1f%% (>30%%) -> interpVar=%.2e (<1e-4), "
		"maxAngErr=%.2e, alpha1=bit-exact, 0-tick/cut=0, allocs=%llu\n",
		rawVelSpread * 100.0, interpVariance, maxAngVelErr, static_cast<unsigned long long>( interpAllocs ) );
}

// ============================================================================
// Test 4: OrbitInputFilter Quantized Burst Smoothing, Zero Overshoot & 0 Allocs
// ============================================================================
void testOrbitInputFilter() {
	OrbitInputFilter filter( 28.0f );
	filter.snap( 0.0f, 0.0f, 1.0f );

	constexpr float kDt = 1.0f / 60.0f;
	constexpr float kBurstYaw = 0.08f;
	constexpr float kBurstPitch = 0.03f;
	constexpr float kBurstZoom = -0.06f;
	constexpr uint32_t kBursts = 10u;
	constexpr uint32_t kFramesPerBurst = 4u;
	constexpr uint32_t kTotalFrames = kBursts * kFramesPerBurst + 90u;

	float prevYaw = filter.yaw();
	float prevPitch = filter.pitch();
	float prevZoom = filter.zoom();
	float maxYawStep = 0.0f;

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );

	for ( uint32_t f = 0u; f < kTotalFrames; ++f ) {
		if ( f < kBursts * kFramesPerBurst && ( f % kFramesPerBurst ) == 0u ) {
			filter.addDeltas( kBurstYaw, kBurstPitch, kBurstZoom, -0.72f, 0.98f, -0.65f, 1.75f );
		}
		filter.step( kDt );

		// Strictly monotonic and zero overshoot on all 3 channels
		need( filter.yaw() >= prevYaw - 1e-6f, "OrbitInputFilter yaw moved backwards (non-monotonic)" );
		need( filter.pitch() >= prevPitch - 1e-6f, "OrbitInputFilter pitch moved backwards (non-monotonic)" );
		need( filter.zoom() <= prevZoom + 1e-6f, "OrbitInputFilter zoom moved backwards (non-monotonic)" );

		need( filter.yaw() <= filter.targetYaw() + 1e-6f, "OrbitInputFilter yaw overshot target" );
		need( filter.pitch() <= filter.targetPitch() + 1e-6f, "OrbitInputFilter pitch overshot target" );
		need( filter.zoom() >= filter.targetZoom() - 1e-6f, "OrbitInputFilter zoom overshot target" );

		maxYawStep = std::max( maxYawStep, filter.yaw() - prevYaw );
		prevYaw = filter.yaw();
		prevPitch = filter.pitch();
		prevZoom = filter.zoom();
	}

	// Zero-dt step must be an exact no-op
	const float settledYaw = filter.yaw();
	const float settledPitch = filter.pitch();
	const float settledZoom = filter.zoom();
	filter.step( 0.0f );
	filter.step( -0.01f );
	need( filter.yaw() == settledYaw && filter.pitch() == settledPitch && filter.zoom() == settledZoom,
		  "OrbitInputFilter::step(<=0) mutated state" );

	gCountAllocs.store( false, std::memory_order_release );
	const uint64_t filterAllocs = gAllocCount.load( std::memory_order_relaxed );

	const float expectedYaw = kBurstYaw * static_cast<float>( kBursts );
	const float expectedPitch = kBurstPitch * static_cast<float>( kBursts );
	const float expectedZoom = 1.0f + kBurstZoom * static_cast<float>( kBursts );

	need( filterAllocs == 0u, "OrbitInputFilter allocated on the heap during steady-state stepping" );
	need( maxYawStep < kBurstYaw * 0.5f,
		  "OrbitInputFilter failed to smooth quantized HID drag burst stair-stepping" );
	need( std::abs( filter.yaw() - expectedYaw ) < 1e-4f &&
			  std::abs( filter.pitch() - expectedPitch ) < 1e-4f &&
			  std::abs( filter.zoom() - expectedZoom ) < 1e-4f,
		  "OrbitInputFilter failed to converge to exact accumulated target" );

	std::printf(
		"  [PASS] Test 4 (OrbitInputFilter): burst=%.3f rad -> maxStep=%.4f rad, settled=(%.4f, %.4f, %.4f), "
		"zero overshoot, allocs=%llu\n",
		kBurstYaw, maxYawStep, filter.yaw(), filter.pitch(), filter.zoom(),
		static_cast<unsigned long long>( filterAllocs ) );
}

} // namespace

int main() {
	try {
		std::printf( "=== OrraMetal Camera Jitter Elimination Regression Suite ===\n" );
		testMultiWhiskerSmoothnessAndZeroDt();
		testCinemaRigStepSizeInvariance();
		testFixedTickCameraInterpolator();
		testOrbitInputFilter();
		std::printf( "=== ALL CAMERA JITTER ELIMINATION TESTS PASSED ===\n" );
		return EXIT_SUCCESS;
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "CameraJitterEliminationTest FAILED: %s\n", e.what() );
		return EXIT_FAILURE;
	}
}
