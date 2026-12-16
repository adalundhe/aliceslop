#include "../Controls.hpp"
#include "../TestRoute.hpp"
#include <cassert>

using orra::Controls;

// Only the camera and response hooks of Engine are needed here.
struct Game {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	int answers = 0, cuts = 0;
	bool recording = false;
	int place = '1';
	void reviewMark( uint16_t code ) {
		if ( !recording )
			place = code;
	}
	void answer() { ++answers; }
	void setPortrait( bool close ) {
		++cuts;
		portrait = close;
		yaw = close ? 3.f : 0.f;
		pitch = 0;
		zoom = close ? 0.f : 1.f;
	}
};

struct Frame {
	float forward, side, yaw, pitch, zoom;
	bool sprint, portrait;
	int answers, cuts;
	bool operator==( const Frame& ) const = default;
};

static auto route( unsigned hz, bool stall, double press = .011 ) {
	constexpr double origin = 9200000.125;
	Controls input;
	Game game;
	input.start( origin, 0 );
	std::array<Frame, 600> frames{};
	uint64_t tick = 0;
	double previous = 0;
	auto draw = [&]( double now ) {
		// Deliver only events that occurred by this draw.
		auto arrives = [&]( double time ) { return previous < time && time <= now; };
		if ( arrives( press ) )
			input.key( origin + press, 13, true );
		if ( arrives( .019 ) )
			input.shift( origin + .019, true );
		if ( arrives( .029 ) )
			input.key( origin + .029, 13, false );
		if ( arrives( .030 ) )
			input.shift( origin + .030, false );
		for ( int ms : { 34, 35, 36, 37 } )
			if ( arrives( ms * .001 ) )
				input.key( origin + ms * .001, 14, ms % 2 == 0 );
		if ( arrives( .038 ) )
			input.drag( origin + .038, 10, -20 );
		if ( arrives( .039 ) )
			input.scroll( origin + .039, -2 );
		if ( arrives( .043 ) )
			input.key( origin + .043, 35, true );
		if ( arrives( .050 ) )
			input.drag( origin + .050, 2, 3 );
		if ( arrives( .110 ) )
			input.key( origin + .110, 124, true );
		if ( arrives( .190 ) )
			input.key( origin + .190, 124, false );
		if ( arrives( .250 ) )
			input.key( origin + .250, 35, false );
		const auto due = input.due( origin + now, tick );
		if ( stall && now == .25 )
			assert( due == 30 );
		for ( ; tick < due; ++tick ) {
			const auto cmd = input.consume( tick, game );
			frames.at( tick ) = { cmd.forward, cmd.side,	  game.yaw,		game.pitch, game.zoom,
								  cmd.sprint,  game.portrait, game.answers, game.cuts };
			game.answers = game.cuts = 0;
		}
		previous = now;
	};
	if ( stall )
		draw( .25 );
	for ( unsigned i = 1; i <= 5 * hz; ++i )
		if ( double( i ) / hz > previous )
			draw( double( i ) / hz );
	assert( tick == 600 && input.stats().consumed == 15 && input.stats().late == 0 );
	assert( input.stats().outstandingTicks == 0 && input.stats().pausedSeconds == 0 );
	assert( input.recent( 14 ).tick == uint64_t( press * 120 ) && input.recent( 12 ).tick == 3 );
	assert( input.recent().tick == 29 );
	return frames;
}

static void cadence() {
	const auto ref = route( 120, false );
	for ( int hz : { 10, 30, 60, 120 } ) {
		assert( route( hz, false ) == ref );
		assert( route( hz, true ) == ref );
	}
	const auto shifted = route( 60, true, .011 + 1. / 120. );
	assert( std::mismatch( ref.begin(), ref.end(), shifted.begin() ).first == ref.begin() + 1 );
	for ( size_t i = 0; i < ref.size(); ++i ) {
		assert( ref[i].forward == float( i == 1 || i == 2 ) );
		assert( ref[i].sprint == ( i == 2 ) );
		assert( ref[i].answers == ( i == 4 ? 2 : 0 ) );
		assert( ref[i].cuts == int( i == 5 ) );
	}
	assert( std::abs( ref[4].pitch + .1f ) < 1e-6 && std::abs( ref[4].zoom - 1.026f ) < 1e-6 );
	assert( ref[5].portrait && std::abs( ref[5].yaw - 3.012f ) < 1e-6 );
	assert( std::abs( ref.back().yaw - ( 3.012f + 9 * 1.65f / 120 ) ) < 2e-6 );
}

