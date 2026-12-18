#pragma once
#include "Game/Combat/FaceSweep.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace orra::combat {
namespace axial {
// Each lane holds the same coordinate at opposite ends of the interval.
// Subtract a moving origin once. All nine pairwise differences survive.
using Ends = simd_double2;
using Axis = simd_double3;
struct Chord {
	Ends x, y, z;
	Ends project( Axis n ) const { return x * n.x + y * n.y + z * n.z; }
	Axis first() const { return { x.x, y.x, z.x }; }
	Axis last() const { return { x.y, y.y, z.y }; }
	Axis twiceMiddle() const { return first() + last(); }
};
inline Chord relative( const FaceMotion& f, int i, const FaceMotion& origin ) {
	const Axis p = __builtin_convertvector( f.from[i], Axis ) - __builtin_convertvector( origin.from[0], Axis );
	const Axis q = __builtin_convertvector( f.to[i], Axis ) - __builtin_convertvector( origin.to[0], Axis );
	return { Ends{ p.x, q.x }, Ends{ p.y, q.y }, Ends{ p.z, q.z } };
}

// A projected maximum of moving vertices is convex in time. The chord
// between endpoint maxima encloses it from above. Minima work in reverse.
// Both signed overlap chords must be nonnegative at the SAME instant.
struct Projection {
	Ends aLow, aHigh, bLow, bHigh;
	Projection( Ends a, Ends b, Ends c, Ends d, Ends e )
		: aLow( simd_min( Ends{}, simd_min( a, b ) ) ), aHigh( simd_max( Ends{}, simd_max( a, b ) ) ),
		  bLow( simd_min( c, simd_min( d, e ) ) ), bHigh( simd_max( c, simd_max( d, e ) ) ) {}
	double extent() const {
		const Ends r = simd_max( simd_max( -aLow, aHigh ), simd_max( -bLow, bHigh ) );
		return std::max( r.x, r.y );
	}
};
struct Window {
	double low, high;
	static constexpr double eps = std::numeric_limits<double>::epsilon();
	bool clip( Ends side ) {
		// A change of sign makes the denominator a sum of magnitudes.
		// Round the quotient outward, including its subtraction error.
		if ( side.x < 0. ) {
			if ( side.y < 0. )
				return false;
			low = std::max( low, side.x / ( side.x - side.y ) - 4. * eps );
		} else if ( side.y < 0. )
			high = std::min( high, side.x / ( side.x - side.y ) + 4. * eps );
		return low <= high;
	}
	bool overlap( const Projection& p, double scale ) {
		// Use the computed axis as an arbitrary fixed direction. If M
		// bounds the absolute dot-product sum of every relative point,
		// a signed gap incurs < 32 eps M in binary64. Also enclose the
		// solver's residual of 160 eps per component of |p|+|u|+|v|,
		// at most 6 M in projection. Round ambiguous gaps toward overlap.
		const double pad = 1024. * eps * scale;
		return clip( p.aHigh - p.bLow + pad ) && clip( p.bHigh - p.aLow + pad );
	}
	bool coordinate( const Projection& p, double& scale ) {
		scale = p.extent();
		return overlap( p, scale );
	}
};
} // namespace axial

// Necessary condition only. A surviving pair still needs closingFaceEntry.
// Use the same original interval and caller deadline for both queries.
inline bool canMeet( const FaceMotion& source, const FaceMotion& target, float through = 1.f ) {
	using namespace axial;
	if ( !( through > 0.f ) || !std::isfinite( through ) )
		return false;
	const auto a = relative( source, 1, source ), b = relative( source, 2, source );
	const auto c = relative( target, 0, source ), d = relative( target, 1, source );
	const auto e = relative( target, 2, source );
	Window time{ 0., std::min( 1., double( through ) ) };
	double x, y, z;
	if ( !time.coordinate( Projection( a.x, b.x, c.x, d.x, e.x ), x ) ||
		 !time.coordinate( Projection( a.y, b.y, c.y, d.y, e.y ), y ) ||
		 !time.coordinate( Projection( a.z, b.z, c.z, d.z, e.z ), z ) )
		return false;
	const Axis extent{ x, y, z };
	auto overlaps = [&]( Axis n ) {
		const double scale = simd_dot( simd_abs( n ), extent );
		return scale == 0. || time.overlap( Projection( a.project( n ), b.project( n ), c.project( n ),
														d.project( n ), e.project( n ) ),
											scale );
	};
	// Reject wide tangential misses along the closest approach of the
	// two centroids. Axis construction needs no division or unit normals.
	const Axis start = c.first() + d.first() + e.first() - a.first() - b.first();
	const Axis travel = c.last() + d.last() + e.last() - a.last() - b.last() - start;
	const bool moving = simd_any( travel != 0. );
	if ( !overlaps( moving ? simd_cross( travel, simd_cross( start, travel ) ) : start ) )
		return false;
	const Axis u = a.twiceMiddle(), v = b.twiceMiddle();
	const Axis w = d.twiceMiddle() - c.twiceMiddle(), r = e.twiceMiddle() - c.twiceMiddle();
	const Axis n = simd_cross( u, v ), m = simd_cross( w, r );
	if ( !overlaps( n ) || !overlaps( m ) )
		return false;
	// Try edge normals in the projection perpendicular to travel. If
	// travel is in the face plane use that plane's in-plane edge axes.
	const Axis s = simd_dot( n, travel ) == 0. ? n : travel;
	const Axis t = simd_dot( m, travel ) == 0. ? m : travel;
	return overlaps( simd_cross( s, u ) ) && overlaps( simd_cross( s, v ) ) &&
		   overlaps( simd_cross( s, v - u ) ) && overlaps( simd_cross( t, w ) ) &&
		   overlaps( simd_cross( t, r ) ) && overlaps( simd_cross( t, r - w ) );
}
} // namespace orra::combat
