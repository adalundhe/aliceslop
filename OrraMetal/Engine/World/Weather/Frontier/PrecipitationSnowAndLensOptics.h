#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_H
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_H

// ============================================================================
// OrraMetal Frontier Weather Engine — Lane 2:
// Precipitation Microphysics, Deformable Snow / Glaze Ice / Melt Hydrology,
// Camera-Lens Raindrops & Frost, and Physical Atmospheric Optics
//
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Physics Kernels:
//   - Coordinate convention: Z-up metres, SI units throughout.
//   - Exact GPU POD sizes enforced via static_assert on both C++20 and Metal 3.1:
//       PrecipParticleGpu          :  48 B (alignas(16))
//       SnowSurfaceCellGpu         :  32 B (alignas(16))
//       SnowDeformStampGpu         :  32 B (alignas(16))
//       LensDropletGpu             :  32 B (alignas(16))
//       AtmosphericOpticsUniforms  : 128 B (alignas(16))
//       PrecipStepUniforms         : 160 B (alignas(16))
//       PrecipPhysicsParamsGpu     :  96 B (alignas(16))
//       AtmosphericOpticsQueryGpu  :  16 B (alignas(16))
//       AtmosphericOpticsSampleGpu :  32 B (alignas(16))
//   - 100% engine-generic; zero game-specific paths or symbols.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PSL_CONST static constant constexpr
#define ORRA_PSL_INIT( x )
#define ORRA_PSL_THREAD thread
#define ORRA_PSL_DEV const device
#define ORRA_PSL_MUT_DEV device
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_PSL_CONST inline constexpr
#define ORRA_PSL_INIT( x ) = x
#define ORRA_PSL_THREAD
#define ORRA_PSL_DEV const
#define ORRA_PSL_MUT_DEV
#endif

#if defined( __METAL_VERSION__ ) || defined( __clang__ )
#define ORRA_PSL_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_PSL_NO_FP_CONTRACT
#endif

namespace engine {
namespace world {
namespace weather {

#ifdef __METAL_VERSION__
using PslF2 = float2;
using PslF3 = float3;
using PslF4 = float4;
#else
using PslF2 = simd_float2;
using PslF3 = simd_float3;
using PslF4 = simd_float4;
#endif

// Immutable mathematical and physical constants (SI units).
ORRA_PSL_CONST float kPslPi = 3.14159265358979323846f;
ORRA_PSL_CONST float kPslTwoPi = 6.28318530717958647692f;
ORRA_PSL_CONST float kPslHalfPi = 1.57079632679489661923f;
ORRA_PSL_CONST float kPslDegToRad = 0.01745329251994329577f;
ORRA_PSL_CONST float kPslRadToDeg = 57.2957795130823208768f;
ORRA_PSL_CONST float kPslGravityMps2 = 9.80665f;
ORRA_PSL_CONST float kPslZeroCelsiusK = 273.15f;
ORRA_PSL_CONST float kPslStdAtmPa = 101325.0f;
ORRA_PSL_CONST float kPslDryAirGasConstant = 287.058f;
ORRA_PSL_CONST float kPslWaterDensityKgM3 = 1000.0f;
ORRA_PSL_CONST float kPslIceDensityKgM3 = 917.0f;
ORRA_PSL_CONST float kPslWaterSurfaceTensionNpm = 0.0728f;
ORRA_PSL_CONST float kPslSecondsPerDay = 86400.0f;
ORRA_PSL_CONST float kPslSecondsPerHour = 3600.0f;
ORRA_PSL_CONST float kPslMarshallPalmerN0 = 8000.0f; // m^-3 mm^-1 (Marshall & Palmer 1948)
ORRA_PSL_CONST float kPslLambdaMinNm = 380.0f;
ORRA_PSL_CONST float kPslLambdaMaxNm = 780.0f;
ORRA_PSL_CONST float kPslCieIntX = 106.713669f;
ORRA_PSL_CONST float kPslCieIntY = 106.943789f;
ORRA_PSL_CONST float kPslCieIntZ = 106.806304f;

// ----------------------------------------------------------------------------
// Enumerations & Bit Flags
// ----------------------------------------------------------------------------

enum PrecipKind : uint32_t {
	kPrecipRain = 0u,
	kPrecipDrizzle = 1u,
	kPrecipSnowDendrite = 2u,
	kPrecipSnowPlate = 3u,
	kPrecipSnowColumn = 4u,
	kPrecipHail = 5u,
	kPrecipSleet = 6u,
	kPrecipFreezingRain = 7u,
	kPrecipVolcanicAsh = 8u,
	kPrecipSand = 9u,
	kPrecipPollen = 10u,
	kPrecipKindCount = 11u,
};

enum PrecipParticleFlags : uint32_t {
	kPrecipFlagNone = 0u,
	kPrecipFlagActive = 1u << 0u,
	kPrecipFlagImpacted = 1u << 1u,
	kPrecipFlagBounced = 1u << 2u,
	kPrecipFlagSheltered = 1u << 3u,
	kPrecipFlagSupercooled = 1u << 4u,
};

enum SnowDeformStampFlags : uint32_t {
	kSnowStampNone = 0u,
	kSnowStampFootprint = 1u << 0u,
	kSnowStampTire = 1u << 1u,
	kSnowStampHoof = 1u << 2u,
	kSnowStampRagdoll = 1u << 3u,
	kSnowStampBlastCrater = 1u << 4u,
	kSnowStampThermalMelt = 1u << 5u,
};

enum PrecipStepFlags : uint32_t {
	kPrecipStepFlagNone = 0u,
	kPrecipStepFlagPrecipitation = 1u << 0u,
	kPrecipStepFlagDeformableSnow = 1u << 1u,
	kPrecipStepFlagLensDroplets = 1u << 2u,
	kPrecipStepFlagAutoRespawn = 1u << 3u,
	kPrecipStepFlagWindDrift = 1u << 4u,
	kPrecipStepFlagMeltHydrology = 1u << 5u,
	kPrecipStepFlagGlazeIce = 1u << 6u,
	kPrecipStepFlagAll = 0x7Fu,
};

enum AtmosphericOpticsFlags : uint32_t {
	kOpticsFlagNone = 0u,
	kOpticsFlagPrimaryRainbow = 1u << 0u,
	kOpticsFlagSecondaryRainbow = 1u << 1u,
	kOpticsFlagAlexanderBand = 1u << 2u,
	kOpticsFlagSupernumerary = 1u << 3u,
	kOpticsFlagHalo22 = 1u << 4u,
	kOpticsFlagHalo46 = 1u << 5u,
	kOpticsFlagParhelia = 1u << 6u,
	kOpticsFlagLightPillar = 1u << 7u,
	kOpticsFlagAll = 0xFFu,
};

// ----------------------------------------------------------------------------
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact Byte Layouts)
// ----------------------------------------------------------------------------

// 1. Precipitation particle (48 B exact, alignas(16)).
struct alignas( 16 ) PrecipParticleGpu {
	float posX ORRA_PSL_INIT( 0.0f );			 // World X (m, Z-up)
	float posY ORRA_PSL_INIT( 0.0f );			 // World Y (m)
	float posZ ORRA_PSL_INIT( 0.0f );			 // World Z (m)
	float diameterMm ORRA_PSL_INIT( 1.5f );		 // Hydrometeor equivalent diameter (mm)

	float velX ORRA_PSL_INIT( 0.0f );			 // Velocity X (m/s)
	float velY ORRA_PSL_INIT( 0.0f );			 // Velocity Y (m/s)
	float velZ ORRA_PSL_INIT( 0.0f );			 // Velocity Z (m/s)
	float massKg ORRA_PSL_INIT( 0.0f );			 // Hydrometeor mass (kg)

	float flutterPhaseRad ORRA_PSL_INIT( 0.0f ); // Aerodynamic flutter / tumble angle (rad)
	float streakLengthM ORRA_PSL_INIT( 0.0f );	 // Optical shutter streak length (m)
	float ageLifeSec ORRA_PSL_INIT( 0.0f );		 // Age / remaining lifetime (s)
	uint32_t kindAndFlags ORRA_PSL_INIT( 0u );	 // [0..7] PrecipKind, [8..31] PrecipParticleFlags
};
static_assert( sizeof( PrecipParticleGpu ) == 48u, "PrecipParticleGpu must be exactly 48 bytes" );
static_assert( alignof( PrecipParticleGpu ) == 16u, "PrecipParticleGpu must be 16-byte aligned" );

// 2. Deformable snow, glaze-ice & footing surface cell (32 B exact, alignas(16)).
struct alignas( 16 ) SnowSurfaceCellGpu {
	float snowDepthM ORRA_PSL_INIT( 0.0f );			 // Total snowpack depth (m)
	float compactedDepthM ORRA_PSL_INIT( 0.0f );	 // Compacted crust / track floor depth (m)
	float snowDensityKgM3 ORRA_PSL_INIT( 100.0f );	 // Density (50 powder -> 550 compacted -> 917 ice)
	float glazeIceMm ORRA_PSL_INIT( 0.0f );			 // Glaze / black-ice thickness (mm)

	float displacedRimHeightM ORRA_PSL_INIT( 0.0f ); // Raised displaced rim height around stamps (m)
	float meltwaterFrac01 ORRA_PSL_INIT( 0.0f );	 // Liquid meltwater fraction [0..1]
	float footingFriction ORRA_PSL_INIT( 0.75f );	 // Effective footing friction (0.04 black ice .. 0.55 dry snow)
	float sparkleSeed ORRA_PSL_INIT( 0.0f );		 // Micro-facet crystal specular sparkle seed [0..1]
};
static_assert( sizeof( SnowSurfaceCellGpu ) == 32u, "SnowSurfaceCellGpu must be exactly 32 bytes" );
static_assert( alignof( SnowSurfaceCellGpu ) == 16u, "SnowSurfaceCellGpu must be 16-byte aligned" );

// 3. Deformable snow stamp (footprints, tires, hooves, ragdoll, blast craters) (32 B exact, alignas(16)).
struct alignas( 16 ) SnowDeformStampGpu {
	float posX ORRA_PSL_INIT( 0.0f );			 // World X (m)
	float posY ORRA_PSL_INIT( 0.0f );			 // World Y (m)
	float posZ ORRA_PSL_INIT( 0.0f );			 // World Z (m)
	float radiusM ORRA_PSL_INIT( 0.2f );		 // Stamp inner radius (m)

	float depthM ORRA_PSL_INIT( 0.08f );		 // Excavation depth (m)
	uint32_t velXYPack ORRA_PSL_INIT( 0u );		 // 2 x IEEE FP16 horizontal velocity (vx, vy) [m/s]
	uint32_t rimThermalPack ORRA_PSL_INIT( 0u ); // lo16: FP16 rimDisplaceRatio, hi16: FP16 thermalMeltPulseK
	uint32_t flags ORRA_PSL_INIT( 0u );			 // SnowDeformStampFlags bitmask
};
static_assert( sizeof( SnowDeformStampGpu ) == 32u, "SnowDeformStampGpu must be exactly 32 bytes" );
static_assert( alignof( SnowDeformStampGpu ) == 16u, "SnowDeformStampGpu must be 16-byte aligned" );

// 4. Camera-lens droplet with pinning, trails & frost crystal state (32 B exact, alignas(16)).
struct alignas( 16 ) LensDropletGpu {
	float uvX ORRA_PSL_INIT( 0.5f );			 // Screen UV X [0..1]
	float uvY ORRA_PSL_INIT( 0.5f );			 // Screen UV Y [0..1] (+V downward)
	float radiusMm ORRA_PSL_INIT( 0.0f );		 // Droplet spherical-cap radius (mm)
	float volumeUl ORRA_PSL_INIT( 0.0f );		 // Liquid water volume (uL = mm^3)

	float frostFrac01 ORRA_PSL_INIT( 0.0f );	 // Frozen frost crystal fraction [0..1] (FP32: zero stall)
	float ageSec ORRA_PSL_INIT( 0.0f );			 // Droplet age (s)
	uint32_t velUvPack ORRA_PSL_INIT( 0u );		 // 2 x IEEE FP16 velocity (velU, velV) [UV/s]
	uint32_t pinTrailPack ORRA_PSL_INIT( 0u );	 // lo16: FP16 Bond pinning threshold, hi16: unorm16 trail length [0..1]
};
static_assert( sizeof( LensDropletGpu ) == 32u, "LensDropletGpu must be exactly 32 bytes" );
static_assert( alignof( LensDropletGpu ) == 16u, "LensDropletGpu must be 16-byte aligned" );

// 5. Atmospheric optics uniform block (128 B exact, alignas(16)).
struct alignas( 16 ) AtmosphericOpticsUniforms {
	float sunDirX ORRA_PSL_INIT( 0.0f );
	float sunDirY ORRA_PSL_INIT( 0.8660254f );
	float sunDirZ ORRA_PSL_INIT( 0.5f );
	float solarElevationRad ORRA_PSL_INIT( 0.5235988f );

	float dropModalRadiusMm ORRA_PSL_INIT( 0.65f );
	float rainDensity01 ORRA_PSL_INIT( 0.0f );
	float iceCrystalDensity01 ORRA_PSL_INIT( 0.0f );
	float icePlateOrientationFrac01 ORRA_PSL_INIT( 0.65f );

	float primaryRainbowIntensity ORRA_PSL_INIT( 1.0f );
	float secondaryRainbowIntensity ORRA_PSL_INIT( 0.42f );
	float alexanderDarkBandStrength ORRA_PSL_INIT( 0.38f );
	float supernumeraryStrength ORRA_PSL_INIT( 0.35f );

	float halo22Intensity ORRA_PSL_INIT( 0.85f );
	float halo46Intensity ORRA_PSL_INIT( 0.25f );
	float parheliaIntensity ORRA_PSL_INIT( 1.25f );
	float lightPillarIntensity ORRA_PSL_INIT( 0.90f );

	float halo22SigmaDeg ORRA_PSL_INIT( 1.35f );
	float halo46SigmaDeg ORRA_PSL_INIT( 2.10f );
	float parheliaSigmaDeg ORRA_PSL_INIT( 1.80f );
	float lightPillarWidthDeg ORRA_PSL_INIT( 2.40f );

	float lambda0Nm ORRA_PSL_INIT( 650.0f );
	float lambda1Nm ORRA_PSL_INIT( 545.0f );
	float lambda2Nm ORRA_PSL_INIT( 470.0f );
	float lambda3Nm ORRA_PSL_INIT( 415.0f );

	float weight0 ORRA_PSL_INIT( 1.0f );
	float weight1 ORRA_PSL_INIT( 1.0f );
	float weight2 ORRA_PSL_INIT( 1.0f );
	float weight3 ORRA_PSL_INIT( 1.0f );

	float ambientTempK ORRA_PSL_INIT( 288.15f );
	float iceColumnOrientationFrac01 ORRA_PSL_INIT( 0.35f );
	uint32_t opticsFlags ORRA_PSL_INIT( kOpticsFlagAll );
	uint32_t sampleCount ORRA_PSL_INIT( 0u );
};
static_assert( sizeof( AtmosphericOpticsUniforms ) == 128u, "AtmosphericOpticsUniforms must be exactly 128 bytes" );
static_assert( alignof( AtmosphericOpticsUniforms ) == 16u, "AtmosphericOpticsUniforms must be 16-byte aligned" );

// 6. Per-step weather simulation uniform block (160 B exact, alignas(16)).
struct alignas( 16 ) PrecipStepUniforms {
	float dtS ORRA_PSL_INIT( 0.0166667f );
	float windX ORRA_PSL_INIT( 0.0f );
	float windY ORRA_PSL_INIT( 0.0f );
	float windZ ORRA_PSL_INIT( 0.0f );

