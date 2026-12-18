#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_HPP_INCLUDED

// ============================================================================
// OrraMetal Open-World Crafting Lane 4:
//   Artist-Facing Ecological Biome Composer & Micro-Story Vignettes
//   + Sightline / Vista / Landmark ("Weenie") & Organic Wayfinding Director
//   + Spatial Priority-Blended Environment Zone Volumes
//
// Host C++20 Engine, Strict Mirrored JSON Config Schema, Deterministic CPU
// Solvers & Metal 3.1 GPU Compute Engine
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::world::openworld {

// ============================================================================
// Mirrored Configuration Schema (Zero Hard-Coded Policy Caps!)
// Mirrored path:
//   Engine/Config/World/OpenWorld/biome_composer_vista_director_and_zone_volumes_config.json
// ============================================================================

struct OpenWorldCraftingBudgetsConfig {
	uint32_t maxBiomeDefinitions = 64u;
	uint32_t maxBiomeGridSamples = 16384u;
	uint32_t maxAssemblageRules = 128u;
	uint32_t maxAssemblageChildrenPerParent = 16u;
	uint32_t maxAssemblageInstances = 8192u;
	uint32_t maxVignettes = 256u;
	uint32_t maxVignetteCandidates = 2048u;
	uint32_t maxLandmarks = 128u;
	uint32_t maxVistaObservers = 64u;
	uint32_t maxSightlineRaymarchSteps = 64u;
	uint32_t maxHeightfieldWidth = 256u;
	uint32_t maxHeightfieldHeight = 256u;
	uint32_t maxWayfindingCues = 128u;
	uint32_t maxEncounterPacingBeats = 512u;
	uint32_t maxEnvironmentZoneVolumes = 256u;
	uint32_t maxZoneQueries = 4096u;
	uint32_t maxVramBudgetBytes = 8388608u; // 8 MiB default cap (configurable upward)

	[[nodiscard]] bool operator==( const OpenWorldCraftingBudgetsConfig& ) const noexcept = default;
};

struct BiomeComposerConfig {
	uint32_t fallbackBiomeId = 0u;
	float globalEcotoneSharpness = 1.0f;
	float roadExclusionWidthM = 6.0f;
	float roadExclusionSoftBandM = 4.0f;
	float baseSoilFertilityDepthM = 1.2f;
	float ecotoneBlendThreshold01 = 0.05f;

	[[nodiscard]] bool operator==( const BiomeComposerConfig& ) const noexcept = default;
};

struct MicroStoryVignetteConfig {
	float minVignetteSpacingM = 45.0f;
	float minSuitabilityScore01 = 0.45f;
	float campsiteMaxWaterDistM = 65.0f;
	float campsiteMinShelter01 = 0.40f;
	float logBridgeMinSpanM = 4.0f;
	float logBridgeMaxSpanM = 24.0f;
	float ridgeShrineMinProminenceM = 25.0f;
	float watchtowerMinProminenceM = 30.0f;
	float clearingMinRoadDistM = 35.0f;

	[[nodiscard]] bool operator==( const MicroStoryVignetteConfig& ) const noexcept = default;
};

struct VistaDirectorConfig {
	float maxSightlineDistM = 4000.0f;
	float occlusionMarginM = 3.5f;
	float goldenRatioTarget01 = 0.618034f;
	float idealAngularHeightDeg = 12.0f;
	float angularHeightSpanDeg = 18.0f;
	float skyHorizonFadeDistM = 2500.0f;
	float wayfindingTriggerPriority01 = 0.50f;
	float wayfindingCueRangeM = 180.0f;

	[[nodiscard]] bool operator==( const VistaDirectorConfig& ) const noexcept = default;
};

struct EncounterPacingConfig {
	float minEncounterSpacingM = 60.0f;
	float maxDeadZoneSpacingM = 320.0f;
	float overlapWarningFactor = 1.0f;
	float highThreatThreshold01 = 0.70f;
	float minHighThreatSpacingM = 110.0f;

	[[nodiscard]] bool operator==( const EncounterPacingConfig& ) const noexcept = default;
};

struct EnvironmentZoneVolumesConfig {
	uint32_t defaultSoundscapeId = 1u;
	float defaultReverbRt60Sec = 0.35f;
	float defaultReverbWet01 = 0.12f;
	engine::core::ConfigVec3 defaultFogTintRgb{ 0.76f, 0.83f, 0.91f };
	float defaultExposureBiasEv = 0.0f;
	float defaultSaturationScale = 1.0f;
	float defaultTemperatureShiftK = 0.0f;
	float portalAttenuationSlope = 1.6f;
	float priorityDominanceSharpness = 1.0f;
	float weatherSoundscapeBoost = 0.35f;
	float nightTempShiftK = -450.0f;

	[[nodiscard]] bool operator==( const EnvironmentZoneVolumesConfig& ) const noexcept = default;
};

struct OpenWorldCraftingConfig {
	bool enabled = true;
	uint32_t deterministicSeed = 4207913u;
	bool strictZeroAllocSteadyState = true;
	OpenWorldCraftingBudgetsConfig budgets{};
	BiomeComposerConfig biomeComposer{};
	MicroStoryVignetteConfig vignettes{};
	VistaDirectorConfig vistaDirector{};
	EncounterPacingConfig encounterPacing{};
	EnvironmentZoneVolumesConfig zoneVolumes{};

	[[nodiscard]] bool operator==( const OpenWorldCraftingConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t hfTexels =
			uint64_t( budgets.maxHeightfieldWidth ) * uint64_t( budgets.maxHeightfieldHeight );
		const uint64_t vistaPairs =
			uint64_t( budgets.maxVistaObservers ) * uint64_t( budgets.maxLandmarks );
		uint64_t bytes = 0ull;
		bytes += uint64_t( budgets.maxBiomeDefinitions ) * sizeof( BiomeRuleProfileGpu );
		bytes += uint64_t( budgets.maxBiomeGridSamples ) * sizeof( BiomeTerrainSampleGpu );
		bytes += uint64_t( budgets.maxBiomeGridSamples ) * sizeof( BiomeResolveResultGpu );
		bytes += hfTexels * sizeof( float );
		bytes += uint64_t( budgets.maxLandmarks ) * sizeof( LandmarkWeenieRecord );
		bytes += uint64_t( budgets.maxVistaObservers ) * sizeof( VistaObserverQueryGpu );
		bytes += vistaPairs * sizeof( VistaSightlineResultGpu );
		bytes += uint64_t( budgets.maxEnvironmentZoneVolumes ) * sizeof( EnvironmentZoneVolumeGpu );
		bytes += uint64_t( budgets.maxZoneQueries ) * sizeof( EnvironmentZoneQueryGpu );
		bytes += uint64_t( budgets.maxZoneQueries ) * sizeof( ResolvedEnvironmentZoneState );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const uint64_t hfTexels =
			uint64_t( budgets.maxHeightfieldWidth ) * uint64_t( budgets.maxHeightfieldHeight );
		const uint64_t vistaPairs =
			uint64_t( budgets.maxVistaObservers ) * uint64_t( budgets.maxLandmarks );
		return deterministicSeed >= 1u && budgets.maxBiomeDefinitions >= 1u &&
			   budgets.maxBiomeGridSamples >= 1u && budgets.maxAssemblageRules >= 1u &&
			   budgets.maxAssemblageChildrenPerParent >= 1u && budgets.maxAssemblageInstances >= 1u &&
			   budgets.maxVignettes >= 1u && budgets.maxVignetteCandidates >= 1u &&
			   budgets.maxLandmarks >= 1u && budgets.maxVistaObservers >= 1u &&
			   budgets.maxSightlineRaymarchSteps >= 4u && budgets.maxHeightfieldWidth >= 2u &&
			   budgets.maxHeightfieldHeight >= 2u && hfTexels <= ( uint64_t( 1u ) << 24u ) &&
			   vistaPairs <= ( uint64_t( 1u ) << 24u ) && budgets.maxWayfindingCues >= 1u &&
			   budgets.maxEncounterPacingBeats >= 2u && budgets.maxEnvironmentZoneVolumes >= 1u &&
			   budgets.maxZoneQueries >= 1u && budgets.maxVramBudgetBytes >= 65536u &&
			   biomeComposer.globalEcotoneSharpness >= 0.05f && biomeComposer.roadExclusionSoftBandM >= 0.05f &&
			   biomeComposer.baseSoilFertilityDepthM >= 0.05f &&
			   vignettes.logBridgeMinSpanM < vignettes.logBridgeMaxSpanM &&
			   vistaDirector.maxSightlineDistM >= 10.0f && vistaDirector.occlusionMarginM >= 0.05f &&
			   vistaDirector.goldenRatioTarget01 >= 0.50f && vistaDirector.goldenRatioTarget01 <= 0.75f &&
			   encounterPacing.minEncounterSpacingM < encounterPacing.maxDeadZoneSpacingM &&
			   encounterPacing.minHighThreatSpacingM >= encounterPacing.minEncounterSpacingM &&
			   zoneVolumes.portalAttenuationSlope >= 0.05f &&
			   zoneVolumes.priorityDominanceSharpness >= 0.1f;
	}

	[[nodiscard]] static engine::core::ConfigResult<OpenWorldCraftingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		OpenWorldCraftingConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.deterministicSeed = r.requireUintAtLeast( "deterministic_seed", 1u );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			// Lower-bounded unsigned integer checks so upward overrides work without policy ceilings.
			cfg.budgets.maxBiomeDefinitions = b.requireUintAtLeast( "max_biome_definitions", 1u );
			cfg.budgets.maxBiomeGridSamples = b.requireUintAtLeast( "max_biome_grid_samples", 1u );
			cfg.budgets.maxAssemblageRules = b.requireUintAtLeast( "max_assemblage_rules", 1u );
			cfg.budgets.maxAssemblageChildrenPerParent =
				b.requireUintAtLeast( "max_assemblage_children_per_parent", 1u );
			cfg.budgets.maxAssemblageInstances = b.requireUintAtLeast( "max_assemblage_instances", 1u );
			cfg.budgets.maxVignettes = b.requireUintAtLeast( "max_vignettes", 1u );
			cfg.budgets.maxVignetteCandidates = b.requireUintAtLeast( "max_vignette_candidates", 1u );
			cfg.budgets.maxLandmarks = b.requireUintAtLeast( "max_landmarks", 1u );
			cfg.budgets.maxVistaObservers = b.requireUintAtLeast( "max_vista_observers", 1u );
			cfg.budgets.maxSightlineRaymarchSteps =
				b.requireUintAtLeast( "max_sightline_raymarch_steps", 4u );
			cfg.budgets.maxHeightfieldWidth = b.requireUintAtLeast( "max_heightfield_width", 2u, 4096u );
			cfg.budgets.maxHeightfieldHeight = b.requireUintAtLeast( "max_heightfield_height", 2u, 4096u );
			cfg.budgets.maxWayfindingCues = b.requireUintAtLeast( "max_wayfinding_cues", 1u );
			cfg.budgets.maxEncounterPacingBeats = b.requireUintAtLeast( "max_encounter_pacing_beats", 2u );
			cfg.budgets.maxEnvironmentZoneVolumes =
				b.requireUintAtLeast( "max_environment_zone_volumes", 1u );
			cfg.budgets.maxZoneQueries = b.requireUintAtLeast( "max_zone_queries", 1u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );

			if ( b.ok() && uint64_t( cfg.budgets.maxHeightfieldWidth ) *
							   uint64_t( cfg.budgets.maxHeightfieldHeight ) >
							   ( uint64_t( 1u ) << 24u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "max_heightfield_height",
						"heightfield total texel count exceeds 32-bit safe memory bound" );
			}
			if ( b.ok() && uint64_t( cfg.budgets.maxVistaObservers ) * uint64_t( cfg.budgets.maxLandmarks ) >
							   ( uint64_t( 1u ) << 24u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "max_vista_observers",
						"vista observer * landmark pair count exceeds 32-bit safe memory bound" );
			}
		} );

		r.requireObject( "biome_composer", [&]( engine::core::ConfigReader& bc ) {
			cfg.biomeComposer.fallbackBiomeId = bc.requireUintAtLeast( "fallback_biome_id", 0u );
			cfg.biomeComposer.globalEcotoneSharpness =
				bc.requireFloat( "global_ecotone_sharpness", 0.05f, 20.0f );
			cfg.biomeComposer.roadExclusionWidthM = bc.requireFloat( "road_exclusion_width_m", 0.0f, 500.0f );
			cfg.biomeComposer.roadExclusionSoftBandM =
				bc.requireFloat( "road_exclusion_soft_band_m", 0.05f, 500.0f );
			cfg.biomeComposer.baseSoilFertilityDepthM =
				bc.requireFloat( "base_soil_fertility_depth_m", 0.05f, 50.0f );
			cfg.biomeComposer.ecotoneBlendThreshold01 =
				bc.requireFloat( "ecotone_blend_threshold_01", 0.0f, 0.99f );
		} );

		r.requireObject( "vignettes", [&]( engine::core::ConfigReader& vg ) {
			cfg.vignettes.minVignetteSpacingM = vg.requireFloat( "min_vignette_spacing_m", 1.0f, 5000.0f );
			cfg.vignettes.minSuitabilityScore01 = vg.requireFloat( "min_suitability_score_01", 0.0f, 1.0f );
			cfg.vignettes.campsiteMaxWaterDistM =
				vg.requireFloat( "campsite_max_water_dist_m", 1.0f, 2000.0f );
			cfg.vignettes.campsiteMinShelter01 = vg.requireFloat( "campsite_min_shelter_01", 0.0f, 1.0f );
			cfg.vignettes.logBridgeMinSpanM = vg.requireFloat( "log_bridge_min_span_m", 0.5f, 200.0f );
			cfg.vignettes.logBridgeMaxSpanM = vg.requireFloat( "log_bridge_max_span_m", 1.0f, 500.0f );
			cfg.vignettes.ridgeShrineMinProminenceM =
				vg.requireFloat( "ridge_shrine_min_prominence_m", 1.0f, 2000.0f );
			cfg.vignettes.watchtowerMinProminenceM =
				vg.requireFloat( "watchtower_min_prominence_m", 1.0f, 2000.0f );
			cfg.vignettes.clearingMinRoadDistM = vg.requireFloat( "clearing_min_road_dist_m", 0.0f, 2000.0f );
			if ( vg.ok() && cfg.vignettes.logBridgeMinSpanM >= cfg.vignettes.logBridgeMaxSpanM ) {
				vg.fail( engine::core::ConfigErrorCode::RangeViolation, "log_bridge_max_span_m",
						 "log_bridge_max_span_m must be strictly > log_bridge_min_span_m" );
			}
		} );

		r.requireObject( "vista_director", [&]( engine::core::ConfigReader& vd ) {
			cfg.vistaDirector.maxSightlineDistM = vd.requireFloat( "max_sightline_dist_m", 10.0f, 100000.0f );
			cfg.vistaDirector.occlusionMarginM = vd.requireFloat( "occlusion_margin_m", 0.05f, 500.0f );
			cfg.vistaDirector.goldenRatioTarget01 = vd.requireFloat( "golden_ratio_target_01", 0.50f, 0.75f );
			cfg.vistaDirector.idealAngularHeightDeg =
				vd.requireFloat( "ideal_angular_height_deg", 0.5f, 80.0f );
			cfg.vistaDirector.angularHeightSpanDeg = vd.requireFloat( "angular_height_span_deg", 0.5f, 90.0f );
			cfg.vistaDirector.skyHorizonFadeDistM =
				vd.requireFloat( "sky_horizon_fade_dist_m", 50.0f, 100000.0f );
			cfg.vistaDirector.wayfindingTriggerPriority01 =
				vd.requireFloat( "wayfinding_trigger_priority_01", 0.0f, 1.0f );
			cfg.vistaDirector.wayfindingCueRangeM = vd.requireFloat( "wayfinding_cue_range_m", 5.0f, 5000.0f );
		} );

		r.requireObject( "encounter_pacing", [&]( engine::core::ConfigReader& ep ) {
			cfg.encounterPacing.minEncounterSpacingM =
				ep.requireFloat( "min_encounter_spacing_m", 1.0f, 5000.0f );
			cfg.encounterPacing.maxDeadZoneSpacingM =
				ep.requireFloat( "max_dead_zone_spacing_m", 5.0f, 50000.0f );
			cfg.encounterPacing.overlapWarningFactor =
				ep.requireFloat( "overlap_warning_factor", 0.1f, 5.0f );
			cfg.encounterPacing.highThreatThreshold01 =
				ep.requireFloat( "high_threat_threshold_01", 0.05f, 1.0f );
			cfg.encounterPacing.minHighThreatSpacingM =
				ep.requireFloat( "min_high_threat_spacing_m", 1.0f, 10000.0f );
			if ( ep.ok() &&
				 cfg.encounterPacing.minEncounterSpacingM >= cfg.encounterPacing.maxDeadZoneSpacingM ) {
				ep.fail( engine::core::ConfigErrorCode::RangeViolation, "max_dead_zone_spacing_m",
						 "max_dead_zone_spacing_m must be strictly > min_encounter_spacing_m" );
			}
			if ( ep.ok() &&
				 cfg.encounterPacing.minHighThreatSpacingM < cfg.encounterPacing.minEncounterSpacingM ) {
				ep.fail( engine::core::ConfigErrorCode::RangeViolation, "min_high_threat_spacing_m",
						 "min_high_threat_spacing_m must be >= min_encounter_spacing_m" );
			}
		} );

		r.requireObject( "zone_volumes", [&]( engine::core::ConfigReader& zv ) {
			cfg.zoneVolumes.defaultSoundscapeId = zv.requireUintAtLeast( "default_soundscape_id", 0u );
			cfg.zoneVolumes.defaultReverbRt60Sec = zv.requireFloat( "default_reverb_rt60_sec", 0.01f, 30.0f );
			cfg.zoneVolumes.defaultReverbWet01 = zv.requireFloat( "default_reverb_wet_01", 0.0f, 1.0f );
			cfg.zoneVolumes.defaultFogTintRgb = zv.requireVec3( "default_fog_tint_rgb", 0.0f, 4.0f );
			cfg.zoneVolumes.defaultExposureBiasEv = zv.requireFloat( "default_exposure_bias_ev", -16.0f, 16.0f );
			cfg.zoneVolumes.defaultSaturationScale = zv.requireFloat( "default_saturation_scale", 0.0f, 4.0f );
			cfg.zoneVolumes.defaultTemperatureShiftK =
				zv.requireFloat( "default_temperature_shift_k", -8000.0f, 8000.0f );
			cfg.zoneVolumes.portalAttenuationSlope = zv.requireFloat( "portal_attenuation_slope", 0.05f, 16.0f );
			cfg.zoneVolumes.priorityDominanceSharpness =
				zv.requireFloat( "priority_dominance_sharpness", 0.1f, 16.0f );
			cfg.zoneVolumes.weatherSoundscapeBoost = zv.requireFloat( "weather_soundscape_boost", 0.0f, 4.0f );
			cfg.zoneVolumes.nightTempShiftK = zv.requireFloat( "night_temp_shift_k", -6000.0f, 6000.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OpenWorldCraftingConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<OpenWorldCraftingConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"cross-field OpenWorldCraftingConfig invariant violated",
			} );
		}
		return engine::core::configOk<OpenWorldCraftingConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OpenWorldCraftingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OpenWorldCraftingConfig>(
			"World/OpenWorld/BiomeComposerVistaDirectorAndZoneVolumes" );
	}
};

