// Driven by boot_contact.py. Only the ground and the collision queries are
// synthetic. Sample the portable rig using the original 165-frame --walk
// inputs, then keep observing the release for another 55 frames.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
V3 City::collide( V3, V3 to, float ) const {
	return to;
}
V3 Cast::collide( V3, V3 to, float ) const {
	return to;
}
float City::landingFloor( V3 p, V2 xy ) const {
	p.xy = xy;
	return floor( p );
}
float City::ceiling( V3, float ) const {
	return 50000;
}
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 ) const {
	return 0.f;
}

namespace {
struct Sample {
	V3 position;
	float c, s;
	M4 boot[2];

	V3 world( V3 point, int side ) const {
		auto p = simd_mul( boot[side], simd_make_float4( point, 1 ) ).xyz;
		return position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
	}
};
struct Interval {
	int begin, end;
};
constexpr Interval windows[] = { { 0, 15 }, { 82, 93 }, { 155, 164 }, { 155, 180 }, { 180, 219 } };

float median( std::vector<float>& values ) {
	std::sort( values.begin(), values.end() );
	return .5f * ( values[values.size() / 2] + values[( values.size() - 1 ) / 2] );
}
} // namespace

int main() {
	City city;
	Cast cast;
	Rig rig;
	std::vector<V3> tread[2];
	int which;
	float x, y, z;
	while ( std::scanf( "%d %f %f %f", &which, &x, &y, &z ) == 4 ) {
		if ( which < 0 || which > 1 || !std::isfinite( x + y + z ) || z >= 3 )
			throw std::runtime_error( "Invalid boot point" );
		tread[which].push_back( V3{ x, y, z } );
	}
	if ( !std::feof( stdin ) || tread[0].empty() || tread[1].empty() )
		throw std::runtime_error( "Expected both treads from boot_contact.py" );

	std::array<Sample, 220> frames;
	float yaw = 0;
	for ( int i = 0; i < int( frames.size() ); ++i ) {
		const auto input = recording::walkWish( i, 165, yaw );
		if ( i )
			for ( int k = 0; k < recording::ticksPerFrame; k++ )
				rig.stepTick( input, false, city, cast );
		yaw += recording::walkYawStep;
		rig.pose( float( i ) / recording::fps );
		frames[i] = { rig.position, cosf( rig.yaw ), sinf( rig.yaw ), { rig.bones[11], rig.bones[14] } };
		if ( i == 164 )
			std::printf( "Speed at last recorded frame %.2f cm/s\n", rig.speed );
	}
	bool passed = true;
	for ( auto [a, b] : windows ) {
		unsigned contacts = 0;
		for ( int side = 0; side < 2; side++ ) {
			std::vector<float> drift;
			for ( auto p : tread[side] ) {
				// Exclude transferring and rolling points when they leave
				// the 0.5 mm contact band at any intermediate sample.
				bool down = true;
				for ( int i = a; i <= b; i++ ) {
					if ( !( std::abs( frames[i].world( p, side ).z ) <= .05f ) ) {
						down = false;
						break;
					}
				}
				if ( down ) {
					const auto d =
						simd_distance( frames[a].world( p, side ).xy, frames[b].world( p, side ).xy );
					if ( !std::isfinite( d ) )
						throw std::runtime_error( "Invalid boot displacement" );
					drift.push_back( d );
				}
			}
			if ( drift.empty() )
				continue;
			contacts += drift.size();
			const float slip = median( drift );
			std::printf( "%3d–%3d %c  %3zu points  boot %.2f cm  root %.2f cm\n", a, b, side ? 'R' : 'L',
						 drift.size(), slip, simd_distance( frames[a].position.xy, frames[b].position.xy ) );
			if ( slip > 1.f )
				passed = false;
		}
		if ( !contacts ) {
			std::fprintf( stderr, "No continuous contact at %d–%d. Recheck the support phase.\n", a, b );
			passed = false;
		}
	}
	if ( !passed )
		std::fprintf( stderr, "Grounded walk fails the 1 cm drift check or lacks continuous contact.\n" );
	return passed ? 0 : 1;
}
