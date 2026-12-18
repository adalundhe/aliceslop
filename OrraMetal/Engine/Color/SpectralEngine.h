#pragma once
#ifndef ORRA_ENGINE_COLOR_SPECTRAL_ENGINE_H
#define ORRA_ENGINE_COLOR_SPECTRAL_ENGINE_H

// ============================================================================
// OrraMetal Engine-Wide Spectral Uplifting, Real Physical Illuminant SPDs,
// Multi-Bounce Spectral Transport & Stokes-Shift Fluorescence
//
// Shared CPU (C++20 / ARM64 NEON) & Apple Silicon Metal GPU Header:
//   - Jakob & Hanika (Eurographics 2019) Sigmoid Polynomial Spectral Uplifting:
//       SpectrumCoeffs (compact 12 bytes: c0, c1, c2) evaluating physically
//       bounded reflectance R(lambda) = S(c0 * u^2 + c1 * u + c2) in (0, 1)
//       across [380, 780] nm for Rec.709, Display P3, Rec.2020, and ACEScg!
//   - Real Physical Illuminant SPDs (81-bin 5 nm + 32-bin quadrature tables,
//     strictly < 4 KiB total!):
//       CIE_D65, CIE_D50, CIE_A (2856 K), CIE_F11 (tri-band fluorescent),
//       SodiumVapor_LPS_HPS (589 nm Na-D doublet), GasMantle_Welsbach
//       (ThO2/CeO2 rare-earth emission), MercuryArc, WhiteLED_Phosphor,
//       CandleFlame, plus analytic PlanckBlackbody(kelvin)!
//   - Multi-bounce spectral reflectance R(lambda)^k & energy-conserving
//     Stokes-shift fluorescent bispectral re-emission (380-420 nm -> 450-550 nm)
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_MANAGEMENT_H
#include "ColorManagement.h"
#endif

#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif

