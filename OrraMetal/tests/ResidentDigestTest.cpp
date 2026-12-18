#include "Game/Combat/Cases.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident digest line " + std::to_string( p.line() ) );
}
void step( Cases& cases, const Registry& world, ContactBook& book ) {
	cases.advance( SimulationTick, []( uint32_t, combat::AnchorResponse& ) { check( false ); }, book, &world,
				   {}, {}, {} );
}
Record permanent( float loss ) {
	Record r;
	r.parts[0].integrityLoss = loss;
	r.parts[0].inhibition = .69f * loss;
	return r;
}

// Restore exactly the same names and handles, changing only the order
// in which receiving components were attached. The optional fifth
// expires on the same interval and moves into the first retired slot.
uint64_t simultaneous( bool reverse, bool tail ) {
	Registry world;
	ContactBook book;
	Cases cases;
	const auto a = world.create(), b = world.create();
	check( world.bind( 1, a ) && world.bind( 2, b ) );
	Record low;
	low.vitals.life = combat::Vitality::full - 3;
	cases.open( 1, a ).wounds = Injuries( low );
	cases.open( 2, b ).wounds = Injuries( low );
	for ( auto id : { 3u, 4u } )
		cases.open( id, {} ).wounds = Injuries( permanent( .125f ) );
	if ( tail ) {
		const auto last = world.create();
		check( world.bind( 5, last ) );
		cases.open( 5, last ).wounds = Injuries( low );
	}
	step( cases, world, book );
	check( !cases.pending() && cases.size() == ( tail ? 5u : 4u ) &&
		   cases.get( 1 ).vitals().life == low.vitals.life && cases.get( 2 ).vitals().life == low.vitals.life );
	for ( auto id : { reverse ? 2u : 1u, reverse ? 1u : 2u } )
		attachContact( world, world.resolve( id ), id );
	if ( tail )
		attachContact( world, world.resolve( 5 ), 5 );
	step( cases, world, book );
	check( !cases.pending() && cases.size() == 2 && !cases.get( 1 ).active() && !cases.get( 2 ).active() );
	// The legacy scan rechecks an exchanged tail before advancing.
	Cases survivors;
	for ( auto id : { 4u, 3u } ) {
		check( cases.get( id ).snapshot() == permanent( .125f ) );
		survivors.open( id, {} ).wounds = Injuries( permanent( .125f ) );
	}
	step( survivors, world, book );
	check( cases.digest() == survivors.digest() );
	return cases.digest();
}

// Keep journal order and total wear identical. Only its owner changes.
uint64_t owner( uint32_t worn ) {
	Registry world;
	ContactBook book;
	Cases cases;
	for ( uint32_t id = 1; id <= 65; ++id )
		cases.open( id, {} ).wounds = Injuries( permanent( id == worn ? .25f : .125f ) );
	const auto before = cases.digest();
	step( cases, world, book );
	check( cases.size() == 65 && !cases.pending() && cases.get( worn ).part( 0 ).integrityLoss == .25f &&
		   cases.digest() == before );
	return cases.digest();
}
} // namespace

int main() {
	for ( auto tail : { false, true } )
		check( simultaneous( false, tail ) == simultaneous( true, tail ) );
	const auto one = owner( 1 );
	check( one != owner( 2 ) );
	check( one != owner( 65 ) );
}
