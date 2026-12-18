#pragma once
#ifndef ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_H_INCLUDED
#define ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_H_INCLUDED

// ============================================================================
// OrraMetal Deterministic Tileable Procedural Micro-Surface, Textile Weave,
// Blue-Noise Scatter/Flow Field, and Planckian Blackbody Thermal LUT
// Shared C++20 <-> Metal 3.1 ABI & Exact Bit-Parity Math Kernels
//
// Compiles cleanly under both:
//   - C++20 (-std=c++20 -Wall -Wextra -Werror)
//   - Metal 3.1 (-std=metal3.1 -fmetal-math-mode=safe -Wall -Werror)
// Zero project-specific or game-layer symbols.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace procedural {

#ifdef __METAL_VERSION__
using ProcFloat2 = metal::float2;
using ProcFloat3 = metal::float3;
using ProcFloat4 = metal::float4;
#define ORRA_PROC_CONST constant constexpr
#define ORRA_PROC_PARAM_REF constant ProceduralBakeParams&
#else
using ProcFloat2 = simd_float2;
using ProcFloat3 = simd_float3;
using ProcFloat4 = simd_float4;
#define ORRA_PROC_CONST inline constexpr
#define ORRA_PROC_PARAM_REF const ProceduralBakeParams&
#endif

ORRA_PROC_CONST uint32_t kProceduralBakesSchemaVersion = 1u;
ORRA_PROC_CONST float kProcPi = 3.14159265358979323846f;
ORRA_PROC_CONST float kProcTwoPi = 6.28318530717958647692f;

enum ProceduralBakeKind : uint32_t {
	BakeKindMicroPoreCellularGrain = 0u,
	BakeKindAnisotropicLinearStriae = 1u,
	BakeKindWovenTextileMicroWeave = 2u,
	BakeKindBlueNoiseScatterFlow = 3u,
	BakeKindPlanckianThermalLut = 4u,
};

enum WeavePatternKind : uint32_t {
	WeavePatternPlain = 0u,
	WeavePatternTwill = 1u,
	WeavePatternSatin = 2u,
	WeavePatternHerringbone = 3u,
};

// Shared 128-byte (16-byte aligned) dispatch uniform buffer for all 5 bakes.
struct ProceduralBakeParams {
	uint32_t bakeKind;
	uint32_t width;
	uint32_t height;
	uint32_t seed;

	// Micro-Pore Cellular Grain parameters
	float spanMm;
	float poreDensity;
	float poreRadiusNorm;
	float clusterDensity;

	// Anisotropic Linear Striae parameters
	float striaeFrequency;
	float striaeOrientationRad;
	float striaeWarpAmplitude;
	float striaeResidualScale;
	float striaeAmplitude;

	// Woven Textile Micro-Weave parameters
	uint32_t weavePattern;
	float endsPerCm;
	float picksPerCm;
	float weaveSpanCm;
	float yarnWidthRatio;
	float crimpAmplitude;
	float twistAngleRad;
	float slopeRms;
	float charlieRoughness;

	// Blue-Noise Scatter & Curl-Flow Field parameters
	uint32_t flowOctaves;
	uint32_t flowBaseFrequency;
	float flowAmplitude;

	// Planckian Blackbody Thermal LUT parameters
	float thermalMinKelvin;
	float thermalMaxKelvin;
	float thermalSpectralStepNm;
	uint32_t thermalLogSpacing;

	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( ProceduralBakeParams ) == 128u, "ProceduralBakeParams Metal ABI must be 128 bytes" );

// Dual-plane output pair per texel (32 bytes, 16-byte aligned).
struct ProceduralBakeSample {
	ProcFloat4 primary;
	ProcFloat4 secondary;
};
static_assert( sizeof( ProceduralBakeSample ) == 32u, "ProceduralBakeSample ABI must be 32 bytes" );

namespace detail {

#ifdef __METAL_VERSION__
inline ProcFloat2 makeF2( float x, float y ) {
	return metal::float2( x, y );
}
inline ProcFloat3 makeF3( float x, float y, float z ) {
	return metal::float3( x, y, z );
}
inline ProcFloat4 makeF4( float x, float y, float z, float w ) {
	return metal::float4( x, y, z, w );
}
inline float pFloor( float x ) {
	return metal::floor( x );
}
inline float pAbs( float x ) {
	return metal::abs( x );
}
inline float pMin( float a, float b ) {
	return metal::min( a, b );
}
inline float pMax( float a, float b ) {
	return metal::max( a, b );
}
inline float pClamp( float x, float lo, float hi ) {
	return metal::clamp( x, lo, hi );
}
inline float pSqrt( float x ) {
	return metal::sqrt( metal::max( 0.0f, x ) );
}
inline float pSin( float x ) {
	return metal::sin( x );
}
inline float pCos( float x ) {
	return metal::cos( x );
}
inline float pAtan2( float y, float x ) {
	return metal::atan2( y, x );
}
inline float pExp( float x ) {
	return metal::exp( x );
}
inline float pExp2( float x ) {
	return metal::exp2( x );
}
inline float pLog2( float x ) {
	return metal::log2( metal::max( 1e-30f, x ) );
}
inline float pPow( float a, float b ) {
	return metal::pow( metal::max( 1e-6f, a ), b );
}
#else
inline ProcFloat2 makeF2( float x, float y ) noexcept {
	return simd_make_float2( x, y );
}
inline ProcFloat3 makeF3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}
inline ProcFloat4 makeF4( float x, float y, float z, float w ) noexcept {
	return simd_make_float4( x, y, z, w );
}
inline float pFloor( float x ) noexcept {
	return std::floor( x );
}
inline float pAbs( float x ) noexcept {
	return std::fabs( x );
}
inline float pMin( float a, float b ) noexcept {
	return std::min( a, b );
}
inline float pMax( float a, float b ) noexcept {
	return std::max( a, b );
}
inline float pClamp( float x, float lo, float hi ) noexcept {
	return std::clamp( x, lo, hi );
}
inline float pSqrt( float x ) noexcept {
	return std::sqrt( std::max( 0.0f, x ) );
}
inline float pSin( float x ) noexcept {
	return std::sin( x );
}
inline float pCos( float x ) noexcept {
	return std::cos( x );
}
inline float pAtan2( float y, float x ) noexcept {
	return std::atan2( y, x );
}
inline float pExp( float x ) noexcept {
	return std::exp( x );
}
inline float pExp2( float x ) noexcept {
	return std::exp2( x );
}
inline float pLog2( float x ) noexcept {
	return std::log2( std::max( 1e-30f, x ) );
}
inline float pPow( float a, float b ) noexcept {
	return std::pow( std::max( 1e-6f, a ), b );
}
#endif

