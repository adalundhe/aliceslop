#pragma once
#ifndef ORRA_EXACT_ISLAND_AND_SYMPLECTIC_SOLVER_H_INCLUDED
#define ORRA_EXACT_ISLAND_AND_SYMPLECTIC_SOLVER_H_INCLUDED

// ============================================================================
// ExactIslandAndSymplecticSolver.h — Shared C++20 / Metal 3.1 ABI & PODs for
//   1. Exponential-Map Implicit Midpoint Gyroscopic Integrator on SO(3)
//   2. Direct Pivoted Block-LDL^T / Active-Set Projected-Newton LCP Sub-Solver
//      with True Circular Coulomb Friction Cone & Baumgarte-Free Split-Impulse
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_EXACT_CONST static constant constexpr
#define ORRA_EXACT_THREAD thread
#define ORRA_EXACT_INLINE inline
#define ORRA_EXACT_NODISCARD
#define ORRA_EXACT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_EXACT_CONST inline constexpr
#define ORRA_EXACT_THREAD
#define ORRA_EXACT_INLINE inline
#define ORRA_EXACT_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_EXACT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_EXACT_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using ExactFloat3 = metal::float3;
using ExactFloat4 = metal::float4;
#else
using ExactFloat3 = simd_float3;
using ExactFloat4 = simd_float4;
#endif

// Fixed zero-allocation island workspace limits for critical high-precision islands.
ORRA_EXACT_CONST uint32_t kExactIslandMaxBodies = 64u;
ORRA_EXACT_CONST uint32_t kExactIslandMaxConstraints = 64u;
ORRA_EXACT_CONST uint32_t kExactIslandMaxScalarRows = 192u; // Up to 64 contacts * (1 normal + 2 tangents)
ORRA_EXACT_CONST uint32_t kExactStaticBodyIndex = 0xFFFFFFFFu;

enum ExactShapeKind : uint32_t {
	ExactShapeBox = 0u,
	ExactShapeSphere = 1u,
};

enum ExactConstraintKind : uint32_t {
	ExactConstraintContact = 0u,          // Unilateral normal + 2D circular Coulomb friction cone
	ExactConstraintBilateralLinear = 1u,  // 1-DOF linear equality/bounded constraint along axis
	ExactConstraintBilateralAngular = 2u, // 1-DOF angular equality/bounded constraint along axis
};

// Compact 80-byte GPU/CPU mirrored rigid body snapshot for critical-island transfer.
struct alignas( 16 ) ExactSymplecticBodySnapshot {
	ExactFloat4 posAndRadiusM;         // offset  0: xyz = position (m), w = bounding radius (m)
	ExactFloat4 quatXyzw;              // offset 16: unit quaternion (x, y, z, w)
	ExactFloat4 velAndInvMass;         // offset 32: xyz = linear velocity (m/s), w = invMass (1/kg)
	ExactFloat4 angVelAndFriction;     // offset 48: xyz = world angular velocity (rad/s), w = friction
	ExactFloat4 localInertiaAndRestit; // offset 64: xyz = principal inertia diag (kg*m^2), w = restitution
};
static_assert( sizeof( ExactSymplecticBodySnapshot ) == 80u,
			   "ExactSymplecticBodySnapshot ABI must be exactly 80 bytes" );
static_assert( alignof( ExactSymplecticBodySnapshot ) == 16u,
			   "ExactSymplecticBodySnapshot ABI must be 16-byte aligned" );

// Compact 48-byte island solve diagnostics POD (exact CPU <-> GPU ABI).
struct alignas( 8 ) ExactIslandSolveMetrics {
	uint32_t constraintCount;          // offset  0
	uint32_t scalarRowCount;           // offset  4
	uint32_t activeSetIterations;      // offset  8
	uint32_t ldlFactorizations;        // offset 12
	uint32_t activeNormalCount;        // offset 16
	uint32_t stickingContactCount;     // offset 20
	uint32_t slippingContactCount;     // offset 24
	uint32_t converged;                // offset 28: 1 if residual <= tolerance, else 0
	float maxVelocityResidual;         // offset 32
	float maxComplementarityResidual;  // offset 36
	float maxPositionErrorM;           // offset 40
	float maxFrictionConeViolation;    // offset 44
};
static_assert( sizeof( ExactIslandSolveMetrics ) == 48u,
			   "ExactIslandSolveMetrics ABI must be exactly 48 bytes" );
static_assert( alignof( ExactIslandSolveMetrics ) == 8u,
			   "ExactIslandSolveMetrics ABI must be 8-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ExactSymplecticBodySnapshot>,
			   "ExactSymplecticBodySnapshot must be trivially copyable" );
static_assert( std::is_trivially_copyable_v<ExactIslandSolveMetrics>,
			   "ExactIslandSolveMetrics must be trivially copyable" );
#endif

namespace exact_detail {

// Branch-free Duff et al. (JCGT 2017, Pixar) orthonormal basis (CPU <-> Metal exact parity).
ORRA_EXACT_INLINE void exactBuildOrthonormalBasis( ExactFloat3 n,
												   ORRA_EXACT_THREAD ExactFloat3& outT1,
												   ORRA_EXACT_THREAD ExactFloat3& outT2 ) {
	ORRA_EXACT_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	const float sign = metal::copysign( 1.0f, n.z );
	const float a = -metal::precise::divide( 1.0f, sign + n.z );
	const float b = n.x * n.y * a;
	outT1 = metal::float3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outT2 = metal::float3( b, sign + n.y * n.y * a, -n.y );
#else
	const float sign = std::copysign( 1.0f, n.z );
	const float a = -1.0f / ( sign + n.z );
	const float b = n.x * n.y * a;
	outT1 = simd_make_float3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outT2 = simd_make_float3( b, sign + n.y * n.y * a, -n.y );
#endif
}

// Exact Euclidean circular Coulomb friction cone projection: ||lambda_t||_2 <= radius.
ORRA_EXACT_INLINE void exactProjectCircularFrictionCone2D( float lt1,
														   float lt2,
														   float radius,
														   ORRA_EXACT_THREAD float& out1,
														   ORRA_EXACT_THREAD float& out2 ) {
	ORRA_EXACT_NO_FP_CONTRACT
	if ( radius <= 0.0f ) {
		out1 = 0.0f;
		out2 = 0.0f;
		return;
	}
	const float magSq = lt1 * lt1 + lt2 * lt2;
	const float radSq = radius * radius;
	if ( magSq <= radSq ) {
		out1 = lt1;
		out2 = lt2;
		return;
	}
#ifdef __METAL_VERSION__
	const float mag = metal::precise::sqrt( magSq );
	const float scale = ( mag > 1.0e-20f ) ? metal::precise::divide( radius, mag ) : 0.0f;
#else
	const float mag = std::sqrt( magSq );
	const float scale = ( mag > 1.0e-20f ) ? ( radius / mag ) : 0.0f;
#endif
	out1 = lt1 * scale;
	out2 = lt2 * scale;
}

} // namespace exact_detail

} // namespace frontier
} // namespace physics
} // namespace engine

#endif // ORRA_EXACT_ISLAND_AND_SYMPLECTIC_SOLVER_H_INCLUDED
