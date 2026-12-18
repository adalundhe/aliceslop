// Link like BuildingReturn against City.o. Trace the actual occupied
// plane. An extra flat side face over the recess must fail the test.
#include "Game/City/City.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;

struct Hit {
	float depth = 80;
	int material = -1;
};
Hit surface( const Mesh& mesh, V3 point, V3 out ) {
	const V3 axis = simd_cross( V3{ 0, 0, 1 }, out );
	auto cross = [&]( V3 a, V3 b ) { return simd_dot( axis, a ) * b.z - simd_dot( axis, b ) * a.z; };
	Hit hit;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& v = mesh.vertices.at( mesh.indices[i] );
		if ( simd_dot( out, v.n.xyz ) < .999f )
			continue;
		const V3 a = v.p.xyz - point;
		const float depth = -simd_dot( out, a );
		if ( depth < -.01f || depth >= hit.depth )
			continue;
		const V3 b = mesh.vertices.at( mesh.indices[i + 1] ).p.xyz - point;
		const V3 c = mesh.vertices.at( mesh.indices[i + 2] ).p.xyz - point;
		const float area = cross( b - a, c - a );
		if ( area <= 1.e-5f )
			continue;
		const float r = cross( b, c ) / area, s = cross( c, a ) / area;
		if ( r >= -.00001f && s >= -.00001f && r + s <= 1.00001f )
			hit = { depth, int( v.p.w ) };
	}
	return hit;
}

void survey( int x, int y, int watch, float pump ) {
	assert( City::landUse( x, y ) == City::Use::Quay );
	const V3 base{ x * City::block, y * City::block, 0 }, up{ 0, 0, 1 };
	City city;
	for ( int level = 0; level < 4; ++level ) {
		bool visited = false;
		const V3 camera = base + V3{ 2500.f + level * City::block, 2500, 0 };
		city.stream( camera, [&]( const City::Parcel& page, const Mesh& mesh ) {
			if ( page.x != x || page.y != y )
				return;
			assert( !visited && page.lod == level );
			visited = true;
			const bool active = level < 2;
			const V3 shift = base - page.origin;
			float height = 0;
			unsigned bars = 0, vents = 0, panes = 0, lit = 0, walls = 0, oriels = 0;
			for ( const auto& v : mesh.vertices ) {
				const V3 p = v.p.xyz - shift;
				if ( v.p.w == 46 && v.n.z > .99f && p.x == 800 && p.y == 3558.5f )
					height = p.z - 24.5f;
				if ( v.p.w == 45 && v.uv.z <= -65536.f ) {
					assert( p.y == 3581 && v.n.y < -.99f );
					++panes;
					lit += v.c.w > 0;
				}
				if ( v.p.w != 44 || v.uv.w > -4 || p.x < 825 || p.x > 4175 || p.y <= 3583.5f || p.y > 4396.5f ||
					 p.z > 1000 || ( p.x > 855 && p.x < 4145 && p.y < 4366.5f ) )
					continue;
				if ( p.z >= 90 && p.z <= 241 && v.n.w > .59f ) {
					assert( v.c.w == 0 );
					++bars;
				}
				if ( p.z >= 500 && v.n.z > .8f && v.n.z < .85f )
					++vents;
			}
			assert( height >= 813 && height <= 1139 );
			assert( panes == ( active ? 108u : level == 2 ? 44u : 28u ) );
			assert( lit == ( active ? 84u : 28u ) );
			assert( bars == ( active ? 20u : 0u ) );
			assert( vents == ( active ? unsigned( 4 - !!watch ) * ( level ? 8u : 16u ) : 0u ) );
			for ( const auto& b : city.boundaries( page ) ) {
				assert( !simd_equal( b.centre, V3{ 2500, 3990, height * .5f } ) );
				if ( simd_equal( b.centre, V3{ 2500, 3990, ( height + 342 ) * .5f } ) ) {
					assert( simd_equal( b.half, V3{ 1675, 406.5f, ( height - 342 ) * .5f } ) );
					assert( !b.opticalCount && b.matter == City::Matter::Stone );
					++walls;
				}
				if ( b.centre.y == 3990 && b.centre.z == 598 && b.half.y == 87 ) {
					assert( watch && b.opticalCount && b.centre.x == 2500 + watch * 1691 );
					++oriels;
				}
			}
			assert( walls == unsigned( active ) && oriels == unsigned( active && watch ) );
			auto probe = [&]( V3 wall, V3 out, bool engine, bool oriel ) {
				auto at = [&]( float z ) { return surface( mesh, shift + wall + up * z, out ); };
				const auto sill = at( 26 ), air = at( 144 ), head = at( 351 );
				assert( sill.depth == 0 && sill.material == 43 );
				assert( head.depth == 0 && head.material == ( level == 3 ? 42 : 43 ) );
				assert( air.material == 42 || air.material == 44 );
				assert( level == 3 ? air.depth == 0 : air.depth >= 9 && air.depth <= 30 );
				if ( engine && level == 2 )
					assert( air.depth == 30 );
				if ( out.x && !oriel && level < 3 ) {
					const auto grille = at( height - 181 );
					assert( grille.material == 44 && grille.depth == ( active ? 21 : 0 ) );
				}
			};
			for ( int side : { -1, 1 } ) {
				const V3 wall{ 2500.f + side * 1675, 3990, 0 };
				probe( wall, V3{ float( side ), 0, 0 }, pump && std::abs( wall.x - pump ) < 970,
					   watch == side );
			}
			for ( float u : { 1405.f, 2500.f, 3595.f } )
				probe( V3{ u, 4396.5f, 0 }, V3{ 0, 1, 0 }, pump && std::abs( u - pump ) < 548, false );
			std::printf( "Warehouse %d,%d level %d, %u panes, %u grille vertices, %u oriel\n", x, y, level,
						 panes, vents, oriels );
		} );
		assert( visited );
		if ( level >= 2 )
			continue;
		for ( V3 out : { V3{ -1, 0, 0 }, V3{ 1, 0, 0 }, V3{ 0, 1, 0 } } ) {
			const V3 wall = base + V3{ 2500, 3990, 0 } + out * ( out.x ? 1675.f : 406.5f );
			const V3 at = city.travel( wall + out * 120, wall - out * 60, 28, 170 );
			assert( simd_distance( at, wall + out * 28 ) < .05f );
			assert( city.shelteredAt( wall + up * 172 + out * 15 ) );
		}
	}
}
} // namespace

int main() {
	survey( 2, 0, 0, 1540 );
	survey( 7, 0, -1, 3430 );
	survey( 7, -2, 1, 0 );
	std::puts( "Quay returns, occupied wall contacts, vents and unchanged loading lights passed" );
}
