// Steady dry gait. The independent variable is the held boot in world space.
// Never infer which foot carries weight from the motor clock under test.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;

// Rig.o only. As in PlantTest, isolate the ground with one flat plane in cm.
V3 City::collide( V3, V3 to, float ) const {
	return to;
}
V3 Cast::collide( V3, V3 to, float ) const {
	return to;
}
float City::landingFloor( V3, V2 ) const {
	return 0;
}
float City::ceiling( V3, float ) const {
	return 50000;
}
// This fixture has no masonry between a watcher and the street.
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 ) const {
	return 0;
}

namespace {
constexpr int hz = 120;
// Heel, two forefoot sites and toe from the ORR2 samples in PlantTest.
// Below the shin blend Glass.metal applies only the final boot transform.
const V4 tread[2][4] = { { { -7.5f, -8.8f, .1f, 1 },
						   { 15.51847f, -12.94486f, .23153f, 1 },
						   { 18.54220f, -11.19970f, .58452f, 1 },
						   { 20.1f, -8.25f, 1.05029f, 1 } },
						 { { -7.5f, 8.8f, .1f, 1 },
						   { 15.51847f, 4.56160f, .23153f, 1 },
						   { 18.54220f, 5.87016f, .58452f, 1 },
						   { 20.1f, 8.25f, 1.05029f, 1 } } };

struct Boot {
	V3 previous[4]{};
	bool held = false;
	float low = 0;
	void sample( const Rig& rig, int side ) {
		const auto& boot = rig.bones[11 + 3 * side];
		const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
		held = false;
		low = 1000;
		for ( int j = 0; j < 4; ++j ) {
			const V3 p = simd_mul( boot, tread[side][j] ).xyz;
			const V3 now = rig.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
			if ( !std::isfinite( simd_reduce_add( now ) ) )
				throw std::runtime_error( "Nonfinite boot site" );
			low = std::min( low, now.z );
			// The same site must remain down for two consecutive ticks.
			if ( std::abs( now.z ) <= .15f && std::abs( previous[j].z ) <= .15f &&
				 simd_distance( now.xy, previous[j].xy ) <= .1f )
				held = true;
			previous[j] = now;
		}
	}
};

struct Window {
	int samples = 0, transfers = 0, firstTick = -1;
	double vastus = 0, iliopsoas = 0;
	void add( const Rig& rig, int tick, int planted, bool swapThigh ) {
		if ( !samples )
			firstTick = tick;
		++samples;
		// Final packed activation, identical to the Runtime.mm pose copy.
		// Glass.metal reads vastus at 2.xy. Iliopsoas at 1.zw is a motor witness.
		const int thigh = swapThigh ? 1 - planted : planted;
		vastus += rig.muscles[2][thigh] - rig.muscles[2][1 - thigh];
		iliopsoas += rig.muscles[1][2 + planted] - rig.muscles[1][3 - planted];
	}
	bool passes() const {
		// Broad signed means allow command delay, contraction and release.
		// These are regression margins in activation units, not EMG norms.
		return samples >= 36 && transfers >= 3 && vastus > .01 * samples && iliopsoas < -.01 * samples;
	}
};

bool trial( bool sprint ) {
	City city;
	Cast cast;
	Rig rig;
	Boot feet[2];
	Window real[2], swapped[2];
	int last = -1;
	for ( int tick = 1; tick <= 8 * hz; ++tick ) {
		rig.stepTick( { 1, 0 }, sprint, city, cast );
		rig.pose( float( tick ) / hz );
		for ( int side = 0; side < 2; ++side )
			feet[side].sample( rig, side );
		if ( tick <= 2 * hz )
			continue;
		// Effort can lower the sustained run speed below the fresh 540 cm/s.
		if ( !( sprint ? rig.speed > 400.f && rig.speed < 545.f : std::abs( rig.speed - 118.f ) < 2.f ) )
			throw std::runtime_error( "Expected steady travel after two seconds" );
		for ( int side = 0; side < 2; ++side ) {
			if ( !feet[side].held || feet[1 - side].low < 1.f )
				continue;
			if ( side != last ) {
				++real[side].transfers;
				++swapped[side].transfers;
				last = side;
			}
			real[side].add( rig, tick, side, false );
			swapped[side].add( rig, tick, side, true );
		}
	}
	bool ok = true;
	for ( int side = 0; side < 2; ++side ) {
		const auto& w = real[side];
		const double n = std::max( 1, w.samples );
		const bool rejected = !swapped[side].passes();
		std::printf( "%s %c first tick %d, %d holds / %d ticks. Planted minus free mean "
					 "vastus %+.4f, iliopsoas %+.4f. Swapped thigh %+.4f %s. %s\n",
					 sprint ? "Run" : "Walk", side ? 'R' : 'L', w.firstTick, w.transfers, w.samples,
					 w.vastus / n, w.iliopsoas / n, swapped[side].vastus / n,
					 rejected ? "rejected" : "ACCEPTED", w.passes() ? "ok" : "FAIL" );
		ok = w.passes() && rejected && ok;
	}
	return ok;
}
} // namespace

int main() {
	std::puts( "120 Hz flat dry CPU gait, seconds 2-8. Four ORR2 sites per boot. "
			   "Packed motor activation only. Excludes force, GPU output, double support and flight." );
	const bool walk = trial( false );
	const bool run = trial( true );
	return walk && run ? 0 : 1;
}
