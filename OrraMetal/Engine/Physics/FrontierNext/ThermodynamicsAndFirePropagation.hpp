#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_HPP_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_HPP_INCLUDED

// Host C++20 Controller, Strict JSON Config Schema, Zero-Allocation 3D Thermal-Combustion
// Solver, Active Suppression Controller (Water / Foam / CO2), Buoyant Plume Impulse Sampler,
// & Apple Silicon Metal 3.1 GPU Compute Runner.

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/FrontierNext/ThermodynamicsAndFirePropagation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::frontier {

struct ThermodynamicsAndFirePropagationConfig {
	bool enabled = true;
	uint32_t gridDimX = 16u;
	uint32_t gridDimY = 16u;
	uint32_t gridDimZ = 16u;

	float gridDxM = 0.5f;
	float maxDtS = 0.05f;
	float ambientTempK = kThermoAmbientTempK;
	float ambientOxygenFrac = kThermoAmbientOxygenFrac;

	float minOxygenFlamingFrac = 0.12f;
	float minOxygenSmolderFrac = 0.025f;
	float ignitionTempK = 550.0f;
	float pyrolysisActivationJPerMol = 52000.0f;

	float pyrolysisPreExpPerS = 180.0f;
	float combustionPreExpPerS = 450.0f;
	float combustionActivationJPerMol = 45000.0f;
	float stoichO2PerFuel = 1.33f;

	float backdraftFuelThresholdKg = 0.015f;
	float backdraftRateMultiplier = 10.0f;
	float gasDiffusivityM2PerS = 0.25f;
	float ventExchangeRatePerS = 14.0f;

	float thermalDiffusivityScale = 1.0f;
	float radiativeExchangeScale = 1.0f;
	float pressureDecayPerS = 2.5f;
	float maxTempK = 2600.0f;

	bool enableRadiation = true;
	bool enableBackdraft = true;
	bool enablePhaseTransitions = true;

	[[nodiscard]] bool operator==( const ThermodynamicsAndFirePropagationConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return gridDimX >= 2u && gridDimY >= 2u && gridDimZ >= 2u && gridDxM >= 0.05f && maxDtS > 0.0f &&
			   ambientTempK >= 150.0f && ambientTempK < ignitionTempK && ignitionTempK < maxTempK &&
			   minOxygenSmolderFrac > 0.0f && minOxygenSmolderFrac < minOxygenFlamingFrac &&
			   minOxygenFlamingFrac <= ambientOxygenFrac && backdraftRateMultiplier >= 1.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<ThermodynamicsAndFirePropagationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ThermodynamicsAndFirePropagationConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.gridDimX = r.requireUint( "grid_dim_x", 2u, 256u );
		c.gridDimY = r.requireUint( "grid_dim_y", 2u, 256u );
		c.gridDimZ = r.requireUint( "grid_dim_z", 2u, 256u );
		if ( r.ok() && uint64_t( c.gridDimX ) * uint64_t( c.gridDimY ) * uint64_t( c.gridDimZ ) >
						   ( uint64_t( 1 ) << 24 ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "grid_dim_z",
					"ThermodynamicsAndFirePropagation voxel count exceeds safe budget" );
		}
		c.gridDxM = r.requireFloat( "grid_dx_m", 0.05f, 10.0f );
		c.maxDtS = r.requireFloat( "max_dt_s", 1.0e-4f, 0.25f );
		c.ambientTempK = r.requireFloat( "ambient_temp_k", 150.0f, 450.0f );
		c.ambientOxygenFrac = r.requireFloat( "ambient_oxygen_frac", 0.05f, 0.30f );
		c.minOxygenFlamingFrac = r.requireFloat( "min_oxygen_flaming_frac", 0.04f, 0.25f );
		c.minOxygenSmolderFrac = r.requireFloat( "min_oxygen_smolder_frac", 0.005f, 0.15f );
		c.ignitionTempK = r.requireFloat( "ignition_temp_k", 400.0f, 1200.0f );
		c.pyrolysisActivationJPerMol = r.requireFloat( "pyrolysis_activation_j_per_mol", 10000.0f, 200000.0f );
		c.pyrolysisPreExpPerS = r.requireFloat( "pyrolysis_pre_exp_per_s", 1.0f, 1.0e6f );
		c.combustionPreExpPerS = r.requireFloat( "combustion_pre_exp_per_s", 1.0f, 1.0e6f );
		c.combustionActivationJPerMol =
			r.requireFloat( "combustion_activation_j_per_mol", 10000.0f, 200000.0f );
		c.stoichO2PerFuel = r.requireFloat( "stoich_o2_per_fuel", 0.2f, 5.0f );
		c.backdraftFuelThresholdKg = r.requireFloat( "backdraft_fuel_threshold_kg", 1.0e-4f, 5.0f );
		c.backdraftRateMultiplier = r.requireFloat( "backdraft_rate_multiplier", 1.0f, 50.0f );
		c.gasDiffusivityM2PerS = r.requireFloat( "gas_diffusivity_m2_per_s", 0.0f, 10.0f );
		c.ventExchangeRatePerS = r.requireFloat( "vent_exchange_rate_per_s", 0.0f, 100.0f );
		c.thermalDiffusivityScale = r.requireFloat( "thermal_diffusivity_scale", 0.0f, 20.0f );
		c.radiativeExchangeScale = r.requireFloat( "radiative_exchange_scale", 0.0f, 20.0f );
		c.pressureDecayPerS = r.requireFloat( "pressure_decay_per_s", 0.0f, 50.0f );
		c.maxTempK = r.requireFloat( "max_temp_k", 1200.0f, 4000.0f );
		c.enableRadiation = r.requireBool( "enable_radiation" );
		c.enableBackdraft = r.requireBool( "enable_backdraft" );
		c.enablePhaseTransitions = r.requireBool( "enable_phase_transitions" );

		if ( r.ok() && c.minOxygenSmolderFrac >= c.minOxygenFlamingFrac ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_oxygen_smolder_frac",
					"min_oxygen_smolder_frac must be < min_oxygen_flaming_frac" );
		}
		if ( r.ok() && c.minOxygenFlamingFrac > c.ambientOxygenFrac ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_oxygen_flaming_frac",
					"min_oxygen_flaming_frac must be <= ambient_oxygen_frac" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ThermodynamicsAndFirePropagationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ThermodynamicsAndFirePropagationConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ThermodynamicsAndFirePropagationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ThermodynamicsAndFirePropagationConfig>(
			"Physics/FrontierNext/ThermodynamicsAndFirePropagation" );
	}
};

struct ThermoGridSummary {
	float maxTempK = kThermoAmbientTempK;
	float meanTempK = kThermoAmbientTempK;
	float minOxygenFrac01 = kThermoAmbientOxygenFrac;
	float meanInteriorOxygenFrac01 = kThermoAmbientOxygenFrac;
	float peakOverpressurePa = 0.0f;
	float totalHeatReleaseW = 0.0f;
	float totalFuelGasKg = 0.0f;
	float totalIceKg = 0.0f;
	float totalWaterKg = 0.0f;
	float totalSteamKg = 0.0f;
	float minSteelYieldRetention01 = 1.0f;
};

class ThermodynamicsFireSolver {
	ThermodynamicsAndFirePropagationConfig cfg_{};
	simd_float3 originM_{ 0.0f, 0.0f, 0.0f };
	bool sealedDomain_ = false;
	uint32_t stepIndex_ = 0u;
	float simTimeS_ = 0.0f;

	std::vector<ThermoVoxelCell> cellsA_{};
	std::vector<ThermoVoxelCell> cellsB_{};

	[[nodiscard]] uint32_t cellIdx( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return thermo_detail::thermoCellIndex( x, y, z, cfg_.gridDimX, cfg_.gridDimY );
	}

public:
	ThermodynamicsFireSolver() = default;

	explicit ThermodynamicsFireSolver( const ThermodynamicsAndFirePropagationConfig& cfg,
									   simd_float3 originM = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) {
		configure( cfg, originM );
	}

	void configure( const ThermodynamicsAndFirePropagationConfig& cfg,
					simd_float3 originM = simd_make_float3( 0.0f, 0.0f, 0.0f ) ) {
		cfg_ = cfg;
		originM_ = originM;
		stepIndex_ = 0u;
		simTimeS_ = 0.0f;
		sealedDomain_ = false;
		const size_t total = cfg_.enabled
								 ? ( size_t( cfg_.gridDimX ) * size_t( cfg_.gridDimY ) * size_t( cfg_.gridDimZ ) )
								 : 0u;
		cellsA_.assign( total, makeAmbientCell() );
		cellsB_.assign( total, makeAmbientCell() );
	}

	[[nodiscard]] ThermoVoxelCell makeAmbientCell() const noexcept {
		ThermoVoxelCell c{};
		c.temperatureK = cfg_.ambientTempK;
		c.oxygenFrac01 = cfg_.ambientOxygenFrac;
		c.yieldRetention01 = 1.0f;
		c.materialKind = kThermoMatAir;
		c.flags = kThermoFlagNone;
		return c;
	}

	void reset() noexcept {
		stepIndex_ = 0u;
		simTimeS_ = 0.0f;
		const ThermoVoxelCell amb = makeAmbientCell();
		for ( auto& c : cellsA_ ) {
			c = amb;
		}
		for ( auto& c : cellsB_ ) {
			c = amb;
		}
	}

	void setSealedDomain( bool sealed ) noexcept { sealedDomain_ = sealed; }
	[[nodiscard]] bool isSealedDomain() const noexcept { return sealedDomain_; }
	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const ThermodynamicsAndFirePropagationConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t stepIndex() const noexcept { return stepIndex_; }
	[[nodiscard]] float simTimeS() const noexcept { return simTimeS_; }

	[[nodiscard]] std::span<const ThermoVoxelCell> cells() const noexcept { return cellsA_; }
	[[nodiscard]] std::span<ThermoVoxelCell> cellsMutable() noexcept { return cellsA_; }

	[[nodiscard]] bool inBounds( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return cfg_.enabled && x < cfg_.gridDimX && y < cfg_.gridDimY && z < cfg_.gridDimZ;
	}

	[[nodiscard]] ThermoVoxelCell& cellAt( uint32_t x, uint32_t y, uint32_t z ) noexcept {
		return cellsA_[cellIdx( x, y, z )];
	}

	[[nodiscard]] const ThermoVoxelCell& cellAt( uint32_t x, uint32_t y, uint32_t z ) const noexcept {
		return cellsA_[cellIdx( x, y, z )];
	}

	void setSolidWallShell() noexcept {
		if ( !cfg_.enabled ) {
			return;
		}
		for ( uint32_t z = 0u; z < cfg_.gridDimZ; ++z ) {
			for ( uint32_t y = 0u; y < cfg_.gridDimY; ++y ) {
				for ( uint32_t x = 0u; x < cfg_.gridDimX; ++x ) {
					const bool onShell = ( x == 0u || y == 0u || z == 0u || x + 1u == cfg_.gridDimX ||
										   y + 1u == cfg_.gridDimY || z + 1u == cfg_.gridDimZ );
					if ( onShell ) {
						ThermoVoxelCell& c = cellAt( x, y, z );
						c.flags |= kThermoFlagSolidWall;
						c.materialKind = kThermoMatConcrete;
					}
				}
			}
		}
	}

	void setVentOpen( uint32_t x, uint32_t y, uint32_t z, bool open ) noexcept {
		if ( !inBounds( x, y, z ) ) {
			return;
		}
		ThermoVoxelCell& c = cellAt( x, y, z );
		if ( open ) {
			c.flags &= ~uint32_t( kThermoFlagSolidWall );
			c.flags |= kThermoFlagVentOpen;
			c.materialKind = kThermoMatAir;
		} else {
			c.flags &= ~uint32_t( kThermoFlagVentOpen );
			c.flags |= kThermoFlagSolidWall;
		}
	}

	void seedFuelBed( uint32_t x, uint32_t y, uint32_t z, float solidFuelKg, float initialTempK,
					  float initialFuelGasKg = 0.0f, uint32_t matKind = kThermoMatWood ) noexcept {
		if ( !inBounds( x, y, z ) ) {
			return;
		}
		ThermoVoxelCell& c = cellAt( x, y, z );
		c.solidFuelMassKg = std::max( 0.0f, solidFuelKg );
		c.fuelGasKg = std::max( 0.0f, initialFuelGasKg );
		c.temperatureK = std::clamp( initialTempK, 150.0f, cfg_.maxTempK );
		c.materialKind = matKind;
		c.flags |= kThermoFlagCombustibleSolid;
	}

	void seedIceBlock( uint32_t x, uint32_t y, uint32_t z, float iceKg, float tempK ) noexcept {
		if ( !inBounds( x, y, z ) ) {
			return;
		}
		ThermoVoxelCell& c = cellAt( x, y, z );
		c.iceMassKg = std::max( 0.0f, iceKg );
		c.temperatureK = std::clamp( tempK, 150.0f, cfg_.maxTempK );
		c.materialKind = kThermoMatIceWater;
	}

	void seedStructuralSteelBeam( uint32_t x, uint32_t y, uint32_t z, float tempK ) noexcept {
		if ( !inBounds( x, y, z ) ) {
			return;
		}
		ThermoVoxelCell& c = cellAt( x, y, z );
		c.temperatureK = std::clamp( tempK, 150.0f, cfg_.maxTempK );
		c.materialKind = kThermoMatSteel;
		c.flags |= kThermoFlagStructuralSteel;
		c.yieldRetention01 = thermo_detail::thermoYieldStrengthRetention( kThermoMatSteel, c.temperatureK );
	}

	// Active fire suppression: Water (sensible cooling + latent vaporization),
	// Foam (oxygen/pyrolysis barrier + water), CO2 (oxygen displacement + cold inerting).
	void applySuppression( uint32_t cx, uint32_t cy, uint32_t cz, uint32_t radiusCells,
						   ThermoSuppressionAgent agent, float amount ) noexcept {
		if ( !cfg_.enabled || amount <= 0.0f ) {
			return;
		}
		const int32_t r = int32_t( radiusCells );
		const float rSq = float( std::max<uint32_t>( 1u, radiusCells * radiusCells ) );
		const float cellVol = cfg_.gridDxM * cfg_.gridDxM * cfg_.gridDxM;

		for ( int32_t dz = -r; dz <= r; ++dz ) {
			const int32_t z = int32_t( cz ) + dz;
			if ( z < 0 || z >= int32_t( cfg_.gridDimZ ) ) {
				continue;
			}
			for ( int32_t dy = -r; dy <= r; ++dy ) {
				const int32_t y = int32_t( cy ) + dy;
				if ( y < 0 || y >= int32_t( cfg_.gridDimY ) ) {
					continue;
				}
				for ( int32_t dx = -r; dx <= r; ++dx ) {
					const int32_t x = int32_t( cx ) + dx;
					if ( x < 0 || x >= int32_t( cfg_.gridDimX ) ) {
						continue;
					}
					const float d2 = float( dx * dx + dy * dy + dz * dz );
					if ( radiusCells > 0u && d2 > rSq ) {
						continue;
					}
					const float w = ( radiusCells == 0u ) ? 1.0f : ( 1.0f - 0.5f * ( d2 / rSq ) );
					ThermoVoxelCell& c = cellAt( uint32_t( x ), uint32_t( y ), uint32_t( z ) );
					if ( ( c.flags & kThermoFlagSolidWall ) != 0u ) {
						continue;
					}
					const float dose = amount * w;
					if ( agent == kThermoSuppressWater ) {
						const float oldCap = thermo_detail::thermoCellHeatCapacityJPerK( c, cellVol );
						const float waterCap = dose * kThermoWaterCpJPerKgK;
						c.temperatureK =
							( oldCap * c.temperatureK + waterCap * kThermoAmbientTempK ) / ( oldCap + waterCap );
						c.waterMassKg += dose;
					} else if ( agent == kThermoSuppressFoam ) {
						c.foamBlanket01 = std::clamp( c.foamBlanket01 + dose, 0.0f, 1.0f );
						const float waterPart = 0.25f * dose;
						const float oldCap = thermo_detail::thermoCellHeatCapacityJPerK( c, cellVol );
						const float waterCap = waterPart * kThermoWaterCpJPerKgK;
						c.temperatureK =
							( oldCap * c.temperatureK + waterCap * kThermoAmbientTempK ) / ( oldCap + waterCap );
						c.waterMassKg += waterPart;
					} else if ( agent == kThermoSuppressCo2 ) {
						const float frac = std::clamp( dose, 0.0f, 0.95f );
						c.co2Frac01 = std::clamp( c.co2Frac01 + frac, 0.0f, 0.98f );
						c.oxygenFrac01 = std::max( 0.0f, c.oxygenFrac01 * ( 1.0f - frac ) );
						// Joule-Thomson expansion cools local gas modestly.
						c.temperatureK = std::max( 220.0f, c.temperatureK - 45.0f * frac );
					}
				}
			}
		}
	}

	[[nodiscard]] ThermoGridParams buildParams( float dtS ) const noexcept {
		ThermoGridParams p{};
		p.dimX = cfg_.gridDimX;
		p.dimY = cfg_.gridDimY;
		p.dimZ = cfg_.gridDimZ;
		p.stepIndex = stepIndex_;
		p.sealedDomainMask = sealedDomain_ ? 1u : 0u;
		p.enableRadiation = cfg_.enableRadiation ? 1u : 0u;
		p.enableBackdraft = cfg_.enableBackdraft ? 1u : 0u;
		p.enablePhaseTransitions = cfg_.enablePhaseTransitions ? 1u : 0u;
		p.originX = originM_.x;
		p.originY = originM_.y;
		p.originZ = originM_.z;
		p.dxM = cfg_.gridDxM;
		p.invDxM = 1.0f / std::max( 0.05f, cfg_.gridDxM );
		p.dtS = std::clamp( dtS, 1.0e-5f, cfg_.maxDtS );
		p.ambientTempK = cfg_.ambientTempK;
		p.ambientOxygenFrac = cfg_.ambientOxygenFrac;
		p.minOxygenFlamingFrac = cfg_.minOxygenFlamingFrac;
		p.minOxygenSmolderFrac = cfg_.minOxygenSmolderFrac;
		p.ignitionTempK = cfg_.ignitionTempK;
		p.pyrolysisActivationJPerMol = cfg_.pyrolysisActivationJPerMol;
		p.pyrolysisPreExpPerS = cfg_.pyrolysisPreExpPerS;
		p.combustionPreExpPerS = cfg_.combustionPreExpPerS;
		p.combustionActivationJPerMol = cfg_.combustionActivationJPerMol;
		p.stoichO2PerFuel = cfg_.stoichO2PerFuel;
		p.backdraftFuelThresholdKg = cfg_.backdraftFuelThresholdKg;
		p.backdraftRateMultiplier = cfg_.backdraftRateMultiplier;
		p.gasDiffusivityM2PerS = cfg_.gasDiffusivityM2PerS;
		p.ventExchangeRatePerS = cfg_.ventExchangeRatePerS;
		p.thermalDiffusivityScale = cfg_.thermalDiffusivityScale;
		p.radiativeExchangeScale = cfg_.radiativeExchangeScale;
		p.pressureDecayPerS = cfg_.pressureDecayPerS;
		p.maxTempK = cfg_.maxTempK;
		return p;
	}

	// Zero steady-state heap allocations: reads cellsA_, writes cellsB_, swaps pointers O(1).
	void step( float dtS ) noexcept {
		if ( !cfg_.enabled || cellsA_.empty() ) {
			return;
		}
		const ThermoGridParams p = buildParams( dtS );
		const ThermoVoxelCell* src = cellsA_.data();
		ThermoVoxelCell* dst = cellsB_.data();
		for ( uint32_t z = 0u; z < p.dimZ; ++z ) {
			for ( uint32_t y = 0u; y < p.dimY; ++y ) {
				for ( uint32_t x = 0u; x < p.dimX; ++x ) {
					const uint32_t idx = thermo_detail::thermoCellIndex( x, y, z, p.dimX, p.dimY );
					dst[idx] = thermo_detail::thermoStepVoxel( src, x, y, z, p );
				}
			}
		}
		cellsA_.swap( cellsB_ );
		++stepIndex_;
		simTimeS_ += p.dtS;
	}

	// Samples buoyant thermal plume upward impulse + local thermodynamic state at worldPos.
	[[nodiscard]] ThermoPlumeImpulseSample
	sampleBuoyantPlumeImpulse( simd_float3 worldPosM, float dtS, float crossSectionM2 = 0.25f,
							   float dragCoeff = 1.0f ) const noexcept {
		ThermoPlumeImpulseSample out{};
		out.temperatureK = cfg_.ambientTempK;
		out.oxygenFrac01 = cfg_.ambientOxygenFrac;
		out.yieldRetention01 = 1.0f;
		if ( !cfg_.enabled || cellsA_.empty() ) {
			return out;
		}
		const float invDx = 1.0f / std::max( 0.05f, cfg_.gridDxM );
		const int32_t ix = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( worldPosM.x - originM_.x ) * invDx ) ), 0,
			int32_t( cfg_.gridDimX ) - 1 );
		const int32_t iy = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( worldPosM.y - originM_.y ) * invDx ) ), 0,
			int32_t( cfg_.gridDimY ) - 1 );
		const int32_t iz = std::clamp<int32_t>(
			static_cast<int32_t>( std::floor( ( worldPosM.z - originM_.z ) * invDx ) ), 0,
			int32_t( cfg_.gridDimZ ) - 1 );

		const ThermoVoxelCell& c = cellAt( uint32_t( ix ), uint32_t( iy ), uint32_t( iz ) );
		out.temperatureK = c.temperatureK;
		out.overpressurePa = c.pressureOverAmbPa;
		out.oxygenFrac01 = c.oxygenFrac01;
		out.buoyancyAccelZ = c.buoyancyAccelZ;
		out.yieldRetention01 = c.yieldRetention01;

		const float plumeVelZ = ( c.buoyancyAccelZ > 0.0f )
									? std::sqrt( 2.0f * c.buoyancyAccelZ * cfg_.gridDxM )
									: 0.0f;
		const float rhoHot = kThermoAirDensityKgM3 * ( cfg_.ambientTempK / std::max( 150.0f, c.temperatureK ) );
		const float forceZ = 0.5f * rhoHot * std::max( 0.0f, dragCoeff ) * std::max( 0.0f, crossSectionM2 ) *
							 plumeVelZ * plumeVelZ;
		out.impulseZ = forceZ * std::max( 0.0f, dtS );
		return out;
	}

	[[nodiscard]] ThermoGridSummary summarize() const noexcept {
		ThermoGridSummary s{};
		if ( cellsA_.empty() ) {
			return s;
		}
		double sumT = 0.0;
		double sumO2 = 0.0;
		uint32_t gasCount = 0u;
		s.maxTempK = 0.0f;
		s.minOxygenFrac01 = 1.0f;
		s.minSteelYieldRetention01 = 1.0f;

		for ( const auto& c : cellsA_ ) {
			sumT += double( c.temperatureK );
			s.maxTempK = std::max( s.maxTempK, c.temperatureK );
			s.peakOverpressurePa = std::max( s.peakOverpressurePa, c.pressureOverAmbPa );
			s.totalHeatReleaseW += c.heatReleaseRateW;
			s.totalFuelGasKg += c.fuelGasKg;
			s.totalIceKg += c.iceMassKg;
			s.totalWaterKg += c.waterMassKg;
			s.totalSteamKg += c.steamMassKg;
			if ( ( c.flags & kThermoFlagSolidWall ) == 0u ) {
				s.minOxygenFrac01 = std::min( s.minOxygenFrac01, c.oxygenFrac01 );
				sumO2 += double( c.oxygenFrac01 );
				++gasCount;
			}
			if ( c.materialKind == kThermoMatSteel || ( c.flags & kThermoFlagStructuralSteel ) != 0u ) {
				s.minSteelYieldRetention01 = std::min( s.minSteelYieldRetention01, c.yieldRetention01 );
			}
		}
		s.meanTempK = float( sumT / double( cellsA_.size() ) );
		s.meanInteriorOxygenFrac01 =
			( gasCount > 0u ) ? float( sumO2 / double( gasCount ) ) : cfg_.ambientOxygenFrac;
		return s;
	}
};

} // namespace engine::physics::frontier

