// A settled material mark must preserve its visible age and replacement
// priority without keeping its owner scheduled. Only public observations.
#include "Game/Combat/Cases.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <source_location>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
using namespace orra;
using namespace orra::impact;
constexpr uint32_t first = 19, second = 7;

void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident mark clock line " + std::to_string( p.line() ) );
}

Mark dent( float x, float age, float severity = .5f ) {
	return {
		{ { x, 0, 0 }, { 1, 0, 0 }, 0 }, Change::Dent, Medium::Iron, Debris::Spark, 1, 1, severity, age, 0 };
}
Record seed( float x, float age ) {
	Record r;
	r.parts[0].integrityLoss = .125f;
	r.parts[0].inhibition = .69f * r.parts[0].integrityLoss;
	r.surface[0] = dent( x, age );
	check( r.valid() && !r.parts[0].changing() );
	return r;
}
void expect( const Injuries& state, Record base, double elapsed ) {
	// Project elapsed game seconds in double and round once at the
	// public float boundary. Saturation preserves the permanent mark.
	for ( auto& mark : base.surface )
		if ( mark.active() )
			mark.age = float( std::min( 1800., double( mark.age ) + elapsed ) );
	const auto& visible = state.marks();
	check( std::equal( visible.begin(), visible.end(), base.surface.begin(), base.surface.end() ) );
	check( state.snapshot() == base );
}
struct Scene {
	Registry world;
	ContactBook book;
	Entity bind( uint32_t id ) {
		const auto e = world.create();
		check( world.bind( id, e ) );
		attachContact( world, e, id );
		return e;
	}
	void step( Cases& c, float dt, const Events& events = {} ) {
		unsigned responses = 0;
		c.advance(
			dt,
			[&]( uint32_t id, combat::AnchorResponse& ) {
				check( events.size() == 1 && events.begin()->hit.recipient == id );
				++responses;
			},
			book, &world, {}, {}, events );
		check( responses <= events.size() );
	}
};

void clocks() {
	Scene s;
	Cases c;
	const auto a = seed( 1, 1760.f ), b = seed( 2, 1792.f );
	c.open( first, s.bind( first ) ).wounds = Injuries( a );
	s.step( c, .25f );
	check( c.pending() == 0 );
	s.step( c, .125f );
	c.open( second, s.bind( second ) ).wounds = Injuries( b );
	s.step( c, .125f );
	check( c.pending() == 0 && c.size() == 2 );
	expect( c.get( first ), a, .5 );
	expect( c.get( second ), b, .125 );
	const auto frozen = c.digest();
	s.step( c, 0 );
	check( frozen == c.digest() && !c.pending() );

	// Power-of-two count gives exactly the same elapsed binary seconds
	// on both paths. Reading a sleeping row cannot restart its clock.
	constexpr unsigned count = 4096;
	constexpr float skip = count * SimulationTick;
	auto pieces = c;
	for ( unsigned i = 1; i <= count; ++i ) {
		s.step( pieces, SimulationTick );
		check( !pieces.pending() );
		if ( i % 127 == 0 ) {
			expect( pieces.get( first ), a, .5 + i * double( SimulationTick ) );
			expect( pieces.get( second ), b, .125 + i * double( SimulationTick ) );
		}
	}
	check( c.digest() == frozen );
	expect( c.get( first ), a, .5 );
	s.step( c, skip );
	expect( c.get( first ), a, .5 + skip );
	expect( c.get( second ), b, .125 + skip );
	check( c.digest() == pieces.digest() && !c.pending() );
	s.step( c, 60.f );
	expect( c.get( first ), a, 60.5 + skip );
	expect( pieces.get( first ), a, .5 + skip );
	const auto saturated = c.digest();
	s.step( c, 60.f );
	check( c.digest() == saturated && !c.pending() );
}