namespace engine {
namespace color {

// Re-export unified physical optics primitives from SpectralOptics.h (single source of truth).
using optics::evalAiryReflectanceWavelength;
using optics::evalAiryThinFilmRgb;
using optics::evalBeerLambertTransmittance;
using optics::evalBelcourBarlaThinFilmRgb;
using optics::evalCauchyIor;
using optics::evalHemoglobinAging;
using optics::evalHemoglobinSigmaRgb;
using optics::evalLeknerDorfExternalReflection;
using optics::evalLeknerDorfInternalReflection;
using optics::evalLeknerDorfWetAlbedo;
using optics::evalPorousStainAlbedo;
using optics::evalSellmeierIor;
using optics::evalTwoWayFilmTransmittance;
using optics::fresnelDielectricScalar;
using optics::HemoglobinFractions;
using optics::kubelkaMunkFromAlbedo;
using optics::kubelkaMunkReflectance;
using optics::OpticsF2;
using optics::OpticsF3;
using optics::OpticsF4;

#ifdef __METAL_VERSION__
#define ORRA_SPEC_COLOR_CONST constant
#else
#define ORRA_SPEC_COLOR_CONST inline constexpr
#endif

ORRA_SPEC_COLOR_CONST float kSpectralMinNm = 380.0f;
ORRA_SPEC_COLOR_CONST float kSpectralMaxNm = 780.0f;
ORRA_SPEC_COLOR_CONST float kSpectralSpanNm = 400.0f;
ORRA_SPEC_COLOR_CONST float kSpectralMidNm = 580.0f;
ORRA_SPEC_COLOR_CONST float kSpectralHalfSpanNm = 200.0f;
ORRA_SPEC_COLOR_CONST uint32_t kSpectralBins81 = 81u;
ORRA_SPEC_COLOR_CONST uint32_t kSpectralBins32 = 32u;

enum IlluminantId : uint32_t {
	kIlluminantCieD65 = 0u,
	kIlluminantCieD50 = 1u,
	kIlluminantCieA = 2u,			   // Tungsten incandescent 2856 K
	kIlluminantCieF11 = 3u,			   // Tri-band fluorescent TL84
	kIlluminantSodiumVaporLpsHps = 4u, // Sodium vapor 589 nm Na-D doublet
	kIlluminantGasMantleWelsbach = 5u, // Welsbach ThO2/CeO2 rare-earth gas mantle
	kIlluminantMercuryArc = 6u,		   // Hg discharge lines (405/436/546/578 nm)
	kIlluminantWhiteLedPhosphor = 7u,  // 450 nm blue pump + 565 nm YAG:Ce phosphor
	kIlluminantCandleFlame = 8u,	   // 1900 K soot blackbody + 516 nm C2 Swan band
	kIlluminantPlanckBlackbody = 9u,   // Analytic Planck radiation law B(lambda, T)
	kTabulatedIlluminantCount = 9u,
	kIlluminantCount = 10u,
};

// Jakob & Hanika (Eurographics 2019) compact 12-byte spectral reflectance coefficients!
// Represents smooth physically bounded reflectance R(lambda) = S(c0 * u^2 + c1 * u + c2)
// where u = (lambda - 580 nm) / 200 nm in [-1, 1] across [380, 780] nm.
struct SpectrumCoeffs {
	float c0;
	float c1;
	float c2;
};
static_assert( sizeof( SpectrumCoeffs ) == 12, "SpectrumCoeffs must be exactly 12 bytes" );

// Compact 32-byte fluorescent material: base sigmoid reflectance + Stokes-shift bispectral band.
struct FluorescentMaterial {
	SpectrumCoeffs baseReflectance; // 12 B
	float quantumYield;				// 4 B: eta in [0, 1] (photon conversion yield)
	float exCenterNm;				// 4 B: UV/violet excitation peak (e.g. 395 nm)
	float exSigmaNm;				// 4 B: excitation Gaussian width (e.g. 14 nm)
	float emCenterNm;				// 4 B: visible Stokes-shifted emission peak (e.g. 485 nm)
	float emSigmaNm;				// 4 B: emission Gaussian width (e.g. 22 nm)
};
static_assert( sizeof( FluorescentMaterial ) == 32, "FluorescentMaterial must be 32 bytes" );

// Compact physical illuminant SPD library: BOTH 81-bin (5 nm) and 32-bin quadrature tables
// for all 9 tabulated illuminants in 2,112 bytes (< 2.1 KiB, strictly < 4 KiB!).
struct IlluminantSpdTables {
	uint16_t spd81[kTabulatedIlluminantCount][kSpectralBins81]; // 1,458 B
	uint16_t spd32[kTabulatedIlluminantCount][kSpectralBins32]; // 576 B
	uint16_t padAlign[3];										// 6 B -> 2,040 B
	float peakScale81[kTabulatedIlluminantCount];				// 36 B -> 2,076 B
	float peakScale32[kTabulatedIlluminantCount];				// 36 B -> 2,112 B
};
static_assert( sizeof( IlluminantSpdTables ) == 2112u, "IlluminantSpdTables layout check" );
static_assert( sizeof( IlluminantSpdTables ) < 4096u, "IlluminantSpdTables MUST stay strictly < 4 KiB" );

// Precomputed 32-bin D65 integration weights for fast GPU & CPU Jakob-Hanika Gauss-Newton uplift.
struct SpectralUpliftUniforms {
	ColorU4 meta;		  // x = count, y = seedLutDim, z = polishIters, w = colorSpace
	ColorF4 solverParams; // x = maxCoeffMag, y = tolerance, z = bounceCount, w = blackbodyKelvin
	ColorU4 relightMeta;  // x = illuminantId, y = dstColorSpace, z = catMethod, w = enableFluorescence
	ColorF4 uvExcitation; // x = useMonoUv (0/1), y = monoLambdaNm, z = monoPower, w = unused
	ColorF4 d65Weights32[kSpectralBins32]; // xyz = M_{xyz->rgb_target} * (I_D65(lam_i) * CMF(lam_i)), w = u_i
	ColorF4 cmf32[kSpectralBins32];		   // xyz = CIE 1931 2-deg CMF(lam_i) * scale, w = lam_i (nm)
};

// GPU relighting query for batch verification (reflectance + bounce + optional fluorescence).
struct SpectralRelightQuery {
	FluorescentMaterial mat; // 32 B
	ColorU4 flags;			 // x = illuminantId, y = bounceCount, z = dstSpace, w = enableFluorescence
	ColorF4 extra;			 // x = blackbodyKelvin, y = useMonoUv, z = monoLambdaNm, w = monoPower
};
static_assert( sizeof( SpectralRelightQuery ) == 64, "SpectralRelightQuery layout mismatch" );

// ============================================================================
// CIE 1931 2-deg Color Matching Functions (delegated to SpectralOptics.h)
// ============================================================================
inline ColorF3 spectralCie1931Cmf( float lambdaNm ) {
	const OpticsF3 c = optics::optics_detail::cie1931Cmf( lambdaNm );
	return makeColorF3( c.x, c.y, c.z );
}

// ============================================================================
// Unified Spectral Optics Batch ABI (delegates 100% to SpectralOptics.h)
// ============================================================================
struct SpectralOpticsBatchQuery {
	ColorF4 dryAlbedoPorosity; // xyz = dry linear albedo [0..1], w = porosity [0..1]
	ColorF4 stainKConc;		   // xyz = Kubelka-Munk K RGB, w = stain concentration [>= 0]
	ColorF4 stainSWetness;	   // xyz = Kubelka-Munk S RGB, w = pore liquid saturation [0..1]
	ColorF4 sigmaAPathM;	   // xyz = Beer-Lambert sigma_a [1/m], w = film thickness (m)
	ColorF4 thinFilmGeom;	   // x = cosTheta0, y = thinFilmNm, z = nFilm, w = nSub
	ColorF4 subExtAndSolidIor; // x = kSub, y = substrateSolidIor, z = nAmbient, w = cosThetaOut
};
static_assert( sizeof( SpectralOpticsBatchQuery ) == 96u, "SpectralOpticsBatchQuery must be 96 bytes" );

struct SpectralOpticsBatchResult {
	ColorF4 airyRgbAndRe;		  // xyz = Airy thin-film RGB, w = Lekner-Dorf external R_e(nFilm)
	ColorF4 wetAlbedoAndRi;		  // xyz = Lekner-Dorf wet albedo, w = Lekner-Dorf internal TIR R_i(nFilm)
	ColorF4 stainedAlbedoAndKmR;  // xyz = Kubelka-Munk porous stain albedo, w = pure stain R_inf.x
	ColorF4 twoWayTransAndDirect; // xyz = Snell two-way Beer-Lambert T, w = direct normal Beer-Lambert T.x
};
static_assert( sizeof( SpectralOpticsBatchResult ) == 64u, "SpectralOpticsBatchResult must be 64 bytes" );

inline SpectralOpticsBatchResult evalSpectralOpticsQuery( SpectralOpticsBatchQuery q ) {
	const OpticsF3 dry{ q.dryAlbedoPorosity.x, q.dryAlbedoPorosity.y, q.dryAlbedoPorosity.z };
	const float porosity = q.dryAlbedoPorosity.w;
	const OpticsF3 stainK{ q.stainKConc.x, q.stainKConc.y, q.stainKConc.z };
	const float stainConc = q.stainKConc.w;
	const OpticsF3 stainS{ q.stainSWetness.x, q.stainSWetness.y, q.stainSWetness.z };
	const float poreSat = q.stainSWetness.w;
	const OpticsF3 sigmaA{ q.sigmaAPathM.x, q.sigmaAPathM.y, q.sigmaAPathM.z };
	const float filmThickM = q.sigmaAPathM.w;

	const float cosTheta0 = q.thinFilmGeom.x;
	const float thinFilmNm = q.thinFilmGeom.y;
	const float nFilm = q.thinFilmGeom.z;
	const float nSub = q.thinFilmGeom.w;
	const float kSub = q.subExtAndSolidIor.x;
	const float solidIor = q.subExtAndSolidIor.y > 1.01f ? q.subExtAndSolidIor.y : 1.52f;
	const float n0 = q.subExtAndSolidIor.z > 0.99f ? q.subExtAndSolidIor.z : 1.0f;
	const float cosThetaO = q.subExtAndSolidIor.w > 1e-4f ? q.subExtAndSolidIor.w : cosTheta0;

	const OpticsF3 airy = evalAiryThinFilmRgb( cosTheta0, thinFilmNm, n0, nFilm, nSub, kSub );
	const float re = evalLeknerDorfExternalReflection( nFilm );
	const float ri = evalLeknerDorfInternalReflection( nFilm );
	const OpticsF3 wetAlb = evalLeknerDorfWetAlbedo( dry, poreSat, porosity, nFilm, solidIor );
	const OpticsF3 stainAlb = evalPorousStainAlbedo( dry, stainK, stainS, stainConc, poreSat, nFilm, porosity );
	const OpticsF3 kmPure = kubelkaMunkReflectance( stainK, stainS );
	const OpticsF3 twoWayT = evalTwoWayFilmTransmittance( sigmaA, filmThickM, cosTheta0, cosThetaO, nFilm );
	const OpticsF3 directT = evalBeerLambertTransmittance( sigmaA, filmThickM );

	SpectralOpticsBatchResult out{};
	out.airyRgbAndRe = makeColorF4( airy.x, airy.y, airy.z, re );
	out.wetAlbedoAndRi = makeColorF4( wetAlb.x, wetAlb.y, wetAlb.z, ri );
	out.stainedAlbedoAndKmR = makeColorF4( stainAlb.x, stainAlb.y, stainAlb.z, kmPure.x );
	out.twoWayTransAndDirect = makeColorF4( twoWayT.x, twoWayT.y, twoWayT.z, directT.x );
	return out;
}

// ============================================================================
// Analytic Planckian Blackbody Radiator B(lambda, T) (Exact SI c2 = 1.4388e-2 m*K)
// Normalized so B(560 nm, T) = 1.0 (well-conditioned across 1,000 K .. 25,000 K).
// ============================================================================
inline float spectralPlanckBlackbodyRelative( float lambdaNm, float kelvin ) {
	const float T = colorClamp( kelvin, 800.0f, 30000.0f );
	const float lam = colorClamp( lambdaNm, 250.0f, 1200.0f );
	// c2 = h * c / k_B = 1.4387768775e7 nm * K
	const float c2NmK = 14387768.775f;
	const float x = colorClamp( c2NmK / ( lam * T ), 1e-4f, 80.0f );
	const float xRef = colorClamp( c2NmK / ( 560.0f * T ), 1e-4f, 80.0f );
	const float ratio = 560.0f / lam;
	const float r5 = ratio * ratio * ratio * ratio * ratio;
	const float expRef = colorExp( xRef ) - 1.0f;
	const float expX = colorExp( x ) - 1.0f;
	return r5 * ( expRef / colorMax( expX, 1e-20f ) );
}

// ============================================================================
// Jakob & Hanika (2019) Sigmoid Polynomial Reflectance R(lambda) in (0, 1)
// ============================================================================
inline float spectralWavelengthToU( float lambdaNm ) {
	return ( lambdaNm - kSpectralMidNm ) * ( 1.0f / kSpectralHalfSpanNm );
}

inline float spectralSigmoid( float x ) {
#ifdef __METAL_VERSION__
	return 0.5f + 0.5f * x * rsqrt( 1.0f + x * x );
#else
	return 0.5f + 0.5f * x / std::sqrt( 1.0f + x * x );
#endif
}

inline float spectralSigmoidDeriv( float x ) {
	const float t = 1.0f + x * x;
#ifdef __METAL_VERSION__
	const float invS = rsqrt( t );
	return 0.5f * invS * invS * invS;
#else
	return 0.5f / ( t * std::sqrt( t ) );
#endif
}

inline float spectralInvSigmoid( float r ) {
	const float c = colorClamp( r, 1e-5f, 1.0f - 1e-5f );
	return ( 2.0f * c - 1.0f ) / ( 2.0f * colorSqrt( c * ( 1.0f - c ) ) );
}

inline float evalSigmoidReflectanceU( SpectrumCoeffs coeffs, float u ) {
	const float q = ( coeffs.c0 * u + coeffs.c1 ) * u + coeffs.c2;
	return spectralSigmoid( q );
}

inline float evalSigmoidReflectance( SpectrumCoeffs coeffs, float lambdaNm ) {
	return evalSigmoidReflectanceU( coeffs, spectralWavelengthToU( lambdaNm ) );
}

// Converts normalized u-basis coefficients to raw wavelength basis:
//   c0_nm * lambda^2 + c1_nm * lambda + c2_nm
inline SpectrumCoeffs spectrumCoeffsToWavelengthBasis( SpectrumCoeffs uCoeffs ) {
	const float invS = 1.0f / kSpectralHalfSpanNm;
	const float invS2 = invS * invS;
	const float m = kSpectralMidNm;
	SpectrumCoeffs out;
	out.c0 = uCoeffs.c0 * invS2;
	out.c1 = uCoeffs.c1 * invS - 2.0f * uCoeffs.c0 * m * invS2;
	out.c2 = uCoeffs.c2 - uCoeffs.c1 * m * invS + uCoeffs.c0 * m * m * invS2;
	return out;
}

// ============================================================================
// Shared Compact Illuminant SPD Sampling (CPU + Metal GPU Identical!)
// ============================================================================
#ifdef __METAL_VERSION__
inline float sampleIlluminantSpd32( constant IlluminantSpdTables& tables, uint32_t illumId, uint32_t binIdx,
									float blackbodyKelvin )
#else
inline float sampleIlluminantSpd32( const IlluminantSpdTables& tables, uint32_t illumId, uint32_t binIdx,
									float blackbodyKelvin )
#endif
{
	const uint32_t b = binIdx < kSpectralBins32 ? binIdx : ( kSpectralBins32 - 1u );
	if ( illumId >= kTabulatedIlluminantCount ) {
		const float lam =
			kSpectralMinNm + ( float( b ) + 0.5f ) * ( kSpectralSpanNm / float( kSpectralBins32 ) );
		return spectralPlanckBlackbodyRelative( lam, blackbodyKelvin );
	}
	return ( float( tables.spd32[illumId][b] ) * ( 1.0f / 65535.0f ) ) * tables.peakScale32[illumId];
}

#ifdef __METAL_VERSION__
inline float sampleIlluminantSpd81( constant IlluminantSpdTables& tables, uint32_t illumId, float lambdaNm,
									float blackbodyKelvin )
#else
inline float sampleIlluminantSpd81( const IlluminantSpdTables& tables, uint32_t illumId, float lambdaNm,
									float blackbodyKelvin )
#endif
{
	if ( illumId >= kTabulatedIlluminantCount ) {
		return spectralPlanckBlackbodyRelative( lambdaNm, blackbodyKelvin );
	}
	const float f = colorClamp( ( lambdaNm - kSpectralMinNm ) * 0.2f, 0.0f, 80.0f );
	const uint32_t i0 = uint32_t( f );
	const uint32_t i1 = ( i0 + 1u < kSpectralBins81 ) ? ( i0 + 1u ) : ( kSpectralBins81 - 1u );
	const float t = f - float( i0 );
	const float v0 = float( tables.spd81[illumId][i0] );
	const float v1 = float( tables.spd81[illumId][i1] );
	return ( ( v0 + ( v1 - v0 ) * t ) * ( 1.0f / 65535.0f ) ) * tables.peakScale81[illumId];
}

// ============================================================================
// Shared Inline Jakob-Hanika Damped Gauss-Newton Spectral Polish (CPU + GPU!)
// Starts from either analytic grey seed or compact 16^3 LUT seed and converges
// to < 1e-4 round-trip error in 2-3 iterations on GPU and < 1e-5 on CPU!
// ============================================================================
#ifdef __METAL_VERSION__
inline SpectrumCoeffs polishSpectrumCoeffs32( ColorF3 targetRgb, SpectrumCoeffs seed,
											  constant ColorF4* d65Weights32, uint32_t maxIters,
											  float maxCoeffMag, float tol )
#else
inline SpectrumCoeffs polishSpectrumCoeffs32( ColorF3 targetRgb, SpectrumCoeffs seed,
											  const ColorF4* d65Weights32, uint32_t maxIters, float maxCoeffMag,
											  float tol )
#endif
{
	const float minC = colorMin( targetRgb.x, colorMin( targetRgb.y, targetRgb.z ) );
	const float maxC = colorMax( targetRgb.x, colorMax( targetRgb.y, targetRgb.z ) );
	if ( maxC <= 1e-6f ) {
		return SpectrumCoeffs{ 0.0f, 0.0f, -maxCoeffMag };
	}
	if ( minC >= 1.0f - 1e-6f ) {
		return SpectrumCoeffs{ 0.0f, 0.0f, maxCoeffMag };
	}
	const float avg =
		colorClamp( ( targetRgb.x + targetRgb.y + targetRgb.z ) * ( 1.0f / 3.0f ), 1e-4f, 1.0f - 1e-4f );
	if ( ( maxC - minC ) < 1e-5f ) {
		return SpectrumCoeffs{ 0.0f, 0.0f, colorClamp( spectralInvSigmoid( avg ), -maxCoeffMag, maxCoeffMag ) };
	}

	// Guard against MacAdam-boundary trilinear LUT seed overshoot by picking the lower-residual seed
	SpectrumCoeffs c = seed;
	const SpectrumCoeffs neutralSeed{ 0.0f, 0.0f,
									  colorClamp( spectralInvSigmoid( avg ), -maxCoeffMag, maxCoeffMag ) };
	{
		ColorF3 seedRgb = makeColorF3( 0.0f, 0.0f, 0.0f );
		ColorF3 neutRgb = makeColorF3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const ColorF4 w = d65Weights32[i];
			const float s0 = evalSigmoidReflectanceU( seed, w.w );
			const float s1 = evalSigmoidReflectanceU( neutralSeed, w.w );
			seedRgb.x += w.x * s0;
			seedRgb.y += w.y * s0;
			seedRgb.z += w.z * s0;
			neutRgb.x += w.x * s1;
			neutRgb.y += w.y * s1;
			neutRgb.z += w.z * s1;
		}
		const ColorF3 d0 =
			makeColorF3( seedRgb.x - targetRgb.x, seedRgb.y - targetRgb.y, seedRgb.z - targetRgb.z );
		const ColorF3 d1 =
			makeColorF3( neutRgb.x - targetRgb.x, neutRgb.y - targetRgb.y, neutRgb.z - targetRgb.z );
		if ( colorDot3( d1, d1 ) < colorDot3( d0, d0 ) ) {
			c = neutralSeed;
		}
	}
	float lambdaDamp = 1e-4f;

