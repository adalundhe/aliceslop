#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/NellParts.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <vector>
namespace orra::combat {
// Immutable face adjacency in bind space. The hierarchy partitions face
// IDs only. All rejection bounds are recomputed from actual posed ends.
struct SurfaceIndex {
	struct Range {
		uint32_t first = 0, count = 0, top = 0;
		std::vector<uint32_t> tops;
	};
	struct Node {
		uint32_t first, count, after, group = UINT32_MAX;
		bool leaf() const { return count <= 8; }
	};
	// Maximal disjoint subtrees. Retain their independent ordinal in
	// each chart and their dense, deduplicated vertex keys for sparse poses.
	static constexpr uint32_t capacity = 768;
	struct Cluster {
		uint32_t top, ordinal, first, count;
		uint8_t site;
	};
	std::vector<Cluster> clusters;
	std::vector<uint32_t> branches;
	std::vector<uint32_t> keys;
	std::array<Range, anatomy::Count> regions{};
	std::vector<Node> nodes;
	std::vector<uint32_t> vertices;

	void fit( auto& faces, const auto& skin ) {
		if ( faces.size() >= UINT32_MAX / 3 || skin.size() >= UINT32_MAX )
			throw std::length_error( "Contact geometry too large" );
		for ( auto& range : regions )
			range = {};
		nodes.clear();
		clusters.clear();
		branches.clear();
		keys.clear();
		vertices.clear();
		for ( unsigned k = 0; k < skin.size(); ++k )
			++regions.at( skin.site( k ) ).count;
		uint32_t at = 0;
		for ( auto& range : regions ) {
			range.first = at;
			at += range.count;
			range.count = 0;
		}
		vertices.resize( at );
		for ( unsigned k = 0; k < skin.size(); ++k ) {
			auto& range = regions[skin.site( k )];
			vertices[range.first + range.count++] = k;
		}
		struct Key {
			V3 centre;
			uint32_t id;
		};
		std::vector<Key> order;
		order.reserve( faces.size() );
		for ( uint32_t i = 0; i < faces.size(); ++i ) {
			const auto& f = faces[i];
			order.push_back(
				{ ( skin.bind( f.v[0] ) + skin.bind( f.v[1] ) + skin.bind( f.v[2] ) ) * ( 1.f / 3.f ), i } );
		}
		std::sort( order.begin(), order.end(),
				   [&]( const Key& a, const Key& b ) { return faces[a.id].site < faces[b.id].site; } );
		nodes.reserve( faces.size() / 3 );
		auto build = [&]( auto&& self, uint32_t first, uint32_t count ) -> void {
			auto here = nodes.size();
			nodes.push_back( { first, count, 0 } );
			if ( !nodes[here].leaf() ) {
				auto it = order.begin() + first;
				V3 low = it->centre, high = low;
				for ( auto k = it + 1; k < it + count; ++k ) {
					low = simd_min( low, k->centre );
					high = simd_max( high, k->centre );
				}
				const V3 span = high - low;
				int axis = span.y > span.x;
				if ( span.z > span[axis] )
					axis = 2;
				const auto half = count / 2;
				std::nth_element( it, it + half, it + count, [axis]( const Key& a, const Key& b ) {
					if ( a.centre[axis] != b.centre[axis] )
						return a.centre[axis] < b.centre[axis];
					return a.id < b.id;
				} );
				self( self, first, half );
				self( self, first + half, count - half );
			}
			nodes[here].after = uint32_t( nodes.size() );
		};
		for ( uint32_t start = 0; start < order.size(); ) {
			unsigned site = faces[order[start].id].site;
			auto& r = regions.at( site );
			if ( !r.count )
				throw std::logic_error( "Empty receiver chart" );
			r.top = uint32_t( nodes.size() );
			auto end = start + 1;
			while ( end < order.size() && faces[order[end].id].site == site )
				++end;
			build( build, start, end - start );
			start = end;
		}
		auto saved = faces;
		for ( size_t k = 0; k < order.size(); ++k )
			faces[k] = saved[order[k].id];
		std::vector<uint32_t> seen( skin.size(), UINT32_MAX );
		for ( uint32_t site = 0; site < regions.size(); ++site ) {
			auto& r = regions[site];
			if ( !r.count )
				continue;
			if ( nodes.empty() || nodes.at( r.top ).first >= faces.size() ||
				 faces[nodes[r.top].first].site != site )
				throw std::logic_error( "Contact vertices without triangles" );

			for ( uint32_t j = r.top; j < nodes[r.top].after; ) {
				const auto& node = nodes[j];
				if ( node.count > capacity ) {
					branches.push_back( j );
					++j;
					continue;
				}
				Cluster group{ j, uint32_t( r.tops.size() ), uint32_t( keys.size() ), 0, uint8_t( site ) };
				for ( uint32_t i = node.first; i < node.first + node.count; ++i )
					for ( uint32_t key : faces[i].v ) {
						if ( seen.at( key ) == j )
							continue;
						seen[key] = j;
						keys.push_back( key );
					}
				group.count = uint32_t( keys.size() ) - group.first;
				nodes[j].group = uint32_t( clusters.size() );
				clusters.push_back( group );
				r.tops.push_back( j );
				j = node.after;
			}
		}
	}
};
} // namespace orra::combat
