#pragma once
#ifndef ORRA_ENGINE_MATERIALS_EXOTIC_AND_SPECIALTY_COLOR_H
#define ORRA_ENGINE_MATERIALS_EXOTIC_AND_SPECIALTY_COLOR_H

// Shared C++20 / Metal 3.1 ABI & Pure Evaluators for:
//   1. Exotic, Structural & Biological Optical Materials (White-Furnace energy-conserving)
//   2. Historical Film Emulsions & Specialty Photographic Processes
//   3. Machado et al. (2009) CVD Simulation & Perceptual Daltonization Accessibility
//
// Reuses Engine/Color/SpectralOptics.h directly for Fresnel, Cauchy dispersion,
// Airy & Belcour-Barla thin-film interference, Beer-Lambert transmittance,
// Lekner-Dorf internal TIR, and CIE 1931 2-deg color matching functions.

#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_EXOTIC_CONST static constant constexpr
#define ORRA_EXOTIC_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_EXOTIC_CONST inline constexpr
#define ORRA_EXOTIC_THREAD
#endif

namespace engine {
namespace materials {
namespace exotic {

#ifdef __METAL_VERSION__
using ExoticF2 = float2;
using ExoticF3 = float3;
using ExoticF4 = float4;
using ExoticU4 = uint4;
#else
using ExoticF2 = simd_float2;
using ExoticF3 = simd_float3;
using ExoticF4 = simd_float4;
using ExoticU4 = simd_uint4;
#endif

ORRA_EXOTIC_CONST float kExoticPi = 3.14159265358979323846f;
ORRA_EXOTIC_CONST float kExoticTwoPi = 6.28318530717958647692f;
ORRA_EXOTIC_CONST float kExoticInvPi = 0.31830988618379067154f;
ORRA_EXOTIC_CONST float kExoticMinRoughness = 0.02f;
// The authored limit is on perceptual roughness. All GGX samplers and
// their matching evaluation and densities operate on the slope parameter alpha.
ORRA_EXOTIC_CONST float kExoticMinAlpha = kExoticMinRoughness * kExoticMinRoughness;
ORRA_EXOTIC_CONST float kExoticMinCos = 0.05f;
ORRA_EXOTIC_CONST uint32_t kExoticSpectralBins = 16u;

// ----------------------------------------------------------------------------
// Enumerations
// ----------------------------------------------------------------------------

enum ExoticMaterialKind : uint32_t {
	kExoticMaterialDisabled = 0u,
	kExoticDiffractionGrating = 1u,
	kExoticCholestericThermochromic = 2u,
	kExoticPearlescentCarPaint = 3u,
	kExoticRetroreflective = 4u,
	kExoticLuminescent = 5u,
	kExoticGemstone = 6u,
	kExoticAnisotropicAndHolographic = 7u,
	kExoticMaterialKindCount = 8u,
};

enum DiffractionSubMode : uint32_t {
	kGratingLinearGrooves = 0u,
	kGratingMorphoLamellae = 1u,
	kGratingScarabPhotonic = 2u,
	kGratingOpalBragg = 3u,
};

enum RetroreflectiveSubMode : uint32_t {
	kRetroGlassBead = 0u,
	kRetroCornerCube = 1u,
};

enum LuminescentSubMode : uint32_t {
	kLumFluorescence = 0u,
	kLumPhosphorescence = 1u,
	kLumBioluminescence = 2u,
};

enum AnisotropicSubMode : uint32_t {
	kAnisoVelvet = 0u,
	kAnisoSilk = 1u,
	kAnisoBrushedMetal = 2u,
	kAnisoHolographicFoil = 3u,
};

enum ExoticMaterialFlags : uint32_t {
	kExoticFlagNone = 0u,
	kExoticFlagThinFilmOvercoat = 1u << 0u,
	kExoticFlagDualHandedCholesteric = 1u << 1u,
	kExoticFlagEnableFlakeGlints = 1u << 2u,
};

enum HistoricalFilmProcess : uint32_t {
	kFilmProcessNone = 0u,
	kFilmProcessTechnicolor3Strip = 1u,
	kFilmProcessKodachrome64 = 2u,
	kFilmProcessKodakTriX400 = 3u,
	kFilmProcessKodakAerochromeIr = 4u,
	kFilmProcessCyanotype = 5u,
	kFilmProcessAutochrome = 6u,
	kFilmProcessWetPlateCollodion = 7u,
	kFilmProcessCount = 8u,
};

enum FilmLensFilter : uint32_t {
	kLensFilterNone = 0u,
	kLensFilterRed25 = 1u,
	kLensFilterYellow8 = 2u,
	kLensFilterGreen11 = 3u,
};

enum CvdDeficiencyType : uint32_t {
	kCvdNone = 0u,
	kCvdProtanopia = 1u,
	kCvdDeuteranopia = 2u,
	kCvdTritanopia = 3u,
	kCvdAchromatopsia = 4u,
	kCvdTypeCount = 5u,
};

enum CvdAccessibilityMode : uint32_t {
	kCvdModeDisabled = 0u,
	kCvdModeSimulate = 1u,
	kCvdModeDaltonize = 2u,
	kCvdModeDaltonizeAndSimulate = 3u,
};

// ----------------------------------------------------------------------------
// Shared Cross-ABI POD Structures (16-Byte Aligned)
// ----------------------------------------------------------------------------

// 128-byte (1 Apple Silicon cache line) unified exotic optical material descriptor.
struct ExoticMaterialDesc {
	uint32_t materialKind;
	uint32_t subMode;
	uint32_t flags;
	uint32_t seed;
	ExoticF4 baseAlbedoAndRoughness;  // rgb = base albedo / conductor F0, w = base roughness
	ExoticF4 secondaryColorAndParam;  // rgb = flop / weft / sheen / tint, w = aniso or coat roughness
	ExoticF4 spectralOptics0;		  // material-family primary physical parameters
	ExoticF4 spectralOptics1;		  // material-family secondary physical parameters
	ExoticF4 absorptionSigmaAndDepth; // rgb = Beer-Lambert sigma_a [1/m], w = coat/body path [m]
	ExoticF4 emissionColorAndGain;	  // rgb = emission color override (<=0 derives from lambda), w = peak gain
	ExoticF4 extraOptics;			  // x = substrateN, y = conductorK, z = uvAbsorb, w = blueAbsorb
};
static_assert( sizeof( ExoticMaterialDesc ) == 128u, "ExoticMaterialDesc must be 128 bytes" );

struct ExoticMaterialSampleInput {
	ExoticF4 viewDirAndTempC;	 // xyz = tangent-space unit V, w = temperature [C]
	ExoticF4 lightDirAndTimeSec; // xyz = tangent-space unit L, w = dark afterglow time [s]
	ExoticF4 uvAndExcitation;	 // x = u [mm], y = v [mm], z = uvIrradiance, w = luciferin [0..1+]
	uint32_t materialIndex;
	uint32_t flags;
	float oxygenConc;
	float blueIrradiance;
};
static_assert( sizeof( ExoticMaterialSampleInput ) == 64u, "ExoticMaterialSampleInput must be 64 bytes" );

struct ExoticMaterialEval {
	ExoticF4 brdfAndEnergyBound;	// rgb = passive f_r(V, L) [1/sr], w = analytical upper bound [0..1]
	ExoticF4 emissiveAndPeakLambda; // rgb = Stokes/afterglow/bioluminescent radiance, w = peak lambda [nm]
	ExoticF4 diagnostics;			// x = retroPeak, y = dispersionSpreadNm, z = topFresnel, w = valid (1/0)
};
static_assert( sizeof( ExoticMaterialEval ) == 48u, "ExoticMaterialEval must be 48 bytes" );

struct ExoticWhiteFurnaceQuery {
	uint32_t materialIndex;
	uint32_t sampleCount;
	float cosThetaV;
	float temperatureC;
	ExoticF4 uvAndPad; // x = u [mm], y = v [mm], z = seedOffset, w = pad
};
static_assert( sizeof( ExoticWhiteFurnaceQuery ) == 32u, "ExoticWhiteFurnaceQuery must be 32 bytes" );

struct ExoticWhiteFurnaceResult {
	ExoticF4 directionalAlbedoAndMax; // rgb = E(mu_v), w = max channel
	ExoticF4 stats;					  // x = minSampleChannel, y = cosThetaV, z = samples, w = nonFiniteCount
};
static_assert( sizeof( ExoticWhiteFurnaceResult ) == 32u, "ExoticWhiteFurnaceResult must be 32 bytes" );

struct HistoricalFilmParams {
	uint32_t processKind;
	uint32_t lensFilter;
	uint32_t enableGrain;
	uint32_t seed;
	ExoticF4 exposureContrastGrain; // x = exposureEv, y = contrastScale, z = grainAmount, w = grainScale
	ExoticF4 dyeAndFilterParams;	// x = satBoost, y = yellowFilter01, z = paperTone01, w = mosaicFreq
	ExoticF4 toeShoulderDmax;		// x = toeSoftness, y = shoulderComp, z = dMax, w = blend01
};
static_assert( sizeof( HistoricalFilmParams ) == 64u, "HistoricalFilmParams must be 64 bytes" );

struct FilmSampleInput {
	ExoticF4 rgbAndNir;		 // rgb = linear Rec.709 scene radiance, w = NIR [750-900 nm] radiance
	ExoticF4 uvExposureSeed; // x = u, y = v, z = extraExposureEv, w = seedOffset
};
static_assert( sizeof( FilmSampleInput ) == 32u, "FilmSampleInput must be 32 bytes" );

struct FilmSampleOutput {
	ExoticF4 rgbAndDensity; // rgb = film linear Rec.709 output, w = density / luma
	ExoticF4 diagnostics;	// x = grainDelta, y = nirResponse, z = cyanDyeDensity, w = valid (1/0)
};
static_assert( sizeof( FilmSampleOutput ) == 32u, "FilmSampleOutput must be 32 bytes" );

struct CvdAccessibilityParams {
	uint32_t deficiencyType;
	uint32_t mode;
	uint32_t preserveLuminance;
	uint32_t pad0;
	float severity01;
	float daltonizationStrength01;
	float gamutClampMax;
	float pad1;
};
static_assert( sizeof( CvdAccessibilityParams ) == 32u, "CvdAccessibilityParams must be 32 bytes" );

struct CvdSampleOutput {
	ExoticF4 rgbAndLuma;		   // rgb = output linear Rec.709, w = Rec.709 luminance
	ExoticF4 simulatedRgbAndError; // rgb = simulated CVD view of output, w = L2 shift magnitude
};
static_assert( sizeof( CvdSampleOutput ) == 32u, "CvdSampleOutput must be 32 bytes" );

struct ExoticBatchUniforms {
	uint32_t count;
	uint32_t materialCount;
	uint32_t flags;
	uint32_t pad0;
};
static_assert( sizeof( ExoticBatchUniforms ) == 16u, "ExoticBatchUniforms must be 16 bytes" );

struct FilmBatchUniforms {
	uint32_t count;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
	HistoricalFilmParams params;
};
static_assert( sizeof( FilmBatchUniforms ) == 80u, "FilmBatchUniforms must be 80 bytes" );

struct CvdBatchUniforms {
	uint32_t count;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
	CvdAccessibilityParams params;
};
static_assert( sizeof( CvdBatchUniforms ) == 48u, "CvdBatchUniforms must be 48 bytes" );

// ----------------------------------------------------------------------------
// Internal Pure Math & Normalized CIE Spectral Basis Helpers
// ----------------------------------------------------------------------------
namespace exotic_detail {

inline ExoticF3 makeF3( float x, float y, float z ) {
	return ExoticF3{ x, y, z };
}

inline ExoticF4 makeF4( float x, float y, float z, float w ) {
	return ExoticF4{ x, y, z, w };
}

inline float exAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float exMin( float a, float b ) {
	return a < b ? a : b;
}

inline float exMax( float a, float b ) {
	return a > b ? a : b;
}

inline float exClamp( float x, float lo, float hi ) {
	return exMin( exMax( x, lo ), hi );
}

inline float exSaturate( float x ) {
	return exClamp( x, 0.0f, 1.0f );
}

inline float exMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float exSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float exExp( float x ) {
	const float cx = exClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float exExp2( float x ) {
	const float cx = exClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return exp2( cx );
#else
	return std::exp2( cx );
#endif
}

inline float exLog( float x ) {
	const float cx = exMax( x, 1e-20f );
#ifdef __METAL_VERSION__
	return log( cx );
#else
	return std::log( cx );
#endif
}

inline float exLog10( float x ) {
	const float cx = exMax( x, 1e-20f );
#ifdef __METAL_VERSION__
	return log10( cx );
#else
	return std::log10( cx );
#endif
}

inline float exPowPos( float base, float exponent ) {
	const float b = exMax( base, 0.0f );
	if ( b <= 1e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float exSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float exCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float exFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline bool exIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float exDot3( ExoticF3 a, ExoticF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline ExoticF3 exAdd3( ExoticF3 a, ExoticF3 b ) {
	return makeF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

inline ExoticF3 exSub3( ExoticF3 a, ExoticF3 b ) {
	return makeF3( a.x - b.x, a.y - b.y, a.z - b.z );
}

inline ExoticF3 exMul3( ExoticF3 a, ExoticF3 b ) {
	return makeF3( a.x * b.x, a.y * b.y, a.z * b.z );
}

inline ExoticF3 exScale3( ExoticF3 a, float s ) {
	return makeF3( a.x * s, a.y * s, a.z * s );
}

inline ExoticF3 exMix3( ExoticF3 a, ExoticF3 b, float t ) {
	return makeF3( exMix( a.x, b.x, t ), exMix( a.y, b.y, t ), exMix( a.z, b.z, t ) );
}

inline ExoticF3 exClamp3( ExoticF3 v, float lo, float hi ) {
	return makeF3( exClamp( v.x, lo, hi ), exClamp( v.y, lo, hi ), exClamp( v.z, lo, hi ) );
}

inline ExoticF3 exMax3( ExoticF3 v, float lo ) {
	return makeF3( exMax( v.x, lo ), exMax( v.y, lo ), exMax( v.z, lo ) );
}

inline float exMaxComponent( ExoticF3 v ) {
	return exMax( v.x, exMax( v.y, v.z ) );
}

inline float exMinComponent( ExoticF3 v ) {
	return exMin( v.x, exMin( v.y, v.z ) );
}

inline ExoticF3 exNormalize3( ExoticF3 v ) {
	const float lenSq = exDot3( v, v );
	if ( !( lenSq > 1e-16f ) || !exIsFinite( lenSq ) ) {
		return makeF3( 0.0f, 0.0f, 1.0f );
	}
	return exScale3( v, 1.0f / exSqrt( lenSq ) );
}

inline float exLumaRec709( ExoticF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

inline int32_t exFloorToI32( float x ) {
	return static_cast<int32_t>( exFloor( exClamp( x, -1.0e7f, 1.0e7f ) ) );
}

inline uint32_t exHashU32( uint32_t x ) {
	x ^= x >> 16u;
	x *= 0x7feb352du;
	x ^= x >> 15u;
	x *= 0x846ca68bu;
	x ^= x >> 16u;
	return x;
}

inline float exHashFloat01( uint32_t a, uint32_t b, uint32_t c ) {
	const uint32_t h = exHashU32( a ^ exHashU32( b * 0x9e3779b9u ^ exHashU32( c ) ) );
	return static_cast<float>( h >> 8u ) * ( 1.0f / 16777216.0f );
}

inline float exGaussianHash( int32_t ix, int32_t iy, uint32_t seed ) {
	const uint32_t ux = static_cast<uint32_t>( ix );
	const uint32_t uy = static_cast<uint32_t>( iy );
	const float u1 = exMax( exHashFloat01( ux, uy, seed ), 1e-6f );
	const float u2 = exHashFloat01( ux ^ 0x517cc1b7u, uy ^ 0x27d4eb2du, seed + 17u );
	const float r = exSqrt( -2.0f * exLog( u1 ) );
	return exClamp( r * exCos( kExoticTwoPi * u2 ), -4.0f, 4.0f );
}

// Non-negative CIE-derived spectral-to-Rec.709 weights across the 16 quadrature bins
// of SpectralOptics.h ([380, 780] nm, dLambda = 25 nm). Every weight is >= 0 and
// sum_{k=0}^{15} W_c(lambda_k) == 1.000000 for each channel c in {R, G, B}.
// This guarantees mathematically that any spectral directional albedo E(lambda) <= 1
// maps to linear Rec.709 directional albedo E_rgb <= (1, 1, 1) with zero clipping bias.
inline void computeNonNegativeCieRec709Weights( ORRA_EXOTIC_THREAD ExoticF3* weights ) {
	using namespace engine::color::optics;
	using namespace engine::color::optics::optics_detail;
	const float dLambda = kOpticsLambdaSpanNm / static_cast<float>( kExoticSpectralBins );
	ExoticF3 sumPos = makeF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
		const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
		const OpticsF3 cmf = cie1931Cmf( lam );
		const OpticsF3 xyzE =
			OpticsF3{ ( cmf.x * dLambda ) / kOpticsCie16IntX, ( cmf.y * dLambda ) / kOpticsCie16IntY,
					  ( cmf.z * dLambda ) / kOpticsCie16IntZ };
		const OpticsF3 rawRgb = equalEnergyXyzToRec709( xyzE );
		const ExoticF3 pos =
			makeF3( exMax( rawRgb.x, 0.0f ), exMax( rawRgb.y, 0.0f ), exMax( rawRgb.z, 0.0f ) );
		weights[i] = pos;
		sumPos = exAdd3( sumPos, pos );
	}
	const float invR = 1.0f / exMax( sumPos.x, 1e-6f );
	const float invG = 1.0f / exMax( sumPos.y, 1e-6f );
	const float invB = 1.0f / exMax( sumPos.z, 1e-6f );
	for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
		weights[i] = makeF3( weights[i].x * invR, weights[i].y * invG, weights[i].z * invB );
	}
}

inline ExoticF3 wavelengthNmToRec709( float lambdaNm ) {
	using namespace engine::color::optics::optics_detail;
	const engine::color::optics::OpticsF3 cmf = cie1931Cmf( lambdaNm );
	const engine::color::optics::OpticsF3 rgb = equalEnergyXyzToRec709( cmf );
	const ExoticF3 pos = makeF3( exMax( rgb.x, 0.0f ), exMax( rgb.y, 0.0f ), exMax( rgb.z, 0.0f ) );
	const float peak = exMax( exMaxComponent( pos ), 1e-6f );
	return exScale3( pos, 1.0f / peak );
}

// ----------------------------------------------------------------------------
// Energy-Conserving Microfacet & Normalized Spherical Lobe Primitives
// ----------------------------------------------------------------------------

inline float ggxDistributionAniso( ExoticF3 h, float ax, float ay ) {
	const float aX = ::engine::render::microfacet::positive( ax );
	const float aY = ::engine::render::microfacet::positive( ay );
	const float hx = h.x / aX;
	const float hy = h.y / aY;
	return ::engine::render::microfacet::anisotropic( h.z, hx, hy, aX, aY );
}

inline float ggxLambdaAniso( ExoticF3 w, float ax, float ay ) {
	const float wz = exMax( w.z, 1e-4f );
	const float aX = ::engine::render::microfacet::positive( ax );
	const float aY = ::engine::render::microfacet::positive( ay );
	const float t2 = ( aX * aX * w.x * w.x + aY * aY * w.y * w.y ) / ( wz * wz );
	return 0.5f * t2 / ( 1.0f + exSqrt( 1.0f + t2 ) );
}

inline float ggxSpecKernelAniso( ExoticF3 v, ExoticF3 l, ExoticF3 h, float ax, float ay ) {
	if ( v.z <= 1e-4f || l.z <= 1e-4f || h.z <= 1e-5f ) {
		return 0.0f;
	}
	const float d = ggxDistributionAniso( h, ax, ay );
	const float g2 = 1.0f / ( 1.0f + ggxLambdaAniso( v, ax, ay ) + ggxLambdaAniso( l, ax, ay ) );
	return ( d * g2 ) / exMax( 4.0f * v.z * l.z, 1e-6f );
}

inline float ggxSpecKernelIso( ExoticF3 v, ExoticF3 l, ExoticF3 h, float roughness ) {
	const float a = exClamp( roughness * roughness, kExoticMinAlpha, 1.0f );
	return ggxSpecKernelAniso( v, l, h, a, a );
}

// Conservative upper bound on dielectric top-coat directional albedo E_coat(mu_v, n, alpha),
// combining exact Fresnel at mu_v with exact Lekner-Dorf diffuse reflection from SpectralOptics.h.
inline float dielectricCoatAlbedoBound( float cosThetaV, float ior, float roughness ) {
	const float fV = engine::color::optics::fresnelDielectricScalar( cosThetaV, 1.0f, ior );
	const float fAvg = engine::color::optics::evalLeknerDorfExternalReflection( ior );
	const float a = exSaturate( roughness );
	return exSaturate( exMix( fV, exMax( fV, fAvg ), a ) );
}

// Exact normalized von Mises-Fisher spherical density on S^2: int_{S^2} K(w; d, kappa) dw = 1.0.
inline float vmfDensity( ExoticF3 dir, ExoticF3 center, float kappa ) {
	const float k = exMax( kappa, 1e-3f );
	const float cosAng = exClamp( exDot3( dir, center ), -1.0f, 1.0f );
	const float norm = k / ( kExoticTwoPi * exMax( 1.0f - exExp( -2.0f * k ), 1e-6f ) );
	return norm * exExp( k * ( cosAng - 1.0f ) );
}

// Smooth grazing-safe divisor turning a normalized spherical density K(L) into a BRDF
// satisfying int_{H+} (K(L) * factor(mu_l)) * mu_l dL <= int_{H+} K(L) dL <= 1.0.
inline float grazingSafeInvCos( float mu ) {
	const float m = exMax( mu, 0.0f );
	if ( m >= kExoticMinCos ) {
		return 1.0f / m;
	}
	return m / ( kExoticMinCos * kExoticMinCos );
}

// Rotates a tangent-space vector around Z by -angleRad (to align tangent frame with fiber/brush angle).
inline ExoticF3 rotateZ( ExoticF3 v, float cosA, float sinA ) {
	return makeF3( v.x * cosA + v.y * sinA, -v.x * sinA + v.y * cosA, v.z );
}

inline ExoticF3 fresnelSchlickRgb( float cosTheta, ExoticF3 f0 ) {
	const float omc = exSaturate( 1.0f - cosTheta );
	const float omc2 = omc * omc;
	const float f5 = omc2 * omc2 * omc;
	const ExoticF3 c = exClamp3( f0, 0.0f, 1.0f );
	return makeF3( c.x + ( 1.0f - c.x ) * f5, c.y + ( 1.0f - c.y ) * f5, c.z + ( 1.0f - c.z ) * f5 );
}

inline void anisoAlphasFromRoughness( float roughness, float anisotropy, ORRA_EXOTIC_THREAD float& ax,
									  ORRA_EXOTIC_THREAD float& ay ) {
	const float a = exClamp( roughness * roughness, kExoticMinAlpha, 1.0f );
	const float aniso = exClamp( anisotropy, -0.95f, 0.95f );
	const float aspect = exSqrt( exMax( 1.0f - 0.9f * aniso, 0.05f ) );
	ax = exClamp( a / aspect, 0.0f, 1.0f );
	ay = exClamp( a * aspect, 0.0f, 1.0f );
}

// Estevez & Kulla (SIGGRAPH 2017) Charlie micro-fiber sheen NDF with conservative directional albedo bound.
inline float charlieSheenNdf( float cosThetaH, float roughness ) {
	const float r = exClamp( roughness, 0.15f, 1.0f );
	const float invR = 1.0f / r;
	const float sin2H = exMax( 1.0f - cosThetaH * cosThetaH, 0.0f );
	const float sinH = exSqrt( sin2H );
	return ( 2.0f + invR ) * exPowPos( sinH, invR ) * ( 1.0f / kExoticTwoPi );
}

// Analytical conservative sheen factor bounded so hemisphere integral <= 1.0 across all mu_v and r.
inline float charlieSheenBrdfScalar( float ndotv, float ndotl, float ndoth, float roughness ) {
	const float d = charlieSheenNdf( ndoth, roughness );
	const float v = 1.0f / exMax( 4.0f * ( ndotv + ndotl - ndotv * ndotl ), 0.12f );
	// Estevez-Kulla grazing albedo peaks ~1.18 at low roughness with Ashikhmin V; 0.72 factor guarantees
	// <= 1.0.
	return 0.72f * d * v;
}

inline float schlickAlbedoBound( float cosThetaV, float f0Max, float roughness ) {
	const float f0 = exSaturate( f0Max );
	const float omc = exSaturate( 1.0f - cosThetaV );
	const float omc2 = omc * omc;
	const float fV = f0 + ( 1.0f - f0 ) * ( omc2 * omc2 * omc );
	const float fAvg = f0 + ( 1.0f - f0 ) * ( 1.0f / 21.0f );
	return exSaturate( exMix( fV, exMax( fV, fAvg ), exSaturate( roughness ) ) + 0.03f * ( 1.0f - f0 ) * omc );
}

inline float charlieSheenAlbedoBound( float ndotv, float roughness ) {
	const float r = exClamp( roughness, 0.15f, 1.0f );
	const float grazing = exPowPos( exSaturate( 1.0f - ndotv ), 1.35f );
	return exClamp( 0.11f * r + 0.03f + ( 0.66f - 0.24f * r ) * grazing, 0.0f, 0.98f );
}

// Chromatic resolving power of a grating with fixed coherent groove count scales angular concentration
// quadratically with groove pitch above the visible-spectrum Rayleigh cutoff (lambda_max = 780 nm).
inline float diffractionOrderKappa( float rawOrderKappa, float pitchNm ) {
	using namespace engine::color::optics;
	const float baseKappa = exClamp( rawOrderKappa, 8.0f, 600.0f );
	const float pitchScale = exMax( pitchNm / kOpticsLambdaMaxNm, 1.0f );
	return exClamp( baseKappa * pitchScale * pitchScale, 8.0f, 1200.0f );
}

inline ExoticMaterialEval evaluateDiffractionGratingCore( ExoticMaterialDesc mat, ExoticF3 v, ExoticF3 l,
														  ExoticF3 h, ExoticF3 baseAlbedo, float baseRough,
														  float ndotv, float ndotl, float vdoth ) {
	using namespace engine::color::optics;

	ExoticMaterialEval out{};
	out.brdfAndEnergyBound = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.emissiveAndPeakLambda = makeF4( 0.0f, 0.0f, 0.0f, 550.0f );
	out.diagnostics = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );

	const float pitchNm = exClamp( mat.spectralOptics0.x, 150.0f, 10000.0f );
	const float gratingAngle = mat.spectralOptics0.y;
	const float diffStrength = exSaturate( mat.spectralOptics0.z );
	const float filmThicknessNm = exMax( mat.spectralOptics0.w, 0.0f );
	const float meanIor = exClamp( mat.spectralOptics1.x, 1.05f, 3.0f );
	const float orderKappa = diffractionOrderKappa( mat.spectralOptics1.w, pitchNm );

	ExoticF3 cieWeights[16];
	computeNonNegativeCieRec709Weights( cieWeights );
	const float dLambda = kOpticsLambdaSpanNm / static_cast<float>( kExoticSpectralBins );

	if ( mat.subMode == kGratingOpalBragg ) {
		// Precious Opal: 3D silica-sphere Bragg diffraction lambda_B = 2 * d * sqrt(n_eff^2 - sin^2(theta_h)).
		const float sin2H = exMax( 1.0f - vdoth * vdoth, 0.0f );
		const float lambdaBragg = 2.0f * pitchNm * exSqrt( exMax( meanIor * meanIor - sin2H, 0.01f ) );
		const float sigmaNm = exClamp( 0.06f * pitchNm, 14.0f, 45.0f );
		const float fOpal = fresnelDielectricScalar( vdoth, 1.0f, meanIor );
		const float fBound = dielectricCoatAlbedoBound( ndotv, meanIor, baseRough );
		const float specKernel = ggxSpecKernelIso( v, l, h, baseRough );

		ExoticF3 braggRgb = makeF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
			const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
			const float dl = ( lam - lambdaBragg ) / sigmaNm;
			const float rBragg = exExp( -0.5f * dl * dl );
			braggRgb = exAdd3( braggRgb, exScale3( cieWeights[i], rBragg ) );
		}
		const ExoticF3 specReflect = makeF3( fOpal + ( 1.0f - fOpal ) * diffStrength * braggRgb.x,
											 fOpal + ( 1.0f - fOpal ) * diffStrength * braggRgb.y,
											 fOpal + ( 1.0f - fOpal ) * diffStrength * braggRgb.z );
		const ExoticF3 specTerm = exScale3( specReflect, specKernel );
		const float bodyWeight = exSaturate( ( 1.0f - fBound ) * ( 1.0f - diffStrength ) );
		const ExoticF3 diffTerm = exScale3( baseAlbedo, bodyWeight * kExoticInvPi );
		out.brdfAndEnergyBound =
			makeF4( specTerm.x + diffTerm.x, specTerm.y + diffTerm.y, specTerm.z + diffTerm.z, 1.0f );
		out.emissiveAndPeakLambda.w = exClamp( lambdaBragg, 300.0f, 900.0f );
		out.diagnostics = makeF4( 0.0f, sigmaNm, fOpal, 1.0f );
		return out;
	}

	// 1D/Lamellar Grating: d * (sin(theta_i) + sin(theta_o)) = m * lambda along grating vector g.
	const float cg = exCos( gratingAngle );
	const float sg = exSin( gratingAngle );
	const float w0 = 1.0f - diffStrength;
	const float specKernel = ggxSpecKernelIso( v, l, h, baseRough );

	ExoticF3 r0 = fresnelSchlickRgb( vdoth, baseAlbedo );
	if ( filmThicknessNm > 1.0f ) {
		const OpticsF3 airy =
			evalAiryThinFilmRgb( vdoth, filmThicknessNm, 1.0f, meanIor, exMax( mat.extraOptics.x, 1.0f ),
								 exMax( mat.extraOptics.y, 0.0f ) );
		r0 = makeF3( airy.x, airy.y, airy.z );
	}
	const ExoticF3 order0Term = exScale3( r0, w0 * specKernel );

	// Non-zero diffraction orders m in {-2, -1, +1, +2}; physical grating efficiency weights sum to 0.94.
	const float orderM[4] = { -2.0f, -1.0f, 1.0f, 2.0f };
	const float orderW[4] = { 0.10f, 0.37f, 0.37f, 0.10f };
	const float gratingBaseRefl = exClamp( exMaxComponent( baseAlbedo ), 0.0f, 0.96f );
	const float invCosL = grazingSafeInvCos( ndotl );

	ExoticF3 diffRgb = makeF3( 0.0f, 0.0f, 0.0f );
	float bestSpectralResponse = 0.0f;
	float peakLambda = 550.0f;

	for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
		const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
		float spectralF = 0.0f;
		float filmBoost = gratingBaseRefl;
		if ( mat.subMode == kGratingMorphoLamellae || mat.subMode == kGratingScarabPhotonic ) {
			filmBoost = evalAiryReflectanceWavelength( lam, vdoth, exMax( filmThicknessNm, 180.0f ), 1.0f,
													   meanIor, exMax( mat.extraOptics.x, 1.0f ),
													   exMax( mat.extraOptics.y, 0.0f ) );
		}
		for ( uint32_t oi = 0u; oi < 4u; ++oi ) {
			const float shift = ( orderM[oi] * lam ) / pitchNm;
			const float dx = -v.x + shift * cg;
			const float dy = -v.y + shift * sg;
			const float dxy2 = dx * dx + dy * dy;
			if ( dxy2 >= 0.9995f ) {
				continue;
			}
			const float dz = exSqrt( 1.0f - dxy2 );
			const ExoticF3 targetDir = makeF3( dx, dy, dz );
			const float lobe = vmfDensity( l, targetDir, orderKappa ) * invCosL;
			spectralF += orderW[oi] * filmBoost * lobe;
		}
		if ( spectralF > bestSpectralResponse ) {
			bestSpectralResponse = spectralF;
			peakLambda = lam;
		}
		diffRgb = exAdd3( diffRgb, exScale3( cieWeights[i], diffStrength * spectralF ) );
	}

	const float qProj = exAbs( cg * ( l.x + v.x ) + sg * ( l.y + v.y ) );
	const float analyticOrder1Nm = pitchNm * qProj;
	if ( analyticOrder1Nm >= kOpticsLambdaMinNm && analyticOrder1Nm <= kOpticsLambdaMaxNm ) {
		peakLambda = analyticOrder1Nm;
	}

	const ExoticF3 total = exAdd3( order0Term, diffRgb );
	out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
	out.emissiveAndPeakLambda.w = peakLambda;
	out.diagnostics = makeF4( qProj, bestSpectralResponse, exMaxComponent( r0 ), 1.0f );
	return out;
}

} // namespace exotic_detail

// ----------------------------------------------------------------------------
// 1. Exotic, Structural & Biological Material Evaluator (CPU & Metal GPU)
// ----------------------------------------------------------------------------

inline ExoticMaterialEval evaluateExoticMaterial( ExoticMaterialDesc mat, ExoticMaterialSampleInput in ) {
	using namespace exotic_detail;
	using namespace engine::color::optics;

	ExoticMaterialEval out{};
	out.brdfAndEnergyBound = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.emissiveAndPeakLambda = makeF4( 0.0f, 0.0f, 0.0f, 550.0f );
	out.diagnostics = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );

