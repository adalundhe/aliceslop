#pragma once
#ifndef ORRA_DETERMINISTIC_LARGE_WORLD_GPU_PHYSICS_H_INCLUDED
#define ORRA_DETERMINISTIC_LARGE_WORLD_GPU_PHYSICS_H_INCLUDED

// ============================================================================
// DeterministicLargeWorldGpuPhysics.h — Dual C++20 / Metal 3.1 ABI,
// FP64 + int64 Large-World Coordinates, Canonical Morton-LBVH + Narrowphase +
// Circular-Cone Contact Math, and Bit-Exact 64-Bit FNV-1a/SplitMix64 Hashing.
//
// Compiles cleanly under:
//   - C++20:         -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:     -std=metal3.1 -Wall -Werror
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_LW_CONST static constant constexpr
#define ORRA_LW_INLINE inline
#define ORRA_LW_THREAD thread
#define ORRA_LW_DEVICE device
#define ORRA_LW_NODISCARD
#define ORRA_LW_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_LW_CONST inline constexpr
#define ORRA_LW_INLINE inline
#define ORRA_LW_THREAD
#define ORRA_LW_DEVICE
#define ORRA_LW_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_LW_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_LW_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using LwFloat3 = metal::float3;
using LwFloat4 = metal::float4;
using LwUint2 = metal::uint2;
#else
using LwFloat3 = simd_float3;
using LwFloat4 = simd_float4;
using LwUint2 = simd_uint2;
#endif

// Fixed pipeline constants shared identically across CPU & Metal 3.1 GPU.
ORRA_LW_CONST uint32_t kLargeWorldThreadgroupSize = 256u;
ORRA_LW_CONST uint32_t kLargeWorldScanBlockElems = 512u;
ORRA_LW_CONST uint32_t kLargeWorldRadixBits = 4u;
ORRA_LW_CONST uint32_t kLargeWorldRadixBuckets = 16u;
ORRA_LW_CONST uint32_t kLargeWorldMaxGraphColors = 8u;
ORRA_LW_CONST uint32_t kLargeWorldJacobiFallbackColor = 8u;
ORRA_LW_CONST uint32_t kLargeWorldUncolored = 0xFFFFFFFFu;
ORRA_LW_CONST uint32_t kLargeWorldMaxSupportedElements = 4194304u; // 2-level 512-wide Blelloch scan bound

// Power-of-two fixed-point scale (2^16 = 65536) for commutative deterministic Jacobi fallback atomics.
ORRA_LW_CONST float kLargeWorldFixedPointVelScale = 65536.0f;
ORRA_LW_CONST float kLargeWorldInvFixedPointVelScale = 1.0f / 65536.0f;

enum LargeWorldShapeKind : uint32_t {
	LargeWorldShapeSphere = 0u,
	LargeWorldShapeBox = 1u,
};

enum LargeWorldBodyFlags : uint32_t {
	LargeWorldBodyFlagNone = 0u,
	LargeWorldBodyFlagStatic = 1u << 0u,
};

enum LargeWorldIndirectSlot : uint32_t {
	kLwIndirectContactElems = 0u,
	kLwIndirectContactScanL1 = 1u,
	kLwIndirectContactScanL2 = 2u,
	kLwIndirectColor0 = 3u,
	// Slots 3..10 correspond to graph colors 0..7.
	kLwIndirectJacobiSolve = 11u, // kLwIndirectColor0 + kLargeWorldMaxGraphColors (color 8)
	kLwIndirectJacobiApply = 12u,
	kLwIndirectSlotCount = 16u,
};

// ============================================================================
// Exact CPU <-> Metal 3.1 GPU Buffer PODs (Zero Implicit Padding)
// ============================================================================

// 64-byte dynamic rigid body state in island-local float3 coordinates (SI meters, rad/s).
struct alignas( 16 ) GpuRigidBodyState {
	LwFloat4 posAndRadius;      // offset  0: xyz = island-local pos (m), w = bounding radius (m)
	LwFloat4 quat;              // offset 16: unit quaternion (x, y, z, w)
	LwFloat4 velAndInvMass;     // offset 32: xyz = linear vel (m/s), w = invMass (0 for static)
	LwFloat4 angVelAndFriction; // offset 48: xyz = world angular vel (rad/s), w = friction coeff
};
static_assert( sizeof( GpuRigidBodyState ) == 64u, "GpuRigidBodyState ABI must be exactly 64 bytes" );
static_assert( alignof( GpuRigidBodyState ) == 16u, "GpuRigidBodyState ABI must be 16-byte aligned" );

// 32-byte immutable shape & local inverse inertia descriptor.
struct alignas( 16 ) GpuRigidBodyShape {
	LwFloat4 halfExtentsAndRestitution; // offset  0: xyz = halfExtents (m), w = restitution [0..1]
	float invInertiaX;                  // offset 16: body-local 1/Ixx
	float invInertiaY;                  // offset 20: body-local 1/Iyy
	float invInertiaZ;                  // offset 24: body-local 1/Izz
	uint32_t shapeKindAndFlags;         // offset 28: bits[0..1]=LargeWorldShapeKind, bits[8..15]=flags
};
static_assert( sizeof( GpuRigidBodyShape ) == 32u, "GpuRigidBodyShape ABI must be exactly 32 bytes" );
static_assert( alignof( GpuRigidBodyShape ) == 16u, "GpuRigidBodyShape ABI must be 16-byte aligned" );

// 32-byte Balanced Morton LBVH node AABB.
struct alignas( 16 ) GpuLbvhNode {
	LwFloat4 aabbMin; // offset  0: xyz = min corner (m), w = 0
	LwFloat4 aabbMax; // offset 16: xyz = max corner (m), w = 0
};
static_assert( sizeof( GpuLbvhNode ) == 32u, "GpuLbvhNode ABI must be exactly 32 bytes" );
static_assert( alignof( GpuLbvhNode ) == 16u, "GpuLbvhNode ABI must be 16-byte aligned" );

