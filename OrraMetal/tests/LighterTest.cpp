#include "Game/City/TideMark.h"
#include "Game/City/City.hpp"
#include "Game/Physics/RainAtlas.hpp"
#include "Resources/Generated/Lighter.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
struct Panel {
	V3 a, b, c;
};
struct Survey {
	std::vector<Panel> walk;
	size_t triangles{};
	float high{};
};
Survey read( const City::Parcel& p, const Mesh& m, V3 base ) {
	Survey out;
	const V3 move = p.origin - base;
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto& v = m.vertices.at( m.indices.at( i ) );
		if ( v.p.w != 47 && v.p.w != 44 )
			continue;
		const V3 a = v.p.xyz + move;
		if ( a.x < 1298 || a.x > 2160 || a.y < 2746 || a.y > 3255 || a.z > 139 || a.z < -258 )
			continue;
		const auto& u = m.vertices.at( m.indices[i + 1] );
		const auto& w = m.vertices.at( m.indices[i + 2] );
		const V3 b = u.p.xyz + move, c = w.p.xyz + move;
		const V3 n = simd_cross( b - a, c - a );
		assert( simd_length_squared( n ) > 1.e-5f );
		const auto finite = []( auto x ) { return std::isfinite( simd_reduce_add( simd_abs( x ) ) ); };
		assert( finite( v.n ) && finite( v.uv ) && finite( v.c ) && finite( n ) );
		if ( v.p.w == 47.f ) {
			assert( shore::stock( v.p.w, v.uv.w ) == 10 && shore::stock( u.p.w, u.uv.w ) == 10 &&
					shore::stock( w.p.w, w.uv.w ) == 10 );
			// The well edge is 32 cm above the single contact deck.
			const float coaming = resources::Lighter::Hulk.data.coamingCm - 3.5f;
			if ( a.z >= 30.f && n.z > 100 && std::abs( c.z - coaming ) < .001f &&
				 std::abs( a.y - 3000.f ) <= 211.01f &&
				 ( std::abs( std::abs( c.x - 1725.f ) - 290.5f ) < .01f ||
				   std::abs( std::abs( c.y - 3000.f ) - 174.f ) < .01f ) ) {
				assert( simd_dot( simd_normalize( n ), v.n.xyz ) > .9999f );
				out.high = std::max( out.high, a.z );
				out.walk.push_back( { a, b, c } );
			}
		}
		++out.triangles;
	}
	return out;
}
void inspect( const City& city, const V3 base, const Survey& got, int x, int y, int level ) {
	unsigned piles = 0, decks = 0, matches = 0;
	std::vector<Panel> screens;
	for ( auto& p : city.parcels() )
		if ( p.x == x && p.y == y ) {
			for ( const auto& b : city.boundaries( p ) ) {
				if ( simd_equal( b.centre, V3{ 1725, 3000, -15 } ) ) {
					assert( simd_equal( b.half, V3{ 290.5f, 174, 11.5f } ) && b.matter == City::Matter::Wood );
					++decks;
				}
				if ( std::abs( b.centre.x - 1725 ) == 258 && std::abs( b.centre.y - 3000 ) == 234 ) {
					assert( simd_equal( b.half, V3{ 12, 12.5f, 149 } ) && b.centre.z == -108 );
					++piles;
				}
			}
		}
	city.forEachShelter( []( auto... ) {},
						 [&]( V3 o, V2 u, V2 v, V2 rise, bool tri ) {
							 const V3 a = o - base;
							 if ( !tri || std::abs( a.x - 1725 ) > 420 || std::abs( a.y - 3000 ) > 214 ||
								  a.z < 30 || a.z > 82 )
								 return;
							 const float det = u.x * v.y - u.y * v.x;
							 assert( det > 0 );
							 screens.push_back( { a, a + V3{ v.y / det, -v.x / det, rise.x },
												  a + V3{ -u.y / det, u.x / det, rise.y } } );
						 } );
	if ( !decks ) {
		assert( !piles && screens.empty() && got.walk.empty() );
		return;
	}
	assert( decks == 1 && piles == 4 );
	std::printf( "Berth %d,%d LOD%d, %zu faces, %zu aprons, %zu covers, top %.3f cm\n", x, y, level,
				 got.triangles, got.walk.size(), screens.size(), got.high );
	assert( got.walk.size() == 64 && screens.size() == 64 && got.high >= 58 && got.high <= 73 );
	assert( got.triangles < ( level ? 2700 : 5200 ) );
	physics::Shelter weather;
	weather.load( city, base );
	physics::rain_path::Atlas atlas;
	atlas.publish( weather, {} );
	double area = 0;
	const V3 dz{ 0, 0, 18 };
	for ( const auto& f : got.walk ) {
		const V3 sample = ( f.a + f.b + f.c ) / 3.f;
		unsigned exact = 0, over = 0;
		for ( const auto& s : screens ) {
			if ( simd_distance( f.a, s.a ) < .09f && simd_distance( f.b, s.b ) < .09f &&
				 simd_distance( f.c, s.c ) < .09f )
				++exact;
			auto inside = [&]( V3 a, V3 b ) { return simd_cross( b - a, sample - a ).z >= 0; };
			over += inside( s.a, s.b ) && inside( s.b, s.c ) && inside( s.c, s.a );
		}
		assert( exact == 1 && over == 1 );
		const V3 p = base + sample;
		assert( !city.shelteredAt( p + dz ) && city.shelteredAt( p - dz ) );
		const float t = atlas.first( sample + dz, sample - dz );
		assert( std::abs( t - .5f ) < .003f );
		area += simd_cross( f.b - f.a, f.c - f.a ).z * .00005;
		++matches;
	}
	assert( matches == 64 && area > 8 && area < 16 );
	assert( !city.shelteredAt( base + V3{ 1725, 2746, -57 } ) );
	assert( !city.shelteredAt( base + V3{ 2149, 3000, -57 } ) );
	assert( city.shelteredAt( base + V3{ 1725, 3000, -57 } ) );
	assert( !city.shelteredAt( base + V3{ 1725, 3000, 0 } ) );
	std::printf( "Matched %u visible triangles, %.4f m2, %zu rain atlas vectors. All 4 piles and one deck.\n",
				 matches, area, atlas.page().size() );
}
float survey( int x, int y ) {
	City city;
	const V3 base{ x * City::block, y * City::block, 0 };
	Survey near;
	for ( int level = 0; level < 3; ++level ) {
		Survey now;
		bool seen = false;
		city.stream( base + V3{ 2500 + City::block * level, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 assert( p.lod == level );
						 now = read( p, m, base );
						 seen = true;
					 } );
		assert( seen );
		if ( level == 2 ) {
			assert( now.walk.empty() );
			continue;
		}
		inspect( city, base, now, x, y, level );
		if ( !level )
			near = now;
		else {
			assert( now.walk.size() == near.walk.size() );
			for ( size_t i = 0; i < now.walk.size(); ++i ) {
				const auto a = near.walk.at( i ), b = now.walk.at( i );
				assert( simd_equal( a.a, b.a ) && simd_equal( a.b, b.b ) && simd_equal( a.c, b.c ) );
			}
		}
	}
	return near.high;
}
} // namespace
int main() {
	const auto a = survey( 2, 0 );
	assert( a > 0 );
	bool other = false;
	for ( int x = 3; x < 110 && !other; ++x )
		if ( City::landUse( x, -1 ) == City::Use::Quay ) {
			const float b = survey( x, -1 );
			other = b > 0 && b != a;
		}
	assert( other );
}