	if ( mat.materialKind == kExoticMaterialDisabled || mat.materialKind >= kExoticMaterialKindCount ) {
		out.diagnostics.w = ( mat.materialKind == kExoticMaterialDisabled ) ? 1.0f : 0.0f;
		return out;
	}

	const ExoticF3 v =
		exNormalize3( makeF3( in.viewDirAndTempC.x, in.viewDirAndTempC.y, in.viewDirAndTempC.z ) );
	const ExoticF3 l =
		exNormalize3( makeF3( in.lightDirAndTimeSec.x, in.lightDirAndTimeSec.y, in.lightDirAndTimeSec.z ) );
	const float ndotv = v.z;
	const float ndotl = l.z;

	const ExoticF3 baseAlbedo = exClamp3(
		makeF3( mat.baseAlbedoAndRoughness.x, mat.baseAlbedoAndRoughness.y, mat.baseAlbedoAndRoughness.z ),
		0.0f, 1.0f );
	const float baseRough = exClamp( mat.baseAlbedoAndRoughness.w, kExoticMinRoughness, 1.0f );
	const ExoticF3 secColor = exClamp3(
		makeF3( mat.secondaryColorAndParam.x, mat.secondaryColorAndParam.y, mat.secondaryColorAndParam.z ),
		0.0f, 1.0f );

