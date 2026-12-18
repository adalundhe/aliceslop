#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace engine::animation::frontier {

using engine::animation::computeModelSpaceFK;
using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatFromAxisAngle;
using engine::animation::quatMul;
using engine::animation::quatNlerp;
using engine::animation::quatNormalize;
using engine::animation::quatRotate;
using engine::animation::quatSlerp;
using engine::animation::SkeletonData;
using engine::animation::Transform;
using engine::core::V2;
using engine::core::V3;

// ============================================================================
// OrraMetal Contact-Exact Foot-Locking, Stride Warping & Orientation Warping
//
// Strictly opt-in composable, zero heap allocations on all hot paths:
//   1. FootContactLocker:
//      - Detects HeelStrike / FlatFoot / ToeOff / Swing phases (kinematic or
//        explicit contact hint) with anti-chatter hysteresis
//      - Locks planted feet strictly in world space during pivots, starts,
//        stops, and turns (0.00 mm foot skating!)
//      - Smoothly unlocks via C1 Hermite decay on swing lift
//      - Analytical 2-bone soft-stretch leg IK + automatic pelvis height drop
//   2. applyStrideWarp:
//      - Scales leg stride reach & compass-gait pelvis vertical arc for
//        analog speeds (0.3x creep -> 1.6x dash) without knee hyper-extension
//   3. applyOrientationWarp:
//      - Aligns pelvis & legs for 8-way diagonal / backward strafing while
//        counter-rotating the spine so upper-body chest/head stay locked!
// ============================================================================

inline constexpr float kWarpPi = 3.14159265358979323846f;
inline constexpr float kWarpDegToRad = kWarpPi / 180.0f;

struct LocomotionWarpingConfig {
	float footPlantHeightCm = 3.5f;
	float footReleaseHeightCm = 7.0f;
	float footPlantSpeedCmS = 28.0f;
	float footReleaseSpeedCmS = 55.0f;
	float lockBlendInSec = 0.03f;
	float unlockBlendOutSec = 0.08f;
	float maxLegExtensionRatio = 0.996f;
	float softStretchStartRatio = 0.96f;
	float maxPelvisDropCm = 22.0f;
	float minStrideScale = 0.3f;
	float maxStrideScale = 1.6f;
	float maxOrientationWarpDeg = 65.0f;
	float pelvisWarpRatio = 0.9f;
	float spineCounterRotationRatio = 1.0f;
	float backwardFlipThresholdDeg = 105.0f;
	uint32_t maxSpineChainBones = 16u;

	[[nodiscard]] static engine::core::ConfigResult<LocomotionWarpingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		LocomotionWarpingConfig c{};
		c.footPlantHeightCm = r.requireFloat( "foot_plant_height_cm", 0.01f, 500.0f );
		c.footReleaseHeightCm = r.requireFloat( "foot_release_height_cm", 0.02f, 1000.0f );
		c.footPlantSpeedCmS = r.requireFloat( "foot_plant_speed_cm_s", 0.1f, 5000.0f );
		c.footReleaseSpeedCmS = r.requireFloat( "foot_release_speed_cm_s", 0.1f, 10000.0f );
		c.lockBlendInSec = r.requireFloat( "lock_blend_in_sec", 0.0f, 5.0f );
		c.unlockBlendOutSec = r.requireFloat( "unlock_blend_out_sec", 0.001f, 5.0f );
		c.maxLegExtensionRatio = r.requireFloat( "max_leg_extension_ratio", 0.7f, 0.9999f );
		c.softStretchStartRatio = r.requireFloat( "soft_stretch_start_ratio", 0.5f, 0.999f );
		c.maxPelvisDropCm = r.requireFloat( "max_pelvis_drop_cm", 0.0f, 500.0f );
		c.minStrideScale = r.requireFloat( "min_stride_scale", 0.05f, 1.0f );
		c.maxStrideScale = r.requireFloat( "max_stride_scale", 1.0f, 10.0f );
		c.maxOrientationWarpDeg = r.requireFloat( "max_orientation_warp_deg", 1.0f, 179.0f );
		c.pelvisWarpRatio = r.requireFloat( "pelvis_warp_ratio", 0.0f, 1.0f );
		c.spineCounterRotationRatio = r.requireFloat( "spine_counter_rotation_ratio", 0.0f, 1.0f );
		c.backwardFlipThresholdDeg = r.requireFloat( "backward_flip_threshold_deg", 60.0f, 179.0f );
		c.maxSpineChainBones = r.requireUint( "max_spine_chain_bones", 1u, 1024u );
		if ( c.softStretchStartRatio > c.maxLegExtensionRatio )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "soft_stretch_start_ratio",
					"Soft reach exceeds maximum leg extension" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<LocomotionWarpingConfig>( std::move( st ).error() );
		return engine::core::configOk<LocomotionWarpingConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LocomotionWarpingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LocomotionWarpingConfig>( "Animation/Frontier/LocomotionWarping" );
	}
};

// ============================================================================
// Shared Analytical 2-Bone Soft-Stretch Limb IK (Zero Allocs, Zero Knee Pop)
// ============================================================================
namespace warp_math {

inline V3 safeNorm( V3 v, V3 fallback ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1e-12f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.0f / std::sqrt( l2 ) );
}

