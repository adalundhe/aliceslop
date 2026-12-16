#pragma once
#include "OrraResponse.h"
#include "Resources/Generated/NellPace.hpp"
#include <algorithm>

namespace orra::gesture {
// The keyboard and stick ask for a speed. The stance motor, shoe and
// world then decide how much of that movement actually occurred.
struct LowPace {
	// Speeds in cm/s. fullTransfer is the travel at which the
	// moving supports take over the entire seated weight shift.
	static constexpr float careful = 38.f, brisk = 208.f, fullTransfer = 86.f;
	static constexpr float underCover = 42.f;
	Orra::FResponse request, carried;

	float ask( float amount, float input, float boost, float stair, float room, float along, float dt ) {
		if ( amount <= 0.f || input <= 0.f ) {
			request.Reset( 0 );
			return 0;
		}
		const float straight = FMath::SmoothStep( -.35f, .94f, along );
		const float cap = std::lerp( careful, brisk, boost ) * ( .76f + .24f * straight );
		const float level = std::lerp( cap, std::min( cap, 64.f ), stair );
		const float target = input * std::lerp( std::min( underCover, level ), level, room );
		// No delayed steps on release. A tap initiates the shift at once,
		// then continued pressure feeds the longer passing steps.
		const float ask = request.Step( target, target > request.Value ? 6.2f : 8.6f, dt );
		return std::clamp( ask, std::min( target, 18.f ), brisk );
	}
	void move( float compression, float speed, float dt ) {
		if ( compression <= 0.f ) {
			*this = {};
			return;
		}
		carried.Step( std::clamp( speed, 0.f, brisk ), 13.f, dt );
		if ( speed <= 0 && carried.Value < .002f && std::abs( carried.Rate ) < .05f )
			carried.Reset( 0.f );
	}
};
struct TravellingPose {
	using Shape = resources::NellPace::Data;
	static constexpr unsigned end = resources::NellPace::all.size() - 1;
	static_assert( end == 120 );
	unsigned frame;
	double mix, share;
	explicit TravellingPose( float speed = 0, float low = 0 ) {
		const double u = std::clamp( double( speed ) / LowPace::brisk, 0., 1. ) * end;
		frame = std::min( unsigned( u ), end - 1 );
		mix = u - frame;
		share = FMath::SmoothStep( 0., 1., double( low ) );
	}
	double operator()( float Shape::* field ) const {
		const auto& data = resources::NellPace::all;
		return share *
			   std::lerp( double( data[frame].data.*field ), double( data[frame + 1].data.*field ), mix );
	}
};
} // namespace orra::gesture
