#pragma once
#ifndef ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_HPP_INCLUDED

// ============================================================================
// OrraMetal Frontier Weather — Atmospheric Electricity, Lightning & Thunder
// Host C++20 Engine, Strict Mirrored JSON Config Schema, Multi-System Fan-Out
// Bridges & Metal 3.1 GPU Compute Engine
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/World/Clouds/NubisClouds.h"
#include "Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.h"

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

namespace engine::world::weather {

// ============================================================================
// Mirrored Configuration Schema (Zero Hard-Coded Policy Caps!)
// Mirrored path:
//   Engine/Config/World/Weather/Frontier/atmospheric_electricity_and_thunder_config.json
// ============================================================================

struct AtmosphericElectricityBudgetConfig {
	uint32_t chargeGridDimX = 32u;
	uint32_t chargeGridDimY = 32u;
	uint32_t chargeGridDimZ = 16u;
	uint32_t maxConductors = 256u;
	uint32_t maxActiveBolts = 32u;
	uint32_t maxSegmentsPerBolt = 128u;
	uint32_t maxTotalSegments = 4096u;
	uint32_t maxCoronaEvents = 128u;
	uint32_t maxAcousticWaves = 2048u;
	uint32_t maxAcousticEchoes = 4u;
	uint32_t maxListenerBatch = 256u;
	uint32_t maxVramBudgetBytes = 6291456u; // 6 MiB default cap (configurable upward)

	[[nodiscard]] bool operator==( const AtmosphericElectricityBudgetConfig& ) const noexcept = default;
};

struct AtmosphericElectricityBoundsConfig {
	engine::core::ConfigVec3 worldMinM{ -2000.0f, -2000.0f, 0.0f };
	engine::core::ConfigVec3 worldMaxM{ 2000.0f, 2000.0f, 6000.0f };
	float groundPlaneZM = 0.0f;

	[[nodiscard]] bool operator==( const AtmosphericElectricityBoundsConfig& ) const noexcept = default;
};

struct CloudTripoleConfig {
	float upperPosChargeC = 40.0f;
	float mainNegChargeC = -40.0f;
	float lowerPosChargeC = 4.0f;
	float upperPosAltM = 9000.0f;
	float mainNegAltM = 4500.0f;
	float lowerPosAltM = 2000.0f;
	float chargeCoreRadiusM = 850.0f;
	float chargeBuildupRateCPerS = 2.5f;
	float chargeDischargeFraction = 0.65f;

	[[nodiscard]] bool operator==( const CloudTripoleConfig& ) const noexcept = default;
};

struct BreakdownAndCoronaConfig {
	float dryBreakdownKvPerM = 3000.0f;
	float runawayBreakdownKvPerM = 320.0f;
	float coronaThresholdKvPerM = 30.0f;
	float conductorRefHeightM = 5.0f;
	float conductorRefGroundingOhm = 100.0f;
	float coronaHumMinHz = 120.0f;
	float coronaHumMaxHz = 1800.0f;
	float coronaWarningMinSec = 0.5f;
	float coronaWarningMaxSec = 3.0f;
	float dielectricBreakdownEta = 2.2f;
	uint32_t maxBranchDepth = 3u;
	float branchProbability = 0.28f;
	float leaderStepLengthM = 90.0f;

	[[nodiscard]] bool operator==( const BreakdownAndCoronaConfig& ) const noexcept = default;
};

struct ReturnStrokeConfig {
	float negCgNominalCurrentKA = 30.0f;
	float posCgSuperboltCurrentKA = 180.0f;
	float intraCloudCurrentKA = 20.0f;
	float anvilCrawlerCurrentKA = 28.0f;
	float dryLightningCurrentKA = 35.0f;
	float channelPeakTempK = 30000.0f;
	uint32_t minReturnStrokes = 1u;
	uint32_t maxReturnStrokes = 6u;
	float interStrokeDelaySec = 0.05f;
	float bruceGoldeAlphaPerS = 65.0f;
	float bruceGoldeBetaPerS = 900.0f;
	float restrikeAmplitudeDecay = 0.72f;
	float boltVisualLifetimeSec = 0.65f;
	float plasmaCctMinK = 12000.0f;
	float plasmaCctMaxK = 25000.0f;
	float dryLightningIgnitionBoost = 2.5f;

	[[nodiscard]] bool operator==( const ReturnStrokeConfig& ) const noexcept = default;
};

struct ThunderAcousticsConfig {
	float ambientTempK = 288.15f;
	float ambientPressurePa = kAeStdAtmPa;
	float relativeHumidity01 = 0.70f;
	float dominantCrackFreqHz = 2200.0f;
	float lowPassRumbleCutoffHz = 95.0f;
	float nWaveBaseDurationSec = 0.08f;
	float crackDispersionRangeM = 450.0f;
	float terrainEchoDelaySec = 0.45f;
	float terrainEchoAttenuation = 0.42f;
	float waveMaxAgeSec = 45.0f;

	[[nodiscard]] bool operator==( const ThunderAcousticsConfig& ) const noexcept = default;
};

struct AtmosphericElectricityConfig {
	bool enabled = true;
	uint32_t deterministicSeed = 1337007u;
	bool strictZeroAllocSteadyState = true;
	AtmosphericElectricityBudgetConfig budgets{};
	AtmosphericElectricityBoundsConfig worldBounds{};
	CloudTripoleConfig cloudTripole{};
	BreakdownAndCoronaConfig breakdown{};
	ReturnStrokeConfig returnStroke{};
	ThunderAcousticsConfig thunder{};

	[[nodiscard]] bool operator==( const AtmosphericElectricityConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t gridCells = uint64_t( budgets.chargeGridDimX ) * uint64_t( budgets.chargeGridDimY ) *
								   uint64_t( budgets.chargeGridDimZ );
		uint64_t bytes = 0ull;
		bytes += gridCells * sizeof( ElectricFieldGridSample );
		bytes += uint64_t( budgets.maxConductors ) * sizeof( LightningConductorTarget );
		bytes += uint64_t( budgets.maxActiveBolts ) * sizeof( LightningBoltSummary );
		bytes += uint64_t( budgets.maxTotalSegments ) * sizeof( LightningSegmentGpu );
		bytes += uint64_t( budgets.maxTotalSegments ) * sizeof( LightningSegmentRadianceGpu );
		bytes += uint64_t( budgets.maxAcousticWaves ) * sizeof( ThunderAcousticWave );
		bytes += uint64_t( budgets.maxListenerBatch ) * sizeof( ThunderListenerQueryGpu );
		bytes += uint64_t( budgets.maxListenerBatch ) * sizeof( ThunderListenerSample );
		return bytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const uint64_t gridCells = uint64_t( budgets.chargeGridDimX ) * uint64_t( budgets.chargeGridDimY ) *
								   uint64_t( budgets.chargeGridDimZ );
		return budgets.chargeGridDimX >= 4u && budgets.chargeGridDimY >= 4u && budgets.chargeGridDimZ >= 4u &&
			   gridCells <= ( uint64_t( 1u ) << 26u ) && budgets.maxConductors >= 1u &&
			   budgets.maxActiveBolts >= 1u && budgets.maxSegmentsPerBolt >= 4u &&
			   budgets.maxTotalSegments >= budgets.maxSegmentsPerBolt && budgets.maxCoronaEvents >= 1u &&
			   budgets.maxAcousticWaves >= 1u && budgets.maxListenerBatch >= 1u &&
			   budgets.maxVramBudgetBytes >= 65536u && worldBounds.worldMinM.x < worldBounds.worldMaxM.x &&
			   worldBounds.worldMinM.y < worldBounds.worldMaxM.y &&
			   worldBounds.worldMinM.z < worldBounds.worldMaxM.z &&
			   cloudTripole.lowerPosAltM < cloudTripole.mainNegAltM &&
			   cloudTripole.mainNegAltM < cloudTripole.upperPosAltM &&
			   breakdown.coronaThresholdKvPerM < breakdown.runawayBreakdownKvPerM &&
			   breakdown.runawayBreakdownKvPerM < breakdown.dryBreakdownKvPerM &&
			   breakdown.coronaHumMinHz < breakdown.coronaHumMaxHz &&
			   breakdown.coronaWarningMinSec < breakdown.coronaWarningMaxSec &&
			   breakdown.dielectricBreakdownEta >= 1.0f && breakdown.dielectricBreakdownEta <= 4.0f &&
			   returnStroke.minReturnStrokes >= 1u &&
			   returnStroke.minReturnStrokes <= returnStroke.maxReturnStrokes &&
			   returnStroke.bruceGoldeAlphaPerS < returnStroke.bruceGoldeBetaPerS &&
			   returnStroke.plasmaCctMinK < returnStroke.plasmaCctMaxK &&
			   thunder.lowPassRumbleCutoffHz < thunder.dominantCrackFreqHz;
	}

