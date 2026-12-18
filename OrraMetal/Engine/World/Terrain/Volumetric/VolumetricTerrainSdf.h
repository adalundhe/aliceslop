#pragma once
#ifndef ORRA_WORLD_TERRAIN_VOLUMETRIC_SDF_H
#define ORRA_WORLD_TERRAIN_VOLUMETRIC_SDF_H

// ============================================================================
// Hybrid Clipmap + Sparse 16^3 Brick-Allocated 3D Volumetric SDF Terrain
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI & Lockstep Surface Evaluator.
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z elevation, XY horizontal ground plane)
//  - World units in centimetres (100 cm = 1 m)
//  - SDF sign convention: negative (< 0) = SOLID rock/ground, positive (> 0) = AIR.
//    * Ground floor:            grad(sdf) = (0, 0, +1)
//    * Overhang/tunnel ceiling: grad(sdf) = (0, 0, -1)
//  - Sparse 16^3 brick payload: uint16_t per voxel = signed 12-bit quantized SDF
//    ([-2047..+2047] over [-narrowBandCm, +narrowBandCm]) + 4-bit material ID =
//    exactly 8 KiB/brick (allocated ONLY where 3D caves, overhangs, arches,
//    tunnels, quarry cuts, or live blast craters exist).
//  - Unallocated neighbor bricks seamlessly evaluate the continuous 2.5D
//    heightfield + deformation SDF `z - (heightfield(x,y) + deform(x,y))`
//    guaranteeing zero cracks and 0.000 mm seams at brick-to-clipmap portals!
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_VSDF_CONST constant
#define ORRA_VSDF_DEV const device
#define ORRA_VSDF_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_VSDF_CONST inline constexpr
#define ORRA_VSDF_DEV const
#define ORRA_VSDF_THREAD
#endif

