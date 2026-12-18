#pragma once
#include "Game/Characters/Garments/ArmPass.hpp"
#include <algorithm>

namespace orra::gesture {

// Free rotations are expressed in the frame of the preceding bone, not the
// camera or the root. Durations are animation choices. The polynomial
// preserves the measured angular approach at zero, then reaches zero
// offset, speed and acceleration exactly at the end of each link's arc.
struct Follow {
	struct Link {
		FVector angle{}, rate{};
		int ticks{};
		FQuat at( FQuat goal, int age ) const {
			if ( age >= ticks )
				return goal;
			const double t = double( age ) / SimulationHz;
			const double u = double( age ) / ticks;
			const double tail = ( 1. - u ) * ( 1. - u ) * ( 1. - u );
			const auto error = ( angle * ( 1. + 3. * u + 6. * u * u ) + rate * t ) * tail;
			return ( goal * FQuat::MakeFromRotationVector( error ) ).GetNormalized();
		}
	};
	Link link[3]{};
	int age{};

	bool active() const { return age < link[2].ticks; }
	void begin( const FVector ( &last )[3], const FVector ( &prior )[3], bool restarting ) {
		age = 0;
		for ( int k = 0; k < 3; ++k ) {
			const FVector rate = ( last[k] - prior[k] ) * double( SimulationHz );
			// Keep the extension brief on a fresh request to move. On
			// arrival, a broad sweep needs longer to close under the arm.
			const int reach = int( 9. * std::min( 1., last[0].Size() + last[1].Size() ) );
			const int count = restarting ? 14 + 2 * k : 46 + reach + 12 * k;
			link[k] = { last[k], rate, count };
		}
	}
	template <class Fn> void visit( const Fn& f ) const {
		f( age );
		for ( const auto& p : link ) {
			f( p.angle.X );
			f( p.angle.Y );
			f( p.angle.Z );
			f( p.rate.X );
			f( p.rate.Y );
			f( p.rate.Z );
			f( p.ticks );
		}
	}
};

// One observation per committed tick. Keep errors relative to both live
// targets, so renewed input can start from the actual moving-arm solution.
struct Arrival {
	struct History {
		FVector idle[3]{}, moving[3]{};
	};
	History previous{}, last{};
	Follow motion{};
	unsigned samples{};
	bool resting{};
	ArmPass evaluate( const ArmPass& moving, const ArmPass& idle ) const {
		if ( !motion.active() )
			return moving;
		ArmPass result = resting ? idle : moving;
		for ( int k = 0; k < 3; ++k )
			result.q[k] = motion.link[k].at( result.q[k], motion.age );
		return result;
	}
	void commit( const ArmPass& moving, const ArmPass& idle, bool walking, bool braking ) {
		if ( !walking && !braking ) {
			if ( samples )
				*this = {};
			return;
		}
		if ( samples >= 2 && braking != resting ) {
			if ( braking )
				motion.begin( last.idle, previous.idle, false );
			else if ( motion.active() )
				motion.begin( last.moving, previous.moving, true );
		}
		resting = braking;
		if ( motion.active() )
			++motion.age;
		if ( braking && !motion.active() ) {
			*this = {};
			return;
		}
		previous = last;
		const auto pose = evaluate( moving, idle );
		for ( int k = 0; k < 3; ++k ) {
			last.idle[k] = ArmPass::offset( idle.q[k], pose.q[k] );
			last.moving[k] = ArmPass::offset( moving.q[k], pose.q[k] );
		}
		samples = std::min( samples + 1, 2u );
	}
	template <class Fn> void visit( const Fn& f ) const {
		f( samples );
		f( resting );
		if ( !samples )
			return;
		for ( const auto& a : { previous, last } )
			for ( int k = 0; k < 3; ++k )
				for ( auto p : { a.idle[k], a.moving[k] } ) {
					f( p.X );
					f( p.Y );
					f( p.Z );
				}
		motion.visit( f );
	}
};

// A free arm may leave a vault, a step or a roll still carrying velocity.
// Record the solved arm and the same-sample unloaded destination. Start the
// residual on the first sample after the task and retire it on a new grip.
struct Departure {
	ArmPass last{}, prior{};
	unsigned samples{};
	Follow carry{};
	void commit( const ArmPass& solved, bool finalApproach, bool free ) {
		if ( finalApproach ) {
			prior = last;
			last = solved;
			samples = std::min( 2u, samples + 1 );
			carry = {};
			return;
		}
		if ( !free ) {
			if ( samples || carry.active() )
				*this = {};
			return;
		}
		if ( samples ) {
			FVector p[3], q[3];
			for ( int k = 0; k < 3; ++k ) {
				q[k] = ArmPass::offset( solved.q[k], last.q[k] );
				p[k] = samples > 1 ? ArmPass::offset( solved.q[k], prior.q[k] ) : q[k];
			}
			carry.begin( q, p, true );
			samples = 0;
		}
		if ( carry.active() ) {
			if ( ++carry.age == carry.link[2].ticks )
				*this = {};
		}
	}
	template <class Fn> void visit( const Fn& f ) const {
		f( samples );
		if ( samples ) {
			for ( const auto* pose : { &last, &prior } )
				for ( auto q : pose->q ) {
					f( q.X );
					f( q.Y );
					f( q.Z );
					f( q.W );
				}
		}
		carry.visit( f );
	}
};

struct Handoff {
	Arrival swing[2]{};
	Departure terminal[2]{};
};
} // namespace orra::gesture
