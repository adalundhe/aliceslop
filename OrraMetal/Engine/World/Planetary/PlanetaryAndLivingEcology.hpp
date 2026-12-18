#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::world::planetary {

struct LargeWorldConfig {
	double sectorSizeM = 4096.0;
	double rebaseThresholdM = 2048.0;
	double maxSupportedExtentM = 1.0e12;

	[[nodiscard]] bool operator==( const LargeWorldConfig& ) const noexcept = default;
};

struct PlanetFrameConfig {
	double equatorialRadiusM = kEarthEquatorialRadiusM;
	double flattening = kEarthFlatteningWgs84;
	double gravitationalParameterM3S2 = kEarthMuM3S2;
	double angularVelocityRadS = kEarthOmegaRadS;
	double axialTiltDeg = 23.4393;
	double orbitalYearDays = kDaysPerJulianYear;
	double vernalEquinoxDay = 80.0;
	double seaLevelPressurePa = kStdAtmPressurePa;
	double seaLevelTempK = 288.15;
	double exosphereTempK = 1000.0;
	double exosphereScaleHeightM = 60000.0;
	double atmosphereCutoffAltM = 1000000.0;
	double suttonGravesCoeff = 0.00017415;
	double solarConstantWm2 = kSolarConstantIauWm2;
	double atmosphericTransmittance = 0.76;
	double orbitalSubstepSec = 5.0;

	[[nodiscard]] bool operator==( const PlanetFrameConfig& ) const noexcept = default;
};

struct MesoscaleWeatherConfig {
	uint32_t gridWidth = 32u;
	uint32_t gridHeight = 32u;
	float domainSizeM = 256000.0f;
	float referenceLatitudeDeg = 45.0f;
	float referenceLongitudeDeg = 0.0f;
	float surfaceDragPerS = 0.00012f;
	float pressureRelaxationPerS = 0.00004f;
	float environmentalLapseRateKPerM = 0.0065f;
	float orographicLiftGain = 1.0f;
	float frontConvergenceLiftM = 2500.0f;
	float condensationRatePerS = 0.0012f;
	float precipAutoconversionPerS = 0.0015f;
	float evaporationRatePerS = 0.00025f;
	float moistureDiffusionM2S = 4000.0f;
	float lightningCapeCoeff = 0.08f;
	float maxWindSpeedMps = 120.0f;
	float backgroundWindEastMps = 12.0f;
	float backgroundWindNorthMps = 0.0f;
	float inflowRelativeHumidity = 0.82f;

	[[nodiscard]] bool operator==( const MesoscaleWeatherConfig& ) const noexcept = default;
};

struct LivingEcologyConfig {
	double ecologyDaysPerSimSec = 1.0 / kSecondsPerDay;
	float soilFieldCapacityM = 0.35f;
	float soilInfiltrationRatePerDay = 1.2f;
	float soilDrainageRatePerDay = 0.015f;
	float evapotranspirationMmPerDay = 3.5f;
	float riparianMoistureCoupling = 0.15f;
	float vegetationGrowthRatePerYear = 0.55f;
	float canopyMaturationRatePerYear = 0.14f;
	float ashFertilizationBoost = 0.45f;
	float ashDecayRatePerYear = 0.4f;
	float pollinatorGrowthBoost = 0.25f;
	float pioneerBiomassThreshold = 0.08f;
	float shrubCanopyThreshold = 0.15f;
	float youngForestCanopyThreshold = 0.45f;
	float climaxCanopyThreshold = 0.72f;
	float maxPreyPerKm2 = 120.0f;
	float preyGrowthRatePerYear = 1.4f;
	float predatorAttackRate = 0.035f;
	float predatorHandlingTimeYears = 0.04f;
	float predatorConversionEfficiency = 0.28f;
	float predatorMortalityPerYear = 0.45f;
	float predatorCrowdingCoeff = 0.006f;
	float maxScavengerPerKm2 = 35.0f;
	float scavengerGrowthRatePerYear = 0.9f;
	float scavengerMortalityPerYear = 0.35f;
	float maxPollinatorPerKm2 = 200.0f;
	float pollinatorGrowthRatePerYear = 1.8f;
	float pollinatorMortalityPerYear = 0.4f;
	float migrationDiffusionRatePerYear = 0.35f;

	[[nodiscard]] bool operator==( const LivingEcologyConfig& ) const noexcept = default;
};

// Strict mirrored configuration for
// OrraMetal/Engine/Config/World/Planetary/planetary_and_living_ecology_config.json.
struct PlanetaryAndLivingEcologyConfig {
	bool enabled = true;
	bool strictZeroAllocSteadyState = true;
	double fixedStepSec = 60.0;
	uint32_t maxSubstepsPerTick = 16u;
	bool publishToPhysicalFieldBus = true;
	LargeWorldConfig largeWorld{};
	PlanetFrameConfig planet{};
	MesoscaleWeatherConfig weather{};
	LivingEcologyConfig ecology{};

	[[nodiscard]] bool operator==( const PlanetaryAndLivingEcologyConfig& ) const noexcept = default;

	[[nodiscard]] constexpr bool isValid() const noexcept {
		return fixedStepSec > 0.0 && maxSubstepsPerTick >= 1u && largeWorld.sectorSizeM >= 16.0 &&
			   largeWorld.rebaseThresholdM > 0.0 &&
			   largeWorld.rebaseThresholdM <= largeWorld.sectorSizeM * 4.0 &&
			   largeWorld.maxSupportedExtentM >= largeWorld.sectorSizeM && planet.equatorialRadiusM >= 1000.0 &&
			   planet.flattening >= 0.0 && planet.flattening < 0.5 && planet.gravitationalParameterM3S2 > 0.0 &&
			   planet.orbitalYearDays > 0.0 && planet.vernalEquinoxDay < planet.orbitalYearDays &&
			   planet.seaLevelPressurePa > 0.0 && planet.seaLevelTempK >= 50.0 &&
			   planet.exosphereTempK >= planet.seaLevelTempK && weather.gridWidth >= 4u &&
			   weather.gridWidth <= kMaxWeatherGridDim && weather.gridHeight >= 4u &&
			   weather.gridHeight <= kMaxWeatherGridDim && weather.domainSizeM >= 1000.0f &&
			   ecology.pioneerBiomassThreshold > 0.0f && ecology.pioneerBiomassThreshold < 0.95f &&
			   ecology.shrubCanopyThreshold > 0.0f &&
			   ecology.shrubCanopyThreshold < ecology.youngForestCanopyThreshold &&
			   ecology.youngForestCanopyThreshold < ecology.climaxCanopyThreshold &&
			   ecology.climaxCanopyThreshold < 1.0f;
	}

	[[nodiscard]] static engine::core::ConfigResult<PlanetaryAndLivingEcologyConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PlanetaryAndLivingEcologyConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		cfg.fixedStepSec = r.requireDouble( "fixed_step_sec", 0.01, 3600.0 );
		cfg.maxSubstepsPerTick = r.requireUint( "max_substeps_per_tick", 1u, 256u );
		cfg.publishToPhysicalFieldBus = r.requireBool( "publish_to_physical_field_bus" );

		r.requireObject( "large_world", [&]( engine::core::ConfigReader& lw ) {
			cfg.largeWorld.sectorSizeM = lw.requireDouble( "sector_size_m", 16.0, 1.0e9 );
			cfg.largeWorld.rebaseThresholdM = lw.requireDouble( "rebase_threshold_m", 1.0, 1.0e9 );
			cfg.largeWorld.maxSupportedExtentM = lw.requireDouble( "max_supported_extent_m", 1.0e3, 1.0e15 );
		} );

		r.requireObject( "planet", [&]( engine::core::ConfigReader& pl ) {
			cfg.planet.equatorialRadiusM = pl.requireDouble( "equatorial_radius_m", 1.0e3, 1.0e10 );
			cfg.planet.flattening = pl.requireDouble( "flattening", 0.0, 0.49 );
			cfg.planet.gravitationalParameterM3S2 =
				pl.requireDouble( "gravitational_parameter_m3_s2", 1.0e6, 1.0e24 );
			cfg.planet.angularVelocityRadS = pl.requireDouble( "angular_velocity_rad_s", -1.0e-2, 1.0e-2 );
			cfg.planet.axialTiltDeg = pl.requireDouble( "axial_tilt_deg", 0.0, 89.9 );
			cfg.planet.orbitalYearDays = pl.requireDouble( "orbital_year_days", 1.0, 1.0e6 );
			cfg.planet.vernalEquinoxDay = pl.requireDouble( "vernal_equinox_day", 0.0, 1.0e6 );
			cfg.planet.seaLevelPressurePa = pl.requireDouble( "sea_level_pressure_pa", 100.0, 1.0e7 );
			cfg.planet.seaLevelTempK = pl.requireDouble( "sea_level_temp_k", 50.0, 1000.0 );
			cfg.planet.exosphereTempK = pl.requireDouble( "exosphere_temp_k", 100.0, 5000.0 );
			cfg.planet.exosphereScaleHeightM = pl.requireDouble( "exosphere_scale_height_m", 1000.0, 5.0e5 );
			cfg.planet.atmosphereCutoffAltM = pl.requireDouble( "atmosphere_cutoff_alt_m", 5.0e4, 1.0e7 );
			cfg.planet.suttonGravesCoeff = pl.requireDouble( "sutton_graves_coeff", 1.0e-6, 1.0e-2 );
			cfg.planet.solarConstantWm2 = pl.requireDouble( "solar_constant_wm2", 1.0, 1.0e6 );
			cfg.planet.atmosphericTransmittance = pl.requireDouble( "atmospheric_transmittance", 0.05, 1.0 );
			cfg.planet.orbitalSubstepSec = pl.requireDouble( "orbital_substep_sec", 0.05, 120.0 );
		} );

		r.requireObject( "weather", [&]( engine::core::ConfigReader& w ) {
			cfg.weather.gridWidth = w.requireUint( "grid_width", 4u, kMaxWeatherGridDim );
			cfg.weather.gridHeight = w.requireUint( "grid_height", 4u, kMaxWeatherGridDim );
			cfg.weather.domainSizeM = w.requireFloat( "domain_size_m", 1000.0f, 1.0e7f );
			cfg.weather.referenceLatitudeDeg = w.requireFloat( "reference_latitude_deg", -89.5f, 89.5f );
			cfg.weather.referenceLongitudeDeg = w.requireFloat( "reference_longitude_deg", -180.0f, 180.0f );
			cfg.weather.surfaceDragPerS = w.requireFloat( "surface_drag_per_s", 1.0e-6f, 0.1f );
			cfg.weather.pressureRelaxationPerS = w.requireFloat( "pressure_relaxation_per_s", 0.0f, 0.05f );
			cfg.weather.environmentalLapseRateKPerM =
				w.requireFloat( "environmental_lapse_rate_k_per_m", 0.001f, 0.02f );
			cfg.weather.orographicLiftGain = w.requireFloat( "orographic_lift_gain", 0.0f, 10.0f );
			cfg.weather.frontConvergenceLiftM = w.requireFloat( "front_convergence_lift_m", 0.0f, 20000.0f );
			cfg.weather.condensationRatePerS = w.requireFloat( "condensation_rate_per_s", 0.0f, 0.1f );
			cfg.weather.precipAutoconversionPerS = w.requireFloat( "precip_autoconversion_per_s", 0.0f, 0.1f );
			cfg.weather.evaporationRatePerS = w.requireFloat( "evaporation_rate_per_s", 0.0f, 0.1f );
			cfg.weather.moistureDiffusionM2S = w.requireFloat( "moisture_diffusion_m2_s", 0.0f, 1.0e6f );
			cfg.weather.lightningCapeCoeff = w.requireFloat( "lightning_cape_coeff", 0.0f, 10.0f );
			cfg.weather.maxWindSpeedMps = w.requireFloat( "max_wind_speed_mps", 1.0f, 500.0f );
			cfg.weather.backgroundWindEastMps = w.requireFloat( "background_wind_east_mps", -150.0f, 150.0f );
			cfg.weather.backgroundWindNorthMps = w.requireFloat( "background_wind_north_mps", -150.0f, 150.0f );
			cfg.weather.inflowRelativeHumidity = w.requireFloat( "inflow_relative_humidity", 0.01f, 1.0f );
		} );

		r.requireObject( "ecology", [&]( engine::core::ConfigReader& e ) {
			cfg.ecology.ecologyDaysPerSimSec = e.requireDouble( "ecology_days_per_sim_sec", 0.0, 365.0 );
			cfg.ecology.soilFieldCapacityM = e.requireFloat( "soil_field_capacity_m", 0.05f, 5.0f );
			cfg.ecology.soilInfiltrationRatePerDay =
				e.requireFloat( "soil_infiltration_rate_per_day", 0.01f, 50.0f );
			cfg.ecology.soilDrainageRatePerDay = e.requireFloat( "soil_drainage_rate_per_day", 0.0f, 10.0f );
			cfg.ecology.evapotranspirationMmPerDay =
				e.requireFloat( "evapotranspiration_mm_per_day", 0.0f, 50.0f );
			cfg.ecology.riparianMoistureCoupling = e.requireFloat( "riparian_moisture_coupling", 0.0f, 2.0f );
			cfg.ecology.vegetationGrowthRatePerYear =
				e.requireFloat( "vegetation_growth_rate_per_year", 0.01f, 20.0f );
			cfg.ecology.canopyMaturationRatePerYear =
				e.requireFloat( "canopy_maturation_rate_per_year", 0.005f, 10.0f );
			cfg.ecology.ashFertilizationBoost = e.requireFloat( "ash_fertilization_boost", 0.0f, 5.0f );
			cfg.ecology.ashDecayRatePerYear = e.requireFloat( "ash_decay_rate_per_year", 0.01f, 10.0f );
			cfg.ecology.pollinatorGrowthBoost = e.requireFloat( "pollinator_growth_boost", 0.0f, 2.0f );
			cfg.ecology.pioneerBiomassThreshold = e.requireFloat( "pioneer_biomass_threshold", 0.01f, 0.9f );
			cfg.ecology.shrubCanopyThreshold = e.requireFloat( "shrub_canopy_threshold", 0.02f, 0.9f );
			cfg.ecology.youngForestCanopyThreshold =
				e.requireFloat( "young_forest_canopy_threshold", 0.05f, 0.95f );
			cfg.ecology.climaxCanopyThreshold = e.requireFloat( "climax_canopy_threshold", 0.1f, 0.99f );
			cfg.ecology.maxPreyPerKm2 = e.requireFloat( "max_prey_per_km2", 1.0f, 10000.0f );
			cfg.ecology.preyGrowthRatePerYear = e.requireFloat( "prey_growth_rate_per_year", 0.01f, 20.0f );
			cfg.ecology.predatorAttackRate = e.requireFloat( "predator_attack_rate", 0.0001f, 5.0f );
			cfg.ecology.predatorHandlingTimeYears =
				e.requireFloat( "predator_handling_time_years", 0.0001f, 5.0f );
			cfg.ecology.predatorConversionEfficiency =
				e.requireFloat( "predator_conversion_efficiency", 0.01f, 1.0f );
			cfg.ecology.predatorMortalityPerYear =
				e.requireFloat( "predator_mortality_per_year", 0.01f, 10.0f );
			cfg.ecology.predatorCrowdingCoeff = e.requireFloat( "predator_crowding_coeff", 0.0f, 1.0f );
			cfg.ecology.maxScavengerPerKm2 = e.requireFloat( "max_scavenger_per_km2", 1.0f, 5000.0f );
			cfg.ecology.scavengerGrowthRatePerYear =
				e.requireFloat( "scavenger_growth_rate_per_year", 0.01f, 20.0f );
			cfg.ecology.scavengerMortalityPerYear =
				e.requireFloat( "scavenger_mortality_per_year", 0.01f, 10.0f );
			cfg.ecology.maxPollinatorPerKm2 = e.requireFloat( "max_pollinator_per_km2", 1.0f, 50000.0f );
			cfg.ecology.pollinatorGrowthRatePerYear =
				e.requireFloat( "pollinator_growth_rate_per_year", 0.01f, 20.0f );
			cfg.ecology.pollinatorMortalityPerYear =
				e.requireFloat( "pollinator_mortality_per_year", 0.01f, 10.0f );
			cfg.ecology.migrationDiffusionRatePerYear =
				e.requireFloat( "migration_diffusion_rate_per_year", 0.0f, 20.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PlanetaryAndLivingEcologyConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<PlanetaryAndLivingEcologyConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"cross-field planetary/ecology configuration invariant violated",
			} );
		}
		return engine::core::configOk<PlanetaryAndLivingEcologyConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PlanetaryAndLivingEcologyConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PlanetaryAndLivingEcologyConfig>(
			"World/Planetary/PlanetaryAndLivingEcology" );
	}
};

