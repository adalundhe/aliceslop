#pragma once

#include "Game/Environment/BuildingSkin.hpp"
#include "Resources/Generated/LayerTransport.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>

// Immutable dry matrix. The liquid in pores, heat exchange, suspended
// material and traction belong to the simulation at the placement address.
namespace orra::fabrication {
struct Principal {
	double along{}, across{}, through{};
	// Direction cosines in the measured tangent plane. Darcy flow is
	// tensor times gradient. Project when only face-normal flow is wanted.
	static std::array<double, 2> frame( V2 axis ) {
		const double size = std::hypot( double( axis.x ), double( axis.y ) );
		if ( !( size > 0. && std::isfinite( size ) ) )
			throw std::invalid_argument( "Missing material orientation" );
		return { axis.x / size, axis.y / size };
	}
	std::array<double, 2> transform( V2 axis, V2 gradient ) const {
		const auto [x, y] = frame( axis );
		if ( !std::isfinite( gradient.x ) || !std::isfinite( gradient.y ) )
			throw std::invalid_argument( "Nonfinite gradient" );
		const double a = along * ( x * gradient.x + y * gradient.y );
		const double b = across * ( -y * gradient.x + x * gradient.y );
		return { a * x - b * y, a * y + b * x };
	}
	double inPlane( V2 axis, V2 direction ) const {
		const auto [u, v] = frame( direction );
		const auto [x, y] = frame( axis );
		const double a = x * u + y * v, b = x * v - y * u;
		return along * a * a + across * b * b;
	}
};
struct TextureScale {
	double along{}, across{};
	double inPlane( V2 axis, V2 direction ) const {
		const Principal variance{ along * along, across * across, 0. };
		return std::sqrt( variance.inPlane( axis, direction ) );
	}
};
struct Sorption {
	std::array<double, 6> kgKg{};
	static constexpr std::array<double, 6> rh{ .3, .5, .65, .8, .9, .95 };
	std::optional<double> at( double relativeHumidity ) const {
		if ( !std::isfinite( relativeHumidity ) || relativeHumidity < 0. || relativeHumidity > 1. )
			throw std::invalid_argument( "Humidity must be a fraction" );
		if ( kgKg.back() == 0. )
			return 0.; // independent non-sorbing control
		// No extrapolation to a flooded pore or a fabricated dry branch.
		if ( relativeHumidity < rh.front() || relativeHumidity > rh.back() )
			return {};
		for ( size_t i = 1; i < rh.size(); ++i )
			if ( relativeHumidity <= rh[i] )
				return std::lerp( kgKg[i - 1], kgKg[i],
								  ( relativeHumidity - rh[i - 1] ) / ( rh[i] - rh[i - 1] ) );
		return {};
	}
};
struct MaterialTransport {
	uint64_t layer{};
	Uuid material{}, profile{};
	V2 orientation{};
	Principal permeabilityM2{}, thermalWmK{};
	TextureScale roughnessM{};
	double volumetricHeatJm3K{};
	std::optional<Principal> vapourRatio;
	std::optional<Sorption> sorption;
	// The indicators identify analogue inputs. All other fields in this
	// extension are provisional. Do not propagate these as measured values.
	static constexpr unsigned dryMasonryAnalogue = 1, woodSorptionAnalogue = 2;
	unsigned evidence{};
	std::optional<double> sorptionKgKg( double relativeHumidity ) const {
		if ( !sorption )
			return {};
		return sorption->at( relativeHumidity );
	}
	std::optional<Principal> vapourKgMsPa( double kelvin, double pressurePa ) const {
		if ( !( kelvin > 0. && pressurePa > 0. && std::isfinite( kelvin ) && std::isfinite( pressurePa ) ) )
			throw std::invalid_argument( "Missing absolute vapour conditions" );
		if ( !vapourRatio )
			return {};
		const double air = 2.e-7 * std::pow( kelvin, .81 ) / pressurePa;
		if ( !std::isfinite( air ) )
			throw std::invalid_argument( "Nonfinite vapour diffusion" );
		return Principal{ air * vapourRatio->along, air * vapourRatio->across, air * vapourRatio->through };
	}
};
namespace registry {
using Profile = Resource<resources::LayerTransport::Data>;
// Map an existing stock once at compile time, by the referenced UUID.
// Neither resource file must be in the same order as the other.
inline constexpr auto transportByStock = []() consteval {
	std::array<const Profile*, resources::Fabric::all.size()> index{};
	for ( const auto& item : resources::LayerTransport::all ) {
		const auto* base = resources::Fabric::find( item.data.fabric );
		if ( !base )
			throw "Unknown LayerTransport parent";
		auto& slot = index[size_t( base - resources::Fabric::all.data() )];
		if ( slot )
			throw "Duplicate transport calibration";
		slot = &item;
	}
	return index;
}();
inline Principal principal( simd_float3 multiplier, double scalar = 1. ) {
	return { multiplier.x * scalar, multiplier.y * scalar, multiplier.z * scalar };
}
} // namespace registry

inline std::optional<MaterialTransport> transport( const Layer& placed ) {
	const auto* base = resources::Fabric::find( placed.material );
	if ( !base || !placed.id || placed.data.substance != base->data.substance ||
		 placed.data.stockId != base->data.stockId || placed.data.groupId != base->data.groupId )
		return {};
	const auto* profile = registry::transportByStock[size_t( base - resources::Fabric::all.data() )];
	if ( !profile )
		return {};
	const auto& d = placed.data;
	if ( !( d.dryDensityKgM3 > 0 && d.conductivityMps >= 0 && d.roughnessM >= 0 &&
			std::isfinite( d.dryDensityKgM3 ) && std::isfinite( d.conductivityMps ) &&
			std::isfinite( d.roughnessM ) ) )
		throw std::invalid_argument( "Invalid physical layer" );
	(void)Principal::frame( placed.orientation );
	const auto& s = profile->data;
	MaterialTransport result{};
	result.layer = placed.id;
	result.material = base->uuid;
	result.profile = profile->uuid;
	result.orientation = placed.orientation;
	result.evidence = s.evidence;
	// Invert the through-thickness hydraulic conductivity only at the
	// published reference water condition. Other fluids supply their own
	// density and dynamic viscosity to the downstream Darcy calculation.
	constexpr double waterPaS = .001002, waterKgM3 = 998.2, gravity = 9.80665;
	result.permeabilityM2 =
		registry::principal( s.permeabilityGain, d.conductivityMps * waterPaS / ( waterKgM3 * gravity ) );
	result.roughnessM = { double( d.roughnessM ) * s.roughnessAlong,
						  double( d.roughnessM ) * s.roughnessAcross };
	result.thermalWmK = registry::principal( s.thermalWmK );
	result.volumetricHeatJm3K = double( d.dryDensityKgM3 ) * s.sensibleJkgK;
	if ( s.vapourKnown )
		result.vapourRatio = registry::principal( s.vapourRatio );
	if ( s.sorptionKnown )
		result.sorption = Sorption{ { s.sorptionLow.x, s.sorptionLow.y, s.sorptionLow.z, s.sorptionHigh.x,
									  s.sorptionHigh.y, s.sorptionHigh.z } };
	return result;
}
} // namespace orra::fabrication
