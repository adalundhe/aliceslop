#include "Game/Characters/Nell/Nell.hpp"
#include "Game/Characters/Nell/LashGroom.hpp"
#include "Game/Characters/Nell/FineGroom.hpp"
#include "Game/Characters/Nell/FacialSurface.hpp"
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include <algorithm>
#include <cmath>
using namespace orra;
// Two bundles crossing one pixel should keep their distinct reflection
// directions. Test against the directions before projection; rotating or
// reversing the pair cannot change the weight of either bundle.
static void crossingControl() {
	auto tension = []( V3 d, V3 H ) {
		const float c = simd_dot( simd_normalize( d ), H ) / .086f;
		return std::exp( -.5f * c * c );
	};
	size_t checks = 0, split = 0;
	float drift = 0.f, worst = 0.f;
	for ( int i = 0; i < 19; i++ ) {
		const auto m = simd_matrix3x3( simd_quaternion( .331f * i, simd_normalize( V3{ 2, 3, -.4f } ) ) );
		const V3 x = simd_mul( m, V3{ 1, 0, 0 } ), y = simd_mul( m, V3{ 0, 1, 0 } );
		for ( float fraction : { 0.f, .03f, .125f, .35f, .5f, .65f, .875f, .97f, 1.f } ) {
			for ( int deg = 0; deg <= 180; deg += 3 ) {
				const float rad = deg * .01745329252f;
				const V3 a = x, b = std::cos( rad ) * x + std::sin( rad ) * y;
				const float wa = ( 1.f - fraction ) * .863f, wb = fraction * .995f;
				const V3 axis = wa * a + wb * b;
				const V3 d = wa * a * a + wb * b * b;
				auto parts = []( V3 v ) -> V3 { return v.xxy * v.yzz; };
				auto q = keratin::crossing( axis, simd_make_float4( d, wa + wb ),
											wa * parts( a ) + wb * parts( b ) );
				assert( q.blend >= 0.f && q.blend <= 1.f );
				assert( simd_length( q.first ) <= 1.00001f && simd_length( q.second ) <= 1.00001f );
				V3 combined = q.first + ( q.second - q.first ) * q.blend;
				const float l = simd_distance( combined, axis );
				assert( std::isfinite( l ) && l < .000002f );
				drift = std::max( drift, l );
				const float spread = 1.f - simd_length_squared( axis / ( wa + wb ) );
				if ( spread < .002f )
					assert( q.blend == 0.f );
				if ( spread > .020f ) {
					assert( q.blend > 0.f );
					for ( auto h : { x, y, simd_normalize( x + y ) } ) {
						const float match = ( wa * tension( a, h ) + wb * tension( b, h ) ) / ( wa + wb );
						const float observed =
							( 1.f - q.blend ) * tension( q.first, h ) + q.blend * tension( q.second, h );
						float error = std::abs( match - observed );
						assert( error < .0002f );
						worst = std::max( worst, error );
					}
					++split;
				}
				++checks;
			}
		}
	}
	const V3 zero = {};
	// No stable second axis on a three-dimensional or planar isotropic sample.
	assert( keratin::crossing( zero, V4{}, zero ).blend == 0.f );
	assert( keratin::crossing( zero, V4{ .5f, .5f, 0, 1 }, zero ).blend == 0.f );
	assert( keratin::crossing( zero, V4{ .333333f, .333333f, .333333f, 1 }, zero ).blend == 0.f );
	printf( "Crossing strands %zu cohorts, %zu distinct pairs, mean drift %.8f, lobe error %.8f\n", checks,
			split, drift, worst );
}

int main() {
	crossingControl();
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
	const auto brow = grooming::eyebrows( nell.mesh );
	const auto ring = grooming::browRings();
	unsigned tails[2]{}, bridge[2]{}, core[2]{};
	for ( const auto& h : brow ) {
		V3 first = {}, tip = {};
		for ( unsigned c = 0; c < 4; c++ ) {
			first += nell.mesh.vertices.at( h.cut[0][c] ).p.xyz * .25f;
			tip += nell.mesh.vertices.at( h.cut[3][c] ).p.xyz * .25f;
		}
		const float y = std::abs( first.y );
		auto side = first.y > 0.f;
		float length = simd_distance( first, tip ) * h.wave.w;
		assert( std::isfinite( length ) && length > .05f && h.dye.w > 0.f );
		if ( y > 4.8f ) {
			assert( h.wave.w < .82f );
			++tails[side];
		}
		if ( y < 1.6f )
			++bridge[side];
		if ( y > 2.f && y < 3.5f ) {
			assert( h.dye.w >= .50f );
			++core[side];
		}
	}
	for ( unsigned i = 0; i < 2; i++ )
		assert( tails[i] && bridge[i] && core[i] );
	assert( brow.size() == 570 && ring.size() == 576 );
	assert( *std::max_element( ring.begin(), ring.end() ) == 103 );
	const auto down = grooming::CheekDown::sample( nell.mesh );
	const auto same = grooming::CheekDown::sample( nell.mesh );
	const auto light = grooming::CheekDown::sample( nell.mesh, 43.f );
	assert( down.size() == same.size() && !down.empty() && light.size() < .61 * down.size() &&
			light.size() > .38 * down.size() );
	unsigned regions[4]{};
	for ( unsigned i = 0; i < down.size(); i++ ) {
		const auto h = down[i], other = same[i];
		assert( h.a == other.a && h.b == other.b && h.c == other.c && simd_equal( h.seat, other.seat ) &&
				simd_equal( h.rake, other.rake ) );
		const auto& A = nell.mesh.vertices.at( h.a );
		const auto& B = nell.mesh.vertices.at( h.b );
		const auto& C = nell.mesh.vertices.at( h.c );
		assert( A.p.w == 11 && B.p.w == 11 && C.p.w == 11 && h.seat.x >= 0.f && h.seat.y >= 0.f &&
				h.seat.x + h.seat.y <= 1.f );
		V3 p = A.p.xyz + h.seat.x * ( B.p.xyz - A.p.xyz ) + h.seat.y * ( C.p.xyz - A.p.xyz );
		assert( grooming::CheekDown::distribution( p ) > 0.f &&
				std::abs( simd_length( h.basis ) - 1.f ) < .0001f );
		assert( h.radius > 0.f && h.radius < .001f && h.seat.z > .004f && h.seat.z < .04f );
		++regions[2 * ( p.y < 0 ) + ( p.z < 149.5f )];
	}
	printf( "Fitted eyebrows %zu shafts, %zu triangles. Vellus %zu cheek %u/%u jaw %u/%u, half density %zu.\n",
			brow.size(), brow.size() * ring.size() / 3, down.size(), regions[0], regions[2], regions[1],
			regions[3], light.size() );
	for ( auto n : regions )
		assert( n > 160 );
	for ( const auto& fibre : brow ) {
		for ( const auto& r : fibre.cut )
			for ( auto id : r )
				assert( nell.mesh.vertices.at( id ).p.w == 14 );
		assert( fibre.wave.x > 0 && fibre.dye.w > 0 );
	}
	bool noSkin = false;
	try {
		(void)grooming::CheekDown::sample( Mesh{} );
	} catch ( const std::runtime_error& ) {
		noSkin = true;
	}
	assert( noSkin );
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
	bool noBrow = false;
	try {
		(void)grooming::eyebrows( nell.mesh );
	} catch ( const std::runtime_error& ) {
		noBrow = true;
	}
	assert( noBrow );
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