	// Active/afterglow/bioluminescent emission can still occur even if L is below the horizon.
	const bool upperHemisphere = ( ndotv > 1e-4f && ndotl > 1e-4f );
	const ExoticF3 h = upperHemisphere ? exNormalize3( exAdd3( v, l ) ) : makeF3( 0.0f, 0.0f, 1.0f );
	const float ndoth = exSaturate( h.z );
	const float vdoth = exSaturate( exDot3( v, h ) );

	// ---- Material 1: Diffraction Grating / Structural Iridescence ----
	if ( mat.materialKind == kExoticDiffractionGrating ) {
		if ( !upperHemisphere ) {
			return out;
		}
		return evaluateDiffractionGratingCore( mat, v, l, h, baseAlbedo, baseRough, ndotv, ndotl, vdoth );
	}

	// ---- Material 2: Cholesteric Liquid Crystals & Thermochromic Pigments ----
	if ( mat.materialKind == kExoticCholestericThermochromic ) {
		if ( !upperHemisphere ) {
			return out;
		}
		const float refPitchNm = exClamp( mat.spectralOptics0.x, 180.0f, 1200.0f );
		const float refTempC = mat.spectralOptics0.y;
		const float tempSensPerC = exClamp( mat.spectralOptics0.z, -0.25f, 0.25f );
		const float birefringence = exClamp( mat.spectralOptics0.w, 0.03f, 0.45f );
		const float meanIor = exClamp( mat.spectralOptics1.x, 1.2f, 2.2f );
		const float minTempC = mat.spectralOptics1.y;
		const float maxTempC = exMax( mat.spectralOptics1.z, minTempC + 0.5f );
		const float tempC = in.viewDirAndTempC.w;

		// Helical pitch contracts as T increases: P(T) = P_ref * exp(-k_T * (T - T_ref)).
		const float pitchNm =
			exClamp( refPitchNm * exExp( -tempSensPerC * ( tempC - refTempC ) ), 140.0f, 1600.0f );
		const float sin2H = exMax( 1.0f - vdoth * vdoth, 0.0f );
		// Fergason oblique helical Bragg wavelength: lambda_B = P(T) * sqrt(n_bar^2 - sin^2(theta_h)).
		const float lambdaBragg = pitchNm * exSqrt( exMax( meanIor * meanIor - sin2H, 0.04f ) );
		const float bandwidthNm = exMax( birefringence * pitchNm, 18.0f );

		// Smooth activation window for thermochromic clearing/crystallization boundaries.
		const float lowEdge = exSaturate( ( tempC - ( minTempC - 3.0f ) ) / 4.0f );
		const float highEdge = exSaturate( ( ( maxTempC + 3.0f ) - tempC ) / 4.0f );
		const float activeWindow = lowEdge * highEdge;
		const float rMax = ( ( mat.flags & kExoticFlagDualHandedCholesteric ) != 0u ) ? 0.92f : 0.50f;

		ExoticF3 cieWeights[16];
		computeNonNegativeCieRec709Weights( cieWeights );
		const float dLambda = kOpticsLambdaSpanNm / static_cast<float>( kExoticSpectralBins );

		ExoticF3 clcRgb = makeF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
			const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
			const float u = ( lam - lambdaBragg ) / ( 0.5f * bandwidthNm );
			// Flat-top super-Gaussian Bragg stop-band reflectance <= rMax.
			const float rBand = rMax * activeWindow * exExp( -0.5f * u * u * ( 1.0f + 0.25f * u * u ) );
			clcRgb = exAdd3( clcRgb, exScale3( cieWeights[i], rBand ) );
		}

		const float coatRough = exClamp( mat.secondaryColorAndParam.w, kExoticMinRoughness, 0.6f );
		const float fTop = fresnelDielectricScalar( vdoth, 1.0f, meanIor );
		const float fTopBound = dielectricCoatAlbedoBound( ndotv, meanIor, coatRough );
		const float coatSpec = fTop * ggxSpecKernelIso( v, l, h, coatRough );
		const float clcSpecKernel = ggxSpecKernelIso( v, l, h, baseRough );

		const float transTop = exSaturate( 1.0f - fTopBound );
		const ExoticF3 clcTerm = exScale3( clcRgb, transTop * clcSpecKernel );
		const ExoticF3 subDiff =
			exScale3( baseAlbedo, transTop * ( 1.0f - rMax * activeWindow ) * kExoticInvPi );
		const ExoticF3 total = makeF3( coatSpec + clcTerm.x + subDiff.x, coatSpec + clcTerm.y + subDiff.y,
									   coatSpec + clcTerm.z + subDiff.z );

		out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
		out.emissiveAndPeakLambda.w = lambdaBragg;
		out.diagnostics = makeF4( activeWindow, bandwidthNm, fTop, 1.0f );
		return out;
	}