static void focusAndCamera() {
	Game game;
	Controls input;
	input.shift( 8, true );
	input.key( 8, 126, true );
	input.start( 10, 7200 );
	assert( input.due( 10.01, 7200 ) == 7201 );
	auto cmd = input.consume( 7200, game );
	assert( cmd.sprint && cmd.forward == 1 );
	input.key( 10.011, 2, true );
	input.blur( 10.012 );
	input.start( 15, 7201 );
	assert( std::abs( input.stats().pausedSeconds - ( 5 - 1. / 120. ) ) < 1e-8 );
	assert( input.due( 15.1, 7201 ) == 7213 );
	cmd = input.consume( 7201, game );
	assert( !cmd.sprint && cmd.forward == 0 && cmd.side == 0 );
	assert( input.recent().tick == 7201 && input.recent().event.kind == Controls::Kind::Blur );

	input.key( 15.012, 97, true );
	input.drag( 15.012, 1, 500 );
	input.scroll( 15.012, 500 );
	input.consume( 7202, game );
	assert( game.portrait && game.pitch == .98f && game.zoom == -.65f );
	input.key( 15.020, 0, true );
	input.key( 15.021, 125, true );
	input.key( 15.022, 0, false );
	cmd = input.consume( 7203, game );
	assert( !game.portrait && cmd.forward == -1 && cmd.side == -1 );
	input.key( 15.027, 1, true );
	input.key( 15.028, 125, false );
	input.key( 15.029, 123, true );
	cmd = input.consume( 7204, game );
	assert( cmd.forward == -1 && cmd.side == 0 && game.yaw < 0 );
	input.blur( 15.031 ); // Late delivery applies at the next uncommitted tick.
	input.key( 15.039, 49, true );
	cmd = input.consume( 7205, game );
	assert( input.stats().late == 1 && cmd.forward == 0 && cmd.jump && game.yaw < 0 && game.cuts == 2 );
	// A queued key callback from the old window must not restart movement.
	input.key( 15.030, 13, true );
	input.shift( 15.030, true );
	cmd = input.consume( 7206, game );
	assert( cmd.forward == 0 && !cmd.sprint );
	assert( input.recent().superseded && input.stats().superseded == 2 );
	input.shift( 15.056, true );
	input.consume( 7207, game );
	// flagsChanged can also arrive for unrelated modifiers while Shift is held.
	input.shift( 15.061, true );
	input.shift( 15.063, false );
	cmd = input.consume( 7208, game );
	assert( !cmd.sprint );
	input.key( 15.074, 13, false );
	input.consume( 7209, game );
	input.key( 15.073, 13, true );
	cmd = input.consume( 7210, game );
	assert( cmd.forward == 0 && input.stats().superseded == 3 );
}

static void backlog() {
	Controls input;
	Game game;
	input.start( 0, 0 );
	input.key( .509, 14, true );
	uint64_t tick = 0;
	for ( unsigned batch = 1; batch <= 3; ++batch ) {
		const auto due = input.due( .75, tick );
		assert( due == batch * 30 );
		for ( ; tick < due; ++tick )
			input.consume( tick, game );
		assert( input.stats().outstandingTicks == 90 - tick );
		assert( game.answers == int( batch == 3 ) );
	}
	assert( input.stats().cappedDraws == 2 && input.stats().peakDeferredTicks == 60 );
	assert( input.recent().tick == 61 && input.stats().pausedSeconds == 0 );
}

template <class Error, class Function> static void rejects( Function fn ) {
	try {
		fn();
	} catch ( const Error& ) {
		return;
	}
	assert( false );
}

