#pragma once
#include "Game/Enemies/KilnSkin.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace orra::kiln {
constexpr float first = 2.35f, reply = 1.65f, period = first + reply, pi = 3.14159265359f;
constexpr float gather = .147f, fix = .81f, limit = 520.f, lift = 1.707f, receive = 2.181f;
constexpr float rest = .587f, reach = 137.f, normalTravel = 640.f - reach;
constexpr V3 X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 };
constexpr int charts = 47;
constexpr float sleeve = 27.f;
constexpr float shoe = 5.2f;
inline float seconds( float phase ) {
	return phase <= .65f ? phase * ( first / .65f ) : first + ( phase - .65f ) * ( reply / .35f );
}
inline float phaseAt( float t ) {
	return t <= first ? t * ( .65f / first ) : .65f + ( t - first ) * ( .35f / reply );
}
inline float ease( float s ) {
	const float t = std::clamp( s, 0.f, 1.f );
	return t * t * t * ( 10.f + t * ( 6.f * t - 15.f ) );
}
inline float rise( float s, float a, float b ) {
	return ease( ( s - a ) / ( b - a ) );
}
inline float envelope( float s, float a, float b, float c, float d ) {
	return rise( s, a, b ) - rise( s, c, d );
}
inline float wave( float t ) {
	const float k = t * ( 1.f - t );
	return 16.f * k * k;
}
inline V3 rotate( float angle, V3 p ) {
	const float c = cosf( angle ), s = sinf( angle );
	return V3{ p.x * c - p.y * s, p.x * s + p.y * c, p.z };
}
inline V3 along( float yaw, float pitch = 0 ) {
	const float c = cosf( pitch );
	return V3{ cosf( yaw ) * c, sinf( yaw ) * c, sinf( pitch ) };
}
inline V3 side( float yaw ) {
	return V3{ -sinf( yaw ), cosf( yaw ), 0 };
}
inline V4 orient( V3 x, V3 lateral ) {
	auto z = simd_normalize( simd_cross( x, lateral ) );
	return simd_quaternion( simd_matrix( x, simd_cross( z, x ), z ) ).vector;
}
inline V4 facing( float yaw, float pitch, float roll = 0 ) {
	auto a = along( yaw, pitch );
	return orient( a, cosf( roll ) * side( yaw ) + sinf( roll ) * simd_cross( a, side( yaw ) ) );
}
inline V3 site( const Fingers& f, int i, V3 p = {} ) {
	return kilnPoint( p, V4{ 0, 0, float( i ), 0 }, f, false );
}
inline void pin( Fingers& f, int i, V3 p, V4 rotation, float flag = 0 ) {
	f.link[i].rotation = rotation;
	f.link[i].shift = simd_make_float4( p, flag );
}
inline void jack( Fingers& f, int i, V3 a, V3 b, V3 across ) {
	const V3 r = b - a;
	const float span = simd_length( r );
	f.link[i * 2].pivot = orient( r / span, across );
	f.link[1 + i * 2].pivot = simd_make_float4( a, span );
}

// A force ramp, constant horizontal flight, then the opposite ramp.
// Integrate velocity so sampled position has no kink at either contact.
inline float travel( float t ) {
	constexpr float go = 1.603f, stop = 2.31f;
	constexpr float area = .5f * ( lift - go ) + receive - lift + .5f * ( stop - receive );
	auto integral = []( float u ) { return u * u * u * ( 1 - .5f * u ); };
	if ( t <= go )
		return 0;
	if ( t < lift )
		return ( lift - go ) * integral( ( t - go ) / ( lift - go ) ) / area;
	if ( t <= receive )
		return ( .5f * ( lift - go ) + t - lift ) / area;
	if ( t < stop )
		return 1.f - ( stop - receive ) * integral( ( stop - t ) / ( stop - receive ) ) / area;
	return 1.f;
}
constexpr float back = 2.532f, home = 3.924f;
inline float retreat( float t ) {
	constexpr float runup = .176f, runout = .242f, area = home - back - .5f * ( runup + runout );
	const float u = std::clamp( ( t - back ) / runup, 0.f, 1.f ),
				v = std::clamp( ( home - t ) / runout, 0.f, 1.f );
	if ( t < back + runup )
		return ( runup / area ) * u * u * u * ( 1 - .5f * u );
	if ( t < home - runout )
		return ( t - back - .5f * runup ) / area;
	return 1.f - ( runout / area ) * v * v * v * ( 1 - .5f * v );
}