inline float pSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( pAbs( denom ) > 1e-6f ) ? pClamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

inline float pSafeTanh( float x ) {
	const float cx = pClamp( x, -12.0f, 12.0f );
	const float e2 = pExp( 2.0f * cx );
	return ( e2 - 1.0f ) / ( e2 + 1.0f );
}

inline float pWrap01( float x ) {
	return x - pFloor( x );
}

inline uint32_t wrapIdx( int v, uint32_t period ) {
	const int p = static_cast<int>( period > 0u ? period : 1u );
	const int r = v % p;
	return static_cast<uint32_t>( r < 0 ? ( r + p ) : r );
}

inline uint32_t hashU32( uint32_t x ) {
	x ^= x >> 16u;
	x *= 0x7FEB352Du;
	x ^= x >> 15u;
	x *= 0x846CA68Bu;
	x ^= x >> 16u;
	return x;
}

inline uint32_t hash2DPeriodic( int ix, int iy, uint32_t periodX, uint32_t periodY, uint32_t seed ) {
	const uint32_t wx = wrapIdx( ix, periodX );
	const uint32_t wy = wrapIdx( iy, periodY );
	const uint32_t tag = seed + periodX * 374761393u + periodY * 668265263u;
	return hashU32( wx ^ hashU32( wy ^ hashU32( tag ) ) );
}

inline float hashToUnit01( uint32_t h ) {
	return static_cast<float>( h & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

// Zero-mean, unit-variance approximate Gaussian from 3 independent uniform hashes.
inline float hashToSignedNormal( uint32_t h ) {
	const float u0 = hashToUnit01( hashU32( h ^ 0xA341316Cu ) );
	const float u1 = hashToUnit01( hashU32( h ^ 0xC8013EA4u ) );
	const float u2 = hashToUnit01( hashU32( h ^ 0xAD90777Du ) );
	return ( u0 + u1 + u2 - 1.5f ) * 2.0f;
}

// Periodic smoothstep value noise matching the periodic lattice process with
// seamless wrap on [0, 1)^2 and variance-preserving 1.31x scale.
inline float periodicValueNoise( float u, float v, uint32_t countX, uint32_t countY, uint32_t seed ) {
	const uint32_t cx = countX > 1u ? countX : 2u;
	const uint32_t cy = countY > 1u ? countY : 2u;
	const float px = pWrap01( u ) * static_cast<float>( cx );
	const float py = pWrap01( v ) * static_cast<float>( cy );
	const int ix = static_cast<int>( pFloor( px ) );
	const int iy = static_cast<int>( pFloor( py ) );
	const float fx = px - static_cast<float>( ix );
	const float fy = py - static_cast<float>( iy );
	const float sx = fx * fx * ( 3.0f - 2.0f * fx );
	const float sy = fy * fy * ( 3.0f - 2.0f * fy );

	const float n00 = hashToSignedNormal( hash2DPeriodic( ix, iy, cx, cy, seed ) );
	const float n10 = hashToSignedNormal( hash2DPeriodic( ix + 1, iy, cx, cy, seed ) );
	const float n01 = hashToSignedNormal( hash2DPeriodic( ix, iy + 1, cx, cy, seed ) );
	const float n11 = hashToSignedNormal( hash2DPeriodic( ix + 1, iy + 1, cx, cy, seed ) );

	const float row0 = n00 + ( n10 - n00 ) * sx;
	const float row1 = n01 + ( n11 - n01 ) * sx;
	return ( row0 + ( row1 - row0 ) * sy ) * 1.31f;
}

// Periodic cellular Worley distance (returns f1, f2, nearest cell hash01, second cell hash01).
inline ProcFloat4 periodicCellular( float u, float v, uint32_t cellsX, uint32_t cellsY, uint32_t seed ) {
	const uint32_t cx = cellsX > 1u ? cellsX : 2u;
	const uint32_t cy = cellsY > 1u ? cellsY : 2u;
	const float px = pWrap01( u ) * static_cast<float>( cx );
	const float py = pWrap01( v ) * static_cast<float>( cy );
	const int bx = static_cast<int>( pFloor( px ) );
	const int by = static_cast<int>( pFloor( py ) );
	const float fx = px - static_cast<float>( bx );
	const float fy = py - static_cast<float>( by );

	float best1 = 1e6f;
	float best2 = 1e6f;
	float cellId1 = 0.0f;
	float cellId2 = 0.0f;

	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const uint32_t h = hash2DPeriodic( bx + dx, by + dy, cx, cy, seed );
			const float jx = 0.12f + 0.76f * hashToUnit01( hashU32( h ^ 0x1B873593u ) );
			const float jy = 0.12f + 0.76f * hashToUnit01( hashU32( h ^ 0x85EBCA6Bu ) );
			const float rx = static_cast<float>( dx ) + jx - fx;
			const float ry = static_cast<float>( dy ) + jy - fy;
			const float d2 = rx * rx + ry * ry;
			if ( d2 < best1 ) {
				best2 = best1;
				cellId2 = cellId1;
				best1 = d2;
				cellId1 = hashToUnit01( hashU32( h ^ 0xCC9E2D51u ) );
			} else if ( d2 < best2 ) {
				best2 = d2;
				cellId2 = hashToUnit01( hashU32( h ^ 0xCC9E2D51u ) );
			}
		}
	}
	return makeF4( pSqrt( best1 ), pSqrt( best2 ), cellId1, cellId2 );
}

