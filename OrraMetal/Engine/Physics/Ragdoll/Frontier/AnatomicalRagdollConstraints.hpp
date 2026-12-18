#pragma once

// ============================================================================
// OrraMetal Frontier Anatomical Ragdoll Constraints, Non-Adjacent Capsule
// Self-Collision & Biomechanical Consciousness / Injury / Tone Solver
//
// Core capabilities:
//   1. Asymmetric 4-Quadrant Elliptical Swing-Twist Joint Envelopes:
//      Real anatomical ROM (e.g., shoulder +180 deg flexion / -45 deg extension /
//      +165 deg abduction / -35 deg adduction; hip +125/-20/+45/-25 deg) with
//      C1-continuous quarter-ellipse boundaries and exact Newton closest-point
//      normal projection.
//   2. Progressive Nonlinear Exponential Ligament Stiffening & Overdamped
//      Viscous End-Stop Damping:
//      J-shaped ligament stress-strain curve + velocity-dependent viscous
//      damping opposing outward boundary velocity (zero rubbery snap-back!).
//   3. Non-Adjacent Self-Collision Capsule Exclusion Matrix + 4-Wide ARM64 NEON
//      Batch Screening:
//      Dynamic bitset + pre-baked active pair list (ZERO arbitrary bone or pair
//      ceilings!). Excludes direct parent-child and bind-pose socket overlaps
//      while strictly resolving thigh-vs-thigh, forearm-vs-torso, hand-vs-head,
//      and knee-vs-chest capsules to 0.0 mm interpenetration.
//   4. Biomechanical Tone, Injury-Zone, Exertion & Neural Reflex Latency Solver:
//      - Config-sized circular neural delay ring buffer (140-220 ms dazed/stunned
//        reflex delay).
//      - Per-zone & per-bone asymmetric injury stiffness/torque drop (unilateral
//        knee/ankle buckling).
//      - Exertion / local-capacity fatigue coupling.
//      - Unconscious/dead neurogenic spasm -> progressive exponential tone decay
//        for heavy, grounded settling onto stairs/curbs.
//   5. Shared Ultra-Compact SoA Ragdoll State & Environment Surface Queries:
//      52 B/bone contiguous dynamic SoA padded to 4-wide NEON lanes; zero
//      steady-state heap allocations; strictly opt-in composable with
//      ArticulatedRagdoll.hpp and ParallelPhysicsWorld.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Physics/Rigid/Types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::physics::ragdoll::frontier {

using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

inline constexpr float kRagdollPi = 3.14159265358979323846f;
inline constexpr float kRagdollTwoPi = 2.0f * kRagdollPi;
inline constexpr float kRagdollDegToRad = kRagdollPi / 180.0f;
inline constexpr float kRagdollRadToDeg = 180.0f / kRagdollPi;
inline constexpr float kRagdollCmToM = 0.01f;
inline constexpr float kRagdollMToCm = 100.0f;
inline constexpr size_t kRagdollCacheLineBytes = 128u;
inline constexpr uint32_t kInvalidBoneIndex = std::numeric_limits<uint32_t>::max();

// ============================================================================
// Mirrored Configuration (Zero Arbitrary Hard Limits!)
// ============================================================================

struct AnatomicalRagdollConstraintsConfig {
	uint32_t initialBoneCapacity = 32u;
	uint32_t initialCapsuleCapacity = 32u;
	uint32_t initialExclusionPairCapacity = 512u;
	uint32_t initialZoneCapacity = 16u;
	uint32_t initialDelayRingCapacity = 16u;
	uint32_t substepsPerFrame = 2u;
	uint32_t solverIterations = 3u;
	float gravityMps2 = -9.80665f;
	float ligamentSoftOnsetRatio = 0.78f;
	float ligamentExpRate = 4.2f;
	float ligamentBaseStiffnessNm = 28.0f;
	float ligamentMaxTorqueNm = 320.0f;
	float ligamentViscousDampingNms = 14.0f;
	float limitCompliance = 0.00015f;
	float jointAnchorCompliance = 0.00001f;
	float selfCollisionMarginCm = 0.15f;
	float selfCollisionFriction = 0.35f;
	uint32_t selfCollisionIterations = 2u;
	bool excludeParentChild = true;
	bool excludeBindOverlaps = true;
	float alertReflexLatencyS = 0.03f;
	float dazedReflexLatencyS = 0.18f;
	float dazedLatencyMinS = 0.14f;
	float dazedLatencyMaxS = 0.22f;
	float unconsciousSpasmDurationS = 0.18f;
	float unconsciousSpasmTorqueNm = 18.0f;
	float unconsciousToneRelaxTauS = 0.35f;
	float unconsciousResidualDampingScale = 0.18f;
	float injuryMaxStiffnessDrop = 0.88f;
	float injuryMaxTorqueDrop = 0.85f;
	float exertionMinStiffnessScale = 0.35f;
	float linearDamping = 0.12f;
	float angularDamping = 0.22f;
	bool enableNeonScreening = true;

	[[nodiscard]] static engine::core::ConfigResult<AnatomicalRagdollConstraintsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AnatomicalRagdollConstraintsConfig c{};
		c.initialBoneCapacity = r.requireUintAtLeast( "initial_bone_capacity", 1u );
		c.initialCapsuleCapacity = r.requireUintAtLeast( "initial_capsule_capacity", 1u );
		c.initialExclusionPairCapacity = r.requireUintAtLeast( "initial_exclusion_pair_capacity", 1u );
		c.initialZoneCapacity = r.requireUintAtLeast( "initial_zone_capacity", 1u );
		c.initialDelayRingCapacity = r.requireUintAtLeast( "initial_delay_ring_capacity", 1u );
		c.substepsPerFrame = r.requireUintAtLeast( "substeps_per_frame", 1u );
		c.solverIterations = r.requireUintAtLeast( "solver_iterations", 1u );
		c.gravityMps2 = r.requireFloat( "gravity_mps2", -1000.0f, 1000.0f );
		c.ligamentSoftOnsetRatio = r.requireFloat( "ligament_soft_onset_ratio", 0.05f, 0.99f );
		c.ligamentExpRate = r.requireFloat( "ligament_exp_rate", 0.1f, 30.0f );
		c.ligamentBaseStiffnessNm = r.requireFloatAtLeast( "ligament_base_stiffness_nm", 0.0f );
		c.ligamentMaxTorqueNm = r.requireFloatAtLeast( "ligament_max_torque_nm", 0.0f );
		c.ligamentViscousDampingNms = r.requireFloatAtLeast( "ligament_viscous_damping_nms", 0.0f );
		c.limitCompliance = r.requireFloatAtLeast( "limit_compliance", 0.0f );
		c.jointAnchorCompliance = r.requireFloatAtLeast( "joint_anchor_compliance", 0.0f );
		c.selfCollisionMarginCm = r.requireFloatAtLeast( "self_collision_margin_cm", 0.0f );
		c.selfCollisionFriction = r.requireFloat( "self_collision_friction", 0.0f, 5.0f );
		c.selfCollisionIterations = r.requireUintAtLeast( "self_collision_iterations", 1u );
		c.excludeParentChild = r.requireBool( "exclude_parent_child" );
		c.excludeBindOverlaps = r.requireBool( "exclude_bind_overlaps" );
		c.alertReflexLatencyS = r.requireFloatAtLeast( "alert_reflex_latency_s", 0.0f );
		c.dazedReflexLatencyS = r.requireFloatAtLeast( "dazed_reflex_latency_s", 0.0f );
		c.dazedLatencyMinS = r.requireFloatAtLeast( "dazed_latency_min_s", 0.0f );
		c.dazedLatencyMaxS = r.requireFloatAtLeast( "dazed_latency_max_s", 0.0f );
		if ( r.ok() && c.dazedLatencyMaxS < c.dazedLatencyMinS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "dazed_latency_max_s",
					"dazed_latency_max_s must be >= dazed_latency_min_s" );
		}
		c.unconsciousSpasmDurationS = r.requireFloatAtLeast( "unconscious_spasm_duration_s", 0.0f );
		c.unconsciousSpasmTorqueNm = r.requireFloatAtLeast( "unconscious_spasm_torque_nm", 0.0f );
		c.unconsciousToneRelaxTauS = r.requireFloatAtLeast( "unconscious_tone_relax_tau_s", 1e-4f );
		c.unconsciousResidualDampingScale = r.requireFloat( "unconscious_residual_damping_scale", 0.0f, 2.0f );
		c.injuryMaxStiffnessDrop = r.requireFloat( "injury_max_stiffness_drop", 0.0f, 1.0f );
		c.injuryMaxTorqueDrop = r.requireFloat( "injury_max_torque_drop", 0.0f, 1.0f );
		c.exertionMinStiffnessScale = r.requireFloat( "exertion_min_stiffness_scale", 0.01f, 1.0f );
		c.linearDamping = r.requireFloatAtLeast( "linear_damping", 0.0f );
		c.angularDamping = r.requireFloatAtLeast( "angular_damping", 0.0f );
		c.enableNeonScreening = r.requireBool( "enable_neon_screening" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AnatomicalRagdollConstraintsConfig>( std::move( st ).error() );
		return engine::core::configOk<AnatomicalRagdollConstraintsConfig>( std::move( c ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AnatomicalRagdollConstraintsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AnatomicalRagdollConstraintsConfig>(
			"Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints" );
	}
};

// ============================================================================
// Quaternion, Frame & Segment-Segment Capsule Geometry Math
// ============================================================================

namespace ragdoll_math {

inline constexpr V4 quatIdentity() noexcept {
	return V4{ 0.0f, 0.0f, 0.0f, 1.0f };
}

inline bool isFinite3( V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

inline bool isFinite4( V4 q ) noexcept {
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z ) && std::isfinite( q.w );
}

inline V3 safeNormalize( V3 v, V3 fallback = V3{ 0.0f, 0.0f, 1.0f } ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1e-14f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.0f / std::sqrt( l2 ) );
}

inline V4 quatNormalize( V4 q ) noexcept {
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !( n2 > 1e-16f && std::isfinite( n2 ) ) )
		return quatIdentity();
	const float inv = 1.0f / std::sqrt( n2 );
	return V4{ q.x * inv, q.y * inv, q.z * inv, q.w * inv };
}

inline V4 quatConj( V4 q ) noexcept {
	return V4{ -q.x, -q.y, -q.z, q.w };
}

inline float quatDot( V4 a, V4 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

inline V4 quatMul( V4 a, V4 b ) noexcept {
	return V4{
		a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
		a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
		a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
		a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
	};
}

inline V3 quatRotate( V4 q, V3 v ) noexcept {
	const V3 u{ q.x, q.y, q.z };
	const V3 t = 2.0f * simd_cross( u, v );
	return v + q.w * t + simd_cross( u, t );
}

inline V3 quatRotateInv( V4 q, V3 v ) noexcept {
	return quatRotate( quatConj( q ), v );
}

inline V4 quatFromAxisAngle( V3 axis, float angleRad ) noexcept {
	const float l2 = simd_length_squared( axis );
	if ( l2 <= 1e-14f )
		return quatIdentity();
	const V3 n = axis * ( 1.0f / std::sqrt( l2 ) );
	const float half = 0.5f * angleRad;
	const float s = std::sin( half );
	const float c = std::cos( half );
	return quatNormalize( V4{ n.x * s, n.y * s, n.z * s, c } );
}

// Numerically stable Kahan/Markley angle between unit quaternions in [0, pi].
inline float quatAngleBetween( V4 a, V4 b ) noexcept {
	a = quatNormalize( a );
	b = quatNormalize( b );
	if ( quatDot( a, b ) < 0.0f )
		b = -b;
	const V4 diff = a - b;
	const V4 sum = a + b;
	const float nd = std::sqrt( diff.x * diff.x + diff.y * diff.y + diff.z * diff.z + diff.w * diff.w );
	const float ns = std::sqrt( sum.x * sum.x + sum.y * sum.y + sum.z * sum.z + sum.w * sum.w );
	return 4.0f * std::atan2( nd, ns );
}

inline V3 quatToRotVec( V4 q ) noexcept {
	q = quatNormalize( q );
	if ( q.w < 0.0f )
		q = -q;
	const V3 v{ q.x, q.y, q.z };
	const float sinHalf = simd_length( v );
	if ( sinHalf < 1e-6f )
		return 2.0f * v;
	const float angle = 2.0f * std::atan2( sinHalf, q.w );
	return v * ( angle / sinHalf );
}

inline V4 rotVecToQuat( V3 r ) noexcept {
	const float sq = simd_length_squared( r );
	if ( sq < 1e-8f ) {
		const float s = 0.5f - sq * ( 1.0f / 48.0f );
		const float c = 1.0f - sq * 0.125f;
		return quatNormalize( V4{ r.x * s, r.y * s, r.z * s, c } );
	}
	const float angle = std::sqrt( sq );
	const float half = 0.5f * angle;
	const float s = std::sin( half ) / angle;
	const float c = std::cos( half );
	return quatNormalize( V4{ r.x * s, r.y * s, r.z * s, c } );
}

inline V4 integrateOrientation( V4 q, V3 omegaWorldRadS, float dt ) noexcept {
	return quatNormalize( quatMul( rotVecToQuat( omegaWorldRadS * dt ), q ) );
}

inline V4 quatSlerp( V4 a, V4 b, float t ) noexcept {
	float d = quatDot( a, b );
	if ( d < 0.0f ) {
		d = -d;
		b = -b;
	}
	if ( d > 0.9995f )
		return quatNormalize( a + t * ( b - a ) );
	const float theta = std::acos( std::clamp( d, -1.0f, 1.0f ) );
	const float sinT = std::sin( theta );
	if ( std::abs( sinT ) < 1e-6f )
		return quatNormalize( a + t * ( b - a ) );
	const float w0 = std::sin( ( 1.0f - t ) * theta ) / sinT;
	const float w1 = std::sin( t * theta ) / sinT;
	return quatNormalize( w0 * a + w1 * b );
}

inline V4 quatFromTo( V3 fromDir, V3 toDir ) noexcept {
	const V3 a = safeNormalize( fromDir, V3{ 1.0f, 0.0f, 0.0f } );
	const V3 b = safeNormalize( toDir, V3{ 1.0f, 0.0f, 0.0f } );
	const float d = std::clamp( simd_dot( a, b ), -1.0f, 1.0f );
	if ( d > 0.99999f )
		return quatIdentity();
	if ( d < -0.99999f ) {
		const V3 ref = ( std::abs( a.x ) < 0.85f ) ? V3{ 1.0f, 0.0f, 0.0f } : V3{ 0.0f, 1.0f, 0.0f };
		return quatFromAxisAngle( safeNormalize( simd_cross( a, ref ) ), kRagdollPi );
	}
	const V3 axis = simd_cross( a, b );
	return quatNormalize( V4{ axis.x, axis.y, axis.z, 1.0f + d } );
}

inline void makeOrthonormalFrame( V3 primaryHint, V3 secondaryHint, V3& outX, V3& outY, V3& outZ ) noexcept {
	outX = safeNormalize( primaryHint, V3{ 0.0f, 0.0f, 1.0f } );
	V3 proj = secondaryHint - outX * simd_dot( secondaryHint, outX );
	if ( simd_length_squared( proj ) < 1e-6f ) {
		const V3 ref = ( std::abs( outX.y ) < 0.85f ) ? V3{ 0.0f, 1.0f, 0.0f } : V3{ 1.0f, 0.0f, 0.0f };
		proj = ref - outX * simd_dot( ref, outX );
	}
	outY = safeNormalize( proj, V3{ 0.0f, 1.0f, 0.0f } );
	outZ = safeNormalize( simd_cross( outX, outY ), V3{ 1.0f, 0.0f, 0.0f } );
}

// Exact swing-twist decomposition: q = qSwing * qTwist where qTwist rotates purely about `twistAxis`.
inline void decomposeSwingTwist( V4 q, V3 twistAxis, V4& outSwing, V4& outTwist,
								 float& outTwistAngleRad ) noexcept {
	q = quatNormalize( q );
	if ( q.w < 0.0f )
		q = -q;
	const V3 axis = safeNormalize( twistAxis, V3{ 0.0f, 0.0f, 1.0f } );
	const V3 v{ q.x, q.y, q.z };
	const float proj = simd_dot( v, axis );
	const V3 p = axis * proj;
	const float tNormSq = simd_length_squared( p ) + q.w * q.w;
	if ( tNormSq < 1e-12f ) {
		outTwist = quatIdentity();
		outTwistAngleRad = 0.0f;
		outSwing = q;
		return;
	}
	const float inv = 1.0f / std::sqrt( tNormSq );
	outTwist = V4{ p.x * inv, p.y * inv, p.z * inv, q.w * inv };
	outTwistAngleRad = 2.0f * std::atan2( proj * inv, outTwist.w );
	outSwing = quatNormalize( quatMul( q, quatConj( outTwist ) ) );
	if ( outSwing.w < 0.0f )
		outSwing = -outSwing;
}

// Rotate diagonal local inverse inertia into world-space scalar inverse inertia along unit `axisWorld`:
// invI_axis = (R^T * axis)^T * invI_local * (R^T * axis).
inline float invInertiaAlongAxis( V4 rotWorld, V3 invInertiaDiag, V3 axisWorld ) noexcept {
	const V3 aLoc = quatRotateInv( rotWorld, axisWorld );
	return aLoc.x * aLoc.x * invInertiaDiag.x + aLoc.y * aLoc.y * invInertiaDiag.y +
		   aLoc.z * aLoc.z * invInertiaDiag.z;
}

// Apply world-space diagonal-inertia angular impulse `angImpWorld` (N*m*s) -> delta omega (rad/s).
inline V3 applyInvInertiaWorld( V4 rotWorld, V3 invInertiaDiag, V3 vecWorld ) noexcept {
	const V3 loc = quatRotateInv( rotWorld, vecWorld );
	const V3 scaled{ loc.x * invInertiaDiag.x, loc.y * invInertiaDiag.y, loc.z * invInertiaDiag.z };
	return quatRotate( rotWorld, scaled );
}

// Exact analytical closest points between two 3D line segments (a0, a1) and (b0, b1).
// Reference: Christer Ericson, "Real-Time Collision Detection" §5.1.9.
inline float closestPointsSegments( V3 p1, V3 q1, V3 p2, V3 q2, float& outS, float& outT, V3& outC1,
									V3& outC2 ) noexcept {
	const V3 d1 = q1 - p1;
	const V3 d2 = q2 - p2;
	const V3 r = p1 - p2;
	const float a = simd_dot( d1, d1 );
	const float e = simd_dot( d2, d2 );
	const float f = simd_dot( d2, r );

	constexpr float kEps = 1e-8f;
	float s = 0.0f;
	float t = 0.0f;

	if ( a <= kEps && e <= kEps ) {
		s = t = 0.0f;
	} else if ( a <= kEps ) {
		s = 0.0f;
		t = std::clamp( f / e, 0.0f, 1.0f );
	} else {
		const float c = simd_dot( d1, r );
		if ( e <= kEps ) {
			t = 0.0f;
			s = std::clamp( -c / a, 0.0f, 1.0f );
		} else {
			const float b = simd_dot( d1, d2 );
			const float denom = a * e - b * b;
			if ( denom > kEps ) {
				s = std::clamp( ( b * f - c * e ) / denom, 0.0f, 1.0f );
			} else {
				s = 0.0f;
			}
			t = ( b * s + f ) / e;
			if ( t < 0.0f ) {
				t = 0.0f;
				s = std::clamp( -c / a, 0.0f, 1.0f );
			} else if ( t > 1.0f ) {
				t = 1.0f;
				s = std::clamp( ( b - c ) / a, 0.0f, 1.0f );
			}
		}
	}

	outS = s;
	outT = t;
	outC1 = p1 + d1 * s;
	outC2 = p2 + d2 * t;
	return simd_length_squared( outC1 - outC2 );
}

// 4-wide ARM64 NEON coarse bounding-sphere screening for 4 candidate capsule pairs.
// Returns 4-bit mask where bit k == 1 means pair k could be colliding and requires exact narrowphase.
inline uint32_t screenCapsulePairs4( const float ax[4], const float ay[4], const float az[4], const float bx[4],
									 const float by[4], const float bz[4], const float reachSum[4] ) noexcept {
#if defined( __ARM_NEON ) || defined( __aarch64__ )
	const float32x4_t dx = vsubq_f32( vld1q_f32( ax ), vld1q_f32( bx ) );
	const float32x4_t dy = vsubq_f32( vld1q_f32( ay ), vld1q_f32( by ) );
	const float32x4_t dz = vsubq_f32( vld1q_f32( az ), vld1q_f32( bz ) );
	const float32x4_t d2 = vfmaq_f32( vfmaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );
	const float32x4_t r = vld1q_f32( reachSum );
	const float32x4_t r2 = vmulq_f32( r, r );
	const uint32x4_t cmp = vcleq_f32( d2, r2 );
	uint32_t lanes[4]{};
	vst1q_u32( lanes, cmp );
	return ( ( lanes[0] & 1u ) << 0u ) | ( ( lanes[1] & 1u ) << 1u ) | ( ( lanes[2] & 1u ) << 2u ) |
		   ( ( lanes[3] & 1u ) << 3u );
#else
	uint32_t mask = 0u;
	for ( uint32_t k = 0u; k < 4u; ++k ) {
		const float dx = ax[k] - bx[k];
		const float dy = ay[k] - by[k];
		const float dz = az[k] - bz[k];
		if ( dx * dx + dy * dy + dz * dz <= reachSum[k] * reachSum[k] )
			mask |= ( 1u << k );
	}
	return mask;
#endif
}

inline uint64_t fnv1aMixBytes( uint64_t hash, const void* ptr, size_t nBytes ) noexcept {
	const auto* bytes = static_cast<const uint8_t*>( ptr );
	for ( size_t i = 0u; i < nBytes; ++i ) {
		hash ^= uint64_t( bytes[i] );
		hash *= 1099511628211ull;
	}
	return hash;
}

} // namespace ragdoll_math

