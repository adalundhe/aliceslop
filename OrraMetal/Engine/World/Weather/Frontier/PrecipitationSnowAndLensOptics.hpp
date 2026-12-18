#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_HPP
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_HPP

// ============================================================================
// OrraMetal Frontier Weather Engine — Lane 2 Host C++20 Engine & Metal 3.1 GPU
//
// Provides:
//   - Strict mirrored JSON configuration (`PrecipitationSnowAndLensConfig`)
//     via `engine::core::ConfigRegistry` / `ConfigReader` (zero hard-coded policy caps).
//   - Zero-cost disabled path (0 CPU bytes, 0 GPU bytes when `enabled == false`).
//   - Zero steady-state heap allocations across precipitation advection,
//     deformable snow/glaze/melt hydrology, lens droplets, and atmospheric optics.
//   - `PhysicalFieldBus` event integration (rain/meltwater `SurfaceDepositEventGpu`
//     ready for `SurfaceLiquidField`, ballistic hail `PressureImpulseEventGpu`).
//   - Isolated `#if defined(__OBJC__) && defined(__APPLE__)` Metal 3.1 GPU runner
//     (`PrecipitationSnowAndLensGpuEngine`) with bit-clean CPU <-> GPU parity.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.h"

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

// UE 5.9 baseline: Niagara precipitation + RVT deformable snow + lens post-process stack (~128 MiB).
inline constexpr size_t kUePrecipSnowOpticsBaselineBytes = 128u * 1024u * 1024u;

// ----------------------------------------------------------------------------
// Strict Mirrored JSON Configuration
// (`Engine/Config/World/Weather/Frontier/precipitation_snow_and_lens_optics_config.json`)
// ----------------------------------------------------------------------------

struct PrecipitationSnowAndLensConfig {
	bool enabled = true;

	// Capacity & grid budgets (all config-driven; upward overrides supported).
	uint32_t maxPrecipParticles = 32768u;
	uint32_t snowGridDimX = 128u;
	uint32_t snowGridDimY = 128u;
	float snowCellSizeM = 0.5f;
	uint32_t maxDeformStamps = 256u;
	uint32_t maxLensDroplets = 512u;
	uint32_t maxOpticsQueries = 4096u;

	// Precipitation microphysics parameters.
	float precipVolumeHalfExtentM = 24.0f;
	float precipCeilingM = 28.0f;
	float precipMinRaindropMm = 0.25f;
	float precipMaxRaindropMm = 6.0f;
	float hailDragCoeff = 0.50f;
	float hailRestitution = 0.35f;
	float shutterTimeSec = 0.0166667f;
	float gustFrequencyHz = 0.45f;
	float shelterCutoffThreshold = 0.50f;

	// Deformable snow, glaze-ice & melt hydrology parameters.
	float freshSnowDensityKgM3 = 100.0f;
	float compactedSnowDensityKgM3 = 550.0f;
	float glazeIceDensityKgM3 = 917.0f;
	float maxSnowDepthM = 4.0f;
	float snowDriftWindThresholdMps = 3.0f;
	float snowDriftTransportRate = 0.35f;
	float snowRimDisplaceRatio = 0.55f;
	float degreeDayMeltMmPerKDay = 4.5f;
	float glazeAccumScale = 1.0f;
	float glazeFullCoverMm = 0.60f;
	float drySnowFriction = 0.55f;
	float wetSlushFriction = 0.32f;
	float blackIceFriction = 0.045f;
	float bareGroundFriction = 0.75f;

	// Camera-lens droplet, frost & wiper parameters.
	float lensBondThreshold = 0.35f;
	float lensSlideDragPerS = 2.4f;
	float lensEvapRateUlPerS = 0.015f;
	float lensFrostRatePerKS = 0.018f;
	float lensWiperHalfWidthUv = 0.08f;
	float lensSpanMm = 36.0f;

	// Physical atmospheric optics parameters.
	float opticsPrimaryRainbowIntensity = 1.0f;
	float opticsSecondaryRainbowIntensity = 0.42f;
	float opticsAlexanderBandStrength = 0.38f;
	float opticsSupernumeraryStrength = 0.35f;
	float opticsHalo22Intensity = 0.85f;
	float opticsHalo46Intensity = 0.25f;
	float opticsParheliaIntensity = 1.25f;
	float opticsLightPillarIntensity = 0.90f;
	float opticsHalo22SigmaDeg = 1.35f;
	float opticsHalo46SigmaDeg = 2.10f;
	float opticsParheliaSigmaDeg = 1.80f;
	float opticsLightPillarWidthDeg = 2.40f;
	float opticsHeroLambdaRNm = 650.0f;
	float opticsHeroLambdaGNm = 545.0f;
	float opticsHeroLambdaBNm = 470.0f;
	float opticsHeroLambdaVNm = 415.0f;

	// Feature enables.
	bool enablePrecipitation = true;
	bool enableDeformableSnow = true;
	bool enableLensDroplets = true;
	bool enableAtmosphericOptics = true;

	[[nodiscard]] bool operator==( const PrecipitationSnowAndLensConfig& ) const noexcept = default;

	[[nodiscard]] uint32_t stepFeatureFlags() const noexcept {
		uint32_t f = kPrecipStepFlagNone;
		if ( enablePrecipitation ) {
			f |= kPrecipStepFlagPrecipitation;
		}
		if ( enableDeformableSnow ) {
			f |= kPrecipStepFlagDeformableSnow | kPrecipStepFlagWindDrift | kPrecipStepFlagMeltHydrology |
				 kPrecipStepFlagGlazeIce;
		}
		if ( enableLensDroplets ) {
			f |= kPrecipStepFlagLensDroplets;
		}
		return f;
	}

	[[nodiscard]] uint32_t opticsFeatureFlags() const noexcept {
		return enableAtmosphericOptics ? kOpticsFlagAll : kOpticsFlagNone;
	}

	[[nodiscard]] static engine::core::ConfigResult<PrecipitationSnowAndLensConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		PrecipitationSnowAndLensConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxPrecipParticles = r.requireUint( "max_precip_particles", 1u, 16777216u );
		c.snowGridDimX = r.requireUint( "snow_grid_dim_x", 4u, 4096u );
		c.snowGridDimY = r.requireUint( "snow_grid_dim_y", 4u, 4096u );
		if ( r.ok() && uint64_t( c.snowGridDimX ) * uint64_t( c.snowGridDimY ) > ( 1ull << 24u ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "snow_grid_dim_y",
					"snow grid cell count exceeds 16M bound" );
		}
		c.snowCellSizeM = r.requireFloat( "snow_cell_size_m", 0.02f, 25.0f );
		c.maxDeformStamps = r.requireUint( "max_deform_stamps", 1u, 65536u );
		c.maxLensDroplets = r.requireUint( "max_lens_droplets", 1u, 65536u );
		c.maxOpticsQueries = r.requireUint( "max_optics_queries", 1u, 1048576u );

