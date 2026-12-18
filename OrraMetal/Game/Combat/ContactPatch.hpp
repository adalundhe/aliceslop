#pragma once
#include "Game/Physics/Environmental.hpp"
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace orra::combat {
struct ContactPatch {
	V3 barycentric{};
	float areaCm2{};
	V3 pointCm{};
};

namespace patchfit {
using D = simd_double3;
struct Section {
	D weights{};
	double area{};
};
inline D wide( V3 p ) noexcept {
	return { p.x, p.y, p.z };
}
inline V3 narrow( D p ) noexcept {
	return { float( p.x ), float( p.y ), float( p.z ) };
}
inline bool finite( V3 p ) noexcept {
	return std::isfinite( p.x ) && std::isfinite( p.y ) && std::isfinite( p.z );
}

// Preserve the first nonzero term for thin circular segments.
inline double arcLoss( double angle ) noexcept {
	if ( angle >= .125 )
		return angle - std::sin( angle );
	const double x = angle * angle;
	return angle * x * ( 1. / 6 + x * ( -1. / 120 + x * ( 1. / 5040 + x * ( -1. / 362880 + x / 39916800 ) ) ) );
}

// Convex intersection in the face plane. The boundary alternates between
// surviving directed edges and CCW arcs. Integrate the chord polygon and
// add each arc's segment, including major arcs, about the disk centre.
// https://mathworld.wolfram.com/CircularSegment.html equations 15 and 22
inline Section sphere( const D ( &p )[3], D n, double n2, double r2 ) noexcept {
	constexpr double pi = std::numbers::pi;
	const double height = simd_dot( n, p[0] );
	const double disc = r2 * n2 - height * height;
	if ( !( disc > 0 ) )
		return {};
	const double lengths[]{ simd_dot( p[0], p[0] ), simd_dot( p[1], p[1] ), simd_dot( p[2], p[2] ) };
	if ( lengths[0] <= r2 && lengths[1] <= r2 && lengths[2] <= r2 )
		return { { 1. / 3, 1. / 3, 1. / 3 }, .5 * std::sqrt( n2 ) };
	const D centre = n * ( height / n2 );
	const double radius2 = disc / n2;
	D chord[6];
	int count = 0;
	bool inside = true;
	for ( int i = 0; i < 3; ++i ) {
		const int j = ( i + 1 ) % 3;
		const D line = simd_cross( p[i], p[j] );
		inside = inside && simd_dot( line, n ) >= 0;
		const D edge = p[j] - p[i];
		if ( ( lengths[i] >= r2 && simd_dot( p[i], edge ) >= 0 ) ||
			 ( lengths[j] >= r2 && simd_dot( p[j], edge ) <= 0 ) )
			continue;
		const double length2 = simd_dot( edge, edge );
		const double cut = r2 * length2 - simd_dot( line, line );
		if ( !( cut > 0 ) )
			continue;
		const D foot = simd_cross( edge, line ) / length2;
		const D offset = edge * ( std::sqrt( cut ) / length2 );
		chord[count++] = ( lengths[i] <= r2 ? p[i] : foot - offset ) - centre;
		chord[count++] = ( lengths[j] <= r2 ? p[j] : foot + offset ) - centre;
	}
	double area = 0;
	D moment{};
	if ( !count ) {
		if ( !inside )
			return {};
		area = pi * radius2;
	} else {
		const D normal = n / std::sqrt( n2 );
		for ( int i = 1; i + 1 < count; ++i ) {
			const D a = chord[i], b = chord[i + 1];
			const double piece = .5 * simd_dot( normal, simd_cross( a - chord[0], b - chord[0] ) );
			area += piece;
			moment += ( chord[0] + a + b ) * ( piece / 3 );
		}
		for ( int i = 1; i < count; i += 2 ) {
			const D a = chord[i], b = chord[( i + 1 ) % count], span = b - a;
			const double width2 = simd_dot( span, span );
			if ( width2 == 0 )
				continue;
			double angle = std::atan2( simd_dot( normal, simd_cross( a, span ) ), simd_dot( a, b ) );
			if ( angle < 0 )
				angle += 2 * pi;
			area += .5 * radius2 * arcLoss( angle );
			// The segment's radial first moment is chord length cubed / 12.
			moment += simd_cross( span, normal ) * ( width2 / 12 );
		}
	}
	if ( !( area > 0 ) )
		return {};
	const D q = centre + moment / area - p[0];
	const double u = simd_dot( n, simd_cross( q, p[2] - p[0] ) ) / n2;
	const double v = simd_dot( n, simd_cross( p[1] - p[0], q ) ) / n2;
	return { { 1 - u - v, u, v }, area };
}

// Each plane lists signed distances for the three material corners.
// A convex clip adds at most one vertex. The caller chooses whether
// the requested area is surface area or projection on an active plane.
template <size_t countPlanes>
inline Section interior( const D ( &sides )[countPlanes], double twiceArea ) noexcept {
	D polygon[2][3 + countPlanes]{ { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } } };
	int count = 3, src = 0;
	for ( const D side : sides ) {
		if ( simd_reduce_max( side ) <= 0 )
			return {};
		if ( simd_reduce_min( side ) >= 0 )
			continue;
		D from = polygon[src][count - 1];
		double df = simd_dot( from, side );
		int size = 0;
		// A plane adds at most one vertex. Fail closed on numerical overflow.
		for ( int i = 0; i < count; ++i ) {
			const D to = polygon[src][i];
			const double dt = simd_dot( to, side );
			if ( ( df < 0 && dt > 0 ) || ( df > 0 && dt < 0 ) ) {
				if ( size == int( 3 + countPlanes ) )
					return {};
				polygon[1 - src][size++] = from + ( to - from ) * ( df / ( df - dt ) );
			}
			if ( dt >= 0 ) {
				if ( size == int( 3 + countPlanes ) )
					return {};
				polygon[1 - src][size++] = to;
			}
			from = to;
			df = dt;
		}
		if ( size < 3 )
			return {};
		src = 1 - src;
		count = size;
	}
	const D* points = polygon[src];
	double ratio = 0;
	D moment{};
	for ( int i = 1; i + 1 < count; ++i ) {
		const D u = points[i], next = points[i + 1];
		const double piece = simd_dot( points[0], simd_cross( u - points[0], next - points[0] ) );
		ratio += piece;
		moment += ( points[0] + u + next ) * ( piece / 3 );
	}
	if ( !( ratio > 0 ) )
		return {};
	return { moment / ratio, .5 * ratio * twiceArea };
}

// Successive convex clipping, after Sutherland and Hodgman (1974).
// https://doi.org/10.1145/360767.360802
// Barycentric vertices keep the area ratio independent of world location.
inline Section box( const D ( &p )[3], D n, double n2, D half, D axis, double w ) noexcept {
	const double vv = simd_dot( axis, axis ), scale = vv + w * w;
	const auto local = [&]( D v ) {
		return ( w * w - vv ) * v + axis * ( 2 * simd_dot( axis, v ) ) - simd_cross( axis, v ) * ( 2 * w );
	};
	// A supporting plane flush with the face has no interior overlap.
	if ( std::abs( simd_dot( n, p[0] ) ) * scale >= simd_dot( simd_abs( local( n ) ), half ) )
		return {};
	const D v[]{ local( p[0] ), local( p[1] ), local( p[2] ) };
	// Reject edge and corner tangencies before division in the clipper.
	// Each vector tests one triangle edge crossed with all three box axes.
	// https://fileadmin.cs.lth.se/cs/Personal/Tomas_Akenine-Moller/pubs/tribox.pdf#page=2
	for ( int i = 0; i < 3; ++i ) {
		const D e = v[( i + 1 ) % 3] - v[i], a = simd_abs( e );
		const D lo = simd_cross( e, v[i] ), other = simd_cross( e, v[( i + 2 ) % 3] );
		const D span = ( a.yzx * half.zxy + a.zxy * half.yzx ) * scale;
		if ( simd_any( ( span > 0 ) &
					   ( ( simd_min( lo, other ) >= span ) | ( simd_max( lo, other ) <= -span ) ) ) )
			return {};
	}
	D sides[6];
	int l = 0;
	for ( int k = 0; k < 3; ++k )
		for ( double sign : { -1., 1. } )
			sides[l++] = half[k] * scale + sign * D{ v[0][k], v[1][k], v[2][k] };
	return interior( sides, std::sqrt( n2 ) );
}
} // namespace patchfit

