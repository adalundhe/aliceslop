#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra::physics::cloth {
// The final course of a supported panel, in the same polar chart as
// the hanging material. Retain the true lip in 3D. A tucked first
// course can turn up and out before descending from its attachment.
class SewnEdge {
	struct Knot {
		V3 cm;
		float bearing;
	};
	std::vector<Knot> loop;
	static float area( V3 a, V3 b ) { return a.x * b.y - a.y * b.x; }

public:
	unsigned size() const { return unsigned( loop.size() ); }
	// Check adjacency in the source order before indexing by angle.
	void fit( unsigned count, const auto& start, const auto& finish ) {
		if ( count < 3 )
			throw std::invalid_argument( "Missing hanging edge" );
		std::vector<Knot> ordered;
		ordered.reserve( count );
		float turn = 0.f, direction = 0.f;
		for ( unsigned j = 0; j < count; ++j ) {
			const V3 a = start( j ), b = finish( j );
			if ( !simd_all( b == start( ( j + 1 ) % count ) ) || !std::isfinite( simd_length_squared( a ) ) ||
				 !( simd_length_squared( a.xy ) > 1.e-8f ) )
				throw std::invalid_argument( "Open hanging edge" );
			const float step = atan2f( area( a, b ), simd_dot( a.xy, b.xy ) );
			if ( j == 0 )
				direction = step;
			if ( !( step * direction > 0.f ) )
				throw std::invalid_argument( "Folded or repeated hanging edge" );
			turn += step;
			ordered.push_back( { a, atan2f( a.y, a.x ) } );
		}
		if ( !( std::abs( std::abs( turn ) - 6.283185307179586f ) < .001f ) )
			throw std::invalid_argument( "Unsupported winding of hanging edge" );
		std::sort( ordered.begin(), ordered.end(),
				   []( const Knot& a, const Knot& b ) { return a.bearing < b.bearing; } );
		loop = std::move( ordered );
	}

	V3 onRay( V3 p ) const {
		if ( loop.empty() || !( simd_length_squared( p.xy ) > 1.e-8f ) )
			throw std::logic_error( "Unbound panel bearing" );
		auto it = std::lower_bound( loop.begin(), loop.end(), atan2f( p.y, p.x ),
									[]( const Knot& q, float a ) { return q.bearing < a; } );
		const V3 a = ( it == loop.begin() ? loop.back() : *( it - 1 ) ).cm;
		const V3 b = ( it == loop.end() ? loop.front() : *it ).cm;
		const float u = area( p, a ), v = area( p, b );
		return a + std::clamp( u / ( u - v ), 0.f, 1.f ) * ( b - a );
	}

	// Two chart intervals. Unit derivative in original row units
	// at the lower join, zero mobile weight on the sewn line itself.
	float drop( V3 p, float startCm, float pitchCm ) const {
		if ( !( pitchCm > 0.f && p.z >= startCm ) )
			throw std::invalid_argument( "Bad hanging interval" );
		const float h = p.z - startCm, span = h + simd_distance( p, onRay( p ) );
		if ( !( span > 0.f ) )
			throw std::invalid_argument( "Empty hanging span" );
		const float u = h / span, r = 1.f - u;
		return std::clamp( 2.f * r - ( span / pitchCm - 2.f ) * u * r * r, 0.f, 2.f );
	}
};
} // namespace orra::physics::cloth
