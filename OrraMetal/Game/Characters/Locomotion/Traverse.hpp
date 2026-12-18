#pragma once
#include "Game/Characters/Locomotion/Traversal.hpp"
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"

namespace orra {
class City;
class Cast;

enum class TraverseError : uint8_t { InvalidCommand, InvalidMotion, LostSupport };

constexpr bool validTraversal( const Traversal::Motion& m ) {
	// These are authoring constraints for this rig. They do not assert
	// clearance in a particular level, which still needs a contact test.
	auto between = []( float x, float lo, float hi ) { return x >= lo && x <= hi; };
	for ( float s : { m.minimumSinkSeconds, m.runoutBlendSeconds, m.landingRecoverySeconds,
					  m.deckRecoverySeconds, m.catchSeconds, m.airCatchSeconds, m.hangHoldSeconds,
					  m.shimmySeconds, m.pullSeconds, m.lowerFromDeckSeconds, m.ladderMountSeconds,
					  m.ladderStepSeconds, m.ladderOverSeconds, m.ladderBoardSeconds, m.ladderLeaveSeconds } )
		if ( !between( s, .04f, 4.f ) )
			return false;
	if ( !between( m.lowerPerSecond, 1, 60 ) || !between( m.risePerSecond, 1, 60 ) ||
		 !between( m.shimmyReachCm, 6, 28 ) || !between( m.shimmyExtraCm, 0, 30 - m.shimmyReachCm ) ||
		 !between( m.ladderEaseSeconds, 0, 1 ) || !between( m.ladderSwayCm, 0, 6 ) )
		return false;
	// An arm and leg exchange in sequence, preserving a short overlap
	// for unloading each limb before its marker is allowed to leave.
	if ( !( m.ladderFirstStart >= .04f && m.ladderFirstEnd >= m.ladderFirstStart + .1f &&
			m.ladderSecondStart >= m.ladderFirstEnd + .05f && m.ladderSecondEnd >= m.ladderSecondStart + .1f &&
			m.ladderSecondEnd <= .96f ) )
		return false;
	if ( !between( m.ladderHandOffsetCm, 9, 18 ) || !between( m.ladderBootOffsetCm, 8, 16 ) ||
		 !between( m.lipHandOffsetCm, 15, 26 ) || !between( m.lipBootOffsetCm, 11, 20 ) ||
		 !between( m.vaultSoloOffsetCm, 11, 22 ) || !between( m.vaultPairOffsetCm, 17, 26 ) )
		return false;
	if ( !between( m.vaultReferenceHeightCm, 78, 87 ) || !between( m.vaultYieldCm, 4, 11 ) ||
		 !between( m.vaultHeelDrawCm, 19, 29 ) )
		return false;
	if ( !between( m.vaultLaunchClearanceCm, 32, 48 ) || !between( m.vaultLaunchLeadSeconds, .09f, .14f ) ||
		 !between( m.vaultLoadingShare, .3f, .5f ) || !between( m.vaultRunningPalmFraction, .46f, .59f ) )
		return false;
	if ( m.vaultRotationLength < 5 || m.vaultRightIndex == m.vaultPairIndex || !m.vaultRightIndex ||
		 !m.vaultPairIndex || m.vaultPairIndex >= m.vaultRotationLength ||
		 m.vaultRightIndex >= m.vaultRotationLength )
		return false;
	// Catch uses the same per-side delay for reach and load. Finish
	// the forward stroke before the hand takes any of that load.
	if ( !( m.catchReachStart >= 0.f && m.catchReachEnd > m.catchReachStart && m.catchReachEnd <= .59f &&
			m.catchBlend > 0.f && m.catchBlend <= .5f && m.catchClearStart >= 0.f &&
			m.catchClearEnd > m.catchClearStart && m.catchClearEnd <= 1.f ) )
		return false;
	// At acquisition the approach is farther than 15 cm from the lip.
	// The graph's minimum exit speed must fit even its shortest legal span.
	return between( m.vaultBaseSpeedCmS, 50, 430 ) && between( m.vaultApproachGain, 0, 1.5f ) &&
		   between( m.vaultFastSeconds, .32f, 1.1f ) &&
		   between( m.vaultSlowSeconds, m.vaultFastSeconds, 1.5f ) && between( m.vaultExitCm, 84, 165 ) &&
		   between( m.vaultExtraExitCm, 0, 70 ) && between( m.vaultSpeedCarry, 0, 1.1f ) &&
		   between( m.vaultMinimumExitCmS, 0, ( m.vaultExitCm + 15 ) / m.vaultSlowSeconds * 1.12f );
}
static_assert(
	[] {
		for ( const auto& motion : resources::NellTraversal::all )
			if ( !validTraversal( motion.data ) )
				return false;
		return true;
	}(),
	"NellTraversal has inconsistent contact timing, reach, hand selection or vault limits" );

template <class World, class Occupants> struct TraverseCommand;
struct TraversalReply;
struct TraversalComponent {
	Instance<Traversal::Motion, Traversal> actor{ &resources::NellTraversal::Dancer };
	template <class World, class Occupants>
	auto receive( const TraverseCommand<World, Occupants>& command, const TraversalReply& ) const;
};
struct TraversalReply {
	const TraversalComponent next;
	const bool ownsRoot;
	[[nodiscard]] Traversal::Changes changes() const { return next.actor.state.changes(); }
};
template <class World, class Occupants> struct TraverseCommand {
	using Receivers = Components<TraversalComponent>;
	using Reply = TraversalReply;
	using Error = TraverseError;
	struct Services {
		const World& city;
		const Occupants& cast;
	};
	const Traversal::Request input;
	Reply initial() const { return { {}, false }; }
};
using Traverse = TraverseCommand<City, Cast>;

template <class World, class Occupants>
auto TraversalComponent::receive( const TraverseCommand<World, Occupants>& command,
								  const TraversalReply& ) const {
	using Services = typename TraverseCommand<World, Occupants>::Services;
	using Result = fx::Result<TraversalReply, TraverseError>;
	// The effect owns only a value snapshot and an immutable resource
	// pointer. No references into an entity pool survive a write barrier.
	return fx::defer<TraversalReply, TraverseError, Services>(
		[start = *this, q = command.input]( const Services& services ) -> Result {
			const auto* profile = start.actor.base;
			if ( !profile || !profile->uuid ||
				 ( profile != &resources::NellTraversal::Dancer && !validTraversal( profile->data ) ) )
				return Result::failure( TraverseError::InvalidMotion );
			auto capacity = []( float x ) { return x >= 0 && x <= 1; };
			if ( !q.run.valid( q.old ) || !q.intent.valid() || ( q.freeHands & ~3u ) || !capacity( q.legs ) ||
				 !capacity( q.hand[0] ) || !capacity( q.hand[1] ) || !std::isfinite( q.yaw ) ||
				 !std::isfinite( simd_length_squared( q.old ) + simd_length_squared( q.velocity ) +
								 simd_length_squared( q.wish ) ) )
				return Result::failure( TraverseError::InvalidCommand );
			auto next = start;
			try {
				const bool owns = next.actor.state.step( services.city, services.cast, q, profile->data );
				return Result::success( { next, owns } );
			} catch ( const Traversal::LostSupport& ) {
				return Result::failure( TraverseError::LostSupport );
			}
		} );
}
} // namespace orra
