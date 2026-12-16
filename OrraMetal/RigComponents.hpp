#pragma once
#include "Traverse.hpp"
#include "Injuries.hpp"
#include "VariationEffects.hpp"
#include "FacialContact.hpp"
#include "CombContact.hpp"
#include "Gear.hpp"
#include "FloorCourse.hpp"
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
	if ( !world.attach( dancer, CombContact{} ) )
		throw std::logic_error( "Duplicate groom contact component" );

	if ( !world.attach( dancer, player::Footing{} ) )
		throw std::logic_error( "Missing or duplicate movement fitting" );
	if ( !world.attach( dancer, player::Fitting{} ) )
		throw std::logic_error( "Missing or duplicate costume fitting" );
	combat::attachEvasion( world, dancer );
	physics::attachSupport( world, dancer );
}
} // namespace orra
