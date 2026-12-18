#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_HPP_INCLUDED

// ============================================================================
// OrraMetal Open-World Crafting — Hydrological Water-Body Network Engine
// Host C++20 Engine, Strict Mirrored JSON Config Schema, Deterministic Graph
// & Basin Solver, Waterfall Spillway Detector, PhysicalFieldBus /
// SurfaceLiquidField / OceanSpectrumCoupler Bridges & Metal 3.1 GPU Engine
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.h"
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::world::openworld {

// UE 5.9 Water Plugin shallow-water + flowmap + foam render target baseline (~100 MiB).
inline constexpr uint64_t kUeWaterPluginBaselineVramBytes = 100ull * 1024ull * 1024ull;

// ============================================================================
// Strict Mirrored Configuration Schema (Zero Hard-Coded Policy Caps!)
// Mirrored path:
//   Engine/Config/World/OpenWorld/hydrological_water_bodies_engine_config.json
// ============================================================================

struct HydrologyBudgetsConfig {
	uint32_t maxRiverSplines = 128u;
	uint32_t maxRiverNodes = 2048u;
	uint32_t maxLakes = 128u;
	uint32_t maxObstacles = 512u;
	uint32_t maxWaterfalls = 128u;
	uint32_t flowmapGridDim = 256u;
	uint32_t maxBusDepositsPerFrame = 256u;
	uint32_t maxVramBudgetBytes = 10485760u; // 10 MiB default ceiling (configurable upward)

	[[nodiscard]] bool operator==( const HydrologyBudgetsConfig& ) const noexcept = default;
};

struct HydrologyWorldBoundsConfig {
	float worldOriginX = -512.0f;
	float worldOriginY = -512.0f;
	float worldSpanM = 1024.0f;
	float oceanMeanSeaLevelM = 0.0f;
	bool enableOceanCoast = true;

	[[nodiscard]] bool operator==( const HydrologyWorldBoundsConfig& ) const noexcept = default;
};

struct HydrologyHydraulicsConfig {
	float defaultManningRoughnessRiver = 0.035f;
	float defaultManningRoughnessStream = 0.045f;
	float defaultManningRoughnessCanal = 0.015f;
	float minHydraulicDepthM = 0.05f;
	float maxRiverSpeedMps = 18.0f;
	float minMonotonicDropM = 0.002f;
	float riverBankBlendM = 2.5f;
	float froudeRapidsOnset = 0.45f;
	float froudeRapidsFull = 1.15f;
	float foamDecayRate = 0.35f;

	[[nodiscard]] bool operator==( const HydrologyHydraulicsConfig& ) const noexcept = default;
};

struct HydrologyLakeBasinConfig {
	float rimFreeboardM = 0.05f;
	uint32_t rimSampleCount = 64u;
	float shorelineBlendDefaultM = 3.0f;
	float lakeCirculationSpeedScale = 0.12f;

	[[nodiscard]] bool operator==( const HydrologyLakeBasinConfig& ) const noexcept = default;
};

struct HydrologyObstaclesConfig {
	bool enableObstacleWake = true;
	float wakeLengthScale = 6.0f;
	float wakeSpreadFactor = 1.15f;
	float wakeFoamGain = 0.85f;
	float strouhalNumber = 0.20f;
	float defaultDragBoulder = 0.95f;
	float defaultDragBridgePier = 0.72f;
	float defaultDragIsland = 0.65f;

	[[nodiscard]] bool operator==( const HydrologyObstaclesConfig& ) const noexcept = default;
};

struct HydrologyWaterfallsConfig {
	float waterfallMinSlopeRad = 0.55f;
	float waterfallMinDropM = 2.0f;
	float foamPowerRefW = 180000.0f;
	float foamIntensityGain = 1.0f;
	float mistBaseRadiusM = 3.5f;
	float mistHeightScale = 2.1f;
	float mistDischargeRefM3S = 5.0f;
	float splashRadiusScale = 1.35f;
	float acousticRoarBaseDb = 52.0f;
	float acousticRoarPowerRefW = 2000.0f;
	float acousticRoarMaxDb = 115.0f;

	[[nodiscard]] bool operator==( const HydrologyWaterfallsConfig& ) const noexcept = default;
};

struct HydrologyIntertidalConfig {
	bool enableIntertidalSwash = true;
	float tidalAmplitudeM = 1.4f;
	float tidalPeriodSec = 44714.0f;
	float swashPeriodSec = 8.5f;
	float swashZoneWidthM = 6.0f;
	float swashRunupHeightM = 0.65f;
	float swashRetentionMin01 = 0.45f;
	float capillaryWetMarginHeightM = 0.35f;
	float wetShorelineDecayExp = 1.35f;
	float oceanWaveDirX = 1.0f;
	float oceanWaveDirY = 0.0f;
	float oceanLongshoreDriftMps = 0.45f;

	[[nodiscard]] bool operator==( const HydrologyIntertidalConfig& ) const noexcept = default;
};

struct HydrologicalWaterConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	HydrologyBudgetsConfig budgets{};
	HydrologyWorldBoundsConfig worldBounds{};
	HydrologyHydraulicsConfig hydraulics{};
	HydrologyLakeBasinConfig lakeBasin{};
	HydrologyObstaclesConfig obstacles{};
	HydrologyWaterfallsConfig waterfalls{};
	HydrologyIntertidalConfig intertidal{};

	[[nodiscard]] bool operator==( const HydrologicalWaterConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t gridCells = uint64_t( budgets.flowmapGridDim ) * uint64_t( budgets.flowmapGridDim );
		uint64_t bytes = 0ull;
		bytes += gridCells * sizeof( WaterFlowCellGpu ) * 2ull; // Pass 1 + Pass 2 ping-pong flowmaps
		bytes += gridCells * sizeof( float );                   // Terrain heightfield
		bytes += uint64_t( budgets.maxRiverNodes ) * sizeof( RiverNodeGpu );
		bytes += uint64_t( budgets.maxLakes ) * sizeof( LakeBasinGpu );
		bytes += uint64_t( budgets.maxObstacles ) * sizeof( FlowObstacleGpu );
		bytes += uint64_t( budgets.maxWaterfalls ) * sizeof( WaterfallSpillwayRecord );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const float waveLen = std::hypot( intertidal.oceanWaveDirX, intertidal.oceanWaveDirY );
		return budgets.maxRiverSplines >= 1u && budgets.maxRiverNodes >= 2u && budgets.maxLakes >= 1u &&
			   budgets.maxObstacles >= 1u && budgets.maxWaterfalls >= 1u && budgets.flowmapGridDim >= 16u &&
			   budgets.flowmapGridDim <= 4096u && budgets.maxBusDepositsPerFrame >= 1u &&
			   budgets.maxVramBudgetBytes >= 65536u && worldBounds.worldSpanM > 1.0f &&
			   hydraulics.defaultManningRoughnessRiver >= 0.005f &&
			   hydraulics.defaultManningRoughnessStream >= 0.005f &&
			   hydraulics.defaultManningRoughnessCanal >= 0.005f && hydraulics.minHydraulicDepthM > 0.0f &&
			   hydraulics.maxRiverSpeedMps > 0.1f && hydraulics.minMonotonicDropM >= 0.0f &&
			   hydraulics.riverBankBlendM > 0.0f &&
			   hydraulics.froudeRapidsOnset < hydraulics.froudeRapidsFull &&
			   hydraulics.foamDecayRate >= 0.0f && lakeBasin.rimSampleCount >= 8u &&
			   lakeBasin.rimFreeboardM >= 0.0f && lakeBasin.shorelineBlendDefaultM > 0.0f &&
			   obstacles.wakeLengthScale >= 1.0f && obstacles.wakeSpreadFactor > 0.1f &&
			   obstacles.strouhalNumber > 0.01f && waterfalls.waterfallMinSlopeRad > 0.01f &&
			   waterfalls.waterfallMinSlopeRad < 1.56f && waterfalls.waterfallMinDropM > 0.0f &&
			   waterfalls.foamPowerRefW > 1.0f && waterfalls.mistDischargeRefM3S > 0.01f &&
			   waterfalls.splashRadiusScale >= 1.0f && waterfalls.acousticRoarPowerRefW > 1.0f &&
			   waterfalls.acousticRoarBaseDb < waterfalls.acousticRoarMaxDb &&
			   intertidal.tidalAmplitudeM >= 0.0f && intertidal.tidalPeriodSec >= 10.0f &&
			   intertidal.swashPeriodSec >= 0.5f && intertidal.swashZoneWidthM > 0.0f &&
			   intertidal.swashRunupHeightM >= 0.0f && intertidal.swashRetentionMin01 >= 0.0f &&
			   intertidal.swashRetentionMin01 <= 1.0f && intertidal.capillaryWetMarginHeightM >= 0.0f &&
			   intertidal.wetShorelineDecayExp > 0.0f && waveLen > 1.0e-4f;
	}

	[[nodiscard]] static engine::core::ConfigResult<HydrologicalWaterConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		HydrologicalWaterConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			cfg.budgets.maxRiverSplines = b.requireUintAtLeast( "max_river_splines", 1u );
			cfg.budgets.maxRiverNodes = b.requireUintAtLeast( "max_river_nodes", 2u );
			cfg.budgets.maxLakes = b.requireUintAtLeast( "max_lakes", 1u );
			cfg.budgets.maxObstacles = b.requireUintAtLeast( "max_obstacles", 1u );
			cfg.budgets.maxWaterfalls = b.requireUintAtLeast( "max_waterfalls", 1u );
			cfg.budgets.flowmapGridDim = b.requireUintAtLeast( "flowmap_grid_dim", 16u, 4096u );
			cfg.budgets.maxBusDepositsPerFrame = b.requireUintAtLeast( "max_bus_deposits_per_frame", 1u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );
		} );

		r.requireObject( "world_bounds", [&]( engine::core::ConfigReader& wb ) {
			std::array<float, 2> originArr{ -512.0f, -512.0f };
			wb.requireFloatArray( "world_origin_xy_m", originArr, -1.0e7f, 1.0e7f );
			cfg.worldBounds.worldOriginX = originArr[0];
			cfg.worldBounds.worldOriginY = originArr[1];
			cfg.worldBounds.worldSpanM = wb.requireFloat( "world_span_m", 4.0f, 1.0e7f );
			cfg.worldBounds.oceanMeanSeaLevelM = wb.requireFloat( "ocean_mean_sea_level_m", -1.0e5f, 1.0e5f );
			cfg.worldBounds.enableOceanCoast = wb.requireBool( "enable_ocean_coast" );
		} );

		r.requireObject( "hydraulics", [&]( engine::core::ConfigReader& h ) {
			cfg.hydraulics.defaultManningRoughnessRiver =
				h.requireFloat( "default_manning_roughness_river", 0.005f, 0.5f );
			cfg.hydraulics.defaultManningRoughnessStream =
				h.requireFloat( "default_manning_roughness_stream", 0.005f, 0.5f );
			cfg.hydraulics.defaultManningRoughnessCanal =
				h.requireFloat( "default_manning_roughness_canal", 0.005f, 0.5f );
			cfg.hydraulics.minHydraulicDepthM = h.requireFloat( "min_hydraulic_depth_m", 0.005f, 5.0f );
			cfg.hydraulics.maxRiverSpeedMps = h.requireFloat( "max_river_speed_mps", 0.5f, 100.0f );
			cfg.hydraulics.minMonotonicDropM = h.requireFloat( "min_monotonic_drop_m", 0.0f, 10.0f );
			cfg.hydraulics.riverBankBlendM = h.requireFloat( "river_bank_blend_m", 0.1f, 200.0f );
			cfg.hydraulics.froudeRapidsOnset = h.requireFloat( "froude_rapids_onset", 0.05f, 5.0f );
			cfg.hydraulics.froudeRapidsFull = h.requireFloat( "froude_rapids_full", 0.10f, 10.0f );
			cfg.hydraulics.foamDecayRate = h.requireFloat( "foam_decay_rate", 0.0f, 10.0f );
			if ( h.ok() && cfg.hydraulics.froudeRapidsOnset >= cfg.hydraulics.froudeRapidsFull ) {
				h.fail( engine::core::ConfigErrorCode::RangeViolation, "froude_rapids_onset",
						"froude_rapids_onset must be strictly < froude_rapids_full" );
			}
		} );

		r.requireObject( "lake_basin", [&]( engine::core::ConfigReader& lb ) {
			cfg.lakeBasin.rimFreeboardM = lb.requireFloat( "rim_freeboard_m", 0.0f, 20.0f );
			cfg.lakeBasin.rimSampleCount = lb.requireUintAtLeast( "rim_sample_count", 8u, 1024u );
			cfg.lakeBasin.shorelineBlendDefaultM = lb.requireFloat( "shoreline_blend_default_m", 0.1f, 200.0f );
			cfg.lakeBasin.lakeCirculationSpeedScale =
				lb.requireFloat( "lake_circulation_speed_scale", 0.0f, 5.0f );
		} );

		r.requireObject( "obstacles", [&]( engine::core::ConfigReader& ob ) {
			cfg.obstacles.enableObstacleWake = ob.requireBool( "enable_obstacle_wake" );
			cfg.obstacles.wakeLengthScale = ob.requireFloat( "wake_length_scale", 1.0f, 50.0f );
			cfg.obstacles.wakeSpreadFactor = ob.requireFloat( "wake_spread_factor", 0.25f, 10.0f );
			cfg.obstacles.wakeFoamGain = ob.requireFloat( "wake_foam_gain", 0.0f, 10.0f );
			cfg.obstacles.strouhalNumber = ob.requireFloat( "strouhal_number", 0.05f, 1.0f );
			cfg.obstacles.defaultDragBoulder = ob.requireFloat( "default_drag_boulder", 0.05f, 2.5f );
			cfg.obstacles.defaultDragBridgePier = ob.requireFloat( "default_drag_bridge_pier", 0.05f, 2.5f );
			cfg.obstacles.defaultDragIsland = ob.requireFloat( "default_drag_island", 0.05f, 2.5f );
		} );

		r.requireObject( "waterfalls", [&]( engine::core::ConfigReader& wf ) {
			cfg.waterfalls.waterfallMinSlopeRad = wf.requireFloat( "waterfall_min_slope_rad", 0.05f, 1.55f );
			cfg.waterfalls.waterfallMinDropM = wf.requireFloat( "waterfall_min_drop_m", 0.25f, 500.0f );
			cfg.waterfalls.foamPowerRefW = wf.requireFloat( "foam_power_ref_w", 100.0f, 1.0e9f );
			cfg.waterfalls.foamIntensityGain = wf.requireFloat( "foam_intensity_gain", 0.05f, 10.0f );
			cfg.waterfalls.mistBaseRadiusM = wf.requireFloat( "mist_base_radius_m", 0.25f, 100.0f );
			cfg.waterfalls.mistHeightScale = wf.requireFloat( "mist_height_scale", 0.05f, 50.0f );
			cfg.waterfalls.mistDischargeRefM3S = wf.requireFloat( "mist_discharge_ref_m3s", 0.05f, 1.0e5f );
			cfg.waterfalls.splashRadiusScale = wf.requireFloat( "splash_radius_scale", 1.0f, 10.0f );
			cfg.waterfalls.acousticRoarBaseDb = wf.requireFloat( "acoustic_roar_base_db", 20.0f, 110.0f );
			cfg.waterfalls.acousticRoarPowerRefW = wf.requireFloat( "acoustic_roar_power_ref_w", 10.0f, 1.0e8f );
			cfg.waterfalls.acousticRoarMaxDb = wf.requireFloat( "acoustic_roar_max_db", 40.0f, 140.0f );
			if ( wf.ok() && cfg.waterfalls.acousticRoarBaseDb >= cfg.waterfalls.acousticRoarMaxDb ) {
				wf.fail( engine::core::ConfigErrorCode::RangeViolation, "acoustic_roar_base_db",
						 "acoustic_roar_base_db must be strictly < acoustic_roar_max_db" );
			}
		} );

		r.requireObject( "intertidal_and_swash", [&]( engine::core::ConfigReader& ts ) {
			cfg.intertidal.enableIntertidalSwash = ts.requireBool( "enable_intertidal_swash" );
			cfg.intertidal.tidalAmplitudeM = ts.requireFloat( "tidal_amplitude_m", 0.0f, 25.0f );
			cfg.intertidal.tidalPeriodSec = ts.requireFloat( "tidal_period_sec", 10.0f, 1.0e7f );
			cfg.intertidal.swashPeriodSec = ts.requireFloat( "swash_period_sec", 0.5f, 120.0f );
			cfg.intertidal.swashZoneWidthM = ts.requireFloat( "swash_zone_width_m", 0.25f, 200.0f );
			cfg.intertidal.swashRunupHeightM = ts.requireFloat( "swash_runup_height_m", 0.0f, 10.0f );
			cfg.intertidal.swashRetentionMin01 = ts.requireFloat( "swash_retention_min_01", 0.0f, 1.0f );
			cfg.intertidal.capillaryWetMarginHeightM =
				ts.requireFloat( "capillary_wet_margin_height_m", 0.0f, 5.0f );
			cfg.intertidal.wetShorelineDecayExp = ts.requireFloat( "wet_shoreline_decay_exp", 0.1f, 8.0f );
			std::array<float, 2> waveDirArr{ 1.0f, 0.0f };
			ts.requireFloatArray( "ocean_wave_dir_xy", waveDirArr, -1.0f, 1.0f );
			const float waveLen = std::hypot( waveDirArr[0], waveDirArr[1] );
			if ( ts.ok() && waveLen <= 1.0e-4f ) {
				ts.fail( engine::core::ConfigErrorCode::RangeViolation, "ocean_wave_dir_xy",
						 "ocean_wave_dir_xy must be a non-zero 2D direction vector" );
			} else if ( ts.ok() ) {
				cfg.intertidal.oceanWaveDirX = waveDirArr[0] / waveLen;
				cfg.intertidal.oceanWaveDirY = waveDirArr[1] / waveLen;
			}
			cfg.intertidal.oceanLongshoreDriftMps =
				ts.requireFloat( "ocean_longshore_drift_mps", -10.0f, 10.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HydrologicalWaterConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HydrologicalWaterConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HydrologicalWaterConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HydrologicalWaterConfig>( "World/OpenWorld/HydrologicalWaterBodiesEngine" );
	}
};

// ============================================================================
// Construction Helpers
// ============================================================================
[[nodiscard]] inline RiverNodeGpu makeRiverNode( float x, float y, float waterSurfaceZ, float widthM,
												 float bedDepthM, float dischargeM3S, float manningRoughness,
												 uint32_t splineId = 0u,
												 WaterBodyKind bodyKind = kWaterRiver,
												 uint32_t extraFlags = kRiverNodeFlagNone ) noexcept {
	RiverNodeGpu n{};
	n.worldPosM = HydroVec3{ x, y, waterSurfaceZ };
	n.widthM = std::max( widthM, 0.25f );
	n.bedDepthM = std::max( bedDepthM, 0.05f );
	n.dischargeM3S = std::max( dischargeM3S, 0.0f );
	n.manningRoughness = std::max( manningRoughness, 0.005f );
	n.slopeRad = 0.0f;
	n.flags = kRiverNodeFlagActive | extraFlags;
	n.splineId = splineId;
	n.nextNodeIndex = kHydroInvalidIndex;
	n.bodyKind = static_cast<uint32_t>( bodyKind );
	return n;
}

[[nodiscard]] inline LakeBasinGpu makeLakeBasin( float cx, float cy, float rx, float ry,
												 float waterElevationM, float maxDepthM,
												 float shorelineBlendM, uint32_t basinId,
												 WaterBodyKind bodyKind = kWaterLake,
												 uint32_t extraFlags = kLakeFlagNone ) noexcept {
	LakeBasinGpu l{};
	l.centerXY = HydroVec2{ cx, cy };
	l.radiusXY = HydroVec2{ std::max( rx, 0.5f ), std::max( ry, 0.5f ) };
	l.waterElevationM = waterElevationM;
	l.maxDepthM = std::max( maxDepthM, 0.05f );
	l.shorelineBlendM = std::max( shorelineBlendM, 0.25f );
	l.inflowM3S = 0.0f;
	l.outflowM3S = 0.0f;
	l.basinId = basinId;
	l.bodyKind = static_cast<uint32_t>( bodyKind );
	l.flags = kLakeFlagActive | extraFlags;
	return l;
}

[[nodiscard]] inline FlowObstacleGpu makeFlowObstacle( float cx, float cy, float radiusM, float heightM,
													   float dragCoeff, FlowObstacleKind kind,
													   float minorAxisRatio = 1.0f,
													   bool emergent = true ) noexcept {
	FlowObstacleGpu o{};
	o.centerXY = HydroVec2{ cx, cy };
	o.radiusM = std::max( radiusM, 0.1f );
	o.heightM = std::max( heightM, 0.05f );
	o.dragCoeff = std::clamp( dragCoeff, 0.05f, 2.5f );
	o.obstacleKind = static_cast<uint32_t>( kind );
	const float ratio = std::clamp( minorAxisRatio, 0.25f, 1.0f );
	uint32_t fl = kObstacleFlagActive;
	if ( ratio < 0.995f ) {
		fl |= kObstacleFlagElliptical;
	}
	if ( emergent ) {
		fl |= kObstacleFlagEmergent;
	}
	o.flags = fl;
	o.minorAxisRatio = ratio;
	return o;
}

// ============================================================================
// Host C++20 Hydrological Water-Body Network System
//   - Zero-cost disabled path (0 host allocations when cfg.enabled == false)
//   - Zero steady-state heap allocations (all working buffers pre-reserved)
//   - Deterministic DAG elevation/discharge solver, lake rim-clamping solver,
//     automatic waterfall spillway detector, 2-pass CPU flowmap & swash baker,
//     and PhysicalFieldBus / SurfaceLiquidField / OceanSpectrumCoupler bridges
// ============================================================================
class HydrologicalWaterSystem {
	HydrologicalWaterConfig cfg_{};
	bool configured_ = false;
	bool hasTerrainHeightfield_ = false;
	bool autoAdvanceTide_ = true;

	float timeSec_ = 0.0f;
	float lastDtSec_ = 1.0f / 60.0f;
	float tidalPhaseRad_ = 0.0f;
	uint32_t nextSplineId_ = 0u;

	std::vector<RiverNodeGpu> riverNodes_{};
	std::vector<float> authoredNodeDischargeM3S_{};
	std::vector<LakeBasinGpu> lakes_{};
	std::vector<FlowObstacleGpu> obstacles_{};
	std::vector<WaterfallSpillwayRecord> waterfalls_{};

	std::vector<float> terrainHeights_{};
	std::vector<WaterFlowCellGpu> flowCellsScratch_{};
	std::vector<WaterFlowCellGpu> flowCellsOut_{};

	// Pre-allocated topological solver scratch (zero steady-state heap allocs).
	std::vector<uint32_t> topoInDegree_{};
	std::vector<uint32_t> topoQueue_{};
	std::vector<float> topoInflowQ_{};
	std::vector<uint8_t> topoHasUpstream_{};
	std::vector<float> topoUpstreamDirX_{};
	std::vector<float> topoUpstreamDirY_{};
	std::vector<float> topoUpstreamApproachSpeed_{};

	// PhysicalFieldBus registration handles & owning bus pointer (prevents UAF & wrong-bus detach).
	engine::core::fields::PhysicalFieldBus* attachedBus_ = nullptr;
	engine::core::fields::ProducerHandle busVelHandle_ = engine::core::fields::kInvalidProducerHandle;
	engine::core::fields::ProducerHandle busSurfHandle_ = engine::core::fields::kInvalidProducerHandle;

	static bool busSampleVelThunk( void* ctx, simd_float3 worldPosM,
								   engine::core::fields::VelocityPressureSample& out ) noexcept {
		return static_cast<const HydrologicalWaterSystem*>( ctx )->sampleVelocityPressure( worldPosM, out );
	}

	static bool busSampleSurfThunk( void* ctx, simd_float3 worldPosM,
									engine::core::fields::SurfaceLiquidSample& out ) noexcept {
		return static_cast<const HydrologicalWaterSystem*>( ctx )->sampleSurfaceLiquid( worldPosM, out );
	}

	void releaseAllStorage() noexcept {
		std::vector<RiverNodeGpu>().swap( riverNodes_ );
		std::vector<float>().swap( authoredNodeDischargeM3S_ );
		std::vector<LakeBasinGpu>().swap( lakes_ );
		std::vector<FlowObstacleGpu>().swap( obstacles_ );
		std::vector<WaterfallSpillwayRecord>().swap( waterfalls_ );
		std::vector<float>().swap( terrainHeights_ );
		std::vector<WaterFlowCellGpu>().swap( flowCellsScratch_ );
		std::vector<WaterFlowCellGpu>().swap( flowCellsOut_ );
		std::vector<uint32_t>().swap( topoInDegree_ );
		std::vector<uint32_t>().swap( topoQueue_ );
		std::vector<float>().swap( topoInflowQ_ );
		std::vector<uint8_t>().swap( topoHasUpstream_ );
		std::vector<float>().swap( topoUpstreamDirX_ );
		std::vector<float>().swap( topoUpstreamDirY_ );
		std::vector<float>().swap( topoUpstreamApproachSpeed_ );
		hasTerrainHeightfield_ = false;
		nextSplineId_ = 0u;
	}

	[[nodiscard]] WaterfallSpillwayRecord
	buildWaterfallRecord( uint32_t crestIdx, const RiverNodeGpu& crest, const RiverNodeGpu& plungeNode,
						  float horizLen, float dropHeightM, float approachSpeedMps, float fallbackDirX,
						  float fallbackDirY ) const noexcept {
		WaterfallSpillwayRecord rec{};
		rec.crestPosM = crest.worldPosM;
		rec.crestWidthM = std::max( crest.widthM, 0.25f );
		rec.dropHeightM = dropHeightM;
		rec.dischargeM3S = std::max( crest.dischargeM3S, 0.05f );
		rec.sourceNodeIndex = crestIdx;

		// Horizontal launch unit vector: segment vector when horizontal run exists, else approach tangent.
		float dirX = fallbackDirX;
		float dirY = fallbackDirY;
		if ( horizLen > 1.0e-3f ) {
			dirX = ( plungeNode.worldPosM.x - crest.worldPosM.x ) / horizLen;
			dirY = ( plungeNode.worldPosM.y - crest.worldPosM.y ) / horizLen;
		}
		const float dirMag = std::hypot( dirX, dirY );
		if ( dirMag > 1.0e-5f ) {
			dirX /= dirMag;
			dirY /= dirMag;
		} else {
			dirX = 1.0f;
			dirY = 0.0f;
		}

		// Broad-crested weir critical brink speed v_crit = (g * q)^(1/3) combined with approach speed.
		const float unitDischarge = rec.dischargeM3S / rec.crestWidthM;
		const float vWeirCrit = std::pow( kHwGravityMps2 * std::max( unitDischarge, 1.0e-4f ), kHwOneThird );
		rec.launchSpeedMps =
			std::clamp( std::max( approachSpeedMps, vWeirCrit ), 0.25f, cfg_.hydraulics.maxRiverSpeedMps );

		// Exact ballistic free-fall time & plunge-pool landing position:
		//   t_fall = sqrt(2 H / g),  plungeXY = crestXY + dir * v_0 * t_fall,  plungeZ = crestZ - H.
		rec.freeFallTimeSec = std::sqrt( 2.0f * dropHeightM / kHwGravityMps2 );
		const float throwDistM = rec.launchSpeedMps * rec.freeFallTimeSec;
		rec.plungePosM.x = rec.crestPosM.x + dirX * throwDistM;
		rec.plungePosM.y = rec.crestPosM.y + dirY * throwDistM;
		rec.plungePosM.z = rec.crestPosM.z - dropHeightM;

		// Hydraulic plunge power P = rho * g * Q * H (Watts) -> foam, mist, acoustic roar & splash.
		const float powerW = kHwFreshWaterDensityKgM3 * kHwGravityMps2 * rec.dischargeM3S * dropHeightM;
		const float foamRaw =
			cfg_.waterfalls.foamIntensityGain * ( 1.0f - std::exp( -powerW / cfg_.waterfalls.foamPowerRefW ) );
		rec.foamIntensity01 = std::clamp( foamRaw, 0.0f, 1.0f );

		const float qScale = std::pow( std::max( rec.dischargeM3S / cfg_.waterfalls.mistDischargeRefM3S, 0.05f ),
									   0.25f );
		rec.mistRadiusM = cfg_.waterfalls.mistBaseRadiusM +
						  cfg_.waterfalls.mistHeightScale * std::pow( dropHeightM, 0.6f ) * qScale +
						  0.35f * rec.crestWidthM;
		rec.wetSplashRadiusM = rec.mistRadiusM * cfg_.waterfalls.splashRadiusScale;

		const float roarDb = cfg_.waterfalls.acousticRoarBaseDb +
							 10.0f * hw_detail::hwLog10Pos( 1.0f + powerW / cfg_.waterfalls.acousticRoarPowerRefW );
		rec.acousticRoarDb = std::clamp( roarDb, cfg_.waterfalls.acousticRoarBaseDb,
										 cfg_.waterfalls.acousticRoarMaxDb );
		return rec;
	}

public:
	HydrologicalWaterSystem() noexcept = default;
	explicit HydrologicalWaterSystem( const HydrologicalWaterConfig& cfg ) { configure( cfg ); }
	~HydrologicalWaterSystem() noexcept { detachFromPhysicalFieldBus(); }
	HydrologicalWaterSystem( const HydrologicalWaterSystem& ) = delete;
	HydrologicalWaterSystem& operator=( const HydrologicalWaterSystem& ) = delete;
	HydrologicalWaterSystem( HydrologicalWaterSystem&& ) = delete;
	HydrologicalWaterSystem& operator=( HydrologicalWaterSystem&& ) = delete;

	void configure( const HydrologicalWaterConfig& cfg ) {
		if ( !cfg.isValid() ) {
			throw std::invalid_argument( "HydrologicalWaterSystem::configure received invalid config" );
		}
		detachFromPhysicalFieldBus();
		cfg_ = cfg;
		configured_ = true;
		timeSec_ = 0.0f;
		lastDtSec_ = 1.0f / 60.0f;
		tidalPhaseRad_ = 0.0f;
		nextSplineId_ = 0u;
		hasTerrainHeightfield_ = false;

		if ( !cfg_.enabled ) {
			releaseAllStorage();
			return;
		}

		riverNodes_.clear();
		riverNodes_.reserve( cfg_.budgets.maxRiverNodes );
		authoredNodeDischargeM3S_.clear();
		authoredNodeDischargeM3S_.reserve( cfg_.budgets.maxRiverNodes );
		lakes_.clear();
		lakes_.reserve( cfg_.budgets.maxLakes );
		obstacles_.clear();
		obstacles_.reserve( cfg_.budgets.maxObstacles );
		waterfalls_.clear();
		waterfalls_.reserve( cfg_.budgets.maxWaterfalls );

		const size_t totalCells =
			static_cast<size_t>( cfg_.budgets.flowmapGridDim ) * static_cast<size_t>( cfg_.budgets.flowmapGridDim );
		terrainHeights_.assign( totalCells, 0.0f );
		flowCellsScratch_.assign( totalCells, makeEmptyWaterFlowCell() );
		flowCellsOut_.assign( totalCells, makeEmptyWaterFlowCell() );

		topoInDegree_.assign( cfg_.budgets.maxRiverNodes, 0u );
		topoQueue_.clear();
		topoQueue_.reserve( cfg_.budgets.maxRiverNodes );
		topoInflowQ_.assign( cfg_.budgets.maxRiverNodes, 0.0f );
		topoHasUpstream_.assign( cfg_.budgets.maxRiverNodes, 0u );
		topoUpstreamDirX_.assign( cfg_.budgets.maxRiverNodes, 1.0f );
		topoUpstreamDirY_.assign( cfg_.budgets.maxRiverNodes, 0.0f );
		topoUpstreamApproachSpeed_.assign( cfg_.budgets.maxRiverNodes, 0.0f );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return configured_ && cfg_.enabled; }
	[[nodiscard]] const HydrologicalWaterConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] bool hasTerrainHeightfield() const noexcept { return hasTerrainHeightfield_; }
	[[nodiscard]] float timeSec() const noexcept { return timeSec_; }
	[[nodiscard]] float tidalPhaseRad() const noexcept { return tidalPhaseRad_; }

	[[nodiscard]] size_t allocatedHostBytes() const noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		return riverNodes_.capacity() * sizeof( RiverNodeGpu ) +
			   authoredNodeDischargeM3S_.capacity() * sizeof( float ) + lakes_.capacity() * sizeof( LakeBasinGpu ) +
			   obstacles_.capacity() * sizeof( FlowObstacleGpu ) +
			   waterfalls_.capacity() * sizeof( WaterfallSpillwayRecord ) +
			   terrainHeights_.capacity() * sizeof( float ) +
			   flowCellsScratch_.capacity() * sizeof( WaterFlowCellGpu ) +
			   flowCellsOut_.capacity() * sizeof( WaterFlowCellGpu ) +
			   topoInDegree_.capacity() * sizeof( uint32_t ) + topoQueue_.capacity() * sizeof( uint32_t ) +
			   topoInflowQ_.capacity() * sizeof( float ) + topoHasUpstream_.capacity() * sizeof( uint8_t ) +
			   topoUpstreamDirX_.capacity() * sizeof( float ) + topoUpstreamDirY_.capacity() * sizeof( float ) +
			   topoUpstreamApproachSpeed_.capacity() * sizeof( float );
	}

	void clearNetwork() noexcept {
		riverNodes_.clear();
		authoredNodeDischargeM3S_.clear();
		lakes_.clear();
		obstacles_.clear();
		waterfalls_.clear();
		nextSplineId_ = 0u;
	}

	void setTimeSec( float timeSec ) noexcept { timeSec_ = std::isfinite( timeSec ) ? timeSec : 0.0f; }

	void setTidalPhaseRad( float phaseRad ) noexcept {
		tidalPhaseRad_ = std::isfinite( phaseRad ) ? phaseRad : 0.0f;
	}

	void setAutoAdvanceTide( bool autoAdvance ) noexcept { autoAdvanceTide_ = autoAdvance; }

	[[nodiscard]] float currentTideElevationM() const noexcept {
		if ( !isEnabled() ) {
			return 0.0f;
		}
		return computeTidalElevationM( cfg_.worldBounds.oceanMeanSeaLevelM, cfg_.intertidal.tidalAmplitudeM,
									   tidalPhaseRad_ );
	}

	[[nodiscard]] uint32_t beginRiverSpline() noexcept {
		if ( !isEnabled() || nextSplineId_ >= cfg_.budgets.maxRiverSplines ) {
			return kHydroInvalidIndex;
		}
		return nextSplineId_++;
	}

	[[nodiscard]] uint32_t addRiverNode( RiverNodeGpu node ) noexcept {
		if ( !isEnabled() || riverNodes_.size() >= cfg_.budgets.maxRiverNodes ) {
			return kHydroInvalidIndex;
		}
		if ( node.manningRoughness < 0.005f ) {
			switch ( node.bodyKind ) {
				case kWaterStream:
					node.manningRoughness = cfg_.hydraulics.defaultManningRoughnessStream;
					break;
				case kWaterCanal:
					node.manningRoughness = cfg_.hydraulics.defaultManningRoughnessCanal;
					break;
				default:
					node.manningRoughness = cfg_.hydraulics.defaultManningRoughnessRiver;
					break;
			}
		}
		const uint32_t idx = static_cast<uint32_t>( riverNodes_.size() );
		riverNodes_.push_back( node );
		authoredNodeDischargeM3S_.push_back( node.dischargeM3S );
		return idx;
	}

	bool connectRiverNodes( uint32_t upstreamIdx, uint32_t downstreamIdx ) noexcept {
		if ( !isEnabled() || upstreamIdx >= riverNodes_.size() || downstreamIdx >= riverNodes_.size() ||
			 upstreamIdx == downstreamIdx ) {
			return false;
		}
		riverNodes_[upstreamIdx].nextNodeIndex = downstreamIdx;
		riverNodes_[upstreamIdx].flags &= ~kRiverNodeFlagSplineEnd;
		return true;
	}

	[[nodiscard]] uint32_t addLakeBasin( LakeBasinGpu lake ) noexcept {
		if ( !isEnabled() || lakes_.size() >= cfg_.budgets.maxLakes ) {
			return kHydroInvalidIndex;
		}
		if ( lake.shorelineBlendM <= 0.0f ) {
			lake.shorelineBlendM = cfg_.lakeBasin.shorelineBlendDefaultM;
		}
		const uint32_t idx = static_cast<uint32_t>( lakes_.size() );
		lakes_.push_back( lake );
		return idx;
	}

	[[nodiscard]] uint32_t addFlowObstacle( FlowObstacleGpu obs ) noexcept {
		if ( !isEnabled() || obstacles_.size() >= cfg_.budgets.maxObstacles ) {
			return kHydroInvalidIndex;
		}
		if ( obs.dragCoeff <= 0.0f ) {
			switch ( obs.obstacleKind ) {
				case kObsBridgePier:
					obs.dragCoeff = cfg_.obstacles.defaultDragBridgePier;
					break;
				case kObsIsland:
					obs.dragCoeff = cfg_.obstacles.defaultDragIsland;
					break;
				default:
					obs.dragCoeff = cfg_.obstacles.defaultDragBoulder;
					break;
			}
		}
		const uint32_t idx = static_cast<uint32_t>( obstacles_.size() );
		obstacles_.push_back( obs );
		return idx;
	}

	void setTerrainHeightfield( std::span<const float> heightsM ) noexcept {
		if ( !isEnabled() || heightsM.size() != terrainHeights_.size() ) {
			return;
		}
		std::memcpy( terrainHeights_.data(), heightsM.data(), heightsM.size() * sizeof( float ) );
		hasTerrainHeightfield_ = true;
	}

	void setTerrainHeightAtCell( uint32_t x, uint32_t y, float heightM ) noexcept {
		if ( !isEnabled() || x >= cfg_.budgets.flowmapGridDim || y >= cfg_.budgets.flowmapGridDim ) {
			return;
		}
		terrainHeights_[hw_detail::hwCellIndex( x, y, cfg_.budgets.flowmapGridDim )] = heightM;
		hasTerrainHeightfield_ = true;
	}

	template <class HeightFn> void setTerrainFromHeightFunc( HeightFn&& fn ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const HydrologyUniforms u = buildUniforms();
		const uint32_t dim = u.gridDim;
		for ( uint32_t y = 0u; y < dim; ++y ) {
			for ( uint32_t x = 0u; x < dim; ++x ) {
				const HydroVec2 p = hw_detail::hwCellCenterXY( x, y, u );
				terrainHeights_[hw_detail::hwCellIndex( x, y, dim )] = static_cast<float>( fn( p.x, p.y ) );
			}
		}
		hasTerrainHeightfield_ = true;
	}

	void clearTerrainHeightfield() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		std::fill( terrainHeights_.begin(), terrainHeights_.end(), 0.0f );
		hasTerrainHeightfield_ = false;
	}

	// Bilinear lookup into terrain heightfield (zero allocs).
	[[nodiscard]] float sampleTerrainHeightAtWorldXY( float wx, float wy ) const noexcept {
		if ( !isEnabled() || !hasTerrainHeightfield_ ) {
			return 0.0f;
		}
		const uint32_t dim = cfg_.budgets.flowmapGridDim;
		const float invSpan = 1.0f / std::max( cfg_.worldBounds.worldSpanM, 1.0e-3f );
		const float gx = ( wx - cfg_.worldBounds.worldOriginX ) * invSpan * float( dim ) - 0.5f;
		const float gy = ( wy - cfg_.worldBounds.worldOriginY ) * invSpan * float( dim ) - 0.5f;
		const float maxIdx = float( dim - 1u );
		const float cx = std::clamp( gx, 0.0f, maxIdx );
		const float cy = std::clamp( gy, 0.0f, maxIdx );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
		const uint32_t x1 = std::min( x0 + 1u, dim - 1u );
		const uint32_t y1 = std::min( y0 + 1u, dim - 1u );
		const float tx = cx - float( x0 );
		const float ty = cy - float( y0 );

		const float h00 = terrainHeights_[hw_detail::hwCellIndex( x0, y0, dim )];
		const float h10 = terrainHeights_[hw_detail::hwCellIndex( x1, y0, dim )];
		const float h01 = terrainHeights_[hw_detail::hwCellIndex( x0, y1, dim )];
		const float h11 = terrainHeights_[hw_detail::hwCellIndex( x1, y1, dim )];
		const float h0 = h00 + ( h10 - h00 ) * tx;
		const float h1 = h01 + ( h11 - h01 ) * tx;
		return h0 + ( h1 - h0 ) * ty;
	}

	// ========================================================================
	// Deterministic Hydrological Graph Solver, Elevation-Consistent Basin
	// Rim Clamping & Automatic Waterfall Spillway Detector (0 heap allocs!)
	// ========================================================================
	void solveNetwork() noexcept {
		if ( !isEnabled() ) {
			return;
		}

		const uint32_t nNodes = static_cast<uint32_t>( riverNodes_.size() );
		waterfalls_.clear();

		if ( nNodes > 0u ) {
			std::fill_n( topoInDegree_.begin(), nNodes, 0u );
			std::fill_n( topoInflowQ_.begin(), nNodes, 0.0f );
			std::fill_n( topoHasUpstream_.begin(), nNodes, static_cast<uint8_t>( 0u ) );
			std::fill_n( topoUpstreamDirX_.begin(), nNodes, 1.0f );
			std::fill_n( topoUpstreamDirY_.begin(), nNodes, 0.0f );
			std::fill_n( topoUpstreamApproachSpeed_.begin(), nNodes, 0.0f );
			topoQueue_.clear();

			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				RiverNodeGpu& node = riverNodes_[i];
				node.flags &= ~( kRiverNodeFlagSplineStart | kRiverNodeFlagSplineEnd |
								 kRiverNodeFlagWaterfallCrest );
				const uint32_t nxt = node.nextNodeIndex;
				if ( nxt != kHydroInvalidIndex && nxt < nNodes && nxt != i ) {
					++topoInDegree_[nxt];
					topoHasUpstream_[nxt] = 1u;
				} else {
					node.flags |= kRiverNodeFlagSplineEnd;
				}
			}

			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				if ( topoInDegree_[i] == 0u ) {
					riverNodes_[i].flags |= kRiverNodeFlagSplineStart;
					topoQueue_.push_back( i );
				}
			}

			// Step A: Build full Kahn topological order (guarantees upstream resolves before confluences).
			uint32_t head = 0u;
			while ( head < topoQueue_.size() ) {
				const uint32_t uIdx = topoQueue_[head++];
				const uint32_t vIdx = riverNodes_[uIdx].nextNodeIndex;
				if ( vIdx != kHydroInvalidIndex && vIdx < nNodes && vIdx != uIdx ) {
					if ( topoInDegree_[vIdx] > 0u ) {
						--topoInDegree_[vIdx];
						if ( topoInDegree_[vIdx] == 0u ) {
							topoQueue_.push_back( vIdx );
						}
					}
				}
			}

			// Step B: Enforce strictly monotonic downstream water surface descent across the entire DAG.
			for ( uint32_t qIdx = 0u; qIdx < topoQueue_.size(); ++qIdx ) {
				const uint32_t uIdx = topoQueue_[qIdx];
				const RiverNodeGpu& uNode = riverNodes_[uIdx];
				const uint32_t vIdx = uNode.nextNodeIndex;
				if ( vIdx != kHydroInvalidIndex && vIdx < nNodes && vIdx != uIdx ) {
					RiverNodeGpu& vNode = riverNodes_[vIdx];
					const float maxAllowedDownZ = uNode.worldPosM.z - cfg_.hydraulics.minMonotonicDropM;
					if ( vNode.worldPosM.z > maxAllowedDownZ ) {
						vNode.worldPosM.z = maxAllowedDownZ;
					}
				}
			}

			// Step C: Reset derived confluence discharge to authored source discharge on every solve so
			//         rerouting a tributary never leaves stale inflow baked into the old river, then
			//         compute exact slopes, Manning equilibrium Q, confluence continuity, and waterfalls.
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				riverNodes_[i].dischargeM3S = authoredNodeDischargeM3S_[i];
			}
			for ( uint32_t qIdx = 0u; qIdx < topoQueue_.size(); ++qIdx ) {
				const uint32_t uIdx = topoQueue_[qIdx];
				RiverNodeGpu& uNode = riverNodes_[uIdx];

				if ( topoHasUpstream_[uIdx] != 0u ) {
					uNode.dischargeM3S = std::max( authoredNodeDischargeM3S_[uIdx], topoInflowQ_[uIdx] );
				}

				const uint32_t vIdx = uNode.nextNodeIndex;
				if ( vIdx != kHydroInvalidIndex && vIdx < nNodes && vIdx != uIdx ) {
					const RiverNodeGpu& vNode = riverNodes_[vIdx];
					const float dx = vNode.worldPosM.x - uNode.worldPosM.x;
					const float dy = vNode.worldPosM.y - uNode.worldPosM.y;
					const float dz = std::max( uNode.worldPosM.z - vNode.worldPosM.z, 0.0f );
					const float horizLen = std::hypot( dx, dy );
					const float slopeRad = std::atan2( dz, std::max( horizLen, 1.0e-3f ) );
					uNode.slopeRad = slopeRad;

					// Auto-initialize source discharge from Manning equilibrium if authored <= 0.
					if ( uNode.dischargeM3S <= 1.0e-5f ) {
						const float vEq = computeManningVelocityMps(
							uNode.widthM, uNode.bedDepthM, uNode.manningRoughness, slopeRad,
							cfg_.hydraulics.minHydraulicDepthM, cfg_.hydraulics.maxRiverSpeedMps );
						uNode.dischargeM3S = uNode.widthM * uNode.bedDepthM * vEq;
					}

					const bool isWaterfall = ( dz >= cfg_.waterfalls.waterfallMinDropM ) &&
											 ( slopeRad >= cfg_.waterfalls.waterfallMinSlopeRad );
					const float reachSpeed = computeChannelFlowSpeedMps(
						uNode.dischargeM3S, uNode.widthM, uNode.bedDepthM, uNode.manningRoughness, slopeRad,
						cfg_.hydraulics.minHydraulicDepthM, cfg_.hydraulics.maxRiverSpeedMps );

					if ( isWaterfall ) {
						uNode.flags |= kRiverNodeFlagWaterfallCrest;
						if ( waterfalls_.size() < cfg_.budgets.maxWaterfalls ) {
							const float approachSpd =
								( topoHasUpstream_[uIdx] != 0u && topoUpstreamApproachSpeed_[uIdx] > 0.0f )
									? topoUpstreamApproachSpeed_[uIdx]
									: computeChannelFlowSpeedMps( uNode.dischargeM3S, uNode.widthM,
																  uNode.bedDepthM, uNode.manningRoughness, 0.01f,
																  cfg_.hydraulics.minHydraulicDepthM,
																  cfg_.hydraulics.maxRiverSpeedMps );
							waterfalls_.push_back( buildWaterfallRecord( uIdx, uNode, vNode, horizLen, dz,
																		 approachSpd, topoUpstreamDirX_[uIdx],
																		 topoUpstreamDirY_[uIdx] ) );
						}
					}

					topoInflowQ_[vIdx] += uNode.dischargeM3S;
					if ( horizLen > 1.0e-3f ) {
						topoUpstreamDirX_[vIdx] = dx / horizLen;
						topoUpstreamDirY_[vIdx] = dy / horizLen;
					}
					if ( !isWaterfall ) {
						topoUpstreamApproachSpeed_[vIdx] =
							std::max( topoUpstreamApproachSpeed_[vIdx], reachSpeed );
					}
				} else if ( topoHasUpstream_[uIdx] != 0u && uNode.slopeRad <= 1.0e-5f ) {
					uNode.slopeRad = 0.002f;
				}
			}
		}

		// Elevation-Consistent Lake Basin Rim-Clamping & Inflow/Outflow Mass Coupling!
		for ( uint32_t li = 0u; li < lakes_.size(); ++li ) {
			LakeBasinGpu& lake = lakes_[li];
			if ( ( lake.flags & kLakeFlagActive ) == 0u ) {
				continue;
			}
			lake.flags &= ~( kLakeFlagRimClamped | kLakeFlagOutflowSpillway );
			lake.inflowM3S = 0.0f;
			lake.outflowM3S = 0.0f;

			// Accumulate inflow from tributaries ending in basin & outflow from rivers starting at rim.
			const float rx = std::max( lake.radiusXY.x, 0.5f );
			const float ry = std::max( lake.radiusXY.y, 0.5f );
			for ( uint32_t ni = 0u; ni < nNodes; ++ni ) {
				const RiverNodeGpu& rn = riverNodes_[ni];
				if ( ( rn.flags & kRiverNodeFlagActive ) == 0u ) {
					continue;
				}
				const float nx = ( rn.worldPosM.x - lake.centerXY.x ) / rx;
				const float ny = ( rn.worldPosM.y - lake.centerXY.y ) / ry;
				const float rho = std::hypot( nx, ny );
				if ( rho <= 1.15f ) {
					if ( ( rn.flags & kRiverNodeFlagSplineEnd ) != 0u ) {
						lake.inflowM3S += rn.dischargeM3S;
					}
					if ( ( rn.flags & kRiverNodeFlagSplineStart ) != 0u ) {
						lake.outflowM3S += rn.dischargeM3S;
						lake.flags |= kLakeFlagOutflowSpillway;
					}
				}
			}

			// Rim-clamping against terrain heightfield so lake NEVER floats above terrain rims!
			if ( hasTerrainHeightfield_ ) {
				const uint32_t rimN = cfg_.lakeBasin.rimSampleCount;
				float minRimZ = std::numeric_limits<float>::max();
				for ( uint32_t k = 0u; k < rimN; ++k ) {
					const float ang = ( kHwTwoPi * float( k ) ) / float( rimN );
					const float sx = lake.centerXY.x + rx * std::cos( ang );
					const float sy = lake.centerXY.y + ry * std::sin( ang );
					minRimZ = std::min( minRimZ, sampleTerrainHeightAtWorldXY( sx, sy ) );
				}

				float minFloorZ = sampleTerrainHeightAtWorldXY( lake.centerXY.x, lake.centerXY.y );
				const std::array<float, 3> rings{ 0.25f, 0.50f, 0.75f };
				for ( float frac : rings ) {
					for ( uint32_t k = 0u; k < 16u; ++k ) {
						const float ang = ( kHwTwoPi * float( k ) ) / 16.0f;
						const float sx = lake.centerXY.x + rx * frac * std::cos( ang );
						const float sy = lake.centerXY.y + ry * frac * std::sin( ang );
						minFloorZ = std::min( minFloorZ, sampleTerrainHeightAtWorldXY( sx, sy ) );
					}
				}

				const float maxSafeElevation = minRimZ - cfg_.lakeBasin.rimFreeboardM;
				if ( lake.waterElevationM > maxSafeElevation ) {
					lake.waterElevationM = maxSafeElevation;
					lake.flags |= kLakeFlagRimClamped;
				}
				lake.maxDepthM = std::max( 0.0f, lake.waterElevationM - minFloorZ );
			}
		}
	}

	[[nodiscard]] HydrologyUniforms buildUniforms() const noexcept {
		HydrologyUniforms u{};
		u.worldOriginXY = HydroVec2{ cfg_.worldBounds.worldOriginX, cfg_.worldBounds.worldOriginY };
		u.worldSpanM = cfg_.worldBounds.worldSpanM;
		u.gridDim = cfg_.budgets.flowmapGridDim;

		u.riverNodeCount = static_cast<uint32_t>( riverNodes_.size() );
		u.lakeCount = static_cast<uint32_t>( lakes_.size() );
		u.obstacleCount = static_cast<uint32_t>( obstacles_.size() );
		u.waterfallCount = static_cast<uint32_t>( waterfalls_.size() );

		u.timeSec = timeSec_;
		u.tidalPhaseRad = tidalPhaseRad_;
		u.tidalAmplitudeM = cfg_.intertidal.tidalAmplitudeM;
		u.swashPeriodSec = cfg_.intertidal.swashPeriodSec;

		uint32_t fl = kHydroFlagNone;
		if ( isEnabled() ) {
			fl |= kHydroFlagEnabled;
		}
		if ( hasTerrainHeightfield_ ) {
			fl |= kHydroFlagHasTerrainHeightfield;
		}
		if ( cfg_.worldBounds.enableOceanCoast ) {
			fl |= kHydroFlagOceanCoastEnabled;
		}
		if ( cfg_.intertidal.enableIntertidalSwash ) {
			fl |= kHydroFlagIntertidalSwashEnabled;
		}
		if ( cfg_.obstacles.enableObstacleWake ) {
			fl |= kHydroFlagObstacleWakeEnabled;
		}
		u.flags = fl;

		u.oceanMeanSeaLevelM = cfg_.worldBounds.oceanMeanSeaLevelM;
		u.swashZoneWidthM = cfg_.intertidal.swashZoneWidthM;
		u.swashRunupHeightM = cfg_.intertidal.swashRunupHeightM;
		u.swashRetentionMin01 = cfg_.intertidal.swashRetentionMin01;

		u.froudeRapidsOnset = cfg_.hydraulics.froudeRapidsOnset;
		u.froudeRapidsFull = cfg_.hydraulics.froudeRapidsFull;
		u.foamDecayRate = cfg_.hydraulics.foamDecayRate;

		u.obstacleWakeLengthScale = cfg_.obstacles.wakeLengthScale;
		u.obstacleWakeSpread = cfg_.obstacles.wakeSpreadFactor;
		u.obstacleWakeFoamGain = cfg_.obstacles.wakeFoamGain;
		u.obstacleStrouhalNumber = cfg_.obstacles.strouhalNumber;

		u.riverBankBlendM = cfg_.hydraulics.riverBankBlendM;
		u.oceanWaveDirX = cfg_.intertidal.oceanWaveDirX;
		u.oceanWaveDirY = cfg_.intertidal.oceanWaveDirY;
		u.oceanLongshoreDriftMps = cfg_.intertidal.oceanLongshoreDriftMps;

		u.maxRiverSpeedMps = cfg_.hydraulics.maxRiverSpeedMps;
		u.minHydraulicDepthM = cfg_.hydraulics.minHydraulicDepthM;
		u.capillaryWetMarginHeightM = cfg_.intertidal.capillaryWetMarginHeightM;
		u.wetShorelineDecayExp = cfg_.intertidal.wetShorelineDecayExp;
		u.lakeCirculationSpeedScale = cfg_.lakeBasin.lakeCirculationSpeedScale;
		u.stepDtSec = lastDtSec_;
		u.reservedPad1 = 0.0f;
		u.reservedPad2 = 0.0f;
		return u;
	}

	// Pass 1 CPU reference (exact parity with Metal kernel `hydrologyBakeFlowmapAndDepth`).
	void bakeFlowmapCpu() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const HydrologyUniforms u = buildUniforms();
		const uint32_t dim = u.gridDim;
		const float* terrainPtr = terrainHeights_.data();
		const RiverNodeGpu* riverPtr = riverNodes_.data();
		const LakeBasinGpu* lakePtr = lakes_.data();
		const FlowObstacleGpu* obsPtr = obstacles_.data();
		const WaterfallSpillwayRecord* wfPtr = waterfalls_.data();

		for ( uint32_t y = 0u; y < dim; ++y ) {
			for ( uint32_t x = 0u; x < dim; ++x ) {
				const uint32_t idx = hw_detail::hwCellIndex( x, y, dim );
				flowCellsScratch_[idx] =
					evalHydrologyBakeCell( x, y, terrainPtr, riverPtr, lakePtr, obsPtr, wfPtr, u );
			}
		}
	}

	// Pass 2 CPU reference (exact parity with Metal kernel `hydrologyApplyTideAndShorelineSwash`).
	void applyTideAndShorelineSwashCpu() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const HydrologyUniforms u = buildUniforms();
		const uint32_t dim = u.gridDim;
		const WaterFlowCellGpu* inPtr = flowCellsScratch_.data();
		const float* terrainPtr = terrainHeights_.data();
		const WaterfallSpillwayRecord* wfPtr = waterfalls_.data();

		for ( uint32_t y = 0u; y < dim; ++y ) {
			for ( uint32_t x = 0u; x < dim; ++x ) {
				const uint32_t idx = hw_detail::hwCellIndex( x, y, dim );
				flowCellsOut_[idx] = evalHydrologyTideSwashCell( x, y, inPtr, terrainPtr, wfPtr, u );
			}
		}
	}

	void bakeAllCpu() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		bakeFlowmapCpu();
		applyTideAndShorelineSwashCpu();
	}

	void step( float dtSec ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const float safeDt = ( std::isfinite( dtSec ) && dtSec > 0.0f ) ? dtSec : 0.0f;
		if ( safeDt > 0.0f ) {
			lastDtSec_ = safeDt;
		}
		timeSec_ += safeDt;
		if ( autoAdvanceTide_ && cfg_.intertidal.tidalPeriodSec > 0.0f ) {
			tidalPhaseRad_ =
				std::fmod( tidalPhaseRad_ + kHwTwoPi * ( safeDt / cfg_.intertidal.tidalPeriodSec ), kHwTwoPi );
		}
		bakeAllCpu();
	}

	// Direct continuous analytical point query (Pass 1 physics at arbitrary world XY, zero allocs).
	[[nodiscard]] WaterFlowCellGpu evaluateAnalyticalFlowAtWorldXY( float wx, float wy ) const noexcept {
		if ( !isEnabled() ) {
			return makeEmptyWaterFlowCell();
		}
		const HydrologyUniforms u = buildUniforms();
		const float tz = hasTerrainHeightfield_ ? sampleTerrainHeightAtWorldXY( wx, wy ) : 0.0f;
		return evalHydrologyBakePoint( wx, wy, tz, riverNodes_.data(), lakes_.data(), obstacles_.data(),
									   waterfalls_.data(), u );
	}

	[[nodiscard]] WaterFlowCellGpu sampleFlowCell( uint32_t x, uint32_t y ) const noexcept {
		if ( !isEnabled() || x >= cfg_.budgets.flowmapGridDim || y >= cfg_.budgets.flowmapGridDim ) {
			return makeEmptyWaterFlowCell();
		}
		return flowCellsOut_[hw_detail::hwCellIndex( x, y, cfg_.budgets.flowmapGridDim )];
	}

	// Bilinear lookup into baked 2D flowmap & swash field (zero allocs).
	[[nodiscard]] WaterFlowCellGpu sampleFlowAtWorldXY( float wx, float wy ) const noexcept {
		if ( !isEnabled() || flowCellsOut_.empty() ) {
			return makeEmptyWaterFlowCell();
		}
		const uint32_t dim = cfg_.budgets.flowmapGridDim;
		const float invSpan = 1.0f / std::max( cfg_.worldBounds.worldSpanM, 1.0e-3f );
		const float gx = ( wx - cfg_.worldBounds.worldOriginX ) * invSpan * float( dim ) - 0.5f;
		const float gy = ( wy - cfg_.worldBounds.worldOriginY ) * invSpan * float( dim ) - 0.5f;
		const float maxIdx = float( dim - 1u );
		const float cx = std::clamp( gx, 0.0f, maxIdx );
		const float cy = std::clamp( gy, 0.0f, maxIdx );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
		const uint32_t x1 = std::min( x0 + 1u, dim - 1u );
		const uint32_t y1 = std::min( y0 + 1u, dim - 1u );
		const float tx = cx - float( x0 );
		const float ty = cy - float( y0 );

		const WaterFlowCellGpu& c00 = flowCellsOut_[hw_detail::hwCellIndex( x0, y0, dim )];
		const WaterFlowCellGpu& c10 = flowCellsOut_[hw_detail::hwCellIndex( x1, y0, dim )];
		const WaterFlowCellGpu& c01 = flowCellsOut_[hw_detail::hwCellIndex( x0, y1, dim )];
		const WaterFlowCellGpu& c11 = flowCellsOut_[hw_detail::hwCellIndex( x1, y1, dim )];

		const float w00 = ( 1.0f - tx ) * ( 1.0f - ty );
		const float w10 = tx * ( 1.0f - ty );
		const float w01 = ( 1.0f - tx ) * ty;
		const float w11 = tx * ty;

		const float wet00 = ( c00.waterDepthM > 1.0e-5f ) ? w00 : 0.0f;
		const float wet10 = ( c10.waterDepthM > 1.0e-5f ) ? w10 : 0.0f;
		const float wet01 = ( c01.waterDepthM > 1.0e-5f ) ? w01 : 0.0f;
		const float wet11 = ( c11.waterDepthM > 1.0e-5f ) ? w11 : 0.0f;
		const float wetSum = wet00 + wet10 + wet01 + wet11;

		auto bilerp = [&]( float a00, float a10, float a01, float a11 ) noexcept {
			return a00 * w00 + a10 * w10 + a01 * w01 + a11 * w11;
		};
		auto wetBilerp = [&]( float a00, float a10, float a01, float a11 ) noexcept {
			if ( wetSum <= 1.0e-6f ) {
				return 0.0f;
			}
			return ( a00 * wet00 + a10 * wet10 + a01 * wet01 + a11 * wet11 ) / wetSum;
		};

		WaterFlowCellGpu out{};
		// Use wet-cell-weighted bilinear interpolation for waterSurfaceZ & velocityXY so elevated
		// mountain lakes and sunken canyon lakes never blend toward 0.0 m dry cells at shorelines!
		out.waterSurfaceZ = wetBilerp( c00.waterSurfaceZ, c10.waterSurfaceZ, c01.waterSurfaceZ, c11.waterSurfaceZ );
		out.waterDepthM = bilerp( c00.waterDepthM, c10.waterDepthM, c01.waterDepthM, c11.waterDepthM );
		out.velocityXY.x = wetBilerp( c00.velocityXY.x, c10.velocityXY.x, c01.velocityXY.x, c11.velocityXY.x );
		out.velocityXY.y = wetBilerp( c00.velocityXY.y, c10.velocityXY.y, c01.velocityXY.y, c11.velocityXY.y );
		out.foamWhitewater01 =
			bilerp( c00.foamWhitewater01, c10.foamWhitewater01, c01.foamWhitewater01, c11.foamWhitewater01 );
		out.wetShoreline01 =
			bilerp( c00.wetShoreline01, c10.wetShoreline01, c01.wetShoreline01, c11.wetShoreline01 );
		out.turbulenceCurl =
			bilerp( c00.turbulenceCurl, c10.turbulenceCurl, c01.turbulenceCurl, c11.turbulenceCurl );

		// Nearest-neighbor metadata for exact bodyKind & flags (inheriting dominant wet cell on wet shorelines).
		const uint32_t nx = ( tx >= 0.5f ) ? x1 : x0;
		const uint32_t ny = ( ty >= 0.5f ) ? y1 : y0;
		const WaterFlowCellGpu& nearest = flowCellsOut_[hw_detail::hwCellIndex( nx, ny, dim )];
		if ( nearest.waterDepthM > 1.0e-5f || wetSum <= 1.0e-6f ) {
			out.bodyKindAndFlags = nearest.bodyKindAndFlags;
		} else {
			float bestW = wet00;
			uint32_t bestMeta = c00.bodyKindAndFlags;
			if ( wet10 > bestW ) {
				bestW = wet10;
				bestMeta = c10.bodyKindAndFlags;
			}
			if ( wet01 > bestW ) {
				bestW = wet01;
				bestMeta = c01.bodyKindAndFlags;
			}
			if ( wet11 > bestW ) {
				bestMeta = c11.bodyKindAndFlags;
			}
			out.bodyKindAndFlags = bestMeta;
		}
		return out;
	}

	// ========================================================================
	// Seamless Cross-System Coupling: PhysicalFieldBus, SurfaceLiquidField,
	// and OceanSpectrumCoupler (Zero Steady-State Allocations!)
	// ========================================================================

	bool attachToPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		// Always detach from previously owning bus (NEVER pass stale handles to a different bus!).
		detachFromPhysicalFieldBus();
		busVelHandle_ = bus.velocityPressure().registerProducer( &busSampleVelThunk, this );
		busSurfHandle_ = bus.surfaceLiquid().registerProducer( &busSampleSurfThunk, this );
		if ( busVelHandle_ != engine::core::fields::kInvalidProducerHandle ||
			 busSurfHandle_ != engine::core::fields::kInvalidProducerHandle ) {
			attachedBus_ = &bus;
			return true;
		}
		return false;
	}

	void detachFromPhysicalFieldBus() noexcept {
		if ( attachedBus_ != nullptr ) {
			if ( busVelHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)attachedBus_->velocityPressure().unregisterProducer( busVelHandle_ );
				busVelHandle_ = engine::core::fields::kInvalidProducerHandle;
			}
			if ( busSurfHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)attachedBus_->surfaceLiquid().unregisterProducer( busSurfHandle_ );
				busSurfHandle_ = engine::core::fields::kInvalidProducerHandle;
			}
			attachedBus_ = nullptr;
		} else {
			busVelHandle_ = engine::core::fields::kInvalidProducerHandle;
			busSurfHandle_ = engine::core::fields::kInvalidProducerHandle;
		}
	}

	void detachFromPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		if ( attachedBus_ == &bus ) {
			detachFromPhysicalFieldBus();
		}
	}

	[[nodiscard]] bool sampleVelocityPressure(
		simd_float3 worldPosM, engine::core::fields::VelocityPressureSample& out ) const noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		const WaterFlowCellGpu c = sampleFlowAtWorldXY( worldPosM.x, worldPosM.y );
		// Enforce both upper surface bound AND lower riverbed/seabed bound [surfaceZ - depthM, surfaceZ]!
		if ( c.waterDepthM <= 1.0e-4f || worldPosM.z > c.waterSurfaceZ ||
			 worldPosM.z < ( c.waterSurfaceZ - c.waterDepthM ) ) {
			return false;
		}
		const uint32_t kind = unpackWaterCellKind( c.bodyKindAndFlags );
		const float rho = ( kind == kWaterOceanCoast ) ? kHwSeawaterDensityKgM3 : kHwFreshWaterDensityKgM3;
		const float subDepth = std::clamp( c.waterSurfaceZ - worldPosM.z, 0.0f, c.waterDepthM );
		out.velX = c.velocityXY.x;
		out.velY = c.velocityXY.y;
		out.velZ = 0.0f;
		out.overpressurePa = rho * kHwGravityMps2 * subDepth;
		out.densityKgM3 = rho;
		out.temperatureK = engine::core::fields::kAmbientTemperatureKelvin;
		out.vorticityMagPerS = std::fabs( c.turbulenceCurl );
		out.mediumFlags = engine::core::fields::kMediumLiquid;
		return true;
	}

	[[nodiscard]] bool sampleSurfaceLiquid(
		simd_float3 worldPosM, engine::core::fields::SurfaceLiquidSample& out ) const noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		const WaterFlowCellGpu c = sampleFlowAtWorldXY( worldPosM.x, worldPosM.y );
		if ( c.waterDepthM <= 1.0e-4f && c.wetShoreline01 <= 1.0e-3f ) {
			return false;
		}
		const uint32_t kind = unpackWaterCellKind( c.bodyKindAndFlags );
		const uint32_t fl = unpackWaterCellFlags( c.bodyKindAndFlags );
		const bool isSalt = ( kind == kWaterOceanCoast ) || ( ( fl & kCellFlagOceanTidal ) != 0u );

		out.filmThicknessMm = ( c.waterDepthM > 0.0f )
								  ? std::min( c.waterDepthM * 1000.0f, 50.0f )
								  : ( c.wetShoreline01 * 0.85f );
		out.poreSaturation01 = std::clamp( ( c.waterDepthM > 0.0f ) ? 1.0f : c.wetShoreline01, 0.0f, 1.0f );
		out.seepageDepthMm = out.poreSaturation01 * 18.0f;
		out.ageSec = 0.0f;
		out.frictionMultiplier = std::clamp( 1.0f - 0.32f * out.poreSaturation01, 0.45f, 1.0f );
		out.acousticAbsorptionShift = -0.15f * out.poreSaturation01;
		out.scentVolatility01 = 0.25f * out.poreSaturation01;
		out.visualTrailContrast01 = 0.65f * out.poreSaturation01;
		out.primarySpeciesId =
			isSalt ? engine::core::fields::kLiquidSpeciesSaltBrine : engine::core::fields::kLiquidSpeciesFreshWater;
		out.secondarySpeciesId = engine::core::fields::kLiquidSpeciesNone;
		out.speciesMixFrac = 0.0f;
		out.surfaceFlags = ( c.waterDepthM > 0.0f ) ? engine::core::fields::kSurfFlagStandingPuddle
												  : engine::core::fields::kSurfFlagNone;
		return true;
	}

	// Exports active wet shoreline swash & waterfall plunge-splash zones into PhysicalFieldBus
	// lock-free SurfaceDepositEventGpu ring (0 heap allocations!).
	uint32_t exportWetShorelineToPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		if ( !isEnabled() || !bus.surfaceLiquid().isEnabled() ) {
			return 0u;
		}
		const HydrologyUniforms u = buildUniforms();
		const uint32_t dim = u.gridDim;
		const uint32_t maxDeposits = cfg_.budgets.maxBusDepositsPerFrame;
		uint32_t pushed = 0u;

		// Deterministic wet-cell decimation so even narrow swash/bank strips always export cleanly.
		const uint32_t stride = std::max<uint32_t>( 1u, dim / 32u );
		uint32_t seenWet = 0u;
		for ( uint32_t y = 0u; y < dim && pushed < maxDeposits; ++y ) {
			for ( uint32_t x = 0u; x < dim && pushed < maxDeposits; ++x ) {
				const WaterFlowCellGpu& c = flowCellsOut_[hw_detail::hwCellIndex( x, y, dim )];
				if ( c.waterDepthM > 0.0f || c.wetShoreline01 <= 0.10f ) {
					continue;
				}
				if ( ( seenWet++ % stride ) != 0u ) {
					continue;
				}
				const HydroVec2 p = hw_detail::hwCellCenterXY( x, y, u );
				const float z = hasTerrainHeightfield_
									? terrainHeights_[hw_detail::hwCellIndex( x, y, dim )]
									: c.waterSurfaceZ;
				const uint32_t fl = unpackWaterCellFlags( c.bodyKindAndFlags );
				const bool isSalt = ( fl & kCellFlagOceanTidal ) != 0u;
				const uint32_t speciesId = isSalt ? engine::core::fields::kLiquidSpeciesSaltBrine
												  : engine::core::fields::kLiquidSpeciesFreshWater;

				engine::core::fields::SurfaceDepositEventGpu ev{};
				ev.worldX = p.x;
				ev.worldY = p.y;
				ev.worldZ = z;
				ev.volumeMl = c.wetShoreline01 * 45.0f;
				ev.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
					speciesId, engine::core::fields::kDepositSourceCustom,
					engine::core::fields::kDepositFlagNone );
				ev.impactSpeedMps = std::hypot( c.velocityXY.x, c.velocityXY.y ) + 0.5f;
				ev.tempC = 14.0f;
				ev.soluteConcentration01 = isSalt ? 0.035f : 0.0f;
				if ( bus.surfaceLiquid().pushSurfaceDeposit( ev ) ) {
					++pushed;
				}
			}
		}
		return pushed;
	}

	// Exports active waterfall plunge acoustic roar sources to PhysicalFieldBus pressure ring.
	uint32_t exportWaterfallAcousticImpulsesToBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		if ( !isEnabled() || !bus.velocityPressure().isEnabled() ) {
			return 0u;
		}
		uint32_t pushed = 0u;
		for ( const WaterfallSpillwayRecord& wf : waterfalls_ ) {
			engine::core::fields::PressureImpulseEventGpu ev{};
			ev.worldX = wf.plungePosM.x;
			ev.worldY = wf.plungePosM.y;
			ev.worldZ = wf.plungePosM.z;
			// Convert dB SPL to acoustic RMS pressure (p_ref = 20 uPa).
			ev.overpressurePa = 2.0e-5f * std::pow( 10.0f, wf.acousticRoarDb / 20.0f );
			ev.impulseDirX = 0.0f;
			ev.impulseDirY = 0.0f;
			ev.impulseDirZ = 1.0f;
			ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
				engine::core::fields::kPressureSourceCustom,
				engine::core::fields::kPressureFlagAcousticOnly );
			if ( bus.velocityPressure().pushPressureImpulse( ev ) ) {
				++pushed;
			}
		}
		return pushed;
	}

	// Direct zero-alloc wet-shoreline & swash handoff into SurfaceLiquidField cells!
	uint32_t exportWetShorelineToSurfaceLiquidCells(
		std::span<engine::physics::fluids::frontier::SurfaceLiquidCell> cells, uint32_t slfDimX, uint32_t slfDimY,
		float slfOriginX, float slfOriginY, float slfCellSizeM, float dtSec ) const noexcept {
		using namespace engine::physics::fluids::frontier;
		if ( !isEnabled() || slfDimX == 0u || slfDimY == 0u || slfCellSizeM <= 0.0f ) {
			return 0u;
		}
		const size_t total = static_cast<size_t>( slfDimX ) * static_cast<size_t>( slfDimY );
		if ( cells.size() < total ) {
			return 0u;
		}
		const float safeDt = std::clamp( dtSec, 0.0f, 0.25f );
		uint32_t wettedCount = 0u;

		for ( uint32_t y = 0u; y < slfDimY; ++y ) {
			const float wy = slfOriginY + ( float( y ) + 0.5f ) * slfCellSizeM;
			for ( uint32_t x = 0u; x < slfDimX; ++x ) {
				const float wx = slfOriginX + ( float( x ) + 0.5f ) * slfCellSizeM;
				const WaterFlowCellGpu hc = sampleFlowAtWorldXY( wx, wy );
				if ( hc.waterDepthM <= 1.0e-4f && hc.wetShoreline01 <= 1.0e-3f ) {
					continue;
				}
				SurfaceLiquidCell& sc = cells[size_t( y ) * size_t( slfDimX ) + size_t( x )];
				const uint32_t kind = unpackWaterCellKind( hc.bodyKindAndFlags );
				const uint32_t fl = unpackWaterCellFlags( hc.bodyKindAndFlags );
				const bool isSalt = ( kind == kWaterOceanCoast ) || ( ( fl & kCellFlagOceanTidal ) != 0u );
				const uint32_t thermoSpecies = isSalt ? engine::physics::thermo::kLiquidSpeciesSeawaterBrine
													  : engine::physics::thermo::kLiquidSpeciesFreshWater;

				const float targetFilmM = ( hc.waterDepthM > 0.0f )
											  ? std::min( hc.waterDepthM, 0.025f )
											  : ( hc.wetShoreline01 * 0.0012f );
				const float targetSubM = ( hc.waterDepthM > 0.0f ) ? 0.008f : ( hc.wetShoreline01 * 0.006f );
				const float blend = ( safeDt > 0.0f ) ? std::clamp( safeDt * 6.0f, 0.05f, 1.0f ) : 1.0f;

				sc.hFilmM = std::max( sc.hFilmM, sc.hFilmM + ( targetFilmM - sc.hFilmM ) * blend );
				sc.hSubM = std::max( sc.hSubM, sc.hSubM + ( targetSubM - sc.hSubM ) * blend );
				sc.speciesPack = packCellSpecies( thermoSpecies, kSurfaceLiquidSpeciesNone, 0.0f );
				sc.velPack = packCellVelocity( hc.velocityXY.x, hc.velocityXY.y );
				++wettedCount;
			}
		}
		return wettedCount;
	}

	// Couples OceanSpectrumCoupler deep/shoaling wave sample cleanly onto coastal cells!
	[[nodiscard]] WaterFlowCellGpu coupleOceanSurfaceSample(
		float worldX, float worldY,
		const engine::physics::fluids::frontier::OceanSurfaceSample& oceanSample ) const noexcept {
		WaterFlowCellGpu c = sampleFlowAtWorldXY( worldX, worldY );
		if ( !isEnabled() ) {
			return c;
		}
		const uint32_t kind = unpackWaterCellKind( c.bodyKindAndFlags );
		const uint32_t fl = unpackWaterCellFlags( c.bodyKindAndFlags );
		if ( kind == kWaterOceanCoast || ( ( fl & kCellFlagOceanTidal ) != 0u && c.waterDepthM > 0.0f ) ) {
			c.waterSurfaceZ += oceanSample.displacementM.z;
			c.waterDepthM = std::max( 0.0f, c.waterDepthM + oceanSample.displacementM.z );
			c.velocityXY.x += oceanSample.orbitalVelMps.x;
			c.velocityXY.y += oceanSample.orbitalVelMps.y;
			c.foamWhitewater01 = std::clamp( std::max( c.foamWhitewater01, oceanSample.foam01 ), 0.0f, 1.0f );
		}
		return c;
	}

	// Aligns an OceanCouplerParams domain with this hydrology grid for SWE coastal handoff.
	[[nodiscard]] engine::physics::fluids::frontier::OceanCouplerParams
	alignOceanCouplerParams( engine::physics::fluids::frontier::OceanCouplerParams base ) const noexcept {
		base.sweWidth = cfg_.budgets.flowmapGridDim;
		base.sweHeight = cfg_.budgets.flowmapGridDim;
		base.sweOriginXM = cfg_.worldBounds.worldOriginX;
		base.sweOriginYM = cfg_.worldBounds.worldOriginY;
		base.sweDxM = cfg_.worldBounds.worldSpanM / std::max( float( cfg_.budgets.flowmapGridDim ), 1.0f );
		base.simTimeS = timeSec_;
		return base;
	}

	// Read-only spans for GPU upload & telemetry inspection.
	[[nodiscard]] std::span<const RiverNodeGpu> riverNodes() const noexcept { return riverNodes_; }
	[[nodiscard]] std::span<const LakeBasinGpu> lakes() const noexcept { return lakes_; }
	[[nodiscard]] std::span<const FlowObstacleGpu> obstacles() const noexcept { return obstacles_; }
	[[nodiscard]] std::span<const WaterfallSpillwayRecord> waterfalls() const noexcept { return waterfalls_; }
	[[nodiscard]] std::span<const float> terrainHeights() const noexcept { return terrainHeights_; }
	[[nodiscard]] std::span<const WaterFlowCellGpu> flowCellsIntermediate() const noexcept {
		return flowCellsScratch_;
	}
	[[nodiscard]] std::span<const WaterFlowCellGpu> flowCells() const noexcept { return flowCellsOut_; }
};

} // namespace engine::world::openworld

