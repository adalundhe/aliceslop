// Link as CityTest. The census counts addresses. Only two contrasting
// cuts and one still-closed terrace load their resident neighbours.
#include "Game/City/City.hpp"
#include "Game/Characters/Locomotion/Traversal.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;
constexpr float axis = 700.f + 2.5f * ( 3580.f / 3 ), iron = 4246.f;

struct Site {
	int x = 0, y = 0, distance = 1000;
	V3 base() const { return V3{ x * City::block, y * City::block, 0 }; }
	void consider( int i, int j ) {
		const int d = std::abs( i ) + std::abs( j );
		if ( d < distance )
			*this = Site{ i, j, d };
	}
};

// Intersect a finite ray and the actual two-sided submitted triangles.
// This catches a residual sash, threshold, end door or filled aperture.
float hit( const Mesh& mesh, V3 start, V3 unit, float limit ) {
	for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
		auto point = [&]( size_t j ) { return V3( mesh.vertices.at( mesh.indices.at( i + j ) ).p.xyz ); };
		const V3 a = point( 0 ), u = point( 1 ) - a, v = point( 2 ) - a;
		const V3 q = simd_cross( unit, v ), r = start - a;
		const float d = simd_dot( u, q );
		if ( std::abs( d ) < 1.e-5f )
			continue;
		const float x = simd_dot( r, q ) / d;
		if ( x < -.00001f || x > 1.00001f )
			continue;
		const V3 p = simd_cross( r, u );
		const float y = simd_dot( unit, p ) / d, t = simd_dot( v, p ) / d;
		if ( y >= -.00001f && x + y <= 1.00001f && t >= 0 && t < limit )
			limit = t;
	}
	return limit;
}

float sight( const Mesh& mesh, V3 shift ) {
	float lo = 5000, hi = 0;
	for ( const auto& v : mesh.vertices ) {
		const V3 p = v.p.xyz - shift;
		if ( v.p.w == 44 && p.z == 154 && v.n.z < -.99f && std::abs( std::abs( p.x - iron ) - 8 ) < .1f ) {
			lo = std::min( lo, p.y );
			hi = std::max( hi, p.y );
		}
	}
	assert( hi - lo == 192 );
	const float mid = .5f * ( lo + hi );
	assert( mid >= 2647 && mid <= 2742 );
	const V3 east{ 1, 0, 0 }, north{ 0, 1, 0 };
	for ( float z : { 74.f, 151.f, 226.f } )
		assert( hit( mesh, shift + V3{ axis, 780, z }, north, 3760 ) == 3760 );
	assert( hit( mesh, shift + V3{ axis, mid, 153 }, east, 920 ) == 920 );
	const V3 p = shift + V3{ iron, mid, 155 };
	for ( float sign : { -1.f, 1.f } ) {
		const V3 out = sign * east;
		const float depth = hit( mesh, p + 200 * out, -out, 400 );
		assert( depth >= 190 && depth <= 192.1f );
	}
	assert( std::abs( hit( mesh, p - V3{ 0, 0, 100 }, V3{ 0, 0, 1 }, 300 ) - 99 ) < .1f );
	return mid;
}

void lowRoute( const City& city, V3 lip, float sign ) {
	const V3 dir{ sign, 0, 0 }, inside = lip - dir * 148, outside = lip + dir * 148;
	const V3 stop = lip - dir * 36;
	assert( simd_distance( city.collide( inside, outside, 28 ), stop ) < .1f );
	assert( city.room( stop, 28, 169 ) && !city.room( stop + dir, 28, 169 ) );
	assert( city.ceiling( stop, 28 ) > 169 && city.ceiling( stop + dir, 28 ) == 154 );
	assert( city.room( lip, 28, 138 ) && !city.room( lip, 28, 155 ) );
	const V3 eye{ 0, 0, 143 }, high{ 0, 0, 145 };
	assert( simd_distance( city.camera( inside + eye, outside + eye ), outside + eye ) < .1f );
	assert( simd_distance( city.camera( inside + high, outside + high ), lip + high - dir * 18 ) < .1f );

	// Exercise the real controller's release guard with this wall. No
	// target, other actor or traverse command participates in crouch.
	Traversal walker;
	Traversal::Request q{};
	q.old = stop;
	q.grounded = q.allow = true;
	q.freeHands = 3;
	q.legs = q.hand[0] = q.hand[1] = 1;
	auto wait = [&]( int samples ) {
		for ( int i = 0; i < samples; ++i )
			assert( !walker.step( city, city, q, resources::NellTraversal::Dancer.data ) );
	};
	q.intent.held = PlayerIntent::bit( ActionKey::Crouch );
	wait( 100 );
	assert( walker.low > .99f );
	q.old = walker.collide( city, q.old, lip, 28 );
	assert( simd_distance( q.old, lip ) < .1f );
	q.intent = {};
	wait( 145 );
	assert( walker.low > .02f && Traversal::height( walker.low ) <= 154.01f );
	q.old = walker.collide( city, q.old, outside, 28 );
	assert( simd_distance( q.old, outside ) < .1f );
	wait( 175 );
	assert( walker.low == 0 && city.room( q.old, 28, 169 ) );
}

