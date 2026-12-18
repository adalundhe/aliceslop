// Walk the real alley, measure the pitched returns on submitted triangles
// and re-read rain from the committed world on both sides of the origin.
#include "Game/City/Wharf.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>
#include <vector>
using namespace orra;
using environment::Wharf;

namespace {
struct Plane {
	V3 a, b, c;
	float hit( V2 p ) const {
		const auto cross = []( V2 u, V2 v ) { return u.x * v.y - v.x * u.y; };
		const V3 e = b - a, f = c - a;
		const V2 w = p - a.xy;
		const float d = cross( e.xy, f.xy );
		if ( std::abs( d ) < 1.e-4f )
			return -10000;
		const float u = cross( w, f.xy ) / d, v = cross( e.xy, w ) / d;
		if ( u < 0 || v < 0 || u + v > 1 )
			return -10000;
		return a.z + u * e.z + v * f.z;
	}
};
struct Section {
	std::vector<Plane> above;
	std::vector<V3> letters;
	bool signs( const Wharf& survey ) const {
		for ( const auto& shop : survey.range ) {
			const auto& s = shop.state;
			const float x = s.left + ( shop.variant.door + .5f ) * s.width() / shop.variant.bays;
			unsigned found = 0;
			for ( auto p : letters ) {
				if ( std::abs( p.x - x ) > 70 )
					continue;
				if ( std::abs( p.z - 342 ) > 17 || std::abs( p.y - ( s.water + 17 ) ) > .31f )
					return false;
				++found;
			}
			if ( found < 18 )
				return false;
		}
		return true;
	}
	unsigned panes = 0, plates = 0, faces = 0;
	void inspect( const Mesh& m, V3 offset ) {
		auto corner = [&]( size_t i ) { return m.vertices.at( m.indices.at( i ) ).p.xyz + offset; };
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto& v = m.vertices.at( m.indices[i] );
			const V3 a = corner( i ), b = corner( i + 1 ), c = corner( i + 2 );
			if ( a.x < 610 || a.x > 4540 || a.y < 611 || a.y > 1530 || a.z < 20 )
				continue;
			if ( v.p.w == 45 && v.uv.z <= -65536 ) {
				++panes;
				assert( v.c.w == 0 && v.uv.w > 0 && v.n.w == .23f );
			}
			if ( v.p.w == 40 && a.z > 320 && a.z < 360 ) {
				++plates;
				letters.push_back( a );
			}
			++faces;
			if ( a.z > 332 && b.z > 332 && c.z > 332 && simd_cross( b - a, c - a ).z > 0 )
				above.push_back( { a, b, c } );
		}
	}
	float first( V2 p ) const {
		float z = 0;
		for ( const auto& tri : above )
			z = std::max( z, tri.hit( p ) );
		return z;
	}
	bool gallery( const Wharf& s ) const {
		for ( float dx : { -114.7f, 6.71f, 110.6f } ) {
			const float x = s.axis() + dx;
			if ( first( { x, 1032.82f } ) != 0 )
				return false;
			if ( ( first( { x, 955.34f } ) > 1000 ) != s.upper )
				return false;
			const float cover = first( { x, 1123.44f } );
			if ( ( cover > 700 ) != s.closed )
				return false;
			if ( s.closed && std::abs( cover - ( 706.f + ( 1238.f - 1123.44f ) * 17 / 195.f ) ) > .2f )
				return false;
		}
		return true;
	}
};
void place( int x, int y ) {
	City city;
	const V3 low{ x * City::block, y * City::block, 0 };
	const auto survey = Wharf::at( low, City::reach( x, y ) );
	unsigned closeFaces = 0;
	for ( int range : { 0, 1, 2, 3 } ) {
		bool got = false;
		Section shell;
		city.stream( low + V3{ 2500 + range * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( x != p.x || y != p.y )
							 return;
						 assert( !got && p.lod == range );
						 got = true;
						 shell.inspect( m, p.origin - low );
					 } );
		assert( got && shell.gallery( survey ) );
		// One unplanned cover in the 25cm light slot must be caught.
		const float cx = survey.axis();
		shell.above.push_back( { { cx - 66, 1027, 825 }, { cx + 75, 1027, 825 }, { cx + 5, 1040, 825 } } );
		assert( !shell.gallery( survey ) );
		shell.above.pop_back();
		if ( range < 2 ) {
			assert( shell.signs( survey ) );
			for ( auto& p : shell.letters )
				p.y += 340;
			assert( !shell.signs( survey ) );
		} else
			assert( !shell.plates );
		if ( range < 3 )
			assert( shell.panes > 42 );
		if ( range == 0 )
			closeFaces = shell.faces;
		else
			assert( shell.faces < closeFaces );
		for ( const auto& b : survey.range ) {
			const auto& plot = b.state;
			V2 p = plot.centre().xy;
			p.x += 17.4f;
			p.y += 87.9f;
			const float h = b.variant.eaves + b.variant.rise * ( 1 - 87.9f / ( plot.depth() * .5f + 27 ) );
			assert( std::abs( shell.first( p ) - h ) < .16f );
			if ( range < 2 ) {
				assert( !city.room( low + simd_make_float3( p, 0.f ), 28, 170 ) );
				assert( city.shelteredAt( low + simd_make_float3( p, h - 2.f ) ) );
				assert( !city.shelteredAt( low + simd_make_float3( p, h + 2.f ) ) );
			}
		}
		std::printf( "Wharf (%d,%d) L%d width %.1f cm bridges %d+%d faces %u panes %u lettering %u\n", x, y,
					 range, survey.clear(), survey.closed, survey.upper, shell.faces, shell.panes,
					 shell.plates );
		if ( range >= 2 )
			continue;
		for ( float offset : { -124.f, 0.f, 121.f } ) {
			const float axis = survey.axis() + offset;
			const V3 a = low + V3{ axis, 362, 0 }, b = low + V3{ axis, 1579, 0 };
			assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .08f );
			assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .08f );
			for ( float j = 416; j <= 1580; j += 12 )
				assert( city.room( low + V3{ axis, j, 0 }, 28, 170 ) );
			assert( city.shelteredAt( low + V3{ axis, 976, 175 } ) == survey.upper );
			assert( !city.shelteredAt( low + V3{ axis, 1032, 175 } ) );
			assert( city.shelteredAt( low + V3{ axis, 1119, 175 } ) == survey.closed );
		}
		// The head-stair opening stays in air. The narrow weather shadow
		// must end before the bridge, with standing room on the landing.
		assert( !city.shelteredAt( low + V3{ 790, 720, 125 } ) );
		assert( city.room( low + V3{ 2595, 1604, 0 }, 28, 171 ) );
		assert( !city.shelteredAt( low + V3{ 2595, 1604, 173 } ) );
		unsigned lips = 0;
		for ( auto& p : city.parcels() )
			if ( p.x == x && p.y == y )
				for ( auto& edge : city.drips( p ) ) {
					const unsigned key = ( edge.id - 1 ) % 256;
					if ( key < 196 || key > 200 )
						continue;
					assert( !( lips & ( 1u << ( key - 196 ) ) ) );
					lips |= 1u << ( key - 196 );
					const auto displaced = edge.top + p.origin - low + .51f * edge.spanCm + .56f * edge.uphill;
					assert( edge.areaM2 > 0 && std::abs( shell.first( displaced.xy ) - displaced.z ) < .16f );
				}
		assert( lips == ( survey.closed ? 31u : 15u ) );
	}
}
} // namespace
int main() {
	const int halfX = int( .5f * City::width / City::block ), halfY = int( .5f * City::depth / City::block );
	unsigned total = 0, types[4]{};
	int open = 0;
	for ( int y = -halfY; y < halfY; y++ )
		for ( int x = -halfX; x < halfX; x++ ) {
			const auto water = City::reach( x, y );
			if ( !( water.right > water.left ) )
				continue;
			const auto s = Wharf::at( { x * City::block, y * City::block, 0 }, water );
			++total;
			++types[s.closed + 2 * s.upper];
			assert( s.range[0].base != s.range[1].base );
			assert( s.west() <= 2297.5f && s.east() >= 2702.5f && s.clear() >= 494.f - .01f );
			assert( s.range[0].state.street > 880 && s.range[0].state.water < 1300 &&
					s.range[1].state.water < 1460 );
			for ( auto& wing : s.range ) {
				assert( wing.variant.eaves >= 1237 && wing.variant.eaves <= 2150 );
				assert( wing.variant.door >= 1 && wing.variant.door + 1 < wing.variant.bays );
				assert( wing.state.width() / wing.variant.bays > 208 );
			}
			if ( !s.upper && !s.closed && y == 0 && x > 2 && !open )
				open = x;
		}
	assert( total && open );
	for ( unsigned i : types )
		assert( i > 0 );
	std::printf( "%u wharf lanes. Open sky %u, glazed %u, iron %u, paired %u\n", total, types[0], types[1],
				 types[2], types[3] );
	place( 2, 0 );
	place( open, 0 );
	place( 7, -2 );
	place( 3, 2 );
}