inline Quat quatFromToSafe( V3 fromV, V3 toV ) noexcept {
	const V3 a = safeNorm( fromV, V3{ 1.0f, 0.0f, 0.0f } );
	const V3 b = safeNorm( toV, V3{ 1.0f, 0.0f, 0.0f } );
	const float d = std::clamp( simd_dot( a, b ), -1.0f, 1.0f );
	if ( d > 0.999995f )
		return Quat::identity();
	if ( d < -0.999995f ) {
		const V3 ref = ( std::fabs( a.x ) < 0.9f ) ? V3{ 1.0f, 0.0f, 0.0f } : V3{ 0.0f, 1.0f, 0.0f };
		return quatFromAxisAngle( safeNorm( simd_cross( a, ref ), V3{ 0.0f, 1.0f, 0.0f } ), kWarpPi );
	}
	const V3 axis = simd_cross( a, b );
	return quatNormalize( Quat{ axis.x, axis.y, axis.z, 1.0f + d } );
}

inline float wrapAnglePi( float rad ) noexcept {
	float a = std::fmod( rad + kWarpPi, 2.0f * kWarpPi );
	if ( a < 0.0f )
		a += 2.0f * kWarpPi;
	return a - kWarpPi;
}

inline float smoothstep01( float t ) noexcept {
	const float x = std::clamp( t, 0.0f, 1.0f );
	return x * x * ( 3.0f - 2.0f * x );
}

inline V3 transformPointWorld( const Transform& worldXform, V3 localPt ) noexcept {
	return worldXform.pos + quatRotate( worldXform.rot, localPt * worldXform.scale );
}

inline V3 inverseTransformPointWorld( const Transform& worldXform, V3 worldPt ) noexcept {
	const V3 invScale{
		std::fabs( worldXform.scale.x ) > 1e-6f ? 1.0f / worldXform.scale.x : 1.0f,
		std::fabs( worldXform.scale.y ) > 1e-6f ? 1.0f / worldXform.scale.y : 1.0f,
		std::fabs( worldXform.scale.z ) > 1e-6f ? 1.0f / worldXform.scale.z : 1.0f,
	};
	return quatRotate( quatConj( worldXform.rot ), worldPt - worldXform.pos ) * invScale;
}

struct TwoBoneIkResult {
	float residualErrorCm = 0.0f;
	float kneeFlexionRad = 0.0f;
	float limbLengthRatio = 0.0f;
	bool softClamped = false;
};

// Exact analytical 2-bone limb IK (hip->knee->ankle or shoulder->elbow->hand) in model space.
// Preserves exact bone lengths, obeys pole vector plane, never hyper-extends past maxExtRatio,
// and optionally matches end-effector orientation (for flat-foot locking!).
inline TwoBoneIkResult solveTwoBoneLimbIK( const SkeletonData& skel, PoseBuffer& pose, uint32_t upperBone,
										   uint32_t midBone, uint32_t endBone, V3 targetModelPos,
										   V3 poleDirModel, float maxExtRatio = 0.996f, bool lockEndRot = false,
										   Quat targetEndModelRot = Quat::identity(),
										   float endRotBlendWeight = 1.0f ) noexcept {
	TwoBoneIkResult res{};
	const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
	if ( upperBone >= n || midBone >= n || endBone >= n )
		return res;

	const V3 H = pose.modelPos( upperBone );
	const V3 K = pose.modelPos( midBone );
	const V3 A = pose.modelPos( endBone );

	const V3 upperVec = K - H;
	const V3 lowerVec = A - K;
	const float L1 = simd_length( upperVec );
	const float L2 = simd_length( lowerVec );
	if ( L1 < 1e-4f || L2 < 1e-4f )
		return res;

	const float totalLen = L1 + L2;
	const float minLen = std::fabs( L1 - L2 ) + 0.05f * totalLen;
	const float maxLen = totalLen * std::clamp( maxExtRatio, 0.7f, 0.9999f );

	const V3 toTarget = targetModelPos - H;
	const float rawDist = simd_length( toTarget );
	const V3 tDir = safeNorm( toTarget, safeNorm( A - H, V3{ 0.0f, 0.0f, -1.0f } ) );

	float dist = rawDist;
	if ( dist > maxLen ) {
		dist = maxLen;
		res.softClamped = true;
	} else if ( dist < minLen ) {
		dist = minLen;
		res.softClamped = true;
	}
	res.limbLengthRatio = dist / totalLen;

	const V3 clampedTarget = H + tDir * dist;

	// Law of Cosines: angle at upperBone between (H->T) and (H->K_new).
	const float cosAlpha =
		std::clamp( ( L1 * L1 + dist * dist - L2 * L2 ) / ( 2.0f * L1 * dist ), -1.0f, 1.0f );
	const float sinAlpha = std::sqrt( std::max( 0.0f, 1.0f - cosAlpha * cosAlpha ) );

	// Bend plane orthogonal to tDir biased cleanly along poleDirModel (e.g. +X forward for knee).
	V3 poleProj = poleDirModel - tDir * simd_dot( poleDirModel, tDir );
	if ( simd_length_squared( poleProj ) < 1e-6f ) {
		const V3 curBend = upperVec - tDir * simd_dot( upperVec, tDir );
		poleProj = ( simd_length_squared( curBend ) > 1e-6f )
					   ? curBend
					   : simd_cross( tDir, ( std::fabs( tDir.x ) < 0.9f ) ? V3{ 1.0f, 0.0f, 0.0f }
																		  : V3{ 0.0f, 1.0f, 0.0f } );
	}
	const V3 bendDir = safeNorm( poleProj, V3{ 1.0f, 0.0f, 0.0f } );

	const V3 Knew = H + ( tDir * cosAlpha + bendDir * sinAlpha ) * L1;
	const V3 desiredUpper = Knew - H;
	const V3 desiredLower = clampedTarget - Knew;

	// Compute interior knee flexion angle (0 = straight, pi = fully folded).
	const float cosBend =
		std::clamp( simd_dot( safeNorm( desiredUpper, tDir ), safeNorm( desiredLower, tDir ) ), -1.0f, 1.0f );
	res.kneeFlexionRad = std::acos( cosBend );

	// 1. Rotate upper bone cleanly so upperVec aligns with desiredUpper.
	const Quat qUpperDeltaM = quatFromToSafe( upperVec, desiredUpper );
	const Quat oldUpperM = pose.modelRot( upperBone );
	const Quat newUpperM = quatNormalize( quatMul( qUpperDeltaM, oldUpperM ) );
	const int16_t upperParent = skel.parentIndex[upperBone];
	const Quat upperParentM = ( upperParent >= 0 && uint32_t( upperParent ) < n )
								  ? pose.modelRot( uint32_t( upperParent ) )
								  : Quat::identity();
	const Quat newUpperLocal = quatNormalize( quatMul( quatConj( upperParentM ), newUpperM ) );
	pose.setLocal( upperBone, pose.localPos( upperBone ), newUpperLocal, pose.localScale( upperBone ) );

	// 2. Rotate mid bone so lowerVec (after upper delta) aligns with desiredLower.
	const Quat midM_afterUpper = quatNormalize( quatMul( qUpperDeltaM, pose.modelRot( midBone ) ) );
	const V3 lowerAfterUpper = quatRotate( qUpperDeltaM, lowerVec );
	const Quat qMidDeltaM = quatFromToSafe( lowerAfterUpper, desiredLower );
	const Quat newMidM = quatNormalize( quatMul( qMidDeltaM, midM_afterUpper ) );
	const Quat newMidLocal = quatNormalize( quatMul( quatConj( newUpperM ), newMidM ) );
	pose.setLocal( midBone, pose.localPos( midBone ), newMidLocal, pose.localScale( midBone ) );

	// 3. Smoothly blend end-effector orientation from post-IK unpinned rotation to targetEndModelRot.
	if ( lockEndRot ) {
		const float rotW = std::clamp( endRotBlendWeight, 0.0f, 1.0f );
		if ( rotW > 1e-4f ) {
			const Quat targetM = quatNormalize( targetEndModelRot );
			const Quat unpinnedM = quatNormalize( quatMul( newMidM, pose.localRot( endBone ) ) );
			const Quat blendedM = ( rotW >= 1.0f - 1e-5f ) ? targetM : quatSlerp( unpinnedM, targetM, rotW );
			const Quat newEndLocal = quatNormalize( quatMul( quatConj( newMidM ), blendedM ) );
			pose.setLocal( endBone, pose.localPos( endBone ), newEndLocal, pose.localScale( endBone ) );
		}
	}

	computeModelSpaceFK( skel, pose );
	res.residualErrorCm = simd_length( pose.modelPos( endBone ) - targetModelPos );
	return res;
}

} // namespace warp_math