	// ---- Material 3: Pearlescent / Metallic Car-Paint Flakes ----
	if ( mat.materialKind == kExoticPearlescentCarPaint ) {
		if ( !upperHemisphere ) {
			return out;
		}
		const float coatIor = exClamp( mat.spectralOptics0.x, 1.1f, 2.2f );
		const float coatRough = exClamp( mat.spectralOptics0.y, kExoticMinRoughness, 0.5f );
		const float flakeDensity = exClamp( mat.spectralOptics0.z, 0.5f, 500.0f );
		const float flakeCoverage = exSaturate( mat.spectralOptics0.w );
		const float flakeRough = exClamp( mat.spectralOptics1.x, kExoticMinRoughness, 0.5f );
		const float flakeTiltStd = exClamp( mat.spectralOptics1.y, 0.0f, 0.45f );
		const float pearlThickNm = exMax( mat.spectralOptics1.z, 0.0f );
		const float flopExp = exClamp( mat.spectralOptics1.w, 0.5f, 8.0f );

		const float fCoat = fresnelDielectricScalar( vdoth, 1.0f, coatIor );
		const float fCoatBound = dielectricCoatAlbedoBound( ndotv, coatIor, coatRough );
		const float coatSpec = fCoat * ggxSpecKernelIso( v, l, h, coatRough );

		const OpticsF3 coatT =
			evalTwoWayFilmTransmittance( OpticsF3{ mat.absorptionSigmaAndDepth.x, mat.absorptionSigmaAndDepth.y,
												   mat.absorptionSigmaAndDepth.z },
										 exMax( mat.absorptionSigmaAndDepth.w, 0.0f ), ndotv, ndotl, coatIor );
		const ExoticF3 coatTrans = makeF3( ( 1.0f - fCoatBound ) * coatT.x, ( 1.0f - fCoatBound ) * coatT.y,
										   ( 1.0f - fCoatBound ) * coatT.z );

		// Angle-dependent metallic flop color (face color at normal -> flop color at oblique).
		const float flopT = exPowPos( exSaturate( 1.0f - vdoth ), flopExp );
		ExoticF3 flopF0 = exMix3( baseAlbedo, secColor, flopT );
		if ( pearlThickNm > 1.0f ) {
			const OpticsF3 pearl = evalBelcourBarlaThinFilmRgb( vdoth, pearlThickNm, 1.56f,
																OpticsF3{ flopF0.x, flopF0.y, flopF0.z } );
			flopF0 = makeF3( pearl.x, pearl.y, pearl.z );
		}

		// Broad metallic/pigment base lobe (strictly energy conserving at all grazing angles).
		const ExoticF3 baseF = fresnelSchlickRgb( vdoth, flopF0 );
		const float baseSpecKernel = ggxSpecKernelIso( v, l, h, baseRough );
		const float f0Upper =
			( pearlThickNm > 1.0f ) ? 1.0f : exMax( exMaxComponent( baseAlbedo ), exMaxComponent( secColor ) );
		const float baseFBound = schlickAlbedoBound( ndotv, f0Upper, baseRough );
		const ExoticF3 baseLobe =
			exAdd3( exScale3( baseF, baseSpecKernel ),
					exScale3( baseAlbedo, exSaturate( 1.0f - baseFBound ) * kExoticInvPi ) );

		// Discrete stochastic micro-flake glint lobe with exact projected-area energy normalization.
		ExoticF3 flakeLobe = makeF3( 0.0f, 0.0f, 0.0f );
		float glintMetric = 0.0f;
		if ( ( mat.flags & kExoticFlagEnableFlakeGlints ) != 0u && flakeCoverage > 1e-4f ) {
			const int32_t cx = exFloorToI32( in.uvAndExcitation.x * flakeDensity );
			const int32_t cy = exFloorToI32( in.uvAndExcitation.y * flakeDensity );
			const float gx = exGaussianHash( cx, cy, mat.seed ) * flakeTiltStd;
			const float gy = exGaussianHash( cx + 31, cy - 17, mat.seed ^ 0x9e3779b9u ) * flakeTiltStd;
			const ExoticF3 nf = exNormalize3( makeF3( gx, gy, 1.0f ) );
			const float nfDotV = exDot3( nf, v );
			const float nfDotL = exDot3( nf, l );
			const float nfDotH = exDot3( nf, h );
			if ( nfDotV > 0.05f && nfDotL > 0.05f && nfDotH > 1e-5f ) {
				const float aF = exClamp( flakeRough * flakeRough, kExoticMinAlpha, 1.0f );
				const float aF2 = aF * aF;
				const float dF = ::engine::render::microfacet::distribution(
					::engine::render::microfacet::angle( nf, h, nfDotH ), aF2 );
				const float lamV = 0.5f * ( -1.0f + exSqrt( 1.0f + aF2 * exMax( 1.0f - nfDotV * nfDotV, 0.0f ) /
																	   ( nfDotV * nfDotV ) ) );
				const float lamL = 0.5f * ( -1.0f + exSqrt( 1.0f + aF2 * exMax( 1.0f - nfDotL * nfDotL, 0.0f ) /
																	   ( nfDotL * nfDotL ) ) );
				const float g2F = 1.0f / ( 1.0f + lamV + lamL );
				// Divided by (4 * nfDotV * ndotl) so int_{H+} f * ndotl dL <= int_{H+(nf)} D_V(H) dH <= 1.0!
				const float fKernel = ( dF * g2F ) / exMax( 4.0f * nfDotV * ndotl, 1e-6f );
				const ExoticF3 flakeF = fresnelSchlickRgb( vdoth, flopF0 );
				flakeLobe = exScale3( flakeF, fKernel );
				glintMetric = fKernel;
			}
		}

		const ExoticF3 underCoat =
			exAdd3( exScale3( flakeLobe, flakeCoverage ), exScale3( baseLobe, 1.0f - flakeCoverage ) );
		const ExoticF3 total =
			makeF3( coatSpec + coatTrans.x * underCoat.x, coatSpec + coatTrans.y * underCoat.y,
					coatSpec + coatTrans.z * underCoat.z );
		out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
		out.emissiveAndPeakLambda.w = exMix( 520.0f, 610.0f, flopT );
		out.diagnostics = makeF4( glintMetric, flopT, fCoat, 1.0f );
		return out;
	}

	// ---- Material 4: Retroreflective Optics (Glass-Bead & Corner-Cube) ----
	if ( mat.materialKind == kExoticRetroreflective ) {
		if ( !upperHemisphere ) {
			return out;
		}
		const float coneHalfRad = exClamp( mat.spectralOptics0.x, 0.015f, 0.50f );
		const float retroEff = exSaturate( mat.spectralOptics0.y );
		const float beadIor = exClamp( mat.spectralOptics0.z, 1.3f, 2.4f );
		const float topRough = exClamp( mat.spectralOptics1.y, kExoticMinRoughness, 0.5f );
		const float retroWeight = exSaturate( mat.spectralOptics1.z );
		const float entranceExp = exClamp( mat.spectralOptics1.x, 0.25f, 6.0f );

		const float fTop = fresnelDielectricScalar( vdoth, 1.0f, beadIor );
		const float fTopBound = dielectricCoatAlbedoBound( ndotv, beadIor, topRough );
		const float topSpec = fTop * ggxSpecKernelIso( v, l, h, topRough );
		const float transTop = exSaturate( 1.0f - fTopBound );

		// Sharp backscatter lobe centered on V . L -> 1.
		const float kappa = exClamp( 2.0f / ( coneHalfRad * coneHalfRad ), 8.0f, 4000.0f );
		const float vmf = vmfDensity( l, v, kappa );

		// Entrance-angle acceptance (glass beads accept wide angles; corner cubes roll off faster with cos^p).
		const float cosProd = exSaturate( ndotv * ndotl );
		float aperture = exPowPos( cosProd, 0.5f * entranceExp );
		if ( mat.subMode == kRetroGlassBead ) {
			const float fEntry = fresnelDielectricScalar( exSqrt( cosProd ), 1.0f, beadIor );
			aperture *= ( 1.0f - fEntry ) * ( 1.0f - fEntry );
		} else {
			// Corner-cube requires triple-face TIR overlap; peaks sharply near normal incidence.
			aperture *= exSaturate( 1.15f * exPowPos( cosProd, 0.5f ) );
		}

		// Reciprocal, White-Furnace energy-conserving retroreflection BRDF:
		//   (ndotl / max(ndotv, ndotl, minCos)) <= 1.0 everywhere on H+, and int vmf dL <= 1.0!
		const float recipDenom = exMax( exMax( ndotv, ndotl ), kExoticMinCos );
		const float retroScalar = retroEff * exSaturate( aperture ) * ( vmf / recipDenom );
		const ExoticF3 retroTerm = exScale3( secColor, transTop * retroWeight * retroScalar );
		const ExoticF3 diffTerm = exScale3( baseAlbedo, transTop * ( 1.0f - retroWeight ) * kExoticInvPi );
		const ExoticF3 total = makeF3( topSpec + retroTerm.x + diffTerm.x, topSpec + retroTerm.y + diffTerm.y,
									   topSpec + retroTerm.z + diffTerm.z );

		out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
		out.emissiveAndPeakLambda.w = 570.0f;
		out.diagnostics = makeF4( retroScalar, exDot3( v, l ), fTop, 1.0f );
		return out;
	}

	// ---- Material 5: Photoluminescence / Phosphorescence & Bioluminescence ----
	if ( mat.materialKind == kExoticLuminescent ) {
		const float lambdaEx = exClamp( mat.spectralOptics0.x, 250.0f, 650.0f );
		const float lambdaEm = exClamp( mat.spectralOptics0.y, lambdaEx + 20.0f, 760.0f );
		const float qy = exSaturate( mat.spectralOptics0.z );
		const float tauFast = exMax( mat.spectralOptics0.w, 1e-3f );
		const float tauSlow = exMax( mat.spectralOptics1.x, tauFast );
		const float wFast = exSaturate( mat.spectralOptics1.y );
		const float tOptC = mat.spectralOptics1.z;
		const float km = exMax( mat.spectralOptics1.w, 1e-3f );

		const ExoticF3 emColor =
			( exMaxComponent( makeF3( mat.emissionColorAndGain.x, mat.emissionColorAndGain.y,
									  mat.emissionColorAndGain.z ) ) > 1e-4f )
				? exClamp3( makeF3( mat.emissionColorAndGain.x, mat.emissionColorAndGain.y,
									mat.emissionColorAndGain.z ),
							0.0f, 1.0f )
				: wavelengthNmToRec709( lambdaEm );
		const float peakGain = exMax( mat.emissionColorAndGain.w, 0.0f );

		// Passive reflected BRDF (strictly energy conserving <= 1.0).
		float fTop = 0.0f;
		ExoticF3 passiveBrdf = makeF3( 0.0f, 0.0f, 0.0f );
		if ( upperHemisphere ) {
			const float nSurf = exClamp( mat.extraOptics.x, 1.1f, 2.0f );
			fTop = fresnelDielectricScalar( vdoth, 1.0f, nSurf );
			const float fBound = dielectricCoatAlbedoBound( ndotv, nSurf, baseRough );
			const float spec = fTop * ggxSpecKernelIso( v, l, h, baseRough );
			const ExoticF3 diff = exScale3( baseAlbedo, exSaturate( 1.0f - fBound ) * kExoticInvPi );
			passiveBrdf = makeF3( spec + diff.x, spec + diff.y, spec + diff.z );
		}

		// Luminescent emission channel.
		float emIntensity = 0.0f;
		if ( mat.subMode == kLumFluorescence ) {
			// Stokes-shifted UV/blue fluorescence: photon energy efficiency = (lambdaEx / lambdaEm) < 1.
			const float stokesRatio = lambdaEx / lambdaEm;
			const float absorbed = exMax( in.uvAndExcitation.z, 0.0f ) * exSaturate( mat.extraOptics.z ) +
								   exMax( in.blueIrradiance, 0.0f ) * exSaturate( mat.extraOptics.w );
			emIntensity = absorbed * qy * stokesRatio * peakGain * kExoticInvPi;
		} else if ( mat.subMode == kLumPhosphorescence ) {
			// Bi-exponential triplet trap afterglow decay I(t) = I0 * (w_f*exp(-t/tau_f) +
			// (1-w_f)*exp(-t/tau_s)).
			const float tDark = exMax( in.lightDirAndTimeSec.w, 0.0f );
			const float charge = exClamp( in.uvAndExcitation.z, 0.0f, 4.0f );
			const float decay =
				wFast * exExp( -tDark / tauFast ) + ( 1.0f - wFast ) * exExp( -tDark / tauSlow );
			emIntensity = charge * qy * decay * peakGain * kExoticInvPi;
		} else {
			// Enzymatic Luciferin-Luciferase bioluminescence (Michaelis-Menten + thermal enzyme envelope).
			const float sLuc = exMax( in.uvAndExcitation.w, 0.0f );
			const float o2 = exMax( in.oxygenConc, 0.0f );
			const float mmLuc = sLuc / ( km + sLuc );
			const float mmO2 = o2 / ( 0.15f + o2 );
			const float dT = in.viewDirAndTempC.w - tOptC;
			// Thermal enzyme kinetics: gentle Q10 rise toward tOptC, sharp thermal denaturation above tOptC +
			// 15 C.
			const float sigmaT = ( dT > 0.0f ) ? 9.0f : 16.0f;
			const float thermalEnv = exExp( -0.5f * ( dT / sigmaT ) * ( dT / sigmaT ) );
			emIntensity = mmLuc * mmO2 * thermalEnv * qy * peakGain * kExoticInvPi;
		}

		const ExoticF3 emissive = exScale3( emColor, emIntensity );
		out.brdfAndEnergyBound = makeF4( passiveBrdf.x, passiveBrdf.y, passiveBrdf.z, 1.0f );
		out.emissiveAndPeakLambda = makeF4( emissive.x, emissive.y, emissive.z, lambdaEm );
		out.diagnostics = makeF4( emIntensity, lambdaEm - lambdaEx, fTop, 1.0f );
		return out;
	}