static_assert( std::is_trivially_copyable_v<OpenWorldCraftingConfig> );

// ============================================================================
// Convenience Authoring Builders (100% Engine-Generic)
// ============================================================================

[[nodiscard]] inline BiomeRuleProfileGpu
makeBiomeRule( uint32_t biomeId, float altMinM, float altMaxM, float slopeMaxRad, float tempMinK,
			   float tempMaxK, float precipMinMmYr, float precipMaxMmYr, float soilDepthMinM,
			   float waterProxMaxM = 0.0f, float ecotoneSoftness = 1.0f, float priority = 1.0f,
			   uint32_t flags = kBiomeFlagActive ) noexcept {
	BiomeRuleProfileGpu r{};
	r.biomeId = biomeId;
	r.altMinM = altMinM;
	r.altMaxM = altMaxM;
	r.slopeMaxRad = slopeMaxRad;
	r.tempMinK = tempMinK;
	r.tempMaxK = tempMaxK;
	r.precipMinMmYr = precipMinMmYr;
	r.precipMaxMmYr = precipMaxMmYr;
	r.soilDepthMinM = soilDepthMinM;
	r.waterProxMaxM = waterProxMaxM;
	r.ecotoneSoftness = ecotoneSoftness;
	r.priority = priority;
	r.flags = flags;
	return r;
}

