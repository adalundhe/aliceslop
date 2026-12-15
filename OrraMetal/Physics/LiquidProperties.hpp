#pragma once
#include "WaterEquation.hpp"
#include "Resources/Generated/LiquidMaterial.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace orra::physics::liquids {
using Data = resources::LiquidMaterial::Data;
using Profile = Resource<Data>;
inline constexpr const auto& fresh = resources::LiquidMaterial::FreshWater;
inline constexpr double atmospherePa = 101325.;
enum class VaporLaw : uint32_t { Nonvolatile, Water, Ethanol, Integrated };
enum class ViscosityLaw : uint32_t { Water, Andrade, Glycerol, Kinematic };
enum class Family : uint32_t { Aqueous = 1, Expansion = 2 };

// A pressure is absolute unless specifically marked as a gauge value.
// A zero phase threshold denotes a missing transition in this material's
// range. It is never interpreted as a transition at zero kelvin.
struct Properties {
	double kelvin{}, pressurePa{}, densityKgM3{}, viscosityPaS{}, tensionNm{}, bulkPa{}, expansionPerK{};
	double cpJkgK{}, conductivityWmK{}, boilingK{}, freezingK{}, latentJkg{}, fusionJkg{}, vaporPa{};
	double refractiveIndex{};
	bool fitted{}, subcooledExtension{};
	bool vaporCurve() const { return boilingK > 0; }
	bool solidCurve() const { return freezingK > 0; }
	bool superheated() const { return vaporCurve() && kelvin >= boilingK; }
	bool belowFusion() const { return solidCurve() && kelvin < freezingK; }
	double kinematicM2S() const { return viscosityPaS / densityKgM3; }
	double diffusivityM2S() const { return conductivityWmK / ( densityKgM3 * cpJkgK ); }
	double prandtl() const { return viscosityPaS * cpJkgK / conductivityWmK; }
	double capillaryLengthM( double acceleration ) const {
		if ( !( acceleration >= 0 && std::isfinite( acceleration ) ) )
			throw std::invalid_argument( "Liquid acceleration" );
		return acceleration > 0 ? std::sqrt( tensionNm / ( densityKgM3 * acceleration ) )
								: std::numeric_limits<double>::infinity();
	}
};
struct AtDepth {
	double gaugePa{}, absolutePa{}, densityKgM3{}, columnKgM2{};
};
// Integrate dp/dz=rho(p)*g through an isothermal column. The volume
// derivative is frozen at the reference state, not the pressure gradient.
// Use the conjugate root to retain the head of a sub-millimetre film.
inline AtDepth head( const Properties& surface, double depthM, double downMps2 ) {
	if ( !( depthM >= 0 && depthM <= 20000 && downMps2 >= 0 && downMps2 <= 1.e4 && surface.bulkPa > 0 &&
			surface.densityKgM3 > 0 && surface.pressurePa > 0 &&
			std::isfinite( surface.bulkPa + surface.densityKgM3 + surface.pressurePa ) ) )
		throw std::invalid_argument( "Liquid pressure column" );
	const double m = surface.densityKgM3 * depthM;
	const double load = m * downMps2, ratio = load / surface.bulkPa;
	if ( !( ratio < .02 ) )
		throw std::domain_error( "Column exceeds low compression model" );
	const double v = std::sqrt( 1. - 2. * ratio ), f = 2. / ( 1. + v ), gauge = load * f;
	return { gauge, surface.pressurePa + gauge, surface.densityKgM3 / v, m * f };
}
inline bool valid( const Data& p ) {
	const bool water = p.law == unsigned( Family::Aqueous );
	if ( !water && p.law != unsigned( Family::Expansion ) )
		return false;
	if ( ( p.vaporLaw == unsigned( VaporLaw::Water ) ) != water ||
		 ( p.viscosityLaw == unsigned( ViscosityLaw::Water ) ) != water )
		return false;
	const auto finite = []( double x ) { return std::isfinite( x ); };
	return p.minK > 0 && p.minK <= p.referenceK && p.referenceK <= p.maxK && p.maxK < 2000 &&
		   p.salinityGkg >= 0 && p.salinityGkg <= ( water ? 42.f : 0.f ) && p.densityKgM3 > 0 &&
		   p.densityKgM3 <= 1.e5f && p.bulkPa > 0 && finite( p.bulkPa ) && p.viscosityPaS > 0 &&
		   finite( p.viscosityPaS ) && p.viscosityActivationK >= 0 && finite( p.viscosityActivationK ) &&
		   p.viscosityLaw <= unsigned( ViscosityLaw::Kinematic ) &&
		   p.vaporLaw <= unsigned( VaporLaw::Integrated ) && p.cpJkgK > 0 && finite( p.cpJkgK ) &&
		   p.conductivityWmK > 0 && finite( p.conductivityWmK ) && p.tensionNm > 0 && finite( p.tensionNm ) &&
		   finite( p.expansionPerK ) && finite( p.cpSlope ) && finite( p.conductivitySlope ) &&
		   finite( p.tensionSlopeNmK ) && p.refractiveIndex >= 1 && p.refractiveIndex < 10 &&
		   ( ( p.freezingK == 0 && p.fusionJkg == 0 ) ||
			 ( p.freezingK > 0 && p.freezingK < 2000 && p.fusionJkg > 0 && finite( p.fusionJkg ) ) ) &&
		   ( ( !p.vaporLaw && p.boilReferenceK == 0 && p.latentJkg == 0 ) ||
			 ( p.vaporLaw && p.boilReferenceK > p.freezingK && p.boilReferenceK < 2000 && p.latentJkg > 0 &&
			   finite( p.latentJkg ) && p.molarKg > 0 && finite( p.molarKg ) ) );
}
// Dissolved solids lower the partial pressure of water. Use one
// activity for both the ambient flux and the bubble-point inversion.
inline double activity( double s ) {
	return std::exp( -4.58180e-4 * s - 2.04430e-6 * s * s );
}
inline double freezing( const Data& d, double pa ) {
	if ( d.law != unsigned( Family::Aqueous ) )
		return d.freezingK;
	const double s = d.salinityGkg;
	if ( s == 0 )
		return 273.1525 - 7.43e-8 * ( pa - atmospherePa );
	// UNESCO 44, practical salinity and sea pressure (dbar).
	const double sp = s * ( 35. / 35.16504 );
	return 273.15 + sp * ( -.0575 + .001710523 * std::sqrt( sp ) - .0002154996 * sp ) -
		   7.53e-8 * ( pa - atmospherePa );
}
// Authored temperatures are stored as f32 K to 1 mK precision.
// Restore their decimal endpoints before applying validity checks.
inline double sourceK( float k ) {
	return std::round( double( k ) * 1000. ) / 1000.;
}
// Pokki et al., JCED, pure ethanol vapour pressure, DIPPR 101.
// A continuous saturation curve avoids branch jumps at record boundaries.
inline double ethanolLogPa( double k ) {
	return 73.304 - 7122.3 / k - 7.1424 * std::log( k ) + 2.8853e-6 * k * k;
}
inline double ethanolBoilK( double pa ) {
	constexpr double maxK = 513.9;
	const double v = std::log( pa );
	if ( !( v >= ethanolLogPa( 159. ) && v <= ethanolLogPa( maxK ) ) )
		throw std::domain_error( "Ethanol pressure range" );
	double lo = 159., hi = maxK, x = 351.45;
	for ( int i = 0; i < 32; ++i ) {
		const double y = ethanolLogPa( x ) - v;
		if ( std::abs( y ) < 1.e-12 )
			return x;
		if ( y < 0. )
			lo = x;
		else
			hi = x;
		const double next = x - y / ( 7122.3 / ( x * x ) - 7.1424 / x + 2. * 2.8853e-6 * x );
		x = ( next > lo && next < hi ) ? next : .5 * ( lo + hi );
	}
	throw std::domain_error( "Ethanol saturation did not converge" );
}
inline constexpr double gasConstant = 8.31446261815324;
inline double boiling( const Data& d, double pa ) {
	if ( !( pa > 0 && std::isfinite( pa ) ) )
		throw std::invalid_argument( "Absolute pressure required" );
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Nonvolatile:
			return 0;
		case VaporLaw::Water:
			return ordinary::boilingK( pa / activity( d.salinityGkg ) );
		case VaporLaw::Ethanol:
			return ethanolBoilK( pa );
		case VaporLaw::Integrated: {
			const double t = 1. / d.boilReferenceK - gasConstant * std::log( pa / atmospherePa ) /
														 ( double( d.molarKg ) * d.latentJkg );
			if ( !( t > 0 ) )
				throw std::domain_error( "Vapour pressure out of range" );
			return 1. / t;
		}
	}
	throw std::invalid_argument( "Unknown vapor law" );
}
inline double vapor( const Data& d, double k ) {
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Nonvolatile:
			return 0;
		case VaporLaw::Water: {
			// Extension over supercooled liquid only. No sublimation.
			const auto a = activity( d.salinityGkg );
			if ( k >= ordinary::tripleK )
				return a * ordinary::saturation( k ).pa;
			const double t = k - 273.15;
			return a * 611.21 * std::exp( ( 18.678 - t / 234.5 ) * t / ( 257.14 + t ) );
		}
		case VaporLaw::Ethanol:
			return std::exp( ethanolLogPa( k ) );
		case VaporLaw::Integrated:
			return atmospherePa * std::exp( double( d.latentJkg ) * d.molarKg / gasConstant *
											( 1. / d.boilReferenceK - 1. / k ) );
	}
	throw std::invalid_argument( "Unknown vapor law" );
}
inline double latent( const Data& d, double k ) {
	switch ( VaporLaw( d.vaporLaw ) ) {
		case VaporLaw::Water:
			return ordinary::latentJkg( std::max( ordinary::tripleK, k ) );
		case VaporLaw::Ethanol: {
			const double t = std::max( 298., k ) / 513.9;
			return 50430. * std::exp( .4475 * t ) * std::pow( 1. - t, .4989 ) / d.molarKg;
		}
		case VaporLaw::Integrated:
			return d.latentJkg;
		default:
			return 0;
	}
}
// Differences from the pure solvent. Concentrations are entered once
// as g per kg solution. The viscosity regression takes kg per kg.
inline double salineCp( double k, double s ) {
	const double t = k + .00025 * ( k - 273.15 ), q = s * s;
	const double a = 5.328 - .0976 * s + .000404 * q, b = -.006913 + .0007351 * s - 3.15e-6 * q;
	const double c = 9.6e-6 - 1.927e-6 * s + 8.23e-9 * q, d = 2.5e-9 + 1.666e-9 * s - 7.125e-12 * q;
	return 1000. * ( a + t * ( b + t * ( c + t * d ) ) );
}
inline double saltDensity( double t, double s ) {
	const double w = .001 * s;
	return w * ( 802. - 2.001 * t + .01677 * t * t - 3.060e-5 * t * t * t - 1.613e-5 * w * t * t );
}
inline void solution( Properties& r, const Data& d ) {
	const double k = r.kelvin, s = d.salinityGkg, c = k - 273.15, w = .001 * s;
	const auto pure = ordinary::reference( k );
	const double rho = 1. / pure.specificM3Kg + saltDensity( c, s );
	const double v0 = 1. / rho;
	const double bulk = pure.isothermalPa() * ( 1. + .0015 * s );
	const double v = v0 * ( 1. - ( r.pressurePa - 1.e5 ) / bulk );
	r.densityKgM3 = 1. / v;
	r.bulkPa = bulk - ( r.pressurePa - 1.e5 );
	const double rhoRate = -pure.dVdT / ( pure.specificM3Kg * pure.specificM3Kg ) +
						   w * ( -2.001 + .03354 * c - 9.18e-5 * c * c - 3.226e-5 * w * c );
	r.expansionPerK = -rhoRate / rho;
	r.viscosityPaS =
		pure.viscosityPaS *
		( 1. + w * ( 1.541 + .01998 * c - 9.52e-5 * c * c + w * ( 7.974 - .07561 * c + 4.724e-4 * c * c ) ) );
	r.tensionNm = pure.tensionNm * ( 1. + s * ( 3.766e-4 + 2.347e-6 * c ) );
	r.cpJkgK = pure.cpJkgK - k * pure.d2VdT2 * ( r.pressurePa - 1.e5 );
	if ( s > 0 )
		r.cpJkgK += salineCp( k, s ) - salineCp( k, 0 );
	r.conductivityWmK = pure.conductivityWmK / ( 1. + .00022 * s );
	r.subcooledExtension = k < ordinary::tripleK;
	r.fitted = s > 0 || r.pressurePa > 3.e5 || r.pressurePa < .05e6;
}
inline Properties evaluate( const Profile& profile, double kelvin, double absolutePa ) {
	const Data& d = profile.data;
	if ( !profile.uuid || !valid( d ) ||
		 !( kelvin >= sourceK( d.minK ) && kelvin <= sourceK( d.maxK ) && absolutePa >= 1000. &&
			absolutePa <= 1.e7 ) )
		throw std::domain_error( "Invalid liquid property state" );
	Properties r{};
	r.kelvin = kelvin;
	r.pressurePa = absolutePa;
	r.refractiveIndex = d.refractiveIndex;
	r.freezingK = freezing( d, absolutePa );
	r.boilingK = boiling( d, absolutePa );
	r.fusionJkg = d.fusionJkg;
	r.latentJkg = latent( d, kelvin );
	r.vaporPa = vapor( d, kelvin );
	if ( d.law == unsigned( Family::Aqueous ) )
		solution( r, d );
	else {
		const double dt = kelvin - sourceK( d.referenceK ), pressure = absolutePa - atmospherePa;
		const double relativeVolume = 1. + dt * d.expansionPerK;
		r.bulkPa = d.bulkPa - pressure;
		r.densityKgM3 = d.densityKgM3 / ( relativeVolume * ( 1. - pressure / d.bulkPa ) );
		r.expansionPerK = d.expansionPerK / relativeVolume;
		r.viscosityPaS = d.viscosityPaS *
						 std::exp( d.viscosityActivationK * ( 1. / kelvin - 1. / sourceK( d.referenceK ) ) );
		if ( d.viscosityLaw == unsigned( ViscosityLaw::Kinematic ) )
			r.viscosityPaS *= r.densityKgM3 / d.densityKgM3;
		if ( d.viscosityLaw == unsigned( ViscosityLaw::Glycerol ) ) {
			double t = kelvin - 273.15;
			r.viscosityPaS = 12.1 * std::exp( ( t - 1233. ) * t / ( 9900. + 70. * t ) );
		}
		r.tensionNm = d.tensionNm + d.tensionSlopeNmK * dt;
		r.conductivityWmK = d.conductivityWmK + d.conductivitySlope * dt;
		r.cpJkgK = d.cpJkgK + d.cpSlope * dt;
		r.fitted = true;
	}
	if ( !( r.conductivityWmK > 0 && r.tensionNm > 0 && r.cpJkgK > 0 && r.viscosityPaS > 0 &&
			r.densityKgM3 > 0 && r.bulkPa > 0 &&
			( !d.vaporLaw || ( r.boilingK > r.freezingK && r.vaporPa > 0 && r.latentJkg > 0 ) ) &&
			std::isfinite( r.conductivityWmK + r.tensionNm + r.cpJkgK + r.viscosityPaS + r.densityKgM3 +
						   r.bulkPa + r.latentJkg + r.freezingK + r.boilingK + r.vaporPa + r.expansionPerK ) ) )
		throw std::domain_error( "Degenerate material model" );
	return r;
}
} // namespace orra::physics::liquids
