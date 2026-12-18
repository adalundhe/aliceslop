// Level Bell Street, real collision, no renderer or save. Tick zero is the jump edge.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include "Game/City/Tape.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include "OrraNightIdle.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace orra;

namespace {
constexpr int hz = 120, ticks = 540;
constexpr float contactCm = .05f, driftCm = .1f;

// The 11 actual ORR2 samples from PlantTest. Below Z=8 Glass.metal uses
// the boot matrix alone. These are CPU probes, not a GPU mesh readback.
const V3 tread[2][11] = { { V3{ -7.5f, -8.8f, .1f }, V3{ -.3f, -8.8f, .1f },
							V3{ 14.22568f, -13.34285f, .19138f }, V3{ 15.51847f, -12.94486f, .23153f },
							V3{ 16.67975f, -12.45091f, .31072f }, V3{ 17.69258f, -11.86505f, .43094f },
							V3{ 18.54220f, -11.19970f, .58452f }, V3{ 19.21622f, -10.47643f, .75190f },
							V3{ 19.70481f, -9.72379f, .90443f }, V3{ 20.00084f, -8.97260f, 1.01165f },
							V3{ 20.1f, -8.25f, 1.05029f } },
						  { V3{ -7.5f, 8.8f, .1f }, V3{ -.3f, 8.8f, .1f }, V3{ 14.22568f, 4.22018f, .19138f },
							V3{ 15.51847f, 4.56160f, .23153f }, V3{ 16.67975f, 4.95564f, .31072f },
							V3{ 17.69258f, 5.39318f, .43094f }, V3{ 18.54220f, 5.87016f, .58452f },
							V3{ 19.21622f, 6.38854f, .75190f }, V3{ 19.70481f, 6.95459f, .90443f },
							V3{ 20.00084f, 7.57466f, 1.01165f }, V3{ 20.1f, 8.25f, 1.05029f } } };

void require( bool condition, const char* message, int tick ) {
	if ( !condition )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( tick ) );
}

struct Peak {
	float cm = 0;
	int tick = 0;
	void add( float distance, int n ) {
		if ( distance > cm )
			*this = { distance, n };
	}
};

// Stay with the same vertex while it is near the floor. The lowest point
// can switch from heel to toe and hide a slide of the individual patches.
struct Patch {
	V2 first{}, last{};
	float path = 0;
	bool down = false;
	void track( V3 p, int n, Peak& drift, Peak& travel ) {
		if ( std::abs( p.z ) > contactCm ) {
			down = false;
			return;
		}
		if ( !down ) {
			first = last = p.xy;
			path = 0;
		}
		down = true;
		path += simd_distance( last, p.xy );
		drift.add( simd_distance( first, p.xy ), n );
		travel.add( path, n );
		last = p.xy;
	}
};

struct Leg {
	V3 hip{}, knee{}, ankle{}, wrist{}, sole[11]{};
	float gap = 1.e6f;
	float pole = 0, socketError = 0, restError = 0;
};
struct Sample {
	V3 root{};
	float yaw = 0, phase = 0, speed = 0, seat = 0, yoke = 0;
	Leg leg[2];
	float low() const { return std::min( leg[0].gap, leg[1].gap ); }
};