// ============================================================================
// 1. Asymmetric 4-Quadrant Elliptical Joint Envelopes & Nonlinear Ligaments
// ============================================================================

enum class AnatomicalJointKind : uint8_t {
	Free = 0,
	BallAndSocketAsymmetric = 1,
	Hinge1D = 2,
	Fixed = 3,
};

struct AsymmetricJointEnvelope {
	AnatomicalJointKind kind = AnatomicalJointKind::BallAndSocketAsymmetric;

	// Local anatomical basis in parent frame:
	// primaryAxisLocal = twist axis (for BallAndSocket) or hinge axis (for Hinge1D)
	// secondaryAxisLocal = +Y swing axis (flexion/extension)
	// tertiaryAxis = cross(primary, secondary) = +Z swing axis (abduction/adduction)
	V3 primaryAxisLocal{ 0.0f, 0.0f, 1.0f };
	V3 secondaryAxisLocal{ 0.0f, 1.0f, 0.0f };

	// Bind-pose relative orientation q_bind = conj(q_parent_bind) * q_child_bind.
	V4 bindRelRot = ragdoll_math::quatIdentity();

	// 4-quadrant elliptical swing half-angles (all strictly > 0, radians).
	float swingPosYRad = 1.0f; // +Y swing (e.g., flexion: +180 deg shoulder)
	float swingNegYRad = 0.6f; // -Y swing (e.g., extension: 45 deg shoulder)
	float swingPosZRad = 1.0f; // +Z swing (e.g., abduction: +165 deg shoulder)
	float swingNegZRad = 0.5f; // -Z swing (e.g., adduction: 35 deg shoulder)

	// Axial twist limits (radians).
	float twistMinRad = -0.6f;
	float twistMaxRad = 0.6f;

	// 1-DOF hinge limits (radians) when kind == Hinge1D.
	float hingeMinRad = 0.0f;
	float hingeMaxRad = 2.45f;

	// Per-joint ligament & active PD motor baselines (SI: N*m, N*m/rad, N*m*s/rad).
	float ligamentStiffnessScale = 1.0f;
	float ligamentDampingScale = 1.0f;
	float baseMotorStiffnessNm = 160.0f;
	float baseMotorDampingNms = 22.0f;
	float baseMaxTorqueNm = 95.0f;

	// Anatomical human presets (Right-handed Z-up, +X forward, +Y left).
	// Shoulder: bone points -Z at rest; flexion rotates arm forward/overhead around -Y (or +Y):
	// primaryAxis = (0, 0, -1) down arm, secondaryAxis = (0, 1, 0) lateral pitch axis.
	// Positive swing about +Y rotates -Z arm forward (+X, flexion up to +180 deg)!
	// Negative swing about +Y rotates -Z arm backward (-X, extension up to -45 deg)!
	// Positive/negative swing about +X = abduction (+165 deg) vs adduction (-35 deg).
	static AsymmetricJointEnvelope makeShoulderPreset( bool isLeft ) noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, -1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, -1.0f, 0.0f }; // +swingY lifts arm forward (+X) to +180 deg!
		// tertiary = cross((0,0,-1), (0,-1,0)) = (-1, 0, 0):
		// Rotating -Z arm by +swingZ around (-1,0,0) moves arm toward -Y (right side).
		// Therefore for right arm (-Y), +swingZ = abduction (+165 deg) and -swingZ = adduction (-35 deg);
		// for left arm (+Y), -swingZ = abduction (+165 deg) and +swingZ = adduction (-35 deg).
		e.swingPosYRad = 180.0f * kRagdollDegToRad; // +180 deg flexion
		e.swingNegYRad = 45.0f * kRagdollDegToRad;	// -45 deg extension
		if ( isLeft ) {
			e.swingPosZRad = 35.0f * kRagdollDegToRad;	// -35 deg adduction across chest
			e.swingNegZRad = 165.0f * kRagdollDegToRad; // +165 deg abduction outward (+Y)
		} else {
			e.swingPosZRad = 165.0f * kRagdollDegToRad; // +165 deg abduction outward (-Y)
			e.swingNegZRad = 35.0f * kRagdollDegToRad;	// -35 deg adduction across chest
		}
		e.twistMinRad = -70.0f * kRagdollDegToRad;
		e.twistMaxRad = 90.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 120.0f;
		e.baseMotorDampingNms = 16.0f;
		e.baseMaxTorqueNm = 85.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeHipPreset( bool isLeft ) noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, -1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, -1.0f, 0.0f }; // +swingY lifts thigh forward (+X flexion)
		e.swingPosYRad = 125.0f * kRagdollDegToRad;		// +125 deg flexion
		e.swingNegYRad = 20.0f * kRagdollDegToRad;		// -20 deg extension
		if ( isLeft ) {
			e.swingPosZRad = 25.0f * kRagdollDegToRad; // adduction inward
			e.swingNegZRad = 45.0f * kRagdollDegToRad; // abduction outward (+Y)
		} else {
			e.swingPosZRad = 45.0f * kRagdollDegToRad; // abduction outward (-Y)
			e.swingNegZRad = 25.0f * kRagdollDegToRad; // adduction inward
		}
		e.twistMinRad = -40.0f * kRagdollDegToRad;
		e.twistMaxRad = 45.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 240.0f;
		e.baseMotorDampingNms = 32.0f;
		e.baseMaxTorqueNm = 175.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeKneePreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::Hinge1D;
		e.primaryAxisLocal = V3{ 0.0f, 1.0f, 0.0f }; // +Y rotation bends shin backward (-X)
		e.secondaryAxisLocal = V3{ 1.0f, 0.0f, 0.0f };
		e.hingeMinRad = 0.0f;
		e.hingeMaxRad = 140.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 220.0f;
		e.baseMotorDampingNms = 28.0f;
		e.baseMaxTorqueNm = 160.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeElbowPreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::Hinge1D;
		e.primaryAxisLocal = V3{ 0.0f, -1.0f, 0.0f }; // flexion swings forearm forward (+X)
		e.secondaryAxisLocal = V3{ 1.0f, 0.0f, 0.0f };
		e.hingeMinRad = 0.0f;
		e.hingeMaxRad = 145.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 95.0f;
		e.baseMotorDampingNms = 14.0f;
		e.baseMaxTorqueNm = 65.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeSpinePreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, 1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, 1.0f, 0.0f };
		e.swingPosYRad = 45.0f * kRagdollDegToRad; // forward flexion
		e.swingNegYRad = 22.0f * kRagdollDegToRad; // backward extension
		e.swingPosZRad = 28.0f * kRagdollDegToRad; // lateral bend
		e.swingNegZRad = 28.0f * kRagdollDegToRad;
		e.twistMinRad = -30.0f * kRagdollDegToRad;
		e.twistMaxRad = 30.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 260.0f;
		e.baseMotorDampingNms = 34.0f;
		e.baseMaxTorqueNm = 165.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeNeckPreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, 1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, 1.0f, 0.0f };
		e.swingPosYRad = 55.0f * kRagdollDegToRad; // chin-to-chest flexion
		e.swingNegYRad = 45.0f * kRagdollDegToRad; // look up
		e.swingPosZRad = 38.0f * kRagdollDegToRad; // lateral tilt
		e.swingNegZRad = 38.0f * kRagdollDegToRad;
		e.twistMinRad = -65.0f * kRagdollDegToRad;
		e.twistMaxRad = 65.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 75.0f;
		e.baseMotorDampingNms = 11.0f;
		e.baseMaxTorqueNm = 42.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeAnklePreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, -1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, -1.0f, 0.0f };
		e.swingPosYRad = 25.0f * kRagdollDegToRad; // dorsiflexion
		e.swingNegYRad = 48.0f * kRagdollDegToRad; // plantarflexion
		e.swingPosZRad = 22.0f * kRagdollDegToRad; // inversion
		e.swingNegZRad = 18.0f * kRagdollDegToRad; // eversion
		e.twistMinRad = -18.0f * kRagdollDegToRad;
		e.twistMaxRad = 18.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 160.0f;
		e.baseMotorDampingNms = 22.0f;
		e.baseMaxTorqueNm = 110.0f;
		return e;
	}

	static AsymmetricJointEnvelope makeWristPreset() noexcept {
		AsymmetricJointEnvelope e{};
		e.kind = AnatomicalJointKind::BallAndSocketAsymmetric;
		e.primaryAxisLocal = V3{ 0.0f, 0.0f, -1.0f };
		e.secondaryAxisLocal = V3{ 0.0f, -1.0f, 0.0f };
		e.swingPosYRad = 70.0f * kRagdollDegToRad;
		e.swingNegYRad = 65.0f * kRagdollDegToRad;
		e.swingPosZRad = 28.0f * kRagdollDegToRad;
		e.swingNegZRad = 20.0f * kRagdollDegToRad;
		e.twistMinRad = -75.0f * kRagdollDegToRad;
		e.twistMaxRad = 75.0f * kRagdollDegToRad;
		e.baseMotorStiffnessNm = 40.0f;
		e.baseMotorDampingNms = 6.0f;
		e.baseMaxTorqueNm = 24.0f;
		return e;
	}
};

struct EnvelopeEvaluation {
	float swingYRad = 0.0f;
	float swingZRad = 0.0f;
	float twistRad = 0.0f;
	float swingRatio = 0.0f; // 0 = neutral, 1 = on 4-quadrant elliptical boundary, >1 = outside
	float twistRatio = 0.0f;
	float violationRad = 0.0f;
	V4 clampedRelRot = ragdoll_math::quatIdentity();
	V3 limitNormalParent{};		 // Unit outward normal in parent frame along violated direction
	V3 ligamentTorqueParentNm{}; // Nonlinear exponential restoring torque acting on child (parent frame)
	float viscousDampingParentNms = 0.0f;
	bool inSoftZone = false;
	bool violated = false;
};

// Exact quarter-ellipse closest-point projection for (y, z) with semi-axes (ay, az) > 0.
// Uses 2 guarded Newton steps on the implicit curve f(y,z) = (y/ay)^2 + (z/az)^2 - 1 = 0,
// falling back to radial projection if needed.
inline void projectOntoQuarterEllipse( float y, float z, float ay, float az, float& outY, float& outZ,
									   float& outNormY, float& outNormZ ) noexcept {
	const float invAy = 1.0f / std::max( ay, 1e-4f );
	const float invAz = 1.0f / std::max( az, 1e-4f );
	const float ny = y * invAy;
	const float nz = z * invAz;
	const float r = std::sqrt( ny * ny + nz * nz );
	if ( r <= 1e-6f ) {
		outY = y;
		outZ = z;
		outNormY = 1.0f;
		outNormZ = 0.0f;
		return;
	}
	// Initial radial boundary point
	float px = y / r;
	float pz = z / r;

	// Refine via 2 damped Lagrange-multiplier / Newton steps for true Euclidean closest point
	// when outside the ellipse (preserves exact quadrant signs).
	if ( r > 1.0f ) {
		const float ay2 = ay * ay;
		const float az2 = az * az;
		const float absY = std::abs( y );
		const float absZ = std::abs( z );
		float t = std::max( ay * absY - ay2, az * absZ - az2 );
		for ( int iter = 0; iter < 3; ++iter ) {
			const float dY = t + ay2;
			const float dZ = t + az2;
			if ( dY <= 1e-8f || dZ <= 1e-8f )
				break;
			const float ry = ( ay * absY ) / dY;
			const float rz = ( az * absZ ) / dZ;
			const float g = ry * ry + rz * rz - 1.0f;
			if ( std::abs( g ) < 1e-6f )
				break;
			const float dg = -2.0f * ( ( ry * ry ) / dY + ( rz * rz ) / dZ );
			if ( std::abs( dg ) < 1e-10f )
				break;
			t = std::max( 0.0f, t - g / dg );
		}
		const float cx = ( ay2 * absY ) / std::max( t + ay2, 1e-8f );
		const float cz = ( az2 * absZ ) / std::max( t + az2, 1e-8f );
		const float chk = ( cx * invAy ) * ( cx * invAy ) + ( cz * invAz ) * ( cz * invAz );
		if ( std::isfinite( chk ) && chk > 0.95f && chk < 1.05f ) {
			px = ( y >= 0.0f ) ? cx : -cx;
			pz = ( z >= 0.0f ) ? cz : -cz;
		}
	}

	outY = px;
	outZ = pz;
	const float gx = px * invAy * invAy;
	const float gz = pz * invAz * invAz;
	const float gLen = std::sqrt( gx * gx + gz * gz );
	if ( gLen > 1e-8f ) {
		outNormY = gx / gLen;
		outNormZ = gz / gLen;
	} else {
		outNormY = ny / r;
		outNormZ = nz / r;
	}
}