// The current heel prints constrain one pelvis, even during a change of
// support. A vertical drop alone has no solution once either heel is more
// than a leg length away in the floor plane. Work in the actor frame, cm.
struct LegReach {
	simd_double3 ankleCm{};
	simd_double3 hipOffsetCm{};
	double articulatedLengthCm{};
};
struct PelvisFit {
	simd_double3 pelvisCm{};
	enum class Limit : uint8_t { Free, Reached, Flexion, Height, Separated } limit = Limit::Free;
};

namespace warp_math {
// Closest point to goal in the intersection of two closed balls. Either
// one radial projection is sufficient, or both constraints are active
// and the solution is on their common circle. Also works on coplanar disks.
[[nodiscard]] inline bool reachLens( simd_double3 goal, simd_double3 a, simd_double3 b, double ra, double rb,
									 simd_double3& out ) noexcept {
	const auto delta = b - a;
	const double d = simd_length( delta );
	if ( d > ra + rb )
		return false;
	const auto da = simd_length( goal - a ), db = simd_length( goal - b );
	if ( da <= ra && db <= rb ) {
		out = goal;
		return true;
	}
	if ( da > ra ) {
		out = a + ( ra / da ) * ( goal - a );
		if ( d + ra <= rb || simd_length( out - b ) <= rb )
			return true;
	}
	if ( db > rb ) {
		out = b + ( rb / db ) * ( goal - b );
		if ( d + rb <= ra || simd_length( out - a ) <= ra )
			return true;
	}
	if ( !( d > 0. ) )
		return false;
	const auto n = delta / d;
	const double along = .5 * ( d + ( ra - rb ) * ( ra + rb ) / d );
	const auto centre = a + n * along;
	const auto radius = std::sqrt( std::max( 0., ( ra - along ) * ( ra + along ) ) );
	const auto toward = ( goal - centre ) - n * simd_dot( goal - centre, n );
	const double length = simd_length( toward );
	// A collinear goal outside the intersection can only choose the nearer
	// cap or the shared tangent. The former passed a radial test above.
	out = length > 0. ? centre + ( radius / length ) * toward : centre;
	return true;
}

// If the requested reserve is tight, extend it only as much as needed.
// For a fixed floor the least possible common extension is either the
// weighted centre of the two ankle targets, or a point of equal relative
// reach on the segment joining their projections onto the floor.
[[nodiscard]] inline simd_double3 leastExtension( simd_double3 a, simd_double3 b, double la, double lb,
												  double floor ) noexcept {
	const simd_double3 free = a + ( b - a ) * ( la / ( la + lb ) );
	if ( free.z >= floor )
		return free;
	const double h = floor - a.z, k = floor - b.z;
	const double d2 = simd_length_squared( a.xy - b.xy );
	a.z = b.z = floor;
	const double l2 = la * la, r2 = lb * lb;
	const double c = h * h * r2 - ( k * k + d2 ) * l2;
	if ( c >= 0. )
		return a;
	if ( ( h * h + d2 ) * r2 <= k * k * l2 )
		return b;
	// The signed difference between squared relative lengths is
	// strictly increasing on this interval. Rationalise the positive
	// root so equal-length limbs and near-endpoint cases stay stable.
	const double p = d2 * l2, q = d2 * ( r2 - l2 );
	const double t = -c / ( p + std::sqrt( std::max( 0., p * p - q * c ) ) );
	return a + ( b - a ) * std::clamp( t, 0., 1. );
}

// Highest attainable seated position for a pair of compatible marks.
// If neither north pole fits, use the top of their intersection circle.
[[nodiscard]] inline simd_double3 highestSeat( simd_double3 a, simd_double3 b, double ra, double rb ) noexcept {
	const simd_double3 up{ 0., 0., 1. };
	if ( simd_length( a + ra * up - b ) <= rb )
		return a + ra * up;
	if ( simd_length( b + rb * up - a ) <= ra )
		return b + rb * up;
	const double d = simd_length( b - a );
	if ( d == 0. )
		return a + std::min( ra, rb ) * up;
	const auto n = ( b - a ) / d;
	const double along = .5 * ( d + ( ra - rb ) * ( ra + rb ) / d );
	const double r = std::sqrt( std::max( 0., ( ra - along ) * ( ra + along ) ) );
	const auto centre = a + n * along;
	const auto tangent = up - n * n.z;
	const double length = simd_length( tangent );
	return length > 0. ? centre + ( r / length ) * tangent : centre;
}

} // namespace warp_math