	float gustAmpMps ORRA_PSL_INIT( 0.0f );
	float temperatureK ORRA_PSL_INIT( 288.15f );
	float relativeHumidity01 ORRA_PSL_INIT( 0.65f );
	float rainRateMmHr ORRA_PSL_INIT( 0.0f );

	float snowRateMmHr ORRA_PSL_INIT( 0.0f );
	float hailRateMmHr ORRA_PSL_INIT( 0.0f );
	float freezingRainRateMmHr ORRA_PSL_INIT( 0.0f );
	float simTimeSec ORRA_PSL_INIT( 0.0f );

	uint32_t particleCount ORRA_PSL_INIT( 0u );
	uint32_t snowGridDimX ORRA_PSL_INIT( 128u );
	uint32_t snowGridDimY ORRA_PSL_INIT( 128u );
	uint32_t stampCount ORRA_PSL_INIT( 0u );

	float snowOriginX ORRA_PSL_INIT( -32.0f );
	float snowOriginY ORRA_PSL_INIT( -32.0f );
	float snowCellSizeM ORRA_PSL_INIT( 0.5f );
	float groundHeightZ ORRA_PSL_INIT( 0.0f );

	float camPosX ORRA_PSL_INIT( 0.0f );
	float camPosY ORRA_PSL_INIT( 0.0f );
	float camPosZ ORRA_PSL_INIT( 1.7f );
	uint32_t lensDropletCount ORRA_PSL_INIT( 0u );

	float camFwdX ORRA_PSL_INIT( 1.0f );
	float camFwdY ORRA_PSL_INIT( 0.0f );
	float camFwdZ ORRA_PSL_INIT( 0.0f );
	float precipVolumeHalfExtentM ORRA_PSL_INIT( 24.0f );

	float camUpX ORRA_PSL_INIT( 0.0f );
	float camUpY ORRA_PSL_INIT( 0.0f );
	float camUpZ ORRA_PSL_INIT( 1.0f );
	float precipCeilingM ORRA_PSL_INIT( 28.0f );

	float lensGravityU ORRA_PSL_INIT( 0.0f );
	float lensGravityV ORRA_PSL_INIT( 9.80665f );
	float wiperPhase01 ORRA_PSL_INIT( -1.0f );
	float wiperHalfWidth01 ORRA_PSL_INIT( 0.08f );

	float degreeDayMeltMmPerKDay ORRA_PSL_INIT( 4.5f );
	float snowDriftTransportRate ORRA_PSL_INIT( 0.35f );
	float hailRestitution ORRA_PSL_INIT( 0.35f );
	uint32_t flags ORRA_PSL_INIT( kPrecipStepFlagAll );
};
static_assert( sizeof( PrecipStepUniforms ) == 160u, "PrecipStepUniforms must be exactly 160 bytes" );
static_assert( alignof( PrecipStepUniforms ) == 16u, "PrecipStepUniforms must be 16-byte aligned" );

// 7. Config-driven physics parameter block shared identically with GPU (96 B exact, alignas(16)).
struct alignas( 16 ) PrecipPhysicsParamsGpu {
	float minRaindropMm ORRA_PSL_INIT( 0.25f );
	float maxRaindropMm ORRA_PSL_INIT( 6.0f );
	float hailDragCoeff ORRA_PSL_INIT( 0.50f );
	float shutterTimeSec ORRA_PSL_INIT( 0.0166667f );

	float gustFreqHz ORRA_PSL_INIT( 0.45f );
	float shelterCutoff01 ORRA_PSL_INIT( 0.50f );
	float freshSnowDensityKgM3 ORRA_PSL_INIT( 100.0f );
	float compactedSnowDensityKgM3 ORRA_PSL_INIT( 550.0f );

	float glazeIceDensityKgM3 ORRA_PSL_INIT( 917.0f );
	float maxSnowDepthM ORRA_PSL_INIT( 4.0f );
	float snowDriftWindThresholdMps ORRA_PSL_INIT( 3.0f );
	float snowRimDisplaceRatio ORRA_PSL_INIT( 0.55f );

	float glazeAccumScale ORRA_PSL_INIT( 1.0f );
	float glazeFullCoverMm ORRA_PSL_INIT( 0.60f );
	float drySnowFriction ORRA_PSL_INIT( 0.55f );
	float wetSlushFriction ORRA_PSL_INIT( 0.32f );

	float blackIceFriction ORRA_PSL_INIT( 0.045f );
	float bareGroundFriction ORRA_PSL_INIT( 0.75f );
	float lensBondThreshold ORRA_PSL_INIT( 0.35f );
	float lensSlideDragPerS ORRA_PSL_INIT( 2.4f );

	float lensEvapRateUlPerS ORRA_PSL_INIT( 0.015f );
	float lensFrostRatePerKS ORRA_PSL_INIT( 0.018f );
	float lensSpanMm ORRA_PSL_INIT( 36.0f );
	float reserved0 ORRA_PSL_INIT( 0.0f );
};
static_assert( sizeof( PrecipPhysicsParamsGpu ) == 96u, "PrecipPhysicsParamsGpu must be exactly 96 bytes" );
static_assert( alignof( PrecipPhysicsParamsGpu ) == 16u, "PrecipPhysicsParamsGpu must be 16-byte aligned" );

// 8. Atmospheric optics batch query & output PODs (16 B & 32 B exact, alignas(16)).
struct alignas( 16 ) AtmosphericOpticsQueryGpu {
	float viewDirX ORRA_PSL_INIT( 0.0f );
	float viewDirY ORRA_PSL_INIT( -1.0f );
	float viewDirZ ORRA_PSL_INIT( 0.0f );
	float skyTransmittance01 ORRA_PSL_INIT( 1.0f );
};
static_assert( sizeof( AtmosphericOpticsQueryGpu ) == 16u, "AtmosphericOpticsQueryGpu must be 16 bytes" );
static_assert( alignof( AtmosphericOpticsQueryGpu ) == 16u, "AtmosphericOpticsQueryGpu must be 16-byte aligned" );

struct alignas( 16 ) AtmosphericOpticsSampleGpu {
	float rainbowR ORRA_PSL_INIT( 0.0f );
	float rainbowG ORRA_PSL_INIT( 0.0f );
	float rainbowB ORRA_PSL_INIT( 0.0f );
	float alexanderBandFactor ORRA_PSL_INIT( 1.0f );

	float iceOpticsR ORRA_PSL_INIT( 0.0f );
	float iceOpticsG ORRA_PSL_INIT( 0.0f );
	float iceOpticsB ORRA_PSL_INIT( 0.0f );
	float supernumeraryMod01 ORRA_PSL_INIT( 0.0f );
};
static_assert( sizeof( AtmosphericOpticsSampleGpu ) == 32u, "AtmosphericOpticsSampleGpu must be 32 bytes" );
static_assert( alignof( AtmosphericOpticsSampleGpu ) == 16u, "AtmosphericOpticsSampleGpu must be 16-byte aligned" );

// 9. Thin-lens droplet refraction post-process sample (32 B exact, alignas(16)).
struct alignas( 16 ) LensDropletRefractionSample {
	float uvOffsetX ORRA_PSL_INIT( 0.0f );
	float uvOffsetY ORRA_PSL_INIT( 0.0f );
	float normalX ORRA_PSL_INIT( 0.0f );
	float normalY ORRA_PSL_INIT( 0.0f );

	float normalZ ORRA_PSL_INIT( 1.0f );
	float fresnel01 ORRA_PSL_INIT( 0.0f );
	float frostRoughness01 ORRA_PSL_INIT( 0.0f );
	float coverageMask01 ORRA_PSL_INIT( 0.0f );
};
static_assert( sizeof( LensDropletRefractionSample ) == 32u, "LensDropletRefractionSample must be 32 bytes" );
static_assert( alignof( LensDropletRefractionSample ) == 16u, "LensDropletRefractionSample must be 16-byte aligned" );

// 10. Pre-respawn precipitation impact telemetry (32 B exact, alignas(16)).
struct alignas( 16 ) PrecipImpactTelemetry {
	float hitPosX ORRA_PSL_INIT( 0.0f );
	float hitPosY ORRA_PSL_INIT( 0.0f );
	float hitPosZ ORRA_PSL_INIT( 0.0f );
	float hitDiameterMm ORRA_PSL_INIT( 0.0f );