		c.precipVolumeHalfExtentM = r.requireFloat( "precip_volume_half_extent_m", 1.0f, 500.0f );
		c.precipCeilingM = r.requireFloat( "precip_ceiling_m", 1.0f, 500.0f );
		c.precipMinRaindropMm = r.requireFloat( "precip_min_raindrop_mm", 0.05f, 4.0f );
		c.precipMaxRaindropMm = r.requireFloat( "precip_max_raindrop_mm", 0.20f, 12.0f );
		if ( r.ok() && c.precipMinRaindropMm >= c.precipMaxRaindropMm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "precip_max_raindrop_mm",
					"precip_max_raindrop_mm must exceed precip_min_raindrop_mm" );
		}
		c.hailDragCoeff = r.requireFloat( "hail_drag_coeff", 0.25f, 1.2f );
		c.hailRestitution = r.requireFloat( "hail_restitution", 0.0f, 0.95f );
		c.shutterTimeSec = r.requireFloat( "shutter_time_sec", 1.0e-4f, 0.25f );
		c.gustFrequencyHz = r.requireFloat( "gust_frequency_hz", 0.01f, 20.0f );
		c.shelterCutoffThreshold = r.requireFloat( "shelter_cutoff_threshold", 0.01f, 0.99f );

		c.freshSnowDensityKgM3 = r.requireFloat( "fresh_snow_density_kg_m3", 30.0f, 450.0f );
		c.compactedSnowDensityKgM3 = r.requireFloat( "compacted_snow_density_kg_m3", 150.0f, 850.0f );
		c.glazeIceDensityKgM3 = r.requireFloat( "glaze_ice_density_kg_m3", 700.0f, 950.0f );
		if ( r.ok() && ( c.freshSnowDensityKgM3 >= c.compactedSnowDensityKgM3 ||
						 c.compactedSnowDensityKgM3 >= c.glazeIceDensityKgM3 ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "compacted_snow_density_kg_m3",
					"snow density must satisfy fresh < compacted < glaze_ice" );
		}
		c.maxSnowDepthM = r.requireFloat( "max_snow_depth_m", 0.1f, 50.0f );
		c.snowDriftWindThresholdMps = r.requireFloat( "snow_drift_wind_threshold_mps", 0.0f, 40.0f );
		c.snowDriftTransportRate = r.requireFloat( "snow_drift_transport_rate", 0.0f, 10.0f );
		c.snowRimDisplaceRatio = r.requireFloat( "snow_rim_displace_ratio", 0.05f, 0.92f );
		c.degreeDayMeltMmPerKDay = r.requireFloat( "degree_day_melt_mm_per_k_day", 0.0f, 500.0f );
		c.glazeAccumScale = r.requireFloat( "glaze_accum_scale", 0.0f, 20.0f );
		c.glazeFullCoverMm = r.requireFloat( "glaze_full_cover_mm", 0.05f, 20.0f );
		c.drySnowFriction = r.requireFloat( "dry_snow_friction", 0.15f, 1.2f );
		c.wetSlushFriction = r.requireFloat( "wet_slush_friction", 0.10f, 1.0f );
		c.blackIceFriction = r.requireFloat( "black_ice_friction", 0.02f, 0.25f );
		c.bareGroundFriction = r.requireFloat( "bare_ground_friction", 0.20f, 1.5f );
		if ( r.ok() && c.blackIceFriction >= c.drySnowFriction ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "black_ice_friction",
					"black_ice_friction must be strictly lower than dry_snow_friction" );
		}

		c.lensBondThreshold = r.requireFloat( "lens_bond_threshold", 0.02f, 5.0f );
		c.lensSlideDragPerS = r.requireFloat( "lens_slide_drag_per_s", 0.05f, 40.0f );
		c.lensEvapRateUlPerS = r.requireFloat( "lens_evap_rate_ul_per_s", 0.0f, 10.0f );
		c.lensFrostRatePerKS = r.requireFloat( "lens_frost_rate_per_k_s", 0.0f, 5.0f );
		c.lensWiperHalfWidthUv = r.requireFloat( "lens_wiper_half_width_uv", 0.005f, 0.5f );
		c.lensSpanMm = r.requireFloat( "lens_span_mm", 5.0f, 200.0f );

		c.opticsPrimaryRainbowIntensity = r.requireFloat( "optics_primary_rainbow_intensity", 0.0f, 10.0f );
		c.opticsSecondaryRainbowIntensity = r.requireFloat( "optics_secondary_rainbow_intensity", 0.0f, 10.0f );
		c.opticsAlexanderBandStrength = r.requireFloat( "optics_alexander_band_strength", 0.0f, 0.9f );
		c.opticsSupernumeraryStrength = r.requireFloat( "optics_supernumerary_strength", 0.0f, 2.0f );
		c.opticsHalo22Intensity = r.requireFloat( "optics_halo_22_intensity", 0.0f, 10.0f );
		c.opticsHalo46Intensity = r.requireFloat( "optics_halo_46_intensity", 0.0f, 10.0f );
		c.opticsParheliaIntensity = r.requireFloat( "optics_parhelia_intensity", 0.0f, 10.0f );
		c.opticsLightPillarIntensity = r.requireFloat( "optics_light_pillar_intensity", 0.0f, 10.0f );
		c.opticsHalo22SigmaDeg = r.requireFloat( "optics_halo_22_sigma_deg", 0.2f, 10.0f );
		c.opticsHalo46SigmaDeg = r.requireFloat( "optics_halo_46_sigma_deg", 0.2f, 15.0f );
		c.opticsParheliaSigmaDeg = r.requireFloat( "optics_parhelia_sigma_deg", 0.2f, 12.0f );
		c.opticsLightPillarWidthDeg = r.requireFloat( "optics_light_pillar_width_deg", 0.25f, 15.0f );
		c.opticsHeroLambdaRNm = r.requireFloat( "optics_hero_lambda_r_nm", 580.0f, 760.0f );
		c.opticsHeroLambdaGNm = r.requireFloat( "optics_hero_lambda_g_nm", 500.0f, 600.0f );
		c.opticsHeroLambdaBNm = r.requireFloat( "optics_hero_lambda_b_nm", 435.0f, 520.0f );
		c.opticsHeroLambdaVNm = r.requireFloat( "optics_hero_lambda_v_nm", 380.0f, 450.0f );
		if ( r.ok() && !( c.opticsHeroLambdaRNm > c.opticsHeroLambdaGNm &&
						  c.opticsHeroLambdaGNm > c.opticsHeroLambdaBNm &&
						  c.opticsHeroLambdaBNm > c.opticsHeroLambdaVNm ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "optics_hero_lambda_v_nm",
					"hero wavelengths must be strictly ordered R > G > B > V" );
		}

		c.enablePrecipitation = r.requireBool( "enable_precipitation" );
		c.enableDeformableSnow = r.requireBool( "enable_deformable_snow" );
		c.enableLensDroplets = r.requireBool( "enable_lens_droplets" );
		c.enableAtmosphericOptics = r.requireBool( "enable_atmospheric_optics" );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PrecipitationSnowAndLensConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PrecipitationSnowAndLensConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PrecipitationSnowAndLensConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PrecipitationSnowAndLensConfig>(
			"World/Weather/Frontier/PrecipitationSnowAndLensOptics" );
	}
};

// ----------------------------------------------------------------------------
// Memory Accounting & Uniform Builders
// ----------------------------------------------------------------------------

struct PrecipitationSnowAndLensMemoryFootprint {
	size_t particleBytes = 0u;
	size_t snowGridBytes = 0u;
	size_t stampBytes = 0u;
	size_t lensDropletBytes = 0u;
	size_t opticsBatchBytes = 0u;
	size_t uniformBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t ueBaselineBytes = kUePrecipSnowOpticsBaselineBytes;
	double savingsRatioVsUe = 0.0;
};

[[nodiscard]] inline PrecipitationSnowAndLensMemoryFootprint
computePrecipitationSnowAndLensMemoryFootprint( const PrecipitationSnowAndLensConfig& cfg ) noexcept {
	PrecipitationSnowAndLensMemoryFootprint m{};
	if ( !cfg.enabled ) {
		return m;
	}
	const size_t snowCells = static_cast<size_t>( cfg.snowGridDimX ) * static_cast<size_t>( cfg.snowGridDimY );
	m.particleBytes = static_cast<size_t>( cfg.maxPrecipParticles ) * sizeof( PrecipParticleGpu );
	// Ping-pong SnowSurfaceCellGpu (2 * 32 B) + shelterMask (4 B) + terrainHeight (4 B) + meltwater runoff (4 B).
	m.snowGridBytes = snowCells * ( 2u * sizeof( SnowSurfaceCellGpu ) + 3u * sizeof( float ) );
	m.stampBytes = static_cast<size_t>( cfg.maxDeformStamps ) * sizeof( SnowDeformStampGpu );
	// Ping-pong LensDropletGpu (2 * 32 B) for race-free deterministic merge.
	m.lensDropletBytes = 2u * static_cast<size_t>( cfg.maxLensDroplets ) * sizeof( LensDropletGpu );
	m.opticsBatchBytes = static_cast<size_t>( cfg.maxOpticsQueries ) *
						 ( sizeof( AtmosphericOpticsQueryGpu ) + sizeof( AtmosphericOpticsSampleGpu ) );
	m.uniformBytes = sizeof( PrecipStepUniforms ) + sizeof( AtmosphericOpticsUniforms ) +
					 sizeof( PrecipPhysicsParamsGpu );
	m.totalGpuBytes = m.particleBytes + m.snowGridBytes + m.stampBytes + m.lensDropletBytes +
					  m.opticsBatchBytes + m.uniformBytes;
	m.savingsRatioVsUe =
		m.totalGpuBytes > 0u
			? ( static_cast<double>( m.ueBaselineBytes ) / static_cast<double>( m.totalGpuBytes ) )
			: 0.0;
	return m;
}