Sample measure( const Rig& rig, const City& city, int n ) {
	const auto finite = []( V4 v ) { return std::isfinite( simd_reduce_add( v ) ); };
	for ( const auto& m : rig.bones ) {
		for ( V4 column : m.columns )
			require( finite( column ), "nonfinite bone", n );
		require( std::abs( simd_determinant( m ) - 1 ) < .001f, "nonrigid bone", n );
	}
	for ( V4 v : rig.muscles )
		require( finite( v ) && simd_reduce_min( v ) >= 0 && simd_reduce_max( v ) <= 1.001f,
				 "invalid activation", n );
	for ( V4 v : rig.skirt )
		require( finite( v ), "nonfinite skirt", n );
	for ( V4 v : rig.hair )
		require( finite( v ), "nonfinite hair", n );
	require( finite( simd_make_float4( rig.position, rig.yaw ) ) &&
				 finite( V4{ rig.speed, rig.phase, rig.breath, rig.flush } ) && std::isfinite( rig.yokeWeight ),
			 "nonfinite rig", n );
	require( rig.supportZ() == 0 && city.floor( rig.position ) == 0, "off level support", n );
	require( rig.position.z >= 0 && ( rig.airborne() || rig.position.z == 0 ), "root off support", n );
	const auto local = [&]( int slot, V3 bind ) {
		return simd_mul( rig.bones[slot], simd_make_float4( bind, 1 ) ).xyz;
	};
	const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
	const auto world = [&]( V3 p ) { return rig.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z }; };
	Sample out;
	out.root = rig.position;
	out.speed = rig.speed;
	out.yaw = rig.yaw;
	out.phase = rig.phase;
	out.yoke = rig.yokeWeight;
	for ( int side = 0; side < 2; ++side ) {
		auto& l = out.leg[side];
		const int slot = 9 + 3 * side;
		const float sign = side ? 1.f : -1.f, y = 8.8f * sign;
		const V3 hip = local( slot, V3{ 0, y, 86 } ), knee = local( slot + 1, V3{ 1.2f, y, 49.3f } ),
				 ankle = local( slot + 2, V3{ -.8f, y, 10 } );
		l.hip = world( hip );
		l.knee = world( knee );
		l.ankle = world( ankle );
		l.wrist = world( local( 5 + 3 * side, V3{ 8.015f, sign * 26.673f, 88.668f } ) );
		const V3 axis = simd_normalize( ankle - hip );
		l.pole = simd_normalize( knee - hip - axis * simd_dot( knee - hip, axis ) ).x;
		require( std::isfinite( l.pole ), "degenerate knee", n );
		l.socketError = simd_distance( hip, local( 0, V3{ 0, y, 86 } ) );
		const auto rest = OrraNightIdle::Frames[0].Side[side].Ankle;
		l.restError = simd_distance( ankle, V3{ float( rest.X ), float( rest.Y ), float( rest.Z ) } );
		for ( int j = 0; j < 11; ++j ) {
			const auto p = world( local( slot + 2, tread[side][j] ) );
			require( std::isfinite( simd_reduce_add( p ) ) && city.floor( { p.x, p.y, 0 } ) == 0,
					 "invalid tread or surface", n );
			l.sole[j] = p;
			l.gap = std::min( l.gap, p.z );
		}
	}
	out.seat = ( out.leg[0].hip.z + out.leg[1].hip.z ) * .5f;
	return out;
}

enum class Fault { None, Pole, Length, Missing, Sliding, Listening };

Fault checkLeg( const Leg& leg, const Leg* quiet ) {
	if ( leg.pole < -.25f )
		return Fault::Pole;
	if ( quiet ) {
		if ( std::abs( leg.gap ) > contactCm )
			return Fault::Missing;
		for ( int j = 0; j < 11; ++j )
			if ( simd_distance( leg.sole[j], quiet->sole[j] ) > driftCm )
				return Fault::Sliding;
		if ( leg.restError > .02f )
			return Fault::Listening;
	}
	if ( std::abs( simd_distance( leg.hip, leg.knee ) - std::hypot( 36.7f, 1.2f ) ) > .05f ||
		 std::abs( simd_distance( leg.knee, leg.ankle ) - std::hypot( 39.3f, 2.f ) ) > .05f )
		return Fault::Length;
	return Fault::None;
}

