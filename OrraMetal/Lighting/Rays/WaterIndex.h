#pragma once
#include <cmath>
#include <stdexcept>

namespace orra::lighting::refraction {
// IAPWS R9-97, eq. 1 and table 1. Pressure and phase selection are
// upstream. Supply the density of the water phase, not the bulk density
// of a cell containing gas, solids, or a fractional liquid inventory.
struct WaterState {
	double temperatureK, densityKgM3;
};

inline double absoluteIndex( WaterState s, double wavelengthNm ) {
	// Check input rather than clamping a non-water material into range.
	if ( !( s.temperatureK >= 261.15 && s.temperatureK <= 773.15 && s.densityKgM3 >= 0.0 &&
			s.densityKgM3 <= 1060. && wavelengthNm >= 200. && wavelengthNm <= 1100. ) )
		throw std::domain_error( "Water state or wavelength outside IAPWS R9-97" );
	const double t = s.temperatureK / 273.15, r = s.densityKgM3 / 1000.;
	const double l = wavelengthNm / 589., l2 = l * l;
	constexpr double uv = .2292020, ir = 5.4329374;
	const double x =
		r * ( .244257733 + .00974634476 * r - .00373234996 * t + .000268678472 * l2 * t + .00158920570 / l2 +
			  .00245934259 / ( l2 - uv * uv ) + .900704920 / ( l2 - ir * ir ) - .0166626219 * r * r );
	return std::sqrt( ( 1. + 2. * x ) / ( 1. - x ) );
}

// The direction, critical cone, and scalar phase tables must agree on
// the relative index. OIML R 142-1:2025, standard air at the Na doublet.
// RGB absorption uses the three wavelengths declared in Transport.h.
inline constexpr double standardAir = 1.0002719;
inline double inAir( WaterState s, double exteriorIndex = standardAir ) {
	const double liquid = absoluteIndex( s, 589.3 );
	if ( !( exteriorIndex >= 1. && exteriorIndex < liquid ) )
		throw std::domain_error( "Invalid transmitting air/water interface" );
	return liquid / exteriorIndex;
}
} // namespace orra::lighting::refraction
