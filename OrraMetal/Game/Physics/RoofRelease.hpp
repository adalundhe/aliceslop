#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Physics/Thermo/Enthalpy.hpp"
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::physics::roof {
// The launch carries one mobile charge, irrespective of how many
// droplets the strands represent. Empty is the prescribed-volume API.
struct Load {
	liquids::Charge held{};
	float tensionNm{}, viscosityPaS{};
	bool bound() const { return held.massKg > 0.; }
	bool valid( double m3 ) const {
		if ( held.massKg == 0. )
			return held.saltKg == 0. && held.enthalpyJ == 0. && tensionNm == 0.f && viscosityPaS == 0.f;
		return bound() && std::isfinite( held.massKg ) && std::isfinite( held.enthalpyJ ) &&
			   held.saltKg >= 0. && held.saltKg <= ( liquids::enthalpy::maxSalt + 1.e-13 ) * held.massKg &&
			   tensionNm > 0.f && viscosityPaS > 0.f && std::isfinite( tensionNm ) &&
			   std::isfinite( viscosityPaS ) && m3 > 0. && float( held.massKg / m3 ) > 0.f &&
			   std::isfinite( float( held.massKg / m3 ) );
	}
	Load portion( double fraction ) const { return { held.portion( fraction ), tensionNm, viscosityPaS }; }
	liquids::Charge remainder( const Load& child ) const {
		return { held.massKg - child.held.massKg, held.saltKg - child.held.saltKg,
				 held.enthalpyJ - child.held.enthalpyJ };
	}
};
// A positive receipt transfers volumeM3 once, across every strand and
// low-flow drop it represents. Never multiply by the optical population.
struct Release {
	V3 worldCm{}, velocityMps{};
	float radiusCm{};
	double volumeM3{}, durationS{}, ageS{};
	uint32_t source{}, seed{}, drops{};
	uint64_t serial{};
	bool runnel{};
	uint32_t strands{ 1 };
	V3 aCm{}, bCm{};
	float along{};
	uint64_t projectedReach{}; // stable forecast only
	Load water{};
};
inline V3 strand( const Release& r, uint32_t index ) {
	if ( index >= r.strands )
		throw std::out_of_range( "Invalid roof strand" );
	if ( index == 0 )
		return r.worldCm;
	const float u = r.along + .61803398875f * float( index );
	return r.aCm + ( r.bCm - r.aCm ) * ( u - std::floor( u ) );
}
struct Balance {
	double initialM3{}, incidentM3{}, receivedM3{}, storedM3{}, evaporatedM3{}, shedM3{}, departedM3{};
	double lipM3{}, delayedM3{}, exposedM2{};
	uint64_t accepted{}, denied{};
	// Signed density and phase change, relative to the transferred volumes.
	double changeM3{};
	double errorM3() const {
		return initialM3 + incidentM3 + receivedM3 + changeM3 -
			   ( storedM3 + evaporatedM3 + shedM3 + departedM3 );
	}
};
} // namespace orra::physics::roof
