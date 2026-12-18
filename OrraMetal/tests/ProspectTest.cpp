// Exercise the uploaded drawing at both transitions and the separately
// batched skyline. Link as for CargoTest with assertions enabled.
#include "Game/City/City.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;
struct Copy {
	const Mesh& mesh;
	V3 base;
	V3 point( size_t i ) const { return mesh.vertices.at( mesh.indices.at( i ) ).p.xyz - base; }

	// Test a short horizontal segment on both sides of a facade.
	bool spans( V3 p, float length, int mat = -1 ) const {
		auto cross = []( V2 a, V2 b ) { return a.x * b.y - a.y * b.x; };
		for ( size_t i = 0; i < mesh.indices.size(); i += 3 ) {
			if ( mat >= 0 && mesh.vertices[mesh.indices[i]].p.w != mat )
				continue;
			const V3 a = point( i ), u = point( i + 1 ) - a, v = point( i + 2 ) - a;
			const float area = cross( u.yz, v.yz );
			if ( std::abs( area ) < 1.e-5f )
				continue;
			const V2 d = p.yz - a.yz;
			const float s = cross( d, v.yz ) / area, t = cross( u.yz, d ) / area;
			if ( s < -.00001f || t < -.00001f || s + t > 1.00001f )
				continue;
			if ( std::abs( a.x + u.x * s + v.x * t - p.x ) <= length )
				return true;
		}
		return false;
	}

	void chapel( int lod ) const {
		// An opaque block in place of the portal fails the first probe.
		for ( float dy : { -157.f, 0.f, 157.f } )
			assert( !spans( V3{ 1130, 2500 + dy, 189 }, 172 ) );
		assert( spans( V3{ 1040, 2500, 427 }, 4, 42 ) );
		assert( spans( V3{ 3960, 2500, 189 }, 4, 42 ) );
		assert( spans( V3{ 990, 2500, 1300 }, 4, 42 ) );
		assert( spans( V3{ 1640, 2500, 1440 }, 135, 42 ) );
		assert( spans( V3{ 1640, 2500, 1690 }, 135, 42 ) );
		for ( float side : { -1.f, 1.f } ) {
			assert( spans( V3{ 1210, 2500 + side * 190, 212 }, 91, 47 ) );
			for ( float x : { 1145.f, 3455.f } )
				assert( spans( V3{ x, 2500 + side * 1390, 823 }, 38, 43 ) );
		}
		unsigned ridge = 0, lower = 0, sideGlass = 0, hot = 0;
		float top = 0;
		for ( const auto& v : mesh.vertices ) {
			const V3 p = v.p.xyz - base;
			if ( p.x < 990 || p.x > 4040 || p.y < 1040 || p.y > 3960 || p.z <= 0 )
				continue;
			top = std::max( top, float( p.z ) );
			if ( v.p.w == 46 ) {
				assert( v.uv.w == 9 && v.n.z > 0 );
				ridge += p.y == 2500 && p.z == 1450;
				lower += std::abs( p.y - 2500 ) == 1460 && p.z == 1100;
			}
			if ( v.p.w == 45 && std::abs( p.y - 2500 ) == 1332 && p.z >= 485 && p.z <= 966 ) {
				assert( v.uv.w == 0 && ( v.c.w == 0 || v.c.w == .96f ) );
				++sideGlass;
				hot += v.c.w > 0;
			}
		}
		assert( top > 3142 && top < 3143 && ridge == 4 && lower == 4 );
		assert( sideGlass == 144 && hot == 72 );
		if ( lod >= 2 ) {
			unsigned vertices = 0, triangles = 0;
			auto nave = []( V3 p ) {
				return p.x >= 990 && p.x <= 4040 && p.y >= 1040 && p.y <= 3960 && p.z >= 0;
			};
			for ( const auto& v : mesh.vertices )
				vertices += nave( v.p.xyz - base );
			for ( size_t k = 0; k < mesh.indices.size(); k += 3 )
				triangles += nave( point( k ) );
			assert( vertices == ( lod == 2 ? 784u : 656u ) );
			assert( triangles == ( lod == 2 ? 388u : 324u ) );
		}
	}

