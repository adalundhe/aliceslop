#pragma once

#include "Engine/AI/EnvironmentalAffordances.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/SocialMemory.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/UtilityAdaptiveAI.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

namespace engine::ai {

// ============================================================================
// Canonical Non-Overlapping HTN WorldState Relation-ID Registry
//
// Eliminates silent relation-ID collisions when multiple AI subsystems share
// one HTN WorldState (e.g. SocialMemory defaulting to 30..33 overlapping
// UtilityAdaptiveAI 30, or SensoryCortex defaulting to 20..24 overlapping
// SquadDirector 20..22).
//
// Canonical Range Map:
//   CoreReserved    :   0 ..   9  (10 IDs)
//   Perception      :  10 ..  19  (10 IDs)
//   Squad           :  20 ..  29  (10 IDs)
//   Utility         :  30 ..  39  (10 IDs)
//   Affordances     :  40 ..  49  (10 IDs)
//   Social          :  50 ..  59  (10 IDs)
//   SensoryCortex   :  60 ..  69  (10 IDs)
//   Character       :  70 ..  89  (20 IDs)
//   Choreography    :  90 .. 109  (20 IDs)
//   EngineExtension : 110 .. 255  (146 IDs)
//   GameCustomStart : 256 .. 1023 (768 IDs)
// ============================================================================

struct HtnRelationRange {
	uint16_t begin = 0u;
	uint16_t endInclusive = 0u;
	std::string_view owner{};

	[[nodiscard]] constexpr bool valid() const noexcept { return begin <= endInclusive; }
	[[nodiscard]] constexpr uint16_t count() const noexcept {
		return valid() ? static_cast<uint16_t>( endInclusive - begin + 1u ) : 0u;
	}
	[[nodiscard]] constexpr bool contains( uint16_t id ) const noexcept {
		return valid() && id >= begin && id <= endInclusive;
	}
	[[nodiscard]] constexpr bool overlaps( const HtnRelationRange& other ) const noexcept {
		if ( !valid() || !other.valid() ) {
			return false;
		}
		return begin <= other.endInclusive && other.begin <= endInclusive;
	}
	[[nodiscard]] constexpr uint16_t at( uint16_t offset ) const noexcept {
		return static_cast<uint16_t>( begin + offset );
	}
};

struct HtnRelationRegistry {
	static constexpr HtnRelationRange kCoreReserved{ 0u, 9u, "CoreReserved" };
	static constexpr HtnRelationRange kPerception{ 10u, 19u, "Perception" };
	static constexpr HtnRelationRange kSquad{ 20u, 29u, "Squad" };
	static constexpr HtnRelationRange kUtility{ 30u, 39u, "Utility" };
	static constexpr HtnRelationRange kAffordances{ 40u, 49u, "Affordances" };
	static constexpr HtnRelationRange kSocial{ 50u, 59u, "Social" };
	static constexpr HtnRelationRange kSensoryCortex{ 60u, 69u, "SensoryCortex" };
	static constexpr HtnRelationRange kCharacter{ 70u, 89u, "Character" };
	static constexpr HtnRelationRange kChoreography{ 90u, 109u, "Choreography" };
	static constexpr HtnRelationRange kEngineExtension{ 110u, 255u, "EngineExtension" };
	static constexpr HtnRelationRange kGameCustom{ 256u, 1023u, "GameCustom" };

	static constexpr uint16_t kGameCustomStart = kGameCustom.begin;
	static constexpr uint16_t kDefaultWorldStateMaxRelations = 64u;
	static constexpr uint16_t kUnifiedWorldStateMaxRelations =
		static_cast<uint16_t>( kGameCustom.endInclusive + 1u ); // 1024u (full [0..1023] registry)

	static constexpr std::array<HtnRelationRange, 11u> kAllRanges = {
		kCoreReserved,	kPerception, kSquad,		kUtility,		  kAffordances, kSocial,
		kSensoryCortex, kCharacter,	 kChoreography, kEngineExtension, kGameCustom,
	};

	[[nodiscard]] static constexpr bool allRangesValidAndDisjoint() noexcept {
		for ( size_t i = 0u; i < kAllRanges.size(); ++i ) {
			if ( !kAllRanges[i].valid() ) {
				return false;
			}
			for ( size_t j = i + 1u; j < kAllRanges.size(); ++j ) {
				if ( kAllRanges[i].overlaps( kAllRanges[j] ) ) {
					return false;
				}
			}
		}
		return true;
	}

