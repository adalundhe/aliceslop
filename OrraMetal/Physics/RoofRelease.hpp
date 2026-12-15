#pragma once
#include "Scene.hpp"
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::physics::roof {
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
	double errorM3() const {
		return initialM3 + incidentM3 + receivedM3 - ( storedM3 + evaporatedM3 + shedM3 + departedM3 );
	}
};
} // namespace orra::physics::roof
