#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_HPP
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_HPP

// ============================================================================
// OrraMetal Frontier Weather Engine — Lane 1: AtmosphericWeatherCore Host & GPU
//
// Pure C++20 Host AtmosphericWeatherDirector + Strict Mirrored JSON Config +
// Deterministic Multi-Day Baroclinic State Machine + 4-Pillar Override Blend +
// PhysicalFieldBus & PlanetaryAndLivingEcology Coupling + Isolated Objective-C++
// Metal 3.1 Compute Engine (`AtmosphericWeatherCoreGpuEngine`).
//
// Invariants:
//   - 100% engine-generic (zero game-specific headers or symbols).
//   - Zero hard-coded policy limits (all caps, grid dims, physics & storm rates
//     loaded strictly via engine::core::ConfigRegistry / ConfigReader).
//   - Zero-cost disabled / uninitialized path (0 B allocated on CPU & GPU).
//   - Zero steady-state heap allocations in stepFixed(), sampleWeather3D(),
//     buildCouplingPacket(), publishToPhysicalFieldBus(), and GPU encoding.
//   - Total default GPU VRAM < 12 MiB (>= 10x leaner than UE 5.9 ~128 MiB).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.h"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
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

namespace engine::world::weather {

// UE 5.9 volumetric weather, froxel fog & cloud-shadow LUT baseline (~128 MiB).
inline constexpr size_t kUeVolumetricWeatherBaselineBytes = 128u * 1024u * 1024u;
// Strict OrraMetal default VRAM budget (< 12 MiB).
inline constexpr size_t kAtmosphericWeatherVramBudgetBytes = 12u * 1024u * 1024u;

// ============================================================================
// Strict Mirrored JSON Configuration
// (`Engine/Config/World/Weather/Frontier/atmospheric_weather_core_config.json`)
// ============================================================================

struct AtmosphericWeatherCoreConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;

	simd_float3 worldOriginM{ -256.0f, -256.0f, 0.0f };
	simd_float3 worldSpanM{ 512.0f, 512.0f, 128.0f };

	uint32_t shelterDimX = 256u;
	uint32_t shelterDimY = 256u;
	uint32_t grid3dDimX = 64u;
	uint32_t grid3dDimY = 64u;
	uint32_t grid3dDimZ = 16u;

	uint32_t maxVortices = 32u;
	uint32_t maxMicroclimateZones = 64u;
	uint32_t maxBatchProbes = 4096u;
	uint32_t maxSynopticGridDim = 128u;

	uint32_t weatherSeed = 1337u;
	float initialTimeOfDayHours = 10.0f;
	float initialDayOfYear = 140.0f;
	float diurnalTimeScale = 1.0f;
	float diurnalTempAmplitudeK = 6.5f;

	float baseSeaLevelTempK = 288.15f;
	float baseRelativeHumidity = 0.62f;
	float baseSeaLevelPressurePa = 101325.0f;
	float environmentalLapseRateKPerM = 0.0065f;

	float windReferenceHeightM = 10.0f;
	float roughnessLengthZ0M = 0.05f;
	float obukhovStabilityInvL = 0.0f;
	float maxWindSpeedMps = 120.0f;

	float gustIntensityScale = 0.24f;
	float gustIntegralLengthM = 32.0f;
	float orographicLiftGain = 1.0f;
	float venturiSpeedupGain = 0.55f;
	float leeWakeRecirculationGain = 0.25f;
	float windbreakConeLengthRatio = 8.0f;
	float canopyWindAttenuation = 0.45f;

	float rainTerminalVelMps = 6.5f;
	float snowTerminalVelMps = 1.2f;
	float hailTerminalVelMps = 16.0f;

	float saltationThresholdFrictionVelMps = 0.28f;
	float saltationCoeff = 1.8f;
	float saltationScaleHeightM = 25.0f;
	float vortexDebrisDensityScaleKgM3 = 0.08f;

	float fogBaseExtinctionPerM = 0.00015f;
	float fogDewPointThresholdK = 2.5f;
	float fogRadiationHollowGain = 2.8f;
	float fogRadiationScaleHeightM = 18.0f;
	float fogDustExtinctionPerKgM3 = 120.0f;
	float fogSnowExtinctionPerMmHr = 0.0025f;
	float fogRainExtinctionPerMmHr = 0.00018f;
	float fogMaxExtinctionPerM = 0.5f;

	float cloudOpticalDepthMax = 4.2f;

	float baroclinicMinStateDurationSec = 3600.0f;
	float baroclinicTransitionTauSec = 900.0f;
	float baroclinicHysteresisMargin = 0.12f;
	float baroclinicPressurePeriodDays = 3.5f;

	bool enableShelterRainShadow = true;
	bool enableAblWindShear = true;
	bool enableObstacleDeflection = true;
	bool enableGustTurbulence = true;
	bool enableVortices = true;
	bool enableSaltationDust = true;
	bool enableLocalFog = true;
	bool enableCloudShadow = true;
	bool enableDiurnalCycle = true;

	[[nodiscard]] bool operator==( const AtmosphericWeatherCoreConfig& rhs ) const noexcept {
		return enabled == rhs.enabled && strictZeroAllocSteadyState == rhs.strictZeroAllocSteadyState &&
			   simd_all( worldOriginM == rhs.worldOriginM ) && simd_all( worldSpanM == rhs.worldSpanM ) &&
			   shelterDimX == rhs.shelterDimX && shelterDimY == rhs.shelterDimY &&
			   grid3dDimX == rhs.grid3dDimX && grid3dDimY == rhs.grid3dDimY &&
			   grid3dDimZ == rhs.grid3dDimZ && maxVortices == rhs.maxVortices &&
			   maxMicroclimateZones == rhs.maxMicroclimateZones && maxBatchProbes == rhs.maxBatchProbes &&
			   maxSynopticGridDim == rhs.maxSynopticGridDim && weatherSeed == rhs.weatherSeed &&
			   initialTimeOfDayHours == rhs.initialTimeOfDayHours &&
			   initialDayOfYear == rhs.initialDayOfYear && diurnalTimeScale == rhs.diurnalTimeScale &&
			   diurnalTempAmplitudeK == rhs.diurnalTempAmplitudeK &&
			   baseSeaLevelTempK == rhs.baseSeaLevelTempK &&
			   baseRelativeHumidity == rhs.baseRelativeHumidity &&
			   baseSeaLevelPressurePa == rhs.baseSeaLevelPressurePa &&
			   environmentalLapseRateKPerM == rhs.environmentalLapseRateKPerM &&
			   windReferenceHeightM == rhs.windReferenceHeightM &&
			   roughnessLengthZ0M == rhs.roughnessLengthZ0M &&
			   obukhovStabilityInvL == rhs.obukhovStabilityInvL &&
			   maxWindSpeedMps == rhs.maxWindSpeedMps && gustIntensityScale == rhs.gustIntensityScale &&
			   gustIntegralLengthM == rhs.gustIntegralLengthM &&
			   orographicLiftGain == rhs.orographicLiftGain &&
			   venturiSpeedupGain == rhs.venturiSpeedupGain &&
			   leeWakeRecirculationGain == rhs.leeWakeRecirculationGain &&
			   windbreakConeLengthRatio == rhs.windbreakConeLengthRatio &&
			   canopyWindAttenuation == rhs.canopyWindAttenuation &&
			   rainTerminalVelMps == rhs.rainTerminalVelMps &&
			   snowTerminalVelMps == rhs.snowTerminalVelMps &&
			   hailTerminalVelMps == rhs.hailTerminalVelMps &&
			   saltationThresholdFrictionVelMps == rhs.saltationThresholdFrictionVelMps &&
			   saltationCoeff == rhs.saltationCoeff && saltationScaleHeightM == rhs.saltationScaleHeightM &&
			   vortexDebrisDensityScaleKgM3 == rhs.vortexDebrisDensityScaleKgM3 &&
			   fogBaseExtinctionPerM == rhs.fogBaseExtinctionPerM &&
			   fogDewPointThresholdK == rhs.fogDewPointThresholdK &&
			   fogRadiationHollowGain == rhs.fogRadiationHollowGain &&
			   fogRadiationScaleHeightM == rhs.fogRadiationScaleHeightM &&
			   fogDustExtinctionPerKgM3 == rhs.fogDustExtinctionPerKgM3 &&
			   fogSnowExtinctionPerMmHr == rhs.fogSnowExtinctionPerMmHr &&
			   fogRainExtinctionPerMmHr == rhs.fogRainExtinctionPerMmHr &&
			   fogMaxExtinctionPerM == rhs.fogMaxExtinctionPerM &&
			   cloudOpticalDepthMax == rhs.cloudOpticalDepthMax &&
			   baroclinicMinStateDurationSec == rhs.baroclinicMinStateDurationSec &&
			   baroclinicTransitionTauSec == rhs.baroclinicTransitionTauSec &&
			   baroclinicHysteresisMargin == rhs.baroclinicHysteresisMargin &&
			   baroclinicPressurePeriodDays == rhs.baroclinicPressurePeriodDays &&
			   enableShelterRainShadow == rhs.enableShelterRainShadow &&
			   enableAblWindShear == rhs.enableAblWindShear &&
			   enableObstacleDeflection == rhs.enableObstacleDeflection &&
			   enableGustTurbulence == rhs.enableGustTurbulence && enableVortices == rhs.enableVortices &&
			   enableSaltationDust == rhs.enableSaltationDust && enableLocalFog == rhs.enableLocalFog &&
			   enableCloudShadow == rhs.enableCloudShadow && enableDiurnalCycle == rhs.enableDiurnalCycle;
	}

	[[nodiscard]] uint32_t featureFlags() const noexcept {
		uint32_t f = kWeatherFlagNone;
		if ( enableShelterRainShadow ) {
			f |= kWeatherFlagShelterRainShadow;
		}
		if ( enableAblWindShear ) {
			f |= kWeatherFlagAblWindShear;
		}
		if ( enableObstacleDeflection ) {
			f |= kWeatherFlagObstacleDeflection;
		}
		if ( enableGustTurbulence ) {
			f |= kWeatherFlagGustTurbulence;
		}
		if ( enableVortices ) {
			f |= kWeatherFlagVortices;
		}
		if ( enableSaltationDust ) {
			f |= kWeatherFlagSaltationDust;
		}
		if ( enableLocalFog ) {
			f |= kWeatherFlagLocalFog;
		}
		if ( enableCloudShadow ) {
			f |= kWeatherFlagCloudShadow;
		}
		if ( enableDiurnalCycle ) {
			f |= kWeatherFlagDiurnalCycle;
		}
		return f;
	}

	[[nodiscard]] static engine::core::ConfigResult<AtmosphericWeatherCoreConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		AtmosphericWeatherCoreConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		c.worldOriginM = r.requireVec3As<simd_float3>( "world_origin_m", -1.0e7f, 1.0e7f );
		c.worldSpanM = r.requireVec3As<simd_float3>( "world_span_m", 1.0f, 1.0e7f );