static_assert( std::is_trivially_copyable_v<PlanetaryAndLivingEcologyConfig> );

namespace detail {

[[nodiscard]] inline double finiteOr( double v, double fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline float finiteOrF( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline float clamp01F( float v ) noexcept {
	return std::clamp( finiteOrF( v, 0.0f ), 0.0f, 1.0f );
}

// Magnus-Tetens saturation vapor pressure over liquid water (Pa) for temperature in Kelvin.
[[nodiscard]] inline double saturationVaporPressurePa( double tempK ) noexcept {
	const double tC = std::clamp( finiteOr( tempK, 288.15 ) - kZeroCelsiusKelvin, -80.0, 100.0 );
	return 610.94 * std::exp( ( 17.625 * tC ) / ( tC + 243.04 ) );
}

// Saturation specific humidity (kg/kg) from temperature (K) and air pressure (Pa).
[[nodiscard]] inline double saturationSpecificHumidity( double tempK, double pressurePa ) noexcept {
	const double es = saturationVaporPressurePa( tempK );
	const double p = std::max( finiteOr( pressurePa, kStdAtmPressurePa ), 100.0 );
	const double denom = std::max( p - 0.378 * es, 100.0 );
	return std::clamp( ( 0.622 * es ) / denom, 1.0e-6, 0.12 );
}

} // namespace detail

// 64-Bit Large World Coordinate Frame & Zero-Alloc Floating-Origin Rebase Controller.
class FloatingOriginFrame {
public:
	static constexpr uint32_t kInvalidListenerHandle = 0u;

	FloatingOriginFrame() noexcept = default;
	explicit FloatingOriginFrame( const LargeWorldConfig& cfg ) noexcept { configure( cfg ); }

	void configure( const LargeWorldConfig& cfg ) noexcept {
		sectorSizeM_ = std::max( 16.0, detail::finiteOr( cfg.sectorSizeM, 4096.0 ) );
		rebaseThresholdM_ = std::max( 1.0, detail::finiteOr( cfg.rebaseThresholdM, 2048.0 ) );
		maxExtentM_ = std::max( sectorSizeM_, detail::finiteOr( cfg.maxSupportedExtentM, 1.0e12 ) );
		origin_ = WorldCoord64{};
		cameraWorld_ = WorldCoord64{};
		shiftSequence_ = 0ull;
	}

	void reset() noexcept {
		origin_ = WorldCoord64{};
		cameraWorld_ = WorldCoord64{};
		shiftSequence_ = 0ull;
		clearListeners();
	}

	[[nodiscard]] double sectorSizeM() const noexcept { return sectorSizeM_; }
	[[nodiscard]] double rebaseThresholdM() const noexcept { return rebaseThresholdM_; }
	[[nodiscard]] double maxSupportedExtentM() const noexcept { return maxExtentM_; }
	[[nodiscard]] const WorldCoord64& origin() const noexcept { return origin_; }
	[[nodiscard]] const WorldCoord64& cameraWorld() const noexcept { return cameraWorld_; }
	[[nodiscard]] uint64_t shiftSequence() const noexcept { return shiftSequence_; }
	[[nodiscard]] uint32_t listenerCount() const noexcept { return activeListenerCount_; }

	[[nodiscard]] WorldCoord64 normalizeCoord( WorldCoord64 coord ) const noexcept {
		constexpr int64_t kMaxSectorIdx = 1LL << 60;
		constexpr double kMaxSectorIdxD = static_cast<double>( kMaxSectorIdx );
		auto normAxis = [&]( int64_t& sec, double& loc ) noexcept {
			sec = std::clamp( sec, -kMaxSectorIdx, kMaxSectorIdx );
			loc = detail::finiteOr( loc, 0.0 );
			const double maxLoc = kMaxSectorIdxD * sectorSizeM_;
			loc = std::clamp( loc, -maxLoc, maxLoc );
			const double shiftRaw = std::floor( loc / sectorSizeM_ + 0.5 );
			const double shiftD =
				std::isfinite( shiftRaw ) ? std::clamp( shiftRaw, -kMaxSectorIdxD, kMaxSectorIdxD ) : 0.0;
			const int64_t shift = static_cast<int64_t>( shiftD );
			const int64_t nextSec = std::clamp( sec + shift, -kMaxSectorIdx, kMaxSectorIdx );
			const int64_t appliedShift = nextSec - sec;
			sec = nextSec;
			loc -= static_cast<double>( appliedShift ) * sectorSizeM_;
		};
		normAxis( coord.sector.x, coord.localM.x );
		normAxis( coord.sector.y, coord.localM.y );
		normAxis( coord.sector.z, coord.localM.z );
		return coord;
	}

	[[nodiscard]] WorldCoord64 makeCoordFromAbsoluteMeters( const Double3& absM ) const noexcept {
		WorldCoord64 c{};
		c.localM = {
			detail::finiteOr( absM.x, 0.0 ),
			detail::finiteOr( absM.y, 0.0 ),
			detail::finiteOr( absM.z, 0.0 ),
		};
		return normalizeCoord( c );
	}

	[[nodiscard]] WorldCoord64 makeCoordFromSectorLocal( SectorIndex sector,
														 const Double3& localM ) const noexcept {
		return normalizeCoord( WorldCoord64{ sector, localM } );
	}

	[[nodiscard]] WorldCoord64 offsetCoord( const WorldCoord64& base, const Double3& deltaM ) const noexcept {
		WorldCoord64 out = base;
		out.localM += deltaM;
		return normalizeCoord( out );
	}

	[[nodiscard]] Double3 deltaMeters( const WorldCoord64& target, const WorldCoord64& ref ) const noexcept {
		const SectorIndex dSec = target.sector - ref.sector;
		return {
			static_cast<double>( dSec.x ) * sectorSizeM_ + ( target.localM.x - ref.localM.x ),
			static_cast<double>( dSec.y ) * sectorSizeM_ + ( target.localM.y - ref.localM.y ),
			static_cast<double>( dSec.z ) * sectorSizeM_ + ( target.localM.z - ref.localM.z ),
		};
	}

	[[nodiscard]] Double3 toAbsoluteMeters( const WorldCoord64& coord ) const noexcept {
		return {
			static_cast<double>( coord.sector.x ) * sectorSizeM_ + coord.localM.x,
			static_cast<double>( coord.sector.y ) * sectorSizeM_ + coord.localM.y,
			static_cast<double>( coord.sector.z ) * sectorSizeM_ + coord.localM.z,
		};
	}

	[[nodiscard]] simd_float3 toCameraRelativeFloat3( const WorldCoord64& target ) const noexcept {
		const Double3 d = deltaMeters( target, cameraWorld_ );
		return simd_float3{ static_cast<float>( d.x ), static_cast<float>( d.y ), static_cast<float>( d.z ) };
	}

	[[nodiscard]] simd_float3 toOriginRelativeFloat3( const WorldCoord64& target ) const noexcept {
		const Double3 d = deltaMeters( target, origin_ );
		return simd_float3{ static_cast<float>( d.x ), static_cast<float>( d.y ), static_cast<float>( d.z ) };
	}

	[[nodiscard]] WorldCoord64 fromOriginRelativeFloat3( simd_float3 localM ) const noexcept {
		return offsetCoord( origin_, Double3{ static_cast<double>( localM.x ), static_cast<double>( localM.y ),
											  static_cast<double>( localM.z ) } );
	}

	[[nodiscard]] CameraRelativeTransformGpu
	buildCameraRelativeTransformGpu( const WorldCoord64& target, simd_float4 rotQuat,
									 float uniformScale = 1.0f ) const noexcept {
		const simd_float3 rel = toCameraRelativeFloat3( target );
		CameraRelativeTransformGpu out{};
		out.relPosX = rel.x;
		out.relPosY = rel.y;
		out.relPosZ = rel.z;
		out.uniformScale = detail::finiteOrF( uniformScale, 1.0f );
		out.rotQuatX = detail::finiteOrF( rotQuat.x, 0.0f );
		out.rotQuatY = detail::finiteOrF( rotQuat.y, 0.0f );
		out.rotQuatZ = detail::finiteOrF( rotQuat.z, 0.0f );
		out.rotQuatW = detail::finiteOrF( rotQuat.w, 1.0f );
		return out;
	}

	[[nodiscard]] uint32_t registerShiftListener( OriginShiftCallbackFn fn, void* ctx ) noexcept {
		if ( fn == nullptr ) {
			return kInvalidListenerHandle;
		}
		for ( uint32_t i = 0u; i < kMaxOriginShiftListeners; ++i ) {
			if ( listeners_[i].handle == kInvalidListenerHandle ) {
				const uint32_t h = nextHandle_++;
				if ( nextHandle_ == kInvalidListenerHandle ) {
					nextHandle_ = 1u;
				}
				listeners_[i] = ListenerSlot{ fn, ctx, h };
				++activeListenerCount_;
				return h;
			}
		}
		return kInvalidListenerHandle;
	}

	bool unregisterShiftListener( uint32_t handle ) noexcept {
		if ( handle == kInvalidListenerHandle ) {
			return false;
		}
		for ( uint32_t i = 0u; i < kMaxOriginShiftListeners; ++i ) {
			if ( listeners_[i].handle == handle ) {
				listeners_[i] = ListenerSlot{};
				if ( activeListenerCount_ > 0u ) {
					--activeListenerCount_;
				}
				return true;
			}
		}
		return false;
	}

	void clearListeners() noexcept {
		listeners_.fill( ListenerSlot{} );
		activeListenerCount_ = 0u;
	}

	// Updates camera world position and snaps origin to camera sector when rebase threshold is crossed.
	bool updateCamera( const WorldCoord64& newCameraPos, OriginShiftEvent* outEvent = nullptr ) noexcept {
		cameraWorld_ = normalizeCoord( newCameraPos );
		const Double3 offsetFromOrigin = deltaMeters( cameraWorld_, origin_ );
		if ( length3( offsetFromOrigin ) < rebaseThresholdM_ ) {
			return false;
		}
		return forceRebaseToSector( cameraWorld_.sector, outEvent );
	}

	bool forceRebaseToSector( SectorIndex newSector, OriginShiftEvent* outEvent = nullptr ) noexcept {
		const WorldCoord64 newOrigin{ newSector, Double3{ 0.0, 0.0, 0.0 } };
		const Double3 shiftDelta = deltaMeters( newOrigin, origin_ );
		if ( newOrigin == origin_ ) {
			return false;
		}
		OriginShiftEvent ev{};
		ev.previousOriginSector = origin_.sector;
		ev.newOriginSector = newOrigin.sector;
		ev.previousOriginLocalM = origin_.localM;
		ev.newOriginLocalM = newOrigin.localM;
		ev.shiftDeltaM = shiftDelta;
		ev.shiftSequence = ++shiftSequence_;
		origin_ = newOrigin;
		if ( outEvent != nullptr ) {
			*outEvent = ev;
		}
		for ( uint32_t i = 0u; i < kMaxOriginShiftListeners; ++i ) {
			if ( listeners_[i].handle != kInvalidListenerHandle && listeners_[i].fn != nullptr ) {
				listeners_[i].fn( listeners_[i].ctx, ev );
			}
		}
		return true;
	}

private:
	struct ListenerSlot {
		OriginShiftCallbackFn fn = nullptr;
		void* ctx = nullptr;
		uint32_t handle = kInvalidListenerHandle;
	};

	double sectorSizeM_ = 4096.0;
	double rebaseThresholdM_ = 2048.0;
	double maxExtentM_ = 1.0e12;
	WorldCoord64 origin_{};
	WorldCoord64 cameraWorld_{};
	uint64_t shiftSequence_ = 0ull;
	uint32_t nextHandle_ = 1u;
	uint32_t activeListenerCount_ = 0u;
	std::array<ListenerSlot, kMaxOriginShiftListeners> listeners_{};
};

// Spherical / WGS84 Oblate Planet Geodesy, US76 Multi-Layer Atmosphere,
// Inverse-Square Gravity, Patched-Conic Orbital Propagation & Solar Ephemeris.
class SphericalPlanetModel {
public:
	SphericalPlanetModel() noexcept { configure( PlanetFrameConfig{} ); }
	explicit SphericalPlanetModel( const PlanetFrameConfig& cfg ) noexcept { configure( cfg ); }

	void configure( const PlanetFrameConfig& cfg ) noexcept {
		cfg_ = cfg;
		semiMajorAxisM_ =
			std::max( 1000.0, detail::finiteOr( cfg.equatorialRadiusM, kEarthEquatorialRadiusM ) );
		flattening_ = std::clamp( detail::finiteOr( cfg.flattening, kEarthFlatteningWgs84 ), 0.0, 0.49 );
		eccSq_ = flattening_ * ( 2.0 - flattening_ );
		semiMinorAxisM_ = semiMajorAxisM_ * ( 1.0 - flattening_ );
		meanRadiusM_ = ( 2.0 * semiMajorAxisM_ + semiMinorAxisM_ ) / 3.0;
		mu_ = std::max( 1.0e6, detail::finiteOr( cfg.gravitationalParameterM3S2, kEarthMuM3S2 ) );
		omega_ = detail::finiteOr( cfg.angularVelocityRadS, kEarthOmegaRadS );
		surfaceGravityMps2_ = mu_ / ( meanRadiusM_ * meanRadiusM_ );
		rebuildAtmosphereLayerBases();
	}

	[[nodiscard]] const PlanetFrameConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] double meanRadiusM() const noexcept { return meanRadiusM_; }
	[[nodiscard]] double semiMajorAxisM() const noexcept { return semiMajorAxisM_; }
	[[nodiscard]] double semiMinorAxisM() const noexcept { return semiMinorAxisM_; }
	[[nodiscard]] double eccentricitySquared() const noexcept { return eccSq_; }
	[[nodiscard]] double muM3S2() const noexcept { return mu_; }

	[[nodiscard]] Double3 geodeticToEcef( const GeodeticCoord& geo ) const noexcept {
		const double lat =
			std::clamp( detail::finiteOr( geo.latitudeRad, 0.0 ), -kPlanetaryHalfPi, kPlanetaryHalfPi );
		const double lon = detail::finiteOr( geo.longitudeRad, 0.0 );
		const double alt = detail::finiteOr( geo.altitudeM, 0.0 );
		const double sinLat = std::sin( lat );
		const double cosLat = std::cos( lat );
		const double sinLon = std::sin( lon );
		const double cosLon = std::cos( lon );
		const double n = semiMajorAxisM_ / std::sqrt( std::max( 1.0 - eccSq_ * sinLat * sinLat, 1.0e-12 ) );
		return {
			( n + alt ) * cosLat * cosLon,
			( n + alt ) * cosLat * sinLon,
			( n * ( 1.0 - eccSq_ ) + alt ) * sinLat,
		};
	}

	[[nodiscard]] GeodeticCoord ecefToGeodetic( const Double3& ecefM ) const noexcept {
		const double x = detail::finiteOr( ecefM.x, semiMajorAxisM_ );
		const double y = detail::finiteOr( ecefM.y, 0.0 );
		const double z = detail::finiteOr( ecefM.z, 0.0 );
		const double p = std::hypot( x, y );
		GeodeticCoord out{};
		if ( p < 1.0e-12 ) {
			out.longitudeRad = 0.0;
			out.latitudeRad = ( z >= 0.0 ) ? kPlanetaryHalfPi : -kPlanetaryHalfPi;
			out.altitudeM = std::abs( z ) - semiMinorAxisM_;
			return out;
		}
		out.longitudeRad = std::atan2( y, x );
		double lat = std::atan2( z, p * ( 1.0 - eccSq_ ) );
		double n = semiMajorAxisM_;
		for ( int iter = 0; iter < 10; ++iter ) {
			const double sinLat = std::sin( lat );
			n = semiMajorAxisM_ / std::sqrt( std::max( 1.0 - eccSq_ * sinLat * sinLat, 1.0e-12 ) );
			const double nextLat = std::atan2( z + eccSq_ * n * sinLat, p );
			if ( std::abs( nextLat - lat ) < 1.0e-14 ) {
				lat = nextLat;
				break;
			}
			lat = nextLat;
		}
		const double sinLat = std::sin( lat );
		const double cosLat = std::cos( lat );
		n = semiMajorAxisM_ / std::sqrt( std::max( 1.0 - eccSq_ * sinLat * sinLat, 1.0e-12 ) );
		out.latitudeRad = lat;
		if ( std::abs( cosLat ) >= 0.5 ) {
			out.altitudeM = p / cosLat - n;
		} else {
			out.altitudeM = z / sinLat - n * ( 1.0 - eccSq_ );
		}
		return out;
	}

	[[nodiscard]] EnuTangentFrame computeEnuFrame( const GeodeticCoord& geo ) const noexcept {
		const double lat =
			std::clamp( detail::finiteOr( geo.latitudeRad, 0.0 ), -kPlanetaryHalfPi, kPlanetaryHalfPi );
		const double lon = detail::finiteOr( geo.longitudeRad, 0.0 );
		const double sinLat = std::sin( lat );
		const double cosLat = std::cos( lat );
		const double sinLon = std::sin( lon );
		const double cosLon = std::cos( lon );

		EnuTangentFrame frame{};
		frame.east = { -sinLon, cosLon, 0.0 };
		frame.north = { -sinLat * cosLon, -sinLat * sinLon, cosLat };
		frame.up = { cosLat * cosLon, cosLat * sinLon, sinLat };
		frame.originEcefM = geodeticToEcef( geo );
		return frame;
	}

	[[nodiscard]] Double3 ecefToEnuOffset( const EnuTangentFrame& frame, const Double3& ecefM ) const noexcept {
		const Double3 d = ecefM - frame.originEcefM;
		return { dot3( d, frame.east ), dot3( d, frame.north ), dot3( d, frame.up ) };
	}

	[[nodiscard]] Double3 enuOffsetToEcef( const EnuTangentFrame& frame, const Double3& enuM ) const noexcept {
		return frame.originEcefM + frame.east * enuM.x + frame.north * enuM.y + frame.up * enuM.z;
	}

	[[nodiscard]] PlanetaryGravitySample sampleGravity( const Double3& ecefM ) const noexcept {
		PlanetaryGravitySample out{};
		const double rRaw = length3( ecefM );
		const double r = std::max( rRaw, 1.0 );
		out.radiusM = r;
		out.magnitudeMps2 = mu_ / ( r * r );
		if ( rRaw > 1.0e-6 ) {
			out.accelEcefMps2 = ecefM * ( -out.magnitudeMps2 / rRaw );
		} else {
			out.accelEcefMps2 = { 0.0, 0.0, 0.0 };
		}
		const GeodeticCoord geo = ecefToGeodetic( ecefM );
		out.altitudeM = geo.altitudeM;
		const double hPos = std::max( 0.0, out.altitudeM );
		out.horizonDistanceM = std::sqrt( hPos * ( 2.0 * meanRadiusM_ + hPos ) );
		out.escapeVelocityMps = std::sqrt( 2.0 * mu_ / r );
		return out;
	}

	// US Standard Atmosphere 1976 multi-layer profile (Troposphere -> Stratosphere -> Mesosphere ->
	// Thermosphere -> Exosphere) with continuous hydrostatic pressure & density across all layers.
	[[nodiscard]] AtmosphereSample sampleAtmosphere( double altitudeM ) const noexcept {
		const double z = detail::finiteOr( altitudeM, 0.0 );
		AtmosphereSample s{};
		s.altitudeM = z;

		const double r0 = meanRadiusM_;
		const double geopotentialH = ( z > -r0 * 0.5 ) ? ( r0 * z ) / ( r0 + z ) : -r0;

		if ( geopotentialH <= kLayerGeopotentialTopM[kStandardLayerCount - 1u] ) {
			size_t idx = 0u;
			for ( size_t i = 0u; i < kStandardLayerCount; ++i ) {
				idx = i;
				if ( geopotentialH <= kLayerGeopotentialTopM[i] ) {
					break;
				}
			}
			const double hBase = ( idx == 0u ) ? 0.0 : kLayerGeopotentialTopM[idx - 1u];
			const double lapse = kLayerLapseKPerM[idx];
			const double tBase = layerBaseTempK_[idx];
			const double pBase = layerBasePressPa_[idx];
			const double dh = geopotentialH - hBase;
			const double temp = std::max( 10.0, tBase + lapse * dh );
			double press = pBase;
			if ( std::abs( lapse ) > 1.0e-9 ) {
				const double exponent = -surfaceGravityMps2_ / ( kDryAirGasConstant * lapse );
				press = pBase * std::pow( temp / tBase, exponent );
			} else {
				press = pBase * std::exp( -( surfaceGravityMps2_ * dh ) / ( kDryAirGasConstant * tBase ) );
			}
			s.temperatureK = temp;
			s.pressurePa = std::max( 0.0, press );
			s.densityKgM3 = s.pressurePa / ( kDryAirGasConstant * temp );
			s.speedOfSoundMps = std::sqrt( kDryAirGamma * kDryAirGasConstant * temp );
			s.scaleHeightM = ( kDryAirGasConstant * temp ) / std::max( surfaceGravityMps2_, 1.0e-3 );
			s.layer = static_cast<uint32_t>( idx );
			return s;
		}

		// Upper atmosphere: continuous transition from mesopause (86 km) through thermosphere to exosphere.
		constexpr double kMesopauseGeomM = 86000.0;
		constexpr double kExosphereBaseGeomM = 500000.0;
		const double dz = std::max( 0.0, z - kMesopauseGeomM );
		const double tTop = mesopauseTempK_;
		const double pTop = mesopausePressPa_;
		const double tExo = std::max( tTop, cfg_.exosphereTempK );
		const double temp = tExo - ( tExo - tTop ) * std::exp( -dz / 120000.0 );

		const double g86 = mu_ / std::pow( meanRadiusM_ + kMesopauseGeomM, 2.0 );
		const double hBase = std::max( 1000.0, ( kDryAirGasConstant * tTop ) / std::max( g86, 1.0e-3 ) );
		const double hExo = std::max( hBase + 1000.0, cfg_.exosphereScaleHeightM );
		const double alpha = std::max( 0.01, ( hExo - hBase ) / ( kExosphereBaseGeomM - kMesopauseGeomM ) );
		const double integralInvH = std::log( 1.0 + ( alpha * dz ) / hBase ) / alpha;
		double press = pTop * std::exp( -integralInvH );
		if ( z > cfg_.atmosphereCutoffAltM ) {
			const double excess = z - cfg_.atmosphereCutoffAltM;
			press *= std::exp( -excess / hExo );
		}
		press = std::max( 0.0, press );

		s.temperatureK = temp;
		s.pressurePa = press;
		s.densityKgM3 = press / ( kDryAirGasConstant * temp );
		s.speedOfSoundMps = std::sqrt( kDryAirGamma * kDryAirGasConstant * temp );
		s.scaleHeightM = hBase + alpha * dz;
		s.layer = ( z >= kExosphereBaseGeomM ) ? kAtmoExosphere : kAtmoThermosphere;
		return s;
	}

	[[nodiscard]] OrbitalElements computeOrbitalElements( const OrbitalState& state,
														  double soiRadiusM = 1.0e12 ) const noexcept {
		OrbitalElements el{};
		const Double3 rVec = state.positionEcefM;
		const Double3 vVec = state.velocityEcefMps;
		const double r = length3( rVec );
		if ( r <= 1.0 || !isFinite3( rVec ) || !isFinite3( vVec ) ) {
			return el;
		}
		const double v2 = lengthSq3( vVec );
		const Double3 hVec = cross3( rVec, vVec );
		const double hMag = length3( hVec );
		const Double3 kAxis{ 0.0, 0.0, 1.0 };
		const Double3 nVec = cross3( kAxis, hVec );
		const double nMag = length3( nVec );
		const Double3 eVec = ( cross3( vVec, hVec ) / mu_ ) - ( rVec / r );
		const double e = length3( eVec );

		el.specificEnergyJPerKg = 0.5 * v2 - mu_ / r;
		el.specificAngularMomentumM2S = hMag;
		el.eccentricity = e;
		el.inSoi = ( r <= soiRadiusM ) ? 1u : 0u;
		el.boundOrbit = ( el.specificEnergyJPerKg < -1.0e-9 && e < 1.0 - 1.0e-9 ) ? 1u : 0u;

		if ( std::abs( el.specificEnergyJPerKg ) > 1.0e-9 ) {
			el.semiMajorAxisM = -mu_ / ( 2.0 * el.specificEnergyJPerKg );
		} else {
			el.semiMajorAxisM = 0.0;
		}

		const double semiLatus = ( hMag * hMag ) / mu_;
		el.periapsisRadiusM = semiLatus / std::max( 1.0 + e, 1.0e-9 );
		el.periapsisAltM = el.periapsisRadiusM - meanRadiusM_;
		if ( el.boundOrbit != 0u && el.semiMajorAxisM > 0.0 ) {
			el.apoapsisRadiusM = el.semiMajorAxisM * ( 1.0 + e );
			el.apoapsisAltM = el.apoapsisRadiusM - meanRadiusM_;
			el.orbitalPeriodSec =
				kPlanetaryTwoPi *
				std::sqrt( ( el.semiMajorAxisM * el.semiMajorAxisM * el.semiMajorAxisM ) / mu_ );
		}

		if ( hMag > 1.0e-9 ) {
			el.inclinationRad = std::acos( std::clamp( hVec.z / hMag, -1.0, 1.0 ) );
		}
		if ( nMag > 1.0e-9 ) {
			double raan = std::acos( std::clamp( nVec.x / nMag, -1.0, 1.0 ) );
			if ( nVec.y < 0.0 ) {
				raan = kPlanetaryTwoPi - raan;
			}
			el.raanRad = raan;
		}
		if ( nMag > 1.0e-9 && e > 1.0e-9 ) {
			double argP = std::acos( std::clamp( dot3( nVec, eVec ) / ( nMag * e ), -1.0, 1.0 ) );
			if ( eVec.z < 0.0 ) {
				argP = kPlanetaryTwoPi - argP;
			}
			el.argPeriapsisRad = argP;
		}
		if ( e > 1.0e-9 ) {
			double nu = std::acos( std::clamp( dot3( eVec, rVec ) / ( e * r ), -1.0, 1.0 ) );
			if ( dot3( rVec, vVec ) < 0.0 ) {
				nu = kPlanetaryTwoPi - nu;
			}
			el.trueAnomalyRad = nu;
		}
		return el;
	}

	[[nodiscard]] OrbitalState makeCircularOrbit( double altitudeM, double inclinationRad = 0.0,
												  double raanRad = 0.0, double argLatRad = 0.0,
												  double massKg = 1000.0, double ballisticCoeffKgM2 = 500.0,
												  double noseRadiusM = 1.0 ) const noexcept {
		return makeEllipticalOrbit( altitudeM, altitudeM, inclinationRad, raanRad, argLatRad, massKg,
									ballisticCoeffKgM2, noseRadiusM );
	}

	[[nodiscard]] OrbitalState makeEllipticalOrbit( double periapsisAltM, double apoapsisAltM,
													double inclinationRad = 0.0, double raanRad = 0.0,
													double argPeriapsisRad = 0.0, double massKg = 1000.0,
													double ballisticCoeffKgM2 = 500.0,
													double noseRadiusM = 1.0 ) const noexcept {
		const double rp =
			std::max( meanRadiusM_ + std::min( periapsisAltM, apoapsisAltM ), meanRadiusM_ + 1.0 );
		const double ra = std::max( meanRadiusM_ + std::max( periapsisAltM, apoapsisAltM ), rp );
		const double a = 0.5 * ( rp + ra );
		const double vp = std::sqrt( mu_ * ( 2.0 / rp - 1.0 / a ) );

		// Start at periapsis in perifocal frame (P = +X, Q = +Y), then rotate by (argP, inc, raan).
		const double cO = std::cos( raanRad );
		const double sO = std::sin( raanRad );
		const double ci = std::cos( inclinationRad );
		const double si = std::sin( inclinationRad );
		const double cw = std::cos( argPeriapsisRad );
		const double sw = std::sin( argPeriapsisRad );

		const Double3 pHat{ cO * cw - sO * sw * ci, sO * cw + cO * sw * ci, sw * si };
		const Double3 qHat{ -cO * sw - sO * cw * ci, -sO * sw + cO * cw * ci, cw * si };

		OrbitalState s{};
		s.positionEcefM = pHat * rp;
		s.velocityEcefMps = qHat * vp;
		s.massKg = std::max( 1.0, massKg );
		s.ballisticCoeffKgM2 = std::max( 1.0, ballisticCoeffKgM2 );
		s.noseRadiusM = std::max( 0.01, noseRadiusM );
		s.accumulatedHeatJPerM2 = 0.0;
		return s;
	}

	// Sutton-Graves (1971) convective stagnation aeroheating + bounded hypersonic radiative flux.
	[[nodiscard]] ReentryHeatingSample computeReentryHeating( const OrbitalState& state ) const noexcept {
		ReentryHeatingSample out{};
		const double r = length3( state.positionEcefM );
		const double alt = r - meanRadiusM_;
		out.altitudeM = alt;
		const AtmosphereSample atm = sampleAtmosphere( alt );
		out.airDensityKgM3 = atm.densityKgM3;

		const Double3 atmVel{ -omega_ * state.positionEcefM.y, omega_ * state.positionEcefM.x, 0.0 };
		const Double3 vRel = state.velocityEcefMps - atmVel;
		const double speed = length3( vRel );
		out.speedMps = speed;
		out.machNumber = speed / std::max( atm.speedOfSoundMps, 1.0 );
		out.dynamicPressurePa = 0.5 * atm.densityKgM3 * speed * speed;

		const double rn = std::max( state.noseRadiusM, 0.01 );
		out.convectiveHeatFluxWm2 =
			cfg_.suttonGravesCoeff * std::sqrt( atm.densityKgM3 / rn ) * speed * speed * speed;

		if ( speed > 6000.0 && atm.densityKgM3 > 0.0 ) {
			const double vScale = std::clamp( ( speed - 6000.0 ) / 5000.0, 0.0, 4.0 );
			out.radiativeHeatFluxWm2 = 4.736e4 * std::pow( rn, 0.5 ) * std::pow( atm.densityKgM3, 1.22 ) *
									   std::pow( vScale, 3.0 ) * 1.0e4;
		}
		out.totalHeatFluxWm2 = out.convectiveHeatFluxWm2 + out.radiativeHeatFluxWm2;
		out.dragAccelMps2 = out.dynamicPressurePa / std::max( state.ballisticCoeffKgM2, 1.0 );
		return out;
	}

	// Propagates orbit deterministically: Yoshida 4th-order symplectic in vacuum (exact L conservation),
	// RK4 with atmospheric drag and aeroheating accumulation inside the atmosphere.
	void propagateOrbit( OrbitalState& state, double totalDtSec,
						 bool includeAtmosphericDrag = false ) const noexcept {
		if ( !( totalDtSec > 0.0 ) || !std::isfinite( totalDtSec ) || !isFinite3( state.positionEcefM ) ||
			 !isFinite3( state.velocityEcefMps ) ) {
			return;
		}
		const double maxStep = std::max( 0.05, cfg_.orbitalSubstepSec );
		constexpr uint32_t kMaxOrbitSubsteps = 65536u;
		const double clampedDtSec = std::min( totalDtSec, static_cast<double>( kMaxOrbitSubsteps ) * maxStep );
		const double rawSteps = std::ceil( clampedDtSec / maxStep );
		const uint32_t steps = static_cast<uint32_t>( std::clamp(
			std::isfinite( rawSteps ) ? rawSteps : 1.0, 1.0, static_cast<double>( kMaxOrbitSubsteps ) ) );
		const double dt = clampedDtSec / static_cast<double>( steps );

		// Exact Yoshida (1990) 4th-order symplectic coefficients.
		constexpr double kCbrt2 = 1.25992104989487316477;
		constexpr double kW1 = 1.0 / ( 2.0 - kCbrt2 );
		constexpr double kW0 = -kCbrt2 * kW1;
		constexpr double kC1 = 0.5 * kW1;
		constexpr double kC2 = 0.5 * ( kW0 + kW1 );
		constexpr double kC3 = kC2;
		constexpr double kC4 = kC1;
		constexpr double kD1 = kW1;
		constexpr double kD2 = kW0;
		constexpr double kD3 = kW1;

		auto gravAccel = [&]( const Double3& p ) noexcept -> Double3 {
			const double r2 = std::max( lengthSq3( p ), 1.0 );
			const double r = std::sqrt( r2 );
			return p * ( -mu_ / ( r2 * r ) );
		};

		auto totalAccel = [&]( const Double3& p, const Double3& v ) noexcept -> Double3 {
			Double3 acc = gravAccel( p );
			if ( includeAtmosphericDrag ) {
				const double alt = length3( p ) - meanRadiusM_;
				if ( alt < cfg_.atmosphereCutoffAltM ) {
					const AtmosphereSample atm = sampleAtmosphere( alt );
					const Double3 atmVel{ -omega_ * p.y, omega_ * p.x, 0.0 };
					const Double3 vRel = v - atmVel;
					const double vMag = length3( vRel );
					if ( vMag > 1.0e-6 && atm.densityKgM3 > 0.0 ) {
						const double dragFactor =
							-0.5 * atm.densityKgM3 * vMag / std::max( state.ballisticCoeffKgM2, 1.0 );
						acc += vRel * dragFactor;
					}
				}
			}
			return acc;
		};

		for ( uint32_t i = 0u; i < steps; ++i ) {
			const double alt = length3( state.positionEcefM ) - meanRadiusM_;
			const bool useDrag = includeAtmosphericDrag && alt < cfg_.atmosphereCutoffAltM;
			if ( !useDrag ) {
				state.positionEcefM += state.velocityEcefMps * ( kC1 * dt );
				state.velocityEcefMps += gravAccel( state.positionEcefM ) * ( kD1 * dt );
				state.positionEcefM += state.velocityEcefMps * ( kC2 * dt );
				state.velocityEcefMps += gravAccel( state.positionEcefM ) * ( kD2 * dt );
				state.positionEcefM += state.velocityEcefMps * ( kC3 * dt );
				state.velocityEcefMps += gravAccel( state.positionEcefM ) * ( kD3 * dt );
				state.positionEcefM += state.velocityEcefMps * ( kC4 * dt );
			} else {
				const Double3 p0 = state.positionEcefM;
				const Double3 v0 = state.velocityEcefMps;
				const Double3 a0 = totalAccel( p0, v0 );

				const Double3 p1 = p0 + v0 * ( 0.5 * dt );
				const Double3 v1 = v0 + a0 * ( 0.5 * dt );
				const Double3 a1 = totalAccel( p1, v1 );

				const Double3 p2 = p0 + v1 * ( 0.5 * dt );
				const Double3 v2 = v0 + a1 * ( 0.5 * dt );
				const Double3 a2 = totalAccel( p2, v2 );

				const Double3 p3 = p0 + v2 * dt;
				const Double3 v3 = v0 + a2 * dt;
				const Double3 a3 = totalAccel( p3, v3 );

				state.positionEcefM = p0 + ( v0 + v1 * 2.0 + v2 * 2.0 + v3 ) * ( dt / 6.0 );
				state.velocityEcefMps = v0 + ( a0 + a1 * 2.0 + a2 * 2.0 + a3 ) * ( dt / 6.0 );

				const ReentryHeatingSample heat = computeReentryHeating( state );
				state.accumulatedHeatJPerM2 += heat.totalHeatFluxWm2 * dt;
			}
		}
	}

	// Selects the innermost patched-conic sphere of influence containing `posM`.
	[[nodiscard]] static uint32_t
	selectDominantPatchedConicBody( const Double3& posM, std::span<const PatchedConicBody> bodies ) noexcept {
		uint32_t bestId = 0u;
		double smallestSoi = std::numeric_limits<double>::max();
		bool found = false;
		for ( const auto& body : bodies ) {
			const double dist = length3( posM - body.positionM );
			if ( dist <= body.soiRadiusM && body.soiRadiusM < smallestSoi ) {
				smallestSoi = body.soiRadiusM;
				bestId = body.bodyId;
				found = true;
			}
		}
		if ( !found && !bodies.empty() ) {
			return bodies[0].bodyId;
		}
		return bestId;
	}

	// Astronomical solar declination, daylight duration, and clear-sky surface insolation.
	[[nodiscard]] SolarEphemerisSample evaluateSolarEphemeris( double dayOfYear, double solarTimeHours,
															   double latitudeRad,
															   double longitudeRad ) const noexcept {
		(void)longitudeRad;
		SolarEphemerisSample out{};
		const double yearDays = std::max( 1.0, cfg_.orbitalYearDays );
		double doy = std::fmod( detail::finiteOr( dayOfYear, cfg_.vernalEquinoxDay ), yearDays );
		if ( doy < 0.0 ) {
			doy += yearDays;
		}
		out.dayOfYear = doy;

		const double meanAnomaly = kPlanetaryTwoPi * ( doy - 3.0 ) / yearDays;
		const double solarLon = kPlanetaryTwoPi * ( doy - cfg_.vernalEquinoxDay ) / yearDays;
		const double obliquityRad = cfg_.axialTiltDeg * kPlanetaryDegToRad;
		const double decl =
			std::asin( std::clamp( std::sin( obliquityRad ) * std::sin( solarLon ), -1.0, 1.0 ) );
		out.solarDeclinationRad = decl;

		// Earth-like low-eccentricity seasonal flux modulation and equation of time.
		constexpr double kOrbitEcc = 0.0167086;
		out.earthSunDistanceAu = 1.0 - kOrbitEcc * std::cos( meanAnomaly );
		out.extraterrestrialFluxWm2 =
			cfg_.solarConstantWm2 / ( out.earthSunDistanceAu * out.earthSunDistanceAu );
		const double bAngle = kPlanetaryTwoPi * ( doy - 81.0 ) / yearDays;
		out.equationOfTimeSec =
			60.0 * ( 9.87 * std::sin( 2.0 * bAngle ) - 7.53 * std::cos( bAngle ) - 1.5 * std::sin( bAngle ) );

		const double lat = std::clamp( detail::finiteOr( latitudeRad, 0.0 ), -kPlanetaryHalfPi + 1.0e-5,
									   kPlanetaryHalfPi - 1.0e-5 );
		const double cosH0 = std::clamp( -std::tan( lat ) * std::tan( decl ), -1.0, 1.0 );
		out.daylightHours = ( 24.0 / kPlanetaryPi ) * std::acos( cosH0 );

		const double hourAngle = ( detail::finiteOr( solarTimeHours, 12.0 ) - 12.0 ) * ( kPlanetaryPi / 12.0 );
		const double sinEl =
			std::sin( lat ) * std::sin( decl ) + std::cos( lat ) * std::cos( decl ) * std::cos( hourAngle );
		out.solarElevationRad = std::asin( std::clamp( sinEl, -1.0, 1.0 ) );

		const double cosEl = std::max( std::cos( out.solarElevationRad ), 1.0e-6 );
		const double sinAz = -( std::cos( decl ) * std::sin( hourAngle ) ) / cosEl;
		const double cosAz = ( std::sin( decl ) - std::sin( lat ) * std::sin( out.solarElevationRad ) ) /
							 std::max( std::cos( lat ) * cosEl, 1.0e-6 );
		out.solarAzimuthRad = std::atan2( sinAz, cosAz );

		if ( sinEl > 0.0 ) {
			const double airMass = 1.0 / std::max( sinEl + 0.025 * std::exp( -11.0 * sinEl ), 0.05 );
			const double tau = std::pow( cfg_.atmosphericTransmittance, std::min( airMass, 8.0 ) );
			out.surfaceInsolationWm2 = out.extraterrestrialFluxWm2 * sinEl * tau;
		} else {
			out.surfaceInsolationWm2 = 0.0;
		}
		return out;
	}

private:
	static constexpr size_t kStandardLayerCount = 7u;
	// US Standard Atmosphere 1976 geopotential tops (m) and lapse rates (K/m).
	static constexpr std::array<double, kStandardLayerCount> kLayerGeopotentialTopM = {
		11000.0, 20000.0, 32000.0, 47000.0, 51000.0, 71000.0, 84852.0,
	};
	static constexpr std::array<double, kStandardLayerCount> kLayerLapseKPerM = {
		-0.0065, 0.0, 0.001, 0.0028, 0.0, -0.0028, -0.002,
	};

	void rebuildAtmosphereLayerBases() noexcept {
		double t = std::max( 50.0, detail::finiteOr( cfg_.seaLevelTempK, 288.15 ) );
		double p = std::max( 100.0, detail::finiteOr( cfg_.seaLevelPressurePa, kStdAtmPressurePa ) );
		double hPrev = 0.0;
		for ( size_t i = 0u; i < kStandardLayerCount; ++i ) {
			layerBaseTempK_[i] = t;
			layerBasePressPa_[i] = p;
			const double dh = kLayerGeopotentialTopM[i] - hPrev;
			const double lapse = kLayerLapseKPerM[i];
			const double tNext = std::max( 10.0, t + lapse * dh );
			if ( std::abs( lapse ) > 1.0e-9 ) {
				const double exponent = -surfaceGravityMps2_ / ( kDryAirGasConstant * lapse );
				p = p * std::pow( tNext / t, exponent );
			} else {
				p = p * std::exp( -( surfaceGravityMps2_ * dh ) / ( kDryAirGasConstant * t ) );
			}
			t = tNext;
			hPrev = kLayerGeopotentialTopM[i];
		}
		mesopauseTempK_ = t;
		mesopausePressPa_ = p;
	}

	PlanetFrameConfig cfg_{};
	double semiMajorAxisM_ = kEarthEquatorialRadiusM;
	double flattening_ = kEarthFlatteningWgs84;
	double eccSq_ = 0.0;
	double semiMinorAxisM_ = kEarthEquatorialRadiusM;
	double meanRadiusM_ = kEarthEquatorialRadiusM;
	double mu_ = kEarthMuM3S2;
	double omega_ = kEarthOmegaRadS;
	double surfaceGravityMps2_ = kStdGravityMps2;
	std::array<double, kStandardLayerCount> layerBaseTempK_{};
	std::array<double, kStandardLayerCount> layerBasePressPa_{};
	double mesopauseTempK_ = 186.946;
	double mesopausePressPa_ = 0.3734;
};

// Unified 64-Bit Planetary Large-World, Atmospheric Weather Fronts & Living Ecology Engine.
// Zero heap allocations in steady state, opt-in zero-cost when uninitialized/disabled,
// and live PhysicalFieldBus VelocityAndPressurePort + ThermalAndPhasePort producer integration.
class PlanetaryAndLivingEcologySystem {
public:
	PlanetaryAndLivingEcologySystem() noexcept = default;
	explicit PlanetaryAndLivingEcologySystem( const PlanetaryAndLivingEcologyConfig& cfg ) {
		initialize( cfg );
	}
	PlanetaryAndLivingEcologySystem( const PlanetaryAndLivingEcologySystem& ) = delete;
	PlanetaryAndLivingEcologySystem& operator=( const PlanetaryAndLivingEcologySystem& ) = delete;
	PlanetaryAndLivingEcologySystem( PlanetaryAndLivingEcologySystem&& ) = delete;
	PlanetaryAndLivingEcologySystem& operator=( PlanetaryAndLivingEcologySystem&& ) = delete;

