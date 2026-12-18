#pragma once
#include "Game/Characters/Nell/StrandFrame.h"
#include <bit>

namespace orra {
// A reversed sweep changes the sign bits of BOTH ends. Multiplying
// the running XOR by an odd number alone leaves the high bit in
// place, so the second sign change cancels the first exactly. Fold
// the high half back into each lane before the next named value.
inline void strandDigestStep( simd_uint4& state, V4 sample ) {
	state = ( state ^ std::bit_cast<simd_uint4>( sample ) ) * 16777619u;
	state ^= state >> 16;
}
} // namespace orra