	[[nodiscard]] static engine::core::ConfigResult<AtmosphericElectricityConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		AtmosphericElectricityConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.deterministicSeed = r.requireUintAtLeast( "deterministic_seed", 1u );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			// Use lower-bounded checks so upward overrides work without arbitrary policy caps.
			cfg.budgets.chargeGridDimX = b.requireUintAtLeast( "charge_grid_dim_x", 4u, 2048u );
			cfg.budgets.chargeGridDimY = b.requireUintAtLeast( "charge_grid_dim_y", 4u, 2048u );
			cfg.budgets.chargeGridDimZ = b.requireUintAtLeast( "charge_grid_dim_z", 4u, 2048u );
			if ( b.ok() && uint64_t( cfg.budgets.chargeGridDimX ) * uint64_t( cfg.budgets.chargeGridDimY ) *
							   uint64_t( cfg.budgets.chargeGridDimZ ) >
							   ( uint64_t( 1u ) << 26u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "charge_grid_dim_z",
						"charge grid total cell count exceeds 32-bit safe memory bound" );
			}
			cfg.budgets.maxConductors = b.requireUintAtLeast( "max_conductors", 1u );
			cfg.budgets.maxActiveBolts = b.requireUintAtLeast( "max_active_bolts", 1u );
			cfg.budgets.maxSegmentsPerBolt = b.requireUintAtLeast( "max_segments_per_bolt", 4u );
			cfg.budgets.maxTotalSegments = b.requireUintAtLeast( "max_total_segments", 4u );
			cfg.budgets.maxCoronaEvents = b.requireUintAtLeast( "max_corona_events", 1u );
			cfg.budgets.maxAcousticWaves = b.requireUintAtLeast( "max_acoustic_waves", 1u );
			cfg.budgets.maxAcousticEchoes = b.requireUintAtLeast( "max_acoustic_echoes", 0u );
			cfg.budgets.maxListenerBatch = b.requireUintAtLeast( "max_listener_batch", 1u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );
			if ( b.ok() && cfg.budgets.maxTotalSegments < cfg.budgets.maxSegmentsPerBolt ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "max_total_segments",
						"max_total_segments must be >= max_segments_per_bolt" );
			}
		} );

		r.requireObject( "world_bounds", [&]( engine::core::ConfigReader& wb ) {
			cfg.worldBounds.worldMinM = wb.requireVec3( "world_min_m", -1.0e7f, 1.0e7f );
			cfg.worldBounds.worldMaxM = wb.requireVec3( "world_max_m", -1.0e7f, 1.0e7f );
			cfg.worldBounds.groundPlaneZM = wb.requireFloat( "ground_plane_z_m", -1.0e5f, 1.0e5f );
			if ( wb.ok() && ( cfg.worldBounds.worldMinM.x >= cfg.worldBounds.worldMaxM.x ||
							  cfg.worldBounds.worldMinM.y >= cfg.worldBounds.worldMaxM.y ||
							  cfg.worldBounds.worldMinM.z >= cfg.worldBounds.worldMaxM.z ) ) {
				wb.fail( engine::core::ConfigErrorCode::RangeViolation, "world_max_m",
						 "world_max_m must be strictly greater than world_min_m on every axis" );
			}
		} );

		r.requireObject( "cloud_tripole", [&]( engine::core::ConfigReader& ct ) {
			cfg.cloudTripole.upperPosChargeC = ct.requireFloat( "upper_pos_charge_c", 0.0f, 5000.0f );
			cfg.cloudTripole.mainNegChargeC = ct.requireFloat( "main_neg_charge_c", -5000.0f, 0.0f );
			cfg.cloudTripole.lowerPosChargeC = ct.requireFloat( "lower_pos_charge_c", 0.0f, 2000.0f );
			cfg.cloudTripole.upperPosAltM = ct.requireFloat( "upper_pos_alt_m", 200.0f, 40000.0f );
			cfg.cloudTripole.mainNegAltM = ct.requireFloat( "main_neg_alt_m", 100.0f, 30000.0f );
			cfg.cloudTripole.lowerPosAltM = ct.requireFloat( "lower_pos_alt_m", 50.0f, 20000.0f );
			cfg.cloudTripole.chargeCoreRadiusM = ct.requireFloat( "charge_core_radius_m", 10.0f, 20000.0f );
			cfg.cloudTripole.chargeBuildupRateCPerS =
				ct.requireFloat( "charge_buildup_rate_c_per_s", 0.0f, 500.0f );
			cfg.cloudTripole.chargeDischargeFraction =
				ct.requireFloat( "charge_discharge_fraction", 0.05f, 0.99f );
			if ( ct.ok() && !( cfg.cloudTripole.lowerPosAltM < cfg.cloudTripole.mainNegAltM &&
							   cfg.cloudTripole.mainNegAltM < cfg.cloudTripole.upperPosAltM ) ) {
				ct.fail( engine::core::ConfigErrorCode::RangeViolation, "main_neg_alt_m",
						 "tripole altitudes must satisfy lower_pos_alt_m < main_neg_alt_m < upper_pos_alt_m" );
			}
		} );

		r.requireObject( "breakdown_and_corona", [&]( engine::core::ConfigReader& bc ) {
			cfg.breakdown.dryBreakdownKvPerM = bc.requireFloat( "dry_breakdown_kv_per_m", 100.0f, 50000.0f );
			cfg.breakdown.runawayBreakdownKvPerM =
				bc.requireFloat( "runaway_breakdown_kv_per_m", 20.0f, 10000.0f );
			cfg.breakdown.coronaThresholdKvPerM =
				bc.requireFloat( "corona_threshold_kv_per_m", 1.0f, 5000.0f );
			cfg.breakdown.conductorRefHeightM = bc.requireFloat( "conductor_ref_height_m", 0.25f, 500.0f );
			cfg.breakdown.conductorRefGroundingOhm =
				bc.requireFloat( "conductor_ref_grounding_ohm", 1.0f, 100000.0f );
			cfg.breakdown.coronaHumMinHz = bc.requireFloat( "corona_hum_min_hz", 20.0f, 10000.0f );
			cfg.breakdown.coronaHumMaxHz = bc.requireFloat( "corona_hum_max_hz", 25.0f, 20000.0f );
			cfg.breakdown.coronaWarningMinSec = bc.requireFloat( "corona_warning_min_sec", 0.05f, 30.0f );
			cfg.breakdown.coronaWarningMaxSec = bc.requireFloat( "corona_warning_max_sec", 0.1f, 60.0f );
			cfg.breakdown.dielectricBreakdownEta = bc.requireFloat( "dielectric_breakdown_eta", 1.0f, 4.0f );
			cfg.breakdown.maxBranchDepth = bc.requireUintAtLeast( "max_branch_depth", 0u, 8u );
			cfg.breakdown.branchProbability = bc.requireFloat( "branch_probability", 0.0f, 0.95f );
			cfg.breakdown.leaderStepLengthM = bc.requireFloat( "leader_step_length_m", 5.0f, 2000.0f );
			if ( bc.ok() && !( cfg.breakdown.coronaThresholdKvPerM < cfg.breakdown.runawayBreakdownKvPerM &&
							   cfg.breakdown.runawayBreakdownKvPerM < cfg.breakdown.dryBreakdownKvPerM ) ) {
				bc.fail( engine::core::ConfigErrorCode::RangeViolation, "corona_threshold_kv_per_m",
						 "must satisfy corona_threshold_kv_per_m < runaway_breakdown_kv_per_m < "
						 "dry_breakdown_kv_per_m" );
			}
			if ( bc.ok() && cfg.breakdown.coronaHumMinHz >= cfg.breakdown.coronaHumMaxHz ) {
				bc.fail( engine::core::ConfigErrorCode::RangeViolation, "corona_hum_max_hz",
						 "corona_hum_max_hz must be > corona_hum_min_hz" );
			}
			if ( bc.ok() && cfg.breakdown.coronaWarningMinSec >= cfg.breakdown.coronaWarningMaxSec ) {
				bc.fail( engine::core::ConfigErrorCode::RangeViolation, "corona_warning_max_sec",
						 "corona_warning_max_sec must be > corona_warning_min_sec" );
			}
		} );

		r.requireObject( "return_stroke", [&]( engine::core::ConfigReader& rs ) {
			cfg.returnStroke.negCgNominalCurrentKA =
				rs.requireFloat( "neg_cg_nominal_current_ka", 1.0f, 1000.0f );
			cfg.returnStroke.posCgSuperboltCurrentKA =
				rs.requireFloat( "pos_cg_superbolt_current_ka", 5.0f, 2000.0f );
			cfg.returnStroke.intraCloudCurrentKA = rs.requireFloat( "intra_cloud_current_ka", 1.0f, 1000.0f );
			cfg.returnStroke.anvilCrawlerCurrentKA =
				rs.requireFloat( "anvil_crawler_current_ka", 1.0f, 1000.0f );
			cfg.returnStroke.dryLightningCurrentKA =
				rs.requireFloat( "dry_lightning_current_ka", 1.0f, 1000.0f );
			cfg.returnStroke.channelPeakTempK = rs.requireFloat( "channel_peak_temp_k", 5000.0f, 100000.0f );
			cfg.returnStroke.minReturnStrokes = rs.requireUintAtLeast( "min_return_strokes", 1u, 12u );
			cfg.returnStroke.maxReturnStrokes = rs.requireUintAtLeast( "max_return_strokes", 1u, 12u );
			cfg.returnStroke.interStrokeDelaySec =
				rs.requireFloat( "inter_stroke_delay_sec", 0.005f, 0.5f );
			cfg.returnStroke.bruceGoldeAlphaPerS =
				rs.requireFloat( "bruce_golde_alpha_per_s", 1.0f, 1.0e6f );
			cfg.returnStroke.bruceGoldeBetaPerS =
				rs.requireFloat( "bruce_golde_beta_per_s", 2.0f, 1.0e8f );
			cfg.returnStroke.restrikeAmplitudeDecay =
				rs.requireFloat( "restrike_amplitude_decay", 0.1f, 1.0f );
			cfg.returnStroke.boltVisualLifetimeSec =
				rs.requireFloat( "bolt_visual_lifetime_sec", 0.05f, 10.0f );
			cfg.returnStroke.plasmaCctMinK = rs.requireFloat( "plasma_cct_min_k", 6500.0f, 35000.0f );
			cfg.returnStroke.plasmaCctMaxK = rs.requireFloat( "plasma_cct_max_k", 7000.0f, 40000.0f );
			cfg.returnStroke.dryLightningIgnitionBoost =
				rs.requireFloat( "dry_lightning_ignition_boost", 1.0f, 20.0f );
			if ( rs.ok() && cfg.returnStroke.minReturnStrokes > cfg.returnStroke.maxReturnStrokes ) {
				rs.fail( engine::core::ConfigErrorCode::RangeViolation, "max_return_strokes",
						 "max_return_strokes must be >= min_return_strokes" );
			}
			if ( rs.ok() && cfg.returnStroke.bruceGoldeAlphaPerS >= cfg.returnStroke.bruceGoldeBetaPerS ) {
				rs.fail( engine::core::ConfigErrorCode::RangeViolation, "bruce_golde_alpha_per_s",
						 "bruce_golde_alpha_per_s must be strictly < bruce_golde_beta_per_s" );
			}
			if ( rs.ok() && cfg.returnStroke.plasmaCctMinK >= cfg.returnStroke.plasmaCctMaxK ) {
				rs.fail( engine::core::ConfigErrorCode::RangeViolation, "plasma_cct_max_k",
						 "plasma_cct_max_k must be > plasma_cct_min_k" );
			}
		} );

		r.requireObject( "thunder_acoustics", [&]( engine::core::ConfigReader& ta ) {
			cfg.thunder.ambientTempK = ta.requireFloat( "ambient_temp_k", 180.0f, 400.0f );
			cfg.thunder.ambientPressurePa = ta.requireFloat( "ambient_pressure_pa", 20000.0f, 250000.0f );
			cfg.thunder.relativeHumidity01 = ta.requireFloat( "relative_humidity_01", 0.0f, 1.0f );
			cfg.thunder.dominantCrackFreqHz = ta.requireFloat( "dominant_crack_freq_hz", 200.0f, 12000.0f );
			cfg.thunder.lowPassRumbleCutoffHz = ta.requireFloat( "low_pass_rumble_cutoff_hz", 15.0f, 1000.0f );
			cfg.thunder.nWaveBaseDurationSec = ta.requireFloat( "n_wave_base_duration_sec", 0.01f, 2.0f );
			cfg.thunder.crackDispersionRangeM = ta.requireFloat( "crack_dispersion_range_m", 25.0f, 10000.0f );
			cfg.thunder.terrainEchoDelaySec = ta.requireFloat( "terrain_echo_delay_sec", 0.05f, 10.0f );
			cfg.thunder.terrainEchoAttenuation = ta.requireFloat( "terrain_echo_attenuation", 0.0f, 0.95f );
			cfg.thunder.waveMaxAgeSec = ta.requireFloat( "wave_max_age_sec", 2.0f, 300.0f );
			if ( ta.ok() && cfg.thunder.lowPassRumbleCutoffHz >= cfg.thunder.dominantCrackFreqHz ) {
				ta.fail( engine::core::ConfigErrorCode::RangeViolation, "low_pass_rumble_cutoff_hz",
						 "low_pass_rumble_cutoff_hz must be < dominant_crack_freq_hz" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AtmosphericElectricityConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<AtmosphericElectricityConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"cross-field AtmosphericElectricityConfig invariant violated",
			} );
		}
		return engine::core::configOk<AtmosphericElectricityConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AtmosphericElectricityConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AtmosphericElectricityConfig>(
			"World/Weather/Frontier/AtmosphericElectricityAndThunder" );
	}
};

static_assert( std::is_trivially_copyable_v<AtmosphericElectricityConfig> );

// ============================================================================
// Deterministic PRNG & Multi-System Coupling Converters
// ============================================================================
namespace detail {

struct DeterministicRng {
	uint64_t state = 0x9E3779B97F4A7C15ull;

	explicit constexpr DeterministicRng( uint64_t seed ) noexcept
		: state( seed == 0ull ? 0x9E3779B97F4A7C15ull : seed ) {}