void contacts( const City& city, V3 base, float mid ) {
	const V3 centre = base + V3{ axis, mid, 0 }, lip = base + V3{ iron, mid, 0 };
	const V3 north = base + V3{ axis, 4700, 0 }, south = base + V3{ axis, 720, 0 };
	for ( float s : { -1.f, 1.f } ) {
		const V3 off{ 89 * s, 0, 0 };
		assert( simd_distance( city.collide( south + off, north + off, 28 ), north + off ) < .1f );
		assert( simd_distance( city.collide( north + off, south + off, 28 ), south + off ) < .1f );
		lowRoute( city, lip, s );
		const V3 lateral{ 0, 65 * s, 0 }, street = base + V3{ 4600, mid, 0 };
		assert( simd_distance( city.travel( centre + lateral, street + lateral, 28, 138 ), street + lateral ) <
				.1f );
		assert( !city.room( lip + V3{ 0, s * 70, 0 }, 28, 138 ) );
	}
	for ( int step = 0; step <= 40; ++step ) {
		const V3 p = south + ( north - south ) * ( step / 40.f );
		assert( city.room( p, 28, 169 ) && city.floor( p ) == 0 && !city.approach( p ).count );
	}
	assert( city.ceiling( centre, 28 ) == 304 );
	assert( city.shelteredAt( centre + V3{ 0, 0, 150 } ) );
	assert( city.shelteredAt( lip + V3{ 0, 0, 138 } ) );
	assert( !city.shelteredAt( base + V3{ 4580, mid, 138 } ) );
	assert( city.floor( base + V3{ 516, 720, 0 } ) == -16 );
	assert( city.floor( base + V3{ 3660, mid, -1024 } ) == -1024 );
	unsigned shutter = 0, roof = 0, paving = 0;
	city.forEachBoundary( StaticTile::at( lip.xy ),
						  [&]( const City::Parcel& page, uint32_t i, const City::Boundary& b ) {
							  assert( &city.boundaries( page )[i] == &b );
							  if ( page.x * City::block != base.x || page.y * City::block != base.y ||
								   simd_any( simd_abs( lip.xy - base.xy - b.centre.xy ) > b.half.xy ) )
								  return;
							  if ( b.matter == City::Matter::Iron && b.centre.z - b.half.z == 154 ) {
								  assert( b.half.x == 8 && b.half.y == 96 && b.centre.z + b.half.z == 304 );
								  ++shutter;
							  }
							  roof += b.centre.z - b.half.z == 304;
							  paving += b.streetReceiver && b.centre.z + b.half.z == 0;
						  } );
	assert( shutter == 1 && roof == 1 && paving == 1 );
}

void survey( Site s, bool distant ) {
	assert( s.distance < 1000 );
	const V3 base = s.base();
	City city;
	float mid = 0;
	for ( int level = 0; level < ( distant ? 4 : 1 ); ++level ) {
		bool seen = false;
		city.stream( base + V3{ 2500 + level * City::block, 2500, 0 },
					 [&]( const City::Parcel& p, const Mesh& mesh ) {
						 if ( p.x != s.x || p.y != s.y )
							 return;
						 assert( !seen && p.lod == level );
						 const float y = sight( mesh, base - p.origin );
						 assert( !mid || mid == y );
						 mid = y;
						 seen = true;
					 } );
		assert( seen );
		if ( level < 2 )
			contacts( city, base, mid );
		if ( !level )
			assert( city.canStand( base + V3{ axis, mid, 0 } ) );
	}
	if ( distant ) {
		Mesh sky;
		City::appendSkyline( sky, s.x, s.y );
		assert( sight( sky, base ) == mid );
	}
	std::printf( "Barrow at (%d,%d) cm, service throat (%.2f,%.2f) cm\n", int( base.x + axis ),
				 int( base.y + 720 ), base.x + iron, base.y + mid );
}
} // namespace

int main() {
	Site west, east, control;
	unsigned cuts = 0, terraces = 0;
	constexpr int nx = StaticTile::halfWidth / City::source.data.parcelMetres;
	constexpr int ny = StaticTile::halfDepth / City::source.data.parcelMetres;
	for ( int y = -ny; y < ny; ++y )
		for ( int x = -nx; x < nx; ++x ) {
			const auto f = City::forecourt( x, y );
			terraces += City::landUse( x, y ) == City::Use::Terrace;
			if ( f.side > 0 )
				control.consider( x, y );
			if ( f.side >= 0 )
				continue;
			assert( City::landUse( x, y ) == City::Use::Terrace );
			++cuts;
			if ( x < 0 && y < 0 && f.end < 0 )
				west.consider( x, y );
			if ( x > 0 && y > 0 && f.end > 0 )
				east.consider( x, y );
		}
	assert( cuts && cuts < terraces && control.distance < 1000 );
	std::printf( "%u eligible of %u terraces, %.0f to %.0f m2 clear floors\n", cuts, terraces, cuts * 81.41,
				 cuts * 85.96 );
	survey( west, true );
	survey( east, false );
	City city;
	const auto base = control.base();
	city.stream( base + V3{ 2500, 2500, 0 } );
	assert( !city.room( base + V3{ axis, 2670, 0 }, 28, 138 ) );
}
