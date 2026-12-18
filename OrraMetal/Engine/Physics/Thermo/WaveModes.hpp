#pragma once
// Linear modes of a Newtonian liquid on a rigid, no-slip bed with
// shear-free upper surface. Ghahraman & Bene (2023), eqs. 27 and 34.
// SI: k in rad/m. A mode with no oscillation can still relax.
#include <algorithm>
#include <cmath>
#include <complex>
#include <stdexcept>
#include <limits>
#include <numbers>

namespace engine::physics::thermo {
struct Dispersion {
	float omega{}, groupMps{}, decayPerS{};
	// Signed derivative of the mode frequency. An outgoing impulse
	// envelope cannot use a negative derivative as an outward speed.
	float derivativeMps{}, restoringPerS{};
	bool propagating() const { return omega > 0; }
	// A slow pole and a compensating fast pole match the measured
	// launch velocity and the static compliance. This two-mode closure
	// keeps a dimple local even when the contact is already gone.
	void settle( float& cm, float& residualCmS, float capCm, float seconds ) const {
		if ( !( seconds > 0 && decayPerS > 0 ) )
			return;
		const double slow = decayPerS;
		const double fast = std::max( slow, double( restoringPerS ) * restoringPerS / slow );
		const double dx = ( fast - slow ) * seconds;
		const double gain = dx > 0. ? -std::expm1( -dx ) / dx : 1.;
		const double height = ( cm + seconds * gain * residualCmS ) * std::exp( -slow * seconds );
		residualCmS = float( residualCmS * std::exp( -fast * seconds ) );
		cm = float( capCm > 0.f ? std::min( double( capCm ), height ) : height );
	}
};
namespace modes {
using Complex = std::complex<double>;
inline Dispersion result( double w, double d, double loss ) {
	return { float( w ), float( std::max( 0., d ) ), float( loss ), float( d ) };
}
struct Inputs {
	double k, h, nu, kh, x, omega, slope, rate, chi;
	Inputs( double number, double depth, double g, double density, double tension, double viscosity )
		: k( number ), h( depth ), nu( viscosity / density ), kh( k * h ), x( kh * kh ) {
		const double sigma = tension * k * k / density;
		const double t = std::tanh( kh );
		omega = std::sqrt( k * ( g + sigma ) * t );
		// d ln(omega_inviscid) / d ln(k) at fixed h.
		slope = .5 * ( 1. + 2. * sigma / ( g + sigma ) + kh * ( 1. - t * t ) / t );
		rate = nu / ( h * h );
		chi = rate / omega;
	}
};
inline Dispersion deep( const Inputs& q ) {
	// q' = sqrt(1+s/(nu k²)). The nontrivial decaying roots satisfy
	// (q'²+1)²-4q'+P=0. In the oscillatory case X=Re(q')² obeys
	// 4X²+4X-1/X=P. Beyond the collision, retain the slow real root.
	const double a = q.nu * q.k * q.k;
	const double p = ( q.omega / a ) * ( q.omega / a );
	constexpr double r = .68232780382801932737; // r³+r=1
	constexpr double critical = 4. * r - 1. / ( r * r );
	if ( p <= critical ) {
		double lo = 0., hi = 1. - r, y = .25 * p;
		for ( int n = 0; n < 28; ++n ) {
			const double e = y * ( 4. + y * ( -8. + y * ( 4. - y ) ) ) - p;
			if ( std::abs( e ) < 1.e-13 * p )
				break;
			if ( e < 0. )
				lo = y;
			else
				hi = y;
			const double next = y - e / ( 4. + y * ( -16. + y * ( 12. - 4. * y ) ) );
			y = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
		}
		return result( 0., 0., a * y * ( 2. - y ) );
	}
	double x = .5 * ( std::sqrt( p + 1. ) - 1. ) + .5 / ( 1. + .5 * p );
	for ( int n = 0; n < 5; ++n )
		x -= ( 4. * x * ( x + 1. ) - p - 1. / x ) / ( 8. * x + 4. + 1. / ( x * x ) );
	const double real = std::sqrt( x );
	const double beta2 = std::max( 0., x + 1. - 1. / real );
	const double w = 2. * real * std::sqrt( beta2 );
	const double decay = a * ( 2. - 1. / real );
	if ( w <= 1.e-9 )
		return result( 0., 0., decay );
	const double derivative = 1. - ( 1. / ( x * x ) + 2. / real ) / ( 8. * x + 4. + 1. / ( x * x ) );
	const double d = a / q.k * ( 2. * w + derivative * p * ( q.slope - 2. ) / w );
	return result( a * w, d, decay );
}
struct Bed {
	// z=s h²/nu. Using tanh(sqrt(u))/sqrt(u) avoids the artificial
	// imaginary-axis root Q=0. The resting z=0 root is also divided out
	// when solving. The real surface pole is on the bed side of pi/2.
	double x, t, ratio, sec, chi2;
	explicit Bed( const Inputs& q )
		: x( q.x ), t( q.kh * std::tanh( q.kh ) ), ratio( x / t ), sec( 1. / std::cosh( q.kh ) ),
		  chi2( q.chi * q.chi ) {}
	struct Term {
		Complex f, df, g, dg;
	};
	Term at( Complex z ) const {
		const auto u = x + z;
		Complex b, h, db;
		if ( std::abs( u ) < 1.e-4 ) {
			b = 1. + u * ( -1. / 3. + u * ( 2. / 15. + u * ( -17. / 315. + u * 62. / 2835. ) ) );
			db = -1. / 3. + u * ( 4. / 15. + u * ( -17. / 105. + u * ( 248. / 2835. ) ) );
			h = 1. + u * ( -.5 + u * ( 5. / 24. + u * ( -61. / 720. + u * 1385. / 40320. ) ) );
		} else {
			const auto y = std::sqrt( u );
			if ( y.real() > 36. ) {
				h = 0.;
				b = 1. / y;
			} else {
				h = 1. / std::cosh( y );
				b = std::tanh( y ) / y;
			}
			db = ( h * h - b ) / ( 2. * u );
		}
		const auto m = 8. * x * u + z * z;
		const auto material = sec * h;
		const auto c = -4. * x * ( 2. * x + z ) * material + ( 8. * x * x + 4. * x * z + z * z ) - t * m * b;
		const auto cb = -4. * x * material * ( 1. - .5 * ( 2. * x + z ) * b ) + ( 4. * x + 2. * z ) -
						t * ( ( 8. * x + 2. * z ) * b + m * db );
		const double tx = .5 * ( t / x + sec * sec );
		const auto cx = -4. * material * ( 4. * x + z - .5 * x * ( 2. * x + z ) * ( t / x + b ) ) + 16. * x +
						4. * z - ( tx * m * b + t * ( ( 16. * x + 8. * z ) * b + m * db ) );
		return { 1. - ratio * b + chi2 * c, -ratio * db + chi2 * cb, c,
				 -( 1. - ratio * tx ) * b / t - ratio * db + chi2 * cx };
	}
	bool solve( Complex start, Complex& answer, double& residual ) const {
		auto z = start;
		for ( int i = 0; i < 22; ++i ) {
			const auto a = at( z );
			const auto denom = a.df - a.f / z;
			if ( !( std::norm( denom ) > 1.e-32 ) )
				return false;
			const auto dz = a.f / denom;
			if ( !( std::norm( dz ) < 1.e10 * ( 1. + x * x ) ) )
				return false;
			z -= dz;
			if ( z.imag() < 0. )
				z = std::conj( z );
			// The output phase has a 24-bit significand. Bound both the Newton correction and the residual in
			// the original determinant.
			if ( std::norm( dz ) > 4.e-16 * std::norm( z ) ||
				 std::abs( a.f ) > 1.e-9 * ( 1. + std::abs( chi2 * a.g ) ) )
				continue;
			if ( !( z.real() < 0. && std::isfinite( z.real() + z.imag() ) ) )
				return false;
			if ( z.imag() < 1.e-8 * std::abs( z.real() ) ) {
				z = { z.real(), 0. };
				if ( x + z.real() <= -2.46740110027234 || at( z ).df.real() >= 0. )
					return false;
			}
			answer = z;
			residual = std::abs( at( z ).f ) / ( 1. + std::abs( chi2 * a.g ) );
			return true;
		}
		return false;
	}
};
inline double mobility( double kh ) {
	// Stokes solution, both capillary and gravitational relaxation.
	const double x = kh * kh;
	if ( x < 1.e-5 )
		return x * ( 1. / 3. - 22. * x / 45. );
	const double t = std::tanh( kh ), s = 1. - t * t;
	return .5 * ( 1. - kh * s / t ) / ( 1. + x * s );
}
inline Dispersion finite( const Inputs& q, bool* solved = nullptr, double* defect = nullptr ) {
	const double resistance = q.chi * ( 1. + q.x );
	const double slow = mobility( q.kh ) / ( q.x * q.chi * q.chi );
	if ( solved )
		*solved = true;
	if ( defect )
		*defect = 0.;
	if ( resistance > 48. )
		return result( 0., 0., slow * q.rate );
	Bed bed( q );
	const double p = q.kh < .1 ? 1.238 : 1.238 + .53443 * q.x;
	const double bottom = std::sqrt( 2. * q.chi ) * q.kh / ( 2. * std::sinh( 2. * q.kh ) );
	const double a = std::sinh( q.kh ), y = 4. * a * a;
	const double d = bottom + 2. * q.chi * q.x * ( y * y + 5. * y + 2. ) / ( y * ( y + 4. ) );
	const Complex wave( -d / q.chi, ( 1. - bottom ) / q.chi );
	const Complex near( -p, .75 / q.chi );
	const Complex calm( -slow, 0. );
	Complex z{};
	double e{};
	const bool ok = bed.solve( resistance >= 1.5  ? calm
							   : resistance < .45 ? wave
												  : near,
							   z, e ) ||
					bed.solve( calm, z, e ) || bed.solve( wave, z, e ) || bed.solve( near, z, e );
	if ( solved )
		*solved = ok;
	if ( defect )
		*defect = e;
	if ( !ok )
		return {};
	const double decay = -z.real() * q.rate;
	if ( z.imag() == 0 )
		return result( 0., 0., decay );
	const auto a0 = bed.at( z );
	const Complex rate = ( 2. * q.slope * bed.chi2 * a0.g - 2. * q.x * a0.dg ) / a0.df;
	return result( z.imag() * q.rate, rate.imag() * q.rate / q.k, decay );
}
// Use a pressure-impulse velocity at the free surface. Keeping the
// inviscid restoring frequency separate avoids a spurious energy pole
// in the response when two propagating roots meet.
inline Dispersion surface( double k, double h, double g, double rho, double sigma, double mu ) {
	if ( !( k > 0. && h > 0. && g >= 0. && rho > 0. && sigma > 0. && mu > 0. &&
			std::isfinite( k + h + g + rho + sigma + mu ) ) )
		return {};
	const Inputs input( k, h, g, rho, sigma, mu );
	const double y = input.chi * ( 1. + input.x );
	Dispersion out;
	if ( input.kh > 10. )
		out = deep( input );
	else if ( y < 1.e-5 ) {
		// Leading weak-damping expansion (eq.42) below the resolution
		// of the single precision phase. Keep the real bed correction.
		const double kh = input.kh;
		const double b = std::sqrt( 2. * input.nu * input.omega ) * k / ( 2. * std::sinh( 2. * kh ) );
		const double u = 4. * std::sinh( kh ) * std::sinh( kh );
		const double loss = b + 2. * input.nu * k * k * ( ( u * u + 5. * u + 2. ) / ( u * ( u + 4. ) ) );
		const double slope =
			input.omega * input.slope / k - b * ( 1. + .5 * input.slope - 2. * kh / std::tanh( 2. * kh ) ) / k;
		out = result( input.omega - b, slope, loss );
	} else
		out = finite( input );
	if ( !( out.decayPerS > 0 && std::isfinite( out.omega + out.derivativeMps + out.decayPerS ) ) )
		throw std::domain_error( "Unresolved free surface mode" );
	out.restoringPerS = float( input.omega );
	// At a negative d(omega)/dk select a negative frequency for an
	// outgoing ring. At coalescence the derivative is unbounded for
	// a monochromatic wave. Resolve the finite support of a packet
	// before using such a derivative for energy transport.
	if ( out.propagating() ) {
		out.groupMps = std::abs( out.derivativeMps );
		if ( out.groupMps > 2. * input.omega / k ) {
			const double s = .18;
			auto absolute = [&]( double r ) {
				const Inputs neighbour( k * r, h, g, rho, sigma, mu );
				return neighbour.kh > 10. ? deep( neighbour ).omega : finite( neighbour ).omega;
			};
			out.groupMps = float( std::abs( absolute( 1. + s ) - absolute( 1. - s ) ) / ( 2. * s * k ) );
		}
	}
	return out;
}
} // namespace modes
} // namespace engine::physics::thermo
