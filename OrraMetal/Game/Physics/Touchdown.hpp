#pragma once

#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::physics {
// A crossing from free flight to support. A zero sequence means the
// current interval did not contain a landing. Relative velocity and
// mass are sampled before support, not read back from a stopped body.
struct Touchdown {
	uint64_t sequence{};
	V3 pointCm{}, relativeMps{};
	float fraction{}, massKg{};
	explicit operator bool() const { return sequence != 0; }
};
} // namespace orra::physics
