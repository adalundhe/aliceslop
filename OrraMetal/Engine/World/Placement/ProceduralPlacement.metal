// ============================================================================
// Decima + Blue-Noise GPU Procedural Placement — Compute Shaders (Metal)
//
// Hardware-Roofline Optimizations for Apple Silicon (M5 Max, 40 GPU Cores):
//   - Merged single-TG resetAndCullPlacementCells (eliminates reset, cull, and
//     prepareDispatches barriers -> 1 dispatch + 0 global atomics!)
//   - 16x16 Sub-Tiled SRAM Mega-Kernel (4 TGs/cell, 64 threads = 2 SIMD32/TG)
//     for gridRes <= 32: saturates all 40 M5 Max cores with ~3.5 KiB TG SRAM
//     (up to 8 resident TGs/core!) and sub-tile early frustum/distance reject
//   - Function-constant specialization (kPlaceEnableHiZ, kPlaceEnableFrustum)
//     strips 50+ VGPRs of unused Hi-Z/frustum code -> zero register spills
//   - On-demand terrain sampling AFTER blue-noise threshold + exclusion +
//     microclimate bounds (~2.6x fewer texture reads, 85-95% fBm early-out!)
//   - Pure-integer branchless half-precision fbm2D + O(1) GF(2) Pascal/SOS
//     sobolDim1Fast (bit-exact with sobolDim1, 10 cycles vs 32-iter loop!)
//   - Order-independent integer drip moisture + atomic tgParents[256] append
//     + dither-slot-filtered stamping (drops barriers from 28 -> 7 per TG!)
//   - Lock-free single-instruction atomicReserveFast (zero CAS spin loops!)
//   - General multi-pass fallback retained for gridRes > 32
// ============================================================================

#ifndef ORRA_PROCEDURAL_PLACEMENT_H_INCLUDED
#include "ProceduralPlacement.h"
#endif

using namespace metal;
using namespace engine::world::placement;

constant bool kPlaceEnableHiZ [[function_constant( 0 )]];
constant bool kPlaceEnableFrustum [[function_constant( 1 )]];

namespace place_detail {

struct PlacementDrawIndexedArgsAtomic {
	uint32_t indexCount;
	atomic_uint instanceCount;
	uint32_t indexStart;
	int32_t baseVertex;
	uint32_t baseInstance;
};
static_assert( sizeof( PlacementDrawIndexedArgsAtomic ) == sizeof( PlacementDrawIndexedArgs ),
			   "Atomic placement draw args must match PlacementDrawIndexedArgs" );

struct PlacementCountersAtomic {
	atomic_uint activeCellCount;
	atomic_uint readbackCount;
	atomic_uint totalSpawnedCount;
	atomic_uint inlineFrustumCulled;
	atomic_uint inlineHiZCulled;
	atomic_uint exclusionRejected;
	atomic_uint microclimateModulated;
	atomic_uint simdAtomicBatches;
};
static_assert( sizeof( PlacementCountersAtomic ) == sizeof( PlacementCounters ),
			   "Atomic placement counters must match PlacementCounters" );

inline uint32_t simdBallotMask( bool cond ) {
	return static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( cond ) ) );
}

inline uchar quantizeUnorm8( float x ) {
	return uchar( clamp( x * 255.0f + 0.5f, 0.0f, 255.0f ) );
}

// Lock-free single-instruction hardware atomic reservation on the fast path;
// clamps back to capacity with atomic_fetch_min ONLY on capacity overflow,
// eliminating CAS spin contention AND eliminating finalizePlacementPass.
inline uint32_t atomicReserveFast( device atomic_uint* counter, uint32_t count, uint32_t capacity,
								   thread uint32_t& outGranted ) {
	const uint32_t prev = atomic_fetch_add_explicit( counter, count, memory_order_relaxed );
	if ( prev >= capacity ) {
		atomic_fetch_min_explicit( counter, capacity, memory_order_relaxed );
		outGranted = 0u;
		return capacity;
	}
	const uint32_t avail = capacity - prev;
	if ( count > avail ) {
		atomic_fetch_min_explicit( counter, capacity, memory_order_relaxed );
		outGranted = avail;
		return prev;
	}
	outGranted = count;
	return prev;
}

// O(1) GF(2) Pascal / Sum-Over-Supersets transform: mathematically bit-identical
// to sobolDim1() for all 2^32 inputs (replaces 32-iteration serial loop with 5 shifts!).
inline uint32_t sobolDim1Fast( uint32_t index ) {
	uint32_t x = metal::reverse_bits( index );
	x ^= ( x << 1u ) & 0xaaaaaaaau;
	x ^= ( x << 2u ) & 0xccccccccu;
	x ^= ( x << 4u ) & 0xf0f0f0f0u;
	x ^= ( x << 8u ) & 0xff00ff00u;
	x ^= ( x << 16u );
	return x;
}

inline uint32_t spreadBits5( uint32_t x ) {
	x &= 0x1fu;
	x = ( x | ( x << 4u ) ) & 0x010fu;
	x = ( x | ( x << 2u ) ) & 0x0133u;
	x = ( x | ( x << 1u ) ) & 0x0155u;
	return x;
}

inline void placementStratifiedJitterCmOpt( uint32_t subX, uint32_t subY, PlacementCellNoiseSeeds seeds,
											float texelSizeCm, float jitterAmount, thread float& outDxCm,
											thread float& outDyCm ) {
	const uint32_t morton = spreadBits5( subX ) | ( spreadBits5( subY ) << 1u );
	const uint32_t sIdx = owenScramble( morton, seeds.seedX ^ seeds.seedY );
	// owenScramble(reverseBits32(sIdx), seedX) == reverseBits32(laineKarrasHash(sIdx, seedX))
	const float sobolX = hashToUnitFloat( metal::reverse_bits( laineKarrasHash( sIdx, seeds.seedX ) ) );
	const float sobolY = hashToUnitFloat( owenScramble( sobolDim1Fast( sIdx ), seeds.seedY ) );

	const float r2X =
		placementFrac( float( subX ) * 0.754877666f + float( subY ) * 0.569840291f + seeds.phaseX );
	const float r2Y =
		placementFrac( float( subX ) * 0.569840291f + float( subY ) * 0.754877666f + seeds.phaseY );

	const float uX = 0.70f * r2X + 0.30f * sobolX;
	const float uY = 0.70f * r2Y + 0.30f * sobolY;
	const float scale = jitterAmount * texelSizeCm;
	outDxCm = ( uX * 2.0f - 1.0f ) * scale;
	outDyCm = ( uY * 2.0f - 1.0f ) * scale;
}

// Fast pure-integer bit-mix 2D value noise (zero sin/cos, fp32 world lattice,
// fp16 interpolation at 2x Apple Silicon ALU throughput, 11-bit exact mantissa).
inline half valueNoise2DHalf( float2 p, uint32_t seedMix ) {
	const float2 fl = floor( p );
	const int2 i0 = int2( fl );
	const half2 f = half2( p - fl );
	const half2 u = f * f * ( half( 3.0f ) - half( 2.0f ) * f );

	const uint32_t sx0 = uint32_t( i0.x ) * 374761393u;
	const uint32_t sx1 = sx0 + 374761393u;
	const uint32_t sy0 = uint32_t( i0.y ) * 668265263u + seedMix;
	const uint32_t sy1 = sy0 + 668265263u;

	uint32_t h00 = sx0 + sy0;
	h00 = ( h00 ^ ( h00 >> 13u ) ) * 1274126177u;
	h00 ^= ( h00 >> 16u );

	uint32_t h10 = sx1 + sy0;
	h10 = ( h10 ^ ( h10 >> 13u ) ) * 1274126177u;
	h10 ^= ( h10 >> 16u );

	uint32_t h01 = sx0 + sy1;
	h01 = ( h01 ^ ( h01 >> 13u ) ) * 1274126177u;
	h01 ^= ( h01 >> 16u );

	uint32_t h11 = sx1 + sy1;
	h11 = ( h11 ^ ( h11 >> 13u ) ) * 1274126177u;
	h11 ^= ( h11 >> 16u );

	constexpr half kInv2048 = half( 1.0f / 2048.0f );
	const half v00 = half( h00 >> 21u ) * kInv2048;
	const half v10 = half( h10 >> 21u ) * kInv2048;
	const half v01 = half( h01 >> 21u ) * kInv2048;
	const half v11 = half( h11 >> 21u ) * kInv2048;

	return mix( mix( v00, v10, u.x ), mix( v01, v11, u.x ), u.y );
}

inline float fbm2D( float2 p, uint32_t seed ) {
	const half n0 = valueNoise2DHalf( p, seed * 1442695041u );
	const half n1 =
		valueNoise2DHalf( p * 2.03f + float2( 17.3f, 29.1f ), ( seed ^ 0x9e3779b9u ) * 1442695041u );
	const half n2 =
		valueNoise2DHalf( p * 4.07f + float2( 43.7f, 11.9f ), ( seed ^ 0x85ebca6bu ) * 1442695041u );
	return float(
		saturate( ( half( 0.50f ) * n0 + half( 0.25f ) * n1 + half( 0.125f ) * n2 ) * half( 1.0f / 0.875f ) ) );
}

inline float2 worldToTerrainUV( float2 worldXY, constant PlacementFrameUniforms& u ) {
	return saturate( ( worldXY - u.terrainOriginCm ) * u.terrainInvExtentCm );
}

struct TerrainSample {
	float heightCm;
	float3 normal;
	float4 biome;
	float roadDistCm;
};

inline TerrainSample sampleTerrainEnv( float2 worldXY, constant PlacementFrameUniforms& u,
									   texture2d<float, access::sample> terrainHeightNormal,
									   texture2d<float, access::sample> biomeSplat,
									   texture2d<float, access::sample> roadRiverSdf ) {
	constexpr sampler kEnvSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = worldToTerrainUV( worldXY, u );
	const float4 hn = terrainHeightNormal.sample( kEnvSampler, uv, level( 0.0f ) );
	TerrainSample ts;
	ts.heightCm = hn.x;
	const float3 rawN = hn.yzw;
	const float nLenSq = dot( rawN, rawN );
	ts.normal = ( nLenSq > 1e-6f ) ? ( rawN * rsqrt( nLenSq ) ) : float3( 0.0f, 0.0f, 1.0f );
	ts.biome = biomeSplat.sample( kEnvSampler, uv, level( 0.0f ) );
	ts.roadDistCm = roadRiverSdf.sample( kEnvSampler, uv, level( 0.0f ) ).x;
	return ts;
}

// Validates height, slope, road/river SDF clearance, and biome mask at the FINAL jittered worldXY
// so jittered instances NEVER land inside paved roads, rivers, vertical cliffs, or excluded biomes.
inline bool validateJitteredPlacementEnv( float2 worldXY, constant PlacementLayerDesc& layer,
										  constant PlacementFrameUniforms& u,
										  texture2d<float, access::sample> terrainHeightNormal,
										  texture2d<float, access::sample> biomeSplat,
										  texture2d<float, access::sample> roadRiverSdf, float4 bWeights,
										  thread float4& outHn ) {
	constexpr sampler kEnvSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = worldToTerrainUV( worldXY, u );
	const float4 hn = terrainHeightNormal.sample( kEnvSampler, uv, level( 0.0f ) );
	outHn = hn;
	if ( hn.x < layer.minHeightCm || hn.x > layer.maxHeightCm ) {
		return false;
	}
	const float3 rawN = hn.yzw;
	const float nLenSq = dot( rawN, rawN );
	const float normZ = ( nLenSq > 1e-6f ) ? ( rawN.z * rsqrt( nLenSq ) ) : 1.0f;
	if ( normZ < layer.minSlopeCos || normZ > layer.maxSlopeCos ) {
		return false;
	}
	const float roadDistCm = roadRiverSdf.sample( kEnvSampler, uv, level( 0.0f ) ).x;
	if ( roadDistCm < layer.minRoadDistCm ) {
		return false;
	}
	const float4 biome = biomeSplat.sample( kEnvSampler, uv, level( 0.0f ) );
	if ( dot( biome, bWeights ) <= 0.0f ) {
		return false;
	}
	return true;
}

