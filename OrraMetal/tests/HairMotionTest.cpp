#include "Game/Characters/Nell/HairMotion.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/City/City.hpp"
#include "Game/Enemies/Cast.hpp"
#include <bit>
#include <cstdio>

using namespace orra;

// Isolate the final playable rig and its real movement/Listening handoff
// on a clear level deck. CityTest and CastTest exercise world contacts.
V3 City::collide( V3, V3 to, float ) const {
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
const M4 identity = matrix_identity_float4x4;
// Fitted NG03 Chestnut path 28723 (zero-based), after Drape::apply
// transports the four weighted source carriers to the ND01 equilibrium.
constexpr V3 tip{ -13.876105f, 8.340368f, 104.461586f };
constexpr V3 root{ -9.355803f, .736087f, 161.36513f };
constexpr V3 lock{ -14.184884f, 5.086711f, 129.97182f };
constexpr V3 slope{ -.44f, .36f, -.82f };

void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}

uint64_t sample( const HairMotion& motion ) {
	uint64_t hash = 14695981039346656037ULL;
	motion.visit( [&]( double v ) {
		require( std::isfinite( v ), "Nonfinite hair state" );
		hash = ( hash ^ std::bit_cast<uint64_t>( v ) ) * 1099511628211ULL;
	} );
	return hash;
}

V3 offset( const V4 ( &controls )[6], V3 point, float u ) {
	auto t = slope;
	return hairOffset( controls, point, u, t );
}

V3 moved( const V4 ( &controls )[6], V3 point, float u ) {
	auto t = slope;
	return hairPoint( controls, point, u, t );
}

void inspect( const V4 ( &controls )[6] ) {
	const auto pin = [&]( V3 point, float u ) {
		auto t = slope;
		const auto d = hairOffset( controls, point, u, t );
		require( simd_length_squared( d ) == 0 && simd_all( t == slope ), "Lost hair pin or root tangent" );
		const auto p = hairPoint( controls, point, u, t );
		require( simd_all( point == p ) && simd_all( t == slope ), "Contact displaced a pin" );
	};
	pin( root, 0 );
	pin( V3{ -12.41f, 1.46f, 155.25f }, .13f );
	pin( V3{ -15.6f, 2, 149 }, 1 );
	pin( V3{ 4, 7, 142 }, .9f );
	pin( tip, .04f ); // Synthetic low root isolates the longitudinal guard.
	for ( int i = 0; i < 6; ++i ) {
		const auto d = controls[i];
		const auto parent = i >= 2 ? controls[i - 2] : V4{};
		require( simd_distance( d.xyz, parent.xyz ) < .9f + .92f * ( i / 2 ) && std::isfinite( d.w ),
				 "Guide overextension" );
	}
	const V3 axis{ controls[0].w, controls[1].w, controls[2].w };
	require( std::abs( simd_length_squared( axis ) - 1.f ) < .001f, "Missing rib frame" );
	// Compare the shader's analytic tangent change to a centred difference
	// of its actual displaced positions, including the taper near the ear.
	for ( auto p : { lock, tip, V3{ -7.285f, -10.679f, 146.751f }, V3{ -9.7f, 4.f, 127.f },
					 V3{ -15.f, 7.f, 107.f }, V3{ -13.f, 7.f, 99.f } } ) {
		auto tangent = slope;
		const auto d = hairOffset( controls, p, .8f, tangent );
		const auto a = offset( controls, p - .02f * slope, .8f );
		const auto b = offset( controls, p + .02f * slope, .8f );
		require( simd_distance( tangent, slope + ( b - a ) / .04f ) < .001f, "Stale strand tangent" );
		require( simd_length( d ) < 5.4f && simd_length( tangent ) > .5f, "Collapsed or unbounded lock" );
		tangent = slope;
		const auto now = hairPoint( controls, p, .8f, tangent );
		const auto left = moved( controls, p - .025f * slope, .8f );
		const auto right = moved( controls, p + .025f * slope, .8f );
		require( std::isfinite( simd_length_squared( now ) ) &&
					 simd_distance( tangent, ( right - left ) / .05f ) < .005f,
				 "Stale contact tangent" );
	}
}