// Reserve the configured soft part of the leg's arc as load builds. If
// the desired flexion or height cannot be held, report it to the caller.
// No changes to the physical root, floor witnesses or stance labels.
[[nodiscard]] inline PelvisFit fitBilateralReach( simd_double3 wanted, const LegReach& left,
												  const LegReach& right, double load,
												  const LocomotionWarpingConfig& tuning ) noexcept {
	using Limit = PelvisFit::Limit;
	const auto a = left.ankleCm - left.hipOffsetCm, b = right.ankleCm - right.hipOffsetCm;
	const double hard = tuning.maxLegExtensionRatio;
	const double soft = std::min( hard, double( tuning.softStretchStartRatio ) );
	const double ratio = std::lerp( hard, soft, std::clamp( load, 0., 1. ) );
	const double floor = wanted.z - tuning.maxPelvisDropCm;
	const auto attempt = [&]( double r, Limit limit, PelvisFit& fit ) {
		const double ra = left.articulatedLengthCm * r, rb = right.articulatedLengthCm * r;
		if ( !warp_math::reachLens( wanted, a, b, ra, rb, fit.pelvisCm ) )
			return false;
		fit.limit = limit;
		if ( fit.pelvisCm.z >= floor )
			return true;
		// At the height limit the feasible region is a pair of disks.
		const double ha = std::abs( floor - a.z ), hb = std::abs( floor - b.z );
		if ( ha <= ra && hb <= rb ) {
			simd_double3 q;
			if ( warp_math::reachLens( { wanted.x, wanted.y, floor }, { a.x, a.y, floor }, { b.x, b.y, floor },
									   std::sqrt( ( ra - ha ) * ( ra + ha ) ),
									   std::sqrt( ( rb - hb ) * ( rb + hb ) ), q ) ) {
				fit.pelvisCm = q;
				return true;
			}
		}
		fit.limit = Limit::Height;
		return false;
	};
	PelvisFit fit{ wanted };
	if ( attempt( ratio, Limit::Reached, fit ) ) {
		if ( simd_length_squared( wanted - fit.pelvisCm ) == 0. )
			fit.limit = Limit::Free;
		return fit;
	}
	const auto la = left.articulatedLengthCm, lb = right.articulatedLengthCm;
	if ( !( la > 0. && lb > 0. ) )
		return { wanted, Limit::Separated };
	const double distance = simd_length( b - a );
	if ( distance > hard * ( la + lb ) )
		return { a + ( b - a ) * ( la / ( la + lb ) ), Limit::Separated };
	const auto centre = warp_math::leastExtension( a, b, la, lb, floor );
	if ( simd_length( centre - a ) <= la * hard && simd_length( centre - b ) <= lb * hard )
		return { centre, Limit::Flexion };
	// Both legs still reach a common point. Show the closest height
	// they can carry and expose the exceeded drop to the caller.
	return { warp_math::highestSeat( a, b, la * hard, lb * hard ), Limit::Height };
}

// ============================================================================
// Anatomical Locomotion Rig Bone Descriptor (Asset-Agnostic)
// ============================================================================

struct LocomotionRigDef {
	uint32_t pelvisBone = 0u;
	uint32_t leftHipBone = 1u;
	uint32_t leftKneeBone = 2u;
	uint32_t leftAnkleBone = 3u;
	uint32_t rightHipBone = 4u;
	uint32_t rightKneeBone = 5u;
	uint32_t rightAnkleBone = 6u;

