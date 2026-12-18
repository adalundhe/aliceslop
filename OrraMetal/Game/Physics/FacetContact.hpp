#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>

namespace orra::physics {
// Nearest point on the finite patch. Distant triangles never impose
// an infinite tangent plane on an unrelated contact.
struct FacetContact {
	V3 point{}, normal{};
	float squared;
	explicit FacetContact( float reach ) : squared( reach * reach ) {}
	bool found() const { return simd_length_squared( normal ) > .5f; }
	static V3 edge( V3 p, V3 a, V3 b ) {
		const V3 ab = b - a;
		return a + std::clamp( simd_dot( p - a, ab ) / std::max( 1.e-16f, simd_dot( ab, ab ) ), 0.f, 1.f ) * ab;
	}
	bool near( V3 p, V3 lo, V3 hi ) const {
		return simd_distance_squared( p, simd_clamp( p, lo, hi ) ) < squared;
	}
	// a, b, c are in outward winding. Keep the normal at the closest
	// point on an edge pointing away from the body, also from inside.
	void consider( V3 p, V3 a, V3 b, V3 c ) {
		if ( !near( p, simd_min( a, simd_min( b, c ) ), simd_max( a, simd_max( b, c ) ) ) )
			return;
		const V3 u = b - a, v = c - a, x = p - a, n = simd_cross( u, v );
		const float area = simd_dot( n, n ), z = simd_dot( x, n );
		if ( area <= 1.e-12f || z * z >= area * squared )
			return;
		const float s = simd_dot( simd_cross( x, v ), n ), t = simd_dot( simd_cross( u, x ), n );
		V3 q, axis;
		if ( s >= 0.f && t >= 0.f && s + t <= area ) {
			q = p - ( z / area ) * n;
			axis = n;
		} else {
			q = edge( p, a, b );
			const V3 bc = edge( p, b, c ), ca = edge( p, c, a );
			if ( simd_distance_squared( p, bc ) < simd_distance_squared( p, q ) )
				q = bc;
			if ( simd_distance_squared( p, ca ) < simd_distance_squared( p, q ) )
				q = ca;
			axis = ( z < 0.f ? q - p : p - q );
			if ( simd_dot( axis, axis ) < 1.e-10f )
				axis = n;
		}
		const float d = simd_distance_squared( p, q );
		if ( d >= squared )
			return;
		squared = d;
		point = q;
		normal = simd_normalize( axis );
	}
	// Minimum outward change when a second backing has already been
	// respected. A compatibility bound prevents large tangential jumps
	// where the two normals oppose each other across a narrow crease.
	static V3 separate( V3 axis, float depth, V3 backing, float clearance, float travel ) {
		if ( depth <= 0.f )
			return {};
		const float c = std::clamp( simd_dot( axis, backing ), -1.f, 1.f );
		if ( c * depth >= -clearance )
			return depth * axis;
		const auto lateral = axis - c * backing;
		const float l2 = simd_length_squared( lateral );
		const float along = depth + c * clearance;
		if ( l2 <= 1.e-8f )
			return -clearance * backing;
		return -clearance * backing + lateral * std::min( along / l2, travel / std::sqrt( l2 ) );
	}
};
} // namespace orra::physics
