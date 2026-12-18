#pragma once
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.h"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Thermo/LiquidCondition.hpp"
#include <algorithm>
#include <stdexcept>

namespace orra::physics::liquids::storage {
inline Charge scaled( Charge a, double factor ) {
	return { a.massKg * factor, a.saltKg * factor, a.enthalpyJ * factor };
}
inline bool sameCharge( Charge a, Charge b ) {
	return a.massKg == b.massKg && a.saltKg == b.saltKg && a.enthalpyJ == b.enthalpyJ;
}
// A mobile fraction carries the liquid's own enthalpy and concentration.
// Immobile ice can neither run downhill nor leave on a boot rim.
struct Pool {
	Charge held{};
	Phase phase{};
	double densityKgM3{}, viscosityPaS{}, tensionNm{};
	double volume() const { return phase.liquidKg > 0. ? phase.liquidKg / densityKgM3 : 0.; }
	Charge carrier() const {
		if ( !( phase.liquidKg > 0. ) )
			return {};
		const double ratio = held.saltKg / phase.liquidKg;
		return { densityKgM3, densityKgM3 * ratio, densityKgM3 * phase.liquidJkg };
	}
	// Remove a solved phase without an extra temperature inversion. This
	// transfer leaves the temperature and intensive composition unchanged.
	Charge extract( double requestedM3 ) {
		if ( !( requestedM3 > 0. ) || !( phase.liquidKg > 0. ) )
			return {};
		const double before = phase.liquidKg;
		const double removed = requestedM3 >= volume() ? before : std::min( before, requestedM3 * densityKgM3 );
		if ( removed == before && phase.iceKg == 0. ) {
			const auto all = held;
			*this = {};
			return all;
		}
		const double remaining = before - removed;
		if ( !( remaining < before ) )
			return {};
		const double removedSalt = removed == before ? held.saltKg : held.saltKg * ( removed / before );
		const Charge share{ before - remaining, removedSalt, ( before - remaining ) * phase.liquidJkg };
		held += scaled( share, -1. );
		phase.liquidKg = remaining;
		if ( !remaining ) {
			phase.liquidJkg = phase.salinityGkg = 0.;
			densityKgM3 = viscosityPaS = tensionNm = 0.;
		}
		return share;
	}
};
struct Resolution {
	Pool pool{};
	double vaporKg{}, vaporJ{}, rejectedJ{};
	void count( auto& a ) const {
		a.vaporKg += vaporKg;
		a.vaporJ += vaporJ;
		a.rejectedJ += rejectedJ;
	}
};
inline Resolution materialize( const liquids::Profile& p, double pressure, const Exchange& result ) {
	ORRA_MARK_MODULE_RAN( "Physics/Thermo/Enthalpy" );
	Pool pool{ result.retained, result.phase };
	if ( result.phase.liquidKg > 0. ) {
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidProperties" );
		const auto d = liquids::atPhase( p, pressure, result.phase );
		pool.densityKgM3 = d.densityKgM3;
		pool.viscosityPaS = d.viscosityPaS;
		pool.tensionNm = d.tensionNm;
	}
	return { pool, result.vaporKg, result.vaporJ, result.rejectedJ };
}
struct Source {
	const liquids::Fill* fill{};
	const liquids::Profile* solvent{};
	double pressurePa{}, seedK{};
	void bind( liquids::Placement placement ) {
		if ( !placement )
			return;
		fill = &placement.fromWater();
		const auto initial = liquids::Condition::from( *fill );
		solvent = ::engine::physics::thermo::catalog::find( initial.material );
		if ( !solvent || solvent->data.law != unsigned( liquids::Family::Aqueous ) )
			throw std::invalid_argument( "Storage requires an aqueous fill" );
		pressurePa = initial.surfacePa;
		seedK = initial.kelvin;
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/LiquidCondition" );
		ORRA_MARK_MODULE_RAN( "Physics/Thermo/Enthalpy" );
		(void)liquids::charge( *solvent, seedK, pressurePa, 1. );
	}
	explicit operator bool() const { return solvent != nullptr; }
};
} // namespace orra::physics::liquids::storage
