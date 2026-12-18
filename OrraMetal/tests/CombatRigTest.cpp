// Exercise the live fixed tick and both collision sweeps without a renderer.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Enemies/Procession.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using namespace orra;
namespace {
void check( bool ok, const char* reason ) {
	if ( !ok )
		throw std::logic_error( reason );
}

Perception stone( V3 origin, V3 normal, float speed = 5.f ) {
	impact::Hit h{};
	h.serial = 1;
	h.source = 75;
	h.recipient = impact::nell;
	h.shape = { impact::Object::Stone, impact::Action::Strike, 13.f, { 19, 16 } };
	const V3 site = V3{ 0, 0, 112 } - 10.f * normal;
	h.contact = { origin + site, normal, normal * speed, {}, .5f };
	h.site = { site, -normal, anatomy::Thorax };
	Perception cue;
	cue.damage.add( h );
	return cue;
}

void tick( Rig& rig, const City& city, const Cast& cast, const Perception& cue = {} ) {
	rig.stepTick( {}, false, city, cast, false, false, cue );
}

// Derive the expected first displacement from the committed transfer,
// independently of the mobility implementation.
float receiptSpeed( const Rig& rig ) {
	const auto& events = rig.injuryEvents();
	check( events.size() == 1 && rig.injuries().active(), "Missing committed stone contact" );
	const float j = simd_length( events.begin()->response.transfer.impulseNs.xy );
	return 100.f * j / float( rig.supportedMassKg() );
}

void holdThroughContact( const City& city, const Cast& cast ) {
	for ( bool broken : { false, true } ) {
		Recovery rest;
		if ( broken )
			rest.damage.parts[anatomy::CuffL].integrityLoss = .63f;
		Rig rig( rest );
		auto cue = stone( rig.position, V3{ 1, 0, 0 } );
		auto& hit = cue.damage.records[0];
		hit.site.part = anatomy::CuffL;
		hit.guarded = true;
		PlayerIntent input;
		input.pressed = input.held = PlayerIntent::bit( ActionKey::GuardLeft );
		auto advance = [&]( const Perception& sample ) {
			rig.stepTick( V2{}, false, city, cast, false, false, sample, false, input );
			input = input.withoutEdges();
		};
		advance( {} );
		check( rig.combatSample().guard == 1, "Unbound left guard" );
		advance( cue );
		check( rig.injuryEvents().size() == 1, "Missing guard event in the rig" );
		const auto& response = rig.injuryEvents().begin()->response;
		check( response.outcome.guard == ( broken ? combat::Guard::Broken : combat::Guard::Blocked ) &&
				   response.transfer.normalNs > 0 && rig.combatSample().guard == unsigned( !broken ) &&
				   !rig.parryTarget(),
			   "Rig erased the impulse or misread settled protection" );
		const auto first = rig.injuries().vitals().life;
		advance( cue );
		check( !rig.injuryEvents().size() && rig.injuries().vitals().life == first,
			   "Rig charged a blocked contact twice" );
		input = {};
		advance( {} );
		check( !rig.combatSample().guard, "Release retained a block" );
	}
}
void openStreet( const City& city, const Cast& cast ) {
	Rig control;
	tick( control, city, cast );
	Rig left = control, right = control, replay = control, receding = control;
	const auto incoming = stone( V3{}, V3{ 0, 1, 0 } );
	tick( control, city, cast );
	tick( receding, city, cast, stone( V3{}, V3{ 0, 1, 0 }, -5.f ) );
	check( receding.digest() == control.digest() && receding.injuryEvents().empty() &&
			   !receding.injuries().active() && simd_all( control.position == V3{} ) && !control.speed,
		   "Separating contact changed quiet tick" );

	tick( left, city, cast, stone( V3{}, V3{ 0, -1, 0 } ) );
	tick( right, city, cast, incoming );
	tick( replay, city, cast, incoming );
	const float speed = receiptSpeed( right );
	const V3 step{ 0, speed * SimulationTick, 0 };
	check( speed > 0 && receiptSpeed( left ) == speed && std::abs( right.speed - speed ) < .001f &&
			   std::abs( left.speed - speed ) < .001f && simd_distance( left.position, -step ) < .001f &&
			   simd_distance( right.position, step ) < .001f && right.digest() == replay.digest(),
		   "Expected one mirrored horizontal impulse per tick" );

	for ( int i = 1; i <= 2 * SimulationHz; ++i ) {
		const V3 before = right.position;
		tick( right, city, cast );
		// Deliberately submit the original serial after every clear.
		tick( replay, city, cast, incoming );
		if ( i % 2 == 0 )
			replay.pose( ( i + 2 ) * SimulationTick );
		check( right.digest() == replay.digest() && !right.injuryEvents().size() &&
				   !replay.injuryEvents().size(),
			   "Repeated contact or display sample changed the replay" );
		check( !right.airborne() && right.position.z == 0 && right.position.x == 0 &&
				   right.position.y >= before.y && right.yaw == 0,
			   "Recoil redirected or launched the player" );
		if ( i > SimulationHz )
			check( !right.speed && simd_all( right.position == before ), "Recoil did not settle" );
	}
	check( right.position.y > step.y, "No momentum carried into braking" );
	std::printf( "Player recoil %.3f cm/s, first step %.3f cm, settled %.3f cm\n", speed, step.y,
				 right.position.y );
}

// Keep the old 114 cm/s report visible while checking the actual
// summed transfer before friction takes the following step.
void freeBody( const City& city, const Cast& cast ) {
	auto control = Rig{};
	tick( control, city, cast );
	auto strike = [&]( V3 n ) {
		auto cue = stone( control.position, n, 10.f );
		auto& h = cue.damage.records[0];
		h.shape.massKg = 226.79619f;
		h.shape.object = impact::Object::Palm;
		return cue;
	};
	for ( float sign : { 1.f, -1.f } ) {
		for ( float slope : { -.5f, 0.f, .5f } ) {
			auto r = control;
			const auto cue = strike( simd_normalize( V3{ sign, 0, slope } ) );
			tick( r, city, cast, cue );
			const auto& events = r.injuryEvents();
			check( events.size() == 1, "Missing broad transfer" );
			const auto impulse = events.begin()->response.transfer.impulseNs;
			const auto delta = impulse.xy * ( 100.f / float( r.supportedMassKg() ) );
			const float speed = simd_length( delta );
			const float error = simd_distance( r.position.xy, control.position.xy + SimulationTick * delta );
			std::printf( "Mobile speed %.4f prior %.4f observed %.4f first error %.7f up %.4f cm\n", speed,
						 std::min( 114.f, speed ), r.speed, error, float( r.position.z - control.position.z ) );
			check( speed > 114.f && error < .001f && std::abs( r.speed - speed ) < .01f,
				   "Mobile impulse lost to encounter-anchor limit" );
			check( ( slope > 0 ) == r.airborne() && r.position.z >= control.position.z,
				   "Ground support inverted vertical transfer" );
			auto replay = r;
			tick( r, city, cast );
			tick( replay, city, cast, cue );
			check( r.digest() == replay.digest() && replay.injuryEvents().empty(),
				   "A second presentation added another impulse" );
		}
	}
	auto pair = strike( V3{ 1, 0, 0 } );
	auto second = strike( V3{ -1, 0, 0 } ).damage.records[0];
	second.serial = 2;
	second.source++;
	pair.damage.add( second );
	auto held = control;
	tick( held, city, cast, pair );
	check( held.injuryEvents().size() == 2 && simd_all( held.position == control.position ) && held.speed == 0,
		   "Equal opposite transfers should load both sites and leave the root still" );
}

void wall( City& city, const Cast& cast ) {
	const V3 from{ 3500, 2500, 0 };
	city.stream( from );
	const V3 edge = city.collide( from, { 4700, 2500, 0 }, 28 );
	check( simd_all( edge == V3{ 3880 - 28, 2500, 0 } ) && city.floor( edge ) == 0 &&
			   simd_all( city.collide( edge, edge + V3{ 1, 1, 0 }, 28 ) == edge + V3{ 0, 1, 0 } ),
		   "Bell Street wall no longer blocks only X at the player radius" );
	Rig blocked;
	blocked.position = edge;
	tick( blocked, city, cast ); // Complete the station change before the contact tick.
	Rig slide = blocked;
	tick( blocked, city, cast, stone( edge, V3{ 1, 0, 0 } ) );
	check( receiptSpeed( blocked ) > 0 && simd_all( blocked.position == edge ) && !blocked.speed,
		   "Wall did not consume normal momentum" );
	tick( slide, city, cast, stone( edge, V3{ .6f, .8f, 0 } ) );
	const float tangent = .8f * receiptSpeed( slide );
	check( tangent > 0 && std::abs( slide.speed - tangent ) < .001f && slide.position.x == edge.x &&
			   std::abs( slide.position.y - edge.y - tangent * SimulationTick ) < .001f,
		   "Wall failed to preserve tangential momentum" );
	for ( int i = 0; i < SimulationHz; ++i ) {
		tick( blocked, city, cast );
		check( simd_all( blocked.position == edge ) && !blocked.speed, "Clipped impulse returned" );
	}
}
// Run the encounter's own moving mesh and history. Hold the geometry
// fixed while changing only which hand the simulation actually supports.
void encounter( const City& city ) {
	Procession game;
	game.load();
	for ( unsigned side : { 0u, 1u, 2u, 3u } ) {
		game.review( 22 );
		Receiver r{};
		for ( auto& m : r.frame )
			m = matrix_identity_float4x4;
		r.carried = matrix_identity_float4x4;
		r.action.guard = side;
		if ( side != 3u ) {
			r.gloves.body.put( applause::Receipt::Edging, V3{ 18, 0, 174 }, 3.5f, anatomy::Carried );
			r.gloves.body.put( applause::Receipt::Head, V3{ 3, 0, 159 }, 8.6f, anatomy::Head );
		}
		const V3 initial{ 640, 0, 0 };
		unsigned received = 0, returned = 0;
		float peak = 0;
		for ( int k = 0; k < 366; ++k ) {
			game.step( SimulationTick, V3{}, r, nullptr, &city );
			check( game.visible.size() == 1, "Missing encounter body" );
			const auto& actor = game.visible.front();
			peak = std::max( peak, simd_distance( actor.pos, initial ) );
			for ( const auto& h : game.incoming() ) {
				check( h.source == actor.instance && h.site.part == anatomy::Carried &&
						   h.guarded == ( side == 2u ),
					   "Wrong receiving side or source" );
				++received;
			}
			for ( const auto& e : game.enemyEvents() ) {
				check( !e.turned() && e.hit.recipient == actor.instance && e.response.outcome.lost &&
						   game.injuries( actor.instance ).active(),
					   "Missing reciprocal load" );
				++returned;
			}
		}
		const unsigned contacts = side == 3u ? 0u : 1u;
		std::printf( "Court guard %u incoming %u outgoing %u peak displacement %.5f cm\n", side, received,
					 returned, peak );
		check( received == contacts && returned == contacts && ( peak > 0 ) == bool( contacts ),
			   "Incorrect mobile actor response" );
	}
}
void rest( const City& city, const Cast& cast ) {
	// An active listener or a combatant in motion should not quietly
	// heal because their held button happened to have no new edge.
	Rig baseline;
	auto saved = baseline.recovery();
	saved.damage.vitals.lose( 1100, combat::Effect::None, false );
	Rig alert( saved ), quiet( saved );
	Perception cue{};
	cue.target = cue.challenger = 991;
	cue.warning = .6f;
	for ( unsigned i = 0; i < combat::Vitality::delay + 120; ++i ) {
		tick( alert, city, cast, cue );
		tick( quiet, city, cast );
	}
	check( !alert.injuries().atRest() && alert.injuries().vitals().life == 8900 && quiet.injuries().atRest() &&
			   quiet.injuries().vitals().life > 8900,
		   "Threat did not suspend passive recovery" );
	const auto hold = alert.injuries().vitals().life;
	for ( unsigned i = 0; i < 72; ++i )
		alert.stepTick( V2{ .35f, 0 }, false, city, cast );
	check( alert.injuries().vitals().life == hold && !alert.injuries().atRest(),
		   "Moving receiver reclaimed passive points" );
	for ( unsigned i = 0; i < 360; ++i )
		tick( alert, city, cast );
	check( alert.injuries().atRest() && alert.injuries().vitals().life > hold,
		   "Settled support failed to resume passive recovery" );
}
void depleted( const City& city, const Cast& cast ) {
	Rig normal;
	auto state = normal.recovery();
	state.damage.vitals.lose( combat::Vitality::full, combat::Effect::None, false );
	Rig tired( state );
	PlayerIntent input;
	input.pressed = PlayerIntent::bit( ActionKey::Cut );
	auto attempt = [&]( Rig& rig ) { rig.stepTick( V2{}, false, city, cast, false, false, {}, false, input ); };
	attempt( tired );
	attempt( normal );
	check( !tired.combatSample().stroke && normal.combatSample().stroke &&
			   tired.injuries().snapshot().vitals.depleted(),
		   "Depletion did not deny fresh action" );
	for ( unsigned i = 0; i < combat::Vitality::delay; ++i )
		tick( tired, city, cast );
	check( !tired.injuries().snapshot().vitals.depleted(), "Depletion never released" );
	attempt( tired );
	check( tired.combatSample().stroke, "Fresh edge failed after recovery" );
}
} // namespace

int main() {
	City city;
	city.stream( {} );
	const Cast cast{};
	holdThroughContact( city, cast );
	openStreet( city, cast );
	freeBody( city, cast );
	encounter( city );
	depleted( city, cast );
	rest( city, cast );
	wall( city, cast );
}
