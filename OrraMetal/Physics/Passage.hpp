#pragma once
#include <cstdint>

namespace orra::physics::passage {
// Source addresses are stable through a rebase. A provider reports a
// physical reach for the witness and a logical domain for continuity.
struct Site {
	uint64_t station{}, reach{};
	uint32_t instance{};
	uint8_t part = UINT8_MAX;
};
enum class Edge : uint8_t { Exit, Enter, Cross };
enum class Reason : uint8_t { Travel, Placement, Retired, Interrupted };
struct Change {
	Site site;
	float begin{}, end{}; // Fractions in one accepted simulation interval.
	Edge edge{};
	Reason reason{};
};
enum class Fault : uint8_t { None, Invalid, Duplicate, Capacity, Unbound, Mismatched };
struct Totals {
	uint64_t entered{}, exited{}, crossed{}, rejected{};
	unsigned occupied{};
	Fault fault{};
	bool accept( Edge edge ) {
		switch ( edge ) {
			case Edge::Exit:
				if ( !occupied )
					return false;
				--occupied;
				++exited;
				break;
			case Edge::Enter:
				++occupied;
				++entered;
				break;
			case Edge::Cross:
				++crossed;
				break;
		}
		return true;
	}
};
} // namespace orra::physics::passage