[[nodiscard]] inline EcologicalAssemblageChild
makeAssemblageChild( AssemblageAssetKind kind, float minRadiusM, float maxRadiusM, float shadeAffinity01,
					 float moistureAffinity01, float spawnProb01, uint32_t maxPerParent,
					 uint32_t flags = kAssemblageFlagActive ) noexcept {
	EcologicalAssemblageChild c{};
	c.childAssetKind = kind;
	c.minRadiusM = minRadiusM;
	c.maxRadiusM = maxRadiusM;
	c.shadeAffinity01 = shadeAffinity01;
	c.moistureAffinity01 = moistureAffinity01;
	c.spawnProb01 = spawnProb01;
	c.maxPerParent = maxPerParent;
	c.flags = flags;
	return c;
}

[[nodiscard]] inline LandmarkWeenieRecord
makeLandmarkWeenie( uint32_t landmarkId, float xM, float yM, float zM, float peakHeightM,
					float silhouetteWidthM, float visualPriority01 = 1.0f,
					uint32_t flags = kLandmarkFlagActive | kLandmarkFlagHeroWeenie,
					float intrinsicContrast01 = 0.88f ) noexcept {
	LandmarkWeenieRecord lm{};
	lm.worldPosM = biome_detail::makeVec3( xM, yM, zM );
	lm.peakHeightM = peakHeightM;
	lm.silhouetteWidthM = silhouetteWidthM;
	lm.visualPriority01 = visualPriority01;
	lm.landmarkId = landmarkId;
	lm.flags = flags;
	lm.minViewDistM = 20.0f;
	lm.maxViewDistM = 4000.0f;
	lm.intrinsicContrast01 = intrinsicContrast01;
	lm.regionTag = 0u;
	return lm;
}

[[nodiscard]] inline EnvironmentZoneVolumeGpu
makeEnvironmentZone( uint32_t zoneId, EnvironmentZoneShapeKind shape, OpenWorldVec3 centerM,
					 OpenWorldVec3 halfExtentsOrRadius, float blendMarginM, int32_t priority,
					 uint32_t soundscapeId, float reverbRt60Sec, float reverbWet01,
					 OpenWorldVec3 fogTintRgb, float exposureBiasEv = 0.0f, float saturationScale = 1.0f,
					 float temperatureShiftK = 0.0f, float portalOpenness01 = 1.0f,
					 uint32_t flags = kZoneFlagActive, float weatherDamping01 = 0.0f,
					 float yawRad = 0.0f ) noexcept {
	EnvironmentZoneVolumeGpu z{};
	z.centerM = centerM;
	z.shapeKind = shape;
	z.halfExtentsOrRadius = halfExtentsOrRadius;
	z.blendMarginM = blendMarginM;
	z.priority = priority;
	z.soundscapeId = soundscapeId;
	z.reverbRt60Sec = reverbRt60Sec;
	z.reverbWet01 = reverbWet01;
	z.fogTintRgb = fogTintRgb;
	z.exposureBiasEv = exposureBiasEv;
	z.saturationScale = saturationScale;
	z.temperatureShiftK = temperatureShiftK;
	z.portalOpenness01 = portalOpenness01;
	z.flags = flags;
	z.yawRad = yawRad;
	z.weatherDamping01 = weatherDamping01;
	z.timeOfDayBias01 = 0.0f;
	z.zoneId = zoneId;
	return z;
}

// ============================================================================
// Host C++20 Engine: OpenWorldCraftingDirector
//   - Zero-cost disabled path (0 allocations & early-outs when enabled == false)
//   - Zero steady-state heap allocations after init()
//   - Exact deterministic parity with Metal 3.1 compute kernels
// ============================================================================

class OpenWorldCraftingDirector {
	struct ScoredVignetteCandidate {
		uint32_t siteIndex = 0u;
		uint32_t vignetteKind = kVigCampsite;
		float score01 = 0.0f;
		float yawRad = 0.0f;
		float radiusM = 8.0f;
		uint32_t flags = kVignetteFlagNone;
	};

	OpenWorldCraftingConfig cfg_{};
	bool initialized_ = false;

	std::vector<BiomeRuleProfileGpu> biomeRules_{};
	std::vector<EcologicalAssemblageChild> assemblageRules_{};
	std::vector<AssemblageSpawnInstance> assemblageInstances_{};
	std::vector<MicroStoryVignette> vignettes_{};
	std::vector<ScoredVignetteCandidate> vignetteScratch_{};
	std::vector<LandmarkWeenieRecord> landmarks_{};
	std::vector<WayfindingCue> wayfindingCues_{};
	std::vector<EncounterBeatRecord> encounterBeats_{};
	std::vector<EnvironmentZoneVolumeGpu> envZones_{};

	std::vector<float> heightfield_{};
	float heightfieldOriginXM_ = 0.0f;
	float heightfieldOriginYM_ = 0.0f;
	float heightfieldCellSizeM_ = 10.0f;
	uint32_t heightfieldWidth_ = 0u;
	uint32_t heightfieldHeight_ = 0u;

	[[nodiscard]] static float finiteOr( float v, float fallback ) noexcept {
		return std::isfinite( v ) ? v : fallback;
	}

	[[nodiscard]] static float dist2D( OpenWorldVec3 a, OpenWorldVec3 b ) noexcept {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		return std::sqrt( dx * dx + dy * dy );
	}

	[[nodiscard]] static float dist3D( OpenWorldVec3 a, OpenWorldVec3 b ) noexcept {
		const float dx = a.x - b.x;
		const float dy = a.y - b.y;
		const float dz = a.z - b.z;
		return std::sqrt( dx * dx + dy * dy + dz * dz );
	}

public:
	OpenWorldCraftingDirector() = default;

	explicit OpenWorldCraftingDirector( const OpenWorldCraftingConfig& cfg ) { init( cfg ); }