	for ( uint32_t it = 0u; it < maxIters; ++it ) {
		ColorF3 rgb = makeColorF3( 0.0f, 0.0f, 0.0f );
		// 3x3 Jacobian rows (r, g, b) wrt (c0, c1, c2)
		ColorF3 jR = makeColorF3( 0.0f, 0.0f, 0.0f );
		ColorF3 jG = makeColorF3( 0.0f, 0.0f, 0.0f );
		ColorF3 jB = makeColorF3( 0.0f, 0.0f, 0.0f );

		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const ColorF4 w = d65Weights32[i];
			const float u = w.w;
			const float u2 = u * u;
			const float q = ( c.c0 * u + c.c1 ) * u + c.c2;
			const float s = spectralSigmoid( q );
			const float ds = spectralSigmoidDeriv( q );
			rgb.x += w.x * s;
			rgb.y += w.y * s;
			rgb.z += w.z * s;

			const float dsU2 = ds * u2;
			const float dsU = ds * u;
			jR.x += w.x * dsU2;
			jR.y += w.x * dsU;
			jR.z += w.x * ds;
			jG.x += w.y * dsU2;
			jG.y += w.y * dsU;
			jG.z += w.y * ds;
			jB.x += w.z * dsU2;
			jB.y += w.z * dsU;
			jB.z += w.z * ds;
		}

