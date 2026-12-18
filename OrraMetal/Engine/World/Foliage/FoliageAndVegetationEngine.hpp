#pragma once
#ifndef ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_HPP_INCLUDED
#define ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_HPP_INCLUDED

// ============================================================================
// OrraMetal Cutting-Edge Pillar 2 — Interactive GPU Foliage & Vegetation Engine
// Host C++20 Engine, Strict Mirrored JSON Config Schema, PhysicalFieldBus
// Interop Helpers & Metal 3.1 GPU Compute Engine
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/World/Foliage/FoliageAndVegetationEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::world::foliage {

// Reference UE 5.9 Nanite Foliage + RVT interactive grass fields baseline (~128 MiB).
inline constexpr uint64_t kUeFoliageBaselineBytes = 128ull * 1024ull * 1024ull;

// ============================================================================
// Strict Mirrored JSON Configuration Schema (Zero Hard-Coded Policy Caps!)
// Mirrored path:
//   Engine/Config/World/Foliage/foliage_and_vegetation_engine_config.json
// ============================================================================

struct FoliageBudgetConfig {
	uint32_t maxFoliageInstances = 16384u;
	uint32_t maxPivotNodes = 4096u;
	uint32_t maxEvaluatedVertices = 32768u;
	uint32_t trampleGridDim = 128u;
	uint32_t maxTrampleStampers = 256u;
	uint32_t maxColliderBudget = 1024u;
	uint32_t windHarmonicOctaves = 4u;
	uint32_t maxVramBudgetBytes = 10485760u; // 10 MiB default ceiling (configurable upward)

	[[nodiscard]] bool operator==( const FoliageBudgetConfig& ) const noexcept = default;
};

struct FoliageTrampleConfig {
	float gridSpanM = 64.0f;
	float springStiffnessK = 6.0f;
	float springDampingC = 4.2f;
	float permanentCrushFraction = 0.35f;
	float blastFlatteningGain = 0.25f;

	[[nodiscard]] bool operator==( const FoliageTrampleConfig& ) const noexcept = default;
};

struct FoliageWindSnowConfig {
	float gustFrequencyHz = 0.65f;
	float gustStrength = 0.45f;
	float windDragScale = 0.72f;
	float leafFlutterFreqHz = 4.5f;
	float leafFlutterAmpRad = 0.06f;
	float vortexPullScale = 1.2f;
	float snowDroopStiffnessScale = 1.0f;
	float snowMaxDroopRad = 1.15f;
	float snowGravityMps2 = kFoliageGravityMps2;

	[[nodiscard]] bool operator==( const FoliageWindSnowConfig& ) const noexcept = default;
};

struct FoliageLodConfig {
	float impostorStartDistanceM = 45.0f;
	float impostorFullDistanceM = 75.0f;
	float cullDistanceM = 220.0f;
	float cullFadeWidthM = 20.0f;

	[[nodiscard]] bool operator==( const FoliageLodConfig& ) const noexcept = default;
};

struct FoliageSssConfig {
	float chlorophyllAbsorptionRPerMm = 3.2f;
	float chlorophyllAbsorptionGPerMm = 0.85f;
	float chlorophyllAbsorptionBPerMm = 5.2f;
	float backlitLobePower = 4.0f;
	float backlitGain = 1.15f;
	float wetnessSpecularScale = 0.85f;
	float charDarkeningMax = 0.88f;

	[[nodiscard]] bool operator==( const FoliageSssConfig& ) const noexcept = default;
};

struct FoliageFireConfig {
	float ignitionTempK = 570.0f;
	float spreadRateMps = 1.8f;
	float moistureExtinction01 = 0.45f;
	float windSlopeCoeff = 0.35f;
	float combustionTempK = 1150.0f;
	float heatReleaseRateKPerS = 650.0f;
	float fuelBurnRatePerS = 0.22f;
	float coolingRatePerS = 0.45f;
	float rainQuenchScale = 0.08f;
	float ambientTempK = kFoliageAmbientTempKelvin;

	[[nodiscard]] bool operator==( const FoliageFireConfig& ) const noexcept = default;
};

struct FoliageMemoryFootprint {
	uint64_t trampleGridBytes = 0ull;
	uint64_t fireEnvGridBytes = 0ull;
	uint64_t stamperBytes = 0ull;
	uint64_t instanceBytes = 0ull;
	uint64_t pivotNodeBytes = 0ull;
	uint64_t vertexBytes = 0ull;
	uint64_t shadingAndImpostorBytes = 0ull;
	uint64_t totalGpuBytes = 0ull;
	uint64_t ueBaselineBytes = kUeFoliageBaselineBytes;
	double savingsRatioVsUe = 0.0;
};

struct FoliageAndVegetationConfig {
	bool enabled = true;
	uint32_t deterministicSeed = 20260402u;
	bool strictZeroAllocSteadyState = true;
	FoliageBudgetConfig budgets{};
	FoliageTrampleConfig trampleAndBlast{};
	FoliageWindSnowConfig windAndSnow{};
	FoliageLodConfig lodAndImpostor{};
	FoliageSssConfig botanicalSss{};
	FoliageFireConfig firePropagation{};

	[[nodiscard]] bool operator==( const FoliageAndVegetationConfig& ) const noexcept = default;

	[[nodiscard]] FoliageMemoryFootprint computeMemoryFootprint() const noexcept {
		FoliageMemoryFootprint fp{};
		if ( !enabled ) {
			return fp;
		}
		const uint64_t gridCells =
			static_cast<uint64_t>( budgets.trampleGridDim ) * static_cast<uint64_t>( budgets.trampleGridDim );
		fp.trampleGridBytes = 2ull * gridCells * sizeof( TrampleCellGpu );
		fp.fireEnvGridBytes = 2ull * gridCells * sizeof( FoliageFireEnvCellGpu );
		fp.stamperBytes = static_cast<uint64_t>( budgets.maxTrampleStampers ) * sizeof( TrampleStamperGpu );
		fp.instanceBytes = static_cast<uint64_t>( budgets.maxFoliageInstances ) * sizeof( FoliageInstanceGpu );
		fp.pivotNodeBytes = static_cast<uint64_t>( budgets.maxPivotNodes ) * sizeof( PivotHierarchyNodeGpu );
		fp.vertexBytes = static_cast<uint64_t>( budgets.maxEvaluatedVertices ) *
						 ( sizeof( PivotVertexInputGpu ) + sizeof( PivotVertexOutputGpu ) );
		fp.shadingAndImpostorBytes =
			static_cast<uint64_t>( budgets.maxFoliageInstances ) *
			( sizeof( BotanicalShadingSample ) + sizeof( OctahedralImpostorSampleGpu ) );
		fp.totalGpuBytes = fp.trampleGridBytes + fp.fireEnvGridBytes + fp.stamperBytes + fp.instanceBytes +
						   fp.pivotNodeBytes + fp.vertexBytes + fp.shadingAndImpostorBytes;
		fp.savingsRatioVsUe = fp.totalGpuBytes > 0ull
								  ? ( static_cast<double>( fp.ueBaselineBytes ) /
									  static_cast<double>( fp.totalGpuBytes ) )
								  : 0.0;
		return fp;
	}

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		return computeMemoryFootprint().totalGpuBytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const uint64_t gridCells =
			static_cast<uint64_t>( budgets.trampleGridDim ) * static_cast<uint64_t>( budgets.trampleGridDim );
		return budgets.maxFoliageInstances >= 1u && budgets.maxPivotNodes >= 1u &&
			   budgets.maxEvaluatedVertices >= 1u && budgets.trampleGridDim >= 4u &&
			   gridCells <= ( 1ull << 24u ) && budgets.maxTrampleStampers >= 1u &&
			   budgets.maxColliderBudget >= 1u && budgets.windHarmonicOctaves >= 1u &&
			   budgets.windHarmonicOctaves <= 16u && budgets.maxVramBudgetBytes >= 65536u &&
			   trampleAndBlast.gridSpanM > 0.0f && trampleAndBlast.springStiffnessK > 0.0f &&
			   trampleAndBlast.springDampingC >= 0.0f && trampleAndBlast.permanentCrushFraction >= 0.0f &&
			   trampleAndBlast.permanentCrushFraction <= 1.0f && trampleAndBlast.blastFlatteningGain >= 0.0f &&
			   windAndSnow.gustFrequencyHz > 0.0f && windAndSnow.gustStrength >= 0.0f &&
			   windAndSnow.windDragScale >= 0.0f && windAndSnow.leafFlutterFreqHz > 0.0f &&
			   windAndSnow.leafFlutterAmpRad >= 0.0f && windAndSnow.vortexPullScale >= 0.0f &&
			   windAndSnow.snowDroopStiffnessScale > 0.0f && windAndSnow.snowMaxDroopRad > 0.0f &&
			   windAndSnow.snowGravityMps2 >= 0.0f && lodAndImpostor.impostorStartDistanceM > 0.0f &&
			   lodAndImpostor.impostorStartDistanceM < lodAndImpostor.impostorFullDistanceM &&
			   lodAndImpostor.impostorFullDistanceM < lodAndImpostor.cullDistanceM &&
			   lodAndImpostor.cullFadeWidthM > 0.0f &&
			   lodAndImpostor.cullFadeWidthM <=
				   ( lodAndImpostor.cullDistanceM - lodAndImpostor.impostorStartDistanceM ) &&
			   botanicalSss.chlorophyllAbsorptionRPerMm >= 0.0f &&
			   botanicalSss.chlorophyllAbsorptionGPerMm >= 0.0f &&
			   botanicalSss.chlorophyllAbsorptionBPerMm >= 0.0f && botanicalSss.backlitLobePower >= 0.5f &&
			   botanicalSss.backlitGain >= 0.0f && botanicalSss.wetnessSpecularScale >= 0.0f &&
			   botanicalSss.charDarkeningMax >= 0.0f && botanicalSss.charDarkeningMax <= 1.0f &&
			   firePropagation.ambientTempK >= 150.0f &&
			   firePropagation.ignitionTempK > firePropagation.ambientTempK &&
			   firePropagation.combustionTempK > firePropagation.ignitionTempK &&
			   firePropagation.spreadRateMps >= 0.0f && firePropagation.moistureExtinction01 > 0.0f &&
			   firePropagation.moistureExtinction01 <= 1.0f && firePropagation.windSlopeCoeff >= 0.0f &&
			   firePropagation.heatReleaseRateKPerS >= 0.0f && firePropagation.fuelBurnRatePerS >= 0.0f &&
			   firePropagation.coolingRatePerS >= 0.0f && firePropagation.rainQuenchScale >= 0.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<FoliageAndVegetationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		FoliageAndVegetationConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.deterministicSeed = r.requireUintAtLeast( "deterministic_seed", 1u );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		r.requireObject( "budgets", [&]( engine::core::ConfigReader& b ) {
			// Lower-bounded checks allow upward project/asset overrides with zero arbitrary policy caps.
			cfg.budgets.maxFoliageInstances = b.requireUintAtLeast( "max_foliage_instances", 1u );
			cfg.budgets.maxPivotNodes = b.requireUintAtLeast( "max_pivot_nodes", 1u );
			cfg.budgets.maxEvaluatedVertices = b.requireUintAtLeast( "max_evaluated_vertices", 1u );
			cfg.budgets.trampleGridDim = b.requireUintAtLeast( "trample_grid_dim", 4u, 4096u );
			if ( b.ok() && static_cast<uint64_t>( cfg.budgets.trampleGridDim ) *
								   static_cast<uint64_t>( cfg.budgets.trampleGridDim ) >
							   ( 1ull << 24u ) ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "trample_grid_dim",
						"trample_grid_dim^2 exceeds 16M safe 32-bit cell bound" );
			}
			cfg.budgets.maxTrampleStampers = b.requireUintAtLeast( "max_trample_stampers", 1u );
			cfg.budgets.maxColliderBudget = b.requireUintAtLeast( "max_collider_budget", 1u );
			cfg.budgets.windHarmonicOctaves = b.requireUint( "wind_harmonic_octaves", 1u, 16u );
			cfg.budgets.maxVramBudgetBytes = b.requireUintAtLeast( "max_vram_budget_bytes", 65536u );
		} );

		r.requireObject( "trample_and_blast", [&]( engine::core::ConfigReader& tb ) {
			cfg.trampleAndBlast.gridSpanM = tb.requireFloatAtLeast( "grid_span_m", 0.5f );
			cfg.trampleAndBlast.springStiffnessK = tb.requireFloatAtLeast( "spring_stiffness_k", 0.01f );
			cfg.trampleAndBlast.springDampingC = tb.requireFloatAtLeast( "spring_damping_c", 0.0f );
			cfg.trampleAndBlast.permanentCrushFraction =
				tb.requireFloat( "permanent_crush_fraction", 0.0f, 1.0f );
			cfg.trampleAndBlast.blastFlatteningGain = tb.requireFloatAtLeast( "blast_flattening_gain", 0.0f );
		} );

		r.requireObject( "wind_and_snow", [&]( engine::core::ConfigReader& ws ) {
			cfg.windAndSnow.gustFrequencyHz = ws.requireFloatAtLeast( "gust_frequency_hz", 0.01f );
			cfg.windAndSnow.gustStrength = ws.requireFloatAtLeast( "gust_strength", 0.0f );
			cfg.windAndSnow.windDragScale = ws.requireFloatAtLeast( "wind_drag_scale", 0.0f );
			cfg.windAndSnow.leafFlutterFreqHz = ws.requireFloatAtLeast( "leaf_flutter_freq_hz", 0.05f );
			cfg.windAndSnow.leafFlutterAmpRad = ws.requireFloat( "leaf_flutter_amp_rad", 0.0f, 1.5f );
			cfg.windAndSnow.vortexPullScale = ws.requireFloatAtLeast( "vortex_pull_scale", 0.0f );
			cfg.windAndSnow.snowDroopStiffnessScale =
				ws.requireFloatAtLeast( "snow_droop_stiffness_scale", 0.01f );
			cfg.windAndSnow.snowMaxDroopRad = ws.requireFloat( "snow_max_droop_rad", 0.01f, 1.55f );
			cfg.windAndSnow.snowGravityMps2 = ws.requireFloat( "snow_gravity_mps2", 0.0f, 100.0f );
		} );

		r.requireObject( "lod_and_impostor", [&]( engine::core::ConfigReader& lod ) {
			cfg.lodAndImpostor.impostorStartDistanceM =
				lod.requireFloatAtLeast( "impostor_start_distance_m", 0.5f );
			cfg.lodAndImpostor.impostorFullDistanceM =
				lod.requireFloatAtLeast( "impostor_full_distance_m", 1.0f );
			cfg.lodAndImpostor.cullDistanceM = lod.requireFloatAtLeast( "cull_distance_m", 2.0f );
			cfg.lodAndImpostor.cullFadeWidthM = lod.requireFloatAtLeast( "cull_fade_width_m", 0.1f );
			if ( lod.ok() && !( cfg.lodAndImpostor.impostorStartDistanceM <
									cfg.lodAndImpostor.impostorFullDistanceM &&
								cfg.lodAndImpostor.impostorFullDistanceM < cfg.lodAndImpostor.cullDistanceM ) ) {
				lod.fail( engine::core::ConfigErrorCode::RangeViolation, "impostor_full_distance_m",
						  "LOD distances must satisfy impostor_start_distance_m < impostor_full_distance_m < "
						  "cull_distance_m" );
			}
			if ( lod.ok() &&
				 cfg.lodAndImpostor.cullFadeWidthM >
					 ( cfg.lodAndImpostor.cullDistanceM - cfg.lodAndImpostor.impostorStartDistanceM ) ) {
				lod.fail( engine::core::ConfigErrorCode::RangeViolation, "cull_fade_width_m",
						  "cull_fade_width_m must not exceed (cull_distance_m - impostor_start_distance_m)" );
			}
		} );

		r.requireObject( "botanical_sss", [&]( engine::core::ConfigReader& sss ) {
			cfg.botanicalSss.chlorophyllAbsorptionRPerMm =
				sss.requireFloatAtLeast( "chlorophyll_absorption_r_per_mm", 0.0f );
			cfg.botanicalSss.chlorophyllAbsorptionGPerMm =
				sss.requireFloatAtLeast( "chlorophyll_absorption_g_per_mm", 0.0f );
			cfg.botanicalSss.chlorophyllAbsorptionBPerMm =
				sss.requireFloatAtLeast( "chlorophyll_absorption_b_per_mm", 0.0f );
			cfg.botanicalSss.backlitLobePower = sss.requireFloat( "backlit_lobe_power", 0.5f, 64.0f );
			cfg.botanicalSss.backlitGain = sss.requireFloatAtLeast( "backlit_gain", 0.0f );
			cfg.botanicalSss.wetnessSpecularScale = sss.requireFloatAtLeast( "wetness_specular_scale", 0.0f );
			cfg.botanicalSss.charDarkeningMax = sss.requireFloat( "char_darkening_max", 0.0f, 1.0f );
		} );

		r.requireObject( "fire_propagation", [&]( engine::core::ConfigReader& fire ) {
			cfg.firePropagation.ignitionTempK = fire.requireFloatAtLeast( "ignition_temp_k", 250.0f );
			cfg.firePropagation.spreadRateMps = fire.requireFloatAtLeast( "spread_rate_mps", 0.0f );
			cfg.firePropagation.moistureExtinction01 =
				fire.requireFloat( "moisture_extinction_01", 0.05f, 1.0f );
			cfg.firePropagation.windSlopeCoeff = fire.requireFloatAtLeast( "wind_slope_coeff", 0.0f );
			cfg.firePropagation.combustionTempK = fire.requireFloatAtLeast( "combustion_temp_k", 300.0f );
			cfg.firePropagation.heatReleaseRateKPerS =
				fire.requireFloatAtLeast( "heat_release_rate_k_per_s", 0.0f );
			cfg.firePropagation.fuelBurnRatePerS = fire.requireFloatAtLeast( "fuel_burn_rate_per_s", 0.0f );
			cfg.firePropagation.coolingRatePerS = fire.requireFloatAtLeast( "cooling_rate_per_s", 0.0f );
			cfg.firePropagation.rainQuenchScale = fire.requireFloatAtLeast( "rain_quench_scale", 0.0f );
			cfg.firePropagation.ambientTempK = fire.requireFloat( "ambient_temp_k", 150.0f, 380.0f );
			if ( fire.ok() && cfg.firePropagation.ignitionTempK <= cfg.firePropagation.ambientTempK ) {
				fire.fail( engine::core::ConfigErrorCode::RangeViolation, "ignition_temp_k",
						   "ignition_temp_k must be strictly greater than ambient_temp_k" );
			}
			if ( fire.ok() && cfg.firePropagation.combustionTempK <= cfg.firePropagation.ignitionTempK ) {
				fire.fail( engine::core::ConfigErrorCode::RangeViolation, "combustion_temp_k",
						   "combustion_temp_k must be strictly greater than ignition_temp_k" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FoliageAndVegetationConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<FoliageAndVegetationConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"cross-field FoliageAndVegetationConfig invariant violated",
			} );
		}
		return engine::core::configOk<FoliageAndVegetationConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FoliageAndVegetationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FoliageAndVegetationConfig>( "World/Foliage/FoliageAndVegetationEngine" );
	}
};

