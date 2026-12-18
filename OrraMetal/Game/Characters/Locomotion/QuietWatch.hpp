#pragma once
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <iterator>

namespace orra::gesture {
// One fixed-step scheduler for optional actions in Listening. Responding to
// the city, breathing and the independent facial take run outside this clock.
struct QuietWatch {
	enum class Action { Sound, Search, Brush, Inspect, Doubt, Breath };
	struct Beat {
		Action action;
		float length, side, amplitude;
		// Quiet time follows the gesture. These are acting choices in
		// seconds. They do not stretch the neck, breath or eye curves.
		float hold;
	};
	static constexpr Beat beats[] = {
		{ Action::Brush, 4.16f, -1, 1, 17.6f },		{ Action::Sound, 3.18f, 1, .93f, 22.8f },
		{ Action::Search, 3.71f, -1, .90f, 15.3f }, { Action::Inspect, 4.84f, 1, 1, 26.5f },
		{ Action::Doubt, 3.22f, -1, .78f, 18.1f },	{ Action::Breath, 5.03f, 1, .84f, 12.7f },
		{ Action::Search, 3.92f, 1, .75f, 24.6f },	{ Action::Sound, 4.27f, -1, 1.f, 20.4f },
		{ Action::Inspect, 5.91f, 1, .87f, 14.5f }, { Action::Breath, 4.46f, -1, .95f, 16.3f },
		{ Action::Doubt, 4.41f, 1, 1.f, 21.2f },	{ Action::Brush, 5.57f, -1, 1.f, 23.7f },
		{ Action::Sound, 3.82f, 1, .72f, 19.5f },	{ Action::Breath, 5.78f, -1, .58f, 15.1f } };
	// Only uninterrupted idle time can start a spontaneous gesture.
	// Her regular Listening performance, including blinks, keeps time.
	static constexpr unsigned pauses( float seconds ) { return unsigned( seconds / SimulationTick + .5f ); }
	static constexpr float firstPause = 6.9f;
	unsigned quiet = pauses( firstPause );
	unsigned choice = 0;
	unsigned timer = 0;
	float weight = 0;
	bool interrupted = false;

	void visitClock( const auto& add ) const {
		add( choice );
		add( quiet );
		add( timer );
		add( weight );
		add( interrupted );
	}
	void finish() {
		quiet = pauses( beats[choice].hold );
		choice = ( choice + 1 ) % std::size( beats );
		timer = 0;
		weight = 0;
		interrupted = false;
	}
	void advanceClock( bool free, bool canInspect, float raisedWrist ) {
		if ( !free && timer )
			interrupted = true;
		if ( interrupted ) {
			// Do not restart an interrupted action halfway through its return.
			const float drop = .34f + ( beats[choice].action == Action::Brush ? .3f * raisedWrist : 0.f );
			weight = std::max( 0.f, weight - SimulationTick / drop );
			if ( weight == 0.f )
				finish();
			return;
		}
		if ( !free ) {
			quiet = std::max( quiet, pauses( firstPause ) );
			return;
		}
		if ( quiet ) {
			--quiet;
			return;
		}
		// Determine what she holds when the action actually begins.
		if ( !timer && !canInspect && beats[choice].action == Action::Inspect )
			choice = ( choice + 1 ) % std::size( beats );
		++timer;
		weight = std::min( 1.f, weight + SimulationTick / .42f );
		if ( timer * SimulationTick >= beats[choice].length )
			finish();
	}
};
} // namespace orra::gesture