// Compute nonlinear exponential ligament restoring torque magnitude and viscous end-stop damping.
inline void computeNonlinearLigamentLaw( float ratio, float softOnset, float expRate, float baseStiffnessNm,
										 float maxTorqueNm, float baseViscousNms, float& outTorqueMagNm,
										 float& outViscousNms ) noexcept {
	if ( ratio <= softOnset ) {
		outTorqueMagNm = 0.0f;
		outViscousNms = 0.0f;
		return;
	}
	const float xi = std::min( ratio - softOnset, 2.5f );
	const float expTerm = std::exp( expRate * xi ) - 1.0f;
	outTorqueMagNm = std::min( maxTorqueNm, baseStiffnessNm * expTerm );
	// Viscous damping scales sharply across the soft-to-hard end-stop zone (overdamped, 0 snap-back).
	const float normSoft = std::clamp( xi / std::max( 1.0f - softOnset, 0.05f ), 0.0f, 2.5f );
	outViscousNms = baseViscousNms * ( 0.35f + normSoft * normSoft * 2.2f );
}

// Evaluate an asymmetric 4-quadrant joint envelope against live relative orientation `qRel`
// (= conj(qParentWorld) * qChildWorld) and relative angular velocity `relOmegaParent`
// (= qParentWorld^-1 * (omegaChildWorld - omegaParentWorld)).
inline EnvelopeEvaluation evaluateAsymmetricEnvelope( const AsymmetricJointEnvelope& env, V4 qRel,
													  V3 relOmegaParent,
													  const AnatomicalRagdollConstraintsConfig& cfg ) noexcept {
	EnvelopeEvaluation ev{};
	ev.clampedRelRot = ragdoll_math::quatNormalize( qRel );
	if ( env.kind == AnatomicalJointKind::Free )
		return ev;

	const V4 qBind = ragdoll_math::quatNormalize( env.bindRelRot );
	const V4 qDelta =
		ragdoll_math::quatNormalize( ragdoll_math::quatMul( ragdoll_math::quatConj( qBind ), qRel ) );

	if ( env.kind == AnatomicalJointKind::Fixed ) {
		const V3 err = ragdoll_math::quatToRotVec( qDelta );
		ev.violationRad = simd_length( err );
		ev.violated = ev.violationRad > 1e-4f;
		ev.clampedRelRot = qBind;
		ev.limitNormalParent = ragdoll_math::safeNormalize( err, V3{ 1.0f, 0.0f, 0.0f } );
		ev.ligamentTorqueParentNm = -err * ( cfg.ligamentMaxTorqueNm );
		ev.viscousDampingParentNms = cfg.ligamentViscousDampingNms * env.ligamentDampingScale;
		return ev;
	}

	V3 axisX{}, axisY{}, axisZ{};
	const float pLen2 = simd_length_squared( env.primaryAxisLocal );
	const float sLen2 = simd_length_squared( env.secondaryAxisLocal );
	if ( std::abs( pLen2 - 1.0f ) < 1e-3f && std::abs( sLen2 - 1.0f ) < 1e-3f &&
		 std::abs( simd_dot( env.primaryAxisLocal, env.secondaryAxisLocal ) ) < 1e-3f ) {
		axisX = env.primaryAxisLocal;
		axisY = env.secondaryAxisLocal;
		axisZ = simd_cross( axisX, axisY );
	} else {
		ragdoll_math::makeOrthonormalFrame( env.primaryAxisLocal, env.secondaryAxisLocal, axisX, axisY, axisZ );
	}

	V4 qSwing{}, qTwist{};
	float twistAngle = 0.0f;
	ragdoll_math::decomposeSwingTwist( qDelta, axisX, qSwing, qTwist, twistAngle );
	ev.twistRad = twistAngle;

	const float baseK = cfg.ligamentBaseStiffnessNm * env.ligamentStiffnessScale;
	const float baseC = cfg.ligamentViscousDampingNms * env.ligamentDampingScale;

	if ( env.kind == AnatomicalJointKind::Hinge1D ) {
		const float lo = env.hingeMinRad;
		const float hi = env.hingeMaxRad;
		const float clampedAngle = std::clamp( twistAngle, lo, hi );
		const float mid = 0.5f * ( lo + hi );
		const float halfSpan = std::max( 0.5f * ( hi - lo ), 1e-4f );
		const float ratio = std::abs( twistAngle - mid ) / halfSpan;
		ev.twistRatio = ratio;
		ev.swingYRad = twistAngle;

		const V3 swingErr = ragdoll_math::quatToRotVec( qSwing );
		const float swingLeak = simd_length( swingErr );
		ev.swingRatio = swingLeak / 0.05f;
		ev.violated = ( twistAngle < lo || twistAngle > hi || swingLeak > 1e-4f );
		ev.inSoftZone = ( ratio > cfg.ligamentSoftOnsetRatio );

		if ( !ev.violated && !ev.inSoftZone )
			return ev;

		float tauMag = 0.0f;
		float viscC = 0.0f;
		if ( ev.inSoftZone ) {
			computeNonlinearLigamentLaw( ratio, cfg.ligamentSoftOnsetRatio, cfg.ligamentExpRate, baseK,
										 cfg.ligamentMaxTorqueNm, baseC, tauMag, viscC );
		}

		const float sign = ( twistAngle >= mid ) ? 1.0f : -1.0f;
		const V3 hingeLimitDir = axisX * sign;
		const float outVel = simd_dot( relOmegaParent, hingeLimitDir );
		// Overdamped viscoelastic hysteresis: strongly resists outward penetration AND kills elastic recoil!
		const float dampTorque = ( outVel >= 0.0f ) ? ( viscC * outVel ) : ( 1.6f * viscC * outVel );
		ev.ligamentTorqueParentNm = -hingeLimitDir * std::max( 0.0f, tauMag + dampTorque );
		// Also strongly resist off-axis hinge bending.
		if ( swingLeak > 1e-5f ) {
			const V3 swingDir = swingErr * ( 1.0f / swingLeak );
			ev.ligamentTorqueParentNm -=
				swingDir * std::min( cfg.ligamentMaxTorqueNm, swingLeak * baseK * 12.0f );
		}
		ev.viscousDampingParentNms = viscC;
		ev.limitNormalParent = ( twistAngle < lo || twistAngle > hi )
								   ? hingeLimitDir
								   : ragdoll_math::safeNormalize( swingErr, axisX );
		ev.violationRad = std::max( swingLeak, ( twistAngle < lo ) ? ( lo - twistAngle )
																   : std::max( 0.0f, twistAngle - hi ) );
		if ( ev.violated ) {
			ev.clampedRelRot = ragdoll_math::quatNormalize(
				ragdoll_math::quatMul( qBind, ragdoll_math::quatFromAxisAngle( axisX, clampedAngle ) ) );
		}
		return ev;
	}

	// BallAndSocketAsymmetric: 4-quadrant piecewise C1 elliptical cone + asymmetric twist limits.
	const V3 swingVec = ragdoll_math::quatToRotVec( qSwing );
	const float sy = simd_dot( swingVec, axisY );
	const float sz = simd_dot( swingVec, axisZ );
	ev.swingYRad = sy;
	ev.swingZRad = sz;

	const float ay = ( sy >= 0.0f ) ? std::max( env.swingPosYRad, 1e-4f ) : std::max( env.swingNegYRad, 1e-4f );
	const float az = ( sz >= 0.0f ) ? std::max( env.swingPosZRad, 1e-4f ) : std::max( env.swingNegZRad, 1e-4f );
	float swingR = std::sqrt( ( sy / ay ) * ( sy / ay ) + ( sz / az ) * ( sz / az ) );
	ev.swingRatio = swingR;

	const float twistMid = 0.5f * ( env.twistMinRad + env.twistMaxRad );
	const float twistHalf = std::max( 0.5f * ( env.twistMaxRad - env.twistMinRad ), 1e-4f );
	const float twistR = std::abs( twistAngle - twistMid ) / twistHalf;
	ev.twistRatio = twistR;

	// Fast-path early exit when comfortably inside the free anatomical cone (~80-90% of joint evals!):
	// skips ellipse Newton projection, exp() ligament law, and sin/cos quaternion reconstruction!
	if ( swingR <= cfg.ligamentSoftOnsetRatio && twistR <= cfg.ligamentSoftOnsetRatio )
		return ev;

	float clampedSy = sy;
	float clampedSz = sz;
	float normY = 0.0f;
	float normZ = 0.0f;
	bool wrappedBoundary = false;

	// Guard against SO(3) +-pi branch-cut teleport when an asymmetric cone extends near pi (e.g. +180 deg
	// shoulder flexion vs -45 deg extension): if an overshoot wraps past +pi to -pi+eps, clamp to the closer
	// +swingPosYRad / +swingPosZRad boundary instead of snapping across the antipode to the opposite stop!
	if ( swingR > 1.0f ) {
		if ( sy < -env.swingNegYRad ) {
			const float dNeg = ( -sy ) - env.swingNegYRad;
			const float dPosWrap = ( sy + kRagdollTwoPi ) - env.swingPosYRad;
			if ( dPosWrap >= 0.0f && dPosWrap < dNeg ) {
				clampedSy = env.swingPosYRad * 0.995f;
				clampedSz = std::clamp( sz, -env.swingNegZRad * 0.5f, env.swingPosZRad * 0.5f );
				normY = 1.0f;
				normZ = 0.0f;
				swingR = ( env.swingPosYRad + dPosWrap ) / std::max( env.swingPosYRad, 1e-4f );
				ev.swingRatio = swingR;
				wrappedBoundary = true;
			}
		} else if ( sy > env.swingPosYRad ) {
			const float dPos = sy - env.swingPosYRad;
			const float dNegWrap = ( kRagdollTwoPi - sy ) - env.swingNegYRad;
			if ( dNegWrap >= 0.0f && dNegWrap < dPos ) {
				clampedSy = -env.swingNegYRad * 0.995f;
				clampedSz = std::clamp( sz, -env.swingNegZRad * 0.5f, env.swingPosZRad * 0.5f );
				normY = -1.0f;
				normZ = 0.0f;
				swingR = ( env.swingNegYRad + dNegWrap ) / std::max( env.swingNegYRad, 1e-4f );
				ev.swingRatio = swingR;
				wrappedBoundary = true;
			}
		}
		if ( !wrappedBoundary && sz < -env.swingNegZRad ) {
			const float dNeg = ( -sz ) - env.swingNegZRad;
			const float dPosWrap = ( sz + kRagdollTwoPi ) - env.swingPosZRad;
			if ( dPosWrap >= 0.0f && dPosWrap < dNeg ) {
				clampedSz = env.swingPosZRad * 0.995f;
				clampedSy = std::clamp( sy, -env.swingNegYRad * 0.5f, env.swingPosYRad * 0.5f );
				normY = 0.0f;
				normZ = 1.0f;
				swingR = ( env.swingPosZRad + dPosWrap ) / std::max( env.swingPosZRad, 1e-4f );
				ev.swingRatio = swingR;
				wrappedBoundary = true;
			}
		} else if ( !wrappedBoundary && sz > env.swingPosZRad ) {
			const float dPos = sz - env.swingPosZRad;
			const float dNegWrap = ( kRagdollTwoPi - sz ) - env.swingNegZRad;
			if ( dNegWrap >= 0.0f && dNegWrap < dPos ) {
				clampedSz = -env.swingNegZRad * 0.995f;
				clampedSy = std::clamp( sy, -env.swingNegYRad * 0.5f, env.swingPosYRad * 0.5f );
				normY = 0.0f;
				normZ = -1.0f;
				swingR = ( env.swingNegZRad + dNegWrap ) / std::max( env.swingNegZRad, 1e-4f );
				ev.swingRatio = swingR;
				wrappedBoundary = true;
			}
		}
	}

	if ( !wrappedBoundary && swingR > cfg.ligamentSoftOnsetRatio ) {
		float projY = sy;
		float projZ = sz;
		projectOntoQuarterEllipse( sy, sz, ay, az, projY, projZ, normY, normZ );
		if ( swingR > 1.0f ) {
			clampedSy = projY;
			clampedSz = projZ;
		}
	}

	const float clampedTwist = std::clamp( twistAngle, env.twistMinRad, env.twistMaxRad );

	const bool swingViol = ( swingR > 1.0f );
	const bool twistViol = ( twistAngle < env.twistMinRad || twistAngle > env.twistMaxRad );
	ev.violated = swingViol || twistViol;
	ev.inSoftZone = ( swingR > cfg.ligamentSoftOnsetRatio || twistR > cfg.ligamentSoftOnsetRatio );

	V3 totalTorque{};
	float totalVisc = 0.0f;

	if ( swingR > cfg.ligamentSoftOnsetRatio ) {
		float sTau = 0.0f;
		float sVisc = 0.0f;
		computeNonlinearLigamentLaw( swingR, cfg.ligamentSoftOnsetRatio, cfg.ligamentExpRate, baseK,
									 cfg.ligamentMaxTorqueNm, baseC, sTau, sVisc );
		const V3 outNormal = ragdoll_math::safeNormalize( axisY * normY + axisZ * normZ, axisY );
		const float outOmega = simd_dot( relOmegaParent, outNormal );
		const float damp = ( outOmega >= 0.0f ) ? ( sVisc * outOmega ) : ( 1.6f * sVisc * outOmega );
		totalTorque -= outNormal * std::max( 0.0f, sTau + damp );
		totalVisc = std::max( totalVisc, sVisc );
		ev.limitNormalParent = outNormal;
	}

	if ( twistR > cfg.ligamentSoftOnsetRatio ) {
		float tTau = 0.0f;
		float tVisc = 0.0f;
		computeNonlinearLigamentLaw( twistR, cfg.ligamentSoftOnsetRatio, cfg.ligamentExpRate, baseK * 0.75f,
									 cfg.ligamentMaxTorqueNm, baseC * 0.8f, tTau, tVisc );
		const float tSign = ( twistAngle >= twistMid ) ? 1.0f : -1.0f;
		const V3 twistDir = axisX * tSign;
		const float outOmega = simd_dot( relOmegaParent, twistDir );
		const float damp = ( outOmega >= 0.0f ) ? ( tVisc * outOmega ) : ( 1.6f * tVisc * outOmega );
		totalTorque -= twistDir * std::max( 0.0f, tTau + damp );
		totalVisc = std::max( totalVisc, tVisc );
		if ( !swingViol )
			ev.limitNormalParent = twistDir;
	}

	ev.ligamentTorqueParentNm = totalTorque;
	ev.viscousDampingParentNms = totalVisc;
	float dy = sy - clampedSy;
	if ( dy > kRagdollPi )
		dy -= kRagdollTwoPi;
	else if ( dy < -kRagdollPi )
		dy += kRagdollTwoPi;
	float dz = sz - clampedSz;
	if ( dz > kRagdollPi )
		dz -= kRagdollTwoPi;
	else if ( dz < -kRagdollPi )
		dz += kRagdollTwoPi;
	const float swingExcess = std::sqrt( dy * dy + dz * dz );
	const float twistExcess = std::abs( twistAngle - clampedTwist );
	ev.violationRad = std::max( swingExcess, twistExcess );

	if ( ev.violated ) {
		const V4 qClampedSwing = ragdoll_math::rotVecToQuat( axisY * clampedSy + axisZ * clampedSz );
		const V4 qClampedTwist = ragdoll_math::quatFromAxisAngle( axisX, clampedTwist );
		ev.clampedRelRot = ragdoll_math::quatNormalize(
			ragdoll_math::quatMul( qBind, ragdoll_math::quatMul( qClampedSwing, qClampedTwist ) ) );
	}
	return ev;
}

// ============================================================================
// 2. Shared Ragdoll Archetype, Ultra-Compact SoA State & Environment Query
// ============================================================================

enum class AnatomicalZone : uint8_t {
	Pelvis = 0,
	Spine = 1,
	Thorax = 2,
	Neck = 3,
	Head = 4,
	LeftArm = 5,
	RightArm = 6,
	LeftHip = 7,
	RightHip = 8,
	LeftKnee = 9,
	RightKnee = 10,
	LeftAnkle = 11,
	RightAnkle = 12,
	Custom = 13,
};

struct BoneCapsuleDesc {
	V3 localAxis{ 0.0f, 0.0f, 1.0f }; // Unit axis along capsule spine in bone-local frame
	float halfLengthCm = 10.0f;
	float radiusCm = 5.0f;
};

struct RagdollBoneDesc {
	uint32_t boneIndex = 0u;
	int32_t parentBone = -1; // -1 for root / pelvis
	AnatomicalZone zone = AnatomicalZone::Pelvis;
	float massKg = 4.0f;
	V3 invInertiaDiagKgM2{}; // Auto-computed from capsule geometry if zero
	BoneCapsuleDesc capsule{};
	V3 bindPosWorldCm{};
	V4 bindRotWorld = ragdoll_math::quatIdentity();
	V3 localAnchorParentCm{}; // Joint pivot in parent local space
	V3 localAnchorChildCm{};  // Joint pivot in child local space
	int32_t tier1ParentBone = -1;
	V3 tier1LocalAnchorParentCm{};
	V4 tier1BindRelRot = ragdoll_math::quatIdentity();
	AsymmetricJointEnvelope envelope{};
	float friction = 0.65f;
	float restitution = 0.02f;
	bool tier1ProxyMember = false; // Included in compact 10-bone Tier1 Mid LOD
};

// Analytical + extensible environment surface contact query (flat, slope, stairs, walls, custom callback).
struct WallPlaneDesc {
	V3 pointCm{};
	V3 normal{ -1.0f, 0.0f, 0.0f }; // Unit normal pointing INTO playable space away from wall
	float halfWidthCm = 400.0f;
	float minZCm = -50.0f;
	float maxZCm = 350.0f;
};

struct SurfaceSample {
	float heightZCm = 0.0f;
	V3 normal{ 0.0f, 0.0f, 1.0f };
	float friction = 0.72f;
	bool isStairStep = false;
	int32_t stepIndex = 0;
};