	// ---- Material 6: Gemstone Cauchy Dispersion & Brilliance ----
	if ( mat.materialKind == kExoticGemstone ) {
		if ( !upperHemisphere ) {
			return out;
		}
		const float ior589 = exClamp( mat.spectralOptics0.x, 1.2f, 3.2f );
		const float abbe = exClamp( mat.spectralOptics0.y, 10.0f, 120.0f );
		const float internalPathM = exMax( mat.spectralOptics0.z, 0.0f );
		const float fireSpread = exClamp( mat.spectralOptics0.w, 0.0f, 12.0f );
		const float crownRough = exClamp( mat.spectralOptics1.y, kExoticMinRoughness, 0.5f );
		const float internalRough = exClamp( mat.spectralOptics1.z, 0.04f, 0.6f );

		const OpticsF3 bodyTrans = evalBeerLambertTransmittance( OpticsF3{ mat.absorptionSigmaAndDepth.x,
																		   mat.absorptionSigmaAndDepth.y,
																		   mat.absorptionSigmaAndDepth.z },
																 internalPathM );

		ExoticF3 cieWeights[16];
		computeNonNegativeCieRec709Weights( cieWeights );
		const float dLambda = kOpticsLambdaSpanNm / static_cast<float>( kExoticSpectralBins );

		const float crownSpecKernel = ggxSpecKernelIso( v, l, h, crownRough );
		const float fireKappa = exClamp( 2.0f / ( internalRough * internalRough ), 10.0f, 600.0f );
		const float invCosL = grazingSafeInvCos( ndotl );

		// Crown refraction plane tangent direction for prism-dispersed spectral fire.
		const float vxyLen = exSqrt( v.x * v.x + v.y * v.y );
		const ExoticF2 dispAxis =
			( vxyLen > 1e-4f ) ? ExoticF2{ v.x / vxyLen, v.y / vxyLen } : ExoticF2{ 1.0f, 0.0f };

		const float nF = evalCauchyIor( 486.1327f, ior589, abbe );
		const float nC = evalCauchyIor( 656.2725f, ior589, abbe );
		const float dispersionDeltaN = exMax( nF - nC, 0.0f );

		ExoticF3 totalRgb = makeF3( 0.0f, 0.0f, 0.0f );
		float fMean = 0.0f;
		float bestFireLam = 589.29f;
		float bestFireVal = 0.0f;

		for ( uint32_t i = 0u; i < kExoticSpectralBins; ++i ) {
			const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
			const float nLam = evalCauchyIor( lam, ior589, abbe );
			const float fLam = fresnelDielectricScalar( vdoth, 1.0f, nLam );
			const float fBound = dielectricCoatAlbedoBound( ndotv, nLam, crownRough );
			fMean += fLam;

			// Exact internal TIR brilliance efficiency from SpectralOptics.h (Stern/Lekner-Dorf).
			const float tirEff = evalLeknerDorfInternalReflection( nLam );

			// Prism-dispersed pavilion return direction around mirror reflection (-v.x, -v.y, v.z).
			const float angShift = fireSpread * ( nLam - ior589 );
			const float rx = -v.x + angShift * dispAxis.x;
			const float ry = -v.y + angShift * dispAxis.y;
			const float rxy2 = rx * rx + ry * ry;
			float fireLobe = 0.0f;
			if ( rxy2 < 0.999f ) {
				const ExoticF3 fireDir = makeF3( rx, ry, exSqrt( 1.0f - rxy2 ) );
				fireLobe = vmfDensity( l, fireDir, fireKappa ) * invCosL;
			}

			const float specVal = fLam * crownSpecKernel;
			const float fireVal = exSaturate( 1.0f - fBound ) * tirEff * fireLobe;
			if ( fireVal > bestFireVal ) {
				bestFireVal = fireVal;
				bestFireLam = lam;
			}
			const ExoticF3 w = cieWeights[i];
			totalRgb.x += w.x * ( specVal + bodyTrans.x * fireVal );
			totalRgb.y += w.y * ( specVal + bodyTrans.y * fireVal );
			totalRgb.z += w.z * ( specVal + bodyTrans.z * fireVal );
		}

		// Optional gemstone UV fluorescence (e.g., Ruby Cr3+ 694.3 nm fluorescence).
		const float gemFluoYield = exSaturate( mat.spectralOptics1.w );
		ExoticF3 gemEmissive = makeF3( 0.0f, 0.0f, 0.0f );
		if ( gemFluoYield > 1e-4f && in.uvAndExcitation.z > 0.0f ) {
			const ExoticF3 emCol = wavelengthNmToRec709( 694.3f );
			gemEmissive = exScale3( emCol, in.uvAndExcitation.z * gemFluoYield * 0.5f * kExoticInvPi );
		}

		out.brdfAndEnergyBound = makeF4( totalRgb.x, totalRgb.y, totalRgb.z, 1.0f );
		out.emissiveAndPeakLambda = makeF4( gemEmissive.x, gemEmissive.y, gemEmissive.z, bestFireLam );
		out.diagnostics = makeF4( dispersionDeltaN * 1000.0f, bestFireVal,
								  fMean / static_cast<float>( kExoticSpectralBins ), 1.0f );
		return out;
	}

	// ---- Material 7: Anisotropic Velvet / Silk / Brushed-Metal & Holographic Foil ----
	if ( mat.materialKind == kExoticAnisotropicAndHolographic ) {
		if ( !upperHemisphere ) {
			return out;
		}
		const float tangentAngle = mat.spectralOptics0.x;
		const float strength = exSaturate( mat.spectralOptics0.y );
		const float foilPitchNm = exClamp( mat.spectralOptics0.z, 300.0f, 4000.0f );
		const float filmThickNm = exMax( mat.spectralOptics0.w, 0.0f );
		const float metallic01 = exSaturate( mat.spectralOptics1.x );
		const float f0Diel = exClamp( mat.spectralOptics1.y, 0.01f, 0.25f );
		const float sheenRough = exClamp( mat.spectralOptics1.z, 0.15f, 1.0f );
		const float domainScale = exClamp( mat.spectralOptics1.w, 0.1f, 50.0f );

		if ( mat.subMode == kAnisoVelvet ) {
			const float sheenScalar = strength * charlieSheenBrdfScalar( ndotv, ndotl, ndoth, sheenRough );
			const float sheenBound = strength * charlieSheenAlbedoBound( ndotv, sheenRough );
			const ExoticF3 sheenTerm = exScale3( secColor, sheenScalar );
			const ExoticF3 diffTerm = exScale3( baseAlbedo, exSaturate( 1.0f - sheenBound ) * kExoticInvPi );
			const ExoticF3 total = exAdd3( sheenTerm, diffTerm );
			out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
			out.diagnostics = makeF4( sheenScalar, sheenBound, 0.0f, 1.0f );
			return out;
		}

		const float cT = exCos( tangentAngle );
		const float sT = exSin( tangentAngle );
		const ExoticF3 vR = rotateZ( v, cT, sT );
		const ExoticF3 lR = rotateZ( l, cT, sT );
		const ExoticF3 hR = rotateZ( h, cT, sT );

		float ax = baseRough * baseRough;
		float ay = ax;
		anisoAlphasFromRoughness( baseRough, mat.secondaryColorAndParam.w, ax, ay );

		if ( mat.subMode == kAnisoSilk ) {
			// Shot-silk anisotropic weave: warp (baseAlbedo) vs weft (secColor) cross-thread shift.
			const float hxy2 = hR.x * hR.x + hR.y * hR.y;
			const float weftBlend = ( hxy2 > 1e-6f ) ? ( ( hR.y * hR.y ) / hxy2 ) : 0.5f;
			const ExoticF3 silkColor = exMix3( baseAlbedo, secColor, weftBlend );
			const float silkMaxAlbedo = exMax( exMaxComponent( baseAlbedo ), exMaxComponent( secColor ) );
			const float f0SilkMax = exMix( f0Diel, silkMaxAlbedo, 0.35f * strength );
			const ExoticF3 fSilk = fresnelSchlickRgb(
				vdoth, exMix3( makeF3( f0Diel, f0Diel, f0Diel ), silkColor, 0.35f * strength ) );
			const float specKernel = ggxSpecKernelAniso( vR, lR, hR, ax, ay );
			const float fBound = schlickAlbedoBound( ndotv, f0SilkMax, baseRough );
			const ExoticF3 specTerm = exScale3( fSilk, specKernel );
			const ExoticF3 diffTerm = exScale3( silkColor, exSaturate( 1.0f - fBound ) * kExoticInvPi );
			const ExoticF3 total = exAdd3( specTerm, diffTerm );
			out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
			out.diagnostics = makeF4( specKernel, weftBlend, exMaxComponent( fSilk ), 1.0f );
			return out;
		}

		if ( mat.subMode == kAnisoBrushedMetal ) {
			const ExoticF3 f0Metal = exMix3( makeF3( f0Diel, f0Diel, f0Diel ), baseAlbedo, metallic01 );
			const ExoticF3 fMetal = fresnelSchlickRgb( vdoth, f0Metal );
			const float specKernel = ggxSpecKernelAniso( vR, lR, hR, ax, ay );
			const float fBound = schlickAlbedoBound( ndotv, exMaxComponent( f0Metal ), baseRough );
			const ExoticF3 specTerm = exScale3( fMetal, specKernel );
			const ExoticF3 diffTerm =
				exScale3( baseAlbedo, ( 1.0f - metallic01 ) * exSaturate( 1.0f - fBound ) * kExoticInvPi );
			const ExoticF3 total = exAdd3( specTerm, diffTerm );
			out.brdfAndEnergyBound = makeF4( total.x, total.y, total.z, 1.0f );
			out.diagnostics = makeF4( specKernel, ax / exMax( ay, 1e-4f ), exMaxComponent( fMetal ), 1.0f );
			return out;
		}

		// Holographic Foil: embossed multi-domain diffraction grating + thin-film metallic base.
		const int32_t cellX = exFloorToI32( in.uvAndExcitation.x * domainScale );
		const int32_t cellY = exFloorToI32( in.uvAndExcitation.y * domainScale );
		const float domAngle =
			tangentAngle + kExoticPi * exHashFloat01( static_cast<uint32_t>( cellX ),
													  static_cast<uint32_t>( cellY ), mat.seed );
		const float domPitch =
			foilPitchNm *
			( 0.85f + 0.30f * exHashFloat01( static_cast<uint32_t>( cellX + 19 ),
											 static_cast<uint32_t>( cellY - 7 ), mat.seed ^ 0x517cc1b7u ) );

		ExoticMaterialDesc foilGrating = mat;
		foilGrating.materialKind = kExoticDiffractionGrating;
		foilGrating.subMode = kGratingLinearGrooves;
		foilGrating.spectralOptics0 =
			makeF4( domPitch, domAngle, exClamp( strength, 0.25f, 0.85f ), filmThickNm );
		foilGrating.spectralOptics1 = makeF4( 1.50f, 0.0f, 0.0f, 120.0f );
		return evaluateDiffractionGratingCore( foilGrating, v, l, h, baseAlbedo, baseRough, ndotv, ndotl,
											   vdoth );
	}

	return out;
}

// ----------------------------------------------------------------------------
// 2. Shared White-Furnace Hemispherical Directional Albedo Integrator
//    4-Strategy Balance-Heuristic MIS: Cosine + GGX VNDF + Retro vMF + Specular
// ----------------------------------------------------------------------------

namespace furnace_detail {

using namespace exotic_detail;

inline ExoticF2 hammersley2d( uint32_t i, uint32_t n ) {
	uint32_t bits = i;
	bits = ( bits << 16u ) | ( bits >> 16u );
	bits = ( ( bits & 0x55555555u ) << 1u ) | ( ( bits & 0xAAAAAAAAu ) >> 1u );
	bits = ( ( bits & 0x33333333u ) << 2u ) | ( ( bits & 0xCCCCCCCCu ) >> 2u );
	bits = ( ( bits & 0x0F0F0F0Fu ) << 4u ) | ( ( bits & 0xF0F0F0F0u ) >> 4u );
	bits = ( ( bits & 0x00FF00FFu ) << 8u ) | ( ( bits & 0xFF00FF00u ) >> 8u );
	const float vdc = static_cast<float>( bits ) * 2.3283064365386963e-10f;
	return ExoticF2{ ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n > 0u ? n : 1u ), vdc };
}

inline ExoticF3 sampleCosineHemisphere( ExoticF2 u ) {
	const float r = exSqrt( exSaturate( u.x ) );
	const float phi = kExoticTwoPi * u.y;
	return makeF3( r * exCos( phi ), r * exSin( phi ), exSqrt( exMax( 1.0f - u.x, 0.0f ) ) );
}

inline ExoticF3 sampleGgxVndfIso( ExoticF3 v, float alpha, ExoticF2 u ) {
	const float a = exClamp( alpha, kExoticMinAlpha, 1.0f );
	const ExoticF3 vh = exNormalize3( makeF3( a * v.x, a * v.y, v.z ) );
	const float lensq = vh.x * vh.x + vh.y * vh.y;
	const ExoticF3 t1 = ( lensq > 1e-8f ) ? exScale3( makeF3( -vh.y, vh.x, 0.0f ), 1.0f / exSqrt( lensq ) )
										  : makeF3( 1.0f, 0.0f, 0.0f );
	const ExoticF3 t2 =
		makeF3( vh.y * t1.z - vh.z * t1.y, vh.z * t1.x - vh.x * t1.z, vh.x * t1.y - vh.y * t1.x );
	const float r = exSqrt( exSaturate( u.x ) );
	const float phi = kExoticTwoPi * u.y;
	const float sx = r * exCos( phi );
	float sy = r * exSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	sy = ( 1.0f - s ) * exSqrt( exMax( 1.0f - sx * sx, 0.0f ) ) + s * sy;
	const float sz = exSqrt( exMax( 1.0f - sx * sx - sy * sy, 0.0f ) );
	const ExoticF3 nh = exAdd3( exAdd3( exScale3( t1, sx ), exScale3( t2, sy ) ), exScale3( vh, sz ) );
	return exNormalize3( makeF3( a * nh.x, a * nh.y, exMax( nh.z, 1e-5f ) ) );
}

inline float pdfGgxVndfIso( ExoticF3 v, ExoticF3 l, float alpha ) {
	if ( v.z <= 1e-4f || l.z <= 1e-4f ) {
		return 0.0f;
	}
	const ExoticF3 h = exNormalize3( exAdd3( v, l ) );
	if ( h.z <= 1e-5f ) {
		return 0.0f;
	}
	const float a = exClamp( alpha, kExoticMinAlpha, 1.0f );
	const float d = ggxDistributionAniso( h, a, a );
	const float g1 = 1.0f / ( 1.0f + ggxLambdaAniso( v, a, a ) );
	return ( g1 * d ) / exMax( 4.0f * v.z, 1e-6f );
}

// Exact GGX VNDF reflection sampling & PDF in a tilted micro-flake normal frame nf,
// matching the micro-flake alpha clamp kExoticMinRoughness^2 in evaluateExoticMaterial.
inline ExoticF3 sampleGgxVndfFrame( ExoticF3 v, ExoticF3 nf, float alpha, ExoticF2 u ) {
	const ExoticF3 up = ( exAbs( nf.z ) < 0.99f ) ? makeF3( 0.0f, 0.0f, 1.0f ) : makeF3( 1.0f, 0.0f, 0.0f );
	const ExoticF3 t1 = exNormalize3(
		makeF3( up.y * nf.z - up.z * nf.y, up.z * nf.x - up.x * nf.z, up.x * nf.y - up.y * nf.x ) );
	const ExoticF3 t2 =
		makeF3( nf.y * t1.z - nf.z * t1.y, nf.z * t1.x - nf.x * t1.z, nf.x * t1.y - nf.y * t1.x );
	const ExoticF3 vLoc = makeF3( exDot3( v, t1 ), exDot3( v, t2 ), exDot3( v, nf ) );
	if ( vLoc.z <= 1e-4f ) {
		return makeF3( 0.0f, 0.0f, -1.0f );
	}
	const float a = exClamp( alpha, kExoticMinAlpha, 1.0f );
	const ExoticF3 vh = exNormalize3( makeF3( a * vLoc.x, a * vLoc.y, vLoc.z ) );
	const float lensq = vh.x * vh.x + vh.y * vh.y;
	const ExoticF3 u1 = ( lensq > 1e-8f ) ? exScale3( makeF3( -vh.y, vh.x, 0.0f ), 1.0f / exSqrt( lensq ) )
										  : makeF3( 1.0f, 0.0f, 0.0f );
	const ExoticF3 u2 =
		makeF3( vh.y * u1.z - vh.z * u1.y, vh.z * u1.x - vh.x * u1.z, vh.x * u1.y - vh.y * u1.x );
	const float r = exSqrt( exSaturate( u.x ) );
	const float phi = kExoticTwoPi * u.y;
	const float sx = r * exCos( phi );
	float sy = r * exSin( phi );
	const float s = 0.5f * ( 1.0f + vh.z );
	sy = ( 1.0f - s ) * exSqrt( exMax( 1.0f - sx * sx, 0.0f ) ) + s * sy;
	const float sz = exSqrt( exMax( 1.0f - sx * sx - sy * sy, 0.0f ) );
	const ExoticF3 nh = exAdd3( exAdd3( exScale3( u1, sx ), exScale3( u2, sy ) ), exScale3( vh, sz ) );
	const ExoticF3 hLoc = exNormalize3( makeF3( a * nh.x, a * nh.y, exMax( nh.z, 1e-5f ) ) );
	const ExoticF3 h = exNormalize3(
		exAdd3( exAdd3( exScale3( t1, hLoc.x ), exScale3( t2, hLoc.y ) ), exScale3( nf, hLoc.z ) ) );
	const float vhDot = exDot3( v, h );
	return exNormalize3( exSub3( exScale3( h, 2.0f * vhDot ), v ) );
}

inline float pdfGgxVndfFrame( ExoticF3 v, ExoticF3 l, ExoticF3 nf, float alpha ) {
	const float nfDotV = exDot3( nf, v );
	if ( nfDotV <= 1e-4f || l.z <= 1e-4f ) {
		return 0.0f;
	}
	const ExoticF3 h = exNormalize3( exAdd3( v, l ) );
	const float nfDotH = exDot3( nf, h );
	if ( nfDotH <= 1e-5f ) {
		return 0.0f;
	}
	const float a = exClamp( alpha, kExoticMinAlpha, 1.0f );
	const float a2 = a * a;
	const float dF =
		::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( nf, h, nfDotH ), a2 );
	const float lamV =
		0.5f * ( -1.0f + exSqrt( 1.0f + a2 * exMax( 1.0f - nfDotV * nfDotV, 0.0f ) / ( nfDotV * nfDotV ) ) );
	const float g1V = 1.0f / ( 1.0f + lamV );
	return ( g1V * dF ) / exMax( 4.0f * nfDotV, 1e-6f );
}

// Exact inverse-CDF sampling of von Mises-Fisher lobe centered on unit direction center.
inline ExoticF3 sampleVmf( ExoticF3 center, float kappa, ExoticF2 u ) {
	const float k = exMax( kappa, 1e-3f );
	const float u1 = exClamp( u.x, 1e-6f, 1.0f - 1e-6f );
	const float expNeg2k = exExp( -2.0f * k );
	const float cosTheta = 1.0f + ( exLog( u1 + ( 1.0f - u1 ) * expNeg2k ) / k );
	const float sinTheta = exSqrt( exMax( 1.0f - cosTheta * cosTheta, 0.0f ) );
	const float phi = kExoticTwoPi * u.y;

	const ExoticF3 up = ( exAbs( center.z ) < 0.99f ) ? makeF3( 0.0f, 0.0f, 1.0f ) : makeF3( 1.0f, 0.0f, 0.0f );
	const ExoticF3 t1 =
		exNormalize3( makeF3( up.y * center.z - up.z * center.y, up.z * center.x - up.x * center.z,
							  up.x * center.y - up.y * center.x ) );
	const ExoticF3 t2 = makeF3( center.y * t1.z - center.z * t1.y, center.z * t1.x - center.x * t1.z,
								center.x * t1.y - center.y * t1.x );
	return exNormalize3(
		exAdd3( exAdd3( exScale3( t1, sinTheta * exCos( phi ) ), exScale3( t2, sinTheta * exSin( phi ) ) ),
				exScale3( center, cosTheta ) ) );
}

} // namespace furnace_detail

