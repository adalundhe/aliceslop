// Direct player input edges, real effort and resolved root travel. Like
// PlantTest this isolated plane is an explicit dry horizontal control.
#include "Game/Runtime/Controls.hpp"
#include "Resources/Generated/CombatEvasion.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Nell/RigComponents.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

using namespace orra;
namespace {
bool obstructed = false;
struct View {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void answer() {}
	void reviewMark( uint16_t ) {}
	void setPortrait( bool p ) { portrait = p; }
};
void check( bool ok, const char* why ) {
	if ( !ok )
		throw std::runtime_error( why );
}
} // namespace
V3 City::collide( V3, V3 to, float ) const {
	if ( obstructed )
		to.x = std::min( to.x, 9.f );
	return to;
}
V3 Cast::collide( V3, V3 to, float ) const {
	return to;
}
float City::landingFloor( V3, V2 ) const {
	return 0;
}
float City::ceiling( V3, float ) const {
	return 50000.f;
}
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 ) const {
	return 0;
}
namespace {
struct Trial {
	City city;
	Cast cast;
	View view;
	Controls input;
	Rig rig;
	uint64_t cursor = 0;
	Trial() { input.start( 0, 0 ); }
	void request( ActionKey k, V2 axis, bool hold = false ) {
		const auto t = double( cursor ) / SimulationHz;
		input.stick( t + .001, axis.y, axis.x );
		const auto key = input.profile.actionBindings[unsigned( k )];
		input.key( t + .002, key, true );
		if ( !hold )
			input.key( t + .003, key, false );
		input.stick( t + .009, 0, 0 );
	}
	void step() {
		check( input.due( ( double( cursor ) + 1.1 ) / SimulationHz, cursor ) == cursor + 1, "input interval" );
		const auto c = input.consume( cursor++, view );
		rig.stepTick( { c.forward, c.side }, c.sprint, city, cast, c.jump, c.dash, {}, c.parry, c.intent );
	}
};
void travel( ActionKey key, int index ) {
	const bool roll = key == ActionKey::Roll;
	const bool neutral = index < 0;
	const float angle = float( index ) * float( M_PI_4 );
	const V2 axis = neutral ? V2{ roll ? 1.f : -1.f, 0 } : V2{ cosf( angle ), sinf( angle ) };
	Trial t;
	const auto& r = t.rig;
	t.request( key, neutral ? V2{} : axis, neutral );
	int samples = 0, begin = 0, end = 0, air = 0;
	uint8_t lifts = 0, plants = 0;
	float low = 1.e6f, peak = 0;
	for ( int n = 0; n < 150; ++n ) {
		t.step();
		check( r.evading() == bool( r.actions() & PlayerIntent::bit( key ) ), "ownership and action differ" );
		if ( r.evading() ) {
			++samples;
			air += r.airborne();
			check( !r.supportedForSave(), "saving a partial transfer" );
			for ( int side = 0; side < 2; ++side ) {
				const auto m = r.bones[10 + 3 * side];
				const auto p = simd_mul( m, V4{ 1.2f, side ? 8.8f : -8.8f, 49.3f, 1.f } );
				check( std::isfinite( simd_length_squared( p ) ), "nonfinite knee" );
				low = std::min( low, r.position.z + p.z - 6.8f );
			}
		}
		peak = std::max( peak, r.speed );
		for ( auto e : r.changes().read() ) {
			using enum player::Change;
			if ( e.key != key )
				continue;
			begin += e.kind == Begin;
			end += e.kind == End;
			if ( e.kind == Lift )
				lifts |= e.sides;
			if ( e.kind == Plant )
				plants |= e.sides;
		}
	}
	const float along = simd_dot( r.position.xy, axis );
	const float across = simd_dot( r.position.xy, V2{ -axis.y, axis.x } );
	std::printf(
		"travel %s %d n%d edges%d/%d feet%d/%d airborne%d along%.3f across%.3f peak%.3f knee%.3f speed%.3f\n",
		roll ? "roll" : "step", index, samples, begin, end, lifts, plants, air, along, across, peak, low,
		r.speed );
	check( samples ==
				   int( ( roll ? resources::CombatEvasion::ShoulderRoll : resources::CombatEvasion::ShortStep )
							.data.duration ) &&
			   begin == 1 && end == 1,
		   "wrong duration or held input repeated" );
	check( lifts == 3 && plants == 3 && air > 0, "unobserved foot changes" );
	check( low >= 0.f, "knee through floor" );
	check( along >= ( roll ? 119.f : 21.f ) && std::abs( across ) < .12f, "wrong requested direction" );
	check( !r.evading() && r.supportedForSave() && r.speed < .1f && std::abs( r.position.z ) < .01f,
		   "unsettled after release" );
	check( r.recovery().valid(), "saved effort invalid" );
}
void interrupted() {
	Trial t;
	t.request( ActionKey::Roll, { 1, 0 } );
	for ( int i = 0; i < 32; ++i )
		t.step();
	check( t.rig.evading(), "missing roll at interruption" );
	const auto saved = t.rig.recovery();
	check( saved.valid() && saved.burst < .999f, "uncharged roll" );
	Rig restored( saved );
	check( !restored.evading() && restored.recovery() == saved, "checkpoint changed effort" );
	t.rig.position = { 400, 80, 0 };
	t.step();
	check( !t.rig.evading() && t.rig.speed < .01f && t.rig.recovery().burst < .999f,
		   "station carried transfer or erased effort" );
	bool cancel = false, ended = false;
	for ( auto e : t.rig.changes().read() ) {
		cancel |= e.kind == player::Change::Cancel;
		ended |= e.kind == player::Change::End && e.key == ActionKey::Roll;
	}
	check( cancel && ended, "lost cancellation" );
}
void denied() {
	for ( auto k : { ActionKey::Step, ActionKey::Roll } ) {
		Trial t;
		obstructed = true;
		t.request( k, { 1, 0 } );
		t.step();
		obstructed = false;
		check( !t.rig.evading() && t.rig.recovery().burst > .999f, "charge past obstruction" );
	}
	Trial t;
	auto low = t.rig.recovery();
	low.form = .01f;
	t.rig = Rig( low );
	t.request( ActionKey::Roll, { 1, 0 } );
	t.step();
	check( !t.rig.evading() && !( t.rig.actions() & PlayerIntent::bit( ActionKey::Step ) ),
		   "unpaid action or substitute" );
}
void collection() {
	const player::FootCourse course{ { 1, 0 }, {}, 60, 60, false };
	const player::ReleaseBudget step{ 1000, 50 };
	const float pace = course.paceCmps();
	check( step.ready( { pace + 30, 40 }, course ), "attainable oblique transfer" );
	check( !step.ready( { pace + 31, 40 }, course ), "double-counted lateral capacity" );
	check( !step.ready( { pace + 51, 0 }, course ), "aligned sprint overrun" );
	check( !step.ready( { -51, 0 }, course ), "reversal overrun" );
	check( step.ready( { 0, 0 }, course ), "refused a stationary launch" );
}
void traction() {
	Registry world;
	auto e = world.create();
	check( world.bind( impact::nell, e ), "actor binding" );
	attachPerformance( world, e );
	physics::traction::Pair marks{};
	marks.foot[0] = { 47, .3f };
	marks.foot[1] = { 69, .8f };
	const auto base = player::treadAcceleration( world, e, 0, 0, 1.f, true, 1 );
	using Event = physics::GroundObservation;
	physics::changeGround( world, { e, {}, 0 }, { Event::Phase::Record, { e, {}, 0, marks } } );
	physics::beginGround( world, e, {}, 0, false, {} );
	auto left = player::treadAcceleration( world, e, 0, 0, 1.f, true, 1 );
	auto right = player::treadAcceleration( world, e, 0, 0, 1.f, true, 2 );
	check( std::abs( left / base - .3f ) < 1.e-4f && std::abs( right / base - .8f ) < 1.e-4f,
		   "forecast used other foot" );
	physics::beginGround( world, e, {}, 0, true, {} );
	check( base == player::treadAcceleration( world, e, 0, 0, 1.f, true, 1 ), "stale footing survived cut" );
}
} // namespace
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	int failures = 0;
	auto test = [&]( auto&& run ) {
		try {
			run();
		} catch ( const std::exception& e ) {
			std::printf( "FAIL %s\n", e.what() );
			++failures;
		}
	};
	for ( auto key : { ActionKey::Step, ActionKey::Roll } )
		for ( int k = -1; k < 8; ++k )
			test( [&] { travel( key, k ); } );
	test( denied );
	test( interrupted );
	test( collection );
	test( traction );
	std::printf( "Evasion controls and material failures %d\n", failures );
	return failures != 0;
}