	[[nodiscard]] constexpr uint64_t nextU64() noexcept {
		uint64_t z = ( state += 0x9E3779B97F4A7C15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
		return z ^ ( z >> 31u );
	}

	[[nodiscard]] constexpr float nextFloat01() noexcept {
		return static_cast<float>( ( nextU64() >> 40u ) ) * ( 1.0f / 16777216.0f );
	}

	[[nodiscard]] constexpr float nextSigned() noexcept { return nextFloat01() * 2.0f - 1.0f; }
};

[[nodiscard]] inline uint64_t mixSeed( uint32_t baseSeed, uint32_t a, uint32_t b ) noexcept {
	uint64_t x = ( uint64_t( baseSeed ) << 32u ) ^ ( uint64_t( a ) * 0xD6E8FEB86659FD93ull ) ^
				 ( uint64_t( b ) * 0xA5A3564E27F8862Dull );
	x ^= x >> 33u;
	x *= 0xFF51AFD7ED558CCDull;
	x ^= x >> 33u;
	return x;
}

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

} // namespace detail

// Convenience helper: convert spherical arrival azimuth/elevation on ThunderListenerSample to unit 3D vector.
[[nodiscard]] inline std::array<float, 3> thunderArrivalDirection3( const ThunderListenerSample& s ) noexcept {
	const float cosEl = std::cos( s.arrivalElevationRad );
	return { cosEl * std::cos( s.arrivalAzimuthRad ), cosEl * std::sin( s.arrivalAzimuthRad ),
			 std::sin( s.arrivalElevationRad ) };
}

// Convenience helper: evaluate radiated lightning EMP peak field (V/m) at arbitrary distance r (m),
// scaling inversely with distance (1/r radiative dipole decay from 100 m reference).
[[nodiscard]] inline float evalEmpFieldAtDistanceVPerM( const LightningStrikeCouplingPacket& pkt,
														float distanceM ) noexcept {
	const float r = std::max( detail::finiteOr( distanceM, 100.0f ), 1.0f );
	return pkt.empPeakVPerM100m * ( 100.0f / r );
}

// Convenience helper: convert LightningStrikeCouplingPacket into NubisClouds::NubisLightningBolt.
[[nodiscard]] inline engine::world::clouds::NubisLightningBolt
toNubisLightningBolt( const LightningStrikeCouplingPacket& pkt ) noexcept {
	float r = 1.0f;
	float g = 1.0f;
	float b = 1.0f;
	evalPlasmaBlackbodyTintRgb( pkt.plasmaColorTempK, r, g, b );
	const float hdrGain = std::clamp( std::sqrt( std::max( pkt.hdrLuminanceCd, 0.0f ) / 1.0e7f ), 0.0f, 64.0f );
	engine::world::clouds::NubisLightningBolt out{};
	out.posRadiusM = engine::world::clouds::NubisF4{ pkt.cloudFlashX, pkt.cloudFlashY, pkt.cloudFlashZ,
													 pkt.cloudScatterRadiusM };
	out.colorIntensity = engine::world::clouds::NubisF4{ r * hdrGain, g * hdrGain, b * hdrGain,
														 std::clamp( pkt.flashEnvelope01, 0.0f, 1.0f ) };
	return out;
}

// Convenience helper: convert LightningStrikeCouplingPacket into a PhysicalFieldBus PressureImpulseEventGpu
// evaluated at a world query point (cylindrical shockwave pressure decaying away from strike channel).
[[nodiscard]] inline engine::core::fields::PressureImpulseEventGpu
toPressureImpulseEvent( const LightningStrikeCouplingPacket& pkt, float sampleX, float sampleY,
						float sampleZ ) noexcept {
	const float dx = sampleX - pkt.strikeX;
	const float dy = sampleY - pkt.strikeY;
	const float dz = sampleZ - pkt.strikeZ;
	const float horizDist = std::sqrt( dx * dx + dy * dy );
	const float dist3d = std::sqrt( dx * dx + dy * dy + dz * dz );
	const bool isCloudDischarge =
		( pkt.boltKind == kBoltIntraCloud || pkt.boltKind == kBoltAnvilCrawler );
	const float effDist = std::max( isCloudDischarge ? dist3d : std::min( horizDist, dist3d ), 1.0f );
	const float invD = 1.0f / std::max( dist3d, 1.0e-4f );

	// Weak-shock cylindrical decay from 10 m reference.
	const float dp = pkt.shockwaveOverpressure10mPa * std::pow( 10.0f / std::max( effDist, 1.0f ), 1.05f );
	uint32_t flags = engine::core::fields::kPressureFlagNone;
	if ( dp >= 15000.0f ) {
		flags |= engine::core::fields::kPressureFlagSupersonicShock |
				 engine::core::fields::kPressureFlagStructuralHazard;
	} else if ( dp >= 4000.0f ) {
		flags |= engine::core::fields::kPressureFlagStructuralHazard;
	}

	engine::core::fields::PressureImpulseEventGpu ev{};
	ev.worldX = sampleX;
	ev.worldY = sampleY;
	ev.worldZ = sampleZ;
	ev.overpressurePa = dp;
	ev.impulseDirX = ( dist3d > 1.0e-4f ) ? ( dx * invD ) : 1.0f;
	ev.impulseDirY = ( dist3d > 1.0e-4f ) ? ( dy * invD ) : 0.0f;
	ev.impulseDirZ = ( dist3d > 1.0e-4f ) ? ( dz * invD ) : 0.0f;
	ev.sourceAndFlags = engine::core::fields::packPressureImpulseMeta(
		engine::core::fields::kPressureSourceBlastShock, flags );
	return ev;
}

// Convenience helper: convert LightningStrikeCouplingPacket into a PhysicalFieldBus SpectralIlluminantSample
// (blue-white 12,000-25,000 K plasma blackbody transient HDR flash with UV component).
[[nodiscard]] inline engine::core::fields::SpectralIlluminantSample
toSpectralIlluminantSample( const LightningStrikeCouplingPacket& pkt, float sampleX, float sampleY,
							float sampleZ ) noexcept {
	const float dx = pkt.cloudFlashX - sampleX;
	const float dy = pkt.cloudFlashY - sampleY;
	const float dz = pkt.cloudFlashZ - sampleZ;
	const float d2 = std::max( dx * dx + dy * dy + dz * dz, 4.0f );
	const float invD = 1.0f / std::sqrt( d2 );

	engine::core::fields::SpectralIlluminantSample illum{};
	illum.illuminantId = 0u;
	illum.cctKelvin = pkt.plasmaColorTempK;
	illum.tintDuv = -0.004f;
	illum.intensityLux = ( pkt.hdrLuminanceCd * pkt.flashEnvelope01 ) / d2;
	illum.dirX = dx * invD;
	illum.dirY = dy * invD;
	illum.dirZ = dz * invD;
	illum.flags = engine::core::fields::kIlluminantFlagHasUvComponent |
				  engine::core::fields::kIlluminantFlagCastsShadows;
	if ( pkt.flashEnvelope01 > 0.25f ) {
		illum.flags |= engine::core::fields::kIlluminantFlagDominant;
	}
	return illum;
}

// Convenience helper: build a LightningConductorTarget with clean defaults.
[[nodiscard]] inline LightningConductorTarget
makeLightningConductor( float xM, float yM, float baseZM, float tipHeightM, float enhancementFactor,
						float groundingResistanceOhm,
						uint32_t flags = kConductorFlagActive | kConductorFlagGrounded ) noexcept {
	LightningConductorTarget c{};
	c.worldX = xM;
	c.worldY = yM;
	c.worldZ = baseZM;
	c.tipHeightM = std::max( 0.0f, tipHeightM );
	c.enhancementFactor = std::max( 1.0f, enhancementFactor );
	c.groundingResistanceOhm = std::max( 0.0f, groundingResistanceOhm );
	c.coronaIntensity01 = 0.0f;
	c.flags = flags | kConductorFlagActive;
	return c;
}

// ============================================================================
// AtmosphericElectricityEngine — Host C++20 Deterministic Physics Controller
//   - Zero-cost disabled path (0 allocations, 0 simulation work)
//   - Zero steady-state heap allocations when enabled
//   - Tripole charge buildup -> St. Elmo's corona warning -> NPW Lichtenberg
//     stepped-leader breakdown -> Bruce-Golde multi-stroke return flash ->
//     Multi-system coupling fan-out -> Nonlinear acoustic thunder synthesis
// ============================================================================
class AtmosphericElectricityEngine {
	AtmosphericElectricityConfig cfg_{};
	bool initialized_ = false;
	float timeSec_ = 0.0f;
	uint32_t nextBoltId_ = 1u;

	// Live evolving storm state (starts from config tripole, builds & discharges dynamically).
	float stormCenterX_ = 0.0f;
	float stormCenterY_ = 0.0f;
	float upperPosChargeC_ = 0.0f;
	float mainNegChargeC_ = 0.0f;
	float lowerPosChargeC_ = 0.0f;
	float ambientTempK_ = 288.15f;
	float airPressurePa_ = kAeStdAtmPa;
	float relativeHumidity01_ = 0.70f;
	float windX_ = 0.0f;
	float windY_ = 0.0f;
	float windZ_ = 0.0f;

	// Fixed-capacity pre-allocated pools (0 steady-state heap allocations!).
	std::vector<LightningConductorTarget> conductors_{};
	std::vector<float> prevTipFieldsKvM_{};
	std::vector<LightningBoltSummary> bolts_{};
	std::vector<LightningSegmentGpu> segments_{};
	std::vector<CoronaPreStrikeEvent> coronaEvents_{};
	std::vector<ThunderAcousticWave> acousticWaves_{};
	std::vector<LightningStrikeCouplingPacket> couplingPackets_{};

	// Write cursors for ring overwrite when pools saturate (avoids heap growth).
	uint32_t waveWriteCursor_ = 0u;

	struct BranchSeedTask {
		float sx = 0.0f;
		float sy = 0.0f;
		float sz = 0.0f;
		float dx = 0.0f;
		float dy = 0.0f;
		float dz = -1.0f;
		uint32_t gen = 1u;
		uint32_t steps = 2u;
	};

	[[nodiscard]] float nominalCurrentForKindKA( LightningBoltKind kind ) const noexcept {
		switch ( kind ) {
			case kBoltCloudToGroundNeg:
				return cfg_.returnStroke.negCgNominalCurrentKA;
			case kBoltCloudToGroundPos:
				return cfg_.returnStroke.posCgSuperboltCurrentKA;
			case kBoltIntraCloud:
				return cfg_.returnStroke.intraCloudCurrentKA;
			case kBoltAnvilCrawler:
				return cfg_.returnStroke.anvilCrawlerCurrentKA;
			case kBoltDryLightning:
				return cfg_.returnStroke.dryLightningCurrentKA;
		}
		return cfg_.returnStroke.negCgNominalCurrentKA;
	}

	void compactExpiredEntities() noexcept {
		// Remove expired bolts and their matching coupling packets + segments in-place (0 allocs).
		size_t writeB = 0u;
		bool anyExpiredBolt = false;
		for ( size_t i = 0u; i < bolts_.size(); ++i ) {
			const float age = timeSec_ - bolts_[i].startTimeSec;
			if ( age <= bolts_[i].durationSec && ( bolts_[i].flags & kBoltFlagActive ) != 0u ) {
				if ( writeB != i ) {
					bolts_[writeB] = bolts_[i];
					if ( i < couplingPackets_.size() ) {
						couplingPackets_[writeB] = couplingPackets_[i];
					}
				}
				++writeB;
			} else {
				anyExpiredBolt = true;
			}
		}
		bolts_.resize( writeB );
		if ( couplingPackets_.size() > writeB ) {
			couplingPackets_.resize( writeB );
		}

		if ( anyExpiredBolt ) {
			size_t writeS = 0u;
			for ( size_t s = 0u; s < segments_.size(); ++s ) {
				bool alive = false;
				for ( size_t b = 0u; b < bolts_.size(); ++b ) {
					if ( bolts_[b].boltId == segments_[s].boltId ) {
						alive = true;
						break;
					}
				}
				if ( alive ) {
					if ( writeS != s ) {
						segments_[writeS] = segments_[s];
					}
					++writeS;
				}
			}
			segments_.resize( writeS );
			// Recompute segmentOffset/segmentCount metadata on live bolts.
			for ( size_t b = 0u; b < bolts_.size(); ++b ) {
				uint32_t firstIdx = 0u;
				uint32_t cnt = 0u;
				for ( size_t s = 0u; s < segments_.size(); ++s ) {
					if ( segments_[s].boltId == bolts_[b].boltId ) {
						if ( cnt == 0u ) {
							firstIdx = uint32_t( s );
						}
						++cnt;
					}
				}
				bolts_[b].segmentOffset = firstIdx;
				bolts_[b].segmentCount = cnt;
			}
		}

		// Remove expired acoustic waves in-place (0 allocs).
		size_t writeW = 0u;
		for ( size_t i = 0u; i < acousticWaves_.size(); ++i ) {
			const float age = timeSec_ - acousticWaves_[i].emissionTimeSec;
			if ( age >= -0.01f && age <= cfg_.thunder.waveMaxAgeSec &&
				 ( acousticWaves_[i].flags & kThunderFlagActive ) != 0u ) {
				if ( writeW != i ) {
					acousticWaves_[writeW] = acousticWaves_[i];
				}
				++writeW;
			}
		}
		acousticWaves_.resize( writeW );
		if ( waveWriteCursor_ >= acousticWaves_.size() ) {
			waveWriteCursor_ = 0u;
		}
	}

	void evictOldestBolt() noexcept {
		if ( bolts_.empty() ) {
			return;
		}
		const uint32_t evictedId = bolts_[0].boltId;
		for ( size_t i = 1u; i < bolts_.size(); ++i ) {
			bolts_[i - 1u] = bolts_[i];
		}
		bolts_.pop_back();
		if ( !couplingPackets_.empty() ) {
			for ( size_t i = 1u; i < couplingPackets_.size(); ++i ) {
				couplingPackets_[i - 1u] = couplingPackets_[i];
			}
			couplingPackets_.pop_back();
		}
		size_t writeS = 0u;
		for ( size_t s = 0u; s < segments_.size(); ++s ) {
			if ( segments_[s].boltId != evictedId ) {
				if ( writeS != s ) {
					segments_[writeS] = segments_[s];
				}
				++writeS;
			}
		}
		segments_.resize( writeS );
		for ( size_t b = 0u; b < bolts_.size(); ++b ) {
			uint32_t firstIdx = 0u;
			uint32_t cnt = 0u;
			for ( size_t s = 0u; s < segments_.size(); ++s ) {
				if ( segments_[s].boltId == bolts_[b].boltId ) {
					if ( cnt == 0u ) {
						firstIdx = uint32_t( s );
					}
					++cnt;
				}
			}
			bolts_[b].segmentOffset = firstIdx;
			bolts_[b].segmentCount = cnt;
		}
	}

	void evictOldestBoltIfFull() noexcept {
		if ( bolts_.size() < cfg_.budgets.maxActiveBolts ) {
			return;
		}
		evictOldestBolt();
	}

	void pushAcousticWaveNoAlloc( const ThunderAcousticWave& wave ) noexcept {
		if ( cfg_.budgets.maxAcousticWaves == 0u ) {
			return;
		}
		if ( acousticWaves_.size() < cfg_.budgets.maxAcousticWaves ) {
			acousticWaves_.push_back( wave );
		} else {
			const uint32_t idx = waveWriteCursor_ % cfg_.budgets.maxAcousticWaves;
			acousticWaves_[idx] = wave;
			waveWriteCursor_ = ( idx + 1u ) % cfg_.budgets.maxAcousticWaves;
		}
	}

	void ensureSegmentHeadroom( uint32_t needed ) noexcept {
		while ( !bolts_.empty() &&
				segments_.size() + needed > cfg_.budgets.maxTotalSegments ) {
			evictOldestBolt();
		}
	}