inline ExoticWhiteFurnaceResult integrateExoticWhiteFurnace( ExoticMaterialDesc mat,
															 ExoticWhiteFurnaceQuery q ) {
	using namespace exotic_detail;
	using namespace furnace_detail;

	const float mu = exClamp( q.cosThetaV, 0.05f, 1.0f );
	const float sinV = exSqrt( exMax( 1.0f - mu * mu, 0.0f ) );
	const ExoticF3 v = makeF3( sinV, 0.0f, mu );
	const uint32_t totalN = q.sampleCount >= 16u ? q.sampleCount : 16u;

	const float baseR = exClamp( mat.baseAlbedoAndRoughness.w, kExoticMinRoughness, 1.0f );
	float alphaBase = exClamp( baseR * baseR, kExoticMinAlpha, 1.0f );
	float alphaSpec2 = exClamp( 0.12f * 0.12f, kExoticMinAlpha, 1.0f );
	float vmfKappa1 = 60.0f;
	float vmfKappa2 = 16.0f;
	ExoticF3 vmfCenter1 = makeF3( -v.x, -v.y, v.z );
	ExoticF3 vmfCenter2 = makeF3( -v.x, -v.y, v.z );
	bool useDualVmf = false;
	bool useFlakeVndf = false;
	ExoticF3 flakeNormal = makeF3( 0.0f, 0.0f, 1.0f );
	float flakeAlpha = kExoticMinAlpha;

	if ( mat.materialKind == kExoticRetroreflective ) {
		const float cone = exClamp( mat.spectralOptics0.x, 0.015f, 0.50f );
		vmfKappa1 = exClamp( 2.0f / ( cone * cone ), 8.0f, 4000.0f );
		vmfCenter1 = v;
		alphaSpec2 = exClamp( mat.spectralOptics1.y * mat.spectralOptics1.y, kExoticMinAlpha, 0.5f );
	} else if ( mat.materialKind == kExoticPearlescentCarPaint ) {
		alphaSpec2 = exClamp( mat.spectralOptics0.y * mat.spectralOptics0.y, kExoticMinAlpha, 0.5f );
		vmfKappa1 = 24.0f;
		const float flakeCoverage = exSaturate( mat.spectralOptics0.w );
		if ( ( mat.flags & kExoticFlagEnableFlakeGlints ) != 0u && flakeCoverage > 1e-4f ) {
			const float flakeDensity = exClamp( mat.spectralOptics0.z, 0.5f, 500.0f );
			const float flakeRough = exClamp( mat.spectralOptics1.x, kExoticMinRoughness, 0.5f );
			const float flakeTiltStd = exClamp( mat.spectralOptics1.y, 0.0f, 0.45f );
			const int32_t cx = exFloorToI32( q.uvAndPad.x * flakeDensity );
			const int32_t cy = exFloorToI32( q.uvAndPad.y * flakeDensity );
			const float gx = exGaussianHash( cx, cy, mat.seed ) * flakeTiltStd;
			const float gy = exGaussianHash( cx + 31, cy - 17, mat.seed ^ 0x9e3779b9u ) * flakeTiltStd;
			flakeNormal = exNormalize3( makeF3( gx, gy, 1.0f ) );
			flakeAlpha = exClamp( flakeRough * flakeRough, kExoticMinAlpha, 1.0f );
			if ( exDot3( flakeNormal, v ) > 0.05f ) {
				useFlakeVndf = true;
			}
		}
	} else if ( mat.materialKind == kExoticGemstone ) {
		const float ior589 = exClamp( mat.spectralOptics0.x, 1.2f, 3.2f );
		const float abbe = exClamp( mat.spectralOptics0.y, 10.0f, 120.0f );
		const float fireSpread = exClamp( mat.spectralOptics0.w, 0.0f, 12.0f );
		const float cr = exClamp( mat.spectralOptics1.y, kExoticMinRoughness, 0.5f );
		const float ir = exClamp( mat.spectralOptics1.z, 0.04f, 0.6f );
		alphaBase = exClamp( cr * cr, kExoticMinAlpha, 1.0f );
		const float fireKappa = exClamp( 2.0f / ( ir * ir ), 10.0f, 600.0f );
		const float vxyLen = exSqrt( v.x * v.x + v.y * v.y );
		const ExoticF2 dispAxis =
			( vxyLen > 1e-4f ) ? ExoticF2{ v.x / vxyLen, v.y / vxyLen } : ExoticF2{ 1.0f, 0.0f };
		const float nBlue = engine::color::optics::evalCauchyIor( 440.0f, ior589, abbe );
		const float shiftBlue = fireSpread * ( nBlue - ior589 );
		const float bx = -v.x + shiftBlue * dispAxis.x;
		const float by = -v.y + shiftBlue * dispAxis.y;
		const float br2 = bx * bx + by * by;
		if ( br2 < 0.999f ) {
			vmfCenter2 = makeF3( bx, by, exSqrt( 1.0f - br2 ) );
		}
		const float sigmaEff = exSqrt( ir * ir + 0.5f * shiftBlue * shiftBlue );
		const float kEff = exClamp( 2.0f / ( sigmaEff * sigmaEff ), 6.0f, fireKappa );
		vmfKappa1 = kEff;
		vmfKappa2 = kEff;
		useDualVmf = true;
	} else if ( ( mat.materialKind == kExoticDiffractionGrating && mat.subMode != kGratingOpalBragg ) ||
				( mat.materialKind == kExoticAnisotropicAndHolographic &&
				  mat.subMode == kAnisoHolographicFoil ) ) {
		float pitchNm = exClamp( mat.spectralOptics0.x, 150.0f, 10000.0f );
		float gAngle = mat.spectralOptics0.y;
		float rawOrderKappa = mat.spectralOptics1.w;
		if ( mat.materialKind == kExoticAnisotropicAndHolographic ) {
			const float domScale = exClamp( mat.spectralOptics1.w, 0.1f, 50.0f );
			const int32_t cx = exFloorToI32( q.uvAndPad.x * domScale );
			const int32_t cy = exFloorToI32( q.uvAndPad.y * domScale );
			gAngle = mat.spectralOptics0.x + kExoticPi * exHashFloat01( static_cast<uint32_t>( cx ),
																		static_cast<uint32_t>( cy ), mat.seed );
			pitchNm =
				exClamp( mat.spectralOptics0.z, 300.0f, 4000.0f ) *
				( 0.85f + 0.30f * exHashFloat01( static_cast<uint32_t>( cx + 19 ),
												 static_cast<uint32_t>( cy - 7 ), mat.seed ^ 0x517cc1b7u ) );
			rawOrderKappa = 120.0f;
		}
		const float cg = exCos( gAngle );
		const float sg = exSin( gAngle );
		const float sh = 550.0f / pitchNm;
		const float p1x = -v.x + sh * cg;
		const float p1y = -v.y + sh * sg;
		const float p1xy2 = p1x * p1x + p1y * p1y;
		if ( p1xy2 < 0.98f ) {
			vmfCenter1 = makeF3( p1x, p1y, exSqrt( 1.0f - p1xy2 ) );
		}
		const float m1x = -v.x - sh * cg;
		const float m1y = -v.y - sh * sg;
		const float m1xy2 = m1x * m1x + m1y * m1y;
		if ( m1xy2 < 0.98f ) {
			vmfCenter2 = makeF3( m1x, m1y, exSqrt( 1.0f - m1xy2 ) );
		}
		const float effKappa = diffractionOrderKappa( rawOrderKappa, pitchNm );
		const float sigmaRainbow = ( 0.5f * engine::color::optics::kOpticsLambdaSpanNm ) / pitchNm;
		const float sigmaLobeSq = 2.0f / exMax( effKappa, 8.0f );
		const float kProposal = exClamp( 2.0f / ( sigmaRainbow * sigmaRainbow + sigmaLobeSq ), 12.0f, 96.0f );
		vmfKappa1 = kProposal;
		vmfKappa2 = kProposal;
		useDualVmf = true;
	}

	const uint32_t nCos = totalN / 4u;
	const uint32_t nGgx1 = totalN / 4u;
	const uint32_t nStrat3 = totalN / 4u;
	const uint32_t nStrat4 = totalN - nCos - nGgx1 - nStrat3;

	const float wCos = static_cast<float>( nCos ) / static_cast<float>( totalN );
	const float wGgx1 = static_cast<float>( nGgx1 ) / static_cast<float>( totalN );
	const float wStrat3 = static_cast<float>( nStrat3 ) / static_cast<float>( totalN );
	const float wStrat4 = static_cast<float>( nStrat4 ) / static_cast<float>( totalN );

	ExoticF3 sumRgb = makeF3( 0.0f, 0.0f, 0.0f );
	float minChanSeen = 1e9f;
	uint32_t nonFiniteCount = 0u;

	for ( uint32_t s = 0u; s < totalN; ++s ) {
		ExoticF3 l = makeF3( 0.0f, 0.0f, 1.0f );
		if ( s < nCos ) {
			l = sampleCosineHemisphere( hammersley2d( s, nCos ) );
		} else if ( s < nCos + nGgx1 ) {
			const ExoticF3 h = sampleGgxVndfIso( v, alphaBase, hammersley2d( s - nCos, nGgx1 ) );
			const float vh = exDot3( v, h );
			l = exNormalize3( exSub3( exScale3( h, 2.0f * vh ), v ) );
		} else if ( s < nCos + nGgx1 + nStrat3 ) {
			if ( useDualVmf ) {
				l = sampleVmf( vmfCenter2, vmfKappa2, hammersley2d( s - nCos - nGgx1, nStrat3 ) );
			} else {
				const ExoticF3 h = sampleGgxVndfIso( v, alphaSpec2, hammersley2d( s - nCos - nGgx1, nStrat3 ) );
				const float vh = exDot3( v, h );
				l = exNormalize3( exSub3( exScale3( h, 2.0f * vh ), v ) );
			}
		} else {
			if ( useFlakeVndf ) {
				l = sampleGgxVndfFrame( v, flakeNormal, flakeAlpha,
										hammersley2d( s - nCos - nGgx1 - nStrat3, nStrat4 ) );
			} else {
				l = sampleVmf( vmfCenter1, vmfKappa1, hammersley2d( s - nCos - nGgx1 - nStrat3, nStrat4 ) );
			}
		}

		if ( l.z <= 1e-4f ) {
			continue;
		}
		const float pdfCos = l.z * kExoticInvPi;
		const float pdfGgx1 = pdfGgxVndfIso( v, l, alphaBase );
		const float pdfStrat3 =
			useDualVmf ? vmfDensity( l, vmfCenter2, vmfKappa2 ) : pdfGgxVndfIso( v, l, alphaSpec2 );
		const float pdfStrat4 = useFlakeVndf ? pdfGgxVndfFrame( v, l, flakeNormal, flakeAlpha )
											 : vmfDensity( l, vmfCenter1, vmfKappa1 );
		const float mixPdf = wCos * pdfCos + wGgx1 * pdfGgx1 + wStrat3 * pdfStrat3 + wStrat4 * pdfStrat4;
		if ( mixPdf <= 1e-10f ) {
			continue;
		}

		ExoticMaterialSampleInput sampleIn{};
		sampleIn.viewDirAndTempC = makeF4( v.x, v.y, v.z, q.temperatureC );
		sampleIn.lightDirAndTimeSec = makeF4( l.x, l.y, l.z, 0.0f );
		sampleIn.uvAndExcitation = makeF4( q.uvAndPad.x, q.uvAndPad.y, 0.0f, 0.0f );
		sampleIn.materialIndex = q.materialIndex;
		sampleIn.flags = 0u;
		sampleIn.oxygenConc = 0.0f;
		sampleIn.blueIrradiance = 0.0f;

		const ExoticMaterialEval ev = evaluateExoticMaterial( mat, sampleIn );
		const ExoticF3 brdf =
			makeF3( ev.brdfAndEnergyBound.x, ev.brdfAndEnergyBound.y, ev.brdfAndEnergyBound.z );
		if ( !exIsFinite( brdf.x ) || !exIsFinite( brdf.y ) || !exIsFinite( brdf.z ) ) {
			++nonFiniteCount;
			continue;
		}
		minChanSeen = exMin( minChanSeen, exMinComponent( brdf ) );
		const float weight = l.z / mixPdf;
		sumRgb = exAdd3( sumRgb, exScale3( brdf, weight ) );
	}

	const float invN = 1.0f / static_cast<float>( totalN );
	const ExoticF3 albedo = exScale3( sumRgb, invN );
	if ( minChanSeen > 1e8f ) {
		minChanSeen = 0.0f;
	}
	ExoticWhiteFurnaceResult res{};
	res.directionalAlbedoAndMax = makeF4( albedo.x, albedo.y, albedo.z, exMaxComponent( albedo ) );
	res.stats = makeF4( minChanSeen, mu, static_cast<float>( totalN ), static_cast<float>( nonFiniteCount ) );
	return res;
}

