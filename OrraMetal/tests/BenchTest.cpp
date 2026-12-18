#include "Game/City/City.hpp"
#include "Game/Environment/Bench.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace orra;
namespace {
using B = environment::Bench;
struct Stats {
	size_t triangles{}, samples{}, crossed{}, dips{}, ends{};
	float worst{}, low = 10, high = -10;
};
void verify( const Mesh& mesh, V3 shift, V3 lot, Stats& summary ) {
	// Read only actual rendered kerb triangles. The invert is the
	// stationary paved support underneath the raised glazed arris.
	struct Triangle {
		V3 a, b, c;
	};
	std::vector<Triangle> rim;
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const auto& first = mesh.vertices.at( mesh.indices[i] );
		if ( first.p.w != 40 || first.p.z < B::floorCm - .001f || first.p.z > B::floorCm + 3.201f )
			continue;
		auto point = [&]( int j ) { return mesh.vertices.at( mesh.indices[i + j] ).p.xyz + shift; };
		auto a = point( 0 ), b = point( 1 ), c = point( 2 );
		if ( simd_cross( b - a, c - a ).z < .0001f )
			continue;
		const auto p = ( a + b + c ) / 3.f;
		const float dx = std::abs( p.x - B::junction.x ), dy = std::abs( p.y - B::junction.y );
		const auto edge = []( float d ) { return d >= 59.49f && d <= 66.51f; };
		if ( !( ( edge( dx ) && dy > 240 ) || ( edge( dy ) && dx > 240 ) ) )
			continue;
		rim.push_back( { a, b, c } );
	}
	assert( rim.size() == 49 * 2 * 3 * 2 );
	summary.triangles += rim.size();
	for ( const auto& r : B::runs )
		for ( float side : { -1.f, 1.f } ) {
			auto bench = B::at( lot, r, side );
			assert( bench.startCm() == r.startCm && bench.endCm() == r.endCm );
			bool refused = false;
			try {
				(void)bench.atCm( r.startCm == 0 ? r.endCm + 1 : r.startCm - 1 );
			} catch ( const std::out_of_range& ) {
				refused = true;
			}
			assert( refused );
			const int n = bench.stones();
			unsigned faces = 0;
			for ( auto& tri : rim ) {
				auto mid = ( tri.a + tri.b + tri.c ) / 3.f;
				float axis = r.alongX ? mid.x : mid.y;
				float across = side * ( ( r.alongX ? mid.y : mid.x ) - r.midCm );
				if ( !( r.contains( axis ) && across > 59 && across < 67 ) )
					continue;
				++faces;
				// Include both sides of the sloping diagonal. A linear
				// interpolation of the two end crests will not pass this.
				for ( auto weights : { V3{ .11f, .74f, .15f }, V3{ .81f, .07f, .12f }, V3{ .16f, .04f, .80f },
									   V3{ .28f, .32f, .40f } } ) {
					auto point = tri.a + ( tri.b - tri.a ) * weights.y + ( tri.c - tri.a ) * weights.z;
					float t = r.alongX ? point.x : point.y;
					float q = side * ( ( r.alongX ? point.y : point.x ) - r.midCm );
					auto cut = bench.atCm( t );
					const auto z = cut.heightCm( q );
					const float error = std::abs( z - ( point.z - B::floorCm ) );
					summary.worst = std::max( summary.worst, error );
					assert( std::isfinite( z ) && error < .0025f );
					++summary.samples;
				}
			}
			assert( faces == unsigned( 6 * n ) );
			for ( int i = 0; i <= n; i++ ) {
				const auto row = bench.section( i );
				auto cut = bench.atCm( row[1].x );
				assert( cut.crestCm >= 2.69999f && cut.crestCm <= 3.20001f );
				summary.low = std::min( summary.low, cut.crestCm );
				summary.high = std::max( summary.high, cut.crestCm );
				summary.dips += cut.crestCm < 2.71f;
				if ( i == 0 || i == n ) {
					++summary.ends;
					assert( std::abs( cut.crestCm - 3.2f ) < .0001f );
				}
				assert( cut.heightCm( 0 ) == 0 && cut.heightCm( 240 ) == 0 );
				assert( cut.areaCm2( 0. ) == 0 && cut.areaCm2( -1. ) == 0 );
				assert( std::abs( cut.areaCm2( .1, 0, 59.5 ) - 5.95 ) < 1e-8 );
				assert( std::abs( cut.areaCm2( 4., 66.5 ) - 694. ) < 1e-7 );
				const auto below = cut.areaCm2( 3.25 );
				assert( std::abs( cut.areaCm2( 3.75 ) - below - 120. ) < 1e-6 );
				// Numerical quadrature as an independent area witness.
				for ( double h : { .1, 1.67, 2.7, 3.21, 8. } ) {
					double q = 0;
					constexpr int divs = 700;
					for ( int j = 0; j < divs; j++ ) {
						const double w = 59.5 + .01 * ( j + .5 );
						q += std::max( 0., h - cut.heightCm( float( w ) ) ) * .01;
					}
					assert( std::abs( q - cut.areaCm2( h, 59.5, 66.5 ) ) < .00022 );
					++summary.crossed;
				}
			}
		}
}
} // namespace
int main() {
	Stats s;
	for ( auto tile : { V2{ 0, 0 }, V2{ 2, 0 }, V2{ -71, 48 }, V2{ 199, -147 }, V2{ -199, 137 } } ) {
		const V3 lot{ tile.x * City::block, tile.y * City::block, 0 };
		for ( int lod : { 0, 1 } ) {
			City c;
			bool seen = false;
			const float away = tile.y > 120 ? -1.f : 1.f;
			c.stream( lot + V3{ 2500, 2500 + away * lod * City::block, 0 },
					  [&]( const City::Parcel& p, const Mesh& m ) {
						  if ( p.x != tile.x || p.y != tile.y )
							  return;
						  assert( !seen && p.lod == lod );
						  verify( m, p.origin - lot, lot, s );
						  seen = true;
					  } );
			assert( seen );
		}
	}
	std::printf( "Urban benches %zu triangles, %zu sampled points, %.8f cm peak, %zu independent areas, %zu "
				 "ends, %zu low crest stations, range %.6f to %.6f cm.\n",
				 s.triangles, s.samples, s.worst, s.crossed, s.ends, s.dips, s.low, s.high );
	assert( s.dips > 0 && s.ends == 160 && s.triangles == 5880 && s.samples == 23520 && s.crossed == 5300 );
}