	void init( const OpenWorldCraftingConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = false;

		biomeRules_.clear();
		assemblageRules_.clear();
		assemblageInstances_.clear();
		vignettes_.clear();
		vignetteScratch_.clear();
		landmarks_.clear();
		wayfindingCues_.clear();
		encounterBeats_.clear();
		envZones_.clear();
		heightfield_.clear();
		heightfieldWidth_ = 0u;
		heightfieldHeight_ = 0u;
		heightfieldOriginXM_ = 0.0f;
		heightfieldOriginYM_ = 0.0f;
		heightfieldCellSizeM_ = 10.0f;

		// Zero-cost disabled path: release all host storage so disabled directors hold 0 bytes.
		if ( !cfg_.enabled ) {
			biomeRules_.shrink_to_fit();
			assemblageRules_.shrink_to_fit();
			assemblageInstances_.shrink_to_fit();
			vignettes_.shrink_to_fit();
			vignetteScratch_.shrink_to_fit();
			landmarks_.shrink_to_fit();
			wayfindingCues_.shrink_to_fit();
			encounterBeats_.shrink_to_fit();
			envZones_.shrink_to_fit();
			heightfield_.shrink_to_fit();
			initialized_ = true;
			return;
		}
		if ( !cfg_.isValid() ) {
			throw std::invalid_argument( "OpenWorldCraftingDirector::init received invalid config" );
		}

		// Pre-allocate all working pools once so steady-state execution allocates 0 bytes.
		biomeRules_.reserve( cfg_.budgets.maxBiomeDefinitions );
		assemblageRules_.reserve( cfg_.budgets.maxAssemblageRules );
		assemblageInstances_.reserve( cfg_.budgets.maxAssemblageInstances );
		vignettes_.reserve( cfg_.budgets.maxVignettes );
		vignetteScratch_.reserve( cfg_.budgets.maxVignetteCandidates );
		landmarks_.reserve( cfg_.budgets.maxLandmarks );
		wayfindingCues_.reserve( cfg_.budgets.maxWayfindingCues );
		encounterBeats_.reserve( cfg_.budgets.maxEncounterPacingBeats );
		envZones_.reserve( cfg_.budgets.maxEnvironmentZoneVolumes );
		heightfield_.reserve( size_t( cfg_.budgets.maxHeightfieldWidth ) *
							  size_t( cfg_.budgets.maxHeightfieldHeight ) );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const OpenWorldCraftingConfig& config() const noexcept { return cfg_; }

	void clearAll() noexcept {
		biomeRules_.clear();
		assemblageRules_.clear();
		assemblageInstances_.clear();
		vignettes_.clear();
		vignetteScratch_.clear();
		landmarks_.clear();
		wayfindingCues_.clear();
		encounterBeats_.clear();
		envZones_.clear();
		heightfield_.clear();
		heightfieldWidth_ = 0u;
		heightfieldHeight_ = 0u;
	}

	void clearBiomeRules() noexcept { biomeRules_.clear(); }
	void clearAssemblageRules() noexcept { assemblageRules_.clear(); }
	void clearLandmarks() noexcept { landmarks_.clear(); }
	void clearEncounterBeats() noexcept { encounterBeats_.clear(); }
	void clearEnvironmentZones() noexcept { envZones_.clear(); }

	// ------------------------------------------------------------------------
	// Authoring Registration API (Strictly Bounded, 0 Steady-State Allocations)
	// ------------------------------------------------------------------------
	[[nodiscard]] uint32_t registerBiomeRule( BiomeRuleProfileGpu rule ) noexcept {
		if ( !isEnabled() || biomeRules_.size() >= cfg_.budgets.maxBiomeDefinitions ) {
			return kOwInvalidIndex;
		}
		rule.altMinM = finiteOr( rule.altMinM, -100.0f );
		rule.altMaxM = std::max( rule.altMinM + 1.0f, finiteOr( rule.altMaxM, rule.altMinM + 100.0f ) );
		rule.slopeMaxRad = std::clamp( finiteOr( rule.slopeMaxRad, 1.2f ), 0.01f, kOwHalfPi );
		rule.tempMinK = finiteOr( rule.tempMinK, 250.0f );
		rule.tempMaxK = std::max( rule.tempMinK + 0.5f, finiteOr( rule.tempMaxK, rule.tempMinK + 20.0f ) );
		rule.precipMinMmYr = std::max( 0.0f, finiteOr( rule.precipMinMmYr, 0.0f ) );
		rule.precipMaxMmYr =
			std::max( rule.precipMinMmYr + 1.0f, finiteOr( rule.precipMaxMmYr, rule.precipMinMmYr + 500.0f ) );
		rule.soilDepthMinM = std::max( 0.0f, finiteOr( rule.soilDepthMinM, 0.0f ) );
		rule.waterProxMaxM = std::max( 0.0f, finiteOr( rule.waterProxMaxM, 0.0f ) );
		rule.ecotoneSoftness = std::max( 0.05f, finiteOr( rule.ecotoneSoftness, 1.0f ) );
		rule.priority = std::max( 0.01f, finiteOr( rule.priority, 1.0f ) );
		const uint32_t idx = static_cast<uint32_t>( biomeRules_.size() );
		biomeRules_.push_back( rule );
		return idx;
	}

	[[nodiscard]] uint32_t registerAssemblageRule( EcologicalAssemblageChild rule ) noexcept {
		if ( !isEnabled() || assemblageRules_.size() >= cfg_.budgets.maxAssemblageRules ) {
			return kOwInvalidIndex;
		}
		rule.minRadiusM = std::max( 0.05f, finiteOr( rule.minRadiusM, 0.5f ) );
		rule.maxRadiusM = std::max( rule.minRadiusM, finiteOr( rule.maxRadiusM, rule.minRadiusM + 1.0f ) );
		rule.shadeAffinity01 = std::clamp( finiteOr( rule.shadeAffinity01, 0.5f ), 0.0f, 1.0f );
		rule.moistureAffinity01 = std::clamp( finiteOr( rule.moistureAffinity01, 0.5f ), 0.0f, 1.0f );
		rule.spawnProb01 = std::clamp( finiteOr( rule.spawnProb01, 0.5f ), 0.0f, 1.0f );
		rule.maxPerParent = std::min( rule.maxPerParent, cfg_.budgets.maxAssemblageChildrenPerParent );
		const uint32_t idx = static_cast<uint32_t>( assemblageRules_.size() );
		assemblageRules_.push_back( rule );
		return idx;
	}

	[[nodiscard]] uint32_t registerLandmark( LandmarkWeenieRecord lm ) noexcept {
		if ( !isEnabled() || landmarks_.size() >= cfg_.budgets.maxLandmarks ) {
			return kOwInvalidIndex;
		}
		lm.peakHeightM = std::max( 0.5f, finiteOr( lm.peakHeightM, 25.0f ) );
		lm.silhouetteWidthM = std::max( 0.5f, finiteOr( lm.silhouetteWidthM, 10.0f ) );
		lm.visualPriority01 = std::clamp( finiteOr( lm.visualPriority01, 0.8f ), 0.0f, 1.0f );
		lm.minViewDistM = std::max( 1.0f, finiteOr( lm.minViewDistM, 20.0f ) );
		lm.maxViewDistM = std::max( lm.minViewDistM + 1.0f, finiteOr( lm.maxViewDistM, 4000.0f ) );
		lm.intrinsicContrast01 = std::clamp( finiteOr( lm.intrinsicContrast01, 0.85f ), 0.0f, 1.0f );
		const uint32_t idx = static_cast<uint32_t>( landmarks_.size() );
		landmarks_.push_back( lm );
		return idx;
	}

	[[nodiscard]] uint32_t registerEncounterBeat( EncounterBeatRecord beat ) noexcept {
		if ( !isEnabled() || encounterBeats_.size() >= cfg_.budgets.maxEncounterPacingBeats ) {
			return kOwInvalidIndex;
		}
		beat.threatIntensity01 = std::clamp( finiteOr( beat.threatIntensity01, 0.5f ), 0.0f, 1.0f );
		beat.engagementRadiusM = std::max( 1.0f, finiteOr( beat.engagementRadiusM, 20.0f ) );
		const uint32_t idx = static_cast<uint32_t>( encounterBeats_.size() );
		encounterBeats_.push_back( beat );
		return idx;
	}

	[[nodiscard]] uint32_t registerEnvironmentZone( EnvironmentZoneVolumeGpu zone ) noexcept {
		if ( !isEnabled() || envZones_.size() >= cfg_.budgets.maxEnvironmentZoneVolumes ) {
			return kOwInvalidIndex;
		}
		zone.halfExtentsOrRadius.x = std::max( 0.05f, finiteOr( zone.halfExtentsOrRadius.x, 10.0f ) );
		zone.halfExtentsOrRadius.y = std::max( 0.05f, finiteOr( zone.halfExtentsOrRadius.y, 10.0f ) );
		zone.halfExtentsOrRadius.z = std::max( 0.05f, finiteOr( zone.halfExtentsOrRadius.z, 10.0f ) );
		zone.blendMarginM = std::max( 0.05f, finiteOr( zone.blendMarginM, 5.0f ) );
		zone.reverbRt60Sec = std::clamp( finiteOr( zone.reverbRt60Sec, 0.4f ), 0.01f, 30.0f );
		zone.reverbWet01 = std::clamp( finiteOr( zone.reverbWet01, 0.2f ), 0.0f, 1.0f );
		zone.portalOpenness01 = std::clamp( finiteOr( zone.portalOpenness01, 1.0f ), 0.0f, 1.0f );
		zone.weatherDamping01 = std::clamp( finiteOr( zone.weatherDamping01, 0.0f ), 0.0f, 1.0f );
		const uint32_t idx = static_cast<uint32_t>( envZones_.size() );
		envZones_.push_back( zone );
		return idx;
	}

	[[nodiscard]] bool setEnvironmentZonePortalOpenness( uint32_t zoneIndex, float openness01 ) noexcept {
		if ( !isEnabled() || zoneIndex >= envZones_.size() ) {
			return false;
		}
		envZones_[zoneIndex].portalOpenness01 = std::clamp( finiteOr( openness01, 1.0f ), 0.0f, 1.0f );
		return true;
	}

	[[nodiscard]] bool setHeightfield( float originXM, float originYM, float cellSizeM, uint32_t width,
									   uint32_t height, std::span<const float> heights ) noexcept {
		if ( !isEnabled() || width < 2u || height < 2u || width > cfg_.budgets.maxHeightfieldWidth ||
			 height > cfg_.budgets.maxHeightfieldHeight || cellSizeM <= 1.0e-3f ) {
			return false;
		}
		const size_t count = size_t( width ) * size_t( height );
		if ( heights.size() < count ) {
			return false;
		}
		heightfieldOriginXM_ = finiteOr( originXM, 0.0f );
		heightfieldOriginYM_ = finiteOr( originYM, 0.0f );
		heightfieldCellSizeM_ = finiteOr( cellSizeM, 10.0f );
		heightfieldWidth_ = width;
		heightfieldHeight_ = height;
		heightfield_.resize( count ); // Within pre-reserved capacity -> 0 steady-state allocs!
		for ( size_t i = 0u; i < count; ++i ) {
			heightfield_[i] = finiteOr( heights[i], 0.0f );
		}
		return true;
	}

	// Read-only views.
	[[nodiscard]] std::span<const BiomeRuleProfileGpu> biomeRules() const noexcept { return biomeRules_; }
	[[nodiscard]] std::span<const EcologicalAssemblageChild> assemblageRules() const noexcept {
		return assemblageRules_;
	}
	[[nodiscard]] std::span<const AssemblageSpawnInstance> assemblageInstances() const noexcept {
		return assemblageInstances_;
	}
	[[nodiscard]] std::span<const MicroStoryVignette> placedVignettes() const noexcept { return vignettes_; }
	[[nodiscard]] std::span<const LandmarkWeenieRecord> landmarks() const noexcept { return landmarks_; }
	[[nodiscard]] std::span<const WayfindingCue> wayfindingCues() const noexcept { return wayfindingCues_; }
	[[nodiscard]] std::span<const EncounterBeatRecord> encounterBeats() const noexcept {
		return encounterBeats_;
	}
	[[nodiscard]] std::span<const EnvironmentZoneVolumeGpu> environmentZones() const noexcept {
		return envZones_;
	}
	[[nodiscard]] std::span<const float> heightfieldData() const noexcept { return heightfield_; }
	[[nodiscard]] uint32_t heightfieldWidth() const noexcept { return heightfieldWidth_; }
	[[nodiscard]] uint32_t heightfieldHeight() const noexcept { return heightfieldHeight_; }

	// ------------------------------------------------------------------------
	// Shared Uniform Builders (CPU & Metal 3.1 GPU Dispatch Parity)
	// ------------------------------------------------------------------------
	[[nodiscard]] BiomeGridDispatchUniforms buildBiomeUniforms( uint32_t sampleCount ) const noexcept {
		BiomeGridDispatchUniforms u{};
		u.sampleCount = std::min( sampleCount, cfg_.budgets.maxBiomeGridSamples );
		u.ruleCount = static_cast<uint32_t>( biomeRules_.size() );
		u.roadExclusionWidthM = cfg_.biomeComposer.roadExclusionWidthM;
		u.roadExclusionSoftBandM = cfg_.biomeComposer.roadExclusionSoftBandM;
		u.globalEcotoneSharpness = cfg_.biomeComposer.globalEcotoneSharpness;
		u.baseSoilFertilityDepthM = cfg_.biomeComposer.baseSoilFertilityDepthM;
		u.fallbackBiomeId = cfg_.biomeComposer.fallbackBiomeId;
		u.flags = isEnabled() ? 1u : 0u;
		u.ecotoneBlendThreshold01 = cfg_.biomeComposer.ecotoneBlendThreshold01;
		u.reserved0 = 0u;
		u.reserved1 = 0u;
		u.reserved2 = 0u;
		return u;
	}

	[[nodiscard]] VistaHeightfieldUniforms buildVistaUniforms( uint32_t observerCount ) const noexcept {
		VistaHeightfieldUniforms u{};
		u.originXM = heightfieldOriginXM_;
		u.originYM = heightfieldOriginYM_;
		u.cellSizeM = heightfieldCellSizeM_;
		u.rayStepM = std::max( heightfieldCellSizeM_ * 0.5f, 1.0f );
		u.gridWidth = heightfieldWidth_;
		u.gridHeight = heightfieldHeight_;
		u.observerCount = std::min( observerCount, cfg_.budgets.maxVistaObservers );
		u.landmarkCount = static_cast<uint32_t>( landmarks_.size() );
		u.raymarchSteps = cfg_.budgets.maxSightlineRaymarchSteps;
		u.goldenRatioTarget01 = cfg_.vistaDirector.goldenRatioTarget01;
		u.idealAngularHeightDeg = cfg_.vistaDirector.idealAngularHeightDeg;
		u.angularHeightSpanDeg = cfg_.vistaDirector.angularHeightSpanDeg;
		u.maxSightlineDistM = cfg_.vistaDirector.maxSightlineDistM;
		u.occlusionMarginM = cfg_.vistaDirector.occlusionMarginM;
		u.skyHorizonFadeDistM = cfg_.vistaDirector.skyHorizonFadeDistM;
		u.flags = isEnabled() ? 1u : 0u;
		return u;
	}

	[[nodiscard]] EnvironmentZoneDispatchUniforms buildZoneUniforms( uint32_t queryCount ) const noexcept {
		EnvironmentZoneDispatchUniforms u{};
		u.queryCount = std::min( queryCount, cfg_.budgets.maxZoneQueries );
		u.zoneCount = static_cast<uint32_t>( envZones_.size() );
		u.defaultSoundscapeId = cfg_.zoneVolumes.defaultSoundscapeId;
		u.defaultReverbRt60Sec = cfg_.zoneVolumes.defaultReverbRt60Sec;
		u.defaultReverbWet01 = cfg_.zoneVolumes.defaultReverbWet01;
		u.defaultFogTintRgb = biome_detail::makeVec3( cfg_.zoneVolumes.defaultFogTintRgb.x,
												   cfg_.zoneVolumes.defaultFogTintRgb.y,
												   cfg_.zoneVolumes.defaultFogTintRgb.z );
		u.defaultExposureBiasEv = cfg_.zoneVolumes.defaultExposureBiasEv;
		u.defaultSaturationScale = cfg_.zoneVolumes.defaultSaturationScale;
		u.defaultTemperatureShiftK = cfg_.zoneVolumes.defaultTemperatureShiftK;
		u.portalAttenuationSlope = cfg_.zoneVolumes.portalAttenuationSlope;
		u.priorityDominanceSharpness = cfg_.zoneVolumes.priorityDominanceSharpness;
		u.weatherSoundscapeBoost = cfg_.zoneVolumes.weatherSoundscapeBoost;
		u.nightTempShiftK = cfg_.zoneVolumes.nightTempShiftK;
		u.flags = isEnabled() ? 1u : 0u;
		return u;
	}

	[[nodiscard]] bool isInEcotone( const BiomeResolveResultGpu& result ) const noexcept {
		return result.ecotoneBlend01 >= std::clamp( cfg_.biomeComposer.ecotoneBlendThreshold01, 0.0f, 1.0f );
	}

	// ------------------------------------------------------------------------
	// Solver 1: Whittaker + Terrain Biome & Soft Ecotone Resolver (0 allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] BiomeResolveResultGpu
	resolveBiomeSingleCpu( const BiomeTerrainSampleGpu& sample ) const noexcept {
		if ( !isEnabled() ) {
			return BiomeResolveResultGpu{};
		}
		const BiomeGridDispatchUniforms u = buildBiomeUniforms( 1u );
		return evalBiomeAtSample( sample, biomeRules_.data(), u );
	}

	void resolveBiomeGridCpu( std::span<const BiomeTerrainSampleGpu> samples,
							  std::span<BiomeResolveResultGpu> outResults ) const noexcept {
		const size_t n =
			std::min<size_t>( std::min( samples.size(), outResults.size() ), cfg_.budgets.maxBiomeGridSamples );
		if ( n == 0u ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outResults[i] = BiomeResolveResultGpu{};
			}
			return;
		}
		const BiomeGridDispatchUniforms u = buildBiomeUniforms( static_cast<uint32_t>( n ) );
		for ( size_t i = 0u; i < n; ++i ) {
			outResults[i] = evalBiomeAtSample( samples[i], biomeRules_.data(), u );
		}
	}

