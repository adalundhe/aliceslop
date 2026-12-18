#include "Game/Combat/Exchange.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
using namespace orra::impact;
using combat::Effect;
void check( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Redemption line " + std::to_string( line.line() ) );
}

// Standard profile. Denial expires halfway through a later credit window.
// A saved half-unit neither opens the opportunity nor consumes a second unit.
void deadlines( bool blocked ) {
	Record seed;
	seed.vitals.lose( 0, Effect::Curse, false );
	seed.vitals.advance( 840 );
	seed.vitals.lose( 960, Effect::None, blocked );
	Injuries state( seed );
	state.setResting( false );
	const unsigned each = blocked ? 4 : 2;
	const auto inspect = [&]( const Injuries& current, unsigned units, bool denied ) {
		const auto before = current.digest();
		const auto due = current.nextVitalChange();
		const auto view = current.vitals();
		check( view.recoverable() == units * each && view.usableCredit() == ( denied ? 0 : units * each ) );
		check( view.affected( Effect::Curse ) == denied && current.vitals() == view );
		check( current.digest() == before && current.nextVitalChange() == due );
	};
	inspect( state, 240, true );
	state.advance( 119.f / 120 );
	state.advance( 1.f / 240 );
	inspect( state, 121, true );
	const auto saved = state.snapshot();
	check( saved.residual == 32768 );
	Injuries copy( saved );
	copy.setResting( false );
	for ( auto* body : { &state, &copy } ) {
		body->advance( 1.f / 240 );
		inspect( *body, 120, false );
		body->advance( 119.f / 120 );
		inspect( *body, 1, false );
		body->advance( 1.f / 120 );
		inspect( *body, 0, false );
	}
	check( copy.snapshot() == state.snapshot() && copy.digest() == state.digest() );
}

// Only a real crossing can supply resonance. No optical channel is required.
Reply turn( Effect tag ) {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	r.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 114 }, 3.5f, anatomy::Carried );
	r.parryTarget = 61;
	Exchange x;
	const combat::Cover room{};
	const auto step = [&] {
		x.begin( r, {}, SimulationTick, []( uint32_t, combat::AnchorResponse& ) {}, &room );
		x.finishFlights();
	};
	step();
	const Shape shape{ impact::Object::Shade, Action::Strike, 1, { 8, 8 }, tag, impact::Delivery::Spell };
	check( x.release( { 61, shape, { 35, 0, 114 }, { -18, 0, 114 }, 1, 1 } ) );
	step();
	check( x.intercept().confirmed( 61 ) && !x.delivered().count );
	return x.intercept().reply;
}

void transaction( const Record& seed, const Reply& reply, uint32_t restored, Effect cleansed ) {
	Registry world;
	const auto owner = world.create();
	check( world.bind( nell, owner ) );
	attachContact( world, owner, nell );
	Injuries state( seed ), control( seed );
	Events events;
	const ContactServices services{ state };
	const Context<ContactServices> context{ world, services };
	const auto effect = owner.send( CreditRequest{ reply } );
	const auto before = state.digest();
	const auto result = effect.run( context );
	check( result && effect.run( context ) && state.digest() == before && events.empty() );
	check( events.confirm( state, result.value() ) && control.confirm( reply ) );
	check( !events.confirm( state, reply ) && !effect.run( context ) );
	check( state.snapshot() == control.snapshot() && state.digest() == control.digest() );
	const auto paid = events.redemption();
	check( paid.serial == reply.serial() && paid.serial );
	check( paid.restored == restored && paid.cleansed == cleansed );
	check( state.vitals().life == seed.vitals.life + restored && !events.loaded() && !events.empty() );
	if ( cleansed != Effect::None ) {
		check( !state.vitals().affected( cleansed ) && state.vitals().affected( Effect::Poison ) );
		check( !state.vitals().recoverable() );
		// A second event in the same interval may reapply a cleared status.
		Hit h{};
		h.serial = paid.serial + 1;
		h.source = 75;
		h.recipient = nell;
		h.shape = { impact::Object::Shade, Action::Strike, 0, {}, cleansed, impact::Delivery::Hex };
		h.contact.normal = h.contact.velocityMps = V3{ 1, 0, 0 };
		h.site = { {}, { -1, 0, 0 }, anatomy::Thorax };
		check( h.valid() && events.apply( state, h, anatomy::tissue( h.site.part ) ) );
		check( state.vitals().affected( cleansed ) && events.redemption().cleansed == cleansed );
	} else if ( !restored ) {
		check( state.vitals() == seed.vitals );
	}
	check( events.redemption().serial == paid.serial && events.redemption().restored == restored );
	events.begin( state, SimulationTick );
	check( !events.redemption().serial && !events.confirm( state, reply ) && events.empty() );
	check( world.destroy( owner ) );
	const auto replacement = world.create();
	check( world.bind( nell, replacement ) );
	attachContact( world, replacement, nell );
	Injuries fresh( seed );
	const ContactServices reset{ fresh };
	const Context<ContactServices> renewed{ world, reset };
	check( owner != replacement && fresh.accepts( reply ) );
	check( !effect.run( renewed ) && fresh.snapshot() == seed );
}

void bonus() {
	Events events;
	Injuries opponent;
	Hit h{};
	h.serial = 17;
	h.source = nell;
	h.recipient = 75;
	h.stroke = 5;
	h.shape = { impact::Object::Stone, Action::Strike, 13, { 19, 16 } };
	h.contact = { { 0, -30, 94 }, { 1, 0, 0 }, { 5, 0, 0 }, {}, .5f };
	h.site = { { 0, -30, 94 }, { -1, 0, 0 }, anatomy::Thorax };
	const auto* event = events.apply( opponent, h, { Medium::Porcelain, 10 } );
	check( event && event->response.outcome.lost >= 3 );
	const auto gain = std::min( event->response.outcome.lost / 3, 500u );
	Record seed;
	seed.vitals.lose( 2000, Effect::Vampirism, false );
	check( seed.vitals.usableCredit() == 1000 );
	transaction( seed, event->reply(), 1000 + gain, Effect::None );
	seed.vitals.lose( 1, Effect::None, false );
	check( !seed.vitals.usableCredit() );
	transaction( seed, event->reply(), gain, Effect::None );
}
} // namespace

int main() {
	deadlines( false );
	deadlines( true );
	const auto answer = turn( Effect::Curse );
	Record seed;
	transaction( seed, answer, 0, Effect::None );
	seed.vitals.lose( 960, Effect::None, false );
	transaction( seed, answer, 480, Effect::None );
	seed.vitals.lose( 0, Effect::Curse, false );
	seed.vitals.lose( 0, Effect::Poison, false );
	transaction( seed, turn( Effect::Chill ), 0, Effect::None );
	transaction( seed, answer, 0, Effect::Curse );
	seed.vitals.lose( 10000, Effect::None, false );
	transaction( seed, answer, 0, Effect::None );
	bonus();
}