// Inject one bad sample into an otherwise valid final stance. Reflecting
// the knee across its axis leaves both segment lengths unchanged.
void negatives( const Rig& rig, const City& city, const Sample& last ) {
	const int n = ticks - 1;
	const Leg& quiet = last.leg[1];
	auto bad = rig;
	bad.bones[14].columns[3].x += 3;
	require( checkLeg( measure( bad, city, n ).leg[1], &quiet ) == Fault::Sliding, "missed tread drift", n );
	bad = rig;
	bad.bones[14].columns[3].z += 3;
	require( checkLeg( measure( bad, city, n ).leg[1], &quiet ) == Fault::Missing, "missed lost contact", n );
	bad = rig;
	const V3 axis = simd_normalize( quiet.ankle - quiet.hip );
	const V3 thigh = quiet.knee - quiet.hip;
	bad.bones[13].columns[3].xyz -= 2.f * ( thigh - axis * simd_dot( thigh, axis ) );
	require( checkLeg( measure( bad, city, n ).leg[1], nullptr ) == Fault::Pole, "missed knee flip", n );
	bad = rig;
	bad.bones[5].columns[3].x = std::numeric_limits<float>::quiet_NaN();
	try {
		(void)measure( bad, city, n );
	} catch ( const std::runtime_error& e ) {
		if ( std::string( e.what() ).starts_with( "nonfinite bone" ) )
			return;
		throw;
	}
	throw std::runtime_error( "missed nonfinite wrist" );
}

enum class Exit { Pulse, Ascent, Descent, Carry, Movie };
struct Observation {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void reviewMark( uint16_t ) { throw std::logic_error( "Unexpected marker" ); }
	void setPortrait( bool ) { throw std::logic_error( "Unexpected camera cut" ); }
	void answer() { throw std::logic_error( "Unexpected answer" ); }
};
struct Trial {
	const char* name;
	int approach;
	bool sprint;
	Exit exit;
	float strength = 1;
};

struct Events {
	int first = -1, apex = -1, contact = -1;
};

