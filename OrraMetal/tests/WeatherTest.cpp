#include "Game/City/Weather.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include <cstdio>
using namespace orra;
namespace {
constexpr float dt = 1.f / 120.f;
void check( bool pass, const char* note ) {
	if ( !pass )
		throw std::runtime_error( note );
}
void sources( City& city ) {
	city.sky = weather::Sky::at( 193, true );
	const auto street = city.exposure( {} );
	auto roof = city.exposure( { -880, 0, 0 } );
	check( street.rain > .99f && !street.sheltered && roof.sheltered && !roof.rain, "Rain crossed the arch" );
	check( city.exposure( { 2860, 2500, -1024 } ).immersion > 0 &&
			   city.exposure( { 2860, 2500, -1024 } ).sheltered &&
			   !city.exposure( { 2860, 2615, -1024 } ).immersion,
		   "Drain spilled over its bank" );
	city.sky = {};
	check( !city.exposure( {} ).rain && !city.exposure( {} ).spray, "Dry street has a water source" );
	auto deck = city.exposure( { 12500, 2535, 0 } ), basin = city.exposure( { 13140, 2535, -57 } );
	check( !deck.immersion && !deck.spray && basin.spray > .7f && basin.surfaceCm == 0.f,
		   "Bridge or waterline" );
	check( !city.exposure( { 3140, 2535, -57 } ).spray, "Spawned water without a basin" );
	check( weather::Sky::at( 120 * 140 ).precipitation > .9f && !weather::Sky::at( 0 ).precipitation,
		   "Cold front disconnected" );
	weather::Coating c;
	c.advance( street, dt, 0.f );
	check( c.transitions == weather::RainStarts, "Missing onset" );
	for ( int i = 0; i < 212; ++i )
		c.advance( street, dt, .2f );
	check( c.water > .93f && c.drops > .99f && !c.transitions, "Rain did not saturate or repeated onset" );
	const float old = c.water;
	c.advance( roof, dt, .3f );
	check( c.water > 0 && c.water < old && c.transitions == ( weather::RainEnds | weather::CoverChanged ),
		   "Cover failed" );
	const auto stamp = c.digest();
	c.advance( street, 0, 0 );
	check( c.digest() == stamp, "Pause changed surface" );
	// The shoe lining dries more slowly than the exposed skin.
	int skinDry = -1, bootDry = -1, drained = 0;
	for ( int i = 0; i < 48000; ++i ) {
		c.advance( roof, dt, 0.f );
		if ( !c.water && skinDry < 0 )
			skinDry = i;
		if ( !c.bootWater && bootDry < 0 )
			bootDry = i;
		drained += bool( c.transitions & weather::Drained );
	}
	check( skinDry > 0 && bootDry > skinDry && drained == 1, "Drying order or repeated event" );
	check( !c.water && !c.drops && !c.bootWater, "Trapped water after drying" );
	auto broken = street;
	broken.rain = NAN;
	try {
		c.advance( broken, dt, 0 );
		throw std::runtime_error( "Accepted invalid weather" );
	} catch ( const std::invalid_argument& ) {
	}
}
void owners( City& city ) {
	weather::Residents bodies;
	Cast cast;
	Procession game;
	cast.visible.emplace_back( Actor{ 0, 3, { 0, 0, 0 }, 0, "one", 0, 421 } );
	game.visible.emplace_back( Actor{ 0, 3, { -880, 0, 0 }, 0, "two", 0, 240129 } );
	city.sky = weather::Sky::at( 151, true );
	for ( int i = 0; i < 90; ++i )
		bodies.sample( city, cast, game, dt );
	check( !bodies.surface( 240129 ).water && bodies.surface( 421 ).water > .7f,
		   "Rain broadcast between actors" );
	std::swap( game.visible[0], cast.visible[0] );
	city.sky = {};
	auto dry = bodies;
	bodies.sample( city, cast, game, dt );
	dry.sample( city, cast, game, dt );
	check( dry.digest() == bodies.digest() && bodies.surface( 421 ).water > .7f &&
			   !bodies.surface( 240129 ).water,
		   "Surface moved with draw index" );
}
void attached( City& city ) {
	Nell nell;
	nell.load();
	Cast cast;
	Rig a;
	a.attachDress( nell.dress );
	a.attachSettings( nell.settings );
	Rig b = a, c = a;
	float hair = 0, cloth = 0, hem = 0;
	for ( unsigned i = 0; i < 480; ++i ) {
		city.sky = weather::Sky::at( i, true );
		a.stepTick( {}, false, city, cast );
		c.stepTick( {}, false, city, cast );
		if ( i % 3 == 0 )
			c.pose( float( i + 1 ) * dt );
		city.sky = {};
		b.stepTick( {}, false, city, cast );
		for ( int j = 0; j < 6; j++ )
			hair = std::max( hair, simd_distance( a.hair[j], b.hair[j] ) );
		for ( unsigned j = 0; j < a.clothField().size(); ++j )
			cloth = std::max( cloth, simd_distance( a.clothField()[j].xyz, b.clothField()[j].xyz ) );
		hem = std::max( hem, a.clothWater().w );
	}
	std::printf(
		"Weather: dry %.3f / wet %.3f, hem saturation %.3f. Maximum guide changes %.5f cm cloth, %.5f groom\n",
		b.surface().water, a.surface().water, hem, cloth, hair );
	check( a.digest() == c.digest(), "Draws changed wet simulation" );
	check( !b.surface().water && a.surface().water > .9f && simd_all( b.clothWater() == V4{} ) && hem > .1f,
		   "Rig exposure disconnected" );
	check( hair > .01f && cloth > .002f, "Tissue did not respond to weather" );
}
} // namespace
int main() {
	City city;
	city.stream( {} );
	sources( city );
	owners( city );
	attached( city );
}
