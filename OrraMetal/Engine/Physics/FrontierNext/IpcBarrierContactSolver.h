#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_H
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_H

// ============================================================================
// OrraMetal Incremental Potential Contact (IPC) Barrier Contact Solver
// Shared C++20 / Objective-C++ / Metal 3.1 ABI & Single-Source-of-Truth Math
//
// Physics Foundations:
//   - Li et al. (SIGGRAPH 2020), "Incremental Potential Contact: Intersection-
//     and Inversion-Free, Large-Deformation Dynamics":
//       * Smooth C^2 log-barrier potential:
//           b(d, dHat) = -(d - dHat)^2 * ln(d / dHat),  0 < d < dHat
//         with exact analytical b'(d), b''(d), and SPD-projected spatial
//         Hessian guaranteeing C^2 continuity and exact zero at d = dHat.
//       * Smooth C^1/C^2 lagged Coulomb friction mollifier:
//           f0(u) = -u^3 / (3 * epsV^2) + u^2 / epsV + epsV / 3,  0 <= u < epsV
//           f0(u) = u,                                            u >= epsV
//   - Ericson (2004), Exact Point-Triangle (7 Voronoi regions) and Edge-Edge
//     closest-point unsigned distances and barycentric weights.
//   - Deterministic spatial hash cell indexing for duplicate-free PT/EE pair
//     collection on both CPU and Apple Silicon Metal 3.1 GPU.
//
// Coordinate convention: Z-up right-handed SI metres.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_IPC_CONST static constant constexpr
#define ORRA_IPC_THREAD thread
#define ORRA_IPC_DEVICE device
#define ORRA_IPC_CONSTANT constant
#define ORRA_IPC_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_IPC_CONST inline constexpr
#define ORRA_IPC_THREAD
#define ORRA_IPC_DEVICE
#define ORRA_IPC_CONSTANT
#ifdef __clang__
#define ORRA_IPC_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_IPC_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

#ifdef __METAL_VERSION__
using IpcF3 = metal::float3;
using IpcF4 = metal::float4;
#else
using IpcF3 = simd_float3;
using IpcF4 = simd_float4;
#endif

enum : uint32_t {
	kIpcInvalidIndex = 0xFFFFFFFFu,
};

enum IpcVertexFlags : uint32_t {
	kIpcVertNone = 0u,
	kIpcVertDynamic = 1u << 0u,
	kIpcVertDeformable = 1u << 1u,
	kIpcVertKinematic = 1u << 2u,
	kIpcVertThinShell = 1u << 3u,
};

enum IpcPairKind : uint32_t {
	kIpcPairPointTriangle = 0u,
	kIpcPairEdgeEdge = 1u,
};

enum IpcSolverFlags : uint32_t {
	kIpcFlagNone = 0u,
	kIpcFlagEnableFriction = 1u << 0u,
	kIpcFlagEnableEdgeMollifier = 1u << 1u,
	kIpcFlagEnableSelfCollision = 1u << 2u,
	kIpcFlagDefault = kIpcFlagEnableFriction | kIpcFlagEnableEdgeMollifier | kIpcFlagEnableSelfCollision,
};

// ============================================================================
// Exact Shared C++20 / Metal 3.1 GPU POD Structs
// ============================================================================

// 48-byte simulated vertex state (3 x 128-bit coalesced loads).
struct alignas( 16 ) IpcVertexGpu {
	float posX;
	float posY;
	float posZ;
	float invMass;

	float velX;
	float velY;
	float velZ;
	uint32_t bodyId;

	float prevPosX;
	float prevPosY;
	float prevPosZ;
	uint32_t flags;
};
static_assert( sizeof( IpcVertexGpu ) == 48u, "IpcVertexGpu ABI must be 48 bytes" );
static_assert( alignof( IpcVertexGpu ) == 16u, "IpcVertexGpu ABI must be 16-byte aligned" );

// 16-byte triangle surface primitive.
struct alignas( 16 ) IpcTriangleGpu {
	uint32_t i0;
	uint32_t i1;
	uint32_t i2;
	uint32_t bodyId;
};
static_assert( sizeof( IpcTriangleGpu ) == 16u, "IpcTriangleGpu ABI must be 16 bytes" );
static_assert( alignof( IpcTriangleGpu ) == 16u, "IpcTriangleGpu ABI must be 16-byte aligned" );

// 16-byte edge primitive.
struct alignas( 16 ) IpcEdgeGpu {
	uint32_t i0;
	uint32_t i1;
	uint32_t bodyId;
	uint32_t flags;
};
static_assert( sizeof( IpcEdgeGpu ) == 16u, "IpcEdgeGpu ABI must be 16 bytes" );
static_assert( alignof( IpcEdgeGpu ) == 16u, "IpcEdgeGpu ABI must be 16-byte aligned" );

// 64-byte active PT or EE contact stencil.
// For PT: i0 = point, (i1, i2, i3) = triangle vertices; weights = (+1, -u0, -u1, -u2).
// For EE: (i0, i1) = edge A, (i2, i3) = edge B; weights = (1-s, s, -(1-t), -t).
struct alignas( 16 ) IpcContactPairGpu {
	uint32_t kind;
	uint32_t i0;
	uint32_t i1;
	uint32_t i2;

	uint32_t i3;
	float distanceM;
	float laggedNormalForceN;
	float frictionCoeff;

	float w0;
	float w1;
	float w2;
	float w3;

	float normalX;
	float normalY;
	float normalZ;
	float mollifierWeight;
};
static_assert( sizeof( IpcContactPairGpu ) == 64u, "IpcContactPairGpu ABI must be 64 bytes" );
static_assert( alignof( IpcContactPairGpu ) == 16u, "IpcContactPairGpu ABI must be 16-byte aligned" );

// 32-byte per-vertex accumulated barrier + friction force & SPD Hessian diagonal.
struct alignas( 16 ) IpcVertexForceHessGpu {
	float forceX;
	float forceY;
	float forceZ;
	float energyContribJ;

	float hessDiagX;
	float hessDiagY;
	float hessDiagZ;
	uint32_t contactCount;
};
static_assert( sizeof( IpcVertexForceHessGpu ) == 32u, "IpcVertexForceHessGpu ABI must be 32 bytes" );
static_assert( alignof( IpcVertexForceHessGpu ) == 16u, "IpcVertexForceHessGpu ABI must be 16-byte aligned" );