static void boundaries() {
	Controls input;
	Game game;
	input.start( 0, 0 );
	for ( size_t i = 1; i < Controls::capacity; ++i )
		input.key( .004, 14, true );
	assert( input.due( .1, 0 ) == 12 );
	input.consume( 0, game );
	assert( game.answers == int( Controls::capacity ) - 1 );
	// Cross both ring boundaries, inserting an older event and a tie.
	input.drag( .013, 1, -10 );
	input.drag( .012, 0, 500 );
	input.drag( .013, 1, -10 );
	input.consume( 1, game );
	assert( std::abs( game.pitch - .88f ) < 1e-6 );
	assert( input.recent( Controls::capacity - 1 ).tick == 0 );
	assert( input.recent( 2 ).event.seconds == .012 );
	rejects<std::out_of_range>( [&] { input.recent( Controls::capacity ); } );
	rejects<std::logic_error>( [&] { input.consume( 3, game ); } );
	rejects<std::invalid_argument>( [&] { input.due( .09, 2 ); } );
	for ( size_t i = 0; i <= Controls::capacity; ++i )
		input.key( .019, 13, true );
	assert( input.stats().overflow == 1 && input.stats().peakPending == Controls::capacity );
	rejects<std::overflow_error>( [&] { input.due( .2, 2 ); } );
	Controls invalid;
	invalid.start( 0, 0 );
	invalid.key( -1, 13, true );
	invalid.drag( 0, NAN, 0 );
	invalid.scroll( INFINITY, 0 );
	assert( invalid.stats().invalid == 3 );
	rejects<std::invalid_argument>( [&] { invalid.due( 0, 0 ); } );
}

static void delayedDuringExport() {
	Controls input;
	Game game;
	input.start( 0, 0 );
	input.key( .051, 13, false );
	auto due = input.due( .10, 0 );
	for ( uint64_t i = 0; i < due; ++i )
		input.consume( i, game );
	input.excludeExport( .1, 2.1 );
	input.key( .04, 13, true );
	assert( input.due( 2.11, 12 ) == 13 );
	assert( input.consume( 12, game ).forward == 0 );
	assert( input.recent().superseded );
}

static void delayedBeforeExport() {
	// Both exports block callbacks while the simulation still owes ticks.
	// Delivery after the second export must preserve the original W hold.
	for ( bool delayed : { false, true } ) {
		Controls input;
		Game game;
		input.start( 0, 0 );
		auto movement = [&] {
			input.key( .51, 13, true );
			input.key( .53, 13, false );
		};
		auto camera = [&] {
			input.drag( 1., 1, 0 );	  // During the first pause
			input.drag( 2.81, 1, 0 ); // Between pauses
		};
		if ( !delayed )
			movement();
		uint64_t tick = 0;
		auto draw = [&]( double now ) {
			const auto due = input.due( now, tick );
			for ( ; tick < due; ++tick ) {
				const auto cmd = input.consume( tick, game );
				assert( cmd.forward == float( tick == 61 || tick == 62 ) );
				assert( cmd.jump == ( tick == 104 ) && cmd.dash == ( tick == 109 ) );
				assert( game.yaw == .006f * ( int( tick >= 89 ) + int( tick >= 97 ) ) );
			}
		};
		draw( .75 );
		input.excludeExport( .75, 2.75 );
		if ( !delayed )
			camera();
		draw( 2.875 );
		assert( tick == 60 );
		input.excludeExport( 2.875, 3.875 );
		input.key( 3.91, 5, true );
		input.key( 3., 49, true );
		if ( delayed ) {
			camera();
			movement();
		}
		draw( 4. );
		draw( 4. );
		assert( tick == 120 && input.stats().consumed == 6 && !input.stats().late );
		assert( input.recent( 5 ).tick == 61 && input.recent( 4 ).tick == 63 );
	}
}

static void pauseHistoryBounds() {
	Controls input;
	Game game;
	input.start( 0, 0 );
	for ( size_t i = 0; i < Controls::capacity; ++i )
		input.excludeExport( .25 + i, .75 + i );
	const double now = .25 + Controls::capacity;
	rejects<std::logic_error>( [&] { input.excludeExport( now - .75, now ); } );
	rejects<std::overflow_error>( [&] { input.excludeExport( now, now + .5 ); } );
	assert( input.stats().pausedSeconds == .5 * Controls::capacity );
	// Exactly one interval can retire. The second clock survives wraparound.
	assert( input.due( now, 0 ) == 30 );
	for ( uint64_t tick = 0; tick < 30; ++tick )
		input.consume( tick, game );
	input.excludeExport( now, now + .5 );
	input.key( 1.01, 13, true );
	input.key( 1.03, 13, false );
	for ( uint64_t tick = 30; tick < 90; ) {
		const auto due = input.due( now + .5, tick );
		assert( due == tick + 30 );
		for ( ; tick < due; ++tick )
			assert( input.consume( tick, game ).forward == float( tick == 61 || tick == 62 ) );
	}
}

