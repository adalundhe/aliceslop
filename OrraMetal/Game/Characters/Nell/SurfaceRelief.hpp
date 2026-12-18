#pragma once
#include "Engine/Core/Scene.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <unordered_map>

namespace orra::relief {
// A stationary sculpt in the material's rest chart. Weld position only.
// Split UVs, painted normals and the animation tracks stay independent.
struct Point {
	float x, y, z;
	bool operator==( const Point& ) const = default;
};
struct Hash {
	size_t operator()( Point p ) const {
		const auto h = std::hash<float>{};
		return ( h( p.x ) * 1000003u + h( p.y ) ) * 1000003u + h( p.z );
	}
};
struct Site {
	V3 shift{}, sum{}, before{}, after{};
	unsigned root = 0, samples = 0;
};
struct Result {
	unsigned vertices = 0, joined = 0;
	float peakCm = 0;
};

template <class Sculpt, class Bind>
Result bind( Mesh& mesh, size_t firstSite, size_t firstCorner, float thinCm, Sculpt offsetCm, Bind record ) {
	if ( firstSite > mesh.vertices.size() || firstCorner > mesh.indices.size() ||
		 ( mesh.indices.size() - firstCorner ) % 3 || !( thinCm > 0.f ) )
		throw std::invalid_argument( "Invalid relief section" );
	Result result;
	std::vector<unsigned> station( mesh.vertices.size() - firstSite );
	std::unordered_map<Point, unsigned, Hash> at;
	std::vector<Site> sites( 1 ); // zero joins are pinned to untouched surfaces
	for ( size_t i = 0; i < station.size(); ++i ) {
		const auto& v = mesh.vertices[firstSite + i];
		const V3 d = offsetCm( v );
		if ( simd_equal( d, V3{} ) )
			continue;
		if ( !std::isfinite( simd_length_squared( d ) ) )
			throw std::invalid_argument( "Nonfinite relief" );
		const Point point{ v.p.x, v.p.y, v.p.z };
		auto [it, inserted] = at.try_emplace( point, unsigned( sites.size() ) );
		unsigned s = it->second;
		if ( inserted ) {
			sites.emplace_back();
			sites[s].root = s;
			sites[s].shift = d;
		} else if ( !simd_equal( d, sites[s].shift ) )
			throw std::invalid_argument( "Split relief position" );
		station[i] = s;
	}
	if ( sites.size() == 1 )
		return result;
	auto root = [&]( unsigned i ) {
		while ( sites[i].root != i )
			i = sites[i].root;
		return i;
	};
	// For a face thinner than the chart's resolved feature size, changing
	// just one corner can reverse a near-collinear return in an active pose.
	// Translate that whole patch together, including all welded copies.
	// Always reduce in original mesh order, independent of hash layout.
	for ( int pass = 0; pass < 2; ++pass ) {
		for ( size_t i = firstCorner; i < mesh.indices.size(); i += 3 ) {
			const auto* index = mesh.indices.data() + i;
			unsigned s[3];
			V3 p[3];
			for ( int j = 0; j < 3; ++j ) {
				if ( index[j] < firstSite || index[j] >= mesh.vertices.size() )
					throw std::invalid_argument( "Relief section crosses a bind" );
				s[j] = station[index[j] - firstSite];
				p[j] = mesh.vertices[index[j]].p.xyz;
			}
			if ( !( s[0] | s[1] | s[2] ) )
				continue;
			const V3 a = p[1] - p[0], b = p[2] - p[0], n = simd_cross( a, b );
			if ( !pass ) {
				const float span = std::max(
					{ simd_length_squared( a ), simd_length_squared( b ), simd_length_squared( a - b ) } );
				if ( simd_length_squared( n ) < thinCm * thinCm * span ) {
					const auto anchor = std::min( { root( s[0] ), root( s[1] ), root( s[2] ) } );
					for ( auto k : s )
						sites[root( k )].root = anchor;
					++result.joined;
				}
				continue;
			}
			for ( int j = 0; j < 3; ++j )
				p[j] += sites[s[j]].shift;
			const V3 changed = simd_cross( p[1] - p[0], p[2] - p[0] );
			if ( simd_dot( n, changed ) <= 0.f && simd_length_squared( n ) > 0.f )
				throw std::invalid_argument( "Inverted rest relief" );
			for ( auto k : s ) {
				sites[k].before += n;
				sites[k].after += changed;
			}
		}
		if ( pass )
			break;
		for ( size_t i = 1; i < sites.size(); ++i ) {
			auto& group = sites[root( unsigned( i ) )];
			group.sum += sites[i].shift;
			++group.samples;
		}
		for ( size_t i = 1; i < sites.size(); ++i ) {
			const unsigned j = root( unsigned( i ) );
			sites[i].shift = j ? sites[j].sum / float( sites[j].samples ) : V3{};
		}
	}
	for ( size_t i = 0; i < station.size(); ++i ) {
		if ( !station[i] )
			continue;
		const auto& s = sites[station[i]];
		if ( simd_equal( s.shift, V3{} ) )
			continue;
		if ( !( simd_dot( s.before, s.after ) > 0.f ) )
			throw std::invalid_argument( "Missing or reversed relief fan" );
		auto& v = mesh.vertices[firstSite + i];
		const auto q = simd_quaternion( simd_normalize( s.before ), simd_normalize( s.after ) );
		v.n.xyz = simd_act( q, v.n.xyz );
		record( firstSite + i, root( station[i] ), s.shift );
		v.p.xyz += s.shift;
		++result.vertices;
		result.peakCm = std::max( result.peakCm, simd_length( s.shift ) );
	}
	return result;
}
} // namespace orra::relief
