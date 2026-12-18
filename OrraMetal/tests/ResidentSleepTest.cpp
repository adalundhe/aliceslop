#include "Game/Combat/Cases.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
#include <string>
#include <source_location>
using namespace orra;
using namespace orra::impact;
namespace {
void check( bool pass, std::source_location src = std::source_location::current() ) {
	if ( !pass )
		throw std::logic_error( "Resident sleep line " + std::to_string( src.line() ) );
}
void dormant() {
	Registry world;
	ContactBook book;
	Cases cases;
	std::vector<uint32_t> order;
	auto expected = [&]() {
		uint64_t key = order.size();
		const combat::AnchorResponse empty;
		check( cases.size() == order.size() );
		if ( order.size() <= 32 ) {
			for ( auto id : order )
				key = std::rotl( key, 7 ) ^ cases.get( id ).digest() ^ id ^ std::rotl( empty.digest(), 31 );
			check( cases.digest() == key );
		} else {
			// Full hot reference has no parked terms, no swap removals.
			Cases reference;
			for ( auto id : order )
				reference.open( id, {} ).wounds = cases.get( id );
			check( cases.digest() == reference.digest() );
		}
	};
	auto publish = [&]( float dt ) {
		cases.advance( dt, []( uint32_t, combat::AnchorResponse& ) { check( false ); }, book, &world, {}, {},
					   {} );
		expected();
	};
	for ( uint32_t id = 1; id <= 769; ++id ) {
		auto e = world.create();
		check( world.bind( id, e ) );
		attachContact( world, e, id );
		Record injury;
		auto& part = injury.parts[id % 16];
		part.integrityLoss = .1f + .001f * float( id % 10 );
		part.inhibition = .69f * part.integrityLoss;
		if ( id % 2 )
			injury.vitals.life = 8500;
		cases.prepare( id );
		check( cases.room( id ) );
		cases.open( id, e ).wounds = Injuries( injury );
		order.push_back( id );
		check( world.destroy( e ) );
	}
	expected();
	publish( SimulationTick );
	check( !cases.pending() && cases.size() == 769 );
	const auto stable = cases.digest();
	for ( int t = 0; t < 5000; ++t )
		cases.advance( SimulationTick, []( uint32_t, auto& ) { check( false ); }, book, &world, {}, {}, {} );
	check( !cases.pending() && cases.digest() == stable );
	// Two different worlds with the same handles and the same number of
	// edits cannot share a stale negative routing decision.
	auto a = world, b = world;
	auto one = a.create(), other = b.create();
	check( one == other && a.bind( 1, one ) && b.bind( 7, other ) );
	attachContact( a, one, 1 );
	attachContact( b, other, 7 );
	world = std::move( a );
	publish( SimulationTick );
	check( cases.pending() == 1 && cases.get( 1 ).vitals().life == 8503 &&
		   cases.get( 7 ).vitals().life == 8500 );
	world = std::move( b );
	publish( SimulationTick );
	check( cases.pending() == 1 && cases.get( 1 ).vitals().life == 8503 &&
		   cases.get( 7 ).vitals().life == 8503 );
	auto frozen = cases;
	const auto old = frozen.digest();
	const auto newcomer = world.create();
	check( world.bind( 191, newcomer ) );
	publish( 1.f );
	check( cases.pending() == 1 && cases.get( 191 ).vitals().life == 8500 );
	attachContact( world, newcomer, 191 );
	publish( SimulationTick );
	check( cases.pending() == 2 && cases.get( 191 ).vitals().life == 8503 );
	check( world.remove<ContactBody>( newcomer ) );
	publish( 1.f );
	check( cases.pending() == 1 && !cases.get( 191 ).atRest() );
	publish( 8.f );
	check( !cases.pending() && cases.get( 7 ).vitals().life == combat::Vitality::full );
	check( frozen.digest() == old && frozen.get( 7 ).vitals().life == 8503 );
	for ( size_t i = 0; i < 720; ++i ) {
		const auto n = ( 79u * i + 415 ) % order.size();
		cases.dismiss( order[n] );
		order[n] = order.back();
		order.pop_back();
		expected();
	}
	check( !cases.pending() );
	while ( !order.empty() ) {
		cases.dismiss( order.back() );
		order.pop_back();
	}
	expected();
}
} // namespace
int main() {
	dormant();
	std::puts( "769 stable addresses. 5000 idle steps without a scheduled row. Rebind, late attachment, "
			   "divergent copies and rolling digests passed." );
}