static_assert( std::is_trivially_copyable_v<FoliageAndVegetationConfig> );

// ============================================================================
// PhysicalFieldBus Conversion Helpers
// ============================================================================

[[nodiscard]] inline TrampleStamperGpu
stamperFromPressureImpulse( const engine::core::fields::PressureImpulseEventGpu& ev, float blastRadiusM,
							float peakTempK = kFoliageAmbientTempKelvin ) noexcept {
	const float overpressureKPa = std::max( ev.overpressurePa, 0.0f ) * 0.001f;
	const float impulseNorm = std::min( overpressureKPa * 0.25f, 100.0f );
	uint32_t flags = kStamperFlagActive | kStamperFlagBlastWave | kStamperFlagPermanentCrush;
	if ( peakTempK > kFoliageAmbientTempKelvin + 10.0f ) {
		flags |= kStamperFlagHeatSource;
	}
	return makeTrampleStamper( ev.worldX, ev.worldY, ev.worldZ, std::max( blastRadiusM, 0.25f ),
							   ev.impulseDirX * 8.0f, ev.impulseDirY * 8.0f, 0.0f, impulseNorm, peakTempK,
							   flags );
}

// ============================================================================
// FoliageAndVegetationSystem — Host C++20 Deterministic Solver
//   - Zero-cost disabled path (0 allocations, 0 simulation work when disabled)
//   - Zero steady-state heap allocations when enabled
//   - Exact CPU <-> Metal 3.1 parity via shared single-source-of-truth kernels
// ============================================================================
class FoliageAndVegetationSystem {
	FoliageAndVegetationConfig cfg_{};
	bool initialized_ = false;
	uint32_t activeGridIdx_ = 0u;

	float timeSec_ = 0.0f;
	float windX_ = 0.0f;
	float windY_ = 0.0f;
	float windZ_ = 0.0f;
	float gustFrequencyHz_ = 0.65f;
	float gustStrength_ = 0.45f;
	float vortexCenterX_ = 0.0f;
	float vortexCenterY_ = 0.0f;
	float vortexCenterZ_ = 0.0f;
	float vortexStrength_ = 0.0f;
	float vortexRadiusM_ = 12.0f;
	float gridOriginX_ = -32.0f;
	float gridOriginY_ = -32.0f;
	float sunDirX_ = 0.0f;
	float sunDirY_ = 0.70710678f;
	float sunDirZ_ = 0.70710678f;
	float sunIntensity_ = 1.0f;
	float cameraPosX_ = 0.0f;
	float cameraPosY_ = -10.0f;
	float cameraPosZ_ = 2.0f;
	float ambientTempK_ = kFoliageAmbientTempKelvin;
	float ambientMoisture01_ = 0.35f;
	float rainRateMmHr_ = 0.0f;
	uint32_t featureFlags_ = kFoliageUniformFlagAll;