	// ------------------------------------------------------------------------
	// Solver 2A: Hierarchical Ecological Assemblage Spawner (0 allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] std::span<const AssemblageSpawnInstance>
	generateAssemblagesCpu( std::span<const ParentCanopyNode> parents ) noexcept {
		assemblageInstances_.clear();
		if ( !isEnabled() || parents.empty() || assemblageRules_.empty() ) {
			return assemblageInstances_;
		}

		for ( uint32_t pIdx = 0u; pIdx < static_cast<uint32_t>( parents.size() ); ++pIdx ) {
			const ParentCanopyNode& parent = parents[pIdx];
			const float parentShade = std::clamp( finiteOr( parent.shadeStrength01, 0.7f ), 0.0f, 1.0f );
			const float parentMoist = std::clamp( finiteOr( parent.soilMoisture01, 0.6f ), 0.0f, 1.0f );
			const float canopyR = std::max( 0.5f, finiteOr( parent.canopyRadiusM, 4.0f ) );

			for ( uint32_t rIdx = 0u; rIdx < static_cast<uint32_t>( assemblageRules_.size() ); ++rIdx ) {
				const EcologicalAssemblageChild& rule = assemblageRules_[rIdx];
				if ( ( rule.flags & kAssemblageFlagActive ) == 0u || rule.maxPerParent == 0u ) {
					continue;
				}
				const float shadeSuit = 1.0f - 0.55f * std::fabs( parentShade - rule.shadeAffinity01 );
				const float moistSuit = 1.0f - 0.55f * std::fabs( parentMoist - rule.moistureAffinity01 );
				const float effProb = std::clamp( rule.spawnProb01 * shadeSuit * moistSuit, 0.0f, 1.0f );

				const uint32_t maxSlots =
					std::min( rule.maxPerParent, cfg_.budgets.maxAssemblageChildrenPerParent );
				const uint32_t baseSeed = cfg_.deterministicSeed ^ ( parent.stableSeed * 2654435761u ) ^
										  ( pIdx * 2246822519u ) ^ ( rIdx * 3266489917u );
				const float anglePhase = biome_detail::owHash01( baseSeed ^ 0x517cc1b7u ) * kOwTwoPi;

				for ( uint32_t slot = 0u; slot < maxSlots; ++slot ) {
					if ( assemblageInstances_.size() >= cfg_.budgets.maxAssemblageInstances ) {
						return assemblageInstances_;
					}
					const uint32_t slotSeed = baseSeed ^ ( ( slot + 1u ) * 374761393u );
					const float uProb = biome_detail::owHash01( slotSeed );
					if ( uProb > effProb ) {
						continue;
					}

					const float uRad = biome_detail::owHash01( slotSeed ^ 0x9e3779b9u );
					const float uAng = biome_detail::owHash01( slotSeed ^ 0x85ebca6bu );
					const float uScale = biome_detail::owHash01( slotSeed ^ 0xc2b2ae35u );

					float minR = rule.minRadiusM;
					float maxR = rule.maxRadiusM;
					if ( ( rule.flags & kAssemblageFlagScaleWithCanopy ) != 0u ) {
						const float canopyScale = std::clamp( canopyR / 4.5f, 0.5f, 2.5f );
						minR = std::clamp( minR * canopyScale, rule.minRadiusM, rule.maxRadiusM );
						maxR = std::clamp( maxR * canopyScale, minR, rule.maxRadiusM );
					}
					// Area-uniform radial sampling inside annulus [minR, maxR].
					const float rSq = minR * minR + uRad * ( maxR * maxR - minR * minR );
					const float radiusM = std::sqrt( std::max( rSq, 0.0f ) );
					const float theta = anglePhase + float( slot ) * kOwGoldenAngle + ( uAng - 0.5f ) * 0.45f;

					AssemblageSpawnInstance inst{};
					inst.worldPosM = biome_detail::makeVec3( parent.worldPosM.x + radiusM * std::cos( theta ),
														  parent.worldPosM.y + radiusM * std::sin( theta ),
														  parent.worldPosM.z );
					inst.yawRad = biome_detail::owHash01( slotSeed ^ 0x27d4eb2fu ) * kOwTwoPi;
					inst.scale = 0.72f + 0.56f * uScale;
					inst.childAssetKind = rule.childAssetKind;
					inst.parentIndex = pIdx;
					inst.flags = rule.flags;
					assemblageInstances_.push_back( inst );
				}
			}
		}
		return assemblageInstances_;
	}

	// ------------------------------------------------------------------------
	// Solver 2B: Contextual Micro-Story Vignette Scorer & Placer (0 allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] float scoreVignetteKind( const VignetteTerrainSite& site, VignetteKind kind ) const noexcept {
		using namespace biome_detail;
		const float slope = std::max( 0.0f, finiteOr( site.slopeRad, 0.0f ) );
		const float curv = finiteOr( site.curvature, 0.0f );
		const float waterD = std::max( 0.0f, finiteOr( site.waterDistM, 500.0f ) );
		const float roadD = std::max( 0.0f, finiteOr( site.roadDistM, 500.0f ) );
		const float shelter = std::clamp( finiteOr( site.shelter01, 0.0f ), 0.0f, 1.0f );
		const float ravineW = std::max( 0.0f, finiteOr( site.ravineWidthM, 0.0f ) );
		const float prom = std::max( 0.0f, finiteOr( site.prominenceM, 0.0f ) );

