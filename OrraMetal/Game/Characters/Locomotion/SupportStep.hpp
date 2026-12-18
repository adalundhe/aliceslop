#pragma once
#include "Engine/Core/Effect.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/SupportStep.hpp"
#include <algorithm>
#include <cmath>

namespace orra::balance {
using Profile = resources::SupportStep::Data;

// Fit within the standing ankle-to-hip height of the current support rig
// (76 cm). These bounds reject a broken edit, not a full reachability test.
constexpr bool valid( const Profile& p ) {
	const auto span = []( float back, float side, float turn ) {
		return back > 0 && side >= 0 && back * back + side * side < 76.f * 76.f && turn >= 0 && turn <= 35.f;
	};
	const float side = p.sideCm + p.crossingCm;
	return p.beginBreadth >= 0 && p.beginBreadth < p.fullBreadth && p.fullBreadth <= p.openBreadth &&
		   p.openBreadth < p.wideBreadth && p.wideBreadth <= 1 && p.sideCm >= 0 && p.crossingCm >= 0 &&
		   span( p.compactBackCm, side, p.compactTurnDeg ) && span( p.broadBackCm, side, p.broadTurnDeg ) &&
		   span( p.overheadBackCm, p.overheadSideCm, p.overheadTurnDeg ) && p.compactSeatCm >= 0 &&
		   p.compactSeatCm <= .5f * std::min( p.compactBackCm, p.overheadBackCm ) && p.broadSeatCm >= 0 &&
		   p.broadSeatCm <= .5f * std::min( p.broadBackCm, p.overheadBackCm );
}
static_assert( valid( resources::SupportStep::Nell.data ) );

struct Load {
	float amount = 0, seatCm = 0;
};
using Support = Instance<Profile, Load>;

// Crossing is measured about the observer. Arrival belongs to the
// caller, so it can only break a tie directly on the centre line.
constexpr int freeFoot( float crossing, float callerSide ) {
	return crossing ? int( crossing < 0.f ) : int( callerSide >= 0.f );
}

struct Approach {
	float breadth, crossing;
	bool overhead;
};
struct Step {
	Load load;
	float backCm, sideCm, turnDeg;
};

enum class Fault { InvalidProfile, InvalidApproach };

// Run on commitment. The approach determines the weight of the response
// before local clearance shortens the step. Placement stays in the street
// frame even if the subject later turns away or is briefly occluded.
inline auto prepare( Approach a ) {
	return fx::defer<Step, Fault, Support>( [=]( const Support& body ) {
		using Reply = fx::Result<Step, Fault>;
		const auto& p = body.base->data;
		if ( !valid( p ) )
			return Reply::failure( Fault::InvalidProfile );
		if ( !( a.breadth >= 0 && a.breadth <= 1 && a.crossing >= -1 && a.crossing <= 1 ) )
			return Reply::failure( Fault::InvalidApproach );
		const auto ramp = [&]( float start, float end ) {
			const float t = std::clamp( ( a.breadth - start ) / ( end - start ), 0.f, 1.f );
			return t * t * ( 3.f - 2.f * t );
		};
		const float amount = ramp( p.beginBreadth, p.fullBreadth );
		const float opening = ramp( p.openBreadth, p.wideBreadth );
		const float seat = std::lerp( p.compactSeatCm, p.broadSeatCm, opening );
		const float back = a.overhead ? p.overheadBackCm : std::lerp( p.compactBackCm, p.broadBackCm, opening );
		const float side = a.overhead ? p.overheadSideCm : p.sideCm + p.crossingCm * std::abs( a.crossing );
		const float turn =
			a.overhead ? p.overheadTurnDeg : std::lerp( p.compactTurnDeg, p.broadTurnDeg, opening );
		return Reply::success( { { amount, seat }, back, side, turn } );
	} );
}
} // namespace orra::balance
