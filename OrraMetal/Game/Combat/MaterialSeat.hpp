#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace orra::combat {
// Project one pair along the separating normal at first contact. The
// relative displacements over the overlap polygon are piecewise affine.
// On each pair the deepest support is at a vertex of that polygon, which
// is either an original projected corner or a crossing of the two rims.
// No force or damage is issued here. A cleared surface cannot pull.
struct MaterialSeat {
	struct Face {
		V3 point[3];
		V3& operator[]( int i ) { return point[i]; }
		V3 operator[]( int i ) const { return point[i]; }
	};
	struct Span {
		float depth = -std::numeric_limits<float>::infinity();
		V3 source{}, target{};
		bool overlapping() const { return std::isfinite( depth ); }
		float restraint() const { return std::max( 0.f, depth ); }
	};
	// n points from the sender into the receiving material. Local space
	// keeps small relative displacements independent of station origin.
	static Span project( const Face& sender, const Face& body, V3 n ) {
		Span out;
		const auto cross = [&]( V3 a, V3 b ) { return simd_dot( n, simd_cross( a, b ) ); };
		const auto test = [&]( V3 delta, V3 x, V3 y ) {
			const float depth = simd_dot( n, delta );
			if ( depth > out.depth )
				out = { depth, x, y };
		};
		auto corner = [&]( int i, V3 p, const Face& b, bool source ) {
			const auto l = b[1] - b[0], r = b[2] - b[0], d = p - b[0];
			const float area = cross( l, r );
			if ( area == 0.f )
				return;
			const float u = cross( d, r ) / area, v = cross( l, d ) / area;
			if ( u >= 0.f && v >= 0.f && u + v <= 1.f ) {
				V3 corner{};
				corner[i] = 1.f;
				const V3 other{ 1.f - u - v, u, v };
				const V3 relative = d - u * l - v * r;
				if ( source )
					test( relative, corner, other );
				else
					test( -relative, other, corner );
			}
		};
		for ( int i = 0; i < 3; ++i ) {
			corner( i, sender[i], body, true );
			corner( i, body[i], sender, false );
			const auto a = sender[i], l = sender[( i + 1 ) % 3] - a;
			for ( int j = 0; j < 3; ++j ) {
				const auto b = body[j], r = body[( j + 1 ) % 3] - b, d = b - a;
				const float det = cross( l, r );
				if ( det == 0.f )
					continue;
				const float u = cross( d, r ) / det, v = cross( d, l ) / det;
				if ( u >= 0.f && u <= 1.f && v >= 0.f && v <= 1.f ) {
					V3 x{}, y{};
					x[i] = 1.f - u;
					x[( i + 1 ) % 3] = u;
					y[j] = 1.f - v;
					y[( j + 1 ) % 3] = v;
					test( u * l - d - v * r, x, y );
				}
			}
		}
		return out;
	}
};
} // namespace orra::combat
