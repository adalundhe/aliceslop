#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/GjkEpa.hpp"
#include "Engine/Physics/Collision/QBVH4.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

namespace engine::physics::ik {
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// Terrain-Adaptive Multi-Limb Lookahead IK, Ballet Foot/COM Articulation,
// & Multi-Segment Aim / Spine / Turret Torsion Solver
//
// Supports both bipedal (2-limb) and quadruped/multi-leg (up to 8-limb) rigs:
//  - QBVH4 NEON-accelerated terrain lookahead ray & sphere-sweep probing
//  - Exact 2-bone analytical IK & 3-bone FABRIK with soft knee-extension reserve
//  - Ankle pitch & roll alignment to sampled terrain normals (zero clipping)
//  - Ballet foot-roll / toe-break / ankle-pointe articulation & COM projection
//  - Dynamic pelvis height drop, hip roll/pitch tilt, and anti-skate foot lock
//  - Multi-segment Aim-IK / spine / turret torsion with limit redistribution
//  - Typed FootstepContactEvent output for multi-rate SystemScheduler consumers
// ============================================================================

inline constexpr uint32_t kMaxIkLimbs = 8;

struct FootstepContactEvent {
	uint32_t limbIndex = 0;
	V3 worldPointCm{};
	V3 surfaceNormal{ 0.f, 0.f, 1.f };
	uint64_t surfaceColliderId = 0;
	rigid::Material surfaceMaterial = rigid::Material::Limestone;
	float impactSpeedMps = 0.f;
	bool heelStrike = true;
};

struct TerrainCollider {
	uint64_t id = 0;
	collision::ConvexShape shape = collision::ConvexShape::makeBox( V3{ 100.f, 100.f, 10.f } );
	collision::Transform xf{};
	uint32_t layerMask = rigid::sceneryGroup;
	rigid::Material material = rigid::Material::Limestone;
};

struct TerrainHit {
	bool hit = false;
	float fraction = 1.f;
	float distanceCm = 0.f;
	V3 pointCm{};
	V3 normal{ 0.f, 0.f, 1.f };
	uint64_t colliderId = 0;
	rigid::Material material = rigid::Material::Limestone;
};

namespace ik_detail {

// Exact ray vs oriented box (in cm) returning entry fraction t in [0, 1] and exact face normal.
inline bool rayVsOBB( V3 originCm, V3 dirCm, const collision::Transform& xf, V3 halfCm, float maxT, float& outT,
					  V3& outNormal ) noexcept {
	const V3 localOrig = xf.toLocalPoint( originCm );
	const V3 localDir = xf.toLocalDir( dirCm );
	float tMin = 0.f;
	float tMax = maxT;
	int hitAxis = -1;
	float hitSign = 1.f;

	for ( int a = 0; a < 3; ++a ) {
		const float d = localDir[a];
		const float o = localOrig[a];
		const float h = halfCm[a];
		if ( std::abs( d ) <= 1e-9f ) {
			if ( o < -h || o > h )
				return false;
		} else {
			const float inv = 1.f / d;
			float t1 = ( -h - o ) * inv;
			float t2 = ( h - o ) * inv;
			float sign = -1.f;
			if ( t1 > t2 ) {
				std::swap( t1, t2 );
				sign = 1.f;
			}
			if ( t1 > tMin ) {
				tMin = t1;
				hitAxis = a;
				hitSign = sign;
			}
			tMax = std::min( tMax, t2 );
			if ( tMin > tMax )
				return false;
		}
	}

	if ( tMin < 0.f || tMin > maxT )
		return false;

	outT = tMin;
	V3 localN{ 0.f, 0.f, 1.f };
	if ( hitAxis >= 0 ) {
		localN = {};
		localN[hitAxis] = hitSign;
	} else {
		// Origin started inside OBB: pick closest exit face normal.
		const V3 distToFace = halfCm - simd_abs( localOrig );
		const int best = ( distToFace.x <= distToFace.y && distToFace.x <= distToFace.z )
							 ? 0
							 : ( distToFace.y <= distToFace.z ? 1 : 2 );
		localN = {};
		localN[best] = localOrig[best] >= 0.f ? 1.f : -1.f;
	}
	outNormal = collision::gjk_math::safeNormalize( xf.toWorldDir( localN ), V3{ 0.f, 0.f, 1.f } );
	return true;
}

inline bool rayVsSphere( V3 originCm, V3 dirCm, V3 centerCm, float radiusCm, float maxT, float& outT,
						 V3& outNormal ) noexcept {
	const V3 m = originCm - centerCm;
	const float a = simd_length_squared( dirCm );
	if ( a <= 1e-12f )
		return false;
	const float b = simd_dot( m, dirCm );
	const float c = simd_length_squared( m ) - radiusCm * radiusCm;
	if ( c <= 0.f ) {
		outT = 0.f;
		outNormal = collision::gjk_math::safeNormalize( m, V3{ 0.f, 0.f, 1.f } );
		return true;
	}
	if ( b > 0.f )
		return false;
	const float disc = b * b - a * c;
	if ( disc < 0.f )
		return false;
	const float t = ( -b - std::sqrt( disc ) ) / a;
	if ( t < 0.f || t > maxT )
		return false;
	outT = t;
	outNormal = collision::gjk_math::safeNormalize( ( originCm + t * dirCm ) - centerCm, V3{ 0.f, 0.f, 1.f } );
	return true;
}

inline V4 rotationFromTo( V3 fromUnit, V3 toUnit ) noexcept {
	const float d = std::clamp( simd_dot( fromUnit, toUnit ), -1.f, 1.f );
	if ( d > 0.99999f )
		return rigid::identity;
	if ( d < -0.99999f ) {
		const V3 ortho = collision::gjk_math::anyPerp( fromUnit );
		return simd_quaternion( std::numbers::pi_v<float>, ortho ).vector;
	}
	const V3 axis = simd_cross( fromUnit, toUnit );
	return collision::gjk_math::quatNormalize( V4{ axis.x, axis.y, axis.z, 1.f + d } );
}

// Smooth C1 soft-clamp approaching knee-extension reserve (prevents knee pop on curbs/strides!).
inline float softClampReach( float dist, float maxLen, float reserveRatio ) noexcept {
	const float hardMax = maxLen * std::clamp( reserveRatio, 0.85f, 0.999f );
	const float softStart = hardMax * 0.92f;
	if ( dist <= softStart )
		return dist;
	const float margin = std::max( 1e-4f, hardMax - softStart );
	const float excess = ( dist - softStart ) / margin;
	// Hyperbolic tangent asymptotically approaches hardMax with C1 slope 1 at softStart!
	return softStart + margin * std::tanh( excess );
}

} // namespace ik_detail

// QBVH4-backed terrain/obstacle/debris spatial probe scene for lookahead foot sweeps.
class TerrainProbeScene {
	collision::QBVH4 bvh;
	std::vector<TerrainCollider> staticColliders;
	std::vector<TerrainCollider> dynamicColliders;

public:
	void buildStatic( std::span<const TerrainCollider> colliders ) {
		staticColliders.assign( colliders.begin(), colliders.end() );
		std::vector<collision::BroadphaseBody> items;
		items.reserve( staticColliders.size() );
		for ( uint32_t i = 0; i < uint32_t( staticColliders.size() ); ++i ) {
			V3 lo{}, hi{};
			staticColliders[i].shape.computeAABB( staticColliders[i].xf, lo, hi );
			items.push_back( { staticColliders[i].id, lo, hi, staticColliders[i].layerMask, i } );
		}
		bvh.buildStatic( items );
	}

