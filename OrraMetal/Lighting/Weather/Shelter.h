#pragma once
#ifdef __METAL_VERSION__
namespace shelter {
using Point = float3;
constant int Side = 1008;
constant float
#else
#include "Scene.hpp"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
namespace orra::shelter {
using Point = V3;
using Texel = _Float16;
using std::abs;
using std::max;
using std::min;
inline constexpr int Side = 1008;
inline constexpr float
#endif
	// Distances above the underground boundary are positive. The sign
	// distinguishes sloped screens from flat caps in one channel.
	OffsetCm = 80.f;

// Each 25 m half-block has an integral number of bins at every scale.
// The actor's neighbourhood keeps the same 10 cm lattice during a move.
// Farther out the pitch progresses to 25, 50 and 500 cm. The outermost
// columns are reserved for the climate rule with no overhead geometry.
inline int address( float cm ) {
	const float d = abs( cm );
	const float t = min( min( d * .1f, 150.f + d * .04f ), min( 250.f + d * .02f, 430.f + d * .002f ) );
	const float u = min( t, 501.f );
	return int( float( Side / 2 ) + ( cm < 0.f ? -u : u ) );
}
inline float centreCm( int i ) {
	const float u = float( i - Side / 2 ) + .5f;
	const float t = abs( u );
	const float d = max( max( t * 10.f, t * 25.f - 3750.f ), max( t * 50.f - 12500.f, t * 500.f - 215000.f ) );
	return u < 0.f ? -d : d;
}

// Compare a receiving roof at the stored XY. This
// avoids treating the uphill half of a texel as a separate overhang.
// Material normals can tilt independently and must stay out of the test.
inline float compare( float value, int x, int y, Point p, Point geometricNormal ) {
	const float z = p.z + OffsetCm, height = abs( value );
	if ( value < 0.f && z >= 0.f && geometricNormal.z > .1f ) {
		const float adjust =
			( ( p.x - centreCm( x ) ) * geometricNormal.x + ( p.y - centreCm( y ) ) * geometricNormal.y ) /
			geometricNormal.z;
		// Only correct near the receiving plane. A different face under a
		// steep canopy can otherwise project several storeys above it. Limit
		// the residual to half of one 10 cm near cell plus binary16 error.
		const float tolerance = height * ( 1.f / 2048.f );
		const float gap = z - height + adjust;
		if ( abs( gap ) <= 5.f + tolerance )
			return gap >= -tolerance ? 1.f : 0.f;
	}
	return z >= height ? 1.f : 0.f;
}

#ifdef __METAL_VERSION__
inline float exposure( texture2d<half> field, Point p, Point geometricNormal ) {
	const int x = address( p.x ), y = address( p.y );
	return compare( float( field.read( uint2( x, y ) ).r ), x, y, p, geometricNormal );
}
#else
inline float exposure( std::span<const Texel> field, Point p, Point geometricNormal ) {
	if ( field.size() != size_t( Side * Side ) || !std::isfinite( simd_reduce_add( p ) ) ||
		 !std::isfinite( simd_reduce_add( geometricNormal ) ) )
		throw std::invalid_argument( "Invalid shelter sample" );
	const int x = address( p.x ), y = address( p.y );
	return compare( float( field[x + y * Side] ), x, y, p, geometricNormal );
}
#endif
}