int inspect( const Trial& trial, V2 direction, const std::vector<Sample>& samples, const Events& e ) {
	const auto [first, apex, land] = e;
	require( first >= 3 && first < hz && apex > first && land > apex && land - first >= 20 &&
				 land - first <= hz,
			 "expected preparation, ascent, descent and contact", first );
	const auto* f = samples.data() + 1; // f[-1] is the last pose before input.
	const auto& top = f[apex];
	const float intendedSpeed = trial.approach ? trial.strength * ( trial.sprint ? 540.f : 118.f ) : 0.f;
	require( std::abs( f[-1].speed - intendedSpeed ) < .25f * intendedSpeed + .01f, "wrong approach speed",
			 -1 );
	const V2 travel = f[land].root.xy - f[first].root.xy;
	const V2 flightStep = f[first].root.xy - f[first - 1].root.xy;
	const float along = simd_dot( travel, direction );
	const float cross = simd_dot( travel, V2{ -direction.y, direction.x } );
	int bend = -1, catchLow = land;
	Peak drift, path, hip, knee[2], ankle[2], wrist, socket, penetration;
	Patch patch[2][11];
	float gError = 0, pole = 1, phase = 0;
	int gravityTick = 0;
	for ( int n = 0; n < ticks; ++n ) {
		const auto& frame = f[n];
		const auto& prev = f[n - 1];
		const bool quiet = n >= ticks - hz - 1;
		if ( n < first && frame.seat < f[bend].seat )
			bend = n;
		if ( n > land && n <= land + 40 && frame.seat < f[catchLow].seat )
			catchLow = n;
		if ( n < land )
			require( std::abs( std::remainder( frame.yaw - f[-1].yaw, 2 * PI ) ) < .01f,
					 "facing changed during the jump", n );
		if ( n > first && n < land ) {
			phase = std::max( phase, std::abs( std::remainder( frame.phase - f[first].phase, 2 * PI ) ) );
			require( phase < .001f, "ground gait advanced in flight", n );
			require( simd_distance( frame.root.xy - prev.root.xy, flightStep ) < .01f,
					 "airborne velocity changed", n );
			if ( frame.root.z > 5 )
				require( frame.low() > contactCm, "boot touching during flight", n );
			if ( n > first + 1 ) {
				const float acceleration =
					( ( frame.root.z - prev.root.z ) - ( prev.root.z - f[n - 2].root.z ) ) * hz * hz;
				const float error = std::abs( acceleration + 981.f );
				if ( error > gError ) {
					gError = error;
					gravityTick = n;
				}
			}
		}
		if ( quiet )
			require( frame.speed == 0 && frame.yoke > .99f && simd_distance( frame.root, prev.root ) < .01f,
					 "unsettled final second", n );
		for ( int side = 0; side < 2; ++side ) {
			const auto& leg = frame.leg[side];
			const auto& old = prev.leg[side];
			const auto fault = checkLeg( leg, quiet ? &f[ticks - hz - 1].leg[side] : nullptr );
			if ( fault != Fault::None ) {
				constexpr const char* names[] = { "",
												  "reversed knee",
												  "segment length",
												  "lost contact",
												  "sliding boot",
												  "wrong Listening mark" };
				std::fprintf( stderr, "%s leg, gap %.4f cm, pole %.3f, mark error %.4f cm\n", side ? "R" : "L",
							  leg.gap, leg.pole, leg.restError );
				require( false, names[int( fault )], n );
			}
			hip.add( simd_distance( leg.hip, old.hip ), n );
			knee[side].add( simd_distance( leg.knee, old.knee ), n );
			ankle[side].add( simd_distance( leg.ankle, old.ankle ), n );
			wrist.add( simd_distance( leg.wrist, old.wrist ), n );
			socket.add( leg.socketError, n );
			penetration.add( -leg.gap, n );
			pole = std::min( pole, leg.pole );
			require( leg.ankle.z < leg.hip.z + 20, "ankle above hip", n );
			for ( int j = 0; j < 11; ++j )
				patch[side][j].track( leg.sole[j], n, drift, path );
		}
	}
	const float prep = f[-1].seat - f[bend].seat, yield = f[land].seat - f[catchLow].seat;
	const auto& departure = f[first - 1];
	if ( trial.sprint && trial.strength == 1 ) {
		const auto alongGap = [&]( V3 a, V3 b ) { return simd_dot( a.xy - b.xy, direction ); };
		const auto& a = top.leg[0];
		const auto& b = top.leg[1];
		const float knees = alongGap( a.knee, b.knee ), arms = alongGap( a.wrist, b.wrist );
		std::printf( " apex knees L-R %.1f wrists L-R %.1f", knees, arms );
		require( std::abs( knees ) > 25 && arms * knees < 0 && std::abs( arms ) > 7,
				 "missing opposite arm drive", apex );
	}
	const float split = departure.leg[0].gap - departure.leg[1].gap;
	const float exitDistance = simd_dot( f[land + 48].root.xy - f[land].root.xy, direction );
	std::printf( " %s %d  entry %.1f cm/s  bend %d/%.1f  air %d-%d-%d  rise %.1f  travel %.1f/%.2f  exit %.1f  "
				 "yield %d/%.1f"
				 "  departure L/R %.2f/%.2f  apex clear %.2f  landing L/R %.2f/%.2f"
				 "  drift %.3f@%d path %.3f  penetration %.3f@%d"
				 "  hip %.2f  knee L/R %.2f@%d/%.2f@%d  ankle L/R %.2f@%d/%.2f@%d  wrist %.2f@%d"
				 "  socket %.3f  pole %.2f  g error %.2f  gait %.3f\n",
				 trial.name, trial.approach, f[-1].speed, bend, prep, first, apex, land, top.root.z, along,
				 cross, exitDistance, catchLow, yield, departure.leg[0].gap, departure.leg[1].gap, top.low(),
				 f[land].leg[0].gap, f[land].leg[1].gap, drift.cm, drift.tick, path.cm, penetration.cm,
				 penetration.tick, hip.cm, knee[0].cm, knee[0].tick, knee[1].cm, knee[1].tick, ankle[0].cm,
				 ankle[0].tick, ankle[1].cm, ankle[1].tick, wrist.cm, wrist.tick, socket.cm, pole, gError,
				 phase );
	require( drift.cm < driftCm && path.cm < driftCm, "grounded tread moved", drift.tick );
	require( gError < 3, "vertical root acceleration", gravityTick );
	require( top.root.z > 7 && top.low() > 5, "missing jump clearance", apex );
	require( std::abs( departure.low() ) < 1, "no takeoff contact", first - 1 );
	require( std::abs( f[land].low() ) < 1, "no landing contact", land );
	require( penetration.cm < 1, "boot through ground", penetration.tick );
	require( socket.cm < .1f, "detached hip socket", socket.tick );
	require( hip.cm < 12, "hip discontinuity", hip.tick );
	require( wrist.cm < 20, "wrist discontinuity", wrist.tick );
	for ( int i = 0; i < 2; ++i ) {
		require( knee[i].cm < 16, "knee discontinuity", knee[i].tick );
		require( ankle[i].cm < 20, "ankle discontinuity", ankle[i].tick );
	}
	if ( trial.approach == 0 ) {
		require( prep > 2 && bend > 0 && bend < first - 1, "missing supported bend", bend );
		require( yield > 1 && catchLow > land, "missing absorption", catchLow );
	}
	if ( simd_length( direction ) == 0 ) {
		for ( int n = 0; n < ticks; ++n )
			require( simd_distance( f[n].root.xy, f[-1].root.xy ) < .01f, "vertical jump travelled", n );
	} else {
		require( along > 10 && std::abs( cross ) < 1 + .05f * along, "wrong travel direction", land );
		if ( trial.exit == Exit::Carry )
			require( exitDistance > 15 && f[land + 48].speed > 40, "lost running exit", land + 48 );
	}
	return split > 1 ? 1 : split < -1 ? 2 : 0;
}

