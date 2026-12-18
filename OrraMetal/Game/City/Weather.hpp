#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/Characters/Nell/ActorHistory.hpp"
#include "Game/Enemies/FerryDrive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace game::orra::city {

struct WeatherConfig {
	float maxPhaseJump = 0.2f;
	float agitationSpeedWeight = 0.12f;
	float agitationPhaseRateWeight = 0.28f;
	float agitationLoadWeight = 0.48f;
	float applauseStrainAgitationWeight = 0.24f;
	float immersionStartCm = -1.f;
	float immersionFullCm = 95.f;
	float maxStepDtSeconds = 1.f;

	[[nodiscard]] static ::engine::core::ConfigResult<WeatherConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		WeatherConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxPhaseJump = r.requireFloat( "max_phase_jump", 0.01f, 1.f );
		cfg.agitationSpeedWeight = r.requireFloat( "agitation_speed_weight", 0.f, 4.f );
		cfg.agitationPhaseRateWeight = r.requireFloat( "agitation_phase_rate_weight", 0.f, 4.f );
		cfg.agitationLoadWeight = r.requireFloat( "agitation_load_weight", 0.f, 4.f );
		cfg.applauseStrainAgitationWeight = r.requireFloat( "applause_strain_agitation_weight", 0.f, 4.f );
		cfg.immersionStartCm = r.requireFloat( "immersion_start_cm", -100.f, 100.f );
		cfg.immersionFullCm = r.requireFloat( "immersion_full_cm", 1.f, 500.f );
		cfg.maxStepDtSeconds = r.requireFloat( "max_step_dt_seconds", 0.01f, 10.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<WeatherConfig>( std::move( status ).error() );
		return ::engine::core::configOk<WeatherConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const WeatherConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<WeatherConfig>( "City/Weather" );
	}
};

} // namespace game::orra::city

namespace orra::weather {

// Copyable, zero-mutex, zero-steady-state-allocation bridge connecting Saint Orra's
// city climate & resident wetness/drying loop to the three Frontier Weather Engine systems:
//   1. AtmosphericWeatherDirector      (ABL wind shear, shelter/rain-shadow, Magnus-Tetens thermodynamics, fog)
//   2. AtmosphericElectricityEngine    (tripole charge, NPW dielectric lightning bolts, nonlinear thunder acoustics)
//   3. PrecipitationSnowAndLensEngine  (Marshall-Palmer precipitation, snow/glaze/melt hydrology, footprint stamps)
class DistrictAtmosphereBridge {
public:
	static ::engine::world::weather::AtmosphericWeatherCoreConfig makeCompactAtmosphereConfig() noexcept {
		::engine::world::weather::AtmosphericWeatherCoreConfig cfg{};
		cfg.enabled = true;
		cfg.strictZeroAllocSteadyState = true;
		cfg.shelterDimX = 8u;
		cfg.shelterDimY = 8u;
		cfg.grid3dDimX = 4u;
		cfg.grid3dDimY = 4u;
		cfg.grid3dDimZ = 2u;
		cfg.maxVortices = 4u;
		cfg.maxMicroclimateZones = 8u;
		cfg.maxBatchProbes = 16u;
		cfg.maxSynopticGridDim = 8u;
		// Saint Orra's City::sky drives the authored moon/sun arc and deterministic coastal wind gusts.
		// Keeping diurnal & curl-gust synthesis off here preserves exact copy/replay determinism while
		// exercising ABL log-law wind shear, shelter/rain-shadow, obstacle deflection, dust & local fog.
		cfg.enableDiurnalCycle = false;
		cfg.enableGustTurbulence = false;
		return cfg;
	}

