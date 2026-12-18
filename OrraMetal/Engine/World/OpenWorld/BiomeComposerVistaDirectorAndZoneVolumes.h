#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_H_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_H_INCLUDED

// ============================================================================
// OrraMetal Open-World Crafting Lane 4:
//   Artist-Facing Ecological Biome Composer & Micro-Story Vignettes
//   + Sightline / Vista / Landmark ("Weenie") & Organic Wayfinding Director
//   + Spatial Priority-Blended Environment Zone Volumes
//
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Portable Math Functions
//
// Coordinate & Unit Conventions (OrraMetal Z-up, SI):
//  - Right-handed Z-up (+Z altitude in metres), positions in metres,
//    angles in radians (angularHeightDeg explicitly in degrees),
//    temperature in Kelvin, precipitation in mm/yr, reverb RT60 in seconds,
//    exposure bias in EV stops, color temperature shifts in Kelvin.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_OW_CONST static constant constexpr
#define ORRA_OW_INIT( ... )
#define ORRA_OW_THREAD thread
#define ORRA_OW_DEV_PTR const device
#define ORRA_OW_NOEXCEPT
#define ORRA_OW_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_OW_CONST inline constexpr
#define ORRA_OW_INIT( ... ) = __VA_ARGS__
#define ORRA_OW_THREAD
#define ORRA_OW_DEV_PTR const
#define ORRA_OW_NOEXCEPT noexcept
#define ORRA_OW_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace openworld {

// ============================================================================
// Immutable Mathematical & Sentinel Constants (Zero Tunable Policy Limits)
// ============================================================================
ORRA_OW_CONST uint32_t kOwInvalidIndex = 0xFFFFFFFFu;
ORRA_OW_CONST float kOwPi = 3.14159265358979323846f;
ORRA_OW_CONST float kOwTwoPi = 6.28318530717958647692f;
ORRA_OW_CONST float kOwHalfPi = 1.57079632679489661923f;
ORRA_OW_CONST float kOwDegToRad = 0.01745329251994329577f;
ORRA_OW_CONST float kOwRadToDeg = 57.2957795130823208768f;
ORRA_OW_CONST float kOwGoldenAngle = 2.39996322972865332223f;
ORRA_OW_CONST float kOwGoldenRatio = 0.61803398874989484820f;
ORRA_OW_CONST float kOwZeroCelsiusKelvin = 273.15f;
ORRA_OW_CONST float kOwEpsilon = 1.0e-6f;

// ============================================================================
// Enums & Bitmasks
// ============================================================================
enum AssemblageAssetKind : uint32_t {
	kAssetUnderstory = 0u,
	kAssetDeadfall = 1u,
	kAssetFungi = 2u,
	kAssetLeafLitter = 3u,
	kAssetMossRock = 4u,
};

enum VignetteKind : uint32_t {
	kVigCampsite = 0u,
	kVigFallenLogBridge = 1u,
	kVigRidgeShrine = 2u,
	kVigWildlifeClearing = 3u,
	kVigRuinedWatchtower = 4u,
};

enum WayfindingCueKind : uint32_t {
	kCueGuidingWindPetals = 0u,
	kCueDistantSmoke = 1u,
	kCueBirdFlock = 2u,
	kCueSunlitClearing = 3u,
	kCueRidgeCairn = 4u,
};

enum EnvironmentZoneShapeKind : uint32_t {
	kZoneSphere = 0u,
	kZoneBox = 1u,
	kZoneCylinder = 2u,
};

enum BiomeRuleFlags : uint32_t {
	kBiomeFlagNone = 0u,
	kBiomeFlagActive = 1u << 0u,
	kBiomeFlagUseCurvature = 1u << 1u,
	kBiomeFlagRequireWater = 1u << 2u,
	kBiomeFlagColdAdapted = 1u << 3u,
};

enum BiomeResultFlags : uint32_t {
	kBiomeResultNone = 0u,
	kBiomeResultInEcotone = 1u << 0u,
	kBiomeResultRoadExcluded = 1u << 1u,
	kBiomeResultFallback = 1u << 2u,
};

enum AssemblageChildFlags : uint32_t {
	kAssemblageFlagNone = 0u,
	kAssemblageFlagActive = 1u << 0u,
	kAssemblageFlagScaleWithCanopy = 1u << 1u,
};

enum VignetteFlags : uint32_t {
	kVignetteFlagNone = 0u,
	kVignetteFlagActive = 1u << 0u,
	kVignetteFlagNearWater = 1u << 1u,
	kVignetteFlagSheltered = 1u << 2u,
};

enum LandmarkFlags : uint32_t {
	kLandmarkFlagNone = 0u,
	kLandmarkFlagActive = 1u << 0u,
	kLandmarkFlagHeroWeenie = 1u << 1u,
	kLandmarkFlagEmitsSmoke = 1u << 2u,
};

enum VistaSightlineFlags : uint32_t {
	kVistaFlagNone = 0u,
	kVistaFlagVisible = 1u << 0u,
	kVistaFlagInFrustum = 1u << 1u,
	kVistaFlagSkySilhouette = 1u << 2u,
	kVistaFlagOutOfRange = 1u << 3u,
};

enum WayfindingCueFlags : uint32_t {
	kWayfindingFlagNone = 0u,
	kWayfindingFlagActive = 1u << 0u,
	kWayfindingFlagOccludedTarget = 1u << 1u,
};

enum EnvironmentZoneFlags : uint32_t {
	kZoneFlagNone = 0u,
	kZoneFlagActive = 1u << 0u,
	kZoneFlagInteriorPortal = 1u << 1u,
	kZoneFlagWeatherSheltered = 1u << 2u,
	kZoneFlagTimeOfDayModulated = 1u << 3u,
};

enum ResolvedZoneFlags : uint32_t {
	kResolvedZoneFlagNone = 0u,
	kResolvedZoneFlagFallbackOnly = 1u << 0u,
	kResolvedZoneFlagPortalOccluded = 1u << 1u,
	kResolvedZoneFlagInteriorDominant = 1u << 2u,
};

enum EncounterPacingWarningFlags : uint32_t {
	kPacingWarnNone = 0u,
	kPacingWarnStackedAmbush = 1u << 0u,
	kPacingWarnDeadZone = 1u << 1u,
	kPacingWarnIntensitySpike = 1u << 2u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact 4-Byte Aligned ABI Layouts)
// ============================================================================

// Tightly packed 3D vector (12 bytes exact, 4-byte aligned on both C++20 & Metal 3.1).
struct OpenWorldVec3 {
	float x ORRA_OW_INIT( 0.0f );
	float y ORRA_OW_INIT( 0.0f );
	float z ORRA_OW_INIT( 0.0f );
};
static_assert( sizeof( OpenWorldVec3 ) == 12u, "OpenWorldVec3 ABI must be exactly 12 bytes" );

// Artist-authored ecological biome rule profile (64 bytes exact).
struct BiomeRuleProfileGpu {
	uint32_t biomeId ORRA_OW_INIT( 0u );
	float altMinM ORRA_OW_INIT( -100.0f );
	float altMaxM ORRA_OW_INIT( 5000.0f );
	float slopeMaxRad ORRA_OW_INIT( 1.2f );
	float tempMinK ORRA_OW_INIT( 250.0f );
	float tempMaxK ORRA_OW_INIT( 315.0f );
	float precipMinMmYr ORRA_OW_INIT( 0.0f );
	float precipMaxMmYr ORRA_OW_INIT( 4000.0f );
	float soilDepthMinM ORRA_OW_INIT( 0.0f );
	float waterProxMaxM ORRA_OW_INIT( 0.0f ); // <= 0 means water proximity unconstrained
	float ecotoneSoftness ORRA_OW_INIT( 1.0f );
	float priority ORRA_OW_INIT( 1.0f );
	float aspectPrefRad ORRA_OW_INIT( 0.0f );
	float aspectWeight01 ORRA_OW_INIT( 0.0f );
	float curvaturePref ORRA_OW_INIT( 0.0f );
	uint32_t flags ORRA_OW_INIT( kBiomeFlagActive );
};
static_assert( sizeof( BiomeRuleProfileGpu ) == 64u, "BiomeRuleProfileGpu ABI must be exactly 64 bytes" );