	~PlanetaryAndLivingEcologySystem() noexcept { detachFromFieldBus(); }

	void initialize( const PlanetaryAndLivingEcologyConfig& cfg ) {
		detachFromFieldBus();
		config_ = cfg;
		simTimeSec_ = 0.0;
		stepAccumulatorSec_ = 0.0;
		dayOfYear_ = cfg.planet.vernalEquinoxDay;
		solarTimeHours_ = 12.0;
		weatherSteps_ = 0ull;
		ecologySteps_ = 0ull;
		cyclones_.fill( CycloneFeature{} );
		for ( auto& c : cyclones_ ) {
			c.active = 0u;
		}
		fronts_.fill( WeatherFrontFeature{} );
		for ( auto& f : fronts_ ) {
			f.active = 0u;
		}

		floatingOrigin_.configure( cfg.largeWorld );
		planet_.configure( cfg.planet );

		if ( !cfg.enabled ) {
			releaseStorage();
			initialized_ = true;
			enabled_ = false;
			return;
		}

		gridW_ = std::clamp( cfg.weather.gridWidth, 4u, kMaxWeatherGridDim );
		gridH_ = std::clamp( cfg.weather.gridHeight, 4u, kMaxWeatherGridDim );
		cellSizeM_ = std::max( 100.0f, cfg.weather.domainSizeM / static_cast<float>( gridW_ ) );
		const size_t totalCells = static_cast<size_t>( gridW_ ) * static_cast<size_t>( gridH_ );

		weatherCells_.assign( totalCells, WeatherCellState{} );
		weatherScratch_.assign( totalCells, WeatherCellState{} );
		ecologyCells_.assign( totalCells, EcologyCellState{} );
		ecologyScratch_.assign( totalCells, EcologyCellState{} );
		downstreamCell_.assign( totalCells, -1 );
		topoOrder_.resize( totalCells );

		const float baseTempK = static_cast<float>( cfg.planet.seaLevelTempK );
		const float basePressPa = static_cast<float>( cfg.planet.seaLevelPressurePa );
		const float baseQ = static_cast<float>( detail::saturationSpecificHumidity( baseTempK, basePressPa ) *
												static_cast<double>( cfg.weather.inflowRelativeHumidity ) );
		const float baseSnowlineM =
			std::max( 0.0f, ( baseTempK - static_cast<float>( kZeroCelsiusKelvin ) ) /
								std::max( cfg.weather.environmentalLapseRateKPerM, 1.0e-4f ) );

		for ( size_t i = 0u; i < totalCells; ++i ) {
			WeatherCellState& w = weatherCells_[i];
			w.elevationM = 0.0f;
			w.surfacePressurePa = basePressPa;
			w.temperatureK = baseTempK;
			w.specificHumidityKgKg = baseQ;
			w.cloudWaterKgKg = 0.0f;
			w.windEastMps = cfg.weather.backgroundWindEastMps;
			w.windNorthMps = cfg.weather.backgroundWindNorthMps;
			w.verticalVelMps = 0.0f;
			w.precipRateMmHr = 0.0f;
			w.snowRateMmHr = 0.0f;
			w.snowDepthM = 0.0f;
			w.lightningFlashRateHz = 0.0f;
			w.frontConvergencePerS = 0.0f;
			w.snowlineAltitudeM = baseSnowlineM;

			EcologyCellState& e = ecologyCells_[i];
			e.soilMoisture01 = 0.50f;
			e.surfaceWaterDepthM = 0.0f;
			e.riverDischargeM3S = 0.0f;
			e.ashNutrients01 = 0.0f;
			e.vegetationBiomass01 = 0.65f;
			e.canopyCover01 = 0.55f;
			e.successionAgeYears = 20.0f;
			e.detritusMass = 6.0f;
			e.preyDensity = cfg.ecology.maxPreyPerKm2 * 0.45f;
			e.predatorDensity = cfg.ecology.maxPreyPerKm2 * 0.08f;
			e.scavengerDensity = cfg.ecology.maxScavengerPerKm2 * 0.30f;
			e.pollinatorDensity = cfg.ecology.maxPollinatorPerKm2 * 0.50f;
			e.successionStage = classifySuccessionStage( e );
			e.biomeType = classifyBiome( w, e );
			topoOrder_[i] = static_cast<uint32_t>( i );
		}

		initialized_ = true;
		enabled_ = true;
		rebuildWatershedTopology();
	}