// ============================================================================
// Bake 1: Deterministic Tileable Micro-Pore Cellular Grain
//   primary   = (slopeX, slopeY, lightnessDelta, poreMask01)
//   secondary = (heightMm, poreMask01, cellularDistF1, depositCoverage01)
// ============================================================================

inline uint32_t clampBandCount( float spanMm, float featureMm, uint32_t maxDim ) {
	const float raw = pMax( 2.0f, spanMm / pMax( 0.02f, featureMm ) );
	const uint32_t rounded = static_cast<uint32_t>( pFloor( raw + 0.5f ) );
	const uint32_t cap = maxDim > 4u ? ( maxDim / 2u ) : 2u;
	return rounded < 2u ? 2u : ( rounded > cap ? cap : rounded );
}

inline ProcFloat4 sampleMicroPoreHeightAndSignals( float u, float v, ORRA_PROC_PARAM_REF p ) {
	const uint32_t maxDim = p.width > p.height ? p.width : p.height;
	const float span = pMax( 1.0f, p.spanMm );
	const uint32_t cFine = clampBandCount( span, 0.14f, maxDim );
	const uint32_t cPore = clampBandCount( span, 0.23f, maxDim );
	const uint32_t cGrain = clampBandCount( span, 0.33f, maxDim );
	const uint32_t cMid = clampBandCount( span, 0.80f, maxDim );
	const uint32_t cMedium = clampBandCount( span, 1.52f, maxDim );
	const uint32_t cMottling = clampBandCount( span, 3.50f, maxDim );
	const uint32_t cOrganic = clampBandCount( span, 8.00f, maxDim );

	const float fine = periodicValueNoise( u, v, cFine, cFine, p.seed + 11u );
	const float poreBand = periodicValueNoise( u, v, cPore, cPore, p.seed + 23u );
	const float grain = periodicValueNoise( u, v, cGrain, cGrain, p.seed + 37u );
	const float mid = periodicValueNoise( u, v, cMid, cMid, p.seed + 53u );
	const float medium = periodicValueNoise( u, v, cMedium, cMedium, p.seed + 71u );
	const float mottling = periodicValueNoise( u, v, cMottling, cMottling, p.seed + 89u );
	const float organic = periodicValueNoise( u, v, cOrganic, cOrganic, p.seed + 107u );

	const uint32_t poreCells = clampBandCount( span, 1.15f, maxDim );
	const ProcFloat4 cell = periodicCellular( u, v, poreCells, poreCells, p.seed + 131u );
	const float rad = pClamp( p.poreRadiusNorm, 0.08f, 0.85f );
	const float cellActive = pSmoothstep( 1.0f - pClamp( p.poreDensity, 0.01f, 0.99f ), 1.0f, cell.z );
	const float cellPit = pSmoothstep( rad, 0.0f, cell.x ) * cellActive;
	const float bandPit = pClamp( ( poreBand - 1.23f ) * 0.96f, 0.0f, 1.0f );
	const float pore = pClamp( pMax( bandPit, cellPit ), 0.0f, 1.0f );

	// Height in millimetres matching the multi-band physical grain profile.
	const float heightMm =
		0.0031f * fine + 0.0048f * grain + 0.0055f * mid + 0.0110f * mottling - 0.0160f * pore;

	// Signed micro-lightness perturbation separated from primary color & coarse shading.
	const float lightDelta =
		( 0.72f * organic + 1.42f * mottling + 2.32f * medium + 2.57f * grain + 1.95f * fine - 3.40f * pore ) /
		255.0f;

	// Periodic elliptical deposit / pigment cluster coverage (edge modulated by grain & fine).
	const uint32_t clusterCells = clampBandCount( span, 6.5f, maxDim );
	const ProcFloat4 depCell = periodicCellular( u, v, clusterCells, clusterCells, p.seed + 173u );
	const float edgeMod = pClamp( 0.18f * grain + 0.11f * fine, -0.67f, 0.67f );
	const float depActive =
		pSmoothstep( 1.0f - pClamp( p.clusterDensity, 0.01f, 0.99f ), 1.0f, depCell.z );
	const float depDist2 = ( depCell.x * 2.2f ) * ( depCell.x * 2.2f ) + edgeMod;
	const float depMask = pClamp( ( 1.64f - depDist2 ) / 1.23f, 0.0f, 1.0f );
	const float deposit = depActive * ( depMask * depMask * ( 3.0f - 2.0f * depMask ) );

	return makeF4( heightMm, lightDelta, pore, deposit );
}

inline ProceduralBakeSample evaluateMicroPoreCellularGrain( uint32_t x, uint32_t y, ORRA_PROC_PARAM_REF p ) {
	const float invW = 1.0f / static_cast<float>( p.width > 0u ? p.width : 1u );
	const float invH = 1.0f / static_cast<float>( p.height > 0u ? p.height : 1u );
	const float u = ( static_cast<float>( x ) + 0.5f ) * invW;
	const float v = ( static_cast<float>( y ) + 0.5f ) * invH;

	const float pitchXMm = pMax( 1e-4f, p.spanMm * invW );
	const float pitchYMm = pMax( 1e-4f, p.spanMm * invH );

	const ProcFloat4 center = sampleMicroPoreHeightAndSignals( u, v, p );
	const float hL = sampleMicroPoreHeightAndSignals( pWrap01( u - invW ), v, p ).x;
	const float hR = sampleMicroPoreHeightAndSignals( pWrap01( u + invW ), v, p ).x;
	const float hD = sampleMicroPoreHeightAndSignals( u, pWrap01( v - invH ), p ).x;
	const float hU = sampleMicroPoreHeightAndSignals( u, pWrap01( v + invH ), p ).x;

	const float slopeX = ( hL - hR ) / ( 2.0f * pitchXMm );
	const float slopeY = ( hD - hU ) / ( 2.0f * pitchYMm );

	const uint32_t maxDim = p.width > p.height ? p.width : p.height;
	const uint32_t poreCells = clampBandCount( pMax( 1.0f, p.spanMm ), 1.15f, maxDim );
	const float f1Dist = periodicCellular( u, v, poreCells, poreCells, p.seed + 131u ).x;

	ProceduralBakeSample out{};
	out.primary = makeF4( slopeX, slopeY, center.y, center.z );
	out.secondary = makeF4( center.x, center.z, f1Dist, center.w );
	return out;
}

