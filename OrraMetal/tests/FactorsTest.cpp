#include "Game/City/City.hpp"
#include "Resources/Generated/Factors.hpp"
#include <array>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>
#include <limits>
using namespace orra;
namespace {
std::string read( const Mesh& m, V3 d, int level ) {
	std::string plan( 9, '?' );
	const auto& kit = resources::Factors::Canal.data;
	unsigned walls = 0;
	float left = 5000, right = 0;
	auto mark = [&]( int i, char c ) {
		auto& code = plan.at( i );
		assert( code == '?' || code == c );
		code = c;
	};
	for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
		const auto& v = m.vertices.at( m.indices[k] );
		const V3 a = v.p.xyz + d;
		if ( v.p.w == 46 )
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto q = m.vertices.at( m.indices[k + j] ).p.xyz + d;
				if ( q.z > 820 && q.y == 3380 ) {
					left = std::min( left, q.x );
					right = std::max( right, q.x );
				}
			}
		if ( a.y < 3535.9f || a.y >= 3583.5f || a.z < 0 || a.z > 342 )
			continue;
		const int index = int( std::round( ( a.x - 2500.f ) / kit.yard ) ) + 4;
		if ( index < 0 || index > 8 )
			continue;
		const float x = 2500.f + ( index - 4 ) * kit.yard;
		if ( std::abs( a.x - x ) > 113.01f )
			continue;
		const V3 b = m.vertices.at( m.indices[k + 1] ).p.xyz + d;
		const V3 c = m.vertices.at( m.indices[k + 2] ).p.xyz + d;
		if ( std::abs( b.x - x ) > 113.1f || std::abs( c.x - x ) > 113.1f || b.y < 3535.9f || c.y < 3535.9f ||
			 b.y > 3583.5f || c.y > 3583.5f )
			continue;
		const V3 n = simd_cross( b - a, c - a );
		assert( simd_length_squared( n ) > 1.e-5f );
		++walls;
		if ( v.n.y > -.99f )
			continue;
		auto spot = [&]( int mat, float radius, float y, float z ) {
			return v.p.w == mat && std::abs( a.x - x + radius ) < .09f && std::abs( a.y - 3536 - y ) < .08f &&
				   std::abs( a.z - z ) < .08f;
		};
		if ( spot( 43, 113, 0, 319 ) )
			mark( index, 'F' );
		if ( spot( 47, 55, 24, 12 ) )
			mark( index, 'C' );
		if ( spot( 42, kit.radius, 20, 68 ) )
			mark( index, 'S' );
		if ( spot( 47, kit.radius, 42, level < 2 ? kit.spring + 13 : 134 ) )
			mark( index, 'V' );
		if ( spot( 47, kit.radius, 42, 68 ) )
			mark( index, 'G' );
	}
	std::printf( "Dock LOD%d %s, %u triangles, hood %.1f..%.1f\n", level, plan.c_str(), walls, left, right );
	auto count = [&]( char c ) { return std::count( plan.begin(), plan.end(), c ); };
	assert( count( 'F' ) == 2 && count( 'C' ) == 1 && count( 'S' ) >= 1 && count( 'V' ) >= 1 &&
			count( 'G' ) >= 2 && !count( '?' ) );
	assert( plan.find( 'C' ) >= 3 && plan.find( 'C' ) <= 5 );
	if ( right > 0 ) {
		assert( right - left >= 284 && right - left <= 348 );
		const int i = 4 + int( std::round( ( ( left + right ) * .5f - 2500 ) / kit.yard ) );
		assert( plan.at( i ) == 'F' );
	}
	assert( walls > 70 && walls < ( level == 0 ? 4600u : level == 1 ? 2300u : 960u ) );
	return plan;
}
} // namespace
int main() {
	std::set<std::string> seen;
	for ( auto [x, y] : { std::pair( 2, 0 ), std::pair( 7, 0 ), std::pair( 7, -2 ), std::pair( 17, 0 ),
						  std::pair( 103, 0 ) } ) {
		assert( City::landUse( x, y ) == City::Use::Quay );
		City city;
		const V3 base{ x * City::block, y * City::block, 0 };
		Mesh distant;
		City::appendSkyline( distant, x, y );
		const auto order = read( distant, -base, 3 );
		seen.insert( order );
		for ( int level : { 0, 1, 2 } ) {
			bool found = false;
			city.stream( base + V3{ 2500 + City::block * level, 2500, 0 },
						 [&]( const City::Parcel& p, const Mesh& m ) {
							 if ( p.x != x || p.y != y )
								 return;
							 found = true;
							 assert( p.lod == level && read( m, p.origin - base, level ) == order );
						 } );
			assert( found );
			if ( level >= 2 )
				continue;
			for ( int j = -4; j <= 4; ++j ) {
				const auto q = base + V3{ 2500.f + j * 365, 3460, 0 };
				const V3 a = q + V3{ 42, 0, 0 };
				const float d = city.collide( a, a + V3{ 0, 200, 0 }, 28 ).y - base.y - 3508;
				if ( order.at( j + 4 ) == 'F' )
					assert( d == 21.5f || d == 23.5f || d == 25.5f );
				else
					assert( d == 0 );
			}
		}
	}
	assert( seen.size() >= 4 );
}