void turn( int sign ) {
	HairMotion motion, replay;
	V4 controls[6]{}, other[6]{};
	float lag = 0, recoil = 0, separation = 0, peak = 0;
	V3 before{};
	for ( int i = 0; i <= 300; ++i ) {
		const float angle = sign * .7f * std::clamp( ( i - 30 ) / 30.f, 0.f, 1.f );
		const auto head = simd_matrix4x4( simd_quaternion( angle, V3{ 0, 0, 1 } ) );
		motion.step( head, identity, {}, 0, false, controls );
		replay.step( head, identity, {}, 0, false, other );
		inspect( controls );
		require( sample( replay ) == sample( motion ), "Hair replay diverged" );
		for ( int j = 0; j < 6; ++j )
			require( simd_all( controls[j] == other[j] ), "Hair output diverged" );
		const auto d = offset( controls, tip, 1 );
		if ( i <= 30 )
			require( simd_length( d ) == 0, "Unprompted rest motion" );
		if ( i == 45 ) {
			lag = sign * d.y;
			separation = simd_distance( controls[4].xyz, controls[5].xyz );
			require( simd_length( offset( controls, lock, .5f ) ) < simd_length( d ), "Lost release gradient" );
		}
		if ( i == 80 )
			recoil = sign * d.y;
		peak = std::max( peak, simd_distance( d, before ) );
		before = d;
	}
	std::printf( "Hair turn %+d, tip lag %.3f cm, recoil %.3f cm, peak step %.3f cm, residual %.5f cm\n", sign,
				 lag, recoil, peak, simd_length( before ) );
	require( lag > .5f && recoil < -.3f && separation > .3f, "Missing independent lag or recoil" );
	require( peak < .5f && simd_length( before ) < .01f, "Hair snapped or failed to settle" );
}

void travel() {
	HairMotion motion, remote;
	V4 controls[6]{}, far[6]{};
	V3 position{};
	float trailing = 0, release = 0;
	for ( int i = 0; i <= 420; ++i ) {
		position.x += 4.5f * std::clamp( std::min( i - 30, 165 - i ) / 30.f, 0.f, 1.f );
		motion.step( identity, identity, position, 0, false, controls );
		remote.step( identity, identity, position + V3{ 0, 550000, 0 }, 0, false, far );
		inspect( controls );
		for ( int j = 0; j < 6; ++j )
			require( simd_all( controls[j] == far[j] ), "Hair depends on street origin" );
		const auto d = offset( controls, tip, 1 );
		if ( i == 60 )
			trailing = d.x;
		if ( i == 165 )
			release = d.x;
	}
	const auto residual = simd_length( offset( controls, tip, 1 ) );
	std::printf( "Hair 540 cm/s, trailing %.3f cm, release %.3f cm, residual %.5f cm\n", trailing, release,
				 residual );
	require( trailing < -1 && release > 1 && residual < .01f, "Missing travel response or recovery" );
}

void resetAndReject() {
	HairMotion motion;
	V4 controls[6]{};
	for ( int i = 0; i < 30; ++i )
		motion.step( identity, identity, {}, i * .06f, false, controls );
	require( simd_length( offset( controls, tip, 1 ) ) > .5f, "Root heading ignored" );
	motion.step( identity, identity, { 25000, 550000, 200 }, -2, true, controls );
	for ( auto d : controls )
		require( simd_length( d.xyz ) == 0, "Relocation dragged the previous groom" );
	require( simd_distance( moved( controls, tip, 1 ), tip ) < .001f, "Stale relocated rib frame" );
	const auto before = sample( motion );
	for ( int i = 0; i < 3; ++i ) {
		try {
			motion.step( i == 0 ? M4{} : identity, i == 1 ? M4{} : identity, {}, i == 2 ? NAN : 0.f, false,
						 controls );
			throw std::runtime_error( "Missing head, chest or heading went unnoticed" );
		} catch ( const std::invalid_argument& ) {
			require( sample( motion ) == before, "Invalid pose changed hair state" );
		}
	}
}