// ============================================================================
// Bake 2: Deterministic Tileable Anisotropic Linear Striae / Crease Relief
//   primary   = (slopeX, slopeY, signedHeight, coherence01)
//   secondary = (tangentX, tangentY, curvature, microRoughnessDelta)
// ============================================================================

inline float sampleStriaeHeight( float u, float v, ORRA_PROC_PARAM_REF p ) {
	const float freq = pMax( 2.0f, p.striaeFrequency );
	const float cs = pCos( p.striaeOrientationRad );
	const float sn = pSin( p.striaeOrientationRad );

	// Snap wavevector to integer torus harmonics for exact 100% periodic wrap.
	int ku = static_cast<int>( pFloor( freq * cs + 0.5f ) );
	int kv = static_cast<int>( pFloor( freq * sn + 0.5f ) );
	if ( ku == 0 && kv == 0 )
		ku = static_cast<int>( pFloor( freq + 0.5f ) );

	// Low-frequency periodic transverse branching warp + longitudinal modulation.
	const float warp1 = periodicValueNoise( u, v, 4u, 4u, p.seed + 211u );
	const float warp2 = periodicValueNoise( u, v, 8u, 8u, p.seed + 223u );
	const float warpPhase = p.striaeWarpAmplitude * ( 0.68f * warp1 + 0.32f * warp2 );

	const float phase =
		kProcTwoPi * ( static_cast<float>( ku ) * u + static_cast<float>( kv ) * v ) + warpPhase;
	const float primaryFurrow = pCos( phase );
	const float secondaryBranch = 0.36f * pCos( 2.0f * phase + 1.15f * warp2 );
	const float fineDetail = 0.14f * periodicValueNoise( u, v, 16u, 16u, p.seed + 239u );
	const float raw = primaryFurrow + secondaryBranch + fineDetail;

	// Local broad average along the furrow direction to extract zero-mean crease residual.
	const float invLen = 1.0f / pSqrt( static_cast<float>( ku * ku + kv * kv ) );
	const float du = -static_cast<float>( kv ) * invLen * 0.025f;
	const float dv = static_cast<float>( ku ) * invLen * 0.025f;
	const float broad1 =
		pCos( kProcTwoPi * ( static_cast<float>( ku ) * pWrap01( u + du ) +
							 static_cast<float>( kv ) * pWrap01( v + dv ) ) +
			  p.striaeWarpAmplitude * 0.68f * periodicValueNoise( pWrap01( u + du ), pWrap01( v + dv ), 4u, 4u, p.seed + 211u ) );
	const float broad2 =
		pCos( kProcTwoPi * ( static_cast<float>( ku ) * pWrap01( u - du ) +
							 static_cast<float>( kv ) * pWrap01( v - dv ) ) +
			  p.striaeWarpAmplitude * 0.68f * periodicValueNoise( pWrap01( u - du ), pWrap01( v - dv ), 4u, 4u, p.seed + 211u ) );
	const float broad = 0.5f * ( broad1 + broad2 );
	const float residual = 0.82f * ( raw - 0.35f * broad ) + 0.18f * raw;

	const float resScale = pMax( 0.02f, p.striaeResidualScale );
	return p.striaeAmplitude * pSafeTanh( residual / resScale );
}

inline ProceduralBakeSample evaluateAnisotropicLinearStriae( uint32_t x, uint32_t y, ORRA_PROC_PARAM_REF p ) {
	const float invW = 1.0f / static_cast<float>( p.width > 0u ? p.width : 1u );
	const float invH = 1.0f / static_cast<float>( p.height > 0u ? p.height : 1u );
	const float u = ( static_cast<float>( x ) + 0.5f ) * invW;
	const float v = ( static_cast<float>( y ) + 0.5f ) * invH;

	// Accumulate 2x2 gradient dyad structure tensor over a 3x3 periodic stencil
	// so opposite flanks of a crease reinforce orientation rather than cancelling.
	float tensorA = 0.0f;
	float tensorB = 0.0f;
	float tensorC = 0.0f;
	float centerHeight = 0.0f;
	float centerGx = 0.0f;
	float centerGy = 0.0f;
	float laplacian = 0.0f;

	for ( int oy = -1; oy <= 1; ++oy ) {
		const float sv = pWrap01( v + static_cast<float>( oy ) * invH );
		for ( int ox = -1; ox <= 1; ++ox ) {
			const float su = pWrap01( u + static_cast<float>( ox ) * invW );
			const float hc = sampleStriaeHeight( su, sv, p );
			const float hl = sampleStriaeHeight( pWrap01( su - invW ), sv, p );
			const float hr = sampleStriaeHeight( pWrap01( su + invW ), sv, p );
			const float hd = sampleStriaeHeight( su, pWrap01( sv - invH ), p );
			const float hu = sampleStriaeHeight( su, pWrap01( sv + invH ), p );

			const float gx = 0.5f * ( hr - hl ) * static_cast<float>( p.width ) * 0.02f;
			const float gy = 0.5f * ( hu - hd ) * static_cast<float>( p.height ) * 0.02f;
			const float weight = ( ox == 0 && oy == 0 ) ? 0.25f : ( ( ox == 0 || oy == 0 ) ? 0.125f : 0.0625f );
			tensorA += weight * gx * gx;
			tensorB += weight * gx * gy;
			tensorC += weight * gy * gy;

			if ( ox == 0 && oy == 0 ) {
				centerHeight = hc;
				centerGx = gx;
				centerGy = gy;
				laplacian = ( hl + hr + hd + hu - 4.0f * hc );
			}
		}
	}

	const float trace = tensorA + tensorC;
	const float diff = tensorA - tensorC;
	const float hyp = pSqrt( diff * diff + 4.0f * tensorB * tensorB );
	const float coherence = pClamp( hyp / pMax( trace, 1e-7f ), 0.0f, 1.0f );
	// Principal gradient angle theta -> crease tangent is perpendicular (theta + pi/2).
	const float gradAngle = 0.5f * pAtan2( 2.0f * tensorB, diff );
	const float tanX = -pSin( gradAngle );
	const float tanY = pCos( gradAngle );
	const float roughDelta = pClamp( -0.18f * centerHeight + 0.08f * pAbs( laplacian ), -0.25f, 0.25f );

	ProceduralBakeSample out{};
	out.primary = makeF4( centerGx, centerGy, centerHeight, coherence );
	out.secondary = makeF4( tanX, tanY, laplacian, roughDelta );
	return out;
}