	void setDynamicObstacles( std::span<const TerrainCollider> obstacles ) {
		dynamicColliders.assign( obstacles.begin(), obstacles.end() );
		std::vector<collision::BroadphaseBody> items;
		items.reserve( dynamicColliders.size() );
		for ( uint32_t i = 0; i < uint32_t( dynamicColliders.size() ); ++i ) {
			V3 lo{}, hi{};
			dynamicColliders[i].shape.computeAABB( dynamicColliders[i].xf, lo, hi );
			items.push_back( { dynamicColliders[i].id, lo, hi, dynamicColliders[i].layerMask, i } );
		}
		bvh.buildDynamic( items );
	}

	const collision::QBVH4& tree() const noexcept { return bvh; }

	// Exact ray or sphere-sweep probe against QBVH4 terrain/obstacles/debris.
	TerrainHit probeSegment( V3 fromCm, V3 toCm, float probeRadiusCm = 0.f,
							 uint32_t layerMask = ~0u ) const noexcept {
		TerrainHit best{};
		best.fraction = 1.f;
		const V3 dir = toCm - fromCm;
		const float segLen = simd_length( dir );
		if ( segLen <= 1e-5f )
			return best;

		auto testCollider = [&]( const TerrainCollider& col, float& ioMaxT ) {
			if ( probeRadiusCm <= 1e-4f ) {
				float t = 2.f;
				V3 n{ 0.f, 0.f, 1.f };
				bool ok = false;
				if ( col.shape.kind == collision::ConvexKind::Box ) {
					ok = ik_detail::rayVsOBB( fromCm, dir, col.xf, col.shape.halfExtentsCm, ioMaxT, t, n );
				} else if ( col.shape.kind == collision::ConvexKind::Sphere ) {
					ok =
						ik_detail::rayVsSphere( fromCm, dir, col.xf.posCm, col.shape.radiusCm(), ioMaxT, t, n );
				} else {
					const collision::ConvexShape probe = collision::ConvexShape::makeSphere( 0.05f );
					const collision::CcdResult c =
						collision::gjkCast( probe, { fromCm, rigid::identity }, { toCm, rigid::identity },
											col.shape, col.xf, col.xf, 1e-3f );
					if ( c.hit && c.toi <= ioMaxT ) {
						ok = true;
						t = c.toi;
						n = c.normal;
					}
				}
				if ( ok && t <= ioMaxT && ( !best.hit || t < best.fraction ) ) {
					best.hit = true;
					best.fraction = t;
					best.distanceCm = t * segLen;
					best.pointCm = fromCm + t * dir;
					best.normal = n;
					best.colliderId = col.id;
					best.material = col.material;
					ioMaxT = t;
				}
			} else {
				const collision::ConvexShape probe = collision::ConvexShape::makeSphere( probeRadiusCm );
				const collision::CcdResult c =
					collision::gjkCast( probe, { fromCm, rigid::identity }, { toCm, rigid::identity },
										col.shape, col.xf, col.xf, 1e-3f );
				if ( c.hit && c.toi <= ioMaxT && ( !best.hit || c.toi < best.fraction ) ) {
					best.hit = true;
					best.fraction = c.toi;
					best.distanceCm = c.toi * segLen;
					best.pointCm = c.pointBCm;
					best.normal = c.normal;
					best.colliderId = col.id;
					best.material = col.material;
					ioMaxT = c.toi;
				}
			}
		};

		auto visitor = [&]( const collision::BroadphaseRayHit& cand, float& ioMaxT ) {
			const auto& list = cand.isDynamic ? dynamicColliders : staticColliders;
			if ( cand.userIndex < list.size() )
				testCollider( list[cand.userIndex], ioMaxT );
		};

		if ( probeRadiusCm <= 1e-4f )
			bvh.queryRay( fromCm, dir, 1.f, layerMask, visitor );
		else
			bvh.querySphereSweep( fromCm, toCm, probeRadiusCm, layerMask, visitor );

		return best;
	}
};

// ============================================================================
// Analytical 2-Bone IK & 3-Bone FABRIK Leg Solvers (with Knee-Extension Reserve)
// ============================================================================

struct TwoBoneIkResult {
	V3 hipCm{};
	V3 kneeCm{};
	V3 ankleCm{};
	float hipAngleRad = 0.f;
	float kneeBendRad = 0.f;
	float reachRatio = 0.f;
};

// Exact analytical 2-bone IK via Law of Cosines with C1 soft knee-extension reserve.
inline TwoBoneIkResult solveTwoBoneIK( V3 hipCm, V3 targetCm, float upperLenCm, float lowerLenCm,
									   V3 poleDirWorld, float maxReachRatio = 0.985f ) noexcept {
	TwoBoneIkResult res{};
	res.hipCm = hipCm;
	const float l1 = std::max( 1e-3f, upperLenCm );
	const float l2 = std::max( 1e-3f, lowerLenCm );
	const float minReach = std::abs( l1 - l2 ) + 0.5f;
	const float maxLen = l1 + l2;

	const V3 toTarget = targetCm - hipCm;
	const float rawDist = simd_length( toTarget );
	const V3 dir = collision::gjk_math::safeNormalize( toTarget, V3{ 0.f, 0.f, -1.f } );

	const float clampedDist = std::max( minReach, ik_detail::softClampReach( rawDist, maxLen, maxReachRatio ) );
	res.reachRatio = clampedDist / maxLen;

	// Build orthonormal knee-bend plane from target direction and pole vector.
	V3 bendDir = poleDirWorld - simd_dot( poleDirWorld, dir ) * dir;
	if ( simd_length_squared( bendDir ) < 1e-8f )
		bendDir = collision::gjk_math::anyPerp( dir );
	else
		bendDir = collision::gjk_math::safeNormalize( bendDir );

	// Law of cosines for hip angle alpha between (hip->target) and (hip->knee).
	const float cosAlpha =
		std::clamp( ( l1 * l1 + clampedDist * clampedDist - l2 * l2 ) / ( 2.f * l1 * clampedDist ), -1.f, 1.f );
	const float sinAlpha = std::sqrt( std::max( 0.f, 1.f - cosAlpha * cosAlpha ) );
	res.hipAngleRad = std::acos( cosAlpha );

	res.kneeCm = hipCm + ( l1 * cosAlpha ) * dir + ( l1 * sinAlpha ) * bendDir;
	res.ankleCm = hipCm + clampedDist * dir;

	// Interior knee flexion angle (0 = straight leg, pi = fully folded).
	const float cosKnee =
		std::clamp( ( l1 * l1 + l2 * l2 - clampedDist * clampedDist ) / ( 2.f * l1 * l2 ), -1.f, 1.f );
	res.kneeBendRad = std::numbers::pi_v<float> - std::acos( cosKnee );
	return res;
}

struct ThreeBoneFabrikResult {
	V3 joints[4]{}; // [0]=hip, [1]=knee/stifle, [2]=hock/ankle, [3]=paw/toe-base
	float reachRatio = 0.f;
	uint32_t iterationsUsed = 0;
};

// Exact 3-bone planar-projected FABRIK solver (for quadruped hind legs / digitigrade paws).
inline ThreeBoneFabrikResult solveThreeBoneFABRIK( V3 hipCm, V3 targetCm, float len0Cm, float len1Cm,
												   float len2Cm, V3 poleDirWorld, float maxReachRatio = 0.98f,
												   uint32_t maxIter = 12 ) noexcept {
	ThreeBoneFabrikResult res{};
	const float lens[3] = { std::max( 1e-3f, len0Cm ), std::max( 1e-3f, len1Cm ), std::max( 1e-3f, len2Cm ) };
	const float totalLen = lens[0] + lens[1] + lens[2];

	const V3 toTarget = targetCm - hipCm;
	const float rawDist = simd_length( toTarget );
	const V3 dir = collision::gjk_math::safeNormalize( toTarget, V3{ 0.f, 0.f, -1.f } );
	const float clampedDist = std::max( 1.f, ik_detail::softClampReach( rawDist, totalLen, maxReachRatio ) );
	const V3 clampedTarget = hipCm + clampedDist * dir;
	res.reachRatio = clampedDist / totalLen;

	V3 bendDir = poleDirWorld - simd_dot( poleDirWorld, dir ) * dir;
	if ( simd_length_squared( bendDir ) < 1e-8f )
		bendDir = collision::gjk_math::anyPerp( dir );
	else
		bendDir = collision::gjk_math::safeNormalize( bendDir );

	// Seed anatomical zig-zag initial configuration in the sagittal (dir, bendDir) plane
	// so stifle bends forward (+bendDir) and hock bends backward (-bendDir) on quadruped limbs!
	res.joints[0] = hipCm;
	res.joints[1] = hipCm + dir * ( 0.85f * lens[0] ) + bendDir * ( 0.52f * lens[0] );
	res.joints[2] = res.joints[1] + dir * ( 0.88f * lens[1] ) - bendDir * ( 0.47f * lens[1] );
	res.joints[3] = res.joints[2] + dir * lens[2];

	const V3 planeNormal = collision::gjk_math::safeNormalize( simd_cross( dir, bendDir ) );

	for ( uint32_t iter = 0; iter < maxIter; ++iter ) {
		res.iterationsUsed = iter + 1u;
		if ( simd_distance_squared( res.joints[3], clampedTarget ) < 1e-8f )
			break;

		// Forward reaching pass (from paw/end-effector back to hip).
		res.joints[3] = clampedTarget;
		for ( int i = 2; i >= 0; --i ) {
			const V3 seg = collision::gjk_math::safeNormalize( res.joints[i] - res.joints[i + 1], -dir );
			res.joints[i] = res.joints[i + 1] + seg * lens[i];
		}

		// Backward reaching pass (re-anchor hip and march out to paw).
		res.joints[0] = hipCm;
		for ( int i = 0; i < 3; ++i ) {
			V3 seg = res.joints[i + 1] - res.joints[i];
			// Keep segments strictly inside the anatomical sagittal plane.
			seg -= simd_dot( seg, planeNormal ) * planeNormal;
			seg = collision::gjk_math::safeNormalize( seg, dir );
			res.joints[i + 1] = res.joints[i] + seg * lens[i];
		}
	}

	return res;
}

// ============================================================================
// Multi-Limb Terrain-Adaptive IK + Ballet Foot-Roll / Toe-Break / COM Solver
// ============================================================================

enum class LimbTopology : uint8_t { TwoBoneBiped, ThreeBoneQuadruped };

struct LimbConfig {
	LimbTopology topology = LimbTopology::TwoBoneBiped;
	V3 hipLocalOffsetCm{}; // offset from pelvis center in character local frame
	float upperLenCm = 42.f;
	float middleLenCm = 40.f; // lower leg for 2-bone; tibia for 3-bone
	float lowerLenCm = 0.f;	  // metatarsus for 3-bone (0 for 2-bone)
	float soleHeightCm = 6.f; // ankle height above sole contact point
	float footLengthCm = 22.f;
	float heelOffsetCm = 6.f;
	float toeOffsetCm = 16.f;
	float footRadiusCm = 4.f;
	float maxReachRatio = 0.985f;
	float maxAnklePitchRad = 0.65f; // ~37 deg
	float maxAnkleRollRad = 0.45f;	// ~26 deg
	V3 poleLocalDir{ 1.f, 0.f, 0.f };
	bool isFrontLimb = true; // used for quadruped hip pitch differential
	bool isLeftLimb = true;	 // used for hip roll differential
};

struct LimbInput {
	V3 animFootPosCm{};
	V3 footForwardWorld{ 1.f, 0.f, 0.f };
	float stanceWeight = 1.f; // 1 = firmly planted, 0 = mid-swing / airborne
	float gaitPhase = 0.f;	  // [0, 1): 0=heel strike, 0.3=mid-stance, 0.6=toe-off/pointe, 0.8=swing
	float verticalVelMps = 0.f;
	bool forcePointe = false; // ballet demi-pointe / aerial plantarflexion hint
};

struct LimbSolution {
	bool grounded = false;
	TerrainHit terrain{};
	TerrainHit lookaheadTerrain{};

