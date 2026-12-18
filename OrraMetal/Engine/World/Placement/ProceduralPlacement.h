#pragma once
#ifndef ORRA_PROCEDURAL_PLACEMENT_H_INCLUDED
#define ORRA_PROCEDURAL_PLACEMENT_H_INCLUDED

// ============================================================================
// Decima + Blue-Noise GPU Procedural Placement — Shared CPU / Metal ABI
//
// Two-Phase GPU Runtime Procedural Placement:
//   - Strictly integer world-space cells (cellX, cellY) — NEVER camera space
//   - Deterministic Stafford/PCG hashing + Stratified Owen-Scrambled Sobol /
//     R2 Blue-Noise Quasirandom sampling (zero clumping, zero grid aliasing)
//   - Phase 1: Cell-culled density evaluation into R16Float 2D texture array
//     + lock-free hierarchical parent->child R8Unorm exclusion mask
//     + RGBA8Unorm ecological microclimate mask (canopy shade, runoff moisture,
//       wind shelter lee shadow, root competition)
//   - Phase 2: Layer dithering + blue-noise discretization + inline frustum &
//     reversed-Z Hi-Z culling + SIMD-group compacted GPU AppendBuffer &
//     MTLDrawIndexedPrimitivesIndirectArguments
//   - Targeted double-buffered GPU->CPU inner-ring readback for gameplay,
//     physics collider, and audio emitter ECS entities
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PP_UINT2 uint2
#define ORRA_PP_FLOAT2 float2
#define ORRA_PP_FLOAT3 float3
#define ORRA_PP_FLOAT4 float4
#define ORRA_PP_FLOAT4X4 float4x4
#else
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_PP_UINT2 simd_uint2
#define ORRA_PP_FLOAT2 simd_float2
#define ORRA_PP_FLOAT3 simd_float3
#define ORRA_PP_FLOAT4 simd_float4
#define ORRA_PP_FLOAT4X4 simd_float4x4
#endif

