#pragma once
#include "Game/Physics/PavementTile.hpp"

namespace orra::physics::pavement {
// Accounting across the simulation boundary. Values in the active
// sheet and the removed part of the map are mutually exclusive.
// Liquid and dissolved salt remain in the existing thermodynamic ledger.
struct Transport {
	double detached{}, suspended{}, settled{}, drained{}, departedKg{};
	double gasCaptured{}, gasLeft{}, gasVented{}, gasDrained{}, gasDepartedM3{};
	double rainEnergy{}, crestEnergy{}, bubbleEnergy{}, swallowed{}, foamM2{};
	size_t lots{}, active{};
	double errKg() const { return detached - suspended - settled - drained - departedKg; }
	double errM3() const { return gasCaptured - gasLeft - gasVented - gasDrained - gasDepartedM3; }
	double errJ() const { return rainEnergy - crestEnergy - bubbleEnergy - swallowed; }
	// The wave budget is potential outgoing work. Pinned or opposed
	// sectors can spend less. It is not a measurement of wave height.
	void count( const Tile& t, bool removed ) {
		if ( !t.live() )
			return;
		const double dx = t.surface.pitchM(), w = dx * dx;
		const auto& d = t.sediment;
		detached += w * d.eroded;
		for ( const auto& a : d.stocks ) {
			if ( removed )
				departedKg += w * a.amount();
			else {
				suspended += w * a.carried;
				settled += w * a.settled;
				++lots;
			}
		}
		drained += w * d.toGrate;
		departedKg += w * d.exported;
		const auto& p = t.gas;
		gasCaptured += w * p.captured;
		gasDrained += w * p.drained;
		gasVented += w * p.vented;
		if ( removed )
			gasDepartedM3 += w * p.gasM();
		else {
			gasLeft += w * p.gasM();
			for ( unsigned i = 0; i < p.at.size(); i++ ) {
				const auto x = p.at[i].coverage( t.surface.film[i].covered );
				foamM2 += x * w;
				active += x > 0;
			}
		}
		rainEnergy += w * p.impactJm2;
		crestEnergy += w * p.outgoingJm2;
		bubbleEnergy += w * p.surfaceJm2;
		swallowed += w * p.heatJm2;
	}
};
} // namespace orra::physics::pavement