// ============================================================================
// Metal 3.1 GPU Compute Engine (`#if defined(__OBJC__) && defined(__APPLE__)`)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.budgets.maxVramBudgetBytes (< 10 MiB!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

namespace engine::world::openworld {

class HydrologyGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pBakeFlowmap_ = nil;
	id<MTLComputePipelineState> pTideAndSwash_ = nil;

	id<MTLBuffer> bufFlowCellsA_ = nil;
	id<MTLBuffer> bufFlowCellsB_ = nil;
	id<MTLBuffer> bufTerrainHeights_ = nil;
	id<MTLBuffer> bufRiverNodes_ = nil;
	id<MTLBuffer> bufLakes_ = nil;
	id<MTLBuffer> bufObstacles_ = nil;
	id<MTLBuffer> bufWaterfalls_ = nil;

	HydrologicalWaterConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedRiverNodes_ = 0u;
	uint32_t uploadedLakes_ = 0u;
	uint32_t uploadedObstacles_ = 0u;
	uint32_t uploadedWaterfalls_ = 0u;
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
	HydrologyGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const HydrologicalWaterConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedRiverNodes_ = 0u;
		uploadedLakes_ = 0u;
		uploadedObstacles_ = 0u;
		uploadedWaterfalls_ = 0u;
		initialized_ = false;