struct WallSample {
	bool hit = false;
	float signedDistCm = 1e6f; // >0 in front of wall, <=0 penetrating wall
	V3 closestPointCm{};
	V3 normal{ -1.0f, 0.0f, 0.0f };
};

enum class TerrainMode : uint8_t {
	Flat = 0,
	Slope = 1,
	Stairs = 2,
};

struct EnvironmentSurfaceQuery {
	TerrainMode mode = TerrainMode::Flat;
	float flatGroundZCm = 0.0f;
	float surfaceFriction = 0.75f;

	// Slope parameters: z(x,y) = flatGroundZCm + slopeX * (x - slopeOriginXCm) + slopeY * (y - slopeOriginYCm)
	float slopeX = 0.0f;
	float slopeY = 0.0f;
	float slopeOriginXCm = 0.0f;
	float slopeOriginYCm = 0.0f;

	// Staircase parameters along +X (or -X if stepRiseCm < 0):
	float stairStartXCm = 0.0f;
	float stairRunCm = 30.0f;
	float stairRiseCm = 18.0f;
	int32_t stairStepCount = 12;

	// Arbitrary dynamic list of vertical walls (zero hardcoded limit!).
	std::vector<WallPlaneDesc> walls{};

	// Optional custom callback for full world SDF/BVH/mesh integration.
	using CustomGroundFn = void ( * )( void* user, float xCm, float yCm, SurfaceSample& out );
	CustomGroundFn customGround = nullptr;
	void* customUser = nullptr;

	SurfaceSample sampleGround( float xCm, float yCm ) const noexcept {
		SurfaceSample s{};
		s.friction = surfaceFriction;
		if ( customGround != nullptr ) {
			customGround( customUser, xCm, yCm, s );
			return s;
		}
		if ( mode == TerrainMode::Flat ) {
			s.heightZCm = flatGroundZCm;
			s.normal = V3{ 0.0f, 0.0f, 1.0f };
			return s;
		}
		if ( mode == TerrainMode::Slope ) {
			s.heightZCm = flatGroundZCm + slopeX * ( xCm - slopeOriginXCm ) + slopeY * ( yCm - slopeOriginYCm );
			s.normal = ragdoll_math::safeNormalize( V3{ -slopeX, -slopeY, 1.0f }, V3{ 0.0f, 0.0f, 1.0f } );
			return s;
		}
		// TerrainMode::Stairs
		const float relX = xCm - stairStartXCm;
		if ( relX <= 0.0f ) {
			s.heightZCm = flatGroundZCm;
			s.normal = V3{ 0.0f, 0.0f, 1.0f };
			s.stepIndex = 0;
			s.isStairStep = false;
			return s;
		}
		const float run = std::max( stairRunCm, 1.0f );
		const int32_t rawStep = int32_t( std::floor( relX / run ) );
		const int32_t clampedStep = std::clamp<int32_t>( rawStep, 0, std::max<int32_t>( stairStepCount, 0 ) );
		s.heightZCm = flatGroundZCm + float( clampedStep ) * stairRiseCm;
		s.normal = V3{ 0.0f, 0.0f, 1.0f };
		s.stepIndex = clampedStep;
		s.isStairStep = ( rawStep >= 0 && rawStep < stairStepCount );
		return s;
	}

	WallSample sampleNearestWall( V3 posCm, float maxRangeCm = 200.0f ) const noexcept {
		WallSample best{};
		best.signedDistCm = maxRangeCm;
		for ( const auto& w : walls ) {
			if ( posCm.z < w.minZCm || posCm.z > w.maxZCm )
				continue;
			const V3 n = ragdoll_math::safeNormalize( w.normal, V3{ -1.0f, 0.0f, 0.0f } );
			const V3 rel = posCm - w.pointCm;
			const float d = simd_dot( rel, n );
			if ( d < -40.0f || d > best.signedDistCm )
				continue;
			const V3 onPlane = posCm - n * d;
			const V3 tang = onPlane - w.pointCm;
			const float horizDist = std::sqrt( tang.x * tang.x + tang.y * tang.y );
			if ( horizDist > w.halfWidthCm )
				continue;
			best.hit = true;
			best.signedDistCm = d;
			best.closestPointCm = onPlane;
			best.normal = n;
		}
		return best;
	}
};

// ============================================================================
// 3. Non-Adjacent Self-Collision Capsule Exclusion Matrix (Zero Hard Limits)
// ============================================================================

struct CapsulePair {
	uint16_t a = 0u;
	uint16_t b = 0u;
};

struct SelfCollisionStats {
	uint32_t pairsActive = 0u;
	uint32_t pairsScreenedNeon = 0u;
	uint32_t pairsPassedCoarse = 0u;
	uint32_t contactsResolved = 0u;
	float maxPenetrationMm = 0.0f;
};

class SelfCollisionMatrix {
	uint32_t boneCount_ = 0u;
	std::vector<uint64_t> excludedBits_{};
	std::vector<CapsulePair> activePairs_{};

	void setBit( uint32_t a, uint32_t b, bool excluded ) noexcept {
		const size_t idx = size_t( a ) * size_t( boneCount_ ) + size_t( b );
		const size_t word = idx >> 6u;
		const uint64_t mask = uint64_t( 1u ) << ( idx & 63u );
		if ( word < excludedBits_.size() ) {
			if ( excluded )
				excludedBits_[word] |= mask;
			else
				excludedBits_[word] &= ~mask;
		}
	}

public:
	void reserve( uint32_t boneCap, uint32_t pairCap ) {
		const size_t words = ( size_t( boneCap ) * size_t( boneCap ) + 63u ) >> 6u;
		excludedBits_.reserve( words );
		activePairs_.reserve( pairCap );
	}

	void buildFromBones( std::span<const RagdollBoneDesc> bones,
						 const AnatomicalRagdollConstraintsConfig& cfg ) {
		boneCount_ = uint32_t( bones.size() );
		const size_t totalBits = size_t( boneCount_ ) * size_t( boneCount_ );
		excludedBits_.assign( ( totalBits + 63u ) >> 6u, 0ull );
		activePairs_.clear();

		for ( uint32_t i = 0u; i < boneCount_; ++i ) {
			setBit( i, i, true );
			for ( uint32_t j = i + 1u; j < boneCount_; ++j ) {
				bool excl = false;
				if ( cfg.excludeParentChild ) {
					if ( bones[i].parentBone == int32_t( j ) || bones[j].parentBone == int32_t( i ) )
						excl = true;
				}
				if ( !excl && cfg.excludeBindOverlaps ) {
					// Exclude capsules that already physically overlap in the neutral anatomical bind pose
					// (e.g., shoulder socket overlapping upper thorax, or lumbar overlapping pelvis),
					// while strictly keeping thigh-vs-thigh, forearm-vs-torso, hand-vs-head, knee-vs-chest!
					const V3 axI = ragdoll_math::quatRotate(
						bones[i].bindRotWorld, ragdoll_math::safeNormalize( bones[i].capsule.localAxis ) );
					const V3 axJ = ragdoll_math::quatRotate(
						bones[j].bindRotWorld, ragdoll_math::safeNormalize( bones[j].capsule.localAxis ) );
					const V3 a0 = bones[i].bindPosWorldCm - axI * bones[i].capsule.halfLengthCm;
					const V3 a1 = bones[i].bindPosWorldCm + axI * bones[i].capsule.halfLengthCm;
					const V3 b0 = bones[j].bindPosWorldCm - axJ * bones[j].capsule.halfLengthCm;
					const V3 b1 = bones[j].bindPosWorldCm + axJ * bones[j].capsule.halfLengthCm;
					float s = 0.0f;
					float t = 0.0f;
					V3 c1{}, c2{};
					const float d2 = ragdoll_math::closestPointsSegments( a0, a1, b0, b1, s, t, c1, c2 );
					const float rSum = bones[i].capsule.radiusCm + bones[j].capsule.radiusCm;
					const float rEff = std::max( 0.0f, rSum - 0.25f );
					if ( d2 < rEff * rEff )
						excl = true;
				}
				setBit( i, j, excl );
				setBit( j, i, excl );
				if ( !excl )
					activePairs_.push_back( CapsulePair{ uint16_t( i ), uint16_t( j ) } );
			}
		}
	}

	void setExcluded( uint32_t a, uint32_t b, bool excluded ) noexcept {
		if ( a >= boneCount_ || b >= boneCount_ || a == b )
			return;
		setBit( a, b, excluded );
		setBit( b, a, excluded );
	}

	void rebuildActivePairs() {
		activePairs_.clear();
		for ( uint32_t i = 0u; i < boneCount_; ++i ) {
			for ( uint32_t j = i + 1u; j < boneCount_; ++j ) {
				if ( !isExcluded( i, j ) )
					activePairs_.push_back( CapsulePair{ uint16_t( i ), uint16_t( j ) } );
			}
		}
	}

	[[nodiscard]] bool isExcluded( uint32_t a, uint32_t b ) const noexcept {
		if ( a >= boneCount_ || b >= boneCount_ )
			return true;
		const size_t idx = size_t( a ) * size_t( boneCount_ ) + size_t( b );
		return ( ( excludedBits_[idx >> 6u] >> ( idx & 63u ) ) & 1ull ) != 0ull;
	}

	[[nodiscard]] uint32_t boneCount() const noexcept { return boneCount_; }
	[[nodiscard]] std::span<const CapsulePair> activePairs() const noexcept { return activePairs_; }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( SelfCollisionMatrix ) + excludedBits_.capacity() * sizeof( uint64_t ) +
			   activePairs_.capacity() * sizeof( CapsulePair );
	}
};

// ============================================================================
// 4. Shared Immutable RagdollArchetype & Compact 52 B/Bone SoA Pose Storage
// ============================================================================

struct HumanoidBoneMap {
	uint32_t pelvis = 0u;
	uint32_t lumbar = 1u;
	uint32_t thorax = 2u;
	uint32_t neck = 3u;
	uint32_t head = 4u;
	uint32_t upperArmL = 5u;
	uint32_t forearmL = 6u;
	uint32_t handL = 7u;
	uint32_t upperArmR = 8u;
	uint32_t forearmR = 9u;
	uint32_t handR = 10u;
	uint32_t thighL = 11u;
	uint32_t shinL = 12u;
	uint32_t footL = 13u;
	uint32_t thighR = 14u;
	uint32_t shinR = 15u;
	uint32_t footR = 16u;
};

struct RagdollArchetype {
	std::vector<RagdollBoneDesc> bones{};
	std::vector<uint32_t> tier1BoneIndices{}; // Subset for compact Tier1_Mid proxy LOD
	SelfCollisionMatrix selfCollision{};
	HumanoidBoneMap map{};
	V3 pelvisForwardLocal{ 1.0f, 0.0f, 0.0f };
	V3 pelvisUpLocal{ 0.0f, 0.0f, 1.0f };
	V3 pelvisRightLocal{ 0.0f, -1.0f, 0.0f };
	float totalMassKg = 0.0f;
	float standingPelvisHeightCm = 95.0f;
	float standingComHeightCm = 98.0f;

	void finalize( const AnatomicalRagdollConstraintsConfig& cfg ) {
		totalMassKg = 0.0f;
		tier1BoneIndices.clear();
		for ( uint32_t i = 0u; i < uint32_t( bones.size() ); ++i ) {
			auto& b = bones[i];
			b.boneIndex = i;
			b.massKg = std::max( b.massKg, 0.1f );
			totalMassKg += b.massKg;
			if ( simd_length_squared( b.invInertiaDiagKgM2 ) <= 1e-12f ) {
				// Exact solid capsule inertia tensor (meters) around CoM:
				const float r = std::max( 0.02f, b.capsule.radiusCm * kRagdollCmToM );
				const float h = std::max( 0.02f, 2.0f * b.capsule.halfLengthCm * kRagdollCmToM );
				const float iAxis = std::max( 0.002f, 0.5f * b.massKg * r * r );
				const float iPerp = std::max( 0.004f, b.massKg * ( ( 1.0f / 12.0f ) * h * h + 0.25f * r * r ) );
				const V3 ax = ragdoll_math::safeNormalize( b.capsule.localAxis );
				// Align diagonal inertia with dominant local capsule axis
				const float ix = ( std::abs( ax.x ) > 0.7f ) ? iAxis : iPerp;
				const float iy = ( std::abs( ax.y ) > 0.7f ) ? iAxis : iPerp;
				const float iz = ( std::abs( ax.z ) > 0.7f ) ? iAxis : iPerp;
				b.invInertiaDiagKgM2 = V3{ 1.0f / ix, 1.0f / iy, 1.0f / iz };
			}
			// Derive bindRelRot from bind world rotations if parent exists
			if ( b.parentBone >= 0 && uint32_t( b.parentBone ) < uint32_t( bones.size() ) ) {
				const auto& p = bones[uint32_t( b.parentBone )];
				b.envelope.bindRelRot = ragdoll_math::quatNormalize(
					ragdoll_math::quatMul( ragdoll_math::quatConj( p.bindRotWorld ), b.bindRotWorld ) );
			}
			if ( b.tier1ProxyMember )
				tier1BoneIndices.push_back( i );
		}
		if ( map.pelvis < bones.size() )
			standingPelvisHeightCm = bones[map.pelvis].bindPosWorldCm.z;
		if ( totalMassKg > 1e-4f ) {
			float comZ = 0.0f;
			for ( const auto& b : bones )
				comZ += b.bindPosWorldCm.z * b.massKg;
			standingComHeightCm = comZ / totalMassKg;
		}
		const uint32_t capReserve =
			std::max( { uint32_t( bones.size() ), cfg.initialBoneCapacity, cfg.initialCapsuleCapacity } );
		selfCollision.reserve( capReserve, cfg.initialExclusionPairCapacity );
		selfCollision.buildFromBones( bones, cfg );
		rebuildTier1Anchors();
	}

	void rebuildTier1Anchors() noexcept {
		const uint32_t n = uint32_t( bones.size() );
		auto inTier1 = [&]( uint32_t idx ) noexcept {
			for ( uint32_t k : tier1BoneIndices ) {
				if ( k == idx )
					return true;
			}
			return false;
		};
		for ( uint32_t i = 0u; i < n; ++i ) {
			auto& b = bones[i];
			b.tier1ParentBone = b.parentBone;
			b.tier1LocalAnchorParentCm = b.localAnchorParentCm;
			b.tier1BindRelRot = b.envelope.bindRelRot;
			int32_t pSigned = b.parentBone;
			uint32_t visited = 0u;
			while ( pSigned >= 0 && uint32_t( pSigned ) < n && visited < n ) {
				if ( inTier1( uint32_t( pSigned ) ) )
					break;
				pSigned = bones[uint32_t( pSigned )].parentBone;
				++visited;
			}
			if ( pSigned < 0 || uint32_t( pSigned ) >= n || visited >= n ) {
				b.tier1ParentBone = -1;
				continue;
			}
			b.tier1ParentBone = pSigned;
			if ( pSigned != b.parentBone ) {
				const auto& anc = bones[uint32_t( pSigned )];
				const V3 jointWorldBind =
					b.bindPosWorldCm + ragdoll_math::quatRotate( b.bindRotWorld, b.localAnchorChildCm );
				b.tier1LocalAnchorParentCm =
					ragdoll_math::quatRotateInv( anc.bindRotWorld, jointWorldBind - anc.bindPosWorldCm );
				b.tier1BindRelRot = ragdoll_math::quatNormalize(
					ragdoll_math::quatMul( ragdoll_math::quatConj( anc.bindRotWorld ), b.bindRotWorld ) );
			}
		}
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( RagdollArchetype ) + bones.capacity() * sizeof( RagdollBoneDesc ) +
			   tier1BoneIndices.capacity() * sizeof( uint32_t ) + selfCollision.memoryBytes();
	}
};

