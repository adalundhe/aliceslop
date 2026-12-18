#pragma once
#include "Game/Combat/SurfaceIndex.hpp"
#include "Game/Combat/CombatAttachment.hpp"
#include <algorithm>
#include <map>
#include <memory>
#include <numeric>

namespace orra::impact {
// ORR2 shares a chart and material between the active span and separate
// pieces of trim. Retain only the connected surface reaching both authored
// endpoints. Position equality across a hard normal seam is sufficient
// here because this chart follows a single rigid transform.
struct DirectedSpan {
	struct Face {
		uint32_t v[3], first, original;
		uint8_t site = anatomy::Carried;
	};
	combat::SurfaceIndex index;
	std::vector<Face> faces;
	std::vector<V3> points;
	// Original index-buffer corner, independent of BVH ordering or vertex splitting.
	std::vector<uint32_t> corners;
	bool contains( uint32_t corner ) const {
		return std::binary_search( corners.begin(), corners.end(), corner );
	}
	size_t size() const { return points.size(); }
	V3 bind( uint32_t i ) const { return points.at( i ); }
	uint8_t site( uint32_t ) const { return anatomy::Carried; }

	static std::shared_ptr<const DirectedSpan> fit( const auto& skin ) {
		const auto& range = skin.index.regions[anatomy::Carried];
		if ( !range.count )
			throw std::logic_error( "Missing carried geometry" );
		const auto& root = skin.index.nodes.at( range.top );
		using Point = std::array<float, 3>;
		std::map<std::array<Point, 2>, uint32_t> edges;
		std::vector<uint32_t> parent( root.count );
		std::iota( parent.begin(), parent.end(), 0u );
		const auto group = [&]( uint32_t i ) {
			while ( i != parent[i] ) {
				parent[i] = parent[parent[i]];
				i = parent[i];
			}
			return i;
		};
		// A single shared point is not a connecting edge. No distance
		// tolerance can connect nearly coincident decorations.
		std::vector<uint8_t> ends( root.count );
		for ( uint32_t i = 0; i < root.count; ++i ) {
			const auto& f = skin.faces.at( root.first + i );
			if ( f.site != anatomy::Carried )
				throw std::logic_error( "Mixed carried geometry" );
			Point p[3];
			for ( int j = 0; j < 3; ++j ) {
				const V3 v = skin.bind( f.v[j] );
				p[j] = { v.x, v.y, v.z };
				if ( simd_distance( v, combat::startCm ) <= combat::tipRadiusCm )
					ends[i] |= 1;
				if ( simd_distance( v, combat::endCm ) <= combat::tipRadiusCm )
					ends[i] |= 2;
			}
			for ( int j = 0; j < 3; ++j ) {
				const auto [a, b] = std::minmax( p[j], p[( j + 1 ) % 3] );
				if ( a == b )
					continue;
				const auto [it, fresh] = edges.try_emplace( std::array<Point, 2>{ a, b }, i );
				if ( !fresh )
					parent[group( i )] = group( it->second );
			}
		}
		for ( uint32_t i = 0; i < root.count; ++i )
			ends[group( i )] |= ends[i];
		uint32_t active = UINT32_MAX;
		for ( uint32_t i = 0; i < root.count; ++i ) {
			if ( group( i ) != i || ends[i] != 3 )
				continue;
			if ( active != UINT32_MAX )
				throw std::logic_error( "Ambiguous directed attachment" );
			active = i;
		}
		if ( active == UINT32_MAX )
			throw std::logic_error( "Disconnected directed attachment" );
		auto span = std::make_shared<DirectedSpan>();
		std::map<Point, uint32_t> ids;
		for ( uint32_t i = 0; i < root.count; ++i ) {
			if ( group( i ) != active )
				continue;
			const auto& f = skin.faces[root.first + i];
			Face face{ {}, f.first, root.first + i };
			for ( int j = 0; j < 3; ++j ) {
				const V3 p = skin.bind( f.v[j] );
				const auto [it, fresh] = ids.try_emplace( Point{ p.x, p.y, p.z }, uint32_t( span->size() ) );
				if ( fresh )
					span->points.push_back( p );
				face.v[j] = it->second;
			}
			span->faces.push_back( face );
			span->corners.push_back( f.first );
		}
		std::sort( span->corners.begin(), span->corners.end() );
		span->index.fit( span->faces, *span );
		return span;
	}
};

} // namespace orra::impact