	static ::engine::world::weather::AtmosphericElectricityConfig makeCompactElectricityConfig() noexcept {
		::engine::world::weather::AtmosphericElectricityConfig cfg{};
		cfg.enabled = true;
		cfg.strictZeroAllocSteadyState = true;
		cfg.budgets.chargeGridDimX = 4u;
		cfg.budgets.chargeGridDimY = 4u;
		cfg.budgets.chargeGridDimZ = 4u;
		cfg.budgets.maxConductors = 8u;
		cfg.budgets.maxActiveBolts = 4u;
		cfg.budgets.maxSegmentsPerBolt = 16u;
		cfg.budgets.maxTotalSegments = 64u;
		cfg.budgets.maxCoronaEvents = 8u;
		cfg.budgets.maxAcousticWaves = 64u;
		cfg.budgets.maxAcousticEchoes = 2u;
		cfg.budgets.maxListenerBatch = 8u;
		return cfg;
	}

	static ::engine::world::weather::PrecipitationSnowAndLensConfig makeCompactPrecipitationConfig() noexcept {
		::engine::world::weather::PrecipitationSnowAndLensConfig cfg{};
		cfg.enabled = true;
		cfg.maxPrecipParticles = 32u;
		cfg.snowGridDimX = 8u;
		cfg.snowGridDimY = 8u;
		cfg.snowCellSizeM = 2.0f;
		cfg.maxDeformStamps = 16u;
		cfg.maxLensDroplets = 8u;
		cfg.maxOpticsQueries = 4u;
		return cfg;
	}

	DistrictAtmosphereBridge()
		: atmosCfg_( makeCompactAtmosphereConfig() ),
		  elecCfg_( makeCompactElectricityConfig() ),
		  precipCfg_( makeCompactPrecipitationConfig() ) {
		initEngines();
	}

	DistrictAtmosphereBridge( ::engine::world::weather::AtmosphericWeatherCoreConfig atmosCfg,
							  ::engine::world::weather::AtmosphericElectricityConfig elecCfg,
							  ::engine::world::weather::PrecipitationSnowAndLensConfig precipCfg )
		: atmosCfg_( atmosCfg ), elecCfg_( elecCfg ), precipCfg_( precipCfg ) {
		initEngines();
	}

	[[nodiscard]] static DistrictAtmosphereBridge fromRegistry( ::engine::core::ConfigRegistry& registry ) {
		auto atmos = *::engine::core::requireConfigOrThrow(
			::engine::world::weather::AtmosphericWeatherCoreConfig::loadDefaultConfig( registry ) );
		auto elec = *::engine::core::requireConfigOrThrow(
			::engine::world::weather::AtmosphericElectricityConfig::loadDefaultConfig( registry ) );
		auto precip = *::engine::core::requireConfigOrThrow(
			::engine::world::weather::PrecipitationSnowAndLensConfig::loadDefaultConfig( registry ) );
		atmos.enableDiurnalCycle = false;
		atmos.enableGustTurbulence = false;
		return DistrictAtmosphereBridge( atmos, elec, precip );
	}

	DistrictAtmosphereBridge( const DistrictAtmosphereBridge& other )
		: atmosCfg_( other.atmosCfg_ ),
		  elecCfg_( other.elecCfg_ ),
		  precipCfg_( other.precipCfg_ ),
		  simTimeSec_( other.simTimeSec_ ),
		  lastStrikeId_( other.lastStrikeId_ ),
		  lastRefPosM_( other.lastRefPosM_ ),
		  lastSynoptic_( other.lastSynoptic_ ),
		  lastSample_( other.lastSample_ ),
		  lastCoupling_( other.lastCoupling_ ),
		  lastThunder_( other.lastThunder_ ),
		  lastElectricField_( other.lastElectricField_ ),
		  lastSnowRunoffKg_( other.lastSnowRunoffKg_ ),
		  lastMeanFootingFriction_( other.lastMeanFootingFriction_ ),
		  lastActivePrecipParticles_( other.lastActivePrecipParticles_ ) {
		copyEnginesFrom( other );
	}

