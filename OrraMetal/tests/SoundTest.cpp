// CPU only. No audio frameworks, devices or engine assets.
// xcrun clang++ -std=c++20 -Wall -Wextra -Werror -O2 OrraMetal/tests/SoundTest.cpp -o /tmp/orra-sound-check
// /tmp/orra-sound-check
#include "Game/Audio/Sound.hpp"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>

using namespace orra;
namespace {
void Check( bool passed, const char* reason ) {
	if ( !passed )
		throw std::runtime_error( reason );
}
struct Meter {
	double power = 0;
	size_t samples = 0;
	float peak = 0, slew = 0, previous = 0;
	void Add( float x ) {
		Check( std::isfinite( x ) && std::abs( x ) <= .25f, "invalid or unbounded sample" );
		peak = std::max( peak, std::abs( x ) );
		slew = std::max( slew, std::abs( x - previous ) );
		previous = x;
		power += double( x ) * x;
		++samples;
	}
	double RMS() const { return std::sqrt( power / samples ); }
};
struct Stereo {
	Meter left, right;
	void Add( float a, float b ) {
		left.Add( a );
		right.Add( b );
	}
};
constexpr int rate = 48000;
static_assert( rate == ambience::rate );
static_assert( sizeof( SoundDSP ) < 40000 );

Stereo Level( SoundMix mix ) {
	SoundDSP dsp;
	Stereo result;
	float a[240], b[240];
	for ( int i = 0; i < 2 * rate; i += 240 ) {
		dsp.Render( mix, a, b, 240 );
		if ( i >= rate )
			for ( int j = 0; j < 240; j++ )
				result.Add( a[j], b[j] );
	}
	return result;
}
void Districts() {
	SoundListener listener;
	auto room = [&]( const char* name, bool sheltered = false ) {
		return Level( listener.Listen( name, sheltered, 0, 0, {} ) ).left.RMS();
	};
	double street = room( "Bell Street" ), covered = room( "Bell Street", true );
	double quay = room( "Lily Quay" ), sewer = room( "The Black Conduit", true );
	double chapel = room( "Chapel of Lost Hours" );
	Check( street > .002 && street < .02, "outdoor level" );
	Check( quay > street && street > chapel && covered < street * .4 && sewer < covered && sewer > 0,
		   "cover or district response" );
	printf( "RMS street %.6f, covered %.6f, quay %.6f, chapel %.6f, conduit %.6f\n", street, covered, quay,
			chapel, sewer );
}
void Precipitation() {
	using ambience::RainCue;
	auto dry = RainCue{};
	auto storm = RainCue::sample( 1, 0, false, false, 0 );
	auto under = RainCue::sample( 1, 0, true, false, 0 );
	auto quay = RainCue::sample( 1, 0, false, false, 1 );
	Check( dry == RainCue::sample( 0, 0, false, false, 1 ) && dry == RainCue::sample( 1, 0, true, true, 0 ),
		   "False rain" );
	Check( quay != storm && storm != under && storm != RainCue::sample( 0, 1, false, false, 0 ),
		   "Rain projection" );
	try {
		RainCue::sample( NAN, 0, false, false, 0 );
		Check( false, "invalid rain" );
	} catch ( const std::invalid_argument& ) {
	}
	auto measure = []( RainCue cue ) {
		ambience::RainVoice voice;
		Stereo m;
		for ( int i = 0; i < 96000; ++i ) {
			float l = 0, r = 0;
			voice.add( cue, l, r );
			m.Add( l, r );
		}
		return m.left.RMS();
	};
	double exposed = measure( storm ), covered = measure( under ), splash = measure( quay );
	Check( measure( dry ) == 0 && covered > 0 && exposed > covered * 1.7 && exposed > .004 && exposed < .023 &&
			   splash != exposed,
		   "rain output" );
	printf( "Rain only RMS exterior %.6f sheltered %.6f basin %.6f\n", exposed, covered, splash );
}
void MovingAir() {
	SoundListener listener;
	auto calm = listener.Listen( "Lily Quay", false, 0, 0, {} );
	auto air = calm;
	air.air( {} );
	Check( air == calm, "calm control changed" );
	air.air( { 3, -4, 0 } );
	Check( air.windMps == 5 && air.room == calm.room, "wind or room alias" );
	const auto base = Level( calm ).left.RMS(), fresh = Level( air ).left.RMS();
	air.air( { 0, 21, 0 } );
	const auto gale = Level( air ).left.RMS();
	Check( air.windMps == 15 && fresh > base && gale > fresh && gale < 2 * base, "wind gain" );
	air.air( { NAN, 0, 0 } );
	Check( air == calm, "invalid wind reached audio" );
	printf( "Lily Quay wind RMS calm %.6f, 5 m/s %.6f, capped %.6f\n", base, fresh, gale );
}
void Direction() {
	SoundListener listener;
	Check( SoundListener::LampGain( 0, 2 ) == 1 && SoundListener::LampGain( 1050, 1 ) == 0 &&
			   SoundListener::LampGain( 100, 1 ) > SoundListener::LampGain( 600, 1 ),
		   "lamp attenuation" );
	Check( !SoundListener::LampGain( -1, 1 ) && !SoundListener::LampGain( NAN, 1 ) &&
			   !SoundListener::LampGain( 400, INFINITY ),
		   "invalid lamp" );
	auto left = Level( listener.Listen( "Bell Street", true, 1, -1, {} ) );
	auto right = Level( listener.Listen( "Bell Street", true, 1, 1, {} ) );
	Check( left.left.RMS() > 2 * left.right.RMS() && right.right.RMS() > 2 * right.left.RMS(), "lamp stereo" );
}
void Reply() {
	SoundDSP sound, control;
	SoundListener listener;
	ReplyChime chime;
	auto update = [&]( bool call, float side ) {
		chime.Observe( {}, 0, { 7, { 0, side * 100 }, call, call }, {} );
		return listener.Listen( "Flower Station", false, 0, 0, chime );
	};
	auto quiet = update( false, 0 );
	auto note = update( true, -1 );
	Check( quiet.stroke == 0 && note.stroke == 1 && update( true, 1 ).stroke == 1, "held reply repeats" );
	Stereo attack, tail;
	// Remove the same seeded air bed to measure only the chime and its decay.
	for ( int i = 0; i < 4 * rate; i += 240 ) {
		float a[240], b[240], c[240], d[240];
		sound.Render( note, a, b, 240 );
		control.Render( quiet, c, d, 240 );
		for ( int j = 0; j < 240; ++j ) {
			if ( i < rate / 4 )
				attack.Add( a[j] - c[j], b[j] - d[j] );
			if ( i >= 3 * rate )
				tail.Add( a[j] - c[j], b[j] - d[j] );
		}
	}
	Check( attack.left.RMS() > .01 && attack.left.RMS() > attack.right.RMS() * 1.6, "bell direction" );
	Check( tail.left.RMS() < attack.left.RMS() * .12, "bell decay" );
	Check( update( false, 0 ).stroke == 1 && update( true, 1 ).stroke == 2, "second reply did not ring" );
	printf( "Bell left/right RMS %.6f / %.6f, tail %.6f\n", attack.left.RMS(), attack.right.RMS(),
			tail.left.RMS() );
}
void ReplyWindows() {
	ReplyChime chime;
	SoundListener live;
	auto mix = [&]( const SoundListener& listener ) {
		return listener.Listen( "Bell Street", false, 0, 0, chime );
	};
	const ReplyCue quiet{ 5, { 640, 0 }, true, false };
	const ReplyCue witness{ 5, { 640, 0 }, true, true };
	// The first pan at world +Y is on the right when looking down +X.
	const ReplyCue south{ 240002, { 640, 102 }, true, true };
	const ReplyCue north{ 240002, { 640, -102 }, true, true };
	const ReplyCue wrongSide{ 240002, { 640, 102 }, true, false };
	const ReplyCue listen{ 240002, { 640, 102 }, false, false };
	const auto initial = chime.digest();
	chime.Observe( {}, 0, quiet, {} );
	chime.Observe( {}, 0, witness, listen );
	chime.Observe( {}, 0, witness, wrongSide );
	Check( !mix( live ).stroke && initial == chime.digest(), "sound before eligibility or hidden owner" );
	chime.Observe( { 0, 39, 0 }, 0, witness, south );
	const auto first = mix( live );
	Check( first.stroke == 1 && first.bellPan > 0 && chime.digest() != initial, "first pan" );
	const SoundListener take( chime );
	const auto snapshot = chime;
	chime.Observe( { 0, 37, 0 }, 0, witness, wrongSide );
	chime.Observe( { 0, 39, 0 }, 3.14159265f, witness, south );
	Check( mix( live ) == first && !mix( take ).stroke && snapshot.digest() == chime.digest(),
		   "stepping out and back rang twice or a new take replayed the note" );
	chime.Observe( {}, 0, witness, listen );
	chime.Observe( { 0, -39, 0 }, 0, witness, north );
	chime.Observe( {}, 0, {}, {} );
	Check( mix( live ).stroke == 2 && mix( take ).stroke == 1 && mix( live ).bellPan < 0,
		   "one-tick second answer vanished before the draw" );
	chime.Observe( {}, 3.14159265f, {}, north );
	Check( mix( live ).stroke == 3 && mix( live ).bellPan > 0, "camera-relative pan" );
	chime.Observe( {}, 0, witness, {} );
	chime.Observe( {}, 0, quiet, {} );
	chime.Observe( {}, 0, witness, {} );
	Check( mix( live ).stroke == 4, "witness reacquisition rang twice" );
	chime.Observe( {}, 0, { 6, { 640, -107 }, true, true }, {} );
	Check( mix( live ).stroke == 5 && mix( live ).bellPan < 0, "changed owner suppressed" );

	for ( int parity : { 0, 1 } ) {
		ReplyChime a, b;
		for ( int tick = 0; tick < 2; ++tick ) {
			const auto cue = tick == parity ? south : wrongSide;
			a.Observe( {}, 0, {}, cue );
			b.Observe( {}, 0, {}, cue );
			(void)live.Listen( "Bell Street", false, 0, 0, a );
		}
		const auto held = live.Listen( "Bell Street", false, 0, 0, b );
		Check( held.stroke == 1 && held == live.Listen( "Bell Street", false, 0, 0, a ) &&
				   a.digest() == b.digest(),
			   "strike depends on draw cadence" );
	}
}
void Flight() {
	// A live articulated flight. Keep the memorial root fixed while
	// the same insects pass overhead and between the listener and wall.
	Actor actor{};
	actor.action = 4;
	actor.pos = { 640, 0, 0 };
	actor.yaw = 3.14159265f;
	actor.load = { V4{ 640, 0, 0, 0 }, V4{ .88f, .013f, .078f, 1.41f } };
	auto image = [&]( V3 player, float yaw = 0.f, float dismissal = 0.f ) {
		AshAcoustics field;
		field.gather( player, yaw, actor, dismissal );
		return field.levels();
	};
	auto total = []( AshLevels a ) { return int( a[0] ) + a[1] + a[2] + a[3]; };
	const int idle = total( image( {} ) );
	actor.phase = .55f;
	const int rally = total( image( {} ) );
	Check( idle > 0 && rally > idle + 5, "buzz detached from moving bodies" );
	Check( total( image( V3{ -2450, 0, 0 } ) ) == 0 && total( image( {}, 0, 1 ) ) == 0,
		   "swarm retained after departure" );
	const V3 offset{ 0, -234, 0 };
	const auto right = image( offset ), left = image( offset, 3.14159265f );
	Check( right[1] > right[0] && right[3] > right[2], "both rows should be to the right" );
	Check( right[0] == left[1] && right[1] == left[0] && right[2] == left[3] && right[3] == left[2],
		   "listener yaw lost wing direction" );
	SoundListener listener;
	auto mix = listener.Listen( "Bell Street", false, 0, 0, {} );
	SoundDSP on, off;
	auto control = mix;
	mix.flight( right );
	Check( mix.flight() == right && !mix.stroke && !mix.bellPan && mix.live && !mix.sheltered,
		   "flight gain overwrote another channel" );
	Stereo residual;
	float a[240], b[240], c[240], d[240];
	for ( int i = 0; i < rate; i += 240 ) {
		on.Render( mix, a, b, 240 );
		off.Render( control, c, d, 240 );
		for ( int j = 0; j < 240; ++j )
			residual.Add( a[j] - c[j], b[j] - d[j] );
	}
	Check( residual.right.RMS() > .0005 && residual.right.RMS() > 1.1 * residual.left.RMS(),
		   "wing pan did not reach output samples" );
	printf( "Wing image %d to %d, residual L %.6f R %.6f\n", idle, rally, residual.left.RMS(),
			residual.right.RMS() );
}
void Thunder() {
	using ambience::ThunderCue;
	using ambience::ThunderVoice;
	constexpr unsigned block = 800;
	auto project = []( float age, float metres = 220.f, float pan = 1.f, bool roof = false ) {
		return ThunderCue::project( 771u, age, metres, .85f, pan, roof, 6.f );
	};
	const auto near = project( 0 ), far = project( 0, 4000 ), covered = project( 0, 220, 1, true );
	Check( !project( -.001f ).id && !project( 6 ).id && !ThunderCue::project( 0, 0, 1, 1, 0, false, 6 ).id &&
			   !ThunderCue::project( 7, 0, 1, 0, 0, false, 6 ).id,
		   "silent or premature thunder" );
	Check( near.edge > far.edge && near.length < far.length && far.length == 6 * rate &&
			   near.right > far.right && near.right > covered.right && near.right == project( 0, 220, -1 ).left,
		   "thunder perspective" );
	bool rejected = false;
	try {
		(void)project( NAN );
	} catch ( const std::invalid_argument& ) {
		rejected = true;
	}
	Check( rejected, "invalid thunder observation" );

	auto level = []( ThunderCue cue ) {
		Stereo result;
		ThunderVoice voice;
		Check( voice.begin( cue ), "missing thunder onset" );
		for ( uint32_t i = 0; i < cue.length; ++i ) {
			float a = 0, b = 0;
			voice.add( cue, a, b );
			// Measure before the common district reflections and limiter.
			result.left.Add( a * .25f );
			result.right.Add( b * .25f );
		}
		Check( !voice.begin( cue ), "held thunder restarted" );
		return result;
	};
	const auto close = level( near );
	Check( close.right.RMS() > .001 && close.right.RMS() > 3 * close.left.RMS() &&
			   close.right.RMS() > 2 * level( covered ).right.RMS() &&
			   close.right.RMS() > 3 * level( far ).right.RMS(),
		   "thunder direction, range or cover" );

	ThunderVoice full, late;
	Check( full.begin( near ), "missing full roll" );
	for ( int i = 0; i < rate / 2; ++i ) {
		float a = 0, b = 0;
		full.add( near, a, b );
	}
	const auto halfSecond = project( .5f );
	Check( late.begin( halfSecond ), "missing late roll" );
	for ( unsigned i = 0; i < block; ++i ) {
		float a = 0, b = 0, c = 0, d = 0;
		full.add( near, a, b );
		late.add( halfSecond, c, d );
		if ( i >= 100 )
			Check( a == c && b == d, "take restarted a crack" );
	}

	SoundListener ear;
	auto mix = ear.Listen( "Lily Quay", false, .4f, -.5f, {} );
	ListenerSnapshots feed;
	Check( !feed.read().live, "uninitialised listener publication" );
	SoundDSP movie, device;
	std::array<float, block> a{}, b{}, c{}, d{};
	using Clock = std::chrono::steady_clock;
	double totalUs = 0, worstUs = 0;
	for ( int i = -1; i < 360; ++i ) {
		mix.thunder = project( float( i ) / 60, 220, i < 90 ? -1 : 1, i >= 140 );
		feed.publish( {} );
		feed.publish( mix );
		Check( feed.read() == mix && feed.read() == mix, "listener snapshot torn or stale" );
		const auto before = Clock::now();
		movie.Render( mix, a.data(), b.data(), block );
		const double us = std::chrono::duration<double, std::micro>( Clock::now() - before ).count();
		totalUs += us;
		worstUs = std::max( worstUs, us );
		for ( unsigned offset = 0; offset < block; ) {
			auto n = std::min( block - offset, 37u + offset % 103u );
			auto snapshot = feed.read();
			if ( i == -1 )
				snapshot.thunder = {};
			device.Render( snapshot, c.data() + offset, d.data() + offset, n );
			offset += n;
		}
		Check( !std::memcmp( a.data(), c.data(), block * sizeof( float ) ) &&
				   !std::memcmp( b.data(), d.data(), block * sizeof( float ) ),
			   "thunder depends on callback size" );
	}
	printf( "Thunder with room mix per 800 frames, mean %.2f us, worst %.2f us, listener %zu bytes\n",
			totalUs / 361, worstUs, sizeof( SoundMix ) );
}
void Continuity() {
	SoundDSP continuous, split;
	SoundListener listener;
	ReplyChime chime;
	Stereo meter;
	constexpr size_t frames = 4093;
	std::vector<float> a( frames, 1 ), b( frames, 1 ), c( frames ), d( frames );
	continuous.Render( {}, a.data(), b.data(), frames );
	for ( size_t i = 0; i < frames; i++ )
		Check( !a[i] && !b[i], "inactive output" );
	float boundary = 0;
	for ( size_t turn = 0; turn < 48; turn++ ) {
		auto district = ambience::rooms[turn % std::size( ambience::rooms )].name;
		const bool call = turn % 3 == 0;
		chime.Observe( {}, 0, { 2, { 0, turn % 2 ? -100.f : 100.f }, call, call }, {} );
		auto mix = listener.Listen( district, turn % 2, turn % 3 == 1 ? 1 : 0, turn % 2 ? 1 : -1, chime );
		if ( turn % 4 == 1 )
			mix.flight( { 15, 5, 2, 7 } );
		if ( turn % 4 == 2 )
			mix.flight( { 3, 15, 7, 1 } );
		if ( turn % 5 )
			mix.rain = ambience::RainCue::sample( .48f, .24f, turn % 2, false, turn % 3 * .5f );
		continuous.Render( mix, a.data(), b.data(), frames );
		split.Render( mix, nullptr, nullptr, 0 );
		for ( size_t i = 0; i < frames; ) {
			size_t n = std::min( frames - i, 1 + ( i * 71 ) % 569 );
			split.Render( mix, c.data() + i, d.data() + i, n );
			i += n;
		}
		Check( a == c && b == d, "sound depends on callback size" );
		boundary = std::max( { boundary, std::abs( a.front() - meter.left.previous ),
							   std::abs( b.front() - meter.right.previous ) } );
		for ( size_t i = 0; i < frames; i++ )
			meter.Add( a[i], b[i] );
	}
	float peak = std::max( meter.left.peak, meter.right.peak );
	float slew = std::max( meter.left.slew, meter.right.slew );
	printf( "Peak %.6f, largest sample step %.6f, largest control change step %.6f\n", peak, slew, boundary );
	Check( peak < .19f && slew < .06f && boundary < .04f, "abrupt change or lost headroom" );
}
} // namespace
int main() {
	Districts();
	MovingAir();
	Precipitation();
	Direction();
	Reply();
	ReplyWindows();
	Flight();
	Thunder();
	Continuity();
	puts( "Procedural sound CPU checks passed" );
}
