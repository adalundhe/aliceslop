#pragma once
#ifdef __METAL_VERSION__
namespace fluid_filter {
using Axis = float2;
inline float project( Axis a, Axis b ) {
	return dot( a, b );
}
#else
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
namespace orra::physics::fluid_filter {
using Axis = V2;
using std::max;
using std::min;
using std::sqrt;
inline float project( Axis a, Axis b ) {
	return simd_dot( a, b );
}
#endif

// Both axes of the pixel in water-plane cm. In particular a grazing
// view often resolves one direction when the other is far beyond Nyquist.
struct Pixel {
	Axis dx, dy;
	float trace, area2;
};
inline Pixel footprint( Axis dx, Axis dy ) {
	float area = dx.x * dy.y - dx.y * dy.x;
	return { dx, dy, project( dx, dx ) + project( dy, dy ), area * area };
}
inline float gain( float q2 ) {
	if ( q2 >= 9.8696044f )
		return 0.f;
	float u = max( 0.f, ( q2 - 4.84f ) / ( 9.8696044f - 4.84f ) );
	return ( 1.f - q2 / 24.f ) * ( 1.f - u * u * ( 3.f - 2.f * u ) );
}
// Lower bounds over all directions and all radii up to the largest
// supported annulus. Reject before computing hashes for distant rain.
inline bool unresolved( Pixel p, float k2, float maxRadiusCm ) {
	float t = p.trace;
	return t > 0.f && ( k2 * p.area2 >= 9.8696044f * t ||
						k2 * t * t >= 9.8696044f * ( 60.f * maxRadiusCm * maxRadiusCm + t ) );
}
// Two angular quadrature nodes for a uniform direction distribution.
// The small-pixel contribution is exactly quadratic in projected q².
// Clip the angular domain before quadrature. The sine of its end
// angle bounds its weight. Individual waves also account for curvature.
inline float meanPower( Pixel p, float k2 ) {
	float span = sqrt( max( 0.f, p.trace * p.trace - 4.f * p.area2 ) );
	float lo = max( 0.f, .5f * k2 * ( p.trace - span ) );
	if ( lo >= 9.8696044f )
		return 0.f;
	float hi = .5f * k2 * ( p.trace + span );
	float top = min( hi, 9.8696044f );
	float weight = hi > top ? sqrt( ( top - lo ) / ( hi - lo ) ) : 1.f;
	float mean = .5f * ( top + lo ), delta = .35355339059f * ( top - lo );
	float a = gain( mean - delta ), b = gain( mean + delta );
	return .5f * weight * ( a * a + b * b );
}
// Local expansion of distance gives a linear radial term plus the
// squared tangential offset divided by 2r. For a uniform unit pixel,
// 12 Var(phase) equals k² times the expression below through second
// order in that distance expansion. The centre is regularized by
// rejecting wavelengths unresolved across the full footprint there.
inline float radial( Pixel p, Axis direction, float radiusCm, float k2 ) {
	if ( radiusCm < .35f )
		return gain( k2 * p.trace );
	float x = project( p.dx, direction ), y = project( p.dy, direction );
	float a = p.dx.x * direction.y - p.dx.y * direction.x;
	float b = p.dy.x * direction.y - p.dy.y * direction.x;
	float aa = a * a, bb = b * b, sum = aa + bb;
	float curve = ( sum * sum + 3.f * aa * bb ) / ( 60.f * radiusCm * radiusCm );
	return gain( k2 * ( x * x + y * y + curve ) );
}
// C1 envelope in cells/radian along the group and across the
// carrier. c² + I(a²+b²) = 1 keeps both height and slope variance.
// Yurovskaya et al. (2013), figs 6–7, report weak anisotropy at
// decimetre scales. The two quadratures share the same four hashes.
struct WaveBand {
	float group, lateral, carrier;
};
inline constexpr WaveBand shortBand() {
	return { .07957747155f, .12732395447f, .96123760987f };
}
inline constexpr WaveBand gravityBand() {
	return { .15915494309f, .375f, .66360319581f };
}
inline WaveBand band( Axis k ) {
	// Authored wave numbers are in rad/cm and do not depend on view,
	// wind strength or time. λ >= 10 cm selects the decimetre band.
	return project( k, k ) <= .39478417604f ? gravityBand() : shortBand();
}
inline constexpr float gradientPower() {
	return 3.372178004f;
}
inline constexpr float curvaturePower() {
	return 59.72355091f;
}
inline constexpr unsigned packetMask() {
	return 2047u;
}
inline Axis perpendicular( Axis x ) {
	return { -x.y, x.x };
}

// Mean squared variation of the SLOPE, including gradients of the
// envelope. The two latter arguments are rates in envelope cells.
// The second lane is a wider aperture for the stop band. It adds
// the variance of an equal-width uniform spectrum out to its edge.
inline Axis packetVariation( WaveBand w, float frequency, float group, float crossRate ) {
	const float a = w.group, b = w.lateral, c = w.carrier;
	constexpr float I = gradientPower(), J = curvaturePower();
	const float U = c * c * I + a * a * J + b * b * I * I;
	const float V = c * c * I + a * a * I * I + b * b * J;
	const float mean = frequency * frequency + 4.f * c * a * I * frequency * group + U * group * group +
					   V * crossRate * crossRate;
	const float stop = frequency * frequency + 3.f * I * ( group * group + crossRate * crossRate );
	return { mean, stop };
}
inline Axis packetAperture( WaveBand w, float axial, float all ) {
	const Axis along = packetVariation( w, w.carrier, w.group, 0.f );
	const Axis side = packetVariation( w, 0.f, 0.f, w.lateral );
	return ( along - side ) * axial + side * all;
}
inline Axis packetSpread( Axis k, Axis dx, Axis dy, float trace ) {
	const Axis q{ project( k, dx ), project( k, dy ) };
	const float axial = project( q, q );
	const float all = trace * project( k, k );
	// Both moment pairs are constants. Keep the tighter stop band
	// even where the broader angular distribution lowers axial power.
	const Axis sharp = packetAperture( shortBand(), axial, all );
	if ( band( k ).lateral == shortBand().lateral )
		return sharp;
	Axis broad = packetAperture( gravityBand(), axial, all );
	broad.y = max( broad.y, max( sharp.x, sharp.y ) );
	return broad;
}
inline float packetGain( Axis spread ) {
	const float edge = max( spread.x, spread.y );
	if ( edge >= 9.8696044f )
		return 0.f;
	const float u = max( 0.f, ( edge - 4.84f ) / ( 9.8696044f - 4.84f ) );
	return ( 1.f - spread.x / 24.f ) * ( 1.f - u * u * ( 3.f - 2.f * u ) );
}

#ifdef __METAL_VERSION__
using Codes = uint4;
using Quad = float4;
inline float project( Quad a, Quad b ) {
	return dot( a, b );
}
inline Quad lanes( Codes a ) {
	return float4( a );
}
inline Axis integerCell( Axis x ) {
	return floor( x );
}
inline float inverseRoot( float x ) {
	return rsqrt( x );
}
#else
using Codes = simd_uint4;
using Quad = V4;
inline float project( Quad a, Quad b ) {
	return simd_dot( a, b );
}
inline Quad lanes( Codes a ) {
	return __builtin_convertvector( a, Quad );
}
inline Axis integerCell( Axis x ) {
	return { std::floor( x.x ), std::floor( x.y ) };
}
inline float inverseRoot( float x ) {
	return 1.f / std::sqrt( x );
}
using std::cos;
using std::sin;
#endif

// Four independent incident power measurements use six bits each.
// A carrier sees only its own upwind axes. The packed weighted sum
// still describes total power, including unresolved modes, while
// the resolved pattern retains the incoming angular distribution.
inline float exposure( Quad channels, Axis k ) {
	const Axis q = k * k;
	const Axis e{ k.x >= 0.f ? channels.x : channels.y, k.y >= 0.f ? channels.z : channels.w };
	const float q2 = q.x + q.y;
	return q2 > 0.f ? project( e, q ) / ( 63.f * q2 ) : 0.f;
}

// PCG RXS-M-XS applied to four periodic cell identities. Only the
// leading two output bits are required for the independent quadratures.
inline Codes packetCodes( Axis cell ) {
	const unsigned x = unsigned( int( cell.x ) ), y = unsigned( int( cell.y ) );
	const Codes left = Codes{ x, x + 1u, x, x + 1u } & packetMask();
	const Codes low = Codes{ y, y, y + 1u, y + 1u } & packetMask();
	const Codes state = ( ( low << 11u ) | left ) * 747796405u + 2891336453u;
	return ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
}
struct Packet {
	float value;
	Axis slope;
};
inline Packet packet( Axis k, float phase, Axis anchor, Axis delta ) {
	const WaveBand wv = band( k );
	const Axis lateral = perpendicular( k );
	const float along = project( k, delta );
	const Axis at = anchor + Axis{ along * wv.group, project( lateral, delta ) * wv.lateral };
	const Axis cell = integerCell( at );
	const Axis t = at - cell;
	const Axis s = t * t * ( 3.f - 2.f * t );
	const Axis a = 1.f - s;
	const Axis norm = a * a + s * s;
	const Axis rate = 6.f * t * ( 1.f - t ) / norm;
	const float inv = .70710678119f * inverseRoot( norm.x * norm.y );
	const Codes hash = packetCodes( cell );
	const Quad re = 2.f * lanes( hash >> 31u ) - 1.f;
	const Quad im = 2.f * lanes( ( hash >> 30u ) & 1u ) - 1.f;
	const float angle = phase + wv.carrier * along;
	const float c = cos( angle ) * inv, d = sin( angle ) * inv;
	const Quad h = c * re - d * im;
	const Quad w = Quad{ a.x, s.x, a.x, s.x } * Quad{ a.y, a.y, s.y, s.y };
	const float height = project( h, w );
	const float carrier = -project( d * re + c * im, w );
	// The derivative of a normalized [1-s,s] is its perpendicular
	// multiplied by s' / ((1-s)^2+s^2). No finite differences at seams.
	const float du = project( h, Quad{ -w.y, w.x, -w.w, w.z } ) * rate.x;
	const float dv = project( h, Quad{ -w.z, -w.w, w.x, w.y } ) * rate.y;
	return { height, k * ( wv.carrier * carrier + wv.group * du ) + lateral * ( wv.lateral * dv ) };
}
} // namespace fluid_filter