	void shutdown() noexcept {
		detachFromFieldBus();
		releaseStorage();
		floatingOrigin_.reset();
		initialized_ = false;
		enabled_ = false;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && enabled_; }
	[[nodiscard]] const PlanetaryAndLivingEcologyConfig& config() const noexcept { return config_; }
	[[nodiscard]] FloatingOriginFrame& floatingOrigin() noexcept { return floatingOrigin_; }
	[[nodiscard]] const FloatingOriginFrame& floatingOrigin() const noexcept { return floatingOrigin_; }
	[[nodiscard]] SphericalPlanetModel& planetModel() noexcept { return planet_; }
	[[nodiscard]] const SphericalPlanetModel& planetModel() const noexcept { return planet_; }

	[[nodiscard]] uint32_t gridWidth() const noexcept { return gridW_; }
	[[nodiscard]] uint32_t gridHeight() const noexcept { return gridH_; }
	[[nodiscard]] float cellSizeM() const noexcept { return cellSizeM_; }
	[[nodiscard]] double simTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] double dayOfYear() const noexcept { return dayOfYear_; }
	[[nodiscard]] double solarTimeHours() const noexcept { return solarTimeHours_; }

	void setCalendarTime( double dayOfYear, double solarTimeHours ) noexcept {
		const double yearDays = std::max( 1.0, config_.planet.orbitalYearDays );
		dayOfYear_ = std::fmod( detail::finiteOr( dayOfYear, config_.planet.vernalEquinoxDay ), yearDays );
		if ( dayOfYear_ < 0.0 ) {
			dayOfYear_ += yearDays;
		}
		solarTimeHours_ = std::fmod( detail::finiteOr( solarTimeHours, 12.0 ), 24.0 );
		if ( solarTimeHours_ < 0.0 ) {
			solarTimeHours_ += 24.0;
		}
	}