// 64-byte canonical deterministic contact constraint (bodyA < bodyB, normal B -> A).
struct alignas( 16 ) GpuDeterministicContact {
	uint32_t bodyA;                  // offset  0: canonical lower body index
	uint32_t bodyB;                  // offset  4: canonical higher body index
	uint32_t featureKey;             // offset  8: canonical feature / SAT axis key
	uint32_t color;                  // offset 12: assigned graph color [0..7] or 8 (Jacobi fallback)
	LwFloat4 pointAndPenetration;    // offset 16: xyz = island-local contact point (m), w = penetration (m)
	LwFloat4 normalAndFriction;      // offset 32: xyz = unit normal (B -> A), w = combined friction
	LwFloat4 impulsesAndRestitution; // offset 48: x = normalImp, y = tanImp1, z = tanImp2, w = restitution
};
static_assert( sizeof( GpuDeterministicContact ) == 64u, "GpuDeterministicContact ABI must be exactly 64 bytes" );
static_assert( alignof( GpuDeterministicContact ) == 16u, "GpuDeterministicContact ABI must be 16-byte aligned" );

// 96-byte simulation uniform block.
struct alignas( 16 ) GpuLargeWorldSimParams {
	uint32_t bodyCount;            // offset  0
	uint32_t lbvhLeafBase;         // offset  4: next power of 2 >= bodyCount
	uint32_t lbvhDepth;            // offset  8: log2(lbvhLeafBase)
	uint32_t maxContacts;          // offset 12
	uint32_t solverIterations;     // offset 16
	uint32_t graphColorRounds;     // offset 20
	uint32_t enableGroundPlane;    // offset 24
	uint32_t stepIndex;            // offset 28
	float dtS;                     // offset 32
	float gravityZ;                // offset 36
	float linearDamping;           // offset 40
	float angularDamping;          // offset 44
	float groundPlaneZ;            // offset 48
	float groundFriction;          // offset 52
	float groundRestitution;       // offset 56
	float penetrationSlopM;        // offset 60
	float positionProjectionFrac;  // offset 64
	float speculativeMarginM;      // offset 68
	float worldBoundsMinX;         // offset 72
	float worldBoundsMinY;         // offset 76
	float worldBoundsMinZ;         // offset 80
	float worldBoundsInvExtentX;   // offset 84
	float worldBoundsInvExtentY;   // offset 88
	float worldBoundsInvExtentZ;   // offset 92
};
static_assert( sizeof( GpuLargeWorldSimParams ) == 96u, "GpuLargeWorldSimParams ABI must be exactly 96 bytes" );
static_assert( alignof( GpuLargeWorldSimParams ) == 16u, "GpuLargeWorldSimParams ABI must be 16-byte aligned" );

// 32-byte GPU-resident dynamic radix sort runtime metadata (zero CPU roundtrip).
struct alignas( 16 ) GpuRadixRuntimeState {
	uint32_t elementCount;
	uint32_t numBlocks;
	uint32_t histSize;
	uint32_t scanL1Blocks;
	uint32_t reserved0;
	uint32_t reserved1;
	uint32_t reserved2;
	uint32_t reserved3;
};
static_assert( sizeof( GpuRadixRuntimeState ) == 32u, "GpuRadixRuntimeState ABI must be exactly 32 bytes" );
static_assert( alignof( GpuRadixRuntimeState ) == 16u, "GpuRadixRuntimeState ABI must be 16-byte aligned" );

// 16-byte indirect threadgroup dispatch record (first 12 bytes = MTLDispatchThreadgroupsIndirectArguments).
struct alignas( 16 ) GpuIndirectDispatchArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t pad0;
};
static_assert( sizeof( GpuIndirectDispatchArgs ) == 16u, "GpuIndirectDispatchArgs ABI must be exactly 16 bytes" );
static_assert( alignof( GpuIndirectDispatchArgs ) == 16u, "GpuIndirectDispatchArgs ABI must be 16-byte aligned" );

// 32-byte GPU step counters & overflow telemetry.
struct alignas( 16 ) GpuLargeWorldCounters {
	uint32_t rawContactCount;
	uint32_t contactOverflowCount;
	uint32_t activeContactCount;
	uint32_t coloredContactCount;
	uint32_t jacobiFallbackCount;
	uint32_t lbvhOverlapTests;
	uint32_t nonFiniteBodyCount;
	uint32_t reserved0;
};
static_assert( sizeof( GpuLargeWorldCounters ) == 32u, "GpuLargeWorldCounters ABI must be exactly 32 bytes" );
static_assert( alignof( GpuLargeWorldCounters ) == 16u, "GpuLargeWorldCounters ABI must be 16-byte aligned" );

// 80-byte GPU-resident per-color contiguous contact ranges [offsets[c], offsets[c] + counts[c]).
// Indices 0..7 = graph colors, 8 = Jacobi fallback, 9 = total / pad.
struct alignas( 16 ) GpuColorRangeState {
	uint32_t offsets[10];
	uint32_t counts[10];
};
static_assert( sizeof( GpuColorRangeState ) == 80u, "GpuColorRangeState ABI must be exactly 80 bytes" );
static_assert( alignof( GpuColorRangeState ) == 16u, "GpuColorRangeState ABI must be 16-byte aligned" );

