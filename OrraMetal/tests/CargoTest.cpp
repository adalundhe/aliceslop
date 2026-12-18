// Read submitted vertices, then query the committed world independently.
#include "Game/City/City.hpp"
#include "Game/City/Berth.hpp"
#include "Game/City/Joiner.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
struct Lot {
	float seat = 0, pigment = 0, hand = 0;
	bool operator==( const Lot& ) const = default;
};

Lot inspect( const City::Parcel& p, const Mesh& m, V3 base ) {
	const auto& vertices = m.vertices;
	const V3 offset = p.origin - base;
	auto at = [&]( size_t i ) -> V3 { return vertices.at( i ).p.xyz + offset; };
	// From the top of the timber post to the last face over the package.
	size_t first = vertices.size(), end = 0;
	for ( size_t i = 0; i < vertices.size(); ++i ) {
		const V3 q = at( i );
		if ( vertices[i].p.w == 47 && simd_equal( q, V3{ 1178, 1568, 720 } ) )
			first = std::min( first, i );
		if ( std::abs( q.x - 1210 ) < 100 && std::abs( q.y - 2650 ) < 100 && q.z > 45 && q.z < 244 )
			end = i + 1;
	}
	assert( first < end && end <= vertices.size() );
	Lot lot;
	unsigned boards[2][7]{};
	unsigned ends = 0, spokes = 0, legs = 0, triangles = 0;
	for ( size_t i = first; i < end; ++i ) {
		const auto& v = vertices[i];
		const V3 q = at( i );
		assert( std::abs( q.x - 1210 ) < 100 && q.y >= 1440 && q.y < 2750 && q.z >= 0 && q.z <= 816 );
		assert( v.c.w == 0 && std::abs( simd_length( v.n.xyz ) - 1 ) < .001f );
		// Reject the former hovering plane. Read the signed distance
		// field from the actual shipping boards, both faces and both LODs.
		assert( v.p.w != 40 || v.n.w != .692f );
		if ( v.p.w == 47 && v.uv.w == 10 && v.uv.z <= -5000000 ) {
			auto frame = joiner::decode( v.uv.z );
			const auto mark = joiner::die( frame.key );
			assert( mark.slat < 7 && mark.seal <= 2 && mark.age >= 0 && mark.age <= 1 );
			assert( std::abs( ( q.x - 1210 ) * v.n.x - 86.5f ) < .01f );
			assert( std::abs( ( q.y - 2650 ) * v.n.x - ( float( mark.slat ) - 3 ) * 22 - frame.local.x * 10 ) <
					.01f );
			assert( q.z == 127 + 55 * frame.local.y );
			boards[q.x < 1210 ? 0 : 1][mark.slat] |=
				( 1u << ( unsigned( frame.local.x > 0 ) + 2u * unsigned( frame.local.y > 0 ) ) );
			ends |= q.x < 1210 ? 1u : 2u;
			const float pigment = .74f * ( 1.f - .39f * mark.age );
			if ( lot.pigment )
				assert( lot.pigment == pigment );
			lot.pigment = pigment;
		}
		if ( v.p.w == 40 && q.z == 51 && std::abs( q.y - 2650 ) < 75 )
			lot.seat = std::max( lot.seat, std::abs( q.y - 2650 ) - 2.5f );
		const float rho = simd_distance( q.yz, V2{ 1502, 312 } );
		if ( v.n.x > .99f && rho > 51 && rho < 53 && std::abs( q.x - 1213 ) == 46 ) {
			++spokes;
			lot.hand = q.x - 1213;
		}
	}
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const auto* t = m.indices.data() + i;
		if ( t[0] < first || t[0] >= end )
			continue;
		++triangles;
		const V3 a = at( t[0] ), b = at( t[1] ), c = at( t[2] );
		assert( simd_length_squared( simd_cross( b - a, c - a ) ) > .00001f );
		if ( vertices[t[0]].p.w != 40 )
			continue;
		// Section the triangle, not its bounds. A single fore-and-aft
		// pair seen edge on cannot produce four separated rope legs.
		for ( int k = 0; k < 3; ++k ) {
			const V3 u = at( t[k] ), v = at( t[( k + 1 ) % 3] );
			if ( u.z < 220 && v.z >= 220 ) {
				const V3 q = u + ( v - u ) * ( ( 220 - u.z ) / ( v.z - u.z ) );
				const float minimum = p.lod < 2 ? 45.f : 40.f;
				assert( std::abs( q.x - 1210 ) > minimum && std::abs( q.y - 2650 ) > 25 );
				legs |= 1u << ( 2 * ( q.x > 1210 ) + ( q.y > 2650 ) );
			}
		}
	}
	if ( p.lod >= 2 ) {
		assert( ends == 0 && legs == 15 && spokes == 0 && triangles <= 160 );
		return {};
	}
	for ( auto& face : boards )
		for ( unsigned bits : face )
			assert( bits == 15 );
	assert( ends == 3 && legs == 15 && spokes == 12 );
	assert( lot.seat == 54 || lot.seat == 57 || lot.seat == 60 );
	assert( triangles <= ( p.lod ? 500u : 1100u ) );
	std::printf( "Cargo (%d,%d) LOD%d seat %.0f cm pigment %.4f winding side %.0f cm %u triangles\n", p.x, p.y,
				 p.lod, lot.seat, lot.pigment, lot.hand, triangles );
	return lot;
}

