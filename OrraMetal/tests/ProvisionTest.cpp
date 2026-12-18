// Link with City.o. The flower display is checked separately in BotanyTest.
#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>

using namespace orra;

namespace {
using Point = std::array<float, 3>;
struct Case {
	unsigned wood = 0, pins = 0;
	unsigned paper[2]{};
	std::set<Point> contacts[2], drips;
	bool complete( bool near ) const {
		if ( wood != ( near ? 504u : 190u ) || drips.empty() )
			return false;
		for ( int i = 0; i < 2; ++i )
			if ( paper[i] != ( near ? 60u : 20u ) || contacts[i].size() != ( near ? 14u : 6u ) )
				return false;
		return true;
	}
	void read( const Mesh& m, float x ) {
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			const auto& first = m.vertices.at( m.indices[i] );
			const V3 p = first.p.xyz;
			if ( std::abs( p.x - x ) > 154.1f )
				continue;
			const bool board = first.p.w == 47 && p.y > -462.4f && p.y < -457 && p.z > 1 && p.z <= 61.5f;
			const bool iron = first.p.w == 44 && p.y > -461 && p.y < -459 && p.z > 44 && p.z < 47;
			const bool shelf = p.z >= 77 && p.z <= 80.5f && p.y > -518 && p.y < -474.5f;
			const bool ground = p.z >= 0 && p.z <= 3.5f && p.y > -458 && p.y < -443;
			const bool waste = first.p.w == 40 && first.n.w == .58f && ( shelf || ground );
			if ( !( board || iron || waste ) )
				continue;
			const auto& b = m.vertices.at( m.indices[i + 1] );
			const auto& c = m.vertices.at( m.indices[i + 2] );
			const V3 n = simd_cross( b.p.xyz - p, c.p.xyz - p );
			assert( simd_length_squared( n ) > 1.e-8f );
			wood += board;
			pins += iron;
			if ( waste ) {
				++paper[shelf];
				assert( n.z > 0 && ( p.z != b.p.z || p.z != c.p.z ) );
			}
			for ( unsigned j = 0; j < 3; ++j ) {
				const auto& v = m.vertices.at( m.indices[i + j] );
				assert( std::isfinite( simd_reduce_add( v.p + v.n + v.c + v.uv ) ) );
				assert( std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
				assert( v.p.w == first.p.w && !v.c.w && v.uv.w == ( board ? 10.f : 0.f ) );
				assert( std::abs( v.p.x - x ) <= 154.1f );
				if ( board ) {
					assert( v.p.y >= -462.31f && v.p.y < -457.3f && v.p.z > 1 && v.p.z <= 61.5f );
					if ( v.n.w > .79f && v.p.z == 50.5f && v.c.y < .04f )
						drips.insert( { v.p.x, v.p.y, v.p.z } );
				}
				if ( !waste )
					continue;
				const float z = shelf ? 77.f : 0.f;
				assert( v.p.z >= z && v.p.z <= z + 3.5f );
				if ( shelf ) {
					assert( v.p.y > -518 && v.p.y < -474.5f );
					for ( float u : { -92.f, -8.f, 76.f } )
						assert( simd_distance( v.p.xy, V2{ x + u, -492 } ) > 12 );
				} else
					assert( v.p.y > -458 && v.p.y < -443 );
				if ( v.p.z == z )
					contacts[shelf].insert( { v.p.x, v.p.y, v.p.z } );
			}
		}
	}
};
} // namespace

int main() {
	City city;
	Case previous[2];
	for ( int detail : { 0, 1, 2 } ) {
		bool seen = false;
		city.stream( V3{ 2500 + 5000.f * detail, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
			if ( p.x || p.y )
				return;
			assert( !seen && p.lod == detail );
			seen = true;
			unsigned count = 0;
			for ( int i = 0; i < 2; ++i ) {
				Case bay;
				bay.read( m, 1104 + i * 352 );
				if ( detail == 2 ) {
					assert( !bay.wood && !bay.pins && !bay.paper[0] && !bay.paper[1] );
					continue;
				}
				assert( bay.complete( !detail ) );
				assert( bay.drips.size() == ( i ? 2u : 3u ) );
				assert( bay.pins == ( detail ? 0u : 6u * bay.drips.size() ) );
				count += bay.wood + bay.pins + bay.paper[0] + bay.paper[1];
				if ( !detail )
					previous[i] = bay;
				else {
					assert( bay.drips == previous[i].drips );
					for ( int level = 0; level < 2; ++level )
						for ( const auto& point : bay.contacts[level] )
							assert( previous[i].contacts[level].contains( point ) );
				}
				bay.contacts[0].erase( bay.contacts[0].begin() );
				assert( !bay.complete( !detail ) );
			}
			std::printf( "Painted stall riser and sweepings, level %d, %u triangles\n", detail, count );
		} );
		assert( seen );
	}
}
