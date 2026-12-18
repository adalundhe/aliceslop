#pragma once
#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#define ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H

// Unified CPU (C++20) and Metal 3.1 spectral optics single source of truth:
//   - Exact unpolarized dielectric Fresnel, 2-term Sellmeier & Cauchy/Abbe dispersion
//   - Complex-amplitude Airy multi-beam thin-film interference (spectral + 16-pt CIE RGB)
//   - 3-harmonic Belcour & Barla (SIGGRAPH 2017) Fourier thin-film RGB approximation
//   - Multi-chromophore Beer-Lambert transmittance & Snell-refracted two-way film absorption
//   - Stern (1964) / Lekner & Dorf (1988) diffuse internal TIR & index-matching wet darkening
//   - Kubelka-Munk porous/opaque stain optics (Duncan additive pigment mixing)
//   - Bremmer et al. (2011) biphasic hemoglobin oxidation (HbO2 -> met-Hb -> hemichrome) & clotting

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_OPTICS_CONST static constant constexpr
#define ORRA_OPTICS_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#define ORRA_OPTICS_CONST inline constexpr
#define ORRA_OPTICS_THREAD
#endif

namespace engine {
namespace color {
namespace optics {

#ifdef __METAL_VERSION__
using OpticsF2 = float2;
using OpticsF3 = float3;
using OpticsF4 = float4;
#else
using OpticsF2 = simd_float2;
using OpticsF3 = simd_float3;
using OpticsF4 = simd_float4;
#endif

ORRA_OPTICS_CONST float kOpticsPi = 3.14159265358979323846f;
ORRA_OPTICS_CONST float kOpticsTwoPi = 6.28318530717958647692f;
ORRA_OPTICS_CONST float kOpticsLambdaMinNm = 380.0f;
ORRA_OPTICS_CONST float kOpticsLambdaMaxNm = 780.0f;
ORRA_OPTICS_CONST float kOpticsLambdaSpanNm = 400.0f;

// Fraunhofer lines (um) for exact Cauchy dispersion calibration to (ior589, abbeNumber):
//   F = 486.1327 nm, Na D = 589.29 nm, C = 656.2725 nm -> 1/lam_F^2 - 1/lam_C^2 = 1.9096298 um^-2.
ORRA_OPTICS_CONST float kOpticsInvLambdaDSqUm = 2.8796658f;
ORRA_OPTICS_CONST float kOpticsCauchyDeltaInvSqUm = 1.9096298f;

// Exact 16-point midpoint Riemann sums of Wyman-Sloan-Shirley (JCGT 2013) CIE 1931 2-deg CMFs
// across [380, 780] nm, normalizing flat R(lambda) = 1.0 to exact equal-energy XYZ = (1, 1, 1).
ORRA_OPTICS_CONST uint32_t kOpticsAiryQuadratureBins = 16u;
ORRA_OPTICS_CONST float kOpticsCie16IntX = 106.63795844f;
ORRA_OPTICS_CONST float kOpticsCie16IntY = 106.90808311f;
ORRA_OPTICS_CONST float kOpticsCie16IntZ = 105.64308841f;

// 8-point Gauss-Legendre quadrature nodes and weights on [0, 1] for Stern/Lekner-Dorf Re(n)
// (integrates 2 * R_F(mu, 1, n) * mu dmu to < 1e-7 across n in [1.0, 2.5]).
ORRA_OPTICS_CONST uint32_t kOpticsGl8Count = 8u;
ORRA_OPTICS_CONST float kOpticsGl8Nodes[8] = {
	0.0198550718f, 0.1016667613f, 0.2372337950f, 0.4082826788f,
	0.5917173212f, 0.7627662050f, 0.8983332387f, 0.9801449282f,
};
ORRA_OPTICS_CONST float kOpticsGl8Weights[8] = {
	0.0506142681f, 0.1111905172f, 0.1568533229f, 0.1813418917f,
	0.1813418917f, 0.1568533229f, 0.1111905172f, 0.0506142681f,
};

struct HemoglobinFractions {
	float hbo2;
	float metHb;
	float hemichrome;
	float gelFrac;
};
static_assert( sizeof( HemoglobinFractions ) == 16u, "HemoglobinFractions must be 16 bytes" );

namespace optics_detail {

struct ComplexF {
	float re;
	float im;
};

inline OpticsF3 makeF3( float x, float y, float z ) {
	return OpticsF3{ x, y, z };
}

inline float oAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float oMin( float a, float b ) {
	return a < b ? a : b;
}

inline float oMax( float a, float b ) {
	return a > b ? a : b;
}

inline float oClamp( float x, float lo, float hi ) {
	return oMin( oMax( x, lo ), hi );
}

inline float oSaturate( float x ) {
	return oClamp( x, 0.0f, 1.0f );
}

inline float oMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float oSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float oExp( float x ) {
	const float cx = oClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float oSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float oCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float oAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float oPowPos( float base, float exponent ) {
	const float b = oMax( base, 0.0f );
	if ( b <= 1e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline OpticsF3 oClamp3( OpticsF3 v, float lo, float hi ) {
	return makeF3( oClamp( v.x, lo, hi ), oClamp( v.y, lo, hi ), oClamp( v.z, lo, hi ) );
}

inline OpticsF3 oMax3( OpticsF3 v, float lo ) {
	return makeF3( oMax( v.x, lo ), oMax( v.y, lo ), oMax( v.z, lo ) );
}

inline OpticsF3 oMix3( OpticsF3 a, OpticsF3 b, float t ) {
	return makeF3( oMix( a.x, b.x, t ), oMix( a.y, b.y, t ), oMix( a.z, b.z, t ) );
}

inline ComplexF cAdd( ComplexF a, ComplexF b ) {
	return ComplexF{ a.re + b.re, a.im + b.im };
}

inline ComplexF cSub( ComplexF a, ComplexF b ) {
	return ComplexF{ a.re - b.re, a.im - b.im };
}

inline ComplexF cMul( ComplexF a, ComplexF b ) {
	return ComplexF{ a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re };
}

inline ComplexF cDiv( ComplexF a, ComplexF b ) {
	const float den = b.re * b.re + b.im * b.im + 1e-12f;
	return ComplexF{ ( a.re * b.re + a.im * b.im ) / den, ( a.im * b.re - a.re * b.im ) / den };
}

inline float cNormSq( ComplexF a ) {
	return a.re * a.re + a.im * a.im;
}

// Principal complex square root with Re >= 0 (ensures passive wave attenuation in conductors).
inline ComplexF cSqrt( ComplexF z ) {
	const float r = oSqrt( z.re * z.re + z.im * z.im );
	const float re = oSqrt( 0.5f * ( r + z.re ) );
	const float imMag = oSqrt( 0.5f * ( r - z.re ) );
	return ComplexF{ re, z.im >= 0.0f ? imMag : -imMag };
}

// Analytic CIE 1931 2-deg color matching functions (Wyman, Sloan & Shirley JCGT 2013).
inline OpticsF3 cie1931Cmf( float lambdaNm ) {
	if ( lambdaNm < kOpticsLambdaMinNm || lambdaNm > kOpticsLambdaMaxNm ) {
		return makeF3( 0.0f, 0.0f, 0.0f );
	}
	const float tx1 = ( lambdaNm - 442.0f ) * ( ( lambdaNm < 442.0f ) ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( ( lambdaNm < 599.8f ) ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( ( lambdaNm < 501.1f ) ? 0.0490f : 0.0382f );
	const float xRaw = 0.362f * oExp( -0.5f * tx1 * tx1 ) + 1.056f * oExp( -0.5f * tx2 * tx2 ) -
					   0.065f * oExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( ( lambdaNm < 568.8f ) ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( ( lambdaNm < 530.9f ) ? 0.0613f : 0.0322f );
	const float yRaw = 0.821f * oExp( -0.5f * ty1 * ty1 ) + 0.286f * oExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( ( lambdaNm < 437.0f ) ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( ( lambdaNm < 459.0f ) ? 0.0385f : 0.0725f );
	const float zRaw = 1.217f * oExp( -0.5f * tz1 * tz1 ) + 0.681f * oExp( -0.5f * tz2 * tz2 );

	return makeF3( oMax( xRaw, 0.0f ), oMax( yRaw, 0.0f ), oMax( zRaw, 0.0f ) );
}

// Equal-energy CIE XYZ -> Linear Rec.709 / sRGB (D65 white-balanced: (1,1,1) -> (1,1,1) exact).
inline OpticsF3 equalEnergyXyzToRec709( OpticsF3 xyzE ) {
	const float x = xyzE.x * 0.9504559271f;
	const float y = xyzE.y;
	const float z = xyzE.z * 1.0890577508f;
	return makeF3( 3.2409699419f * x - 1.5373831776f * y - 0.4986107603f * z,
				   -0.9692436363f * x + 1.8759675015f * y + 0.0415550574f * z,
				   0.0556300797f * x - 0.2039769589f * y + 1.0569715142f * z );
}

// Belcour & Barla (SIGGRAPH 2017) Gaussian-windowed CIE XYZ spectral Fourier sensitivity,
// normalized so OPD = 0, shift = 0 yields exact equal-energy white (1, 1, 1).
inline OpticsF3 belcourSensitivityXyzE( float opdUm, float shiftRad ) {
	const float phase = kOpticsTwoPi * opdUm * 1e-6f;
	const float p2 = phase * phase;

	const float sxMain = 5.4856e-13f * oSqrt( kOpticsTwoPi * 4.3278e+09f ) *
						 oCos( 1.6810e+06f * phase + shiftRad ) * oExp( -p2 * 4.3278e+09f );
	const float sxSec = 9.7470e-14f * oSqrt( kOpticsTwoPi * 4.5282e+09f ) *
						oCos( 2.2399e+06f * phase + shiftRad ) * oExp( -p2 * 4.5282e+09f );
	const float sy = 4.4201e-13f * oSqrt( kOpticsTwoPi * 9.3046e+09f ) *
					 oCos( 1.7953e+06f * phase + shiftRad ) * oExp( -p2 * 9.3046e+09f );
	const float sz = 5.2481e-13f * oSqrt( kOpticsTwoPi * 6.6121e+09f ) *
					 oCos( 2.2084e+06f * phase + shiftRad ) * oExp( -p2 * 6.6121e+09f );

	return makeF3( ( sxMain + sxSec ) / 1.0689897e-7f, sy / 1.0687371e-7f, sz / 1.0696994e-7f );
}

// Single-channel 3-harmonic Belcour-Barla reflectance for an arbitrary scalar base F0 in (0, 1).
// Normal-incidence Fresnel describes a circle in the complex-index plane.
// n and k are underdetermined by F0 alone. On the upper-index branch choose
// a fraction of the maximum extinction, leaving a dielectric lossless.
// When both optical constants are known, use them directly instead.
inline ComplexF filmSubstrate( float baseF0, float conductorFraction ) {
	const float f0 = oSaturate( baseF0 );
	if ( f0 >= 1.0f )
		return ComplexF{ 0.0f, 0.0f }; // perfect-reflector limit
	const float inv = 1.0f / ( 1.0f - f0 );
	const float radius = 2.0f * oSqrt( f0 ) * inv;
	const float m = oSaturate( conductorFraction );
	return ComplexF{ ( 1.0f + f0 ) * inv + radius * oSqrt( ( 1.0f - m ) * ( 1.0f + m ) ), radius * m };
}

inline float evalBelcourChannel( float c0, float opdUm, float n1, float c1, float r01, ComplexF eta2,
								 uint32_t channelIdx ) {
	if ( eta2.re <= 0.0f )
		return 1.0f;
	const ComplexF eta2Sq = cMul( eta2, eta2 );
	const float sin2_0 = oMax( 1.0f - c0 * c0, 0.0f );
	const ComplexF n2c2 = cSqrt( ComplexF{ eta2Sq.re - sin2_0, eta2Sq.im } );
	const ComplexF n1c1{ n1 * c1, 0.0f };

	const ComplexF r12s = cDiv( cSub( n1c1, n2c2 ), cAdd( n1c1, n2c2 ) );
	const ComplexF numP =
		cSub( ComplexF{ eta2Sq.re * c1, eta2Sq.im * c1 }, ComplexF{ n1 * n2c2.re, n1 * n2c2.im } );
	const ComplexF denP =
		cAdd( ComplexF{ eta2Sq.re * c1, eta2Sq.im * c1 }, ComplexF{ n1 * n2c2.re, n1 * n2c2.im } );
	const ComplexF r12p = cDiv( numP, denP );

	const float r12 = oClamp( 0.5f * ( cNormSq( r12s ) + cNormSq( r12p ) ), 0.0f, 0.999f );
	// Interface 1->0 (film -> air) has zero reflection phase shift for n1 > 1.0.
	const float phi2 = oAtan2( r12s.im, r12s.re );

	const float t010 = 1.0f - r01;
	const float r012 = oClamp( r01 * r12, 0.0f, 0.999f );
	const float rAmp = oSqrt( r012 );
	const float rs = ( t010 * t010 * r12 ) / oMax( 1.0f - r012, 1e-5f );
	const float c0Term = r01 + rs;

	OpticsF3 xyz = makeF3( c0Term, c0Term, c0Term );
	float cm = rs - t010;
	for ( int m = 1; m <= 3; ++m ) {
		cm *= rAmp;
		const float fm = static_cast<float>( m );
		const OpticsF3 sm = belcourSensitivityXyzE( fm * opdUm, fm * phi2 );
		xyz.x += 2.0f * cm * sm.x;
		xyz.y += 2.0f * cm * sm.y;
		xyz.z += 2.0f * cm * sm.z;
	}

	const OpticsF3 rgb = oClamp3( equalEnergyXyzToRec709( xyz ), 0.0f, 1.0f );
	if ( channelIdx == 0u ) {
		return rgb.x;
	}
	if ( channelIdx == 1u ) {
		return rgb.y;
	}
	return rgb.z;
}

inline float kmReflectanceScalar( float k, float s ) {
	const float kSafe = oMax( k, 0.0f );
	const float sSafe = oMax( s, 1e-6f );
	if ( kSafe <= 0.0f ) {
		return 1.0f;
	}
	const float x = kSafe / sSafe;
	// Rationalized conjugate of 1 + x - sqrt(x^2 + 2x) avoids float32 cancellation for large K/S.
	return oSaturate( 1.0f / ( 1.0f + x + oSqrt( x * x + 2.0f * x ) ) );
}

inline float kmRatioFromAlbedoScalar( float r ) {
	const float rc = oClamp( r, 1e-4f, 1.0f );
	const float omr = 1.0f - rc;
	return ( omr * omr ) / ( 2.0f * rc );
}

inline float batemanMetHb( float weight, float k1, float k2, float tHr, float expK1, float expK2 ) {
	const float diff = k2 - k1;
	if ( oAbs( diff ) > 1e-5f ) {
		return weight * ( k1 / diff ) * ( expK1 - expK2 );
	}
	return weight * k1 * tHr * expK1;
}

} // namespace optics_detail

// ----------------------------------------------------------------------------
// 1. Dielectric Fresnel & Dispersion
// ----------------------------------------------------------------------------

// Exact unpolarized dielectric Fresnel reflectance R(cosThetaI, n1 -> n2) in [0, 1], including TIR.
inline float fresnelDielectricScalar( float cosThetaI, float n1, float n2 ) {
	using namespace optics_detail;
	const float ci = oClamp( cosThetaI, 0.0f, 1.0f );
	const float eta1 = oMax( n1, 1.0f );
	const float eta2 = oMax( n2, 1.0f );
	const float sin2I = oMax( 1.0f - ci * ci, 0.0f );
	const float ratio = eta1 / eta2;
	const float sin2T = ratio * ratio * sin2I;
	if ( sin2T >= 1.0f ) {
		return 1.0f;
	}
	const float ct = oSqrt( oMax( 1.0f - sin2T, 0.0f ) );
	const float rs = ( eta1 * ci - eta2 * ct ) / oMax( eta1 * ci + eta2 * ct, 1e-7f );
	const float rp = ( eta2 * ci - eta1 * ct ) / oMax( eta2 * ci + eta1 * ct, 1e-7f );
	return oSaturate( 0.5f * ( rs * rs + rp * rp ) );
}

// 2-term Sellmeier optical dispersion n(lambda) across visible [380, 780] nm.
inline float evalSellmeierIor( float lambdaNm, float B1, float C1Um2, float B2, float C2Um2 ) {
	using namespace optics_detail;
	const float lamUm = oClamp( lambdaNm, kOpticsLambdaMinNm, kOpticsLambdaMaxNm ) * 0.001f;
	const float l2 = lamUm * lamUm;
	const float rawD1 = l2 - C1Um2;
	const float rawD2 = l2 - C2Um2;
	const float d1 = ( rawD1 >= 0.0f ) ? oMax( rawD1, 1e-5f ) : oMin( rawD1, -1e-5f );
	const float d2 = ( rawD2 >= 0.0f ) ? oMax( rawD2, 1e-5f ) : oMin( rawD2, -1e-5f );
	const float n2 = 1.0f + ( B1 * l2 ) / d1 + ( B2 * l2 ) / d2;
	return oSqrt( oMax( n2, 1.0f ) );
}

// 2-term Cauchy dispersion calibrated exactly to n(589.29 nm) = ior589 and Abbe number V_d.
inline float evalCauchyIor( float lambdaNm, float ior589, float abbeNumber ) {
	using namespace optics_detail;
	const float nD = oClamp( ior589, 1.0f, 4.0f );
	if ( nD <= 1.0001f || abbeNumber <= 0.0f ) {
		return nD;
	}
	const float abbe = oMax( abbeNumber, 5.0f );
	const float lamUm = oClamp( lambdaNm, kOpticsLambdaMinNm, kOpticsLambdaMaxNm ) * 0.001f;
	const float invLamSq = 1.0f / ( lamUm * lamUm );
	const float cauchyB = ( nD - 1.0f ) / ( abbe * kOpticsCauchyDeltaInvSqUm );
	return oMax( nD + cauchyB * ( invLamSq - kOpticsInvLambdaDSqUm ), 1.0f );
}

// ----------------------------------------------------------------------------
// 2. Canonical Airy Thin-Film Interference & Belcour-Barla Fourier Model
// ----------------------------------------------------------------------------

// Exact single-wavelength Airy multi-beam reflectance R in [0, 1] for ambient n0 -> film (n1, d) ->
// complex substrate (n2 + i*k2). Reduces identically to bare 0->2 Fresnel at thicknessNm = 0.
inline float evalAiryReflectanceWavelength( float lambdaNm, float cosTheta0, float thicknessNm, float n0,
											float n1, float n2, float k2 ) {
	using namespace optics_detail;
	const float c0 = oClamp( cosTheta0, 1e-4f, 1.0f );
	const float eta0 = oMax( n0, 1.0f );
	const float eta1 = oMax( n1, 1.0f );
	const float eta2 = oMax( n2, 1.0f );
	const float kap2 = oMax( k2, 0.0f );
	const float dNm = oMax( thicknessNm, 0.0f );
	const float lam = oMax( lambdaNm, 200.0f );

	const float sin2_0 = oMax( 1.0f - c0 * c0, 0.0f );
	const float sin2_1 = ( eta0 * eta0 * sin2_0 ) / ( eta1 * eta1 );
	if ( sin2_1 >= 1.0f ) {
		return 1.0f;
	}
	const float c1 = oSqrt( oMax( 1.0f - sin2_1, 0.0f ) );

	const float r01s = ( eta0 * c0 - eta1 * c1 ) / oMax( eta0 * c0 + eta1 * c1, 1e-7f );
	const float r01p = ( eta1 * c0 - eta0 * c1 ) / oMax( eta1 * c0 + eta0 * c1, 1e-7f );

	const ComplexF n2c{ eta2, kap2 };
	const ComplexF n2Sq = cMul( n2c, n2c );
	const float n0SinSq = eta0 * eta0 * sin2_0;
	const ComplexF n2c2 = cSqrt( ComplexF{ n2Sq.re - n0SinSq, n2Sq.im } );
	const ComplexF n1c1{ eta1 * c1, 0.0f };

	const ComplexF r12s = cDiv( cSub( n1c1, n2c2 ), cAdd( n1c1, n2c2 ) );
	const ComplexF numP =
		cSub( ComplexF{ n2Sq.re * c1, n2Sq.im * c1 }, ComplexF{ eta1 * n2c2.re, eta1 * n2c2.im } );
	const ComplexF denP =
		cAdd( ComplexF{ n2Sq.re * c1, n2Sq.im * c1 }, ComplexF{ eta1 * n2c2.re, eta1 * n2c2.im } );
	const ComplexF r12p = cDiv( numP, denP );

	const float delta = ( 4.0f * kOpticsPi * eta1 * dNm * c1 ) / lam;
	const ComplexF ePhase{ oCos( delta ), oSin( delta ) };

	const ComplexF r12sPh = cMul( r12s, ePhase );
	const ComplexF numS = cAdd( ComplexF{ r01s, 0.0f }, r12sPh );
	const ComplexF denS{ 1.0f + r01s * r12sPh.re, r01s * r12sPh.im };
	const float Rs = cNormSq( cDiv( numS, denS ) );

	const ComplexF r12pPh = cMul( r12p, ePhase );
	const ComplexF numPt = cAdd( ComplexF{ r01p, 0.0f }, r12pPh );
	const ComplexF denPt{ 1.0f + r01p * r12pPh.re, r01p * r12pPh.im };
	const float Rp = cNormSq( cDiv( numPt, denPt ) );

	return oSaturate( 0.5f * ( Rs + Rp ) );
}

// 16-point CIE-weighted spectral-integrated Airy thin-film linear Rec.709 RGB reflectance in [0, 1]^3.
inline OpticsF3 evalAiryThinFilmRgb( float cosTheta0, float thicknessNm, float n0, float n1, float n2,
									 float k2 ) {
	using namespace optics_detail;
	const float dLambda = kOpticsLambdaSpanNm / static_cast<float>( kOpticsAiryQuadratureBins );
	OpticsF3 xyzE = makeF3( 0.0f, 0.0f, 0.0f );
	for ( uint32_t i = 0u; i < kOpticsAiryQuadratureBins; ++i ) {
		const float lam = kOpticsLambdaMinNm + ( static_cast<float>( i ) + 0.5f ) * dLambda;
		const float R = evalAiryReflectanceWavelength( lam, cosTheta0, thicknessNm, n0, n1, n2, k2 );
		const OpticsF3 cmf = cie1931Cmf( lam );
		xyzE.x += R * cmf.x * dLambda;
		xyzE.y += R * cmf.y * dLambda;
		xyzE.z += R * cmf.z * dLambda;
	}
	xyzE.x /= kOpticsCie16IntX;
	xyzE.y /= kOpticsCie16IntY;
	xyzE.z /= kOpticsCie16IntZ;
	return oClamp3( equalEnergyXyzToRec709( xyzE ), 0.0f, 1.0f );
}

// 3-harmonic Belcour & Barla (SIGGRAPH 2017) analytical Fourier thin-film RGB reflectance in [0, 1]^3.
// Positive thickness. Use this overload when the substrate has measured n,k pairs.
inline OpticsF3 evalBelcourBarlaOnSubstrate( float cosTheta0, float dNm, float iorFilm,
											 optics_detail::ComplexF red, optics_detail::ComplexF green,
											 optics_detail::ComplexF blue ) {
	using namespace optics_detail;
	const float c0 = oClamp( cosTheta0, 1.e-4f, 1.0f );
	const float n1 = oClamp( iorFilm, 1.001f, 3.0f );
	const float sin2_1 = oMax( 1.0f - c0 * c0, 0.0f ) / ( n1 * n1 );
	const float c1 = oSqrt( oMax( 1.0f - sin2_1, 1e-6f ) );
	const float opdUm = 2.0f * n1 * ( dNm * 0.001f ) * c1;
	const float r01 = fresnelDielectricScalar( c0, 1.0f, n1 );

	const float outR = evalBelcourChannel( c0, opdUm, n1, c1, r01, red, 0u );
	const float outG = evalBelcourChannel( c0, opdUm, n1, c1, r01, green, 1u );
	const float outB = evalBelcourChannel( c0, opdUm, n1, c1, r01, blue, 2u );
	return makeF3( outR, outG, outB );
}

inline OpticsF3 evalBelcourBarlaThinFilmRgb( float cosTheta0, float thicknessNm, float iorFilm, OpticsF3 baseF0,
											 float conductorFraction = 0.0f ) {
	using namespace optics_detail;
	if ( thicknessNm <= 1.e-3f ) {
		const float omc = 1.f - oClamp( cosTheta0, 1.e-4f, 1.f );
		const float t = omc * omc;
		const float f5 = t * t * omc;
		const OpticsF3 f = oClamp3( baseF0, 0.f, 1.f );
		return makeF3( f.x + ( 1.f - f.x ) * f5, f.y + ( 1.f - f.y ) * f5, f.z + ( 1.f - f.z ) * f5 );
	}
	return evalBelcourBarlaOnSubstrate(
		cosTheta0, thicknessNm, iorFilm, filmSubstrate( baseF0.x, conductorFraction ),
		filmSubstrate( baseF0.y, conductorFraction ), filmSubstrate( baseF0.z, conductorFraction ) );
}

// ----------------------------------------------------------------------------
// 3. Multi-Chromophore Beer-Lambert Transmittance
// ----------------------------------------------------------------------------

// Beer-Lambert volumetric transmittance T = exp(-max(0, sigmaA) * max(0, pathLengthM)) in (0, 1]^3.
inline OpticsF3 evalBeerLambertTransmittance( OpticsF3 sigmaAMPerM, float pathLengthM ) {
	using namespace optics_detail;
	const float d = oMax( pathLengthM, 0.0f );
	const OpticsF3 s = oMax3( sigmaAMPerM, 0.0f );
	return oClamp3( makeF3( oExp( -s.x * d ), oExp( -s.y * d ), oExp( -s.z * d ) ), 0.0f, 1.0f );
}

// Snell-refracted oblique two-way Beer-Lambert transmittance through a dielectric liquid film coating.
inline OpticsF3 evalTwoWayFilmTransmittance( OpticsF3 sigmaAMPerM, float thicknessM, float cosThetaI,
											 float cosThetaO, float nFilm ) {
	using namespace optics_detail;
	const float h = oMax( thicknessM, 0.0f );
	if ( h <= 0.0f ) {
		return makeF3( 1.0f, 1.0f, 1.0f );
	}
	const float n = oMax( nFilm, 1.0f );
	const float invN2 = 1.0f / ( n * n );
	const float ci = oClamp( cosThetaI, 0.0f, 1.0f );
	const float co = oClamp( cosThetaO, 0.0f, 1.0f );
	const float cosIt = oMax( oSqrt( oMax( 1.0f - ( 1.0f - ci * ci ) * invN2, 0.0f ) ), 1e-3f );
	const float cosOt = oMax( oSqrt( oMax( 1.0f - ( 1.0f - co * co ) * invN2, 0.0f ) ), 1e-3f );
	const float pathM = h * ( ( 1.0f / cosIt ) + ( 1.0f / cosOt ) );
	return evalBeerLambertTransmittance( sigmaAMPerM, pathM );
}

// ----------------------------------------------------------------------------
// 4. Kubelka-Munk Porous & Opaque Stain Optics
// ----------------------------------------------------------------------------

// Exact Kubelka-Munk infinite-layer reflectance R_inf(K, S) in [0, 1]^3.
inline OpticsF3 kubelkaMunkReflectance( OpticsF3 K, OpticsF3 S ) {
	using namespace optics_detail;
	return makeF3( kmReflectanceScalar( K.x, S.x ), kmReflectanceScalar( K.y, S.y ),
				   kmReflectanceScalar( K.z, S.z ) );
}

// Exact Kubelka-Munk inverse K/S = (1 - R)^2 / (2 * max(R, 1e-4)).
inline OpticsF3 kubelkaMunkFromAlbedo( OpticsF3 R ) {
	using namespace optics_detail;
	return makeF3( kmRatioFromAlbedoScalar( R.x ), kmRatioFromAlbedoScalar( R.y ),
				   kmRatioFromAlbedoScalar( R.z ) );
}

// ----------------------------------------------------------------------------
// 5. Stern (1964) / Lekner & Dorf (1988) Porous Wet Darkening & Index Matching
// ----------------------------------------------------------------------------

// Diffuse external Fresnel reflectance R_e(n) = 2 * int_0^1 R_F(mu, 1 -> n) * mu dmu.
inline float evalLeknerDorfExternalReflection( float nLiquid ) {
	using namespace optics_detail;
	const float n = oMax( nLiquid, 1.0f );
	if ( n <= 1.0001f ) {
		return 0.0f;
	}
	float sum = 0.0f;
	for ( uint32_t i = 0u; i < kOpticsGl8Count; ++i ) {
		const float mu = kOpticsGl8Nodes[i];
		sum += 2.0f * kOpticsGl8Weights[i] * mu * fresnelDielectricScalar( mu, 1.0f, n );
	}
	return oSaturate( sum );
}

// Exact Stern reciprocity diffuse internal TIR probability R_i(n) = 1 - (1 - R_e(n)) / n^2 in [0, 1).
inline float evalLeknerDorfInternalReflection( float nLiquid ) {
	using namespace optics_detail;
	const float n = oMax( nLiquid, 1.0f );
	if ( n <= 1.0001f ) {
		return 0.0f;
	}
	const float re = evalLeknerDorfExternalReflection( n );
	return oSaturate( 1.0f - ( 1.0f - re ) / ( n * n ) );
}

// Coupled Lekner & Dorf (1988) + Twomey et al. (1986) porous wet darkening:
// combines (a) grain-pore refractive index-matching forward-scattering shift as nLiquid -> substrateSolidIor
// and (b) exact diffuse multi-bounce TIR trapping R_wet = (1 - R_e) * (1 - R_i) * R_sub / (1 - R_i * R_sub).
// Mathematically guarantees 0 <= wet <= dry <= 1 and natural chroma elevation on colored substrates.
inline OpticsF3 evalLeknerDorfWetAlbedo( OpticsF3 dryAlbedo, float poreSaturation01, float porosity01,
										 float nLiquid, float substrateSolidIor ) {
	using namespace optics_detail;
	const OpticsF3 dry = oClamp3( dryAlbedo, 0.0f, 1.0f );
	const float sat = oSaturate( poreSaturation01 );
	const float por = oSaturate( porosity01 );
	const float nL = oMax( nLiquid, 1.0f );
	if ( sat <= 0.0f || nL <= 1.0001f ) {
		return dry;
	}

	const float re = evalLeknerDorfExternalReflection( nL );
	const float ri = oSaturate( 1.0f - ( 1.0f - re ) / ( nL * nL ) );

	// Refractive index-matching reduces grain-pore Fresnel contrast (Twomey et al. 1986),
	// shifting scattering forward and scaling effective K/S upward inside liquid-filled pores.
	const float nS = oMax( substrateSolidIor, 1.05f );
	const float relContrast = ( nS - nL ) / oMax( nS - 1.0f, 0.05f );
	const float indexMatch = oSaturate( 1.0f - relContrast * relContrast );
	const float ksScale = 1.0f + 2.2f * sat * por * indexMatch;

	const OpticsF3 dryKs = kubelkaMunkFromAlbedo( dry );
	const OpticsF3 rSub = makeF3( dry.x <= 0.0f ? 0.0f : kmReflectanceScalar( dryKs.x * ksScale, 1.0f ),
								  dry.y <= 0.0f ? 0.0f : kmReflectanceScalar( dryKs.y * ksScale, 1.0f ),
								  dry.z <= 0.0f ? 0.0f : kmReflectanceScalar( dryKs.z * ksScale, 1.0f ) );

	const float escapeFactor = ( 1.0f - re ) * ( 1.0f - ri );
	const OpticsF3 rTir = makeF3( ( escapeFactor * rSub.x ) / oMax( 1.0f - ri * rSub.x, 1e-5f ),
								  ( escapeFactor * rSub.y ) / oMax( 1.0f - ri * rSub.y, 1e-5f ),
								  ( escapeFactor * rSub.z ) / oMax( 1.0f - ri * rSub.z, 1e-5f ) );

	const OpticsF3 wet = oMix3( dry, rTir, sat );
	return makeF3( oClamp( wet.x, 0.0f, dry.x ), oClamp( wet.y, 0.0f, dry.y ), oClamp( wet.z, 0.0f, dry.z ) );
}

// Mixes porous substrate (K_sub, S_sub=1) with adsorbed dye/pigment (c*stainK, c*stainS) via Duncan's
// Kubelka-Munk law, then applies Lekner-Dorf wet darkening when poreFill01 > 0.
inline OpticsF3 evalPorousStainAlbedo( OpticsF3 drySubstrateAlbedo, OpticsF3 stainK, OpticsF3 stainS,
									   float stainConcentration, float poreFill01, float nLiquid,
									   float porosity01 ) {
	using namespace optics_detail;
	const OpticsF3 dryBase = oClamp3( drySubstrateAlbedo, 0.0f, 1.0f );
	const float c = oMax( stainConcentration, 0.0f );
	OpticsF3 dryStained = dryBase;
	if ( c > 0.0f ) {
		const OpticsF3 kSub = kubelkaMunkFromAlbedo( dryBase );
		const OpticsF3 kAdd = oMax3( stainK, 0.0f );
		const OpticsF3 sAdd = oMax3( stainS, 0.0f );
		const OpticsF3 kMix = makeF3( kSub.x + c * kAdd.x, kSub.y + c * kAdd.y, kSub.z + c * kAdd.z );
		const OpticsF3 sMix = makeF3( 1.0f + c * sAdd.x, 1.0f + c * sAdd.y, 1.0f + c * sAdd.z );
		dryStained = kubelkaMunkReflectance( kMix, sMix );
	}
	return evalLeknerDorfWetAlbedo( dryStained, poreFill01, porosity01, nLiquid, 1.52f );
}

// ----------------------------------------------------------------------------
// 6. Bremmer et al. (2011) Biphasic Hemoglobin Oxidation & Fibrin Coagulation
// ----------------------------------------------------------------------------

// Evaluates mass-conserving HbO2 -> met-Hb -> hemichrome derivative fractions (sum == 1.0)
// and fibrin coagulation gel fraction over ageSec at temperature tempC and relativeHumidity01:
//   - HbO2 -> met-Hb is biphasic & temperature-coupled (Q10 = 2.8), independent of RH (Bremmer 2011)
//   - met-Hb -> hemichrome accelerates strongly with relative humidity & temperature
//   - Fibrin gelation follows Avrami polymerization kinetics (~2-12 min, temperature-coupled)
inline HemoglobinFractions evalHemoglobinAging( float ageSec, float tempC, float relativeHumidity01 ) {
	using namespace optics_detail;
	const float tSec = oMax( ageSec, 0.0f );
	const float tHr = tSec * ( 1.0f / 3600.0f );
	const float tC = oClamp( tempC, -20.0f, 60.0f );
	const float rh = oSaturate( relativeHumidity01 );

	// Frozen blood below 0 C sharply suppresses aqueous auto-oxidation.
	const float freezeScale = ( tC < 0.0f ) ? 0.05f : 1.0f;
	// ln(2.8) / 10 = 0.10296194 K^-1, ln(2.0) / 10 = 0.06931472 K^-1 (ref T = 22 C).
	const float fTempOx = oExp( 0.10296194f * ( tC - 22.0f ) ) * freezeScale;
	const float fTempDenat = oExp( 0.06931472f * ( tC - 22.0f ) ) * freezeScale;

	const float wFast = 0.52f;
	const float wSlow = 0.48f;
	const float k1Fast = 0.35f * fTempOx;
	const float k1Slow = 0.028f * fTempOx;
	const float k2 = 0.055f * fTempDenat * ( 0.15f + 1.85f * oPowPos( rh, 1.5f ) );

	const float e1Fast = oExp( -k1Fast * tHr );
	const float e1Slow = oExp( -k1Slow * tHr );
	const float e2 = oExp( -k2 * tHr );

	float hbo2 = wFast * e1Fast + wSlow * e1Slow;
	float metHb = oMax( 0.0f, batemanMetHb( wFast, k1Fast, k2, tHr, e1Fast, e2 ) +
								  batemanMetHb( wSlow, k1Slow, k2, tHr, e1Slow, e2 ) );
	float hc = oMax( 0.0f, 1.0f - hbo2 - metHb );
	const float invSum = 1.0f / oMax( hbo2 + metHb + hc, 1e-6f );
	hbo2 *= invSum;
	metHb *= invSum;
	hc *= invSum;

	const float fTempClot =
		oClamp( 0.20f + 0.80f * oSaturate( ( tC + 5.0f ) * ( 1.0f / 42.0f ) ), 0.15f, 1.15f );
	const float tau = tSec * fTempClot * ( 1.0f / 300.0f );
	const float gel = 1.0f - oExp( -tau * tau );

	return HemoglobinFractions{ hbo2, metHb, hc, oSaturate( gel ) };
}

// Effective Beer-Lambert RGB absorption sigma_a [1/m] from hemoglobin derivative fractions & hematocrit
// (Prahl 1999 / Zijlstra et al. 2000 / Bremmer et al. 2011; reference physiological hematocrit = 0.45).
inline OpticsF3 evalHemoglobinSigmaRgb( HemoglobinFractions f, float hematocrit01 ) {
	using namespace optics_detail;
	const float hScale = oClamp( hematocrit01, 0.05f, 0.85f ) * ( 1.0f / 0.45f );
	const float wO2 = oMax( f.hbo2, 0.0f );
	const float wMet = oMax( f.metHb, 0.0f );
	const float wHc = oMax( f.hemichrome, 0.0f );

	// Band-integrated molar absorption scaled to whole blood [1/m]:
	//   HbO2: bright arterial crimson (low 630 nm red absorption, strong Q/Soret G+B absorption)
	//   met-Hb: ~10x red absorption surge (630 nm peak) -> dark burgundy
	//   hemichrome: broadband elevation -> dark brown / near-black crust
	const float sR = wO2 * 320.0f + wMet * 3100.0f + wHc * 6400.0f;
	const float sG = wO2 * 11500.0f + wMet * 8200.0f + wHc * 12800.0f;
	const float sB = wO2 * 18500.0f + wMet * 15500.0f + wHc * 19200.0f;
	return makeF3( sR * hScale, sG * hScale, sB * hScale );
}

} // namespace optics
} // namespace color
} // namespace engine

#undef ORRA_OPTICS_CONST
#undef ORRA_OPTICS_THREAD

#endif