namespace engine {
namespace world {
namespace terrain {
namespace volumetric {

#ifdef __METAL_VERSION__
using VsdfF2 = metal::float2;
using VsdfF3 = metal::float3;
using VsdfF4 = metal::float4;
using VsdfI3 = metal::int3;
using VsdfU3 = metal::uint3;
#else
using VsdfF2 = simd_float2;
using VsdfF3 = simd_float3;
using VsdfF4 = simd_float4;
using VsdfI3 = simd_int3;
using VsdfU3 = simd_uint3;
#endif

ORRA_VSDF_CONST uint32_t kSdfBrickDim = 16u;
ORRA_VSDF_CONST uint32_t kSdfBrickVoxels = kSdfBrickDim * kSdfBrickDim * kSdfBrickDim; // 4096
ORRA_VSDF_CONST uint32_t kSdfBrickBytes = kSdfBrickVoxels * sizeof( uint16_t );		   // 8192 B (8 KiB)
ORRA_VSDF_CONST uint32_t kInvalidSdfBrickSlot = 0xFFFFFFFFu;
ORRA_VSDF_CONST uint32_t kMaxSdfHashProbes = 32u;
ORRA_VSDF_CONST float kSdfQuantMax = 2047.0f;
ORRA_VSDF_CONST uint32_t kSdfFlagActive = 1u << 0u;
ORRA_VSDF_CONST uint32_t kSdfFlagDirty = 1u << 1u;
ORRA_VSDF_CONST uint32_t kSdfFlagHasSurface = 1u << 2u;
ORRA_VSDF_CONST uint32_t kSdfFlagHasOverhang = 1u << 3u;

enum SdfCsgOpKind : uint32_t {
	SdfOpSmoothSubtract = 0u, // Carve smooth caves, tunnels, quarry cuts
	SdfOpSmoothUnion = 1u,	  // Add smooth overhangs, arches, berms, outcrops
	SdfOpHardSubtract = 2u,	  // Crisp architectural quarry cut
	SdfOpHardUnion = 3u,	  // Crisp rock ledge addition
	SdfOpBlastCrater = 4u,	  // Coupled 3D bowl excavation + smooth raised blast rim
};

enum SdfCsgShapeKind : uint32_t {
	SdfShapeSphere = 0u,
	SdfShapeCapsule = 1u,
	SdfShapeEllipsoid = 2u,
	SdfShapeBox = 3u,
	SdfShapeCrater = 4u,
};

// Open-addressed GPU/CPU spatial hash table entry (16 bytes).
struct SdfBrickHashEntry {
	int32_t bx;
	int32_t by;
	int32_t bz;
	uint32_t brickSlot; // kInvalidSdfBrickSlot if empty
};
static_assert( sizeof( SdfBrickHashEntry ) == 16, "SdfBrickHashEntry ABI mismatch" );

// Per-brick metadata & mesh allocation slice (32 bytes).
struct SdfBrickMeta {
	int32_t bx;
	int32_t by;
	int32_t bz;
	uint32_t flags;
	uint32_t vertexOffset;
	uint32_t vertexCount;
	uint32_t indexOffset;
	uint32_t indexCount;
};
static_assert( sizeof( SdfBrickMeta ) == 32, "SdfBrickMeta ABI mismatch" );

// Shared frame/volume uniform block for SDF CSG, iso-surface extraction, and lockstep queries (96 bytes).
struct SdfVolumeParams {
	float voxelSizeCm;
	float invVoxelSizeCm;
	float narrowBandCm;
	float invNarrowBandCm;
	uint32_t activeBrickCount;
	uint32_t maxBricks;
	uint32_t hashTableMask; // power-of-two capacity - 1
	uint32_t maxVertices;
	uint32_t maxTriangles;
	uint32_t qefIterations;
	uint32_t bisectionIterations;
	uint32_t defaultMaterialId;
	// 2.5D heightfield backing for seamless brick-to-clipmap boundary evaluation:
	float hfOriginXCm;
	float hfOriginYCm;
	float hfCellSizeCm;
	float hfInvCellSizeCm;
	uint32_t hfWidth;
	uint32_t hfHeight;
	float hfBaseHeightCm;
	float searchHalfRangeCm;
	// 2D portal column bitmask bounds (in brick XY coordinates):
	int32_t portalOriginBrickX;
	int32_t portalOriginBrickY;
	uint32_t portalWidthBricks;
	uint32_t portalHeightBricks;
};
static_assert( sizeof( SdfVolumeParams ) == 96, "SdfVolumeParams ABI mismatch" );

// 3D CSG edit primitive (64 bytes).
struct SdfCsgEdit {
	VsdfF4 p0AndRadiusCm; // xyz = center or capsule start (cm), w = radiusCm (or box halfX)
	VsdfF4 p1AndSmoothCm; // xyz = capsule end or half-extents (cm), w = smoothKcm
	VsdfF4 craterParams;  // x = depthCm, y = rimHeightCm, z = rimWidthCm, w = rimSmoothKcm
	uint32_t opKind;
	uint32_t shapeKind;
	uint32_t materialId;
	uint32_t flags;
};
static_assert( sizeof( SdfCsgEdit ) == 64, "SdfCsgEdit ABI mismatch" );

// Extracted iso-surface mesh vertex (32 bytes, cache-line friendly).
struct SdfExtractedVertex {
	VsdfF4 worldPosAndMat;	  // xyz = world position (cm), w = as_float(materialId) / float(materialId)
	VsdfF4 normalAndResidual; // xyz = analytical unit SDF gradient normal, w = sdfResidualCm
};
static_assert( sizeof( SdfExtractedVertex ) == 32, "SdfExtractedVertex ABI mismatch" );

// Atomic GPU extraction counters & overflow diagnostics (16 bytes).
struct SdfExtractCounters {
	uint32_t vertexCount;
	uint32_t triangleCount;
	uint32_t overhangVertexCount;
	uint32_t overflowFlags; // bit 0 = vertex overflow, bit 1 = triangle overflow
};
static_assert( sizeof( SdfExtractCounters ) == 16, "SdfExtractCounters ABI mismatch" );

// Batched Visual <-> Physics/IK surface query input (16 bytes).
struct AuthoritativeSurfaceQuery {
	VsdfF4 worldProbeAndDeformCm; // xyz = query probe (cm), w = authoritative deformation net offset (cm)
};
static_assert( sizeof( AuthoritativeSurfaceQuery ) == 16, "AuthoritativeSurfaceQuery ABI mismatch" );

// Lockstep unified Visual <-> Physics/IK surface query result (48 bytes).
struct AuthoritativeSurfaceHit {
	VsdfF4
		surfacePosAndSignedDepthCm; // xyz = exact authoritative surface pos (cm), w = signed depth (cm, >0 air)
	VsdfF4 normalAndCeilingZCm;		// xyz = unit gradient normal, w = overhang ceiling Z (cm, or +1e6 if none)
	uint32_t materialId;
	uint32_t isVolumetric;		 // 1 if evaluated from 3D volumetric SDF bricks, 0 if 2.5D heightfield
	uint32_t hasOverhangCeiling; // 1 if a negative-Z ceiling exists above this floor
	float ceilingClearanceCm;	 // ceilingZCm - surfaceZCm when hasOverhangCeiling == 1
};
static_assert( sizeof( AuthoritativeSurfaceHit ) == 48, "AuthoritativeSurfaceHit ABI mismatch" );

namespace vsdf_detail {

inline float vsdfMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float vsdfMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float vsdfClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float vsdfAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float vsdfFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

inline float vsdfRound( float x ) {
#ifdef __METAL_VERSION__
	return metal::rint( x );
#else
	return std::nearbyint( x );
#endif
}

inline float vsdfSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( x );
#else
	return std::sqrt( x );
#endif
}

inline float vsdfDot3( VsdfF3 a, VsdfF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float vsdfLength3( VsdfF3 v ) {
	return vsdfSqrt( vsdfDot3( v, v ) );
}

inline VsdfF3 vsdfNormalize3( VsdfF3 v ) {
	const float len = vsdfLength3( v );
	if ( len > 1e-7f ) {
		const float inv = 1.0f / len;
		return VsdfF3{ v.x * inv, v.y * inv, v.z * inv };
	}
	return VsdfF3{ 0.0f, 0.0f, 1.0f };
}

} // namespace vsdf_detail

// ============================================================================
// Quantized 12-Bit Signed SDF + 4-Bit Material ID Packing (2 B/voxel = 8 KiB/brick)
// ============================================================================

inline uint16_t packSdfVoxel( float sdfCm, uint32_t materialId, float invNarrowBandCm ) {
	const float norm = vsdf_detail::vsdfClamp( sdfCm * invNarrowBandCm, -1.0f, 1.0f );
	const int32_t q = int32_t( vsdf_detail::vsdfRound( norm * kSdfQuantMax ) );
	const uint16_t low12 = uint16_t( uint32_t( q ) & 0x0FFFu );
	const uint16_t hi4 = uint16_t( ( materialId & 0x0Fu ) << 12u );
	return uint16_t( low12 | hi4 );
}

inline float unpackSdfDistanceCm( uint16_t packed, float narrowBandCm ) {
	const int32_t raw12 = int32_t( packed & 0x0FFFu );
	const int32_t signed12 = ( raw12 >= 2048 ) ? ( raw12 - 4096 ) : raw12;
	return float( signed12 ) * ( narrowBandCm * ( 1.0f / kSdfQuantMax ) );
}

inline uint32_t unpackSdfMaterialId( uint16_t packed ) {
	return uint32_t( ( packed >> 12u ) & 0x0Fu );
}

// ============================================================================
// Smooth CSG Operators (Polynomial C1 Smooth Min / Smooth Max)
// ============================================================================

inline float sdfSmoothMin( float a, float b, float k ) {
	if ( k <= 1e-5f )
		return vsdf_detail::vsdfMin( a, b );
	const float h = vsdf_detail::vsdfMax( k - vsdf_detail::vsdfAbs( a - b ), 0.0f ) / k;
	return vsdf_detail::vsdfMin( a, b ) - h * h * k * 0.25f;
}

inline float sdfSmoothMax( float a, float b, float k ) {
	return -sdfSmoothMin( -a, -b, k );
}

// Evaluates 3D primitive signed distance in cm (negative inside primitive).
inline float evalCsgPrimitiveSdfCm( VsdfF3 pCm, SdfCsgEdit edit ) {
	if ( edit.shapeKind == SdfShapeSphere ) {
		const VsdfF3 d{ pCm.x - edit.p0AndRadiusCm.x, pCm.y - edit.p0AndRadiusCm.y,
						pCm.z - edit.p0AndRadiusCm.z };
		return vsdf_detail::vsdfLength3( d ) - vsdf_detail::vsdfMax( 1.0f, edit.p0AndRadiusCm.w );
	}
	if ( edit.shapeKind == SdfShapeCapsule ) {
		const VsdfF3 a{ edit.p0AndRadiusCm.x, edit.p0AndRadiusCm.y, edit.p0AndRadiusCm.z };
		const VsdfF3 b{ edit.p1AndSmoothCm.x, edit.p1AndSmoothCm.y, edit.p1AndSmoothCm.z };
		const VsdfF3 pa{ pCm.x - a.x, pCm.y - a.y, pCm.z - a.z };
		const VsdfF3 ba{ b.x - a.x, b.y - a.y, b.z - a.z };
		const float baba = vsdf_detail::vsdfMax( 1e-6f, vsdf_detail::vsdfDot3( ba, ba ) );
		const float h = vsdf_detail::vsdfClamp( vsdf_detail::vsdfDot3( pa, ba ) / baba, 0.0f, 1.0f );
		const VsdfF3 diff{ pa.x - ba.x * h, pa.y - ba.y * h, pa.z - ba.z * h };
		return vsdf_detail::vsdfLength3( diff ) - vsdf_detail::vsdfMax( 1.0f, edit.p0AndRadiusCm.w );
	}
	if ( edit.shapeKind == SdfShapeEllipsoid ) {
		const VsdfF3 rel{ pCm.x - edit.p0AndRadiusCm.x, pCm.y - edit.p0AndRadiusCm.y,
						  pCm.z - edit.p0AndRadiusCm.z };
		const VsdfF3 rad{ vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.x ),
						  vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.y ),
						  vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.z ) };
		const VsdfF3 q0{ rel.x / rad.x, rel.y / rad.y, rel.z / rad.z };
		const float k0 = vsdf_detail::vsdfLength3( q0 );
		if ( k0 <= 1e-6f )
			return -vsdf_detail::vsdfMin( rad.x, vsdf_detail::vsdfMin( rad.y, rad.z ) );
		const VsdfF3 q1{ rel.x / ( rad.x * rad.x ), rel.y / ( rad.y * rad.y ), rel.z / ( rad.z * rad.z ) };
		const float k1 = vsdf_detail::vsdfMax( 1e-6f, vsdf_detail::vsdfLength3( q1 ) );
		return k0 * ( k0 - 1.0f ) / k1;
	}
	if ( edit.shapeKind == SdfShapeBox ) {
		const VsdfF3 rel{ vsdf_detail::vsdfAbs( pCm.x - edit.p0AndRadiusCm.x ) -
							  vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.x ),
						  vsdf_detail::vsdfAbs( pCm.y - edit.p0AndRadiusCm.y ) -
							  vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.y ),
						  vsdf_detail::vsdfAbs( pCm.z - edit.p0AndRadiusCm.z ) -
							  vsdf_detail::vsdfMax( 1.0f, edit.p1AndSmoothCm.z ) };
		const VsdfF3 out{ vsdf_detail::vsdfMax( rel.x, 0.0f ), vsdf_detail::vsdfMax( rel.y, 0.0f ),
						  vsdf_detail::vsdfMax( rel.z, 0.0f ) };
		const float inside =
			vsdf_detail::vsdfMin( vsdf_detail::vsdfMax( rel.x, vsdf_detail::vsdfMax( rel.y, rel.z ) ), 0.0f );
		return vsdf_detail::vsdfLength3( out ) + inside;
	}
	// SdfShapeCrater: bowl ellipsoid centered slightly above surface + separate rim handled in applySdfCsgEdit.
	const float radXY = vsdf_detail::vsdfMax( 10.0f, edit.p0AndRadiusCm.w );
	const float depthCm = vsdf_detail::vsdfMax( 5.0f, edit.craterParams.x );
	const VsdfF3 rel{ pCm.x - edit.p0AndRadiusCm.x, pCm.y - edit.p0AndRadiusCm.y,
					  pCm.z - ( edit.p0AndRadiusCm.z + depthCm * 0.15f ) };
	const VsdfF3 rad{ radXY, radXY, depthCm * 1.15f };
	const VsdfF3 q0{ rel.x / rad.x, rel.y / rad.y, rel.z / rad.z };
	const float k0 = vsdf_detail::vsdfLength3( q0 );
	if ( k0 <= 1e-6f )
		return -vsdf_detail::vsdfMin( rad.x, rad.z );
	const VsdfF3 q1{ rel.x / ( rad.x * rad.x ), rel.y / ( rad.y * rad.y ), rel.z / ( rad.z * rad.z ) };
	const float k1 = vsdf_detail::vsdfMax( 1e-6f, vsdf_detail::vsdfLength3( q1 ) );
	return k0 * ( k0 - 1.0f ) / k1;
}

