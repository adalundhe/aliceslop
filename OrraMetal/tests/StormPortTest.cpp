#include "Game/Environment/StormRelief.hpp"
#include <cassert>
#include <cstdio>
#include <set>
using namespace orra;
using S = environment::StormRelief;
namespace {
void check( City& city, int x, int y, std::set<uint32_t>& ids, unsigned& yes, unsigned& no ) {
	const V3 low{ x * City::block, y * City::block, 0 };
	const bool served = S::present( x, y, City::reach( x, y ) );
	uint32_t id = 0;
	for ( int lod : { 0, 1, 2, 0 } ) {
		city.stream( low + V3{ 2500, 2500 + lod * City::block, 0 } );
		bool seen = false;
		for ( const auto& p : city.parcels() ) {
			if ( p.x != x || p.y != y )
				continue;
			assert( !seen && p.lod == lod );
			seen = true;
			auto* port = city.stormPort( p );
			assert( bool( port ) == ( served && lod < 2 ) );
			static_assert( sizeof( City::Boundary ) == 64 && alignof( City::Boundary ) == 16 );
			unsigned registered = 0;
			for ( const auto& b : city.boundaries( p ) )
				if ( b.streetGrate ) {
					++registered;
					assert( port && b.matter == City::Matter::Iron && !b.streetReceiver );
					assert( b.opticalCount > 0 && b.opticalFirst % 3 == 0 && b.opticalCount % 3 == 0 );
					assert( simd_distance( b.centre, S::grate + V3{ 0, 0, -.79f } ) < .0001f );
					assert( simd_distance( b.half, V3{ 46, 24, 1.51f } ) < .0001f );
				}
			assert( registered == unsigned( port != nullptr ) );
			unsigned gates = 0;
			for ( const auto& e : city.waterEdges( p ) ) {
				if ( uint32_t( e.owner ) != S::member )
					continue;
				assert( port && e.material == City::Matter::Iron );
				assert( simd_equal( e.intoWater, S::toward.xy ) );
				const V3 shift = p.origin - low;
				assert( simd_equal( e.a + shift, S::seat - V3{ 40, 0, 0 } ) );
				assert( simd_equal( e.b + shift, S::seat + V3{ 40, 0, 0 } ) );
				assert( simd_equal( e.topA.xy, e.a.xy ) && simd_equal( e.topB.xy, e.b.xy ) );
				assert( e.topA.z == S::crown && e.topB.z == S::crown );
				++gates;
			}
			assert( gates == unsigned( port != nullptr ) );
			if ( !port ) {
				++no;
				continue;
			}
			++yes;
			if ( !id ) {
				id = port->portId;
				assert( ids.insert( id ).second );
			}
			assert( id == port->portId );
			auto b = city.boundaries( p );
			assert( port->runBoundary != port->waterBoundary && port->runBoundary < b.size() &&
					port->waterBoundary < b.size() );
			auto water = [&]( uint32_t raw, V3 floor, float depth ) {
				const auto& box = b[raw];
				assert( box.matter == City::Matter::Water );
				assert( simd_all( simd_abs( box.centre.xy - floor.xy ) < box.half.xy ) );
				assert( std::abs( ( box.centre.z - box.half.z ) - floor.z ) < .0003f );
				assert( std::abs( 2 * box.half.z - depth ) < .0003f );
			};
			water( port->runBoundary, S::run, .1f );
			water( port->waterBoundary, V3{ 3660, 3303, -257 }, 200 );
			int found = 0;
			for ( auto& q : city.outlets( p ) )
				if ( q.id == id ) {
					assert( q.source == City::Source::Drain && q.radiusCm == 2 && q.inlet );
					assert( q.inlet.base == &resources::StreetGrate::TwinBank );
					assert( simd_equal( q.inlet.axis, V2{ 1, 0 } ) );
					const V3 local = p.origin + q.centre - low;
					assert( simd_distance( local, S::grate + V3{ 0, 11, .72f } ) < .01f );
					assert( simd_distance( local.xy + q.inlet.centreOffsetCm, S::grate.xy ) < .01f );
					++found;
				}
			assert( found == 1 );
			// Slice each actual aperture. Intact under and over returns are
			// required. No fictitious stone can continue through its bore.
			const auto sealed = [&]( float x, float z ) {
				const V3 point{ S::seat.x + x, S::seat.y + 1, z };
				for ( auto& q : b )
					if ( q.matter == City::Matter::Stone && simd_all( simd_abs( q.centre - point ) < q.half ) )
						return true;
				return false;
			};
			for ( float dx : { -39.f, -20.f, 0.f, 20.f, 39.f } ) {
				assert( sealed( dx, S::seat.z - .125f ) );
				assert( sealed( dx, S::crown + .125f ) );
				for ( float z : { S::seat.z + .125f, -57.f, S::crown - .125f } )
					assert( !sealed( dx, z ) );
			}
			assert( sealed( -40.125f, -57.f ) && sealed( 40.125f, -57.f ) );
			std::printf( "Relief %d,%d lod%d vent %u run %u basin %u\n", x, y, lod, id, port->runBoundary,
						 port->waterBoundary );
		}
		assert( seen );
	}
}
} // namespace
int main() {
	std::set<uint32_t> ids;
	unsigned yes = 0, no = 0;
	City city;
	for ( V2 p : { V2{ 2, 0 }, V2{ 3, 0 }, V2{ 7, -2 }, V2{ 3, 2 }, V2{ 0, 0 }, V2{ 102, 0 } } )
		check( city, int( p.x ), int( p.y ), ids, yes, no );
	assert( yes >= 9 && no >= 7 && ids.size() >= 3 );
	assert( S::lip.z < S::entry.z && S::approach.z > S::entry.z && S::crest.z > S::entry.z );
	assert( S::toe.z > S::run.z && S::toe.z < S::run.z + 300 && S::seat.z < City::Reach::datumCm );
	std::printf( "%zu stable station IDs, %u fronts, %u negatives. Signed link checked.\n", ids.size(), yes,
				 no );
}