	[[nodiscard]] LightningStrikeCouplingPacket buildCouplingPacket( const LightningBoltSummary& bolt,
																	 float shock10mPa, float shockCoreR,
																	 float groundingOhm ) const noexcept {
		LightningStrikeCouplingPacket pkt{};
		pkt.strikeX = bolt.strikeX;
		pkt.strikeY = bolt.strikeY;
		pkt.strikeZ = bolt.strikeZ;

		const bool isCloudDischarge =
			( bolt.kind == kBoltIntraCloud || bolt.kind == kBoltAnvilCrawler );
		const float cloudBlend = isCloudDischarge ? 0.5f : 0.78f;
		pkt.cloudFlashX = bolt.strikeX + ( bolt.originX - bolt.strikeX ) * cloudBlend;
		pkt.cloudFlashY = bolt.strikeY + ( bolt.originY - bolt.strikeY ) * cloudBlend;
		pkt.cloudFlashZ = bolt.strikeZ + ( bolt.originZ - bolt.strikeZ ) * cloudBlend;

		const float curRatio = std::max( bolt.peakCurrentKA, 1.0f ) / 30.0f;
		float scatterMult = 1.0f;
		if ( bolt.kind == kBoltAnvilCrawler ) {
			scatterMult = 1.45f;
		} else if ( bolt.kind == kBoltCloudToGroundPos ) {
			scatterMult = 1.30f;
		}
		pkt.cloudScatterRadiusM = ( 900.0f + 650.0f * std::sqrt( curRatio ) ) * scatterMult;

		const float superNorm = std::clamp(
			bolt.peakCurrentKA / std::max( cfg_.returnStroke.posCgSuperboltCurrentKA, 10.0f ), 0.0f, 1.0f );
		pkt.plasmaColorTempK = cfg_.returnStroke.plasmaCctMinK +
							   ( cfg_.returnStroke.plasmaCctMaxK - cfg_.returnStroke.plasmaCctMinK ) * superNorm;
		pkt.hdrLuminanceCd = bolt.luminousIntensityCd;
		pkt.flashEnvelope01 = bolt.currentEnvelope01;
		pkt.shockwaveOverpressure10mPa = shock10mPa;
		pkt.shockwaveCoreRadiusM = shockCoreR;
		pkt.empPeakVPerM100m = bolt.empPeakVPerM;

		const float peakAmp = bolt.peakCurrentKA * 1000.0f;
		if ( isCloudDischarge ) {
			pkt.inducedSurgeCurrentA = peakAmp * 0.015f;
			pkt.ignitionHeatFluxWm2 = 0.0f;
			pkt.charRadiusM = 0.0f;
			pkt.peakSurfaceTempK = ambientTempK_;
		} else {
			const float gFactor = ( bolt.targetConductorIndex != kAeInvalidConductorIndex )
									  ? ( 10.0f / ( 10.0f + std::max( groundingOhm, 0.0f ) ) )
									  : 0.08f;
			pkt.inducedSurgeCurrentA = peakAmp * gFactor;

			float ignBoost = 1.0f;
			if ( bolt.kind == kBoltDryLightning ) {
				ignBoost = cfg_.returnStroke.dryLightningIgnitionBoost;
			} else if ( bolt.kind == kBoltCloudToGroundPos ) {
				ignBoost = 2.2f;
			}
			pkt.ignitionHeatFluxWm2 = 1.2e6f * std::pow( curRatio, 1.15f ) * ignBoost;
			pkt.charRadiusM = 0.35f * std::sqrt( curRatio ) * ( 1.0f + 0.25f * std::max( 0.0f, ignBoost - 1.0f ) );
			pkt.peakSurfaceTempK = std::clamp(
				ambientTempK_ + 1400.0f * std::pow( curRatio, 0.35f ) * std::sqrt( ignBoost ),
				ambientTempK_, 2500.0f );
		}

		pkt.boltId = bolt.boltId;
		pkt.boltKind = bolt.kind;
		pkt.targetConductorIndex = bolt.targetConductorIndex;
		return pkt;
	}

public:
	AtmosphericElectricityEngine() = default;

	explicit AtmosphericElectricityEngine( const AtmosphericElectricityConfig& cfg ) { init( cfg ); }

	void init( const AtmosphericElectricityConfig& cfg ) {
		cfg_ = cfg;
		initialized_ = true;
		timeSec_ = 0.0f;
		nextBoltId_ = 1u;
		waveWriteCursor_ = 0u;

		stormCenterX_ = 0.5f * ( cfg_.worldBounds.worldMinM.x + cfg_.worldBounds.worldMaxM.x );
		stormCenterY_ = 0.5f * ( cfg_.worldBounds.worldMinM.y + cfg_.worldBounds.worldMaxM.y );
		upperPosChargeC_ = cfg_.cloudTripole.upperPosChargeC;
		mainNegChargeC_ = cfg_.cloudTripole.mainNegChargeC;
		lowerPosChargeC_ = cfg_.cloudTripole.lowerPosChargeC;
		ambientTempK_ = cfg_.thunder.ambientTempK;
		airPressurePa_ = cfg_.thunder.ambientPressurePa;
		relativeHumidity01_ = cfg_.thunder.relativeHumidity01;
		windX_ = 0.0f;
		windY_ = 0.0f;
		windZ_ = 0.0f;

		// Zero-cost disabled path: allocate strictly 0 bytes when disabled!
		if ( !cfg_.enabled ) {
			conductors_.clear();
			conductors_.shrink_to_fit();
			prevTipFieldsKvM_.clear();
			prevTipFieldsKvM_.shrink_to_fit();
			bolts_.clear();
			bolts_.shrink_to_fit();
			segments_.clear();
			segments_.shrink_to_fit();
			coronaEvents_.clear();
			coronaEvents_.shrink_to_fit();
			acousticWaves_.clear();
			acousticWaves_.shrink_to_fit();
			couplingPackets_.clear();
			couplingPackets_.shrink_to_fit();
			return;
		}

		// Pre-allocate all bounded pools once so steady-state stepping performs 0 heap allocations.
		conductors_.clear();
		conductors_.reserve( cfg_.budgets.maxConductors );
		prevTipFieldsKvM_.clear();
		prevTipFieldsKvM_.reserve( cfg_.budgets.maxConductors );
		bolts_.clear();
		bolts_.reserve( cfg_.budgets.maxActiveBolts );
		segments_.clear();
		segments_.reserve( cfg_.budgets.maxTotalSegments );
		coronaEvents_.clear();
		coronaEvents_.reserve( cfg_.budgets.maxCoronaEvents );
		acousticWaves_.clear();
		acousticWaves_.reserve( cfg_.budgets.maxAcousticWaves );
		couplingPackets_.clear();
		couplingPackets_.reserve( cfg_.budgets.maxActiveBolts );
	}

	void reset() noexcept {
		timeSec_ = 0.0f;
		nextBoltId_ = 1u;
		waveWriteCursor_ = 0u;
		upperPosChargeC_ = cfg_.cloudTripole.upperPosChargeC;
		mainNegChargeC_ = cfg_.cloudTripole.mainNegChargeC;
		lowerPosChargeC_ = cfg_.cloudTripole.lowerPosChargeC;
		bolts_.clear();
		segments_.clear();
		coronaEvents_.clear();
		acousticWaves_.clear();
		couplingPackets_.clear();
		for ( size_t i = 0u; i < conductors_.size(); ++i ) {
			conductors_[i].coronaIntensity01 = 0.0f;
			conductors_[i].flags &= ~( kConductorFlagCoronaActive | kConductorFlagStruck );
			prevTipFieldsKvM_[i] = 0.0f;
		}
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const AtmosphericElectricityConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] float timeSec() const noexcept { return timeSec_; }
	[[nodiscard]] float upperPosChargeC() const noexcept { return upperPosChargeC_; }
	[[nodiscard]] float mainNegChargeC() const noexcept { return mainNegChargeC_; }
	[[nodiscard]] float lowerPosChargeC() const noexcept { return lowerPosChargeC_; }

	void setStormCharges( float upperPosC, float mainNegC, float lowerPosC ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		upperPosChargeC_ = std::max( 0.0f, detail::finiteOr( upperPosC, cfg_.cloudTripole.upperPosChargeC ) );
		mainNegChargeC_ = std::min( 0.0f, detail::finiteOr( mainNegC, cfg_.cloudTripole.mainNegChargeC ) );
		lowerPosChargeC_ = std::max( 0.0f, detail::finiteOr( lowerPosC, cfg_.cloudTripole.lowerPosChargeC ) );
	}

	void setStormCenter( float xM, float yM ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		stormCenterX_ = detail::finiteOr( xM, stormCenterX_ );
		stormCenterY_ = detail::finiteOr( yM, stormCenterY_ );
	}

	void setAtmosphere( float ambientTempK, float pressurePa, float relativeHumidity01, float windX = 0.0f,
						float windY = 0.0f, float windZ = 0.0f ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		ambientTempK_ = std::clamp( detail::finiteOr( ambientTempK, cfg_.thunder.ambientTempK ), 180.0f, 400.0f );
		airPressurePa_ =
			std::clamp( detail::finiteOr( pressurePa, cfg_.thunder.ambientPressurePa ), 20000.0f, 250000.0f );
		relativeHumidity01_ =
			std::clamp( detail::finiteOr( relativeHumidity01, cfg_.thunder.relativeHumidity01 ), 0.0f, 1.0f );
		windX_ = detail::finiteOr( windX, 0.0f );
		windY_ = detail::finiteOr( windY, 0.0f );
		windZ_ = detail::finiteOr( windZ, 0.0f );
	}

	[[nodiscard]] uint32_t registerConductor( const LightningConductorTarget& target ) noexcept {
		if ( !isEnabled() || conductors_.size() >= cfg_.budgets.maxConductors ) {
			return kAeInvalidConductorIndex;
		}
		LightningConductorTarget clean = target;
		clean.tipHeightM = std::max( 0.0f, detail::finiteOr( clean.tipHeightM, 0.0f ) );
		clean.enhancementFactor = std::max( 1.0f, detail::finiteOr( clean.enhancementFactor, 1.0f ) );
		clean.groundingResistanceOhm =
			std::max( 0.0f, detail::finiteOr( clean.groundingResistanceOhm, 500.0f ) );
		clean.coronaIntensity01 = 0.0f;
		clean.flags |= kConductorFlagActive;
		const uint32_t idx = static_cast<uint32_t>( conductors_.size() );
		conductors_.push_back( clean );
		prevTipFieldsKvM_.push_back( 0.0f );
		return idx;
	}

	void clearConductors() noexcept {
		conductors_.clear();
		prevTipFieldsKvM_.clear();
		coronaEvents_.clear();
	}

	[[nodiscard]] std::span<const LightningConductorTarget> conductors() const noexcept { return conductors_; }
	[[nodiscard]] std::span<const LightningBoltSummary> activeBolts() const noexcept { return bolts_; }
	[[nodiscard]] std::span<const LightningSegmentGpu> activeSegments() const noexcept { return segments_; }
	[[nodiscard]] std::span<const CoronaPreStrikeEvent> coronaEvents() const noexcept { return coronaEvents_; }
	[[nodiscard]] std::span<const ThunderAcousticWave> acousticWaves() const noexcept { return acousticWaves_; }
	[[nodiscard]] std::span<const LightningStrikeCouplingPacket> couplingPackets() const noexcept {
		return couplingPackets_;
	}

	[[nodiscard]] float currentBreakdownThresholdKvPerM() const noexcept {
		return evalEffectiveBreakdownKvPerM( relativeHumidity01_, airPressurePa_, ambientTempK_,
											 cfg_.breakdown.dryBreakdownKvPerM,
											 cfg_.breakdown.runawayBreakdownKvPerM );
	}

	[[nodiscard]] ElectricFieldUniforms buildUniforms() const noexcept {
		ElectricFieldUniforms u{};
		u.gridDimX = cfg_.budgets.chargeGridDimX;
		u.gridDimY = cfg_.budgets.chargeGridDimY;
		u.gridDimZ = cfg_.budgets.chargeGridDimZ;
		u.activeConductorCount = static_cast<uint32_t>( conductors_.size() );
		u.worldMinX = cfg_.worldBounds.worldMinM.x;
		u.worldMinY = cfg_.worldBounds.worldMinM.y;
		u.worldMinZ = cfg_.worldBounds.worldMinM.z;
		u.timeSec = timeSec_;
		u.worldMaxX = cfg_.worldBounds.worldMaxM.x;
		u.worldMaxY = cfg_.worldBounds.worldMaxM.y;
		u.worldMaxZ = cfg_.worldBounds.worldMaxM.z;
		u.ambientTempK = ambientTempK_;
		u.upperPosChargeC = upperPosChargeC_;
		u.mainNegChargeC = mainNegChargeC_;
		u.lowerPosChargeC = lowerPosChargeC_;
		u.relativeHumidity01 = relativeHumidity01_;
		u.upperPosAltM = cfg_.cloudTripole.upperPosAltM;
		u.mainNegAltM = cfg_.cloudTripole.mainNegAltM;
		u.lowerPosAltM = cfg_.cloudTripole.lowerPosAltM;
		u.breakdownThresholdKvPerM = currentBreakdownThresholdKvPerM();
		u.stormCenterX = stormCenterX_;
		u.stormCenterY = stormCenterY_;
		u.chargeCoreRadiusM = cfg_.cloudTripole.chargeCoreRadiusM;
		u.coronaThresholdKvPerM = cfg_.breakdown.coronaThresholdKvPerM;
		u.windX = windX_;
		u.windY = windY_;
		u.windZ = windZ_;
		u.airPressurePa = airPressurePa_;
		u.activeBoltCount = static_cast<uint32_t>( bolts_.size() );
		u.activeSegmentCount = static_cast<uint32_t>( segments_.size() );
		u.activeWaveCount = static_cast<uint32_t>( acousticWaves_.size() );
		u.flags = kFieldUniformFlagNone;
		if ( cfg_.enabled ) {
			u.flags |= kFieldUniformFlagEnabled | kFieldUniformFlagIncludeConductors;
			if ( cfg_.budgets.maxAcousticEchoes > 0u ) {
				u.flags |= kFieldUniformFlagEnableEchoes;
			}
		}
		return u;
	}

