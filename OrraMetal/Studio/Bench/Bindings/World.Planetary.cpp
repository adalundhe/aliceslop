// World: a planet with its air, its seasons and its weather, what lives on it, and a camera that goes far.

#include "Studio/Bench/Bind.hpp"
#include "Engine/World/Planetary/PlanetaryAndLivingEcology.hpp"

#include <cmath>
#include <memory>
#include <vector>

using namespace engine::world::planetary;

namespace {

using Planetary = PlanetaryAndLivingEcologyConfig;

// --- Weather -----------------------------------------------------------------------------------------

// The engine test's ridge, from north to south across the middle of the domain, under the config's wind, and a
// front that stands where it is put.
struct Synoptic {
	float ridgeHeightM = 3000.f, ridgeHalfWidthCells = 3.f;
	WeatherFrontKind frontKind = kFrontCold;
	float frontAnchorXM = -120000.f, frontHalfWidthM = 28000.f;
	float frontTempContrastK = 8.f, frontPressureTroughPa = 400.f, frontConvergenceVelMps = 8.f;
	uint32_t cellX = 12, cellY = 16;
};

// One cell, the row it is in from west to east, and the engine's own account of the whole grid.
struct Sky {
	WeatherCellState cell{};
	WeatherPointSample atSurface{};
	std::vector<float> elevationWestToEastM, precipRateWestToEastMmHr, snowDepthWestToEastM, humidityWestToEastKgKg;
	PlanetaryTelemetry telemetry{};
};

// How many of the engine's fixed steps one step of the performance came to.
struct Ticked {
	uint32_t fixedStepsTaken = 0;
};

// --- Ecology -----------------------------------------------------------------------------------------

// The engine test's valley, which drains to the south, under weather that is held, and a fire where it is set.
struct Disturbance {
	float wildfireSeverity01 = 0.f, wildfireRadiusCells = 4.f;
	float precipRateMmHr = .3f, temperatureK = 288.15f;
	uint32_t cellX = 16, cellY = 16;
};

// An EcologyCellState, with its stage and its biome by name.
struct Habitat {
	SuccessionStage successionStage{};
	BiomeType biomeType{};
	float soilMoisture01 = 0.f, surfaceWaterDepthM = 0.f, riverDischargeM3S = 0.f, ashNutrients01 = 0.f;
	float vegetationBiomass01 = 0.f, canopyCover01 = 0.f, successionAgeYears = 0.f, detritusMass = 0.f;
	float preyDensity = 0.f, predatorDensity = 0.f, scavengerDensity = 0.f, pollinatorDensity = 0.f;
};

[[nodiscard]] Habitat habitatOf( const EcologyCellState& cell ) {
	Habitat out;
	out.successionStage = SuccessionStage( cell.successionStage );
	out.biomeType = BiomeType( cell.biomeType );
	out.soilMoisture01 = cell.soilMoisture01;
	out.surfaceWaterDepthM = cell.surfaceWaterDepthM;
	out.riverDischargeM3S = cell.riverDischargeM3S;
	out.ashNutrients01 = cell.ashNutrients01;
	out.vegetationBiomass01 = cell.vegetationBiomass01;
	out.canopyCover01 = cell.canopyCover01;
	out.successionAgeYears = cell.successionAgeYears;
	out.detritusMass = cell.detritusMass;
	out.preyDensity = cell.preyDensity;
	out.predatorDensity = cell.predatorDensity;
	out.scavengerDensity = cell.scavengerDensity;
	out.pollinatorDensity = cell.pollinatorDensity;
	return out;
}

struct Living {
	Habitat cell;
	double meanSoilMoisture01 = 0., maxRiverDischargeM3S = 0., meanVegetationBiomass01 = 0., meanCanopyCover01 = 0.;
	double totalPrey = 0., totalPredator = 0., totalScavenger = 0., totalPollinator = 0.;
	uint32_t nonFiniteCount = 0;
};

// --- The planet --------------------------------------------------------------------------------------

struct Height {
	double altitudeM = 11000., latitudeDeg = 45.;
};
// An AtmosphereSample with its layer by name, and the gravity there.
struct Air {
	AtmosphereLayer layer{};
	double temperatureK = 0., pressurePa = 0., densityKgM3 = 0., speedOfSoundMps = 0., scaleHeightM = 0.;
	double gravityMps2 = 0., horizonDistanceM = 0., escapeVelocityMps = 0.;
};

struct Season {
	double dayOfYear = 172., solarTimeHours = 12., latitudeDeg = 45.;
};

// The engine test's capsule at its entry interface.
struct Entry {
	double entryAltitudeM = 110000., speedMps = 7600., flightPathAngleDeg = -2.5;
	double massKg = 4500., ballisticCoeffKgM2 = 450., noseRadiusM = 1.2;
};
struct Capsule {
	SphericalPlanetModel planet;
	OrbitalState state{};
};
struct Descent {
	ReentryHeatingSample heating{};
	double accumulatedHeatJPerM2 = 0.;
};

// --- Far from where the world began --------------------------------------------------------------------

// Where the camera is, in metres from where the world began, and something beside it.
struct Camera {
	double eastM = 0., northM = 0., upM = 0.;
	simd_float3 landmarkOffsetM{ .25035f, -.00042f, 1.37518f };
};
struct Rebased {
	bool rebased = false;
	Double3 shiftDeltaM{};
};
struct Origin {
	simd_float3 cameraFromOriginM{}, landmarkFromCameraM{};
	int64_t originSectorX = 0, originSectorY = 0, originSectorZ = 0;
	uint64_t shiftSequence = 0;
};

constexpr double year = kDaysPerJulianYear * kSecondsPerDay, tenDays = 10. * kSecondsPerDay;

const orra::bench::Bound planetary{ []( orra::bench::Bindings& bind ) {
	const char* header = "OrraMetal/Engine/World/Planetary/PlanetaryAndLivingEcology.hpp";

	bind.at( header, "Orographic rain shadow, snowline and a passing front" )
		.config<Planetary>()
		.input<Synoptic>()
		.limit( "ridgeHeightM", 0., 8000. )
		.limit( "ridgeHalfWidthCells", .5, 16. )
		.limit( "frontAnchorXM", -200000., 200000. )
		.limit( "frontHalfWidthM", 1000., 200000. )
		.limit( "frontTempContrastK", 0., 30. )
		.limit( "frontPressureTroughPa", 0., 5000. )
		.limit( "frontConvergenceVelMps", 0., 40. )
		.limit( "cellX", 0, 255 )
		.limit( "cellY", 0, 255 )
		.make( []( const Planetary& config, const Synoptic& in ) {
			auto made = std::make_unique<PlanetaryAndLivingEcologySystem>( config );
			const uint32_t wide = made->gridWidth(), high = made->gridHeight();
			std::vector<float> heights( size_t( wide ) * high );
			for ( uint32_t y = 0; y < high; ++y )
				for ( uint32_t x = 0; x < wide; ++x ) {
					const float away = ( float( x ) - .5f * float( wide ) ) / in.ridgeHalfWidthCells;
					heights[size_t( y ) * wide + x] = in.ridgeHeightM * std::exp( -away * away );
				}
			made->setElevationField( heights );
			return made;
		} )
		.step( []( PlanetaryAndLivingEcologySystem& system, const Synoptic& in, float dt ) {
			// The front is the one that is asked for now, and stands still: where it is comes from outside.
			system.clearWeatherFronts();
			WeatherFrontFeature front;
			front.anchorXM = in.frontAnchorXM;
			front.anchorYM = 0.f;
			front.normalEast = 1.f;
			front.normalNorth = 0.f;
			front.halfWidthM = in.frontHalfWidthM;
			front.tempContrastK = in.frontTempContrastK;
			front.pressureTroughPa = in.frontPressureTroughPa;
			front.convergenceVelMps = in.frontConvergenceVelMps;
			front.propagationSpeedMps = 0.f;
			front.kind = in.frontKind;
			if ( in.frontTempContrastK > 0.f || in.frontPressureTroughPa > 0.f || in.frontConvergenceVelMps > 0.f )
				system.addWeatherFront( front );
			return Ticked{ system.step( double( dt ) ) };
		} )
		.answer( []( const PlanetaryAndLivingEcologySystem& system, const Synoptic& in ) {
			Sky out;
			const uint32_t wide = system.gridWidth(), high = system.gridHeight();
			if ( !wide || !high )
				return out;
			const uint32_t x = std::min( in.cellX, wide - 1 ), y = std::min( in.cellY, high - 1 );
			out.cell = system.weatherCell( x, y );
			const float half = .5f * system.config().weather.domainSizeM;
			out.atSurface = system.sampleWeatherAtLocalMeters( { ( float( x ) + .5f ) * system.cellSizeM() - half,
																 ( float( y ) + .5f ) * system.cellSizeM() - half,
																 out.cell.elevationM } );
			for ( uint32_t column = 0; column < wide; ++column ) {
				const WeatherCellState& each = system.weatherCell( column, y );
				out.elevationWestToEastM.push_back( each.elevationM );
				out.precipRateWestToEastMmHr.push_back( each.precipRateMmHr );
				out.snowDepthWestToEastM.push_back( each.snowDepthM );
				out.humidityWestToEastKgKg.push_back( each.specificHumidityKgKg );
			}
			out.telemetry = system.computeTelemetry();
			return out;
		} )
		.line( "elevationWestToEastM", "share01", 0., 1. )
		.line( "precipRateWestToEastMmHr", "share01", 0., 1. )
		.line( "snowDepthWestToEastM", "share01", 0., 1. )
		.line( "humidityWestToEastKgKg", "share01", 0., 1. )
		// Six hours at the engine's own step of a minute, and the front goes from west to east through them.
		.over( "frontAnchorXM", { { 0., -120000. }, { 21600., 120000. } } )
		.during( 21600., 1. / 60. );

	bind.at( header, "Wildfire, succession stages and a bounded food web", "Ecology" )
		.config<Planetary>()
		.input<Disturbance>()
		.limit( "wildfireRadiusCells", .5, 32. )
		.limit( "precipRateMmHr", 0., 50. )
		.limit( "temperatureK", 230., 320. )
		.limit( "cellX", 0, 255 )
		.limit( "cellY", 0, 255 )
		.make( []( const Planetary& config ) {
			auto made = std::make_unique<PlanetaryAndLivingEcologySystem>( config );
			const uint32_t wide = made->gridWidth(), high = made->gridHeight();
			std::vector<float> heights( size_t( wide ) * high );
			for ( uint32_t y = 0; y < high; ++y )
				for ( uint32_t x = 0; x < wide; ++x )
					heights[size_t( y ) * wide + x] = std::fabs( float( x ) - .5f * float( wide ) ) * 45.f + float( y ) * 12.f;
			made->setElevationField( heights );
			return made;
		} )
		.step( []( PlanetaryAndLivingEcologySystem& system, const Disturbance& in, float dt ) {
			for ( uint32_t y = 0; y < system.gridHeight(); ++y )
				for ( uint32_t x = 0; x < system.gridWidth(); ++x ) {
					WeatherCellState weather = system.weatherCell( x, y );
					weather.temperatureK = in.temperatureK;
					weather.precipRateMmHr = in.precipRateMmHr;
					weather.snowRateMmHr = 0.f;
					system.setCellWeather( x, y, weather );
				}
			if ( in.wildfireSeverity01 > 0.f )
				system.igniteWildfire( in.cellX, in.cellY, in.wildfireRadiusCells, in.wildfireSeverity01 );
			system.stepEcologyFixed( double( dt ) / kSecondsPerDay );
		} )
		.answer( []( const PlanetaryAndLivingEcologySystem& system, const Disturbance& in ) {
			Living out;
			if ( !system.gridWidth() || !system.gridHeight() )
				return out;
			out.cell = habitatOf( system.ecologyCell( std::min( in.cellX, system.gridWidth() - 1 ),
													   std::min( in.cellY, system.gridHeight() - 1 ) ) );
			const PlanetaryTelemetry all = system.computeTelemetry();
			out.meanSoilMoisture01 = all.meanSoilMoisture01;
			out.maxRiverDischargeM3S = all.maxRiverDischargeM3S;
			out.meanVegetationBiomass01 = all.meanVegetationBiomass01;
			out.meanCanopyCover01 = all.meanCanopyCover01;
			out.totalPrey = all.totalPrey;
			out.totalPredator = all.totalPredator;
			out.totalScavenger = all.totalScavenger;
			out.totalPollinator = all.totalPollinator;
			out.nonFiniteCount = all.nonFiniteCount;
			return out;
		} )
		// Thirty-five years in steps of ten days, as the engine's test takes them, with a fire in the second year.
		.over( "wildfireSeverity01", { { 0., 0. }, { 2. * year, 0. }, { 2. * year, 1. }, { 2. * year + 3. * tenDays, 1. },
									   { 2. * year + 3. * tenDays, 0. } } )
		.during( 35. * year, 1. / tenDays );

	bind.at( header, "Standard atmosphere, gravity and horizon by altitude", "Atmosphere" )
		.config<Planetary>()
		.input<Height>()
		.limit( "altitudeM", -12000., 1000000. )
		.limit( "latitudeDeg", -90., 90. )
		.answer( []( const Height& in, const Planetary& config ) {
			const SphericalPlanetModel planet( config.planet );
			const AtmosphereSample air = planet.sampleAtmosphere( in.altitudeM );
			const PlanetaryGravitySample gravity =
				planet.sampleGravity( planet.geodeticToEcef( { in.latitudeDeg * kPlanetaryDegToRad, 0., in.altitudeM } ) );
			Air out;
			out.layer = AtmosphereLayer( air.layer );
			out.temperatureK = air.temperatureK;
			out.pressurePa = air.pressurePa;
			out.densityKgM3 = air.densityKgM3;
			out.speedOfSoundMps = air.speedOfSoundMps;
			out.scaleHeightM = air.scaleHeightM;
			out.gravityMps2 = gravity.magnitudeMps2;
			out.horizonDistanceM = gravity.horizonDistanceM;
			out.escapeVelocityMps = gravity.escapeVelocityMps;
			return out;
		} )
		.sweep( "altitudeM", 0., 120000. );

	bind.at( header, "Solar declination, daylight and insolation by season", "Seasons" )
		.config<Planetary>()
		.input<Season>()
		.limit( "dayOfYear", 0., 366. )
		.limit( "solarTimeHours", 0., 24. )
		.limit( "latitudeDeg", -90., 90. )
		.answer( []( const Season& in, const Planetary& config ) {
			return SphericalPlanetModel( config.planet )
				.evaluateSolarEphemeris( in.dayOfYear, in.solarTimeHours, in.latitudeDeg * kPlanetaryDegToRad, 0. );
		} )
		.sweep( "dayOfYear", 0., 365. );

	bind.at( header, "Atmospheric entry drag, Mach and stagnation heating", "Re-entry" )
		.config<Planetary>()
		.input<Entry>()
		.limit( "entryAltitudeM", 20000., 400000. )
		.limit( "speedMps", 100., 12000. )
		.limit( "flightPathAngleDeg", -90., 10. )
		.limit( "massKg", 1., 1.e6 )
		.limit( "ballisticCoeffKgM2", 1., 10000. )
		.limit( "noseRadiusM", .01, 20. )
		.make( []( const Planetary& config, const Entry& in ) {
			Capsule made{ SphericalPlanetModel( config.planet ), {} };
			const double angle = in.flightPathAngleDeg * kPlanetaryDegToRad;
			made.state.positionEcefM = { made.planet.meanRadiusM() + in.entryAltitudeM, 0., 0. };
			made.state.velocityEcefMps = { in.speedMps * std::sin( angle ), in.speedMps * std::cos( angle ), 0. };
			return made;
		} )
		.step( []( Capsule& capsule, const Entry& in, float dt ) {
			capsule.state.massKg = in.massKg;
			capsule.state.ballisticCoeffKgM2 = in.ballisticCoeffKgM2;
			capsule.state.noseRadiusM = in.noseRadiusM;
			capsule.planet.propagateOrbit( capsule.state, double( dt ), true );
		} )
		.answer( []( const Capsule& capsule ) {
			Descent out;
			out.heating = capsule.planet.computeReentryHeating( capsule.state );
			out.accumulatedHeatJPerM2 = capsule.state.accumulatedHeatJPerM2;
			return out;
		} )
		// The engine test's entry, and a drogue that opens once it is slower than sound.
		.over( "ballisticCoeffKgM2", { { 0., 450. }, { 290., 450. }, { 290., 60. } } )
		.during( 400., 1. );

	bind.at( header, "Floating origin rebasing along a camera path", "Floating origin" )
		.config<Planetary>()
		.input<Camera>()
		.limit( "eastM", -1.e12, 1.e12 )
		.limit( "northM", -1.e12, 1.e12 )
		.limit( "upM", -1.e12, 1.e12 )
		.limit( "landmarkOffsetM", -1000., 1000. )
		.make( []( const Planetary& config ) { return FloatingOriginFrame( config.largeWorld ); } )
		.step( []( FloatingOriginFrame& frame, const Camera& in ) {
			OriginShiftEvent shift{};
			Rebased out;
			out.rebased = frame.updateCamera( frame.makeCoordFromAbsoluteMeters( { in.eastM, in.northM, in.upM } ), &shift );
			out.shiftDeltaM = shift.shiftDeltaM;
			return out;
		} )
		.answer( []( const FloatingOriginFrame& frame, const Camera& in ) {
			Origin out;
			out.cameraFromOriginM = frame.toOriginRelativeFloat3( frame.cameraWorld() );
			out.landmarkFromCameraM = frame.toCameraRelativeFloat3( frame.offsetCoord(
				frame.cameraWorld(), { double( in.landmarkOffsetM.x ), double( in.landmarkOffsetM.y ), double( in.landmarkOffsetM.z ) } ) );
			out.originSectorX = frame.origin().sector.x;
			out.originSectorY = frame.origin().sector.y;
			out.originSectorZ = frame.origin().sector.z;
			out.shiftSequence = frame.shiftSequence();
			return out;
		} )
		// A minute at 250 m/s, from ten thousand kilometres out.
		.over( "eastM", { { 0., 10000000. }, { 60., 10015000. } } )
		.during( 60., 30. );
} };

} // namespace