	struct ColliderCandidate {
		float distanceM = 0.0f;
		uint32_t index = 0u;
	};

	// Pre-allocated steady-state pools (0 heap allocations after init()).
	std::array<std::vector<TrampleCellGpu>, 2> trampleCells_{};
	std::array<std::vector<FoliageFireEnvCellGpu>, 2> fireEnvCells_{};
	std::vector<TrampleStamperGpu> stampers_{};
	std::vector<FoliageInstanceGpu> instances_{};
	std::vector<PivotHierarchyNodeGpu> pivotNodes_{};
	std::vector<PivotVertexInputGpu> vertices_{};
	std::vector<PivotVertexOutputGpu> vertexOutputs_{};
	std::vector<BotanicalShadingSample> shadingSamples_{};
	std::vector<OctahedralImpostorSampleGpu> impostorSamples_{};
	std::vector<uint32_t> activeColliderIndices_{};
	std::vector<ColliderCandidate> colliderCandidates_{};
	uint64_t stamperOverflowCount_ = 0ull;
	uint64_t colliderOverflowCount_ = 0ull;

	void releaseAllPools() noexcept {
		for ( auto& g : trampleCells_ ) {
			std::vector<TrampleCellGpu>{}.swap( g );
		}
		for ( auto& f : fireEnvCells_ ) {
			std::vector<FoliageFireEnvCellGpu>{}.swap( f );
		}
		std::vector<TrampleStamperGpu>{}.swap( stampers_ );
		std::vector<FoliageInstanceGpu>{}.swap( instances_ );
		std::vector<PivotHierarchyNodeGpu>{}.swap( pivotNodes_ );
		std::vector<PivotVertexInputGpu>{}.swap( vertices_ );
		std::vector<PivotVertexOutputGpu>{}.swap( vertexOutputs_ );
		std::vector<BotanicalShadingSample>{}.swap( shadingSamples_ );
		std::vector<OctahedralImpostorSampleGpu>{}.swap( impostorSamples_ );
		std::vector<uint32_t>{}.swap( activeColliderIndices_ );
		std::vector<ColliderCandidate>{}.swap( colliderCandidates_ );
		stamperOverflowCount_ = 0ull;
		colliderOverflowCount_ = 0ull;
	}

public:
	FoliageAndVegetationSystem() noexcept = default;

	void init( const FoliageAndVegetationConfig& cfg ) {
		cfg_ = cfg;
		activeGridIdx_ = 0u;
		timeSec_ = 0.0f;
		windX_ = 0.0f;
		windY_ = 0.0f;
		windZ_ = 0.0f;
		vortexCenterX_ = 0.0f;
		vortexCenterY_ = 0.0f;
		vortexCenterZ_ = 0.0f;
		vortexStrength_ = 0.0f;
		vortexRadiusM_ = 12.0f;
		rainRateMmHr_ = 0.0f;
		stamperOverflowCount_ = 0ull;
		colliderOverflowCount_ = 0ull;

		if ( !cfg_.enabled ) {
			releaseAllPools();
			featureFlags_ = kFoliageUniformFlagNone;
			initialized_ = true;
			return;
		}
		if ( !cfg_.isValid() ) {
			throw std::invalid_argument( "FoliageAndVegetationSystem::init received invalid config" );
		}

		// Warm up the shared worker team once at init so steady-state parallel steps never allocate lazily.
		(void)engine::core::allCoreTeam();

		gustFrequencyHz_ = cfg_.windAndSnow.gustFrequencyHz;
		gustStrength_ = cfg_.windAndSnow.gustStrength;
		gridOriginX_ = -0.5f * cfg_.trampleAndBlast.gridSpanM;
		gridOriginY_ = -0.5f * cfg_.trampleAndBlast.gridSpanM;
		ambientTempK_ = cfg_.firePropagation.ambientTempK;
		ambientMoisture01_ = 0.35f;
		featureFlags_ = kFoliageUniformFlagAll;

		const size_t gridCount =
			static_cast<size_t>( cfg_.budgets.trampleGridDim ) * static_cast<size_t>( cfg_.budgets.trampleGridDim );
		const TrampleCellGpu defaultCell = makeDefaultTrampleCell( ambientTempK_, 0.0f );
		const FoliageFireEnvCellGpu defaultEnv = makeDefaultFireEnvCell( ambientMoisture01_, 1.0f );

		trampleCells_[0].assign( gridCount, defaultCell );
		trampleCells_[1].assign( gridCount, defaultCell );
		fireEnvCells_[0].assign( gridCount, defaultEnv );
		fireEnvCells_[1].assign( gridCount, defaultEnv );

		stampers_.clear();
		stampers_.reserve( cfg_.budgets.maxTrampleStampers );
		instances_.clear();
		instances_.reserve( cfg_.budgets.maxFoliageInstances );
		pivotNodes_.clear();
		pivotNodes_.reserve( cfg_.budgets.maxPivotNodes );
		vertices_.clear();
		vertices_.reserve( cfg_.budgets.maxEvaluatedVertices );
		vertexOutputs_.clear();
		vertexOutputs_.reserve( cfg_.budgets.maxEvaluatedVertices );
		shadingSamples_.clear();
		shadingSamples_.reserve( cfg_.budgets.maxFoliageInstances );
		impostorSamples_.clear();
		impostorSamples_.reserve( cfg_.budgets.maxFoliageInstances );
		activeColliderIndices_.clear();
		activeColliderIndices_.reserve( cfg_.budgets.maxColliderBudget );
		colliderCandidates_.clear();
		colliderCandidates_.reserve( cfg_.budgets.maxFoliageInstances );

		initialized_ = true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const FoliageAndVegetationConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] float timeSec() const noexcept { return timeSec_; }
	[[nodiscard]] uint32_t gridDim() const noexcept { return isEnabled() ? cfg_.budgets.trampleGridDim : 0u; }
	[[nodiscard]] uint64_t stamperOverflowCount() const noexcept { return stamperOverflowCount_; }
	[[nodiscard]] uint64_t colliderOverflowCount() const noexcept { return colliderOverflowCount_; }

	[[nodiscard]] size_t cpuAllocatedBytes() const noexcept {
		if ( !isEnabled() ) {
			return 0u;
		}
		return ( trampleCells_[0].capacity() + trampleCells_[1].capacity() ) * sizeof( TrampleCellGpu ) +
			   ( fireEnvCells_[0].capacity() + fireEnvCells_[1].capacity() ) * sizeof( FoliageFireEnvCellGpu ) +
			   stampers_.capacity() * sizeof( TrampleStamperGpu ) +
			   instances_.capacity() * sizeof( FoliageInstanceGpu ) +
			   pivotNodes_.capacity() * sizeof( PivotHierarchyNodeGpu ) +
			   vertices_.capacity() * sizeof( PivotVertexInputGpu ) +
			   vertexOutputs_.capacity() * sizeof( PivotVertexOutputGpu ) +
			   shadingSamples_.capacity() * sizeof( BotanicalShadingSample ) +
			   impostorSamples_.capacity() * sizeof( OctahedralImpostorSampleGpu ) +
			   activeColliderIndices_.capacity() * sizeof( uint32_t ) +
			   colliderCandidates_.capacity() * sizeof( ColliderCandidate );
	}

	// Environment & forcing mutators (0 allocations).
	void setTimeSec( float t ) noexcept { timeSec_ = std::isfinite( t ) ? std::max( 0.0f, t ) : 0.0f; }
	void setFeatureFlags( uint32_t flags ) noexcept { featureFlags_ = flags; }
	void setWind( float vx, float vy, float vz = 0.0f ) noexcept {
		windX_ = fv_detail::fvFiniteOr( vx, 0.0f );
		windY_ = fv_detail::fvFiniteOr( vy, 0.0f );
		windZ_ = fv_detail::fvFiniteOr( vz, 0.0f );
	}
	void setGust( float freqHz, float strength ) noexcept {
		gustFrequencyHz_ = std::max( 0.01f, fv_detail::fvFiniteOr( freqHz, cfg_.windAndSnow.gustFrequencyHz ) );
		gustStrength_ = std::max( 0.0f, fv_detail::fvFiniteOr( strength, cfg_.windAndSnow.gustStrength ) );
	}
	void setVortex( float cx, float cy, float cz, float strength, float radiusM ) noexcept {
		vortexCenterX_ = fv_detail::fvFiniteOr( cx, 0.0f );
		vortexCenterY_ = fv_detail::fvFiniteOr( cy, 0.0f );
		vortexCenterZ_ = fv_detail::fvFiniteOr( cz, 0.0f );
		vortexStrength_ = std::max( 0.0f, fv_detail::fvFiniteOr( strength, 0.0f ) );
		vortexRadiusM_ = std::max( 0.1f, fv_detail::fvFiniteOr( radiusM, 12.0f ) );
	}
	void setSun( float dx, float dy, float dz, float intensity = 1.0f ) noexcept {
		sunDirX_ = fv_detail::fvFiniteOr( dx, 0.0f );
		sunDirY_ = fv_detail::fvFiniteOr( dy, 0.70710678f );
		sunDirZ_ = fv_detail::fvFiniteOr( dz, 0.70710678f );
		fv_detail::fvNormalize3( sunDirX_, sunDirY_, sunDirZ_, 0.0f, 0.0f, 1.0f );
		sunIntensity_ = std::max( 0.0f, fv_detail::fvFiniteOr( intensity, 1.0f ) );
	}
	void setCamera( float x, float y, float z ) noexcept {
		cameraPosX_ = fv_detail::fvFiniteOr( x, 0.0f );
		cameraPosY_ = fv_detail::fvFiniteOr( y, -10.0f );
		cameraPosZ_ = fv_detail::fvFiniteOr( z, 2.0f );
	}
	void setWeather( float ambientTempK, float ambientMoisture01, float rainRateMmHr ) noexcept {
		ambientTempK_ = std::clamp( fv_detail::fvFiniteOr( ambientTempK, kFoliageAmbientTempKelvin ), 150.0f, 400.0f );
		ambientMoisture01_ = fv_detail::fvSaturate( fv_detail::fvFiniteOr( ambientMoisture01, 0.35f ) );
		rainRateMmHr_ = std::max( 0.0f, fv_detail::fvFiniteOr( rainRateMmHr, 0.0f ) );
	}
	void setGridOrigin( float originX, float originY ) noexcept {
		gridOriginX_ = fv_detail::fvFiniteOr( originX, 0.0f );
		gridOriginY_ = fv_detail::fvFiniteOr( originY, 0.0f );
	}

