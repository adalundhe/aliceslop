#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra::physics {
// A constrained root carries its own support height. Flight begins at
// release. The catch absorbs the normal impulse, leaving horizontal
// response to the footwear and to any active motor. All lengths in cm.
struct FlightInterval {
	double heightCm{}, velocityCmps{};
	double firstFloorS = 0, descendingCmps = 0, ceilingImpulseCmps = 0;
	bool landed = false, capped = false;
};
inline double timeToFloor( double heightCm, double speedCmps, double downCmps2 = gravityCm ) {
	if ( !( heightCm >= 0 && downCmps2 >= 0 && std::isfinite( heightCm + speedCmps + downCmps2 ) ) )
		throw std::invalid_argument( "Invalid time of flight" );
	if ( heightCm == 0. && speedCmps <= 0. )
		return 0.;
	if ( downCmps2 == 0. )
		return speedCmps < 0. ? -heightCm / speedCmps : std::numeric_limits<double>::infinity();
	const double root = std::sqrt( speedCmps * speedCmps + 2 * downCmps2 * heightCm );
	// Keep tiny remaining heights accurate even at high downward speed.
	return speedCmps < 0. ? 2 * heightCm / ( root - speedCmps ) : ( speedCmps + root ) / downCmps2;
}
inline FlightInterval flightInterval( double height, double velocity, double floor, double ceiling,
									  double seconds, double gravity = gravityCm ) {
	ORRA_MARK_MODULE_RAN( "Physics/Rigid/Gravity" );
	if ( !( std::isfinite( height + velocity + floor + seconds + gravity ) && ceiling >= floor &&
			seconds >= 0 && gravity >= 0 ) )
		throw std::invalid_argument( "Invalid flight bounds" );
	FlightInterval result;
	const double start = std::clamp( height, floor, ceiling );
	double time = 0., z = start;
	if ( velocity > 0. ) {
		const double gap = ceiling - start;
		const double disc = gravity == 0. ? velocity * velocity : velocity * velocity - 2 * gravity * gap;
		if ( disc >= 0. ) {
			const double arrival = 2 * gap / ( velocity + std::sqrt( disc ) );
			if ( arrival <= seconds ) {
				time = arrival;
				result.capped = true;
				result.ceilingImpulseCmps = -( velocity - gravity * time );
				velocity = 0.;
				z = ceiling;
			}
		}
	}
	const double remaining = seconds - time;
	const double landing = timeToFloor( z - floor, velocity, gravity );
	if ( landing <= remaining ) {
		result.heightCm = floor;
		result.firstFloorS = time + landing;
		result.descendingCmps = std::min( 0., velocity - gravity * landing );
		result.landed = true;
	} else {
		result.heightCm = std::max( floor, z + ( velocity - .5 * gravity * remaining ) * remaining );
		result.velocityCmps = velocity - gravity * remaining;
		result.firstFloorS = seconds;
	}
	return result;
}
} // namespace orra::physics