	float hitSpeedMps ORRA_PSL_INIT( 0.0f );
	float hailImpulseNs ORRA_PSL_INIT( 0.0f );
	float rainDepositMl ORRA_PSL_INIT( 0.0f );
	uint32_t hitKind ORRA_PSL_INIT( kPrecipRain );
};
static_assert( sizeof( PrecipImpactTelemetry ) == 32u, "PrecipImpactTelemetry must be exactly 32 bytes" );
static_assert( alignof( PrecipImpactTelemetry ) == 16u, "PrecipImpactTelemetry must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<PrecipParticleGpu> &&
			   std::is_standard_layout_v<PrecipParticleGpu> );
static_assert( std::is_trivially_copyable_v<SnowSurfaceCellGpu> &&
			   std::is_standard_layout_v<SnowSurfaceCellGpu> );
static_assert( std::is_trivially_copyable_v<SnowDeformStampGpu> &&
			   std::is_standard_layout_v<SnowDeformStampGpu> );
static_assert( std::is_trivially_copyable_v<LensDropletGpu> &&
			   std::is_standard_layout_v<LensDropletGpu> );
static_assert( std::is_trivially_copyable_v<AtmosphericOpticsUniforms> &&
			   std::is_standard_layout_v<AtmosphericOpticsUniforms> );
static_assert( std::is_trivially_copyable_v<PrecipStepUniforms> &&
			   std::is_standard_layout_v<PrecipStepUniforms> );
static_assert( std::is_trivially_copyable_v<PrecipPhysicsParamsGpu> &&
			   std::is_standard_layout_v<PrecipPhysicsParamsGpu> );
static_assert( std::is_trivially_copyable_v<AtmosphericOpticsQueryGpu> &&
			   std::is_standard_layout_v<AtmosphericOpticsQueryGpu> );
static_assert( std::is_trivially_copyable_v<AtmosphericOpticsSampleGpu> &&
			   std::is_standard_layout_v<AtmosphericOpticsSampleGpu> );
static_assert( std::is_trivially_copyable_v<LensDropletRefractionSample> &&
			   std::is_standard_layout_v<LensDropletRefractionSample> );
#endif

// ----------------------------------------------------------------------------
// Portable Math, Bit-Packing & Deterministic PRNG Helpers (CPU == Metal 3.1)
// ----------------------------------------------------------------------------

namespace psl_detail {

inline float pAbs( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::abs( x );
#else
	return std::fabs( x );
#endif
}

inline float pMin( float a, float b ) {
	return a < b ? a : b;
}

inline float pMax( float a, float b ) {
	return a > b ? a : b;
}

inline float pClamp( float x, float lo, float hi ) {
	return pMin( pMax( x, lo ), hi );
}

inline float pSaturate( float x ) {
	return pClamp( x, 0.0f, 1.0f );
}

inline float pMix( float a, float b, float t ) {
	ORRA_PSL_NO_FP_CONTRACT
	return a + ( b - a ) * t;
}

inline float pSmoothstep( float e0, float e1, float x ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float span = e1 - e0;
	if ( pAbs( span ) <= 1.0e-12f ) {
		return x >= e1 ? 1.0f : 0.0f;
	}
	const float t = pSaturate( ( x - e0 ) / span );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float pSqrt( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float pExp( float x ) {
	const float cx = pClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float pLog( float x ) {
	const float cx = pMax( x, 1.0e-20f );
#ifdef __METAL_VERSION__
	return metal::precise::log( cx );
#else
	return std::log( cx );
#endif
}

inline float pPowPos( float base, float exponent ) {
	const float b = pMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float pSin( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

inline float pCos( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

inline float pAsin( float x ) {
	const float cx = pClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::precise::asin( cx );
#else
	return std::asin( cx );
#endif
}

inline float pAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float pFloor( float x ) {
#ifdef __METAL_VERSION__
	return metal::precise::floor( x );
#else
	return std::floor( x );
#endif
}

inline bool pIsFinite( float x ) {
#ifdef __METAL_VERSION__
	return ( as_type<uint32_t>( x ) & 0x7F800000u ) != 0x7F800000u;
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &x, sizeof( bits ) );
	return ( bits & 0x7F800000u ) != 0x7F800000u;
#endif
}

inline float pFiniteOr( float x, float fallback ) {
	return pIsFinite( x ) ? x : fallback;
}

inline float pDot3( PslF3 a, PslF3 b ) {
	ORRA_PSL_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline PslF3 pCross3( PslF3 a, PslF3 b ) {
	ORRA_PSL_NO_FP_CONTRACT
	return PslF3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline float pLength3( PslF3 a ) {
	ORRA_PSL_NO_FP_CONTRACT
	return pSqrt( pDot3( a, a ) );
}

inline PslF3 pNormalize3( PslF3 a, PslF3 fallback ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float len = pLength3( a );
	if ( len <= 1.0e-12f ) {
		return fallback;
	}
	const float inv = 1.0f / len;
	return PslF3{ a.x * inv, a.y * inv, a.z * inv };
}

// Numerically accurate angle between two unit 3D vectors (full mantissa near 0 and pi).
inline float pAngleBetweenUnit3( PslF3 a, PslF3 b ) {
	ORRA_PSL_NO_FP_CONTRACT
	const PslF3 cr = pCross3( a, b );
	return pAtan2( pLength3( cr ), pDot3( a, b ) );
}

// Deterministic PCG-style 32-bit hash identical on ARM64 CPU and Metal GPU.
inline uint32_t pHashU32( uint32_t v ) {
	uint32_t x = v * 747796405u + 2891336453u;
	uint32_t word = ( ( x >> ( ( x >> 28u ) + 4u ) ) ^ x ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

inline float pHash01( uint32_t seed ) {
	return static_cast<float>( pHashU32( seed ) & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

// Exact bit-identical IEEE-754 FP32 <-> FP16 conversion for CPU / Metal parity.
inline uint16_t pF32ToHalfBits( float x ) {
	const float safe = pFiniteOr( x, 0.0f );
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( pClamp( safe, -65504.0f, 65504.0f ) ) );
#else
	uint32_t bits = 0u;
	const float clamped = pClamp( safe, -65504.0f, 65504.0f );
	std::memcpy( &bits, &clamped, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return static_cast<uint16_t>( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	if ( exp >= 31 ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( static_cast<uint32_t>( exp ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>( sign | rounded );
#endif
}

inline float pHalfBitsToF32( uint16_t h ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
#endif
}

inline uint32_t pPackHalf2( float a, float b ) {
	return static_cast<uint32_t>( pF32ToHalfBits( a ) ) |
		   ( static_cast<uint32_t>( pF32ToHalfBits( b ) ) << 16u );
}

inline PslF2 pUnpackHalf2( uint32_t packed ) {
	return PslF2{
		pHalfBitsToF32( static_cast<uint16_t>( packed & 0xFFFFu ) ),
		pHalfBitsToF32( static_cast<uint16_t>( ( packed >> 16u ) & 0xFFFFu ) ),
	};
}

inline uint16_t pPackUnorm16( float v01 ) {
	const float scaled = pSaturate( pFiniteOr( v01, 0.0f ) ) * 65535.0f;
	return static_cast<uint16_t>( pFloor( scaled + 0.5f ) );
}

inline float pUnpackUnorm16( uint16_t raw ) {
	return static_cast<float>( raw ) * ( 1.0f / 65535.0f );
}

// Wyman, Sloan & Shirley (JCGT 2013) analytic CIE 1931 2-deg CMFs normalized to equal-energy white.
inline PslF3 pCie1931NormalizedXyz( float lambdaNm ) {
	ORRA_PSL_NO_FP_CONTRACT
	if ( lambdaNm < kPslLambdaMinNm || lambdaNm > kPslLambdaMaxNm ) {
		return PslF3{ 0.0f, 0.0f, 0.0f };
	}
	const float tx1 = ( lambdaNm - 442.0f ) * ( ( lambdaNm < 442.0f ) ? 0.0624f : 0.0374f );
	const float tx2 = ( lambdaNm - 599.8f ) * ( ( lambdaNm < 599.8f ) ? 0.0264f : 0.0323f );
	const float tx3 = ( lambdaNm - 501.1f ) * ( ( lambdaNm < 501.1f ) ? 0.0490f : 0.0382f );
	const float xRaw = 0.362f * pExp( -0.5f * tx1 * tx1 ) + 1.056f * pExp( -0.5f * tx2 * tx2 ) -
					   0.065f * pExp( -0.5f * tx3 * tx3 );

	const float ty1 = ( lambdaNm - 568.8f ) * ( ( lambdaNm < 568.8f ) ? 0.0213f : 0.0247f );
	const float ty2 = ( lambdaNm - 530.9f ) * ( ( lambdaNm < 530.9f ) ? 0.0613f : 0.0322f );
	const float yRaw = 0.821f * pExp( -0.5f * ty1 * ty1 ) + 0.286f * pExp( -0.5f * ty2 * ty2 );

	const float tz1 = ( lambdaNm - 437.0f ) * ( ( lambdaNm < 437.0f ) ? 0.0845f : 0.0278f );
	const float tz2 = ( lambdaNm - 459.0f ) * ( ( lambdaNm < 459.0f ) ? 0.0385f : 0.0725f );
	const float zRaw = 1.217f * pExp( -0.5f * tz1 * tz1 ) + 0.681f * pExp( -0.5f * tz2 * tz2 );

	return PslF3{ pMax( xRaw, 0.0f ) / kPslCieIntX, pMax( yRaw, 0.0f ) / kPslCieIntY,
				  pMax( zRaw, 0.0f ) / kPslCieIntZ };
}

// Equal-energy CIE XYZ -> Linear Rec.709 / sRGB (D65 white-balanced: (1,1,1) -> (1,1,1)).
inline PslF3 pEqualEnergyXyzToLinearSrgb( PslF3 xyzE ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float x = xyzE.x * 0.9504559271f;
	const float y = xyzE.y;
	const float z = xyzE.z * 1.0890577508f;
	return PslF3{
		pMax( 0.0f, 3.2409699419f * x - 1.5373831776f * y - 0.4986107603f * z ),
		pMax( 0.0f, -0.9692436363f * x + 1.8759675015f * y + 0.0415550574f * z ),
		pMax( 0.0f, 0.0556300797f * x - 0.2039769589f * y + 1.0569715142f * z ),
	};
}

} // namespace psl_detail

// ----------------------------------------------------------------------------
// POD Packing & Factory Helpers
// ----------------------------------------------------------------------------

inline uint32_t packPrecipKindAndFlags( uint32_t kind, uint32_t flags ) {
	return ( kind & 0xFFu ) | ( ( flags & 0x00FFFFFFu ) << 8u );
}

inline uint32_t precipParticleKind( PrecipParticleGpu p ) {
	return p.kindAndFlags & 0xFFu;
}

inline uint32_t precipParticleFlags( PrecipParticleGpu p ) {
	return ( p.kindAndFlags >> 8u ) & 0x00FFFFFFu;
}

inline SnowDeformStampGpu makeSnowDeformStamp( float posX, float posY, float posZ, float radiusM,
											   float depthM, float velX, float velY,
											   float rimDisplaceRatio, float thermalMeltPulseK,
											   uint32_t flags ) {
	SnowDeformStampGpu s;
	s.posX = posX;
	s.posY = posY;
	s.posZ = posZ;
	s.radiusM = radiusM;
	s.depthM = depthM;
	s.velXYPack = psl_detail::pPackHalf2( velX, velY );
	s.rimThermalPack = psl_detail::pPackHalf2( rimDisplaceRatio, thermalMeltPulseK );
	s.flags = flags;
	return s;
}

inline PslF2 snowStampVelXY( SnowDeformStampGpu s ) {
	return psl_detail::pUnpackHalf2( s.velXYPack );
}

inline float snowStampRimDisplaceRatio( SnowDeformStampGpu s ) {
	return psl_detail::pHalfBitsToF32( static_cast<uint16_t>( s.rimThermalPack & 0xFFFFu ) );
}

inline float snowStampThermalMeltPulseK( SnowDeformStampGpu s ) {
	return psl_detail::pHalfBitsToF32( static_cast<uint16_t>( ( s.rimThermalPack >> 16u ) & 0xFFFFu ) );
}

inline LensDropletGpu makeLensDroplet( float uvX, float uvY, float radiusMm, float velU, float velV,
									   float pinningThresholdBond, float trailLengthUv, float frostFrac01,
									   float ageSec ) {
	const float r = psl_detail::pMax( radiusMm, 0.0f );
	// Spherical-cap lens droplet volume: V = (2/3) * pi * r^3 (1 mm^3 == 1 uL).
	const float volUl = ( 2.0f / 3.0f ) * kPslPi * r * r * r;
	LensDropletGpu d;
	d.uvX = uvX;
	d.uvY = uvY;
	d.radiusMm = r;
	d.volumeUl = volUl;
	d.frostFrac01 = psl_detail::pSaturate( frostFrac01 );
	d.ageSec = psl_detail::pMax( ageSec, 0.0f );
	d.velUvPack = psl_detail::pPackHalf2( velU, velV );
	d.pinTrailPack = static_cast<uint32_t>( psl_detail::pF32ToHalfBits( pinningThresholdBond ) ) |
					 ( static_cast<uint32_t>( psl_detail::pPackUnorm16( trailLengthUv ) ) << 16u );
	return d;
}

inline PslF2 lensDropletVelocityUv( LensDropletGpu d ) {
	return psl_detail::pUnpackHalf2( d.velUvPack );
}

inline void setLensDropletVelocityUv( ORRA_PSL_THREAD LensDropletGpu& d, float velU, float velV ) {
	d.velUvPack = psl_detail::pPackHalf2( velU, velV );
}

inline float lensDropletPinningThreshold( LensDropletGpu d ) {
	return psl_detail::pHalfBitsToF32( static_cast<uint16_t>( d.pinTrailPack & 0xFFFFu ) );
}

inline float lensDropletTrailLengthUv( LensDropletGpu d ) {
	return psl_detail::pUnpackUnorm16( static_cast<uint16_t>( ( d.pinTrailPack >> 16u ) & 0xFFFFu ) );
}

inline void setLensDropletPinAndTrail( ORRA_PSL_THREAD LensDropletGpu& d, float pinningThresholdBond,
									   float trailLengthUv ) {
	d.pinTrailPack = static_cast<uint32_t>( psl_detail::pF32ToHalfBits( pinningThresholdBond ) ) |
					 ( static_cast<uint32_t>( psl_detail::pPackUnorm16( trailLengthUv ) ) << 16u );
}

inline SnowSurfaceCellGpu makeEmptySnowSurfaceCell( float bareGroundFriction, float sparkleSeed ) {
	SnowSurfaceCellGpu c;
	c.snowDepthM = 0.0f;
	c.compactedDepthM = 0.0f;
	c.snowDensityKgM3 = 100.0f;
	c.glazeIceMm = 0.0f;
	c.displacedRimHeightM = 0.0f;
	c.meltwaterFrac01 = 0.0f;
	c.footingFriction = bareGroundFriction;
	c.sparkleSeed = psl_detail::pSaturate( sparkleSeed );
	return c;
}

// ----------------------------------------------------------------------------
// 1. Precipitation Microphysics: Marshall-Palmer, Gunn-Kinzer, Nakaya, Hail
// ----------------------------------------------------------------------------

// Marshall & Palmer (1948) slope parameter Lambda(R) = 4.1 * R^(-0.21) [mm^-1], R in mm/hr.
inline float marshallPalmerLambdaPerMm( float rainRateMmHr ) {
	const float r = psl_detail::pMax( rainRateMmHr, 1.0e-3f );
	return 4.1f * psl_detail::pPowPos( r, -0.21f );
}

// Marshall & Palmer (1948) drop size distribution N(D) = N0 * exp(-Lambda * D) [m^-3 mm^-1].
inline float marshallPalmerNumberDensity( float diameterMm, float rainRateMmHr ) {
	if ( rainRateMmHr <= 0.0f || diameterMm < 0.0f ) {
		return 0.0f;
	}
	const float lam = marshallPalmerLambdaPerMm( rainRateMmHr );
	return kPslMarshallPalmerN0 * psl_detail::pExp( -lam * diameterMm );
}

// Analytic mean diameter of exponential Marshall-Palmer distribution: E[D] = 1 / Lambda [mm].
inline float marshallPalmerMeanDiameterMm( float rainRateMmHr ) {
	if ( rainRateMmHr <= 0.0f ) {
		return 0.0f;
	}
	return 1.0f / marshallPalmerLambdaPerMm( rainRateMmHr );
}

// Median volume diameter D0 = 3.67 / Lambda [mm].
inline float marshallPalmerMedianVolumeDiameterMm( float rainRateMmHr ) {
	if ( rainRateMmHr <= 0.0f ) {
		return 0.0f;
	}
	return 3.67f / marshallPalmerLambdaPerMm( rainRateMmHr );
}

// Truncated inverse-CDF sample from Marshall-Palmer distribution on [minDiamMm, maxDiamMm].
inline float sampleMarshallPalmerDiameterMm( float u01, float rainRateMmHr, float minDiamMm,
											 float maxDiamMm ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float dLo = psl_detail::pMax( minDiamMm, 0.05f );
	const float dHi = psl_detail::pMax( maxDiamMm, dLo + 0.05f );
	const float lam = marshallPalmerLambdaPerMm( psl_detail::pMax( rainRateMmHr, 0.1f ) );
	const float span = dHi - dLo;
	const float cdfMax = 1.0f - psl_detail::pExp( -lam * span );
	const float u = psl_detail::pClamp( u01, 1.0e-6f, 0.999999f );
	const float arg = psl_detail::pMax( 1.0f - u * cdfMax, 1.0e-7f );
	return psl_detail::pClamp( dLo - psl_detail::pLog( arg ) / lam, dLo, dHi );
}

// Gunn & Kinzer (1949) / Atlas-Srivastava-Sekhon (1973) raindrop terminal fall speed [m/s].
inline float gunnKinzerTerminalVelocityMps( float diameterMm ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float d = psl_detail::pMax( diameterMm, 0.0f );
	if ( d <= 1.0e-4f ) {
		return 0.0f;
	}
	const float atlas = 9.65f - 10.3f * psl_detail::pExp( -0.6f * d );
	if ( d >= 0.25f ) {
		return psl_detail::pMax( atlas, 0.0f );
	}
	// Smooth Stokes-law low-Re regime for tiny mist/drizzle droplets (< 0.25 mm).
	const float stokes = 27.0f * d * d;
	return psl_detail::pMax( atlas, psl_detail::pMin( stokes, 0.72f ) );
}

// Air density via ideal gas law at standard sea-level pressure [kg/m^3].
inline float airDensityKgM3AtTemp( float temperatureK ) {
	const float t = psl_detail::pClamp( temperatureK, 180.0f, 360.0f );
	return kPslStdAtmPa / ( kPslDryAirGasConstant * t );
}

// Nakaya (1954) snow crystal morphology diagram mapping (temperatureK, supersaturationOverIce) -> PrecipKind.
inline uint32_t nakayaSnowCrystalKind( float temperatureK, float supersaturationOverIce ) {
	const float tempC = temperatureK - kPslZeroCelsiusK;
	if ( tempC > -4.0f ) {
		return kPrecipSnowPlate; // 0..-4 C: thin hexagonal plates
	}
	if ( tempC > -10.0f ) {
		return kPrecipSnowColumn; // -4..-10 C: needles & hollow columns
	}
	if ( tempC > -12.0f ) {
		return kPrecipSnowPlate; // -10..-12 C: sector & hexagonal plates
	}
	if ( tempC >= -18.0f ) {
		// -12..-18 C: stellar dendrites when supersaturation is ample, else plates
		return ( supersaturationOverIce >= 0.04f ) ? kPrecipSnowDendrite : kPrecipSnowPlate;
	}
	if ( tempC > -22.0f ) {
		return kPrecipSnowPlate; // -18..-22 C: thick plates
	}
	return kPrecipSnowColumn; // <= -22 C: cold columns & bullet rosettes
}

// Snow crystal terminal velocity (0.5 - 1.5 m/s) by Nakaya morphology & diameter.
inline float snowCrystalTerminalVelocityMps( uint32_t snowKind, float diameterMm ) {
	const float d = psl_detail::pClamp( diameterMm, 0.5f, 12.0f );
	const float normD = ( d - 0.5f ) / 11.5f;
	if ( snowKind == kPrecipSnowDendrite ) {
		return 0.55f + 0.40f * normD; // 0.55 .. 0.95 m/s (high-drag lacy dendrites)
	}
	if ( snowKind == kPrecipSnowPlate ) {
		return 0.75f + 0.45f * normD; // 0.75 .. 1.20 m/s (hexagonal plates)
	}
	return 0.95f + 0.50f * normD; // 0.95 .. 1.45 m/s (streamlined columns/needles)
}

// Ballistic hailstone spherical-drag terminal velocity:
//   v_t = sqrt( (8 * rho_ice * g * r) / (3 * rho_air * C_d) )
inline float hailTerminalVelocityMps( float diameterMm, float dragCoeff, float airDensityKgM3 ) {
	const float rM = 0.5f * psl_detail::pMax( diameterMm, 0.5f ) * 1.0e-3f;
	const float cd = psl_detail::pClamp( dragCoeff, 0.25f, 1.2f );
	const float rhoAir = psl_detail::pMax( airDensityKgM3, 0.2f );
	const float num = 8.0f * kPslIceDensityKgM3 * kPslGravityMps2 * rM;
	const float den = 3.0f * rhoAir * cd;
	return psl_detail::pSqrt( num / den );
}

// Hydrometeor mass in kg by PrecipKind and diameterMm.
inline float precipHydrometeorMassKg( uint32_t kind, float diameterMm ) {
	const float rM = 0.5f * psl_detail::pMax( diameterMm, 0.05f ) * 1.0e-3f;
	const float sphereVolM3 = ( 4.0f / 3.0f ) * kPslPi * rM * rM * rM;
	if ( kind == kPrecipHail ) {
		return sphereVolM3 * kPslIceDensityKgM3;
	}
	if ( kind == kPrecipSleet ) {
		return sphereVolM3 * 850.0f;
	}
	if ( kind == kPrecipSnowDendrite ) {
		return sphereVolM3 * 65.0f;
	}
	if ( kind == kPrecipSnowPlate ) {
		return sphereVolM3 * 120.0f;
	}
	if ( kind == kPrecipSnowColumn ) {
		return sphereVolM3 * 160.0f;
	}
	if ( kind == kPrecipVolcanicAsh ) {
		return sphereVolM3 * 1400.0f;
	}
	if ( kind == kPrecipSand ) {
		return sphereVolM3 * 2650.0f;
	}
	if ( kind == kPrecipPollen ) {
		return sphereVolM3 * 900.0f;
	}
	return sphereVolM3 * kPslWaterDensityKgM3; // Rain, drizzle, freezing rain
}

// Ballistic kinetic impact impulse J = m * v_n * (1 + e) [N*s].
inline float hailImpactImpulseNs( float massKg, float normalImpactSpeedMps, float restitution ) {
	const float m = psl_detail::pMax( massKg, 0.0f );
	const float vn = psl_detail::pMax( normalImpactSpeedMps, 0.0f );
	const float e = psl_detail::pClamp( restitution, 0.0f, 1.0f );
	return m * vn * ( 1.0f + e );
}

// Deterministic particle spawn/respawn helper (identical CPU & Metal 3.1).
inline PrecipParticleGpu spawnPrecipParticle( uint32_t particleIdx, uint32_t seedSalt,
											  PrecipStepUniforms step, PrecipPhysicsParamsGpu phys ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	const uint32_t base = particleIdx * 1664525u + seedSalt * 1013904223u + 17u;
	const float rx = pHash01( base + 1u ) * 2.0f - 1.0f;
	const float ry = pHash01( base + 2u ) * 2.0f - 1.0f;
	const float rz = pHash01( base + 3u );
	const float rKind = pHash01( base + 4u );
	const float rDiam = pHash01( base + 5u );
	const float rPhase = pHash01( base + 6u ) * kPslTwoPi;

	const float wRain = pMax( step.rainRateMmHr, 0.0f );
	const float wSnow = pMax( step.snowRateMmHr, 0.0f );
	const float wHail = pMax( step.hailRateMmHr, 0.0f );
	const float wFreeze = pMax( step.freezingRainRateMmHr, 0.0f );
	const float wTot = wRain + wSnow + wHail + wFreeze;

	uint32_t kind = kPrecipRain;
	uint32_t pFlags = kPrecipFlagActive;
	float diamMm = 1.5f;
	float vtMps = 5.0f;

	if ( wTot <= 1.0e-5f ) {
		PrecipParticleGpu empty;
		empty.posX = step.camPosX;
		empty.posY = step.camPosY;
		empty.posZ = step.groundHeightZ;
		empty.diameterMm = 0.0f;
		empty.velX = 0.0f;
		empty.velY = 0.0f;
		empty.velZ = 0.0f;
		empty.massKg = 0.0f;
		empty.flutterPhaseRad = 0.0f;
		empty.streakLengthM = 0.0f;
		empty.ageLifeSec = -1.0f;
		empty.kindAndFlags = packPrecipKindAndFlags( kPrecipRain, kPrecipFlagNone );
		return empty;
	}

	const float pick = rKind * wTot;
	if ( pick < wHail ) {
		kind = kPrecipHail;
		diamMm = 6.0f + 26.0f * ( rDiam * rDiam ); // 6..32 mm hailstones
		vtMps = hailTerminalVelocityMps( diamMm, phys.hailDragCoeff,
										 airDensityKgM3AtTemp( step.temperatureK ) );
	} else if ( pick < wHail + wFreeze ) {
		kind = kPrecipFreezingRain;
		pFlags |= kPrecipFlagSupercooled;
		diamMm = sampleMarshallPalmerDiameterMm( rDiam, pMax( wFreeze, 0.5f ), phys.minRaindropMm,
												 pMin( phys.maxRaindropMm, 3.5f ) );
		vtMps = gunnKinzerTerminalVelocityMps( diamMm );
	} else if ( pick < wHail + wFreeze + wSnow ) {
		const float supersat = pMax( 0.0f, step.relativeHumidity01 - 0.72f );
		kind = nakayaSnowCrystalKind( step.temperatureK, supersat );
		diamMm = 1.2f + 5.8f * rDiam;
		vtMps = snowCrystalTerminalVelocityMps( kind, diamMm );
	} else {
		diamMm = sampleMarshallPalmerDiameterMm( rDiam, pMax( wRain, 0.25f ), phys.minRaindropMm,
												 phys.maxRaindropMm );
		kind = ( diamMm < 0.5f ) ? kPrecipDrizzle : kPrecipRain;
		vtMps = gunnKinzerTerminalVelocityMps( diamMm );
	}

	PrecipParticleGpu p;
	p.posX = step.camPosX + rx * step.precipVolumeHalfExtentM;
	p.posY = step.camPosY + ry * step.precipVolumeHalfExtentM;
	p.posZ = step.groundHeightZ + rz * step.precipCeilingM;
	p.diameterMm = diamMm;
	p.velX = step.windX;
	p.velY = step.windY;
	p.velZ = -vtMps + step.windZ;
	p.massKg = precipHydrometeorMassKg( kind, diamMm );
	p.flutterPhaseRad = rPhase;
	p.streakLengthM = pLength3( PslF3{ p.velX, p.velY, p.velZ } ) * phys.shutterTimeSec;
	p.ageLifeSec = 0.0f;
	p.kindAndFlags = packPrecipKindAndFlags( kind, pFlags );
	return p;
}

// Portable per-particle advection, shelter clamping, aerodynamic flutter & hail bounce.
// Captures pre-respawn ground impact telemetry (position, diameter, speed, impulse/volume)
// BEFORE any kPrecipStepFlagAutoRespawn replacement occurs.
inline void advectPrecipParticleWithTelemetry( ORRA_PSL_THREAD PrecipParticleGpu& p, uint32_t particleIdx,
											   float shelterExposure01, float localGroundZ,
											   PrecipStepUniforms step, PrecipPhysicsParamsGpu phys,
											   ORRA_PSL_THREAD PrecipImpactTelemetry& outImpact ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	outImpact.hitPosX = 0.0f;
	outImpact.hitPosY = 0.0f;
	outImpact.hitPosZ = 0.0f;
	outImpact.hitDiameterMm = 0.0f;
	outImpact.hitSpeedMps = 0.0f;
	outImpact.hailImpulseNs = 0.0f;
	outImpact.rainDepositMl = 0.0f;
	outImpact.hitKind = kPrecipRain;

	if ( step.dtS <= 0.0f || ( step.flags & kPrecipStepFlagPrecipitation ) == 0u ) {
		return;
	}

	uint32_t kind = precipParticleKind( p );
	uint32_t flags = precipParticleFlags( p );

	if ( ( flags & kPrecipFlagActive ) == 0u || p.ageLifeSec < 0.0f ) {
		if ( ( step.flags & kPrecipStepFlagAutoRespawn ) != 0u ) {
			const uint32_t salt = static_cast<uint32_t>( pFloor( step.simTimeSec * 60.0f + 0.5f ) ) + 1u;
			p = spawnPrecipParticle( particleIdx, salt, step, phys );
			p.posZ = localGroundZ + step.precipCeilingM * ( 0.85f + 0.15f * pHash01( particleIdx + salt ) );
		}
		return;
	}

	// Shelter mask clamping: particles descending beneath overhang/roof are killed cleanly.
	if ( shelterExposure01 < phys.shelterCutoff01 && p.posZ < localGroundZ + step.precipCeilingM * 0.9f ) {
		flags = ( flags & ~kPrecipFlagActive ) | kPrecipFlagSheltered;
		p.kindAndFlags = packPrecipKindAndFlags( kind, flags );
		p.velX = 0.0f;
		p.velY = 0.0f;
		p.velZ = 0.0f;
		p.streakLengthM = 0.0f;
		p.ageLifeSec = -1.0f;
		return;
	}

	const float dt = step.dtS;
	const float gustAngle = kPslTwoPi * phys.gustFreqHz * step.simTimeSec +
							0.17f * p.posX + 0.13f * p.posY;
	const float gustX = step.gustAmpMps * pSin( gustAngle );
	const float gustY = step.gustAmpMps * 0.65f * pCos( gustAngle * 0.79f );
	const float airVx = step.windX + gustX;
	const float airVy = step.windY + gustY;
	const float airVz = step.windZ;

	const bool isSnow =
		( kind == kPrecipSnowDendrite || kind == kPrecipSnowPlate || kind == kPrecipSnowColumn );
	const bool isHail = ( kind == kPrecipHail );

	if ( isHail ) {
		// Semi-implicit spherical-drag ballistic integration (unconditionally stable for any dt > 0):
		//   v_rel_new = (v_rel + g*dt) / (1 + dragFactor * |v_rel| * dt)
		const float rhoAir = airDensityKgM3AtTemp( step.temperatureK );
		const float rM = 0.5f * pMax( p.diameterMm, 1.0f ) * 1.0e-3f;
		const float dragFactor =
			( 3.0f * rhoAir * phys.hailDragCoeff ) / ( 8.0f * kPslIceDensityKgM3 * rM );
		const float rvx = p.velX - airVx;
		const float rvy = p.velY - airVy;
		const float rvz = p.velZ - airVz;
		const float relSpeed = pLength3( PslF3{ rvx, rvy, rvz } );
		const float invDenom = 1.0f / ( 1.0f + dragFactor * relSpeed * dt );
		p.velX = airVx + rvx * invDenom;
		p.velY = airVy + rvy * invDenom;
		p.velZ = airVz + ( rvz - kPslGravityMps2 * dt ) * invDenom;
		p.flutterPhaseRad += 6.0f * dt;
	} else if ( isSnow ) {
		// Nakaya crystal aerodynamic flutter/tumble lift-drag oscillation.
		const float vt = snowCrystalTerminalVelocityMps( kind, p.diameterMm );
		const float omega = ( kind == kPrecipSnowDendrite ) ? 3.2f : ( kind == kPrecipSnowPlate ? 4.1f : 2.6f );
		const float swayAmp = ( kind == kPrecipSnowDendrite ) ? 0.55f : ( kind == kPrecipSnowPlate ? 0.42f : 0.25f );
		p.flutterPhaseRad += omega * dt;
		const float targetVx = airVx + swayAmp * pCos( p.flutterPhaseRad );
		const float targetVy = airVy + swayAmp * pSin( p.flutterPhaseRad * 0.73f + 0.5f );
		const float targetVz = airVz - vt * ( 1.0f - 0.14f * pSin( 2.0f * p.flutterPhaseRad ) );
		const float relax = 1.0f - pExp( -4.5f * dt );
		p.velX = pMix( p.velX, targetVx, relax );
		p.velY = pMix( p.velY, targetVy, relax );
		p.velZ = pMix( p.velZ, targetVz, relax );
	} else {
		// Rain, drizzle, sleet, freezing rain, ash, sand, pollen.
		float vt = gunnKinzerTerminalVelocityMps( p.diameterMm );
		if ( kind == kPrecipVolcanicAsh || kind == kPrecipPollen ) {
			vt = pMin( vt, 0.85f );
		} else if ( kind == kPrecipSand ) {
			vt = pMin( vt * 1.15f, 6.5f );
		}
		const float relax = 1.0f - pExp( -6.0f * dt );
		p.velX = pMix( p.velX, airVx, relax );
		p.velY = pMix( p.velY, airVy, relax );
		p.velZ = pMix( p.velZ, airVz - vt, relax );
		p.flutterPhaseRad += 2.0f * dt;
	}

	p.posX += p.velX * dt;
	p.posY += p.velY * dt;
	p.posZ += p.velZ * dt;
	p.ageLifeSec += dt;

	// Ground contact, hail bounce & kinetic impulse / splash deposit trigger.
	if ( p.posZ <= localGroundZ && p.velZ < 0.0f ) {
		const float vn = -p.velZ;
		const float impactSpeed = pLength3( PslF3{ p.velX, p.velY, p.velZ } );
		p.posZ = localGroundZ;

		// Capture pre-respawn ground impact telemetry before modifying or respawning p!
		outImpact.hitPosX = p.posX;
		outImpact.hitPosY = p.posY;
		outImpact.hitPosZ = localGroundZ;
		outImpact.hitDiameterMm = p.diameterMm;
		outImpact.hitSpeedMps = impactSpeed;
		outImpact.hitKind = kind;

		if ( isHail && ( flags & kPrecipFlagBounced ) == 0u ) {
			outImpact.hailImpulseNs = hailImpactImpulseNs( p.massKg, vn, step.hailRestitution );
			p.velZ = step.hailRestitution * vn;
			p.velX *= 0.65f;
			p.velY *= 0.65f;
			p.posZ = localGroundZ + 1.0e-3f;
			flags |= ( kPrecipFlagImpacted | kPrecipFlagBounced );
		} else {
			if ( kind == kPrecipRain || kind == kPrecipDrizzle || kind == kPrecipFreezingRain ) {
				const float rMm = 0.5f * p.diameterMm;
				// Volume in mL = (4/3)*pi*r_mm^3 * 1e-3 (since 1 mL = 1000 mm^3).
				outImpact.rainDepositMl = ( 4.0f / 3.0f ) * kPslPi * rMm * rMm * rMm * 1.0e-3f;
			} else if ( isHail ) {
				outImpact.hailImpulseNs = hailImpactImpulseNs( p.massKg, vn, step.hailRestitution * 0.5f );
			}
			flags |= kPrecipFlagImpacted;
			if ( ( step.flags & kPrecipStepFlagAutoRespawn ) != 0u ) {
				const uint32_t salt = static_cast<uint32_t>( pFloor( step.simTimeSec * 60.0f + 0.5f ) ) + 97u;
				p = spawnPrecipParticle( particleIdx, salt, step, phys );
				p.posZ = localGroundZ + step.precipCeilingM;
				return;
			}
			flags &= ~kPrecipFlagActive;
			p.velX = 0.0f;
			p.velY = 0.0f;
			p.velZ = 0.0f;
		}
	}

	p.streakLengthM = pLength3( PslF3{ p.velX, p.velY, p.velZ } ) * phys.shutterTimeSec;
	p.kindAndFlags = packPrecipKindAndFlags( kind, flags );
}

inline void advectPrecipParticle( ORRA_PSL_THREAD PrecipParticleGpu& p, uint32_t particleIdx,
								  float shelterExposure01, float localGroundZ, PrecipStepUniforms step,
								  PrecipPhysicsParamsGpu phys, ORRA_PSL_THREAD float& outHailImpulseNs,
								  ORRA_PSL_THREAD float& outRainDepositMl ) {
	PrecipImpactTelemetry impact;
	advectPrecipParticleWithTelemetry( p, particleIdx, shelterExposure01, localGroundZ, step, phys, impact );
	outHailImpulseNs = impact.hailImpulseNs;
	outRainDepositMl = impact.rainDepositMl;
}

// ----------------------------------------------------------------------------
// 2. Real-Time Deformable Snow, Wind-Drift Cornices, Glaze Ice & Melt Hydrology
// ----------------------------------------------------------------------------

// Portable nearest-cell sampler for shelter mask and terrain height grids (CPU == Metal).
inline float sampleSnowGridScalar( float worldX, float worldY, ORRA_PSL_DEV float* grid, uint32_t dimX,
								   uint32_t dimY, float originX, float originY, float cellSizeM,
								   float defaultValue ) {
	if ( dimX == 0u || dimY == 0u || cellSizeM <= 1.0e-5f ) {
		return defaultValue;
	}
	const int32_t cx = static_cast<int32_t>( psl_detail::pFloor( ( worldX - originX ) / cellSizeM ) );
	const int32_t cy = static_cast<int32_t>( psl_detail::pFloor( ( worldY - originY ) / cellSizeM ) );
	if ( cx < 0 || cy < 0 || cx >= static_cast<int32_t>( dimX ) || cy >= static_cast<int32_t>( dimY ) ) {
		return defaultValue;
	}
	return grid[static_cast<uint32_t>( cy ) * dimX + static_cast<uint32_t>( cx )];
}

// Physical footing friction from snow depth, compaction, meltwater slush & glaze/black-ice cover.
inline float computeSnowGlazeFootingFriction( SnowSurfaceCellGpu c, PrecipPhysicsParamsGpu phys ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	float baseFric = phys.bareGroundFriction;
	if ( c.snowDepthM > 1.0e-4f ) {
		const float snowCover = pSaturate( c.snowDepthM / 0.02f );
		const float compactFrac =
			pSaturate( ( c.snowDensityKgM3 - phys.freshSnowDensityKgM3 ) /
					   pMax( phys.compactedSnowDensityKgM3 - phys.freshSnowDensityKgM3, 1.0f ) );
		const float dryToCompact = pMix( phys.drySnowFriction, phys.wetSlushFriction + 0.06f,
										 0.5f * compactFrac );
		const float snowFric = pMix( dryToCompact, phys.wetSlushFriction, pSaturate( c.meltwaterFrac01 ) );
		baseFric = pMix( phys.bareGroundFriction, snowFric, snowCover );
	}
	if ( c.glazeIceMm > 1.0e-5f ) {
		const float coverScale = pMax( phys.glazeFullCoverMm, 0.05f );
		const float glazeCover = 1.0f - pExp( -c.glazeIceMm / coverScale );
		baseFric = pMix( baseFric, phys.blackIceFriction, glazeCover );
	}
	return pClamp( baseFric, 0.02f, 1.5f );
}

// Symmetric mass-conserving wind-drift face flux (m of snow column moved from cell A -> cell B).
// Positive return means snow moves from A to B; negative means from B to A.
inline float computeSnowWindDriftFluxM( SnowSurfaceCellGpu cellA, SnowSurfaceCellGpu cellB,
										float elevA, float elevB, float windNormalMps,
										float dtS, float cellSizeM, float driftRate,
										float windThresholdMps ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	const float speed = pAbs( windNormalMps );
	if ( speed <= windThresholdMps || dtS <= 0.0f || cellSizeM <= 1.0e-4f || driftRate <= 0.0f ) {
		return 0.0f;
	}
	const bool forward = ( windNormalMps > 0.0f );
	const SnowSurfaceCellGpu donor = forward ? cellA : cellB;
	const float donorElev = ( forward ? elevA : elevB ) + donor.snowDepthM;
	const float recvElev = ( forward ? elevB : elevA ) + ( forward ? cellB.snowDepthM : cellA.snowDepthM );

	// Only loose uncompacted snow erodes readily; glazed crust locks the snowpack.
	const float glazeLock = pExp( -donor.glazeIceMm * 2.5f );
	const float looseDepth = pMax( 0.0f, donor.snowDepthM - donor.compactedDepthM );
	if ( looseDepth <= 1.0e-5f ) {
		return 0.0f;
	}
	const float windExcess = speed - windThresholdMps;
	// Windward crests (donorElev > recvElev) erode faster and pile leeward cornices!
	const float leeDropSlope = pClamp( ( donorElev - recvElev ) / cellSizeM, -1.0f, 3.0f );
	const float crestBoost = 1.0f + pMax( 0.0f, leeDropSlope ) * 2.2f;
	const float fluxMag =
		pMin( looseDepth * 0.20f,
			  driftRate * 0.015f * windExcess * glazeLock * crestBoost * ( dtS / cellSizeM ) *
				  pMin( looseDepth, 0.5f ) );
	return forward ? fluxMag : -fluxMag;
}

// Single-cell snow accumulation, wind-drift cornice transport, glaze formation & PDD melt hydrology.
// outMeltwaterLitersPerM2 returns net runoff delta (> 0 from thaw, < 0 when refreezing liquid runoff into glaze).
inline SnowSurfaceCellGpu stepSnowCellAccumulateDriftMelt( uint32_t x, uint32_t y,
														   ORRA_PSL_DEV SnowSurfaceCellGpu* cellsIn,
														   ORRA_PSL_DEV float* shelterMask,
														   ORRA_PSL_DEV float* terrainHeight,
														   float availableRunoffLitersPerM2,
														   PrecipStepUniforms step,
														   PrecipPhysicsParamsGpu phys,
														   ORRA_PSL_THREAD float& outMeltwaterLitersPerM2 ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	outMeltwaterLitersPerM2 = 0.0f;
	const uint32_t dimX = step.snowGridDimX;
	const uint32_t dimY = step.snowGridDimY;
	const uint32_t idx = y * dimX + x;
	SnowSurfaceCellGpu c = cellsIn[idx];

	if ( step.dtS <= 0.0f || ( step.flags & kPrecipStepFlagDeformableSnow ) == 0u ) {
		return c;
	}

	const float dt = step.dtS;
	const float exposure = pSaturate( shelterMask[idx] );
	const float elevC = terrainHeight[idx];

	// 1. Symmetric conservative wind-drift transport (erodes windward crests, piles leeward cornices).
	if ( ( step.flags & kPrecipStepFlagWindDrift ) != 0u ) {
		float fluxW = 0.0f;
		float fluxE = 0.0f;
		float fluxS = 0.0f;
		float fluxN = 0.0f;
		float rhoW = c.snowDensityKgM3;
		float rhoE = c.snowDensityKgM3;
		float rhoS = c.snowDensityKgM3;
		float rhoN = c.snowDensityKgM3;

		if ( x > 0u ) {
			const uint32_t iW = y * dimX + ( x - 1u );
			const SnowSurfaceCellGpu cW = cellsIn[iW];
			rhoW = cW.snowDensityKgM3;
			fluxW = computeSnowWindDriftFluxM( cW, c, terrainHeight[iW], elevC, step.windX, dt,
											   step.snowCellSizeM, step.snowDriftTransportRate,
											   phys.snowDriftWindThresholdMps );
		}
		if ( x + 1u < dimX ) {
			const uint32_t iE = y * dimX + ( x + 1u );
			const SnowSurfaceCellGpu cE = cellsIn[iE];
			rhoE = cE.snowDensityKgM3;
			fluxE = computeSnowWindDriftFluxM( c, cE, elevC, terrainHeight[iE], step.windX, dt,
											   step.snowCellSizeM, step.snowDriftTransportRate,
											   phys.snowDriftWindThresholdMps );
		}
		if ( y > 0u ) {
			const uint32_t iS = ( y - 1u ) * dimX + x;
			const SnowSurfaceCellGpu cS = cellsIn[iS];
			rhoS = cS.snowDensityKgM3;
			fluxS = computeSnowWindDriftFluxM( cS, c, terrainHeight[iS], elevC, step.windY, dt,
											   step.snowCellSizeM, step.snowDriftTransportRate,
											   phys.snowDriftWindThresholdMps );
		}
		if ( y + 1u < dimY ) {
			const uint32_t iN = ( y + 1u ) * dimX + x;
			const SnowSurfaceCellGpu cN = cellsIn[iN];
			rhoN = cN.snowDensityKgM3;
			fluxN = computeSnowWindDriftFluxM( c, cN, elevC, terrainHeight[iN], step.windY, dt,
											   step.snowCellSizeM, step.snowDriftTransportRate,
											   phys.snowDriftWindThresholdMps );
		}

		const float inMass = pMax( fluxW, 0.0f ) * rhoW + pMax( -fluxE, 0.0f ) * rhoE +
							 pMax( fluxS, 0.0f ) * rhoS + pMax( -fluxN, 0.0f ) * rhoN;
		const float outDepth = pMax( -fluxW, 0.0f ) + pMax( fluxE, 0.0f ) +
							   pMax( -fluxS, 0.0f ) + pMax( fluxN, 0.0f );
		const float netDepth = ( fluxW - fluxE ) + ( fluxS - fluxN );
		const float curMass = c.snowDepthM * c.snowDensityKgM3;
		const float remainMass = pMax( 0.0f, curMass - outDepth * c.snowDensityKgM3 );
		const float newDepth = pClamp( c.snowDepthM + netDepth, 0.0f, phys.maxSnowDepthM );
		const float newMass = remainMass + inMass;
		c.snowDepthM = newDepth;
		if ( newDepth > 1.0e-5f ) {
			c.snowDensityKgM3 = pClamp( newMass / newDepth, 50.0f, phys.glazeIceDensityKgM3 );
		}
		c.compactedDepthM = pMin( c.compactedDepthM, c.snowDepthM );
	}

	// 2. Direct snowfall accumulation (water-equivalent mm/hr -> fresh snow column depth).
	if ( step.snowRateMmHr > 0.0f && exposure > 0.0f ) {
		const float tempC = step.temperatureK - kPslZeroCelsiusK;
		// Cold air deposits lighter powder (~50-100 kg/m^3); near-zero air deposits denser wet snow.
		const float thermalDensityBias = pClamp( 1.0f + 0.03f * ( tempC + 5.0f ), 0.55f, 1.85f );
		const float freshRho =
			pClamp( phys.freshSnowDensityKgM3 * thermalDensityBias, 50.0f, phys.compactedSnowDensityKgM3 );
		const float sweM = ( step.snowRateMmHr * 1.0e-3f / kPslSecondsPerHour ) * dt * exposure;
		const float addDepthM = sweM * ( kPslWaterDensityKgM3 / freshRho );
		const float oldMass = c.snowDepthM * c.snowDensityKgM3;
		const float newDepth = pClamp( c.snowDepthM + addDepthM, 0.0f, phys.maxSnowDepthM );
		const float actualAdd = pMax( 0.0f, newDepth - c.snowDepthM );
		if ( newDepth > 1.0e-6f ) {
			c.snowDensityKgM3 = ( oldMass + actualAdd * freshRho ) / newDepth;
		}
		c.snowDepthM = newDepth;
	}

	// 3. Freezing rain / supercooled rain glaze & black-ice formation (T <= 273.15 K).
	if ( ( step.flags & kPrecipStepFlagGlazeIce ) != 0u && step.temperatureK <= kPslZeroCelsiusK ) {
		const float supercooledRateMmHr =
			pMax( step.freezingRainRateMmHr, 0.0f ) + pMax( step.rainRateMmHr, 0.0f );
		if ( supercooledRateMmHr > 0.0f && exposure > 0.0f ) {
			// Water-equivalent mm converted to glaze ice thickness (density ratio 1000/917).
			const float waterMm = ( supercooledRateMmHr / kPslSecondsPerHour ) * dt * exposure;
			const float dGlazeMm = waterMm * ( kPslWaterDensityKgM3 / phys.glazeIceDensityKgM3 ) *
								   phys.glazeAccumScale;
			c.glazeIceMm += dGlazeMm;
		}
		// Refreeze existing surface meltwater into glaze crust below freezing (exact mass conservation:
		// deduct refrozen glaze mass cleanly from available liquid runoff pool).
		if ( c.meltwaterFrac01 > 1.0e-4f ) {
			// Exact continuous-time exponential refreeze fraction (invariant across tick rates & variable dt).
			const float refreezeRate =
				1.0f - pExp( -pMax( 0.0f, kPslZeroCelsiusK - step.temperatureK ) * 0.05f * dt );
			const float refrozenFrac = c.meltwaterFrac01 * refreezeRate;
			c.meltwaterFrac01 = pMax( 0.0f, c.meltwaterFrac01 - refrozenFrac );
			if ( availableRunoffLitersPerM2 > 1.0e-6f ) {
				const float iceMassPerMm = phys.glazeIceDensityKgM3 * 1.0e-3f;
				const float desiredGlazeMm = refrozenFrac * pMin( c.snowDepthM, 0.05f ) * 1000.0f * 0.15f;
				const float actualMassKgM2 = pMin( desiredGlazeMm * iceMassPerMm, availableRunoffLitersPerM2 );
				if ( actualMassKgM2 > 0.0f ) {
					c.glazeIceMm += actualMassKgM2 / iceMassPerMm;
					outMeltwaterLitersPerM2 -= actualMassKgM2;
				}
			}
		}
	}

	// 4. Positive Degree-Day (PDD) thermal melt hydrology (exact snow/ice mass -> liquid runoff conservation).
	if ( ( step.flags & kPrecipStepFlagMeltHydrology ) != 0u && step.temperatureK > kPslZeroCelsiusK ) {
		const float degAboveZero = step.temperatureK - kPslZeroCelsiusK;
		// Potential melt mass per square metre [kg/m^2 == L/m^2 == mm SWE].
		const float potMeltKgM2 =
			pMax( step.degreeDayMeltMmPerKDay, 0.0f ) * degAboveZero * ( dt / kPslSecondsPerDay );

		float remMeltKgM2 = potMeltKgM2;
		float totalMeltedKgM2 = 0.0f;

		// Melt surface glaze ice first (mass per m^2 = glazeIceMm * rho_ice * 1e-3).
		if ( c.glazeIceMm > 0.0f && remMeltKgM2 > 0.0f ) {
			const float iceMassPerMm = phys.glazeIceDensityKgM3 * 1.0e-3f;
			const float glazeMassKgM2 = c.glazeIceMm * iceMassPerMm;
			const float meltedGlaze = pMin( glazeMassKgM2, remMeltKgM2 );
			c.glazeIceMm = pMax( 0.0f, ( glazeMassKgM2 - meltedGlaze ) / iceMassPerMm );
			remMeltKgM2 -= meltedGlaze;
			totalMeltedKgM2 += meltedGlaze;
		}

		// Melt snowpack (mass per m^2 = snowDepthM * snowDensityKgM3).
		if ( c.snowDepthM > 0.0f && remMeltKgM2 > 0.0f ) {
			const float rho = pMax( c.snowDensityKgM3, 50.0f );
			const float snowMassKgM2 = c.snowDepthM * rho;
			const float meltedSnow = pMin( snowMassKgM2, remMeltKgM2 );
			const float newSnowMass = pMax( 0.0f, snowMassKgM2 - meltedSnow );
			c.snowDepthM = newSnowMass / rho;
			c.compactedDepthM = pMin( c.compactedDepthM, c.snowDepthM );
			c.displacedRimHeightM = pMin( c.displacedRimHeightM, c.snowDepthM );
			totalMeltedKgM2 += meltedSnow;
		}

		outMeltwaterLitersPerM2 = totalMeltedKgM2;
		if ( c.snowDepthM > 1.0e-4f && totalMeltedKgM2 > 0.0f ) {
			const float poreCapacityKgM2 = pMax( c.snowDepthM * 120.0f, 1.0f );
			c.meltwaterFrac01 = pSaturate( c.meltwaterFrac01 + totalMeltedKgM2 / poreCapacityKgM2 );
		} else if ( c.snowDepthM <= 1.0e-4f ) {
			c.meltwaterFrac01 = 0.0f;
		}
	}

	c.footingFriction = computeSnowGlazeFootingFriction( c, phys );
	return c;
}

// Single mass-conserving deformable snow stamp application (called per stamp via ping-pong buffers
// so overlapping stamps never read stale pre-excavation cellsIn and never double-count rim mass).
// Exact discrete stride-1 rim weight normalization guarantees machine-precision mass conservation.
inline SnowSurfaceCellGpu applySingleSnowDeformStampToCell( uint32_t x, uint32_t y,
															ORRA_PSL_DEV SnowSurfaceCellGpu* cellsIn,
															SnowDeformStampGpu st,
															PrecipStepUniforms step,
															PrecipPhysicsParamsGpu phys,
															ORRA_PSL_THREAD float& outMeltRunoffLitersPerM2 ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	outMeltRunoffLitersPerM2 = 0.0f;
	const uint32_t dimX = step.snowGridDimX;
	const uint32_t dimY = step.snowGridDimY;
	const uint32_t idx = y * dimX + x;
	SnowSurfaceCellGpu c = cellsIn[idx];

	if ( ( step.flags & kPrecipStepFlagDeformableSnow ) == 0u ) {
		return c;
	}

	const float cellSz = pMax( step.snowCellSizeM, 1.0e-4f );
	const float wx = step.snowOriginX + ( static_cast<float>( x ) + 0.5f ) * cellSz;
	const float wy = step.snowOriginY + ( static_cast<float>( y ) + 0.5f ) * cellSz;

	const float rIn = pMax( st.radiusM, cellSz * 0.5f );
	// Ensure rim annulus always spans at least one ring of neighbor cell centers even for sub-cell stamps.
	const float rOut = pMax( rIn * 1.65f, rIn + 1.15f * cellSz );
	const float dx = wx - st.posX;
	const float dy = wy - st.posY;
	const float dist = pSqrt( dx * dx + dy * dy );
	if ( dist >= rOut ) {
		return c;
	}

	const float rimFrac = pClamp(
		snowStampRimDisplaceRatio( st ) > 0.0f ? snowStampRimDisplaceRatio( st ) : phys.snowRimDisplaceRatio,
		0.0f, 0.92f );
	const float thermalK = pMax( snowStampThermalMeltPulseK( st ), 0.0f );

	if ( dist < rIn ) {
		// Check whether a degenerate grid-spanning stamp leaves zero rim cells on the grid.
		bool hasRimCell = true;
		const uint32_t minDim = ( dimX < dimY ) ? dimX : dimY;
		if ( rIn >= 0.45f * cellSz * static_cast<float>( minDim ) ) {
			hasRimCell = false;
			for ( uint32_t iy = 0u; iy < dimY && !hasRimCell; ++iy ) {
				const float ny = step.snowOriginY + ( static_cast<float>( iy ) + 0.5f ) * cellSz;
				const float ndy = ny - st.posY;
				for ( uint32_t ix = 0u; ix < dimX; ++ix ) {
					const float nx = step.snowOriginX + ( static_cast<float>( ix ) + 0.5f ) * cellSz;
					const float ndx = nx - st.posX;
					const float nd = pSqrt( ndx * ndx + ndy * ndy );
					if ( nd >= rIn && nd < rOut ) {
						const float tr = pSaturate( ( nd - rIn ) / pMax( rOut - rIn, 1.0e-5f ) );
						const float sr = pSin( kPslPi * tr );
						if ( sr * sr > 1.0e-6f ) {
							hasRimCell = true;
							break;
						}
					}
				}
			}
		}

		// Inner trench excavation + density compaction.
		const float u = dist / rIn;
		const float wIn = ( 1.0f - u * u ) * ( 1.0f - u * u );
		const float cutDepth = pMin( c.snowDepthM, pMax( st.depthM, 0.0f ) * wIn );
		if ( cutDepth > 1.0e-6f ) {
			const float rho0 = pMax( c.snowDensityKgM3, 50.0f );
			const float mass0 = c.snowDepthM * rho0;
			float hNew = pMax( 0.0f, c.snowDepthM - cutDepth );
			const float cutMass = cutDepth * rho0;
			const float maxFloorMass = hNew * phys.compactedSnowDensityKgM3;
			float floorMass = mass0;
			if ( hasRimCell ) {
				const float targetFloorMass = pMax( 0.0f, mass0 - rimFrac * cutMass );
				floorMass = pMin( maxFloorMass, targetFloorMass );
			} else {
				// No rim cells exist on grid: compact in-place without losing mass.
				const float minDepthForMass = mass0 / pMax( phys.compactedSnowDensityKgM3, rho0 );
				hNew = pMax( hNew, minDepthForMass );
				floorMass = mass0;
			}
			c.snowDepthM = hNew;
			if ( hNew > 1.0e-5f ) {
				c.snowDensityKgM3 = pClamp( floorMass / hNew, rho0, phys.compactedSnowDensityKgM3 );
			}
			c.compactedDepthM = pMin( c.snowDepthM, c.compactedDepthM + cutDepth );
			c.displacedRimHeightM = pMin( c.displacedRimHeightM, c.snowDepthM );
			// Crushing glaze crust inside impact footprint/blast crater fractures thin glaze.
			if ( ( st.flags & kSnowStampBlastCrater ) != 0u ) {
				c.glazeIceMm *= ( 1.0f - 0.85f * wIn );
			}
		}
		// Optional thermal melt pulse (blast crater / hot exhaust).
		if ( thermalK > 0.0f && c.snowDepthM > 1.0e-6f ) {
			const float meltKgM2 = pMin( c.snowDepthM * c.snowDensityKgM3,
										 thermalK * 0.04f * wIn );
			const float rho = pMax( c.snowDensityKgM3, 50.0f );
			c.snowDepthM = pMax( 0.0f, c.snowDepthM - meltKgM2 / rho );
			c.compactedDepthM = pMin( c.compactedDepthM, c.snowDepthM );
			c.displacedRimHeightM = pMin( c.displacedRimHeightM, c.snowDepthM );
			outMeltRunoffLitersPerM2 += meltKgM2;
			c.meltwaterFrac01 = pSaturate( c.meltwaterFrac01 + meltKgM2 / pMax( c.snowDepthM * 120.0f, 1.0f ) );
		}
	} else {
		// Outer displaced rim annulus [rIn, rOut]: gather exact discrete expelled snow mass from cellsIn
		// over every cell in the bounding box (stride = 1) so sum(wRimSelf / totalRimWeight) == 1.0 exactly.
		const float tRim = pSaturate( ( dist - rIn ) / pMax( rOut - rIn, 1.0e-5f ) );
		const float sRim = pSin( kPslPi * tRim );
		const float wRimSelf = sRim * sRim;
		if ( wRimSelf > 1.0e-6f ) {
			const int32_t cxS = static_cast<int32_t>( pFloor( ( st.posX - step.snowOriginX ) / cellSz ) );
			const int32_t cyS = static_cast<int32_t>( pFloor( ( st.posY - step.snowOriginY ) / cellSz ) );
			const int32_t spanCells = static_cast<int32_t>( pFloor( rOut / cellSz ) ) + 1;

			const int32_t minIx = ( cxS - spanCells ) > 0 ? ( cxS - spanCells ) : 0;
			const int32_t maxIx = ( cxS + spanCells ) < static_cast<int32_t>( dimX )
									  ? ( cxS + spanCells )
									  : ( static_cast<int32_t>( dimX ) - 1 );
			const int32_t minIy = ( cyS - spanCells ) > 0 ? ( cyS - spanCells ) : 0;
			const int32_t maxIy = ( cyS + spanCells ) < static_cast<int32_t>( dimY )
									  ? ( cyS + spanCells )
									  : ( static_cast<int32_t>( dimY ) - 1 );

			float totalExpelledMassKgM2 = 0.0f;
			float totalRimWeight = 0.0f;
			float expelledDepthWeightedRho = 0.0f;
			float expelledMassWeight = 0.0f;

			for ( int32_t iy = minIy; iy <= maxIy; ++iy ) {
				const float ny = step.snowOriginY + ( static_cast<float>( iy ) + 0.5f ) * cellSz;
				const float ndy = ny - st.posY;
				for ( int32_t ix = minIx; ix <= maxIx; ++ix ) {
					const float nx = step.snowOriginX + ( static_cast<float>( ix ) + 0.5f ) * cellSz;
					const float ndx = nx - st.posX;
					const float nd = pSqrt( ndx * ndx + ndy * ndy );
					if ( nd < rIn ) {
						const SnowSurfaceCellGpu src =
							cellsIn[static_cast<uint32_t>( iy ) * dimX + static_cast<uint32_t>( ix )];
						const float u = nd / rIn;
						const float wIn = ( 1.0f - u * u ) * ( 1.0f - u * u );
						const float cutDepth = pMin( src.snowDepthM, pMax( st.depthM, 0.0f ) * wIn );
						if ( cutDepth > 1.0e-6f ) {
							const float rho0 = pMax( src.snowDensityKgM3, 50.0f );
							const float mass0 = src.snowDepthM * rho0;
							const float hNew = pMax( 0.0f, src.snowDepthM - cutDepth );
							const float cutMass = cutDepth * rho0;
							const float floorMass =
								pMin( hNew * phys.compactedSnowDensityKgM3,
									  pMax( 0.0f, mass0 - rimFrac * cutMass ) );
							const float expelled = pMax( 0.0f, mass0 - floorMass );
							totalExpelledMassKgM2 += expelled;
							expelledDepthWeightedRho += expelled * rho0;
							expelledMassWeight += expelled;
						}
					} else if ( nd < rOut ) {
						const float tr = pSaturate( ( nd - rIn ) / pMax( rOut - rIn, 1.0e-5f ) );
						const float sr = pSin( kPslPi * tr );
						totalRimWeight += sr * sr;
					}
				}
			}

			if ( totalExpelledMassKgM2 > 1.0e-6f && totalRimWeight > 1.0e-6f ) {
				const float addMassKgM2 = totalExpelledMassKgM2 * ( wRimSelf / totalRimWeight );
				const float rimRho =
					expelledMassWeight > 1.0e-6f
						? pClamp( ( expelledDepthWeightedRho / expelledMassWeight ) * 1.12f,
								  phys.freshSnowDensityKgM3, phys.compactedSnowDensityKgM3 )
						: phys.freshSnowDensityKgM3;
				const float addDepthM = addMassKgM2 / rimRho;
				const float oldDepth = c.snowDepthM;
				const float curMass = oldDepth * c.snowDensityKgM3;
				const float newDepth = pClamp( oldDepth + addDepthM, 0.0f, phys.maxSnowDepthM );
				const float actualAddDepthM = pMax( 0.0f, newDepth - oldDepth );
				if ( newDepth > 1.0e-6f ) {
					c.snowDensityKgM3 =
						pClamp( ( curMass + addMassKgM2 ) / newDepth, 50.0f, phys.glazeIceDensityKgM3 );
				}
				c.snowDepthM = newDepth;
				c.displacedRimHeightM = pMin( newDepth, c.displacedRimHeightM + actualAddDepthM );
			}
		}
	}

	c.footingFriction = computeSnowGlazeFootingFriction( c, phys );
	return c;
}

// Convenience single-stamp entry point matching stamp[0] when step.stampCount >= 1.
inline SnowSurfaceCellGpu applySnowDeformStampsToCell( uint32_t x, uint32_t y,
													   ORRA_PSL_DEV SnowSurfaceCellGpu* cellsIn,
													   ORRA_PSL_DEV SnowDeformStampGpu* stamps,
													   PrecipStepUniforms step,
													   PrecipPhysicsParamsGpu phys,
													   ORRA_PSL_THREAD float& outMeltRunoffLitersPerM2 ) {
	if ( step.stampCount == 0u || ( step.flags & kPrecipStepFlagDeformableSnow ) == 0u ) {
		outMeltRunoffLitersPerM2 = 0.0f;
		return cellsIn[y * step.snowGridDimX + x];
	}
	return applySingleSnowDeformStampToCell( x, y, cellsIn, stamps[0], step, phys, outMeltRunoffLitersPerM2 );
}

// ----------------------------------------------------------------------------
// 3. Camera-Lens Raindrops, Bond-Number Pinning, Frost & Thin-Lens Refraction
// ----------------------------------------------------------------------------

// Dimensionless Bond number Bo = (rho_w * g_parallel * r^2) / gamma for contact-angle hysteresis pinning.
inline float lensDropletBondNumber( float radiusMm, float gravityParallelMps2 ) {
	const float rM = psl_detail::pMax( radiusMm, 0.0f ) * 1.0e-3f;
	const float g = psl_detail::pMax( gravityParallelMps2, 0.0f );
	return ( kPslWaterDensityKgM3 * g * rM * rM ) / kPslWaterSurfaceTensionNpm;
}

// Strict total order for deterministic race-free droplet merge ownership:
// strictly larger volume wins; exact ties break to smaller index.
inline bool lensDropletHigherPriority( float volA, uint32_t idxA, float volB, uint32_t idxB ) {
	return ( volA > volB ) || ( volA == volB && idxA < idxB );
}

inline bool lensDropletClearedByWiper( LensDropletGpu d, PrecipStepUniforms step ) {
	if ( step.wiperPhase01 >= 0.0f && step.wiperPhase01 <= 1.0f ) {
		return psl_detail::pAbs( d.uvX - step.wiperPhase01 ) <= psl_detail::pMax( step.wiperHalfWidth01, 0.005f );
	}
	return false;
}

inline bool lensDropletMergeCandidate( LensDropletGpu d, PrecipStepUniforms step ) {
	return ( d.volumeUl > 1.0e-6f ) && ( d.radiusMm > 1.0e-4f ) && ( d.frostFrac01 < 0.75f ) &&
		   !lensDropletClearedByWiper( d, step );
}

// Returns the unique highest-priority overlapping mergeable neighbor strictly beating k,
// or k itself if k has no higher-priority overlapping neighbor (k is a merge sink).
inline uint32_t lensDropletUniqueOwner( uint32_t k, ORRA_PSL_DEV LensDropletGpu* dropletsIn,
										PrecipStepUniforms step, float lensSpanMm ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	const LensDropletGpu dk = dropletsIn[k];
	if ( !lensDropletMergeCandidate( dk, step ) ) {
		return k;
	}
	const float rkUv = dk.radiusMm / lensSpanMm;
	uint32_t bestIdx = k;
	float bestVol = dk.volumeUl;
	for ( uint32_t m = 0u; m < step.lensDropletCount; ++m ) {
		if ( m == k ) {
			continue;
		}
		const LensDropletGpu dm = dropletsIn[m];
		if ( !lensDropletMergeCandidate( dm, step ) ) {
			continue;
		}
		const float rmUv = dm.radiusMm / lensSpanMm;
		const float du = dm.uvX - dk.uvX;
		const float dv = dm.uvY - dk.uvY;
		const float dist = pSqrt( du * du + dv * dv );
		if ( dist < ( rkUv + rmUv ) * 0.95f ) {
			if ( lensDropletHigherPriority( dm.volumeUl, m, bestVol, bestIdx ) ) {
				bestIdx = m;
				bestVol = dm.volumeUl;
			}
		}
	}
	return bestIdx;
}

// Deterministic race-free camera-lens droplet advection, exact single-owner volume-conserving
// collision merging (depth-1 star decomposition), frost & wiper pass.
inline LensDropletGpu advectAndMergeLensDroplet( uint32_t gid, ORRA_PSL_DEV LensDropletGpu* dropletsIn,
												 PrecipStepUniforms step, PrecipPhysicsParamsGpu phys ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	LensDropletGpu d = dropletsIn[gid];
	if ( step.dtS <= 0.0f || ( step.flags & kPrecipStepFlagLensDroplets ) == 0u ) {
		return d;
	}
	if ( d.volumeUl <= 1.0e-6f || d.radiusMm <= 1.0e-4f ) {
		d.volumeUl = 0.0f;
		d.radiusMm = 0.0f;
		setLensDropletVelocityUv( d, 0.0f, 0.0f );
		return d;
	}

	// 1. Optional wiper sweep clearing (blade centered at wiperPhase01 across UV X).
	if ( lensDropletClearedByWiper( d, step ) ) {
		d.volumeUl = 0.0f;
		d.radiusMm = 0.0f;
		d.frostFrac01 = 0.0f;
		setLensDropletVelocityUv( d, 0.0f, 0.0f );
		setLensDropletPinAndTrail( d, lensDropletPinningThreshold( d ), 0.0f );
		return d;
	}

	// 2. Exact single-owner / pointer-jump overlap merge against dropletsIn:
	//    - Strict total order: (vj > vi) || (vj == vi && j < i).
	//    - A droplet j is absorbed into i ONLY when i = owner(j) != j AND owner(i) == i
	//      (i has no higher-priority overlapping neighbor of its own).
	//    - This partitions merges into disjoint depth-1 stars -> exact volume conservation on
	//      pairs, near-equal volumes, stars, and multi-hop chains!
	const float lensSpanMm = pMax( phys.lensSpanMm, 5.0f );
	const float myRadiusUv = d.radiusMm / lensSpanMm;
	PslF2 myVel = lensDropletVelocityUv( d );
	float mergedVol = d.volumeUl;
	float weightedU = d.uvX * d.volumeUl;
	float weightedV = d.uvY * d.volumeUl;
	float weightedVelU = myVel.x * d.volumeUl;
	float weightedVelV = myVel.y * d.volumeUl;
	float weightedFrost = d.frostFrac01 * d.volumeUl;

	if ( d.frostFrac01 < 0.75f ) {
		const uint32_t myOwner = lensDropletUniqueOwner( gid, dropletsIn, step, lensSpanMm );
		if ( myOwner != gid ) {
			// Check whether myOwner is itself a sink (not being absorbed by a higher-priority neighbor).
			const uint32_t ownerOfOwner = lensDropletUniqueOwner( myOwner, dropletsIn, step, lensSpanMm );
			if ( ownerOfOwner == myOwner ) {
				// Absorbed into unique sink myOwner.
				d.volumeUl = 0.0f;
				d.radiusMm = 0.0f;
				setLensDropletVelocityUv( d, 0.0f, 0.0f );
				return d;
			}
		} else {
			// gid is a local-maximum sink: absorb every overlapping neighbor j whose unique owner is gid.
			for ( uint32_t j = 0u; j < step.lensDropletCount; ++j ) {
				if ( j == gid ) {
					continue;
				}
				const LensDropletGpu other = dropletsIn[j];
				if ( !lensDropletMergeCandidate( other, step ) ) {
					continue;
				}
				const float otherRadiusUv = other.radiusMm / lensSpanMm;
				const float du = other.uvX - d.uvX;
				const float dv = other.uvY - d.uvY;
				const float dist = pSqrt( du * du + dv * dv );
				if ( dist < ( myRadiusUv + otherRadiusUv ) * 0.95f ) {
					if ( lensDropletUniqueOwner( j, dropletsIn, step, lensSpanMm ) == gid ) {
						const PslF2 oVel = lensDropletVelocityUv( other );
						mergedVol += other.volumeUl;
						weightedU += other.uvX * other.volumeUl;
						weightedV += other.uvY * other.volumeUl;
						weightedVelU += oVel.x * other.volumeUl;
						weightedVelV += oVel.y * other.volumeUl;
						weightedFrost += other.frostFrac01 * other.volumeUl;
					}
				}
			}
		}
	}

	if ( mergedVol > d.volumeUl ) {
		const float invV = 1.0f / mergedVol;
		d.uvX = weightedU * invV;
		d.uvY = weightedV * invV;
		myVel = PslF2{ weightedVelU * invV, weightedVelV * invV };
		d.frostFrac01 = pSaturate( weightedFrost * invV );
		d.volumeUl = mergedVol;
		d.radiusMm = pPowPos( ( 3.0f * d.volumeUl ) / ( 2.0f * kPslPi ), 1.0f / 3.0f );
	}

	const float dt = step.dtS;
	d.ageSec += dt;

	// 3. Frost crystal growth below 273.15 K (and thawing above 273.15 K).
	if ( step.temperatureK < kPslZeroCelsiusK ) {
		const float subZeroK = kPslZeroCelsiusK - step.temperatureK;
		d.frostFrac01 = pSaturate( d.frostFrac01 + subZeroK * phys.lensFrostRatePerKS * dt );
	} else if ( step.temperatureK > kPslZeroCelsiusK && d.frostFrac01 > 0.0f ) {
		const float aboveZeroK = step.temperatureK - kPslZeroCelsiusK;
		d.frostFrac01 = pMax( 0.0f, d.frostFrac01 - aboveZeroK * phys.lensFrostRatePerKS * 1.5f * dt );
	}

	// 4. Evaporation in dry / warm air.
	if ( step.temperatureK > kPslZeroCelsiusK && step.relativeHumidity01 < 0.99f && d.frostFrac01 < 0.5f ) {
		const float tempBoost = 1.0f + 0.04f * ( step.temperatureK - kPslZeroCelsiusK );
		const float dryFactor = pSaturate( 1.0f - step.relativeHumidity01 );
		const float evapUl =
			phys.lensEvapRateUlPerS * dryFactor * tempBoost * ( d.radiusMm * d.radiusMm ) * dt;
		d.volumeUl = pMax( 0.0f, d.volumeUl - evapUl );
		if ( d.volumeUl <= 1.0e-6f ) {
			d.volumeUl = 0.0f;
			d.radiusMm = 0.0f;
			setLensDropletVelocityUv( d, 0.0f, 0.0f );
			return d;
		}
		d.radiusMm = pPowPos( ( 3.0f * d.volumeUl ) / ( 2.0f * kPslPi ), 1.0f / 3.0f );
	}

	// 5. Contact-angle hysteresis Bond-number pinning vs downward sliding + wet trail.
	const float gMag = pSqrt( step.lensGravityU * step.lensGravityU + step.lensGravityV * step.lensGravityV );
	const float bond = lensDropletBondNumber( d.radiusMm, gMag );
	const float basePin = lensDropletPinningThreshold( d ) > 1.0e-5f ? lensDropletPinningThreshold( d )
																	 : phys.lensBondThreshold;
	const float effPin = basePin * ( 1.0f + 12.0f * d.frostFrac01 );
	float trailUv = lensDropletTrailLengthUv( d );

	if ( bond > effPin && gMag > 1.0e-4f ) {
		const float excessFrac = ( bond - effPin ) / pMax( bond, 1.0e-5f );
		// Convert physical m/s^2 gravity projection to UV/s^2 across lens span.
		const float mToUv = 1000.0f / lensSpanMm;
		const float accScale = 0.025f * excessFrac * mToUv;
		const float dragDecay = pExp( -phys.lensSlideDragPerS * dt );
		myVel.x = myVel.x * dragDecay + step.lensGravityU * accScale * dt;
		myVel.y = myVel.y * dragDecay + step.lensGravityV * accScale * dt;

		const float du = myVel.x * dt;
		const float dv = myVel.y * dt;
		d.uvX += du;
		d.uvY += dv;
		const float stepDistUv = pSqrt( du * du + dv * dv );
		trailUv = pSaturate( trailUv + stepDistUv );
		// Wet trail leaves microscopic film behind while preserving bulk drop volume.
		const float trailLoss = pMin( d.volumeUl * 0.02f, stepDistUv * 0.25f );
		d.volumeUl = pMax( 0.0f, d.volumeUl - trailLoss );
		d.radiusMm = pPowPos( ( 3.0f * d.volumeUl ) / ( 2.0f * kPslPi ), 1.0f / 3.0f );
	} else {
		myVel.x = 0.0f;
		myVel.y = 0.0f;
		// Wet trails gradually dry out when droplet stops sliding.
		trailUv = pMax( 0.0f, trailUv - 0.08f * dt * pSaturate( 1.0f - step.relativeHumidity01 ) );
	}

	// Droplets sliding completely off lens edges deactivate cleanly.
	if ( d.uvX < -0.05f || d.uvX > 1.05f || d.uvY < -0.05f || d.uvY > 1.05f ) {
		d.volumeUl = 0.0f;
		d.radiusMm = 0.0f;
		myVel = PslF2{ 0.0f, 0.0f };
		trailUv = 0.0f;
	}

	setLensDropletVelocityUv( d, myVel.x, myVel.y );
	setLensDropletPinAndTrail( d, basePin, trailUv );
	return d;
}

// Thin-lens spherical-cap refractive normal & magnification UV offset for Metal post-processing.
inline LensDropletRefractionSample evalLensDropletRefraction( PslF2 sampleUv, LensDropletGpu d,
															  float lensAspect, float lensSpanMm,
															  float waterIor ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	LensDropletRefractionSample out;
	out.uvOffsetX = 0.0f;
	out.uvOffsetY = 0.0f;
	out.normalX = 0.0f;
	out.normalY = 0.0f;
	out.normalZ = 1.0f;
	out.fresnel01 = 0.0f;
	out.frostRoughness01 = 0.0f;
	out.coverageMask01 = 0.0f;

	if ( d.radiusMm <= 1.0e-4f || d.volumeUl <= 1.0e-6f ) {
		return out;
	}
	const float span = pMax( lensSpanMm, 5.0f );
	const float radV = d.radiusMm / span;
	const float radU = radV / pMax( lensAspect, 0.25f );
	const float lx = ( sampleUv.x - d.uvX ) / pMax( radU, 1.0e-5f );
	const float ly = ( sampleUv.y - d.uvY ) / pMax( radV, 1.0e-5f );
	const float r2 = lx * lx + ly * ly;
	if ( r2 >= 1.0f ) {
		return out;
	}

	const float r = pSqrt( r2 );
	const float kCap = 0.85f;
	const float nx = lx * kCap;
	const float ny = ly * kCap;
	const float nz = pSqrt( pMax( 0.04f, 1.0f - nx * nx - ny * ny ) );

	// Snell refraction through convex water cap (inverts/magnifies distant background).
	const float n = pMax( waterIor, 1.01f );
	const float eta = 1.0f / n;
	const float refractGain = ( 1.0f - eta ) * ( 1.0f - 0.65f * d.frostFrac01 );
	out.uvOffsetX = -nx * radU * refractGain * 2.2f;
	out.uvOffsetY = -ny * radV * refractGain * 2.2f;
	out.normalX = nx;
	out.normalY = ny;
	out.normalZ = nz;

	const float r0 = ( ( n - 1.0f ) / ( n + 1.0f ) ) * ( ( n - 1.0f ) / ( n + 1.0f ) );
	const float oneMinusNz = pSaturate( 1.0f - nz );
	const float p5 = oneMinusNz * oneMinusNz * oneMinusNz * oneMinusNz * oneMinusNz;
	out.fresnel01 = r0 + ( 1.0f - r0 ) * p5;
	out.frostRoughness01 = pSaturate( 0.02f + 0.78f * d.frostFrac01 );
	out.coverageMask01 = pSmoothstep( 1.0f, 0.88f, r );
	return out;
}

// ----------------------------------------------------------------------------
// 4. Physical Atmospheric Optics (CPU == Metal Exact Spectral Evaluation)
// ----------------------------------------------------------------------------

// Daimon & Masumura (2007) 4-term Sellmeier dispersion for liquid water n(lambda).
inline float waterRefractiveIndexSellmeier( float lambdaNm ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float lUm = psl_detail::pClamp( lambdaNm, 300.0f, 1200.0f ) * 1.0e-3f;
	const float l2 = lUm * lUm;
	const float n2m1 = ( 0.5684027565f * l2 ) / ( l2 - 0.005101829712f ) +
					   ( 0.1726177391f * l2 ) / ( l2 - 0.01821153936f ) +
					   ( 0.02086189578f * l2 ) / ( l2 - 0.02620722293f ) +
					   ( 0.1130748688f * l2 ) / ( l2 - 10.69792721f );
	return psl_detail::pSqrt( 1.0f + n2m1 );
}

// Warren & Brandt (2008) dispersion for hexagonal ice Ih n_ice(lambda).
inline float iceRefractiveIndexCauchy( float lambdaNm ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float lUm = psl_detail::pClamp( lambdaNm, 300.0f, 1200.0f ) * 1.0e-3f;
	return 1.3017f + 0.00265f / ( lUm * lUm );
}

// Descartes rainbow caustic angle (radians from antisolar point) and Airy curvature parameter h_k.
// orderK = 1: primary rainbow (1 internal reflection, ~42.3 deg red .. ~40.8 deg violet).
// orderK = 2: secondary rainbow (2 internal reflections, ~50.4 deg red .. ~53.2 deg violet).
inline void descartesRainbowCaustic( float waterIor, uint32_t orderK,
									 ORRA_PSL_THREAD float& outThetaRad,
									 ORRA_PSL_THREAD float& outCurvatureH ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	const float n = pMax( waterIor, 1.01f );
	const float n2 = n * n;
	if ( orderK == 1u ) {
		const float sinI = pSqrt( pMax( ( 4.0f - n2 ) / 3.0f, 1.0e-6f ) );
		const float cosI = pSqrt( pMax( ( n2 - 1.0f ) / 3.0f, 1.0e-6f ) );
		const float iRad = pAsin( sinI );
		const float rRad = pAsin( sinI / n );
		outThetaRad = 4.0f * rRad - 2.0f * iRad;
		outCurvatureH = ( 3.0f * sinI ) / ( 4.0f * cosI * cosI * cosI );
	} else {
		const float sinI = pSqrt( pMax( ( 9.0f - n2 ) / 8.0f, 1.0e-6f ) );
		const float cosI = pSqrt( pMax( ( n2 - 1.0f ) / 8.0f, 1.0e-6f ) );
		const float iRad = pAsin( sinI );
		const float rRad = pAsin( sinI / n );
		outThetaRad = kPslPi - ( 6.0f * rRad - 2.0f * iRad );
		outCurvatureH = ( 8.0f * sinI ) / ( 9.0f * cosI * cosI * cosI );
	}
}

// Smooth normalized Airy rainbow intensity Ai^2(-u) / Ai_max^2 convolved with the finite
// solar angular disc (sigmaU = airyScale * sigma_sun_rad):
//   - u < 0 decays exponentially into Alexander's dark band.
//   - Principal peak (u <= 1.8) remains at full caustic strength.
//   - Supernumerary interference fringes (u > 1.8) oscillate as 0.5 * env^2 * (1 + V(u, sigmaU) * sin(2*zeta)),
//     where solar-disc visibility V = exp(-2 * u * sigmaU^2) preserves vivid wide fringes on small drops
//     and naturally washes out tightly spaced fringes on large drops while retaining the lit interior envelope.
inline float evalAiryRainbowIntensityConvolved( float u, float supernumeraryStrength, float sigmaU ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	if ( u <= 0.0f ) {
		const float z = -u;
		const float ai = 0.355028f * pPowPos( 1.0f + 1.2586f * z, -0.25f ) *
						 pExp( -( 2.0f / 3.0f ) * z * pSqrt( z ) );
		return ( ai * ai ) * ( 1.0f / 0.229f );
	}
	const float zeta = ( 2.0f / 3.0f ) * u * pSqrt( u );
	const float env = 0.5641896f * pPowPos( u * u + 2.536f, -0.125f );
	const float s = pSin( zeta + 0.78539816f );
	const float aiSq = ( env * s ) * ( env * s ) * ( 1.0f / 0.229f );

	// Principal peak (u <= 1.8) stays full strength; supernumerary fringes (u > 1.8) convolve with solar disc.
	if ( u <= 1.8f ) {
		return aiSq;
	}
	const float supFade = pSmoothstep( 1.8f, 2.35f, u );
	const float safeSigma = pMax( sigmaU, 0.0f );
	const float visibility = pExp( -2.0f * u * safeSigma * safeSigma );
	const float envSqNorm = ( env * env ) * ( 1.0f / 0.229f );
	const float angFade = pExp( -0.12f * ( u - 1.8f ) );
	const float convolved =
		0.5f * envSqNorm * ( 1.0f + visibility * pSin( 2.0f * zeta ) ) * pSaturate( supernumeraryStrength ) * angFade;
	return pMix( aiSq, convolved, supFade );
}

inline float evalAiryRainbowIntensity( float u, float supernumeraryStrength ) {
	return evalAiryRainbowIntensityConvolved( u, supernumeraryStrength, 0.35f );
}

// Monochromatic spectral rainbow intensity for wavelength lambdaNm at antisolar angle thetaAntiRad.
inline float evalRainbowSpectralAtWavelength( float thetaAntiRad, float lambdaNm, float dropRadiusMm,
											  uint32_t orderK, float supernumeraryStrength ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	const float n = waterRefractiveIndexSellmeier( lambdaNm );
	float thetaDescartes = 0.0f;
	float hCurv = 4.95f;
	descartesRainbowCaustic( n, orderK, thetaDescartes, hCurv );

	const float rUm = pMax( dropRadiusMm, 0.05f ) * 1000.0f;
	const float lamUm = pMax( lambdaNm, 380.0f ) * 1.0e-3f;
	const float sizeParam = ( kPslTwoPi * rUm ) / lamUm;
	const float airyScale = pPowPos( sizeParam, 2.0f / 3.0f ) / pPowPos( pMax( hCurv, 0.1f ), 1.0f / 3.0f );

	// Primary bow lit side is inside (theta < thetaDescartes); secondary lit side is outside (theta > thetaDescartes).
	const float deltaRad = ( orderK == 1u ) ? ( thetaDescartes - thetaAntiRad )
											: ( thetaAntiRad - thetaDescartes );
	const float u = deltaRad * airyScale;
	// Solar-disc Gaussian half-width (~0.126 deg = 0.0022 rad) mapped into Airy u-space.
	const float sigmaU = airyScale * 0.0022f;
	return evalAiryRainbowIntensityConvolved( u, supernumeraryStrength, sigmaU );
}

// Hexagonal prism minimum deviation angle D_min(alpha, n) = 2*asin(n * sin(alpha/2)) - alpha.
inline float hexagonalPrismMinDeviationRad( float apexAngleRad, float iceIor ) {
	ORRA_PSL_NO_FP_CONTRACT
	const float arg = iceIor * psl_detail::pSin( 0.5f * apexAngleRad );
	if ( arg >= 0.9995f ) {
		return kPslPi;
	}
	return 2.0f * psl_detail::pAsin( arg ) - apexAngleRad;
}

// Interpolates user-configured 4-band spectral weights at wavelength lambdaNm.
inline float sampleConfiguredSpectralWeight( float lambdaNm, AtmosphericOpticsUniforms u ) {
	if ( lambdaNm >= u.lambda0Nm ) {
		return u.weight0;
	}
	if ( lambdaNm >= u.lambda1Nm ) {
		const float t = ( lambdaNm - u.lambda1Nm ) / psl_detail::pMax( u.lambda0Nm - u.lambda1Nm, 1.0f );
		return psl_detail::pMix( u.weight1, u.weight0, t );
	}
	if ( lambdaNm >= u.lambda2Nm ) {
		const float t = ( lambdaNm - u.lambda2Nm ) / psl_detail::pMax( u.lambda1Nm - u.lambda2Nm, 1.0f );
		return psl_detail::pMix( u.weight2, u.weight1, t );
	}
	if ( lambdaNm >= u.lambda3Nm ) {
		const float t = ( lambdaNm - u.lambda3Nm ) / psl_detail::pMax( u.lambda2Nm - u.lambda3Nm, 1.0f );
		return psl_detail::pMix( u.weight3, u.weight2, t );
	}
	return u.weight3;
}

// Complete physical atmospheric optics evaluation (CPU == Metal exact):
//   - Primary & secondary Airy-Sellmeier spectral rainbows + supernumerary fringes
//   - Alexander's dark band sky modulation factor
//   - 22 deg & 46 deg hexagonal ice-crystal halos
//   - Sun dogs (parhelia) via Bravais effective refractive index at solar elevation
//   - Vertical light pillars from specular reflection off horizontal ice plates
inline AtmosphericOpticsSampleGpu evalAtmosphericOptics( PslF3 viewDir, float skyTransmittance01,
														 AtmosphericOpticsUniforms u ) {
	ORRA_PSL_NO_FP_CONTRACT
	using namespace psl_detail;
	AtmosphericOpticsSampleGpu out;
	out.rainbowR = 0.0f;
	out.rainbowG = 0.0f;
	out.rainbowB = 0.0f;
	out.alexanderBandFactor = 1.0f;
	out.iceOpticsR = 0.0f;
	out.iceOpticsG = 0.0f;
	out.iceOpticsB = 0.0f;
	out.supernumeraryMod01 = 0.0f;

	const PslF3 vDir = pNormalize3( viewDir, PslF3{ 0.0f, -1.0f, 0.0f } );
	const PslF3 sDir = pNormalize3( PslF3{ u.sunDirX, u.sunDirY, u.sunDirZ }, PslF3{ 0.0f, 0.8660254f, 0.5f } );
	const PslF3 antiSun = PslF3{ -sDir.x, -sDir.y, -sDir.z };

	const float thetaSunRad = pAngleBetweenUnit3( vDir, sDir );
	const float thetaAntiRad = pAngleBetweenUnit3( vDir, antiSun );
	const float thetaSunDeg = thetaSunRad * kPslRadToDeg;
	const float thetaAntiDeg = thetaAntiRad * kPslRadToDeg;
	const float trans = pSaturate( skyTransmittance01 );

	// 1. Alexander's dark band (42.5..50.5 deg antisolar band lacks 1-bounce & 2-bounce rays).
	if ( ( u.opticsFlags & kOpticsFlagAlexanderBand ) != 0u && u.rainDensity01 > 0.0f ) {
		const float rainScale = pMin( u.rainDensity01, 2.0f );
		const float insidePrimary = 1.0f - pSmoothstep( 40.5f, 42.6f, thetaAntiDeg );
		const float outsideSecondary = pSmoothstep( 50.2f, 53.2f, thetaAntiDeg );
		const float inDarkBand =
			pSmoothstep( 42.2f, 44.2f, thetaAntiDeg ) * ( 1.0f - pSmoothstep( 49.0f, 51.2f, thetaAntiDeg ) );
		const float delta =
			( 0.22f * insidePrimary + 0.08f * outsideSecondary - u.alexanderDarkBandStrength * inDarkBand ) *
			rainScale * trans;
		out.alexanderBandFactor = pClamp( 1.0f + delta, 0.25f, 1.5f );
	}

	// Precompute solar & view spherical coordinates for parhelia and vertical light pillars.
	const float elevSunRad = pAsin( pClamp( sDir.z, -1.0f, 1.0f ) );
	const float elevViewRad = pAsin( pClamp( vDir.z, -1.0f, 1.0f ) );
	const float deltaElevDeg = ( elevViewRad - elevSunRad ) * kPslRadToDeg;

	const float sHorizLen = pSqrt( sDir.x * sDir.x + sDir.y * sDir.y );
	const float vHorizLen = pSqrt( vDir.x * vDir.x + vDir.y * vDir.y );
	float deltaAzRad = 0.0f;
	if ( sHorizLen > 1.0e-5f && vHorizLen > 1.0e-5f ) {
		const float cosAz =
			pClamp( ( sDir.x * vDir.x + sDir.y * vDir.y ) / ( sHorizLen * vHorizLen ), -1.0f, 1.0f );
		const float sinAz =
			pAbs( ( sDir.x * vDir.y - sDir.y * vDir.x ) / ( sHorizLen * vHorizLen ) );
		deltaAzRad = pAtan2( sinAz, cosAz );
	}
	const float deltaAzDeg = deltaAzRad * kPslRadToDeg;

	// 16-bin spectral quadrature across [400..700] nm -> CIE 1931 XYZ -> Linear sRGB.
	const float dLambdaNm = 300.0f / 16.0f;
	PslF3 rainbowXyz{ 0.0f, 0.0f, 0.0f };
	PslF3 iceXyz{ 0.0f, 0.0f, 0.0f };

	const bool doRain = ( u.rainDensity01 > 1.0e-5f ) &&
						( ( u.opticsFlags & ( kOpticsFlagPrimaryRainbow | kOpticsFlagSecondaryRainbow ) ) != 0u ) &&
						( thetaAntiDeg > 32.0f && thetaAntiDeg < 60.0f );
	const bool doIce = ( u.iceCrystalDensity01 > 1.0e-5f ) &&
					   ( ( u.opticsFlags &
						   ( kOpticsFlagHalo22 | kOpticsFlagHalo46 | kOpticsFlagParhelia | kOpticsFlagLightPillar ) ) !=
						 0u );

	const float supStrength =
		( ( u.opticsFlags & kOpticsFlagSupernumerary ) != 0u ) ? u.supernumeraryStrength : 0.0f;
	const float cosSunElev = pMax( pCos( elevSunRad ), 0.02f );
	const float sinSunElev = pSin( elevSunRad );

	if ( doRain || doIce ) {
		for ( uint32_t b = 0u; b < 16u; ++b ) {
			const float lam = 400.0f + ( static_cast<float>( b ) + 0.5f ) * dLambdaNm;
			const float wBand = sampleConfiguredSpectralWeight( lam, u );
			const PslF3 cmf = pCie1931NormalizedXyz( lam );

			if ( doRain ) {
				float rSpec = 0.0f;
				if ( ( u.opticsFlags & kOpticsFlagPrimaryRainbow ) != 0u &&
					 thetaAntiDeg > 33.0f && thetaAntiDeg < 45.0f ) {
					rSpec += u.primaryRainbowIntensity *
							 evalRainbowSpectralAtWavelength( thetaAntiRad, lam, u.dropModalRadiusMm, 1u,
															  supStrength );
				}
				if ( ( u.opticsFlags & kOpticsFlagSecondaryRainbow ) != 0u &&
					 thetaAntiDeg > 48.0f && thetaAntiDeg < 59.0f ) {
					rSpec += u.secondaryRainbowIntensity *
							 evalRainbowSpectralAtWavelength( thetaAntiRad, lam, u.dropModalRadiusMm, 2u,
															  supStrength * 0.5f );
				}
				const float scale = rSpec * u.rainDensity01 * wBand * trans * dLambdaNm;
				rainbowXyz.x += scale * cmf.x;
				rainbowXyz.y += scale * cmf.y;
				rainbowXyz.z += scale * cmf.z;
			}

			if ( doIce ) {
				const float nIce = iceRefractiveIndexCauchy( lam );
				float iSpec = 0.0f;

				// 22-deg hexagonal prism halo (randomly oriented columns/plates).
				if ( ( u.opticsFlags & kOpticsFlagHalo22 ) != 0u &&
					 thetaSunDeg > 16.0f && thetaSunDeg < 32.0f ) {
					const float d22Deg = hexagonalPrismMinDeviationRad( kPslPi / 3.0f, nIce ) * kPslRadToDeg;
					const float diff = thetaSunDeg - d22Deg;
					const float sig = ( diff < 0.0f ) ? ( 0.45f * pMax( u.halo22SigmaDeg, 0.2f ) )
													  : ( 1.35f * pMax( u.halo22SigmaDeg, 0.2f ) );
					iSpec += u.halo22Intensity * pExp( -0.5f * ( diff / sig ) * ( diff / sig ) );
				}

				// 46-deg basal-prism hexagonal ice halo.
				if ( ( u.opticsFlags & kOpticsFlagHalo46 ) != 0u &&
					 thetaSunDeg > 38.0f && thetaSunDeg < 56.0f ) {
					const float d46Deg = hexagonalPrismMinDeviationRad( kPslHalfPi, nIce ) * kPslRadToDeg;
					const float diff = thetaSunDeg - d46Deg;
					const float sig = ( diff < 0.0f ) ? ( 0.50f * pMax( u.halo46SigmaDeg, 0.2f ) )
													  : ( 1.40f * pMax( u.halo46SigmaDeg, 0.2f ) );
					iSpec += u.halo46Intensity * pExp( -0.5f * ( diff / sig ) * ( diff / sig ) );
				}

				// Sun dogs (parhelia) from horizontally oriented hexagonal ice plates.
				if ( ( u.opticsFlags & kOpticsFlagParhelia ) != 0u && u.icePlateOrientationFrac01 > 0.0f &&
					 pAbs( deltaElevDeg ) < 12.0f ) {
					const float nBravaisSq =
						( nIce * nIce - sinSunElev * sinSunElev ) / ( cosSunElev * cosSunElev );
					if ( nBravaisSq > 1.0f ) {
						const float nBravais = pSqrt( nBravaisSq );
						if ( 0.5f * nBravais < 0.995f ) {
							const float parAzDeg =
								( 2.0f * pAsin( 0.5f * nBravais ) - kPslPi / 3.0f ) * kPslRadToDeg;
							const float diffAz = deltaAzDeg - parAzDeg;
							const float sigAz = ( diffAz < 0.0f )
													? ( 0.45f * pMax( u.parheliaSigmaDeg, 0.2f ) )
													: ( 1.45f * pMax( u.parheliaSigmaDeg, 0.2f ) );
							const float sigEl = pMax( u.parheliaSigmaDeg, 0.2f );
							const float azProf = pExp( -0.5f * ( diffAz / sigAz ) * ( diffAz / sigAz ) );
							const float elProf = pExp( -0.5f * ( deltaElevDeg / sigEl ) * ( deltaElevDeg / sigEl ) );
							iSpec += u.parheliaIntensity * u.icePlateOrientationFrac01 * azProf * elProf;
						}
					}
				}

				const float scale = iSpec * u.iceCrystalDensity01 * wBand * trans * dLambdaNm;
				iceXyz.x += scale * cmf.x;
				iceXyz.y += scale * cmf.y;
				iceXyz.z += scale * cmf.z;
			}
		}
	}

	// Vertical light pillar (achromatic specular reflection off horizontal sub-zero ice plates).
	if ( ( u.opticsFlags & kOpticsFlagLightPillar ) != 0u && u.iceCrystalDensity01 > 1.0e-5f &&
		 u.icePlateOrientationFrac01 > 1.0e-5f ) {
		// Ice plates form/persist in sub-zero diamond dust / cold ice clouds.
		const float coldFactor = 1.0f - pSmoothstep( kPslZeroCelsiusK - 1.0f, kPslZeroCelsiusK + 4.0f, u.ambientTempK );
		if ( coldFactor > 0.0f ) {
			const float widthDeg = pMax( u.lightPillarWidthDeg, 0.25f );
			const float azFalloff = pExp( -0.5f * ( deltaAzDeg / widthDeg ) * ( deltaAzDeg / widthDeg ) );
			const float vertFalloff = pExp( -0.5f * ( deltaElevDeg / 14.0f ) * ( deltaElevDeg / 14.0f ) );
			const float lowSunBoost = 1.0f - 0.55f * pSaturate( pAbs( elevSunRad * kPslRadToDeg ) / 45.0f );
			const float pillarVal = u.lightPillarIntensity * u.iceCrystalDensity01 *
									u.icePlateOrientationFrac01 * coldFactor * azFalloff * vertFalloff *
									lowSunBoost * trans;
			iceXyz.x += pillarVal;
			iceXyz.y += pillarVal;
			iceXyz.z += pillarVal;
		}
	}

	const PslF3 rainbowRgb = pEqualEnergyXyzToLinearSrgb( rainbowXyz );
	const PslF3 iceRgb = pEqualEnergyXyzToLinearSrgb( iceXyz );

	out.rainbowR = rainbowRgb.x;
	out.rainbowG = rainbowRgb.y;
	out.rainbowB = rainbowRgb.z;
	out.iceOpticsR = iceRgb.x;
	out.iceOpticsG = iceRgb.y;
	out.iceOpticsB = iceRgb.z;

	if ( doRain && supStrength > 0.0f ) {
		out.supernumeraryMod01 = pSaturate(
			evalRainbowSpectralAtWavelength( thetaAntiRad, 532.0f, u.dropModalRadiusMm, 1u, supStrength ) );
	}
	return out;
}

} // namespace weather
} // namespace world
} // namespace engine

#undef ORRA_PSL_CONST
#undef ORRA_PSL_INIT
#undef ORRA_PSL_THREAD
#undef ORRA_PSL_DEV
#undef ORRA_PSL_MUT_DEV
#undef ORRA_PSL_NO_FP_CONTRACT

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_H