	DistrictAtmosphereBridge& operator=( const DistrictAtmosphereBridge& other ) {
		if ( this == &other )
			return *this;
		atmosCfg_ = other.atmosCfg_;
		elecCfg_ = other.elecCfg_;
		precipCfg_ = other.precipCfg_;
		simTimeSec_ = other.simTimeSec_;
		lastStrikeId_ = other.lastStrikeId_;
		lastRefPosM_ = other.lastRefPosM_;
		lastSynoptic_ = other.lastSynoptic_;
		lastSample_ = other.lastSample_;
		lastCoupling_ = other.lastCoupling_;
		lastThunder_ = other.lastThunder_;
		lastElectricField_ = other.lastElectricField_;
		lastSnowRunoffKg_ = other.lastSnowRunoffKg_;
		lastMeanFootingFriction_ = other.lastMeanFootingFriction_;
		lastActivePrecipParticles_ = other.lastActivePrecipParticles_;
		copyEnginesFrom( other );
		return *this;
	}

	DistrictAtmosphereBridge( DistrictAtmosphereBridge&& ) noexcept = default;
	DistrictAtmosphereBridge& operator=( DistrictAtmosphereBridge&& ) noexcept = default;

	// Synchronizes and advances all three Frontier Weather Engine subsystems from City state.
	// Strictly lock-free and zero heap allocations in steady state.
	void stepFromCity( const City& city, V3 refPosCm, float dt ) noexcept {
		using namespace ::engine::world::weather;
		if ( !atmosphere_ || !electricity_ || !precipitation_ || !std::isfinite( dt ) || dt <= 0.f )
			return;

		simTimeSec_ += double( dt );
		const simd_float3 refPosM = simd_float3{ refPosCm.x * 0.01f, refPosCm.y * 0.01f, refPosCm.z * 0.01f };
		lastRefPosM_ = refPosM;
		const Climate syn = city.climate( refPosCm, false );
		lastSynoptic_ = syn;

		const float tempK = std::clamp( syn.airC + kWeatherZeroCelsiusK, 180.f, 360.f );
		const float rh01 = std::clamp( syn.relativeHumidity, 0.f, 1.f );
		const float rainMmHr = std::max( 0.f, ( syn.rain + 0.63f * syn.sleet ) * 24.f );
		const float snowMmHr = std::max( 0.f, ( syn.snow + 0.37f * syn.sleet ) * 18.f );
		const float hailMmHr = std::max( 0.f, syn.storm * syn.sleet * 8.f );
		const float cloudCov01 =
			std::clamp( std::max( { syn.rain + syn.sleet + syn.snow, syn.storm, syn.fog * 0.85f } ), 0.f, 1.f );
		const float pressurePa = kWeatherStdAtmPa - 2400.f * std::clamp( syn.storm, 0.f, 1.f );
		const FogRegime fogRegime =
			( syn.snow > 0.25f )
				? kFogRegimeFreezingRimeFog
				: ( syn.fog > 0.05f ? kFogRegimeAdvectionSeaFog : kFogRegimeClear );

		// 1. Frontier AtmosphericWeatherCore
		atmosphere_->setSunDirection( simd_float3{ syn.lightDirection.x, syn.lightDirection.y, syn.lightDirection.z } );
		atmosphere_->setSynopticForcingImmediate( simd_float3{ syn.windMps.x, syn.windMps.y, syn.windMps.z },
												  tempK, rh01, pressurePa, rainMmHr, snowMmHr, hailMmHr,
												  cloudCov01, fogRegime );
		atmosphere_->stepFixed( dt );
		lastSample_ = atmosphere_->sampleWeather3D( refPosM );
		lastCoupling_ = atmosphere_->buildCouplingPacket( refPosM );
		ORRA_MARK_MODULE_RAN( "World/Weather/Frontier/AtmosphericWeatherCore" );

		// 2. Frontier AtmosphericElectricityAndThunder
		const float sampleRh01 = weatherSampleRelativeHumidity01( lastSample_ );
		electricity_->setAtmosphere( lastSample_.temperatureK, lastSample_.barometricPressurePa, sampleRh01,
									 lastSample_.windXMps, lastSample_.windYMps, lastSample_.windZMps );
		const float stormScale = std::clamp( syn.storm, 0.f, 1.f );
		electricity_->setStormCharges( 40.f * stormScale, -40.f * stormScale, 4.f * stormScale );
		if ( syn.strikeId != 0u && syn.strikeId != lastStrikeId_ ) {
			lastStrikeId_ = syn.strikeId;
			const simd_float3 strikeM{ syn.strikeCm.x * 0.01f, syn.strikeCm.y * 0.01f, syn.strikeCm.z * 0.01f };
			electricity_->setStormCenter( strikeM.x, strikeM.y );
			(void)electricity_->triggerStrike( kBoltCloudToGroundNeg, strikeM.x, strikeM.y,
											   std::max( strikeM.z + 250.f, 850.f ), strikeM.x, strikeM.y,
											   strikeM.z );
		}
		electricity_->step( dt );
		lastElectricField_ = electricity_->evalElectricFieldAt( refPosM.x, refPosM.y, refPosM.z );
		lastThunder_ =
			electricity_->sampleThunderAtListener( refPosM.x, refPosM.y, refPosM.z, electricity_->timeSec() );
		ORRA_MARK_MODULE_RAN( "World/Weather/Frontier/AtmosphericElectricityAndThunder" );

		// 3. Frontier PrecipitationSnowAndLensOptics
		PrecipStepUniforms step = makeDefaultStepUniforms( precipCfg_ );
		step.dtS = dt;
		step.windX = lastSample_.windXMps;
		step.windY = lastSample_.windYMps;
		step.windZ = lastSample_.windZMps;
		step.gustAmpMps = lastSample_.gustTurbulenceMps;
		step.temperatureK = lastSample_.temperatureK;
		step.relativeHumidity01 = sampleRh01;
		step.rainRateMmHr = lastSample_.rainRateMmHr;
		step.snowRateMmHr = lastSample_.snowRateMmHr;
		step.hailRateMmHr = lastSample_.hailRateMmHr;
		step.freezingRainRateMmHr = ( lastSample_.temperatureK < kPslZeroCelsiusK && lastSample_.rainRateMmHr > 0.f )
										? lastSample_.rainRateMmHr
										: 0.f;
		step.simTimeSec = static_cast<float>( simTimeSec_ );
		step.snowOriginX = refPosM.x - 0.5f * float( precipCfg_.snowGridDimX ) * precipCfg_.snowCellSizeM;
		step.snowOriginY = refPosM.y - 0.5f * float( precipCfg_.snowGridDimY ) * precipCfg_.snowCellSizeM;
		step.groundHeightZ = refPosM.z;
		step.camPosX = refPosM.x;
		step.camPosY = refPosM.y;
		step.camPosZ = refPosM.z + 1.65f;
		precipitation_->stepAllCpu( step );
		precipitation_->clearDeformStamps();

		lastSnowRunoffKg_ = precipitation_->totalMeltwaterRunoffKg();
		lastActivePrecipParticles_ = precipitation_->activeParticleCount();
		const auto cells = precipitation_->snowCells();
		if ( !cells.empty() ) {
			float frictionSum = 0.f;
			for ( const auto& c : cells )
				frictionSum += c.footingFriction;
			lastMeanFootingFriction_ = frictionSum / float( cells.size() );
		}
		ORRA_MARK_MODULE_RAN( "World/Weather/Frontier/PrecipitationSnowAndLensOptics" );
	}