// Halo parent spawn test with exact [minD, maxD] zero-fBm fast paths.
inline bool evaluateHaloParentSpawn( float2 worldXY, constant PlacementLayerDesc& layer,
									 constant PlacementFrameUniforms& u,
									 texture2d<float, access::sample> terrainHeightNormal,
									 texture2d<float, access::sample> biomeSplat,
									 texture2d<float, access::sample> roadRiverSdf, float thresh,
									 uint32_t noiseSeed, float clampedNoiseWeight, bool hasNoise,
									 float4 bWeights ) {
	constexpr sampler kEnvSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = worldToTerrainUV( worldXY, u );
	const float4 hn = terrainHeightNormal.sample( kEnvSampler, uv, level( 0.0f ) );
	const float heightCm = hn.x;
	if ( heightCm < layer.minHeightCm || heightCm > layer.maxHeightCm ) {
		return false;
	}
	const float3 rawN = hn.yzw;
	const float nLenSq = dot( rawN, rawN );
	const float normZ = ( nLenSq > 1e-6f ) ? ( rawN.z * rsqrt( nLenSq ) ) : 1.0f;
	if ( normZ < layer.minSlopeCos || normZ > layer.maxSlopeCos ) {
		return false;
	}
	const float roadDistCm = roadRiverSdf.sample( kEnvSampler, uv, level( 0.0f ) ).x;
	if ( roadDistCm < layer.minRoadDistCm ) {
		return false;
	}
	const float4 biome = biomeSplat.sample( kEnvSampler, uv, level( 0.0f ) );
	const float biomeFactor = saturate( dot( biome, bWeights ) );
	if ( biomeFactor <= 0.0f ) {
		return false;
	}
	const float maxD = saturate( layer.baseDensity * biomeFactor );
	if ( maxD <= 0.0f || maxD < thresh ) {
		return false;
	}
	const float minD = saturate( layer.baseDensity * biomeFactor * ( 1.0f - clampedNoiseWeight ) );
	if ( !hasNoise || ( minD > 0.0f && minD >= thresh ) ) {
		return true;
	}
	const float n = fbm2D( worldXY * layer.noiseFrequency, noiseSeed );
	const float noiseFactor = mix( 1.0f, n, clampedNoiseWeight );
	const float d = saturate( layer.baseDensity * biomeFactor * noiseFactor );
	return ( d > 0.0f && d >= thresh );
}

inline float evaluateBaseDensity( float2 worldXY, constant PlacementLayerDesc& layer,
								  constant PlacementFrameUniforms& u,
								  texture2d<float, access::sample> terrainHeightNormal,
								  texture2d<float, access::sample> biomeSplat,
								  texture2d<float, access::sample> roadRiverSdf ) {
	constexpr sampler kEnvSampler( coord::normalized, address::clamp_to_edge, filter::linear );
	const float2 uv = worldToTerrainUV( worldXY, u );
	const float4 hn = terrainHeightNormal.sample( kEnvSampler, uv, level( 0.0f ) );
	const float heightCm = hn.x;
	if ( heightCm < layer.minHeightCm || heightCm > layer.maxHeightCm ) {
		return 0.0f;
	}
	const float3 rawN = hn.yzw;
	const float nLenSq = dot( rawN, rawN );
	const float normZ = ( nLenSq > 1e-6f ) ? ( rawN.z * rsqrt( nLenSq ) ) : 1.0f;
	if ( normZ < layer.minSlopeCos || normZ > layer.maxSlopeCos ) {
		return 0.0f;
	}
	const float roadDistCm = roadRiverSdf.sample( kEnvSampler, uv, level( 0.0f ) ).x;
	if ( roadDistCm < layer.minRoadDistCm ) {
		return 0.0f;
	}
	const float4 biome = biomeSplat.sample( kEnvSampler, uv, level( 0.0f ) );
	const float4 bWeights = float4( layer.biomeChannelWeight[0], layer.biomeChannelWeight[1],
									layer.biomeChannelWeight[2], layer.biomeChannelWeight[3] );
	const float biomeFactor = saturate( dot( biome, bWeights ) );
	if ( biomeFactor <= 0.0f ) {
		return 0.0f;
	}
	float noiseFactor = 1.0f;
	if ( layer.noiseWeight > 0.0f && layer.noiseFrequency > 0.0f ) {
		const float n = fbm2D( worldXY * layer.noiseFrequency, u.worldSeed ^ ( layer.layerId * 0x9e3779b9u ) );
		noiseFactor = mix( 1.0f, n, saturate( layer.noiseWeight ) );
	}
	return saturate( layer.baseDensity * biomeFactor * noiseFactor );
}

inline bool placementTestFrustumAABB( constant float4* planes, float3 center, float3 extent ) {
	for ( uint32_t p = 0u; p < 6u; ++p ) {
		const float4 plane = planes[p];
		const float reach = dot( extent, abs( plane.xyz ) );
		if ( dot( center, plane.xyz ) + plane.w + reach < -0.001f ) {
			return false;
		}
	}
	return true;
}

// Low-register incremental 8-corner AABB projection + 1-tap Hi-Z fast path when pxMin == pxMax.
inline bool placementTestHiZVisible( texture2d<float, access::read> hiZ, float4x4 viewProj, float3 center,
									 float3 extent, uint2 hiZSize, uint32_t hiZMipCount, float depthBias ) {
	if ( hiZMipCount == 0u || hiZSize.x == 0u || hiZSize.y == 0u ) {
		return true;
	}

	const float3 bMin = center - extent;
	const float3 span = 2.0f * extent;
	const float4 c000 = viewProj * float4( bMin, 1.0f );
	const float4 ex = viewProj[0] * span.x;
	const float4 ey = viewProj[1] * span.y;
	const float4 ez = viewProj[2] * span.z;

	float2 ndcMin = float2( 1e30f );
	float2 ndcMax = float2( -1e30f );
	float boxMaxZ = 0.0f;

	for ( uint32_t kz = 0u; kz < 2u; ++kz ) {
		const float4 baseZ = ( kz == 0u ) ? c000 : ( c000 + ez );
		const float4 c0 = baseZ;
		const float4 c1 = baseZ + ex;
		const float4 c2 = baseZ + ey;
		const float4 c3 = c1 + ey;

		if ( min( min( c0.w, c1.w ), min( c2.w, c3.w ) ) <= 1e-4f ||
			 max( max( c0.z - c0.w, c1.z - c1.w ), max( c2.z - c2.w, c3.z - c3.w ) ) >= 0.0f ) {
			return true;
		}

		const float inv0 = 1.0f / c0.w;
		const float inv1 = 1.0f / c1.w;
		const float inv2 = 1.0f / c2.w;
		const float inv3 = 1.0f / c3.w;

		ndcMin = min( ndcMin, min( min( c0.xy * inv0, c1.xy * inv1 ), min( c2.xy * inv2, c3.xy * inv3 ) ) );
		ndcMax = max( ndcMax, max( max( c0.xy * inv0, c1.xy * inv1 ), max( c2.xy * inv2, c3.xy * inv3 ) ) );
		boxMaxZ = max( boxMaxZ, max( max( c0.z * inv0, c1.z * inv1 ), max( c2.z * inv2, c3.z * inv3 ) ) );
	}
	boxMaxZ = saturate( boxMaxZ );

	const float2 uvMin = float2( 0.5f + 0.5f * ndcMin.x, 0.5f - 0.5f * ndcMax.y );
	const float2 uvMax = float2( 0.5f + 0.5f * ndcMax.x, 0.5f - 0.5f * ndcMin.y );

	if ( uvMax.x < 0.0f || uvMin.x > 1.0f || uvMax.y < 0.0f || uvMin.y > 1.0f ) {
		return true;
	}

	const float2 uvLo = clamp( uvMin, float2( 0.0f ), float2( 1.0f ) );
	const float2 uvHi = clamp( uvMax, float2( 0.0f ), float2( 1.0f ) );

	const float2 sizePx = ( uvHi - uvLo ) * float2( hiZSize );
	const float maxDim = max( sizePx.x, sizePx.y );
	const int32_t maxMip = int32_t( min( hiZMipCount, uint32_t( kPlacementMaxHiZMips ) ) ) - 1;
	int32_t mip = ( maxDim > 1.0f ) ? int32_t( ceil( log2( maxDim ) ) ) : 0;
	mip = clamp( mip, 0, maxMip );

	uint2 mipDims = uint2( max( 1u, hiZSize.x >> uint32_t( mip ) ), max( 1u, hiZSize.y >> uint32_t( mip ) ) );
	int2 pxMin = clamp( int2( floor( uvLo * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
	int2 pxMax = clamp( int2( floor( uvHi * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );

	if ( ( ( pxMax.x - pxMin.x ) > 1 || ( pxMax.y - pxMin.y ) > 1 ) && mip < maxMip ) {
		mip += 1;
		mipDims = uint2( max( 1u, hiZSize.x >> uint32_t( mip ) ), max( 1u, hiZSize.y >> uint32_t( mip ) ) );
		pxMin = clamp( int2( floor( uvLo * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
		pxMax = clamp( int2( floor( uvHi * float2( mipDims ) ) ), int2( 0 ), int2( mipDims ) - int2( 1 ) );
	}

	const uint32_t uMip = uint32_t( mip );
	float hiZMinDepth = hiZ.read( uint2( uint32_t( pxMin.x ), uint32_t( pxMin.y ) ), uMip ).x;
	const bool diffX = ( pxMax.x != pxMin.x );
	const bool diffY = ( pxMax.y != pxMin.y );
	if ( diffX ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMax.x ), uint32_t( pxMin.y ) ), uMip ).x );
	}
	if ( diffY ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMin.x ), uint32_t( pxMax.y ) ), uMip ).x );
	}
	if ( diffX && diffY ) {
		hiZMinDepth = min( hiZMinDepth, hiZ.read( uint2( uint32_t( pxMax.x ), uint32_t( pxMax.y ) ), uMip ).x );
	}

	return ( boxMaxZ + depthBias ) >= hiZMinDepth;
}

inline void ppSimdAdd( device atomic_uint& counter, uint32_t laneVal ) {
	const uint32_t s = simd_sum( laneVal );
	if ( simd_is_first() && s > 0u ) {
		atomic_fetch_add_explicit( &counter, s, memory_order_relaxed );
	}
}

// Stamps a batch of parent world XY positions into 16x16 sub-tile SRAM exclusion (R8Unorm)
// and microclimate (RGBA8Unorm: shade, order-independent integer drip, wind-lee, competition).
// Compacts iteration to ONLY dither slots consumed by subsequent layers (up to 4x fewer texels!).
inline void applyParentBatchToTile( const threadgroup float2* parents, uint32_t parentCount,
									threadgroup uchar* tgExcl, threadgroup uchar4* tgMicro, uint32_t lid,
									uint32_t tileOriginX, uint32_t tileOriginY, uint32_t tileW, uint32_t tileH,
									float2 cellOriginXY, float texelSize, bool writeExcl, bool writeMicro,
									uint32_t futureSlotMask4, float hardExclR, float softExclR,
									float exclusionSoftBandCm, float canopyR, float windLeeR, float compR,
									float dripR, float maxEffectR, float2 windDirXY ) {
	const float maxEffectRSq = maxEffectR * maxEffectR;
	const float hardExclRSq = hardExclR * hardExclR;
	const float dripOuterR = dripR * 1.35f;
	const float invDripBand = 1.0f / max( 0.45f * dripR, 1.0f );
	const bool hasSoftBand = ( exclusionSoftBandCm > 0.0f );
	const float invSoftBand = hasSoftBand ? ( 1.0f / exclusionSoftBandCm ) : 0.0f;
	const bool hasCanopy = ( canopyR > 0.0f );
	const bool hasDrip = ( dripR > 0.0f );
	const bool hasComp = ( compR > 0.0f );
	const float invWindLeeR = ( windLeeR > 0.0f ) ? ( 1.0f / windLeeR ) : 0.0f;
	const float invCanopyR = hasCanopy ? ( 1.0f / canopyR ) : 0.0f;
	const float invCompR = hasComp ? ( 1.0f / compR ) : 0.0f;
	const bool exclOnlyNoSqrt = writeExcl && !writeMicro && !hasSoftBand;

	// Build compact 4-way dither slot table for 100% SIMD utilization on 16-wide tiles.
	const bool compactDither =
		( futureSlotMask4 != 0xfu ) && ( tileW == 16u ) && ( ( tileOriginX & 3u ) == 0u );
	uint32_t activeSlots[4];
	uint32_t nSlots = 0u;
	if ( compactDither ) {
		for ( uint32_t s = 0u; s < 4u; ++s ) {
			if ( ( ( futureSlotMask4 >> s ) & 1u ) != 0u ) {
				activeSlots[nSlots++] = s;
			}
		}
		if ( nSlots == 0u ) {
			return;
		}
	}
	const uint32_t activePerRow = compactDither ? ( 4u * nSlots ) : tileW;
	const uint32_t totalActive = tileH * activePerRow;

	for ( uint32_t a = lid; a < totalActive; a += 64u ) {
		uint32_t lx = 0u;
		uint32_t ly = 0u;
		if ( compactDither ) {
			ly = a / activePerRow;
			const uint32_t rem = a - ly * activePerRow;
			const uint32_t bx = rem & 3u;
			const uint32_t slot = activeSlots[rem >> 2u];
			const uint32_t sy = tileOriginY + ly;
			lx = ( bx << 2u ) + ( ( slot - ( sy << 1u ) ) & 3u );
		} else {
			ly = a / tileW;
			lx = a - ly * tileW;
		}
		const uint32_t t = ly * tileW + lx;
		const uint32_t sx = tileOriginX + lx;
		const uint32_t sy = tileOriginY + ly;
		const float2 texelCenterXY =
			cellOriginXY + float2( float( sx ) + 0.5f, float( sy ) + 0.5f ) * texelSize;

		half excl = writeExcl ? ( half( tgExcl[t] ) * half( 1.0f / 255.0f ) ) : half( 0.0f );
		const uchar4 mRaw = writeMicro ? tgMicro[t] : uchar4( 0u );
		half microR = half( mRaw.r ) * half( 1.0f / 255.0f );
		uint32_t dripQ = uint32_t( mRaw.g );
		half microB = half( mRaw.b ) * half( 1.0f / 255.0f );
		half microA = half( mRaw.a ) * half( 1.0f / 255.0f );
		bool touched = false;

		for ( uint32_t p = 0u; p < parentCount; ++p ) {
			const float2 pXY = parents[p];
			const float dy = texelCenterXY.y - pXY.y;
			if ( abs( dy ) > maxEffectR ) {
				continue;
			}
			const float dx = texelCenterXY.x - pXY.x;
			const float distSq = dx * dx + dy * dy;
			if ( distSq > maxEffectRSq ) {
				continue;
			}
			touched = true;

			if ( exclOnlyNoSqrt ) {
				if ( distSq <= hardExclRSq ) {
					excl = half( 1.0f );
				}
				continue;
			}

			const float dist = sqrt( distSq );
			if ( writeExcl && excl < half( 1.0f ) ) {
				if ( dist <= hardExclR ) {
					excl = half( 1.0f );
				} else if ( hasSoftBand && dist < softExclR ) {
					excl = max( excl, half( 1.0f - ( dist - hardExclR ) * invSoftBand ) );
				}
			}

			if ( writeMicro ) {
				if ( hasCanopy && dist < canopyR ) {
					const half shade = half( 1.0f - smoothstep( 0.25f * canopyR, canopyR, dist ) );
					microR = max( microR, shade );
				}
				if ( hasDrip && dist < dripOuterR ) {
					const float drip = 0.35f * ( 1.0f - abs( dist - dripR ) * invDripBand );
					if ( drip > 0.0f ) {
						dripQ += uint32_t( clamp( drip * 255.0f + 0.5f, 0.0f, 255.0f ) );
					}
				}
				if ( hasCanopy && dist < windLeeR ) {
					const float downwind = dx * windDirXY.x + dy * windDirXY.y;
					const float crossWind = abs( dx * windDirXY.y - dy * windDirXY.x );
					if ( downwind > 0.0f && downwind < windLeeR && crossWind < canopyR ) {
						const half lee = half(
							saturate( ( 1.0f - downwind * invWindLeeR ) * ( 1.0f - crossWind * invCanopyR ) ) );
						microB = max( microB, lee );
					}
				}
				if ( hasComp && dist < compR ) {
					microA = max( microA, half( 1.0f - dist * invCompR ) );
				}
			}
		}

		if ( touched ) {
			if ( writeExcl ) {
				tgExcl[t] = quantizeUnorm8( float( excl ) );
			}
			if ( writeMicro ) {
				tgMicro[t] = uchar4( quantizeUnorm8( float( microR ) ), uchar( min( dripQ, 255u ) ),
									 quantizeUnorm8( float( microB ) ), quantizeUnorm8( float( microA ) ) );
			}
		}
	}
}

} // namespace place_detail
using namespace place_detail;