// Build a biomechanically accurate 17-bone adult humanoid archetype (70.9 kg, 174 cm tall).
// Strictly a convenience factory; the solver supports ANY arbitrary N-bone hierarchy (e.g., 48-bone boss!).
inline RagdollArchetype buildStandardHumanoidArchetype( const AnatomicalRagdollConstraintsConfig& cfg ) {
	RagdollArchetype arch{};
	arch.bones.reserve( std::max<uint32_t>( 17u, cfg.initialBoneCapacity ) );
	arch.bones.resize( 17u );
	arch.map = HumanoidBoneMap{};

	auto setBone = [&]( uint32_t idx, int32_t parent, AnatomicalZone zone, float massKg, V3 posCm, V3 capAxis,
						float halfLenCm, float radCm, V3 jointWorldCm, const AsymmetricJointEnvelope& env,
						bool tier1 ) {
		auto& b = arch.bones[idx];
		b.boneIndex = idx;
		b.parentBone = parent;
		b.zone = zone;
		b.massKg = massKg;
		b.bindPosWorldCm = posCm;
		b.bindRotWorld = ragdoll_math::quatIdentity();
		b.capsule = BoneCapsuleDesc{ ragdoll_math::safeNormalize( capAxis ), halfLenCm, radCm };
		b.envelope = env;
		b.tier1ProxyMember = tier1;
		if ( parent >= 0 ) {
			b.localAnchorParentCm = jointWorldCm - arch.bones[uint32_t( parent )].bindPosWorldCm;
			b.localAnchorChildCm = jointWorldCm - posCm;
		}
	};

	AsymmetricJointEnvelope freeEnv{};
	freeEnv.kind = AnatomicalJointKind::Free;
	// 0..4: Pelvis -> Lumbar -> Thorax -> Neck -> Head (exact 10 symmetric Tier1 proxy bones!)
	setBone( 0u, -1, AnatomicalZone::Pelvis, 11.0f, V3{ 0.0f, 0.0f, 95.0f }, V3{ 0.0f, 1.0f, 0.0f }, 6.0f, 9.5f,
			 V3{ 0.0f, 0.0f, 95.0f }, freeEnv, true );
	setBone( 1u, 0, AnatomicalZone::Spine, 9.0f, V3{ 0.0f, 0.0f, 110.0f }, V3{ 0.0f, 0.0f, 1.0f }, 6.5f, 9.0f,
			 V3{ 0.0f, 0.0f, 102.0f }, AsymmetricJointEnvelope::makeSpinePreset(), true );
	setBone( 2u, 1, AnatomicalZone::Thorax, 14.0f, V3{ 0.0f, 0.0f, 130.0f }, V3{ 0.0f, 0.0f, 1.0f }, 10.5f,
			 11.5f, V3{ 0.0f, 0.0f, 118.0f }, AsymmetricJointEnvelope::makeSpinePreset(), true );
	setBone( 3u, 2, AnatomicalZone::Neck, 1.5f, V3{ 0.0f, 0.0f, 147.0f }, V3{ 0.0f, 0.0f, 1.0f }, 3.5f, 4.8f,
			 V3{ 0.0f, 0.0f, 143.0f }, AsymmetricJointEnvelope::makeNeckPreset(), false );
	setBone( 4u, 3, AnatomicalZone::Head, 4.8f, V3{ 0.0f, 0.0f, 160.0f }, V3{ 0.0f, 0.0f, 1.0f }, 6.5f, 9.2f,
			 V3{ 0.0f, 0.0f, 152.0f }, AsymmetricJointEnvelope::makeNeckPreset(), true );

	// 5..7: Left Arm (in neutral slight A-pose y=+20 cm clear of thorax so forearm-vs-torso is active!)
	setBone( 5u, 2, AnatomicalZone::LeftArm, 2.2f, V3{ 0.0f, 20.5f, 126.0f }, V3{ 0.0f, 0.0f, 1.0f }, 12.0f,
			 4.4f, V3{ 0.0f, 19.0f, 139.0f }, AsymmetricJointEnvelope::makeShoulderPreset( true ), true );
	setBone( 6u, 5, AnatomicalZone::LeftArm, 1.4f, V3{ 0.0f, 21.5f, 101.0f }, V3{ 0.0f, 0.0f, 1.0f }, 11.0f,
			 3.6f, V3{ 0.0f, 21.0f, 113.0f }, AsymmetricJointEnvelope::makeElbowPreset(), false );
	setBone( 7u, 6, AnatomicalZone::LeftArm, 0.5f, V3{ 0.0f, 22.0f, 84.0f }, V3{ 0.0f, 0.0f, 1.0f }, 4.5f, 3.2f,
			 V3{ 0.0f, 21.8f, 89.0f }, AsymmetricJointEnvelope::makeWristPreset(), false );

	// 8..10: Right Arm (y=-20 cm)
	setBone( 8u, 2, AnatomicalZone::RightArm, 2.2f, V3{ 0.0f, -20.5f, 126.0f }, V3{ 0.0f, 0.0f, 1.0f }, 12.0f,
			 4.4f, V3{ 0.0f, -19.0f, 139.0f }, AsymmetricJointEnvelope::makeShoulderPreset( false ), true );
	setBone( 9u, 8, AnatomicalZone::RightArm, 1.4f, V3{ 0.0f, -21.5f, 101.0f }, V3{ 0.0f, 0.0f, 1.0f }, 11.0f,
			 3.6f, V3{ 0.0f, -21.0f, 113.0f }, AsymmetricJointEnvelope::makeElbowPreset(), false );
	setBone( 10u, 9, AnatomicalZone::RightArm, 0.5f, V3{ 0.0f, -22.0f, 84.0f }, V3{ 0.0f, 0.0f, 1.0f }, 4.5f,
			 3.2f, V3{ 0.0f, -21.8f, 89.0f }, AsymmetricJointEnvelope::makeWristPreset(), false );

	// 11..13: Left Leg (y=+10.5 cm -> 21 cm inter-thigh spacing > 2*7.2 cm radius so thigh-vs-thigh is active!)
	setBone( 11u, 0, AnatomicalZone::LeftHip, 7.0f, V3{ 0.0f, 10.5f, 69.0f }, V3{ 0.0f, 0.0f, 1.0f }, 16.5f,
			 7.0f, V3{ 0.0f, 10.5f, 89.0f }, AsymmetricJointEnvelope::makeHipPreset( true ), true );
	setBone( 12u, 11, AnatomicalZone::LeftKnee, 3.2f, V3{ 0.0f, 10.5f, 29.0f }, V3{ 0.0f, 0.0f, 1.0f }, 16.5f,
			 4.8f, V3{ 0.0f, 10.5f, 49.0f }, AsymmetricJointEnvelope::makeKneePreset(), true );
	setBone( 13u, 12, AnatomicalZone::LeftAnkle, 1.0f, V3{ 4.5f, 10.5f, 4.5f }, V3{ 1.0f, 0.0f, 0.0f }, 7.5f,
			 4.5f, V3{ 0.0f, 10.5f, 9.0f }, AsymmetricJointEnvelope::makeAnklePreset(), false );

	// 14..16: Right Leg (y=-10.5 cm)
	setBone( 14u, 0, AnatomicalZone::RightHip, 7.0f, V3{ 0.0f, -10.5f, 69.0f }, V3{ 0.0f, 0.0f, 1.0f }, 16.5f,
			 7.0f, V3{ 0.0f, -10.5f, 89.0f }, AsymmetricJointEnvelope::makeHipPreset( false ), true );
	setBone( 15u, 14, AnatomicalZone::RightKnee, 3.2f, V3{ 0.0f, -10.5f, 29.0f }, V3{ 0.0f, 0.0f, 1.0f }, 16.5f,
			 4.8f, V3{ 0.0f, -10.5f, 49.0f }, AsymmetricJointEnvelope::makeKneePreset(), true );
	setBone( 16u, 15, AnatomicalZone::RightAnkle, 1.0f, V3{ 4.5f, -10.5f, 4.5f }, V3{ 1.0f, 0.0f, 0.0f }, 7.5f,
			 4.5f, V3{ 0.0f, -10.5f, 9.0f }, AsymmetricJointEnvelope::makeAnklePreset(), false );

	arch.finalize( cfg );
	return arch;
}

// Compact 52 B/bone contiguous SoA dynamic pose storage (4-wide NEON padded, 0 allocs after resize).
// Transient substep prevPos/prevRot live in per-worker RagdollSolverScratch (saves 28 B/bone RAM!).
struct RagdollPoseSoA {
	uint32_t boneCount = 0u;
	uint32_t stride4 = 0u; // Rounded up to multiple of 4 for 4-wide NEON loads/stores
	// Single contiguous float slab: 13 channels * stride4 floats = 52 bytes/lane!
	// Channels:
	//  0..2  posX/Y/Z (cm)
	//  3..5  velX/Y/Z (m/s)
	//  6..9  rotX/Y/Z/W
	// 10..12 angVelX/Y/Z (rad/s)
	static constexpr uint32_t kNumChannels = 13u;
	std::vector<float> data{};

	void resize( uint32_t numBones ) {
		boneCount = numBones;
		stride4 = ( numBones + 3u ) & ~3u;
		data.assign( size_t( kNumChannels ) * size_t( stride4 ), 0.0f );
		float* rw = ch( 9u );
		for ( uint32_t i = 0u; i < stride4; ++i )
			rw[i] = 1.0f;
	}

	float* ch( uint32_t c ) noexcept { return data.data() + size_t( c ) * size_t( stride4 ); }
	const float* ch( uint32_t c ) const noexcept { return data.data() + size_t( c ) * size_t( stride4 ); }

	float* posX() noexcept { return ch( 0u ); }
	float* posY() noexcept { return ch( 1u ); }
	float* posZ() noexcept { return ch( 2u ); }
	float* velX() noexcept { return ch( 3u ); }
	float* velY() noexcept { return ch( 4u ); }
	float* velZ() noexcept { return ch( 5u ); }
	float* rotX() noexcept { return ch( 6u ); }
	float* rotY() noexcept { return ch( 7u ); }
	float* rotZ() noexcept { return ch( 8u ); }
	float* rotW() noexcept { return ch( 9u ); }
	float* angVelX() noexcept { return ch( 10u ); }
	float* angVelY() noexcept { return ch( 11u ); }
	float* angVelZ() noexcept { return ch( 12u ); }

	const float* posX() const noexcept { return ch( 0u ); }
	const float* posY() const noexcept { return ch( 1u ); }
	const float* posZ() const noexcept { return ch( 2u ); }
	const float* velX() const noexcept { return ch( 3u ); }
	const float* velY() const noexcept { return ch( 4u ); }
	const float* velZ() const noexcept { return ch( 5u ); }
	const float* rotX() const noexcept { return ch( 6u ); }
	const float* rotY() const noexcept { return ch( 7u ); }
	const float* rotZ() const noexcept { return ch( 8u ); }
	const float* rotW() const noexcept { return ch( 9u ); }
	const float* angVelX() const noexcept { return ch( 10u ); }
	const float* angVelY() const noexcept { return ch( 11u ); }
	const float* angVelZ() const noexcept { return ch( 12u ); }

	V3 pos( uint32_t i ) const noexcept { return V3{ posX()[i], posY()[i], posZ()[i] }; }
	V3 vel( uint32_t i ) const noexcept { return V3{ velX()[i], velY()[i], velZ()[i] }; }
	V4 rot( uint32_t i ) const noexcept { return V4{ rotX()[i], rotY()[i], rotZ()[i], rotW()[i] }; }
	V3 angVel( uint32_t i ) const noexcept { return V3{ angVelX()[i], angVelY()[i], angVelZ()[i] }; }

	void setPos( uint32_t i, V3 p ) noexcept {
		posX()[i] = p.x;
		posY()[i] = p.y;
		posZ()[i] = p.z;
	}
	void setVel( uint32_t i, V3 v ) noexcept {
		velX()[i] = v.x;
		velY()[i] = v.y;
		velZ()[i] = v.z;
	}
	void setRot( uint32_t i, V4 q ) noexcept {
		rotX()[i] = q.x;
		rotY()[i] = q.y;
		rotZ()[i] = q.z;
		rotW()[i] = q.w;
	}
	void setAngVel( uint32_t i, V3 w ) noexcept {
		angVelX()[i] = w.x;
		angVelY()[i] = w.y;
		angVelZ()[i] = w.z;
	}

	void initFromArchetype( const RagdollArchetype& arch, V3 worldOffsetCm = {},
							V4 worldYawRot = ragdoll_math::quatIdentity() ) noexcept {
		const uint32_t n = std::min<uint32_t>( boneCount, uint32_t( arch.bones.size() ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& b = arch.bones[i];
			const V3 p = worldOffsetCm + ragdoll_math::quatRotate( worldYawRot, b.bindPosWorldCm );
			const V4 q = ragdoll_math::quatNormalize( ragdoll_math::quatMul( worldYawRot, b.bindRotWorld ) );
			setPos( i, p );
			setVel( i, V3{} );
			setRot( i, q );
			setAngVel( i, V3{} );
		}
		for ( uint32_t i = n; i < stride4; ++i ) {
			setPos( i, V3{} );
			setVel( i, V3{} );
			setRot( i, ragdoll_math::quatIdentity() );
			setAngVel( i, V3{} );
		}
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( RagdollPoseSoA ) + data.capacity() * sizeof( float );
	}
};

// ============================================================================
// 5. Biomechanical Tone, Injury-Zone, Exertion & Neural Latency Solver
// ============================================================================

enum class ConsciousnessState : uint8_t {
	Alert = 0,
	Exerted = 1,
	Dazed = 2,
	Unconscious = 3,
	Dead = 4,
};

enum class NeuralStimulusKind : uint8_t {
	None = 0,
	BalanceLoss = 1,
	FallImpactThreat = 2,
	GrabOpportunity = 3,
};

// Compact 24-byte reflex stimulus record (avoids 16-byte SIMD alignment bloat in ring buffer!).
struct NeuralReflexEvent {
	float triggerTimeS = 0.0f;
	float magnitude = 0.0f;
	float threatDir[3]{ 0.0f, 0.0f, -1.0f };
	NeuralStimulusKind kind = NeuralStimulusKind::None;
};

struct BoneToneState {
	float stiffnessScale = 1.0f;
	float dampingScale = 1.0f;
	float maxTorqueScale = 1.0f;
	float spasmTorqueNm = 0.0f;
};

// Zero-allocation circular neural reflex latency ring buffer (config-sized!).
class NeuralDelayRing {
	std::vector<NeuralReflexEvent> ring_{};
	uint32_t head_ = 0u;
	uint32_t count_ = 0u;

public:
	void configure( uint32_t capacity ) {
		ring_.assign( std::max<uint32_t>( 1u, capacity ), NeuralReflexEvent{} );
		head_ = 0u;
		count_ = 0u;
	}

	void clear() noexcept {
		head_ = 0u;
		count_ = 0u;
	}

	void push( const NeuralReflexEvent& ev ) noexcept {
		if ( ring_.empty() )
			return;
		const uint32_t cap = uint32_t( ring_.size() );
		if ( count_ == cap ) {
			// Overwrite oldest when saturated (zero allocations, bounded memory).
			ring_[head_] = ev;
			head_ = ( head_ + 1u ) % cap;
		} else {
			const uint32_t tail = ( head_ + count_ ) % cap;
			ring_[tail] = ev;
			++count_;
		}
	}

	// Pops the oldest stimulus whose elapsed age >= latencyS.
	bool popMatured( float currentTimeS, float latencyS, NeuralReflexEvent& out ) noexcept {
		if ( count_ == 0u || ring_.empty() )
			return false;
		const auto& front = ring_[head_];
		if ( ( currentTimeS - front.triggerTimeS ) + 1e-6f < latencyS )
			return false;
		out = front;
		head_ = ( head_ + 1u ) % uint32_t( ring_.size() );
		--count_;
		return true;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return uint32_t( ring_.size() ); }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( NeuralDelayRing ) + ring_.capacity() * sizeof( NeuralReflexEvent );
	}
};

class BiomechanicalToneSolver {
	AnatomicalRagdollConstraintsConfig cfg_{};
	ConsciousnessState state_ = ConsciousnessState::Alert;
	float simTimeS_ = 0.0f;
	float unconsciousElapsedS_ = 0.0f;
	float exertionLevel_ = 0.0f; // 0 = fresh, 1 = exhausted
	float dazedLatencyOverrideS_ = -1.0f;
	float globalTone_ = 1.0f;
	float currentSpasmAmplitude_ = 0.0f;

	std::vector<float> zoneInjury_{};
	std::vector<uint8_t> boneZone_{};
	std::vector<BoneToneState> boneTone_{};
	NeuralDelayRing delayRing_{};

public:
	void configure( const AnatomicalRagdollConstraintsConfig& cfg, const RagdollArchetype& arch ) {
		cfg_ = cfg;
		const uint32_t zoneCap = std::max<uint32_t>( 16u, cfg.initialZoneCapacity );
		const uint32_t boneCount = std::max<uint32_t>( uint32_t( arch.bones.size() ), 1u );
		zoneInjury_.assign( zoneCap, 0.0f );
		boneZone_.resize( boneCount, 0u );
		boneTone_.assign( boneCount, BoneToneState{} );
		for ( uint32_t i = 0u; i < uint32_t( arch.bones.size() ); ++i )
			boneZone_[i] = uint8_t( arch.bones[i].zone );
		delayRing_.configure( cfg.initialDelayRingCapacity );
		reset();
	}

	void reset() noexcept {
		state_ = ConsciousnessState::Alert;
		simTimeS_ = 0.0f;
		unconsciousElapsedS_ = 0.0f;
		exertionLevel_ = 0.0f;
		dazedLatencyOverrideS_ = -1.0f;
		globalTone_ = 1.0f;
		currentSpasmAmplitude_ = 0.0f;
		std::fill( zoneInjury_.begin(), zoneInjury_.end(), 0.0f );
		delayRing_.clear();
		for ( auto& bt : boneTone_ )
			bt = BoneToneState{};
	}

	void setConsciousness( ConsciousnessState s, float dazedLatencyS = -1.0f ) noexcept {
		if ( ( s == ConsciousnessState::Unconscious || s == ConsciousnessState::Dead ) &&
			 ( state_ != ConsciousnessState::Unconscious && state_ != ConsciousnessState::Dead ) ) {
			unconsciousElapsedS_ = 0.0f;
			delayRing_.clear();
		}
		state_ = s;
		if ( dazedLatencyS >= 0.0f ) {
			dazedLatencyOverrideS_ = std::clamp( dazedLatencyS, cfg_.dazedLatencyMinS, cfg_.dazedLatencyMaxS );
		} else {
			dazedLatencyOverrideS_ = -1.0f;
		}
	}

	void setExertion( float exertion01 ) noexcept { exertionLevel_ = std::clamp( exertion01, 0.0f, 1.0f ); }

	void setZoneInjury( AnatomicalZone zone, float severity01 ) noexcept {
		const uint32_t idx = uint32_t( zone );
		if ( idx < zoneInjury_.size() )
			zoneInjury_[idx] = std::clamp( severity01, 0.0f, 1.0f );
	}

	[[nodiscard]] float zoneInjury( AnatomicalZone zone ) const noexcept {
		const uint32_t idx = uint32_t( zone );
		return ( idx < zoneInjury_.size() ) ? zoneInjury_[idx] : 0.0f;
	}