	[[nodiscard]] LightningEvalParams buildEvalParams( float evalTimeSec,
													   uint32_t listenerQueryCount = 0u ) const noexcept {
		LightningEvalParams ep{};
		ep.evalTimeSec = evalTimeSec;
		ep.groundPlaneZM = cfg_.worldBounds.groundPlaneZM;
		ep.conductorRefHeightM = cfg_.breakdown.conductorRefHeightM;
		ep.conductorRefGroundingOhm = cfg_.breakdown.conductorRefGroundingOhm;
		ep.bruceGoldeAlphaPerS = cfg_.returnStroke.bruceGoldeAlphaPerS;
		ep.bruceGoldeBetaPerS = cfg_.returnStroke.bruceGoldeBetaPerS;
		ep.restrikeDecay = cfg_.returnStroke.restrikeAmplitudeDecay;
		ep.crackDispersionRangeM = cfg_.thunder.crackDispersionRangeM;
		ep.plasmaCctMinK = cfg_.returnStroke.plasmaCctMinK;
		ep.plasmaCctMaxK = cfg_.returnStroke.plasmaCctMaxK;
		ep.posSuperboltRefKA = cfg_.returnStroke.posCgSuperboltCurrentKA;
		ep.channelPeakTempK = cfg_.returnStroke.channelPeakTempK;
		ep.listenerQueryCount = listenerQueryCount;
		ep.maxEchoesCap = cfg_.budgets.maxAcousticEchoes;
		ep.reserved0 = 0u;
		ep.reserved1 = 0u;
		return ep;
	}

	[[nodiscard]] ElectricFieldGridSample evalElectricFieldAt( float xM, float yM, float zM ) const noexcept {
		if ( !isEnabled() ) {
			return ElectricFieldGridSample{};
		}
		const ElectricFieldUniforms u = buildUniforms();
		return evalElectricFieldWithConductors( u, conductors_.data(), cfg_.worldBounds.groundPlaneZM,
												cfg_.breakdown.conductorRefHeightM,
												cfg_.breakdown.conductorRefGroundingOhm, xM, yM, zM );
	}

	[[nodiscard]] float evalConductorTipField( uint32_t conductorIndex ) const noexcept {
		if ( !isEnabled() || conductorIndex >= conductors_.size() ) {
			return 0.0f;
		}
		const ElectricFieldUniforms u = buildUniforms();
		return evalConductorTipFieldKvPerM( u, conductors_[conductorIndex], cfg_.worldBounds.groundPlaneZM,
											cfg_.breakdown.conductorRefHeightM,
											cfg_.breakdown.conductorRefGroundingOhm );
	}