inline float applySdfCsgEdit( float currentSdfCm, VsdfF3 pCm, SdfCsgEdit edit,
							  ORRA_VSDF_THREAD uint32_t& ioMaterialId ) {
	const float smoothK = vsdf_detail::vsdfMax( 0.0f, edit.p1AndSmoothCm.w );
	if ( edit.opKind == SdfOpBlastCrater ) {
		const float bowlSdf = evalCsgPrimitiveSdfCm( pCm, edit );
		float out = sdfSmoothMax( currentSdfCm, -bowlSdf, smoothK );
		// Coupled displaced ejecta rim torus union around the crater perimeter.
		const float radXY = vsdf_detail::vsdfMax( 10.0f, edit.p0AndRadiusCm.w );
		const float rimH = vsdf_detail::vsdfMax( 0.0f, edit.craterParams.y );
		const float rimW = vsdf_detail::vsdfMax( 5.0f, edit.craterParams.z );
		const float rimK = vsdf_detail::vsdfMax( 2.0f, edit.craterParams.w );
		if ( rimH > 0.5f ) {
			const float dx = pCm.x - edit.p0AndRadiusCm.x;
			const float dy = pCm.y - edit.p0AndRadiusCm.y;
			const float rXY = vsdf_detail::vsdfSqrt( dx * dx + dy * dy );
			const float rimCenterR = radXY + 0.45f * rimW;
			const float dr = ( rXY - rimCenterR ) / vsdf_detail::vsdfMax( 5.0f, 0.5f * rimW );
			const float dz = ( pCm.z - edit.p0AndRadiusCm.z ) / vsdf_detail::vsdfMax( 2.0f, rimH );
			const float k0 = vsdf_detail::vsdfSqrt( dr * dr + dz * dz );
			const float rimSdf = ( k0 - 1.0f ) * vsdf_detail::vsdfMin( 0.5f * rimW, rimH );
			const float withRim = sdfSmoothMin( out, rimSdf, rimK );
			if ( withRim < out - 0.1f )
				ioMaterialId = edit.materialId;
			out = withRim;
		}
		if ( bowlSdf < smoothK )
			ioMaterialId = edit.materialId;
		return out;
	}

	const float prim = evalCsgPrimitiveSdfCm( pCm, edit );
	if ( edit.opKind == SdfOpSmoothSubtract ) {
		const float res = sdfSmoothMax( currentSdfCm, -prim, smoothK );
		if ( res > currentSdfCm + 0.05f )
			ioMaterialId = edit.materialId;
		return res;
	}
	if ( edit.opKind == SdfOpHardSubtract ) {
		const float res = vsdf_detail::vsdfMax( currentSdfCm, -prim );
		if ( res > currentSdfCm + 0.05f )
			ioMaterialId = edit.materialId;
		return res;
	}
	if ( edit.opKind == SdfOpSmoothUnion ) {
		const float res = sdfSmoothMin( currentSdfCm, prim, smoothK );
		if ( res < currentSdfCm - 0.05f )
			ioMaterialId = edit.materialId;
		return res;
	}
	// SdfOpHardUnion
	const float res = vsdf_detail::vsdfMin( currentSdfCm, prim );
	if ( res < currentSdfCm - 0.05f )
		ioMaterialId = edit.materialId;
	return res;
}

