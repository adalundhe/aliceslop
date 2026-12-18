#pragma once
#include "Game/Combat/GuardDrive.hpp"
#include <cstdint>
namespace orra::combat {
// The paid contact on the defended side of a turn. A zero serial means
// there is no load. A broken stance does not undo the successful turn.
struct GuardImpact {
	V3 impulseNs{}, pointCm{};
	uint64_t serial = 0;
	float load = 0;
	uint8_t site = 0;
	bool broken = false;
	// Crossing within the completed local step, including both endpoints.
	float fraction = 0;
	GuardDrive drive{};
};
} // namespace orra::combat
