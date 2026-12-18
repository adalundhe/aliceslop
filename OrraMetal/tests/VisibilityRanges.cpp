// From the project root, under Tools/serial-unreal.py:
// xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror -IOrraMetal
//     OrraMetal/tests/VisibilityRanges.cpp OrraMetal/City.cpp -o /tmp/orra-visibility
#include "Game/City/City.hpp"
#include "Game/Visibility/RenderTiles.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
// A common outcode is sufficient for rejection. A triangle outside a
// frustum corner can fail two different planes on different vertices.
// Test such cases against the actual homogeneous polygon below.
unsigned outside( V4 p ) {
	return ( p.x < -p.w ) | ( p.x > p.w ) << 1 | ( p.y < -p.w ) << 2 | ( p.y > p.w ) << 3 | ( p.z < 0.f ) << 4 |
		   ( p.z > p.w ) << 5;
}
M4 perspective( V3 eye, V3 target, float scale, float near, float far, float aspect ) {
	const auto f = simd_normalize( target - eye );
	const auto r = simd_normalize( simd_cross( V3{ 0, 0, 1 }, f ) );
	const auto u = simd_cross( f, r );
	auto row = [&]( V3 v ) { return simd_make_float4( v, -simd_dot( v, eye ) ); };
	auto z = row( f ) * ( -near / ( far - near ) );
	z.w += near * far / ( far - near );
	return simd_transpose( simd_matrix( row( r ) * scale + .00043f * row( f ),
										row( u ) * aspect * scale - .00061f * row( f ), z, row( f ) ) );
}
M4 moon( V3 receiver, float extent ) {
	const auto f = simd_normalize( V3{ .43f, .28f, .85f } );
	const auto r = simd_normalize( simd_cross( V3{ 0, 0, 1 }, -f ) );
	const auto u = simd_cross( -f, r );
	auto row = [&]( V3 v ) { return simd_make_float4( v, -simd_dot( v, receiver ) ) * ( 2.f / extent ); };
	return simd_transpose( simd_matrix( row( r ), row( u ),
										simd_make_float4( f, 3600.f - simd_dot( f, receiver ) ) / 8400.f,
										V4{ 0, 0, 0, 1 } ) );
}
// Sutherland-Hodgman on the submitted clip coordinates. This tests even
// zero-area edge contacts. The production code only tests run bounds.
bool clippedAway( const std::array<V4, 3>& v ) {
	using D = simd_double4;
	std::array<D, 12> points{}, next{};
	for ( size_t i = 0; i < 3; ++i )
		points[i] = simd_make_double4( v[i].x, v[i].y, v[i].z, v[i].w );
	size_t count = 3;
	constexpr D planes[] = { { 1., 0., 0., 1. },  { -1., 0., 0., 1. }, { 0., 1., 0., 1. },
							 { 0., -1., 0., 1. }, { 0., 0., 1., 0. },  { 0., 0., -1., 1. } };
	for ( D plane : planes ) {
		D last = points[count - 1];
		double a = simd_dot( last, plane );
		size_t n = 0;
		for ( size_t i = 0; i < count; ++i ) {
			D p = points[i];
			const double b = simd_dot( p, plane );
			if ( ( a < 0 && b > 0 ) || ( a > 0 && b < 0 ) )
				next.at( n++ ) = last + ( p - last ) * ( a / ( a - b ) );
			if ( b >= 0. )
				next.at( n++ ) = p;
			last = p;
			a = b;
		}
		if ( !n )
			return true;
		points.swap( next );
		count = n;
	}
	return false;
}
struct Counts {
	size_t corner = 0;
	size_t total = 0, before = 0, after = 0, draws = 0;
	void verify( const Mesh& mesh, const RenderTiles& ranges, M4 clip, V3 shift, bool coarse ) {
		const uint32_t n = uint32_t( mesh.indices.size() );
		total += n / 3;
		Visibility volume( clip );
		uint32_t cursor = 0, calls = 0;
		auto skip = [&]( uint32_t stop ) {
			assert( cursor <= stop && stop <= n && stop % 3 == 0 );
			for ( ; cursor < stop; cursor += 3 ) {
				unsigned rejected = 63;
				std::array<V4, 3> clipSpace{};
				for ( unsigned j = 0; j < 3; ++j ) {
					const V3 p = mesh.vertices.at( mesh.indices.at( cursor + j ) ).p.xyz + shift;
					clipSpace[j] = simd_mul( clip, simd_make_float4( p, 1.f ) );
					rejected &= outside( clipSpace[j] );
				}
				if ( !rejected ) {
					++corner;
					if ( !clippedAway( clipSpace ) ) {
						for ( auto p : clipSpace )
							fprintf( stderr, "Live corner at index %u (%.9g, %.9g, %.9g, %.9g)\n", cursor, p.x,
									 p.y, p.z, p.w );
						assert( false );
					}
				}
			}
		};
		if ( coarse ) {
			before += n / 3;
			ranges.submit( volume, shift, false, n, [&]( uint32_t start, uint32_t length ) {
				skip( start );
				assert( length && length % 3 == 0 && length <= n - cursor );
				cursor += length;
				after += length / 3;
				++calls;
			} );
		}
		skip( n );
		assert( calls <= RenderTiles::maxDraws );
		draws += calls;
		calls = 0;
		ranges.submit( volume, shift, true, n, [&]( uint32_t start, uint32_t length ) {
			assert( start == 0 && length == n );
			++calls;
		} );
		assert( calls == unsigned( n != 0 ) );
	}
};
void synthetic() {
	// No common outside plane. The first misses the top-right corner,
	// the second slices it, and the third touches only the corner.
	const V4 a{ 2, .1f, .5f, 1 }, b{ .1f, 2, .5f, 1 };
	assert( clippedAway( { a, b, V4{ 2, 2, .5f, 1 } } ) );
	assert( !clippedAway( { a, b, V4{ 0, 0, .5f, 1 } } ) );
	assert( !clippedAway( { V4{ 2, 0, .5f, 1 }, V4{ 0, 2, .5f, 1 }, V4{ 2, 2, .5f, 1 } } ) );
	RenderTiles ranges;
	Counts empty, interleaved, translated, retained;
	Mesh mesh;
	ranges.build( mesh, {} );
	auto identity = matrix_identity_float4x4;
	empty.verify( mesh, ranges, identity, {}, true );
	assert( !empty.draws );
	for ( V3 p : { V3{ -4, -4, .5f }, V3{ 4, -4, .5f }, V3{ 0, 4, .5f }, V3{ 6, 6, .5f }, V3{ 10, 6, .5f },
				   V3{ 8, 10, .5f } } )
		mesh.vertices.push_back( { simd_make_float4( p, 40.f ), {}, {}, {} } );
	for ( uint32_t run = 0; run < 10; ++run ) {
		for ( int k = 0; k < 128; ++k )
			mesh.indices.insert( mesh.indices.end(), { 0, 1, 2 } );
		for ( uint32_t k = 0; k < 128 * ( 4 + run ); ++k )
			mesh.indices.insert( mesh.indices.end(), { 3, 4, 5 } );
	}
	mesh.indices.insert( mesh.indices.end(), { 0, 1, 2 } );
	ranges.build( mesh, {} );
	interleaved.verify( mesh, ranges, identity, {}, true );
	assert( interleaved.draws == RenderTiles::maxDraws );
	assert( interleaved.before - interleaved.after == 128 * ( 11 + 12 + 13 ) );
	translated.verify( mesh, ranges, identity, V3{ -8, -8, 0 }, true );
	assert( translated.after && translated.after != interleaved.after );
	retained.verify( mesh, ranges, moon( {}, 500.f ), {}, true );
	assert( retained.after == retained.total && retained.draws == 1 );
	// A stale or partially loaded mesh may never consume the old bounds.
	try {
		ranges.submit( Visibility( identity ), {}, false, 3, []( auto, auto ) {} );
		assert( false );
	} catch ( const std::logic_error& ) {
	}
	mesh.indices.pop_back();
	try {
		ranges.build( mesh, {} );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	mesh.indices.push_back( 42 );
	try {
		ranges.build( mesh, {} );
		assert( false );
	} catch ( const std::out_of_range& ) {
	}
	mesh.indices.back() = 2;
	mesh.vertices.front().p.z = std::numeric_limits<float>::infinity();
	try {
		ranges.build( mesh, {} );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
}
void district( V3 origin, V3 local ) {
	City city;
	const V3 eye = local + V3{ -280, 55, 197 }, aim = local + V3{ 0, 0, 149 };
	const M4 views[] = {
		perspective( eye, aim, 1.54f, 2.f, 100000.f, 16.f / 9.f ),
		perspective( eye, aim, 6.5f, 2.f, 100000.f, 16.f / 9.f ),
		perspective( aim, eye, 1.6f, 2.f, 100000.f, 16.f / 9.f ),
		perspective( local + V3{ 385, -470, 291 }, aim, .96f, 52.f, 2800.f, 1.f ),
		perspective( local + V3{ 1340, 1158, 702 }, aim, WindowScale, WindowNearCm, WindowFarCm, 1.f ),
		moon( aim, 5600.f ),
		moon( aim, 144.f ) };
	Counts checks[std::size( views )]{};
	city.stream( origin + local, [&]( const City::Parcel& p, const Mesh& mesh ) {
		RenderTiles ranges;
		ranges.build( mesh, p.origin );
		const V3 shift = p.origin - origin;
		for ( size_t i = 0; i < std::size( views ); ++i ) {
			const bool coarse = Visibility( views[i] ).intersects( p.low + shift, p.high + shift );
			checks[i].verify( mesh, ranges, views[i], shift, coarse );
		}
	} );
	printf( "District (%.0f, %.0f, %.0f) triangles before/after, draws\n", origin.x, origin.y, local.z );
	for ( const auto& c : checks ) {
		assert( c.total > 0 && c.after && c.after <= c.before );
		printf( "  %zu/%zu, %zu draws, %zu corner rejections\n", c.before, c.after, c.draws, c.corner );
	}
	assert( checks[0].after < checks[0].before && checks[6].after < checks[6].before );
}
} // namespace

int main() {
	synthetic();
	district( {}, {} );
	district( V3{ 2500, 0, 0 }, V3{ -1249, 720, -512 } );
	district( V3{ -750000, 550000, 0 }, {} );
	district( V3{ 750000, -550000, 0 }, V3{ -390, 10, 0 } );
}
