#pragma once
#include "Game/Runtime/Controls.hpp"
namespace orra {
// A repeatable four-tap demonstration, dated to the dry Bell Street
// opening. These are input times only. Never ask the collision pass for
// permission to press or change a hand's phase to secure a result.
struct ParryRoute {
	static constexpr std::array<uint64_t, 4> taps{ 87, 210, 424, 539 };
	static constexpr int minimumFrames = 346;
	static void enqueue( Controls& controls ) {
		controls.start( 0, 0 );
		for ( auto tick : taps ) {
			controls.key( ( double( tick ) + .5 ) / 120., 3, true );
			controls.key( ( double( tick ) + 2.5 ) / 120., 3, false );
		}
	}
	static Controls::Command next( Controls& controls, uint64_t tick, auto& game ) {
		if ( controls.due( double( tick + 1 ) / 120., tick ) != tick + 1 )
			throw std::logic_error( "Parry route input boundary" );
		auto cmd = controls.consume( tick, game );
		bool tap = std::find( taps.begin(), taps.end(), tick ) != taps.end();
		if ( cmd.parry != tap || cmd.jump || cmd.dash || cmd.sprint || cmd.forward != 0 || cmd.side != 0 )
			throw std::logic_error( "Parry route changed an input" );
		return cmd;
	}
};
} // namespace orra