// Resolved soft-ecotone biome evaluation output (32 bytes exact).
struct BiomeResolveResultGpu {
	uint32_t primaryBiomeId ORRA_OW_INIT( 0u );
	uint32_t secondaryBiomeId ORRA_OW_INIT( 0u );
	float primaryWeight01 ORRA_OW_INIT( 1.0f );
	float secondaryWeight01 ORRA_OW_INIT( 0.0f );
	float ecotoneBlend01 ORRA_OW_INIT( 0.0f );
	float soilFertility01 ORRA_OW_INIT( 0.0f );
	float roadExclusionMask01 ORRA_OW_INIT( 0.0f );
	uint32_t flags ORRA_OW_INIT( kBiomeResultNone );
};
static_assert( sizeof( BiomeResolveResultGpu ) == 32u,
			   "BiomeResolveResultGpu ABI must be exactly 32 bytes" );

// Hierarchical ecological assemblage child rule spawned around parent canopy nodes (32 bytes exact).
struct EcologicalAssemblageChild {
	uint32_t childAssetKind ORRA_OW_INIT( kAssetUnderstory );
	float minRadiusM ORRA_OW_INIT( 0.8f );
	float maxRadiusM ORRA_OW_INIT( 4.0f );
	float shadeAffinity01 ORRA_OW_INIT( 0.5f );
	float moistureAffinity01 ORRA_OW_INIT( 0.5f );
	float spawnProb01 ORRA_OW_INIT( 0.65f );
	uint32_t maxPerParent ORRA_OW_INIT( 4u );
	uint32_t flags ORRA_OW_INIT( kAssemblageFlagActive );
};
static_assert( sizeof( EcologicalAssemblageChild ) == 32u,
			   "EcologicalAssemblageChild ABI must be exactly 32 bytes" );

// Context-scored micro-story environmental vignette placement (48 bytes exact).
struct MicroStoryVignette {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float yawRad ORRA_OW_INIT( 0.0f );
	uint32_t vignetteKind ORRA_OW_INIT( kVigCampsite );
	float suitabilityScore01 ORRA_OW_INIT( 0.0f );
	float radiusM ORRA_OW_INIT( 8.0f );
	uint32_t flags ORRA_OW_INIT( kVignetteFlagNone );
	uint32_t biomeId ORRA_OW_INIT( 0u );
	uint32_t seedHash ORRA_OW_INIT( 0u );
	float slopeRad ORRA_OW_INIT( 0.0f );
	float shelterScore01 ORRA_OW_INIT( 0.0f );
};
static_assert( sizeof( MicroStoryVignette ) == 48u, "MicroStoryVignette ABI must be exactly 48 bytes" );

// Hero vista / architectural / geological landmark ("Weenie") record (48 bytes exact).
struct LandmarkWeenieRecord {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float peakHeightM ORRA_OW_INIT( 30.0f );
	float silhouetteWidthM ORRA_OW_INIT( 15.0f );
	float visualPriority01 ORRA_OW_INIT( 1.0f );
	uint32_t landmarkId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( kLandmarkFlagActive );
	float minViewDistM ORRA_OW_INIT( 20.0f );
	float maxViewDistM ORRA_OW_INIT( 4000.0f );
	float intrinsicContrast01 ORRA_OW_INIT( 0.85f );
	uint32_t regionTag ORRA_OW_INIT( 0u );
};
static_assert( sizeof( LandmarkWeenieRecord ) == 48u, "LandmarkWeenieRecord ABI must be exactly 48 bytes" );

// Horizon-raymarched sightline & compositional framing result (32 bytes exact).
struct VistaSightlineResultGpu {
	uint32_t landmarkId ORRA_OW_INIT( 0u );
	float unobstructed01 ORRA_OW_INIT( 0.0f );
	float skySilhouetteContrast01 ORRA_OW_INIT( 0.0f );
	float goldenRatioFramingScore01 ORRA_OW_INIT( 0.0f );
	float angularHeightDeg ORRA_OW_INIT( 0.0f );
	float distanceM ORRA_OW_INIT( 0.0f );
	float occlusionHeightM ORRA_OW_INIT( 0.0f );
	uint32_t flags ORRA_OW_INIT( kVistaFlagNone );
};
static_assert( sizeof( VistaSightlineResultGpu ) == 32u,
			   "VistaSightlineResultGpu ABI must be exactly 32 bytes" );

// Diegetic organic world-space wayfinding cue (48 bytes exact).
struct WayfindingCue {
	OpenWorldVec3 originM ORRA_OW_INIT( {} );
	float intensity01 ORRA_OW_INIT( 0.0f );
	OpenWorldVec3 targetDir ORRA_OW_INIT( {} );
	float rangeM ORRA_OW_INIT( 100.0f );
	uint32_t cueKind ORRA_OW_INIT( kCueGuidingWindPetals );
	uint32_t targetLandmarkId ORRA_OW_INIT( 0u );
	float elevationBiasRad ORRA_OW_INIT( 0.0f );
	uint32_t flags ORRA_OW_INIT( kWayfindingFlagNone );
};
static_assert( sizeof( WayfindingCue ) == 48u, "WayfindingCue ABI must be exactly 48 bytes" );

// Spatial priority-blended SDF environment zone volume (96 bytes exact).
struct EnvironmentZoneVolumeGpu {
	OpenWorldVec3 centerM ORRA_OW_INIT( {} );
	uint32_t shapeKind ORRA_OW_INIT( kZoneSphere );
	OpenWorldVec3 halfExtentsOrRadius ORRA_OW_INIT( { 25.0f, 25.0f, 25.0f } );
	float blendMarginM ORRA_OW_INIT( 5.0f );
	int32_t priority ORRA_OW_INIT( 0 );
	uint32_t soundscapeId ORRA_OW_INIT( 1u );
	float reverbRt60Sec ORRA_OW_INIT( 0.4f );
	float reverbWet01 ORRA_OW_INIT( 0.2f );
	OpenWorldVec3 fogTintRgb ORRA_OW_INIT( { 0.76f, 0.83f, 0.91f } );
	float exposureBiasEv ORRA_OW_INIT( 0.0f );
	float saturationScale ORRA_OW_INIT( 1.0f );
	float temperatureShiftK ORRA_OW_INIT( 0.0f );
	float portalOpenness01 ORRA_OW_INIT( 1.0f );
	uint32_t flags ORRA_OW_INIT( kZoneFlagActive );
	float yawRad ORRA_OW_INIT( 0.0f );
	float weatherDamping01 ORRA_OW_INIT( 0.0f );
	float timeOfDayBias01 ORRA_OW_INIT( 0.0f );
	uint32_t zoneId ORRA_OW_INIT( 0u );
};
static_assert( sizeof( EnvironmentZoneVolumeGpu ) == 96u,
			   "EnvironmentZoneVolumeGpu ABI must be exactly 96 bytes" );

// Smoothly priority-resolved audio soundscape, reverb, portal occlusion & mood grading state (64 bytes exact).
struct ResolvedEnvironmentZoneState {
	uint32_t primarySoundscapeId ORRA_OW_INIT( 1u );
	uint32_t secondarySoundscapeId ORRA_OW_INIT( 1u );
	float soundscapeBlend01 ORRA_OW_INIT( 0.0f );
	float reverbRt60Sec ORRA_OW_INIT( 0.35f );
	float reverbWet01 ORRA_OW_INIT( 0.12f );
	OpenWorldVec3 fogTintRgb ORRA_OW_INIT( { 0.76f, 0.83f, 0.91f } );
	float exposureBiasEv ORRA_OW_INIT( 0.0f );
	float saturationScale ORRA_OW_INIT( 1.0f );
	float temperatureShiftK ORRA_OW_INIT( 0.0f );
	float portalOcclusion01 ORRA_OW_INIT( 0.0f );
	uint32_t activeZoneCount ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( kResolvedZoneFlagNone );
	float exteriorSoundscapeGain01 ORRA_OW_INIT( 1.0f );
	float primaryWeight01 ORRA_OW_INIT( 1.0f );
};
static_assert( sizeof( ResolvedEnvironmentZoneState ) == 64u,
			   "ResolvedEnvironmentZoneState ABI must be exactly 64 bytes" );

// ============================================================================
// Auxiliary GPU Dispatch & Host Authoring POD Structs (Exact ABI Sizes)
// ============================================================================

// Per-sample terrain & climate input for openWorldResolveBiomeGrid (48 bytes exact).
struct BiomeTerrainSampleGpu {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} ); // Z = altitude in metres
	float slopeRad ORRA_OW_INIT( 0.0f );
	float aspectRad ORRA_OW_INIT( 0.0f );
	float curvature ORRA_OW_INIT( 0.0f ); // -1 concave valley .. +1 convex ridge
	float temperatureK ORRA_OW_INIT( 288.15f );
	float precipMmYr ORRA_OW_INIT( 900.0f );
	float soilDepthM ORRA_OW_INIT( 0.6f );
	float waterDistM ORRA_OW_INIT( 250.0f );
	float roadDistM ORRA_OW_INIT( 250.0f );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( BiomeTerrainSampleGpu ) == 48u,
			   "BiomeTerrainSampleGpu ABI must be exactly 48 bytes" );

