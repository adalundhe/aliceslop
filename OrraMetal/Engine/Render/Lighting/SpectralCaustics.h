#pragma once
#ifndef ORRA_RENDER_LIGHTING_SPECTRAL_CAUSTICS_H
#define ORRA_RENDER_LIGHTING_SPECTRAL_CAUSTICS_H

// ============================================================================
// Hero-Wavelength Spectral Transport (Wilkie et al. 2014),
// Physical Thin-Film Airy Wave Optics (Belcour & Barla SIGGRAPH 2017), and
// Real-Time Flux-Conserving GPU Refractive Caustic Splatting
//
// Physics & Optical Constants:
//  - Visible spectrum [380 nm, 780 nm] (400 nm span, 4 hero wavelengths)
//  - Wyman, Sloan & Shirley (JCGT 2013) analytic CIE 1931 2-deg CMFs
//    normalized for exact equal-energy white conservation -> Linear sRGB / ACEScg
//  - Published Sellmeier dispersion equations for:
//      Water (Daimon & Masumura 2007, n_d = 1.333)
//      Crown Glass N-BK7 (Schott, n_d = 1.517 ~ 1.52)
//      Flint/Crystal Glass SF2 (Schott, n_d = 1.648 ~ 1.65)
//      Diamond Type IIa (Peter / Zaitsev, n_d = 2.417 ~ 2.42)
//  - Exact complex-amplitude Airy multi-bounce interference (s & p polarizations)
//    for dielectrics and complex conductors (n_3 + i k_3) + Belcour Fourier RGB
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace lighting {

#ifdef __METAL_VERSION__
using SpecF2 = float2;
using SpecF3 = float3;
using SpecF4 = float4;
using SpecU4 = uint4;
#define ORRA_SPEC_CONST constant
#define ORRA_SPEC_THREAD thread
#else
using SpecF2 = simd_float2;
using SpecF3 = simd_float3;
using SpecF4 = simd_float4;
using SpecU4 = simd_uint4;
#define ORRA_SPEC_CONST inline constexpr
#define ORRA_SPEC_THREAD
#endif

ORRA_SPEC_CONST float kSpecPi = 3.14159265358979323846f;
ORRA_SPEC_CONST float kSpecTwoPi = 6.28318530717958647692f;
ORRA_SPEC_CONST float kSpecLambdaMinNm = 380.0f;
ORRA_SPEC_CONST float kSpecLambdaMaxNm = 780.0f;
ORRA_SPEC_CONST float kSpecLambdaSpanNm = 400.0f;

// Exact continuous integrals of Wyman-Sloan-Shirley CIE 1931 CMFs over [380, 780] nm.
// Dividing raw CMF integrals by these constants maps flat S(lambda)=1 to exact XYZ = (1, 1, 1).
ORRA_SPEC_CONST float kSpecCieIntX = 106.713669f;
ORRA_SPEC_CONST float kSpecCieIntY = 106.943789f;
ORRA_SPEC_CONST float kSpecCieIntZ = 106.806304f;

enum OpticalMediumId : uint32_t {
	kOpticalMediumWater = 0u,		  // n_d = 1.333
	kOpticalMediumCrownGlass = 1u,	  // N-BK7, n_d = 1.517 (~1.52)
	kOpticalMediumFlintGlass = 2u,	  // SF2 crystal/flint, n_d = 1.648 (~1.65)
	kOpticalMediumDiamond = 3u,		  // Diamond, n_d = 2.417 (~2.42)
	kOpticalMediumLiquidSpecies = 4u, // Per-species Cauchy dispersion + Beer-Lambert (LiquidSpeciesGpu)
};

enum SpectralColorSpace : uint32_t {
	kSpectralColorSpaceLinearSrgb = 0u, // Rec.709 / sRGB linear (white-balanced to S(lambda)=1 -> (1,1,1))
	kSpectralColorSpaceAcesCg = 1u,		// ACEScg AP1 linear (white-balanced to S(lambda)=1 -> (1,1,1))
	kSpectralColorSpaceXyz = 2u,		// Raw equal-energy CIE 1931 XYZ
};

enum CausticFlags : uint32_t {
	kCausticFlagNone = 0u,
	kCausticFlagFresnel = 1u << 0,
	kCausticFlagDispersion = 1u << 1,
	kCausticFlagAnalyticLens = 1u << 2,
	kCausticFlagLiquidSpecies = 1u << 3,
	kCausticFlagUniformSingleSlab = 1u << 4,
};

// Uniform buffer for GPU refractive spectral caustic photon splatting & resolve.
struct CausticUniforms {
	SpecU4 gridDims;		 // x = heightfieldDim, y = photonGridDim, z = receiverW, w = receiverH
	SpecU4 opticalMeta;		 // x = OpticalMediumId, y = SpectralColorSpace, z = CausticFlags, w = frameIndex
	SpecF4 surfaceGeometry;	 // x = surfaceSpanCm, y = receiverSpanCm, z = surfaceHeightCm, w = receiverHeightCm
	SpecF4 lightDirFlux;	 // xyz = unit incoming light travel dir (downward, z < 0), w = incidentIrradiance
	SpecF4 lensAndScaleMeta; // x = lensRadiusCm, y = lensCurvatureInvCm, z = fixedPointScale, w = heightScaleCm
	SpecU4 liquidSpeciesMeta; // x = speciesCount (default 14u), y = full 32-bit uniformSpeciesId, zw = reserved
	SpecF4 singleSlabParams;  // x = slabDepthCm, y = liquidAgeSec, zw = reserved
};
static_assert( sizeof( CausticUniforms ) == 112, "CausticUniforms layout mismatch" );

// Per-sample query for GPU batch evaluation of physical thin-film Airy iridescence.
struct ThinFilmQuery {
	SpecF4 cosThetaFilmMeta; // x = cosTheta1 [0..1], y = filmThicknessNm, z = n1 (ambient), w = n2 (film)
	SpecF4 baseConductor; // x = n3 (base real IOR), y = k3 (base extinction, 0=dielectric), z = colorSpace, w =
						  // mode (0=exact spectral Airy, 1=Belcour Fourier RGB)
};
static_assert( sizeof( ThinFilmQuery ) == 32, "ThinFilmQuery layout mismatch" );

struct ThinFilmResult {
	SpecF4 reflectanceRgbPeak; // rgb = linear reflectance R(cosTheta, d), w = optical path difference OPD (nm)
};
static_assert( sizeof( ThinFilmResult ) == 16, "ThinFilmResult layout mismatch" );

// ============================================================================
// Portable Math Helpers (CPU / Metal Parity)
// ============================================================================
inline float specClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float specExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float specSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float specCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float specSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

// ============================================================================
// 4-Channel Hero-Wavelength Spectral Transport & CIE 1931 Integration
// ============================================================================
inline SpecF4 specHeroWavelengthsNm( float heroLambdaNm ) {
	const float base = heroLambdaNm - kSpecLambdaMinNm;
	float w0 = base;
	while ( w0 < 0.0f ) {
		w0 += kSpecLambdaSpanNm;
	}
	while ( w0 >= kSpecLambdaSpanNm ) {
		w0 -= kSpecLambdaSpanNm;
	}
	const float w1 = ( w0 + 100.0f >= kSpecLambdaSpanNm ) ? ( w0 - 300.0f ) : ( w0 + 100.0f );
	const float w2 = ( w0 + 200.0f >= kSpecLambdaSpanNm ) ? ( w0 - 200.0f ) : ( w0 + 200.0f );
	const float w3 = ( w0 + 300.0f >= kSpecLambdaSpanNm ) ? ( w0 - 100.0f ) : ( w0 + 300.0f );
	return SpecF4{ kSpecLambdaMinNm + w0, kSpecLambdaMinNm + w1, kSpecLambdaMinNm + w2, kSpecLambdaMinNm + w3 };
}

// Non-negative normalized CIE 1931 2-deg color matching sensitivity at lambda (nm).
// Integrating over [380, 780] nm yields exact (1.0, 1.0, 1.0) for flat spectrum S(lambda) = 1.
inline SpecF3 specCie1931NormalizedXyz( float lambdaNm ) {
	if ( lambdaNm < kSpecLambdaMinNm || lambdaNm > kSpecLambdaMaxNm ) {
		return SpecF3{ 0.0f, 0.0f, 0.0f };
	}
	const float tx1 = ( lambdaNm - 442.0f ) * ( ( lambdaNm < 442.0f ) ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( ( lambdaNm < 599.8f ) ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( ( lambdaNm < 501.1f ) ? 0.0490f : 0.0382f );
	const float xRaw = 0.362f * specExp( -0.5f * tx1 * tx1 ) + 1.056f * specExp( -0.5f * tx2 * tx2 ) -
					   0.065f * specExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( ( lambdaNm < 568.8f ) ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( ( lambdaNm < 530.9f ) ? 0.0613f : 0.0322f );
	const float yRaw = 0.821f * specExp( -0.5f * ty1 * ty1 ) + 0.286f * specExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( ( lambdaNm < 437.0f ) ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( ( lambdaNm < 459.0f ) ? 0.0385f : 0.0725f );
	const float zRaw = 1.217f * specExp( -0.5f * tz1 * tz1 ) + 0.681f * specExp( -0.5f * tz2 * tz2 );

	return SpecF3{ ( xRaw > 0.0f ? xRaw : 0.0f ) / kSpecCieIntX, ( yRaw > 0.0f ? yRaw : 0.0f ) / kSpecCieIntY,
				   ( zRaw > 0.0f ? zRaw : 0.0f ) / kSpecCieIntZ };
}

// Equal-energy CIE XYZ -> Linear sRGB / ACEScg (preserving exact white (1,1,1) -> (1,1,1)).
inline SpecF3 specXyzToColorSpace( SpecF3 xyzE, uint32_t colorSpace ) {
	if ( colorSpace == kSpectralColorSpaceXyz ) {
		return xyzE;
	}
	if ( colorSpace == kSpectralColorSpaceAcesCg ) {
		// Adapt equal-energy white (1,1,1) to ACES D60 white (0.952646, 1.0, 1.008825) then AP1 matrix
		const float x = xyzE.x * 0.9526460746f;
		const float y = xyzE.y;
		const float z = xyzE.z * 1.0088251844f;
		return SpecF3{ 1.6410233797f * x - 0.3248032942f * y - 0.2364246952f * z,
					   -0.6636628587f * x + 1.6153315917f * y + 0.0167563477f * z,
					   0.0117218943f * x - 0.0082844420f * y + 0.9883948585f * z };
	}
	// Linear sRGB (Rec.709 D65 white-balanced: xyzE=(1,1,1) -> (1,1,1) exactly!)
	const float x = xyzE.x * 0.9504559271f;
	const float y = xyzE.y;
	const float z = xyzE.z * 1.0890577508f;
	return SpecF3{ 3.2409699419f * x - 1.5373831776f * y - 0.4986107603f * z,
				   -0.9692436363f * x + 1.8759675015f * y + 0.0415550574f * z,
				   0.0556300797f * x - 0.2039769589f * y + 1.0569715142f * z };
}

// ============================================================================
// Published Sellmeier Dispersion Equations n(lambda) for 4 Optical Media
// ============================================================================
inline float specRefractiveIndex( float lambdaNm, uint32_t mediumId ) {
	const float lUm = specClamp( lambdaNm, 300.0f, 1200.0f ) * 0.001f;
	const float l2 = lUm * lUm;

	if ( mediumId == kOpticalMediumWater ) {
		// Daimon & Masumura (2007) 20 C distilled water Sellmeier dispersion (n_d = 1.3330)
		const float n2m1 = ( 0.5684027565f * l2 ) / ( l2 - 0.005101829712f ) +
						   ( 0.1726177391f * l2 ) / ( l2 - 0.01821153936f ) +
						   ( 0.02086189578f * l2 ) / ( l2 - 0.02620722293f ) +
						   ( 0.1130748688f * l2 ) / ( l2 - 10.69792721f );
		return specSqrt( 1.0f + n2m1 );
	}
	if ( mediumId == kOpticalMediumCrownGlass ) {
		// Schott N-BK7 borosilicate crown glass (n_d = 1.5168 ~ 1.52)
		const float n2m1 = ( 1.03961212f * l2 ) / ( l2 - 0.00600069867f ) +
						   ( 0.231792344f * l2 ) / ( l2 - 0.0200179144f ) +
						   ( 1.01046945f * l2 ) / ( l2 - 103.560653f );
		return specSqrt( 1.0f + n2m1 );
	}
	if ( mediumId == kOpticalMediumFlintGlass ) {
		// Schott SF2 lead flint / crystal glass (n_d = 1.6477 ~ 1.65, strong chromatic dispersion!)
		const float n2m1 = ( 1.40301821f * l2 ) / ( l2 - 0.0105795466f ) +
						   ( 0.231767504f * l2 ) / ( l2 - 0.0493226978f ) +
						   ( 0.939056586f * l2 ) / ( l2 - 112.405955f );
		return specSqrt( 1.0f + n2m1 );
	}
	// Natural Diamond Type IIa (Peter 1923 / Zaitsev, n_d = 2.4173 ~ 2.42)
	const float n2m1 = ( 0.3306f * l2 ) / ( l2 - 0.030625f ) + ( 4.3356f * l2 ) / ( l2 - 0.011236f );
	return specSqrt( 1.0f + n2m1 );
}

// Exact unpolarized dielectric Fresnel reflectance delegated to unified Engine/Color/SpectralOptics.h.
inline float specDielectricFresnel( float cosThetaI, float n1, float n2 ) {
	return engine::color::optics::fresnelDielectricScalar( cosThetaI, n1, n2 );
}

// ============================================================================
// Unified Thin-Film Airy & Belcour-Barla Delegation (Engine/Color/SpectralOptics.h)
// ============================================================================
inline float specThinFilmAirySpectral( float lambdaNm, float cosTheta1, float dNm, float n1, float n2, float n3,
									   float k3 ) {
	return engine::color::optics::evalAiryReflectanceWavelength( lambdaNm, cosTheta1, dNm, n1, n2, n3, k3 );
}

inline SpecF3 specThinFilmExactSpectralRgb( float cosTheta1, float dNm, float n1, float n2, float n3, float k3,
											uint32_t colorSpace ) {
	if ( colorSpace == kSpectralColorSpaceLinearSrgb ) {
		return engine::color::optics::evalAiryThinFilmRgb( cosTheta1, dNm, n1, n2, n3, k3 );
	}
	const float dLambda = kSpecLambdaSpanNm * ( 1.0f / 16.0f );
	SpecF3 xyz{ 0.0f, 0.0f, 0.0f };
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float lam = kSpecLambdaMinNm + ( float( i ) + 0.5f ) * dLambda;
		const float R =
			engine::color::optics::evalAiryReflectanceWavelength( lam, cosTheta1, dNm, n1, n2, n3, k3 );
		const SpecF3 cmf = specCie1931NormalizedXyz( lam );
		xyz.x += R * cmf.x * dLambda;
		xyz.y += R * cmf.y * dLambda;
		xyz.z += R * cmf.z * dLambda;
	}
	return specXyzToColorSpace( xyz, colorSpace );
}

inline SpecF3 specThinFilmBelcourFourierRgb( float cosTheta1, float dNm, float n1, float n2, float n3, float k3,
											 uint32_t colorSpace ) {
	if ( colorSpace != kSpectralColorSpaceLinearSrgb || n1 > 1.001f || dNm <= 1.e-3f ) {
		return specThinFilmExactSpectralRgb( cosTheta1, dNm, n1, n2, n3, k3, colorSpace );
	}
	const engine::color::optics::optics_detail::ComplexF substrate{ n3, k3 };
	return engine::color::optics::evalBelcourBarlaOnSubstrate( cosTheta1, dNm, n2, substrate, substrate,
															   substrate );
}

// ============================================================================
// Per-Species Cauchy Dispersion & Beer-Lambert Spectral Caustic Attenuation
// ============================================================================
inline float specLiquidSpeciesSigmaAtWavelength( float lambdaNm, SpecF3 sigmaRgbM, float turbidityScatterM ) {
	const float sR = ( sigmaRgbM.x > 0.0f ) ? sigmaRgbM.x : 0.0f;
	const float sG = ( sigmaRgbM.y > 0.0f ) ? sigmaRgbM.y : 0.0f;
	const float sB = ( sigmaRgbM.z > 0.0f ) ? sigmaRgbM.z : 0.0f;
	const float turb = ( turbidityScatterM > 0.0f ) ? turbidityScatterM : 0.0f;
	float sigmaA = sR;
	if ( lambdaNm <= 450.0f ) {
		sigmaA = sB;
	} else if ( lambdaNm < 540.0f ) {
		const float t = ( lambdaNm - 450.0f ) * ( 1.0f / 90.0f );
		sigmaA = sB + ( sG - sB ) * t;
	} else if ( lambdaNm < 630.0f ) {
		const float t = ( lambdaNm - 540.0f ) * ( 1.0f / 90.0f );
		sigmaA = sG + ( sR - sG ) * t;
	}
	return sigmaA + turb;
}

inline float specLiquidSpeciesIor( float lambdaNm,
								   ORRA_SPEC_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
								   float ageSec, float tempC, float rh01, bool useDispersion ) {
	const engine::physics::thermo::SpeciesAgeOptics ageOpt =
		engine::physics::thermo::evalSpeciesAgeOptics( sp, ageSec, tempC, rh01, 1.0f );
	const float nD = ( ageOpt.effectiveIor > 1.0f ) ? ageOpt.effectiveIor : 1.0f;
	return useDispersion ? engine::color::optics::evalCauchyIor( lambdaNm, nD, sp.abbeNumber ) : nD;
}

inline float
specLiquidSpeciesTransmittanceWavelength( float lambdaNm,
										  ORRA_SPEC_THREAD const engine::physics::thermo::LiquidSpeciesGpu& sp,
										  float pathLengthM, float ageSec, float tempC, float rh01 ) {
	const float d = ( pathLengthM > 0.0f ) ? pathLengthM : 0.0f;
	if ( d <= 0.0f ) {
		return 1.0f;
	}
	const engine::physics::thermo::SpeciesAgeOptics ageOpt =
		engine::physics::thermo::evalSpeciesAgeOptics( sp, ageSec, tempC, rh01, 1.0f );
	const float sigmaLam =
		specLiquidSpeciesSigmaAtWavelength( lambdaNm, ageOpt.sigmaAMPerM, sp.turbidityScatterM );
	return specExp( -specClamp( sigmaLam * d, 0.0f, 80.0f ) );
}

#undef ORRA_SPEC_CONST
#undef ORRA_SPEC_THREAD

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_SPECTRAL_CAUSTICS_H
