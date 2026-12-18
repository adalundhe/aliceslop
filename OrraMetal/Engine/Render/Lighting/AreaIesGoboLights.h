#pragma once
#ifndef ORRA_RENDER_LIGHTING_AREA_IES_GOBO_LIGHTS_H
#define ORRA_RENDER_LIGHTING_AREA_IES_GOBO_LIGHTS_H

// ============================================================================
// Analytic LTC Area Lights (Heitz et al. SIGGRAPH 2016),
// Real IESNA LM-63 Photometric Profiles, Projected Gobos & Volumetric God-Rays
//
// Features:
//  - Noise-free specular & diffuse analytic LTC evaluation for:
//      Rect (softbox/window) with physical 4-flap barn-door plane clipping,
//      Disk (lantern/moon lens),
//      Tube/Capsule (neon/gas-bar/glowing blade),
//      Arbitrary Convex Polygon (<= 8 vertices)
//  - Compact shared 32 KiB LTC LUT (two 64x32 RGBA16F tables: M_inv + Amp)
//  - Filtered emitter-texture sampling (stained glass / emissive screens)
//  - Compact 64x64 R16F polar IES LM-63 candela LUT evaluator
//  - Projected Gobo / Cookie / Stained-Glass masks modulating BOTH direct
//    surface illumination and volumetric god-ray scattering
//  - SI Photometric units (Lumens, Candela, Lux, Nits, EV100), Planckian
//    Kelvin Blackbody [1800 K..15000 K] + +/-Duv green-magenta tint, and
//    5 physical flicker waveforms
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in cm
// ============================================================================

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
using AreaF2 = float2;
using AreaF3 = float3;
using AreaF4 = float4;
using AreaU4 = uint4;
#define ORRA_AREA_CONST constant
#define ORRA_AREA_THREAD thread
#else
using AreaF2 = simd_float2;
using AreaF3 = simd_float3;
using AreaF4 = simd_float4;
using AreaU4 = simd_uint4;
#define ORRA_AREA_CONST inline constexpr
#define ORRA_AREA_THREAD
#endif

ORRA_AREA_CONST float kAreaPi = 3.14159265358979323846f;
ORRA_AREA_CONST float kAreaTwoPi = 6.28318530717958647692f;
ORRA_AREA_CONST float kAreaHalfPi = 1.57079632679489661923f;
ORRA_AREA_CONST float kAreaInvPi = 0.31830988618379067154f;
ORRA_AREA_CONST float kAreaInvFourPi = 0.07957747154594766788f;
ORRA_AREA_CONST float kAreaCmToM = 0.01f;
ORRA_AREA_CONST float kAreaMToCm = 100.0f;

ORRA_AREA_CONST uint32_t kLtcLutDefaultWidth = 64u;
ORRA_AREA_CONST uint32_t kLtcLutDefaultHeight = 32u;
ORRA_AREA_CONST uint32_t kIesLutDefaultDim = 64u;
ORRA_AREA_CONST uint32_t kGoboDefaultDim = 128u;
ORRA_AREA_CONST uint32_t kAreaMaxPolyVerts = 8u;
ORRA_AREA_CONST uint32_t kAreaMaxClipVerts = 16u;
ORRA_AREA_CONST uint32_t kAreaInvalidTexSlice = 0xFFFFu;

enum AreaLightShape : uint32_t {
	kAreaShapeRect = 0u,
	kAreaShapeDisk = 1u,
	kAreaShapeTube = 2u,
	kAreaShapePolygon = 3u,
	kAreaShapeIesSpot = 4u,
	kAreaShapePoint = 5u,
};

enum AreaLightFlags : uint32_t {
	kAreaFlagNone = 0u,
	kAreaFlagTwoSided = 1u << 0,
	kAreaFlagBarnDoors = 1u << 1,
	kAreaFlagTexturedEmitter = 1u << 2,
	kAreaFlagUseIes = 1u << 3,
	kAreaFlagUseGobo = 1u << 4,
	kAreaFlagNegativeFill = 1u << 5,
	kAreaFlagBounceCard = 1u << 6,
	kAreaFlagVolumetricGodRays = 1u << 7,
	kAreaFlagSpotCone = 1u << 8,
};

