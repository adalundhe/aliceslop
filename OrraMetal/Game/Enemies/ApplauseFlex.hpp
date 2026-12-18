#pragma once
#include "Game/Enemies/ApplauseInjury.hpp"

namespace orra::applause {
// One suspended link. Points are actor-relative in world axes. The bind
// point identifies material even while the articulated pose changes.
struct PalmImpact {
	uint64_t serial = 0;
	float fraction = 0;
	uint8_t part = 0;
	bool mutual = false;
	V3 impulseNs{}, pointCm{}, pivotCm{}, bindCm{};
	// A stopped pursuit hands off its free pivot rates in world axes.
	// A directed load alone leaves the moving drive in control.
	V3 approachCmps{}, approachRadps{};
};

class PalmSupport {
public:
	// Publish the free endpoint once. After the crossing has been solved
	// the pose belongs to the seat constraint. A receipt changes the
	// continuation without moving the contact that generated it.
	combat::FlexMotion advance( float dt, float yaw ) {
		seconds = dt;
		first.serial = 0;
		projected = live.active();
		if ( !projected )
			return {};
		start = live;
		live.advance( dt );
		const auto motion = live.motion();
		return { local( motion.shiftCm, yaw ), local( motion.turnRad, yaw ) };
	}

	// The pursuit commits at most once per link. The directed path can
	// subsequently publish one other receipt for this same interval.
	void receive( const PalmImpact& q, float overlapCm ) {
		if ( q.serial <= last )
			return;
		if ( !( seconds > 0.f && q.fraction >= 0.f && q.fraction <= 1.f && q.part < 14 ) )
			throw std::logic_error( "Unbound suspended contact" );
		const bool same = first.serial && first.mutual && q.mutual && first.part == q.part &&
						  simd_distance_squared( first.pointCm, q.pointCm ) <= overlapCm * overlapCm &&
						  simd_distance_squared( first.bindCm, q.bindCm ) <= overlapCm * overlapCm;
		if ( same && first.fraction <= q.fraction ) {
			last = q.serial;
			return;
		}
		// Replay from the actual start, never from the tentative endpoint.
		// Preserve publication order for distinct loads. A later publication
		// cannot rewind a previously accepted serial to add a second load.
		if ( !projected && !first.serial )
			start = live;
		auto next = start;
		float elapsed = 0;
		const auto deliver = [&]( const PalmImpact& hit, const PalmImpact& drive ) {
			const float at = std::max( elapsed, seconds * hit.fraction );
			next.advance( at - elapsed );
			// The contact solver owns the local ray mass. The entire link
			// bends at the palm bed regardless of which ray carried the load.
			const auto mass = anatomy( 7u * ( hit.part / 7u ) ).coupledKg;
			combat::FlexVelocity approach{ drive.approachCmps, drive.approachRadps };
			const bool stopped =
				simd_any( drive.approachCmps != V3{} ) || simd_any( drive.approachRadps != V3{} );
			// The measured approach includes free flex but not a different
			// transfer committed earlier in this same local interval.
			if ( stopped && first.serial && !same && hit.serial != first.serial ) {
				auto free = start;
				free.advance( at );
				const auto a = free.velocity(), b = next.velocity();
				approach.linearCmps += b.linearCmps - a.linearCmps;
				approach.angularRadps += b.angularRadps - a.angularRadps;
			}
			next.apply( { hit.serial, hit.impulseNs, hit.pointCm, hit.pivotCm, mass },
						stopped ? &approach : nullptr );
			elapsed = at;
		};
		if ( first.serial && !same )
			deliver( first, first );
		// An earlier directed witness can replace the transfer, but the
		// pursuit still stopped and its approach must be admitted once.
		deliver( q, same ? first : q );
		next.advance( seconds - elapsed );
		// The first publication and any replacement share the same
		// displayed endpoint. Do not accumulate invisible substep travel.
		next.seat( live );
		live = next;
		first = q;
		last = q.serial;
	}
	// The rigid solve runs after this interval's support and pose have
	// settled. Add each independent late impulse to the final velocity.
	// Replaying receive() here would rewind all but its last saved pair.
	bool afterSolve( uint64_t sequence, int hand, V3 impulseNs, V3 pointFromPivotCm ) {
		if ( sequence <= last || unsigned( hand ) >= 2 || simd_all( impulseNs == V3{} ) )
			return false;
		const auto mass = anatomy( 7u * hand ).coupledKg;
		if ( !live.apply( { sequence, impulseNs, pointFromPivotCm, {}, mass } ) )
			return false;
		last = sequence;
		return true;
	}
	V3 velocityAt( V3 armCm ) const { return live.velocityAt( armCm ); }
	float constrain( V3 armCm, V3 outwardUnit, float otherNormalCmps = 0.f ) {
		return live.constrain( armCm, outwardUnit, otherNormalCmps );
	}
	uint64_t digest() const { return live.digest() ^ std::rotl( last, 29 ); }

private:
	combat::Flexure live{ resources::FlexureProfile::SuspendedPalm.uuid }, start;
	PalmImpact first{};
	uint64_t last = 0;
	float seconds = 0;
	bool projected = false;
};
} // namespace orra::applause
