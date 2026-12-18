#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_H_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_H_INCLUDED

// ============================================================================
// Decima Open-World Crafting — Non-Destructive Layered Landscape & Stamp Stack
// + Seamless Mesh-to-Terrain Contact Skirt Blending & Hierarchical SVT Decals
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Portable Evaluators
//
// Coordinate, SVT & SDF Conventions (Aligned with TerrainClipmap,
// TerrainSvtAndErosion, and VolumetricTerrainSdf):
//  - Right-handed Z-up (+Z elevation in metres, XY horizontal ground plane)
//  - World units in metres (SI); exact conversion constants provided for
//    cm-space clipmap/brick interoperability (1 m = 100 cm).
//  - SDF sign convention: negative (< 0) = SOLID rock/ground,
//    positive (> 0) = AIR; flat ground floor has grad(sdf) = (0, 0, +1).
//  - SVT virtual-to-physical 16-bit page table packing matches
//    TerrainSvtAndErosion (physX[0..3], physY[4..7], mip[8..11], valid[12]).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_OW_CONST static constant constexpr
#define ORRA_OW_INIT( x )
#define ORRA_OW_THREAD thread
#define ORRA_OW_DEV_PTR const device
#define ORRA_OW_NOEXCEPT
#define ORRA_OW_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_OW_CONST inline constexpr
#define ORRA_OW_INIT( x ) = x
#define ORRA_OW_THREAD
#define ORRA_OW_DEV_PTR const
#define ORRA_OW_NOEXCEPT noexcept
#define ORRA_OW_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace openworld {

// ============================================================================
// Immutable Mathematical, Unit & Bit-Packing Constants
// ============================================================================
ORRA_OW_CONST uint32_t kInvalidLandscapeId = 0xFFFFFFFFu;
ORRA_OW_CONST float kOpenWorldPi = 3.14159265358979323846f;
ORRA_OW_CONST float kOpenWorldTwoPi = 6.28318530717958647692f;
ORRA_OW_CONST float kOpenWorldMetersToCm = 100.0f;
ORRA_OW_CONST float kOpenWorldCmToMeters = 0.01f;
ORRA_OW_CONST float kOpenWorldEps = 1.0e-5f;

// Fixed-point quantization scales for 48-byte TerrainMeshSkirtInput ABI.
ORRA_OW_CONST float kSkirtOctQuantScale = 32767.0f;
ORRA_OW_CONST float kSkirtOctInvQuantScale = 1.0f / 32767.0f;
ORRA_OW_CONST float kSkirtUnorm16Scale = 65535.0f;
ORRA_OW_CONST float kSkirtUnorm16InvScale = 1.0f / 65535.0f;
ORRA_OW_CONST float kSkirtHeightQ12Scale = 4096.0f;
ORRA_OW_CONST float kSkirtHeightQ12InvScale = 1.0f / 4096.0f;
ORRA_OW_CONST float kSkirtHeightQ12MaxM = 65535.0f / 4096.0f;

// SVT 16-bit page table validity bit (aligned with TerrainSvtAndErosion.h).
ORRA_OW_CONST uint16_t kOpenWorldSvtPageValidBit = 0x1000u;

// ============================================================================
// Enums & Bitmasks
// ============================================================================

enum StampBlendOp : uint32_t {
	kBlendAdd = 0u,
	kBlendMax = 1u,
	kBlendMin = 2u,
	kBlendAlpha = 3u,
	kBlendFlatten = 4u,
	kBlendCarveSdf = 5u,
	kBlendMaterialOverride = 6u,
};

enum StampShapeKind : uint32_t {
	kShapeGaussian = 0u,
	kShapeMesaTerrace = 1u,
	kShapeCliffEscarpment = 2u,
	kShapeCraterRim = 3u,
	kShapeSplineStrip = 4u,
};

enum WorldDecalKind : uint32_t {
	kDecalRoadMarking = 0u,
	kDecalTireRut = 1u,
	kDecalBlastScorch = 2u,
	kDecalMossColony = 3u,
	kDecalMudSplatter = 4u,
	kDecalSnowDrift = 5u,
};

enum LandscapeLayerKind : uint32_t {
	kLayerMacro = 0u,
	kLayerErosion = 1u,
	kLayerStamps = 2u,
	kLayerSplineFlatten = 3u,
	kLayerCustom = 4u,
};

enum LandscapeStampFlags : uint32_t {
	kLandscapeStampFlagNone = 0u,
	kStampFlagOverrideMaterial = 1u << 0u,
	kStampFlagCarveSdf = 1u << 1u,
	kStampFlagInvertProfile = 1u << 2u,
};

enum LandscapeBakeFlags : uint32_t {
	kBakeFlagNone = 0u,
	kBakeFlagEnabled = 1u << 0u,
	kBakeFlagEnableBaseMacro = 1u << 1u,
	kBakeFlagEnableErosion = 1u << 2u,
	kBakeFlagEnableStamps = 1u << 3u,
	kBakeFlagEnableDecals = 1u << 4u,
	kBakeFlagEnableSnowLip = 1u << 5u,
	kBakeFlagEnableNoiseBreakup = 1u << 6u,
	kBakeFlagPersistentTileBake = 1u << 7u,
	kBakeFlagAll = ( 1u << 0u ) | ( 1u << 1u ) | ( 1u << 2u ) | ( 1u << 3u ) | ( 1u << 4u ) |
				   ( 1u << 5u ) | ( 1u << 6u ),
};

enum SkirtInputFlags : uint32_t {
	kSkirtInFlagNone = 0u,
	kSkirtInFlagEnableNoiseBreakup = 1u << 0u,
	kSkirtInFlagEnableSnowLip = 1u << 1u,
	kSkirtInFlagEnableWetnessClimb = 1u << 2u,
	kSkirtInFlagAll = ( 1u << 0u ) | ( 1u << 1u ) | ( 1u << 2u ),
};

enum SkirtOutputFlags : uint32_t {
	kSkirtOutFlagNone = 0u,
	kSkirtOutFlagBlended = 1u << 0u,
	kSkirtOutFlagFullyTerrain = 1u << 1u,
	kSkirtOutFlagFullyMesh = 1u << 2u,
	kSkirtOutFlagSnowLipActive = 1u << 3u,
	kSkirtOutFlagWetContact = 1u << 4u,
};

enum BakedTexelFlags : uint32_t {
	kTexelFlagNone = 0u,
	kTexelFlagSdfCarved = 1u << 0u,
	kTexelFlagFlattened = 1u << 1u,
	kTexelFlagMaterialOverridden = 1u << 2u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact ABI Sizes)
// ============================================================================

// Ordered non-destructive landscape edit layer descriptor (32 bytes exact).
struct LandscapeLayerGpu {
	uint32_t layerId ORRA_OW_INIT( 0u );
	uint32_t orderIndex ORRA_OW_INIT( 0u );
	uint32_t layerKind ORRA_OW_INIT( kLayerStamps );
	uint32_t enabled ORRA_OW_INIT( 1u );
	float opacity01 ORRA_OW_INIT( 1.0f );
	float heightScale ORRA_OW_INIT( 1.0f );
	uint32_t flags ORRA_OW_INIT( 0u );
	uint32_t reserved ORRA_OW_INIT( 0u );
};
static_assert( sizeof( LandscapeLayerGpu ) == 32u, "LandscapeLayerGpu ABI must be exactly 32 bytes" );

// Non-destructive terrain height / flatten / SDF-carve / material stamp (64 bytes exact).
struct LandscapeStampGpu {
	float worldCenterX ORRA_OW_INIT( 0.0f );
	float worldCenterY ORRA_OW_INIT( 0.0f );
	float radiusM ORRA_OW_INIT( 10.0f );
	float falloffWidthM ORRA_OW_INIT( 4.0f );
	float heightDeltaM ORRA_OW_INIT( 0.0f );
	float rotationRad ORRA_OW_INIT( 0.0f );
	uint32_t layerIndex ORRA_OW_INIT( 0u );
	uint32_t blendOp ORRA_OW_INIT( kBlendAdd );
	uint32_t shapeKind ORRA_OW_INIT( kShapeGaussian );
	uint32_t materialId ORRA_OW_INIT( 0u );
	float sdfCarveDepthM ORRA_OW_INIT( 0.0f );
	float weight01 ORRA_OW_INIT( 1.0f );
	uint32_t enabled ORRA_OW_INIT( 1u );
	uint32_t flags ORRA_OW_INIT( kLandscapeStampFlagNone );
	// Shape-specific parameter:
	//  - kShapeMesaTerrace: terrace step count (e.g. 3.0)
	//  - kShapeCliffEscarpment: escarpment steepness factor (e.g. 4.0)
	//  - kShapeCraterRim: ejecta rim height ratio relative to bowl depth (e.g. 0.30)
	//  - kShapeSplineStrip: half-length along rotated local X axis in metres
	float shapeParam ORRA_OW_INIT( 0.0f );
	uint32_t stampId ORRA_OW_INIT( kInvalidLandscapeId );
};
static_assert( sizeof( LandscapeStampGpu ) == 64u, "LandscapeStampGpu ABI must be exactly 64 bytes" );