	// Deterministic NPW Dielectric Breakdown Model (Lichtenberg fractal, eta in [1, 4])
	// stepped-leader + forked branches + multi-stroke Bruce-Golde flash + coupling fan-out + thunder waves.
	uint32_t triggerStrike( LightningBoltKind kind, float originX, float originY, float originZ, float strikeX,
							float strikeY, float strikeZ,
							uint32_t targetConductorIdx = kAeInvalidConductorIndex,
							float peakCurrentOverrideKA = 0.0f, uint32_t strokeCountOverride = 0u ) noexcept {
		if ( !isEnabled() ) {
			return kAeInvalidBoltId;
		}
		const uint32_t boltId = nextBoltId_++;
		if ( nextBoltId_ == kAeInvalidBoltId ) {
			nextBoltId_ = 1u;
		}

		evictOldestBoltIfFull();
		ensureSegmentHeadroom( cfg_.budgets.maxSegmentsPerBolt );

		detail::DeterministicRng rng( detail::mixSeed( cfg_.deterministicSeed, boltId, uint32_t( kind ) ) );

		// Determine peak current (kA) and multi-stroke count (1..6).
		const float nominalKA = nominalCurrentForKindKA( kind );
		const float peakKA = ( peakCurrentOverrideKA > 0.0f && std::isfinite( peakCurrentOverrideKA ) )
								 ? peakCurrentOverrideKA
								 : ( nominalKA * ( 0.85f + 0.30f * rng.nextFloat01() ) );

		uint32_t strokeCount = strokeCountOverride;
		if ( strokeCount == 0u ) {
			const uint32_t minS = cfg_.returnStroke.minReturnStrokes;
			const uint32_t maxS = cfg_.returnStroke.maxReturnStrokes;
			if ( kind == kBoltCloudToGroundPos ) {
				strokeCount = std::min( maxS, std::max( minS, 1u + uint32_t( rng.nextU64() % 2u ) ) );
			} else if ( kind == kBoltIntraCloud || kind == kBoltAnvilCrawler ) {
				strokeCount = std::min( maxS, std::max( minS, 2u + uint32_t( rng.nextU64() % 3u ) ) );
			} else {
				const uint32_t span = ( maxS >= minS ) ? ( maxS - minS + 1u ) : 1u;
				strokeCount = minS + static_cast<uint32_t>( rng.nextU64() % span );
				if ( maxS >= 3u && strokeCount < 2u ) {
					strokeCount = 2u;
				}
			}
		} else {
			strokeCount = std::clamp( strokeCount, cfg_.returnStroke.minReturnStrokes,
									  cfg_.returnStroke.maxReturnStrokes );
		}

		const float dxTot = strikeX - originX;
		const float dyTot = strikeY - originY;
		const float dzTot = strikeZ - originZ;
		const float straightDistM = std::max( std::sqrt( dxTot * dxTot + dyTot * dyTot + dzTot * dzTot ), 1.0f );

		// Allocate main trunk steps within maxSegmentsPerBolt while keeping room for forked branches.
		const uint32_t maxBoltSegs =
			std::min( cfg_.budgets.maxSegmentsPerBolt, cfg_.budgets.maxTotalSegments );
		const uint32_t maxMainSteps =
			std::max<uint32_t>( 4u, ( cfg_.breakdown.maxBranchDepth > 0u ) ? ( ( maxBoltSegs * 2u ) / 3u )
																		   : maxBoltSegs );
		const float rawStepLen = std::max( cfg_.breakdown.leaderStepLengthM, 5.0f );
		const uint32_t mainSteps =
			std::clamp( static_cast<uint32_t>( std::ceil( straightDistM / rawStepLen ) ), 4u, maxMainSteps );
		const float stepLenM = straightDistM / float( mainSteps );
		const float eta = std::clamp( cfg_.breakdown.dielectricBreakdownEta, 1.0f, 4.0f );
		const float strikingDistM = 10.0f * std::pow( std::max( peakKA, 1.0f ), 0.65f );
		const float trunkRadiusM = 0.025f * std::pow( std::max( peakKA, 1.0f ) / 30.0f, 0.45f );
		const float opticalPeakFactor =
			cfg_.returnStroke.channelPeakTempK / kAeOpticalRefTempKelvin;

		const ElectricFieldUniforms u = buildUniforms();
		const uint32_t segStartOffset = static_cast<uint32_t>( segments_.size() );
		uint32_t boltSegCount = 0u;
		float totalTrunkLenM = 0.0f;

		// Fixed-size stack queue for forked branches (0 heap allocations!).
		std::array<BranchSeedTask, 64> branchQueue{};
		uint32_t branchQueueCount = 0u;

		float curX = originX;
		float curY = originY;
		float curZ = originZ;

		// Build orthonormal basis around target direction for candidate cone directions.
		auto makeBasis = []( float tx, float ty, float tz, float& ux, float& uy, float& uz, float& vx,
							 float& vy, float& vz ) noexcept {
			const float ax = ( std::fabs( tz ) < 0.9f ) ? 0.0f : 1.0f;
			const float ay = 0.0f;
			const float az = ( std::fabs( tz ) < 0.9f ) ? 1.0f : 0.0f;
			ux = ty * az - tz * ay;
			uy = tz * ax - tx * az;
			uz = tx * ay - ty * ax;
			const float uLen = std::max( std::sqrt( ux * ux + uy * uy + uz * uz ), 1.0e-6f );
			ux /= uLen;
			uy /= uLen;
			uz /= uLen;
			vx = ty * uz - tz * uy;
			vy = tz * ux - tx * uz;
			vz = tx * uy - ty * ux;
		};

		// 1. Main stepped-leader trunk (branchGeneration == 0) using NPW potential^eta weights.
		for ( uint32_t step = 0u; step < mainSteps && boltSegCount < maxBoltSegs &&
								 segments_.size() < cfg_.budgets.maxTotalSegments;
			  ++step ) {
			float nextX = strikeX;
			float nextY = strikeY;
			float nextZ = strikeZ;
			uint32_t segFlags = kSegmentFlagActive | kSegmentFlagMainTrunk | kSegmentFlagReturnStrokeLit;

			if ( step + 1u == mainSteps ) {
				segFlags |= kSegmentFlagGroundAttachment;
			} else {
				const float rx = strikeX - curX;
				const float ry = strikeY - curY;
				const float rz = strikeZ - curZ;
				const float remDist = std::max( std::sqrt( rx * rx + ry * ry + rz * rz ), 1.0e-4f );
				const float tx = rx / remDist;
				const float ty = ry / remDist;
				const float tz = rz / remDist;

				const float stepsLeft = float( mainSteps - step );
				const float localStep = remDist / stepsLeft;

				// Evaluate local electric field direction for NPW breakdown bias.
				const ElectricFieldGridSample ef =
					evalTripoleAmbientFieldAt( u, cfg_.worldBounds.groundPlaneZM, curX, curY, curZ );
				const float eMag = std::sqrt( ef.fieldXKvPerM * ef.fieldXKvPerM +
											  ef.fieldYKvPerM * ef.fieldYKvPerM +
											  ef.fieldZKvPerM * ef.fieldZKvPerM );
				// Negative leader advances along -E (toward ground under -Q); align field bias with target.
				float exDir = tx;
				float eyDir = ty;
				float ezDir = tz;
				if ( eMag > 1.0e-4f ) {
					const float invE = 1.0f / eMag;
					const float rawDot = ( ef.fieldXKvPerM * tx + ef.fieldYKvPerM * ty + ef.fieldZKvPerM * tz ) * invE;
					const float signAlign = ( rawDot >= 0.0f ) ? 1.0f : -1.0f;
					exDir = ef.fieldXKvPerM * invE * signAlign;
					eyDir = ef.fieldYKvPerM * invE * signAlign;
					ezDir = ef.fieldZKvPerM * invE * signAlign;
				}

				float ux = 1.0f, uy = 0.0f, uz = 0.0f;
				float vx = 0.0f, vy = 1.0f, vz = 0.0f;
				makeBasis( tx, ty, tz, ux, uy, uz, vx, vy, vz );

				// IEEE electrogeometric striking-distance lock-in strengthens as leader nears target.
				const float lockIn = std::clamp( 1.0f - ( remDist / std::max( strikingDistM * 3.0f, 150.0f ) ),
												 0.0f, 1.0f );
				const float spreadSin = std::clamp( 0.44f * ( 1.0f - 0.65f * lockIn ), 0.08f, 0.55f );

				constexpr uint32_t kCandCount = 7u;
				std::array<float, kCandCount> candDx{};
				std::array<float, kCandCount> candDy{};
				std::array<float, kCandCount> candDz{};
				std::array<float, kCandCount> weights{};
				float weightSum = 0.0f;
				const float baseAz = rng.nextFloat01() * kAeTwoPi;

				for ( uint32_t k = 0u; k < kCandCount; ++k ) {
					float ddx = tx;
					float ddy = ty;
					float ddz = tz;
					if ( k > 0u ) {
						const float ang = baseAz + ( float( k - 1u ) * ( kAeTwoPi / 6.0f ) );
						const float ca = std::cos( ang ) * spreadSin;
						const float sa = std::sin( ang ) * spreadSin;
						const float fwd = std::sqrt( std::max( 0.01f, 1.0f - spreadSin * spreadSin ) );
						ddx = tx * fwd + ux * ca + vx * sa;
						ddy = ty * fwd + uy * ca + vy * sa;
						ddz = tz * fwd + uz * ca + vz * sa;
					}
					const float invL = 1.0f / std::max( std::sqrt( ddx * ddx + ddy * ddy + ddz * ddz ), 1.0e-6f );
					ddx *= invL;
					ddy *= invL;
					ddz *= invL;

					const float alignTarget = std::max( 0.05f, ddx * tx + ddy * ty + ddz * tz );
					const float alignField = std::max( 0.05f, ddx * exDir + ddy * eyDir + ddz * ezDir );
					const float jitter = 0.72f + 0.56f * rng.nextFloat01();
					const float phiDrive = ( 0.62f * alignTarget + 0.38f * alignField ) * jitter;
					const float w = std::pow( std::max( phiDrive, 0.01f ), eta );

					candDx[k] = ddx;
					candDy[k] = ddy;
					candDz[k] = ddz;
					weights[k] = w;
					weightSum += w;
				}

				const float pick = rng.nextFloat01() * std::max( weightSum, 1.0e-6f );
				uint32_t chosen = 0u;
				float acc = 0.0f;
				for ( uint32_t k = 0u; k < kCandCount; ++k ) {
					acc += weights[k];
					if ( pick <= acc ) {
						chosen = k;
						break;
					}
				}

				nextX = curX + candDx[chosen] * localStep;
				nextY = curY + candDy[chosen] * localStep;
				nextZ = curZ + candDz[chosen] * localStep;
				// Prevent dipping below ground plane before final attachment.
				if ( kind != kBoltIntraCloud && kind != kBoltAnvilCrawler ) {
					nextZ = std::max( nextZ, std::min( strikeZ, cfg_.worldBounds.groundPlaneZM ) + 2.0f );
				}

				// Deterministic Lichtenberg forked leader branch seeding.
				if ( cfg_.breakdown.maxBranchDepth > 0u && step >= 1u && step + 2u < mainSteps &&
					 branchQueueCount < branchQueue.size() &&
					 rng.nextFloat01() < cfg_.breakdown.branchProbability ) {
					const uint32_t forkCand = ( chosen + 1u + uint32_t( rng.nextU64() % 5u ) ) % kCandCount;
					const float bAng = baseAz + float( forkCand ) * 1.0471975f;
					float bdx = tx * 0.68f + ( ux * std::cos( bAng ) + vx * std::sin( bAng ) ) * 0.73f;
					float bdy = ty * 0.68f + ( uy * std::cos( bAng ) + vy * std::sin( bAng ) ) * 0.73f;
					float bdz = tz * 0.68f + ( uz * std::cos( bAng ) + vz * std::sin( bAng ) ) * 0.73f;
					const float bInv = 1.0f / std::max( std::sqrt( bdx * bdx + bdy * bdy + bdz * bdz ), 1.0e-6f );
					BranchSeedTask bt{};
					bt.sx = nextX;
					bt.sy = nextY;
					bt.sz = nextZ;
					bt.dx = bdx * bInv;
					bt.dy = bdy * bInv;
					bt.dz = bdz * bInv;
					bt.gen = 1u;
					bt.steps = std::max<uint32_t>( 2u, std::min<uint32_t>( 5u, mainSteps / 5u ) );
					branchQueue[branchQueueCount++] = bt;
				}
			}

			const float sdx = nextX - curX;
			const float sdy = nextY - curY;
			const float sdz = nextZ - curZ;
			totalTrunkLenM += std::sqrt( sdx * sdx + sdy * sdy + sdz * sdz );

			LightningSegmentGpu seg{};
			seg.startX = curX;
			seg.startY = curY;
			seg.startZ = curZ;
			seg.channelRadiusM = trunkRadiusM;
			seg.endX = nextX;
			seg.endY = nextY;
			seg.endZ = nextZ;
			seg.peakCurrentKA = peakKA;
			seg.branchGeneration = 0u;
			seg.opticalTempFactor = opticalPeakFactor;
			seg.boltId = boltId;
			seg.flags = segFlags;
			segments_.push_back( seg );
			++boltSegCount;

			curX = nextX;
			curY = nextY;
			curZ = nextZ;
		}

		// Guarantee at least one deterministic forked branch when maxBranchDepth > 0 and branchProbability > 0
		// so fractal stepped-leader trees never degenerate into unbranched sticks on short bolts.
		if ( branchQueueCount == 0u && cfg_.breakdown.maxBranchDepth > 0u &&
			 cfg_.breakdown.branchProbability > 0.0f && boltSegCount >= 3u &&
			 boltSegCount < maxBoltSegs ) {
			const LightningSegmentGpu& midSeg = segments_[segStartOffset + ( boltSegCount / 2u )];
			const float mdx = midSeg.endX - midSeg.startX;
			const float mdy = midSeg.endY - midSeg.startY;
			const float mdz = midSeg.endZ - midSeg.startZ;
			const float mInv = 1.0f / std::max( std::sqrt( mdx * mdx + mdy * mdy + mdz * mdz ), 1.0e-6f );
			float ux = 1.0f, uy = 0.0f, uz = 0.0f;
			float vx = 0.0f, vy = 1.0f, vz = 0.0f;
			makeBasis( mdx * mInv, mdy * mInv, mdz * mInv, ux, uy, uz, vx, vy, vz );
			const float ang = rng.nextFloat01() * kAeTwoPi;
			float bdx = ( mdx * mInv ) * 0.70f + ( ux * std::cos( ang ) + vx * std::sin( ang ) ) * 0.71f;
			float bdy = ( mdy * mInv ) * 0.70f + ( uy * std::cos( ang ) + vy * std::sin( ang ) ) * 0.71f;
			float bdz = ( mdz * mInv ) * 0.70f + ( uz * std::cos( ang ) + vz * std::sin( ang ) ) * 0.71f;
			const float bInv = 1.0f / std::max( std::sqrt( bdx * bdx + bdy * bdy + bdz * bdz ), 1.0e-6f );
			branchQueue[branchQueueCount++] =
				BranchSeedTask{ midSeg.endX, midSeg.endY, midSeg.endZ, bdx * bInv, bdy * bInv, bdz * bInv,
								1u, 3u };
		}

		// 2. Expand forked leader branches (generations 1..maxBranchDepth) strictly within budget.
		uint32_t qHead = 0u;
		while ( qHead < branchQueueCount && boltSegCount < maxBoltSegs &&
				segments_.size() < cfg_.budgets.maxTotalSegments ) {
			const BranchSeedTask task = branchQueue[qHead++];
			float bx = task.sx;
			float by = task.sy;
			float bz = task.sz;
			float bdx = task.dx;
			float bdy = task.dy;
			float bdz = task.dz;
			const float bStepLen = stepLenM * std::pow( 0.76f, float( task.gen ) );
			const float bRadius = trunkRadiusM * std::pow( 0.62f, float( task.gen ) );
			const float bCurrentKA = peakKA * std::pow( 0.38f, float( task.gen ) );
			const float bTempFactor = opticalPeakFactor * std::pow( 0.80f, float( task.gen ) );

			for ( uint32_t bs = 0u; bs < task.steps && boltSegCount < maxBoltSegs &&
									segments_.size() < cfg_.budgets.maxTotalSegments;
				  ++bs ) {
				float ux = 1.0f, uy = 0.0f, uz = 0.0f;
				float vx = 0.0f, vy = 1.0f, vz = 0.0f;
				makeBasis( bdx, bdy, bdz, ux, uy, uz, vx, vy, vz );
				const float jAng = rng.nextFloat01() * kAeTwoPi;
				const float jSin = 0.25f + 0.20f * rng.nextFloat01();
				bdx = bdx * 0.92f + ( ux * std::cos( jAng ) + vx * std::sin( jAng ) ) * jSin;
				bdy = bdy * 0.92f + ( uy * std::cos( jAng ) + vy * std::sin( jAng ) ) * jSin;
				bdz = bdz * 0.92f + ( uz * std::cos( jAng ) + vz * std::sin( jAng ) ) * jSin;
				const float invL = 1.0f / std::max( std::sqrt( bdx * bdx + bdy * bdy + bdz * bdz ), 1.0e-6f );
				bdx *= invL;
				bdy *= invL;
				bdz *= invL;

				const float nx = bx + bdx * bStepLen;
				const float ny = by + bdy * bStepLen;
				const float nz = std::max( cfg_.worldBounds.groundPlaneZM + 5.0f, bz + bdz * bStepLen );

				LightningSegmentGpu seg{};
				seg.startX = bx;
				seg.startY = by;
				seg.startZ = bz;
				seg.channelRadiusM = bRadius;
				seg.endX = nx;
				seg.endY = ny;
				seg.endZ = nz;
				seg.peakCurrentKA = bCurrentKA;
				seg.branchGeneration = task.gen;
				seg.opticalTempFactor = bTempFactor;
				seg.boltId = boltId;
				seg.flags = kSegmentFlagActive | kSegmentFlagSteppedLeader;
				segments_.push_back( seg );
				++boltSegCount;

				// Sub-forking up to maxBranchDepth.
				if ( task.gen < cfg_.breakdown.maxBranchDepth && branchQueueCount < branchQueue.size() &&
					 rng.nextFloat01() < cfg_.breakdown.branchProbability * 0.65f ) {
					const float subAng = rng.nextFloat01() * kAeTwoPi;
					float sdx = bdx * 0.65f + ( ux * std::cos( subAng ) + vx * std::sin( subAng ) ) * 0.76f;
					float sdy = bdy * 0.65f + ( uy * std::cos( subAng ) + vy * std::sin( subAng ) ) * 0.76f;
					float sdz = bdz * 0.65f + ( uz * std::cos( subAng ) + vz * std::sin( subAng ) ) * 0.76f;
					const float sInv =
						1.0f / std::max( std::sqrt( sdx * sdx + sdy * sdy + sdz * sdz ), 1.0e-6f );
					branchQueue[branchQueueCount++] =
						BranchSeedTask{ nx, ny, nz, sdx * sInv, sdy * sInv, sdz * sInv, task.gen + 1u,
										std::max<uint32_t>( 1u, task.steps - 1u ) };
				}

				bx = nx;
				by = ny;
				bz = nz;
			}
		}

		// 3. Channel electrodynamics, cylindrical blast energy, radiative EMP & optical flux.
		const float curRatio = std::max( peakKA, 1.0f ) / 30.0f;
		const float ohmicEnergyPerM = 4.5e4f * std::pow( curRatio, 1.85f );
		const float totalBlastEnergyJ = ohmicEnergyPerM * totalTrunkLenM;
		const float shockR0 = std::sqrt( ohmicEnergyPerM / ( kAePi * std::max( airPressurePa_, 10000.0f ) ) );
		const float rRatio10 = 10.0f / std::max( shockR0, 0.05f );
		const float shock10mPa =
			airPressurePa_ * 0.28f /
			( std::pow( rRatio10, 0.75f ) * std::sqrt( 1.0f + std::log( 1.0f + rRatio10 ) ) );

		// Uman return-stroke radiative EMP dipole peak at 100 m (v_rs = 1.2e8 m/s).
		constexpr float kReturnStrokeSpeedMps = 1.2e8f;
		const float emp100mVPerM =
			( kAeVacuumPermeabilityTmA * kReturnStrokeSpeedMps * ( peakKA * 1000.0f ) ) /
			( kAeTwoPi * 100.0f );

		const float peakLuminanceCd = 8.0e7f * std::pow( curRatio, 1.35f );
		const float durationSec = std::max(
			cfg_.returnStroke.boltVisualLifetimeSec,
			float( strokeCount ) * cfg_.returnStroke.interStrokeDelaySec + 0.25f );

		uint32_t boltFlags = kBoltFlagActive;
		if ( kind == kBoltCloudToGroundPos ) {
			boltFlags |= kBoltFlagSuperbolt | kBoltFlagContinuingCurrent;
		} else if ( kind == kBoltDryLightning ) {
			boltFlags |= kBoltFlagContinuingCurrent;
		}
		float groundingOhm = 500.0f;
		if ( targetConductorIdx < conductors_.size() ) {
			boltFlags |= kBoltFlagAttachedConductor;
			conductors_[targetConductorIdx].flags |= kConductorFlagStruck;
			conductors_[targetConductorIdx].coronaIntensity01 = 0.0f;
			conductors_[targetConductorIdx].flags &= ~kConductorFlagCoronaActive;
			groundingOhm = conductors_[targetConductorIdx].groundingResistanceOhm;
		}

		LightningBoltSummary bolt{};
		bolt.originX = originX;
		bolt.originY = originY;
		bolt.originZ = originZ;
		bolt.boltId = boltId;
		bolt.strikeX = strikeX;
		bolt.strikeY = strikeY;
		bolt.strikeZ = strikeZ;
		bolt.kind = uint32_t( kind );
		bolt.peakCurrentKA = peakKA;
		bolt.channelTempK = cfg_.returnStroke.channelPeakTempK;
		bolt.blastEnergyJ = totalBlastEnergyJ;
		bolt.empPeakVPerM = emp100mVPerM;
		bolt.startTimeSec = timeSec_;
		bolt.durationSec = durationSec;
		bolt.returnStrokeCount = strokeCount;
		bolt.interStrokeDelaySec = cfg_.returnStroke.interStrokeDelaySec;
		bolt.currentEnvelope01 = 1.0f;
		bolt.luminousIntensityCd = peakLuminanceCd;
		bolt.targetConductorIndex = targetConductorIdx;
		bolt.segmentOffset = segStartOffset;
		bolt.segmentCount = boltSegCount;
		bolt.chargeTransferredC = ( kind == kBoltCloudToGroundPos ) ? ( 12.0f * curRatio ) : ( 2.5f * curRatio );
		bolt.channelLengthM = totalTrunkLenM;
		bolt.flags = boltFlags;

		bolts_.push_back( bolt );
		couplingPackets_.push_back(
			buildCouplingPacket( bolt, shock10mPa, std::max( 0.35f, shockR0 ), groundingOhm ) );

		// 4. Emit segment-level cylindrical N-wave thunder acoustic emitters along the channel!
		const float cSound = evalSpeedOfSoundMps( ambientTempK_ );
		for ( uint32_t s = 0u; s < boltSegCount; ++s ) {
			const LightningSegmentGpu& seg = segments_[segStartOffset + s];
			if ( seg.branchGeneration > 1u ) {
				continue;
			}
			const float sdx = seg.endX - seg.startX;
			const float sdy = seg.endY - seg.startY;
			const float sdz = seg.endZ - seg.startZ;
			const float segLen = std::max( std::sqrt( sdx * sdx + sdy * sdy + sdz * sdz ), 1.0f );

			ThunderAcousticWave wave{};
			wave.sourceX = 0.5f * ( seg.startX + seg.endX );
			wave.sourceY = 0.5f * ( seg.startY + seg.endY );
			wave.sourceZ = 0.5f * ( seg.startZ + seg.endZ );
			wave.emissionTimeSec = timeSec_;
			wave.acousticEnergyJ = ohmicEnergyPerM * segLen * 0.015f *
								   ( seg.branchGeneration == 0u ? 1.0f : 0.25f );
			wave.nWaveOverpressureAt10mPa =
				shock10mPa * ( seg.branchGeneration == 0u ? 1.0f : 0.35f );
			wave.dominantCrackFreqHz = cfg_.thunder.dominantCrackFreqHz;
			wave.lowPassRumbleCutoffHz = cfg_.thunder.lowPassRumbleCutoffHz;
			wave.speedOfSoundMps = cSound;
			wave.terrainEchoAttenuation = cfg_.thunder.terrainEchoAttenuation;
			wave.nWaveDurationSec = cfg_.thunder.nWaveBaseDurationSec;
			wave.segmentLengthM = segLen;
			wave.echoDelaySec = cfg_.thunder.terrainEchoDelaySec;
			wave.echoCount = cfg_.budgets.maxAcousticEchoes;
			wave.boltId = boltId;
			wave.flags = kThunderFlagActive |
						 ( seg.branchGeneration == 0u ? kThunderFlagMainTrunk : kThunderFlagNone ) |
						 ( kind == kBoltCloudToGroundPos ? kThunderFlagSuperbolt : kThunderFlagNone );
			pushAcousticWaveNoAlloc( wave );
		}

		return boltId;
	}

