#pragma once

// Frontier Weather, Hydrological Water Bodies & 48-Mode Physical Decay:
//   - world.weather_front : AtmosphericWeatherDirector (ABL wind, fog extinction, visibility, shelter)
//   - world.hydrology     : HydrologicalWaterSystem (open-channel depth, velocity, obstacle wake & foam)
//   - world.decay_zone    : DecayDeformationField + DecayMechanismCatalog (48 modes, depth, roughness, K_t)

#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/World/OpenWorld/HydrologicalWaterBodiesEngine.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"
#include "Show.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace orra::stage {

namespace weather = ::engine::world::weather;
namespace hydro = ::engine::world::openworld;
namespace decay = ::engine::physics::deformation::multiscale;

enum class WeatherFogRegime : uint8_t {
	Clear = 0,
	RadiationValleyFog = 1,
	AdvectionSeaFog = 2,
	SteamFog = 3,
	FreezingRimeFog = 4,
	DustHaboob = 5,
	WhiteoutBlizzard = 6,
};

struct WeatherFrontDesc {
	float windSpeedMps = 12.f;
	float cloudCover01 = 0.75f;
	float rainRateMmHr = 12.f;
	WeatherFogRegime fogRegime = WeatherFogRegime::AdvectionSeaFog;
	float windAzimuthDeg = 25.f;
	float temperatureC = 12.f;
	float relativeHumidity01 = 0.88f;
	float probeHeightM = 2.0f;
	float shelterWindbreakHeightM = 0.f;
	simd_float3 positionCm{ 0.f, 0.f, 0.f };
};

struct HydrologyChannelDesc {
	float dischargeM3S = 18.f;
	float channelWidthM = 8.f;
	float obstacleRadiusM = 1.2f;
	float channelSlope = 0.015f;
	float bedDepthM = 2.0f;
	float manningRoughness = 0.035f;
	float channelLengthM = 40.f;
	simd_float3 positionCm{ 0.f, 0.f, 0.f };
};

struct DecayZoneDesc {
	uint32_t mechanismId = 0u;
	float ageYears = 15.f;
	float moisture01 = 0.65f;
	float radiusM = 2.0f;
	float ageRateYearsPerSec = 0.f;
	float salinity01 = 0.2f;
	float acidity01 = 0.1f;
	float temperatureC = 15.f;
	float intensity01 = 1.0f;
	simd_float3 positionCm{ 0.f, 0.f, 0.f };
};

class WorldFrontier final : public System {
public:
	static void describe( std::vector<Kind>& kinds, const weather::AtmosphericWeatherCoreConfig& wCfg,
						  const hydro::HydrologicalWaterConfig& hCfg,
						  const decay::DecayAndAgingDeformationConfig& ) {
		{
			WeatherFrontDesc usual{};
			usual.temperatureC = wCfg.baseSeaLevelTempK - 273.15f;
			usual.relativeHumidity01 = wCfg.baseRelativeHumidity;
			Kind wf = Kind::of<WeatherFrontDesc>( "world", "weather_front" );
			wf.rules = describe::rules( usual );
			kinds.push_back( std::move( wf )
								 .place( "positionCm" )
								 .aim( "windAzimuthDeg" )
								 .level( "probeHeightM" )
								 .level( "shelterWindbreakHeightM" )
								 .looks( "weather", "first" )
								 .first( { "windSpeedMps", "cloudCover01", "rainRateMmHr", "fogRegime" } ) );
		}
		{
			HydrologyChannelDesc usual{};
			usual.manningRoughness = hCfg.hydraulics.defaultManningRoughnessRiver;
			Kind hy = Kind::of<HydrologyChannelDesc>( "world", "hydrology" );
			hy.rules = describe::rules( usual );
			kinds.push_back( std::move( hy )
								 .place( "positionCm" )
								 .reach( "obstacleRadiusM" )
								 .level( "bedDepthM", { .from = "positionCm", .down = true } )
								 .size( "channelLengthM", "channelWidthM", { .across = "alongDir", .up = "acrossDir" } )
								 .looks( "water", "first" )
								 .first( { "dischargeM3S", "channelWidthM", "obstacleRadiusM" } ) );
		}
		kinds.push_back( Kind::of<DecayZoneDesc>( "world", "decay_zone" )
							 .place( "positionCm" )
							 .reach( "radiusM" )
							 .looks( "region", "second" )
							 .first( { "mechanismId", "ageYears", "moisture01" } ) );
	}