[[nodiscard]] inline PrecipPhysicsParamsGpu
makePrecipPhysicsParams( const PrecipitationSnowAndLensConfig& cfg ) noexcept {
	PrecipPhysicsParamsGpu p{};
	p.minRaindropMm = cfg.precipMinRaindropMm;
	p.maxRaindropMm = cfg.precipMaxRaindropMm;
	p.hailDragCoeff = cfg.hailDragCoeff;
	p.shutterTimeSec = cfg.shutterTimeSec;

	p.gustFreqHz = cfg.gustFrequencyHz;
	p.shelterCutoff01 = cfg.shelterCutoffThreshold;
	p.freshSnowDensityKgM3 = cfg.freshSnowDensityKgM3;
	p.compactedSnowDensityKgM3 = cfg.compactedSnowDensityKgM3;

	p.glazeIceDensityKgM3 = cfg.glazeIceDensityKgM3;
	p.maxSnowDepthM = cfg.maxSnowDepthM;
	p.snowDriftWindThresholdMps = cfg.snowDriftWindThresholdMps;
	p.snowRimDisplaceRatio = cfg.snowRimDisplaceRatio;

	p.glazeAccumScale = cfg.glazeAccumScale;
	p.glazeFullCoverMm = cfg.glazeFullCoverMm;
	p.drySnowFriction = cfg.drySnowFriction;
	p.wetSlushFriction = cfg.wetSlushFriction;

	p.blackIceFriction = cfg.blackIceFriction;
	p.bareGroundFriction = cfg.bareGroundFriction;
	p.lensBondThreshold = cfg.lensBondThreshold;
	p.lensSlideDragPerS = cfg.lensSlideDragPerS;

	p.lensEvapRateUlPerS = cfg.lensEvapRateUlPerS;
	p.lensFrostRatePerKS = cfg.lensFrostRatePerKS;
	p.lensSpanMm = cfg.lensSpanMm;
	p.reserved0 = 0.0f;
	return p;
}

[[nodiscard]] inline PrecipStepUniforms
makeDefaultStepUniforms( const PrecipitationSnowAndLensConfig& cfg ) noexcept {
	PrecipStepUniforms u{};
	u.dtS = 1.0f / 60.0f;
	u.snowGridDimX = cfg.snowGridDimX;
	u.snowGridDimY = cfg.snowGridDimY;
	u.snowCellSizeM = cfg.snowCellSizeM;
	u.snowOriginX = -0.5f * static_cast<float>( cfg.snowGridDimX ) * cfg.snowCellSizeM;
	u.snowOriginY = -0.5f * static_cast<float>( cfg.snowGridDimY ) * cfg.snowCellSizeM;
	u.precipVolumeHalfExtentM = cfg.precipVolumeHalfExtentM;
	u.precipCeilingM = cfg.precipCeilingM;
	u.wiperPhase01 = -1.0f;
	u.wiperHalfWidth01 = cfg.lensWiperHalfWidthUv;
	u.degreeDayMeltMmPerKDay = cfg.degreeDayMeltMmPerKDay;
	u.snowDriftTransportRate = cfg.snowDriftTransportRate;
	u.hailRestitution = cfg.hailRestitution;
	u.flags = cfg.stepFeatureFlags();
	return u;
}

[[nodiscard]] inline AtmosphericOpticsUniforms
makeDefaultOpticsUniforms( const PrecipitationSnowAndLensConfig& cfg ) noexcept {
	AtmosphericOpticsUniforms u{};
	u.primaryRainbowIntensity = cfg.opticsPrimaryRainbowIntensity;
	u.secondaryRainbowIntensity = cfg.opticsSecondaryRainbowIntensity;
	u.alexanderDarkBandStrength = cfg.opticsAlexanderBandStrength;
	u.supernumeraryStrength = cfg.opticsSupernumeraryStrength;
	u.halo22Intensity = cfg.opticsHalo22Intensity;
	u.halo46Intensity = cfg.opticsHalo46Intensity;
	u.parheliaIntensity = cfg.opticsParheliaIntensity;
	u.lightPillarIntensity = cfg.opticsLightPillarIntensity;
	u.halo22SigmaDeg = cfg.opticsHalo22SigmaDeg;
	u.halo46SigmaDeg = cfg.opticsHalo46SigmaDeg;
	u.parheliaSigmaDeg = cfg.opticsParheliaSigmaDeg;
	u.lightPillarWidthDeg = cfg.opticsLightPillarWidthDeg;
	u.lambda0Nm = cfg.opticsHeroLambdaRNm;
	u.lambda1Nm = cfg.opticsHeroLambdaGNm;
	u.lambda2Nm = cfg.opticsHeroLambdaBNm;
	u.lambda3Nm = cfg.opticsHeroLambdaVNm;
	u.weight0 = 1.0f;
	u.weight1 = 1.0f;
	u.weight2 = 1.0f;
	u.weight3 = 1.0f;
	u.opticsFlags = cfg.opticsFeatureFlags();
	return u;
}

// ----------------------------------------------------------------------------
// Host C++20 Reference Engine (Zero-Alloc Steady-State & PhysicalFieldBus)
// ----------------------------------------------------------------------------

class PrecipitationSnowAndLensEngine {
	PrecipitationSnowAndLensConfig cfg_{};
	PrecipPhysicsParamsGpu phys_{};
	bool active_ = false;

	std::vector<PrecipParticleGpu> particles_{};
	uint32_t activeParticleCount_ = 0u;

	std::vector<SnowSurfaceCellGpu> snowCells_[2]{};
	uint32_t activeSnowIdx_ = 0u;
	std::vector<float> shelterMask_{};
	std::vector<float> terrainHeight_{};
	std::vector<float> snowRunoffLitersPerM2_{};

	std::vector<SnowDeformStampGpu> deformStamps_{};

	std::vector<LensDropletGpu> lensDroplets_[2]{};
	uint32_t activeDropletIdx_ = 0u;
	uint32_t activeDropletCount_ = 0u;

	std::vector<AtmosphericOpticsQueryGpu> opticsQueries_{};
	std::vector<AtmosphericOpticsSampleGpu> opticsOutputs_{};

	uint32_t lastStepHailImpacts_ = 0u;
	uint32_t lastStepRainDeposits_ = 0u;
	double lastStepHailImpulseTotalNs_ = 0.0;

public:
	PrecipitationSnowAndLensEngine() noexcept = default;
	explicit PrecipitationSnowAndLensEngine( const PrecipitationSnowAndLensConfig& cfg ) { initialize( cfg ); }
	PrecipitationSnowAndLensEngine( const PrecipitationSnowAndLensEngine& ) = delete;
	PrecipitationSnowAndLensEngine& operator=( const PrecipitationSnowAndLensEngine& ) = delete;

	void initialize( const PrecipitationSnowAndLensConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		phys_ = makePrecipPhysicsParams( cfg );
		if ( !cfg.enabled ) {
			return;
		}
		const size_t nSnow = static_cast<size_t>( cfg.snowGridDimX ) * static_cast<size_t>( cfg.snowGridDimY );

		particles_.resize( cfg.maxPrecipParticles );
		activeParticleCount_ = 0u;

		snowCells_[0].resize( nSnow );
		snowCells_[1].resize( nSnow );
		shelterMask_.assign( nSnow, 1.0f );
		terrainHeight_.assign( nSnow, 0.0f );
		snowRunoffLitersPerM2_.assign( nSnow, 0.0f );
		for ( size_t i = 0u; i < nSnow; ++i ) {
			const float seed = psl_detail::pHash01( static_cast<uint32_t>( i ) * 37u + 11u );
			snowCells_[0][i] = makeEmptySnowSurfaceCell( cfg.bareGroundFriction, seed );
			snowCells_[1][i] = snowCells_[0][i];
		}
		activeSnowIdx_ = 0u;

		deformStamps_.reserve( cfg.maxDeformStamps );
		deformStamps_.clear();

		lensDroplets_[0].resize( cfg.maxLensDroplets );
		lensDroplets_[1].resize( cfg.maxLensDroplets );
		activeDropletIdx_ = 0u;
		activeDropletCount_ = 0u;

		opticsQueries_.reserve( cfg.maxOpticsQueries );
		opticsOutputs_.reserve( cfg.maxOpticsQueries );
		opticsQueries_.clear();
		opticsOutputs_.clear();

		lastStepHailImpacts_ = 0u;
		lastStepRainDeposits_ = 0u;
		lastStepHailImpulseTotalNs_ = 0.0;
		active_ = true;
	}

	void shutdown() noexcept {
		active_ = false;
		activeParticleCount_ = 0u;
		activeSnowIdx_ = 0u;
		activeDropletIdx_ = 0u;
		activeDropletCount_ = 0u;
		lastStepHailImpacts_ = 0u;
		lastStepRainDeposits_ = 0u;
		lastStepHailImpulseTotalNs_ = 0.0;

		std::vector<PrecipParticleGpu>().swap( particles_ );
		std::vector<SnowSurfaceCellGpu>().swap( snowCells_[0] );
		std::vector<SnowSurfaceCellGpu>().swap( snowCells_[1] );
		std::vector<float>().swap( shelterMask_ );
		std::vector<float>().swap( terrainHeight_ );
		std::vector<float>().swap( snowRunoffLitersPerM2_ );
		std::vector<SnowDeformStampGpu>().swap( deformStamps_ );
		std::vector<LensDropletGpu>().swap( lensDroplets_[0] );
		std::vector<LensDropletGpu>().swap( lensDroplets_[1] );
		std::vector<AtmosphericOpticsQueryGpu>().swap( opticsQueries_ );
		std::vector<AtmosphericOpticsSampleGpu>().swap( opticsOutputs_ );
	}

	[[nodiscard]] bool isActive() const noexcept { return active_; }
	[[nodiscard]] const PrecipitationSnowAndLensConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const PrecipPhysicsParamsGpu& physicsParams() const noexcept { return phys_; }

