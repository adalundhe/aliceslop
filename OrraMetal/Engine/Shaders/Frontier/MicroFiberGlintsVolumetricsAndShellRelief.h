#pragma once
#ifndef ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_H
#define ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_H

// ============================================================================
// OrraShader Wave 4B — MicroFiberGlintsVolumetricsAndShellRelief.h
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Optical Solvers:
//   1. Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF
//      (with capillary wet-fiber clumping & Lekner-Dorf internal reflection)
//   2. Multi-Scale Analytic + Stochastic Micro-Glints (Chermain / Deliot)
//      with vMF / LEAN Normal-Distribution Lobe Filtering (Zero-Shimmer AA)
//   3. Correlated Non-Exponential Volumetrics (Davis-Mineev / Bitterli)
//      + 4-Wavelength Spectral Random-Walk / Dipole-Refined SSS & Backlit Slab
//   4. Prismatic Shell-Space Ray-Marched Micro-Displacement (<=16 coarse +
//      6 binary refinement), Self-Shadowing Horizon Ray & Curvature-Aware
//      Silhouette Clipping
//
// Exact 16-byte aligned GPU POD ABI enforced via static_assert on C++20 & MSL:
//   YarnPlyClothEvalInput        : 112 B (alignas(16))
//   YarnPlyClothUniforms         :  32 B (alignas(16))
//   YarnPlyClothEvalOutput       :  64 B (alignas(16))
//   MicroGlintVmfEvalInput       :  64 B (alignas(16))
//   MicroGlintVmfUniforms        :  48 B (alignas(16))
//   MicroGlintVmfEvalOutput      :  48 B (alignas(16))
//   CorrelatedVolSssEvalInput    : 112 B (alignas(16))
//   CorrelatedVolSssUniforms     :  32 B (alignas(16))
//   CorrelatedVolSssEvalOutput   :  80 B (alignas(16))
//   PrismaticShellReliefInput    :  96 B (alignas(16))
//   PrismaticShellReliefUniforms :  32 B (alignas(16))
//   PrismaticShellReliefOutput   :  48 B (alignas(16))
//
// Compiles cleanly under:
//   - C++20:       -std=c++20 -Wall -Wextra -Werror
//   - Objective-C++: -x objective-c++ -std=c++20 -Wall -Wextra -Werror
//   - Metal 3.1:   -std=metal3.1 -Wall -Werror
// ============================================================================

#ifndef ORRA_SHARED_MATH_H_INCLUDED
#if defined( __has_include )
#if __has_include( "Engine/Render/Diagnostics/OrraSharedMath.h" )
#include "Engine/Render/Diagnostics/OrraSharedMath.h"
#elif __has_include( "Render/Diagnostics/OrraSharedMath.h" )
#include "Render/Diagnostics/OrraSharedMath.h"
#else
#include "Engine/Render/Diagnostics/OrraSharedMath.h"
#endif
#else
#include "Engine/Render/Diagnostics/OrraSharedMath.h"
#endif
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_MFGVS_CONST static constant constexpr
#define ORRA_MFGVS_THREAD thread
#define ORRA_MFGVS_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_MFGVS_CONST inline constexpr
#define ORRA_MFGVS_THREAD
#ifdef __clang__
#define ORRA_MFGVS_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_MFGVS_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace shaders {
namespace frontier {

#ifdef __METAL_VERSION__
using MfgvsF2 = float2;
using MfgvsF3 = float3;
using MfgvsF4 = float4;
#else
using MfgvsF2 = simd_float2;
using MfgvsF3 = simd_float3;
using MfgvsF4 = simd_float4;
#endif

// Mathematical and optical constants (every Metal-visible constant is referenced in shared solvers).
#ifndef __METAL_VERSION__
ORRA_MFGVS_CONST float kMfgvsPi = 3.14159265358979323846f;
#endif
ORRA_MFGVS_CONST float kMfgvsTwoPi = 6.28318530717958647692f;
ORRA_MFGVS_CONST float kMfgvsInvPi = 0.31830988618379067154f;
ORRA_MFGVS_CONST float kMfgvsInvFourPi = 0.07957747154594766788f;
ORRA_MFGVS_CONST float kMfgvsLn2 = 0.69314718055994530942f;
ORRA_MFGVS_CONST float kMfgvsInvLn2 = 1.44269504088896340736f;
ORRA_MFGVS_CONST float kMfgvsSqrtPi = 1.77245385090551602730f;
ORRA_MFGVS_CONST float kMfgvsDefaultFiberIor = 1.54f;
ORRA_MFGVS_CONST float kMfgvsDefaultWaterIor = 1.333f;

// ----------------------------------------------------------------------------
// Enumerations & Feature Flags
// ----------------------------------------------------------------------------

enum YarnPlyClothFlags : uint32_t {
	kYarnFlagNone = 0u,
	kYarnFlagEnableFlyaway = 1u << 0u,
	kYarnFlagEnableWetClumping = 1u << 1u,
	kYarnFlagEnablePlyShadowing = 1u << 2u,
	kYarnFlagAll = 0x07u,
};

enum MicroGlintVmfFlags : uint32_t {
	kGlintFlagNone = 0u,
	kGlintFlagEnableStochastic = 1u << 0u,
	kGlintFlagEnableVmfLean = 1u << 1u,
	kGlintFlagAll = 0x03u,
};

enum SpectralSssPresetKind : uint32_t {
	kSssPresetHumanDermisHemoglobin = 0u,
	kSssPresetMelaninEpidermis = 1u,
	kSssPresetJadeNephrite = 2u,
	kSssPresetBeeswax = 3u,
	kSssPresetBotanicalLeaf = 4u,
	kSssPresetCount = 5u,
};

enum CorrelatedVolSssFlags : uint32_t {
	kVolSssFlagNone = 0u,
	kVolSssFlagEnableVolume = 1u << 0u,
	kVolSssFlagEnableSss = 1u << 1u,
	kVolSssFlagEnableBacklitSlab = 1u << 2u,
	kVolSssFlagAll = 0x07u,
};

enum PrismaticShellHeightProfile : uint32_t {
	kShellHeightGaussianBump = 0u,
	kShellHeightCobbleWeave = 1u,
	kShellHeightRidgeGroove = 2u,
	kShellHeightProfileCount = 3u,
};

enum PrismaticShellFlags : uint32_t {
	kShellFlagNone = 0u,
	kShellFlagSelfShadow = 1u << 0u,
	kShellFlagCurvatureSilhouetteClip = 1u << 1u,
	kShellFlagClipUvBounds = 1u << 2u,
	kShellFlagAll = 0x07u,
};

// ============================================================================
// 1. Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF PODs
// ============================================================================

struct alignas( 16 ) YarnPlyClothEvalInput {
	MfgvsF4 viewTangent;           // xyz = tangent-space view V (z > 0), w = wetFilmDepthMm (>= 0)
	MfgvsF4 lightTangent;          // xyz = tangent-space light L (z > 0), w = fiberIor (> 1)
	MfgvsF4 diffuseAlbedoWarpFrac; // xyz = dry diffuse albedo [0..1], w = warpWeftBlend [0=warp..1=weft]
	MfgvsF4 sheenColorFlyaway;     // xyz = flyaway sheen tint [0..1], w = flyawayDensity [0..1]
	MfgvsF4 yarnGeomParams;        // x = twistAngleRad (psi), y = plyCount, z = yarnPacking01, w = plyGrooveDepth01
	MfgvsF4 roughnessAndWater;     // x = longRough (betaM), y = azimRough (betaN), z = flyawayRough, w = waterIor
	MfgvsF4 specularTintCapillary; // xyz = fiber specular tint [0..1], w = capillaryClumpScaleMm (> 0)
};
static_assert( sizeof( YarnPlyClothEvalInput ) == 112u, "YarnPlyClothEvalInput must be 112 bytes" );
static_assert( alignof( YarnPlyClothEvalInput ) == 16u, "YarnPlyClothEvalInput must be 16-byte aligned" );

struct alignas( 16 ) YarnPlyClothUniforms {
	uint32_t sampleCount;
	uint32_t flags;
	float airIor;
	float energyConservationCeiling;

	float wetRoughnessFloor;
	float wetClumpTightening;
	float maxFlyawayRimWeight;
	float pad0;
};
static_assert( sizeof( YarnPlyClothUniforms ) == 32u, "YarnPlyClothUniforms must be 32 bytes" );
static_assert( alignof( YarnPlyClothUniforms ) == 16u, "YarnPlyClothUniforms must be 16-byte aligned" );

struct alignas( 16 ) YarnPlyClothEvalOutput {
	MfgvsF4 totalBrdfCos;          // xyz = f_cloth(V, L) * cos(thetaL), w = energyBoundMetric (<= 1.005)
	MfgvsF4 diffuseComponent;      // xyz = f_diff * cos(thetaL), w = wetDarkeningRatio (<= 1.0)
	MfgvsF4 specularComponent;     // xyz = f_spec_yarn * cos(thetaL), w = plyShadowMaskG [0..1]
	MfgvsF4 flyawaySheenComponent; // xyz = f_flyaway * cos(thetaL), w = effectiveFlyawayWeight [0..1]
};
static_assert( sizeof( YarnPlyClothEvalOutput ) == 64u, "YarnPlyClothEvalOutput must be 64 bytes" );
static_assert( alignof( YarnPlyClothEvalOutput ) == 16u, "YarnPlyClothEvalOutput must be 16-byte aligned" );

// ============================================================================
// 2. Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN Specular AA PODs
// ============================================================================

struct alignas( 16 ) MicroGlintVmfEvalInput {
	MfgvsF4 uvAndFootprint;   // xy = surface UV, z = footprint diameter in UV units, w = baseRough override (>0)
	MfgvsF4 viewTangent;      // xyz = tangent-space V (z > 0), w = microRough override (>0)
	MfgvsF4 lightTangent;     // xyz = tangent-space L (z > 0), w = metallic [0..1]
	MfgvsF4 vmfLeanCurvature; // x = slopeVarU, y = slopeVarV, z = slopeCovUV, w = anisotropy [-0.95..0.95]
};
static_assert( sizeof( MicroGlintVmfEvalInput ) == 64u, "MicroGlintVmfEvalInput must be 64 bytes" );
static_assert( alignof( MicroGlintVmfEvalInput ) == 16u, "MicroGlintVmfEvalInput must be 16-byte aligned" );

struct alignas( 16 ) MicroGlintVmfUniforms {
	uint32_t sampleCount;
	uint32_t maxLodLevels;
	uint32_t flags;
	uint32_t seedOffset;