// ============================================================================
// Sparse Brick Spatial Hash & Portal Column Bitmask Lookup (Shared CPU/GPU)
// ============================================================================

inline uint32_t hashSdfBrickCoord( int32_t bx, int32_t by, int32_t bz ) {
	uint32_t h =
		( uint32_t( bx ) * 73856093u ) ^ ( uint32_t( by ) * 19349663u ) ^ ( uint32_t( bz ) * 83492791u );
	h ^= h >> 16u;
	h *= 0x85ebca6bu;
	h ^= h >> 13u;
	h *= 0xc2b2ae35u;
	h ^= h >> 16u;
	return h;
}

inline uint32_t findSdfBrickSlot( ORRA_VSDF_DEV SdfBrickHashEntry* hashTable, uint32_t hashMask, int32_t bx,
								  int32_t by, int32_t bz ) {
	if ( hashMask == 0u )
		return kInvalidSdfBrickSlot;
	uint32_t idx = hashSdfBrickCoord( bx, by, bz ) & hashMask;
	for ( uint32_t probe = 0u; probe < kMaxSdfHashProbes; ++probe ) {
		const SdfBrickHashEntry e = hashTable[idx];
		if ( e.brickSlot == kInvalidSdfBrickSlot )
			return kInvalidSdfBrickSlot;
		if ( e.bx == bx && e.by == by && e.bz == bz )
			return e.brickSlot;
		idx = ( idx + 1u ) & hashMask;
	}
	return kInvalidSdfBrickSlot;
}