	[[nodiscard]] size_t allocatedCpuBytes() const noexcept {
		return particles_.capacity() * sizeof( PrecipParticleGpu ) +
			   ( snowCells_[0].capacity() + snowCells_[1].capacity() ) * sizeof( SnowSurfaceCellGpu ) +
			   ( shelterMask_.capacity() + terrainHeight_.capacity() + snowRunoffLitersPerM2_.capacity() ) *
				   sizeof( float ) +
			   deformStamps_.capacity() * sizeof( SnowDeformStampGpu ) +
			   ( lensDroplets_[0].capacity() + lensDroplets_[1].capacity() ) * sizeof( LensDropletGpu ) +
			   opticsQueries_.capacity() * sizeof( AtmosphericOpticsQueryGpu ) +
			   opticsOutputs_.capacity() * sizeof( AtmosphericOpticsSampleGpu );
	}

	// ---- Precipitation particles ----

	void seedPrecipitationParticles( uint32_t count, uint32_t seedSalt,
									 const PrecipStepUniforms& step ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeParticleCount_ = std::min( count, cfg_.maxPrecipParticles );
		for ( uint32_t i = 0u; i < activeParticleCount_; ++i ) {
			particles_[i] = spawnPrecipParticle( i, seedSalt, step, phys_ );
		}
	}

	void setActiveParticleCount( uint32_t count ) noexcept {
		if ( !active_ ) {
			return;
		}
		activeParticleCount_ = std::min( count, cfg_.maxPrecipParticles );
	}

	void setParticle( uint32_t index, const PrecipParticleGpu& p ) noexcept {
		if ( !active_ || index >= cfg_.maxPrecipParticles ) {
			return;
		}
		particles_[index] = p;
		if ( index + 1u > activeParticleCount_ ) {
			activeParticleCount_ = index + 1u;
		}
	}

	[[nodiscard]] uint32_t activeParticleCount() const noexcept { return activeParticleCount_; }
	[[nodiscard]] std::span<const PrecipParticleGpu> particles() const noexcept {
		return std::span<const PrecipParticleGpu>( particles_.data(), activeParticleCount_ );
	}
	[[nodiscard]] std::span<PrecipParticleGpu> mutableParticles() noexcept {
		return std::span<PrecipParticleGpu>( particles_.data(), activeParticleCount_ );
	}

	// ---- Snow surface grid, shelter mask & deform stamps ----

	[[nodiscard]] size_t snowCellCount() const noexcept { return snowCells_[activeSnowIdx_].size(); }
	[[nodiscard]] size_t snowCellIndex( uint32_t x, uint32_t y ) const noexcept {
		return static_cast<size_t>( y ) * static_cast<size_t>( cfg_.snowGridDimX ) + static_cast<size_t>( x );
	}

	void fillSnowShelter( float exposure01 ) noexcept {
		if ( !active_ ) {
			return;
		}
		const float e = std::clamp( exposure01, 0.0f, 1.0f );
		std::fill( shelterMask_.begin(), shelterMask_.end(), e );
	}

	void setSnowShelterCell( uint32_t x, uint32_t y, float exposure01 ) noexcept {
		if ( !active_ || x >= cfg_.snowGridDimX || y >= cfg_.snowGridDimY ) {
			return;
		}
		shelterMask_[snowCellIndex( x, y )] = std::clamp( exposure01, 0.0f, 1.0f );
	}

	void fillSnowTerrainHeight( float heightM ) noexcept {
		if ( !active_ ) {
			return;
		}
		std::fill( terrainHeight_.begin(), terrainHeight_.end(), heightM );
	}

	void setSnowTerrainHeightCell( uint32_t x, uint32_t y, float heightM ) noexcept {
		if ( !active_ || x >= cfg_.snowGridDimX || y >= cfg_.snowGridDimY ) {
			return;
		}
		terrainHeight_[snowCellIndex( x, y )] = heightM;
	}

	void fillSnowDepth( float depthM, float densityKgM3, float glazeIceMm = 0.0f ) noexcept {
		if ( !active_ ) {
			return;
		}
		const float h = std::clamp( depthM, 0.0f, cfg_.maxSnowDepthM );
		const float rho = std::clamp( densityKgM3, 50.0f, cfg_.glazeIceDensityKgM3 );
		const float g = std::max( glazeIceMm, 0.0f );
		auto& cur = snowCells_[activeSnowIdx_];
		for ( size_t i = 0u; i < cur.size(); ++i ) {
			cur[i].snowDepthM = h;
			cur[i].compactedDepthM = 0.0f;
			cur[i].snowDensityKgM3 = rho;
			cur[i].glazeIceMm = g;
			cur[i].displacedRimHeightM = 0.0f;
			cur[i].meltwaterFrac01 = 0.0f;
			cur[i].footingFriction = computeSnowGlazeFootingFriction( cur[i], phys_ );
		}
		std::fill( snowRunoffLitersPerM2_.begin(), snowRunoffLitersPerM2_.end(), 0.0f );
	}

	void setSnowCell( uint32_t x, uint32_t y, const SnowSurfaceCellGpu& c ) noexcept {
		if ( !active_ || x >= cfg_.snowGridDimX || y >= cfg_.snowGridDimY ) {
			return;
		}
		snowCells_[activeSnowIdx_][snowCellIndex( x, y )] = c;
	}

	[[nodiscard]] const SnowSurfaceCellGpu& snowCell( uint32_t x, uint32_t y ) const noexcept {
		return snowCells_[activeSnowIdx_][snowCellIndex( x, y )];
	}

	[[nodiscard]] std::span<const SnowSurfaceCellGpu> snowCells() const noexcept {
		return snowCells_[activeSnowIdx_];
	}
	[[nodiscard]] std::span<SnowSurfaceCellGpu> mutableSnowCells() noexcept {
		return snowCells_[activeSnowIdx_];
	}
	[[nodiscard]] std::span<const float> shelterMask() const noexcept { return shelterMask_; }
	[[nodiscard]] std::span<const float> terrainHeight() const noexcept { return terrainHeight_; }
	[[nodiscard]] std::span<const float> snowRunoffLitersPerM2() const noexcept {
		return snowRunoffLitersPerM2_;
	}
	[[nodiscard]] std::span<float> mutableSnowRunoffLitersPerM2() noexcept { return snowRunoffLitersPerM2_; }

	[[nodiscard]] bool enqueueDeformStamp( const SnowDeformStampGpu& stamp ) noexcept {
		if ( !active_ || deformStamps_.size() >= cfg_.maxDeformStamps ) {
			return false;
		}
		deformStamps_.push_back( stamp );
		return true;
	}

	void clearDeformStamps() noexcept { deformStamps_.clear(); }
	[[nodiscard]] std::span<const SnowDeformStampGpu> deformStamps() const noexcept { return deformStamps_; }

	// ---- Camera-lens droplets ----

	[[nodiscard]] bool addLensDroplet( const LensDropletGpu& droplet ) noexcept {
		if ( !active_ ) {
			return false;
		}
		auto& cur = lensDroplets_[activeDropletIdx_];
		if ( activeDropletCount_ < cfg_.maxLensDroplets ) {
			cur[activeDropletCount_] = droplet;
			++activeDropletCount_;
			return true;
		}
		// Reclaim dead (wiped / merged / evaporated / off-lens) slots when pool reached capacity.
		for ( uint32_t i = 0u; i < activeDropletCount_; ++i ) {
			if ( cur[i].volumeUl <= 1.0e-6f || cur[i].radiusMm <= 1.0e-4f ) {
				cur[i] = droplet;
				return true;
			}
		}
		return false;
	}

	void clearLensDroplets() noexcept { activeDropletCount_ = 0u; }
	[[nodiscard]] uint32_t activeLensDropletCount() const noexcept { return activeDropletCount_; }
	[[nodiscard]] std::span<const LensDropletGpu> lensDroplets() const noexcept {
		return std::span<const LensDropletGpu>( lensDroplets_[activeDropletIdx_].data(), activeDropletCount_ );
	}
	[[nodiscard]] std::span<LensDropletGpu> mutableLensDroplets() noexcept {
		return std::span<LensDropletGpu>( lensDroplets_[activeDropletIdx_].data(), activeDropletCount_ );
	}

	// ---- Atmospheric optics batch queries ----

	void setOpticsQueries( std::span<const AtmosphericOpticsQueryGpu> queries ) noexcept {
		if ( !active_ ) {
			return;
		}
		const size_t n = std::min<size_t>( queries.size(), cfg_.maxOpticsQueries );
		opticsQueries_.resize( n );
		opticsOutputs_.resize( n );
		if ( n > 0u ) {
			std::memcpy( opticsQueries_.data(), queries.data(), n * sizeof( AtmosphericOpticsQueryGpu ) );
		}
	}

