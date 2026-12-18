#pragma once
#include "Game/Enemies/PillarMotion.hpp"
#include "Game/Enemies/PillarSkin.h"

namespace orra::pillar {
struct Socket {
	V3 at;
	Frame frame;
	V3 point( V3 p ) const { return at + frame( p ); }
	FingerLink pose( float load = 0 ) const {
		const auto m = simd_float3x3{ frame.x, frame.y, frame.z };
		const auto q = simd_normalize( simd_quaternion( m ) );
		return { q.vector, simd_make_float4( at, load ), {} };
	}
};
struct Hinge {
	Socket upper, lower;
};
inline Hinge fold( V3 start, V3 end, V3 pole, float a, float b ) {
	const auto delta = end - start;
	const float span = simd_length( delta );
	if ( !( span > .01f && span < a + b + .001f ) )
		throw std::logic_error( "Broken Pillar exceeds hinge reach" );
	const auto tangent = delta / span;
	const auto arc = simd_normalize( pole - tangent * simd_dot( tangent, pole ) );
	const auto axis = simd_cross( arc, tangent );
	const float d = ( span * span + a * a - b * b ) / ( 2.f * span );
	const auto joint = start + tangent * d + arc * std::sqrt( std::max( 0.f, a * a - d * d ) );
	const auto along = [&]( V3 line ) {
		V3 z = simd_normalize( line );
		return Frame{ simd_cross( axis, z ), axis, z };
	};
	return { { start, along( start - joint ) }, { joint, along( joint - end ) } };
}
inline float sign( int side ) {
	return side ? 1.f : -1.f;
}
inline void leg( Fingers& pose, const Body& body, float t, int side, BodyLoad load ) {
	const float s = sign( side );
	const auto support = step( t, side, load.impairment.x );
	const auto hip = body.hip + body.belt.y * ( 21.f * s );
	const auto ankle = support.ankle();
	const auto pole =
		orientation( 0, support.heading, 0 )( V3{ 1.f, .185f * s * pulse( t, .04f, .183f, .918f, .988f ), 0 } );
	const auto leg = fold( hip, ankle, pole, spanCm, spanCm );
	const V3 knee = leg.lower.at;
	const auto shin = leg.lower.frame;
	const auto front = simd_normalize( leg.upper.frame.x + shin.x );
	const float contact = support.weight;
	Frame cup{ front, shin.y, simd_cross( front, shin.y ) };
	const auto shoe = orientation( support.heel, support.heading, 0 );
	const auto toe = orientation( support.tip, support.heading, 0 );
	const int base = 19 + 3 * side;
	pose.link[base] = leg.upper.pose( contact );
	pose.link[base + 1] = leg.lower.pose( contact );
	pose.link[base + 2] = Socket{ ankle, shoe }.pose( contact );
	const float dip = ( side ? load.strain.w : -load.strain.w ) * ease( knee.z, 19, 29 );
	V3 ring = knee + cup.z * ( 1.65f * dip );
	if ( side && knee.z < 19.f && ( t < .18f || t > .92f ) ) {
		// Pin the *shoe* of the sliding knee while it is on stone.
		// The knee underneath takes up the small gliding difference.
		float take = ease( knee.z, 16.42f, 19.f );
		auto low = orientation( .723523085f, kneelHeading, 0 );
		auto x = simd_normalize( between( low.x, cup.x, take ) );
		auto z = simd_normalize( simd_cross( x, between( low.y, cup.y, take ) ) );
		cup = { x, simd_cross( z, x ), z };
		ring = between( orientation( 0, kneelHeading, 0 )( V3{ 12.63962f, 21, 16.38724f } ), knee, take );
	}
	pose.link[25 + side] = Socket{ ring, tilt( cup, dip * .104f ) }.pose( contact );
	pose.link[27 + side] = Socket{ support.ball, toe }.pose( contact );
	pose.pad[side].up = simd_make_float4( knee, contact );
}
struct Suspension {
	V3 a, b, out, across, tangent;
	float span;
};
inline Socket lobe( const Body& body, BodyLoad load, int side ) {
	const float s = sign( side );
	const float gap = 2.f * ( 1.f - body.clasp ) + .57f * load.pressure.w;
	const float rock = s * ( .037f + .061f * ( 1.f - body.clasp ) ) + .032f * load.pressure.w;
	auto frame = tilt( body.chest, rock );
	return { body.breast + frame.y * ( s * gap ) + frame.z * ( -s * ( gap + 1.f ) ), frame };
}
inline Suspension suspend( const Body& body, BodyLoad load ) {
	const auto a = lobe( body, load, 0 ).point( { 24.f, -21.f, 25.f } );
	const auto b = lobe( body, load, 1 ).point( { 23.f, 20.f, -22.f } );
	const auto v = b - a;
	const auto span = simd_length( v );
	const auto z = v / span;
	const auto y = simd_normalize( simd_cross( z, body.chest.x ) );
	return { a, b, simd_cross( y, z ), y, z, span };
}
inline Socket shoulder( const Body& body, BodyLoad load, int side ) {
	const float s = sign( side );
	const float give = load.pressure.y * ( side ? .16f : 1.f ) + ( side ? 0.f : .58f * load.impairment.y );
	const V3 cap = body.breast + body.chest( V3{ side ? -2.f : 0.f, s * 46.f, side ? 29.f : 34.f } ) +
				   V3{ -5.5f * give, s * 1.4f * give, -2.1f * give };
	const float angle = side ? -.18f : .24f;
	return { cap,
			 orientation( .1f + .14f * body.throwForward - .21f * give, .62f * body.turn + angle, -.11f * s ) };
}
inline Socket head( const Body& body, BodyLoad load, float t ) {
	// Rise clear of the broken neck before sliding over the seat.
	const float lift = pulse( t, .026f, .153f, .887f, .998f );
	const float dock = pulse( t, .095f, .202f, .868f, .952f );
	const float throwBack = load.pressure.z;
	const V3 loose = body.breast + V3{ 61, 4, -24 };
	const V3 neck = body.breast + body.chest.z * 47.f;
	const V3 hung = neck + V3{ -3.f + 6.f * throwBack - 11.f * body.throwForward,
							   21.f * body.throwForward + 5.f * throwBack, 36.f + 4.f * throwBack };
	auto centre = between( loose, hung, dock );
	centre.z = blend( loose.z, hung.z, lift ) + 14.f * lift * ( 1.f - dock );
	const float nod = path( t, { { 0, .54f },
								 { .036f, .49f },
								 { .136f, -.27f },
								 { .189f, .17f },
								 { .236f, .07f },
								 { .34f, .25f },
								 { .394f, .03f },
								 { .477f, .21f },
								 { .573f, -.11f },
								 { .615f, -.14f },
								 { .69f, .44f },
								 { .737f, .23f },
								 { .788f, .04f },
								 { .876f, .13f },
								 { .953f, .29f },
								 { 1, .54f } } );
	auto yaw = path( t, { { 0, .81f },
						  { .08f, -.34f },
						  { .143f, -.54f },
						  { .241f, -.08f },
						  { .38f, .035f },
						  { .545f, -.19f },
						  { .682f, -.56f },
						  { .736f, -.32f },
						  { .884f, -.1f },
						  { .934f, .21f },
						  { 1, .81f } } );
	const float lean = -.83f * ( 1 - dock ) - .14f * dock - .21f * body.throwForward;
	return { centre, orientation( nod + .23f * throwBack, yaw - .23f * body.caught, lean + .11f * throwBack ) };
}
inline void arm( Fingers& pose, const Body& body, float t, BodyLoad load, int side ) {
	const auto cap = shoulder( body, load, side );
	const float s = sign( side ), drive = body.throwForward;
	const float plant = side ? 0 : body.catchWeight;
	const float swing = path( t, { { 0, 0 },
								   { .173f, 0 },
								   { .292f, 1 },
								   { .376f, -.84f },
								   { .474f, .62f },
								   { .571f, -.72f },
								   { .656f, -.37f },
								   { .719f, -.17f },
								   { .795f, .41f },
								   { .844f, -.48f },
								   { .907f, .62f },
								   { .961f, 0 } } );
	const auto hold = body.breast + ( side ? V3{ 68, 54, -83 } : V3{ 66, -39, -9 } );
	const V3 travelOffset{ -4.f - 57.f * s * swing - 63.f * drive,
						   s * ( 17.f + ( side ? 41.f : 25.f ) * drive ),
						   -107.f + 31.f * s * swing + ( side ? 47.f : 4.f ) * drive };
	auto wrist = between( hold, cap.at + travelOffset, body.clasp );
	if ( !side ) {
		// The loose wrist must arc *over* the bent knee on the way
		// out. Carry the travelling forearm beyond both leg flanges.
		const auto outside = []( float a, float b ) { return .5f * ( a + b - std::hypot( a - b, 9.f ) ); };
		const auto lane = outside( pose.pad[0].up.y - 53.f, pose.link[19].shift.y - 52.f );
		wrist.y += body.clasp * ( outside( wrist.y, lane ) - wrist.y );
		wrist.z += 36.f * sinf( 3.14159265f * body.clasp );
		const auto floor = V3{ 600.f - shortfall * load.impairment.x, -77, 8 };
		wrist = between( wrist, floor, plant );
		wrist.z = std::max( wrist.z, 8.f + 88.f * ( 1.f - plant ) );
		wrist += V3{ 22, -21, 32 } * body.caught;
	}
	auto line = wrist - cap.at;
	constexpr float upper = 77.f, lower = 73.f;
	const float amount = std::min( 1.f, ( upper + lower - 2.f ) / std::max( .01f, simd_length( line ) ) );
	wrist = cap.at + line * amount;
	const V3 pole{ -.66f + ( side ? 0.f : 1.31f * drive ), s * ( 1.05f + ( side ? .39f : 1.4f ) * drive ),
				   .18f + .31f * plant };
	const auto arm = fold( cap.at, wrist, pole, upper, lower );
	const float sweep = blend( .48f - .24f * body.clasp - .32f * s * swing - .57f * drive, 1.57079633f, plant );
	const float spread = ( 1.f - plant ) * s * ( .24f + .19f * drive ) - 1.121f * plant;
	const float yaw = cosf( spread ), sway = sinf( spread ), sa = sinf( sweep ), ca = cosf( sweep );
	const Frame hand{ { ca * yaw, ca * sway, sa }, { sway, -yaw, 0 }, { sa * yaw, sa * sway, -ca } };
	const float curl =
		( 1.f - plant ) * ( .22f + .29f * ( 1.f - body.clasp ) + .21f * drive + .049f * swing * s );
	const auto proximal = tilt( hand, -curl );
	const auto distal = tilt( proximal, -1.18f * curl );
	const V3 row = wrist + hand.z * 16.f;
	const auto thumb = tilt( hand, -.11f - .44f * curl );
	const int base = 7 + 6 * side;
	pose.link[5 + side] = cap.pose( side ? 0.f : load.pressure.y );
	pose.link[base] = arm.upper.pose( plant );
	pose.link[base + 1] = arm.lower.pose( plant );
	pose.link[base + 2] = Socket{ wrist, hand }.pose( plant );
	pose.link[base + 3] = Socket{ row, proximal }.pose( curl );
	pose.link[base + 4] = Socket{ row + proximal.z * 9.f, distal }.pose( curl );
	pose.link[base + 5] = Socket{ wrist + hand( V3{ -1.f, s * 7.6f, 7.f } ), thumb }.pose( curl );
	pose.pad[side].centre = simd_make_float4( cap.at, plant );
	pose.pad[side].front = simd_make_float4( wrist, amount );
	pose.pad[side].side = simd_make_float4( arm.lower.at, curl );
}
// The arch has its own centre in casting space. Positive loss.x is its
// outward roll fraction (one signals sleep). A negative value is damage
// carried by the still attached hinge. The first part of the turn rolls
// away from the loosening mount before free rotation over the broken side.
constexpr V3 archCentre{ -7.35f, -12.46f, 11.53f };
constexpr float release = .18f;
inline Frame tumble( float turn ) {
	const auto u = saturate( turn / .999f );
	const float roll = u * ( 1.f + u * ( 1.f - u ) );
	// Three supporting extremities of the crushed EFF1. Their triangle
	// encloses the vertical projection of the centre.
	return orientation( blend( -.18f, .1376967f, roll ), blend( .381f, .71f, roll ),
						blend( .11f, 1.0118981f, roll ) );
}
inline Socket arch( const Body& body, BodyLoad load ) {
	const auto high = shoulder( body, load, 0 );
	const auto guard = high.point( { -7, -19, 11 } );
	const float give = load.loss.x > 0 ? 1.f : -load.loss.x;
	auto frame = tilt( high.frame, -.18f - .26f * body.throwForward + .15f * load.pressure.w - .17f * give );
	if ( load.loss.x <= 0 )
		return { guard, frame };
	const auto turning = tumble( load.loss.x );
	if ( load.loss.x < release ) {
		const float free = ease( load.loss.x, 0.f, release );
		// Keep a right-handed orthonormal basis while unwinding from the hinge.
		const auto x = simd_normalize( between( frame.x, turning.x, free ) );
		const auto z = simd_normalize( simd_cross( x, between( frame.y, turning.y, free ) ) );
		frame = { x, simd_cross( z, x ), z };
	} else
		frame = turning;
	return { load.loss.yzw - frame( pillarCrush( archCentre, 1.f, false ) ), frame };
}
inline void validate( BodyLoad load, float t ) {
	if ( !( t >= 0 && t <= 1 &&
			std::isfinite( simd_length_squared( load.pressure ) + simd_length_squared( load.strain ) ) &&
			( load.pressure.x == 0 || ( load.pressure.x >= .57f && load.pressure.x <= .66f ) ) &&
			std::abs( load.pressure.y ) <= 1.01f && std::abs( load.pressure.z ) <= 1.01f &&
			std::abs( load.pressure.w ) <= 1.01f && std::abs( load.strain.x ) <= 14.f &&
			std::abs( load.strain.y ) <= 14.f && load.strain.z >= 0 && load.strain.z <= 1.01f &&
			std::abs( load.strain.w ) <= 1.01f && simd_all( load.impairment >= 0.f ) &&
			simd_all( load.impairment <= 1.f ) && std::abs( load.loss.x ) <= 1.f &&
			simd_length_squared( load.loss.yzw ) <= 1.e10f &&
			( load.loss.x > 0 ? load.loss.w > 0 : simd_all( load.loss.yzw == 0.f ) ) ) )
		throw std::invalid_argument( "Invalid Broken Pillar state" );
}
inline Fingers joints( BodyLoad load, float t ) {
	validate( load, t );
	const auto body = carriage( t, load );
	Fingers pose{};
	pose.link[0] = Socket{ body.hip, body.belt }.pose();
	pose.link[1] = lobe( body, load, 0 ).pose();
	pose.link[2] = lobe( body, load, 1 ).pose();
	pose.link[3] = head( body, load, t ).pose( load.pressure.z );
	pose.link[4] = Socket{ body.breast + body.chest.z * 41, body.chest }.pose();
	for ( int side = 0; side < 2; side++ ) {
		leg( pose, body, t, side, load );
		arm( pose, body, t, load, side );
	}
	pose.link[5].pivot.w = load.impairment.y;
	pose.link[29] = arch( body, load ).pose( load.loss.x > 0 ? 0.f : load.pressure.w );
	pose.link[29].pivot.w = load.loss.x > 0 ? 1.f : -load.loss.x;
	if ( load.loss.x > 0 )
		pose.detached = 1u << PillarArch;
	auto web = suspend( body, load );
	pose.sheet[0] = simd_make_float4( web.a, web.span );
	pose.sheet[1] = simd_make_float4( web.out, load.strain.x );
	pose.sheet[2] = simd_make_float4( web.across, load.strain.y );
	pose.sheet[3] = simd_make_float4( web.tangent, load.strain.z );
	return pose;
}
inline V3 focus( BodyLoad load, float t ) {
	const auto b = carriage( t, load );
	const auto gaze = head( b, load, t );
	const auto lead = shoulder( b, load, 0 );
	return between( gaze.at, lead.at, pulse( t, .32f, .53f, .688f, .81f ) );
}
} // namespace orra::pillar
