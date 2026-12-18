#pragma once
#ifndef __METAL_VERSION__
#include "Game/Runtime/Shared.h"
#include <cmath>
namespace orra {
#endif

// Fixed addresses into the final deformed skin stream. All lengths are cm.
// Each row is an actual transverse cut of the source hair, not a card.
struct BrowThread {
	unsigned cut[4][4];
	V4 dye;	 // linear pigment and diameter scale
	V4 wave; // camber, crossing, offset along normal, reach
	V4 root; // skin normal in head space and roll of the section
};
struct DownThread {
	unsigned a, b, c;
	float radius;
	V4 seat;  // two barycentrics, length, inclination from normal
	V4 basis; // components of smooth normal in the material triangle
	V4 rake;  // local growth direction in head space and pigment variation
};
static_assert( sizeof( BrowThread ) == 112 );
static_assert( sizeof( DownThread ) == 64 );

// A resolved crossing may have two different reflection cones. Store the
// diagonal and off-diagonal components of E[T T^t] alongside the first
// moment. Weight by each shaft's existing concentration, so dye, diameter
// and root-to-tip extinction retain their original weights.
namespace keratin {
#ifdef __METAL_VERSION__
using Ray3 = float3;
inline float reachRoot( float a ) {
	return sqrt( a );
}
#else
using Ray3 = V3;
inline float reachRoot( float a ) {
	return std::sqrt( a );
}
#endif
struct Crossing {
	Ray3 first, second;
	float blend;
};
inline float inner3( Ray3 a, Ray3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline float bound01( float a ) {
	return a < 0.f ? 0.f : a > 1.f ? 1.f : a;
}
inline float softEntry( float v ) {
	const float t = bound01( v );
	return t * t * ( 3.f - 2.f * t );
}
inline Ray3 projection( Ray3 d, Ray3 r, Ray3 u ) {
	return d * u + Ray3{ r.x * u.y + r.y * u.z, r.x * u.x + r.z * u.z, r.y * u.x + r.z * u.y };
}
// For exactly two orientations the centred moment is rank one. Its
// eigenvector is their chord. Intersect that chord with the unit sphere,
// choosing the two weights so the result has the submitted first moment.
// For multiple directions retain the residual spread inside each lobe.
// No stable separation exists for an isotropic distribution.
inline Crossing crossing( Ray3 axis, V4 diagonal, Ray3 pair ) {
	const Crossing single{ axis, axis, 0.f };
	const float strength = diagonal.w;
	if ( !( strength > 0.f ) )
		return single;
	const Ray3 centre = axis / strength;
	const float spread = 1.f - inner3( centre, centre );
	if ( !( spread > .003f ) )
		return single;
	const Ray3 d = diagonal.xyz / strength - centre * centre;
	const Ray3 r = pair / strength - Ray3{ centre.x * centre.y, centre.x * centre.z, centre.y * centre.z };
	// A covariance column with a large diagonal is nonzero even if the
	// principal direction is perpendicular to the mean. Squaring the
	// matrix action avoids a coordinate-dependent signed initial guess.
	Ray3 v = d.x >= d.y && d.x >= d.z ? Ray3{ d.x, r.x, r.y }
			 : d.y >= d.z			  ? Ray3{ r.x, d.y, r.z }
									  : Ray3{ r.y, r.z, d.z };
	for ( int i = 0; i < 3; i++ )
		v = projection( d, r, v / spread );
	const float q = inner3( v, v );
	if ( !( q > 1.e-12f ) )
		return single;
	v /= reachRoot( q );
	const float fraction = bound01( inner3( v, projection( d, r, v ) ) / spread );
	const float active =
		fraction * softEntry( ( fraction - .55f ) / .39f ) * softEntry( ( spread - .003f ) / .013f );
	if ( !( active > 0.f ) )
		return single;
	const float offset = inner3( v, centre );
	const float extent = reachRoot( offset * offset + spread * active );
	const float a = extent - offset, b = extent + offset;
	// Use a non-negative weight even when the near intersection is
	// smaller than a half-precision raster increment.
	if ( !( a > 0.f && b > 0.f ) )
		return single;
	return { ( centre + v * a ) * strength, ( centre - v * b ) * strength, a / ( 2.f * extent ) };
}
} // namespace keratin

#ifndef __METAL_VERSION__
} // namespace orra
#endif
