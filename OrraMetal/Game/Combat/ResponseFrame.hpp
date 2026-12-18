#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#include <stdexcept>

namespace orra::combat {
// The prior simulation endpoint owns the root and fitted hip. Neither
// an interpolated draw nor a subsequent voluntary turn can move them.
struct ResponseFrame {
	V3 originCm{};
	float yaw{};
	V3 hipCm{};
	struct Local {
		V3 pointCm, impulseNs, angularNms;
	};
	Local project( V3 pointCm, V3 impulseNs ) const {
		const float c = cosf( yaw ), s = sinf( yaw );
		const auto local = [&]( V3 v ) { return V3{ c * v.x + s * v.y, c * v.y - s * v.x, v.z }; };
		const V3 point = local( pointCm - originCm ), j = local( impulseNs );
		const V3 moment = simd_cross( .01f * ( point - hipCm ), j );
		if ( !std::isfinite( simd_length_squared( moment ) ) || !std::isfinite( simd_length_squared( j ) ) )
			throw std::invalid_argument( "Invalid response frame" );
		return { point, j, moment };
	}
	// Same effective inertia and angular rate limit as the planted
	// return. Sum moments before limiting so opposing loads can cancel.
	static V3 angularDegreesPerSec( V3 momentNms ) {
		constexpr V3 inertiaKgM2{ 4.6f, 5.1f, 1.7f };
		constexpr float ceiling = 330.f;
		const V3 rate = momentNms * ( 57.29577951308232f / inertiaKgM2 );
		return rate * ( ceiling / std::hypot( ceiling, simd_length( rate ) ) );
	}
};
} // namespace orra::combat