enum PhotometricUnit : uint32_t {
	kPhotometricLumens = 0u,
	kPhotometricCandela = 1u,
	kPhotometricLux = 2u,
	kPhotometricNits = 3u,
	kPhotometricEv100 = 4u,
};

enum FlickerWaveform : uint32_t {
	kFlickerSteady = 0u,
	kFlickerCandleDraft = 1u,
	kFlickerGasMantle = 2u,
	kFlickerFluorescentBallast = 3u,
	kFlickerArcWelder = 4u,
	kFlickerLightningBolt = 5u,
};

enum AreaEvalFlags : uint32_t {
	kAreaEvalNone = 0u,
	kAreaEvalBarnDoors = 1u << 0,
	kAreaEvalTexturedEmitters = 1u << 1,
	kAreaEvalVolumetricGobos = 1u << 2,
};

// Compact 128-byte (exact Apple Silicon cache line) unified GPU area/IES/gobo light record.
struct AreaLightGpu {
	AreaF4 posRadiusCm;	   // xyz = center (or tube A) in cm, w = influence radius cm (<=0 unbounded)
	AreaF4 tangentHalfW;   // xyz = unit local X tangent (or tube B in cm), w = halfWidth cm (or tube radius cm,
						   // or cosInner for Spot)
	AreaF4 bitangentHalfH; // xyz = unit local Y bitangent (or tube unit axis), w = halfHeight cm (or halfLen
						   // cm, or cosOuter for Spot)
	AreaF4 normalPeak; // xyz = unit local +Z forward emission dir, w = luminance (nits) or peak candela (cd)
	AreaF4
		colorScale; // rgb = linear luminance-normalized color, w = intensity/flicker scale (<0 negative fill)
	AreaF4 barnDoorsRad;	// x = left, y = right, z = top, w = bottom inward angles (rad; 0 = wide open)
	AreaU4 meta;			// x = shape | (flags << 8), y = iesSlice | (goboSlice << 16),
							// z = polyOffset | (polyCount << 24), w = emitterSlice | (flickerType << 16)
	uint32_t channelMaskLo; // Low 32 bits of 64-bit Light Linking mask
	uint32_t channelMaskHi; // High 32 bits of 64-bit Light Linking mask
	float goboTanHalfFov;	// tan(halfFov) for frustum gobo/cookie projection
	float flickerSeed;		// Deterministic phase/seed for physical flicker waveforms
};
static_assert( sizeof( AreaLightGpu ) == 128, "AreaLightGpu must be exactly 128 bytes" );

// Surface evaluation query (80 bytes, exact linear albedo with zero 8-bit quantization).
struct AreaSurfaceQuery {
	AreaF4 posRough;	  // xyz = world position (cm), w = perceptual roughness [0.04..1.0]
	AreaF4 normalMetal;	  // xyz = unit surface normal, w = metallic [0..1]
	AreaF4 viewDirF0;	  // xyz = unit view direction toward camera, w = dielectric F0 (default 0.04)
	AreaF4 albedoAmbient; // rgb = linear diffuse albedo [0..1], w = local ambient luminance (for negative-fill)
	AreaU4 channelMaskFlags; // x = receiver mask lo32, y = receiver mask hi32, z = flags, w = reserved
};
static_assert( sizeof( AreaSurfaceQuery ) == 80, "AreaSurfaceQuery must be 80 bytes" );

// Evaluated diffuse, specular, and total linear HDR reflected radiance (48 bytes).
struct AreaShadeResult {
	AreaF4 diffuseRgb;	// rgb = diffuse reflected radiance, w = accumulated diffuse form factor
	AreaF4 specularRgb; // rgb = specular reflected radiance, w = accumulated specular LTC integral
	AreaF4 totalRgb;	// rgb = total combined radiance (clamped >= 0), w = diagnostic ies*gobo gain
};
static_assert( sizeof( AreaShadeResult ) == 48, "AreaShadeResult must be 48 bytes" );