	void applyFieldBusSamples( const engine::core::fields::VelocityPressureSample& vp,
							   const engine::core::fields::ThermalSample& th ) noexcept {
		setWind( vp.velX, vp.velY, vp.velZ );
		setWeather( th.temperatureK, th.relativeHumidity01, th.rainRateMmHr );
	}

	// Grid cell setup & reset helpers (0 allocations).
	void resetGrid( float moisture01, float snowDepthM = 0.0f ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const TrampleCellGpu c = makeDefaultTrampleCell( ambientTempK_, snowDepthM );
		const FoliageFireEnvCellGpu e = makeDefaultFireEnvCell( moisture01, 1.0f );
		for ( uint32_t b = 0u; b < 2u; ++b ) {
			std::fill( trampleCells_[b].begin(), trampleCells_[b].end(), c );
			std::fill( fireEnvCells_[b].begin(), fireEnvCells_[b].end(), e );
		}
		activeGridIdx_ = 0u;
	}

	void setCellMoisture( uint32_t cx, uint32_t cy, float moisture01 ) noexcept {
		if ( !isEnabled() || cx >= cfg_.budgets.trampleGridDim || cy >= cfg_.budgets.trampleGridDim ) {
			return;
		}
		const uint32_t idx = fv_detail::fvGridIndex( cx, cy, cfg_.budgets.trampleGridDim );
		fireEnvCells_[activeGridIdx_][idx].moisture01 = fv_detail::fvSaturate( moisture01 );
	}

	void setCellSnowDepth( uint32_t cx, uint32_t cy, float snowDepthM ) noexcept {
		if ( !isEnabled() || cx >= cfg_.budgets.trampleGridDim || cy >= cfg_.budgets.trampleGridDim ) {
			return;
		}
		const uint32_t idx = fv_detail::fvGridIndex( cx, cy, cfg_.budgets.trampleGridDim );
		trampleCells_[activeGridIdx_][idx].snowDepthM = std::max( 0.0f, snowDepthM );
	}

	void igniteCell( uint32_t cx, uint32_t cy, float tempK ) noexcept {
		if ( !isEnabled() || cx >= cfg_.budgets.trampleGridDim || cy >= cfg_.budgets.trampleGridDim ) {
			return;
		}
		const uint32_t idx = fv_detail::fvGridIndex( cx, cy, cfg_.budgets.trampleGridDim );
		trampleCells_[activeGridIdx_][idx].temperatureK =
			std::max( trampleCells_[activeGridIdx_][idx].temperatureK, tempK );
	}

	[[nodiscard]] std::pair<float, float> cellWorldCenterXY( uint32_t cx, uint32_t cy ) const noexcept {
		const float cellSizeM =
			cfg_.budgets.trampleGridDim > 0u
				? ( cfg_.trampleAndBlast.gridSpanM / static_cast<float>( cfg_.budgets.trampleGridDim ) )
				: 1.0f;
		return { gridOriginX_ + ( static_cast<float>( cx ) + 0.5f ) * cellSizeM,
				 gridOriginY_ + ( static_cast<float>( cy ) + 0.5f ) * cellSizeM };
	}

