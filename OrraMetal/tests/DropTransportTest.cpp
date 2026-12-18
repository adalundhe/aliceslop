#include "Game/Lighting/ParticleTable.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace orra;

static void lens( float ior ) {
	using namespace transport;
	const auto lens = dropMoments( ior );
	const double eta = 1. / ior;
	assert( lens.innerPower > 0 && lens.innerPower < 1 && std::abs( lens.innerCosine ) < 1 );
	// Independent area quadrature. Integrate actual interface orders in
	// angle space. Do not use the shader's projected-area inverse or its
	// closed-form sum for the internally reflected path.
	double mean = 0., rest = 0., innerCos = 0., energy = 0., first = 0.;
	constexpr int bins = 65536;
	for ( int j = 0; j < bins; ++j ) {
		const double x = ( j + .5 ) / bins;
		const double i = std::asin( std::sqrt( x ) ), r = std::asin( std::sqrt( x ) * eta );
		const double S = std::sin( i - r ) / std::sin( i + r ), P = std::tan( i - r ) / std::tan( i + r );
		const double f = .5 * ( S * S + P * P );
		mean += f * std::cos( M_PI - 2 * i );
		double power = ( 1. - f ) * ( 1. - f );
		for ( int order = 1; power > 1.e-13; ++order ) {
			double mu = std::cos( ( order - 1 ) * M_PI + 2 * i - 2 * order * r );
			mean += power * mu;
			if ( order > 1 ) {
				rest += power;
				innerCos += power * mu;
			}
			power *= f;
		}
		float c = float( 2. * x - 1. );
		float q = dropPhase( c, float( eta ), lens );
		assert( std::isfinite( q ) && q > 0.f );
		energy += 4. * q / bins;
		first += 4. * q * c / bins;
	}
	const double m = mean / bins;
	std::printf( "n %.5f integrated %.8f cosine %.8f, exact %.8f internal %.8f\n", ior, energy, first, m,
				 rest / bins );
	assert( std::abs( energy - 1. ) < .0001 );
	assert( std::abs( first - m ) < .0001 );
	assert( std::abs( lens.meanCosine - m ) < .00005 );
	assert( std::abs( lens.innerPower - rest / bins ) < .00005 );
	assert( std::abs( lens.innerCosine - innerCos / rest ) < .0004 );
	assert( dropPhase( 1.f, float( eta ), lens ) > dropPhase( -1.f, float( eta ), lens ) );
	for ( float c : { -1.0001f, -1.f, 0.f, float( 2. * eta * eta - 1. ), 1.f, 1.0001f } )
		assert( std::isfinite( dropPhase( c, float( eta ), lens ) ) );
}
int main() {
	const auto props = lighting::opticalTable();
	for ( size_t j = 0; j < props.size(); ++j ) {
		const auto& c = props[j];
		assert( ( c.drop.innerPower > 0 ) == ( j == 10 || j == 15 ) );
		if ( j == 10 || j == 15 ) {
			assert( c.drop.meanCosine > 0.f );
			lens( c.attenuationIor.w );
		}
	}
	lens( 1.31f );
	lens( 1.42f );
	lens( 1.8f );
	std::puts(
		"Water and spray bindings, non-water controls, phase energy and independent ray moments passed" );
}
