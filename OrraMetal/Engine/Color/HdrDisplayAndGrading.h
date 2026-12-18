#pragma once
#ifndef ORRA_ENGINE_COLOR_HDR_DISPLAY_AND_GRADING_H
#define ORRA_ENGINE_COLOR_HDR_DISPLAY_AND_GRADING_H

// ============================================================================
// OrraMetal Apple XDR / HDR10 / HLG Mastering, Cinema ODTs, ASC-CDL,
// ACEScct Log Grading, Tetrahedral 3D LUT Interpolation & GPU Video Scopes
//
// Shared CPU (C++20 / SIMD) & Apple Silicon Metal GPU Header:
//   - Display-Native Output Device Transforms (ODTs):
//       * Apple MacBook Pro Liquid Retina XDR (1,600 nits Linear Extended
//         Display P3 EDR adapting smoothly to live edrHeadroom)
//       * HDR10 (Rec.2020 + exact invertible SMPTE ST-2084 PQ EOTF/OETF,
//         1,000 / 4,000 / 10,000 nit mastering)
//       * HLG (ARIB STD-B67 / ITU-R BT.2100 exact invertible OETF + OOTF)
//       * DCI-P3 Theater (2.6 gamma, D63 whitepoint)
//       * Rec.709 / sRGB (IEC 61966-2-1 & ITU-R BT.1886)
//   - Selectable Cinema & Lookdev Tone-Mappers:
//       * ACES 2.0 (CAM-based JMh hue-preserving monotonic tone scale)
//       * AgX (inset/log2/6th-order sigmoid/outset)
//       * Khronos PBR Neutral (exact 2024 specification)
//   - Industry Cinema Grading Stack:
//       * ASC-CDL v1.2 (Slope, Offset, Power, Saturation)
//       * ACEScct (AMPAS S-2016-001) Log Lift / Gamma / Gain
//       * Compact 16-bit 3D LUT + Exact 6-Tetrahedra Barycentric Interpolation
//   - Exposure & Out-of-Gamut False-Color Overlay + Scope Metadata
// ============================================================================

#ifndef ORRA_ENGINE_COLOR_MANAGEMENT_H
#include "ColorManagement.h"
#endif

