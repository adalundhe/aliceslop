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

enum : unsigned { columns = 16, rows = 10, groups = 32, capacity = 32 * groups };
struct Index {
	unsigned present[rows * columns];
	unsigned mask[rows * columns][groups];
	// Time outside the exposure, UNORM16. Zero is a full shutter.
	unsigned short absent[capacity];
};
static_assert( groups <= 32 && sizeof( Index ) % 16 == 0 );
} // namespace wet_lens
