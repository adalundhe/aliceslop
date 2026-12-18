#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace orra;

namespace {
using weather::Climate;
using weather::Sky;
void day() {
	constexpr int duration = Sky::daySeconds * SimulationHz;
	Climate last = Sky::at( duration - 1 ).outside( {} );
	float maxDirection = 0, maxPhase = 0;
	for ( int tick = 0; tick <= duration; ++tick ) {
		auto sky = Sky::at( tick );
		auto c = sky.outside( {} );
		assert( std::abs( simd_length( c.lightDirection ) - 1 ) < .00001f && c.lightDirection.z > 0 );
		assert( std::abs( c.precipitation() - sky.precipitation ) < .000001f );
		assert( simd_equal( c.windMps, sky.airMps ) );
		for ( float v : { c.rain, c.sleet, c.snow, c.fog, c.daylight, c.wetness, c.snowCover, c.liquid() } )
			assert( v >= 0 && v <= 1.f );
		const V3 changes{ c.rain - last.rain, c.sleet - last.sleet, c.snow - last.snow };
		maxPhase = std::max( maxPhase, simd_length( changes ) );
		maxDirection = std::max( maxDirection, simd_distance( c.lightDirection, last.lightDirection ) );
		assert( std::abs( c.daylight - last.daylight ) < .0001f );
		assert( std::abs( c.snowCover - last.snowCover ) < .001f );
		last = c;
	}
	assert( maxDirection < .0001f && maxPhase < .01f );
	auto first = Sky::at( 0 ).outside( {} );
	assert( !first.precipitation() && !first.daylight && !first.fog && !first.wetness );
	assert( simd_equal( first.lightDirection, last.lightDirection ) );
	const auto longRun = Sky::at( 12345678ull * duration + 174 * SimulationHz ).outside( {} );
	assert( longRun.snow == 1 && longRun.fog > .95f && longRun.airC < 0 );
	auto noon = Sky::at( 2340 * SimulationHz ).outside( {} );
	assert( noon.daylight == 1 && !noon.snow && noon.airC > 0 );
	std::printf( "%d ticks, max light delta %.8f, phase delta %.6f\n", duration, maxDirection, maxPhase );
}

void fronts( City& city ) {
	auto sample = [&]( int s ) {
		city.sky = Sky::at( s * SimulationHz );
		const Climate c = city.climate( {} );
		const auto skin = city.exposure( {} );
		assert( skin.valid() && skin.rain == c.liquid() && skin.airC == c.airC );
		std::printf( "%4d s day %.2f fog %.2f rain %.2f sleet %.2f snow %.2f cover %.2f wet %.2f air %.2f C\n",
					 s, c.daylight, c.fog, c.rain, c.sleet, c.snow, c.snowCover, c.wetness, c.airC );
		return c;
	};
	assert( sample( 100 ).rain == 1 );
	assert( sample( 144 ).sleet > .6f );
	const auto snow = sample( 174 );
	assert( snow.snow == 1 && snow.snowCover > .5f );
	auto melt = sample( 215 );
	assert( !melt.precipitation() && melt.wetness > 0 && melt.snowCover > 0 );
	assert( sample( 270 ).rain == 1 );
	assert( sample( 2180 ).daylight == 1 );
	city.sky = Sky::at( 89 * SimulationHz );
	assert( city.climate( { 900000, -740000, 0 }, false ).rain == 1 );
	assert( city.climate( { -900000, 740000, 0 }, false ).rain == 0 );
	auto west = city.climate( { -1, 10, 0 }, false );
	auto east = city.climate( { 1, 10, 0 }, false );
	assert( std::abs( west.rain - east.rain ) < .00001f );
	for ( float f : { NAN, INFINITY, 2.f * City::width } ) {
		try {
			city.climate( { f, 0, 0 } );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
}

void atmosphere( City& city ) {
	using namespace weather;
	constexpr uint64_t strike = 104 * SimulationHz + SimulationHz / 2;
	city.sky = Sky::at( strike + 3 );
	const V3 base{ 65000, 15000, 0 }, below{ 1600, 720, -512 };
	const auto flash = city.climate( {} );
	assert( flash.lightning > .85f && flash.storm > .95f && flash.strikeId &&
			simd_equal( flash.strikeCm, base ) );
	const auto distant = city.climate( { -950000, 500000, 0 }, false );
	assert( distant.strikeId == flash.strikeId && simd_equal( distant.strikeCm, base ) );
	assert( !distant.storm && distant.lightning < flash.lightning * .1f );
	const auto sewer = city.climate( below );
	assert( sewer.sheltered && !sewer.lightning && !sewer.precipitation() && sewer.relativeHumidity >= .86f );
	assert( city.climate( below, false ).lightning > 0 && simd_length_squared( sewer.windMps ) == 0 );
	assert( simd_length( flash.windMps ) > 6.f );
	assert( !Sky::at( strike - 1 ).outside( {} ).strikeId );
	assert( !Sky::at( strike + 20 ).outside( {} ).lightning );
	assert( !Sky::at( strike + 24 * SimulationHz ).outside( {} ).strikeId );
	const auto second = Sky::at( strike + 30 * SimulationHz + 33 ).outside( {} );
	assert( second.strikeId && second.strikeId != flash.strikeId && !simd_equal( second.strikeCm, base ) );
	const V3 near = base - V3{ 34300, 0, 0 }, far = base + V3{ 0, 102900, 0 };
	assert( !city.thunder( near ).id );
	city.sky = Sky::at( strike + SimulationHz );
	const auto arrival = city.thunder( near );
	assert( arrival.id == flash.strikeId && arrival.ageSeconds == 0 && arrival.distanceM == 343.f &&
			arrival.direction.x > .999f );
	assert( !city.thunder( far ).id );
	city.sky = Sky::at( strike + 3 * SimulationHz );
	const auto late = city.thunder( far );
	assert( late.id == flash.strikeId && late.ageSeconds == 0 && late.direction.y < -.999f &&
			city.thunder( near ).ageSeconds == 2 );
	assert( simd_equal( city.climate( {}, false ).strikeCm, base ) );
	assert( city.thunder( below ).id && !city.thunder( { 900000, 0, 0 } ).id );
	city.sky = Sky::at( strike + 7 * SimulationHz );
	assert( !city.thunder( near ).id && city.thunder( far ).id );
	try {
		city.thunder( { 0, NAN, 0 } );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	const auto normal = Sky::at( 0 ).outside( {} );
	assert( normal.airC == 18 && normal.relativeHumidity == showerAir.dryRelativeHumidity );
	const auto hot = Sky::at( 2180 * SimulationHz ).outside( { 10545, 2470, 0 } );
	assert( hot.airC > 27 && hot.relativeHumidity < .4f && !simd_length_squared( hot.windMps ) );
	const auto frozen = Sky::at( 174 * SimulationHz ).outside( {} );
	assert( frozen.airC < 0 && frozen.relativeHumidity > .99f && frozen.snow == 1.f );
	city.sky = Sky::at( 100 * SimulationHz );
	const V3 porch{ 1500, 2500, 0 };
	const auto cover = city.exposure( porch );
	assert( cover.sheltered && cover.rain == 0 &&
			cover.relativeHumidity == city.climate( porch, false ).relativeHumidity );
	assert( cover.relativeHumidity == showerAir.wetRelativeHumidity );
	Exposure air;
	Coating dry, humid, warm, chilled;
	for ( auto* film : { &dry, &humid, &warm, &chilled } )
		film->water = film->bootWater = 1;
	dry.advance( air, 1, 0 );
	air.relativeHumidity = .98f;
	humid.advance( air, 1, 0 );
	assert( humid.water > dry.water && humid.bootWater > dry.bootWater );
	air.relativeHumidity = showerAir.dryRelativeHumidity;
	air.airC = hot.airC;
	warm.advance( air, 1, 0 );
	air.airC = frozen.airC;
	chilled.advance( air, 1, 0 );
	assert( warm.water < dry.water && dry.water < chilled.water );
	Coating saturated, saturatedWind;
	saturated.water = saturated.bootWater = 1;
	saturatedWind = saturated;
	air.relativeHumidity = 1;
	saturated.advance( air, 1, 0 );
	air.airC = hot.airC;
	air.windMps = { 10, 5, 0 };
	saturatedWind.advance( air, 1, 0 );
	assert( saturated.water == saturatedWind.water && saturated.bootWater == saturatedWind.bootWater );
	assert( saturated.water < 1 && saturated.water > humid.water );
	Coating other = dry;
	other.local.relativeHumidity = .9f;
	assert( other.digest() != dry.digest() && !( other.local == dry.local ) );
	for ( float rh : { -.1f, 1.1f, float( NAN ), float( INFINITY ) } ) {
		air.relativeHumidity = rh;
		assert( !air.valid() );
		try {
			dry.advance( air, .1f, 0 );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
	for ( float phase : { -2.f, 0.f, 60.f, 61.f } ) {
		const auto g = graph::Gust::evaluate( { 1.f, phase, 13.f } );
		assert( !g.downwindMps && !g.crosswindMps );
	}
	printf( "Mast flash %.3f, wind %.2f m/s. Fair %.2f C RH %.2f%%, snow %.2f C RH %.2f%%, thunder at 343 / "
			"1029 m\n",
			flash.lightning, simd_length( flash.windMps ), hot.airC, hot.relativeHumidity * 100, frozen.airC,
			frozen.relativeHumidity * 100 );
}
void forecast() {
	using namespace weather;
	Registry world;
	City city;
	city.startWeather( 104 );
	assert( !city.weatherFor( .525, &world ) );
	Entity cloud{};
	world.each<Outflow>( [&]( Entity e, const Outflow& flow ) {
		assert( !cloud && flow.track.base == &estuary );
		cloud = e;
	} );
	assert( cloud );
	auto message = cloud.send( Forecast{} );
	assert( !message.run( Context<Forecast::Services>{ world, { NAN } } ) );
	assert( city.weatherFor( 35, &world ) );
	const auto c = city.climate( {}, false );
	assert( c.lightning > .85f );
	auto other = world;
	auto forecast = city;
	assert( city.weatherFor( 80, &world ) );
	assert( forecast.weatherFor( .25, &other ) );
	assert( simd_equal( city.sky.airMps, forecast.sky.airMps ) );
	assert( city.weatherFor( .25, &world ) );
	assert( !world.alive( cloud ) && other.alive( cloud ) &&
			!message.run( Context<Forecast::Services>{ world, { 104.525f } } ) );
	city.startWeather( 0, true );
	city.weatherFor( 1, &world );
	city.weatherFor( 1, &world );
	assert( city.sky.precipitation == 1 && !city.sky.cell.strikeId &&
			city.sky.outside( {} ).relativeHumidity == showerAir.wetRelativeHumidity );
	unsigned flashes = 0;
	uint32_t lastId = 0;
	float wind = 0, jump = 0, dry = 1, humid = 0;
	for ( int n = 0; n < 4; ++n ) {
		const V3 p = n == 0	  ? V3{}
					 : n == 1 ? V3{ 900000, -740000, 0 }
					 : n == 2 ? V3{ -900000, 740000, 0 }
							  : V3{ -540000, -482000, 0 };
		auto last = Sky::at( 0 ).outside( p );
		for ( int i = 1; i <= Sky::daySeconds * SimulationHz; ++i ) {
			const auto next = Sky::at( i ).outside( p );
			assert( next.relativeHumidity >= 0 && next.relativeHumidity <= 1 && next.storm >= 0 &&
					next.storm <= 1 && next.lightning >= 0 && next.lightning <= 1 );
			assert( std::abs( next.relativeHumidity - last.relativeHumidity ) < .01f &&
					std::abs( next.airC - last.airC ) < .01f );
			if ( !n && next.strikeId && next.strikeId != lastId ) {
				lastId = next.strikeId;
				assert( lastId == ++flashes );
			}
			jump = std::max( jump, simd_distance( last.windMps, next.windMps ) );
			wind = std::max( wind, simd_length( next.windMps ) );
			dry = std::min( dry, next.relativeHumidity );
			humid = std::max( humid, next.relativeHumidity );
			last = next;
		}
	}
	assert( flashes == 48 && wind > 10 && wind < 17 && jump < .12f );
	printf( "Four stations, %u flashes, wind %.3f m/s peak, %.4f maximum change, RH %.1f to %.1f%%\n", flashes,
			wind, jump, 100 * dry, 100 * humid );
}

void weatherproof( City& city ) {
	for ( const int phase : { 100, 144, 174 } ) {
		city.sky = Sky::at( phase * SimulationHz );
		for ( V3 p : { V3{ 1500, 2500, 0 }, V3{ 1110, -415, 0 }, V3{ 992, 2500, 0 }, V3{ 1600, 720, -512 },
					   V3{ 2610, 3370, 384 } } ) {
			auto roof = city.climate( p );
			assert( roof.sheltered && !roof.precipitation() && !roof.wetness && !roof.snowCover );
			assert( city.climate( p, false ).precipitation() > .99f );
			assert( city.exposure( p ).sheltered && !city.exposure( p ).rain );
		}
		for ( V3 p :
			  { V3{ 988, 2500, 0 }, V3{ 1110, -380, 0 }, V3{ 1110, -415, 360 }, V3{ 1500, 2500, 1500 }, V3{} } )
			assert( city.climate( p ).precipitation() > .99f && !city.climate( p ).sheltered );
	}
}
} // namespace
int main() {
	day();
	forecast();
	City city;
	city.startWeather( 0 );
	auto rev = city.weatherRevision();
	for ( int i = 0; i < 600; ++i )
		assert( !city.weatherFor( .01 ) );
	assert( city.weatherRevision() == rev );
	assert( !city.weatherFor( 94 ) );
	assert( city.weatherFor( 1. / 120. ) );
	assert( city.climate( {}, false ).rain == 1 );
	auto copy = city;
	for ( int i = 0; i < 18000; ++i ) {
		copy.weatherFor( 1. / 240. );
		copy.weatherFor( 1. / 240. );
		city.weatherFor( 1. / 120. );
		assert( copy.sky.time == city.sky.time && copy.sky.time == Sky::at( 100 * SimulationHz + 1 + i ).time );
	}
	city.startWeather( 0, true );
	city.weatherFor( 5. );
	assert( city.weatherFor( 1. ) && !city.sky.precipitation );
	assert( !city.weatherFor( 1200. ) );
	rev = city.weatherRevision();
	for ( double seconds : { -1., double( NAN ), double( INFINITY ) } ) {
		try {
			city.weatherFor( seconds );
			assert( false );
		} catch ( const std::invalid_argument& ) {
			assert( city.weatherRevision() == rev );
		}
	}
	city.stream( {} );
	fronts( city );
	atmosphere( city );
	assert( city.ceiling( V3{ -880, 0, 1800 } ) > 1800 );
	assert( !city.climate( { -880, 0, 1800 } ).sheltered );
	size_t boxes = 0, planes = 0;
	city.forEachShelter( [&]( V2, V2, float, float ) { ++boxes; }, [&]( V3, V2, V2, V2, bool ) { ++planes; } );
	std::printf( "Bell Street %zu shelter boxes %zu planes\n", boxes, planes );
	assert( boxes > 1 && planes > 0 );
	weatherproof( city );
	const V3 remote{ City::choirX * City::block, City::choirY * City::block, 0 };
	city.stream( remote );
	assert( city.climate( remote + V3{ 1500, 2500, 0 } ).sheltered );
	assert( !city.climate( { 1500, 2500, 0 } ).sheltered );
	city.stream( {} );
	weatherproof( city );
	const V3 theatre{ 150 * City::block, -110 * City::block, 0 };
	city.stream( theatre );
	assert( city.climate( theatre + V3{ 2500, 2610, 0 } ).sheltered );
	assert( !city.climate( theatre + V3{ 2500, 2610, 2000 } ).sheltered );
	assert( !city.climate( theatre + V3{ 2500, 920, 0 } ).sheltered );
	puts( "Climate, shelter, eviction and return passed" );
}
