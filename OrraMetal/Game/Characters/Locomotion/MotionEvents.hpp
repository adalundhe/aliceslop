#pragma once
#include "Game/Runtime/Changes.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <bit>

namespace orra::player {
// The two masks describe physical sides. One simultaneous landing is
// one event with both bits set. Motion authority is independent of input.
enum class Change : uint8_t {
	Cancel,
	Press,
	Release,
	Begin,
	End,
	Active,
	Close,
	Lift,
	Plant,
	Grip,
	ReleaseGrip,
	Takeoff,
	Touchdown,
	Fall,
	Stowed,
	Drawn,
	Lowered,
	Upright,
	Moved,
	Turned,
	SupportLost,
	SupportFound
};
struct Event {
	Change kind;
	ActionKey key = ActionKey::Count;
	uint8_t sides = 0;
	uint32_t stroke = 0;
};
struct Signals {
	// Allow a release, re-press and release plus an ownership change per key,
	// and 24 independent system edges for cancellation, an ending phrase
	// with two sides, a starting phrase, 4 limb edges, posture, fall,
	// takeoff/landing and independent position, heading and support changes.
	using Journal = Changes<Event, 4 * PlayerIntent::count + 24>;
	Journal journal;
	uint16_t held = 0;
	uint16_t opened = 0;
	bool supported = true;

	void record( Change kind, ActionKey key = ActionKey::Count, uint8_t sides = 0, uint32_t stroke = 0 ) {
		journal.emit( { kind, key, sides, stroke } );
	}
	void keys( Change kind, uint16_t bits ) {
		for ( unsigned rest = bits; rest; rest &= rest - 1 )
			record( kind, ActionKey( std::countr_zero( rest ) ) );
	}
	void begin( PlayerIntent command, bool cut ) {
		if ( !command.valid() )
			throw std::invalid_argument( "Invalid input transition" );
		journal.begin();
		if ( cut ) {
			record( Change::Cancel );
			keys( Change::End, opened );
			opened = 0;
		}
		const auto released = uint16_t( held & ~command.held );
		// A complete tap belongs to one boundary. Re-pressing an already
		// held action within that interval first retires its previous hold.
		keys( Change::Release, released | ( held & command.pressed ) );
		keys( Change::Press, command.pressed );
		keys( Change::Release, command.pressed & ~command.held );
		held = command.held;
	}
	void active( uint16_t mask ) {
		if ( opened == mask )
			return;
		keys( Change::End, opened & ~mask );
		keys( Change::Begin, mask & ~opened );
		opened = mask;
	}
	void finish( bool moved, bool turned, bool safe ) {

		if ( moved )
			record( Change::Moved );
		if ( turned )
			record( Change::Turned );
		if ( safe != supported )
			record( safe ? Change::SupportFound : Change::SupportLost );
		supported = safe;
	}
	uint64_t digest() const {
		uint64_t value =
			journal.revision() ^ ( uint64_t( held ) << 16 ) ^ opened ^ ( uint64_t( !supported ) << 48 );
		for ( auto e : journal.read() ) {
			auto id = uint32_t( e.kind ) | ( uint32_t( e.key ) << 8 ) | ( uint32_t( e.sides ) << 16 );
			value = ( value ^ ( uint64_t( e.stroke ) << 32 ) ^ id ) * 1099511628211ull;
		}
		return value;
	}
};
} // namespace orra::player