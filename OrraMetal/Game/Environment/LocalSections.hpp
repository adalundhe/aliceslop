#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <vector>
namespace orra::environment {
// Local surveys can encode sub-millimetre edges. Adding a city-scale
// float before subtracting the page origin destroys that information.
// Keep the legacy world charts and rebase each contiguous run once.
class LocalSections {
	struct Span {
		size_t first, end;
	};
	std::vector<Span> ranges{};

public:
	void claim( size_t first, size_t end ) {
		if ( first >= end || ( !ranges.empty() && first < ranges.back().end ) )
			throw std::logic_error( "Invalid or overlapping local section" );
		if ( !ranges.empty() && first == ranges.back().end )
			ranges.back().end = end;
		else
			ranges.push_back( { first, end } );
	}
	template <class MeshType> void face( MeshType& mesh, size_t first, V3 a, V3 b, V3 c, V3 d ) {
		if ( first + 4 != mesh.vertices.size() )
			throw std::logic_error( "Surveyed quad was lost" );
		claim( first, first + 4 );
		size_t k = first;
		for ( const auto& point : { a, b, c, d } )
			mesh.vertices[k++].p.xyz = point;
	}
	template <class MeshType> void rebase( MeshType& mesh, V3 lotLow, V3 anchor, V3& low, V3& high ) const {
		size_t i = 0;
		auto flush = [&]( size_t end, V3 shift ) {
			if ( end > mesh.vertices.size() )
				throw std::logic_error( "Missing local vertices" );
			for ( ; i < end; ++i ) {
				auto& q = mesh.vertices[i].p;
				q.xyz += shift;
				low = simd_min( low, q.xyz );
				high = simd_max( high, q.xyz );
			}
		};
		if ( mesh.vertices.empty() ) {
			low = high = V3{};
			return;
		}
		low = high = mesh.vertices[0].p.xyz +
					 ( ( !ranges.empty() && ranges[0].first == 0 ) ? lotLow - anchor : -anchor );
		for ( const auto& r : ranges ) {
			flush( r.first, -anchor );
			flush( r.end, lotLow - anchor );
		}
		flush( mesh.vertices.size(), -anchor );
	}
};
} // namespace orra::environment
