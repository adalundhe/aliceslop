#pragma once
#include "Engine/Core/Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace orra::touchTest {
inline void require( bool value, const char* why ) {
	if ( !value )
		throw std::runtime_error( why );
}
inline V3 along( V3 a, V3 b, float t ) {
	return a + ( b - a ) * t;
}
inline V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}

struct Hit {
	float squared = std::numeric_limits<float>::max(), t = 0;
	int face = -1;
	bool piercing = false;
	void keep( float d, float u, int index, bool cut = false ) {
		if ( d < squared || ( cut && !piercing ) )
			*this = { d, u, index, cut };
	}
};
struct Bounds {
	V3 low{ 1.e20f, 1.e20f, 1.e20f }, high{ -1.e20f, -1.e20f, -1.e20f };
	void add( V3 p ) {
		low = simd_min( low, p );
		high = simd_max( high, p );
	}
	float squared( const Bounds& other ) const {
		return simd_length_squared( simd_max( V3{}, simd_max( low - other.high, other.low - high ) ) );
	}
	bool contains( V3 v ) const { return simd_all( v >= low ) && simd_all( v <= high ); }
};
struct Face {
	V3 a, b, c;
	unsigned part;
	bool nail;
	V3 step{};
	void nearest( V3 p, V3 q, int index, Hit& best ) const {
		// Independent segment-to-triangle distance. Check incident interior,
		// endpoint projections and all three edge pairs, including parallel edges.
		const V3 d = q - p, u = b - a, v = c - a, n = simd_cross( u, v );
		const float level = simd_dot( n, n );
		if ( level > 1.e-18f ) {
			const float h = simd_dot( p - a, n ), g = simd_dot( d, n );
			const float t = std::abs( g ) > 1.e-15f ? std::clamp( -h / g, 0.f, 1.f ) : 0.f;
			const auto plane = [&]( float f ) {
				V3 r = p - a + d * f;
				float s = simd_dot( simd_cross( r, v ), n ), w = simd_dot( simd_cross( u, r ), n );
				if ( s < 0.f || w < 0.f || s + w > level )
					return;
				float gap = h + g * f;
				bool cut = f > 0.f && f < 1.f && std::abs( g ) > 1.e-15f;
				best.keep( cut ? 0.f : ( gap * gap ) / level, f, index, cut );
			};
			plane( t );
			if ( best.piercing )
				return;
			if ( t != 0.f )
				plane( 0 );
			if ( t != 1.f )
				plane( 1 );
		}
		const float dd = simd_dot( d, d );
		const auto edge = [&]( V3 x, V3 y ) {
			const V3 e = y - x, r = p - x;
			float ee = simd_dot( e, e ), de = simd_dot( d, e ), dr = simd_dot( d, r ), er = simd_dot( e, r );
			auto unit = []( float t ) { return std::clamp( t, 0.f, 1.f ); };
			if ( ee < 1.e-16f )
				return;
			const auto det = dd * ee - de * de;
			float t = det > dd * ee * 1.e-6f ? unit( ( de * er - ee * dr ) / det ) : 0.f;
			const float w = unit( ( er + de * t ) / ee );
			if ( dd > 1.e-16f )
				t = unit( ( de * w - dr ) / dd );
			best.keep( simd_length_squared( r + d * t - e * w ), t, index );
		};
		edge( a, b );
		edge( b, c );
		edge( c, a );
	}
};

class Surface {
	struct Node {
		Bounds bounds;
		unsigned begin, end, left = 0, right = 0;
	};
	std::vector<Node> nodes;
	unsigned build( unsigned begin, unsigned end ) {
		unsigned id = unsigned( nodes.size() );
		Node node{ {}, begin, end };
		for ( unsigned j = begin; j < end; ++j ) {
			auto& f = faces[j];
			node.bounds.add( f.a );
			node.bounds.add( f.b );
			node.bounds.add( f.c );
		}
		nodes.push_back( node );
		if ( end - begin > 8 ) {
			V3 span = node.bounds.high - node.bounds.low;
			unsigned dim = span.x >= span.y ? 0 : 1;
			if ( span.z > span[dim] )
				dim = 2;
			auto mid = begin + ( end - begin ) / 2;
			std::nth_element( faces.begin() + begin, faces.begin() + mid, faces.begin() + end,
							  [&]( const Face& a, const Face& b ) {
								  return ( a.a + a.b + a.c )[dim] < ( b.a + b.b + b.c )[dim];
							  } );
			auto left = build( begin, mid ), right = build( mid, end );
			nodes[id].left = left;
			nodes[id].right = right;
		}
		return id;
	}
	void visit( unsigned id, const Bounds& span, V3 a, V3 b, Hit& best ) const {
		const auto& node = nodes[id];
		if ( best.piercing || span.squared( node.bounds ) > best.squared )
			return;
		if ( node.left ) {
			unsigned l = node.left, r = node.right;
			if ( span.squared( nodes[r].bounds ) < span.squared( nodes[l].bounds ) )
				std::swap( l, r );
			visit( l, span, a, b, best );
			visit( r, span, a, b, best );
		} else
			for ( unsigned k = node.begin; k < node.end && !best.piercing; ++k )
				faces[k].nearest( a, b, int( k ), best );
	}

public:
	std::vector<Face> faces;
	void finish() {
		require( !faces.empty(), "Missing posed surface" );
		nodes.clear();
		nodes.reserve( faces.size() / 2 + 1 );
		build( 0, unsigned( faces.size() ) );
	}
	const Bounds& bounds() const { return nodes.front().bounds; }
	Hit nearest( V3 a, V3 b, float distanceCm ) const {
		Bounds span{ simd_min( a, b ), simd_max( a, b ) };
		Hit best{ distanceCm * distanceCm };
		visit( 0, span, a, b, best );
		return best;
	}
};

// Small independent positive and negative controls. A parallel edge,
// a transverse shaft, a point at rest and a true gap must remain distinct.
inline void geometryControls() {
	Surface s;
	s.faces.push_back( { V3{ 0, 0, 0 }, V3{ 2, 0, 0 }, V3{ 0, 2, 0 }, 1, false } );
	for ( int k = 1; k <= 17; ++k ) {
		V3 p{ 0, 0, float( k + 1 ) };
		s.faces.push_back( { p, p + V3{ 2, 0, 0 }, p + V3{ 0, 2, 0 }, 1, true } );
	}
	s.finish();
	auto a = s.nearest( V3{ .4f, .4f, .25f }, V3{ .4f, .4f, -.75f }, 1.f );
	auto b = s.nearest( V3{ .4f, .4f, .25f }, V3{ .4f, .4f, .25f }, 1.f );
	auto c = s.nearest( V3{ -1, .5f, .5f }, V3{ 3, .5f, .5f }, 1.f );
	auto d = s.nearest( V3{ -1, .5f, .5f }, V3{ 3, .5f, .5f }, .49f );
	require( a.piercing && std::abs( a.t - .25f ) < .00001f && !b.piercing &&
				 std::abs( b.squared - .0625f ) < .00001f && !c.piercing &&
				 std::abs( c.squared - .25f ) < .00001f && d.face < 0,
			 "Bad independent digit distance" );
}
} // namespace orra::touchTest