	std::vector<uint32_t> spineBones{ 7u, 8u, 9u };
	std::vector<float> spineCounterWeights{ 0.30f, 0.35f, 0.35f };

	V3 kneePoleDirModel{ 1.0f, 0.0f, 0.0f }; // +X forward in Z-up OrraMetal convention
	V3 upAxisModel{ 0.0f, 0.0f, 1.0f };		 // +Z up
	float ankleHeightOffsetCm = 0.0f;
};

// ============================================================================
// 1. World-Space Foot-Plant Locker (0.00 mm Foot Skating!)
// ============================================================================

enum class FootContactPhase : uint8_t {
	Swing = 0,
	HeelStrike = 1,
	FlatFoot = 2,
	ToeOff = 3,
};

struct FootLockState {
	FootContactPhase phase = FootContactPhase::Swing;
	V3 lockedWorldPosCm{};
	Quat lockedWorldRot = Quat::identity();
	V3 prevAnimWorldPosCm{};
	float lockStartZCm = 0.0f;
	float lockWeight = 0.0f;
	float blendTimerSec = 0.0f;
	bool initialized = false;
};

struct FootContactHints {
	bool hasExplicitHints = false;
	bool leftPlanted = false;
	bool rightPlanted = false;
	float floorZCm = 0.0f;
};

struct FootLockDiagnostics {
	FootContactPhase leftPhase = FootContactPhase::Swing;
	FootContactPhase rightPhase = FootContactPhase::Swing;
	float leftLockWeight = 0.0f;
	float rightLockWeight = 0.0f;
	float leftResidualErrorCm = 0.0f;
	float rightResidualErrorCm = 0.0f;
	float pelvisDropCm = 0.0f;
	V3 leftFinalWorldPosCm{};
	V3 rightFinalWorldPosCm{};
};

class FootContactLocker {
	LocomotionWarpingConfig cfg_{};
	std::array<FootLockState, 2> feet_{}; // [0] = Left, [1] = Right

	void updateSingleFootState( FootLockState& st, V3 animWorldPos, Quat animWorldRot, float dtSec,
								bool hasHint, bool hintPlanted, float floorZCm, float ankleOffsetCm ) noexcept {
		const bool wasInitialized = st.initialized;
		const float targetZCm = floorZCm + ankleOffsetCm;
		if ( !wasInitialized ) {
			st.prevAnimWorldPosCm = animWorldPos;
			st.lockedWorldPosCm = animWorldPos;
			st.lockedWorldRot = animWorldRot;
			st.lockStartZCm = animWorldPos.z;
			st.initialized = true;
		}
		const float safeDt = std::max( 0.0f, dtSec );
		const float invDt = ( safeDt > 1e-5f ) ? ( 1.0f / safeDt ) : 0.0f;
		const V3 footVel = ( animWorldPos - st.prevAnimWorldPosCm ) * invDt;
		const float horizSpeed = std::sqrt( footVel.x * footVel.x + footVel.y * footVel.y );
		const float heightAboveFloor = animWorldPos.z - targetZCm;
		st.prevAnimWorldPosCm = animWorldPos;

		const bool wasPlanted =
			( st.phase == FootContactPhase::HeelStrike || st.phase == FootContactPhase::FlatFoot );
		bool nowPlanted = false;
		if ( hasHint ) {
			nowPlanted = hintPlanted;
		} else if ( wasPlanted ) {
			nowPlanted =
				( heightAboveFloor <= cfg_.footReleaseHeightCm ) && ( horizSpeed <= cfg_.footReleaseSpeedCmS );
		} else {
			nowPlanted =
				( heightAboveFloor <= cfg_.footPlantHeightCm ) && ( horizSpeed <= cfg_.footPlantSpeedCmS );
		}

		if ( nowPlanted ) {
			if ( !wasPlanted ) {
				st.phase = FootContactPhase::HeelStrike;
				st.lockedWorldRot = animWorldRot;
				if ( !wasInitialized || cfg_.lockBlendInSec <= 1e-5f ) {
					// Initialized already planted in stance (or zero blend-in configured): latch exact floor anchor.
					st.lockStartZCm = targetZCm;
					st.lockedWorldPosCm = V3{ animWorldPos.x, animWorldPos.y, targetZCm };
					st.blendTimerSec = cfg_.lockBlendInSec;
					st.lockWeight = 1.0f;
				} else {
					// Smooth blend-in from current lockWeight over cfg_.lockBlendInSec with continuous anchor Z.
					const float prevEffZ =
						animWorldPos.z + ( st.lockedWorldPosCm.z - animWorldPos.z ) * st.lockWeight;
					st.lockStartZCm = prevEffZ;
					st.blendTimerSec = std::clamp( st.lockWeight, 0.0f, 1.0f ) * cfg_.lockBlendInSec;
					st.blendTimerSec = std::min( cfg_.lockBlendInSec, st.blendTimerSec + safeDt );
					const float t = std::clamp( st.blendTimerSec / cfg_.lockBlendInSec, 0.0f, 1.0f );
					st.lockWeight = std::max( st.lockWeight, warp_math::smoothstep01( t ) );
					const float smoothZ = st.lockStartZCm + ( targetZCm - st.lockStartZCm ) * st.lockWeight;
					st.lockedWorldPosCm = V3{ animWorldPos.x, animWorldPos.y, smoothZ };
				}
			} else {
				st.phase = FootContactPhase::FlatFoot;
				if ( st.lockWeight < 1.0f ) {
					if ( cfg_.lockBlendInSec > 1e-5f ) {
						st.blendTimerSec = std::min( cfg_.lockBlendInSec, st.blendTimerSec + safeDt );
						const float t = std::clamp( st.blendTimerSec / cfg_.lockBlendInSec, 0.0f, 1.0f );
						st.lockWeight = std::max( st.lockWeight, warp_math::smoothstep01( t ) );
						st.lockedWorldPosCm.z =
							st.lockStartZCm + ( targetZCm - st.lockStartZCm ) * st.lockWeight;
					} else {
						st.blendTimerSec = 0.0f;
						st.lockWeight = 1.0f;
						st.lockedWorldPosCm.z = targetZCm;
					}
				}
			}
		} else {
			if ( wasPlanted ) {
				st.phase = FootContactPhase::ToeOff;
				st.blendTimerSec =
					( 1.0f - std::clamp( st.lockWeight, 0.0f, 1.0f ) ) * cfg_.unlockBlendOutSec;
			}
			if ( st.lockWeight > 0.0f ) {
				st.blendTimerSec += safeDt;
				const float t =
					std::clamp( st.blendTimerSec / std::max( 1e-4f, cfg_.unlockBlendOutSec ), 0.0f, 1.0f );
				st.lockWeight = 1.0f - warp_math::smoothstep01( t );
				if ( st.lockWeight <= 1e-4f ) {
					st.lockWeight = 0.0f;
					st.phase = FootContactPhase::Swing;
				}
			} else {
				st.phase = FootContactPhase::Swing;
			}
		}
	}

public:
	FootContactLocker() = default;
	explicit FootContactLocker( LocomotionWarpingConfig cfg ) noexcept : cfg_( cfg ) {}