#if defined( __OBJC__ ) && defined( __APPLE__ )
#include "Engine/Render/MetalEncoding.hpp"

namespace engine::physics::frontier {

class ThermodynamicsFireGpuRunner {
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pipeStep_ = nil;
	id<MTLBuffer> bufA_ = nil;
	id<MTLBuffer> bufB_ = nil;
	ThermodynamicsAndFirePropagationConfig cfg_{};
	size_t cellCount_ = 0u;

	static void require( bool ok, const char* msg ) {
		if ( !ok ) {
			throw std::runtime_error( msg );
		}
	}

public:
	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const ThermodynamicsAndFirePropagationConfig& cfg ) {
		require( dev != nil && q != nil && lib != nil, "Invalid Metal objects for ThermodynamicsFireGpuRunner" );
		gpu_ = dev;
		queue_ = q;
		cfg_ = cfg;
		cellCount_ = cfg_.enabled
						 ? ( size_t( cfg_.gridDimX ) * size_t( cfg_.gridDimY ) * size_t( cfg_.gridDimZ ) )
						 : 0u;
		if ( !cfg_.enabled || cellCount_ == 0u ) {
			bufA_ = nil;
			bufB_ = nil;
			pipeStep_ = nil;
			return;
		}
		id<MTLFunction> fn = [lib newFunctionWithName:@"thermoStepGridKernel"];
		require( fn != nil, "Missing Metal kernel thermoStepGridKernel" );
		NSError* err = nil;
		pipeStep_ = [gpu_ newComputePipelineStateWithFunction:fn error:&err];
		if ( !pipeStep_ ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : "thermoStepGridKernel PSO failed" );
		}
		const size_t bytes = cellCount_ * sizeof( ThermoVoxelCell );
		bufA_ = [gpu_ newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		bufB_ = [gpu_ newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		require( bufA_ != nil && bufB_ != nil, "ThermodynamicsFireGpuRunner buffer allocation failed" );
	}

	[[nodiscard]] size_t cellCount() const noexcept { return cellCount_; }
	[[nodiscard]] uint64_t vramBytes() const noexcept {
		return ( bufA_ ? uint64_t( bufA_.length ) : 0ull ) + ( bufB_ ? uint64_t( bufB_.length ) : 0ull );
	}

	void uploadCells( std::span<const ThermoVoxelCell> src ) {
		require( src.size() == cellCount_, "ThermodynamicsFireGpuRunner upload size mismatch" );
		if ( cellCount_ > 0u ) {
			std::memcpy( bufA_.contents, src.data(), cellCount_ * sizeof( ThermoVoxelCell ) );
		}
	}

	[[nodiscard]] std::span<const ThermoVoxelCell> readbackCells() const noexcept {
		if ( bufA_ == nil || cellCount_ == 0u ) {
			return {};
		}
		return std::span<const ThermoVoxelCell>( static_cast<const ThermoVoxelCell*>( bufA_.contents ),
												 cellCount_ );
	}

	// Non-blocking fused single-encoder 3D GPU step (exact 32-multiple 4x4x4 threadgroups + buffer barriers).
	bool encodeStepGpu( id<MTLCommandBuffer> cmd, ThermoGridParams params, uint32_t steps = 1u ) noexcept {
		if ( !cfg_.enabled || cellCount_ == 0u || steps == 0u || cmd == nil || pipeStep_ == nil ) {
			return false;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return false;
		}
		[enc setComputePipelineState:pipeStep_];
		const MTLSize tg = ( pipeStep_.maxTotalThreadsPerThreadgroup >= 64u ) ? MTLSizeMake( 4u, 4u, 4u )
																			  : MTLSizeMake( 4u, 4u, 2u );
		const MTLSize groups = MTLSizeMake( ( static_cast<NSUInteger>( params.dimX ) + tg.width - 1u ) / tg.width,
											( static_cast<NSUInteger>( params.dimY ) + tg.height - 1u ) / tg.height,
											( static_cast<NSUInteger>( params.dimZ ) + tg.depth - 1u ) / tg.depth );
		for ( uint32_t s = 0u; s < steps; ++s ) {
			if ( s > 0u ) {
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setBuffer:bufA_ offset:0 atIndex:0];
			[enc setBuffer:bufB_ offset:0 atIndex:1];
			[enc setBytes:&params length:sizeof( params ) atIndex:2];
			[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
			std::swap( bufA_, bufB_ );
			++params.stepIndex;
		}
		[enc endEncoding];
		return true;
	}

	double runSteps( ThermoGridParams params, uint32_t steps ) {
		if ( !cfg_.enabled || cellCount_ == 0u || steps == 0u ) {
			return 0.0;
		}
		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		require( cmd != nil && encodeStepGpu( cmd, params, steps ),
				 "ThermodynamicsFireGpuRunner failed encoding GPU step" );
		[cmd commit];
		[cmd waitUntilCompleted];
		require( cmd.status == MTLCommandBufferStatusCompleted, "thermoStepGridKernel failed" );
		return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
	}
};

} // namespace engine::physics::frontier

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

#endif // ORRA_ENGINE_PHYSICS_FRONTIERNEXT_THERMODYNAMICS_AND_FIRE_PROPAGATION_HPP_INCLUDED
