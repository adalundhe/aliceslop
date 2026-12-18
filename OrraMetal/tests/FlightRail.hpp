#pragma once
#include "Game/City/City.hpp"
#include <cassert>
#include <cmath>

namespace {
// Exercise the streamed Bell Street collision shapes. The surveyed tread
// centres and rail offsets are independent of the footprint planner.
void checkFlightRails( const orra::City& city ) {
	using namespace orra;
	constexpr float radius = 28.f;
	auto flight = [&]( V3 start, V3 axis, int steps, float rise ) {
		const V3 across{ -axis.y, axis.x, 0 };
		for ( int i = 0; i < steps; ++i ) {
			const V3 centre = start + axis * ( 32 * i + 16.f ) + V3{ 0, 0, rise * ( i + 1 ) };
			assert( city.floor( centre ) == centre.z );
			for ( float sign : { -1.f, 1.f } ) {
				const V3 outward = across * sign;
				const V3 beyond = centre + outward * 220.f;
				const V3 hit = city.collide( centre, beyond, radius );
				// A bare gallery rail is 153 cm off centre. The two
				// descending shafts also have masonry at 160 cm.
				const float width = simd_dot( hit - centre, outward );
				assert( width >= 118.f && width <= ( rise > 0 ? 153.f : 160.f ) - radius );
				assert( city.floor( hit ) == centre.z && city.landingFloor( centre, hit.xy ) == centre.z );
				assert( simd_all( city.collide( hit, beyond, radius ) == hit ) );
				// Pressure against a rail must still allow sliding along it.
				const V3 along = hit + axis * 4.f;
				const V3 slide = city.collide( hit, along + outward * 4.f, radius );
				assert( simd_distance( slide, along ) < .01f );
				assert( simd_all( city.collide( hit, centre, radius ) == centre ) );
			}
		}
	};
	flight( V3{ 1560, 3370, 0 }, V3{ 1, 0, 0 }, 24, 16 );
	flight( V3{ 500, 720, 0 }, V3{ 1, 0, 0 }, 32, -16 );
	flight( V3{ 2300, 880, -512 }, V3{ 0, 1, 0 }, 32, -16 );

	// At these same upper treads the nave has standing clearance. A
	// floor-to-rail wall would trap a pedestrian beneath the flight.
	for ( float x : { 2088.f, 2216.f, 2280.f } ) {
		const V3 under{ x, 3370, 0 };
		assert( city.floor( under ) == 0 && city.ceiling( under, radius ) >= 169.f );
		for ( float sign : { -1.f, 1.f } ) {
			const V3 outside = under + V3{ 0, sign * 220, 0 };
			assert( simd_all( city.collide( outside, under, radius ) == under ) );
			assert( simd_all( city.collide( under, outside, radius ) == outside ) );
			assert( city.landingFloor( outside, under.xy ) == 0 );
		}
	}
}
} // namespace