	[[nodiscard]] static constexpr bool fitsDefaultWorldState( uint16_t relationId ) noexcept {
		return relationId < kDefaultWorldStateMaxRelations;
	}

	[[nodiscard]] static constexpr bool fitsUnifiedWorldState( uint16_t relationId ) noexcept {
		return relationId < kUnifiedWorldStateMaxRelations;
	}

	[[nodiscard]] static constexpr std::string_view ownerOf( uint16_t relationId ) noexcept {
		for ( const auto& r : kAllRanges ) {
			if ( r.contains( relationId ) ) {
				return r.owner;
			}
		}
		return "OutOfRange";
	}
};

// Wide unified HTN WorldState covering all engine & custom ranges [0..1023].
using UnifiedHtnWorldState =
	htn::WorldStateBase<2048u, HtnRelationRegistry::kUnifiedWorldStateMaxRelations, 2048u>;

// ============================================================================
// Canonical Disjoint Relation-Struct Factories
// ============================================================================

[[nodiscard]] constexpr PerceptionHtnRelations makeUnifiedPerceptionHtnRelations() noexcept {
	return PerceptionHtnRelations{
		HtnRelationRegistry::kPerception.at( 0u ), // 10: seesTarget
		HtnRelationRegistry::kPerception.at( 1u ), // 11: heardStimulus
		HtnRelationRegistry::kPerception.at( 2u ), // 12: lastKnownPos
		HtnRelationRegistry::kPerception.at( 3u ), // 13: alertState
	};
}

[[nodiscard]] constexpr SquadHtnRelations makeUnifiedSquadHtnRelations() noexcept {
	return SquadHtnRelations{
		HtnRelationRegistry::kSquad.at( 0u ), // 20: hasRole
		HtnRelationRegistry::kSquad.at( 1u ), // 21: hasAttackToken
		HtnRelationRegistry::kSquad.at( 2u ), // 22: squadState
	};
}

[[nodiscard]] constexpr UtilityHtnRelations makeUnifiedUtilityHtnRelations() noexcept {
	return UtilityHtnRelations{
		HtnRelationRegistry::kUtility.at( 0u ), // 30: activeGoal
	};
}

[[nodiscard]] constexpr AffordanceHtnRelations makeUnifiedAffordanceHtnRelations() noexcept {
	return AffordanceHtnRelations{
		HtnRelationRegistry::kAffordances.at( 0u ), // 40: bestAffordance
		HtnRelationRegistry::kAffordances.at( 1u ), // 41: affordanceAction
		HtnRelationRegistry::kAffordances.at( 2u ), // 42: hazardWarning
		HtnRelationRegistry::kAffordances.at( 3u ), // 43: worldAffordanceAt
	};
}

[[nodiscard]] constexpr SocialHtnRelations makeUnifiedSocialHtnRelations() noexcept {
	return SocialHtnRelations{
		HtnRelationRegistry::kSocial.at( 0u ), // 50: moraleState
		HtnRelationRegistry::kSocial.at( 1u ), // 51: knownRumor
		HtnRelationRegistry::kSocial.at( 2u ), // 52: rumorResponse
		HtnRelationRegistry::kSocial.at( 3u ), // 53: simLodTier
	};
}

[[nodiscard]] constexpr senses::CortexHtnRelations makeUnifiedCortexHtnRelations() noexcept {
	return senses::CortexHtnRelations{
		HtnRelationRegistry::kSensoryCortex.at( 0u ), // 60: perceivesSource
		HtnRelationRegistry::kSensoryCortex.at( 1u ), // 61: fusedHypothesis
		HtnRelationRegistry::kSensoryCortex.at( 2u ), // 62: attentionBearing
		HtnRelationRegistry::kSensoryCortex.at( 3u ), // 63: sensoryOverload
		HtnRelationRegistry::kSensoryCortex.at( 4u ), // 64: avoidsChemical (use UnifiedHtnWorldState)
	};
}

// Compact-64 SensoryCortex mapping for default 64-relation htn::WorldState (IDs strictly < 64)
// while remaining 100% disjoint from Perception (10..13), Squad (20..22), Utility (30),
// Affordances (40..43), and Social (50..53).
[[nodiscard]] constexpr senses::CortexHtnRelations makeCompact64CortexHtnRelations() noexcept {
	return senses::CortexHtnRelations{
		HtnRelationRegistry::kSensoryCortex.at( 0u ), // 60: perceivesSource
		HtnRelationRegistry::kSensoryCortex.at( 1u ), // 61: fusedHypothesis
		HtnRelationRegistry::kSensoryCortex.at( 2u ), // 62: attentionBearing
		HtnRelationRegistry::kSensoryCortex.at( 3u ), // 63: sensoryOverload
		HtnRelationRegistry::kSocial.at( 9u ),		  // 59: avoidsChemical (unused tail slot < 64)
	};
}

struct UnifiedHtnRelationSet {
	PerceptionHtnRelations perception = makeUnifiedPerceptionHtnRelations();
	SquadHtnRelations squad = makeUnifiedSquadHtnRelations();
	UtilityHtnRelations utility = makeUnifiedUtilityHtnRelations();
	AffordanceHtnRelations affordances = makeUnifiedAffordanceHtnRelations();
	SocialHtnRelations social = makeUnifiedSocialHtnRelations();
	senses::CortexHtnRelations cortex = makeUnifiedCortexHtnRelations();
};

[[nodiscard]] constexpr UnifiedHtnRelationSet makeUnifiedHtnRelationSet() noexcept {
	return UnifiedHtnRelationSet{};
}

[[nodiscard]] constexpr UnifiedHtnRelationSet makeCompact64HtnRelationSet() noexcept {
	UnifiedHtnRelationSet set{};
	set.cortex = makeCompact64CortexHtnRelations();
	return set;
}

// Automatically selects compact-64 IDs (< 64) for standard 64-relation WorldState
// and unified IDs (60..64) for wider UnifiedHtnWorldState (1024 relations) so no relation is dropped!
template <class WorldStateT>
[[nodiscard]] constexpr senses::CortexHtnRelations defaultCortexHtnRelationsFor() noexcept {
	if constexpr ( WorldStateT::kMaxRelations <= 64u ) {
		return makeCompact64CortexHtnRelations();
	} else {
		return makeUnifiedCortexHtnRelations();
	}
}

// ============================================================================
// Templated Zero-Alloc SensoryCortex -> Any WorldStateBase Bridge
// Enables full 60..64 export into UnifiedHtnWorldState (1024 relations) as well
// as compact-64 export into standard htn::WorldState (64 relations).
// ============================================================================
template <class WorldStateT>
inline void
syncCortexToWorldState( const engine::ecs::Registry& registry, WorldStateT& ws,
						const senses::CortexHtnRelations& rels = defaultCortexHtnRelationsFor<WorldStateT>(),
						const senses::SensoryCortexSystem* cortexSys = nullptr,
						const senses::GustatorySystem* tasteSys = nullptr ) noexcept {
	if ( cortexSys != nullptr ) {
		cortexSys->syncSystemToHtnWorldState( registry, ws, rels, tasteSys );
		return;
	}
	(void)ws.retractMatching( rels.perceivesSource, 4u );
	(void)ws.retractMatching( rels.fusedHypothesis, 4u );
	(void)ws.retractMatching( rels.attentionBearing, 4u );
	(void)ws.retractMatching( rels.sensoryOverload, 2u );
	(void)ws.retractMatching( rels.avoidsChemical, 2u );

	registry.view<senses::SensoryCortexComponent>( [&]( engine::ecs::Entity e,
														const senses::SensoryCortexComponent& cx ) noexcept {
		if ( !cx.isEnabled() ) {
			return;
		}
		const uint32_t eid = e.index;
		if ( cx.attentionSalience01 > 0.10f ) {
			(void)ws.assertFact( rels.attentionBearing, 4u, eid, encodeHtnCoordM( cx.attentionDir[0] ),
								 encodeHtnCoordM( cx.attentionDir[1] ), encodeHtnCoordM( cx.attentionDir[2] ) );
		}
		if ( cx.overloadLevel01 > 0.10f ) {
			const uint32_t perm = static_cast<uint32_t>( std::lround( cx.overloadLevel01 * 1000.0f ) );
			(void)ws.assertFact( rels.sensoryOverload, 2u, eid, perm );
		}
		if ( cx.hasEmergentHypothesis() ) {
			const uint32_t confPerm =
				static_cast<uint32_t>( std::lround( cx.emergentConfidence01() * 1000.0f ) );
			const auto* pb = cx.primaryBelief();
			const uint32_t uncCm =
				pb ? static_cast<uint32_t>( std::lround( pb->uncertaintyRadiusM * 100.0f ) ) : 100u;
			(void)ws.assertFact( rels.fusedHypothesis, 4u, eid, cx.emergentHypothesisTag, confPerm, uncCm );
		}
		for ( const auto& b : cx.beliefs ) {
			if ( !b.isActive() ) {
				continue;
			}
			const uint32_t confPerm = static_cast<uint32_t>( std::lround( b.confidence01() * 1000.0f ) );
			if ( static_cast<bool>( b.sourceEntity ) ) {
				(void)ws.assertFact( rels.perceivesSource, 4u, eid, b.sourceEntity.index, b.modalityMask,
									 confPerm );
			}
		}
		if ( tasteSys != nullptr ) {
			tasteSys->forEachEntityAversion( registry, e, [&]( const senses::TasteAversionEntry& av ) noexcept {
				if ( av.chemicalSignatureId != 0u && av.aversion01() >= 0.35f ) {
					(void)ws.assertFact( rels.avoidsChemical, 2u, eid, av.chemicalSignatureId );
				}
			} );
		} else if ( const auto* taste = registry.get<senses::TasteSenseComponent>( e ) ) {
			for ( const auto& av : taste->aversionRing ) {
				if ( av.chemicalSignatureId != 0u && av.aversion01() >= 0.35f ) {
					(void)ws.assertFact( rels.avoidsChemical, 2u, eid, av.chemicalSignatureId );
				}
			}
		}
	} );
}

// Runtime monotonic allocator for game/application custom relation IDs [256..1023].
class HtnCustomRelationAllocator {
	static constexpr uint16_t kMaxSupportedCapacity = HtnRelationRegistry::kUnifiedWorldStateMaxRelations;
	uint16_t nextId_ = HtnRelationRegistry::kGameCustomStart;
	uint16_t maxExclusive_ = kMaxSupportedCapacity;

