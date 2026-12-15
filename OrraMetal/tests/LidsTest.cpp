#include "Nell.hpp"
#include "LashGroom.hpp"
#include "FacialSurface.hpp"
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <algorithm>
#include <cmath>
using namespace orra;
int main() {
	Nell nell;
	nell.load();
	auto frames = nell.prepareEyes();
	assert( frames.size() == 960 && listeningKey( 960 ) == 0.f );
	for ( unsigned side = 0; side < 2; ++side ) {
		float min = 100, max = -100, high = 0, step = 0;
		int releases = 0;
		bool closed = false;
		for ( unsigned i = 0; i < frames.size(); ++i ) {
			auto& axis = frames[i].axis[side];
			auto* rows = frames[i].rotation[side];
			auto matrix = simd_matrix( rows[0].xyz, rows[1].xyz, rows[2].xyz );
			assert( std::abs( simd_determinant( matrix ) - 1.f ) < 1e-5f );
			if ( i % 120 == 0 )
				printf( "tick %d eye%d axis %.4f %.4f %.4f\n", i, side, axis.x, axis.y, axis.z );
			assert( axis.x > .85f && std::abs( simd_length( axis ) - 1 ) < 1.e-5f );
			V4 f = frames[i].film[side];
			min = std::min( min, float( f.z ) );
			max = std::max( max, float( f.z ) );
			high = std::max( high, float( f.x ) );
			assert( f.x >= 0 && f.x <= 1 && f.y >= 0 && f.y <= 2 );
			if ( f.z < 1.5f ) {
				if ( !closed )
					printf( "eye %d seal %d, %.3f mm\n", side, i, f.z );
				closed = true;
				assert( f.x == 0 );
			}
			if ( closed && f.z >= 2.f ) {
				closed = false;
				releases++;
				printf( "eye %d opens %d, %.3f mm\n", side, i, f.z );
			}
			for ( unsigned j = side * 2; j < side * 2 + 2; ++j )
				for ( unsigned k = 0; k < 41; ++k ) {
					auto p = frames[i].line[j][k];
					if ( k )
						assert( p.y > frames[i].line[j][k - 1].y );
					auto prev = frames[( i + 959 ) % 960].line[j][k];
					assert( std::isfinite( simd_length( p ) ) && p.x > 5 && p.x < 11 );
					step = std::max( step, simd_length( p - prev ) * 10.f );
				}
		}
		printf( "eye %d %.3f to %.3f mm, film %.3f peak, max step %.3f mm\n", side, min, max, high, step );
		fflush( stdout );
		assert( releases == 2 && high > .95f && step < 2.05f );
	}
	assert( nell.lashes.size() == 162 );
	unsigned side[2][2]{};
	for ( const auto& lash : nell.lashes ) {
		auto centre = [&]( int i ) {
			V3 c{};
			for ( auto site : lash.row[i] ) {
				const auto& v = nell.mesh.vertices.at( site );
				assert( v.p.w == 14 && v.c.w == -2 );
				c += .25f * v.p.xyz;
			}
			return c;
		};
		V3 p = centre( 0 ), q = centre( 4 );
		++side[p.y < 0][q.z > p.z];
		assert( simd_distance( p, nell.mesh.vertices[lash.row[0][0]].p.xyz ) > .008f );
		assert( simd_distance( q, nell.mesh.vertices[lash.row[4][0]].p.xyz ) < .0016f );
	}
	for ( auto& count : side )
		assert( count[0] == 27 && count[1] == 54 );
	const auto seed = dressLashes( nell ), repeated = dressLashes( nell );
	assert( seed.size() == 404 && seed.size() == repeated.size() );
	unsigned direct = 0, high = 0;
	for ( unsigned i = 0; i < seed.size(); ++i ) {
		const auto& s = seed[i];
		assert( s.guide == repeated[i].guide && s.adjacent == repeated[i].adjacent &&
				simd_equal( s.style, repeated[i].style ) );
		auto patch = [&]( unsigned which ) {
			const auto& shaft = nell.lashes.at( which );
			auto a = nell.mesh.vertices.at( shaft.row[0][0] ).p;
			auto b = nell.mesh.vertices.at( shaft.row[4][0] ).p;
			return 2 * ( a.y < 0 ) + ( a.z < b.z );
		};
		assert( patch( s.guide ) == patch( s.adjacent ) && s.width > .4f && s.width <= 1.f );
		assert( s.leader == repeated[i].leader && s.gathering == repeated[i].gathering );
		assert( patch( s.guide ) == patch( s.leader ) && s.gathering >= 0 && s.gathering < 1 );
		assert( std::isfinite( s.spread ) && std::abs( s.spread ) < .31f && std::isfinite( s.lift ) );
		high += patch( s.guide ) & 1;
		direct += s.guide == s.adjacent;
	}
	assert( direct == 162 && high == 252 );
	const auto pins = mountBrows( nell.mesh );
	assert( pins.size() == 13680 );
	unsigned inner = 0, outer = 0;
	for ( auto pin : pins ) {
		const auto& v = nell.mesh.vertices.at( pin.site );
		assert( v.p.w == 14 && v.c.w >= 0 );
		auto a = nell.mesh.vertices.at( pin.a ).p.xyz, b = nell.mesh.vertices.at( pin.b ).p.xyz,
			 c = nell.mesh.vertices.at( pin.c ).p.xyz;
		auto axis = simd_normalize( V3{ v.p.x, v.p.y, 0.f } );
		auto rest = a + pin.seat.x * ( b - a ) + pin.seat.y * ( c - a ) + pin.seat.z * axis;
		assert( simd_distance( rest, v.p.xyz ) < .00004f );
		if ( pin.seat.w == 0 )
			++inner;
		if ( pin.seat.w > .40f )
			++outer;
	}
	assert( inner && outer );
	// Removing a single complete tuft site must fail binding even
	// though every other facial chart and every lash remains present.
	V4 missing = nell.mesh.vertices[pins.front().site].p;
	std::vector<unsigned> lost;
	for ( auto pin : pins )
		if ( simd_equal( nell.mesh.vertices[pin.site].p, missing ) ) {
			nell.mesh.vertices[pin.site].c.w = -2;
			lost.push_back( pin.site );
		}
	bool failed = false;
	try {
		(void)mountBrows( nell.mesh );
	} catch ( const std::runtime_error& err ) {
		failed = std::string( err.what() ).find( "Incomplete brow shafts" ) != std::string::npos;
	}
	assert( failed );
	for ( auto site : lost )
		nell.mesh.vertices[site].c.w = 0;
	unsigned rims = 0;
	for ( size_t i = 0; i < nell.mesh.indices.size(); i += 3 ) {
		int count = 0;
		for ( int j = 0; j < 3; j++ )
			if ( nell.mesh.vertices[nell.mesh.indices[i + j]].p.w == 15 )
				count++;
		assert( count == 0 || count == 3 );
		rims += count == 3;
	}
	printf( "Lower margins %u triangles\n", rims );
	assert( rims >= 960 && rims <= 984 );
	// Disable just one whole shaft while keeping the adjacent
	// waterlines, eyes and brows intact.
	for ( auto& v : nell.mesh.vertices )
		if ( v.p.w == 15 )
			v.p.w = 14;
	for ( auto row : nell.lashes.front().row )
		for ( int k = 0; k < 4; ++k ) {
			auto p = nell.mesh.vertices[row[k]].p;
			for ( auto& v : nell.mesh.vertices )
				if ( simd_equal( v.p, p ) )
					v.p.w = 0;
		}
	try {
		nell.prepareEyes();
		assert( false );
	} catch ( const std::runtime_error& error ) {
		assert( std::string( error.what() ).find( "lash" ) != std::string::npos );
	}
}
