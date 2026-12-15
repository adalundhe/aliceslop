#pragma once
#include "Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <stdexcept>

namespace orra::rays {

// Bound malformed imports before allocating the auxiliary structure. The
// city's window has at most 4 by 4 parcels at the two closest LODs.
inline constexpr size_t maxParcels = 16;
inline constexpr uint32_t maxTriangles = 1u << 20;

struct Geometry {
	std::span<const Vertex> vertices;
	std::span<const uint32_t> indices;

	uint32_t triangles() const { return uint32_t( indices.size() / 3 ); }
	V3 point( uint32_t i ) const { return vertices[indices[i]].p.xyz; }

	void validate() const {
		if ( indices.empty() || indices.size() % 3 || vertices.empty() )
			throw std::invalid_argument( "Street rays need indexed triangle geometry" );
		if ( indices.size() > 3 * maxTriangles || vertices.size() > 3 * maxTriangles )
			throw std::length_error( "Street ray parcel exceeds geometry budget" );
		for ( const auto& v : vertices ) {
			float size = simd_length_squared( v.p ) + simd_length_squared( v.n ) + simd_length_squared( v.c ) +
						 simd_length_squared( v.uv );
			if ( !std::isfinite( size ) || v.p.w < 0.f || v.p.w > 65535.f )
				throw std::invalid_argument( "Invalid street ray vertex" );
		}
		for ( const uint32_t i : indices )
			if ( i >= vertices.size() )
				throw std::out_of_range( "Street ray index outside the vertex buffer" );
	}
};

// A single preorder without parent links, child pointers or private stacks.
// The low nibble encodes the leaf count. Zero denotes an interior node.
// The high bits index the permutation, never the renderer's index buffer.
struct Node {
	float low[3];
	uint32_t end;
	float high[3];
	uint32_t leaf;
};
static_assert( sizeof( Node ) == 32 && offsetof( Node, end ) == 12 && offsetof( Node, leaf ) == 28 );

// Built only on a missing immutable geometry page. The bins select an
// object split. Every triangle survives once in the permutation, and the
// leaf tests still read the original vertices and original primitive ID.
class StreetTree {
public:
	std::vector<Node> nodes;
	std::vector<uint32_t> primitives;
	void build( Geometry mesh ) {
		mesh.validate();
		const uint32_t n = mesh.triangles();
		nodes.clear();
		nodes.reserve( n );
		primitives.clear();
		primitives.reserve( n );
		order.clear();
		order.reserve( n );
		for ( uint32_t i = 0; i < n; ++i ) {
			const V3 a = mesh.point( 3 * i ), b = mesh.point( 3 * i + 1 ), c = mesh.point( 3 * i + 2 );
			const V3 lo = simd_min( a, simd_min( b, c ) ), hi = simd_max( a, simd_max( b, c ) );
			// Two halves of a planar quad often have identical boxes.
			// Group only exact box matches. Never widen a bound to pair.
			if ( !order.empty() ) {
				auto& last = order.back();
				if ( last.count() == 1 && simd_equal( last.low.xyz, lo ) && simd_equal( last.high.xyz, hi ) ) {
					last.high.w = 2.f;
					continue;
				}
			}
			order.push_back( { simd_make_float4( lo, float( i ) ), simd_make_float4( hi, 1.f ) } );
		}
		split( 0, uint32_t( order.size() ), 0 );
	}

private:
	static constexpr unsigned bins = 12;
	static constexpr unsigned leafLimit = 4;
	static_assert( maxTriangles < 1u << 24 );
	// Use the two otherwise padded lanes for the first primitive and its
	// count. All possible indices are exact binary32 integers.
	struct Item {
		V4 low, high;
		V3 midpoint2() const { return low.xyz + high.xyz; }
		uint32_t first() const { return uint32_t( low.w ); }
		unsigned count() const { return unsigned( high.w ); }
	};
	struct Bounds {
		V3 lo = { INFINITY, INFINITY, INFINITY };
		V3 hi = { -INFINITY, -INFINITY, -INFINITY };
		void add( V3 low, V3 high ) {
			lo = simd_min( lo, low );
			hi = simd_max( hi, high );
		}
		float area() const {
			V3 s = simd_max( hi - lo, V3{} );
			return simd_dot( s, s.yzx );
		}
	};
	std::vector<Item> order;
	struct Best {
		float cost = INFINITY;
		uint32_t axis = 3, bin = 0;
	};
	template <unsigned d> void evaluate( uint32_t lo, uint32_t hi, V3 lower, V3 scale, Best& best ) const {
		if ( scale[d] == 0.f )
			return;
		Bounds box[bins];
		uint32_t weights[bins] = {};
		for ( uint32_t i = lo; i < hi; ++i ) {
			const Item& item = order[i];
			const float x = ( item.midpoint2()[d] - lower[d] ) * scale[d];
			const uint32_t key = std::min( uint32_t( x ), bins - 1 );
			box[key].add( item.low.xyz, item.high.xyz );
			weights[key] += item.count();
		}
		float suffix[bins];
		Bounds second;
		unsigned right = 0;
		for ( unsigned i = bins - 1; i > 0; --i ) {
			second.add( box[i].lo, box[i].hi );
			right += weights[i];
			suffix[i] = right ? right * second.area() : INFINITY;
		}
		Bounds first;
		unsigned left = 0;
		for ( unsigned i = 0; i + 1 < bins; ++i ) {
			first.add( box[i].lo, box[i].hi );
			left += weights[i];
			if ( !left )
				continue;
			const float price = left * first.area() + suffix[i + 1];
			if ( price < best.cost )
				best = { price, d, i + 1 };
		}
	}
	uint32_t partition( uint32_t lo, uint32_t hi, Bounds centres, unsigned depth ) {
		const uint32_t half = lo + ( hi - lo ) / 2;
		if ( depth >= 32 )
			return half;
		V3 extent = centres.hi - centres.lo;
		V3 scale = float( bins ) / simd_max( extent, V3{ .001f, .001f, .001f } );
		for ( unsigned i = 0; i < 3; ++i )
			if ( extent[i] < .001f )
				scale[i] = 0.f;
		Best best;
		evaluate<0>( lo, hi, centres.lo, scale, best );
		evaluate<1>( lo, hi, centres.lo, scale, best );
		evaluate<2>( lo, hi, centres.lo, scale, best );
		if ( best.axis == 3 )
			return half;
		auto pivot = std::partition( order.begin() + lo, order.begin() + hi, [&]( const Item& it ) {
			return uint32_t( ( it.midpoint2()[best.axis] - centres.lo[best.axis] ) * scale[best.axis] ) <
				   best.bin;
		} );
		const uint32_t mid = uint32_t( pivot - order.begin() );
		// Bound depth even with identical centroids or a pathological
		// partition. These triangles still receive exact hit tests.
		return mid == lo || mid == hi ? half : mid;
	}
	void split( uint32_t lo, uint32_t hi, unsigned depth ) {
		const auto index = uint32_t( nodes.size() );
		nodes.emplace_back();
		Bounds box, centres;
		unsigned weight = 0;
		for ( uint32_t i = lo; i < hi; i++ ) {
			const auto& item = order[i];
			box.add( item.low.xyz, item.high.xyz );
			V3 p = item.midpoint2();
			centres.add( p, p );
			weight += item.count();
		}
		uint32_t leaf = 0;
		if ( weight <= leafLimit ) {
			leaf = ( uint32_t( primitives.size() ) << 4 ) | weight;
			for ( uint32_t i = lo; i < hi; i++ ) {
				const auto& item = order[i];
				for ( unsigned k = 0; k < item.count(); k++ )
					primitives.push_back( item.first() + k );
			}
		} else {
			uint32_t mid = partition( lo, hi, centres, depth );
			split( lo, mid, depth + 1 );
			split( mid, hi, depth + 1 );
		}
		const V3 a = box.lo - .01f, b = box.hi + .01f;
		nodes[index] = { { a.x, a.y, a.z }, uint32_t( nodes.size() ), { b.x, b.y, b.z }, leaf };
	}
};

} // namespace orra::rays
