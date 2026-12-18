#pragma once
#include "Game/Combat/Contact.hpp"

namespace orra::impact {
// The encounter publishes the completed stroke and any departure before
// advancing the next interval. Selection and visibility are not actions.
struct ResidentActivity {
	uint32_t stroke = 0, departing = 0;
	bool interrupted = false;
	uint32_t unsupported = 0; // Explicit loss of the physical anchor.

	RestGate::Posture sample( uint32_t id, const Injuries& wounds, bool moving, const Batch& arrivals,
							  const Events& returns ) const {
		RestGate::Posture pose{};
		// Parked residents have their authored anchor. An interrupted
		// stroke remains occupied even across a change of focus.
		pose.supported = unsupported != id;
		pose.moving = moving;
		pose.engaged = stroke == id && !interrupted;
		pose.recovering = ( stroke == id && interrupted ) || departing == id || wounds.reacting();
		for ( const auto& h : arrivals )
			if ( h.source == id && h.shape.delivery == Delivery::Contact )
				pose.engaged = true;
		for ( const auto& e : returns )
			if ( e.hit.recipient == id )
				pose.threat = true;
		return pose;
	}
};

class ResidentRest {
public:
	void observe( const Registry& world, ContactState& body, uint32_t id, RestGate::Posture sample ) {
		const auto current = world.resolve( id );
		const auto* receiver = world.get<ContactBody>( current );
		if ( !receiver || receiver->instance != id ) {
			// Residency expired. Revoke the old authority without making
			// a replacement entity or changing anatomical support. The
			// owner still advances drains, marks and return of control.
			gate = {};
			body.owner = {};
			body.wounds.setResting( false );
			return;
		}
		// A stable encounter address keeps its record across streaming.
		// A new generation must independently authorize a new interval.
		if ( current != body.owner ) {
			gate = {};
			body.owner = current;
		}
		if ( !gate.update( world, body, id, sample ) )
			throw std::logic_error( "Rejected resident rest activity" );
	}

private:
	RestGate gate;
};
} // namespace orra::impact
