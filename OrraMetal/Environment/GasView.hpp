#pragma once
#include <algorithm>
#include <cstdint>
#include <span>

namespace orra::gas {
struct Gain {
	uint32_t slot;
	float value;
};
// Borrow until the next service commit, district publication or restore.
// Every entry is a Dynamic fixture in the resident city.lights ordering.
// Zero really means extinguished. Missing slots retain their authored energy.
struct View {
	uint64_t revision{};
	std::span<const Gain> gains{};
	float gain( uint32_t slot ) const {
		auto it = std::lower_bound( gains.begin(), gains.end(), slot,
									[]( const Gain& g, uint32_t key ) { return g.slot < key; } );
		return it != gains.end() && it->slot == slot ? it->value : 1.f;
	}
};
} // namespace orra::gas