	[[nodiscard]] size_t allocatedHeapBytes() const noexcept {
		return weatherCells_.capacity() * sizeof( WeatherCellState ) +
			   weatherScratch_.capacity() * sizeof( WeatherCellState ) +
			   ecologyCells_.capacity() * sizeof( EcologyCellState ) +
			   ecologyScratch_.capacity() * sizeof( EcologyCellState ) +
			   downstreamCell_.capacity() * sizeof( int32_t ) + topoOrder_.capacity() * sizeof( uint32_t );
	}

	void setCellElevation( uint32_t x, uint32_t y, float elevationM ) noexcept {
		if ( !isEnabled() || x >= gridW_ || y >= gridH_ ) {
			return;
		}
		const uint32_t idx = y * gridW_ + x;
		const float elev = std::clamp( detail::finiteOrF( elevationM, 0.0f ), -12000.0f, 30000.0f );
		weatherCells_[idx].elevationM = elev;
		const AtmosphereSample atm = planet_.sampleAtmosphere( static_cast<double>( elev ) );
		weatherCells_[idx].temperatureK = static_cast<float>( atm.temperatureK );
		weatherCells_[idx].surfacePressurePa = static_cast<float>( atm.pressurePa );
		watershedDirty_ = true;
	}

	void setElevationField( std::span<const float> heightsM ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const size_t n = std::min( heightsM.size(), weatherCells_.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			const float elev = std::clamp( detail::finiteOrF( heightsM[i], 0.0f ), -12000.0f, 30000.0f );
			weatherCells_[i].elevationM = elev;
			const AtmosphereSample atm = planet_.sampleAtmosphere( static_cast<double>( elev ) );
			weatherCells_[i].temperatureK = static_cast<float>( atm.temperatureK );
			weatherCells_[i].surfacePressurePa = static_cast<float>( atm.pressurePa );
		}
		rebuildWatershedTopology();
	}