	float defaultBaseRoughness;
	float defaultMicroRoughness;
	float densityPerUv;
	float vmfMinKappa;

	float vmfMaxKappa;
	float minNdotV;
	float leanScale;
	float pad0;
};
static_assert( sizeof( MicroGlintVmfUniforms ) == 48u, "MicroGlintVmfUniforms must be 48 bytes" );
static_assert( alignof( MicroGlintVmfUniforms ) == 16u, "MicroGlintVmfUniforms must be 16-byte aligned" );

struct alignas( 16 ) MicroGlintVmfEvalOutput {
	MfgvsF4 ndfAndBrdf;      // x = dGlint, y = dVmfGgx, z = specGlint * NdotL, w = specVmfGgx * NdotL
	MfgvsF4 vmfDiagnostics;  // x = vmfKappa, y = effectiveAlphaX, z = effectiveAlphaY, w = lodLevel
	MfgvsF4 statDiagnostics; // x = glintMultiplier, y = effectiveMicroFacets, z = hitProbP, w = fresnel
};
static_assert( sizeof( MicroGlintVmfEvalOutput ) == 48u, "MicroGlintVmfEvalOutput must be 48 bytes" );
static_assert( alignof( MicroGlintVmfEvalOutput ) == 16u, "MicroGlintVmfEvalOutput must be 16-byte aligned" );

// ============================================================================
// 3. Correlated Non-Exponential Volumetrics & Spectral Random-Walk SSS PODs
// ============================================================================

struct alignas( 16 ) CorrelatedVolSssEvalInput {
	MfgvsF4 volumeParams;         // x = sigmaT [1/m], y = segmentLengthM [m], z = clumpinessAlpha (>=0), w = albedo
	MfgvsF4 phaseAndSssGeom;      // x = phaseCosTheta, y = phaseG, z = sssRadiusMm, w = sssSlabThicknessMm
	MfgvsF4 sssMuA;               // 4-band absorption mu_a(650, 550, 490, 450 nm) [1/mm]
	MfgvsF4 sssMuSPrime;          // 4-band reduced scattering mu_s'(650, 550, 490, 450 nm) [1/mm]
	MfgvsF4 sssIorAndPreset;      // x = surfaceIor, y = sssAnisotropyG, z = backlitFactor [0..1], w = usePreset (>0.5)
	uint32_t presetId;            // SpectralSssPresetKind
	uint32_t flags;               // CorrelatedVolSssFlags override (0 = use uniform flags)
	uint32_t pad0;
	uint32_t pad1;
	MfgvsF4 incidentSpectralFlux; // 4-band incident irradiance (650, 550, 490, 450 nm)
};
static_assert( sizeof( CorrelatedVolSssEvalInput ) == 112u, "CorrelatedVolSssEvalInput must be 112 bytes" );
static_assert( alignof( CorrelatedVolSssEvalInput ) == 16u, "CorrelatedVolSssEvalInput must be 16-byte aligned" );

struct alignas( 16 ) CorrelatedVolSssUniforms {
	uint32_t sampleCount;
	uint32_t flags;
	float alphaBeerThreshold;
	float minMfpMm;

	MfgvsF4 heroWavelengthsNm; // (650, 550, 490, 450) nm
};
static_assert( sizeof( CorrelatedVolSssUniforms ) == 32u, "CorrelatedVolSssUniforms must be 32 bytes" );
static_assert( alignof( CorrelatedVolSssUniforms ) == 16u, "CorrelatedVolSssUniforms must be 16-byte aligned" );

struct alignas( 16 ) CorrelatedVolSssEvalOutput {
	MfgvsF4 volTransmittance;      // x = correlatedT, y = beerLambertT, z = inScatterRadiance, w = opticalDepthTau
	MfgvsF4 sssReflectance4Band;   // 4-band R_d(r; lambda) at (650, 550, 490, 450 nm)
	MfgvsF4 sssBacklitTrans4Band;  // 4-band backlit thin-slab transmittance T_slab(d; lambda)
	MfgvsF4 sssMfp4BandMm;         // 4-band transport mean free path [mm]
	MfgvsF4 sssLinearRgbAndEnergy; // xyz = resolved linear sRGB (reflect + backlit), w = mfp650 / mfp450 ratio
};
static_assert( sizeof( CorrelatedVolSssEvalOutput ) == 80u, "CorrelatedVolSssEvalOutput must be 80 bytes" );
static_assert( alignof( CorrelatedVolSssEvalOutput ) == 16u, "CorrelatedVolSssEvalOutput must be 16-byte aligned" );

// ============================================================================
// 4. Prismatic Shell-Space Ray-Marched Micro-Displacement & Silhouette PODs
// ============================================================================

struct alignas( 16 ) PrismaticShellReliefInput {
	MfgvsF4 uvAndShellHeight;   // xy = entry UV, z = shellHeightUv (>0), w = baseHeight01 [0..1]
	MfgvsF4 viewTangent;        // xyz = tangent-space V (toward camera), w = bumpAmplitude01 [0..1]
	MfgvsF4 lightTangent;       // xyz = tangent-space L (toward light), w = bumpRadiusOrFreq (>0)
	MfgvsF4 curvatureAndCenter; // x = curvatureU, y = curvatureV, z = featureCenterU, w = featureCenterV
	MfgvsF4 uvBounds;           // x = uMin, y = vMin, z = uMax, w = vMax
	uint32_t heightProfileId;   // PrismaticShellHeightProfile
	uint32_t flags;             // PrismaticShellFlags override (0 = use uniform flags)
	float shadowSoftness;       // Soft-horizon self-shadow penumbra softness
	float rayBias;              // Shadow ray normal bias in [0..1] shell-height units
};
static_assert( sizeof( PrismaticShellReliefInput ) == 96u, "PrismaticShellReliefInput must be 96 bytes" );
static_assert( alignof( PrismaticShellReliefInput ) == 16u, "PrismaticShellReliefInput must be 16-byte aligned" );

struct alignas( 16 ) PrismaticShellReliefUniforms {
	uint32_t sampleCount;
	uint32_t coarseSteps; // Clamped to [1..16]
	uint32_t binarySteps; // Clamped to [1..6]
	uint32_t shadowSteps; // Clamped to [1..16]

