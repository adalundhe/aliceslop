#pragma once
#include "Game/Combat/RecipientKey.hpp"
#include "Game/Combat/Recoil.hpp"
#include "Game/Physics/TravelTrace.hpp"

namespace orra::combat {
// Diagnostics connecting a committed transit to its own later stop.
// This path has no health, force, entitlement or recovery consumer.
// A wall can be reached without any external contribution. Likewise
// an uninterrupted push can run out without ever reaching a wall.
class ForcePath {
public:
	struct Link {
		ArrestBinding subject{};
		MotionOrigin origin{};
		uint64_t first{}, interval{}, floor{};
		uint32_t walls = 0;
		bool wall( unsigned i ) const { return i < 2 && ( walls & ( 1u << i ) ); }
		bool active() const { return bool( subject ) && origin.count > 0; }
	};

private:
	Link path{};
	V2 remaining{};
	bool lifted = false;
	bool pending = false;
	// This is an upper bound on the surviving component, never a way
	// to split wall work. A fresh acceleration cannot replenish it.
	static V2 keep( V2 value, V2 velocity ) {
		V2 result{};
		for ( int i = 0; i < 2; ++i )
			if ( value[i] * velocity[i] > 0 )
				result[i] =
					std::copysign( std::min( std::abs( value[i] ), std::abs( velocity[i] ) ), value[i] );
		return result;
	}

public:
	const Link& trace() const { return path; }
	bool ongoing() const { return lifted || simd_any( remaining != V2{} ); }
	bool active() const { return path.active(); }
	// Including idle, discontinuous and traversal samples, before reading
	// a new load. A previous contact cannot be visible for an extra tick.
	void begin( uint64_t interval, bool cut ) {
		if ( cut || pending || !ongoing() || !interval || interval - 1 != path.interval ) {
			*this = {};
			return;
		}
		pending = true;
		path.walls = 0;
		path.floor = 0;
	}
	void advance( ArrestBinding who, const Momentum& supply, V2 proposedCmps, V2 endedCmps,
				  const physics::travel::Stops& stops, bool inFlight, uint64_t landed ) {
		if ( !who || !stops.interval || stops.count > stops.axes.size() ||
			 !std::isfinite( simd_length_squared( proposedCmps ) ) ||
			 !std::isfinite( simd_length_squared( endedCmps ) ) ||
			 !std::isfinite( simd_length_squared( supply.deltaCmps ) ) ) {
			*this = {};
			return;
		}
		if ( supply.origin.count ) {
			// A new external contribution starts a new diagnostic chain.
			// Its survivors can be zero after the floor or counter-motion.
			path = { who, supply.origin, stops.interval, stops.interval };
			remaining = supply.deltaCmps.xy;
			lifted = supply.deltaCmps.z != 0 && inFlight;
		} else if ( !pending || path.subject != who || stops.interval - 1 != path.interval ) {
			*this = {};
			return;
		}
		pending = false;
		path.interval = stops.interval;
		remaining = keep( remaining, proposedCmps );
		for ( size_t i = 0; i < stops.count; ++i ) {
			const auto& r = stops.axes[i];
			// Never link co-motion, a brush along a tangent or a stop
			// against the opposite side to an earlier push.
			if ( !r.surface || !r.beganApart() || !( r.removedJ > 0 && r.normalNs > 0 ) ||
				 !( simd_dot( r.relativeBeforeMps, r.face.normal ) < 0 ) ||
				 !( simd_dot( remaining, r.face.normal.xy ) < 0 ) )
				continue;
			path.walls |= 1u << i;
		}
		if ( lifted && landed )
			path.floor = landed;
		lifted = lifted && inFlight && !landed;
		remaining = keep( remaining, endedCmps );
		if ( !ongoing() && !path.walls && !path.floor )
			*this = {};
	}
};
} // namespace orra::combat