	// Precomputes D8 steepest-descent watershed graph and top-to-bottom drainage order (0 heap allocs).
	void rebuildWatershedTopology() noexcept {
		if ( !isEnabled() ) {
			return;
		}
		static constexpr int32_t kDx[8] = { -1, 0, 1, -1, 1, -1, 0, 1 };
		static constexpr int32_t kDy[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };
		static constexpr float kDistScale[8] = { 1.41421356f, 1.0f,		   1.41421356f, 1.0f,
												 1.0f,		  1.41421356f, 1.0f,		1.41421356f };

		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const uint32_t idx = y * gridW_ + x;
				topoOrder_[idx] = idx;
				const float hCenter = weatherCells_[idx].elevationM;
				float bestSlope = 0.0f;
				int32_t bestNeighbor = -1;
				for ( int d = 0; d < 8; ++d ) {
					const int32_t nx = static_cast<int32_t>( x ) + kDx[d];
					const int32_t ny = static_cast<int32_t>( y ) + kDy[d];
					if ( nx < 0 || ny < 0 || nx >= static_cast<int32_t>( gridW_ ) ||
						 ny >= static_cast<int32_t>( gridH_ ) ) {
						continue;
					}
					const uint32_t nIdx = static_cast<uint32_t>( ny ) * gridW_ + static_cast<uint32_t>( nx );
					const float slope = ( hCenter - weatherCells_[nIdx].elevationM ) / kDistScale[d];
					if ( slope > bestSlope ) {
						bestSlope = slope;
						bestNeighbor = static_cast<int32_t>( nIdx );
					}
				}
				downstreamCell_[idx] = bestNeighbor;
			}
		}

		// Sort descending by elevation (tie-break by cell index for strict determinism).
		std::sort( topoOrder_.begin(), topoOrder_.end(), [&]( uint32_t a, uint32_t b ) noexcept {
			const float ha = weatherCells_[a].elevationM;
			const float hb = weatherCells_[b].elevationM;
			if ( ha != hb ) {
				return ha > hb;
			}
			return a < b;
		} );
		watershedDirty_ = false;
	}

	bool addCyclone( const CycloneFeature& cyclone ) noexcept {
		for ( auto& slot : cyclones_ ) {
			if ( slot.active == 0u ) {
				slot = cyclone;
				slot.active = 1u;
				return true;
			}
		}
		return false;
	}

	void clearCyclones() noexcept {
		for ( auto& slot : cyclones_ ) {
			slot.active = 0u;
		}
	}

	bool addWeatherFront( const WeatherFrontFeature& front ) noexcept {
		for ( auto& slot : fronts_ ) {
			if ( slot.active == 0u ) {
				slot = front;
				const float len = std::hypot( slot.normalEast, slot.normalNorth );
				if ( len > 1.0e-5f ) {
					slot.normalEast /= len;
					slot.normalNorth /= len;
				} else {
					slot.normalEast = 1.0f;
					slot.normalNorth = 0.0f;
				}
				slot.active = 1u;
				return true;
			}
		}
		return false;
	}

	void clearWeatherFronts() noexcept {
		for ( auto& slot : fronts_ ) {
			slot.active = 0u;
		}
	}

	// Stand-replacing wildfire disturbance: resets burned cells to Ash succession stage with nutrient pulse.
	void igniteWildfire( uint32_t centerX, uint32_t centerY, float radiusCells, float severity01 ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const float rad = std::max( 0.5f, detail::finiteOrF( radiusCells, 2.0f ) );
		const float sev = detail::clamp01F( severity01 );
		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const float dx = static_cast<float>( x ) - static_cast<float>( centerX );
				const float dy = static_cast<float>( y ) - static_cast<float>( centerY );
				const float dist = std::hypot( dx, dy );
				if ( dist > rad ) {
					continue;
				}
				const float falloff = 1.0f - ( dist / ( rad + 0.001f ) );
				const float burn = std::clamp( sev * ( 0.35f + 0.65f * falloff ), 0.0f, 1.0f );
				const uint32_t idx = y * gridW_ + x;
				EcologyCellState& e = ecologyCells_[idx];
				const float burnedMass = e.vegetationBiomass01 * burn;
				e.vegetationBiomass01 = std::max( 0.005f, e.vegetationBiomass01 * ( 1.0f - 0.98f * burn ) );
				e.canopyCover01 = std::max( 0.0f, e.canopyCover01 * ( 1.0f - burn ) );
				e.ashNutrients01 = std::clamp( e.ashNutrients01 + 0.95f * burn, 0.0f, 1.0f );
				e.detritusMass = std::min( 100.0f, e.detritusMass + 12.0f * burnedMass );
				if ( burn >= 0.6f ) {
					e.successionAgeYears = 0.0f;
					e.successionStage = kSuccessionAsh;
					e.biomeType = kBiomeScorchedAsh;
				} else {
					e.successionAgeYears *= ( 1.0f - burn );
					e.successionStage = classifySuccessionStage( e );
					e.biomeType = classifyBiome( weatherCells_[idx], e );
				}
				e.preyDensity *= ( 1.0f - 0.5f * burn );
				e.pollinatorDensity *= ( 1.0f - 0.6f * burn );
			}
		}
	}

	void setCellEcology( uint32_t x, uint32_t y, const EcologyCellState& state ) noexcept {
		if ( !isEnabled() || x >= gridW_ || y >= gridH_ ) {
			return;
		}
		const uint32_t idx = y * gridW_ + x;
		ecologyCells_[idx] = state;
		ecologyCells_[idx].successionStage = classifySuccessionStage( ecologyCells_[idx] );
		ecologyCells_[idx].biomeType = classifyBiome( weatherCells_[idx], ecologyCells_[idx] );
	}

	void setCellWeather( uint32_t x, uint32_t y, const WeatherCellState& state ) noexcept {
		if ( !isEnabled() || x >= gridW_ || y >= gridH_ ) {
			return;
		}
		weatherCells_[y * gridW_ + x] = state;
	}

	[[nodiscard]] const WeatherCellState& weatherCell( uint32_t x, uint32_t y ) const noexcept {
		const uint32_t cx = std::min( x, gridW_ - 1u );
		const uint32_t cy = std::min( y, gridH_ - 1u );
		return weatherCells_[cy * gridW_ + cx];
	}

	[[nodiscard]] const EcologyCellState& ecologyCell( uint32_t x, uint32_t y ) const noexcept {
		const uint32_t cx = std::min( x, gridW_ - 1u );
		const uint32_t cy = std::min( y, gridH_ - 1u );
		return ecologyCells_[cy * gridW_ + cx];
	}

	[[nodiscard]] std::span<const WeatherCellState> weatherGrid() const noexcept { return weatherCells_; }
	[[nodiscard]] std::span<const EcologyCellState> ecologyGrid() const noexcept { return ecologyCells_; }

	// Deterministic fixed-step simulation advance (0 steady-state heap allocations).
	uint32_t step( double dtSec ) noexcept {
		if ( !isEnabled() || !( dtSec > 0.0 ) || !std::isfinite( dtSec ) ) {
			return 0u;
		}
		const double fixedDt = std::max( 0.01, config_.fixedStepSec );
		const uint32_t maxSubsteps = std::max( 1u, config_.maxSubstepsPerTick );
		const double maxAccumSec = static_cast<double>( maxSubsteps ) * fixedDt;
		if ( !std::isfinite( stepAccumulatorSec_ ) || stepAccumulatorSec_ < 0.0 ) {
			stepAccumulatorSec_ = 0.0;
		}
		stepAccumulatorSec_ = std::min( stepAccumulatorSec_ + dtSec, maxAccumSec );
		uint32_t executed = 0u;
		while ( stepAccumulatorSec_ >= fixedDt && executed < maxSubsteps ) {
			stepWeatherFixed( fixedDt );
			const double ecoDays = fixedDt * config_.ecology.ecologyDaysPerSimSec;
			if ( ecoDays > 0.0 ) {
				stepEcologyFixed( ecoDays );
			}
			stepAccumulatorSec_ -= fixedDt;
			simTimeSec_ += fixedDt;
			++executed;
		}
		return executed;
	}

	// Advances mesoscale atmospheric grid by one deterministic fixed step (0 heap allocs).
	void stepWeatherFixed( double dtSec ) noexcept {
		if ( !isEnabled() || !( dtSec > 0.0 ) ) {
			return;
		}
		const float dt = static_cast<float>( dtSec );
		const float dx = cellSizeM_;
		const float halfDomain = 0.5f * config_.weather.domainSizeM;
		const float baseTempK = static_cast<float>( config_.planet.seaLevelTempK );
		const float basePressPa = static_cast<float>( config_.planet.seaLevelPressurePa );
		const float lapse = config_.weather.environmentalLapseRateKPerM;

		// Advance astronomical calendar clock.
		const double deltaDays = dtSec / kSecondsPerDay;
		const double yearDays = std::max( 1.0, config_.planet.orbitalYearDays );
		dayOfYear_ = std::fmod( dayOfYear_ + deltaDays, yearDays );
		solarTimeHours_ = std::fmod( solarTimeHours_ + dtSec / 3600.0, 24.0 );

		// Advect cyclone & front feature positions with their steering speeds.
		for ( auto& cyc : cyclones_ ) {
			if ( cyc.active != 0u ) {
				cyc.centerXM += cyc.steeringVelEastMps * dt;
				cyc.centerYM += cyc.steeringVelNorthMps * dt;
			}
		}
		for ( auto& fr : fronts_ ) {
			if ( fr.active != 0u ) {
				fr.anchorXM += fr.normalEast * fr.propagationSpeedMps * dt;
				fr.anchorYM += fr.normalNorth * fr.propagationSpeedMps * dt;
			}
		}

		// 1. Evaluate synoptic sea-level-equivalent pressure field (background + cyclones + fronts).
		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			const float posY = ( static_cast<float>( y ) + 0.5f ) * dx - halfDomain;
			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const float posX = ( static_cast<float>( x ) + 0.5f ) * dx - halfDomain;
				const uint32_t idx = y * gridW_ + x;
				float seaLevelP = basePressPa;
				for ( const auto& cyc : cyclones_ ) {
					if ( cyc.active == 0u ) {
						continue;
					}
					const float rx = posX - cyc.centerXM;
					const float ry = posY - cyc.centerYM;
					const float rCore = std::max( cyc.coreRadiusM, dx );
					const float r2 = ( rx * rx + ry * ry ) / ( 2.0f * rCore * rCore );
					seaLevelP -= cyc.pressureDropPa * std::exp( -std::min( r2, 40.0f ) );
				}
				for ( const auto& fr : fronts_ ) {
					if ( fr.active == 0u ) {
						continue;
					}
					const float dist =
						( posX - fr.anchorXM ) * fr.normalEast + ( posY - fr.anchorYM ) * fr.normalNorth;
					const float hw = std::max( fr.halfWidthM, dx );
					const float s = dist / hw;
					seaLevelP -= fr.pressureTroughPa * std::exp( -std::min( s * s, 40.0f ) );
				}
				weatherScratch_[idx].surfacePressurePa = std::clamp( seaLevelP, 70000.0f, 115000.0f );
			}
		}

		// 2. Exact 2x2 implicit Coriolis + Ekman drag wind solve (unconditionally stable in both hemispheres).
		const float refLatRad = config_.weather.referenceLatitudeDeg * static_cast<float>( kPlanetaryDegToRad );
		const float metersPerRadLat = static_cast<float>( planet_.meanRadiusM() );
		const float dragK = config_.weather.surfaceDragPerS;
		const float bgU = config_.weather.backgroundWindEastMps;
		const float bgV = config_.weather.backgroundWindNorthMps;
		const float maxWind = config_.weather.maxWindSpeedMps;

		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			const float posY = ( static_cast<float>( y ) + 0.5f ) * dx - halfDomain;
			const float cellLatRad =
				std::clamp( refLatRad + posY / metersPerRadLat, -static_cast<float>( kPlanetaryHalfPi ),
							static_cast<float>( kPlanetaryHalfPi ) );
			const float coriolisF =
				static_cast<float>( 2.0 * config_.planet.angularVelocityRadS ) * std::sin( cellLatRad );
			const uint32_t ym = ( y > 0u ) ? ( y - 1u ) : 0u;
			const uint32_t yp = ( y + 1u < gridH_ ) ? ( y + 1u ) : ( gridH_ - 1u );

			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const float posX = ( static_cast<float>( x ) + 0.5f ) * dx - halfDomain;
				const uint32_t xm = ( x > 0u ) ? ( x - 1u ) : 0u;
				const uint32_t xp = ( x + 1u < gridW_ ) ? ( x + 1u ) : ( gridW_ - 1u );
				const uint32_t idx = y * gridW_ + x;

				const float dPdx = ( weatherScratch_[y * gridW_ + xp].surfacePressurePa -
									 weatherScratch_[y * gridW_ + xm].surfacePressurePa ) *
								   ( ( xp > xm ) ? ( 1.0f / ( static_cast<float>( xp - xm ) * dx ) ) : 0.0f );
				const float dPdy = ( weatherScratch_[yp * gridW_ + x].surfacePressurePa -
									 weatherScratch_[ym * gridW_ + x].surfacePressurePa ) *
								   ( ( yp > ym ) ? ( 1.0f / ( static_cast<float>( yp - ym ) * dx ) ) : 0.0f );

				const float rho = std::max(
					0.3f, weatherCells_[idx].surfacePressurePa /
							  static_cast<float>( kDryAirGasConstant *
												  std::max( 180.0f, weatherCells_[idx].temperatureK ) ) );
				const float pgfX = -dPdx / rho;
				const float pgfY = -dPdy / rho;

				// Frontal cross-front convergent forcing.
				float frontU = 0.0f;
				float frontV = 0.0f;
				for ( const auto& fr : fronts_ ) {
					if ( fr.active == 0u ) {
						continue;
					}
					const float dist =
						( posX - fr.anchorXM ) * fr.normalEast + ( posY - fr.anchorYM ) * fr.normalNorth;
					const float hw = std::max( fr.halfWidthM, dx );
					const float envelope = std::exp( -std::min( ( dist * dist ) / ( 4.0f * hw * hw ), 40.0f ) );
					const float convForce = -fr.convergenceVelMps * std::tanh( dist / hw ) * envelope;
					frontU += convForce * fr.normalEast;
					frontV += convForce * fr.normalNorth;
				}

				const float uPrevAnom = weatherCells_[idx].windEastMps - ( bgU + frontU );
				const float vPrevAnom = weatherCells_[idx].windNorthMps - ( bgV + frontV );
				const float aMat = 1.0f + dragK * dt;
				const float bMat = coriolisF * dt;
				const float invDet = 1.0f / ( aMat * aMat + bMat * bMat );
				const float rx = uPrevAnom + dt * pgfX;
				const float ry = vPrevAnom + dt * pgfY;

				float uNew = bgU + frontU + ( aMat * rx + bMat * ry ) * invDet;
				float vNew = bgV + frontV + ( -bMat * rx + aMat * ry ) * invDet;
				const float speed = std::hypot( uNew, vNew );
				if ( speed > maxWind && speed > 1.0e-5f ) {
					const float scale = maxWind / speed;
					uNew *= scale;
					vNew *= scale;
				}
				weatherScratch_[idx].windEastMps = uNew;
				weatherScratch_[idx].windNorthMps = vNew;
			}
		}

		// 3. Semi-Lagrangian advection of temperature, specific humidity & cloud water + orographic/frontal
		// physics.
		const SolarEphemerisSample sunRef = planet_.evaluateSolarEphemeris(
			dayOfYear_, solarTimeHours_, static_cast<double>( refLatRad ),
			static_cast<double>( config_.weather.referenceLongitudeDeg ) * kPlanetaryDegToRad );
		const float inflowQ =
			static_cast<float>( detail::saturationSpecificHumidity( baseTempK, basePressPa ) *
								static_cast<double>( config_.weather.inflowRelativeHumidity ) );

		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			const float posY = ( static_cast<float>( y ) + 0.5f ) * dx - halfDomain;
			const uint32_t ym = ( y > 0u ) ? ( y - 1u ) : 0u;
			const uint32_t yp = ( y + 1u < gridH_ ) ? ( y + 1u ) : ( gridH_ - 1u );

			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const float posX = ( static_cast<float>( x ) + 0.5f ) * dx - halfDomain;
				const uint32_t xm = ( x > 0u ) ? ( x - 1u ) : 0u;
				const uint32_t xp = ( x + 1u < gridW_ ) ? ( x + 1u ) : ( gridW_ - 1u );
				const uint32_t idx = y * gridW_ + x;

				const float u = weatherScratch_[idx].windEastMps;
				const float v = weatherScratch_[idx].windNorthMps;
				const float srcX = static_cast<float>( x ) - ( u * dt ) / dx;
				const float srcY = static_cast<float>( y ) - ( v * dt ) / dx;

				float advTheta = baseTempK;
				float advQ = inflowQ;
				float advCloud = 0.0f;
				if ( srcX < 0.0f || srcY < 0.0f || srcX > static_cast<float>( gridW_ - 1u ) ||
					 srcY > static_cast<float>( gridH_ - 1u ) ) {
					// Marine/synoptic boundary inflow condition (conserved potential temperature).
					advTheta = baseTempK;
					advQ = inflowQ;
					advCloud = 0.0f;
				} else {
					const WeatherCellState sampled = sampleGridBilinearRaw( weatherCells_, srcX, srcY );
					advTheta = sampled.temperatureK + lapse * sampled.elevationM;
					advQ = sampled.specificHumidityKgKg;
					advCloud = sampled.cloudWaterKgKg;
				}

				// Add moisture source near cyclone core and thermal contrast across fronts.
				float frontTempBias = 0.0f;
				for ( const auto& cyc : cyclones_ ) {
					if ( cyc.active == 0u ) {
						continue;
					}
					const float rx = posX - cyc.centerXM;
					const float ry = posY - cyc.centerYM;
					const float rCore = std::max( cyc.coreRadiusM, dx );
					const float w =
						std::exp( -std::min( ( rx * rx + ry * ry ) / ( 2.0f * rCore * rCore ), 40.0f ) );
					advQ += cyc.moistureBoostKgKg * w * std::min( 1.0f, dt * 0.002f );
				}
				for ( const auto& fr : fronts_ ) {
					if ( fr.active == 0u ) {
						continue;
					}
					const float dist =
						( posX - fr.anchorXM ) * fr.normalEast + ( posY - fr.anchorYM ) * fr.normalNorth;
					const float hw = std::max( fr.halfWidthM, dx );
					frontTempBias += 0.5f * fr.tempContrastK * std::tanh( dist / hw );
				}

				// Terrain slope orographic lift + horizontal wind convergence lift.
				const float dhDx =
					( weatherCells_[y * gridW_ + xp].elevationM - weatherCells_[y * gridW_ + xm].elevationM ) *
					( ( xp > xm ) ? ( 1.0f / ( static_cast<float>( xp - xm ) * dx ) ) : 0.0f );
				const float dhDy =
					( weatherCells_[yp * gridW_ + x].elevationM - weatherCells_[ym * gridW_ + x].elevationM ) *
					( ( yp > ym ) ? ( 1.0f / ( static_cast<float>( yp - ym ) * dx ) ) : 0.0f );
				const float wOro = config_.weather.orographicLiftGain * ( u * dhDx + v * dhDy );

				const float duDx = ( weatherScratch_[y * gridW_ + xp].windEastMps -
									 weatherScratch_[y * gridW_ + xm].windEastMps ) *
								   ( ( xp > xm ) ? ( 1.0f / ( static_cast<float>( xp - xm ) * dx ) ) : 0.0f );
				const float dvDy = ( weatherScratch_[yp * gridW_ + x].windNorthMps -
									 weatherScratch_[ym * gridW_ + x].windNorthMps ) *
								   ( ( yp > ym ) ? ( 1.0f / ( static_cast<float>( yp - ym ) * dx ) ) : 0.0f );
				const float convergence = -( duDx + dvDy );
				const float wFront = config_.weather.frontConvergenceLiftM * std::max( 0.0f, convergence );
				const float wTotal = std::clamp( wOro + wFront, -15.0f, 25.0f );

				// Conserved potential-temperature advection with elevation lapse + lifted parcel condensation.
				const float elev = weatherCells_[idx].elevationM;
				const float solarBoostK = static_cast<float>( sunRef.surfaceInsolationWm2 ) * 0.002f;
				const float targetTheta = baseTempK + frontTempBias + solarBoostK;
				const float relaxAlpha =
					1.0f - std::exp( -std::max( config_.weather.pressureRelaxationPerS * 2.0f, 0.0f ) * dt );
				const float thetaK = advTheta + relaxAlpha * ( targetTheta - advTheta );
				float tempK = std::clamp( thetaK - lapse * elev, 180.0f, 345.0f );
				const float parcelLiftM = std::clamp( wTotal * 450.0f, -800.0f, 2500.0f );
				const float parcelTempK = std::clamp( tempK - lapse * parcelLiftM, 180.0f, 345.0f );

				// Adjust pressure for terrain elevation via barometric ratio.
				const AtmosphereSample atmElev = planet_.sampleAtmosphere( static_cast<double>( elev ) );
				const float elevRatio = static_cast<float>(
					atmElev.pressurePa / std::max( config_.planet.seaLevelPressurePa, 100.0 ) );
				const float localPressPa =
					std::max( 10000.0f, weatherScratch_[idx].surfacePressurePa * elevRatio );

				// Clausius-Clapeyron condensation, leeward Foehn evaporation, and precipitation autoconversion.
				const float qSat = static_cast<float>( detail::saturationSpecificHumidity(
					static_cast<double>( parcelTempK ), static_cast<double>( localPressPa ) ) );
				float q = std::clamp( advQ, 1.0e-5f, 0.08f );
				float cloud = std::clamp( advCloud, 0.0f, 0.05f );

				if ( q > qSat ) {
					const float excess = q - qSat;
					const float liftBoost = 1.0f + std::max( 0.0f, wTotal ) * 1.5f;
					const float condFrac =
						1.0f - std::exp( -config_.weather.condensationRatePerS * liftBoost * dt );
					const float dCond = excess * condFrac;
					q -= dCond;
					cloud += dCond;
					// Latent heat release increases potential temperature (driving leeward Foehn warming).
					tempK = std::clamp(
						tempK +
							dCond * static_cast<float>( kWaterLatentHeatVap / kDryAirHeatCapacityCp ) * 0.25f,
						180.0f, 345.0f );
				} else if ( cloud > 0.0f ) {
					const float dryBoost = 1.0f + std::max( 0.0f, -wTotal ) * 3.0f;
					const float evapFrac =
						1.0f - std::exp( -config_.weather.evaporationRatePerS * dryBoost * dt );
					const float dEvap = std::min( cloud, ( qSat - q ) * evapFrac );
					cloud -= dEvap;
					q += dEvap;
				}

				const float autoFrac = 1.0f - std::exp( -config_.weather.precipAutoconversionPerS * dt );
				const float precipKgKg = cloud * autoFrac;
				cloud = std::max( 0.0f, cloud - precipKgKg );

				// Convert column condensate fallout (effective 3000 m column air mass ~ 3600 kg/m^2) to mm/hr.
				constexpr float kEffectiveColumnMassKgM2 = 3600.0f;
				const float precipMmHr =
					( dt > 0.0f )
						? std::clamp( ( precipKgKg * kEffectiveColumnMassKgM2 / dt ) * 3600.0f, 0.0f, 250.0f )
						: 0.0f;

				const float seaLevelT = tempK + lapse * elev;
				const float snowlineM =
					std::max( 0.0f, ( seaLevelT - static_cast<float>( kZeroCelsiusKelvin ) ) /
										std::max( lapse, 1.0e-4f ) );

				float snowRateMmHr = 0.0f;
				float snowDepthM = weatherCells_[idx].snowDepthM;
				if ( tempK <= static_cast<float>( kZeroCelsiusKelvin ) ) {
					snowRateMmHr = precipMmHr;
					// Snow-water equivalent ratio ~10:1 -> 1 mm/hr SWE = 0.01 m/hr snow depth.
					snowDepthM = std::min( 25.0f, snowDepthM + ( snowRateMmHr * 0.01f ) * ( dt / 3600.0f ) );
				} else if ( snowDepthM > 0.0f ) {
					const float meltM =
						( tempK - static_cast<float>( kZeroCelsiusKelvin ) ) * 0.0005f * ( dt / 3600.0f );
					snowDepthM = std::max( 0.0f, snowDepthM - meltM );
				}

				const float convectiveFactor = std::max( 0.0f, wTotal ) * ( cloud * 1000.0f ) *
											   ( 1.0f + std::max( 0.0f, convergence ) * 2000.0f );
				const float lightningHz =
					std::clamp( config_.weather.lightningCapeCoeff * convectiveFactor, 0.0f, 20.0f );

				WeatherCellState& dst = weatherScratch_[idx];
				dst.elevationM = elev;
				dst.surfacePressurePa = localPressPa;
				dst.temperatureK = tempK;
				dst.specificHumidityKgKg = q;
				dst.cloudWaterKgKg = cloud;
				dst.verticalVelMps = wTotal;
				dst.precipRateMmHr = precipMmHr;
				dst.snowRateMmHr = snowRateMmHr;
				dst.snowDepthM = snowDepthM;
				dst.lightningFlashRateHz = lightningHz;
				dst.frontConvergencePerS = convergence;
				dst.snowlineAltitudeM = snowlineM;
			}
		}

		// Subtle horizontal moisture diffusion for smooth fronts (written directly into weatherCells_).
		const float diffCoeff =
			std::clamp( config_.weather.moistureDiffusionM2S * dt / ( dx * dx ), 0.0f, 0.2f );
		for ( uint32_t y = 0u; y < gridH_; ++y ) {
			const uint32_t ym = ( y > 0u ) ? ( y - 1u ) : 0u;
			const uint32_t yp = ( y + 1u < gridH_ ) ? ( y + 1u ) : ( gridH_ - 1u );
			for ( uint32_t x = 0u; x < gridW_; ++x ) {
				const uint32_t xm = ( x > 0u ) ? ( x - 1u ) : 0u;
				const uint32_t xp = ( x + 1u < gridW_ ) ? ( x + 1u ) : ( gridW_ - 1u );
				const uint32_t idx = y * gridW_ + x;
				WeatherCellState out = weatherScratch_[idx];
				if ( diffCoeff > 0.0f ) {
					const float qLap = weatherScratch_[y * gridW_ + xm].specificHumidityKgKg +
									   weatherScratch_[y * gridW_ + xp].specificHumidityKgKg +
									   weatherScratch_[ym * gridW_ + x].specificHumidityKgKg +
									   weatherScratch_[yp * gridW_ + x].specificHumidityKgKg -
									   4.0f * out.specificHumidityKgKg;
					out.specificHumidityKgKg =
						std::clamp( out.specificHumidityKgKg + diffCoeff * qLap, 1.0e-5f, 0.08f );
				}
				weatherCells_[idx] = out;
			}
		}

		++weatherSteps_;
	}

	// Advances watershed hydrology, post-fire succession, and Lotka-Volterra food web (0 heap allocs).
	void stepEcologyFixed( double dtDays ) noexcept {
		if ( !isEnabled() || !( dtDays > 0.0 ) || !std::isfinite( dtDays ) ) {
			return;
		}
		if ( watershedDirty_ ) {
			rebuildWatershedTopology();
		}
		// Sub-step large ecological jumps (e.g., 100-day calls) for stiff ODE stability.
		constexpr double kMaxEcoSubstepDays = 5.0;
		constexpr uint32_t kMaxEcoSubstepsPerCall = 256u;
		const double clampedDtDays =
			std::min( dtDays, static_cast<double>( kMaxEcoSubstepsPerCall ) * kMaxEcoSubstepDays );
		const double rawSubsteps = std::ceil( clampedDtDays / kMaxEcoSubstepDays );
		const uint32_t substeps =
			static_cast<uint32_t>( std::clamp( std::isfinite( rawSubsteps ) ? rawSubsteps : 1.0, 1.0,
											   static_cast<double>( kMaxEcoSubstepsPerCall ) ) );
		const double subDtDays = clampedDtDays / static_cast<double>( substeps );

		for ( uint32_t s = 0u; s < substeps; ++s ) {
			stepEcologySubstep( subDtDays );
		}
		++ecologySteps_;
	}

	// Bilinearly samples weather + vertical atmospheric lapse at local origin-relative meters (Z-up).
	[[nodiscard]] WeatherPointSample sampleWeatherAtLocalMeters( simd_float3 localPosM ) const noexcept {
		WeatherPointSample out{};
		if ( !isEnabled() ) {
			const AtmosphereSample atm = planet_.sampleAtmosphere( static_cast<double>( localPosM.z ) );
			out.temperatureK = static_cast<float>( atm.temperatureK );
			out.pressurePa = static_cast<float>( atm.pressurePa );
			out.densityKgM3 = static_cast<float>( atm.densityKgM3 );
			return out;
		}
		const WorldCoord64 worldPos = floatingOrigin_.fromOriginRelativeFloat3( localPosM );
		return sampleWeatherAtWorldCoord( worldPos );
	}

	[[nodiscard]] WeatherPointSample sampleWeatherAtWorldCoord( const WorldCoord64& worldPos ) const noexcept {
		WeatherPointSample out{};
		const Double3 absM = floatingOrigin_.toAbsoluteMeters( worldPos );
		if ( !isEnabled() ) {
			const AtmosphereSample atm = planet_.sampleAtmosphere( absM.z );
			out.temperatureK = static_cast<float>( atm.temperatureK );
			out.pressurePa = static_cast<float>( atm.pressurePa );
			out.densityKgM3 = static_cast<float>( atm.densityKgM3 );
			return out;
		}

		const float halfDomain = 0.5f * config_.weather.domainSizeM;
		const float gx =
			static_cast<float>( ( absM.x + halfDomain ) / static_cast<double>( cellSizeM_ ) ) - 0.5f;
		const float gy =
			static_cast<float>( ( absM.y + halfDomain ) / static_cast<double>( cellSizeM_ ) ) - 0.5f;
		const WeatherCellState c = sampleGridBilinearRaw( weatherCells_, gx, gy );

		const float dz = static_cast<float>( absM.z ) - c.elevationM;
		const float lapse = config_.weather.environmentalLapseRateKPerM;
		const AtmosphereSample atmAtZ = planet_.sampleAtmosphere( absM.z );
		const AtmosphereSample atmAtGround = planet_.sampleAtmosphere( static_cast<double>( c.elevationM ) );

		// Blend local weather layer smoothly into planetary US76 atmosphere above 12 km.
		const float highAltBlend =
			std::clamp( ( static_cast<float>( absM.z ) - 8000.0f ) / 8000.0f, 0.0f, 1.0f );
		const float localTempK = std::clamp( c.temperatureK - lapse * dz, 180.0f, 350.0f );
		const float pScale =
			static_cast<float>( atmAtZ.pressurePa / std::max( atmAtGround.pressurePa, 1.0e-3 ) );
		const float localPressPa = std::max( 0.0f, c.surfacePressurePa * pScale );

		out.temperatureK =
			localTempK * ( 1.0f - highAltBlend ) + static_cast<float>( atmAtZ.temperatureK ) * highAltBlend;
		out.pressurePa =
			localPressPa * ( 1.0f - highAltBlend ) + static_cast<float>( atmAtZ.pressurePa ) * highAltBlend;
		out.densityKgM3 =
			out.pressurePa / static_cast<float>( kDryAirGasConstant * std::max( 10.0f, out.temperatureK ) );

		const float qSat = static_cast<float>(
			detail::saturationSpecificHumidity( static_cast<double>( out.temperatureK ),
												static_cast<double>( std::max( out.pressurePa, 100.0f ) ) ) );
		out.relativeHumidity01 = detail::clamp01F( ( c.specificHumidityKgKg / std::max( qSat, 1.0e-6f ) ) *
												   ( 1.0f - highAltBlend ) );
		out.windEastMps = c.windEastMps * ( 1.0f - highAltBlend );
		out.windNorthMps = c.windNorthMps * ( 1.0f - highAltBlend );
		out.verticalVelMps = c.verticalVelMps * ( 1.0f - highAltBlend );
		out.precipRateMmHr = ( dz <= 4000.0f ) ? c.precipRateMmHr * ( 1.0f - highAltBlend ) : 0.0f;
		out.snowRateMmHr = ( dz <= 4000.0f ) ? c.snowRateMmHr * ( 1.0f - highAltBlend ) : 0.0f;
		out.lightningFlashRateHz = c.lightningFlashRateHz * ( 1.0f - highAltBlend );
		out.snowlineAltitudeM = c.snowlineAltitudeM;
		out.frontConvergencePerS = c.frontConvergencePerS * ( 1.0f - highAltBlend );

		const double refLatRad =
			static_cast<double>( config_.weather.referenceLatitudeDeg ) * kPlanetaryDegToRad;
		const double refLonRad =
			static_cast<double>( config_.weather.referenceLongitudeDeg ) * kPlanetaryDegToRad;
		const SolarEphemerisSample sun =
			planet_.evaluateSolarEphemeris( dayOfYear_, solarTimeHours_, refLatRad, refLonRad );
		const float cloudAtten = std::clamp( 1.0f - c.cloudWaterKgKg * 120.0f, 0.15f, 1.0f );
		out.solarInsolationWm2 = static_cast<float>( sun.surfaceInsolationWm2 ) * cloudAtten;
		return out;
	}

	// Attaches macro weather wind/pressure and thermal/precip producers to PhysicalFieldBus.
	bool attachToFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		detachFromFieldBus();
		if ( !isEnabled() || !config_.publishToPhysicalFieldBus ) {
			return false;
		}
		velPressHandle_ = bus.velocityPressure().registerProducer( &sampleVelocityPressureTrampoline, this );
		thermalHandle_ = bus.thermalPhase().registerProducer( &sampleThermalTrampoline, this );
		if ( velPressHandle_ == engine::core::fields::kInvalidProducerHandle &&
			 thermalHandle_ == engine::core::fields::kInvalidProducerHandle ) {
			return false;
		}
		boundBus_ = &bus;
		return true;
	}

	void detachFromFieldBus() noexcept {
		if ( boundBus_ != nullptr ) {
			if ( velPressHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)boundBus_->velocityPressure().unregisterProducer( velPressHandle_ );
			}
			if ( thermalHandle_ != engine::core::fields::kInvalidProducerHandle ) {
				(void)boundBus_->thermalPhase().unregisterProducer( thermalHandle_ );
			}
		}
		boundBus_ = nullptr;
		velPressHandle_ = engine::core::fields::kInvalidProducerHandle;
		thermalHandle_ = engine::core::fields::kInvalidProducerHandle;
	}

	[[nodiscard]] bool isAttachedToFieldBus() const noexcept { return boundBus_ != nullptr; }

	// Packs GPU-ready 32-byte records into caller-provided pre-allocated spans (0 heap allocs).
	void packWeatherGpu( std::span<WeatherCellGpu> out ) const noexcept {
		const size_t n = std::min( out.size(), weatherCells_.size() );
		const float baseP = static_cast<float>( config_.planet.seaLevelPressurePa );
		for ( size_t i = 0u; i < n; ++i ) {
			const WeatherCellState& w = weatherCells_[i];
			out[i] = WeatherCellGpu{
				w.windEastMps,	w.windNorthMps,	  w.verticalVelMps, w.surfacePressurePa - baseP,
				w.temperatureK, w.precipRateMmHr, w.snowDepthM,		w.lightningFlashRateHz,
			};
		}
	}

	void packEcologyGpu( std::span<EcologyCellGpu> out ) const noexcept {
		const size_t n = std::min( out.size(), ecologyCells_.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			const EcologyCellState& e = ecologyCells_[i];
			out[i] = EcologyCellGpu{
				e.soilMoisture01, e.riverDischargeM3S, e.vegetationBiomass01, e.canopyCover01,
				e.ashNutrients01, e.preyDensity,	   e.successionStage,	  e.biomeType,
			};
		}
	}

	// Single-pass telemetry & NaN/Inf audit (0 heap allocs).
	[[nodiscard]] PlanetaryTelemetry computeTelemetry() const noexcept {
		PlanetaryTelemetry t{};
		t.weatherSteps = weatherSteps_;
		t.ecologySteps = ecologySteps_;
		t.originShiftCount = floatingOrigin_.shiftSequence();
		for ( const auto& c : cyclones_ ) {
			if ( c.active != 0u ) {
				++t.activeCycloneCount;
			}
		}
		for ( const auto& f : fronts_ ) {
			if ( f.active != 0u ) {
				++t.activeFrontCount;
			}
		}
		if ( !isEnabled() || weatherCells_.empty() ) {
			return t;
		}

		auto checkFinite = [&]( float v ) noexcept {
			if ( !std::isfinite( v ) ) {
				++t.nonFiniteCount;
			}
		};

		const size_t n = weatherCells_.size();
		const double cellAreaKm2 =
			( static_cast<double>( cellSizeM_ ) * static_cast<double>( cellSizeM_ ) ) * 1.0e-6;
		for ( size_t i = 0u; i < n; ++i ) {
			const WeatherCellState& w = weatherCells_[i];
			checkFinite( w.elevationM );
			checkFinite( w.surfacePressurePa );
			checkFinite( w.temperatureK );
			checkFinite( w.specificHumidityKgKg );
			checkFinite( w.cloudWaterKgKg );
			checkFinite( w.windEastMps );
			checkFinite( w.windNorthMps );
			checkFinite( w.verticalVelMps );
			checkFinite( w.precipRateMmHr );
			checkFinite( w.snowRateMmHr );
			checkFinite( w.snowDepthM );
			checkFinite( w.lightningFlashRateHz );
			checkFinite( w.frontConvergencePerS );
			checkFinite( w.snowlineAltitudeM );

			const double speed =
				std::hypot( static_cast<double>( w.windEastMps ), static_cast<double>( w.windNorthMps ) );
			t.maxWindSpeedMps = std::max( t.maxWindSpeedMps, speed );
			t.maxPrecipRateMmHr = std::max( t.maxPrecipRateMmHr, static_cast<double>( w.precipRateMmHr ) );
			t.totalLightningFlashHz += static_cast<double>( w.lightningFlashRateHz );

			const EcologyCellState& e = ecologyCells_[i];
			checkFinite( e.soilMoisture01 );
			checkFinite( e.surfaceWaterDepthM );
			checkFinite( e.riverDischargeM3S );
			checkFinite( e.ashNutrients01 );
			checkFinite( e.vegetationBiomass01 );
			checkFinite( e.canopyCover01 );
			checkFinite( e.successionAgeYears );
			checkFinite( e.detritusMass );
			checkFinite( e.preyDensity );
			checkFinite( e.predatorDensity );
			checkFinite( e.scavengerDensity );
			checkFinite( e.pollinatorDensity );

			t.meanSoilMoisture01 += static_cast<double>( e.soilMoisture01 );
			t.maxRiverDischargeM3S =
				std::max( t.maxRiverDischargeM3S, static_cast<double>( e.riverDischargeM3S ) );
			t.meanVegetationBiomass01 += static_cast<double>( e.vegetationBiomass01 );
			t.meanCanopyCover01 += static_cast<double>( e.canopyCover01 );
			t.totalPrey += static_cast<double>( e.preyDensity ) * cellAreaKm2;
			t.totalPredator += static_cast<double>( e.predatorDensity ) * cellAreaKm2;
			t.totalScavenger += static_cast<double>( e.scavengerDensity ) * cellAreaKm2;
			t.totalPollinator += static_cast<double>( e.pollinatorDensity ) * cellAreaKm2;
		}
		const double invN = 1.0 / static_cast<double>( n );
		t.meanSoilMoisture01 *= invN;
		t.meanVegetationBiomass01 *= invN;
		t.meanCanopyCover01 *= invN;
		return t;
	}