		switch ( kind ) {
			case kVigCampsite: {
				const float flat = 1.0f - owSmoothstep( 0.10f, 0.35f, slope );
				const float water = 1.0f - owSmoothstep( 5.0f, cfg_.vignettes.campsiteMaxWaterDistM, waterD );
				const float shelt =
					owSmoothstep( cfg_.vignettes.campsiteMinShelter01 * 0.5f, 0.85f, shelter );
				const float nonRavine = 1.0f - owSmoothstep( 1.0f, 6.0f, ravineW );
				const float gate =
					( water > 0.25f && shelter >= cfg_.vignettes.campsiteMinShelter01 ) ? 1.0f : 0.20f;
				return owClamp( flat * nonRavine * gate * ( 0.50f * water + 0.50f * shelt ), 0.0f, 1.0f );
			}
			case kVigFallenLogBridge: {
				if ( ravineW < cfg_.vignettes.logBridgeMinSpanM * 0.5f ) {
					return 0.0f;
				}
				const float inSpan = owSoftRangeScore( ravineW, cfg_.vignettes.logBridgeMinSpanM,
													   cfg_.vignettes.logBridgeMaxSpanM, 3.0f );
				const float concave = owSmoothstep( 0.05f, 0.45f, -curv );
				const float nearWater = 1.0f - owSmoothstep( 4.0f, 25.0f, waterD );
				return owClamp( inSpan * ( 0.55f * concave + 0.45f * nearWater ), 0.0f, 1.0f );
			}
			case kVigRidgeShrine: {
				const float promScore = owSmoothstep( cfg_.vignettes.ridgeShrineMinProminenceM * 0.6f,
													  cfg_.vignettes.ridgeShrineMinProminenceM * 1.6f, prom );
				const float convex = owSmoothstep( 0.05f, 0.40f, curv );
				const float walkable = 1.0f - owSmoothstep( 0.25f, 0.60f, slope );
				const float offRoad = owSmoothstep( 10.0f, 80.0f, roadD );
				return owClamp( promScore * walkable * ( 0.60f * convex + 0.40f * offRoad ), 0.0f, 1.0f );
			}
			case kVigWildlifeClearing: {
				const float flat = 1.0f - owSmoothstep( 0.08f, 0.28f, slope );
				const float openCanopy = 1.0f - owSmoothstep( 0.15f, 0.55f, shelter );
				const float remote = owSmoothstep( cfg_.vignettes.clearingMinRoadDistM,
												   cfg_.vignettes.clearingMinRoadDistM * 2.5f, roadD );
				const float waterOk = 1.0f - owSmoothstep( 40.0f, 220.0f, waterD );
				const float lowProm = 1.0f - owSmoothstep( 10.0f, 40.0f, prom );
				const float nonRavine = 1.0f - owSmoothstep( 1.0f, 5.0f, ravineW );
				return owClamp( flat * openCanopy * remote * lowProm * nonRavine * ( 0.50f + 0.50f * waterOk ),
								0.0f, 1.0f );
			}
			case kVigRuinedWatchtower: {
				const float promScore = owSmoothstep( cfg_.vignettes.watchtowerMinProminenceM * 0.6f,
													  cfg_.vignettes.watchtowerMinProminenceM * 1.5f, prom );
				const float overlook = owSoftRangeScore( roadD, 15.0f, 180.0f, 30.0f );
				const float buildable = 1.0f - owSmoothstep( 0.18f, 0.45f, slope );
				return owClamp( promScore * buildable * overlook, 0.0f, 1.0f );
			}
		}
		return 0.0f;
	}

	[[nodiscard]] std::span<const MicroStoryVignette>
	placeVignettesCpu( std::span<const VignetteTerrainSite> candidateSites ) noexcept {
		vignettes_.clear();
		vignetteScratch_.clear();
		if ( !isEnabled() || candidateSites.empty() ) {
			return vignettes_;
		}

		const size_t maxSites = std::min<size_t>( candidateSites.size(), cfg_.budgets.maxVignetteCandidates );
		for ( size_t i = 0u; i < maxSites; ++i ) {
			const VignetteTerrainSite& site = candidateSites[i];
			uint32_t bestKind = kVigCampsite;
			float bestScore = 0.0f;
			for ( uint32_t k = 0u; k <= uint32_t( kVigRuinedWatchtower ); ++k ) {
				const float sc = scoreVignetteKind( site, static_cast<VignetteKind>( k ) );
				if ( sc > bestScore ) {
					bestScore = sc;
					bestKind = k;
				}
			}
			if ( bestScore < cfg_.vignettes.minSuitabilityScore01 ) {
				continue;
			}
			const uint32_t h =
				biome_detail::owHashU32( cfg_.deterministicSeed ^ ( uint32_t( i ) * 2654435761u ) ^ bestKind );
			ScoredVignetteCandidate cand{};
			cand.siteIndex = static_cast<uint32_t>( i );
			cand.vignetteKind = bestKind;
			cand.score01 = bestScore;
			cand.yawRad = biome_detail::owHash01( h ) * kOwTwoPi;
			switch ( static_cast<VignetteKind>( bestKind ) ) {
				case kVigCampsite:
					cand.radiusM = 7.5f;
					break;
				case kVigFallenLogBridge:
					cand.radiusM = std::max( 4.0f, 0.5f * site.ravineWidthM + 2.0f );
					break;
				case kVigRidgeShrine:
					cand.radiusM = 6.0f;
					break;
				case kVigWildlifeClearing:
					cand.radiusM = 14.0f;
					break;
				case kVigRuinedWatchtower:
					cand.radiusM = 11.0f;
					break;
			}
			cand.flags = kVignetteFlagActive;
			if ( site.waterDistM <= cfg_.vignettes.campsiteMaxWaterDistM ) {
				cand.flags |= kVignetteFlagNearWater;
			}
			if ( site.shelter01 >= cfg_.vignettes.campsiteMinShelter01 ) {
				cand.flags |= kVignetteFlagSheltered;
			}
			vignetteScratch_.push_back( cand );
		}

		// Deterministic descending suitability sort (std::sort is in-place O(log N) stack -> 0 heap allocs).
		std::sort( vignetteScratch_.begin(), vignetteScratch_.end(),
				   []( const ScoredVignetteCandidate& a, const ScoredVignetteCandidate& b ) noexcept {
					   if ( a.score01 != b.score01 ) {
						   return a.score01 > b.score01;
					   }
					   return a.siteIndex < b.siteIndex;
				   } );

		// Greedy Poisson-like spacing enforcement across placed vignettes.
		const float minSpace = cfg_.vignettes.minVignetteSpacingM;
		for ( const ScoredVignetteCandidate& cand : vignetteScratch_ ) {
			if ( vignettes_.size() >= cfg_.budgets.maxVignettes ) {
				break;
			}
			const VignetteTerrainSite& site = candidateSites[cand.siteIndex];
			bool tooClose = false;
			for ( const MicroStoryVignette& placed : vignettes_ ) {
				const float requiredDist = std::max( minSpace, placed.radiusM + cand.radiusM );
				if ( dist2D( placed.worldPosM, site.worldPosM ) < requiredDist ) {
					tooClose = true;
					break;
				}
			}
			if ( tooClose ) {
				continue;
			}
			MicroStoryVignette vig{};
			vig.worldPosM = site.worldPosM;
			vig.yawRad = cand.yawRad;
			vig.vignetteKind = cand.vignetteKind;
			vig.suitabilityScore01 = cand.score01;
			vig.radiusM = cand.radiusM;
			vig.flags = cand.flags;
			vig.biomeId = site.biomeId;
			vig.seedHash = biome_detail::owHashU32( cfg_.deterministicSeed ^ ( cand.siteIndex * 747796405u ) ^
												 cand.vignetteKind );
			vig.slopeRad = site.slopeRad;
			vig.shelterScore01 = site.shelter01;
			vignettes_.push_back( vig );
		}
		return vignettes_;
	}

	// ------------------------------------------------------------------------
	// Solver 3A: Vista & Landmark ("Weenie") Sightline Raymarcher (0 allocs)
	// ------------------------------------------------------------------------
	void evalVistaSightlinesCpu( std::span<const VistaObserverQueryGpu> observers,
								 std::span<VistaSightlineResultGpu> outResults ) const noexcept {
		const size_t obsCount = std::min<size_t>( observers.size(), cfg_.budgets.maxVistaObservers );
		const size_t lmCount = landmarks_.size();
		const size_t total = obsCount * lmCount;
		if ( total == 0u || outResults.size() < total ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < total; ++i ) {
				outResults[i] = VistaSightlineResultGpu{};
			}
			return;
		}
		const VistaHeightfieldUniforms u = buildVistaUniforms( static_cast<uint32_t>( obsCount ) );
		const float* hfPtr = heightfield_.empty() ? nullptr : heightfield_.data();
		for ( size_t o = 0u; o < obsCount; ++o ) {
			for ( size_t l = 0u; l < lmCount; ++l ) {
				outResults[o * lmCount + l] = evalVistaSightline( observers[o], landmarks_[l], hfPtr, u );
			}
		}
	}

	// ------------------------------------------------------------------------
	// Solver 3B: Diegetic Organic Wayfinding Cue Director (0 allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] std::span<const WayfindingCue>
	generateWayfindingCuesCpu( const VistaObserverQueryGpu& observer,
							   std::span<const VistaSightlineResultGpu> sightlines ) noexcept {
		wayfindingCues_.clear();
		if ( !isEnabled() || landmarks_.empty() ) {
			return wayfindingCues_;
		}
		const size_t n = std::min( landmarks_.size(), sightlines.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( wayfindingCues_.size() >= cfg_.budgets.maxWayfindingCues ) {
				break;
			}
			const LandmarkWeenieRecord& lm = landmarks_[i];
			const VistaSightlineResultGpu& sr = sightlines[i];
			if ( ( lm.flags & kLandmarkFlagActive ) == 0u ||
				 lm.visualPriority01 < cfg_.vistaDirector.wayfindingTriggerPriority01 ||
				 ( sr.flags & kVistaFlagOutOfRange ) != 0u ) {
				continue;
			}

			const OpenWorldVec3 toLm = biome_detail::vecSub( lm.worldPosM, observer.observerPosM );
			const OpenWorldVec3 dir =
				biome_detail::vecNormalizeOr( toLm, biome_detail::makeVec3( 1.0f, 0.0f, 0.0f ) );

			WayfindingCue cue{};
			cue.targetDir = dir;
			cue.targetLandmarkId = lm.landmarkId;
			cue.rangeM = std::min( cfg_.vistaDirector.wayfindingCueRangeM, std::max( sr.distanceM, 15.0f ) );
			cue.elevationBiasRad =
				std::atan2( ( lm.worldPosM.z + lm.peakHeightM ) - observer.observerPosM.z,
							std::max( std::sqrt( toLm.x * toLm.x + toLm.y * toLm.y ), 1.0f ) );
			cue.flags = kWayfindingFlagActive;

			if ( sr.unobstructed01 >= 0.65f ) {
				// Visible landmark: distant rising smoke plume or wheeling bird flock draws the eye naturally.
				if ( ( lm.flags & kLandmarkFlagEmitsSmoke ) != 0u ) {
					cue.cueKind = kCueDistantSmoke;
					cue.originM = biome_detail::makeVec3( lm.worldPosM.x, lm.worldPosM.y,
													   lm.worldPosM.z + lm.peakHeightM );
				} else if ( sr.distanceM > 220.0f ) {
					cue.cueKind = kCueBirdFlock;
					cue.originM = biome_detail::makeVec3( observer.observerPosM.x + dir.x * 45.0f,
													   observer.observerPosM.y + dir.y * 45.0f,
													   observer.observerPosM.z + 18.0f );
				} else {
					cue.cueKind = kCueSunlitClearing;
					cue.originM = biome_detail::makeVec3( observer.observerPosM.x + dir.x * 28.0f,
													   observer.observerPosM.y + dir.y * 28.0f,
													   observer.observerPosM.z );
				}
				cue.intensity01 =
					std::clamp( lm.visualPriority01 * ( 0.45f + 0.55f * sr.skySilhouetteContrast01 ), 0.1f, 1.0f );
			} else {
				// Occluded landmark behind a ridge: guiding wind petals or ridge cairns lead player toward the pass.
				cue.flags |= kWayfindingFlagOccludedTarget;
				if ( sr.occlusionHeightM > 12.0f ) {
					cue.cueKind = kCueGuidingWindPetals;
					cue.originM = biome_detail::makeVec3( observer.observerPosM.x + dir.x * 12.0f,
													   observer.observerPosM.y + dir.y * 12.0f,
													   observer.observerPosM.z + 2.0f );
				} else {
					cue.cueKind = kCueRidgeCairn;
					cue.originM = biome_detail::makeVec3( observer.observerPosM.x + dir.x * 35.0f,
													   observer.observerPosM.y + dir.y * 35.0f,
													   observer.observerPosM.z );
				}
				cue.intensity01 = std::clamp( lm.visualPriority01 * 0.85f, 0.2f, 1.0f );
			}

			wayfindingCues_.push_back( cue );
		}
		return wayfindingCues_;
	}

	// ------------------------------------------------------------------------
	// Solver 3C: Encounter Pacing Auditor (Stacked Ambushes & Dead Zones)
	// ------------------------------------------------------------------------
	[[nodiscard]] EncounterPacingAuditResult
	auditEncounterPacingCpu( std::span<const EncounterBeatRecord> beats ) const noexcept {
		EncounterPacingAuditResult res{};
		if ( !isEnabled() || beats.empty() ) {
			return res;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( beats.size(), cfg_.budgets.maxEncounterPacingBeats ) );
		res.totalBeats = n;
		if ( n < 2u ) {
			res.pacingHealthScore01 = 1.0f;
			return res;
		}

		float minSpacing = std::numeric_limits<float>::max();
		float maxSeqSpacing = 0.0f;
		float sumSeqSpacing = 0.0f;
		float worstStackedDist = std::numeric_limits<float>::max();

		// 1. Pairwise audit for stacked ambushes & high-intensity fatigue clusters.
		for ( uint32_t i = 0u; i < n; ++i ) {
			for ( uint32_t j = i + 1u; j < n; ++j ) {
				const float d = dist3D( beats[i].worldPosM, beats[j].worldPosM );
				if ( d < minSpacing ) {
					minSpacing = d;
				}
				const float overlapDist = ( beats[i].engagementRadiusM + beats[j].engagementRadiusM ) *
										  cfg_.encounterPacing.overlapWarningFactor;
				const float minAllowed = std::max( cfg_.encounterPacing.minEncounterSpacingM, overlapDist );
				if ( d < minAllowed ) {
					res.stackedAmbushPairs += 1u;
					res.warningFlags |= kPacingWarnStackedAmbush;
					if ( d < worstStackedDist ) {
						worstStackedDist = d;
						res.worstStackedIndexA = i;
						res.worstStackedIndexB = j;
					}
				}
				if ( beats[i].threatIntensity01 >= cfg_.encounterPacing.highThreatThreshold01 &&
					 beats[j].threatIntensity01 >= cfg_.encounterPacing.highThreatThreshold01 &&
					 d < cfg_.encounterPacing.minHighThreatSpacingM ) {
					res.highIntensityClusters += 1u;
					res.warningFlags |= kPacingWarnIntensitySpike;
				}
			}
		}

		// 2. Sequential route corridor audit for dead zones & mean beat cadence.
		for ( uint32_t i = 1u; i < n; ++i ) {
			const float seg = dist3D( beats[i - 1u].worldPosM, beats[i].worldPosM );
			sumSeqSpacing += seg;
			if ( seg > maxSeqSpacing ) {
				maxSeqSpacing = seg;
			}
			if ( seg > cfg_.encounterPacing.maxDeadZoneSpacingM ) {
				res.deadZoneGapCount += 1u;
				res.warningFlags |= kPacingWarnDeadZone;
			}
		}

		res.minBeatSpacingM = minSpacing;
		res.maxBeatSpacingM = maxSeqSpacing;
		res.travelRouteLengthM = sumSeqSpacing;
		res.meanBeatSpacingM = sumSeqSpacing / float( n - 1u );

		const float penalty = 0.28f * float( res.stackedAmbushPairs ) +
							  0.18f * float( res.deadZoneGapCount ) +
							  0.14f * float( res.highIntensityClusters );
		res.pacingHealthScore01 = std::clamp( 1.0f - penalty, 0.0f, 1.0f );
		return res;
	}

	[[nodiscard]] EncounterPacingAuditResult auditRegisteredEncounterPacingCpu() const noexcept {
		return auditEncounterPacingCpu( encounterBeats_ );
	}

	// ------------------------------------------------------------------------
	// Solver 4: Spatial Priority-Blended SDF Environment Zone Volumes (0 allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] ResolvedEnvironmentZoneState
	resolveEnvironmentZoneSingleCpu( const EnvironmentZoneQueryGpu& query ) const noexcept {
		if ( !isEnabled() ) {
			return ResolvedEnvironmentZoneState{};
		}
		const EnvironmentZoneDispatchUniforms u = buildZoneUniforms( 1u );
		return evalEnvironmentZonesAtPoint( query, envZones_.data(), u );
	}

	void resolveEnvironmentZonesCpu( std::span<const EnvironmentZoneQueryGpu> queries,
									 std::span<ResolvedEnvironmentZoneState> outStates ) const noexcept {
		const size_t n =
			std::min<size_t>( std::min( queries.size(), outStates.size() ), cfg_.budgets.maxZoneQueries );
		if ( n == 0u ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outStates[i] = ResolvedEnvironmentZoneState{};
			}
			return;
		}
		const EnvironmentZoneDispatchUniforms u = buildZoneUniforms( static_cast<uint32_t>( n ) );
		for ( size_t i = 0u; i < n; ++i ) {
			outStates[i] = evalEnvironmentZonesAtPoint( queries[i], envZones_.data(), u );
		}
	}
};

} // namespace engine::world::openworld

