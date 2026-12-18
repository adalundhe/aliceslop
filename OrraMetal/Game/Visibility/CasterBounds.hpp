#pragma once
#include "Game/Enemies/Cast.hpp"
#include "Game/Runtime/Visibility.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra {
// Query an immutable index buffer by draw range. The first and last page
// can include another model, which can only broaden the submitted bounds.
// No per-frame allocation, vertex access, pose estimation or history.
class CasterBounds {
public:
	void build( const Mesh& mesh ) {
		count = 0;
		tree.clear();
		const auto n = mesh.indices.size();
		if ( n % 3 || n > std::numeric_limits<uint32_t>::max() )
			throw std::invalid_argument( "Invalid caster triangle list" );
		const size_t pages = ( n + stride - 1 ) / stride;
		tree.resize( 2 * pages );
		for ( size_t i = 0; i < pages; ++i ) {
			const size_t first = i * stride, end = std::min( first + stride, n );
			Bounds& b = tree[pages + i];
			for ( size_t j = first; j < end; ++j ) {
				const V3 p = mesh.vertices.at( mesh.indices[j] ).p.xyz;
				if ( !std::isfinite( simd_reduce_add( p ) ) )
					throw std::invalid_argument( "Non-finite caster position" );
				b.low = simd_min( b.low, p );
				b.high = simd_max( b.high, p );
			}
		}
		for ( size_t i = pages; i > 1; ) {
			--i;
			tree[i] = tree[2 * i];
			tree[i].include( tree[2 * i + 1] );
		}
		count = uint32_t( n );
	}

	// Only rigid draws have known extents. Keep articulated actors, echoes
	// and unknown ranges even when their resting box misses this light.
	// The caller supplies the exact matrices of this pass, in local cm.
	bool keep( const Actor& actor, float departure, M4 model, M4 projection, uint32_t indices,
			   bool all ) const {
		if ( all || actor.action != -1 || departure != 0.f || indices != count || tree.empty() ||
			 !actor.count || actor.start % 3 || actor.count % 3 || actor.start > count ||
			 actor.count > count - actor.start )
			return true;
		const size_t pages = tree.size() / 2;
		size_t first = pages + actor.start / stride;
		size_t end = pages + ( actor.start + actor.count - 1 ) / stride + 1;
		Bounds box;
		while ( first < end ) {
			if ( first & 1 )
				box.include( tree[first++] );
			if ( end & 1 )
				box.include( tree[--end] );
			first /= 2;
			end /= 2;
		}
		// Pull the clip planes into the mesh's own axes. Include a centimetre
		// for rounding between combined and separate model/projection products.
		const M4 clip = simd_mul( projection, model );
		for ( const V4 column : clip.columns )
			if ( !std::isfinite( simd_reduce_add( column ) ) )
				return true;
		return Visibility( clip ).intersects( box.low - 1.f, box.high + 1.f );
	}

private:
	static constexpr size_t stride = 4096 * 3; // indices per page
	struct Bounds {
		static constexpr float limit = std::numeric_limits<float>::max();
		V3 low{ limit, limit, limit }, high{ -limit, -limit, -limit };
		void include( const Bounds& other ) {
			low = simd_min( low, other.low );
			high = simd_max( high, other.high );
		}
	};
	std::vector<Bounds> tree;
	uint32_t count = 0;
};
} // namespace orra