	// Evaluates per-actor 3D exposure through Frontier AtmosphericWeatherCore while honoring
	// City shelter geometry & water-basin immersion authority, and enqueues moving footprint
	// stamps into Frontier PrecipitationSnowAndLensOptics when snow/glaze is present.
	[[nodiscard]] Exposure evaluateActorExposure( V3 posCm, const Exposure& cityLocal, float speedMps ) noexcept {
		using namespace ::engine::world::weather;
		Exposure out = cityLocal;
		if ( !atmosphere_ || !atmosphere_->isActive() )
			return out;

		const simd_float3 posM{ posCm.x * 0.01f, posCm.y * 0.01f, posCm.z * 0.01f };
		const WeatherSample3D ws = atmosphere_->sampleWeather3D( posM );
		const float lapseDeltaC = ( ws.temperatureK - kWeatherZeroCelsiusK ) - lastSynoptic_.airC;
		out.airC = std::clamp( cityLocal.airC + ( std::isfinite( lapseDeltaC ) ? lapseDeltaC : 0.f ), -90.f, 90.f );

		const float rhWs = weatherSampleRelativeHumidity01( ws );
		const float rhShift = cityLocal.relativeHumidity - lastSynoptic_.relativeHumidity;
		out.relativeHumidity = std::clamp( rhWs + ( std::isfinite( rhShift ) ? rhShift : 0.f ), 0.f, 1.f );

		if ( cityLocal.sheltered ) {
			out.sheltered = true;
			out.rain = 0.f;
		} else {
			out.sheltered = false;
			const float skyExp = weatherSampleSkyExposure01( ws );
			out.rain = std::clamp( cityLocal.rain * skyExp, 0.f, 1.f );
			const float localWindSq = simd_length_squared( cityLocal.windMps );
			const float synWindSq = simd_length_squared( lastSynoptic_.windMps );
			if ( localWindSq > 1.e-8f && synWindSq > 1.e-8f ) {
				const float frontScale = std::min( 2.f, std::sqrt( localWindSq / synWindSq ) );
				const V3 frontierWind = V3{ ws.windXMps, ws.windYMps, ws.windZMps } * frontScale;
				if ( std::isfinite( frontierWind.x ) && std::isfinite( frontierWind.y ) &&
					 std::isfinite( frontierWind.z ) && simd_length_squared( frontierWind ) < 39000.f ) {
					out.windMps = frontierWind;
				}
			} else if ( localWindSq <= 1.e-8f ) {
				out.windMps = V3{};
			}
		}

		// Record physical footprint deformation into Frontier snow/glaze hydrology when snow is active.
		if ( precipitation_ && precipitation_->isActive() && speedMps > 0.1f &&
			 ( ws.snowRateMmHr > 0.05f || precipitation_->totalSnowMassKg() > 1.e-4 ) ) {
			const SnowDeformStampGpu stamp = makeSnowDeformStamp(
				posM.x, posM.y, posM.z, 0.22f, 0.06f, 0.f, 0.f, precipCfg_.snowRimDisplaceRatio, 0.f,
				kSnowStampFootprint );
			(void)precipitation_->enqueueDeformStamp( stamp );
		}

		return out;
	}