// ============================================================================
// Bake 3: Deterministic Tileable Woven Textile Micro-Weave
//   Supports Plain, Twill (2/2), Satin (5-harness), Herringbone (chevron twill)
//   + analytical yarn cross-section, helical ply twist, fiber tangent, and
//   Estevez-Kulla Charlie sheen micro-fiber grazing response.
//   primary   = (slopeX, slopeY, height01, ao01)
//   secondary = (fiberTangentX, fiberTangentY, charlieSheen, yarnMask01)
// ============================================================================

inline uint32_t weaveUnitPeriod( uint32_t pattern ) {
	if ( pattern == WeavePatternTwill )
		return 4u;
	if ( pattern == WeavePatternSatin )
		return 5u;
	if ( pattern == WeavePatternHerringbone )
		return 8u;
	return 2u; // Plain
}

inline uint32_t snapWeaveRepeats( float threadsPerCm, float spanCm, uint32_t unitCell ) {
	const float raw = pMax( static_cast<float>( unitCell ), threadsPerCm * pMax( 0.1f, spanCm ) );
	const uint32_t blocks = static_cast<uint32_t>( pFloor( raw / static_cast<float>( unitCell ) + 0.5f ) );
	const uint32_t safeBlocks = blocks > 0u ? blocks : 1u;
	return safeBlocks * unitCell;
}

inline bool isWarpOverWeft( uint32_t warpIdx, uint32_t weftIdx, uint32_t pattern ) {
	if ( pattern == WeavePatternTwill ) {
		return ( ( warpIdx + weftIdx ) % 4u ) < 2u;
	}
	if ( pattern == WeavePatternSatin ) {
		return ( ( warpIdx + 2u * weftIdx ) % 5u ) == 0u;
	}
	if ( pattern == WeavePatternHerringbone ) {
		const uint32_t col = warpIdx % 8u;
		const uint32_t shifted = ( col < 4u ) ? ( col + weftIdx ) : ( ( 7u - col ) + weftIdx + 2u );
		return ( shifted % 4u ) < 2u;
	}
	return ( ( warpIdx + weftIdx ) % 2u ) == 0u; // Plain 1/1
}

inline float smoothWeaveCrimp( bool prevB, bool curB, bool nextB, float t ) {
	const float cPrev = prevB ? 1.0f : -1.0f;
	const float cCur = curB ? 1.0f : -1.0f;
	const float cNext = nextB ? 1.0f : -1.0f;
	const float edgeLo = 0.5f * ( cPrev + cCur );
	const float edgeHi = 0.5f * ( cCur + cNext );
	if ( t < 0.5f ) {
		const float s = t * 2.0f;
		const float w = s * s * ( 3.0f - 2.0f * s );
		return edgeLo + ( cCur - edgeLo ) * w;
	}
	const float s = ( t - 0.5f ) * 2.0f;
	const float w = s * s * ( 3.0f - 2.0f * s );
	return cCur + ( edgeHi - cCur ) * w;
}

