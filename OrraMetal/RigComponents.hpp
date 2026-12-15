#pragma once
#include "Traverse.hpp"
#include "Injuries.hpp"
#include "VariationEffects.hpp"
#include "FacialContact.hpp"
#include "CombatMotion.hpp"
#include "Combat/Evasion.hpp"
#include "Physics/Support.hpp"

namespace orra {
inline void attachPerformance( Registry& world, Entity dancer ) {
	// The player has one authored identity across streaming, recovery and
	// all presentation modes. Part identifiers subdivide this placement.
	if ( !world.attach( dancer, Placement{ 0, impact::nell, 0x4e656c6cULL } ) )
		throw std::logic_error( "Missing or duplicate player placement" );
	if ( !world.attach( dancer, TraversalComponent{} ) || !world.attach( dancer, combat::Repertoire{} ) )
		throw std::logic_error( "Missing or duplicate performance component" );
	attachFacialContact( world, dancer );
	combat::attachEvasion( world, dancer );
	physics::attachSupport( world, dancer );
}
} // namespace orra