// Power-of-two 64-bit signed fixed-point scales for wait-free, order-independent GPU accumulation.
// Force/Hessian: 2^20 (~9.5e-7 resolution, +/-4.0e12 range); Energy: 2^24 (~6.0e-8 J resolution, +/-2.5e11 J range).
ORRA_IPC_CONST float kIpcFixedForceScale = 1048576.0f;
ORRA_IPC_CONST float kIpcInvFixedForceScale = 1.0f / 1048576.0f;
ORRA_IPC_CONST float kIpcFixedForceMaxMag = 4.0e12f;
ORRA_IPC_CONST float kIpcFixedEnergyScale = 16777216.0f;
ORRA_IPC_CONST float kIpcInvFixedEnergyScale = 1.0f / 16777216.0f;
ORRA_IPC_CONST float kIpcFixedEnergyMaxMag = 2.5e11f;

// 64-byte per-vertex 64-bit fixed-point accumulator (split lo/hi uint32 for wait-free atomic_fetch_add).
struct alignas( 16 ) IpcVertexForceHessFixedGpu {
	uint32_t forceXLo;
	uint32_t forceXHi;
	uint32_t forceYLo;
	uint32_t forceYHi;

	uint32_t forceZLo;
	uint32_t forceZHi;
	uint32_t energyLo;
	uint32_t energyHi;

	uint32_t hessDiagXLo;
	uint32_t hessDiagXHi;
	uint32_t hessDiagYLo;
	uint32_t hessDiagYHi;

	uint32_t hessDiagZLo;
	uint32_t hessDiagZHi;
	uint32_t contactCount;
	uint32_t pad0;
};
static_assert( sizeof( IpcVertexForceHessFixedGpu ) == 64u, "IpcVertexForceHessFixedGpu ABI must be 64 bytes" );
static_assert( alignof( IpcVertexForceHessFixedGpu ) == 16u,
			   "IpcVertexForceHessFixedGpu ABI must be 16-byte aligned" );

#ifdef __METAL_VERSION__
// Metal 3.1 atomic mirror of IpcVertexForceHessGpu (exact 32-byte layout preserved for ABI).
struct alignas( 16 ) IpcVertexForceHessAtomicGpu {
	metal::atomic_uint forceXBits;
	metal::atomic_uint forceYBits;
	metal::atomic_uint forceZBits;
	metal::atomic_uint energyBits;

	metal::atomic_uint hessDiagXBits;
	metal::atomic_uint hessDiagYBits;
	metal::atomic_uint hessDiagZBits;
	metal::atomic_uint contactCount;
};
static_assert( sizeof( IpcVertexForceHessAtomicGpu ) == 32u,
			   "IpcVertexForceHessAtomicGpu ABI must match IpcVertexForceHessGpu (32 bytes)" );
static_assert( alignof( IpcVertexForceHessAtomicGpu ) == 16u,
			   "IpcVertexForceHessAtomicGpu ABI must be 16-byte aligned" );

// Metal 3.1 lock-free atomic mirror of IpcVertexForceHessFixedGpu (exact 64-byte layout).
struct alignas( 16 ) IpcVertexForceHessFixedAtomicGpu {
	metal::atomic_uint forceXLo;
	metal::atomic_uint forceXHi;
	metal::atomic_uint forceYLo;
	metal::atomic_uint forceYHi;

	metal::atomic_uint forceZLo;
	metal::atomic_uint forceZHi;
	metal::atomic_uint energyLo;
	metal::atomic_uint energyHi;

	metal::atomic_uint hessDiagXLo;
	metal::atomic_uint hessDiagXHi;
	metal::atomic_uint hessDiagYLo;
	metal::atomic_uint hessDiagYHi;

	metal::atomic_uint hessDiagZLo;
	metal::atomic_uint hessDiagZHi;
	metal::atomic_uint contactCount;
	metal::atomic_uint pad0;
};
static_assert( sizeof( IpcVertexForceHessFixedAtomicGpu ) == 64u,
			   "IpcVertexForceHessFixedAtomicGpu ABI must match IpcVertexForceHessFixedGpu (64 bytes)" );
static_assert( alignof( IpcVertexForceHessFixedAtomicGpu ) == 16u,
			   "IpcVertexForceHessFixedAtomicGpu ABI must be 16-byte aligned" );
#endif

// 32-byte per-pair diagnostic & energy readout.
struct alignas( 16 ) IpcPairEvalOutputGpu {
	float distanceM;
	float barrierValue;
	float barrierGrad;
	float barrierHessSpd;

	float normalForceMagN;
	float frictionForceMagN;
	float slipSpeedMps;
	float activeFlag;
};
static_assert( sizeof( IpcPairEvalOutputGpu ) == 32u, "IpcPairEvalOutputGpu ABI must be 32 bytes" );
static_assert( alignof( IpcPairEvalOutputGpu ) == 16u, "IpcPairEvalOutputGpu ABI must be 16-byte aligned" );

// 16-byte atomic pair counters for spatial-hash collection.
struct alignas( 16 ) IpcPairCountersGpu {
	uint32_t ptPairCount;
	uint32_t eePairCount;
	uint32_t totalPairCount;
	uint32_t overflowCount;
};
static_assert( sizeof( IpcPairCountersGpu ) == 16u, "IpcPairCountersGpu ABI must be 16 bytes" );
static_assert( alignof( IpcPairCountersGpu ) == 16u, "IpcPairCountersGpu ABI must be 16-byte aligned" );

#ifdef __METAL_VERSION__
struct alignas( 16 ) IpcPairCountersAtomicGpu {
	metal::atomic_uint ptPairCount;
	metal::atomic_uint eePairCount;
	metal::atomic_uint totalPairCount;
	metal::atomic_uint overflowCount;
};
static_assert( sizeof( IpcPairCountersAtomicGpu ) == 16u,
			   "IpcPairCountersAtomicGpu ABI must match IpcPairCountersGpu (16 bytes)" );
static_assert( alignof( IpcPairCountersAtomicGpu ) == 16u,
			   "IpcPairCountersAtomicGpu ABI must be 16-byte aligned" );
#endif

