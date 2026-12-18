#pragma once
// Shared between receipt, Metal and the replay sample. Every entry is
// a transform from bind cm to facing cm. Joint 0 is the wrist. Joint 20
// is the forearm. Only the fitted palm can interpolate between these.
#ifdef __METAL_VERSION__
#define HAND_READ constant
#define HAND_DATA const device
#define HAND_OUT thread
using H3 = float3;
#else
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <cmath>
namespace orra {
#define HAND_READ const
#define HAND_DATA const
#define HAND_OUT
using H3 = V3;
#endif

struct HandJoint {
	V4 q, d; // XYZW and twice the dual part
};
struct HandBasis {
	HandJoint bone[21];
	V4 gain[7]; // NG01 responses 0..25, last two values reserved
};
struct HandPose {
	HandBasis side[2];
};
struct HandHistory {
	HandPose now, previous;
};
static_assert( sizeof( HandHistory ) == 3136 );
struct HandBind {
	unsigned first, source;
	unsigned short a, b, weight, count;
};
struct HandDelta {
	short channel, x, y, z, rx, ry, rz;
};
static_assert( sizeof( HandBind ) == 16 && sizeof( HandDelta ) == 14 );
struct HandPaint {
	V4 lines;  // HC01 signed distances in mm and weights
	V4 finish; // flush, sebum, retained rain capacity, drift
};
struct KnuckleSite {
	unsigned lower, upper; // absolute submitted vertex indices
	float inverseLower, inverseUpper;
	float distance[6], amplitude[6]; // NF01, signed material mm
};
static_assert( sizeof( KnuckleSite ) == 64 );

inline H3 handCross( H3 a, H3 b ) {
	return H3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
inline float handInner( V4 a, V4 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}
inline H3 handTurn( V4 q, H3 a ) {
	return a + 2.f * handCross( q.xyz, handCross( q.xyz, a ) + q.w * a );
}
inline H3 handPoint( HandJoint j, H3 a ) {
	return handTurn( j.q, a ) + ( j.q.w * j.d.xyz - j.d.w * j.q.xyz + handCross( j.q.xyz, j.d.xyz ) );
}
inline HandJoint handBlend( HAND_READ HandBasis& h, HandBind binding ) {
	const auto a = h.bone[binding.a];
	if ( !binding.weight || binding.a == binding.b )
		return a;
	const auto b = h.bone[binding.b];
	const float t = binding.weight * ( 1.f / 65535.f );
	if ( binding.weight == 65535 )
		return b;
	const float u = handInner( a.q, b.q ) < 0.f ? -t : t;
	auto q = a.q * ( 1.f - t ) + b.q * u;
#ifdef __METAL_VERSION__
	float inv = rsqrt( handInner( q, q ) );
#else
	float inv = 1.f / std::sqrt( handInner( q, q ) );
#endif
	return { q * inv, ( a.d * ( 1.f - t ) + b.d * u ) * inv };
}
// The skin, nail plate, saddle stitches and palm all share the same
// sparse displacement and normal rotations before the joint blend.
inline H3 glovePoint( HAND_READ HandBasis& h, HandBind binding, HAND_DATA HandDelta* fields, H3 bind,
					  HAND_OUT H3& normal ) {
	H3 p{}, spin{};
	for ( unsigned k = 0; k < binding.count; ++k ) {
		const auto c = fields[binding.first + k];
		float t = h.gain[c.channel / 4][c.channel % 4];
		p += H3{ float( c.x ), float( c.y ), float( c.z ) } * t;
		spin += H3{ float( c.rx ), float( c.ry ), float( c.rz ) } * t;
	}
	p = bind + p * ( 1.f / 65536.f );
	spin *= 1.f / 8192.f;
	float mag = spin.x * spin.x + spin.y * spin.y + spin.z * spin.z;
	if ( mag > 1.e-14f ) {
#ifdef __METAL_VERSION__
		const float angle = sqrt( mag );
		const float s = sin( angle ) / angle;
		const float c = ( 1.f - cos( angle ) ) / mag;
#else
		const float angle = std::sqrt( mag );
		const float s = std::sin( angle ) / angle;
		const float c = ( 1.f - std::cos( angle ) ) / mag;
#endif
		H3 side = handCross( spin, normal );
		normal += s * side + c * handCross( spin, side );
	}
	auto link = handBlend( h, binding );
	normal = handTurn( link.q, normal );
	return handPoint( link, p );
}

struct SkinGather {
	float shift, load;
};
inline float knuckleLoad( float lengthRatio ) {
	// Smooth shortening measured on the posed skin, independent of
	// the wrist orientation. The shoulder is an artistic response.
	float x = 2.f * ( 1.f - lengthRatio ) / ( 1.f + lengthRatio );
#ifdef __METAL_VERSION__
	return x * rsqrt( .24f * .24f + x * x );
#else
	return x / std::sqrt( .24f * .24f + x * x );
#endif
}
inline SkinGather gloveGather( HAND_DATA KnuckleSite& k, float lowCm, float highCm ) {
	if ( k.inverseLower == 0.f )
		return {};
	float a = knuckleLoad( lowCm * k.inverseLower ), b = knuckleLoad( highCm * k.inverseUpper );
	float load = .5f * ( a + b ), roll = .0425f * ( a - b );
	float width = 1.f - .095f * load;
	// NH01 already carries the neutral six-line valley. Add only
	// the difference between its rest depth and this loaded sample.
	const float radius[6] = { .2f, .226f, .184f, .13f, .155f, .147f };
	float neutral = 0.f, moved = 0.f;
	for ( unsigned i = 0; i < 6; ++i ) {
		float depth = k.amplitude[i];
		if ( depth <= 0.f )
			continue;
		float initial = k.distance[i] / radius[i];
		float d = ( k.distance[i] - roll ) / width, q = d / radius[i];
		float l = ( d - .46f ) / .24f, r = ( d + .46f ) / .24f;
		float bank = 1.f / ( ( 1.f + l * l ) * ( 1.f + l * l ) ) + 1.f / ( ( 1.f + r * r ) * ( 1.f + r * r ) );
		neutral += depth / ( 1.f + initial * initial );
		moved += depth * ( 1.f / ( 1.f + q * q ) - .16f * load * bank );
	}
	float height = .0138f * .73f * ( neutral - ( 1.f + .48f * load ) * moved / width );
	// Limit the extra excursion where grooves intersect.
	return { height / ( 1.f + 3400.f * height * height ), load };
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
#undef HAND_READ
#undef HAND_DATA
#undef HAND_OUT