// Volumetric god-ray query sampling projected gobo masks along a camera ray (48 bytes).
struct VolumetricGoboQuery {
	AreaF4 rayOriginTMax; // xyz = ray origin (cm), w = march distance (cm)
	AreaF4 rayDirSigma;	  // xyz = unit ray direction, w = scattering coefficient sigma_s (cm^-1)
	AreaF4 phaseAndMeta;  // x = Henyey-Greenstein g, y = lightIndex (as float), z = channelMaskLo, w = reserved
};
static_assert( sizeof( VolumetricGoboQuery ) == 48, "VolumetricGoboQuery must be 48 bytes" );

// Compute dispatch uniforms (32 bytes).
struct AreaEvalUniforms {
	AreaU4 countsFlags; // x = queryCount, y = lightCount, z = AreaEvalFlags, w = polyVertTotal
	AreaF4 timeMeta;	// x = timeSec, y = volumetricSteps, z = ltcLutWidth, w = ltcLutHeight
};
static_assert( sizeof( AreaEvalUniforms ) == 32, "AreaEvalUniforms must be 32 bytes" );

// ============================================================================
// Portable Math Helpers (CPU / Metal Parity)
// ============================================================================
inline float areaClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float areaAbs( float x ) {
	return x < 0.0f ? -x : x;
}

inline float areaSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float areaSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float areaCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float areaTan( float x ) {
#ifdef __METAL_VERSION__
	return tan( x );
#else
	return std::tan( x );
#endif
}

inline float areaAcos( float x ) {
	const float c = areaClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return acos( c );
#else
	return std::acos( c );
#endif
}

inline float areaAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float areaExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float areaExp2( float x ) {
#ifdef __METAL_VERSION__
	return exp2( x );
#else
	return std::exp2( x );
#endif
}

inline float areaFract( float x ) {
#ifdef __METAL_VERSION__
	return fract( x );
#else
	return x - std::floor( x );
#endif
}