// Evaluates (height01, ao01, yarnMask01, tangentAngleRad) at continuous periodic (u, v).
inline ProcFloat4 sampleWeaveGeometry( float u, float v, ORRA_PROC_PARAM_REF p ) {
	const uint32_t unitCell = weaveUnitPeriod( p.weavePattern );
	const uint32_t warpN = snapWeaveRepeats( p.endsPerCm, p.weaveSpanCm, unitCell );
	const uint32_t weftN = snapWeaveRepeats( p.picksPerCm, p.weaveSpanCm, unitCell );

	const float gx = pWrap01( u ) * static_cast<float>( warpN );
	const float gy = pWrap01( v ) * static_cast<float>( weftN );
	const uint32_t warpIdx = static_cast<uint32_t>( pFloor( gx ) ) % warpN;
	const uint32_t weftIdx = static_cast<uint32_t>( pFloor( gy ) ) % weftN;
	const float fx = gx - pFloor( gx ); // [0, 1) across warp width
	const float fy = gy - pFloor( gy ); // [0, 1) across weft width

	const float halfW = 0.5f * pClamp( p.yarnWidthRatio, 0.35f, 0.98f );
	const float crimp = pClamp( p.crimpAmplitude, 0.05f, 0.95f );

	// Smooth crimp wave along each yarn from local cell + periodic neighbors.
	const bool curOver = isWarpOverWeft( warpIdx, weftIdx, p.weavePattern );
	const bool prevYOver = isWarpOverWeft( warpIdx, ( weftIdx + weftN - 1u ) % weftN, p.weavePattern );
	const bool nextYOver = isWarpOverWeft( warpIdx, ( weftIdx + 1u ) % weftN, p.weavePattern );
	const bool prevXOver = isWarpOverWeft( ( warpIdx + warpN - 1u ) % warpN, weftIdx, p.weavePattern );
	const bool nextXOver = isWarpOverWeft( ( warpIdx + 1u ) % warpN, weftIdx, p.weavePattern );

	const float warpCrimp = smoothWeaveCrimp( prevYOver, curOver, nextYOver, fy );
	const float weftCrimp = -smoothWeaveCrimp( prevXOver, curOver, nextXOver, fx );

	// Lenticular yarn cross-section + helical ply micro-groove.
	const float dxWarp = ( fx - 0.5f ) / halfW;
	const float dyWeft = ( fy - 0.5f ) / halfW;
	const float warpMask = pMax( 0.0f, 1.0f - dxWarp * dxWarp );
	const float weftMask = pMax( 0.0f, 1.0f - dyWeft * dyWeft );

	const float twistSlope = pSin( pClamp( p.twistAngleRad, -1.2f, 1.2f ) );
	const float warpPly = 0.06f * pSin( kProcTwoPi * ( fy * 3.0f + dxWarp * twistSlope * 2.0f ) );
	const float weftPly = 0.06f * pSin( kProcTwoPi * ( fx * 3.0f + dyWeft * twistSlope * 2.0f ) );

	const float warpH = ( warpMask > 0.0f )
							? ( 0.50f + 0.28f * crimp * warpCrimp + ( 0.22f + warpPly ) * pSqrt( warpMask ) )
							: 0.0f;
	const float weftH = ( weftMask > 0.0f )
							? ( 0.50f + 0.28f * crimp * weftCrimp + ( 0.22f + weftPly ) * pSqrt( weftMask ) )
							: 0.0f;

	const float height01 = pClamp( pMax( warpH, weftH ), 0.0f, 1.0f );
	const float warpDominance = pSmoothstep( -0.06f, 0.06f, warpH - weftH );
	const float yarnCoverage = pMax( pSqrt( warpMask ), pSqrt( weftMask ) );
	const float yarnMask01 = ( yarnCoverage > 1e-4f ) ? warpDominance : 0.5f;
	const float ao01 = pClamp( 0.18f + 0.82f * height01 * ( 0.45f + 0.55f * yarnCoverage ), 0.0f, 1.0f );

	// Fiber tangent angle: warp runs along +Y (pi/2) + twist, weft runs along +X (0) + twist.
	const float warpAngle = 0.5f * kProcPi + p.twistAngleRad * ( 0.5f + 0.5f * dxWarp );
	const float weftAngle = p.twistAngleRad * ( 0.5f + 0.5f * dyWeft );
	const float tangentAngle = weftAngle + ( warpAngle - weftAngle ) * warpDominance;

	return makeF4( height01, ao01, yarnMask01, tangentAngle );
}

// Estevez & Kulla (2017) Charlie microfacet sheen NDF evaluated at grazing angle sinTheta.
inline float evaluateCharlieSheenNdf( float roughness, float sinTheta ) {
	const float alpha = pClamp( roughness, 0.05f, 1.0f );
	const float invAlpha = 1.0f / alpha;
	const float s = pClamp( sinTheta, 1e-4f, 1.0f );
	return ( ( 2.0f + invAlpha ) * pPow( s, invAlpha ) ) / kProcTwoPi;
}

inline ProceduralBakeSample evaluateWovenTextileMicroWeave( uint32_t x, uint32_t y, ORRA_PROC_PARAM_REF p ) {
	const float invW = 1.0f / static_cast<float>( p.width > 0u ? p.width : 1u );
	const float invH = 1.0f / static_cast<float>( p.height > 0u ? p.height : 1u );
	const float u = ( static_cast<float>( x ) + 0.5f ) * invW;
	const float v = ( static_cast<float>( y ) + 0.5f ) * invH;

	const ProcFloat4 c = sampleWeaveGeometry( u, v, p );
	const float hL = sampleWeaveGeometry( pWrap01( u - invW ), v, p ).x;
	const float hR = sampleWeaveGeometry( pWrap01( u + invW ), v, p ).x;
	const float hD = sampleWeaveGeometry( u, pWrap01( v - invH ), p ).x;
	const float hU = sampleWeaveGeometry( u, pWrap01( v + invH ), p ).x;

	const float slopeGain = pMax( 0.005f, p.slopeRms ) * 6.0f;
	const float slopeX = ( hL - hR ) * slopeGain;
	const float slopeY = ( hD - hU ) * slopeGain;

	// Micro-normal tilt drives grazing micro-fiber Charlie sheen exposure.
	const float normInvLen = 1.0f / pSqrt( slopeX * slopeX + slopeY * slopeY + 1.0f );
	const float nz = normInvLen;
	const float sinTheta = pSqrt( pClamp( 1.0f - nz * nz, 0.04f, 1.0f ) );
	const float rawCharlie = evaluateCharlieSheenNdf( p.charlieRoughness, sinTheta );
	const float peakCharlie = evaluateCharlieSheenNdf( p.charlieRoughness, 1.0f );
	const float charlieSheen = pClamp( ( rawCharlie / pMax( 1e-4f, peakCharlie ) ) * c.y, 0.0f, 1.0f );

	const float tx = pCos( c.w );
	const float ty = pSin( c.w );

	ProceduralBakeSample out{};
	out.primary = makeF4( slopeX, slopeY, c.x, c.y );
	out.secondary = makeF4( tx, ty, charlieSheen, c.z );
	return out;
}

// ============================================================================
// Bake 4: Deterministic Tileable Blue-Noise Scatter & Divergence-Free Flow
//   primary   = (blueNoise01, flowX, flowY, curlMagnitude)
//   secondary = (strataJitterX, strataJitterY, densityWeight, divergence)
// ============================================================================

inline float sampleStreamFunction( float u, float v, ORRA_PROC_PARAM_REF p ) {
	const uint32_t octaves = p.flowOctaves < 1u ? 1u : ( p.flowOctaves > 6u ? 6u : p.flowOctaves );
	uint32_t freq = p.flowBaseFrequency < 2u ? 2u : p.flowBaseFrequency;
	float amp = p.flowAmplitude;
	float psi = 0.0f;
	float normSum = 0.0f;
	for ( uint32_t oct = 0u; oct < octaves; ++oct ) {
		psi += amp * periodicValueNoise( u, v, freq, freq, p.seed + 307u + oct * 29u );
		normSum += amp;
		freq = freq * 2u;
		amp *= 0.5f;
	}
	return ( normSum > 1e-6f ) ? ( psi / normSum ) : 0.0f;
}

