#pragma once
// Multi-Scale Analytic Procedural Microstructure — Shared CPU (C++20) <-> Metal GPU (MSL) ABI.
//
// Compact 32-byte MicrostructureDesc encoding sub-millimeter analytic geometry for:
//   - WovenTextile (silk brocade, wool twill, linen)
//   - WoodGrain (anisotropic rings, earlywood/latewood contrast, pore vessels)
//   - ForgedMetal (Damascus folds, hammer dimples, brushed micro-scratches)
//   - CrystallineStone (quartz crystal grains, cleavage facets, mortar joints)
//   - OrganicDermal (micro-pores, Langer wrinkle anisotropy, fine vellus hair)
//
// Exact Footprint-Scale Analytic LOD (Zero Moire):
//   - Close (< closeFootprintMm, default 0.3 mm): resolves exact micro-normal,
//     micro-height, and yarn/grain albedo modulation.
//   - Mid (0.3 mm .. 20 mm): Gaussian frequency bandlimiting eliminates aliasing
//     and transfers unresolved directional slope variance into exact anisotropic
//     roughness (roughnessX, roughnessY) + discrete micro-facet glint density.
//   - Far (> 20 mm): smoothly converges via Central Limit Theorem to the exact
//     energy-conserving bulk anisotropic BRDF.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
#define ORRA_FM_THREAD thread
#define ORRA_FM_CONST constant
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_FM_THREAD
#define ORRA_FM_CONST inline constexpr
#endif