// 16-byte explicit overflow & broadphase saturation telemetry (zero silent drops).
struct alignas( 16 ) IpcOverflowTelemetryGpu {
	uint32_t triHashBucketOverflowCount;
	uint32_t edgeHashBucketOverflowCount;
	uint32_t contactPairOverflowCount;
	uint32_t cellSpanClippedCount;
};
static_assert( sizeof( IpcOverflowTelemetryGpu ) == 16u, "IpcOverflowTelemetryGpu ABI must be 16 bytes" );
static_assert( alignof( IpcOverflowTelemetryGpu ) == 16u, "IpcOverflowTelemetryGpu ABI must be 16-byte aligned" );

#ifdef __METAL_VERSION__
struct alignas( 16 ) IpcOverflowTelemetryAtomicGpu {
	metal::atomic_uint triHashBucketOverflowCount;
	metal::atomic_uint edgeHashBucketOverflowCount;
	metal::atomic_uint contactPairOverflowCount;
	metal::atomic_uint cellSpanClippedCount;
};
static_assert( sizeof( IpcOverflowTelemetryAtomicGpu ) == 16u,
			   "IpcOverflowTelemetryAtomicGpu ABI must match IpcOverflowTelemetryGpu (16 bytes)" );
static_assert( alignof( IpcOverflowTelemetryAtomicGpu ) == 16u,
			   "IpcOverflowTelemetryAtomicGpu ABI must be 16-byte aligned" );
#endif

// 16-byte indirect dispatch record (first 12 bytes = MTLDispatchThreadgroupsIndirectArguments).
struct alignas( 16 ) IpcIndirectDispatchArgsGpu {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
	uint32_t pad0;
};
static_assert( sizeof( IpcIndirectDispatchArgsGpu ) == 16u, "IpcIndirectDispatchArgsGpu ABI must be 16 bytes" );
static_assert( alignof( IpcIndirectDispatchArgsGpu ) == 16u,
			   "IpcIndirectDispatchArgsGpu ABI must be 16-byte aligned" );

// 96-byte GPU simulation uniform block.
struct alignas( 16 ) IpcUniformsGpu {
	uint32_t vertexCount;
	uint32_t triangleCount;
	uint32_t edgeCount;
	uint32_t hashBucketCount;

	uint32_t hashBucketMask;
	uint32_t bucketCapacity;
	uint32_t maxPairs;
	uint32_t maxCellSpan;

	float dHatM;
	float barrierStiffness;
	float cellSizeM;
	float invCellSizeM;

	float frictionCoeff;
	float frictionEpsVMps;
	float dtS;
	float spdFloor;

	float edgeMollifierEps;
	float minDistanceFloorM;
	float ccdSafetyFactor;
	uint32_t flags;

	uint32_t activePairCount;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( IpcUniformsGpu ) == 96u, "IpcUniformsGpu ABI must be 96 bytes" );
