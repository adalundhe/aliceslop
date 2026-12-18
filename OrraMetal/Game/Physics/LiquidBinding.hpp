#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Game/Physics/FluidLoad.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Thermo/LiquidProperties.hpp"

namespace orra::physics::liquids {
// A sealed, prescribed-density test column has no phase equation.
// Every material-backed placement uses the same transport and phase
// calculation, including columns first paged in away from the viewer.
struct State {
	const Profile* profile{};
	Properties surface{};
	water::Response response{};
	static bool resolve( const FluidBox& box, const water::Response& base, State& out ) {
		out = {};
		out.response = base;
		auto c = box.condition;
		if ( !c.material ) {
			if ( !( c == Condition{} ) || !( box.densityKgM3 >= .01f && box.densityKgM3 <= 1.e5f ) )
				return false;
			out.surface.densityKgM3 = box.densityKgM3;
			out.surface.viscosityPaS = base.viscosityPaS;
			out.surface.tensionNm = base.tensionNm;
			out.surface.pressurePa = c.surfacePa;
			return true;
		}
		const auto* source = ::engine::physics::thermo::catalog::find( c.material );
		if ( !source )
			return false;
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidCondition" );
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidProperties" );
		if ( source->data.law == unsigned( Family::Aqueous ) )
			ORRA_MARK_MODULE_RAN( "Physics/Thermo/WaterEquation" );
		Properties at{};
		try {
			at = evaluate( *source, c.kelvin, c.surfacePa );
		} catch ( const std::logic_error& ) {
			return false;
		}
		out.profile = source;
		out.surface = at;
		out.response.viscosityPaS = float( at.viscosityPaS );
		out.response.tensionNm = float( at.tensionNm );
		return water::validResponse( out.response ) && at.densityKgM3 >= .01 && at.densityKgM3 <= 1.e5;
	}
	AtDepth column( double z, double down ) const {
		if ( profile )
			return head( surface, z, down );
		const double m = surface.densityKgM3 * z, p = m * down;
		return { p, p + surface.pressurePa, surface.densityKgM3, m };
	}
	FluidSample sample( const FluidBox& box, V3 p, float top, V3 flow, double down ) const {
		const float level = std::max( box.lowCm.z, top );
		const double mobileM = .01 * ( double( level ) - box.lowCm.z );
		const double depth = std::clamp( .01 * ( double( level ) - p.z ), 0., mobileM );
		const auto here = column( depth, down );
		// Entry and mass receipts refer to the surface density. Forces
		// at a submerged point use that point's hydrostatic density.
		FluidSample s{ true, level, level - p.z, float( surface.densityKgM3 ), mobileM > 0 ? flow : V3{} };
		s.mobileDepthM = mobileM;
		s.gaugePa = here.gaugePa;
		s.pressurePa = here.absolutePa;
		s.localDensityKgM3 = here.densityKgM3;
		s.temperatureK = surface.kelvin;
		s.material = box.condition.material;
		s.viscosityPaS = surface.viscosityPaS;
		s.tensionNm = surface.tensionNm;
		if ( profile )
			s.salinityGkg = profile->data.salinityGkg;
		return s;
	}
};
inline FluidBox placed( uint64_t id, V3 low, V3 high, Placement placement, V3 currentMps = {} ) {
	const auto condition = Condition::from( placement.fromWater() );
	const auto* source = ::engine::physics::thermo::catalog::find( condition.material );
	if ( !source )
		throw std::invalid_argument( "Missing material for liquid fill" );
	const auto at = evaluate( *source, condition.kelvin, condition.surfacePa );
	return { id, low, high, float( at.densityKgM3 ), currentMps, condition };
}
inline FluidBox fill( uint64_t id, V3 low, V3 high, const Profile& profile, double kelvin,
					  double surfacePa = atmospherePa, V3 currentMps = {} ) {
	if ( ::engine::physics::thermo::catalog::find( profile.uuid ) != &profile )
		throw std::invalid_argument( "Unregistered liquid" );
	return { id,		 low,
			 high,		 float( evaluate( profile, kelvin, surfacePa ).densityKgM3 ),
			 currentMps, { profile.uuid, kelvin, surfacePa } };
}
inline FluidBox fill( uint64_t id, V3 low, V3 high,
					  const ::orra::Resource<::orra::resources::LiquidMaterial::Data>& asset, double kelvin,
					  double surfacePa = atmospherePa, V3 currentMps = {} ) {
	return fill( id, low, high, fromAsset( asset ), kelvin, surfacePa, currentMps );
}
} // namespace orra::physics::liquids