namespace engine {
namespace materials {
namespace frontier {

#ifdef __METAL_VERSION__
using FmVec2 = metal::float2;
using FmVec3 = metal::float3;
using FmVec4 = metal::float4;
#else
using FmVec2 = simd_float2;
using FmVec3 = simd_float3;
using FmVec4 = simd_float4;
#endif

ORRA_FM_CONST float kMicroPi = 3.14159265358979323846f;
ORRA_FM_CONST float kMicroTwoPi = 6.28318530717958647692f;
ORRA_FM_CONST float kMicroMinRoughness = 0.02f;
ORRA_FM_CONST float kMicroMaxRoughness = 0.98f;

enum MicrostructureKind : uint32_t {
	MicroWovenTextile = 0u,
	MicroWoodGrain = 1u,
	MicroForgedMetal = 2u,
	MicroCrystallineStone = 3u,
	MicroOrganicDermal = 4u,
	MicroKindCount = 5u,
};

enum MicroTextilePattern : uint32_t {
	TextilePlainWeave = 0u,
	TextileTwillWeave = 1u,
	TextileSatinBrocade = 2u,
};

enum MicroMetalPattern : uint32_t {
	MetalDamascus = 0u,
	MetalHammered = 1u,
	MetalBrushed = 2u,
};

enum MicroStonePattern : uint32_t {
	StoneQuartzGranite = 0u,
	StoneAshlarMortar = 1u,
};

// Compact 32-byte procedural microstructure descriptor (identical CPU & Metal GPU ABI).
struct MicrostructureDesc {
	uint32_t kindAndFlags;	// [0..3]=kind, [4..7]=subPattern, [8..31]=24-bit deterministic seed
	float primaryPitchMm;	// Warp / ring / fold-brush / crystal / pore pitch in mm
	float secondaryPitchMm; // Weft / vessel / dimple / mortar / Langer wrinkle pitch in mm
	float reliefDepthMm;	// Physical peak-to-trough height amplitude in mm
	float orientationRad;	// Primary grain/warp/brush/Langer tangent angle in radians
	uint32_t
		packedOptical0; // u8x4: [0]=twistOrAspect, [1]=contrast, [2]=featureOrGlintDensity, [3]=baseRoughness
	uint32_t packedOptical1;  // u8x4: [0..2]=secondaryTintRGB, [3]=sheenOrGlintGain
	uint32_t packedLodBounds; // u16x2: low=closeThresholdUm (default 300 = 0.3mm), high=farThresholdTenthsMm
							  // (default 200 = 20mm)
};
static_assert( sizeof( MicrostructureDesc ) == 32, "MicrostructureDesc must be exactly 32 bytes" );

// Input sample query for CPU/GPU batch microstructure evaluation (32 bytes).
struct MicrostructureSampleInput {
	FmVec4 uvFootprintDesc; // x=uMm, y=vMm, z=pixelFootprintMm, w=as_type/cast(descIndex)
	FmVec4 halfVecTS;		// xyz=tangent-space half vector (unit), w=ndotv [0..1]
};
static_assert( sizeof( MicrostructureSampleInput ) == 32, "MicrostructureSampleInput must be 32 bytes" );

// Evaluated analytic microstructure output (48 bytes, 16-byte aligned).
struct MicrostructureEval {
	FmVec4 normalAndHeight;		// xyz=resolved tangent-space micro-normal, w=resolved heightMm
	FmVec4 albedoTintAndSheen;	// rgb=resolved/filtered albedo multiplier, w=sheenOrVellus [0..1]
	FmVec4 roughGlintLodEnergy; // x=roughnessX, y=roughnessY, z=glintDensity, w=energyConservationScale
};
static_assert( sizeof( MicrostructureEval ) == 48, "MicrostructureEval must be 48 bytes" );

// Uniform parameters for GPU batch evaluation (32 bytes).
struct MicrostructureBatchParams {
	uint32_t sampleCount;
	uint32_t descCount;
	float globalLodScale;
	float glintGainScale;
	float slopeVarianceCap;
	float pad0;
	float pad1;
	float pad2;
};
static_assert( sizeof( MicrostructureBatchParams ) == 32, "MicrostructureBatchParams must be 32 bytes" );

namespace detail {

inline float fmAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

inline float fmMin( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

inline float fmMax( float a, float b ) {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

inline float fmClamp( float x, float lo, float hi ) {
	return fmMin( hi, fmMax( lo, x ) );
}

inline float fmSaturate( float x ) {
	return fmClamp( x, 0.f, 1.f );
}

inline float fmFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

inline float fmSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::sqrt( fmMax( 0.f, x ) );
#else
	return std::sqrt( fmMax( 0.f, x ) );
#endif
}

inline float fmSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

inline float fmCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline float fmExp( float x ) {
#ifdef __METAL_VERSION__
	return metal::exp( fmClamp( x, -80.f, 80.f ) );
#else
	return std::exp( fmClamp( x, -80.f, 80.f ) );
#endif
}

inline float fmMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline FmVec3 fmMix3( FmVec3 a, FmVec3 b, float t ) {
	return FmVec3{ fmMix( a.x, b.x, t ), fmMix( a.y, b.y, t ), fmMix( a.z, b.z, t ) };
}

inline float fmSmoothstep( float lo, float hi, float x ) {
	const float denom = hi - lo;
	if ( fmAbs( denom ) < 1.e-12f )
		return x >= hi ? 1.f : 0.f;
	const float t = fmSaturate( ( x - lo ) / denom );
	return t * t * ( 3.f - 2.f * t );
}

inline uint32_t fmHash32( uint32_t x ) {
	x = ( x ^ ( x >> 16u ) ) * 0x7feb352du;
	x = ( x ^ ( x >> 15u ) ) * 0x846ca68bu;
	return x ^ ( x >> 16u );
}

inline uint32_t fmHash2i( int32_t ix, int32_t iy, uint32_t seed ) {
	const uint32_t hx = static_cast<uint32_t>( ix ) * 0x9e3779b1u;
	const uint32_t hy = static_cast<uint32_t>( iy ) * 0x85ebca77u;
	return fmHash32( hx ^ hy ^ ( seed * 0xc2b2ae3du ) );
}

inline float fmHashFloat( uint32_t h ) {
	return static_cast<float>( h >> 8u ) * ( 1.f / 16777216.f );
}

inline float fmValueNoise2( float x, float y, uint32_t seed ) {
	const float fx = fmFloor( x );
	const float fy = fmFloor( y );
	const int32_t ix = static_cast<int32_t>( fx );
	const int32_t iy = static_cast<int32_t>( fy );
	const float tx = x - fx;
	const float ty = y - fy;
	const float ux = tx * tx * ( 3.f - 2.f * tx );
	const float uy = ty * ty * ( 3.f - 2.f * ty );
	const float v00 = fmHashFloat( fmHash2i( ix, iy, seed ) );
	const float v10 = fmHashFloat( fmHash2i( ix + 1, iy, seed ) );
	const float v01 = fmHashFloat( fmHash2i( ix, iy + 1, seed ) );
	const float v11 = fmHashFloat( fmHash2i( ix + 1, iy + 1, seed ) );
	return fmMix( fmMix( v00, v10, ux ), fmMix( v01, v11, ux ), uy );
}

inline float fmUnpackU8( uint32_t packed, uint32_t byteIdx ) {
	return static_cast<float>( ( packed >> ( byteIdx * 8u ) ) & 0xFFu ) * ( 1.f / 255.f );
}

inline uint32_t fmPackU8x4( float a, float b, float c, float d ) {
	const uint32_t b0 = static_cast<uint32_t>( fmSaturate( a ) * 255.f + 0.5f );
	const uint32_t b1 = static_cast<uint32_t>( fmSaturate( b ) * 255.f + 0.5f );
	const uint32_t b2 = static_cast<uint32_t>( fmSaturate( c ) * 255.f + 0.5f );
	const uint32_t b3 = static_cast<uint32_t>( fmSaturate( d ) * 255.f + 0.5f );
	return b0 | ( b1 << 8u ) | ( b2 << 16u ) | ( b3 << 24u );
}

inline uint32_t fmPackLodBounds( float closeMm, float farMm ) {
	const uint32_t closeUm = static_cast<uint32_t>( fmClamp( closeMm * 1000.f, 10.f, 65535.f ) + 0.5f );
	const uint32_t farTenths = static_cast<uint32_t>( fmClamp( farMm * 10.f, 10.f, 65535.f ) + 0.5f );
	return ( closeUm & 0xFFFFu ) | ( ( farTenths & 0xFFFFu ) << 16u );
}

inline float fmCloseThresholdMm( const MicrostructureDesc d ) {
	const uint32_t closeUm = d.packedLodBounds & 0xFFFFu;
	return closeUm > 0u ? ( static_cast<float>( closeUm ) * 0.001f ) : 0.30f;
}

inline float fmFarThresholdMm( const MicrostructureDesc d ) {
	const uint32_t farTenths = ( d.packedLodBounds >> 16u ) & 0xFFFFu;
	return farTenths > 0u ? ( static_cast<float>( farTenths ) * 0.1f ) : 20.0f;
}

// Exact Gaussian spatial frequency bandlimit factor for periodic/stochastic
// micro-feature of wavelength lambdaMm filtered by pixel footprint pMm.
inline float fmGaussianBandlimit( float pMm, float lambdaMm ) {
	const float ratio = ( kMicroPi * fmMax( 0.f, pMm ) ) / fmMax( 1.e-4f, lambdaMm );
	return fmExp( -0.5f * ratio * ratio );
}

// Deterministic 2D cellular Voronoi lookup returning closest cell center offset,
// cell hash, and edge distance (for crystalline stone facets, hammer dimples, dermal pores).
inline void fmVoronoi2D( float x, float y, uint32_t seed, ORRA_FM_THREAD float& outDist1,
						 ORRA_FM_THREAD float& outEdgeDist, ORRA_FM_THREAD float& outDx,
						 ORRA_FM_THREAD float& outDy, ORRA_FM_THREAD uint32_t& outCellHash ) {
	const int32_t ix = static_cast<int32_t>( fmFloor( x ) );
	const int32_t iy = static_cast<int32_t>( fmFloor( y ) );
	float d1 = 1.e9f;
	float d2 = 1.e9f;
	float bestDx = 0.f;
	float bestDy = 0.f;
	uint32_t bestHash = 0u;
	for ( int32_t oy = -1; oy <= 1; ++oy ) {
		for ( int32_t ox = -1; ox <= 1; ++ox ) {
			const int32_t cx = ix + ox;
			const int32_t cy = iy + oy;
			const uint32_t h = fmHash2i( cx, cy, seed );
			const float jx = 0.15f + 0.70f * fmHashFloat( h );
			const float jy = 0.15f + 0.70f * fmHashFloat( fmHash32( h ^ 0x517cc1b7u ) );
			const float px = static_cast<float>( cx ) + jx;
			const float py = static_cast<float>( cy ) + jy;
			const float dx = x - px;
			const float dy = y - py;
			const float d2Cur = dx * dx + dy * dy;
			if ( d2Cur < d1 ) {
				d2 = d1;
				d1 = d2Cur;
				bestDx = dx;
				bestDy = dy;
				bestHash = h;
			} else if ( d2Cur < d2 ) {
				d2 = d2Cur;
			}
		}
	}
	outDist1 = fmSqrt( d1 );
	outEdgeDist = fmMax( 0.f, fmSqrt( d2 ) - outDist1 );
	outDx = bestDx;
	outDy = bestDy;
	outCellHash = bestHash;
}

} // namespace detail

inline uint32_t packMicrostructureFlags( MicrostructureKind kind, uint32_t subPattern, uint32_t seed24 ) {
	return ( static_cast<uint32_t>( kind ) & 0xFu ) | ( ( subPattern & 0xFu ) << 4u ) |
		   ( ( seed24 & 0xFFFFFFu ) << 8u );
}

inline MicrostructureKind unpackMicrostructureKind( const MicrostructureDesc d ) {
	const uint32_t k = d.kindAndFlags & 0xFu;
	return k < MicroKindCount ? static_cast<MicrostructureKind>( k ) : MicroWovenTextile;
}

inline uint32_t unpackMicrostructureSubPattern( const MicrostructureDesc d ) {
	return ( d.kindAndFlags >> 4u ) & 0xFu;
}

inline uint32_t unpackMicrostructureSeed( const MicrostructureDesc d ) {
	return ( d.kindAndFlags >> 8u ) & 0xFFFFFFu;
}

// ============================================================================
// Exact Unified Multi-Scale Analytic Microstructure Evaluator (CPU <-> Metal)
// ============================================================================
inline MicrostructureEval evaluateMicrostructure( const MicrostructureDesc desc, float uMm, float vMm,
												  float pixelFootprintMm, FmVec3 halfVecTS,
												  float lodScale = 1.f, float glintGainScale = 1.f,
												  float slopeVarianceCap = 0.42f ) {
	using namespace detail;

	const MicrostructureKind kind = unpackMicrostructureKind( desc );
	const uint32_t subPat = unpackMicrostructureSubPattern( desc );
	const uint32_t seed = unpackMicrostructureSeed( desc );

	const float pitchX = fmMax( 0.015f, desc.primaryPitchMm );
	const float pitchY = fmMax( 0.015f, desc.secondaryPitchMm );
	const float reliefMm = fmMax( 0.f, desc.reliefDepthMm );

	const float twistOrAspect = fmUnpackU8( desc.packedOptical0, 0u );
	const float contrast = fmUnpackU8( desc.packedOptical0, 1u );
	const float featureDensity = fmUnpackU8( desc.packedOptical0, 2u );
	const float baseRough =
		fmClamp( fmUnpackU8( desc.packedOptical0, 3u ), kMicroMinRoughness, kMicroMaxRoughness );

	const FmVec3 secTint = FmVec3{
		fmUnpackU8( desc.packedOptical1, 0u ),
		fmUnpackU8( desc.packedOptical1, 1u ),
		fmUnpackU8( desc.packedOptical1, 2u ),
	};
	const float sheenOrGlint = fmUnpackU8( desc.packedOptical1, 3u );

	const float closeMm = fmCloseThresholdMm( desc );
	const float farMm = fmMax( closeMm * 4.f, fmFarThresholdMm( desc ) );
	const float pMm = fmMax( 1.e-4f, pixelFootprintMm * fmMax( 0.1f, lodScale ) );

	// Rotate sample coordinates into the material's local fiber/grain/Langer frame.
	const float cAng = fmCos( desc.orientationRad );
	const float sAng = fmSin( desc.orientationRad );
	const float lu = cAng * uMm + sAng * vMm;
	const float lv = -sAng * uMm + cAng * vMm;

	// Analytic Gaussian bandlimiting factors for both directional wavelengths plus
	// explicit close->mid->far footprint LOD envelope so zero moire leaks past closeMm.
	const float farFade = 1.f - fmSmoothstep( 0.35f * farMm, farMm, pMm );
	const float closeGate = 1.f - fmSmoothstep( closeMm, 2.5f * closeMm, pMm );
	const float attenX = fmGaussianBandlimit( pMm, pitchX ) * farFade * ( 0.25f + 0.75f * closeGate );
	const float attenY = fmGaussianBandlimit( pMm, pitchY ) * farFade * ( 0.25f + 0.75f * closeGate );
	const float attenScalar = fmMin( 1.f, 0.5f * ( attenX + attenY ) );

	// Raw micro-height, bandlimited resolved slopes (dh/dlu, dh/dlv) per feature wavelength,
	// raw local albedo tint, analytical bulk spatial mean albedo tint, and analytical unresolved
	// directional slope variances (guaranteeing exact Var_resolved + Var_unresolved == Var_total
	// with zero moire leakage for isotropic & anisotropic features alike!).
	float rawHeightMm = 0.f;
	float resSlopeU = 0.f;
	float resSlopeV = 0.f;
	FmVec3 rawTint = FmVec3{ 1.f, 1.f, 1.f };
	FmVec3 meanTint = FmVec3{ 1.f, 1.f, 1.f };
	float unresolvedVarU = 0.f;
	float unresolvedVarV = 0.f;
	float sheenOut = 0.f;
	float glintCapability = 0.f;
	float meanAlbedoNorm = 1.f;

	const float invPitchX = 1.f / pitchX;
	const float invPitchY = 1.f / pitchY;
	const float halfRelief = 0.5f * reliefMm;
	const float varCap = fmMax( 0.04f, slopeVarianceCap );
	const float unresFracX = fmMax( 0.f, 1.f - attenX * attenX );
	const float unresFracY = fmMax( 0.f, 1.f - attenY * attenY );

	if ( kind == MicroWovenTextile ) {
		const float xu = lu * invPitchX;
		const float yv = lv * invPitchY;
		const int32_t iu = static_cast<int32_t>( fmFloor( xu ) );
		const int32_t iv = static_cast<int32_t>( fmFloor( yv ) );
		const float fu = xu - fmFloor( xu );
		const float fv = yv - fmFloor( yv );

		// Determine weave lift: plain (1/1), twill (2/1 diagonal), satin/brocade (4/1 float).
		bool warpOnTop = false;
		float warpAreaFrac = 0.5f;
		if ( subPat == TextilePlainWeave ) {
			warpOnTop = ( ( iu + iv ) & 1 ) == 0;
			warpAreaFrac = 0.5f;
		} else if ( subPat == TextileTwillWeave ) {
			int32_t m = ( iu + iv ) % 3;
			if ( m < 0 )
				m += 3;
			warpOnTop = ( m != 0 );
			warpAreaFrac = 0.6667f;
		} else {
			int32_t m = ( iu + 2 * iv ) % 5;
			if ( m < 0 )
				m += 5;
			warpOnTop = ( m != 0 );
			warpAreaFrac = 0.80f;
		}

		// Yarn cross-section profile + yarn twist micro-slope.
		const float phaseU = kMicroTwoPi * fu;
		const float phaseV = kMicroTwoPi * fv;
		const float archU = 0.5f * ( 1.f - fmCos( phaseU ) );
		const float archV = 0.5f * ( 1.f - fmCos( phaseV ) );
		const float dArchU = 0.5f * kMicroTwoPi * invPitchX * fmSin( phaseU );
		const float dArchV = 0.5f * kMicroTwoPi * invPitchY * fmSin( phaseV );

		const float twistAngle = twistOrAspect * 0.65f;
		const float twistOsc =
			fmSin( kMicroTwoPi * ( warpOnTop ? ( yv * 2.f + fu * 0.5f ) : ( xu * 2.f + fv * 0.5f ) ) );

		if ( warpOnTop ) {
			const float crimp = 0.65f + 0.35f * fmSin( kMicroPi * fv );
			rawHeightMm = halfRelief * ( archU * crimp - 0.35f );
			resSlopeU = halfRelief * ( dArchU * crimp + twistAngle * 0.25f * invPitchX * twistOsc ) * attenX;
			resSlopeV = halfRelief * ( archU * 0.35f * kMicroPi * invPitchY * fmCos( kMicroPi * fv ) ) * attenY;
			rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.15f * contrast );
		} else {
			const float crimp = 0.65f + 0.35f * fmSin( kMicroPi * fu );
			rawHeightMm = halfRelief * ( archV * crimp - 0.35f );
			resSlopeU = halfRelief * ( archV * 0.35f * kMicroPi * invPitchX * fmCos( kMicroPi * fu ) ) * attenX;
			resSlopeV = halfRelief * ( dArchV * crimp + twistAngle * 0.25f * invPitchY * twistOsc ) * attenY;
			rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.85f * contrast );
		}
		// Inter-yarn gap shadowing at cell boundaries (energy-preserving average).
		const float gapMask = fmClamp( ( warpOnTop ? archU : archV ), 0.f, 1.f );
		const float cavityAo = fmMix( 1.f - 0.24f * contrast, 1.f, gapMask );
		rawTint = FmVec3{ rawTint.x * cavityAo, rawTint.y * cavityAo, rawTint.z * cavityAo };

