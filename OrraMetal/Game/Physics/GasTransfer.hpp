#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/Air.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace orra::physics::gas {
// Gas-side conductance for a moving grain. These dry-air reference
// coefficients and operation order are shared with the carrier solver.
inline constexpr float viscosityPaS = 1.81e-5f, conductivityWmK = .026f, prandtlRoot = .892f;
inline float convection( float densityKgM3, float diameterM, float speedMps ) {
	const float reynolds = densityKgM3 * diameterM * speedMps / viscosityPaS;
	return conductivityWmK * ( 2.f + .6f * prandtlRoot * std::sqrt( reynolds ) ) / diameterM;
}
enum class Geometry { Sphere, Film };
struct Surface {
	// Diameter for a sphere. For film use the exposed streamwise length,
	// shared across quadrature patches, and this patch's actual wet area.
	double lengthM{}, areaM2{}, slipMps{};
	Geometry geometry{};
};
struct Ambient {
	double kelvin{}, pressurePa{}, waterPa{}, densityKgM3{};
};
struct Demand {
	// Positive heat goes into the condensed mass. Evaporation is a
	// capacity only. The enthalpy owner resolves the actual vapor.
	double heatJ{}, evaporationKg{};
};
inline Ambient ambient( float celsius, float rh, double pressurePa = column.pressurePa ) {
	const double local = airDensityKgM3( celsius, rh );
	if ( !( pressurePa >= 1000. && pressurePa <= 1.e7 ) )
		throw std::invalid_argument( "Gas pressure" );
	const double k = 273.15 + double( celsius );
	// Relative humidity uses liquid water at the gas temperature.
	ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidProperties" );
	ORRA_MARK_MODULE_RAN( "Physics/Thermo/WaterEquation" );
	const double steam = std::min( pressurePa, double( rh ) * liquids::vapor( liquids::fresh.data, k ) );
	const double density = pressurePa == column.pressurePa
							   ? local
							   : ( ( pressurePa - steam ) / column.dryR + steam / column.vapourR ) / k;
	return { k, pressurePa, steam, density };
}
namespace detail {
inline double diffusion( const liquids::Data& d, double filmK, double pa ) {
	// m^2/s. The integrated-law profiles use a glycerol estimate in
	// nitrogen. Switch to measured molecular diffusivities as more
	// solvents receive gas transport data.
	const double atm = liquids::atmospherePa / pa;
	switch ( liquids::VaporLaw( d.vaporLaw ) ) {
		case liquids::VaporLaw::Nonvolatile:
			return 0.;
		case liquids::VaporLaw::Water:
			return 2.178e-5 * std::pow( filmK / 273.15, 1.81 ) * atm;
		case liquids::VaporLaw::Ethanol:
			return 1.29e-5 * std::pow( filmK / 298., 1.75 ) * atm;
		case liquids::VaporLaw::Integrated:
			return 7.63e-6 * std::pow( filmK / 298., 1.75 ) * atm;
	}
	throw std::invalid_argument( "Unknown vapor transport" );
}
inline double transfer( Geometry g, double sqrtRe, double cubeRoot ) {
	if ( g == Geometry::Sphere )
		return 2. + .6 * sqrtRe * cubeRoot;
	// Horizontal film. Keep the larger of the static circular patch
	// limit and the laminar plate result. They describe the same flux.
	return std::max( 8. / std::numbers::pi, .664 * sqrtRe * cubeRoot );
}
} // namespace detail
inline Demand demand( const liquids::Profile& p, const liquids::Phase& phase, const Ambient& air, Surface s,
					  double seconds ) {
	const double m = phase.liquidKg + phase.iceKg;
	if ( !( std::isfinite( seconds + s.areaM2 + s.lengthM + s.slipMps + m + phase.kelvin ) && seconds >= 0. &&
			s.areaM2 >= 0. && s.lengthM >= 0. && s.slipMps >= 0. && phase.liquidKg >= 0. && phase.iceKg >= 0. &&
			( s.geometry == Geometry::Sphere || s.geometry == Geometry::Film ) ) )
		throw std::invalid_argument( "Gas interface" );
	if ( !seconds || !s.areaM2 || !m )
		return {};
	if ( !( s.lengthM > 0. && phase.kelvin > 0. && air.kelvin > 0. && air.pressurePa >= 1000. &&
			air.pressurePa <= 1.e7 && air.densityKgM3 > 0. && air.waterPa >= 0. &&
			air.waterPa <= air.pressurePa && p.uuid && p.data.cpJkgK > 0. ) )
		throw std::invalid_argument( "Invalid gas parcel" );
	const double sqrtRe = std::sqrt( air.densityKgM3 * s.lengthM * s.slipMps / viscosityPaS );
	const double factor = seconds * s.areaM2 / s.lengthM;
	// A finite isothermal body relaxes exponentially over this interval.
	// Reference cp bounds an explicit heat proposal. The same signed
	// proposal can thaw a frozen interface. No ice mass evaporates.
	const double capacity = m * p.data.cpJkgK;
	const double conductance = factor * conductivityWmK * detail::transfer( s.geometry, sqrtRe, prandtlRoot );
	Demand out{};
	out.heatJ = capacity * ( air.kelvin - phase.kelvin ) * ( -std::expm1( -conductance / capacity ) );
	if ( !phase.liquidKg || !p.data.vaporLaw )
		return out;
	auto d = p.data;
	d.salinityGkg = float( phase.salinityGkg );
	const double surfacePa = std::min( air.pressurePa, liquids::vapor( d, phase.kelvin ) );
	const double ambientPa = d.vaporLaw == unsigned( liquids::VaporLaw::Water ) ? air.waterPa : 0.;
	// Ideal vapor concentration. A negative gradient cannot conjure
	// condensed mass without a separate gas inventory and receipt.
	const double gradient = surfacePa / phase.kelvin - ambientPa / air.kelvin;
	if ( !( gradient > 0. ) )
		return out;
	const double filmK = .5 * ( air.kelvin + phase.kelvin );
	const double diffusivity = detail::diffusion( d, filmK, air.pressurePa );
	const double root = std::cbrt( viscosityPaS / ( air.densityKgM3 * diffusivity ) );
	const double sh = detail::transfer( s.geometry, sqrtRe, root );
	out.evaporationKg = factor * sh * diffusivity * ( d.molarKg / liquids::gasConstant ) * gradient;
	if ( !std::isfinite( out.heatJ + out.evaporationKg ) )
		throw std::overflow_error( "Gas transfer" );
	return out;
}
} // namespace orra::physics::gas