private:
	void releaseStorage() noexcept {
		weatherCells_.clear();
		weatherCells_.shrink_to_fit();
		weatherScratch_.clear();
		weatherScratch_.shrink_to_fit();
		ecologyCells_.clear();
		ecologyCells_.shrink_to_fit();
		ecologyScratch_.clear();
		ecologyScratch_.shrink_to_fit();
		downstreamCell_.clear();
		downstreamCell_.shrink_to_fit();
		topoOrder_.clear();
		topoOrder_.shrink_to_fit();
		gridW_ = 0u;
		gridH_ = 0u;
	}

	[[nodiscard]] WeatherCellState sampleGridBilinearRaw( const std::vector<WeatherCellState>& grid, float gx,
														  float gy ) const noexcept {
		const float maxX = static_cast<float>( gridW_ - 1u );
		const float maxY = static_cast<float>( gridH_ - 1u );
		const float cx = std::clamp( detail::finiteOrF( gx, 0.0f ), 0.0f, maxX );
		const float cy = std::clamp( detail::finiteOrF( gy, 0.0f ), 0.0f, maxY );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( cx ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( cy ) );
		const uint32_t x1 = std::min( x0 + 1u, gridW_ - 1u );
		const uint32_t y1 = std::min( y0 + 1u, gridH_ - 1u );
		const float fx = cx - static_cast<float>( x0 );
		const float fy = cy - static_cast<float>( y0 );

		const WeatherCellState& c00 = grid[y0 * gridW_ + x0];
		const WeatherCellState& c10 = grid[y0 * gridW_ + x1];
		const WeatherCellState& c01 = grid[y1 * gridW_ + x0];
		const WeatherCellState& c11 = grid[y1 * gridW_ + x1];

		auto bilerp = [&]( float v00, float v10, float v01, float v11 ) noexcept -> float {
			const float a = v00 + ( v10 - v00 ) * fx;
			const float b = v01 + ( v11 - v01 ) * fx;
			return a + ( b - a ) * fy;
		};

		WeatherCellState out{};
		out.elevationM = bilerp( c00.elevationM, c10.elevationM, c01.elevationM, c11.elevationM );
		out.surfacePressurePa = bilerp( c00.surfacePressurePa, c10.surfacePressurePa, c01.surfacePressurePa,
										c11.surfacePressurePa );
		out.temperatureK = bilerp( c00.temperatureK, c10.temperatureK, c01.temperatureK, c11.temperatureK );
		out.specificHumidityKgKg = bilerp( c00.specificHumidityKgKg, c10.specificHumidityKgKg,
										   c01.specificHumidityKgKg, c11.specificHumidityKgKg );
		out.cloudWaterKgKg =
			bilerp( c00.cloudWaterKgKg, c10.cloudWaterKgKg, c01.cloudWaterKgKg, c11.cloudWaterKgKg );
		out.windEastMps = bilerp( c00.windEastMps, c10.windEastMps, c01.windEastMps, c11.windEastMps );
		out.windNorthMps = bilerp( c00.windNorthMps, c10.windNorthMps, c01.windNorthMps, c11.windNorthMps );
		out.verticalVelMps =
			bilerp( c00.verticalVelMps, c10.verticalVelMps, c01.verticalVelMps, c11.verticalVelMps );
		out.precipRateMmHr =
			bilerp( c00.precipRateMmHr, c10.precipRateMmHr, c01.precipRateMmHr, c11.precipRateMmHr );
		out.snowRateMmHr = bilerp( c00.snowRateMmHr, c10.snowRateMmHr, c01.snowRateMmHr, c11.snowRateMmHr );
		out.snowDepthM = bilerp( c00.snowDepthM, c10.snowDepthM, c01.snowDepthM, c11.snowDepthM );
		out.lightningFlashRateHz = bilerp( c00.lightningFlashRateHz, c10.lightningFlashRateHz,
										   c01.lightningFlashRateHz, c11.lightningFlashRateHz );
		out.frontConvergencePerS = bilerp( c00.frontConvergencePerS, c10.frontConvergencePerS,
										   c01.frontConvergencePerS, c11.frontConvergencePerS );
		out.snowlineAltitudeM = bilerp( c00.snowlineAltitudeM, c10.snowlineAltitudeM, c01.snowlineAltitudeM,
										c11.snowlineAltitudeM );
		return out;
	}

	[[nodiscard]] uint32_t classifySuccessionStage( const EcologyCellState& e ) const noexcept {
		const auto& ec = config_.ecology;
		if ( e.vegetationBiomass01 < ec.pioneerBiomassThreshold && e.canopyCover01 < ec.shrubCanopyThreshold ) {
			return kSuccessionAsh;
		}
		if ( e.canopyCover01 < ec.shrubCanopyThreshold ) {
			return kSuccessionPioneerGrass;
		}
		if ( e.canopyCover01 < ec.youngForestCanopyThreshold ) {
			return kSuccessionShrubland;
		}
		if ( e.canopyCover01 < ec.climaxCanopyThreshold ) {
			return kSuccessionYoungForest;
		}
		return kSuccessionClimaxCanopy;
	}

	[[nodiscard]] uint32_t classifyBiome( const WeatherCellState& w,
										  const EcologyCellState& e ) const noexcept {
		if ( e.successionStage == kSuccessionAsh && e.ashNutrients01 > 0.15f ) {
			return kBiomeScorchedAsh;
		}
		if ( w.temperatureK <= static_cast<float>( kZeroCelsiusKelvin ) || w.snowDepthM > 0.25f ) {
			return kBiomeTundraSnow;
		}
		if ( e.riverDischargeM3S > 25.0f && e.soilMoisture01 > 0.65f ) {
			return kBiomeWetlandRiparian;
		}
		if ( e.soilMoisture01 < 0.15f && e.vegetationBiomass01 < 0.2f ) {
			return ( w.elevationM > 2800.0f ) ? kBiomeBarrenRock : kBiomeDesertSteppe;
		}
		if ( e.canopyCover01 >= config_.ecology.youngForestCanopyThreshold ) {
			return ( e.soilMoisture01 > 0.72f && w.temperatureK > 292.0f ) ? kBiomeRainforest
																		   : kBiomeTemperateForest;
		}
		return ( e.vegetationBiomass01 >= config_.ecology.pioneerBiomassThreshold ) ? kBiomeGrassland
																					: kBiomeBarrenRock;
	}

	void stepEcologySubstep( double dtDays ) noexcept {
		const size_t total = ecologyCells_.size();
		const auto& ec = config_.ecology;
		const float dtD = static_cast<float>( dtDays );
		const float dtY = static_cast<float>( dtDays / std::max( 1.0, config_.planet.orbitalYearDays ) );
		const float cellAreaM2 = cellSizeM_ * cellSizeM_;

		// 1. Hydrology: local infiltration, evapotranspiration, and local runoff generation.
		for ( size_t i = 0u; i < total; ++i ) {
			const WeatherCellState& w = weatherCells_[i];
			EcologyCellState& e = ecologyCells_[i];

			const float rainDepthM =
				( std::max( 0.0f, w.precipRateMmHr - w.snowRateMmHr ) * 24.0f * dtD ) * 0.001f;
			const float meltDepthM =
				( w.temperatureK > static_cast<float>( kZeroCelsiusKelvin ) && w.snowDepthM > 0.0f )
					? std::min( w.snowDepthM * 0.1f, 0.004f * dtD )
					: 0.0f;
			const float waterInM = rainDepthM + meltDepthM;

			const float tempFactor = std::clamp( ( w.temperatureK - 268.0f ) / 30.0f, 0.0f, 2.0f );
			const float etDepthM = ( ec.evapotranspirationMmPerDay * 0.001f ) * tempFactor *
								   ( 0.4f + 0.6f * e.vegetationBiomass01 ) * dtD;
			const float fieldCapM = std::max( 0.05f, ec.soilFieldCapacityM );
			const float soilWaterM = e.soilMoisture01 * fieldCapM;
			const float maxInfilM =
				std::min( waterInM, std::max( 0.0f, fieldCapM - soilWaterM ) *
										std::min( 1.0f, ec.soilInfiltrationRatePerDay * dtD ) );
			const float excessRunoffM = std::max( 0.0f, waterInM - maxInfilM );
			const float drainageM = soilWaterM * std::min( 0.9f, ec.soilDrainageRatePerDay * dtD );
			const float newSoilWaterM =
				std::clamp( soilWaterM + maxInfilM - etDepthM - drainageM, 0.0f, fieldCapM );

			e.soilMoisture01 = newSoilWaterM / fieldCapM;
			e.surfaceWaterDepthM = std::clamp( excessRunoffM + 0.35f * drainageM, 0.0f, 20.0f );
			// Local runoff rate in m^3/s routed downstream in step 2.
			e.riverDischargeM3S = ( e.surfaceWaterDepthM * cellAreaM2 ) / std::max( dtD * 86400.0f, 1.0f );
		}

		// 2. O(N) D8 watershed runoff accumulation in pre-sorted summit-to-valley topological order.
		for ( size_t k = 0u; k < total; ++k ) {
			const uint32_t idx = topoOrder_[k];
			const int32_t ds = downstreamCell_[idx];
			const float qHere = ecologyCells_[idx].riverDischargeM3S;
			if ( ds >= 0 && static_cast<size_t>( ds ) < total ) {
				ecologyCells_[static_cast<size_t>( ds )].riverDischargeM3S += qHere * 0.96f;
			}
			// Riparian recharge boosts soil moisture along river valleys.
			if ( qHere > 0.01f ) {
				const float riparianBoost = ec.riparianMoistureCoupling * std::tanh( qHere * 0.02f ) * dtD;
				ecologyCells_[idx].soilMoisture01 =
					std::clamp( ecologyCells_[idx].soilMoisture01 + riparianBoost, 0.0f, 1.0f );
			}
		}

		// 3. Ecological succession & Lotka-Volterra multi-species food-web dynamics.
		for ( size_t i = 0u; i < total; ++i ) {
			const WeatherCellState& w = weatherCells_[i];
			EcologyCellState& e = ecologyCells_[i];

			const float tempSuit = std::clamp( ( w.temperatureK - 270.0f ) / 18.0f, 0.0f, 1.0f ) *
								   std::clamp( ( 322.0f - w.temperatureK ) / 25.0f, 0.0f, 1.0f );
			const float moistSuit = std::clamp( e.soilMoisture01 / 0.35f, 0.0f, 1.0f );
			const float suitability = tempSuit * moistSuit;

			// Post-fire succession: ash nutrients accelerate pioneer colonization and decay over time.
			const float ashBoost = 1.0f + ec.ashFertilizationBoost * e.ashNutrients01;
			const float polFactor = e.pollinatorDensity /
									( e.pollinatorDensity + std::max( 10.0f, ec.maxPollinatorPerKm2 * 0.25f ) );
			const float polBoost = 1.0f + ec.pollinatorGrowthBoost * polFactor;

			const float targetBiomass = std::clamp( 0.05f + 0.95f * suitability, 0.05f, 1.0f );
			const float pioneerSeedFlux = 0.12f * suitability * ashBoost * ( 1.0f - e.vegetationBiomass01 );
			const float bioGrowth = ec.vegetationGrowthRatePerYear * suitability * ashBoost * polBoost *
									e.vegetationBiomass01 *
									( 1.0f - e.vegetationBiomass01 / std::max( targetBiomass, 0.05f ) );
			e.vegetationBiomass01 =
				std::clamp( e.vegetationBiomass01 + ( bioGrowth + pioneerSeedFlux ) * dtY, 0.005f, 1.0f );

			// Canopy maturation trails pioneer biomass establishment.
			if ( e.vegetationBiomass01 >= ec.pioneerBiomassThreshold ) {
				const float targetCanopy = std::clamp( e.vegetationBiomass01 * 0.94f, 0.0f, 0.96f );
				const float canopyDelta =
					ec.canopyMaturationRatePerYear * suitability * ( targetCanopy - e.canopyCover01 );
				e.canopyCover01 = std::clamp( e.canopyCover01 + canopyDelta * dtY, 0.0f, targetCanopy );
			} else {
				e.canopyCover01 = std::max( 0.0f, e.canopyCover01 - 0.1f * dtY );
			}

			if ( suitability > 0.05f ) {
				e.successionAgeYears += dtY;
			}
			e.ashNutrients01 *= std::exp( -ec.ashDecayRatePerYear * dtY );

			// Multi-species food web (Holling Type II predation + crowding + scavenger detritus + pollinator
			// mutualism).
			const float kPrey =
				std::max( 1.0f, ec.maxPreyPerKm2 *
									( 0.08f + 0.92f * e.vegetationBiomass01 * ( 0.35f + 0.65f * moistSuit ) ) );
			const float p = std::max( 0.0f, e.preyDensity );
			const float c = std::max( 0.0f, e.predatorDensity );
			const float s = std::max( 0.0f, e.scavengerDensity );
			const float l = std::max( 0.0f, e.pollinatorDensity );
			const float d = std::max( 0.0f, e.detritusMass );

			const float predationPerPred = ( ec.predatorAttackRate * p ) /
										   ( 1.0f + ec.predatorAttackRate * ec.predatorHandlingTimeYears * p );
			const float totalPredation = predationPerPred * c;

			const float dP = ec.preyGrowthRatePerYear * p * ( 1.0f - p / kPrey ) - totalPredation;
			const float dC = ec.predatorConversionEfficiency * totalPredation -
							 ec.predatorMortalityPerYear * c - ec.predatorCrowdingCoeff * c * c;

			const float carrionInput =
				0.25f * totalPredation + 0.10f * ec.predatorMortalityPerYear * c + 2.5f * e.vegetationBiomass01;
			const float scavIntake = ( d / ( d + 4.0f ) ) * s;
			const float dD = carrionInput - 0.35f * scavIntake - 0.45f * d;

			const float kScav = std::max( 1.0f, ec.maxScavengerPerKm2 );
			const float dS = ec.scavengerGrowthRatePerYear * ( d / ( d + 4.0f ) ) * s * ( 1.0f - s / kScav ) -
							 ec.scavengerMortalityPerYear * s;

			const float kPol =
				std::max( 1.0f, ec.maxPollinatorPerKm2 * ( 0.10f + 0.90f * e.vegetationBiomass01 * tempSuit ) );
			const float coldStress = ( 1.0f - tempSuit ) * ec.pollinatorMortalityPerYear;
			const float dL = ec.pollinatorGrowthRatePerYear * l * ( 1.0f - l / kPol ) - coldStress * l;

			e.preyDensity = std::clamp( p + dP * dtY, 0.0f, ec.maxPreyPerKm2 * 1.5f );
			e.predatorDensity = std::clamp( c + dC * dtY, 0.0f, ec.maxPreyPerKm2 * 0.5f );
			e.detritusMass = std::clamp( d + dD * dtY, 0.0f, 200.0f );
			e.scavengerDensity = std::clamp( s + dS * dtY, 0.0f, ec.maxScavengerPerKm2 * 1.5f );
			e.pollinatorDensity = std::clamp( l + dL * dtY, 0.0f, ec.maxPollinatorPerKm2 * 1.5f );

			e.successionStage = classifySuccessionStage( e );
			e.biomeType = classifyBiome( w, e );
		}

		// 4. Conservative 4-neighbor spatial migration across cells (habitat-weighted pressure diffusion).
		const float migAlpha = std::clamp( ec.migrationDiffusionRatePerYear * dtY, 0.0f, 0.20f );
		if ( migAlpha > 0.0f ) {
			for ( size_t i = 0u; i < total; ++i ) {
				ecologyScratch_[i] = ecologyCells_[i];
			}
			for ( uint32_t y = 0u; y < gridH_; ++y ) {
				for ( uint32_t x = 0u; x < gridW_; ++x ) {
					const uint32_t idx = y * gridW_ + x;
					const EcologyCellState& cur = ecologyCells_[idx];
					const float habCur = std::max( 0.1f, cur.vegetationBiomass01 );

					float fluxPrey = 0.0f;
					float fluxPred = 0.0f;
					float fluxScav = 0.0f;
					float fluxPol = 0.0f;

					auto accumulateNeighbor = [&]( uint32_t nx, uint32_t ny ) noexcept {
						const EcologyCellState& nb = ecologyCells_[ny * gridW_ + nx];
						const float habNb = std::max( 0.1f, nb.vegetationBiomass01 );
						// Migrate from crowded-relative-to-habitat cells toward more fertile/less crowded
						// cells.
						const float pGrad = ( nb.preyDensity / habNb ) - ( cur.preyDensity / habCur );
						const float cGrad = ( nb.predatorDensity / habNb ) - ( cur.predatorDensity / habCur );
						const float sGrad = nb.scavengerDensity - cur.scavengerDensity;
						const float lGrad =
							( nb.pollinatorDensity / habNb ) - ( cur.pollinatorDensity / habCur );
						const float scale = 0.5f * ( habCur + habNb );
						fluxPrey += pGrad * scale;
						fluxPred += cGrad * scale;
						fluxScav += sGrad;
						fluxPol += lGrad * scale;
					};

					if ( x > 0u ) {
						accumulateNeighbor( x - 1u, y );
					}
					if ( x + 1u < gridW_ ) {
						accumulateNeighbor( x + 1u, y );
					}
					if ( y > 0u ) {
						accumulateNeighbor( x, y - 1u );
					}
					if ( y + 1u < gridH_ ) {
						accumulateNeighbor( x, y + 1u );
					}

					EcologyCellState& dst = ecologyScratch_[idx];
					dst.preyDensity = std::clamp( cur.preyDensity + migAlpha * 0.25f * fluxPrey, 0.0f,
												  ec.maxPreyPerKm2 * 1.5f );
					dst.predatorDensity = std::clamp( cur.predatorDensity + migAlpha * 0.25f * fluxPred, 0.0f,
													  ec.maxPreyPerKm2 * 0.5f );
					dst.scavengerDensity = std::clamp( cur.scavengerDensity + migAlpha * 0.25f * fluxScav, 0.0f,
													   ec.maxScavengerPerKm2 * 1.5f );
					dst.pollinatorDensity = std::clamp( cur.pollinatorDensity + migAlpha * 0.25f * fluxPol,
														0.0f, ec.maxPollinatorPerKm2 * 1.5f );
				}
			}
			for ( size_t i = 0u; i < total; ++i ) {
				ecologyCells_[i] = ecologyScratch_[i];
			}
		}
	}

	static bool
	sampleVelocityPressureTrampoline( void* ctx, simd_float3 worldPosM,
									  engine::core::fields::VelocityPressureSample& outSample ) noexcept {
		const auto* self = static_cast<const PlanetaryAndLivingEcologySystem*>( ctx );
		if ( self == nullptr || !self->isEnabled() ) {
			return false;
		}
		const WeatherPointSample w = self->sampleWeatherAtLocalMeters( worldPosM );
		outSample.velX = w.windEastMps;
		outSample.velY = w.windNorthMps;
		outSample.velZ = w.verticalVelMps;
		outSample.overpressurePa = w.pressurePa - static_cast<float>( self->config_.planet.seaLevelPressurePa );
		outSample.densityKgM3 = w.densityKgM3;
		outSample.temperatureK = w.temperatureK;
		outSample.vorticityMagPerS = std::abs( w.frontConvergencePerS );
		outSample.mediumFlags = engine::core::fields::kMediumGas;
		return true;
	}

	static bool sampleThermalTrampoline( void* ctx, simd_float3 worldPosM,
										 engine::core::fields::ThermalSample& outSample ) noexcept {
		const auto* self = static_cast<const PlanetaryAndLivingEcologySystem*>( ctx );
		if ( self == nullptr || !self->isEnabled() ) {
			return false;
		}
		const WeatherPointSample w = self->sampleWeatherAtLocalMeters( worldPosM );
		outSample.temperatureK = w.temperatureK;
		outSample.heatFluxWm2 = w.solarInsolationWm2;
		outSample.relativeHumidity01 = w.relativeHumidity01;
		outSample.ambientWindMps = std::hypot( w.windEastMps, w.windNorthMps );
		outSample.rainRateMmHr = w.precipRateMmHr;
		outSample.thermalFlags = ( w.temperatureK <= static_cast<float>( kZeroCelsiusKelvin ) )
									 ? engine::core::fields::kThermalFreezing
									 : engine::core::fields::kThermalNone;
		return true;
	}

	PlanetaryAndLivingEcologyConfig config_{};
	FloatingOriginFrame floatingOrigin_{};
	SphericalPlanetModel planet_{};

	bool initialized_ = false;
	bool enabled_ = false;
	bool watershedDirty_ = false;
	uint32_t gridW_ = 0u;
	uint32_t gridH_ = 0u;
	float cellSizeM_ = 8000.0f;
	double simTimeSec_ = 0.0;
	double stepAccumulatorSec_ = 0.0;
	double dayOfYear_ = 80.0;
	double solarTimeHours_ = 12.0;
	uint64_t weatherSteps_ = 0ull;
	uint64_t ecologySteps_ = 0ull;

	std::array<CycloneFeature, kMaxActiveCyclones> cyclones_{};
	std::array<WeatherFrontFeature, kMaxActiveWeatherFronts> fronts_{};
	std::vector<WeatherCellState> weatherCells_{};
	std::vector<WeatherCellState> weatherScratch_{};
	std::vector<EcologyCellState> ecologyCells_{};
	std::vector<EcologyCellState> ecologyScratch_{};
	std::vector<int32_t> downstreamCell_{};
	std::vector<uint32_t> topoOrder_{};

	engine::core::fields::PhysicalFieldBus* boundBus_ = nullptr;
	engine::core::fields::ProducerHandle velPressHandle_ = engine::core::fields::kInvalidProducerHandle;
	engine::core::fields::ProducerHandle thermalHandle_ = engine::core::fields::kInvalidProducerHandle;
};

} // namespace engine::world::planetary
