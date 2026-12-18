#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_H_INCLUDED

// ============================================================================
// OrraMetal Physics Wave C2 — Non-Euclidean & Multi-Frame Physics
// POD ABI & Exact Rigid-Frame / Portal / Time-Dilation Primitives (C++20)
//
// Physics Foundations:
//  1. Arbitrary Local Gravity Frames:
//     - Spherical planetary Newtonian gravity: g(r) = -G*M / r^2 * r_hat
//     - Rotating-ring / centrifuge frames: Centrifugal -Omega x (Omega x r),
//       Coriolis -2*(Omega x v), and Euler -Omega_dot x r (4th-order RK4)
//     - Zero-G magnetic-boot surface lock with curved-hull normal alignment
//  2. Seamless Split-Collider Portal Physics:
//     - Exact proper SO(3) + scale portal transform T_{A->B} (det(R) = +1)
//     - Exact transformation of position, orientation quaternion, linear/angular
//       velocity, and world inertia tensor I_B = R I_A R^T conserving kinetic
//       energy and linear/angular momentum across the seam (< 1e-6)
//     - Split-collider ghost clone generation & impulse reflection while straddling
//     - Articulated segment splitting across portal apertures
//  3. Local Time-Dilation Bubbles:
//     - Smooth C^2 quintic Hermite falloff gamma(x) scaling dt_local = gamma(x)*dt_global
//     - Conservative proper-momentum scaling across dilation boundaries
// ============================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>

namespace engine::physics::frontier {

inline constexpr float kNePi = 3.14159265358979323846f;
inline constexpr float kNeGravitationalConst = 6.67430e-11f;
inline constexpr float kNeStdGravityMps2 = 9.80665f;
inline constexpr uint32_t kNeInvalidId = 0xFFFFFFFFu;

enum GravityFrameKind : uint32_t {
	kGravityFrameUniform = 0u,
	kGravityFrameSphericalPlanet = 1u,
	kGravityFrameRotatingRing = 2u,
	kGravityFrameZeroG = 3u,
};

struct alignas( 16 ) GravityFrameDesc {
	simd_float3 originM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 uniformGravityMps2 = simd_make_float3( 0.0f, 0.0f, -kNeStdGravityMps2 );
	simd_float3 angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 angularAccelRadPerS2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float muGravM3PerS2 = 0.0f; // G * M for spherical planet [m^3 / s^2]
	float coreRadiusM = 1.0f;   // Interior linear-core radius avoiding 1/r^2 singularity
	float influenceRadiusM = 1.0e6f;
	uint32_t kind = kGravityFrameUniform;
	bool active = true;
};

struct alignas( 16 ) MagBootHullSurface {
	simd_float3 pointOnSurfaceM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 outwardNormalUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );
	simd_float3 surfaceVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float frictionMu = 0.85f;
	bool ferromagnetic = true;
};

struct alignas( 16 ) MagBootLockResult {
	simd_float3 holdingForceN = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 alignTorqueNm = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float surfaceDistanceM = 0.0f;
	float holdStrengthN = 0.0f;
	float maxTangentialTractionN = 0.0f;
	float alignmentErrorRad = 0.0f;
	bool locked = false;
};

struct alignas( 16 ) PortalGateDesc {
	simd_float3 centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 normalUnit = simd_make_float3( 0.0f, 1.0f, 0.0f ); // Outward aperture normal (+W)
	simd_float3 rightUnit = simd_make_float3( 1.0f, 0.0f, 0.0f );  // Local aperture right (+U)
	simd_float3 upUnit = simd_make_float3( 0.0f, 0.0f, 1.0f );     // Local aperture up (+V)
	float halfWidthM = 1.0f;
	float halfHeightM = 1.5f;
	float apertureScale = 1.0f;
	uint32_t portalId = 0u;
	bool active = true;
};

