#pragma once
#ifdef __METAL_VERSION__
#include <metal_stdlib>
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
#endif

namespace orra {
namespace street {
#ifdef __METAL_VERSION__
using namespace metal;
using V2 = float2;
#endif

// Absolute world centimetres. A hydraulic bed relative to the flat street
// datum, independent of contact triangles, camera origin and weather.
struct Profile {
	float heightCm;
	float porosity;		   // effective surface uptake fraction, 0..1
	float permeabilityMmH; // area-averaged infiltration capacity, mm/hour
	V2 grade;			   // dz/dx, dz/dy, uphill, cm/cm
};

namespace bed {
#ifndef __METAL_VERSION__
using std::floor;
#endif

// First derivatives travel with the value. No neighbouring profile calls.
struct Field {
	float z;
	V2 d;
};
inline Field operator+( Field a, Field b ) {
	return { a.z + b.z, a.d + b.d };
}
inline Field operator-( Field a, Field b ) {
	return { a.z - b.z, a.d - b.d };
}
inline Field operator*( Field a, float k ) {
	return { a.z * k, a.d * k };
}
inline Field operator*( Field a, Field b ) {
	return { a.z * b.z, a.d * b.z + b.d * a.z };
}
inline Field offset( Field a, float cm ) {
	return { a.z + cm, a.d };
}

// Exact absolute value except within the rounded shoulder. With radius
// r the parabola joins both sides with unit slope at +/-r.
inline Field rounded( Field a, float r ) {
	if ( a.z >= r )
		return a;
	if ( a.z <= -r )
		return a * -1.f;
	const float t = a.z / r;
	return { .5f * ( r + a.z * t ), a.d * t };
}
inline Field distanceToAxis( Field p ) {
	// Subtract an integral metre-grid origin before doing fine arithmetic.
	// At the +/-25 m wrap either the other axis wins or the surface is flat.
	p.z -= 5000.f * floor( p.z * .0002f + .5f );
	return rounded( p, 36.f );
}
inline Field edgeDistance( Field x, Field y ) {
	const Field a = distanceToAxis( x ), b = distanceToAxis( y );
	const Field delta = a - b;
	if ( delta.z <= -64.f )
		return a;
	if ( delta.z >= 64.f )
		return b;
	// A compact smooth minimum. The 36 cm crown radius keeps even the
	// central crossing non-negative. Both partials agree at the diagonal.
	return ( a + b - rounded( delta, 64.f ) ) * .5f;
}
inline Field ramp( Field a, float low, float high ) {
	const float v = ( a.z - low ) / ( high - low );
	const float t = v < 0.f ? 0.f : ( v > 1.f ? 1.f : v );
	return { t * t * ( 3.f - 2.f * t ), a.d * ( 6.f * t * ( 1.f - t ) / ( high - low ) ) };
}
// Compact C1 depression. The outer boundary contributes no gradient.
inline Field hollow( Field a, float radius ) {
	const float t = a.z / radius;
	const float w = 1.f - t * t;
	if ( w <= 0.f )
		return { 0.f, { 0.f, 0.f } };
	return { w * w, a.d * ( -4.f * t * w / radius ) };
}

// Two correlated-length fields from one four-corner lattice. The unsigned
// key also covers negative coordinates. Dyadic pitch avoids a centimetre
// phase error from multiplying large world coordinates by a rounded scale.
inline V2 marks( unsigned x, unsigned y ) {
	unsigned k = x * 0x9e3779b9u ^ y * 0x85ebca77u ^ 0x35d41b09u;
	k = ( k ^ ( k >> 16 ) ) * 0x7feb352du;
	k ^= k >> 15;
	return V2{ float( k & 65535u ), float( k >> 16 ) } * ( 1.f / 65535.f );
}
struct Wear {
	Field settle, track;
};
inline Wear damage( V2 p ) {
	constexpr float scale = 1.f / 128.f;
	const V2 q = p * scale;
	const V2 base{ floor( q.x ), floor( q.y ) };
	const unsigned i = unsigned( int( base.x ) ), j = unsigned( int( base.y ) );
	const V2 a = marks( i, j ), b = marks( i + 1u, j );
	const V2 c = marks( i, j + 1u ), d = marks( i + 1u, j + 1u );
	const V2 f = q - base;
	const V2 t = f * f * ( 3.f - 2.f * f );
	const V2 dt = ( 6.f * scale ) * f * ( 1.f - f );
	const V2 lo = a + ( b - a ) * t.x, hi = c + ( d - c ) * t.x;
	const V2 v = lo + ( hi - lo ) * t.y;
	const V2 dx = ( ( b - a ) + ( ( d - c ) - ( b - a ) ) * t.y ) * dt.x;
	const V2 dy = ( hi - lo ) * dt.y;
	return { { v.x, { dx.x, dy.x } }, { v.y, { dx.y, dy.y } } };
}

// Gutter.inl sets paired inlet centres on a 92 cm module at stations
// 3 and 17 of the run starting at X=288. The short upstream shoulder
// dies before the intersection. Across the other shoulders a 2.9 mm
// drop over 644 cm follows the order of the dressed channel's fall.
inline Field pairedFall( Field x ) {
	constexpr float first = 288.f + 3.f * 92.f, halfSpan = 7.f * 92.f;
	const bool upstream = x.z < first;
	const float station = x.z < first + halfSpan ? first : first + 2.f * halfSpan;
	return hollow( offset( x, -station ), upstream ? 88.f : halfSpan );
}
} // namespace bed

inline Profile profile( V2 worldCm ) {
	using namespace bed;
	const Field x{ worldCm.x, { 1.f, 0.f } }, y{ worldCm.y, { 0.f, 1.f } };
	const Field edge = edgeDistance( x, y );
	// The 0.5% working fall turns back toward the invert on the flags.
	// Roll the footway out to a constant base before the centre of a parcel.
	const Field e = edge.z < 620.f	 ? edge
					: edge.z > 740.f ? Field{ 680.f, { 0.f, 0.f } }
									 : offset( edge - rounded( offset( edge, -680.f ), 60.f ), 680.f ) * .5f;
	const Field invert = offset( e, -411.f );
	const Field channel = hollow( invert, 48.f );
	Field z = offset( rounded( invert, 32.f ), -393.f ) * .005f - channel * .125f;
	// Actual paired run only. Other blocks have the same continuous low
	// channel. Parcel-specific sink locations and mass flux belong to flow.
	if ( channel.z > 0.f && y.z > -500.f && y.z < 500.f && x.z > 476.f && x.z < 2496.f )
		z = z - channel * pairedFall( x ) * .29f;

	// Local settlement and broken wheel tracks. At 160 cm the two supports
	// are both identically zero. No orientation switch at a road crossing.
	const Wear wear = damage( worldCm );
	const Field bias = offset( wear.settle, -.5f );
	const Field lane = offset( e, e.z < 160.f ? -88.f : -232.f ) + bias * 9.f;
	const Field rut = hollow( lane, 22.f ) * ramp( wear.track, .26f, .72f );
	const Field bank = ramp( e, 294.f, 359.f );
	z = z + bias * offset( bank * -1.f, 1.f ) * .24f - rut * .32f;

	const float flag = ramp( e, 436.f, 448.f ).z;
	const float pores = .34f + .21f * flag + .14f * wear.settle.z - .17f * rut.z - .10f * channel.z;
	const float capacity =
		( 1.6f + 4.5f * wear.settle.z + 3.f * flag ) * ( 1.f - .59f * rut.z - .70f * channel.z );
	return { z.z, pores, capacity, z.d };
}
} // namespace street
} // namespace orra