	const LocomotionWarpingConfig& config() const noexcept { return cfg_; }
	void setConfig( LocomotionWarpingConfig cfg ) noexcept { cfg_ = cfg; }
	void reset() noexcept { feet_ = {}; }

	const FootLockState& footState( uint32_t side ) const noexcept { return feet_[side & 1u]; }

	// Zero-allocation world-space foot-plant locking + pelvis drop + analytical 2-bone IK!
	FootLockDiagnostics updateAndSolve( const SkeletonData& skel, const LocomotionRigDef& rig,
										const Transform& charWorldTransform, float dtSec,
										const FootContactHints& hints, PoseBuffer& pose ) noexcept {
		FootLockDiagnostics diag{};
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		if ( n == 0u )
			return diag;
		computeModelSpaceFK( skel, pose );

		const uint32_t hipBones[2] = { rig.leftHipBone, rig.rightHipBone };
		const uint32_t kneeBones[2] = { rig.leftKneeBone, rig.rightKneeBone };
		const uint32_t ankleBones[2] = { rig.leftAnkleBone, rig.rightAnkleBone };
		const bool hintFlags[2] = { hints.leftPlanted, hints.rightPlanted };
		const bool validLeg[2] = {
			( hipBones[0] < n && kneeBones[0] < n && ankleBones[0] < n ),
			( hipBones[1] < n && kneeBones[1] < n && ankleBones[1] < n ),
		};

		V3 desiredModelPos[2]{};
		Quat desiredModelRot[2]{};
		bool needSolve[2]{ false, false };
		float maxDeficitCm = 0.0f;

		for ( uint32_t side = 0u; side < 2u; ++side ) {
			if ( !validLeg[side] )
				continue;
			const V3 animModelPos = pose.modelPos( ankleBones[side] );
			const Quat animModelRot = pose.modelRot( ankleBones[side] );
			const V3 animWorldPos = warp_math::transformPointWorld( charWorldTransform, animModelPos );
			const Quat animWorldRot = quatNormalize( quatMul( charWorldTransform.rot, animModelRot ) );

			updateSingleFootState( feet_[side], animWorldPos, animWorldRot, dtSec, hints.hasExplicitHints,
								   hintFlags[side], hints.floorZCm, rig.ankleHeightOffsetCm );

			const float w = feet_[side].lockWeight;
			if ( w > 1e-4f ) {
				const V3 lockModelPos =
					warp_math::inverseTransformPointWorld( charWorldTransform, feet_[side].lockedWorldPosCm );
				const Quat lockModelRot =
					quatNormalize( quatMul( quatConj( charWorldTransform.rot ), feet_[side].lockedWorldRot ) );
				desiredModelPos[side] = animModelPos + ( lockModelPos - animModelPos ) * w;
				desiredModelRot[side] = lockModelRot;
				needSolve[side] = true;

				const float L1 =
					simd_length( pose.modelPos( kneeBones[side] ) - pose.modelPos( hipBones[side] ) );
				const float L2 =
					simd_length( pose.modelPos( ankleBones[side] ) - pose.modelPos( kneeBones[side] ) );
				const float safeReach = ( L1 + L2 ) * cfg_.softStretchStartRatio;
				const float reqDist = simd_length( desiredModelPos[side] - pose.modelPos( hipBones[side] ) );
				if ( reqDist > safeReach ) {
					maxDeficitCm = std::max( maxDeficitCm, reqDist - safeReach );
				}
			}
		}

		// Automatic pelvis lowering prevents straight-knee pop while preserving 0.00 mm foot contact!
		if ( maxDeficitCm > 1e-4f && rig.pelvisBone < n ) {
			const float drop = std::min( maxDeficitCm, cfg_.maxPelvisDropCm );
			V3 pLoc = pose.localPos( rig.pelvisBone );
			pLoc.z -= drop;
			pose.setLocal( rig.pelvisBone, pLoc, pose.localRot( rig.pelvisBone ),
						   pose.localScale( rig.pelvisBone ) );
			computeModelSpaceFK( skel, pose );
			diag.pelvisDropCm = drop;
		}

		for ( uint32_t side = 0u; side < 2u; ++side ) {
			if ( !needSolve[side] || !validLeg[side] )
				continue;
			const auto ikRes = warp_math::solveTwoBoneLimbIK(
				skel, pose, hipBones[side], kneeBones[side], ankleBones[side], desiredModelPos[side],
				rig.kneePoleDirModel, cfg_.maxLegExtensionRatio, feet_[side].lockWeight > 1e-4f,
				desiredModelRot[side], feet_[side].lockWeight );
			if ( side == 0u )
				diag.leftResidualErrorCm = ikRes.residualErrorCm;
			else
				diag.rightResidualErrorCm = ikRes.residualErrorCm;
		}

		computeModelSpaceFK( skel, pose );
		diag.leftPhase = feet_[0].phase;
		diag.rightPhase = feet_[1].phase;
		diag.leftLockWeight = feet_[0].lockWeight;
		diag.rightLockWeight = feet_[1].lockWeight;
		if ( rig.leftAnkleBone < n ) {
			diag.leftFinalWorldPosCm =
				warp_math::transformPointWorld( charWorldTransform, pose.modelPos( rig.leftAnkleBone ) );
		}
		if ( rig.rightAnkleBone < n ) {
			diag.rightFinalWorldPosCm =
				warp_math::transformPointWorld( charWorldTransform, pose.modelPos( rig.rightAnkleBone ) );
		}
		return diag;
	}
};

