#pragma once

// Weather, precipitation, snow compaction, atmospheric optics and lightning:
// live CPU evaluation of AtmosphericWeatherCore, PrecipitationSnowAndLensOptics and
// AtmosphericElectricityAndThunder.

#include "Bench.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericElectricityAndThunder.hpp"
#include "Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp"
#include "Engine/World/Weather/Frontier/PrecipitationSnowAndLensOptics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class WeatherLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "weather", "Weather and storm",
				 "the atmospheric weather, precipitation, snow compaction, rainbow optics and lightning "
				 "engines.",
				 "OrraMetal/Engine/World/Weather/Frontier/AtmosphericWeatherCore.hpp" };
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.number( "windSpeedMps", windSpeed_, 0., 50., "Synoptic wind speed at 10 m height." );
		knobs.number( "humidity", humidity_, .05, 1., "Relative humidity, from arid air to saturated fog." );
		knobs.number( "cloudCover", cloudCover_, 0., 1., "Sky cloud coverage fraction." );
		knobs.number( "precipRateMmHr", precipRate_, 0., 80.,
					  "Precipitation intensity in millimetres an hour (rain above freezing, snow below)." );
		knobs.number( "temperatureC", tempC_, -25., 40., "Ambient sea-level air temperature in Celsius." );
		knobs.number( "stormChargeC", stormCharge_, 5., 200.,
					  "Main cumulonimbus tripole charge magnitude in Coulombs." );
		knobs.number( "dropRadiusMm", dropRadiusMm_, .15, 2.5,
					  "Modal raindrop radius in millimetres for Airy rainbow supernumeraries." );
	}

	void changed() override {
		if ( !initialized_ ) {
			reset();
			return;
		}
		applyForcing();
		evaluateProfiles();
	}

	void results( Json& out ) const override {
		Json charts = Json::array()
						  .push( chart( "ABL wind speed with height", "Metres", "Metres a second",
										{ openWindCurve_, shelteredWindCurve_ } ) )
						  .push( chart( "Airy rainbow intensity", "Antisolar degrees", "Intensity",
										{ rainbowR_, rainbowG_, rainbowB_ } ) );
		if ( thunderCurve_.points.size() > 1 )
			charts.push( chart( "Thunder arrival at 350 m", "Seconds after strike", "Decibels SPL",
								{ thunderCurve_ } ) );

		const auto& centerSnow = precip_.snowCell( 16u, 16u );
		const auto& stampedSnow = precip_.snowCell( 18u, 16u );
		const double openSpd = speed3( openSample_ );
		const double sheltSpd = speed3( shelteredSample_ );
		const double shelterAtten = openSpd > 1.e-4 ? std::clamp( 1. - sheltSpd / openSpd, 0., 1. ) : 0.;

		out.set( "timeSec", rounded( simTimeSec_, 100. ) )
			.set( "openWindMps", rounded( openSpd, 100. ) )
			.set( "shelteredWindMps", rounded( sheltSpd, 100. ) )
			.set( "shelterAttenuation", rounded( shelterAtten, 1000. ) )
			.set( "fogExtinctionPerM", rounded( openSample_.fogExtinctionPerM, 1.e5 ) )
			.set( "visibilityM", rounded( openSample_.visibilityM, 10. ) )
			.set( "dewPointC", rounded( double( openSample_.dewPointK ) - 273.15, 100. ) )
			.set( "snowDepthCm", rounded( double( centerSnow.snowDepthM ) * 100., 100. ) )
			.set( "snowCompactedCm", rounded( double( stampedSnow.compactedDepthM ) * 100., 100. ) )
			.set( "snowDensityKgM3", rounded( stampedSnow.snowDensityKgM3, 10. ) )
			.set( "footingFriction", rounded( stampedSnow.footingFriction, 1000. ) )
			.set( "snowMassKg", rounded( precip_.totalSnowMassKg(), 10. ) )
			.set( "rainbowPeakIntensity", rounded( rainbowPeak_, 1000. ) )
			.set( "spireFieldKvPerM", rounded( spireFieldKvM_, 100. ) )
			.set( "breakdownKvPerM", rounded( elec_.currentBreakdownThresholdKvPerM(), 100. ) )
			.set( "coronaCount", uint64_t( elec_.coronaEvents().size() ) )
			.set( "activeBolts", uint64_t( elec_.activeBolts().size() ) )
			.set( "strikeCount", strikeCount_ )
			.set( "lastBoltCurrentKA", rounded( lastBolt_.peakCurrentKA, 10. ) )
			.set( "lastBoltLengthM", rounded( lastBolt_.channelLengthM, 10. ) )
			.set( "lastBoltSegments", lastBolt_.segmentCount )
			.set( "lastBoltBlastEnergyMJ", rounded( double( lastBolt_.blastEnergyJ ) * 1.e-6, 100. ) )
			.set( "lastBoltEmp100mVPerM", rounded( lastBolt_.empPeakVPerM, 10. ) )
			.set( "thunderPeakSplDb", rounded( thunderPeakSplDb_, 10. ) )
			.set( "thunderArrivalSec", rounded( thunderArrivalSec_, 100. ) )
			.set( "charts", std::move( charts ) )
			.set( "figure", sceneFigure() );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{
			owner + ".step", "Advances weather, precipitation, snow compaction and storm charge.",
			Access::Write,
			schema::object( { { "seconds",
								from( schema::number( .05, 120., "Simulation time to advance in seconds." ),
									  1. ),
								false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const double dtTotal = params.at( "seconds" ).number( 1. );
				stepSim( dtTotal );
				return remote::ok( state() );
			} } );
		methods.add( Method{
			owner + ".strike", "Triggers a Lichtenberg stepped-leader lightning bolt to the spire.",
			Access::Write,
			schema::object(
				{ { "kind",
					schema::choice( { "neg_cg", "pos_superbolt", "dry_lightning", "intracloud" },
									"Lightning discharge classification." ),
					false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				const std::string_view kindWord = params.at( "kind" ).string();
				triggerManualStrike( kindWord );
				return remote::ok( state() );
			} } );
		methods.add( Method{ owner + ".reset", "Resets weather grids, snowpack and storm state.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
	}

private:
	using WeatherDir = ::engine::world::weather::AtmosphericWeatherDirector;
	using WeatherCfg = ::engine::world::weather::AtmosphericWeatherCoreConfig;
	using WeatherSample = ::engine::world::weather::WeatherSample3D;
	using PrecipEngine = ::engine::world::weather::PrecipitationSnowAndLensEngine;
	using PrecipCfg = ::engine::world::weather::PrecipitationSnowAndLensConfig;
	using ElecEngine = ::engine::world::weather::AtmosphericElectricityEngine;
	using ElecCfg = ::engine::world::weather::AtmosphericElectricityConfig;

	[[nodiscard]] static double speed3( const WeatherSample& s ) noexcept {
		return std::sqrt( double( s.windXMps ) * s.windXMps + double( s.windYMps ) * s.windYMps +
						  double( s.windZMps ) * s.windZMps );
	}

	void reset() {
		namespace ww = ::engine::world::weather;

		WeatherCfg wcfg{};
		wcfg.shelterDimX = 64u;
		wcfg.shelterDimY = 64u;
		wcfg.grid3dDimX = 16u;
		wcfg.grid3dDimY = 16u;
		wcfg.grid3dDimZ = 8u;
		wcfg.worldOriginM = simd_float3{ -128.f, -128.f, 0.f };
		wcfg.worldSpanM = simd_float3{ 256.f, 256.f, 128.f };
		director_.initialize( wcfg );

		// Place a 12 m high solid roof/windbreak wall at x in [10, 26], y in [-24, 24] so open vs sheltered
		// wind profiles are measured on the same field.
		ww::ShelterCellGpu shelter = ww::makeOpenSkyShelterCell();
		shelter.topOccluderHeightM = 12.f;
		shelter.overhangCeilingHeightM = 10.f;
		shelter.windbreakHeightM = 12.f;
		shelter.porosityAndFlags = ww::packShelterPorosityAndFlags(
			0.15f, ww::kShelterHasRoof | ww::kShelterHasWindbreak );
		director_.paintShelterRectWorld( 10.f, 26.f, -24.f, 24.f, shelter );
		director_.rebuildShelterAux();

		PrecipCfg pcfg{};
		pcfg.maxPrecipParticles = 256u;
		pcfg.snowGridDimX = 32u;
		pcfg.snowGridDimY = 32u;
		pcfg.snowCellSizeM = 0.5f;
		pcfg.maxDeformStamps = 32u;
		pcfg.maxLensDroplets = 32u;
		pcfg.maxOpticsQueries = 128u;
		precip_.initialize( pcfg );
		precip_.fillSnowDepth( 0.18f, pcfg.freshSnowDensityKgM3, 0.f );

		ElecCfg ecfg{};
		ecfg.budgets.chargeGridDimX = 8u;
		ecfg.budgets.chargeGridDimY = 8u;
		ecfg.budgets.chargeGridDimZ = 8u;
		ecfg.budgets.maxConductors = 16u;
		ecfg.budgets.maxActiveBolts = 8u;
		ecfg.budgets.maxSegmentsPerBolt = 64u;
		ecfg.budgets.maxTotalSegments = 512u;
		ecfg.budgets.maxAcousticWaves = 512u;
		elec_.init( ecfg );
		elec_.setStormCenter( 60.f, 0.f );
		spireIdx_ = elec_.registerConductor( ww::makeLightningConductor(
			60.f, 0.f, 0.f, 32.f, 18.f, 8.f,
			ww::kConductorFlagActive | ww::kConductorFlagMetallic | ww::kConductorFlagGrounded ) );

		simTimeSec_ = 0.;
		strikeCount_ = 0u;
		lastBolt_ = ww::LightningBoltSummary{};
		lastBoltSegments_.clear();
		thunderCurve_ = Curve{ "Thunder SPL", {} };
		thunderPeakSplDb_ = 0.;
		thunderArrivalSec_ = 0.;
		initialized_ = true;

		applyForcing();
		auto stepU = makePrecipUniforms( 1.f / 60.f );
		precip_.seedPrecipitationParticles( 128u, 1337u, stepU );
		// Stamp an initial footprint on cell (18, 16) -> world x = +1.25 m, y = +0.25 m.
		precip_.clearDeformStamps();
		(void)precip_.enqueueDeformStamp(
			ww::makeSnowDeformStamp( 1.25f, 0.25f, 0.f, 0.65f, 0.12f, 0.f, 0.f, 0.55f, 0.f,
									 ww::kSnowStampFootprint ) );
		precip_.stepSnowApplyDeformStampsCpu( stepU );
		evaluateProfiles();
	}

	[[nodiscard]] ::engine::world::weather::PrecipStepUniforms makePrecipUniforms( float dtS ) const noexcept {
		namespace ww = ::engine::world::weather;
		auto u = ww::makeDefaultStepUniforms( precip_.config() );
		u.dtS = dtS;
		u.windX = float( windSpeed_ );
		u.windY = 0.f;
		u.windZ = 0.f;
		u.gustAmpMps = float( windSpeed_ * 0.2 );
		u.temperatureK = float( tempC_ + 273.15 );
		u.relativeHumidity01 = float( humidity_ );
		const bool freezing = tempC_ <= 0.5;
		u.rainRateMmHr = freezing ? 0.f : float( precipRate_ );
		u.snowRateMmHr = freezing ? float( precipRate_ ) : 0.f;
		u.freezingRainRateMmHr = ( tempC_ > -2. && tempC_ <= 0.5 ) ? float( precipRate_ * 0.25 ) : 0.f;
		u.simTimeSec = float( simTimeSec_ );
		return u;
	}

	void applyForcing() {
		namespace ww = ::engine::world::weather;
		const float tempK = float( tempC_ + 273.15 );
		const bool freezing = tempC_ <= 0.5;
		const float rain = freezing ? 0.f : float( precipRate_ );
		const float snow = freezing ? float( precipRate_ ) : 0.f;
		const ww::FogRegime regime =
			freezing && precipRate_ > 15.	 ? ww::kFogRegimeWhiteoutBlizzard
			: freezing && humidity_ > 0.85	 ? ww::kFogRegimeFreezingRimeFog
			: humidity_ > 0.90 && windSpeed_ < 4. ? ww::kFogRegimeRadiationValleyFog
			: humidity_ > 0.78				 ? ww::kFogRegimeAdvectionSeaFog
											 : ww::kFogRegimeClear;

		director_.setSynopticForcingImmediate( simd_float3{ float( windSpeed_ ), 0.f, 0.f }, tempK,
											   float( humidity_ ), ww::kWeatherStdAtmPa, rain, snow, 0.f,
											   float( cloudCover_ ), regime );
		elec_.setAtmosphere( tempK, ww::kAeStdAtmPa, float( humidity_ ), float( windSpeed_ ), 0.f, 0.f );
		elec_.setStormCharges( float( stormCharge_ ), -float( stormCharge_ ), float( stormCharge_ * 0.1 ) );
	}

	void stepSim( double seconds ) {
		namespace ww = ::engine::world::weather;
		const int steps = std::clamp( int( std::ceil( seconds / 0.25 ) ), 1, 480 );
		const float dt = float( seconds / double( steps ) );
		for ( int i = 0; i < steps; ++i ) {
			simTimeSec_ += double( dt );
			director_.stepFixed( dt );
			auto pstep = makePrecipUniforms( dt );
			precip_.stepAllCpu( pstep );
			elec_.step( dt );
			if ( !elec_.activeBolts().empty() ) {
				const auto& newest = elec_.activeBolts().back();
				if ( newest.boltId != lastBolt_.boltId )
					captureBoltAndThunder( newest );
			}
		}
		evaluateProfiles();
	}

	void triggerManualStrike( std::string_view kindWord ) {
		namespace ww = ::engine::world::weather;
		const ww::LightningBoltKind kind =
			kindWord == "pos_superbolt"	  ? ww::kBoltCloudToGroundPos
			: kindWord == "dry_lightning" ? ww::kBoltDryLightning
			: kindWord == "intracloud"	  ? ww::kBoltIntraCloud
										  : ww::kBoltCloudToGroundNeg;
		const float targetZ = kind == ww::kBoltIntraCloud ? 2400.f : 32.f;
		const uint32_t condIdx = kind == ww::kBoltIntraCloud ? ww::kAeInvalidConductorIndex : spireIdx_;
		const uint32_t boltId = elec_.triggerStrike( kind, 60.f, 0.f, 4200.f, 60.f, 0.f, targetZ, condIdx );
		for ( const auto& b : elec_.activeBolts() ) {
			if ( b.boltId == boltId ) {
				captureBoltAndThunder( b );
				break;
			}
		}
		evaluateProfiles();
	}

	void captureBoltAndThunder( const ::engine::world::weather::LightningBoltSummary& bolt ) {
		++strikeCount_;
		lastBolt_ = bolt;
		lastBoltSegments_.clear();
		for ( const auto& seg : elec_.activeSegments() )
			if ( seg.boltId == bolt.boltId )
				lastBoltSegments_.push_back( seg );

		// Evaluate thunder SPL at listener 350 m upwind from spire (x = -290 m, y = 0, z = 1.7 m).
		thunderCurve_ = Curve{ "Thunder SPL", {}, "first" };
		thunderPeakSplDb_ = 0.;
		thunderArrivalSec_ = 0.;
		for ( int i = 0; i <= 80; ++i ) {
			const float delay = 0.2f + float( i ) * 0.08f;
			const auto sample = elec_.sampleThunderAtListener( -290.f, 0.f, 1.7f, bolt.startTimeSec + delay );
			thunderCurve_.points.push_back( { double( delay ), double( sample.perceivedSplDb ) } );
			if ( double( sample.perceivedSplDb ) > thunderPeakSplDb_ ) {
				thunderPeakSplDb_ = double( sample.perceivedSplDb );
				thunderArrivalSec_ = double( delay );
			}
		}
	}

	void evaluateProfiles() {
		namespace ww = ::engine::world::weather;
		openSample_ = director_.sampleWeather3D( simd_float3{ -40.f, 0.f, 2.f } );
		shelteredSample_ = director_.sampleWeather3D( simd_float3{ 30.f, 0.f, 2.f } );

		openWindCurve_ = Curve{ "Open sky", {}, "first" };
		shelteredWindCurve_ = Curve{ "Lee of shelter", {}, "second" };
		for ( int i = 0; i <= 24; ++i ) {
			const float z = 0.5f + float( i ) * 2.5f;
			const auto openS = director_.sampleWeather3D( simd_float3{ -40.f, 0.f, z } );
			const auto leeS = director_.sampleWeather3D( simd_float3{ 30.f, 0.f, z } );
			openWindCurve_.points.push_back( { double( z ), speed3( openS ) } );
			shelteredWindCurve_.points.push_back( { double( z ), speed3( leeS ) } );
		}

		// Evaluate Airy rainbow spectral curve from 36 to 56 deg around the antisolar point.
		auto opticsU = ww::makeDefaultOpticsUniforms( precip_.config() );
		opticsU.sunDirX = 0.f;
		opticsU.sunDirY = 0.8660254f;
		opticsU.sunDirZ = 0.5f;
		opticsU.solarElevationRad = 0.5235988f;
		opticsU.dropModalRadiusMm = float( dropRadiusMm_ );
		opticsU.rainDensity01 = float( std::clamp( precipRate_ / 15., 0.15, 1.5 ) );
		opticsU.iceCrystalDensity01 = tempC_ <= 0. ? 0.65f : 0.1f;
		opticsU.ambientTempK = float( tempC_ + 273.15 );

		std::vector<ww::AtmosphericOpticsQueryGpu> queries;
		queries.reserve( 81 );
		// Antisolar vector = (0, -0.8660254, -0.5); perpendicular = (1, 0, 0).
		for ( int i = 0; i <= 80; ++i ) {
			const double deg = 36. + double( i ) * 0.25;
			const double rad = deg * M_PI / 180.;
			const float c = float( std::cos( rad ) );
			const float s = float( std::sin( rad ) );
			ww::AtmosphericOpticsQueryGpu q{};
			q.viewDirX = s;
			q.viewDirY = -0.8660254f * c;
			q.viewDirZ = -0.5f * c;
			q.skyTransmittance01 = float( std::clamp( 1. - 0.5 * cloudCover_, 0.25, 1. ) );
			queries.push_back( q );
		}
		precip_.setOpticsQueries( queries );
		precip_.evalAtmosphericOpticsBatchCpu( opticsU );

		rainbowR_ = Curve{ "Red", {}, "red" };
		rainbowG_ = Curve{ "Green", {}, "green" };
		rainbowB_ = Curve{ "Blue", {}, "blue" };
		rainbowPeak_ = 0.;
		const auto outs = precip_.opticsOutputs();
		for ( size_t i = 0; i < outs.size(); ++i ) {
			const double deg = 36. + double( i ) * 0.25;
			rainbowR_.points.push_back( { deg, double( outs[i].rainbowR ) } );
			rainbowG_.points.push_back( { deg, double( outs[i].rainbowG ) } );
			rainbowB_.points.push_back( { deg, double( outs[i].rainbowB ) } );
			rainbowPeak_ = std::max( { rainbowPeak_, double( outs[i].rainbowR ), double( outs[i].rainbowG ),
									   double( outs[i].rainbowB ) } );
		}

		spireFieldKvM_ = double( elec_.evalConductorTipField( spireIdx_ ) );
	}

	[[nodiscard]] Json sceneFigure() const {
		Figure fig( "m" );
		fig.box( "ground", { -60., -4. }, { 100., 0. } );
		fig.box( "solid", { 10., 0. }, { 26., 12. }, "Shelter" );
		fig.line( "fourth", { { 60., 0. }, { 60., 32. } }, "Spire" );
		fig.dot( "first", { -40., 2. }, "Open probe" ).dot( "second", { 30., 2. }, "Sheltered probe" );
		// Draw lower portion of last lightning channel (scaled down vertically into view if high).
		for ( const auto& seg : lastBoltSegments_ ) {
			if ( seg.startZ <= 240.f || seg.endZ <= 240.f ) {
				fig.line( seg.branchGeneration == 0u ? "third" : "quiet",
						  { { double( seg.startX ), double( std::min( seg.startZ, 120.f ) ) },
							{ double( seg.endX ), double( std::min( seg.endZ, 120.f ) ) } } );
			}
		}
		return std::move( fig ).json();
	}

	double windSpeed_ = 12., humidity_ = .82, cloudCover_ = .75, precipRate_ = 14., tempC_ = 4.,
		   stormCharge_ = 55., dropRadiusMm_ = .65;
	bool initialized_ = false;
	double simTimeSec_ = 0.;
	uint32_t spireIdx_ = 0u;
	uint64_t strikeCount_ = 0u;

	WeatherDir director_;
	PrecipEngine precip_;
	ElecEngine elec_;

	WeatherSample openSample_{};
	WeatherSample shelteredSample_{};
	Curve openWindCurve_{ "Open sky", {} };
	Curve shelteredWindCurve_{ "Lee of shelter", {} };
	Curve rainbowR_{ "Red", {}, "red" };
	Curve rainbowG_{ "Green", {}, "green" };
	Curve rainbowB_{ "Blue", {}, "blue" };
	Curve thunderCurve_{ "Thunder SPL", {} };
	double rainbowPeak_ = 0., spireFieldKvM_ = 0., thunderPeakSplDb_ = 0., thunderArrivalSec_ = 0.;
	::engine::world::weather::LightningBoltSummary lastBolt_{};
	std::vector<::engine::world::weather::LightningSegmentGpu> lastBoltSegments_;
};

} // namespace orra::bench
