#include "Game/Lighting/Weather/OpticalRain.h"
#include "Game/Physics/FieldView.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
using namespace orra;
using namespace physics::field;
double active( const V4& bands, double t ) {
	double a = bands[0];
	unsigned i = 0;
	for ( const auto& zone : ranges ) {
		double y = std::clamp( ( t - zone.outerM ) / zone.fadeM, 0., 1. );
		a += ( double( bands[i + 1] ) - bands[i] ) * y * y * ( 3. - 2. * y );
		++i;
	}
	return a;
}
void check( V4 bands ) {
	double worst = 0., previous = 0.;
	constexpr double step = 1. / 1024.;
	double sum = 0.;
	assert( precipitation::extinction( bands, 0.f, true ) == .01f * bands.x );
	for ( unsigned i = 0; i < 130 * 1024; ++i ) {
		sum += step * active( bands, ( i + .5 ) * step );
		const float cm = float( ( i + 1 ) * step * 100. );
		const double tau = cm * precipitation::extinction( bands, cm, true );
		assert( tau >= previous - 1.e-7 && std::isfinite( tau ) );
		assert( std::abs( precipitation::extinction( bands, cm, false ) - .01 * bands.w ) < 2.e-11 );
		previous = tau;
		worst = std::max( worst, std::abs( sum - tau ) );
	}
	assert( worst < 1.e-7 );
	std::printf( "Integrated optical path to 130 m, depth %.7g worst %.7g\n", sum, worst );
}
} // namespace
int main() {
	check( V4{} );
	check( V4{ .001f, 0, .002f, 0 } );
	check( V4{ 0, .0002f, .00068f, .00111f } );
	Column field;
	field.condition( { { -4, 0, 0 }, { 0, 0, -9.80665f }, 1, 0, 0, 12, .87f } );
	const V4 sigma = smoothRain( field );
	double total = 0.;
	for ( unsigned i = 0; i < rainBins.size(); ++i )
		total += field.bands[i].crossSectionM2M3();
	for ( unsigned level = 0; level < ranges.size(); ++level ) {
		const double side = ranges[level].edgeM;
		double resolved = 0.;
		for ( unsigned i = 0; i < rainBins.size(); ++i ) {
			const auto slot = allocate( field.bands[i], i, level );
			resolved += slot.samples * slot.areaCm2 * 1.e-4 / ( side * side * side );
		}
		assert( std::abs( total - sigma[level] - resolved ) < 2.e-9 );
	}
	assert( total > 0. && std::abs( total - sigma.w ) < 2.e-9 );
	check( sigma );
	std::printf( "Rain cross section per metre %.7f. Unresolved %.7f %.7f %.7f %.7f\n", total, sigma.x, sigma.y,
				 sigma.z, sigma.w );
}
