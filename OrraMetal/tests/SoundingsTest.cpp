// Independently reconstruct the repeating sections from actual submitted
// triangles. No metre of the navigable river may be missing, double
// covered or split open as its opposite bank changes detail.
#include "Game/City/City.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <map>
#include <set>

using namespace orra;
namespace {
struct Survey {
	std::map<int, std::map<int, V3>> lines;
	std::map<std::pair<unsigned, unsigned>, std::pair<int, int>> edges;
	double twiceArea{};
	unsigned faces{};
	void triangle( const Mesh& m, size_t k, V3 shift ) {
		const auto index = [&]( size_t i ) { return m.indices.at( k + i % 3 ); };
		const auto vertex = [&]( size_t i ) -> const Vertex& { return m.vertices.at( index( i ) ); };
		for ( unsigned j = 0; j < 3; ++j ) {
			auto a = index( j ), b = index( j + 1 );
			assert( a != b );
			auto& e = edges[std::minmax( a, b )];
			++e.first;
			e.second += ( a < b ? 1 : -1 );
			const auto& v = vertex( j );
			assert( v.p.w == vertex( 0 ).p.w && v.p.z == vertex( 0 ).p.z && v.uv.w == vertex( 0 ).uv.w );
			assert( simd_equal( v.n.xyz, V3{ 0, 0, 1 } ) );
			assert( simd_all( v.c.xyz > 0.f ) && simd_all( v.c.xyz < 1.f ) );
			V2 p = v.p.xy + shift.xy;
			assert( std::floor( p.x ) == p.x && std::floor( p.y ) == p.y );
			auto [it, added] = lines[int( p.x )].try_emplace( int( p.y ), V3( v.c.xyz ) );
			assert( added || simd_equal( it->second, v.c.xyz ) );
		}
		V3 a = vertex( 0 ).p.xyz;
		auto area = simd_cross( vertex( 1 ).p.xyz - a, vertex( 2 ).p.xyz - a ).z;
		assert( area > 0 );
		twiceArea += area;
		++faces;
	}
	void check( const City::Reach& r, int columns, int rows, float step ) const {
		assert( twiceArea == 2. * ( r.right - r.left ) * 1570. );
		assert( lines.size() == size_t( columns + 1 ) );
		assert( lines.begin()->first == r.left && lines.rbegin()->first == r.right );
		assert( faces == unsigned( 2 * columns * rows ) );
		int exposed = 0;
		for ( const auto& item : edges ) {
			auto [count, winding] = item.second;
			assert( ( count == 1 && std::abs( winding ) == 1 ) || ( count == 2 && winding == 0 ) );
			if ( count == 1 )
				++exposed;
		}
		assert( exposed == 2 * ( columns + rows ) );
		int prior = int( r.left );
		for ( auto& [x, points] : lines ) {
			assert( x - prior <= step );
			prior = x;
			assert( points.size() == size_t( rows + 1 ) );
			assert( points.begin()->first == 1750 && points.rbegin()->first == 3320 );
			int y0 = 1750;
			for ( const auto& [y, tint] : points ) {
				assert( y - y0 <= step );
				y0 = y;
			}
		}
	}
};
struct Section {
	std::map<int, V3> left, right, leftBed, rightBed;
	void link( const Section& peer ) const {
		auto same = []( const auto& a, const auto& b ) {
			assert( a.size() == b.size() );
			for ( auto& [y, rgb] : a )
				assert( simd_equal( b.at( y ), rgb ) );
		};
		same( right, peer.left );
		same( rightBed, peer.leftBed );
	}
};
using Cuts = std::array<Section, 4>;
Cuts sections( int x, int y ) {
	Cuts cuts{};
	const V3 lot{ x * City::block, y * City::block, 0 };
	const auto reach = City::reach( x, y );
	const float length = reach.right - reach.left;
	assert( length > 0 );
	City city;
	for ( int level = 0; level < 4; level++ ) {
		bool found = false;
		city.stream( lot + V3{ 2500, 2500 + level * City::block, 0 }, [&]( const City::Parcel& p,
																		   const Mesh& m ) {
			if ( p.x != x || p.y != y )
				return;
			assert( p.lod == level && !found );
			found = true;
			Survey top, bed;
			for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
				const auto& a = m.vertices.at( m.indices[k] );
				if ( a.p.w == 48 && a.uv.w == 200 ) {
					assert( a.p.z == -57 );
					top.triangle( m, k, p.origin - lot );
				}
				if ( a.p.w == 43 && a.p.z == -257 && a.n.z == 1 &&
					 m.vertices.at( m.indices[k + 1] ).p.z == -257 &&
					 m.vertices.at( m.indices[k + 2] ).p.z == -257 )
					bed.triangle( m, k, p.origin - lot );
			}
			top.check( reach, level < 2 ? int( std::ceil( length / 24.f ) ) : 3, 66, level < 2 ? 24 : 5000 );
			bed.check( reach, level < 2 ? int( std::ceil( length / 240.f ) ) : 1, 10, level < 2 ? 240 : 5000 );
			const auto& bank = bed.lines.begin()->second;
			assert( simd_distance( bank.at( 1750 ), bank.at( 2535 ) ) > .005f );
			cuts[level] = { top.lines.begin()->second, top.lines.rbegin()->second, bank,
							bed.lines.rbegin()->second };
			std::printf( "Reach %d,%d LOD%d, %.2f m2. Water %u faces, sediment %u\n", x, y, level,
						 .00005 * top.twiceArea, top.faces, bed.faces );
		} );
		assert( found );
	}
	return cuts;
}
} // namespace
int main() {
	for ( int x : { 2, 3, 198 } ) {
		auto west = sections( x, 0 );
		auto east = sections( x + 1, 0 );
		for ( const auto& a : west )
			for ( const auto& b : east )
				a.link( b );
	}
	for ( int x = 3; x < 199; x++ )
		if ( City::hasBasin( x, -2 ) ) {
			sections( x, -2 );
			std::puts(
				"Shared margins at 48 pairs of resident and distant levels, signed isolated basin checked." );
			return 0;
		}
	return 1;
}