void stormField() {
	HairMotion live;
	V4 controls[6]{};
	float positive = 0, negative = 0;
	for ( int i = 0; i < 460; ++i ) {
		const float x = i < 120 ? 13.f : i < 240 ? -13.f : 0.f;
		live.step( identity, identity, {}, 0, i == 0, controls, V3{ x, 0, 0 } );
		inspect( controls );
		const V3 p = offset( controls, tip, 1.f );
		if ( i < 120 )
			positive = std::max( positive, float( p.x ) );
		else if ( i < 240 )
			negative = std::min( negative, float( p.x ) );
	}
	const float residual = simd_length( offset( controls, tip, 1.f ) );
	std::printf( "Rear gust +%.3f, %.3f, residual %.4f cm\n", positive, negative, residual );
	require( positive > .1f && negative < -.1f && residual < .05f,
			 "Rear controls ignored gust or failed to release" );
}
void rearDensity() {
	const auto response = []( float density ) {
		HairMotion live;
		V4 controls[6]{};
		for ( int i = 0; i < 16; ++i )
			live.step( identity, identity, {}, 0, i == 0, controls, V3{ 2, 0, 0 }, 0, density );
		return float( offset( controls, tip, 1.f ).x );
	};
	const float a = response( physics::airDensityKgM3( 38, 1 ) );
	const float b = response( physics::referenceAirKgM3 );
	const float c = response( physics::airDensityKgM3( -10, 0 ) );
	std::printf( "Rear air-density response %.6f, %.6f, %.6f cm\n", a, b, c );
	require( a > 0 && a < b && b < c, "Rear load ignored the shared atmosphere" );
}
void fieldRest() {
	HairMotion motion;
	V4 out[6]{};
	for ( int t = 0; t < 128; ++t )
		motion.step( identity, identity, {}, 0, t == 0, out );
	require( motion.sleeping(), "Rear field did not settle" );
	const auto digest = sample( motion );
	const auto asleep = motion;
	V4 read[6]{};
	motion.step( identity, identity, {}, 0, false, read );
	for ( unsigned j = 0; j < 6; ++j )
		require( simd_all( read[j] == out[j] ), "Changed held rear output" );
	require( sample( motion ) == digest, "Held rear field changed" );
	motion.step( identity, identity, {}, 0, false, read, {}, .001f );
	require( !motion.sleeping(), "A wet field stayed asleep" );
	motion = asleep;
	motion.step( identity, identity, { 0, .0001f, 0 }, 0, false, read );
	require( !motion.sleeping(), "A moving mount stayed asleep" );
	motion = asleep;
	motion.step( identity, identity, {}, 0, true, read );
	require( !motion.sleeping(), "A relocated mount stayed asleep" );
	motion = asleep;
	auto sheared = identity;
	sheared.columns[1].x = .02f;
	try {
		motion.step( identity, sheared, {}, 0, false, read );
		throw std::runtime_error( "An invalid rib transform was accepted" );
	} catch ( const std::invalid_argument& ) {
	}
	require( sample( motion ) == digest, "Rejected frame disturbed sleeping rear guides" );
}
void gravityHold() {
	const auto tilted = []( float angle ) {
		HairMotion motion;
		V4 controls[6]{};
		const auto frame = simd_matrix4x4( simd_quaternion( angle, V3{ 1, 0, 0 } ) );
		for ( int i = 0; i < 200; ++i ) {
			motion.step( frame, frame, {}, 0, i == 0, controls );
			inspect( controls );
		}
		return controls[5].xyz;
	};
	const auto up = tilted( 0.f );
	const auto left = tilted( 1.5707963f ), right = tilted( -1.5707963f );
	const auto down = tilted( 3.14159265f );
	require( simd_all( up == V3{} ) && left.y < -.05f && right.y > .05f && down.z > .01f,
			 "Rear lock ignored world gravity on a held incline" );
	HairMotion m;
	V4 controls[6]{};
	m.step( identity, identity, {}, 0, true, controls );
	const auto dry = sample( m );
	for ( unsigned i = 0; i < 3; ++i ) {
		auto head = identity;
		if ( i == 2 )
			head.columns[2].w = 1.f;
		try {
			m.step( head, identity, {}, 0, false, controls, V3{ i == 1 ? NAN : 0.f, 0, 0 },
					i == 0 ? 2.f : 0.f );
			throw std::runtime_error( "Invalid hair input accepted" );
		} catch ( const std::invalid_argument& ) {
			require( sample( m ) == dry, "Invalid weather changed a rear lock" );
		}
	}
}

