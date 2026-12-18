#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
namespace {
using namespace orra;
constexpr float boom = 457;
V3 eye( V3 aim, float yaw, float tilt ) {
	return aim + boom * V3{ -cosf( yaw ) * cosf( tilt ), -sinf( yaw ) * cosf( tilt ), sinf( tilt ) };
}
void cross( int x, int y ) {
	City city;
	const V3 p{ City::block * x, City::block * y, 0 };
	city.stream( p + V3{ 2500, 2535, 0 } );
	const V3 across{ 1, 0, 0 };
	const V3 origin = p + V3{ 2540, 2440, 93 };
	int before = 0, after = 0, unaltered = 0;
	float closest = 1000, peak = 0;
	for ( float tilt : { -.18f, -.05f, .0f, .11f, .48f } ) {
		V3 prior{};
		for ( int i = 0; i <= 780; ++i ) {
			const float yaw = -.002f * i;
			V3 desired = eye( origin, yaw, tilt );
			const auto uncapped = city.camera( origin, desired );
			const auto corrected = city.travelCamera( origin, desired );
			if ( i )
				peak = std::max( peak, simd_distance( prior, corrected ) );
			prior = corrected;
			assert( std::isfinite( simd_length_squared( corrected ) ) );
			if ( simd_equal( uncapped, corrected ) )
				++unaltered;
			// Test obstruction at both ends of the physical copper section.
			auto witness = [&]( V3 camera, bool measure ) {
				const V3 d = camera - origin;
				if ( d.x >= 0 )
					return false;
				for ( float side : { -1.f, 1.f } ) {
					const float t = ( p.x + 2299 + 6 * side - origin.x ) / d.x;
					if ( t <= 0 || t >= 1 )
						continue;
					const auto local = origin + d * t - p;
					if ( std::abs( local.y - 2535 ) > 785 )
						continue;
					const float gap = local.z - 102.5f;
					if ( measure )
						closest = std::min( closest, gap );
					if ( gap < 0 )
						return true;
				}
				return false;
			};
			before += witness( uncapped, false );
			after += witness( corrected, true );
			if ( tilt > .4f )
				assert( simd_distance( desired, corrected ) < .1f );
			assert( simd_distance( desired, origin ) + .03f >= simd_distance( origin, corrected ) );
		}
	}
	std::printf( "Travel %d,%d obstruction %d to %d, unchanged %d min cap gap %.2f cm, peak orbit step %.3f cm "
				 "at .002 rad\n",
				 x, y, before, after, unaltered, closest, peak );
	assert( before > 100 && after == 0 && closest > 9.9f && unaltered > 500 );
	// Exercise a turn at playing speed and reverse the same orbit. Keep the
	// camera out of the railing, leave a free parallel sightline alone and
	// preserve the requested angle until the rail influences the ray.
	float vertical = 0.f, stride = 0.f, bend = 0.f;
	for ( int stepSign : { -1, 1 } ) {
		V3 last{}, priorStep{};
		for ( int i = 0; i <= 66; ++i ) {
			const int k = stepSign > 0 ? i : 66 - i;
			auto dest = eye( origin, -std::min( 1.57079632679f, k * .024f ), -.102f );
			auto at = city.travelCamera( origin, dest );
			if ( k == 66 )
				assert( simd_distance( at, dest ) < .005f );
			auto dir = ( at - origin ).xy;
			assert( std::abs( simd_dot( simd_normalize( dir ), simd_normalize( ( dest - origin ).xy ) ) - 1. ) <
					1.e-5f );
			auto move = at - last;
			if ( i ) {
				stride = std::max( stride, simd_length( move ) );
				vertical = std::max( vertical, std::abs( move.z ) );
				if ( i > 1 )
					bend = std::max( bend, simd_length( move - priorStep ) );
			}
			priorStep = move;
			last = at;
		}
	}
	std::printf(
		"Playing orbit at .024 rad per step, %.4f cm travel, %.4f cm rise, %.4f cm second difference\n", stride,
		vertical, bend );
	// Free boom down the same street. Neither a motion-only exclusion nor
	// a line of sight through the gap between posts acquires a camera wall.
	const V3 a = origin + V3{ 0, 0, -13 };
	assert( simd_equal( city.camera( a, a - 300 * across, 0 ), a - 300 * across ) );
	assert( simd_equal( city.travelCamera( origin, origin + V3{ 0, -248, 0 } ), origin + V3{ 0, -248, 0 } ) );
	for ( float s : { -1.f, 1.f } ) {
		const V3 b = p + V3{ 3400, 2535 + s * 945, 93 };
		const auto target = b - V3{ 0, s * 300, 0 };
		assert( simd_distance( city.camera( b, target ), target ) < .1f );
		auto safe = city.travelCamera( b, target );
		assert( safe.z > b.z + 22 );
	}
}
} // namespace
int main() {
	for ( auto place : { orra::V2{ 2, 0 }, orra::V2{ 7, -2 }, orra::V2{ 3, 2 }, orra::V2{ 3, 0 } } )
		cross( int( place.x ), int( place.y ) );
}
