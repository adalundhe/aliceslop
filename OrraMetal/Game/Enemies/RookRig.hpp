#pragma once
#include "Game/Enemies/RookSkin.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra::rook {
constexpr float pi = 3.14159265358979323846f;
constexpr float period = 5.2f, reply = 1.8f, first = period - reply;
constexpr float barHeight = 116.f, barRadius = 4.5f;
constexpr float toeHeight = barHeight + 6.6f;
constexpr V3 up{ 0, 0, 1 }, front{ 1, 0, 0 }, right{ 0, 1, 0 };
using Q = simd_quatf;

inline float radians( float degrees ) {
	return degrees * ( pi / 180.f );
}
inline Q x( float r ) {
	return simd_quaternion( r, front );
}
inline Q y( float r ) {
	return simd_quaternion( r, right );
}
inline Q z( float r ) {
	return simd_quaternion( r, up );
}
inline Q join( Q a, Q b ) {
	return simd_mul( a, b );
}
inline Q plane( float yaw, float elevation, float roll = 0 ) {
	return join( z( yaw ), join( y( -elevation ), x( roll ) ) );
}
inline V3 move( Q q, V3 p ) {
	return simd_act( q, p );
}
inline float mix( float a, float b, float t ) {
	return a + ( b - a ) * t;
}
inline V3 blend( V3 a, V3 b, float t ) {
	return a + ( b - a ) * t;
}
inline float ease( float t, float a, float b ) {
	const float v = std::clamp( ( t - a ) / ( b - a ), 0.f, 1.f );
	return v * v * v * ( 10.f + v * ( 6.f * v - 15.f ) );
}
inline float pulse( float t, float a, float b, float c, float d ) {
	return ease( t, a, b ) * ( 1.f - ease( t, c, d ) );
}
// Anchors and derivatives in actor cm per unit of normalized call time.
// The path passes the mark on a tangent and banks into an uphill arc.
// A blocked response and a miss can share the aim but not the recoil.
struct Knot {
	float t;
	V3 p, velocity;
};
inline V3 line( float t, const auto& knots ) {
	if ( t <= knots[0].t )
		return knots[0].p;
	for ( size_t k = 1; k < knots.size(); ++k ) {
		const auto& a = knots[k - 1];
		const auto& b = knots[k];
		if ( t >= b.t )
			continue;
		const float h = b.t - a.t, u = ( t - a.t ) / h;
		return blend( a.p, b.p, u * u * ( 3 - 2 * u ) ) +
			   h * u * ( 1 - u ) * ( ( 1 - u ) * a.velocity - u * b.velocity );
	}
	return knots.back().p;
}
struct Flight {
	V3 origin;
	Q body;
	float yaw, bank, pitch, air, brake, reach, knock, brace, home, passSide;
	V2 legLoss;
	bool grounded;
};
inline Flight carriage( BodyLoad load, float t, bool reverse ) {
	const float side = reverse ? -1.f : 1.f;
	const V2 legs = load.impairment.zw;
	const float lean = legs.x - legs.y;
	const float flutter = load.impairment.x - load.impairment.y;
	const float weakness = std::max( load.impairment.x, load.impairment.y );
	// Once a wing is out, the next attempted launch buckles on the
	// perch. Keep the original call clock and the feet over the bar.
	const bool grounded = load.loss.w > .5f;
	const float leave = grounded ? 0.f : 1.f;
	const float mark = load.pressure.y > 0 ? load.pressure.y : 640.f;
	const float angle = load.pressure.x;
	const float bank = leave * ( .26f * flutter * pulse( t, .295f, .438f, .85f, .922f ) +
								 side * ( .39f * pulse( t, .305f, .391f, .403f, .49f ) -
										  .43f * pulse( t, .452f, .54f, .565f, .629f ) -
										  .74f * pulse( t, .633f, .707f, .745f, .81f ) +
										  .18f * pulse( t, .808f, .855f, .877f, .928f ) ) );
	const float crouch = pulse( t, .132f, .24f, .255f, .295f );
	const float stumble =
		grounded ? pulse( t, .269f, .35f, .412f, .633f ) + .42f * pulse( t, .617f, .69f, .701f, .824f )
				 : pulse( t, .911f, .948f, .958f, .997f ) * std::max( weakness, std::max( legs.x, legs.y ) );
	const float hunker = leave * pulse( t, .905f, .94f, .944f, 1 );
	const float reach = leave * pulse( t, .511f, .605f, .642f, .688f );
	const float brake = leave * pulse( t, .755f, .867f, .91f, .991f );
	const float air = leave * pulse( t, .274f, .359f, .870f, .93f );
	const float knock = load.pressure.w;
	const float sweep = std::min( 1.f, mark / 510.f );
	const float banking = side * sweep;
	const V3 still{ -8, 0, 194 };
	const std::array<Knot, 10> flight = {
		{ { .266f, { 0, 0, 194 }, {} },
		  { .309f, { 16, -6 * banking, 214 }, { 615, -238 * banking, 598 } },
		  { .422f, { .25f * mark, -87 * banking, 317 }, { 1.68f * mark, -471 * banking, 260 } },
		  { .49f, { .426f * mark, -97 * banking, 323 }, { 1.98f * mark, 203 * banking, -137 } },
		  { .624f, { mark - 55, -1 * banking, 235 }, { 3.87f * mark, 419 * banking, -48 } },
		  { .677f, { mark + 58, 42 * banking, 272 }, { 916 * sweep, 1440 * banking, 1151 } },
		  { .723f, { mark + 65, 105 * banking, 322 }, { -682 * sweep, 947 * banking, 923 } },
		  { .782f, { .802f * mark, 119 * banking, 336 }, { -6.11f * mark, -223 * banking, -343 } },
		  { .872f, { .10f * mark, 42 * banking, 254 }, { -3.3f * mark, -1040 * banking, -985 } },
		  { .937f, { 0, 0, 194 }, {} } } };
	V3 route = grounded ? V3{ 0, 0, 194 } : line( t, flight );
	// Roll down on the weak side in free flight. Spread the ensuing
	// step over the sound hip only once the feet have a support.
	route.y -= 17.f * air * flutter;
	route.z -= 13.5f * air * weakness + 8.1f * stumble;
	route.x += 4.2f * stumble;
	route.x -= 22.f * knock;
	route.z += load.pressure.z + 17.f * knock - 11.6f * crouch - 8.3f * hunker;
	V3 origin = move( z( angle ), route );
	origin.x += still.x + 3.6f * crouch - 1.3f * hunker;
	// Keep the breast over the sound foot. The damaged shoulder arrives
	// late and the opposite hock absorbs a longer braking interval.
	origin.y += 2.12f * pulse( t, 0, .103f, .15f, .255f ) - 3.8f * ( 1.f - air ) - 1.4f * hunker;
	origin.y += ( 1.f - air ) * lean * ( 4.f + 2.3f * stumble );
	const float base = -.72f - .052f * pulse( t, 0, .1f, .135f, .257f );
	const float face =
		angle + side * ( -.488f * pulse( t, .294f, .357f, .379f, .52f ) +
						 .239f * pulse( t, .429f, .55f, .639f, .72f ) + 1.71f * ease( t, .647f, .713f ) +
						 1.52f * ease( t, .707f, .795f ) + .48f * ease( t, .8f, .881f ) );
	// Keep the last turn on the same branch for the entire flight.
	const float returning = angle + side * 3.71f;
	const float home = returning + std::remainder( -.72f - returning, 2 * pi );
	const float yaw = grounded
						  ? base - .12f * stumble
						  : mix( mix( base, face, ease( t, .25f, .404f ) ), home, ease( t, .829f, .930f ) );
	const float pitch =
		.129f - .188f * crouch - .187f * stumble +
		leave *
			( .237f * pulse( t, .262f, .325f, .348f, .446f ) - .216f * pulse( t, .342f, .466f, .535f, .657f ) -
			  .158f * reach + .135f * knock + .32f * pulse( t, .647f, .685f, .728f, .793f ) -
			  .264f * pulse( t, .758f, .805f, .828f, .901f ) + .265f * brake - .155f * hunker );
	const float roll = bank + ( 1 - air ) * ( -.066f + .079f * crouch - .043f * hunker + lean * .091f +
											  .123f * flutter * stumble );
	return { origin, plane( yaw, pitch, roll ), yaw,  bank, pitch, air,		brake, reach,
			 knock,	 crouch + .54f * stumble,	home, side, legs,  grounded };
}
struct Cycle {
	float spread, dihedral, retract, incidence, drive, fan;
};
// At recovery the elbow leads the carpus, the hand remains low, and
// only then do the primaries splay. A missing outer vane changes the
// timing and aerodynamic stiffness of the whole damaged side.
inline Cycle wing( float t, int side ) {
	const float broken = float( side );
	const float u = t - .008f * broken * pulse( t, .105f, .22f, .78f, .976f );
	const float beat = 2 * pi * ( u - .276f ) * 9.28f;
	const float active = pulse( u, .212f, .267f, .399f, .489f ) +
						 .72f * pulse( u, .632f, .687f, .742f, .803f ) +
						 .75f * pulse( u, .797f, .843f, .888f, .922f );
	const float drive = cosf( beat ) * active;
	const float recovery = std::max( 0.f, sinf( beat + pi ) );
	const float recover = recovery * recovery * active;
	const float crown = pulse( u, .166f, .26f, .275f, .345f );
	const float high = pulse( u, .569f, .626f, .656f, .702f );
	const float landing = pulse( u, .809f, .9f, .925f, .994f );
	const float open = pulse( u, .164f, .283f, .908f, .989f );
	const float dart = pulse( u, .417f, .499f, .536f, .606f );
	const float stall = pulse( u, .665f, .717f, .736f, .814f );
	const float hang = .045f + .225f * broken;
	const float spread = mix( hang, 1.f - .49f * dart - .12f * stall - .218f * recover, open );
	const float lift = ( -.22f - .425f * broken ) * ( 1 - open ) + .61f * drive + .32f * crown + .32f * high +
					   .24f * landing - .17f * dart - .105f * broken * open;
	return { spread,  lift,
			 recover, -.13f - .35f * dart + .19f * high + .19f * landing - .25f * recover,
			 drive,	  .46f * high + .68f * landing + .34f * crown };
}
// The shoulder can lose its excursion while an intact distal packet
// still lags and twists. A missing primary costs area independently.
inline Cycle operatingWing( float t, int side, BodyLoad load ) {
	Cycle w = wing( t, side );
	const float weak = load.impairment[side], wear = load.loss[1 + side];
	const float working = pulse( t, .19f, .304f, .887f, .975f );
	if ( load.loss.w > .5f ) {
		const float flinch = pulse( t, .221f, .294f, .323f, .501f );
		const float guard = pulse( t, .29f, .46f, .58f, .849f );
		const Cycle rest = wing( 0.f, side );
		const float settle = ease( t, .222f, .313f );
		w.spread = mix( w.spread, rest.spread + .39f * flinch + .23f * guard, settle );
		w.dihedral = mix( w.dihedral, rest.dihedral + .52f * flinch - .17f * guard, settle );
		w.drive *= 1.f - settle;
		w.retract = mix( w.retract, .26f * guard, settle );
		w.incidence = mix( w.incidence, rest.incidence - .2f * guard, settle );
		w.fan = mix( w.fan, .46f * flinch, settle );
	}
	w.spread *= 1.f - .49f * weak * working;
	w.dihedral = mix( w.dihedral, -.42f - .12f * float( side ), .84f * weak * working );
	w.fan *= 1.f - .6f * weak;
	w.retract = mix( w.retract, .61f, .84f * weak * working );
	w.incidence -= working * ( .13f * weak + .061f * wear );
	return w;
}
inline void setLink( Fingers& f, int i, V3 anchor, Q q ) {
	f.link[i].rotation = simd_normalize( q ).vector;
	f.link[i].shift = simd_make_float4( anchor, 0 );
}
inline void setFan( Fingers& f, int k, Q q ) {
	const auto v = simd_normalize( q ).vector;
	if ( k < 30 ) {
		f.link[k].pivot = v;
		return;
	}
	if ( k >= 38 ) {
		f.sheet[k - 38] = v;
		return;
	}
	auto& pad = f.pad[( k - 30 ) / 4];
	switch ( ( k - 30 ) & 3 ) {
		case 0:
			pad.centre = v;
			break;
		case 1:
			pad.front = v;
			break;
		case 2:
			pad.side = v;
			break;
		default:
			pad.up = v;
			break;
	}
}
inline void spread( Fingers& f, const Flight& root, BodyLoad load, float t, int side ) {
	const float s = side ? 1.f : -1.f;
	const Cycle w = operatingWing( t, side, load );
	const float wear = load.loss[1 + side];
	const float bend = load.strain[side], lag = load.strain[side + 2];
	const float b = std::clamp( w.spread - .15f * std::abs( lag ), 0.f, 1.f );
	const float lower = w.dihedral + .53f * lag;
	const float distal = lower - .33f * w.retract + lag;
	const int link = 6 + 3 * side;
	const V3 socket = root.origin + move( root.body, V3{ 19, s * 22.7f, 17.5f } );
	auto projection = [&]( float roll ) { return join( root.body, x( s * roll ) ); };
	auto bone = [&]( float angle, float elevation, float twist, float roll ) {
		return join( projection( roll ), plane( s * radians( angle ), radians( elevation ), s * twist ) );
	};
	const Q upper = bone( 165.f - 43.f * b, -12 + 10 * b, .05f, lower );
	const Q ulna = bone( 10.8f + 42.2f * b, 8.f - 5.f * b, w.incidence * .41f, lower );
	const Q hand = bone( 171.f - 64.f * b, -10 + 10 * b, .91f * w.incidence, distal );
	const V3 elbow = socket + move( upper, 47.f * front );
	const V3 wrist = elbow + move( ulna, 50.f * front );
	setLink( f, link, socket, upper );
	setLink( f, link + 1, elbow, ulna );
	setLink( f, link + 2, wrist, hand );
	// The leading membrane folds between the shoulder and carpus instead
	// of exposing two cylindrical segments in the flight silhouette.
	const auto foil = s * simd_normalize( simd_cross( wrist - socket, elbow - socket ) );
	f.sheet[4 + side] = simd_make_float4( foil, wear );
	setLink( f, 24 + side, wrist + move( hand, V3{ 2, -2.4f * s, 1.6f } ),
			 join( hand, plane( -s * ( .11f + .32f * w.fan ), .082f + .45f * w.fan, -s * .22f ) ) );
	for ( int k = 0; k < 20; ++k ) {
		const float order = float( k % 10 ) / 9.f;
		const bool outer = k >= 10;
		const float stow = outer ? 176.f - 1.9f * order : 179.f - 5.3f * order;
		const float spread = outer ? 146.f - 55.f * order - 4.1f * w.fan * order : 183.f - 33.f * order;
		const float angle = mix( stow, spread, b );
		const float closed = outer ? -16.f + 8.f * order : -26.f + 10.f * order;
		const float extended = outer ? -4.1f + 3.3f * order + 3.8f * w.fan * order : -7.f + 3.4f * order;
		float elevation = mix( closed, extended, b ) + .73f * sinf( 3.13f * k + 2.4f );
		if ( side && k == 15 )
			elevation -= 10.4f;
		if ( side && k == 17 )
			elevation += 5.8f;
		if ( k >= 14 && k <= 18 ) {
			const float gap = k == 16 ? -12.f : ( k < 16 ? 4.7f : -4.7f );
			elevation += gap * wear * ( .43f + .57f * b );
		}
		const float featherRoll = ( outer ? .86f : .97f ) * ( 1 - b ) + w.incidence * b * .64f + .042f * order +
								  bend * ( outer ? .46f : .1f );
		const float tilt = ( outer ? distal : lower ) + lag * ( outer ? .7f * order : .43f * order );
		const Q packet = bone( angle, elevation, featherRoll, tilt );
		setFan( f, 20 * side + k, packet );
	}
	f.sheet[2][side] = bend;
	f.sheet[2][2 + side] = -s * bend * .74f;
}
inline Q align( V3 a, V3 b ) {
	return simd_quaternion( simd_normalize( a ), simd_normalize( b ) );
}
inline V3 joint( V3 a, V3 b, float upper, float lower, V3 guide ) {
	const auto ray = b - a;
	const float length = simd_length( ray );
	const auto axis = ray / length;
	const float d = ( length * length + upper * upper - lower * lower ) / ( 2.f * length );
	const auto pole = simd_normalize( guide - axis * simd_dot( guide, axis ) );
	return a + axis * d + pole * sqrtf( std::max( 0.f, upper * upper - d * d ) );
}
struct Leg {
	V3 hip, knee, ankle, pad;
	Q heel;
	float loosen;
};
inline Leg support( const Flight& root, float t, int side ) {
	const float s = side ? 1.f : -1.f;
	const float weak = root.legLoss[side];
	const float u = t - .012f * weak * pulse( t, .715f, .81f, .93f, .981f ) + .005f * ( side ? 1.f : -1.f ) -
					.011f * float( side ) * pulse( t, .74f, .84f, .946f, 1.f );
	const V3 hip = root.origin + move( root.body, V3{ -7, s * 11.7f, -4 } );
	const V3 plant = { 0, 13.2f * s, toeHeight };
	const float leave = root.grounded ? 0.f : 1.f;
	const float tuck = leave * pulse( u, .289f, .352f, .878f, .928f );
	const float extend = leave * ( 1.f - weak ) * pulse( u, .532f, .612f, .634f, .683f );
	const float unfold = leave * pulse( u, .274f, .310f, .896f, .925f );
	const float spread =
		leave * ( pulse( u, .256f, .292f, .311f, .36f ) + pulse( u, .523f, .592f, .645f, .713f ) +
				  pulse( u, .831f, .892f, .93f, .974f ) );
	const float collect =
		leave * ( pulse( u, .354f, .404f, .53f, .589f ) + pulse( u, .685f, .739f, .809f, .854f ) );
	// Yaw travels on the body branch over a full turn. Slerping it directly
	// would flip a partly planted heel when the approach crosses 180 degrees.
	const float yaw = root.yaw - ( t > .73f ? root.home + .72f : 0.f );
	const Q crown = join( z( yaw * tuck ), simd_slerp( z( 0 ), join( z( -root.yaw ), root.body ), tuck ) );
	const Q pt = join( crown, plane( mix( .084f, .133f, tuck ) * s, ( -.73f * collect + .31f * extend ) * tuck,
									 .08f * s * tuck ) );
	// The toe pad goes vertical before travelling across the perch.
	// Rotate a free foot only after the lower claw has cleared the bar.
	const float step =
		root.grounded ? pulse( t, .297f, .38f, .513f, .612f ) : pulse( t, .91f, .937f, .948f, .973f );
	const float give = std::max( 0.f, weak - root.legLoss[1 - side] );
	const V3 lifted = plant + up * ( unfold * 22.f + give * step * 6.4f );
	V3 inFlight = blend( V3{ -15, 15.f * s, -43 },
						 V3{ 47 - 3.7f * s, ( 17.1f - 1.2f * side ) * s, -65.f + .05f * s }, extend );
	const float trailing = extend * float( root.passSide == s );
	inFlight += V3{ -24.f, 16.f * s, 10.4f } * trailing;
	inFlight.x += 5.3f * root.brake;
	inFlight.y += s * ( 5.f * root.knock + 1.7f * root.air );
	inFlight.z += 12.f * root.knock;
	inFlight += weak * V3{ -8.7f, -5.2f * s, 11.5f };
	const V3 carried = root.origin + move( root.body, inFlight );
	auto pad = blend( lifted, carried, tuck );
	const float incline = mix( 1.12f, .59f + .12f * s, extend );
	const V3 rise = V3{ -cosf( incline ), 0, sinf( incline ) } * 26.f;
	const V3 axis = move( join( crown, z( .083f * s * ( 1 - tuck ) ) ), rise );
	auto ankle = pad + axis;
	const float gap = simd_distance( ankle, hip );
	if ( gap > 65.92f || gap < 9.f ) {
		// No telescoping even when the body is displaced by contact.
		// Only a free foot can change its destination.
		const auto settle = hip + ( ankle - hip ) * ( std::clamp( gap, 9.f, 65.92f ) / gap );
		if ( tuck > 0 ) {
			pad += settle - ankle;
			ankle = settle;
		}
	}
	const V3 guide = move( join( crown, z( -.34f * ( 1 - tuck ) ) ), V3{ 1.f, .26f * s, -.14f } );
	const auto knee = joint( hip, ankle, 29.f, 37.f, guide );
	// The yielding foot must open before it lifts again. A curled
	// hallux raised straight up would clip the bottom of the perch.
	const float release =
		root.grounded ? pulse( t, .239f, .291f, .625f, .702f ) : pulse( t, .86f, .908f, .976f, 1.f );
	const float grasp = ( 1.f - .64f * weak * tuck ) * spread * 1.1f - .31f * collect;
	return { hip, knee, ankle, pad, pt, std::clamp( grasp + give * release * ( 1.1f - grasp ), -.32f, 1.14f ) };
}
inline void legs( Fingers& f, const Flight& root, float t, int side ) {
	const auto h = support( root, t, side );
	setLink( f, 12 + side, h.hip, align( -up, h.knee - h.hip ) );
	setLink( f, 14 + side, h.knee, align( -up, h.ankle - h.knee ) );
	setLink( f, 16 + side, h.ankle, align( -up, h.pad - h.ankle ) );
	setLink( f, 18 + side, h.pad, h.heel );
	setLink( f, 20 + side, h.pad, join( h.heel, y( -.854f * h.loosen ) ) );
	setLink( f, 22 + side, h.pad, join( h.heel, y( .83f * h.loosen ) ) );
	const float open = h.loosen * pulse( t, .31f, .37f, .84f, .902f );
	const float angle = .628f * open, grip = .326f * open;
	f.sheet[6 + side] = { sinf( angle ), cosf( angle ), sinf( grip ), cosf( grip ) };
}
inline void fore( Fingers& f, const Flight& root, float t, BodyLoad load ) {
	const float oblique = pulse( t, 0, .084f, .118f, .164f );
	const float identify = pulse( t, .107f, .136f, .194f, .268f );
	const float cry = ( 1.f - .72f * load.loss.x ) *
					  ( pulse( t, .171f, .225f, .245f, .302f ) + .71f * pulse( t, .515f, .57f, .67f, .761f ) );
	const float swallow = pulse( t, .055f, .118f, .124f, .159f ) + .53f * pulse( t, .868f, .943f, .952f, 1.f );
	const float protect = pulse( t, .45f, .486f, .496f, .521f ) + pulse( t, .615f, .638f, .656f, .689f );
	const float blink = pulse( t, .084f, .091f, .097f, .114f ) + .91f * pulse( t, .871f, .894f, .906f, .932f );
	const float search = .036f + .79f * oblique - .56f * identify + .077f * swallow;
	// If the leading foot cannot open, gather the weakened foot
	// against the breast. The upper neck drops before the bill rolls
	// through the fixed lane. The head never reacquires a moving player.
	const float lower = root.grounded ? 0.f
									  : root.legLoss[int( root.passSide < 0 )] * ( 1.f - load.loss.x ) *
											pulse( t, .478f, .595f, .619f, .674f );
	const float angle = mix( search, -.46f * root.bank, root.air ) - lower * ( -.166f + .294f * root.passSide );
	const float gimbal = -.223f + .238f * load.loss.x - .414f * lower - .28f * identify + .088f * swallow -
						 .16f * oblique - .24f * root.brace - .154f * root.reach + .314f * root.knock -
						 .45f * root.pitch;
	const float counter = -.71f * root.bank + .31f * oblique - .195f * identify;
	const V3 base = root.origin + move( root.body, V3{ 20, 0, 11 } );
	const Q n1 =
		join( root.body, plane( angle * .24f, .215f + .245f * root.air - .241f * root.brace - .169f * lower,
								counter * .2f ) );
	const V3 upper = base + move( n1, 21.5f * front );
	const Q n2 =
		join( root.body,
			  plane( angle * .57f, -.24f + .46f * root.air + gimbal * .56f - .154f * lower - .24f * root.reach,
					 counter * .52f ) );
	const V3 occipital = upper + move( n2, 20.4f * front );
	const Q head = join( root.body, plane( angle, gimbal, counter ) );
	setLink( f, 1, base, n1 );
	setLink( f, 28, upper, n2 );
	setLink( f, 2, occipital, head );
	setLink( f, 3, occipital + move( head, V3{ 12, 0, -7.1f } ),
			 join( head, y( .316f * cry + .086f * root.knock ) ) );
	f.link[2].shift.w = f.link[3].shift.w = load.loss.x;
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? 1.f : -1.f;
		V3 pivot = occipital + move( head, V3{ 18.4f, s * 13.5f, 3.2f } );
		float membrane = std::max( blink, protect * ( i ? 1.f : .79f ) );
		setLink( f, i ? 29 : 5, pivot, join( head, z( -s * ( 1.78f - 1.78f * membrane ) ) ) );
	}
	float heave = ( load.strain.x + load.strain.y ) * .16f;
	f.sheet[3] = { 1.f + .024f * root.brace + heave, 1.f - .026f * root.brace - heave,
				   1.f + .039f * swallow + .055f * cry, 1.f + .112f * cry - .041f * swallow };
}
inline void steer( Fingers& f, const Flight& root, float t, BodyLoad load ) {
	const V3 rootTail = root.origin + move( root.body, V3{ -48, 0, 3.3f } );
	const float flare = .76f * root.brake + .57f * root.reach + .20f * root.air;
	const float follow = .82f * pulse( t, .679f, .725f, .778f, .867f );
	const float sweep =
		-.158f * ( 1.f - root.air ) - .49f * root.bank - .39f * ( load.strain.z - load.strain.w );
	const float pitch = .235f + .275f * root.brace - .264f * root.air + .26f * root.reach + .424f * root.brake +
						.14f * follow - .42f * load.strain.z;
	const Q q = join( root.body, plane( sweep, pitch, .36f * root.bank ) );
	setLink( f, 4, rootTail, q );
	for ( int i = 0; i < 2; ++i ) {
		const float s = i ? 1.f : -1.f;
		setLink( f, 26 + i, rootTail,
				 join( q, plane( -s * .382f * flare, .042f * flare, -.102f * s * flare ) ) );
	}
}
inline Fingers joints( BodyLoad load, float phase ) {
	if ( !( phase >= 0.f && phase <= 2.f ) || !simd_all( load.loss >= 0.f ) || !simd_all( load.loss <= 1.f ) ||
		 !simd_all( load.impairment >= 0.f ) || !simd_all( load.impairment <= 1.f ) ||
		 !std::isfinite( simd_dot( load.pressure, load.pressure ) + simd_dot( load.strain, load.strain ) ) )
		throw std::invalid_argument( "Storm Rook pose" );
	const bool second = phase > 1.f;
	const float t = phase - float( second );
	const auto root = carriage( load, t, second );
	Fingers f{};
	setLink( f, 0, root.origin, root.body );
	for ( int i = 0; i < 2; ++i ) {
		spread( f, root, load, t, i );
		legs( f, root, t, i );
	}
	steer( f, root, t, load );
	fore( f, root, t, load );
	return f;
}
} // namespace orra::rook