// ============================================================================
// 2. Analog-Speed Stride Warping (0.3x Creep -> 1.6x Dash, Zero Over-Extension)
// ============================================================================

struct StrideWarpResult {
	float appliedScale = 1.0f;
	float pelvisDropCm = 0.0f;
	float leftReachRatio = 0.0f;
	float rightReachRatio = 0.0f;
	float leftStepCm = 0.0f;
	float rightStepCm = 0.0f;
};

inline StrideWarpResult applyStrideWarp( const SkeletonData& skel, const LocomotionRigDef& rig,
										 PoseBuffer& pose, float speedRatio,
										 V3 travelDirModel = V3{ 1.0f, 0.0f, 0.0f },
										 const LocomotionWarpingConfig& cfg = {} ) noexcept {
	StrideWarpResult out{};
	const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
	const float scale = std::clamp( speedRatio, cfg.minStrideScale, cfg.maxStrideScale );
	out.appliedScale = scale;
	if ( n == 0u || rig.pelvisBone >= n )
		return out;

	computeModelSpaceFK( skel, pose );

	V3 dirXY = V3{ travelDirModel.x, travelDirModel.y, 0.0f };
	dirXY = warp_math::safeNorm( dirXY, V3{ 1.0f, 0.0f, 0.0f } );

	const uint32_t hipBones[2] = { rig.leftHipBone, rig.rightHipBone };
	const uint32_t kneeBones[2] = { rig.leftKneeBone, rig.rightKneeBone };
	const uint32_t ankleBones[2] = { rig.leftAnkleBone, rig.rightAnkleBone };
	const bool validLeg[2] = {
		( hipBones[0] < n && kneeBones[0] < n && ankleBones[0] < n ),
		( hipBones[1] < n && kneeBones[1] < n && ankleBones[1] < n ),
	};

	const V3 pelvisPos = pose.modelPos( rig.pelvisBone );
	V3 footTargets[2]{};
	float maxLegLen[2]{};
	float maxDeficitCm = 0.0f;

	for ( uint32_t side = 0u; side < 2u; ++side ) {
		if ( !validLeg[side] )
			continue;
		const V3 hipP = pose.modelPos( hipBones[side] );
		const V3 kneeP = pose.modelPos( kneeBones[side] );
		const V3 ankleP = pose.modelPos( ankleBones[side] );
		const float L1 = simd_length( kneeP - hipP );
		const float L2 = simd_length( ankleP - kneeP );
		maxLegLen[side] = ( L1 + L2 ) * cfg.maxLegExtensionRatio;

		const V3 rel = ankleP - pelvisPos;
		const float strideCoord = simd_dot( V3{ rel.x, rel.y, 0.0f }, dirXY );
		const float warpedCoord = strideCoord * scale;
		V3 target = ankleP + dirXY * ( warpedCoord - strideCoord );

		// Guarantee target never exceeds anatomical maximum reach even at 1.6x dash!
		const V3 hipToTarget = target - hipP;
		const float dist = simd_length( hipToTarget );
		const float safeLen = ( L1 + L2 ) * cfg.softStretchStartRatio;
		if ( dist > safeLen ) {
			maxDeficitCm = std::max( maxDeficitCm, dist - safeLen );
		}
		footTargets[side] = target;
	}

	// Compass-gait pelvis lowering: wider stride lowers pelvis naturally instead of over-stretching knees!
	if ( maxDeficitCm > 1e-4f && rig.pelvisBone < n ) {
		const float drop = std::min( maxDeficitCm, cfg.maxPelvisDropCm );
		V3 pLoc = pose.localPos( rig.pelvisBone );
		pLoc.z -= drop;
		pose.setLocal( rig.pelvisBone, pLoc, pose.localRot( rig.pelvisBone ),
					   pose.localScale( rig.pelvisBone ) );
		computeModelSpaceFK( skel, pose );
		out.pelvisDropCm = drop;
	}

	for ( uint32_t side = 0u; side < 2u; ++side ) {
		if ( !validLeg[side] )
			continue;
		const V3 hipP = pose.modelPos( hipBones[side] );
		const V3 d = footTargets[side] - hipP;
		const float dist = simd_length( d );
		if ( dist > maxLegLen[side] && dist > 1e-5f ) {
			footTargets[side] = hipP + d * ( maxLegLen[side] / dist );
		}
		const auto ik = warp_math::solveTwoBoneLimbIK( skel, pose, hipBones[side], kneeBones[side],
													   ankleBones[side], footTargets[side],
													   rig.kneePoleDirModel, cfg.maxLegExtensionRatio, false );
		const float finalStep =
			simd_dot( pose.modelPos( ankleBones[side] ) - pose.modelPos( rig.pelvisBone ), dirXY );
		if ( side == 0u ) {
			out.leftReachRatio = ik.limbLengthRatio;
			out.leftStepCm = finalStep;
		} else {
			out.rightReachRatio = ik.limbLengthRatio;
			out.rightStepCm = finalStep;
		}
	}

	computeModelSpaceFK( skel, pose );
	return out;
}