	[[nodiscard]] std::span<const AtmosphericOpticsQueryGpu> opticsQueries() const noexcept {
		return opticsQueries_;
	}
	[[nodiscard]] std::span<const AtmosphericOpticsSampleGpu> opticsOutputs() const noexcept {
		return opticsOutputs_;
	}
	[[nodiscard]] std::span<AtmosphericOpticsSampleGpu> mutableOpticsOutputs() noexcept {
		return opticsOutputs_;
	}

	// ---- Zero-Allocation CPU Reference Simulation Passes (Exact GPU Parity) ----

	void stepPrecipitationCpu( PrecipStepUniforms step,
							   engine::core::fields::PhysicalFieldBus* bus = nullptr ) noexcept {
		lastStepHailImpacts_ = 0u;
		lastStepRainDeposits_ = 0u;
		lastStepHailImpulseTotalNs_ = 0.0;
		if ( !active_ || !cfg_.enablePrecipitation || activeParticleCount_ == 0u || step.dtS <= 0.0f ) {
			return;
		}
		step.particleCount = activeParticleCount_;
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;

		for ( uint32_t i = 0u; i < activeParticleCount_; ++i ) {
			PrecipParticleGpu& p = particles_[i];
			const float shelter = sampleSnowGridScalar( p.posX, p.posY, shelterMask_.data(), cfg_.snowGridDimX,
														cfg_.snowGridDimY, step.snowOriginX, step.snowOriginY,
														step.snowCellSizeM, 1.0f );
			const float groundZ = sampleSnowGridScalar( p.posX, p.posY, terrainHeight_.data(), cfg_.snowGridDimX,
														cfg_.snowGridDimY, step.snowOriginX, step.snowOriginY,
														step.snowCellSizeM, step.groundHeightZ );
			PrecipImpactTelemetry impact{};
			advectPrecipParticleWithTelemetry( p, i, shelter, groundZ, step, phys_, impact );

			if ( impact.hailImpulseNs > 0.0f ) {
				++lastStepHailImpacts_;
				lastStepHailImpulseTotalNs_ += static_cast<double>( impact.hailImpulseNs );
				if ( bus != nullptr && bus->velocityPressure().isEnabled() ) {
					const float rM = std::max( 0.5f * impact.hitDiameterMm * 1.0e-3f, 1.0e-3f );
					const float contactAreaM2 = kPslPi * rM * rM;
					const float contactTimeS = 2.0e-3f;
					engine::core::fields::PressureImpulseEventGpu ev{};
					ev.worldX = impact.hitPosX;
					ev.worldY = impact.hitPosY;
					ev.worldZ = impact.hitPosZ;
					ev.overpressurePa = impact.hailImpulseNs / ( contactAreaM2 * contactTimeS );
					ev.impulseDirX = 0.0f;
					ev.impulseDirY = 0.0f;
					ev.impulseDirZ = -1.0f;
					ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
						engine::core::fields::kPressureSourceCustom, engine::core::fields::kPressureFlagNone );
					(void)bus->velocityPressure().pushPressureImpulse( ev );
				}
			}
			if ( impact.rainDepositMl > 0.0f ) {
				++lastStepRainDeposits_;
				if ( bus != nullptr && bus->surfaceLiquid().isEnabled() ) {
					engine::core::fields::SurfaceDepositEventGpu ev{};
					ev.worldX = impact.hitPosX;
					ev.worldY = impact.hitPosY;
					ev.worldZ = impact.hitPosZ;
					ev.volumeMl = impact.rainDepositMl;
					ev.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
						engine::core::fields::kLiquidSpeciesFreshWater,
						engine::core::fields::kDepositSourceRain, engine::core::fields::kDepositFlagNone );
					ev.impactSpeedMps = impact.hitSpeedMps;
					ev.tempC = step.temperatureK - kPslZeroCelsiusK;
					ev.soluteConcentration01 = 0.0f;
					(void)bus->surfaceLiquid().pushSurfaceDeposit( ev );
				}
			}
		}
	}

	void stepSnowAccumulateDriftMeltCpu( PrecipStepUniforms step ) noexcept {
		if ( !active_ || !cfg_.enableDeformableSnow || step.dtS <= 0.0f ) {
			return;
		}
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;

		const auto& src = snowCells_[activeSnowIdx_];
		auto& dst = snowCells_[1u - activeSnowIdx_];
		for ( uint32_t y = 0u; y < cfg_.snowGridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.snowGridDimX; ++x ) {
				float dRunoff = 0.0f;
				const size_t idx = snowCellIndex( x, y );
				dst[idx] = stepSnowCellAccumulateDriftMelt( x, y, src.data(), shelterMask_.data(),
															terrainHeight_.data(), snowRunoffLitersPerM2_[idx],
															step, phys_, dRunoff );
				if ( dRunoff != 0.0f ) {
					snowRunoffLitersPerM2_[idx] = std::max( 0.0f, snowRunoffLitersPerM2_[idx] + dRunoff );
				}
			}
		}
		activeSnowIdx_ = 1u - activeSnowIdx_;
	}

	void stepSnowApplyDeformStampsCpu( PrecipStepUniforms step ) noexcept {
		if ( !active_ || !cfg_.enableDeformableSnow || deformStamps_.empty() ) {
			return;
		}
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;
		step.stampCount = 1u;

		// Ping-pong per stamp so overlapping stamps never read stale pre-excavation cellsIn!
		for ( size_t si = 0u; si < deformStamps_.size(); ++si ) {
			const auto& src = snowCells_[activeSnowIdx_];
			auto& dst = snowCells_[1u - activeSnowIdx_];
			const SnowDeformStampGpu& st = deformStamps_[si];
			for ( uint32_t y = 0u; y < cfg_.snowGridDimY; ++y ) {
				for ( uint32_t x = 0u; x < cfg_.snowGridDimX; ++x ) {
					float dRunoff = 0.0f;
					const size_t idx = snowCellIndex( x, y );
					dst[idx] = applySingleSnowDeformStampToCell( x, y, src.data(), st, step, phys_, dRunoff );
					if ( dRunoff > 0.0f ) {
						snowRunoffLitersPerM2_[idx] += dRunoff;
					}
				}
			}
			activeSnowIdx_ = 1u - activeSnowIdx_;
		}
	}

	void stepLensDropletsCpu( PrecipStepUniforms step ) noexcept {
		if ( !active_ || !cfg_.enableLensDroplets || activeDropletCount_ == 0u || step.dtS <= 0.0f ) {
			return;
		}
		step.lensDropletCount = activeDropletCount_;
		const auto& src = lensDroplets_[activeDropletIdx_];
		auto& dst = lensDroplets_[1u - activeDropletIdx_];
		for ( uint32_t i = 0u; i < activeDropletCount_; ++i ) {
			dst[i] = advectAndMergeLensDroplet( i, src.data(), step, phys_ );
		}
		activeDropletIdx_ = 1u - activeDropletIdx_;
	}

	void evalAtmosphericOpticsBatchCpu( AtmosphericOpticsUniforms uniforms ) noexcept {
		if ( !active_ || !cfg_.enableAtmosphericOptics || opticsQueries_.empty() ) {
			return;
		}
		uniforms.sampleCount = static_cast<uint32_t>( opticsQueries_.size() );
		for ( size_t i = 0u; i < opticsQueries_.size(); ++i ) {
			const AtmosphericOpticsQueryGpu& q = opticsQueries_[i];
			opticsOutputs_[i] = evalAtmosphericOptics( PslF3{ q.viewDirX, q.viewDirY, q.viewDirZ },
													   q.skyTransmittance01, uniforms );
		}
	}

	void stepAllCpu( PrecipStepUniforms step,
					 engine::core::fields::PhysicalFieldBus* bus = nullptr ) noexcept {
		if ( !active_ || step.dtS <= 0.0f || !std::isfinite( step.dtS ) ) {
			return;
		}
		stepPrecipitationCpu( step, bus );
		stepSnowAccumulateDriftMeltCpu( step );
		if ( !deformStamps_.empty() ) {
			stepSnowApplyDeformStampsCpu( step );
		}
		stepLensDropletsCpu( step );
	}

	// Drains accumulated snow/glaze meltwater runoff into PhysicalFieldBus (ready for SurfaceLiquidField).
	// Returns total exported liquid water volume in litres (1 L == 1 kg water).
	[[nodiscard]] double exportMeltwaterToBus( engine::core::fields::PhysicalFieldBus& bus,
											   const PrecipStepUniforms& step ) noexcept {
		if ( !active_ || !bus.surfaceLiquid().isEnabled() ) {
			return 0.0;
		}
		const float cellSz = std::max( cfg_.snowCellSizeM, 1.0e-4f );
		const float cellAreaM2 = cellSz * cellSz;
		double exportedLiters = 0.0;
		for ( uint32_t y = 0u; y < cfg_.snowGridDimY; ++y ) {
			for ( uint32_t x = 0u; x < cfg_.snowGridDimX; ++x ) {
				const size_t idx = snowCellIndex( x, y );
				const float runoffLPerM2 = snowRunoffLitersPerM2_[idx];
				if ( runoffLPerM2 <= 1.0e-7f ) {
					continue;
				}
				const float volumeLiters = runoffLPerM2 * cellAreaM2;
				engine::core::fields::SurfaceDepositEventGpu ev{};
				ev.worldX = step.snowOriginX + ( static_cast<float>( x ) + 0.5f ) * cellSz;
				ev.worldY = step.snowOriginY + ( static_cast<float>( y ) + 0.5f ) * cellSz;
				ev.worldZ = terrainHeight_[idx];
				ev.volumeMl = volumeLiters * 1000.0f;
				ev.speciesAndFlags = engine::core::fields::packSurfaceDepositMeta(
					engine::core::fields::kLiquidSpeciesFreshWater, engine::core::fields::kDepositSourceRain,
					engine::core::fields::kDepositFlagNone );
				ev.impactSpeedMps = 0.05f;
				ev.tempC = std::max( 0.0f, step.temperatureK - kPslZeroCelsiusK );
				ev.soluteConcentration01 = 0.0f;
				if ( bus.surfaceLiquid().pushSurfaceDeposit( ev ) ) {
					exportedLiters += static_cast<double>( volumeLiters );
					snowRunoffLitersPerM2_[idx] = 0.0f;
				}
			}
		}
		return exportedLiters;
	}

	// ---- Zero-Allocation Conservation & Telemetry Queries ----

	[[nodiscard]] uint32_t lastStepHailImpacts() const noexcept { return lastStepHailImpacts_; }
	[[nodiscard]] uint32_t lastStepRainDeposits() const noexcept { return lastStepRainDeposits_; }
	[[nodiscard]] double lastStepHailImpulseTotalNs() const noexcept { return lastStepHailImpulseTotalNs_; }

	[[nodiscard]] double totalSnowMassKg() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const double cellArea = static_cast<double>( cfg_.snowCellSizeM ) * static_cast<double>( cfg_.snowCellSizeM );
		double sum = 0.0;
		for ( const SnowSurfaceCellGpu& c : snowCells_[activeSnowIdx_] ) {
			sum += static_cast<double>( c.snowDepthM ) * static_cast<double>( c.snowDensityKgM3 ) * cellArea;
		}
		return sum;
	}

	[[nodiscard]] double totalGlazeMassKg() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const double cellArea = static_cast<double>( cfg_.snowCellSizeM ) * static_cast<double>( cfg_.snowCellSizeM );
		const double iceKgPerMmM2 = static_cast<double>( cfg_.glazeIceDensityKgM3 ) * 1.0e-3;
		double sum = 0.0;
		for ( const SnowSurfaceCellGpu& c : snowCells_[activeSnowIdx_] ) {
			sum += static_cast<double>( c.glazeIceMm ) * iceKgPerMmM2 * cellArea;
		}
		return sum;
	}

	[[nodiscard]] double totalMeltwaterRunoffKg() const noexcept {
		if ( !active_ ) {
			return 0.0;
		}
		const double cellArea = static_cast<double>( cfg_.snowCellSizeM ) * static_cast<double>( cfg_.snowCellSizeM );
		double sum = 0.0;
		for ( float lPerM2 : snowRunoffLitersPerM2_ ) {
			sum += static_cast<double>( lPerM2 ) * cellArea;
		}
		return sum;
	}

	[[nodiscard]] double totalSnowGlazeAndRunoffMassKg() const noexcept {
		return totalSnowMassKg() + totalGlazeMassKg() + totalMeltwaterRunoffKg();
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		if ( !active_ ) {
			return false;
		}
		for ( uint32_t i = 0u; i < activeParticleCount_; ++i ) {
			const PrecipParticleGpu& p = particles_[i];
			if ( !std::isfinite( p.posX ) || !std::isfinite( p.posY ) || !std::isfinite( p.posZ ) ||
				 !std::isfinite( p.diameterMm ) || !std::isfinite( p.velX ) || !std::isfinite( p.velY ) ||
				 !std::isfinite( p.velZ ) || !std::isfinite( p.massKg ) ||
				 !std::isfinite( p.flutterPhaseRad ) || !std::isfinite( p.streakLengthM ) ||
				 !std::isfinite( p.ageLifeSec ) ) {
				return true;
			}
		}
		for ( const SnowSurfaceCellGpu& c : snowCells_[activeSnowIdx_] ) {
			if ( !std::isfinite( c.snowDepthM ) || !std::isfinite( c.compactedDepthM ) ||
				 !std::isfinite( c.snowDensityKgM3 ) || !std::isfinite( c.glazeIceMm ) ||
				 !std::isfinite( c.displacedRimHeightM ) || !std::isfinite( c.meltwaterFrac01 ) ||
				 !std::isfinite( c.footingFriction ) || !std::isfinite( c.sparkleSeed ) ||
				 c.snowDepthM < 0.0f || c.glazeIceMm < 0.0f ) {
				return true;
			}
		}
		for ( float r : snowRunoffLitersPerM2_ ) {
			if ( !std::isfinite( r ) || r < 0.0f ) {
				return true;
			}
		}
		for ( uint32_t i = 0u; i < activeDropletCount_; ++i ) {
			const LensDropletGpu& d = lensDroplets_[activeDropletIdx_][i];
			const PslF2 v = lensDropletVelocityUv( d );
			if ( !std::isfinite( d.uvX ) || !std::isfinite( d.uvY ) || !std::isfinite( d.radiusMm ) ||
				 !std::isfinite( d.volumeUl ) || !std::isfinite( d.frostFrac01 ) ||
				 !std::isfinite( d.ageSec ) || !std::isfinite( v.x ) || !std::isfinite( v.y ) ) {
				return true;
			}
		}
		for ( const AtmosphericOpticsSampleGpu& o : opticsOutputs_ ) {
			if ( !std::isfinite( o.rainbowR ) || !std::isfinite( o.rainbowG ) || !std::isfinite( o.rainbowB ) ||
				 !std::isfinite( o.alexanderBandFactor ) || !std::isfinite( o.iceOpticsR ) ||
				 !std::isfinite( o.iceOpticsG ) || !std::isfinite( o.iceOpticsB ) ||
				 !std::isfinite( o.supernumeraryMod01 ) ) {
				return true;
			}
		}
		return false;
	}
};