// ============================================================================
// Metal 3.1 GPU Compute Engine (`#if defined(__OBJC__) && defined(__APPLE__)`)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.budgets.maxVramBudgetBytes (< 8 MiB!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

namespace engine::world::openworld {

class OpenWorldCraftingGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pBiomeGrid_ = nil;
	id<MTLComputePipelineState> pVistaSightlines_ = nil;
	id<MTLComputePipelineState> pEnvZones_ = nil;

	id<MTLBuffer> bufBiomeRules_ = nil;
	id<MTLBuffer> bufBiomeSamples_ = nil;
	id<MTLBuffer> bufBiomeResults_ = nil;

	id<MTLBuffer> bufHeightfield_ = nil;
	id<MTLBuffer> bufLandmarks_ = nil;
	id<MTLBuffer> bufVistaObservers_ = nil;
	id<MTLBuffer> bufVistaResults_ = nil;

	id<MTLBuffer> bufEnvZones_ = nil;
	id<MTLBuffer> bufZoneQueries_ = nil;
	id<MTLBuffer> bufZoneResults_ = nil;

	OpenWorldCraftingConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedBiomeRules_ = 0u;
	uint32_t uploadedLandmarks_ = 0u;
	uint32_t uploadedHeightfieldWidth_ = 0u;
	uint32_t uploadedHeightfieldHeight_ = 0u;
	uint32_t uploadedEnvZones_ = 0u;
	uint32_t lastBiomeSampleCount_ = 0u;
	uint32_t lastVistaResultCount_ = 0u;
	uint32_t lastZoneQueryCount_ = 0u;
	bool initialized_ = false;

	static void requireOrThrow( bool ok, const char* msg ) {
		if ( !ok ) {
			throw std::runtime_error( msg );
		}
	}

	static id<MTLComputePipelineState> makePipeline( id<MTLDevice> dev, id<MTLLibrary> lib,
													 const char* fnName ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		requireOrThrow( fn != nil, fnName );
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : fnName );
		}
		return pso;
	}