// Dispatch uniforms for openWorldResolveBiomeGrid (48 bytes exact).
struct BiomeGridDispatchUniforms {
	uint32_t sampleCount ORRA_OW_INIT( 0u );
	uint32_t ruleCount ORRA_OW_INIT( 0u );
	float roadExclusionWidthM ORRA_OW_INIT( 6.0f );
	float roadExclusionSoftBandM ORRA_OW_INIT( 4.0f );
	float globalEcotoneSharpness ORRA_OW_INIT( 1.0f );
	float baseSoilFertilityDepthM ORRA_OW_INIT( 1.2f );
	uint32_t fallbackBiomeId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
	float ecotoneBlendThreshold01 ORRA_OW_INIT( 0.05f );
	uint32_t reserved0 ORRA_OW_INIT( 0u );
	uint32_t reserved1 ORRA_OW_INIT( 0u );
	uint32_t reserved2 ORRA_OW_INIT( 0u );
};
static_assert( sizeof( BiomeGridDispatchUniforms ) == 48u,
			   "BiomeGridDispatchUniforms ABI must be exactly 48 bytes" );

// Observer viewpoint query for openWorldEvalVistaSightlines (48 bytes exact).
struct VistaObserverQueryGpu {
	OpenWorldVec3 observerPosM ORRA_OW_INIT( {} );
	float vFovRad ORRA_OW_INIT( 1.04719755f ); // 60 deg default
	OpenWorldVec3 viewForward ORRA_OW_INIT( { 1.0f, 0.0f, 0.0f } );
	float aspectRatio ORRA_OW_INIT( 1.77777778f );
	uint32_t observerId ORRA_OW_INIT( 0u );
	float horizonClearanceBiasM ORRA_OW_INIT( 0.0f );
	float atmosphericVisRangeM ORRA_OW_INIT( 3500.0f );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( VistaObserverQueryGpu ) == 48u,
			   "VistaObserverQueryGpu ABI must be exactly 48 bytes" );

// Heightfield & sightline evaluation uniforms for openWorldEvalVistaSightlines (64 bytes exact).
struct VistaHeightfieldUniforms {
	float originXM ORRA_OW_INIT( 0.0f );
	float originYM ORRA_OW_INIT( 0.0f );
	float cellSizeM ORRA_OW_INIT( 10.0f );
	float rayStepM ORRA_OW_INIT( 10.0f );
	uint32_t gridWidth ORRA_OW_INIT( 0u );
	uint32_t gridHeight ORRA_OW_INIT( 0u );
	uint32_t observerCount ORRA_OW_INIT( 0u );
	uint32_t landmarkCount ORRA_OW_INIT( 0u );
	uint32_t raymarchSteps ORRA_OW_INIT( 64u );
	float goldenRatioTarget01 ORRA_OW_INIT( kOwGoldenRatio );
	float idealAngularHeightDeg ORRA_OW_INIT( 12.0f );
	float angularHeightSpanDeg ORRA_OW_INIT( 18.0f );
	float maxSightlineDistM ORRA_OW_INIT( 4000.0f );
	float occlusionMarginM ORRA_OW_INIT( 3.5f );
	float skyHorizonFadeDistM ORRA_OW_INIT( 2500.0f );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( VistaHeightfieldUniforms ) == 64u,
			   "VistaHeightfieldUniforms ABI must be exactly 64 bytes" );

// Listener/camera probe for openWorldResolveEnvironmentZonesBatch (32 bytes exact).
struct EnvironmentZoneQueryGpu {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float timeOfDay01 ORRA_OW_INIT( 0.5f ); // 0 = midnight, 0.5 = noon
	float weatherIntensity01 ORRA_OW_INIT( 0.0f );
	float exteriorAmbientGain01 ORRA_OW_INIT( 1.0f );
	uint32_t listenerId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( EnvironmentZoneQueryGpu ) == 32u,
			   "EnvironmentZoneQueryGpu ABI must be exactly 32 bytes" );

// Global defaults & dispatch uniforms for openWorldResolveEnvironmentZonesBatch (64 bytes exact).
struct EnvironmentZoneDispatchUniforms {
	uint32_t queryCount ORRA_OW_INIT( 0u );
	uint32_t zoneCount ORRA_OW_INIT( 0u );
	uint32_t defaultSoundscapeId ORRA_OW_INIT( 1u );
	float defaultReverbRt60Sec ORRA_OW_INIT( 0.35f );
	float defaultReverbWet01 ORRA_OW_INIT( 0.12f );
	OpenWorldVec3 defaultFogTintRgb ORRA_OW_INIT( { 0.76f, 0.83f, 0.91f } );
	float defaultExposureBiasEv ORRA_OW_INIT( 0.0f );
	float defaultSaturationScale ORRA_OW_INIT( 1.0f );
	float defaultTemperatureShiftK ORRA_OW_INIT( 0.0f );
	float portalAttenuationSlope ORRA_OW_INIT( 1.6f );
	float priorityDominanceSharpness ORRA_OW_INIT( 1.0f );
	float weatherSoundscapeBoost ORRA_OW_INIT( 0.35f );
	float nightTempShiftK ORRA_OW_INIT( -450.0f );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( EnvironmentZoneDispatchUniforms ) == 64u,
			   "EnvironmentZoneDispatchUniforms ABI must be exactly 64 bytes" );

// Parent canopy node feeding hierarchical ecological assemblage generation (32 bytes exact).
struct ParentCanopyNode {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float canopyRadiusM ORRA_OW_INIT( 4.5f );
	float shadeStrength01 ORRA_OW_INIT( 0.75f );
	float soilMoisture01 ORRA_OW_INIT( 0.65f );
	uint32_t biomeId ORRA_OW_INIT( 0u );
	uint32_t stableSeed ORRA_OW_INIT( 1u );
};
static_assert( sizeof( ParentCanopyNode ) == 32u, "ParentCanopyNode ABI must be exactly 32 bytes" );

// Spawned child ecological assemblage instance (32 bytes exact).
struct AssemblageSpawnInstance {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float yawRad ORRA_OW_INIT( 0.0f );
	float scale ORRA_OW_INIT( 1.0f );
	uint32_t childAssetKind ORRA_OW_INIT( kAssetUnderstory );
	uint32_t parentIndex ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( AssemblageSpawnInstance ) == 32u,
			   "AssemblageSpawnInstance ABI must be exactly 32 bytes" );

// Candidate terrain location scored for contextual micro-story vignettes (48 bytes exact).
struct VignetteTerrainSite {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float slopeRad ORRA_OW_INIT( 0.0f );
	float curvature ORRA_OW_INIT( 0.0f );
	float waterDistM ORRA_OW_INIT( 200.0f );
	float roadDistM ORRA_OW_INIT( 200.0f );
	float shelter01 ORRA_OW_INIT( 0.0f );
	float ravineWidthM ORRA_OW_INIT( 0.0f );
	float prominenceM ORRA_OW_INIT( 0.0f );
	uint32_t biomeId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( VignetteTerrainSite ) == 48u, "VignetteTerrainSite ABI must be exactly 48 bytes" );

// World encounter pacing beat along a region or traversal corridor (32 bytes exact).
struct EncounterBeatRecord {
	OpenWorldVec3 worldPosM ORRA_OW_INIT( {} );
	float threatIntensity01 ORRA_OW_INIT( 0.5f );
	float engagementRadiusM ORRA_OW_INIT( 20.0f );
	uint32_t encounterKind ORRA_OW_INIT( 0u );
	uint32_t encounterId ORRA_OW_INIT( 0u );
	uint32_t flags ORRA_OW_INIT( 0u );
};
static_assert( sizeof( EncounterBeatRecord ) == 32u, "EncounterBeatRecord ABI must be exactly 32 bytes" );

// Summary of encounter pacing spacing audit (48 bytes exact).
struct EncounterPacingAuditResult {
	uint32_t totalBeats ORRA_OW_INIT( 0u );
	uint32_t stackedAmbushPairs ORRA_OW_INIT( 0u );
	uint32_t deadZoneGapCount ORRA_OW_INIT( 0u );
	uint32_t highIntensityClusters ORRA_OW_INIT( 0u );
	float minBeatSpacingM ORRA_OW_INIT( 0.0f );
	float maxBeatSpacingM ORRA_OW_INIT( 0.0f );
	float meanBeatSpacingM ORRA_OW_INIT( 0.0f );
	float travelRouteLengthM ORRA_OW_INIT( 0.0f );
	float pacingHealthScore01 ORRA_OW_INIT( 1.0f );
	uint32_t warningFlags ORRA_OW_INIT( kPacingWarnNone );
	uint32_t worstStackedIndexA ORRA_OW_INIT( kOwInvalidIndex );
	uint32_t worstStackedIndexB ORRA_OW_INIT( kOwInvalidIndex );
};
static_assert( sizeof( EncounterPacingAuditResult ) == 48u,
			   "EncounterPacingAuditResult ABI must be exactly 48 bytes" );

