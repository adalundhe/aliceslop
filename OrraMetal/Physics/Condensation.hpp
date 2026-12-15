#pragma once
#include "Storm.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace orra::physics::field::moist {
// Liquid water equilibrium of a vent mixing into humid air at one
// atmosphere. Water vapour carries mass and heat but no lens area.
constexpr double pressurePa = 101325.;
constexpr double liquidK = 273.15;
constexpr double Rd = 287.05, Rv = 461.5;
constexpr double dryCp = 1005., vapourCp = 1850., latentJkg = 2.48e6;
inline double saturationPa( double c ) {
	if ( c >= 100. )
		return pressurePa;
	if ( c > 60. ) {
		// Extrapolating the meteorological curve to hot exhaust would
		// overstate the vapour pressure near boiling. Use the steam curve.
		const double T = c + liquidK;
		const double x = 1. - T / 647.096;
		const double root = std::sqrt( x );
		const double a =
			-7.85951783 + 1.84408259 * root +
			x * x * ( -11.7866497 + 22.6807411 * root + x * ( -15.9618719 + 1.80122502 * x * x * x * root ) );
		return std::min( pressurePa, 22.064e6 * std::exp( ( 647.096 / T ) * x * a ) );
	}
	return 611.2 * double( weather::saturationRatio( float( c ) ) );
}
inline double waterPerDry( double ePa ) {
	return ( Rd / Rv ) * ePa / std::max( 1.e-7, pressurePa - ePa );
}
inline double maxVapourKg( double volumeM3, double kelvin ) {
	return volumeM3 * saturationPa( kelvin - liquidK ) / ( Rv * kelvin );
}
struct Exhaust {
	// Per unit dry air mass measured at the mouth. A zero ratio is the
	// pre-condensed, liquid injection contract (not a gas source).
	float ratio{};
	static Exhaust source( double waterKg, double volumeM3, double K ) {
		if ( !( volumeM3 > 0 ) )
			return {};
		const double partial = waterKg * Rv * K / volumeM3;
		if ( !( partial > 0 && partial <= pressurePa * ( 1. + 1.e-6 ) ) )
			throw std::logic_error( "Impossible exhaust pressure" );
		return { float( waterPerDry( std::min( partial, pressurePa ) ) ) };
	}
};
// Mass fraction of the source parcel after dilution. Added ambient
// air supplies sensible heat and humidity. Condensation warms the mix.
// Solve qv+ql=qt and cp*(T-Tu)=L*ql together on the physical interval.
struct Environment {
	double q{}, airC{};
	Environment( float c, float humidity ) : q( waterPerDry( saturationPa( c ) * humidity ) ), airC( c ) {}
	double condensed( double sourceQ, double fraction, double excessK ) const {
		if ( sourceQ == 0. )
			return 1.;
		if ( fraction <= 0. )
			return 0.;
		const double sourceDry = fraction / ( 1. + sourceQ );
		const double entrained = ( 1. - fraction ) / ( 1. + q );
		const double totalDry = sourceDry + entrained;
		const double supplied = sourceQ * sourceDry / totalDry;
		const double qt = supplied + q * ( entrained / totalDry );
		const double t = airC + excessK;
		if ( t >= 100. )
			return 0.;
		const double qs = waterPerDry( saturationPa( t ) );
		if ( qt <= qs )
			return 0.;
		const double rate = latentJkg / ( dryCp + vapourCp * qt );
		double lo = 0., hi = std::min( { qt - qs, supplied, ( 100. - t ) / rate } );
		for ( int i = 0; i < 15; ++i ) {
			const double mid = ( lo + hi ) * .5;
			if ( qt - mid > waterPerDry( saturationPa( t + rate * mid ) ) )
				lo = mid;
			else
				hi = mid;
		}
		return std::min( 1., ( lo + hi ) * .5 / supplied );
	}
};
} // namespace orra::physics::field::moist
