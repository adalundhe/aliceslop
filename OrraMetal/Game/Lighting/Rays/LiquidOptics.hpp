#pragma once
#include "Game/Lighting/Rays/WaterIndex.h"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <cmath>

namespace orra::lighting::refraction {
namespace liquid = physics::liquids;

// A property of the liquid phase only. The solver supplies mobile mass,
// hydrostatic state and the proportions of any coexisting phases.
enum class Model { Water, Solution, SpecificRefraction, DensityExtension };
struct Index {
	double inAir;
	Model model;
};

// Scale specific refractivity, not n or n-1. Material reference indices
// are relative to standard air at the sodium doublet, as is the result.
// The Lorentz--Lorenz estimate assumes constant specific refraction at
// fixed composition. It is not a measured thermal derivative.
inline double rescale( double reference, double rho, double referenceDensity ) {
	if ( !( reference > 1. && rho > 0. && referenceDensity > 0. &&
			std::isfinite( reference + rho + referenceDensity ) ) )
		throw std::domain_error( "Invalid liquid refraction anchor" );
	const double n = reference * standardAir;
	const double x = ( rho / referenceDensity ) * ( ( n * n - 1. ) / ( n * n + 2. ) );
	if ( !( x >= 0. && x < 1. ) )
		throw std::domain_error( "Liquid refractivity outside physical range" );
	const double index = std::sqrt( ( 1. + 2. * x ) / ( 1. - x ) ) / standardAir;
	if ( !( index > 1. && std::isfinite( index ) ) )
		throw std::domain_error( "Liquid refracts less than exterior" );
	return index;
}
inline Index resolve( const liquid::Profile& material, const liquid::Properties& state ) {
	const auto& d = material.data;
	const double t = state.kelvin, density = state.densityKgM3, pressure = state.pressurePa;
	if ( !material.uuid || !liquid::valid( d ) ||
		 !( t >= liquid::sourceK( d.minK ) && t <= liquid::sourceK( d.maxK ) && pressure > 0. && density > 0. &&
			std::isfinite( pressure + density ) ) )
		throw std::domain_error( "Invalid liquid optical state" );
	if ( d.law != unsigned( liquid::Family::Aqueous ) || d.salinityGkg > 35.f )
		return { rescale( d.refractiveIndex, density, d.densityKgM3 ), Model::SpecificRefraction };
	if ( d.salinityGkg == 0.f ) {
		if ( t >= 261.15 && density <= 1060. )
			return { inAir( { t, density } ), Model::Water };
		// Only the source liquid range may use this continuation.
		const double k = std::max( 261.15, t );
		const auto reference = liquid::evaluate( material, k, liquid::atmospherePa );
		return { rescale( inAir( { k, reference.densityKgM3 } ), density, reference.densityKgM3 ),
				 Model::DensityExtension };
	}
	// Use only the salinity increment from Quan & Fry (1995) at
	// 589.3 nm. Calling R9-97 with the saline density here instead
	// of the pure solvent would count the salt twice. Fit bounded by
	// 0..30 C, 0..35 g/kg. Off the calibration surface carry the
	// anchored composition with the solver's local liquid density.
	const double k = std::clamp( t, 273.15, 303.15 ), c = k - 273.15;
	const auto solvent = liquid::evaluate( liquid::fresh, k, liquid::atmospherePa );
	const auto solution = liquid::evaluate( material, k, liquid::atmospherePa );
	const double salt = d.salinityGkg * ( 1.779e-4 - 1.05e-6 * c + 1.6e-8 * c * c + .01155 / 589.3 );
	const double reference = inAir( { k, solvent.densityKgM3 } ) + salt;
	return { rescale( reference, density, solution.densityKgM3 ),
			 t == k && pressure == liquid::atmospherePa ? Model::Solution : Model::DensityExtension };
}
} // namespace orra::lighting::refraction
