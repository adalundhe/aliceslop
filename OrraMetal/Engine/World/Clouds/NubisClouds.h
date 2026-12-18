#pragma once
#ifndef ORRA_WORLD_NUBIS_CLOUDS_H
#define ORRA_WORLD_NUBIS_CLOUDS_H

// ============================================================================
// Decima Nubis + Nubis^3 Volumetric Cloud Shared CPU/GPU Definitions
// (SIGGRAPH 2022/2023 Multi-Octave Dual-Lobe HG + SDF Near-Field Cloudscape)
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z altitude, +X forward, +Y lateral)
//  - World API coordinates in centimetres (100 cm = 1 m)
//  - Reversed-Z depth buffer (near = 1.0, far = 0.0)
//  - Planetary cloud math evaluates internally in metres to avoid fp32
//    cancellation against Earth radius (6,360,000 m).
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
namespace world {
namespace clouds {

#ifdef __METAL_VERSION__
using NubisF2 = float2;
using NubisF3 = float3;
using NubisF4 = float4;
using NubisU2 = uint2;
using NubisU4 = uint4;
using NubisM4 = float4x4;
#define ORRA_NUBIS_CONST constant
#else
using NubisF2 = simd_float2;
using NubisF3 = simd_float3;
using NubisF4 = simd_float4;
using NubisU2 = simd_uint2;
using NubisU4 = simd_uint4;
using NubisM4 = simd_float4x4;
#define ORRA_NUBIS_CONST inline constexpr
#endif

ORRA_NUBIS_CONST uint32_t kNubisBaseNoiseDim = 128u;
ORRA_NUBIS_CONST uint32_t kNubisDetailNoiseDim = 32u;
ORRA_NUBIS_CONST uint32_t kNubisWeatherDim = 512u;
ORRA_NUBIS_CONST uint32_t kNubisSdfDimXY = 128u;
ORRA_NUBIS_CONST uint32_t kNubisSdfDimZ = 64u;
ORRA_NUBIS_CONST uint32_t kNubisTemporalBlock = 4u;
ORRA_NUBIS_CONST uint32_t kNubisMaxLightningBolts = 8u;
ORRA_NUBIS_CONST uint32_t kNubisMultiScatterOctaves = 4u;

ORRA_NUBIS_CONST float kNubisPi = 3.14159265358979323846f;
ORRA_NUBIS_CONST float kNubisInvFourPi = 0.07957747154594766788f;
ORRA_NUBIS_CONST float kNubisCmToM = 0.01f;
ORRA_NUBIS_CONST float kNubisMToCm = 100.0f;
ORRA_NUBIS_CONST float kNubisNearFieldRadiusM = 200.0f;
ORRA_NUBIS_CONST float kNubisForwardG = 0.80f;
ORRA_NUBIS_CONST float kNubisBackwardG = -0.35f;
ORRA_NUBIS_CONST float kNubisDualLobeWeight = 0.72f;

enum NubisFlagBits : uint32_t {
	kNubisFlagTemporal = 1u << 0,
	kNubisFlagForceFullEval = 1u << 1,
	kNubisFlagNearFieldSdf = 1u << 2,
	kNubisFlagSuperstorm = 1u << 3,
	kNubisFlagAerialPerspective = 1u << 4,
	kNubisFlagStaticCamera = 1u << 5
};

struct NubisSynthParams {
	// xy = world origin (m), z = weather tile span (m), w = time (sec)
	NubisF4 weatherOriginScale;
	// x = global coverage [0..1], y = precipitation/absorption [0..1],
	// z = cloud type bias [0..1] (0=stratus, 0.5=stratocumulus, 1=cumulonimbus), w = seed
	NubisF4 coverageParams;
	// xy = superstorm vortex UV [0..1], z = vortex radius UV, w = superstorm intensity [0..1]
	NubisF4 vortexParams;
	// xyz = near-field Nubis^3 SDF box half-extents (m), w = billow density scale
	NubisF4 sdfBoxHalfExtM;
};
static_assert( sizeof( NubisSynthParams ) == 64, "NubisSynthParams layout mismatch" );

struct NubisLightningBolt {
	// xyz = world position in metres (Z-up), w = effective scatter radius in metres
	NubisF4 posRadiusM;
	// rgb = linear HDR emission color, w = flash envelope intensity [0..1]
	NubisF4 colorIntensity;
};
static_assert( sizeof( NubisLightningBolt ) == 32, "NubisLightningBolt layout mismatch" );

struct NubisParams {
	NubisM4 invViewProj;		// NDC XY [-1,1], reversed-Z [1,0] -> world cm
	NubisM4 prevViewProj;		// world cm -> previous frame clip space
	NubisM4 currClipToPrevClip; // prevViewProj * invViewProj (1 matmul per 4K pixel!)
	NubisF4 cameraPosCm;		// xyz = camera world position in cm, w = nearPlaneCm
	NubisF4 sunDirIntensity;	// xyz = normalized sun/moon direction (Z-up), w = direct radiance scale
	NubisF4 sunColor;			// rgb = direct sun/moon color, w = silverLiningBoost
	NubisF4 ambientBottom;		// rgb = cloud base ground-bounce ambient, w = powderStrength [0..1]
	NubisF4 ambientTop;			// rgb = zenith sky ambient, w = extinctionScale (m^-1)
	NubisF4 layerAltitudeM;		// x = bottomM, y = topM, z = planetRadiusM, w = detailErosionScale
	NubisF4 windAndTime;		// xy = normalized wind dir XY, z = windSpeedMps, w = timeSec
	NubisF4 windShearVortex;   // x = topShearM, y = vortexSwirlRate, z = vortexRadiusM, w = superstormIntensity
	NubisF4 vortexCenterM;	   // xyz = vortex center (m), w = weatherTileSpanM
	NubisF4 nearFieldAnchorM;  // xyz = Nubis^3 SDF volume center (m), w = nearFieldRadiusM (200 m)
	NubisF4 nearFieldHalfExtM; // xyz = Nubis^3 SDF half-extents (m), w = sdfDensityMultiplier
	NubisF4 aerialPerspective; // rgb = horizon aerial inscatter radiance, w = extinction (m^-1, e.g. 2.8e-5)
	NubisF4 renderConfig;	   // x = fullW, y = fullH, z = depthDiscontinuityRelThresh, w = temporalAlpha
	// x = skyReprojDepth (reversed-Z at cloud shell), y = 0.5 / (rPlanet + 0.5*(bot+top)),
	// z = 1.0 / max(top - bot, 1.0), w = 1.0 / max(weatherTileSpanM, 1000.0)
	NubisF4 precompParams;
	NubisU4 frameAndFlags; // x = frameIndex, y = activeBoltCount, z = maxFarSteps, w = NubisFlagBits
	NubisLightningBolt bolts[kNubisMaxLightningBolts];
};
// Layout: 3*64 (192) + 15*16 (240) + 8*32 (256) = 688 bytes
static_assert( sizeof( NubisParams ) == 688, "NubisParams layout mismatch" );

// Portable scalar helpers for CPU & Metal parity.
inline float nubisClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float nubisSaturate( float x ) {
	return nubisClamp( x, 0.0f, 1.0f );
}

inline float nubisMix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}

inline float nubisSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( denom > 1e-7f || denom < -1e-7f ) ? nubisSaturate( ( x - e0 ) / denom ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

inline float nubisRemap( float value, float origMin, float origMax, float newMin, float newMax ) {
	const float denom = origMax - origMin;
	const float t = ( denom > 1e-7f || denom < -1e-7f ) ? ( value - origMin ) / denom : 0.0f;
	return newMin + t * ( newMax - newMin );
}

inline float nubisRemapClamped( float value, float origMin, float origMax, float newMin, float newMax ) {
	const float denom = origMax - origMin;
	const float t = ( denom > 1e-7f || denom < -1e-7f ) ? nubisSaturate( ( value - origMin ) / denom ) : 0.0f;
	return newMin + t * ( newMax - newMin );
}

// Physically inspired Beer-Lambert extinction: T = exp(-tau).
inline float nubisBeerLambert( float opticalDepth ) {
#ifdef __METAL_VERSION__
	return exp( -max( opticalDepth, 0.0f ) );
#else
	return std::exp( -std::max( opticalDepth, 0.0f ) );
#endif
}

// Decima Nubis "Powder" in-scatter probability darkening thin outer creases:
// P(d) = 1.0 - exp(-2.0 * d).
inline float nubisPowder( float opticalDepth ) {
#ifdef __METAL_VERSION__
	return 1.0f - exp( -max( opticalDepth, 0.0f ) * 2.0f );
#else
	return 1.0f - std::exp( -std::max( opticalDepth, 0.0f ) * 2.0f );
#endif
}

// Normalized Henyey-Greenstein scattering phase function (integrates to 1 over sphere).
inline float nubisHenyeyGreenstein( float cosTheta, float g ) {
	const float c = nubisClamp( cosTheta, -1.0f, 1.0f );
	const float g2 = g * g;
	const float denom = 1.0f + g2 - 2.0f * g * c;
#ifdef __METAL_VERSION__
	const float safeDenom = max( denom, 1e-4f );
	return kNubisInvFourPi * ( 1.0f - g2 ) / ( safeDenom * sqrt( safeDenom ) );
#else
	const float safeDenom = std::max( denom, 1e-4f );
	return kNubisInvFourPi * ( 1.0f - g2 ) / ( safeDenom * std::sqrt( safeDenom ) );
#endif
}

// Dual-lobe Henyey-Greenstein phase: strong forward scattering (g1 = 0.80) for
// silver linings blended with gentle back-scatter (g2 = -0.35).
inline float nubisDualLobePhase( float cosTheta, float gForward = kNubisForwardG,
								 float gBackward = kNubisBackwardG,
								 float forwardWeight = kNubisDualLobeWeight ) {
	const float fwd = nubisHenyeyGreenstein( cosTheta, gForward );
	const float bwd = nubisHenyeyGreenstein( cosTheta, gBackward );
	return nubisMix( bwd, fwd, nubisSaturate( forwardWeight ) );
}

// Energy-conserving Multi-Octave Dual-Lobe Henyey-Greenstein Multi-Scattering
// (Schneider SIGGRAPH 2022/2023 Nubis^3 / Wrenninge Oz octaves with 0.5^n falloff):
//   sum_{n=0}^{3} (0.5^n) * exp(-tau * 0.5^n) * DualLobeHG(cosTheta, g1*0.5^n, g2*0.5^n)
// Normalized by geometric series sum (1.875) and modulated by Decima Powder in-scatter.
inline float nubisMultiScatterEnergy( float opticalDepth, float cosTheta, float powderStrength,
									  float silverLiningBoost = 0.0f ) {
	const float tau = ( opticalDepth > 0.0f ) ? opticalDepth : 0.0f;
	float sum = 0.0f;
	float octaveScale = 1.0f; // 0.5^n for n = 0, 1, 2, 3
	// Sum of 0.5^n for n=0..3 is 1 + 0.5 + 0.25 + 0.125 = 1.875 (exact energy normalization).
	const float invWeightSum = 1.0f / 1.875f;
	for ( uint32_t oct = 0u; oct < kNubisMultiScatterOctaves; ++oct ) {
		const float beerOct = nubisBeerLambert( tau * octaveScale );
		const float phaseOct = nubisDualLobePhase( cosTheta, kNubisForwardG * octaveScale,
												   kNubisBackwardG * octaveScale, kNubisDualLobeWeight ) *
							   ( 4.0f * kNubisPi );
		sum += octaveScale * beerOct * phaseOct;
		octaveScale *= 0.5f;
	}
	const float multiScatter = sum * invWeightSum;
	const float silverGain = 1.0f + ( ( silverLiningBoost > 0.0f ) ? silverLiningBoost : 0.0f ) *
										nubisSmoothstep( 0.75f, 0.995f, cosTheta );
	const float powderTerm = nubisPowder( tau );
	const float forwardRelease = 0.28f * nubisSmoothstep( 0.78f, 0.99f, cosTheta );
	const float powderFactor =
		nubisMix( 1.0f, nubisMix( powderTerm, 1.0f, forwardRelease ), nubisSaturate( powderStrength ) );
	return multiScatter * silverGain * powderFactor;
}

// Legacy single-octave Beer-Lambert + Powder energy helper for direct diagnostic comparison.
inline float nubisLightEnergy( float opticalDepth, float cosTheta, float powderStrength ) {
	const float primaryBeer = nubisBeerLambert( opticalDepth );
	const float multiScatterBeer = nubisBeerLambert( opticalDepth * 0.25f ) * 0.70f;
	const float beer = ( primaryBeer > multiScatterBeer ) ? primaryBeer : multiScatterBeer;
	const float powderTerm = nubisPowder( opticalDepth );
	const float forwardRelease = 0.28f * nubisSmoothstep( 0.78f, 0.99f, cosTheta );
	const float powderFactor =
		nubisMix( 1.0f, nubisMix( 2.0f * powderTerm, 1.0f, forwardRelease ), nubisSaturate( powderStrength ) );
	return beer * powderFactor;
}

// Height-gradient remapping interpolating:
//   cloudType = 0.0 -> flat stratus
//   cloudType = 0.5 -> puffy stratocumulus
//   cloudType = 1.0 -> towering cumulonimbus anvil
inline float nubisHeightGradient( float heightFrac, float cloudType ) {
	const float h = nubisSaturate( heightFrac );
	const float t = nubisSaturate( cloudType );

	const float stratocumulus =
		nubisSaturate( ( h - 0.03f ) * ( 1.0f / 0.15f ) ) * nubisSaturate( ( 0.68f - h ) * ( 1.0f / 0.23f ) );
	if ( t <= 0.5f ) {
		const float stratus = nubisSaturate( ( h - 0.01f ) * ( 1.0f / 0.07f ) ) *
							  nubisSaturate( ( 0.34f - h ) * ( 1.0f / 0.14f ) );
		return nubisMix( stratus, stratocumulus, t * 2.0f );
	}
	const float cumulonimbus =
		nubisSaturate( ( h - 0.02f ) * ( 1.0f / 0.12f ) ) * nubisSaturate( ( 0.99f - h ) * ( 1.0f / 0.19f ) );
	return nubisMix( stratocumulus, cumulonimbus, ( t - 0.5f ) * 2.0f );
}

// 4x4 Bayer subpixel traversal for 1/16th-res temporal raymarching (16-frame full coverage).
inline NubisU2 nubisBayerOffset( uint32_t frameIndex ) {
	const uint32_t idx = frameIndex & 15u;
	const uint32_t bx[16] = { 0u, 2u, 2u, 0u, 1u, 3u, 3u, 1u, 1u, 3u, 3u, 1u, 0u, 2u, 2u, 0u };
	const uint32_t by[16] = { 0u, 2u, 0u, 2u, 1u, 3u, 1u, 3u, 0u, 2u, 0u, 2u, 1u, 3u, 1u, 3u };
	return NubisU2{ bx[idx], by[idx] };
}

#undef ORRA_NUBIS_CONST

} // namespace clouds
} // namespace world
} // namespace engine

#endif // ORRA_WORLD_NUBIS_CLOUDS_H
