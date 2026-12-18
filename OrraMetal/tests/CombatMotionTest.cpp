#include "Game/Combat/CombatPose.hpp"
#include <cassert>
#include <cstdio>
#include <limits>

namespace {
using namespace orra;
using namespace orra::combat;
using enum Command;
constexpr Admission fresh{ true, true, true, 0, 1, 1, 1, 1 };

void authoring() {
	MotionLimits limits;
	for ( const auto& slot : resources::NellMotion::all ) {
		assert( resources::NellMotion::find( slot.uuid ) == &slot && limits.permits( slot.data ) );
		for ( int mode = 0; mode < 15; ++mode ) {
			auto raw = slot.data;
			switch ( mode ) {
				case 0:
					raw.focusLagTicks = 9;
					break;
				case 1:
					// Reject a degenerate travel direction and a planted
					// phrase trying to translate through a closed sole.
					raw.plantCm.x = 14;
					raw.plantCm.y = 0;
					break;
				case 2:
					raw.crossLeftCm.z = 400;
					break;
				case 3:
					raw.overshootCentreCm.z = -2;
					break;
				case 4:
					raw.collectRibsDeg.x = std::numeric_limits<float>::quiet_NaN();
					break;
				case 5:
					raw.prepareFocus = {};
					break;
				case 6:
					raw.crossFocus = -raw.crossFocus;
					break;
				case 7:
					raw.plantCm.z = 2;
					break;
				case 8:
					raw.openDeg = raw.openDeg == 0 ? 1.f : -raw.openDeg;
					break;
				case 10:
					raw.swingCm = -1;
					break;
				case 11:
					raw.swingCm = raw.swingCm > 0 ? 0 : 3;
					break;
				case 12:
					raw.rockDeg = 14.1f;
					break;
				case 13:
					raw.freeReach = 1.01f;
					break;
				case 14:
					raw.freeReach = std::numeric_limits<float>::quiet_NaN();
					break;
				case 9:
					raw.pelvisLeadTicks = 15;
					break;
			}
			assert( !limits.permits( raw ) );
		}
	}
}
void binding() {
	Registry world;
	const Entity player = world.create();
	assert( world.bind( impact::nell, player ) );
	const auto plan = player.send( BindPhrase{ Lunge } );
	const auto read = [&] { return plan.run( Context<MotionLimits>{ world, {} } ); };
	const auto naked = read();
	assert( !naked && std::get<Delivery>( naked.error() ) == Delivery::Unhandled );
	auto gate = fresh;
	gate.entities = &world;
	Sequence absent;
	auto throws = [&] {
		try {
			absent.step( {}, Lunge, gate );
		} catch ( const std::logic_error& ) {
			return true;
		}
		return false;
	};
	assert( throws() && !absent.active() && !absent.stroke );
	Repertoire repertoire;
	const auto slot = unsigned( Lunge ) - 1;
	const auto plain = repertoire.selections[slot];
	repertoire.selections[slot] = {};
	assert( world.attach( player, repertoire ) );
	const auto missing = read();
	assert( !missing && std::get<MotionFault>( missing.error() ) == MotionFault::Missing );
	assert( throws() && !absent.active() && !absent.stroke );
	// An unavailable asset must not break unrelated commands or denial.
	auto refused = gate;
	refused.legs = 0;
	Sequence tired;
	assert( !tired.step( {}, Lunge, refused ) && !tired.performance );
	Sequence crossing;
	assert( crossing.step( {}, HighReturn, gate ) > 0 && !crossing.performance );
	repertoire.selections[slot] = plain;
	assert( world.replace( player, repertoire ) );
	const auto shortChain = plan.run( Context<MotionLimits>{ world, { 21.f } } );
	assert( !shortChain && std::get<MotionFault>( shortChain.error() ) == MotionFault::OutsideRange );
	const auto original = read();
	assert( original && original.value()->uuid == plain );
	Sequence active;
	assert( active.step( {}, Lunge, gate ) == actionCost( Lunge ) );
	auto copy = active;
	assert( active.performance->base == original.value() );
	repertoire.selections[slot] = resources::NellMotion::Point.uuid;
	assert( world.replace( player, repertoire ) );
	Sequence other;
	assert( other.step( {}, Lunge, gate ) == actionCost( Lunge ) );
	assert( other.performance->base == &resources::NellMotion::Point );
	assert( active.performance->base->uuid == plain && copy.performance->base == active.performance->base );
	// Resource selection changes travel, never the eligibility policy.
	assert( other.trajectory().plantCm.x != active.trajectory().plantCm.x );
	assert( world.destroy( player ) );
	const auto stale = read();
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
	for ( int i = 2; i <= combat::plan( Lunge ).end; ++i ) {
		Perception cue{};
		if ( i == combat::plan( Lunge ).open + 1 )
			cue.landedStroke = active.stroke;
		active.step( cue, None, gate );
		other.step( {}, None, gate );
		copy.step( {}, None, gate );
		assert( active.sample().active() == other.sample().active() );
		if ( active.active() && i > combat::plan( Lunge ).open )
			assert( active.performance->state.landed && !copy.performance->state.landed );
	}
	assert( !active.performance && !copy.performance && !other.performance );
}
} // namespace
int main() {
	authoring();
	binding();
	std::puts( "Motion UUIDs, limits, actor routing, snapshot ownership and receipt passed." );
}