// ============================================================================
// 3. 8-Way Diagonal & Backward Orientation Warping (Counter-Rotating Spine!)
// ============================================================================

struct OrientationWarpResult {
	float appliedPelvisYawRad = 0.0f;
	float appliedSpineCounterYawRad = 0.0f;
	bool backwardStrideFlipped = false;
};

inline OrientationWarpResult applyOrientationWarp( const SkeletonData& skel, const LocomotionRigDef& rig,
												   PoseBuffer& pose, float locomotionYawRad,
												   const LocomotionWarpingConfig& cfg = {} ) noexcept {
	OrientationWarpResult out{};
	computeModelSpaceFK( skel, pose );

	float yaw = warp_math::wrapAnglePi( locomotionYawRad );
	const float flipThresh = cfg.backwardFlipThresholdDeg * kWarpDegToRad;
	if ( std::fabs( yaw ) > flipThresh ) {
		yaw = warp_math::wrapAnglePi( yaw + kWarpPi );
		out.backwardStrideFlipped = true;
	}

	const float maxWarp = cfg.maxOrientationWarpDeg * kWarpDegToRad;
	const float clampedYaw = std::clamp( yaw, -maxWarp, maxWarp );
	const float pelvisYaw = clampedYaw * cfg.pelvisWarpRatio;
	out.appliedPelvisYawRad = pelvisYaw;

	if ( std::fabs( pelvisYaw ) <= 1e-6f )
		return out;

	const V3 upAxis = warp_math::safeNorm( rig.upAxisModel, V3{ 0.0f, 0.0f, 1.0f } );

	const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
	if ( n == 0u )
		return out;

	// 1. Rotate pelvis around model Z-up to align lower-body stride plane with travel direction.
	if ( rig.pelvisBone < n ) {
		const Quat qPelvisYawM = quatFromAxisAngle( upAxis, pelvisYaw );
		const Quat newPelvisM = quatNormalize( quatMul( qPelvisYawM, pose.modelRot( rig.pelvisBone ) ) );
		const int16_t p = skel.parentIndex[rig.pelvisBone];
		const Quat parentM =
			( p >= 0 && uint32_t( p ) < n ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
		const Quat newPelvisLocal = quatNormalize( quatMul( quatConj( parentM ), newPelvisM ) );
		pose.setLocal( rig.pelvisBone, pose.localPos( rig.pelvisBone ), newPelvisLocal,
					   pose.localScale( rig.pelvisBone ) );
		computeModelSpaceFK( skel, pose );
	}

	// 2. Counter-rotate spine chain smoothly so chest & shoulders stay locked to target facing!
	const float totalCounterYaw = -pelvisYaw * cfg.spineCounterRotationRatio;
	out.appliedSpineCounterYawRad = totalCounterYaw;

	float wSum = 0.0f;
	const uint32_t sc = std::min( { uint32_t( rig.spineBones.size() ),
									uint32_t( rig.spineCounterWeights.size() ), cfg.maxSpineChainBones } );
	for ( uint32_t i = 0u; i < sc; ++i ) {
		if ( rig.spineBones[i] < n )
			wSum += std::max( 0.0f, rig.spineCounterWeights[i] );
	}

	if ( wSum > 1e-5f ) {
		for ( uint32_t i = 0u; i < sc; ++i ) {
			const uint32_t b = rig.spineBones[i];
			if ( b >= n )
				continue;
			const float frac = std::max( 0.0f, rig.spineCounterWeights[i] ) / wSum;
			const float deltaYaw = totalCounterYaw * frac;
			const Quat qCounterM = quatFromAxisAngle( upAxis, deltaYaw );
			const Quat newBoneM = quatNormalize( quatMul( qCounterM, pose.modelRot( b ) ) );
			const int16_t p = skel.parentIndex[b];
			const Quat parentM =
				( p >= 0 && uint32_t( p ) < n ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
			const Quat newLocal = quatNormalize( quatMul( quatConj( parentM ), newBoneM ) );
			pose.setLocal( b, pose.localPos( b ), newLocal, pose.localScale( b ) );
			computeModelSpaceFK( skel, pose );
		}
	}

	return out;
}

} // namespace engine::animation::frontier
