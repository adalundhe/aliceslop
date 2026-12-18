#pragma once
#include "Game/Combat/Contact.hpp"
#include "Game/City/VariationEffects.hpp"
#include "Game/Physics/Transfer.hpp"
#include "Game/Physics/Driven.hpp"
#include "Game/Characters/Nell/RigComponents.hpp"
#include "Game/Characters/Nell/PlayerComponents.hpp"

#include <algorithm>
#include <span>
#include <vector>

namespace orra {
// Entry points in the cast and procession retain their save-file address.
// A different object reusing a registry slot must never inherit its effects.
class Residency {
	struct Presence {
		uint32_t instance;
		Entity entity;
	};
	std::vector<Presence> live, next;
	physics::DriveBindings drivers;

public:
	void initialize( Registry& world, Entity& player, Entity& camera ) {
		if ( world.alive( player ) && world.alive( camera ) )
			return;
		if ( player || camera )
			throw std::logic_error( "lost primary entity" );
		constexpr size_t capacity = 48;
		world.reserve( capacity );
		world.reserve<impact::ContactBody>( capacity );
		world.reserve<Placement>( capacity );
		world.reserve<impact::Protection>( capacity );
		world.reserve<physics::ReceiverChart>( capacity );
		world.reserve<physics::ParticleSource>( capacity );
		world.reserve<physics::light_transfer::Sink>( capacity );
		world.reserve<physics::Driven>( capacity );
		world.reserve<physics::PassageObserver>( capacity );
		live.reserve( capacity );
		next.reserve( capacity );
		player = world.create();
		if ( !world.bind( impact::nell, player ) )
			throw std::logic_error( "duplicate player" );
		impact::attachContact( world, player, impact::nell );
		physics::attachCharacter( world, player, impact::nell );
		drivers.attach( world, player, impact::nell, physics::patterns::Receiver );
		attachPerformance( world, player );
		camera = world.create();
		::orra::player::compose( world, player, camera );
	}

	// Called when publishing the new resident set, before physics observes
	// it. Stable population and ordering cost a contiguous ID comparison.
	// No transform polling, per-component callbacks or scans of static tiles.
	template <class Residents, class Creatures>
	void publish( Registry& world, const Residents& residents, const Creatures& creatures ) {
		auto ids = [&]( auto&& visit ) {
			for ( const auto& a : residents.visible )
				visit( a.instance, a.action );
			for ( const auto& a : creatures.visible )
				visit( a.instance, a.action );
			if ( auto* a = residents.afterimage() )
				visit( a->actor.instance, a->actor.action );
			if ( auto* a = creatures.afterimage() )
				visit( a->actor.instance, a->actor.action );
		};
		size_t i = 0;
		bool unchanged = true;
		ids( [&]( uint32_t id, int ) {
			unchanged &= i < live.size() && live[i].instance == id;
			++i;
		} );
		if ( unchanged && i == live.size() )
			return;
		next.clear();
		ids( [&]( uint32_t id, int motion ) {
			if ( !id || id == impact::nell )
				throw std::logic_error( "invalid resident address" );
			auto e = world.resolve( id );
			if ( !e ) {
				e = world.create();
				if ( !world.bind( id, e ) )
					throw std::logic_error( "resident address collision" );
				impact::attachContact( world, e, id );
				// The authored city uses seed zero, just as on the player.
				// Motion, visibility and ephemeral registry slots never
				// enter the resident's persistent placement identity.
				constexpr uint64_t resident = 0x7265736964656e74ULL;
				if ( !world.attach( e, Placement{ 0, id, resident } ) )
					throw std::logic_error( "duplicate contact placement" );
				physics::attachCharacter( world, e, id );
				drivers.attach( world, e, id, physics::contactPattern( motion ) );
			}
			if ( !world.get<impact::ContactBody>( e ) )
				throw std::logic_error( "missing resident contact component" );
			next.push_back( { id, e } );
		} );
		for ( auto& old : live ) {
			const auto present = [&]( const Presence& p ) { return p.entity == old.entity; };
			if ( std::none_of( next.begin(), next.end(), present ) && !world.destroy( old.entity ) )
				throw std::logic_error( "invalid resident lifetime" );
		}
		live.swap( next );
	}
};
} // namespace orra
