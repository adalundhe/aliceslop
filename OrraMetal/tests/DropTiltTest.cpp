#include "Game/Lighting/CapOptics.h"
#include "Lighting/FrontGlass.hpp"
#include <cstdio>
#include <cassert>
using namespace orra;
using namespace orra::wet_lens;
int main() {
	double volume = 0, force = 0, ray = 0, opposed = 0, stationary = 0;
	unsigned n = 0;
	for ( float c : { .59f, .62f, .67f, .72f, .78f, .83f, .90f, .97f } ) {
		double a = std::sqrt( 1. - c * c );
		for ( float span : { .001f, .04f, .125f, .26f, .5f } ) {
			V2 b = { 0.f, span };
			double avg = 0., pressure = 0.;
			for ( int h = 1; h <= 96; h++ ) {
				double s = a * h / 96., z = std::sqrt( 1. - s * s );
				double G = ( std::log( ( 1. + z ) / ( 1. + c ) ) + 1. / ( 1. + c ) - 1. / ( 1. + z ) ) /
						   ( 3. * a * a );
				for ( int i = 0; i < 72; i++ ) {
					const double q = i * 2. * std::numbers::pi / 72.;
					const V3 p{ float( s * std::cos( q ) ), float( s * std::sin( q ) ), float( z ) };
					double rad = p.y * span * G;
					avg += rad / z * s;
					const V3 w = { 0.f, 0.f, 1.f };
					auto t = sagNormal( p, w, p.z, c, b );
					auto r = sagNormal( p, w, p.z, c, -b );
					auto u = sagNormal( p, w, p.z, c, V2{} );
					stationary = std::max( stationary, double( simd_length( p - u ) ) );
					opposed =
						std::max( opposed, double( std::abs( simd_length( p - t ) - simd_length( p - r ) ) ) );
					if ( h == 96 && span <= .0011 )
						pressure += -( t.z - r.z ) * .5 * std::sin( q ) * 2. / 72.;
					assert( simd_dot( t, p ) > .87f && std::abs( simd_length( t ) - 1.f ) < 1.e-5 );
					if ( h < 96 && span <= .0011 ) {
						auto height = [&]( double x, double y ) {
							double cosZ = std::sqrt( 1. - x * x - y * y );
							double v = ( std::log( ( 1. + cosZ ) / ( 1. + c ) ) + 1. / ( 1. + c ) -
										 1. / ( 1. + cosZ ) ) /
									   ( 3. * a * a );
							return cosZ + y * span * v / cosZ;
						};
						const double e = 1.e-5;
						V3 N = simd_normalize( V3{
							float( ( height( p.x - e, p.y ) - height( p.x + e, p.y ) ) / ( 2 * e ) ),
							float( ( height( p.x, p.y - e ) - height( p.x, p.y + e ) ) / ( 2 * e ) ), 1.f } );
						ray = std::max( ray, double( simd_length( t - N ) ) );
					}
					++n;
				}
			}
			volume = std::max( volume, std::abs( avg ) );
			if ( span < .0011 )
				force = std::max( force, std::abs( pressure - span * ( 1. - c ) * ( 1. - c ) * ( 2. + c ) /
																  ( 3. * a * a * a ) ) );
		}
	}
	printf( "Tilt %u normals, volume odd residual %.6g, edge cosine %.6g, normal vs height gradient %.8g, "
			"reverse %.8g, fixed %.8g\n",
			n, volume, force, ray, opposed, stationary );
	fflush( stdout );
	assert( volume < 1.e-7 && force < 2.e-7 && ray < 5.e-7 && opposed < 5.e-7 && stationary < 3.e-7 );
}
