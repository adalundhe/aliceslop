// A pause from outside, and the end of a session during or just after one, against the game's own input clock.
// The shutdown drain plays every tick the clock calls due. None of them may come from the time spent paused.

#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/RemotePause.hpp"

#include <cstdio>
#include <cstdlib>

using game::orra::runtime::RemotePause;
using orra::Controls;

// Only the camera and response hooks of the engine are needed here.
struct Game {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void reviewMark( uint16_t ) {}
	void answer() {}
	void setPortrait( bool close ) { portrait = close; }
};

static void require( bool holds, const char* what, uint64_t found ) {
	if ( holds )
		return;
	std::fprintf( stderr, "RemotePauseTest: %s, found %llu\n", what, static_cast<unsigned long long>( found ) );
	std::exit( EXIT_FAILURE );
}

// A session of one second's play, then a pause, then its end.
struct Session {
	static constexpr double begin = 9200000.125; // A Mac that has been up for months.
	Controls input;
	Game game;
	RemotePause pause;
	uint64_t tick = 0;
	double now = begin;

	Session() {
		input.start( begin, 0 );
		play( 1. );
	}
	auto batch() {
		return [this]( uint64_t end ) {
			for ( ; tick < end; ++tick )
				(void)input.consume( tick, game );
		};
	}
	void play( double seconds ) {
		now += seconds;
		input.drainThrough( now, batch() );
	}
	// A frame that takes play up again, as Remote::admit does.
	void frame() {
		if ( !pause.on() && pause.wake() )
			input.start( now, tick );
	}
	// Returns the ticks played after the last frame. Remote::finish settles the clock like this.
	uint64_t end( bool settles ) {
		const uint64_t before = tick;
		if ( settles )
			input.start( now, tick );
		input.drainFinal( now, tick, batch() );
		return tick - before;
	}
};

int main() {
	{
		Session one;
		require( one.tick == 120, "one second is 120 ticks", one.tick );
		one.now += .5;
		const uint64_t ran = one.end( one.pause.stale() );
		require( ran == 60, "play that was under way runs to the end", ran );
	}
	{
		Session one;
		(void)one.pause.set( true );
		one.now += 600.;
		const uint64_t ran = one.end( one.pause.stale() );
		require( ran == 0, "ending while paused plays nothing more", ran );
	}
	{
		// Ten minutes without a drawable. The heartbeat answers a resume, and the game is told to end before
		// any frame has taken play up again.
		Session one, unguarded;
		for ( Session* each : { &one, &unguarded } ) {
			(void)each->pause.set( true );
			each->now += 600.;
			require( each->pause.set( false ) && !each->pause.on(), "a resume is taken at once", 0 );
			each->now += .25;
		}
		const uint64_t ran = one.end( one.pause.stale() );
		require( ran == 0, "a resume no frame took up plays nothing of the pause", ran );
		// The control: asked only whether the pause is on, the same end plays all of it.
		const uint64_t wrong = unguarded.end( unguarded.pause.on() );
		require( wrong == 72030, "without that the whole pause would be played", wrong );
	}
	{
		Session one;
		(void)one.pause.set( true );
		one.now += 600.;
		(void)one.pause.set( false );
		one.frame();
		require( !one.pause.stale(), "a frame takes the resume up", 0 );
		one.now += .25;
		const uint64_t ran = one.end( one.pause.stale() );
		require( ran == 30, "play after the resume counts from that frame", ran );
	}
	{
		// Paused again before any frame, and then resumed: still one start, at the frame that plays.
		RemotePause pause;
		require( pause.set( true ) && !pause.set( true ) && pause.set( false ) && pause.set( true ), "each change once", 0 );
		require( !pause.wake() && pause.stale(), "a pause wakes nothing", 0 );
		require( pause.set( false ) && pause.wake() && !pause.wake() && !pause.stale(), "one resume, one start", 0 );
	}
	std::puts( "RemotePauseTest: ALL PASSED" );
}