	void dock( int lod ) const {
		assert( spans( V3{ 1210, 1600, 140 }, 34, 47 ) );
		assert( !spans( V3{ 1210, 1650, 140 }, 34, 47 ) );
		assert( spans( V3{ 1210, 2140, 655 }, 26, 47 ) );
		assert( spans( V3{ 1210, 1920, 502 }, 20, 44 ) );
		assert( !spans( V3{ 1210, 1920, 553 }, 34 ) );
		assert( spans( V3{ 1210, 2650, 476 }, 4, 44 ) );
		assert( spans( V3{ 1210, 2650, 127 }, 85, 47 ) );
		if ( lod < 2 )
			return;
		unsigned n = 0, post = 0;
		float high = 0;
		for ( const auto& v : mesh.vertices ) {
			const V3 p = v.p.xyz - base;
			if ( std::abs( p.x - 1210 ) > 100 || p.y < 1440 || p.y > 2750 || p.z <= 0 )
				continue;
			assert( v.c.w == 0 && v.p.w != 45 );
			// The new waterside rail crosses this sample box. Verify both
			// castings independently of the mast and suspended load.
			if ( p.z <= 131 && std::abs( p.y - 1750 ) <= 8.5f ) {
				assert( v.p.w == 44 && p.z >= 12 );
				++post;
				continue;
			}
			high = std::max( high, float( p.z ) );
			++n;
		}
		// All 32 corners at the first post, 20 inside the right cut.
		std::printf( "Derrick L%d frame %u top %.3f post %u\n", lod, n, high, post );
		assert( post == 52 );
		// The mast base has 12 duplicated vertices at grade.
		assert( n == 324 && std::abs( high - 813 ) < .01f );
	}

	void control() const {
		// The adjacent ordinary terrace keeps both outer walls, its
		// pitched slate and an open street. It receives no machinery.
		assert( spans( V3{ 700, 2700, 340 }, 3, 42 ) );
		assert( spans( V3{ 4280, 2700, 340 }, 3, 42 ) );
		assert( !spans( V3{ 2500, 4600, 395 }, 2100, 42 ) );
		assert( !spans( V3{ 1210, 1600, 140 }, 34, 47 ) );
	}
};

void line( int x, int y, City::Use use ) {
	assert( City::landUse( x, y ) == use );
	City city;
	const V3 base{ x * City::block, y * City::block, 0 };
	const auto inspect = [&]( const Copy& copy, int lod ) {
		if ( use == City::Use::Chapel )
			copy.chapel( lod );
		else if ( use == City::Use::Quay )
			copy.dock( lod );
		else
			copy.control();
	};
	for ( int lod : { 0, 1, 2, 3 } ) {
		bool submitted = false;
		city.stream( base + V3{ 2500 - lod * City::block, 2500, 0 },
					 [&]( const City::Parcel& page, const Mesh& scene ) {
						 if ( page.x != x || page.y != y )
							 return;
						 assert( page.lod == lod && !submitted );
						 inspect( { scene, base - page.origin }, lod );
						 if ( lod >= 2 ) {
							 assert( !city.lightCount( page ) );
							 for ( const auto& b : city.boundaries( page ) )
								 assert( b.centre.z - b.half.z <= 0 );
						 }
						 submitted = true;
					 } );
		assert( submitted );
		if ( lod < 2 && use == City::Use::Chapel ) {
			const V3 a = base + V3{ 824, 2500, 0 }, b = base + V3{ 1390, 2500, 0 };
			assert( simd_equal( city.travel( a, b, 28, 170 ), b ) );
			assert( city.shelteredAt( b ) );
		}
	}
	Mesh sky;
	City::appendSkyline( sky, x, y );
	inspect( { sky, base }, 3 );
	std::printf( "Prospect (%d,%d) over all ranges and skyline\n", x, y );
}
} // namespace

int main() {
	line( 2, 0, City::Use::Quay );
	line( 3, -1, City::Use::Chapel );
	line( -6, -2, City::Use::Chapel );
	line( 2, -1, City::Use::Terrace );
}
