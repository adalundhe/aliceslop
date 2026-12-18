#pragma once
#include "Game/Physics/Flight.hpp"
#include "Game/City/City.hpp"

namespace orra::physics {
// The host supplies the proposed horizontal sweep, including dynamic
// obstacles. Resolve risers, support changes and first vertical contact
// once for both deliberate and externally produced free flight.
struct FlightPath {
	V3 endCm{};
	float floorCm{};
	FlightInterval motion{};
};
inline FlightPath overGround( const City& city, V3 old, V2 target, float supportCm, double verticalCmps,
							  double dt, float radiusCm = 28.f, float heightCm = 169.f,
							  double downCmps2 = gravityCm ) {
	const V3 support{ old.x, old.y, supportCm };
	const double ballistic = old.z + ( verticalCmps - .5 * downCmps2 * dt ) * dt;
	auto bounds = [&]( V2 p ) {
		float foot = city.landingFloor( support, p );
		float roof = city.ceiling( V3{ p.x, p.y, foot }, radiusCm ) - heightCm;
		return V2{ foot, roof };
	};
	auto fits = [&]( V2 p ) {
		auto chart = bounds( p );
		return chart.x <= chart.y && chart.x <= std::max( double( old.z ), ballistic ) &&
			   chart.y >= std::min( double( old.z ), ballistic );
	};
	// An obstructed normal cannot cancel an allowed tangent.
	V2 reached = target;
	if ( !fits( reached ) ) {
		reached = old.xy;
		for ( int i = 0; i < 2; ++i ) {
			V2 trial = reached;
			trial[i] = target[i];
			if ( fits( trial ) )
				reached = trial;
		}
	}
	const auto chart = bounds( reached );
	if ( !( chart.y >= chart.x ) )
		throw std::logic_error( "No vertical space at the flight support" );
	// A higher step cleared during ascent was not under the initial
	// position. Starting the integration at its top would add energy.
	const double reference = std::min( double( old.z ), double( chart.x ) );
	auto motion = flightInterval( old.z, verticalCmps, reference, chart.y, dt, downCmps2 );
	if ( motion.heightCm < chart.x ) {
		// A different floor was reached after an overhead interruption.
		// Recheck the occupied endpoint before accepting the higher tread.
		if ( chart.x > old.z && simd_any( reached != old.xy ) )
			return overGround( city, old, old.xy, supportCm, verticalCmps, dt, radiusCm, heightCm, downCmps2 );
		motion.heightCm = chart.x;
	}
	return { simd_make_float3( reached, float( motion.heightCm ) ), chart.x, motion };
}

struct Lift {
	bool active{};
	float floorCm{};
	double speedCmps{};
	void push( float z, float deltaCmps ) {
		if ( !active && deltaCmps <= 0 )
			return;
		if ( !active ) {
			active = true;
			floorCm = z;
			speedCmps = 0;
		}
		speedCmps += deltaCmps;
	}
	FlightInterval move( const City& city, V3 old, V3& next, double dt ) {
		const auto path = overGround( city, old, next.xy, floorCm, speedCmps, dt );
		next = path.endCm;
		if ( path.motion.landed )
			*this = {};
		else {
			floorCm = path.floorCm;
			speedCmps = path.motion.velocityCmps;
		}
		return path.motion;
	}
};
} // namespace orra::physics