void shoulder() {
	HairMotion motion;
	V4 controls[6]{};
	float pushed = 0, strand = 0, peak = 0;
	auto before = lock;
	for ( int i = 0; i <= 300; ++i ) {
		auto chest = identity;
		chest.columns[3].x = -.2f * std::clamp( std::min( i, 64 - i ), 0, 32 );
		motion.step( identity, chest, {}, 0, false, controls );
		inspect( controls );
		pushed = std::max( pushed, -controls[0].x );
		strand = std::max( strand, -offset( controls, lock, .5f ).x );
		const auto now = moved( controls, lock, .5f );
		peak = std::max( peak, simd_distance( now, before ) );
		before = now;
	}
	require( peak < .5f && simd_distance( before, lock ) < .01f, "Shoulder correction snapped or stuck" );
	require( pushed > .3f && strand > .3f && simd_length( controls[0].xyz ) < .01f &&
				 simd_length( offset( controls, lock, .5f ) ) < .01f,
			 "Missing shoulder contact, transfer or release" );
}

// Evaluate the *deformed* shaft and two settled upper guide landmarks in
// the live bodice volume. A normalized radius below one means penetration.
// This diagnostic can expose missed contacts even if every link is stable.
float bodiceRadius( const Rig& rig, bool moving ) {
	const auto toRibs = simd_mul( simd_inverse( rig.bones[1] ), rig.bones[2] );
	float nearest = 100.f;
	for ( auto p : { lock, V3{ -13.85f, -4.25f, 135.f }, V3{ -12.35f, 8.88f, 135.f } } ) {
		const auto now = moving ? moved( rig.hair, p, .5f ) : p;
		const auto q = simd_mul( toRibs, simd_make_float4( now, 1 ) ).xyz;
		const auto scaled = ( q - V3{ -2.225f, .733f, 129.384f } ) / V3{ 10.4f, 13.7f, 12.2f };
		require( std::isfinite( simd_length_squared( scaled ) ), "Nonfinite hair contact" );
		nearest = std::min( nearest, simd_length( scaled ) );
	}
	return nearest;
}

float shellRadius( const Rig& rig ) {
	const auto toRibs = simd_mul( simd_inverse( rig.bones[1] ), rig.bones[2] );
	float nearest = 100.f;
	for ( auto p : { lock, V3{ -13.85f, -4.25f, 135.f }, V3{ -12.35f, 8.88f, 135.f },
					 V3{ -13.82f, -5.98f, 121.f }, V3{ -12.88f, 12.03f, 121.f }, tip } ) {
		const auto q = simd_mul( toRibs, simd_make_float4( moved( rig.hair, p, .5f ), 1 ) ).xyz;
		const auto test = [&]( V3 centre, V3 radii ) {
			const auto local = ( q - centre ) / radii;
			require( std::isfinite( simd_length_squared( local ) ), "Invalid contact sample" );
			nearest = std::min( nearest, simd_length( local ) );
		};
		test( V3{ -2.525f, .833f, 137.184f }, V3{ 8.7f, 15.3f, 5.8f } );
		test( V3{ -2.225f, .733f, 129.384f }, V3{ 10.4f, 13.7f, 12.2f } );
		test( V3{ -.195f, 2.518f, 124.318f }, V3{ 11.2f, 12.9f, 15.2f } );
	}
	return nearest;
}

