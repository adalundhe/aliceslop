// Link like MewsTest against the regular City object and current assets.
// Inspect the uploaded triangles before checking the separate world queries.
#include "Game/City/City.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
using namespace orra;
void require( bool ok, const char* message ) {
	if ( !ok ) {
		std::fprintf( stderr, "Arcade check failed: %s\n", message );
		std::exit( EXIT_FAILURE );
	}
}
bool near( float x, float y ) {
	return std::abs( x - y ) < .025f;
}

// The first downward-facing surface seen by an upward ray at the given
// plan coordinate. Skip everything below low (e.g. the hanging bell).
float underside( const Mesh& mesh, V2 xy, float low, bool removeDressing = false ) {
	float first = 50000;
	auto cross = []( V2 a, V2 b ) { return a.x * b.y - b.x * a.y; };
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		const Vertex& anchor = mesh.vertices.at( mesh.indices[i] );
		if ( removeDressing && anchor.p.w == 40 )
			continue;
		const V3 a = anchor.p.xyz;
		const V3 u = mesh.vertices.at( mesh.indices[i + 1] ).p.xyz - a;
		const V3 v = mesh.vertices.at( mesh.indices[i + 2] ).p.xyz - a;
		const float area = cross( u.xy, v.xy );
		if ( area >= -.0001f )
			continue;
		const V2 d = xy - a.xy;
		const float s = cross( d, v.xy ) / area, t = cross( u.xy, d ) / area;
		if ( s < -.00001f || t < -.00001f || s + t > 1.00001f )
			continue;
		const float z = a.z + u.z * s + v.z * t;
		if ( z > low )
			first = std::min( first, z );
	}
	return first;
}

void gallery( const Mesh& mesh, int lod ) {
	const float z = underside( mesh, V2{ 2714, 0 }, 444 );
	require( near( z, lod ? 471.f : 474.8f ), "gallery crown depth" );
	require( near( underside( mesh, V2{ 2619, 0 }, 444 ), 471 ), "gallery roll intrudes into opening" );
	require( underside( mesh, V2{ 2714, 0 }, 444, true ) > 500, "a redundant flat intrados survives" );
	// Count independent bearing faces behind each outer moulding, disjoint
	// from the intrados whose axial limits are 2613 and 2815 cm.
	int front = 0, back = 0, heads = 0;
	for ( const Vertex& v : mesh.vertices ) {
		const V3 p = v.p.xyz;
		if ( p.z < 228 || p.z > 539 || std::abs( p.y ) > 500 )
			continue;
		if ( v.p.w == 40 && std::abs( v.n.x ) > .999f ) {
			front += p.x > 2597 && p.x < 2610;
			back += p.x > 2818 && p.x < 2831;
		}
		if ( v.p.w == 44 && near( p.z, 228.f + 243.f * .66f ) && near( std::abs( p.y ), 435.f * .993f ) &&
			 ( near( p.x, 2610.f - 7.9f ) || near( p.x, 2818.f + 7.9f ) ) )
			++heads;
	}
	const int count = lod ? 6 : 22;
	require( front == 4 * count && back == 4 * count, "missing or extra gallery bearings" );
	require( heads == ( lod ? 0 : 16 ), "missing or extra spandrel heads" );
}

void crossing( const Mesh& mesh, int lod, V2 origin ) {
	auto x = [&]( float dx, float y ) { return origin + V2{ 2270.f + dx, y }; };
	for ( float bay : { -620.f, -391.f, -109.f, 173.f, 455.f, 737.f, 980.f } ) {
		const float z = underside( mesh, x( 0, bay ), 480 );
		require( lod ? near( z, 506 ) : z > 508.69f && z < 510.31f, "soffit bay missing or occluded" );
	}
	require( near( underside( mesh, x( 0, 32 ), 480 ), 506 ), "pier to soffit joint" );
	if ( !lod )
		require( underside( mesh, x( 0, 173 ), 480, true ) > 515, "old flat soffit still submitted" );
	for ( float s : { -1.f, 1.f } ) {
		const float underDrip = underside( mesh, x( s * 188, 209 ), 480 );
		require( lod < 2 ? near( underDrip, 521.f + 20.f / 7.f ) : underDrip > 540, "drip return" );
	}
}