// Instantaneous world-space intersection only. The caller chooses the pose
// and validates the event. Binary64 intermediates are not exact predicates.
[[nodiscard]] inline ContactPatch contactPatch( const physics::Arrival& arrival,
												const std::array<V3, 3>& triangleWorldCm ) noexcept {
	using namespace patchfit;
	const auto& t = triangleWorldCm;
	const auto shape = arrival.sourceShape;
	const V4 rotation = arrival.sourceRotation;
	// Same orientation validity as Physics/RigidGeometry.hpp.
	if ( !arrival.source || !finite( arrival.sourceCentreCm ) || !finite( shape.halfCm ) ||
		 !( simd_reduce_min( shape.halfCm ) > 0 ) ||
		 !( std::abs( simd_length_squared( rotation ) - 1.f ) < .0002f ) || !finite( t[0] ) ||
		 !finite( t[1] ) || !finite( t[2] ) )
		return {};
	const D centre = wide( arrival.sourceCentreCm );
	const D p[]{ wide( t[0] ) - centre, wide( t[1] ) - centre, wide( t[2] ) - centre };
	const D ab = p[1] - p[0], ac = p[2] - p[0], n = simd_cross( ab, ac );
	const double n2 = simd_dot( n, n );
	if ( !( n2 > 0 ) )
		return {};
	const D half = wide( shape.halfCm );
	Section section;
	if ( shape.kind == physics::Geometry::Sphere && half.x == half.y && half.y == half.z )
		section = sphere( p, n, n2, half.x * half.x );
	else if ( shape.kind == physics::Geometry::Box )
		section = box( p, n, n2, half, wide( rotation.xyz ), rotation.w );
	else
		return {};
	if ( !( section.area > 0 && section.area <= std::numeric_limits<float>::max() ) )
		return {};
	const float area = float( section.area );
	const D weights = section.weights;
	const V3 bary = narrow( weights );
	const V3 point = narrow( wide( t[0] ) + ab * weights.y + ac * weights.z );
	if ( !( area > 0 ) || !finite( bary ) || simd_reduce_min( bary ) < 0 || !finite( point ) )
		return {};
	return { bary, area, point };
}
} // namespace orra::combat