struct Lane {
	float direction, dist;
	V3 forward, right;
	Lane( BodyLoad load )
		: direction( load.pressure.y ), dist( normalTravel + load.pressure.x ), forward( along( direction ) ),
		  right( side( direction ) ) {}
	float set( float t ) const {
		// The first backing pair clears before turning the whole body.
		// Limit peak yaw rate with the same integrated profile as travel.
		const float turnTime = back + ( t - 2.814f ) * ( home - back ) / ( 3.891f - 2.814f );
		return rise( t, .229f, 1.388f ) - retreat( turnTime );
	}
	float oblique( float t ) const {
		return .417f * envelope( t, .856f, 1.421f, 1.434f, 1.799f ) +
			   .365f * envelope( t, 1.645f, 2.211f, 2.452f, 2.973f );
	}
	float yaw( float t ) const { return rest + ( direction - rest ) * set( t ) + oblique( t ); }
	V3 root( float t ) const {
		const auto recoil = retreat( t );
		return forward *
				   ( dist * ( travel( t ) - recoil ) - 12.f * envelope( t, 1.075f, 1.48f, 1.488f, 1.715f ) ) +
			   right * ( 5.3f * envelope( t, .46f, .75f, .97f, 1.48f ) +
						 std::min( dist * .116f, 49.f ) * wave( recoil ) );
	}
};
struct Shoe {
	V3 p{};
	float yaw = 0, roll = 0, liftCm = 0;
	bool planted = true;
};
inline V3 socket( int i ) {
	const bool rear = i >= 2;
	return rear ? V3{ -2.f, i % 2 ? 17.f : -17.f, -1.f } : V3{ 1.f, i % 2 ? 24.f : -24.f, -8.f };
}
inline Shoe anchor( const Lane& lane, int i, float t ) {
	constexpr float asleep[] = { 46, 69, -82, -57 };
	constexpr float ready[] = { 68, 45, -43, -35 };
	constexpr float landing[] = { 12, 67, -52, -75 };
	const bool fore = i < 2;
	const float sign = ( i & 1 ) ? 1.f : -1.f;
	const float held = envelope( t, .16f, 1.387f, lift, receive );
	const float down = envelope( t, lift, receive, back, home );
	const float bearing = lane.yaw( t );
	const float x = asleep[i] + ( ready[i] - asleep[i] ) * held + ( landing[i] - asleep[i] ) * down;
	const float gap = ( fore ? 32.5f : 21.f ) + ( fore ? 11.f : 5.5f ) * down + 1.5f * held;
	const V3 offset = rotate( bearing, V3{ x, sign * gap, shoe } );
	return { lane.root( t ) + offset, bearing + sign * ( fore ? .098f : .072f ) };
}
inline Shoe step( const Lane& lane, int i, float t ) {
	const float stagger = ( i == 0 || i == 3 ) ? 0.f : 1.f;
	const bool fore = i < 2;
	const float lag = ( i == 3 || i == 1 ) ? .017f : 0.f;
	auto previous = anchor( lane, i, 0 );
	auto transfer = [&]( float a, float b, float mark, float height ) {
		const Shoe dest = anchor( lane, i, mark );
		if ( t >= b ) {
			previous = dest;
			return false;
		}
		if ( t <= a )
			return true;
		const float u = ( t - a ) / ( b - a );
		const float f = u * u * ( 3.f - 2.f * u );
		previous.liftCm = height * wave( u );
		previous.p += ( dest.p - previous.p ) * f + Z * previous.liftCm;
		previous.yaw += ( dest.yaw - previous.yaw ) * f;
		previous.roll = ( .213f - .348f * u ) * wave( u );
		previous.planted = false;
		return true;
	};
	// Short turns have two deliberative steps, a complete turn needs
	// more support changes. All contact positions are stationary in cm.
	const float turn = std::abs( lane.direction - rest );
	const int pace = turn > 1.5f ? 4 : 2;
	const float beat = 1.236f / pace;
	for ( int k = 0; k < pace; ++k ) {
		const float a = .167f + beat * ( k + .47f * stagger ) + lag;
		if ( transfer( a, a + .485f * beat, a + .739f * beat, 6.4f + 1.18f * stagger ) )
			return previous;
	}
	constexpr float off[] = { 1.505f, 1.554f, 1.668f, lift };
	constexpr float on[] = { receive, 2.236f, 2.325f, 2.38f };
	if ( t < off[i] )
		return previous;
	auto landed = anchor( lane, i, 2.45f );
	if ( t < on[i] ) {
		const float u = ( t - off[i] ) / ( on[i] - off[i] );
		const float m = wave( u );
		const float tuck = rise( u, 0, .379f ) - rise( u, .398f, .88f );
		// Preserve the ground point right through toe-off and unload before
		// extension. The two forefeet reach the street before the hind pair.
		auto liftRoot = lane.root( t );
		V3 ahead = previous.p - lane.root( off[i] );
		V3 finish = landed.p - lane.root( on[i] );
		const float f = ease( u );
		V3 stride = ahead + ( finish - ahead ) * f;
		const float kick = std::min( lane.dist / 420.f, 1.f );
		stride += lane.forward *
				  ( fore ? ( -8.f * tuck + ( i ? 31.f : 57.f ) * wave( f ) )
						 : ( 16.f * tuck + 15.f * wave( f ) - ( i == 2 ? 45.f : 27.f ) * wave( u ) ) ) *
				  kick;
		const float leave = rise( u, 0, .102f ), arrive = rise( u, .893f, 1 );
		V3 at = previous.p + ( liftRoot + stride - previous.p ) * leave;
		at += ( landed.p - at ) * arrive;
		const float h = ( fore ? ( i ? 55.f : 43.f ) : 57.f ) * m + ( fore ? 8.f : 12.f ) * tuck;
		return { at + Z * h, previous.yaw + ( landed.yaw - previous.yaw ) * f,
				 ( fore ? -.67f : -.81f ) * tuck + .32f * wave( f ), h, false };
	}
	previous = landed;
	// Retreat in diagonal support. End the last step on exactly the rest
	// site. Adjacent toes arrive a little apart on the two landing pairs.
	const int walks = turn > 1.467f ? 6 : 5;
	const float stride = ( home - back ) / walks;
	for ( int k = 0; k < walks; ++k ) {
		const float a = back - .034f + stride * ( k + .5f * stagger ) + lag * .49f;
		if ( transfer( a, a + .493f * stride, k + 1 == walks ? period : a + .717f * stride,
					   ( fore ? 10.7f : 9.9f ) - 2.7f * rise( a, 3.412f, 3.807f ) ) )
			break;
	}
	return previous;
}
constexpr float arm = 40.f, forearm = 44.f, carpus = 15.f, thigh = 42.f, shin = 44.f, hock = 27.f;
struct Ground {
	std::array<float, 4> misses{};
	std::array<bool, 4> contact{};
};
// A three-bar leg with a preferred distal angle. Move the pastern toward
// the proximal joint when it reaches the boundary of the elbow cone.
inline void leg( Fingers& f, const Lane& lane, int i, float t, float yaw, Ground* ground ) {
	const bool front = i < 2;
	const float sign = i % 2 ? 1.f : -1.f;
	const int a = 8 + 4 * i;
	const float upper = front ? arm : thigh, lower = front ? forearm : shin, distal = front ? carpus : hock;
	const auto base = site( f, front ? 1 : 2, socket( i ) );
	const auto foot = step( lane, i, t );
	const V3 fore = along( yaw ), across = side( yaw );
	V3 ball = foot.p;
	const auto delta = base - ball;
	const float length = simd_length( delta );
	const float span = upper + lower - 2.15f;
	const float miss = std::max( 0.f, length - span - distal );
	const auto axis = delta / length;
	if ( ground ) {
		ground->misses[i] = miss;
		ground->contact[i] = foot.planted;
	}
	ball += axis * miss;
	const float d = length - miss;
	const float c = std::clamp( ( d * d + distal * distal - span * span ) / ( 2 * d * distal ), -1.f, 1.f );
	const float angle = ( front ? .26f : .867f ) - .48f * foot.roll;
	const auto heel = Z * cosf( angle ) - fore * sinf( angle );
	const auto bend = simd_dot( heel, axis );
	const auto preferred =
		bend >= c ? heel
				  : axis * c + simd_normalize( heel - axis * bend ) * sqrtf( std::max( 0.f, 1.f - c * c ) );
	const auto ankle = ball + preferred * distal;
	const V3 toward = ankle - base;
	const float radius = simd_length( toward );
	const V3 line = toward / radius;
	const V3 pole = ( front ? -fore : fore ) + across * sign * ( front ? .176f : .268f );
	const float offset = ( radius * radius + upper * upper - lower * lower ) / ( 2 * radius );
	const float depth = sqrtf( std::max( 0.f, upper * upper - offset * offset ) );
	const V3 joint = base + line * offset + simd_normalize( pole - simd_dot( line, pole ) * line ) * depth;
	pin( f, a, base, orient( ( joint - base ) / upper, across ) );
	pin( f, a + 1, joint, orient( ( ankle - joint ) / lower, across ) );
	pin( f, a + 2, ankle, orient( -preferred, across ) );
	pin( f, a + 3, ball, facing( foot.yaw, foot.roll ), foot.planted ? 0.f : 1.f );
	jack( f, i, site( f, a, V3{ 3.f, 9.f * sign, front ? -7.f : 7.f } ),
		  site( f, a + 1, V3{ 14.f, 8.f * sign, front ? -6.f : 6.f } ), across );
}
inline void check( const BodyLoad& load, float phase ) {
	if ( !( phase >= 0 && phase <= 1 &&
			std::isfinite( simd_length_squared( load.pressure ) + simd_length_squared( load.strain ) ) &&
			load.pressure.x >= -normalTravel && load.pressure.x <= 200 &&
			std::abs( load.pressure.y - rest ) <= pi + .0001f && std::abs( load.pressure.z ) <= 1 &&
			std::abs( load.pressure.w ) <= 1 && std::abs( load.strain.x ) <= 11 &&
			std::abs( load.strain.y ) <= 10 && std::abs( load.strain.z ) <= .2f &&
			std::abs( load.strain.w ) <= .5f && simd_all( load.impairment >= 0.f ) &&
			simd_all( load.impairment <= 1.f ) && load.loss.x >= 0 && load.loss.x <= 65535 &&
			load.loss.x == floorf( load.loss.x ) && load.loss.y >= 0 && load.loss.y <= 4095 &&
			load.loss.y == floorf( load.loss.y ) &&
			( unsigned( load.loss.y ) & ~unsigned( load.loss.x ) ) == 0 && std::abs( load.loss.z ) <= .24f &&
			load.loss.w >= 0 && load.loss.w <= 1.f ) )
		throw std::invalid_argument( "Kiln Maw outside articulation range" );
}
inline Fingers joints( BodyLoad load, float phase, Ground* ground = nullptr ) {
	check( load, phase );
	const float t = seconds( phase ), heat = load.pressure.z,
				returning = envelope( t, 2.52f, 2.78f, 3.67f, 3.92f );
	const auto lane = Lane( load );
	const float recoil = load.pressure.w;
	const float yaw = lane.yaw( t );
	const float warn = envelope( t, .122f, .66f, .79f, 1.192f );
	const float low = envelope( t, .934f, 1.426f, 1.527f, lift );
	const float snap = envelope( t, 1.546f, 1.78f, 1.871f, 2.218f );
	const float land = envelope( t, 2.022f, 2.286f, 2.462f, 2.701f );
	const float recheck = envelope( t, 2.34f, 2.56f, 2.618f, 3.147f );
	const float stamp =
		2 * pi * ( t - back ) * ( std::abs( lane.direction - rest ) > 1.467f ? 6.f : 5.f ) / ( home - back );
	const float bounce = returning * cosf( 2.f * stamp + .171f );
	const float roll = returning * sinf( stamp - .4f );
	const auto wear = load.impairment;
	const float list = .094f * ( wear.z - wear.w );
	const float weight = load.strain.z + list + .046f * roll + .071f * warn - .057f * land;
	const float arc = std::clamp( t - lift, 0.f, receive - lift );
	// Carry vertical velocity across the last toe and first forefoot.
	// A short Hermite term remains active on the supported side of
	// each join. In flight the same chassis term is ballistic in cm.
	const float shoulderTime = t < lift ? lift - t : t - receive;
	const float duration = t < lift ? .139f : .158f;
	const float r = std::clamp( shoulderTime / duration, 0.f, 1.f );
	const float bridge = duration * r * ( 1 - r ) * ( 1 - r ) * ( 1 - r );
	const float air = 490.5f * ( arc * ( receive - lift - arc ) - ( receive - lift ) * bridge );
	const float reachRise = envelope( t, 1.521f, lift, receive, 2.353f );
	const float shoulder = 84.f + 4.f * warn - 25.f * low + air + 6.f * reachRise - 15.f * land +
						   3.f * recheck - 6.f * returning + 1.6f * bounce + load.strain.x -
						   3.71f * ( wear.z + wear.w );
	const float pelvis = 87.f - 2.6f * warn - 18.f * low + air + 4.f * reachRise - 10.f * recheck -
						 7.5f * returning + 1.21f * bounce + load.strain.y;
	const float dz = shoulder - pelvis;
	const float spinePitch = asinf( dz / 96.f );
	// A pinned thoracolumbar break lets the rigid beams fold upward
	// while the chest drops. Each end lies on its own sphere around the
	// central bearing. The paired struts telescope under differential yaw.
	const float arch = 12.4f * low - 6.6f * snap + 10.3f * land + 3.1f * warn + 1.85f * bounce;
	const float shear = 3.f * warn - 6.32f * low + 4.3f * snap + 6.1f * land + .99f * recheck + 4.1f * roll;
	const auto bend = Z * arch + side( yaw ) * shear;
	const auto rear = Z * ( dz * 46.f / 96.f ) + bend;
	const auto front = Z * ( dz * 50.f / 96.f ) - bend;
	const V3 a = rear + along( yaw ) * sqrtf( 46.f * 46.f - simd_length_squared( rear ) );
	const V3 b = front + along( yaw ) * sqrtf( 50.f * 50.f - simd_length_squared( front ) );
	const V3 keel = a + b;
	const V3 centre =
		lane.root( t ) + Z * ( .5f * ( shoulder + pelvis ) ) + side( yaw ) * ( 3.55f * roll + 1.8f * warn );
	const V3 hip = centre - keel * .5f, chest = centre + keel * .5f;
	const float twist = .094f * warn - .091f * recheck + .061f * roll;
	Fingers f{};
	f.disabled = unsigned( load.loss.x );
	f.detached = unsigned( load.loss.y );
	f.sheet[0] = load.loss;
	pin( f, 0, hip, orient( a / 46.f, side( yaw ) - .53f * weight * Z ) );
	f.pad[0].centre = orient( b / 50.f, side( yaw ) + .71f * weight * Z );
	f.pad[0].front = simd_make_float4( hip + a, 0 );
	pin( f, 1, chest, facing( yaw + twist, spinePitch - .135f * low + .073f * snap - .128f * land, weight ) );
	pin( f, 2, hip, facing( yaw - twist, spinePitch + .128f * low - .19f * land, -.65f * weight ) );
	for ( int i = 0; i < 4; i++ )
		leg( f, lane, i, t, yaw, ground );
	for ( int j = 0; j < 2; j++ ) {
		const float s = j ? 1.f : -1.f;
		jack( f, 4 + j, site( f, 2, V3{ 12.f, s * 12.f, -5.f } ), site( f, 1, V3{ -23.f, s * 14.f, -14.f } ),
			  side( yaw ) );
	}
	const float stalk = envelope( t, .36f, 1.139f, 2.235f, 3.62f );
	const float nose = rest * ( 1.f - lane.set( t ) );
	const float turn = yaw - 1.77f * lane.oblique( t ) - .275f * nose + .33f * warn + .936f * low +
					   .34f * recheck - .076f * roll + .69f * load.loss.z;
	// The lower hinge scoops up and the teeth of the exposed side
	// meet the leg before the higher cast arch. A compressible sleeve
	// takes up travel on the line of motion while the feet stay put.
	const float lever = envelope( t, 2.002f, 2.233f, 2.325f, 2.526f );
	const float neck = -.456f - .079f * wear.x - .284f * lever + .261f * warn + .256f * low + .572f * snap +
					   .226f * stalk + .129f * land + .17f * recoil - .13f * recheck;
	const auto throat = site( f, 1, V3{ 21, 0, 1 } ) - lane.forward * ( sleeve * std::max( 0.f, recoil ) );
	pin( f, 3, throat, facing( turn, neck, weight ) );
	const auto joint = site( f, 3, V3{ 36, 0, 0 } );
	const float search = envelope( t, .51f, .773f, .797f, 1.064f );
	const float pitch = -.137f + .643f * lever - .211f * warn + .161f * search - .056f * low + .084f * snap -
						.063f * land - .13f * recheck + .144f * recoil - .034f * bounce;
	const float skullYaw =
		turn + .31f * load.loss.z + .307f * warn - .41f * search - .052f * low - .106f * roll + .17f * recheck;
	const float rollHead = .132f * search - .077f * warn + .12f * recheck + weight * .46f - .21f * recoil;
	pin( f, 4, joint, facing( skullYaw, pitch, rollHead ) );
	const float gape = .11f + .237f * wear.y + .088f * warn + .13f * low +
					   .521f * ( 1.f - .51f * wear.y ) * envelope( t, 1.577f, 2.074f, 2.237f, 2.352f ) +
					   .074f * envelope( t, 2.357f, 2.572f, 2.817f, 3.636f ) + .248f * std::max( recoil, 0.f );
	const auto jaw = site( f, 4, V3{ 1, 0, -3.f } );
	pin( f, 5, jaw, simd_mul( simd_quaternion( f.link[4].rotation ), simd_quaternion( gape, Y ) ).vector );
	for ( int j = 0; j < 2; j++ ) {
		const float s = j ? 1.f : -1.f;
		jack( f, 6 + j, site( f, 4, V3{ -5, s * 14.41f, 11.8f } ), site( f, 5, V3{ 13.6f, s * 14.2f, -.41f } ),
			  side( skullYaw ) );
	}
	// One ear is the corroded handset. The other side has a tall exhaust
	// shield connected to the scapular casing.
	pin( f, 6, site( f, 4, V3{ -4.f, -14.f, 20.f } ),
		 facing( skullYaw + pi + .3f - .27f * search, .79f + .58f * search - .47f * snap + .065f * heat,
				 .32f * warn ) );
	pin( f, 7, site( f, 1, V3{ -5, 20, 17 } ),
		 facing( yaw + pi - .19f, .32f + .382f * heat + .121f * land - .14f * recoil, .09f * warn ) );
	V3 root = site( f, 2, V3{ -16, 0, 5 } );
	for ( int k = 0; k < 6; k++ ) {
		const float u = float( k ) / 5.f;
		const float delay = t - .064f * k;
		const float lash = envelope( delay, .37f, 1.148f, 1.407f, 1.928f );
		const float stream = envelope( delay, 1.48f, 1.747f, 2.149f, 2.54f );
		const float bleed = envelope( delay, 2.03f, 2.319f, 2.443f, 2.727f );
		const float brake = envelope( delay, 2.363f, 2.651f, 3.161f, 3.573f );
		const float curve = pi + yaw + .18f + .416f * u - .18f * lash + .39f * stream + 1.3f * brake * u +
							( 1.35f * u + .16f ) * load.strain.w;
		const float sag = -.255f - .618f * sinf( pi * u ) + .284f * u * u + .514f * stream + .407f * bleed +
						  .204f * lash + .145f * brake + .101f * roll * u;
		const float angle = std::max( sag, asinf( std::clamp( ( 8.f - root.z ) / 18.f, -1.f, 1.f ) ) );
		pin( f, 24 + k, root, facing( curve, angle, weight ) );
		root = site( f, 24 + k, V3{ 18, 0, 0 } );
	}
	return f;
}
} // namespace orra::kiln
