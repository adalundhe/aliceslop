#include "Game/Runtime/Observe.hpp"
#include "Game/Combat/Combat.hpp"
#include "Game/Combat/GuardLoad.hpp"
#include "Game/Combat/EncounterContact.hpp"
#include "Game/Characters/Nell/RigComponents.hpp"
#include <fstream>
#include <cstdio>
#include <source_location>
#include "tests/MountEntry.inl"

using namespace orra;
using namespace orra::impact;
using enum impact::Delivery;
namespace {
void check( bool v, std::source_location s = std::source_location::current() ) {
	if ( !v )
		throw std::logic_error( "Combat delivery line " + std::to_string( s.line() ) );
}
void reject( const auto& call ) {
	try {
		call();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::logic_error( "Malformed delivery accepted" );
}
Receiver body( bool guarded ) {
	Receiver r{};
	for ( auto& m : r.frame )
		m = matrix_identity_float4x4;
	r.carried = matrix_identity_float4x4;
	if ( guarded )
		r.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 114 }, 3.5f, anatomy::Carried );
	r.gloves.body.put( applause::Receipt::Trunk, V3{ 0, 0, 114 }, 7.f, anatomy::Thorax );
	return r;
}
Release effect( impact::Delivery kind, uint32_t ticks = 1 ) {
	// All synthetic channels use the same arbitrary, slow game marker.
	const auto f =
		kind == Hex ? Shape{ impact::Object::Shade, Action::Strike, 0, {}, combat::Effect::Curse, kind }
					: Shape{ impact::Object::Shade, Action::Strike, 1, { 8, 8 }, combat::Effect::Chill, kind };
	return { 61, f, { 35, 0, 114 }, { -18, 0, 114 }, 1, ticks };
}
const combat::Cover open{};
void gatherFlights( Exchange& x, const Receiver& r, const combat::Cover& cover = open, V3 at = V3{} ) {
	x.begin( r, at, SimulationTick, []( uint32_t, combat::AnchorResponse& ) {}, &cover );
}
void step( Exchange& x, const Receiver& r, const combat::Cover& cover = open, V3 at = V3{} ) {
	gatherFlights( x, r, cover, at );
	x.finishFlights();
}
#include "tests/GuardRecovery.inl"
void authority() {
	const Shape moving{ impact::Object::Stone, Action::Strike, 2, { 3, 3 } };
	const Part iron{ Medium::Iron, 10 };
	const Location at{ {}, { 1, 0, 0 }, 0 };
	for ( auto site : { anatomy::HandL, anatomy::HandR, anatomy::Carried } ) {
		for ( uint32_t owner : { 0u, 17u, 18u } ) {
			auto r = body( true );
			r.gloves.body.parts[0] = site;
			r.parryTarget = owner;
			Exchange x;
			x.select( 17 );
			step( x, r );
			step( x, r );
			Crossing q;
			x.gather( q, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 21 );
			check( q.arrived() && q.station == 0 );
			// Even a producer that always requests a turn must respect
			// the credited surface, the opponent and single consumption.
			const auto left = x.palm( q, 0 ), right = x.palm( q, 1 );
			check( x.commit( r, moving, left, at, iron, true ) );
			const bool turns = site == anatomy::Carried && owner == 17;
			const auto receipt = x.intercept();
			check( receipt.confirmed( 17 ) == turns && !receipt.confirmed( 18 ) );
			if ( turns ) {
				testReturn( receipt.reply );
				const auto& load = receipt.reply.support();
				const auto& e = *x.returns().begin();
				check( load.serial == e.hit.serial && load.site == site && load.fraction == receipt.fraction &&
					   simd_all( load.pointCm == e.hit.contact.pointCm ) );
				check( simd_all( load.impulseNs == -e.response.transfer.impulseNs ) &&
					   simd_length( load.impulseNs ) > 0 );
				check( receipt.station == q.station && receipt.probe == q.probe && receipt.channel == 1 &&
					   receipt.fraction == q.time && receipt.site == site );
			} else
				check( !receipt.reply.support().serial );
			check( !x.commit( r, moving, left, at, iron, true ) );
			check( x.commit( r, moving, right, at, iron, true ) );
			check( x.delivered().count == size_t( 2 - turns ) && x.intercept().digest() == receipt.digest() );
			unsigned returns = 0;
			for ( const auto& e : x.returns() )
				returns += e.turned();
			check( returns == unsigned( turns ) );
			for ( const auto& h : x.delivered() )
				check( h.site.part == site && h.source == 17 );
			step( x, r );
			check( !x.intercept().emitter && !x.intercept().reply.serial() );
		}
	}
}
void sourceReceipts() {
	for ( bool guarded : { false, true } ) {
		auto r = body( guarded );
		r.parryTarget = 61;
		r.action.guard = 2;
		Exchange x;
		x.select( 61 );
		step( x, r );
		check( x.release( effect( Spell ) ) );
		gatherFlights( x, r );
		check( !x.intercept().emitter && !x.delivered().count );
		Crossing q;
		// Enter after the deflected spell in the protected case, ahead
		// of the later spell in the mixed delivery queue otherwise.
		x.gather( q, { { 35, 0, 114 }, { guarded ? -5.f : -40.f, 0, 114 } }, 1, 0 );
		check( q.arrived() );
		const auto publish = [&] {
			return commitSource( x, r, 61, { impact::Object::Water, Action::Sweep, 2, { 3, 3 } }, q,
								 { {}, { 1, 0, 0 }, 0 }, { Medium::Water, 10 }, matrix_identity_float3x3 );
		};
		const auto result = publish();
		check( result && result.delivery && !result.turned() && result.delivery->guarded == guarded );
		check( result.delivery->shape.object == impact::Object::Water && !x.intercept().emitter );
		check( bool( result.reciprocal ) == guarded && x.delivered().count == 1 );
		const auto before = x.digest();
		const auto other = evaluate( *result.delivery, anatomy::tissue( result.delivery->site.part ) ).transfer;
		for ( int view = 0; view < 2; ++view )
			check( simd_all( result.reaction().impulseNs == -other.impulseNs ) && x.digest() == before );
		x.finishFlights();
		check( x.delivered().count == ( guarded ? 1u : 2u ) );
		if ( guarded ) {
			const auto& direct = x.delivered().lastContact();
			check( x.intercept().deflection.hit.serial && x.returns().begin()->hit.serial == direct.serial );
			check( direct.contact.fraction > x.intercept().fraction );
			check( !x.returns().begin()->turned() && direct.serial > x.intercept().reply.serial() );
		} else
			check( x.delivered().records[1].shape.delivery == Spell );
		const auto paid = x.digest();
		x.finishFlights();
		check( !publish() && x.digest() == paid );
		step( x, r );
		const auto current = x.digest();
		check( !publish() && x.digest() == current );
	}
}
void handclaspReceipts() {
	// The VowTest arm fixture drives the actual solver. A coincident
	// protective station tests the return without moving the target.
	for ( bool present : { false, true } )
		for ( bool guard : { false, true } ) {
			Receiver r{};
			for ( auto& m : r.frame )
				m = matrix_identity_float4x4;
			r.carried = matrix_identity_float4x4;
			auto& arm = r.gloves.body;
			using B = applause::Receipt;
			const V3 a{ -7.2f, -20.84f, 108.6f }, b{ 11.18f, -7.4f, 108.2f };
			arm.put( B::Free, a, 4.8f, anatomy::ForearmL );
			arm.put( B::Free, a + .34f * ( b - a ), 4.5f, anatomy::ForearmL );
			arm.put( B::Free, a + .66f * ( b - a ), 4.2f, anatomy::ForearmL );
			arm.put( B::Free, b, 3.72f, anatomy::ForearmL );
			if ( guard )
				for ( int k = 0; k < 4; ++k )
					arm.put( B::Edging, arm.sites[k].xyz, arm.sites[k].w + .05f, anatomy::Carried );
			r.parryTarget = 61;
			Registry world;
			auto bind = [&]( uint32_t id ) {
				auto owner = world.create();
				check( world.bind( id, owner ) );
				attachContact( world, owner, id );
			};
			bind( nell );
			if ( present )
				bind( 61 );
			Exchange x;
			const auto binding = x.bind( &world );
			x.select( 61 );
			Actor actor{};
			actor.instance = 61;
			actor.pos = 640.f * vow::X;
			vow::Drive drive;
			int contacts = 0;
			for ( int k = 1; k <= 660; ++k ) {
				step( x, r );
				const float phase = actor.phase = float( k ) / 660.f;
				actor.load = drive.advance( SimulationTick, phase, vow::turn( -actor.pos ), arm, false );
				const auto before = drive.digest();
				const bool hit = pierce( x, r, drive, actor );
				check( hit == bool( x.delivered().count ) );
				if ( hit || x.intercept().emitter ) {
					++contacts;
					check( present && hit != guard && drive.struck() == hit && !drive.available() );
					check( actor.phase == drive.stopPhase() && x.intercept().confirmed( 61 ) == guard );
				} else
					check( drive.digest() == before && actor.phase == phase );
			}
			check( contacts == int( present ) && drive.struck() == ( present && !guard ) );
		}
}
void posture() {
	auto r = body( true );
	auto& g = r.gloves;
	g.posed = true;
	g.near = g.far = { {}, { 0, 1, 0 } };
	g.right = g.left = { 14, 17, 12 };
	g.rightTip = { 12, 17, 3 };
	for ( float height : { .001f, 0.f, -.001f, -50.f } ) {
		g.leftTip = { 12, 15, height };
		check( g.live() && g.complete() );
	}
	auto missing = g;
	missing.far = {};
	reject( [&] { (void)missing.complete(); } );
	missing = g;
	missing.body = {};
	reject( [&] { (void)missing.complete(); } );
	check( !applause::GloveSites{}.complete() );
}

