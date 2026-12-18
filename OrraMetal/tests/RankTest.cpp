#include "Game/City/City.hpp"
#include "Resources/Generated/Cabinet.hpp"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <bit>
#include <array>
#include <utility>
#include <cmath>
#include <set>
using namespace orra;
namespace {
constexpr V3 centre{ 2530, 4760, 0 };
// Face witness in the final uploaded mesh. Both actual doors admit a
// horizontal ray above the floor. An adjacent post remains opaque.
struct Sight {
	unsigned panes = 0, triangles = 0, rims = 0, pitches = 0;
	std::array<unsigned, 3> hit{};
	uint32_t hue = 0;
	void project( V3 a, V3 b, V3 c, unsigned axis, float cross, float high, int lane ) {
		auto eval = [&]( V3 v ) { return V2{ v[1 - axis] - cross, v.z - high }; };
		auto side = []( V2 v, V2 w ) { return v.x * w.y - v.y * w.x; };
		float i = side( eval( b ), eval( c ) ), j = side( eval( c ), eval( a ) ),
			  k = side( eval( a ), eval( b ) );
		const float det = i + j + k;
		if ( std::abs( det ) < .0001f || i * det < -.01f || j * det < -.01f || k * det < -.01f )
			return;
		const float depth = ( i * a[axis] + j * b[axis] + k * c[axis] ) / det;
		if ( depth > 0.f && depth < ( axis == 1 ? 154.f : 400.f ) )
			++hit.at( lane );
	}
	void inspect( const Mesh& mesh, V3 offset, int lod ) {
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto& v = mesh.vertices.at( mesh.indices[i] );
			const V3 a = v.p.xyz + offset, b = mesh.vertices.at( mesh.indices[i + 1] ).p.xyz + offset,
					 c = mesh.vertices.at( mesh.indices[i + 2] ).p.xyz + offset;
			if ( std::abs( a.x ) > 404.f || std::abs( a.y ) > 193.f || a.z < 1.f || a.z > 436.f )
				continue;
			++triangles;
			if ( v.p.w == 45 )
				++panes;
			if ( v.p.w == 47 )
				hue = ( hue ^ std::bit_cast<uint32_t>( v.c.y ) ) * 16777619u;
			if ( v.p.w == 46 && a.z >= 265 && v.n.z > .7f )
				++pitches;
			if ( v.p.w == 44 && a.z == 435 && b.z == 435 && c.z == 435 ) {
				for ( const auto point : { a, b, c } ) {
					const float r = simd_distance( point.xy, V2{ -312, -171 } );
					assert( r >= 6.9f && r <= 12.1f );
				}
				++rims;
			}
			project( a, b, c, 1, 102, 151, 0 );
			project( a, b, c, 0, 12, 166, 1 );
			project( a, b, c, 0, 96, 121, 2 );
		}
		printf( " lod%d %u faces, %u glazing, %u rim, %u pitches, crossings %u/%u/%u\n", lod, triangles, panes,
				rims, pitches, hit[0], hit[1], hit[2] );
		assert( !hit[0] && !hit[1] && hit[2] );
		assert( panes > 0 && pitches == 12 && rims == ( lod < 2 ? 24u : 16u ) );
	}
};
uint32_t proof( int x, int y ) {
	assert( City::cabRank( x, y ) );
	const V3 base{ x * City::block, y * City::block, 0 }, c = base + centre;
	City city;
	printf( "Stand %d %d\n", x, y );
	std::set<uint32_t> outlets;
	uint32_t hue = 0;
	// CanStand is defined only for the currently active 25 m cell.
	// The same doors also have to clear the approach while the adjacent
	// parcel is resident as a lower detail level.
	City entered;
	entered.stream( c );
	for ( int lod : { 0, 1, 2, 3 } ) {
		Sight frame;
		if ( lod == 3 ) {
			Mesh model;
			City::appendSkyline( model, x, y );
			frame.inspect( model, -c, lod );
			continue;
		}
		bool found = false;
		city.stream( base + V3{ 2500 + lod * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& m ) {
						 if ( p.x != x || p.y != y )
							 return;
						 found = true;
						 assert( p.lod == lod );
						 frame.inspect( m, p.origin - c, lod );
					 } );
		assert( found );
		if ( !lod )
			hue = frame.hue;
		for ( const auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			int fire = 0, edges = 0;
			for ( const auto& v : city.outlets( p ) ) {
				if ( simd_distance( p.origin + v.centre, c + V3{ -312, -171, 435 } ) > .1f )
					continue;
				assert( v.radiusCm == 7 && v.source == City::Source::Hearth );
				assert( !city.shelteredAt( p.origin + v.centre + V3{ 0, 0, 1 } ) );
				++fire;
				outlets.insert( v.id );
			}
			std::array<float, 2> collected{};
			std::array<V2, 2> centroid{};
			uint32_t slots = 0;
			for ( const auto& drip : city.drips( p ) ) {
				const auto key = ( drip.id - 1 ) % 256;
				if ( key < 160 || key >= 168 )
					continue;
				unsigned sign = key & 1;
				assert( !( slots & ( 1u << ( key - 160 ) ) ) );
				slots |= 1u << ( key - 160 );
				const float span = key < 162 || ( key >= 164 && key < 166 ) ? 321.f : 144.f;
				const float length = key < 162 || ( key >= 164 && key < 166 ) ? 148.f
									 : key >= 166							  ? 55.f
																			  : 93.f;
				assert( std::abs( drip.areaM2 - .0001f * span * length ) < .001f );
				assert( std::abs( simd_length( drip.spanCm ) - span ) < .01f );
				assert( drip.top.z == ( key >= 166 ? 437.f : 265.f ) );
				assert( std::abs( drip.uphill.z - ( key >= 166 ? 37.f : length * 104.f / 148.f ) ) < .005f );
				const V3 relative = drip.rainCm + p.origin - c;
				assert( std::abs( relative.x ) < 393 && std::abs( relative.y ) < 148 );
				assert( city.climate( p.origin + drip.rainCm + V3{ 0, 0, 1 } ).sheltered == false );
				collected[sign] += drip.areaM2;
				centroid[sign] += drip.areaM2 * relative.xy;
				++edges;
			}
			assert( fire == ( lod < 2 ? 1 : 0 ) && edges == 8 * fire );
			if ( fire ) {
				assert( slots == 255u );
				for ( unsigned side : { 0u, 1u } ) {
					assert( std::abs( collected[side] - 11.6328f ) < .005f );
					assert( simd_distance( centroid[side] / collected[side], V2{ 0, side ? 74.f : -74.f } ) <
							.07f );
				}
			}
		}
		if ( lod == 2 )
			continue;
		const auto seat = c + V3{ 104, 0, 0 }, approach = seat + V3{ 0, 265, 0 }, gate = c + V3{ 480, 0, 0 };
		for ( const auto& [start, end] : { std::pair{ approach, seat }, std::pair{ seat, gate } } ) {
			for ( int step = 0; step <= 32; ++step ) {
				const auto pos = start + ( end - start ) * ( step / 32.f );
				const bool onGrade = city.floor( pos ) == 0;
				const bool room = city.room( pos, 28, 170 );
				const bool active = entered.canStand( pos );
				if ( !onGrade || !room || !active )
					std::printf( "At %.3f %.3f lod%d local grade%u space%u standing%u\n", pos.x, pos.y, lod,
								 onGrade, room, active );
				assert( onGrade && room && active );
			}
			assert( simd_equal( city.travel( start, end, 28, 170 ), end ) );
			assert( simd_equal( city.travel( end, start, 28, 170 ), start ) );
		}
		assert( !city.room( c + V3{ 0, -78, 0 }, 28, 170 ) );
		assert( !city.room( c + V3{ -364, 0, 0 }, 28, 170 ) );
		assert( city.shelteredAt( c + V3{ 0, 0, 161 } ) );
		assert( city.shelteredAt( c + V3{ 224, 74, 316.5f } ) );
		assert( !city.shelteredAt( c + V3{ 224, 74, 317.5f } ) );
		assert( !city.shelteredAt( approach + V3{ 0, 0, 161 } ) );
		assert( !city.shelteredAt( gate + V3{ 0, 0, 161 } ) );
	}
	assert( outlets.size() == 1 );
	return hue;
}
} // namespace
int main() {
	unsigned stands = 0, extent = 0;
	int otherX = 0, otherY = 0;
	for ( int y = -150; y < 150; ++y )
		for ( int x = -200; x < 200; ++x ) {
			if ( !City::cabRank( x, y ) )
				continue;
			assert( City::landUse( x, y ) == City::Use::Terrace );
			++stands;
			const auto north = City::landUse( x, y + 1 );
			if ( north == City::Use::Quay )
				++extent;
			else {
				assert( north == City::Use::Chapel );
				if ( !otherX && x < 0 && x > -170 && y > -120 && y < -15 ) {
					otherX = x;
					otherY = y;
				}
			}
		}
	printf( "All 300 square kilometres, %u working stands of which %u serve the water\n", stands, extent );
	assert( otherX && stands >= 10 && stands < 160 && extent );
	assert( !City::cabRank( -201, 0 ) && !City::cabRank( 0, 0 ) && !City::cabRank( 2, 0 ) );
	assert( proof( 2, -1 ) != proof( otherX, otherY ) );
}