	// Advances storm charge separation, evaluates St. Elmo's corona pre-strike warnings,
	// triggers dielectric breakdown strikes on the highest-enhanced conductor when breakdown
	// threshold is reached, and updates live Bruce-Golde multi-stroke flash envelopes (0 allocs!).
	void step( float dtSec ) noexcept {
		if ( !isEnabled() || !( dtSec > 0.0f ) || !std::isfinite( dtSec ) ) {
			return;
		}
		timeSec_ += dtSec;

		// 1. Storm tripole charge separation buildup.
		const float dQ = cfg_.cloudTripole.chargeBuildupRateCPerS * dtSec;
		upperPosChargeC_ += dQ;
		mainNegChargeC_ -= dQ;
		lowerPosChargeC_ += 0.10f * dQ;

		// 2. Evaluate enhanced tip electric fields across all active conductors & emit Corona warnings.
		const ElectricFieldUniforms u = buildUniforms();
		const float eBreakdown = u.breakdownThresholdKvPerM;
		const float eCorona = cfg_.breakdown.coronaThresholdKvPerM;

		coronaEvents_.clear();
		uint32_t bestBreakdownCond = kAeInvalidConductorIndex;
		float maxBreakdownFieldKvM = 0.0f;

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( conductors_.size() ); ++i ) {
			LightningConductorTarget& cond = conductors_[i];
			if ( ( cond.flags & kConductorFlagActive ) == 0u ) {
				continue;
			}
			const float tipFieldKvM = evalConductorTipFieldKvPerM( u, cond, cfg_.worldBounds.groundPlaneZM,
																   cfg_.breakdown.conductorRefHeightM,
																   cfg_.breakdown.conductorRefGroundingOhm );
			const float prevField = prevTipFieldsKvM_[i];
			const float dEdt = ( tipFieldKvM - prevField ) / std::max( dtSec, 1.0e-5f );
			prevTipFieldsKvM_[i] = tipFieldKvM;

			if ( tipFieldKvM >= eCorona ) {
				const float uCorona = std::clamp(
					( tipFieldKvM - eCorona ) / std::max( eBreakdown - eCorona, 1.0f ), 0.0f, 1.0f );
				const float glow = std::clamp( 0.05f + 0.95f * std::pow( uCorona, 0.85f ), 0.0f, 1.0f );
				const float humHz = cfg_.breakdown.coronaHumMinHz +
									( cfg_.breakdown.coronaHumMaxHz - cfg_.breakdown.coronaHumMinHz ) *
										std::pow( uCorona, 1.2f );

				float tToBd = cfg_.breakdown.coronaWarningMaxSec * ( 1.0f - uCorona );
				if ( dEdt > 1.0e-3f && eBreakdown > tipFieldKvM ) {
					tToBd = ( eBreakdown - tipFieldKvM ) / dEdt;
				}
				tToBd = std::clamp( tToBd, cfg_.breakdown.coronaWarningMinSec,
									cfg_.breakdown.coronaWarningMaxSec );

				cond.coronaIntensity01 = glow;
				cond.flags |= kConductorFlagCoronaActive;

				if ( coronaEvents_.size() < cfg_.budgets.maxCoronaEvents ) {
					CoronaPreStrikeEvent ev{};
					ev.worldX = cond.worldX;
					ev.worldY = cond.worldY;
					ev.worldZ = cond.worldZ + cond.tipHeightM;
					ev.localFieldKvPerM = tipFieldKvM;
					ev.violetGlowIntensity01 = glow;
					ev.humFrequencyHz = humHz;
					ev.timeToBreakdownSec = tToBd;
					ev.conductorIndex = i;
					coronaEvents_.push_back( ev );
				}
			} else {
				cond.coronaIntensity01 = 0.0f;
				cond.flags &= ~kConductorFlagCoronaActive;
			}

			if ( tipFieldKvM >= eBreakdown && tipFieldKvM > maxBreakdownFieldKvM ) {
				maxBreakdownFieldKvM = tipFieldKvM;
				bestBreakdownCond = i;
			}
		}

		// 3. Dielectric breakdown discharge when peak tip field crosses threshold.
		if ( bestBreakdownCond != kAeInvalidConductorIndex ) {
			const LightningConductorTarget& struck = conductors_[bestBreakdownCond];
			const float keepFrac = 1.0f - cfg_.cloudTripole.chargeDischargeFraction;
			upperPosChargeC_ *= keepFrac;
			mainNegChargeC_ *= keepFrac;
			lowerPosChargeC_ *= keepFrac;

			const LightningBoltKind kind =
				( relativeHumidity01_ < 0.35f ) ? kBoltDryLightning : kBoltCloudToGroundNeg;
			(void)triggerStrike( kind, stormCenterX_, stormCenterY_, cfg_.cloudTripole.mainNegAltM,
								 struck.worldX, struck.worldY, struck.worldZ + struck.tipHeightM,
								 bestBreakdownCond );
		}

		// 4. Update live Bruce-Golde multi-stroke flash envelopes & prune expired entities.
		for ( size_t b = 0u; b < bolts_.size(); ++b ) {
			LightningBoltSummary& bolt = bolts_[b];
			const float elapsed = timeSec_ - bolt.startTimeSec;
			const float env = ( elapsed <= 1.0e-5f )
								  ? 1.0f
								  : evalMultiStrokeEnvelope01( elapsed, bolt.returnStrokeCount,
															   bolt.interStrokeDelaySec,
															   cfg_.returnStroke.bruceGoldeAlphaPerS,
															   cfg_.returnStroke.bruceGoldeBetaPerS,
															   cfg_.returnStroke.restrikeAmplitudeDecay );
			bolt.currentEnvelope01 = env;
			const float curRatio = std::max( bolt.peakCurrentKA, 1.0f ) / 30.0f;
			bolt.luminousIntensityCd = 8.0e7f * std::pow( curRatio, 1.35f ) * env;
			bolt.channelTempK = ambientTempK_ + ( cfg_.returnStroke.channelPeakTempK - ambientTempK_ ) *
													std::pow( env, 0.45f );
			if ( b < couplingPackets_.size() ) {
				couplingPackets_[b].flashEnvelope01 = env;
				couplingPackets_[b].hdrLuminanceCd = bolt.luminousIntensityCd;
			}
		}

		compactExpiredEntities();
	}

	// Single-listener continuous nonlinear acoustic thunder evaluation (0 allocs).
	[[nodiscard]] ThunderListenerSample sampleThunderAtListener( float listenerX, float listenerY,
																 float listenerZ,
																 float queryTimeSec ) const noexcept {
		if ( !isEnabled() || acousticWaves_.empty() ) {
			return ThunderListenerSample{};
		}
		const ElectricFieldUniforms u = buildUniforms();
		const LightningEvalParams ep = buildEvalParams( queryTimeSec, 1u );
		ThunderListenerQueryGpu q{};
		q.listenerX = listenerX;
		q.listenerY = listenerY;
		q.listenerZ = listenerZ;
		q.sampleTimeSec = queryTimeSec;
		return evalThunderAtListener( u, acousticWaves_.data(), u.activeWaveCount, ep, q );
	}

	// Host batch evaluation matching Metal kernel `thunderEvalListenerBatch` identically (0 allocs).
	void sampleThunderBatchCpu( std::span<const ThunderListenerQueryGpu> queries,
								std::span<ThunderListenerSample> outSamples ) const noexcept {
		const size_t n = std::min( queries.size(), outSamples.size() );
		if ( n == 0u ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outSamples[i] = ThunderListenerSample{};
			}
			return;
		}
		const ElectricFieldUniforms u = buildUniforms();
		const LightningEvalParams ep = buildEvalParams( timeSec_, static_cast<uint32_t>( n ) );
		for ( size_t i = 0u; i < n; ++i ) {
			outSamples[i] =
				evalThunderAtListener( u, acousticWaves_.data(), u.activeWaveCount, ep, queries[i] );
		}
	}

	// Host 3D electric field grid evaluation matching Metal kernel `electricFieldEvalGrid` identically (0 allocs).
	void evaluateFieldGridCpu( std::span<ElectricFieldGridSample> outGrid ) const noexcept {
#if defined( __clang__ )
		_Pragma( "clang fp contract(off)" )
#endif
		const ElectricFieldUniforms u = buildUniforms();
		const size_t total = size_t( u.gridDimX ) * size_t( u.gridDimY ) * size_t( u.gridDimZ );
		if ( outGrid.size() < total ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < total; ++i ) {
				outGrid[i] = ElectricFieldGridSample{};
			}
			return;
		}
		const LightningEvalParams ep = buildEvalParams( timeSec_ );
		for ( uint32_t z = 0u; z < u.gridDimZ; ++z ) {
			const float fz = ( float( z ) + 0.5f ) / float( u.gridDimZ );
			const float wz = u.worldMinZ + ( u.worldMaxZ - u.worldMinZ ) * fz;
			for ( uint32_t y = 0u; y < u.gridDimY; ++y ) {
				const float fy = ( float( y ) + 0.5f ) / float( u.gridDimY );
				const float wy = u.worldMinY + ( u.worldMaxY - u.worldMinY ) * fy;
				for ( uint32_t x = 0u; x < u.gridDimX; ++x ) {
					const float fx = ( float( x ) + 0.5f ) / float( u.gridDimX );
					const float wx = u.worldMinX + ( u.worldMaxX - u.worldMinX ) * fx;
					const uint32_t idx = ae_detail::aeFieldCellIndex( x, y, z, u.gridDimX, u.gridDimY );
					outGrid[idx] = evalElectricFieldWithConductors( u, conductors_.data(), ep.groundPlaneZM,
																	ep.conductorRefHeightM,
																	ep.conductorRefGroundingOhm, wx, wy, wz );
				}
			}
		}
	}

	// Host per-segment channel radiance matching Metal kernel `lightningEvalChannelRadiance` identically (0 allocs).
	void evaluateChannelRadianceCpu( float evalTimeSec,
									 std::span<LightningSegmentRadianceGpu> outRadiance ) const noexcept {
		const size_t n = std::min( segments_.size(), outRadiance.size() );
		if ( n == 0u ) {
			return;
		}
		if ( !isEnabled() ) {
			for ( size_t i = 0u; i < n; ++i ) {
				outRadiance[i] = LightningSegmentRadianceGpu{};
			}
			return;
		}
		const ElectricFieldUniforms u = buildUniforms();
		const LightningEvalParams ep = buildEvalParams( evalTimeSec );
		for ( size_t i = 0u; i < n; ++i ) {
			outRadiance[i] =
				evalSegmentRadiance( segments_[i], bolts_.data(), u.activeBoltCount, ep, u.ambientTempK );
		}
	}
};

} // namespace engine::world::weather

