#pragma once
#include "Visibility.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra {
// A street parcel spans several floors. Retain contiguous ranges of its
// original index buffer so coincident surfaces keep their submission order.
// Only valid for static, translated geometry. Each light supplies its own
// clip volume, independently of what survives the camera pass.
class StreetRanges {
public:
	static constexpr unsigned maxDraws = 4;

	void build( const Mesh& mesh ) {
		count = 0;
		blocks.clear();
		if ( mesh.indices.size() % 3 || mesh.indices.size() > std::numeric_limits<uint32_t>::max() )
			throw std::invalid_argument( "Invalid street triangle list" );
		blocks.reserve( ( mesh.indices.size() + stride - 1 ) / stride );
		for ( size_t first = 0; first < mesh.indices.size(); first += stride ) {
			const size_t end = std::min( first + stride, mesh.indices.size() );
			V3 low = mesh.vertices.at( mesh.indices[first] ).p.xyz;
			V3 high = low;
			for ( size_t i = first; i < end; ++i ) {
				const V3 point = mesh.vertices.at( mesh.indices[i] ).p.xyz;
				if ( !std::isfinite( simd_reduce_add( point ) ) )
					throw std::invalid_argument( "Non-finite street position" );
				low = simd_min( low, point );
				high = simd_max( high, point );
			}
			// Same centimetre of rounding tolerance as City::build.
			blocks.push_back( { low - 1.f, high + 1.f } );
		}
		count = uint32_t( mesh.indices.size() );
	}

	// Keep the largest interior gaps. Bridging short gaps costs a little
	// vertex work but caps command count even for interleaved geometry.
	template <class Draw>
	void submit( const Visibility& volume, V3 translation, bool all, uint32_t indices, Draw&& draw ) const {
		if ( indices != count )
			throw std::logic_error( "Unbound street visibility ranges" );
		if ( all ) {
			if ( count )
				draw( 0u, count );
			return;
		}
		struct Gap {
			uint32_t first, length;
		};
		std::array<Gap, maxDraws - 1> gaps{};
		uint32_t begin = count, end = 0;
		for ( size_t i = 0; i < blocks.size(); ++i ) {
			const auto& b = blocks[i];
			if ( !volume.intersects( b.low + translation, b.high + translation ) )
				continue;
			const uint32_t start = uint32_t( i * stride );
			if ( !end )
				begin = start;
			else if ( start - end >= 4 * stride ) {
				Gap candidate{ end, start - end };
				for ( auto& gap : gaps )
					if ( candidate.length > gap.length )
						std::swap( gap, candidate );
			}
			end = uint32_t( std::min( ( i + 1 ) * stride, size_t( count ) ) );
		}
		if ( !end )
			return;
		std::sort( gaps.begin(), gaps.end(), []( Gap a, Gap b ) { return a.first < b.first; } );
		for ( const auto gap : gaps ) {
			if ( !gap.length )
				continue;
			draw( begin, gap.first - begin );
			begin = gap.first + gap.length;
		}
		draw( begin, end - begin );
	}

private:
	static constexpr size_t stride = 128 * 3;
	struct Bounds {
		V3 low, high;
	};
	std::vector<Bounds> blocks;
	uint32_t count = 0;
};
} // namespace orra