inline bool isPortalColumnActive( ORRA_VSDF_DEV uint32_t* portalMask, SdfVolumeParams params, int32_t bx,
								  int32_t by ) {
	const int32_t lx = bx - params.portalOriginBrickX;
	const int32_t ly = by - params.portalOriginBrickY;
	if ( lx < 0 || ly < 0 || uint32_t( lx ) >= params.portalWidthBricks ||
		 uint32_t( ly ) >= params.portalHeightBricks )
		return false;
	const uint32_t bitIdx = uint32_t( ly ) * params.portalWidthBricks + uint32_t( lx );
	return ( ( portalMask[bitIdx >> 5u] >> ( bitIdx & 31u ) ) & 1u ) != 0u;
}

// ============================================================================
// Seamless Heightfield + Sparse 3D Brick SDF Sampling (Shared CPU/GPU)
// ============================================================================

inline float sampleSdfHeightfieldCm( SdfVolumeParams params, ORRA_VSDF_DEV float* hfData, float worldXCm,
									 float worldYCm ) {
	if ( params.hfWidth == 0u || params.hfHeight == 0u )
		return params.hfBaseHeightCm;
	const float fx = ( worldXCm - params.hfOriginXCm ) * params.hfInvCellSizeCm;
	const float fy = ( worldYCm - params.hfOriginYCm ) * params.hfInvCellSizeCm;
	const float maxX = float( params.hfWidth - 1u );
	const float maxY = float( params.hfHeight - 1u );
	const float cx = vsdf_detail::vsdfClamp( fx, 0.0f, maxX );
	const float cy = vsdf_detail::vsdfClamp( fy, 0.0f, maxY );
	const uint32_t x0 = uint32_t( vsdf_detail::vsdfFloor( cx ) );
	const uint32_t y0 = uint32_t( vsdf_detail::vsdfFloor( cy ) );
	const uint32_t x1 = ( x0 + 1u < params.hfWidth ) ? ( x0 + 1u ) : x0;
	const uint32_t y1 = ( y0 + 1u < params.hfHeight ) ? ( y0 + 1u ) : y0;
	const float tx = cx - float( x0 );
	const float ty = cy - float( y0 );
	const float h00 = hfData[y0 * params.hfWidth + x0];
	const float h10 = hfData[y0 * params.hfWidth + x1];
	const float h01 = hfData[y1 * params.hfWidth + x0];
	const float h11 = hfData[y1 * params.hfWidth + x1];
	const float hx0 = h00 + ( h10 - h00 ) * tx;
	const float hx1 = h01 + ( h11 - h01 ) * tx;
	return hx0 + ( hx1 - hx0 ) * ty;
}

inline VsdfF3 sampleSdfHeightfieldNormal( SdfVolumeParams params, ORRA_VSDF_DEV float* hfData, float worldXCm,
										  float worldYCm ) {
	if ( params.hfWidth == 0u || params.hfHeight == 0u )
		return VsdfF3{ 0.0f, 0.0f, 1.0f };
	const float eps = vsdf_detail::vsdfMax( 10.0f, params.hfCellSizeCm * 0.5f );
	const float inv2Eps = 0.5f / eps;
	const float hL = sampleSdfHeightfieldCm( params, hfData, worldXCm - eps, worldYCm );
	const float hR = sampleSdfHeightfieldCm( params, hfData, worldXCm + eps, worldYCm );
	const float hD = sampleSdfHeightfieldCm( params, hfData, worldXCm, worldYCm - eps );
	const float hU = sampleSdfHeightfieldCm( params, hfData, worldXCm, worldYCm + eps );
	return vsdf_detail::vsdfNormalize3( VsdfF3{ -( hR - hL ) * inv2Eps, -( hU - hD ) * inv2Eps, 1.0f } );
}

// Samples exact discrete voxel corner (gx, gy, gz) from sparse brick pool, falling back
// seamlessly to the continuous 2.5D heightfield SDF `z - heightfield(x, y)` if unallocated.
inline float sampleSdfCornerCm( SdfVolumeParams params, ORRA_VSDF_DEV SdfBrickHashEntry* hashTable,
								ORRA_VSDF_DEV uint16_t* brickPool, ORRA_VSDF_DEV float* hfData, int32_t gx,
								int32_t gy, int32_t gz, ORRA_VSDF_THREAD uint32_t& outMatId ) {
	const int32_t bx = gx >> 4;
	const int32_t by = gy >> 4;
	const int32_t bz = gz >> 4;
	const uint32_t slot = findSdfBrickSlot( hashTable, params.hashTableMask, bx, by, bz );
	if ( slot != kInvalidSdfBrickSlot ) {
		const uint32_t lx = uint32_t( gx & 15 );
		const uint32_t ly = uint32_t( gy & 15 );
		const uint32_t lz = uint32_t( gz & 15 );
		const uint16_t packed = brickPool[slot * kSdfBrickVoxels + ( lz << 8u ) + ( ly << 4u ) + lx];
		outMatId = unpackSdfMaterialId( packed );
		return unpackSdfDistanceCm( packed, params.narrowBandCm );
	}
	const float wx = float( gx ) * params.voxelSizeCm;
	const float wy = float( gy ) * params.voxelSizeCm;
	const float wz = float( gz ) * params.voxelSizeCm;
	outMatId = params.defaultMaterialId;
	return wz - sampleSdfHeightfieldCm( params, hfData, wx, wy );
}

