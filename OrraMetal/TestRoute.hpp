#pragma once
#include "Controls.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace orra {
// Clock samples can bunch up. Generate commands by tick even during a
// stall so the same route is exercised at each presentation rate.
struct TestRoute {
	enum class Action { Walk, Rest, Returns, Player };
	uint64_t durationTicks;
	Action action;
	explicit TestRoute( unsigned seconds, Action behavior = Action::Walk )
		: durationTicks( uint64_t( seconds ) * 120 ), action( behavior ) {}
	uint64_t due( double elapsed ) const {
		return uint64_t( std::clamp( std::floor( elapsed * 120. + 1.e-8 ), 0., double( durationTicks ) ) );
	}
	// Inject ordinary key and mouse callbacks, one tick at a time. A
	// 120-second route never needs a queue sized to the full take.
	Controls::Command consume( Controls& input, uint64_t tick, auto& game ) const {
		// Rest sends no input. Returns consumes the queued four ordinary
		// button taps, on the same clock as in the offscreen route.
		if ( action != Action::Walk )
			return input.consume( tick, game );
		const double time = ( double( tick ) + .5 ) / 120.;
		if ( tick == 48 || tick + 144 == durationTicks )
			input.key( time, 13, forward( tick ) );
		if ( float delta = turn( tick ) )
			input.drag( time, delta / .006f, 0 );
		return input.consume( tick, game );
	}
	bool forward( uint64_t tick ) const { return tick >= 48 && tick + 144 < durationTicks; }
	float turn( uint64_t tick ) const { return tick >= 120 && tick + 180 < durationTicks ? .14f / 120.f : 0.f; }
};

// Bell Street starts facing +X. The test camera can orbit without changing
// this input basis. Each timestamp lies strictly inside its 120 Hz tick.
class JumpRoute {
public:
	static constexpr uint64_t dashTick = 122;
	explicit JumpRoute( std::string_view name ) {
		if ( name == "dash" || name == "dash-blocked" ) {
			approach = Approach::Dash;
			clearLane = name == "dash";
		} else if ( name == "run" )
			approach = Approach::Run;
		else if ( name == "walk" )
			approach = Approach::Walk;
		if ( name == "forward" || approach != Approach::Still )
			key = 13;
		else if ( name == "back" )
			key = 1;
		else if ( name == "left" )
			key = 0;
		else if ( name == "right" )
			key = 2;
		else if ( name != "vertical" )
			throw std::invalid_argument(
				"--jump expects vertical, forward, back, left, right, walk, run, dash or dash-blocked" );
	}
	// The first witness stands just beyond the flight. Leave a full
	// braking distance for the open lane and retain the collision case.
	float startX() const { return clearLane ? -765.f : 0.f; }
	bool isDash() const { return approach == Approach::Dash; }
	int minimumFrames() const { return isDash() ? 300 : 180; }
	int defaultFrames() const { return isDash() ? 330 : 240; }
	uint64_t jumpTick() const { return isDash() ? 191 : approach == Approach::Still ? 72 : 120; }
	float defaultYaw() const { return key == 0 || key == 2 ? .2f : 1.10f; }
	void queue( Controls& input ) const {
		const auto at = []( uint64_t tick ) { return ( double( tick ) + .5 ) / 120.; };
		const uint64_t release = isDash() ? 360 : 240;
		const bool still = approach == Approach::Still;
		if ( key >= 0 ) {
			input.key( at( still ? jumpTick() : 24 ), key, true );
			input.key( at( still ? jumpTick() + 1 : release ), key, false );
		}
		if ( approach == Approach::Run || isDash() ) {
			input.shift( at( 24 ), true );
			input.shift( at( release ), false );
		}
		if ( isDash() ) {
			input.key( at( dashTick ), 5, true ); // G
			input.key( at( dashTick + 1 ), 5, false );
		}
		input.key( at( jumpTick() ), 49, true );
		input.key( at( jumpTick() + 1 ), 49, false );
	}

private:
	enum class Approach { Still, Walk, Run, Dash };
	Approach approach = Approach::Still;
	bool clearLane = false;
	int key = -1;
};
} // namespace orra
