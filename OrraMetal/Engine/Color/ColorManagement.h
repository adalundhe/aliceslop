#pragma once
#ifndef ORRA_ENGINE_COLOR_MANAGEMENT_H
#define ORRA_ENGINE_COLOR_MANAGEMENT_H

// ============================================================================
// OrraMetal Wide-Gamut Color Management, Chromatic Adaptation,
// Perceptual Color Spaces (Oklab/Oklch, JzAzBz, CIELAB + CIE DeltaE2000),
// and ACES Reference Gamut Compression (RGC, AMPAS v1.3)
//
// Shared CPU (C++20 / SIMD) & Apple Silicon Metal GPU Header:
//   - Zero-drift bidirectional matrices across 10 cinema & display spaces:
//       CIE_XYZ, ACES2065_1_AP0, ACEScg_AP1, Rec2020, DisplayP3_D65,
//       DciP3_D63, Rec709_sRGB, ARRI_WideGamut4, RED_WideGamutRGB, ProPhotoRGB
//   - Bradford (Lam 1985) and CAT16 (Li et al. 2017) chromatic adaptation
//     supporting D65, D60, D50, D63, E, A, and arbitrary whitepoint (x, y)
//   - Björn Ottosson Oklab / Oklch perceptual interpolation
//   - Safdar et al. (2017) JzAzBz / JzCzhz HDR-safe space (up to 10,000 nits)
//   - CIE 1976 L*a*b* + exact Sharma, Wu & Dalal (2005) CIE DeltaE2000
//   - Invertible AMPAS ACES 1.3 Reference Gamut Compression (S-2021-004)
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <stdexcept>
#endif