int run( const City& city, const Cast& cast, const Trial& trial, int degrees ) {
	const float angle = degrees * PI / 180.f;
	const V2 direction = degrees < 0 ? V2{} : simd_normalize( V2{ cosf( angle ), sinf( angle ) } );
	const V2 wish = direction * trial.strength;
	const bool vertical = degrees < 0;
	const bool verifyReplay = vertical || ( degrees == 0 && trial.exit == Exit::Carry );
	Rig rig, replay;
	if ( trial.approach && trial.exit != Exit::Movie ) {
		rig.yaw = angle;
		if ( trial.sprint ) {
			// Centre the approach and exit on the crossing, clear of the
			// street lamps on the NW-SE diagonal and the NE stairwell.
			rig.position.xy = -480.f * direction;
			if ( degrees % 90 )
				rig.position.x += direction.x * direction.y > 0 ? -200.f : 150.f;
		}
		replay.position = rig.position;
		replay.yaw = angle;
	}
	std::vector<Sample> samples;
	samples.reserve( ticks + 1 );
	Events e;
	Controls controls;
	Observation game;
	const bool film = trial.exit == Exit::Movie;
	if ( film ) {
		controls.start( 0, 0 );
		JumpRoute( trial.name ).queue( controls );
	}
	const int start = film ? -int( JumpRoute( trial.name ).jumpTick() ) : -std::max( 48, trial.approach );
	int release = trial.exit == Exit::Pulse ? 1 : 2 * hz;
	for ( int n = start; n < ticks; ++n ) {
		const bool moving = n >= -trial.approach && n < release;
		V2 input = moving ? wish : V2{};
		bool sprint = moving && trial.sprint;
		bool dash = false;
		if ( film ) {
			controls.due( double( n - start + 1 ) / hz, n - start );
			const auto cmd = controls.consume( n - start, game );
			require( cmd.jump == ( n == 0 ), "movie jump edge mismatch", n );
			input = worldWish( 0, cmd.forward, cmd.side );
			sprint = cmd.sprint;
			dash = cmd.dash;
		}
		if ( vertical && n == 0 ) {
			Rig missed = rig;
			missed.stepTick( input, sprint, city, cast );
			rig.stepTick( input, sprint, city, cast, true );
			require( missed.digest() != rig.digest(), "lost edge from simulation digest", n );
		} else
			rig.stepTick( input, sprint, city, cast, n == 0, dash );
		const float time = float( n - start + 1 ) / hz;
		rig.pose( time );
		if ( verifyReplay ) {
			replay.stepTick( input, sprint, city, cast, n == 0, dash );
			require( rig.digest() == replay.digest(), "first replay divergence", n );
			// Sample the second projection sparsely. The simulation still writes
			// the full pose every tick, so compare the omitted render fields too.
			if ( n % 7 == 0 )
				replay.pose( time );
			for ( int bone = 0; bone < 18; ++bone )
				for ( int col = 0; col < 4; ++col )
					require( simd_equal( rig.bones[bone].columns[col], replay.bones[bone].columns[col] ),
							 "first pose divergence", n );
		}
		if ( vertical && e.first >= 0 && n == e.first + 4 ) {
			Rig repeat = rig;
			repeat.stepTick( {}, false, city, cast, true );
			Rig single = rig;
			single.stepTick( {}, false, city, cast );
			require( single.digest() == repeat.digest(), "accepted midair jump", n + 1 );
		}
		if ( n >= -1 )
			samples.push_back( measure( rig, city, n ) );
		if ( rig.airborne() && trial.exit == Exit::Movie && n == e.first + 5 ) {
			const auto loadedBreath = rig.breath;
			auto cut = rig;
			cut.position = V3{ 100, 25, 0 };
			cut.yaw = 0;
			cut.stepTick( {}, false, city, cast );
			require( !cut.airborne() && cut.speed == 0 && simd_equal( cut.position, V3{ 100, 25, 0 } ),
					 "motion crossed a station cut", n );
			require( std::abs( cut.breath - loadedBreath ) < .01, "cut reset breathing", n );
		}
		if ( rig.airborne() ) {
			require( n >= 0 && e.contact < 0, "unexpected second takeoff", n );
			if ( e.first < 0 ) {
				e.first = n;
				if ( trial.exit == Exit::Ascent )
					release = n + 5;
			}
			if ( e.apex < 0 || rig.position.z > samples[e.apex + 1].root.z )
				e.apex = n;
			if ( trial.exit == Exit::Descent && n == e.apex + 3 )
				release = n + 1;
		} else if ( e.first >= 0 && e.contact < 0 ) {
			e.contact = n;
			if ( trial.exit == Exit::Carry )
				release = n + 54;
		}
	}
	if ( vertical )
		negatives( rig, city, samples.back() );
	return inspect( trial, direction, samples, e );
}
} // namespace