		bufFlowCellsA_ = nil;
		bufFlowCellsB_ = nil;
		bufTerrainHeights_ = nil;
		bufRiverNodes_ = nil;
		bufLakes_ = nil;
		bufObstacles_ = nil;
		bufWaterfalls_ = nil;
		pBakeFlowmap_ = nil;
		pTideAndSwash_ = nil;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( cfg_.isValid(), "HydrologyGpuEngine::init received invalid config" );
		requireOrThrow( dev != nil && q != nil && lib != nil,
						"HydrologyGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.budgets.maxVramBudgetBytes ),
						"HydrologyGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pBakeFlowmap_ = makePipeline( gpu_, lib, "hydrologyBakeFlowmapAndDepth" );
		pTideAndSwash_ = makePipeline( gpu_, lib, "hydrologyApplyTideAndShorelineSwash" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t gridCells =
			size_t( cfg_.budgets.flowmapGridDim ) * size_t( cfg_.budgets.flowmapGridDim );
		const size_t flowBytes = gridCells * sizeof( WaterFlowCellGpu );
		const size_t terrainBytes = gridCells * sizeof( float );
		const size_t riverBytes = size_t( cfg_.budgets.maxRiverNodes ) * sizeof( RiverNodeGpu );
		const size_t lakeBytes = size_t( cfg_.budgets.maxLakes ) * sizeof( LakeBasinGpu );
		const size_t obsBytes = size_t( cfg_.budgets.maxObstacles ) * sizeof( FlowObstacleGpu );
		const size_t wfBytes = size_t( cfg_.budgets.maxWaterfalls ) * sizeof( WaterfallSpillwayRecord );

		bufFlowCellsA_ = [gpu_ newBufferWithLength:flowBytes options:shrd];
		bufFlowCellsB_ = [gpu_ newBufferWithLength:flowBytes options:shrd];
		bufTerrainHeights_ = [gpu_ newBufferWithLength:terrainBytes options:shrd];
		bufRiverNodes_ = [gpu_ newBufferWithLength:riverBytes options:shrd];
		bufLakes_ = [gpu_ newBufferWithLength:lakeBytes options:shrd];
		bufObstacles_ = [gpu_ newBufferWithLength:obsBytes options:shrd];
		bufWaterfalls_ = [gpu_ newBufferWithLength:wfBytes options:shrd];

		requireOrThrow( bufFlowCellsA_ && bufFlowCellsB_ && bufTerrainHeights_ && bufRiverNodes_ &&
							bufLakes_ && bufObstacles_ && bufWaterfalls_,
						"HydrologyGpuEngine MTLBuffer allocation failed" );

		std::memset( bufTerrainHeights_.contents, 0, terrainBytes );
		vramBytesAllocated_ = uint64_t( bufFlowCellsA_.length ) + uint64_t( bufFlowCellsB_.length ) +
							  uint64_t( bufTerrainHeights_.length ) + uint64_t( bufRiverNodes_.length ) +
							  uint64_t( bufLakes_.length ) + uint64_t( bufObstacles_.length ) +
							  uint64_t( bufWaterfalls_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const HydrologicalWaterConfig& config() const noexcept { return cfg_; }

	void uploadFromHost( const HydrologicalWaterSystem& host ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const auto rivers = host.riverNodes();
		const auto lakes = host.lakes();
		const auto obs = host.obstacles();
		const auto wfs = host.waterfalls();
		const auto terrain = host.terrainHeights();

		uploadedRiverNodes_ =
			static_cast<uint32_t>( std::min<size_t>( rivers.size(), cfg_.budgets.maxRiverNodes ) );
		uploadedLakes_ = static_cast<uint32_t>( std::min<size_t>( lakes.size(), cfg_.budgets.maxLakes ) );
		uploadedObstacles_ =
			static_cast<uint32_t>( std::min<size_t>( obs.size(), cfg_.budgets.maxObstacles ) );
		uploadedWaterfalls_ =
			static_cast<uint32_t>( std::min<size_t>( wfs.size(), cfg_.budgets.maxWaterfalls ) );

		if ( uploadedRiverNodes_ > 0u ) {
			std::memcpy( bufRiverNodes_.contents, rivers.data(),
						 uploadedRiverNodes_ * sizeof( RiverNodeGpu ) );
		}
		if ( uploadedLakes_ > 0u ) {
			std::memcpy( bufLakes_.contents, lakes.data(), uploadedLakes_ * sizeof( LakeBasinGpu ) );
		}
		if ( uploadedObstacles_ > 0u ) {
			std::memcpy( bufObstacles_.contents, obs.data(), uploadedObstacles_ * sizeof( FlowObstacleGpu ) );
		}
		if ( uploadedWaterfalls_ > 0u ) {
			std::memcpy( bufWaterfalls_.contents, wfs.data(),
						 uploadedWaterfalls_ * sizeof( WaterfallSpillwayRecord ) );
		}
		const size_t gridCells =
			size_t( cfg_.budgets.flowmapGridDim ) * size_t( cfg_.budgets.flowmapGridDim );
		if ( terrain.size() == gridCells ) {
			std::memcpy( bufTerrainHeights_.contents, terrain.data(), gridCells * sizeof( float ) );
		}
	}

	double dispatchBakeAndSwash( HydrologyUniforms u ) {
		if ( !isEnabled() ) {
			return 0.0;
		}
		u.gridDim = cfg_.budgets.flowmapGridDim;
		u.riverNodeCount = std::min( u.riverNodeCount, uploadedRiverNodes_ );
		u.lakeCount = std::min( u.lakeCount, uploadedLakes_ );
		u.obstacleCount = std::min( u.obstacleCount, uploadedObstacles_ );
		u.waterfallCount = std::min( u.waterfallCount, uploadedWaterfalls_ );

		const MTLSize grid = MTLSizeMake( u.gridDim, u.gridDim, 1u );
		const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 16u, u.gridDim ),
										std::min<uint32_t>( 16u, u.gridDim ), 1u );

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		requireOrThrow( cmd != nil, "HydrologyGpuEngine failed to allocate Metal command buffer" );
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pBakeFlowmap_];
			[enc setBuffer:bufFlowCellsA_ offset:0 atIndex:0];
			[enc setBuffer:bufTerrainHeights_ offset:0 atIndex:1];
			[enc setBuffer:bufRiverNodes_ offset:0 atIndex:2];
			[enc setBuffer:bufLakes_ offset:0 atIndex:3];
			[enc setBuffer:bufObstacles_ offset:0 atIndex:4];
			[enc setBuffer:bufWaterfalls_ offset:0 atIndex:5];
			[enc setBytes:&u length:sizeof( u ) atIndex:6];
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pTideAndSwash_];
			[enc setBuffer:bufFlowCellsA_ offset:0 atIndex:0];
			[enc setBuffer:bufFlowCellsB_ offset:0 atIndex:1];
			[enc setBuffer:bufTerrainHeights_ offset:0 atIndex:2];
			[enc setBuffer:bufWaterfalls_ offset:0 atIndex:3];
			[enc setBytes:&u length:sizeof( u ) atIndex:4];
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"HydrologyGpuEngine Metal 3.1 compute dispatch failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const WaterFlowCellGpu> flowCellsIntermediateSpan() const noexcept {
		if ( !isEnabled() || bufFlowCellsA_ == nil ) {
			return {};
		}
		const size_t n = size_t( cfg_.budgets.flowmapGridDim ) * size_t( cfg_.budgets.flowmapGridDim );
		return { static_cast<const WaterFlowCellGpu*>( bufFlowCellsA_.contents ), n };
	}

	[[nodiscard]] std::span<const WaterFlowCellGpu> flowCellsSpan() const noexcept {
		if ( !isEnabled() || bufFlowCellsB_ == nil ) {
			return {};
		}
		const size_t n = size_t( cfg_.budgets.flowmapGridDim ) * size_t( cfg_.budgets.flowmapGridDim );
		return { static_cast<const WaterFlowCellGpu*>( bufFlowCellsB_.contents ), n };
	}
};

} // namespace engine::world::openworld

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_HPP_INCLUDED