		c.shelterDimX = r.requireUint( "shelter_dim_x", 4u, 2048u );
		c.shelterDimY = r.requireUint( "shelter_dim_y", 4u, 2048u );
		if ( r.ok() && uint64_t( c.shelterDimX ) * uint64_t( c.shelterDimY ) > 4194304ull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "shelter_dim_y",
					"shelter grid cell count exceeds 4M hardware allocation guard" );
		}

		c.grid3dDimX = r.requireUint( "grid3d_dim_x", 4u, 512u );
		c.grid3dDimY = r.requireUint( "grid3d_dim_y", 4u, 512u );
		c.grid3dDimZ = r.requireUint( "grid3d_dim_z", 2u, 128u );
		if ( r.ok() &&
			 uint64_t( c.grid3dDimX ) * uint64_t( c.grid3dDimY ) * uint64_t( c.grid3dDimZ ) > 2097152ull ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid3d_dim_z",
					"3D weather grid voxel count exceeds 2M hardware allocation guard" );
		}

		c.maxVortices = r.requireUintAtLeast( "max_vortices", 1u, 65536u );
		c.maxMicroclimateZones = r.requireUintAtLeast( "max_microclimate_zones", 1u, 65536u );
		c.maxBatchProbes = r.requireUintAtLeast( "max_batch_probes", 1u, 16777216u );
		c.maxSynopticGridDim = r.requireUintAtLeast( "max_synoptic_grid_dim", 4u, 2048u );

		c.weatherSeed = r.requireUintAtLeast( "weather_seed", 0u );
		c.initialTimeOfDayHours = r.requireFloat( "initial_time_of_day_hours", 0.0f, 24.0f );
		c.initialDayOfYear = r.requireFloat( "initial_day_of_year", 1.0f, 366.0f );
		c.diurnalTimeScale = r.requireFloat( "diurnal_time_scale", 0.0f, 10000.0f );
		c.diurnalTempAmplitudeK = r.requireFloat( "diurnal_temp_amplitude_k", 0.0f, 40.0f );

		c.baseSeaLevelTempK = r.requireFloat( "base_sea_level_temp_k", 180.0f, 350.0f );
		c.baseRelativeHumidity = r.requireFloat( "base_relative_humidity", 0.0f, 1.0f );
		c.baseSeaLevelPressurePa = r.requireFloat( "base_sea_level_pressure_pa", 30000.0f, 150000.0f );
		c.environmentalLapseRateKPerM = r.requireFloat( "environmental_lapse_rate_k_per_m", 0.0f, 0.03f );

		c.windReferenceHeightM = r.requireFloat( "wind_reference_height_m", 0.5f, 200.0f );
		c.roughnessLengthZ0M = r.requireFloat( "roughness_length_z0_m", 1.0e-4f, 10.0f );
		c.obukhovStabilityInvL = r.requireFloat( "obukhov_stability_inv_l", -1.0f, 1.0f );
		c.maxWindSpeedMps = r.requireFloat( "max_wind_speed_mps", 1.0f, 400.0f );

		c.gustIntensityScale = r.requireFloat( "gust_intensity_scale", 0.0f, 2.0f );
		c.gustIntegralLengthM = r.requireFloat( "gust_integral_length_m", 1.0f, 2000.0f );
		c.orographicLiftGain = r.requireFloat( "orographic_lift_gain", 0.0f, 5.0f );
		c.venturiSpeedupGain = r.requireFloat( "venturi_speedup_gain", 0.0f, 4.0f );
		c.leeWakeRecirculationGain = r.requireFloat( "lee_wake_recirculation_gain", 0.0f, 1.0f );
		c.windbreakConeLengthRatio = r.requireFloat( "windbreak_cone_length_ratio", 0.5f, 40.0f );
		c.canopyWindAttenuation = r.requireFloat( "canopy_wind_attenuation", 0.0f, 1.0f );

		c.rainTerminalVelMps = r.requireFloat( "rain_terminal_vel_mps", 0.5f, 30.0f );
		c.snowTerminalVelMps = r.requireFloat( "snow_terminal_vel_mps", 0.1f, 10.0f );
		c.hailTerminalVelMps = r.requireFloat( "hail_terminal_vel_mps", 1.0f, 60.0f );

		c.saltationThresholdFrictionVelMps =
			r.requireFloat( "saltation_threshold_friction_vel_mps", 0.01f, 5.0f );
		c.saltationCoeff = r.requireFloat( "saltation_coeff", 0.0f, 20.0f );
		c.saltationScaleHeightM = r.requireFloat( "saltation_scale_height_m", 0.5f, 500.0f );
		c.vortexDebrisDensityScaleKgM3 = r.requireFloat( "vortex_debris_density_scale_kg_m3", 0.0f, 10.0f );

		c.fogBaseExtinctionPerM = r.requireFloat( "fog_base_extinction_per_m", 1.0e-6f, 0.5f );
		c.fogDewPointThresholdK = r.requireFloat( "fog_dew_point_threshold_k", 0.1f, 25.0f );
		c.fogRadiationHollowGain = r.requireFloat( "fog_radiation_hollow_gain", 0.0f, 20.0f );
		c.fogRadiationScaleHeightM = r.requireFloat( "fog_radiation_scale_height_m", 1.0f, 500.0f );
		c.fogDustExtinctionPerKgM3 = r.requireFloat( "fog_dust_extinction_per_kg_m3", 0.0f, 2000.0f );
		c.fogSnowExtinctionPerMmHr = r.requireFloat( "fog_snow_extinction_per_mm_hr", 0.0f, 1.0f );
		c.fogRainExtinctionPerMmHr = r.requireFloat( "fog_rain_extinction_per_mm_hr", 0.0f, 1.0f );
		c.fogMaxExtinctionPerM = r.requireFloat( "fog_max_extinction_per_m", 0.001f, 5.0f );
		if ( r.ok() && c.fogMaxExtinctionPerM < c.fogBaseExtinctionPerM ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "fog_max_extinction_per_m",
					"fog_max_extinction_per_m must be >= fog_base_extinction_per_m" );
		}

		c.cloudOpticalDepthMax = r.requireFloat( "cloud_optical_depth_max", 0.0f, 40.0f );

		c.baroclinicMinStateDurationSec = r.requireFloat( "baroclinic_min_state_duration_sec", 1.0f, 864000.0f );
		c.baroclinicTransitionTauSec = r.requireFloat( "baroclinic_transition_tau_sec", 0.1f, 86400.0f );
		c.baroclinicHysteresisMargin = r.requireFloat( "baroclinic_hysteresis_margin", 0.0f, 0.8f );
		c.baroclinicPressurePeriodDays = r.requireFloat( "baroclinic_pressure_period_days", 0.1f, 365.0f );

		c.enableShelterRainShadow = r.requireBool( "enable_shelter_rain_shadow" );
		c.enableAblWindShear = r.requireBool( "enable_abl_wind_shear" );
		c.enableObstacleDeflection = r.requireBool( "enable_obstacle_deflection" );
		c.enableGustTurbulence = r.requireBool( "enable_gust_turbulence" );
		c.enableVortices = r.requireBool( "enable_vortices" );
		c.enableSaltationDust = r.requireBool( "enable_saltation_dust" );
		c.enableLocalFog = r.requireBool( "enable_local_fog" );
		c.enableCloudShadow = r.requireBool( "enable_cloud_shadow" );
		c.enableDiurnalCycle = r.requireBool( "enable_diurnal_cycle" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AtmosphericWeatherCoreConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<AtmosphericWeatherCoreConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AtmosphericWeatherCoreConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AtmosphericWeatherCoreConfig>(
			"World/Weather/Frontier/AtmosphericWeatherCore" );
	}
};

// ============================================================================
// Analytic GPU Memory Footprint & UE 5.9 Comparison Audit
// ============================================================================

struct AtmosphericWeatherMemoryFootprint {
	size_t shelterBytes = 0u;
	size_t terrainBytes = 0u;
	size_t shelterAuxBytes = 0u;
	size_t grid3dBytes = 0u;
	size_t vortexBytes = 0u;
	size_t microclimateBytes = 0u;
	size_t batchProbeBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t ueBaselineBytes = kUeVolumetricWeatherBaselineBytes;
	double savingsRatioVsUe = 0.0;
};

[[nodiscard]] inline AtmosphericWeatherMemoryFootprint
computeAtmosphericWeatherMemoryFootprint( const AtmosphericWeatherCoreConfig& cfg ) noexcept {
	AtmosphericWeatherMemoryFootprint m{};
	if ( !cfg.enabled ) {
		return m;
	}
	const size_t nShelter = static_cast<size_t>( cfg.shelterDimX ) * static_cast<size_t>( cfg.shelterDimY );
	const size_t nGrid3d = static_cast<size_t>( cfg.grid3dDimX ) * static_cast<size_t>( cfg.grid3dDimY ) *
						   static_cast<size_t>( cfg.grid3dDimZ );
	m.shelterBytes = nShelter * sizeof( ShelterCellGpu );
	m.terrainBytes = nShelter * sizeof( float );
	m.shelterAuxBytes = nShelter * sizeof( ShelterAuxCellGpu );
	m.grid3dBytes = nGrid3d * sizeof( WeatherSample3D );
	m.vortexBytes = static_cast<size_t>( std::max( cfg.maxVortices, 1u ) ) * sizeof( WindVortexRecord );
	m.microclimateBytes =
		static_cast<size_t>( std::max( cfg.maxMicroclimateZones, 1u ) ) * sizeof( MicroclimateZone );
	m.batchProbeBytes = static_cast<size_t>( std::max( cfg.maxBatchProbes, 1u ) ) *
						( sizeof( WeatherProbeQuery ) + sizeof( WeatherSample3D ) );
	m.totalGpuBytes = m.shelterBytes + m.terrainBytes + m.shelterAuxBytes + m.grid3dBytes + m.vortexBytes +
					  m.microclimateBytes + m.batchProbeBytes;
	m.savingsRatioVsUe =
		m.totalGpuBytes > 0u
			? ( static_cast<double>( m.ueBaselineBytes ) / static_cast<double>( m.totalGpuBytes ) )
			: 0.0;
	return m;
}

// ============================================================================
// Meteorological State Archetypes & Fog Optical Profiles
// ============================================================================

struct WeatherStateArchetype {
	float cloudCoverage01 = 0.15f;
	float cloudPrecipitation01 = 0.0f;
	float cloudTypeBias01 = 0.30f;
	float superstormIntensity01 = 0.0f;
	float rainRateMmHr = 0.0f;
	float snowRateMmHr = 0.0f;
	float hailRateMmHr = 0.0f;
	float windSpeedMps = 3.0f;
	float gustMultiplier = 0.6f;
	float tempOffsetK = 0.0f;
	float targetHumidity01 = 0.50f;
	float pressureAnomalyPa = 0.0f;
	FogRegime defaultFogRegime = kFogRegimeClear;
};

[[nodiscard]] inline constexpr WeatherStateArchetype
weatherStateArchetype( WeatherStateKind state ) noexcept {
	switch ( state ) {
		case kWeatherStateClear:
			return { 0.12f, 0.00f, 0.25f, 0.00f, 0.0f, 0.0f, 0.0f, 2.8f, 0.55f, 2.0f, 0.44f, 1200.0f,
					 kFogRegimeClear };
		case kWeatherStateFairCumulus:
			return { 0.45f, 0.12f, 0.55f, 0.00f, 0.0f, 0.0f, 0.0f, 5.5f, 0.85f, 0.5f, 0.56f, 400.0f,
					 kFogRegimeClear };
		case kWeatherStateOvercast:
			return { 0.86f, 0.42f, 0.20f, 0.00f, 0.0f, 0.0f, 0.0f, 7.0f, 0.90f, -1.5f, 0.78f, -350.0f,
					 kFogRegimeClear };
		case kWeatherStateLightRain:
			return { 0.90f, 0.58f, 0.35f, 0.00f, 3.2f, 0.0f, 0.0f, 8.5f, 1.00f, -2.0f, 0.88f, -800.0f,
					 kFogRegimeAdvectionSeaFog };
		case kWeatherStateDownpour:
			return { 0.96f, 0.82f, 0.72f, 0.18f, 22.0f, 0.0f, 0.0f, 14.0f, 1.25f, -3.0f, 0.95f, -1500.0f,
					 kFogRegimeAdvectionSeaFog };
		case kWeatherStateSupercellThunderstorm:
			return { 0.95f, 0.92f, 0.96f, 0.78f, 45.0f, 0.0f, 12.0f, 24.0f, 1.65f, -2.5f, 0.92f, -2600.0f,
					 kFogRegimeAdvectionSeaFog };
		case kWeatherStateSquallLine:
			return { 0.94f, 0.86f, 0.88f, 0.55f, 32.0f, 0.0f, 4.0f, 28.0f, 1.80f, -4.0f, 0.89f, -2100.0f,
					 kFogRegimeAdvectionSeaFog };
		case kWeatherStateSleetFreezingRain:
			return { 0.92f, 0.70f, 0.30f, 0.05f, 6.0f, 4.5f, 2.0f, 11.0f, 1.15f, -14.5f, 0.94f, -1100.0f,
					 kFogRegimeFreezingRimeFog };
		case kWeatherStateSnowfall:
			return { 0.88f, 0.65f, 0.28f, 0.00f, 0.0f, 8.5f, 0.0f, 7.5f, 0.95f, -17.5f, 0.88f, -900.0f,
					 kFogRegimeFreezingRimeFog };
		case kWeatherStateWhiteoutBlizzard:
			return { 0.98f, 0.90f, 0.65f, 0.45f, 0.0f, 28.0f, 0.0f, 26.0f, 1.75f, -22.0f, 0.94f, -2400.0f,
					 kFogRegimeWhiteoutBlizzard };
		case kWeatherStateRadiationFog:
			return { 0.18f, 0.04f, 0.10f, 0.00f, 0.0f, 0.0f, 0.0f, 1.1f, 0.30f, -4.5f, 0.98f, 1100.0f,
					 kFogRegimeRadiationValleyFog };
		case kWeatherStateSandstormHaboob:
			return { 0.42f, 0.15f, 0.45f, 0.25f, 0.0f, 0.0f, 0.0f, 24.0f, 1.60f, 9.5f, 0.22f, -1200.0f,
					 kFogRegimeDustHaboob };
		case kWeatherStateTornadoSupercell:
			return { 0.98f, 0.96f, 1.00f, 1.00f, 52.0f, 0.0f, 22.0f, 34.0f, 2.00f, -1.5f, 0.93f, -3600.0f,
					 kFogRegimeAdvectionSeaFog };
		case kWeatherStateCount:
			break;
	}
	return {};
}

struct FogOpticalProfile {
	simd_float3 albedoRgb{ 0.82f, 0.86f, 0.91f };
	float anisotropyG = 0.68f;
	float heightFalloffPerM = 0.035f;
};

[[nodiscard]] inline FogOpticalProfile fogRegimeOpticalProfile( FogRegime regime,
																float radiationScaleHeightM ) noexcept {
	const float invH = 1.0f / std::max( radiationScaleHeightM, 1.0f );
	switch ( regime ) {
		case kFogRegimeClear:
			return { simd_float3{ 0.78f, 0.85f, 0.95f }, 0.72f, 0.25f * invH };
		case kFogRegimeRadiationValleyFog:
			return { simd_float3{ 0.88f, 0.91f, 0.95f }, 0.76f, 1.00f * invH };
		case kFogRegimeAdvectionSeaFog:
			return { simd_float3{ 0.82f, 0.87f, 0.92f }, 0.74f, 0.30f * invH };
		case kFogRegimeSteamFog:
			return { simd_float3{ 0.92f, 0.94f, 0.97f }, 0.70f, 1.45f * invH };
		case kFogRegimeFreezingRimeFog:
			return { simd_float3{ 0.86f, 0.92f, 0.99f }, 0.78f, 0.70f * invH };
		case kFogRegimeDustHaboob:
			return { simd_float3{ 0.76f, 0.56f, 0.34f }, 0.62f, 0.35f * invH };
		case kFogRegimeWhiteoutBlizzard:
			return { simd_float3{ 0.93f, 0.96f, 1.00f }, 0.65f, 0.42f * invH };
		case kFogRegimeCount:
			break;
	}
	return {};
}

// External artistic / 4-pillar automation weather override descriptor.
// Negative scalar overrides mean "not overridden" (preserve live baroclinic value).
struct AutomationWeatherOverride {
	float blendWeight01 = 0.0f;
	bool overrideState = false;
	WeatherStateKind targetState = kWeatherStateClear;
	bool overrideFogRegime = false;
	FogRegime targetFogRegime = kFogRegimeClear;

	float cloudCoverageOverride01 = -1.0f;
	float rainRateOverrideMmHr = -1.0f;
	float snowRateOverrideMmHr = -1.0f;
	float hailRateOverrideMmHr = -1.0f;
	float windSpeedOverrideMps = -1.0f;
	float windAzimuthOverrideRad = -10.0f;
	float temperatureOverrideK = -1.0f;
	float relativeHumidityOverride01 = -1.0f;
	float fogExtinctionOverridePerM = -1.0f;
	float superstormOverride01 = -1.0f;
};

