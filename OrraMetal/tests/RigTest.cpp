// Standalone CPU test from the project root. No renderer or asset loading.
// xcrun clang++ -std=c++20 -O2 -Wall -Wextra -Werror -IOrraMetal/Compat -IAliceSlop/Source/AliceSlop
// OrraMetal/Rig.cpp OrraMetal/tests/RigTest.cpp -o /tmp/orra-rig-test && /tmp/orra-rig-test
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "OrraNightIdle.h"
#include "OrraNightStage.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace orra;

// Isolate the two collision inputs with orthogonal planes and one stair.
// CityTest and CastTest exercise the real stream and encounter geometry.
static bool planes = false;
V3 City::collide( V3, V3 to, float radius ) const {
	if ( planes )
		to.x = std::min( to.x, 128.f - radius );
	return to;
}
V3 Cast::collide( V3, V3 to, float radius ) const {
	if ( planes )
		to.y = std::min( to.y, 78.f - radius );
	return to;
}
float City::landingFloor( V3 p, V2 xy ) const {
	p.xy = xy;
	return floor( p );
}
float City::ceiling( V3, float ) const {
	return 50000;
}
// This fixture has no masonry between a watcher and the street.
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 p ) const {
	return p.y > 500 ? 16 : 0;
}

namespace {
V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1 ) ).xyz;
}
V3 vec( FVector v ) {
	return { float( v.X ), float( v.Y ), float( v.Z ) };
}
float checkIdle( const Rig& r, int index ) {
	float worst = 0;
	auto check = [&]( int slot, V3 bind, FVector expected ) {
		worst = std::max( worst, simd_distance( point( r.bones[slot], bind ), vec( expected ) ) );
	};
	const auto& stage = OrraNightStage::Listening[index];
	check( 2, V3{ 0, 0, 151.8f }, stage.Skull );
	check( 15, V3{ -2.32545f, .83349f, 134.38424f }, stage.Collar );
	for ( int i = 0; i < 2; i++ ) {
		const float s = i ? 1 : -1;
		const auto& side = OrraNightIdle::Frames[index].Side[i];
		check( 3 + i * 3, V3{ -1, 15.75f * s, 135.6f }, side.Shoulder );
		check( 4 + i * 3, V3{ -3.88f, 21.915f * s, 107.7f }, side.Elbow );
		check( 5 + i * 3, V3{ 8.015f, 26.673f * s, 88.668f }, side.Wrist );
		check( 9 + i * 3, V3{ 0, 8.8f * s, 86 }, side.Hip );
		check( 10 + i * 3, V3{ 1.2f, 8.8f * s, 49.3f }, side.Knee );
		check( 11 + i * 3, V3{ -.8f, 8.8f * s, 10 }, side.Ankle );
	}
	assert( worst < .003f );
	return worst;
}
void checkState( const Rig& r ) {
	for ( auto m : r.bones ) {
		assert( std::abs( simd_determinant( m ) - 1 ) < .001f );
		assert( std::isfinite( simd_reduce_add( m.columns[3] ) ) );
	}
	for ( auto m : r.muscles )
		for ( int i = 0; i < 4; i++ )
			assert( m[i] >= 0 && m[i] <= 1.001f );
}
} // namespace

int main() {
	Rig r;
	City city;
	Cast cast;
	{
		Rig subject;
		for ( unsigned i = 0; i < 1010; i++ ) {
			assert( subject.listeningSample() == i % 960 );
			// Rendering a nonconsecutive fractional sample and cutting to a new
			// station are never allowed to scrub or reset the live performance.
			if ( i == 35 || i == 959 ) {
				subject.pose( .031f );
				subject.position.y += 8.f;
				assert( subject.listeningSample() == i % 960 );
			}
			subject.stepTick( {}, false, city, cast );
		}
	}
	{
		Rig byTick, grouped = byTick;
		for ( int i = 0; i < 90; ++i ) {
			V2 direction = i < 60 ? V2{ 1, 0 } : V2{};
			byTick.stepTick( direction, false, city, cast );
			byTick.stepTick( direction, false, city, cast );
			grouped.step( 1.f / 60, direction, false, city, cast );
			assert( byTick.digest() == grouped.digest() );
		}
	}
	float worst = 0;
	// Last six keys deliberately crossfade to the beginning of the take.
	for ( int i = 0; i < 186; i++ ) {
		r.pose( i / 24.f );
		worst = std::max( worst, checkIdle( r, i ) );
	}
	r.pose( 8 );
	checkIdle( r, 0 );
	const V3 ankle{ -.8f, -8.8f, 10 };
	float firstStep = 0, peak = 0;
	for ( int i = 0; i < 720; i++ ) {
		V2 wish = i < 60 || i >= 530 ? V2{} : i < 210 ? V2{ 1, 0 } : i < 400 ? V2{ 0, 1 } : V2{ -1, 0 };
		const auto prior = point( r.bones[11], ankle );
		r.step( 1.f / 60, wish, i >= 180 && i < 530, city, cast );
		r.pose( i / 60.f );
		checkState( r );
		if ( i >= 60 && i <= 95 )
			firstStep = std::max( firstStep, simd_distance( prior, point( r.bones[11], ankle ) ) );
		if ( i == 150 )
			assert( r.speed == 118 );
		if ( i == 330 )
			assert( r.speed == 540 && r.position.z == 16 );
		peak = std::max( peak, r.breath );
	}
	assert( firstStep < 3 && r.speed == 0 && std::abs( std::abs( r.yaw ) - PI ) < .01f );
	assert( peak > r.breath && r.breath > 0 && r.flush > 0 );
	float after = r.breath;
	for ( int i = 0; i < 200; i++ )
		r.pose( i / 60.f );
	assert( r.breath == after );
	r.pose( 0 );
	checkIdle( r, 0 );
	Rig a, b;
	for ( int i = 0; i < 120; i++ )
		a.step( 1.f / 30, { 1, 0 }, false, city, cast );
	for ( int i = 0; i < 240; i++ )
		b.step( 1.f / 60, { 1, 0 }, false, city, cast );
	assert( simd_distance( a.position, b.position ) < .01f && a.breath == b.breath && a.speed == b.speed );
	for ( int i = 0; i < 28; i++ )
		assert( simd_distance( a.muscles[i], b.muscles[i] ) < .0001f );
	Rig wall;
	planes = true;
	for ( int i = 0; i < 120; i++ )
		wall.step( 1.f / 60, { 1, 1 }, true, city, cast );
	assert( wall.speed == 0 && wall.position.x == 100 && wall.position.y == 50 );
	bool rejected = false;
	try {
		r.step( NAN, {}, false, city, cast );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	assert( rejected );
	printf( "Worst Listening pivot error %.6f cm. Largest first step ankle change %.2f cm at 60 Hz. Breath "
			"%.3f to %.3f.\n",
			worst, firstStep, peak, after );
}