namespace engine {
namespace world {
namespace placement {

enum PlacementLayerFlag : uint32_t {
	kPlacementVisualOnly = 0u,
	kPlacementGameplayInteractive = 1u << 0u,
	kPlacementPhysicsCollider = 1u << 1u,
	kPlacementAudioEmitter = 1u << 2u,
	kPlacementWritesExclusion = 1u << 3u,
	kPlacementReadsExclusion = 1u << 4u,
	kPlacementAlignToSlope = 1u << 5u,
	kPlacementWritesMicroclimate = 1u << 6u,
	kPlacementReadsMicroclimate = 1u << 7u,
	kPlacementReadbackMask = kPlacementGameplayInteractive | kPlacementPhysicsCollider | kPlacementAudioEmitter,
};

enum PlacementConstants : uint32_t {
	kPlacementMaxReadbackDefault = 1024u,
	kPlacementMaxLayers = 16u,
	kPlacementMaxHiZMips = 16u,
};

// ----------------------------------------------------------------------------
// Shared Bit-Exact Deterministic Hashing + Owen-Scrambled Sobol / R2 Blue Noise
// Identical results on CPU and Apple Silicon Metal GPU.
// ----------------------------------------------------------------------------

inline uint32_t pcgHash32( uint32_t v ) {
	uint32_t state = v * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline uint64_t staffordMix64( uint64_t z ) {
	z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
	return z ^ ( z >> 31u );
}

// Precomputed per-(cell, worldSeed) base hash shared across all layers and texels.
inline uint64_t placementCellBaseHash( int32_t cellX, int32_t cellY, uint32_t worldSeed ) {
	const uint64_t h = uint64_t( uint32_t( cellX ) ) | ( uint64_t( uint32_t( cellY ) ) << 32u );
	return staffordMix64( h ^ ( uint64_t( worldSeed ) * 0x9e3779b97f4a7c15ull ) );
}

inline uint64_t placementTexelHashFast( uint64_t cellBaseHash, uint32_t subCellX, uint32_t subCellY,
										uint32_t layerId ) {
	const uint64_t sub =
		uint64_t( subCellX ) | ( uint64_t( subCellY ) << 16u ) | ( uint64_t( layerId ) << 32u );
	return staffordMix64( cellBaseHash ^ sub );
}

// World-space deterministic 64-bit hash & persistent instance stableId.
inline uint64_t placementCellHash( int32_t cellX, int32_t cellY, uint32_t subCellX, uint32_t subCellY,
								   uint32_t layerId, uint32_t worldSeed ) {
	return placementTexelHashFast( placementCellBaseHash( cellX, cellY, worldSeed ), subCellX, subCellY,
								   layerId );
}

inline float hashToUnitFloat( uint32_t bits ) {
	return float( bits >> 8u ) * ( 1.0f / 16777216.0f );
}

inline float placementFrac( float x ) {
#ifdef __METAL_VERSION__
	return x - floor( x );
#else
	return x - std::floor( x );
#endif
}

inline uint32_t reverseBits32( uint32_t x ) {
#ifdef __METAL_VERSION__
	return metal::reverse_bits( x );
#else
	x = ( ( x & 0xaaaaaaaau ) >> 1u ) | ( ( x & 0x55555555u ) << 1u );
	x = ( ( x & 0xccccccccu ) >> 2u ) | ( ( x & 0x33333333u ) << 2u );
	x = ( ( x & 0xf0f0f0f0u ) >> 4u ) | ( ( x & 0x0f0f0f0fu ) << 4u );
	x = ( ( x & 0xff00ff00u ) >> 8u ) | ( ( x & 0x00ff00ffu ) << 8u );
	return ( x >> 16u ) | ( x << 16u );
#endif
}

inline uint32_t spreadBits16( uint32_t x ) {
	x &= 0x0000ffffu;
	x = ( x | ( x << 8u ) ) & 0x00ff00ffu;
	x = ( x | ( x << 4u ) ) & 0x0f0f0f0fu;
	x = ( x | ( x << 2u ) ) & 0x33333333u;
	x = ( x | ( x << 1u ) ) & 0x55555555u;
	return x;
}

inline uint32_t interleaveMorton2D( uint32_t x, uint32_t y ) {
	return spreadBits16( x ) | ( spreadBits16( y ) << 1u );
}

// Laine-Karras hash & nested uniform Owen scrambling (Burley 2020, JCGT).
inline uint32_t laineKarrasHash( uint32_t x, uint32_t seed ) {
	x += seed;
	x ^= x * 0x6c50b47cu;
	x ^= x * 0xb82f1e52u;
	x ^= x * 0xc7afe638u;
	x ^= x * 0x8d22f6e6u;
	return x;
}

inline uint32_t owenScramble( uint32_t x, uint32_t seed ) {
	return reverseBits32( laineKarrasHash( reverseBits32( x ), seed ) );
}

inline uint32_t sobolDim1( uint32_t index ) {
	uint32_t result = 0u;
	uint32_t v = 0x80000000u;
	for ( uint32_t i = index; i != 0u; i >>= 1u ) {
		if ( ( i & 1u ) != 0u ) {
			result ^= v;
		}
		v ^= ( v >> 1u );
	}
	return result;
}

// Hoisted per-(cell, layer) noise seeds — bit-exact with placementBlueNoiseThreshold / Jitter.
struct PlacementCellNoiseSeeds {
	uint32_t seedX;
	uint32_t seedY;
	float threshPhase;
	float phaseX;
	float phaseY;
};

inline PlacementCellNoiseSeeds makePlacementCellNoiseSeeds( int32_t cellX, int32_t cellY, uint32_t layerId,
															uint32_t worldSeed ) {
	const uint64_t cellKey = placementCellHash( cellX, cellY, 0u, 0u, layerId, worldSeed );
	const uint32_t seedX = uint32_t( cellKey );
	const uint32_t seedY = uint32_t( cellKey >> 32u );
	PlacementCellNoiseSeeds s;
	s.seedX = seedX;
	s.seedY = seedY;
	s.threshPhase = hashToUnitFloat( pcgHash32( seedX ^ seedY ) );
	s.phaseX = hashToUnitFloat( pcgHash32( seedX ^ 0x9e3779b9u ) );
	s.phaseY = hashToUnitFloat( pcgHash32( seedY ^ 0x85ebca6bu ) );
	return s;
}

inline float placementBlueNoiseThresholdFast( uint32_t subX, uint32_t subY, PlacementCellNoiseSeeds seeds ) {
	return placementFrac( float( subX ) * 0.754877666f + float( subY ) * 0.569840291f + seeds.threshPhase );
}

inline void placementStratifiedJitterCmFast( uint32_t subX, uint32_t subY, PlacementCellNoiseSeeds seeds,
											 float texelSizeCm, float jitterAmount,
#ifdef __METAL_VERSION__
											 thread float& outDxCm, thread float& outDyCm
#else
											 float& outDxCm, float& outDyCm
#endif
) {
	const uint32_t morton = interleaveMorton2D( subX, subY );
	const uint32_t sIdx = owenScramble( morton, seeds.seedX ^ seeds.seedY );
	const float sobolX = hashToUnitFloat( owenScramble( reverseBits32( sIdx ), seeds.seedX ) );
	const float sobolY = hashToUnitFloat( owenScramble( sobolDim1( sIdx ), seeds.seedY ) );

	const float r2X =
		placementFrac( float( subX ) * 0.754877666f + float( subY ) * 0.569840291f + seeds.phaseX );
	const float r2Y =
		placementFrac( float( subX ) * 0.569840291f + float( subY ) * 0.754877666f + seeds.phaseY );

	const float uX = 0.70f * r2X + 0.30f * sobolX;
	const float uY = 0.70f * r2Y + 0.30f * sobolY;
	outDxCm = ( uX * 2.0f - 1.0f ) * jitterAmount * texelSizeCm;
	outDyCm = ( uY * 2.0f - 1.0f ) * jitterAmount * texelSizeCm;
}

// Blue-noise R2 plastic-constant threshold in [0, 1) for anti-clumping stochastic thinning.
inline float placementBlueNoiseThreshold( int32_t cellX, int32_t cellY, uint32_t subX, uint32_t subY,
										  uint32_t layerId, uint32_t worldSeed ) {
	return placementBlueNoiseThresholdFast( subX, subY,
											makePlacementCellNoiseSeeds( cellX, cellY, layerId, worldSeed ) );
}

// Stratified Owen-Scrambled Sobol + R2 Blue-Noise sub-cell offset in cm.
inline void placementStratifiedJitterCm( int32_t cellX, int32_t cellY, uint32_t subX, uint32_t subY,
										 uint32_t layerId, uint32_t worldSeed, float texelSizeCm,
										 float jitterAmount,
#ifdef __METAL_VERSION__
										 thread float& outDxCm, thread float& outDyCm
#else
										 float& outDxCm, float& outDyCm
#endif
) {
	placementStratifiedJitterCmFast( subX, subY,
									 makePlacementCellNoiseSeeds( cellX, cellY, layerId, worldSeed ),
									 texelSizeCm, jitterAmount, outDxCm, outDyCm );
}

// ----------------------------------------------------------------------------
// Shared GPU / CPU Data Structures
// ----------------------------------------------------------------------------

// Per-layer placement rules, dithering slot, exclusion radius, and ecological affinity.
struct PlacementLayerDesc {
	uint32_t layerId;
	uint32_t flags; // PlacementLayerFlag bitfield
	float cellSizeCm;
	float maxDistanceCm;
	float innerRingRadiusCm;
	float footprintRadiusCm;
	float exclusionRadiusCm;
	float exclusionSoftBandCm;
	float minScale;
	float maxScale;
	float minSlopeCos;
	float maxSlopeCos;
	float minHeightCm;
	float maxHeightCm;
	float biomeChannelWeight[4];
	float minRoadDistCm;
	float baseDensity;
	float noiseFrequency;
	float noiseWeight;
	float jitterAmount;
	float boundsRadiusCm;
	float canopyRadiusCm;	   // canopy shade & wind-shelter casting radius
	float shadeAffinity;	   // [-1..+1]: +1 shade-loving (moss/ferns), -1 sun-loving
	float moistureAffinity;	   // [-1..+1]: +1 moisture-loving, -1 dry-soil preference
	float windLeanStrength;	   // max radians of downwind lean under full wind exposure
	float competitionStrength; // [0..1]: suppression by parent root/ecological competition
	float competitionRadiusCm; // ecological competition radius stamped by parent layer
	uint32_t ditherMask;	   // e.g. 0 (none), 1 (2-way), 3 (4-way sibling dither)
	uint32_t ditherSlot;	   // must satisfy ditherSlot <= ditherMask
	uint32_t variantCount;
	uint32_t indexCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t maxInstances;
	uint32_t instanceOffset;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( PlacementLayerDesc ) == 160, "PlacementLayerDesc ABI must be 160 bytes" );

// Surviving active integer world-space cell emitted by cullPlacementCells.
struct PlacementActiveCell {
	int32_t cellX;
	int32_t cellY;
	uint32_t slotIndex;
	float distToCameraCm;
};
static_assert( sizeof( PlacementActiveCell ) == 16, "PlacementActiveCell ABI must be 16 bytes" );

// Compacted GPU procedural instance for indirect instanced rendering (zero CPU round-trip).
struct ProceduralInstance {
	ORRA_PP_FLOAT3 positionCm;
	float yaw;
	float pitch;
	float roll;
	float scale;
	uint32_t variantId;
	uint32_t layerId;
	uint64_t stableId;
};
static_assert( sizeof( ProceduralInstance ) == 48, "ProceduralInstance ABI must be 48 bytes" );

// Compact GPU->CPU inner-ring readback entry for interactive/physics/audio ECS entities.
struct ProceduralReadbackEntry {
	ORRA_PP_FLOAT3 positionCm;
	float yaw;
	float pitch;
	float roll;
	float scale;
	uint64_t stableId;
	uint32_t layerId;
	uint32_t variantId;
	uint32_t flags;
	int32_t cellX;
	int32_t cellY;
	float footprintRadiusCm;
};
static_assert( sizeof( ProceduralReadbackEntry ) == 64, "ProceduralReadbackEntry ABI must be 64 bytes" );

// Exact 20-byte layout matching MTLDrawIndexedPrimitivesIndirectArguments.
struct PlacementDrawIndexedArgs {
	uint32_t indexCount;
	uint32_t instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( PlacementDrawIndexedArgs ) == 20, "PlacementDrawIndexedArgs must be 20 bytes" );

// Exact 12-byte layout matching MTLDispatchThreadgroupsIndirectArguments.
struct PlacementDispatchIndirectArgs {
	uint32_t threadgroupsPerGridX;
	uint32_t threadgroupsPerGridY;
	uint32_t threadgroupsPerGridZ;
};
static_assert( sizeof( PlacementDispatchIndirectArgs ) == 12,
			   "PlacementDispatchIndirectArgs must be 12 bytes" );

// Per-frame placement uniforms (camera-relative viewProj/planes match GpuVisibility).
struct PlacementFrameUniforms {
	ORRA_PP_FLOAT4X4 viewProj;
	ORRA_PP_FLOAT4 frustumPlanes[6];
	ORRA_PP_FLOAT3 cameraPosCm;
	ORRA_PP_FLOAT3 playerPosCm;
	ORRA_PP_FLOAT2 terrainOriginCm;
	ORRA_PP_FLOAT2 terrainInvExtentCm;
	ORRA_PP_FLOAT2 windDirXY;
	ORRA_PP_UINT2 hiZSize;
	int32_t candidateMinCellX;
	int32_t candidateMinCellY;
	uint32_t candidateGridWidth;
	uint32_t candidateGridHeight;
	float cellSizeCm;
	float maxGlobalDistanceCm;
	float terrainMinZCm;
	float terrainMaxZCm;
	float windStrength;
	float ambientMoisture;
	uint32_t gridRes;
	uint32_t maxActiveCells;
	uint32_t worldSeed;
	uint32_t hiZMipCount;
	uint32_t enableHiZ;
	uint32_t enableFrustumCull;
	uint32_t maxReadback;
	float hiZDepthBias;
	uint32_t layerCount;
	float innerRingKeepRadiusCm; // > 0 keeps 360-deg player inner ring active behind camera
};
static_assert( sizeof( PlacementFrameUniforms ) == 304, "PlacementFrameUniforms ABI must be 304 bytes" );

// GPU atomic counters and telemetry for procedural placement.
struct PlacementCounters {
	uint32_t activeCellCount;
	uint32_t readbackCount;
	uint32_t totalSpawnedCount;
	uint32_t inlineFrustumCulled;
	uint32_t inlineHiZCulled;
	uint32_t exclusionRejected;
	uint32_t microclimateModulated;
	uint32_t simdAtomicBatches;
};
static_assert( sizeof( PlacementCounters ) == 32, "PlacementCounters ABI must be 32 bytes" );

} // namespace placement
} // namespace world
} // namespace engine

#undef ORRA_PP_UINT2
#undef ORRA_PP_FLOAT2
#undef ORRA_PP_FLOAT3
#undef ORRA_PP_FLOAT4
#undef ORRA_PP_FLOAT4X4

#endif // ORRA_PROCEDURAL_PLACEMENT_H_INCLUDED