		const ColorF3 res = makeColorF3( rgb.x - targetRgb.x, rgb.y - targetRgb.y, rgb.z - targetRgb.z );
		const float errSq = colorDot3( res, res );
		if ( errSq <= tol * tol ) {
			break;
		}

		// Normal equations (J^T J + lambda * I) * dc = -J^T * res
		ColorMat3 jtj;
		jtj.r0 =
			makeColorF3( jR.x * jR.x + jG.x * jG.x + jB.x * jB.x + lambdaDamp,
						 jR.x * jR.y + jG.x * jG.y + jB.x * jB.y, jR.x * jR.z + jG.x * jG.z + jB.x * jB.z );
		jtj.r1 = makeColorF3( jtj.r0.y, jR.y * jR.y + jG.y * jG.y + jB.y * jB.y + lambdaDamp,
							  jR.y * jR.z + jG.y * jG.z + jB.y * jB.z );
		jtj.r2 = makeColorF3( jtj.r0.z, jtj.r1.z, jR.z * jR.z + jG.z * jG.z + jB.z * jB.z + lambdaDamp );

		const ColorF3 rhs = makeColorF3( -( jR.x * res.x + jG.x * res.y + jB.x * res.z ),
										 -( jR.y * res.x + jG.y * res.y + jB.y * res.z ),
										 -( jR.z * res.x + jG.z * res.y + jB.z * res.z ) );

