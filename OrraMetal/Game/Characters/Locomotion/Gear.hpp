#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Graphs/Generated/CarryChange.hpp"
#include "Resources/Generated/NellFitting.hpp"
#include <cmath>
#include <stdexcept>

namespace orra::player {
// A single socket changes owner. The hand and the costume never draw
// two copies of the object or switch the skeletal wrist to a belt bone.
struct Gear {
	using Weights = graph::CarryChange::Outputs;
	Weights pose{ 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 };
	unsigned age = 0, duration = 0;
	bool onBelt = false;
	bool busy() const { return duration != 0; }
	bool stowed() const { return onBelt; }
	bool drawing() const { return busy() && onBelt; }
	bool ready() const { return !onBelt && !busy(); }
	unsigned freeHands() const { return busy() ? 0u : onBelt ? 3u : 1u; }
	float phase() const { return busy() ? float( age ) / duration : 0.f; }
	const Weights& sample() const { return pose; }
	void visit( const auto& add ) const {
		add( age );
		add( duration );
		add( onBelt );
		for ( float value :
			  { pose.aim, pose.turn, pose.settle, pose.carry, pose.dock, pose.grip, pose.load, pose.balance,
				pose.neck, pose.align, pose.trail, pose.find, pose.attend, pose.leave } )
			add( value );
	}
};
struct Fitting;
struct ChangeCarry {
	using Receivers = Components<Fitting>;
	using Reply = Instance<resources::NellFitting::Data, Gear>;
	enum class Error { BadProfile, BadState, BadSupport };
	struct Services {
		float speedCmps, arm, core;
	};
	bool tap, allowed, cut;
	Reply initial() const { return { &resources::NellFitting::Sash }; }
};
struct Fitting {
	ChangeCarry::Reply item{ &resources::NellFitting::Sash };
	auto receive( const ChangeCarry& input, const ChangeCarry::Reply& ) const {
		using E = ChangeCarry::Error;
		using R = ChangeCarry::Reply;
		using Need = ChangeCarry::Services;
		using Outcome = fx::Result<R, E>;
		return fx::defer<R, E, Need>( [input, current = item]( const Need& support ) -> Outcome {
			auto next = current;
			auto& g = next.state;
			auto& p = next.base->data;
			if ( p.duration < 2 || p.duration > 480 ||
				 !( p.minArm > 0.f && p.minArm <= 1.f && p.minCore > 0.f && p.minCore <= 1.f &&
					p.exitCmps > 0.f && std::isfinite( p.exitCmps ) ) )
				return Outcome::failure( E::BadProfile );
			if ( g.age > g.duration || ( g.duration && g.duration != p.duration ) )
				return Outcome::failure( E::BadState );
			if ( input.cut ) {
				// At a station discontinuity keep the owner that already took
				// the load. No progress, effort or attachment is replayed.
				g.onBelt = g.pose.dock >= .5f;
				g.age = g.duration = 0;
			} else {
				if ( !g.busy() && input.tap && input.allowed ) {
					if ( !( support.speedCmps >= 0 && std::isfinite( support.speedCmps ) && support.arm >= 0 &&
							support.arm <= 1 && support.core >= 0 && support.core <= 1 ) )
						return Outcome::failure( E::BadSupport );
					if ( support.speedCmps <= p.exitCmps && support.arm >= p.minArm &&
						 support.core >= p.minCore )
						g.duration = p.duration;
				}
				if ( g.busy() && ++g.age == g.duration ) {
					g.onBelt = !g.onBelt;
					g.age = g.duration = 0;
				}
			}
			g.pose = graph::CarryChange::evaluate( { g.phase(), g.stowed() } );
			return Outcome::success( next );
		} );
	}
};
inline Gear changeCarry( Registry& world, Entity subject, ChangeCarry event, ChangeCarry::Services support ) {
	auto result = subject.send( event ).run( { world, support } );
	if ( !result )
		throw std::logic_error( "Carry change rejected the fitting, state or support" );
	if ( !world.replace( subject, Fitting{ result.value() } ) )
		throw std::logic_error( "Lost costume fitting during carry change" );
	return result.value().state;
}
} // namespace orra::player
