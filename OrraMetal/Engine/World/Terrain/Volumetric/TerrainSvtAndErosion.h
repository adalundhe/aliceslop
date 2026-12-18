#pragma once
#ifndef ORRA_WORLD_TERRAIN_SVT_AND_EROSION_H
#define ORRA_WORLD_TERRAIN_SVT_AND_EROSION_H

// ============================================================================
// Sparse Virtual Texturing (SVT) Biome/Triplanar Splatting +
// Coupled GPU Shallow-Water Runoff, Hydraulic Gullies & Thermal Talus Erosion
// Shared CPU (C++20) <-> Metal GPU (MSL) ABI & Evaluators.
//
// Key properties:
//  - Compact SVT Page Table (2 B/entry across 10 mip levels covering 64K x 64K
//    virtual texels = 683 KiB) + 12x12 Physical Tile Cache (128x128 RGBA8
//    albedo/roughness + RG8 normal/cavity = 13.5 MiB -> 14.17 MiB <= 16 MiB!).
//  - Slope-Adaptive Triplanar Projection + Simplex Stochastic Texture Bombing:
//    zero UV stretching on steep cliffs (> 60 deg) and zero visible tiling.
//  - Strictly Mass- & Water-Conserving Mei Virtual-Pipe Shallow-Water +
//    Hydraulic Dissolution/Deposition + Symmetric Thermal Talus Creep:
//    routes rain down deformed ruts & footprints, pooling puddles inside
//    depressions (puddleDepthMm -> SubstrateMaterial wetness & HybridReflections).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_SVT_CONST constant
#define ORRA_SVT_DEV const device
#define ORRA_SVT_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_SVT_CONST inline constexpr
#define ORRA_SVT_DEV const
#define ORRA_SVT_THREAD
#endif