	// Dynamic entity registration (strictly bounded by config budgets -> 0 steady-state allocs).
	void clearStampers() noexcept {
		stampers_.clear();
		stamperOverflowCount_ = 0ull;
	}
	[[nodiscard]] bool pushStamper( const TrampleStamperGpu& s ) noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		if ( stampers_.size() >= cfg_.budgets.maxTrampleStampers ) {
			++stamperOverflowCount_;
			return false;
		}
		stampers_.push_back( s );
		return true;
	}

	void clearInstances() noexcept {
		instances_.clear();
		shadingSamples_.clear();
		impostorSamples_.clear();
		activeColliderIndices_.clear();
		colliderCandidates_.clear();
		colliderOverflowCount_ = 0ull;
	}
	[[nodiscard]] bool addInstance( const FoliageInstanceGpu& inst ) noexcept {
		if ( !isEnabled() || instances_.size() >= cfg_.budgets.maxFoliageInstances ) {
			return false;
		}
		instances_.push_back( inst );
		return true;
	}
	[[nodiscard]] FoliageInstanceGpu* mutableInstance( uint32_t idx ) noexcept {
		return ( isEnabled() && idx < instances_.size() ) ? &instances_[idx] : nullptr;
	}

	void clearPivotNodes() noexcept { pivotNodes_.clear(); }
	[[nodiscard]] bool addPivotNode( const PivotHierarchyNodeGpu& node ) noexcept {
		if ( !isEnabled() || pivotNodes_.size() >= cfg_.budgets.maxPivotNodes ) {
			return false;
		}
		pivotNodes_.push_back( node );
		return true;
	}

	void clearVertices() noexcept {
		vertices_.clear();
		vertexOutputs_.clear();
	}
	[[nodiscard]] bool addVertex( const PivotVertexInputGpu& v ) noexcept {
		if ( !isEnabled() || vertices_.size() >= cfg_.budgets.maxEvaluatedVertices ) {
			return false;
		}
		vertices_.push_back( v );
		return true;
	}

	// Uniform & PhysicsParams builders.
	[[nodiscard]] FoliageUniforms buildUniforms( float dtSec ) const noexcept {
		FoliageUniforms u{};
		u.dt = std::max( 0.0f, fv_detail::fvFiniteOr( dtSec, 0.0f ) );
		u.timeSec = timeSec_;
		u.windX = windX_;
		u.windY = windY_;
		u.windZ = windZ_;
		u.gustFrequencyHz = gustFrequencyHz_;
		u.gustStrength = gustStrength_;
		u.vortexCenterX = vortexCenterX_;
		u.vortexCenterY = vortexCenterY_;
		u.vortexCenterZ = vortexCenterZ_;
		u.vortexStrength = vortexStrength_;
		u.vortexRadiusM = vortexRadiusM_;
		u.gridOriginX = gridOriginX_;
		u.gridOriginY = gridOriginY_;
		u.gridSpanM = cfg_.trampleAndBlast.gridSpanM;
		u.gridDim = isEnabled() ? cfg_.budgets.trampleGridDim : 0u;
		u.instanceCount = static_cast<uint32_t>( instances_.size() );
		u.stamperCount = static_cast<uint32_t>( stampers_.size() );
		u.pivotNodeCount = static_cast<uint32_t>( pivotNodes_.size() );
		u.vertexCount = static_cast<uint32_t>( vertices_.size() );
		u.sunDirX = sunDirX_;
		u.sunDirY = sunDirY_;
		u.sunDirZ = sunDirZ_;
		u.sunIntensity = sunIntensity_;
		u.cameraPosX = cameraPosX_;
		u.cameraPosY = cameraPosY_;
		u.cameraPosZ = cameraPosZ_;
		u.ambientTempK = ambientTempK_;
		u.ambientMoisture01 = ambientMoisture01_;
		u.rainRateMmHr = rainRateMmHr_;
		u.snowGravityMps2 = cfg_.windAndSnow.snowGravityMps2;
		u.windOctaves = cfg_.budgets.windHarmonicOctaves;
		u.lodImpostorStartM = cfg_.lodAndImpostor.impostorStartDistanceM;
		u.lodImpostorFullM = cfg_.lodAndImpostor.impostorFullDistanceM;
		u.lodCullDistanceM = cfg_.lodAndImpostor.cullDistanceM;
		u.trampleSpringK = cfg_.trampleAndBlast.springStiffnessK;
		u.trampleSpringDamp = cfg_.trampleAndBlast.springDampingC;
		u.fireIgnitionTempK = cfg_.firePropagation.ignitionTempK;
		u.fireSpreadRateMps = cfg_.firePropagation.spreadRateMps;
		u.flags = isEnabled() ? ( featureFlags_ | kFoliageUniformFlagEnabled ) : kFoliageUniformFlagNone;
		return u;
	}

	[[nodiscard]] FoliagePhysicsParams buildPhysicsParams() const noexcept {
		FoliagePhysicsParams p{};
		p.snowDroopStiffnessScale = cfg_.windAndSnow.snowDroopStiffnessScale;
		p.snowMaxDroopRad = cfg_.windAndSnow.snowMaxDroopRad;
		p.windDragScale = cfg_.windAndSnow.windDragScale;
		p.leafFlutterFreqHz = cfg_.windAndSnow.leafFlutterFreqHz;
		p.leafFlutterAmpRad = cfg_.windAndSnow.leafFlutterAmpRad;
		p.vortexPullScale = cfg_.windAndSnow.vortexPullScale;
		p.tramplePermanentCrushFrac = cfg_.trampleAndBlast.permanentCrushFraction;
		p.trampleBlastFlatteningGain = cfg_.trampleAndBlast.blastFlatteningGain;
		p.fireMoistureExtinction = cfg_.firePropagation.moistureExtinction01;
		p.fireWindSlopeCoeff = cfg_.firePropagation.windSlopeCoeff;
		p.fireCombustionTempK = cfg_.firePropagation.combustionTempK;
		p.fireHeatReleaseRateKPerS = cfg_.firePropagation.heatReleaseRateKPerS;
		p.fireFuelBurnRatePerS = cfg_.firePropagation.fuelBurnRatePerS;
		p.fireCoolingRatePerS = cfg_.firePropagation.coolingRatePerS;
		p.fireRainQuenchScale = cfg_.firePropagation.rainQuenchScale;
		p.sssAbsorptionR = cfg_.botanicalSss.chlorophyllAbsorptionRPerMm;
		p.sssAbsorptionG = cfg_.botanicalSss.chlorophyllAbsorptionGPerMm;
		p.sssAbsorptionB = cfg_.botanicalSss.chlorophyllAbsorptionBPerMm;
		p.sssBacklitPower = cfg_.botanicalSss.backlitLobePower;
		p.sssBacklitGain = cfg_.botanicalSss.backlitGain;
		p.wetnessSpecularScale = cfg_.botanicalSss.wetnessSpecularScale;
		p.charDarkeningMax = cfg_.botanicalSss.charDarkeningMax;
		p.lodFadeWidthM = cfg_.lodAndImpostor.cullFadeWidthM;
		p.maxColliderBudget = cfg_.budgets.maxColliderBudget;
		return p;
	}

	// Computes the exact substep count needed so every substep stays <= maxSubstepSec
	// without dilating simulated physical time at low frame rates (e.g. 10 Hz).
	[[nodiscard]] static uint32_t computeSubstepCount( float dtSec,
													   float maxSubstepSec = kFoliageMaxSubstepSec ) noexcept {
		if ( !( dtSec > 0.0f ) || !std::isfinite( dtSec ) ) {
			return 0u;
		}
		const float limit = ( std::isfinite( maxSubstepSec ) && maxSubstepSec > kFoliageEpsilon )
								? maxSubstepSec
								: kFoliageMaxSubstepSec;
		if ( dtSec <= limit ) {
			return 1u;
		}
		const double raw = std::ceil( static_cast<double>( dtSec ) / static_cast<double>( limit ) );
		return static_cast<uint32_t>( std::clamp( raw, 1.0, 1024.0 ) );
	}

	// Pass 0 CPU: matches Metal `foliageStepTrampleAndFire` identically (0 allocs).
	// Substeps dtSec into equal chunks <= kFoliageMaxSubstepSec advancing timeSec_ per substep.
	void stepTrampleAndFireCpu( float dtSec ) noexcept {
		if ( !isEnabled() || !( dtSec > 0.0f ) || !std::isfinite( dtSec ) ) {
			return;
		}
		const uint32_t substeps = computeSubstepCount( dtSec );
		const float subDt = dtSec / static_cast<float>( substeps );
		const FoliagePhysicsParams p = buildPhysicsParams();
		const uint32_t dim = cfg_.budgets.trampleGridDim;
		const TrampleStamperGpu* stampPtr = stampers_.empty() ? nullptr : stampers_.data();

		for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
			const FoliageUniforms u = buildUniforms( subDt );
			const uint32_t src = activeGridIdx_;
			const uint32_t dst = 1u - activeGridIdx_;

			const TrampleCellGpu* inCells = trampleCells_[src].data();
			const FoliageFireEnvCellGpu* inEnv = fireEnvCells_[src].data();
			TrampleCellGpu* outCells = trampleCells_[dst].data();
			FoliageFireEnvCellGpu* outEnv = fireEnvCells_[dst].data();

			const size_t totalCells = static_cast<size_t>( dim ) * static_cast<size_t>( dim );
			if ( totalCells >= 1024u ) {
				engine::core::allCoreTeam().parallelForRangesDynamic(
					static_cast<size_t>( dim ), 4u, [&]( size_t yBegin, size_t yEnd, uint32_t ) noexcept {
						for ( size_t cy = yBegin; cy < yEnd; ++cy ) {
							const uint32_t ucy = static_cast<uint32_t>( cy );
							for ( uint32_t cx = 0u; cx < dim; ++cx ) {
								const uint32_t idx = fv_detail::fvGridIndex( cx, ucy, dim );
								stepTrampleAndFireCell( cx, ucy, inCells, inEnv, stampPtr, u, p, outCells[idx],
														outEnv[idx] );
							}
						}
					} );
			} else {
				for ( uint32_t cy = 0u; cy < dim; ++cy ) {
					for ( uint32_t cx = 0u; cx < dim; ++cx ) {
						const uint32_t idx = fv_detail::fvGridIndex( cx, cy, dim );
						stepTrampleAndFireCell( cx, cy, inCells, inEnv, stampPtr, u, p, outCells[idx], outEnv[idx] );
					}
				}
			}
			activeGridIdx_ = dst;
			timeSec_ += subDt;
		}
	}

	// Pass 1 CPU: matches Metal `foliageEvalPivotPainterVertices` identically (0 allocs).
	void evaluatePivotVerticesCpu() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const size_t n = vertices_.size();
		vertexOutputs_.resize( n ); // Capacity already reserved in init() -> 0 allocs.
		if ( n == 0u ) {
			return;
		}
		const FoliageUniforms u = buildUniforms( 0.0f );
		const FoliagePhysicsParams p = buildPhysicsParams();
		const PivotHierarchyNodeGpu* nodePtr = pivotNodes_.empty() ? nullptr : pivotNodes_.data();
		const FoliageInstanceGpu* instPtr = instances_.empty() ? nullptr : instances_.data();
		const TrampleCellGpu* tramplePtr =
			trampleCells_[activeGridIdx_].empty() ? nullptr : trampleCells_[activeGridIdx_].data();
		if ( n >= 1024u ) {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				n, 128u, [&]( size_t iBegin, size_t iEnd, uint32_t ) noexcept {
					for ( size_t i = iBegin; i < iEnd; ++i ) {
						vertexOutputs_[i] = evalPivotPainterVertex( vertices_[i], nodePtr, instPtr, u, p, tramplePtr );
					}
				} );
		} else {
			for ( size_t i = 0u; i < n; ++i ) {
				vertexOutputs_[i] = evalPivotPainterVertex( vertices_[i], nodePtr, instPtr, u, p, tramplePtr );
			}
		}
	}

	// Pass 2 CPU: matches Metal `foliageEvalImpostorAndSssBatch` identically (0 allocs).
	// Selects nearest-to-camera colliders (top-K by distance) rather than raw insertion order,
	// and records exact `colliderOverflowCount()` when eligible colliders exceed budget.
	void evaluateImpostorAndSssCpu() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const size_t n = instances_.size();
		shadingSamples_.resize( n );  // Capacity already reserved in init() -> 0 allocs.
		impostorSamples_.resize( n ); // Capacity already reserved in init() -> 0 allocs.
		activeColliderIndices_.clear();
		colliderCandidates_.clear();
		colliderOverflowCount_ = 0ull;
		if ( n == 0u ) {
			return;
		}
		const FoliageUniforms u = buildUniforms( 0.0f );
		const FoliagePhysicsParams p = buildPhysicsParams();
		if ( n >= 1024u ) {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				n, 128u, [&]( size_t iBegin, size_t iEnd, uint32_t ) noexcept {
					for ( size_t i = iBegin; i < iEnd; ++i ) {
						const FoliageInstanceGpu& inst = instances_[i];
						float nx = 0.0f;
						float ny = 0.0f;
						float nz = 1.0f;
						evalDefaultCanopyNormal( inst, u, nx, ny, nz );
						evalBotanicalShadingAndImpostor( inst, nx, ny, nz, u, p, shadingSamples_[i],
														 impostorSamples_[i] );
					}
				} );
		} else {
			for ( size_t i = 0u; i < n; ++i ) {
				const FoliageInstanceGpu& inst = instances_[i];
				float nx = 0.0f;
				float ny = 0.0f;
				float nz = 1.0f;
				evalDefaultCanopyNormal( inst, u, nx, ny, nz );
				evalBotanicalShadingAndImpostor( inst, nx, ny, nz, u, p, shadingSamples_[i], impostorSamples_[i] );
			}
		}

		for ( size_t i = 0u; i < n; ++i ) {
			const FoliageInstanceGpu& inst = instances_[i];
			if ( ( inst.flags & kFoliageInstanceFlagActive ) != 0u &&
				 ( inst.flags & kFoliageInstanceFlagColliderEnabled ) != 0u &&
				 impostorSamples_[i].lodStage == kFoliageLodMesh ) {
				colliderCandidates_.push_back(
					ColliderCandidate{ impostorSamples_[i].distanceM, static_cast<uint32_t>( i ) } );
			}
		}

		const auto nearer = []( const ColliderCandidate& a, const ColliderCandidate& b ) noexcept {
			if ( a.distanceM != b.distanceM ) {
				return a.distanceM < b.distanceM;
			}
			return a.index < b.index;
		};
		const size_t totalEligible = colliderCandidates_.size();
		const size_t budget = cfg_.budgets.maxColliderBudget;
		if ( totalEligible > budget ) {
			colliderOverflowCount_ = static_cast<uint64_t>( totalEligible - budget );
			std::nth_element( colliderCandidates_.begin(),
							  colliderCandidates_.begin() + static_cast<std::ptrdiff_t>( budget ),
							  colliderCandidates_.end(), nearer );
			std::sort( colliderCandidates_.begin(),
					   colliderCandidates_.begin() + static_cast<std::ptrdiff_t>( budget ), nearer );
			for ( size_t k = 0u; k < budget; ++k ) {
				activeColliderIndices_.push_back( colliderCandidates_[k].index );
			}
		} else if ( totalEligible > 0u ) {
			std::sort( colliderCandidates_.begin(), colliderCandidates_.end(), nearer );
			for ( const ColliderCandidate& cand : colliderCandidates_ ) {
				activeColliderIndices_.push_back( cand.index );
			}
		}
	}

	// Read-only views.
	[[nodiscard]] const TrampleCellGpu& cellAt( uint32_t cx, uint32_t cy ) const noexcept {
		const uint32_t idx = fv_detail::fvGridIndex( cx, cy, cfg_.budgets.trampleGridDim );
		return trampleCells_[activeGridIdx_][idx];
	}
	[[nodiscard]] const FoliageFireEnvCellGpu& fireEnvAt( uint32_t cx, uint32_t cy ) const noexcept {
		const uint32_t idx = fv_detail::fvGridIndex( cx, cy, cfg_.budgets.trampleGridDim );
		return fireEnvCells_[activeGridIdx_][idx];
	}
	[[nodiscard]] std::span<const TrampleCellGpu> trampleCells() const noexcept {
		return isEnabled() ? std::span<const TrampleCellGpu>( trampleCells_[activeGridIdx_] )
						   : std::span<const TrampleCellGpu>{};
	}
	[[nodiscard]] std::span<const FoliageFireEnvCellGpu> fireEnvCells() const noexcept {
		return isEnabled() ? std::span<const FoliageFireEnvCellGpu>( fireEnvCells_[activeGridIdx_] )
						   : std::span<const FoliageFireEnvCellGpu>{};
	}
	[[nodiscard]] std::span<const TrampleStamperGpu> stampers() const noexcept { return stampers_; }
	[[nodiscard]] std::span<const FoliageInstanceGpu> instances() const noexcept { return instances_; }
	[[nodiscard]] std::span<const PivotHierarchyNodeGpu> pivotNodes() const noexcept { return pivotNodes_; }
	[[nodiscard]] std::span<const PivotVertexInputGpu> vertices() const noexcept { return vertices_; }
	[[nodiscard]] std::span<const PivotVertexOutputGpu> vertexOutputs() const noexcept { return vertexOutputs_; }
	[[nodiscard]] std::span<const BotanicalShadingSample> shadingSamples() const noexcept {
		return shadingSamples_;
	}
	[[nodiscard]] std::span<const OctahedralImpostorSampleGpu> impostorSamples() const noexcept {
		return impostorSamples_;
	}
	[[nodiscard]] std::span<const uint32_t> activeColliderIndices() const noexcept {
		return activeColliderIndices_;
	}

	[[nodiscard]] bool hasAnyNonFinite() const noexcept {
		if ( !isEnabled() ) {
			return false;
		}
		for ( const TrampleCellGpu& c : trampleCells_[activeGridIdx_] ) {
			if ( !std::isfinite( c.bendDirX ) || !std::isfinite( c.bendDirY ) ||
				 !std::isfinite( c.bendMagnitude01 ) || !std::isfinite( c.crushPermanent01 ) ||
				 !std::isfinite( c.springVelocity ) || !std::isfinite( c.scorchChar01 ) ||
				 !std::isfinite( c.temperatureK ) || !std::isfinite( c.snowDepthM ) ) {
				return true;
			}
		}
		for ( const FoliageFireEnvCellGpu& f : fireEnvCells_[activeGridIdx_] ) {
			if ( !std::isfinite( f.moisture01 ) || !std::isfinite( f.fuelRemaining01 ) ||
				 !std::isfinite( f.burnIntensity01 ) ) {
				return true;
			}
		}
		for ( const PivotVertexOutputGpu& v : vertexOutputs_ ) {
			if ( !std::isfinite( v.worldX ) || !std::isfinite( v.worldY ) || !std::isfinite( v.worldZ ) ||
				 !std::isfinite( v.totalDeflectionM ) || !std::isfinite( v.worldNormalX ) ||
				 !std::isfinite( v.worldNormalY ) || !std::isfinite( v.worldNormalZ ) ||
				 !std::isfinite( v.droopAngleRad ) ) {
				return true;
			}
		}
		for ( const BotanicalShadingSample& s : shadingSamples_ ) {
			if ( !std::isfinite( s.directIrradiance ) || !std::isfinite( s.backlitSssR ) ||
				 !std::isfinite( s.backlitSssG ) || !std::isfinite( s.backlitSssB ) ||
				 !std::isfinite( s.wetnessSpecularBoost ) || !std::isfinite( s.charDarkening ) ||
				 !std::isfinite( s.impostorBlendWeight ) || !std::isfinite( s.visibility01 ) ) {
				return true;
			}
		}
		for ( const OctahedralImpostorSampleGpu& o : impostorSamples_ ) {
			if ( !std::isfinite( o.octU ) || !std::isfinite( o.octV ) || !std::isfinite( o.distanceM ) ) {
				return true;
			}
		}
		return false;
	}
};

