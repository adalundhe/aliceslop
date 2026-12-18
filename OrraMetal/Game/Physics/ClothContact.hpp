#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra::physics::cloth {
// Radial loss when the spherical end of a limb passes the edge of a
// panel's height band. The circle's tangent with slope 2 continues
// outside the band. This preserves the old asymptotic slope and avoids
// a cusp at first overlap or an infinite slope at grazing incidence.
inline float capLossCm( float outsideCm, float radiusCm ) {
	constexpr float inverseRootFive = .4472135955f;
	if ( outsideCm >= radiusCm * ( 2.f * inverseRootFive ) )
		return 2.f * outsideCm - radiusCm * ( 5.f * inverseRootFive - 1.f );
	return radiusCm - std::sqrt( radiusCm * radiusCm - outsideCm * outsideCm );
}
} // namespace orra::physics::cloth
