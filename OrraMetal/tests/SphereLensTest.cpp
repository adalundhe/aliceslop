#include "Game/Lighting/SphereLens.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cmath>

int main() {
	using namespace orra::transport;
	double error = 0., balance = 0.;
	unsigned cases = 0;
	for ( float ior : { 1.f, 1.15f, 1.31f, 1.333f, 1.5f, 1.8f } ) {
		for ( int j = 0; j <= 65536; ++j ) {
			const float area = float( j ) / 65536.f;
			const double r = std::sqrt( double( area ) ), incident = std::asin( r ),
						 internal = std::asin( r / ior );
			const double turn = incident - internal;
			const auto ray = waterSphere( area, 1.f / ior );
			auto check = [&]( double value, double wanted ) {
				assert( std::isfinite( value ) );
				error = std::max( error, std::abs( value - wanted ) );
			};
			check( ray.insideAxis, std::cos( turn ) );
			check( ray.insideSide * r, -std::sin( turn ) );
			check( ray.exitAxis, std::cos( 2. * turn ) );
			check( ray.exitSide * r, -std::sin( 2. * turn ) );
			check( ray.reflectedAxis, -std::cos( 2. * incident ) );
			check( ray.reflectedSide * r, std::sin( 2. * incident ) );
			const double exitX = -ray.cosI + 2. * ray.cosT * ray.insideAxis;
			const double exitY = r + 2. * ray.cosT * ray.insideSide * r;
			check( std::hypot( exitX, exitY ), 1. );
			assert( ray.fresnel >= 0.f && ray.fresnel <= 1.f );
			auto power = spherePower( ray.fresnel, 0.f, 10.f );
			balance = std::max( balance, std::abs( double( power.transmission ) + power.reflection - 1. ) );
			float previous = 0.f;
			for ( float a : waterAbsorption ) {
				auto p = spherePower( ray.fresnel, a, 2.f * ray.cosT * .18f );
				assert( p.transmission >= previous - 2.e-7f && p.reflection >= ray.fresnel );
				assert( p.transmission + p.reflection <= 1.000001f );
				previous = p.transmission;
			}
			++cases;
		}
	}
	std::printf( "%u two-interface paths vs independent angles, max error %.9g, constant radiance %.9g\n",
				 cases, error, balance );
	assert( error < 2.e-6 && balance < 3.e-7 );
	assert( waterSphere( -.001f, .75f ).exitAxis == 1.f && waterSphere( 1.001f, .75f ).fresnel == 1.f );
}