static void recording() {
	for ( int hz : { 5, 10, 30, 60, 120 } ) {
		Game game;
		Controls input;
		input.start( 0, 0 );
		input.key( .078, 15, true );
		input.key( .083, 15, false );
		input.key( .156, 15, true );
		input.key( .160, 15, false );
		input.key( .18, 13, true );
		input.key( .19, 13, false );
		uint64_t tick = 0;
		double exportTime = 0;
		unsigned edges = 0;
		for ( int i = 1; i <= hz; ++i ) {
			const double now = double( i ) / hz + exportTime;
			const auto due = input.due( now, tick );
			for ( ; tick < due; ++tick ) {
				const auto cmd = input.consume( tick, game );
				// W goes down by boundary 22, then up by 23.
				assert( cmd.forward == float( tick == 21 ) );
				if ( cmd.recordingEdges ) {
					assert( cmd.recordingEdges == 1 );
					assert( tick == ( edges == 0 ? 9 : 18 ) );
					if ( ++edges == 2 ) {
						exportTime = 2.;
						input.excludeExport( now, now + exportTime );
					}
				}
			}
		}
		assert( edges == 2 );
		assert( tick == 120 );
		assert( std::abs( input.stats().pausedSeconds - 2. ) < 1.e-12 );
	}
}

static void recordingLocations() {
	for ( int hz : { 10, 30, 60, 120 } ) {
		for ( double mark : { .077, .080, .090, .182 } ) {
			Game game;
			Controls input;
			input.start( 0, 0 );
			input.key( .078, 15, true );
			input.review( mark, '2' );
			input.key( .084, 15, false );
			input.key( .156, 15, true );
			uint64_t tick = 0;
			for ( int i = 1; i <= hz; ++i ) {
				const auto due = input.due( double( i ) / hz, tick );
				for ( ; tick < due; ++tick ) {
					const auto cmd = input.consume( tick, game );
					if ( cmd.recordingEdges )
						game.recording = !game.recording;
					if ( tick >= 9 && tick <= 18 )
						assert( game.place == ( mark < .078 ? '2' : '1' ) );
				}
			}
			assert( !game.recording && game.place == ( mark < .078 || mark > .16 ? '2' : '1' ) );
		}
	}
}

static void delayedPointer() {
	for ( bool drag : { false, true } ) {
		Controls input;
		Game game;
		input.start( 0, 0 );
		input.key( .010, 13, true );
		input.key( .350, 13, false );
		assert( input.due( .500, 0 ) == 30 );
		for ( uint64_t i = 0; i < 30; ++i ) {
			input.consume( i, game );
			if ( i == 12 )
				input.excludeExport( .5, 2.5 );
		}
		if ( drag )
			input.drag( .3, 10, 0 );
		assert( input.due( 2.51, 30 ) == 60 );
		for ( uint64_t i = 30; i < 60; ++i )
			assert( input.consume( i, game ).forward == float( i < 41 ) );
		assert( ( game.yaw > 0 ) == drag );
	}
}
static void inputRoute() {
	for ( unsigned hz : { 10, 30, 60, 120 } ) {
		Controls input;
		input.start( 0, 0 );
		Game game;
		const orra::TestRoute route( 4 );
		uint64_t tick = 0;
		for ( unsigned i = 1; i <= 4 * hz; ++i ) {
			if ( i >= hz && i < hz + hz / 2 )
				continue;
			auto end = input.due( double( i ) / hz, tick );
			for ( ; tick < end; ++tick ) {
				float before = game.yaw;
				const auto cmd = route.consume( input, tick, game );
				assert( cmd.forward == float( route.forward( tick ) ) );
				assert( std::abs( game.yaw - before - route.turn( tick ) ) < 1.e-7f );
			}
		}
		assert( tick == route.durationTicks && input.stats().cappedDraws > 0 );
	}
}
static void exportBoundary() {
	{
		Controls input;
		Game game;
		input.start( 1, 0 );
		assert( input.due( 1.2, 0 ) == 24 );
		for ( uint64_t i = 0; i < 24; ++i )
			input.consume( i, game );
		input.excludeExport( 1.2, 2.4 );
		assert( input.due( 2.4, 24 ) == 24 && !input.stats().outstandingTicks );
	}
	const double exact = 1.35;
	for ( bool delayed : { false, true } ) {
		for ( double stamp : { exact, std::nextafter( exact, 2. ) } ) {
			Controls input;
			Game game;
			input.start( 1, 0 );
			input.key( 1.010, 13, true );
			if ( !delayed )
				input.key( stamp, 13, false );
			assert( input.due( 1.5, 0 ) == 30 );
			for ( uint64_t i = 0; i < 30; ++i )
				input.consume( i, game );
			input.excludeExport( 1.5, 1.7 );
			if ( delayed )
				input.key( stamp, 13, false );
			assert( input.due( 1.72, 30 ) == 60 );
			for ( uint64_t i = 30; i < 60; ++i )
				assert( input.consume( i, game ).forward == float( i < ( stamp == exact ? 41u : 42u ) ) );
		}
	}
}