Lot survey( int x, int y ) {
	City city;
	const V3 base{ x * City::block, y * City::block, 0 };
	Lot near;
	for ( int level : { 0, 1, 2, 3 } ) {
		bool found = false;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 },
					 [&]( const City::Parcel& parcel, const Mesh& mesh ) {
						 if ( parcel.x != x || parcel.y != y )
							 return;
						 assert( parcel.lod == level );
						 found = true;
						 const auto lot = inspect( parcel, mesh, base );
						 if ( !level )
							 near = lot;
						 if ( level == 1 )
							 assert( lot == near );
					 } );
		assert( found );
		unsigned mast = 0, lid = 0;
		for ( const auto& p : city.parcels() )
			if ( p.x == x && p.y == y )
				for ( const auto& b : city.boundaries( p ) ) {
					if ( simd_equal( b.centre, V3{ 1210, 1600, 360 } ) ) {
						assert( b.matter == City::Matter::Wood && simd_equal( b.half, V3{ 32, 32, 360 } ) );
						++mast;
					}
					if ( simd_equal( b.centre, V3{ 1210, 2650, 127 } ) ) {
						assert( b.matter == City::Matter::Wood && simd_equal( b.half, V3{ 84, 85, 68.5f } ) );
						++lid;
					}
				}
		if ( level >= 2 ) {
			assert( !mast && !lid );
			continue;
		}
		assert( mast == 1 && lid == 1 );
		assert( city.shelteredAt( base + V3{ 1210, 2650, 195 } ) );
		assert( !city.shelteredAt( base + V3{ 1210, 2650, 196 } ) );
		assert( !city.shelteredAt( base + V3{ 1100, 2650, -57 } ) );
		const V3 stop = city.collide( base + V3{ 1060, 1600, 0 }, base + V3{ 1380, 1600, 0 }, 28 );
		assert( std::abs( stop.x - base.x - 1150 ) < .1f );
		const V3 clear = base + V3{ 1380, 1490, 0 };
		assert( simd_distance( city.collide( base + V3{ 1060, 1490, 0 }, clear, 28 ), clear ) < .1f );
	}
	return near;
}
} // namespace

int main() {
	const auto first = survey( 2, 0 );
	for ( int x = 3; x < 196; ++x )
		if ( City::landUse( x, -1 ) == City::Use::Quay &&
			 environment::Berth::at( x, -1, City::reach( x, -1 ) ).use == environment::Berth::Use::Lift ) {
			const auto other = survey( x, -1 );
			assert( !( first == other ) );
			return 0;
		}
	assert( false && "No signed quay" );
}