inline ProcFloat2 sampleCurlVelocity( int ix, int iy, uint32_t w, uint32_t h, ORRA_PROC_PARAM_REF p ) {
	const float invW = 1.0f / static_cast<float>( w > 0u ? w : 1u );
	const float invH = 1.0f / static_cast<float>( h > 0u ? h : 1u );
	const float u = ( static_cast<float>( wrapIdx( ix, w ) ) + 0.5f ) * invW;
	const float v = ( static_cast<float>( wrapIdx( iy, h ) ) + 0.5f ) * invH;

	const float psiUp = sampleStreamFunction( u, pWrap01( v + invH ), p );
	const float psiDn = sampleStreamFunction( u, pWrap01( v - invH ), p );
	const float psiRt = sampleStreamFunction( pWrap01( u + invW ), v, p );
	const float psiLt = sampleStreamFunction( pWrap01( u - invW ), v, p );

	// v = (+dPsi/dy, -dPsi/dx) -> analytically divergence-free on the periodic grid!
	const float vx = 0.5f * ( psiUp - psiDn ) * static_cast<float>( h ) * 0.25f;
	const float vy = -0.5f * ( psiRt - psiLt ) * static_cast<float>( w ) * 0.25f;
	return makeF2( vx, vy );
}

ORRA_PROC_CONST float kBlueNoiseGaussW[5] = { 0.06136f, 0.24477f, 0.38774f, 0.24477f, 0.06136f };

inline ProceduralBakeSample evaluateBlueNoiseScatterFlow( uint32_t x, uint32_t y, ORRA_PROC_PARAM_REF p ) {
	const uint32_t w = p.width > 0u ? p.width : 1u;
	const uint32_t h = p.height > 0u ? p.height : 1u;

	// 5x5 periodic Gaussian high-pass of white hash produces a tileable blue-noise spectrum
	// (strongly suppressed DC and low frequencies, uniform high-frequency energy).
	float lowPass = 0.0f;
	float centerWhite = 0.0f;
	for ( int dy = -2; dy <= 2; ++dy ) {
		const float wy = kBlueNoiseGaussW[dy + 2];
		for ( int dx = -2; dx <= 2; ++dx ) {
			const float wx = kBlueNoiseGaussW[dx + 2];
			const uint32_t hVal =
				hash2DPeriodic( static_cast<int>( x ) + dx, static_cast<int>( y ) + dy, w, h, p.seed + 401u );
			const float sample = hashToUnit01( hVal );
			lowPass += ( wx * wy ) * sample;
			if ( dx == 0 && dy == 0 )
				centerWhite = sample;
		}
	}
	const float hp = centerWhite - lowPass;
	const float blueNoise01 = pClamp( 0.5f + 0.5f * pSafeTanh( hp * 3.8f ), 0.0f, 1.0f );

	// Divergence-free curl flow & discrete divergence verification term.
	const int ix = static_cast<int>( x );
	const int iy = static_cast<int>( y );
	const ProcFloat2 vel = sampleCurlVelocity( ix, iy, w, h, p );
	const float curlMag = pSqrt( vel.x * vel.x + vel.y * vel.y );
	const float vxR = sampleCurlVelocity( ix + 1, iy, w, h, p ).x;
	const float vxL = sampleCurlVelocity( ix - 1, iy, w, h, p ).x;
	const float vyU = sampleCurlVelocity( ix, iy + 1, w, h, p ).y;
	const float vyD = sampleCurlVelocity( ix, iy - 1, w, h, p ).y;
	const float divergence =
		0.5f * ( vxR - vxL ) / static_cast<float>( h ) + 0.5f * ( vyU - vyD ) / static_cast<float>( w );

	// Stratified sub-texel scatter jitter + blue-noise density weight.
	const uint32_t hJit = hash2DPeriodic( ix, iy, w, h, p.seed + 509u );
	const float jx = hashToUnit01( hashU32( hJit ^ 0x9E3779B9u ) );
	const float jy = hashToUnit01( hashU32( hJit ^ 0x85EBCA77u ) );
	const float densityWeight = 0.5f + 0.5f * pClamp( curlMag, 0.0f, 1.0f );

	ProceduralBakeSample out{};
	out.primary = makeF4( blueNoise01, vel.x, vel.y, curlMag );
	out.secondary = makeF4( jx, jy, densityWeight, divergence );
	return out;
}

// ============================================================================
// Bake 5: Planckian Blackbody Thermal LUT (800 K - 20,000 K)
//   CIE 1931 2-deg analytic observer (Wyman, Sloan & Shirley 2013) ->
//   simultaneous Linear Rec.709 (primary) and ACEScg AP1 (secondary).
//   primary   = (rec709R, rec709G, rec709B, log2LuminanceCdM2)
//   secondary = (acesCgR, acesCgG, acesCgB, kelvin)
// ============================================================================

