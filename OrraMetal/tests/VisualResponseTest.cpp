#include "Game/Characters/Locomotion/VisualResponse.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace orra;
using namespace orra::attention;
namespace {
constexpr float dt = 1.f / 120.f;
const auto& profile = resources::VisualResponse::Nell;
Perception sudden() {
	Perception cue{};
	cue.target = cue.challenger = 71;
	cue.markCm = V3{ 210, 76, 147 };
	cue.interest = .96f;
	cue.warning = .91f;
	cue.breadth = .92f;
	return cue;
}
struct Times {
	int gaze = -1, prepare = -1;
};
Times onset( Response& response, const Perception& cue, float delta = dt ) {
	Times value;
	for ( int i = 0; i < 70; ++i ) {
		auto m = response.observe( cue, delta );
		if ( m.subject && value.gaze < 0 )
			value.gaze = i;
		if ( m.warning > 0 && value.prepare < 0 )
			value.prepare = i;
		assert( !m.warning || ( m.subject == cue.target && m.interest > 0 ) );
	}
	return value;
}
void timing() {
	const auto high = sudden();
	auto small = high;
	small.breadth = .31f;
	Response a( profile ), b( profile ), c( profile ), d( profile ), e( profile );
	auto first = onset( a, high ), near = onset( b, small ), half = onset( c, high, dt * .5f );
	assert( first.gaze > 12 && first.gaze < 22 && first.prepare > first.gaze && first.prepare < 32 );
	assert( near.gaze > first.gaze && near.prepare > first.prepare );
	assert( std::abs( half.gaze - first.gaze * 2 ) <= 1 && std::abs( half.prepare - first.prepare * 2 ) <= 1 );
	auto familiar = high;
	familiar.warning = 0;
	familiar.breadth = 0;
	auto before = onset( d, familiar );
	auto noticed = onset( d, high );
	assert( before.gaze > 0 && before.prepare < 0 && noticed.gaze == 0 && noticed.prepare > 0 &&
			noticed.prepare < first.prepare );
	auto lock = high;
	lock.fixed = true;
	auto fixed = onset( e, lock );
	assert( fixed.gaze == 0 && fixed.prepare == first.prepare );
	std::printf( "120 Hz gaze,prepare fresh %d,%d smaller %d,%d primed %d,%d fixed %d,%d\n", first.gaze,
				 first.prepare, near.gaze, near.prepare, noticed.gaze, noticed.prepare, fixed.gaze,
				 fixed.prepare );
}
void loss() {
	const auto cue = sudden();
	auto second = cue;
	second.target = second.challenger = 72;
	Response eye( profile );
	auto pulse = eye.observe( cue, dt );
	assert( !pulse.interest && !pulse.warning );
	for ( int i = 0; i < 16; ++i )
		assert( !eye.observe( cue, dt ).subject );
	auto replacement = onset( eye, second );
	assert( replacement.gaze > 12 && replacement.prepare > 18 );
	for ( int i = 0; i < 4; ++i ) {
		auto hidden = eye.observe( {}, dt );
		assert( !hidden.interest && !hidden.warning && !hidden.subject && hidden.remembered == 72 );
	}
	auto resume = eye.observe( second, dt );
	assert( resume.subject == 72 && resume.warning == second.warning );
	for ( int i = 0; i < 16; ++i )
		assert( !eye.observe( {}, dt ).interest );
	auto forgotten = eye.observe( second, dt );
	assert( !forgotten.subject && !forgotten.warning );
	for ( int i = 0; i < 15; ++i )
		assert( !eye.observe( second, dt ).subject );
	eye.observe( {}, dt );
	assert( onset( eye, second ).gaze == replacement.gaze );
	assert( !eye.observe( cue, dt ).subject );
}
void distinctOwners() {
	impact::Hit h;
	h.source = 64;
	h.recipient = impact::nell;
	h.serial = 1;
	h.shape = { impact::Object::Palm, impact::Action::Strike, 24.f, { 25, 18 } };
	h.contact = { { 2, 0, 104 }, { 1, 0, 0 }, { 6, 2, 0 }, { 0, 0, 0 }, .375f };
	h.site = { { -3, -24, 103 }, { -1, 0, 0 }, 4 };
	const auto r = impact::evaluate( h, anatomy::tissue( h.site.part ) );
	assert( r.effective() && r.transfer.moving() );
	Perception dark{};
	dark.react( h, r );
	assert( dark.contact > 0 && dark.target == 64 && !dark.visualTarget() && dark.valid() );
	Response eye( profile );
	for ( int i = 0; i < 60; ++i ) {
		const auto signal = eye.observe( dark, dt );
		assert( !signal.subject && !signal.interest && !signal.warning );
	}
	auto mixed = sudden();
	mixed.react( h, r );
	assert( mixed.valid() && mixed.visualTarget() == 71 && mixed.target == 64 && !mixed.challenger );
	for ( int i = 0; i < 60; ++i )
		eye.observe( mixed, dt );
	assert( eye.observe( mixed, dt ).subject == 71 );
	mixed.interest = 0;
	assert( !mixed.valid() );
}
void effects() {
	Observer idle( &profile );
	const auto input = Exposure::read( sudden() );
	const auto event = recognize( input, dt );
	const auto a = event.run( idle ), b = event.run( idle );
	assert( a && b && a.value() == b.value() && idle.state == Recognition{} );
	assert( !recognize( input, 0 ).run( idle ) );
	auto bad = profile.data;
	bad.changeUrgentSec = std::numeric_limits<float>::quiet_NaN();
	assert( !valid( bad ) );
	bad = profile.data;
	bad.prepareQuietSec = .03f;
	assert( !valid( bad ) );
	const Resource<Profile> invalid{ profile.uuid, bad };
	assert( !event.run( Observer( &invalid ) ) );
}
} // namespace
int main() {
	timing();
	loss();
	distinctOwners();
	effects();
}