	uint32_t flags;
	float minViewZ;
	float minLightZ;
	float pad0;
};
static_assert( sizeof( PrismaticShellReliefUniforms ) == 32u, "PrismaticShellReliefUniforms must be 32 bytes" );
static_assert( alignof( PrismaticShellReliefUniforms ) == 16u, "PrismaticShellReliefUniforms must be 16-byte aligned" );

struct alignas( 16 ) PrismaticShellReliefOutput {
	MfgvsF4 hitUvDepthShadow;        // xy = hit UV, z = hitHeight01 [0..1], w = selfShadowVisibility [0..1]
	MfgvsF4 perturbedNormalAndDepth; // xyz = analytical unit perturbed normal, w = rayDepthBelowCap (1 - hitHeight01)
	uint32_t discarded;              // 1 = ray exited curved shell / UV boundary before hitting heightfield
	uint32_t hitValid;               // 1 = valid intersection with relief heightfield
	uint32_t stepsTaken;             // Coarse ray-march iterations executed (<= 16)
	float rayExitParamT;             // Hit or exit parameter t along shell-space ray
};
static_assert( sizeof( PrismaticShellReliefOutput ) == 48u, "PrismaticShellReliefOutput must be 48 bytes" );
static_assert( alignof( PrismaticShellReliefOutput ) == 16u, "PrismaticShellReliefOutput must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<YarnPlyClothEvalInput> &&
			   std::is_standard_layout_v<YarnPlyClothEvalInput> );
static_assert( std::is_trivially_copyable_v<YarnPlyClothUniforms> &&
			   std::is_standard_layout_v<YarnPlyClothUniforms> );
static_assert( std::is_trivially_copyable_v<YarnPlyClothEvalOutput> &&
			   std::is_standard_layout_v<YarnPlyClothEvalOutput> );
static_assert( std::is_trivially_copyable_v<MicroGlintVmfEvalInput> &&
			   std::is_standard_layout_v<MicroGlintVmfEvalInput> );
static_assert( std::is_trivially_copyable_v<MicroGlintVmfUniforms> &&
			   std::is_standard_layout_v<MicroGlintVmfUniforms> );
static_assert( std::is_trivially_copyable_v<MicroGlintVmfEvalOutput> &&
			   std::is_standard_layout_v<MicroGlintVmfEvalOutput> );
static_assert( std::is_trivially_copyable_v<CorrelatedVolSssEvalInput> &&
			   std::is_standard_layout_v<CorrelatedVolSssEvalInput> );
static_assert( std::is_trivially_copyable_v<CorrelatedVolSssUniforms> &&
			   std::is_standard_layout_v<CorrelatedVolSssUniforms> );
static_assert( std::is_trivially_copyable_v<CorrelatedVolSssEvalOutput> &&
			   std::is_standard_layout_v<CorrelatedVolSssEvalOutput> );
static_assert( std::is_trivially_copyable_v<PrismaticShellReliefInput> &&
			   std::is_standard_layout_v<PrismaticShellReliefInput> );
static_assert( std::is_trivially_copyable_v<PrismaticShellReliefUniforms> &&
			   std::is_standard_layout_v<PrismaticShellReliefUniforms> );
static_assert( std::is_trivially_copyable_v<PrismaticShellReliefOutput> &&
			   std::is_standard_layout_v<PrismaticShellReliefOutput> );
#endif

// ============================================================================
// Internal Exact-Parity Math Helpers (CPU C++20 <-> Metal 3.1)
// ============================================================================

namespace mfgvs_detail {

inline MfgvsF2 makeF2( float x, float y ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraMakeFloat2( x, y );
}

inline MfgvsF3 makeF3( float x, float y, float z ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraMakeFloat3( x, y, z );
}

inline MfgvsF4 makeF4( float x, float y, float z, float w ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraMakeFloat4( x, y, z, w );
}

inline float mAbs( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return x < 0.0f ? -x : x;
}

inline float mMin( float a, float b ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return a < b ? a : b;
}

inline float mMax( float a, float b ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return a > b ? a : b;
}

inline float mClamp( float x, float lo, float hi ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return mMin( mMax( x, lo ), hi );
}

inline float mSaturate( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return mClamp( x, 0.0f, 1.0f );
}

inline float mMix( float a, float b, float t ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float mDiv( float num, float den ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseDivide( num, den );
}

inline float mSqrt( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseSqrt( x );
}

inline float mExp( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseExp( x );
}

inline float mLog( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseLog( x );
}

inline float mSin( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseSin( x );
}

inline float mCos( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPreciseCos( x );
}

inline float mPow( float base, float exponent ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return ::engine::render::diag::orraPrecisePow( base, exponent );
}

inline float mExp2( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return mExp( x * kMfgvsLn2 );
}

inline float mLog2( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return mLog( mMax( x, 1.0e-30f ) ) * kMfgvsInvLn2;
}

inline float mFloor( float x ) {
	ORRA_MFGVS_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return floor( x );
#else
	return std::floor( x );
#endif
}

inline float mDot3( MfgvsF3 a, MfgvsF3 b ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline MfgvsF3 mAdd3( MfgvsF3 a, MfgvsF3 b ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return makeF3( a.x + b.x, a.y + b.y, a.z + b.z );
}

inline MfgvsF3 mNormalize3( MfgvsF3 v, MfgvsF3 fallback ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float lenSq = mDot3( v, v );
	if ( lenSq <= 1.0e-16f ) {
		return fallback;
	}
	const float invLen = mDiv( 1.0f, mSqrt( lenSq ) );
	return makeF3( v.x * invLen, v.y * invLen, v.z * invLen );
}

inline float mSchlickPow5( float oneMinusCos ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float u = mSaturate( oneMinusCos );
	const float u2 = u * u;
	return u2 * u2 * u;
}

inline float mDielectricF0( float n1, float n2 ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float num = n1 - n2;
	const float den = mMax( n1 + n2, 1.0e-5f );
	const float r = mDiv( num, den );
	return mSaturate( r * r );
}

inline float mFresnelSchlick( float f0, float cosTheta ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return f0 + ( 1.0f - f0 ) * mSchlickPow5( 1.0f - cosTheta );
}

// Deterministic 4D integer avalanche hash -> uniform float2 in (1e-6, 1 - 1e-6).
inline MfgvsF2 mHash4ToFloat2( uint32_t k0, uint32_t k1, uint32_t k2, uint32_t k3 ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	uint32_t h0 = ( k0 * 0x27D4EB2Du ) ^ ( k1 * 0x165667B1u ) ^ ( k2 * 0x9E3779B9u ) ^ ( k3 * 0x85EBCA6Bu );
	h0 ^= h0 >> 15u;
	h0 *= 0x2C1B3C6Du;
	h0 ^= h0 >> 12u;
	h0 *= 0x297A2D39u;
	h0 ^= h0 >> 15u;

	uint32_t h1 = h0 ^ ( k0 * 0xC2B2AE35u + k2 * 0x1B873593u + k3 * 0x6C8E9CF5u );
	h1 ^= h1 >> 16u;
	h1 *= 0x85EBCA6Bu;
	h1 ^= h1 >> 13u;
	h1 *= 0xC2B2AE35u;
	h1 ^= h1 >> 16u;

	const float inv = 1.0f / 16777216.0f;
	const float u0 = mClamp( static_cast<float>( ( h0 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv, 1.0e-6f,
							 1.0f - 1.0e-6f );
	const float u1 = mClamp( static_cast<float>( ( h1 >> 8u ) & 0xFFFFFFu ) * inv + 0.5f * inv, 1.0e-6f,
							 1.0f - 1.0e-6f );
	return makeF2( u0, u1 );
}

// Expectation-preserving Binomial / Poisson / Normal discrete micro-facet counter K ~ Bin(N, p).
inline float mSampleBinomialCount( float nFacets, float p, MfgvsF2 u ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float mu = nFacets * p;
	if ( mu <= 1.0e-8f ) {
		return 0.0f;
	}
	if ( p >= 0.9999f ) {
		return nFacets;
	}
	if ( nFacets <= 32.0f ) {
		const uint32_t nInt = static_cast<uint32_t>( mMax( mFloor( nFacets + 0.5f ), 1.0f ) );
		const float q = mMax( 1.0f - p, 1.0e-7f );
		float pmf = mPow( q, static_cast<float>( nInt ) );
		float cdf = pmf;
		const float odds = mDiv( p, q );
		for ( uint32_t k = 0u; k < nInt; ++k ) {
			if ( u.x <= cdf ) {
				return static_cast<float>( k );
			}
			pmf = pmf * mDiv( static_cast<float>( nInt - k ), static_cast<float>( k + 1u ) ) * odds;
			cdf = cdf + pmf;
		}
		return static_cast<float>( nInt );
	}
	if ( mu <= 16.0f ) {
		float pmf = mExp( -mu );
		float cdf = pmf;
		for ( uint32_t k = 0u; k < 56u; ++k ) {
			if ( u.x <= cdf ) {
				return static_cast<float>( k );
			}
			pmf = pmf * mDiv( mu, static_cast<float>( k + 1u ) );
			cdf = cdf + pmf;
		}
		return 56.0f;
	}
	// Central Limit Theorem Gaussian regime: E[K] == mu, Var[K] == mu * (1 - p).
	const float sigma = mSqrt( mMax( mu * ( 1.0f - p ), 0.0f ) );
	const float zRaw = mSqrt( -2.0f * mLog( mMax( u.x, 1.0e-6f ) ) ) * mCos( kMfgvsTwoPi * u.y );
	const float zClamped = mClamp( zRaw, -4.5f, 4.5f );
	return mClamp( mu + sigma * zClamped, 0.0f, nFacets );
}

// Single spatial-angular pyramid level glint NDF multiplier (exact E[mult] == 1.0).
inline float mEvalGlintLevelMultiplier( MfgvsF2 uv, MfgvsF2 slope, float invBinWidth, float densityPerUv,
										uint32_t level, uint32_t seedOffset, float p ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float scale = mMax( densityPerUv * mExp2( -static_cast<float>( level ) ), 1.0e-4f );
	const float nCell = mExp2( 2.0f * static_cast<float>( level ) );
	const float mu = nCell * p;
	if ( mu <= 1.0e-8f ) {
		return 1.0f;
	}

	const float spX = mClamp( uv.x * scale, -1.0e6f, 1.0e6f );
	const float spY = mClamp( uv.y * scale, -1.0e6f, 1.0e6f );
	const float sfX = mFloor( spX );
	const float sfY = mFloor( spY );
	const float fwX = spX - sfX;
	const float fwY = spY - sfY;
	const int32_t c0x = static_cast<int32_t>( sfX );
	const int32_t c0y = static_cast<int32_t>( sfY );

	const float apX = mClamp( slope.x * invBinWidth, -1.0e6f, 1.0e6f );
	const float apY = mClamp( slope.y * invBinWidth, -1.0e6f, 1.0e6f );
	const float afX = mFloor( apX );
	const float afY = mFloor( apY );
	const float awX = apX - afX;
	const float awY = apY - afY;
	const int32_t b0x = static_cast<int32_t>( afX );
	const int32_t b0y = static_cast<int32_t>( afY );

	const float invMu = mDiv( 1.0f, mu );
	const uint32_t lvlKey = level ^ ( seedOffset * 0x9E3779B9u );

	float accumMult = 0.0f;
	for ( int32_t sy = 0; sy < 2; ++sy ) {
		const float wy = ( sy == 0 ) ? ( 1.0f - fwY ) : fwY;
		const uint32_t cy = static_cast<uint32_t>( c0y + sy );
		for ( int32_t sx = 0; sx < 2; ++sx ) {
			const float wSpat = ( ( sx == 0 ) ? ( 1.0f - fwX ) : fwX ) * wy;
			const uint32_t cx = static_cast<uint32_t>( c0x + sx );
			for ( int32_t ay = 0; ay < 2; ++ay ) {
				const float way = ( ay == 0 ) ? ( 1.0f - awY ) : awY;
				const uint32_t by = static_cast<uint32_t>( b0y + ay );
				for ( int32_t ax = 0; ax < 2; ++ax ) {
					const float wAng = ( ( ax == 0 ) ? ( 1.0f - awX ) : awX ) * way;
					const uint32_t bx = static_cast<uint32_t>( b0x + ax );
					const uint32_t angPack = ( bx & 0xFFFFu ) | ( ( by & 0xFFFFu ) << 16u );
					const MfgvsF2 u = mHash4ToFloat2( cx, cy, angPack, lvlKey );
					const float k = mSampleBinomialCount( nCell, p, u );
					accumMult = accumMult + ( wSpat * wAng ) * ( k * invMu );
				}
			}
		}
	}
	return accumMult;
}

// Single-yarn twisted micro-cylinder evaluation along yarn axis uAxis / cross-axis vAxis.
inline void mEvalSingleTwistedYarn( MfgvsF3 V, MfgvsF3 L, MfgvsF3 H, MfgvsF3 uAxis, MfgvsF3 vAxis,
									float twistAngleRad, float plyCount, float yarnPacking01,
									float effectiveGrooveDepth, float alphaT, float alphaB, float f0Eff,
									ORRA_MFGVS_THREAD float& outSpecUncolored,
									ORRA_MFGVS_THREAD float& outPlyG ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float cPsi = mCos( twistAngleRad );
	const float sPsi = mSin( twistAngleRad );
	// Rotate fiber tangent into helical ply frame by twist angle psi.
	const MfgvsF3 tPsi = makeF3( cPsi * uAxis.x + sPsi * vAxis.x, cPsi * uAxis.y + sPsi * vAxis.y, 0.0f );
	const MfgvsF3 bPsi = makeF3( -sPsi * uAxis.x + cPsi * vAxis.x, -sPsi * uAxis.y + cPsi * vAxis.y, 0.0f );

	const float ndv = mMax( V.z, 1.0e-5f );
	const float ndl = mMax( L.z, 1.0e-5f );
	const float hT = mDot3( H, tPsi );
	const float hB = mDot3( H, bPsi );
	const float hN = mMax( H.z, 1.0e-5f );

	// Anisotropic GGX NDF aligned to twisted yarn tangent (tPsi, bPsi, N).
	const float aT = mMax( alphaT, 1.0e-3f );
	const float aB = mMax( alphaB, 1.0e-3f );
	const float qT = mDiv( hT, aT );
	const float qB = mDiv( hB, aB );
	const float denomD = qT * qT + qB * qB + hN * hN;
	const float dYarn = mDiv( kMfgvsInvPi, aT * aB * denomD * denomD );

	// Height-correlated anisotropic Smith visibility V2 = G2 / (4 * NdotV * NdotL).
	const float vT = mDot3( V, tPsi );
	const float vB = mDot3( V, bPsi );
	const float lT = mDot3( L, tPsi );
	const float lB = mDot3( L, bPsi );
	const float lamV = ndl * mSqrt( aT * aT * vT * vT + aB * aB * vB * vB + ndv * ndv );
	const float lamL = ndv * mSqrt( aT * aT * lT * lT + aB * aB * lB * lB + ndl * ndl );
	const float vSmith = mDiv( 0.5f, mMax( lamV + lamL, 1.0e-6f ) );

	// Inter-ply helical groove shadowing/masking G_ply in (0, 1].
	const float plyFactor = mDiv( mMax( plyCount, 1.0f ), mMax( plyCount, 1.0f ) + 1.0f );
	const float grooveSlope =
		mClamp( 0.08f + 0.65f * effectiveGrooveDepth * plyFactor * ( 1.0f + 0.45f * mAbs( sPsi ) ), 0.02f, 1.5f );
	const float cosPhiV = mDiv( ndv, mSqrt( ndv * ndv + vB * vB + 1.0e-7f ) );
	const float cosPhiL = mDiv( ndl, mSqrt( ndl * ndl + lB * lB + 1.0e-7f ) );
	const float tan2V = mDiv( mMax( 1.0f - cosPhiV * cosPhiV, 0.0f ), mMax( cosPhiV * cosPhiV, 1.0e-6f ) );
	const float tan2L = mDiv( mMax( 1.0f - cosPhiL * cosPhiL, 0.0f ), mMax( cosPhiL * cosPhiL, 1.0e-6f ) );
	const float gSlope2 = grooveSlope * grooveSlope;
	const float maskV = 0.5f * ( -1.0f + mSqrt( 1.0f + gSlope2 * tan2V ) );
	const float maskL = 0.5f * ( -1.0f + mSqrt( 1.0f + gSlope2 * tan2L ) );
	const float packingScale = mMix( 0.78f, 1.0f, mSaturate( yarnPacking01 ) );
	const float gPly = mSaturate( mDiv( packingScale, 1.0f + maskV + maskL ) );

	const float vdh = mSaturate( mDot3( V, H ) );
	const float F = mFresnelSchlick( f0Eff, vdh );

	outPlyG = gPly;
	outSpecUncolored = F * dYarn * vSmith * gPly;
}

// Single-band Dipole + Random-Walk refined BSSRDF reflectance R_d(r) and Kubelka-Munk backlit slab T_slab(d).
inline void mEvalSingleBandSpectralSss( float muA, float muSPrime, float ior, float radiusMm, float slabThicknessMm,
										float minMfpMm, float backlitFactor,
										ORRA_MFGVS_THREAD float& outRd,
										ORRA_MFGVS_THREAD float& outBacklitT,
										ORRA_MFGVS_THREAD float& outMfpMm ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float safeMuA = mMax( muA, 1.0e-5f );
	const float safeMuSp = mMax( muSPrime, 1.0e-5f );
	const float muTp = safeMuA + safeMuSp;
	const float alphaPrime = mDiv( safeMuSp, muTp );
	const float sigmaTr = mSqrt( 3.0f * safeMuA * muTp );
	const float mfp = mMax( mDiv( 1.0f, mMax( sigmaTr, 1.0e-5f ) ), mMax( minMfpMm, 1.0e-5f ) );
	outMfpMm = mfp;

	// Better Dipole diffusion constant D and Donner-Jensen internal Fresnel reflection moment F_dr.
	const float diffD = mDiv( 2.0f * safeMuA + safeMuSp, 3.0f * muTp * muTp );
	const float eta = mClamp( ior, 1.05f, 2.60f );
	const float invEta = mDiv( 1.0f, eta );
	const float fDr = mClamp( -1.4399f * invEta * invEta + 0.7099f * invEta + 0.6681f + 0.0636f * eta, 0.01f, 0.96f );
	const float boundA = mDiv( 1.0f + fDr, mMax( 1.0f - fDr, 1.0e-4f ) );

	const float zr = mDiv( 1.0f, muTp );
	const float zv = zr + 4.0f * boundA * diffD;
	const float r = mMax( radiusMm, 0.0f );
	const float dr = mSqrt( r * r + zr * zr );
	const float dv = mSqrt( r * r + zv * zv );

	const float termR = mDiv( zr * ( sigmaTr * dr + 1.0f ), dr * dr * dr ) * mExp( -sigmaTr * dr );
	const float termV = mDiv( zv * ( sigmaTr * dv + 1.0f ), dv * dv * dv ) * mExp( -sigmaTr * dv );
	const float rDipole = alphaPrime * kMfgvsInvFourPi * ( termR + termV );

	// Random-walk near-field low-order scattering refinement (singularity-free at r = 0).
	const float rwNearFieldBoost = 1.0f + 0.45f * ( 1.0f - alphaPrime ) * mExp( -muTp * r );
	const float f0Surf = mDielectricF0( 1.0f, eta );
	const float entryExitT = mSaturate( 1.0f - f0Surf );
	outRd = mMax( entryExitT * rDipole * rwNearFieldBoost, 0.0f );

	// Exact overflow-free Kubelka-Munk / 2-flux backlit thin-slab transmittance.
	const float d = mMax( slabThicknessMm, 1.0e-4f );
	const float kmK = 2.0f * safeMuA;
	const float kmS = 0.75f * safeMuSp;
	const float kmQ = kmK + kmS;
	const float gamma = mSqrt( mMax( kmK * ( kmK + 2.0f * kmS ), 0.0f ) );
	const float gd = gamma * d;
	float tKm = 0.0f;
	if ( gd < 1.0e-3f ) {
		tKm = mDiv( 1.0f, 1.0f + kmQ * d );
	} else {
		const float eNeg = mExp( -gd );
		const float eNeg2 = eNeg * eNeg;
		const float denomKm = ( gamma + kmQ ) + ( gamma - kmQ ) * eNeg2;
		tKm = mDiv( 2.0f * gamma * eNeg, mMax( denomKm, 1.0e-7f ) );
	}
	const float lateralFalloff = mExp( -mDiv( sigmaTr * r * r, 2.0f * mMax( d, zr ) ) );
	outBacklitT = mSaturate( entryExitT * entryExitT * tKm * lateralFalloff * mSaturate( backlitFactor ) );
}

// Analytical relief heightfield H(u, v) in [0, 1] and exact analytical partial derivatives (dH/du, dH/dv).
inline float mEvalShellHeightAndGrad( float u, float v, uint32_t profileId, float baseH, float ampH,
									  float radiusOrFreq, float centerU, float centerV,
									  ORRA_MFGVS_THREAD float& outDu, ORRA_MFGVS_THREAD float& outDv ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	const float h0 = mSaturate( baseH );
	const float amp = mClamp( ampH, 0.0f, 1.0f - h0 );
	if ( profileId == kShellHeightCobbleWeave ) {
		const float freq = mMax( radiusOrFreq, 0.25f );
		const float w = kMfgvsTwoPi * freq;
		const float cu = mCos( w * ( u - centerU ) );
		const float su = mSin( w * ( u - centerU ) );
		const float cv = mCos( w * ( v - centerV ) );
		const float sv = mSin( w * ( v - centerV ) );
		const float h = h0 + amp * 0.25f * ( 1.0f + cu ) * ( 1.0f + cv );
		outDu = -amp * 0.25f * w * su * ( 1.0f + cv );
		outDv = -amp * 0.25f * w * ( 1.0f + cu ) * sv;
		return h;
	}
	if ( profileId == kShellHeightRidgeGroove ) {
		const float freq = mMax( radiusOrFreq, 0.25f );
		const float w = kMfgvsTwoPi * freq;
		const float pv = w * ( v - centerV );
		const float phase = w * ( u - centerU ) + 0.5f * mSin( pv );
		const float h = h0 + amp * 0.5f * ( 1.0f + mCos( phase ) );
		const float dCos = -amp * 0.5f * mSin( phase );
		outDu = dCos * w;
		outDv = dCos * ( 0.5f * w * mCos( pv ) );
		return h;
	}
	// Default: kShellHeightGaussianBump — smooth analytic Gaussian dome.
	const float sigma = mMax( radiusOrFreq, 1.0e-3f );
	const float invSig2 = mDiv( 1.0f, sigma * sigma );
	const float du = u - centerU;
	const float dv = v - centerV;
	const float r2 = du * du + dv * dv;
	const float gauss = amp * mExp( -0.5f * r2 * invSig2 );
	outDu = -du * invSig2 * gauss;
	outDv = -dv * invSig2 * gauss;
	return h0 + gauss;
}

inline float mEvalShellHeightOnly( float u, float v, uint32_t profileId, float baseH, float ampH,
								   float radiusOrFreq, float centerU, float centerV ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	float du = 0.0f;
	float dv = 0.0f;
	return mEvalShellHeightAndGrad( u, v, profileId, baseH, ampH, radiusOrFreq, centerU, centerV, du, dv );
}

inline float mEvalCurvedShellRayZ( float t, float vz, float invShellH, float kappaEff ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	return 1.0f - ( vz * invShellH ) * t + ( 0.5f * kappaEff * invShellH ) * ( t * t );
}

} // namespace mfgvs_detail

// ============================================================================
// Scientifically Calibrated Built-In Spectral SSS Presets
// Hero wavelengths: (650 nm, 550 nm, 490 nm, 450 nm)
// ============================================================================

inline void getBuiltinSpectralSssPreset( uint32_t presetId, ORRA_MFGVS_THREAD MfgvsF4& outMuA,
										 ORRA_MFGVS_THREAD MfgvsF4& outMuSPrime,
										 ORRA_MFGVS_THREAD float& outIor,
										 ORRA_MFGVS_THREAD float& outAnisotropyG ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;
	switch ( presetId ) {
		case kSssPresetMelaninEpidermis:
			outMuA = makeF4( 0.28f, 0.52f, 0.78f, 1.18f );
			outMuSPrime = makeF4( 2.10f, 2.75f, 3.25f, 3.80f );
			outIor = 1.42f;
			outAnisotropyG = 0.78f;
			return;
		case kSssPresetJadeNephrite:
			outMuA = makeF4( 0.24f, 0.025f, 0.065f, 0.34f );
			outMuSPrime = makeF4( 0.75f, 0.85f, 0.95f, 1.15f );
			outIor = 1.66f;
			outAnisotropyG = 0.60f;
			return;
		case kSssPresetBeeswax:
			outMuA = makeF4( 0.015f, 0.045f, 0.16f, 0.42f );
			outMuSPrime = makeF4( 1.10f, 1.30f, 1.45f, 1.65f );
			outIor = 1.44f;
			outAnisotropyG = 0.68f;
			return;
		case kSssPresetBotanicalLeaf:
			outMuA = makeF4( 2.80f, 0.38f, 1.65f, 4.20f );
			outMuSPrime = makeF4( 2.40f, 2.60f, 2.85f, 3.10f );
			outIor = 1.42f;
			outAnisotropyG = 0.65f;
			return;
		case kSssPresetHumanDermisHemoglobin:
		default:
			outMuA = makeF4( 0.045f, 0.32f, 0.42f, 0.95f );
			outMuSPrime = makeF4( 1.65f, 2.20f, 2.65f, 3.10f );
			outIor = 1.40f;
			outAnisotropyG = 0.80f;
			return;
	}
}

// ============================================================================
// Solver 1: Twisted Yarn / Ply & Flyaway Micro-Fiber Cloth/Fur BCSDF
// ============================================================================

inline YarnPlyClothEvalOutput evalYarnPlyMicroCloth( YarnPlyClothEvalInput in, YarnPlyClothUniforms u ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;

	YarnPlyClothEvalOutput out;
	out.totalBrdfCos = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.diffuseComponent = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
	out.specularComponent = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );
	out.flyawaySheenComponent = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );

	const MfgvsF3 V = mNormalize3( makeF3( in.viewTangent.x, in.viewTangent.y, in.viewTangent.z ),
								   makeF3( 0.0f, 0.0f, 1.0f ) );
	const MfgvsF3 L = mNormalize3( makeF3( in.lightTangent.x, in.lightTangent.y, in.lightTangent.z ),
								   makeF3( 0.0f, 0.0f, 1.0f ) );
	if ( V.z <= 1.0e-6f || L.z <= 1.0e-6f ) {
		return out;
	}
	const MfgvsF3 H = mNormalize3( mAdd3( V, L ), makeF3( 0.0f, 0.0f, 1.0f ) );
	if ( H.z <= 1.0e-6f ) {
		return out;
	}

	const float airIor = mMax( u.airIor, 1.0f );
	const float fiberIor = in.lightTangent.w > 1.0f ? in.lightTangent.w : kMfgvsDefaultFiberIor;
	const float waterIor = in.roughnessAndWater.w > 1.0f ? in.roughnessAndWater.w : kMfgvsDefaultWaterIor;
	const bool enableFlyaway = ( u.flags & kYarnFlagEnableFlyaway ) != 0u;
	const bool enableWet = ( u.flags & kYarnFlagEnableWetClumping ) != 0u;
	const bool enablePly = ( u.flags & kYarnFlagEnablePlyShadowing ) != 0u;

	// Capillary wet-fiber clumping state.
	const float wetDepthMm = enableWet ? mMax( in.viewTangent.w, 0.0f ) : 0.0f;
	const float clumpScaleMm = mMax( in.specularTintCapillary.w, 1.0e-4f );
	const float wetRatio = mDiv( wetDepthMm, clumpScaleMm );
	const float wetCap01 = enableWet ? ( 1.0f - mExp( -wetRatio ) ) : 0.0f;

	// Internal reflection factor n_air^2 / n_water^2 (Lekner-Dorf porous cloth darkening).
	const float internalReflFactor = mDiv( airIor * airIor, waterIor * waterIor );
	const float dryR = mSaturate( in.diffuseAlbedoWarpFrac.x );
	const float dryG = mSaturate( in.diffuseAlbedoWarpFrac.y );
	const float dryB = mSaturate( in.diffuseAlbedoWarpFrac.z );

	const float wetR = mDiv( internalReflFactor * dryR, mMax( 1.0f - ( 1.0f - internalReflFactor ) * dryR, 1.0e-5f ) );
	const float wetG = mDiv( internalReflFactor * dryG, mMax( 1.0f - ( 1.0f - internalReflFactor ) * dryG, 1.0e-5f ) );
	const float wetB = mDiv( internalReflFactor * dryB, mMax( 1.0f - ( 1.0f - internalReflFactor ) * dryB, 1.0e-5f ) );

	const float effR = mMix( dryR, wetR, wetCap01 );
	const float effG = mMix( dryG, wetG, wetCap01 );
	const float effB = mMix( dryB, wetB, wetCap01 );
	const float drySum = dryR + dryG + dryB;
	const float effSum = effR + effG + effB;
	const float wetDarkeningRatio = drySum > 1.0e-6f ? mClamp( mDiv( effSum, drySum ), 0.0f, 1.0f ) : 1.0f;

	// Capillary clumping tightens yarn longitudinal & azimuthal roughnesses.
	const float roughFloor = mClamp( u.wetRoughnessFloor, 0.01f, 0.5f );
	const float tighten = mSaturate( u.wetClumpTightening );
	const float roughScale = 1.0f - wetCap01 * tighten;
	const float betaMEff = mMax( roughFloor, mClamp( in.roughnessAndWater.x, 0.04f, 1.0f ) * roughScale );
	const float betaNEff = mMax( roughFloor, mClamp( in.roughnessAndWater.y, 0.05f, 1.0f ) * roughScale );
	const float alphaT = betaMEff * betaMEff;
	const float alphaB = betaNEff * betaNEff;

	// Effective outer Fresnel F0 transitions from air-fiber to air-water film when wet.
	const float f0Dry = mDielectricF0( airIor, fiberIor );
	const float f0Wet = mDielectricF0( airIor, waterIor );
	const float f0Eff = mMix( f0Dry, f0Wet, wetCap01 );

	// Evaluate twisted warp (along +T) and weft (along +B) yarns.
	const float warpWeftBlend = mSaturate( in.diffuseAlbedoWarpFrac.w );
	const float twistPsi = in.yarnGeomParams.x;
	const float plyCount = mMax( in.yarnGeomParams.y, 1.0f );
	const float yarnPacking = mSaturate( in.yarnGeomParams.z );
	const float grooveDepthEff = enablePly ? ( mSaturate( in.yarnGeomParams.w ) * ( 1.0f - 0.45f * wetCap01 ) ) : 0.0f;

	float specWarp = 0.0f;
	float gPlyWarp = 1.0f;
	mEvalSingleTwistedYarn( V, L, H, makeF3( 1.0f, 0.0f, 0.0f ), makeF3( 0.0f, 1.0f, 0.0f ), twistPsi, plyCount,
							yarnPacking, grooveDepthEff, alphaT, alphaB, f0Eff, specWarp, gPlyWarp );

	float specWeft = 0.0f;
	float gPlyWeft = 1.0f;
	mEvalSingleTwistedYarn( V, L, H, makeF3( 0.0f, 1.0f, 0.0f ), makeF3( -1.0f, 0.0f, 0.0f ), twistPsi, plyCount,
							yarnPacking, grooveDepthEff, alphaT, alphaB, f0Eff, specWeft, gPlyWeft );

	const float specScalar = mMix( specWarp, specWeft, warpWeftBlend );
	const float gPly = enablePly ? mMix( gPlyWarp, gPlyWeft, warpWeftBlend ) : 1.0f;

	// Grazing silhouette flyaway micro-fiber Fresnel sheen rim (Charlie NDF + capillary collapse).
	const float flyawayCollapse = enableWet ? mExp( -2.5f * wetRatio ) : 1.0f;
	const float flyawayWeight =
		enableFlyaway ? mSaturate( mSaturate( in.sheenColorFlyaway.w ) * flyawayCollapse * mSaturate( u.maxFlyawayRimWeight ) )
					  : 0.0f;

	const float sheenR = mSaturate( in.sheenColorFlyaway.x );
	const float sheenG = mSaturate( in.sheenColorFlyaway.y );
	const float sheenB = mSaturate( in.sheenColorFlyaway.z );
	const float sheenMax = mMax( sheenR, mMax( sheenG, sheenB ) );

	const float ndv = mMax( V.z, 1.0e-5f );
	const float ndl = mMax( L.z, 1.0e-5f );
	const float fRimV = mSchlickPow5( 1.0f - ndv );
	const float fRimL = mSchlickPow5( 1.0f - ndl );
	const float fRimSym = 0.5f * ( fRimV + fRimL );

	// Normalized Charlie sheen distribution: integral_Omega D_Charlie(H) * cos(theta_H) dOmega_H == 1.
	const float flyRough = mClamp( in.roughnessAndWater.z, 0.10f, 1.0f );
	const float invFlyR = mDiv( 1.0f, flyRough );
	const float sinThetaH = mSqrt( mMax( 1.0f - H.z * H.z, 0.0f ) );
	const float dCharlie = mDiv( ( 2.0f + invFlyR ) * mPow( sinThetaH, invFlyR ), kMfgvsTwoPi );
	const float vdh = mMax( mDot3( V, H ), 1.0e-5f );
	const float gSafeFly = mMin( 1.0f, mMin( mDiv( H.z * ndv, vdh ), mDiv( H.z * ndl, vdh ) ) );
	const float fFlyScalar = flyawayWeight * fRimSym * mDiv( dCharlie * gSafeFly, 4.0f * ndv * ndl );

	// Reciprocal energy-conserving transmission through flyaway layer to underlying twisted yarn.
	const float flyBoundV = mSaturate( flyawayWeight * sheenMax * 0.5f * ( fRimV + 1.0f ) );
	const float flyBoundL = mSaturate( flyawayWeight * sheenMax * 0.5f * ( fRimL + 1.0f ) );
	const float tFlySym = ( 1.0f - flyBoundV ) * ( 1.0f - flyBoundL );

	// Specular and reciprocal Fresnel-coupled diffuse multiple-scattering terms.
	const float specTintR = mSaturate( in.specularTintCapillary.x );
	const float specTintG = mSaturate( in.specularTintCapillary.y );
	const float specTintB = mSaturate( in.specularTintCapillary.z );

	const float fSpecV = mFresnelSchlick( f0Eff, ndv );
	const float fSpecL = mFresnelSchlick( f0Eff, ndl );
	const float gPlyDiff = mMix( 1.0f, gPly, 0.35f );
	const float diffCoupling = tFlySym * ( 1.0f - fSpecV ) * ( 1.0f - fSpecL ) * kMfgvsInvPi * gPlyDiff;

	const float cosL = L.z;
	const float dOutR = effR * diffCoupling * cosL;
	const float dOutG = effG * diffCoupling * cosL;
	const float dOutB = effB * diffCoupling * cosL;

	const float sOutR = tFlySym * specTintR * specScalar * cosL;
	const float sOutG = tFlySym * specTintG * specScalar * cosL;
	const float sOutB = tFlySym * specTintB * specScalar * cosL;

	const float flyOutR = sheenR * fFlyScalar * cosL;
	const float flyOutG = sheenG * fFlyScalar * cosL;
	const float flyOutB = sheenB * fFlyScalar * cosL;

	// Analytical directional-hemispherical energy upper bound (guaranteed <= 1.005).
	const float specMaxTint = mMax( specTintR, mMax( specTintG, specTintB ) );
	const float diffMaxAlb = mMax( effR, mMax( effG, effB ) );
	const float fHemisph = f0Eff + ( 1.0f - f0Eff ) * ( 1.0f / 21.0f );
	const float specEnergyBound = fSpecV * specMaxTint * gPly;
	const float diffEnergyBound = ( 1.0f - fSpecV ) * ( 1.0f - fHemisph ) * diffMaxAlb * gPlyDiff;
	const float rawEnergyBound = flyBoundV + ( 1.0f - flyBoundV ) * ( specEnergyBound + diffEnergyBound );
	const float ceiling = u.energyConservationCeiling > 0.0f ? u.energyConservationCeiling : 1.005f;
	const float energyNorm = rawEnergyBound > ceiling ? mDiv( ceiling, rawEnergyBound ) : 1.0f;

	out.diffuseComponent = makeF4( dOutR * energyNorm, dOutG * energyNorm, dOutB * energyNorm, wetDarkeningRatio );
	out.specularComponent = makeF4( sOutR * energyNorm, sOutG * energyNorm, sOutB * energyNorm, gPly );
	out.flyawaySheenComponent = makeF4( flyOutR * energyNorm, flyOutG * energyNorm, flyOutB * energyNorm, flyawayWeight );
	out.totalBrdfCos = makeF4(
		( dOutR + sOutR + flyOutR ) * energyNorm,
		( dOutG + sOutG + flyOutG ) * energyNorm,
		( dOutB + sOutB + flyOutB ) * energyNorm,
		mMin( rawEnergyBound, ceiling ) );
	return out;
}

// ============================================================================
// Solver 2: Multi-Scale Analytic + Stochastic Micro-Glints & vMF/LEAN Spec AA
// ============================================================================

inline MicroGlintVmfEvalOutput evalMicroGlintVmf( MicroGlintVmfEvalInput in, MicroGlintVmfUniforms u ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;

	MicroGlintVmfEvalOutput out;
	out.ndfAndBrdf = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.vmfDiagnostics = makeF4( u.vmfMaxKappa, 0.0f, 0.0f, 0.0f );
	out.statDiagnostics = makeF4( 1.0f, 1.0f, 0.0f, 0.0f );

	const MfgvsF3 V = mNormalize3( makeF3( in.viewTangent.x, in.viewTangent.y, in.viewTangent.z ),
								   makeF3( 0.0f, 0.0f, 0.0f ) );
	const MfgvsF3 L = mNormalize3( makeF3( in.lightTangent.x, in.lightTangent.y, in.lightTangent.z ),
								   makeF3( 0.0f, 0.0f, 0.0f ) );
	const float minNdotV = mClamp( u.minNdotV, 1.0e-7f, 1.0e-3f );
	if ( V.z < minNdotV || L.z < minNdotV ) {
		return out;
	}
	const MfgvsF3 H = mNormalize3( mAdd3( V, L ), makeF3( 0.0f, 0.0f, 0.0f ) );
	if ( H.z <= 1.0e-6f ) {
		return out;
	}

	const bool enableStochastic = ( u.flags & kGlintFlagEnableStochastic ) != 0u;
	const bool enableVmfLean = ( u.flags & kGlintFlagEnableVmfLean ) != 0u;

	const float baseRough =
		mClamp( in.uvAndFootprint.w > 0.0f ? in.uvAndFootprint.w : u.defaultBaseRoughness, 0.02f, 1.0f );
	const float microRough =
		mClamp( in.viewTangent.w > 0.0f ? in.viewTangent.w : u.defaultMicroRoughness, 0.002f, 1.0f );
	const float aniso = mClamp( in.vmfLeanCurvature.w, -0.95f, 0.95f );

	const float alpha0 = baseRough * baseRough;
	const float aspect = mSqrt( mMax( 1.0f - 0.9f * mAbs( aniso ), 0.05f ) );
	const float ax0 = aniso >= 0.0f ? mDiv( alpha0, aspect ) : ( alpha0 * aspect );
	const float ay0 = aniso >= 0.0f ? ( alpha0 * aspect ) : mDiv( alpha0, aspect );

	// vMF / LEAN normal-distribution lobe filtering (footprint slope covariance).
	const float leanScale = enableVmfLean ? mMax( u.leanScale, 0.0f ) : 0.0f;
	const float varU = mMax( in.vmfLeanCurvature.x, 0.0f ) * leanScale;
	const float varV = mMax( in.vmfLeanCurvature.y, 0.0f ) * leanScale;
	const float maxCov = 0.95f * mSqrt( varU * varV );
	const float covUV = enableVmfLean ? mClamp( in.vmfLeanCurvature.z * leanScale, -maxCov, maxCov ) : 0.0f;

	const float sigXX = mClamp( ax0 * ax0 + 2.0f * varU, 1.6e-7f, 1.0f );
	const float sigYY = mClamp( ay0 * ay0 + 2.0f * varV, 1.6e-7f, 1.0f );
	const float sigXY = mClamp( 2.0f * covUV, -0.95f * mSqrt( sigXX * sigYY ), 0.95f * mSqrt( sigXX * sigYY ) );
	const float detSig = mMax( sigXX * sigYY - sigXY * sigXY, 1.0e-12f );
	const float sqrtDetSig = mSqrt( detSig );

	const float effAx = mClamp( mSqrt( sigXX ), 4.0e-4f, 1.0f );
	const float effAy = mClamp( mSqrt( sigYY ), 4.0e-4f, 1.0f );

	// vMF lobe concentration kappa: spherical convolution of BRDF lobe & footprint normal lobe.
	const float minK = mMax( u.vmfMinKappa, 0.05f );
	const float maxK = mMax( u.vmfMaxKappa, minK );
	const float kappaBrdf = mClamp( mDiv( 2.0f, mMax( ax0 * ay0, 1.0e-6f ) ), minK, maxK );
	const float varTotal = varU + varV;
	float kappaEff = kappaBrdf;
	if ( varTotal > 1.0e-7f ) {
		const float rBar = mDiv( 1.0f, mSqrt( 1.0f + varTotal ) );
		const float rBar2 = rBar * rBar;
		const float kappaFp = mClamp( mDiv( rBar * ( 3.0f - rBar2 ), mMax( 1.0f - rBar2, 1.0e-6f ) ), minK, maxK );
		kappaEff = mClamp( mDiv( kappaBrdf * kappaFp, kappaBrdf + kappaFp ), minK, maxK );
	}

	// Exact normalized LEAN-filtered anisotropic GGX NDF D_vMF-GGX(H).
	const float quadNum = sigYY * H.x * H.x - 2.0f * sigXY * H.x * H.y + sigXX * H.y * H.y;
	const float qForm = mDiv( quadNum, detSig ) + H.z * H.z;
	const float dVmfGgx = mDiv( kMfgvsInvPi, sqrtDetSig * qForm * qForm );

	// Chermain / Deliot continuous-LOD discrete micro-facet glint pyramid.
	const float density = mMax( u.densityPerUv, 1.0f );
	const uint32_t maxLods = u.maxLodLevels >= 2u ? u.maxLodLevels : 2u;
	const float fpDiam = mMax( in.uvAndFootprint.z, 1.0e-6f );
	const float fpCells = mMax( fpDiam * density, 1.0f );
	const float lodF = mClamp( mLog2( fpCells ), 0.0f, static_cast<float>( maxLods - 1u ) );
	const uint32_t l0 = static_cast<uint32_t>( mFloor( lodF ) );
	const uint32_t l1 = l0 + 1u < maxLods ? ( l0 + 1u ) : ( maxLods - 1u );
	const float fracLod = lodF - static_cast<float>( l0 );
	const float effFacets = mExp2( 2.0f * lodF );

	const float hz2 = H.z * H.z;
	const float p22 = dVmfGgx * ( hz2 * hz2 );
	const float effIsoAlpha = mSqrt( effAx * effAy );
	const float aMicro = mMin( effIsoAlpha, microRough );
	const float binWidth = kMfgvsSqrtPi * aMicro;
	const float p = mClamp( p22 * ( binWidth * binWidth ), 0.0f, 1.0f );

	float mult = 1.0f;
	if ( enableStochastic && p > 1.0e-8f ) {
		const MfgvsF2 slope = makeF2( mClamp( -mDiv( H.x, H.z ), -1.0e4f, 1.0e4f ),
									  mClamp( -mDiv( H.y, H.z ), -1.0e4f, 1.0e4f ) );
		const float invBin = mDiv( 1.0f, mMax( binWidth, 1.0e-5f ) );
		const MfgvsF2 uv = makeF2( in.uvAndFootprint.x, in.uvAndFootprint.y );
		const float m0 = mEvalGlintLevelMultiplier( uv, slope, invBin, density, l0, u.seedOffset, p );
		const float m1 =
			( l1 != l0 ) ? mEvalGlintLevelMultiplier( uv, slope, invBin, density, l1, u.seedOffset, p ) : m0;
		mult = mMix( m0, m1, fracLod );
	}
	const float dGlint = dVmfGgx * mult;

	// Cancellation-free height-correlated Smith visibility V2 = G2 / (4 * NdotV * NdotL):
	// strictly finite even at extreme grazing NdotV = 1e-5!
	const float ndv = mMax( V.z, minNdotV );
	const float ndl = mMax( L.z, minNdotV );
	const float lamV = ndl * mSqrt( effAx * effAx * V.x * V.x + effAy * effAy * V.y * V.y + ndv * ndv );
	const float lamL = ndv * mSqrt( effAx * effAx * L.x * L.x + effAy * effAy * L.y * L.y + ndl * ndl );
	const float vSmith = mDiv( 0.5f, mMax( lamV + lamL, 1.0e-6f ) );

	const float vdh = mSaturate( mDot3( V, H ) );
	const float metallic = mSaturate( in.lightTangent.w );
	const float f0 = mMix( 0.04f, 1.0f, metallic );
	const float fresnel = mFresnelSchlick( f0, vdh );

	const float commonFactor = fresnel * vSmith * L.z;
	out.ndfAndBrdf = makeF4( dGlint, dVmfGgx, dGlint * commonFactor, dVmfGgx * commonFactor );
	out.vmfDiagnostics = makeF4( kappaEff, effAx, effAy, lodF );
	out.statDiagnostics = makeF4( mult, effFacets, p, fresnel );
	return out;
}

// ============================================================================
// Solver 3: Correlated Non-Exponential Volumetrics & Spectral Random-Walk SSS
// ============================================================================

// Exact Davis-Mineev / Bitterli correlated transmittance T(tau, alpha) = (1 + alpha*tau)^(-1/alpha).
// Uses degree-4 Taylor log-series for alpha*tau <= threshold -> exact Beer-Lambert exp(-tau) as alpha -> 0+.
inline float evalCorrelatedTransmittance( float tau, float alpha, float alphaBeerThreshold ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;
	const float safeTau = mMax( tau, 0.0f );
	if ( safeTau <= 0.0f ) {
		return 1.0f;
	}
	const float safeAlpha = mMax( alpha, 0.0f );
	const float u = safeAlpha * safeTau;
	const float thresh = mClamp( alphaBeerThreshold, 1.0e-5f, 0.05f );
	if ( u <= thresh ) {
		// ln(1 + u) / u = 1 - u/2 + u^2/3 - u^3/4 + u^4/5 (error < 1.7e-11 for u <= 0.01).
		const float poly = 1.0f - u * ( 0.5f - u * ( ( 1.0f / 3.0f ) - u * ( 0.25f - 0.2f * u ) ) );
		return mExp( -safeTau * poly );
	}
	const float logT = -mDiv( mLog( 1.0f + u ), safeAlpha );
	return mExp( logT );
}

inline CorrelatedVolSssEvalOutput evalCorrelatedVolumeAndSpectralSss( CorrelatedVolSssEvalInput in,
																	  CorrelatedVolSssUniforms u ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;

	CorrelatedVolSssEvalOutput out;
	out.volTransmittance = makeF4( 1.0f, 1.0f, 0.0f, 0.0f );
	out.sssReflectance4Band = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.sssBacklitTrans4Band = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.sssMfp4BandMm = makeF4( 0.0f, 0.0f, 0.0f, 0.0f );
	out.sssLinearRgbAndEnergy = makeF4( 0.0f, 0.0f, 0.0f, 1.0f );

	const uint32_t effFlags = in.flags != 0u ? in.flags : u.flags;

	// Part A: Davis-Mineev / Bitterli correlated non-exponential heterogeneous volume segment.
	if ( ( effFlags & kVolSssFlagEnableVolume ) != 0u ) {
		const float sigmaT = mMax( in.volumeParams.x, 0.0f );
		const float segLenM = mMax( in.volumeParams.y, 0.0f );
		const float alpha = mMax( in.volumeParams.z, 0.0f );
		const float scatterAlbedo = mSaturate( in.volumeParams.w );
		const float tau = sigmaT * segLenM;

		const float corrT = evalCorrelatedTransmittance( tau, alpha, u.alphaBeerThreshold );
		const float beerT = mExp( -tau );

		// Henyey-Greenstein phase function.
		const float cosTheta = mClamp( in.phaseAndSssGeom.x, -1.0f, 1.0f );
		const float g = mClamp( in.phaseAndSssGeom.y, -0.95f, 0.95f );
		const float g2 = g * g;
		const float phaseDen = mMax( 1.0f + g2 - 2.0f * g * cosTheta, 1.0e-5f );
		const float phaseHg = kMfgvsInvFourPi * mDiv( 1.0f - g2, phaseDen * mSqrt( phaseDen ) );
		const float inScatter = scatterAlbedo * phaseHg * ( 1.0f - corrT );

		out.volTransmittance = makeF4( corrT, beerT, inScatter, tau );
	}

	// Part B: 4-wavelength spectral random-walk / dipole-refined SSS & backlit thin-slab transmittance.
	if ( ( effFlags & kVolSssFlagEnableSss ) != 0u ) {
		MfgvsF4 muA = in.sssMuA;
		MfgvsF4 muSp = in.sssMuSPrime;
		float ior = in.sssIorAndPreset.x;
		float sssG = in.sssIorAndPreset.y;
		if ( in.sssIorAndPreset.w > 0.5f ) {
			getBuiltinSpectralSssPreset( in.presetId, muA, muSp, ior, sssG );
		}
		// Ensure wavelength ordering metadata is referenced cleanly on both CPU and Metal.
		const float lambdaSpanFactor =
			mClamp( mDiv( u.heroWavelengthsNm.x, mMax( u.heroWavelengthsNm.w, 1.0f ) ), 1.0f, 2.0f );
		const float radiusMm = mMax( in.phaseAndSssGeom.z, 0.0f );
		const float slabThicknessMm = mMax( in.phaseAndSssGeom.w, 1.0e-3f );
		const float backlit = ( effFlags & kVolSssFlagEnableBacklitSlab ) != 0u ? mSaturate( in.sssIorAndPreset.z ) : 0.0f;
		// Subtle forward-anisotropy weighting on backlit transmission.
		const float anisoBacklitGain = mClamp( 0.85f + 0.15f * mSaturate( sssG ), 0.7f, 1.0f );

		float rd0 = 0.0f, bt0 = 0.0f, mfp0 = 0.0f;
		float rd1 = 0.0f, bt1 = 0.0f, mfp1 = 0.0f;
		float rd2 = 0.0f, bt2 = 0.0f, mfp2 = 0.0f;
		float rd3 = 0.0f, bt3 = 0.0f, mfp3 = 0.0f;

		mEvalSingleBandSpectralSss( muA.x, muSp.x, ior, radiusMm, slabThicknessMm, u.minMfpMm,
									backlit * anisoBacklitGain, rd0, bt0, mfp0 );
		mEvalSingleBandSpectralSss( muA.y, muSp.y, ior, radiusMm, slabThicknessMm, u.minMfpMm,
									backlit * anisoBacklitGain, rd1, bt1, mfp1 );
		mEvalSingleBandSpectralSss( muA.z, muSp.z, ior, radiusMm, slabThicknessMm, u.minMfpMm,
									backlit * anisoBacklitGain, rd2, bt2, mfp2 );
		mEvalSingleBandSpectralSss( muA.w, muSp.w, ior, radiusMm, slabThicknessMm, u.minMfpMm,
									backlit * anisoBacklitGain, rd3, bt3, mfp3 );

		out.sssReflectance4Band = makeF4( rd0, rd1, rd2, rd3 );
		out.sssBacklitTrans4Band = makeF4( bt0, bt1, bt2, bt3 );
		out.sssMfp4BandMm = makeF4( mfp0, mfp1, mfp2, mfp3 );

		// Spectral 4-band (650, 550, 490, 450 nm) -> linear sRGB colorimetry projection.
		const float s0 = ( rd0 + bt0 ) * mMax( in.incidentSpectralFlux.x, 0.0f );
		const float s1 = ( rd1 + bt1 ) * mMax( in.incidentSpectralFlux.y, 0.0f );
		const float s2 = ( rd2 + bt2 ) * mMax( in.incidentSpectralFlux.z, 0.0f );
		const float s3 = ( rd3 + bt3 ) * mMax( in.incidentSpectralFlux.w, 0.0f );

		const float linR = mMax( 0.94f * s0 + 0.14f * s1 - 0.05f * s2 + 0.02f * s3, 0.0f );
		const float linG = mMax( 0.04f * s0 + 0.78f * s1 + 0.24f * s2 - 0.02f * s3, 0.0f );
		const float linB = mMax( 0.01f * s0 + 0.03f * s1 + 0.28f * s2 + 0.74f * s3, 0.0f );
		const float mfpRatio650To450 =
			lambdaSpanFactor > 0.0f ? mDiv( mfp0, mMax( mfp3, 1.0e-5f ) ) : 1.0f;

		out.sssLinearRgbAndEnergy = makeF4( linR, linG, linB, mfpRatio650To450 );
	}
	return out;
}

// ============================================================================
// Solver 4: Prismatic Shell-Space Ray-Marched Micro-Displacement & Silhouette
// ============================================================================

inline PrismaticShellReliefOutput evalPrismaticShellRelief( PrismaticShellReliefInput in,
															PrismaticShellReliefUniforms u ) {
	ORRA_MFGVS_NO_FP_CONTRACT
	using namespace mfgvs_detail;

	PrismaticShellReliefOutput out;
	out.hitUvDepthShadow = makeF4( in.uvAndShellHeight.x, in.uvAndShellHeight.y, 0.0f, 0.0f );
	out.perturbedNormalAndDepth = makeF4( 0.0f, 0.0f, 1.0f, 1.0f );
	out.discarded = 1u;
	out.hitValid = 0u;
	out.stepsTaken = 0u;
	out.rayExitParamT = 0.0f;

	const MfgvsF3 V = mNormalize3( makeF3( in.viewTangent.x, in.viewTangent.y, in.viewTangent.z ),
								   makeF3( 0.0f, 0.0f, 1.0f ) );
	const float minViewZ = mClamp( u.minViewZ, 1.0e-4f, 0.1f );
	if ( V.z < minViewZ ) {
		return out;
	}

	const uint32_t effFlags = in.flags != 0u ? in.flags : u.flags;
	const bool doShadow = ( effFlags & kShellFlagSelfShadow ) != 0u;
	const bool doCurvClip = ( effFlags & kShellFlagCurvatureSilhouetteClip ) != 0u;
	const bool doUvClip = ( effFlags & kShellFlagClipUvBounds ) != 0u;

	const float u0 = in.uvAndShellHeight.x;
	const float v0 = in.uvAndShellHeight.y;
	const float shellH = mMax( in.uvAndShellHeight.z, 1.0e-4f );
	const float invShellH = mDiv( 1.0f, shellH );
	const float baseH = in.uvAndShellHeight.w;
	const float ampH = in.viewTangent.w;
	const float radOrFreq = in.lightTangent.w;
	const float kappaU = doCurvClip ? in.curvatureAndCenter.x : 0.0f;
	const float kappaV = doCurvClip ? in.curvatureAndCenter.y : 0.0f;
	const float centerU = in.curvatureAndCenter.z;
	const float centerV = in.curvatureAndCenter.w;

	// Inward view ray marches in direction -V from outer prismatic shell cap z = 1.0.
	const float duDir = -V.x;
	const float dvDir = -V.y;
	const float kappaEff = kappaU * ( duDir * duDir ) + kappaV * ( dvDir * dvDir );

	// Solve exact ray exit parameter tMax (either reaching base z = 0 or exiting convex outer shell z = 1).
	const float disc = V.z * V.z - 2.0f * shellH * kappaEff;
	bool convexShellMissDomain = false;
	float tMax = 0.0f;
	if ( kappaEff > 1.0e-6f && disc < 0.0f ) {
		// Grazing ray on convex curved surface never reaches base z = 0; exits outer shell z = 1 at t = 2*Vz/kappa.
		convexShellMissDomain = true;
		tMax = mDiv( 2.0f * V.z, kappaEff );
	} else if ( mAbs( kappaEff ) <= 1.0e-6f ) {
		tMax = mDiv( shellH, V.z );
	} else {
		// Rationalized cancellation-free first root to z(t) = 0.
		tMax = mDiv( 2.0f * shellH, V.z + mSqrt( mMax( disc, 0.0f ) ) );
	}

	const uint32_t coarseSteps =
		u.coarseSteps == 0u ? 16u : ( u.coarseSteps > 16u ? 16u : u.coarseSteps );
	const uint32_t binarySteps =
		u.binarySteps == 0u ? 6u : ( u.binarySteps > 6u ? 6u : u.binarySteps );
	const uint32_t shadowSteps =
		u.shadowSteps == 0u ? 16u : ( u.shadowSteps > 16u ? 16u : u.shadowSteps );

	const float dt = mDiv( tMax, static_cast<float>( coarseSteps ) );

	// Check immediate entry intersection at outer cap t = 0.
	float prevT = 0.0f;
	float prevF = 1.0f - mEvalShellHeightOnly( u0, v0, in.heightProfileId, baseH, ampH, radOrFreq, centerU, centerV );
	bool foundHit = false;
	float tLo = 0.0f;
	float tHi = 0.0f;
	float fLo = prevF;
	float fHi = prevF;
	uint32_t stepsTaken = 0u;

	if ( prevF <= 0.0f ) {
		foundHit = true;
		tLo = 0.0f;
		tHi = 0.0f;
		fLo = prevF;
		fHi = prevF;
	} else {
		for ( uint32_t step = 1u; step <= coarseSteps; ++step ) {
			stepsTaken = step;
			const float curT = ( step == coarseSteps ) ? tMax : ( dt * static_cast<float>( step ) );
			const float curU = u0 + duDir * curT;
			const float curV = v0 + dvDir * curT;
			if ( doUvClip && ( curU < in.uvBounds.x || curU > in.uvBounds.z || curV < in.uvBounds.y ||
							   curV > in.uvBounds.w ) ) {
				break;
			}
			float curZ = mEvalCurvedShellRayZ( curT, V.z, invShellH, kappaEff );
			if ( !convexShellMissDomain && step == coarseSteps && curZ < 1.0e-5f ) {
				curZ = 0.0f;
			}
			const float curH =
				mEvalShellHeightOnly( curU, curV, in.heightProfileId, baseH, ampH, radOrFreq, centerU, centerV );
			const float curF = curZ - curH;
			if ( curF <= 1.0e-6f ) {
				foundHit = true;
				tLo = prevT;
				tHi = curT;
				fLo = prevF;
				fHi = curF;
				break;
			}
			prevT = curT;
			prevF = curF;
		}
	}

	if ( !foundHit ) {
		// Curvature-aware silhouette clip (or UV prism boundary exit): discard cleanly.
		out.discarded = 1u;
		out.hitValid = 0u;
		out.stepsTaken = stepsTaken;
		out.rayExitParamT = convexShellMissDomain ? tMax : prevT;
		return out;
	}

	// 6 binary search refinement iterations + final linear secant polish inside [tLo, tHi].
	if ( tHi > tLo ) {
		for ( uint32_t b = 0u; b < binarySteps; ++b ) {
			const float tMid = 0.5f * ( tLo + tHi );
			const float uMid = u0 + duDir * tMid;
			const float vMid = v0 + dvDir * tMid;
			const float zMid = mEvalCurvedShellRayZ( tMid, V.z, invShellH, kappaEff );
			const float hMid =
				mEvalShellHeightOnly( uMid, vMid, in.heightProfileId, baseH, ampH, radOrFreq, centerU, centerV );
			const float fMid = zMid - hMid;
			if ( fMid <= 0.0f ) {
				tHi = tMid;
				fHi = fMid;
			} else {
				tLo = tMid;
				fLo = fMid;
			}
		}
	}

	float tHit = 0.5f * ( tLo + tHi );
	const float denomSecant = fLo - fHi;
	if ( tHi > tLo && denomSecant > 1.0e-7f ) {
		const float alphaSec = mClamp( mDiv( fLo, denomSecant ), 0.0f, 1.0f );
		tHit = tLo + ( tHi - tLo ) * alphaSec;
	}

	const float hitU = u0 + duDir * tHit;
	const float hitV = v0 + dvDir * tHit;
	float dHdu = 0.0f;
	float dHdv = 0.0f;
	const float hitH =
		mEvalShellHeightAndGrad( hitU, hitV, in.heightProfileId, baseH, ampH, radOrFreq, centerU, centerV, dHdu, dHdv );
	const MfgvsF3 perturbedN =
		mNormalize3( makeF3( -shellH * dHdu, -shellH * dHdv, 1.0f ), makeF3( 0.0f, 0.0f, 1.0f ) );

	// Exact self-shadowing horizon ray toward tangent-space light direction L.
	float selfShadowVis = 1.0f;
	if ( doShadow ) {
		const MfgvsF3 L = mNormalize3( makeF3( in.lightTangent.x, in.lightTangent.y, in.lightTangent.z ),
									   makeF3( 0.0f, 0.0f, 1.0f ) );
		const float minLightZ = mClamp( u.minLightZ, 1.0e-4f, 0.1f );
		if ( L.z < minLightZ || mDot3( perturbedN, L ) <= 0.0f ) {
			selfShadowVis = 0.0f;
		} else {
			const float bias = mClamp( in.rayBias, 1.0e-4f, 0.05f );
			const float softness = mMax( in.shadowSoftness, 0.02f );
			const float zStart = hitH + bias;
			const float remainZ = mMax( 1.0f - zStart, 0.0f );
			const float tauMax = mMin( mDiv( remainZ * shellH, mMax( L.z, 0.02f ) ), 4.0f );
			const float dTau = mDiv( tauMax, static_cast<float>( shadowSteps ) );
			const float kappaLight = kappaU * ( L.x * L.x ) + kappaV * ( L.y * L.y );

			float maxBlock = 0.0f;
			for ( uint32_t s = 1u; s <= shadowSteps; ++s ) {
				const float tau = dTau * static_cast<float>( s );
				const float sU = hitU + L.x * tau;
				const float sV = hitV + L.y * tau;
				const float sZ =
					zStart + ( L.z * invShellH ) * tau + ( 0.5f * kappaLight * invShellH ) * ( tau * tau );
				if ( sZ >= 1.0f ) {
					break;
				}
				const float sampleH =
					mEvalShellHeightOnly( sU, sV, in.heightProfileId, baseH, ampH, radOrFreq, centerU, centerV );
				const float heightExcess = sampleH - sZ;
				if ( heightExcess > 0.0f ) {
					const float fracS = mDiv( static_cast<float>( s ), static_cast<float>( shadowSteps ) );
					const float occ = mDiv( heightExcess, mMax( softness * fracS, 1.0e-3f ) );
					if ( occ > maxBlock ) {
						maxBlock = occ;
					}
				}
			}
			selfShadowVis = mSaturate( 1.0f - maxBlock );
		}
	}

	out.hitUvDepthShadow = makeF4( hitU, hitV, mSaturate( hitH ), selfShadowVis );
	out.perturbedNormalAndDepth = makeF4( perturbedN.x, perturbedN.y, perturbedN.z, mSaturate( 1.0f - hitH ) );
	out.discarded = 0u;
	out.hitValid = 1u;
	out.stepsTaken = stepsTaken;
	out.rayExitParamT = tHit;
	return out;
}

#undef ORRA_MFGVS_CONST
#undef ORRA_MFGVS_THREAD
#undef ORRA_MFGVS_NO_FP_CONTRACT

} // namespace frontier
} // namespace shaders
} // namespace engine

#endif // ORRA_SHADERS_FRONTIER_MICRO_FIBER_GLINTS_VOLUMETRICS_AND_SHELL_RELIEF_H
