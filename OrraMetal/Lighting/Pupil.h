#pragma once
// Intersection of the entrance pupil and the base of a spherical cap,
// measured on the filter in millimetres. Both radii include projection.
#ifdef __METAL_VERSION__
namespace wet_lens {
#else
#include <algorithm>
#include <cmath>
namespace orra::wet_lens {
using std::acos;
using std::max;
using std::min;
using std::sqrt;
#endif

// Deform a circular contact region without changing its area. In units
// of contact radius take (u,v) to (L*u + K*(v²-Q), v/L) along the flow.
// The map is one-to-one with unit determinant. Applying it through
// the whole cap preserves volume. Q keeps the mass centre still.
// 2*K < L keeps the outline strictly convex, even at the nose.
struct WetFoot {
	float x, y, stretch, bow, mean;
};
inline WetFoot wetFoot( float u, float v, float cosine ) {
	const float e = sqrt( u * u + v * v );
	const float t = 1.f - cosine;
	const float q = ( 4.f / 3.f - t + .2f * t * t ) / ( 4.f * ( 1.f + cosine ) * ( 1.f - t / 3.f ) );
	if ( !( e > 0.f ) )
		return { 1.f, 0.f, 1.f, 0.f, q };
	const float a = min( 1.92f, e );
	return { u / e, v / e, 1.f + a, .68f * a, q };
}
inline WetFoot unpackFoot( unsigned code, float cosine ) {
	const int x = int( ( ( code & 255u ) + 128u ) & 255u ) - 128;
	const int y = int( ( ( ( code >> 8u ) & 255u ) + 128u ) & 255u ) - 128;
	return wetFoot( float( x ) / 64.f, float( y ) / 64.f, cosine );
}
inline float radialBound( WetFoot f ) {
	return f.stretch + f.bow * ( 1.f - f.mean );
}

// Angular contour in the stretched contact plane. Its angular mean
// square is one, so the spread and recoil keep the original wet area.
// The same line determines the optical gradient and coalescence.
struct Rim {
	float radius, derivative;
};
#ifndef __METAL_VERSION__
using std::cos;
using std::sin;
#endif
inline float rimStrength( unsigned mark ) {
	return float( mark & 255u ) / 255.f;
}
inline float rimRecoil( unsigned mark ) {
	return float( ( mark >> 16u ) & 255u ) / 255.f;
}
// The second harmonic of a growing wave narrows the wet fingers.
// Avoid multiples of three in their count, which produce a visibly
// repeating threefold pattern. No two angular modes differ by one.
// The squared radial profile has constant mean and no first harmonic.
inline float rimSize( unsigned mark ) {
	return ( .053f + .176f * rimRecoil( mark ) ) * ( .82f + rimStrength( mark ) * .38f );
}
inline float rimScale( float lobe ) {
	return 1.f / sqrt( 1.f + .61995f * lobe * lobe );
}
inline float skinLimit( unsigned mark ) {
	const float lobe = rimSize( mark );
	return mark ? ( 1.f + 1.97f * lobe ) * rimScale( lobe ) : 1.f;
}
inline Rim rimAt( float angle, unsigned mark ) {
	if ( !mark )
		return { 1.f, 0.f };
	const float phase = 6.283185307f * float( ( mark >> 8u ) & 127u ) / 128.f;
	const float count = 5.f + float( ( mark >> 2u ) & 1u ) * 2.f + float( ( mark >> 3u ) & 1u ) * 3.f;
	const float lobe = rimSize( mark );
	const float a = 3.f * angle + phase, b = count * angle + 2.43f * phase, c = ( count + 3.f ) * angle - phase;
	const float u = cos( b ), v = sin( b );
	const float norm = rimScale( lobe );
	const float q =
		1.f + lobe * ( .51f * sin( a ) + .91f * u + .29f * ( 2.f * u * u - 1.f ) + .26f * sin( c ) );
	const float dq =
		lobe * ( 1.53f * cos( a ) - count * v * ( .91f + 1.16f * u ) + .26f * ( count + 3.f ) * cos( c ) );
	return { q * norm, dq * norm };
}

// The front of a descending drop rolls. The rear contact line
// stretches into the trace. With u along the motion, x=g(u) and
// y=v/g'(u) have unit Jacobian, including at the centre of the head.
// This retains the same area and height integral on a lobed footprint.
struct Runner {
	float front, tail, shift;
};
#ifndef __METAL_VERSION__
using std::asinh;
using std::sinh;
#endif
inline Runner runner( WetFoot foot, unsigned mark ) {
	const float spread = rimRecoil( mark );
	const float pull = foot.stretch - 1.f;
	const float retreat = ( 1.f - spread ) * ( 1.f - spread );
	const float tail = pull * retreat * 1.16f;
	// Offset from the rear cubic averaged over a unit paraboloid.
	return { 1.f + pull * ( .052f + .65f * spread ), tail, .0485043636f * tail };
}
inline float runnerAt( Runner p, float u ) {
	const float back = min( 0.f, u );
	return p.front * u + p.shift + p.tail * back * back * back;
}
inline float runnerSlope( Runner p, float u ) {
	const float back = min( 0.f, u );
	return p.front + 3.f * p.tail * back * back;
}
inline float runnerBend( Runner p, float u ) {
	return 6.f * p.tail * min( 0.f, u );
}
inline float runnerFrom( Runner p, float x ) {
	const float a = ( x - p.shift ) / p.front;
	if ( a >= 0.f || p.tail <= 1.e-8f )
		return a;
	const float k = sqrt( 3.f * p.tail / p.front );
	return ( 2.f / k ) * sinh( asinh( 1.5f * k * a ) * ( 1.f / 3.f ) );
}
inline float runnerBound( Runner p, float r ) {
	return r * ( p.front + p.tail * r * r ) + p.shift;
}

struct Overlap {
	float fraction;	 // fraction of pupil receiving deviated light
	float shiftMm;	 // centroid from drop centre toward pupil centre
	float momentMm2; // central polar second moment per unit area
};

inline float segment( float radius, float cut, float height ) {
	// A small circular segment is ill-conditioned in the acos form.
	// Integral of 2 h² / sqrt(R² - h²) from zero to the chord half-height.
	if ( cut > .94f * radius ) {
		const float x = height * height / ( radius * radius );
		return height * height * height / radius *
			   ( 2.f / 3.f + x * ( .2f + x * ( 3.f / 28.f + x * ( 5.f / 72.f ) ) ) );
	}
	return radius * radius * acos( max( -1.f, min( 1.f, cut / radius ) ) ) - cut * height;
}

inline Overlap overlap( float pupil, float base, float distance ) {
	if ( !( base > 0.f && pupil > 0.f && distance >= 0.f && distance < base + pupil ) )
		return {};
	const float a2 = pupil * pupil, r2 = base * base;
	if ( distance + base <= pupil )
		return { r2 / a2, 0.f, .5f * r2 };
	if ( distance + pupil <= base )
		return { 1.f, distance, .5f * a2 };
	const float d2 = distance * distance;
	const float x = .5f * ( distance + ( base - pupil ) * ( base + pupil ) / distance );
	const float y = distance - x;
	const float h = sqrt( max( 0.f, ( pupil + base - distance ) * ( pupil + base + distance ) *
										( distance + pupil - base ) * ( distance + base - pupil ) ) ) *
					.5f / distance;
	const float s = segment( base, x, h );
	const float t = segment( pupil, y, h );
	const float area = s + t;
	if ( !( area > 0.f ) )
		return {};
	// The two chord moments +/- 2h^3/3 cancel in the first moment.
	const float centre = min( base, distance * t / area );
	const float m = ( .5f * ( s * r2 + t * a2 ) + d2 * t - distance * h * h * h ) / area - centre * centre;
	return { min( 1.f, area / ( 3.14159265359f * a2 ) ), centre, max( 0.f, min( .5f * min( r2, a2 ), m ) ) };
}

enum : unsigned { columns = 12, rows = 9, groups = 32, capacity = 32 * groups };
struct Index {
	unsigned present[rows * columns];
	unsigned mask[rows * columns][groups];
	// Time outside the exposure, UNORM16. Zero is a full shutter.
	unsigned short absent[capacity];
	unsigned short outline[capacity];
	unsigned material[capacity];
	float acceleration[4]; // rho*g_parallel / tension in inverse square mm
};
static_assert( groups <= 32 && sizeof( Index ) % 16 == 0 );

// Maximum transverse reach of the raised cap on the contact plane,
// including the air-side silhouette. With a shallow wetting angle the
// disk contains the silhouette throughout the whole camera cone.
inline float projectedReach( float radius, float cosine, float maxSlope ) {
	const float projection = sqrt( 1.f + maxSlope * maxSlope );
	if ( cosine * projection >= maxSlope )
		return radius;
	return radius * ( projection - cosine * maxSlope ) / sqrt( max( 1.e-12f, 1.f - cosine * cosine ) );
}

} // namespace wet_lens
