#pragma once
#include "Game/City/StaticTile.hpp"
#include <cmath>
#include <stdexcept>

namespace orra::environment {
// Stock comes from the workshop. The maintenance record belongs to the
// individual. An event can replace a lost head without rerolling stock.
struct Stock {
	float warmth, burnish;
	bool mirrored;
	static Stock choose( const Variation& v ) {
		return { v.unit( 0x101 ), v.unit( 0x102 ), v.pick( 0x103, 2 ) != 0 };
	}
};
struct Upkeep {
	float deposit, waterline;
	unsigned lost;
	static Upkeep existing( const Variation& v ) {
		return { v.unit( 0x201 ), v.unit( 0x202 ), v.pick( 0x203, 4 ) == 0 ? 1u + v.pick( 0x204, 8 ) : 0u };
	}
};
struct Transform {
	V3 anchor;
	float yaw, scale;
};
} // namespace orra::environment