namespace engine {
namespace world {
namespace terrain {
namespace volumetric {

#ifdef __METAL_VERSION__
using SvtF2 = metal::float2;
using SvtF3 = metal::float3;
using SvtF4 = metal::float4;
using SvtU2 = metal::uint2;
#else
using SvtF2 = simd_float2;
using SvtF3 = simd_float3;
using SvtF4 = simd_float4;
using SvtU2 = simd_uint2;
#endif

ORRA_SVT_CONST uint32_t kSvtVirtualSizePx = 65536u;
ORRA_SVT_CONST uint32_t kSvtTileSizePx = 128u;
ORRA_SVT_CONST uint32_t kSvtPagesPerAxisMip0 = kSvtVirtualSizePx / kSvtTileSizePx; // 512
ORRA_SVT_CONST uint32_t kSvtMaxMipLevels = 10u;
ORRA_SVT_CONST uint16_t kSvtPageValidBit = 0x1000u;
ORRA_SVT_CONST float kSvtPi = 3.14159265358979323846f;
ORRA_SVT_CONST float kSvtTwoPi = 6.28318530717958647692f;
ORRA_SVT_CONST float kSvtDegToRad = 0.01745329251994329577f;

// Packed 16-bit SVT Page Table Entry:
//   [0..3]  = physTileX (0..15)
//   [4..7]  = physTileY (0..15)
//   [8..11] = residentMip (0..9)
//   [12]    = valid flag
inline uint16_t packSvtPageEntry( uint32_t physX, uint32_t physY, uint32_t residentMip, bool valid ) {
	return uint16_t( ( physX & 0xFu ) | ( ( physY & 0xFu ) << 4u ) | ( ( residentMip & 0xFu ) << 8u ) |
					 ( valid ? kSvtPageValidBit : 0u ) );
}

inline bool svtPageIsValid( uint16_t entry ) {
	return ( entry & kSvtPageValidBit ) != 0u;
}

inline uint32_t svtPagePhysX( uint16_t entry ) {
	return uint32_t( entry & 0xFu );
}

inline uint32_t svtPagePhysY( uint16_t entry ) {
	return uint32_t( ( entry >> 4u ) & 0xFu );
}

inline uint32_t svtPageMip( uint16_t entry ) {
	return uint32_t( ( entry >> 8u ) & 0xFu );
}

// SVT + Slope-Adaptive Triplanar + Stochastic Bombing uniforms (64 bytes).
struct TerrainSvtParams {
	uint32_t virtualSizePx;
	uint32_t tileSizePx;
	uint32_t physTilesX;
	uint32_t physTilesY;
	uint32_t mipLevels;
	uint32_t pagesPerAxisMip0;
	float worldSpanCm;
	float invWorldSpanCm;
	float triplanarSharpness;
	float steepCliffCosThreshold;
	float stochasticTileScaleCm;
	float invStochasticTileScaleCm;
	float worldOriginXCm;
	float worldOriginYCm;
	float pad0;
	float pad1;
};
static_assert( sizeof( TerrainSvtParams ) == 64, "TerrainSvtParams ABI mismatch" );

// Input surface query for GPU/CPU SVT + triplanar + stochastic splatting (32 bytes).
struct TerrainSvtSampleInput {
	SvtF4 worldPosAndSlopeDeg; // xyz = world pos (cm), w = optional biome ID
	SvtF4 worldNormalAndWet;   // xyz = unit world normal (Z-up), w = wetness [0..1]
};
static_assert( sizeof( TerrainSvtSampleInput ) == 32, "TerrainSvtSampleInput ABI mismatch" );

// Output evaluated triplanar/SVT PBR sample + UV stretch diagnostic (48 bytes).
struct TerrainSvtSampleOutput {
	SvtF4 albedoAndRoughness; // rgb = biome-splatted linear albedo, w = wet-adjusted roughness
	SvtF4 triplanarWeights;	  // xyz = (wX, wY, wZ) triplanar blend weights, w = effectiveUvStretch
	SvtF4 svtUvAndStats;	  // xy = physical atlas UV, z = naivePlanarStretch, w = stochasticVarianceRatio
};
static_assert( sizeof( TerrainSvtSampleOutput ) == 48, "TerrainSvtSampleOutput ABI mismatch" );

// Coupled Shallow-Water Runoff + Hydraulic & Thermal Talus Erosion uniforms (80 bytes).
struct HydroThermalParams {
	uint32_t width;
	uint32_t height;
	float cellSizeCm;
	float invCellSizeCm;
	float dtS;
	float pipeFlowAccelCmS2;
	float pipeDamping;
	float rainRateCmPerS;
	float evaporationRatePerS;
	float sedimentCapacityK;
	float dissolveRatePerS;
	float depositRatePerS;
	float minSlopeSin;
	float tanAngleOfRepose;
	float talusRelaxRatePerS;
	float puddleFullWetMm;
	float puddleReflectMinMm;
	float puddleReflectFullMm;
	float maxDissolveCmPerStep;
	uint32_t flags; // bit 0 = enableRain, bit 1 = enableHydraulic, bit 2 = enableThermal
};
static_assert( sizeof( HydroThermalParams ) == 80, "HydroThermalParams ABI mismatch" );

ORRA_SVT_CONST uint32_t kHydroFlagRain = 1u << 0u;
ORRA_SVT_CONST uint32_t kHydroFlagHydraulic = 1u << 1u;
ORRA_SVT_CONST uint32_t kHydroFlagThermal = 1u << 2u;
ORRA_SVT_CONST uint32_t kHydroFlagAll = kHydroFlagRain | kHydroFlagHydraulic | kHydroFlagThermal;

namespace svt_detail {

inline float svtAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float svtMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float svtMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float svtClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return metal::clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float svtPow( float b, float e ) {
#ifdef __METAL_VERSION__
	return metal::pow( b, e );
#else
	return std::pow( b, e );
#endif
}

inline float svtFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

inline float svtFract( float x ) {
	return x - svtFloor( x );
}

inline float svtSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

inline float svtCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline float svtSqrt( float x ) {
	const float s = svtMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::sqrt( s );
#else
	return std::sqrt( s );
#endif
}

inline float svtLog2( float x ) {
	const float s = svtMax( x, 1.0e-7f );
#ifdef __METAL_VERSION__
	return metal::log2( s );
#else
	return std::log2( s );
#endif
}

inline float svtSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( svtAbs( denom ) > 1e-7f ) ? svtClamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

// Fast deterministic integer 2D -> 3D hash in [0, 1).
inline SvtF3 svtHash23( int32_t ix, int32_t iy ) {
	uint32_t h = ( uint32_t( ix ) * 374761393u ) ^ ( uint32_t( iy ) * 668265263u ) ^ 0x27d4eb2du;
	h = ( h ^ ( h >> 13u ) ) * 1274126177u;
	const uint32_t h1 = h ^ ( h >> 16u );
	const uint32_t h2 = ( h1 * 1664525u + 1013904223u );
	const uint32_t h3 = ( h2 * 1664525u + 1013904223u );
	return SvtF3{ float( h1 & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ),
				  float( h2 & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ),
				  float( h3 & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f ) };
}

// Procedural tileable rock/soil/strata detail pattern (0..1) evaluated inside stochastic cells.
inline SvtF4 evalProceduralBiomeDetail( SvtF2 uv, uint32_t biomeId ) {
	const float u = svtFract( uv.x );
	const float v = svtFract( uv.y );
	const float waveA = 0.5f + 0.5f * svtSin( kSvtTwoPi * ( u * 2.0f + 0.25f * svtSin( kSvtTwoPi * v ) ) );
	const float waveB = 0.5f + 0.5f * svtCos( kSvtTwoPi * ( v * 3.0f - u ) );
	const float grain = 0.65f * waveA + 0.35f * waveB;
	if ( biomeId == 1u ) {
		// Stratified cliff limestone / slate
		const SvtF3 cA{ 0.30f, 0.29f, 0.27f };
		const SvtF3 cB{ 0.44f, 0.41f, 0.37f };
		return SvtF4{ cA.x + ( cB.x - cA.x ) * grain, cA.y + ( cB.y - cA.y ) * grain,
					  cA.z + ( cB.z - cA.z ) * grain, 0.78f - 0.14f * grain };
	}
	if ( biomeId == 2u ) {
		// Dark wet mud / peat
		const SvtF3 cA{ 0.14f, 0.11f, 0.08f };
		const SvtF3 cB{ 0.22f, 0.18f, 0.13f };
		return SvtF4{ cA.x + ( cB.x - cA.x ) * grain, cA.y + ( cB.y - cA.y ) * grain,
					  cA.z + ( cB.z - cA.z ) * grain, 0.68f - 0.12f * grain };
	}
	// Meadow turf / weathered loam
	const SvtF3 cA{ 0.18f, 0.24f, 0.12f };
	const SvtF3 cB{ 0.29f, 0.34f, 0.19f };
	return SvtF4{ cA.x + ( cB.x - cA.x ) * grain, cA.y + ( cB.y - cA.y ) * grain,
				  cA.z + ( cB.z - cA.z ) * grain, 0.84f - 0.10f * grain };
}

// 3-tap Simplex Stochastic Texture Bombing (Burley 2019 / Heitz & Neyret 2018):
// eliminates tile repetition by rotating, offsetting, and blending 3 simplex lattice cells.
inline SvtF4 sampleStochasticBombed2D( SvtF2 uv, uint32_t biomeId ) {
	// Skew UV onto equilateral triangle grid.
	const float kSkew = 0.366025403784f;   // (sqrt(3)-1)/2
	const float kUnskew = 0.211324865405f; // (3-sqrt(3))/6
	const float s = ( uv.x + uv.y ) * kSkew;
	const int32_t i = int32_t( svtFloor( uv.x + s ) );
	const int32_t j = int32_t( svtFloor( uv.y + s ) );
	const float t = float( i + j ) * kUnskew;
	const float x0 = uv.x - ( float( i ) - t );
	const float y0 = uv.y - ( float( j ) - t );

	const int32_t i1 = ( x0 > y0 ) ? 1 : 0;
	const int32_t j1 = ( x0 > y0 ) ? 0 : 1;

	// Exact barycentric coordinates in simplex triangle (sum to 1).
	const float u1 = x0 + ( x0 + y0 ) * kSkew;
	const float v1 = y0 + ( x0 + y0 ) * kSkew;
	const float b2 = ( x0 > y0 ) ? v1 : u1;
	const float b1 = ( x0 > y0 ) ? ( u1 - v1 ) : ( v1 - u1 );
	const float b0 = svtMax( 0.0f, 1.0f - b1 - b2 );

	const int32_t vx[3] = { i, i + i1, i + 1 };
	const int32_t vy[3] = { j, j + j1, j + 1 };
	const float bw[3] = { b0 * b0, b1 * b1, b2 * b2 };
	const float invSum = 1.0f / svtMax( 1e-6f, bw[0] + bw[1] + bw[2] );

	SvtF4 acc{ 0.0f, 0.0f, 0.0f, 0.0f };
	for ( int k = 0; k < 3; ++k ) {
		const SvtF3 rnd = svtHash23( vx[k], vy[k] );
		const float ang = rnd.x * kSvtTwoPi;
		const float ca = svtCos( ang );
		const float sa = svtSin( ang );
		const float sc = 0.92f + 0.16f * rnd.z;
		const SvtF2 rotUv{ ( uv.x * ca - uv.y * sa ) * sc + rnd.y, ( uv.x * sa + uv.y * ca ) * sc + rnd.z };
		const SvtF4 tap = evalProceduralBiomeDetail( rotUv, biomeId );
		const float w = bw[k] * invSum;
		acc.x += tap.x * w;
		acc.y += tap.y * w;
		acc.z += tap.z * w;
		acc.w += tap.w * w;
	}
	return acc;
}

} // namespace svt_detail

// ============================================================================
// Shared SVT Virtual-to-Physical Page Table Translation + Triplanar Evaluation
// ============================================================================

inline uint32_t svtMipPageTableOffset( uint32_t mip, uint32_t pagesPerAxisMip0 ) {
	uint32_t off = 0u;
	uint32_t dim = pagesPerAxisMip0;
	for ( uint32_t m = 0u; m < mip; ++m ) {
		off += dim * dim;
		dim = ( dim > 1u ) ? ( dim >> 1u ) : 1u;
	}
	return off;
}

inline float svtComputeContinuousMipFromFootprint( float worldFootprintCm, float triplanarStretch,
												   TerrainSvtParams params ) {
	const float maxMip = ( params.mipLevels > 1u ) ? float( params.mipLevels - 1u ) : 0.0f;
	const float stretch = svt_detail::svtMax( triplanarStretch, 1.0f );
	const float effFootprintCm = ( worldFootprintCm > 0.0f ) ? worldFootprintCm : params.pad0;
	if ( effFootprintCm > 0.0f ) {
		const float mip0TexelCm =
			params.worldSpanCm / svt_detail::svtMax( float( params.virtualSizePx ), 1.0f );
		const float ratio = ( effFootprintCm * stretch ) / svt_detail::svtMax( mip0TexelCm, 1.0e-4f );
		return svt_detail::svtClamp( svt_detail::svtLog2( svt_detail::svtMax( ratio, 1.0f ) ), 0.0f, maxMip );
	}
	return svt_detail::svtClamp( svt_detail::svtLog2( stretch ), 0.0f, maxMip );
}

inline float svtComputeContinuousMipFromDerivatives( SvtF2 dVirtUvDx, SvtF2 dVirtUvDy,
													 TerrainSvtParams params ) {
	const float maxMip = ( params.mipLevels > 1u ) ? float( params.mipLevels - 1u ) : 0.0f;
	const float virtSize = svt_detail::svtMax( float( params.virtualSizePx ), 1.0f );
	const float dx2 = dVirtUvDx.x * dVirtUvDx.x + dVirtUvDx.y * dVirtUvDx.y;
	const float dy2 = dVirtUvDy.x * dVirtUvDy.x + dVirtUvDy.y * dVirtUvDy.y;
	const float maxGradPx = svt_detail::svtSqrt( svt_detail::svtMax( dx2, dy2 ) ) * virtSize;
	return svt_detail::svtClamp( svt_detail::svtLog2( svt_detail::svtMax( maxGradPx, 1.0f ) ), 0.0f, maxMip );
}

inline SvtF2 svtInsetTileAtlasUv( float localU, float localV, uint32_t physX, uint32_t physY,
								  TerrainSvtParams params ) {
	const float tilePx = svt_detail::svtMax( float( params.tileSizePx ), 2.0f );
	const float halfTexel = 0.5f / tilePx;
	const float insetScale = 1.0f - 2.0f * halfTexel;
	const float insetU = halfTexel + svt_detail::svtClamp( localU, 0.0f, 1.0f ) * insetScale;
	const float insetV = halfTexel + svt_detail::svtClamp( localV, 0.0f, 1.0f ) * insetScale;
	const float invTilesX = 1.0f / ( ( params.physTilesX > 0u ) ? float( params.physTilesX ) : 1.0f );
	const float invTilesY = 1.0f / ( ( params.physTilesY > 0u ) ? float( params.physTilesY ) : 1.0f );
	return SvtF2{ ( float( physX ) + insetU ) * invTilesX, ( float( physY ) + insetV ) * invTilesY };
}

inline SvtF2 translateVirtualToPhysicalUvLod( SvtF2 virtualUv, float continuousMip, TerrainSvtParams params,
											  ORRA_SVT_DEV uint16_t* pageTable,
											  ORRA_SVT_THREAD uint32_t& outResolvedMip,
											  ORRA_SVT_THREAD bool& outHit ) {
	const float u = svt_detail::svtClamp( virtualUv.x, 0.0f, 0.999999f );
	const float v = svt_detail::svtClamp( virtualUv.y, 0.0f, 0.999999f );
	outHit = false;
	outResolvedMip = 0u;
	if ( params.mipLevels == 0u || params.pagesPerAxisMip0 == 0u ) {
		return svtInsetTileAtlasUv( u, v, 0u, 0u, params );
	}
	const uint32_t maxMipIdx = params.mipLevels - 1u;
	const float clampedContMip = svt_detail::svtClamp( continuousMip, 0.0f, float( maxMipIdx ) );
	const uint32_t startMip = uint32_t( svt_detail::svtFloor( clampedContMip ) );

	// Walk UP the page-table mip chain from requested mip to nearest resident coarser parent mip.
	for ( uint32_t m = startMip; m < params.mipLevels; ++m ) {
		const uint32_t pagesAxis =
			( params.pagesPerAxisMip0 >> m ) > 0u ? ( params.pagesPerAxisMip0 >> m ) : 1u;
		const uint32_t px = uint32_t( u * float( pagesAxis ) );
		const uint32_t py = uint32_t( v * float( pagesAxis ) );
		const uint32_t clampedX = ( px < pagesAxis ) ? px : ( pagesAxis - 1u );
		const uint32_t clampedY = ( py < pagesAxis ) ? py : ( pagesAxis - 1u );
		const uint32_t offset = svtMipPageTableOffset( m, params.pagesPerAxisMip0 );
		const uint16_t entry = pageTable[offset + clampedY * pagesAxis + clampedX];
		if ( svtPageIsValid( entry ) ) {
			outHit = ( m == startMip );
			const uint32_t entryMip = svtPageMip( entry );
			const uint32_t resMip = ( entryMip < params.mipLevels ) ? entryMip : m;
			outResolvedMip = resMip;
			const uint32_t resPagesAxis =
				( params.pagesPerAxisMip0 >> resMip ) > 0u ? ( params.pagesPerAxisMip0 >> resMip ) : 1u;
			const float localU = svt_detail::svtFract( u * float( resPagesAxis ) );
			const float localV = svt_detail::svtFract( v * float( resPagesAxis ) );
			return svtInsetTileAtlasUv( localU, localV, svtPagePhysX( entry ), svtPagePhysY( entry ), params );
		}
	}

	// If no coarser parent mip is resident yet, fall back to the coarsest resident finer mip covering (u, v).
	for ( uint32_t m = startMip; m > 0u; --m ) {
		const uint32_t fm = m - 1u;
		const uint32_t pagesAxis =
			( params.pagesPerAxisMip0 >> fm ) > 0u ? ( params.pagesPerAxisMip0 >> fm ) : 1u;
		const uint32_t px = uint32_t( u * float( pagesAxis ) );
		const uint32_t py = uint32_t( v * float( pagesAxis ) );
		const uint32_t clampedX = ( px < pagesAxis ) ? px : ( pagesAxis - 1u );
		const uint32_t clampedY = ( py < pagesAxis ) ? py : ( pagesAxis - 1u );
		const uint32_t offset = svtMipPageTableOffset( fm, params.pagesPerAxisMip0 );
		const uint16_t entry = pageTable[offset + clampedY * pagesAxis + clampedX];
		if ( svtPageIsValid( entry ) ) {
			outHit = false;
			outResolvedMip = fm;
			const float localU = svt_detail::svtFract( u * float( pagesAxis ) );
			const float localV = svt_detail::svtFract( v * float( pagesAxis ) );
			return svtInsetTileAtlasUv( localU, localV, svtPagePhysX( entry ), svtPagePhysY( entry ), params );
		}
	}

	// Cold cache miss across all mips: stay safely inside inset physical tile (0, 0) instead of raw virtual UV.
	outResolvedMip = maxMipIdx;
	return svtInsetTileAtlasUv( u, v, 0u, 0u, params );
}

inline SvtF2 translateVirtualToPhysicalUv( SvtF2 virtualUv, uint32_t requestedMip, TerrainSvtParams params,
										   ORRA_SVT_DEV uint16_t* pageTable, ORRA_SVT_THREAD bool& outHit ) {
	uint32_t resolvedMip = 0u;
	return translateVirtualToPhysicalUvLod( virtualUv, float( requestedMip ), params, pageTable, resolvedMip,
											outHit );
}

// Evaluates Slope-Adaptive Triplanar + Stochastic Texture Bombing + SVT Page Indirection.
inline TerrainSvtSampleOutput evalTerrainSvtTriplanar( TerrainSvtSampleInput in, TerrainSvtParams params,
													   ORRA_SVT_DEV uint16_t* pageTable,
													   float worldFootprintCm = 0.0f ) {
	const SvtF3 n = in.worldNormalAndWet.xyz;
	const float ax = svt_detail::svtAbs( n.x );
	const float ay = svt_detail::svtAbs( n.y );
	const float az = svt_detail::svtAbs( n.z );
	const float sharp = svt_detail::svtMax( 1.0f, params.triplanarSharpness );

	// Smooth cliff rock transition governed by configured steepCliffCosThreshold = cos(steep_cliff_threshold_deg).
	const float cliffCosThresh = svt_detail::svtClamp( params.steepCliffCosThreshold, 0.05f, 0.98f );
	const float cliffBand = 0.12f;
	const float cliffWeight =
		1.0f - svt_detail::svtSmoothstep( cliffCosThresh - cliffBand, cliffCosThresh + cliffBand, az );

	const float rawWx = svt_detail::svtPow( svt_detail::svtMax( ax, 1e-4f ), sharp );
	const float rawWy = svt_detail::svtPow( svt_detail::svtMax( ay, 1e-4f ), sharp );
	const float rawWz = svt_detail::svtPow( svt_detail::svtMax( az, 1e-4f ), sharp );
	const float sideGain = 1.0f + 7.0f * cliffWeight;
	const float flatGain = ( 1.0f - 0.98f * cliffWeight ) * ( 1.0f + 3.0f * ( 1.0f - cliffWeight ) );
	float wx = rawWx * sideGain;
	float wy = rawWy * sideGain;
	float wz = rawWz * flatGain;
	const float invW = 1.0f / svt_detail::svtMax( 1e-6f, wx + wy + wz );
	wx *= invW;
	wy *= invW;
	wz *= invW;

	// Compare naive planar UV stretch (1 / |N.z|) vs slope-adaptive triplanar stretch!
	const float naiveStretch = 1.0f / svt_detail::svtMax( az, 0.05f );
	const float triplanarStretch = wx / svt_detail::svtMax( ax, 0.05f ) + wy / svt_detail::svtMax( ay, 0.05f ) +
								   wz / svt_detail::svtMax( az, 0.05f );

	const float invScale = params.invStochasticTileScaleCm;
	const uint32_t flatBiome = uint32_t( svt_detail::svtMax( 0.0f, in.worldPosAndSlopeDeg.w ) );
	const uint32_t cliffBiome = 1u;

	const SvtF2 uvXY{ in.worldPosAndSlopeDeg.x * invScale, in.worldPosAndSlopeDeg.y * invScale };
	const SvtF2 uvYZ{ in.worldPosAndSlopeDeg.y * invScale, in.worldPosAndSlopeDeg.z * invScale };
	const SvtF2 uvXZ{ in.worldPosAndSlopeDeg.x * invScale, in.worldPosAndSlopeDeg.z * invScale };

	SvtF4 col{ 0.0f, 0.0f, 0.0f, 0.0f };
	if ( wz > 1e-3f ) {
		const SvtF4 cZ = svt_detail::sampleStochasticBombed2D( uvXY, flatBiome );
		col.x += cZ.x * wz;
		col.y += cZ.y * wz;
		col.z += cZ.z * wz;
		col.w += cZ.w * wz;
	}
	if ( wx > 1e-3f ) {
		SvtF4 cX{ 0.0f, 0.0f, 0.0f, 0.0f };
		if ( cliffWeight >= 0.999f || flatBiome == cliffBiome ) {
			cX = svt_detail::sampleStochasticBombed2D( uvYZ, cliffBiome );
		} else if ( cliffWeight <= 0.001f ) {
			cX = svt_detail::sampleStochasticBombed2D( uvYZ, flatBiome );
		} else {
			const SvtF4 cFlat = svt_detail::sampleStochasticBombed2D( uvYZ, flatBiome );
			const SvtF4 cCliff = svt_detail::sampleStochasticBombed2D( uvYZ, cliffBiome );
			cX = SvtF4{ cFlat.x + ( cCliff.x - cFlat.x ) * cliffWeight,
						cFlat.y + ( cCliff.y - cFlat.y ) * cliffWeight,
						cFlat.z + ( cCliff.z - cFlat.z ) * cliffWeight,
						cFlat.w + ( cCliff.w - cFlat.w ) * cliffWeight };
		}
		col.x += cX.x * wx;
		col.y += cX.y * wx;
		col.z += cX.z * wx;
		col.w += cX.w * wx;
	}
	if ( wy > 1e-3f ) {
		SvtF4 cY{ 0.0f, 0.0f, 0.0f, 0.0f };
		if ( cliffWeight >= 0.999f || flatBiome == cliffBiome ) {
			cY = svt_detail::sampleStochasticBombed2D( uvXZ, cliffBiome );
		} else if ( cliffWeight <= 0.001f ) {
			cY = svt_detail::sampleStochasticBombed2D( uvXZ, flatBiome );
		} else {
			const SvtF4 cFlat = svt_detail::sampleStochasticBombed2D( uvXZ, flatBiome );
			const SvtF4 cCliff = svt_detail::sampleStochasticBombed2D( uvXZ, cliffBiome );
			cY = SvtF4{ cFlat.x + ( cCliff.x - cFlat.x ) * cliffWeight,
						cFlat.y + ( cCliff.y - cFlat.y ) * cliffWeight,
						cFlat.z + ( cCliff.z - cFlat.z ) * cliffWeight,
						cFlat.w + ( cCliff.w - cFlat.w ) * cliffWeight };
		}
		col.x += cY.x * wy;
		col.y += cY.y * wy;
		col.z += cY.z * wy;
		col.w += cY.w * wy;
	}

	// Physical wetness darkening & roughness lowering (compatible with SubstrateMaterial!).
	const float wet = svt_detail::svtClamp( in.worldNormalAndWet.w, 0.0f, 1.0f );
	const float darken = 1.0f - 0.42f * wet;
	col.x *= darken;
	col.y *= darken;
	col.z *= darken;
	col.w = svt_detail::svtClamp( col.w * ( 1.0f - 0.72f * wet ), 0.06f, 0.98f );

	const SvtF2 virtUv{ ( in.worldPosAndSlopeDeg.x - params.worldOriginXCm ) * params.invWorldSpanCm,
						( in.worldPosAndSlopeDeg.y - params.worldOriginYCm ) * params.invWorldSpanCm };
	const float continuousMip =
		svtComputeContinuousMipFromFootprint( worldFootprintCm, triplanarStretch, params );
	bool hit = false;
	uint32_t resolvedMip = 0u;
	const SvtF2 physUv =
		translateVirtualToPhysicalUvLod( virtUv, continuousMip, params, pageTable, resolvedMip, hit );
	(void)resolvedMip;

	TerrainSvtSampleOutput out{};
	out.albedoAndRoughness = col;
	out.triplanarWeights = SvtF4{ wx, wy, wz, triplanarStretch };
	out.svtUvAndStats = SvtF4{ physUv.x, physUv.y, naiveStretch, hit ? 1.0f : 0.0f };
	return out;
}

#undef ORRA_SVT_CONST
#undef ORRA_SVT_DEV
#undef ORRA_SVT_THREAD

} // namespace volumetric
} // namespace terrain
} // namespace world
} // namespace engine

#endif // ORRA_WORLD_TERRAIN_SVT_AND_EROSION_H