// ============================================================================
// Metal 3.1 GPU Compute Engine (`#if defined(__OBJC__) && defined(__APPLE__)`)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Zero-cost disabled path (0 VRAM bytes allocated when cfg.enabled == false)
//   - Strictly audits total VRAM <= cfg.budgets.maxVramBudgetBytes (< 6 MiB default!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

namespace engine::world::weather {

[[nodiscard]] inline id<MTLLibrary>
compileAtmosphericElectricityMetalLibrary( id<MTLDevice> dev, const std::string& mergedSource ) {
	if ( dev == nil ) {
		throw std::invalid_argument( "compileAtmosphericElectricityMetalLibrary: nil Metal device" );
	}
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:mergedSource.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String
											 : "compileAtmosphericElectricityMetalLibrary: Metal compile failed" );
	}
	return lib;
}

class AtmosphericElectricityGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pElectricFieldGrid_ = nil;
	id<MTLComputePipelineState> pChannelRadiance_ = nil;
	id<MTLComputePipelineState> pThunderListeners_ = nil;

	id<MTLBuffer> bufFieldGrid_ = nil;
	id<MTLBuffer> bufConductors_ = nil;
	id<MTLBuffer> bufBolts_ = nil;
	id<MTLBuffer> bufSegments_ = nil;
	id<MTLBuffer> bufSegmentRadiance_ = nil;
	id<MTLBuffer> bufAcousticWaves_ = nil;
	id<MTLBuffer> bufListenerQueries_ = nil;
	id<MTLBuffer> bufListenerSamples_ = nil;

	AtmosphericElectricityConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedConductors_ = 0u;
	uint32_t uploadedBolts_ = 0u;
	uint32_t uploadedSegments_ = 0u;
	uint32_t uploadedWaves_ = 0u;
	uint32_t lastListenerCount_ = 0u;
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
	AtmosphericElectricityGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const AtmosphericElectricityConfig& cfg ) {
		cfg_ = cfg;
		vramBytesAllocated_ = 0ull;
		uploadedConductors_ = 0u;
		uploadedBolts_ = 0u;
		uploadedSegments_ = 0u;
		uploadedWaves_ = 0u;
		lastListenerCount_ = 0u;
		initialized_ = false;

		bufFieldGrid_ = nil;
		bufConductors_ = nil;
		bufBolts_ = nil;
		bufSegments_ = nil;
		bufSegmentRadiance_ = nil;
		bufAcousticWaves_ = nil;
		bufListenerQueries_ = nil;
		bufListenerSamples_ = nil;
		pElectricFieldGrid_ = nil;
		pChannelRadiance_ = nil;
		pThunderListeners_ = nil;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"AtmosphericElectricityGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= uint64_t( cfg_.budgets.maxVramBudgetBytes ),
						"AtmosphericElectricityGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pElectricFieldGrid_ = makePipeline( gpu_, lib, "electricFieldEvalGrid" );
		pChannelRadiance_ = makePipeline( gpu_, lib, "lightningEvalChannelRadiance" );
		pThunderListeners_ = makePipeline( gpu_, lib, "thunderEvalListenerBatch" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const size_t gridBytes = size_t( cfg_.budgets.chargeGridDimX ) * size_t( cfg_.budgets.chargeGridDimY ) *
								 size_t( cfg_.budgets.chargeGridDimZ ) * sizeof( ElectricFieldGridSample );
		const size_t condBytes = size_t( cfg_.budgets.maxConductors ) * sizeof( LightningConductorTarget );
		const size_t boltBytes = size_t( cfg_.budgets.maxActiveBolts ) * sizeof( LightningBoltSummary );
		const size_t segBytes = size_t( cfg_.budgets.maxTotalSegments ) * sizeof( LightningSegmentGpu );
		const size_t radBytes = size_t( cfg_.budgets.maxTotalSegments ) * sizeof( LightningSegmentRadianceGpu );
		const size_t waveBytes = size_t( cfg_.budgets.maxAcousticWaves ) * sizeof( ThunderAcousticWave );
		const size_t queryBytes = size_t( cfg_.budgets.maxListenerBatch ) * sizeof( ThunderListenerQueryGpu );
		const size_t sampleBytes = size_t( cfg_.budgets.maxListenerBatch ) * sizeof( ThunderListenerSample );

		bufFieldGrid_ = [gpu_ newBufferWithLength:gridBytes options:shrd];
		bufConductors_ = [gpu_ newBufferWithLength:condBytes options:shrd];
		bufBolts_ = [gpu_ newBufferWithLength:boltBytes options:shrd];
		bufSegments_ = [gpu_ newBufferWithLength:segBytes options:shrd];
		bufSegmentRadiance_ = [gpu_ newBufferWithLength:radBytes options:shrd];
		bufAcousticWaves_ = [gpu_ newBufferWithLength:waveBytes options:shrd];
		bufListenerQueries_ = [gpu_ newBufferWithLength:queryBytes options:shrd];
		bufListenerSamples_ = [gpu_ newBufferWithLength:sampleBytes options:shrd];

		requireOrThrow( bufFieldGrid_ && bufConductors_ && bufBolts_ && bufSegments_ && bufSegmentRadiance_ &&
							bufAcousticWaves_ && bufListenerQueries_ && bufListenerSamples_,
						"AtmosphericElectricityGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ = uint64_t( bufFieldGrid_.length ) + uint64_t( bufConductors_.length ) +
							  uint64_t( bufBolts_.length ) + uint64_t( bufSegments_.length ) +
							  uint64_t( bufSegmentRadiance_.length ) + uint64_t( bufAcousticWaves_.length ) +
							  uint64_t( bufListenerQueries_.length ) + uint64_t( bufListenerSamples_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] const AtmosphericElectricityConfig& config() const noexcept { return cfg_; }

	void uploadFromHost( const AtmosphericElectricityEngine& host ) {
		if ( !isEnabled() ) {
			return;
		}
		const auto conds = host.conductors();
		const auto bolts = host.activeBolts();
		const auto segs = host.activeSegments();
		const auto waves = host.acousticWaves();

		uploadedConductors_ = static_cast<uint32_t>( std::min<size_t>( conds.size(), cfg_.budgets.maxConductors ) );
		uploadedBolts_ = static_cast<uint32_t>( std::min<size_t>( bolts.size(), cfg_.budgets.maxActiveBolts ) );
		uploadedSegments_ = static_cast<uint32_t>( std::min<size_t>( segs.size(), cfg_.budgets.maxTotalSegments ) );
		uploadedWaves_ = static_cast<uint32_t>( std::min<size_t>( waves.size(), cfg_.budgets.maxAcousticWaves ) );

		if ( uploadedConductors_ > 0u ) {
			std::memcpy( bufConductors_.contents, conds.data(),
						 uploadedConductors_ * sizeof( LightningConductorTarget ) );
		}
		if ( uploadedBolts_ > 0u ) {
			std::memcpy( bufBolts_.contents, bolts.data(), uploadedBolts_ * sizeof( LightningBoltSummary ) );
		}
		if ( uploadedSegments_ > 0u ) {
			std::memcpy( bufSegments_.contents, segs.data(), uploadedSegments_ * sizeof( LightningSegmentGpu ) );
		}
		if ( uploadedWaves_ > 0u ) {
			std::memcpy( bufAcousticWaves_.contents, waves.data(),
						 uploadedWaves_ * sizeof( ThunderAcousticWave ) );
		}
	}

	double dispatchElectricFieldGrid( ElectricFieldUniforms u, LightningEvalParams evalP ) {
		if ( !isEnabled() ) {
			return 0.0;
		}
		u.gridDimX = cfg_.budgets.chargeGridDimX;
		u.gridDimY = cfg_.budgets.chargeGridDimY;
		u.gridDimZ = cfg_.budgets.chargeGridDimZ;
		u.activeConductorCount = std::min( u.activeConductorCount, uploadedConductors_ );
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pElectricFieldGrid_];
			[enc setBuffer:bufFieldGrid_ offset:0 atIndex:0];
			[enc setBuffer:bufConductors_ offset:0 atIndex:1];
			[enc setBytes:&u length:sizeof( u ) atIndex:2];
			[enc setBytes:&evalP length:sizeof( evalP ) atIndex:3];
			const MTLSize grid = MTLSizeMake( u.gridDimX, u.gridDimY, u.gridDimZ );
			const MTLSize tg = MTLSizeMake( std::min<uint32_t>( 8u, u.gridDimX ),
											std::min<uint32_t>( 8u, u.gridDimY ),
											std::min<uint32_t>( 4u, u.gridDimZ ) );
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted, "electricFieldEvalGrid GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchChannelRadiance( ElectricFieldUniforms u, LightningEvalParams evalP ) {
		if ( !isEnabled() || uploadedSegments_ == 0u ) {
			return 0.0;
		}
		u.activeBoltCount = std::min( u.activeBoltCount, uploadedBolts_ );
		u.activeSegmentCount = std::min( u.activeSegmentCount, uploadedSegments_ );
		if ( u.activeSegmentCount == 0u ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pChannelRadiance_];
			[enc setBuffer:bufSegments_ offset:0 atIndex:0];
			[enc setBuffer:bufBolts_ offset:0 atIndex:1];
			[enc setBuffer:bufSegmentRadiance_ offset:0 atIndex:2];
			[enc setBytes:&u length:sizeof( u ) atIndex:3];
			[enc setBytes:&evalP length:sizeof( evalP ) atIndex:4];
			const uint32_t tgW = std::min<uint32_t>( 64u, u.activeSegmentCount );
			[enc dispatchThreads:MTLSizeMake( u.activeSegmentCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"lightningEvalChannelRadiance GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchThunderListenerBatch( ElectricFieldUniforms u, LightningEvalParams evalP,
										 std::span<const ThunderListenerQueryGpu> queries ) {
		if ( !isEnabled() || queries.empty() ) {
			lastListenerCount_ = 0u;
			return 0.0;
		}
		const uint32_t n =
			static_cast<uint32_t>( std::min<size_t>( queries.size(), cfg_.budgets.maxListenerBatch ) );
		lastListenerCount_ = n;
		std::memcpy( bufListenerQueries_.contents, queries.data(), n * sizeof( ThunderListenerQueryGpu ) );

		u.activeWaveCount = std::min( u.activeWaveCount, uploadedWaves_ );
		evalP.listenerQueryCount = n;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pThunderListeners_];
			[enc setBuffer:bufAcousticWaves_ offset:0 atIndex:0];
			[enc setBuffer:bufListenerQueries_ offset:0 atIndex:1];
			[enc setBuffer:bufListenerSamples_ offset:0 atIndex:2];
			[enc setBytes:&u length:sizeof( u ) atIndex:3];
			[enc setBytes:&evalP length:sizeof( evalP ) atIndex:4];
			const uint32_t tgW = std::min<uint32_t>( 64u, n );
			[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tgW, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted, "thunderEvalListenerBatch GPU failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const ElectricFieldGridSample> fieldGridSpan() const noexcept {
		if ( !isEnabled() || bufFieldGrid_ == nil ) {
			return {};
		}
		const size_t n = size_t( cfg_.budgets.chargeGridDimX ) * size_t( cfg_.budgets.chargeGridDimY ) *
						 size_t( cfg_.budgets.chargeGridDimZ );
		return { static_cast<const ElectricFieldGridSample*>( bufFieldGrid_.contents ), n };
	}

	[[nodiscard]] std::span<const LightningSegmentRadianceGpu> segmentRadianceSpan() const noexcept {
		if ( !isEnabled() || bufSegmentRadiance_ == nil ) {
			return {};
		}
		return { static_cast<const LightningSegmentRadianceGpu*>( bufSegmentRadiance_.contents ),
				 uploadedSegments_ };
	}

	[[nodiscard]] std::span<const ThunderListenerSample> listenerSamplesSpan() const noexcept {
		if ( !isEnabled() || bufListenerSamples_ == nil ) {
			return {};
		}
		return { static_cast<const ThunderListenerSample*>( bufListenerSamples_.contents ),
				 lastListenerCount_ };
	}
};

} // namespace engine::world::weather

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_WORLD_WEATHER_FRONTIER_ATMOSPHERIC_ELECTRICITY_AND_THUNDER_HPP_INCLUDED
