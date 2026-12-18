// Compare exact CPU membership with a full walk of the public renderer
// inputs. No texture sampling, precomputed expected atlas or live save.
#include "Game/City/City.hpp"
#include <cassert>
#include <cstdio>

using namespace orra;
namespace {
bool exhaustive( const City& city, V3 p ) {
	bool result = p.z < City::shelterFloorCm;
	city.forEachShelter(
		[&]( V2 low, V2 high, float z, float radius ) {
			const float x = p.x - std::clamp( p.x, low.x, high.x );
			const float y = p.y - std::clamp( p.y, low.y, high.y );
			const float d2 = x * x + y * y;
			if ( p.z < z && ( d2 == 0.f || d2 < radius * radius ) )
				result = true;
		},
		[&]( V3 origin, V2 u, V2 v, V2 rise, bool triangle ) {
			const V3 d = p - origin;
			const float x = simd_dot( d.xy, u ), y = simd_dot( d.xy, v );
			if ( x >= 0 && x <= 1 && y >= 0 && y <= 1 && ( !triangle || x + y <= 1 ) &&
				 d.z < simd_dot( V2{ x, y }, rise ) )
				result = true;
		} );
	return result;
}

struct Samples {
	int inside = 0, outside = 0, triangles = 0, quads = 0;
	bool check( const City& city, V3 p ) {
		const bool expected = exhaustive( city, p );
		const auto local = city.climate( p ), open = city.climate( p, false );
		if ( local.sheltered != expected )
			std::fprintf( stderr, "Cover at %.5f %.5f %.5f, expected %d\n", p.x, p.y, p.z, int( expected ) );
		assert( local.sheltered == expected && !open.sheltered );
		assert( local.precipitation() == ( expected ? 0.f : open.precipitation() ) );
		assert( local.wetness == ( expected ? 0.f : open.wetness ) );
		if ( expected )
			++inside;
		else
			++outside;
		return expected;
	}

	void window( City& city, V3 centre ) {
		city.stream( centre );
		const int before = inside;
		// Both sides of exact world tile edges, including negative tiles.
		const float x = std::floor( centre.x / 512.f ) * 512.f;
		const float y = std::floor( centre.y / 512.f ) * 512.f;
		for ( int j = -18; j <= 18; j += 2 )
			for ( int i = -18; i <= 18; i += 2 )
				for ( float edge : { -.125f, 0.f, .125f } )
					check( city, { x + i * 512.f + edge, y + j * 512.f - edge, 0 } );

		// Bound the number of probe locations on large imported meshes.
		// The independent search at every selected point still visits all
		// entries, including coincident panels and the remote Bell gate.
		int walls = 0, tris = 0, planes = 0;
		city.forEachShelter(
			[&]( V2 low, V2 high, float z, float radius ) {
				if ( ++walls > 96 )
					return;
				const V2 mid = ( low + high ) * .5f;
				for ( float eps : { -.125f, 0.f, .125f } ) {
					check( city, { mid.x, mid.y, z + eps } );
					check( city, { low.x - radius + eps, mid.y, z - 1 } );
					check( city, { high.x + radius - eps, mid.y, z - 1 } );
				}
				for ( float f : { .5f, .875f } )
					check( city, { high.x + radius * f, high.y + radius * f, z - 1 } );
			},
			[&]( V3 origin, V2 u, V2 v, V2 rise, bool triangle ) {
				int& count = triangle ? tris : planes;
				if ( ++count > 96 )
					return;
				const float det = u.x * v.y - u.y * v.x;
				assert( det != 0 );
				const V2 a = V2{ v.y, -v.x } / det, b = V2{ -u.y, u.x } / det;
				// (1,1) is the missing corner for triangles. Sample the
				// diagonal, an interior point and both sides of each plane.
				for ( V2 st : { V2{}, V2{ 1, 0 }, V2{ 0, 1 }, V2{ 1, 1 }, V2{ .5f, .5f }, V2{ .25f, .25f } } ) {
					const V2 p = origin.xy + st.x * a + st.y * b;
					const float z = origin.z + simd_dot( st, rise );
					for ( float eps : { -.125f, 0.f, .125f } )
						check( city, { p.x, p.y, z + eps } );
				}
			} );
		assert( inside > before && walls > 1 );
		triangles += tris;
		quads += planes;
	}
};
} // namespace

int main() {
	City city;
	Samples samples;
	const V3 gate{ -880, 0, 0 }, nave{ 1500, 2500, 0 };
	assert( !samples.check( city, gate ) && !samples.check( city, {} ) );
	assert( !samples.check( city, { 0, 0, City::shelterFloorCm } ) );
	assert( samples.check( city, { 0, 0, City::shelterFloorCm - .125f } ) );
	samples.window( city, {} );
	assert( !samples.check( city, {} ) && samples.check( city, gate ) && samples.check( city, nave ) );
	assert( !city.climate( {} ).precipitation() );
	assert( !city.stream( {} ) );
	city.sky = weather::Sky::at( 193, true );
	assert( city.climate( {} ).rain > .99f );
	assert( !samples.check( city, { 2490, 7620, 0 } ) && samples.check( city, { 1220, 7620, 0 } ) );
	samples.window( city, { -2500, -2500, 0 } );
	assert( !samples.check( city, { -2550, -7320, 0 } ) );
	samples.window( city, { 150 * City::block, -110 * City::block, 0 } );
	assert( !samples.check( city, nave ) && samples.check( city, gate ) );
	assert( samples.check( city, { -1093, -465, 457.875f } ) );
	assert( !samples.check( city, { -1093, -465, 458 } ) );
	assert( !samples.check( city, { -1093.125f, -465, 0 } ) );
	assert( !samples.check( city, gate + V3{ 32768, -32768, 0 } ) );
	assert( samples.triangles > 0 && samples.quads > 0 );
	for ( float x : { -City::width * .5f, City::width * .5f } )
		for ( float y : { -City::depth * .5f, City::depth * .5f } ) {
			samples.window( city, { x, y, 0 } );
			assert( !samples.check( city, nave ) );
			assert( !samples.check( city, { x * 1.5f, y * 1.5f, 0 } ) );
		}
	city.stream( {} );
	assert( samples.check( city, nave ) && !samples.check( city, {} ) );
	assert( samples.outside > 0 && samples.inside > 0 );
	std::printf( "Shelter probes %d covered, %d exposed, %d triangles, %d quads across windows\n",
				 samples.inside, samples.outside, samples.triangles, samples.quads );
}