struct alignas( 16 ) PortalPairTransform {
	PortalGateDesc gateA{};
	PortalGateDesc gateB{};
	simd_float3x3 rotAtoB{}; // Exact proper SO(3) rotation (det == +1)
	simd_float3x3 rotBtoA{}; // Exact transpose rotAtoB^T
	simd_float4 quatAtoB = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ); // (x, y, z, w)
	simd_float4 quatBtoA = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	float scaleAtoB = 1.0f;
	float scaleBtoA = 1.0f;
	uint32_t pairId = 0u;
};

struct alignas( 16 ) MultiFrameRigidBody {
	simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float4 orientQuat = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f ); // (x, y, z, w)
	simd_float3 properVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f );     // Invariant proper velocity
	simd_float3 worldVelMps = simd_make_float3( 0.0f, 0.0f, 0.0f );      // gamma(x) * properVelMps
	simd_float3 angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3x3 worldInertiaKgM2{}; // Symmetric positive-definite world-space inertia tensor
	float massKg = 1.0f;
	float colliderRadiusM = 0.25f;
	float localTimeScale = 1.0f;
	float properTimeAccumS = 0.0f;

	// Split-collider portal straddling state
	bool straddlingPortal = false;
	bool straddlingGateA = true;
	uint32_t activePortalPairId = kNeInvalidId;
	uint32_t portalTransferCount = 0u;
	float portalCooldownS = 0.0f;
};

struct alignas( 16 ) PortalGhostClone {
	simd_float3 posM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float4 orientQuat = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 velMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 angularVelRadPerS = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3x3 worldInertiaKgM2{};
	float colliderRadiusM = 0.25f;
	uint32_t sourcePortalPairId = kNeInvalidId;
	bool exitIsGateB = true;
	bool valid = false;
};

struct alignas( 16 ) SplitPortalSegmentResult {
	simd_float3 segAStartM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 segAEndM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 segBStartM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 segBEndM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float splitFraction01 = 1.0f;
	bool splitAcrossPortal = false;
};

struct alignas( 16 ) TimeDilationBubble {
	simd_float3 centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float innerRadiusM = 2.0f;
	float outerRadiusM = 5.0f;
	float coreTimeScale = 0.2f; // 0.2 = 5x slow motion, 2.0 = 2x haste
	bool active = true;
};

struct TimeDilationSample {
	float timeScaleGamma = 1.0f;
	simd_float3 gradGammaPerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	uint32_t influencingBubbles = 0u;
};