	void build( Setting& setting, Recorder& record ) override {
		wCfg_ = configured<weather::AtmosphericWeatherCoreConfig>(
			setting, "World/Weather/Frontier/AtmosphericWeatherCore" );
		hCfg_ = configured<hydro::HydrologicalWaterConfig>(
			setting, "World/OpenWorld/HydrologicalWaterBodiesEngine" );
		dCfg_ = configured<decay::DecayAndAgingDeformationConfig>(
			setting, "Physics/Deformation/MultiScale/DecayAndAgingDeformation" );

		WeatherFrontDesc usualWeather{};
		usualWeather.temperatureC = wCfg_.baseSeaLevelTempK - 273.15f;
		usualWeather.relativeHumidity01 = wCfg_.baseRelativeHumidity;
		HydrologyChannelDesc usualHydro{};
		usualHydro.manningRoughness = hCfg_.hydraulics.defaultManningRoughnessRiver;

		for ( const Item& item : setting.document.items ) {
			if ( item.kind == "world.weather_front" ) {
				const auto desc = made<WeatherFrontDesc>( item, setting.faults, {}, {}, usualWeather );
				if ( !desc )
					continue;
				if ( desc->windSpeedMps < 0.f || desc->windSpeedMps > wCfg_.maxWindSpeedMps ) {
					setting.faults.push_back( { item.id, "windSpeedMps", "is outside the engine's wind speed bounds" } );
					continue;
				}
				if ( desc->cloudCover01 < 0.f || desc->cloudCover01 > 1.f ) {
					setting.faults.push_back( { item.id, "cloudCover01", "must be 0 to 1" } );
					continue;
				}
				if ( desc->rainRateMmHr < 0.f ) {
					setting.faults.push_back( { item.id, "rainRateMmHr", "must be non-negative" } );
					continue;
				}
				WeatherEntry entry{};
				entry.id = item.id;
				entry.desc = *desc;
				weather::AtmosphericWeatherCoreConfig hostCfg = wCfg_;
				const float cx = desc->positionCm.x * 0.01f;
				const float cy = desc->positionCm.y * 0.01f;
				hostCfg.worldOriginM = simd_make_float3( cx - 64.f, cy - 64.f, 0.f );
				hostCfg.worldSpanM = simd_make_float3( 128.f, 128.f, 128.f );
				hostCfg.shelterDimX = 64u;
				hostCfg.shelterDimY = 64u;
				hostCfg.grid3dDimX = 8u;
				hostCfg.grid3dDimY = 8u;
				hostCfg.grid3dDimZ = 4u;
				entry.director = std::make_unique<weather::AtmosphericWeatherDirector>();
				entry.director->initialize( hostCfg );
				if ( desc->shelterWindbreakHeightM > 0.1f ) {
					weather::ShelterCellGpu wall = weather::makeOpenSkyShelterCell();
					wall.windbreakHeightM = desc->shelterWindbreakHeightM;
					wall.porosityAndFlags =
						weather::packShelterPorosityAndFlags( 0.2f, weather::kShelterHasWindbreak );
					// Place windbreak 4 m upwind of the probe (2 m shelter cell resolution) so leeward
					// windbreak shelter cone attenuation is physically resolved at probeHeightM.
					const float azRad = desc->windAzimuthDeg * ( weather::kWeatherPi / 180.f );
					const float ux = cx - std::cos( azRad ) * 4.f;
					const float uy = cy - std::sin( azRad ) * 4.f;
					entry.director->paintShelterRectWorld( ux - 4.f, ux + 4.f, uy - 4.f, uy + 4.f, wall );
					entry.director->rebuildShelterAux();
				}
				weathers_.push_back( std::move( entry ) );
			} else if ( item.kind == "world.hydrology" ) {
				const auto desc = made<HydrologyChannelDesc>( item, setting.faults, {}, {}, usualHydro );
				if ( !desc )
					continue;
				if ( desc->dischargeM3S <= 0.f ) {
					setting.faults.push_back( { item.id, "dischargeM3S", "must be positive" } );
					continue;
				}
				if ( desc->channelWidthM < 0.25f ) {
					setting.faults.push_back( { item.id, "channelWidthM", "must be at least 0.25 m" } );
					continue;
				}
				if ( desc->obstacleRadiusM < 0.f ) {
					setting.faults.push_back( { item.id, "obstacleRadiusM", "must be non-negative" } );
					continue;
				}
				HydroEntry entry{};
				entry.id = item.id;
				entry.desc = *desc;
				hydro::HydrologicalWaterConfig hostCfg = hCfg_;
				hostCfg.budgets.flowmapGridDim = 32u;
				entry.system = std::make_unique<hydro::HydrologicalWaterSystem>();
				entry.system->configure( hostCfg );
				buildRiver( entry, desc->dischargeM3S );

				const float cx = desc->positionCm.x;
				const float cy = desc->positionCm.y;
				const float cz = desc->positionCm.z;
				const float halfL = desc->channelLengthM * 50.f;
				const float halfW = desc->channelWidthM * 50.f;
				Shape banks{ "segments",
							 "second",
							 { { cx - halfL, cy - halfW, cz },
							   { cx + halfL, cy - halfW, cz },
							   { cx - halfL, cy + halfW, cz },
							   { cx + halfL, cy + halfW, cz } } };
				record.shape( item.id, std::move( banks ) );
				record.place( item.id, "alongDir", V3{ 1., 0., 0. } );
				record.place( item.id, "acrossDir", V3{ 0., 1., 0. } );
				hydros_.push_back( std::move( entry ) );
			} else if ( item.kind == "world.decay_zone" ) {
				const auto desc = made<DecayZoneDesc>( item, setting.faults );
				if ( !desc )
					continue;
				if ( desc->mechanismId >= decay::kDecayBuiltInMechanismCount ) {
					setting.faults.push_back( { item.id, "mechanismId", "must be 0 to 47" } );
					continue;
				}
				if ( desc->ageYears < 0.f ) {
					setting.faults.push_back( { item.id, "ageYears", "must be non-negative" } );
					continue;
				}
				if ( desc->moisture01 < 0.f || desc->moisture01 > 1.f ) {
					setting.faults.push_back( { item.id, "moisture01", "must be 0 to 1" } );
					continue;
				}
				if ( !decayCatalog_ )
					decayCatalog_ = std::make_unique<decay::DecayMechanismCatalog>();

				DecayEntry entry{};
				entry.id = item.id;
				entry.desc = *desc;
				entry.field = std::make_unique<decay::DecayDeformationField>( dCfg_ );
				entry.env = makeCatalyst( *desc );
				const simd_float3 posM = simd_make_float3( desc->positionCm.x * 0.01f, desc->positionCm.y * 0.01f,
														   desc->positionCm.z * 0.01f );
				const float ageSec = desc->ageYears * 365.25f * decay::kDecaySecondsPerDay;
				const uint16_t seed = uint16_t( ( numberOf( item.id ) & 0xFFFFu ) | 1u );
				(void)entry.field->addDecayZone( posM, simd_make_float3( 0.f, 0.f, 1.f ), 0.f,
												 std::max( desc->radiusM, 0.1f ), desc->mechanismId, *decayCatalog_,
												 ageSec, std::clamp( desc->intensity01, 0.f, 1.f ), 1.f, entry.env,
												 seed );
				record.text( item.id, "mechanism", std::string( decayCatalog_->nameOf( desc->mechanismId ) ) );

				Shape ring{ "line", "quiet", {} };
				const double radCm = double( std::max( desc->radiusM, 0.1f ) ) * 100.;
				for ( int i = 0; i <= 32; ++i ) {
					const double a = 2. * 3.14159265358979323846 * i / 32.;
					ring.points.push_back( { double( desc->positionCm.x ) + radCm * std::cos( a ),
											 double( desc->positionCm.y ) + radCm * std::sin( a ),
											 double( desc->positionCm.z ) } );
				}
				record.shape( item.id, std::move( ring ) );
				decays_.push_back( std::move( entry ) );
			}
		}
	}

