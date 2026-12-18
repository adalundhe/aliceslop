#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Physics/Air.hpp"
#include <algorithm>
#include <cmath>

// SI units inside an integration step. Convert both the geometry and
// moving mounts at the boundary, including a counter-moving wind.
namespace orra::weave {
inline constexpr float airKgPerM3 = physics::referenceAirKgM3;

// Distance error, inverse mass projected on the constraint gradient,
// axial stiffness, seconds, accumulated multiplier for this substep.
// A loose thread carries tension only. A panel can also compress.
inline float project( float violationM, float invMassPerKg, float stiffnessNPerM, float dt, float& lambda,
					  bool pullOnly = false ) {
	if ( stiffnessNPerM <= 0 || invMassPerKg <= 0 || dt <= 0 ) {
		lambda = 0;
		return 0;
	}
	const float alpha = 1.f / ( stiffnessNPerM * dt * dt );
	const float next = lambda - ( violationM + alpha * lambda ) / ( invMassPerKg + alpha );
	const float corrected = pullOnly ? std::min( 0.f, next ) : next;
	const float delta = corrected - lambda;
	lambda = corrected;
	return delta;
}
inline float tension( float lambda, float dt ) {
	return dt > 0 ? std::max( 0.f, -lambda ) / ( dt * dt ) : 0;
}
// A suspended cord presents its diameter across the local flow.
inline V3 cordDrag( V3 relativeAirMps, V3 tangentUnit, float areaM2, float cd,
					float densityKgM3 = airKgPerM3 ) {
	auto cross = relativeAirMps - simd_dot( relativeAirMps, tangentUnit ) * tangentUnit;
	return cross * ( .5f * densityKgM3 * std::max( 0.f, areaM2 * cd ) * simd_length( cross ) );
}
// Both sides of a panel see a pressure load as well as a smaller shear
// contribution. A spun or folded panel presents a different normal.
inline V3 panelDrag( V3 relativeAirMps, V3 normalUnit, float areaM2, float drag, float shear,
					 float densityKgM3 = airKgPerM3 ) {
	float across = simd_dot( normalUnit, relativeAirMps );
	auto tangent = relativeAirMps - normalUnit * across;
	return ( .5f * densityKgM3 * std::max( 0.f, areaM2 ) ) *
		   ( normalUnit * ( drag * across * std::abs( across ) ) +
			 tangent * ( shear * simd_length( tangent ) ) );
}
} // namespace orra::weave
