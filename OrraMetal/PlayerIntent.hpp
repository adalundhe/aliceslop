#pragma once
#include <cstdint>

namespace orra {
// Wire order is stable. A whole tap between ticks sets only pressed.
// Movement, camera and the original return have their own analog or edge channels.
enum class ActionKey : uint16_t {
	Crouch,
	Traverse,
	Stow,
	Roll,
	Step,
	Cut,
	BackCut,
	Sweep,
	Lunge,
	Point,
	GuardLeft,
	GuardRight,
	Count
};
struct PlayerIntent {
	uint16_t pressed = 0, held = 0;

	static constexpr unsigned count = unsigned( ActionKey::Count );
	static_assert( count <= 16 );
	static constexpr uint16_t bit( ActionKey which ) {
		return unsigned( which ) < count ? uint16_t( 1u << unsigned( which ) ) : 0;
	}
	constexpr bool down( ActionKey which ) const { return held & bit( which ); }
	constexpr bool tap( ActionKey which ) const { return pressed & bit( which ); }
	constexpr bool any() const { return pressed || held; }
	constexpr bool valid() const { return ( pressed | held ) < ( 1u << count ); }
	constexpr PlayerIntent withoutEdges() const { return { 0, held }; }
	constexpr uint32_t word() const { return pressed | ( uint32_t( held ) << 16 ); }
	static constexpr PlayerIntent unpack( uint32_t bits ) {
		return { uint16_t( bits ), uint16_t( bits >> 16 ) };
	}
	bool operator==( const PlayerIntent& ) const = default;
};
} // namespace orra