		ColorF3 dc = makeColorF3( 0.0f, 0.0f, 0.0f );
		if ( !trySolveSpd3x3( jtj, rhs, dc ) ) {
			break;
		}
		const float maxStep = colorMax( colorAbs( dc.x ), colorMax( colorAbs( dc.y ), colorAbs( dc.z ) ) );
		float step = ( maxStep > 35.0f ) ? ( 35.0f / maxStep ) : 1.0f;

		bool accepted = false;
		for ( uint32_t ls = 0u; ls < 5u; ++ls ) {
			SpectrumCoeffs cand;
			cand.c0 = colorClamp( c.c0 + step * dc.x, -maxCoeffMag, maxCoeffMag );
			cand.c1 = colorClamp( c.c1 + step * dc.y, -maxCoeffMag, maxCoeffMag );
			cand.c2 = colorClamp( c.c2 + step * dc.z, -maxCoeffMag, maxCoeffMag );

			ColorF3 cRgb = makeColorF3( 0.0f, 0.0f, 0.0f );
			for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
				const ColorF4 w = d65Weights32[i];
				const float s = evalSigmoidReflectanceU( cand, w.w );
				cRgb.x += w.x * s;
				cRgb.y += w.y * s;
				cRgb.z += w.z * s;
			}
			const ColorF3 cRes =
				makeColorF3( cRgb.x - targetRgb.x, cRgb.y - targetRgb.y, cRgb.z - targetRgb.z );
			if ( colorDot3( cRes, cRes ) < errSq ) {
				c = cand;
				lambdaDamp = colorMax( lambdaDamp * 0.35f, 1e-5f );
				accepted = true;
				break;
			}
			step *= 0.5f;
		}
		if ( !accepted ) {
			lambdaDamp = colorMin( lambdaDamp * 8.0f, 1e2f );
		}
	}
	return c;
}

