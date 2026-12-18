#pragma once
#include "Game/Physics/Fluid.hpp"
#include "Game/Physics/PassageSet.hpp"

namespace orra::physics::passage {
using Water = Set<FluidWorld::maxDrivers>;

// This is the only wet admission. A driver’s pose owner knows its
// previous station both in and out of the current hydraulic volume.
// The passive consumer sees the receipt, never a second force sample.
inline water::Transit drive( Water& waterline, FluidWorld& fluid, const auto& point, const auto* previous,
							 bool continuous ) {
	if ( !point.displaces )
		return {};
	const bool connected = continuous && previous && previous->displaces && previous->id == point.id &&
						   previous->instance == point.instance && previous->part == point.part &&
						   previous->radiusCm == point.radiusCm;
	const V3 from = connected ? previous->localCm : point.localCm;
	const auto sample = fluid.drive( point.id, from, point.localCm, point.radiusCm );
	if ( !point.observePassage )
		return sample;
	switch ( sample.state ) {
		case water::TransitState::Dry:
			break;
		case water::TransitState::Wet: {
			const Site site{ point.id, sample.reach, point.instance, point.part };
			if ( connected && previous->observePassage )
				waterline.offer( { site, sample.begin, sample.end, sample.startsWet, sample.endsWet, true } );
			else if ( sample.endsWet )
				waterline.offer( { site, 0.f, 1.f, true, true, false } );
			break;
		}
		case water::TransitState::Duplicate:
			waterline.fail( Fault::Duplicate );
			break;
		case water::TransitState::Capacity:
			waterline.fail( Fault::Capacity );
			break;
		case water::TransitState::Invalid:
			waterline.fail( Fault::Invalid );
			break;
	}
	return sample;
}
} // namespace orra::physics::passage
