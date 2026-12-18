// Link like ArcadeTest. Compare the actual submitted geometry of both
// parcels even when their detail levels differ at the street seam.
#include "Game/City/City.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;
constexpr V3 up{ 0, 0, 1 }, across{ 1, 0, 0 };

// Short double-sided segment against one material. A backed eye or a
// detached shoe must fail even if a movement box still covers the gap.
bool hits( const Mesh& mesh, V3 centre, V3 delta, int material ) {
	const V3 start = centre - delta, ray = 2.f * delta;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& a = mesh.vertices.at( mesh.indices[i] );
		if ( a.p.w != material )
			continue;
		const V3 u = mesh.vertices.at( mesh.indices[i + 1] ).p.xyz - a.p.xyz;
		const V3 v = mesh.vertices.at( mesh.indices[i + 2] ).p.xyz - a.p.xyz;
		const V3 p = simd_cross( ray, v );
		const float det = simd_dot( u, p );
		if ( std::abs( det ) < .0001f )
			continue;
		const V3 d = start - a.p.xyz, q = simd_cross( d, u );
		const float x = simd_dot( d, p ) / det, y = simd_dot( ray, q ) / det;
		const float t = simd_dot( v, q ) / det;
		if ( x >= -.0001f && y >= -.0001f && x + y < 1.0001f && t >= 0 && t <= 1 )
			return true;
	}
	return false;
}

void receivingWall( const Mesh& mesh, V3 offset, int side, int lod ) {
	const V3 out{ 0, float( side ), 0 };
	const V3 wall = offset + V3{ 2295, side > 0 ? -742.f : 1162.f, 0 };
	// At either end the middle house must have actual masonry behind the
	// bearing. A projected trim or a collision proxy cannot meet this.
	for ( float dx : { -61.f, 0.f, 61.f } )
		for ( float z : { 130.f, 193.f, 240.f } )
			assert( hits( mesh, wall + across * dx + up * z, out * .3f, 42 ) );
	float sash = -5000, door = 5000;
	for ( const auto& v : mesh.vertices ) {
		const V3 d = v.p.xyz - wall;
		const float depth = simd_dot( out, d );
		if ( depth < .4f || depth > 26.f || d.z < 118 || d.z > 380 )
			continue;
		if ( v.p.w == 45 )
			assert( std::abs( d.x ) > 72 );
		if ( v.p.w == 43 ) {
			if ( d.x < 0 )
				sash = std::max( sash, d.x );
			else
				door = std::min( door, d.x );
		}
	}
	if ( lod < 2 ) {
		assert( sash < -75 && door >= 95 && door <= 125 );
		if ( !lod )
			assert( std::abs( sash + 76.43f ) < .05f );
	}
	std::printf( "Bearing side %d lod%d, sash and cornice offsets %.2f %.2f\n", side, lod, sash, door );
}

void frame( const Mesh& mesh, V3 offset ) {
	for ( float sign : { -1.f, 1.f } ) {
		const V3 out{ 0, sign, 0 };
		const V3 wall = offset + V3{ 2295, sign > 0 ? -742.f : 1162.f, 0 };
		assert( hits( mesh, wall + out * 80 + up * 2, out, 43 ) );
		assert( hits( mesh, wall + out * 70 + up * 155, out, 43 ) );
		assert( hits( mesh, wall + out * 95 + up * 251, out, 43 ) );
		// Each plate sits on the capital. A returned flange and both
		// end posts touch the original floor at the top of the same run.
		for ( float lateral : { -48.f, 48.f } ) {
			const V3 axis = wall + across * lateral;
			assert( hits( mesh, axis + out * 47 + up * 258, up, 43 ) );
			assert( hits( mesh, axis + out * 47 + up * 257, up, 44 ) );
			const V3 heel = axis + out * 57;
			assert( hits( mesh, heel + up * 269, up * .4f, 44 ) );
			assert( hits( mesh, heel + up * 270, up * .4f, 44 ) );
			assert( hits( mesh, axis + out * 41 + up * 511, up * .4f, 44 ) );
			const V3 bed = axis + out * 41 + up * 508;
			assert( hits( mesh, bed, up * 2.5f, 40 ) || hits( mesh, bed, up * 2.5f, 43 ) );
			const V3 web = heel + out * ( .09f * 895 );
			assert( hits( mesh, web + up * 321, across * 20, 44 ) );
			assert( !hits( mesh, web + up * 385, across * 20, 44 ) );
			assert( hits( mesh, web + up * 501, across * 20, 44 ) );
			const V3 crown = heel + out * 893;
			assert( hits( mesh, crown + up * 486, across * 20, 44 ) );
			assert( !hits( mesh, crown + up * 455, across * 20, 44 ) );
		}
	}
	unsigned seats = 0, heels = 0;
	for ( const auto& v : mesh.vertices ) {
		const V3 p = v.p.xyz - offset;
		if ( v.p.w == 43 && p.z == 0 && ( p.x == 2223 || p.x == 2367 ) && ( p.y == -744 || p.y == 1164 ) )
			++seats;
		if ( v.p.w == 44 && v.n.w == .371f && p.z == 269 ) {
			assert( p.y == -685 || p.y == 1105 );
			assert( v.c.w == 0 && v.uv.w <= -4 && v.uv.w > -5 );
			++heels;
		}
		if ( v.p.w == 47 && p.z > 202 && p.z < 490 && std::abs( p.y - 209 ) < 830 )
			assert( std::abs( p.x - 2122 ) > 22 && std::abs( p.x - 2418 ) > 22 );
	}
	assert( seats == 4 && heels == 8 );
}

