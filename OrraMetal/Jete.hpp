#pragma once

#include "Resources/Generated/NellJete.hpp"
#include <algorithm>
#include <cmath>

namespace orra::gesture {
// A single phase for the port de bras, head and free feet. Keys contain
// no forward speed, force, plant or flight state. Those belong to the
// physical course. Signed forward and lateral offsets are in rig cm.
struct Jete {
	using Channel = resources::NellJete::Data;
	static constexpr unsigned end = resources::NellJete::all.size() - 1;
	static_assert( end == 120 );
	unsigned sample = 0;
	double blend = 0., share = 0., bearing = 0.;

	Jete( double phase, double across ) {
		double pos = std::clamp( phase, 0., 1. ) * end;
		sample = std::min( unsigned( pos ), end - 1 );
		blend = pos - sample;
		// A diagonal drive retains its fore/aft component. Mirror the
		// physical side in rig space, independently of the last gait foot.
		share = std::min( 1., across * across );
		bearing = std::copysign( 1., across );
	}
	double at( float Channel::* member ) const {
		const auto& rows = resources::NellJete::all;
		return std::lerp( double( rows[sample].data.*member ), double( rows[sample + 1].data.*member ), blend );
	}
	bool reaching( int side ) const { return ( side != 0 ) == ( bearing > 0. ); }

	double armX( int side ) const {
		return 11. + at( reaching( side ) ? &Channel::leadAheadCm : &Channel::highAheadCm );
	}
	double armY( int side ) const {
		return ( side ? 1. : -1. ) *
			   ( 13. + at( reaching( side ) ? &Channel::leadArmCm : &Channel::highArmCm ) );
	}
	double armZ( int side ) const {
		return -37. + at( reaching( side ) ? &Channel::leadHandCm : &Channel::highHandCm );
	}
};
} // namespace orra::gesture
