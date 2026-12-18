#pragma once
#include "Game/Characters/Nell/HandSkin.h"

namespace orra {
// Joint trims in the signed units of NellHand.json. Indices run from
// thumb through little. The thumb has a base and a tip, no middle.
struct HandKey {
	float base[5]{}, middle[5]{}, tip[5]{}, spread[5]{};
	float grip = 0, cup = 0, oppose = 0, clear = 0, wrap = 0;
	float roll[5]{}; // coordinated lateral turn on closure
};
// Build from the current wrist and forearm. This is a pure projection.
HandBasis poseDigits( int side, const HandKey&, const M4& forearm, const M4& wrist );
V3 digitPoint( const HandBasis&, int side, int digit, int joint );
} // namespace orra