int main() {
	City city;
	city.stream( {} );
	const Cast cast;
	int failures = 0, leads = 0;
	auto check = [&]( Trial t, int degrees ) {
		try {
			std::printf( "heading %d", degrees );
			const int lead = run( city, cast, t, degrees );
			if ( t.sprint && t.strength == 1 )
				leads |= lead;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "\nJump %s approach %d heading %d failed, %s\n", t.name, t.approach, degrees,
						  e.what() );
			++failures;
		}
	};
	std::puts(
		"Bell Street jump. 120 Hz, distances in cm, peaks per tick, g error in cm/s², gait in radians." );
	check( { "vertical", 0, false, Exit::Pulse }, -1 );
	for ( int degrees = 0; degrees < 360; degrees += 45 ) {
		check( { "standing", 0, false, Exit::Pulse }, degrees );
		check( { "walk through", 145, false, Exit::Carry }, degrees );
		check( { "jog release", 108, true, Exit::Descent, .55f }, degrees );
		check( { "run through", 85, true, Exit::Carry }, degrees );
	}
	// A half-stride offset on each gait. Prove the supporting leg changed
	// from the two final tread heights instead of inferring it from the clock.
	check( { "walk release", 215, false, Exit::Ascent }, 0 );
	check( { "run release", 127, true, Exit::Ascent }, 0 );
	check( { "walk", 96, false, Exit::Movie }, 0 );
	check( { "run", 96, true, Exit::Movie }, 0 );
	check( { "forward", 0, false, Exit::Movie }, 0 );
	check( { "vertical", 0, false, Exit::Movie }, -1 );
	check( { "back", 0, false, Exit::Movie }, 180 );
	check( { "left", 0, false, Exit::Movie }, 270 );
	check( { "right", 0, false, Exit::Movie }, 90 );
	if ( leads != 3 ) {
		std::fprintf( stderr, "Both sprint takeoff legs were not observed (mask %d)\n", leads );
		++failures;
	}
	return failures ? 1 : 0;
}
