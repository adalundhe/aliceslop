#pragma once
#include "Game/Physics/FluidLoad.hpp"
#include "Game/Physics/GasTransfer.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra::physics::water {
// A local pure numerical response. The caller validates the live
// ticket before invoking it and merges resulting effects in order.
struct GasWork {
	Condensed after{};
	double kelvin{}, pressurePa{};
	double heatJ{}, vaporKg{}, vaporJ{}, rejectedJ{};
	float densityKgM3{}, tensionNm{};
};
static_assert( sizeof( GasWork ) <= 96 );
inline GasWork planHeat( const Suspended& s, const Condensed& state, const gas::Ambient& air, float begin,
						 float end, V3 velocityMps, V3 windMps ) {
	const auto& parcel = s.source;
	if ( !parcel.material || end == begin )
		return {};
	const auto p = ::engine::physics::thermo::catalog::find( parcel.material );
	if ( !( p && begin >= 0 && end > begin && end <= 1 && s.radiusCm > 0.f &&
			state.retained.massKg == s.cargo.kg && s.cargo.kg > 0. ) )
		throw std::logic_error( "Invalid spray heat interval" );
	const double seconds = double( end - begin ) * SimulationTick;
	const double diameter = .02 * s.radiusCm;
	const auto slip = simd_length( velocityMps - windMps );
	const auto mobile = s.cargo.kg - state.iceKg;
	const double salt = mobile > 0. ? 1000. * state.retained.saltKg / mobile : 0.;
	const liquids::Phase here{ mobile, state.iceKg, parcel.temperatureK, 0., 0., salt };
	const auto proposal = gas::demand(
		*p, here, air, { diameter, std::numbers::pi * diameter * diameter, slip, gas::Geometry::Sphere },
		seconds );
	if ( !proposal.evaporationKg && !proposal.heatJ && air.pressurePa == parcel.pressurePa )
		return {};
	const auto x =
		liquids::evaporate( *p, air.pressurePa, state.retained, proposal.evaporationKg, proposal.heatJ );
	const auto kg = x.retained.massKg;
	auto next = parcel;
	double density = state.densityKgM3 > 0. ? state.densityKgM3 : parcel.densityKgM3;
	next.temperatureK = x.phase.kelvin;
	next.pressurePa = air.pressurePa;
	if ( x.phase.liquidKg > 0. ) {
		const auto props = liquids::atPhase( *p, air.pressurePa, x.phase );
		// The current solid phase law tracks latent energy and inventory.
		// Retain the last mobile density for its frozen share until a
		// separate solid equation of state is available.
		const double volume = x.phase.liquidKg / props.densityKgM3 + x.phase.iceKg / density;
		density = kg / volume;
		next.densityKgM3 = float( density );
		next.tensionNm = float( props.tensionNm );
	}
	if ( !kg )
		next = {};
	else if ( !next.valid() )
		throw std::logic_error( "Invalid condensed flight" );
	return { { x.retained, x.phase.iceKg, kg ? density : 0. },
			 next.temperatureK,
			 air.pressurePa,
			 proposal.heatJ - x.rejectedJ,
			 x.vaporKg,
			 x.vaporJ,
			 x.rejectedJ,
			 next.densityKgM3,
			 next.tensionNm };
}
// Delivery reuses the stable launch record. A pressure of zero marks
// an inactive sample. Even complete evaporation has a real gas pressure.
inline ThermalReceipt thermalReceipt( const Suspended& s, const Condensed& state, const GasWork& work,
									  float begin, float end, V3 pointCm, V3 velocityMps ) {
	if ( !work.pressurePa )
		return {};
	const auto kg = work.after.retained.massKg;
	const auto remaining = kg ? Cargo{ s.cargo.id, kg } : Cargo{};
	const auto next = kg ? Parcel{ s.source.source, s.source.material, work.kelvin,
								   work.pressurePa, work.densityKgM3,  work.tensionNm }
						 : Parcel{};
	return {
		s.cargo,	remaining,	  s.source,	   next,		   state,	work.after,
		work.heatJ, work.vaporKg, work.vaporJ, work.rejectedJ, pointCm, velocityMps * float( work.vaporKg ),
		begin,		end };
}
inline ThermalReceipt airborneHeat( const Suspended& s, const Condensed& state, const gas::Ambient& air,
									float begin, float end, V3 pointCm, V3 velocityMps, V3 windMps ) {
	return thermalReceipt( s, state, planHeat( s, state, air, begin, end, velocityMps, windMps ), begin, end,
						   pointCm, velocityMps );
}
} // namespace orra::physics::water
