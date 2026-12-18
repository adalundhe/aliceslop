// Link as TakingInTest. Test only the static, closed publication.
// Masking a recorded span here simulates removal for a sightline check.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace orra;

struct Pair {
	float x, seat;
	size_t first, last;
};
struct Triangle {
	V3 a, b, c;
	size_t index;
};
struct Room {
	std::vector<Triangle> section;
	std::array<Pair, 2> pairs{};
	// Intersect both windings. Backwards bricks are still a defect.
	float ray( float x, float z, float from, float to, const Pair* open = nullptr ) const {
		float hit = to;
		for ( const auto& t : section ) {
			if ( open && t.index >= open->first && t.index < open->last )
				continue;
			const auto u = t.b - t.a, v = t.c - t.a;
			const float area = u.x * v.z - u.z * v.x;
			if ( std::abs( area ) < .0001f )
				continue;
			const float a = ( ( x - t.a.x ) * v.z - ( z - t.a.z ) * v.x ) / area;
			const float b = ( u.x * ( z - t.a.z ) - u.z * ( x - t.a.x ) ) / area;
			if ( a < -.00001f || b < -.00001f || a + b > 1.00001f )
				continue;
			const float y = t.a.y + a * u.y + b * v.y;
			if ( y >= from )
				hit = std::min( y, hit );
		}
		return hit;
	}
};

bool leaf( const City::Boundary& b ) {
	return b.matter == City::Matter::Wood && simd_equal( b.half, V3{ 44.4375f, 2.5f, 155.5f } );
}
Room inspect( const Mesh& mesh, V3 shift, std::span<const City::Boundary> bounds ) {
	auto pos = [&]( size_t i ) -> V3 { return mesh.vertices.at( mesh.indices.at( i ) ).p.xyz + shift; };
	Room room;
	for ( size_t k = 0; k < mesh.indices.size(); k += 3 ) {
		const auto a = pos( k ), b = pos( k + 1 ), c = pos( k + 2 );
		if ( std::max( { a.y, b.y, c.y } ) < 3535 || std::min( { a.y, b.y, c.y } ) > 4400 ||
			 std::min( { a.z, b.z, c.z } ) > 342 || std::max( { a.z, b.z, c.z } ) < 0 )
			continue;
		room.section.push_back( { a, b, c, k } );
	}
	size_t count = 0, pillars = 0, through = 0;
	for ( size_t i = 0; i < bounds.size(); ++i ) {
		const auto& l = bounds[i];
		if ( l.centre.y == 3990 && simd_equal( l.half, V3{ 18, 18, 144.5f } ) ) {
			assert( l.matter == City::Matter::Iron && l.opticalCount && l.centre.z == 144.5f );
			++pillars;
		}
		if ( !leaf( l ) )
			continue;
		++i;
		assert( i < bounds.size() );
		const auto& r = bounds[i];
		assert( leaf( r ) && l.opticalFirst + l.opticalCount == r.opticalFirst );
		assert( r.centre.x - l.centre.x == 90.125f && r.centre.y == l.centre.y );
		auto& p = room.pairs.at( count++ );
		p = { .5f * ( l.centre.x + r.centre.x ), l.centre.y - 3537, l.opticalFirst,
			  r.opticalFirst + r.opticalCount };
		assert( p.seat == 23 || p.seat == 25 || p.seat == 27 );
		const float axis = p.seat - 3.25f;
		for ( const auto* flap : { &l, &r } ) {
			const float s = flap == &l ? -1.f : 1.f;
			bool rear = false;
			for ( size_t k = flap->opticalFirst; k < flap->opticalFirst + flap->opticalCount; ++k ) {
				const V3 v = pos( k ) - V3{ p.x, 3536, 0 };
				assert( v.z >= 6 && v.z <= 317.5f );
				rear |= v.y == p.seat + 3.5f && mesh.vertices.at( mesh.indices.at( k ) ).n.y > .99f;
				const float a = s * v.x - 90, b = v.y - axis;
				for ( int j = 0; j <= 18; ++j ) {
					const float t = j * ( 1.570796327f / 18 );
					const float u = 90 + a * cosf( t ) + b * sinf( t );
					const float d = axis - a * sinf( t ) + b * cosf( t );
					assert( u > .5f && u < 97 && d > 0 && d < 114 );
					if ( j == 18 )
						assert( u > 82.4f && d < 113.13f );
					for ( float band : { 22.f, 133.f, 309.f } )
						if ( u >= 87 && v.z >= band - 12 && v.z < band - 7 )
							assert( d > axis || d < axis - 4.5f );
				}
			}
			assert( rear );
			for ( float h : { 22.f, 133.f, 309.f } )
				assert( std::abs( room.ray( p.x + s * 96, h - 9, 3535, 3584 ) - ( 3536 + axis - 4.5f ) ) <
						.05f );
			const float x = p.x + 42 * s;
			const float closed = room.ray( x, 185, 3535, 3900 );
			assert( closed > 3536 + p.seat && closed <= 3536 + p.seat + 2.25f );
			assert( room.ray( x, 185, 3535, 3900, &p ) == 3900 );
			assert( room.ray( x, 185, 3535 + p.seat + 3.4f, 3900 ) < 3536 + p.seat + 3.6f );
			assert( room.ray( p.x + s * 105, 165, 3535, 3900, &p ) == 3536 );
		}
		for ( float z : { 8.f, 150.f, 309.f } )
			for ( float u : { -77.f, -31.f, 0.f, 31.f, 77.f } )
				assert( room.ray( p.x + u, z, 3535, 3900, &p ) == 3900 );
		assert( room.ray( p.x, 320, 3535, 3900, &p ) == 3536 );
		assert( room.ray( p.x, 2, 3535, 3900, &p ) == 3536 );
		assert( room.ray( p.x, 185, 3535, 3900 ) == 3900 );
	}
	assert( count == 2 && pillars == 8 );
	for ( int j = -4; j <= 4; ++j ) {
		const float x = 2500 + j * 365.f;
		if ( x == room.pairs[0].x || x == room.pairs[1].x )
			continue;
		if ( room.ray( x, 159, 3535, 3900 ) == 3900 ) {
			assert( room.ray( x, 143, 3535, 3900 ) == 3563 );
			assert( room.ray( x, 118, 3535, 3900 ) < 3584 );
			++through;
		}
	}
	assert( through == 1 || through == 2 );
	unsigned air = 0;
	for ( float x : { 1405.f, 3595.f } ) {
		if ( room.ray( x + 20, 159, 4100, 4400 ) != 4400 )
			continue;
		assert( room.ray( x, 159, 4100, 4400 ) == 4372.5f );
		assert( room.ray( x + 20, 185, 4100, 4400 ) == 4351.5f );
		++air;
	}
	assert( air == 1 );
	return room;
}

