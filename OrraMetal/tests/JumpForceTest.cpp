// Bell Street, dry and level. Sample the eight horizontal stance actuators
// separately from the whole-body muscle work that continues during a tuck.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace orra;

namespace {
struct Support {
	float activation;
	double joules;
};

void require( bool ok, const char* condition, int tick ) {
	if ( !ok )
		throw std::runtime_error( std::string( condition ) + " at tick " + std::to_string( tick ) );
}

// Allow delayed excitation and stretch feedback after toe-off. These
// bounds detect a stale command or an instant reset, without assuming
// every fibre relaxes monotonically or sharing the motor implementation.
bool releases( Support launch, Support first, Support apex, Support last ) {
	return launch.activation > .01f && launch.joules > 1.e-5 && first.activation > .5f * launch.activation &&
		   first.joules > .1 * launch.joules && apex.activation < .3f * launch.activation &&
		   apex.joules < .1 * launch.joules && last.activation < .05f * launch.activation &&
		   last.joules < .01 * launch.joules;
}

void run( const City& city, const Cast& cast ) {
	Rig rig;
	constexpr int cue = 24;
	Support previous{}, approach{}, launch{}, first{}, apex{}, last{}, braking{};
	int air = -1, peak = -1, landed = -1;
	float height = 0, thigh = 0;
	// Jump during acceleration. Release the controls only after the first
	// airborne sample so the grounded exit must recruit again to brake.
	for ( int tick = 0; tick < 240; ++tick ) {
		const bool driving = air < 0;
		rig.stepTick( driving ? V2{ 1, 0 } : V2{}, driving, city, cast, tick == cue );
		const Support s{ rig.supportActivation(), rig.supportEnergyJ() };
		require( s.activation >= 0 && s.activation <= 1 && s.joules >= 0 && std::isfinite( s.joules ),
				 "Invalid stance state", tick );
		if ( tick == cue - 1 ) {
			approach = s;
			require( rig.speed > 0 && rig.speed < 500 && s.activation > .1f && s.joules > .01,
					 "Unloaded approach", tick );
		}
		if ( rig.airborne() ) {
			require( tick > cue && landed < 0, "Unexpected flight", tick );
			if ( air < 0 ) {
				air = tick;
				launch = previous;
				first = s;
			}
			if ( rig.position.z > height ) {
				height = rig.position.z;
				peak = tick;
				apex = s;
				// Packed slots 8 and 9 are the bilateral vastus paths.
				thigh = std::min( rig.muscles[2].x, rig.muscles[2].y );
			}
			last = s;
		} else if ( air >= 0 ) {
			if ( landed < 0 )
				landed = tick;
			if ( tick == landed + 16 ) {
				braking = s;
				break;
			}
		}
		previous = s;
	}
	std::printf( "Support max activation / stored J. Approach %.4f/%.6f, release %d %.4f/%.6f, "
				 "apex %d %.4f/%.6f, last air %.4f/%.6f, contact %d +16 %.4f/%.6f, apex vastus %.4f\n",
				 approach.activation, approach.joules, air - 1, launch.activation, launch.joules, peak,
				 apex.activation, apex.joules, last.activation, last.joules, landed, braking.activation,
				 braking.joules, thigh );
	require( cue < air && air < peak && peak < landed, "Missing flight or contact", landed );
	require( releases( launch, first, apex, last ), "Stance motors failed to unload", peak );
	require( thigh > .03f, "Lost bilateral leg activity during tuck", peak );
	require( braking.activation > .1f && braking.joules > .01, "No braking after contact", landed + 16 );

	// Corrupt copies of measured samples. Each frozen field alone must fail.
	Support stuck = apex;
	stuck.activation = launch.activation;
	require( !releases( launch, first, stuck, last ), "Missed frozen activation", peak );
	stuck = apex;
	stuck.joules = launch.joules;
	require( !releases( launch, first, stuck, last ), "Missed frozen tendon energy", peak );
	require( !releases( launch, {}, apex, last ), "Missed instant support reset", air );
}
} // namespace

int main() {
	City city;
	city.stream( {} );
	run( city, Cast{} );
}
