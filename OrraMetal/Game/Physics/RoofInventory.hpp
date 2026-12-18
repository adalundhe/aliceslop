#pragma once
#include "Game/Physics/RoofRelease.hpp"
#include "Game/Physics/LiquidStorage.hpp"
#include "Game/Physics/GasTransfer.hpp"
#include "Game/Physics/RainTemperature.hpp"

namespace orra::physics::roof {
struct Reservoirs {
	liquids::storage::Source source{};
	liquids::storage::Pool panel{}, lip{};
	bool empty() const { return !panel.held.massKg && !lip.held.massKg; }
};
struct Transfer {
	liquids::Charge initial{}, incident{}, received{};
	double vaporKg{}, vaporJ{}, heatJ{}, rejectedJ{};
	bool changed{};
};
struct ThermalAccount {
	liquids::Charge initial{}, incident{}, received{}, stored{}, shed{}, departed{};
	double vaporKg{}, vaporJ{}, heatJ{}, rejectedJ{}, iceKg{};
	void accept( const Transfer& t ) {
		initial += t.initial;
		incident += t.incident;
		received += t.received;
		vaporKg += t.vaporKg;
		vaporJ += t.vaporJ;
		heatJ += t.heatJ;
		rejectedJ += t.rejectedJ;
	}
	liquids::Charge residual() const {
		auto q = initial;
		q += incident;
		q += received;
		for ( const auto& out : { stored, shed, departed } )
			q += liquids::storage::scaled( out, -1. );
		q.massKg -= vaporKg;
		q.enthalpyJ += heatJ - vaporJ - rejectedJ;
		return q;
	}
};
inline void receiveLiquid( liquids::storage::Pool& pool, const liquids::storage::Source& src,
						   const liquids::Charge& input, Transfer& paid ) {
	if ( !input.massKg )
		return;
	auto q = pool.held;
	q += input;
	const auto mixed = liquids::storage::materialize( *src.solvent, src.pressurePa,
													  liquids::advance( *src.solvent, src.pressurePa, q ) );
	mixed.count( paid );
	pool = mixed.pool;
}
struct Interface {
	gas::Ambient air{};
	V3 windMps{};
	liquids::Charge perM3{};
};
// This air is a source of energy, never a source of water. Only the
// grain of the exposed surface exchanges heat and loses vapour.
inline void cool( liquids::storage::Pool& pool, const liquids::storage::Source& src, const Interface& sky,
				  gas::Surface face, double dt, Transfer& paid ) {
	if ( !pool.held.massKg || !face.areaM2 || !dt )
		return;
	const auto demand = gas::demand( *src.solvent, pool.phase, sky.air, face, dt );
	if ( !demand.heatJ && !demand.evaporationKg )
		return;
	const auto grant =
		demand.evaporationKg > 0.
			? liquids::evaporate( *src.solvent, src.pressurePa, pool.held, demand.evaporationKg, demand.heatJ )
			: liquids::advance( *src.solvent, src.pressurePa, pool.held, demand.heatJ );
	const auto updated = liquids::storage::materialize( *src.solvent, src.pressurePa, grant );
	paid.heatJ += demand.heatJ;
	updated.count( paid );
	paid.changed |= !liquids::storage::sameCharge( pool.held, updated.pool.held );
	pool = updated.pool;
}
inline double filmLimit( double mobileM3, double dt, double areaM2, double widthM, double driveMps2,
						 const liquids::storage::Pool& liquid ) {
	if ( !( mobileM3 > 0. && dt > 0. && driveMps2 > 0. && widthM > 0. && areaM2 > 0. &&
			liquid.phase.liquidKg > 0. ) )
		return 0.;
	// Nusselt–Jeffreys film discharge at zero surface shear. Integrate
	// dh/dt = -K h^3, then cap by the available rough-channel outflow.
	const double h = mobileM3 / areaM2;
	const double k = widthM / areaM2 * driveMps2 * liquid.densityKgM3 / ( 3. * liquid.viscosityPaS );
	const double x = 2. * dt * k * h * h;
	const double root = std::sqrt( 1. + x );
	return mobileM3 * ( x / ( root * ( 1. + root ) ) );
}
} // namespace orra::physics::roof