void ownership() {
	Scene s;
	Cases from;
	const auto a = seed( 1, 1799.f ), b = seed( 2, 11.f );
	from.open( first, {} ).wounds = Injuries( a );
	s.step( from, .25f );
	Cases moved( std::move( from ) );
	from.open( second, {} ).wounds = Injuries( b );
	s.step( from, 10.f );
	expect( moved.get( first ), a, .25 );
	std::swap( from, moved );
	s.step( from, .75f );
	expect( from.get( first ), a, 1. );
	expect( moved.get( second ), b, 10. );
	Cases copy;
	copy = moved;
	from = std::move( moved );
	s.step( from, 3.f );
	expect( from.get( second ), b, 13. );
	expect( copy.get( second ), b, 10. );
	// Dismiss an armed owner, then reuse its address across the old
	// deadline. Neither a replacement nor the other row may inherit it.
	from.open( first, {} ).wounds = Injuries( a );
	s.step( from, .25f );
	copy = from;
	from.dismiss( first );
	from.open( first, {} ).wounds = Injuries( b );
	s.step( from, 1.f );
	s.step( copy, 1.f );
	expect( from.get( first ), b, 1. );
	expect( copy.get( first ), a, 1.25 );
	expect( copy.get( second ), b, 14.25 );
	expect( from.get( second ), b, 14.25 );
	check( !copy.pending() && !from.pending() );
}

void standalone() {
	const auto a = seed( 9, 21.f );
	Injuries assigned;
	const auto saved = [&] {
		Scene s;
		Cases c;
		c.open( first, {} ).wounds = Injuries( a );
		s.step( c, .25f );
		s.step( c, 20.f );
		Injuries local = c.get( first );
		assigned = c.get( first );
		s.step( c, 1.f );
		expect( local, a, 20.25 );
		return local;
	}();
	expect( saved, a, 20.25 );
	expect( assigned, a, 20.25 );
	assigned.advance( .5f );
	expect( assigned, a, 20.75 );
	expect( saved, a, 20.25 );
	Injuries restored( saved.snapshot() );
	restored.advance( .5f );
	check( restored.snapshot() == assigned.snapshot() );
}

void wake() {
	Scene s;
	Cases c;
	s.bind( nell );
	const auto original = s.bind( first );
	auto base = seed( 0, 0 );
	for ( size_t i = 0; i < base.surface.size(); ++i )
		base.surface[i] = dent( float( i ) * 10.f, 0, .9f );
	base.surface[0] = dent( 0, 20.f, .6f );
	base.surface[1] = dent( 10, 0, .25f );
	check( base.surface[0].priority() < base.surface[1].priority() );
	c.open( first, original ).wounds = Injuries( base );
	s.step( c, 1.f );
	s.step( c, 59.f );
	check( !c.pending() );
	// No read of the aged marks before the write. A stale priority
	// would replace x=0. The weaker x=10 mark now has lower priority.
	auto write = [&]( uint64_t serial ) {
		const Hit h{ serial,
					 nell,
					 first,
					 { impact::Object::Stone, Action::Strike, 2, { 3, 3 } },
					 { {}, { 1, 0, 0 }, { 8, 0, 0 } },
					 { { 300, 0, 0 }, { 1, 0, 0 }, 0 } };
		auto request = prepare( s.world, c.get( first ), h, { Medium::Iron, 10 } );
		check( request && request.value().effective() );
		Events events;
		auto& owner = c.open( first, s.world.resolve( first ) );
		check( request.value().publish( s.world, owner, events ) && events.size() == 1 );
		check( !request.value().publish( s.world, owner, events ) && c.pending() == 1 );
		return events;
	};
	const auto event = write( 1 );
	const auto marks = c.get( first ).snapshot().surface;
	check( marks[0] == dent( 0, 80, .6f ) && marks[1].site.bindCm.x == 300.f && marks[1].age == 0 );
	const auto life = c.get( first ).vitals().life;
	check( life && life < combat::Vitality::full && s.world.destroy( original ) );
	s.step( c, 60.f, event );
	check( !c.pending() && !c.get( first ).atRest() );
	s.step( c, 10.f );
	const auto replacement = s.bind( first );
	check( replacement != original && s.world.replace( replacement, ContactBody{ second } ) );
	s.step( c, 1.f );
	check( !c.pending() && c.get( first ).vitals().life == life );
	check( s.world.replace( replacement, ContactBody{ first } ) );
	s.step( c, .25f );
	constexpr auto recovery = combat::Vitality::rate / 4 * combat::Vitality::rules.quietGainPerUnit;
	check( c.get( first ).vitals().life == life + recovery && c.get( first ).atRest() );
	check( c.get( first ).marks()[1].age == 71.25f );
	// Refresh only the contacted placement, retaining all other ages.
	write( 2 );
	const auto refreshed = c.get( first ).snapshot().surface;
	check( refreshed[1].age == 0 && refreshed[1].severity >= marks[1].severity && refreshed[0].age == 151.25f &&
		   refreshed.back().age == 131.25f );
}
} // namespace

int main() {
	clocks();
	ownership();
	standalone();
	wake();
}
