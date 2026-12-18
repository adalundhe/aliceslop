// Inspect the published city mesh and contacts. No private builder calls.
#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
struct Audit {
	unsigned near = 0, mid = 0, far = 0;
	std::array<V3, 8> bell{};
	unsigned visits = 0;

	void inspect( const City& city, const City::Parcel& page, const Mesh& mesh ) {
		const auto& v = mesh.vertices;
		const V3 offset = page.origin - V3{ page.x * City::block, page.y * City::block, 0 };
		auto local = [&]( size_t i ) -> V3 { return v.at( i ).p.xyz + offset; };
		// The dark 133 cm continuous invert under the water and both kerbs
		// follows the five closure faces. Each reach ends at its water upload.
		struct Reach {
			size_t first, end;
			bool alongX;
		};
		std::array<Reach, 4> reaches{};
		unsigned count = 0;
		for ( size_t i = 0; i < v.size(); ++i ) {
			if ( v[i].p.w != 41 || v[i].p.z != -1024 || v[i].n.w != .249f )
				continue;
			assert( i >= 20 && i + 3 < v.size() );
			size_t end = i + 4;
			while ( end < v.size() && v[end].p.w != 48 )
				++end;
			assert( end < v.size() && v[end].uv.w == .1f );
			const auto d = local( i + 2 ) - local( i );
			const bool x = std::abs( d.x ) > 1000;
			assert( std::abs( x ? d.y : d.x ) == 133 );
			reaches.at( count++ ) = { i - 20, end, x };
			i = end;
		}
		if ( page.lod > 1 ) {
			assert( !count );
			++far;
			return;
		}
		assert( count == 4 );
		const bool close = page.lod == 0;
		const bool home = !page.x && !page.y;
		unsigned points = 0, ends = 0, sockets = 0, polished = 0;
		for ( const auto& reach : reaches ) {
			for ( size_t i = reach.first; i < reach.end; ++i ) {
				const auto& a = v[i];
				const V3 p = local( i );
				const float side = reach.alongX ? p.y - 2500 : p.x - 3660;
				const float s = std::abs( side ), z = p.z + 1024;
				assert( std::abs( simd_length( a.n.xyz ) - 1 ) < .001f && a.c.w == 0 );
				assert( std::isfinite( simd_reduce_add( a.p + a.c + a.n + a.uv ) ) );
				if ( a.p.w == 41 ) {
					assert( ( z == 0 || z == -32 ) && s <= 240 && a.uv.w == 0 );
					polished += a.n.w == .185f;
				} else if ( a.p.w == 40 ) {
					assert( s >= 59.5f && s <= 66.5f && z >= 0 && z <= 3.201f );
					if ( a.n.w == .613f && ( i - reach.first ) % 4 == 0 ) {
						if ( home ) {
							if ( !visits )
								bell.at( ends ) = a.c.xyz;
							else
								assert( simd_all( bell.at( ends ) == a.c.xyz ) );
						}
						++ends;
					}
				} else {
					assert( close && a.p.w == 44 && s >= 207 && s <= 223 && z >= 139 && z <= 155 );
					assert( !( reach.alongX && p.x <= 3420 && side < 0 ) );
					if ( a.n.w == .273f ) {
						assert( a.uv.w <= -4 && a.uv.w >= -5 );
						++sockets;
					}
				}
				++points;
			}
		}
		assert( ends == 8 && polished == 32 && sockets == ( close ? 624u : 0u ) );
		unsigned triangles = 0;
		double area = 0;
		size_t index = 0;
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			const auto* t = &mesh.indices[i];
			while ( index < count && t[0] >= reaches[index].end )
				++index;
			if ( index == count )
				break;
			const auto& reach = reaches[index];
			if ( t[0] < reach.first )
				continue;
			for ( int j : { 1, 2 } )
				assert( t[j] >= reach.first && t[j] < reach.end );
			const auto& a = v[t[0]];
			const auto& b = v[t[1]];
			const auto& c = v[t[2]];
			const V3 n = simd_cross( b.p.xyz - a.p.xyz, c.p.xyz - a.p.xyz );
			assert( simd_dot( n, a.n.xyz + b.n.xyz + c.n.xyz ) > .001f );
			if ( a.p.w == 41 && a.n.z > .99f )
				area += .5 * n.z;
			++triangles;
		}
		assert( triangles == ( close ? 1488u : 748u ) && points == 2 * triangles );
		assert( std::abs( area - 9040. * 480. ) < 5. );
		unsigned beds = 0, water = 0;
		for ( const auto& bound : city.boundaries( page ) ) {
			if ( bound.centre.z == -1040 && bound.half.z == 16 ) {
				assert( bound.matter == City::Matter::Stone && !bound.streetReceiver );
				assert( bound.half.x == 240 || bound.half.y == 240 );
				++beds;
			}
			if ( bound.matter == City::Matter::Water && bound.centre.z < -900 ) {
				assert( std::abs( bound.centre.z + bound.half.z + 1023.9f ) < .001f );
				assert( bound.half.z == .05f );
				++water;
			}
		}
		assert( beds == 4 && water == 5 );
		visits += home;
		close ? ++near : ++mid;
	}
};
} // namespace

int main() {
	City city;
	Audit audit;
	auto stream = [&]( V3 eye ) {
		city.stream( eye, [&]( const City::Parcel& p, const Mesh& mesh ) { audit.inspect( city, p, mesh ); } );
	};
	auto walk = [&]( V3 a, V3 b ) {
		assert( city.floor( a ) == -1024 && city.floor( b ) == -1024 );
		assert( city.climate( a ).sheltered && city.climate( b ).sheltered );
		assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .1f );
		assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .1f );
	};
	stream( V3{} );
	walk( V3{ 2300, 2150, -1024 }, V3{ 2300, 2650, -1024 } );
	walk( V3{ 2300, 2500, -1024 }, V3{ 4550, 2500, -1024 } );
	for ( float s : { -150.f, 150.f } ) {
		walk( V3{ 1850, 2500 + s, -1024 }, V3{ 3150, 2500 + s, -1024 } );
		walk( V3{ 3660 + s, 2870, -1024 }, V3{ 3660 + s, 4380, -1024 } );
	}
	assert( city.exposure( V3{ 2519, 2561, -1024 } ).immersion > 0 );
	assert( city.exposure( V3{ 2519, 2562, -1024 } ).immersion == 0 );
	stream( V3{ 7500, 2500, -1024 } );
	stream( V3{ -994500, -744900, -1024 } );
	stream( V3{} );
	assert( audit.near && audit.mid && audit.far && audit.visits >= 3 );
	std::printf( "Interceptor pages near %u mid %u far %u, Bell submissions %u\n", audit.near, audit.mid,
				 audit.far, audit.visits );
}