// ============================================================================
// Shared Compact 16^3 Seed LUT Trilinear Lookup (CPU + Metal GPU Identical!)
// ============================================================================
#ifdef __METAL_VERSION__
inline SpectrumCoeffs lookupSeedLutTrilinear( device const SpectrumCoeffs* lut, uint32_t dim, ColorF3 rgb )
#else
inline SpectrumCoeffs lookupSeedLutTrilinear( const SpectrumCoeffs* lut, uint32_t dim, ColorF3 rgb )
#endif
{
	const float scale = float( dim - 1u );
	const float rx = colorClamp( rgb.x, 0.0f, 1.0f ) * scale;
	const float gy = colorClamp( rgb.y, 0.0f, 1.0f ) * scale;
	const float bz = colorClamp( rgb.z, 0.0f, 1.0f ) * scale;

	const uint32_t x0 = uint32_t( rx );
	const uint32_t y0 = uint32_t( gy );
	const uint32_t z0 = uint32_t( bz );
	const uint32_t x1 = ( x0 + 1u < dim ) ? ( x0 + 1u ) : ( dim - 1u );
	const uint32_t y1 = ( y0 + 1u < dim ) ? ( y0 + 1u ) : ( dim - 1u );
	const uint32_t z1 = ( z0 + 1u < dim ) ? ( z0 + 1u ) : ( dim - 1u );

	const float fx = rx - float( x0 );
	const float fy = gy - float( y0 );
	const float fz = bz - float( z0 );

	const uint32_t strideY = dim;
	const uint32_t strideZ = dim * dim;

	const SpectrumCoeffs c000 = lut[z0 * strideZ + y0 * strideY + x0];
	const SpectrumCoeffs c100 = lut[z0 * strideZ + y0 * strideY + x1];
	const SpectrumCoeffs c010 = lut[z0 * strideZ + y1 * strideY + x0];
	const SpectrumCoeffs c110 = lut[z0 * strideZ + y1 * strideY + x1];
	const SpectrumCoeffs c001 = lut[z1 * strideZ + y0 * strideY + x0];
	const SpectrumCoeffs c101 = lut[z1 * strideZ + y0 * strideY + x1];
	const SpectrumCoeffs c011 = lut[z1 * strideZ + y1 * strideY + x0];
	const SpectrumCoeffs c111 = lut[z1 * strideZ + y1 * strideY + x1];

	const float w000 = ( 1.0f - fx ) * ( 1.0f - fy ) * ( 1.0f - fz );
	const float w100 = fx * ( 1.0f - fy ) * ( 1.0f - fz );
	const float w010 = ( 1.0f - fx ) * fy * ( 1.0f - fz );
	const float w110 = fx * fy * ( 1.0f - fz );
	const float w001 = ( 1.0f - fx ) * ( 1.0f - fy ) * fz;
	const float w101 = fx * ( 1.0f - fy ) * fz;
	const float w011 = ( 1.0f - fx ) * fy * fz;
	const float w111 = fx * fy * fz;

	SpectrumCoeffs out;
	out.c0 = w000 * c000.c0 + w100 * c100.c0 + w010 * c010.c0 + w110 * c110.c0 + w001 * c001.c0 +
			 w101 * c101.c0 + w011 * c011.c0 + w111 * c111.c0;
	out.c1 = w000 * c000.c1 + w100 * c100.c1 + w010 * c010.c1 + w110 * c110.c1 + w001 * c001.c1 +
			 w101 * c101.c1 + w011 * c011.c1 + w111 * c111.c1;
	out.c2 = w000 * c000.c2 + w100 * c100.c2 + w010 * c010.c2 + w110 * c110.c2 + w001 * c001.c2 +
			 w101 * c101.c2 + w011 * c011.c2 + w111 * c111.c2;
	return out;
}

