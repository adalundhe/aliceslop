#pragma once
#include "Game/Physics/Air.hpp"
#include "Game/City/Exposure.hpp"
#include "Game/Physics/Matter.hpp"
#include "OrraPrecipitation.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>

namespace orra::physics::surface_flux {
inline constexpr float density = substance( Material::Water ).densityKgM3;
// A measured gauge reports local liquid water equivalent in mm per
// physical hour, before geometric shelter. It already includes phase.
struct Rain {
	double liquidMmPerHour{};
	bool operator==( const Rain& ) const = default;
};
inline double liquidKgM2S( float normalized, std::optional<Rain> measured = {} ) {
	if ( !( normalized >= 0.f && normalized <= 1.000001f ) ||
		 ( measured && !( measured->liquidMmPerHour >= 0. && std::isfinite( measured->liquidMmPerHour ) ) ) )
		throw std::invalid_argument( "Invalid precipitation gauge" );
	if ( !measured )
		return FOrraPrecipitation::LiquidKgM2S( normalized );
	return normalized > 0.f ? measured->liquidMmPerHour / 3600. : 0.;
}
struct Flux {
	double rainMps{}, dryMps{}, stillDryMps{};
	float gravity{};
};
// SI per horizontal square metre. The exposed fraction belongs to the
// actual receiver. Eaves and paving share phase, time and drying units.
// Penman aerodynamic term, no independent solar or heat flux input.
inline Flux supply( float rain, float airC, float humidity, V3 wind, V3 gravity, float dryingScale,
					std::optional<Rain> measured = {} ) {
	const float g = simd_length( gravity );
	if ( !( g >= 0 && g <= 100.f && rain >= 0 && rain <= 1.000001f && std::abs( airC ) < 100.f &&
			humidity >= 0 && humidity <= 1.f && simd_length_squared( wind ) < 40000.f && dryingScale >= 0 &&
			dryingScale <= 1000.f ) )
		throw std::invalid_argument( "Invalid water forcing" );
	Flux r;
	r.gravity = std::max( 0.f, -gravity.z );
	const float projection = g > 0 ? r.gravity / g : 0.f;
	r.rainMps = liquidKgM2S( rain, measured ) * projection / density;
	const double temp = airC;
	const double vapour = FOrraVapour::SaturationKPa( temp );
	const double gradient = 4098. * vapour / ( ( temp + 237.3 ) * ( temp + 237.3 ) );
	const double psychrometric = .000665 * .001 * column.pressurePa;
	const double deficit = vapour * ( 1. - humidity );
	const double perDay = 6.43 * psychrometric * deficit / ( ( gradient + psychrometric ) * 2.45 );
	r.stillDryMps = .001 * perDay * dryingScale / 86400.;
	r.dryMps = r.stillDryMps * ( 1. + .537 * simd_length( wind.xy ) );
	return r;
}
} // namespace orra::physics::surface_flux
