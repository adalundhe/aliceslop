#pragma once
#ifdef __METAL_VERSION__
namespace wet_lens {
using Pair = float2;
using Direction = float3;
#else
#include "Shared.h"
#include "Lighting/Transport.h"
#include "Lighting/Pupil.h"
namespace orra::wet_lens {
using Pair = V2;
using Direction = V3;
#endif

// A bundle of parallel rays inside a spherical water cap. The pupil is
// a disk on the contact plane. Lengths here are in curvature radii.
// Local X points toward the centre of the pupil. Clipping the transverse
// distance |origin x ray| to 1/n removes the region of total reflection.
struct Pencil {
	Direction water;
	float centre, pupil, base, cosine, ior;
	float mid, halfWidth, invY;
};
inline Pencil pencil( float pupil, float base, float distance, float cosine, float ior, Pair tangent ) {
	const float curvature = sqrt( max( 0.f, 1.f - cosine * cosine ) ) / base;
	const float p = pupil * curvature, r = base * curvature, d = distance * curvature;
	const float x = tangent.x / ior, y = tangent.y / ior;
	const float z = sqrt( max( 0.f, 1.f - x * x - y * y ) );
	const float centre = cosine * x / z;
	const float width = sqrt( 1.f - y * y ) / ( ior * z );
	const float lo = max( max( -r, d - p ), centre - width );
	const float hi = min( min( r, d + p ), centre + width );
	return { { x, y, z },		   d, p, r, cosine, ior, .5f * ( hi + lo ), .5f * max( 0.f, hi - lo ),
			 1.f / ( 1.f - y * y ) };
}
// Cosine-spaced midpoint quadrature. The X nodes integrate a circle
// exactly. Normalise the transverse weights to integrate a chord exactly.
#ifdef __METAL_VERSION__
constant Pair
#else
inline constexpr Pair
#endif
	along[8] = { { -0.9807852804f, 0.0766117903f }, { -0.8314696123f, 0.2181719203f },
				 { -0.5555702330f, 0.3265173532f }, { -0.1950903220f, 0.3851534790f },
				 { 0.1950903220f, 0.3851534790f },	{ 0.5555702330f, 0.3265173532f },
				 { 0.8314696123f, 0.2181719203f },	{ 0.9807852804f, 0.0766117903f } },
	across[6] = { { -0.9659258263f, 0.1339745962f }, { -0.7071067812f, 0.3660254038f },
				  { -0.2588190451f, 0.5000000000f }, { 0.2588190451f, 0.5000000000f },
				  { 0.7071067812f, 0.3660254038f },	 { 0.9659258263f, 0.1339745962f } };
struct Stripe {
	float x, mid, halfHeight, area;
};
inline Stripe stripe( Pencil b, unsigned i ) {
	const Pair t = along[i];
	const float x = b.mid + b.halfWidth * t.x;
	const float dx = x - b.centre;
	const float h = sqrt( max( 0.f, min( b.base * b.base - x * x, b.pupil * b.pupil - dx * dx ) ) );
	const float offset = x * b.water.z - b.cosine * b.water.x;
	const float centre = b.water.y * ( x * b.water.x + b.cosine * b.water.z ) * b.invY;
	const float span = sqrt( max( 0.f, ( 1.f / ( b.ior * b.ior ) - offset * offset * b.invY ) * b.invY ) );
	const float low = max( -h, centre - span );
	const float high = min( h, centre + span );
	const float hh = .5f * max( 0.f, high - low );
	return { x, .5f * ( low + high ), hh, t.y * b.halfWidth * hh };
}
struct Exit {
	Direction ray;
	float solidAngle;
	float fraction;
};
inline Exit refractAt( Pencil b, Stripe s, unsigned j ) {
	const Pair t = across[j];
	const float y = s.mid + t.x * s.halfHeight;
	const Direction o = { s.x, y, b.cosine };
	const float axis = o.x * b.water.x + o.y * b.water.y + o.z * b.water.z;
	const float ci = sqrt( max( 0.f, 1.f + axis * axis - o.x * o.x - o.y * o.y - o.z * o.z ) );
	const auto out = transport::dielectric( ci, b.ior );
	if ( out.cosT <= 0.f )
		return {};
	const float slope = b.ior * ci - out.cosT;
	const Direction ray = b.ior * b.water - slope * ( o + ( ci - axis ) * b.water );
	const float da = s.area * t.y;
	// The solid-angle Jacobian is sin(theta_t-theta_i)/r times the
	// derivative of that angle with respect to r=sin(theta_i).
	const float omega = da * b.water.z * slope * slope / max( 1.e-10f, ci * out.cosT );
	return { ray, omega, da * ( 1.f - out.reflection ) / ( 3.14159265359f * b.pupil * b.pupil ) };
}
} // namespace wet_lens
