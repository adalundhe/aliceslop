#pragma once
#include "Game/Combat/CombatSample.hpp"
#include "Resources/Generated/CombatAction.hpp"
#include <algorithm>
#include <limits>

namespace orra::combat {
// Dimensionless gameplay thresholds, sampled from the last completed effort
// step. The sequence owns input edges, support, time and its one pending link.
enum class LinkResult : uint8_t { Interrupted, Miss, Hit };

struct ActionDemand {
	float cost, arms, legs;
	Command either{}, hitA{}, hitB{};
};

static_assert( [] {
	for ( const auto& action : resources::CombatAction::all ) {
		const auto& d = action.data;
		if ( !( d.cost > 0.f && d.cost <= 1.f && d.arms >= 0.f && d.arms < 1.f && d.legs >= 0.f &&
				d.legs < 1.f ) )
			return false;
	}
	return true;
}() );
constexpr ActionDemand demand( const Resource<resources::CombatAction::Data>& profile, Command either = {},
							   Command hitA = {}, Command hitB = {} ) {
	const auto& d = profile.data;
	return { d.cost, d.arms, d.legs, either, hitA, hitB };
}
constexpr ActionDemand actionDemand( Command move ) {
	using enum Command;
	switch ( move ) {
		case Cut:
			return demand( resources::CombatAction::Cut, BackCut, Sweep, Point );
		case BackCut:
			return demand( resources::CombatAction::BackCut, Cut, Lunge, Point );
		case Sweep:
			return demand( resources::CombatAction::Sweep, None, BackCut, Point );
		case Lunge:
			return demand( resources::CombatAction::Lunge, None, Cut, Sweep );
		case Point:
			return demand( resources::CombatAction::Point, Cut, BackCut, Lunge );
		case Return:
			return demand( resources::CombatAction::Return );
		case HighReturn:
			return demand( resources::CombatAction::HighReturn );
		case SideReturn:
			return demand( resources::CombatAction::SideReturn );
		case None:
			return {};
	}
	return {};
}

// Only the accepting caller passes this value to FExertion::Action once.
constexpr float actionCost( Command move ) {
	return actionDemand( move ).cost;
}

constexpr bool ready( Command move, float reserve, float form, float arms, float legs ) {
	const auto need = actionDemand( move );
	// F retains its exact inclusive threshold. Other actions require the
	// pre-discount burst debit plus the same headroom as F.
	const float minimum = move == Command::Return ? .052f : .06f * need.cost + .0016f;
	return need.cost > 0.f && reserve >= minimum && reserve <= 1.f && form > .28f && form <= 1.f &&
		   arms > need.arms && arms <= 1.f && ( returning( move ) || ( legs > need.legs && legs <= 1.f ) );
}

// The callback is Rig's PathCapacity. Do not apply local loss or central
// drive again. A missing or invalid path must never look like a fresh limb.
inline float bilateral( const auto& pathCapacity, int first, int second, int third ) {
	float weakest = 1.f;
	for ( int group : { first, second, third } ) {
		if ( group < 0 || group > std::numeric_limits<int>::max() / 2 )
			return 0.f;
		for ( int side = 0; side < 2; ++side ) {
			const float value = pathCapacity( 2 * group + side );
			if ( !( value >= 0.f && value <= 1.f ) )
				return 0.f;
			weakest = std::min( weakest, value );
		}
	}
	return weakest;
}

// An edge in the recovery tail may request one continuation. A miss allows
// only the neutral continuation, and a committed action must first connect.
constexpr bool canLink( Command from, Command edge, LinkResult result ) {
	if ( !directed( from ) || !directed( edge ) )
		return false;
	const auto rule = actionDemand( from );
	if ( result == LinkResult::Miss )
		return edge == rule.either;
	return result == LinkResult::Hit && ( edge == rule.either || edge == rule.hitA || edge == rule.hitB );
}
} // namespace orra::combat
