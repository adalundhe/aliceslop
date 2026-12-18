#pragma once
#include "Game/Combat/Injuries.hpp"
#include <array>
#include <cmath>
#include <cstddef>

namespace orra {
// Simulation values carried into a supported, stationary restart. No elapsed
// wall time, action credit, motor commands or pose belongs to a checkpoint.
struct Recovery {
	// Resting units are the residual in each cohort. Loss is the longer
	// lived reduction in force after loaded lengthening.
	struct Path {
		double rapidActive = 0, rapidFatigued = 0, enduringActive = 0, enduringFatigued = 0;
		double loss = 0, restSeconds = 0;
		bool operator==( const Path& ) const = default;
	};
	static constexpr std::size_t pathCount = 112;
	// Nell has 18 skeletal sites, two cuffs and the blade. The remaining
	// impact slots are available to other anatomies.
	static constexpr std::size_t damageParts = 21;
	static_assert( damageParts <= impact::Location::capacity );

	float burst = 1, legs = 0, form = 1, oxygen = 0, lactate = 0, warmth = .80f, breath = 0, burstDebt = 0;
	float localLeg = 0, localCore = 0, localArm = 0, legCue = 0, balanceCue = 0;
	float heartReserve = 0, glycolytic = 0, pulse = 0, refillDelay = 0, skinFlush = 0;
	double fuelUsed = 0, neuralLoad = 0, thermalLoad = 0, recoveryOxygen = 0;
	std::array<Path, pathCount> paths{};
	impact::Record damage{};

	bool operator==( const Recovery& ) const = default;
	bool valid() const {
		const auto fraction = []( double x ) { return x >= 0 && x <= 1; };
		for ( float x : { burst, legs, form, oxygen, lactate, warmth, breath, burstDebt, localLeg, localCore,
						  localArm, legCue, balanceCue, heartReserve, glycolytic, pulse, skinFlush } )
			if ( !fraction( x ) )
				return false;
		for ( double x : { fuelUsed, neuralLoad, thermalLoad, recoveryOxygen } )
			if ( !fraction( x ) )
				return false;
		// The dash sets the longest refill delay, measured in seconds.
		if ( !( refillDelay >= 0 && refillDelay <= .70f ) )
			return false;
		const auto cohort = [&]( double active, double fatigued ) {
			return fraction( active ) && fraction( fatigued ) && active + fatigued <= 1. + 1.e-12;
		};
		for ( const auto& p : paths )
			if ( !cohort( p.rapidActive, p.rapidFatigued ) || !cohort( p.enduringActive, p.enduringFatigued ) ||
				 !( p.loss >= 0 && p.loss <= .30 ) || !std::isfinite( p.restSeconds ) || p.restSeconds < 0 )
				return false;
		if ( !damage.valid() )
			return false;
		for ( std::size_t i = damageParts; i < damage.parts.size(); ++i )
			if ( damage.parts[i] != impact::Condition{} )
				return false;
		// Injuries clears a mark when its part heals. Reject stale payloads
		// in empty slots and marks that would survive without an active part.
		for ( const auto& mark : damage.surface ) {
			if ( mark.active() ) {
				if ( damage.parts[mark.site.part] == impact::Condition{} )
					return false;
			} else if ( mark != impact::Mark{} )
				return false;
		}
		return true;
	}
};
} // namespace orra
