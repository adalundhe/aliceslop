#include "Game/City/City.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace orra;
namespace {
struct Surface {
	V3 a, b, c;
	int finish;
	bool hit( V3 origin, V3 along, float& z ) const {
		const auto u = b - a, v = c - a, o = origin - a, p = simd_cross( along, v );
		const float det = simd_dot( u, p );
		if ( std::abs( det ) < .001f )
			return false;
		const float s = simd_dot( o, p ) / det;
		const V3 q = simd_cross( o, u );
		const float t = simd_dot( along, q ) / det;
		if ( s < -.0001f || t < -.0001f || s + t > 1.0001f )
			return false;
		z = simd_dot( v, q ) / det;
		return z >= 0;
	}
};
struct Pitch {
	std::vector<Surface> faces;
	void measure( const Mesh& m, V3 delta, int level ) {
		const auto at = [&]( size_t i ) { return m.vertices[m.indices[i]].p.xyz + delta; };
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto a = at( i ), b = at( i + 1 ), c = at( i + 2 );
			if ( std::max( { a.z, b.z, c.z } ) < 300 || std::min( { a.z, b.z, c.z } ) > 550 )
				continue;
			if ( std::min( { std::abs( a.y ), std::abs( b.y ), std::abs( c.y ) } ) > 160 ||
				 std::min( { std::abs( a.x ), std::abs( b.x ), std::abs( c.x ) } ) > 414 )
				continue;
			assert( simd_length( simd_cross( b - a, c - a ) ) > .001f );
			faces.push_back( { a, b, c, int( m.vertices[m.indices[i]].p.w ) } );
		}
		const V3 up = { 0, 0, 1 };
		auto first = [&]( float x, float y ) {
			float nearest = 1000;
			int code = 0;
			for ( auto& f : faces ) {
				float z;
				if ( f.hit( { x, y, 0 }, up, z ) && z < nearest ) {
					nearest = z;
					code = f.finish;
				}
			}
			return std::pair{ code, nearest };
		};
		for ( float x : { -36.f, -11.f, 9.f, 33.f } )
			for ( float y : { -19.f, 6.f, 23.f } ) {
				auto [mat, z] = first( x, y );
				assert( mat == 47 && std::abs( z - ( 474 - 4.75f - 37.f * std::abs( y ) / 55.f ) ) < .05f );
			}
		for ( float x : { -98.f, 119.f } )
			for ( float y : { -77.f, 56.f } ) {
				auto [mat, z] = first( x, y );
				assert( mat == 47 && std::abs( z - ( 369 - 12 - 104.f * std::abs( y ) / 148 ) ) < .05f );
			}
		// A small object can pass through the air above each blade, but
		// the weathered wood still interrupts a horizontal line of sight.
		for ( V3 n : { V3{ 1, 0, 0 }, V3{ -1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, -1, 0 } } ) {
			int open = 0, closed = 0;
			for ( int k = 0; k < 400; k++ ) {
				V3 q = up * ( 383.97f + .1f * k ) + simd_cross( up, n ) * 11.5f;
				bool stop = false;
				for ( auto& f : faces ) {
					float len;
					if ( f.hit( q, n, len ) && len < 72 ) {
						stop = true;
						break;
					}
				}
				if ( stop )
					++closed;
				else
					++open;
			}
			assert( open > 0 && closed > 200 );
		}
		printf( "L%d %zu faces. Empty shaft through to hood, outer boards, 4 open banks.\n", level,
				faces.size() );
	}
};
void visit( int x, int y ) {
	const V3 up{ 0, 0, 1 };
	const V3 lot = { x * City::block, y * City::block, 0 }, c = lot + V3{ 2530, 4760, 0 };
	assert( City::cabRank( x, y ) );
	for ( int l = 0; l < 4; ++l ) {
		Pitch gauge;
		if ( l == 3 ) {
			Mesh scene;
			City::appendSkyline( scene, x, y );
			gauge.measure( scene, -c, l );
			continue;
		}
		City city;
		city.stream( lot + V3{ 2500 + l * City::block, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x == x && p.y == y ) {
				assert( p.lod == l );
				gauge.measure( m, p.origin - c, l );
			}
		} );
		assert( !gauge.faces.empty() );
		if ( l >= 2 )
			continue;
		unsigned checked = 0;
		for ( float a : { -108.f, -57.f, -34.f, 12.f, 67.f, 86.f } )
			for ( float b : { -71.f, -51.f, -35.f, -17.f, 7.f, 31.f, 53.f, 66.f } ) {
				const float z = std::abs( a ) < 72 && std::abs( b ) < 55 ? 474 - 37 * std::abs( b ) / 55
																		 : 369 - 104 * std::abs( b ) / 148;
				V3 at = c + V3{ a, b, z };
				assert( city.shelteredAt( at - up * .2f ) && !city.shelteredAt( at + up * .2f ) );
				++checked;
			}
		printf( "Covered below and open above at %u points\n", checked );
	}
}
} // namespace
int main() {
	visit( 2, -1 );
	visit( -133, -112 );
}