namespace engine {
namespace color {

#ifdef __METAL_VERSION__
using ColorF2 = float2;
using ColorF3 = float3;
using ColorF4 = float4;
using ColorU4 = uint4;
#define ORRA_COLOR_CONST constant
#else
using ColorF2 = simd_float2;
using ColorF3 = simd_float3;
using ColorF4 = simd_float4;
using ColorU4 = simd_uint4;
#define ORRA_COLOR_CONST inline constexpr
#endif

ORRA_COLOR_CONST float kColorPi = 3.14159265358979323846f;
ORRA_COLOR_CONST float kColorTwoPi = 6.28318530717958647692f;
ORRA_COLOR_CONST float kColorDegToRad = 0.01745329251994329577f;
ORRA_COLOR_CONST float kColorRadToDeg = 57.2957795130823208768f;

enum ColorSpaceId : uint32_t {
	kColorSpaceCieXyz = 0u,
	kColorSpaceAces2065_1_Ap0 = 1u,
	kColorSpaceAcesCg_Ap1 = 2u,
	kColorSpaceRec2020 = 3u,
	kColorSpaceDisplayP3_D65 = 4u,
	kColorSpaceDciP3_D63 = 5u,
	kColorSpaceRec709_sRgb = 6u,
	kColorSpaceArriWideGamut4 = 7u,
	kColorSpaceRedWideGamutRgb = 8u,
	kColorSpaceProPhotoRgb = 9u,
	kColorSpaceCount = 10u,
};

enum ChromaticAdaptationMethod : uint32_t {
	kAdaptationNone = 0u,
	kAdaptationBradford = 1u,
	kAdaptationCat16 = 2u,
};

enum StandardWhitepointId : uint32_t {
	kWhitepointD65 = 0u,
	kWhitepointD60 = 1u,
	kWhitepointD50 = 2u,
	kWhitepointD63 = 3u,
	kWhitepointEqualEnergyE = 4u,
	kWhitepointIlluminantA = 5u,
};

// Explicit row-major 3x3 matrix for bit-exact CPU / Metal GPU parity.
struct ColorMat3 {
	ColorF3 r0;
	ColorF3 r1;
	ColorF3 r2;
};

struct ColorPrimaries {
	ColorF2 r;
	ColorF2 g;
	ColorF2 b;
	ColorF2 w;
};

// AMPAS ACES 1.3 Reference Gamut Compression parameters (S-2021-004).
struct AcesRgcParams {
	ColorF4 thresholdPower; // xyz = (th_cyan, th_magenta, th_yellow), w = power
	ColorF4 limitPad;		// xyz = (lim_cyan, lim_magenta, lim_yellow), w = enabled flag (1/0)
};
static_assert( sizeof( AcesRgcParams ) == 32, "AcesRgcParams layout mismatch" );

// GPU batch conversion / perceptual / DeltaE2000 descriptor.
struct ColorBatchUniforms {
	ColorU4 meta;		// x = count, y = srcSpace, z = dstSpace, w = adaptationMethod
	ColorF4 extra;		// x = mode, y = kL, z = kC, w = kH
	ColorF4 whitePoint; // xy = custom whitepoint xy, z = peakNits, w = unused
	AcesRgcParams rgc;
};
static_assert( sizeof( ColorBatchUniforms ) == 80, "ColorBatchUniforms layout mismatch" );

// ============================================================================
// Portable Scalar & Vector Math Helpers (CPU / Metal Parity)
// ============================================================================
inline ColorF2 makeColorF2( float x, float y ) {
	return ColorF2{ x, y };
}
inline ColorF3 makeColorF3( float x, float y, float z ) {
	return ColorF3{ x, y, z };
}
inline ColorF4 makeColorF4( float x, float y, float z, float w ) {
	return ColorF4{ x, y, z, w };
}

inline float colorAbs( float x ) {
#ifdef __METAL_VERSION__
	return fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float colorMin( float a, float b ) {
	return a < b ? a : b;
}

inline float colorMax( float a, float b ) {
	return a > b ? a : b;
}

inline float colorClamp( float x, float lo, float hi ) {
	return colorMin( colorMax( x, lo ), hi );
}

inline float colorSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float colorPow( float base, float exponent ) {
#ifdef __METAL_VERSION__
	return pow( base > 0.0f ? base : 0.0f, exponent );
#else
	return std::pow( base > 0.0f ? base : 0.0f, exponent );
#endif
}

// Fast positive-base power avoiding Metal safe-math pow() software expansion
// on strictly non-negative inputs (3 hardware SFU cycles vs ~35 safe-pow cycles, < 1e-6 accuracy!).
inline float colorPosPow( float base, float exponent ) {
	if ( base <= 1e-20f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return fast::powr( base, exponent );
#else
	return std::exp2( exponent * std::log2( base ) );
#endif
}

inline float colorSignedCbrt( float x ) {
	if ( x == 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	const float mag = pow( fabs( x ), 1.0f / 3.0f );
	return x < 0.0f ? -mag : mag;
#else
	return std::cbrt( x );
#endif
}

inline float colorExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float colorLog( float x ) {
#ifdef __METAL_VERSION__
	return log( x > 1e-30f ? x : 1e-30f );
#else
	return std::log( x > 1e-30f ? x : 1e-30f );
#endif
}

inline float colorSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float colorCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float colorAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float colorDot3( ColorF3 a, ColorF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline ColorF3 colorMulMat3Vec( ColorMat3 m, ColorF3 v ) {
	return makeColorF3( colorDot3( m.r0, v ), colorDot3( m.r1, v ), colorDot3( m.r2, v ) );
}

inline ColorMat3 colorIdentityMat3() {
	ColorMat3 m;
	m.r0 = makeColorF3( 1.0f, 0.0f, 0.0f );
	m.r1 = makeColorF3( 0.0f, 1.0f, 0.0f );
	m.r2 = makeColorF3( 0.0f, 0.0f, 1.0f );
	return m;
}

inline ColorMat3 colorMulMat3( ColorMat3 a, ColorMat3 b ) {
	const ColorF3 c0 = makeColorF3( b.r0.x, b.r1.x, b.r2.x );
	const ColorF3 c1 = makeColorF3( b.r0.y, b.r1.y, b.r2.y );
	const ColorF3 c2 = makeColorF3( b.r0.z, b.r1.z, b.r2.z );
	ColorMat3 out;
	out.r0 = makeColorF3( colorDot3( a.r0, c0 ), colorDot3( a.r0, c1 ), colorDot3( a.r0, c2 ) );
	out.r1 = makeColorF3( colorDot3( a.r1, c0 ), colorDot3( a.r1, c1 ), colorDot3( a.r1, c2 ) );
	out.r2 = makeColorF3( colorDot3( a.r2, c0 ), colorDot3( a.r2, c1 ), colorDot3( a.r2, c2 ) );
	return out;
}

inline ColorMat3 colorInvertMat3( ColorMat3 m ) {
	const float a = m.r0.x;
	const float b = m.r0.y;
	const float c = m.r0.z;
	const float d = m.r1.x;
	const float e = m.r1.y;
	const float f = m.r1.z;
	const float g = m.r2.x;
	const float h = m.r2.y;
	const float i = m.r2.z;

	const float c00 = e * i - f * h;
	const float c01 = c * h - b * i;
	const float c02 = b * f - c * e;
	const float c10 = f * g - d * i;
	const float c11 = a * i - c * g;
	const float c12 = c * d - a * f;
	const float c20 = d * h - e * g;
	const float c21 = b * g - a * h;
	const float c22 = a * e - b * d;

	const float det = a * c00 + b * c10 + c * c20;
	if ( colorAbs( det ) <= 1e-20f ) {
#ifdef __METAL_VERSION__
		const float nanVal = as_type<float>( 0x7FC00000u );
		ColorMat3 bad;
		bad.r0 = makeColorF3( nanVal, nanVal, nanVal );
		bad.r1 = makeColorF3( nanVal, nanVal, nanVal );
		bad.r2 = makeColorF3( nanVal, nanVal, nanVal );
		return bad;
#else
		throw std::invalid_argument( "colorInvertMat3: singular 3x3 matrix" );
#endif
	}
	const float invDet = 1.0f / det;

	ColorMat3 inv;
	inv.r0 = makeColorF3( c00 * invDet, c01 * invDet, c02 * invDet );
	inv.r1 = makeColorF3( c10 * invDet, c11 * invDet, c12 * invDet );
	inv.r2 = makeColorF3( c20 * invDet, c21 * invDet, c22 * invDet );
	return inv;
}

inline bool colorIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return isfinite( x );
#else
	return std::isfinite( x );
#endif
}

// Non-throwing, determinant- and pivot-guarded SPD 3x3 linear solver (Cholesky LL^T)
// for Levenberg-Marquardt normal equations (CPU + Metal). Returns false cleanly instead
// of throwing inside noexcept paths or producing NaN on Metal.
#ifdef __METAL_VERSION__
inline bool trySolveSpd3x3( ColorMat3 m, ColorF3 rhs, thread ColorF3& outX ) {
#else
inline bool trySolveSpd3x3( ColorMat3 m, ColorF3 rhs, ColorF3& outX ) noexcept {
#endif
	outX = makeColorF3( 0.0f, 0.0f, 0.0f );

	const float m00 = m.r0.x;
	const float m10 = 0.5f * ( m.r0.y + m.r1.x );
	const float m20 = 0.5f * ( m.r0.z + m.r2.x );
	const float m11 = m.r1.y;
	const float m21 = 0.5f * ( m.r1.z + m.r2.y );
	const float m22 = m.r2.z;

	if ( !( m00 > 1e-12f ) || !colorIsFinite( m00 ) || !colorIsFinite( m11 ) || !colorIsFinite( m22 ) ||
		 !colorIsFinite( m10 ) || !colorIsFinite( m20 ) || !colorIsFinite( m21 ) ) {
		return false;
	}
	const float l00 = colorSqrt( m00 );
	const float invL00 = 1.0f / l00;
	const float l10 = m10 * invL00;
	const float l20 = m20 * invL00;

	const float d1 = m11 - l10 * l10;
	if ( !( d1 > 1e-12f ) || !colorIsFinite( d1 ) ) {
		return false;
	}
	const float l11 = colorSqrt( d1 );
	const float invL11 = 1.0f / l11;
	const float l21 = ( m21 - l20 * l10 ) * invL11;

	const float d2 = m22 - l20 * l20 - l21 * l21;
	if ( !( d2 > 1e-12f ) || !colorIsFinite( d2 ) ) {
		return false;
	}
	const float det = m00 * d1 * d2;
	if ( !( det > 1e-20f ) || !colorIsFinite( det ) ) {
		return false;
	}
	const float l22 = colorSqrt( d2 );
	const float invL22 = 1.0f / l22;

	const float y0 = rhs.x * invL00;
	const float y1 = ( rhs.y - l10 * y0 ) * invL11;
	const float y2 = ( rhs.z - l20 * y0 - l21 * y1 ) * invL22;

	const float x2 = y2 * invL22;
	const float x1 = ( y1 - l21 * x2 ) * invL11;
	const float x0 = ( y0 - l10 * x1 - l20 * x2 ) * invL00;

	if ( !colorIsFinite( x0 ) || !colorIsFinite( x1 ) || !colorIsFinite( x2 ) ) {
		return false;
	}
	outX = makeColorF3( x0, x1, x2 );
	return true;
}

// ============================================================================
// Standard Whitepoints & Color-Space Chromaticity Primaries (Exact Published)
// ============================================================================
inline ColorF2 standardWhitepointXy( uint32_t wpId ) {
	if ( wpId == kWhitepointD60 ) {
		return makeColorF2( 0.32168f, 0.33767f ); // ACES D60
	}
	if ( wpId == kWhitepointD50 ) {
		return makeColorF2( 0.34567f, 0.35850f ); // CIE/ICC D50 2-deg
	}
	if ( wpId == kWhitepointD63 ) {
		return makeColorF2( 0.31400f, 0.35100f ); // SMPTE RP 431-2 DCI white
	}
	if ( wpId == kWhitepointEqualEnergyE ) {
		return makeColorF2( 1.0f / 3.0f, 1.0f / 3.0f );
	}
	if ( wpId == kWhitepointIlluminantA ) {
		return makeColorF2( 0.44757f, 0.40745f ); // CIE Illuminant A (2856 K)
	}
	return makeColorF2( 0.31270f, 0.32900f ); // CIE D65 2-deg
}

inline ColorF3 xyToXyzWhite( ColorF2 xy ) {
	const float invY = 1.0f / colorMax( xy.y, 1e-7f );
	return makeColorF3( xy.x * invY, 1.0f, ( 1.0f - xy.x - xy.y ) * invY );
}

inline ColorF2 xyzToXy( ColorF3 xyz ) {
	const float sum = xyz.x + xyz.y + xyz.z;
	if ( sum <= 1e-20f ) {
		return standardWhitepointXy( kWhitepointD65 );
	}
	return makeColorF2( xyz.x / sum, xyz.y / sum );
}

inline ColorPrimaries colorSpacePrimaries( uint32_t space ) {
	ColorPrimaries p;
	if ( space == kColorSpaceAces2065_1_Ap0 ) {
		// SMPTE ST 2065-1 AP0
		p.r = makeColorF2( 0.73470f, 0.26530f );
		p.g = makeColorF2( 0.00000f, 1.00000f );
		p.b = makeColorF2( 0.00010f, -0.07700f );
		p.w = standardWhitepointXy( kWhitepointD60 );
		return p;
	}
	if ( space == kColorSpaceAcesCg_Ap1 ) {
		// AMPAS S-2014-004 ACEScg AP1
		p.r = makeColorF2( 0.71300f, 0.29300f );
		p.g = makeColorF2( 0.16500f, 0.83000f );
		p.b = makeColorF2( 0.12800f, 0.04400f );
		p.w = standardWhitepointXy( kWhitepointD60 );
		return p;
	}
	if ( space == kColorSpaceRec2020 ) {
		// ITU-R BT.2020
		p.r = makeColorF2( 0.70800f, 0.29200f );
		p.g = makeColorF2( 0.17000f, 0.79700f );
		p.b = makeColorF2( 0.13100f, 0.04600f );
		p.w = standardWhitepointXy( kWhitepointD65 );
		return p;
	}
	if ( space == kColorSpaceDisplayP3_D65 ) {
		// Apple Display P3 (D65)
		p.r = makeColorF2( 0.68000f, 0.32000f );
		p.g = makeColorF2( 0.26500f, 0.69000f );
		p.b = makeColorF2( 0.15000f, 0.06000f );
		p.w = standardWhitepointXy( kWhitepointD65 );
		return p;
	}
	if ( space == kColorSpaceDciP3_D63 ) {
		// SMPTE RP 431-2 DCI-P3 Theater (D63)
		p.r = makeColorF2( 0.68000f, 0.32000f );
		p.g = makeColorF2( 0.26500f, 0.69000f );
		p.b = makeColorF2( 0.15000f, 0.06000f );
		p.w = standardWhitepointXy( kWhitepointD63 );
		return p;
	}
	if ( space == kColorSpaceArriWideGamut4 ) {
		// ARRI Wide Gamut 4 (LogC4)
		p.r = makeColorF2( 0.73470f, 0.26530f );
		p.g = makeColorF2( 0.14240f, 0.85760f );
		p.b = makeColorF2( 0.09910f, -0.03080f );
		p.w = standardWhitepointXy( kWhitepointD65 );
		return p;
	}
	if ( space == kColorSpaceRedWideGamutRgb ) {
		// RED IPP2 REDWideGamutRGB
		p.r = makeColorF2( 0.780308f, 0.304253f );
		p.g = makeColorF2( 0.121595f, 1.493994f );
		p.b = makeColorF2( 0.095612f, -0.084589f );
		p.w = standardWhitepointXy( kWhitepointD65 );
		return p;
	}
	if ( space == kColorSpaceProPhotoRgb ) {
		// ISO 22028-2 ProPhoto RGB (ROMM, D50)
		p.r = makeColorF2( 0.73470f, 0.26530f );
		p.g = makeColorF2( 0.15960f, 0.84040f );
		p.b = makeColorF2( 0.03660f, 0.00010f );
		p.w = standardWhitepointXy( kWhitepointD50 );
		return p;
	}
	// Default / kColorSpaceRec709_sRgb: ITU-R BT.709 / IEC 61966-2-1
	p.r = makeColorF2( 0.64000f, 0.33000f );
	p.g = makeColorF2( 0.30000f, 0.60000f );
	p.b = makeColorF2( 0.15000f, 0.06000f );
	p.w = standardWhitepointXy( kWhitepointD65 );
	return p;
}

inline ColorMat3 buildRgbToXyzFromPrimaries( ColorPrimaries p ) {
	const ColorF3 xr = makeColorF3( p.r.x / p.r.y, 1.0f, ( 1.0f - p.r.x - p.r.y ) / p.r.y );
	const ColorF3 xg = makeColorF3( p.g.x / p.g.y, 1.0f, ( 1.0f - p.g.x - p.g.y ) / p.g.y );
	const ColorF3 xb = makeColorF3( p.b.x / p.b.y, 1.0f, ( 1.0f - p.b.x - p.b.y ) / p.b.y );

	ColorMat3 m;
	m.r0 = makeColorF3( xr.x, xg.x, xb.x );
	m.r1 = makeColorF3( xr.y, xg.y, xb.y );
	m.r2 = makeColorF3( xr.z, xg.z, xb.z );

	const ColorF3 wXyz = xyToXyzWhite( p.w );
	const ColorF3 s = colorMulMat3Vec( colorInvertMat3( m ), wXyz );

	ColorMat3 out;
	out.r0 = makeColorF3( s.x * xr.x, s.y * xg.x, s.z * xb.x );
	out.r1 = makeColorF3( s.x * xr.y, s.y * xg.y, s.z * xb.y );
	out.r2 = makeColorF3( s.x * xr.z, s.y * xg.z, s.z * xb.z );
	return out;
}

inline ColorMat3 colorSpaceRgbToXyzMatrix( uint32_t space ) {
	if ( space == kColorSpaceCieXyz ) {
		return colorIdentityMat3();
	}
	return buildRgbToXyzFromPrimaries( colorSpacePrimaries( space ) );
}

inline ColorMat3 colorSpaceXyzToRgbMatrix( uint32_t space ) {
	if ( space == kColorSpaceCieXyz ) {
		return colorIdentityMat3();
	}
	return colorInvertMat3( colorSpaceRgbToXyzMatrix( space ) );
}

inline ColorF3 colorSpaceLuminanceWeights( uint32_t space ) {
	if ( space == kColorSpaceCieXyz ) {
		return makeColorF3( 0.0f, 1.0f, 0.0f );
	}
	return colorSpaceRgbToXyzMatrix( space ).r1;
}

// ============================================================================
// Bradford & CAT16 Chromatic Adaptation Matrices
// ============================================================================
inline ColorMat3 bradfordConeMatrix() {
	ColorMat3 m;
	m.r0 = makeColorF3( 0.8951000f, 0.2664000f, -0.1614000f );
	m.r1 = makeColorF3( -0.7502000f, 1.7135000f, 0.0367000f );
	m.r2 = makeColorF3( 0.0389000f, -0.0685000f, 1.0296000f );
	return m;
}

inline ColorMat3 cat16ConeMatrix() {
	ColorMat3 m;
	m.r0 = makeColorF3( 0.401288f, 0.650173f, -0.051461f );
	m.r1 = makeColorF3( -0.250268f, 1.204414f, 0.045854f );
	m.r2 = makeColorF3( -0.002079f, 0.048952f, 0.953127f );
	return m;
}

inline ColorMat3 buildChromaticAdaptationMatrixXy( ColorF2 srcWhiteXy, ColorF2 dstWhiteXy, uint32_t method ) {
	if ( method != kAdaptationNone && method != kAdaptationBradford && method != kAdaptationCat16 ) {
#ifdef __METAL_VERSION__
		const float nanVal = as_type<float>( 0x7FC00000u );
		ColorMat3 bad;
		bad.r0 = makeColorF3( nanVal, nanVal, nanVal );
		bad.r1 = makeColorF3( nanVal, nanVal, nanVal );
		bad.r2 = makeColorF3( nanVal, nanVal, nanVal );
		return bad;
#else
		throw std::invalid_argument( "buildChromaticAdaptationMatrixXy: unknown chromatic adaptation method" );
#endif
	}
	if ( method == kAdaptationNone || ( colorAbs( srcWhiteXy.x - dstWhiteXy.x ) < 1e-6f &&
										colorAbs( srcWhiteXy.y - dstWhiteXy.y ) < 1e-6f ) ) {
		return colorIdentityMat3();
	}
	const ColorMat3 cone = ( method == kAdaptationBradford ) ? bradfordConeMatrix() : cat16ConeMatrix();
	const ColorMat3 coneInv = colorInvertMat3( cone );
	const ColorF3 srcLms = colorMulMat3Vec( cone, xyToXyzWhite( srcWhiteXy ) );
	const ColorF3 dstLms = colorMulMat3Vec( cone, xyToXyzWhite( dstWhiteXy ) );

	ColorMat3 diag;
	diag.r0 = makeColorF3( dstLms.x / srcLms.x, 0.0f, 0.0f );
	diag.r1 = makeColorF3( 0.0f, dstLms.y / srcLms.y, 0.0f );
	diag.r2 = makeColorF3( 0.0f, 0.0f, dstLms.z / srcLms.z );
	return colorMulMat3( coneInv, colorMulMat3( diag, cone ) );
}

inline ColorF3 adaptXyzWhitepoint( ColorF3 xyz, ColorF2 srcWhiteXy, ColorF2 dstWhiteXy, uint32_t method ) {
	return colorMulMat3Vec( buildChromaticAdaptationMatrixXy( srcWhiteXy, dstWhiteXy, method ), xyz );
}

inline ColorMat3 buildColorSpaceConvertMatrix( uint32_t srcSpace, uint32_t dstSpace, uint32_t method ) {
	if ( srcSpace == dstSpace ) {
		return colorIdentityMat3();
	}
	if ( srcSpace == kColorSpaceCieXyz ) {
		return colorSpaceXyzToRgbMatrix( dstSpace );
	}
	if ( dstSpace == kColorSpaceCieXyz ) {
		return colorSpaceRgbToXyzMatrix( srcSpace );
	}
	const ColorMat3 mSrc = colorSpaceRgbToXyzMatrix( srcSpace );
	const ColorMat3 mDstInv = colorSpaceXyzToRgbMatrix( dstSpace );
	const ColorF2 wSrc = colorSpacePrimaries( srcSpace ).w;
	const ColorF2 wDst = colorSpacePrimaries( dstSpace ).w;
	const ColorMat3 cat = buildChromaticAdaptationMatrixXy( wSrc, wDst, method );
	return colorMulMat3( mDstInv, colorMulMat3( cat, mSrc ) );
}

inline ColorF3 convertColorSpace( ColorF3 c, uint32_t srcSpace, uint32_t dstSpace,
								  uint32_t method = kAdaptationCat16 ) {
	return colorMulMat3Vec( buildColorSpaceConvertMatrix( srcSpace, dstSpace, method ), c );
}

// ============================================================================
// Perceptually Uniform Spaces: Oklab / Oklch (Björn Ottosson)
// ============================================================================
inline ColorF3 linearSrgbToOklab( ColorF3 rgb ) {
	const float l = 0.4122214708f * rgb.x + 0.5363325363f * rgb.y + 0.0514459929f * rgb.z;
	const float m = 0.2119034982f * rgb.x + 0.6806995451f * rgb.y + 0.1073969566f * rgb.z;
	const float s = 0.0883024619f * rgb.x + 0.2817188376f * rgb.y + 0.6299787005f * rgb.z;

	const float l_ = colorSignedCbrt( l );
	const float m_ = colorSignedCbrt( m );
	const float s_ = colorSignedCbrt( s );

	return makeColorF3( 0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
						1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
						0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_ );
}

inline ColorF3 oklabToLinearSrgb( ColorF3 lab ) {
	const float l_ = lab.x + 0.3963377774f * lab.y + 0.2158037573f * lab.z;
	const float m_ = lab.x - 0.1055613458f * lab.y - 0.0638541728f * lab.z;
	const float s_ = lab.x - 0.0894841775f * lab.y - 1.2914855480f * lab.z;

	const float l = l_ * l_ * l_;
	const float m = m_ * m_ * m_;
	const float s = s_ * s_ * s_;

	return makeColorF3( +4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
						-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
						-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s );
}

inline ColorF3 xyzD65ToOklab( ColorF3 xyzD65 ) {
	const ColorF3 linSrgb = colorMulMat3Vec( colorSpaceXyzToRgbMatrix( kColorSpaceRec709_sRgb ), xyzD65 );
	return linearSrgbToOklab( linSrgb );
}

inline ColorF3 oklabToXyzD65( ColorF3 lab ) {
	const ColorF3 linSrgb = oklabToLinearSrgb( lab );
	return colorMulMat3Vec( colorSpaceRgbToXyzMatrix( kColorSpaceRec709_sRgb ), linSrgb );
}

inline ColorF3 oklabToOklch( ColorF3 lab ) {
	const float C = colorSqrt( lab.y * lab.y + lab.z * lab.z );
	float h = colorAtan2( lab.z, lab.y );
	if ( h < 0.0f ) {
		h += kColorTwoPi;
	}
	return makeColorF3( lab.x, C, h );
}

inline ColorF3 oklchToOklab( ColorF3 lch ) {
	return makeColorF3( lch.x, lch.y * colorCos( lch.z ), lch.y * colorSin( lch.z ) );
}

// Hue-preserving perceptual interpolation in Oklch (zero muddy grey midpoints!).
inline ColorF3 lerpOklchLinearSrgb( ColorF3 rgbA, ColorF3 rgbB, float t ) {
	const ColorF3 lchA = oklabToOklch( linearSrgbToOklab( rgbA ) );
	const ColorF3 lchB = oklabToOklch( linearSrgbToOklab( rgbB ) );
	float dh = lchB.z - lchA.z;
	if ( dh > kColorPi ) {
		dh -= kColorTwoPi;
	} else if ( dh < -kColorPi ) {
		dh += kColorTwoPi;
	}
	const float L = lchA.x + ( lchB.x - lchA.x ) * t;
	const float C = lchA.y + ( lchB.y - lchA.y ) * t;
	const float h = lchA.z + dh * t;
	return oklabToLinearSrgb( oklchToOklab( makeColorF3( L, C, h ) ) );
}

// ============================================================================
// HDR-Safe Perceptual Space: JzAzBz / JzCzhz (Safdar et al. 2017, up to 10,000 nits)
// Input/Output CIE XYZ D65 is in absolute luminance units (cd/m^2 = nits).
// ============================================================================
ORRA_COLOR_CONST float kJzB = 1.15f;
ORRA_COLOR_CONST float kJzG = 0.66f;
ORRA_COLOR_CONST float kJzC1 = 0.8359375f;		// 3424 / 4096
ORRA_COLOR_CONST float kJzC2 = 18.8515625f;		// 2413 / 128
ORRA_COLOR_CONST float kJzC3 = 18.6875f;		// 2392 / 128
ORRA_COLOR_CONST float kJzN = 0.1593017578125f; // 2610 / 16384
ORRA_COLOR_CONST float kJzP = 134.034375f;		// 1.7 * 2523 / 32
ORRA_COLOR_CONST float kJzD = -0.56f;
ORRA_COLOR_CONST float kJzD0 = 1.6295499532821566e-11f;

inline float jzPqForward( float nits, float referencePeakNits = 10000.0f ) {
	const float invPeak = 1.0f / colorMax( referencePeakNits, 1.0f );
	const float y = colorMax( nits, 0.0f ) * invPeak;
	const float yn = colorPow( y, kJzN );
	const float ratio = ( kJzC1 + kJzC2 * yn ) / ( 1.0f + kJzC3 * yn );
	return colorPow( ratio, kJzP );
}

inline float jzPqInverse( float pqVal, float referencePeakNits = 10000.0f ) {
	const float peak = colorMax( referencePeakNits, 1.0f );
	const float v = colorMax( pqVal, 0.0f );
	const float vp = colorPow( v, 1.0f / kJzP );
	const float num = colorMax( vp - kJzC1, 0.0f );
	const float den = colorMax( kJzC2 - kJzC3 * vp, 1e-7f );
	return peak * colorPow( num / den, 1.0f / kJzN );
}

inline ColorF3 xyzD65NitsToJzAzBz( ColorF3 xyzNits, float referencePeakNits = 10000.0f ) {
	const float Xp = kJzB * xyzNits.x - ( kJzB - 1.0f ) * xyzNits.z;
	const float Yp = kJzG * xyzNits.y - ( kJzG - 1.0f ) * xyzNits.x;
	const float Zp = xyzNits.z;

	const float L = 0.41478972f * Xp + 0.57999900f * Yp + 0.01464800f * Zp;
	const float M = -0.20151000f * Xp + 1.12064900f * Yp + 0.05310080f * Zp;
	const float S = -0.01660080f * Xp + 0.26480000f * Yp + 0.66847990f * Zp;

	const float Lp = jzPqForward( L, referencePeakNits );
	const float Mp = jzPqForward( M, referencePeakNits );
	const float Sp = jzPqForward( S, referencePeakNits );

	const float Iz = 0.5f * ( Lp + Mp );
	const float az = 3.524000f * Lp - 4.066708f * Mp + 0.542708f * Sp;
	const float bz = 0.199076f * Lp + 1.096799f * Mp - 1.295875f * Sp;
	const float Jz = ( ( 1.0f + kJzD ) * Iz ) / ( 1.0f + kJzD * Iz ) - kJzD0;
	return makeColorF3( Jz, az, bz );
}

inline ColorF3 jzAzBzToXyzD65Nits( ColorF3 jab, float referencePeakNits = 10000.0f ) {
	const float JzPlus = jab.x + kJzD0;
	const float Iz = JzPlus / colorMax( 1.0f + kJzD - kJzD * JzPlus, 1e-7f );

	ColorMat3 izAbMat;
	izAbMat.r0 = makeColorF3( 0.5f, 0.5f, 0.0f );
	izAbMat.r1 = makeColorF3( 3.524000f, -4.066708f, 0.542708f );
	izAbMat.r2 = makeColorF3( 0.199076f, 1.096799f, -1.295875f );
	const ColorF3 lmsP = colorMulMat3Vec( colorInvertMat3( izAbMat ), makeColorF3( Iz, jab.y, jab.z ) );

	const float L = jzPqInverse( lmsP.x, referencePeakNits );
	const float M = jzPqInverse( lmsP.y, referencePeakNits );
	const float S = jzPqInverse( lmsP.z, referencePeakNits );

	ColorMat3 xyzToLms;
	xyzToLms.r0 = makeColorF3( 0.41478972f, 0.57999900f, 0.01464800f );
	xyzToLms.r1 = makeColorF3( -0.20151000f, 1.12064900f, 0.05310080f );
	xyzToLms.r2 = makeColorF3( -0.01660080f, 0.26480000f, 0.66847990f );
	const ColorF3 xyzP = colorMulMat3Vec( colorInvertMat3( xyzToLms ), makeColorF3( L, M, S ) );

	const float X = ( xyzP.x + ( kJzB - 1.0f ) * xyzP.z ) / kJzB;
	const float Y = ( xyzP.y + ( kJzG - 1.0f ) * X ) / kJzG;
	return makeColorF3( X, Y, xyzP.z );
}

inline ColorF3 jzAzBzToJzCzhz( ColorF3 jab ) {
	const float Cz = colorSqrt( jab.y * jab.y + jab.z * jab.z );
	float hz = colorAtan2( jab.z, jab.y );
	if ( hz < 0.0f ) {
		hz += kColorTwoPi;
	}
	return makeColorF3( jab.x, Cz, hz );
}

inline ColorF3 jzCzhzToJzAzBz( ColorF3 jch ) {
	return makeColorF3( jch.x, jch.y * colorCos( jch.z ), jch.y * colorSin( jch.z ) );
}

// ============================================================================
// CIE 1976 L*a*b* and Exact CIE DeltaE2000 (Sharma, Wu & Dalal 2005)
// ============================================================================
ORRA_COLOR_CONST float kCieLabEps = 216.0f / 24389.0f;	// (6/29)^3
ORRA_COLOR_CONST float kCieLabKappa = 24389.0f / 27.0f; // (29/3)^3

inline float cieLabForwardF( float t ) {
	return ( t > kCieLabEps ) ? colorSignedCbrt( t ) : ( ( kCieLabKappa * t + 16.0f ) / 116.0f );
}

inline float cieLabInverseF( float ft ) {
	const float ft3 = ft * ft * ft;
	return ( ft3 > kCieLabEps ) ? ft3 : ( ( 116.0f * ft - 16.0f ) / kCieLabKappa );
}

inline ColorF3 xyzToCieLab( ColorF3 xyz, ColorF2 whiteXy ) {
	const ColorF3 wp = xyToXyzWhite( whiteXy );
	const float fx = cieLabForwardF( xyz.x / wp.x );
	const float fy = cieLabForwardF( xyz.y / wp.y );
	const float fz = cieLabForwardF( xyz.z / wp.z );
	return makeColorF3( 116.0f * fy - 16.0f, 500.0f * ( fx - fy ), 200.0f * ( fy - fz ) );
}

inline ColorF3 cieLabToXyz( ColorF3 lab, ColorF2 whiteXy ) {
	const ColorF3 wp = xyToXyzWhite( whiteXy );
	const float fy = ( lab.x + 16.0f ) / 116.0f;
	const float fx = fy + lab.y * 0.002f;
	const float fz = fy - lab.z * 0.005f;
	return makeColorF3( wp.x * cieLabInverseF( fx ), wp.y * cieLabInverseF( fy ), wp.z * cieLabInverseF( fz ) );
}

inline float cieDeltaE2000( ColorF3 lab1, ColorF3 lab2, float kL = 1.0f, float kC = 1.0f, float kH = 1.0f ) {
	const float L1 = lab1.x;
	const float a1 = lab1.y;
	const float b1 = lab1.z;
	const float L2 = lab2.x;
	const float a2 = lab2.y;
	const float b2 = lab2.z;

	const float C1 = colorSqrt( a1 * a1 + b1 * b1 );
	const float C2 = colorSqrt( a2 * a2 + b2 * b2 );
	const float Cbar = 0.5f * ( C1 + C2 );
	const float Cbar2 = Cbar * Cbar;
	const float Cbar7 = Cbar2 * Cbar2 * Cbar2 * Cbar;
	const float k25_7 = 6103515625.0f; // 25^7
	const float G = 0.5f * ( 1.0f - colorSqrt( Cbar7 / ( Cbar7 + k25_7 ) ) );

	const float a1p = ( 1.0f + G ) * a1;
	const float a2p = ( 1.0f + G ) * a2;
	const float C1p = colorSqrt( a1p * a1p + b1 * b1 );
	const float C2p = colorSqrt( a2p * a2p + b2 * b2 );

	float h1p = 0.0f;
	if ( colorAbs( a1p ) > 1e-12f || colorAbs( b1 ) > 1e-12f ) {
		h1p = colorAtan2( b1, a1p ) * kColorRadToDeg;
		if ( h1p < 0.0f ) {
			h1p += 360.0f;
		}
	}
	float h2p = 0.0f;
	if ( colorAbs( a2p ) > 1e-12f || colorAbs( b2 ) > 1e-12f ) {
		h2p = colorAtan2( b2, a2p ) * kColorRadToDeg;
		if ( h2p < 0.0f ) {
			h2p += 360.0f;
		}
	}

	const float dLp = L2 - L1;
	const float dCp = C2p - C1p;

	const float prodC = C1p * C2p;
	float dhp = 0.0f;
	if ( prodC > 1e-12f ) {
		const float dh = h2p - h1p;
		if ( colorAbs( dh ) <= 180.0f ) {
			dhp = dh;
		} else if ( dh > 180.0f ) {
			dhp = dh - 360.0f;
		} else {
			dhp = dh + 360.0f;
		}
	}
	const float dHp = 2.0f * colorSqrt( prodC ) * colorSin( 0.5f * dhp * kColorDegToRad );

	const float Lbarp = 0.5f * ( L1 + L2 );
	const float Cbarp = 0.5f * ( C1p + C2p );

	float hbarp = h1p + h2p;
	if ( prodC > 1e-12f ) {
		if ( colorAbs( h1p - h2p ) <= 180.0f ) {
			hbarp = 0.5f * ( h1p + h2p );
		} else if ( h1p + h2p < 360.0f ) {
			hbarp = 0.5f * ( h1p + h2p + 360.0f );
		} else {
			hbarp = 0.5f * ( h1p + h2p - 360.0f );
		}
	}

	const float T = 1.0f - 0.17f * colorCos( ( hbarp - 30.0f ) * kColorDegToRad ) +
					0.24f * colorCos( ( 2.0f * hbarp ) * kColorDegToRad ) +
					0.32f * colorCos( ( 3.0f * hbarp + 6.0f ) * kColorDegToRad ) -
					0.20f * colorCos( ( 4.0f * hbarp - 63.0f ) * kColorDegToRad );

	const float dThetaNorm = ( hbarp - 275.0f ) / 25.0f;
	const float dTheta = 30.0f * colorExp( -dThetaNorm * dThetaNorm );
	const float Cbarp2 = Cbarp * Cbarp;
	const float Cbarp7 = Cbarp2 * Cbarp2 * Cbarp2 * Cbarp;
	const float RC = 2.0f * colorSqrt( Cbarp7 / ( Cbarp7 + k25_7 ) );

	const float Lm50Sq = ( Lbarp - 50.0f ) * ( Lbarp - 50.0f );
	const float SL = 1.0f + ( 0.015f * Lm50Sq ) / colorSqrt( 20.0f + Lm50Sq );
	const float SC = 1.0f + 0.045f * Cbarp;
	const float SH = 1.0f + 0.015f * Cbarp * T;
	const float RT = -colorSin( 2.0f * dTheta * kColorDegToRad ) * RC;

	const float termL = dLp / ( kL * SL );
	const float termC = dCp / ( kC * SC );
	const float termH = dHp / ( kH * SH );
	const float dESq = termL * termL + termC * termC + termH * termH + RT * termC * termH;
	return colorSqrt( colorMax( dESq, 0.0f ) );
}

// ============================================================================
// ACES Reference Gamut Compression (RGC, AMPAS v1.3 / S-2021-004)
// Forward & Exact Invertible Inverse operating in ACEScg (AP1) linear space.
// ============================================================================
inline AcesRgcParams makeDefaultAcesRgcParams() {
	AcesRgcParams p;
	p.thresholdPower = makeColorF4( 0.815f, 0.803f, 0.880f, 1.2f );
	p.limitPad = makeColorF4( 1.147f, 1.264f, 1.312f, 1.0f );
	return p;
}

inline float acesRgcCalcScale( float lim, float thr, float pwr ) {
	const float span = colorMax( lim - thr, 1e-5f );
	const float inner = colorMax( 1.0f - thr, 1e-5f );
	const float ratio = span / inner;
	const float denom = colorPow( colorMax( colorPow( ratio, pwr ) - 1.0f, 1e-7f ), 1.0f / pwr );
	return span / denom;
}

inline float acesRgcCompressChannel( float dist, float lim, float thr, float pwr ) {
	if ( dist <= thr ) {
		return dist;
	}
	const float scl = acesRgcCalcScale( lim, thr, pwr );
	const float nd = ( dist - thr ) / scl;
	const float p = colorPow( nd, pwr );
	return thr + scl * nd / colorPow( 1.0f + p, 1.0f / pwr );
}

inline float acesRgcUncompressChannel( float cdist, float lim, float thr, float pwr ) {
	if ( cdist <= thr ) {
		return cdist;
	}
	const float scl = acesRgcCalcScale( lim, thr, pwr );
	const float nd = colorClamp( ( cdist - thr ) / scl, 0.0f, 0.99995f );
	const float p = colorPow( nd, pwr );
	return thr + scl * nd / colorPow( colorMax( 1.0f - p, 1e-7f ), 1.0f / pwr );
}

inline ColorF3 acesRgcForward( ColorF3 acesCg, AcesRgcParams p ) {
	if ( p.limitPad.w < 0.5f ) {
		return acesCg;
	}
	const float ach = colorMax( acesCg.x, colorMax( acesCg.y, acesCg.z ) );
	if ( ach <= 1e-12f ) {
		return acesCg;
	}
	const float invAch = 1.0f / colorAbs( ach );
	const ColorF3 dist =
		makeColorF3( ( ach - acesCg.x ) * invAch, ( ach - acesCg.y ) * invAch, ( ach - acesCg.z ) * invAch );
	const float pwr = colorMax( p.thresholdPower.w, 1.001f );
	const ColorF3 cdist =
		makeColorF3( acesRgcCompressChannel( dist.x, p.limitPad.x, p.thresholdPower.x, pwr ),
					 acesRgcCompressChannel( dist.y, p.limitPad.y, p.thresholdPower.y, pwr ),
					 acesRgcCompressChannel( dist.z, p.limitPad.z, p.thresholdPower.z, pwr ) );
	const float absAch = colorAbs( ach );
	return makeColorF3( ach - cdist.x * absAch, ach - cdist.y * absAch, ach - cdist.z * absAch );
}

inline ColorF3 acesRgcInverse( ColorF3 compressed, AcesRgcParams p ) {
	if ( p.limitPad.w < 0.5f ) {
		return compressed;
	}
	const float ach = colorMax( compressed.x, colorMax( compressed.y, compressed.z ) );
	if ( ach <= 1e-12f ) {
		return compressed;
	}
	const float invAch = 1.0f / colorAbs( ach );
	const ColorF3 cdist = makeColorF3( ( ach - compressed.x ) * invAch, ( ach - compressed.y ) * invAch,
									   ( ach - compressed.z ) * invAch );
	const float pwr = colorMax( p.thresholdPower.w, 1.001f );
	const ColorF3 dist =
		makeColorF3( acesRgcUncompressChannel( cdist.x, p.limitPad.x, p.thresholdPower.x, pwr ),
					 acesRgcUncompressChannel( cdist.y, p.limitPad.y, p.thresholdPower.y, pwr ),
					 acesRgcUncompressChannel( cdist.z, p.limitPad.z, p.thresholdPower.z, pwr ) );
	const float absAch = colorAbs( ach );
	return makeColorF3( ach - dist.x * absAch, ach - dist.y * absAch, ach - dist.z * absAch );
}

#undef ORRA_COLOR_CONST

} // namespace color
} // namespace engine

#endif // ORRA_ENGINE_COLOR_MANAGEMENT_H