static void actionEdges( uint16_t key ) {
	Game game;
	game.portrait = true;
	Controls input;
	input.start( 0, 0 );
	input.key( .001, key, true );
	input.blur( .002 );
	input.key( .010, key, true );
	input.key( .011, key, false );
	input.key( .019, key, true );
	input.key( .027, key, true ); // repeated down without release
	input.key( .047, key, false );
	assert( input.due( .05, 0 ) == 6 );
	for ( uint64_t tick = 0; tick < 6; ++tick ) {
		const auto cmd = input.consume( tick, game );
		const bool pulse = tick == 1 || tick == 2;
		assert( cmd.jump == ( key == 49 && pulse ) && cmd.dash == ( key == 5 && pulse ) );
		assert( cmd.parry == ( key == 3 && pulse ) && game.answers == 0 );
		assert( game.portrait == ( tick == 0 ) );
	}
	assert( game.cuts == 1 );
}

static void dashBacklog() {
	Game game;
	Controls input;
	input.start( 0, 0 );
	input.key( .035, 5, true );
	input.key( .036, 5, false );
	input.key( .035, 49, true );
	input.key( .036, 49, false );
	input.key( .035, 15, true );
	input.blur( .130 );
	assert( input.due( .25, 0 ) == 30 );
	for ( uint64_t tick = 0; tick < 30; ++tick ) {
		const auto cmd = input.consume( tick, game );
		assert( cmd.dash == ( tick == 4 ) && cmd.jump == cmd.dash );
		assert( cmd.recordingEdges == unsigned( tick == 4 ) );
	}
	// A delayed callback from before focus loss cannot restart a burst.
	input.key( .122, 5, true );
	input.key( .262, 5, true );
	assert( input.due( .275, 30 ) == 33 );
	assert( !input.consume( 30, game ).dash && input.recent().superseded );
	assert( input.consume( 31, game ).dash );
	assert( !input.consume( 32, game ).dash );
}

static void shutdownInput() {
	constexpr double start = 9200000.125;
	const double exact = start + 1. / 120., later = std::nextafter( exact, exact + 1. );
	{
		Controls input;
		Game game;
		input.start( start, 40 );
		input.key( exact, 14, true );
		input.key( later, 14, true );
		assert( input.finalDue( exact, 40 ) == 41 );
		input.consume( 40, game );
		assert( game.answers == 1 && input.recent().event.seconds == exact );
		assert( !input.stats().outstandingTicks && input.finalDue( exact, 41 ) == 41 );
	}
	for ( bool future : { false, true } ) {
		Controls input;
		input.start( 0, 0 );
		if ( future )
			input.key( .006, 14, true );
		assert( input.finalDue( .005, 0 ) == 0 );
		assert( !input.stats().consumed && !input.stats().outstandingTicks );
	}
	{
		Controls input;
		Game game;
		input.start( 0, 0 );
		input.key( .001, 14, true ); // Covered by the full tick.
		assert( input.finalDue( .01, 0 ) == 1 );
		input.consume( 0, game );
		assert( game.answers == 1 && !input.stats().outstandingTicks );
	}
	{
		Controls input;
		Game game;
		input.start( 0, 0 );
		input.key( .001, 13, true );
		input.shift( .002, true );
		assert( input.due( .009, 0 ) == 1 );
		assert( input.consume( 0, game ).forward == 1 );
		input.key( .0095, 49, true );
		input.blur( .010 );
		input.key( .0119, 14, true );
		input.key( .012, 15, true );
		input.key( .0121, 14, true ); // Same eligible tick, after the cutoff.
		assert( input.due( .012, 1 ) == 1 );
		assert( input.finalDue( .012, 1 ) == 2 && input.stats().outstandingTicks == 1 );
		const auto cmd = input.consume( 1, game );
		assert( game.answers == 1 && !cmd.forward && !cmd.sprint && !cmd.jump );
		assert( cmd.recordingEdges == 1 && input.recent().event.seconds == .012 );
		assert( input.stats().consumed == 6 && !input.stats().late && !input.stats().outstandingTicks );
		assert( input.finalDue( .012, 2 ) == 2 );
		rejects<std::logic_error>( [&] { input.consume( 2, game ); } );
	}
}

