#include "Game/Characters/Nell/PlayerSchedule.hpp"
#include "Game/Characters/Nell/EyeField.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace orra;
using namespace orra::player;
namespace {
struct Route {
	Registry world;
	Entity subject = world.create(), camera = world.create();
	Schedule schedule;
	Schedule::Head head{ { 0, 0, 154.92f }, { 1, 0, 0 } };
	Signals signals;
	Support support;
	float level = 0, pupil = 0;
	Incident light{};
	unsigned queries = 0;
	Route() {
		compose( world, subject, camera );
		schedule.reset( world, subject, camera, signals.journal, level, head, light, pupil );
	}
	Schedule::Work step( bool weather = false, bool pulse = false ) {
		auto w = schedule.publish( signals.journal, support, head, weather, pulse );
		schedule.service(
			world, subject, camera, head,
			[this]( auto h ) {
				assert( simd_equal( h.position, head.position ) );
				++queries;
				return light;
			},
			level, pupil );
		signals.journal.begin();
		return w;
	}
};
void controls() {
	Route r;
	const auto input = [&]( Command command ) { return r.schedule.accept( r.world, r.subject, command ); };
	Command held{ { 3, 4 }, true, false, false, false, true, { 0, PlayerIntent::bit( ActionKey::Crouch ) } };
	for ( int i = 0; i < 500; ++i ) {
		const auto a = input( held );
		assert( a.focus && a.sprint && a.intent == held.intent &&
				std::abs( simd_length( a.wish ) - 1 ) < 1.e-6f );
	}
	assert( r.schedule.counters.inputs == 1 );
	held.intent.pressed = held.intent.held;
	input( held );
	input( held );
	assert( r.schedule.counters.inputs == 3 );
	held.intent = {};
	assert( !input( held ).intent.any() );
	held.jump = true;
	assert( input( held ).jump && input( held ).jump );
	assert( r.schedule.counters.inputs == 6 );
	auto invalid = r.subject.send( Control{ Command{ { NAN, 1 } } } );
	auto result = invalid.run( { r.world, {} } );
	assert( !result && std::get<Fault>( result.error() ) == Fault::BadCommand );
	held.intent.pressed = uint16_t( 1 << PlayerIntent::count );
	assert( !r.subject.send( Control{ held } ).run( { r.world, {} } ) );
	assert( !r.camera.send( Follow{ {}, 0 } ).run( { r.world, {} } ) );
	assert( !r.subject.send( Illuminate{ { NAN } } ).run( { r.world, {} } ) );
	assert( r.world.remove<Interaction>( r.subject ) );
	assert( !r.subject.send( Control{} ).run( { r.world, {} } ) );
	auto fresh = Route{};
	fresh.schedule.accept( fresh.world, fresh.subject, {} );
	assert( fresh.world.remove<Locomotion>( fresh.subject ) );
	bool caught = false;
	try {
		fresh.schedule.accept( fresh.world, fresh.subject, {} );
	} catch ( const std::logic_error& ) {
		caught = true;
	}
	assert( caught );
	const auto pending = r.subject.send( Control{} );
	assert( r.world.destroy( r.subject ) );
	assert( !pending.run( { r.world, {} } ) );
}
void still() {
	Route r;
	for ( int i = 0; i < 5400; ++i )
		r.step();
	assert( r.schedule.next() == UINT64_MAX && !r.queries && r.schedule.counters.cameraSteps == 0 &&
			r.schedule.counters.pupilSteps == 0 );
	r.signals.record( Change::Moved );
	auto w = r.step();
	assert( w.relocate && w.checkpoint );
	r.signals.record( Change::Turned );
	w = r.step();
	assert( !w.relocate && w.checkpoint );
	w = r.step();
	assert( !w.relocate && !w.checkpoint );
	r.support = { 80, 0, 80, true };
	r.step();
	assert( std::abs( r.level - 7.6f ) < .001f );
	for ( int i = 0; i < 140; ++i )
		r.step();
	assert( r.level == 40 && r.schedule.next() == UINT64_MAX );
	r.support = { 20, 20, 21, false };
	r.signals.record( Change::Touchdown );
	assert( r.step().checkpoint );
	for ( int i = 0; i < 140; ++i )
		r.step();
	assert( r.level == 21 && r.schedule.next() == UINT64_MAX );
	auto count = r.schedule.counters.cameraSteps;
	for ( int i = 0; i < 1200; ++i )
		r.step();
	assert( count == r.schedule.counters.cameraSteps );
	r.signals.record( Change::Cancel );
	r.signals.journal.begin();
	r.signals.record( Change::Moved );
	bool rejected = false;
	try {
		r.step();
	} catch ( const std::logic_error& ) {
		rejected = true;
	}
	assert( rejected );
}
void adaptation() {
	Route r;
	const auto dark = r.pupil;
	for ( int i = 0; i < 20; ++i )
		r.step();
	r.light = { 0, 6, 1, .9f, false };
	r.step( true );
	assert( r.queries == 1 && r.pupil == dark );
	auto start = r.schedule.localTime(), wake = r.schedule.next();
	assert( wake - start == 22 );
	for ( unsigned t = 1; t < wake - start; ++t ) {
		r.step();
		assert( r.pupil == dark );
	}
	r.step();
	assert( r.pupil < dark );
	for ( int i = 0; i < 120; ++i )
		r.step();
	const auto bright = r.pupil;
	for ( int i = 0; i < 350; ++i )
		r.step();
	assert( r.pupil < bright && r.schedule.next() == UINT64_MAX );
	const auto min = r.pupil;
	r.light = {};
	r.step( true );
	for ( int i = 0; i < 142; ++i )
		r.step();
	assert( r.pupil > min && r.pupil < dark && dark - r.pupil > bright - min );
	for ( int i = 0; i < 1800; ++i )
		r.step();
	assert( r.pupil == dark && r.schedule.next() == UINT64_MAX && r.queries == 2 );
}
void discharge() {
	const V3 eye{ 0, 0, 154.92f }, axis{ 1, 0, 0 };
	weather::Sky sky = weather::Sky::at( 104 * SimulationHz + 63 );
	auto outside = sky.outside( eye );
	const lighting::Daylight strong( outside );
	const auto on = eyeField( strong, eye, axis, 0.f, false ),
			   away = eyeField( strong, eye, -axis, 0.f, false ),
			   roof = eyeField( strong, eye, axis, 0.f, true );
	assert( outside.lightning > .85f && on.directPulse > 0 && on.diffusePulse > 0 );
	assert( away.directPulse == 0 && roof.directPulse == 0 );
	assert( away.diffusePulse == on.diffusePulse && roof.diffusePulse == on.diffusePulse );
	const V3 luma{ .2126f, .7152f, .0722f };
	assert( std::abs( simd_dot( strong.discharge.flux.incident, luma ) -
					  simd_dot( resources::StormLight::CloudToGround.data.incident, luma ) *
						  outside.lightning ) < 1.e-5f );
	Route open, covered, control;
	auto response = [&]( const Incident& s ) {
		return open.subject.send( Illuminate{ s } ).run( Context<fx::Unit>{ open.world, {} } );
	};
	auto invalid = on;
	invalid.directPulse = -.1f;
	assert( !response( invalid ) );
	invalid.diffusePulse = std::numeric_limits<float>::infinity();
	invalid.directPulse = 0;
	assert( !response( invalid ) );
	// Give all three eyes the same initial dim state. Remove only
	// the transient. No camera, render-frame or hardware clock participates.
	float aperture = open.pupil, minOpen = aperture, minRoof = aperture;
	long first = 0;
	for ( unsigned i = 0; i < 2050; i++ ) {
		auto air = weather::Sky::at( 104 * SimulationHz + std::min( i, 96u ) ).outside( eye );
		const lighting::Daylight sample( air );
		const auto lit = eyeField( sample, eye, axis, 0.f, false );
		const auto shade = eyeField( sample, eye, axis, 0.f, true );
		const bool transient = air.lightning > 0.f;
		open.light.directPulse = lit.directPulse;
		open.light.diffusePulse = lit.diffusePulse;
		covered.light.sheltered = true;
		covered.light.diffusePulse = shade.diffusePulse;
		open.step( false, transient );
		covered.step( false, transient );
		control.step( false, transient );
		if ( open.pupil < aperture && !first )
			first = i;
		assert( control.pupil == aperture );
		minOpen = std::min( minOpen, open.pupil );
		minRoof = std::min( minRoof, covered.pupil );
	}
	assert( first == 61 + std::lround( resources::Adaptation::Hazel.data.delaySeconds * SimulationHz ) );
	assert( minOpen < minRoof && minRoof < aperture );
	std::fprintf( stderr, "Pupil recovery %.9f vs %.9f active %d reads %u.\n", open.pupil, aperture,
				  int( open.schedule.next() != UINT64_MAX ), open.queries );
	assert( open.pupil == aperture && covered.pupil == aperture && open.schedule.next() == UINT64_MAX &&
			open.queries <= 12 );
	std::printf(
		"Transient first response %llu, minimum %.6f open / %.6f sheltered / %.6f no pulse, %u samples.\n",
		static_cast<unsigned long long>( first ), minOpen, minRoof, aperture, open.queries );
}
void noisy() {
	Route r;
	auto disturb = []( Route& s, int i ) {
		s.head.position.x = float( i ) * 1.65f;
		s.light.local = i % 20 >= 10 ? 2.f : 0.f;
		s.step( true );
	};
	for ( int i = 0; i < 300; ++i )
		disturb( r, i );
	Route replay = r;
	for ( int i = 300; i < 1000; ++i ) {
		disturb( r, i );
		disturb( replay, i );
		assert( r.schedule.digest( r.world, r.subject ) ==
				replay.schedule.digest( replay.world, replay.subject ) );
		assert( r.pupil == replay.pupil && r.schedule.next() == replay.schedule.next() );
	}
	assert( r.queries == 100 );
	for ( int i = 0; i < 1800; ++i )
		r.step();
	assert( r.schedule.next() == UINT64_MAX && r.queries == 100 );
	std::printf( "Player effects. 5400 unchanged samples slept. %u observations in 1000 changing samples. "
				 "Snapshot matched.\n",
				 r.queries );
}
} // namespace
int main() {
	controls();
	still();
	adaptation();
	discharge();
	noisy();
}