// ============================================================================
// Shared Spectral Integration: Multi-Bounce R(lambda)^k + Stokes Fluorescence
// Returns CIE 1931 XYZ radiance (normalized so flat R=1 under illuminant has Y=1).
// ============================================================================
inline float spectralGaussian( float lam, float center, float sigma ) {
	const float d = ( lam - center ) / colorMax( sigma, 1.0f );
	return colorExp( -0.5f * d * d );
}

#ifdef __METAL_VERSION__
inline ColorF3 evalSpectralMaterialXyz32( FluorescentMaterial mat, uint32_t bounceCount, uint32_t illumId,
										  float blackbodyKelvin, bool enableFluorescence, bool useMonoUv,
										  float monoLambdaNm, float monoPower,
										  constant IlluminantSpdTables& tables, constant ColorF4* cmf32 )
#else
inline ColorF3 evalSpectralMaterialXyz32( FluorescentMaterial mat, uint32_t bounceCount, uint32_t illumId,
										  float blackbodyKelvin, bool enableFluorescence, bool useMonoUv,
										  float monoLambdaNm, float monoPower,
										  const IlluminantSpdTables& tables, const ColorF4* cmf32 )
#endif
{
	const uint32_t kBounces = bounceCount > 0u ? bounceCount : 1u;

	// Normalize Planck blackbody dynamically so flat white reflector has exact Y = 1.0.
	float illumNorm = 1.0f;
	if ( !useMonoUv && illumId >= kTabulatedIlluminantCount ) {
		float sumY = 0.0f;
		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const float lam = cmf32[i].w;
			sumY += spectralPlanckBlackbodyRelative( lam, blackbodyKelvin ) * cmf32[i].y;
		}
		illumNorm = ( sumY > 1e-12f ) ? ( 1.0f / sumY ) : 1.0f;
	}

	// Pre-integrate absorbed UV/violet excitation energy & emission spectrum normalization
	// in discrete quadrature-bin units matching cmf32, enforcing strict Stokes shift (lambda_em > lambda_ex).
	float absorbedExEnergy = 0.0f;
	float emNormSum = 0.0f;
	if ( enableFluorescence && mat.quantumYield > 1e-5f ) {
		if ( useMonoUv ) {
			const float rMono = evalSigmoidReflectance( mat.baseReflectance, monoLambdaNm );
			const float exAbs = spectralGaussian( monoLambdaNm, mat.exCenterNm, mat.exSigmaNm );
			absorbedExEnergy = monoPower * colorClamp( 1.0f - rMono, 0.0f, 1.0f ) * exAbs *
							   colorClamp( mat.quantumYield, 0.0f, 1.0f );
		} else {
			for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
				const float lam = cmf32[i].w;
				const float r1 = evalSigmoidReflectance( mat.baseReflectance, lam );
				const float I = sampleIlluminantSpd32( tables, illumId, i, blackbodyKelvin ) * illumNorm;
				const float exAbs = spectralGaussian( lam, mat.exCenterNm, mat.exSigmaNm );
				absorbedExEnergy += I * colorClamp( 1.0f - r1, 0.0f, 1.0f ) * exAbs;
			}
			absorbedExEnergy *= colorClamp( mat.quantumYield, 0.0f, 1.0f );
		}

		for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
			const float lam = cmf32[i].w;
			if ( lam > mat.exCenterNm + 5.0f ) {
				emNormSum += spectralGaussian( lam, mat.emCenterNm, mat.emSigmaNm );
			}
		}
	}
	const float invEmNorm = ( emNormSum > 1e-8f ) ? ( 1.0f / emNormSum ) : 0.0f;

	ColorF3 xyz = makeColorF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < kSpectralBins32; ++i ) {
		const ColorF4 cmf = cmf32[i];
		const float lam = cmf.w;
		const float r1 = evalSigmoidReflectance( mat.baseReflectance, lam );
		float rk = r1;
		for ( uint32_t b = 1u; b < kBounces; ++b ) {
			rk *= r1;
		}

		float incident = 0.0f;
		if ( useMonoUv ) {
			// Narrow monochromatic excitation beam centered at monoLambdaNm (sigma = 3.5 nm)
			const float g = spectralGaussian( lam, monoLambdaNm, 3.5f );
			incident = monoPower * g / ( 3.5f * 2.50662827f );
		} else {
			incident = sampleIlluminantSpd32( tables, illumId, i, blackbodyKelvin ) * illumNorm;
		}

		float radiance = rk * incident;
		if ( absorbedExEnergy > 0.0f && lam > mat.exCenterNm + 5.0f ) {
			// Stokes photon-energy factor: E_em / E_ex = lambda_ex / lambda_em < 1.0!
			const float stokesEnergyRatio = colorClamp( mat.exCenterNm / lam, 0.0f, 1.0f );
			const float emPdf = spectralGaussian( lam, mat.emCenterNm, mat.emSigmaNm ) * invEmNorm;
			radiance += absorbedExEnergy * stokesEnergyRatio * emPdf;
		}

		xyz.x += radiance * cmf.x;
		xyz.y += radiance * cmf.y;
		xyz.z += radiance * cmf.z;
	}
	return xyz;
}

#undef ORRA_SPEC_COLOR_CONST

} // namespace color
} // namespace engine

#endif // ORRA_ENGINE_COLOR_SPECTRAL_ENGINE_H