	[[nodiscard]] const ::engine::world::weather::WeatherSample3D& lastSample3D() const noexcept {
		return lastSample_;
	}
	[[nodiscard]] const ::engine::world::weather::WeatherAtmosphereCouplingPacket&
	couplingPacket() const noexcept {
		return lastCoupling_;
	}
	[[nodiscard]] const ::engine::world::weather::ThunderListenerSample& lastThunderSample() const noexcept {
		return lastThunder_;
	}
	[[nodiscard]] const ::engine::world::weather::ElectricFieldGridSample& lastElectricField() const noexcept {
		return lastElectricField_;
	}
	[[nodiscard]] double snowRunoffKg() const noexcept { return lastSnowRunoffKg_; }
	[[nodiscard]] float meanFootingFriction() const noexcept { return lastMeanFootingFriction_; }
	[[nodiscard]] uint32_t activePrecipParticles() const noexcept { return lastActivePrecipParticles_; }
	[[nodiscard]] double simulationTimeSec() const noexcept { return simTimeSec_; }

	[[nodiscard]] const ::engine::world::weather::AtmosphericWeatherDirector& atmosphereDirector() const noexcept {
		return *atmosphere_;
	}
	[[nodiscard]] const ::engine::world::weather::AtmosphericElectricityEngine& electricityEngine() const noexcept {
		return *electricity_;
	}
	[[nodiscard]] const ::engine::world::weather::PrecipitationSnowAndLensEngine&
	precipitationEngine() const noexcept {
		return *precipitation_;
	}

private:
	void initEngines() {
		atmosphere_ = std::make_unique<::engine::world::weather::AtmosphericWeatherDirector>();
		atmosphere_->initialize( atmosCfg_ );
		electricity_ = std::make_unique<::engine::world::weather::AtmosphericElectricityEngine>( elecCfg_ );
		precipitation_ = std::make_unique<::engine::world::weather::PrecipitationSnowAndLensEngine>( precipCfg_ );
		const auto initStep = ::engine::world::weather::makeDefaultStepUniforms( precipCfg_ );
		precipitation_->seedPrecipitationParticles( precipCfg_.maxPrecipParticles, 1337u, initStep );
		lastActivePrecipParticles_ = precipitation_->activeParticleCount();
	}