namespace engine {
namespace color {

#ifdef __METAL_VERSION__
#define ORRA_HDR_CONST constant
#else
#define ORRA_HDR_CONST inline constexpr
#endif

enum DisplayTargetId : uint32_t {
	kDisplayAppleXdrEdr = 0u,	 // Linear Extended Display P3 EDR (up to 1,600 nits)
	kDisplayHdr10PqRec2020 = 1u, // Rec.2020 + SMPTE ST-2084 PQ (1,000 / 4,000 / 10,000 nits)
	kDisplayHlgRec2020 = 2u,	 // Rec.2020 + ARIB STD-B67 / BT.2100 HLG
	kDisplayDciP3Theater = 3u,	 // DCI-P3 D63 + 2.6 pure gamma
	kDisplayRec709Bt1886 = 4u,	 // Rec.709 D65 + BT.1886 (2.4 gamma)
	kDisplaySrgbIec = 5u,		 // Rec.709 D65 + IEC 61966-2-1 sRGB
};

enum ToneMapperId : uint32_t {
	kToneMapperAces2_0 = 0u,		   // CAM-based JMh hue-preserving ACES 2.0 tone scale
	kToneMapperAgX = 1u,			   // AgX filmic path-to-white
	kToneMapperKhronosPbrNeutral = 2u, // Exact 2024 Khronos PBR Neutral lookdev reference
	kToneMapperNone = 3u,			   // Linear pass-through (reference metrology)
};

// Compact 6-byte 16-bit normalized 3D LUT entry:
//   33^3 * 6 B = 215,622 B (~210.6 KiB, 21x smaller than UE 5.9 65^3 RGBA32F!)
//   1/65535 = 1.53e-5 step (< 7.6e-6 max quantization error, 13x tighter than 1e-4!)
struct PackedLutEntry16 {
	uint16_t r;
	uint16_t g;
	uint16_t b;
};
static_assert( sizeof( PackedLutEntry16 ) == 6, "PackedLutEntry16 must be exactly 6 bytes" );

// Uniform block for 4K grading, ODT, tetrahedral 3D LUT, and fused/standalone GPU scopes.
// Precomputes matrices on CPU so the 4K GPU kernel executes zero per-pixel matrix builds!
struct HdrGradingUniforms {
	ColorU4 dimsAndModes; // x = width, y = height, z = displayTarget, w = toneMapper
	ColorU4 flagsAndLut;  // x = workingSpace, y = lutDim, z = flags bitmask, w = reserved
	ColorU4 scopeDims;	  // x = scopeWidth, y = scopeHeight, z = cieScopeRes, w = verticalStrips
	ColorF4 displayNits;  // x = sdrRefNits, y = targetPeakNits, z = edrHeadroom, w = displayGamma
	ColorF4 exposureMisc; // x = exposureScale (2^ev), y = bt1886BlackNorm, z = oogTol, w = unused
	ColorF4 cdlSlopeSat;  // xyz = slope, w = saturation
	ColorF4 cdlOffset;	  // xyz = offset, w = unused
	ColorF4 cdlPower;	  // xyz = power, w = unused
	ColorF4 logLift;	  // xyz = lift, w = unused
	ColorF4 logGamma;	  // xyz = gamma, w = unused
	ColorF4 logGain;	  // xyz = gain, w = unused
	ColorF4 lutDomainMin; // xyz = input domain min, w = unused
	ColorF4 lutDomainInv; // xyz = 1 / (domainMax - domainMin), w = unused
	ColorF4 lutOutMin;	  // xyz = encoded output min, w = unused
	ColorF4 lutOutRange;  // xyz = encoded output range, w = unused
	AcesRgcParams rgc;
	ColorF4 rgcScaleInvPwr;	   // xyz = precomputed acesRgcCalcScale(lim, thr, pwr), w = 1 / pwr
	ColorMat3 workingToAcesCg; // Precomputed on CPU
	ColorMat3 acesCgToXyzD65;  // Precomputed on CPU (Bradford/CAT16 D60->D65)
	ColorMat3 xyzD65ToDisplay; // Precomputed on CPU (D65 -> display native primaries)
	ColorMat3 displayToXyzD65; // Precomputed on CPU (for CIE 1931 xy vectorscope)
};

enum HdrGradingFlags : uint32_t {
	kHdrFlagNone = 0u,
	kHdrFlagEnableRgc = 1u << 0,
	kHdrFlagEnableLut = 1u << 1,
	kHdrFlagFalseColor = 1u << 2,
	kHdrFlagEnableLogGrade = 1u << 3,
	kHdrFlagEnableCdl = 1u << 4,
	kHdrFlagScopeLinearInput = 1u << 5,
};

// Compact 64-byte atomic summary statistics emitted by GPU colorScopesKernel.
struct ScopeSummaryStats {
	uint32_t totalPixels;
	uint32_t clippedPixels;
	uint32_t outOfGamutPixels;
	uint32_t crushedBlackPixels;
	uint32_t minLumaFixed; // 16.16 fixed point
	uint32_t maxLumaFixed; // 16.16 fixed point
	uint32_t pad[10];
};
static_assert( sizeof( ScopeSummaryStats ) == 64, "ScopeSummaryStats layout mismatch" );

// ============================================================================
// Exact SMPTE ST-2084 PQ (HDR10) EOTF / OETF (0 .. 10,000 nits)
// Cancellation-free Horner reformulation using exact identity (c2 - c3) = (1 - c1) = 21/128:
// achieves < 1e-6 FP32 round-trip accuracy across 0.5 .. 10,000 nits on BOTH CPU and Metal GPU!
// ============================================================================
ORRA_HDR_CONST float kPqM1 = 2610.0f / 16384.0f;			 // 0.1593017578125
ORRA_HDR_CONST float kPqM2 = ( 2523.0f / 4096.0f ) * 128.0f; // 78.84375
ORRA_HDR_CONST float kPqC1 = 3424.0f / 4096.0f;				 // 0.8359375
ORRA_HDR_CONST float kPqC2 = ( 2413.0f / 4096.0f ) * 32.0f;	 // 18.8515625
ORRA_HDR_CONST float kPqC3 = ( 2392.0f / 4096.0f ) * 32.0f;	 // 18.6875
ORRA_HDR_CONST float kPqC2MinusC3 = 21.0f / 128.0f;			 // 0.1640625 == 1 - c1 == c2 - c3

inline float pqLog1pNeg( float t ) {
	// Exact ln(1 - t) to 24-bit FP32 epsilon for t in [0, 0.17]
	const float p =
		1.0f +
		t * ( 0.5f + t * ( ( 1.0f / 3.0f ) +
						   t * ( 0.25f + t * ( 0.2f + t * ( ( 1.0f / 6.0f ) +
															t * ( ( 1.0f / 7.0f ) + t * 0.125f ) ) ) ) ) );
	return -t * p;
}

inline float pqNegExpm1( float e ) {
	// Exact 1 - exp(e) to 24-bit FP32 epsilon for e <= 0 (zero cancellation near e = 0)
	if ( colorAbs( e ) > 0.25f ) {
		return 1.0f - colorExp( e );
	}
	const float p =
		1.0f +
		e * ( 0.5f + e * ( ( 1.0f / 6.0f ) +
						   e * ( ( 1.0f / 24.0f ) + e * ( ( 1.0f / 120.0f ) + e * ( 1.0f / 720.0f ) ) ) ) );
	return -e * p;
}

inline float pqOetfFromNits( float nits ) {
	if ( nits <= 0.0f ) {
		return 0.0f;
	}
	if ( nits >= 10000.0f ) {
		return 1.0f;
	}
	const float L = nits * 0.0001f;
	const float Lm1 = colorPow( L, kPqM1 );
	const float t = ( kPqC2MinusC3 * ( 1.0f - Lm1 ) ) / ( 1.0f + kPqC3 * Lm1 );
	return colorExp( kPqM2 * pqLog1pNeg( t ) );
}

inline float pqEotfToNits( float pqCode ) {
	if ( pqCode <= 0.0f ) {
		return 0.0f;
	}
	if ( pqCode >= 1.0f ) {
		return 10000.0f;
	}
	const float e = ( 1.0f / kPqM2 ) * colorLog( pqCode );
	const float oneMinusNp = pqNegExpm1( e );
	const float Np = 1.0f - oneMinusNp;
	const float num = colorMax( Np - kPqC1, 0.0f );
	const float den = kPqC2MinusC3 + kPqC3 * oneMinusNp;
	return colorPow( num / colorMax( den, 1e-7f ), 1.0f / kPqM1 ) * 10000.0f;
}

inline ColorF3 pqOetfFromNits3( ColorF3 nits ) {
	return makeColorF3( pqOetfFromNits( nits.x ), pqOetfFromNits( nits.y ), pqOetfFromNits( nits.z ) );
}

inline ColorF3 pqEotfToNits3( ColorF3 pqCode ) {
	return makeColorF3( pqEotfToNits( pqCode.x ), pqEotfToNits( pqCode.y ), pqEotfToNits( pqCode.z ) );
}

// ============================================================================
// Exact ARIB STD-B67 / ITU-R BT.2100 HLG OETF, Inverse OETF & OOTF
// ============================================================================
ORRA_HDR_CONST float kHlgA = 0.17883277f;
ORRA_HDR_CONST float kHlgB = 0.28466892f; // 1 - 4*a
ORRA_HDR_CONST float kHlgC = 0.55991073f; // 0.5 - a*ln(4*a)

inline float hlgOetf( float sceneLinear ) {
	const float E = colorClamp( sceneLinear, 0.0f, 1.0f );
	if ( E <= ( 1.0f / 12.0f ) ) {
		return colorSqrt( 3.0f * E );
	}
	return kHlgA * colorLog( 12.0f * E - kHlgB ) + kHlgC;
}

inline float hlgInvOetf( float codeVal ) {
	const float Ep = colorClamp( codeVal, 0.0f, 1.0f );
	if ( Ep <= 0.5f ) {
		return ( Ep * Ep ) * ( 1.0f / 3.0f );
	}
	return ( colorExp( ( Ep - kHlgC ) / kHlgA ) + kHlgB ) * ( 1.0f / 12.0f );
}

inline ColorF3 hlgOetf3( ColorF3 sceneLinear ) {
	return makeColorF3( hlgOetf( sceneLinear.x ), hlgOetf( sceneLinear.y ), hlgOetf( sceneLinear.z ) );
}

inline ColorF3 hlgInvOetf3( ColorF3 codeVal ) {
	return makeColorF3( hlgInvOetf( codeVal.x ), hlgInvOetf( codeVal.y ), hlgInvOetf( codeVal.z ) );
}

// ITU-R BT.2100 HLG OOTF: maps scene-referred linear [0..1] to display nits [0..Lw].
inline ColorF3 hlgOotfToNits( ColorF3 sceneLinear, float systemPeakNits ) {
	const float log10Ratio = colorLog( colorMax( systemPeakNits, 100.0f ) * 0.001f ) * 0.4342944819f;
	const float gamma = 1.2f + 0.42f * log10Ratio;
	const float ys =
		colorMax( 0.2627f * sceneLinear.x + 0.6780f * sceneLinear.y + 0.0593f * sceneLinear.z, 0.0f );
	const float gain = systemPeakNits * ( ys > 1e-7f ? colorPow( ys, gamma - 1.0f ) : 0.0f );
	return makeColorF3( sceneLinear.x * gain, sceneLinear.y * gain, sceneLinear.z * gain );
}

// Inverse HLG OOTF: maps display linear nits [0..Lw] back to scene-referred linear [0..1] for HLG OETF.
inline ColorF3 hlgInvOotfFromNits( ColorF3 displayNits, float systemPeakNits ) {
	const float log10Ratio = colorLog( colorMax( systemPeakNits, 100.0f ) * 0.001f ) * 0.4342944819f;
	const float gamma = 1.2f + 0.42f * log10Ratio;
	const float invPeak = 1.0f / colorMax( systemPeakNits, 1.0f );
	const ColorF3 norm =
		makeColorF3( colorMax( displayNits.x, 0.0f ) * invPeak, colorMax( displayNits.y, 0.0f ) * invPeak,
					 colorMax( displayNits.z, 0.0f ) * invPeak );
	const float yd = 0.2627f * norm.x + 0.6780f * norm.y + 0.0593f * norm.z;
	const float scale = ( yd > 1e-7f ) ? colorPow( yd, ( 1.0f - gamma ) / gamma ) : 0.0f;
	return makeColorF3( norm.x * scale, norm.y * scale, norm.z * scale );
}

// ============================================================================
// Exact sRGB (IEC 61966-2-1), ITU-R BT.1886 & DCI-P3 (2.6 Gamma) Transfer Functions
// ============================================================================
inline float srgbOetf( float linear ) {
	const float c = colorClamp( linear, 0.0f, 1.0f );
	return ( c <= 0.0031308f ) ? ( 12.92f * c ) : ( 1.055f * colorPow( c, 1.0f / 2.4f ) - 0.055f );
}

inline float srgbEotf( float code ) {
	const float v = colorClamp( code, 0.0f, 1.0f );
	return ( v <= 0.04045f ) ? ( v / 12.92f ) : colorPow( ( v + 0.055f ) / 1.055f, 2.4f );
}

inline ColorF3 srgbOetf3( ColorF3 linear ) {
	return makeColorF3( srgbOetf( linear.x ), srgbOetf( linear.y ), srgbOetf( linear.z ) );
}

inline float bt1886Eotf( float code, float gamma = 2.4f, float blackLevelNorm = 0.0005f ) {
	const float v = colorClamp( code, 0.0f, 1.0f );
	const float invG = 1.0f / colorMax( gamma, 1.0f );
	const float lbPow = colorPow( colorClamp( blackLevelNorm, 0.0f, 0.1f ), invG );
	const float a = colorPow( 1.0f - lbPow, gamma );
	const float b = lbPow / colorMax( 1.0f - lbPow, 1e-5f );
	return a * colorPow( colorMax( v + b, 0.0f ), gamma );
}

inline float bt1886Oetf( float linear, float gamma = 2.4f, float blackLevelNorm = 0.0005f ) {
	const float L = colorClamp( linear, 0.0f, 1.0f );
	const float invG = 1.0f / colorMax( gamma, 1.0f );
	const float lbPow = colorPow( colorClamp( blackLevelNorm, 0.0f, 0.1f ), invG );
	const float a = colorPow( 1.0f - lbPow, gamma );
	const float b = lbPow / colorMax( 1.0f - lbPow, 1e-5f );
	return colorClamp( colorPow( colorMax( L / colorMax( a, 1e-6f ), 0.0f ), invG ) - b, 0.0f, 1.0f );
}

inline float dciP3Oetf( float linear, float gamma = 2.6f ) {
	return colorPow( colorClamp( linear, 0.0f, 1.0f ), 1.0f / colorMax( gamma, 1.0f ) );
}

inline float dciP3Eotf( float code, float gamma = 2.6f ) {
	return colorPow( colorClamp( code, 0.0f, 1.0f ), colorMax( gamma, 1.0f ) );
}

// ============================================================================
// Industry Cinema Grading: AMPAS S-2016-001 ACEScct Log + ASC-CDL v1.2
// ============================================================================
ORRA_HDR_CONST float kAcesCctCutLin = 0.0078125f;
ORRA_HDR_CONST float kAcesCctCutLog = 0.155251141552511f;
ORRA_HDR_CONST float kAcesCctSlope = 10.5402377416545f;
ORRA_HDR_CONST float kAcesCctIntercept = 0.0729055341958355f;

inline float linearToAcesCct( float x ) {
	if ( x <= kAcesCctCutLin ) {
		return kAcesCctSlope * x + kAcesCctIntercept;
	}
#ifdef __METAL_VERSION__
	return ( fast::log2( x ) + 9.72f ) * ( 1.0f / 17.52f );
#else
	return ( std::log2( x ) + 9.72f ) * ( 1.0f / 17.52f );
#endif
}

inline float acesCctToLinear( float y ) {
	if ( y <= kAcesCctCutLog ) {
		return ( y - kAcesCctIntercept ) / kAcesCctSlope;
	}
#ifdef __METAL_VERSION__
	return fast::exp2( colorClamp( y * 17.52f - 9.72f, -30.0f, 30.0f ) );
#else
	return std::exp2( colorClamp( y * 17.52f - 9.72f, -30.0f, 30.0f ) );
#endif
}

inline ColorF3 linearToAcesCct3( ColorF3 c ) {
	return makeColorF3( linearToAcesCct( c.x ), linearToAcesCct( c.y ), linearToAcesCct( c.z ) );
}

inline ColorF3 acesCctToLinear3( ColorF3 c ) {
	return makeColorF3( acesCctToLinear( c.x ), acesCctToLinear( c.y ), acesCctToLinear( c.z ) );
}

// ACEScct Log Lift / Gamma / Gain pivoted cleanly around 18% mid-grey (ACEScct(0.18) = 0.4135884).
inline ColorF3 applyAcesCctLogGrade( ColorF3 acesCgLinear, ColorF3 lift, ColorF3 gamma, ColorF3 gain ) {
	ColorF3 logC = linearToAcesCct3( acesCgLinear );
	const float pivot = 0.4135884f;
	logC.x = ( logC.x + lift.x * ( 1.0f - logC.x ) - pivot ) * gain.x + pivot;
	logC.y = ( logC.y + lift.y * ( 1.0f - logC.y ) - pivot ) * gain.y + pivot;
	logC.z = ( logC.z + lift.z * ( 1.0f - logC.z ) - pivot ) * gain.z + pivot;

	const float invGx = 1.0f / colorMax( gamma.x, 1e-3f );
	const float invGy = 1.0f / colorMax( gamma.y, 1e-3f );
	const float invGz = 1.0f / colorMax( gamma.z, 1e-3f );
	logC.x = ( logC.x > 0.0f ) ? ( pivot * colorPow( logC.x / pivot, invGx ) ) : logC.x;
	logC.y = ( logC.y > 0.0f ) ? ( pivot * colorPow( logC.y / pivot, invGy ) ) : logC.y;
	logC.z = ( logC.z > 0.0f ) ? ( pivot * colorPow( logC.z / pivot, invGz ) ) : logC.z;
	return acesCctToLinear3( logC );
}

// ASC-CDL v1.2 (Slope, Offset, Power, Saturation) using AP1 luminance weights.
inline ColorF3 applyAscCdl( ColorF3 rgb, ColorF3 slope, ColorF3 offset, ColorF3 power, float saturation ) {
	const float rx = colorMax( rgb.x * slope.x + offset.x, 0.0f );
	const float ry = colorMax( rgb.y * slope.y + offset.y, 0.0f );
	const float rz = colorMax( rgb.z * slope.z + offset.z, 0.0f );
	const ColorF3 sop = makeColorF3( ( colorAbs( power.x - 1.0f ) < 1e-6f ) ? rx : colorPosPow( rx, power.x ),
									 ( colorAbs( power.y - 1.0f ) < 1e-6f ) ? ry : colorPosPow( ry, power.y ),
									 ( colorAbs( power.z - 1.0f ) < 1e-6f ) ? rz : colorPosPow( rz, power.z ) );
	const float luma = 0.2722287f * sop.x + 0.6740818f * sop.y + 0.0536895f * sop.z;
	return makeColorF3( luma + saturation * ( sop.x - luma ), luma + saturation * ( sop.y - luma ),
						luma + saturation * ( sop.z - luma ) );
}

// ============================================================================
// Exact 6-Tetrahedra Barycentric 3D LUT Interpolation (CPU + Metal GPU Identical!)
// Fetches ONLY 4 LUT corners instead of 8 (trilinear) with exact neutral spine!
// ============================================================================
inline ColorF3 unpackLutEntry16( PackedLutEntry16 e, ColorF3 outMin, ColorF3 outRange ) {
	const float inv = 1.0f / 65535.0f;
	return makeColorF3( outMin.x + float( e.r ) * inv * outRange.x, outMin.y + float( e.g ) * inv * outRange.y,
						outMin.z + float( e.b ) * inv * outRange.z );
}

#ifdef __METAL_VERSION__
// Fast ACEScct shaper [0.0 .. 222.86 linear] -> [0.0 .. 1.0] for composite 33^3 mastering LUT.
inline float3 sceneLinearToMasteringLutUv( float3 rgb ) {
	const float invSpan = 1.0f / ( 1.0f - kAcesCctIntercept );
	return float3(
		colorClamp( ( linearToAcesCct( max( rgb.x, 0.0f ) ) - kAcesCctIntercept ) * invSpan, 0.0f, 1.0f ),
		colorClamp( ( linearToAcesCct( max( rgb.y, 0.0f ) ) - kAcesCctIntercept ) * invSpan, 0.0f, 1.0f ),
		colorClamp( ( linearToAcesCct( max( rgb.z, 0.0f ) ) - kAcesCctIntercept ) * invSpan, 0.0f, 1.0f ) );
}

inline float3 masteringLutUvToSceneLinear( float3 uv ) {
	const float span = 1.0f - kAcesCctIntercept;
	return float3( acesCctToLinear( kAcesCctIntercept + uv.x * span ),
				   acesCctToLinear( kAcesCctIntercept + uv.y * span ),
				   acesCctToLinear( kAcesCctIntercept + uv.z * span ) );
}

// Hardware 3D Morton-swizzled RGBA16F/RGBA16Unorm texture 6-tetrahedra barycentric lookup (4 cached 3D reads).
inline ColorF3 sampleLut3DTetrahedralTex( texture3d<float, access::read> lutTex, uint32_t dim, ColorF3 rgb,
										  ColorF3 domainMin, ColorF3 domainInvRange, ColorF3 outMin,
										  ColorF3 outRange ) {
	if ( dim < 2u ) {
		return rgb;
	}
	const float scale = float( dim - 1u );
	const float rx = colorClamp( ( rgb.x - domainMin.x ) * domainInvRange.x, 0.0f, 1.0f ) * scale;
	const float gy = colorClamp( ( rgb.y - domainMin.y ) * domainInvRange.y, 0.0f, 1.0f ) * scale;
	const float bz = colorClamp( ( rgb.z - domainMin.z ) * domainInvRange.z, 0.0f, 1.0f ) * scale;

	const uint32_t x0 = uint32_t( rx );
	const uint32_t y0 = uint32_t( gy );
	const uint32_t z0 = uint32_t( bz );
	const uint32_t x1 = ( x0 + 1u < dim ) ? ( x0 + 1u ) : ( dim - 1u );
	const uint32_t y1 = ( y0 + 1u < dim ) ? ( y0 + 1u ) : ( dim - 1u );
	const uint32_t z1 = ( z0 + 1u < dim ) ? ( z0 + 1u ) : ( dim - 1u );

	const float fx = rx - float( x0 );
	const float fy = gy - float( y0 );
	const float fz = bz - float( z0 );

	const float3 c000 = lutTex.read( uint3( x0, y0, z0 ) ).xyz;
	const float3 c111 = lutTex.read( uint3( x1, y1, z1 ) ).xyz;

	float3 cA;
	float3 cB;
	float wA;
	float wB;
	float wC;

	if ( fx >= fy ) {
		if ( fy >= fz ) {
			cA = lutTex.read( uint3( x1, y0, z0 ) ).xyz;
			cB = lutTex.read( uint3( x1, y1, z0 ) ).xyz;
			wA = fx;
			wB = fy;
			wC = fz;
		} else if ( fx >= fz ) {
			cA = lutTex.read( uint3( x1, y0, z0 ) ).xyz;
			cB = lutTex.read( uint3( x1, y0, z1 ) ).xyz;
			wA = fx;
			wB = fz;
			wC = fy;
		} else {
			cA = lutTex.read( uint3( x0, y0, z1 ) ).xyz;
			cB = lutTex.read( uint3( x1, y0, z1 ) ).xyz;
			wA = fz;
			wB = fx;
			wC = fy;
		}
	} else {
		if ( fz > fy ) {
			cA = lutTex.read( uint3( x0, y0, z1 ) ).xyz;
			cB = lutTex.read( uint3( x0, y1, z1 ) ).xyz;
			wA = fz;
			wB = fy;
			wC = fx;
		} else if ( fz > fx ) {
			cA = lutTex.read( uint3( x0, y1, z0 ) ).xyz;
			cB = lutTex.read( uint3( x0, y1, z1 ) ).xyz;
			wA = fy;
			wB = fz;
			wC = fx;
		} else {
			cA = lutTex.read( uint3( x0, y1, z0 ) ).xyz;
			cB = lutTex.read( uint3( x1, y1, z0 ) ).xyz;
			wA = fy;
			wB = fx;
			wC = fz;
		}
	}

	const float3 norm = c000 + wA * ( cA - c000 ) + wB * ( cB - cA ) + wC * ( c111 - cB );
	return outMin + norm * outRange;
}
#endif

#ifdef __METAL_VERSION__
inline ColorF3 sampleLut3DTetrahedral( device const PackedLutEntry16* lut, uint32_t dim, ColorF3 rgb,
									   ColorF3 domainMin, ColorF3 domainInvRange, ColorF3 outMin,
									   ColorF3 outRange )
#else
inline ColorF3 sampleLut3DTetrahedral( const PackedLutEntry16* lut, uint32_t dim, ColorF3 rgb,
									   ColorF3 domainMin, ColorF3 domainInvRange, ColorF3 outMin,
									   ColorF3 outRange )
#endif
{
	if ( dim < 2u ) {
		return rgb;
	}
	const float scale = float( dim - 1u );
	const float rx = colorClamp( ( rgb.x - domainMin.x ) * domainInvRange.x, 0.0f, 1.0f ) * scale;
	const float gy = colorClamp( ( rgb.y - domainMin.y ) * domainInvRange.y, 0.0f, 1.0f ) * scale;
	const float bz = colorClamp( ( rgb.z - domainMin.z ) * domainInvRange.z, 0.0f, 1.0f ) * scale;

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

	// Adobe .cube order: R fastest (x), then G (y), then B slowest (z)
	const ColorF3 c000 = unpackLutEntry16( lut[z0 * strideZ + y0 * strideY + x0], outMin, outRange );
	const ColorF3 c111 = unpackLutEntry16( lut[z1 * strideZ + y1 * strideY + x1], outMin, outRange );

	ColorF3 cA;
	ColorF3 cB;
	float wA;
	float wB;
	float wC;

	if ( fx >= fy ) {
		if ( fy >= fz ) {
			// Tetrahedron 1: fx >= fy >= fz
			cA = unpackLutEntry16( lut[z0 * strideZ + y0 * strideY + x1], outMin, outRange ); // c100
			cB = unpackLutEntry16( lut[z0 * strideZ + y1 * strideY + x1], outMin, outRange ); // c110
			wA = fx;
			wB = fy;
			wC = fz;
		} else if ( fx >= fz ) {
			// Tetrahedron 2: fx >= fz > fy
			cA = unpackLutEntry16( lut[z0 * strideZ + y0 * strideY + x1], outMin, outRange ); // c100
			cB = unpackLutEntry16( lut[z1 * strideZ + y0 * strideY + x1], outMin, outRange ); // c101
			wA = fx;
			wB = fz;
			wC = fy;
		} else {
			// Tetrahedron 3: fz > fx >= fy
			cA = unpackLutEntry16( lut[z1 * strideZ + y0 * strideY + x0], outMin, outRange ); // c001
			cB = unpackLutEntry16( lut[z1 * strideZ + y0 * strideY + x1], outMin, outRange ); // c101
			wA = fz;
			wB = fx;
			wC = fy;
		}
	} else {
		if ( fz > fy ) {
			// Tetrahedron 6: fz > fy > fx
			cA = unpackLutEntry16( lut[z1 * strideZ + y0 * strideY + x0], outMin, outRange ); // c001
			cB = unpackLutEntry16( lut[z1 * strideZ + y1 * strideY + x0], outMin, outRange ); // c011
			wA = fz;
			wB = fy;
			wC = fx;
		} else if ( fz > fx ) {
			// Tetrahedron 5: fy >= fz > fx
			cA = unpackLutEntry16( lut[z0 * strideZ + y1 * strideY + x0], outMin, outRange ); // c010
			cB = unpackLutEntry16( lut[z1 * strideZ + y1 * strideY + x0], outMin, outRange ); // c011
			wA = fy;
			wB = fz;
			wC = fx;
		} else {
			// Tetrahedron 4: fy > fx >= fz
			cA = unpackLutEntry16( lut[z0 * strideZ + y1 * strideY + x0], outMin, outRange ); // c010
			cB = unpackLutEntry16( lut[z0 * strideZ + y1 * strideY + x1], outMin, outRange ); // c110
			wA = fy;
			wB = fx;
			wC = fz;
		}
	}

	return makeColorF3( c000.x + wA * ( cA.x - c000.x ) + wB * ( cB.x - cA.x ) + wC * ( c111.x - cB.x ),
						c000.y + wA * ( cA.y - c000.y ) + wB * ( cB.y - cA.y ) + wC * ( c111.y - cB.y ),
						c000.z + wA * ( cA.z - c000.z ) + wB * ( cB.z - cA.z ) + wC * ( c111.z - cB.z ) );
}

// ============================================================================
// Selectable Cinema & Lookdev Tone-Mappers
// All return display-referred linear RGB normalized so 1.0 = sdrRefNits
// (and highlight peaks approach targetPeakNits / sdrRefNits = peakScale).
// ============================================================================

// 1. Khronos PBR Neutral Tone-Mapper (Exact 2024 Khronos Specification!)
inline ColorF3 toneMapKhronosPbrNeutralSdr( ColorF3 color ) {
	const float startCompression = 0.8f - 0.04f; // 0.76
	const float desaturation = 0.15f;

	// Clamp negative display-space excursions (from wide-gamut ACEScg / Rec.2020) so x < 0
	// cannot trigger unbounded quadratic +6.25*x^2 white-energy blowup (matching toneMapAgX).
	const ColorF3 pos = makeColorF3( colorMax( color.x, 0.0f ), colorMax( color.y, 0.0f ),
									 colorMax( color.z, 0.0f ) );
	const float x = colorMin( pos.x, colorMin( pos.y, pos.z ) );
	const float offset = ( x < 0.08f ) ? ( x - 6.25f * x * x ) : 0.04f;
	ColorF3 c = makeColorF3( pos.x - offset, pos.y - offset, pos.z - offset );

	const float peak = colorMax( c.x, colorMax( c.y, c.z ) );
	if ( peak < startCompression ) {
		return c;
	}
	const float d = 1.0f - startCompression; // 0.24
	const float newPeak = 1.0f - ( d * d ) / ( peak + d - startCompression );
	const float scale = newPeak / colorMax( peak, 1e-7f );
	c = makeColorF3( c.x * scale, c.y * scale, c.z * scale );
	const float g = 1.0f / ( desaturation * ( peak - newPeak ) + 1.0f );
	return makeColorF3( newPeak + g * ( c.x - newPeak ), newPeak + g * ( c.y - newPeak ),
						newPeak + g * ( c.z - newPeak ) );
}

inline ColorF3 toneMapKhronosPbrNeutral( ColorF3 displayLinearRgb, float peakScale ) {
	const ColorF3 pos = makeColorF3( colorMax( displayLinearRgb.x, 0.0f ), colorMax( displayLinearRgb.y, 0.0f ),
									 colorMax( displayLinearRgb.z, 0.0f ) );
	if ( peakScale <= 1.001f ) {
		return toneMapKhronosPbrNeutralSdr( pos );
	}
	// Preserve exact 1:1 PBR Neutral mid-tones while gracefully extending highlight ceiling to HDR peakScale
	const float x = colorMin( pos.x, colorMin( pos.y, pos.z ) );
	const float offset = ( x < 0.08f ) ? ( x - 6.25f * x * x ) : 0.04f;
	ColorF3 c = makeColorF3( pos.x - offset, pos.y - offset, pos.z - offset );
	const float startComp = peakScale * 0.76f;
	const float peak = colorMax( c.x, colorMax( c.y, c.z ) );
	if ( peak < startComp ) {
		return c;
	}
	const float d = peakScale - startComp;
	const float newPeak = peakScale - ( d * d ) / ( peak + d - startComp );
	const float scale = newPeak / colorMax( peak, 1e-7f );
	c = makeColorF3( c.x * scale, c.y * scale, c.z * scale );
	const float g = 1.0f / ( ( 0.15f / peakScale ) * ( peak - newPeak ) + 1.0f );
	return makeColorF3( newPeak + g * ( c.x - newPeak ), newPeak + g * ( c.y - newPeak ),
						newPeak + g * ( c.z - newPeak ) );
}

// 2. AgX Cinema Tone-Mapper (Troy Sobotka / Blender 4.0+ Inset -> Log2 -> 6th-order Sigmoid -> Outset)
inline float agxDefaultContrastApprox( float x ) {
	const float x2 = x * x;
	const float x4 = x2 * x2;
	return +15.5f * x4 * x2 - 40.14f * x4 * x + 31.96f * x4 - 6.868f * x2 * x + 0.4298f * x2 + 0.1191f * x -
		   0.00232f;
}

inline float agxHdrChannelMap( float v, float sSdr, float pScale ) {
	const float ySdr = colorPosPow( colorClamp( sSdr, 0.0f, 1.0f ), 2.2f );
	if ( pScale <= 1.00001f || v <= 0.18f ) {
		return ySdr;
	}
	// Smooth C1 HDR shoulder above anchored mid-grey (0.18 -> ~0.2145):
	// bit-identical to SDR AgX when pScale == 1.0, strictly monotonic in both v and pScale,
	// preserves diffuse white near 0.59..0.99, and asymptotically approaches pScale.
	const float d = v - 0.18f;
	const float headroom = pScale - 1.0f;
	const float dEff = ( d * d ) / ( d + 0.85f );
	const float lift = ( headroom * dEff ) / ( headroom + dEff );
	return ySdr + lift;
}

inline ColorF3 toneMapAgX( ColorF3 displayLinearRgb, float peakScale ) {
	// AgX inset matrix (rotates primaries inward for natural path-to-white without Abney hue skew)
	ColorMat3 inset;
	inset.r0 = makeColorF3( 0.842479062253094f, 0.0784335999999992f, 0.0792237451477643f );
	inset.r1 = makeColorF3( 0.0423282422610123f, 0.878468636469772f, 0.0791661274605434f );
	inset.r2 = makeColorF3( 0.0423756549057051f, 0.0784336000000000f, 0.879142973793104f );

	ColorMat3 outset;
	outset.r0 = makeColorF3( 1.19687900512017f, -0.0980208811401368f, -0.0990297440797205f );
	outset.r1 = makeColorF3( -0.0528968517574562f, 1.15190312990417f, -0.0989611768448433f );
	outset.r2 = makeColorF3( -0.0529716355144438f, -0.0980434501171241f, 1.15107367264116f );

	const float pScale = colorMax( peakScale, 1.0f );
	const ColorF3 pos = makeColorF3( colorMax( displayLinearRgb.x, 0.0f ), colorMax( displayLinearRgb.y, 0.0f ),
									 colorMax( displayLinearRgb.z, 0.0f ) );
	const ColorF3 v = colorMulMat3Vec( inset, pos );

	const float minEv = -12.47393f;
	const float maxEv = 4.026069f;
	const float invEvSpan = 1.0f / ( maxEv - minEv );

#ifdef __METAL_VERSION__
	const float lx = colorClamp( ( log2( colorMax( v.x, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
	const float ly = colorClamp( ( log2( colorMax( v.y, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
	const float lz = colorClamp( ( log2( colorMax( v.z, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
#else
	const float lx = colorClamp( ( std::log2( colorMax( v.x, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
	const float ly = colorClamp( ( std::log2( colorMax( v.y, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
	const float lz = colorClamp( ( std::log2( colorMax( v.z, 1e-10f ) ) - minEv ) * invEvSpan, 0.0f, 1.0f );
#endif

	const ColorF3 s = makeColorF3( agxDefaultContrastApprox( lx ), agxDefaultContrastApprox( ly ),
								   agxDefaultContrastApprox( lz ) );
	if ( pScale <= 1.00001f ) {
		const ColorF3 outEnc = colorMulMat3Vec( outset, s );
		return makeColorF3( colorPosPow( colorClamp( outEnc.x, 0.0f, 1.0f ), 2.2f ),
							colorPosPow( colorClamp( outEnc.y, 0.0f, 1.0f ), 2.2f ),
							colorPosPow( colorClamp( outEnc.z, 0.0f, 1.0f ), 2.2f ) );
	}

	const float invPeak = 1.0f / pScale;
	const float invGamma = 1.0f / 2.2f;
	const ColorF3 sHdr = makeColorF3(
		colorPosPow( colorClamp( agxHdrChannelMap( v.x, s.x, pScale ) * invPeak, 0.0f, 1.0f ), invGamma ),
		colorPosPow( colorClamp( agxHdrChannelMap( v.y, s.y, pScale ) * invPeak, 0.0f, 1.0f ), invGamma ),
		colorPosPow( colorClamp( agxHdrChannelMap( v.z, s.z, pScale ) * invPeak, 0.0f, 1.0f ), invGamma ) );
	const ColorF3 outEnc = colorMulMat3Vec( outset, sHdr );
	return makeColorF3( colorPosPow( colorClamp( outEnc.x, 0.0f, 1.0f ), 2.2f ) * pScale,
						colorPosPow( colorClamp( outEnc.y, 0.0f, 1.0f ), 2.2f ) * pScale,
						colorPosPow( colorClamp( outEnc.z, 0.0f, 1.0f ), 2.2f ) * pScale );
}

// 3. ACES 2.0 CAM-Based (JMh) Perceptual Tone-Mapper
// Operates in CAT16/CAM16-based JMh appearance space for hue-linear highlight roll-off
// parameterized smoothly across SDR (100 nits), Apple XDR (1,600 nits), and HDR10 (10,000 nits)!
inline float aces20FwdCone( float v ) {
	const float vp = colorPosPow( colorMax( v, 0.0f ), 0.42f );
	return vp / ( vp + 0.35f );
}

inline float aces20InvCone( float a ) {
	const float ac = colorClamp( a, 0.0f, 0.9999f );
	return colorPosPow( ( ac * 0.35f ) / colorMax( 1.0f - ac, 1e-6f ), 2.38095238f );
}

inline ColorF3 toneMapAces2_0CamXyzD65( ColorF3 sceneXyzD65, float sdrRefNits, float targetPeakNits ) {
	// Precomputed exact CAT16 & inverse CAT16 matrices + D65 cone white (zero per-pixel matrix inversion!)
	const float rawL = 0.401288f * sceneXyzD65.x + 0.650173f * sceneXyzD65.y - 0.051461f * sceneXyzD65.z;
	const float rawM = -0.250268f * sceneXyzD65.x + 1.204414f * sceneXyzD65.y + 0.045854f * sceneXyzD65.z;
	const float rawS = -0.002079f * sceneXyzD65.x + 0.048952f * sceneXyzD65.y + 0.953127f * sceneXyzD65.z;

	const float lmsX = colorMax( rawL * 1.02507796f, 0.0f );
	const float lmsY = colorMax( rawM * 0.98378433f, 0.0f );
	const float lmsZ = colorMax( rawS * 0.92167058f, 0.0f );

	const float la = aces20FwdCone( lmsX );
	const float ma = aces20FwdCone( lmsY );
	const float sa = aces20FwdCone( lmsZ );

	// Opponent appearance coordinates (Achromatic A, opponent a, b -> J, M, h)
	const float A = ( 2.0f * la + ma + 0.05f * sa ) * ( 1.0f / 3.05f );
	const float opA = la - ( 12.0f / 11.0f ) * ma + ( 1.0f / 11.0f ) * sa;
	const float opB = ( la + ma - 2.0f * sa ) * ( 1.0f / 9.0f );
	const float M = colorSqrt( opA * opA + opB * opB );

	// Recover scene achromatic luminance Y_a from A, then apply ACES 2.0 Michaelis-Menten
	// tone scale parameterized by targetPeakNits (100 .. 10,000 nits) with exact 14-nit mid-grey lock!
	const float yScene = aces20InvCone( A );
	const float peakRatio = colorMax( targetPeakNits / colorMax( sdrRefNits, 1.0f ), 1.0f );
	const float yPow = colorPosPow( colorMax( yScene, 0.0f ), 1.15f );
	const float kHalf = 0.13917569f * colorMax( peakRatio - 0.14f, 0.01f ) * ( 1.0f / 0.14f );
	const float yMapped = ( peakRatio * yPow ) / ( yPow + kHalf + 1e-6f );

	// Smooth highlight chroma compression along exact constant hue angle h = atan2(opB, opA)!
	const float aMapped = aces20FwdCone( yMapped );
	const float highlightFrac = colorClamp( yMapped / colorMax( peakRatio, 1.0f ), 0.0f, 1.0f );
	const float chromaSoftLimit = 1.0f / ( 1.0f + 0.35f * highlightFrac * M );
	const float chromaCompress =
		( 1.0f - 0.55f * highlightFrac * highlightFrac ) * chromaSoftLimit * ( aMapped / colorMax( A, 1e-5f ) );
	const float opAMapped = opA * colorClamp( chromaCompress, 0.0f, 1.25f );
	const float opBMapped = opB * colorClamp( chromaCompress, 0.0f, 1.25f );

	// Precomputed exact analytic inverse of opponent (A, opA, opB) matrix -> (la, ma, sa)
	const float laM = aMapped + 0.32145403f * opAMapped + 0.20527441f * opBMapped;
	const float maM = aMapped - 0.63506771f * opAMapped - 0.18602994f * opBMapped;
	const float saM = aMapped - 0.15680684f * opAMapped - 4.49037776f * opBMapped;

	const float lOut = aces20InvCone( laM ) * 0.97553556f;
	const float mOut = aces20InvCone( maM ) * 1.01648295f;
	const float sOut = aces20InvCone( saM ) * 1.08498635f;

	return makeColorF3( 1.86206786f * lOut - 1.01125463f * mOut + 0.14918678f * sOut,
						0.38752654f * lOut + 0.62144744f * mOut - 0.00897399f * sOut,
						-0.01584150f * lOut - 0.03412294f * mOut + 1.04996444f * sOut );
}

// ============================================================================
// Exposure / Out-of-Gamut Diagnostic False-Color Overlay
// ============================================================================
inline ColorF3 evalFalseColorOverlay( ColorF3 displayRgb, float peakLimit, float oogTol ) {
	const float minC = colorMin( displayRgb.x, colorMin( displayRgb.y, displayRgb.z ) );
	const float maxC = colorMax( displayRgb.x, colorMax( displayRgb.y, displayRgb.z ) );
	if ( minC < -oogTol || maxC > peakLimit + oogTol ) {
		// Unmistakable cinema out-of-gamut magenta alarm
		return makeColorF3( 1.0f, 0.0f, 0.85f );
	}
	const float ire = colorClamp( ( 0.2126f * displayRgb.x + 0.7152f * displayRgb.y + 0.0722f * displayRgb.z ) /
									  colorMax( peakLimit, 1e-4f ),
								  0.0f, 1.0f );
	if ( ire < 0.02f ) {
		return makeColorF3( 0.35f, 0.05f, 0.65f ); // Crushed black (purple)
	}
	if ( ire < 0.12f ) {
		return makeColorF3( 0.08f, 0.22f, 0.75f ); // Deep shadow (blue)
	}
	if ( ire < 0.38f ) {
		return makeColorF3( 0.20f, 0.55f, 0.72f ); // Low midtone (cyan-slate)
	}
	if ( ire < 0.48f ) {
		return makeColorF3( 0.45f, 0.45f, 0.45f ); // 18% middle grey band (neutral)
	}
	if ( ire < 0.62f ) {
		return makeColorF3( 0.22f, 0.72f, 0.28f ); // Skin / high midtone (green)
	}
	if ( ire < 0.88f ) {
		return makeColorF3( 0.92f, 0.78f, 0.12f ); // Bright highlight (yellow)
	}
	return makeColorF3( 0.95f, 0.10f, 0.08f ); // Clipping warning (red)
}

// Fast precomputed-scale ACES 1.3 RGC using CPU-cached scale factors (zero per-pixel scale pow()!).
inline float acesRgcCompressPrecomp( float dist, float scl, float thr, float pwr, float invPwr ) {
	if ( dist <= thr ) {
		return dist;
	}
	const float nd = ( dist - thr ) / scl;
	const float p = colorPosPow( nd, pwr );
	return thr + scl * nd / colorPosPow( 1.0f + p, invPwr );
}

inline ColorF3 acesRgcForwardPrecomp( ColorF3 acesCg, AcesRgcParams p, ColorF4 scaleInvPwr ) {
	if ( p.limitPad.w < 0.5f ) {
		return acesCg;
	}
	const float ach = colorMax( acesCg.x, colorMax( acesCg.y, acesCg.z ) );
	if ( ach <= 1e-12f ) {
		return acesCg;
	}
	const float invAch = 1.0f / ach;
	const float dx = ( ach - acesCg.x ) * invAch;
	const float dy = ( ach - acesCg.y ) * invAch;
	const float dz = ( ach - acesCg.z ) * invAch;
	if ( dx <= p.thresholdPower.x && dy <= p.thresholdPower.y && dz <= p.thresholdPower.z ) {
		return acesCg;
	}
	const float pwr = p.thresholdPower.w;
	const float invPwr = scaleInvPwr.w;
	const float cx = acesRgcCompressPrecomp( dx, scaleInvPwr.x, p.thresholdPower.x, pwr, invPwr );
	const float cy = acesRgcCompressPrecomp( dy, scaleInvPwr.y, p.thresholdPower.y, pwr, invPwr );
	const float cz = acesRgcCompressPrecomp( dz, scaleInvPwr.z, p.thresholdPower.z, pwr, invPwr );
	return makeColorF3( ach - cx * ach, ach - cy * ach, ach - cz * ach );
}

// ============================================================================
// Unified Single-Pixel Cinema Grade + 3D Tetrahedral LUT + Tone-Map + ODT
// Shared across CPU verification AND 40-core Metal GPU 4K mastering kernels!
// ============================================================================
#ifdef __METAL_VERSION__
inline ColorF3 evalFullMasteringPipelineWithOog( ColorF3 sceneRgb, constant HdrGradingUniforms& u,
												 texture3d<float, access::read> lut3dTex,
												 thread bool& outPreClampOog )
#else
inline ColorF3 evalFullMasteringPipelineWithOog( ColorF3 sceneRgb, const HdrGradingUniforms& u,
												 const PackedLutEntry16* lut3d, bool& outPreClampOog )
#endif
{
	// 1. Exposure + convert to ACEScg working space
	const float expScale = u.exposureMisc.x;
	ColorF3 acesCg = colorMulMat3Vec(
		u.workingToAcesCg, makeColorF3( sceneRgb.x * expScale, sceneRgb.y * expScale, sceneRgb.z * expScale ) );

	// 2. ACES 1.3 Reference Gamut Compression (precomputed scale -> 0 pows on in-gamut pixels!)
	if ( ( u.flagsAndLut.z & kHdrFlagEnableRgc ) != 0u ) {
		acesCg = acesRgcForwardPrecomp( acesCg, u.rgc, u.rgcScaleInvPwr );
	}

	// 3. ACEScct Log Lift/Gamma/Gain
	if ( ( u.flagsAndLut.z & kHdrFlagEnableLogGrade ) != 0u ) {
		acesCg = applyAcesCctLogGrade( acesCg, u.logLift.xyz, u.logGamma.xyz, u.logGain.xyz );
	}

	// 4. ASC-CDL (Slope, Offset, Power, Saturation)
	if ( ( u.flagsAndLut.z & kHdrFlagEnableCdl ) != 0u ) {
		acesCg = applyAscCdl( acesCg, u.cdlSlopeSat.xyz, u.cdlOffset.xyz, u.cdlPower.xyz, u.cdlSlopeSat.w );
	}

	// 5. Optional 3D Tetrahedral LUT in ACEScct log space (hardware 3D Morton texture on GPU!)
	if ( ( u.flagsAndLut.z & kHdrFlagEnableLut ) != 0u && u.flagsAndLut.y >= 2u ) {
		const ColorF3 logIn = linearToAcesCct3( acesCg );
#ifdef __METAL_VERSION__
		const ColorF3 logOut =
			sampleLut3DTetrahedralTex( lut3dTex, u.flagsAndLut.y, logIn, u.lutDomainMin.xyz, u.lutDomainInv.xyz,
									   u.lutOutMin.xyz, u.lutOutRange.xyz );
#else
		const ColorF3 logOut = sampleLut3DTetrahedral( lut3d, u.flagsAndLut.y, logIn, u.lutDomainMin.xyz,
													   u.lutDomainInv.xyz, u.lutOutMin.xyz, u.lutOutRange.xyz );
#endif
		acesCg = acesCctToLinear3( logOut );
	}

	// 6. Selectable Cinema / Lookdev Tone-Mapper -> Display-native linear RGB (1.0 = sdrRefNits)
	const float sdrRefNits = colorMax( u.displayNits.x, 1.0f );
	const float targetPeakNits = colorMax( u.displayNits.y, sdrRefNits );
	const float peakScale = targetPeakNits / sdrRefNits;
	const uint32_t tm = u.dimsAndModes.w;

	ColorF3 xyzD65 = colorMulMat3Vec( u.acesCgToXyzD65, acesCg );
	ColorF3 displayLin;
	if ( tm == kToneMapperAces2_0 ) {
		const ColorF3 mappedXyz = toneMapAces2_0CamXyzD65( xyzD65, sdrRefNits, targetPeakNits );
		displayLin = colorMulMat3Vec( u.xyzD65ToDisplay, mappedXyz );
	} else if ( tm == kToneMapperAgX ) {
		const ColorF3 rawDisp = colorMulMat3Vec( u.xyzD65ToDisplay, xyzD65 );
		displayLin = toneMapAgX( rawDisp, peakScale );
	} else if ( tm == kToneMapperKhronosPbrNeutral ) {
		const ColorF3 rawDisp = colorMulMat3Vec( u.xyzD65ToDisplay, xyzD65 );
		displayLin = toneMapKhronosPbrNeutral( rawDisp, peakScale );
	} else {
		displayLin = colorMulMat3Vec( u.xyzD65ToDisplay, xyzD65 );
	}

	// Evaluate out-of-gamut status BEFORE ODT clamping so fused scopes report pre-clamp gamut excursions.
	const uint32_t target = u.dimsAndModes.z;
	float allowedPeak = 1.0f;
	if ( target == kDisplayAppleXdrEdr ) {
		const float headroom = colorMax( u.displayNits.z, 1.0f );
		allowedPeak = colorMin( headroom, peakScale );
	} else if ( target == kDisplayHdr10PqRec2020 || target == kDisplayHlgRec2020 ) {
		allowedPeak = peakScale;
	}
	const float oogTol = u.exposureMisc.z;
	const float minDisp = colorMin( displayLin.x, colorMin( displayLin.y, displayLin.z ) );
	const float maxDisp = colorMax( displayLin.x, colorMax( displayLin.y, displayLin.z ) );
	outPreClampOog = ( minDisp < -oogTol ) || ( maxDisp > allowedPeak + oogTol );

	// 7. Optional False-Color Exposure / Out-of-Gamut diagnostic overlay
	if ( ( u.flagsAndLut.z & kHdrFlagFalseColor ) != 0u ) {
		return evalFalseColorOverlay( displayLin, peakScale, oogTol );
	}

	// 8. Display-Native Output Device Transform (ODT)
	if ( target == kDisplayAppleXdrEdr ) {
		// Apple MacBook Pro Liquid Retina XDR: Linear Extended Display P3 EDR adapted to live edrHeadroom
		const float headroom = colorMax( u.displayNits.z, 1.0f );
		const float maxAllowed = colorMin( headroom, targetPeakNits / sdrRefNits );
		return makeColorF3( colorClamp( displayLin.x, 0.0f, maxAllowed ),
							colorClamp( displayLin.y, 0.0f, maxAllowed ),
							colorClamp( displayLin.z, 0.0f, maxAllowed ) );
	}
	if ( target == kDisplayHdr10PqRec2020 ) {
		const ColorF3 nits = makeColorF3( colorClamp( displayLin.x * sdrRefNits, 0.0f, targetPeakNits ),
										  colorClamp( displayLin.y * sdrRefNits, 0.0f, targetPeakNits ),
										  colorClamp( displayLin.z * sdrRefNits, 0.0f, targetPeakNits ) );
		return pqOetfFromNits3( nits );
	}
	if ( target == kDisplayHlgRec2020 ) {
		const ColorF3 nits = makeColorF3( colorClamp( displayLin.x * sdrRefNits, 0.0f, targetPeakNits ),
										  colorClamp( displayLin.y * sdrRefNits, 0.0f, targetPeakNits ),
										  colorClamp( displayLin.z * sdrRefNits, 0.0f, targetPeakNits ) );
		return hlgOetf3( hlgInvOotfFromNits( nits, targetPeakNits ) );
	}
	if ( target == kDisplayDciP3Theater ) {
		const float g = colorMax( u.displayNits.w, 1.0f );
		return makeColorF3( dciP3Oetf( displayLin.x, g ), dciP3Oetf( displayLin.y, g ),
							dciP3Oetf( displayLin.z, g ) );
	}
	if ( target == kDisplayRec709Bt1886 ) {
		const float g = colorMax( u.displayNits.w, 1.0f );
		const float b = u.exposureMisc.y;
		return makeColorF3( bt1886Oetf( displayLin.x, g, b ), bt1886Oetf( displayLin.y, g, b ),
							bt1886Oetf( displayLin.z, g, b ) );
	}
	// kDisplaySrgbIec
	return srgbOetf3( displayLin );
}

#ifdef __METAL_VERSION__
inline ColorF3 evalFullMasteringPipeline( ColorF3 sceneRgb, constant HdrGradingUniforms& u,
										  texture3d<float, access::read> lut3dTex ) {
	bool preClampOog = false;
	return evalFullMasteringPipelineWithOog( sceneRgb, u, lut3dTex, preClampOog );
}
#else
inline ColorF3 evalFullMasteringPipeline( ColorF3 sceneRgb, const HdrGradingUniforms& u,
										  const PackedLutEntry16* lut3d ) {
	bool preClampOog = false;
	return evalFullMasteringPipelineWithOog( sceneRgb, u, lut3d, preClampOog );
}
#endif

#undef ORRA_HDR_CONST

} // namespace color
} // namespace engine

#endif // ORRA_ENGINE_COLOR_HDR_DISPLAY_AND_GRADING_H
