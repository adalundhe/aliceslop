// Remote: what a client of the remote protocol is told of a registry's entities and their components. Nothing here
// serves: the catalog is read directly, as the server's handlers read it.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Remote/Inspect.hpp"

#include <cstdint>
#include <string>
#include <vector>

using namespace engine;

namespace {

// Components made up for the page, as the engine test makes them: how far a thing reaches, a tag, and one made from
// a shared record.
struct Reach {
	float cm = 0.f;
	uint32_t uses = 0;
};
struct Marked {};
struct Tint {
	float red = 0.f;
};
struct Made {
	const core::Resource<Tint>* base = nullptr;
	uint64_t serial = 0;
};

constexpr core::Resource<Tint> rust{ core::Uuid{ { 0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf0, 0x01, 0x23, 0x45,
												   0x67, 0x89, 0xab, 0xcd, 0xef } },
									 Tint{ .5f } };

// A registry of so many entities, of which every so many carries each component. The first slot has been destroyed
// and made again, so that it has had more than one life.
struct Population {
	uint32_t entities = 12;
	uint32_t reachEvery = 2, markedEvery = 3, madeEvery = 4;
	uint32_t firstSlotLives = 3;
	float reachCm = 120.456f;
};

// The id a client holds: a slot, and the life of it the id was given for.
struct Held {
	uint32_t index = 0, generation = 3;
};

// A described type as the catalog lists it, with the number of its fields in place of their schemas.
struct TypeSeen {
	std::string name, summary;
	int64_t count = 0;
	uint32_t fields = 0;
};

struct Seen {
	std::string id;
	uint32_t listedEntities = 0, markedEntities = 0;
	uint32_t namesRead = 0, componentsRead = 0;
	// What the client is told of the held entity, as the protocol writes it.
	std::string components;
	std::vector<TypeSeen> types;
};

void describe( remote::ComponentCatalog& catalog ) {
	namespace schema = remote::schema;
	catalog.add<Reach>( "Reach", "How far it reaches." )
		.field( "cm", schema::number( 0., 500., "Centimetres." ),
				[]( const Reach& part ) { return remote::rounded( part.cm, 100. ); } )
		.field( "uses", schema::integer( 0, 1000, "Times used." ), []( const Reach& part ) { return remote::Json( part.uses ); } );
	catalog.tag<Marked>( "Marked", "Set apart." );
	catalog.add<Made>( "Made", "Built from a tint." )
		.resource( "Tint", []( const Made& part ) { return part.base; } )
		.field( "serial", schema::wide( "Its serial." ), []( const Made& part ) { return remote::wide( part.serial ); } );
}

void attach( ecs::Registry& world, ecs::Entity entity, uint32_t index, const Population& in ) {
	if ( index % in.reachEvery == 0 )
		(void)world.attach( entity, Reach{ in.reachCm, index } );
	if ( index % in.markedEvery == 0 )
		(void)world.attach( entity, Marked{} );
	if ( index % in.madeEvery == 0 )
		(void)world.attach( entity, Made{ &rust, 18446744073709551615ull - index } );
}

const orra::bench::Bound inspect{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Remote/Inspect.hpp", "Entities and components as a remote client reads them" )
		.input<Population>()
		.input<Held>( "id" )
		.limit( "entities", 1, 4096 )
		.limit( "reachEvery", 1, 64 )
		.limit( "markedEvery", 1, 64 )
		.limit( "madeEvery", 1, 64 )
		.limit( "firstSlotLives", 1, 8 )
		.limit( "reachCm", 0., 500. )
		.limit( "id.index", 0, 4096 )
		.limit( "id.generation", 0, 10 )
		.answer( []( const Population& in, const Held& held ) {
			remote::ComponentCatalog catalog;
			describe( catalog );
			ecs::Registry world;
			for ( uint32_t index = 0; index < in.entities; ++index ) {
				const ecs::Entity made = world.create();
				attach( world, made, made.index, in );
			}
			// The first slot dies and is taken again at once, as the registry hands a freed slot on.
			for ( uint32_t life = 1; life < in.firstSlotLives; ++life ) {
				(void)world.destroy( ecs::Entity{ 0u, life } );
				const ecs::Entity again = world.create();
				attach( world, again, again.index, in );
			}
			const ecs::Entity asked{ held.index, held.generation };
			Seen out;
			out.id = remote::entityId( asked );
			out.listedEntities = uint32_t( catalog.entities( world ).size() );
			out.markedEntities = uint32_t( catalog.entities( world, catalog.find( "Marked" ) ).size() );
			out.namesRead = uint32_t( catalog.names( world, asked ).size() );
			const remote::Json components = catalog.components( world, asked );
			out.componentsRead = uint32_t( components.size() );
			out.components = components.text();
			const remote::Json described = catalog.describe( world );
			for ( const remote::Json& type : described.at( "types" ).items() )
				out.types.push_back( { std::string( type.at( "name" ).string() ), std::string( type.at( "summary" ).string() ),
									   type.at( "count" ).integer(), uint32_t( type.at( "fields" ).size() ) } );
			return out;
		} )
		.sweep( "id.generation", 0, 5 );
} };

} // namespace