static void shutdownBacklog() {
	Controls input;
	Game game;
	input.start( 0, 0 );
	input.key( .010, 15, true );
	input.key( .012, 15, false );
	input.key( .501, 14, true );
	input.key( .502, 15, true );
	input.key( .503, 14, true );
	uint64_t tick = 0;
	unsigned records = 0;
	double through = .502;
	for ( uint64_t expected : { 30, 60, 61 } ) {
		const auto limit = input.finalDue( through, tick );
		assert( limit == expected && input.stats().outstandingTicks == 61 - tick );
		for ( ; tick < limit; ++tick ) {
			const auto cmd = input.consume( tick, game );
			records += cmd.recordingEdges;
			if ( tick == 1 ) {
				assert( records == 1 );
				input.excludeExport( through, through + 2 );
				through += 2;
			}
		}
		assert( input.stats().outstandingTicks == 61 - tick );
		assert( game.answers == int( tick == 61 ) );
	}
	assert( records == 2 && input.stats().consumed == 4 && input.recent().tick == 60 );
	assert( input.stats().cappedDraws == 2 && input.stats().peakDeferredTicks == 31 );
	assert( input.finalDue( through, tick ) == tick );
	assert( std::abs( input.stats().pausedSeconds - 2. ) < 1.e-12 );
}

