#include "Game/Combat/Exchange.hpp"
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
using namespace orra;
using namespace orra::impact;
void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident reuse line " + std::to_string( p.line() ) );
}
void moveLedger( bool assign ) {
	Registry world;
	ContactBook book;
	Cases source, control;
	Record low;
	low.vitals.life = 8200;
	source.open( 3, {} ).wounds = Injuries( low );
	source.advance( SimulationTick, []( uint32_t, combat::AnchorResponse& ) { check( false ); }, book, &world,
					{}, {}, {} );
	const auto prior = source.digest();
	check( source.size() == 1 && !source.pending() && prior );
	std::optional<Cases> saved;
	if ( assign )
		saved.emplace() = std::move( source );
	else
		saved.emplace( std::move( source ) );
	check( saved->digest() == prior && saved->get( 3 ).vitals().life == 8200 );
	// Reuse the moved-from object as a new ledger, as for Registry.
	check( !source.size() && !source.pending() );
	source.open( 5, {} ).wounds = Injuries( low );
	control.open( 5, {} ).wounds = Injuries( low );
	check( source.get( 5 ).snapshot() == control.get( 5 ).snapshot() && source.digest() == control.digest() );
	check( saved->digest() == prior && !saved->get( 5 ).active() );
}

Entity admit( Registry& world, uint32_t actor ) {
	const auto entity = world.create();
	check( world.bind( actor, entity ) );
	attachContact( world, entity, actor );
	return entity;
}
void borrow() {
	Registry a, b;
	Exchange source, destination;
	std::optional<Exchange> snapshot;
	const auto inA = admit( a, 13 );
	admit( b, 7 );
	const auto inB = admit( b, 13 );
	check( inA != inB );
	{
		const auto active = source.bind( &a );
		snapshot.emplace( source );
		const auto other = destination.bind( &b );
		destination = source;
		destination.select( 13 );
		check( destination.recipientOf( 13 ) == inB );
		source.select( 13 );
		check( source.recipientOf( 13 ) == inA );
	}
	// Keep both worlds alive. Detect the leak without dereferencing
	// a dangling pointer or relying on address reuse.
	snapshot->select( 13 );
	check( !snapshot->recipientOf( 13 ) );
	admit( a, 19 );
	source.select( 19 );
	destination.select( 19 );
	check( !source.recipientOf( 19 ) && !destination.recipientOf( 19 ) );
}
} // namespace

int main() {
	moveLedger( false );
	moveLedger( true );
	borrow();
}
