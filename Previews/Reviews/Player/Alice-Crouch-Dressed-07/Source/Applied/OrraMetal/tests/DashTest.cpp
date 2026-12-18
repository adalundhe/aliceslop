// Dry Bell Street. Exercise the shared player commands and the solved bones.
// Angles and visibility thresholds here are art checks from DashStudy.md.
#include "tests/Markers.hpp"
#include "Game/Characters/Nell/CharacterSetup.hpp"
#include "Game/Enemies/Cast.hpp"
#include "Game/City/City.hpp"
#include "Game/City/Tape.hpp"
#include "Game/Runtime/TestRoute.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

using namespace orra;

namespace {
constexpr int hz = 120, ticks = 660, duration = 115;
constexpr V2 ahead{ 1, 0 };

void require( bool ok, const char* message, int tick ) {
	if ( !ok )
		throw std::runtime_error( std::string( message ) + " at tick " + std::to_string( tick ) );
}

// A denied command must be indistinguishable from never pressing G.
void deny( Rig rig, const City& city, const Cast& cast, V2 wish, bool sprint, bool jump, int tick ) {
	Rig baseline = rig;
	baseline.stepTick( wish, sprint, city, cast, jump );
	rig.stepTick( wish, sprint, city, cast, jump, true );
	require( rig.digest() == baseline.digest() && rig.dashing() == baseline.dashing() &&
				 rig.longJump() == baseline.longJump(),
			 "Rejected G changed simulation", tick );
}

// Continuous stick input, including a neutral release immediately after G.
// A start can change bearing before any momentum has been purchased.
void heading( const City& city, const Cast& cast ) {
	for ( int k = 0; k < 8; ++k ) {
		const V2 axis = worldWish( float( k * M_PI_4 ), 1, 0 );
		// Centre the measured stroke within the road. A trial
		// starting on its centreline reaches a facade on a lateral
		// dash. Check the full path before treating this as free space.
		Rig ready;
		const V2 start = V2{ -765.f, 0.f } - axis * 320.f;
		ready.position = simd_make_float3( start, 0.f );
		const auto end = ready.position + simd_make_float3( axis * 650.f, 0.f );
		require( simd_distance( city.collide( ready.position, end, 28.f ), end ) < .01f,
				 "Directional path is obstructed", k );
		for ( int n = 0; n < hz; ++n )
			ready.stepTick( {}, false, city, cast );
		auto trial = ready;
		const float charge = trial.burstReserve();
		trial.stepTick( axis, false, city, cast, false, true );
		require( trial.dashing() && std::abs( charge - trial.burstReserve() - .25f ) < .001f,
				 "Directional dash refused from rest", k );
		float peak = trial.speed;
		for ( int n = 1; n < duration + 210; ++n ) {
			trial.stepTick( {}, false, city, cast );
			if ( n < duration )
				require( trial.dashing(), "Cancelled before the end of a clear dash", k );
			peak = std::max( peak, trial.speed );
		}
		const V2 path = trial.position.xy - ready.position.xy;
		const float length = simd_dot( path, axis );
		const float error = simd_length( path - length * axis );
		std::printf( "Direction %d distance %.3f peak %.3f transverse %.5f final %.4f\n", k, length, peak, error,
					 trial.speed );
		require( length > 100 && peak > 300 && error < .05f && !trial.dashing() && trial.speed == 0,
				 "Unsteered exit or recovery", k );
		Cast obstruction;
		obstruction.AddApparition( ready.position + simd_make_float3( axis * 49.f, 0 ), 20, 170 );
		deny( ready, city, obstruction, axis, false, false, k );
		deny( ready, city, cast, axis, false, true, k );
	}
	// Oblique travel at the crossing must still meet the real
	// facade. The direction and speed are limited by actual contact.
	Rig corner;
	for ( int n = 0; n < hz; ++n )
		corner.stepTick( {}, false, city, cast );
	const V2 diagonal = worldWish( float( M_PI_4 * 3 ), 1, 0 );
	const auto original = corner.position;
	for ( int n = 0; n < duration + 210; ++n )
		corner.stepTick( n == 0 ? diagonal : V2{}, false, city, cast, false, n == 0 );
	const auto slide = corner.position.xy - original.xy;
	require( simd_length( slide - diagonal * simd_dot( slide, diagonal ) ) > 1.f &&
			 !corner.dashing() && corner.speed == 0, "Facade failed to redirect the oblique exit", 3 );
	// Prove the live rig uses the bound turn gate and duration. The
	// original snapshot remains independent of the second registry.
	auto profiles = ::game::orra::runtime::projectRegistry();
	profiles->setGameOverrideJson( "Characters/Nell/Rig",
								   R"({"dash_turn_limit_deg":15,"dash_commit_ticks":64})" );
	const CharacterSetup setup( *profiles );
	Rig tuned( Recovery{}, setup );
	for ( int n = 0; n < hz; ++n )
		tuned.stepTick( ahead, true, city, cast );
	deny( tuned, city, cast, worldWish( .3f, 1, 0 ), true, false, hz );
	for ( int n = 0; n < 74; ++n ) {
		tuned.stepTick( ahead, true, city, cast, false, n == 0 );
		require( tuned.dashing() == ( n < 64 ), "Duration override did not reach the dash", n );
	}
	auto invalid = ::game::orra::runtime::projectRegistry();
	invalid->setGameOverrideJson( "Characters/Nell/Rig", R"({"dash_commit_ticks":0})" );
	bool rejected = false;
	try {
		const CharacterSetup broken( *invalid );
		(void)broken;
	} catch ( const std::exception& ) {
		rejected = true;
	}
	require( rejected, "Zero-length dash accepted", 0 );
}

void entry( const City& city, const Cast& cast ) {

	// A dash responds to G by itself, including from the listening pose.
	// Keep the costs and long-jump conditions independent of Shift.
	for ( bool direction : { false, true } ) {
		for ( bool shift : { false, true } ) {
			Rig start;
			for ( int n = 0; n < hz; ++n ) {
				start.stepTick( {}, shift, city, cast );
				require( !start.dashing() && start.speed == 0, "Shift moved idle stance", n );
			}
			const float charge = start.burstReserve();
			start.stepTick( direction ? ahead : V2{}, shift, city, cast, false, true );
			require( start.dashing() && !start.longJump() &&
						 std::abs( charge - start.burstReserve() - .25f ) < .001f,
					 "G failed to initiate from rest", hz );
			Rig early = start;
			early.stepTick( ahead, shift, city, cast, true );
			require( !early.longJump(), "Long jump without run-up", hz + 1 );
			float peak = start.speed;
			for ( int n = 1; n < duration + 160; ++n ) {
				start.stepTick( {}, false, city, cast );
				peak = std::max( peak, start.speed );
				require( start.dashing() == ( n < duration ), "Dash did not own its clock", n );
			}
			std::printf( "Rest start direction %d shift %d peak %.2f cm/s end %.3f, %.3f\n", direction, shift,
						 peak, start.position.x, start.position.y );
			require( peak > 300 && start.speed == 0 && !start.airborne(), "No stop after G", duration );
		}
	}
	Cast wall;
	wall.AddApparition( { 49, 0, 0 }, 20, 170 );
	deny( Rig{}, city, wall, {}, false, false, 0 );
	deny( Rig{}, city, wall, ahead, true, false, 0 );
	Rig walking;
	for ( int i = 0; i < 3 * hz; ++i ) {
		walking.stepTick( ahead, false, city, cast );
		require( !walking.dashing(), "Default movement dashed", i );
	}
	require( std::abs( walking.speed - 118.f ) < .02f, "Unmodified direction did not stay at a walk", 3 * hz );
	Rig running = walking;
	for ( int i = 0; i < 2 * hz; ++i ) {
		running.stepTick( ahead, true, city, cast );
		require( !running.dashing(), "Shift triggered G", i );
	}
	require( running.speed > 400, "Shift did not run", 2 * hz );
	for ( int i = 0; i < 2 * hz; ++i )
		running.stepTick( ahead, false, city, cast );
	require( std::abs( running.speed - 118.f ) < .02f, "Shift release failed to resume walking", 2 * hz );
	for ( int i = 0; i < 2 * hz; ++i )
		running.stepTick( {}, false, city, cast );
	require( running.speed == 0 && !running.dashing(), "Walking release left active drive", 2 * hz );
	walking.stepTick( ahead, false, city, cast, false, true );
	require( walking.dashing(), "Independent walk to G", 0 );
	for ( float goal : { 259.f, 260.f, 261.f, 540.f } ) {
		Rig rig;
		for ( int i = 0; i < hz; ++i )
			rig.stepTick( ahead * ( goal / 540.f ), true, city, cast );
		std::printf( "Gate %.1f cm/s, achieved %.7f\n", goal, rig.speed );
		require( std::abs( rig.speed - goal ) < .01f, "Approach missed gate", hz );

		auto alone = rig;
		alone.stepTick( ahead, false, city, cast, false, true );
		require( alone.dashing(), "G incorrectly requires running speed or Shift", hz );
		deny( rig, city, cast, ahead, true, true, hz );
		deny( rig, city, cast, -ahead, true, false, hz );
		Cast blocked;
		blocked.AddApparition( rig.position + V3{ 49, 0, 0 }, 20, 170 );
		deny( rig, city, blocked, ahead, true, false, hz );
		for ( float side : { -1.f, 1.f } ) {
			auto angle = [side]( float degrees ) {
				return worldWish( side * degrees * float( M_PI / 180. ), 1, 0 );
			};
			if ( goal == 261.f ) {
				// The new wish clears the body, but the actual incoming stride
				// hits it. Reject before spending reserve or recruiting motors.
				const V3 old = rig.position;
				const V2 wish = angle( 22.4f );
				Cast corner;
				corner.AddApparition( old + V3{ 20, -44.f * side, 0 }, 20, 170 );
				const V3 probe = old + V3{ 6 * wish.x, 6 * wish.y, 0 };
				const V3 stride = old + V3{ goal / hz, 0, 0 };
				require( simd_equal( corner.collide( old, probe, 28 ), probe ) &&
							 ( corner.collide( old, stride, 28 ).x - old.x ) * hz < 260,
						 "Corner no longer separates wish and stride", hz );
				deny( rig, city, corner, wish, true, false, hz );
			}
			deny( rig, city, cast, angle( 22.6f ), true, false, hz );
			for ( float degrees : { 22.4f, 22.5f } ) {
				Rig accepted = rig;
				accepted.stepTick( angle( degrees ), true, city, cast, false, true );
				require( accepted.dashing(), "Lost an eligible dash inside cone", hz );
			}
		}
	}
}

// Enter the scripted load and obstruct the approach. Contact at X = 1 cm
// leaves 0.88 cm after separation. The normal is along X, so the oblique
// trials retain their incoming Y speed. Remove the body during the load.
enum class Exit {
	Sprint,
	Walk,
	Coast,
	Stop,
	LateShift,
	Tap,
	Resume,
	Wall,
	Steer,
	BothUp,
	WalkTurn,
	WalkWall,
	WalkAgain
};
bool interruptedLoad( const City& city, const Cast& clear, float side, int blockedTicks, int contact,
					  Exit exit = Exit::Sprint ) {
	constexpr float tolerance = .5f; // cm/s, including float position differences at 120 Hz
	constexpr int recovery = hz + hz / 2;
	std::array<Markers, hz * 4 + 3> poses{};
	const int first = contact - 3;
	Rig rig;
	rig.yaw = side * float( M_PI / 6. );
	rig.position.y = -185.f * side;
	const V2 direction = worldWish( rig.yaw, 1, 0 );
	const JumpRoute route( "dash" );
	for ( int n = 0; n < contact; ++n ) {
		const bool run = n >= 24;
		rig.stepTick( run ? direction : V2{}, run, city, clear, n == int( route.jumpTick() ),
					  n == int( JumpRoute::dashTick ) );
		if ( n >= first )
			poses[n - first].sample( rig );
	}
	require( rig.longJump() && !rig.airborne() && rig.speed > 600, "Missing loaded approach", contact - 1 );
	const float reserve = rig.burstReserve(), tangent = rig.speed * direction.y;
	Cast body;
	body.AddApparition( rig.position + V3{ 49, direction.y / direction.x, 0 }, 20, 170 );
	int air = -1;
	float cap = 0;
	for ( int n = contact; n < contact + hz; ++n ) {
		const bool blocked = n < contact + blockedTicks;
		const V3 old = rig.position;
		rig.stepTick( direction, true, city, blocked ? body : clear );
		poses[n - first].sample( rig );
		const V2 speed = ( rig.position.xy - old.xy ) * float( hz );
		if ( n == contact ) {
			require( std::abs( speed.x - .88f * hz ) < tolerance, "Missed load contact", n );
			cap = speed.x;
		} else if ( blocked ) {
			require( std::abs( speed.x ) < tolerance, "Moved through sustained contact", n );
			cap = 0;
		} else {
			require( std::abs( speed.x - cap ) < tolerance, "Lost clipped drive after removal", n );
			require( std::abs( rig.speed - std::hypot( cap, tangent ) ) < tolerance, "Wrong launch speed", n );
		}
		require( std::abs( speed.y - tangent ) < tolerance, "Lost tangential drive", n );
		require( rig.burstReserve() >= reserve - .001f, "Charged again after contact", n );
		if ( rig.airborne() ) {
			if ( air < 0 )
				air = n;
			if ( n == air + 2 )
				break;
		}
	}
	require( air > contact + blockedTicks, "Missing release after obstructed load", contact );
	std::printf( "Contact %d over %d ticks, capped X %.1f, tangent Y %.1f cm/s, air %d\n", contact,
				 blockedTicks, cap, tangent, air );
	require( air + 2 < first + int( poses.size() ), "Missing measurements around release", air );
	bool continuous = true;
	for ( int n = first + 1; n <= air + 2; ++n )
		if ( n <= contact + blockedTicks + 1 || n >= air - 2 )
			if ( !poses[n - first].report( n, poses[n - first - 1] ) )
				continuous = false;
	require( air + hz + recovery - first < int( poses.size() ), "Insufficient recovery samples", air );
	const int followEnd = air + 2;
	int land = -1;
	Cast wall;
	const bool obstructed = exit == Exit::Wall || exit == Exit::WalkWall;
	const bool resume = exit == Exit::Resume || exit == Exit::WalkAgain;
	const bool steer = exit == Exit::Steer || exit == Exit::WalkTurn;
	for ( int n = followEnd + 1; n <= air + hz + recovery; ++n ) {
		const float previousSpeed = rig.speed;
		const int since = land < 0 ? -1 : n - land;
		const bool hold = exit != Exit::Coast &&
						  ( ( exit != Exit::Stop && exit != Exit::BothUp ) || land < 0 ) &&
						  !( resume && since >= 4 && since < 30 );
		const bool sprint = exit == Exit::LateShift ? since >= 24
							: exit == Exit::Tap
								? ( since == 4 || since >= 32 )
								: exit != Exit::Walk && exit != Exit::Coast &&
									  ( since < 0 || ( exit != Exit::BothUp && exit != Exit::WalkTurn &&
													   exit != Exit::WalkWall && exit != Exit::WalkAgain ) );
		const V2 aim = steer && since >= 4 ? V2{ -direction.y, direction.x } : direction;
		if ( obstructed && since == 1 )
			wall.AddApparition( rig.position + V3{ 49 * direction.x, 49 * direction.y, 0 }, 20, 170 );
		rig.stepTick( hold ? aim : V2{}, sprint, city, since > 0 && since <= 40 && obstructed ? wall : clear );
		if ( obstructed && side == 0.f && since > 0 ) {
			const float dx = rig.position.x - poses[land - first].root.x;
			if ( since == 40 )
				require( dx >= .879f && dx <= 1.001f, "Missed contact during blocked exit", n );
			if ( since == 100 )
				require( dx > 15, "Did not resume after obstruction", n );
		}
		poses[n - first].sample( rig );
		if ( std::abs( rig.speed - previousSpeed ) > 60.f )
			std::printf( "Sudden stop %d at %.2f,%.2f: %.2f to %.2f cm/s gait %.3f\n", n, rig.position.x,
						 rig.position.y, previousSpeed, rig.speed, rig.phase );
		if ( !rig.airborne() ) {
			if ( land < 0 )
				land = n;
			if ( n == land + recovery )
				break;
		}
	}
	require( land > air && land <= air + hz, "Missing interrupted landing", air );
	float worst = 0;
	int peakStep = air;
	for ( int n = first + 1; n <= land + recovery; ++n ) {
		const auto& a = poses[n - first - 1];
		const auto& b = poses[n - first];
		float drift = simd_distance( a.hip, b.hip );
		for ( int i : { 0, 1 } ) {
			drift = std::max(
				{ drift, simd_distance( a.ankle[i], b.ankle[i] ), simd_distance( a.wrist[i], b.wrist[i] ) } );
		}
		require( std::isfinite( drift ), "Invalid recovery step", n );
		if ( !b.continuousFrom( a ) ) {
			b.report( n, a );
			continuous = false;
		}
		if ( n <= followEnd )
			continue;
		if ( drift > worst ) {
			worst = drift;
			peakStep = n;
		}
	}
	std::printf( "Interrupt at %d for %d ticks, angle %.0f, exit %d. Landing %d, worst since release %.3f cm\n",
				 contact, blockedTicks, 30.f * side, int( exit ), land, worst );
	if ( !poses[peakStep - first].report( peakStep, poses[peakStep - first - 1] ) )
		continuous = false;
	return continuous;
}

void endurance( const City& city, const Cast& cast ) {
	Rig rig;
	for ( int i = 0; i < hz; ++i )
		rig.stepTick( ahead, true, city, cast );
	int paid = 0;
	for ( int n = 0; n < 6 * 180; ++n ) {
		const bool press = n % 180 == 0;
		const float before = rig.burstReserve();
		if ( press ) {
			require( rig.speed > 260, "Lane ended before exhaustion", n );
			Rig attempt = rig;
			attempt.stepTick( ahead, true, city, cast, false, true );
			if ( !attempt.dashing() ) {
				deny( rig, city, cast, ahead, true, false, n );
				break;
			}
			++paid;
			require( std::abs( before - attempt.burstReserve() - .25f ) < .001f, "Incorrect dash charge", n );
		}
		if ( n == 1 || n == duration - 1 || n == duration ) {
			Rig link = rig;
			link.stepTick( ahead, true, city, cast, true );
			const bool active = n < duration;
			require( !link.dashing() && link.longJump() == active &&
						 std::abs( before - link.burstReserve() - ( active ? 0.f : .155f ) ) < .001f,
					 "Wrong link at burst boundary", n );
			if ( active )
				deny( rig, city, cast, ahead, true, false, n );
		}
		rig.stepTick( ahead, true, city, cast, false, press );
		require( rig.dashing() == ( n % 180 < duration ), "Unexpected dash duration", n );
	}
	const float depleted = rig.burstReserve();
	require( paid >= 3 && paid <= 4, "Unexpected number of paid bursts", paid * 180 );
	for ( int i = 0; i < 8 * hz; ++i )
		rig.stepTick( {}, false, city, cast );
	const float recovered = rig.burstReserve();
	for ( int i = 0; i < hz; ++i )
		rig.stepTick( ahead, true, city, cast );
	rig.stepTick( ahead, true, city, cast, false, true );
	std::printf( "Paid %d bursts 1.5 s apart. Reserve %.3f to %.3f after 8 s rest\n", paid, depleted,
				 recovered );
	require( recovered > depleted && rig.dashing(), "Failed recovery", 9 * hz );
}

struct Observation {
	float yaw = 0, pitch = 0, zoom = 1;
	bool portrait = false;
	void answer() { throw std::logic_error( "Unexpected answer" ); }
	void setPortrait( bool ) { throw std::logic_error( "Unexpected cut" ); }
	void reviewMark( uint16_t ) { throw std::logic_error( "Unexpected marker" ); }
};

struct Pose {
	float x, z, split = 0, wrist = 0, hipZ = 0;
	float yaw = 0, pitch = 0, elbow[2]{};
	float sole[2]{}, bend[2]{}, forward[2]{}, thighAngle[2]{};
	float fold() const { return std::min( bend[0], bend[1] ); }
	float reach() const { return std::min( forward[0], forward[1] ); }
};

Pose read( const Rig& rig, int tick ) {
	// The whole approach and flight are along +X, independent of shot yaw.
	require( std::abs( rig.yaw ) < .001f && rig.supportZ() == 0, "Off Bell Street", tick );
	Pose p{ rig.position.x, rig.position.z };
	auto bone = [&]( int slot, float x, float y, float z ) {
		return simd_mul( rig.bones[slot], V4{ x, y, z, 1 } ).xyz;
	};
	constexpr float degrees = float( 180. / M_PI );
	const V3 chest = rig.bones[1].columns[0].xyz;
	p.yaw = degrees * atan2f( chest.y, chest.x );
	p.pitch = degrees * atan2f( -chest.z, simd_length( chest.xy ) );
	for ( int i = 0; i < 2; ++i ) {
		const int slot = 9 + 3 * i;
		const float sign = i ? 1.f : -1.f, y = 8.8f * sign;
		const V3 hip = bone( slot, 0, y, 86 ), knee = bone( slot + 1, 1.2f, y, 49.3f ),
				 ankle = bone( slot + 2, -.8f, y, 10 );
		const V3 thigh = knee - hip, shin = ankle - knee;
		const float cosAngle = simd_dot( simd_normalize( thigh ), simd_normalize( shin ) );
		const V3 shoulder = bone( 3 + 3 * i, -1, sign * 15.75f, 135.6f );
		const V3 elbow = bone( 4 + 3 * i, -3.88f, sign * 21.915f, 107.7f );
		const V3 wrist = bone( 5 + 3 * i, 8.015f, sign * 26.673f, 88.668f );
		p.elbow[i] =
			degrees *
			acosf( std::clamp( simd_dot( simd_normalize( elbow - shoulder ), simd_normalize( wrist - elbow ) ),
							   -1.f, 1.f ) );
		p.hipZ += .5f * hip.z;
		p.thighAngle[i] = degrees * atan2f( thigh.x, -thigh.z );
		p.split -= sign * p.thighAngle[i];
		p.bend[i] = degrees * acosf( std::clamp( cosAngle, -1.f, 1.f ) );
		p.forward[i] = ankle.x - hip.x;
		p.wrist -= sign * wrist.x;
		// A heel and two forefoot samples from the ORR2 tread. Full
		// surface crossings and contact drift have separate fixtures.
		p.sole[i] =
			p.z + std::min( { bone( slot + 2, -7.5f, y, .1f ).z, bone( slot + 2, 15.518f, y - 4.24f, .23f ).z,
							  bone( slot + 2, 19.705f, y - .90f, .904f ).z } );
	}
	p.hipZ += p.z;
	return p;
}

struct Trial {
	int lead;
	float split, travel;
};

Trial flight( const City& city, const Cast& cast, int earlier, const Trial* ordinary = nullptr ) {
	const bool dash = ordinary != nullptr;
	const JumpRoute route( "dash" );
	const int cue = int( route.jumpTick() ) - earlier;
	Controls controls;
	controls.start( 0, 0 );
	route.queue( controls );
	Observation camera;
	Rig rig, replay;
	std::array<Pose, ticks> p{};
	int air = -1, apex = -1, land = -1;
	for ( int n = 0; n < ticks; ++n ) {
		// Consume the exact movie queue in 10 Hz batches against a
		// tick-by-tick replay. Shift only Space by half a stride for lead B.
		if ( n % 12 == 0 )
			require( controls.due( double( n + 12 ) / hz, n ) == uint64_t( n + 12 ), "Lost catch-up", n );
		auto cmd = controls.consume( n, camera );
		require( cmd.jump == ( n == 191 ) && cmd.dash == ( n == 122 ), "Missing route edge", n );
		const bool jump = earlier ? n == cue : cmd.jump;
		const float before = rig.burstReserve();
		rig.stepTick( worldWish( 0, cmd.forward, cmd.side ), cmd.sprint, city, cast, jump, dash && cmd.dash );
		const bool run = n >= 24 && n < 360;
		replay.stepTick( run ? ahead : V2{}, run, city, cast, n == cue, dash && n == 122 );
		if ( n % 12 == 11 )
			rig.pose( float( n + 1 ) / hz );
		const auto stamp = []( const Rig& r ) { return poseStamp( r.bones, r.muscles, r.skirt, r.hair ); };
		require( rig.digest() == replay.digest() && stamp( rig ) == stamp( replay ), "First replay divergence",
				 n );
		require( rig.dashing() == ( dash && n >= 122 && n < cue ), "Wrong G or Space transition", n );
		if ( n == cue )
			require( rig.longJump() == dash &&
						 std::abs( before - rig.burstReserve() - ( dash ? 0.f : .155f ) ) < .001f,
					 "Wrong takeoff charge", n );
		p[n] = read( rig, n );
		if ( rig.airborne() ) {
			require( n > cue && land < 0 && rig.longJump() == dash, "Invalid flight", n );
			if ( air < 0 )
				air = n;
			if ( apex < 0 || p[n].z > p[apex].z )
				apex = n;
			if ( n == air + 2 )
				deny( rig, city, cast, ahead, true, false, n + 1 );
		} else if ( air >= 0 && land < 0 )
			land = n;
		if ( n >= ticks - hz )
			require( !rig.longJump() && rig.speed == 0 && rig.yokeWeight > .99f, "Did not settle", n );
	}
	require( air > cue && apex > air + 4 && land > apex + 4, "Missing air or landing", cue );
	const auto& toe = p[air - 1].sole;
	const int lead = toe[0] > toe[1] ? 0 : 1;
	require( std::abs( toe[0] - toe[1] ) > 1 && std::abs( toe[1 - lead] ) < 1, "Unclear support leg", air - 1 );
	require( std::abs( std::min( p[land].sole[0], p[land].sole[1] ) ) < 1, "Missing boot contact", land );
	float split = 0;
	int peak = air;
	for ( int i = air + 3; i <= apex; ++i ) {
		const float mean =
			( p[i].split + p[i - 1].split + p[i - 2].split + p[i - 3].split ) * ( lead ? -.25f : .25f );
		if ( mean > split ) {
			split = mean;
			peak = i;
		}
	}
	const float travel = p[land].x - p[air].x;
	std::printf( "%s %c cue %d air %d/%d/%d, travel %.1f cm, split %.2f deg at %d, wrist L-R %.2f cm\n",
				 dash ? "Dash" : "Run", lead ? 'R' : 'L', cue, air, apex, land, travel, split, peak,
				 p[peak].wrist );
	require( split > 30, "Missing thigh separation", peak );
	require( ( lead ? 1 : -1 ) * p[peak].wrist > 7, "Missing opposite wrist lead", peak );
	if ( dash ) {
		int tuck = peak, extend = peak;
		for ( int i = peak + 1; i < land; ++i ) {
			if ( p[i].fold() > p[tuck].fold() )
				tuck = i;
			if ( p[i].reach() > p[extend].reach() )
				extend = i;
		}
		std::printf( "Tuck %d knee L/R %.2f/%.2f deg split %.2f, reach %d L/R %.2f/%.2f cm, before impact "
					 "%.2f/%.2f cm\n",
					 tuck, p[tuck].bend[0], p[tuck].bend[1], p[tuck].split, extend, p[extend].forward[0],
					 p[extend].forward[1], p[land - 1].forward[0], p[land - 1].forward[1] );
		for ( int i : { air, peak, tuck, extend, land, land + 12 } ) {
			std::printf( "Ribs %d pitch %.2f turn %.2f elbow lead/other %.2f/%.2f deg, wrists %.2f cm\n", i,
						 p[i].pitch, p[i].yaw, p[i].elbow[lead], p[i].elbow[1 - lead], p[i].wrist );
		}
		// Mirrored leads must carry a different elbow through the
		// tuck. Check the solved chest, not just target rotations.
		const float turn = lead ? 1.f : -1.f;
		require( p[peak].yaw * turn > 8 && p[extend].yaw * turn < -4 && p[extend].pitch > p[peak].pitch + 12 &&
					 p[land].pitch > 19,
				 "Missing shoulder exchange or dropped the landing fold", extend );
		require( p[peak].elbow[lead] - p[peak].elbow[1 - lead] > 6 &&
					 p[extend].elbow[1 - lead] - p[extend].elbow[lead] > 5 && p[extend].wrist * turn < -4,
				 "Synchronous or braced arms", extend );
		float high = p[extend].pitch, release = 0;
		for ( int i = extend; i <= land + 8; ++i ) {
			high = std::max( high, p[i].pitch );
			release = std::max( release, high - p[i].pitch );
		}
		std::printf( "Chest opened %.2f degrees between paired reach and catch\n", release );
		require( release < 4.f, "Chest opened before support", land );
		for ( int i = air + 1; i <= land + 12; ++i ) {
			require( std::abs( p[i].yaw - p[i - 1].yaw ) < 5.f && std::abs( p[i].pitch - p[i - 1].pitch ) < 7.f,
					 "Abrupt rib motion", i );
			for ( int side = 0; side < 2; ++side )
				require( std::abs( p[i].elbow[side] - p[i - 1].elbow[side] ) < 6.f, "Abrupt elbow motion", i );
		}
		require( tuck >= peak + 4 && extend >= tuck + 4 && extend < land - 4, "Lost flight phase order", tuck );
		// ReviewDashStudy.md. Require 4/4/3 pictures on either sample
		// parity. One sharp kick cannot pass by lifting the mean.
		const auto span = [&]( int start, int end, auto matches ) {
			int count = 0, longest = 0;
			for ( int i = start; i < end; ++i ) {
				count = matches( p[i] ) ? count + 1 : 0;
				longest = std::max( longest, count );
			}
			return longest;
		};
		const float threshold = ordinary[lead].split + 10;
		const int separated = span( air, std::min( apex + 1, tuck ), [&]( const Pose& f ) {
			return ( lead ? -1 : 1 ) * f.split >= threshold && f.thighAngle[lead] > 45 &&
				   f.forward[1 - lead] < 0;
		} );
		const int folded = span( peak + 1, extend, [&]( const Pose& f ) {
			return f.fold() > 90 && std::min( f.thighAngle[0], f.thighAngle[1] ) > 55 &&
				   std::abs( f.split ) < split * .5f;
		} );
		const int reaching = span( tuck + 1, land, [&]( const Pose& f ) {
			return f.reach() > 25 && f.bend[0] < p[tuck].bend[0] - 15 && f.bend[1] < p[tuck].bend[1] - 15;
		} );
		std::printf(
			"Sustained split/tuck/reach %d/%d/%d ticks. Hip lift before/after release %.1f/%.1f cm/s\n",
			separated, folded, reaching, ( p[air - 1].hipZ - p[air - 2].hipZ ) * hz,
			( p[air].hipZ - p[air - 1].hipZ ) * hz );
		require( separated >= 8, "Short split", peak );
		require( folded >= 8, "Short bilateral tuck", tuck );
		require( reaching >= 6, "Short paired reach", extend );
		for ( int side : { 0, 1 } )
			require( p[land - 1].forward[side] < p[extend].forward[side] - 10, "Missing retraction", land - 1 );
	}
	return { lead, split, travel };
}
} // namespace

