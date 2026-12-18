#include "Engine/Physics/Thermo/WaveModes.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include <cstdio>
#include <algorithm>
#include <stdexcept>
#include <cassert>
#include <cmath>
using namespace engine::physics::thermo;
namespace M = engine::physics::thermo::modes;
void report( double K, double y ) {
	constexpr double h = 1.;
	const double nu = y * std::sqrt( K * std::tanh( K ) ) / ( K * K + 1. );
	const M::Inputs v( K, h, 1., 1., 0., nu );
	bool ok = false;
	double residue;
	auto q = M::finite( v, &ok, &residue );
	std::printf( "kh %.7f normalized %.7g omega %.8g group %.8g damping %.9g residual %.5g %s\n", K, y,
				 q.omega / v.omega, q.derivativeMps * K / v.omega, q.decayPerS / v.omega, residue,
				 ok ? "ok" : "lost" );
}
int main() {
	std::setvbuf( stdout, nullptr, _IONBF, 0 );
	int bins[12][2]{};
	int attempts = 0, lost = 0, other = 0, osc = 0, reverse = 0, nans = 0, fall = 0;
	double emax = 0, maxerror = 0, badY = 0, badK = 0;
	for ( int i = 0; i <= 180; ++i ) {
		const double K = .0002 * std::pow( 10., i * std::log10( 10. / .0002 ) / 180. );
		const double k = K;
		double first = 0, last = 0;
		bool closed = false;
		for ( int j = 0; j <= 300; ++j ) {
			double y = .002 * std::exp( double( j ) / 300. * std::log( 300. / .002 ) );
			const double norm = std::sqrt( K * std::tanh( K ) );
			const double nu = y * norm / ( 1. + K * K );
			const M::Inputs v( k, 1., 1., 1., 0., nu );
			bool ok;
			double residual;
			auto r = M::finite( v, &ok, &residual );
			++attempts;
			emax = std::max( emax, residual );
			if ( !ok ) {
				int bin = std::clamp( int( std::log2( y ) + 6 ), 0, 11 );
				if ( bins[bin][0]++ == 0 )
					report( K, y );
				++lost;
				continue;
			}
			if ( !std::isfinite( r.omega + r.derivativeMps + r.decayPerS ) || !( r.decayPerS > 0 ) ||
				 r.omega < 0 || r.omega > norm * 1.001 ) {
				if ( ++nans <= 5 )
					report( K, y );
			}
			if ( !r.propagating() ) {
				if ( !closed ) {
					first = y;
					closed = true;
				}
				if ( last > 0 && r.decayPerS > last * 1.00001 ) {
					if ( ++fall <= 6 )
						report( K, y );
				}
				last = r.decayPerS;
				continue;
			}
			if ( closed ) {
				if ( ++other <= 10 )
					report( K, y );
			}
			++osc;
			if ( r.derivativeMps < 0 )
				++reverse;
			const double eps = .0002;
			auto l = M::finite( M::Inputs( k * ( 1. - eps ), 1., 1., 1., 0., nu ) );
			auto h = M::finite( M::Inputs( k * ( 1. + eps ), 1., 1., 1., 0., nu ) );
			if ( l.omega * h.omega > 0 && r.omega > .15 * norm ) {
				double error = std::abs( r.derivativeMps * k - ( h.omega - l.omega ) / ( 2. * eps ) ) / norm;
				if ( error > maxerror ) {
					maxerror = error;
					badK = K;
					badY = y;
				}
			}
		}
		if ( i % 18 == 0 )
			std::printf( "K %.6f extinction bracket %.9g\n", K, first );
	}
	for ( int n = 0; n < 12; n++ )
		if ( bins[n][0] )
			printf( "Miss log2 Y %d lost %d\\n", n - 6, bins[n][0] );
	printf( "Root sweep %d oscillatory %d reverse %d missed %d positive return %d bad %d slow branch %d "
			"residual %.8g derivative %.8g K %.8g Y %.8g\n",
			attempts, osc, reverse, lost, other, nans, fall, emax, maxerror, badK, badY );
	for ( float depth : { .001f, .01f, .2f, 2.f } ) {
		for ( float wavelength : { .005f, .02f, .1f, 1.f } ) {
			printf( "h=%g λ=%g", depth, wavelength );
			for ( auto& l : engine::physics::thermo::catalog::all ) {
				auto a = evaluate( l, 293.15, 101325. );
				M::Inputs arg( 2. * std::numbers::pi / wavelength, depth, 9.80665, a.densityKgM3, a.tensionNm,
							   a.viscosityPaS );
				auto r = arg.kh > 8 ? M::deep( arg ) : M::finite( arg );
				printf( " [%g/%g]", r.omega, r.decayPerS );
			}
			printf( "\n" );
		}
	}
	if ( lost || other || nans || fall || emax > 1.e-7 || maxerror > .001 )
		throw std::logic_error( "Viscous modes" );
}
