#pragma once
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/RecordingTime.hpp"
#include <cstdint>
#include <string_view>

namespace orra {
// The walk export and its flat-stage contact fixture consume identical
// commands. Retain the release tail when the fixture observes more frames.
namespace recording {
inline ::engine::core::V2 walkWish( int picture, int count, float yaw ) {
	return picture > 15 && picture < std::min( count - 25, 140 )
			   ? ::engine::core::V2{ cosf( yaw ), sinf( yaw ) }
			   : ::engine::core::V2{};
}
inline constexpr float walkYawStep = .0015f;
} // namespace recording

// Clock samples can bunch up. Generate commands by tick even during a
// stall so the same route is exercised at each presentation rate.
struct TestRoute {
	enum class Action { Walk, Rest, Returns, Player };
	uint64_t durationTicks;
	Action action;
	explicit TestRoute( unsigned seconds, Action behavior = Action::Walk )
		: durationTicks( uint64_t( seconds ) * ::engine::core::SimulationHz ), action( behavior ) {}
	// Inject ordinary key and mouse callbacks, one tick at a time. A
	// 120-second route never needs a queue sized to the full take.
	Controls::Command consume( Controls& input, uint64_t tick, auto& game ) const {
		// Rest sends no input. Returns consumes the queued four ordinary
		// button taps, on the same clock as in the offscreen route.
		if ( action != Action::Walk )
			return input.consume( tick, game );
		const double time = ( double( tick ) + .5 ) / ::engine::core::SimulationHz;
		if ( tick == 48 || tick + 144 == durationTicks )
			input.key( time, Controls::Profile::w, forward( tick ) );
		if ( float delta = drag( tick ) )
			input.drag( time, delta, 0 );
		return input.consume( tick, game );
	}
	bool forward( uint64_t tick ) const { return tick >= 48 && tick + 144 < durationTicks; }
	float turn( uint64_t tick, const Controls::Profile& profile = Controls::standalone() ) const {
		return drag( tick ) * profile.dragYawScale;
	}
	// The replay probe skips host draws to create a known stall. Only the
	// final timestamp drains all debt. Earlier draws obey the live budget.
	void replay( Controls& input, auto&& batch ) const {
		constexpr unsigned hz = 30, firstMissed = 19, resumed = 35;
		static_assert( ::engine::core::SimulationHz % hz == 0 );
		constexpr unsigned step = ::engine::core::SimulationHz / hz;
		uint64_t tick = 0;
		for ( uint64_t i = 0; i * step < durationTicks; ++i ) {
			if ( i >= firstMissed && i < resumed )
				continue;
			tick = input.due( double( i ) / hz, tick );
			batch( tick );
		}
		input.drainThrough( double( durationTicks ) / ::engine::core::SimulationHz, batch );
		constexpr unsigned stalledTicks = ( resumed - firstMissed + 1 ) * step;
		if ( ( input.stats().cappedDraws > 0 ) != ( input.ticksPerDraw < stalledTicks ) ||
			 input.stats().outstandingTicks )
			throw std::logic_error( "Missing input stall or recovery" );
	}

private:
	// Original AppKit delta per tick (0.14 rad/s at the authored sensitivity).
	// A session changes the camera response to this same physical input.
	float drag( uint64_t tick ) const {
		return tick >= ::engine::core::SimulationHz && tick + 180 < durationTicks ? .19444443f : 0.f;
	}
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
			key = Controls::Profile::w;
		else if ( name == "back" )
			key = Controls::Profile::s;
		else if ( name == "left" )
			key = Controls::Profile::a;
		else if ( name == "right" )
			key = Controls::Profile::d;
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
	float defaultYaw() const {
		return key == Controls::Profile::a || key == Controls::Profile::d ? .2f : 1.10f;
	}
	void queue( Controls& input ) const {
		const auto at = []( uint64_t tick ) { return ( double( tick ) + .5 ) / ::engine::core::SimulationHz; };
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
			input.key( at( dashTick ), Controls::Profile::g, true );
			input.key( at( dashTick + 1 ), Controls::Profile::g, false );
		}
		input.key( at( jumpTick() ), Controls::Profile::space, true );
		input.key( at( jumpTick() + 1 ), Controls::Profile::space, false );
	}

private:
	enum class Approach { Still, Walk, Run, Dash };
	Approach approach = Approach::Still;
	bool clearLane = false;
	int key = -1;
};
} // namespace orra