int main() {
	try {
		City city;
		city.stream( {} );
		const Cast cast;
		heading( city, cast );
		entry( city, cast );
		bool continuous = interruptedLoad( city, cast, 0, 3, 202 );
		for ( Exit style :
			  { Exit::Walk, Exit::Stop, Exit::Coast, Exit::LateShift, Exit::Tap, Exit::Resume, Exit::Wall,
				Exit::Steer, Exit::BothUp, Exit::WalkTurn, Exit::WalkWall, Exit::WalkAgain } ) {
			for ( float side : { 0.f, -1.f, 1.f } )
				for ( int blocked : { 1, 3 } )
					// A stationary body only stays normal to the approach
					// for multiple ticks when there is no tangential motion.
					if ( ( !side || blocked == 1 ) &&
						 !interruptedLoad( city, cast, side, blocked, 202, style ) )
						continuous = false;
		}
		for ( int contact : { 202, 217 } )
			for ( float side : { 0.f, -1.f, 1.f } )
				if ( !interruptedLoad( city, cast, side, 1, contact ) )
					continuous = false;
		endurance( city, cast );
		Trial ordinary[2]{}, burst[2]{};
		for ( int earlier : { 0, 42 } ) {
			const auto a = flight( city, cast, earlier );
			ordinary[a.lead] = a;
		}
		for ( int earlier : { 0, 42 } ) {
			const auto b = flight( city, cast, earlier, ordinary );
			burst[b.lead] = b;
		}
		for ( int i : { 0, 1 } ) {
			require( ordinary[i].split > 0 && burst[i].split > 0, "Missing paired lead", i );
			require( burst[i].split >= ordinary[i].split + 10, "Insufficient extra thigh separation", i );
			require( burst[i].travel > ordinary[i].travel, "Dash did not extend travel", i );
		}
		if ( !continuous )
			throw std::runtime_error( "Discontinuity at dash interruption or release (see segment reports)" );
	} catch ( const std::exception& error ) {
		std::fprintf( stderr, "Dash failed, %s\n", error.what() );
		return 1;
	}
	return 0;
}
