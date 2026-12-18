#pragma once
#include "Game/Lighting/Fixture.h"
#include <cstdint>

namespace orra::fixture {
// Resident data is arranged in the same order as City::lights and
// City::fixtures. Ordinals are ephemeral. Only owner and key identify
// a source across unloading, geometry replacement, and service events.
enum class Role : uint8_t { Street, Threshold, Beacon, Passage, Work, Warning, Lure };
enum class Transfer : uint8_t { Static, Dynamic };

struct Placement {
	uint64_t owner, key;
	V3 axis; // unit direction from the aperture into the pool, world axes
	Role role;
	Transfer transfer;
};
} // namespace orra::fixture
