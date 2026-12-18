#pragma once
#include "Game/Physics/Air.hpp"
#include "OrraVapour.h"
#include <cmath>
#include <optional>
#include <stdexcept>

namespace orra::physics::rainfall {
enum class Source : unsigned char { Measured, WetBulb, SupercooledEstimate };
struct Temperature {
	double kelvin;
	Source source;
};
// A measured falling drop supersedes the psychrometric assumption. This
// helper supplies no water, latent energy or frozen fraction. Liquid input
// rate and phase conversion remain with the precipitation and phase owners.
inline Temperature temperature( double airC, double humidity, double absolutePa = column.pressurePa,
								std::optional<double> measuredK = {} ) {
	if ( measuredK ) {
		if ( !( *measuredK > 0. && std::isfinite( *measuredK ) ) )
			throw std::invalid_argument( "Invalid rain thermometer" );
		return { *measuredK, Source::Measured };
	}
	if ( !( airC > -100. && airC < 100. && humidity >= 0. && humidity <= 1. && absolutePa > 0. &&
			std::isfinite( absolutePa ) ) )
		throw std::invalid_argument( "Invalid rain environment" );
	const auto saturation = []( double c ) { return 1000. * FOrraVapour::SaturationKPa( c ); };
	const double sv = saturation( airC );
	if ( !( sv < absolutePa ) )
		throw std::domain_error( "Rain outside moist-air pressure range" );
	// ASHRAE Fundamentals ch.1 eqs. 20 and 33 (SI). For a falling liquid
	// drop use the liquid branch continuously through zero Celsius. A negative
	// estimate is explicitly supercooled pending the phase owner's solve.
	const auto ratio = [&]( double pv ) { return .621945 * pv / ( absolutePa - pv ); };
	const double humidityRatio = ratio( humidity * sv );
	const auto residual = [&]( double c ) {
		return ( 2501. - 2.326 * c ) * ratio( saturation( c ) ) - 1.006 * ( airC - c ) -
			   humidityRatio * ( 2501. + 1.86 * airC - 4.186 * c );
	};
	double low = -100., high = airC;
	if ( humidity < 1. ) {
		if ( residual( low ) > 0. )
			throw std::domain_error( "Wet bulb outside supported range" );
		for ( unsigned i = 0; i < 25; ++i ) {
			const double m = ( low + high ) * .5;
			if ( residual( m ) > 0. )
				high = m;
			else
				low = m;
		}
	} else
		low = high;
	const double wet = ( low + high ) * .5;
	return { 273.15 + wet, wet < 0. ? Source::SupercooledEstimate : Source::WetBulb };
}
} // namespace orra::physics::rainfall
