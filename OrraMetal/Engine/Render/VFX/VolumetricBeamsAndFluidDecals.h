#pragma once
#ifndef ORRA_RENDER_VFX_VOLUMETRIC_BEAMS_AND_FLUID_DECALS_H
#define ORRA_RENDER_VFX_VOLUMETRIC_BEAMS_AND_FLUID_DECALS_H

// Shared C++20 / Metal 3.1 POD ABI for volumetric beams, branched fractal lightning,
// hex-lattice Fresnel forcefields with damped impact ripples, persistent OBB-projected
// species-aged fluid/impact decals, and Friedlander shockwave / thermal heat-haze distortion.
// Coordinate convention: right-handed Z-up (+Z up), SI meters, seconds, Kelvin/Celsius.

#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif

#ifndef ORRA_ENGINE_CORE_PHYSICAL_FIELD_BUS_H_INCLUDED
#include "Engine/Core/PhysicalFieldBus.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VBFD_CONST static constant constexpr
#define ORRA_VBFD_THREAD thread
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_VBFD_CONST inline constexpr
#define ORRA_VBFD_THREAD
#endif

namespace engine {
namespace render {
namespace vfx {

#ifdef __METAL_VERSION__
using VfxF2 = float2;
using VfxF3 = float3;
using VfxF4 = float4;
using VfxU4 = uint4;
#else
using VfxF2 = simd_float2;
using VfxF3 = simd_float3;
using VfxF4 = simd_float4;
using VfxU4 = simd_uint4;
#endif

ORRA_VBFD_CONST float kVfxPi = 3.14159265358979323846f;
ORRA_VBFD_CONST float kVfxTwoPi = 6.28318530717958647692f;
ORRA_VBFD_CONST float kVfxInvFourPi = 0.07957747154594766592f;
ORRA_VBFD_CONST float kVfxKelvinOffset = 273.15f;
ORRA_VBFD_CONST uint32_t kVfxInvalidIndex = 0xFFFFFFFFu;
ORRA_VBFD_CONST uint32_t kVfxTileSize = 16u;
ORRA_VBFD_CONST uint32_t kVfxTileMaxIndices = 128u;
ORRA_VBFD_CONST uint32_t kVfxTileOverflowBit = 0x80000000u;
ORRA_VBFD_CONST uint32_t kVfxTileCountMask = 0x7FFFFFFFu;

enum VfxFrameFlags : uint32_t {
	kVfxFrameFlagNone = 0u,
	kVfxFrameFlagWriteLinearReadback = 1u << 0u,
	kVfxFrameFlagUseDepthOcclusion = 1u << 1u,
};

enum LightningSegmentFlags : uint32_t {
	kLightningFlagNone = 0u,
	kLightningFlagActive = 1u << 0u,
	kLightningFlagLeader = 1u << 1u,
	kLightningFlagTerminal = 1u << 2u,
};

enum ForcefieldDomeFlags : uint32_t {
	kForcefieldDomeFlagNone = 0u,
	kForcefieldDomeFlagActive = 1u << 0u,
	kForcefieldDomeFlagDoubleSided = 1u << 1u,
};

enum ForcefieldRippleFlags : uint32_t {
	kForcefieldRippleFlagNone = 0u,
	kForcefieldRippleFlagActive = 1u << 0u,
};

enum ProjectedDecalStyle : uint32_t {
	kDecalStyleFluidPuddle = 0u,
	kDecalStyleBloodSplatter = 1u,
	kDecalStyleScorch = 2u,
	kDecalStyleBulletHole = 3u,
	kDecalStyleCrater = 4u,
	kDecalStyleFootprint = 5u,
	kDecalStyleOilSlick = 6u,
};

enum ProjectedDecalFlags : uint32_t {
	kDecalFlagNone = 0u,
	kDecalFlagActive = 1u << 0u,
	kDecalFlagUseLiquidSpecies = 1u << 1u,
	kDecalFlagPersistentNoEvap = 1u << 2u,
	kDecalFlagAffectRoughness = 1u << 3u,
	kDecalFlagAffectNormal = 1u << 4u,
};

enum ShockwaveRingFlags : uint32_t {
	kShockwaveFlagNone = 0u,
	kShockwaveFlagActive = 1u << 0u,
	kShockwaveFlagSupersonicCondensation = 1u << 1u,
};

enum ThermalHazeFlags : uint32_t {
	kThermalHazeFlagNone = 0u,
	kThermalHazeFlagActive = 1u << 0u,
};

// Analytical volumetric capsule / tapered cone beam descriptor (64 bytes, 16-byte aligned).
struct VolumetricBeamGpu {
	VfxF4 startPosAndStartRadius; // xyz = start world pos (m), w = start core radius (m)
	VfxF4 endPosAndEndRadius;	  // xyz = end world pos (m), w = end core radius (m)
	VfxF4 colorAndIntensity;	  // rgb = linear HDR emission, w = peak core intensity
	VfxF4 scatterParams;		  // x = haloRadiusScale, y = coreFalloffPower, z = scatterDensity, w = phaseG
};
static_assert( sizeof( VolumetricBeamGpu ) == 64u, "VolumetricBeamGpu must be 64 bytes" );
static_assert( alignof( VolumetricBeamGpu ) == 16u, "VolumetricBeamGpu must be 16-byte aligned" );

// Branched fractal lightning / plasma arc segment descriptor (64 bytes, 16-byte aligned).
struct LightningSegmentGpu {
	VfxF4 startPosAndRadius;  // xyz = segment start (m), w = core radius (m)
	VfxF4 endPosAndIntensity; // xyz = segment end (m), w = effective intensity
	VfxF4 colorAndAgeNorm;	  // rgb = linear HDR plasma color, w = normalized age [0..1]
	uint32_t boltId;
	uint32_t generation;	   // 0 = primary leader, >= 1 = recursive fork depth
	uint32_t parentSegmentIdx; // parent segment index or kVfxInvalidIndex
	uint32_t flags;			   // LightningSegmentFlags
};
static_assert( sizeof( LightningSegmentGpu ) == 64u, "LightningSegmentGpu must be 64 bytes" );
static_assert( alignof( LightningSegmentGpu ) == 16u, "LightningSegmentGpu must be 16-byte aligned" );

// Geodesic hex-lattice Fresnel shield barrier descriptor (64 bytes, 16-byte aligned).
struct ForcefieldDomeGpu {
	VfxF4 centerAndRadius;	   // xyz = world center (m), w = sphere radius (m)
	VfxF4 colorAndIntegrity;   // rgb = linear HDR shield tint, w = integrity [0..1]
	VfxF4 hexAndFresnelParams; // x = hexCellScale, y = hexEdgeWidth, z = fresnelPower, w = baseAlpha
	VfxF4 animParams;		   // x = timeSec, y = crackFlickerFreqHz, z = refractionStrength, w = seamWidthM
	uint32_t flags;			   // ForcefieldDomeFlags
	uint32_t seed;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( ForcefieldDomeGpu ) == 80u, "ForcefieldDomeGpu must be 80 bytes" );
static_assert( alignof( ForcefieldDomeGpu ) == 16u, "ForcefieldDomeGpu must be 16-byte aligned" );

// Expanding damped sinusoidal impact ripple on a ForcefieldDomeGpu (64 bytes, 16-byte aligned).
struct ForcefieldRippleGpu {
	VfxF4 impactPosAndRadius; // xyz = world impact point on shield (m), w = currentWaveRadiusM
	VfxF4 waveParams; // x = waveNumberK (rad/m), y = angularFreqW (rad/s), z = dampingD (1/s), w = ageSec
	VfxF4 colorAndAmplitude; // rgb = ripple tint, w = peakAmplitude
	uint32_t domeIndex;		 // owning ForcefieldDomeGpu slot
	float waveSpeedMps;		 // propagation speed along surface (m/s)
	float bandWidthM;		 // radial wave-packet envelope width (m)
	uint32_t flags;			 // ForcefieldRippleFlags
};
static_assert( sizeof( ForcefieldRippleGpu ) == 64u, "ForcefieldRippleGpu must be 64 bytes" );
static_assert( alignof( ForcefieldRippleGpu ) == 16u, "ForcefieldRippleGpu must be 16-byte aligned" );

// OBB-projected persistent fluid / blood / scorch / impact / footprint decal (128 bytes, 16-byte aligned).
struct ProjectedDecalGpu {
	VfxF4 centerAndAgeSec;		 // xyz = OBB center (m), w = ageSec
	VfxF4 rightAndInvHalfX;		 // xyz = unit OBB right axis, w = 1 / halfExtentX
	VfxF4 forwardAndInvHalfY;	 // xyz = unit OBB forward axis, w = 1 / halfExtentY
	VfxF4 projNormalAndInvHalfZ; // xyz = unit projection normal (+Z), w = 1 / halfExtentZ
	VfxF4 baseColorAndOpacity;	 // rgb = base tint/albedo, w = baseOpacity [0..1]
	VfxF4 surfaceParams; // x = roughnessOverride, y = normalFadeCosMin, z = edgeSoftness, w = initialWetness01
	VfxF4 agingParams;	 // x = evapRatePerS, y = ambientTempC, z = relativeHumidity01, w = filmThicknessMm
	uint32_t style;		 // ProjectedDecalStyle
	uint32_t liquidSpeciesKind; // engine::physics::thermo::LiquidSpeciesKind
	uint32_t flags;				// ProjectedDecalFlags
	uint32_t seedAndGeneration; // low 16 = procedural seed, high 16 = LRU generation
};
static_assert( sizeof( ProjectedDecalGpu ) == 128u, "ProjectedDecalGpu must be 128 bytes" );
static_assert( alignof( ProjectedDecalGpu ) == 16u, "ProjectedDecalGpu must be 16-byte aligned" );

// Expanding Friedlander blast shockwave refraction shell (64 bytes, 16-byte aligned).
struct ShockwaveRingGpu {
	VfxF4 centerAndRadius;	  // xyz = world blast origin (m), w = currentRadiusM
	VfxF4 shellParams;		  // x = shellThicknessM, y = peakOverpressurePa, z = friedlanderDecayB, w = ageSec
	VfxF4 refractionAndSpeed; // x = refractionStrengthUv, y = expansionSpeedMps, z = maxRadiusM, w =
							  // positivePhaseSec
	uint32_t flags;			  // ShockwaveRingFlags
	float condensationTint;	  // Wilson-cloud / dust scattering intensity
	float radialFalloffPower; // geometric attenuation exponent
	uint32_t seed;
};
static_assert( sizeof( ShockwaveRingGpu ) == 64u, "ShockwaveRingGpu must be 64 bytes" );
static_assert( alignof( ShockwaveRingGpu ) == 16u, "ShockwaveRingGpu must be 16-byte aligned" );

// Buoyant convective thermal heat-haze distortion plume (64 bytes, 16-byte aligned).
struct ThermalHazeVolumeGpu {
	VfxF4 originAndRadius; // xyz = base heat source world pos (m), w = baseRadiusM
	VfxF4 plumeAndTemp;	   // x = plumeHeightM, y = deltaTempK, z = buoyancyRiseMps, w = turbulenceFreq
	VfxF4 windAndStrength; // xyz = local wind velocity (m/s), w = refractionStrengthUv
	uint32_t flags;		   // ThermalHazeFlags
	float timeSec;
	float curlAmplitude;
	uint32_t seed;
};
static_assert( sizeof( ThermalHazeVolumeGpu ) == 64u, "ThermalHazeVolumeGpu must be 64 bytes" );
static_assert( alignof( ThermalHazeVolumeGpu ) == 16u, "ThermalHazeVolumeGpu must be 16-byte aligned" );

// Deferred surface sample input for OBB decal projection (48 bytes, 16-byte aligned).
struct VfxSurfaceSampleGpu {
	VfxF4 worldPosAndMask;		// xyz = surface world pos (m), w = valid (>0)
	VfxF4 worldNormalAndRough;	// xyz = unit world normal, w = base roughness [0..1]
	VfxF4 baseAlbedoAndWetness; // rgb = linear base albedo, w = base wetness [0..1]
};
static_assert( sizeof( VfxSurfaceSampleGpu ) == 48u, "VfxSurfaceSampleGpu must be 48 bytes" );
static_assert( alignof( VfxSurfaceSampleGpu ) == 16u, "VfxSurfaceSampleGpu must be 16-byte aligned" );

// Deferred decal projection output per pixel (48 bytes, 16-byte aligned).
struct VfxDecalOutputGpu {
	VfxF4 albedoAndRoughness; // rgb = composited linear albedo, w = composited roughness
	VfxF4 normalAndWetness;	  // xyz = composited world normal, w = composited wetness
	VfxF4 coverageAndMeta;	  // x = total decal coverage [0..1], y = max oxidation [0..1], z = hitCount, w = 0
};
static_assert( sizeof( VfxDecalOutputGpu ) == 48u, "VfxDecalOutputGpu must be 48 bytes" );
static_assert( alignof( VfxDecalOutputGpu ) == 16u, "VfxDecalOutputGpu must be 16-byte aligned" );

// Shared frame uniforms for all VFX compute passes (112 bytes, 16-byte aligned).
struct VfxFrameUniforms {
	VfxU4 dimsAndFlags;	   // x = width, y = height, z = VfxFrameFlags, w = speciesCount
	VfxU4 countsA;		   // x = beamCount, y = lightningCount, z = domeCount, w = rippleCount
	VfxU4 countsB;		   // x = decalCount, y = shockwaveCount, z = heatHazeCount, w = frameIndex
	VfxF4 camPosAndTanFov; // xyz = camera world pos (m), w = tanHalfFovY
	VfxF4 camForwardAsp;   // xyz = unit camera forward, w = aspectRatio
	VfxF4 camRightTime;	   // xyz = unit camera right, w = timeSec
	VfxF4 camUpMaxDist;	   // xyz = unit camera up, w = maxRayDistM
};
static_assert( sizeof( VfxFrameUniforms ) == 112u, "VfxFrameUniforms must be 112 bytes" );
static_assert( alignof( VfxFrameUniforms ) == 16u, "VfxFrameUniforms must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<VolumetricBeamGpu> &&
			   std::is_standard_layout_v<VolumetricBeamGpu> );
static_assert( std::is_trivially_copyable_v<LightningSegmentGpu> &&
			   std::is_standard_layout_v<LightningSegmentGpu> );
static_assert( std::is_trivially_copyable_v<ForcefieldDomeGpu> &&
			   std::is_standard_layout_v<ForcefieldDomeGpu> );
static_assert( std::is_trivially_copyable_v<ForcefieldRippleGpu> &&
			   std::is_standard_layout_v<ForcefieldRippleGpu> );
static_assert( std::is_trivially_copyable_v<ProjectedDecalGpu> &&
			   std::is_standard_layout_v<ProjectedDecalGpu> );
static_assert( std::is_trivially_copyable_v<ShockwaveRingGpu> && std::is_standard_layout_v<ShockwaveRingGpu> );
static_assert( std::is_trivially_copyable_v<ThermalHazeVolumeGpu> &&
			   std::is_standard_layout_v<ThermalHazeVolumeGpu> );
static_assert( std::is_trivially_copyable_v<VfxSurfaceSampleGpu> &&
			   std::is_standard_layout_v<VfxSurfaceSampleGpu> );
static_assert( std::is_trivially_copyable_v<VfxDecalOutputGpu> &&
			   std::is_standard_layout_v<VfxDecalOutputGpu> );
static_assert( std::is_trivially_copyable_v<VfxFrameUniforms> && std::is_standard_layout_v<VfxFrameUniforms> );
#endif

// Shared pure C++20 / Metal 3.1 math helpers for CPU/GPU parity.
namespace vfx_math {

inline float vClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float vMax( float a, float b ) {
	return a > b ? a : b;
}

inline float vMin( float a, float b ) {
	return a < b ? a : b;
}

inline float vSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float vExp( float x ) {
	const float cx = vClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float vAtan( float x ) {
#ifdef __METAL_VERSION__
	return atan( x );
#else
	return std::atan( x );
#endif
}

inline float vSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float vPowPos( float base, float exponent ) {
	const float b = vMax( base, 1e-6f );
#ifdef __METAL_VERSION__
	return pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float vDot3( VfxF3 a, VfxF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline VfxF3 vSub3( VfxF3 a, VfxF3 b ) {
	return VfxF3{ a.x - b.x, a.y - b.y, a.z - b.z };
}

inline VfxF3 vAdd3( VfxF3 a, VfxF3 b ) {
	return VfxF3{ a.x + b.x, a.y + b.y, a.z + b.z };
}

inline VfxF3 vScale3( VfxF3 a, float s ) {
	return VfxF3{ a.x * s, a.y * s, a.z * s };
}

inline float vLenSq3( VfxF3 a ) {
	return vDot3( a, a );
}

inline float vLen3( VfxF3 a ) {
	return vSqrt( vLenSq3( a ) );
}

// Henyey-Greenstein phase function normalized to 1 / (4 * pi) isotropic baseline.
inline float evalHenyeyGreenstein( float cosTheta, float g ) {
	const float gc = vClamp( g, -0.95f, 0.95f );
	const float g2 = gc * gc;
	const float denom = vMax( 1.0f + g2 - 2.0f * gc * vClamp( cosTheta, -1.0f, 1.0f ), 1e-4f );
	return kVfxInvFourPi * ( 1.0f - g2 ) / ( denom * vSqrt( denom ) );
}

// Friedlander blast overpressure waveform across a shock shell.
// tau = (frontRadiusM - sampleRadiusM) / shellThicknessM:
//   tau < -0.15 : ahead of shock (0)
//   [-0.15, 0]  : steep smooth shock rise to +1.0
//   [0, 3.5]    : Friedlander (1 - tau) * exp(-b * tau) positive + rarefaction phase
inline float evalFriedlanderWave( float tau, float decayB ) {
	if ( tau <= -0.15f || tau >= 3.5f ) {
		return 0.0f;
	}
	if ( tau < 0.0f ) {
		const float u = ( tau + 0.15f ) * ( 1.0f / 0.15f );
		return u * u * ( 3.0f - 2.0f * u );
	}
	const float b = vClamp( decayB, 0.1f, 10.0f );
	const float tailFade = 1.0f - vClamp( ( tau - 2.75f ) * ( 1.0f / 0.75f ), 0.0f, 1.0f );
	return ( 1.0f - tau ) * vExp( -b * tau ) * tailFade;
}

// Damped expanding sinusoidal ripple displacement on a shield dome.
inline float evalForcefieldRippleWave( float geodesicDistM, float currentRadiusM, float waveNumberK,
									   float angularFreqW, float dampingD, float ageSec, float bandWidthM,
									   float peakAmplitude ) {
	if ( ageSec < 0.0f || peakAmplitude <= 0.0f ) {
		return 0.0f;
	}
	const float bw = vMax( bandWidthM, 1e-3f );
	const float dr = ( geodesicDistM - currentRadiusM ) / bw;
	const float packet = vExp( -dr * dr );
	const float damped = vExp( -vMax( dampingD, 0.0f ) * ageSec );
	const float osc = vSin( waveNumberK * geodesicDistM - angularFreqW * ageSec );
	return peakAmplitude * osc * damped * packet;
}

// Analytical closest-approach volumetric capsule/cone scattering luminance scalar.
inline float evalVolumetricBeamScalar( VfxF3 rayOrigin, VfxF3 rayDir, float maxRayT,
									   ORRA_VBFD_THREAD const VolumetricBeamGpu& beam ) {
	const VfxF3 pA{ beam.startPosAndStartRadius.x, beam.startPosAndStartRadius.y,
					beam.startPosAndStartRadius.z };
	const VfxF3 pB{ beam.endPosAndEndRadius.x, beam.endPosAndEndRadius.y, beam.endPosAndEndRadius.z };
	const float rA = vMax( beam.startPosAndStartRadius.w, 1e-4f );
	const float rB = vMax( beam.endPosAndEndRadius.w, 1e-4f );
	const float intensity = vMax( beam.colorAndIntensity.w, 0.0f );
	if ( intensity <= 0.0f ) {
		return 0.0f;
	}

	const VfxF3 ab = vSub3( pB, pA );
	const float segLenSq = vLenSq3( ab );
	const float segLen = vSqrt( segLenSq );

	// Analytical closest point between ray O + t*D (t in [0, maxRayT]) and segment A + s*AB (s in [0, 1]).
	float tRay = 0.0f;
	float sSeg = 0.0f;
	VfxF3 axisUnit{ 0.0f, 0.0f, 1.0f };
	if ( segLen > 1e-5f ) {
		axisUnit = vScale3( ab, 1.0f / segLen );
		const VfxF3 w0 = vSub3( rayOrigin, pA );
		const float bDot = vDot3( rayDir, axisUnit );
		const float dDot = vDot3( rayDir, w0 );
		const float eDot = vDot3( axisUnit, w0 );
		const float denom = 1.0f - bDot * bDot;
		float uSegM = 0.0f;
		if ( denom > 1e-5f ) {
			uSegM = ( eDot - bDot * dDot ) / denom;
			uSegM = vClamp( uSegM, 0.0f, segLen );
		} else {
			uSegM = vClamp( eDot, 0.0f, segLen );
		}
		sSeg = uSegM / segLen;
		const VfxF3 closestSeg = vAdd3( pA, vScale3( axisUnit, uSegM ) );
		tRay = vClamp( vDot3( vSub3( closestSeg, rayOrigin ), rayDir ), 0.0f, maxRayT );
		// Refine sSeg against clamped tRay so endpoint/depth-occluded hits stay exact.
		const VfxF3 closestRay = vAdd3( rayOrigin, vScale3( rayDir, tRay ) );
		sSeg = vClamp( vDot3( vSub3( closestRay, pA ), axisUnit ) / segLen, 0.0f, 1.0f );
	} else {
		tRay = vClamp( vDot3( vSub3( pA, rayOrigin ), rayDir ), 0.0f, maxRayT );
	}

	const VfxF3 segPt = vAdd3( pA, vScale3( ab, sSeg ) );
	const VfxF3 rayPt = vAdd3( rayOrigin, vScale3( rayDir, tRay ) );
	const float dMinSq = vLenSq3( vSub3( rayPt, segPt ) );

	const float coreR = rA + ( rB - rA ) * sSeg;
	const float haloScale = vMax( beam.scatterParams.x, 1.0f );
	const float haloR = coreR * haloScale;
	if ( dMinSq >= haloR * haloR * 16.0f ) {
		return 0.0f;
	}

	const float coreR2 = coreR * coreR;
	const float falloffPow = vClamp( beam.scatterParams.y, 0.5f, 8.0f );
	const float invSqCore = coreR2 / ( coreR2 + dMinSq );
	const float coreTerm = vPowPos( invSqCore, falloffPow );

	// Closed-form Lorentzian path integral across the halo intersection span [t0, t1].
	const float cosAxis = vDot3( rayDir, axisUnit );
	const float sinAxis = vSqrt( vMax( 1.0f - cosAxis * cosAxis, 0.0f ) );
	const float a = vSqrt( coreR2 + dMinSq );
	const float halfSpan = haloR * 2.5f / vMax( sinAxis, 0.15f );
	const float t0 = vMax( tRay - halfSpan, 0.0f );
	const float t1 = vMin( tRay + halfSpan, maxRayT );
	float scatterIntegral = 0.0f;
	if ( t1 > t0 ) {
		if ( sinAxis > 1e-3f ) {
			const float invA = 1.0f / a;
			const float ang1 = vAtan( sinAxis * ( t1 - tRay ) * invA );
			const float ang0 = vAtan( sinAxis * ( t0 - tRay ) * invA );
			scatterIntegral = ( coreR2 / ( a * sinAxis ) ) * ( ang1 - ang0 );
		} else {
			scatterIntegral = ( coreR2 / ( a * a ) ) * ( t1 - t0 );
		}
	}

	const float scatterDensity = vMax( beam.scatterParams.z, 0.0f );
	const float phase = 4.0f * kVfxPi * evalHenyeyGreenstein( cosAxis, beam.scatterParams.w );
	const float normalizedScatter = scatterIntegral / vMax( 2.0f * coreR, 1e-4f );
	const float haloTerm = scatterDensity * phase * normalizedScatter;
	return intensity * ( coreTerm + haloTerm );
}

#ifdef __METAL_VERSION__
inline float evalVolumetricBeamScalar( VfxF3 rayOrigin, VfxF3 rayDir, float maxRayT,
									   device const VolumetricBeamGpu& beam ) {
	const VolumetricBeamGpu localBeam = beam;
	return evalVolumetricBeamScalar( rayOrigin, rayDir, maxRayT, localBeam );
}
#endif

// Maps 1-based PhysicalFieldBus LiquidSpeciesId to 0-based thermo::LiquidSpeciesKind.
inline uint32_t fieldBusSpeciesToThermoKind( uint32_t busSpeciesId ) {
	switch ( busSpeciesId ) {
		case engine::core::fields::kLiquidSpeciesFreshWater:
			return engine::physics::thermo::kLiquidSpeciesFreshWater;
		case engine::core::fields::kLiquidSpeciesSaltBrine:
			return engine::physics::thermo::kLiquidSpeciesSeawaterBrine;
		case engine::core::fields::kLiquidSpeciesArterialBlood:
			return engine::physics::thermo::kLiquidSpeciesArterialBlood;
		case engine::core::fields::kLiquidSpeciesVenousBlood:
			return engine::physics::thermo::kLiquidSpeciesVenousBlood;
		case engine::core::fields::kLiquidSpeciesLampOil:
		case engine::core::fields::kLiquidSpeciesTarPitch:
			return engine::physics::thermo::kLiquidSpeciesCrudeMotorOil;
		case engine::core::fields::kLiquidSpeciesAcidCorrosive:
			return engine::physics::thermo::kLiquidSpeciesCorrosiveAcid;
		case engine::core::fields::kLiquidSpeciesMudSlurry:
			return engine::physics::thermo::kLiquidSpeciesMudSiltSlurry;
		case engine::core::fields::kLiquidSpeciesPlantResin:
			return engine::physics::thermo::kLiquidSpeciesPineResinSap;
		case engine::core::fields::kLiquidSpeciesInkDye:
			return engine::physics::thermo::kLiquidSpeciesIronGallInk;
		default:
			return engine::physics::thermo::kLiquidSpeciesFreshWater;
	}
}

// Evaluates moisture retention [0..1] for a liquid decal under species volatility, T and RH.
inline float evalDecalRemainingWetness( float initialWetness01, float ageSec, float evapRatePerS,
										float volatilityScale, float tempC, float rh01,
										bool persistentNoEvap ) {
	const float w0 = vClamp( initialWetness01, 0.0f, 1.0f );
	if ( persistentNoEvap || ageSec <= 0.0f || evapRatePerS <= 0.0f || volatilityScale <= 0.0f ) {
		return w0;
	}
	const float dryDrive = vMax( 1.0f - vClamp( rh01, 0.0f, 0.99f ), 0.02f );
	const float tempFactor = vExp( 0.055f * vClamp( tempC - 20.0f, -35.0f, 60.0f ) );
	const float effRate = evapRatePerS * volatilityScale * dryDrive * tempFactor;
	return w0 * vExp( -effRate * ageSec );
}

} // namespace vfx_math

} // namespace vfx
} // namespace render
} // namespace engine

#undef ORRA_VBFD_CONST
#undef ORRA_VBFD_THREAD

#endif // ORRA_RENDER_VFX_VOLUMETRIC_BEAMS_AND_FLUID_DECALS_H
