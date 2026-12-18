// Build with City.o and the same resources as YewTest. This inspects the
// streamed geometry and never calls the margin or ground generator.
#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>

using namespace orra;

namespace {
using Point = std::array<float, 3>;
struct Run {
	std::map<float, std::array<float, 3>> segments;
	bool distance( V3 p, float& dy ) const {
		auto it = segments.upper_bound( p.x );
		if ( it == segments.begin() )
			return false;
		--it;
		auto [y0, x1, y1] = it->second;
		const float x0 = it->first;
		if ( x1 <= x0 || p.x > x1 )
			return false;
		dy = p.y - ( y0 + ( y1 - y0 ) * ( p.x - x0 ) / ( x1 - x0 ) );
		return true;
	}
};
struct Margins {
	Run seams[2];
	std::vector<Vertex> roots;
	std::set<Point> stems, tips;
	unsigned blade = 0, spike = 0, fall = 0, shingle = 0;
	void read( const Mesh& mesh, V3 offset ) {
		auto dark = []( const Vertex& v ) {
			const V3 seam = V3{ .079f, .054f, .033f } * .54f;
			return v.p.w == 40 && v.n.w == .89f && v.p.z == 0 && simd_distance( v.c.xyz, seam ) < .00001f;
		};
		auto added = []( const Vertex& v ) {
			const float r = v.n.w;
			return v.p.w == 40 && ( r == .68f || r == .72f || r == .74f || r == .82f );
		};
		std::set<std::pair<uint32_t, uint32_t>> edges;
		std::set<uint32_t> seen;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto* t = mesh.indices.data() + i;
			const auto& a = mesh.vertices.at( t[0] );
			// Recover the actual shared edge between the two adjacent strips.
			// The outer row is darker than the rolled gravel and the turf.
			if ( dark( a ) || dark( mesh.vertices.at( t[1] ) ) ) {
				for ( unsigned j = 0; j < 3; ++j ) {
					const auto& l = mesh.vertices.at( t[j] );
					const auto& r = mesh.vertices.at( t[( j + 1 ) % 3] );
					if ( !dark( l ) || !dark( r ) )
						continue;
					assert( l.uv.w == -1 && r.uv.w == -1 );
					const V3 p = l.p.xyz + offset, q = r.p.xyz + offset;
					if ( p.x < q.x )
						assert( seams[p.y > 2570].segments.emplace( p.x, std::array{ p.y, q.x, q.y } ).second );
				}
			}
			if ( !added( a ) )
				continue;
			const auto& b = mesh.vertices.at( t[1] );
			const auto& c = mesh.vertices.at( t[2] );
			const V3 normal = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
			assert( simd_length_squared( normal ) > 1.e-8f );
			assert( a.p.z > 0 || b.p.z > 0 || c.p.z > 0 );
			const float r = a.n.w;
			blade += r == .68f;
			spike += r == .72f;
			fall += r == .74f;
			shingle += r == .82f;
			for ( unsigned j = 0; j < 3; ++j ) {
				auto v = mesh.vertices.at( t[j] );
				assert( added( v ) && v.n.w == r && v.uv.w == 0 && v.c.w == 0 );
				if ( r != .74f )
					assert( edges.emplace( t[j], t[( j + 1 ) % 3] ).second );
				else
					assert( normal.z > 0 );
				if ( !seen.insert( t[j] ).second )
					continue;
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.uv + v.c ) ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
				const V3 p = v.p.xyz + offset;
				const float d = std::abs( p.y - 2570 );
				assert( d > 144 && d < 260 && p.z >= 0 && p.z < 40 );
				assert( std::abs( std::remainder( p.x - 1120.f, 387.f ) ) < 97 );
				assert( std::abs( p.x - ( p.y < 2570 ? 1028 : 3972 ) ) > 32 );
				if ( r == .72f && v.n.z > .8f && p.z >= 19 )
					tips.insert( { p.x, p.y, p.z } );
				if ( ( r == .68f || r == .72f ) && p.z == 0 ) {
					v.p.xyz = p;
					roots.push_back( v );
					stems.insert( { p.x, p.y, 0 } );
				}
			}
		}
		for ( auto [a, b] : edges )
			assert( edges.contains( { b, a } ) );
	}
	bool rooted( bool close ) const {
		if ( roots.size() != ( close ? 240u : 64u ) || tips.size() != 16 )
			return false;
		for ( const auto& seam : seams )
			if ( seam.segments.size() != 48 )
				return false;
		unsigned raised = 0, sprigs = 0;
		for ( const auto& v : roots ) {
			const bool north = v.p.y > 2570;
			float d = 0;
			if ( v.p.z != 0 || !seams[north].distance( v.p.xyz, d ) )
				return false;
			if ( v.n.w == .72f )
				++sprigs;
			if ( std::abs( d ) < .1f )
				continue;
			if ( v.n.w != .68f || !close || ( north ? d : -d ) < 22.9f || std::abs( d ) > 40.1f )
				return false;
			++raised;
		}
		return raised == ( close ? 64u : 0u ) && sprigs == 16;
	}
};

std::set<Point> garden( int x, int y ) {
	assert( City::landUse( x, y ) == City::Use::Cemetery );
	const V3 base{ City::block * x, City::block * y, 0 };
	std::set<Point> roots, tips;
	City city;
	for ( int lod : { 0, 1, 2 } ) {
		bool seen = false;
		const V3 eye = base + V3{ ( .5f + ( x < 0 ? lod : -lod ) ) * City::block, 2500, 0 };
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( !seen && p.lod == lod );
			seen = true;
			Margins bank;
			bank.read( m, p.origin - base );
			const auto cost = bank.blade + bank.spike + bank.fall + bank.shingle;
			if ( lod == 2 ) {
				assert( !cost && bank.roots.empty() );
				return;
			}
			const bool close = !lod;
			assert( bank.rooted( close ) );
			assert( cost <= ( close ? 2200u : 410u ) );
			assert( bank.blade == ( close ? 1344u : 288u ) && bank.spike == ( close ? 192u : 96u ) );
			assert( bank.fall == ( close ? 256u : 0u ) && bank.shingle == ( close ? 384u : 0u ) );
			if ( close ) {
				roots = bank.stems;
				tips = bank.tips;
			} else {
				assert( bank.tips == tips );
				for ( const auto& root : bank.stems )
					assert( roots.contains( root ) );
			}
			std::printf( "Margins (%d,%d), level %d, %u triangles, %zu roots\n", x, y, lod, cost,
						 bank.roots.size() );
			// A slipped spike fails even though its count and height still match.
			for ( auto& v : bank.roots )
				if ( v.n.w == .72f ) {
					v.p.y += 1.5f;
					assert( !bank.rooted( close ) );
					v.p.y -= 1.5f;
					break;
				}
			bank.seams[0].segments.clear();
			assert( !bank.rooted( close ) );
		} );
		assert( seen );
		if ( lod != 2 ) {
			const V3 a = base + V3{ 735, 2570, 0 }, b = base + V3{ 4250, 2570, 0 };
			assert( simd_equal( city.travel( a, b, 28, 170 ), b ) );
			assert( simd_equal( city.travel( b, a, 28, 131 ), a ) );
		}
	}
	return tips;
}
} // namespace

int main() {
	const auto west = garden( -199, 3 );
	for ( int x = -3; x >= -15; --x )
		for ( int y = 1; y <= 12; ++y )
			if ( City::landUse( x, y ) == City::Use::Cemetery ) {
				assert( garden( x, y ) != west );
				return 0;
			}
	throw std::logic_error( "No second cemetery" );
}
