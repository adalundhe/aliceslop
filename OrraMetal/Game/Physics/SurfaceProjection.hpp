#pragma once
#include "Game/Physics/Surface.hpp"

// Project an existing local contact disk onto a rigid, consistently
// outward-wound triangle shell inside the collision shape. The table is
// read only during the first accepted material change in a chart cell.
namespace orra::physics::surface {
template <class Vertices, class Point>
Anchor projectShell( const Site& site, const Vertices& mesh, Point point ) {
	using D = simd_double3;
	if ( !mesh.size() || mesh.size() % 3 || !rigid::bounded( site.pointCm, 5.e5f ) ||
		 !( std::abs( simd_length_squared( site.normal ) - 1.f ) < .0005f ) ||
		 !( site.radiusCm >= .0025f && site.radiusCm <= 2.f ) )
		return {};
	const D p = rigid::wideCoordinates( site.pointCm );
	const D n = simd_normalize( rigid::wideCoordinates( site.normal ) );
	const double support = simd_dot( p, n );
	if ( !( support > 0. ) )
		return {};
	const double tolerance = 16. * std::numeric_limits<float>::epsilon() * support;
	// Rank a direct hit before a partial overlap, then take the first
	// front when moving inward. At a shared edge prefer the facing
	// normal. Equal fronts have a stable order independent of winding start.
	using Score = std::tuple<double, double, double, double, double, double>;
	Score best{};
	Anchor selected = Anchor::hidden();
	for ( size_t i = 0; i < mesh.size(); i += 3 ) {
		const V3 A = point( mesh[i] ), B = point( mesh[i + 1] ), C = point( mesh[i + 2] );
		if ( !rigid::bounded( A, 5.e5f ) || !rigid::bounded( B, 5.e5f ) || !rigid::bounded( C, 5.e5f ) )
			return {};
		const D a = rigid::wideCoordinates( A ) - p, b = rigid::wideCoordinates( B ) - p,
				c = rigid::wideCoordinates( C ) - p;
		const D face = simd_cross( b - a, c - a );
		const double area2 = simd_length_squared( face );
		if ( !( area2 > 0. ) )
			return {};
		const double toward = simd_dot( face, n );
		if ( !( toward > 0. ) )
			continue;
		const auto candidate = [&]( D delta, double separation2 ) {
			const double depth = -simd_dot( delta, n );
			if ( depth < -tolerance || depth > support + tolerance ||
				 !( separation2 < double( site.radiusCm ) * site.radiusCm ) )
				return;
			const D normal = face / std::sqrt( area2 );
			const Score score{ separation2, std::max( 0., depth ), -simd_dot( normal, n ), normal.x, normal.y,
							   normal.z };
			if ( selected.kind == Anchor::Kind::Shell && !( score < best ) )
				return;
			// A grazing overlap must stay inside the original support disk.
			const float radius = float( site.radiusCm - std::sqrt( separation2 ) );
			if ( radius < .0025f )
				return;
			const auto narrow = []( D v ) { return V3{ float( v.x ), float( v.y ), float( v.z ) }; };
			best = score;
			selected = Anchor::shell( narrow( p + delta ), narrow( normal ), radius );
		};

		// The triple products are signed edge functions in the contact
		// plane. Retain double precision through the side and depth tests.
		const auto edge = [&]( D x, D y ) { return simd_dot( simd_cross( x, y ), n ); };
		if ( edge( a, b ) >= 0. && edge( b, c ) >= 0. && edge( c, a ) >= 0. ) {
			candidate( n * ( simd_dot( face, a ) / toward ), 0. );
			continue;
		}
		if ( selected.kind == Anchor::Kind::Shell && std::get<0>( best ) == 0. )
			continue;
		// Outside the projected triangle the closest point lies on an edge
		// or vertex. Evaluate the segment parameter in the contact plane
		// and lift it back onto the actual three-dimensional triangle.
		const auto boundary = [&]( D from, D to ) {
			const D d = to - from;
			const D u = from - n * simd_dot( from, n ), v = d - n * simd_dot( d, n );
			const double vv = simd_length_squared( v );
			const double t = vv > 0. ? std::clamp( -simd_dot( u, v ) / vv, 0., 1. ) : 0.;
			candidate( from + t * d, simd_length_squared( u + t * v ) );
		};
		boundary( a, b );
		boundary( b, c );
		boundary( c, a );
	}
	return selected;
}
} // namespace orra::physics::surface
