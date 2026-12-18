#pragma once

// Draws the edge of a region that is only known as a distance: negative inside, positive outside. The engine
// tests a zone this way, so the line drawn is the line the engine uses, for every shape it has and any it
// gains.

#include "Stage.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace orra::stage {

// The line where distance is `level`, on the flat square of half-width `half` through `origin` spanned by the
// unit vectors u and v. Appends pairs of points.
template <class Distance>
void contour( std::vector<V3>& out, V3 origin, V3 u, V3 v, double half, double level, Distance&& distance,
			  int cells = 40 ) {
	const auto at = [&]( double a, double b ) {
		return V3{ origin.x + u.x * a + v.x * b, origin.y + u.y * a + v.y * b, origin.z + u.z * a + v.z * b };
	};
	const double step = 2. * half / cells;
	std::vector<double> field( size_t( cells + 1 ) * size_t( cells + 1 ) );
	for ( int j = 0; j <= cells; ++j )
		for ( int i = 0; i <= cells; ++i )
			field[size_t( j ) * size_t( cells + 1 ) + size_t( i )] =
				double( distance( at( -half + i * step, -half + j * step ) ) ) - level;
	// Where the line crosses one edge of a cell, by the two distances at its ends.
	const auto cross = [&]( double a0, double b0, double f0, double a1, double b1, double f1 ) {
		const double t = std::abs( f0 - f1 ) > 1.e-12 ? f0 / ( f0 - f1 ) : 0.5;
		return at( a0 + ( a1 - a0 ) * t, b0 + ( b1 - b0 ) * t );
	};
	for ( int j = 0; j < cells; ++j ) {
		for ( int i = 0; i < cells; ++i ) {
			const double a0 = -half + i * step, a1 = a0 + step, b0 = -half + j * step, b1 = b0 + step;
			const double f00 = field[size_t( j ) * size_t( cells + 1 ) + size_t( i )];
			const double f10 = field[size_t( j ) * size_t( cells + 1 ) + size_t( i + 1 )];
			const double f01 = field[size_t( j + 1 ) * size_t( cells + 1 ) + size_t( i )];
			const double f11 = field[size_t( j + 1 ) * size_t( cells + 1 ) + size_t( i + 1 )];
			V3 found[4];
			int count = 0;
			if ( ( f00 < 0. ) != ( f10 < 0. ) )
				found[count++] = cross( a0, b0, f00, a1, b0, f10 );
			if ( ( f10 < 0. ) != ( f11 < 0. ) )
				found[count++] = cross( a1, b0, f10, a1, b1, f11 );
			if ( ( f01 < 0. ) != ( f11 < 0. ) )
				found[count++] = cross( a0, b1, f01, a1, b1, f11 );
			if ( ( f00 < 0. ) != ( f01 < 0. ) )
				found[count++] = cross( a0, b0, f00, a0, b1, f01 );
			// Two crossings are one piece of the line. Four are two pieces, joined here in the order found.
			for ( int k = 0; k + 1 < count; k += 2 ) {
				out.push_back( found[k] );
				out.push_back( found[k + 1] );
			}
		}
	}
}

// How wide a square around `origin` must be to hold all of a region and `margin` beyond it, up to `most`.
template <class Distance>
[[nodiscard]] double reach( V3 origin, double start, double margin, double most, Distance&& distance ) {
	double half = std::max( start, 50. );
	static constexpr V3 axes[3] = { { 1., 0., 0. }, { 0., 1., 0. }, { 0., 0., 1. } };
	for ( ; half < most; half *= 2. ) {
		bool outside = true;
		// The six faces of the cube, coarsely: a region that reaches one of them is not yet held.
		for ( int axis = 0; axis < 3 && outside; ++axis ) {
			const V3 n = axes[axis], u = axes[( axis + 1 ) % 3], v = axes[( axis + 2 ) % 3];
			for ( int side = -1; side <= 1 && outside; side += 2 )
				for ( int j = -4; j <= 4 && outside; ++j )
					for ( int i = -4; i <= 4 && outside; ++i ) {
						const double a = half * i / 4., b = half * j / 4.;
						const V3 at{ origin.x + n.x * half * side + u.x * a + v.x * b,
									 origin.y + n.y * half * side + u.y * a + v.y * b,
									 origin.z + n.z * half * side + u.z * a + v.z * b };
						outside = double( distance( at ) ) > margin;
					}
		}
		if ( outside )
			break;
	}
	return std::min( half, most );
}

} // namespace orra::stage
