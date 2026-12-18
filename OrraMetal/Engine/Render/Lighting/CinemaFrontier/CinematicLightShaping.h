#pragma once
#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_CINEMATIC_LIGHT_SHAPING_H
#define ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_CINEMATIC_LIGHT_SHAPING_H

// ============================================================================
// Physical Cinema Light Modifiers (Variable Fresnel 12..65 deg, Egg-Crate
// Honeycomb Softbox Grids 20/40/60 deg, Animated Branchaloris/Cucoloris
// Cookies, Half-Double Scrim / Graduated Net Flags, Spectral Fixture Presets)
// & Deakins-Grade Multi-Scattering Anisotropic Mie Haze + Ground Mist Banks +
// Drifting Airborne Dust Motes
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), cm units
//  - 100% generic engine code (namespace engine::render::lighting::cinema_frontier)
// ============================================================================

#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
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
namespace cinema_frontier {

#ifdef __METAL_VERSION__
using ClsF2 = float2;
using ClsF3 = float3;
using ClsF4 = float4;
using ClsU4 = uint4;
#define ORRA_CLS_CONST constant
#define ORRA_CLS_THREAD thread
#else
using ClsF2 = simd_float2;
using ClsF3 = simd_float3;
using ClsF4 = simd_float4;
using ClsU4 = simd_uint4;
#define ORRA_CLS_CONST inline constexpr
#define ORRA_CLS_THREAD
#endif

ORRA_CLS_CONST float kClsPi = 3.14159265358979323846f;
ORRA_CLS_CONST float kClsTwoPi = 6.28318530717958647692f;
ORRA_CLS_CONST float kClsInvPi = 0.31830988618379067154f;
ORRA_CLS_CONST float kClsInvFourPi = 0.07957747154594766788f;
ORRA_CLS_CONST float kClsThreeOverEightPi = 0.11936620731892150182f;
ORRA_CLS_CONST float kClsDegToRad = 0.01745329251994329577f;
ORRA_CLS_CONST float kClsCmToM = 0.01f;

enum CinemaFixtureSpectrum : uint32_t {
	kFixtureSpectrumCustom = 0u,
	kFixtureSpectrumHmi5600K = 1u,		   // 5600 K Hydrargyrum Medium-arc Iodide daylight
	kFixtureSpectrumTungsten3200K = 2u,	   // 3200 K Tungsten-Halogen studio incandescent
	kFixtureSpectrumCarbonArc5800K = 3u,   // 5800 K Brute white-flame carbon arc
	kFixtureSpectrumSodiumVapor2100K = 4u, // 2100 K High-pressure sodium streetlamp (589 nm D-line)
	kFixtureSpectrumGasMantle2650K = 5u,   // 2650 K Welsbach thorium-cerium incandescent gas mantle
};

enum CinemaFixtureFlags : uint32_t {
	kFixtureFlagNone = 0u,
	kFixtureFlagFresnelLens = 1u << 0,
	kFixtureFlagEggCrateGrid = 1u << 1,
	kFixtureFlagScrim = 1u << 2,
	kFixtureFlagBranchalorisCookie = 1u << 3,
	kFixtureFlagSoftAreaEmitter = 1u << 4,
	kFixtureFlagVolumetricScatter = 1u << 5,
};

enum CinemaScrimMode : uint32_t {
	kScrimNone = 0u,
	kScrimHalfSingle = 1u,	 // -0.5 EV on selected angular half
	kScrimHalfDouble = 2u,	 // -1.0 EV (~50%) on selected angular half
	kScrimFullSingle = 3u,	 // -0.5 EV across full beam
	kScrimFullDouble = 4u,	 // -1.0 EV across full beam
	kScrimGraduatedNet = 5u, // Smooth linear EV graduation across selected axis
};

enum CinemaCookieMode : uint32_t {
	kCookieNone = 0u,
	kCookieBranchalorisCanopy = 1u, // Animated wind-swaying tree branches & dappled leaf canopy
	kCookieVenetianCucoloris = 2u,	// Architectural slatted cucoloris
	kCookieOrganicBreakup = 3u,		// Soft abstract cinema breakup cookie
};

enum CinemaHazeFlags : uint32_t {
	kHazeFlagNone = 0u,
	kHazeFlagEnabled = 1u << 0,
	kHazeFlagGroundMist = 1u << 1,
	kHazeFlagDustMotes = 1u << 2,
	kHazeFlagSingleScatterOnly = 1u << 3, // Negative/comparison control: 1 octave single-scatter
	kHazeFlagEnableCookies = 1u << 4,
};

// Physical cinema light fixture with Fresnel lens, Egg-Crate grid, Scrim, Cookie & SPD spectrum (128 bytes).
struct ShapedCinemaFixture {
	ClsF4 posRadiusCm;	   // xyz = world pos (cm), w = influence radius cm (<= 0 unbounded)
	ClsF4 tangentEmitterR; // xyz = unit local X tangent, w = physical softbox/lens emitter radius cm
	ClsF4 bitangentBeam;   // xyz = unit local Y bitangent, w = Fresnel full beam angle (rad, 12..65 deg)
	ClsF4 forwardCandela;  // xyz = unit local +Z forward emission dir, w = peak luminous intensity (cd)
	ClsF4 colorIntensity;  // rgb = spectral linear RGB (lum-normalized), w = intensity multiplier
	ClsF4 modParamsA;	   // x = fresnelFieldAngleRad, y = eggCrateAngleRad (20/40/60 deg),
						   // z = scrimCutEv (e.g. -1.0 EV), w = scrimAxisAngleRad (0 = top half)
	ClsF4 modParamsB;	   // x = cookieScale, y = cookieWindSpeed, z = cookieContrast, w = cookiePhaseSeed
	ClsU4 meta;			   // x = spectrum | (flags << 8), y = scrimMode | (cookieMode << 8),
						   // z = channelMaskLo, w = channelMaskHi
};
static_assert( sizeof( ShapedCinemaFixture ) == 128, "ShapedCinemaFixture must be exactly 128 bytes" );

// Localized 3D Ground Mist Bank with exponential height falloff & 3D noise drift (64 bytes).
struct GroundMistBank {
	ClsF4 centerRadiusCm; // xyz = bank world center (cm), w = horizontal radius (cm)
	ClsF4 heightDensity;  // x = baseZCm, y = heightFalloffCm, z = peakDensityPerM, w = noiseScalePerM
	ClsF4 albedoNoiseAmp; // rgb = mist scattering albedo, w = noiseAmplitude [0..1]
	ClsF4 windDriftVel;	  // xyz = wind drift velocity (cm/s), w = verticalThicknessCm (<=0 unbounded)
};
static_assert( sizeof( GroundMistBank ) == 64, "GroundMistBank must be exactly 64 bytes" );

// Unified uniforms for Shaped Fixtures + Volumetric Anisotropic Mie Haze (192 bytes).
struct CinematicShapingUniforms {
	ClsF4 camPosNear;		  // xyz = camera world pos (cm), w = hazeNearCm
	ClsF4 camFwdFar;		  // xyz = unit camera forward, w = hazeFarCm
	ClsF4 camRightTanX;		  // xyz = unit camera right, w = tan(halfHorizontalFov)
	ClsF4 camUpTanY;		  // xyz = unit camera up, w = tan(halfVerticalFov)
	ClsF4 baseHazeAlbedoDen;  // rgb = base haze scattering albedo, w = baseHazeDensityPerM
	ClsF4 miePhaseParams;	  // x = gForward (~0.82), y = gBack (~-0.25), z = backWeight (~0.15), w = timeSec
	ClsF4 multiScatterParams; // x = contribution (a), y = extinctionScale (b),
							  // z = anisotropyScale (c), w = float(octaves)
	ClsF4 dustMoteParams;	  // x = moteDensity, y = moteSparkleGain, z = cellSizeCm, w = ambientHazeFloor
	ClsF4 windVelocityCmSec;  // xyz = global airborne dust drift (cm/s), w = reserved
	ClsU4 countsFlags;		  // x = fixtureCount, y = mistBankCount, z = queryCount, w = CinemaHazeFlags
	ClsU4 froxelDimsSteps;	  // x = froxelW, y = froxelH, z = froxelD, w = raymarchSteps
	ClsU4 reservedTail;
};
static_assert( sizeof( CinematicShapingUniforms ) == 192,
			   "CinematicShapingUniforms must be exactly 192 bytes" );

// Surface evaluation query for shaped cinema fixtures (80 bytes).
struct ShapedSurfaceQuery {
	ClsF4 posRough;			// xyz = world position (cm), w = perceptual roughness
	ClsF4 normalMetal;		// xyz = unit surface normal, w = metallic [0..1]
	ClsF4 viewDirF0;		// xyz = unit view dir toward camera, w = dielectric F0
	ClsF4 albedoPad;		// rgb = linear diffuse albedo [0..1], w = reserved
	ClsU4 channelMaskFlags; // x = receiver mask lo, y = receiver mask hi, z = flags, w = reserved
};
static_assert( sizeof( ShapedSurfaceQuery ) == 80, "ShapedSurfaceQuery must be exactly 80 bytes" );

// Surface shading result with modifier diagnostics (48 bytes).
struct ShapedSurfaceResult {
	ClsF4 diffuseRgb;  // rgb = diffuse radiance, w = modifierFresnelEggProduct
	ClsF4 specularRgb; // rgb = GGX specular radiance, w = modifierScrimFactor
	ClsF4 totalRgb;	   // rgb = total combined radiance, w = modifierCookieFactor
};
static_assert( sizeof( ShapedSurfaceResult ) == 48, "ShapedSurfaceResult must be exactly 48 bytes" );

// Volumetric Mie Haze ray query (48 bytes).
struct HazeRayQuery {
	ClsF4 rayOriginTMax;   // xyz = ray origin (cm), w = max march distance (cm)
	ClsF4 rayDirStepScale; // xyz = unit ray direction, w = step override (<=0 uses config steps)
	ClsU4 flagsMask;	   // x = per-query HazeFlags override (e.g. kHazeFlagSingleScatterOnly),
						   // y = channelMaskLo, z = channelMaskHi, w = reserved
};
static_assert( sizeof( HazeRayQuery ) == 48, "HazeRayQuery must be exactly 48 bytes" );

// Volumetric Mie Haze result (48 bytes).
struct HazeRayResult {
	ClsF4 inScatterTrans; // rgb = accumulated multi-scattered Mie radiance, w = final transmittance [0..1]
	ClsF4
		diagnostics; // x = singleScatterLum, y = multiScatterGainLum, z = mistOpticalDepth, w = moteSparkleLum
	ClsF4 reservedOut;
};
static_assert( sizeof( HazeRayResult ) == 48, "HazeRayResult must be exactly 48 bytes" );

// ============================================================================
// Portable CPU / Metal Math & Spectral Physics Helpers
// ============================================================================
inline float clsClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float clsAbs( float x ) {
	return x < 0.0f ? -x : x;
}

inline float clsSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float clsSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float clsCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float clsTan( float x ) {
#ifdef __METAL_VERSION__
	return tan( x );
#else
	return std::tan( x );
#endif
}

inline float clsAcos( float x ) {
	const float c = clsClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return acos( c );
#else
	return std::acos( c );
#endif
}

inline float clsExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float clsExp2( float x ) {
#ifdef __METAL_VERSION__
	return exp2( x );
#else
	return std::exp2( x );
#endif
}

inline float clsPow( float a, float b ) {
#ifdef __METAL_VERSION__
	return pow( a > 0.0f ? a : 0.0f, b );
#else
	return std::pow( a > 0.0f ? a : 0.0f, b );
#endif
}

inline float clsFloor( float x ) {
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline float clsSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( clsAbs( denom ) > 1e-7f ) ? clsClamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

inline float clsDot3( ClsF3 a, ClsF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline ClsF3 clsCross3( ClsF3 a, ClsF3 b ) {
	return ClsF3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline ClsF3 clsNormalize3( ClsF3 v ) {
	const float lenSq = clsDot3( v, v );
	if ( lenSq <= 1e-12f ) {
		return ClsF3{ 0.0f, 0.0f, -1.0f };
	}
	const float inv = 1.0f / clsSqrt( lenSq );
	return ClsF3{ v.x * inv, v.y * inv, v.z * inv };
}

inline float clsLuminance( ClsF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

// CIE 1931 2-deg spectral weighting presets normalized to unit Rec.709 luminance.
// Each preset models its real physical SPD (rare-earth HMI lines, Planckian tungsten,
// white-flame carbon arc, 589 nm HPS sodium D-line, Welsbach thorium/cerium gas mantle).
inline ClsF3 cinemaSpectrumToLinearRgb( uint32_t spectrumPreset ) {
	ClsF3 rgb{ 1.0f, 1.0f, 1.0f };
	if ( spectrumPreset == kFixtureSpectrumHmi5600K ) {
		// 5600 K HMI rare-earth arc: crisp daylight with slight +Duv green-cyan peak
		rgb = ClsF3{ 0.945f, 1.022f, 0.968f };
	} else if ( spectrumPreset == kFixtureSpectrumTungsten3200K ) {
		// 3200 K Tungsten-Halogen continuous Planckian radiator
		rgb = ClsF3{ 1.540f, 0.905f, 0.348f };
	} else if ( spectrumPreset == kFixtureSpectrumCarbonArc5800K ) {
		// 5800 K Brute Carbon Arc: crisp daylight with energetic blue-violet arc tail
		rgb = ClsF3{ 0.955f, 0.992f, 1.215f };
	} else if ( spectrumPreset == kFixtureSpectrumSodiumVapor2100K ) {
		// 2100 K High-Pressure Sodium (dominant 589 nm D-line amber, depleted blue)
		rgb = ClsF3{ 1.985f, 0.798f, 0.098f };
	} else if ( spectrumPreset == kFixtureSpectrumGasMantle2650K ) {
		// 2650 K Welsbach incandescent gas mantle (warm ivory with cerium/thorium greenish-gold)
		rgb = ClsF3{ 1.585f, 0.915f, 0.118f };
	}
	const float lum = clsLuminance( rgb );
	const float inv = ( lum > 1e-6f ) ? ( 1.0f / lum ) : 1.0f;
	return ClsF3{ rgb.x * inv, rgb.y * inv, rgb.z * inv };
}

// ============================================================================
// Physical Cinema Light Modifier Evaluators (CPU / Metal Exact Parity)
// ============================================================================

// 1. Variable Fresnel Lens (12..65 deg spot-to-flood) smooth concentric beam profile.
// Returns 1.0 on-axis, ~0.5 at halfBeamRad, smooth concentric falloff to 0 at halfFieldRad.
inline float shapingEvalFresnelLens( float cosTheta, float beamAngleRad, float fieldAngleRad ) {
	const float theta = clsAcos( clsClamp( cosTheta, -1.0f, 1.0f ) );
	const float halfBeam = clsClamp( 0.5f * beamAngleRad, 3.0f * kClsDegToRad, 50.0f * kClsDegToRad );
	const float halfField =
		( fieldAngleRad > beamAngleRad * 1.05f ) ? ( 0.5f * fieldAngleRad ) : ( halfBeam * 1.45f );
	if ( theta >= halfField ) {
		return 0.0f;
	}
	// Smooth super-Gaussian core calibrated to 0.50 at halfBeam, windowed cleanly to 0 at halfField
	const float u = theta / halfBeam;
	const float core = clsExp( -0.69314718f * u * u * ( 0.75f + 0.25f * u ) );
	const float fieldFade = 1.0f - clsSmoothstep( halfBeam * 0.92f, halfField, theta );
	return clsClamp( core * fieldFade, 0.0f, 1.0f );
}

// 2. Egg-Crate / Honeycomb Softbox Grid (20/40/60 deg):
// Collimates off-axis angular spill smoothly via louver cell aperture geometry
// while preserving >95% on-axis peak and preserving softbox emitter area radius!
inline float shapingEvalEggCrateGrid( ClsF3 localDir, float gridAngleRad ) {
	if ( localDir.z <= 1e-4f ) {
		return 0.0f;
	}
	const float alpha = clsClamp( gridAngleRad, 5.0f * kClsDegToRad, 85.0f * kClsDegToRad );
	const float tanAlpha = clsTan( alpha );
	const float tx = clsAbs( localDir.x ) / localDir.z;
	const float ty = clsAbs( localDir.y ) / localDir.z;

	// Exact square louver transmission: (1 - tan(theta_x)/tan(alpha)) * (1 - tan(theta_y)/tan(alpha))
	const float ax = clsClamp( 1.0f - tx / tanAlpha, 0.0f, 1.0f );
	const float ay = clsClamp( 1.0f - ty / tanAlpha, 0.0f, 1.0f );
	// Smooth shoulder near on-axis preserves >95% peak while cutting 45 deg spill by >80% on 20 deg grid
	const float smoothAx = ax * ( 1.0f + 0.35f * ax * ( 1.0f - ax ) );
	const float smoothAy = ay * ( 1.0f + 0.35f * ay * ( 1.0f - ay ) );
	const float directPass = clsClamp( smoothAx * smoothAy, 0.0f, 1.0f );
	// Tiny matte black ripstop fabric inter-reflection floor (~1.5% falling off with angle)
	const float fabricBounce = 0.015f * clsClamp( localDir.z, 0.0f, 1.0f ) * clsClamp( localDir.z, 0.0f, 1.0f );
	return clsClamp( directPass + ( 1.0f - directPass ) * fabricBounce, 0.0f, 1.0f );
}

// 3. Half-Double Scrim / Graduated Net Flag:
// Cuts selected angular half by exact stop attenuation (e.g. -1.0 EV = 0.500 on upper half).
inline float shapingEvalScrim( ClsF3 localDir, uint32_t scrimMode, float scrimCutEv, float axisAngleRad ) {
	if ( scrimMode == kScrimNone || localDir.z <= 1e-4f ) {
		return 1.0f;
	}
	const float cutGain = clsExp2( clsClamp( scrimCutEv, -6.0f, 0.0f ) );
	if ( scrimMode == kScrimFullSingle ) {
		return clsExp2( -0.5f );
	}
	if ( scrimMode == kScrimFullDouble ) {
		return cutGain;
	}
	// Signed angular coordinate along rotated scrim wire axis (axisAngleRad = 0 -> +Y upper half cut)
	const float ux = localDir.x / localDir.z;
	const float uy = localDir.y / localDir.z;
	const float s = ux * clsSin( axisAngleRad ) + uy * clsCos( axisAngleRad );

	if ( scrimMode == kScrimHalfSingle ) {
		const float halfGain = clsExp2( -0.5f );
		const float blend = clsSmoothstep( -0.045f, 0.045f, s );
		return 1.0f + ( halfGain - 1.0f ) * blend;
	}
	if ( scrimMode == kScrimHalfDouble ) {
		const float blend = clsSmoothstep( -0.045f, 0.045f, s );
		return 1.0f + ( cutGain - 1.0f ) * blend;
	}
	// Graduated Net Flag: smooth EV ramp across s in [-0.45, +0.45]
	const float gradT = clsSmoothstep( -0.45f, 0.45f, s );
	return clsExp2( clsClamp( scrimCutEv, -6.0f, 0.0f ) * gradT );
}

// 4. Animated Cucoloris / Branchaloris Cookie:
// Procedural wind-swaying tree canopy dappled shadow modulation (high spatial contrast, smooth over time).
inline float shapingHash2( float px, float py ) {
	const float h = clsSin( px * 127.1f + py * 311.7f ) * 43758.5453123f;
	return h - clsFloor( h );
}

inline float shapingValueNoise2( float x, float y ) {
	const float ix = clsFloor( x );
	const float iy = clsFloor( y );
	const float fx = x - ix;
	const float fy = y - iy;
	const float ux = fx * fx * ( 3.0f - 2.0f * fx );
	const float uy = fy * fy * ( 3.0f - 2.0f * fy );
	const float a = shapingHash2( ix, iy );
	const float b = shapingHash2( ix + 1.0f, iy );
	const float c = shapingHash2( ix, iy + 1.0f );
	const float d = shapingHash2( ix + 1.0f, iy + 1.0f );
	const float ab = a + ( b - a ) * ux;
	const float cd = c + ( d - c ) * ux;
	return ab + ( cd - ab ) * uy;
}

inline float shapingEvalCookie( ClsF3 localDir, uint32_t cookieMode, float scale, float windSpeed,
								float contrast, float phaseSeed, float timeSec ) {
	if ( cookieMode == kCookieNone || localDir.z <= 1e-4f ) {
		return 1.0f;
	}
	const float sc = scale > 0.1f ? scale : 2.5f;
	const float u0 = ( localDir.x / localDir.z ) * sc;
	const float v0 = ( localDir.y / localDir.z ) * sc;
	const float t = timeSec * ( windSpeed > 0.0f ? windSpeed : 1.0f ) + phaseSeed;

	float transmission = 1.0f;
	if ( cookieMode == kCookieBranchalorisCanopy ) {
		// Wind-swaying primary branch displacement + flutter harmonic
		const float swayX = 0.28f * clsSin( t * 1.15f + v0 * 0.65f ) + 0.10f * clsCos( t * 2.4f - u0 * 0.9f );
		const float swayY = 0.18f * clsCos( t * 0.95f + u0 * 0.55f );
		const float u = u0 + swayX;
		const float v = v0 + swayY;

		// Primary & secondary organic branches (sinuous dark boughs crossing the beam)
		const float boughA = clsAbs( clsSin( u * 1.35f + 0.45f * clsSin( v * 1.6f + t * 0.5f ) ) );
		const float boughB =
			clsAbs( clsSin( ( u * 0.7f + v * 1.15f ) * 1.6f + 0.35f * clsCos( u * 1.9f - t * 0.7f ) ) );
		const float branchOpen = clsSmoothstep( 0.14f, 0.42f, boughA ) * clsSmoothstep( 0.12f, 0.38f, boughB );

		// Multi-octave fluttering leaf canopy clusters
		const float n1 = shapingValueNoise2( u * 2.1f + t * 0.25f, v * 2.1f - t * 0.18f );
		const float n2 = shapingValueNoise2( u * 4.5f - t * 0.45f, v * 4.5f + t * 0.32f );
		const float canopyFbm = 0.65f * n1 + 0.35f * n2;
		const float leafOpen = clsSmoothstep( 0.32f, 0.68f, canopyFbm );

		const float rawOpen = clsClamp( branchOpen * ( 0.20f + 0.80f * leafOpen ), 0.0f, 1.0f );
		const float floorVal = clsClamp( 1.0f - clsClamp( contrast, 0.1f, 0.96f ), 0.04f, 0.90f );
		transmission = floorVal + ( 1.0f - floorVal ) * rawOpen;
	} else if ( cookieMode == kCookieVenetianCucoloris ) {
		const float wave = 0.5f + 0.5f * clsSin( ( v0 * 4.0f + 0.15f * clsSin( t ) ) * kClsPi );
		const float open = clsSmoothstep( 0.35f, 0.65f, wave );
		const float floorVal = clsClamp( 1.0f - clsClamp( contrast, 0.1f, 0.96f ), 0.04f, 0.90f );
		transmission = floorVal + ( 1.0f - floorVal ) * open;
	} else {
		const float n = shapingValueNoise2( u0 * 1.8f + t * 0.2f, v0 * 1.8f );
		const float open = clsSmoothstep( 0.25f, 0.75f, n );
		const float floorVal = clsClamp( 1.0f - clsClamp( contrast, 0.1f, 0.96f ), 0.04f, 0.90f );
		transmission = floorVal + ( 1.0f - floorVal ) * open;
	}
	return clsClamp( transmission, 0.02f, 1.0f );
}

// ============================================================================
// Dual-Lobe Cornette-Shanks / Henyey-Greenstein Mie Phase Function
// ============================================================================
inline float shapingCornetteShanksPhase( float cosTheta, float g ) {
	const float gc = clsClamp( g, -0.95f, 0.95f );
	const float g2 = gc * gc;
	const float num = ( 1.0f - g2 ) * ( 1.0f + cosTheta * cosTheta );
	const float base = 1.0f + g2 - 2.0f * gc * cosTheta;
	const float safeBase = base > 1e-4f ? base : 1e-4f;
	const float denom = ( 2.0f + g2 ) * safeBase * clsSqrt( safeBase );
	return kClsThreeOverEightPi * num / denom;
}

inline float shapingHgPhase( float cosTheta, float g ) {
	const float gc = clsClamp( g, -0.95f, 0.95f );
	const float g2 = gc * gc;
	const float base = 1.0f + g2 - 2.0f * gc * cosTheta;
	const float safeBase = base > 1e-4f ? base : 1e-4f;
	return kClsInvFourPi * ( 1.0f - g2 ) / ( safeBase * clsSqrt( safeBase ) );
}

inline float shapingDualLobeMiePhase( float cosTheta, float gForward, float gBack, float backWeight ) {
	const float wb = clsClamp( backWeight, 0.0f, 0.5f );
	return ( 1.0f - wb ) * shapingCornetteShanksPhase( cosTheta, gForward ) +
		   wb * shapingHgPhase( cosTheta, gBack );
}

inline bool clsChannelMasksOverlap( uint32_t aLo, uint32_t aHi, uint32_t bLo, uint32_t bHi ) {
	return ( ( aLo & bLo ) | ( aHi & bHi ) ) != 0u;
}

} // namespace cinema_frontier
} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_CINEMATIC_LIGHT_SHAPING_H