inline float areaDot3( AreaF3 a, AreaF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline AreaF3 areaCross3( AreaF3 a, AreaF3 b ) {
	return AreaF3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline AreaF3 areaNormalize3( AreaF3 v ) {
	const float lenSq = areaDot3( v, v );
	if ( lenSq <= 1e-12f ) {
		return AreaF3{ 0.0f, 0.0f, 1.0f };
	}
	const float inv = 1.0f / areaSqrt( lenSq );
	return AreaF3{ v.x * inv, v.y * inv, v.z * inv };
}

inline float areaLuminance( AreaF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

// ============================================================================
// SI Photometric Unit Conversions
// ============================================================================
inline float photometricLumensToCandelaIsotropic( float lumens ) {
	return ( lumens > 0.0f ? lumens : 0.0f ) * kAreaInvFourPi;
}

inline float photometricLumensToNitsArea( float lumens, float areaM2 ) {
	const float denom = kAreaPi * ( areaM2 > 1e-6f ? areaM2 : 1e-6f );
	return ( lumens > 0.0f ? lumens : 0.0f ) / denom;
}

inline float photometricLuxToCandela( float lux, float refDistM ) {
	const float d = refDistM > 1e-4f ? refDistM : 1e-4f;
	return ( lux > 0.0f ? lux : 0.0f ) * d * d;
}

// ISO 2720: L_avg = 2^(EV100 - 3) cd/m^2 (K = 12.5, S = 100 -> 12.5 / 100 = 2^-3).
inline float photometricEv100ToNits( float ev100 ) {
	return areaExp2( ev100 - 3.0f );
}

// ISO 2720 incident illuminance: E = 2.5 * 2^EV100 lx (C = 250, S = 100 -> 2.5).
inline float photometricEv100ToLux( float ev100 ) {
	return 2.5f * areaExp2( ev100 );
}

// ============================================================================
// Planckian Kelvin Blackbody [1800 K..15000 K] + Tint (+/-Duv in CIE 1960 UCS)
// Returns luminance-normalized (Y = 1.0) linear Rec.709 sRGB chromaticity tint.
// ============================================================================
inline AreaF2 areaPlanckianXy( float kelvin ) {
	const float T = areaClamp( kelvin, 1667.0f, 25000.0f );
	const float invT = 1000.0f / T;
	const float invT2 = invT * invT;
	const float invT3 = invT2 * invT;

	float xc = 0.0f;
	if ( T <= 4000.0f ) {
		xc = -0.2661239f * invT3 - 0.2343589f * invT2 + 0.8776956f * invT + 0.179910f;
	} else {
		xc = -3.0258469f * invT3 + 2.1070379f * invT2 + 0.2226347f * invT + 0.240390f;
	}

	const float x2 = xc * xc;
	const float x3 = x2 * xc;
	float yc = 0.0f;
	if ( T <= 2222.0f ) {
		yc = -1.1063814f * x3 - 1.34811020f * x2 + 2.18555832f * xc - 0.20219683f;
	} else if ( T <= 4000.0f ) {
		yc = -0.9549476f * x3 - 1.37418593f * x2 + 2.09137015f * xc - 0.16748867f;
	} else {
		yc = 3.0817580f * x3 - 5.87338670f * x2 + 3.75112997f * xc - 0.37001483f;
	}
	return AreaF2{ xc, yc };
}

inline AreaF2 areaXyToUcs1960( AreaF2 xy ) {
	const float denom = -2.0f * xy.x + 12.0f * xy.y + 3.0f;
	const float invD = 1.0f / ( denom > 1e-5f ? denom : 1e-5f );
	return AreaF2{ 4.0f * xy.x * invD, 6.0f * xy.y * invD };
}

inline AreaF2 areaUcs1960ToXy( AreaF2 uv ) {
	const float denom = 2.0f * uv.x - 8.0f * uv.y + 4.0f;
	const float invD = 1.0f / ( denom > 1e-5f ? denom : 1e-5f );
	return AreaF2{ 3.0f * uv.x * invD, 2.0f * uv.y * invD };
}

inline AreaF3 areaKelvinDuvToLinearRgb( float kelvin, float duv ) {
	const float clampedK = areaClamp( kelvin, 1800.0f, 15000.0f );
	const float clampedDuv = areaClamp( duv, -0.05f, 0.05f );

	const AreaF2 xy0 = areaPlanckianXy( clampedK );
	AreaF2 uv = areaXyToUcs1960( xy0 );

	if ( areaAbs( clampedDuv ) > 1e-6f ) {
		const float kHi = areaClamp( clampedK + 25.0f, 1800.0f, 15000.0f );
		const float kLo = areaClamp( clampedK - 25.0f, 1800.0f, 15000.0f );
		const AreaF2 uvHi = areaXyToUcs1960( areaPlanckianXy( kHi ) );
		const AreaF2 uvLo = areaXyToUcs1960( areaPlanckianXy( kLo ) );
		// Locus moves toward lower u as T increases; perpendicular pointing +v (green) is (-dv, du) or (dv,
		// -du)
		const float tu = uvHi.x - uvLo.x;
		const float tv = uvHi.y - uvLo.y;
		const float tLen = areaSqrt( tu * tu + tv * tv );
		if ( tLen > 1e-7f ) {
			// Ensure normal points toward +v (green) so +Duv adds green and -Duv adds magenta
			float nu = -tv / tLen;
			float nv = tu / tLen;
			if ( nv < 0.0f ) {
				nu = -nu;
				nv = -nv;
			}
			uv.x += nu * clampedDuv;
			uv.y += nv * clampedDuv;
		}
	}

	const AreaF2 xy = areaUcs1960ToXy( uv );
	const float ySafe = xy.y > 1e-4f ? xy.y : 1e-4f;
	const float X = xy.x / ySafe;
	const float Y = 1.0f;
	const float Z = ( 1.0f - xy.x - xy.y ) / ySafe;

	// Exact CIE XYZ -> Linear Rec.709 / sRGB matrix
	float r = 3.2409699419f * X - 1.5373831776f * Y - 0.4986107603f * Z;
	float g = -0.9692436363f * X + 1.8759675015f * Y + 0.0415550574f * Z;
	float b = 0.0556300797f * X - 0.2039769589f * Y + 1.0569715142f * Z;
	r = r > 0.0f ? r : 0.0f;
	g = g > 0.0f ? g : 0.0f;
	b = b > 0.0f ? b : 0.0f;

	const float lum = areaLuminance( AreaF3{ r, g, b } );
	if ( lum > 1e-6f ) {
		const float invL = 1.0f / lum;
		r *= invL;
		g *= invL;
		b *= invL;
	}
	return AreaF3{ r, g, b };
}

// ============================================================================
// Physical Light Flicker Waveforms
// ============================================================================
inline float areaHash11( float p ) {
	float x = areaFract( p * 0.1031f );
	x *= x + 33.33f;
	x *= x + x;
	return areaFract( x );
}

inline float areaEvalFlickerWaveform( uint32_t waveform, float timeSec, float seed ) {
	if ( waveform == kFlickerSteady ) {
		return 1.0f;
	}
	const float t = timeSec + seed * 13.37f;
	if ( waveform == kFlickerCandleDraft ) {
		// Convective wax-flame oscillation (3..14 Hz) with asymmetric draft dips
		const float s1 = areaSin( t * 19.7f ) * 0.12f;
		const float s2 = areaSin( t * 43.1f + 1.3f ) * 0.07f;
		const float s3 = areaSin( t * 81.9f + 2.7f ) * 0.04f;
		const float gust = areaSin( t * 4.3f + 0.5f );
		const float dip = gust > 0.72f ? -( gust - 0.72f ) * 1.15f : 0.0f;
		return areaClamp( 1.0f + s1 + s2 + s3 + dip, 0.35f, 1.30f );
	}
	if ( waveform == kFlickerGasMantle ) {
		// Incandescent mantle core with subtle gas-line pressure flutter
		const float hiss = areaSin( t * 117.0f ) * 0.035f + areaSin( t * 193.0f + 1.1f ) * 0.025f;
		const float sway = areaSin( t * 9.4f ) * 0.03f;
		return areaClamp( 1.0f + hiss + sway, 0.85f, 1.12f );
	}
	if ( waveform == kFlickerFluorescentBallast ) {
		// 120 Hz AC mains ripple + stochastic aging starter dropouts
		const float ripple = 0.08f * areaSin( kAreaTwoPi * 120.0f * t );
		const float slot = areaFract( t * 3.5f );
		const float bucket = areaHash11( ( t * 3.5f ) - slot + seed * 17.0f );
		float stutter = 1.0f;
		if ( bucket > 0.82f && slot < 0.22f ) {
			stutter = ( areaFract( slot * 18.0f ) > 0.45f ) ? 0.12f : 1.08f;
		}
		return areaClamp( ( 1.0f + ripple ) * stutter, 0.08f, 1.18f );
	}
	if ( waveform == kFlickerArcWelder ) {
		// High-frequency chaotic plasma arc bursts
		const float stepT = t * 48.0f;
		const float f = areaFract( stepT );
		const float idx = stepT - f;
		const float h0 = areaHash11( idx + seed * 31.0f );
		const float h1 = areaHash11( idx + 1.0f + seed * 31.0f );
		const float noise = h0 + ( h1 - h0 ) * f;
		const float burstEnv = areaSin( t * 6.2f ) > -0.25f ? 1.0f : 0.08f;
		const float spike = noise > 0.65f ? ( 1.0f + ( noise - 0.65f ) * 4.5f ) : ( noise * 0.55f );
		return areaClamp( burstEnv * spike, 0.02f, 2.60f );
	}
	// kFlickerLightningBolt: sharp physical double-exponential return stroke + restrike
	const float cycleT = areaFract( t * 0.25f ) * 4.0f; // 4-second storm cycle
	float env = 0.0f;
	if ( cycleT < 0.45f ) {
		const float s0 = areaExp( -cycleT * 24.0f ) * ( 1.0f - areaExp( -cycleT * 900.0f ) );
		const float dt1 = cycleT - 0.11f;
		const float s1 =
			dt1 > 0.0f ? 0.72f * areaExp( -dt1 * 32.0f ) * ( 1.0f - areaExp( -dt1 * 800.0f ) ) : 0.0f;
		const float dt2 = cycleT - 0.22f;
		const float s2 = dt2 > 0.0f ? 0.40f * areaExp( -dt2 * 40.0f ) : 0.0f;
		env = s0 + s1 + s2;
	}
	return areaClamp( env, 0.0f, 1.5f );
}

// ============================================================================
// Heitz et al. (SIGGRAPH 2016) Analytic Linearly Transformed Cosines (LTC)
// Unified Singularity-Free Clipped Spherical Polygon Integrator
// ============================================================================

// Exact LTC LUT texture coordinates (Heitz 2016: u = roughness, v = sqrt(1 - cosTheta)).
inline AreaF2 ltcLookupUv( float roughness, float cosTheta, uint32_t lutW, uint32_t lutH ) {
	const float r = areaClamp( roughness, 0.04f, 1.0f );
	const float c = areaClamp( cosTheta, 0.0f, 1.0f );
	const float uNorm = ( r - 0.04f ) / ( 1.0f - 0.04f );
	const float vNorm = areaSqrt( areaClamp( 1.0f - c, 0.0f, 1.0f ) );
	const float invW = 1.0f / float( lutW );
	const float invH = 1.0f / float( lutH );
	return AreaF2{ uNorm * ( 1.0f - invW ) + 0.5f * invW, vNorm * ( 1.0f - invH ) + 0.5f * invH };
}

// Applies compact 4-parameter inverse LTC matrix M^{-1} = [[m00,0,m02],[0,1,0],[m20,0,m22]].
inline AreaF3 ltcTransformVec( AreaF4 invM, AreaF3 v ) {
	return AreaF3{ invM.x * v.x + invM.y * v.z, v.y, invM.z * v.x + invM.w * v.z };
}

// Clips a convex polygon against the half-space z >= 0 (Sutherland-Hodgman, zero allocs).
inline uint32_t ltcClipPolygonAboveZ0( const ORRA_AREA_THREAD AreaF3* inPoly, uint32_t inCount,
									   ORRA_AREA_THREAD AreaF3* outPoly ) {
	if ( inCount < 3u ) {
		return 0u;
	}
	uint32_t outCount = 0u;
	AreaF3 prev = inPoly[inCount - 1u];
	bool prevIn = prev.z >= 0.0f;
	for ( uint32_t i = 0u; i < inCount; ++i ) {
		const AreaF3 curr = inPoly[i];
		const bool currIn = curr.z >= 0.0f;
		if ( currIn != prevIn ) {
			const float dz = curr.z - prev.z;
			const float t = ( areaAbs( dz ) > 1e-8f ) ? ( -prev.z / dz ) : 0.0f;
			if ( outCount < kAreaMaxClipVerts ) {
				outPoly[outCount++] =
					AreaF3{ prev.x + t * ( curr.x - prev.x ), prev.y + t * ( curr.y - prev.y ), 0.0f };
			}
		}
		if ( currIn && outCount < kAreaMaxClipVerts ) {
			outPoly[outCount++] = curr;
		}
		prev = curr;
		prevIn = currIn;
	}
	return outCount;
}

// Exact Baum/Lambert vector irradiance edge integral on the unit sphere:
//   e(v1, v2) = (acos(v1.v2) / sqrt(1 - (v1.v2)^2)) * (v1 x v2)
// Returns z-component directly for clamped cosine integration over z >= 0.
inline float ltcEdgeIntegralZ( AreaF3 v1, AreaF3 v2 ) {
	const float x = areaClamp( areaDot3( v1, v2 ), -1.0f, 1.0f );
	const float cz = v1.x * v2.y - v1.y * v2.x;
	const float oneMinusX2 = 1.0f - x * x;
	if ( oneMinusX2 <= 1e-7f ) {
		// Smooth Taylor limit as x -> +1: acos(x)/sqrt(1-x^2) -> 1 + (1-x)/3
		if ( x >= 0.0f ) {
			return ( 1.0f + ( 1.0f - x ) * ( 1.0f / 3.0f ) ) * cz;
		}
		return 0.0f;
	}
	const float theta = areaAcos( x );
	return ( theta / areaSqrt( oneMinusX2 ) ) * cz;
}

// Evaluates exact analytic LTC clamped-cosine integral over a local-space convex polygon.
// `localVerts` are in the surface tangent frame (T1, T2, N) relative to the shading point.
inline float ltcIntegrateLocalPolygon( const ORRA_AREA_THREAD AreaF3* localVerts, uint32_t vertCount,
									   AreaF4 invM, bool twoSided ) {
	AreaF3 horizonClipped[kAreaMaxClipVerts];
	const uint32_t nH = ltcClipPolygonAboveZ0( localVerts, vertCount, horizonClipped );
	if ( nH < 3u ) {
		return 0.0f;
	}

	AreaF3 transformed[kAreaMaxClipVerts];
	for ( uint32_t i = 0u; i < nH; ++i ) {
		transformed[i] = ltcTransformVec( invM, horizonClipped[i] );
	}

	AreaF3 cosineClipped[kAreaMaxClipVerts];
	const uint32_t nC = ltcClipPolygonAboveZ0( transformed, nH, cosineClipped );
	if ( nC < 3u ) {
		return 0.0f;
	}

	for ( uint32_t i = 0u; i < nC; ++i ) {
		cosineClipped[i] = areaNormalize3( cosineClipped[i] );
	}

	float sumZ = 0.0f;
	for ( uint32_t i = 0u; i < nC; ++i ) {
		const uint32_t next = ( i + 1u < nC ) ? ( i + 1u ) : 0u;
		sumZ += ltcEdgeIntegralZ( cosineClipped[i], cosineClipped[next] );
	}
	const float formFactor = sumZ * ( 1.0f / kAreaTwoPi );
	const float result = twoSided ? areaAbs( formFactor ) : ( formFactor > 0.0f ? formFactor : 0.0f );
	return areaClamp( result, 0.0f, 1.0f );
}

// Physical 4-flap studio barn-door emitter rectangle clipping in light-local frame.
// Returns false if the shading point is completely flagged off by any barn door.
inline bool areaClipRectWithBarnDoors( AreaF3 localShadingPos, float halfW, float halfH, AreaF4 barnDoorsRad,
									   ORRA_AREA_THREAD float& outMinX, ORRA_AREA_THREAD float& outMaxX,
									   ORRA_AREA_THREAD float& outMinY, ORRA_AREA_THREAD float& outMaxY ) {
	outMinX = -halfW;
	outMaxX = halfW;
	outMinY = -halfH;
	outMaxY = halfH;

	const float pz = localShadingPos.z;
	if ( pz <= 1e-4f ) {
		return false;
	}

	// Left flap hinged at x = -halfW, tilted inward by barnDoorsRad.x
	if ( barnDoorsRad.x > 1e-4f ) {
		const float ang = areaClamp( barnDoorsRad.x, 0.0f, 1.48f );
		const float flapLen = halfW;
		const float tipX = -halfW + flapLen * areaSin( ang );
		const float tipZ = flapLen * areaCos( ang );
		if ( pz > tipZ + 1e-4f ) {
			const float cutX = ( pz * tipX - tipZ * localShadingPos.x ) / ( pz - tipZ );
			if ( cutX > outMinX ) {
				outMinX = cutX;
			}
		} else if ( localShadingPos.x < tipX ) {
			return false;
		}
	}

	// Right flap hinged at x = +halfW, tilted inward by barnDoorsRad.y
	if ( barnDoorsRad.y > 1e-4f ) {
		const float ang = areaClamp( barnDoorsRad.y, 0.0f, 1.48f );
		const float flapLen = halfW;
		const float tipX = halfW - flapLen * areaSin( ang );
		const float tipZ = flapLen * areaCos( ang );
		if ( pz > tipZ + 1e-4f ) {
			const float cutX = ( pz * tipX - tipZ * localShadingPos.x ) / ( pz - tipZ );
			if ( cutX < outMaxX ) {
				outMaxX = cutX;
			}
		} else if ( localShadingPos.x > tipX ) {
			return false;
		}
	}

	// Top flap hinged at y = +halfH, tilted inward by barnDoorsRad.z
	if ( barnDoorsRad.z > 1e-4f ) {
		const float ang = areaClamp( barnDoorsRad.z, 0.0f, 1.48f );
		const float flapLen = halfH;
		const float tipY = halfH - flapLen * areaSin( ang );
		const float tipZ = flapLen * areaCos( ang );
		if ( pz > tipZ + 1e-4f ) {
			const float cutY = ( pz * tipY - tipZ * localShadingPos.y ) / ( pz - tipZ );
			if ( cutY < outMaxY ) {
				outMaxY = cutY;
			}
		} else if ( localShadingPos.y > tipY ) {
			return false;
		}
	}

	// Bottom flap hinged at y = -halfH, tilted inward by barnDoorsRad.w
	if ( barnDoorsRad.w > 1e-4f ) {
		const float ang = areaClamp( barnDoorsRad.w, 0.0f, 1.48f );
		const float flapLen = halfH;
		const float tipY = -halfH + flapLen * areaSin( ang );
		const float tipZ = flapLen * areaCos( ang );
		if ( pz > tipZ + 1e-4f ) {
			const float cutY = ( pz * tipY - tipZ * localShadingPos.y ) / ( pz - tipZ );
			if ( cutY > outMinY ) {
				outMinY = cutY;
			}
		} else if ( localShadingPos.y < tipY ) {
			return false;
		}
	}

	return ( outMaxX > outMinX + 1e-4f ) && ( outMaxY > outMinY + 1e-4f );
}

// Computes local light-space projected Gobo UV in [0, 1]^2. Returns false if outside frustum.
inline bool areaProjectGoboUv( AreaF3 worldPointCm, AreaLightGpu light, ORRA_AREA_THREAD AreaF2& outUv ) {
	const AreaF3 delta = AreaF3{ worldPointCm.x - light.posRadiusCm.x, worldPointCm.y - light.posRadiusCm.y,
								 worldPointCm.z - light.posRadiusCm.z };
	const AreaF3 fwd = light.normalPeak.xyz;
	const float z = areaDot3( delta, fwd );
	if ( z <= 1e-3f ) {
		return false;
	}
	const float tanHalf = light.goboTanHalfFov > 1e-3f ? light.goboTanHalfFov : 0.7f;
	const float invSpan = 0.5f / ( z * tanHalf );
	const float x = areaDot3( delta, light.tangentHalfW.xyz );
	const float y = areaDot3( delta, light.bitangentHalfH.xyz );
	outUv = AreaF2{ 0.5f + x * invSpan, 0.5f + y * invSpan };
	return ( outUv.x >= 0.0f && outUv.x <= 1.0f && outUv.y >= 0.0f && outUv.y <= 1.0f );
}

// Computes IES LM-63 polar LUT UV (u = horizontal azimuth / 360 deg, v = vertical nadir / 180 deg).
inline AreaF2 areaIesPolarUv( AreaF3 lightToSurfaceDir, AreaLightGpu light ) {
	const AreaF3 fwd = light.normalPeak.xyz; // nadir / beam axis (theta = 0 deg)
	const float cosTheta = areaClamp( areaDot3( lightToSurfaceDir, fwd ), -1.0f, 1.0f );
	const float theta = areaAcos( cosTheta ); // [0, pi]
	const float x = areaDot3( lightToSurfaceDir, light.tangentHalfW.xyz );
	const float y = areaDot3( lightToSurfaceDir, light.bitangentHalfH.xyz );
	float phi = areaAtan2( y, x ); // [-pi, pi]
	if ( phi < 0.0f ) {
		phi += kAreaTwoPi;
	}
	return AreaF2{ phi * ( 1.0f / kAreaTwoPi ), theta * kAreaInvPi };
}

inline bool areaChannelMasksOverlap( uint32_t lightLo, uint32_t lightHi, uint32_t recvLo, uint32_t recvHi ) {
	return ( ( lightLo & recvLo ) | ( lightHi & recvHi ) ) != 0u;
}

#undef ORRA_AREA_CONST
#undef ORRA_AREA_THREAD

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_AREA_IES_GOBO_LIGHTS_H
