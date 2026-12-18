#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"

// Surface traction divided by liquid density, in m²/s². The slip is
// computed against the maintained background current. This is the same
// one-way air boundary for a deep reach and a moving film. Neither
// caller creates water, and the receiving solver owns the column depth.
namespace orra::physics::water {
inline V2 shearM2s2( V2 slipMps, float frictionVelocityRatio, float airKgM3, float liquidKgM3 ) {
	return slipMps *
		   ( simd_length( slipMps ) * frictionVelocityRatio * frictionVelocityRatio * airKgM3 / liquidKgM3 );
}
} // namespace orra::physics::water