// ----------------------------------------------------------------------------
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
// ----------------------------------------------------------------------------
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string
loadMergedPrecipitationSnowAndLensMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "PrecipitationSnowAndLensOptics: unable to open Metal source " +
									  p.string() );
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
	merged += readClean( orraRoot / "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.metal" );
	return merged;
}

[[nodiscard]] inline id<MTLLibrary>
compilePrecipitationSnowAndLensMetalLibrary( id<MTLDevice> dev, const std::filesystem::path& orraRoot ) {
	if ( dev == nil ) {
		throw std::invalid_argument( "compilePrecipitationSnowAndLensMetalLibrary: nil Metal device" );
	}
	const std::string src = loadMergedPrecipitationSnowAndLensMetalSource( orraRoot );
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
											 : "compilePrecipitationSnowAndLensMetalLibrary: Metal compile failed" );
	}
	return lib;
}

class PrecipitationSnowAndLensGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pPrecipAdvect_ = nil;
	id<MTLComputePipelineState> pSnowAccumMelt_ = nil;
	id<MTLComputePipelineState> pSnowDeform_ = nil;
	id<MTLComputePipelineState> pLensAdvect_ = nil;
	id<MTLComputePipelineState> pOpticsBatch_ = nil;

	id<MTLBuffer> bufParticles_ = nil;
	id<MTLBuffer> bufSnowCells_[2] = { nil, nil };
	id<MTLBuffer> bufShelterMask_ = nil;
	id<MTLBuffer> bufTerrainHeight_ = nil;
	id<MTLBuffer> bufSnowRunoff_ = nil;
	id<MTLBuffer> bufDeformStamps_ = nil;
	id<MTLBuffer> bufLensDroplets_[2] = { nil, nil };
	id<MTLBuffer> bufOpticsQueries_ = nil;
	id<MTLBuffer> bufOpticsOutputs_ = nil;

	PrecipitationSnowAndLensConfig cfg_{};
	PrecipPhysicsParamsGpu phys_{};
	uint32_t activeSnowIdx_ = 0u;
	uint32_t activeDropletIdx_ = 0u;
	uint32_t uploadedParticleCount_ = 0u;
	uint32_t uploadedStampCount_ = 0u;
	uint32_t uploadedDropletCount_ = 0u;
	uint32_t uploadedOpticsCount_ = 0u;
	bool initialized_ = false;

	static id<MTLComputePipelineState> makePipe( id<MTLDevice> dev, id<MTLLibrary> lib, const char* name ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
		if ( fn == nil ) {
			throw std::runtime_error(
				std::string( "PrecipitationSnowAndLensGpuEngine: missing Metal kernel " ) + name );
		}
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : name );
		}
		return pso;
	}

	static MTLSize makeThreadgroup1D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger maxT = ( pso != nil ) ? pso.maxTotalThreadsPerThreadgroup : 64u;
		return MTLSizeMake( std::min<NSUInteger>( 128u, maxT ), 1u, 1u );
	}

	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const NSUInteger side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

