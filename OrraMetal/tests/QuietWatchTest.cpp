#include "Game/Characters/Locomotion/QuietWatch.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace orra;
using Watch = gesture::QuietWatch;
void require( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}

void cycle() {
	Watch w;
	unsigned expected = 0, start = 0, end = 0, count = 0, shortest = ~0u, longest = 0;
	for ( unsigned n = 1; n <= 100000 && count < 2 * std::size( Watch::beats ); ++n ) {
		w.advanceClock( true, true, .8f );
		if ( w.timer == 1 ) {
			const auto delay = n - end - 1;
			if ( end ) {
				shortest = std::min( shortest, delay );
				longest = std::max( longest, delay );
				require( delay >= 12 * SimulationHz, "Looks bunched together" );
			} else
				require( delay == Watch::pauses( Watch::firstPause ), "Opening pause" );
			require( w.choice == expected, "Skipped free gesture" );
			start = n;
		}
		if ( w.timer ) {
			require( w.timer == n - start + 1 && w.weight > 0 && w.weight <= 1, "Action retimed" );
		} else {
			require( !w.weight && !w.interrupted, "Residual action" );
			if ( !start )
				continue;
			const auto& beat = Watch::beats[expected];
			require( std::abs( ( n - start + 1 ) * SimulationTick - beat.length ) <= SimulationTick,
					 "Pause changed action time" );
			require( w.quiet == Watch::pauses( beat.hold ), "Wrong rest interval" );
			expected = ( expected + 1 ) % std::size( Watch::beats );
			++count;
			end = n;
			start = 0;
		}
	}
	require( count == 2 * std::size( Watch::beats ) && longest > shortest, "Missing varied watch" );
	std::printf( "%u actions, %.2f to %.2f seconds between actions\n", count, shortest * SimulationTick,
				 longest * SimulationTick );
}

void handoff() {
	Watch w;
	while ( w.quiet )
		w.advanceClock( true, true, 0.f );
	w.advanceClock( false, true, 0.f );
	require( w.quiet == Watch::pauses( Watch::firstPause ) && !w.timer, "Race on first step" );
	for ( unsigned i = 0; i < 1200; ++i )
		w.advanceClock( true, true, 1.f );
	require( w.timer && w.weight == 1.f, "Gesture missing" );
	auto high = w;
	for ( int n = 0; n < 60; ++n ) {
		w.advanceClock( n != 0, true, 0.f );
		high.advanceClock( n != 0, true, 1.f );
	}
	require( !w.timer && high.interrupted && high.weight > 0 && high.weight < .5f,
			 "Interruption replayed or abandoned wrist" );
	for ( int n = 0; n < 90; ++n )
		high.advanceClock( false, true, 0.f );
	require( !high.timer && !high.interrupted && high.quiet, "Interrupted action not retired" );
	while ( Watch::beats[w.choice].action != Watch::Action::Inspect )
		w.advanceClock( true, true, 0.f );
	while ( w.quiet )
		w.advanceClock( true, false, 0.f );
	auto ready = w;
	w.advanceClock( true, false, 0.f );
	ready.advanceClock( true, true, 0.f );
	require( Watch::beats[w.choice].action != Watch::Action::Inspect &&
				 Watch::beats[ready.choice].action == Watch::Action::Inspect,
			 "Gear availability was sampled before the gesture" );
}
} // namespace

int main() {
	try {
		cycle();
		handoff();
	} catch ( const std::exception& e ) {
		std::fprintf( stderr, "%s\n", e.what() );
		return 1;
	}
}