	void step( Frame& frame, Recorder& record ) override {
		stepWeather( frame, record );
		stepHydrology( frame, record );
		stepDecay( frame, record );
	}

private:
	struct WeatherEntry {
		std::string id;
		WeatherFrontDesc desc;
		std::unique_ptr<weather::AtmosphericWeatherDirector> director;
	};
	struct HydroEntry {
		std::string id;
		HydrologyChannelDesc desc;
		std::unique_ptr<hydro::HydrologicalWaterSystem> system;
	};
	struct DecayEntry {
		std::string id;
		DecayZoneDesc desc;
		decay::DecayEnvironmentCatalyst env{};
		std::unique_ptr<decay::DecayDeformationField> field;
	};

	[[nodiscard]] static weather::FogRegime fogRegimeOf( WeatherFogRegime r ) noexcept {
		switch ( r ) {
			case WeatherFogRegime::Clear:
				return weather::kFogRegimeClear;
			case WeatherFogRegime::RadiationValleyFog:
				return weather::kFogRegimeRadiationValleyFog;
			case WeatherFogRegime::AdvectionSeaFog:
				return weather::kFogRegimeAdvectionSeaFog;
			case WeatherFogRegime::SteamFog:
				return weather::kFogRegimeSteamFog;
			case WeatherFogRegime::FreezingRimeFog:
				return weather::kFogRegimeFreezingRimeFog;
			case WeatherFogRegime::DustHaboob:
				return weather::kFogRegimeDustHaboob;
			case WeatherFogRegime::WhiteoutBlizzard:
				return weather::kFogRegimeWhiteoutBlizzard;
		}
		return weather::kFogRegimeClear;
	}