	void copyEnginesFrom( const DistrictAtmosphereBridge& other ) {
		atmosphere_ = std::make_unique<::engine::world::weather::AtmosphericWeatherDirector>();
		atmosphere_->initialize( atmosCfg_ );
		if ( other.atmosphere_ && other.atmosphere_->isActive() ) {
			const auto srcCells = other.atmosphere_->shelterCells();
			const auto srcTerrain = other.atmosphere_->terrainHeights();
			for ( uint32_t y = 0u; y < atmosCfg_.shelterDimY; ++y ) {
				for ( uint32_t x = 0u; x < atmosCfg_.shelterDimX; ++x ) {
					const size_t idx = size_t( y ) * size_t( atmosCfg_.shelterDimX ) + size_t( x );
					if ( idx < srcCells.size() )
						atmosphere_->setShelterCell( x, y, srcCells[idx] );
					if ( idx < srcTerrain.size() )
						atmosphere_->setTerrainHeight( x, y, srcTerrain[idx] );
				}
			}
			atmosphere_->rebuildShelterAux();
		}

		electricity_ = std::make_unique<::engine::world::weather::AtmosphericElectricityEngine>(
			other.electricity_ ? *other.electricity_
							   : ::engine::world::weather::AtmosphericElectricityEngine( elecCfg_ ) );

		precipitation_ = std::make_unique<::engine::world::weather::PrecipitationSnowAndLensEngine>( precipCfg_ );
		if ( other.precipitation_ && other.precipitation_->isActive() ) {
			const auto srcParts = other.precipitation_->particles();
			precipitation_->setActiveParticleCount( static_cast<uint32_t>( srcParts.size() ) );
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( srcParts.size() ); ++i )
				precipitation_->setParticle( i, srcParts[i] );
			const auto srcSnow = other.precipitation_->snowCells();
			const auto srcShelter = other.precipitation_->shelterMask();
			const auto srcTerrain = other.precipitation_->terrainHeight();
			const auto srcRunoff = other.precipitation_->snowRunoffLitersPerM2();
			auto dstRunoff = precipitation_->mutableSnowRunoffLitersPerM2();
			for ( uint32_t y = 0u; y < precipCfg_.snowGridDimY; ++y ) {
				for ( uint32_t x = 0u; x < precipCfg_.snowGridDimX; ++x ) {
					const size_t idx = size_t( y ) * size_t( precipCfg_.snowGridDimX ) + size_t( x );
					if ( idx < srcSnow.size() )
						precipitation_->setSnowCell( x, y, srcSnow[idx] );
					if ( idx < srcShelter.size() )
						precipitation_->setSnowShelterCell( x, y, srcShelter[idx] );
					if ( idx < srcTerrain.size() )
						precipitation_->setSnowTerrainHeightCell( x, y, srcTerrain[idx] );
					if ( idx < srcRunoff.size() && idx < dstRunoff.size() )
						dstRunoff[idx] = srcRunoff[idx];
				}
			}
			for ( const auto& stamp : other.precipitation_->deformStamps() )
				(void)precipitation_->enqueueDeformStamp( stamp );
			for ( const auto& drop : other.precipitation_->lensDroplets() )
				(void)precipitation_->addLensDroplet( drop );
		}
	}