	[[nodiscard]] static constexpr uint16_t clampCapacity( uint16_t cap ) noexcept {
		if ( cap < HtnRelationRegistry::kGameCustomStart )
			return HtnRelationRegistry::kGameCustomStart;
		if ( cap > kMaxSupportedCapacity )
			return kMaxSupportedCapacity;
		return cap;
	}

public:
	constexpr explicit HtnCustomRelationAllocator(
		uint16_t maxRelationCapacity = HtnRelationRegistry::kUnifiedWorldStateMaxRelations ) noexcept
		: nextId_( HtnRelationRegistry::kGameCustomStart ),
		  maxExclusive_( clampCapacity( maxRelationCapacity ) ) {}

	[[nodiscard]] constexpr std::optional<uint16_t> allocate() noexcept {
		if ( nextId_ >= maxExclusive_ ) {
			return std::nullopt;
		}
		return nextId_++;
	}

	[[nodiscard]] constexpr uint16_t remaining() const noexcept {
		return nextId_ < maxExclusive_ ? static_cast<uint16_t>( maxExclusive_ - nextId_ ) : 0u;
	}

	constexpr void reset() noexcept { nextId_ = HtnRelationRegistry::kGameCustomStart; }
};

// ============================================================================
// Compile-Time Disjointness & Containment Proofs (`static_assert`)
// ============================================================================
namespace detail {

[[nodiscard]] constexpr bool verifyAllIdsDisjoint( const UnifiedHtnRelationSet& s ) noexcept {
	const std::array<uint16_t, 21u> ids = {
		s.perception.seesTarget,
		s.perception.heardStimulus,
		s.perception.lastKnownPos,
		s.perception.alertState,
		s.squad.hasRole,
		s.squad.hasAttackToken,
		s.squad.squadState,
		s.utility.activeGoal,
		s.affordances.bestAffordance,
		s.affordances.affordanceAction,
		s.affordances.hazardWarning,
		s.affordances.worldAffordanceAt,
		s.social.moraleState,
		s.social.knownRumor,
		s.social.rumorResponse,
		s.social.simLodTier,
		s.cortex.perceivesSource,
		s.cortex.fusedHypothesis,
		s.cortex.attentionBearing,
		s.cortex.sensoryOverload,
		s.cortex.avoidsChemical,
	};
	for ( size_t i = 0u; i < ids.size(); ++i ) {
		for ( size_t j = i + 1u; j < ids.size(); ++j ) {
			if ( ids[i] == ids[j] ) {
				return false;
			}
		}
	}
	return true;
}

[[nodiscard]] constexpr bool verifyUnifiedRangeOwnership() noexcept {
	const auto s = makeUnifiedHtnRelationSet();
	return HtnRelationRegistry::kPerception.contains( s.perception.seesTarget ) &&
		   HtnRelationRegistry::kPerception.contains( s.perception.heardStimulus ) &&
		   HtnRelationRegistry::kPerception.contains( s.perception.lastKnownPos ) &&
		   HtnRelationRegistry::kPerception.contains( s.perception.alertState ) &&
		   HtnRelationRegistry::kSquad.contains( s.squad.hasRole ) &&
		   HtnRelationRegistry::kSquad.contains( s.squad.hasAttackToken ) &&
		   HtnRelationRegistry::kSquad.contains( s.squad.squadState ) &&
		   HtnRelationRegistry::kUtility.contains( s.utility.activeGoal ) &&
		   HtnRelationRegistry::kAffordances.contains( s.affordances.bestAffordance ) &&
		   HtnRelationRegistry::kAffordances.contains( s.affordances.affordanceAction ) &&
		   HtnRelationRegistry::kAffordances.contains( s.affordances.hazardWarning ) &&
		   HtnRelationRegistry::kAffordances.contains( s.affordances.worldAffordanceAt ) &&
		   HtnRelationRegistry::kSocial.contains( s.social.moraleState ) &&
		   HtnRelationRegistry::kSocial.contains( s.social.knownRumor ) &&
		   HtnRelationRegistry::kSocial.contains( s.social.rumorResponse ) &&
		   HtnRelationRegistry::kSocial.contains( s.social.simLodTier ) &&
		   HtnRelationRegistry::kSensoryCortex.contains( s.cortex.perceivesSource ) &&
		   HtnRelationRegistry::kSensoryCortex.contains( s.cortex.fusedHypothesis ) &&
		   HtnRelationRegistry::kSensoryCortex.contains( s.cortex.attentionBearing ) &&
		   HtnRelationRegistry::kSensoryCortex.contains( s.cortex.sensoryOverload ) &&
		   HtnRelationRegistry::kSensoryCortex.contains( s.cortex.avoidsChemical );
}

[[nodiscard]] constexpr bool verifyCompact64FitsDefaultWorldState() noexcept {
	const auto s = makeCompact64HtnRelationSet();
	const std::array<uint16_t, 21u> ids = {
		s.perception.seesTarget,
		s.perception.heardStimulus,
		s.perception.lastKnownPos,
		s.perception.alertState,
		s.squad.hasRole,
		s.squad.hasAttackToken,
		s.squad.squadState,
		s.utility.activeGoal,
		s.affordances.bestAffordance,
		s.affordances.affordanceAction,
		s.affordances.hazardWarning,
		s.affordances.worldAffordanceAt,
		s.social.moraleState,
		s.social.knownRumor,
		s.social.rumorResponse,
		s.social.simLodTier,
		s.cortex.perceivesSource,
		s.cortex.fusedHypothesis,
		s.cortex.attentionBearing,
		s.cortex.sensoryOverload,
		s.cortex.avoidsChemical,
	};
	for ( uint16_t id : ids ) {
		if ( !HtnRelationRegistry::fitsDefaultWorldState( id ) ) {
			return false;
		}
	}
	return verifyAllIdsDisjoint( s );
}

} // namespace detail

static_assert( HtnRelationRegistry::allRangesValidAndDisjoint(),
			   "All canonical HTN relation ranges must be valid and pairwise disjoint" );
static_assert( detail::verifyAllIdsDisjoint( makeUnifiedHtnRelationSet() ),
			   "Unified HTN relation IDs across all 6 AI systems must be pairwise unique" );
static_assert( detail::verifyUnifiedRangeOwnership(),
			   "Every unified HTN relation ID must reside strictly inside its owning range" );
static_assert( detail::verifyCompact64FitsDefaultWorldState(),
			   "Compact-64 HTN relation set must be disjoint and strictly < 64" );
static_assert( HtnRelationRegistry::kGameCustom.endInclusive < UnifiedHtnWorldState::kMaxRelations,
			   "UnifiedHtnWorldState must store every game custom relation ID advertised by HtnRelationRegistry" );

} // namespace engine::ai
