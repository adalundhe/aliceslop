// Link with the CityTest prerequisites. No GPU or live entity state needed.
#include "Game/City/City.hpp"
#include "Game/Physics/District.hpp"
#include "Game/Physics/RigidQuery.hpp"
#include "Game/Lighting/Weather/Shelter.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;

namespace {
void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}

void inspect( City& city, V3 focus ) {
	city.stream( focus );
	const auto origin = physics::districtOrigin( focus );
	physics::District district;
	physics::FluidWorld fluid;
	district.load( city, origin, fluid );
	physics::RigidIndex fixed;
	fixed.build( district.staticBounds() );
	const auto atlas = shelter::build( city, origin );
	auto cast = [&]( V3 a, V3 b ) { return fixed.sweepSphere( a - origin, b - origin, .1f ).b; };
	auto clear = [&]( V3 a, V3 b ) {
		return !cast( a, b ) && !district.shelter.crosses( a - origin, b - origin );
	};
	auto glass = [&]( V3 a, V3 b ) {
		const auto id = cast( a, b );
		if ( id )
			for ( const auto& shape : district.staticBounds() )
				if ( shape.id == id )
					return shape.material == physics::Material::Glass;
		return false;
	};
	require( glass( V3{ -570, 130, 600 }, V3{ -965, 130, 460 } ), "Rain crossed the east glass" );
	require( glass( V3{ -1192, 130, 600 }, V3{ -797, 130, 460 } ), "Rain crossed the west glass" );
	require( clear( V3{ -570, 130, 400 }, V3{ -965, 130, 260 } ), "Blocked under the sill" );
	require( clear( V3{ -640, 0, 480 }, V3{ -760, 0, 420 } ), "Spurious gate floor" );
	require( clear( V3{ -920, 0, 490 }, V3{ -840, 0, 490 } ), "Eye sealed" );
	require( cast( V3{ -920, 0, 471 }, V3{ -840, 0, 471 } ) != 0, "Missing copper sill" );
	constexpr V3 hub{ -881, 0, 472 }, through{ 30, 0, 0 };
	for ( int i = 0; i < 32; ++i ) {
		const float t = ( i + .5f ) * 3.141592654f / 32;
		const V3 direction{ 0, cosf( t ), sinf( t ) };
		for ( float r : { 39.5f, 234.f, 432.f } ) {
			const auto p = hub + r * direction;
			if ( p.z < 480 )
				continue; // The sill is nearer than the glass.
			require( glass( p - through, p + through ), "Open glass chord" );
		}
		if ( std::abs( direction.y ) < .8f ) {
			const auto p = hub + 27.f * direction;
			require( clear( p + through, p - through ), "Blocked centre aperture" );
		}
	}
	for ( float x : { -1060.f, -924.f, -880.f, -715.f } )
		for ( float y : { -350.f, 0.f, 130.f, 350.f } ) {
			const V3 p{ x, y, 150 };
			const auto local = p - origin;
			require( city.climate( p ).sheltered && district.shelter.blocked( local ), "Missing viaduct roof" );
			require( district.shelter.crosses( local + V3{ 0, 0, 1180 }, local ), "Vertical leak" );
			require( shelter::exposure( atlas, local, { 0, 0, 1 } ) == 0, "Missing roof in atlas" );
			require( city.room( { x, y, 0 }, 28, 170 ), "Walking passage closed" );
		}
	require( !city.climate( { -880, 0, 1800 } ).sheltered, "Rain stopped above the viaduct" );
}
} // namespace

int main() {
	City city;
	city.startWeather( 104 );
	inspect( city, V3{} );
	inspect( city, V3{ -1251, -1251, 0 } );
	city.stream( V3{ 750000, -550000, 0 } );
	require( city.climate( { -1093, -465, 457.875f } ).sheltered &&
				 !city.climate( { -1093, -465, 458 } ).sheltered,
			 "Changed nonresident gate threshold" );
	inspect( city, V3{} );
	std::puts( "Fanlight contacts, opening, overhead, rebase and return passed" );
}