// ----------------------------------------------------------------------------
// 3. Historical Film Emulsions & Specialty Photographic Processes
// ----------------------------------------------------------------------------

namespace film_detail {

using namespace exotic_detail;

// Hurter-Driffield characteristic density curve D(E) in [0, dMax] with toe & shoulder.
inline float hdCurveDensity( float exposure, float gamma, float toeSoft, float shoulderComp, float dMax ) {
	const float e = exMax( exposure, 1e-6f );
	const float logE = exLog10( e + toeSoft * 0.015f );
	const float x = gamma * ( logE + 0.72f );
	const float sig = 1.0f / ( 1.0f + exExp( -x * ( 1.0f + 0.35f * shoulderComp ) ) );
	return dMax * sig;
}

inline float hdReversalTransmittance( float exposure, float gamma, float toeSoft, float shoulderComp,
									  float dMax ) {
	// 18% middle-gray calibrated Hurter-Driffield positive reversal curve (D_min=0.02, D_mid=0.7447 at E=0.18).
	const float dMin = 0.02f;
	const float u = exLog10( exMax( exposure, 1e-6f ) + toeSoft * 0.004f ) + 0.7447275f;
	const float fracMid = exClamp( ( 0.7447275f - dMin ) / exMax( dMax - dMin, 0.5f ), 0.05f, 0.90f );
	const float bias = exLog( ( 1.0f - fracMid ) / fracMid );
	const float slope = ( 2.2f + 0.6f * shoulderComp ) * gamma;
	const float dRev = dMin + ( dMax - dMin ) / ( 1.0f + exExp( exClamp( bias + slope * u, -40.0f, 40.0f ) ) );
	return exClamp( exPowPos( 10.0f, -dRev ), 0.0f, 1.0f );
}

} // namespace film_detail

inline FilmSampleOutput evaluateHistoricalFilmProcess( HistoricalFilmParams p, FilmSampleInput in ) {
	using namespace exotic_detail;
	using namespace film_detail;
	using namespace engine::color::optics;

	const ExoticF3 src =
		makeF3( exMax( in.rgbAndNir.x, 0.0f ), exMax( in.rgbAndNir.y, 0.0f ), exMax( in.rgbAndNir.z, 0.0f ) );
	const float nir = exMax( in.rgbAndNir.w, 0.0f );

	FilmSampleOutput out{};
	out.rgbAndDensity = makeF4( src.x, src.y, src.z, exLumaRec709( src ) );
	out.diagnostics = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );

	const float blend01 = exSaturate( p.toeShoulderDmax.w );
	if ( p.processKind == kFilmProcessNone || blend01 <= 1e-6f ) {
		return out;
	}
	if ( p.processKind >= kFilmProcessCount ) {
		out.diagnostics.w = 0.0f;
		return out;
	}

	const float ev = p.exposureContrastGrain.x + in.uvExposureSeed.z;
	const float expScale = exExp2( ev );
	const float contrast = exClamp( p.exposureContrastGrain.y, 0.25f, 3.0f );
	const float grainAmt = ( p.enableGrain != 0u ) ? exClamp( p.exposureContrastGrain.z, 0.0f, 1.0f ) : 0.0f;
	const float grainScale = exClamp( p.exposureContrastGrain.w, 0.25f, 64.0f );
	const float satBoost = exClamp( p.dyeAndFilterParams.x, 0.2f, 2.5f );
	const float yellowFilt = exSaturate( p.dyeAndFilterParams.y );
	const float paperTone = exSaturate( p.dyeAndFilterParams.z );
	const float mosaicFreq = exClamp( p.dyeAndFilterParams.w, 0.5f, 256.0f );
	const float toeSoft = exClamp( p.toeShoulderDmax.x, 0.01f, 2.0f );
	const float shoulderComp = exClamp( p.toeShoulderDmax.y, 0.0f, 2.0f );
	const float dMax = exClamp( p.toeShoulderDmax.z, 0.8f, 4.5f );

	const ExoticF3 eRgb = exScale3( src, expScale );
	const float eNir = nir * expScale;

	const int32_t gx = exFloorToI32( in.uvExposureSeed.x * grainScale );
	const int32_t gy = exFloorToI32( in.uvExposureSeed.y * grainScale );
	const uint32_t gSeed = p.seed ^ static_cast<uint32_t>( exFloorToI32( exAbs( in.uvExposureSeed.w ) ) );

	ExoticF3 rendered = src;
	float diagDensity = 0.0f;
	float diagGrain = 0.0f;
	float diagNir = 0.0f;
	float diagCyan = 0.0f;

	if ( p.processKind == kFilmProcessTechnicolor3Strip ) {
		// 3-Strip beamsplitter separation records -> subtractive CMY gelatin imbibition matrices.
		const float recR = exMax( 0.94f * eRgb.x + 0.08f * eRgb.y - 0.02f * eRgb.z, 0.0f );
		const float recG = exMax( 0.03f * eRgb.x + 0.96f * eRgb.y + 0.01f * eRgb.z, 0.0f );
		const float recB = exMax( -0.02f * eRgb.x + 0.10f * eRgb.y + 0.92f * eRgb.z, 0.0f );

		const float tR = hdReversalTransmittance( recR, 1.48f * contrast, toeSoft, shoulderComp, dMax );
		const float tG = hdReversalTransmittance( recG, 1.44f * contrast, toeSoft, shoulderComp, dMax );
		const float tB = hdReversalTransmittance( recB, 1.40f * contrast, toeSoft, shoulderComp, dMax );

		// Subtractive CMY dye densities with colored dye-coupler cross-talk.
		const float dC = -exLog( exMax( tR, 1e-4f ) );
		const float dM = -exLog( exMax( tG, 1e-4f ) );
		const float dY = -exLog( exMax( tB, 1e-4f ) );
		const float effR = satBoost * ( 1.04f * dC + 0.04f * dM );
		const float effG = satBoost * ( 0.12f * dC + 0.96f * dM + 0.06f * dY );
		const float effB = satBoost * ( 0.02f * dC + 0.14f * dM + 0.98f * dY );
		const OpticsF3 trans = evalBeerLambertTransmittance( OpticsF3{ effR, effG, effB }, 1.0f );
		// Classic Technicolor warm-crimson / cyan-teal dye transfer punch.
		rendered = exClamp3( makeF3( trans.x * 1.04f, trans.y * 0.99f, trans.z * 0.97f ), 0.0f, 1.0f );
		diagDensity = ( dC + dM + dY ) * ( 1.0f / 3.0f );
		diagCyan = dC;
	} else if ( p.processKind == kFilmProcessKodachrome64 ) {
		// Kodachrome 64 K-14 reversal: steep contrast, deep Dmax shadows, luminous warm reds.
		const float tR =
			hdReversalTransmittance( eRgb.x * 1.06f, 1.68f * contrast, toeSoft, shoulderComp, dMax );
		const float tG = hdReversalTransmittance( eRgb.y, 1.62f * contrast, toeSoft, shoulderComp, dMax );
		const float tB =
			hdReversalTransmittance( eRgb.z * 0.96f, 1.58f * contrast, toeSoft, shoulderComp, dMax );
		const float dC = -exLog( exMax( tR, 1e-4f ) );
		const float dM = -exLog( exMax( tG, 1e-4f ) );
		const float dY = -exLog( exMax( tB, 1e-4f ) );
		const OpticsF3 dyeT = evalBeerLambertTransmittance(
			OpticsF3{ 0.95f * dC + 0.03f * dM, 0.06f * dC + 0.98f * dM + 0.03f * dY, 0.03f * dM + 1.02f * dY },
			satBoost );
		rendered = exClamp3( makeF3( dyeT.x, dyeT.y, dyeT.z ), 0.0f, 1.0f );
		diagDensity = ( dC + dM + dY ) * ( 1.0f / 3.0f );
		diagCyan = dC;
	} else if ( p.processKind == kFilmProcessKodakTriX400 ) {
		// Panchromatic B&W sensitivity + Wratten optical lens filter.
		ExoticF3 fw = makeF3( 0.26f, 0.62f, 0.12f );
		if ( p.lensFilter == kLensFilterRed25 ) {
			fw = makeF3( 0.86f, 0.12f, 0.02f );
		} else if ( p.lensFilter == kLensFilterYellow8 ) {
			fw = makeF3( 0.42f, 0.55f, 0.03f );
		} else if ( p.lensFilter == kLensFilterGreen11 ) {
			fw = makeF3( 0.14f, 0.78f, 0.08f );
		}
		const float panE = exDot3( eRgb, fw );
		const float dNeg = hdCurveDensity( panE, 1.32f * contrast, toeSoft, shoulderComp, dMax );
		const float normD = exSaturate( dNeg / exMax( dMax, 0.5f ) );
		// Selwyn granularity PDF: RMS grain scales with sqrt(density) and rolls off in dense highlight
		// shoulder.
		const float rmsGrain =
			grainAmt * 0.14f * exSqrt( exMax( normD, 0.02f ) ) * ( 1.0f - 0.35f * normD * normD );
		const float gNoise = ( grainAmt > 0.0f ) ? ( exGaussianHash( gx, gy, gSeed ) * rmsGrain ) : 0.0f;
		const float bw = exSaturate( normD + gNoise );
		rendered = makeF3( bw, bw, bw );
		diagDensity = dNeg;
		diagGrain = gNoise;
	} else if ( p.processKind == kFilmProcessKodakAerochromeIr ) {
		// Kodak Aerochrome III 1443 False-Color Infrared Reversal Film (Wratten #12 yellow filter):
		//   NIR -> Cyan-forming layer (modulates output Red!)
		//   Red -> Magenta-forming layer (modulates output Green!)
		//   Green -> Yellow-forming layer (modulates output Blue!)
		const float blueLeak = ( 1.0f - yellowFilt ) * 0.35f * eRgb.z;
		const float nirRec = eNir + 0.06f * eRgb.x;
		const float redRec = eRgb.x + 0.08f * eRgb.y;
		const float grnRec = eRgb.y + blueLeak;

		const float outR = hdReversalTransmittance( nirRec, 1.55f * contrast, toeSoft, shoulderComp, dMax );
		const float outG = hdReversalTransmittance( redRec, 1.50f * contrast, toeSoft, shoulderComp, dMax );
		const float outB = hdReversalTransmittance( grnRec, 1.48f * contrast, toeSoft, shoulderComp, dMax );

		// Subtractive dye boost yields unmistakable crimson/magenta infrared foliage and cobalt skies.
		const float dC = -exLog( exMax( outR, 1e-4f ) );
		const float dM = -exLog( exMax( outG, 1e-4f ) );
		const float dY = -exLog( exMax( outB, 1e-4f ) );
		const OpticsF3 irT = evalBeerLambertTransmittance(
			OpticsF3{ 0.96f * dC, 0.08f * dC + 1.02f * dM, 0.04f * dM + 0.98f * dY }, satBoost );
		rendered = exClamp3( makeF3( irT.x, irT.y, irT.z ), 0.0f, 1.0f );
		diagDensity = ( dC + dM + dY ) * ( 1.0f / 3.0f );
		diagNir = outR;
		diagCyan = dC;
	} else if ( p.processKind == kFilmProcessCyanotype ) {
		// Herschel (1842) UV/Blue-sensitive ferric-ferrocyanide contact print -> Prussian Blue on cotton rag
		// paper.
		const float uvBlueE = 0.04f * eRgb.x + 0.16f * eRgb.y + 0.80f * eRgb.z;
		const float dPrussian = hdCurveDensity( uvBlueE, 1.35f * contrast, toeSoft, shoulderComp, dMax );
		// Inverted contact negative -> high exposure precipitates deeper Prussian Blue pigment.
		const float pigmentDepth = exClamp( ( dMax - dPrussian ) / exMax( dMax, 0.5f ), 0.0f, 1.0f );
		const OpticsF3 prussianT =
			evalBeerLambertTransmittance( OpticsF3{ 4.10f, 1.65f, 0.42f }, pigmentDepth * 1.15f );
		const ExoticF3 paperRgb =
			exMix3( makeF3( 1.0f, 1.0f, 1.0f ), makeF3( 0.95f, 0.93f, 0.88f ), paperTone );
		rendered =
			exClamp3( makeF3( paperRgb.x * prussianT.x, paperRgb.y * prussianT.y, paperRgb.z * prussianT.z ),
					  0.0f, 1.0f );
		diagDensity = pigmentDepth * dMax;
	} else if ( p.processKind == kFilmProcessAutochrome ) {
		// Lumiere Autochrome (1907): additive Orange-Red / Green / Violet-Blue potato-starch grain mosaic.
		const int32_t sx = exFloorToI32( in.uvExposureSeed.x * mosaicFreq );
		const int32_t sy = exFloorToI32( in.uvExposureSeed.y * mosaicFreq );
		const float pick =
			exHashFloat01( static_cast<uint32_t>( sx ), static_cast<uint32_t>( sy ), gSeed ^ 0xa53a9b1du );

		const ExoticF3 dyeOrange = makeF3( 0.96f, 0.36f, 0.08f );
		const ExoticF3 dyeGreen = makeF3( 0.16f, 0.90f, 0.22f );
		const ExoticF3 dyeViolet = makeF3( 0.16f, 0.18f, 0.94f );
		const ExoticF3 starchFilter =
			( pick < 0.333f ) ? dyeOrange : ( ( pick < 0.667f ) ? dyeGreen : dyeViolet );

		// Macro pastel Autochrome response blended with resolved micro-grain starch filter.
		const float grainT = exClamp( grainAmt, 0.0f, 0.65f );
		const float tR = hdReversalTransmittance( 0.84f * eRgb.x + 0.14f * eRgb.y + 0.02f * eRgb.z,
												  1.25f * contrast, toeSoft, shoulderComp, dMax );
		const float tG = hdReversalTransmittance( 0.10f * eRgb.x + 0.82f * eRgb.y + 0.08f * eRgb.z,
												  1.25f * contrast, toeSoft, shoulderComp, dMax );
		const float tB = hdReversalTransmittance( 0.06f * eRgb.x + 0.12f * eRgb.y + 0.82f * eRgb.z,
												  1.25f * contrast, toeSoft, shoulderComp, dMax );
		const ExoticF3 macroRgb = makeF3( tR * 0.96f, tG * 0.93f, tB * 0.86f );
		const float grainExposure =
			exDot3( eRgb, starchFilter ) / exMax( starchFilter.x + starchFilter.y + starchFilter.z, 0.5f );
		const float grainVal =
			hdReversalTransmittance( grainExposure * 2.2f, 1.25f * contrast, toeSoft, shoulderComp, dMax );
		const ExoticF3 grainRgb = exScale3( starchFilter, grainVal );

		rendered = exClamp3( exMix3( macroRgb, grainRgb, grainT ), 0.0f, 1.0f );
		diagDensity = 1.0f - exLumaRec709( rendered );
		diagGrain = pick;
	} else if ( p.processKind == kFilmProcessWetPlateCollodion ) {
		// Archer (1851) Wet-Plate Collodion: orthochromatic blue/UV-only sensitivity (red renders dark!).
		const float orthoE = 0.03f * eRgb.x + 0.22f * eRgb.y + 0.75f * eRgb.z;
		const float dPlate = hdCurveDensity( orthoE, 1.60f * contrast, toeSoft, shoulderComp, dMax );
		const float plateVal = exSaturate( dPlate / exMax( dMax, 0.5f ) );
		const float collodionNoise =
			( grainAmt > 0.0f ) ? ( exGaussianHash( gx, gy, gSeed ^ 0x1b873593u ) * grainAmt * 0.06f ) : 0.0f;
		const float vPlate = exSaturate( plateVal + collodionNoise );
		// Silver-sepia ambrotype/tintype plate toning.
		const ExoticF3 shadowTone = makeF3( 0.045f, 0.040f, 0.035f );
		const ExoticF3 highTone =
			exMix3( makeF3( 0.94f, 0.94f, 0.94f ), makeF3( 0.93f, 0.89f, 0.81f ), paperTone );
		rendered = exClamp3( exMix3( shadowTone, highTone, vPlate ), 0.0f, 1.0f );
		diagDensity = dPlate;
		diagGrain = collodionNoise;
	}

	const ExoticF3 finalRgb = exMix3( src, rendered, blend01 );
	out.rgbAndDensity = makeF4( finalRgb.x, finalRgb.y, finalRgb.z, diagDensity );
	out.diagnostics = makeF4( diagGrain, diagNir, diagCyan, 1.0f );
	return out;
}

