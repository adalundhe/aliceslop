// Inspect the submitted machines, including the open bar sockets. A draw
// count or a resource name cannot distinguish a pocket from a black decal.
#include "Game/City/Berth.hpp"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>

using namespace orra;
using environment::Berth;
using Use = Berth::Use;

namespace {
struct Surface {
	V3 a, b, c;
};
float first( const std::vector<Surface>& faces, V3 from, V3 dir ) {
	float entry = std::numeric_limits<float>::infinity();
	for ( const auto& tri : faces ) {
		const V3 e = tri.b - tri.a, f = tri.c - tri.a, ray = simd_cross( dir, f ), v = from - tri.a;
		const float det = simd_dot( e, ray );
		if ( std::abs( det ) < 1.e-5f )
			continue;
		const float u = simd_dot( v, ray ) / det;
		if ( u < -.0001f || u > 1.0001f )
			continue;
		const V3 q = simd_cross( v, e );
		const float w = simd_dot( dir, q ) / det;
		if ( w < -.0001f || u + w > 1.0001f )
			continue;
		const float d = simd_dot( f, q ) / det;
		if ( d > 0.f )
			entry = std::min( entry, d );
	}
	return entry;
}
bool sockets( const std::vector<Surface>& faces, float yaw ) {
	for ( int j = 0; j < 6; ++j ) {
		const float angle = yaw + j * 1.0471975512f;
		const V3 ray{ std::cos( angle ), std::sin( angle ), 0 };
		const V3 q = ray * 33.f + V3{ -ray.y, ray.x, 0 } * .7f;
		const float shoulder = first( faces, q + V3{ 0, 0, 95 }, -ray );
		const float depth = first( faces, q + V3{ 0, 0, 99.9f }, -ray ) - shoulder;
		if ( !std::isfinite( depth ) || std::abs( depth - 11.24f ) > .05f ||
			 std::abs( shoulder - 8.3f ) > .05f )
			return false;
	}
	return true;
}
void survey( int x, int y ) {
	const auto unit = Berth::at( x, y, City::reach( x, y ) );
	const bool crane = unit.use == Use::Porter;
	assert( crane || unit.use == Use::Warp );
	const V3 base{ x * City::block, y * City::block, 0 };
	const V3 anchor = base + unit.anchor;
	City city;
	for ( int lod : { 0, 1, 2, 3, 0 } ) {
		bool read = false;
		std::vector<Surface> faces;
		float high = 0;
		city.stream(
			base + V3{ 2500 + lod * City::block, 2500, 0 }, [&]( const City::Parcel& p, const Mesh& m ) {
				if ( p.x != x || p.y != y )
					return;
				read = true;
				assert( p.lod == lod );
				const V3 shift = p.origin - anchor;
				for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
					auto point = [&]( size_t j ) -> V3 {
						return m.vertices.at( m.indices.at( i + j ) ).p.xyz + shift;
					};
					auto a = point( 0 );
					// Require a real open berth where a loaded sling used to hang.
					assert( std::abs( a.x ) > 97 || std::abs( a.y - 1050 ) > 96 || a.z < 45 || a.z > 765 );
					if ( std::abs( a.x ) > 108 || a.y < -202 || a.y > ( crane ? 391 : 72 ) || a.z < 0 )
						continue;
					if ( m.vertices.at( m.indices.at( i ) ).p.w != 44 )
						continue;
					const V3 b = point( 1 ), c = point( 2 );
					assert( simd_length_squared( simd_cross( b - a, c - a ) ) > 1.e-8f );
					high = std::max( { high, a.z, b.z, c.z } );
					faces.push_back( { a, b, c } );
				}
			} );
		// A cache hit may skip the upload callback on the return journey.
		assert( read || !lod );
		if ( read ) {
			assert( high >= ( crane ? 430 : 117 ) && high <= ( crane ? 455 : 119 ) );
			if ( !crane ) {
				assert( sockets( faces, unit.yaw ) == ( lod < 2 ) );
				if ( lod < 2 ) {
					auto closed = faces;
					const V3 out{ std::cos( unit.yaw ), std::sin( unit.yaw ), 0 }, across{ -out.y, out.x, 0 };
					const V3 mid = out * 24.7f + V3{ 0, 0, 100 };
					closed.push_back( { mid + across * 10.f - V3{ 0, 0, 8 },
										mid - across * 10.f - V3{ 0, 0, 8 }, mid + V3{ 0, 0, 12 } } );
					assert( !sockets( closed, unit.yaw ) );
				}
			}
		}
		unsigned posts = 0;
		for ( const auto& p : city.parcels() )
			if ( p.x == x && p.y == y )
				for ( const auto& b : city.boundaries( p ) )
					if ( simd_equal( b.centre, unit.anchor + V3{ 0, 0, crane ? 92.f : 59.f } ) ) {
						assert( b.matter == City::Matter::Iron && b.opticalCount > 3000 &&
								b.opticalCount % 3 == 0 );
						++posts;
					}
		assert( posts == unsigned( lod < 2 ) );
		if ( lod < 2 ) {
			assert( !city.shelteredAt( base + V3{ 1210, 2650, -57 } ) );
			const auto to = anchor + V3{ 127, 0, 0 };
			assert( simd_distance( city.collide( anchor - V3{ 149, 0, 0 }, to, 28 ), to ) > 90 );
			if ( !crane ) {
				assert( city.shelteredAt( anchor + V3{ 5, 2, 109 } ) );
				assert( !city.shelteredAt( anchor + V3{ 5, 2, 119 } ) );
			}
		}
		std::printf( "Berth %d,%d level %d %s heading %.4f %zu iron faces, top %.2f cm\n", x, y, lod,
					 crane ? "Porter" : "Capstan", unit.yaw, faces.size(), high );
	}
}
} // namespace
int main() {
	int count[3]{}, off[3]{};
	bool invalid = false;
	try {
		(void)Berth::at( 0, 0, {} );
	} catch ( const std::invalid_argument& ) {
		invalid = true;
	}
	assert( invalid );
	assert( Berth::at( 2, 0, City::reach( 2, 0 ) ).use == Use::Lift );
	int line[3]{}, side[3]{};
	Use last = Use::Warp;
	for ( int x = 2; x < int( City::width * .5f / City::block ); ++x ) {
		auto r = City::reach( x, 0 );
		assert( r.right > r.left );
		const auto unit = Berth::at( x, 0, r );
		int i = int( unit.use );
		assert( unit.use != Use::Lift || last != Use::Lift );
		if ( !count[i]++ )
			line[i] = x;
		last = unit.use;
		if ( City::landUse( x, -1 ) == City::Use::Quay ) {
			auto job = Berth::at( x, -1, City::reach( x, -1 ) );
			if ( !off[int( job.use )]++ )
				side[int( job.use )] = x;
		}
	}
	std::printf( "Working waterfront. Lifts %d, small cranes %d, capstans %d. Other basins %d/%d/%d\n",
				 count[0], count[1], count[2], off[0], off[1], off[2] );
	for ( int i : { 1, 2 } ) {
		assert( count[i] > 0 && off[i] > 0 );
		survey( line[i], 0 );
		survey( side[i], -1 );
	}
}
