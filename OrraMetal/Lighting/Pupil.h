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
// The low word persists with the contact while the high byte
// measures recoil. Decouple local wetting, mobility and ridge spacing.
// No per-frame noise enters the projected surface.
inline float wetVariation( unsigned mark, unsigned lane ) {
	unsigned v = ( mark & 65535u ) + 0x9e3779b9u * lane;
	v = ( v ^ ( v >> 16u ) ) * 0x7feb352du;
	v = ( v ^ ( v >> 15u ) ) * 0x846ca68bu;
	return float( ( v ^ ( v >> 16u ) ) >> 8u ) * ( 1.f / 16777216.f );
}
// Contact angles vary around an advancing sheet. Put extra reach into
// two local sectors instead of repeating teeth around the entire rim.
// The area coordinate is q^2. Remove the mean and first harmonic of
// each sector, retaining area and the zero first mode used for tilt.
struct Sector {
	float angle, echo, skew;
	float flat, hook, front, back, fan;
};
inline Sector rimSectors( unsigned mark ) {
	const float wet = wetVariation( mark, 1u );
	const float hold = wetVariation( mark, 2u );
	const float phase = 6.283185307f * wetVariation( mark, 18u );
	const float second = 1.28f + 3.76f * wetVariation( mark, 19u );
	const float skew = 6.283185307f * wetVariation( mark, 20u );
	const float atRest = .084f + .248f * hold * hold;
	const float scale = atRest + ( 1.f - atRest ) * rimRecoil( mark );
	return { phase,
			 second,
			 skew,
			 ( .307f + .042f * rimStrength( mark ) ) * scale,
			 ( .038f + .106f * hold ) * scale,
			 ( .098f + .312f * wet ) * scale,
			 ( .022f + .227f * wetVariation( mark, 21u ) ) * scale,
			 ( .08f + .231f * wet ) * wet * rimRecoil( mark ) };
}
// F(theta) = cos(theta/2)^32. Constant = C(32,16)/2^32.
// First cosine coefficient = 2*C(32,15)/2^32.
inline Rim ledge( float angle ) {
	constexpr float base = 601080390.f / 4294967296.f;
	constexpr float tilt = 1131445440.f / 4294967296.f;
	const float c = cos( angle ), s = sin( angle );
	const float t = .5f + .5f * c, t2 = t * t, t4 = t2 * t2, t8 = t4 * t4;
	const float p = t * t2 * t4 * t8;
	return { p * t - base - tilt * c, ( tilt - 8.f * p ) * s };
}
inline float skinLimit( unsigned mark ) {
	if ( !mark )
		return 1.f;
	const auto m = rimSectors( mark );
	// Convex in cos(theta), with maximum at the centre of a sector.
	return sqrt( 1.f + m.flat + m.hook + .598f * ( m.front + m.back ) + m.fan );
}
inline Rim rimAt( float angle, unsigned mark ) {
	if ( !mark )
		return { 1.f, 0.f };
	const auto m = rimSectors( mark );
	const float a = angle - m.angle;
	const float b = 2.f * a + .69f * sin( m.skew );
	const float c = 3.f * a + m.skew;
	const Rim f = ledge( a ), g = ledge( a - m.echo );
	// A short packet can break up on one flank. The opposing rim
	// stays smooth. The envelope is degree six, so the carrier leaves
	// the area and first harmonic unchanged. Its heel vanishes in the
	// trough of the broad mode, keeping the radial map positive.
	const float freq = 10.f + float( ( mark >> 9u ) & 7u );
	const float theta = freq * a + m.skew;
	const float w = .5f + .5f * cos( a );
	const float w3 = w * w * w;
	const float wing = .5f + .5f * cos( b );
	const float pattern = m.fan * w3 * w * wing;
	const float change = -m.fan * w3 * ( 2.f * sin( a ) * wing + w * sin( b ) );
	// Two interfering lobes within this short sector avoid an even
	// succession of teeth. Integer harmonics above seven leave
	// the zeroth and first area moments untouched.
	const float second = freq + 3.f + float( ( mark >> 1u ) & 3u );
	const float phase = second * a + m.echo + m.angle;
	const float mix = .22f + .52f * wetVariation( mark, 24u );
	const float carrier = ( 1.f - mix ) * cos( theta ) + mix * cos( phase );
	const float velocity = -( 1.f - mix ) * freq * sin( theta ) - mix * second * sin( phase );
	const float r = sqrt( 1.f + m.flat * cos( b ) + m.hook * sin( c ) + m.front * f.radius + m.back * g.radius +
						  pattern * carrier );
	const float d = -2.f * m.flat * sin( b ) + 3.f * m.hook * cos( c ) + m.front * f.derivative +
					m.back * g.derivative + change * carrier + pattern * velocity;
	return { r, .5f * d / r };
}

// The front of a descending drop rolls. The rear contact line
// stretches into the trace. With u along the motion, x=g(u) and
// y=v/g'(u) have unit Jacobian, including at the centre of the head.
// This retains the same area and height integral on a lobed footprint.
struct Runner {
	float front, tail, shift, transverse;
};
#ifndef __METAL_VERSION__
using std::asinh;
using std::sinh;
#endif
inline Runner runner( WetFoot foot, unsigned mark ) {
	const float spread = rimRecoil( mark );
	const float pull = foot.stretch - 1.f;
	const float retreat = ( 1.f - spread ) * ( 1.f - spread );
	const float tail = pull * retreat * ( .78f + .86f * wetVariation( mark, 15u ) );
	// Bits 24..30 store the signed component of lag across the
	// instantaneous roll. Bit 31 is reserved for a deposited strip.
	const int lane = int( ( ( mark >> 24u ) + 64u ) & 127u ) - 64;
	const float turn = float( lane ) / 63.f;
	// Offset from the rear cubic averaged over a unit paraboloid.
	return { 1.f + pull * ( .052f + .65f * spread ), tail, .0485043636f * tail, turn * pull * retreat * .69f };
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
// Shift each transverse section together. The transform still
// has determinant one. A straight path needs no extra displacement.
inline float turnAt( Runner p, float u ) {
	const float back = min( 0.f, u );
	return -p.transverse * ( .0485043636f + back * back * back );
}
inline float turnSlope( Runner p, float u ) {
	const float back = min( 0.f, u );
	return -3.f * p.transverse * back * back;
}
inline float turnBound( Runner p, float r ) {
	return max( p.transverse, -p.transverse ) * ( .0485043636f + r * r * r );
}
inline float runnerFrom( Runner p, float x ) {
	const float a = ( x - p.shift ) / p.front;
	if ( a >= 0.f || p.tail <= 1.e-8f )
		return a;
	const float k = sqrt( 3.f * p.tail / p.front );
	return ( 2.f / k ) * sinh( asinh( 1.5f * k * a ) * ( 1.f / 3.f ) );
}
inline float runnerBound( Runner p, float r ) {
	const float skew = sqrt( p.tail * p.tail + p.transverse * p.transverse );
	return r * p.front + skew * ( r * r * r + .0485043636f );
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
