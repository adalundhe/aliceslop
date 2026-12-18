#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Graphs/Generated/EvasionLoad.hpp"
#include "Game/Combat/Injuries.hpp"
#include "OrraExertion.h"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Resources/Generated/CombatEvasion.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <stdexcept>

namespace orra::combat {
// Only an input edge asks for admission. The motion owner handles the
// trajectory, support changes and the final recovery in this same interval.
// A successful decision never grants immunity or changes a contact.
enum class EvasionStyle : uint8_t { None, Step, Roll };
struct EvasionGate {
	bool free, supported, gearReady, parry, combatBusy;
	float legs, core, arms;
};
using EvasionProfile = Resource<resources::CombatEvasion::Data>;
struct Evasion {
	const EvasionStyle style{};
	const unsigned duration{};
	const Orra::FExertion effort{};
	const EvasionProfile* const profile{};
	bool accepted() const { return style != EvasionStyle::None; }
};
constexpr bool evasionEdge( PlayerIntent input ) {
	return input.tap( ActionKey::Step ) || input.tap( ActionKey::Roll );
}

constexpr bool validEvasion( const resources::CombatEvasion::Data& p ) {
	const auto floor = []( float x ) { return x > 0.f && x < 1.f; };
	return p.duration > 1 && p.duration <= 2u * SimulationHz && floor( p.legFloor ) && floor( p.coreFloor ) &&
		   floor( p.form ) && ( p.roll ? floor( p.armFloor ) : p.armFloor == 0.f );
}
static_assert( SimulationHz == 120 && [] {
	for ( const auto& profile : resources::CombatEvasion::all )
		if ( !validEvasion( profile.data ) )
			return false;
	return true;
}() );

struct Footwork;
enum class EvasionFault : uint8_t { Malformed, Missing, InvalidProfile };
struct Evade {
	using Receivers = Components<Footwork>;
	using Reply = Evasion;
	using Error = EvasionFault;
	struct Services {
		const Orra::FExertion& effort;
	};
	const PlayerIntent input;
	const EvasionGate gate;
	Reply initial() const { return {}; }
};

struct Footwork {
	Uuid step = resources::CombatEvasion::ShortStep.uuid;
	Uuid roll = resources::CombatEvasion::ShoulderRoll.uuid;

	auto receive( const Evade& edge, const Evasion& ) const {
		// Choose one requested action before looking at the budget. A refused
		// roll must never buy a step. Holding either key cannot start another.
		const bool rolling = !edge.input.tap( ActionKey::Step );
		const auto id = rolling ? roll : step;
		return fx::defer<Evasion, EvasionFault, Evade::Services>( [edge, rolling,
																   id]( const Evade::Services& services ) {
			using R = fx::Result<Evasion, EvasionFault>;
			const auto& gate = edge.gate;
			const auto& before = services.effort;
			const auto input = edge.input;
			const auto unit = []( float v ) { return v >= 0.f && v <= 1.f; };
			const auto decline = [&] { return R::success( { EvasionStyle::None, 0, before } ); };
			if ( !input.valid() )
				return R::failure( EvasionFault::Malformed );
			if ( !evasionEdge( input ) || !gate.free || !gate.supported || !gate.gearReady || gate.parry ||
				 gate.combatBusy || input.tap( ActionKey::GuardLeft ) || input.tap( ActionKey::GuardRight ) ||
				 input.tap( ActionKey::Traverse ) || input.tap( ActionKey::Stow ) )
				return decline();
			const auto* profile = resources::CombatEvasion::find( id );
			if ( !profile )
				return R::failure( EvasionFault::Missing );
			const auto& p = profile->data;
			if ( p.roll != rolling || !validEvasion( p ) )
				return R::failure( EvasionFault::InvalidProfile );
			const float drive = before.CentralDrive();
			if ( !unit( gate.legs ) || !unit( gate.core ) || !unit( gate.arms ) || !unit( before.Form ) ||
				 !unit( drive ) || !unit( before.Burst ) || !unit( before.BurstDebt ) ||
				 !unit( before.Rhythm ) )
				return decline();
			const auto load =
				graph::EvasionLoad::evaluate( { before.Form, p.form, gate.legs, p.legFloor, gate.core,
												p.coreFloor, gate.arms, p.armFloor, drive, rolling } );
			if ( !load.admit )
				return decline();
			// Roll() prices rhythm and checks debt in the shared exertion
			// model. StepTransfer() loads the supporting leg without a burst.
			auto paid = before;
			if ( rolling ) {
				if ( !paid.Roll() )
					return decline();
			} else
				paid.StepTransfer();
			return R::success(
				{ rolling ? EvasionStyle::Roll : EvasionStyle::Step, p.duration, paid, profile } );
		} );
	}
};

inline void attachEvasion( Registry& world, Entity entity ) {
	if ( !world.attach( entity, Footwork{} ) )
		throw std::logic_error( "Missing or duplicate evasion component" );
}
inline const Registry& standaloneEvasion() {
	static const Registry local = [] {
		Registry r;
		const auto player = r.create();
		if ( !r.bind( impact::nell, player ) )
			throw std::logic_error( "Unbound evasion recipient" );
		attachEvasion( r, player );
		return r;
	}();
	return local;
}

// Submit once before traversal and root integration. Commit the reply's
// effort once if accepted. The motion owner suppresses new combat admission
// until this move releases support or completes its local recovery.
inline Evasion evade( PlayerIntent input, EvasionGate gate, const Orra::FExertion& effort,
					  const Registry* entities = nullptr ) {
	if ( !input.valid() )
		throw std::invalid_argument( "Invalid evasion input" );
	if ( !evasionEdge( input ) )
		return { EvasionStyle::None, 0, effort };
	const auto& world = entities ? *entities : standaloneEvasion();
	const auto result = world.resolve( impact::nell ).send( Evade{ input, gate } ).run( { world, { effort } } );
	if ( !result ) {
		if ( std::holds_alternative<orra::Delivery>( result.error() ) )
			throw std::logic_error( "Missing evasion recipient or component" );
		throw std::invalid_argument( "Invalid evasion profile or request" );
	}
	return result.value();
}
} // namespace orra::combat