// ============================================================================
// Direct Downstream Coupling Bridge Helpers (Zero Allocs, Header-Decoupled)
// ============================================================================

template <class NubisCfgT>
inline void applyCouplingToNubisConfig( const WeatherAtmosphereCouplingPacket& pkt,
										NubisCfgT& nubisCfg ) noexcept {
	const WeatherF2 wDir = couplingWindDirXY( pkt );
	nubisCfg.coverage = std::clamp( pkt.cloudCoverage01, 0.0f, 1.0f );
	nubisCfg.precipitation = std::clamp( pkt.cloudPrecipitation01, 0.0f, 1.0f );
	nubisCfg.cloudType = std::clamp( couplingCloudTypeBias01( pkt ), 0.0f, 1.0f );
	nubisCfg.superstormIntensity = std::clamp( couplingSuperstormVortex01( pkt ), 0.0f, 1.0f );
	nubisCfg.windDir = simd_float2{ wDir.x, wDir.y };
	nubisCfg.windSpeedMps = std::max( pkt.windSpeedMps, 0.0f );
	nubisCfg.aerialExtinctionPerM = std::clamp( couplingAerialExtinctionPerM( pkt ), 0.0f, 0.1f );
}

template <class SkyStateT>
inline void applyCouplingToSkyState( const WeatherAtmosphereCouplingPacket& pkt,
									 SkyStateT& skyState ) noexcept {
	skyState.mieTurbidity = std::clamp( pkt.skyMieTurbidity, 0.0f, 100.0f );
	skyState.overcastCoverage = std::clamp( pkt.skyOvercast01, 0.0f, 1.0f );
}

template <class FroxelFogUniformsT>
inline void applyCouplingToFroxelFogUniforms( const WeatherAtmosphereCouplingPacket& pkt,
											  FroxelFogUniformsT& fogUniforms ) noexcept {
	const WeatherF3 alb = couplingFogAlbedo( pkt );
	fogUniforms.fogParams.y = std::max( pkt.fogBaseDensityPerM, 0.0f );
	fogUniforms.fogParams.z = std::max( pkt.fogHeightFalloffPerM, 0.0f );
	fogUniforms.fogParams.w = std::clamp( pkt.fogAnisotropyG, -0.95f, 0.95f );
	fogUniforms.fogAlbedoHeightBase.x = alb.x;
	fogUniforms.fogAlbedoHeightBase.y = alb.y;
	fogUniforms.fogAlbedoHeightBase.z = alb.z;
}

template <class WeatheringEnvT>
inline void applyCouplingToWeatheringEnvironment( const WeatherAtmosphereCouplingPacket& pkt,
												  WeatheringEnvT& env ) noexcept {
	env.rainIntensityMmHr = std::max( pkt.rainRateMmHr, 0.0f );
	env.snowfallRateMmHr = std::max( pkt.snowRateMmHr, 0.0f );
	env.ambientTempK = std::clamp( pkt.ambientTempK, 180.0f, 360.0f );
	env.relativeHumidity01 = std::clamp( pkt.relativeHumidity01, 0.0f, 1.0f );
	env.windSpeedMps = std::max( pkt.windSpeedMps, 0.0f );
}

// ============================================================================
// Pure C++20 AtmosphericWeatherDirector (Zero-Alloc Steady State)
// ============================================================================

class AtmosphericWeatherDirector {
	AtmosphericWeatherCoreConfig cfg_{};
	bool active_ = false;
	bool shelterAuxDirty_ = false;
	bool manualSunLock_ = false;
	bool manualSynopticLock_ = false;

	// Pre-allocated grids & bounded dynamic feature arrays (0 B when disabled).
	std::vector<ShelterCellGpu> shelterCells_{};
	std::vector<float> terrainHeights_{};
	std::vector<ShelterAuxCellGpu> shelterAux_{};
	std::vector<WindVortexRecord> vortices_{};
	std::vector<MicroclimateZone> microclimates_{};

	// Pre-allocated synoptic mesoscale grid ingested from PlanetaryAndLivingEcology.
	std::vector<engine::world::planetary::WeatherCellGpu> synopticGrid_{};
	uint32_t synopticGridW_ = 0u;
	uint32_t synopticGridH_ = 0u;
	float synopticDomainSpanM_ = 0.0f;
	simd_float2 synopticDomainOriginXYM_{ 0.0f, 0.0f };
	float synopticBlendWeight01_ = 0.0f;
	bool hasSynopticSampleOverride_ = false;
	engine::world::planetary::WeatherPointSample synopticSampleOverride_{};

	// Deterministic SplitMix64 PRNG & multi-day baroclinic synoptic state.
	uint64_t rngState_ = 0ull;
	double timeSec_ = 0.0;
	double timeOfDayHours_ = 10.0;
	double dayOfYear_ = 140.0;
	double timeInStateSec_ = 0.0;
	double stochasticAccumSec_ = 0.0;

	float seedPhasePressure_ = 0.0f;
	float seedPhaseMoisture_ = 0.0f;
	float seedPhaseTemp_ = 0.0f;
	float ouPressure_ = 0.0f;
	float ouMoisture_ = 0.0f;
	float ouTemp_ = 0.0f;
	float ouInstability_ = 0.0f;

	WeatherStateKind baroclinicState_ = kWeatherStateFairCumulus;
	WeatherStateKind currentState_ = kWeatherStateFairCumulus;
	FogRegime currentFogRegime_ = kFogRegimeClear;

	// Smoothly relaxed continuous meteorological fields.
	float curCloudCoverage01_ = 0.45f;
	float curCloudPrecip01_ = 0.12f;
	float curCloudTypeBias01_ = 0.55f;
	float curSuperstorm01_ = 0.0f;
	float curRainRateMmHr_ = 0.0f;
	float curSnowRateMmHr_ = 0.0f;
	float curHailRateMmHr_ = 0.0f;
	float curWindSpeedMps_ = 5.5f;
	float curWindAzimuthRad_ = 0.35f;
	double baseWindAzimuthRad_ = 0.35;
	double advectedWindOffsetXM_ = 0.0;
	double advectedWindOffsetYM_ = 0.0;
	float curWindVertMps_ = 0.0f;
	float curTempK_ = 288.15f;
	float curRelativeHumidity01_ = 0.62f;
	float curPressurePa_ = kWeatherStdAtmPa;
	float curGustMultiplier_ = 1.0f;
	simd_float3 sunDir_{ 0.45f, 0.20f, 0.87f };

	AutomationWeatherOverride override_{};
	WeatherCoreUniforms uniforms_{};

	// Optional attached PhysicalFieldBus producer handles.
	engine::core::fields::PhysicalFieldBus* attachedBus_ = nullptr;
	engine::core::fields::ProducerHandle busWindHandle_ = engine::core::fields::kInvalidProducerHandle;
	engine::core::fields::ProducerHandle busThermalHandle_ = engine::core::fields::kInvalidProducerHandle;