// ============================================================================
// Metal 3.1 GPU Compute Engine (Strictly Isolated Under __OBJC__ && __APPLE__)
//   - Zero-cost disabled path (0 GPU bytes allocated when cfg.enabled == false)
//   - Pre-allocates UMA shared buffers once in init() (0 steady-state allocs)
//   - Strictly enforces VRAM <= cfg.budgets.maxVramBudgetBytes (< 10 MiB default!)
// ============================================================================
#if defined( __OBJC__ ) && defined( __APPLE__ )

[[nodiscard]] inline std::string loadMergedFoliageMetalSource( const std::filesystem::path& orraRoot ) {
	auto readClean = []( const std::filesystem::path& p ) {
		std::ifstream f( p );
		if ( !f.good() ) {
			throw std::runtime_error( "FoliageAndVegetationEngine: unable to open Metal source " + p.string() );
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
	merged += readClean( orraRoot / "Engine/World/Foliage/FoliageAndVegetationEngine.h" );
	merged += "\n";
	merged += readClean( orraRoot / "Engine/World/Foliage/FoliageAndVegetationEngine.metal" );
	return merged;
}

class FoliageAndVegetationGpuEngine {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pStepTrampleAndFire_ = nil;
	id<MTLComputePipelineState> pEvalPivotVertices_ = nil;
	id<MTLComputePipelineState> pEvalImpostorAndSss_ = nil;

	id<MTLBuffer> bufTrampleCells_[2] = { nil, nil };
	id<MTLBuffer> bufFireEnvCells_[2] = { nil, nil };
	id<MTLBuffer> bufStampers_ = nil;
	id<MTLBuffer> bufInstances_ = nil;
	id<MTLBuffer> bufPivotNodes_ = nil;
	id<MTLBuffer> bufVertexInputs_ = nil;
	id<MTLBuffer> bufVertexOutputs_ = nil;
	id<MTLBuffer> bufShadingSamples_ = nil;
	id<MTLBuffer> bufImpostorSamples_ = nil;

	FoliageAndVegetationConfig cfg_{};
	uint64_t vramBytesAllocated_ = 0ull;
	uint64_t stamperOverflowCount_ = 0ull;
	uint32_t activeGridIdx_ = 0u;
	uint32_t uploadedStampers_ = 0u;
	uint32_t uploadedInstances_ = 0u;
	uint32_t uploadedPivotNodes_ = 0u;
	uint32_t uploadedVertices_ = 0u;
	bool hostReadbackEnabled_ = true;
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
			throw std::runtime_error( err != nil ? err.localizedDescription.UTF8String : fnName );
		}
		return pso;
	}

	// Strictly enforce 32-multiple threadgroups (16x16 = 256 or 8x8 = 64) for full Apple Silicon SIMD occupancy.
	static MTLSize makeThreadgroup2D( id<MTLComputePipelineState> pso ) noexcept {
		const uint32_t side = ( pso != nil && pso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		return MTLSizeMake( side, side, 1u );
	}

	// Strictly enforce 32-multiple 1D threadgroups (128 or 64, never 1x1x1 or partial SIMD).
	static MTLSize makeThreadgroup1D( id<MTLComputePipelineState> pso, uint32_t count ) noexcept {
		const uint32_t maxTg = static_cast<uint32_t>( pso != nil ? pso.maxTotalThreadsPerThreadgroup : 64u );
		const uint32_t simdW = static_cast<uint32_t>( pso != nil && pso.threadExecutionWidth > 0u
														  ? pso.threadExecutionWidth
														  : 32u );
		const uint32_t preferred = ( count >= 128u && maxTg >= 128u ) ? 128u : 64u;
		const uint32_t clamped = std::min<uint32_t>( preferred, maxTg );
		const uint32_t w = std::max<uint32_t>( simdW, ( clamped / simdW ) * simdW );
		return MTLSizeMake( w, 1u, 1u );
	}

public:
	FoliageAndVegetationGpuEngine() noexcept = default;
	FoliageAndVegetationGpuEngine( const FoliageAndVegetationGpuEngine& ) = delete;
	FoliageAndVegetationGpuEngine& operator=( const FoliageAndVegetationGpuEngine& ) = delete;

	void shutdown() noexcept {
		gpu_ = nil;
		queue_ = nil;
		pStepTrampleAndFire_ = nil;
		pEvalPivotVertices_ = nil;
		pEvalImpostorAndSss_ = nil;
		bufTrampleCells_[0] = nil;
		bufTrampleCells_[1] = nil;
		bufFireEnvCells_[0] = nil;
		bufFireEnvCells_[1] = nil;
		bufStampers_ = nil;
		bufInstances_ = nil;
		bufPivotNodes_ = nil;
		bufVertexInputs_ = nil;
		bufVertexOutputs_ = nil;
		bufShadingSamples_ = nil;
		bufImpostorSamples_ = nil;
		vramBytesAllocated_ = 0ull;
		stamperOverflowCount_ = 0ull;
		activeGridIdx_ = 0u;
		uploadedStampers_ = 0u;
		uploadedInstances_ = 0u;
		uploadedPivotNodes_ = 0u;
		uploadedVertices_ = 0u;
		hostReadbackEnabled_ = true;
		initialized_ = false;
	}

	// Pass `enableHostReadback = false` on production GPU-only render paths to place all 10 GPU-resident
	// buffers (static inputs + ping-pong grids + compute outputs) in `MTLResourceStorageModePrivate`.
	// Static GPU-read-only buffers (`bufInstances_`, `bufPivotNodes_`, `bufVertexInputs_`) are always Private.
	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const FoliageAndVegetationConfig& cfg, bool enableHostReadback = true ) {
		shutdown();
		cfg_ = cfg;
		hostReadbackEnabled_ = enableHostReadback;

		// Zero-cost disabled path: allocate 0 GPU resources!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( cfg_.isValid(), "FoliageAndVegetationGpuEngine::init received invalid config" );
		requireOrThrow( dev != nil && q != nil && lib != nil,
						"FoliageAndVegetationGpuEngine::init requires valid Metal device/queue/library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= static_cast<uint64_t>( cfg_.budgets.maxVramBudgetBytes ),
						"FoliageAndVegetationGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pStepTrampleAndFire_ = makePipeline( gpu_, lib, "foliageStepTrampleAndFire" );
		pEvalPivotVertices_ = makePipeline( gpu_, lib, "foliageEvalPivotPainterVertices" );
		pEvalImpostorAndSss_ = makePipeline( gpu_, lib, "foliageEvalImpostorAndSssBatch" );
		requireOrThrow( pStepTrampleAndFire_.maxTotalThreadsPerThreadgroup >= 256u,
						"foliageStepTrampleAndFire requires >= 256 threads per threadgroup (16x16 tiled TG)" );

		const MTLResourceOptions privOpts = MTLResourceStorageModePrivate;
		const MTLResourceOptions stampOpts =
			MTLResourceStorageModeShared | MTLResourceCPUCacheModeWriteCombined;
		const MTLResourceOptions rwOpts =
			enableHostReadback ? MTLResourceStorageModeShared : MTLResourceStorageModePrivate;
		const size_t gridCells = static_cast<size_t>( cfg_.budgets.trampleGridDim ) *
								 static_cast<size_t>( cfg_.budgets.trampleGridDim );
		const size_t trampleBytes = gridCells * sizeof( TrampleCellGpu );
		const size_t fireEnvBytes = gridCells * sizeof( FoliageFireEnvCellGpu );
		const size_t stamperBytes = static_cast<size_t>( cfg_.budgets.maxTrampleStampers ) *
									sizeof( TrampleStamperGpu );
		const size_t instanceBytes = static_cast<size_t>( cfg_.budgets.maxFoliageInstances ) *
									 sizeof( FoliageInstanceGpu );
		const size_t pivotBytes = static_cast<size_t>( cfg_.budgets.maxPivotNodes ) *
								  sizeof( PivotHierarchyNodeGpu );
		const size_t vInBytes = static_cast<size_t>( cfg_.budgets.maxEvaluatedVertices ) *
								sizeof( PivotVertexInputGpu );
		const size_t vOutBytes = static_cast<size_t>( cfg_.budgets.maxEvaluatedVertices ) *
								 sizeof( PivotVertexOutputGpu );
		const size_t shadingBytes = static_cast<size_t>( cfg_.budgets.maxFoliageInstances ) *
									sizeof( BotanicalShadingSample );
		const size_t impostorBytes = static_cast<size_t>( cfg_.budgets.maxFoliageInstances ) *
									 sizeof( OctahedralImpostorSampleGpu );

		bufTrampleCells_[0] = [gpu_ newBufferWithLength:trampleBytes options:rwOpts];
		bufTrampleCells_[1] = [gpu_ newBufferWithLength:trampleBytes options:rwOpts];
		bufFireEnvCells_[0] = [gpu_ newBufferWithLength:fireEnvBytes options:rwOpts];
		bufFireEnvCells_[1] = [gpu_ newBufferWithLength:fireEnvBytes options:rwOpts];
		bufStampers_ = [gpu_ newBufferWithLength:stamperBytes options:stampOpts];
		bufInstances_ = [gpu_ newBufferWithLength:instanceBytes options:privOpts];
		bufPivotNodes_ = [gpu_ newBufferWithLength:pivotBytes options:privOpts];
		bufVertexInputs_ = [gpu_ newBufferWithLength:vInBytes options:privOpts];
		bufVertexOutputs_ = [gpu_ newBufferWithLength:vOutBytes options:rwOpts];
		bufShadingSamples_ = [gpu_ newBufferWithLength:shadingBytes options:rwOpts];
		bufImpostorSamples_ = [gpu_ newBufferWithLength:impostorBytes options:rwOpts];

		if ( bufTrampleCells_[0] == nil || bufTrampleCells_[1] == nil || bufFireEnvCells_[0] == nil ||
			 bufFireEnvCells_[1] == nil || bufStampers_ == nil || bufInstances_ == nil ||
			 bufPivotNodes_ == nil || bufVertexInputs_ == nil || bufVertexOutputs_ == nil ||
			 bufShadingSamples_ == nil || bufImpostorSamples_ == nil ) {
			shutdown();
			throw std::runtime_error( "FoliageAndVegetationGpuEngine MTLBuffer allocation failed" );
		}

		bufTrampleCells_[0].label = @"OrraMetal.Foliage.TrampleCellsA";
		bufTrampleCells_[1].label = @"OrraMetal.Foliage.TrampleCellsB";
		bufFireEnvCells_[0].label = @"OrraMetal.Foliage.FireEnvA";
		bufFireEnvCells_[1].label = @"OrraMetal.Foliage.FireEnvB";
		bufStampers_.label = @"OrraMetal.Foliage.Stampers";
		bufInstances_.label = @"OrraMetal.Foliage.Instances";
		bufPivotNodes_.label = @"OrraMetal.Foliage.PivotNodes";
		bufVertexInputs_.label = @"OrraMetal.Foliage.VertexInputs";
		bufVertexOutputs_.label = @"OrraMetal.Foliage.VertexOutputs";
		bufShadingSamples_.label = @"OrraMetal.Foliage.ShadingSamples";
		bufImpostorSamples_.label = @"OrraMetal.Foliage.ImpostorSamples";

		vramBytesAllocated_ =
			static_cast<uint64_t>( bufTrampleCells_[0].length ) +
			static_cast<uint64_t>( bufTrampleCells_[1].length ) +
			static_cast<uint64_t>( bufFireEnvCells_[0].length ) +
			static_cast<uint64_t>( bufFireEnvCells_[1].length ) +
			static_cast<uint64_t>( bufStampers_.length ) +
			static_cast<uint64_t>( bufInstances_.length ) +
			static_cast<uint64_t>( bufPivotNodes_.length ) +
			static_cast<uint64_t>( bufVertexInputs_.length ) +
			static_cast<uint64_t>( bufVertexOutputs_.length ) +
			static_cast<uint64_t>( bufShadingSamples_.length ) +
			static_cast<uint64_t>( bufImpostorSamples_.length );
		activeGridIdx_ = 0u;
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] bool hostReadbackEnabled() const noexcept { return hostReadbackEnabled_; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] uint64_t stamperOverflowCount() const noexcept { return stamperOverflowCount_; }
	[[nodiscard]] const FoliageAndVegetationConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] id<MTLBuffer> trampleCellsBuffer() const noexcept {
		return isEnabled() ? bufTrampleCells_[activeGridIdx_] : nil;
	}
	[[nodiscard]] id<MTLBuffer> fireEnvCellsBuffer() const noexcept {
		return isEnabled() ? bufFireEnvCells_[activeGridIdx_] : nil;
	}
	[[nodiscard]] id<MTLBuffer> stampersBuffer() const noexcept { return isEnabled() ? bufStampers_ : nil; }
	[[nodiscard]] id<MTLBuffer> vertexOutputsBuffer() const noexcept {
		return isEnabled() ? bufVertexOutputs_ : nil;
	}
	[[nodiscard]] id<MTLBuffer> shadingSamplesBuffer() const noexcept {
		return isEnabled() ? bufShadingSamples_ : nil;
	}
	[[nodiscard]] id<MTLBuffer> impostorSamplesBuffer() const noexcept {
		return isEnabled() ? bufImpostorSamples_ : nil;
	}

	// Pass `externalCmd` to encode Private-buffer blits asynchronously onto the caller's command buffer
	// without stalling the CPU; pass `nil` for synchronous one-shot upload during scene setup/tests.
	bool uploadFromHost( const FoliageAndVegetationSystem& host,
						 id<MTLCommandBuffer> externalCmd = nil ) noexcept {
		if ( !isEnabled() || !host.isEnabled() ) {
			return false;
		}
		const auto cells = host.trampleCells();
		const auto fireEnv = host.fireEnvCells();
		const size_t expectedCells = static_cast<size_t>( cfg_.budgets.trampleGridDim ) *
									 static_cast<size_t>( cfg_.budgets.trampleGridDim );
		const auto st = host.stampers();
		const auto insts = host.instances();
		const auto nodes = host.pivotNodes();
		const auto verts = host.vertices();

		// Atomic pre-flight validation: verify full grid + instance/pivot/vertex/stamper dimensions
		// BEFORE publishing any partial GPU upload state (never mix Forest A's grid with Forest B's trees!).
		if ( host.gridDim() != cfg_.budgets.trampleGridDim || cells.size() != expectedCells ||
			 fireEnv.size() != expectedCells || st.size() > cfg_.budgets.maxTrampleStampers ||
			 insts.size() > cfg_.budgets.maxFoliageInstances || nodes.size() > cfg_.budgets.maxPivotNodes ||
			 verts.size() > cfg_.budgets.maxEvaluatedVertices ) {
			return false;
		}

		auto alignUp256 = []( size_t v ) noexcept -> size_t { return ( v + 255u ) & ~size_t( 255u ); };
		const size_t trampleCopyBytes = expectedCells * sizeof( TrampleCellGpu );
		const size_t fireEnvCopyBytes = expectedCells * sizeof( FoliageFireEnvCellGpu );
		const size_t instCopyBytes = insts.size() * sizeof( FoliageInstanceGpu );
		const size_t pivotCopyBytes = nodes.size() * sizeof( PivotHierarchyNodeGpu );
		const size_t vertCopyBytes = verts.size() * sizeof( PivotVertexInputGpu );

		size_t stagingBytes = 0u;
		size_t offTrample = 0u;
		size_t offFireEnv = 0u;
		size_t offInst = 0u;
		size_t offPivot = 0u;
		size_t offVert = 0u;
		if ( !hostReadbackEnabled_ ) {
			offTrample = stagingBytes;
			stagingBytes = alignUp256( stagingBytes + trampleCopyBytes );
			offFireEnv = stagingBytes;
			stagingBytes = alignUp256( stagingBytes + fireEnvCopyBytes );
		}
		if ( instCopyBytes > 0u ) {
			offInst = stagingBytes;
			stagingBytes = alignUp256( stagingBytes + instCopyBytes );
		}
		if ( pivotCopyBytes > 0u ) {
			offPivot = stagingBytes;
			stagingBytes = alignUp256( stagingBytes + pivotCopyBytes );
		}
		if ( vertCopyBytes > 0u ) {
			offVert = stagingBytes;
			stagingBytes = alignUp256( stagingBytes + vertCopyBytes );
		}

		if ( stagingBytes > 0u ) {
			bool blitOk = false;
			@autoreleasepool {
				id<MTLBuffer> stage = [gpu_ newBufferWithLength:stagingBytes
														options:MTLResourceStorageModeShared |
																MTLResourceCPUCacheModeWriteCombined];
				if ( stage != nil ) {
					auto* dstBase = static_cast<uint8_t*>( stage.contents );
					if ( !hostReadbackEnabled_ ) {
						std::memcpy( dstBase + offTrample, cells.data(), trampleCopyBytes );
						std::memcpy( dstBase + offFireEnv, fireEnv.data(), fireEnvCopyBytes );
					}
					if ( instCopyBytes > 0u ) {
						std::memcpy( dstBase + offInst, insts.data(), instCopyBytes );
					}
					if ( pivotCopyBytes > 0u ) {
						std::memcpy( dstBase + offPivot, nodes.data(), pivotCopyBytes );
					}
					if ( vertCopyBytes > 0u ) {
						std::memcpy( dstBase + offVert, verts.data(), vertCopyBytes );
					}

					id<MTLCommandBuffer> cmd = externalCmd != nil ? externalCmd : [queue_ commandBuffer];
					if ( cmd != nil ) {
						id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
						if ( blit != nil ) {
							if ( !hostReadbackEnabled_ ) {
								[blit copyFromBuffer:stage
										sourceOffset:offTrample
											toBuffer:bufTrampleCells_[activeGridIdx_]
								   destinationOffset:0
												size:trampleCopyBytes];
								[blit copyFromBuffer:stage
										sourceOffset:offFireEnv
											toBuffer:bufFireEnvCells_[activeGridIdx_]
								   destinationOffset:0
												size:fireEnvCopyBytes];
							}
							if ( instCopyBytes > 0u ) {
								[blit copyFromBuffer:stage
										sourceOffset:offInst
											toBuffer:bufInstances_
								   destinationOffset:0
												size:instCopyBytes];
							}
							if ( pivotCopyBytes > 0u ) {
								[blit copyFromBuffer:stage
										sourceOffset:offPivot
											toBuffer:bufPivotNodes_
								   destinationOffset:0
												size:pivotCopyBytes];
							}
							if ( vertCopyBytes > 0u ) {
								[blit copyFromBuffer:stage
										sourceOffset:offVert
											toBuffer:bufVertexInputs_
								   destinationOffset:0
												size:vertCopyBytes];
							}
							[blit endEncoding];
							if ( externalCmd == nil ) {
								[cmd commit];
								[cmd waitUntilCompleted];
								blitOk = ( cmd.status == MTLCommandBufferStatusCompleted );
							} else {
								blitOk = true;
							}
						}
					}
				}
			}
			if ( !blitOk ) {
				return false;
			}
		}

		if ( hostReadbackEnabled_ ) {
			std::memcpy( bufTrampleCells_[activeGridIdx_].contents, cells.data(), trampleCopyBytes );
			std::memcpy( bufFireEnvCells_[activeGridIdx_].contents, fireEnv.data(), fireEnvCopyBytes );
		}

		uploadedStampers_ = static_cast<uint32_t>( st.size() );
		uploadedInstances_ = static_cast<uint32_t>( insts.size() );
		uploadedPivotNodes_ = static_cast<uint32_t>( nodes.size() );
		uploadedVertices_ = static_cast<uint32_t>( verts.size() );
		stamperOverflowCount_ = host.stamperOverflowCount();

		if ( uploadedStampers_ > 0u ) {
			std::memcpy( bufStampers_.contents, st.data(), uploadedStampers_ * sizeof( TrampleStamperGpu ) );
		}
		return true;
	}

	void uploadStampers( std::span<const TrampleStamperGpu> stampers ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const size_t maxS = cfg_.budgets.maxTrampleStampers;
		stamperOverflowCount_ =
			( stampers.size() > maxS ) ? static_cast<uint64_t>( stampers.size() - maxS ) : 0ull;
		uploadedStampers_ = static_cast<uint32_t>( std::min<size_t>( stampers.size(), maxS ) );
		if ( uploadedStampers_ > 0u ) {
			std::memcpy( bufStampers_.contents, stampers.data(),
						 uploadedStampers_ * sizeof( TrampleStamperGpu ) );
		}
	}

	// Zero-allocation compute encoder helpers (32-multiple dispatchThreadgroups, TG-tiled Pass 0).
	void encodeStepTrampleAndFire( id<MTLComputeCommandEncoder> enc, FoliageUniforms u,
								   FoliagePhysicsParams p ) noexcept {
		if ( !isEnabled() || enc == nil || u.gridDim == 0u || !( u.dt > 0.0f ) || !std::isfinite( u.dt ) ) {
			return;
		}
		u.gridDim = std::min( u.gridDim, cfg_.budgets.trampleGridDim );
		u.stamperCount = std::min( u.stamperCount, uploadedStampers_ );

		const uint32_t substeps = FoliageAndVegetationSystem::computeSubstepCount( u.dt );
		const float subDt = u.dt / static_cast<float>( substeps );
		FoliageUniforms subU = u;
		subU.dt = subDt;

		[enc setComputePipelineState:pStepTrampleAndFire_];
		[enc setBuffer:bufStampers_ offset:0 atIndex:4];
		[enc setBytes:&p length:sizeof( p ) atIndex:6];
		const MTLSize tgSize = makeThreadgroup2D( pStepTrampleAndFire_ );
		const uint32_t tgW = static_cast<uint32_t>( tgSize.width );
		const uint32_t tgH = static_cast<uint32_t>( tgSize.height );
		const MTLSize groups = MTLSizeMake( ( subU.gridDim + tgW - 1u ) / tgW,
											( subU.gridDim + tgH - 1u ) / tgH, 1u );
		const bool concurrent = ( enc.dispatchType == MTLDispatchTypeConcurrent );

		for ( uint32_t sub = 0u; sub < substeps; ++sub ) {
			if ( sub > 0u && concurrent ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			const uint32_t src = activeGridIdx_;
			const uint32_t dst = 1u - activeGridIdx_;
			[enc setBuffer:bufTrampleCells_[src] offset:0 atIndex:0];
			[enc setBuffer:bufFireEnvCells_[src] offset:0 atIndex:1];
			[enc setBuffer:bufTrampleCells_[dst] offset:0 atIndex:2];
			[enc setBuffer:bufFireEnvCells_[dst] offset:0 atIndex:3];
			[enc setBytes:&subU length:sizeof( subU ) atIndex:5];
			[enc dispatchThreadgroups:groups threadsPerThreadgroup:tgSize];
			activeGridIdx_ = dst;
			subU.timeSec += subDt;
		}
	}

	void encodeEvalPivotPainterVertices( id<MTLComputeCommandEncoder> enc, FoliageUniforms u,
										 FoliagePhysicsParams p ) const noexcept {
		if ( !isEnabled() || enc == nil || uploadedVertices_ == 0u ) {
			return;
		}
		u.vertexCount = std::min( u.vertexCount, uploadedVertices_ );
		u.pivotNodeCount = std::min( u.pivotNodeCount, uploadedPivotNodes_ );
		u.instanceCount = std::min( u.instanceCount, uploadedInstances_ );
		u.gridDim = std::min( u.gridDim, cfg_.budgets.trampleGridDim );
		if ( u.vertexCount == 0u ) {
			return;
		}

		[enc setComputePipelineState:pEvalPivotVertices_];
		[enc setBuffer:bufVertexInputs_ offset:0 atIndex:0];
		[enc setBuffer:bufPivotNodes_ offset:0 atIndex:1];
		[enc setBuffer:bufInstances_ offset:0 atIndex:2];
		[enc setBuffer:bufVertexOutputs_ offset:0 atIndex:3];
		[enc setBytes:&u length:sizeof( u ) atIndex:4];
		[enc setBytes:&p length:sizeof( p ) atIndex:5];
		[enc setBuffer:bufTrampleCells_[activeGridIdx_] offset:0 atIndex:6];
		const MTLSize tgSize = makeThreadgroup1D( pEvalPivotVertices_, u.vertexCount );
		const uint32_t tgW = static_cast<uint32_t>( tgSize.width );
		const MTLSize groups = MTLSizeMake( ( u.vertexCount + tgW - 1u ) / tgW, 1u, 1u );
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tgSize];
	}

	void encodeEvalImpostorAndSssBatch( id<MTLComputeCommandEncoder> enc, FoliageUniforms u,
										FoliagePhysicsParams p ) const noexcept {
		if ( !isEnabled() || enc == nil || uploadedInstances_ == 0u ) {
			return;
		}
		u.instanceCount = std::min( u.instanceCount, uploadedInstances_ );
		if ( u.instanceCount == 0u ) {
			return;
		}

		[enc setComputePipelineState:pEvalImpostorAndSss_];
		[enc setBuffer:bufInstances_ offset:0 atIndex:0];
		[enc setBuffer:bufShadingSamples_ offset:0 atIndex:1];
		[enc setBuffer:bufImpostorSamples_ offset:0 atIndex:2];
		[enc setBytes:&u length:sizeof( u ) atIndex:3];
		[enc setBytes:&p length:sizeof( p ) atIndex:4];
		const MTLSize tgSize = makeThreadgroup1D( pEvalImpostorAndSss_, u.instanceCount );
		const uint32_t tgW = static_cast<uint32_t>( tgSize.width );
		const MTLSize groups = MTLSizeMake( ( u.instanceCount + tgW - 1u ) / tgW, 1u, 1u );
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tgSize];
	}

	// Fused single-encoder async path: encodes Pass 0 (trample/fire) + Pass 1 (pivot vertices) +
	// Pass 2 (impostor/SSS) in one compute encoder with zero intermediate command-buffer commits.
	void encodeAllPasses( id<MTLComputeCommandEncoder> enc, FoliageUniforms uStep, FoliageUniforms uEval,
						  FoliagePhysicsParams p ) noexcept {
		if ( !isEnabled() || enc == nil ) {
			return;
		}
		encodeStepTrampleAndFire( enc, uStep, p );
		if ( enc.dispatchType == MTLDispatchTypeConcurrent ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
		}
		encodeEvalPivotPainterVertices( enc, uEval, p );
		encodeEvalImpostorAndSssBatch( enc, uEval, p );
	}

	// Async command-buffer encoding (zero CPU stalls; caller owns commit/synchronization).
	void encodeStepTrampleAndFireOn( id<MTLCommandBuffer> cmd, FoliageUniforms u, FoliagePhysicsParams p ) {
		if ( !isEnabled() || cmd == nil ) {
			return;
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeStepTrampleAndFire( enc, u, p );
		} );
	}

	void encodeEvalPivotPainterVerticesOn( id<MTLCommandBuffer> cmd, FoliageUniforms u,
										   FoliagePhysicsParams p ) const {
		if ( !isEnabled() || cmd == nil || uploadedVertices_ == 0u ) {
			return;
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeEvalPivotPainterVertices( enc, u, p );
		} );
	}

	void encodeEvalImpostorAndSssBatchOn( id<MTLCommandBuffer> cmd, FoliageUniforms u,
										  FoliagePhysicsParams p ) const {
		if ( !isEnabled() || cmd == nil || uploadedInstances_ == 0u ) {
			return;
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeEvalImpostorAndSssBatch( enc, u, p );
		} );
	}

	void encodeFusedFrame( id<MTLCommandBuffer> cmd, FoliageUniforms uStep, FoliageUniforms uEval,
						   FoliagePhysicsParams p ) {
		if ( !isEnabled() || cmd == nil ) {
			return;
		}
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			encodeAllPasses( enc, uStep, uEval, p );
		} );
	}

	// Synchronous test/benchmark wrappers built directly on top of the async `encode*` path.
	double dispatchStepTrampleAndFire( FoliageUniforms u, FoliagePhysicsParams p ) {
		if ( !isEnabled() ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		encodeStepTrampleAndFireOn( cmd, u, p );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"foliageStepTrampleAndFire GPU execution failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchEvalPivotPainterVertices( FoliageUniforms u, FoliagePhysicsParams p ) {
		if ( !isEnabled() || uploadedVertices_ == 0u ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		encodeEvalPivotPainterVerticesOn( cmd, u, p );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"foliageEvalPivotPainterVertices GPU execution failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	double dispatchEvalImpostorAndSssBatch( FoliageUniforms u, FoliagePhysicsParams p ) {
		if ( !isEnabled() || uploadedInstances_ == 0u ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		encodeEvalImpostorAndSssBatchOn( cmd, u, p );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"foliageEvalImpostorAndSssBatch GPU execution failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}

	[[nodiscard]] std::span<const TrampleCellGpu> trampleCellsSpan() const noexcept {
		if ( !isEnabled() || !hostReadbackEnabled_ || bufTrampleCells_[activeGridIdx_] == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.budgets.trampleGridDim ) *
						 static_cast<size_t>( cfg_.budgets.trampleGridDim );
		return { static_cast<const TrampleCellGpu*>( bufTrampleCells_[activeGridIdx_].contents ), n };
	}

	[[nodiscard]] std::span<const FoliageFireEnvCellGpu> fireEnvCellsSpan() const noexcept {
		if ( !isEnabled() || !hostReadbackEnabled_ || bufFireEnvCells_[activeGridIdx_] == nil ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.budgets.trampleGridDim ) *
						 static_cast<size_t>( cfg_.budgets.trampleGridDim );
		return { static_cast<const FoliageFireEnvCellGpu*>( bufFireEnvCells_[activeGridIdx_].contents ), n };
	}

	[[nodiscard]] std::span<const PivotVertexOutputGpu> vertexOutputsSpan() const noexcept {
		if ( !isEnabled() || !hostReadbackEnabled_ || bufVertexOutputs_ == nil ) {
			return {};
		}
		return { static_cast<const PivotVertexOutputGpu*>( bufVertexOutputs_.contents ), uploadedVertices_ };
	}

	[[nodiscard]] std::span<const BotanicalShadingSample> shadingSamplesSpan() const noexcept {
		if ( !isEnabled() || !hostReadbackEnabled_ || bufShadingSamples_ == nil ) {
			return {};
		}
		return { static_cast<const BotanicalShadingSample*>( bufShadingSamples_.contents ), uploadedInstances_ };
	}

	[[nodiscard]] std::span<const OctahedralImpostorSampleGpu> impostorSamplesSpan() const noexcept {
		if ( !isEnabled() || !hostReadbackEnabled_ || bufImpostorSamples_ == nil ) {
			return {};
		}
		return { static_cast<const OctahedralImpostorSampleGpu*>( bufImpostorSamples_.contents ),
				 uploadedInstances_ };
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::world::foliage

#endif // ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_HPP_INCLUDED