// ============================================================================
// Portable CPU <-> Metal 3.1 Math Primitives & Shared Solvers
// ============================================================================
namespace biome_detail {

ORRA_OW_NODISCARD inline float owMin( float a, float b ) ORRA_OW_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_OW_NODISCARD inline float owMax( float a, float b ) ORRA_OW_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_OW_NODISCARD inline float owClamp( float x, float lo, float hi ) ORRA_OW_NOEXCEPT {
	return owMin( owMax( x, lo ), hi );
}

ORRA_OW_NODISCARD inline float owAbs( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_OW_NODISCARD inline float owSqrt( float x ) ORRA_OW_NOEXCEPT {
	const float s = owMax( x, 0.0f );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( s );
#else
	return std::sqrt( s );
#endif
}

ORRA_OW_NODISCARD inline float owSin( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_OW_NODISCARD inline float owCos( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_OW_NODISCARD inline float owTan( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::tan( x );
#else
	return std::tan( x );
#endif
}

ORRA_OW_NODISCARD inline float owAtan( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::atan( x );
#else
	return std::atan( x );
#endif
}

ORRA_OW_NODISCARD inline float owAtan2( float y, float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_OW_NODISCARD inline float owExp( float x ) ORRA_OW_NOEXCEPT {
	const float cx = owClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_OW_NODISCARD inline float owPow( float base, float exponent ) ORRA_OW_NOEXCEPT {
	if ( base <= 0.0f ) {
		return ( exponent <= 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( base, exponent );
#else
	return std::pow( base, exponent );
#endif
}

ORRA_OW_NODISCARD inline float owFloor( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

ORRA_OW_NODISCARD inline float owLerp( float a, float b, float t ) ORRA_OW_NOEXCEPT {
	return a + ( b - a ) * t;
}

ORRA_OW_NODISCARD inline float owSmoothstep( float edge0, float edge1, float x ) ORRA_OW_NOEXCEPT {
	const float denom = edge1 - edge0;
	if ( denom <= kOwEpsilon ) {
		return ( x >= edge1 ) ? 1.0f : 0.0f;
	}
	const float t = owClamp( ( x - edge0 ) / denom, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_OW_NODISCARD inline OpenWorldVec3 makeVec3( float x, float y, float z ) ORRA_OW_NOEXCEPT {
	OpenWorldVec3 v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

ORRA_OW_NODISCARD inline OpenWorldVec3 vecSub( OpenWorldVec3 a, OpenWorldVec3 b ) ORRA_OW_NOEXCEPT {
	return makeVec3( a.x - b.x, a.y - b.y, a.z - b.z );
}

ORRA_OW_NODISCARD inline OpenWorldVec3 vecLerp( OpenWorldVec3 a, OpenWorldVec3 b, float t ) ORRA_OW_NOEXCEPT {
	return makeVec3( owLerp( a.x, b.x, t ), owLerp( a.y, b.y, t ), owLerp( a.z, b.z, t ) );
}

ORRA_OW_NODISCARD inline float vecDot( OpenWorldVec3 a, OpenWorldVec3 b ) ORRA_OW_NOEXCEPT {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_OW_NODISCARD inline OpenWorldVec3 vecCross( OpenWorldVec3 a, OpenWorldVec3 b ) ORRA_OW_NOEXCEPT {
	return makeVec3( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_OW_NODISCARD inline float vecLength( OpenWorldVec3 v ) ORRA_OW_NOEXCEPT {
	return owSqrt( v.x * v.x + v.y * v.y + v.z * v.z );
}

ORRA_OW_NODISCARD inline OpenWorldVec3 vecNormalizeOr( OpenWorldVec3 v,
													   OpenWorldVec3 fallback ) ORRA_OW_NOEXCEPT {
	const float len = vecLength( v );
	if ( len <= kOwEpsilon ) {
		return fallback;
	}
	const float inv = 1.0f / len;
	return makeVec3( v.x * inv, v.y * inv, v.z * inv );
}

// Deterministic PCG/Feistel hash identical on C++20 and Metal 3.1.
ORRA_OW_NODISCARD inline uint32_t owHashU32( uint32_t v ) ORRA_OW_NOEXCEPT {
	uint32_t state = v * 747796405u + 2891336453u;
	uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

ORRA_OW_NODISCARD inline float owHash01( uint32_t seed ) ORRA_OW_NOEXCEPT {
	return float( owHashU32( seed ) >> 8u ) * ( 1.0f / 16777216.0f );
}

// Smooth C1 Hermite membership inside [lo, hi] with soft margin m > 0.
ORRA_OW_NODISCARD inline float owSoftRangeScore( float x, float lo, float hi,
												 float softness ) ORRA_OW_NOEXCEPT {
	const float span = owMax( hi - lo, 1.0e-4f );
	const float m = owMax( softness, 1.0e-4f );
	const float innerLo = owMin( lo + 0.5f * m, lo + 0.5f * span );
	const float innerHi = owMax( hi - 0.5f * m, hi - 0.5f * span );
	const float rise = owSmoothstep( lo - m, innerLo, x );
	const float fall = 1.0f - owSmoothstep( innerHi, hi + m, x );
	return owClamp( rise * fall, 0.0f, 1.0f );
}

// Smooth C1 upper-bounded membership (1 when x <= maxVal - 0.35*m, 0 when x >= maxVal + m).
ORRA_OW_NODISCARD inline float owSoftUpperScore( float x, float maxVal, float softness ) ORRA_OW_NOEXCEPT {
	const float m = owMax( softness, 1.0e-4f );
	const float inner = owMax( 0.0f, maxVal - 0.35f * m );
	return owClamp( 1.0f - owSmoothstep( inner, maxVal + m, x ), 0.0f, 1.0f );
}

// Smooth C1 lower-bounded membership (1 when x >= minVal + 0.35*m, 0 when x <= minVal - m).
ORRA_OW_NODISCARD inline float owSoftLowerScore( float x, float minVal, float softness ) ORRA_OW_NOEXCEPT {
	if ( minVal <= 0.0f ) {
		return 1.0f;
	}
	const float m = owMax( softness, 1.0e-4f );
	const float lo = owMax( 0.0f, minVal - m );
	return owClamp( owSmoothstep( lo, minVal + 0.35f * m, x ), 0.0f, 1.0f );
}

} // namespace biome_detail

// ============================================================================
// 1. Multi-Factor Whittaker + Terrain Biome & Soft Ecotone Resolver (CPU/GPU)
// ============================================================================
ORRA_OW_NODISCARD inline BiomeResolveResultGpu
evalBiomeAtSample( BiomeTerrainSampleGpu s, ORRA_OW_DEV_PTR BiomeRuleProfileGpu* rules,
				   BiomeGridDispatchUniforms u ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;

	BiomeResolveResultGpu out;
	out.primaryBiomeId = u.fallbackBiomeId;
	out.secondaryBiomeId = u.fallbackBiomeId;
	out.primaryWeight01 = 1.0f;
	out.secondaryWeight01 = 0.0f;
	out.ecotoneBlend01 = 0.0f;
	out.soilFertility01 = 0.0f;
	out.roadExclusionMask01 = 0.0f;
	out.flags = kBiomeResultNone;

	// Smooth road exclusion mask (1 on road corridor, 0 outside soft shoulder).
	const float roadHalfW = owMax( 0.5f * u.roadExclusionWidthM, 0.0f );
	const float roadSoft = owMax( u.roadExclusionSoftBandM, 0.05f );
	const float roadMask = 1.0f - owSmoothstep( roadHalfW, roadHalfW + roadSoft, s.roadDistM );
	out.roadExclusionMask01 = owClamp( roadMask, 0.0f, 1.0f );

	// Physical soil fertility from soil depth, moisture, moderate slope, moderate temperature & road exclusion.
	const float depthFactor = owClamp( s.soilDepthM / owMax( u.baseSoilFertilityDepthM, 0.05f ), 0.0f, 1.0f );
	const float rainMoisture = owClamp( s.precipMmYr / 1600.0f, 0.0f, 1.0f );
	const float waterMoisture = 1.0f - owSmoothstep( 10.0f, 120.0f, s.waterDistM );
	const float moistureFactor = owClamp( owMax( rainMoisture, 0.85f * waterMoisture ), 0.0f, 1.0f );
	const float slopeRetention = 1.0f - owSmoothstep( 0.25f, 1.05f, s.slopeRad );
	const float tempGrowth = owSoftRangeScore( s.temperatureK, 274.0f, 304.0f, 8.0f );
	out.soilFertility01 = owClamp( depthFactor * ( 0.35f + 0.65f * moistureFactor ) *
									   ( 0.25f + 0.75f * slopeRetention ) * ( 0.20f + 0.80f * tempGrowth ) *
									   ( 1.0f - 0.90f * out.roadExclusionMask01 ),
								   0.0f, 1.0f );

	uint32_t bestId = u.fallbackBiomeId;
	uint32_t secondId = u.fallbackBiomeId;
	float bestScore = 0.0f;
	float secondScore = 0.0f;

	const float invGlobalSharp = 1.0f / owMax( u.globalEcotoneSharpness, 0.05f );
	const float aspectSlopeGate = owSmoothstep( 0.02f, 0.25f, s.slopeRad );

	for ( uint32_t i = 0u; i < u.ruleCount; ++i ) {
		const BiomeRuleProfileGpu r = rules[i];
		if ( ( r.flags & kBiomeFlagActive ) == 0u ) {
			continue;
		}
		const float soft = owMax( r.ecotoneSoftness, 0.05f ) * invGlobalSharp;
		const float altSoft = soft * owMax( 0.18f * ( r.altMaxM - r.altMinM ), 40.0f );
		const float tempSoft = soft * owMax( 0.20f * ( r.tempMaxK - r.tempMinK ), 3.0f );
		const float precipSoft = soft * owMax( 0.20f * ( r.precipMaxMmYr - r.precipMinMmYr ), 100.0f );
		const float slopeSoft = soft * 0.25f;
		const float soilSoft = soft * 0.20f;

		const float altScore = owSoftRangeScore( s.worldPosM.z, r.altMinM, r.altMaxM, altSoft );
		const float tempScore = owSoftRangeScore( s.temperatureK, r.tempMinK, r.tempMaxK, tempSoft );
		const float precipScore = owSoftRangeScore( s.precipMmYr, r.precipMinMmYr, r.precipMaxMmYr, precipSoft );
		const float slopeScore = owSoftUpperScore( s.slopeRad, r.slopeMaxRad, slopeSoft );
		const float soilScore = owSoftLowerScore( s.soilDepthM, r.soilDepthMinM, soilSoft );

		float waterScore = 1.0f;
		if ( r.waterProxMaxM > 0.0f || ( r.flags & kBiomeFlagRequireWater ) != 0u ) {
			const float maxW = owMax( r.waterProxMaxM, 15.0f );
			const float waterSoft = soft * owMax( 0.35f * maxW, 10.0f );
			waterScore = owSoftUpperScore( s.waterDistM, maxW, waterSoft );
		}

		float aspectScore = 1.0f;
		if ( r.aspectWeight01 > kOwEpsilon ) {
			const float aspectAlign = 0.5f + 0.5f * owCos( s.aspectRad - r.aspectPrefRad );
			const float effAspectW = owClamp( r.aspectWeight01, 0.0f, 1.0f ) * aspectSlopeGate;
			aspectScore = owLerp( 1.0f, aspectAlign, effAspectW );
		}

		float curvScore = 1.0f;
		if ( ( r.flags & kBiomeFlagUseCurvature ) != 0u ) {
			const float cDiff = owAbs( s.curvature - r.curvaturePref );
			curvScore = owClamp( 1.0f - 0.45f * cDiff, 0.20f, 1.0f );
		}

		const float membership =
			altScore * tempScore * precipScore * slopeScore * soilScore * waterScore * aspectScore * curvScore;
		const float score = membership * owMax( r.priority, 0.01f );

		if ( score > bestScore || ( score == bestScore && score > 0.0f && r.biomeId < bestId ) ) {
			if ( bestScore > 0.0f && bestId != r.biomeId ) {
				secondScore = bestScore;
				secondId = bestId;
			}
			bestScore = score;
			bestId = r.biomeId;
		} else if ( r.biomeId != bestId &&
					( score > secondScore || ( score == secondScore && score > 0.0f && r.biomeId < secondId ) ) ) {
			secondScore = score;
			secondId = r.biomeId;
		}
	}

	if ( bestScore <= kOwEpsilon ) {
		out.primaryBiomeId = u.fallbackBiomeId;
		out.secondaryBiomeId = u.fallbackBiomeId;
		out.primaryWeight01 = 1.0f;
		out.secondaryWeight01 = 0.0f;
		out.ecotoneBlend01 = 0.0f;
		out.flags |= kBiomeResultFallback;
	} else {
		out.primaryBiomeId = bestId;
		if ( secondScore > kOwEpsilon && secondId != bestId ) {
			const float invSum = 1.0f / ( bestScore + secondScore );
			out.secondaryBiomeId = secondId;
			out.primaryWeight01 = owClamp( bestScore * invSum, 0.0f, 1.0f );
			out.secondaryWeight01 = owClamp( secondScore * invSum, 0.0f, 1.0f );
			out.ecotoneBlend01 = owClamp( 2.0f * out.secondaryWeight01, 0.0f, 1.0f );
		} else {
			out.secondaryBiomeId = bestId;
			out.primaryWeight01 = 1.0f;
			out.secondaryWeight01 = 0.0f;
			out.ecotoneBlend01 = 0.0f;
		}
	}

	const float ecotoneThresh = owClamp( u.ecotoneBlendThreshold01, 0.0f, 1.0f );
	if ( out.ecotoneBlend01 >= ecotoneThresh ) {
		out.flags |= kBiomeResultInEcotone;
	}
	if ( out.roadExclusionMask01 > 0.05f ) {
		out.flags |= kBiomeResultRoadExcluded;
	}
	return out;
}

// ============================================================================
// 2. Vista & Landmark ("Weenie") Sightline Horizon Raymarcher (CPU/GPU)
// ============================================================================
ORRA_OW_NODISCARD inline float sampleHeightfieldBilinear( ORRA_OW_DEV_PTR float* heights,
														  VistaHeightfieldUniforms u, float worldXM,
														  float worldYM ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;
	if ( u.gridWidth == 0u || u.gridHeight == 0u ) {
		return 0.0f;
	}
	const float invCell = 1.0f / owMax( u.cellSizeM, 1.0e-3f );
	const float gx = owClamp( ( worldXM - u.originXM ) * invCell, 0.0f, float( u.gridWidth - 1u ) );
	const float gy = owClamp( ( worldYM - u.originYM ) * invCell, 0.0f, float( u.gridHeight - 1u ) );

	const uint32_t x0 = uint32_t( owFloor( gx ) );
	const uint32_t y0 = uint32_t( owFloor( gy ) );
	const uint32_t x1 = ( x0 + 1u < u.gridWidth ) ? ( x0 + 1u ) : x0;
	const uint32_t y1 = ( y0 + 1u < u.gridHeight ) ? ( y0 + 1u ) : y0;

	const float tx = gx - float( x0 );
	const float ty = gy - float( y0 );

	const float h00 = heights[y0 * u.gridWidth + x0];
	const float h10 = heights[y0 * u.gridWidth + x1];
	const float h01 = heights[y1 * u.gridWidth + x0];
	const float h11 = heights[y1 * u.gridWidth + x1];

	const float h0 = owLerp( h00, h10, tx );
	const float h1 = owLerp( h01, h11, tx );
	return owLerp( h0, h1, ty );
}

ORRA_OW_NODISCARD inline VistaSightlineResultGpu
evalVistaSightline( VistaObserverQueryGpu obs, LandmarkWeenieRecord lm, ORRA_OW_DEV_PTR float* heights,
					VistaHeightfieldUniforms u ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;

	VistaSightlineResultGpu res;
	res.landmarkId = lm.landmarkId;
	res.unobstructed01 = 0.0f;
	res.skySilhouetteContrast01 = 0.0f;
	res.goldenRatioFramingScore01 = 0.0f;
	res.angularHeightDeg = 0.0f;
	res.distanceM = 0.0f;
	res.occlusionHeightM = 0.0f;
	res.flags = kVistaFlagNone;

	if ( ( lm.flags & kLandmarkFlagActive ) == 0u ) {
		return res;
	}

	const OpenWorldVec3 peakPos = makeVec3( lm.worldPosM.x, lm.worldPosM.y, lm.worldPosM.z + lm.peakHeightM );
	const OpenWorldVec3 eyePos =
		makeVec3( obs.observerPosM.x, obs.observerPosM.y, obs.observerPosM.z + obs.horizonClearanceBiasM );
	const OpenWorldVec3 rel = vecSub( peakPos, eyePos );
	const float horizDistM = owSqrt( rel.x * rel.x + rel.y * rel.y );
	const float distM = vecLength( rel );
	res.distanceM = distM;

	const float effMaxDist = owMin( u.maxSightlineDistM, lm.maxViewDistM );
	if ( distM <= 1.0e-3f || distM < lm.minViewDistM || distM > effMaxDist ) {
		res.flags |= kVistaFlagOutOfRange;
		return res;
	}

	// Vertical angular height of landmark silhouette in degrees.
	res.angularHeightDeg = owAtan( owMax( lm.peakHeightM, 0.0f ) / owMax( horizDistM, 1.0f ) ) * kOwRadToDeg;

	// Adaptive cell-bounded conservative terrain-horizon raymarch along segment from observer eye to
	// landmark peak (stopping at 96% to avoid self-base hit) so thin ridges/towers are never skipped over 5-20 km!
	const uint32_t minSteps = ( u.raymarchSteps > 4u ) ? u.raymarchSteps : 4u;
	float maxOvershootM = 0.0f;
	if ( u.gridWidth > 0u && u.gridHeight > 0u ) {
		const float cellStepM = owMax( u.cellSizeM, 1.0f );
		const float cfgStepM = ( u.rayStepM > 1.0e-3f ) ? owMin( u.rayStepM, cellStepM ) : cellStepM;
		const float targetStepM = owMax( cfgStepM * 0.75f, 1.0f );
		const float marchSpanM = horizDistM * 0.96f;
		const uint32_t adaptiveSteps = uint32_t( owFloor( marchSpanM / targetStepM ) ) + 1u;
		const uint32_t maxAdaptiveSteps = 2048u;
		const uint32_t steps = ( adaptiveSteps > minSteps )
								   ? ( ( adaptiveSteps < maxAdaptiveSteps ) ? adaptiveSteps : maxAdaptiveSteps )
								   : minSteps;
		const float actualStepM = marchSpanM / float( steps );
		const bool needsSubRefine = ( actualStepM > targetStepM );
		const float invSteps = 1.0f / float( steps );
		for ( uint32_t s = 0u; s < steps; ++s ) {
			const float t = ( float( s ) + 0.5f ) * invSteps * 0.96f;
			const float rx = eyePos.x + rel.x * t;
			const float ry = eyePos.y + rel.y * t;
			const float rayZ = eyePos.z + rel.z * t;
			const float terrZ = sampleHeightfieldBilinear( heights, u, rx, ry );
			const float overshoot = terrZ - rayZ;
			if ( overshoot > maxOvershootM ) {
				maxOvershootM = overshoot;
			}
			// On extreme >20 km sightlines exceeding the step cap, refine any near-grazing interval with
			// 4 sub-steps so sub-interval ridges and towers are conservatively caught.
			if ( needsSubRefine && overshoot > -25.0f ) {
				const float t0 = float( s ) * invSteps * 0.96f;
				const float dtSub = invSteps * 0.96f * 0.25f;
				for ( uint32_t k = 0u; k < 4u; ++k ) {
					const float tk = t0 + ( float( k ) + 0.5f ) * dtSub;
					const float sx = eyePos.x + rel.x * tk;
					const float sy = eyePos.y + rel.y * tk;
					const float sRayZ = eyePos.z + rel.z * tk;
					const float sTerrZ = sampleHeightfieldBilinear( heights, u, sx, sy );
					const float sOver = sTerrZ - sRayZ;
					if ( sOver > maxOvershootM ) {
						maxOvershootM = sOver;
					}
				}
			}
		}
	}

	res.occlusionHeightM = maxOvershootM;
	const float occMargin = owMax( u.occlusionMarginM, 0.05f );
	if ( maxOvershootM <= 0.0f ) {
		res.unobstructed01 = 1.0f;
	} else if ( maxOvershootM >= occMargin ) {
		res.unobstructed01 = 0.0f;
	} else {
		res.unobstructed01 = 1.0f - owSmoothstep( 0.0f, occMargin, maxOvershootM );
	}

	if ( res.unobstructed01 <= kOwEpsilon ) {
		return res;
	}
	res.flags |= kVistaFlagVisible;

	// Backdrop skyline elevation probe slightly beyond the landmark to measure true sky-silhouette break.
	const float peakElevRad = owAtan2( rel.z, owMax( horizDistM, 1.0f ) );
	float maxBgElevRad = peakElevRad - 0.15f;
	if ( u.gridWidth > 0u && u.gridHeight > 0u ) {
		maxBgElevRad = -kOwHalfPi;
		for ( uint32_t b = 1u; b <= 4u; ++b ) {
			const float tb = 1.0f + float( b ) * 0.08f;
			const float bx = eyePos.x + rel.x * tb;
			const float by = eyePos.y + rel.y * tb;
			const float bgH = sampleHeightfieldBilinear( heights, u, bx, by );
			const float bgHoriz = owMax( horizDistM * tb, 1.0f );
			const float bgElev = owAtan2( bgH - eyePos.z, bgHoriz );
			if ( bgElev > maxBgElevRad ) {
				maxBgElevRad = bgElev;
			}
		}
	}

	const float skyClearRad = peakElevRad - maxBgElevRad;
	const float skyBreak01 = owSmoothstep( -0.01f, 0.045f, skyClearRad );
	if ( skyBreak01 > 0.5f ) {
		res.flags |= kVistaFlagSkySilhouette;
	}
	const float visRange = owMax( owMin( obs.atmosphericVisRangeM, u.skyHorizonFadeDistM ), 100.0f );
	const float atmoTrans = owExp( -distM / ( visRange * 1.45f ) );
	const float widthFactor = owClamp( lm.silhouetteWidthM / owMax( lm.peakHeightM * 0.25f, 1.0f ), 0.35f, 1.0f );
	res.skySilhouetteContrast01 =
		owClamp( res.unobstructed01 * ( 0.20f + 0.80f * skyBreak01 ) * atmoTrans *
					 owClamp( lm.intrinsicContrast01, 0.0f, 1.0f ) * widthFactor,
				 0.0f, 1.0f );

	// Right-handed Z-up camera projection for Golden-Ratio compositional framing score.
	const OpenWorldVec3 fwd = vecNormalizeOr( obs.viewForward, makeVec3( 1.0f, 0.0f, 0.0f ) );
	const OpenWorldVec3 worldUp =
		( owAbs( fwd.z ) < 0.995f ) ? makeVec3( 0.0f, 0.0f, 1.0f ) : makeVec3( 0.0f, 1.0f, 0.0f );
	const OpenWorldVec3 right = vecNormalizeOr( vecCross( fwd, worldUp ), makeVec3( 0.0f, -1.0f, 0.0f ) );
	const OpenWorldVec3 up = vecCross( right, fwd );

	const float depthM = vecDot( rel, fwd );
	if ( depthM > 0.05f ) {
		const float halfTanY = owMax( owTan( 0.5f * owClamp( obs.vFovRad, 0.1f, 2.8f ) ), 0.05f );
		const float halfTanX = halfTanY * owMax( obs.aspectRatio, 0.25f );
		const float ndcX = vecDot( rel, right ) / ( depthM * halfTanX );
		const float ndcY = vecDot( rel, up ) / ( depthM * halfTanY );

		if ( owAbs( ndcX ) <= 1.0f && owAbs( ndcY ) <= 1.0f ) {
			res.flags |= kVistaFlagInFrustum;
			const float uScreen = 0.5f * ( ndcX + 1.0f );
			const float vScreen = 0.5f * ( ndcY + 1.0f );
			const float phiA = owClamp( u.goldenRatioTarget01, 0.5f, 0.75f );
			const float phiB = 1.0f - phiA;

			// Minimum squared distance to the 4 golden-ratio compositional power points.
			const float dxA = uScreen - phiA;
			const float dxB = uScreen - phiB;
			const float dyA = vScreen - phiA;
			const float dyB = vScreen - phiB;
			const float d2_00 = dxA * dxA + dyA * dyA;
			const float d2_10 = dxB * dxB + dyA * dyA;
			const float d2_01 = dxA * dxA + dyB * dyB;
			const float d2_11 = dxB * dxB + dyB * dyB;
			const float minD2 = owMin( owMin( d2_00, d2_10 ), owMin( d2_01, d2_11 ) );

			const float posScore = owExp( -minD2 / ( 2.0f * 0.24f * 0.24f ) );
			const float angDiff = res.angularHeightDeg - u.idealAngularHeightDeg;
			const float angSpan = owMax( u.angularHeightSpanDeg, 1.0f );
			const float sizeScore = owExp( -( angDiff * angDiff ) / ( angSpan * angSpan ) );
			const float edgeMargin =
				owSmoothstep( 0.0f, 0.10f, owMin( owMin( uScreen, 1.0f - uScreen ), owMin( vScreen, 1.0f - vScreen ) ) );

			res.goldenRatioFramingScore01 =
				owClamp( res.unobstructed01 * edgeMargin * posScore * ( 0.35f + 0.65f * sizeScore ), 0.0f, 1.0f );
		}
	}

	return res;
}

// ============================================================================
// 3. Spatial Priority-Blended SDF Environment Zone Volume Resolver (CPU/GPU)
// ============================================================================
ORRA_OW_NODISCARD inline float evalEnvironmentZoneSdfM( EnvironmentZoneVolumeGpu z,
														OpenWorldVec3 worldPosM ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;
	const OpenWorldVec3 rel = vecSub( worldPosM, z.centerM );

	// Rotate XY into local frame by -yawRad (exact for oriented boxes; invariant for sphere/cylinder).
	float lx = rel.x;
	float ly = rel.y;
	if ( owAbs( z.yawRad ) > kOwEpsilon && z.shapeKind == kZoneBox ) {
		const float c = owCos( -z.yawRad );
		const float s = owSin( -z.yawRad );
		lx = rel.x * c - rel.y * s;
		ly = rel.x * s + rel.y * c;
	}
	const float lz = rel.z;

	if ( z.shapeKind == kZoneBox ) {
		const float qx = owAbs( lx ) - owMax( z.halfExtentsOrRadius.x, 0.0f );
		const float qy = owAbs( ly ) - owMax( z.halfExtentsOrRadius.y, 0.0f );
		const float qz = owAbs( lz ) - owMax( z.halfExtentsOrRadius.z, 0.0f );
		const float ox = owMax( qx, 0.0f );
		const float oy = owMax( qy, 0.0f );
		const float oz = owMax( qz, 0.0f );
		const float outDist = owSqrt( ox * ox + oy * oy + oz * oz );
		const float inDist = owMin( owMax( qx, owMax( qy, qz ) ), 0.0f );
		return outDist + inDist;
	}

	if ( z.shapeKind == kZoneCylinder ) {
		const float radialDist = owSqrt( lx * lx + ly * ly ) - owMax( z.halfExtentsOrRadius.x, 0.0f );
		const float vertDist = owAbs( lz ) - owMax( z.halfExtentsOrRadius.z, 0.0f );
		const float orad = owMax( radialDist, 0.0f );
		const float overt = owMax( vertDist, 0.0f );
		const float outDist = owSqrt( orad * orad + overt * overt );
		const float inDist = owMin( owMax( radialDist, vertDist ), 0.0f );
		return outDist + inDist;
	}

	// Default: kZoneSphere (radius in halfExtentsOrRadius.x).
	const float dist = owSqrt( lx * lx + ly * ly + lz * lz );
	return dist - owMax( z.halfExtentsOrRadius.x, 0.0f );
}

// Smooth C1 Hermite SDF blend weight: 1 inside core (sdf <= 0), 0 outside (sdf >= blendMarginM).
ORRA_OW_NODISCARD inline float evalEnvironmentZoneWeight01( EnvironmentZoneVolumeGpu z,
															OpenWorldVec3 worldPosM ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;
	if ( ( z.flags & kZoneFlagActive ) == 0u ) {
		return 0.0f;
	}
	const float sdf = evalEnvironmentZoneSdfM( z, worldPosM );
	if ( sdf <= 0.0f ) {
		return 1.0f;
	}
	const float margin = owMax( z.blendMarginM, 1.0e-4f );
	if ( sdf >= margin ) {
		return 0.0f;
	}
	return 1.0f - owSmoothstep( 0.0f, margin, sdf );
}

ORRA_OW_NODISCARD inline ResolvedEnvironmentZoneState
evalEnvironmentZonesAtPoint( EnvironmentZoneQueryGpu q, ORRA_OW_DEV_PTR EnvironmentZoneVolumeGpu* zones,
							 EnvironmentZoneDispatchUniforms u ) ORRA_OW_NOEXCEPT {
	using namespace biome_detail;

	ResolvedEnvironmentZoneState out;
	out.primarySoundscapeId = u.defaultSoundscapeId;
	out.secondarySoundscapeId = u.defaultSoundscapeId;
	out.soundscapeBlend01 = 0.0f;
	out.reverbRt60Sec = u.defaultReverbRt60Sec;
	out.reverbWet01 = u.defaultReverbWet01;
	out.fogTintRgb = u.defaultFogTintRgb;
	out.exposureBiasEv = u.defaultExposureBiasEv;
	out.saturationScale = u.defaultSaturationScale;
	out.temperatureShiftK = u.defaultTemperatureShiftK;
	out.portalOcclusion01 = 0.0f;
	out.activeZoneCount = 0u;
	out.flags = kResolvedZoneFlagNone;
	out.exteriorSoundscapeGain01 = owClamp( q.exteriorAmbientGain01, 0.0f, 2.0f );
	out.primaryWeight01 = 1.0f;

	float curPrimaryW = 1.0f;
	uint32_t curPrimaryId = u.defaultSoundscapeId;
	float curSecondaryW = 0.0f;
	uint32_t curSecondaryId = u.defaultSoundscapeId;

	float curOpenness = 1.0f;
	float curWeatherDamp = 0.0f;
	float curInteriorWeight = 0.0f;

	const float portalSlope = owMax( u.portalAttenuationSlope, 0.05f );
	const float prioInvSharp = 1.0f / owMax( u.priorityDominanceSharpness, 0.1f );

	// Count total active overlapping zones and composite strictly in ascending priority order
	// (equal-priority zones weighted-averaged together, higher-priority zones smoothly overriding
	// via C1 Hermite alpha-over -> guaranteed zero pops across overlapping volumes & doorways!).
	bool hasPrevPrio = false;
	int32_t prevPrio = 0;

	for ( uint32_t pass = 0u; pass < u.zoneCount; ++pass ) {
		bool foundNext = false;
		int32_t nextPrio = 0;

		for ( uint32_t i = 0u; i < u.zoneCount; ++i ) {
			const EnvironmentZoneVolumeGpu z = zones[i];
			const float w = evalEnvironmentZoneWeight01( z, q.worldPosM );
			if ( w <= 0.0f ) {
				continue;
			}
			if ( !hasPrevPrio || z.priority > prevPrio ) {
				if ( !foundNext || z.priority < nextPrio ) {
					foundNext = true;
					nextPrio = z.priority;
				}
			}
		}

		if ( !foundNext ) {
			break;
		}

		float sumW = 0.0f;
		float prodOneMinusW = 1.0f;
		float sumRt60 = 0.0f;
		float sumWet = 0.0f;
		OpenWorldVec3 sumFog = makeVec3( 0.0f, 0.0f, 0.0f );
		float sumExp = 0.0f;
		float sumSat = 0.0f;
		float sumTemp = 0.0f;
		float sumOpenness = 0.0f;
		float sumWeatherDamp = 0.0f;
		float sumInterior = 0.0f;

		uint32_t tierBestSoundId = u.defaultSoundscapeId;
		float tierBestSoundW = 0.0f;
		uint32_t tierSecondSoundId = u.defaultSoundscapeId;
		float tierSecondSoundW = 0.0f;

		for ( uint32_t i = 0u; i < u.zoneCount; ++i ) {
			const EnvironmentZoneVolumeGpu z = zones[i];
			if ( z.priority != nextPrio ) {
				continue;
			}
			const float w = evalEnvironmentZoneWeight01( z, q.worldPosM );
			if ( w <= 0.0f ) {
				continue;
			}

			out.activeZoneCount += 1u;
			sumW += w;
			prodOneMinusW *= ( 1.0f - owClamp( w, 0.0f, 1.0f ) );

			sumRt60 += w * z.reverbRt60Sec;
			sumWet += w * owClamp( z.reverbWet01, 0.0f, 1.0f );
			sumFog.x += w * z.fogTintRgb.x;
			sumFog.y += w * z.fogTintRgb.y;
			sumFog.z += w * z.fogTintRgb.z;
			sumExp += w * z.exposureBiasEv;
			sumSat += w * z.saturationScale;
			sumTemp += w * z.temperatureShiftK;

			const float effOpen = owPow( owClamp( z.portalOpenness01, 0.0f, 1.0f ), portalSlope );
			sumOpenness += w * effOpen;
			sumWeatherDamp += w * owClamp( z.weatherDamping01, 0.0f, 1.0f );
			const float isInt = ( ( z.flags & kZoneFlagInteriorPortal ) != 0u ) ? 1.0f : 0.0f;
			sumInterior += w * isInt;
		}

		// Sum equal-priority weights by distinct soundscapeId BEFORE selecting top two so the
		// result is strictly invariant to zone insertion order (e.g. [1,2,3,3] always picks (3,1)).
		if ( sumW > kOwEpsilon ) {
			for ( uint32_t i = 0u; i < u.zoneCount; ++i ) {
				const EnvironmentZoneVolumeGpu zi = zones[i];
				if ( zi.priority != nextPrio ) {
					continue;
				}
				const float wi = evalEnvironmentZoneWeight01( zi, q.worldPosM );
				if ( wi <= 0.0f ) {
					continue;
				}
				const uint32_t sid = zi.soundscapeId;

				bool seenEarlier = false;
				for ( uint32_t prev = 0u; prev < i; ++prev ) {
					const EnvironmentZoneVolumeGpu zp = zones[prev];
					if ( zp.priority == nextPrio && zp.soundscapeId == sid &&
						 evalEnvironmentZoneWeight01( zp, q.worldPosM ) > 0.0f ) {
						seenEarlier = true;
						break;
					}
				}
				if ( seenEarlier ) {
					continue;
				}

				float totalSidW = wi;
				for ( uint32_t j = i + 1u; j < u.zoneCount; ++j ) {
					const EnvironmentZoneVolumeGpu zj = zones[j];
					if ( zj.priority == nextPrio && zj.soundscapeId == sid ) {
						const float wj = evalEnvironmentZoneWeight01( zj, q.worldPosM );
						if ( wj > 0.0f ) {
							totalSidW += wj;
						}
					}
				}

				if ( totalSidW > tierBestSoundW ||
					 ( totalSidW == tierBestSoundW && tierBestSoundW > 0.0f && sid < tierBestSoundId ) ) {
					if ( tierBestSoundW > 0.0f ) {
						tierSecondSoundId = tierBestSoundId;
						tierSecondSoundW = tierBestSoundW;
					}
					tierBestSoundId = sid;
					tierBestSoundW = totalSidW;
				} else if ( totalSidW > tierSecondSoundW ||
							( totalSidW == tierSecondSoundW && tierSecondSoundW > 0.0f &&
							  sid < tierSecondSoundId ) ) {
					tierSecondSoundId = sid;
					tierSecondSoundW = totalSidW;
				}
			}
		}

		if ( sumW > kOwEpsilon ) {
			const float invSumW = 1.0f / sumW;
			const float rawAlpha = owClamp( 1.0f - prodOneMinusW, 0.0f, 1.0f );
			const float alpha = owClamp( owPow( rawAlpha, prioInvSharp ), 0.0f, 1.0f );

			out.reverbRt60Sec = owLerp( out.reverbRt60Sec, sumRt60 * invSumW, alpha );
			out.reverbWet01 = owLerp( out.reverbWet01, sumWet * invSumW, alpha );
			out.fogTintRgb =
				vecLerp( out.fogTintRgb, makeVec3( sumFog.x * invSumW, sumFog.y * invSumW, sumFog.z * invSumW ),
						 alpha );
			out.exposureBiasEv = owLerp( out.exposureBiasEv, sumExp * invSumW, alpha );
			out.saturationScale = owLerp( out.saturationScale, sumSat * invSumW, alpha );
			out.temperatureShiftK = owLerp( out.temperatureShiftK, sumTemp * invSumW, alpha );
			curOpenness = owLerp( curOpenness, sumOpenness * invSumW, alpha );
			curWeatherDamp = owLerp( curWeatherDamp, sumWeatherDamp * invSumW, alpha );
			curInteriorWeight = owLerp( curInteriorWeight, sumInterior * invSumW, alpha );

			// Update top-2 soundscape crossfade weights continuously (zero pops across tier takeover & equal-priority overlap).
			const float keep = 1.0f - alpha;
			curPrimaryW *= keep;
			curSecondaryW *= keep;

			const float tierSoundSum = owMax( tierBestSoundW + tierSecondSoundW, kOwEpsilon );
			const float addBest = alpha * ( tierBestSoundW / tierSoundSum );
			const float addSecond = alpha * ( tierSecondSoundW / tierSoundSum );

			if ( addBest > kOwEpsilon ) {
				if ( tierBestSoundId == curPrimaryId ) {
					curPrimaryW += addBest;
				} else if ( tierBestSoundId == curSecondaryId ) {
					curSecondaryW += addBest;
				} else if ( addBest >= curSecondaryW ) {
					curSecondaryId = tierBestSoundId;
					curSecondaryW = addBest;
				}
				if ( curSecondaryW > curPrimaryW ) {
					const uint32_t tmpId = curPrimaryId;
					const float tmpW = curPrimaryW;
					curPrimaryId = curSecondaryId;
					curPrimaryW = curSecondaryW;
					curSecondaryId = tmpId;
					curSecondaryW = tmpW;
				}
			}
			if ( addSecond > kOwEpsilon && tierSecondSoundId != tierBestSoundId ) {
				if ( tierSecondSoundId == curPrimaryId ) {
					curPrimaryW += addSecond;
				} else if ( tierSecondSoundId == curSecondaryId ) {
					curSecondaryW += addSecond;
				} else if ( addSecond >= curSecondaryW ) {
					curSecondaryId = tierSecondSoundId;
					curSecondaryW = addSecond;
				}
				if ( curSecondaryW > curPrimaryW ) {
					const uint32_t tmpId = curPrimaryId;
					const float tmpW = curPrimaryW;
					curPrimaryId = curSecondaryId;
					curPrimaryW = curSecondaryW;
					curSecondaryId = tmpId;
					curSecondaryW = tmpW;
				}
			}
		}

		prevPrio = nextPrio;
		hasPrevPrio = true;
	}

	// Apply smooth time-of-day and weather ambient mood modulation on unsheltered exterior fraction.
	const float unsheltered01 = owClamp( 1.0f - curWeatherDamp, 0.0f, 1.0f );
	const float nightFactor01 = 0.5f * ( 1.0f + owCos( kOwTwoPi * owClamp( q.timeOfDay01, 0.0f, 1.0f ) ) );
	out.temperatureShiftK += u.nightTempShiftK * nightFactor01 * unsheltered01;

	const float weather01 = owClamp( q.weatherIntensity01, 0.0f, 1.0f );
	const float weatherDarken = 1.0f - 0.18f * weather01 * unsheltered01;
	out.fogTintRgb = makeVec3( owClamp( out.fogTintRgb.x * weatherDarken, 0.0f, 4.0f ),
							   owClamp( out.fogTintRgb.y * weatherDarken, 0.0f, 4.0f ),
							   owClamp( out.fogTintRgb.z * weatherDarken, 0.0f, 4.0f ) );

	// Finalize soundscape crossfade & portal occlusion attenuation.
	const float soundSum = curPrimaryW + curSecondaryW;
	if ( soundSum > kOwEpsilon ) {
		out.primarySoundscapeId = curPrimaryId;
		out.primaryWeight01 = owClamp( curPrimaryW / soundSum, 0.0f, 1.0f );
		if ( curSecondaryW > kOwEpsilon && curSecondaryId != curPrimaryId ) {
			out.secondarySoundscapeId = curSecondaryId;
			out.soundscapeBlend01 = owClamp( curSecondaryW / soundSum, 0.0f, 1.0f );
		} else {
			out.secondarySoundscapeId = curPrimaryId;
			out.soundscapeBlend01 = 0.0f;
		}
	}

	out.portalOcclusion01 = owClamp( 1.0f - curOpenness, 0.0f, 1.0f );
	const float weatherGainScale = 1.0f + u.weatherSoundscapeBoost * weather01 * unsheltered01;
	out.exteriorSoundscapeGain01 =
		owClamp( q.exteriorAmbientGain01 * ( 1.0f - out.portalOcclusion01 ) * weatherGainScale, 0.0f, 2.0f );

	if ( out.activeZoneCount == 0u ) {
		out.flags |= kResolvedZoneFlagFallbackOnly;
	}
	if ( out.portalOcclusion01 > 0.05f ) {
		out.flags |= kResolvedZoneFlagPortalOccluded;
	}
	if ( curInteriorWeight > 0.5f ) {
		out.flags |= kResolvedZoneFlagInteriorDominant;
	}

	return out;
}

} // namespace openworld
} // namespace world
} // namespace engine

#undef ORRA_OW_CONST
#undef ORRA_OW_INIT
#undef ORRA_OW_THREAD
#undef ORRA_OW_DEV_PTR
#undef ORRA_OW_NOEXCEPT
#undef ORRA_OW_NODISCARD

#endif // ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_H_INCLUDED