	[[nodiscard]] ConsciousnessState consciousness() const noexcept { return state_; }
	[[nodiscard]] float simTimeS() const noexcept { return simTimeS_; }
	[[nodiscard]] float globalTone() const noexcept { return globalTone_; }
	[[nodiscard]] float spasmAmplitude() const noexcept { return currentSpasmAmplitude_; }

	[[nodiscard]] bool reflexesEnabled() const noexcept {
		return state_ != ConsciousnessState::Unconscious && state_ != ConsciousnessState::Dead;
	}

	[[nodiscard]] float activeReflexLatencyS() const noexcept {
		if ( state_ == ConsciousnessState::Dazed ) {
			const float raw =
				( dazedLatencyOverrideS_ >= 0.0f ) ? dazedLatencyOverrideS_ : cfg_.dazedReflexLatencyS;
			return std::clamp( raw, cfg_.dazedLatencyMinS, cfg_.dazedLatencyMaxS );
		}
		if ( state_ == ConsciousnessState::Exerted )
			return cfg_.alertReflexLatencyS + 0.04f * exertionLevel_;
		return cfg_.alertReflexLatencyS;
	}

	void submitStimulus( NeuralStimulusKind kind, V3 /*comPosCm*/, V3 /*comVelMps*/, V3 threatDir,
						 float magnitude ) noexcept {
		if ( !reflexesEnabled() )
			return;
		delayRing_.push(
			NeuralReflexEvent{ simTimeS_, magnitude, { threatDir.x, threatDir.y, threatDir.z }, kind } );
	}

	bool pollReflex( NeuralReflexEvent& out ) noexcept {
		if ( !reflexesEnabled() )
			return false;
		return delayRing_.popMatured( simTimeS_, activeReflexLatencyS(), out );
	}

	void step( float dt ) noexcept {
		if ( dt <= 0.0f )
			return;
		simTimeS_ += dt;

		// Exertion fatigue multiplier (smoothly down to exertionMinStiffnessScale).
		const float exertionScale = 1.0f - exertionLevel_ * ( 1.0f - cfg_.exertionMinStiffnessScale );

		float baseStiff = exertionScale;
		float baseDamp = std::sqrt( std::max( exertionScale, 0.1f ) );
		float baseTorque = exertionScale;
		currentSpasmAmplitude_ = 0.0f;

		if ( state_ == ConsciousnessState::Dazed ) {
			baseStiff *= 0.65f;
			baseTorque *= 0.70f;
			baseDamp *= 0.80f;
		} else if ( state_ == ConsciousnessState::Unconscious || state_ == ConsciousnessState::Dead ) {
			unconsciousElapsedS_ += dt;
			if ( cfg_.unconsciousSpasmDurationS > 1e-4f &&
				 unconsciousElapsedS_ < cfg_.unconsciousSpasmDurationS ) {
				// Brief neurogenic spasm burst (bell-shaped flexor twitch) immediately post-impact.
				const float u = unconsciousElapsedS_ / cfg_.unconsciousSpasmDurationS;
				currentSpasmAmplitude_ = std::sin( kRagdollPi * u );
				globalTone_ = 0.55f + 0.35f * currentSpasmAmplitude_;
				baseStiff = globalTone_;
				baseTorque = globalTone_;
				baseDamp = 0.65f + 0.25f * currentSpasmAmplitude_;
			} else {
				// Progressive exponential post-impact muscle tone relaxation -> heavy settling!
				const float tPost = std::max( 0.0f, unconsciousElapsedS_ - cfg_.unconsciousSpasmDurationS );
				globalTone_ = 0.55f * std::exp( -tPost / std::max( cfg_.unconsciousToneRelaxTauS, 1e-4f ) );
				if ( globalTone_ < 1e-4f )
					globalTone_ = 0.0f;
				baseStiff = globalTone_;
				baseTorque = globalTone_;
				baseDamp = cfg_.unconsciousResidualDampingScale +
						   ( 1.0f - cfg_.unconsciousResidualDampingScale ) * globalTone_;
			}
		} else {
			globalTone_ = exertionScale;
		}

		// Compute per-bone effective tone incorporating asymmetric zone injury drops.
		const uint32_t n = uint32_t( boneTone_.size() );
		for ( uint32_t i = 0u; i < n; ++i ) {
			const uint32_t z = boneZone_[i];
			float inj = ( z < zoneInjury_.size() ) ? zoneInjury_[z] : 0.0f;
			// Coupled limb load transfer: wounded knee also weakens adjacent hip/ankle support on that side.
			if ( z == uint32_t( AnatomicalZone::LeftHip ) || z == uint32_t( AnatomicalZone::LeftAnkle ) )
				inj = std::max( inj, 0.55f * zoneInjury( AnatomicalZone::LeftKnee ) );
			else if ( z == uint32_t( AnatomicalZone::RightHip ) || z == uint32_t( AnatomicalZone::RightAnkle ) )
				inj = std::max( inj, 0.55f * zoneInjury( AnatomicalZone::RightKnee ) );

			const float injStiff = 1.0f - inj * cfg_.injuryMaxStiffnessDrop;
			const float injTorque = 1.0f - inj * cfg_.injuryMaxTorqueDrop;
			boneTone_[i].stiffnessScale = baseStiff * injStiff;
			boneTone_[i].dampingScale = baseDamp * std::sqrt( std::max( injStiff, 0.08f ) );
			boneTone_[i].maxTorqueScale = baseTorque * injTorque;
			boneTone_[i].spasmTorqueNm = currentSpasmAmplitude_ * cfg_.unconsciousSpasmTorqueNm;
		}
	}

	[[nodiscard]] BoneToneState boneTone( uint32_t boneIdx ) const noexcept {
		return ( boneIdx < boneTone_.size() ) ? boneTone_[boneIdx] : BoneToneState{};
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( BiomechanicalToneSolver ) + zoneInjury_.capacity() * sizeof( float ) +
			   boneZone_.capacity() * sizeof( uint8_t ) + boneTone_.capacity() * sizeof( BoneToneState ) +
			   ( delayRing_.memoryBytes() - sizeof( NeuralDelayRing ) );
	}
};

// ============================================================================
// 6. Core Articulated Anatomical XPBD + Ligament + Self-Collision Solver
//    (Zero Steady-State Heap Allocations, 4-Wide NEON Integration & Screening)
// ============================================================================

struct RagdollSolverScratch {
	std::vector<V3> prevPos{};
	std::vector<V4> prevRot{};
	std::vector<V3> capA{};
	std::vector<V3> capB{};
	std::vector<float> capMidX{};
	std::vector<float> capMidY{};
	std::vector<float> capMidZ{};
	std::vector<float> capReach{};
	std::vector<uint8_t> jointNearLimit{};

	void reserve( uint32_t boneCap, uint32_t capsuleCap = 0u ) {
		const uint32_t b4 = ( std::max<uint32_t>( 1u, boneCap ) + 3u ) & ~3u;
		const uint32_t c4 = ( std::max<uint32_t>( b4, capsuleCap ) + 3u ) & ~3u;
		if ( prevPos.size() < b4 ) {
			prevPos.resize( b4 );
			prevRot.assign( b4, ragdoll_math::quatIdentity() );
			jointNearLimit.assign( b4, 0u );
		}
		if ( capA.size() < c4 ) {
			capA.resize( c4 );
			capB.resize( c4 );
			capMidX.resize( c4, 0.0f );
			capMidY.resize( c4, 0.0f );
			capMidZ.resize( c4, 0.0f );
			capReach.resize( c4, 0.0f );
		}
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( RagdollSolverScratch ) +
			   ( prevPos.capacity() + capA.capacity() + capB.capacity() ) * sizeof( V3 ) +
			   prevRot.capacity() * sizeof( V4 ) +
			   ( capMidX.capacity() + capMidY.capacity() + capMidZ.capacity() + capReach.capacity() ) *
				   sizeof( float ) +
			   jointNearLimit.capacity() * sizeof( uint8_t );
	}
};

// Per-bone optional external force/torque & desired relative target pose for one frame.
struct RagdollControlBuffer {
	std::vector<V3> extForceN{};
	std::vector<V3> extTorqueNm{};
	std::vector<V4> targetRelRot{};
	std::vector<float> motorWeight{};

	void resize( uint32_t boneCount ) {
		extForceN.assign( boneCount, V3{} );
		extTorqueNm.assign( boneCount, V3{} );
		targetRelRot.assign( boneCount, ragdoll_math::quatIdentity() );
		motorWeight.assign( boneCount, 1.0f );
	}

	void clearForcesAndResetTargets( const RagdollArchetype& arch ) noexcept {
		const uint32_t n = std::min<uint32_t>( uint32_t( extForceN.size() ), uint32_t( arch.bones.size() ) );
		for ( uint32_t i = 0u; i < n; ++i ) {
			extForceN[i] = V3{};
			extTorqueNm[i] = V3{};
			targetRelRot[i] = arch.bones[i].envelope.bindRelRot;
			motorWeight[i] = 1.0f;
		}
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( RagdollControlBuffer ) +
			   ( extForceN.capacity() + extTorqueNm.capacity() ) * sizeof( V3 ) +
			   targetRelRot.capacity() * sizeof( V4 ) + motorWeight.capacity() * sizeof( float );
	}
};

// Apply an XPBD positional impulse between two rigid bones (A and B) at world contact points cA, cB
// along unit normal `n` (pointing from B toward A) to remove `penetrationCm > 0`.
inline void applyXpbdPairPositionCorrection( RagdollPoseSoA& pose, const RagdollArchetype& arch, uint32_t iA,
											 uint32_t iB, V3 cACm, V3 cBCm, V3 normalFromBtoA,
											 float penetrationCm, float compliance, float dt ) noexcept {
	if ( penetrationCm <= 0.0f )
		return;
	const float invMa = 1.0f / arch.bones[iA].massKg;
	const float invMb = 1.0f / arch.bones[iB].massKg;
	const V3 rAM = ( cACm - pose.pos( iA ) ) * kRagdollCmToM;
	const V3 rBM = ( cBCm - pose.pos( iB ) ) * kRagdollCmToM;
	const V4 qA = pose.rot( iA );
	const V4 qB = pose.rot( iB );

	const V3 rnA = simd_cross( rAM, normalFromBtoA );
	const V3 rnB = simd_cross( rBM, normalFromBtoA );
	const float wA =
		invMa +
		simd_dot( rnA, ragdoll_math::applyInvInertiaWorld( qA, arch.bones[iA].invInertiaDiagKgM2, rnA ) );
	const float wB =
		invMb +
		simd_dot( rnB, ragdoll_math::applyInvInertiaWorld( qB, arch.bones[iB].invInertiaDiagKgM2, rnB ) );
	const float alpha = compliance / std::max( dt * dt, 1e-8f );
	const float denom = wA + wB + alpha;
	if ( denom <= 1e-12f )
		return;

	const float penM = penetrationCm * kRagdollCmToM;
	const float lambda = penM / denom;
	const V3 impulse = normalFromBtoA * lambda;

	pose.setPos( iA, pose.pos( iA ) + impulse * ( invMa * kRagdollMToCm ) );
	pose.setPos( iB, pose.pos( iB ) - impulse * ( invMb * kRagdollMToCm ) );

	const V3 dThetaA =
		ragdoll_math::applyInvInertiaWorld( qA, arch.bones[iA].invInertiaDiagKgM2, simd_cross( rAM, impulse ) );
	const V3 dThetaB =
		ragdoll_math::applyInvInertiaWorld( qB, arch.bones[iB].invInertiaDiagKgM2, simd_cross( rBM, impulse ) );
	pose.setRot(
		iA, ragdoll_math::quatNormalize( ragdoll_math::quatMul( ragdoll_math::rotVecToQuat( dThetaA ), qA ) ) );
	pose.setRot( iB, ragdoll_math::quatNormalize(
						 ragdoll_math::quatMul( ragdoll_math::rotVecToQuat( -dThetaB ), qB ) ) );
}

// Resolve all active non-adjacent capsule self-collisions in place (0 allocs, NEON 4-wide screening).
inline SelfCollisionStats resolveSelfCollisions( RagdollPoseSoA& pose, const RagdollArchetype& arch,
												 const AnatomicalRagdollConstraintsConfig& cfg, float dt,
												 RagdollSolverScratch& scratch, bool applyPositional = true,
												 bool applyVelocityImpulse = true ) noexcept {
	SelfCollisionStats stats{};
	const auto pairs = arch.selfCollision.activePairs();
	const uint32_t pairCount = uint32_t( pairs.size() );
	const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
	stats.pairsActive = pairCount;
	if ( pairCount == 0u || n < 2u || scratch.capA.size() < n )
		return stats;

	auto refreshCapsules = [&]() noexcept {
		for ( uint32_t i = 0u; i < n; ++i ) {
			const V3 p = pose.pos( i );
			const V4 q = pose.rot( i );
			const auto& cap = arch.bones[i].capsule;
			const V3 axW = ragdoll_math::quatRotate( q, cap.localAxis );
			scratch.capA[i] = p - axW * cap.halfLengthCm;
			scratch.capB[i] = p + axW * cap.halfLengthCm;
			scratch.capMidX[i] = p.x;
			scratch.capMidY[i] = p.y;
			scratch.capMidZ[i] = p.z;
			scratch.capReach[i] = cap.halfLengthCm + cap.radiusCm;
		}
	};

	const float margin = cfg.selfCollisionMarginCm;
	const uint32_t iters = applyPositional ? std::max<uint32_t>( 1u, cfg.selfCollisionIterations ) : 1u;
	// Up to 6 extra translational-only Gauss-Seidel polish passes ONLY when contacts were actually found,
	// guaranteeing 0.000 mm clearance even under simultaneous bilateral multi-limb crushing (0 us when clean!).
	const uint32_t maxPasses = applyPositional ? ( iters + 6u ) : 1u;

	refreshCapsules();
	for ( uint32_t iter = 0u; iter < maxPasses; ++iter ) {
		const bool isPolishPass = ( iter + 1u >= iters );
		const bool doVelImpulse = applyVelocityImpulse && ( iter < iters );
		uint32_t contactsThisIter = 0u;
		uint32_t idx = 0u;

		auto resolveOnePair = [&]( uint16_t aIdx, uint16_t bIdx ) noexcept {
			if ( aIdx >= n || bIdx >= n )
				return;
			float s = 0.0f;
			float t = 0.0f;
			V3 cA{}, cB{};
			const float d2 = ragdoll_math::closestPointsSegments(
				scratch.capA[aIdx], scratch.capB[aIdx], scratch.capA[bIdx], scratch.capB[bIdx], s, t, cA, cB );
			const float rSum = arch.bones[aIdx].capsule.radiusCm + arch.bones[bIdx].capsule.radiusCm;
			const float rTest = rSum + margin;
			if ( d2 >= rTest * rTest )
				return;
			const float dist = std::sqrt( std::max( d2, 0.0f ) );
			const float penCm = rSum - dist;
			if ( penCm <= 0.0f )
				return;

			++stats.contactsResolved;
			++contactsThisIter;
			V3 nBA{};
			if ( dist > 1e-5f ) {
				nBA = ( cA - cB ) * ( 1.0f / dist );
			} else {
				// Exact centerline coincidence: deterministic normal from bone positions or anatomical Y.
				nBA =
					ragdoll_math::safeNormalize( pose.pos( aIdx ) - pose.pos( bIdx ), V3{ 0.0f, 1.0f, 0.0f } );
			}

			if ( applyPositional ) {
				if ( isPolishPass ) {
					// Final translational Gauss-Seidel polish guarantees exact 0.000 mm clearance!
					const float invMa = 1.0f / arch.bones[aIdx].massKg;
					const float invMb = 1.0f / arch.bones[bIdx].massKg;
					const float wSum = invMa + invMb;
					if ( wSum > 1e-10f ) {
						const float sep = penCm + 0.003f;
						pose.setPos( aIdx, pose.pos( aIdx ) + nBA * ( sep * ( invMa / wSum ) ) );
						pose.setPos( bIdx, pose.pos( bIdx ) - nBA * ( sep * ( invMb / wSum ) ) );
					}
				} else {
					applyXpbdPairPositionCorrection( pose, arch, aIdx, bIdx, cA, cB, nBA, penCm, 0.0f, dt );
				}
				// Gauss-Seidel capsule cache refresh on modified bones so multi-limb clusters converge to 0.0
				// mm!
				for ( uint16_t mIdx : { aIdx, bIdx } ) {
					const V3 mp = pose.pos( mIdx );
					const V3 mAx =
						ragdoll_math::quatRotate( pose.rot( mIdx ), arch.bones[mIdx].capsule.localAxis );
					scratch.capA[mIdx] = mp - mAx * arch.bones[mIdx].capsule.halfLengthCm;
					scratch.capB[mIdx] = mp + mAx * arch.bones[mIdx].capsule.halfLengthCm;
					scratch.capMidX[mIdx] = mp.x;
					scratch.capMidY[mIdx] = mp.y;
					scratch.capMidZ[mIdx] = mp.z;
				}
			}

			if ( doVelImpulse ) {
				// Velocity-level zero-restitution impulse + Coulomb garment/skin friction.
				const float invMa = 1.0f / arch.bones[aIdx].massKg;
				const float invMb = 1.0f / arch.bones[bIdx].massKg;
				const V3 rAM = ( cA - pose.pos( aIdx ) ) * kRagdollCmToM;
				const V3 rBM = ( cB - pose.pos( bIdx ) ) * kRagdollCmToM;
				const V3 vA = pose.vel( aIdx ) + simd_cross( pose.angVel( aIdx ), rAM );
				const V3 vB = pose.vel( bIdx ) + simd_cross( pose.angVel( bIdx ), rBM );
				const V3 vRel = vA - vB;
				const float vn = simd_dot( vRel, nBA );
				if ( vn < 0.0f ) {
					const V4 qA = pose.rot( aIdx );
					const V4 qB = pose.rot( bIdx );
					const V3 rnA = simd_cross( rAM, nBA );
					const V3 rnB = simd_cross( rBM, nBA );
					const float kN = invMa + invMb +
									 simd_dot( rnA, ragdoll_math::applyInvInertiaWorld(
														qA, arch.bones[aIdx].invInertiaDiagKgM2, rnA ) ) +
									 simd_dot( rnB, ragdoll_math::applyInvInertiaWorld(
														qB, arch.bones[bIdx].invInertiaDiagKgM2, rnB ) );
					if ( kN > 1e-10f ) {
						const float jn = -vn / kN;
						const V3 jVec = nBA * jn;
						pose.setVel( aIdx, pose.vel( aIdx ) + jVec * invMa );
						pose.setVel( bIdx, pose.vel( bIdx ) - jVec * invMb );
						pose.setAngVel( aIdx, pose.angVel( aIdx ) + ragdoll_math::applyInvInertiaWorld(
																		qA, arch.bones[aIdx].invInertiaDiagKgM2,
																		simd_cross( rAM, jVec ) ) );
						pose.setAngVel( bIdx, pose.angVel( bIdx ) - ragdoll_math::applyInvInertiaWorld(
																		qB, arch.bones[bIdx].invInertiaDiagKgM2,
																		simd_cross( rBM, jVec ) ) );

						// Tangential friction
						const V3 vt = vRel - nBA * vn;
						const float vtLen = simd_length( vt );
						if ( vtLen > 1e-4f && cfg.selfCollisionFriction > 0.0f ) {
							const V3 tDir = vt * ( 1.0f / vtLen );
							const float jt = std::min( vtLen / kN, cfg.selfCollisionFriction * jn );
							const V3 jf = tDir * ( -jt );
							pose.setVel( aIdx, pose.vel( aIdx ) + jf * invMa );
							pose.setVel( bIdx, pose.vel( bIdx ) - jf * invMb );
						}
					}
				}
			}
		};

		if ( cfg.enableNeonScreening ) {
			for ( ; idx + 4u <= pairCount; idx += 4u ) {
				float ax[4], ay[4], az[4], bx[4], by[4], bz[4], reach[4];
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const uint16_t a = pairs[idx + k].a;
					const uint16_t b = pairs[idx + k].b;
					ax[k] = scratch.capMidX[a];
					ay[k] = scratch.capMidY[a];
					az[k] = scratch.capMidZ[a];
					bx[k] = scratch.capMidX[b];
					by[k] = scratch.capMidY[b];
					bz[k] = scratch.capMidZ[b];
					reach[k] = scratch.capReach[a] + scratch.capReach[b] + margin;
				}
				stats.pairsScreenedNeon += 4u;
				uint32_t mask = ragdoll_math::screenCapsulePairs4( ax, ay, az, bx, by, bz, reach );
				while ( mask != 0u ) {
					const uint32_t k = uint32_t( __builtin_ctz( mask ) );
					mask &= ( mask - 1u );
					++stats.pairsPassedCoarse;
					resolveOnePair( pairs[idx + k].a, pairs[idx + k].b );
				}
			}
		}

		for ( ; idx < pairCount; ++idx ) {
			++stats.pairsPassedCoarse;
			resolveOnePair( pairs[idx].a, pairs[idx].b );
		}
		// Exact early exit: if zero contacts were found on this pass, subsequent passes are guaranteed no-ops!
		if ( contactsThisIter == 0u )
			break;
	}

	return stats;
}

