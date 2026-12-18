#include "Game/Combat/Contact.hpp"
#include <cstdio>
#include <source_location>
using namespace orra;
using namespace orra::combat;
namespace {
void check( bool condition, std::source_location where = std::source_location::current() ) {
	if ( !condition )
		throw std::logic_error( "Rest contract line " + std::to_string( where.line() ) );
}
void partition() {
	for ( unsigned hz : { 30, 60, 90, 100, 120, 144, 165, 180, 240, 250, 300, 360, 480, 500, 960, 1000 } ) {
		for ( bool quiet : { false, true } ) {
			impact::Record seed;
			seed.vitals.lose( 1000, Effect::Poison, false );
			impact::Injuries pieces( seed ), whole( seed );
			pieces.setResting( quiet );
			whole.setResting( quiet );
			for ( unsigned i = 0; i < 6 * hz; ++i )
				pieces.advance( 1.f / hz );
			whole.advance( 6.f );
			check( pieces.snapshot() == whole.snapshot() && !pieces.snapshot().residual );
			check( !pieces.vitals().affected( Effect::Poison ) && pieces.vitals().life == 7560 );
			pieces.advance( 1.f );
			check( pieces.vitals().life == ( quiet ? 7920u : 7560u ) );
		}
	}
	// Long and tiny steps must agree across status expiry, getting up
	// while engaged, a new hit, and resumed rest.
	unsigned samples = 0;
	for ( auto kind : { Effect::None, Effect::Vampirism, Effect::Poison, Effect::Chill, Effect::Curse } )
		for ( unsigned damage : { 0u, 1u, 403u, 8700u, 9997u, 10000u } )
			for ( bool quiet : { false, true } ) {
				Vitality base;
				base.lose( damage, kind, false );
				base.lose( 0, Effect::Chill, false );
				Vitality linear = base;
				for ( unsigned i = 1; i <= 2100; ++i ) {
					linear.advance( 1, quiet );
					auto batch = base;
					batch.advance( i, quiet );
					check( linear == batch && batch.valid() );
					++samples;
				}
			}
	std::printf( "Recovery 16 rates, both rest states, %u status prefixes\n", samples );
}
void transition() {
	Registry world;
	auto id = world.create();
	check( world.bind( impact::nell, id ) );
	impact::attachContact( world, id, impact::nell );
	impact::ContactState body;
	impact::RestGate gate;
	for ( unsigned bits = 0; bits < 128; ++bits ) {
		const impact::RestGate::Posture pose{ bool( bits & 1 ), bool( bits & 2 ),  bool( bits & 4 ),
											  bool( bits & 8 ), bool( bits & 16 ), bool( bits & 32 ),
											  bool( bits & 64 ) };
		check( gate.update( world, body, impact::nell, pose ) && body.wounds.atRest() == ( bits == 1 ) );
	}
	const impact::RestGate::Posture quiet{ true, false, false, false, false, false, false };
	auto danger = quiet;
	danger.threat = true;
	impact::Record injured;
	injured.vitals.lose( 800, Effect::None, true );
	body.wounds = impact::Injuries( injured );
	check( gate.update( world, body, impact::nell, danger ) );
	body.wounds.advance( 4.f );
	check( !body.wounds.awake() && body.wounds.active() && std::isinf( body.wounds.nextVitalChange() ) );
	body.wounds.advance( 12.f );
	check( body.wounds.vitals().life == 9200 && !body.wounds.vitals().recoverable() );
	check( gate.update( world, body, impact::nell, quiet ) );
	body.wounds.advance( 1.f / 240 );
	check( body.wounds.snapshot().residual == 32768 );
	check( gate.update( world, body, impact::nell, danger ) );
	body.wounds.advance( 1.f );
	const auto saved = body.wounds.snapshot();
	check( saved.valid() && saved.vitals.life == 9200 && saved.residual == 32768 );
	auto restored = impact::Injuries( saved );
	check( gate.update( world, body, impact::nell, quiet ) );
	body.wounds.advance( 1.f / 240 );
	restored.advance( 1.f / 240 );
	check( restored.snapshot() == body.wounds.snapshot() && restored.vitals().life == 9203 );
	body.wounds.advance( 120.f );
	check( !body.wounds.active() && !body.wounds.awake() && body.wounds.vitals().life == Vitality::full );
	const auto stale = id.send( impact::RestRequest{ impact::nell, danger } );
	world.destroy( id );
	auto next = world.create();
	check( world.bind( impact::nell, next ) );
	impact::attachContact( world, next, impact::nell );
	check( !stale.run( Context<impact::ContactServices>{ world, { body.wounds } } ) );
	check( !gate.update( world, body, impact::nell, danger ) && body.wounds.atRest() );
	std::puts( "Rest all 128 masks, paused/resumed half unit, stale owner and quiet health" );
}
void damagePersists() {
	impact::Record state;
	auto& spot = state.parts[0];
	spot.integrityLoss = .82f;
	spot.disabled = true;
	spot.shock = 1.f;
	state.vitals.lose( Vitality::full, Effect::Poison, false );
	impact::Injuries body( state );
	body.setResting( false );
	body.advance( 6.f );
	check( body.depleted() && body.awake() );
	body.advance( 1.f / 120.f );
	check( !body.depleted() && body.vitals().life == 3 && !body.awake() );
	body.advance( 60.f );
	check( body.vitals().life == 3 && body.disabled() && body.physical() && !body.awake() );
	body.setResting( true );
	body.advance( 60.f );
	check( body.vitals().life == Vitality::full && body.disabled() && body.part( 0 ).integrityLoss == .82f &&
		   !body.awake() && body.active() );
	std::puts( "Depleted body recovers agency, settled permanent damage sleeps and persists" );
}
} // namespace
int main() {
	partition();
	transition();
	damagePersists();
}