	[[nodiscard]] static decay::DecayEnvironmentCatalyst makeCatalyst( const DecayZoneDesc& d ) noexcept {
		decay::DecayEnvironmentCatalyst env{};
		env.wetness01 = std::clamp( d.moisture01, 0.f, 1.f );
		env.salinity01 = std::clamp( d.salinity01, 0.f, 1.f );
		env.acidity01 = std::clamp( d.acidity01, 0.f, 1.f );
		env.temperatureC = d.temperatureC;
		env.freezeThawCycles = d.temperatureC < 2.f ? 25.f : 2.f;
		env.uvExposure01 = 0.35f;
		env.shadeMoisture01 = std::clamp( d.moisture01 * 0.75f, 0.f, 1.f );
		env.coatingBreach01 = 0.55f;
		return env;
	}

	static void buildRiver( HydroEntry& entry, float dischargeM3S ) noexcept {
		const HydrologyChannelDesc& d = entry.desc;
		entry.system->clearNetwork();
		const float cx = d.positionCm.x * 0.01f;
		const float cy = d.positionCm.y * 0.01f;
		const float cz = d.positionCm.z * 0.01f;
		const float halfL = std::max( d.channelLengthM * 0.5f, 4.f );
		const float slope = std::clamp( d.channelSlope, 0.001f, 0.25f );
		const float zUp = cz + halfL * slope;
		const float zMid = cz;
		const float zDown = cz - halfL * slope;

		const uint32_t splineId = entry.system->beginRiverSpline();
		const uint32_t n0 = entry.system->addRiverNode(
			hydro::makeRiverNode( cx - halfL, cy, zUp, d.channelWidthM, d.bedDepthM, dischargeM3S,
								  d.manningRoughness, splineId, hydro::kWaterRiver, hydro::kRiverNodeFlagSplineStart ) );
		const uint32_t n1 = entry.system->addRiverNode(
			hydro::makeRiverNode( cx, cy, zMid, d.channelWidthM, d.bedDepthM, dischargeM3S, d.manningRoughness,
								  splineId, hydro::kWaterRiver ) );
		const uint32_t n2 = entry.system->addRiverNode(
			hydro::makeRiverNode( cx + halfL, cy, zDown, d.channelWidthM, d.bedDepthM, dischargeM3S,
								  d.manningRoughness, splineId, hydro::kWaterRiver, hydro::kRiverNodeFlagSplineEnd ) );
		(void)entry.system->connectRiverNodes( n0, n1 );
		(void)entry.system->connectRiverNodes( n1, n2 );

		if ( d.obstacleRadiusM > 0.05f ) {
			(void)entry.system->addFlowObstacle( hydro::makeFlowObstacle(
				cx, cy, d.obstacleRadiusM, d.bedDepthM * 1.5f, 0.f, hydro::kObsBoulder, 1.f, true ) );
		}
		entry.system->solveNetwork();
	}