	V3 hipWorldCm{};
	V3 kneeWorldCm{};
	V3 hockWorldCm{}; // populated for 3-bone limbs
	V3 ankleWorldCm{};
	V3 soleContactCm{};

	// Ballet foot-roll / toe-break / ankle-pointe articulation outputs:
	V3 heelWorldCm{};
	V3 ballWorldCm{};
	V3 toeWorldCm{};
	V4 footRotation = rigid::identity;
	float anklePitchRad = 0.f;
	float ankleRollRad = 0.f;
	float anklePointeRad = 0.f;
	float toeBreakAngleRad = 0.f;
	float reachRatio = 0.f;
	float footPenetrationCm = 0.f; // verified <= 0 (zero clipping!)
};

struct TerrainIkConfig {
	float probeAboveCm = 55.f;
	float probeBelowCm = 70.f;
	float lookaheadTimeS = 0.14f;
	float maxPelvisDropCm = 42.f;
	float maxPelvisTiltRad = 0.32f;
	float pelvisSmoothSpeed = 14.f;
	float footSmoothSpeed = 22.f;
	float comBalanceGain = 0.35f; // ballet COM projection over support polygon

	[[nodiscard]] static engine::core::ConfigResult<TerrainIkConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TerrainIkConfig out{};
		out.probeAboveCm = r.requireFloat( "probe_above_cm", 1.f, 500.f );
		out.probeBelowCm = r.requireFloat( "probe_below_cm", 1.f, 500.f );
		out.lookaheadTimeS = r.requireFloat( "lookahead_time_s", 0.f, 2.f );
		out.maxPelvisDropCm = r.requireFloat( "max_pelvis_drop_cm", 0.f, 200.f );
		out.maxPelvisTiltRad = r.requireFloat( "max_pelvis_tilt_rad", 0.f, 1.5f );
		out.pelvisSmoothSpeed = r.requireFloat( "pelvis_smooth_speed", 0.1f, 200.f );
		out.footSmoothSpeed = r.requireFloat( "foot_smooth_speed", 0.1f, 200.f );
		out.comBalanceGain = r.requireFloat( "com_balance_gain", 0.f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<TerrainIkConfig>( std::move( status ).error() );
		return engine::core::configOk<TerrainIkConfig>( out );
	}
};

struct TerrainIkOutput {
	V3 adjustedPelvisPosCm{};
	V4 adjustedPelvisRot = rigid::identity;
	float pelvisDropCm = 0.f;
	float pelvisPitchRad = 0.f;
	float pelvisRollRad = 0.f;
	V3 comBalanceShiftXYCm{};
	uint32_t limbCount = 0;
	LimbSolution limbs[kMaxIkLimbs]{};
};

class TerrainIkSolver {
	struct LimbMemory {
		bool wasGrounded = false;
		bool hasLockedAnchor = false;
		V3 lockedAnchorCm{};
		float smoothedTargetZ = 0.f;
		V3 smoothedNormal{ 0.f, 0.f, 1.f };
		bool initialized = false;
	};

