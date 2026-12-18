#pragma once
#include "Game/Characters/Nell/PlayerComponents.hpp"
#include "Game/Lighting/Daylight.hpp"

namespace orra::player {
// Convert incident light to one broad-field retinal sample. This is
// scene-referred, so changing the lens or the movie grade has no effect.
inline Incident eyeField( const lighting::Daylight& sky, V3 eye, V3 axis, float local, bool sheltered ) {
	const V3 luma{ .2126f, .7152f, .0722f };
	Incident light{ local, simd_dot( sky.direct.xyz, luma ), sky.climate.x, simd_dot( axis, sky.source.xyz ),
					sheltered };
	const auto& burst = sky.discharge;
	if ( burst.level > 0 ) {
		// The cell falloff is already included. The direct channel is
		// occluded under cover. Only indirect light reaches the opening.
		if ( !sheltered ) {
			auto toward = burst.worldCm - eye;
			toward.z += weather::Sky::cloudBaseCm * resources::StormLight::CloudToGround.data.radiantHeight;
			const float mu =
				simd_length_squared( toward ) > .0001f ? simd_dot( axis, simd_normalize( toward ) ) : axis.z;
			light.directPulse = simd_dot( burst.flux.incident, luma ) * std::clamp( mu, 0.f, 1.f );
		}
		light.diffusePulse = simd_dot( burst.flux.cloud + burst.flux.scattered, luma );
	}
	return light;
}
} // namespace orra::player