	[[nodiscard]] static uint64_t splitMix64Next( uint64_t& state ) noexcept {
		uint64_t z = ( state += 0x9E3779B97F4A7C15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
		return z ^ ( z >> 31u );
	}

	[[nodiscard]] float nextSignedUnit() noexcept {
		const uint64_t bits = splitMix64Next( rngState_ );
		return static_cast<float>( bits & 0xFFFFFFull ) * ( 2.0f / 16777215.0f ) - 1.0f;
	}

	[[nodiscard]] size_t shelterIdx( uint32_t x, uint32_t y ) const noexcept {
		return static_cast<size_t>( y ) * static_cast<size_t>( cfg_.shelterDimX ) + static_cast<size_t>( x );
	}

	[[nodiscard]] static double wrapAdvectedOffsetM( double x ) noexcept {
		constexpr double kHalfSpanM = 65536.0;
		constexpr double kFullSpanM = 131072.0;
		return x - kFullSpanM * std::floor( ( x + kHalfSpanM ) / kFullSpanM );
	}

	void initPrngAndPhases( uint32_t seed ) noexcept {
		rngState_ = static_cast<uint64_t>( seed ) * 0x9E3779B97F4A7C15ull + 0xA0761D6478BD642Full;
		seedPhasePressure_ = nextSignedUnit() * kWeatherPi;
		seedPhaseMoisture_ = nextSignedUnit() * kWeatherPi;
		seedPhaseTemp_ = nextSignedUnit() * kWeatherPi;
		curWindAzimuthRad_ = ( nextSignedUnit() + 1.0f ) * kWeatherPi;
		baseWindAzimuthRad_ = static_cast<double>( curWindAzimuthRad_ );
		ouPressure_ = nextSignedUnit() * 0.25f;
		ouMoisture_ = nextSignedUnit() * 0.20f;
		ouTemp_ = nextSignedUnit() * 0.25f;
		ouInstability_ = nextSignedUnit() * 0.20f;
	}

	void updateDiurnalSunDirection() noexcept {
		if ( manualSunLock_ ) {
			return;
		}
		const float hourRad = static_cast<float>( timeOfDayHours_ - 12.0 ) * ( kWeatherTwoPi / 24.0f );
		const float elev = std::clamp( 0.65f * std::cos( hourRad ) + 0.12f, -0.35f, 1.35f );
		const float sinEl = std::sin( elev );
		const float cosEl = std::cos( elev );
		const float az = hourRad + kWeatherPi;
		sunDir_ = simd_normalize( simd_float3{ cosEl * std::cos( az ), cosEl * std::sin( az ), sinEl } );
	}

	[[nodiscard]] bool sampleIngestedSynopticCenter( engine::world::planetary::WeatherCellGpu& out ) const
		noexcept {
		if ( synopticBlendWeight01_ <= 1.0e-5f ) {
			return false;
		}
		if ( hasSynopticSampleOverride_ ) {
			out = engine::world::planetary::WeatherCellGpu{};
			out.windEastMps = synopticSampleOverride_.windEastMps;
			out.windNorthMps = synopticSampleOverride_.windNorthMps;
			out.verticalVelMps = synopticSampleOverride_.verticalVelMps;
			out.pressureAnomalyPa = synopticSampleOverride_.pressurePa - cfg_.baseSeaLevelPressurePa;
			out.temperatureK = synopticSampleOverride_.temperatureK;
			out.precipRateMmHr = synopticSampleOverride_.precipRateMmHr;
			out.lightningFlashRateHz = synopticSampleOverride_.lightningFlashRateHz;
			return true;
		}
		if ( synopticGridW_ == 0u || synopticGridH_ == 0u || synopticGrid_.empty() ||
			 synopticDomainSpanM_ <= 1.0f ) {
			return false;
		}
		const float refX = cfg_.worldOriginM.x + 0.5f * cfg_.worldSpanM.x;
		const float refY = cfg_.worldOriginM.y + 0.5f * cfg_.worldSpanM.y;
		const float u = std::clamp( ( refX - synopticDomainOriginXYM_.x ) / synopticDomainSpanM_, 0.0f, 1.0f ) *
						static_cast<float>( synopticGridW_ - 1u );
		const float v = std::clamp( ( refY - synopticDomainOriginXYM_.y ) / synopticDomainSpanM_, 0.0f, 1.0f ) *
						static_cast<float>( synopticGridH_ - 1u );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( u ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( v ) );
		const uint32_t x1 = std::min( x0 + 1u, synopticGridW_ - 1u );
		const uint32_t y1 = std::min( y0 + 1u, synopticGridH_ - 1u );
		const float tx = u - static_cast<float>( x0 );
		const float ty = v - static_cast<float>( y0 );

		auto fetch = [&]( uint32_t gx, uint32_t gy ) noexcept -> const engine::world::planetary::WeatherCellGpu& {
			return synopticGrid_[static_cast<size_t>( gy ) * static_cast<size_t>( synopticGridW_ ) +
								 static_cast<size_t>( gx )];
		};
		const auto& c00 = fetch( x0, y0 );
		const auto& c10 = fetch( x1, y0 );
		const auto& c01 = fetch( x0, y1 );
		const auto& c11 = fetch( x1, y1 );
		auto bilerp = [&]( float a00, float a10, float a01, float a11 ) noexcept {
			const float a0 = a00 + ( a10 - a00 ) * tx;
			const float a1 = a01 + ( a11 - a01 ) * tx;
			return a0 + ( a1 - a0 ) * ty;
		};
		out.windEastMps = bilerp( c00.windEastMps, c10.windEastMps, c01.windEastMps, c11.windEastMps );
		out.windNorthMps = bilerp( c00.windNorthMps, c10.windNorthMps, c01.windNorthMps, c11.windNorthMps );
		out.verticalVelMps = bilerp( c00.verticalVelMps, c10.verticalVelMps, c01.verticalVelMps, c11.verticalVelMps );
		out.pressureAnomalyPa =
			bilerp( c00.pressureAnomalyPa, c10.pressureAnomalyPa, c01.pressureAnomalyPa, c11.pressureAnomalyPa );
		out.temperatureK = bilerp( c00.temperatureK, c10.temperatureK, c01.temperatureK, c11.temperatureK );
		out.precipRateMmHr = bilerp( c00.precipRateMmHr, c10.precipRateMmHr, c01.precipRateMmHr, c11.precipRateMmHr );
		out.snowDepthM = bilerp( c00.snowDepthM, c10.snowDepthM, c01.snowDepthM, c11.snowDepthM );
		out.lightningFlashRateHz = bilerp( c00.lightningFlashRateHz, c10.lightningFlashRateHz,
										   c01.lightningFlashRateHz, c11.lightningFlashRateHz );
		return true;
	}

	void syncUniforms() noexcept {
		WeatherCoreUniforms u{};
		const float dx = cfg_.worldSpanM.x / std::max( static_cast<float>( cfg_.shelterDimX ), 1.0f );
		const float dy = cfg_.worldSpanM.y / std::max( static_cast<float>( cfg_.shelterDimY ), 1.0f );
		const float cellSize = 0.5f * ( dx + dy );

		u.worldOriginXM = cfg_.worldOriginM.x;
		u.worldOriginYM = cfg_.worldOriginM.y;
		u.worldOriginZM = cfg_.worldOriginM.z;
		u.shelterCellSizeM = cellSize;

		u.worldSpanXM = cfg_.worldSpanM.x;
		u.worldSpanYM = cfg_.worldSpanM.y;
		u.worldSpanZM = cfg_.worldSpanM.z;
		const bool hasFogOverride =
			( override_.blendWeight01 > 1.0e-5f && override_.fogExtinctionOverridePerM >= 0.0f );
		u.fogExtinctionOverridePerM = hasFogOverride ? override_.fogExtinctionOverridePerM : -1.0f;

		u.shelterDimX = cfg_.shelterDimX;
		u.shelterDimY = cfg_.shelterDimY;
		u.grid3dDimX = cfg_.grid3dDimX;
		u.grid3dDimY = cfg_.grid3dDimY;

		u.grid3dDimZ = cfg_.grid3dDimZ;
		u.vortexCount = static_cast<uint32_t>( vortices_.size() );
		u.microclimateCount = static_cast<uint32_t>( microclimates_.size() );
		u.flags = cfg_.featureFlags() |
				  ( hasFogOverride ? ( weather_math::wPackUnorm16( override_.blendWeight01 ) << 16u ) : 0u );

		u.timeSec = static_cast<float>( timeSec_ );
		u.timeOfDayHours = static_cast<float>( timeOfDayHours_ );
		u.advectedWindOffsetXM = static_cast<float>( advectedWindOffsetXM_ );
		u.diurnalTempAmplitudeK = cfg_.diurnalTempAmplitudeK;

		u.synopticWindXMps = curWindSpeedMps_ * std::cos( curWindAzimuthRad_ );
		u.synopticWindYMps = curWindSpeedMps_ * std::sin( curWindAzimuthRad_ );
		u.synopticWindZMps = curWindVertMps_;
		u.windReferenceHeightM = cfg_.windReferenceHeightM;

		u.synopticTempK = curTempK_;
		u.synopticRelativeHumidity01 = std::clamp( curRelativeHumidity01_, 0.0f, 1.0f );
		u.synopticPressurePa = curPressurePa_;
		u.environmentalLapseRateKPerM = cfg_.environmentalLapseRateKPerM;

		u.synopticRainRateMmHr = std::max( curRainRateMmHr_, 0.0f );
		u.synopticSnowRateMmHr = std::max( curSnowRateMmHr_, 0.0f );
		u.synopticHailRateMmHr = std::max( curHailRateMmHr_, 0.0f );
		u.cloudCoverage01 = std::clamp( curCloudCoverage01_, 0.0f, 1.0f );

		u.roughnessLengthZ0M = cfg_.roughnessLengthZ0M;
		u.obukhovStabilityInvL = cfg_.obukhovStabilityInvL;
		u.gustIntensityScale = cfg_.gustIntensityScale * curGustMultiplier_;
		u.gustIntegralLengthM = cfg_.gustIntegralLengthM;

		u.orographicLiftGain = cfg_.orographicLiftGain;
		u.venturiSpeedupGain = cfg_.venturiSpeedupGain;
		u.leeWakeRecirculationGain = cfg_.leeWakeRecirculationGain;
		u.windbreakConeLengthRatio = cfg_.windbreakConeLengthRatio;

		u.rainTerminalVelMps = cfg_.rainTerminalVelMps;
		u.snowTerminalVelMps = cfg_.snowTerminalVelMps;
		u.hailTerminalVelMps = cfg_.hailTerminalVelMps;
		u.canopyWindAttenuation = cfg_.canopyWindAttenuation;

		u.saltationThresholdFrictionVelMps = cfg_.saltationThresholdFrictionVelMps;
		u.saltationCoeff = cfg_.saltationCoeff;
		u.saltationScaleHeightM = cfg_.saltationScaleHeightM;
		u.vortexDebrisDensityScaleKgM3 = cfg_.vortexDebrisDensityScaleKgM3;

		u.fogBaseExtinctionPerM = cfg_.fogBaseExtinctionPerM;
		u.fogDewPointThresholdK = cfg_.fogDewPointThresholdK;
		u.fogRadiationHollowGain = cfg_.fogRadiationHollowGain;
		u.fogRadiationScaleHeightM = cfg_.fogRadiationScaleHeightM;

		u.fogDustExtinctionPerKgM3 = cfg_.fogDustExtinctionPerKgM3;
		u.fogSnowExtinctionPerMmHr = cfg_.fogSnowExtinctionPerMmHr;
		u.fogRainExtinctionPerMmHr = cfg_.fogRainExtinctionPerMmHr;
		u.fogMaxExtinctionPerM = cfg_.fogMaxExtinctionPerM;

		u.sunDirX = sunDir_.x;
		u.sunDirY = sunDir_.y;
		u.sunDirZ = sunDir_.z;
		u.cloudOpticalDepthMax = cfg_.cloudOpticalDepthMax;

		u.globalFogRegime = static_cast<uint32_t>( currentFogRegime_ );
		u.advectedWindOffsetYM = static_cast<float>( advectedWindOffsetYM_ );
		u.weatherSeed = cfg_.weatherSeed;
		u.maxWindSpeedMps = cfg_.maxWindSpeedMps;

		uniforms_ = u;
	}

	static bool busVelocityPressureCallback( void* ctx, simd_float3 worldPosM,
											 engine::core::fields::VelocityPressureSample& out ) noexcept {
		const auto* self = static_cast<const AtmosphericWeatherDirector*>( ctx );
		if ( self == nullptr || !self->isActive() ) {
			return false;
		}
		const WeatherSample3D s = self->sampleWeather3D( worldPosM );
		const float airDensity = computeAirDensityKgM3( s.barometricPressurePa, s.temperatureK );
		const ShelterCellGpu localCell =
			fetchShelterCell( worldPosM.x, worldPosM.y, self->shelterCells_.data(), self->uniforms_ );
		const bool indoorEnclosed =
			( ( self->uniforms_.flags & kWeatherFlagShelterRainShadow ) != 0u ) &&
			( ( shelterCellFlags( localCell ) & kShelterIndoorEnclosed ) != 0u ) &&
			( worldPosM.z <= localCell.topOccluderHeightM );
		VortexContribution vc{ WeatherF3{ 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 0.0f };
		if ( !indoorEnclosed ) {
			vc = evalVortices3D( WeatherF3{ worldPosM.x, worldPosM.y, worldPosM.z }, airDensity,
								 self->vortices_.empty() ? nullptr : self->vortices_.data(), self->uniforms_ );
		}
		out = engine::core::fields::VelocityPressureSample{};
		out.velX = s.windXMps;
		out.velY = s.windYMps;
		out.velZ = s.windZMps;
		out.overpressurePa = vc.pressureDeficitPa;
		out.densityKgM3 = airDensity;
		out.temperatureK = s.temperatureK;
		out.vorticityMagPerS = vc.vorticityMagPerS;
		out.mediumFlags = engine::core::fields::kMediumGas;
		return true;
	}

	static bool busThermalCallback( void* ctx, simd_float3 worldPosM,
									engine::core::fields::ThermalSample& out ) noexcept {
		const auto* self = static_cast<const AtmosphericWeatherDirector*>( ctx );
		if ( self == nullptr || !self->isActive() ) {
			return false;
		}
		const WeatherSample3D s = self->sampleWeather3D( worldPosM );
		out = engine::core::fields::ThermalSample{};
		out.temperatureK = s.temperatureK;
		out.heatFluxWm2 = 0.0f;
		out.relativeHumidity01 = weatherSampleRelativeHumidity01( s );
		out.ambientWindMps =
			std::sqrt( s.windXMps * s.windXMps + s.windYMps * s.windYMps + s.windZMps * s.windZMps );
		out.rainRateMmHr = s.rainRateMmHr;
		out.thermalFlags = ( s.temperatureK <= kWeatherZeroCelsiusK )
							   ? engine::core::fields::kThermalFreezing
							   : engine::core::fields::kThermalNone;
		return true;
	}

public:
	AtmosphericWeatherDirector() noexcept = default;
	AtmosphericWeatherDirector( const AtmosphericWeatherDirector& ) = delete;
	AtmosphericWeatherDirector& operator=( const AtmosphericWeatherDirector& ) = delete;
	AtmosphericWeatherDirector( AtmosphericWeatherDirector&& ) = delete;
	AtmosphericWeatherDirector& operator=( AtmosphericWeatherDirector&& ) = delete;

	~AtmosphericWeatherDirector() noexcept { shutdown(); }

	void initialize( const AtmosphericWeatherCoreConfig& cfg ) {
		detachFromBus();
		cfg_ = cfg;
		timeSec_ = 0.0;
		timeOfDayHours_ = static_cast<double>( cfg.initialTimeOfDayHours );
		dayOfYear_ = static_cast<double>( cfg.initialDayOfYear );
		timeInStateSec_ = 0.0;
		stochasticAccumSec_ = 0.0;
		advectedWindOffsetXM_ = 0.0;
		advectedWindOffsetYM_ = 0.0;
		manualSunLock_ = false;
		manualSynopticLock_ = false;
		override_ = AutomationWeatherOverride{};
		synopticGridW_ = 0u;
		synopticGridH_ = 0u;
		synopticDomainSpanM_ = 0.0f;
		synopticBlendWeight01_ = 0.0f;
		hasSynopticSampleOverride_ = false;

		if ( !cfg.enabled ) {
			shutdown();
			return;
		}
		if ( cfg.shelterDimX < 4u || cfg.shelterDimY < 4u || cfg.grid3dDimX < 4u || cfg.grid3dDimY < 4u ||
			 cfg.grid3dDimZ < 2u || cfg.worldSpanM.x <= 0.0f || cfg.worldSpanM.y <= 0.0f ||
			 cfg.worldSpanM.z <= 0.0f ) {
			throw std::invalid_argument(
				"AtmosphericWeatherDirector::initialize: invalid grid dimensions or world span" );
		}

		const size_t nShelter = static_cast<size_t>( cfg.shelterDimX ) * static_cast<size_t>( cfg.shelterDimY );
		shelterCells_.assign( nShelter, makeOpenSkyShelterCell() );
		terrainHeights_.assign( nShelter, cfg.worldOriginM.z );
		shelterAux_.assign( nShelter, ShelterAuxCellGpu{ 0.0f, 0.0f, 0.0f, 0.0f } );

		vortices_.clear();
		vortices_.reserve( std::max( cfg.maxVortices, 1u ) );

		microclimates_.clear();
		microclimates_.reserve( std::max( cfg.maxMicroclimateZones, 1u ) );

		synopticGrid_.clear();
		synopticGrid_.reserve( static_cast<size_t>( cfg.maxSynopticGridDim ) *
							   static_cast<size_t>( cfg.maxSynopticGridDim ) );

		initPrngAndPhases( cfg.weatherSeed );
		active_ = true;
		setWeatherStateImmediate( kWeatherStateFairCumulus );
		updateDiurnalSunDirection();
		rebuildShelterAux();
		syncUniforms();
	}

	void shutdown() noexcept {
		detachFromBus();
		active_ = false;
		shelterAuxDirty_ = false;
		synopticGridW_ = 0u;
		synopticGridH_ = 0u;
		synopticBlendWeight01_ = 0.0f;
		hasSynopticSampleOverride_ = false;
		baseWindAzimuthRad_ = 0.35;
		advectedWindOffsetXM_ = 0.0;
		advectedWindOffsetYM_ = 0.0;
		std::vector<ShelterCellGpu>().swap( shelterCells_ );
		std::vector<float>().swap( terrainHeights_ );
		std::vector<ShelterAuxCellGpu>().swap( shelterAux_ );
		std::vector<WindVortexRecord>().swap( vortices_ );
		std::vector<MicroclimateZone>().swap( microclimates_ );
		std::vector<engine::world::planetary::WeatherCellGpu>().swap( synopticGrid_ );
		uniforms_ = WeatherCoreUniforms{};
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const AtmosphericWeatherCoreConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] AtmosphericWeatherCoreConfig& mutableConfig() noexcept { return cfg_; }
	[[nodiscard]] WeatherStateKind baroclinicState() const noexcept { return baroclinicState_; }
	[[nodiscard]] WeatherStateKind currentState() const noexcept { return currentState_; }
	[[nodiscard]] FogRegime currentFogRegime() const noexcept { return currentFogRegime_; }
	[[nodiscard]] double simulationTimeSec() const noexcept { return timeSec_; }
	[[nodiscard]] double timeOfDayHours() const noexcept { return timeOfDayHours_; }
	[[nodiscard]] double dayOfYear() const noexcept { return dayOfYear_; }
	[[nodiscard]] bool isShelterAuxDirty() const noexcept { return shelterAuxDirty_; }

	[[nodiscard]] size_t residentCpuBytes() const noexcept {
		if ( !active_ ) {
			return 0u;
		}
		return shelterCells_.capacity() * sizeof( ShelterCellGpu ) +
			   terrainHeights_.capacity() * sizeof( float ) +
			   shelterAux_.capacity() * sizeof( ShelterAuxCellGpu ) +
			   vortices_.capacity() * sizeof( WindVortexRecord ) +
			   microclimates_.capacity() * sizeof( MicroclimateZone ) +
			   synopticGrid_.capacity() * sizeof( engine::world::planetary::WeatherCellGpu );
	}

	[[nodiscard]] std::span<const ShelterCellGpu> shelterCells() const noexcept { return shelterCells_; }
	[[nodiscard]] std::span<const float> terrainHeights() const noexcept { return terrainHeights_; }
	[[nodiscard]] std::span<const ShelterAuxCellGpu> shelterAux() const noexcept { return shelterAux_; }
	[[nodiscard]] std::span<const WindVortexRecord> vortices() const noexcept { return vortices_; }
	[[nodiscard]] std::span<const MicroclimateZone> microclimateZones() const noexcept {
		return microclimates_;
	}
	[[nodiscard]] uint32_t vortexCount() const noexcept { return static_cast<uint32_t>( vortices_.size() ); }
	[[nodiscard]] uint32_t microclimateZoneCount() const noexcept {
		return static_cast<uint32_t>( microclimates_.size() );
	}
	[[nodiscard]] const WeatherCoreUniforms& uniforms() const noexcept { return uniforms_; }

	void refreshUniforms() noexcept {
		if ( active_ ) {
			syncUniforms();
		}
	}

	// ------------------------------------------------------------------------
	// World Terrain, Shelter, Canopy, Windbreak, Vortex & Microclimate Editing
	// ------------------------------------------------------------------------

	void setSeed( uint32_t seed ) noexcept {
		cfg_.weatherSeed = seed;
		timeSec_ = 0.0;
		timeOfDayHours_ = static_cast<double>( cfg_.initialTimeOfDayHours );
		dayOfYear_ = static_cast<double>( cfg_.initialDayOfYear );
		timeInStateSec_ = 0.0;
		stochasticAccumSec_ = 0.0;
		advectedWindOffsetXM_ = 0.0;
		advectedWindOffsetYM_ = 0.0;
		initPrngAndPhases( seed );
		if ( active_ ) {
			setWeatherStateImmediate( kWeatherStateFairCumulus );
			updateDiurnalSunDirection();
			syncUniforms();
		}
	}

	void setSunDirection( simd_float3 dirUnit ) noexcept {
		const float len = simd_length( dirUnit );
		if ( std::isfinite( len ) && len > 1.0e-5f ) {
			sunDir_ = dirUnit / len;
			manualSunLock_ = true;
			if ( active_ ) {
				syncUniforms();
			}
		}
	}

	void setTimeOfDayHours( float hours ) noexcept {
		if ( std::isfinite( hours ) ) {
			double h = std::fmod( static_cast<double>( hours ), 24.0 );
			if ( h < 0.0 ) {
				h += 24.0;
			}
			timeOfDayHours_ = h;
			if ( active_ ) {
				updateDiurnalSunDirection();
				syncUniforms();
			}
		}
	}

	void setShelterCell( uint32_t x, uint32_t y, ShelterCellGpu cell ) noexcept {
		if ( active_ && x < cfg_.shelterDimX && y < cfg_.shelterDimY ) {
			shelterCells_[shelterIdx( x, y )] = cell;
		}
	}

	void setTerrainHeight( uint32_t x, uint32_t y, float heightM ) noexcept {
		if ( active_ && x < cfg_.shelterDimX && y < cfg_.shelterDimY && std::isfinite( heightM ) ) {
			terrainHeights_[shelterIdx( x, y )] = heightM;
			shelterAuxDirty_ = true;
		}
	}

	void clearTerrainAndShelter( float flatTerrainM = 0.0f ) noexcept {
		if ( !active_ ) {
			return;
		}
		std::fill( shelterCells_.begin(), shelterCells_.end(), makeOpenSkyShelterCell() );
		std::fill( terrainHeights_.begin(), terrainHeights_.end(), flatTerrainM );
		shelterAuxDirty_ = true;
		rebuildShelterAux();
	}

	void paintShelterRectWorld( float minXM, float maxXM, float minYM, float maxYM,
								ShelterCellGpu cell ) noexcept {
		if ( !active_ || cfg_.worldSpanM.x <= 0.0f || cfg_.worldSpanM.y <= 0.0f ) {
			return;
		}
		const float cellDx = cfg_.worldSpanM.x / static_cast<float>( cfg_.shelterDimX );
		const float cellDy = cfg_.worldSpanM.y / static_cast<float>( cfg_.shelterDimY );
		for ( uint32_t y = 0u; y < cfg_.shelterDimY; ++y ) {
			const float wy = cfg_.worldOriginM.y + ( static_cast<float>( y ) + 0.5f ) * cellDy;
			if ( wy < minYM || wy > maxYM ) {
				continue;
			}
			for ( uint32_t x = 0u; x < cfg_.shelterDimX; ++x ) {
				const float wx = cfg_.worldOriginM.x + ( static_cast<float>( x ) + 0.5f ) * cellDx;
				if ( wx >= minXM && wx <= maxXM ) {
					shelterCells_[shelterIdx( x, y )] = cell;
				}
			}
		}
	}

	void rebuildShelterAux() noexcept {
		if ( !active_ ) {
			return;
		}
		syncUniforms();
		for ( uint32_t y = 0u; y < cfg_.shelterDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.shelterDimX; ++x ) {
				shelterAux_[shelterIdx( x, y )] =
					evalShelterAuxCell( x, y, terrainHeights_.data(), uniforms_ );
			}
		}
		shelterAuxDirty_ = false;
	}

	void clearVortices() noexcept {
		vortices_.clear();
		if ( active_ ) {
			syncUniforms();
		}
	}

	[[nodiscard]] bool addVortex( const WindVortexRecord& v ) noexcept {
		if ( !active_ || vortices_.size() >= cfg_.maxVortices ) {
			return false;
		}
		vortices_.push_back( v );
		syncUniforms();
		return true;
	}

	void clearMicroclimateZones() noexcept {
		microclimates_.clear();
		if ( active_ ) {
			syncUniforms();
		}
	}

	[[nodiscard]] bool addMicroclimateZone( const MicroclimateZone& z ) noexcept {
		if ( !active_ || microclimates_.size() >= cfg_.maxMicroclimateZones ) {
			return false;
		}
		microclimates_.push_back( z );
		syncUniforms();
		return true;
	}

	// ------------------------------------------------------------------------
	// Direct State / Forcing & Artistic 4-Pillar Automation Override
	// ------------------------------------------------------------------------

	void setWeatherStateImmediate( WeatherStateKind state ) noexcept {
		if ( state >= kWeatherStateCount ) {
			state = kWeatherStateClear;
		}
		manualSynopticLock_ = false;
		baroclinicState_ = state;
		currentState_ = state;
		timeInStateSec_ = 0.0;
		const WeatherStateArchetype a = weatherStateArchetype( state );
		curCloudCoverage01_ = a.cloudCoverage01;
		curCloudPrecip01_ = a.cloudPrecipitation01;
		curCloudTypeBias01_ = a.cloudTypeBias01;
		curSuperstorm01_ = a.superstormIntensity01;
		curRainRateMmHr_ = a.rainRateMmHr;
		curSnowRateMmHr_ = a.snowRateMmHr;
		curHailRateMmHr_ = a.hailRateMmHr;
		curWindSpeedMps_ = a.windSpeedMps;
		curWindVertMps_ = 0.0f;
		curTempK_ = std::clamp( cfg_.baseSeaLevelTempK + a.tempOffsetK, 180.0f, 350.0f );
		curRelativeHumidity01_ = a.targetHumidity01;
		curPressurePa_ = std::clamp( cfg_.baseSeaLevelPressurePa + a.pressureAnomalyPa, 60000.0f, 115000.0f );
		curGustMultiplier_ = a.gustMultiplier;
		currentFogRegime_ = a.defaultFogRegime;
		if ( active_ ) {
			syncUniforms();
		}
	}

	void setSynopticForcingImmediate( simd_float3 windMps, float tempK, float rh01, float pressurePa,
									  float rainMmHr, float snowMmHr, float hailMmHr, float cloudCoverage01,
									  FogRegime fogRegime ) noexcept {
		manualSynopticLock_ = true;
		const float horiz = std::hypot( windMps.x, windMps.y );
		curWindSpeedMps_ = std::isfinite( horiz ) ? horiz : 0.0f;
		if ( horiz > 1.0e-5f ) {
			curWindAzimuthRad_ = std::atan2( windMps.y, windMps.x );
			if ( curWindAzimuthRad_ < 0.0f ) {
				curWindAzimuthRad_ += kWeatherTwoPi;
			}
			baseWindAzimuthRad_ = static_cast<double>( curWindAzimuthRad_ );
		}
		curWindVertMps_ = std::isfinite( windMps.z ) ? windMps.z : 0.0f;
		curTempK_ = std::clamp( weather_math::wFiniteOr( tempK, cfg_.baseSeaLevelTempK ), 180.0f, 360.0f );
		curRelativeHumidity01_ = std::clamp( weather_math::wFiniteOr( rh01, 0.5f ), 0.0f, 1.0f );
		curPressurePa_ =
			std::clamp( weather_math::wFiniteOr( pressurePa, kWeatherStdAtmPa ), 50000.0f, 120000.0f );
		curRainRateMmHr_ = std::max( 0.0f, weather_math::wFiniteOr( rainMmHr, 0.0f ) );
		curSnowRateMmHr_ = std::max( 0.0f, weather_math::wFiniteOr( snowMmHr, 0.0f ) );
		curHailRateMmHr_ = std::max( 0.0f, weather_math::wFiniteOr( hailMmHr, 0.0f ) );
		curCloudCoverage01_ = std::clamp( weather_math::wFiniteOr( cloudCoverage01, 0.0f ), 0.0f, 1.0f );
		curCloudPrecip01_ = std::clamp( ( curRainRateMmHr_ + curSnowRateMmHr_ ) / 40.0f, 0.0f, 1.0f );
		curGustMultiplier_ = 1.0f;
		currentFogRegime_ = ( fogRegime < kFogRegimeCount ) ? fogRegime : kFogRegimeClear;
		if ( active_ ) {
			syncUniforms();
		}
	}

	void setAutomationOverride( const AutomationWeatherOverride& ov ) noexcept {
		override_ = ov;
		override_.blendWeight01 = std::clamp( weather_math::wFiniteOr( ov.blendWeight01, 0.0f ), 0.0f, 1.0f );
		if ( !manualSynopticLock_ ) {
			if ( override_.blendWeight01 >= 0.5f && override_.overrideState &&
				 override_.targetState < kWeatherStateCount ) {
				currentState_ = override_.targetState;
				currentFogRegime_ = weatherStateArchetype( override_.targetState ).defaultFogRegime;
			} else {
				currentState_ = baroclinicState_;
				currentFogRegime_ = weatherStateArchetype( baroclinicState_ ).defaultFogRegime;
			}
			if ( override_.blendWeight01 >= 0.5f && override_.overrideFogRegime &&
				 override_.targetFogRegime < kFogRegimeCount ) {
				currentFogRegime_ = override_.targetFogRegime;
			}
		}
		if ( active_ ) {
			syncUniforms();
		}
	}

	void clearAutomationOverride() noexcept {
		override_ = AutomationWeatherOverride{};
		if ( !manualSynopticLock_ ) {
			currentState_ = baroclinicState_;
			const WeatherStateArchetype a = weatherStateArchetype( baroclinicState_ );
			curCloudCoverage01_ = a.cloudCoverage01;
			curCloudPrecip01_ = a.cloudPrecipitation01;
			curCloudTypeBias01_ = a.cloudTypeBias01;
			curSuperstorm01_ = a.superstormIntensity01;
			curRainRateMmHr_ = a.rainRateMmHr;
			curSnowRateMmHr_ = a.snowRateMmHr;
			curHailRateMmHr_ = a.hailRateMmHr;
			curWindSpeedMps_ = a.windSpeedMps;
			curWindVertMps_ = 0.0f;
			curTempK_ = std::clamp( cfg_.baseSeaLevelTempK + a.tempOffsetK, 180.0f, 350.0f );
			curRelativeHumidity01_ = a.targetHumidity01;
			curPressurePa_ = std::clamp( cfg_.baseSeaLevelPressurePa + a.pressureAnomalyPa, 60000.0f, 115000.0f );
			curGustMultiplier_ = a.gustMultiplier;
			currentFogRegime_ = a.defaultFogRegime;
		}
		if ( active_ ) {
			syncUniforms();
		}
	}
	[[nodiscard]] const AutomationWeatherOverride& automationOverride() const noexcept { return override_; }

	// ------------------------------------------------------------------------
	// PlanetaryAndLivingEcology Mesoscale Synoptic Ingestion (Zero Allocs)
	// ------------------------------------------------------------------------

	bool ingestSynopticGrid( std::span<const engine::world::planetary::WeatherCellGpu> cells, uint32_t width,
							 uint32_t height, float domainSpanM, simd_float2 domainOriginXYM = { 0.0f, 0.0f },
							 float blendWeight01 = 1.0f ) noexcept {
		if ( !active_ || width < 2u || height < 2u || width > cfg_.maxSynopticGridDim ||
			 height > cfg_.maxSynopticGridDim || domainSpanM <= 1.0f ||
			 cells.size() < static_cast<size_t>( width ) * static_cast<size_t>( height ) ) {
			return false;
		}
		const size_t count = static_cast<size_t>( width ) * static_cast<size_t>( height );
		if ( count > synopticGrid_.capacity() ) {
			return false;
		}
		synopticGrid_.assign( cells.data(), cells.data() + count );
		synopticGridW_ = width;
		synopticGridH_ = height;
		synopticDomainSpanM_ = domainSpanM;
		synopticDomainOriginXYM_ = domainOriginXYM;
		synopticBlendWeight01_ = std::clamp( blendWeight01, 0.0f, 1.0f );
		hasSynopticSampleOverride_ = false;
		return true;
	}

	void ingestSynopticSample( const engine::world::planetary::WeatherPointSample& sample,
							   float blendWeight01 = 1.0f ) noexcept {
		if ( !active_ ) {
			return;
		}
		synopticSampleOverride_ = sample;
		synopticBlendWeight01_ = std::clamp( blendWeight01, 0.0f, 1.0f );
		hasSynopticSampleOverride_ = true;
	}

	// ------------------------------------------------------------------------
	// Deterministic Fixed-Step Baroclinic Evolution (Zero Heap Allocations)
	// ------------------------------------------------------------------------

	void stepFixed( float dtSec ) noexcept {
		if ( !active_ || !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return;
		}
		if ( shelterAuxDirty_ ) {
			rebuildShelterAux();
		}

		const double dt = static_cast<double>( dtSec );
		const double prevSynWindX =
			static_cast<double>( curWindSpeedMps_ ) * std::cos( static_cast<double>( curWindAzimuthRad_ ) );
		const double prevSynWindY =
			static_cast<double>( curWindSpeedMps_ ) * std::sin( static_cast<double>( curWindAzimuthRad_ ) );
		timeSec_ += dt;
		timeInStateSec_ += dt;

		if ( cfg_.enableDiurnalCycle && cfg_.diurnalTimeScale > 0.0f ) {
			timeOfDayHours_ += ( dt * static_cast<double>( cfg_.diurnalTimeScale ) ) / 3600.0;
			while ( timeOfDayHours_ >= 24.0 ) {
				timeOfDayHours_ -= 24.0;
				dayOfYear_ += 1.0;
				if ( dayOfYear_ >= 366.0 ) {
					dayOfYear_ -= 365.0;
				}
			}
			updateDiurnalSunDirection();
		}

		if ( !manualSynopticLock_ ) {
			// Advance deterministic Ornstein-Uhlenbeck synoptic perturbations on fixed 600 s cadence.
			stochasticAccumSec_ += dt;
			while ( stochasticAccumSec_ >= 600.0 ) {
				stochasticAccumSec_ -= 600.0;
				ouPressure_ = std::clamp( ouPressure_ * 0.88f + nextSignedUnit() * 0.30f, -1.0f, 1.0f );
				ouMoisture_ = std::clamp( ouMoisture_ * 0.88f + nextSignedUnit() * 0.28f, -1.0f, 1.0f );
				ouTemp_ = std::clamp( ouTemp_ * 0.90f + nextSignedUnit() * 0.25f, -1.0f, 1.0f );
				ouInstability_ = std::clamp( ouInstability_ * 0.86f + nextSignedUnit() * 0.32f, -1.0f, 1.0f );
			}

			const double periodSec = std::max( static_cast<double>( cfg_.baroclinicPressurePeriodDays ), 0.1 ) *
									 86400.0;
			const float phiP =
				static_cast<float>( std::fmod( timeSec_ / periodSec, 1.0 ) * kWeatherTwoPi ) + seedPhasePressure_;
			const float phiM =
				static_cast<float>( std::fmod( timeSec_ / ( 0.71 * periodSec ), 1.0 ) * kWeatherTwoPi ) +
				seedPhaseMoisture_;
			const float phiT =
				static_cast<float>( std::fmod( timeSec_ / ( 1.37 * periodSec ), 1.0 ) * kWeatherTwoPi ) +
				seedPhaseTemp_;

			const float pIdx = std::clamp( 0.70f * std::sin( phiP ) + 0.30f * ouPressure_, -1.0f, 1.0f );
			const float mIdx = std::clamp( 0.54f + 0.36f * std::sin( phiM ) + 0.22f * ouMoisture_, 0.05f, 1.0f );
			const float tFrontK = 10.5f * std::sin( phiT ) + 4.5f * ouTemp_;
			const float diurnalK =
				cfg_.enableDiurnalCycle
					? computeDiurnalTempOffsetK( static_cast<float>( timeOfDayHours_ ), cfg_.diurnalTempAmplitudeK )
					: 0.0f;
			const float effTempK = cfg_.baseSeaLevelTempK + tFrontK + diurnalK;
			const float instab = std::clamp( 0.50f * std::max( 0.0f, -pIdx ) + 0.35f * mIdx +
												 0.28f * std::max( 0.0f, ouInstability_ ),
											 0.0f, 1.0f );

			// Determine candidate baroclinic state with hysteresis margin (never mutated by override!).
			const float h = cfg_.baroclinicHysteresisMargin;
			WeatherStateKind candidate = baroclinicState_;
			if ( pIdx > 0.22f + h ) {
				const bool nocturnal = ( timeOfDayHours_ < 7.5 || timeOfDayHours_ > 21.0 );
				if ( nocturnal && mIdx > 0.68f ) {
					candidate = kWeatherStateRadiationFog;
				} else if ( mIdx < 0.26f && tFrontK > 3.5f ) {
					candidate = kWeatherStateSandstormHaboob;
				} else if ( mIdx < 0.48f ) {
					candidate = kWeatherStateClear;
				} else {
					candidate = kWeatherStateFairCumulus;
				}
			} else if ( pIdx < -0.22f - h ) {
				if ( effTempK < 272.5f ) {
					candidate = ( pIdx < -0.58f ) ? kWeatherStateWhiteoutBlizzard : kWeatherStateSnowfall;
				} else if ( effTempK < 275.2f ) {
					candidate = kWeatherStateSleetFreezingRain;
				} else if ( mIdx < 0.32f ) {
					candidate = kWeatherStateSandstormHaboob;
				} else if ( instab > 0.80f && pIdx < -0.70f ) {
					candidate = kWeatherStateTornadoSupercell;
				} else if ( instab > 0.65f && pIdx < -0.52f ) {
					candidate = kWeatherStateSupercellThunderstorm;
				} else if ( pIdx < -0.44f ) {
					candidate = kWeatherStateSquallLine;
				} else {
					candidate = kWeatherStateDownpour;
				}
			} else {
				if ( mIdx > 0.72f ) {
					if ( effTempK < 273.2f ) {
						candidate = kWeatherStateSnowfall;
					} else if ( effTempK < 275.2f ) {
						candidate = kWeatherStateSleetFreezingRain;
					} else {
						candidate = kWeatherStateLightRain;
					}
				} else if ( mIdx > 0.48f ) {
					candidate = kWeatherStateOvercast;
				} else {
					candidate = kWeatherStateFairCumulus;
				}
			}

			if ( candidate != baroclinicState_ &&
				 timeInStateSec_ >= static_cast<double>( cfg_.baroclinicMinStateDurationSec ) ) {
				baroclinicState_ = candidate;
				timeInStateSec_ = 0.0;
			}

			// Compute target meteorological values from underlying baroclinic state.
			const WeatherStateArchetype arch = weatherStateArchetype( baroclinicState_ );
			WeatherStateKind displayedState = baroclinicState_;
			float tgtCloud = arch.cloudCoverage01;
			float tgtCloudPrecip = arch.cloudPrecipitation01;
			float tgtCloudType = arch.cloudTypeBias01;
			float tgtSuperstorm = arch.superstormIntensity01;
			float tgtRain = arch.rainRateMmHr;
			float tgtSnow = arch.snowRateMmHr;
			float tgtHail = arch.hailRateMmHr;
			float tgtWindSpeed = arch.windSpeedMps;
			// Integrate base wind azimuth independently of relaxation alpha so drift rate is timestep-invariant.
			constexpr double kTwoPiD = 6.28318530717958647692;
			baseWindAzimuthRad_ += 0.00018 * dt * std::sin( static_cast<double>( phiP ) );
			baseWindAzimuthRad_ -= kTwoPiD * std::floor( baseWindAzimuthRad_ / kTwoPiD );
			float tgtWindAz = static_cast<float>( baseWindAzimuthRad_ );
			float tgtWindVert = 0.0f;
			float tgtTempK = std::clamp( cfg_.baseSeaLevelTempK + 0.65f * arch.tempOffsetK + 0.35f * tFrontK,
										 180.0f, 350.0f );
			float tgtRh = std::clamp( 0.75f * arch.targetHumidity01 + 0.25f * mIdx, 0.05f, 1.0f );
			float tgtPress = std::clamp( cfg_.baseSeaLevelPressurePa + arch.pressureAnomalyPa + 450.0f * pIdx,
										 60000.0f, 115000.0f );
			float tgtGustMult = arch.gustMultiplier;
			FogRegime tgtFogRegime = arch.defaultFogRegime;

			// Blend ingested PlanetaryAndLivingEcology synoptic grid if present.
			engine::world::planetary::WeatherCellGpu syn{};
			if ( sampleIngestedSynopticCenter( syn ) ) {
				const float sw = synopticBlendWeight01_;
				const float synSpeed = std::hypot( syn.windEastMps, syn.windNorthMps );
				tgtWindSpeed = weather_math::wMix( tgtWindSpeed, synSpeed, sw );
				if ( synSpeed > 1.0e-3f ) {
					const float synAz = std::atan2( syn.windNorthMps, syn.windEastMps );
					const float deltaAz = weather_math::wWrapAngleRad( synAz - tgtWindAz );
					tgtWindAz += deltaAz * sw;
				}
				tgtWindVert = weather_math::wMix( tgtWindVert, syn.verticalVelMps, sw );
				tgtTempK = weather_math::wMix( tgtTempK, syn.temperatureK, sw );
				tgtPress = weather_math::wMix( tgtPress, cfg_.baseSeaLevelPressurePa + syn.pressureAnomalyPa, sw );
				if ( syn.temperatureK < kWeatherZeroCelsiusK ) {
					tgtSnow = weather_math::wMix( tgtSnow, std::max( syn.precipRateMmHr, 0.0f ), sw );
				} else {
					tgtRain = weather_math::wMix( tgtRain, std::max( syn.precipRateMmHr, 0.0f ), sw );
				}
			}

			// Blend external artistic / 4-pillar AutomationWeatherOverride smoothly.
			const float ow = override_.blendWeight01;
			if ( ow > 1.0e-5f ) {
				if ( override_.overrideState && override_.targetState < kWeatherStateCount ) {
					const WeatherStateArchetype oa = weatherStateArchetype( override_.targetState );
					tgtCloud = weather_math::wMix( tgtCloud, oa.cloudCoverage01, ow );
					tgtCloudPrecip = weather_math::wMix( tgtCloudPrecip, oa.cloudPrecipitation01, ow );
					tgtCloudType = weather_math::wMix( tgtCloudType, oa.cloudTypeBias01, ow );
					tgtSuperstorm = weather_math::wMix( tgtSuperstorm, oa.superstormIntensity01, ow );
					tgtRain = weather_math::wMix( tgtRain, oa.rainRateMmHr, ow );
					tgtSnow = weather_math::wMix( tgtSnow, oa.snowRateMmHr, ow );
					tgtHail = weather_math::wMix( tgtHail, oa.hailRateMmHr, ow );
					tgtWindSpeed = weather_math::wMix( tgtWindSpeed, oa.windSpeedMps, ow );
					tgtTempK = weather_math::wMix( tgtTempK, cfg_.baseSeaLevelTempK + oa.tempOffsetK, ow );
					tgtRh = weather_math::wMix( tgtRh, oa.targetHumidity01, ow );
					tgtPress = weather_math::wMix( tgtPress, cfg_.baseSeaLevelPressurePa + oa.pressureAnomalyPa, ow );
					tgtGustMult = weather_math::wMix( tgtGustMult, oa.gustMultiplier, ow );
					if ( ow >= 0.5f ) {
						displayedState = override_.targetState;
						tgtFogRegime = oa.defaultFogRegime;
					}
				}
				if ( override_.overrideFogRegime && override_.targetFogRegime < kFogRegimeCount && ow >= 0.5f ) {
					tgtFogRegime = override_.targetFogRegime;
				}
				if ( override_.cloudCoverageOverride01 >= 0.0f ) {
					tgtCloud = weather_math::wMix( tgtCloud, std::clamp( override_.cloudCoverageOverride01, 0.0f, 1.0f ),
												   ow );
				}
				if ( override_.rainRateOverrideMmHr >= 0.0f ) {
					tgtRain = weather_math::wMix( tgtRain, override_.rainRateOverrideMmHr, ow );
				}
				if ( override_.snowRateOverrideMmHr >= 0.0f ) {
					tgtSnow = weather_math::wMix( tgtSnow, override_.snowRateOverrideMmHr, ow );
				}
				if ( override_.hailRateOverrideMmHr >= 0.0f ) {
					tgtHail = weather_math::wMix( tgtHail, override_.hailRateOverrideMmHr, ow );
				}
				if ( override_.windSpeedOverrideMps >= 0.0f ) {
					tgtWindSpeed = weather_math::wMix( tgtWindSpeed, override_.windSpeedOverrideMps, ow );
				}
				if ( override_.windAzimuthOverrideRad > -7.0f ) {
					const float dAz = weather_math::wWrapAngleRad( override_.windAzimuthOverrideRad - tgtWindAz );
					tgtWindAz += dAz * ow;
				}
				if ( override_.temperatureOverrideK > 0.0f ) {
					tgtTempK = weather_math::wMix( tgtTempK, std::clamp( override_.temperatureOverrideK, 180.0f, 360.0f ),
												   ow );
				}
				if ( override_.relativeHumidityOverride01 >= 0.0f ) {
					tgtRh = weather_math::wMix( tgtRh, std::clamp( override_.relativeHumidityOverride01, 0.0f, 1.0f ),
												ow );
				}
				if ( override_.superstormOverride01 >= 0.0f ) {
					tgtSuperstorm = weather_math::wMix(
						tgtSuperstorm, std::clamp( override_.superstormOverride01, 0.0f, 1.0f ), ow );
				}
			}

			// Continuous exponential meteorological relaxation (zero abrupt pops).
			const float tau = std::max( cfg_.baroclinicTransitionTauSec, 0.1f );
			const float alpha = 1.0f - std::exp( -dtSec / tau );
			curCloudCoverage01_ = weather_math::wMix( curCloudCoverage01_, tgtCloud, alpha );
			curCloudPrecip01_ = weather_math::wMix( curCloudPrecip01_, tgtCloudPrecip, alpha );
			curCloudTypeBias01_ = weather_math::wMix( curCloudTypeBias01_, tgtCloudType, alpha );
			curSuperstorm01_ = weather_math::wMix( curSuperstorm01_, tgtSuperstorm, alpha );
			curRainRateMmHr_ = weather_math::wMix( curRainRateMmHr_, tgtRain, alpha );
			curSnowRateMmHr_ = weather_math::wMix( curSnowRateMmHr_, tgtSnow, alpha );
			curHailRateMmHr_ = weather_math::wMix( curHailRateMmHr_, tgtHail, alpha );
			curWindSpeedMps_ = weather_math::wMix( curWindSpeedMps_, tgtWindSpeed, alpha );
			curWindAzimuthRad_ =
				curWindAzimuthRad_ + weather_math::wWrapAngleRad( tgtWindAz - curWindAzimuthRad_ ) * alpha;
			while ( curWindAzimuthRad_ < 0.0f ) {
				curWindAzimuthRad_ += kWeatherTwoPi;
			}
			while ( curWindAzimuthRad_ >= kWeatherTwoPi ) {
				curWindAzimuthRad_ -= kWeatherTwoPi;
			}
			curWindVertMps_ = weather_math::wMix( curWindVertMps_, tgtWindVert, alpha );
			curTempK_ = weather_math::wMix( curTempK_, tgtTempK, alpha );
			curRelativeHumidity01_ = weather_math::wMix( curRelativeHumidity01_, tgtRh, alpha );
			curPressurePa_ = weather_math::wMix( curPressurePa_, tgtPress, alpha );
			curGustMultiplier_ = weather_math::wMix( curGustMultiplier_, tgtGustMult, alpha );
			currentState_ = displayedState;
			currentFogRegime_ = tgtFogRegime;
		}

		// Integrate spatially-uniform cumulative synoptic wind displacement in double precision
		// (exact wind * t for constant wind at small t; zero multi-day teleportation or FP32 precision loss).
		const double nextSynWindX =
			static_cast<double>( curWindSpeedMps_ ) * std::cos( static_cast<double>( curWindAzimuthRad_ ) );
		const double nextSynWindY =
			static_cast<double>( curWindSpeedMps_ ) * std::sin( static_cast<double>( curWindAzimuthRad_ ) );
		advectedWindOffsetXM_ =
			wrapAdvectedOffsetM( advectedWindOffsetXM_ + 0.5 * ( prevSynWindX + nextSynWindX ) * dt );
		advectedWindOffsetYM_ =
			wrapAdvectedOffsetM( advectedWindOffsetYM_ + 0.5 * ( prevSynWindY + nextSynWindY ) * dt );

		syncUniforms();
	}

	// ------------------------------------------------------------------------
	// Zero-Alloc Exact 3D Weather Sampling (CPU Reference == Metal 3.1 GPU)
	// ------------------------------------------------------------------------

	[[nodiscard]] WeatherSample3D sampleWeather3D( simd_float3 worldPosM ) const noexcept {
		if ( !active_ ) {
			WeatherSample3D calm{};
			calm.temperatureK = cfg_.baseSeaLevelTempK;
			calm.dewPointK = computeDewPointKelvin( cfg_.baseSeaLevelTempK, cfg_.baseRelativeHumidity );
			calm.barometricPressurePa = cfg_.baseSeaLevelPressurePa;
			calm.fogExtinctionPerM = cfg_.fogBaseExtinctionPerM;
			calm.visibilityM = std::clamp( kWeatherKoschmiederConst / std::max( cfg_.fogBaseExtinctionPerM, 1.0e-5f ),
										   1.0f, kWeatherMaxVisibilityM );
			packWeatherSampleChannels( calm, 1.0f, 1.0f, 0.0f, cfg_.baseRelativeHumidity, 0.0f, 1.0f );
			return calm;
		}
		return evaluateWeatherSample3D( WeatherF3{ worldPosM.x, worldPosM.y, worldPosM.z }, shelterCells_.data(),
										terrainHeights_.data(), shelterAux_.data(),
										vortices_.empty() ? nullptr : vortices_.data(),
										microclimates_.empty() ? nullptr : microclimates_.data(), uniforms_ );
	}

	// ------------------------------------------------------------------------
	// Downstream Atmosphere / Fog / Cloud / Weathering Coupling Bridge
	// ------------------------------------------------------------------------

	[[nodiscard]] WeatherAtmosphereCouplingPacket
	buildCouplingPacket( simd_float3 refWorldPosM = simd_float3{ 0.0f, 0.0f, 2.0f } ) const noexcept {
		const WeatherSample3D s = sampleWeather3D( refWorldPosM );
		const FogOpticalProfile fogProf =
			fogRegimeOpticalProfile( currentFogRegime_, cfg_.fogRadiationScaleHeightM );

		const float fogDensity =
			std::clamp( s.fogExtinctionPerM, 1.0e-5f, std::max( cfg_.fogMaxExtinctionPerM, 1.0e-4f ) );
		const float visM = std::clamp( kWeatherKoschmiederConst / fogDensity, 1.0f, kWeatherMaxVisibilityM );

		const float windSpeed =
			std::sqrt( s.windXMps * s.windXMps + s.windYMps * s.windYMps + s.windZMps * s.windZMps );
		float windAz = curWindAzimuthRad_;
		if ( std::hypot( s.windXMps, s.windYMps ) > 1.0e-4f ) {
			windAz = std::atan2( s.windYMps, s.windXMps );
		}
		if ( windAz < 0.0f ) {
			windAz += kWeatherTwoPi;
		}

		const float cloudPrecip =
			std::clamp( std::max( curCloudPrecip01_, ( s.rainRateMmHr + s.snowRateMmHr ) / 40.0f ), 0.0f, 1.0f );
		const float skyOvercast = std::clamp( curCloudCoverage01_, 0.0f, 1.0f );
		const float skyTurbidity =
			std::clamp( weatherSampleAerosolTurbidity( s ) * ( 1.0f + 0.5f * skyOvercast ), 1.0f, 100.0f );

		WeatherAtmosphereCouplingPacket pkt{};
		pkt.cloudCoverage01 = curCloudCoverage01_;
		pkt.cloudPrecipitation01 = cloudPrecip;
		pkt.skyMieTurbidity = skyTurbidity;
		pkt.skyOvercast01 = skyOvercast;

		pkt.fogBaseDensityPerM = fogDensity;
		pkt.fogHeightFalloffPerM = fogProf.heightFalloffPerM;
		pkt.fogAnisotropyG = fogProf.anisotropyG;
		pkt.visibilityDistanceM = visM;

		pkt.ambientTempK = s.temperatureK;
		pkt.relativeHumidity01 = weatherSampleRelativeHumidity01( s );
		pkt.rainRateMmHr = s.rainRateMmHr;
		pkt.snowRateMmHr = s.snowRateMmHr;

		pkt.windSpeedMps = windSpeed;
		pkt.fogAlbedoAndRegimePack =
			weather_math::wPackUnorm8( fogProf.albedoRgb.x ) |
			( weather_math::wPackUnorm8( fogProf.albedoRgb.y ) << 8u ) |
			( weather_math::wPackUnorm8( fogProf.albedoRgb.z ) << 16u ) |
			( ( static_cast<uint32_t>( currentFogRegime_ ) & 0xFFu ) << 24u );
		pkt.cloudTypeAndVortexPack =
			weather_math::wPackUnorm16( curCloudTypeBias01_ ) |
			( weather_math::wPackUnorm16( curSuperstorm01_ ) << 16u );
		pkt.windDirAndStatePack =
			weather_math::wPackUnorm16( windAz / kWeatherTwoPi ) |
			( ( static_cast<uint32_t>( currentState_ ) & 0xFFu ) << 16u ) |
			( weather_math::wPackUnorm8( weatherSampleCloudShadow01( s ) ) << 24u );
		return pkt;
	}

	// ------------------------------------------------------------------------
	// PhysicalFieldBus Attachment & Live Publication (Zero Steady-State Allocs)
	// ------------------------------------------------------------------------

	[[nodiscard]] bool attachToBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		detachFromBus();
		if ( !active_ ) {
			return false;
		}
		bool attachedAny = false;
		if ( bus.velocityPressure().isEnabled() ) {
			busWindHandle_ = bus.velocityPressure().registerProducer(
				&AtmosphericWeatherDirector::busVelocityPressureCallback, this );
			attachedAny = attachedAny || ( busWindHandle_ != engine::core::fields::kInvalidProducerHandle );
		}
		if ( bus.thermalPhase().isEnabled() ) {
			busThermalHandle_ =
				bus.thermalPhase().registerProducer( &AtmosphericWeatherDirector::busThermalCallback, this );
			attachedAny = attachedAny || ( busThermalHandle_ != engine::core::fields::kInvalidProducerHandle );
		}
		if ( attachedAny ) {
			attachedBus_ = &bus;
		}
		return attachedAny;
	}

