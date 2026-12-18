#include "Game/City/City.hpp"
#include "Game/Characters/Garments/Fittings.hpp"
#include "Game/City/WorldAddress.hpp"
#include "Game/City/WorldVariation.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
float areaUV( V2 u, V2 v ) {
	return std::abs( u.x * v.y - v.x * u.y ) * 10000.f;
}
V2 prior( const Vertex& v ) {
	if ( std::abs( v.n.z ) > .65f )
		return .01f * v.p.xy;
	return std::abs( v.n.x ) > .65f ? .01f * v.p.yz : .01f * v.p.xz;
}
void charts() {
	unsigned bad = 0, old = 0, count = 0, post = 0;
	for ( const auto& item : resources::Fittings::all ) {
		const auto& mesh = foundry::library().lookup( item );
		const bool fountain = item.uuid == resources::Fittings::WellNear.uuid ||
							  item.uuid == resources::Fittings::WellStreet.uuid;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto& a = mesh.vertices.at( mesh.indices[i] );
			if ( a.p.w == 40 || a.p.w == 45 )
				continue;
			const auto& b = mesh.vertices.at( mesh.indices[i + 1] );
			const auto& c = mesh.vertices.at( mesh.indices[i + 2] );
			const V3 n = simd_abs( simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz ) );
			float target = simd_reduce_max( n );
			const float measured = areaUV( b.uv.xy - a.uv.xy, c.uv.xy - a.uv.xy );
			assert( std::abs( measured - target ) < 1.e-3f + .001f * target );
			const float wrong = areaUV( prior( b ) - prior( a ), prior( c ) - prior( a ) );
			if ( wrong > 1.05f * simd_length( n ) || wrong < .48f * simd_length( n ) ) {
				++bad;
				if ( !fountain )
					++old;
			}
			if ( fountain )
				++post;
			++count;
		}
	}
	std::printf( "Charted %u faces, %u from the two fountain meshes. Legacy outliers %u, of which %u on "
				 "existing fittings.\n",
				 count, post, bad, old );
	assert( post && bad && old );
}
struct Sample {
	V3 foot{};
	unsigned absent = 0;
	size_t count = 0;
};
Sample check( int x, int y, int lod ) {
	City city;
	const V3 origin{ x * City::block, y * City::block, 0 };
	Sample s;
	const V3 view = origin + V3{ 2500 + lod * City::block, 2500, 0 };
	bool visited = false;
	city.stream( view, [&]( const City::Parcel& p, const Mesh& mesh ) {
		if ( p.x != x || p.y != y )
			return;
		visited = true;
		assert( p.lod == lod );
		for ( const auto& b : city.boundaries( p ) ) {
			if ( b.matter != City::Matter::Iron || b.half.x != 50 || b.half.y != 50 || b.half.z != 47 ||
				 b.centre.z != 47 )
				continue;
			assert( !s.count && !b.streetReceiver && !b.lampZ );
			s.foot = b.centre - V3{ 0, 0, 47 };
			assert( s.foot.y >= 430 && s.foot.y <= 471 && std::abs( s.foot.x - 3470 ) >= 223 &&
					std::abs( s.foot.x - 3470 ) <= 270 );
			const auto id = environment::Address::local( origin, s.foot );
			const auto key =
				Variation::at( resources::Fittings::WellNear.uuid, City::source.data.seed, id.owner, id.key );
			s.absent = environment::Upkeep::existing( key ).lost;
			const auto& source = foundry::library().lookup( lod ? resources::Fittings::WellStreet
																: resources::Fittings::WellNear );
			size_t k = b.opticalFirst;
			unsigned bright = 0, bowl = 0, patina = 0, shadow = 0;
			float top = 0, low = 999;
			for ( auto j : source.indices ) {
				const auto& src = source.vertices.at( j );
				if ( s.absent && src.uv.z == float( s.absent ) )
					continue;
				const auto& v = mesh.vertices.at( mesh.indices.at( k++ ) );
				const auto d = v.p.xyz + ( p.origin - origin ) - s.foot;
				assert( v.p.w == src.p.w && !v.c.w );
				assert( std::abs( d.z - src.p.z ) < .001f &&
						std::abs( simd_length( d.xy ) - simd_length( src.p.xy ) ) < .072f );
				assert( simd_length( d.xy ) <= 54.08f );
				top = std::max( top, d.z );
				low = std::min( low, d.z );
				if ( v.p.w == 44 ) {
					assert( v.uv.w <= -4 && v.uv.w >= -5 );
					bright += v.n.w < .42f && v.c.x > .13f;
					patina += v.c.z > v.c.x * 2;
					shadow += v.c.x < .05f;
				}
				bowl += v.p.w == 43 && d.z >= 78;
			}
			assert( k == b.opticalFirst + b.opticalCount && top == 215 && low == 0 && bright && patina &&
					shadow && bowl );
			s.count = b.opticalCount / 3;
			assert( s.count <= ( lod ? 1270u : 3900u ) );
		}
	} );
	assert( visited );
	bool required = City::landUse( x, y ) == City::Use::Chapel && lod < 2;
	assert( bool( s.count ) == required );
	if ( required ) {
		const V3 world = origin + s.foot;
		assert( !city.room( world, 28, 169 ) );
		const V3 from = world - V3{ 0, 154, 0 };
		assert( city.room( from, 28, 169 ) );
		assert( std::abs( city.collide( from, world, 28 ).y - world.y + 78 ) < .1f );
		assert( city.room( origin + V3{ 3350, 310, 0 }, 28, 169 ) );
		assert( city.shelteredAt( world + V3{ 11, 8, 72 } ) );
		assert( !city.shelteredAt( world + V3{ 11, 8, 103 } ) );
		assert( !city.shelteredAt( world + V3{ 0, -66, 72 } ) );
		std::printf( "Parish (%d,%d), LOD%d, foot %.0f %.0f, missing %u, %zu triangles.\n", x, y, lod, s.foot.x,
					 s.foot.y, s.absent, s.count );
	}
	return s;
}
} // namespace
int main() {
	charts();
	bool loss = false, whole = false;
	for ( auto [x, y] : { std::pair( 0, 0 ), std::pair( -151, 110 ), std::pair( City::choirX, City::choirY ),
						  std::pair( 149, -110 ), std::pair( 109, -60 ) } ) {
		auto fine = check( x, y, 0 );
		auto mid = check( x, y, 1 );
		assert( fine.count > mid.count && mid.count > 0 && simd_all( fine.foot == mid.foot ) &&
				fine.absent == mid.absent );
		loss |= fine.absent != 0;
		whole |= fine.absent == 0;
	}
	// Find an actual parish in each of the eight wear states using only
	// its signed address. These selections are witnesses, never input to Mason.
	std::array<bool, 9> done{};
	for ( int y = -98; y < 98; ++y )
		for ( int x = -165; x < 165; ++x ) {
			if ( City::landUse( x, y ) != City::Use::Chapel )
				continue;
			V3 origin{ x * City::block, y * City::block, 0 };
			auto draw = [&]( V3 local, unsigned slot ) {
				const auto id = environment::Address::local( origin, local, slot );
				return Variation::at( resources::Fittings::WellNear.uuid, City::source.data.seed, id.owner,
									  id.key );
			};
			const auto grant = draw( V3{ 3470, 504, 0 }, 1 );
			const float side = grant.pick( 0x524f4144, 2 ) ? 1.f : -1.f;
			const V3 foot{ 3470 + side * ( 223.f + float( grant.pick( 0x44495354, 48 ) ) ),
						   430.f + float( grant.pick( 0x53495445, 42 ) ), 0 };
			const auto missing = environment::Upkeep::existing( draw( foot, 0 ) ).lost;
			if ( !missing || done.at( missing ) )
				continue;
			for ( int level = 0; level < 2; ++level ) {
				const auto example = check( x, y, level );
				const auto& src = foundry::library().lookup( level ? resources::Fittings::WellStreet
																   : resources::Fittings::WellNear );
				assert( example.absent == missing && simd_equal( foot, example.foot ) );
				const auto removed = std::count_if( src.indices.begin(), src.indices.end(), [&]( auto j ) {
					return src.vertices.at( j ).uv.z == float( missing );
				} );
				assert( removed > 0 && example.count * 3 + removed == src.indices.size() );
			}
			done[missing] = loss = true;
		}
	assert( loss && whole && std::count( done.begin(), done.end(), true ) == 8 );
	check( 0, 0, 2 );
	check( 2, 0, 0 );
	check( -150, 110, 0 );
	std::printf( "Sample includes damage %d, intact %d. Quay, custom landmark and far controls empty.\n", loss,
				 whole );
}