public:
	PrecipitationSnowAndLensGpuEngine() noexcept = default;
	PrecipitationSnowAndLensGpuEngine( const PrecipitationSnowAndLensGpuEngine& ) = delete;
	PrecipitationSnowAndLensGpuEngine& operator=( const PrecipitationSnowAndLensGpuEngine& ) = delete;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const PrecipitationSnowAndLensConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		phys_ = makePrecipPhysicsParams( cfg );
		if ( !cfg.enabled ) {
			return;
		}
		if ( dev == nil || q == nil || lib == nil ) {
			throw std::invalid_argument(
				"PrecipitationSnowAndLensGpuEngine::init: nil Metal device/queue/library" );
		}

		gpu_ = dev;
		queue_ = q;
		pPrecipAdvect_ = makePipe( dev, lib, "precipAdvectParticles" );
		pSnowAccumMelt_ = makePipe( dev, lib, "snowAccumulateDriftMelt" );
		pSnowDeform_ = makePipe( dev, lib, "snowApplyDeformStamps" );
		pLensAdvect_ = makePipe( dev, lib, "lensAdvectDroplets" );
		pOpticsBatch_ = makePipe( dev, lib, "opticsEvalAtmosphereBatch" );

		const size_t nSnow = static_cast<size_t>( cfg.snowGridDimX ) * static_cast<size_t>( cfg.snowGridDimY );
		const MTLResourceOptions shrd = MTLResourceStorageModeShared;

		bufParticles_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxPrecipParticles ) *
													 sizeof( PrecipParticleGpu )
										 options:shrd];
		bufSnowCells_[0] = [dev newBufferWithLength:nSnow * sizeof( SnowSurfaceCellGpu ) options:shrd];
		bufSnowCells_[1] = [dev newBufferWithLength:nSnow * sizeof( SnowSurfaceCellGpu ) options:shrd];
		bufShelterMask_ = [dev newBufferWithLength:nSnow * sizeof( float ) options:shrd];
		bufTerrainHeight_ = [dev newBufferWithLength:nSnow * sizeof( float ) options:shrd];
		bufSnowRunoff_ = [dev newBufferWithLength:nSnow * sizeof( float ) options:shrd];
		bufDeformStamps_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxDeformStamps ) *
														sizeof( SnowDeformStampGpu )
											options:shrd];
		bufLensDroplets_[0] = [dev newBufferWithLength:static_cast<size_t>( cfg.maxLensDroplets ) *
														   sizeof( LensDropletGpu )
											   options:shrd];
		bufLensDroplets_[1] = [dev newBufferWithLength:static_cast<size_t>( cfg.maxLensDroplets ) *
														   sizeof( LensDropletGpu )
											   options:shrd];
		bufOpticsQueries_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxOpticsQueries ) *
														 sizeof( AtmosphericOpticsQueryGpu )
											 options:shrd];
		bufOpticsOutputs_ = [dev newBufferWithLength:static_cast<size_t>( cfg.maxOpticsQueries ) *
														 sizeof( AtmosphericOpticsSampleGpu )
											 options:shrd];

		if ( bufParticles_ == nil || bufSnowCells_[0] == nil || bufSnowCells_[1] == nil ||
			 bufShelterMask_ == nil || bufTerrainHeight_ == nil || bufSnowRunoff_ == nil ||
			 bufDeformStamps_ == nil || bufLensDroplets_[0] == nil || bufLensDroplets_[1] == nil ||
			 bufOpticsQueries_ == nil || bufOpticsOutputs_ == nil ) {
			shutdown();
			throw std::runtime_error(
				"PrecipitationSnowAndLensGpuEngine::init: MTLBuffer allocation failed" );
		}

		bufParticles_.label = @"OrraMetal.Weather.PrecipParticles";
		bufSnowCells_[0].label = @"OrraMetal.Weather.SnowCellsA";
		bufSnowCells_[1].label = @"OrraMetal.Weather.SnowCellsB";
		bufShelterMask_.label = @"OrraMetal.Weather.SnowShelterMask";
		bufTerrainHeight_.label = @"OrraMetal.Weather.SnowTerrainHeight";
		bufSnowRunoff_.label = @"OrraMetal.Weather.SnowMeltRunoff";
		bufDeformStamps_.label = @"OrraMetal.Weather.SnowDeformStamps";
		bufLensDroplets_[0].label = @"OrraMetal.Weather.LensDropletsA";
		bufLensDroplets_[1].label = @"OrraMetal.Weather.LensDropletsB";
		bufOpticsQueries_.label = @"OrraMetal.Weather.OpticsQueries";
		bufOpticsOutputs_.label = @"OrraMetal.Weather.OpticsOutputs";

		activeSnowIdx_ = 0u;
		activeDropletIdx_ = 0u;
		initialized_ = true;
	}

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pPrecipAdvect_ = nil;
		pSnowAccumMelt_ = nil;
		pSnowDeform_ = nil;
		pLensAdvect_ = nil;
		pOpticsBatch_ = nil;
		bufParticles_ = nil;
		bufSnowCells_[0] = nil;
		bufSnowCells_[1] = nil;
		bufShelterMask_ = nil;
		bufTerrainHeight_ = nil;
		bufSnowRunoff_ = nil;
		bufDeformStamps_ = nil;
		bufLensDroplets_[0] = nil;
		bufLensDroplets_[1] = nil;
		bufOpticsQueries_ = nil;
		bufOpticsOutputs_ = nil;
		activeSnowIdx_ = 0u;
		activeDropletIdx_ = 0u;
		uploadedParticleCount_ = 0u;
		uploadedStampCount_ = 0u;
		uploadedDropletCount_ = 0u;
		uploadedOpticsCount_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }

	[[nodiscard]] size_t residentGpuBytes() const noexcept {
		if ( !initialized_ ) {
			return 0u;
		}
		return static_cast<size_t>( bufParticles_.length + bufSnowCells_[0].length + bufSnowCells_[1].length +
									bufShelterMask_.length + bufTerrainHeight_.length + bufSnowRunoff_.length +
									bufDeformStamps_.length + bufLensDroplets_[0].length +
									bufLensDroplets_[1].length + bufOpticsQueries_.length +
									bufOpticsOutputs_.length );
	}

	void uploadFromEngine( const PrecipitationSnowAndLensEngine& eng ) {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		if ( eng.config().snowGridDimX != cfg_.snowGridDimX || eng.config().snowGridDimY != cfg_.snowGridDimY ) {
			throw std::invalid_argument(
				"PrecipitationSnowAndLensGpuEngine::uploadFromEngine: snow grid dimension mismatch" );
		}
		phys_ = eng.physicsParams();
		activeSnowIdx_ = 0u;
		activeDropletIdx_ = 0u;

		const auto parts = eng.particles();
		uploadedParticleCount_ = std::min<uint32_t>( static_cast<uint32_t>( parts.size() ), cfg_.maxPrecipParticles );
		if ( uploadedParticleCount_ > 0u ) {
			std::memcpy( bufParticles_.contents, parts.data(),
						 uploadedParticleCount_ * sizeof( PrecipParticleGpu ) );
		}

		const size_t nSnow = eng.snowCellCount();
		if ( nSnow > 0u ) {
			std::memcpy( bufSnowCells_[0].contents, eng.snowCells().data(),
						 nSnow * sizeof( SnowSurfaceCellGpu ) );
			std::memcpy( bufShelterMask_.contents, eng.shelterMask().data(), nSnow * sizeof( float ) );
			std::memcpy( bufTerrainHeight_.contents, eng.terrainHeight().data(), nSnow * sizeof( float ) );
			std::memcpy( bufSnowRunoff_.contents, eng.snowRunoffLitersPerM2().data(), nSnow * sizeof( float ) );
		}

		const auto stamps = eng.deformStamps();
		uploadedStampCount_ = std::min<uint32_t>( static_cast<uint32_t>( stamps.size() ), cfg_.maxDeformStamps );
		if ( uploadedStampCount_ > 0u ) {
			std::memcpy( bufDeformStamps_.contents, stamps.data(),
						 uploadedStampCount_ * sizeof( SnowDeformStampGpu ) );
		}

		const auto drops = eng.lensDroplets();
		uploadedDropletCount_ = std::min<uint32_t>( static_cast<uint32_t>( drops.size() ), cfg_.maxLensDroplets );
		if ( uploadedDropletCount_ > 0u ) {
			std::memcpy( bufLensDroplets_[0].contents, drops.data(),
						 uploadedDropletCount_ * sizeof( LensDropletGpu ) );
		}

		const auto queries = eng.opticsQueries();
		uploadedOpticsCount_ = std::min<uint32_t>( static_cast<uint32_t>( queries.size() ), cfg_.maxOpticsQueries );
		if ( uploadedOpticsCount_ > 0u ) {
			std::memcpy( bufOpticsQueries_.contents, queries.data(),
						 uploadedOpticsCount_ * sizeof( AtmosphericOpticsQueryGpu ) );
		}
	}

	void downloadToEngine( PrecipitationSnowAndLensEngine& eng ) const {
		if ( !initialized_ || !eng.isActive() ) {
			return;
		}
		if ( uploadedParticleCount_ > 0u && eng.activeParticleCount() >= uploadedParticleCount_ ) {
			std::memcpy( eng.mutableParticles().data(), bufParticles_.contents,
						 uploadedParticleCount_ * sizeof( PrecipParticleGpu ) );
		}
		const size_t expectedSnow =
			static_cast<size_t>( cfg_.snowGridDimX ) * static_cast<size_t>( cfg_.snowGridDimY );
		const size_t nSnow = eng.snowCellCount();
		if ( eng.config().snowGridDimX != cfg_.snowGridDimX || eng.config().snowGridDimY != cfg_.snowGridDimY ||
			 nSnow != expectedSnow ) {
			throw std::invalid_argument(
				"PrecipitationSnowAndLensGpuEngine::downloadToEngine: snow grid dimension mismatch" );
		}
		if ( nSnow > 0u ) {
			std::memcpy( eng.mutableSnowCells().data(), bufSnowCells_[activeSnowIdx_].contents,
						 nSnow * sizeof( SnowSurfaceCellGpu ) );
			std::memcpy( eng.mutableSnowRunoffLitersPerM2().data(), bufSnowRunoff_.contents,
						 nSnow * sizeof( float ) );
		}
		if ( uploadedDropletCount_ > 0u && eng.activeLensDropletCount() >= uploadedDropletCount_ ) {
			std::memcpy( eng.mutableLensDroplets().data(), bufLensDroplets_[activeDropletIdx_].contents,
						 uploadedDropletCount_ * sizeof( LensDropletGpu ) );
		}
		if ( uploadedOpticsCount_ > 0u && eng.mutableOpticsOutputs().size() >= uploadedOpticsCount_ ) {
			std::memcpy( eng.mutableOpticsOutputs().data(), bufOpticsOutputs_.contents,
						 uploadedOpticsCount_ * sizeof( AtmosphericOpticsSampleGpu ) );
		}
	}

	// Zero-heap-allocation compute encoding for each Metal 3.1 kernel.
	void encodePrecipAdvect( id<MTLComputeCommandEncoder> enc, PrecipStepUniforms step ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enablePrecipitation || uploadedParticleCount_ == 0u ||
			 step.dtS <= 0.0f ) {
			return;
		}
		step.particleCount = uploadedParticleCount_;
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;

		[enc setComputePipelineState:pPrecipAdvect_];
		[enc setBuffer:bufParticles_ offset:0 atIndex:0];
		[enc setBuffer:bufShelterMask_ offset:0 atIndex:1];
		[enc setBuffer:bufTerrainHeight_ offset:0 atIndex:2];
		[enc setBytes:&step length:sizeof( step ) atIndex:3];
		[enc setBytes:&phys_ length:sizeof( phys_ ) atIndex:4];
		[enc dispatchThreads:MTLSizeMake( uploadedParticleCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pPrecipAdvect_ )];
	}

	void encodeSnowAccumulateDriftMelt( id<MTLComputeCommandEncoder> enc, PrecipStepUniforms step ) noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableDeformableSnow || step.dtS <= 0.0f ) {
			return;
		}
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;

		[enc setComputePipelineState:pSnowAccumMelt_];
		[enc setBuffer:bufSnowCells_[activeSnowIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufSnowCells_[1u - activeSnowIdx_] offset:0 atIndex:1];
		[enc setBuffer:bufShelterMask_ offset:0 atIndex:2];
		[enc setBuffer:bufTerrainHeight_ offset:0 atIndex:3];
		[enc setBuffer:bufSnowRunoff_ offset:0 atIndex:4];
		[enc setBytes:&step length:sizeof( step ) atIndex:5];
		[enc setBytes:&phys_ length:sizeof( phys_ ) atIndex:6];
		[enc dispatchThreads:MTLSizeMake( cfg_.snowGridDimX, cfg_.snowGridDimY, 1u )
			threadsPerThreadgroup:makeThreadgroup2D( pSnowAccumMelt_ )];
		activeSnowIdx_ = 1u - activeSnowIdx_;
	}

	void encodeSnowApplyDeformStamps( id<MTLComputeCommandEncoder> enc, PrecipStepUniforms step ) noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableDeformableSnow || uploadedStampCount_ == 0u ) {
			return;
		}
		step.snowGridDimX = cfg_.snowGridDimX;
		step.snowGridDimY = cfg_.snowGridDimY;
		step.snowCellSizeM = cfg_.snowCellSizeM;
		step.stampCount = uploadedStampCount_;

		[enc setComputePipelineState:pSnowDeform_];
		[enc setBuffer:bufDeformStamps_ offset:0 atIndex:2];
		[enc setBuffer:bufSnowRunoff_ offset:0 atIndex:3];
		[enc setBytes:&step length:sizeof( step ) atIndex:4];
		[enc setBytes:&phys_ length:sizeof( phys_ ) atIndex:5];
		const MTLSize grid = MTLSizeMake( cfg_.snowGridDimX, cfg_.snowGridDimY, 1u );
		const MTLSize tg = makeThreadgroup2D( pSnowDeform_ );

		// Ping-pong per stamp so overlapping stamps observe prior trench excavation with exact mass conservation.
		for ( uint32_t si = 0u; si < uploadedStampCount_; ++si ) {
			[enc setBuffer:bufSnowCells_[activeSnowIdx_] offset:0 atIndex:0];
			[enc setBuffer:bufSnowCells_[1u - activeSnowIdx_] offset:0 atIndex:1];
			[enc setBytes:&si length:sizeof( si ) atIndex:6];
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
			activeSnowIdx_ = 1u - activeSnowIdx_;
		}
	}

	void encodeLensAdvectDroplets( id<MTLComputeCommandEncoder> enc, PrecipStepUniforms step ) noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableLensDroplets || uploadedDropletCount_ == 0u ||
			 step.dtS <= 0.0f ) {
			return;
		}
		step.lensDropletCount = uploadedDropletCount_;

		[enc setComputePipelineState:pLensAdvect_];
		[enc setBuffer:bufLensDroplets_[activeDropletIdx_] offset:0 atIndex:0];
		[enc setBuffer:bufLensDroplets_[1u - activeDropletIdx_] offset:0 atIndex:1];
		[enc setBytes:&step length:sizeof( step ) atIndex:2];
		[enc setBytes:&phys_ length:sizeof( phys_ ) atIndex:3];
		[enc dispatchThreads:MTLSizeMake( uploadedDropletCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pLensAdvect_ )];
		activeDropletIdx_ = 1u - activeDropletIdx_;
	}

	void encodeOpticsEvalBatch( id<MTLComputeCommandEncoder> enc,
								AtmosphericOpticsUniforms uniforms ) const noexcept {
		if ( !initialized_ || enc == nil || !cfg_.enableAtmosphericOptics || uploadedOpticsCount_ == 0u ) {
			return;
		}
		uniforms.sampleCount = uploadedOpticsCount_;

		[enc setComputePipelineState:pOpticsBatch_];
		[enc setBuffer:bufOpticsQueries_ offset:0 atIndex:0];
		[enc setBuffer:bufOpticsOutputs_ offset:0 atIndex:1];
		[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( uploadedOpticsCount_, 1u, 1u )
			threadsPerThreadgroup:makeThreadgroup1D( pOpticsBatch_ )];
	}

	double stepAllGpu( PrecipStepUniforms step, const AtmosphericOpticsUniforms* optics = nullptr ) {
		if ( !initialized_ || step.dtS <= 0.0f || !std::isfinite( step.dtS ) ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodePrecipAdvect( enc, step );
			encodeSnowAccumulateDriftMelt( enc, step );
			if ( uploadedStampCount_ > 0u ) {
				encodeSnowApplyDeformStamps( enc, step );
			}
			encodeLensAdvectDroplets( enc, step );
			if ( optics != nullptr && uploadedOpticsCount_ > 0u ) {
				encodeOpticsEvalBatch( enc, *optics );
			}
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error(
				cmd.error != nil ? cmd.error.localizedDescription.UTF8String
								 : "PrecipitationSnowAndLensGpuEngine: command buffer failed" );
		}
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::world::weather

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_PRECIPITATION_SNOW_AND_LENS_OPTICS_HPP