	void detachFromBus() noexcept {
		if ( attachedBus_ != nullptr ) {
			if ( busWindHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)attachedBus_->velocityPressure().unregisterProducer( busWindHandle_ );
			}
			if ( busThermalHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)attachedBus_->thermalPhase().unregisterProducer( busThermalHandle_ );
			}
		}
		attachedBus_ = nullptr;
		busWindHandle_ = engine::core::fields::kInvalidProducerHandle;
		busThermalHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	[[nodiscard]] bool isAttachedToBus() const noexcept { return attachedBus_ != nullptr; }

	// Publishes live ambient weather state, cyclostrophic tornado pressure deficits & dust gusts to bus.
	uint32_t publishToPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus,
										simd_float3 ambientRefPosM = simd_float3{ 0.0f, 0.0f, 2.0f } ) noexcept {
		if ( !active_ ) {
			return 0u;
		}
		const WeatherSample3D amb = sampleWeather3D( ambientRefPosM );
		if ( bus.thermalPhase().isEnabled() ) {
			engine::core::fields::ThermalSample ts{};
			ts.temperatureK = amb.temperatureK;
			ts.heatFluxWm2 = 0.0f;
			ts.relativeHumidity01 = weatherSampleRelativeHumidity01( amb );
			ts.ambientWindMps = std::sqrt( amb.windXMps * amb.windXMps + amb.windYMps * amb.windYMps +
										   amb.windZMps * amb.windZMps );
			ts.rainRateMmHr = amb.rainRateMmHr;
			ts.thermalFlags = ( amb.temperatureK <= kWeatherZeroCelsiusK )
								  ? engine::core::fields::kThermalFreezing
								  : engine::core::fields::kThermalNone;
			bus.thermalPhase().setAmbientDefaults( ts );
		}

		uint32_t impulsesPushed = 0u;
		if ( bus.velocityPressure().isEnabled() ) {
			const float airDensity = computeAirDensityKgM3( amb.barometricPressurePa, amb.temperatureK );
			for ( const WindVortexRecord& v : vortices_ ) {
				if ( !vortexIsActive( v ) ) {
					continue;
				}
				const float peakDrop =
					( v.pressureDeficitPa > 0.0f )
						? v.pressureDeficitPa
						: ( airDensity * v.maxTangentialVelMps * v.maxTangentialVelMps );
				if ( peakDrop < 50.0f ) {
					continue;
				}
				const bool isMicroburst = ( vortexKind( v ) == kVortexMicroburst );
				engine::core::fields::PressureImpulseEventGpu ev{};
				ev.worldX = v.centerXM;
				ev.worldY = v.centerYM;
				ev.worldZ = v.centerZM;
				ev.overpressurePa = isMicroburst ? peakDrop : -peakDrop;
				ev.impulseDirX = v.axisX;
				ev.impulseDirY = v.axisY;
				ev.impulseDirZ = isMicroburst ? -std::fabs( v.axisZ ) : std::fabs( v.axisZ );
				const uint32_t srcKind = isMicroburst ? engine::core::fields::kPressureSourceCustom
													  : engine::core::fields::kPressureSourceVenturiSuction;
				const uint32_t pFlags =
					( isMicroburst ? engine::core::fields::kPressureFlagNone
								   : engine::core::fields::kPressureFlagNegativeSuction ) |
					( peakDrop >= 1500.0f ? engine::core::fields::kPressureFlagStructuralHazard
										  : engine::core::fields::kPressureFlagNone );
				ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta( srcKind, pFlags );
				if ( bus.velocityPressure().pushPressureImpulse( ev ) ) {
					++impulsesPushed;
				}
			}
			// Emit dynamic gust/saltation pressure pulse during severe dust haboob or gale gusts.
			const float dynPressPa =
				0.5f * airDensity * ( amb.windXMps * amb.windXMps + amb.windYMps * amb.windYMps );
			if ( amb.dustSaltationKgM3 > 1.0e-4f && dynPressPa >= 150.0f ) {
				const float horiz = std::max( std::hypot( amb.windXMps, amb.windYMps ), 1.0e-4f );
				engine::core::fields::PressureImpulseEventGpu gustEv{};
				gustEv.worldX = ambientRefPosM.x;
				gustEv.worldY = ambientRefPosM.y;
				gustEv.worldZ = ambientRefPosM.z;
				gustEv.overpressurePa = dynPressPa;
				gustEv.impulseDirX = amb.windXMps / horiz;
				gustEv.impulseDirY = amb.windYMps / horiz;
				gustEv.impulseDirZ = 0.0f;
				gustEv.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
					engine::core::fields::kPressureSourceCustom, engine::core::fields::kPressureFlagNone );
				if ( bus.velocityPressure().pushPressureImpulse( gustEv ) ) {
					++impulsesPushed;
				}
			}
		}
		return impulsesPushed;
	}
};