static void jumpRoutes() {
	for ( auto name : { "vertical", "forward", "back", "left", "right", "walk", "run", "dash" } ) {
		const std::string_view kind = name;
		const bool dash = kind == "dash", sprint = kind == "run" || dash;
		const bool approach = kind == "walk" || sprint;
		const uint64_t pulse = dash ? 191 : approach ? 120 : 72;
		const float forward = approach || kind == "forward" ? 1 : kind == "back" ? -1 : 0;
		const float side = kind == "left" ? -1 : kind == "right" ? 1 : 0;
		const orra::JumpRoute route( kind );
		assert( route.minimumFrames() == ( dash ? 300 : 180 ) );
		assert( route.defaultFrames() == ( dash ? 330 : 240 ) );
		const unsigned duration = route.defaultFrames() * 2;
		for ( unsigned hz : { 10, 60, 120 } ) {
			Game game;
			game.yaw = 1.57f;
			Controls input;
			input.start( 0, 0 );
			route.queue( input );
			uint64_t tick = 0;
			for ( unsigned i = 1; i <= duration * hz / 120; ++i ) {
				const auto end = input.due( double( i ) / hz, tick );
				for ( ; tick < end; ++tick ) {
					const auto cmd = input.consume( tick, game );
					const bool moving = approach ? tick >= 24 && tick < ( dash ? 360u : 240u ) : tick == pulse;
					assert( cmd.jump == ( tick == pulse ) );
					assert( cmd.dash == ( dash && tick == 122 ) );
					assert( cmd.forward == ( moving ? forward : 0 ) );
					assert( cmd.side == ( moving ? side : 0 ) );
					assert( cmd.sprint == ( moving && sprint ) );
					assert( game.yaw == 1.57f && !game.cuts );
				}
			}
			assert( tick == duration && !input.stats().late );
		}
	}
}
static void playerActions() {
	using orra::ActionKey;
	using orra::PlayerIntent;
	for ( unsigned index = 0; index < Controls::bindings.size(); ++index ) {
		Game game;
		game.portrait = true;
		Controls input;
		input.start( 0., 0 );
		const auto code = Controls::bindings[index];
		const auto key = ActionKey( index );
		input.key( .001, code, true );
		input.key( .002, code, false );
		input.key( .011, code, true );
		input.key( .017, code, true );
		input.blur( .031 );
		input.key( .044, code, true );
		assert( input.due( .4, 0 ) == 30 );
		auto first = input.consume( 0, game ).intent;
		assert( first.tap( key ) && !first.down( key ) && first.valid() &&
				first.pressed == PlayerIntent::bit( key ) );
		assert( !game.portrait && game.cuts == 1 );
		auto held = input.consume( 1, game ).intent;
		assert( held.tap( key ) && held.down( key ) && held == PlayerIntent::unpack( held.word() ) );
		assert( input.consume( 2, game ).intent == held.withoutEdges() );
		assert( !input.consume( 3, game ).intent.any() );
		input.key( .028, code, true ); // delivered after blur
		assert( !input.consume( 4, game ).intent.any() && input.stats().superseded == 1 );
		assert( input.consume( 5, game ).intent == held );
	}
	Game game;
	Controls input;
	input.start( 0., 0 );
	input.key( .001, 7, true );
	input.key( .002, 6, true );
	input.key( .003, 9, true );
	input.stick( .001, .08f, -.08f );
	input.stick( .012, .57f, 0.f );
	input.stick( .019, -1.f, 1.f );
	input.key( .028, 13, true );
	input.key( .039, 13, false );
	input.blur( .046 );
	input.due( .06, 0 );
	auto first = input.consume( 0, game );
	assert( first.intent.pressed == 11 && first.intent.held == 11 && first.side == 0 && first.forward == 0 );
	auto half = input.consume( 1, game );
	assert( std::abs( half.side - .5f ) < 1e-6f && half.forward == 0 && !half.intent.pressed );
	auto diagonal = input.consume( 2, game );
	assert( std::abs( diagonal.side + .70710678f ) < 1e-6f && diagonal.side == -diagonal.forward );
	auto keys = input.consume( 3, game );
	assert( keys.forward == 1 && keys.side == 0 );
	assert( input.consume( 4, game ).forward == diagonal.forward );
	auto stop = input.consume( 5, game );
	assert( !stop.intent.any() && !stop.forward && !stop.side );
	input.stick( .033, 0.f, 1.f );
	assert( !input.consume( 6, game ).forward && input.stats().superseded == 1 );
	input.stick( .07, 1.1f, 0.f );
	try {
		input.due( .08, 7 );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}
// A direction stays held over both changes of pace. The dash has
// its own rising edge and is never manufactured by a modifier.
static void runAndDash() {
	for ( bool crouch : { false, true } ) {
		Controls controls;
		Game game;
		controls.start( 0, 0 );
		if ( crouch )
			controls.key( .001, 7, true );
		controls.key( .001, 13, true );
		controls.shift( .010, true );
		controls.shift( .018, false );
		controls.key( .027, 5, true );
		controls.key( .035, 5, true );
		controls.key( .043, 5, false );
		controls.shift( .052, true );
		controls.key( .052, 5, true );
		controls.blur( .060 );
		assert( controls.due( 8. / 120., 0 ) == 8 );
		for ( unsigned t = 0; t <= 7; ++t ) {
			auto c = controls.consume( t, game );
			assert( c.forward == float( t < 7 ) && c.side == 0 );
			assert( c.sprint == ( t == 1 || t == 6 ) );
			assert( c.dash == ( t == 3 || t == 6 ) );
			assert( c.intent.down( orra::ActionKey::Crouch ) == ( crouch && t < 7 ) );
		}
	}
}

int main() {
	runAndDash();
	playerActions();
	shutdownInput();
	shutdownBacklog();
	actionEdges( 3 );  // F
	actionEdges( 49 ); // Space
	actionEdges( 5 );  // G
	dashBacklog();
	jumpRoutes();
	exportBoundary();
	inputRoute();
	delayedPointer();
	recordingLocations();
	recording();
	delayedDuringExport();
	delayedBeforeExport();
	pauseHistoryBounds();
	cadence();
	focusAndCamera();
	backlog();
	boundaries();
	std::puts( "Fixed input at 10/30/60/120 Hz, delayed events, focus, camera, backlog and bounds passed" );
}