// Exact continuous trilinear SDF + analytical gradient shared between GPU iso-surface
// extraction and CPU/GPU Physics/IK `queryAuthoritativeSurface`.
// Trilinear solid-corner weighted dominant material ID selection over all 8 voxel corners.
// Evaluates all strictly negative corners (phi < 0, matching dual-contouring sign convention),
// falling back to phi <= 0 only when no strictly negative corner exists, then to the nearest
// solid corner on zero-weight boundary faces or the corner closest to the zero isosurface in air.
// Exact ties break canonically by lowest material ID.
inline uint32_t selectSdfTrilinearMaterial( float c000, float c100, float c010, float c110, float c001,
											float c101, float c011, float c111, uint32_t m000, uint32_t m100,
											uint32_t m010, uint32_t m110, uint32_t m001, uint32_t m101,
											uint32_t m011, uint32_t m111, float tx, float ty, float tz ) {
	const float wx0 = 1.0f - tx;
	const float wy0 = 1.0f - ty;
	const float wz0 = 1.0f - tz;
	const float phi[8] = { c000, c100, c010, c110, c001, c101, c011, c111 };
	const uint32_t mat[8] = { m000, m100, m010, m110, m001, m101, m011, m111 };
	const float w[8] = { wx0 * wy0 * wz0, tx * wy0 * wz0, wx0 * ty * wz0, tx * ty * wz0,
						 wx0 * wy0 * tz,  tx * wy0 * tz,  wx0 * ty * tz,  tx * ty * tz };
	const float cx[8] = { 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f };
	const float cy[8] = { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f };
	const float cz[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f };

	bool hasStrictSolid = false;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		if ( phi[i] < 0.0f ) {
			hasStrictSolid = true;
			break;
		}
	}
	bool isSolid[8];
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		isSolid[i] = hasStrictSolid ? ( phi[i] < 0.0f ) : ( phi[i] <= 0.0f );
	}

	float bestSolidW = 0.0f;
	uint32_t bestSolidMat = m000;
	bool hasSolid = false;
	float nearestSolidD2 = 1.0e30f;
	uint32_t nearestSolidMat = m000;
	float closestIsoAbs = 1.0e30f;
	uint32_t closestIsoMat = m000;

	for ( uint32_t i = 0u; i < 8u; ++i ) {
		const float absPhi = vsdf_detail::vsdfAbs( phi[i] );
		if ( i == 0u || absPhi < closestIsoAbs || ( absPhi == closestIsoAbs && mat[i] < closestIsoMat ) ) {
			closestIsoAbs = absPhi;
			closestIsoMat = mat[i];
		}
		if ( isSolid[i] ) {
			const float dx = tx - cx[i];
			const float dy = ty - cy[i];
			const float dz = tz - cz[i];
			const float d2 = dx * dx + dy * dy + dz * dz;
			if ( !hasSolid || d2 < nearestSolidD2 ||
				 ( d2 == nearestSolidD2 && mat[i] < nearestSolidMat ) ) {
				nearestSolidD2 = d2;
				nearestSolidMat = mat[i];
			}
			hasSolid = true;
			bool seenBefore = false;
			for ( uint32_t p = 0u; p < i; ++p ) {
				if ( isSolid[p] && mat[p] == mat[i] ) {
					seenBefore = true;
					break;
				}
			}
			if ( !seenBefore ) {
				float sumW = 0.0f;
				for ( uint32_t j = i; j < 8u; ++j ) {
					if ( isSolid[j] && mat[j] == mat[i] ) {
						sumW += w[j];
					}
				}
				if ( sumW > bestSolidW || ( sumW > 0.0f && sumW == bestSolidW && mat[i] < bestSolidMat ) ) {
					bestSolidW = sumW;
					bestSolidMat = mat[i];
				}
			}
		}
	}
	if ( hasSolid ) {
		return ( bestSolidW > 1.0e-6f ) ? bestSolidMat : nearestSolidMat;
	}
	return closestIsoMat;
}