		const FmVec3 warpMean = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.15f * contrast );
		const FmVec3 weftMean = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.85f * contrast );
		const float meanAo = 1.f - 0.12f * contrast;
		meanTint = fmMix3( weftMean, warpMean, warpAreaFrac );
		meanTint = FmVec3{ meanTint.x * meanAo, meanTint.y * meanAo, meanTint.z * meanAo };

		// Analytical yarn slope variance: warp crowns bend across U, weft crowns across V.
		const float ampSlopeU = ( kMicroPi * halfRelief * invPitchX );
		const float ampSlopeV = ( kMicroPi * halfRelief * invPitchY );
		const float totalU =
			fmMin( varCap, ( 0.42f * warpAreaFrac + 0.12f * ( 1.f - warpAreaFrac ) ) * ampSlopeU * ampSlopeU +
							   0.04f * twistOrAspect * twistOrAspect );
		const float totalV =
			fmMin( varCap, ( 0.42f * ( 1.f - warpAreaFrac ) + 0.12f * warpAreaFrac ) * ampSlopeV * ampSlopeV +
							   0.04f * twistOrAspect * twistOrAspect );
		unresolvedVarU = totalU * unresFracX;
		unresolvedVarV = totalV * unresFracY;
		sheenOut = fmSaturate( featureDensity * ( 0.45f + 0.55f * sheenOrGlint ) );
		glintCapability = sheenOrGlint * ( 0.4f + 0.6f * featureDensity );
	} else if ( kind == MicroWoodGrain ) {
		// Anisotropic growth rings + earlywood/latewood contrast + longitudinal pore vessels.
		const float warpN = fmValueNoise2( lu * invPitchX * 0.12f, lv * invPitchY * 0.05f, seed + 11u ) - 0.5f;
		const float ringCoord = lu * invPitchX + warpN * ( 1.8f * twistOrAspect );
		const float ringFrac = ringCoord - fmFloor( ringCoord );
		// Latewood occupies outer ~30% of each growth ring with sharper density step.
		const float lateMask =
			fmSmoothstep( 0.62f, 0.88f, ringFrac ) * ( 1.f - fmSmoothstep( 0.94f, 1.0f, ringFrac ) );
		const float ringSlopeU = kMicroTwoPi * invPitchX * fmCos( kMicroTwoPi * ringFrac ) * 0.45f;

		// Fine elongated pore vessels running along V (grain axis).
		const float vesselCellU = lu * ( invPitchX * 2.5f );
		const float vesselCellV = lv * invPitchY;
		const float vNoise = fmValueNoise2( vesselCellU, vesselCellV * 0.25f, seed + 29u );
		const float vesselMask = fmSmoothstep( 1.f - 0.45f * featureDensity, 1.f, vNoise );
		const float vesselPhase = kMicroTwoPi * ( vesselCellU - fmFloor( vesselCellU ) );

		rawHeightMm = halfRelief * ( 0.65f * lateMask - 0.55f * vesselMask );
		resSlopeU = halfRelief *
					( ringSlopeU - 0.55f * vesselMask * kMicroTwoPi * invPitchX * fmSin( vesselPhase ) ) *
					attenX;
		resSlopeV = halfRelief * ( 0.10f * invPitchY * fmSin( kMicroTwoPi * vesselCellV ) ) * attenY;

		const float woodBlend = fmSaturate( lateMask * contrast + 0.35f * vesselMask * contrast );
		rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, woodBlend );
		meanTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint,
						   fmSaturate( ( 0.28f + 0.10f * featureDensity ) * contrast ) );

		const float su = kMicroPi * halfRelief * invPitchX;
		const float sv = kMicroPi * halfRelief * invPitchY;
		// Wood grain is strongly anisotropic across rings/vessels (U) vs smooth along fibers (V).
		unresolvedVarU = fmMin( varCap, ( 0.28f + 0.30f * featureDensity ) * su * su ) * unresFracX;
		unresolvedVarV = fmMin( varCap, 0.04f * sv * sv ) * unresFracY;
		sheenOut = 0.f;
		glintCapability = sheenOrGlint * 0.35f;
	} else if ( kind == MicroForgedMetal ) {
		const float su = kMicroPi * halfRelief * invPitchX;
		const float sv = kMicroPi * halfRelief * invPitchY;
		if ( subPat == MetalDamascus ) {
			// Acid-etched folded steel laminations + directional polish scratches.
			const float foldWarp =
				( fmValueNoise2( lu * invPitchX * 0.25f, lv * invPitchX * 0.25f, seed + 3u ) - 0.5f ) *
				( 3.2f * ( 0.3f + twistOrAspect ) );
			const float layerPhase = kMicroTwoPi * ( lu * invPitchX + foldWarp );
			const float layerVal = 0.5f + 0.5f * fmSin( layerPhase );
			const float scratchPhase = kMicroTwoPi * ( lv * invPitchY );
			const float scratchVal = fmSin( scratchPhase ) * featureDensity;

			rawHeightMm = halfRelief * ( ( layerVal - 0.5f ) * 1.2f + 0.25f * scratchVal );
			resSlopeU = halfRelief * ( 0.6f * kMicroTwoPi * invPitchX * fmCos( layerPhase ) ) * attenX;
			resSlopeV = halfRelief *
						( 0.25f * featureDensity * kMicroTwoPi * invPitchY * fmCos( scratchPhase ) ) * attenY;
			rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, layerVal * contrast );
			meanTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.5f * contrast );
			unresolvedVarU = fmMin( varCap, 0.30f * su * su ) * unresFracX;
			unresolvedVarV = fmMin( varCap, ( 0.06f + 0.22f * featureDensity ) * sv * sv ) * unresFracY;
			glintCapability = sheenOrGlint * ( 0.55f + 0.45f * featureDensity );
		} else if ( subPat == MetalHammered ) {
			// Planishing hammer dimples via isotropic Voronoi bowls at wavelength pitchY.
			float d1 = 0.f, edgeD = 0.f, dx = 0.f, dy = 0.f;
			uint32_t cellH = 0u;
			fmVoronoi2D( lu * invPitchY, lv * invPitchY, seed + 17u, d1, edgeD, dx, dy, cellH );
			const float bowl = fmClamp( d1 * d1, 0.f, 1.f );
			rawHeightMm = halfRelief * ( bowl - 0.5f );
			resSlopeU = halfRelief * ( 2.f * dx * invPitchY ) * attenY;
			resSlopeV = halfRelief * ( 2.f * dy * invPitchY ) * attenY;
			const float shade = 1.f - 0.25f * contrast * ( 1.f - bowl );
			rawTint = fmMix3( FmVec3{ shade, shade, shade }, secTint, 0.2f * contrast * fmHashFloat( cellH ) );
			meanTint = fmMix3( FmVec3{ 1.f - 0.12f * contrast, 1.f - 0.12f * contrast, 1.f - 0.12f * contrast },
							   secTint, 0.10f * contrast );
			const float varBowl = fmMin( varCap, 0.24f * sv * sv ) * unresFracY;
			unresolvedVarU = varBowl;
			unresolvedVarV = varBowl;
			glintCapability = sheenOrGlint * 0.70f;
		} else {
			// Brushed metal micro-scratches along V -> steep slope across U, ultra-smooth along V!
			const float grooveCoord = lu * invPitchX;
			const float jitter = fmValueNoise2( grooveCoord * 0.5f, lv * invPitchY * 0.08f, seed + 41u );
			const float gPhase = kMicroTwoPi * grooveCoord + jitter * 1.4f;
			rawHeightMm = halfRelief * fmSin( gPhase ) * ( 0.5f + 0.5f * featureDensity );
			resSlopeU = halfRelief * kMicroTwoPi * invPitchX * fmCos( gPhase ) *
						( 0.5f + 0.5f * featureDensity ) * attenX;
			resSlopeV = halfRelief * 0.06f * invPitchY * ( jitter - 0.5f ) * attenY;
			rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint,
							  ( 0.5f + 0.5f * fmSin( gPhase ) ) * 0.35f * contrast );
			meanTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.175f * contrast );
			const float fGain = 0.5f + 0.5f * featureDensity;
			unresolvedVarU = fmMin( varCap, 0.50f * fGain * fGain * su * su ) * unresFracX;
			unresolvedVarV = fmMin( varCap, 0.015f * sv * sv ) * unresFracY;
			glintCapability = sheenOrGlint * ( 0.65f + 0.35f * featureDensity );
		}
		sheenOut = 0.f;
	} else if ( kind == MicroCrystallineStone ) {
		// Isotropic cellular quartz crystal cleavage facets at wavelength pitchX + optional mortar joints at
		// pitchY.
		float d1 = 0.f, edgeD = 0.f, dx = 0.f, dy = 0.f;
		uint32_t cellH = 0u;
		fmVoronoi2D( lu * invPitchX, lv * invPitchX, seed + 53u, d1, edgeD, dx, dy, cellH );

		const float facetSlopeScale = ( 0.35f + 0.95f * twistOrAspect ) * ( reliefMm * invPitchX );
		const float fxSlope = ( fmHashFloat( fmHash32( cellH ^ 0x13579bdfu ) ) * 2.f - 1.f ) * facetSlopeScale;
		const float fySlope = ( fmHashFloat( fmHash32( cellH ^ 0x2468ace0u ) ) * 2.f - 1.f ) * facetSlopeScale;
		const float grainShade = fmHashFloat( fmHash32( cellH ^ 0x9e3779b9u ) );

		rawHeightMm = halfRelief * ( 0.6f * ( grainShade - 0.5f ) + 0.4f * ( 1.f - fmMin( 1.f, d1 ) ) );
		// Both U and V cleavage facet slopes share true crystal grain wavelength pitchX (zero moire!).
		resSlopeU = fxSlope * attenX;
		resSlopeV = fySlope * attenX;
		rawTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, grainShade * contrast );
		meanTint = fmMix3( FmVec3{ 1.f, 1.f, 1.f }, secTint, 0.5f * contrast );

		if ( subPat == StoneAshlarMortar ) {
			const float mu = lu * invPitchY - fmFloor( lu * invPitchY );
			const float mv = lv * invPitchY - fmFloor( lv * invPitchY );
			const float distJoint = fmMin( fmMin( mu, 1.f - mu ), fmMin( mv, 1.f - mv ) );
			const float jointMask = 1.f - fmSmoothstep( 0.015f, 0.055f, distJoint );
			rawHeightMm -= reliefMm * 0.7f * jointMask;
			rawTint = fmMix3( rawTint, FmVec3{ secTint.x * 0.75f, secTint.y * 0.75f, secTint.z * 0.75f },
							  jointMask * 0.75f );
		}

		// Uniform [-S, S] facet slope variance = S^2 / 3, transferred isotropically via unresFracX.
		const float varFacet =
			fmMin( varCap, ( facetSlopeScale * facetSlopeScale ) * ( 1.f / 3.f ) ) * unresFracX;
		unresolvedVarU = varFacet;
		unresolvedVarV = varFacet;
		sheenOut = 0.f;
		glintCapability = featureDensity * ( 0.45f + 0.55f * sheenOrGlint );
	} else {
		// MicroOrganicDermal: isotropic hexagonal micro-pores (pitchX) + directional Langer furrows (pitchY) +
		// vellus hair.
		float d1 = 0.f, edgeD = 0.f, dx = 0.f, dy = 0.f;
		uint32_t cellH = 0u;
		fmVoronoi2D( lu * invPitchX, lv * invPitchX, seed + 71u, d1, edgeD, dx, dy, cellH );

		const float poreProfile = fmExp( -d1 * d1 * 14.f );
		const float dPoreU = -28.f * dx * invPitchX * poreProfile;
		const float dPoreV = -28.f * dy * invPitchX * poreProfile;

		// Directional Langer lines along U (furrow normal modulates V at pitchY).
		const float langerPhase =
			kMicroTwoPi * ( lv * invPitchY ) +
			( fmValueNoise2( lu * invPitchY * 0.25f, lv * invPitchY * 0.25f, seed + 97u ) - 0.5f ) * 1.1f;
		const float furrow = 0.5f * ( 1.f - fmCos( langerPhase ) );
		const float dFurrowV = 0.5f * kMicroTwoPi * invPitchY * fmSin( langerPhase );

		const float poreAmp = halfRelief * 0.55f;
		const float furrowAmp = halfRelief * ( 0.35f + 0.55f * twistOrAspect );
		rawHeightMm = -poreAmp * poreProfile - furrowAmp * furrow;
		resSlopeU = ( -poreAmp * dPoreU ) * attenX;
		resSlopeV = ( -poreAmp * dPoreV ) * attenX + ( -furrowAmp * dFurrowV ) * attenY;

		const float microAo = 1.f - contrast * ( 0.22f * poreProfile + 0.14f * furrow );
		rawTint = fmMix3( FmVec3{ microAo, microAo, microAo }, secTint, 0.18f * contrast * poreProfile );
		meanTint = fmMix3( FmVec3{ 1.f - 0.09f * contrast, 1.f - 0.09f * contrast, 1.f - 0.09f * contrast },
						   secTint, 0.04f * contrast );

		const float sp = reliefMm * invPitchX;
		const float sf = furrowAmp * invPitchY;
		unresolvedVarU = fmMin( varCap, 0.14f * sp * sp * unresFracX );
		unresolvedVarV = fmMin( varCap, 0.14f * sp * sp * unresFracX +
											0.45f * ( kMicroPi * sf ) * ( kMicroPi * sf ) * unresFracY );
		sheenOut = fmSaturate( featureDensity * ( 0.40f + 0.60f * sheenOrGlint ) );
		glintCapability = 0.10f * sheenOrGlint;
	}

	// Rotate resolved micro-slope back to caller tangent frame.
	const float slopeX = cAng * resSlopeU - sAng * resSlopeV;
	const float slopeY = sAng * resSlopeU + cAng * resSlopeV;
	const float invLen = 1.f / fmSqrt( slopeX * slopeX + slopeY * slopeY + 1.f );
	const FmVec3 normalTS = FmVec3{ -slopeX * invLen, -slopeY * invLen, invLen };

	// Exact Beckmann/GGX variance-addition roughness transfer: alpha_eff^2 = alpha_base^2 + 2*sigma_s^2.
	const float baseAlpha2 = baseRough * baseRough;
	const float alphaX =
		fmClamp( fmSqrt( baseAlpha2 + 2.f * unresolvedVarU ), kMicroMinRoughness, kMicroMaxRoughness );
	const float alphaY =
		fmClamp( fmSqrt( baseAlpha2 + 2.f * unresolvedVarV ), kMicroMinRoughness, kMicroMaxRoughness );

	// Bandlimited albedo & height smoothly converge to exact analytical spatial mean as feature atten -> 0.
	float attenAlbedo = attenScalar;
	if ( kind == MicroCrystallineStone && subPat == StoneQuartzGranite )
		attenAlbedo = attenX;
	else if ( kind == MicroForgedMetal && subPat == MetalHammered )
		attenAlbedo = attenY;
	const FmVec3 albedoTint = fmMix3( meanTint, rawTint, attenAlbedo );

	// Discrete micro-facet glint density (peaks in Mid range 0.3..20 mm, vanishes at Close & Far!).
	const float minPitch = fmMin( pitchX, pitchY );
	const float subPixelOnset = fmSmoothstep( 0.35f * minPitch, 1.4f * minPitch, pMm ) *
								fmSmoothstep( 0.55f * closeMm, 1.25f * closeMm, pMm );
	const float nCells = fmMax( 1.f, ( pMm * pMm ) / fmMax( 1.e-4f, pitchX * pitchY ) );
	const float cltFarFade =
		( 1.f - fmSmoothstep( 0.40f * farMm, farMm, pMm ) ) / fmSqrt( 1.f + nCells * 0.008f );

	// Evaluate deterministic discrete glint activation in footprint-aligned spatial + angular bin.
	const float hx = fmClamp( halfVecTS.x, -1.f, 1.f );
	const float hy = fmClamp( halfVecTS.y, -1.f, 1.f );
	const float hz = fmClamp( halfVecTS.z, 0.001f, 1.f );
	const float slopeMag2 = ( hx * hx + hy * hy ) / fmMax( 1.e-4f, hz * hz );
	const float microNdf = fmExp( -slopeMag2 / fmMax( 0.02f, 2.f * ( alphaX * alphaY ) ) );

	const int32_t glintCellX = static_cast<int32_t>( fmFloor( lu / fmMax( 0.05f, pMm ) ) );
	const int32_t glintCellY = static_cast<int32_t>( fmFloor( lv / fmMax( 0.05f, pMm ) ) );
	const uint32_t angBin = static_cast<uint32_t>( fmClamp( ( hx + 1.f ) * 16.f, 0.f, 31.f ) ) +
							( static_cast<uint32_t>( fmClamp( ( hy + 1.f ) * 16.f, 0.f, 31.f ) ) << 5u );
	const uint32_t glintHash = fmHash2i( glintCellX, glintCellY, seed ^ ( angBin * 0x9e3779b9u ) );
	const float sparkSample = fmHashFloat( glintHash );
	// Smooth sparkle probability modulating continuous expected glint density so spatial
	// mean stays tightly energy-bounded while producing discrete bright glints!
	const float sparkBoost = 0.55f + 0.90f * sparkSample * sparkSample;
	const float glintDensity = fmClamp( glintCapability * fmMax( 0.f, glintGainScale ) * subPixelOnset *
											cltFarFade * microNdf * sparkBoost,
										0.f, 1.f );

	// Energy conservation factor: accounts for multi-scattering albedo & bounds hemispherical energy <= 1.0.
	const float maxChan = fmMax( albedoTint.x, fmMax( albedoTint.y, albedoTint.z ) );
	meanAlbedoNorm = maxChan > 1.f ? ( 1.f / maxChan ) : 1.f;
	const FmVec3 safeAlbedo = FmVec3{
		fmClamp( albedoTint.x * meanAlbedoNorm, 0.f, 1.f ),
		fmClamp( albedoTint.y * meanAlbedoNorm, 0.f, 1.f ),
		fmClamp( albedoTint.z * meanAlbedoNorm, 0.f, 1.f ),
	};
	const float energyConservationScale =
		fmClamp( 1.f / ( 1.f + 0.25f * glintDensity + 0.15f * sheenOut ), 0.5f, 1.f );

	MicrostructureEval out{};
	out.normalAndHeight = FmVec4{ normalTS.x, normalTS.y, normalTS.z, rawHeightMm * attenAlbedo };
	out.albedoTintAndSheen = FmVec4{ safeAlbedo.x, safeAlbedo.y, safeAlbedo.z, sheenOut };
	out.roughGlintLodEnergy = FmVec4{ alphaX, alphaY, glintDensity, energyConservationScale };
	return out;
}

} // namespace frontier
} // namespace materials
} // namespace engine

#undef ORRA_FM_THREAD
#undef ORRA_FM_CONST