void check( int x, int y ) {
	const V3 base{ x * City::block, y * City::block, 0 };
	City city;
	std::array<Pair, 2> previous{};
	for ( int level : { 0, 1 } ) {
		Room store;
		bool seen = false;
		city.stream( base + V3{ 2500 + City::block * level, 2500, 0 },
					 [&]( const City::Parcel& page, const Mesh& m ) {
						 if ( page.x != x || page.y != y )
							 return;
						 assert( page.lod == level && !seen );
						 store = inspect( m, page.origin - base, city.boundaries( page ) );
						 seen = true;
					 } );
		assert( seen );
		for ( unsigned k : { 0u, 1u } ) {
			const auto p = store.pairs[k];
			if ( level )
				assert( p.x == previous[k].x && p.seat == previous[k].seat );
			previous[k] = p;
			for ( float hand : { -1.f, 1.f } ) {
				const V3 toe = base + V3{ p.x + 96.75f * hand, 3649, 0 };
				unsigned support = 0;
				city.forEachBoundary( StaticTile::at( toe.xy ), [&]( const City::Parcel& page, uint32_t i,
																	 const City::Boundary& b ) {
					if ( page.x != x || page.y != y || !simd_equal( b.half, V3{ 1675, 406.5f, 12 } ) )
						return;
					assert( &b == &city.boundaries( page )[i] && !b.streetReceiver );
					assert( b.centre.z == -12 && b.matter == City::Matter::Stone );
					++support;
				} );
				assert( support == 1 );
			}
			const V3 a = base + V3{ p.x, 3710, 0 }, turn = base + V3{ p.x, 3830, 0 };
			const V3 rear = base + V3{ p.x, 4110, 0 }, other = base + V3{ store.pairs[1 - k].x, 3830, 0 };
			assert( city.floor( turn ) == 0 && city.shelteredAt( turn + V3{ 0, 0, 160 } ) );
			assert( city.ceiling( turn, 36 ) == 342 );
			for ( float radius : { 28.f, 36.f } ) {
				auto walk = [&]( V3 start, V3 end ) {
					assert( city.room( start, radius, 170 ) && city.room( end, radius, 170 ) );
					assert( simd_distance( city.travel( start, end, radius, 170 ), end ) < .05f );
				};
				walk( a, turn );
				walk( turn, other );
				walk( turn, rear );
				walk( rear, rear + V3{ other.x - rear.x, 0, 0 } );
				const V3 offset = a + V3{ 42, 0, 0 };
				const V3 hit = city.travel( offset, offset - V3{ 0, 250, 0 }, radius, 170 );
				assert( hit.y == base.y + 3536 + p.seat + 3.5f + radius );
				assert( city.room( hit, radius, 170 ) && !city.room( hit - V3{ 0, .25f, 0 }, radius, 170 ) );
			}
		}
		assert( !city.room( base + V3{ 1222.5f, 3990, 0 }, 28, 170 ) );
		std::printf( "Warehouse %d,%d LOD%d, both leaves, two aisles and through vents\n", x, y, level );
	}
	// canStand also checks the half-parcel streaming cell. Move the
	// observer only after both fixed sampling origins have been tested.
	for ( const auto& p : previous ) {
		const V3 turn = base + V3{ p.x, 3830, 0 };
		city.stream( turn );
		assert( city.canStand( turn ) );
	}
}
} // namespace
int main() {
	check( 2, 0 );
	check( 7, 0 );
	check( 7, -2 );
}