// ----------------------------------------------------------------------------
// 4. Machado et al. (2009) CVD Simulation & Perceptual Daltonization
// ----------------------------------------------------------------------------

namespace cvd_detail {

using namespace exotic_detail;

struct CvdMat3 {
	ExoticF3 r0;
	ExoticF3 r1;
	ExoticF3 r2;
};

inline ExoticF3 mulMat3( CvdMat3 m, ExoticF3 v ) {
	return makeF3( exDot3( m.r0, v ), exDot3( m.r1, v ), exDot3( m.r2, v ) );
}

inline CvdMat3 mixMat3( CvdMat3 a, CvdMat3 b, float t ) {
	return CvdMat3{ exMix3( a.r0, b.r0, t ), exMix3( a.r1, b.r1, t ), exMix3( a.r2, b.r2, t ) };
}

// Exact Machado, Oliveira & Fernandes (IEEE TVCG 2009) linear-sRGB simulation matrices
// at severity 0.0 (identity), 0.5 (anomalous trichromacy), and 1.0 (full dichromacy).
// Every row sums to 1.000000, preserving achromatic white & gray exactly across [0, 1].
inline CvdMat3 machadoMatrix( uint32_t deficiencyType, float severity01 ) {
	const CvdMat3 id{ makeF3( 1.0f, 0.0f, 0.0f ), makeF3( 0.0f, 1.0f, 0.0f ), makeF3( 0.0f, 0.0f, 1.0f ) };
	const float s = exSaturate( severity01 );
	if ( s <= 0.0f || deficiencyType == kCvdNone ) {
		return id;
	}

	if ( deficiencyType == kCvdAchromatopsia ) {
		const CvdMat3 ach{ makeF3( 0.2126f, 0.7152f, 0.0722f ), makeF3( 0.2126f, 0.7152f, 0.0722f ),
						   makeF3( 0.2126f, 0.7152f, 0.0722f ) };
		return mixMat3( id, ach, s );
	}

	CvdMat3 mid = id;
	CvdMat3 full = id;
	if ( deficiencyType == kCvdProtanopia ) {
		mid = CvdMat3{ makeF3( 0.458064f, 0.679578f, -0.137642f ), makeF3( 0.092785f, 0.846313f, 0.060902f ),
					   makeF3( -0.007494f, -0.016807f, 1.024301f ) };
		full = CvdMat3{ makeF3( 0.152286f, 1.052583f, -0.204868f ), makeF3( 0.114503f, 0.786281f, 0.099216f ),
						makeF3( -0.003882f, -0.048116f, 1.051998f ) };
	} else if ( deficiencyType == kCvdDeuteranopia ) {
		mid = CvdMat3{ makeF3( 0.547494f, 0.607765f, -0.155259f ), makeF3( 0.181692f, 0.781742f, 0.036566f ),
					   makeF3( -0.010410f, 0.027275f, 0.983136f ) };
		full = CvdMat3{ makeF3( 0.367322f, 0.860646f, -0.227968f ), makeF3( 0.280085f, 0.672501f, 0.047413f ),
						makeF3( -0.011820f, 0.042940f, 0.968881f ) };
	} else if ( deficiencyType == kCvdTritanopia ) {
		mid = CvdMat3{ makeF3( 1.017277f, 0.027029f, -0.044306f ), makeF3( -0.006113f, 0.958479f, 0.047634f ),
					   makeF3( 0.006379f, 0.248708f, 0.744913f ) };
		full = CvdMat3{ makeF3( 1.255528f, -0.076749f, -0.178779f ), makeF3( -0.078411f, 0.930809f, 0.147602f ),
						makeF3( 0.004733f, 0.691367f, 0.303900f ) };
	}

	if ( s <= 0.5f ) {
		return mixMat3( id, mid, s * 2.0f );
	}
	return mixMat3( mid, full, ( s - 0.5f ) * 2.0f );
}

} // namespace cvd_detail

inline ExoticF3 simulateCvdMachado( ExoticF3 linearRgb, uint32_t deficiencyType, float severity01,
									float clampMax ) {
	using namespace exotic_detail;
	using namespace cvd_detail;
	const CvdMat3 m = machadoMatrix( deficiencyType, severity01 );
	const ExoticF3 sim = mulMat3( m, linearRgb );
	return exClamp3( sim, 0.0f, exMax( clampMax, 1.0f ) );
}

inline CvdSampleOutput evaluateCvdAccessibility( CvdAccessibilityParams p, ExoticF3 linearRgb ) {
	using namespace exotic_detail;

	const float hi = exMax( p.gamutClampMax, 1.0f );
	const ExoticF3 src = exClamp3( linearRgb, 0.0f, hi );
	const float srcLuma = exLumaRec709( src );

	CvdSampleOutput out{};
	out.rgbAndLuma = makeF4( src.x, src.y, src.z, srcLuma );
	out.simulatedRgbAndError = makeF4( src.x, src.y, src.z, 0.0f );

	if ( p.mode == kCvdModeDisabled || p.deficiencyType == kCvdNone || p.severity01 <= 0.0f ) {
		return out;
	}

	const float sev = exSaturate( p.severity01 );
	const ExoticF3 simSrc = simulateCvdMachado( src, p.deficiencyType, sev, hi );

	if ( p.mode == kCvdModeSimulate ) {
		const ExoticF3 d = exSub3( simSrc, src );
		out.rgbAndLuma = makeF4( simSrc.x, simSrc.y, simSrc.z, exLumaRec709( simSrc ) );
		out.simulatedRgbAndError = makeF4( simSrc.x, simSrc.y, simSrc.z, exSqrt( exDot3( d, d ) ) );
		return out;
	}

	// Perceptual Daltonization: project lost chromatic error e = src - simSrc into orthogonal
	// channels that remain clearly discernible to the target deficiency, preserving neutral grays (e == 0).
	const float strength = exSaturate( p.daltonizationStrength01 );
	const ExoticF3 err = exSub3( src, simSrc );
	ExoticF3 shift = makeF3( 0.0f, 0.0f, 0.0f );

	if ( p.deficiencyType == kCvdProtanopia || p.deficiencyType == kCvdDeuteranopia ) {
		const float rgErr = err.x - err.y;
		shift = makeF3( 0.15f * err.x, -0.25f * rgErr + 0.20f * err.y, 0.85f * rgErr + 0.35f * err.z );
	} else if ( p.deficiencyType == kCvdTritanopia ) {
		const float byErr = err.z - 0.5f * ( err.x + err.y );
		shift = makeF3( 0.75f * byErr + 0.25f * err.x, -0.45f * byErr + 0.20f * err.y, 0.15f * err.z );
	} else if ( p.deficiencyType == kCvdAchromatopsia ) {
		// Map iso-luminant chroma differences into luminance separation.
		const float dY = 0.45f * err.x - 0.35f * err.z;
		shift = makeF3( dY, dY, dY );
	}

	ExoticF3 daltonized = exClamp3( exAdd3( src, exScale3( shift, strength ) ), 0.0f, hi );
	if ( p.preserveLuminance != 0u && p.deficiencyType != kCvdAchromatopsia ) {
		const float newLuma = exLumaRec709( daltonized );
		if ( newLuma > 1e-4f && srcLuma > 1e-4f ) {
			const float scale = exClamp( srcLuma / newLuma, 0.65f, 1.45f );
			daltonized = exClamp3( exScale3( daltonized, scale ), 0.0f, hi );
		}
	}

	const ExoticF3 simAfter = simulateCvdMachado( daltonized, p.deficiencyType, sev, hi );
	const ExoticF3 finalRgb = ( p.mode == kCvdModeDaltonizeAndSimulate ) ? simAfter : daltonized;
	const ExoticF3 delta = exSub3( simAfter, simSrc );

	out.rgbAndLuma = makeF4( finalRgb.x, finalRgb.y, finalRgb.z, exLumaRec709( finalRgb ) );
	out.simulatedRgbAndError = makeF4( simAfter.x, simAfter.y, simAfter.z, exSqrt( exDot3( delta, delta ) ) );
	return out;
}

} // namespace exotic
} // namespace materials
} // namespace engine

#undef ORRA_EXOTIC_CONST
#undef ORRA_EXOTIC_THREAD

#endif // ORRA_ENGINE_MATERIALS_EXOTIC_AND_SPECIALTY_COLOR_H
