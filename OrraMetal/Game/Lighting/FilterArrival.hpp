#pragma once
#include <array>
#include <cstdint>

namespace orra::wet_lens {
// One interval's accepted contacts. The optical state may merge two drops
// or lose a bead over the rim before the next presentation. Preserve the
// arrival separately, in the same publication, before either can happen.
struct Arrival {
	float fraction, normalMps, diameterMm, volumeMm3, across, radial;
};
struct Arrivals {
	std::array<Arrival, 16> events{};
	unsigned used = 0, excess = 0;
	void submit( Arrival event ) {
		if ( used < events.size() )
			events[used++] = event;
		else
			++excess;
	}
};
} // namespace orra::wet_lens