void rigRoute( bool sprint ) {
	City city;
	Cast cast;
	Rig play, replay, listening;
	HairMotion settled;
	V4 reference[6]{};
	bool stopped = false;
	float independent = 0, station = 0, posed = 0;
	float peak = 0, step = 0, hold = 0, release = 0, residual = 0;
	float nearMoving = 100.f, nearRigid = 100.f, nearAny = 100.f, travel = 0.f, largest = 0.f;
	int closestTick = 0;
	const auto end = []( const Rig& rig ) { return offset( rig.hair, tip, 1 ); };
	for ( int i = 0; i < 960; ++i ) {
		const auto wish = i < 60 || i >= 520 ? V2{} : i < 210 ? V2{ 1, 0 } : i < 400 ? V2{ 0, 1 } : V2{ -1, 0 };
		const auto previous = end( play );
		const auto before = moved( play.hair, tip, 1 );
		play.step( 1.f / 120, wish, sprint, city, cast );
		listening.step( 1.f / 120, {}, false, city, cast );
		inspect( play.hair );
		nearRigid = std::min( nearRigid, bodiceRadius( play, false ) );
		nearAny = std::min( nearAny, shellRadius( play ) );
		const auto after = moved( play.hair, tip, 1 );
		travel = std::max( travel, simd_distance( tip, after ) );
		largest = std::max( largest, simd_distance( before, after ) );
		const float radius = bodiceRadius( play, true );
		if ( radius < nearMoving ) {
			nearMoving = radius;
			closestTick = i;
		}
		if ( i % 2 ) {
			replay.step( 1.f / 60, wish, sprint, city, cast );
			replay.pose( 7.9f );
			require( play.digest() == replay.digest(), "Sampling altered the simulation" );
			for ( int j = 0; j < 6; ++j )
				require( simd_all( play.hair[j] == replay.hair[j] ), "Wrong render-time hair controls" );
		}
		const auto now = end( play );
		peak = std::max( peak, simd_length( now ) );
		step = std::max( step, simd_distance( now, previous ) );
		hold = std::max( hold, simd_length( end( listening ) ) );
		// A separate Listening run can be on a different glance, breath or
		// weight shift. Start another groom without locomotion history at the
		// first stop. Both then see the very same head, ribs and root each tick.
		if ( i > 520 && !play.speed )
			stopped = true;
		if ( stopped ) {
			settled.step( play.bones[2], play.bones[1], play.position, play.yaw, false, reference );
			const float difference = simd_distance( now, offset( reference, tip, 1 ) );
			release = std::max( release, difference );
			if ( i >= 920 ) {
				residual = std::max( residual, difference );
				independent = std::max( independent, simd_distance( now, end( listening ) ) );
				posed = std::max( posed, simd_distance( after, moved( reference, tip, 1 ) ) );
				for ( int j = 0; j < 6; ++j )
					station = std::max( station, simd_distance( play.hair[j].xyz, reference[j].xyz ) );
			}
		}
		if ( i >= 920 )
			require( stopped && !play.speed, "Missing stationary hair recovery window" );
	}
	std::printf(
		"Rig hair %s, peak %.4f cm, step %.4f cm, Listening %.4f cm, release %.4f cm, residual %.5f cm\n",
		sprint ? "sprint" : "walk", peak, step, hold, release, residual );
	std::printf( "Final 40 ticks, independent Listening %.5f cm, matched stations %.5f cm, posed %.5f cm\n",
				 independent, station, posed );
	std::printf( "Bodice minimum normalized radius, rigid %.4f, moving %.4f at tick %d\n", nearRigid,
				 nearMoving, closestTick );
	std::printf( "All shells minimum %.4f, posed tip travel %.4f cm, step %.4f cm\n", nearAny, travel,
				 largest );
	require( nearMoving >= 1.f && nearAny >= 1.f, "Hair passed inside the moving trunk" );
	require( hold > .02f && hold < 1.f, "Head motion missing or unstable at rest" );
	require( peak > 1 && peak < 5.4f && step < 1, "Frozen or snapping groom in play" );
	require( !play.speed && release > .1f && residual < .01f && station < .01f && posed < .01f,
			 "Broken return to Listening" );
}
} // namespace

int main() {
	turn( 1 );
	turn( -1 );
	travel();
	resetAndReject();
	shoulder();
	gravityHold();
	fieldRest();
	stormField();
	rearDensity();
	rigRoute( false );
	rigRoute( true );
}
