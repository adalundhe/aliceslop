// Standalone 120 Hz flat-floor checks. See ../Plant.md for the build command.
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Characters/Garments/ClothSurface.h"
#include "Game/Enemies/Cast.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include "tests/Markers.hpp"
#include "OrraNightIdle.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <optional>
#include <stdexcept>

using namespace orra;
static bool testWall = false;
V3 City::collide( V3, V3 to, float ) const {
	if ( testWall )
		to.x = std::min( to.x, 220.f );
	return to;
}
V3 Cast::collide( V3, V3 to, float ) const {
	return to;
}
float City::landingFloor( V3 p, V2 xy ) const {
	p.xy = xy;
	return floor( p );
}
float City::ceiling( V3, float ) const {
	return 50000;
}
// This fixture has no masonry between a watcher and the street.
V3 City::camera( V3, V3 end, float ) const {
	return end;
}
float City::floor( V3 ) const {
	return 0;
}

namespace {
// Actual left and right ORR2 samples selected independently from the
// 1,039 points per side used by boot_contact.py, across -36 to +13 degrees.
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

V3 point( const Rig& rig, int slot, V3 bind ) {
	const auto p = simd_mul( rig.bones[slot], simd_make_float4( bind, 1 ) ).xyz;
	const float c = cosf( rig.yaw ), s = sinf( rig.yaw );
	return rig.position + V3{ c * p.x - s * p.y, s * p.x + c * p.y, p.z };
}

struct Patch {
	V2 first{}, prior{};
	bool down = false;
	float path = 0, peak = 0, longest = 0;
	void sample( V3 p ) {
		if ( !std::isfinite( simd_reduce_add( p ) ) )
			throw std::runtime_error( "Nonfinite tread" );
		if ( std::abs( p.z ) > .05f ) {
			down = false;
			return;
		}
		if ( !down ) {
			first = prior = p.xy;
			path = 0;
		}
		down = true;
		path += simd_distance( prior, p.xy );
		peak = std::max( peak, simd_distance( first, p.xy ) );
		longest = std::max( longest, path );
		prior = p.xy;
	}
};

struct Trial {
	enum Fault { None, Slip, MissingContact };
	const char* name;
	int release, turn = 0;
	bool resume = false, wall = false;
	std::optional<int> heading{};
	bool run( Fault fault = None, bool verbose = true ) const {
		City city;
		testWall = wall;
		Cast cast;
		Rig rig;
		Patch patches[2][11];
		V3 prior[2]{};
		float knee = 0, pole = 1, gap = 0, penetration = 0, stance = 0, socket = 0;
		int down[2]{}, air[2]{};
		for ( int n = 0; n <= 2 * ( release + 150 ); ++n ) {
			// Input for output frame i governs both preceding ticks.
			const int i = ( n + 1 ) / 2;
			float yaw = heading ? *heading * float( M_PI_4 ) : .0015f * i;
			if ( turn && i >= 88 )
				yaw = turn * float( M_PI_2 );
			const bool move = i >= 16 && i < release && !( resume && i >= 90 && i < 115 );
			if ( n )
				rig.step( 1.f / 120, move ? V2{ cosf( yaw ), sinf( yaw ) } : V2{}, false, city, cast );
			rig.pose( n / 120.f );
			if ( fault == Slip && n == 320 )
				rig.bones[14].columns[3].x += 3;
			if ( fault == MissingContact && i == release + 150 )
				rig.bones[11].columns[3].z += 3;
			float floor = 100;
			for ( int side = 0; side < 2; side++ ) {
				const int slot = 9 + 3 * side;
				float low = 100;
				for ( int j = 0; j < 11; j++ ) {
					const V3 p = point( rig, slot + 2, tread[side][j] );
					low = std::min( low, p.z );
					patches[side][j].sample( p );
				}
				floor = std::min( floor, low );
				penetration = std::max( penetration, -low );
				if ( low > .5f )
					++air[side];
				if ( i >= release + 90 && std::abs( low ) <= .05f )
					++down[side];
				const float y = side ? 8.8f : -8.8f;
				const auto hip = point( rig, slot, V3{ 0, y, 86 } );
				socket = std::max( socket, simd_distance( hip, point( rig, 0, V3{ 0, y, 86 } ) ) );
				const auto mid = point( rig, slot + 1, V3{ 1.2f, y, 49.3f } );
				const auto ankle = point( rig, slot + 2, V3{ -.8f, y, 10 } );
				const auto axis = simd_normalize( ankle - hip );
				const auto bend = simd_normalize( mid - hip - axis * simd_dot( mid - hip, axis ) );
				const float facing = bend.x * cosf( rig.yaw ) + bend.y * sinf( rig.yaw );
				if ( !std::isfinite( facing ) )
					throw std::runtime_error( "Nonfinite knee" );
				if ( n )
					knee = std::max( knee, simd_distance( mid, prior[side] ) );
				pole = std::min( pole, facing );
				prior[side] = mid;
				if ( i >= release + 90 ) {
					auto a = OrraNightIdle::Frames[0].Side[side].Ankle;
					const auto local = simd_mul( rig.bones[slot + 2], V4{ -.8f, y, 10, 1 } ).xyz;
					stance = std::max( stance,
									   simd_distance( local, V3{ float( a.X ), float( a.Y ), float( a.Z ) } ) );
				}
			}
			gap = std::max( gap, floor );
		}
		float drift = 0, path = 0;
		for ( auto& foot : patches )
			for ( auto& p : foot ) {
				drift = std::max( drift, p.peak );
				path = std::max( path, p.longest );
			}
		const bool passed = drift < .1f && gap < .05f && penetration < .05f && knee < 4 && pole > .25f &&
							socket < .01f && stance < .01f && down[0] == 122 && down[1] == 122 && air[0] &&
							air[1];
		if ( verbose || !passed )
			printf( "%s  release %d  peak %.3f  path %.3f  gap %.3f  penetration %.3f  knee/tick %.3f"
					"  pole %.2f  rest %.4f  socket %.4f cm\n",
					name, release, drift, path, gap, penetration, knee, pole, stance, socket );
		return passed;
	}
};

// G starts with tick zero and presents its first frame after two ticks.
// Distinguish a gathering step from a grounded slide after release.
bool recovery() {
	const TestRoute route( 4 );
	testWall = false;
	Rig rig;
	City city;
	Cast cast;
	float yaw = 0, gap = 0, drift = 0, lift = 0, stride = 0;
	V3 first{}, left{}, right{};
	Patch patches[2][11];
	for ( uint64_t tick = 0; tick < route.durationTicks; tick++ ) {
		yaw += route.turn( tick );
		rig.step( 1.f / 120, route.forward( tick ) ? V2{ cosf( yaw ), sinf( yaw ) } : V2{}, false, city, cast );
		rig.pose( float( tick + 1 ) / 120.f );
		float lowest = 100;
		for ( int side = 0; side < 2; side++ )
			for ( int j = 0; j < 11; j++ ) {
				const auto p = point( rig, 11 + 3 * side, tread[side][j] );
				lowest = std::min( lowest, p.z );
				auto& patch = patches[side][j];
				patch.sample( p );
				drift = std::max( drift, patch.peak );
			}
		gap = std::max( gap, std::abs( lowest ) );
		if ( !( tick & 1 ) )
			continue;
		const auto frame = tick / 2;
		const auto l = point( rig, 11, tread[0][0] ), r = point( rig, 14, tread[1][0] );
		if ( frame == 190 ) {
			first = r;
			left = l;
		}
		if ( frame >= 190 && simd_distance( l, left ) > .05f )
			return false;
		if ( frame >= 192 && frame <= 204 )
			lift = std::max( lift, r.z );
		if ( frame == 208 ) {
			right = r;
			stride = simd_distance( right.xy, first.xy );
		}
		if ( frame >= 208 && simd_distance( r, right ) > .05f )
			return false;
	}
	printf( "G  peak %.3f  gap %.3f  right heel rise %.3f  gathered %.3f cm\n", drift, gap, lift, stride );
	return drift < .1f && gap < .05f && lift > 2 && stride > 12 && stride < 22 && rig.speed == 0;
}

// Peak values include the release tick and offset so the offending input
// sequence can be replayed without a movie or an internal contact flag.
struct Peak {
	float cm = 0;
	int release = 0, after = 0;
	void observe( float value, int n, int dt ) {
		if ( value > cm )
			*this = { value, n, dt };
	}
	void print( const char* label ) const {
		printf( "  %s %.3f", label, cm );
		if ( release )
			printf( " at %d+%d", release, after );
	}
};

// Keep W down. Branch from each successive tick of a real running stride
// and release Shift. Follow the full deceleration and multiple walking steps.
bool sprintRelease( float turnRate ) {
	constexpr int hz = 120, warmup = hz, window = 5 * hz / 2;
	constexpr double cycle = 2. * M_PI;
	testWall = false;
	City city;
	Cast cast;
	Rig runner;
	for ( int n = 0; n < warmup; ++n )
		runner.stepTick( { 1, 0 }, true, city, cast );

	Peak low{ 1000.f }, high, hipStep, riseStep, kneeStep, treadStep, slip, path, penetration, walkGap;
	double swept = 0;
	int samples = 0, failures = 0, sliding = 0;
	while ( swept < cycle && samples < 2 * hz ) {
		const int release = warmup + samples;
		Rig rig = runner;
		Patch patches[2][11];
		V3 knees[2]{}, previous[2][11]{};
		bool supported[2]{};
		Markers old;
		bool continuous = true, slides = false;
		for ( int dt = 0; dt <= window; ++dt ) {
			const float yaw = turnRate * dt / hz;
			if ( dt )
				rig.stepTick( { cosf( yaw ), sinf( yaw ) }, false, city, cast );
			Markers now;
			now.sample( rig );
			if ( now.hip.z < low.cm )
				low = { now.hip.z, release, dt };
			high.observe( now.hip.z, release, dt );
			float floor = 100, kneeDelta = 0, treadDelta = 0;
			for ( int side = 0; side < 2; ++side ) {
				const V3 knee = point( rig, 10 + 3 * side, V3{ 1.2f, side ? 8.8f : -8.8f, 49.3f } );
				if ( !std::isfinite( simd_reduce_add( knee ) ) )
					throw std::runtime_error( "Nonfinite sprint knee" );
				if ( dt )
					kneeDelta = std::max( kneeDelta, simd_distance( knee, knees[side] ) );
				knees[side] = knee;
				for ( int j = 0; j < 11; ++j ) {
					const V3 p = point( rig, 11 + 3 * side, tread[side][j] );
					auto& patch = patches[side][j];
					const bool wasDown = patch.down;
					patch.sample( p );
					if ( dt )
						treadDelta = std::max( treadDelta, simd_distance( p, previous[side][j] ) );
					previous[side][j] = p;
					// Reject a vacuous zero slide reading when a boot never
					// holds even one sample across two settled walking ticks.
					if ( dt > window - hz && wasDown && patch.down )
						supported[side] = true;
					floor = std::min( floor, p.z );
					if ( patch.peak >= .1f )
						slides = true;
					slip.observe( patch.peak, release, dt );
					path.observe( patch.longest, release, dt );
				}
			}
			penetration.observe( -floor, release, dt );
			if ( dt > window - hz )
				walkGap.observe( floor, release, dt );
			if ( dt ) {
				hipStep.observe( simd_distance( now.hip, old.hip ), release, dt );
				riseStep.observe( std::abs( now.hip.z - old.hip.z ), release, dt );
				kneeStep.observe( kneeDelta, release, dt );
				treadStep.observe( treadDelta, release, dt );
				if ( !now.continuousFrom( old ) || kneeDelta >= 20.f || treadDelta >= 20.f ) {
					if ( continuous ) {
						printf( "Shift release %d turn %.2f snap at +%d knee %.3f tread %.3f\n", release,
								turnRate, dt, kneeDelta, treadDelta );
						now.report( release + dt, old );
					}
					continuous = false;
				}
			}
			old = now;
		}
		if ( slides )
			++sliding;
		if ( !( runner.speed > 500 && std::abs( rig.speed - 118.f ) < 2 && supported[0] && supported[1] ) ) {
			printf( "Shift release %d turn %.2f invalid route, speed %.2f to %.2f, support %d/%d\n", release,
					turnRate, runner.speed, rig.speed, supported[0], supported[1] );
			continuous = false;
		}
		if ( !continuous )
			++failures;
		const float phase = runner.phase;
		runner.stepTick( { 1, 0 }, true, city, cast );
		swept += std::remainder( runner.phase - phase, cycle );
		++samples;
	}
	// The walk's .1 cm patch criterion is a comparison for sprint exits.
	// Always publish the residuals, even when all gross continuity checks pass.
	printf( "Shift release %.2f rad/s, %d releases over %.3f rad, %d failures, %d with drift >= .1 cm\n",
			turnRate, samples, swept, failures, sliding );
	low.print( "min hip cm" );
	high.print( "max hip" );
	hipStep.print( "hip/tick" );
	riseStep.print( "hip Z/tick" );
	kneeStep.print( "knee/tick" );
	treadStep.print( "tread/tick" );
	printf( "\n" );
	slip.print( "tread excursion cm" );
	path.print( "path" );
	penetration.print( "penetration" );
	walkGap.print( "last second gap" );
	printf( "\n" );
	// Route-specific pose limits. A continuous but unreachable trailing
	// stance previously sank the pelvis to 19.3 cm above this flat floor.
	return swept >= cycle && !failures && !sliding && low.cm > 65.f && hipStep.cm < 6.f && riseStep.cm < 3.f &&
		   penetration.cm < .05f && walkGap.cm < .05f;
}

// Probe short Shift requests on both sides of a heel transfer. The
// fractional cases use the same simulation API as key-driven motion.
bool changePace() {
	City city;
	Cast cast;
	testWall = false;
	bool ok = true;
	int trials = 0;
	float maxDrift = 0, maxVertical = 0, minHip = 1000, maxStep = 0;
	enum class Fault { None, Spike, Offset, Delayed };
	auto branch = [&]( Rig rig, float magnitude, int pulse, int start, Fault fault = Fault::None ) {
		Patch patches[2][11];
		int support[2]{};
		Markers old;
		old.sample( rig );
		// Anchor at the preceding tick. A permanent slide on the first
		// command must not become the reference for the whole stance.
		for ( int side : { 0, 1 } )
			for ( int j = 0; j < 11; ++j )
				patches[side][j].sample( point( rig, 11 + 3 * side, tread[side][j] ) );
		float low = 100, slide = 0, worst = 0, vertical = 0, fastest = 0;
		int at = 0, when = 0, first = -1;
		float onset = 0;
		for ( int n = 0; n < 420; ++n ) {
			rig.stepTick( { magnitude, 0 }, n < pulse, city, cast );
			Markers now;
			now.sample( rig );
			if ( !now.continuousFrom( old ) )
				ok = false;
			fastest = std::max( fastest, rig.speed );
			if ( now.hip.z < low ) {
				low = now.hip.z;
				at = n;
			}
			vertical = std::max( vertical, std::abs( now.hip.z - old.hip.z ) );
			for ( int side : { 0, 1 } ) {
				worst = std::max( worst, simd_distance( now.ankle[side], old.ankle[side] ) );
				bool planted = false;
				for ( int j = 0; j < 11; ++j ) {
					auto& patch = patches[side][j];
					const bool down = patch.down;
					auto sample = point( rig, 11 + 3 * side, tread[side][j] );
					if ( fault == Fault::Offset || ( fault == Fault::Spike && n == 0 ) ||
						 ( fault == Fault::Delayed && n > 0 ) )
						sample.x += 3;
					patch.sample( sample );
					if ( patch.peak > slide ) {
						slide = patch.peak;
						when = n;
					}
					planted |= down && patch.down;
				}
				if ( n >= 180 && planted )
					++support[side];
			}
			// Record the first violation independently of the largest.
			// The loaded tread may still roll after an injected offset.
			if ( first < 0 && slide > 2.9f ) {
				first = n;
				onset = slide;
			}
			old = now;
		}
		if ( fault != Fault::None ) {
			const char* kind = fault == Fault::Spike ? "spike" : fault == Fault::Offset ? "offset" : "delayed";
			const int expected = fault == Fault::Delayed ? 1 : 0;
			const bool caught = first == expected && onset > 2.9f && slide >= onset;
			printf( "Injected Shift %s %.3f cm at +%d, peak %.3f cm at +%d %s\n", kind, onset, first, slide,
					when, caught ? "ok" : "FAIL" );
			ok &= caught;
			return;
		}
		++trials;
		maxDrift = std::max( maxDrift, slide );
		maxVertical = std::max( maxVertical, vertical );
		minHip = std::min( minHip, low );
		maxStep = std::max( maxStep, worst );
		const bool pass = fastest > ( pulse < 30 ? 220.f : magnitude * 500.f ) &&
						  std::abs( rig.speed - magnitude * 118.f ) < 1.f && low > 65 && vertical < 3 &&
						  worst < 15 && slide < .1f && support[0] > 20 && support[1] > 20;
		if ( !pass || pulse > 30 || start == 105 )
			printf( "Pulse %d+%d %.2f peak %.1f speed %.1f min hip %.2f @%d deltaZ %.2f ankle %.2f drift %.3f "
					"@%d support %d/%d %s\n",
					start, pulse, magnitude, fastest, rig.speed, low, at, vertical, worst, slide, when,
					support[0], support[1], pass ? "ok" : "FAIL" );
		ok &= pass;
	};
	Rig rig;
	for ( int t = -180; t < 255; ++t ) {
		if ( t == 125 ) {
			branch( rig, 1, 21, t, Fault::Spike );
			branch( rig, 1, 21, t, Fault::Offset );
			branch( rig, 1, 21, t, Fault::Delayed );
		}
		if ( t >= 105 )
			for ( int pulse : { 20, 21, 22, 23 } )
				branch( rig, 1, pulse, t );
		rig.stepTick( { 1, 0 }, t < 0, city, cast );
	}
	for ( float magnitude : { .05f, .30f } ) {
		branch( Rig{}, magnitude, 180, 0 );
		branch( rig, magnitude, 180, 255 );
	}
	printf( "Change pace, %d branches. Minimum hip %.3f, maximum vertical %.3f/tick, ankle %.3f/tick, slide "
			"%.3f cm\n",
			trials, minHip, maxVertical, maxStep, maxDrift );
	return ok;
}

bool replay() {
	testWall = false;
	City city;
	Cast cast;
	Rig source, replay;
	for ( int n = 0; n < 480; n++ ) {
		const V2 input = n >= 30 && n < 280 ? V2{ 1, 0 } : V2{};
		source.step( 1.f / 120, input, false, city, cast );
		replay.step( 1.f / 120, input, false, city, cast );
		if ( n % 12 == 0 )
			source.pose( n / 120.f );
		replay.pose( n / 120.f );
		replay.pose( 7.8f );
		if ( source.digest() != replay.digest() ) {
			std::fprintf( stderr, "Render cadence changed the rig at tick %d\n", n );
			return false;
		}
		if ( n == 125 ) {
			auto altered = source;
			altered.step( 1.f / 120, V2{}, false, city, cast );
			if ( altered.digest() == source.digest() || source.digest() != replay.digest() )
				return false;
		}
	}
	return true;
}
#include "tests/GaitTest.inl"
} // namespace

