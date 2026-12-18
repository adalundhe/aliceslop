#include "Game/Combat/Cases.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cmath>
#include <cstdio>
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
constexpr uint32_t actor = 4207;
void check( bool ok, std::source_location p = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Resident mark prerequisite line " + std::to_string( p.line() ) );
}
Entity admit( Registry& world, uint32_t id ) {
	const auto e = world.create();
	check( world.bind( id, e ) );
	attachContact( world, e, id );
	return e;
}

// Use the typed preparation and commit path so the persistent condition,
// vitality loss and mark come from one actual receipt. Only the injuries
// are under test here, with no moving anchor or remaining response.
bool idle() {
	Registry world;
	admit( world, nell );
	const auto original = admit( world, actor );
	Cases cases;
	ContactBook book;
	Events events;
	Hit h{ 1,
		   nell,
		   actor,
		   { impact::Object::Stone, Action::Strike, 2, { 3, 3 } },
		   { {}, { 1, 0, 0 }, { 8, 0, 0 } },
		   { {}, { 1, 0, 0 }, 0 } };
	const auto write = prepare( world, cases.get( actor ), h, { Medium::Iron, 10 } );
	check( write && write.value().effective() );
	auto& recipient = cases.open( actor, original );
	check( write.value().publish( world, recipient, events ) && events.size() == 1 );
	check( !write.value().publish( world, recipient, events ) );
	const auto life = cases.get( actor ).vitals().life;
	check( life && life < combat::Vitality::full && cases.get( actor ).marks().front().active() );
	check( world.destroy( original ) );
	auto advance = [&]( Cases& c, float seconds ) {
		c.advance( seconds, []( uint32_t, combat::AnchorResponse& ) { check( false ); }, book, &world, {}, {},
				   {} );
	};
	advance( cases, 60.f );
	const auto settled = cases.get( actor ).snapshot();
	check( !settled.parts[0].changing() && settled.parts[0].integrityLoss > 0 );
	check( settled.vitals.life == life && std::isinf( cases.get( actor ).nextVitalChange() ) );
	check( settled.surface.front().age == 60.f && !cases.get( actor ).atRest() );
	// Change only the recorded mark age. Both rows have identical work
	// left for reaction, rest, movement and status.
	auto saturated = settled;
	saturated.surface.front().age = 1800.f;
	Cases control;
	control.open( actor, {} ).wounds = Injuries( saturated );
	advance( control, 60.f );
	check( control.pending() == 0 && control.size() == 1 );
	auto shadow = cases;
	advance( cases, 60.f );
	const bool parked = cases.pending() == 0;
	check( cases.size() == 1 && cases.get( actor ).marks().front().age == 120.f );
	check( shadow.get( actor ).marks().front().age == 60.f );
	advance( shadow, 60.f );
	check( shadow.digest() == cases.digest() );
	const auto replacement = admit( world, actor );
	check( replacement != original );
	for ( auto* c : { &cases, &shadow } ) {
		advance( *c, SimulationTick );
		check( c->get( actor ).vitals().life == life + 3 && c->get( actor ).atRest() );
		check( c->get( actor ).part( 0 ) == settled.parts[0] && !c->get( actor ).fresh( 1 ) );
		check( c->get( actor ).marks().front().age == 120.f + SimulationTick );
	}
	check( shadow.digest() == cases.digest() );
	return parked;
}
} // namespace

int main() {
	if ( !idle() ) {
		std::fputs( "A surface mark alone kept the absent recipient scheduled\n", stderr );
		return 1;
	}
}