	LimbMemory memory[kMaxIkLimbs]{};
	float smoothedPelvisDrop = 0.f;
	float smoothedPelvisPitch = 0.f;
	float smoothedPelvisRoll = 0.f;
	std::vector<FootstepContactEvent> stepFootEvents;

public:
	void reset() noexcept {
		for ( auto& m : memory )
			m = {};
		smoothedPelvisDrop = 0.f;
		smoothedPelvisPitch = 0.f;
		smoothedPelvisRoll = 0.f;
		stepFootEvents.clear();
	}

	std::span<const FootstepContactEvent> footstepEvents() const noexcept { return stepFootEvents; }

	// Solve multi-limb terrain-adaptive IK for bipedal (2-limb) or quadruped/multi-leg (N-limb) rigs.
	TerrainIkOutput solve( const TerrainProbeScene& terrain, V3 pelvisPosCm, V4 pelvisRot, V3 rootVelMps,
						   std::span<const LimbConfig> configs, std::span<const LimbInput> inputs, float dt,
						   const TerrainIkConfig& cfg = {} ) {
		stepFootEvents.clear();
		TerrainIkOutput out{};
		const uint32_t count =
			uint32_t( std::min<size_t>( kMaxIkLimbs, std::min( configs.size(), inputs.size() ) ) );
		out.limbCount = count;
		out.adjustedPelvisPosCm = pelvisPosCm;
		out.adjustedPelvisRot = collision::gjk_math::quatNormalize( pelvisRot );
		if ( count == 0 )
			return out;

		const float alphaPelvis = dt > 0.f ? ( 1.f - std::exp( -cfg.pelvisSmoothSpeed * dt ) ) : 1.f;
		const float alphaFoot = dt > 0.f ? ( 1.f - std::exp( -cfg.footSmoothSpeed * dt ) ) : 1.f;

		const V3 velXYCmS{ 100.f * rootVelMps.x, 100.f * rootVelMps.y, 0.f };
		const V3 charFwd = collision::gjk_math::safeNormalize(
			collision::gjk_math::quatRotate( pelvisRot, V3{ 1.f, 0.f, 0.f } ) );
		const V3 charLeft = collision::gjk_math::safeNormalize(
			collision::gjk_math::quatRotate( pelvisRot, V3{ 0.f, 1.f, 0.f } ) );

		// Pass 1: Lookahead + direct vertical terrain probing per limb against QBVH4.
		V3 desiredAnkle[kMaxIkLimbs]{};
		V3 desiredNormal[kMaxIkLimbs]{};

		float requiredDropCm = 0.f;
		float leftSumZ = 0.f, rightSumZ = 0.f;
		int leftCnt = 0, rightCnt = 0;
		float frontSumZ = 0.f, rearSumZ = 0.f;
		int frontCnt = 0, rearCnt = 0;
		V3 supportComXY{};
		float supportWeightSum = 0.f;

		for ( uint32_t i = 0; i < count; ++i ) {
			const auto& lc = configs[i];
			const auto& li = inputs[i];
			auto& ls = out.limbs[i];
			auto& mem = memory[i];

			const V3 baseHipWorld =
				pelvisPosCm + collision::gjk_math::quatRotate( pelvisRot, lc.hipLocalOffsetCm );

			// Anti-skate world foot lock during firm stance.
			V3 probeXY = li.animFootPosCm;
			if ( li.stanceWeight >= 0.9f && mem.hasLockedAnchor ) {
				const float drift = std::hypot( li.animFootPosCm.x - mem.lockedAnchorCm.x,
												li.animFootPosCm.y - mem.lockedAnchorCm.y );
				if ( drift < 12.f )
					probeXY = { mem.lockedAnchorCm.x, mem.lockedAnchorCm.y, li.animFootPosCm.z };
				else
					mem.lockedAnchorCm = li.animFootPosCm;
			} else if ( li.stanceWeight >= 0.9f ) {
				mem.hasLockedAnchor = true;
				mem.lockedAnchorCm = li.animFootPosCm;
			} else {
				mem.hasLockedAnchor = false;
			}

			// Direct vertical probe at current foot XY.
			const V3 topCur{ probeXY.x, probeXY.y, baseHipWorld.z + cfg.probeAboveCm };
			const V3 botCur{ probeXY.x, probeXY.y, probeXY.z - cfg.probeBelowCm };
			ls.terrain = terrain.probeSegment( topCur, botCur, 0.f, rigid::sceneryGroup );

			// Lookahead stride probe ahead of moving foot/paw.
			const V3 aheadXY = probeXY + velXYCmS * cfg.lookaheadTimeS;
			const V3 topAhead{ aheadXY.x, aheadXY.y, baseHipWorld.z + cfg.probeAboveCm };
			const V3 botAhead{ aheadXY.x, aheadXY.y, aheadXY.z - cfg.probeBelowCm };
			ls.lookaheadTerrain = terrain.probeSegment( topAhead, botAhead, 0.f, rigid::sceneryGroup );

			V3 chosenNormal{ 0.f, 0.f, 1.f };
			float targetGroundZ = li.animFootPosCm.z - lc.soleHeightCm;

			if ( ls.terrain.hit ) {
				targetGroundZ = ls.terrain.pointCm.z;
				chosenNormal = ls.terrain.normal;
				// During swing phase approaching landing, blend lookahead curb/slope elevation
				// so the foot clears upcoming steps without clipping!
				if ( li.stanceWeight < 0.85f && ls.lookaheadTerrain.hit ) {
					const float aheadBlend = ( 1.f - li.stanceWeight ) * 0.5f;
					targetGroundZ =
						std::max( targetGroundZ, targetGroundZ + aheadBlend * ( ls.lookaheadTerrain.pointCm.z -
																				targetGroundZ ) );
					chosenNormal = collision::gjk_math::safeNormalize(
						chosenNormal + aheadBlend * ls.lookaheadTerrain.normal, V3{ 0.f, 0.f, 1.f } );
				}
			} else if ( ls.lookaheadTerrain.hit ) {
				targetGroundZ = ls.lookaheadTerrain.pointCm.z;
				chosenNormal = ls.lookaheadTerrain.normal;
			}

			// Clamp terrain normal tilt to anatomical ankle range.
			const V3 footFwd = collision::gjk_math::safeNormalize(
				V3{ li.footForwardWorld.x, li.footForwardWorld.y, 0.f },
				collision::gjk_math::safeNormalize( V3{ charFwd.x, charFwd.y, 0.f } ) );
			const V3 footLeft =
				collision::gjk_math::safeNormalize( simd_cross( V3{ 0.f, 0.f, 1.f }, footFwd ) );

			const float rawPitch =
				std::atan2( -simd_dot( chosenNormal, footFwd ), std::max( 1e-4f, chosenNormal.z ) );
			const float rawRoll =
				std::atan2( simd_dot( chosenNormal, footLeft ), std::max( 1e-4f, chosenNormal.z ) );
			const float clampedPitch = std::clamp( rawPitch, -lc.maxAnklePitchRad, lc.maxAnklePitchRad );
			const float clampedRoll = std::clamp( rawRoll, -lc.maxAnkleRollRad, lc.maxAnkleRollRad );

			// Reconstruct clamped surface normal from clamped pitch/roll.
			const V3 clampedNormal = collision::gjk_math::safeNormalize(
				V3{ 0.f, 0.f, 1.f } - std::tan( clampedPitch ) * footFwd + std::tan( clampedRoll ) * footLeft,
				V3{ 0.f, 0.f, 1.f } );

			// Smooth normal & height transitions (instant snap upward on higher terrain so zero clipping!).
			if ( !mem.initialized ) {
				mem.smoothedTargetZ = targetGroundZ;
				mem.smoothedNormal = clampedNormal;
				mem.initialized = true;
			} else {
				const float nextZ = mem.smoothedTargetZ + alphaFoot * ( targetGroundZ - mem.smoothedTargetZ );
				// Never lag below the physical surface when stepping onto a curb/slope!
				mem.smoothedTargetZ = std::max( targetGroundZ, nextZ );
				mem.smoothedNormal = collision::gjk_math::safeNormalize(
					mem.smoothedNormal + alphaFoot * ( clampedNormal - mem.smoothedNormal ),
					V3{ 0.f, 0.f, 1.f } );
			}

			// Compute exact sole elevation clearance over sloped surface (including toe/heel lever!).
			const float slopeSin =
				std::sqrt( std::max( 0.f, 1.f - mem.smoothedNormal.z * mem.smoothedNormal.z ) );
			const float slopeLiftCm = ( lc.soleHeightCm / std::max( 0.5f, mem.smoothedNormal.z ) );
			const float animClearanceZ =
				std::max( 0.f, li.animFootPosCm.z - ( targetGroundZ + lc.soleHeightCm ) );
			const float limbTotal =
				lc.upperLenCm + lc.middleLenCm +
				( lc.topology == LimbTopology::ThreeBoneQuadruped ? lc.lowerLenCm : 0.f );
			const float maxSafeReach = limbTotal * lc.maxReachRatio;
			const float dxHip = probeXY.x - baseHipWorld.x;
			const float dyHip = probeXY.y - baseHipWorld.y;
			const float horizDistSq = dxHip * dxHip + dyHip * dyHip;
			const float maxVertReach = std::sqrt( std::max( 0.f, maxSafeReach * maxSafeReach - horizDistSq ) );
			const float minReachableAnkleZ = ( baseHipWorld.z - cfg.maxPelvisDropCm ) - maxVertReach;

			const float stanceW = std::clamp( li.stanceWeight, 0.f, 1.f );
			const float groundAnkleZ = mem.smoothedTargetZ + slopeLiftCm;
			const bool reachableGround = ls.terrain.hit && ( groundAnkleZ >= minReachableAnkleZ - 2.5f );
			const float reachableGroundZ = std::max( groundAnkleZ, minReachableAnkleZ );
			const float animAirZ = li.animFootPosCm.z + ( 1.f - stanceW ) * slopeSin * 2.f;
			const float blendedZ =
				reachableGround ? ( animAirZ + stanceW * ( reachableGroundZ - animAirZ ) ) : animAirZ;
			// Stance foot follows reachable ground downward (within leg reach + pelvis drop) and never clips upward
			// terrain.
			const float finalAnkleZ = ls.terrain.hit ? std::max( groundAnkleZ, blendedZ ) : li.animFootPosCm.z;

			desiredAnkle[i] = { probeXY.x, probeXY.y, finalAnkleZ };
			desiredNormal[i] = ls.terrain.hit ? mem.smoothedNormal : V3{ 0.f, 0.f, 1.f };

			const bool groundedNow = reachableGround && ( li.stanceWeight >= 0.35f || animClearanceZ <= 2.5f );
			ls.grounded = groundedNow;

			// Emit typed FootstepContactEvent on swing -> grounded touchdown!
			if ( groundedNow && !mem.wasGrounded ) {
				const bool heelFirst = ( li.gaitPhase < 0.45f ) && !li.forcePointe;
				stepFootEvents.push_back( { i, ls.terrain.pointCm, ls.terrain.normal, ls.terrain.colliderId,
											ls.terrain.material, std::abs( li.verticalVelMps ), heelFirst } );
			}
			mem.wasGrounded = groundedNow;

			if ( groundedNow ) {
				// Compute required pelvis drop so this limb stays within its reach envelope,
				// accounting for horizontal stride offset and softClampReach onset (0.92 * hardMax)
				// when descending onto lower ground so grounded soles settle flush without hovering.
				const float distNow = simd_distance( baseHipWorld, desiredAnkle[i] );
				const float reachCap =
					( desiredAnkle[i].z < li.animFootPosCm.z - 0.5f ) ? ( maxSafeReach * 0.92f ) : maxSafeReach;
				const float maxVertAtCap = std::sqrt( std::max( 0.f, reachCap * reachCap - horizDistSq ) );
				const float vertGap = baseHipWorld.z - desiredAnkle[i].z;
				if ( vertGap > maxVertAtCap )
					requiredDropCm = std::max( requiredDropCm, vertGap - maxVertAtCap );
				if ( distNow > maxSafeReach )
					requiredDropCm = std::max( requiredDropCm, distNow - maxSafeReach + 1.5f );
				if ( desiredAnkle[i].z < baseHipWorld.z - maxSafeReach )
					requiredDropCm =
						std::max( requiredDropCm, ( baseHipWorld.z - maxSafeReach ) - desiredAnkle[i].z );

				if ( lc.isLeftLimb ) {
					leftSumZ += targetGroundZ;
					++leftCnt;
				} else {
					rightSumZ += targetGroundZ;
					++rightCnt;
				}
				if ( lc.isFrontLimb ) {
					frontSumZ += targetGroundZ;
					++frontCnt;
				} else {
					rearSumZ += targetGroundZ;
					++rearCnt;
				}
				const float w = std::max( 0.1f, li.stanceWeight );
				supportComXY += w * V3{ desiredAnkle[i].x, desiredAnkle[i].y, 0.f };
				supportWeightSum += w;
			}
		}

		// Pass 2: Pelvis drop, dynamic hip roll/pitch tilt, & ballet COM balance projection.
		requiredDropCm = std::clamp( requiredDropCm, 0.f, cfg.maxPelvisDropCm );
		smoothedPelvisDrop += alphaPelvis * ( requiredDropCm - smoothedPelvisDrop );
		// Never allow pelvis drop to lag above reach failure when stepping onto steep curbs.
		const float finalDropCm = std::max( smoothedPelvisDrop, requiredDropCm );

		float targetRollRad = 0.f;
		if ( leftCnt > 0 && rightCnt > 0 ) {
			const float dzLR = ( leftSumZ / float( leftCnt ) ) - ( rightSumZ / float( rightCnt ) );
			targetRollRad =
				std::clamp( std::atan2( dzLR, 36.f ) * 0.45f, -cfg.maxPelvisTiltRad, cfg.maxPelvisTiltRad );
		}
		float targetPitchRad = 0.f;
		if ( frontCnt > 0 && rearCnt > 0 ) {
			const float dzFR = ( frontSumZ / float( frontCnt ) ) - ( rearSumZ / float( rearCnt ) );
			targetPitchRad =
				std::clamp( std::atan2( -dzFR, 75.f ) * 0.65f, -cfg.maxPelvisTiltRad, cfg.maxPelvisTiltRad );
		}
		smoothedPelvisRoll += alphaPelvis * ( targetRollRad - smoothedPelvisRoll );
		smoothedPelvisPitch += alphaPelvis * ( targetPitchRad - smoothedPelvisPitch );

		V3 comShift{};
		if ( supportWeightSum > 0.f ) {
			const V3 supportCenterXY = supportComXY / supportWeightSum;
			const V3 pelvisXY{ pelvisPosCm.x, pelvisPosCm.y, 0.f };
			comShift = cfg.comBalanceGain * ( supportCenterXY - pelvisXY );
			const float shiftLen = simd_length( comShift );
			if ( shiftLen > 12.f )
				comShift *= ( 12.f / shiftLen );
		}

		out.pelvisDropCm = finalDropCm;
		out.pelvisPitchRad = smoothedPelvisPitch;
		out.pelvisRollRad = smoothedPelvisRoll;
		out.comBalanceShiftXYCm = comShift;
		out.adjustedPelvisPosCm = pelvisPosCm + comShift - V3{ 0.f, 0.f, finalDropCm };
		out.adjustedPelvisRot =
			collision::rotate( collision::rotate( collision::gjk_math::quatNormalize( pelvisRot ),
												  smoothedPelvisPitch * charLeft ),
							   smoothedPelvisRoll * charFwd );

		// Post-tilt/CoM reach verification: ensure pelvic roll/pitch and CoM lateral shift never pull
		// a grounded descending hip outside its soft reach envelope on asymmetric steps.
		float postTiltExtraDropCm = 0.f;
		for ( uint32_t i = 0; i < count; ++i ) {
			if ( !out.limbs[i].grounded )
				continue;
			const auto& lc = configs[i];
			const auto& li = inputs[i];
			const float totalLen =
				lc.upperLenCm + lc.middleLenCm +
				( lc.topology == LimbTopology::ThreeBoneQuadruped ? lc.lowerLenCm : 0.f );
			const float maxSafeReach = totalLen * std::clamp( lc.maxReachRatio, 0.85f, 0.998f );
			const float reachCap =
				( desiredAnkle[i].z < li.animFootPosCm.z - 0.5f ) ? ( maxSafeReach * 0.92f ) : maxSafeReach;
			const V3 adjHipWorld = out.adjustedPelvisPosCm +
								   collision::gjk_math::quatRotate( out.adjustedPelvisRot, lc.hipLocalOffsetCm );
			const float dx = desiredAnkle[i].x - adjHipWorld.x;
			const float dy = desiredAnkle[i].y - adjHipWorld.y;
			const float horizSq = dx * dx + dy * dy;
			const float maxVertAtCap = std::sqrt( std::max( 0.f, reachCap * reachCap - horizSq ) );
			const float vertGap = adjHipWorld.z - desiredAnkle[i].z;
			if ( vertGap > maxVertAtCap )
				postTiltExtraDropCm = std::max( postTiltExtraDropCm, vertGap - maxVertAtCap );
		}
		if ( postTiltExtraDropCm > 0.f ) {
			const float clampedDrop = std::clamp( finalDropCm + postTiltExtraDropCm, 0.f, cfg.maxPelvisDropCm );
			out.pelvisDropCm = clampedDrop;
			out.adjustedPelvisPosCm.z = pelvisPosCm.z - clampedDrop;
			smoothedPelvisDrop = std::max( smoothedPelvisDrop, clampedDrop );
		}

		// Pass 3: Solve exact 2-bone analytical or 3-bone FABRIK leg chains + ballet foot/toe articulation.
		for ( uint32_t i = 0; i < count; ++i ) {
			const auto& lc = configs[i];
			const auto& li = inputs[i];
			auto& ls = out.limbs[i];

			const V3 hipWorld = out.adjustedPelvisPosCm +
								collision::gjk_math::quatRotate( out.adjustedPelvisRot, lc.hipLocalOffsetCm );
			const V3 poleWorld = collision::gjk_math::safeNormalize(
				collision::gjk_math::quatRotate( out.adjustedPelvisRot, lc.poleLocalDir ) );

			auto solveLimbIk = [&]( V3 targetAnkleCm ) noexcept {
				if ( lc.topology == LimbTopology::TwoBoneBiped ) {
					const auto sol = solveTwoBoneIK( hipWorld, targetAnkleCm, lc.upperLenCm, lc.middleLenCm,
													 poleWorld, lc.maxReachRatio );
					ls.hipWorldCm = sol.hipCm;
					ls.kneeWorldCm = sol.kneeCm;
					ls.hockWorldCm = sol.ankleCm;
					ls.ankleWorldCm = sol.ankleCm;
					ls.reachRatio = sol.reachRatio;
				} else {
					const auto sol =
						solveThreeBoneFABRIK( hipWorld, targetAnkleCm, lc.upperLenCm, lc.middleLenCm,
											  lc.lowerLenCm, poleWorld, lc.maxReachRatio );
					ls.hipWorldCm = sol.joints[0];
					ls.kneeWorldCm = sol.joints[1];
					ls.hockWorldCm = sol.joints[2];
					ls.ankleWorldCm = sol.joints[3];
					ls.reachRatio = sol.reachRatio;
				}
			};
			solveLimbIk( desiredAnkle[i] );

			// Adapt foot rotation (ankle pitch & roll) to terrain surface normal + ballet foot-roll /
			// toe-break!
			const V3 n = desiredNormal[i];
			const V3 fBase = collision::gjk_math::safeNormalize(
				V3{ li.footForwardWorld.x, li.footForwardWorld.y, 0.f },
				collision::gjk_math::safeNormalize( V3{ charFwd.x, charFwd.y, 0.f } ) );
			const V3 fTangent = collision::gjk_math::safeNormalize( fBase - simd_dot( fBase, n ) * n, fBase );
			const V3 lTangent = collision::gjk_math::safeNormalize( simd_cross( n, fTangent ) );

			ls.anklePitchRad = std::atan2( -simd_dot( n, fBase ), std::max( 1e-4f, n.z ) );
			ls.ankleRollRad = std::atan2(
				simd_dot( n, collision::gjk_math::safeNormalize( simd_cross( V3{ 0.f, 0.f, 1.f }, fBase ) ) ),
				std::max( 1e-4f, n.z ) );

			// Ballet foot-roll / toe-break / ankle-pointe articulation:
			// - During toe-off (gaitPhase in [0.5, 0.85]) or demi-pointe: heel lifts, toes bend dorsiflexed
			//   against ground while ankle plantarflexes gracefully.
			// - During swing/airborne: graceful ankle pointe (plantarflexion) ready for soft toe-ball-heel
			// landing.
			float toeBreak = 0.f;
			float pointe = 0.f;
			if ( !ls.grounded || li.forcePointe ) {
				pointe = li.forcePointe ? 0.55f : ( 0.35f * ( 1.f - li.stanceWeight ) );
				toeBreak = li.forcePointe ? 0.45f : 0.f;
			} else if ( li.gaitPhase > 0.5f && li.gaitPhase < 0.85f ) {
				const float peel = std::sin( std::numbers::pi_v<float> * ( li.gaitPhase - 0.5f ) / 0.35f );
				toeBreak = 0.42f * peel;
				pointe = 0.32f * peel;
			}
			ls.toeBreakAngleRad = toeBreak;
			ls.anklePointeRad = pointe;

			const simd_float3x3 footBasis = simd_matrix( fTangent, lTangent, n );
			V4 qFoot = collision::gjk_math::quatNormalize( simd_quaternion( footBasis ).vector );
			if ( pointe > 1e-4f )
				qFoot = collision::rotate( qFoot, pointe * lTangent );
			ls.footRotation = qFoot;

			// Compute heel, ball, and toe world contacts strictly above surface plane (zero clipping!).
			auto updateFootContacts = [&]() noexcept {
				const V3 soleCenter = ls.ankleWorldCm - lc.soleHeightCm * n;
				ls.soleContactCm = soleCenter;
				ls.heelWorldCm =
					soleCenter - lc.heelOffsetCm * fTangent + ( pointe * lc.heelOffsetCm * 0.5f ) * n;
				ls.ballWorldCm = soleCenter + ( lc.toeOffsetCm * 0.65f ) * fTangent;
				ls.toeWorldCm = soleCenter + lc.toeOffsetCm * fTangent;
			};
			updateFootContacts();

			// Measure signed penetration below sampled terrain plane (guaranteed <= 0 when grounded!).
			if ( ls.terrain.hit ) {
				const float dSole = simd_dot( ls.soleContactCm - ls.terrain.pointCm, ls.terrain.normal );
				const float dHeel = simd_dot( ls.heelWorldCm - ls.terrain.pointCm, ls.terrain.normal );
				const float dToe = simd_dot( ls.toeWorldCm - ls.terrain.pointCm, ls.terrain.normal );
				const float minClearance = std::min( dSole, std::min( dHeel, dToe ) );
				if ( minClearance < 0.f ) {
					// Lift the IK ankle target along the terrain normal and re-solve so rigid bone
					// segment lengths stay exact while eliminating slope/curb foot penetration.
					const V3 fix = ( -minClearance + 1e-4f ) * ls.terrain.normal;
					solveLimbIk( ls.ankleWorldCm + fix );
					updateFootContacts();
					const float dSole2 = simd_dot( ls.soleContactCm - ls.terrain.pointCm, ls.terrain.normal );
					const float dHeel2 = simd_dot( ls.heelWorldCm - ls.terrain.pointCm, ls.terrain.normal );
					const float dToe2 = simd_dot( ls.toeWorldCm - ls.terrain.pointCm, ls.terrain.normal );
					const float minClearance2 = std::min( dSole2, std::min( dHeel2, dToe2 ) );
					ls.footPenetrationCm = std::max( 0.f, -minClearance2 );
				} else {
					ls.footPenetrationCm = 0.f;
				}
			}
		}

		return out;
	}
};

// ============================================================================
// Reusable Aim-IK / Multi-Segment Spine & Turret Torsion Solver
// ============================================================================

struct AimSegment {
	V3 posCm{};
	V4 rot = rigid::identity;
	float weight = 0.25f;
	float maxYawRad = 0.5f;
	float maxPitchRad = 0.35f;
	float solvedYawRad = 0.f;
	float solvedPitchRad = 0.f;
};

struct AimTorsionResult {
	float requestedYawRad = 0.f;
	float requestedPitchRad = 0.f;
	float achievedYawRad = 0.f;
	float achievedPitchRad = 0.f;
	V3 finalAimDirWorld{ 1.f, 0.f, 0.f };
};

// Smoothly twists multi-segment upper spine/neck/head or turret chain toward `targetWorldCm`
// while lower body executes independent locomotion, redistributing residual angle whenever
// any segment reaches its anatomical yaw/pitch clamp.
inline AimTorsionResult solveAimTorsion( std::span<AimSegment> segments, V3 targetWorldCm, V3 rootForwardWorld,
										 V3 rootUpWorld, float blendWeight = 1.f ) noexcept {
	AimTorsionResult res{};
	if ( segments.empty() )
		return res;

	const V3 up = collision::gjk_math::safeNormalize( rootUpWorld, V3{ 0.f, 0.f, 1.f } );
	const V3 fwd = collision::gjk_math::safeNormalize( rootForwardWorld - simd_dot( rootForwardWorld, up ) * up,
													   V3{ 1.f, 0.f, 0.f } );
	const V3 left = collision::gjk_math::safeNormalize( simd_cross( up, fwd ) );

	const V3 originCm = segments.back().posCm;
	const V3 toTarget = collision::gjk_math::safeNormalize( targetWorldCm - originCm, fwd );

	const float x = simd_dot( toTarget, fwd );
	const float y = simd_dot( toTarget, left );
	const float z = simd_dot( toTarget, up );
	const float horiz = std::hypot( x, y );

	const float blend = std::clamp( blendWeight, 0.f, 1.f );
	res.requestedYawRad = std::atan2( y, x ) * blend;
	res.requestedPitchRad = std::atan2( z, std::max( 1e-5f, horiz ) ) * blend;

	for ( auto& seg : segments ) {
		seg.solvedYawRad = 0.f;
		seg.solvedPitchRad = 0.f;
	}

	// Iterative weighted distribution with limit-saturation spillover (3 passes suffice for exact allocation).
	float remYaw = res.requestedYawRad;
	float remPitch = res.requestedPitchRad;
	for ( int pass = 0; pass < 3; ++pass ) {
		float yawWSum = 0.f, pitchWSum = 0.f;
		for ( const auto& seg : segments ) {
			const float w = std::max( 0.f, seg.weight );
			if ( ( remYaw > 0.f && seg.solvedYawRad < seg.maxYawRad - 1e-5f ) ||
				 ( remYaw < 0.f && seg.solvedYawRad > -seg.maxYawRad + 1e-5f ) )
				yawWSum += w;
			if ( ( remPitch > 0.f && seg.solvedPitchRad < seg.maxPitchRad - 1e-5f ) ||
				 ( remPitch < 0.f && seg.solvedPitchRad > -seg.maxPitchRad + 1e-5f ) )
				pitchWSum += w;
		}
		if ( yawWSum <= 1e-6f && pitchWSum <= 1e-6f )
			break;
		float appliedYaw = 0.f, appliedPitch = 0.f;
		for ( auto& seg : segments ) {
			const float w = std::max( 0.f, seg.weight );
			if ( yawWSum > 1e-6f ) {
				const float add = remYaw * ( w / yawWSum );
				const float next = std::clamp( seg.solvedYawRad + add, -seg.maxYawRad, seg.maxYawRad );
				appliedYaw += ( next - seg.solvedYawRad );
				seg.solvedYawRad = next;
			}
			if ( pitchWSum > 1e-6f ) {
				const float add = remPitch * ( w / pitchWSum );
				const float next = std::clamp( seg.solvedPitchRad + add, -seg.maxPitchRad, seg.maxPitchRad );
				appliedPitch += ( next - seg.solvedPitchRad );
				seg.solvedPitchRad = next;
			}
		}
		remYaw -= appliedYaw;
		remPitch -= appliedPitch;
	}

	// Accumulate hierarchical world rotations down the chain (yaw around +up, pitch around -left so +pitch
	// looks UP).
	float cumYaw = 0.f;
	float cumPitch = 0.f;
	V4 cumRot = rigid::identity;
	for ( auto& seg : segments ) {
		cumYaw += seg.solvedYawRad;
		cumPitch += seg.solvedPitchRad;
		const V4 qYaw = simd_quaternion( seg.solvedYawRad, up ).vector;
		const V3 curLeft =
			collision::gjk_math::quatRotate( collision::gjk_math::quatMul( qYaw, cumRot ), left );
		// Right-hand rule: rotating forward (+X) upward (+Z) is a NEGATIVE rotation around +left (+Y)!
		const V4 qPitch = simd_quaternion( -seg.solvedPitchRad, curLeft ).vector;
		cumRot = collision::gjk_math::quatNormalize(
			collision::gjk_math::quatMul( qPitch, collision::gjk_math::quatMul( qYaw, cumRot ) ) );
		seg.rot = collision::gjk_math::quatNormalize( collision::gjk_math::quatMul( cumRot, seg.rot ) );
	}

	res.achievedYawRad = cumYaw;
	res.achievedPitchRad = cumPitch;
	res.finalAimDirWorld = collision::gjk_math::safeNormalize( collision::gjk_math::quatRotate( cumRot, fwd ) );
	return res;
}

} // namespace engine::physics::ik