int main() {
	bool ok = replay() && recovery();
	ok &= gaitTrials();
	for ( const Trial& t : std::array{ Trial{ "Walk B", 140 }, Trial{ "opposite", 175 }, Trial{ "toe-off", 51 },
									   Trial{ "interrupted", 61 }, Trial{ "resume", 140, 0, true },
									   Trial{ "left turn", 140, -1 }, Trial{ "right turn", 140, 1 },
									   Trial{ "wall", 140, 0, false, true } } ) {
		if ( !t.run() )
			ok = false;
	}
	for ( int direction = -3; direction <= 4; direction++ )
		for ( int release : { 140, 175 } )
			if ( !Trial{ "oblique", release, 0, false, false, direction }.run( Trial::None, false ) )
				ok = false;
	for ( int release = 51; release < 180; release++ ) {
		if ( !Trial{ "phase sweep", release }.run( Trial::None, false ) )
			ok = false;
	}
	if ( Trial{ "injected excursion (must fail)", 140 }.run( Trial::Slip ) )
		ok = false;
	if ( Trial{ "missing contact (must fail)", 140 }.run( Trial::MissingContact ) )
		ok = false;
	for ( float turnRate : { 0.f, .14f } )
		if ( !sprintRelease( turnRate ) )
			ok = false;
	if ( !changePace() )
		ok = false;
	return ok ? 0 : 1;
}
