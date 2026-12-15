#pragma once
// Ordinary water, 0.1 MPa reference. IAPWS SR6-08 (2011), tables 1–6.
// Evaluate only on a change of thermodynamic state. The derivatives
// travel with each term, so there is no numerical differencing in play.
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::physics::liquids::ordinary {
struct Law {
	double specificM3Kg, dVdP, dVdT, d2VdT2, cpJkgK, viscosityPaS, conductivityWmK, tensionNm, primitiveJkg;
	double isothermalPa() const { return -specificM3Kg / dVdP; }
	double soundMps( double kelvin ) const {
		const double adiabatic = dVdP + kelvin * dVdT * dVdT / cpJkgK;
		return specificM3Kg / std::sqrt( -adiabatic );
	}
};
struct Power {
	double value{}, first{}, second{};
	template <size_t N> static Power sum( double variable, double sign, const double ( &coefficient )[N] ) {
		Power r{};
		double p = 1;
		for ( size_t n = 0; n < N; ++n, p *= variable ) {
			const double term = coefficient[n] * p, rate = variable * .1;
			r.value += term;
			r.first += term * double( n ) * sign * rate;
			r.second += term * double( n * ( n + 1 ) ) * rate * rate;
		}
		return r;
	}
};
inline Law reference( double k ) {
	if ( !( k >= 253.15 && k <= 383.15 ) )
		throw std::domain_error( "Water outside liquid reference range" );
	const double a = 10. / ( 593. - k ), b = 10. / ( k - 232. ), x = 300. / k;
	constexpr double R = 461.51805;
	const auto h = Power::sum( a, 1., { 0., 0., 0., 0., -1.661470539e5, 2.708781640e6, 0., -1.557191544e8 } );
	const auto l = Power::sum( b, -1., { 0., 0., -.8237426256, 1.908956353, -2.017597384, .8546361348 } );
	const auto va = Power::sum( a, 1.,
								{ 1.93763157e-2, 0., 0., 0., 6.74458446e3, -2.22521604e5, 0., 1.00231247e8,
								  -1.63552118e9, 8.32299658e9 } );
	const auto vb = Power::sum(
		b, -1.,
		{ 0., 5.78545292e-3, -1.53195665e-2, 3.11337859e-2, -4.23546241e-2, 3.38713507e-2, -1.19946761e-2 } );
	const auto pa = Power::sum(
		a, 1., { 0., -7.5245878e-6, 0., -1.3767418e-2, 0., 1.0627293e1, -2.0457795e2, 1.2037414e3 } );
	const auto pb = Power::sum( b, -1.,
								{ 0., -3.1091470e-6, 0., 2.8964919e-5, -1.3112763e-4, 3.0410453e-4,
								  -3.9034594e-4, 2.3403117e-4, 0., -4.8510101e-5 } );
	const double tau = 1. - k / 647.096;
	return { R * 1.e-4 * ( va.value + vb.value ),
			 R * 1.e-9 * ( pa.value + pb.value ),
			 R * 1.e-4 * ( va.first + vb.first ),
			 R * 1.e-4 * ( va.second + vb.second ),
			 R * ( 8.983025854 - 10. * k * ( h.second + l.second ) ),
			 1.e-6 * ( 280.68 * std::pow( x, 1.9 ) + 511.45 * std::pow( x, 7.7 ) +
					   61.131 * std::pow( x, 19.6 ) + .45903 * std::pow( x, 40. ) ),
			 1.663 * std::pow( x, 1.15 ) - 1.7781 * std::pow( x, 3.4 ) + 1.1567 * std::pow( x, 6. ) -
				 .432115 * std::pow( x, 7.6 ),
			 .2358 * std::pow( tau, 1.256 ) * ( 1. - .625 * tau ),
			 R * ( 8.983025854 * k - 10. * ( k * ( h.first + l.first ) - h.value - l.value ) ) };
}
// IAPWS SR1-86. Vapour pressure and the heat of vaporization follow
// the same saturation curve. Only use the stable vapour-liquid arc.
inline constexpr double tripleK = 273.16, criticalK = 647.096, criticalPa = 22.064e6;
struct Saturation {
	double pa, dpdT;
};
inline Saturation saturation( double k ) {
	if ( !( k >= tripleK && k < criticalK ) )
		throw std::domain_error( "No liquid-vapour saturation at this temperature" );
	const double d = 1. - k / criticalK, s = std::sqrt( d ), d2 = d * d, d3 = d2 * d;
	constexpr double a = -7.85951783, b = 1.84408259, c = -11.7866497, e = 22.6807411, f = -15.9618719,
					 h = 1.80122502;
	const double p = d * ( a + s * b + d2 * ( c + e * s ) + f * d3 + h * s * d3 * d3 );
	const double dp = a + 1.5 * b * s + 3. * c * d2 + 3.5 * e * d2 * s + 4. * f * d3 + 7.5 * h * s * d3 * d3;
	const double logReduced = p * ( criticalK / k );
	const double pa = criticalPa * std::exp( logReduced );
	return { pa, -pa * ( logReduced + dp ) / k };
}
inline double boilingK( double absolutePa ) {
	if ( !( absolutePa >= saturation( tripleK ).pa && absolutePa < criticalPa ) )
		throw std::domain_error( "No boiling point outside the liquid-vapour pressure range" );
	// Bracketed Newton. Re-solve only when ambient pressure changes,
	// or for an explicit local boiling-point observation.
	double lo = tripleK, hi = criticalK;
	double k = std::clamp( 373.15 + 28. * std::log( absolutePa / 101325. ), lo, hi - .000001 );
	for ( int i = 0; i < 52; ++i ) {
		const auto p = saturation( k );
		const double error = p.pa - absolutePa;
		if ( std::abs( error ) < 1.e-10 * absolutePa )
			return k;
		if ( error > 0 )
			hi = k;
		else
			lo = k;
		const double next = k - error / p.dpdT;
		k = next > lo && next < hi ? next : .5 * ( hi + lo );
	}
	return .5 * ( lo + hi );
}
inline double latentJkg( double k ) {
	const auto s = saturation( k );
	const double d = 1. - k / criticalK, x = std::cbrt( d );
	const double l = 1. + 1.99274064 * x + 1.09965342 * x * x - .510839303 * std::pow( x, 5. ) -
					 1.75493479 * std::pow( x, 16. ) - 45.5170352 * std::pow( x, 43. ) -
					 6.74694450e5 * std::pow( x, 110. );
	const double v = -2.03150240 * x - 2.68302940 * x * x - 5.38626492 * std::pow( x, 4. ) -
					 17.2991605 * d * d * d - 44.7586581 * std::pow( d, 37. / 6. ) -
					 63.9201063 * std::pow( d, 71. / 6. );
	return k * s.dpdT * ( std::exp( -v ) - 1. / l ) / 322.;
}
} // namespace orra::physics::liquids::ordinary
