#include "Game/Characters/Garments/ClothSurface.h"
#include <cassert>
#include <cstdio>
using namespace orra;
int main() {
	V4 offset[48]{};
	auto point = []( float a, float h ) { return V3{ 28.f * cosf( a ), 28.f * sinf( a ), h }; };
	for ( int i = 0; i < 48; i++ ) {
		const float a = float( M_PI / 8 ) * ( i % 16 ), w = 2.3f * ( i / 16 + 1 );
		offset[i] = { w * sinf( 3 * a ), w * cosf( a ), w * cosf( 2 * a ), 0 };
	}
	float miss = 0, normalMiss = 0, change = 0, broken = 0;
	const V3 n = simd_normalize( V3{ 1, .6f, -.17f } );
	// Independently finite difference the actual surface, including both
	// sides of every old derivative boundary, angular wrap and the free hem.
	for ( int i = -256; i <= 256; ++i ) {
		const float a = float( M_PI / 256 ) * i;
		for ( float z :
			  { 12.f, 29.999f, 30.f, 30.001f, 41.f, 49.999f, 50.f, 50.001f, 57.f, 70.f, 83.f, 90.f, 91.f } ) {
			auto p = point( a, z );
			auto r = clothSurface( offset, p );
			auto shifted = [&]( V3 delta ) { return clothSurface( offset, p + delta ).cm; };
			auto derivative = [&]( V3 axis ) {
				return ( shifted( .0125f * axis ) - shifted( -.0125f * axis ) ) * 40.f;
			};
			V3 x = derivative( V3{ 1, 0, 0 } ), y = derivative( V3{ 0, 1, 0 } ),
			   zprime = derivative( V3{ 0, 0, 1 } );
			miss = std::max(
				{ miss, simd_distance( r.dx, x ), simd_distance( r.dy, y ), simd_distance( r.dz, zprime ) } );
			V3 expected = simd_normalize( n.x * simd_cross( y, zprime ) + n.y * simd_cross( zprime, x ) +
										  n.z * simd_cross( x, y ) );
			normalMiss = std::max( normalMiss, simd_distance( expected, simd_normalize( r.carry( n ) ) ) );
			broken = std::max( broken, simd_distance( expected, n ) );
			for ( auto step : { V3{ 0, 0, .0003f }, V3{ -p.y, p.x, 0 } * .00001f } ) {
				auto l = clothSurface( offset, p - step ), u = clothSurface( offset, p + step );
				change = std::max(
					change, simd_distance( simd_normalize( l.carry( n ) ), simd_normalize( u.carry( n ) ) ) );
			}
			assert( r.determinant() > .23f );
			if ( z >= 90.f )
				assert( simd_all( r.cm == p ) );
		}
	}
	for ( int i = 0; i < 48; i++ ) {
		auto p = point( float( M_PI / 8 ) * ( i % 16 ), 70.f - 20.f * ( i / 16 ) );
		assert( simd_distance( clothSurface( offset, p ).cm, p + offset[i].xyz ) < .00004f );
	}
	std::fprintf( stderr,
				  "Drape derivative error %.6f, normal vector %.6f, edge change %.6f, omitted shear %.4f\n",
				  miss, normalMiss, change, broken );
	assert( miss < .0025f && normalMiss < .0025f && change < .0005f && broken > .38f );
}