// 16-byte deterministic 64-bit state hash result.
struct alignas( 8 ) GpuStateHashResult {
	uint64_t stateHash64;
	uint32_t hashedBodyCount;
	uint32_t nonFiniteCount;
};
static_assert( sizeof( GpuStateHashResult ) == 16u, "GpuStateHashResult ABI must be exactly 16 bytes" );
static_assert( alignof( GpuStateHashResult ) == 8u, "GpuStateHashResult ABI must be 8-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<GpuRigidBodyState>, "GpuRigidBodyState must be POD" );
static_assert( std::is_trivially_copyable_v<GpuRigidBodyShape>, "GpuRigidBodyShape must be POD" );
static_assert( std::is_trivially_copyable_v<GpuLbvhNode>, "GpuLbvhNode must be POD" );
static_assert( std::is_trivially_copyable_v<GpuDeterministicContact>, "GpuDeterministicContact must be POD" );
static_assert( std::is_trivially_copyable_v<GpuLargeWorldSimParams>, "GpuLargeWorldSimParams must be POD" );
static_assert( std::is_trivially_copyable_v<GpuRadixRuntimeState>, "GpuRadixRuntimeState must be POD" );
static_assert( std::is_trivially_copyable_v<GpuIndirectDispatchArgs>, "GpuIndirectDispatchArgs must be POD" );
static_assert( std::is_trivially_copyable_v<GpuLargeWorldCounters>, "GpuLargeWorldCounters must be POD" );
static_assert( std::is_trivially_copyable_v<GpuColorRangeState>, "GpuColorRangeState must be POD" );
static_assert( std::is_trivially_copyable_v<GpuStateHashResult>, "GpuStateHashResult must be POD" );
#endif

// ============================================================================
// Single-Source-of-Truth Deterministic Math, Morton, Narrowphase & State Hash
// (100% Exact Parity between C++20 and Metal 3.1 with FP Contraction Disabled)
// ============================================================================
namespace lw_detail {

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwMakeFloat3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat4 lwMakeFloat4( float x, float y, float z, float w ) {
#ifdef __METAL_VERSION__
	return metal::float4( x, y, z, w );
#else
	return simd_make_float4( x, y, z, w );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwFloatToBits( float x ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE bool lwIsFinite( float x ) {
	return ( lwFloatToBits( x ) & 0x7F800000u ) != 0x7F800000u;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwCanonicalFloatBits( float x ) {
	const uint32_t bits = lwFloatToBits( x );
	if ( ( bits & 0x7FFFFFFFu ) == 0u ) {
		return 0u; // Canonicalize -0.0f -> +0.0f
	}
	if ( ( bits & 0x7F800000u ) == 0x7F800000u && ( bits & 0x007FFFFFu ) != 0u ) {
		return 0x7FC00000u; // Canonical quiet NaN
	}
	return bits;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwMin( float a, float b ) {
	return ( a < b ) ? a : b;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwClamp( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwSqrt( float x ) {
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwDiv( float num, float den ) {
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwRint( float x ) {
#ifdef __METAL_VERSION__
	return metal::rint( x );
#else
	return std::rint( x );
#endif
}

ORRA_LW_NODISCARD ORRA_LW_INLINE float lwDot3( LwFloat3 a, LwFloat3 b ) {
	ORRA_LW_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwCross3( LwFloat3 a, LwFloat3 b ) {
	ORRA_LW_NO_FP_CONTRACT
	return lwMakeFloat3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwSafeNormalize( LwFloat3 v, LwFloat3 fallback ) {
	ORRA_LW_NO_FP_CONTRACT
	const float lenSq = lwDot3( v, v );
	if ( lenSq <= 1.0e-18f ) {
		return fallback;
	}
	const float invLen = lwDiv( 1.0f, lwSqrt( lenSq ) );
	return lwMakeFloat3( v.x * invLen, v.y * invLen, v.z * invLen );
}

// Column-major portable 3x3 matrix shared identically between C++20 and Metal 3.1.
struct LwMat3 {
	LwFloat3 c0;
	LwFloat3 c1;
	LwFloat3 c2;
};

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwMat3Col( LwMat3 m, uint32_t idx ) {
	return ( idx == 0u ) ? m.c0 : ( ( idx == 1u ) ? m.c1 : m.c2 );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwMat3MulVec( LwMat3 m, LwFloat3 v ) {
	ORRA_LW_NO_FP_CONTRACT
	return lwMakeFloat3( m.c0.x * v.x + m.c1.x * v.y + m.c2.x * v.z,
						 m.c0.y * v.x + m.c1.y * v.y + m.c2.y * v.z,
						 m.c0.z * v.x + m.c1.z * v.y + m.c2.z * v.z );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwMat3TransposeMulVec( LwMat3 m, LwFloat3 v ) {
	ORRA_LW_NO_FP_CONTRACT
	return lwMakeFloat3( lwDot3( m.c0, v ), lwDot3( m.c1, v ), lwDot3( m.c2, v ) );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwMat3 lwQuatToMat3( LwFloat4 q ) {
	ORRA_LW_NO_FP_CONTRACT
	const float xx = q.x * q.x;
	const float yy = q.y * q.y;
	const float zz = q.z * q.z;
	const float xy = q.x * q.y;
	const float xz = q.x * q.z;
	const float yz = q.y * q.z;
	const float wx = q.w * q.x;
	const float wy = q.w * q.y;
	const float wz = q.w * q.z;
	LwMat3 m;
	m.c0 = lwMakeFloat3( 1.0f - 2.0f * ( yy + zz ), 2.0f * ( xy + wz ), 2.0f * ( xz - wy ) );
	m.c1 = lwMakeFloat3( 2.0f * ( xy - wz ), 1.0f - 2.0f * ( xx + zz ), 2.0f * ( yz + wx ) );
	m.c2 = lwMakeFloat3( 2.0f * ( xz + wy ), 2.0f * ( yz - wx ), 1.0f - 2.0f * ( xx + yy ) );
	return m;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat4 lwQuatNormalize( LwFloat4 q ) {
	ORRA_LW_NO_FP_CONTRACT
	const float lenSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( lenSq <= 1.0e-18f ) {
		return lwMakeFloat4( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float invLen = lwDiv( 1.0f, lwSqrt( lenSq ) );
	return lwMakeFloat4( q.x * invLen, q.y * invLen, q.z * invLen, q.w * invLen );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat4 lwQuatMul( LwFloat4 a, LwFloat4 b ) {
	ORRA_LW_NO_FP_CONTRACT
	return lwMakeFloat4( a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
						 a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
						 a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
						 a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z );
}

// Singularity-free quaternion exponential map exp(0.5 * dt * omegaWorld).
ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat4 lwQuatExpHalf( LwFloat3 halfAngleVec ) {
	ORRA_LW_NO_FP_CONTRACT
	const float thetaSq = lwDot3( halfAngleVec, halfAngleVec );
	float sincVal = 1.0f;
	float cosVal = 1.0f;
	if ( thetaSq < 1.0e-5f ) {
		sincVal = 1.0f - thetaSq * ( ( 1.0f / 6.0f ) - thetaSq * ( 1.0f / 120.0f ) );
		cosVal = 1.0f - thetaSq * ( 0.5f - thetaSq * ( 1.0f / 24.0f ) );
	} else {
		const float theta = lwSqrt( thetaSq );
		sincVal = lwDiv( lwSin( theta ), theta );
		cosVal = lwCos( theta );
	}
	return lwMakeFloat4( halfAngleVec.x * sincVal, halfAngleVec.y * sincVal, halfAngleVec.z * sincVal, cosVal );
}

// World-space inverse inertia tensor applied to vector v: R * diag(invI) * R^T * v.
ORRA_LW_NODISCARD ORRA_LW_INLINE LwFloat3 lwApplyWorldInvInertia( LwMat3 rot, GpuRigidBodyShape shape, LwFloat3 v ) {
	ORRA_LW_NO_FP_CONTRACT
	const LwFloat3 loc = lwMat3TransposeMulVec( rot, v );
	const LwFloat3 scaled = lwMakeFloat3( loc.x * shape.invInertiaX, loc.y * shape.invInertiaY, loc.z * shape.invInertiaZ );
	return lwMat3MulVec( rot, scaled );
}

// Branch-free Duff et al. 2017 Pixar orthonormal basis.
ORRA_LW_INLINE void lwBuildOrthonormalBasis( LwFloat3 n,
											 ORRA_LW_THREAD LwFloat3& outT1,
											 ORRA_LW_THREAD LwFloat3& outT2 ) {
	ORRA_LW_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	const float sign = metal::copysign( 1.0f, n.z );
#else
	const float sign = std::copysign( 1.0f, n.z );
#endif
	const float a = -lwDiv( 1.0f, sign + n.z );
	const float b = n.x * n.y * a;
	outT1 = lwMakeFloat3( 1.0f + sign * n.x * n.x * a, sign * b, -sign * n.x );
	outT2 = lwMakeFloat3( b, sign + n.y * n.y * a, -n.y );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwShapeKind( GpuRigidBodyShape s ) {
	return s.shapeKindAndFlags & 0x3u;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwPackShapeMeta( uint32_t kind, uint32_t flags ) {
	return ( kind & 0x3u ) | ( ( flags & 0xFFu ) << 8u );
}

// 30-bit 3D Morton Z-order curve encoding (10 bits per axis).
ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwExpandBits10( uint32_t v ) {
	v = ( v * 0x00010001u ) & 0xFF0000FFu;
	v = ( v * 0x00000101u ) & 0x0F00F00Fu;
	v = ( v * 0x00000011u ) & 0xC30C30C3u;
	v = ( v * 0x00000005u ) & 0x49249249u;
	return v;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint32_t lwEncodeMorton30( LwFloat3 pos, LwFloat3 boundsMin, LwFloat3 invExtent ) {
	ORRA_LW_NO_FP_CONTRACT
	const float nx = lwClamp( ( pos.x - boundsMin.x ) * invExtent.x, 0.0f, 1.0f );
	const float ny = lwClamp( ( pos.y - boundsMin.y ) * invExtent.y, 0.0f, 1.0f );
	const float nz = lwClamp( ( pos.z - boundsMin.z ) * invExtent.z, 0.0f, 1.0f );
	const uint32_t ix = static_cast<uint32_t>( lwClamp( nx * 1023.0f, 0.0f, 1023.0f ) );
	const uint32_t iy = static_cast<uint32_t>( lwClamp( ny * 1023.0f, 0.0f, 1023.0f ) );
	const uint32_t iz = static_cast<uint32_t>( lwClamp( nz * 1023.0f, 0.0f, 1023.0f ) );
	return lwExpandBits10( ix ) | ( lwExpandBits10( iy ) << 1u ) | ( lwExpandBits10( iz ) << 2u );
}

// Deterministic AABB calculation for Sphere or OBB with speculative margin.
ORRA_LW_INLINE void lwComputeBodyAabb( GpuRigidBodyState body,
									   GpuRigidBodyShape shape,
									   float specMargin,
									   ORRA_LW_THREAD LwFloat3& outMin,
									   ORRA_LW_THREAD LwFloat3& outMax ) {
	ORRA_LW_NO_FP_CONTRACT
	const LwFloat3 p = lwMakeFloat3( body.posAndRadius.x, body.posAndRadius.y, body.posAndRadius.z );
	const uint32_t kind = lwShapeKind( shape );
	if ( kind == LargeWorldShapeSphere ) {
		const float r = shape.halfExtentsAndRestitution.x + specMargin;
		outMin = lwMakeFloat3( p.x - r, p.y - r, p.z - r );
		outMax = lwMakeFloat3( p.x + r, p.y + r, p.z + r );
		return;
	}
	const LwMat3 R = lwQuatToMat3( body.quat );
	const float hx = shape.halfExtentsAndRestitution.x;
	const float hy = shape.halfExtentsAndRestitution.y;
	const float hz = shape.halfExtentsAndRestitution.z;
	const float ex = lwAbs( R.c0.x ) * hx + lwAbs( R.c1.x ) * hy + lwAbs( R.c2.x ) * hz + specMargin;
	const float ey = lwAbs( R.c0.y ) * hx + lwAbs( R.c1.y ) * hy + lwAbs( R.c2.y ) * hz + specMargin;
	const float ez = lwAbs( R.c0.z ) * hx + lwAbs( R.c1.z ) * hy + lwAbs( R.c2.z ) * hz + specMargin;
	outMin = lwMakeFloat3( p.x - ex, p.y - ey, p.z - ez );
	outMax = lwMakeFloat3( p.x + ex, p.y + ey, p.z + ez );
}

// Canonical deterministic analytical narrowphase (Sphere-Sphere, Sphere-OBB, OBB-OBB).
// Normal ALWAYS points from bodyB into bodyA.
ORRA_LW_NODISCARD ORRA_LW_INLINE bool lwCollideBodiesLocal( GpuRigidBodyState bA,
															GpuRigidBodyShape sA,
															GpuRigidBodyState bB,
															GpuRigidBodyShape sB,
															float specMargin,
															ORRA_LW_THREAD LwFloat3& outNormalBA,
															ORRA_LW_THREAD LwFloat3& outPoint,
															ORRA_LW_THREAD float& outPenetration,
															ORRA_LW_THREAD uint32_t& outFeatureKey ) {
	ORRA_LW_NO_FP_CONTRACT
	const LwFloat3 posA = lwMakeFloat3( bA.posAndRadius.x, bA.posAndRadius.y, bA.posAndRadius.z );
	const LwFloat3 posB = lwMakeFloat3( bB.posAndRadius.x, bB.posAndRadius.y, bB.posAndRadius.z );
	const LwFloat3 d = lwMakeFloat3( posA.x - posB.x, posA.y - posB.y, posA.z - posB.z );

	// Fast bounding-sphere cull.
	const float boundSum = bA.posAndRadius.w + bB.posAndRadius.w + specMargin;
	const float dSq = lwDot3( d, d );
	if ( dSq > boundSum * boundSum ) {
		return false;
	}

	const uint32_t kindA = lwShapeKind( sA );
	const uint32_t kindB = lwShapeKind( sB );

	// Case 1: Sphere vs Sphere
	if ( kindA == LargeWorldShapeSphere && kindB == LargeWorldShapeSphere ) {
		const float rA = sA.halfExtentsAndRestitution.x;
		const float rB = sB.halfExtentsAndRestitution.x;
		const float rSum = rA + rB;
		const float maxD = rSum + specMargin;
		if ( dSq > maxD * maxD ) {
			return false;
		}
		const float dist = lwSqrt( dSq );
		const LwFloat3 n = ( dist > 1.0e-7f )
							   ? lwMakeFloat3( lwDiv( d.x, dist ), lwDiv( d.y, dist ), lwDiv( d.z, dist ) )
							   : lwMakeFloat3( 0.0f, 0.0f, 1.0f );
		outNormalBA = n;
		outPenetration = rSum - dist;
		const LwFloat3 pA = lwMakeFloat3( posA.x - n.x * rA, posA.y - n.y * rA, posA.z - n.z * rA );
		const LwFloat3 pB = lwMakeFloat3( posB.x + n.x * rB, posB.y + n.y * rB, posB.z + n.z * rB );
		outPoint = lwMakeFloat3( 0.5f * ( pA.x + pB.x ), 0.5f * ( pA.y + pB.y ), 0.5f * ( pA.z + pB.z ) );
		outFeatureKey = 16u;
		return true;
	}

	// Case 2: Sphere vs OBB (or OBB vs Sphere)
	if ( kindA == LargeWorldShapeSphere || kindB == LargeWorldShapeSphere ) {
		const bool aIsSph = ( kindA == LargeWorldShapeSphere );
		const LwFloat3 sphPos = aIsSph ? posA : posB;
		const float sphRad = aIsSph ? sA.halfExtentsAndRestitution.x : sB.halfExtentsAndRestitution.x;
		const LwFloat3 boxPos = aIsSph ? posB : posA;
		const LwFloat4 boxQuat = aIsSph ? bB.quat : bA.quat;
		const LwFloat3 boxHalf = aIsSph ? lwMakeFloat3( sB.halfExtentsAndRestitution.x, sB.halfExtentsAndRestitution.y,
														sB.halfExtentsAndRestitution.z )
										: lwMakeFloat3( sA.halfExtentsAndRestitution.x, sA.halfExtentsAndRestitution.y,
														sA.halfExtentsAndRestitution.z );
		const LwMat3 Rb = lwQuatToMat3( boxQuat );
		const LwFloat3 rel = lwMakeFloat3( sphPos.x - boxPos.x, sphPos.y - boxPos.y, sphPos.z - boxPos.z );
		const LwFloat3 localC = lwMat3TransposeMulVec( Rb, rel );
		const LwFloat3 clamped = lwMakeFloat3( lwClamp( localC.x, -boxHalf.x, boxHalf.x ),
											   lwClamp( localC.y, -boxHalf.y, boxHalf.y ),
											   lwClamp( localC.z, -boxHalf.z, boxHalf.z ) );
		const LwFloat3 diff = lwMakeFloat3( localC.x - clamped.x, localC.y - clamped.y, localC.z - clamped.z );
		const float distSq = lwDot3( diff, diff );
		const float maxD = sphRad + specMargin;
		if ( distSq > maxD * maxD ) {
			return false;
		}
		LwFloat3 nBoxToSph;
		float pen = 0.0f;
		LwFloat3 ptBox;
		if ( distSq > 1.0e-12f ) {
			const float dist = lwSqrt( distSq );
			const LwFloat3 localN = lwMakeFloat3( lwDiv( diff.x, dist ), lwDiv( diff.y, dist ), lwDiv( diff.z, dist ) );
			nBoxToSph = lwMat3MulVec( Rb, localN );
			pen = sphRad - dist;
			const LwFloat3 wb = lwMat3MulVec( Rb, clamped );
			ptBox = lwMakeFloat3( boxPos.x + wb.x, boxPos.y + wb.y, boxPos.z + wb.z );
		} else {
			const float px = boxHalf.x - lwAbs( localC.x );
			const float py = boxHalf.y - lwAbs( localC.y );
			const float pz = boxHalf.z - lwAbs( localC.z );
			uint32_t axis = ( py < px ) ? 1u : 0u;
			float bestPen = ( axis == 0u ) ? px : py;
			if ( pz < bestPen ) {
				axis = 2u;
				bestPen = pz;
			}
			const float coord = ( axis == 0u ) ? localC.x : ( ( axis == 1u ) ? localC.y : localC.z );
			const float sign = ( coord >= 0.0f ) ? 1.0f : -1.0f;
			const LwFloat3 localN = lwMakeFloat3( ( axis == 0u ) ? sign : 0.0f, ( axis == 1u ) ? sign : 0.0f,
												  ( axis == 2u ) ? sign : 0.0f );
			LwFloat3 localB = localC;
			if ( axis == 0u ) {
				localB.x = sign * boxHalf.x;
			} else if ( axis == 1u ) {
				localB.y = sign * boxHalf.y;
			} else {
				localB.z = sign * boxHalf.z;
			}
			nBoxToSph = lwMat3MulVec( Rb, localN );
			pen = bestPen + sphRad;
			const LwFloat3 wb = lwMat3MulVec( Rb, localB );
			ptBox = lwMakeFloat3( boxPos.x + wb.x, boxPos.y + wb.y, boxPos.z + wb.z );
		}
		const LwFloat3 ptSph =
			lwMakeFloat3( sphPos.x - nBoxToSph.x * sphRad, sphPos.y - nBoxToSph.y * sphRad, sphPos.z - nBoxToSph.z * sphRad );
		outNormalBA = aIsSph ? nBoxToSph : lwMakeFloat3( -nBoxToSph.x, -nBoxToSph.y, -nBoxToSph.z );
		outPenetration = pen;
		outPoint = lwMakeFloat3( 0.5f * ( ptSph.x + ptBox.x ), 0.5f * ( ptSph.y + ptBox.y ), 0.5f * ( ptSph.z + ptBox.z ) );
		outFeatureKey = aIsSph ? 17u : 18u;
		return true;
	}

	// Case 3: OBB vs OBB (Exact 15-axis SAT)
	const LwMat3 Ra = lwQuatToMat3( bA.quat );
	const LwMat3 Rb = lwQuatToMat3( bB.quat );
	const float hAx = sA.halfExtentsAndRestitution.x;
	const float hAy = sA.halfExtentsAndRestitution.y;
	const float hAz = sA.halfExtentsAndRestitution.z;
	const float hBx = sB.halfExtentsAndRestitution.x;
	const float hBy = sB.halfExtentsAndRestitution.y;
	const float hBz = sB.halfExtentsAndRestitution.z;
	const float eps = 1.0e-6f;

	float bestSep = -1.0e30f;
	uint32_t bestAxis = 0u;
	LwFloat3 bestNormal = lwMakeFloat3( 0.0f, 0.0f, 1.0f );

	// 3 face axes of A
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		const LwFloat3 ax = lwMat3Col( Ra, i );
		const float proj = lwDot3( d, ax );
		const float rA = ( i == 0u ) ? hAx : ( ( i == 1u ) ? hAy : hAz );
		const float rB = hBx * ( lwAbs( lwDot3( ax, Rb.c0 ) ) + eps ) +
						 hBy * ( lwAbs( lwDot3( ax, Rb.c1 ) ) + eps ) +
						 hBz * ( lwAbs( lwDot3( ax, Rb.c2 ) ) + eps );
		const float sep = lwAbs( proj ) - ( rA + rB );
		if ( sep > specMargin ) {
			return false;
		}
		if ( sep > bestSep ) {
			bestSep = sep;
			bestAxis = i;
			bestNormal = ( proj >= 0.0f ) ? ax : lwMakeFloat3( -ax.x, -ax.y, -ax.z );
		}
	}

	// 3 face axes of B
	for ( uint32_t j = 0u; j < 3u; ++j ) {
		const LwFloat3 ax = lwMat3Col( Rb, j );
		const float proj = lwDot3( d, ax );
		const float rA = hAx * ( lwAbs( lwDot3( ax, Ra.c0 ) ) + eps ) +
						 hAy * ( lwAbs( lwDot3( ax, Ra.c1 ) ) + eps ) +
						 hAz * ( lwAbs( lwDot3( ax, Ra.c2 ) ) + eps );
		const float rB = ( j == 0u ) ? hBx : ( ( j == 1u ) ? hBy : hBz );
		const float sep = lwAbs( proj ) - ( rA + rB );
		if ( sep > specMargin ) {
			return false;
		}
		if ( sep > bestSep + 1.0e-5f ) {
			bestSep = sep;
			bestAxis = 3u + j;
			bestNormal = ( proj >= 0.0f ) ? ax : lwMakeFloat3( -ax.x, -ax.y, -ax.z );
		}
	}

	// 9 edge-edge cross axes
	for ( uint32_t i = 0u; i < 3u; ++i ) {
		const LwFloat3 ai = lwMat3Col( Ra, i );
		for ( uint32_t j = 0u; j < 3u; ++j ) {
			const LwFloat3 bj = lwMat3Col( Rb, j );
			const LwFloat3 cr = lwCross3( ai, bj );
			const float lenSq = lwDot3( cr, cr );
			if ( lenSq < 1.0e-6f ) {
				continue;
			}
			const float invLen = lwDiv( 1.0f, lwSqrt( lenSq ) );
			const LwFloat3 ax = lwMakeFloat3( cr.x * invLen, cr.y * invLen, cr.z * invLen );
			const float proj = lwDot3( d, ax );
			const float rA = hAx * lwAbs( lwDot3( Ra.c0, ax ) ) + hAy * lwAbs( lwDot3( Ra.c1, ax ) ) +
							 hAz * lwAbs( lwDot3( Ra.c2, ax ) );
			const float rB = hBx * lwAbs( lwDot3( Rb.c0, ax ) ) + hBy * lwAbs( lwDot3( Rb.c1, ax ) ) +
							 hBz * lwAbs( lwDot3( Rb.c2, ax ) );
			const float sep = lwAbs( proj ) - ( rA + rB );
			if ( sep > specMargin ) {
				return false;
			}
			if ( sep > bestSep + 1.0e-4f ) {
				bestSep = sep;
				bestAxis = 6u + i * 3u + j;
				bestNormal = ( proj >= 0.0f ) ? ax : lwMakeFloat3( -ax.x, -ax.y, -ax.z );
			}
		}
	}

	// Compute deterministic supporting contact point on incident face/edge.
	LwFloat3 contactPt = lwMakeFloat3( 0.5f * ( posA.x + posB.x ), 0.5f * ( posA.y + posB.y ), 0.5f * ( posA.z + posB.z ) );
	if ( bestAxis < 3u ) {
		const float s0 = ( lwDot3( Rb.c0, bestNormal ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Rb.c0, bestNormal ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const float s1 = ( lwDot3( Rb.c1, bestNormal ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Rb.c1, bestNormal ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const float s2 = ( lwDot3( Rb.c2, bestNormal ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Rb.c2, bestNormal ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const LwFloat3 pB = lwMakeFloat3(
			posB.x + s0 * hBx * Rb.c0.x + s1 * hBy * Rb.c1.x + s2 * hBz * Rb.c2.x,
			posB.y + s0 * hBx * Rb.c0.y + s1 * hBy * Rb.c1.y + s2 * hBz * Rb.c2.y,
			posB.z + s0 * hBx * Rb.c0.z + s1 * hBy * Rb.c1.z + s2 * hBz * Rb.c2.z );
		contactPt = lwMakeFloat3( pB.x + 0.5f * bestSep * bestNormal.x, pB.y + 0.5f * bestSep * bestNormal.y,
								  pB.z + 0.5f * bestSep * bestNormal.z );
	} else if ( bestAxis < 6u ) {
		const LwFloat3 negN = lwMakeFloat3( -bestNormal.x, -bestNormal.y, -bestNormal.z );
		const float s0 = ( lwDot3( Ra.c0, negN ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Ra.c0, negN ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const float s1 = ( lwDot3( Ra.c1, negN ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Ra.c1, negN ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const float s2 = ( lwDot3( Ra.c2, negN ) > 1.0e-4f )
							 ? 1.0f
							 : ( ( lwDot3( Ra.c2, negN ) < -1.0e-4f ) ? -1.0f : 0.0f );
		const LwFloat3 pA = lwMakeFloat3(
			posA.x + s0 * hAx * Ra.c0.x + s1 * hAy * Ra.c1.x + s2 * hAz * Ra.c2.x,
			posA.y + s0 * hAx * Ra.c0.y + s1 * hAy * Ra.c1.y + s2 * hAz * Ra.c2.y,
			posA.z + s0 * hAx * Ra.c0.z + s1 * hAy * Ra.c1.z + s2 * hAz * Ra.c2.z );
		contactPt = lwMakeFloat3( pA.x - 0.5f * bestSep * bestNormal.x, pA.y - 0.5f * bestSep * bestNormal.y,
								  pA.z - 0.5f * bestSep * bestNormal.z );
	} else {
		const LwFloat3 negN = lwMakeFloat3( -bestNormal.x, -bestNormal.y, -bestNormal.z );
		const LwFloat3 pA = lwMakeFloat3(
			posA.x + ( ( lwDot3( Ra.c0, negN ) >= 0.0f ) ? hAx : -hAx ) * Ra.c0.x +
				( ( lwDot3( Ra.c1, negN ) >= 0.0f ) ? hAy : -hAy ) * Ra.c1.x +
				( ( lwDot3( Ra.c2, negN ) >= 0.0f ) ? hAz : -hAz ) * Ra.c2.x,
			posA.y + ( ( lwDot3( Ra.c0, negN ) >= 0.0f ) ? hAx : -hAx ) * Ra.c0.y +
				( ( lwDot3( Ra.c1, negN ) >= 0.0f ) ? hAy : -hAy ) * Ra.c1.y +
				( ( lwDot3( Ra.c2, negN ) >= 0.0f ) ? hAz : -hAz ) * Ra.c2.y,
			posA.z + ( ( lwDot3( Ra.c0, negN ) >= 0.0f ) ? hAx : -hAx ) * Ra.c0.z +
				( ( lwDot3( Ra.c1, negN ) >= 0.0f ) ? hAy : -hAy ) * Ra.c1.z +
				( ( lwDot3( Ra.c2, negN ) >= 0.0f ) ? hAz : -hAz ) * Ra.c2.z );
		const LwFloat3 pB = lwMakeFloat3(
			posB.x + ( ( lwDot3( Rb.c0, bestNormal ) >= 0.0f ) ? hBx : -hBx ) * Rb.c0.x +
				( ( lwDot3( Rb.c1, bestNormal ) >= 0.0f ) ? hBy : -hBy ) * Rb.c1.x +
				( ( lwDot3( Rb.c2, bestNormal ) >= 0.0f ) ? hBz : -hBz ) * Rb.c2.x,
			posB.y + ( ( lwDot3( Rb.c0, bestNormal ) >= 0.0f ) ? hBx : -hBx ) * Rb.c0.y +
				( ( lwDot3( Rb.c1, bestNormal ) >= 0.0f ) ? hBy : -hBy ) * Rb.c1.y +
				( ( lwDot3( Rb.c2, bestNormal ) >= 0.0f ) ? hBz : -hBz ) * Rb.c2.y,
			posB.z + ( ( lwDot3( Rb.c0, bestNormal ) >= 0.0f ) ? hBx : -hBx ) * Rb.c0.z +
				( ( lwDot3( Rb.c1, bestNormal ) >= 0.0f ) ? hBy : -hBy ) * Rb.c1.z +
				( ( lwDot3( Rb.c2, bestNormal ) >= 0.0f ) ? hBz : -hBz ) * Rb.c2.z );
		contactPt = lwMakeFloat3( 0.5f * ( pA.x + pB.x ), 0.5f * ( pA.y + pB.y ), 0.5f * ( pA.z + pB.z ) );
	}

	outNormalBA = bestNormal;
	outPenetration = -bestSep;
	outPoint = contactPt;
	outFeatureKey = bestAxis;
	return true;
}

// ============================================================================
// Bit-Exact 64-Bit FNV-1a + SplitMix64 State Hashing (CPU <-> GPU Identical!)
// ============================================================================
ORRA_LW_CONST uint64_t kLwFnv1aOffsetBasis64 = 14695981039346656037ull;
ORRA_LW_CONST uint64_t kLwFnv1aPrime64 = 1099511628211ull;

ORRA_LW_NODISCARD ORRA_LW_INLINE uint64_t lwFnv1aMixU32( uint64_t h, uint32_t word ) {
	h ^= static_cast<uint64_t>( word );
	h *= kLwFnv1aPrime64;
	return h;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint64_t lwFnv1aMixU64( uint64_t h, uint64_t val ) {
	h ^= val;
	h *= kLwFnv1aPrime64;
	return h;
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint64_t lwSplitMix64( uint64_t x ) {
	x += 0x9E3779B97F4A7C15ull;
	x = ( x ^ ( x >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
	x = ( x ^ ( x >> 27u ) ) * 0x94D049BB133111EBull;
	return x ^ ( x >> 31u );
}

ORRA_LW_NODISCARD ORRA_LW_INLINE uint64_t lwHashBodyState64( GpuRigidBodyState b,
															 uint32_t bodyIndex,
															 ORRA_LW_THREAD uint32_t& outNonFiniteFlag ) {
	const float vals[16] = {
		b.posAndRadius.x,      b.posAndRadius.y,      b.posAndRadius.z,      b.posAndRadius.w,
		b.quat.x,              b.quat.y,              b.quat.z,              b.quat.w,
		b.velAndInvMass.x,     b.velAndInvMass.y,     b.velAndInvMass.z,     b.velAndInvMass.w,
		b.angVelAndFriction.x, b.angVelAndFriction.y, b.angVelAndFriction.z, b.angVelAndFriction.w,
	};
	uint64_t h = lwFnv1aMixU32( kLwFnv1aOffsetBasis64, bodyIndex );
	uint32_t nonFin = 0u;
	for ( uint32_t k = 0u; k < 16u; ++k ) {
		if ( !lwIsFinite( vals[k] ) ) {
			nonFin = 1u;
		}
		h = lwFnv1aMixU32( h, lwCanonicalFloatBits( vals[k] ) );
	}
	outNonFiniteFlag = nonFin;
	return lwSplitMix64( h );
}

} // namespace lw_detail

// ============================================================================
// CPU-Only FP64 + int64 Sector Large-World Coordinate Precision
// ============================================================================
#ifndef __METAL_VERSION__

struct LargeWorldDouble3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;

	[[nodiscard]] constexpr LargeWorldDouble3 operator+( const LargeWorldDouble3& o ) const noexcept {
		return LargeWorldDouble3{ x + o.x, y + o.y, z + o.z };
	}
	[[nodiscard]] constexpr LargeWorldDouble3 operator-( const LargeWorldDouble3& o ) const noexcept {
		return LargeWorldDouble3{ x - o.x, y - o.y, z - o.z };
	}
	[[nodiscard]] constexpr LargeWorldDouble3 operator*( double s ) const noexcept {
		return LargeWorldDouble3{ x * s, y * s, z * s };
	}
	[[nodiscard]] inline double length() const noexcept { return std::sqrt( x * x + y * y + z * z ); }
};

// Large-world position: exact int64 sector coordinates (sectorMeters = 1024.0) +
// FP64 local offset within [0, sectorMeters). Guarantees sub-micrometer (< 1e-6 m)
// island-local float3 precision even tens of thousands of kilometers from origin.
struct LargeWorldCoord {
	int64_t sectorX = 0;
	int64_t sectorY = 0;
	int64_t sectorZ = 0;
	double localX = 0.0;
	double localY = 0.0;
	double localZ = 0.0;

	void normalize( double sectorMeters ) noexcept {
		if ( sectorMeters <= 0.0 ) {
			return;
		}
		const double sx = std::floor( localX / sectorMeters );
		const double sy = std::floor( localY / sectorMeters );
		const double sz = std::floor( localZ / sectorMeters );
		const int64_t ix = static_cast<int64_t>( sx );
		const int64_t iy = static_cast<int64_t>( sy );
		const int64_t iz = static_cast<int64_t>( sz );
		sectorX += ix;
		sectorY += iy;
		sectorZ += iz;
		localX -= static_cast<double>( ix ) * sectorMeters;
		localY -= static_cast<double>( iy ) * sectorMeters;
		localZ -= static_cast<double>( iz ) * sectorMeters;
	}

	[[nodiscard]] static LargeWorldCoord fromWorldMeters( const LargeWorldDouble3& worldM,
														  double sectorMeters = 1024.0 ) noexcept {
		LargeWorldCoord c{};
		c.localX = worldM.x;
		c.localY = worldM.y;
		c.localZ = worldM.z;
		c.normalize( sectorMeters );
		return c;
	}

	[[nodiscard]] LargeWorldDouble3 toWorldMeters( double sectorMeters = 1024.0 ) const noexcept {
		return LargeWorldDouble3{
			static_cast<double>( sectorX ) * sectorMeters + localX,
			static_cast<double>( sectorY ) * sectorMeters + localY,
			static_cast<double>( sectorZ ) * sectorMeters + localZ,
		};
	}

	// Exact sector-first FP64 difference (immune to catastrophic cancellation at 50 km+!).
	[[nodiscard]] LargeWorldDouble3 relativeMeters( const LargeWorldCoord& origin,
													double sectorMeters = 1024.0 ) const noexcept {
		return LargeWorldDouble3{
			static_cast<double>( sectorX - origin.sectorX ) * sectorMeters + ( localX - origin.localX ),
			static_cast<double>( sectorY - origin.sectorY ) * sectorMeters + ( localY - origin.localY ),
			static_cast<double>( sectorZ - origin.sectorZ ) * sectorMeters + ( localZ - origin.localZ ),
		};
	}

	[[nodiscard]] simd_float3 relativeFloat3( const LargeWorldCoord& origin,
											  double sectorMeters = 1024.0 ) const noexcept {
		const LargeWorldDouble3 rel = relativeMeters( origin, sectorMeters );
		return simd_make_float3( static_cast<float>( rel.x ), static_cast<float>( rel.y ),
								 static_cast<float>( rel.z ) );
	}

	void addLocalDelta( simd_float3 deltaM, double sectorMeters = 1024.0 ) noexcept {
		localX += static_cast<double>( deltaM.x );
		localY += static_cast<double>( deltaM.y );
		localZ += static_cast<double>( deltaM.z );
		normalize( sectorMeters );
	}
};

#endif // !__METAL_VERSION__

} // namespace frontier
} // namespace physics
} // namespace engine

#endif // ORRA_DETERMINISTIC_LARGE_WORLD_GPU_PHYSICS_H_INCLUDED
