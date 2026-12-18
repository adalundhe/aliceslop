#include "Game/City/City.hpp"
#include <map>
#include <set>
#include <cassert>
#include <cstdio>
using namespace orra;
int main() {
	City city;
	using Source = City::Source;
	std::map<uint32_t, City::Outlet> seen;
	std::array<int, 4> counts{};
	unsigned repeated = 0;
	for ( V3 position : { V3{}, V3{ 5000, 2500, 0 }, V3{ 12500, 2517, 0 }, V3{ 550500, -299000, 0 },
						  V3{ -12700, -7850, 0 }, V3{ -999980, 749980, 0 }, V3{}, V3{ 12950, 2517, 0 } } ) {
		assert( city.stream( position, [&]( const City::Parcel& p, const Mesh& mesh ) {
			for ( const auto& port : city.outlets( p ) ) {
				assert( p.lod < 2 && port.id && port.radiusCm > 0 );
				// A marker must come with a real rim or cast grate at its outlet plane.
				float distance = INFINITY;
				for ( const auto& v : mesh.vertices )
					if ( std::abs( v.p.z - port.centre.z ) < .1f &&
						 ( v.p.w == 44 || v.p.w == 42 || v.p.w == 43 ) )
						distance = std::min( distance, simd_distance( v.p.xy, port.centre.xy ) );
				if ( port.source != Source::Brazier )
					assert( distance >= port.radiusCm - .15f && distance <= port.radiusCm * 2 + 12 );
			}
		} ) );
		std::set<uint32_t> ids;
		std::array<int, 4> local{};
		for ( const auto& p : city.parcels() ) {
			for ( auto port : city.outlets( p ) ) {
				assert( p.lod < 2 && ids.insert( port.id ).second );
				assert( ( port.id - 1 ) / 128 == unsigned( ( p.y + 150 ) * 400 + p.x + 200 ) );
				port.centre += p.origin;
				auto [it, created] = seen.emplace( port.id, port );
				if ( !created ) {
					++repeated;
					assert( simd_equal( it->second.centre, port.centre ) );
					assert( it->second.radiusCm == port.radiusCm && it->second.source == port.source );
				}
				local.at( size_t( port.source ) )++;
				counts.at( size_t( port.source ) )++;
			}
		}
		std::printf( "outlets at %.0f %.0f hearth %d boiler %d drain %d brazier %d\n", position.x, position.y,
					 local[0], local[1], local[2], local[3] );
		if ( position.x == 12500 ) {
			assert( city.climate( { 11210, 2650, -57 } ).sheltered );
			assert( city.climate( { 11725, 3000, -57 } ).sheltered );
			assert( !city.climate( { 11760, 2517, -57 } ).sheltered );
			assert( city.climate( { 12318, 3567, 150 } ).sheltered );
			// Between the existing deck and the new loft lip at y=3520.
			assert( city.climate( { 12318, 3540, 150 } ).sheltered );
			assert( !city.climate( { 12318, 3510, 150 } ).sheltered );
		}
		if ( position.x == 550500 )
			assert( city.climate( { 551500, -297960, 150 } ).sheltered );
	}
	assert( counts[0] && counts[1] && counts[2] && repeated > 40 );
}
