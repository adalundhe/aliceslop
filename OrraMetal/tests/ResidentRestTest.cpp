#include "Game/Combat/Exchange.hpp"
#include <cstdio>
#include <source_location>
#include <string>

using namespace orra;
using namespace orra::impact;
namespace {
void check( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident rest line " + std::to_string( line.line() ) );
}
struct Fixture {
	Registry world;
	ContactBook book;
	Cases cases;
	Entity add( uint32_t id, const Record& seed ) {
		auto owner = world.create();
		check( world.bind( id, owner ) );
		attachContact( world, owner, id );
		cases.open( id, owner ).wounds = Injuries( seed );
		return owner;
	}
	uint32_t life( uint32_t id ) const { return cases.get( id ).vitals().life; }
	void step( float dt, ResidentActivity sample, const Batch& deliveries = {}, const Events& impacts = {} ) {
		cases.advance(
			dt,
			[&]( uint32_t id, combat::AnchorResponse& root ) {
				root.kick( impacts, id, { 30.f, 75.f }, {}, 20.f );
				root.advance( dt, []( V3, V3 to, float ) { return to; } );
			},
			book, &world, sample, deliveries, impacts );
	}
};
void transitions() {
	Record seed;
	seed.vitals.life = 8000;
	Fixture f;
	const auto first = f.add( 1, seed );
	f.add( 2, seed );
	f.step( 1, { 1 } );
	check( !f.cases.get( 1 ).awake() && f.life( 1 ) == 8000 && f.life( 2 ) == 8360 );
	f.step( 1, { 1, 2, true } );
	check( f.life( 1 ) == 8000 && f.life( 2 ) == 8360 );
	f.step( 1.f / 240.f, {} );
	f.step( 1, { 1 } );
	check( f.cases.get( 1 ).snapshot().residual == 32768 && f.life( 1 ) == 8000 );
	f.step( 1.f / 240.f, {} );
	check( f.life( 1 ) == 8003 );
	f.step( 1, { .unsupported = 1 } );
	check( !f.cases.get( 1 ).atRest() && f.life( 1 ) == 8003 && f.world.resolve( 1 ) == first );
	f.step( 1.f / 120.f, {} );
	check( f.cases.get( 1 ).atRest() && f.life( 1 ) == 8006 );
	const auto stale = first.send( RestRequest{ 1, { true, false, false, false, false, false, false } } );
	check( f.world.destroy( first ) );
	f.step( 1, {} );
	check( !f.world.resolve( 1 ) && !f.cases.get( 1 ).atRest() && f.life( 1 ) == 8006 );
	const auto next = f.world.create();
	check( next != first && f.world.bind( 1, next ) );
	f.step( 1, {} );
	check( !f.cases.get( 1 ).atRest() && f.life( 1 ) == 8006 );
	attachContact( f.world, next, 1 );
	check( !stale.run( Context<ContactServices>{ f.world, { f.cases.get( 1 ) } } ) );
	f.step( 1, {} );
	check( f.cases.get( 1 ).atRest() && f.life( 1 ) == 8366 );
}
void clocks() {
	Fixture f;
	Record a, b;
	a.vitals.lose( 1000, combat::Effect::Poison, false );
	b.vitals.lose( combat::Vitality::full, combat::Effect::Poison, false );
	f.add( 3, a );
	f.add( 4, b );
	for ( unsigned i = 5; i < 15; ++i )
		f.add( i, a );
	check( f.world.destroy( f.world.resolve( 14 ) ) );
	f.step( 6, { 3, 4 } );
	check( f.life( 3 ) == 7560 && f.life( 4 ) == 0 );
	f.step( 1, { 3, 4 } );
	check( f.life( 3 ) == 7560 && f.life( 4 ) == 3 );
	check( f.life( 14 ) == 7560 && !f.cases.get( 14 ).vitals().affected( combat::Effect::Poison ) );
	for ( unsigned i = 5; i < 14; ++i )
		check( f.life( i ) == 7920 && !f.cases.get( i ).vitals().affected( combat::Effect::Poison ) );
}
void reaction() {
	Fixture f;
	Record seed;
	seed.vitals.life = 8000;
	seed.parts[0].shock = .4f;
	seed.parts[0].stain = .3f;
	f.add( 5, seed );
	f.step( 1, {} );
	check( f.life( 5 ) == 8000 && !f.cases.get( 5 ).reacting() );
	f.step( SimulationTick, {} );
	check( f.life( 5 ) == 8003 && f.cases.get( 5 ).part( 0 ).stain > 0.f );
	Injuries other;
	Events impacts;
	Hit h{ 1,
		   nell,
		   5,
		   { impact::Object::Stone, Action::Strike, 2, { 3, 3 } },
		   { {}, { 1, 0, 0 }, { 8, 0, 0 } },
		   { {}, { 1, 0, 0 }, 0 } };
	check( impacts.apply( other, h, { Medium::Iron, 10 } ) != nullptr );
	f.step( SimulationTick, {}, {}, impacts );
	check( f.life( 5 ) == 8003 && simd_length_squared( f.cases.offset( 5 ) ) > 0 );
	f.step( 5, {} );
	check( f.life( 5 ) == 8003 && simd_length_squared( f.cases.offset( 5 ) ) == 0 );
	std::swap( h.source, h.recipient );
	Batch incoming;
	incoming.add( h );
	f.step( 1, {}, incoming );
	check( f.life( 5 ) == 8003 );
	incoming.records[0].shape.delivery = impact::Delivery::Spell;
	f.step( 1, {}, incoming );
	check( f.life( 5 ) == 8363 );
}
// A selected address with no stroke or connected contact can be quiet.
void selected() {
	Exchange exchange;
	Receiver receiver;
	for ( auto& m : receiver.frame )
		m = matrix_identity_float4x4;
	receiver.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 114 }, 3.5f, anatomy::Carried );
	receiver.gloves.body.put( applause::Receipt::Trunk, V3{ 0, 0, 114 }, 7.f, anatomy::Thorax );
	exchange.select( 77 );
	for ( int i = 0; i < 2; ++i )
		exchange.begin( receiver, {}, SimulationTick );
	Crossing at;
	exchange.gather( at, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 );
	check( at.arrived() && exchange.commit( receiver, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } },
											at, { {}, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, false ) );
	const auto life = exchange.injuries( 77 ).vitals().life;
	check( life && life < combat::Vitality::full );
	exchange.begin( receiver, {}, 5.f );
	check( exchange.injuries( 77 ).vitals().life == life && !exchange.injuries( 77 ).atRest() );
	exchange.begin( receiver, {}, 1.f );
	check( exchange.injuries( 77 ).vitals().life > life && exchange.injuries( 77 ).atRest() );
}
} // namespace
int main() {
	transitions();
	clocks();
	reaction();
	selected();
	std::puts( "Resident rest passed activity, streaming, clocks, reactions and selection" );
}