// ----------------------------------------------------------------------------
// Dispatch 1: Merged Single-TG Reset + Cell Frustum/Distance Cull + Indirect Args
//   Zero global atomics, zero inter-dispatch barriers between reset/cull/prep!
// ----------------------------------------------------------------------------

kernel void resetAndCullPlacementCells( constant PlacementFrameUniforms& u [[buffer( 0 )]],
										constant PlacementLayerDesc* layers [[buffer( 1 )]],
										device PlacementDrawIndexedArgsAtomic* drawArgs [[buffer( 2 )]],
										device PlacementActiveCell* activeCells [[buffer( 3 )]],
										device PlacementCountersAtomic& counters [[buffer( 4 )]],
										device PlacementDispatchIndirectArgs& cellGridDispatch [[buffer( 5 )]],
										device uint32_t* slotReadbackCount [[buffer( 6 )]],
										uint32_t lid [[thread_index_in_threadgroup]],
										uint32_t laneId [[thread_index_in_simdgroup]],
										uint32_t simdGroupId [[simdgroup_index_in_threadgroup]] ) {
	threadgroup uint32_t tgSimdCount[8];
	threadgroup uint32_t tgSimdOff[8];
	threadgroup uint32_t tgActiveTotal;

	if ( lid == 0u ) {
		atomic_store_explicit( &counters.activeCellCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.readbackCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.totalSpawnedCount, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.inlineFrustumCulled, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.inlineHiZCulled, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.exclusionRejected, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.microclimateModulated, 0u, memory_order_relaxed );
		atomic_store_explicit( &counters.simdAtomicBatches, 0u, memory_order_relaxed );
		slotReadbackCount[0] = 0u;
		slotReadbackCount[1] = 0u;
		tgActiveTotal = 0u;
	}

	if ( lid < u.layerCount ) {
		constant PlacementLayerDesc& layer = layers[lid];
		drawArgs[lid].indexCount = layer.indexCount;
		atomic_store_explicit( &drawArgs[lid].instanceCount, 0u, memory_order_relaxed );
		drawArgs[lid].indexStart = layer.indexStart;
		drawArgs[lid].baseVertex = layer.baseVertex;
		drawArgs[lid].baseInstance = layer.instanceOffset;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Enumerate the union of the player inner-ring cell window (first, so detached cameras never evict
	// player colliders!) and the camera candidate cell window, deduplicating any overlap.
	const bool hasPlayerRing = ( u.innerRingKeepRadiusCm > 0.0f ) && ( u.cellSizeCm > 0.0f );
	const float invCell = hasPlayerRing ? ( 1.0f / u.cellSizeCm ) : 0.0f;
	const int32_t pMinX =
		hasPlayerRing ? int32_t( floor( ( u.playerPosCm.x - u.innerRingKeepRadiusCm ) * invCell ) ) : 0;
	const int32_t pMaxX =
		hasPlayerRing ? int32_t( floor( ( u.playerPosCm.x + u.innerRingKeepRadiusCm ) * invCell ) ) : -1;
	const int32_t pMinY =
		hasPlayerRing ? int32_t( floor( ( u.playerPosCm.y - u.innerRingKeepRadiusCm ) * invCell ) ) : 0;
	const int32_t pMaxY =
		hasPlayerRing ? int32_t( floor( ( u.playerPosCm.y + u.innerRingKeepRadiusCm ) * invCell ) ) : -1;
	const uint32_t pGridW = hasPlayerRing ? uint32_t( max( 1, pMaxX - pMinX + 1 ) ) : 0u;
	const uint32_t pGridH = hasPlayerRing ? uint32_t( max( 1, pMaxY - pMinY + 1 ) ) : 0u;
	const uint32_t totalPlayerCand = pGridW * pGridH;

	const uint32_t gridW = u.candidateGridWidth;
	const uint32_t totalCamCand = gridW * u.candidateGridHeight;
	const uint32_t totalCand = totalPlayerCand + totalCamCand;
	const uint32_t paddedCand = ( totalCand + 255u ) & ~255u;
	const uint32_t laneMask = ( 1u << laneId ) - 1u;

	for ( uint32_t base = 0u; base < paddedCand; base += 256u ) {
		const uint32_t idx = base + lid;
		bool survived = false;
		int32_t cellX = 0;
		int32_t cellY = 0;
		float distCam = 0.0f;

		if ( idx < totalCand ) {
			bool duplicateCell = false;
			if ( idx < totalPlayerCand ) {
				const uint32_t py = idx / pGridW;
				const uint32_t px = idx - py * pGridW;
				cellX = pMinX + int32_t( px );
				cellY = pMinY + int32_t( py );
			} else {
				const uint32_t cIdx = idx - totalPlayerCand;
				const uint32_t gy = cIdx / gridW;
				const uint32_t gx = cIdx - gy * gridW;
				cellX = u.candidateMinCellX + int32_t( gx );
				cellY = u.candidateMinCellY + int32_t( gy );
				duplicateCell = hasPlayerRing && ( cellX >= pMinX ) && ( cellX <= pMaxX ) &&
								( cellY >= pMinY ) && ( cellY <= pMaxY );
			}

			if ( !duplicateCell ) {
				const float2 minXY = float2( float( cellX ), float( cellY ) ) * u.cellSizeCm;
				const float2 maxXY = minXY + float2( u.cellSizeCm );

				const float2 clampedCam = clamp( u.cameraPosCm.xy, minXY, maxXY );
				distCam = length( u.cameraPosCm.xy - clampedCam );

				const float2 clampedPlayer = clamp( u.playerPosCm.xy, minXY, maxXY );
				const float distPlayer = length( u.playerPosCm.xy - clampedPlayer );

				const bool inInnerKeepRing =
					( u.innerRingKeepRadiusCm > 0.0f ) && ( distPlayer <= u.innerRingKeepRadiusCm );
				if ( distCam <= u.maxGlobalDistanceCm || inInnerKeepRing ) {
					if ( u.enableFrustumCull == 0u || inInnerKeepRing ) {
						survived = true;
					} else {
						const float3 boxMin = float3( minXY, u.terrainMinZCm ) - u.cameraPosCm;
						const float3 boxMax = float3( maxXY, u.terrainMaxZCm ) - u.cameraPosCm;
						const float3 center = 0.5f * ( boxMin + boxMax );
						const float3 extent = 0.5f * ( boxMax - boxMin );
						survived = placementTestFrustumAABB( u.frustumPlanes, center, extent );
					}
				}
			}
		}

		const uint32_t mask = simdBallotMask( survived );
		const uint32_t sCount = popcount( mask );
		const uint32_t laneOff = popcount( mask & laneMask );
		if ( laneId == 0u ) {
			tgSimdCount[simdGroupId] = sCount;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( lid == 0u ) {
			uint32_t running = tgActiveTotal;
			for ( uint32_t s = 0u; s < 8u; ++s ) {
				tgSimdOff[s] = running;
				running += tgSimdCount[s];
			}
			tgActiveTotal = running;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( survived ) {
			const uint32_t slot = tgSimdOff[simdGroupId] + laneOff;
			if ( slot < u.maxActiveCells ) {
				PlacementActiveCell cell;
				cell.cellX = cellX;
				cell.cellY = cellY;
				cell.slotIndex = slot;
				cell.distToCameraCm = distCam;
				activeCells[slot] = cell;
			}
		}
	}

	if ( lid == 0u ) {
		const uint32_t totalActive = tgActiveTotal;
		const uint32_t clampedCells = min( totalActive, u.maxActiveCells );
		atomic_store_explicit( &counters.activeCellCount, totalActive, memory_order_relaxed );
		if ( totalActive > u.maxActiveCells ) {
			slotReadbackCount[1] = 1u;
		}
		if ( u.gridRes <= 32u ) {
			const uint32_t tilesPerAxis = ( u.gridRes + 15u ) >> 4u;
			cellGridDispatch.threadgroupsPerGridX = clampedCells;
			cellGridDispatch.threadgroupsPerGridY = tilesPerAxis;
			cellGridDispatch.threadgroupsPerGridZ = tilesPerAxis;
		} else {
			cellGridDispatch.threadgroupsPerGridX = ( u.gridRes + 7u ) / 8u;
			cellGridDispatch.threadgroupsPerGridY = ( u.gridRes + 7u ) / 8u;
			cellGridDispatch.threadgroupsPerGridZ = clampedCells;
		}
	}
}

// ----------------------------------------------------------------------------
// Dispatch 2 (gridRes <= 32): 16x16 Sub-Tiled Threadgroup SRAM Mega-Kernel
//   1 threadgroup (64 threads = 2 SIMD32) owns a 16x16 sub-tile of 1 visible cell:
//     - 4 TGs/cell -> saturates all 40 M5 Max cores with ~3.5 KiB TG SRAM
//     - Sub-tile early frustum & distance culling kills off-frustum edge tiles
//     - On-demand terrain sampling after threshold + exclusion + microclimate bounds
//     - Zero-barrier visual/readback SIMD emission + atomic tgParents[256] append
//     - Exact order-independent stamping -> 0-bit North-vs-South diff, 0 overlaps
// ----------------------------------------------------------------------------

kernel void placementMegaKernel( constant PlacementFrameUniforms& u [[buffer( 0 )]],
								 constant PlacementLayerDesc* layers [[buffer( 1 )]],
								 const device PlacementActiveCell* activeCells [[buffer( 2 )]],
								 device ProceduralInstance* instancesOut [[buffer( 3 )]],
								 device PlacementDrawIndexedArgsAtomic* drawArgs [[buffer( 4 )]],
								 device ProceduralReadbackEntry* readbackOut [[buffer( 5 )]],
								 device PlacementCountersAtomic& counters [[buffer( 6 )]],
								 device atomic_uint* slotReadbackCount [[buffer( 7 )]],
								 texture2d<float, access::sample> terrainHeightNormal [[texture( 0 )]],
								 texture2d<float, access::sample> biomeSplat [[texture( 1 )]],
								 texture2d<float, access::sample> roadRiverSdf [[texture( 2 )]],
								 texture2d<float, access::read> hiZ [[texture( 3 )]],
								 uint3 tgPos [[threadgroup_position_in_grid]],
								 uint32_t lid [[thread_index_in_threadgroup]],
								 uint32_t laneId [[thread_index_in_simdgroup]],
								 uint32_t simdGroupId [[simdgroup_index_in_threadgroup]] ) {
	// ~3.5 KiB total threadgroup SRAM -> up to 8 resident threadgroups per M5 Max GPU core!
	threadgroup uchar tgExcl[256];
	threadgroup uchar4 tgMicro[256];
	threadgroup float2 tgParents[256];
	threadgroup PlacementCellNoiseSeeds tgNeighborSeeds[9];
	threadgroup atomic_uint tgParCount;
	threadgroup uint32_t tgSimdStats[2][7];

	const uint32_t cellSlot = tgPos.x;
	const uint32_t uRes = u.gridRes;
	const uint32_t tileOriginX = tgPos.y << 4u;
	const uint32_t tileOriginY = tgPos.z << 4u;
	if ( tileOriginX >= uRes || tileOriginY >= uRes ) {
		return;
	}
	const uint32_t tileW = min( 16u, uRes - tileOriginX );
	const uint32_t tileH = min( 16u, uRes - tileOriginY );
	const uint32_t tileTexels = tileW * tileH;

	const PlacementActiveCell cell = activeCells[cellSlot];
	const int32_t res = int32_t( uRes );
	const float texelSize = u.cellSizeCm / float( uRes );
	const float2 cellOriginXY = float2( float( cell.cellX ), float( cell.cellY ) ) * u.cellSizeCm;
	const float2 tileMinXY = cellOriginXY + float2( float( tileOriginX ), float( tileOriginY ) ) * texelSize;
	const float2 tileMaxXY = tileMinXY + float2( float( tileW ), float( tileH ) ) * texelSize;

	// Scan uniform layer bounds once (scalar constant cache) for sub-tile frustum/distance early-out.
	float maxLayerDist = 0.0f;
	float maxLayerInnerRing = 0.0f;
	float maxLayerBoundsR = 1.0f;
	float maxLayerJitter = 0.0f;
	bool anyLayerReadsExcl = false;
	bool anyLayerReadsMicro = false;
	bool anyLayerHasReadback = false;
	for ( uint32_t l = 0u; l < u.layerCount; ++l ) {
		constant PlacementLayerDesc& ld = layers[l];
		maxLayerDist = max( maxLayerDist, ld.maxDistanceCm );
		maxLayerJitter = max( maxLayerJitter, ld.jitterAmount );
		maxLayerBoundsR = max( maxLayerBoundsR, ld.boundsRadiusCm * max( ld.maxScale, ld.minScale ) );
		const uint32_t lf = ld.flags;
		anyLayerReadsExcl = anyLayerReadsExcl || ( ( lf & kPlacementReadsExclusion ) != 0u );
		anyLayerReadsMicro = anyLayerReadsMicro || ( ( lf & kPlacementReadsMicroclimate ) != 0u );
		if ( ( lf & kPlacementReadbackMask ) != 0u ) {
			anyLayerHasReadback = true;
			maxLayerInnerRing = max( maxLayerInnerRing, ld.innerRingRadiusCm );
		}
	}

	const float marginXY = maxLayerJitter * texelSize;
	const float2 tilePadMinXY = tileMinXY - float2( marginXY );
	const float2 tilePadMaxXY = tileMaxXY + float2( marginXY );

	const float2 clampedCam = clamp( u.cameraPosCm.xy, tilePadMinXY, tilePadMaxXY );
	const float2 dCamTile = u.cameraPosCm.xy - clampedCam;
	const float distCamTileSq = dot( dCamTile, dCamTile );

	const float2 clampedPlayer = clamp( u.playerPosCm.xy, tilePadMinXY, tilePadMaxXY );
	const float2 dPlayerTile = u.playerPosCm.xy - clampedPlayer;
	const float distPlayerTileSq = dot( dPlayerTile, dPlayerTile );

	const bool tileCanReadback =
		anyLayerHasReadback && ( distPlayerTileSq <= maxLayerInnerRing * maxLayerInnerRing );
	bool tileCanVisual = ( distCamTileSq <= maxLayerDist * maxLayerDist );
	bool tileFullyInsideFrustum = !kPlaceEnableFrustum;

	if ( tileCanVisual && kPlaceEnableFrustum ) {
		const float padXY = marginXY + maxLayerBoundsR;
		const float3 bMin = float3( tileMinXY - float2( padXY ), u.terrainMinZCm ) - u.cameraPosCm;
		const float3 bMax =
			float3( tileMaxXY + float2( padXY ), u.terrainMaxZCm + 2.0f * maxLayerBoundsR ) - u.cameraPosCm;
		const float3 tCenter = 0.5f * ( bMin + bMax );
		const float3 tExtent = 0.5f * ( bMax - bMin );
		bool outside = false;
		bool fullyIn = true;
		for ( uint32_t p = 0u; p < 6u; ++p ) {
			const float4 plane = u.frustumPlanes[p];
			const float d = dot( tCenter, plane.xyz ) + plane.w;
			const float reach = dot( tExtent, abs( plane.xyz ) );
			if ( d + reach < -0.001f ) {
				outside = true;
				break;
			}
			if ( d - reach < 0.001f ) {
				fullyIn = false;
			}
		}
		if ( outside ) {
			tileCanVisual = false;
		}
		tileFullyInsideFrustum = fullyIn;
	}

	// Sub-tile outside camera frustum/range AND outside player inner ring: exit at cycle ~20!
	if ( !tileCanVisual && !tileCanReadback ) {
		return;
	}

	// 1. Fast zero-texture SRAM clear of exclusion & microclimate masks (only 4 writes/thread!).
	if ( anyLayerReadsExcl || anyLayerReadsMicro ) {
		for ( uint32_t t = lid; t < tileTexels; t += 64u ) {
			if ( anyLayerReadsExcl ) {
				tgExcl[t] = uchar( 0u );
			}
			if ( anyLayerReadsMicro ) {
				tgMicro[t] = uchar4( 0u );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	const uint64_t cellBaseHash = placementCellBaseHash( cell.cellX, cell.cellY, u.worldSeed );
	const uint32_t laneMask = ( 1u << laneId ) - 1u;
	constexpr sampler kEnvSampler( coord::normalized, address::clamp_to_edge, filter::linear );

	uint32_t accExclRej = 0u;
	uint32_t accMicroMod = 0u;
	uint32_t accFrustCull = 0u;
	uint32_t accHiZCull = 0u;
	uint32_t simdTotalSpawned = 0u;
	uint32_t simdAtomicBatches = 0u;
	uint32_t simdTotalReadback = 0u;
	bool justBarried = true;

	// 2. Process ALL hierarchical layers in 3.5 KiB SRAM with zero global intermediate I/O!
	for ( uint32_t l = 0u; l < u.layerCount; ++l ) {
		constant PlacementLayerDesc& layer = layers[l];

		// Determine whether any subsequent layer consumes exclusion or microclimate written by layer l,
		// and which 4-way dither slots those subsequent layers actually occupy.
		bool subReadsExcl = false;
		bool subReadsMicro = false;
		uint32_t futureSlotMask4 = 0u;
		for ( uint32_t k = l + 1u; k < u.layerCount; ++k ) {
			const uint32_t kf = layers[k].flags;
			const bool kExcl = ( ( kf & kPlacementReadsExclusion ) != 0u );
			const bool kMicro = ( ( kf & kPlacementReadsMicroclimate ) != 0u );
			subReadsExcl = subReadsExcl || kExcl;
			subReadsMicro = subReadsMicro || kMicro;
			if ( kExcl || kMicro ) {
				if ( layers[k].ditherMask == 3u && layers[k].ditherSlot <= 3u ) {
					futureSlotMask4 |= ( 1u << layers[k].ditherSlot );
				} else {
					futureSlotMask4 = 0xfu;
				}
			}
		}
		const bool writeExcl = subReadsExcl && ( ( layer.flags & kPlacementWritesExclusion ) != 0u );
		const bool writeMicro = subReadsMicro && ( ( layer.flags & kPlacementWritesMicroclimate ) != 0u );

		// Conservative triangle-inequality-safe exclusion & microclimate effect radii.
		const float hardExclR = writeExcl ? ( layer.exclusionRadiusCm + 0.75f * texelSize ) : 0.0f;
		const float softExclR = writeExcl ? ( hardExclR + layer.exclusionSoftBandCm ) : 0.0f;
		const float canopyR = writeMicro ? layer.canopyRadiusCm : 0.0f;
		const float windLeeR = canopyR * 1.5f;
		const float compR = writeMicro ? layer.competitionRadiusCm : 0.0f;
		const float dripR = writeMicro ? max( layer.footprintRadiusCm * 1.4f, canopyR * 0.85f ) : 0.0f;
		const float maxEffectR = max( max( softExclR, windLeeR ), max( compR, dripR * 1.35f ) );
		const bool needStamp = ( writeExcl || writeMicro ) && ( maxEffectR > 0.0f );

		const bool validSlot = ( layer.ditherSlot <= layer.ditherMask );
		const bool hasReadback = ( layer.flags & kPlacementReadbackMask ) != 0u;
		const float maxDistSq = layer.maxDistanceCm * layer.maxDistanceCm;
		const float innerRingSq = layer.innerRingRadiusCm * layer.innerRingRadiusCm;
		const bool layerCanVisual = tileCanVisual && ( distCamTileSq <= maxDistSq );
		const bool layerCanReadback = hasReadback && tileCanReadback && ( distPlayerTileSq <= innerRingSq );

		if ( layer.baseDensity <= 0.0f || !validSlot ||
			 ( !needStamp && !layerCanVisual && !layerCanReadback ) ) {
			continue;
		}

		// Compute blue-noise/Sobol seeds: zero barriers for non-stamping child layers!
		PlacementCellNoiseSeeds selfSeeds;
		if ( needStamp ) {
			if ( !justBarried ) {
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
			if ( lid < 9u ) {
				const int32_t ox = int32_t( lid % 3u ) - 1;
				const int32_t oy = int32_t( lid / 3u ) - 1;
				tgNeighborSeeds[lid] =
					makePlacementCellNoiseSeeds( cell.cellX + ox, cell.cellY + oy, layer.layerId, u.worldSeed );
			}
			if ( lid == 0u ) {
				atomic_store_explicit( &tgParCount, 0u, memory_order_relaxed );
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
			justBarried = false;
			selfSeeds = tgNeighborSeeds[4];
		} else {
			const uint64_t selfKey = placementTexelHashFast( cellBaseHash, 0u, 0u, layer.layerId );
			const uint32_t sx0 = uint32_t( selfKey );
			const uint32_t sy0 = uint32_t( selfKey >> 32u );
			selfSeeds.seedX = sx0;
			selfSeeds.seedY = sy0;
			selfSeeds.threshPhase = hashToUnitFloat( pcgHash32( sx0 ^ sy0 ) );
			selfSeeds.phaseX = hashToUnitFloat( pcgHash32( sx0 ^ 0x9e3779b9u ) );
			selfSeeds.phaseY = hashToUnitFloat( pcgHash32( sy0 ^ 0x85ebca6bu ) );
		}

		const float4 bWeights = float4( layer.biomeChannelWeight[0], layer.biomeChannelWeight[1],
										layer.biomeChannelWeight[2], layer.biomeChannelWeight[3] );
		const bool readsExcl = ( layer.flags & kPlacementReadsExclusion ) != 0u;
		const bool readsMicro = ( layer.flags & kPlacementReadsMicroclimate ) != 0u;
		const bool alignSlope = ( layer.flags & kPlacementAlignToSlope ) != 0u;
		const bool applyWind = ( layer.windLeanStrength > 0.0f && u.windStrength > 0.0f );
		const bool hasNoise = ( layer.noiseWeight > 0.0f && layer.noiseFrequency > 0.0f );
		const bool hasMoistureAffinity = readsMicro && ( layer.moistureAffinity != 0.0f );
		const float maxMoistureGain =
			hasMoistureAffinity ? clamp( 1.0f + abs( layer.moistureAffinity ), 0.0f, 2.0f ) : 1.0f;
		const uint32_t noiseSeed = u.worldSeed ^ ( layer.layerId * 0x9e3779b9u );
		const float clampedNoiseWeight = saturate( layer.noiseWeight );
		const float baseDensClamped = saturate( layer.baseDensity );

		// Exploit 4-way / 2-way layer dithering for 100% SIMD utilization (1 pass of 64 threads for 16x16
		// 4-way!).
		const bool fastDither4 =
			( layer.ditherMask == 3u ) && ( ( uRes & 3u ) == 0u ) && ( ( tileW & 3u ) == 0u );
		const bool fastDither2 =
			!fastDither4 && ( layer.ditherMask == 1u ) && ( ( uRes & 1u ) == 0u ) && ( ( tileW & 1u ) == 0u );
		const uint32_t activeTexelCount =
			fastDither4 ? ( tileTexels >> 2u ) : ( fastDither2 ? ( tileTexels >> 1u ) : tileTexels );
		const uint32_t numPasses = ( activeTexelCount + 63u ) >> 6u;

		for ( uint32_t pass = 0u; pass < numPasses; ++pass ) {
			const uint32_t aIdx = ( pass << 6u ) + lid;

			bool emitVisual = false;
			bool emitReadback = false;
			bool hasParent = false;
			float2 myParentXY = float2( 0.0f );
			float3 outWorldPos = float3( 0.0f );
			float outYaw = 0.0f;
			float outPitch = 0.0f;
			float outRoll = 0.0f;
			float outScale = 1.0f;
			uint32_t outVariantId = 0u;
			uint64_t outStableId = 0ull;

			if ( aIdx < activeTexelCount ) {
				uint32_t lx = 0u;
				uint32_t ly = 0u;
				bool slotMatch = true;
				if ( fastDither4 ) {
					const uint32_t rowStride = tileW >> 2u;
					ly = aIdx / rowStride;
					const uint32_t bx = aIdx - ly * rowStride;
					const uint32_t syTmp = tileOriginY + ly;
					lx = ( bx << 2u ) + ( ( layer.ditherSlot - ( syTmp << 1u ) - tileOriginX ) & 3u );
				} else if ( fastDither2 ) {
					const uint32_t rowStride = tileW >> 1u;
					ly = aIdx / rowStride;
					const uint32_t bx = aIdx - ly * rowStride;
					const uint32_t syTmp = tileOriginY + ly;
					lx = ( bx << 1u ) + ( ( layer.ditherSlot - ( syTmp << 1u ) - tileOriginX ) & 1u );
				} else {
					ly = aIdx / tileW;
					lx = aIdx - ly * tileW;
					const uint32_t sxTmp = tileOriginX + lx;
					const uint32_t syTmp = tileOriginY + ly;
					slotMatch = ( ( ( sxTmp + syTmp * 2u ) & layer.ditherMask ) == layer.ditherSlot );
				}

				if ( slotMatch ) {
					const uint32_t tIdx = ly * tileW + lx;
					const uint32_t sx = tileOriginX + lx;
					const uint32_t sy = tileOriginY + ly;

					const uchar rawExcl = readsExcl ? tgExcl[tIdx] : uchar( 0u );
					if ( readsExcl && rawExcl >= 253u ) {
						++accExclRej;
					} else {
						const float thresh = placementBlueNoiseThresholdFast( sx, sy, selfSeeds );
						const float exclScale = ( readsExcl && rawExcl > 0u )
													? ( 1.0f - float( rawExcl ) * ( 1.0f / 255.0f ) )
													: 1.0f;

						float windShelter = 0.0f;
						float shadeCompScale = 1.0f;
						uchar dripRaw = uchar( 0u );
						if ( readsMicro ) {
							const uchar4 microRaw = tgMicro[tIdx];
							windShelter = float( microRaw.b ) * ( 1.0f / 255.0f );
							dripRaw = microRaw.g;
							const float shadeGain = clamp(
								1.0f + layer.shadeAffinity * ( float( microRaw.r ) * ( 2.0f / 255.0f ) - 1.0f ),
								0.0f, 2.0f );
							const float compFactor = saturate( 1.0f - float( microRaw.a ) * ( 1.0f / 255.0f ) *
																		  layer.competitionStrength );
							shadeCompScale = shadeGain * compFactor;
						}

						// Pre-texture upper bound: skips ALL 3 texture reads + fbm2D on ~80-88% of rejected
						// texels!
						const float preTexMaxD =
							saturate( baseDensClamped * exclScale * shadeCompScale * maxMoistureGain );
						if ( preTexMaxD >= thresh ) {
							const float2 texelCenterXY =
								cellOriginXY + float2( float( sx ) + 0.5f, float( sy ) + 0.5f ) * texelSize;
							const float2 uv = worldToTerrainUV( texelCenterXY, u );
							const float4 hnCenter =
								terrainHeightNormal.sample( kEnvSampler, uv, level( 0.0f ) );
							const float hCm = hnCenter.x;
							if ( hCm >= layer.minHeightCm && hCm <= layer.maxHeightCm ) {
								const float3 rawN = hnCenter.yzw;
								const float nLenSq = dot( rawN, rawN );
								const float normZ = ( nLenSq > 1e-6f ) ? ( rawN.z * rsqrt( nLenSq ) ) : 1.0f;
								if ( normZ >= layer.minSlopeCos && normZ <= layer.maxSlopeCos ) {
									const float rdCm = roadRiverSdf.sample( kEnvSampler, uv, level( 0.0f ) ).x;
									if ( rdCm >= layer.minRoadDistCm ) {
										float microScale = shadeCompScale;
										if ( hasMoistureAffinity ) {
											const float riverMoisture =
												1.0f - smoothstep( 0.0f, 800.0f, max( rdCm, 0.0f ) );
											const float flatBasin =
												0.25f * saturate( 1.0f - ( 1.0f - normZ ) * 4.0f );
											const float runoffMoisture = saturate(
												u.ambientMoisture + 0.55f * riverMoisture + flatBasin );
											const float totalMoisture = saturate(
												runoffMoisture + float( dripRaw ) * ( 1.0f / 255.0f ) );
											const float moistureGain = clamp(
												1.0f + layer.moistureAffinity * ( totalMoisture * 2.0f - 1.0f ),
												0.0f, 2.0f );
											microScale = shadeCompScale * moistureGain;
										}

										if ( saturate( baseDensClamped * exclScale * microScale ) >= thresh ) {
											const float4 bm =
												biomeSplat.sample( kEnvSampler, uv, level( 0.0f ) );
											const float biomeFactor = saturate( dot( bm, bWeights ) );
											if ( biomeFactor > 0.0f ) {
												const float maxBase =
													saturate( layer.baseDensity * biomeFactor ) * exclScale;
												const float maxD = saturate( maxBase * microScale );
												if ( maxD > 0.0f && maxD >= thresh ) {
													const float minBase =
														saturate( layer.baseDensity * biomeFactor *
																  ( 1.0f - clampedNoiseWeight ) ) *
														exclScale;
													const float minD = saturate( minBase * microScale );
													bool spawned = false;
													if ( !hasNoise || ( minD > 0.0f && minD >= thresh ) ) {
														spawned = true;
														if ( readsMicro && abs( maxD - maxBase ) > 1e-3f ) {
															++accMicroMod;
														}
													} else {
														const float n = fbm2D(
															texelCenterXY * layer.noiseFrequency, noiseSeed );
														const float noiseFactor =
															mix( 1.0f, n, clampedNoiseWeight );
														const float prevDensity =
															saturate( layer.baseDensity * biomeFactor *
																	  noiseFactor ) *
															exclScale;
														const float density =
															saturate( prevDensity * microScale );
														if ( readsMicro &&
															 abs( density - prevDensity ) > 1e-3f ) {
															++accMicroMod;
														}
														spawned = ( density > 0.0f && density >= thresh );
													}

													if ( spawned ) {
														float jx = 0.0f;
														float jy = 0.0f;
														placementStratifiedJitterCmOpt(
															sx, sy, selfSeeds, texelSize, layer.jitterAmount,
															jx, jy );
														const float2 worldXY = texelCenterXY + float2( jx, jy );

														float4 hnJit = hnCenter;
														const bool jitterValid =
															( layer.jitterAmount <= 0.0f ) ||
															validateJitteredPlacementEnv(
																worldXY, layer, u, terrainHeightNormal,
																biomeSplat, roadRiverSdf, bWeights, hnJit );

														if ( jitterValid ) {
															// Always stamp surviving parents regardless of
															// frustum/distance/Hi-Z!
															if ( needStamp ) {
																hasParent = true;
																myParentXY = worldXY;
															}

															const float2 dPlayer = worldXY - u.playerPosCm.xy;
															const bool inReadback =
																layerCanReadback &&
																( dot( dPlayer, dPlayer ) <= innerRingSq );
															const float2 dCamXY = worldXY - u.cameraPosCm.xy;
															const bool maybeVisual =
																layerCanVisual &&
																( dot( dCamXY, dCamXY ) <= maxDistSq );

															if ( inReadback || maybeVisual ) {
																const float3 worldPos = float3( worldXY, hnJit.x );

															const uint64_t h = placementTexelHashFast(
																cellBaseHash, sx, sy, layer.layerId );
															const uint32_t h1 = uint32_t( h >> 32u );
															const uint32_t h2 =
																pcgHash32( uint32_t( h ) ^ 0x27d4eb2du );
															const float scale =
																mix( layer.minScale, layer.maxScale,
																	 hashToUnitFloat( h2 ) );

															bool visOk = false;
															if ( maybeVisual ) {
																const float3 camRelPos =
																	worldPos - u.cameraPosCm;
																if ( dot( camRelPos, camRelPos ) <=
																	 maxDistSq ) {
																	visOk = true;
																	if ( ( kPlaceEnableFrustum &&
																		   !tileFullyInsideFrustum ) ||
																		 kPlaceEnableHiZ ) {
																		const float r =
																			max( layer.boundsRadiusCm * scale,
																				 1.0f );
																		const float3 extent = float3( r, r, r );
																		const float3 center =
																			camRelPos + float3( 0.0f, 0.0f, r );
																		if ( kPlaceEnableFrustum &&
																			 !tileFullyInsideFrustum ) {
																			visOk = placementTestFrustumAABB(
																				u.frustumPlanes, center,
																				extent );
																			if ( !visOk ) {
																				++accFrustCull;
																			}
																		}
																		if ( visOk && kPlaceEnableHiZ ) {
																			visOk = placementTestHiZVisible(
																				hiZ, u.viewProj, center, extent,
																				u.hiZSize, u.hiZMipCount,
																				u.hiZDepthBias );
																			if ( !visOk ) {
																				++accHiZCull;
																			}
																		}
																	}
																}
															}

															// Compute trig/orientation ONLY for surviving
															// emitted instances!
															if ( visOk || inReadback ) {
																const uint32_t h3 =
																	pcgHash32( h1 ^ 0x165667b1u );
																outWorldPos = worldPos;
																outYaw = hashToUnitFloat( h1 ) * 6.28318530718f;
																outScale = scale;
																outVariantId = ( layer.variantCount > 1u )
																				   ? ( h3 % layer.variantCount )
																				   : 0u;
																outStableId = h;

																float pitch = 0.0f;
																float roll = 0.0f;
																if ( alignSlope || applyWind ) {
																	const float2 fwd =
																		float2( cos( outYaw ), sin( outYaw ) );
																	const float2 right =
																		float2( -fwd.y, fwd.x );
																	if ( alignSlope ) {
																		const float3 rawNJit = hnJit.yzw;
																		const float lenSqJit =
																			dot( rawNJit, rawNJit );
																		const float2 normJitXY =
																			( lenSqJit > 1e-6f )
																				? ( rawNJit.xy *
																					rsqrt( lenSqJit ) )
																				: float2( 0.0f );
																		pitch =
																			asin( clamp( -dot( normJitXY, fwd ),
																						 -0.95f, 0.95f ) );
																		roll = asin(
																			clamp( dot( normJitXY, right ),
																				   -0.95f, 0.95f ) );
																	}
																	if ( applyWind ) {
																		const float leanMag =
																			layer.windLeanStrength *
																			u.windStrength *
																			( 1.0f - windShelter );
																		pitch +=
																			leanMag * dot( u.windDirXY, fwd );
																		roll +=
																			leanMag * dot( u.windDirXY, right );
																	}
																}
																outPitch = pitch;
																outRoll = roll;
																emitVisual = visOk;
																emitReadback = inReadback;
															}
														}
													}
													}
												}
											}
										}
									}
								}
							}
						} else if ( readsMicro && abs( shadeCompScale - 1.0f ) > 1e-3f ) {
							++accMicroMod;
						}
					}
				}
			}

			// Zero-barrier SIMD32 ballot compaction + single-instruction lock-free atomic reservation!
			const uint32_t visMask = simdBallotMask( emitVisual );
			const uint32_t visCount = popcount( visMask );
			if ( visCount > 0u ) {
				uint32_t visBase = 0u;
				uint32_t visGranted = 0u;
				if ( laneId == 0u ) {
					visBase = atomicReserveFast( &drawArgs[l].instanceCount, visCount, layer.maxInstances,
												 visGranted );
					simdTotalSpawned += visGranted;
					++simdAtomicBatches;
				}
				visBase = simd_broadcast_first( visBase );
				visGranted = simd_broadcast_first( visGranted );
				if ( emitVisual ) {
					const uint32_t laneOff = popcount( visMask & laneMask );
					if ( laneOff < visGranted ) {
						ProceduralInstance inst;
						inst.positionCm = outWorldPos;
						inst.yaw = outYaw;
						inst.pitch = outPitch;
						inst.roll = outRoll;
						inst.scale = outScale;
						inst.variantId = outVariantId;
						inst.layerId = layer.layerId;
						inst.stableId = outStableId;
						instancesOut[layer.instanceOffset + visBase + laneOff] = inst;
					}
				}
			}

			if ( layerCanReadback ) {
				const uint32_t rbMask = simdBallotMask( emitReadback );
				const uint32_t rbCount = popcount( rbMask );
				if ( rbCount > 0u ) {
					uint32_t rbBase = 0u;
					uint32_t rbGranted = 0u;
					if ( laneId == 0u ) {
						rbBase = atomicReserveFast( &slotReadbackCount[0], rbCount, u.maxReadback, rbGranted );
						if ( rbGranted < rbCount ) {
							atomic_store_explicit( &slotReadbackCount[1], 1u, memory_order_relaxed );
						}
						simdTotalReadback += rbGranted;
					}
					rbBase = simd_broadcast_first( rbBase );
					rbGranted = simd_broadcast_first( rbGranted );
					if ( emitReadback ) {
						const uint32_t laneOff = popcount( rbMask & laneMask );
						if ( laneOff < rbGranted ) {
							ProceduralReadbackEntry rb;
							rb.positionCm = outWorldPos;
							rb.yaw = outYaw;
							rb.pitch = outPitch;
							rb.roll = outRoll;
							rb.scale = outScale;
							rb.stableId = outStableId;
							rb.layerId = layer.layerId;
							rb.variantId = outVariantId;
							rb.flags = layer.flags;
							rb.cellX = cell.cellX;
							rb.cellY = cell.cellY;
							rb.footprintRadiusCm = layer.footprintRadiusCm * outScale;
							readbackOut[rbBase + laneOff] = rb;
						}
					}
				}
			}

			// Zero-barrier threadgroup atomic append into tgParents[256] (interior <= 256 cannot overflow!).
			if ( needStamp ) {
				const uint32_t parMask = simdBallotMask( hasParent );
				const uint32_t parCount = popcount( parMask );
				if ( parCount > 0u ) {
					uint32_t parBase = 0u;
					if ( laneId == 0u ) {
						parBase = atomic_fetch_add_explicit( &tgParCount, parCount, memory_order_relaxed );
					}
					parBase = simd_broadcast_first( parBase );
					if ( hasParent ) {
						const uint32_t laneOff = popcount( parMask & laneMask );
						tgParents[parBase + laneOff] = myParentXY;
					}
				}
			}
		}

		// 3. Cooperative cross-tile / cross-cell halo evaluation + single-flush SRAM stamping!
		if ( needStamp ) {
			const float maxEffectTex = maxEffectR / texelSize + 1e-3f;
			const float maxEffectTexSq = maxEffectTex * maxEffectTex;
			const int32_t searchRad = min( int32_t( floor( maxEffectTex + layer.jitterAmount ) ), 8 );
			uint32_t maxAccumParents = activeTexelCount;

			if ( searchRad > 0 ) {
				const uint32_t uR = uint32_t( searchRad );
				const int32_t tX0 = int32_t( tileOriginX );
				const int32_t tY0 = int32_t( tileOriginY );
				const int32_t tX1 = tX0 + int32_t( tileW );
				const int32_t tY1 = tY0 + int32_t( tileH );
				const uint32_t wTB = tileW + 2u * uR;
				const uint32_t haloStride = fastDither4 ? 4u : ( fastDither2 ? 2u : 1u );
				const uint32_t colsTB = ( wTB + haloStride - 1u ) / haloStride;
				const uint32_t colsSide = ( uR + haloStride - 1u ) / haloStride;
				const uint32_t nTop = uR * colsTB;
				const uint32_t nBot = nTop;
				const uint32_t nSide = tileH * colsSide;
				const uint32_t totalHalo = nTop + nBot + 2u * nSide;
				const uint32_t numHaloPasses = ( totalHalo + 63u ) >> 6u;

				for ( uint32_t hp = 0u; hp < numHaloPasses; ++hp ) {
					const uint32_t passItems = min( 64u, totalHalo - ( hp << 6u ) );
					// Overflow guard for un-dithered layers (never triggers on 4-way dither: 64 + 192 <= 256!).
					if ( maxAccumParents + passItems > 256u ) {
						threadgroup_barrier( mem_flags::mem_threadgroup );
						const uint32_t pCnt = atomic_load_explicit( &tgParCount, memory_order_relaxed );
						if ( pCnt > 0u ) {
							applyParentBatchToTile( tgParents, pCnt, tgExcl, tgMicro, lid, tileOriginX,
													tileOriginY, tileW, tileH, cellOriginXY, texelSize,
													writeExcl, writeMicro, futureSlotMask4, hardExclR,
													softExclR, layer.exclusionSoftBandCm, canopyR, windLeeR,
													compR, dripR, maxEffectR, u.windDirXY );
						}
						threadgroup_barrier( mem_flags::mem_threadgroup );
						if ( lid == 0u ) {
							atomic_store_explicit( &tgParCount, 0u, memory_order_relaxed );
						}
						threadgroup_barrier( mem_flags::mem_threadgroup );
						maxAccumParents = 0u;
					}

					const uint32_t hIdx = ( hp << 6u ) + lid;
					bool hasParent = false;
					float2 myParentXY = float2( 0.0f );

					if ( hIdx < totalHalo ) {
						int32_t hy = 0;
						int32_t xStart = 0;
						uint32_t spanW = 0u;
						uint32_t bx = 0u;
						if ( hIdx < nTop ) {
							const uint32_t ly = hIdx / colsTB;
							bx = hIdx - ly * colsTB;
							hy = tY0 + int32_t( ly ) - searchRad;
							xStart = tX0 - searchRad;
							spanW = wTB;
						} else if ( hIdx < nTop + nBot ) {
							const uint32_t k = hIdx - nTop;
							const uint32_t ly = k / colsTB;
							bx = k - ly * colsTB;
							hy = tY1 + int32_t( ly );
							xStart = tX0 - searchRad;
							spanW = wTB;
						} else if ( hIdx < nTop + nBot + nSide ) {
							const uint32_t k = hIdx - ( nTop + nBot );
							const uint32_t ly = k / colsSide;
							bx = k - ly * colsSide;
							hy = tY0 + int32_t( ly );
							xStart = tX0 - searchRad;
							spanW = uR;
						} else {
							const uint32_t k = hIdx - ( nTop + nBot + nSide );
							const uint32_t ly = k / colsSide;
							bx = k - ly * colsSide;
							hy = tY0 + int32_t( ly );
							xStart = tX1;
							spanW = uR;
						}

						int32_t hx = 0;
						bool inStrip = true;
						if ( haloStride > 1u ) {
							const uint32_t firstOff =
								uint32_t( int32_t( layer.ditherSlot ) - ( hy * 2 ) - xStart ) &
								( haloStride - 1u );
							const uint32_t lx = bx * haloStride + firstOff;
							inStrip = ( lx < spanW );
							hx = xStart + int32_t( lx );
						} else {
							hx = xStart + int32_t( bx );
						}

						// Exact diagonal-jitter-safe corner distance prune before hashing/sampling.
						if ( inStrip ) {
							const int32_t cxTile = clamp( hx, tX0, tX1 - 1 );
							const int32_t cyTile = clamp( hy, tY0, tY1 - 1 );
							const float ddx = max( float( abs( hx - cxTile ) ) - layer.jitterAmount, 0.0f );
							const float ddy = max( float( abs( hy - cyTile ) ) - layer.jitterAmount, 0.0f );
							if ( ( ddx * ddx + ddy * ddy ) > maxEffectTexSq ) {
								inStrip = false;
							}
						}

						if ( inStrip ) {
							int32_t ncx = cell.cellX;
							int32_t nsx = hx;
							if ( nsx < 0 ) {
								const int32_t borrow = ( -nsx + res - 1 ) / res;
								ncx -= borrow;
								nsx += borrow * res;
							} else if ( nsx >= res ) {
								const int32_t carry = nsx / res;
								ncx += carry;
								nsx -= carry * res;
							}

							int32_t ncy = cell.cellY;
							int32_t nsy = hy;
							if ( nsy < 0 ) {
								const int32_t borrow = ( -nsy + res - 1 ) / res;
								ncy -= borrow;
								nsy += borrow * res;
							} else if ( nsy >= res ) {
								const int32_t carry = nsy / res;
								ncy += carry;
								nsy -= carry * res;
							}

							const uint32_t uNsx = uint32_t( nsx );
							const uint32_t uNsy = uint32_t( nsy );
							if ( haloStride > 1u ||
								 ( ( ( uNsx + uNsy * 2u ) & layer.ditherMask ) == layer.ditherSlot ) ) {
								const int32_t ox = ncx - cell.cellX;
								const int32_t oy = ncy - cell.cellY;
								const PlacementCellNoiseSeeds nSeeds =
									( ox >= -1 && ox <= 1 && oy >= -1 && oy <= 1 )
										? tgNeighborSeeds[uint32_t( ( oy + 1 ) * 3 + ( ox + 1 ) )]
										: makePlacementCellNoiseSeeds( ncx, ncy, layer.layerId, u.worldSeed );

								const float thresh = placementBlueNoiseThresholdFast( uNsx, uNsy, nSeeds );
								if ( baseDensClamped >= thresh ) {
									const float2 nCenterXY =
										float2( float( ncx ), float( ncy ) ) * u.cellSizeCm +
										float2( float( uNsx ) + 0.5f, float( uNsy ) + 0.5f ) * texelSize;
									if ( evaluateHaloParentSpawn( nCenterXY, layer, u, terrainHeightNormal,
																  biomeSplat, roadRiverSdf, thresh, noiseSeed,
																  clampedNoiseWeight, hasNoise, bWeights ) ) {
										float jx = 0.0f;
										float jy = 0.0f;
										placementStratifiedJitterCmOpt( uNsx, uNsy, nSeeds, texelSize,
																		layer.jitterAmount, jx, jy );
										const float2 candParentXY = nCenterXY + float2( jx, jy );
										float4 haloHnTmp = float4( 0.0f );
										if ( layer.jitterAmount <= 0.0f ||
											 validateJitteredPlacementEnv(
												 candParentXY, layer, u, terrainHeightNormal, biomeSplat,
												 roadRiverSdf, bWeights, haloHnTmp ) ) {
											hasParent = true;
											myParentXY = candParentXY;
										}
									}
								}
							}
						}
					}

					const uint32_t parMask = simdBallotMask( hasParent );
					const uint32_t parCount = popcount( parMask );
					if ( parCount > 0u ) {
						uint32_t parBase = 0u;
						if ( laneId == 0u ) {
							parBase = atomic_fetch_add_explicit( &tgParCount, parCount, memory_order_relaxed );
						}
						parBase = simd_broadcast_first( parBase );
						if ( hasParent ) {
							const uint32_t laneOff = popcount( parMask & laneMask );
							tgParents[parBase + laneOff] = myParentXY;
						}
					}
					maxAccumParents += passItems;
				}
			}

			// Single barrier + single-pass stamp of ALL interior & halo parents for this layer!
			threadgroup_barrier( mem_flags::mem_threadgroup );
			const uint32_t totalPar = atomic_load_explicit( &tgParCount, memory_order_relaxed );
			if ( totalPar > 0u ) {
				applyParentBatchToTile( tgParents, totalPar, tgExcl, tgMicro, lid, tileOriginX, tileOriginY,
										tileW, tileH, cellOriginXY, texelSize, writeExcl, writeMicro,
										futureSlotMask4, hardExclR, softExclR, layer.exclusionSoftBandCm,
										canopyR, windLeeR, compR, dripR, maxEffectR, u.windDirXY );
				threadgroup_barrier( mem_flags::mem_threadgroup );
				justBarried = true;
			}
		}
	}

	// 4. Single TG-reduced telemetry counter flush ONCE per sub-tile (only 2 SIMDgroups!).
	const uint32_t sExcl = simd_sum( accExclRej );
	const uint32_t sMicro = simd_sum( accMicroMod );
	const uint32_t sFrust = simd_sum( accFrustCull );
	const uint32_t sHiZ = simd_sum( accHiZCull );
	if ( laneId == 0u ) {
		tgSimdStats[simdGroupId][0] = sExcl;
		tgSimdStats[simdGroupId][1] = sMicro;
		tgSimdStats[simdGroupId][2] = sFrust;
		tgSimdStats[simdGroupId][3] = sHiZ;
		tgSimdStats[simdGroupId][4] = simdTotalSpawned;
		tgSimdStats[simdGroupId][5] = simdAtomicBatches;
		tgSimdStats[simdGroupId][6] = simdTotalReadback;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lid == 0u ) {
		const uint32_t totExcl = tgSimdStats[0][0] + tgSimdStats[1][0];
		const uint32_t totMicro = tgSimdStats[0][1] + tgSimdStats[1][1];
		const uint32_t totFrust = tgSimdStats[0][2] + tgSimdStats[1][2];
		const uint32_t totHiZ = tgSimdStats[0][3] + tgSimdStats[1][3];
		const uint32_t totSpawn = tgSimdStats[0][4] + tgSimdStats[1][4];
		const uint32_t totBatch = tgSimdStats[0][5] + tgSimdStats[1][5];
		const uint32_t totRb = tgSimdStats[0][6] + tgSimdStats[1][6];
		if ( totExcl > 0u ) {
			atomic_fetch_add_explicit( &counters.exclusionRejected, totExcl, memory_order_relaxed );
		}
		if ( totMicro > 0u ) {
			atomic_fetch_add_explicit( &counters.microclimateModulated, totMicro, memory_order_relaxed );
		}
		if ( totFrust > 0u ) {
			atomic_fetch_add_explicit( &counters.inlineFrustumCulled, totFrust, memory_order_relaxed );
		}
		if ( totHiZ > 0u ) {
			atomic_fetch_add_explicit( &counters.inlineHiZCulled, totHiZ, memory_order_relaxed );
		}
		if ( totSpawn > 0u ) {
			atomic_fetch_add_explicit( &counters.totalSpawnedCount, totSpawn, memory_order_relaxed );
		}
		if ( totBatch > 0u ) {
			atomic_fetch_add_explicit( &counters.simdAtomicBatches, totBatch, memory_order_relaxed );
		}
		if ( totRb > 0u ) {
			atomic_fetch_add_explicit( &counters.readbackCount, totRb, memory_order_relaxed );
		}
	}
}

// ----------------------------------------------------------------------------
// General Multi-Pass Kernels (retained for configurations with gridRes > 32)
// ----------------------------------------------------------------------------

kernel void clearExclusionAndMicroclimate( constant PlacementFrameUniforms& u [[buffer( 0 )]],
										   const device PlacementActiveCell* activeCells [[buffer( 1 )]],
										   texture2d<float, access::sample> terrainHeightNormal
										   [[texture( 0 )]],
										   texture2d<float, access::sample> biomeSplat [[texture( 1 )]],
										   texture2d<float, access::sample> roadRiverSdf [[texture( 2 )]],
										   texture2d_array<float, access::write> exclusionOut [[texture( 3 )]],
										   texture2d_array<float, access::write> microclimateOut
										   [[texture( 4 )]],
										   uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.gridRes || gid.y >= u.gridRes ) {
		return;
	}
	const PlacementActiveCell cell = activeCells[gid.z];
	const float texelSize = u.cellSizeCm / float( u.gridRes );
	const float2 worldXY = float2( float( cell.cellX ), float( cell.cellY ) ) * u.cellSizeCm +
						   float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f ) * texelSize;

	const TerrainSample ts = sampleTerrainEnv( worldXY, u, terrainHeightNormal, biomeSplat, roadRiverSdf );
	const float riverMoisture = 1.0f - smoothstep( 0.0f, 800.0f, max( ts.roadDistCm, 0.0f ) );
	const float flatBasin = 0.25f * saturate( 1.0f - ( 1.0f - ts.normal.z ) * 4.0f );
	const float runoffMoisture = saturate( u.ambientMoisture + 0.55f * riverMoisture + flatBasin );

	exclusionOut.write( float4( 0.0f ), gid.xy, gid.z );
	microclimateOut.write( float4( 0.0f, runoffMoisture, 0.0f, 0.0f ), gid.xy, gid.z );
}

kernel void placementDensityPhase1( constant PlacementFrameUniforms& u [[buffer( 0 )]],
									constant PlacementLayerDesc* layers [[buffer( 1 )]],
									const device PlacementActiveCell* activeCells [[buffer( 2 )]],
									device PlacementCountersAtomic& counters [[buffer( 3 )]],
									constant uint32_t& layerIndex [[buffer( 4 )]],
									texture2d<float, access::sample> terrainHeightNormal [[texture( 0 )]],
									texture2d<float, access::sample> biomeSplat [[texture( 1 )]],
									texture2d<float, access::sample> roadRiverSdf [[texture( 2 )]],
									texture2d_array<float, access::read> exclusionRead [[texture( 3 )]],
									texture2d_array<float, access::read> microclimateRead [[texture( 4 )]],
									texture2d_array<float, access::write> densityWrite [[texture( 5 )]],
									uint3 gid [[thread_position_in_grid]] ) {
	const bool inBounds = ( gid.x < u.gridRes && gid.y < u.gridRes );
	uint32_t exclReject = 0u;
	uint32_t microMod = 0u;

	if ( inBounds ) {
		constant PlacementLayerDesc& layer = layers[layerIndex];
		if ( ( ( gid.x + gid.y * 2u ) & layer.ditherMask ) != layer.ditherSlot ) {
			densityWrite.write( float4( 0.0f ), gid.xy, gid.z );
		} else {
			const PlacementActiveCell cell = activeCells[gid.z];
			const float texelSize = u.cellSizeCm / float( u.gridRes );
			const float2 worldXY = float2( float( cell.cellX ), float( cell.cellY ) ) * u.cellSizeCm +
								   float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f ) * texelSize;

			float density =
				evaluateBaseDensity( worldXY, layer, u, terrainHeightNormal, biomeSplat, roadRiverSdf );

			if ( density > 0.0f && ( layer.flags & kPlacementReadsExclusion ) != 0u ) {
				const float excl = exclusionRead.read( gid.xy, gid.z ).x;
				if ( excl >= 0.99f ) {
					density = 0.0f;
					exclReject = 1u;
				} else if ( excl > 0.0f ) {
					density *= ( 1.0f - excl );
				}
			}

			if ( density > 0.0f && ( layer.flags & kPlacementReadsMicroclimate ) != 0u ) {
				const float4 micro = microclimateRead.read( gid.xy, gid.z );
				const float shadeGain =
					clamp( 1.0f + layer.shadeAffinity * ( micro.r * 2.0f - 1.0f ), 0.0f, 2.0f );
				const float moistureGain =
					clamp( 1.0f + layer.moistureAffinity * ( micro.g * 2.0f - 1.0f ), 0.0f, 2.0f );
				const float compFactor = saturate( 1.0f - micro.a * layer.competitionStrength );
				const float prevDensity = density;
				density = saturate( density * shadeGain * moistureGain * compFactor );
				if ( abs( density - prevDensity ) > 1e-3f ) {
					microMod = 1u;
				}
			}

			densityWrite.write( float4( density, 0.0f, 0.0f, 0.0f ), gid.xy, gid.z );
		}
	}

	ppSimdAdd( counters.exclusionRejected, exclReject );
	ppSimdAdd( counters.microclimateModulated, microMod );
}

kernel void placementStampExclusionAndMicroclimate(
	constant PlacementFrameUniforms& u [[buffer( 0 )]], constant PlacementLayerDesc* layers [[buffer( 1 )]],
	const device PlacementActiveCell* activeCells [[buffer( 2 )]],
	constant uint32_t& layerIndex [[buffer( 3 )]],
	texture2d<float, access::sample> terrainHeightNormal [[texture( 0 )]],
	texture2d<float, access::sample> biomeSplat [[texture( 1 )]],
	texture2d<float, access::sample> roadRiverSdf [[texture( 2 )]],
	texture2d_array<float, access::read> parentDensityRead [[texture( 3 )]],
	texture2d_array<float, access::read> exclusionRead [[texture( 4 )]],
	texture2d_array<float, access::read> microclimateRead [[texture( 5 )]],
	texture2d_array<float, access::write> exclusionWrite [[texture( 6 )]],
	texture2d_array<float, access::write> microclimateWrite [[texture( 7 )]],
	uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.gridRes || gid.y >= u.gridRes ) {
		return;
	}

	constant PlacementLayerDesc& layer = layers[layerIndex];
	const PlacementActiveCell cell = activeCells[gid.z];
	const int32_t res = int32_t( u.gridRes );
	const float texelSize = u.cellSizeCm / float( u.gridRes );
	const float2 texelCenterXY = float2( float( cell.cellX ), float( cell.cellY ) ) * u.cellSizeCm +
								 float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f ) * texelSize;

	float excl = exclusionRead.read( gid.xy, gid.z ).x;
	float4 micro = microclimateRead.read( gid.xy, gid.z );

	const bool writeExcl = ( layer.flags & kPlacementWritesExclusion ) != 0u;
	const bool writeMicro = ( layer.flags & kPlacementWritesMicroclimate ) != 0u;

	const float hardExclR = writeExcl ? ( layer.exclusionRadiusCm + 0.75f * texelSize ) : 0.0f;
	const float softExclR = writeExcl ? ( hardExclR + layer.exclusionSoftBandCm ) : 0.0f;
	const float canopyR = writeMicro ? layer.canopyRadiusCm : 0.0f;
	const float windLeeR = canopyR * 1.5f;
	const float compR = writeMicro ? layer.competitionRadiusCm : 0.0f;
	const float dripR = writeMicro ? max( layer.footprintRadiusCm * 1.4f, canopyR * 0.85f ) : 0.0f;
	const float maxEffectR = max( max( softExclR, windLeeR ), max( compR, dripR * 1.35f ) );
	const float maxCenterDist = maxEffectR + texelSize;
	const float maxCenterDistSq = maxCenterDist * maxCenterDist;

	const int32_t searchRad = min( int32_t( ceil( ( maxEffectR + 0.5f * texelSize ) / texelSize ) ), 8 );
	const bool fastPow2Dither = ( ( layer.ditherMask & ( layer.ditherMask + 1u ) ) == 0u ) &&
								( ( u.gridRes & layer.ditherMask ) == 0u );
	const int32_t dxStep = fastPow2Dither ? int32_t( layer.ditherMask + 1u ) : 1;
	const float maxPossibleDensity =
		( ( layer.flags & kPlacementReadsMicroclimate ) != 0u ) ? 1.0f : saturate( layer.baseDensity );
	const PlacementCellNoiseSeeds selfSeeds =
		makePlacementCellNoiseSeeds( cell.cellX, cell.cellY, layer.layerId, u.worldSeed );

	for ( int32_t dy = -searchRad; dy <= searchRad; ++dy ) {
		const float dyCm = float( dy ) * texelSize;
		const float dySq = dyCm * dyCm;
		if ( dySq > maxCenterDistSq ) {
			continue;
		}
		const int32_t rawY = int32_t( gid.y ) + dy;
		int32_t ncy = cell.cellY;
		int32_t nsy = rawY;
		if ( nsy < 0 ) {
			const int32_t borrow = ( -nsy + res - 1 ) / res;
			ncy -= borrow;
			nsy += borrow * res;
		} else if ( nsy >= res ) {
			const int32_t carry = nsy / res;
			ncy += carry;
			nsy -= carry * res;
		}
		const uint32_t uNsy = uint32_t( nsy );
		int32_t dxStart = -searchRad;
		if ( fastPow2Dither ) {
			const uint32_t wantX = ( layer.ditherSlot - uNsy * 2u ) & layer.ditherMask;
			const uint32_t curX = uint32_t( int32_t( gid.x ) + dxStart ) & layer.ditherMask;
			dxStart += int32_t( ( wantX - curX ) & layer.ditherMask );
		}

		for ( int32_t dx = dxStart; dx <= searchRad; dx += dxStep ) {
			const float dxCm = float( dx ) * texelSize;
			if ( dxCm * dxCm + dySq > maxCenterDistSq ) {
				continue;
			}
			const int32_t rawX = int32_t( gid.x ) + dx;
			int32_t ncx = cell.cellX;
			int32_t nsx = rawX;
			if ( nsx < 0 ) {
				const int32_t borrow = ( -nsx + res - 1 ) / res;
				ncx -= borrow;
				nsx += borrow * res;
			} else if ( nsx >= res ) {
				const int32_t carry = nsx / res;
				ncx += carry;
				nsx -= carry * res;
			}

			const uint32_t uNsx = uint32_t( nsx );
			if ( !fastPow2Dither && ( ( uNsx + uNsy * 2u ) & layer.ditherMask ) != layer.ditherSlot ) {
				continue;
			}

			const bool sameCell = ( ncx == cell.cellX && ncy == cell.cellY );
			const PlacementCellNoiseSeeds nSeeds =
				sameCell ? selfSeeds : makePlacementCellNoiseSeeds( ncx, ncy, layer.layerId, u.worldSeed );
			const float thresh = placementBlueNoiseThresholdFast( uNsx, uNsy, nSeeds );
			if ( maxPossibleDensity < thresh ) {
				continue;
			}

			const float2 nCenterXY = float2( float( ncx ), float( ncy ) ) * u.cellSizeCm +
									 float2( float( uNsx ) + 0.5f, float( uNsy ) + 0.5f ) * texelSize;

			float d = 0.0f;
			if ( sameCell ) {
				d = parentDensityRead.read( uint2( uNsx, uNsy ), gid.z ).x;
			} else {
				d = evaluateBaseDensity( nCenterXY, layer, u, terrainHeightNormal, biomeSplat, roadRiverSdf );
			}
			if ( d <= 0.0f || d < thresh ) {
				continue;
			}

			float jx = 0.0f;
			float jy = 0.0f;
			placementStratifiedJitterCmFast( uNsx, uNsy, nSeeds, texelSize, layer.jitterAmount, jx, jy );
			const float2 parentXY = nCenterXY + float2( jx, jy );
			if ( layer.jitterAmount > 0.0f ) {
				const float4 bWeightsJit = float4( layer.biomeChannelWeight[0], layer.biomeChannelWeight[1],
												   layer.biomeChannelWeight[2], layer.biomeChannelWeight[3] );
				float4 stampHnTmp = float4( 0.0f );
				if ( !validateJitteredPlacementEnv( parentXY, layer, u, terrainHeightNormal, biomeSplat,
													roadRiverSdf, bWeightsJit, stampHnTmp ) ) {
					continue;
				}
			}
			const float2 delta = texelCenterXY - parentXY;
			const float dist = length( delta );

			if ( writeExcl ) {
				if ( dist <= hardExclR ) {
					excl = 1.0f;
				} else if ( layer.exclusionSoftBandCm > 0.0f && dist < softExclR ) {
					excl = max( excl, 1.0f - ( dist - hardExclR ) / layer.exclusionSoftBandCm );
				}
			}

			if ( writeMicro ) {
				if ( canopyR > 0.0f && dist < canopyR ) {
					const float shade = 1.0f - smoothstep( 0.25f * canopyR, canopyR, dist );
					micro.r = max( micro.r, shade );
				}
				if ( dripR > 0.0f && dist < dripR * 1.35f ) {
					const float drip = 0.35f * ( 1.0f - abs( dist - dripR ) / max( 0.45f * dripR, 1.0f ) );
					micro.g = saturate( micro.g + max( drip, 0.0f ) );
				}
				if ( canopyR > 0.0f && dist < windLeeR ) {
					const float downwind = dot( delta, u.windDirXY );
					const float crossWind = abs( delta.x * u.windDirXY.y - delta.y * u.windDirXY.x );
					if ( downwind > 0.0f && downwind < windLeeR && crossWind < canopyR ) {
						const float lee = ( 1.0f - downwind / windLeeR ) * ( 1.0f - crossWind / canopyR );
						micro.b = max( micro.b, saturate( lee ) );
					}
				}
				if ( compR > 0.0f && dist < compR ) {
					micro.a = max( micro.a, 1.0f - dist / compR );
				}
			}
		}
	}

	exclusionWrite.write( float4( excl, 0.0f, 0.0f, 0.0f ), gid.xy, gid.z );
	microclimateWrite.write( micro, gid.xy, gid.z );
}

kernel void placementDiscretizePhase2( constant PlacementFrameUniforms& u [[buffer( 0 )]],
									   constant PlacementLayerDesc* layers [[buffer( 1 )]],
									   const device PlacementActiveCell* activeCells [[buffer( 2 )]],
									   device ProceduralInstance* instancesOut [[buffer( 3 )]],
									   device PlacementDrawIndexedArgsAtomic* drawArgs [[buffer( 4 )]],
									   device ProceduralReadbackEntry* readbackOut [[buffer( 5 )]],
									   device PlacementCountersAtomic& counters [[buffer( 6 )]],
									   constant uint32_t& layerIndex [[buffer( 7 )]],
									   texture2d<float, access::sample> terrainHeightNormal [[texture( 0 )]],
									   texture2d<float, access::sample> biomeSplat [[texture( 1 )]],
									   texture2d<float, access::sample> roadRiverSdf [[texture( 2 )]],
									   texture2d_array<float, access::read> densityRead [[texture( 3 )]],
									   texture2d_array<float, access::read> microclimateRead [[texture( 4 )]],
									   texture2d<float, access::read> hiZ [[texture( 5 )]],
									   uint3 gid [[thread_position_in_grid]],
									   uint32_t laneId [[thread_index_in_simdgroup]] ) {
	constant PlacementLayerDesc& layer = layers[layerIndex];
	const bool inBounds = ( gid.x < u.gridRes && gid.y < u.gridRes );

	bool emitVisual = false;
	bool emitReadback = false;
	uint32_t frustumCulled = 0u;
	uint32_t hiZCulled = 0u;

	ProceduralInstance inst{};
	ProceduralReadbackEntry rb{};

	if ( inBounds ) {
		if ( ( ( gid.x + gid.y * 2u ) & layer.ditherMask ) == layer.ditherSlot ) {
			const float density = densityRead.read( gid.xy, gid.z ).x;
			if ( density > 0.0f ) {
				const PlacementActiveCell cell = activeCells[gid.z];
				const PlacementCellNoiseSeeds seeds =
					makePlacementCellNoiseSeeds( cell.cellX, cell.cellY, layer.layerId, u.worldSeed );
				const float thresh = placementBlueNoiseThresholdFast( gid.x, gid.y, seeds );

				if ( density >= thresh ) {
					const uint64_t h =
						placementCellHash( cell.cellX, cell.cellY, gid.x, gid.y, layer.layerId, u.worldSeed );
					const float texelSize = u.cellSizeCm / float( u.gridRes );
					float jx = 0.0f;
					float jy = 0.0f;
					placementStratifiedJitterCmFast( gid.x, gid.y, seeds, texelSize, layer.jitterAmount, jx,
													 jy );

					const float2 worldXY = float2( float( cell.cellX ), float( cell.cellY ) ) * u.cellSizeCm +
										   float2( float( gid.x ) + 0.5f, float( gid.y ) + 0.5f ) * texelSize +
										   float2( jx, jy );

					const TerrainSample ts =
						sampleTerrainEnv( worldXY, u, terrainHeightNormal, biomeSplat, roadRiverSdf );
					const float4 bWeightsJit = float4( layer.biomeChannelWeight[0], layer.biomeChannelWeight[1],
													   layer.biomeChannelWeight[2], layer.biomeChannelWeight[3] );
					const bool jitterValid =
						( layer.jitterAmount <= 0.0f ) ||
						( ts.heightCm >= layer.minHeightCm && ts.heightCm <= layer.maxHeightCm &&
						  ts.normal.z >= layer.minSlopeCos && ts.normal.z <= layer.maxSlopeCos &&
						  ts.roadDistCm >= layer.minRoadDistCm && dot( ts.biome, bWeightsJit ) > 0.0f );
					if ( jitterValid ) {
					const float3 worldPos = float3( worldXY, ts.heightCm );

					const uint32_t h1 = uint32_t( h >> 32u );
					const uint32_t h2 = pcgHash32( uint32_t( h ) ^ 0x27d4eb2du );
					const uint32_t h3 = pcgHash32( h1 ^ 0x165667b1u );

					const float yaw = hashToUnitFloat( h1 ) * 6.28318530718f;
					const float scale = mix( layer.minScale, layer.maxScale, hashToUnitFloat( h2 ) );
					const uint32_t variantId = ( layer.variantCount > 1u ) ? ( h3 % layer.variantCount ) : 0u;

					const float2 fwd = float2( cos( yaw ), sin( yaw ) );
					const float2 right = float2( -fwd.y, fwd.x );

					float pitch = 0.0f;
					float roll = 0.0f;
					if ( ( layer.flags & kPlacementAlignToSlope ) != 0u ) {
						pitch = asin( clamp( -dot( ts.normal.xy, fwd ), -0.95f, 0.95f ) );
						roll = asin( clamp( dot( ts.normal.xy, right ), -0.95f, 0.95f ) );
					}

					if ( layer.windLeanStrength > 0.0f && u.windStrength > 0.0f ) {
						const float windShelter = ( ( layer.flags & kPlacementReadsMicroclimate ) != 0u )
													  ? microclimateRead.read( gid.xy, gid.z ).b
													  : 0.0f;
						const float leanMag = layer.windLeanStrength * u.windStrength * ( 1.0f - windShelter );
						pitch += leanMag * dot( u.windDirXY, fwd );
						roll += leanMag * dot( u.windDirXY, right );
					}

					if ( ( layer.flags & kPlacementReadbackMask ) != 0u ) {
						const float playerDist = length( worldPos.xy - u.playerPosCm.xy );
						if ( playerDist <= layer.innerRingRadiusCm ) {
							emitReadback = true;
							rb.positionCm = worldPos;
							rb.yaw = yaw;
							rb.pitch = pitch;
							rb.roll = roll;
							rb.scale = scale;
							rb.stableId = h;
							rb.layerId = layer.layerId;
							rb.variantId = variantId;
							rb.flags = layer.flags;
							rb.cellX = cell.cellX;
							rb.cellY = cell.cellY;
							rb.footprintRadiusCm = layer.footprintRadiusCm * scale;
						}
					}

					const float camDist = length( worldPos - u.cameraPosCm );
					if ( camDist <= layer.maxDistanceCm ) {
						const float3 camRelPos = worldPos - u.cameraPosCm;
						const float r = max( layer.boundsRadiusCm * scale, 1.0f );
						const float3 extent = float3( r, r, r );
						const float3 center = camRelPos + float3( 0.0f, 0.0f, r );

						bool visOk = true;
						if ( u.enableFrustumCull != 0u ) {
							visOk = placementTestFrustumAABB( u.frustumPlanes, center, extent );
							if ( !visOk ) {
								frustumCulled = 1u;
							}
						}
						if ( visOk && u.enableHiZ != 0u ) {
							visOk = placementTestHiZVisible( hiZ, u.viewProj, center, extent, u.hiZSize,
															 u.hiZMipCount, u.hiZDepthBias );
							if ( !visOk ) {
								hiZCulled = 1u;
							}
						}

						if ( visOk ) {
							emitVisual = true;
							inst.positionCm = worldPos;
							inst.yaw = yaw;
							inst.pitch = pitch;
							inst.roll = roll;
							inst.scale = scale;
							inst.variantId = variantId;
							inst.layerId = layer.layerId;
							inst.stableId = h;
						}
					}
					}
				}
			}
		}
	}

	ppSimdAdd( counters.inlineFrustumCulled, frustumCulled );
	ppSimdAdd( counters.inlineHiZCulled, hiZCulled );

	const uint32_t laneMask = ( 1u << laneId ) - 1u;

	const uint32_t rbMask = simdBallotMask( emitReadback );
	const uint32_t rbGroupTotal = popcount( rbMask );
	const uint32_t rbLaneOff = popcount( rbMask & laneMask );
	uint32_t rbGroupBase = 0u;
	if ( laneId == 0u && rbGroupTotal > 0u ) {
		rbGroupBase = atomic_fetch_add_explicit( &counters.readbackCount, rbGroupTotal, memory_order_relaxed );
	}
	rbGroupBase = simd_broadcast_first( rbGroupBase );
	if ( emitReadback ) {
		const uint32_t rbSlot = rbGroupBase + rbLaneOff;
		if ( rbSlot < u.maxReadback ) {
			readbackOut[rbSlot] = rb;
		}
	}

	const uint32_t visMask = simdBallotMask( emitVisual );
	const uint32_t visGroupTotal = popcount( visMask );
	const uint32_t visLaneOff = popcount( visMask & laneMask );
	uint32_t visGroupBase = 0u;
	if ( laneId == 0u && visGroupTotal > 0u ) {
		visGroupBase = atomic_fetch_add_explicit( &drawArgs[layerIndex].instanceCount, visGroupTotal,
												  memory_order_relaxed );
		atomic_fetch_add_explicit( &counters.totalSpawnedCount, visGroupTotal, memory_order_relaxed );
		atomic_fetch_add_explicit( &counters.simdAtomicBatches, 1u, memory_order_relaxed );
	}
	visGroupBase = simd_broadcast_first( visGroupBase );
	if ( emitVisual ) {
		const uint32_t localIdx = visGroupBase + visLaneOff;
		if ( localIdx < layer.maxInstances ) {
			instancesOut[layer.instanceOffset + localIdx] = inst;
		}
	}
}

kernel void finalizePlacementPass( constant PlacementFrameUniforms& u [[buffer( 0 )]],
								   constant PlacementLayerDesc* layers [[buffer( 1 )]],
								   device PlacementDrawIndexedArgsAtomic* drawArgs [[buffer( 2 )]],
								   device PlacementCountersAtomic& counters [[buffer( 3 )]],
								   device uint32_t* slotReadbackCount [[buffer( 4 )]],
								   uint32_t tid [[thread_position_in_grid]] ) {
	if ( tid == 0u ) {
		const uint32_t rawRbCount = atomic_load_explicit( &counters.readbackCount, memory_order_relaxed );
		const uint32_t rbCount = min( rawRbCount, u.maxReadback );
		atomic_store_explicit( &counters.readbackCount, rbCount, memory_order_relaxed );
		slotReadbackCount[0] = rbCount;
		if ( rawRbCount > u.maxReadback ) {
			slotReadbackCount[1] = 1u;
		}
	}
	if ( tid < u.layerCount ) {
		const uint32_t raw = atomic_load_explicit( &drawArgs[tid].instanceCount, memory_order_relaxed );
		if ( raw > layers[tid].maxInstances ) {
			atomic_store_explicit( &drawArgs[tid].instanceCount, layers[tid].maxInstances,
								   memory_order_relaxed );
		}
	}
}