inline ProcFloat3 cie1931XyzObserver( float lambdaNm ) {
	const float tx1 = ( lambdaNm - 442.0f ) * ( lambdaNm < 442.0f ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( lambdaNm < 599.8f ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( lambdaNm < 501.1f ? 0.0490f : 0.0382f );
	const float xBar = 0.362f * pExp( -0.5f * tx1 * tx1 ) + 1.056f * pExp( -0.5f * tx2 * tx2 ) -
					   0.065f * pExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( lambdaNm < 568.8f ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( lambdaNm < 530.9f ? 0.0613f : 0.0322f );
	const float yBar = 0.821f * pExp( -0.5f * ty1 * ty1 ) + 0.286f * pExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( lambdaNm < 437.0f ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( lambdaNm < 459.0f ? 0.0385f : 0.0725f );
	const float zBar = 1.217f * pExp( -0.5f * tz1 * tz1 ) + 0.681f * pExp( -0.5f * tz2 * tz2 );

	return makeF3( pMax( 0.0f, xBar ), pMax( 0.0f, yBar ), pMax( 0.0f, zBar ) );
}

inline float thermalLutIndexToKelvin( uint32_t idx, uint32_t lutSize, float minK, float maxK,
									  uint32_t logSpacing ) {
	const float t = ( lutSize > 1u )
						? pClamp( static_cast<float>( idx ) / static_cast<float>( lutSize - 1u ), 0.0f, 1.0f )
						: 0.0f;
	const float lo = pMax( 100.0f, minK );
	const float hi = pMax( lo + 1.0f, maxK );
	if ( logSpacing != 0u ) {
		const float lLo = pLog2( lo );
		const float lHi = pLog2( hi );
		return pExp2( lLo + t * ( lHi - lLo ) );
	}
	return lo + t * ( hi - lo );
}

inline ProceduralBakeSample evaluatePlanckianThermalAtKelvin( float kelvin, float stepNm ) {
	const float k = pClamp( kelvin, 500.0f, 50000.0f );
	const float dNm = pClamp( stepNm, 1.0f, 10.0f );
	// Micrometre-scaled Planck constant: 683e-9 * 2 * h * c^2 * 1e30 = 81348235.01472797
	const float c1Scaled = 81348235.01472797f * dNm;
	const float c2UmK = 14387.768775039337f;

	float sumX = 0.0f;
	float sumY = 0.0f;
	float sumZ = 0.0f;

	const uint32_t steps = static_cast<uint32_t>( pFloor( ( 780.0f - 380.0f ) / dNm + 0.5f ) ) + 1u;
	for ( uint32_t s = 0u; s < steps; ++s ) {
		const float nm = 380.0f + static_cast<float>( s ) * dNm;
		if ( nm > 780.01f )
			break;
		const float wEdge = ( s == 0u || s + 1u == steps ) ? 0.5f : 1.0f;
		const float mu = nm * 0.001f;
		const float mu2 = mu * mu;
		const float mu5 = mu2 * mu2 * mu;
		const float expo = pClamp( c2UmK / ( mu * k ), 1e-4f, 80.0f );
		const float denom = mu5 * ( pExp( expo ) - 1.0f );
		const float power = ( wEdge * c1Scaled ) / pMax( 1e-30f, denom );
		const ProcFloat3 obs = cie1931XyzObserver( nm );
		sumX += obs.x * power;
		sumY += obs.y * power;
		sumZ += obs.z * power;
	}

	// CIE 1931 XYZ -> Linear Rec.709 (sRGB)
	float r709 = 3.2409699419f * sumX - 1.5373831776f * sumY - 0.4986107603f * sumZ;
	float g709 = -0.9692436363f * sumX + 1.8759675015f * sumY + 0.0415550574f * sumZ;
	float b709 = 0.0556300797f * sumX - 0.2039769589f * sumY + 1.0569715142f * sumZ;
	r709 = pMax( 0.0f, r709 );
	g709 = pMax( 0.0f, g709 );
	b709 = pMax( 0.0f, b709 );
	const float lum709 =
		pMax( 1e-30f, 0.2126390059f * r709 + 0.7151686788f * g709 + 0.0721923154f * b709 );
	const float invLum709 = 1.0f / lum709;

	// CIE 1931 XYZ -> Linear ACEScg (AP1, SMPTE ST 2065-1)
	float rAp1 = 1.6410233797f * sumX - 0.3248032942f * sumY - 0.2364246952f * sumZ;
	float gAp1 = -0.6636628587f * sumX + 1.6153315917f * sumY + 0.0167563477f * sumZ;
	float bAp1 = 0.0117218943f * sumX - 0.0082844420f * sumY + 0.9883948585f * sumZ;
	rAp1 = pMax( 0.0f, rAp1 );
	gAp1 = pMax( 0.0f, gAp1 );
	bAp1 = pMax( 0.0f, bAp1 );
	const float lumAp1 =
		pMax( 1e-30f, 0.2722287168f * rAp1 + 0.6740817658f * gAp1 + 0.0536895174f * bAp1 );
	const float invLumAp1 = 1.0f / lumAp1;

	ProceduralBakeSample out{};
	out.primary = makeF4( r709 * invLum709, g709 * invLum709, b709 * invLum709, pLog2( pMax( 1e-30f, sumY ) ) );
	out.secondary = makeF4( rAp1 * invLumAp1, gAp1 * invLumAp1, bAp1 * invLumAp1, k );
	return out;
}

inline ProceduralBakeSample evaluatePlanckianThermalLut( uint32_t idx, ORRA_PROC_PARAM_REF p ) {
	const float kelvin = thermalLutIndexToKelvin( idx, p.width, p.thermalMinKelvin, p.thermalMaxKelvin,
												  p.thermalLogSpacing );
	return evaluatePlanckianThermalAtKelvin( kelvin, p.thermalSpectralStepNm );
}

inline ProceduralBakeSample evaluateProceduralBakeTexel( uint32_t x, uint32_t y, ORRA_PROC_PARAM_REF p ) {
	if ( p.bakeKind == BakeKindMicroPoreCellularGrain )
		return evaluateMicroPoreCellularGrain( x, y, p );
	if ( p.bakeKind == BakeKindAnisotropicLinearStriae )
		return evaluateAnisotropicLinearStriae( x, y, p );
	if ( p.bakeKind == BakeKindWovenTextileMicroWeave )
		return evaluateWovenTextileMicroWeave( x, y, p );
	if ( p.bakeKind == BakeKindBlueNoiseScatterFlow )
		return evaluateBlueNoiseScatterFlow( x, y, p );
	return evaluatePlanckianThermalLut( x, p );
}

} // namespace detail

} // namespace procedural
} // namespace engine

#endif // ORRA_ENGINE_PROCEDURAL_PROCEDURAL_SURFACE_BAKES_H_INCLUDED
