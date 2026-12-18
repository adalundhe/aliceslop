#pragma once
#include "Game/Characters/Locomotion/Traverse.hpp"
#include "Game/Combat/Injuries.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Characters/Nell/FacialContact.hpp"
#include "Game/Combat/CombContact.hpp"
#include "Game/Characters/Locomotion/Gear.hpp"
#include "Game/Characters/Locomotion/FloorCourse.hpp"
#include "Game/Combat/CombatMotion.hpp"
#include "Game/Combat/Evasion.hpp"
#include "Game/Physics/Support.hpp"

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