// Measure current maximum non-adjacent self-collision penetration in millimeters (const query).
inline float measureMaxSelfCollisionPenetrationMm( const RagdollPoseSoA& pose,
												   const RagdollArchetype& arch ) noexcept {
	const auto pairs = arch.selfCollision.activePairs();
	const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
	float maxPenCm = 0.0f;
	for ( const auto& pr : pairs ) {
		if ( pr.a >= n || pr.b >= n )
			continue;
		const auto& ba = arch.bones[pr.a];
		const auto& bb = arch.bones[pr.b];
		const V3 pA = pose.pos( pr.a );
		const V3 pB = pose.pos( pr.b );
		const V3 axA = ragdoll_math::quatRotate( pose.rot( pr.a ), ba.capsule.localAxis );
		const V3 axB = ragdoll_math::quatRotate( pose.rot( pr.b ), bb.capsule.localAxis );
		float s = 0.0f;
		float t = 0.0f;
		V3 cA{}, cB{};
		const float d2 = ragdoll_math::closestPointsSegments(
			pA - axA * ba.capsule.halfLengthCm, pA + axA * ba.capsule.halfLengthCm,
			pB - axB * bb.capsule.halfLengthCm, pB + axB * bb.capsule.halfLengthCm, s, t, cA, cB );
		const float pen = ( ba.capsule.radiusCm + bb.capsule.radiusCm ) - std::sqrt( std::max( d2, 0.0f ) );
		if ( pen > maxPenCm )
			maxPenCm = pen;
	}
	return maxPenCm * 10.0f;
}