namespace ne_detail {

[[nodiscard]] inline simd_float3 neSafeNormalize( simd_float3 v, simd_float3 fallback ) noexcept {
	const float l2 = simd_dot( v, v );
	if ( l2 > 1.0e-12f ) {
		return v / std::sqrt( l2 );
	}
	return fallback;
}

[[nodiscard]] inline simd_float3x3 makeDiagonalMat3( float d0, float d1, float d2 ) noexcept {
	return simd_matrix( simd_make_float3( d0, 0.0f, 0.0f ), simd_make_float3( 0.0f, d1, 0.0f ),
						simd_make_float3( 0.0f, 0.0f, d2 ) );
}

[[nodiscard]] inline simd_float4 quatNormalize( simd_float4 q ) noexcept {
	const float len = std::sqrt( simd_dot( q, q ) );
	if ( len > 1.0e-8f ) {
		return q / len;
	}
	return simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
}

// Hamilton quaternion product q1 * q2 with (x, y, z, w) storage.
[[nodiscard]] inline simd_float4 quatMul( simd_float4 a, simd_float4 b ) noexcept {
	return simd_make_float4( a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
							 a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
							 a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
							 a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z );
}

[[nodiscard]] inline simd_float4 quatConjugate( simd_float4 q ) noexcept {
	return simd_make_float4( -q.x, -q.y, -q.z, q.w );
}

[[nodiscard]] inline simd_float3 quatRotate( simd_float4 q, simd_float3 v ) noexcept {
	const simd_float3 u = simd_make_float3( q.x, q.y, q.z );
	const simd_float3 t = 2.0f * simd_cross( u, v );
	return v + q.w * t + simd_cross( u, t );
}

// Numerically stable Shepperd extraction of unit quaternion (x,y,z,w) from proper SO(3) simd_float3x3.
// Remember simd_float3x3 is column-major: m.columns[col][row] = M_{row, col}.
[[nodiscard]] inline simd_float4 quatFromMat3( simd_float3x3 m ) noexcept {
	const float m00 = m.columns[0].x;
	const float m11 = m.columns[1].y;
	const float m22 = m.columns[2].z;
	const float m01 = m.columns[1].x;
	const float m10 = m.columns[0].y;
	const float m02 = m.columns[2].x;
	const float m20 = m.columns[0].z;
	const float m12 = m.columns[2].y;
	const float m21 = m.columns[1].z;

	const float trace = m00 + m11 + m22;
	simd_float4 q{};
	if ( trace > 0.0f ) {
		const float s = 2.0f * std::sqrt( trace + 1.0f );
		q.w = 0.25f * s;
		q.x = ( m21 - m12 ) / s;
		q.y = ( m02 - m20 ) / s;
		q.z = ( m10 - m01 ) / s;
	} else if ( m00 > m11 && m00 > m22 ) {
		const float s = 2.0f * std::sqrt( std::max( 1.0e-12f, 1.0f + m00 - m11 - m22 ) );
		q.w = ( m21 - m12 ) / s;
		q.x = 0.25f * s;
		q.y = ( m01 + m10 ) / s;
		q.z = ( m02 + m20 ) / s;
	} else if ( m11 > m22 ) {
		const float s = 2.0f * std::sqrt( std::max( 1.0e-12f, 1.0f + m11 - m00 - m22 ) );
		q.w = ( m02 - m20 ) / s;
		q.x = ( m01 + m10 ) / s;
		q.y = 0.25f * s;
		q.z = ( m12 + m21 ) / s;
	} else {
		const float s = 2.0f * std::sqrt( std::max( 1.0e-12f, 1.0f + m22 - m00 - m11 ) );
		q.w = ( m10 - m01 ) / s;
		q.x = ( m02 + m20 ) / s;
		q.y = ( m12 + m21 ) / s;
		q.z = 0.25f * s;
	}
	return quatNormalize( q );
}

[[nodiscard]] inline simd_float3x3 mat3FromQuat( simd_float4 qIn ) noexcept {
	const simd_float4 q = quatNormalize( qIn );
	const float xx = q.x * q.x;
	const float yy = q.y * q.y;
	const float zz = q.z * q.z;
	const float xy = q.x * q.y;
	const float xz = q.x * q.z;
	const float yz = q.y * q.z;
	const float wx = q.w * q.x;
	const float wy = q.w * q.y;
	const float wz = q.w * q.z;
	return simd_matrix( simd_make_float3( 1.0f - 2.0f * ( yy + zz ), 2.0f * ( xy + wz ), 2.0f * ( xz - wy ) ),
						simd_make_float3( 2.0f * ( xy - wz ), 1.0f - 2.0f * ( xx + zz ), 2.0f * ( yz + wx ) ),
						simd_make_float3( 2.0f * ( xz + wy ), 2.0f * ( yz - wx ), 1.0f - 2.0f * ( xx + yy ) ) );
}

[[nodiscard]] inline float computeBodyKineticEnergyJ( const MultiFrameRigidBody& b ) noexcept {
	const float linKe = 0.5f * b.massKg * simd_dot( b.properVelMps, b.properVelMps );
	const simd_float3 Iw = simd_mul( b.worldInertiaKgM2, b.angularVelRadPerS );
	const float rotKe = 0.5f * simd_dot( b.angularVelRadPerS, Iw );
	return linKe + rotKe;
}

[[nodiscard]] inline simd_float3 computeBodyAngularMomentumNms( const MultiFrameRigidBody& b ) noexcept {
	return simd_mul( b.worldInertiaKgM2, b.angularVelRadPerS );
}

} // namespace ne_detail

} // namespace engine::physics::frontier

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_NON_EUCLIDEAN_AND_MULTI_FRAME_PHYSICS_H_INCLUDED