	void stepWeather( Frame& frame, Recorder& record ) {
		if ( weathers_.empty() )
			return;

		const bool hasShowClouds = frame.shown.contains( "NubisCloudCoverage01" );
		const double showClouds = hasShowClouds ? frame.shown.at( "NubisCloudCoverage01" ) : -1.;

		for ( size_t i = 0; i < weathers_.size(); ++i ) {
			WeatherEntry& entry = weathers_[i];
			const WeatherFrontDesc& d = entry.desc;
			const float azRad = d.windAzimuthDeg * ( weather::kWeatherPi / 180.f );
			// Modulate front gusting gently with shot progression so curves reflect live baroclinic flow.
			const float gustPhase = 1.f + 0.12f * std::sin( float( frame.seconds ) * 0.9f );
			const float windSpd = d.windSpeedMps * gustPhase;
			const simd_float3 windVec = simd_make_float3( windSpd * std::cos( azRad ), windSpd * std::sin( azRad ), 0.f );
			const float cloud01 = ( hasShowClouds && std::abs( showClouds - 0.35 ) > 1.e-3 )
									  ? float( std::clamp( 0.5 * double( d.cloudCover01 ) + 0.5 * showClouds, 0., 1. ) )
									  : d.cloudCover01;
			const float rainRate = d.rainRateMmHr * ( 0.9f + 0.2f * std::sin( float( frame.seconds ) * 0.55f ) );
			const float tempK = d.temperatureC + 273.15f;

			entry.director->setSynopticForcingImmediate( windVec, tempK, d.relativeHumidity01,
														 weather::kWeatherStdAtmPa - cloud01 * 1200.f, rainRate, 0.f,
														 0.f, cloud01, fogRegimeOf( d.fogRegime ) );
			if ( frame.dt > 0.f )
				entry.director->stepFixed( frame.dt );

			const simd_float3 probeM = simd_make_float3(
				float( d.positionCm.x * 0.01 + frame.cameraCm.x * 0.002 ),
				float( d.positionCm.y * 0.01 + frame.cameraCm.y * 0.002 ), std::max( d.probeHeightM, 0.25f ) );
			const weather::WeatherSample3D sample = entry.director->sampleWeather3D( probeM );
			const double ablSpeed =
				std::hypot( double( sample.windXMps ), double( sample.windYMps ), double( sample.windZMps ) );
			const double shelter01 = weather::weatherSampleWindbreakShelter01( sample );
			const double skyExp01 = weather::weatherSampleSkyExposure01( sample );
			const double cloudShad01 = weather::weatherSampleCloudShadow01( sample );
			const double rh01 = weather::weatherSampleRelativeHumidity01( sample );

			record.value( entry.id, "ablWindSpeedMps", ablSpeed );
			record.value( entry.id, "windXMps", sample.windXMps );
			record.value( entry.id, "windYMps", sample.windYMps );
			record.value( entry.id, "windZMps", sample.windZMps );
			record.value( entry.id, "gustTurbulenceMps", sample.gustTurbulenceMps );
			record.value( entry.id, "fogExtinctionPerM", sample.fogExtinctionPerM );
			record.value( entry.id, "visibilityM", sample.visibilityM );
			record.value( entry.id, "rainRateMmHr", sample.rainRateMmHr );
			record.value( entry.id, "shelter01", shelter01 );
			record.value( entry.id, "skyExposure01", skyExp01 );
			record.value( entry.id, "cloudShadow01", cloudShad01 );
			record.value( entry.id, "relativeHumidity01", rh01 );
			record.value( entry.id, "temperatureK", sample.temperatureK );
			record.value( entry.id, "dewPointK", sample.dewPointK );

			if ( i == 0u ) {
				frame.hasWeather = true;
				frame.weatherRainRateMmHr = sample.rainRateMmHr;
				frame.weatherFogExtinctionPerM = sample.fogExtinctionPerM;
				frame.weatherWindSpeedMps = ablSpeed;
			}
		}
	}