void bellStreet() {
	City city;
	for ( int pass : { 0, 1 } ) {
		int pages = 0;
		city.stream( V3{ 2500.f + 5000.f * pass, 0, 0 }, [&]( const City::Parcel& page, const Mesh& mesh ) {
			if ( page.y != 0 || ( page.x != 0 && page.x != 1 ) )
				return;
			++pages;
			require( page.lod == std::abs( page.x - pass ), "street detail transition" );
			if ( page.x == 0 ) {
				gallery( mesh, page.lod );
				return;
			}
			crossing( mesh, page.lod, V2{} );
			int count = 0;
			for ( const auto& boundary : city.boundaries( page ) )
				if ( simd_equal( boundary.centre, V3{ 2270, 209, 522 } ) ) {
					++count;
					require( simd_equal( boundary.half, V3{ 183, 1070, 16 } ) &&
								 boundary.matter == City::Matter::Stone,
							 "changed slab contact" );
				}
			require( count == 1, "missing or duplicate crossing contact" );
		} );
		require( pages == 2, "required parcel not rebuilt" );
		const V3 west{ 2714, 0, 0 }, east{ 7270, 209, 0 }, up{ 0, 0, 1 };
		require( city.ceiling( east ) == 506 && city.ceiling( west ) > 440 && city.ceiling( west ) < 471,
				 "structural headroom" );
		require( city.shelteredAt( west + up * 580.f ) && !city.shelteredAt( west + up * 581.f ) &&
					 city.shelteredAt( east + up * 915.f ) && !city.shelteredAt( east + up * 916.f ),
				 "weather cap changed" );
		int lamps = 0;
		for ( const auto& lamp : city.lights )
			lamps += simd_equal( lamp.xyz, V3{ 2499, -551, 229 } ) && near( lamp.w, 1.07f );
		require( lamps == 1, "threshold lamp disappeared or doubled" );
		for ( float mid : { 2714.f, 7270.f } )
			for ( float side : { -350.f, 0.f, 350.f } ) {
				const V3 a{ mid - 230.f, side, 0 }, b{ mid + 230.f, side, 0 };
				const V3 from = a + up * 153.f, to = b + up * 153.f;
				require( simd_equal( city.camera( from, to ), to ), "boom blocked" );
				require( simd_equal( city.collide( a, b, 28 ), b ) && simd_equal( city.collide( b, a, 28 ), a ),
						 "blocked crossing" );
				require( city.floor( a ) == 0 && city.floor( b ) == 0, "street discontinuity" );
			}
	}
	Mesh far;
	City::appendSkyline( far, 1, 0 );
	crossing( far, 3, V2{ 5000, 0 } );
}

void court( int x, int y, float lane ) {
	City city;
	const V3 base{ City::block * x, City::block * y, 0 };
	for ( int lod : { 0, 1 } ) {
		bool seen = false;
		city.stream( base + V3{ 2500.f + 5000.f * lod, 2500, 0 },
					 [&]( const City::Parcel& page, const Mesh& mesh ) {
						 if ( page.x != x || page.y != y )
							 return;
						 seen = true;
						 const V2 p = base.xy - page.origin.xy + V2{ 686, lane };
						 require( near( underside( mesh, p, 250 ), lod ? 394.f : 395.8f ), "court arch depth" );
					 } );
		require( seen, "court not uploaded" );
		require( city.shelteredAt( base + V3{ 1220, lane, 153 } ), "rain under house" );
	}
}
} // namespace

int main() {
	bellStreet();
	court( 0, 1, 2620 );
	court( -1, -2, 2680 );
	std::puts( "Arcade meshes, crossing supports, shelter, lamp and court returns verified." );
}
