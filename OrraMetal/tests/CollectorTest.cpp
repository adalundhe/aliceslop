// Probe actual uploaded triangles. A grille pasted over an uncut wall
// or a pocket missing its blind back must fail the depth observations.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace orra;
namespace {
constexpr float floorZ = -1024;
struct Inlet {
	bool alongX = false;
	float centre = 0;
	unsigned faces = 0;
	V3 point( float t, float depth, float z ) const {
		return alongX ? V3{ centre + t, 2260 - depth, floorZ + z } : V3{ 3420 - depth, centre + t, floorZ + z };
	}
};
using Branches = std::array<Inlet, 4>;

// The query is in a local vertical cross-section. Ignore other depths,
// including the parallel collector on the far side of the passage.
float depth( const Mesh& m, V3 offset, Inlet inlet, float u, float h ) {
	const V3 origin = inlet.point( u, 0, h );
	auto project = [&]( unsigned index ) -> V3 {
		const V3 q = m.vertices.at( index ).p.xyz + offset - origin;
		return inlet.alongX ? V3{ q.x, q.z, -q.y } : V3{ q.y, q.z, -q.x };
	};
	auto area = []( V3 a, V3 b ) { return a.x * b.y - a.y * b.x; };
	float nearest = 1000;
	for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
		const V3 a = project( m.indices[i] );
		if ( std::abs( a.z ) > 25 )
			continue;
		const V3 b = project( m.indices[i + 1] ), c = project( m.indices[i + 2] );
		const float det = area( b - a, c - a );
		if ( std::abs( det ) < 1.e-4f )
			continue;
		const float x = area( b, c ) / det, y = area( c, a ) / det, z = 1 - x - y;
		if ( std::min( { x, y, z } ) < -.0001f )
			continue;
		const float d = x * a.z + y * b.z + z * c.z;
		if ( d >= -8 && d <= 21 )
			nearest = std::min( nearest, d );
	}
	return nearest;
}

Branches inspect( const City& city, const City::Parcel& p, const Mesh& m ) {
	const V3 off = p.origin - V3{ p.x * City::block, p.y * City::block, 0 };
	const bool active = p.lod < 2, close = !p.lod;
	Branches inlets{};
	unsigned soles = 0, soffits = 0, contacts = 0, walls = 0;
	for ( const auto& v : m.vertices ) {
		const V3 q = v.p.xyz + off;
		if ( q.z > -675 )
			continue;
		if ( v.p.w == 43 && v.n.w == .241f )
			++soles;
		if ( v.p.w == 43 && v.n.w == .493f ) {
			assert( q.z >= floorZ + 163.9f && q.z <= floorZ + 330 );
			if ( q.x >= 2227 && q.x <= 2249 && q.y < 2500 )
				assert( q.z >= floorZ + 206 );
			++soffits;
		}
		if ( v.p.w != 42 || q.z != floorZ + 59 )
			continue;
		const bool x = v.n.y > .99f && q.y == 2243;
		const bool y = v.n.x > .99f && q.x == 3403;
		if ( !x && !y )
			continue;
		const float t = x ? q.x : q.y;
		const unsigned key = x ? unsigned( t > 3660 ) : 2u + unsigned( t > 2500 );
		auto& inlet = inlets.at( key );
		// Every backing fan contains the seat and two spring endpoints.
		if ( !inlet.faces )
			inlet = { x, t, 0 };
		if ( std::abs( inlet.centre - t ) < .1f )
			++inlet.faces;
	}
	assert( soles == ( close ? 37u * 12 : 0u ) );
	assert( soffits == ( close ? 227u * 4 : active ? 48u * 4 : 0u ) );
	for ( const auto& b : city.boundaries( p ) ) {
		if ( b.centre.z != floorZ + 82 || b.half.z != 82 )
			continue;
		const float radius = std::min( b.half.x, b.half.y );
		const float width = std::max( b.half.x, b.half.y );
		if ( radius == 10 && width == 13 ) {
			assert( b.centre.y != 2271 || b.centre.x < 2125 || b.centre.x > 2475 );
			++contacts;
		}
		if ( radius == 10 && width >= 480 )
			++walls;
	}
	assert( contacts == ( close ? 37u : 0u ) && walls == ( active ? 9u : 0u ) );
	for ( const auto& slot : inlets ) {
		// The triangle wrapper stores the repeated final corner even
		// though the index list contains a single triangle.
		assert( slot.faces == ( close ? 22u : active ? 14u : 0u ) );
		if ( !active )
			continue;
		assert( std::abs( depth( m, off, slot, 11, 65 ) - 17 ) < .15f );
		const float bar = depth( m, off, slot, 0, 65 );
		assert( bar >= 3.8f && bar <= 10.1f );
		assert( depth( m, off, slot, 11, 10 ) < -1 );
		assert( std::abs( depth( m, off, slot, -80, 48 ) ) < .1f );
	}
	return inlets;
}
} // namespace

int main() {
	City city;
	Branches bell{};
	unsigned observations = 0, levels = 0;
	bool remote = false;
	auto stream = [&]( V3 centre ) {
		city.stream( centre, [&]( const City::Parcel& p, const Mesh& m ) {
			const bool home = !p.x && !p.y;
			const bool signedPage = p.x == -199 && p.y == -149;
			if ( !home && !signedPage )
				return;
			const auto branches = inspect( city, p, m );
			levels |= 1u << p.lod;
			if ( signedPage ) {
				remote = p.lod == 0;
				return;
			}
			if ( p.lod > 1 )
				return;
			if ( !observations )
				bell = branches;
			for ( unsigned k = 0; k < 4; ++k )
				assert( bell[k].centre == branches[k].centre );
			++observations;
		} );
	};
	stream( V3{ 2500, 2500, floorZ } );
	for ( const auto& slot : bell ) {
		const auto from = slot.point( 0, -90, 0 ), to = slot.point( 0, 30, 0 );
		assert( simd_distance( city.travel( from, to, 28, 170 ), slot.point( 0, -28, 0 ) ) < .2f );
	}
	for ( float x : { 2200.f, 2238.f, 2300.f, 2400.f } ) {
		const V3 a{ x, 2050, floorZ }, b{ x, 2450, floorZ };
		assert( simd_distance( city.travel( a, b, 28, 170 ), b ) < .1f );
		assert( simd_distance( city.travel( b, a, 28, 170 ), a ) < .1f );
	}
	assert( city.exposure( { 2300, 2500, floorZ } ).immersion > 0 );
	assert( !city.exposure( { 2300, 2410, floorZ } ).immersion );
	stream( V3{ 7500, 2500, floorZ } );
	stream( V3{ 12500, 2500, floorZ } );
	stream( V3{ -992500, -742500, floorZ } );
	stream( V3{ 2500, 2500, floorZ } );
	assert( observations == 3 && remote && ( levels & 7 ) == 7 );
	std::printf( "Collector, 4 real 17 cm returns, 37 pier contacts, stair and remote rebuild\n" );
}