public:
	OpenWorldCraftingGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const OpenWorldCraftingConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedBiomeRules_ = 0u;
		uploadedLandmarks_ = 0u;
		uploadedHeightfieldWidth_ = 0u;
		uploadedHeightfieldHeight_ = 0u;
		uploadedEnvZones_ = 0u;
		lastBiomeSampleCount_ = 0u;
		lastVistaResultCount_ = 0u;
		lastZoneQueryCount_ = 0u;
		initialized_ = false;

		pBiomeGrid_ = nil;
		pVistaSightlines_ = nil;
		pEnvZones_ = nil;
		bufBiomeRules_ = nil;
		bufBiomeSamples_ = nil;
		bufBiomeResults_ = nil;
		bufHeightfield_ = nil;
		bufLandmarks_ = nil;
		bufVistaObservers_ = nil;
		bufVistaResults_ = nil;
		bufEnvZones_ = nil;
		bufZoneQueries_ = nil;
		bufZoneResults_ = nil;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"OpenWorldCraftingGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.budgets.maxVramBudgetBytes ),
						"OpenWorldCraftingGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pBiomeGrid_ = makePipeline( gpu_, lib, "openWorldResolveBiomeGrid" );
		pVistaSightlines_ = makePipeline( gpu_, lib, "openWorldEvalVistaSightlines" );
		pEnvZones_ = makePipeline( gpu_, lib, "openWorldResolveEnvironmentZonesBatch" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t biomeRuleBytes =
			size_t( cfg_.budgets.maxBiomeDefinitions ) * sizeof( BiomeRuleProfileGpu );
		const size_t biomeSampleBytes =
			size_t( cfg_.budgets.maxBiomeGridSamples ) * sizeof( BiomeTerrainSampleGpu );
		const size_t biomeResBytes =
			size_t( cfg_.budgets.maxBiomeGridSamples ) * sizeof( BiomeResolveResultGpu );
		const size_t hfBytes = size_t( cfg_.budgets.maxHeightfieldWidth ) *
							   size_t( cfg_.budgets.maxHeightfieldHeight ) * sizeof( float );
		const size_t lmBytes = size_t( cfg_.budgets.maxLandmarks ) * sizeof( LandmarkWeenieRecord );
		const size_t obsBytes = size_t( cfg_.budgets.maxVistaObservers ) * sizeof( VistaObserverQueryGpu );
		const size_t vistaResBytes = size_t( cfg_.budgets.maxVistaObservers ) *
									 size_t( cfg_.budgets.maxLandmarks ) * sizeof( VistaSightlineResultGpu );
		const size_t zoneBytes =
			size_t( cfg_.budgets.maxEnvironmentZoneVolumes ) * sizeof( EnvironmentZoneVolumeGpu );
		const size_t zoneQueryBytes =
			size_t( cfg_.budgets.maxZoneQueries ) * sizeof( EnvironmentZoneQueryGpu );
		const size_t zoneResBytes =
			size_t( cfg_.budgets.maxZoneQueries ) * sizeof( ResolvedEnvironmentZoneState );

		bufBiomeRules_ = [gpu_ newBufferWithLength:biomeRuleBytes options:shrd];
		bufBiomeSamples_ = [gpu_ newBufferWithLength:biomeSampleBytes options:shrd];
		bufBiomeResults_ = [gpu_ newBufferWithLength:biomeResBytes options:shrd];
		bufHeightfield_ = [gpu_ newBufferWithLength:hfBytes options:shrd];
		bufLandmarks_ = [gpu_ newBufferWithLength:lmBytes options:shrd];
		bufVistaObservers_ = [gpu_ newBufferWithLength:obsBytes options:shrd];
		bufVistaResults_ = [gpu_ newBufferWithLength:vistaResBytes options:shrd];
		bufEnvZones_ = [gpu_ newBufferWithLength:zoneBytes options:shrd];
		bufZoneQueries_ = [gpu_ newBufferWithLength:zoneQueryBytes options:shrd];
		bufZoneResults_ = [gpu_ newBufferWithLength:zoneResBytes options:shrd];

		requireOrThrow( bufBiomeRules_ && bufBiomeSamples_ && bufBiomeResults_ && bufHeightfield_ &&
							bufLandmarks_ && bufVistaObservers_ && bufVistaResults_ && bufEnvZones_ &&
							bufZoneQueries_ && bufZoneResults_,
						"OpenWorldCraftingGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ = uint64_t( bufBiomeRules_.length ) + uint64_t( bufBiomeSamples_.length ) +
							  uint64_t( bufBiomeResults_.length ) + uint64_t( bufHeightfield_.length ) +
							  uint64_t( bufLandmarks_.length ) + uint64_t( bufVistaObservers_.length ) +
							  uint64_t( bufVistaResults_.length ) + uint64_t( bufEnvZones_.length ) +
							  uint64_t( bufZoneQueries_.length ) + uint64_t( bufZoneResults_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const OpenWorldCraftingConfig& config() const noexcept { return cfg_; }

	void uploadFromHost( const OpenWorldCraftingDirector& host ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const auto rules = host.biomeRules();
		const auto lms = host.landmarks();
		const auto hf = host.heightfieldData();
		const auto zones = host.environmentZones();

		uploadedBiomeRules_ =
			static_cast<uint32_t>( std::min<size_t>( rules.size(), cfg_.budgets.maxBiomeDefinitions ) );
		uploadedLandmarks_ =
			static_cast<uint32_t>( std::min<size_t>( lms.size(), cfg_.budgets.maxLandmarks ) );
		uploadedEnvZones_ = static_cast<uint32_t>(
			std::min<size_t>( zones.size(), cfg_.budgets.maxEnvironmentZoneVolumes ) );

		if ( uploadedBiomeRules_ > 0u ) {
			std::memcpy( bufBiomeRules_.contents, rules.data(),
						 uploadedBiomeRules_ * sizeof( BiomeRuleProfileGpu ) );
		}
		if ( uploadedLandmarks_ > 0u ) {
			std::memcpy( bufLandmarks_.contents, lms.data(),
						 uploadedLandmarks_ * sizeof( LandmarkWeenieRecord ) );
		}
		if ( uploadedEnvZones_ > 0u ) {
			std::memcpy( bufEnvZones_.contents, zones.data(),
						 uploadedEnvZones_ * sizeof( EnvironmentZoneVolumeGpu ) );
		}

		const size_t maxHf =
			size_t( cfg_.budgets.maxHeightfieldWidth ) * size_t( cfg_.budgets.maxHeightfieldHeight );
		const size_t hfCopy = std::min( hf.size(), maxHf );
		if ( hfCopy > 0u ) {
			std::memcpy( bufHeightfield_.contents, hf.data(), hfCopy * sizeof( float ) );
			uploadedHeightfieldWidth_ =
				std::min( host.heightfieldWidth(), cfg_.budgets.maxHeightfieldWidth );
			uploadedHeightfieldHeight_ =
				std::min( host.heightfieldHeight(), cfg_.budgets.maxHeightfieldHeight );
		} else {
			uploadedHeightfieldWidth_ = 0u;
			uploadedHeightfieldHeight_ = 0u;
		}
	}

	double dispatchBiomeGrid( BiomeGridDispatchUniforms u, std::span<const BiomeTerrainSampleGpu> samples ) {
		if ( !isEnabled() || samples.empty() ) {
			lastBiomeSampleCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( samples.size(), cfg_.budgets.maxBiomeGridSamples ) );
		lastBiomeSampleCount_ = n;
		std::memcpy( bufBiomeSamples_.contents, samples.data(), n * sizeof( BiomeTerrainSampleGpu ) );

		u.sampleCount = n;
		u.ruleCount = std::min( u.ruleCount, uploadedBiomeRules_ );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pBiomeGrid_];
			[enc setBuffer:bufBiomeSamples_ offset:0 atIndex:0];
			[enc setBuffer:bufBiomeRules_ offset:0 atIndex:1];
			[enc setBuffer:bufBiomeResults_ offset:0 atIndex:2];
			[enc setBytes:&u length:sizeof( u ) atIndex:3];
			const uint32_t tgW = std::min<uint32_t>( 64u, n );
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted, "openWorldResolveBiomeGrid GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchVistaSightlines( VistaHeightfieldUniforms u,
									std::span<const VistaObserverQueryGpu> observers ) {
		if ( !isEnabled() || observers.empty() || uploadedLandmarks_ == 0u ) {
			lastVistaResultCount_ = 0u;
			return 0.0;
		}
		const uint32_t obsN =
			static_cast<uint32_t>( std::min<size_t>( observers.size(), cfg_.budgets.maxVistaObservers ) );
		const uint32_t lmN = std::min( u.landmarkCount, uploadedLandmarks_ );
		if ( obsN == 0u || lmN == 0u ) {
			lastVistaResultCount_ = 0u;
			return 0.0;
		}
		std::memcpy( bufVistaObservers_.contents, observers.data(), obsN * sizeof( VistaObserverQueryGpu ) );

		u.observerCount = obsN;
		u.landmarkCount = lmN;
		u.gridWidth = std::min( u.gridWidth, uploadedHeightfieldWidth_ );
		u.gridHeight = std::min( u.gridHeight, uploadedHeightfieldHeight_ );
		lastVistaResultCount_ = obsN * lmN;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pVistaSightlines_];
			[enc setBuffer:bufVistaObservers_ offset:0 atIndex:0];
			[enc setBuffer:bufLandmarks_ offset:0 atIndex:1];
			[enc setBuffer:bufHeightfield_ offset:0 atIndex:2];
			[enc setBuffer:bufVistaResults_ offset:0 atIndex:3];
			[enc setBytes:&u length:sizeof( u ) atIndex:4];
			const uint32_t tgX = std::min<uint32_t>( 8u, lmN );
			const uint32_t tgY = std::min<uint32_t>( 8u, obsN );
			[enc dispatchThreads:MTLSizeMake( lmN, obsN, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgX, tgY, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"openWorldEvalVistaSightlines GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchEnvironmentZonesBatch( EnvironmentZoneDispatchUniforms u,
										  std::span<const EnvironmentZoneQueryGpu> queries ) {
		if ( !isEnabled() || queries.empty() ) {
			lastZoneQueryCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( queries.size(), cfg_.budgets.maxZoneQueries ) );
		lastZoneQueryCount_ = n;
		std::memcpy( bufZoneQueries_.contents, queries.data(), n * sizeof( EnvironmentZoneQueryGpu ) );

		u.queryCount = n;
		u.zoneCount = std::min( u.zoneCount, uploadedEnvZones_ );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pEnvZones_];
			[enc setBuffer:bufZoneQueries_ offset:0 atIndex:0];
			[enc setBuffer:bufEnvZones_ offset:0 atIndex:1];
			[enc setBuffer:bufZoneResults_ offset:0 atIndex:2];
			[enc setBytes:&u length:sizeof( u ) atIndex:3];
			const uint32_t tgW = std::min<uint32_t>( 64u, n );
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"openWorldResolveEnvironmentZonesBatch GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const BiomeResolveResultGpu> biomeResultsSpan() const noexcept {
		if ( !isEnabled() || bufBiomeResults_ == nil ) {
			return {};
		}
		return { static_cast<const BiomeResolveResultGpu*>( bufBiomeResults_.contents ),
				 lastBiomeSampleCount_ };
	}

	[[nodiscard]] std::span<const VistaSightlineResultGpu> vistaResultsSpan() const noexcept {
		if ( !isEnabled() || bufVistaResults_ == nil ) {
			return {};
		}
		return { static_cast<const VistaSightlineResultGpu*>( bufVistaResults_.contents ),
				 lastVistaResultCount_ };
	}

	[[nodiscard]] std::span<const ResolvedEnvironmentZoneState> zoneStatesSpan() const noexcept {
		if ( !isEnabled() || bufZoneResults_ == nil ) {
			return {};
		}
		return { static_cast<const ResolvedEnvironmentZoneState*>( bufZoneResults_.contents ),
				 lastZoneQueryCount_ };
	}
};

} // namespace engine::world::openworld

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_WORLD_OPENWORLD_BIOME_COMPOSER_VISTA_DIRECTOR_AND_ZONE_VOLUMES_HPP_INCLUDED