inline float sampleVolumetricSdfTrilinear( SdfVolumeParams params, ORRA_VSDF_DEV SdfBrickHashEntry* hashTable,
										   ORRA_VSDF_DEV uint16_t* brickPool, ORRA_VSDF_DEV float* hfData,
										   VsdfF3 worldPosCm, float deformNetCm,
										   ORRA_VSDF_THREAD VsdfF3& outGrad,
										   ORRA_VSDF_THREAD uint32_t& outMatId ) {
	// Subtract authoritative surface deformation offset along Z so depressions/rims shift the SDF lockstep!
	const float evalZ = worldPosCm.z - deformNetCm;
	const float fx = worldPosCm.x * params.invVoxelSizeCm;
	const float fy = worldPosCm.y * params.invVoxelSizeCm;
	const float fz = evalZ * params.invVoxelSizeCm;
	const int32_t gx = int32_t( vsdf_detail::vsdfFloor( fx ) );
	const int32_t gy = int32_t( vsdf_detail::vsdfFloor( fy ) );
	const int32_t gz = int32_t( vsdf_detail::vsdfFloor( fz ) );
	const float tx = fx - float( gx );
	const float ty = fy - float( gy );
	const float tz = fz - float( gz );

	uint32_t m000 = params.defaultMaterialId;
	uint32_t m100 = params.defaultMaterialId;
	uint32_t m010 = params.defaultMaterialId;
	uint32_t m110 = params.defaultMaterialId;
	uint32_t m001 = params.defaultMaterialId;
	uint32_t m101 = params.defaultMaterialId;
	uint32_t m011 = params.defaultMaterialId;
	uint32_t m111 = params.defaultMaterialId;
	const float c000 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx, gy, gz, m000 );
	const float c100 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx + 1, gy, gz, m100 );
	const float c010 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx, gy + 1, gz, m010 );
	const float c110 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx + 1, gy + 1, gz, m110 );
	const float c001 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx, gy, gz + 1, m001 );
	const float c101 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx + 1, gy, gz + 1, m101 );
	const float c011 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx, gy + 1, gz + 1, m011 );
	const float c111 = sampleSdfCornerCm( params, hashTable, brickPool, hfData, gx + 1, gy + 1, gz + 1, m111 );

	const float x00 = c000 + ( c100 - c000 ) * tx;
	const float x10 = c010 + ( c110 - c010 ) * tx;
	const float x01 = c001 + ( c101 - c001 ) * tx;
	const float x11 = c011 + ( c111 - c011 ) * tx;
	const float y0 = x00 + ( x10 - x00 ) * ty;
	const float y1 = x01 + ( x11 - x01 ) * ty;
	const float val = y0 + ( y1 - y0 ) * tz;

	const float dx00 = c100 - c000;
	const float dx10 = c110 - c010;
	const float dx01 = c101 - c001;
	const float dx11 = c111 - c011;
	const float dx0 = dx00 + ( dx10 - dx00 ) * ty;
	const float dx1 = dx01 + ( dx11 - dx01 ) * ty;
	const float dX = ( dx0 + ( dx1 - dx0 ) * tz ) * params.invVoxelSizeCm;

	const float dy0 = x10 - x00;
	const float dy1 = x11 - x01;
	const float dY = ( dy0 + ( dy1 - dy0 ) * tz ) * params.invVoxelSizeCm;

	const float dZ = ( y1 - y0 ) * params.invVoxelSizeCm;

	outGrad = VsdfF3{ dX, dY, dZ };
	outMatId = selectSdfTrilinearMaterial( c000, c100, c010, c110, c001, c101, c011, c111, m000, m100, m010,
										   m110, m001, m101, m011, m111, tx, ty, tz );
	return val;
}

// ============================================================================
// Lockstep Visual <-> Physics/IK Unified Authoritative Surface Query
// ONE single shared function consumed identically by Rendering, ParallelSolver,
// and FullBodyIK / TerrainIK feet (zero floating over craters or clipping into
// mud rims or cave overhangs!).
// ============================================================================

