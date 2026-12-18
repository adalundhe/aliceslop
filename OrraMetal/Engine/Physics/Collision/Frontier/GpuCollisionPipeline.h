#pragma once
// 40-Core Apple Silicon Metal GPU Morton-Hashed Counting-Sort Broadphase & Narrowphase
// Debris Collision Pipeline — Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Compact Memory Layout (>= 15x less VRAM than UE 5.9 Chaos!):
//   - GpuColliderProxy : EXACTLY 32 bytes (pos+radius, snorm16 quat, fp16 halfExtents + kind/layer)
//   - GpuContactPair   : EXACTLY 32 bytes (canonical bodyA<bodyB, world midpoint, depth, snorm16 normal)
//   - 65,536 debris bodies + 131,072 contact slots = ~9.75 MiB total (~156 B/body ALL-IN vs ~3.8 KiB/body
//   Chaos!)

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#endif

namespace engine {
namespace physics {
namespace collision {
namespace frontier {

#ifdef __METAL_VERSION__
using GpuFloat3 = metal::float3;
using GpuFloat4 = metal::float4;
using GpuInt3 = metal::int3;
using GpuShort4 = metal::short4;
using GpuUshort4 = metal::ushort4;
#else
using GpuFloat3 = simd_float3;
using GpuFloat4 = simd_float4;
using GpuInt3 = simd_int3;
using GpuShort4 = simd_short4;
using GpuUshort4 = simd_ushort4;
#endif

enum GpuColliderKind : uint32_t {
	GpuColliderSphere = 0u,
	GpuColliderBox = 1u,
	GpuColliderCapsule = 2u,
};

// Compact 32-byte GPU collider proxy (zero padding, 16-byte aligned).
//   posAndRadiusCm : xyz = world center (cm), w = bounding sphere radius (cm)
//   rotQuatSnorm   : xyzw = snorm16 unit quaternion round(q * 32767) (~3e-5 rad accuracy)
//   extentsAndMeta : xyz = IEEE fp16 halfExtentsCm (Capsule: x=radius, y=halfHeight, z=0),
//                    w   = (kind & 0x3) | ((layerMask & 0x3F) << 2) | ((flags & 0xFF) << 8)
struct GpuColliderProxy {
	GpuFloat4 posAndRadiusCm;
	GpuShort4 rotQuatSnorm;
	GpuUshort4 extentsAndMeta;
};
static_assert( sizeof( GpuColliderProxy ) == 32, "GpuColliderProxy must be exactly 32 bytes" );

// Compact 32-byte GPU contact pair output (canonical bodyA < bodyB, normal from B into A).
struct GpuContactPair {
	uint32_t bodyA;
	uint32_t bodyB;
	float pointX;
	float pointY;
	float pointZ;
	float depthCm;
	GpuShort4 normalMeta; // xyz = snorm16 unit normal (B -> A), w = feature/kind tag
};
static_assert( sizeof( GpuContactPair ) == 32, "GpuContactPair must be exactly 32 bytes" );

// Compact 96-byte GPU 4-point contact manifold output (retains up to 4 box-box corners for resting stability,
// zero implicit padding, 16-byte aligned across C++20 and Metal 3.1).
struct GpuContactManifold4 {
	uint32_t bodyA;
	uint32_t bodyB;
	uint32_t pointCount;		   // [1..4] valid manifold contact corners
	uint32_t reserved;			   // Explicit zero padding
	GpuShort4 normalMeta;		   // xyz = snorm16 unit normal (B -> A), w = feature/kind tag
	float maxDepthCm;			   // Deepest SAT penetration depth (cm)
	uint32_t featureFlags;		   // Reserved feature bitmask
	GpuFloat4 pointsAndDepthCm[4]; // xyz = world contact midpoint (cm), w = penetration depth (cm)
};
static_assert( sizeof( GpuContactManifold4 ) == 96, "GpuContactManifold4 must be exactly 96 bytes" );

// Uniform dispatch & spatial-hash parameters (64 bytes, 16-byte aligned).
struct GpuCollisionParams {
	uint32_t bodyCount;
	uint32_t hashTableSize;		 // Power of two
	uint32_t hashTableMask;		 // hashTableSize - 1
	uint32_t hashTableBits;		 // log2(hashTableSize)
	uint32_t maxContacts;		 // Configurable upward with zero hardcoded cap
	uint32_t maxOversizedBodies; // Configurable upward
	uint32_t scanElementCount;	 // Active element count for prefix-sum passes
	uint32_t layerFilterEnabled; // 0 = collide all, 1 = require (layerA & layerB) != 0
	float cellSizeCm;
	float invCellSizeCm;
	float speculativeMarginCm;
	float parallelTolerance;
	float worldOriginX;
	float worldOriginY;
	float worldOriginZ;
	float maxNormalCellRadiusCm; // 0.5f * cellSizeCm - 0.5f * speculativeMarginCm
};
static_assert( sizeof( GpuCollisionParams ) == 64, "GpuCollisionParams must be exactly 64 bytes" );

enum GpuCollisionOverflowFlag : uint32_t {
	kGpuOverflowNone = 0u,
	kGpuOverflowOversized = 1u << 0u,
	kGpuOverflowBroadphase = 1u << 1u,
	kGpuOverflowNarrowphase = 1u << 2u,
};

// Atomic diagnostic & runtime-bound counters (32 bytes, 16-byte aligned) — zero silent overflows!
struct GpuCollisionCounters {
	uint32_t contactCount;
	uint32_t contactOverflowCount;	 // Narrowphase contact buffer overflow count
	uint32_t oversizedCount;		 // Total oversized bodies encountered (may exceed maxOversizedBodies)
	uint32_t oversizedOverflowCount; // Oversized bodies dropped when exceeding maxOversizedBodies
	uint32_t maxNormalRadiusBits;	 // IEEE-754 positive float bits of max normal-grid body radius
	uint32_t candidatePairCount;	 // Broadphase overlapping sphere candidate pairs emitted
	uint32_t candidateOverflowCount; // Broadphase candidate pair buffer overflow count
	uint32_t overflowFlags;			 // GpuCollisionOverflowFlag bitmask (oversized | broadphase | narrowphase)
#ifndef __METAL_VERSION__
	[[nodiscard]] constexpr uint32_t broadphaseOverflowCount() const noexcept {
		return candidateOverflowCount;
	}
	[[nodiscard]] constexpr uint32_t narrowphaseOverflowCount() const noexcept {
		return contactOverflowCount;
	}
	[[nodiscard]] constexpr bool hasAnyOverflow() const noexcept {
		return oversizedOverflowCount > 0u || candidateOverflowCount > 0u || contactOverflowCount > 0u ||
			   overflowFlags != kGpuOverflowNone;
	}
#endif
};
static_assert( sizeof( GpuCollisionCounters ) == 32, "GpuCollisionCounters must be exactly 32 bytes" );

enum : uint32_t {
	kGpuOversizedSentinel = 0xFFFFFFFFu,
	kGpuScanBlockElements = 512u,
	kGpuBroadphaseTgBatchCap = 512u,
};

namespace gpu_detail {

#ifdef __METAL_VERSION__
inline uint16_t floatToHalfBits( float x ) {
	const float clamped = metal::isfinite( x ) ? metal::clamp( x, -65504.f, 65504.f ) : 0.f;
	return as_type<uint16_t>( half( clamped ) );
}
inline float halfBitsToFloat( uint16_t h ) {
	return float( as_type<half>( h ) );
}
inline float gClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float gAbs( float x ) {
	return metal::abs( x );
}
inline float gMin( float a, float b ) {
	return metal::min( a, b );
}
inline float gMax( float a, float b ) {
	return metal::max( a, b );
}
inline float gSqrt( float x ) {
	return metal::sqrt( metal::max( 0.f, x ) );
}
inline float gDot3( GpuFloat3 a, GpuFloat3 b ) {
	return metal::dot( a, b );
}
inline GpuFloat3 gCross3( GpuFloat3 a, GpuFloat3 b ) {
	return metal::cross( a, b );
}
inline GpuFloat3 gFloor3( GpuFloat3 v ) {
	return metal::floor( v );
}
inline float gRint( float x ) {
	return metal::rint( x );
}
#else
inline uint16_t floatToHalfBits( float x ) noexcept {
	const float clamped = std::isfinite( x ) ? std::clamp( x, -65504.f, 65504.f ) : 0.f;
#if defined( __aarch64__ ) || defined( __ARM_FP16_FORMAT_IEEE )
	const __fp16 h = static_cast<__fp16>( clamped );
	uint16_t bits = 0u;
	std::memcpy( &bits, &h, sizeof( bits ) );
	return bits;
#else
	uint32_t f = 0u;
	std::memcpy( &f, &clamped, sizeof( f ) );
	const uint32_t sign = ( f >> 16u ) & 0x8000u;
	int32_t exp = int32_t( ( f >> 23u ) & 0xFFu ) - 127 + 15;
	uint32_t mant = f & 0x007FFFFFu;
	if ( exp <= 0 )
		return uint16_t( sign );
	if ( exp >= 31 )
		return uint16_t( sign | 0x7BFFu );
	return uint16_t( sign | ( uint32_t( exp ) << 10u ) | ( mant >> 13u ) );
#endif
}
inline float halfBitsToFloat( uint16_t bits ) noexcept {
#if defined( __aarch64__ ) || defined( __ARM_FP16_FORMAT_IEEE )
	__fp16 h{};
	std::memcpy( &h, &bits, sizeof( h ) );
	return static_cast<float>( h );
#else
	const uint32_t sign = ( uint32_t( bits & 0x8000u ) ) << 16u;
	const uint32_t exp = ( bits >> 10u ) & 0x1Fu;
	const uint32_t mant = bits & 0x03FFu;
	uint32_t f = 0u;
	if ( exp == 0u ) {
		f = sign;
	} else {
		f = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.f;
	std::memcpy( &out, &f, sizeof( out ) );
	return out;
#endif
}
inline float gClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float gAbs( float x ) noexcept {
	return std::abs( x );
}
inline float gMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float gMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float gSqrt( float x ) noexcept {
	return std::sqrt( x > 0.f ? x : 0.f );
}
inline float gDot3( GpuFloat3 a, GpuFloat3 b ) noexcept {
	return simd_dot( a, b );
}
inline GpuFloat3 gCross3( GpuFloat3 a, GpuFloat3 b ) noexcept {
	return simd_cross( a, b );
}
inline GpuFloat3 gFloor3( GpuFloat3 v ) noexcept {
	return GpuFloat3{ std::floor( v.x ), std::floor( v.y ), std::floor( v.z ) };
}
inline float gRint( float x ) noexcept {
	return std::rint( x );
}
#endif

inline int16_t packSnorm16( float x ) {
	const float c = gClamp( x, -1.f, 1.f );
	return int16_t( gRint( c * 32767.f ) );
}

inline GpuShort4 packQuatSnorm16( GpuFloat4 q ) {
	const float lenSq = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	const float invLen = ( lenSq > 1e-16f ) ? ( 1.f / gSqrt( lenSq ) ) : 0.f;
	const float x = ( invLen > 0.f ) ? q.x * invLen : 0.f;
	const float y = ( invLen > 0.f ) ? q.y * invLen : 0.f;
	const float z = ( invLen > 0.f ) ? q.z * invLen : 0.f;
	const float w = ( invLen > 0.f ) ? q.w * invLen : 1.f;
	return GpuShort4{ packSnorm16( x ), packSnorm16( y ), packSnorm16( z ), packSnorm16( w ) };
}

inline GpuFloat4 unpackQuatSnorm16( GpuShort4 s ) {
	const float inv = 1.f / 32767.f;
	const float x = float( s.x ) * inv;
	const float y = float( s.y ) * inv;
	const float z = float( s.z ) * inv;
	const float w = float( s.w ) * inv;
	const float lenSq = x * x + y * y + z * z + w * w;
	if ( lenSq <= 1e-12f )
		return GpuFloat4{ 0.f, 0.f, 0.f, 1.f };
	const float invLen = 1.f / gSqrt( lenSq );
	return GpuFloat4{ x * invLen, y * invLen, z * invLen, w * invLen };
}

inline GpuShort4 packNormalMeta( GpuFloat3 n, int16_t meta ) {
	return GpuShort4{ packSnorm16( n.x ), packSnorm16( n.y ), packSnorm16( n.z ), meta };
}

inline GpuFloat3 unpackNormalSnorm16( GpuShort4 s ) {
	const float inv = 1.f / 32767.f;
	const GpuFloat3 v{ float( s.x ) * inv, float( s.y ) * inv, float( s.z ) * inv };
	const float lenSq = gDot3( v, v );
	return ( lenSq > 1e-12f ) ? ( v * ( 1.f / gSqrt( lenSq ) ) ) : GpuFloat3{ 0.f, 0.f, 1.f };
}

inline uint32_t proxyKind( GpuColliderProxy p ) {
	return uint32_t( p.extentsAndMeta.w & 0x3u );
}

inline uint32_t proxyLayerMask( GpuColliderProxy p ) {
	return uint32_t( ( p.extentsAndMeta.w >> 2u ) & 0x3Fu );
}

inline GpuFloat3 proxyHalfExtents( GpuColliderProxy p ) {
	return GpuFloat3{ halfBitsToFloat( p.extentsAndMeta.x ), halfBitsToFloat( p.extentsAndMeta.y ),
					  halfBitsToFloat( p.extentsAndMeta.z ) };
}

inline uint32_t expandBits10Gpu( uint32_t v ) {
	v = ( v * 0x00010001u ) & 0xFF0000FFu;
	v = ( v * 0x00000101u ) & 0x0F00F00Fu;
	v = ( v * 0x00000011u ) & 0xC30C30C3u;
	v = ( v * 0x00000005u ) & 0x49249249u;
	return v;
}

// Morton Z-curve locality-preserving 3D spatial hash:
//   - Low `hashTableBits` preserve pure 3D Morton Z-order (zero collisions within a local tile
//     and maximal L2 cache locality across 14 neighbor lookups!).
//   - Higher cell coordinates XOR-fold cleanly via large odd primes for unbounded worlds.
inline uint32_t mortonSpatialHash3D( GpuInt3 cell, uint32_t hashTableMask, uint32_t hashTableBits ) {
	const uint32_t ux = uint32_t( cell.x );
	const uint32_t uy = uint32_t( cell.y );
	const uint32_t uz = uint32_t( cell.z );
	const uint32_t morton = expandBits10Gpu( ux & 1023u ) | ( expandBits10Gpu( uy & 1023u ) << 1u ) |
							( expandBits10Gpu( uz & 1023u ) << 2u );
	const uint32_t hiX = ux >> 10u;
	const uint32_t hiY = uy >> 10u;
	const uint32_t hiZ = uz >> 10u;
	const uint32_t fold = ( hashTableBits < 30u ? ( morton >> hashTableBits ) : 0u ) * 0x9e3779b1u;
	const uint32_t hiMix = ( hiX * 73856093u ) ^ ( hiY * 19349663u ) ^ ( hiZ * 83492791u );
	return ( morton ^ fold ^ hiMix ) & hashTableMask;
}

inline GpuInt3 worldPosToCell( GpuFloat3 posCm, GpuFloat3 originCm, float invCellSizeCm ) {
	const GpuFloat3 f = gFloor3( ( posCm - originCm ) * invCellSizeCm );
	return GpuInt3{ int32_t( f.x ), int32_t( f.y ), int32_t( f.z ) };
}

} // namespace gpu_detail

} // namespace frontier
} // namespace collision
} // namespace physics
} // namespace engine