void survey( V3 camera, int north, int south ) {
	City city;
	unsigned seen = 0;
	city.stream( camera, [&]( const City::Parcel& page, const Mesh& mesh ) {
		if ( page.x != 1 || ( page.y != 0 && page.y != -1 ) )
			return;
		assert( City::landUse( page.x, page.y ) == City::Use::Terrace );
		assert( page.lod == ( page.y ? south : north ) );
		const V3 offset = V3{ 5000, 0, 0 } - page.origin;
		receivingWall( mesh, offset, page.y ? 1 : -1, page.lod );
		seen |= page.y ? 1 : 2;
		if ( page.y )
			return;
		frame( mesh, offset );
		unsigned piers = 0, caps = 0;
		for ( const auto& b : city.boundaries( page ) ) {
			if ( b.centre.x != 2295 || b.half.x != 72 )
				continue;
			assert( b.matter == City::Matter::Stone && b.opticalCount );
			if ( b.half.y == 40 && b.centre.z == 110.5f ) {
				assert( b.opticalCount == ( north ? 30u : 70u ) * 3 );
				++piers;
			}
			if ( b.half.y == 47.5f && b.centre.z == 239.5f ) {
				assert( b.opticalCount == 458u * 3 );
				++caps;
			}
		}
		assert( piers == ( north < 2 ? 2u : 0u ) && caps == piers );
	} );
	assert( seen == 3 );
	if ( north >= 2 )
		return;
	for ( float side : { -1.f, 1.f } ) {
		const V3 out{ 0, side, 0 }, wall{ 7295, side > 0 ? -742.f : 1162.f, 0 };
		const V3 start = wall + out * 201;
		const auto hit = city.travel( start, wall - out * 4, 28, 170 );
		assert( simd_distance( hit, wall + out * 108 ) < .1f );
		unsigned owned = 0;
		const StaticTile tile = StaticTile::at( ( wall + out * 55 ).xy );
		city.forEachBoundary( tile, [&]( const City::Parcel& page, uint32_t, const City::Boundary& b ) {
			if ( b.centre.x == 2295 && b.half.x == 72 && b.half.y == 40 ) {
				assert( page.x == 1 && !page.y );
				++owned;
			}
		} );
		assert( owned == 1 );
	}
	for ( float y : { -600.f, -350.f, 0.f, 350.f, 1000.f } ) {
		const V3 a{ 6960, y, 0 }, b{ 7670, y, 0 };
		assert( simd_equal( city.travel( a, b, 28, 170 ), b ) );
		assert( simd_equal( city.travel( b, a, 28, 170 ), a ) );
		assert( simd_equal( city.camera( a + up * 153, b + up * 153 ), b + up * 153 ) );
	}
	assert( city.ceiling( { 7270, 209, 0 } ) == 506 );
	assert( city.shelteredAt( { 7270, 209, 915 } ) && !city.shelteredAt( { 7270, 209, 916 } ) );
	if ( simd_equal( camera, V3{} ) ) {
		unsigned ladders = 0;
		for ( const auto& site : city.supports() )
			if ( site.form == TravelSurface::Form::Ladder && simd_equal( site.origin, V3{ 3104, 2720, 384 } ) )
				++ladders;
		assert( ladders == 1 );
	}
}
} // namespace

int main() {
	survey( {}, 1, 1 );
	survey( V3{ 7500, -2500, 0 }, 1, 0 );
	survey( V3{ 7500, 2500, 0 }, 0, 1 );
	survey( V3{ 7500, 7500, 0 }, 1, 2 );
	survey( V3{ 7500, 12500, 0 }, 2, 3 );
	survey( V3{ 7500, 17500, 0 }, 3, 3 );
	Mesh far;
	City::appendSkyline( far, 1, 0 );
	frame( far, V3{ 5000, 0, 0 } );
	std::puts( "Signed receivers, pressure plates, span, route and ladder checked" );
}