// Hierarchical SVT world decal composited directly into SVT tiles (64 bytes exact).
struct WorldSvtDecalGpu {
	float worldPosX ORRA_OW_INIT( 0.0f );
	float worldPosY ORRA_OW_INIT( 0.0f );
	float halfExtentX ORRA_OW_INIT( 4.0f );
	float halfExtentY ORRA_OW_INIT( 4.0f );
	float rotationRad ORRA_OW_INIT( 0.0f );
	uint32_t priority ORRA_OW_INIT( 0u );
	uint32_t decalKind ORRA_OW_INIT( kDecalRoadMarking );
	float albedoR ORRA_OW_INIT( 0.5f );
	float albedoG ORRA_OW_INIT( 0.5f );
	float albedoB ORRA_OW_INIT( 0.5f );
	float roughness ORRA_OW_INIT( 0.7f );
	float wetness01 ORRA_OW_INIT( 0.0f );
	float fadeStartDistM ORRA_OW_INIT( 45.0f );
	float fadeEndDistM ORRA_OW_INIT( 120.0f );
	float opacity01 ORRA_OW_INIT( 1.0f );
	uint32_t enabled ORRA_OW_INIT( 1u );
};
static_assert( sizeof( WorldSvtDecalGpu ) == 64u, "WorldSvtDecalGpu ABI must be exactly 64 bytes" );

// Compact Decima mesh-to-terrain contact skirt blend query (48 bytes exact).
// Uses FP32 world coordinates + terrain elevation, 16-bit octahedral normals
// (< 3e-5 angular error), 16-bit UNORM PBR channels (< 8e-6 precision), and
// Q12 fixed-point snow/skirt heights (0..16 m at 0.24 mm step).
struct TerrainMeshSkirtInput {
	float worldPosX ORRA_OW_INIT( 0.0f );
	float worldPosY ORRA_OW_INIT( 0.0f );
	float worldPosZ ORRA_OW_INIT( 0.0f );
	float terrainHeightM ORRA_OW_INIT( 0.0f );
	uint32_t packedMeshNormalOct ORRA_OW_INIT( 0u );
	uint32_t packedTerrainNormalOct ORRA_OW_INIT( 0u );
	uint16_t meshAlbedoR16 ORRA_OW_INIT( 0u );
	uint16_t meshAlbedoG16 ORRA_OW_INIT( 0u );
	uint16_t meshAlbedoB16 ORRA_OW_INIT( 0u );
	uint16_t meshRoughness16 ORRA_OW_INIT( 0u );
	uint16_t terrainAlbedoR16 ORRA_OW_INIT( 0u );
	uint16_t terrainAlbedoG16 ORRA_OW_INIT( 0u );
	uint16_t terrainAlbedoB16 ORRA_OW_INIT( 0u );
	uint16_t terrainRoughness16 ORRA_OW_INIT( 0u );
	uint16_t terrainWetness16 ORRA_OW_INIT( 0u );
	uint16_t terrainSnowDepthQ12 ORRA_OW_INIT( 0u );
	uint16_t skirtBlendHeightQ12 ORRA_OW_INIT( 0u );
	uint16_t flags ORRA_OW_INIT( uint16_t( kSkirtInFlagAll ) );
};
static_assert( sizeof( TerrainMeshSkirtInput ) == 48u, "TerrainMeshSkirtInput ABI must be exactly 48 bytes" );

// Evaluated Decima mesh-to-terrain contact skirt blend output (48 bytes exact).
struct TerrainMeshSkirtOutput {
	float blendedAlbedoR ORRA_OW_INIT( 0.0f );
	float blendedAlbedoG ORRA_OW_INIT( 0.0f );
	float blendedAlbedoB ORRA_OW_INIT( 0.0f );
	float blendedNormalX ORRA_OW_INIT( 0.0f );
	float blendedNormalY ORRA_OW_INIT( 0.0f );
	float blendedNormalZ ORRA_OW_INIT( 1.0f );
	float blendedRoughness ORRA_OW_INIT( 0.8f );
	float blendedWetness01 ORRA_OW_INIT( 0.0f );
	float snowLipThicknessM ORRA_OW_INIT( 0.0f );
	float blendFactor01 ORRA_OW_INIT( 0.0f );
	float noiseBreakup01 ORRA_OW_INIT( 0.5f );
	uint32_t flags ORRA_OW_INIT( kSkirtOutFlagNone );
};
static_assert( sizeof( TerrainMeshSkirtOutput ) == 48u,
			   "TerrainMeshSkirtOutput ABI must be exactly 48 bytes" );

// Regional dirty-tile dispatch descriptor (16 bytes exact).
struct DirtyTileDispatchGpu {
	uint32_t tileX ORRA_OW_INIT( 0u );
	uint32_t tileY ORRA_OW_INIT( 0u );
	uint32_t batchSlot ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( DirtyTileDispatchGpu ) == 16u, "DirtyTileDispatchGpu ABI must be exactly 16 bytes" );

// Baked regional landscape tile texel: height, narrow-band SDF, unit normal, material (32 bytes exact).
struct BakedTileTexelGpu {
	float heightM ORRA_OW_INIT( 0.0f );
	float sdfNarrowBandM ORRA_OW_INIT( 0.0f );
	float normalX ORRA_OW_INIT( 0.0f );
	float normalY ORRA_OW_INIT( 0.0f );
	float normalZ ORRA_OW_INIT( 1.0f );
	float slope01 ORRA_OW_INIT( 0.0f );
	uint32_t materialId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( kTexelFlagNone );
};
static_assert( sizeof( BakedTileTexelGpu ) == 32u, "BakedTileTexelGpu ABI must be exactly 32 bytes" );

// Composited SVT tile surface texel with priority-sorted world decals (32 bytes exact).
struct SvtDecalTileTexelGpu {
	float albedoR ORRA_OW_INIT( 0.0f );
	float albedoG ORRA_OW_INIT( 0.0f );
	float albedoB ORRA_OW_INIT( 0.0f );
	float roughness ORRA_OW_INIT( 0.8f );
	float wetness01 ORRA_OW_INIT( 0.0f );
	float snowDepthM ORRA_OW_INIT( 0.0f );
	float totalDecalWeight01 ORRA_OW_INIT( 0.0f );
	// [0..7] = highest-priority applied decalKind, [8] = anyDecalApplied, [16..31] = appliedDecalCount
	uint32_t decalMeta ORRA_OW_INIT( 0u );
};
static_assert( sizeof( SvtDecalTileTexelGpu ) == 32u, "SvtDecalTileTexelGpu ABI must be exactly 32 bytes" );

// Shared GPU uniform block for regional tile bake, SVT decal compositing & skirt blend (128 bytes exact).
struct LandscapeBakeUniforms {
	float worldOriginX ORRA_OW_INIT( -1024.0f );
	float worldOriginY ORRA_OW_INIT( -1024.0f );
	float tileSpanM ORRA_OW_INIT( 64.0f );
	uint32_t tileRes ORRA_OW_INIT( 64u );

	float dirtyTileOriginX ORRA_OW_INIT( 0.0f );
	float dirtyTileOriginY ORRA_OW_INIT( 0.0f );
	uint32_t tilesX ORRA_OW_INIT( 32u );
	uint32_t tilesY ORRA_OW_INIT( 32u );

	uint32_t stampCount ORRA_OW_INIT( 0u );
	uint32_t decalCount ORRA_OW_INIT( 0u );
	uint32_t layerCount ORRA_OW_INIT( 0u );
	uint32_t dirtyTileBatchCount ORRA_OW_INIT( 0u );

	float baseNoiseAmpM ORRA_OW_INIT( 18.0f );
	float baseNoiseFreq ORRA_OW_INIT( 0.004f );
	float baseElevationM ORRA_OW_INIT( 0.0f );
	float sdfNarrowBandM ORRA_OW_INIT( 4.0f );

	float sdfIsoZOffsetM ORRA_OW_INIT( 0.0f );
	float cameraPosX ORRA_OW_INIT( 0.0f );
	float cameraPosY ORRA_OW_INIT( 0.0f );
	float cameraPosZ ORRA_OW_INIT( 2.0f );

	float skirtDefaultBlendHeightM ORRA_OW_INIT( 0.55f );
	float skirtNormalFalloffExp ORRA_OW_INIT( 1.35f );
	float skirtNoiseBreakupAmp ORRA_OW_INIT( 0.35f );
	float skirtNoiseBreakupFreq ORRA_OW_INIT( 2.8f );

	float skirtSnowLipGain ORRA_OW_INIT( 0.85f );
	float skirtWetnessTransfer ORRA_OW_INIT( 1.25f );
	float erosionAmpM ORRA_OW_INIT( 2.4f );
	float erosionFreq ORRA_OW_INIT( 0.025f );

	float decalSnowDriftBaseDepthM ORRA_OW_INIT( 0.25f );
	uint32_t skirtBatchCount ORRA_OW_INIT( 0u );
	uint32_t deterministicSeed ORRA_OW_INIT( 20260417u );
	uint32_t flags ORRA_OW_INIT( kBakeFlagAll );
};
static_assert( sizeof( LandscapeBakeUniforms ) == 128u, "LandscapeBakeUniforms ABI must be exactly 128 bytes" );

// ============================================================================
// Portable Scalar & Vector Helpers (Exact CPU <-> Metal 3.1 Parity)
// ============================================================================