	void stepHydrology( const Frame& frame, Recorder& record ) {
		for ( HydroEntry& entry : hydros_ ) {
			const HydrologyChannelDesc& d = entry.desc;
			const float stormBoost =
				frame.hasWeather ? float( 1. + std::min( frame.weatherRainRateMmHr / 40., 0.5 ) ) : 1.f;
			const float liveQ = d.dischargeM3S * stormBoost * ( 1.f + 0.08f * std::sin( float( frame.seconds ) * 0.7f ) );
			buildRiver( entry, liveQ );
			entry.system->setTimeSec( float( frame.seconds ) );

			const float cx = d.positionCm.x * 0.01f;
			const float cy = d.positionCm.y * 0.01f;
			// Probe upstream of obstacle (clear channel) and in the immediate obstacle wake.
			const float probeClearX = cx - std::max( d.obstacleRadiusM * 2.5f, 3.0f );
			const float probeWakeX = cx + std::max( d.obstacleRadiusM * 1.6f, 1.0f );
			const hydro::WaterFlowCellGpu clearCell = entry.system->evaluateAnalyticalFlowAtWorldXY( probeClearX, cy );
			const hydro::WaterFlowCellGpu wakeCell = entry.system->evaluateAnalyticalFlowAtWorldXY( probeWakeX, cy );

			const double speedClear = std::hypot( double( clearCell.velocityXY.x ), double( clearCell.velocityXY.y ) );
			const double speedWake = std::hypot( double( wakeCell.velocityXY.x ), double( wakeCell.velocityXY.y ) );
			const double depth = double( clearCell.waterDepthM );
			const double froude = depth > 1.e-4 ? speedClear / std::sqrt( 9.80665 * depth ) : 0.;

			record.value( entry.id, "dischargeM3S", liveQ );
			record.value( entry.id, "waterDepthM", depth );
			record.value( entry.id, "waterSurfaceZM", clearCell.waterSurfaceZ );
			record.value( entry.id, "flowSpeedMps", speedClear );
			record.value( entry.id, "velocityXMps", clearCell.velocityXY.x );
			record.value( entry.id, "velocityYMps", clearCell.velocityXY.y );
			record.value( entry.id, "wakeSpeedMps", speedWake );
			record.value( entry.id, "foamWhitewater01", std::max( clearCell.foamWhitewater01, wakeCell.foamWhitewater01 ) );
			record.value( entry.id, "turbulenceCurl", wakeCell.turbulenceCurl );
			record.value( entry.id, "froudeNumber", froude );
		}
	}

	void stepDecay( const Frame& frame, Recorder& record ) {
		if ( decays_.empty() || !decayCatalog_ )
			return;

		for ( DecayEntry& entry : decays_ ) {
			const DecayZoneDesc& d = entry.desc;
			const float liveMoisture =
				std::clamp( d.moisture01 + float( frame.hasWeather ? frame.weatherRainRateMmHr / 80. : 0. ), 0.f, 1.f );
			entry.env.wetness01 = liveMoisture;
			if ( d.ageRateYearsPerSec > 0.f && frame.dt > 0.f ) {
				entry.field->advanceAge( frame.dt * d.ageRateYearsPerSec * 365.25f * decay::kDecaySecondsPerDay,
										 entry.env, *decayCatalog_ );
			}

			decay::DecayQueryInput q{};
			q.posX = d.positionCm.x * 0.01f;
			q.posY = d.positionCm.y * 0.01f;
			q.posZ = d.positionCm.z * 0.01f;
			q.normalX = 0.f;
			q.normalY = 0.f;
			q.normalZ = 1.f;
			q.spatialScale = 1.f;

			const decay::DecayDeformationEval eval =
				entry.field->evaluatePointCpu( q, *decayCatalog_, -1.f, liveMoisture );
			const double decayDepthMm = std::abs( double( eval.displacementMm ) ) + double( eval.crackDepthMm ) +
										double( eval.exposedStratumDepthMm );
			const double stageProg =
				!entry.field->stamps().empty() ? double( entry.field->stamps().front().stageProgress01 ) : 0.;

			record.value( entry.id, "mechanismId", double( d.mechanismId ) );
			record.value( entry.id, "decayDepthMm", decayDepthMm );
			record.value( entry.id, "displacementMm", eval.displacementMm );
			record.value( entry.id, "crackDepthMm", eval.crackDepthMm );
			record.value( entry.id, "curlLiftMm", eval.curlLiftMm );
			record.value( entry.id, "exposedStratumDepthMm", eval.exposedStratumDepthMm );
			record.value( entry.id, "roughnessShift", eval.roughnessDelta );
			record.value( entry.id, "metallicShift", eval.metallicDelta );
			record.value( entry.id, "albedoBlend01", eval.albedoBlend01 );
			record.value( entry.id, "structuralKt", eval.structuralKtMultiplier );
			record.value( entry.id, "frictionMultiplier", eval.frictionMultiplier );
			record.value( entry.id, "stageProgress01", stageProg );
		}
	}

	weather::AtmosphericWeatherCoreConfig wCfg_{};
	hydro::HydrologicalWaterConfig hCfg_{};
	decay::DecayAndAgingDeformationConfig dCfg_{};
	std::unique_ptr<decay::DecayMechanismCatalog> decayCatalog_;
	std::vector<WeatherEntry> weathers_;
	std::vector<HydroEntry> hydros_;
	std::vector<DecayEntry> decays_;
};

} // namespace orra::stage