	::engine::world::weather::AtmosphericWeatherCoreConfig atmosCfg_{};
	::engine::world::weather::AtmosphericElectricityConfig elecCfg_{};
	::engine::world::weather::PrecipitationSnowAndLensConfig precipCfg_{};
	std::unique_ptr<::engine::world::weather::AtmosphericWeatherDirector> atmosphere_;
	std::unique_ptr<::engine::world::weather::AtmosphericElectricityEngine> electricity_;
	std::unique_ptr<::engine::world::weather::PrecipitationSnowAndLensEngine> precipitation_;
	double simTimeSec_ = 0.0;
	uint32_t lastStrikeId_ = 0u;
	simd_float3 lastRefPosM_{ 0.f, 0.f, 0.f };
	Climate lastSynoptic_{};
	::engine::world::weather::WeatherSample3D lastSample_{};
	::engine::world::weather::WeatherAtmosphereCouplingPacket lastCoupling_{};
	::engine::world::weather::ThunderListenerSample lastThunder_{};
	::engine::world::weather::ElectricFieldGridSample lastElectricField_{};
	double lastSnowRunoffKg_ = 0.0;
	float lastMeanFootingFriction_ = 0.75f;
	uint32_t lastActivePrecipParticles_ = 0u;
};

// Walk the live simulation lists, never the visible draw calls. Keep the
// previous neighbourhood across a boundary, plus both releasing actors.
class Residents {
	struct Body {
		uint32_t id = 0;
		uint64_t last = 0;
		V3 root{};
		float phase = 0;
		Coating coat{};
	};
	std::array<Body, 2 * ActorHistory::capacity> body{};
	uint64_t serial = 0;
	::game::orra::city::WeatherConfig cfg_{};
	DistrictAtmosphereBridge bridge_{};

	Body& acquire( const Actor& actor ) {
		if ( !actor.instance )
			throw std::logic_error( "Missing actor weather identity" );
		auto* oldest = &body[0];
		for ( auto& b : body ) {
			if ( b.id == actor.instance )
				return b;
			if ( b.last < oldest->last )
				oldest = &b;
		}
		if ( oldest->last >= serial )
			throw std::length_error( "Resident surface budget" );
		*oldest = { actor.instance, 0, actor.pos, actor.phase, {} };
		return *oldest;
	}

public:
	Residents() = default;
	explicit Residents( const ::game::orra::city::WeatherConfig& cfg ) : cfg_( cfg ) {}
	Residents( const ::game::orra::city::WeatherConfig& cfg, ::engine::core::ConfigRegistry& registry )
		: cfg_( cfg ), bridge_( DistrictAtmosphereBridge::fromRegistry( registry ) ) {}

	[[nodiscard]] const ::game::orra::city::WeatherConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const DistrictAtmosphereBridge& atmosphere() const noexcept { return bridge_; }
	[[nodiscard]] DistrictAtmosphereBridge& atmosphere() noexcept { return bridge_; }

