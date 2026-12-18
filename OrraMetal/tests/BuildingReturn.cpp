#include "Game/City/City.hpp"
#include <array>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <set>
using namespace orra;

// Check submitted geometry, including the distant shell, independently of
// whether a receiver is close enough to start a transmission query.
static void survey( const City::Parcel& page, const Mesh& mesh ) {
	const bool link = page.x == 1;
	const int range = page.lod;
	const V2 centre = link ? V2{ 2270, 209 } : V2{ 2500, 3990 };
	const V2 radius = link ? V2{ 191, 1070 } : V2{ 1700, 431.5 };
	unsigned roof = 0, soffit = 0, corners = 0;
	std::set<int> glazed, lit;
	for ( const auto& v : mesh.vertices ) {
		const V3 local = v.p.xyz;
		const V2 d = simd_abs( local.xy - centre );
		if ( v.p.w == 46 && simd_all( d == radius ) && v.n.z > .99f ) {
			if ( link )
				assert( local.z == 915.5f );
			else
				assert( local.z >= 837.5f && local.z <= 1163.5f );
			++roof;
		}
		// At the closest level each edge of the recessed soffit shares
		// the corner with its neighbour. Verify the original clearance
		// at all four corners as well as the material of each return.
		if ( link && simd_all( d == V2{ 183, 1070 } ) && local.z == 506 && v.n.z < -.90f ) {
			assert( v.p.w == ( range == 0 ? 40 : 43 ) );
			corners |= 1u << ( ( local.x > centre.x ) + 2 * ( local.y > centre.y ) );
			++soffit;
		}
		if ( v.p.w != 45 || v.uv.z > -65536.f )
			continue;
		int k = -int( v.uv.z );
		if ( ( k & 255 ) != 0 || ( ( k >> 8 ) & 255 ) != 0 )
			continue;
		int key = 0;
		if ( link ) {
			if ( d.x != 150 || local.z != 592 || std::abs( v.n.x ) < .99f )
				continue;
			key = int( local.y ) + ( ( local.x > centre.x ) ? 5000 : 0 );
		} else {
			if ( local.y != 3581 || local.z != 371 || v.n.y > -.99f )
				continue;
			key = int( local.x );
		}
		assert( glazed.insert( key ).second );
		if ( v.c.w > .5f )
			lit.insert( key );
	}
	std::printf( "Parcel %d,%d lod%d top %u soffit %u apertures %zu lit %zu\n", page.x, page.y, page.lod, roof,
				 soffit, glazed.size(), lit.size() );
	assert( roof == 4 );
	if ( link )
		assert( corners == 15 && soffit == ( range == 0 ? 8u : 4u ) );
	assert( glazed.size() == ( range < 3 ? ( link ? 14u : 9u ) : ( link ? 6u : 7u ) ) );
	assert( lit.size() == ( link ? 6u : 7u ) );
}
int main() {
	for ( int x : { 1, 2 } ) {
		City city;
		unsigned visited = 0;
		for ( int level = 0; level < 4; ++level ) {
			city.stream( V3{ 2500.f + 5000.f * ( x + level ), 2500, 0 },
						 [&]( const City::Parcel& p, const Mesh& m ) {
							 if ( p.x != x || p.y != 0 )
								 return;
							 assert( p.lod == level );
							 survey( p, m );
							 visited |= 1u << level;
						 } );
		}
		assert( visited == 15 );
	}
}
