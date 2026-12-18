#pragma once
#include "Game/Physics/GasTransfer.hpp"
#include "Resources/Generated/BasinAtmosphere.hpp"

namespace orra::physics::basin {
using Calibration = resources::BasinAtmosphere::Data;
constexpr const auto& estuary = resources::BasinAtmosphere::Estuary.data;
// Open-surface inputs are radiometric. A shadow affects the direct
// term only. Wet-sky cover, ventilation and thermal view are distinct.
struct Sky {
	double globalWm2{}, diffuseWm2{}, longwaveWm2{};
};
struct Exposure {
	double sun{}, sky{}, enclosureK{};
};
struct Patch {
	// Hydraulic length is the exposed body's area/perimeter, independent
	// of its grid. Slip is the local wind relative to the moving surface.
	double lengthM{}, mobileM{}, slipMps{}, gravityMps2{};
	Exposure view{};
};
struct Flux {
	double incidentWm2{}, reflectedWm2{}, shortwaveWm2{}, transmittedWm2{};
	double infraredWm2{}, sensibleWm2{}, capacityKgM2s{};
	double totalWm2() const { return shortwaveWm2 + infraredWm2 + sensibleWm2; }
	gas::Demand over( double areaM2, double seconds ) const {
		if ( !( areaM2 >= 0 && seconds >= 0 && std::isfinite( areaM2 * seconds ) ) )
			throw std::invalid_argument( "Surface interval" );
		const auto span = areaM2 * seconds;
		return { totalWm2() * span, capacityKgM2s * span };
	}
};
inline constexpr bool unit( double u ) {
	return u >= 0 && u <= 1;
}
inline constexpr bool valid( const Calibration& c ) {
	return c.airCpJkgK > 0 && c.airCpJkgK < 1.e5 && unit( c.stanton ) && unit( c.dalton ) &&
		   unit( c.solarAlbedo ) && unit( c.iceAlbedo ) && unit( c.longwaveEmissivity ) &&
		   c.extinctionPerM >= 0 && c.extinctionPerM < 1.e6 && unit( c.diffuseShare ) &&
		   unit( c.overcastLoss ) && c.brutsaert > 0 && c.brutsaert < 10;
}
static_assert( valid( estuary ) );
inline double black( double k ) {
	const double p = k * k;
	return 5.670374419e-8 * p * p;
}
inline Sky sky( const gas::Ambient& air, double sineAltitude, double cloud, const Calibration& c = estuary ) {
	if ( !valid( c ) || !unit( cloud ) ||
		 !( sineAltitude >= -1. && sineAltitude <= 1. && air.kelvin > 0. && air.waterPa >= 0. &&
			air.waterPa <= air.pressurePa ) )
		throw std::invalid_argument( "Incident atmosphere" );
	// Haurwitz global horizontal irradiance. No lunar or exposure energy.
	const double clear = sineAltitude > 0. ? 1098. * sineAltitude * std::exp( -.059 / sineAltitude ) : 0.;
	const double total = clear * ( 1. - c.overcastLoss * cloud );
	const double share = c.diffuseShare + ( 1. - c.diffuseShare ) * cloud;
	// Brutsaert clear-sky emissivity uses hPa. Closed cloud tends to
	// the grey overcast ceiling at the atmospheric reference temperature.
	const double warm = std::min( 1., c.brutsaert * std::pow( .01 * air.waterPa / air.kelvin, 1. / 7. ) );
	return { total, total * share, black( air.kelvin ) * ( warm + ( 1. - warm ) * cloud * cloud ) };
}
namespace gas_layer {
// Horizontal free convection, upward hot plate. Using the density
// contrast includes the buoyancy of moist air at equal temperatures.
// Avoid the correlation jump by joining its asymptotes at equality.
// Below transition diffusion still carries heat without any wind.
inline double nu( double rayleigh ) {
	if ( !( rayleigh > 0. ) )
		return 1.;
	return std::max( { 1., .54 * std::sqrt( std::sqrt( rayleigh ) ), .15 * std::cbrt( rayleigh ) } );
}
inline double specific( double ratio, double partialPa, double totalPa ) {
	const double dry = totalPa - partialPa;
	return ratio * partialPa / ( dry + ratio * partialPa );
}
inline double interfaceDensity( double pressurePa, double k, double vaporPa, double molarKg ) {
	return ( ( pressurePa - vaporPa ) / column.dryR + vaporPa * molarKg / liquids::gasConstant ) / k;
}
} // namespace gas_layer
inline Flux exchange( const liquids::Profile& p, const liquids::Phase& state, const gas::Ambient& air,
					  const Sky& sun, const Patch& bed, const Calibration& c = estuary ) {
	const double mass = state.liquidKg + state.iceKg;
	if ( !( valid( c ) && state.iceKg >= 0. && state.liquidKg >= 0. && bed.mobileM >= 0. &&
			bed.gravityMps2 >= 0. && bed.slipMps >= 0. && bed.lengthM > 0. && unit( bed.view.sky ) &&
			unit( bed.view.sun ) &&
			std::isfinite( mass + state.kelvin + bed.mobileM + bed.slipMps + bed.gravityMps2 + bed.lengthM +
						   bed.view.enclosureK + sun.globalWm2 + sun.diffuseWm2 + sun.longwaveWm2 + air.kelvin +
						   air.densityKgM3 + air.pressurePa + air.waterPa ) &&
			bed.view.enclosureK > 0. && sun.globalWm2 >= sun.diffuseWm2 && sun.diffuseWm2 >= 0. &&
			sun.longwaveWm2 >= 0. && air.kelvin > 0. && air.densityKgM3 > 0. && air.pressurePa > 0. &&
			air.waterPa >= 0. && air.waterPa <= air.pressurePa ) )
		throw std::invalid_argument( "Liquid heat interface" );
	Flux out{};
	if ( !mass || !bed.mobileM )
		return out;
	if ( !( state.kelvin > 0. ) || !liquids::valid( p.data ) )
		throw std::invalid_argument( "Liquid heat state" );
	const double wet = state.liquidKg / mass;
	out.incidentWm2 = ( sun.globalWm2 - sun.diffuseWm2 ) * bed.view.sun + sun.diffuseWm2 * bed.view.sky;
	out.reflectedWm2 = out.incidentWm2 * ( c.solarAlbedo * wet + c.iceAlbedo * ( 1. - wet ) );
	const double admitted = out.incidentWm2 - out.reflectedWm2;
	out.shortwaveWm2 = -admitted * std::expm1( -c.extinctionPerM * bed.mobileM );
	out.transmittedWm2 = admitted - out.shortwaveWm2;
	const double lw = bed.view.sky * sun.longwaveWm2 + ( 1. - bed.view.sky ) * black( bed.view.enclosureK );
	out.infraredWm2 = c.longwaveEmissivity * ( lw - black( state.kelvin ) );
	auto material = p.data;
	material.salinityGkg = float( state.salinityGkg );
	const bool water = material.vaporLaw == unsigned( liquids::VaporLaw::Water );
	const bool transfers = material.vaporLaw && wet > 0.;
	const double facePa = transfers ? std::min( air.pressurePa, liquids::vapor( material, state.kelvin ) ) : 0.;
	const double localPa = water ? air.waterPa : 0.;
	const double g = bed.gravityMps2, L = bed.lengthM;
	// Use a constant humidity for the gas displaced by non-water vapour.
	const double reference = gas_layer::interfaceDensity( air.pressurePa, air.kelvin, air.waterPa,
														  liquids::gasConstant / column.vapourR );
	double iface = reference * air.kelvin / state.kelvin;
	if ( transfers ) {
		const double speciesR = water ? 1. / column.vapourR : material.molarKg / liquids::gasConstant;
		const double backgroundR = water ? 1. / column.dryR : reference * air.kelvin / air.pressurePa;
		iface = ( ( air.pressurePa - facePa ) * backgroundR + facePa * speciesR ) / state.kelvin;
	}
	const double viscosity = gas::viscosityPaS / air.densityKgM3;
	const double capacity = air.densityKgM3 * c.airCpJkgK;
	const double diffusion = gas::conductivityWmK / capacity;
	const double gr =
		g * std::max( 0., ( reference - iface ) / reference ) * L * L * L / ( viscosity * viscosity );
	const double natural = gas::conductivityWmK * gas_layer::nu( gr * viscosity / diffusion ) / L;
	const double forced = capacity * c.stanton * bed.slipMps;
	out.sensibleWm2 = std::max( natural, forced ) * ( air.kelvin - state.kelvin );
	if ( transfers && facePa > localPa ) {
		const double d = gas::detail::diffusion( material, .5 * ( air.kelvin + state.kelvin ), air.pressurePa );
		const double ratio = water ? double( column.dryR ) / column.vapourR
								   : material.molarKg * column.dryR / liquids::gasConstant;
		const double dq = gas_layer::specific( ratio, facePa, air.pressurePa ) -
						  gas_layer::specific( ratio, localPa, air.pressurePa );
		// A negative gradient cannot deposit mass without a gas receipt.
		// Energy, available solvent and solubility bound the requested flux.
		const double u = std::max( d * gas_layer::nu( gr * viscosity / d ) / L, c.dalton * bed.slipMps );
		out.capacityKgM2s = wet * air.densityKgM3 * u * dq;
	}
	if ( !std::isfinite( out.totalWm2() + out.capacityKgM2s ) )
		throw std::overflow_error( "Liquid heat rate" );
	return out;
}
} // namespace orra::physics::basin