namespace landscape_detail {

struct Vec3F {
	float x;
	float y;
	float z;
};

ORRA_OW_NODISCARD inline float owMin( float a, float b ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_OW_NODISCARD inline float owMax( float a, float b ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_OW_NODISCARD inline float owClamp( float x, float lo, float hi ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

ORRA_OW_NODISCARD inline float owSaturate( float x ) ORRA_OW_NOEXCEPT {
	return owClamp( x, 0.0f, 1.0f );
}

ORRA_OW_NODISCARD inline float owAbs( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

ORRA_OW_NODISCARD inline float owFloor( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

ORRA_OW_NODISCARD inline float owRound( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::rint( x );
#else
	return std::nearbyint( x );
#endif
}

ORRA_OW_NODISCARD inline float owSqrt( float x ) ORRA_OW_NOEXCEPT {
	const float s = owMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::sqrt( s );
#else
	return std::sqrt( s );
#endif
}

ORRA_OW_NODISCARD inline float owSin( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_OW_NODISCARD inline float owCos( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_OW_NODISCARD inline float owExp( float x ) ORRA_OW_NOEXCEPT {
	const float c = owClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_OW_NODISCARD inline float owPowSafe( float base, float exponent ) ORRA_OW_NOEXCEPT {
	if ( base <= 0.0f ) {
		return 0.0f;
	}
	if ( base == 1.0f ) {
		return 1.0f;
	}
#ifdef __METAL_VERSION__
	return metal::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

ORRA_OW_NODISCARD inline float owLerp( float a, float b, float t ) ORRA_OW_NOEXCEPT {
	return a + ( b - a ) * t;
}

ORRA_OW_NODISCARD inline float owSmoothstep( float e0, float e1, float x ) ORRA_OW_NOEXCEPT {
	const float denom = e1 - e0;
	if ( owAbs( denom ) <= 1.0e-7f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = owSaturate( ( x - e0 ) / denom );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_OW_NODISCARD inline float owQuintic( float t ) ORRA_OW_NOEXCEPT {
	return t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
}

ORRA_OW_NODISCARD inline Vec3F owNormalize3( Vec3F v ) ORRA_OW_NOEXCEPT {
	const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( lenSq <= 1.0e-12f ) {
		return Vec3F{ 0.0f, 0.0f, 1.0f };
	}
	const float invLen = 1.0f / owSqrt( lenSq );
	return Vec3F{ v.x * invLen, v.y * invLen, v.z * invLen };
}

ORRA_OW_NODISCARD inline float owDot3( Vec3F a, Vec3F b ) ORRA_OW_NOEXCEPT {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Deterministic 2D integer hash -> [0, 1].
ORRA_OW_NODISCARD inline float owHash21( int32_t ix, int32_t iy, uint32_t seed ) ORRA_OW_NOEXCEPT {
	uint32_t h = ( uint32_t( ix ) * 374761393u ) ^ ( uint32_t( iy ) * 668265263u ) ^ ( seed * 2246822519u );
	h ^= h >> 13u;
	h *= 1274126177u;
	h ^= h >> 16u;
	return float( h & 0x00FFFFFFu ) * ( 1.0f / 16777215.0f );
}

// C2-continuous quintic value noise in [0, 1].
ORRA_OW_NODISCARD inline float owValueNoise2D( float x, float y, uint32_t seed ) ORRA_OW_NOEXCEPT {
	const float fx = owFloor( x );
	const float fy = owFloor( y );
	const int32_t ix = int32_t( fx );
	const int32_t iy = int32_t( fy );
	const float tx = owQuintic( x - fx );
	const float ty = owQuintic( y - fy );

	const float v00 = owHash21( ix, iy, seed );
	const float v10 = owHash21( ix + 1, iy, seed );
	const float v01 = owHash21( ix, iy + 1, seed );
	const float v11 = owHash21( ix + 1, iy + 1, seed );
	const float vx0 = owLerp( v00, v10, tx );
	const float vx1 = owLerp( v01, v11, tx );
	return owLerp( vx0, vx1, ty );
}

// 3-octave zero-mean geological fBm in [-1, 1].
ORRA_OW_NODISCARD inline float owFbm2D( float x, float y, uint32_t seed ) ORRA_OW_NOEXCEPT {
	const float n0 = owValueNoise2D( x, y, seed ) * 2.0f - 1.0f;
	const float n1 = owValueNoise2D( x * 2.0f + 13.7f, y * 2.0f - 9.3f, seed ^ 0x9E3779B9u ) * 2.0f - 1.0f;
	const float n2 = owValueNoise2D( x * 4.0f - 21.1f, y * 4.0f + 17.9f, seed ^ 0x85EBCA6Bu ) * 2.0f - 1.0f;
	return ( n0 * 0.5714286f ) + ( n1 * 0.2857143f ) + ( n2 * 0.1428571f );
}

// Ridged multifractal gully profile in [0, 1].
ORRA_OW_NODISCARD inline float owRidgedGully2D( float x, float y, uint32_t seed ) ORRA_OW_NOEXCEPT {
	const float a = 1.0f - owAbs( owValueNoise2D( x, y, seed ^ 0x27D4EB2Du ) * 2.0f - 1.0f );
	const float b = 1.0f - owAbs( owValueNoise2D( x * 2.0f + 5.2f, y * 2.0f - 11.4f, seed ^ 0x165667B1u ) * 2.0f - 1.0f );
	return owSaturate( ( a * a ) * 0.65f + ( b * b ) * 0.35f );
}

// Deterministic base terrain material PBR palette keyed by materialId.
inline void evalTerrainMaterialBasePbr( uint32_t materialId, float slope01, ORRA_OW_THREAD Vec3F& outAlbedo,
										ORRA_OW_THREAD float& outRoughness, ORRA_OW_THREAD float& outWetness,
										ORRA_OW_THREAD float& outSnowDepthM ) ORRA_OW_NOEXCEPT {
	const float rockBlend = owSmoothstep( 0.25f, 0.55f, slope01 );
	Vec3F baseCol{ 0.20f, 0.26f, 0.14f };
	float baseRough = 0.84f;
	float baseWet = 0.08f;
	float baseSnow = 0.0f;

	if ( materialId == 1u ) {
		// Exposed cliff slate / basalt
		baseCol = Vec3F{ 0.32f, 0.31f, 0.29f };
		baseRough = 0.78f;
		baseWet = 0.05f;
	} else if ( materialId == 2u ) {
		// Compacted gravel / roadbed
		baseCol = Vec3F{ 0.36f, 0.34f, 0.30f };
		baseRough = 0.72f;
		baseWet = 0.10f;
	} else if ( materialId == 3u ) {
		// Scorched / crater volcanic soil
		baseCol = Vec3F{ 0.16f, 0.14f, 0.12f };
		baseRough = 0.88f;
		baseWet = 0.04f;
	} else if ( materialId == 4u ) {
		// Wet riverbank loam / mud
		baseCol = Vec3F{ 0.15f, 0.12f, 0.09f };
		baseRough = 0.52f;
		baseWet = 0.55f;
	} else if ( materialId == 5u ) {
		// Alpine snowpack
		baseCol = Vec3F{ 0.88f, 0.91f, 0.95f };
		baseRough = 0.56f;
		baseWet = 0.15f;
		baseSnow = 0.25f;
	}

	const Vec3F cliffCol{ 0.33f, 0.32f, 0.30f };
	outAlbedo = Vec3F{ owLerp( baseCol.x, cliffCol.x, rockBlend ), owLerp( baseCol.y, cliffCol.y, rockBlend ),
					   owLerp( baseCol.z, cliffCol.z, rockBlend ) };
	outRoughness = owLerp( baseRough, 0.76f, rockBlend );
	outWetness = baseWet;
	outSnowDepthM = baseSnow * ( 1.0f - rockBlend );
}

} // namespace landscape_detail

// ============================================================================
// SVT Tile Layout & 16-bit Page Table Helpers (Aligned with TerrainSvtAndErosion)
// ============================================================================

ORRA_OW_NODISCARD inline uint16_t packOpenWorldSvtPageEntry( uint32_t physX, uint32_t physY, uint32_t mip,
															 bool valid ) ORRA_OW_NOEXCEPT {
	return uint16_t( ( physX & 0xFu ) | ( ( physY & 0xFu ) << 4u ) | ( ( mip & 0xFu ) << 8u ) |
					 ( valid ? kOpenWorldSvtPageValidBit : 0u ) );
}

ORRA_OW_NODISCARD inline bool openWorldSvtPageValid( uint16_t entry ) ORRA_OW_NOEXCEPT {
	return ( entry & kOpenWorldSvtPageValidBit ) != 0u;
}

ORRA_OW_NODISCARD inline uint32_t openWorldSvtPagePhysX( uint16_t entry ) ORRA_OW_NOEXCEPT {
	return uint32_t( entry & 0xFu );
}

ORRA_OW_NODISCARD inline uint32_t openWorldSvtPagePhysY( uint16_t entry ) ORRA_OW_NOEXCEPT {
	return uint32_t( ( entry >> 4u ) & 0xFu );
}

ORRA_OW_NODISCARD inline uint32_t openWorldSvtPageMip( uint16_t entry ) ORRA_OW_NOEXCEPT {
	return uint32_t( ( entry >> 8u ) & 0xFu );
}

ORRA_OW_NODISCARD inline uint32_t svtDecalMetaTopKind( uint32_t decalMeta ) ORRA_OW_NOEXCEPT {
	return decalMeta & 0xFFu;
}

ORRA_OW_NODISCARD inline bool svtDecalMetaApplied( uint32_t decalMeta ) ORRA_OW_NOEXCEPT {
	return ( decalMeta & ( 1u << 8u ) ) != 0u;
}

ORRA_OW_NODISCARD inline uint32_t svtDecalMetaCount( uint32_t decalMeta ) ORRA_OW_NOEXCEPT {
	return ( decalMeta >> 16u ) & 0xFFFFu;
}

// Computes exact world-space XY (metres) of texel (localX, localY) in tile (tileX, tileY).
inline void computeTileTexelWorldXY( uint32_t tileX, uint32_t tileY, uint32_t localX, uint32_t localY,
									 LandscapeBakeUniforms u, ORRA_OW_THREAD float& outWx,
									 ORRA_OW_THREAD float& outWy ) ORRA_OW_NOEXCEPT {
	const uint32_t res = ( u.tileRes > 0u ) ? u.tileRes : 1u;
	const float cellStepM = u.tileSpanM / float( res );
	const float tileOriginX = u.worldOriginX + float( tileX ) * u.tileSpanM;
	const float tileOriginY = u.worldOriginY + float( tileY ) * u.tileSpanM;
	outWx = tileOriginX + ( float( localX ) + 0.5f ) * cellStepM;
	outWy = tileOriginY + ( float( localY ) + 0.5f ) * cellStepM;
}

// ============================================================================
// 48-Byte TerrainMeshSkirtInput Octahedral & Fixed-Point Pack/Unpack Helpers
// ============================================================================

ORRA_OW_NODISCARD inline uint32_t packOctNormal16( float nx, float ny, float nz ) ORRA_OW_NOEXCEPT {
	const landscape_detail::Vec3F n = landscape_detail::owNormalize3( landscape_detail::Vec3F{ nx, ny, nz } );
	const float l1 = landscape_detail::owAbs( n.x ) + landscape_detail::owAbs( n.y ) + landscape_detail::owAbs( n.z );
	const float invL1 = ( l1 > 1.0e-7f ) ? ( 1.0f / l1 ) : 1.0f;
	float ox = n.x * invL1;
	float oy = n.y * invL1;
	if ( n.z < 0.0f ) {
		const float sx = ( ox >= 0.0f ) ? 1.0f : -1.0f;
		const float sy = ( oy >= 0.0f ) ? 1.0f : -1.0f;
		const float fx = ( 1.0f - landscape_detail::owAbs( oy ) ) * sx;
		const float fy = ( 1.0f - landscape_detail::owAbs( ox ) ) * sy;
		ox = fx;
		oy = fy;
	}
	const int32_t ix =
		int32_t( landscape_detail::owRound( landscape_detail::owClamp( ox, -1.0f, 1.0f ) * kSkirtOctQuantScale ) );
	const int32_t iy =
		int32_t( landscape_detail::owRound( landscape_detail::owClamp( oy, -1.0f, 1.0f ) * kSkirtOctQuantScale ) );
	const uint32_t ux = uint32_t( uint16_t( int16_t( ix ) ) );
	const uint32_t uy = uint32_t( uint16_t( int16_t( iy ) ) );
	return ux | ( uy << 16u );
}

ORRA_OW_NODISCARD inline landscape_detail::Vec3F unpackOctNormal16( uint32_t packed ) ORRA_OW_NOEXCEPT {
	const int32_t ix = int32_t( int16_t( uint16_t( packed & 0xFFFFu ) ) );
	const int32_t iy = int32_t( int16_t( uint16_t( ( packed >> 16u ) & 0xFFFFu ) ) );
	float ox = landscape_detail::owClamp( float( ix ) * kSkirtOctInvQuantScale, -1.0f, 1.0f );
	float oy = landscape_detail::owClamp( float( iy ) * kSkirtOctInvQuantScale, -1.0f, 1.0f );
	const float oz = 1.0f - landscape_detail::owAbs( ox ) - landscape_detail::owAbs( oy );
	if ( oz < 0.0f ) {
		const float t = -oz;
		ox += ( ox >= 0.0f ) ? -t : t;
		oy += ( oy >= 0.0f ) ? -t : t;
	}
	return landscape_detail::owNormalize3( landscape_detail::Vec3F{ ox, oy, oz } );
}

ORRA_OW_NODISCARD inline uint16_t packSkirtUnorm16( float v ) ORRA_OW_NOEXCEPT {
	return uint16_t( landscape_detail::owClamp( landscape_detail::owRound( landscape_detail::owSaturate( v ) * kSkirtUnorm16Scale ),
										 0.0f, kSkirtUnorm16Scale ) );
}

ORRA_OW_NODISCARD inline float unpackSkirtUnorm16( uint16_t q ) ORRA_OW_NOEXCEPT {
	return float( q ) * kSkirtUnorm16InvScale;
}

ORRA_OW_NODISCARD inline uint16_t packSkirtHeightQ12( float meters ) ORRA_OW_NOEXCEPT {
	const float clamped = landscape_detail::owClamp( meters, 0.0f, kSkirtHeightQ12MaxM );
	return uint16_t( landscape_detail::owClamp( landscape_detail::owRound( clamped * kSkirtHeightQ12Scale ), 0.0f, 65535.0f ) );
}

ORRA_OW_NODISCARD inline float unpackSkirtHeightQ12( uint16_t q ) ORRA_OW_NOEXCEPT {
	return float( q ) * kSkirtHeightQ12InvScale;
}

ORRA_OW_NODISCARD inline TerrainMeshSkirtInput makeTerrainMeshSkirtInput(
	float worldPosX, float worldPosY, float worldPosZ, float meshNormalX, float meshNormalY, float meshNormalZ,
	float meshAlbedoR, float meshAlbedoG, float meshAlbedoB, float meshRoughness, float terrainHeightM,
	float terrainNormalX, float terrainNormalY, float terrainNormalZ, float terrainAlbedoR,
	float terrainAlbedoG, float terrainAlbedoB, float terrainRoughness, float terrainWetness01,
	float terrainSnowDepthM, float skirtBlendHeightM, uint32_t flags = kSkirtInFlagAll ) ORRA_OW_NOEXCEPT {
	TerrainMeshSkirtInput in{};
	in.worldPosX = worldPosX;
	in.worldPosY = worldPosY;
	in.worldPosZ = worldPosZ;
	in.terrainHeightM = terrainHeightM;
	in.packedMeshNormalOct = packOctNormal16( meshNormalX, meshNormalY, meshNormalZ );
	in.packedTerrainNormalOct = packOctNormal16( terrainNormalX, terrainNormalY, terrainNormalZ );
	in.meshAlbedoR16 = packSkirtUnorm16( meshAlbedoR );
	in.meshAlbedoG16 = packSkirtUnorm16( meshAlbedoG );
	in.meshAlbedoB16 = packSkirtUnorm16( meshAlbedoB );
	in.meshRoughness16 = packSkirtUnorm16( meshRoughness );
	in.terrainAlbedoR16 = packSkirtUnorm16( terrainAlbedoR );
	in.terrainAlbedoG16 = packSkirtUnorm16( terrainAlbedoG );
	in.terrainAlbedoB16 = packSkirtUnorm16( terrainAlbedoB );
	in.terrainRoughness16 = packSkirtUnorm16( terrainRoughness );
	in.terrainWetness16 = packSkirtUnorm16( terrainWetness01 );
	in.terrainSnowDepthQ12 = packSkirtHeightQ12( terrainSnowDepthM );
	in.skirtBlendHeightQ12 = packSkirtHeightQ12( skirtBlendHeightM );
	in.flags = uint16_t( flags & 0xFFFFu );
	return in;
}

// ============================================================================
// 1. Ordered Non-Destructive Landscape Layer & Stamp Stack Evaluator
// ============================================================================

// Evaluates compact-support stamp shape profile and [0..1] blend mask at (wx, wy).
// Strictly equals 0.0 outside the stamp's declared AABB (radius + falloff [+ strip half-length]).
inline void evalStampShapeProfile( float wx, float wy, LandscapeStampGpu s, ORRA_OW_THREAD float& outProfile,
								   ORRA_OW_THREAD float& outMask ) ORRA_OW_NOEXCEPT {
	const float dx = wx - s.worldCenterX;
	const float dy = wy - s.worldCenterY;
	const float ca = landscape_detail::owCos( -s.rotationRad );
	const float sa = landscape_detail::owSin( -s.rotationRad );
	const float lx = dx * ca - dy * sa;
	const float ly = dx * sa + dy * ca;

	const float rad = landscape_detail::owMax( s.radiusM, 1.0e-4f );
	const float falloff = landscape_detail::owMax( s.falloffWidthM, 1.0e-4f );
	const float outerR = rad + falloff;

	outProfile = 0.0f;
	outMask = 0.0f;

	if ( s.shapeKind == kShapeSplineStrip ) {
		const float halfLen = landscape_detail::owMax( s.shapeParam, 0.0f );
		const float cx = landscape_detail::owClamp( lx, -halfLen, halfLen );
		const float ex = lx - cx;
		const float dist = landscape_detail::owSqrt( ex * ex + ly * ly );
		if ( dist >= outerR ) {
			return;
		}
		const float mask = ( dist <= rad ) ? 1.0f : ( 1.0f - landscape_detail::owSmoothstep( rad, outerR, dist ) );
		outMask = mask;
		outProfile = mask;
	} else {
		const float r = landscape_detail::owSqrt( lx * lx + ly * ly );
		if ( r >= outerR ) {
			return;
		}
		if ( s.shapeKind == kShapeGaussian ) {
			const float u = r / rad;
			const float gauss = landscape_detail::owExp( -2.0f * u * u );
			const float edge = 1.0f - landscape_detail::owSmoothstep( rad, outerR, r );
			outMask = gauss * edge;
			outProfile = outMask;
		} else if ( s.shapeKind == kShapeMesaTerrace ) {
			if ( r <= rad ) {
				outMask = 1.0f;
				outProfile = 1.0f;
			} else {
				const float t = 1.0f - landscape_detail::owSaturate( ( r - rad ) / falloff );
				const float steps = ( s.shapeParam >= 1.0f ) ? landscape_detail::owFloor( s.shapeParam + 0.5f ) : 1.0f;
				const float st = t * steps;
				const float stepBase = landscape_detail::owFloor( st );
				const float stepFrac = landscape_detail::owSmoothstep( 0.15f, 0.85f, st - stepBase );
				outProfile = landscape_detail::owSaturate( ( stepBase + stepFrac ) / steps );
				outMask = landscape_detail::owSmoothstep( 0.0f, 1.0f, t );
			}
		} else if ( s.shapeKind == kShapeCliffEscarpment ) {
			const float radEnv = 1.0f - landscape_detail::owSmoothstep( rad, outerR, r );
			const float steep = ( s.shapeParam > 0.1f ) ? s.shapeParam : 4.0f;
			const float halfBand = rad / steep;
			const float shelf = landscape_detail::owSmoothstep( -halfBand, halfBand, lx );
			outMask = radEnv;
			outProfile = shelf * radEnv;
		} else {
			// kShapeCraterRim: bowl center (+1 -> digs down when heightDeltaM < 0) +
			// opposite-sign ejecta rim around r in [0.75 * rad, rad + falloff].
			const float rimRatio = landscape_detail::owClamp( ( s.shapeParam > 0.0f ) ? s.shapeParam : 0.30f, 0.0f, 1.0f );
			float bowl = 0.0f;
			if ( r < rad ) {
				const float u = r / rad;
				bowl = 1.0f - u * u;
			}
			const float rimStart = 0.75f * rad;
			float rimBell = 0.0f;
			if ( r > rimStart && r < outerR ) {
				const float tRim = ( r - rimStart ) / landscape_detail::owMax( outerR - rimStart, 1.0e-4f );
				const float sBell = landscape_detail::owSin( kOpenWorldPi * tRim );
				rimBell = sBell * sBell;
			}
			outProfile = bowl - rimRatio * rimBell;
			const float outerEdge = 1.0f - landscape_detail::owSmoothstep( rad + 0.85f * falloff, outerR, r );
			outMask = landscape_detail::owSaturate( ( bowl + rimBell ) * outerEdge );
		}
	}

	if ( ( s.flags & kStampFlagInvertProfile ) != 0u ) {
		outProfile = -outProfile;
	}
}

// Evaluates geological base macro height (metres, Z-up).
ORRA_OW_NODISCARD inline float evalBaseMacroHeightDeltaM( float wx, float wy,
														  LandscapeBakeUniforms u ) ORRA_OW_NOEXCEPT {
	if ( ( u.flags & kBakeFlagEnableBaseMacro ) == 0u || u.baseNoiseAmpM <= 0.0f ) {
		return 0.0f;
	}
	return u.baseNoiseAmpM * landscape_detail::owFbm2D( wx * u.baseNoiseFreq, wy * u.baseNoiseFreq, u.deterministicSeed );
}

// Evaluates procedural erosion gully delta (metres, Z-up).
ORRA_OW_NODISCARD inline float evalProceduralErosionDeltaM( float wx, float wy,
															LandscapeBakeUniforms u ) ORRA_OW_NOEXCEPT {
	if ( ( u.flags & kBakeFlagEnableErosion ) == 0u || u.erosionAmpM <= 0.0f ) {
		return 0.0f;
	}
	const float ridge = landscape_detail::owRidgedGully2D( wx * u.erosionFreq, wy * u.erosionFreq, u.deterministicSeed );
	return -u.erosionAmpM * ridge;
}

// Deterministic height-lerp material transition weight across stamp edges so material boundaries
// follow micro-relief organically instead of snapping along a hard alpha == 0.5 contour.
ORRA_OW_NODISCARD inline float evalStampMaterialHeightLerpWeight( float wx, float wy, float alpha,
																  uint32_t seed ) ORRA_OW_NOEXCEPT {
	const float a = landscape_detail::owSaturate( alpha );
	if ( a <= 1.0e-5f ) {
		return 0.0f;
	}
	if ( a >= 1.0f - 1.0e-5f ) {
		return 1.0f;
	}
	const float microH = landscape_detail::owValueNoise2D( wx * 0.65f, wy * 0.65f, seed ^ 0xA511E9B3u );
	const float bell = 4.0f * a * ( 1.0f - a );
	const float biased = a + ( microH - 0.5f ) * 0.42f * bell;
	return landscape_detail::owSmoothstep( 0.25f, 0.75f, biased );
}

// Evaluates complete non-destructive layer stack (Macro -> Erosion -> Stamps -> SplineFlatten)
// at world XY (metres). Returns final height (m), SDF carve depth (m), material ID, and flags.
inline void evalLandscapeStackPoint( float wx, float wy, LandscapeBakeUniforms u,
									 ORRA_OW_DEV_PTR LandscapeLayerGpu* layers,
									 ORRA_OW_DEV_PTR LandscapeStampGpu* stamps,
									 ORRA_OW_THREAD float& outHeightM, ORRA_OW_THREAD float& outSdfCarveM,
									 ORRA_OW_THREAD uint32_t& outMaterialId,
									 ORRA_OW_THREAD uint32_t& outFlags ) ORRA_OW_NOEXCEPT {
	float h = u.baseElevationM;
	float sdfCarve = 0.0f;
	uint32_t matId = 0u;
	uint32_t flags = kTexelFlagNone;

	if ( ( u.flags & kBakeFlagEnabled ) == 0u ) {
		outHeightM = h;
		outSdfCarveM = 0.0f;
		outMaterialId = 0u;
		outFlags = kTexelFlagNone;
		return;
	}

	// If no explicit layer records exist, fall back cleanly to macro + erosion + active stamps.
	if ( u.layerCount == 0u ) {
		h += evalBaseMacroHeightDeltaM( wx, wy, u );
		h += evalProceduralErosionDeltaM( wx, wy, u );
		if ( ( u.flags & kBakeFlagEnableStamps ) != 0u ) {
			for ( uint32_t si = 0u; si < u.stampCount; ++si ) {
				const LandscapeStampGpu s = stamps[si];
				if ( s.enabled == 0u || s.weight01 <= 0.0f ) {
					continue;
				}
				float profile = 0.0f;
				float mask = 0.0f;
				evalStampShapeProfile( wx, wy, s, profile, mask );
				if ( mask <= 0.0f && landscape_detail::owAbs( profile ) <= 0.0f ) {
					continue;
				}
				const float w = landscape_detail::owSaturate( s.weight01 );
				const float alpha = landscape_detail::owSaturate( w * mask );
				if ( s.blendOp == kBlendAdd ) {
					h += s.heightDeltaM * profile * w;
				} else if ( s.blendOp == kBlendMax ) {
					const float cand = u.baseElevationM + s.heightDeltaM * profile;
					h = landscape_detail::owLerp( h, landscape_detail::owMax( h, cand ), alpha );
				} else if ( s.blendOp == kBlendMin ) {
					const float cand = u.baseElevationM + s.heightDeltaM * profile;
					h = landscape_detail::owLerp( h, landscape_detail::owMin( h, cand ), alpha );
				} else if ( s.blendOp == kBlendAlpha ) {
					const float target = u.baseElevationM + s.heightDeltaM * profile;
					h = landscape_detail::owLerp( h, target, alpha );
				} else if ( s.blendOp == kBlendFlatten ) {
					h = landscape_detail::owLerp( h, s.heightDeltaM, alpha );
					if ( alpha >= 0.5f ) {
						flags |= kTexelFlagFlattened;
					}
				} else if ( s.blendOp == kBlendCarveSdf ) {
					const float carve = landscape_detail::owMax( 0.0f, s.sdfCarveDepthM ) * alpha;
					sdfCarve += carve;
					if ( s.heightDeltaM != 0.0f ) {
						h += s.heightDeltaM * profile * w;
					}
					if ( carve > 1.0e-4f ) {
						flags |= kTexelFlagSdfCarved;
					}
				} else if ( s.blendOp == kBlendMaterialOverride ) {
					const float matBlendW = evalStampMaterialHeightLerpWeight( wx, wy, alpha, u.deterministicSeed );
					if ( matBlendW >= 0.5f ) {
						matId = s.materialId;
						flags |= kTexelFlagMaterialOverridden;
					}
				}
				if ( ( s.flags & kStampFlagOverrideMaterial ) != 0u ) {
					const float matBlendW = evalStampMaterialHeightLerpWeight( wx, wy, alpha, u.deterministicSeed );
					if ( matBlendW >= 0.5f ) {
						matId = s.materialId;
						flags |= kTexelFlagMaterialOverridden;
					}
				}
				if ( ( s.flags & kStampFlagCarveSdf ) != 0u && s.blendOp != kBlendCarveSdf ) {
					const float carve = landscape_detail::owMax( 0.0f, s.sdfCarveDepthM ) * alpha;
					sdfCarve += carve;
					if ( carve > 1.0e-4f ) {
						flags |= kTexelFlagSdfCarved;
					}
				}
			}
		}
		outHeightM = h;
		outSdfCarveM = sdfCarve;
		outMaterialId = matId;
		outFlags = flags;
		return;
	}

	// Ordered non-destructive layer evaluation: layers[] is pre-sorted by orderIndex.
	for ( uint32_t li = 0u; li < u.layerCount; ++li ) {
		const LandscapeLayerGpu layer = layers[li];
		if ( layer.enabled == 0u || layer.opacity01 <= 0.0f ) {
			continue;
		}
		const float layerOpacity = landscape_detail::owSaturate( layer.opacity01 );
		const float layerScale = layer.heightScale;

		if ( layer.layerKind == kLayerMacro ) {
			h += evalBaseMacroHeightDeltaM( wx, wy, u ) * layerScale * layerOpacity;
			continue;
		}
		if ( layer.layerKind == kLayerErosion ) {
			h += evalProceduralErosionDeltaM( wx, wy, u ) * layerScale * layerOpacity;
			continue;
		}
		if ( ( u.flags & kBakeFlagEnableStamps ) == 0u ) {
			continue;
		}

		for ( uint32_t si = 0u; si < u.stampCount; ++si ) {
			const LandscapeStampGpu s = stamps[si];
			if ( s.layerIndex != layer.layerId || s.enabled == 0u || s.weight01 <= 0.0f ) {
				continue;
			}
			float profile = 0.0f;
			float mask = 0.0f;
			evalStampShapeProfile( wx, wy, s, profile, mask );
			if ( mask <= 0.0f && landscape_detail::owAbs( profile ) <= 0.0f ) {
				continue;
			}

			const float w = landscape_detail::owSaturate( s.weight01 * layerOpacity );
			const float alpha = landscape_detail::owSaturate( w * mask );

			if ( s.blendOp == kBlendAdd ) {
				h += s.heightDeltaM * profile * w * layerScale;
			} else if ( s.blendOp == kBlendMax ) {
				const float cand = u.baseElevationM + s.heightDeltaM * profile * layerScale;
				h = landscape_detail::owLerp( h, landscape_detail::owMax( h, cand ), alpha );
			} else if ( s.blendOp == kBlendMin ) {
				const float cand = u.baseElevationM + s.heightDeltaM * profile * layerScale;
				h = landscape_detail::owLerp( h, landscape_detail::owMin( h, cand ), alpha );
			} else if ( s.blendOp == kBlendAlpha ) {
				const float target = u.baseElevationM + s.heightDeltaM * profile * layerScale;
				h = landscape_detail::owLerp( h, target, alpha );
			} else if ( s.blendOp == kBlendFlatten ) {
				const float target = s.heightDeltaM * layerScale;
				h = landscape_detail::owLerp( h, target, alpha );
				if ( alpha >= 0.5f ) {
					flags |= kTexelFlagFlattened;
				}
			} else if ( s.blendOp == kBlendCarveSdf ) {
				const float carve = landscape_detail::owMax( 0.0f, s.sdfCarveDepthM ) * alpha * landscape_detail::owAbs( layerScale );
				sdfCarve += carve;
				if ( s.heightDeltaM != 0.0f ) {
					h += s.heightDeltaM * profile * w * layerScale;
				}
				if ( carve > 1.0e-4f ) {
					flags |= kTexelFlagSdfCarved;
				}
			} else if ( s.blendOp == kBlendMaterialOverride ) {
				const float matBlendW = evalStampMaterialHeightLerpWeight( wx, wy, alpha, u.deterministicSeed );
				if ( matBlendW >= 0.5f ) {
					matId = s.materialId;
					flags |= kTexelFlagMaterialOverridden;
				}
			}

			if ( ( s.flags & kStampFlagOverrideMaterial ) != 0u ) {
				const float matBlendW = evalStampMaterialHeightLerpWeight( wx, wy, alpha, u.deterministicSeed );
				if ( matBlendW >= 0.5f ) {
					matId = s.materialId;
					flags |= kTexelFlagMaterialOverridden;
				}
			}
			if ( ( s.flags & kStampFlagCarveSdf ) != 0u && s.blendOp != kBlendCarveSdf ) {
				const float carve = landscape_detail::owMax( 0.0f, s.sdfCarveDepthM ) * alpha * landscape_detail::owAbs( layerScale );
				sdfCarve += carve;
				if ( carve > 1.0e-4f ) {
					flags |= kTexelFlagSdfCarved;
				}
			}
		}
	}

	outHeightM = h;
	outSdfCarveM = sdfCarve;
	outMaterialId = matId;
	outFlags = flags;
}

// Evaluates 3D narrow-band SDF at arbitrary world point (wx, wy, wz) in metres.
// Sign convention matches VolumetricTerrainSdf.h: < 0 = SOLID, > 0 = AIR.
ORRA_OW_NODISCARD inline float evalLandscapeSdf3DM( float wx, float wy, float wz, LandscapeBakeUniforms u,
													ORRA_OW_DEV_PTR LandscapeLayerGpu* layers,
													ORRA_OW_DEV_PTR LandscapeStampGpu* stamps ) ORRA_OW_NOEXCEPT {
	float h = 0.0f;
	float carve = 0.0f;
	uint32_t matId = 0u;
	uint32_t flags = 0u;
	evalLandscapeStackPoint( wx, wy, u, layers, stamps, h, carve, matId, flags );
	const float nb = landscape_detail::owMax( u.sdfNarrowBandM, 0.05f );
	return landscape_detail::owClamp( ( wz - h ) + carve, -nb, nb );
}

// Evaluates one regional tile texel: height, narrow-band SDF (at h + sdfIsoZOffsetM),
// central-difference Z-up normal, slope, and material ID.
ORRA_OW_NODISCARD inline BakedTileTexelGpu bakeLandscapeTileTexel(
	float wx, float wy, float cellStepM, LandscapeBakeUniforms u, ORRA_OW_DEV_PTR LandscapeLayerGpu* layers,
	ORRA_OW_DEV_PTR LandscapeStampGpu* stamps ) ORRA_OW_NOEXCEPT {
	float hC = 0.0f;
	float carveC = 0.0f;
	uint32_t matC = 0u;
	uint32_t flagsC = 0u;
	evalLandscapeStackPoint( wx, wy, u, layers, stamps, hC, carveC, matC, flagsC );

	const float eps = landscape_detail::owMax( 0.05f, cellStepM * 0.5f );
	const float inv2Eps = 0.5f / eps;

	float hL = 0.0f, hR = 0.0f, hD = 0.0f, hU = 0.0f;
	float tmpCarve = 0.0f;
	uint32_t tmpMat = 0u;
	uint32_t tmpFlags = 0u;
	evalLandscapeStackPoint( wx - eps, wy, u, layers, stamps, hL, tmpCarve, tmpMat, tmpFlags );
	evalLandscapeStackPoint( wx + eps, wy, u, layers, stamps, hR, tmpCarve, tmpMat, tmpFlags );
	evalLandscapeStackPoint( wx, wy - eps, u, layers, stamps, hD, tmpCarve, tmpMat, tmpFlags );
	evalLandscapeStackPoint( wx, wy + eps, u, layers, stamps, hU, tmpCarve, tmpMat, tmpFlags );

	const landscape_detail::Vec3F n =
		landscape_detail::owNormalize3( landscape_detail::Vec3F{ -( hR - hL ) * inv2Eps, -( hU - hD ) * inv2Eps, 1.0f } );

	const float nb = landscape_detail::owMax( u.sdfNarrowBandM, 0.05f );
	const float sdfVal = landscape_detail::owClamp( u.sdfIsoZOffsetM + carveC, -nb, nb );

	BakedTileTexelGpu out{};
	out.heightM = hC;
	out.sdfNarrowBandM = sdfVal;
	out.normalX = n.x;
	out.normalY = n.y;
	out.normalZ = n.z;
	out.slope01 = 1.0f - landscape_detail::owSaturate( n.z );
	out.materialId = matC;
	out.flags = flagsC;
	return out;
}

// ============================================================================
// 2. Hierarchical SVT World Decal Compositor (Zero Extra Draw-Call Cost)
// ============================================================================

// Evaluates local [0..1] procedural decal shape mask for normalized OBB coords (ux, uy) in [-1, 1].
ORRA_OW_NODISCARD inline float evalWorldDecalShapeMask( float ux, float uy, float wx, float wy,
														uint32_t decalKind, uint32_t seed ) ORRA_OW_NOEXCEPT {
	const float ax = landscape_detail::owAbs( ux );
	const float ay = landscape_detail::owAbs( uy );
	if ( ax >= 1.0f || ay >= 1.0f ) {
		return 0.0f;
	}
	if ( decalKind == kDecalRoadMarking ) {
		const float ex = 1.0f - landscape_detail::owSmoothstep( 0.85f, 1.0f, ax );
		const float ey = 1.0f - landscape_detail::owSmoothstep( 0.80f, 1.0f, ay );
		return ex * ey;
	}
	if ( decalKind == kDecalTireRut ) {
		const float ex = 1.0f - landscape_detail::owSmoothstep( 0.85f, 1.0f, ax );
		const float groove = 1.0f - landscape_detail::owSmoothstep( 0.55f, 1.0f, ay );
		return ex * groove;
	}
	const float r = landscape_detail::owSqrt( ux * ux + uy * uy );
	if ( r >= 1.0f ) {
		return 0.0f;
	}
	if ( decalKind == kDecalBlastScorch ) {
		const float core = 1.0f - landscape_detail::owSmoothstep( 0.35f, 1.0f, r );
		return core;
	}
	if ( decalKind == kDecalMossColony ) {
		const float noise = landscape_detail::owValueNoise2D( wx * 0.85f, wy * 0.85f, seed ^ 0x517CC1B7u );
		const float edge = 1.0f - landscape_detail::owSmoothstep( 0.35f, 1.0f, r + ( noise - 0.5f ) * 0.25f * r );
		return landscape_detail::owSaturate( edge );
	}
	if ( decalKind == kDecalMudSplatter ) {
		const float noise = landscape_detail::owValueNoise2D( wx * 1.15f, wy * 1.15f, seed ^ 0x9E3779B9u );
		const float edge = 1.0f - landscape_detail::owSmoothstep( 0.40f, 1.0f, r + ( noise - 0.5f ) * 0.20f * r );
		return landscape_detail::owSaturate( edge );
	}
	// kDecalSnowDrift
	return 1.0f - landscape_detail::owSmoothstep( 0.30f, 1.0f, r );
}

// Composites priority-sorted SVT world decals directly into one SVT tile texel.
// Precondition: decals[0..u.decalCount-1] sorted in ascending priority order.
ORRA_OW_NODISCARD inline SvtDecalTileTexelGpu evalSvtWorldDecalsAtTexel(
	float wx, float wy, BakedTileTexelGpu baked, LandscapeBakeUniforms u,
	ORRA_OW_DEV_PTR WorldSvtDecalGpu* decals ) ORRA_OW_NOEXCEPT {
	landscape_detail::Vec3F albedo{ 0.2f, 0.25f, 0.14f };
	float roughness = 0.84f;
	float wetness = 0.08f;
	float snowDepthM = 0.0f;
	landscape_detail::evalTerrainMaterialBasePbr( baked.materialId, baked.slope01, albedo, roughness, wetness,
										   snowDepthM );

	float remainTrans = 1.0f;
	uint32_t topKind = 0u;
	uint32_t appliedCount = 0u;

	if ( ( u.flags & kBakeFlagEnabled ) != 0u && ( u.flags & kBakeFlagEnableDecals ) != 0u ) {
		const bool isPersistentBake = ( u.flags & kBakeFlagPersistentTileBake ) != 0u;
		const float cdx = wx - u.cameraPosX;
		const float cdy = wy - u.cameraPosY;
		const float cdz = baked.heightM - u.cameraPosZ;
		const float camDistM = landscape_detail::owSqrt( cdx * cdx + cdy * cdy + cdz * cdz );

		for ( uint32_t i = 0u; i < u.decalCount; ++i ) {
			const WorldSvtDecalGpu d = decals[i];
			if ( d.enabled == 0u || d.opacity01 <= 0.0f ) {
				continue;
			}
			float distFade = 1.0f;
			// Do not bake ephemeral camera-distance fades into persistent cached SVT tiles!
			if ( !isPersistentBake ) {
				if ( d.fadeEndDistM > d.fadeStartDistM ) {
					const float fadeSpan = landscape_detail::owMax( d.fadeEndDistM - d.fadeStartDistM, 1.0e-4f );
					const float tFade = landscape_detail::owSaturate( ( camDistM - d.fadeStartDistM ) / fadeSpan );
					distFade = 1.0f - tFade * tFade * ( 3.0f - 2.0f * tFade );
				} else if ( d.fadeEndDistM > 0.0f ) {
					const float fadeStartSafe = landscape_detail::owMax( d.fadeEndDistM - 1.0e-4f, 0.0f );
					const float fadeSpan = landscape_detail::owMax( d.fadeEndDistM - fadeStartSafe, 1.0e-4f );
					const float tFade = landscape_detail::owSaturate( ( camDistM - fadeStartSafe ) / fadeSpan );
					distFade = 1.0f - tFade * tFade * ( 3.0f - 2.0f * tFade );
				}
			}
			if ( distFade <= 0.0f ) {
				continue;
			}

			const float dx = wx - d.worldPosX;
			const float dy = wy - d.worldPosY;
			const float ca = landscape_detail::owCos( -d.rotationRad );
			const float sa = landscape_detail::owSin( -d.rotationRad );
			const float lx = dx * ca - dy * sa;
			const float ly = dx * sa + dy * ca;
			const float hx = landscape_detail::owMax( d.halfExtentX, 1.0e-4f );
			const float hy = landscape_detail::owMax( d.halfExtentY, 1.0e-4f );
			const float ux = lx / hx;
			const float uy = ly / hy;
			if ( landscape_detail::owAbs( ux ) >= 1.0f || landscape_detail::owAbs( uy ) >= 1.0f ) {
				continue;
			}

			const float shapeMask = evalWorldDecalShapeMask( ux, uy, wx, wy, d.decalKind, u.deterministicSeed );
			const float alpha = landscape_detail::owSaturate( shapeMask * distFade * landscape_detail::owSaturate( d.opacity01 ) );
			if ( alpha <= 1.0e-6f ) {
				continue;
			}

			albedo.x = landscape_detail::owLerp( albedo.x, d.albedoR, alpha );
			albedo.y = landscape_detail::owLerp( albedo.y, d.albedoG, alpha );
			albedo.z = landscape_detail::owLerp( albedo.z, d.albedoB, alpha );
			roughness = landscape_detail::owLerp( roughness, landscape_detail::owClamp( d.roughness, 0.04f, 1.0f ), alpha );
			wetness = landscape_detail::owLerp( wetness, landscape_detail::owSaturate( d.wetness01 ), alpha );
			if ( d.decalKind == kDecalSnowDrift ) {
				const float driftAdd = alpha * landscape_detail::owMax( u.decalSnowDriftBaseDepthM, 0.0f );
				snowDepthM = landscape_detail::owMax( snowDepthM, driftAdd );
			}
			remainTrans *= ( 1.0f - alpha );
			topKind = d.decalKind;
			++appliedCount;
		}
	}

	SvtDecalTileTexelGpu out{};
	out.albedoR = albedo.x;
	out.albedoG = albedo.y;
	out.albedoB = albedo.z;
	out.roughness = roughness;
	out.wetness01 = wetness;
	out.snowDepthM = snowDepthM;
	out.totalDecalWeight01 = landscape_detail::owSaturate( 1.0f - remainTrans );
	out.decalMeta = ( topKind & 0xFFu ) | ( ( appliedCount > 0u ) ? ( 1u << 8u ) : 0u ) |
					( ( appliedCount & 0xFFFFu ) << 16u );
	return out;
}

// ============================================================================
// 3. Decima Seamless Mesh-to-Terrain Contact Skirt Blender
// ============================================================================

// Reoriented Normal Mapping (Barré-Brisebois & Hill): reorients detail normal nDetail
// onto base surface normal nBase (Z-up right-handed frame).
ORRA_OW_NODISCARD inline landscape_detail::Vec3F reorientNormalZUp( landscape_detail::Vec3F nBase,
															 landscape_detail::Vec3F nDetail ) ORRA_OW_NOEXCEPT {
	const landscape_detail::Vec3F b = landscape_detail::owNormalize3( nBase );
	const landscape_detail::Vec3F d = landscape_detail::owNormalize3( nDetail );
	if ( b.z < -0.995f ) {
		return landscape_detail::owNormalize3( landscape_detail::Vec3F{ -d.x, -d.y, -d.z } );
	}
	const landscape_detail::Vec3F t{ b.x, b.y, b.z + 1.0f };
	const landscape_detail::Vec3F u{ -d.x, -d.y, d.z };
	const float scale = landscape_detail::owDot3( t, u ) / landscape_detail::owMax( t.z, 1.0e-4f );
	return landscape_detail::owNormalize3( landscape_detail::Vec3F{ t.x * scale - u.x, t.y * scale - u.y, t.z * scale - u.z } );
}

// Evaluates smooth height-modulated heightLerp + stochastic noise break-up +
// RNM/normalized normal blend + capillary wetness + drifted snow-lip at the contact seam.
ORRA_OW_NODISCARD inline TerrainMeshSkirtOutput evalTerrainMeshSkirtBlend(
	TerrainMeshSkirtInput in, LandscapeBakeUniforms u ) ORRA_OW_NOEXCEPT {
	const landscape_detail::Vec3F meshN = unpackOctNormal16( in.packedMeshNormalOct );
	const landscape_detail::Vec3F terrN = unpackOctNormal16( in.packedTerrainNormalOct );
	const landscape_detail::Vec3F meshAlb{ unpackSkirtUnorm16( in.meshAlbedoR16 ),
									unpackSkirtUnorm16( in.meshAlbedoG16 ),
									unpackSkirtUnorm16( in.meshAlbedoB16 ) };
	const float meshRough = unpackSkirtUnorm16( in.meshRoughness16 );
	const landscape_detail::Vec3F terrAlb{ unpackSkirtUnorm16( in.terrainAlbedoR16 ),
									unpackSkirtUnorm16( in.terrainAlbedoG16 ),
									unpackSkirtUnorm16( in.terrainAlbedoB16 ) };
	const float terrRough = unpackSkirtUnorm16( in.terrainRoughness16 );
	const float terrWet = unpackSkirtUnorm16( in.terrainWetness16 );
	const float terrSnowM = unpackSkirtHeightQ12( in.terrainSnowDepthQ12 );
	const float inputBlendH = unpackSkirtHeightQ12( in.skirtBlendHeightQ12 );

	if ( ( u.flags & kBakeFlagEnabled ) == 0u ) {
		TerrainMeshSkirtOutput passthrough{};
		passthrough.blendedAlbedoR = meshAlb.x;
		passthrough.blendedAlbedoG = meshAlb.y;
		passthrough.blendedAlbedoB = meshAlb.z;
		passthrough.blendedNormalX = meshN.x;
		passthrough.blendedNormalY = meshN.y;
		passthrough.blendedNormalZ = meshN.z;
		passthrough.blendedRoughness = meshRough;
		passthrough.blendedWetness01 = 0.0f;
		passthrough.snowLipThicknessM = 0.0f;
		passthrough.blendFactor01 = 0.0f;
		passthrough.noiseBreakup01 = 0.5f;
		passthrough.flags = kSkirtOutFlagFullyMesh;
		return passthrough;
	}

	const float blendH = landscape_detail::owMax( ( inputBlendH > 1.0e-4f ) ? inputBlendH : u.skirtDefaultBlendHeightM, 1.0e-4f );
	const float heightAboveM = in.worldPosZ - in.terrainHeightM;
	const float tHeight = landscape_detail::owSaturate( heightAboveM / blendH );

	// World-space stochastic noise break-up (vanishes at tHeight == 0 and tHeight == 1
	// so h == 0 matches terrain seamlessly and h >= blendH preserves mesh 100%).
	const bool useNoise = ( ( in.flags & kSkirtInFlagEnableNoiseBreakup ) != 0u ) &&
						  ( ( u.flags & kBakeFlagEnableNoiseBreakup ) != 0u );
	const float noiseFreq = landscape_detail::owMax( u.skirtNoiseBreakupFreq, 1.0e-3f );
	const float noise01 = useNoise ? landscape_detail::owValueNoise2D( in.worldPosX * noiseFreq + in.worldPosZ * 0.5f,
																in.worldPosY * noiseFreq - in.worldPosZ * 0.5f,
																u.deterministicSeed ^ 0xA5A5A5A5u )
								   : 0.5f;
	const float interiorEnv = 4.0f * tHeight * ( 1.0f - tHeight );
	const float breakupAmp = useNoise ? landscape_detail::owSaturate( u.skirtNoiseBreakupAmp ) : 0.0f;
	const float tPerturbed =
		landscape_detail::owSaturate( tHeight + ( noise01 - 0.5f ) * 2.0f * breakupAmp * interiorEnv );
	const float blendFactor = 1.0f - landscape_detail::owSmoothstep( 0.0f, 1.0f, tPerturbed );

	// Normal blending: Reoriented Normal Mapping in mid-skirt, exact terrain normal at h == 0,
	// exact mesh normal at h >= blendH.
	const float normalBlend = landscape_detail::owPowSafe( blendFactor, landscape_detail::owMax( u.skirtNormalFalloffExp, 0.1f ) );
	const landscape_detail::Vec3F nLinear = landscape_detail::owNormalize3(
		landscape_detail::Vec3F{ landscape_detail::owLerp( meshN.x, terrN.x, normalBlend ),
						  landscape_detail::owLerp( meshN.y, terrN.y, normalBlend ),
						  landscape_detail::owLerp( meshN.z, terrN.z, normalBlend ) } );
	const landscape_detail::Vec3F nRnm = reorientNormalZUp( terrN, meshN );
	const float rnmMidWeight = 2.0f * normalBlend * ( 1.0f - normalBlend );
	const landscape_detail::Vec3F blendedN = landscape_detail::owNormalize3(
		landscape_detail::Vec3F{ landscape_detail::owLerp( nLinear.x, nRnm.x, rnmMidWeight ),
						  landscape_detail::owLerp( nLinear.y, nRnm.y, rnmMidWeight ),
						  landscape_detail::owLerp( nLinear.z, nRnm.z, rnmMidWeight ) } );

	// Base PBR albedo, roughness, and capillary wetness climb.
	landscape_detail::Vec3F blendedAlb{ landscape_detail::owLerp( meshAlb.x, terrAlb.x, blendFactor ),
								 landscape_detail::owLerp( meshAlb.y, terrAlb.y, blendFactor ),
								 landscape_detail::owLerp( meshAlb.z, terrAlb.z, blendFactor ) };
	float blendedRough = landscape_detail::owLerp( meshRough, terrRough, blendFactor );

	const bool useWetClimb = ( ( in.flags & kSkirtInFlagEnableWetnessClimb ) != 0u );
	const float wetExp = 1.0f / landscape_detail::owMax( u.skirtWetnessTransfer, 0.1f );
	const float wetWeight = useWetClimb ? landscape_detail::owPowSafe( blendFactor, wetExp ) : blendFactor;
	const float blendedWet = landscape_detail::owSaturate( terrWet * wetWeight );

	// Drifted snow-lip right at the mesh-to-terrain contact seam when terrain carries snow.
	const bool useSnowLip = ( ( in.flags & kSkirtInFlagEnableSnowLip ) != 0u ) &&
							( ( u.flags & kBakeFlagEnableSnowLip ) != 0u ) && ( terrSnowM > 1.0e-4f );
	float snowLipM = 0.0f;
	float snowCover = 0.0f;
	if ( useSnowLip ) {
		const float snowGain = landscape_detail::owMax( u.skirtSnowLipGain, 0.0f );
		const float snowReachM = landscape_detail::owMax( blendH, terrSnowM * snowGain );
		const float tSnow = landscape_detail::owSaturate( heightAboveM / landscape_detail::owMax( snowReachM, 1.0e-4f ) );
		const float snowProfile = 1.0f - landscape_detail::owSmoothstep( 0.0f, 1.0f, tSnow );
		const float upSupport = landscape_detail::owClamp( 0.35f + 0.65f * landscape_detail::owMax( blendedN.z, 0.0f ), 0.0f, 1.0f );
		snowLipM = terrSnowM * snowGain * snowProfile * upSupport;

		// Blend snow drift coloration onto the lower rock skirt while keeping h == 0 exact to terrainAlbedo.
		snowCover = landscape_detail::owSmoothstep( 0.005f, 0.06f, snowLipM ) * ( 1.0f - blendFactor );
		if ( snowCover > 0.0f ) {
			blendedAlb.x = landscape_detail::owLerp( blendedAlb.x, 0.90f, snowCover );
			blendedAlb.y = landscape_detail::owLerp( blendedAlb.y, 0.92f, snowCover );
			blendedAlb.z = landscape_detail::owLerp( blendedAlb.z, 0.96f, snowCover );
			blendedRough = landscape_detail::owLerp( blendedRough, 0.56f, snowCover );
		}
	}

	uint32_t outFlags = kSkirtOutFlagNone;
	if ( blendFactor >= 1.0f - 1.0e-5f ) {
		outFlags |= kSkirtOutFlagFullyTerrain;
	} else if ( blendFactor <= 1.0e-5f && snowCover <= 1.0e-4f ) {
		outFlags |= kSkirtOutFlagFullyMesh;
	} else {
		outFlags |= kSkirtOutFlagBlended;
	}
	if ( snowLipM > 1.0e-4f ) {
		outFlags |= kSkirtOutFlagSnowLipActive;
	}
	if ( blendedWet > 0.05f ) {
		outFlags |= kSkirtOutFlagWetContact;
	}

	TerrainMeshSkirtOutput out{};
	out.blendedAlbedoR = blendedAlb.x;
	out.blendedAlbedoG = blendedAlb.y;
	out.blendedAlbedoB = blendedAlb.z;
	out.blendedNormalX = blendedN.x;
	out.blendedNormalY = blendedN.y;
	out.blendedNormalZ = blendedN.z;
	out.blendedRoughness = blendedRough;
	out.blendedWetness01 = blendedWet;
	out.snowLipThicknessM = snowLipM;
	out.blendFactor01 = blendFactor;
	out.noiseBreakup01 = noise01;
	out.flags = outFlags;
	return out;
}

#undef ORRA_OW_CONST
#undef ORRA_OW_INIT
#undef ORRA_OW_THREAD
#undef ORRA_OW_DEV_PTR
#undef ORRA_OW_NOEXCEPT
#undef ORRA_OW_NODISCARD

} // namespace openworld
} // namespace world
} // namespace engine

#endif // ORRA_ENGINE_WORLD_OPENWORLD_LANDSCAPE_LAYERS_AND_TERRAIN_MESH_BLEND_H_INCLUDED