void disabledEquipment() {
	for ( auto site : { anatomy::Carried, anatomy::CuffL, anatomy::CuffR } ) {
		auto r = body( true );
		r.gloves.body.parts[0] = site;
		r.parryTarget = 61;
		r.action.guard = 3;
		r.gloves.body.unavailable = 1u << site;
		check( !held( r, site ) && !r.intercepts( 61, 0 ) );
		const auto other = site == anatomy::CuffL ? anatomy::CuffR : anatomy::CuffL;
		check( held( r, other ) );
		for ( auto mode : { impact::Delivery::Contact, Spell, Projectile, Firearm } ) {
			Exchange x;
			x.select( 61 );
			step( x, r );
			if ( mode != impact::Delivery::Contact )
				check( x.release( effect( mode ) ) );
			step( x, r );
			if ( mode == impact::Delivery::Contact ) {
				Crossing q;
				x.gather( q, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 21 );
				check( q.arrived() && q.station == 0 );
				check( x.commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, q,
								 { {}, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, true ) );
			}
			check( !x.intercept().emitter && x.delivered().count == 1 );
			const auto& h = x.delivered().records[0];
			check( h.site.part == site && !h.guarded );
			for ( const auto& e : x.returns() )
				check( !e.turned() );
		}
	}
}
void defenses() {
	for ( auto kind : { Projectile, Firearm, Spell, Hex } )
		for ( bool shield : { false, true } )
			for ( unsigned arm : { 0u, 1u, 2u } )
				for ( unsigned parry : { 0u, 61u, 78u } ) {
					auto r = body( shield );
					r.parryTarget = parry;
					r.action.guard = arm;
					Exchange x;
					x.select( 61 );
					step( x, r );
					check( x.release( effect( kind ) ) );
					x.select( 78 );
					step( x, r );
					const bool turns = shield && ( kind == Spell || kind == Projectile ) && parry == 61;
					check( !x.returns().size() && !x.injuries( 61 ).active() && !x.injuries( 78 ).active() );
					check( x.delivered().count == size_t( !turns ) && bool( x.intercept().emitter ) == turns );
					check( bool( x.intercept().deflection.hit.serial ) == turns );
					Injuries state;
					Events events;
					if ( turns ) {
						const auto& load = x.intercept().reply.support();
						const auto& event = x.intercept().deflection;
						check( event.hit.valid() && event.hit.serial == load.serial &&
							   event.response.outcome.guard == combat::Guard::Turned &&
							   !event.response.effective() && !event.response.outcome.lost &&
							   simd_all( event.response.transfer.impulseNs == load.impulseNs ) &&
							   event.surface == anatomy::tissue( load.site ).surface );
						check( load.serial == x.intercept().reply.serial() &&
							   load.fraction == x.intercept().fraction && load.site == anatomy::Carried &&
							   simd_length( load.impulseNs ) > 0 );
						check( x.intercept().confirmed( 61 ) && !x.intercept().confirmed( 78 ) &&
							   state.confirm( x.intercept().reply ) && !state.confirm( x.intercept().reply ) );
					} else {
						const auto h = x.delivered().records[0];
						check( h.source == 61 && h.recipient == nell && h.shape.delivery == kind &&
							   h.site.part == ( shield ? anatomy::Carried : anatomy::Thorax ) );
						check( h.guarded == ( kind != Hex && shield && arm == 2 ) && h.valid() );
						const auto profile = anatomy::tissue( h.site.part );
						auto e = events.apply( state, h, profile );
						check( e && !events.apply( state, h, profile ) );
						auto& response = e->response;
						if ( kind == Hex ) {
							check( !response.transfer.moving() && response.debris == Debris::None &&
								   !response.local && !response.outcome.lost );
							check( state.snapshot().vitals.affected( combat::Effect::Curse ) &&
								   !state.snapshot().surface.front().active() &&
								   state.part( h.site.part ) == Condition{} );
						} else {
							check( response.transfer.moving() && response.outcome.lost > 0 );
							check( ( response.outcome.guard == combat::Guard::Blocked ) == h.guarded );
							check( state.snapshot().vitals.affected( combat::Effect::Chill ) == !shield );
						}
					}
					step( x, r );
					check( !x.delivered().count && !x.intercept().emitter );
				}
}
void obstacles() {
	auto r = body( false );
	for ( int type = 0; type < 3; ++type )
		for ( float distance : { 20.f, 6.f, -10.f } ) {
			const V3 base{ 4096, 1024, 0 };
			physics::Collider wall;
			wall.id = 18;
			wall.shape.halfCm = { 1, 8, 9 };
			wall.positionCm = { distance, 0, 114 };
			physics::Body prop;
			prop.id = 19;
			prop.shape = wall.shape;
			prop.positionCm = wall.positionCm;
			combat::Cover cover{};
			cover.originCm = base;
			if ( type == 0 )
				cover.surfaces = { &wall, 1 };
			if ( type == 1 )
				cover.fixtures = { &wall, 1 };
			if ( type == 2 )
				cover.bodies = { &prop, 1 };
			Exchange x;
			step( x, r, cover, base );
			auto e = effect( Spell );
			e.startCm += base;
			e.endCm += base;
			check( x.release( e ) );
			step( x, r, cover, base );
			check( x.delivered().count == size_t( distance < 0 ) );
		}
}
void resonance() {
	using combat::Effect;
	for ( auto kind : { Projectile, Spell } )
		for ( auto incoming : { Effect::Chill, Effect::Poison, Effect::Curse, Effect::Vampirism } ) {
			auto r = body( true );
			r.parryTarget = 61;
			Exchange x;
			step( x, r );
			auto spell = effect( kind );
			spell.feature.effect = incoming;
			check( x.release( spell ) );
			step( x, r );
			Record saved;
			saved.vitals.lose( 1000, incoming, true );
			const auto other = incoming == Effect::Poison ? Effect::Chill : Effect::Poison;
			saved.vitals.lose( 0, other, false );
			Injuries state( saved );
			check( state.confirm( x.intercept().reply ) );
			auto v = state.vitals();
			check( v.affected( other ) && v.affected( incoming ) == ( kind != Spell ) );
			if ( kind == Spell )
				check( v.life == 9000 && !v.recoverable() );
			check( !state.confirm( x.intercept().reply ) && v == state.vitals() );
		}
}
void history() {
	auto r = body( false );
	Exchange x;
	step( x, r );
	auto invalid = effect( Hex );
	invalid.feature.effect = combat::Effect::None;
	reject( [&] { x.release( invalid ); } );
	reject( [&] { x.release( effect( impact::Delivery::Contact ) ); } );
	reject( [&] { x.release( effect( Projectile, 0 ) ); } );
	auto a = effect( Projectile, 6 ), b = effect( Spell, 6 );
	b.emitter = 47;
	b.startCm.x -= 2;
	b.endCm.x -= 2;
	check( x.release( a ) && x.release( b ) && !x.release( b ) );
	const auto key = x.digest();
	x.begin( r, V3{}, 0 );
	reject( [&] { x.begin( r, V3{}, SimulationTick ); } );
	check( x.digest() == key );
	auto y = x;
	unsigned total = 0;
	for ( int i = 0; i < 9; ++i ) {
		V3 p{ float( i ), 0, 0 };
		step( x, r, open, p );
		step( y, r, open, p );
		check( x.digest() == y.digest() );
		if ( x.delivered().count ) {
			auto& pair = x.delivered();
			check( pair.count == 2 && pair.valid() && pair.records[0].source == 47 &&
				   pair.records[1].source == 61 );
			check( pair.records[0].contact.fraction < pair.records[1].contact.fraction );
			total += pair.count;
		}
	}
	check( total == 2 );
	for ( int i = 0; i < 4; ++i ) {
		a.startCm.y = a.endCm.y = 30;
		check( x.release( a ) );
		for ( unsigned j = 0; j < a.ticks; ++j ) {
			step( x, r );
			check( !x.delivered().count );
		}
	}
}
void mixed() {
	for ( bool shield : { false, true } )
		for ( float early : { .1f, .5f, .9f } ) {
			auto r = body( shield );
			Exchange x;
			step( x, r );
			x.select( 82 );
			auto effectIn = effect( Spell );
			const float surface = shield ? 22.5f : 8.f;
			effectIn.startCm.x = surface + 15;
			effectIn.endCm.x = surface - 15;
			check( x.release( effectIn ) );
			gatherFlights( x, r );
			check( !x.delivered().count && !x.intercept().emitter );
			Crossing first;
			const V3 a{ surface + 40.f * early, 0, 114 };
			x.gather( first, { a, a - V3{ 40, 0, 0 } }, 1, 0 );
			check( first.arrived() );
			auto replay = x;
			for ( auto* copy : { &x, &replay } ) {
				copy->commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, first,
							  { {}, { 1, 0, 0 }, 0 }, { Medium::Iron, 10 }, false );
				copy->finishFlights();
				auto& results = copy->delivered();
				check( results.count == 2 && results.valid() &&
					   results.records[0].contact.fraction <= results.records[1].contact.fraction );
				check( results.records[0].source == ( early < .5f ? 82u : 61u ) );
				const auto& direct = results.records[early < .5f ? 0 : 1];
				check( results.lastContact().serial == direct.serial && direct.source == 82 );
				if ( shield )
					check( copy->returns().size() == 1 &&
						   copy->returns().begin()->hit.serial == direct.serial );
				Injuries state;
				Response latest;
				for ( const auto& h : results )
					latest = state.receive( h, anatomy::tissue( h.site.part ) );
				check( latest.outcome.lost && state.snapshot().vitals.reclaim == latest.outcome.lost / 2 );
			}
			check( x.digest() == replay.digest() );
		}
}
void contest() {
	auto flight = effect( Spell );
	flight.startCm.x = 37.5f;
	flight.endCm.x = 7.5f;
	const Shape moving{ impact::Object::Water, Action::Sweep, 2, { 3, 3 } };
	const Location source{ {}, { 1, 0, 0 }, 0 };
	const Part material{ Medium::Water, 10 };
	for ( uint32_t caller : { 61u, 82u } )
		for ( uint32_t offered : { 61u, 82u } )
			for ( float t : { .125f, .5f, .875f } ) {
				auto r = body( true );
				r.parryTarget = offered;
				r.action.guard = 2;
				Exchange x;
				x.select( caller );
				step( x, r );
				check( x.release( flight ) );
				gatherFlights( x, r );
				// At a tie the tracks are identical, including the sweep radius.
				const V3 a{ 22.5f + 30.f * t, 0, 114 };
				Crossing q;
				x.gather( q, { a, a - V3{ 30, 0, 0 } }, 1, 0 );
				check( q.arrived() && q.station == 0 );
				const auto before = x.digest();
				reject( [&] { x.commit( r, moving, q, source, {}, true ); } );
				check( before == x.digest() && !x.intercept().emitter && x.returns().empty() &&
					   !x.delivered().count && !x.injuries( caller ).active() );
				const bool physical = caller == offered && ( offered != 61 || t < .5f );
				const bool detached = offered == 61 && !physical;
				auto replay = x;
				for ( auto* copy : { &x, &replay } ) {
					const auto receipt =
						commitSource( *copy, r, caller, moving, q, source, material, matrix_identity_float3x3 );
					check( receipt && receipt.reciprocal && receipt.turned() == physical &&
						   bool( receipt.delivery ) == !physical );
					const auto serial = receipt.reciprocal->hit.serial;
					check( copy->returns().size() == 1 && copy->delivered().count == size_t( !physical ) );
					copy->finishFlights();
					const auto& turn = copy->intercept();
					const auto& incoming = copy->delivered();
					check( bool( turn.emitter ) == ( physical || detached ) &&
						   bool( turn.deflection.hit.serial ) == detached );
					if ( physical || detached ) {
						check( turn.confirmed( offered ) );
						Record prior;
						prior.vitals.lose( 1000, combat::Effect::Chill, true );
						Injuries wounds( prior );
						check( wounds.confirm( turn.reply ) && !wounds.confirm( turn.reply ) &&
							   wounds.vitals().affected( combat::Effect::Chill ) == !detached );
					}
					check( incoming.valid() && incoming.count == size_t( 2 - ( physical || detached ) ) );
					uint64_t spell = turn.deflection.hit.serial;
					for ( const auto& h : incoming ) {
						check( h.guarded );
						if ( h.shape.delivery == Spell ) {
							check( !spell && h.source == 61 );
							spell = h.serial;
						} else
							check( h.serial == serial && h.source == caller );
					}
					check( spell && ( serial < spell ) == ( t < .5f ) );
					check( !physical || turn.reply.serial() == serial );
					check( caller == 61 || !copy->injuries( 61 ).active() );
				}
				check( x.digest() == replay.digest() );
			}

	auto r = body( true );
	r.parryTarget = 61;
	r.action.guard = 2;
	Exchange x;
	x.select( 61 );
	step( x, r );
	check( x.release( flight ) );
	gatherFlights( x, r );
	// The unprotected first crossing is damage, never the turn.
	Crossing openHit;
	x.gather( openHit, { { 0, 12, 114 }, { 0, -20, 114 } }, 1, 0 );
	check( openHit.arrived() && openHit.station == 1 );
	check( x.commit( r, moving, openHit, source, material, true ) );
	x.finishFlights();
	check( x.delivered().count == 1 && x.returns().empty() && x.intercept().confirmed( 61 ) );
	const auto& first = x.delivered().lastContact();
	check( !first.guarded && first.contact.fraction < x.intercept().fraction &&
		   first.serial < x.intercept().reply.serial() );

	// Both flight slots and both connected channels. The earlier open
	// spell must not shield the later eligible one from competition.
	auto openSpell = flight;
	openSpell.startCm = { 0, 12, 114 };
	openSpell.endCm = { 0, -20, 114 };
	check( x.release( flight ) && x.release( openSpell ) );
	gatherFlights( x, r );
	for ( unsigned side : { 0u, 1u } ) {
		const V3 a{ 30.f + 15.f * side, 0, 114 };
		Crossing q;
		x.gather( q, { a, a - V3{ 30, 0, 0 } }, 1, 0 );
		check( q.arrived() && x.commit( r, moving, x.palm( q, side ), source, material, true ) );
	}
	x.finishFlights();
	const auto& results = x.delivered();
	check( results.count == 3 && results.valid() && x.returns().size() == 2 && x.intercept().channel == 1 &&
		   !x.intercept().deflection.hit.serial );
	check( !results.records[0].guarded && results.records[0].serial < x.intercept().reply.serial() &&
		   x.intercept().reply.serial() < results.records[1].serial && results.records[1].guarded &&
		   results.records[1].shape.delivery == Spell && results.records[2].guarded &&
		   results.records[2].serial == x.returns().begin()[1].hit.serial );

	// Equal detached arrivals use release order. The receiver may change
	// or disappear after the sweep without changing the captured offer.
	auto second = flight;
	second.feature.effect = combat::Effect::Curse;
	check( x.release( flight ) && x.release( second ) );
	gatherFlights( x, r );
	r = {};
	reject( [&] { gatherFlights( x, r ); } );
	x.finishFlights();
	check( x.intercept().deflection.hit.shape.effect == combat::Effect::Chill && x.delivered().count == 1 &&
		   x.delivered().records[0].guarded && x.delivered().records[0].shape.effect == combat::Effect::Curse );
}
void conservation() {
	Hit blocks{ 1,
				80,
				nell,
				{ impact::Object::Stone, Action::Strike, 3, { 4, 4 } },
				{ {}, { 1, 0, 0 }, { 4, 3, 0 }, {}, .5f },
				{ {}, { -1, 0, 0 }, 0 } };
	const auto result = resolve( blocks, 6, .25f, .5f );
	check( simd_all( result.impulseNs == V3{ 12, 3, 0 } ) && result.energyJ == 18.75f );
	check( resolve( blocks, 6, 0, 1 ).energyJ == 0 );
	blocks.contact.velocityMps.x = -4;
	check( !resolve( blocks, 6, .25f, .5f ).moving() );

	for ( auto surface : { Medium::Iron, Medium::Skin, Medium::Wood } )
		for ( bool held : { false, true } )
			for ( float side : { 0.f, 3.f, -14.f } ) {
				auto r = body( true );
				r.action.guard = held ? 2 : 0;
				Exchange x;
				step( x, r );
				x.select( 80 );
				step( x, r );
				Crossing q;
				x.gather( q, { { 35, side * .25f, 114 }, { -5, -side * .75f, 114 } }, 1, 0 );
				check( q.arrived() );
				const Part source{ surface, 10 };
				check( x.commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, q,
								 { {}, { 1, 0, 0 }, 0 }, source, false ) );
				const auto& primary = x.delivered().lastContact();
				check( primary.share.active() && x.returns().size() == 1 );
				const auto& reply = *x.returns().begin();
				check( primary.serial == reply.hit.serial && primary.recipient == reply.hit.source );
				auto raw = primary;
				raw.share = {};
				const auto profile = anatomy::tissue( primary.site.part );
				const auto total = solvePair( raw, profile, source );
				const auto received = evaluate( primary, profile ).transfer;
				const auto other = reply.response.transfer;
				check( simd_all( received.impulseNs == -other.impulseNs ) &&
					   simd_all( received.impulseNs == total.impulseNs ) );
				check( received.energyJ + other.energyJ == total.energyJ && received.areaCm2 == other.areaCm2 );
				check( raw.digest() != primary.digest() );
				const float reduced = 1.f / ( 1.f / primary.shape.massKg + 1.f / profile.coupledKg );
				const auto v = primary.contact.velocityMps;
				const auto after = v - total.impulseNs / reduced;
				const auto work = .5f * reduced * ( simd_length_squared( v ) - simd_length_squared( after ) );
				check( work > 0.f && std::abs( total.energyJ - work ) < 2.e-5f * work );
			}
}
void transaction() {
	const auto r = body( true );
	const Shape moving{ impact::Object::Stone, Action::Strike, 2, { 3, 3 } };
	const Part iron{ Medium::Iron, 10 };
	const Location at{ {}, { 1, 0, 0 }, 0 };
	auto sweep = [&]( Exchange& x, uint32_t instance ) {
		x.select( instance );
		step( x, r );
		Crossing q;
		x.gather( q, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 );
		check( q.arrived() );
		return q;
	};
	Exchange x;
	step( x, r );
	auto q = sweep( x, 1 );
	auto rejected = [&]( const Crossing& candidate ) {
		auto before = x.digest();
		check( !x.commit( r, moving, candidate, at, iron, false ) );
		check( x.digest() == before );
	};
	auto before = x.digest();
	reject( [&] { x.commit( r, moving, q, at, {}, false ); } );
	reject( [&] { x.commit( r, moving, q, {}, iron, false ); } );
	check( x.digest() == before && !x.delivered().count && !x.returns().size() );
	x.select( 2 );
	rejected( q );
	x.select( 1 );
	rejected( q );
	q = sweep( x, 1 );
	step( x, r );
	rejected( q );
	q = sweep( x, 1 );
	x.dismiss( 1 );
	rejected( q );
	q = sweep( x, 1 );
	x.resetEncounter();
	step( x, r );
	step( x, r );
	x.select( 1 );
	rejected( q );
	q = sweep( x, 1 );
	check( x.commit( r, moving, q, at, iron, false ) );
	rejected( q );
	check( x.delivered().count == 1 && x.returns().size() == 1 );
	q = sweep( x, 1 );
	auto right = x.palm( q, 1 ), left = x.palm( q, 0 );
	check( x.commit( r, moving, left, at, iron, false ) );
	check( x.commit( r, moving, right, at, iron, false ) );
	rejected( right );
	check( x.delivered().count == 2 && x.returns().size() == 2 );
	for ( unsigned i = 2; i <= 32; ++i ) {
		q = sweep( x, i );
		check( x.commit( r, moving, q, at, iron, false ) );
	}
	q = sweep( x, 33 );
	before = x.digest();
	// Campaign history is not the per-batch contact budget. A stale claim
	// still fails without mutation. The correctly addressed 33rd receipt
	// must publish before any previous resident is dismissed.
	auto wrong = q;
	wrong.emitter = 2;
	rejected( wrong );
	check( x.digest() == before && !x.delivered().count && !x.returns().size() );
	const auto original = x.injuries( 2 ).digest();
	check( x.injuries( 2 ).active() );
	check( x.commit( r, moving, q, at, iron, false ) );
	check( x.injuries( 2 ).digest() == original );
	x.dismiss( 2 );
	check( !x.injuries( 2 ).active() );
	check( x.delivered().count == 1 && x.returns().size() == 1 && x.injuries( 33 ).active() );
}
void components() {
	Registry world;
	auto make = [&]( uint32_t id ) {
		const auto e = world.create();
		check( world.bind( id, e ) );
		attachContact( world, e, id );
		return e;
	};
	auto machine = make( 75 ), other = make( 76 );
	const Part metal{ Medium::Iron, 13, 1, 1, false, .8f };
	Hit h{ 1,
		   nell,
		   75,
		   { impact::Object::Stone, Action::Strike, 2, { 4, 4 }, combat::Effect::Poison },
		   { { 5, 0, 0 }, { 1, 0, 0 }, { 6, 0, 0 }, {}, .5f },
		   { { 1, 0, 0 }, { -1, 0, 0 }, 0 } };
	h.guarded = true;
	ContactState bound{ machine };
	auto& state = bound.wounds;
	Events events;
	const ContactServices services{ state };
	const Context<ContactServices> context{ world, services };
	const auto plan = ContactWrite::prepare( machine, { h, metal } );
	static_assert( !std::is_copy_assignable_v<std::remove_cv_t<decltype( plan )>> );
	h.recipient = 76;
	const auto second = ContactWrite::prepare( other, { h, metal } );
	const auto initial = state.digest();
	const auto& profile = state.profile();
	check( resources::CombatProfile::find( profile.uuid ) == &profile );
	const auto pair = plan.zip( second ).run( context );
	const auto duplicate = plan.run( context );
	check( pair && duplicate && !state.active() && initial == state.digest() && events.empty() );
	const auto wrong = ContactWrite::prepare( machine, { h, metal } ).run( context );
	check( !wrong && std::get<Fault>( wrong.error() ) == Fault::WrongRecipient );
	ContactState swapped{ other };
	check( !pair.value().first.publish( world, swapped, events ) && !swapped.wounds.active() );
	check( &swapped.wounds.profile() == &profile );
	const auto* event = pair.value().first.publish( world, bound, events );
	check( event && event->response.outcome.guard == combat::Guard::Blocked &&
		   !state.vitals().affected( combat::Effect::Poison ) );
	check( swapped.wounds.digest() == initial );
	auto saved = state.digest();
	check( !duplicate.value().publish( world, bound, events ) && saved == state.digest() &&
		   events.size() == 1 );
	const auto stale = plan.run( context );
	check( !stale && std::get<Fault>( stale.error() ) == Fault::Stale );
	ContactState unprotected{ other };
	Events exposed;
	world.remove<Protection>( other );
	const auto openHit = prepare( world, unprotected.wounds, h, metal );
	check( bool( openHit ) );
	auto result = openHit.value().publish( world, unprotected, exposed );
	check( result && result->response.outcome.guard == combat::Guard::Open &&
		   unprotected.wounds.vitals().affected( combat::Effect::Poison ) );
	world.destroy( other );
	auto replacement = make( 76 );
	check( replacement != other );
	ContactState newState{ replacement };
	auto& newBody = newState.wounds;
	Events fresh;
	check( !pair.value().second.publish( world, newState, fresh ) );
	const auto delayed = second.run( Context<ContactServices>{ world, { newBody } } );
	check( !delayed && std::get<orra::Delivery>( delayed.error() ) == orra::Delivery::Stale && fresh.empty() &&
		   !newBody.active() );
	world.remove<ContactBody>( replacement );
	const auto noBody = prepare( world, newBody, h, metal );
	check( !noBody && std::get<Fault>( noBody.error() ) == Fault::MissingBody );
	world.remove<Protection>( replacement );
	const auto missing = prepare( world, newBody, h, metal );
	check( !missing && std::get<orra::Delivery>( missing.error() ) == orra::Delivery::Unhandled );
}
void addresses() {
	const Receiver r = body( true );
	Registry world;
	auto registerAt = [&]( uint32_t id ) {
		auto e = world.create();
		check( world.bind( id, e ) );
		attachContact( world, e, id );
		return e;
	};
	auto player = registerAt( nell );
	auto machine = registerAt( 77 );
	Exchange x;
	const auto binding = x.bind( &world );
	const auto fire = [&]( const Crossing& q ) {
		return x.commit( r, { impact::Object::Stone, Action::Strike, 2, { 3, 3 } }, q, { {}, { 1, 0, 0 }, 0 },
						 { Medium::Iron, 10 }, false );
	};
	x.select( 77 );
	step( x, r );
	// Rebinding either participant cuts pose history. A source-only
	// replacement may still see a geometric crossing against a continuous
	// receiver. Neither participant may spend that interval.
	auto sample = [&] {
		gatherFlights( x, r );
		Crossing q;
		x.gather( q, { { 35, 0, 114 }, { -5, 0, 114 } }, 1, 0 );
		return q;
	};
	auto gather = [&] {
		const auto q = sample();
		check( x.ready() && q.arrived() );
		return q;
	};
	auto cut = [&]( bool newPlayer ) {
		const auto q = sample();
		check( x.changedOwner() && !x.ready() && ( !newPlayer || !q.arrived() ) );
		check( !fire( q ) && x.returns().empty() && !x.delivered().count );
		x.finishFlights();
	};
	auto q = gather();
	world.destroy( machine );
	machine = registerAt( 77 );
	check( !fire( q ) && x.returns().empty() && !x.delivered().count );
	cut( false );
	q = gather();
	world.destroy( player );
	player = registerAt( nell );
	check( !fire( q ) && x.returns().empty() && !x.delivered().count );
	cut( true );
	q = gather();
	check( fire( q ) && x.delivered().addressed == player && x.returns().size() == 1 );
	check( !fire( q ) );
	auto prior = x.injuries( 77 ).vitals().life;
	q = gather();
	world.destroy( machine );
	machine = registerAt( 77 );
	check( !fire( q ) && x.injuries( 77 ).vitals().life == prior );
	cut( false );
	q = gather();
	check( fire( q ) && x.injuries( 77 ).vitals().life < prior );
	x.dismiss( 77 );
	check( !x.injuries( 77 ).active() );
	q = gather();
	world.remove<ContactBody>( player );
	check( !fire( q ) && x.returns().empty() && !x.delivered().count );
	world.destroy( player );
	cut( true );
	q = gather();
	check( !fire( q ) && x.returns().empty() && !x.delivered().count );
}
void compiledProfiles() {
	const auto verify = []( const char* path, Uuid schema, uint32_t count, uint32_t stride, auto read ) {
		std::ifstream file( path, std::ios::binary );
		check( file.good() );
		std::vector<uint8_t> bytes( std::istreambuf_iterator<char>( file ), {} );
		check( resources::valid( bytes, schema, count, stride ) );
		resources::Reader payload(
			std::span<const uint8_t>( bytes ).subspan( resources::header, size_t( count ) * stride ) );
		for ( unsigned i = 0; i < count; ++i )
			read( payload, i );
		check( payload.done() );
		bytes[resources::header] ^= 1;
		check( !resources::valid( bytes, schema, count, stride ) );
	};
	namespace actions = resources::CombatAction;
	namespace profiles = resources::CombatProfile;
	verify( "OrraMetal/Resources/Generated/CombatProfile.orr", profiles::schema, profiles::all.size(), 36,
			[]( auto& r, unsigned i ) {
				auto p = profiles::find( r.uuid() );
				check( p == &profiles::all[i] && r.scalar() == p->data.localPoints &&
					   r.scalar() == p->data.bodyPoints && r.scalar() == p->data.strainPoints &&
					   r.scalar() == p->data.blockScale && r.scalar() == p->data.resistAt );
			} );
	verify( "OrraMetal/Resources/Generated/CombatAction.orr", actions::schema, actions::all.size(), 28,
			[]( auto& r, unsigned i ) {
				auto p = actions::find( r.uuid() );
				check( p == &actions::all[i] && r.scalar() == p->data.cost && r.scalar() == p->data.arms &&
					   r.scalar() == p->data.legs );
				check( !profiles::find( p->uuid ) );
			} );
}
void nativeCoverage() {
	for ( int a = 0; a <= 64; a++ )
		for ( int w = 0; w <= 64; w++ )
			for ( bool broken : { false, true } )
				for ( bool held : { false, true } ) {
					const float armor = a / 64.f, wear = w / 64.f;
					const auto& preset = resources::CombatProfile::Standard.data;
					const graph::CombatCover::Inputs input{ .armor = armor,
															.wear = wear,
															.disabled = broken,
															.held = held,
															.blockScale = preset.blockScale,
															.resistAt = preset.resistAt };
					auto result = graph::CombatCover::evaluate( input );
					graph::CombatCover::Trace trace{};
					auto debug = graph::CombatCover::inspect( input, trace );
					check( debug.blocked == result.blocked && debug.scale == result.scale &&
						   debug.suppress == result.suppress );
					const float coverage = broken ? 0.f : armor * ( 1 - wear );
					check( trace.coverage == coverage );
					bool blocked = held && coverage > 0.f;
					check( result.blocked == blocked && result.suppress == ( blocked || coverage >= .5f ) );
					check( result.scale == ( 1 - coverage ) * ( blocked ? .3f : 1.f ) );
				}
}
void ownerOrder( const City& city, const Cast& cast ) {
	Registry world;
	const auto owner = world.create();
	check( world.bind( nell, owner ) );
	attachContact( world, owner, nell );
	attachPerformance( world, owner );
	auto r = body( true );
	r.parryTarget = 61;
	const auto send = [&]( Rig& rig, const Perception& cue ) {
		check( cue.valid() );
		rig.stepTick( {}, false, city, cast, false, false, cue, false, {}, &world );
	};
	for ( bool replyFirst : { true, false } ) {
		Exchange x;
		const auto binding = x.bind( &world );
		step( x, r );
		check( x.release( effect( replyFirst ? Spell : Hex ) ) &&
			   x.release( effect( replyFirst ? Hex : Spell ) ) );
		step( x, r );
		Perception hit{}, guard{}, load{};
		hit.damage = x.delivered();
		guard.target = 61;
		guard.reply = x.intercept().reply;
		guard.damage.addressed = load.damage.addressed = owner;
		check( hit.damage.count == 1 && guard.reply.returnedBy( 61 ) );
		const auto answer = guard.reply.serial(), loss = hit.damage.records[0].serial;
		check( ( answer < loss ) == replyFirst );
		check( load.damage.support.include( std::max( answer, loss ) + 1, nell, { 1, 0, 0 }, 40, 20, 10 ) );
		auto all = guard;
		all.damage = hit.damage;
		all.damage.support = load.damage.support;
		Rig simultaneous;
		send( simultaneous, all );
		check( simultaneous.guardImpact().serial == answer && simultaneous.injuryEvents().size() == 1 &&
			   simultaneous.injuryEvents().load().serial == load.damage.support.serial &&
			   simultaneous.injuries().vitals().affected( combat::Effect::Curse ) );
		send( simultaneous, all );
		check( !simultaneous.guardImpact().serial && !simultaneous.injuryEvents().loaded() );

		// The same records split across owner intervals are now late.
		Rig late;
		send( late, replyFirst ? hit : guard );
		send( late, replyFirst ? guard : hit );
		check( !late.guardImpact().serial && !late.injuryEvents().loaded() &&
			   late.injuries().vitals().affected( combat::Effect::Curse ) == replyFirst );
		Rig settled;
		send( settled, load );
		send( settled, guard );
		check( !settled.guardImpact().serial );
		send( settled, hit );
		check( !settled.injuryEvents().loaded() && !settled.injuries().active() );
		// An attached address alone cannot authorize a removed body.
		Rig missing;
		check( world.remove<ContactBody>( owner ) );
		send( missing, load );
		check( !missing.injuryEvents().loaded() );
		world.attach<ContactBody>( owner, ContactBody{ nell } );
	}
}
void integration() {
	City city;
	city.stream( V3{} );
	Cast cast;
	ownerOrder( city, cast );
	Rig player;
	Procession game;
	auto r = body( false );
	Registry world;
	auto address = world.create();
	check( world.bind( nell, address ) );
	attachContact( world, address, nell );
	attachPerformance( world, address );
	game.step( SimulationTick, V3{}, r, nullptr, &city, &open, &world );
	check( game.release( effect( Hex ) ) );
	game.step( SimulationTick, V3{}, r, nullptr, &city, &open, &world );
	auto cue = perceive( player, city, cast, game );
	check( cue.valid() && cue.damage.count == 1 && !cue.contact && !cue.target );
	Rig control = player;
	control.stepTick( V2{}, false, city, cast );
	player.stepTick( V2{}, false, city, cast, false, false, cue, false, {}, &world );
	world.destroy( address );
	auto replacement = world.create();
	check( world.bind( nell, replacement ) );
	attachContact( world, replacement, nell );
	attachPerformance( world, replacement );
	Rig fresh;
	fresh.stepTick( V2{}, false, city, cast, false, false, cue, false, {}, &world );
	check( !fresh.injuries().active() && fresh.injuryEvents().empty() );
	check( player.injuries().snapshot().vitals.affected( combat::Effect::Curse ) && !player.speed &&
		   player.injuryEvents().size() == 1 );
	for ( int i = 0; i < anatomy::joints; ++i )
		for ( int j = 0; j < 4; ++j )
			check( simd_all( player.bones[i].columns[j] == control.bones[i].columns[j] ) );
	for ( int i = 0; i < 3; ++i ) {
		r = body( true );
		r.parryTarget = 61;
		game.step( SimulationTick, V3{}, r, nullptr, &city, &open );
		check( game.release( effect( Spell ) ) );
		game.step( SimulationTick, V3{}, r, nullptr, &city, &open );
		auto c = perceive( player, city, cast, game );
		check( c.valid() && c.target == 61 && c.reply.serial() && !c.damage.count && !c.landedStroke );
	}
}
} // namespace
int main() {
	conservation();
	transaction();
	components();
	addresses();
	compiledProfiles();
	nativeCoverage();
	std::puts( "Atomic pairs, generations, component effects and 16900 native coverage cases passed" );
	movingMount::run();
	posture();
	disabledEquipment();
	authority();
	sourceReceipts();
	handclaspReceipts();
	defenses();
	obstacles();
	history();
	mixed();
	contest();
	resonance();
	integration();
	std::puts( "72 defense combinations, cover, retargeting, expiry, replay, physical and status-only delivery "
			   "passed" );
}