	void sample( const City& city, const Cast& cast, const Procession& procession, float dt ) {
		if ( !std::isfinite( dt ) || dt < 0.f || dt > cfg_.maxStepDtSeconds )
			throw std::invalid_argument( "Surface step" );
		if ( dt == 0.f )
			return;
		++serial;

		// Pick an order-independent reference anchor (lowest active instance ID) so draw-list
		// reordering cannot shift district atmosphere stepping.
		V3 refPosCm{};
		uint32_t minInstance = UINT32_MAX;
		auto considerAnchor = [&]( const Actor& a ) noexcept {
			if ( a.instance != 0u && a.instance < minInstance ) {
				minInstance = a.instance;
				refPosCm = a.pos;
			}
		};
		for ( const auto& a : cast.visible )
			considerAnchor( a );
		for ( const auto& a : procession.visible )
			considerAnchor( a );
		if ( auto a = cast.afterimage() )
			considerAnchor( a->actor );
		if ( auto a = procession.afterimage() )
			considerAnchor( a->actor );
		bridge_.stepFromCity( city, refPosCm, dt );

		auto actor = [&]( const Actor& a ) {
			auto& b = acquire( a );
			if ( b.last == serial )
				throw std::logic_error( "Duplicate actor weather update" );
			const bool continuous = b.last + 1 == serial;
			float dp = continuous ? std::abs( b.phase - a.phase ) : 0.f;
			if ( dp > cfg_.maxPhaseJump )
				dp = 0.f;
			V3 position = a.pos;
			if ( a.action == 31 ) {
				const bool second = a.phase > 1.f;
				position += rook::turn( rook::carriage( a.load, a.phase - float( second ), second ).origin );
			}
			// The ferryman's displacement is in centimetres. Sample the
			// moving keel, not the height of the elevated passenger seat.
			if ( a.action == 30 ) {
				position += quay::world( ferryWaterline( V3{ a.load.pressure.x, 0, a.load.pressure.y } ) );
			}
			const float speed = continuous ? simd_distance( position, b.root ) * .01f / dt : 0.f;
			// Target range in centimetres is not a rate of muscular work.
			const float load = a.action == 30
								   ? std::max( a.load.strain.x, a.load.strain.y >= 0.f ? a.load.strain.w : 0.f )
							   : a.action == 31 ? simd_length( a.load.strain )
							   : a.action == 4	? a.load.strain.x
												: simd_length( a.load.pressure );
			float agitation = cfg_.agitationSpeedWeight * speed + cfg_.agitationPhaseRateWeight * dp / dt +
							  cfg_.agitationLoadWeight * load;
			if ( a.action == 21 )
				agitation += cfg_.applauseStrainAgitationWeight * simd_length( a.load.strain );
			auto local = bridge_.evaluateActorExposure( position, city.exposure( position ), speed );
			// During departure this actor descends through the basin,
			// never through the city's underground passages.
			if ( a.action == 30 && local.surfaceCm > -100.f && quay::paid( a.load ) > 0.f ) {
				local.surfaceCm += quay::passageDepth( a.load );
				local.immersion = ramp( cfg_.immersionStartCm, cfg_.immersionFullCm, local.surfaceCm );
			}
			b.coat.advance( local, dt, agitation );
			b.phase = a.phase;
			b.root = position;
			b.last = serial;
		};
		for ( const auto& a : cast.visible )
			actor( a );
		for ( const auto& a : procession.visible )
			actor( a );
		if ( auto a = cast.afterimage() )
			actor( a->actor );
		if ( auto a = procession.afterimage() )
			actor( a->actor );
	}
	const Coating& surface( uint32_t id ) const {
		for ( auto& b : body )
			if ( b.id == id && id )
				return b.coat;
		// Spawn before the first step is dry. No elapsed rainfall credit.
		static constexpr Coating dry{};
		return dry;
	}
	uint64_t digest() const {
		auto key = serial;
		for ( auto& b : body )
			if ( b.id ) {
				key = std::rotl( key, 11 ) ^ b.id ^ b.last ^ b.coat.digest();
				for ( float x : { b.root.x, b.root.y, b.root.z, b.phase } )
					key = ( key ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull;
			}
		return key;
	}
};
} // namespace orra::weather