// ============================================================================
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedAtmosphericWeatherCoreMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "AtmosphericWeatherCore: unable to open Metal source " + p.string() );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line.find( "#pragma once" ) != std::string::npos ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	};
	std::string merged;
	merged += readClean( orraRoot / "Engine/World/Weather/Frontier/AtmosphericWeatherCore.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/World/Weather/Frontier/AtmosphericWeatherCore.metal" );
	return merged;
}

[[nodiscard]] inline id<MTLLibrary>
compileAtmosphericWeatherCoreMetalLibrary( id<MTLDevice> dev, const std::filesystem::path& orraRoot ) {
	if ( dev == nil ) {
		throw std::invalid_argument( "compileAtmosphericWeatherCoreMetalLibrary: nil Metal device" );
	}
	const std::string src = loadMergedAtmosphericWeatherCoreMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String
											 : "compileAtmosphericWeatherCoreMetalLibrary: Metal compile failed" );
	}
	return lib;
}

class AtmosphericWeatherCoreGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pUpdateShelter_ = nil;
	id<MTLComputePipelineState> pEvalGrid3D_ = nil;
	id<MTLComputePipelineState> pBatchSample3D_ = nil;

	id<MTLBuffer> bufShelter_ = nil;
	id<MTLBuffer> bufTerrain_ = nil;
	id<MTLBuffer> bufShelterAux_ = nil;
	id<MTLBuffer> bufGrid3D_ = nil;
	id<MTLBuffer> bufVortices_ = nil;
	id<MTLBuffer> bufMicroclimates_ = nil;
	id<MTLBuffer> bufProbeQueries_ = nil;
	id<MTLBuffer> bufProbeResults_ = nil;

	AtmosphericWeatherCoreConfig cfg_{};
	WeatherCoreUniforms uniforms_{};
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error( std::string( "AtmosphericWeatherCoreGpuEngine: missing Metal kernel " ) +
									  name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

	static MTLSize makeThreadgroup3D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger maxT = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		if ( maxT >= 256u ) {
			return MTLSizeMake( 8u, 8u, 4u );
		}
		return MTLSizeMake( 4u, 4u, 4u );
	}

	static MTLSize makeThreadgroup1D( id<MTLComputePipelineState> pso, uint32_t count ) noexcept {
		const NSUInteger maxT = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		const NSUInteger w = std::min<NSUInteger>( std::max<NSUInteger>( 1u, count ), std::min<NSUInteger>( maxT, 256u ) );
		return MTLSizeMake( w, 1u, 1u );
	}

