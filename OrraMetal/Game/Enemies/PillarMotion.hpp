#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <stdexcept>

namespace orra::pillar {
constexpr float period = 5.6f, window = 1.96f;
constexpr float spanCm = 78.f;
constexpr V3 up{ 0, 0, 1 };

inline float saturate( float t ) {
	return std::clamp( t, 0.f, 1.f );
}
inline float ease( float t, float begin, float end ) {
	float u = saturate( ( t - begin ) / ( end - begin ) );
	return u * u * ( 3.f - 2.f * u );
}
inline float pulse( float t, float a, float b, float c, float d ) {
	return ease( t, a, b ) - ease( t, c, d );
}
inline float blend( float a, float b, float f ) {
	return a + ( b - a ) * f;
}
inline V3 between( V3 a, V3 b, float f ) {
	return a + ( b - a ) * f;
}
struct Key {
	float t, x;
};
// Shape-preserving Hermite interpolant. Do not stop on the way through
// intermediate targets. A change of direction has one shared extremum.
inline float path( float t, std::initializer_list<Key> keys ) {
	auto begin = keys.begin(), later = begin + 1;
	auto end = keys.end() - 1;
	if ( t <= begin->t )
		return begin->x;
	if ( t >= end->t )
		return end->x;
	while ( t > later->t )
		++later;
	const auto slope = [&]( const Key* k ) {
		if ( k == begin || k == end )
			return 0.f;
		float a = ( k[0].x - k[-1].x ) / ( k[0].t - k[-1].t );
		float b = ( k[1].x - k[0].x ) / ( k[1].t - k[0].t );
		return a * b > 0 ? 2.f * a * b / ( a + b ) : 0.f;
	};
	auto prev = later - 1;
	const float len = later->t - prev->t, f = ( t - prev->t ) / len, u = 1 - f;
	return blend( prev->x, later->x, f * f * ( 3 - 2 * f ) ) +
		   len * f * u * ( u * slope( prev ) - f * slope( later ) );
}
struct Frame {
	V3 x, y, z;
	V3 operator()( V3 v ) const { return x * v.x + y * v.y + z * v.z; }
};
inline Frame orientation( float pitch, float heading, float roll ) {
	const float cp = cosf( pitch ), sp = sinf( pitch ), ch = cosf( heading ), sh = sinf( heading ),
				cr = cosf( roll ), sr = sinf( roll );
	const V3 x{ cp * ch, cp * sh, -sp }, y{ -sh, ch, 0 }, z{ sp * ch, sp * sh, cp };
	return { x, cr * y + sr * z, cr * z - sr * y };
}
inline Frame tilt( Frame f, float pitch ) {
	const float s = sinf( pitch ), c = cosf( pitch );
	return { c * f.x - s * f.z, f.y, s * f.x + c * f.z };
}
constexpr float kneelHeading = -.615f;
inline float hipFacing( float t ) {
	return kneelHeading * ( 1 - pulse( t, .12f, .232f, .912f, .98f ) );
}
struct Stride {
	// Horizontal travel of the ball over the ground. The ankle rotates
	// about the loaded ball while the separate toe stays on the stone.
	V3 ball;
	float heel, tip, weight, heading;
	V3 ankle() const { return ball - orientation( heel, heading, 0 )( V3{ 16, 0, -14 } ); }
};
// Lock the shortening before the last foot leaves the ground. A jam
// takes length out of the swing, without sliding its loaded toe.
inline constexpr float shortfall = 53.f;
inline Stride step( float t, int side, float failure = 0 ) {
	const float sign = side ? 1.f : -1.f;
	float x = side ? -73.93195f : 91.f;
	float height = 0, drift = 0, tip = 0;
	float heel = side ? path( t, { { 0, 1.27f },
								   { .172f, 1.27f },
								   { .291f, 0 },
								   { .361f, 0 },
								   { .407f, .59f },
								   { .472f, 0 },
								   { .569f, 0 },
								   { .638f, 1.12f },
								   { .696f, 1.12f },
								   { .754f, 0 },
								   { .81f, .45f },
								   { .837f, 0 },
								   { .868f, 0 },
								   { .914f, 1.27f },
								   { 1, 1.27f } } )
					  : path( t, { { 0, 0 },
								   { .267f, 0 },
								   { .321f, .53f },
								   { .369f, 0 },
								   { .448f, 0 },
								   { .498f, .42f },
								   { .575f, 0 },
								   { .743f, 0 },
								   { .77f, .41f },
								   { .796f, 0 },
								   { .843f, 0 },
								   { .874f, .19f },
								   { .913f, 0 },
								   { 1, 0 } } );
	auto swing = [&]( float a, float b, float destination, float lift, float out ) {
		if ( t <= a )
			return;
		if ( t >= b ) {
			x = destination;
			return;
		}
		const float f = ( t - a ) / ( b - a );
		const float air = 16 * f * f * ( 1 - f ) * ( 1 - f );
		x = blend( x, destination, f * f * ( 3 - 2 * f ) );
		height = lift * air * ( 1.1f - .2f * f );
		drift = out * air;
		tip = air * ( .34f - .57f * f );
	};
	if ( side ) {
		swing( .172f, .294f, 198, 47, 12 );
		swing( .404f, .486f, 422, 32, 16 );
		swing( .8f, .849f, 198, 33, 17 );
		swing( .912f, .976f, -73.93195f, 48, 13 );
	} else {
		swing( .305f, .384f, 309, 28, 13 );
		swing( .502f, .585f, 531 - shortfall * failure, 48, 7 );
		swing( .742f, .793f, 309, 41, 11 );
		swing( .852f, .908f, 91, 33, 15 );
	}
	float shift = side ? pulse( t, .247f, .302f, .391f, .455f ) + pulse( t, .445f, .505f, .565f, .625f ) +
							 pulse( t, .68f, .756f, .785f, .83f ) + pulse( t, .807f, .853f, .886f, .938f )
					   : pulse( t, .057f, .174f, .238f, .31f ) + pulse( t, .329f, .397f, .46f, .497f ) +
							 pulse( t, .541f, .604f, .678f, .752f ) + pulse( t, .775f, .804f, .822f, .861f ) +
							 pulse( t, .878f, .923f, .972f, 1 );
	const float weight = ( 1 - ease( height, 0.f, 7.f ) ) * saturate( .23f + .77f * shift );
	// Both feet start turned across the aisle. Rotate each only in flight.
	const float kneel =
		side ? 1 - pulse( t, .172f, .294f, .912f, .976f ) : 1 - pulse( t, .305f, .384f, .852f, .908f );
	const V3 initial{ side ? -73.93195f : 91.f, 21.f * sign, 0.f };
	const auto diff = orientation( 0, kneelHeading, 0 )( initial ) - initial;
	return { V3{ x, sign * ( 21 + drift ), height } + diff * kneel, heel, tip, weight, kneel * kneelHeading };
}
inline float travel( float t ) {
	return path( t, { { 0, 0 },		  { .093f, -4 },  { .172f, 22 },  { .232f, 72 },  { .298f, 122 },
					  { .348f, 196 }, { .384f, 236 }, { .44f, 291 },  { .492f, 343 }, { .543f, 397 },
					  { .584f, 441 }, { .617f, 475 }, { .66f, 507 },  { .687f, 508 }, { .732f, 462 },
					  { .773f, 401 }, { .799f, 345 }, { .823f, 293 }, { .85f, 235 },  { .882f, 178 },
					  { .912f, 111 }, { .94f, 73 },	  { .977f, 2 },	  { 1, 0 } } );
}
struct Body {
	Frame belt, chest;
	V3 hip, breast;
	float turn, throwForward, caught, catchWeight, clasp;
};
inline Body carriage( float t, BodyLoad load ) {
	const auto stress = load.pressure;
	const float caught = stress.x > 0 ? pulse( t, stress.x, stress.x + .024f, .712f, .776f ) : 0;
	const float drive = pulse( t, .462f, .633f, .685f, .798f );
	const float open = pulse( t, .056f, .22f, .904f, .987f );
	const auto reach = [&]( float phase ) {
		return travel( phase ) - shortfall * load.impairment.x * pulse( phase, .493f, .60f, .709f, .791f );
	};
	float x = reach( t );
	if ( caught > 0 )
		x -= caught * ( std::max( 0.f, x - reach( stress.x ) ) + 4.8f + 3.6f * stress.y );
	const float y = path( t, { { 0, 0 },
							   { .091f, 2 },
							   { .197f, -12 },
							   { .249f, -14 },
							   { .346f, 12 },
							   { .438f, -15 },
							   { .537f, 14 },
							   { .608f, 2 },
							   { .69f, -7 },
							   { .77f, 13 },
							   { .825f, -9 },
							   { .877f, 11 },
							   { .941f, -11 },
							   { 1, 0 } } );
	const float z =
		path( t, { { 0, 93.35632f }, { .107f, 94.3f }, { .174f, 109 }, { .242f, 153 }, { .305f, 143 },
				   { .35f, 147 },	 { .4f, 138 },	   { .44f, 151 },  { .48f, 140 },  { .526f, 148 },
				   { .558f, 141 },	 { .59f, 123 },	   { .627f, 103 }, { .677f, 94 },  { .708f, 100 },
				   { .745f, 124 },	 { .778f, 143 },   { .81f, 135 },  { .828f, 141 }, { .852f, 136 },
				   { .883f, 144 },	 { .91f, 138 },	   { .941f, 151 }, { .976f, 94 },  { 1, 93.35632f } } );
	const float hips = path( t, { { 0, 0 },
								  { .16f, .08f },
								  { .299f, -.19f },
								  { .383f, .22f },
								  { .485f, -.17f },
								  { .585f, .13f },
								  { .67f, .19f },
								  { .741f, .17f },
								  { .797f, -.14f },
								  { .85f, .16f },
								  { .91f, -.11f },
								  { .972f, 0 } } );
	const float inclination =
		path( t, { { 0, .43f },		{ .073f, .51f },  { .147f, .29f },	{ .206f, .46f },  { .279f, .11f },
				   { .323f, .26f }, { .371f, .18f },  { .42f, .48f },	{ .488f, .27f },  { .533f, .4f },
				   { .572f, .75f }, { .606f, 1.07f }, { .646f, 1.23f }, { .678f, 1.31f }, { .714f, 1.16f },
				   { .759f, .42f }, { .801f, .09f },  { .866f, .29f },	{ .917f, .17f },  { .973f, .49f },
				   { 1, .43f } } );
	const float turn = path( t, { { 0, -.36f },
								  { .103f, -.48f },
								  { .209f, .19f },
								  { .293f, .32f },
								  { .374f, -.27f },
								  { .482f, .41f },
								  { .576f, .20f },
								  { .677f, .21f },
								  { .752f, .34f },
								  { .804f, -.19f },
								  { .883f, .17f },
								  { .948f, -.41f },
								  { 1, -.36f } } );
	const float bank = path( t, { { 0, -.53f },
								  { .115f, -.61f },
								  { .253f, -.095f },
								  { .332f, -.32f },
								  { .399f, -.11f },
								  { .493f, -.37f },
								  { .566f, -.17f },
								  { .648f, -.24f },
								  { .683f, -.34f },
								  { .76f, -.05f },
								  { .815f, -.31f },
								  { .905f, -.17f },
								  { .978f, -.56f },
								  { 1, -.53f } } );
	// A failed leg yields on its own stance. The breast rocks after the
	// pelvis while the planted forearm can still carry a missed landing.
	const float near = load.impairment.z * pulse( t, .327f, .403f, .47f, .52f ) +
					   load.impairment.z * pulse( t, .541f, .603f, .666f, .73f );
	const float far = load.impairment.w * pulse( t, .238f, .312f, .372f, .427f ) +
					  load.impairment.w * pulse( t, .446f, .505f, .559f, .62f );
	const float yield = near - far;
	const V3 hip{ x, y + 3.f * yield, z + ( 11.f + 5.2f * stress.y ) * caught - 8.f * ( near + far ) };
	const auto belt =
		orientation( .04f + .13f * drive, hips + hipFacing( t ) - .07f * yield, .005f * y + .063f * yield );
	const auto chest = orientation(
		inclination + .236f * pulse( t, .143f, .272f, .464f, .559f ) - .38f * caught + .023f * stress.w,
		turn + ( .16f - .09f * stress.w ) * caught + .089f * yield - .085f * load.impairment.y * drive,
		bank - .077f * stress.y + .106f * yield );
	const auto breast =
		hip + chest.z * ( 61.f + 4.f * open - 1.65f * stress.y ) + up * ( 6.f * ( 1.f - drive ) );
	const float plant = pulse( t, .568f, .65f, .699f, .77f ) * ( 1 - .56f * caught );
	return { belt, chest, hip, breast, turn, drive, caught, plant, open };
}
} // namespace orra::pillar