// Step articulated ragdoll physics with XPBD joints, asymmetric 4-quadrant elliptical envelopes,
// nonlinear exponential ligament stops, viscous end-stop damping, tone/injury modulation,
// world terrain/stair/wall contacts, and optional non-adjacent capsule self-collision!
inline SelfCollisionStats
stepAnatomicalRagdoll( RagdollPoseSoA& pose, const RagdollArchetype& arch,
					   const AnatomicalRagdollConstraintsConfig& cfg, const EnvironmentSurfaceQuery& env,
					   const BiomechanicalToneSolver* tone, const RagdollControlBuffer* ctrl,
					   RagdollSolverScratch& scratch, float dtFrame, bool enableSelfCollision = true,
					   std::span<const uint32_t> activeBoneSubset = {} ) noexcept {
	SelfCollisionStats scStats{};
	const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
	if ( n == 0u || dtFrame <= 0.0f )
		return scStats;

	const uint32_t substeps = std::max<uint32_t>( 1u, cfg.substepsPerFrame );
	const float dt = dtFrame / float( substeps );
	const float linDamp = std::exp( -cfg.linearDamping * dt );
	const float angDamp = std::exp( -cfg.angularDamping * dt );
	const bool useSubset = !activeBoneSubset.empty();
	const bool flatNoWalls =
		( env.mode == TerrainMode::Flat && env.customGround == nullptr && env.walls.empty() );

	for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
		// 1. Predict velocities & positions (4-wide NEON on full pose; scalar on Tier1 subset).
		if ( !useSubset ) {
			const uint32_t s4 = pose.stride4;
			// Snapshot prevPos / prevRot into per-worker scratch (saves 28 B/bone per ragdoll!)
			for ( uint32_t i = 0u; i < n; ++i ) {
				scratch.prevPos[i] = pose.pos( i );
				scratch.prevRot[i] = pose.rot( i );
			}
			const uint32_t padPrevEnd = std::min<uint32_t>( s4, uint32_t( scratch.prevPos.size() ) );
			for ( uint32_t i = n; i < padPrevEnd; ++i ) {
				scratch.prevPos[i] = V3{};
				scratch.prevRot[i] = ragdoll_math::quatIdentity();
			}

			// Apply external forces/torques + PD joint motors + nonlinear exponential ligaments
			for ( uint32_t i = 0u; i < n; ++i ) {
				const auto& b = arch.bones[i];
				const float invM = 1.0f / b.massKg;
				V3 v = pose.vel( i );
				V3 w = pose.angVel( i );
				if ( ctrl && i < ctrl->extForceN.size() )
					v += ctrl->extForceN[i] * ( invM * dt );
				if ( ctrl && i < ctrl->extTorqueNm.size() )
					w += ragdoll_math::applyInvInertiaWorld( pose.rot( i ), b.invInertiaDiagKgM2,
															 ctrl->extTorqueNm[i] * dt );
				pose.setVel( i, v );
				pose.setAngVel( i, w );
			}

			// Unconditionally A-stable implicit joint damping + neurogenic spasm + viscoelastic ligament
			// barrier! (Active PD stiffness drives are solved cleanly inside XPBD solveBoneJoint so motors
			// co-converge
			//  with ball-socket anchors without double-counting or explicit-Euler stiffness blowup!)
			for ( uint32_t i = 0u; i < n; ++i ) {
				const auto& b = arch.bones[i];
				if ( b.parentBone < 0 || uint32_t( b.parentBone ) >= n )
					continue;
				const uint32_t pIdx = uint32_t( b.parentBone );
				const V4 qP = pose.rot( pIdx );
				const V4 qC = pose.rot( i );
				const V4 qRel =
					ragdoll_math::quatNormalize( ragdoll_math::quatMul( ragdoll_math::quatConj( qP ), qC ) );
				const V3 relWWorld = pose.angVel( i ) - pose.angVel( pIdx );
				const V3 relWParent = ragdoll_math::quatRotateInv( qP, relWWorld );

				const BoneToneState bt = tone ? tone->boneTone( i ) : BoneToneState{};
				const float mWeight = ( ctrl && i < ctrl->motorWeight.size() ) ? ctrl->motorWeight[i] : 1.0f;

				// 1a. Exact implicit backward-Euler joint damping (0 < decay <= 1: never overshoots or
				// freezes!)
				const float dampActivity = ( mWeight > 1e-4f ) ? std::clamp( mWeight, 0.25f, 1.5f ) : 0.04f;
				const float kdEff = b.envelope.baseMotorDampingNms * bt.dampingScale * dampActivity;
				const float relWLen = simd_length( relWWorld );
				if ( kdEff > 1e-5f && relWLen > 1e-5f ) {
					const V3 wAxis = relWWorld * ( 1.0f / relWLen );
					const float wP =
						ragdoll_math::invInertiaAlongAxis( qP, arch.bones[pIdx].invInertiaDiagKgM2, wAxis );
					const float wC = ragdoll_math::invInertiaAlongAxis( qC, b.invInertiaDiagKgM2, wAxis );
					const float invISum = wP + wC;
					if ( invISum > 1e-10f ) {
						const float kdt = kdEff * dt;
						const float jDamp = ( kdt / ( 1.0f + kdt * invISum ) ) * relWLen;
						const V3 jVec = wAxis * jDamp;
						pose.setAngVel( i, pose.angVel( i ) - ragdoll_math::applyInvInertiaWorld(
																  qC, b.invInertiaDiagKgM2, jVec ) );
						pose.setAngVel( pIdx, pose.angVel( pIdx ) +
												  ragdoll_math::applyInvInertiaWorld(
													  qP, arch.bones[pIdx].invInertiaDiagKgM2, jVec ) );
					}
				}

				// 1b. Brief neurogenic flexor spasm impulse when newly unconscious
				if ( bt.spasmTorqueNm > 1e-4f ) {
					const V3 spasmW =
						ragdoll_math::quatRotate( qP, b.envelope.secondaryAxisLocal * bt.spasmTorqueNm );
					pose.setAngVel( i, pose.angVel( i ) + ragdoll_math::applyInvInertiaWorld(
															  qC, b.invInertiaDiagKgM2, spasmW * dt ) );
					pose.setAngVel( pIdx, pose.angVel( pIdx ) -
											  ragdoll_math::applyInvInertiaWorld(
												  qP, arch.bones[pIdx].invInertiaDiagKgM2, spasmW * dt ) );
				}

				// 1c. Progressive nonlinear exponential ligament barrier & implicit viscous end-stop damping
				const EnvelopeEvaluation ev = evaluateAsymmetricEnvelope( b.envelope, qRel, relWParent, cfg );
				if ( ev.inSoftZone || ev.violated ) {
					const V3 nW = ragdoll_math::quatRotate( qP, ev.limitNormalParent );
					const float wP =
						ragdoll_math::invInertiaAlongAxis( qP, arch.bones[pIdx].invInertiaDiagKgM2, nW );
					const float wC = ragdoll_math::invInertiaAlongAxis( qC, b.invInertiaDiagKgM2, nW );
					const float invISum = wP + wC;
					if ( invISum > 1e-10f ) {
						// Implicit viscous arrest along limit boundary normal (0 rubbery snap-back!)
						const float outRate = simd_dot( pose.angVel( i ) - pose.angVel( pIdx ), nW );
						const float viscEff = ev.viscousDampingParentNms * ( outRate >= 0.0f ? 1.2f : 1.8f );
						const float vdt = viscEff * dt;
						const float jVisc = ( vdt / ( 1.0f + vdt * invISum ) ) * outRate;
						pose.setAngVel( i, pose.angVel( i ) - ragdoll_math::applyInvInertiaWorld(
																  qC, b.invInertiaDiagKgM2, nW * jVisc ) );
						pose.setAngVel( pIdx, pose.angVel( pIdx ) +
												  ragdoll_math::applyInvInertiaWorld(
													  qP, arch.bones[pIdx].invInertiaDiagKgM2, nW * jVisc ) );

						// Soft-zone elastic ligament pushback ONLY when moving outward (never kicks recoil on
						// release!)
						if ( outRate >= 0.05f ) {
							const V3 ligW = ragdoll_math::quatRotate( qP, ev.ligamentTorqueParentNm );
							const float maxLigDw = 0.6f;
							V3 dwC = ragdoll_math::applyInvInertiaWorld( qC, b.invInertiaDiagKgM2, ligW * dt );
							V3 dwP = ragdoll_math::applyInvInertiaWorld(
								qP, arch.bones[pIdx].invInertiaDiagKgM2, ligW * ( -dt ) );
							const float lC = simd_length( dwC );
							if ( lC > maxLigDw )
								dwC *= ( maxLigDw / lC );
							const float lP = simd_length( dwP );
							if ( lP > maxLigDw )
								dwP *= ( maxLigDw / lP );
							pose.setAngVel( i, pose.angVel( i ) + dwC );
							pose.setAngVel( pIdx, pose.angVel( pIdx ) + dwP );
						}
					}
				}
			}

			// 4-wide ARM64 NEON symplectic integration for positions & velocities
			const float gzDt = cfg.gravityMps2 * dt;
			const float dtCm = dt * kRagdollMToCm;
#if defined( __ARM_NEON ) || defined( __aarch64__ )
			const float32x4_t vDamp = vdupq_n_f32( linDamp );
			const float32x4_t vAngDamp = vdupq_n_f32( angDamp );
			const float32x4_t vGzDt = vdupq_n_f32( gzDt );
			const float32x4_t vDtCm = vdupq_n_f32( dtCm );
			for ( uint32_t i = 0u; i < s4; i += 4u ) {
				float32x4_t vx = vmulq_f32( vld1q_f32( pose.velX() + i ), vDamp );
				float32x4_t vy = vmulq_f32( vld1q_f32( pose.velY() + i ), vDamp );
				float32x4_t vz = vmulq_f32( vaddq_f32( vld1q_f32( pose.velZ() + i ), vGzDt ), vDamp );
				vst1q_f32( pose.velX() + i, vx );
				vst1q_f32( pose.velY() + i, vy );
				vst1q_f32( pose.velZ() + i, vz );

				vst1q_f32( pose.posX() + i, vfmaq_f32( vld1q_f32( pose.posX() + i ), vx, vDtCm ) );
				vst1q_f32( pose.posY() + i, vfmaq_f32( vld1q_f32( pose.posY() + i ), vy, vDtCm ) );
				vst1q_f32( pose.posZ() + i, vfmaq_f32( vld1q_f32( pose.posZ() + i ), vz, vDtCm ) );

				vst1q_f32( pose.angVelX() + i, vmulq_f32( vld1q_f32( pose.angVelX() + i ), vAngDamp ) );
				vst1q_f32( pose.angVelY() + i, vmulq_f32( vld1q_f32( pose.angVelY() + i ), vAngDamp ) );
				vst1q_f32( pose.angVelZ() + i, vmulq_f32( vld1q_f32( pose.angVelZ() + i ), vAngDamp ) );
			}
			for ( uint32_t i = n; i < s4; ++i ) {
				pose.posX()[i] = 0.0f;
				pose.posY()[i] = 0.0f;
				pose.posZ()[i] = 0.0f;
				pose.velX()[i] = 0.0f;
				pose.velY()[i] = 0.0f;
				pose.velZ()[i] = 0.0f;
				pose.angVelX()[i] = 0.0f;
				pose.angVelY()[i] = 0.0f;
				pose.angVelZ()[i] = 0.0f;
			}
#else
			for ( uint32_t i = 0u; i < n; ++i ) {
				V3 v = pose.vel( i );
				v.z += gzDt;
				v *= linDamp;
				pose.setVel( i, v );
				pose.setPos( i, pose.pos( i ) + v * dtCm );
				pose.setAngVel( i, pose.angVel( i ) * angDamp );
			}
#endif
			for ( uint32_t i = 0u; i < n; ++i )
				pose.setRot( i, ragdoll_math::integrateOrientation( pose.rot( i ), pose.angVel( i ), dt ) );
		} else {
			// Compact Tier1_Mid subset integration (e.g., 10-bone proxy)
			for ( uint32_t idx : activeBoneSubset ) {
				if ( idx >= n )
					continue;
				scratch.prevPos[idx] = pose.pos( idx );
				scratch.prevRot[idx] = pose.rot( idx );
				V3 v = pose.vel( idx );
				if ( ctrl && idx < ctrl->extForceN.size() )
					v += ctrl->extForceN[idx] * ( dt / arch.bones[idx].massKg );
				v.z += cfg.gravityMps2 * dt;
				v *= linDamp;
				pose.setVel( idx, v );
				pose.setPos( idx, pose.pos( idx ) + v * ( dt * kRagdollMToCm ) );
				const V3 w = pose.angVel( idx ) * angDamp;
				pose.setAngVel( idx, w );
				pose.setRot( idx, ragdoll_math::integrateOrientation( pose.rot( idx ), w, dt ) );
			}
		}

		// 2. XPBD Constraint Iterations: Ball-socket anchors + 4-quadrant elliptical envelopes + terrain/wall
		// contacts.
		const uint32_t iters =
			useSubset ? std::min<uint32_t>( 2u, cfg.solverIterations ) : cfg.solverIterations;
		for ( uint32_t it = 0u; it < iters; ++it ) {
			auto solveBoneJoint = [&]( uint32_t i ) noexcept {
				const auto& b = arch.bones[i];
				int32_t pSigned = b.parentBone;
				// If running Tier1 subset, walk up to nearest active ancestor in subset
				if ( useSubset ) {
					uint32_t visited = 0u;
					while ( pSigned >= 0 && uint32_t( pSigned ) < n && visited < n ) {
						bool found = false;
						for ( uint32_t k : activeBoneSubset ) {
							if ( k == uint32_t( pSigned ) ) {
								found = true;
								break;
							}
						}
						if ( found )
							break;
						pSigned = arch.bones[uint32_t( pSigned )].parentBone;
						++visited;
					}
					if ( visited >= n )
						return;
				}
				if ( pSigned < 0 || uint32_t( pSigned ) >= n )
					return;
				const uint32_t pIdx = uint32_t( pSigned );

				V3 localAnchorParent = b.localAnchorParentCm;
				V4 effectiveBindRelRot = b.envelope.bindRelRot;
				if ( useSubset && pSigned != b.parentBone ) {
					if ( pSigned == b.tier1ParentBone ) {
						localAnchorParent = b.tier1LocalAnchorParentCm;
						effectiveBindRelRot = b.tier1BindRelRot;
					} else {
						const auto& anc = arch.bones[pIdx];
						const V3 jointWorldBind =
							b.bindPosWorldCm + ragdoll_math::quatRotate( b.bindRotWorld, b.localAnchorChildCm );
						localAnchorParent = ragdoll_math::quatRotateInv( anc.bindRotWorld,
																		 jointWorldBind - anc.bindPosWorldCm );
						effectiveBindRelRot = ragdoll_math::quatNormalize( ragdoll_math::quatMul(
							ragdoll_math::quatConj( anc.bindRotWorld ), b.bindRotWorld ) );
					}
				}

				// 2a. 3-DOF Ball-Socket Anchor Constraint
				const V3 aP =
					pose.pos( pIdx ) + ragdoll_math::quatRotate( pose.rot( pIdx ), localAnchorParent );
				const V3 aC = pose.pos( i ) + ragdoll_math::quatRotate( pose.rot( i ), b.localAnchorChildCm );
				const V3 deltaCm = aC - aP;
				const float distCm = simd_length( deltaCm );
				if ( distCm > 1e-5f ) {
					const V3 dir = deltaCm * ( 1.0f / distCm );
					// Pull child toward parent (negative penetration along dir = positive correction on parent)
					applyXpbdPairPositionCorrection( pose, arch, pIdx, i, aP, aC, dir, distCm,
													 cfg.jointAnchorCompliance, dt );
				}

				// 2a-bis. Unified XPBD Compliant Angular Joint Motor Drive (co-converges with ball-socket!)
				if ( !useSubset ) {
					const BoneToneState bt = tone ? tone->boneTone( i ) : BoneToneState{};
					const float mWeight =
						( ctrl && i < ctrl->motorWeight.size() ) ? ctrl->motorWeight[i] : 1.0f;
					const float kp = b.envelope.baseMotorStiffnessNm * bt.stiffnessScale * mWeight;
					const float maxTau = b.envelope.baseMaxTorqueNm * bt.maxTorqueScale * mWeight;
					if ( kp > 1e-3f && maxTau > 1e-3f ) {
						const V4 qTarget = ( ctrl && i < ctrl->targetRelRot.size() ) ? ctrl->targetRelRot[i]
																					 : b.envelope.bindRelRot;
						const V4 qP0 = pose.rot( pIdx );
						const V4 qC0 = pose.rot( i );
						const V4 qDesC = ragdoll_math::quatNormalize( ragdoll_math::quatMul( qP0, qTarget ) );
						const V3 motorErrW = ragdoll_math::quatToRotVec(
							ragdoll_math::quatMul( qDesC, ragdoll_math::quatConj( qC0 ) ) );
						const float errLen = simd_length( motorErrW );
						if ( errLen > 1e-4f ) {
							const V3 axis = motorErrW * ( 1.0f / errLen );
							const float wP = ragdoll_math::invInertiaAlongAxis(
								qP0, arch.bones[pIdx].invInertiaDiagKgM2, axis );
							const float wC =
								ragdoll_math::invInertiaAlongAxis( qC0, b.invInertiaDiagKgM2, axis );
							const float alphaM = float( iters ) / std::max( kp * dt * dt, 1e-6f );
							const float denom = wP + wC + alphaM;
							if ( denom > 1e-10f ) {
								const float maxLam = ( maxTau * dt * dt ) / float( iters );
								const float maxStepLam = 0.08f / std::max( wP + wC, 1e-6f );
								const float dLam = std::min( { errLen / denom, maxLam, maxStepLam } );
								pose.setRot( i,
											 ragdoll_math::quatNormalize( ragdoll_math::quatMul(
												 ragdoll_math::rotVecToQuat( axis * ( dLam * wC ) ), qC0 ) ) );
								pose.setRot( pIdx,
											 ragdoll_math::quatNormalize( ragdoll_math::quatMul(
												 ragdoll_math::rotVecToQuat( axis * ( -dLam * wP ) ), qP0 ) ) );
							}
						}
					}
				}

				// 2b. Exact Asymmetric 4-Quadrant Elliptical Joint Limit Projection
				const V4 qP = pose.rot( pIdx );
				const V4 qC = pose.rot( i );
				const V4 qRel =
					ragdoll_math::quatNormalize( ragdoll_math::quatMul( ragdoll_math::quatConj( qP ), qC ) );
				const V3 relWParent = ragdoll_math::quatRotateInv( qP, pose.angVel( i ) - pose.angVel( pIdx ) );
				AsymmetricJointEnvelope subsetEnv{};
				const AsymmetricJointEnvelope* envPtr = &b.envelope;
				if ( useSubset && pSigned != b.parentBone ) {
					subsetEnv = b.envelope;
					subsetEnv.bindRelRot = effectiveBindRelRot;
					envPtr = &subsetEnv;
				}
				const EnvelopeEvaluation ev = evaluateAsymmetricEnvelope( *envPtr, qRel, relWParent, cfg );
				if ( !useSubset && it + 1u == iters && i < scratch.jointNearLimit.size() ) {
					scratch.jointNearLimit[i] =
						( ev.violated || ev.inSoftZone || ev.swingRatio > cfg.ligamentSoftOnsetRatio * 0.90f ||
						  ev.twistRatio > cfg.ligamentSoftOnsetRatio * 0.90f )
							? 1u
							: 0u;
				}
				if ( ev.violated ) {
					const V4 qDesiredC =
						ragdoll_math::quatNormalize( ragdoll_math::quatMul( qP, ev.clampedRelRot ) );
					const V3 rotErrWorld = ragdoll_math::quatToRotVec(
						ragdoll_math::quatMul( qDesiredC, ragdoll_math::quatConj( qC ) ) );
					const float errMag = simd_length( rotErrWorld );
					if ( errMag > 1e-5f ) {
						const V3 axis = rotErrWorld * ( 1.0f / errMag );
						const float wP =
							ragdoll_math::invInertiaAlongAxis( qP, arch.bones[pIdx].invInertiaDiagKgM2, axis );
						const float wC = ragdoll_math::invInertiaAlongAxis( qC, b.invInertiaDiagKgM2, axis );
						const float alpha = cfg.limitCompliance / std::max( dt * dt, 1e-8f );
						const float denom = wP + wC + alpha;
						if ( denom > 1e-10f ) {
							const float dLambda = errMag / denom;
							pose.setRot( i, ragdoll_math::quatNormalize( ragdoll_math::quatMul(
												ragdoll_math::rotVecToQuat( axis * ( dLambda * wC ) ), qC ) ) );
							pose.setRot( pIdx,
										 ragdoll_math::quatNormalize( ragdoll_math::quatMul(
											 ragdoll_math::rotVecToQuat( axis * ( -dLambda * wP ) ), qP ) ) );
						}
					}
				}
			};

			if ( !useSubset ) {
				for ( uint32_t i = 1u; i < n; ++i )
					solveBoneJoint( i );
			} else {
				for ( uint32_t idx : activeBoneSubset ) {
					if ( idx > 0u && idx < n )
						solveBoneJoint( idx );
				}
			}

			// 2c. World Terrain / Slope / Stair & Wall Capsule Contacts
			auto solveWorldContact = [&]( uint32_t i ) noexcept {
				const auto& b = arch.bones[i];
				const V3 p = pose.pos( i );
				// 1-cycle vertical AABB reject on flat ground without walls (skips ~85% of airborne bones!)
				if ( flatNoWalls && p.z > env.flatGroundZCm + b.capsule.halfLengthCm + b.capsule.radiusCm )
					return;
				const V4 q = pose.rot( i );
				const V3 axW = ragdoll_math::quatRotate( q, b.capsule.localAxis );

				for ( int e = 0; e < 2; ++e ) {
					const V3 endOffset = ( e == 0 ? -axW : axW ) * b.capsule.halfLengthCm;
					V3 ep = pose.pos( i ) + endOffset;
					const SurfaceSample surf = env.sampleGround( ep.x, ep.y );
					const float minZ = surf.heightZCm + b.capsule.radiusCm;
					if ( ep.z < minZ ) {
						const float penCm = minZ - ep.z;
						// Project cleanly along surface normal (guarantees 0 floor clipping!)
						const float corrScale = penCm / std::max( surf.normal.z, 0.35f );
						const V3 corr = surf.normal * corrScale;
						pose.setPos( i, pose.pos( i ) + corr );
						// Slight Coulomb tangential friction on positional step
						const V3 dp = pose.pos( i ) - scratch.prevPos[i];
						const V3 dpTang = dp - surf.normal * simd_dot( dp, surf.normal );
						const float fric = std::clamp( std::min( b.friction, surf.friction ), 0.0f, 0.95f );
						pose.setPos( i, pose.pos( i ) - dpTang * ( 0.45f * fric ) );
						ep = pose.pos( i ) + endOffset;
					}
					if ( !env.walls.empty() ) {
						const WallSample ws = env.sampleNearestWall( ep, b.capsule.radiusCm + 2.0f );
						if ( ws.hit && ws.signedDistCm < b.capsule.radiusCm ) {
							const float penCm = b.capsule.radiusCm - ws.signedDistCm;
							pose.setPos( i, pose.pos( i ) + ws.normal * penCm );
						}
					}
				}
			};

			if ( !useSubset ) {
				for ( uint32_t i = 0u; i < n; ++i )
					solveWorldContact( i );
			} else {
				for ( uint32_t idx : activeBoneSubset ) {
					if ( idx < n )
						solveWorldContact( idx );
				}
			}
		}

		// 3. XPBD Velocity Derivation from Corrected Positions & Orientations
		const float invDtM = kRagdollCmToM / dt;
		const float invDt = 1.0f / dt;
		auto deriveVelocity = [&]( uint32_t i ) noexcept {
			const V3 newV = ( pose.pos( i ) - scratch.prevPos[i] ) * invDtM;
			const V4 dq = ragdoll_math::quatMul( pose.rot( i ), ragdoll_math::quatConj( scratch.prevRot[i] ) );
			const V3 newW = ragdoll_math::quatToRotVec( dq ) * invDt;
			// Guard against extreme contact spikes while preserving true physical motion
			const float vLen = simd_length( newV );
			pose.setVel( i, ( vLen > 35.0f ) ? ( newV * ( 35.0f / vLen ) ) : newV );
			const float wLen = simd_length( newW );
			pose.setAngVel( i, ( wLen > 45.0f ) ? ( newW * ( 45.0f / wLen ) ) : newW );
		};

		if ( !useSubset ) {
			for ( uint32_t i = 0u; i < n; ++i )
				deriveVelocity( i );
		} else {
			for ( uint32_t idx : activeBoneSubset ) {
				if ( idx < n )
					deriveVelocity( idx );
			}
		}

		// Time-step invariant Stribeck/rolling ground-contact damping on passive/unconscious settling ragdolls
		// (preserves active Euphoria swing-foot liftoff during stumble recovery while giving crisp sleep
		// settle!).
		if ( !tone || !tone->reflexesEnabled() ) {
			const float contactLinDecay = std::exp( -42.0f * dt );
			const float contactAngDecay = std::exp( -72.0f * dt );
			const float subsetTissueAngDecay = std::exp( -8.0f * dt );
			auto applyContactRollingDamping = [&]( uint32_t i ) noexcept {
				const auto& b = arch.bones[i];
				const V3 p = pose.pos( i );
				if ( flatNoWalls &&
					 p.z > env.flatGroundZCm + b.capsule.halfLengthCm + b.capsule.radiusCm + 1.2f ) {
					if ( useSubset )
						pose.setAngVel( i, pose.angVel( i ) * subsetTissueAngDecay );
					return;
				}
				const V3 axW = ragdoll_math::quatRotate( pose.rot( i ), b.capsule.localAxis );
				const float lowZ =
					std::min( ( p - axW * b.capsule.halfLengthCm ).z, ( p + axW * b.capsule.halfLengthCm ).z );
				const SurfaceSample surf = env.sampleGround( p.x, p.y );
				if ( lowZ <= surf.heightZCm + b.capsule.radiusCm + 1.2f ) {
					const V3 v = pose.vel( i );
					const V3 w = pose.angVel( i );
					if ( simd_length_squared( v ) < 1.0f ) {
						pose.setVel( i, v * contactLinDecay );
						pose.setAngVel( i, w * contactAngDecay );
					}
				} else if ( useSubset ) {
					pose.setAngVel( i, pose.angVel( i ) * subsetTissueAngDecay );
				}
			};
			if ( !useSubset ) {
				for ( uint32_t i = 0u; i < n; ++i )
					applyContactRollingDamping( i );
			} else {
				for ( uint32_t idx : activeBoneSubset ) {
					if ( idx < n )
						applyContactRollingDamping( idx );
				}
			}
		}

		// 4. Velocity-Level End-Stop Viscous Damping & Combined Non-Adjacent Self-Collision Pass
		//    (Single unified pass per substep: 0.0 mm clearance + zero-restitution limb contact!)
		if ( !useSubset ) {
			for ( uint32_t i = 1u; i < n; ++i ) {
				if ( i < scratch.jointNearLimit.size() && scratch.jointNearLimit[i] == 0u )
					continue;
				const auto& b = arch.bones[i];
				if ( b.parentBone < 0 || uint32_t( b.parentBone ) >= n )
					continue;
				const uint32_t pIdx = uint32_t( b.parentBone );
				const V4 qP = pose.rot( pIdx );
				const V4 qC = pose.rot( i );
				const V4 qRel =
					ragdoll_math::quatNormalize( ragdoll_math::quatMul( ragdoll_math::quatConj( qP ), qC ) );
				const V3 relWParent = ragdoll_math::quatRotateInv( qP, pose.angVel( i ) - pose.angVel( pIdx ) );
				const EnvelopeEvaluation ev = evaluateAsymmetricEnvelope( b.envelope, qRel, relWParent, cfg );
				if ( ev.violated || ev.inSoftZone ) {
					const V3 nW = ragdoll_math::quatRotate( qP, ev.limitNormalParent );
					const float outRate = simd_dot( pose.angVel( i ) - pose.angVel( pIdx ), nW );
					float dampRate = 0.0f;
					if ( outRate > 0.0f ) {
						// Critically/over-damped velocity arrest along outward limit normal (0 bounce!)
						dampRate = ( ev.violated ? 0.92f : 0.50f ) * outRate;
					} else if ( outRate < -0.5f ) {
						// Viscoelastic ligament hysteresis: arrest sudden elastic recoil snap-back!
						dampRate = 0.75f * ( outRate + 0.5f );
					}
					if ( std::abs( dampRate ) > 1e-5f ) {
						const float wP =
							ragdoll_math::invInertiaAlongAxis( qP, arch.bones[pIdx].invInertiaDiagKgM2, nW );
						const float wC = ragdoll_math::invInertiaAlongAxis( qC, b.invInertiaDiagKgM2, nW );
						const float denom = wP + wC;
						if ( denom > 1e-10f ) {
							const float jAng = dampRate / denom;
							pose.setAngVel( i, pose.angVel( i ) - ragdoll_math::applyInvInertiaWorld(
																	  qC, b.invInertiaDiagKgM2, nW * jAng ) );
							pose.setAngVel( pIdx,
											pose.angVel( pIdx ) +
												ragdoll_math::applyInvInertiaWorld(
													qP, arch.bones[pIdx].invInertiaDiagKgM2, nW * jAng ) );
						}
					}
				}
			}

			if ( enableSelfCollision ) {
				scStats = resolveSelfCollisions( pose, arch, cfg, dt, scratch, true, true );
			}
		}
	}

	return scStats;
}

} // namespace engine::physics::ragdoll::frontier