static_assert( alignof( IpcUniformsGpu ) == 16u, "IpcUniformsGpu ABI must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<IpcVertexGpu> && std::is_standard_layout_v<IpcVertexGpu> );
static_assert( std::is_trivially_copyable_v<IpcTriangleGpu> && std::is_standard_layout_v<IpcTriangleGpu> );
static_assert( std::is_trivially_copyable_v<IpcEdgeGpu> && std::is_standard_layout_v<IpcEdgeGpu> );
static_assert( std::is_trivially_copyable_v<IpcContactPairGpu> && std::is_standard_layout_v<IpcContactPairGpu> );
static_assert( std::is_trivially_copyable_v<IpcVertexForceHessGpu> &&
			   std::is_standard_layout_v<IpcVertexForceHessGpu> );
static_assert( std::is_trivially_copyable_v<IpcVertexForceHessFixedGpu> &&
			   std::is_standard_layout_v<IpcVertexForceHessFixedGpu> );
static_assert( std::is_trivially_copyable_v<IpcPairEvalOutputGpu> &&
			   std::is_standard_layout_v<IpcPairEvalOutputGpu> );
static_assert( std::is_trivially_copyable_v<IpcPairCountersGpu> &&
			   std::is_standard_layout_v<IpcPairCountersGpu> );
static_assert( std::is_trivially_copyable_v<IpcOverflowTelemetryGpu> &&
			   std::is_standard_layout_v<IpcOverflowTelemetryGpu> );
static_assert( std::is_trivially_copyable_v<IpcIndirectDispatchArgsGpu> &&
			   std::is_standard_layout_v<IpcIndirectDispatchArgsGpu> );
static_assert( std::is_trivially_copyable_v<IpcUniformsGpu> && std::is_standard_layout_v<IpcUniformsGpu> );
#endif

// ============================================================================
// Single-Source-of-Truth Deterministic Math & IPC Kernels (CPU == Metal 3.1)
// ============================================================================

namespace ipc_detail {

inline IpcF3 ipcMakeF3( float x, float y, float z ) {
#ifdef __METAL_VERSION__
	return metal::float3( x, y, z );
#else
	return simd_make_float3( x, y, z );
#endif
}

inline uint32_t ipcFloatToBits( float x ) {
#ifdef __METAL_VERSION__
	return as_type<uint32_t>( x );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return bits;
#endif
}

inline bool ipcIsFinite( float x ) {
	return ( ipcFloatToBits( x ) & 0x7F800000u ) != 0x7F800000u;
}

inline float ipcAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float ipcMin( float a, float b ) {
	return ( a < b ) ? a : b;
}

inline float ipcMax( float a, float b ) {
	return ( a > b ) ? a : b;
}

inline float ipcClamp( float x, float lo, float hi ) {
	return ( x < lo ) ? lo : ( ( x > hi ) ? hi : x );
}

inline float ipcDiv( float num, float den ) {
	ORRA_IPC_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( num, den );
#else
	return num / den;
#endif
}

inline float ipcSqrt( float x ) {
	ORRA_IPC_NO_FP_CONTRACT
	const float cx = ( x > 0.0f ) ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( cx );
#else
	return std::sqrt( cx );
#endif
}

inline float ipcLog( float x ) {
	ORRA_IPC_NO_FP_CONTRACT
	const float cx = ( x > 1.0e-30f ) ? x : 1.0e-30f;
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float ipcFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

inline IpcF3 ipcAdd( IpcF3 a, IpcF3 b ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcMakeF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

inline IpcF3 ipcSub( IpcF3 a, IpcF3 b ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcMakeF3( a.x - b.x, a.y - b.y, a.z - b.z );
}

inline IpcF3 ipcScale( IpcF3 a, float s ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcMakeF3( a.x * s, a.y * s, a.z * s );
}

inline float ipcDot( IpcF3 a, IpcF3 b ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ( a.x * b.x + a.y * b.y ) + a.z * b.z;
}

inline IpcF3 ipcCross( IpcF3 a, IpcF3 b ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcMakeF3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

inline float ipcLengthSq( IpcF3 a ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcDot( a, a );
}

inline float ipcLength( IpcF3 a ) {
	ORRA_IPC_NO_FP_CONTRACT
	return ipcSqrt( ipcLengthSq( a ) );
}

inline uint32_t ipcHashCell( int32_t cx, int32_t cy, int32_t cz, uint32_t bucketMask ) {
	const uint32_t hx = static_cast<uint32_t>( cx ) * 73856093u;
	const uint32_t hy = static_cast<uint32_t>( cy ) * 19349663u;
	const uint32_t hz = static_cast<uint32_t>( cz ) * 83492791u;
	return ( hx ^ hy ^ hz ) & bucketMask;
}

inline int32_t ipcQuantizeCoord( float x, float invCellSize ) {
	ORRA_IPC_NO_FP_CONTRACT
	const float scaled = ipcClamp( x * invCellSize, -1.0e6f, 1.0e6f );
	return static_cast<int32_t>( ipcFloor( scaled ) );
}

inline bool ipcComputeCellBoundsChecked( IpcF3 bMin, IpcF3 bMax, float pad, float invCellSize, uint32_t maxSpan,
										 ORRA_IPC_THREAD int32_t& minX, ORRA_IPC_THREAD int32_t& minY,
										 ORRA_IPC_THREAD int32_t& minZ, ORRA_IPC_THREAD int32_t& maxX,
										 ORRA_IPC_THREAD int32_t& maxY, ORRA_IPC_THREAD int32_t& maxZ ) {
	ORRA_IPC_NO_FP_CONTRACT
	minX = ipcQuantizeCoord( bMin.x - pad, invCellSize );
	minY = ipcQuantizeCoord( bMin.y - pad, invCellSize );
	minZ = ipcQuantizeCoord( bMin.z - pad, invCellSize );
	maxX = ipcQuantizeCoord( bMax.x + pad, invCellSize );
	maxY = ipcQuantizeCoord( bMax.y + pad, invCellSize );
	maxZ = ipcQuantizeCoord( bMax.z + pad, invCellSize );
	const int32_t spanLim = ( maxSpan > 0u ) ? static_cast<int32_t>( maxSpan - 1u ) : 0;
	bool clipped = false;
	if ( maxX - minX > spanLim ) {
		maxX = minX + spanLim;
		clipped = true;
	}
	if ( maxY - minY > spanLim ) {
		maxY = minY + spanLim;
		clipped = true;
	}
	if ( maxZ - minZ > spanLim ) {
		maxZ = minZ + spanLim;
		clipped = true;
	}
	return clipped;
}

inline void ipcComputeCellBounds( IpcF3 bMin, IpcF3 bMax, float pad, float invCellSize, uint32_t maxSpan,
								  ORRA_IPC_THREAD int32_t& minX, ORRA_IPC_THREAD int32_t& minY,
								  ORRA_IPC_THREAD int32_t& minZ, ORRA_IPC_THREAD int32_t& maxX,
								  ORRA_IPC_THREAD int32_t& maxY, ORRA_IPC_THREAD int32_t& maxZ ) {
	(void)ipcComputeCellBoundsChecked( bMin, bMax, pad, invCellSize, maxSpan, minX, minY, minZ, maxX, maxY, maxZ );
}

} // namespace ipc_detail

// ============================================================================
// 1. Smooth C^2 IPC Log-Barrier Potential b(d, dHat), b'(d), b''(d) & SPD Proj
// ============================================================================

inline float ipcBarrierValue( float d, float dHat ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( dHat <= 0.0f || d >= dHat || !ipcIsFinite( d ) ) {
		return 0.0f;
	}
	const float dSafe = ipcMax( d, 1.0e-12f * dHat );
	const float diff = dSafe - dHat;
	const float ratio = ipcDiv( dSafe, dHat );
	return -( diff * diff ) * ipcLog( ratio );
}

inline float ipcBarrierGrad( float d, float dHat ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( dHat <= 0.0f || d >= dHat || !ipcIsFinite( d ) ) {
		return 0.0f;
	}
	const float dSafe = ipcMax( d, 1.0e-12f * dHat );
	const float diff = dSafe - dHat;
	const float ratio = ipcDiv( dSafe, dHat );
	return -2.0f * diff * ipcLog( ratio ) - ipcDiv( diff * diff, dSafe );
}

inline float ipcBarrierHess( float d, float dHat ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( dHat <= 0.0f || d >= dHat || !ipcIsFinite( d ) ) {
		return 0.0f;
	}
	const float dSafe = ipcMax( d, 1.0e-12f * dHat );
	const float ratio = ipcDiv( dSafe, dHat );
	const float gap = dHat - dSafe;
	return -2.0f * ipcLog( ratio ) + ipcDiv( gap * ( dHat + 3.0f * dSafe ), dSafe * dSafe );
}

inline float ipcBarrierHessSpd( float d, float dHat, float spdFloor ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( dHat <= 0.0f || d >= dHat || !ipcIsFinite( d ) ) {
		return 0.0f;
	}
	return ipcMax( spdFloor, ipcBarrierHess( d, dHat ) );
}

// Exact analytical SPD projection of the 3x3 spatial barrier Hessian:
//   nabla^2_r [kappa * b(||r||, dHat)] = kappa * [ b''(d) * n*n^T + (b'(d)/d) * (I - n*n^T) ].
// Since b'(d) < 0 and b''(d) > 0 for 0 < d < dHat, clamping negative eigenvalues yields
//   H_spd = kappa * max(0, b''(d)) * n*n^T + spdFloor * I_3.
inline void ipcBarrierSpatialHessian3x3Spd( float d, float dHat, float kappa, IpcF3 n, float spdFloor,
											ORRA_IPC_THREAD float* outH ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( dHat <= 0.0f || d >= dHat || kappa <= 0.0f || !ipcIsFinite( d ) ) {
		for ( uint32_t k = 0u; k < 9u; ++k ) {
			outH[k] = 0.0f;
		}
		return;
	}
	const float hNormal = kappa * ipcMax( 0.0f, ipcBarrierHess( d, dHat ) );
	const float numPsdFloor = 2.0e-6f * hNormal;
	const float hTang = ipcMax( ipcMax( 0.0f, spdFloor ), numPsdFloor );
	const float dLam = ipcMax( 0.0f, hNormal - hTang );
	outH[0] = hTang + dLam * n.x * n.x;
	outH[1] = dLam * n.x * n.y;
	outH[2] = dLam * n.x * n.z;
	outH[3] = outH[1];
	outH[4] = hTang + dLam * n.y * n.y;
	outH[5] = dLam * n.y * n.z;
	outH[6] = outH[2];
	outH[7] = outH[5];
	outH[8] = hTang + dLam * n.z * n.z;
}

// General symmetric 3x3 cyclic Jacobi SPD projector (clamps eigenvalues >= eigFloor).
inline void ipcProjectSymMat3Spd( const ORRA_IPC_THREAD float* aIn, float eigFloor,
								  ORRA_IPC_THREAD float* outSpd ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	float m[9];
	m[0] = aIn[0];
	m[1] = 0.5f * ( aIn[1] + aIn[3] );
	m[2] = 0.5f * ( aIn[2] + aIn[6] );
	m[3] = m[1];
	m[4] = aIn[4];
	m[5] = 0.5f * ( aIn[5] + aIn[7] );
	m[6] = m[2];
	m[7] = m[5];
	m[8] = aIn[8];

	float v[9];
	v[0] = 1.0f;
	v[1] = 0.0f;
	v[2] = 0.0f;
	v[3] = 0.0f;
	v[4] = 1.0f;
	v[5] = 0.0f;
	v[6] = 0.0f;
	v[7] = 0.0f;
	v[8] = 1.0f;

	const uint32_t pairs[3][2] = { { 0u, 1u }, { 0u, 2u }, { 1u, 2u } };
	for ( uint32_t sweep = 0u; sweep < 6u; ++sweep ) {
		for ( uint32_t pi = 0u; pi < 3u; ++pi ) {
			const uint32_t p = pairs[pi][0];
			const uint32_t q = pairs[pi][1];
			const float apq = m[p * 3u + q];
			if ( ipcAbs( apq ) <= 1.0e-12f ) {
				continue;
			}
			const float app = m[p * 3u + p];
			const float aqq = m[q * 3u + q];
			const float tau = ipcDiv( aqq - app, 2.0f * apq );
			const float t = ( tau >= 0.0f ) ? ipcDiv( 1.0f, tau + ipcSqrt( 1.0f + tau * tau ) )
											: ipcDiv( -1.0f, -tau + ipcSqrt( 1.0f + tau * tau ) );
			const float c = ipcDiv( 1.0f, ipcSqrt( 1.0f + t * t ) );
			const float s = t * c;

			m[p * 3u + p] = app - t * apq;
			m[q * 3u + q] = aqq + t * apq;
			m[p * 3u + q] = 0.0f;
			m[q * 3u + p] = 0.0f;

			const uint32_t r = 3u - p - q;
			const float apr = m[p * 3u + r];
			const float aqr = m[q * 3u + r];
			const float newApr = c * apr - s * aqr;
			const float newAqr = s * apr + c * aqr;
			m[p * 3u + r] = newApr;
			m[r * 3u + p] = newApr;
			m[q * 3u + r] = newAqr;
			m[r * 3u + q] = newAqr;

			for ( uint32_t row = 0u; row < 3u; ++row ) {
				const float vp = v[row * 3u + p];
				const float vq = v[row * 3u + q];
				v[row * 3u + p] = c * vp - s * vq;
				v[row * 3u + q] = s * vp + c * vq;
			}
		}
	}

	const float maxEig = ipcMax( 0.0f, ipcMax( m[0], ipcMax( m[4], m[8] ) ) );
	const float safeFloor = ipcMax( eigFloor, 2.0e-6f * maxEig );
	const float l0 = ipcMax( m[0], safeFloor );
	const float l1 = ipcMax( m[4], safeFloor );
	const float l2 = ipcMax( m[8], safeFloor );

	for ( uint32_t r = 0u; r < 3u; ++r ) {
		for ( uint32_t c = 0u; c < 3u; ++c ) {
			outSpd[r * 3u + c] =
				( v[r * 3u + 0u] * l0 * v[c * 3u + 0u] + v[r * 3u + 1u] * l1 * v[c * 3u + 1u] ) +
				v[r * 3u + 2u] * l2 * v[c * 3u + 2u];
		}
	}
}

// ============================================================================
// 2. Smooth Lagged IPC Coulomb Friction Mollifier (C^1/C^2 at u = epsV)
// ============================================================================

inline float ipcFrictionMollifierF0( float u, float epsV ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	const float uPos = ipcMax( 0.0f, u );
	const float ev = ipcMax( epsV, 1.0e-8f );
	if ( uPos >= ev ) {
		return uPos;
	}
	const float q = ipcDiv( uPos, ev );
	return ( ( -1.0f / 3.0f ) * ( q * q * q ) + ( q * q ) + ( 1.0f / 3.0f ) ) * ev;
}

inline float ipcFrictionMollifierF1( float u, float epsV ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	const float uPos = ipcMax( 0.0f, u );
	const float ev = ipcMax( epsV, 1.0e-8f );
	if ( uPos >= ev ) {
		return 1.0f;
	}
	const float q = ipcDiv( uPos, ev );
	return -( q * q ) + 2.0f * q;
}

inline float ipcFrictionMollifierF1OverU( float u, float epsV ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	const float uPos = ipcMax( 0.0f, u );
	const float ev = ipcMax( epsV, 1.0e-8f );
	if ( uPos >= ev ) {
		return ipcDiv( 1.0f, uPos );
	}
	const float invEv = ipcDiv( 1.0f, ev );
	return ( 2.0f - uPos * invEv ) * invEv;
}

inline float ipcFrictionMollifierF2( float u, float epsV ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	const float uPos = ipcMax( 0.0f, u );
	const float ev = ipcMax( epsV, 1.0e-8f );
	if ( uPos >= ev ) {
		return 0.0f;
	}
	const float invEv = ipcDiv( 1.0f, ev );
	return 2.0f * ( 1.0f - uPos * invEv ) * invEv;
}

// Smooth parallel-edge mollifier weight m(x) = f_m(||eA x eB||^2 / epsX) (Li et al. 2020 Sec 4.3).
inline float ipcEdgeEdgeMollifierWeight( IpcF3 a0, IpcF3 a1, IpcF3 b0, IpcF3 b1, float epsX ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;
	if ( epsX <= 0.0f ) {
		return 1.0f;
	}
	const IpcF3 ea = ipcSub( a1, a0 );
	const IpcF3 eb = ipcSub( b1, b0 );
	const float c2 = ipcLengthSq( ipcCross( ea, eb ) );
	const float scale = epsX * ipcMax( 1.0e-12f, ipcLengthSq( ea ) * ipcLengthSq( eb ) );
	if ( c2 >= scale ) {
		return 1.0f;
	}
	const float y = ipcDiv( c2, scale );
	return y * ( 2.0f - y );
}

// ============================================================================
// 3. Exact Point-Triangle (PT) and Edge-Edge (EE) Unsigned Distance Queries
// ============================================================================

struct IpcPtDistanceResult {
	float distanceM;
	float bary0;
	float bary1;
	float bary2;
	IpcF3 closestPt;
	IpcF3 normal;
	uint32_t voronoiRegion; // 0..2 = vertices, 3..5 = edges, 6 = interior face
};

inline IpcPtDistanceResult ipcClosestPointTriangle( IpcF3 p, IpcF3 a, IpcF3 b, IpcF3 c ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;

	const IpcF3 ab = ipcSub( b, a );
	const IpcF3 ac = ipcSub( c, a );
	const IpcF3 ap = ipcSub( p, a );

	float u0 = 1.0f;
	float u1 = 0.0f;
	float u2 = 0.0f;
	uint32_t region = 0u;

	const float d1 = ipcDot( ab, ap );
	const float d2 = ipcDot( ac, ap );
	bool resolved = false;

	if ( d1 <= 0.0f && d2 <= 0.0f ) {
		u0 = 1.0f;
		u1 = 0.0f;
		u2 = 0.0f;
		region = 0u;
		resolved = true;
	}

	const IpcF3 bp = ipcSub( p, b );
	const float d3 = ipcDot( ab, bp );
	const float d4 = ipcDot( ac, bp );
	if ( !resolved && d3 >= 0.0f && d4 <= d3 ) {
		u0 = 0.0f;
		u1 = 1.0f;
		u2 = 0.0f;
		region = 1u;
		resolved = true;
	}

	const float vc = d1 * d4 - d3 * d2;
	if ( !resolved && vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f ) {
		const float denom = d1 - d3;
		const float v = ( denom > 1.0e-20f ) ? ipcClamp( ipcDiv( d1, denom ), 0.0f, 1.0f ) : 0.0f;
		u0 = 1.0f - v;
		u1 = v;
		u2 = 0.0f;
		region = 3u;
		resolved = true;
	}

	const IpcF3 cp = ipcSub( p, c );
	const float d5 = ipcDot( ab, cp );
	const float d6 = ipcDot( ac, cp );
	if ( !resolved && d6 >= 0.0f && d5 <= d6 ) {
		u0 = 0.0f;
		u1 = 0.0f;
		u2 = 1.0f;
		region = 2u;
		resolved = true;
	}

	const float vb = d5 * d2 - d1 * d6;
	if ( !resolved && vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f ) {
		const float denom = d2 - d6;
		const float w = ( denom > 1.0e-20f ) ? ipcClamp( ipcDiv( d2, denom ), 0.0f, 1.0f ) : 0.0f;
		u0 = 1.0f - w;
		u1 = 0.0f;
		u2 = w;
		region = 4u;
		resolved = true;
	}

	const float va = d3 * d6 - d5 * d4;
	if ( !resolved && va <= 0.0f && ( d4 - d3 ) >= 0.0f && ( d5 - d6 ) >= 0.0f ) {
		const float num = d4 - d3;
		const float denom = num + ( d5 - d6 );
		const float w = ( denom > 1.0e-20f ) ? ipcClamp( ipcDiv( num, denom ), 0.0f, 1.0f ) : 0.0f;
		u0 = 0.0f;
		u1 = 1.0f - w;
		u2 = w;
		region = 5u;
		resolved = true;
	}

	if ( !resolved ) {
		const float denomSum = va + vb + vc;
		if ( denomSum > 1.0e-20f ) {
			const float invDenom = ipcDiv( 1.0f, denomSum );
			u1 = ipcClamp( vb * invDenom, 0.0f, 1.0f );
			u2 = ipcClamp( vc * invDenom, 0.0f, 1.0f );
			u0 = ipcMax( 0.0f, 1.0f - u1 - u2 );
			const float s = u0 + u1 + u2;
			if ( s > 1.0e-20f ) {
				const float invS = ipcDiv( 1.0f, s );
				u0 *= invS;
				u1 *= invS;
				u2 *= invS;
			}
			region = 6u;
		} else {
			// Degenerate (collinear/zero-area) triangle fallback: pick closest of the 3 edges.
			const float lenAb2 = ipcLengthSq( ab );
			const float tAb = ( lenAb2 > 1.0e-20f ) ? ipcClamp( ipcDiv( d1, lenAb2 ), 0.0f, 1.0f ) : 0.0f;
			const IpcF3 qAb = ipcAdd( a, ipcScale( ab, tAb ) );
			const float distAb2 = ipcLengthSq( ipcSub( p, qAb ) );

			const float lenAc2 = ipcLengthSq( ac );
			const float tAc = ( lenAc2 > 1.0e-20f ) ? ipcClamp( ipcDiv( d2, lenAc2 ), 0.0f, 1.0f ) : 0.0f;
			const IpcF3 qAc = ipcAdd( a, ipcScale( ac, tAc ) );
			const float distAc2 = ipcLengthSq( ipcSub( p, qAc ) );

			const IpcF3 bc = ipcSub( c, b );
			const float lenBc2 = ipcLengthSq( bc );
			const float tBc =
				( lenBc2 > 1.0e-20f ) ? ipcClamp( ipcDiv( ipcDot( bc, bp ), lenBc2 ), 0.0f, 1.0f ) : 0.0f;
			const IpcF3 qBc = ipcAdd( b, ipcScale( bc, tBc ) );
			const float distBc2 = ipcLengthSq( ipcSub( p, qBc ) );

			if ( distAb2 <= distAc2 && distAb2 <= distBc2 ) {
				u0 = 1.0f - tAb;
				u1 = tAb;
				u2 = 0.0f;
				region = 3u;
			} else if ( distAc2 <= distBc2 ) {
				u0 = 1.0f - tAc;
				u1 = 0.0f;
				u2 = tAc;
				region = 4u;
			} else {
				u0 = 0.0f;
				u1 = 1.0f - tBc;
				u2 = tBc;
				region = 5u;
			}
		}
	}

	const IpcF3 closest = ipcAdd( ipcAdd( ipcScale( a, u0 ), ipcScale( b, u1 ) ), ipcScale( c, u2 ) );
	const IpcF3 diff = ipcSub( p, closest );
	const float dist = ipcLength( diff );

	IpcF3 n;
	if ( dist > 1.0e-12f ) {
		n = ipcScale( diff, ipcDiv( 1.0f, dist ) );
	} else {
		const IpcF3 triN = ipcCross( ab, ac );
		const float triNLen = ipcLength( triN );
		n = ( triNLen > 1.0e-12f ) ? ipcScale( triN, ipcDiv( 1.0f, triNLen ) ) : ipcMakeF3( 0.0f, 0.0f, 1.0f );
	}

	IpcPtDistanceResult res;
	res.distanceM = dist;
	res.bary0 = u0;
	res.bary1 = u1;
	res.bary2 = u2;
	res.closestPt = closest;
	res.normal = n;
	res.voronoiRegion = region;
	return res;
}

struct IpcEeDistanceResult {
	float distanceM;
	float s;
	float t;
	IpcF3 closestA;
	IpcF3 closestB;
	IpcF3 normal;
	uint32_t parallelFlag;
};

inline IpcEeDistanceResult ipcClosestEdgeEdge( IpcF3 a0, IpcF3 a1, IpcF3 b0, IpcF3 b1 ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;

	const IpcF3 d1 = ipcSub( a1, a0 );
	const IpcF3 d2 = ipcSub( b1, b0 );
	const IpcF3 r = ipcSub( a0, b0 );
	const float a = ipcDot( d1, d1 );
	const float e = ipcDot( d2, d2 );
	const float f = ipcDot( d2, r );

	float s = 0.0f;
	float t = 0.0f;
	uint32_t isParallel = 0u;

	if ( a <= 1.0e-20f && e <= 1.0e-20f ) {
		s = 0.0f;
		t = 0.0f;
	} else if ( a <= 1.0e-20f ) {
		s = 0.0f;
		t = ipcClamp( ipcDiv( f, e ), 0.0f, 1.0f );
	} else {
		const float c = ipcDot( d1, r );
		if ( e <= 1.0e-20f ) {
			t = 0.0f;
			s = ipcClamp( ipcDiv( -c, a ), 0.0f, 1.0f );
		} else {
			const float b = ipcDot( d1, d2 );
			const float denom = a * e - b * b;
			if ( denom > 1.0e-12f * a * e ) {
				s = ipcClamp( ipcDiv( b * f - c * e, denom ), 0.0f, 1.0f );
			} else {
				// Parallel edges: center s in the overlap interval of B projected onto A.
				isParallel = 1u;
				const float sB0 = ipcDiv( -c, a );
				const float sB1 = ipcDiv( b - c, a );
				const float lo = ipcClamp( ipcMin( sB0, sB1 ), 0.0f, 1.0f );
				const float hi = ipcClamp( ipcMax( sB0, sB1 ), 0.0f, 1.0f );
				s = 0.5f * ( lo + hi );
			}
			t = ipcDiv( b * s + f, e );
			if ( t < 0.0f ) {
				t = 0.0f;
				s = ipcClamp( ipcDiv( -c, a ), 0.0f, 1.0f );
			} else if ( t > 1.0f ) {
				t = 1.0f;
				s = ipcClamp( ipcDiv( b - c, a ), 0.0f, 1.0f );
			}
		}
	}

	const IpcF3 cA = ipcAdd( a0, ipcScale( d1, s ) );
	const IpcF3 cB = ipcAdd( b0, ipcScale( d2, t ) );
	const IpcF3 diff = ipcSub( cA, cB );
	const float dist = ipcLength( diff );

	IpcF3 n;
	if ( dist > 1.0e-12f ) {
		n = ipcScale( diff, ipcDiv( 1.0f, dist ) );
	} else {
		const IpcF3 cr = ipcCross( d1, d2 );
		const float crLen = ipcLength( cr );
		n = ( crLen > 1.0e-12f ) ? ipcScale( cr, ipcDiv( 1.0f, crLen ) ) : ipcMakeF3( 0.0f, 0.0f, 1.0f );
	}

	IpcEeDistanceResult res;
	res.distanceM = dist;
	res.s = s;
	res.t = t;
	res.closestA = cA;
	res.closestB = cB;
	res.normal = n;
	res.parallelFlag = isParallel;
	return res;
}

// ============================================================================
// 4. Unified Single-Source-of-Truth Pair Barrier + Smooth Friction Evaluator
// ============================================================================

inline void ipcEvaluatePairForceAndHessDiag( IpcContactPairGpu pair, IpcF3 p0, IpcF3 p1, IpcF3 p2, IpcF3 p3,
											 IpcF3 v0, IpcF3 v1, IpcF3 v2, IpcF3 v3, IpcUniformsGpu u,
											 ORRA_IPC_THREAD IpcF3* outForces,
											 ORRA_IPC_THREAD IpcF3* outHessDiag,
											 ORRA_IPC_THREAD IpcPairEvalOutputGpu& outDiag ) {
	ORRA_IPC_NO_FP_CONTRACT
	using namespace ipc_detail;

	for ( uint32_t k = 0u; k < 4u; ++k ) {
		outForces[k] = ipcMakeF3( 0.0f, 0.0f, 0.0f );
		outHessDiag[k] = ipcMakeF3( 0.0f, 0.0f, 0.0f );
	}
	outDiag.distanceM = pair.distanceM;
	outDiag.barrierValue = 0.0f;
	outDiag.barrierGrad = 0.0f;
	outDiag.barrierHessSpd = 0.0f;
	outDiag.normalForceMagN = 0.0f;
	outDiag.frictionForceMagN = 0.0f;
	outDiag.slipSpeedMps = 0.0f;
	outDiag.activeFlag = 0.0f;

	float w[4];
	IpcF3 n;
	float d = 0.0f;
	float mollifier = 1.0f;

	if ( pair.kind == kIpcPairPointTriangle ) {
		const IpcPtDistanceResult pt = ipcClosestPointTriangle( p0, p1, p2, p3 );
		d = pt.distanceM;
		n = pt.normal;
		w[0] = 1.0f;
		w[1] = -pt.bary0;
		w[2] = -pt.bary1;
		w[3] = -pt.bary2;
	} else {
		const IpcEeDistanceResult ee = ipcClosestEdgeEdge( p0, p1, p2, p3 );
		d = ee.distanceM;
		n = ee.normal;
		w[0] = 1.0f - ee.s;
		w[1] = ee.s;
		w[2] = -( 1.0f - ee.t );
		w[3] = -ee.t;
		if ( ( u.flags & kIpcFlagEnableEdgeMollifier ) != 0u ) {
			mollifier = ipcEdgeEdgeMollifierWeight( p0, p1, p2, p3, u.edgeMollifierEps );
		}
	}

	outDiag.distanceM = d;
	if ( d >= u.dHatM || u.dHatM <= 0.0f || u.barrierStiffness <= 0.0f || mollifier <= 0.0f ) {
		return;
	}

	const float dEff = ipcMax( d, u.minDistanceFloorM );
	const float bVal = ipcBarrierValue( dEff, u.dHatM );
	const float bGrad = ipcBarrierGrad( dEff, u.dHatM );
	const float bHessSpd = ipcBarrierHessSpd( dEff, u.dHatM, u.spdFloor );

	const float effKappa = u.barrierStiffness * mollifier;
	const float normalForceMag = ipcMax( 0.0f, -effKappa * bGrad );
	const float normalHess = effKappa * bHessSpd;

	outDiag.barrierValue = effKappa * bVal;
	outDiag.barrierGrad = effKappa * bGrad;
	outDiag.barrierHessSpd = normalHess;
	outDiag.normalForceMagN = normalForceMag;
	outDiag.activeFlag = 1.0f;

	// Barrier forces f_k = +normalForceMag * w_k * n, SPD Hessian diagonal = normalHess * w_k^2 * (n*n).
	const IpcF3 nSq = ipcMakeF3( n.x * n.x, n.y * n.y, n.z * n.z );
	for ( uint32_t k = 0u; k < 4u; ++k ) {
		const float wk = w[k];
		outForces[k] = ipcScale( n, normalForceMag * wk );
		outHessDiag[k] = ipcScale( nSq, normalHess * wk * wk );
	}

	// Smooth lagged IPC Coulomb friction (C^1/C^2 mollifier f0(u) / f1(u) / u).
	if ( ( u.flags & kIpcFlagEnableFriction ) != 0u ) {
		const float mu = ( pair.frictionCoeff > 0.0f ) ? pair.frictionCoeff : u.frictionCoeff;
		const float lambdaN = ( pair.laggedNormalForceN > 0.0f ) ? pair.laggedNormalForceN : normalForceMag;
		if ( mu > 0.0f && lambdaN > 0.0f ) {
			const IpcF3 vRel = ipcAdd(
				ipcAdd( ipcScale( v0, w[0] ), ipcScale( v1, w[1] ) ),
				ipcAdd( ipcScale( v2, w[2] ), ipcScale( v3, w[3] ) ) );
			const float vN = ipcDot( vRel, n );
			const IpcF3 vTang = ipcSub( vRel, ipcScale( n, vN ) );
			const float slipSpeed = ipcLength( vTang );
			outDiag.slipSpeedMps = slipSpeed;

			const float f1OverU = ipcFrictionMollifierF1OverU( slipSpeed, u.frictionEpsVMps );
			const float fricScale = mu * lambdaN * f1OverU;
			const IpcF3 fricForce = ipcScale( vTang, -fricScale );
			outDiag.frictionForceMagN = ipcLength( fricForce );

			// Tangent SPD Hessian diagonal wrt position: dtS^-1 * mu * lambdaN * [f2*t*t^T + (f1/u)*(I - n*n^T - t*t^T)]
			const float invDt = ( u.dtS > 1.0e-6f ) ? ipcDiv( 1.0f, u.dtS ) : 0.0f;
			const float f2 = ipcFrictionMollifierF2( slipSpeed, u.frictionEpsVMps );
			const IpcF3 projDiag = ipcMakeF3( 1.0f - nSq.x, 1.0f - nSq.y, 1.0f - nSq.z );
			IpcF3 fricHessDiag;
			if ( slipSpeed > 1.0e-9f ) {
				const IpcF3 tHat = ipcScale( vTang, ipcDiv( 1.0f, slipSpeed ) );
				const IpcF3 tSq = ipcMakeF3( tHat.x * tHat.x, tHat.y * tHat.y, tHat.z * tHat.z );
				const IpcF3 orthoSq = ipcMakeF3( ipcMax( 0.0f, projDiag.x - tSq.x ),
												 ipcMax( 0.0f, projDiag.y - tSq.y ),
												 ipcMax( 0.0f, projDiag.z - tSq.z ) );
				const float hTang = mu * lambdaN * f2 * invDt;
				const float hOrtho = mu * lambdaN * f1OverU * invDt;
				fricHessDiag = ipcMakeF3( hTang * tSq.x + hOrtho * orthoSq.x,
										  hTang * tSq.y + hOrtho * orthoSq.y,
										  hTang * tSq.z + hOrtho * orthoSq.z );
			} else {
				const float hIso = mu * lambdaN * f1OverU * invDt;
				fricHessDiag = ipcScale( projDiag, hIso );
			}

			for ( uint32_t k = 0u; k < 4u; ++k ) {
				const float wk = w[k];
				outForces[k] = ipcAdd( outForces[k], ipcScale( fricForce, wk ) );
				outHessDiag[k] = ipcAdd( outHessDiag[k], ipcScale( fricHessDiag, wk * wk ) );
			}
		}
	}
}

#undef ORRA_IPC_CONST
#undef ORRA_IPC_THREAD
#undef ORRA_IPC_DEVICE
#undef ORRA_IPC_CONSTANT
#undef ORRA_IPC_NO_FP_CONTRACT

} // namespace frontier
} // namespace physics
} // namespace engine

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_IPC_BARRIER_CONTACT_SOLVER_H
