#pragma once
#ifndef __METAL_VERSION__
#include <algorithm>
#include <cmath>
#endif
// Kept identical in MSL and C++. Signed lattice coordinates map to
// unsigned mod 2^32. A key identifies a moving volume, not a screen cell.
namespace field_sample {
inline unsigned mixBits( unsigned x ) {
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	return x ^ ( x >> 16 );
}
inline unsigned cellKey( unsigned level, unsigned x, unsigned y, unsigned z ) {
	unsigned r = mixBits( level ^ 0x5cb16bbdu );
	r = mixBits( r + x );
	r = mixBits( r + y );
	return mixBits( r + z );
}
inline float unitSample( unsigned x ) {
	return ( float( mixBits( x ) >> 9 ) + .5f ) * ( 1.f / 8388608.f );
}
// Smooth integral of K(u)=15/16(1-u^2)^2 on [-1,1]. This is a real
// shutter integral along the projected path, including fractional ends.
// Stratify the integrated parcel along the history of its actual
// trajectory. Keep the stratum of an identity for both rendered poses.
inline float longitudinal( unsigned seed, unsigned lane, unsigned lanes ) {
	return ( float( lane ) + .25f + .5f * unitSample( seed ^ 0x52ce2aau ) ) / float( lanes );
}
inline float cumulative( float u ) {
	if ( u <= -1.f )
		return 0.f;
	if ( u >= 1.f )
		return 1.f;
	const float square = u * u;
	return .5f + u * ( .9375f + square * ( -.625f + square * .1875f ) );
}
inline float grainKernel( float u ) {
	float a = 1.f - u * u;
	return a > 0.f ? .9375f * a * a : 0.f;
}
inline float trackDensity( float x, float h ) {
	if ( h < .015625f )
		return grainKernel( x );
	return ( cumulative( x + h ) - cumulative( x - h ) ) / ( 2.f * h );
}
// Reconstruction of an unresolved population. A real drop is allowed
// its own peak. A weighted representative must not paint the sum of
// several thousand drops onto the same dot or streak. Broaden the
// reconstruction kernel, retaining its full spatial/shutter integral.
inline float reconstruction( float physicalPx, float opticalPx2, float halfPathPx, float lensPx ) {
#ifndef __METAL_VERSION__
	using std::max;
	using std::min;
	using std::sqrt;
#endif
	constexpr float top = .9375f;
	const float natural = 3.14159265f * physicalPx * physicalPx;
	const float peak = natural * top / lensPx * min( top / lensPx, .5f / max( .00001f, halfPathPx ) );
	// The second bound is a reconstruction tolerance in optical depth,
	// independent of display brightness or the incident radiance.
	const float demand = opticalPx2 / max( peak, .125f );
	return max( lensPx, top * min( sqrt( demand ), .5f * demand / max( .00001f, halfPathPx ) ) );
}

} // namespace field_sample
