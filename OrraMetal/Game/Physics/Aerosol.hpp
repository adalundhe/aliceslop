#pragma once
#include "Game/Physics/Matter.hpp"
#include <cmath>

namespace orra::physics::aerosol {
// See ParticleResearch.md. Radius is volume-equivalent. Drag acts
// relative to local air, including a moving emitter in uniform wind.
struct Resistance {
	float linearPerSec, quadraticPerM;
	float speed( float accelerationMps2 ) const {
		// Positive root of a = lv + qv², stable as q tends to zero.
		return 2.f * accelerationMps2 /
			   ( linearPerSec +
				 std::sqrt( linearPerSec * linearPerSec + 4.f * quadraticPerM * accelerationMps2 ) );
	}
	float decay( V3 relativeMps, float seconds ) const {
		return 1.f / ( 1.f + seconds * ( linearPerSec + quadraticPerM * simd_length( relativeMps ) ) );
	}
};
inline Resistance resistance( Material material, float radiusCm, float airKgM3 ) {
	auto medium = substance( material );
	const float r = material == Material::Dust ? 4.e-5f : radiusCm * .01f;
	const float linear = 4.5f * 1.81e-5f / ( medium.densityKgM3 * r * r );
	float quadratic = .375f * airKgM3 * medium.dragCoefficient / ( medium.densityKgM3 * r );
	const float diameterMm = radiusCm * 20.f;
	if ( ( material == Material::Water || material == Material::Spray ) && diameterMm >= .6f &&
		 diameterMm <= 5.8f ) {
		constexpr float referenceAir = 1.2041f;
		const float speed = 9.65f - 10.3f * std::exp( -.6f * diameterMm );
		const float acceleration = gravityMps2 * ( 1.f - referenceAir / medium.densityKgM3 );
		quadratic =
			std::max( 0.f, acceleration - linear * speed ) / ( speed * speed ) * ( airKgM3 / referenceAir );
	}
	return { linear, quadratic };
}
// The short axis lies along the air-relative flow. Bound deformation at
// the measured end of the rain sizes. This is a mean, not breakup.
inline float waterAspect( float radiusCm, float airKgM3, float speedSquared, float tensionNPerM = .07274f ) {
	const float weber = airKgM3 * speedSquared * ( .02f * radiusCm ) / tensionNPerM;
	return 1.f / ( 1.f + std::min( .42f, .060f * weber ) );
}
inline V3 halfAxes( float radiusCm, float verticalRatio ) {
	const float side = std::cbrt( 1.f / verticalRatio );
	return V3{ side, side, 1.f / ( side * side ) } * radiusCm;
}
} // namespace orra::physics::aerosol