inline AuthoritativeSurfaceHit
queryAuthoritativeSurface( SdfVolumeParams params, ORRA_VSDF_DEV SdfBrickHashEntry* hashTable,
						   ORRA_VSDF_DEV uint16_t* brickPool, ORRA_VSDF_DEV uint32_t* portalMask,
						   ORRA_VSDF_DEV float* hfData, VsdfF3 probeWorldCm, float deformNetCm ) {
	AuthoritativeSurfaceHit hit{};
	const float hfBaseZ =
		sampleSdfHeightfieldCm( params, hfData, probeWorldCm.x, probeWorldCm.y ) + deformNetCm;
	const int32_t gx = int32_t( vsdf_detail::vsdfFloor( probeWorldCm.x * params.invVoxelSizeCm ) );
	const int32_t gy = int32_t( vsdf_detail::vsdfFloor( probeWorldCm.y * params.invVoxelSizeCm ) );
	const int32_t bx = gx >> 4;
	const int32_t by = gy >> 4;

	// Fast path (98% of world): no volumetric bricks in this column -> pure 2.5D heightfield + deformation.
	const bool colActive = isPortalColumnActive( portalMask, params, bx, by ) ||
						   isPortalColumnActive( portalMask, params, ( gx + 1 ) >> 4, by ) ||
						   isPortalColumnActive( portalMask, params, bx, ( gy + 1 ) >> 4 ) ||
						   isPortalColumnActive( portalMask, params, ( gx + 1 ) >> 4, ( gy + 1 ) >> 4 );
	if ( !colActive ) {
		const VsdfF3 n = sampleSdfHeightfieldNormal( params, hfData, probeWorldCm.x, probeWorldCm.y );
		hit.surfacePosAndSignedDepthCm =
			VsdfF4{ probeWorldCm.x, probeWorldCm.y, hfBaseZ, probeWorldCm.z - hfBaseZ };
		hit.normalAndCeilingZCm = VsdfF4{ n.x, n.y, n.z, 1e6f };
		hit.materialId = params.defaultMaterialId;
		hit.isVolumetric = 0u;
		hit.hasOverhangCeiling = 0u;
		hit.ceilingClearanceCm = 1e6f;
		return hit;
	}

	// Volumetric column path: find all exact SDF zero-crossings along vertical line (x, y, z)
	// using the exact same trilinear brick SDF as GPU Dual-Contouring extraction!
	const float halfRange = vsdf_detail::vsdfMax( params.voxelSizeCm * 8.0f, params.searchHalfRangeCm );
	const float zMin = probeWorldCm.z - halfRange;
	const float zMax = probeWorldCm.z + halfRange;
	const float stepZ = params.voxelSizeCm * 0.5f;
	const uint32_t steps = uint32_t( ( zMax - zMin ) / stepZ );
	const uint32_t bisectIters = ( params.bisectionIterations > 0u ) ? params.bisectionIterations : 14u;

	VsdfF3 probeGrad{ 0.0f, 0.0f, 1.0f };
	uint32_t probeMat = params.defaultMaterialId;
	const float probeSdf = sampleVolumetricSdfTrilinear( params, hashTable, brickPool, hfData, probeWorldCm,
														 deformNetCm, probeGrad, probeMat );

	bool foundAny = false;
	bool foundFloor = false;
	float bestFloorDist = 1e30f;
	float bestFloorZ = hfBaseZ;
	VsdfF3 bestFloorN{ 0.0f, 0.0f, 1.0f };
	uint32_t bestFloorMat = params.defaultMaterialId;

	float bestAnyDist = 1e30f;
	float bestAnyZ = hfBaseZ;
	VsdfF3 bestAnyN{ 0.0f, 0.0f, 1.0f };
	uint32_t bestAnyMat = params.defaultMaterialId;

	// Track all ceiling crossings (negative-Z normal) so we report exact overhead clearance.
	float ceilZs[8];
	uint32_t ceilCount = 0u;

	VsdfF3 tmpGrad{ 0.0f, 0.0f, 1.0f };
	uint32_t tmpMat = params.defaultMaterialId;
	float prevZ = zMin;
	float prevS = sampleVolumetricSdfTrilinear( params, hashTable, brickPool, hfData,
												VsdfF3{ probeWorldCm.x, probeWorldCm.y, prevZ }, deformNetCm,
												tmpGrad, tmpMat );

	for ( uint32_t s = 1u; s <= steps; ++s ) {
		const float curZ = zMin + float( s ) * stepZ;
		const float curS = sampleVolumetricSdfTrilinear( params, hashTable, brickPool, hfData,
														 VsdfF3{ probeWorldCm.x, probeWorldCm.y, curZ },
														 deformNetCm, tmpGrad, tmpMat );
		if ( ( prevS < 0.0f ) != ( curS < 0.0f ) ) {
			float loZ = prevZ;
			float hiZ = curZ;
			float loS = prevS;
			VsdfF3 rootGrad = tmpGrad;
			uint32_t rootMat = tmpMat;
			for ( uint32_t it = 0u; it < bisectIters; ++it ) {
				const float midZ = 0.5f * ( loZ + hiZ );
				const float midS = sampleVolumetricSdfTrilinear( params, hashTable, brickPool, hfData,
																 VsdfF3{ probeWorldCm.x, probeWorldCm.y, midZ },
																 deformNetCm, rootGrad, rootMat );
				if ( ( loS < 0.0f ) == ( midS < 0.0f ) ) {
					loZ = midZ;
					loS = midS;
				} else {
					hiZ = midZ;
				}
			}
			const float rootZ = 0.5f * ( loZ + hiZ );
			(void)sampleVolumetricSdfTrilinear( params, hashTable, brickPool, hfData,
												VsdfF3{ probeWorldCm.x, probeWorldCm.y, rootZ }, deformNetCm,
												rootGrad, rootMat );
			const VsdfF3 rootN = vsdf_detail::vsdfNormalize3( rootGrad );
			const float dist = vsdf_detail::vsdfAbs( rootZ - probeWorldCm.z );
			foundAny = true;
			if ( dist < bestAnyDist ) {
				bestAnyDist = dist;
				bestAnyZ = rootZ;
				bestAnyN = rootN;
				bestAnyMat = rootMat;
			}
			if ( rootN.z > 0.05f ) {
				if ( dist < bestFloorDist ) {
					foundFloor = true;
					bestFloorDist = dist;
					bestFloorZ = rootZ;
					bestFloorN = rootN;
					bestFloorMat = rootMat;
				}
			} else if ( rootN.z < -0.10f && ceilCount < 8u ) {
				ceilZs[ceilCount++] = rootZ;
			}
		}
		prevZ = curZ;
		prevS = curS;
	}

	const float chosenZ = foundFloor ? bestFloorZ : ( foundAny ? bestAnyZ : hfBaseZ );
	const VsdfF3 chosenN =
		foundFloor ? bestFloorN : ( foundAny ? bestAnyN : vsdf_detail::vsdfNormalize3( probeGrad ) );
	const uint32_t chosenMat = foundFloor ? bestFloorMat : ( foundAny ? bestAnyMat : probeMat );

	float lowestCeilZ = 1e6f;
	uint32_t hasCeil = 0u;
	for ( uint32_t c = 0u; c < ceilCount; ++c ) {
		if ( ceilZs[c] > chosenZ + 1.0f && ceilZs[c] < lowestCeilZ ) {
			lowestCeilZ = ceilZs[c];
			hasCeil = 1u;
		}
	}

	hit.surfacePosAndSignedDepthCm = VsdfF4{ probeWorldCm.x, probeWorldCm.y, chosenZ, probeSdf };
	hit.normalAndCeilingZCm = VsdfF4{ chosenN.x, chosenN.y, chosenN.z, lowestCeilZ };
	hit.materialId = chosenMat;
	hit.isVolumetric = 1u;
	hit.hasOverhangCeiling = hasCeil;
	hit.ceilingClearanceCm = ( hasCeil != 0u ) ? ( lowestCeilZ - chosenZ ) : 1e6f;
	return hit;
}

#undef ORRA_VSDF_CONST
#undef ORRA_VSDF_DEV
#undef ORRA_VSDF_THREAD

} // namespace volumetric
} // namespace terrain
} // namespace world
} // namespace engine

#endif // ORRA_WORLD_TERRAIN_VOLUMETRIC_SDF_H