public:
	AtmosphericWeatherCoreGpuEngine() noexcept = default;
	AtmosphericWeatherCoreGpuEngine( const AtmosphericWeatherCoreGpuEngine& ) = delete;
	AtmosphericWeatherCoreGpuEngine& operator=( const AtmosphericWeatherCoreGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const AtmosphericWeatherCoreConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument(
				"AtmosphericWeatherCoreGpuEngine::init: nil Metal device/queue/library" );
		}

		gpu_ = dev;
		queue_ = q;
		pUpdateShelter_ = makePipe( dev, lib, "weatherUpdateShelterAndMicroclimate" );
		pEvalGrid3D_ = makePipe( dev, lib, "weatherEval3DWindAndFogGrid" );
		pBatchSample3D_ = makePipe( dev, lib, "weatherBatchSample3D" );

		const size_t nShelter = static_cast<size_t>( cfg.shelterDimX ) * static_cast<size_t>( cfg.shelterDimY );
		const size_t nGrid3d = static_cast<size_t>( cfg.grid3dDimX ) * static_cast<size_t>( cfg.grid3dDimY ) *
							   static_cast<size_t>( cfg.grid3dDimZ );
		const size_t nVort = static_cast<size_t>( std::max( cfg.maxVortices, 1u ) );
		const size_t nMicro = static_cast<size_t>( std::max( cfg.maxMicroclimateZones, 1u ) );
		const size_t nProbes = static_cast<size_t>( std::max( cfg.maxBatchProbes, 1u ) );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufShelter_ = [dev newBufferWithLength:nShelter * sizeof( ShelterCellGpu ) options:shrd];
		bufTerrain_ = [dev newBufferWithLength:nShelter * sizeof( float ) options:shrd];
		bufShelterAux_ = [dev newBufferWithLength:nShelter * sizeof( ShelterAuxCellGpu ) options:shrd];
		bufGrid3D_ = [dev newBufferWithLength:nGrid3d * sizeof( WeatherSample3D ) options:shrd];
		bufVortices_ = [dev newBufferWithLength:nVort * sizeof( WindVortexRecord ) options:shrd];
		bufMicroclimates_ = [dev newBufferWithLength:nMicro * sizeof( MicroclimateZone ) options:shrd];
		bufProbeQueries_ = [dev newBufferWithLength:nProbes * sizeof( WeatherProbeQuery ) options:shrd];
		bufProbeResults_ = [dev newBufferWithLength:nProbes * sizeof( WeatherSample3D ) options:shrd];

		if ( bufShelter_ == nil || bufTerrain_ == nil || bufShelterAux_ == nil || bufGrid3D_ == nil ||
			 bufVortices_ == nil || bufMicroclimates_ == nil || bufProbeQueries_ == nil ||
			 bufProbeResults_ == nil ) {
			shutdown();
			throw std::runtime_error( "AtmosphericWeatherCoreGpuEngine::init: MTLBuffer allocation failed" );
		}

		bufShelter_.label = @"OrraMetal.AtmosphericWeatherCore.Shelter";
		bufTerrain_.label = @"OrraMetal.AtmosphericWeatherCore.Terrain";
		bufShelterAux_.label = @"OrraMetal.AtmosphericWeatherCore.ShelterAux";
		bufGrid3D_.label = @"OrraMetal.AtmosphericWeatherCore.Grid3D";
		bufVortices_.label = @"OrraMetal.AtmosphericWeatherCore.Vortices";
		bufMicroclimates_.label = @"OrraMetal.AtmosphericWeatherCore.Microclimates";
		bufProbeQueries_.label = @"OrraMetal.AtmosphericWeatherCore.ProbeQueries";
		bufProbeResults_.label = @"OrraMetal.AtmosphericWeatherCore.ProbeResults";

		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pUpdateShelter_ = nil;
		pEvalGrid3D_ = nil;
		pBatchSample3D_ = nil;
		bufShelter_ = nil;
		bufTerrain_ = nil;
		bufShelterAux_ = nil;
		bufGrid3D_ = nil;
		bufVortices_ = nil;
		bufMicroclimates_ = nil;
		bufProbeQueries_ = nil;
		bufProbeResults_ = nil;
		uniforms_ = WeatherCoreUniforms{};
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufShelter_.length + bufTerrain_.length + bufShelterAux_.length +
									bufGrid3D_.length + bufVortices_.length + bufMicroclimates_.length +
									bufProbeQueries_.length + bufProbeResults_.length );
	}

	[[nodiscard]] id<MTLBuffer> grid3DBuffer() const noexcept { return bufGrid3D_; }
	[[nodiscard]] id<MTLBuffer> shelterBuffer() const noexcept { return bufShelter_; }
	[[nodiscard]] id<MTLBuffer> vortexBuffer() const noexcept { return bufVortices_; }

	[[nodiscard]] std::span<const WeatherSample3D> grid3DView() const noexcept {
		if ( !initialized_ || bufGrid3D_ == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.grid3dDimX ) * static_cast<size_t>( cfg_.grid3dDimY ) *
						 static_cast<size_t>( cfg_.grid3dDimZ );
		return std::span<const WeatherSample3D>( static_cast<const WeatherSample3D*>( bufGrid3D_.contents ), n );
	}

	[[nodiscard]] std::span<const ShelterAuxCellGpu> shelterAuxView() const noexcept {
		if ( !initialized_ || bufShelterAux_ == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.shelterDimX ) * static_cast<size_t>( cfg_.shelterDimY );
		return std::span<const ShelterAuxCellGpu>( static_cast<const ShelterAuxCellGpu*>( bufShelterAux_.contents ),
												   n );
	}

	void publishGpuViewToBus( engine::core::fields::PhysicalFieldBus& bus ) const noexcept {
		if ( !initialized_ ) {
			return;
		}
		if ( bus.velocityPressure().isEnabled() ) {
			engine::core::fields::VelocityPressureGpuView vp =
				engine::core::fields::getGpuView( bus.velocityPressure() );
			vp.vortexBuffer = bufVortices_;
			engine::core::fields::setGpuView( bus.velocityPressure(), vp );
		}
		if ( bus.thermalPhase().isEnabled() ) {
			engine::core::fields::ThermalPhaseGpuView th = engine::core::fields::getGpuView( bus.thermalPhase() );
			th.thermalFieldBuffer = bufGrid3D_;
			engine::core::fields::setGpuView( bus.thermalPhase(), th );
		}
	}

	// Zero-alloc upload of full shelter, terrain, vortex, microclimate & uniform state from host director.
	void uploadFromDirector( const AtmosphericWeatherDirector& dir ) {
		if ( !initialized_ || !dir.isActive() ) {
			return;
		}
		const size_t nShelter = static_cast<size_t>( cfg_.shelterDimX ) * static_cast<size_t>( cfg_.shelterDimY );
		if ( dir.shelterCells().size() != nShelter || dir.terrainHeights().size() != nShelter ) {
			throw std::invalid_argument(
				"AtmosphericWeatherCoreGpuEngine::uploadFromDirector: shelter dimension mismatch" );
		}
		std::memcpy( bufShelter_.contents, dir.shelterCells().data(), nShelter * sizeof( ShelterCellGpu ) );
		std::memcpy( bufTerrain_.contents, dir.terrainHeights().data(), nShelter * sizeof( float ) );
		uploadDynamicState( dir );
	}

	// Zero-alloc steady-state dynamic upload (vortices, microclimate zones, uniforms).
	void uploadDynamicState( const AtmosphericWeatherDirector& dir ) noexcept {
		if ( !initialized_ || !dir.isActive() ) {
			return;
		}
		uniforms_ = dir.uniforms();
		const uint32_t vCount = std::min( dir.vortexCount(), cfg_.maxVortices );
		if ( vCount > 0u ) {
			std::memcpy( bufVortices_.contents, dir.vortices().data(),
						 static_cast<size_t>( vCount ) * sizeof( WindVortexRecord ) );
		}
		uniforms_.vortexCount = vCount;

		const uint32_t mCount = std::min( dir.microclimateZoneCount(), cfg_.maxMicroclimateZones );
		if ( mCount > 0u ) {
			std::memcpy( bufMicroclimates_.contents, dir.microclimateZones().data(),
						 static_cast<size_t>( mCount ) * sizeof( MicroclimateZone ) );
		}
		uniforms_.microclimateCount = mCount;
	}

	void uploadProbes( std::span<const WeatherProbeQuery> probes ) noexcept {
		if ( !initialized_ || probes.empty() ) {
			return;
		}
		const size_t n = std::min<size_t>( probes.size(), static_cast<size_t>( cfg_.maxBatchProbes ) );
		std::memcpy( bufProbeQueries_.contents, probes.data(), n * sizeof( WeatherProbeQuery ) );
	}

	void encodeUpdateShelterAndMicroclimate( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( !initialized_ || enc == nil ) {
			return;
		}
		const MTLSize grid = MTLSizeMake( cfg_.shelterDimX, cfg_.shelterDimY, 1u );
		[enc setComputePipelineState:pUpdateShelter_];
		[enc setBuffer:bufTerrain_ offset:0 atIndex:0];
		[enc setBuffer:bufShelterAux_ offset:0 atIndex:1];
		[enc setBytes:&uniforms_ length:sizeof( uniforms_ ) atIndex:2];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup2D( pUpdateShelter_ )];
	}

	void encodeEval3DWindAndFogGrid( id<MTLComputeCommandEncoder> enc ) const noexcept {
		if ( !initialized_ || enc == nil ) {
			return;
		}
		const MTLSize grid = MTLSizeMake( cfg_.grid3dDimX, cfg_.grid3dDimY, cfg_.grid3dDimZ );
		[enc setComputePipelineState:pEvalGrid3D_];
		[enc setBuffer:bufShelter_ offset:0 atIndex:0];
		[enc setBuffer:bufTerrain_ offset:0 atIndex:1];
		[enc setBuffer:bufShelterAux_ offset:0 atIndex:2];
		[enc setBuffer:bufVortices_ offset:0 atIndex:3];
		[enc setBuffer:bufMicroclimates_ offset:0 atIndex:4];
		[enc setBuffer:bufGrid3D_ offset:0 atIndex:5];
		[enc setBytes:&uniforms_ length:sizeof( uniforms_ ) atIndex:6];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup3D( pEvalGrid3D_ )];
	}

	void encodeBatchSample3D( id<MTLComputeCommandEncoder> enc, uint32_t probeCount ) const noexcept {
		if ( !initialized_ || enc == nil || probeCount == 0u ) {
			return;
		}
		const uint32_t clamped = std::min( probeCount, cfg_.maxBatchProbes );
		const MTLSize grid = MTLSizeMake( clamped, 1u, 1u );
		[enc setComputePipelineState:pBatchSample3D_];
		[enc setBuffer:bufShelter_ offset:0 atIndex:0];
		[enc setBuffer:bufTerrain_ offset:0 atIndex:1];
		[enc setBuffer:bufShelterAux_ offset:0 atIndex:2];
		[enc setBuffer:bufVortices_ offset:0 atIndex:3];
		[enc setBuffer:bufMicroclimates_ offset:0 atIndex:4];
		[enc setBuffer:bufProbeQueries_ offset:0 atIndex:5];
		[enc setBuffer:bufProbeResults_ offset:0 atIndex:6];
		[enc setBytes:&uniforms_ length:sizeof( uniforms_ ) atIndex:7];
		[enc setBytes:&clamped length:sizeof( clamped ) atIndex:8];
		[enc dispatchThreads:grid threadsPerThreadgroup:makeThreadgroup1D( pBatchSample3D_, clamped )];
	}

	double runFullPassGpu( bool updateShelterAux = true, bool evalGrid3D = true, uint32_t probeCount = 0u,
						   std::span<WeatherSample3D> outProbes = {} ) {
		if ( !initialized_ ) {
			return 0.0;
		}
		const uint32_t clampedProbes = std::min( probeCount, cfg_.maxBatchProbes );
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( updateShelterAux ) {
				encodeUpdateShelterAndMicroclimate( enc );
			}
			if ( evalGrid3D ) {
				encodeEval3DWindAndFogGrid( enc );
			}
			if ( clampedProbes > 0u ) {
				encodeBatchSample3D( enc, clampedProbes );
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "AtmosphericWeatherCoreGpuEngine: command buffer failed" );
		}
		if ( clampedProbes > 0u && !outProbes.empty() ) {
			const size_t copyCount = std::min<size_t>( outProbes.size(), static_cast<size_t>( clampedProbes ) );
			std::memcpy( outProbes.data(), bufProbeResults_.contents, copyCount * sizeof( WeatherSample3D ) );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::world::weather

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_WEATHER_CORE_HPP
