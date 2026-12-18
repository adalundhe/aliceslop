#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>

namespace orra {
// A voluntary fixation in actor-facing centimetres. Supply the midpoint
// for both eyes. The face solver owns convergence, pursuit and priority.
// Zero influence carries no target and cannot grant perception or lock.
struct VisualIntent {
	V3 pointCm{};
	float influence = 0.f;

	static VisualIntent landing( const auto& actor, V3 worldCm, float amount ) {
		if ( !( amount > 0.f ) )
			return {};
		const V3 d = worldCm - actor.position;
		const float c = std::cos( actor.yaw ), s = std::sin( actor.yaw );
		return { { c * d.x + s * d.y, c * d.y - s * d.x, d.z }, std::min( amount, 1.f ) };
	}
};
} // namespace orra
