#pragma once
#include "Engine/AI/Character/BeliefAndTheoryOfMind.hpp"
#include "Engine/AI/Character/DrivesAndSchedules.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalQuery.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Diagnostics/ModuleAdoptionAndPlatform.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Game/AI/Generated/OrraEncounterHtn.hpp"
#include "Game/Graphs/Generated/CombatCover.hpp"
#include "Game/Graphs/Generated/EvasionLoad.hpp"
#include "Game/Graphs/Generated/ReplyBell.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

namespace game::orra::ai {

struct EncounterBridgeConfig {
	uint32_t maxPackSize = 8u;
	uint32_t maxInvalidatedZones = 8u;
	float defaultMaxSpeedCmps = 460.f;
	float blockScale = 0.35f;
	float resistAt = 0.60f;
	float formFloor = 0.25f;
	float legFloor = 0.25f;
	float coreFloor = 0.25f;
	float armFloor = 0.20f;
	float defaultLateralCm = 45.f;
	float defaultRangeCm = 180.f;
	uint32_t defaultStamina = 80u;
	float impactThreatDelta = 0.45f;
	uint32_t impactStaminaCost = 15u;
	uint32_t minStaminaAfterImpact = 5u;
	uint32_t detachedStamina = 10u;
	float strikeBaseImpulseNs = 25.f;
	float strikeImpulseArgScale = 0.5f;

	[[nodiscard]] static ::engine::core::ConfigResult<EncounterBridgeConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		EncounterBridgeConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.maxPackSize = r.requireUint( "max_pack_size", 1u, 64u );
		cfg.maxInvalidatedZones = r.requireUint( "max_invalidated_zones", 1u, 64u );
		cfg.defaultMaxSpeedCmps = r.requireFloat( "default_max_speed_cmps", 50.f, 2000.f );
		cfg.blockScale = r.requireFloat( "block_scale", 0.f, 1.f );
		cfg.resistAt = r.requireFloat( "resist_at", 0.f, 1.f );
		cfg.formFloor = r.requireFloat( "form_floor", 0.f, 1.f );
		cfg.legFloor = r.requireFloat( "leg_floor", 0.f, 1.f );
		cfg.coreFloor = r.requireFloat( "core_floor", 0.f, 1.f );
		cfg.armFloor = r.requireFloat( "arm_floor", 0.f, 1.f );
		cfg.defaultLateralCm = r.requireFloat( "default_lateral_cm", 0.f, 1000.f );
		cfg.defaultRangeCm = r.requireFloat( "default_range_cm", 10.f, 5000.f );
		cfg.defaultStamina = r.requireUint( "default_stamina", 1u, 200u );
		cfg.impactThreatDelta = r.requireFloat( "impact_threat_delta", 0.f, 1.f );
		cfg.impactStaminaCost = r.requireUint( "impact_stamina_cost", 0u, 100u );
		cfg.minStaminaAfterImpact = r.requireUint( "min_stamina_after_impact", 0u, 100u );
		cfg.detachedStamina = r.requireUint( "detached_stamina", 0u, 100u );
		cfg.strikeBaseImpulseNs = r.requireFloat( "strike_base_impulse_ns", 1.f, 500.f );
		cfg.strikeImpulseArgScale = r.requireFloat( "strike_impulse_arg_scale", 0.f, 10.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<EncounterBridgeConfig>( std::move( status ).error() );
		return ::engine::core::configOk<EncounterBridgeConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const EncounterBridgeConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<EncounterBridgeConfig>( "AI/EncounterBridge" );
	}
};

} // namespace game::orra::ai

namespace orra::ai {

namespace events = ::engine::events;
namespace tick = ::engine::tick;
namespace fx = ::engine::fx;
using ::engine::ai::htn::ByrdTrace;
using ::engine::ai::htn::kAny;
using ::engine::ai::htn::WorldState;
using ::engine::ecs::Components;
using ::engine::ecs::Context;
using ::engine::ecs::Delivery;
using ::engine::ecs::Entity;
using ::engine::ecs::Messages;
using ::engine::ecs::Registry;
using ::engine::ecs::TraitsList;

// ============================================================================
// Canonical Compact-64 Disjoint Relation IDs for Frontier AI WorldState Sync
// (Disjoint from OrraEncounter::Relation [0..9], Perception [10..13],
//  SquadDirector [20..22], and Compact-64 SensoryCortex [59..63])
// ============================================================================

struct FrontierEncounterHtnRelations {
	::engine::ai::PerceptionHtnRelations perception = ::engine::ai::makeUnifiedPerceptionHtnRelations();
	::engine::ai::SquadHtnRelations squad = ::engine::ai::makeUnifiedSquadHtnRelations();
	::engine::ai::senses::CortexHtnRelations cortex = ::engine::ai::makeCompact64CortexHtnRelations();
	uint16_t bestCover = 23u;		  // arity 3: (agentId, coverId, scorePermille)
	uint16_t coverIntactCount = 24u;  // arity 2: (squadId, intactCoverCount)
	uint16_t beliefConfidence = 31u;  // arity 4: (agentId, targetId, confPermille, taskKind)
	uint16_t theoryOfMind = 32u;	  // arity 4: (agentId, targetId, tomTagMask, targetAwarenessPermille)
	uint16_t dominantEmotion = 33u;	  // arity 3: (agentId, DominantEmotion, acuteStressPermille)
	uint16_t emotionalBias = 34u;	  // arity 3: (agentId, aggressionBiasedPermille, retreatPermille)
	uint16_t safetyDrive = 35u;		  // arity 3: (agentId, safetyPermille, interruptedFlag)
};

namespace detail {

[[nodiscard]] constexpr bool verifyEncounterHtnRelationsDisjoint() noexcept {
	constexpr FrontierEncounterHtnRelations r{};
	constexpr std::array<uint16_t, 19u> ids = {
		r.perception.seesTarget,
		r.perception.heardStimulus,
		r.perception.lastKnownPos,
		r.perception.alertState,
		r.squad.hasRole,
		r.squad.hasAttackToken,
		r.squad.squadState,
		r.bestCover,
		r.coverIntactCount,
		r.beliefConfidence,
		r.theoryOfMind,
		r.dominantEmotion,
		r.emotionalBias,
		r.safetyDrive,
		r.cortex.perceivesSource,
		r.cortex.fusedHypothesis,
		r.cortex.attentionBearing,
		r.cortex.sensoryOverload,
		r.cortex.avoidsChemical,
	};
	for ( size_t i = 0u; i < ids.size(); ++i ) {
		if ( ids[i] < static_cast<uint16_t>( OrraEncounter::Relation::Count ) ||
			 ids[i] >= WorldState::kMaxRelations ) {
			return false;
		}
		for ( size_t j = i + 1u; j < ids.size(); ++j ) {
			if ( ids[i] == ids[j] ) {
				return false;
			}
		}
	}
	return true;
}

static_assert( verifyEncounterHtnRelationsDisjoint(),
			   "Frontier AI HTN relations must fit in WorldState (< 64) and stay disjoint from OrraEncounter" );

[[nodiscard]] inline ::engine::core::V3 safeNormalize3( ::engine::core::V3 v,
														::engine::core::V3 fallback = { 1.0f, 0.0f, 0.0f } ) noexcept {
	const float l2 = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( l2 > 1e-12f && std::isfinite( l2 ) )
		return v * ( 1.0f / std::sqrt( l2 ) );
	return fallback;
}

[[nodiscard]] inline uint32_t toPermille( float x ) noexcept {
	return static_cast<uint32_t>( std::lround( std::clamp( x, 0.0f, 1.0f ) * 1000.0f ) );
}

} // namespace detail

// ============================================================================
// Declarative Component Traits (O(1) Registry::hasTrait<T> filtering)
// ============================================================================

struct CoordinatorTrait {};
struct TacticalAgentTrait {};
struct LocomotionTrait {};
struct CombatTrait {};
struct AudioTrait {};

// ============================================================================
// Typed Effect Messages routed through Entity::dispatch() + orra::fx::Effect
// ============================================================================

enum class ActuationError : uint8_t {
	InvalidTarget = 1u,
	RejectedByGraph = 2u,
};

struct ActuationServices {
	float blockScale = 0.35f;
	float resistAt = 0.60f;
	float formFloor = 0.25f;
	float legFloor = 0.25f;
	float coreFloor = 0.25f;
	float armFloor = 0.20f;
	float lateralCm = 45.0f;
	float rangeCm = 180.0f;
	events::EventBus* eventBus = nullptr;
	events::SimTimeNs simTimeNs = 0u;
	events::DomainId sourceDomain = tick::domainId( tick::Domain::AiHtnPlanning );
};

struct MoveReply {
	bool admitted = false;
	uint32_t destination = 0u;
	uint32_t speedMode = 0u;
	float speedScale = 0.0f;
	float coverScale = 1.0f;
	uint32_t handlersVisited = 0u;
};

struct MoveCommandMsg {
	using Reply = MoveReply;
	using Error = ActuationError;
	using Services = ActuationServices;

	uint32_t destination = 0u;
	uint32_t speedMode = 1u;
	bool isCover = false;
	bool roll = false;
	float form = 0.85f;
	float legs = 0.85f;
	float core = 0.85f;
	float arms = 0.80f;
	float drive = 0.85f;
	float armor = 0.65f;
	float wear = 0.10f;

	Reply initial() const noexcept { return { false, destination, speedMode, 0.0f, 1.0f, 0u }; }
};

struct TelegraphReply {
	bool active = false;
	bool blocked = false;
	bool suppressed = false;
	float effectiveIntensity = 0.0f;
	float coverScale = 1.0f;
	uint32_t handlersVisited = 0u;
};

struct TelegraphAttackMsg {
	using Reply = TelegraphReply;
	using Error = ActuationError;
	using Services = ActuationServices;

	uint32_t targetId = 0u;
	float intensity = 0.8f;
	bool brace = false;
	float armor = 0.65f;
	float wear = 0.10f;
	bool disabled = false;

	Reply initial() const noexcept { return { false, false, false, intensity, 1.0f, 0u }; }
};

struct ImpulseReply {
	float appliedImpulse = 0.0f;
	bool blocked = false;
	bool suppressed = false;
	float coverScale = 1.0f;
	uint32_t handlersVisited = 0u;
};

struct ApplyImpulseMsg {
	using Reply = ImpulseReply;
	using Error = ActuationError;
	using Services = ActuationServices;

	uint32_t targetId = 0u;
	float baseImpulse = 40.0f;
	bool heldGuard = false;
	float armor = 0.65f;
	float wear = 0.10f;
	bool disabled = false;
	Entity sourceEntity{};

	Reply initial() const noexcept { return { baseImpulse, false, false, 1.0f, 0u }; }
};

struct AudioReply {
	bool struck = false;
	float panCode = 0.0f;
	uint32_t cueId = 0u;
	uint32_t handlersVisited = 0u;
};

struct TriggerAudioMsg {
	using Reply = AudioReply;
	using Error = ActuationError;
	using Services = ActuationServices;

	uint32_t cueId = 0u;
	bool addressed = true;
	bool open = true;
	bool eligible = true;
	bool latched = false;
	float lateralCm = 45.0f;
	float rangeCm = 180.0f;

	Reply initial() const noexcept { return { false, 0.0f, cueId, 0u }; }
};

// ============================================================================
// Decima Open-Dispatch Actuator Components Driven by Compiled NodeGraphs
// ============================================================================

struct LocomotionComponent {
	using Traits = TraitsList<LocomotionTrait>;
	using Handles = Messages<MoveCommandMsg>;

	float maxSpeedCmps = 460.0f;

	auto receive( const MoveCommandMsg& msg, const MoveReply& prior ) const {
		return fx::defer<MoveReply, ActuationError, ActuationServices>( [msg, prior, maxSpd = maxSpeedCmps](
																			const ActuationServices& svc ) {
			const graph::EvasionLoad::Inputs evIn{
				msg.form,	   svc.formFloor, msg.legs,		svc.legFloor, msg.core,
				svc.coreFloor, msg.arms,	  svc.armFloor, msg.drive,	  msg.roll,
			};
			const auto evOut = graph::EvasionLoad::evaluate( evIn );
			float coverScale = 1.0f;
			if ( msg.isCover ) {
				const auto cov = graph::CombatCover::evaluate(
					{ msg.armor, msg.wear, false, true, svc.blockScale, svc.resistAt } );
				coverScale = cov.scale;
			}
			const float modeFactor = ( msg.speedMode >= 2u ) ? 1.0f : ( msg.speedMode == 1u ? 0.68f : 0.35f );
			const MoveReply next{
				evOut.admit,   msg.destination,
				msg.speedMode, evOut.admit ? ( maxSpd * modeFactor ) : 0.0f,
				coverScale,	   prior.handlersVisited + 1u,
			};
			return fx::Result<MoveReply, ActuationError>::success( next );
		} );
	}
};

struct CombatActuatorComponent {
	using Traits = TraitsList<CombatTrait>;
	using Handles = Messages<TelegraphAttackMsg, ApplyImpulseMsg>;

	float weaponMassScale = 1.0f;

	auto receive( const TelegraphAttackMsg& msg, const TelegraphReply& prior ) const {
		return fx::defer<TelegraphReply, ActuationError, ActuationServices>(
			[msg, prior]( const ActuationServices& svc ) {
				const auto cov = graph::CombatCover::evaluate(
					{ msg.armor, msg.wear, msg.disabled, msg.brace, svc.blockScale, svc.resistAt } );
				const TelegraphReply next{
					!msg.disabled, cov.blocked,
					cov.suppress,  msg.intensity * ( msg.brace ? ( 1.0f - 0.25f * cov.scale ) : 1.0f ),
					cov.scale,	   prior.handlersVisited + 1u,
				};
				return fx::Result<TelegraphReply, ActuationError>::success( next );
			} );
	}

	auto receive( const ApplyImpulseMsg& msg, const ImpulseReply& prior ) const {
		return fx::defer<ImpulseReply, ActuationError, ActuationServices>(
			[msg, prior, scale = weaponMassScale]( const ActuationServices& svc ) {
				const auto cov = graph::CombatCover::evaluate(
					{ msg.armor, msg.wear, msg.disabled, msg.heldGuard, svc.blockScale, svc.resistAt } );
				const float applied = msg.baseImpulse * scale * cov.scale;
				if ( svc.eventBus != nullptr ) {
					events::CombatImpactEvent impact{};
					impact.attacker = msg.sourceEntity;
					impact.impulseNs = applied;
					impact.energyJ = applied * 0.5f;
					impact.parried = cov.blocked ? 1u : 0u;
					svc.eventBus->publish( svc.simTimeNs, svc.sourceDomain, impact, msg.sourceEntity );
				}
				const ImpulseReply next{
					applied, cov.blocked, cov.suppress, cov.scale, prior.handlersVisited + 1u,
				};
				return fx::Result<ImpulseReply, ActuationError>::success( next );
			} );
	}
};

struct AudioEmitterComponent {
	using Traits = TraitsList<AudioTrait>;
	using Handles = Messages<TriggerAudioMsg>;

	float gainScale = 1.0f;

	auto receive( const TriggerAudioMsg& msg, const AudioReply& prior ) const {
		return fx::defer<AudioReply, ActuationError, ActuationServices>( [msg, prior, gain = gainScale](
																			 const ActuationServices& svc ) {
			const float lat = ( msg.lateralCm != 0.0f ) ? msg.lateralCm : svc.lateralCm;
			const float rng = ( msg.rangeCm > 0.0f ) ? msg.rangeCm : svc.rangeCm;
			const auto bell =
				graph::ReplyBell::evaluate( { msg.addressed, msg.open, msg.eligible, msg.latched, lat, rng } );
			const AudioReply next{
				bell.strike && gain > 0.0f,
				bell.panCode,
				msg.cueId,
				prior.handlersVisited + 1u,
			};
			return fx::Result<AudioReply, ActuationError>::success( next );
		} );
	}
};

// ============================================================================
// Dual-Tier HTN Components Driven by Frontier Engine AI Subsystems
// (Tier 1 HerdCoordinator + SquadDirector/TacticalQuery, Tier 2 AgentAI)
// ============================================================================

struct HerdCoordinatorComponent {
	using Traits = TraitsList<CoordinatorTrait>;
	using Handles = Messages<>;

	uint32_t squadId = 1u;
	uint32_t targetId = 900u;
	OrraEncounter::Plan herdPlan{};
	uint32_t fullPlans = 0u;
	uint32_t surgicalRepairs = 0u;

	// Live tactical state mirrored from Frontier SquadDirector & TacticalQuerySystem
	::engine::ai::SquadManeuver activeManeuver = ::engine::ai::SquadManeuver::Idle;
	uint32_t activeMeleeTokens = 0u;
	uint32_t intactCoverSegments = 0u;
	uint32_t lastBestCoverId = 0u;
	float lastCoverScore = 0.0f;

	bool planHerd( const WorldState& world, ByrdTrace* trace = nullptr ) noexcept {
		const bool ok = OrraEncounter::planHerdPlan( world, herdPlan, squadId, targetId, trace );
		if ( ok )
			++fullPlans;
		return ok;
	}

	// Apply Tier-1 role assignments into WorldState outside read-only planning.
	// Returns count of role/slot directives applied.
	uint32_t applyRoleAssignments( WorldState& world ) const noexcept {
		uint32_t applied = 0u;
		for ( uint16_t i = 0u; i < herdPlan.size; ++i ) {
			const auto& step = herdPlan.steps[i];
			if ( step.action == OrraEncounter::Action::AssignRole ) {
				const uint32_t agent = step.args[1u];
				const uint32_t role = step.args[2u];
				if ( !world.containsExact<2u>( uint16_t( OrraEncounter::Relation::HasRole ), agent, role ) ) {
					world.retractMatching( uint16_t( OrraEncounter::Relation::HasRole ), 2u, agent, kAny );
					OrraEncounter::assertHasRole( world, agent, role );
				}
				++applied;
			}
		}
		return applied;
	}

	// Sync Frontier SquadDirector maneuver/token budget + CoverGraph integrity onto this coordinator.
	void syncFromSquadDirector( const ::engine::ai::SquadDirector& director,
								const ::engine::ai::CoverGraph& coverGraph ) noexcept {
		if ( const auto* sq = director.getSquad( static_cast<uint16_t>( squadId ) ) ) {
			activeManeuver = sq->maneuver;
		}
		activeMeleeTokens = director.activeTokenCount( ::engine::ai::AttackTokenKind::Melee );
		intactCoverSegments = coverGraph.intactCount();
	}

	// Surgically repair only branches affected by an event (subject and/or zone).
	// Falls back to full herd replan only if incremental repair fails.
	bool repairOrReplan( WorldState& world, uint32_t affectedSubject, uint32_t affectedZone,
						 ByrdTrace* trace = nullptr ) noexcept {
		bool anyFailed = false;
		const uint32_t repaired = OrraEncounter::repairMatchingBranches( world, herdPlan, affectedSubject,
																		 affectedZone, anyFailed, trace );
		if ( repaired > 0u && !anyFailed ) {
			surgicalRepairs += repaired;
			applyRoleAssignments( world );
			return true;
		}
		if ( anyFailed || herdPlan.empty() ) {
			if ( planHerd( world, trace ) ) {
				applyRoleAssignments( world );
				return true;
			}
			return false;
		}
		return true;
	}
};

struct AgentAIComponent {
	using Traits = TraitsList<TacticalAgentTrait>;
	using Handles = Messages<>;

	uint32_t agentId = 1u;
	uint32_t squadId = 1u;
	uint32_t stamina = 80u;
	float armor = 0.70f;
	float armorWear = 0.10f;
	float form = 0.85f;
	float legs = 0.85f;
	float core = 0.85f;
	float arms = 0.80f;
	float drive = 0.85f;
	float threatPressure = 0.35f;
	float spacingCrowding = 0.15f;
	bool weaponDisabled = false;
	bool braceHeld = false;
	uint16_t previousVanguardMethod = 0xFFFFu;
	OrraEncounter::Plan activePlan{};
	uint32_t fullPlans = 0u;
	uint32_t surgicalRepairs = 0u;

	// Live Frontier AI state synchronized from Perception, SensoryCortex, SquadDirector,
	// TacticalQuery, BeliefAndTheoryOfMind, PersonalityAndEmotion, and DrivesAndSchedules.
	::engine::ai::AlertState perceptionAlert = ::engine::ai::AlertState::Unaware;
	float awareness01 = 0.0f;
	float fusedConfidence01 = 0.0f;
	float beliefConfidence01 = 0.0f;
	::engine::ai::SquadRole squadRole = ::engine::ai::SquadRole::Unassigned;
	bool hasAttackToken = false;
	uint32_t bestCoverId = 0u;
	float bestCoverScore = 0.0f;
	::engine::ai::character::DominantEmotion dominantEmotion = ::engine::ai::character::DominantEmotion::Calm;
	float aggressionBias = 0.0f;
	float fearStress01 = 0.0f;
	float safetyDrive01 = 0.90f;
	uint8_t tomTagMask = ::engine::ai::character::tom_tags::kNone;
	::engine::ai::character::InvestigationTaskKind investigationTask =
		::engine::ai::character::InvestigationTaskKind::None;
	::engine::ai::character::PersonalityArchetype personalityArchetype =
		::engine::ai::character::PersonalityArchetype::Balanced;
	float posM[3]{ 0.0f, 0.0f, 0.0f };
	float forwardM[3]{ 1.0f, 0.0f, 0.0f };
	bool hasCustomPose = false;

	OrraEncounter::UtilityContext makeUtility( const WorldState& world ) const noexcept {
		OrraEncounter::UtilityContext u{};
		u.threatPressure = std::clamp( threatPressure, 0.0f, 1.0f );
		u.fatigue = std::clamp( 1.0f - float( stamina ) * 0.01f, 0.0f, 1.0f );
		u.spacingCrowding = std::clamp( spacingCrowding, 0.0f, 1.0f );
		if ( awareness01 > 0.0f ) {
			u.alertLevel = std::clamp( awareness01, 0.0f, 1.0f );
		} else if ( world.containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
											 uint32_t( OrraEncounter::Symbol::AlertCombat ) ) ) {
			u.alertLevel = 1.0f;
		} else if ( world.containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
											 uint32_t( OrraEncounter::Symbol::AlertSearch ) ) ) {
			u.alertLevel = 0.5f;
		} else {
			u.alertLevel = 0.0f;
		}
		u.previousMethod = previousVanguardMethod;
		(void)world.findFirstKeyed2( uint16_t( OrraEncounter::Relation::HasRole ), agentId, u.activeRole );
		return u;
	}

	bool planAgent( const WorldState& world, ByrdTrace* trace = nullptr ) noexcept {
		const auto util = makeUtility( world );
		const bool ok =
			OrraEncounter::planAgentPlan( world, activePlan, agentId, squadId, stamina, trace, &util );
		if ( ok ) {
			++fullPlans;
			const uint16_t vm =
				activePlan.chosenMethod[uint16_t( OrraEncounter::TaskId::ExecuteVanguardEngagement )];
			if ( vm != 0xFFFFu )
				previousVanguardMethod = vm;
		}
		return ok;
	}

	bool repairOrReplan( const WorldState& world, uint32_t affectedZone, ByrdTrace* trace = nullptr ) noexcept {
		const auto util = makeUtility( world );
		for ( size_t i = 0u; i < activePlan.branchCount; ++i ) {
			auto& b = activePlan.branches[i];
			if ( b.valid && b.subjectId == agentId &&
				 ( b.taskId == uint16_t( OrraEncounter::TaskId::ExecuteFlankManeuver ) ||
				   b.taskId == uint16_t( OrraEncounter::TaskId::ExecuteVanguardEngagement ) ) ) {
				b.params[2u] = stamina;
			}
		}
		bool anyFailed = false;
		const uint32_t repaired = OrraEncounter::repairMatchingBranches(
			world, activePlan, agentId, affectedZone, anyFailed, trace, &util );
		if ( repaired > 0u && !anyFailed ) {
			surgicalRepairs += repaired;
			const uint16_t vm =
				activePlan.chosenMethod[uint16_t( OrraEncounter::TaskId::ExecuteVanguardEngagement )];
			if ( vm != 0xFFFFu )
				previousVanguardMethod = vm;
			return true;
		}
		if ( anyFailed || activePlan.empty() )
			return planAgent( world, trace );
		return true;
	}
};

// ============================================================================
// Runtime Bridge: Register Components & Dispatch HTN Plan Steps to Siblings
// ============================================================================

inline void registerEncounterComponents( Registry& world ) {
	world.registerComponent<LocomotionComponent>( 10 );
	world.registerComponent<CombatActuatorComponent>( 20 );
	world.registerComponent<AudioEmitterComponent>( 30 );
	world.registerComponent<::engine::ai::senses::SensoryPoseComponent>( 35 );
	world.registerComponent<::engine::ai::senses::SightSenseComponent>( 40 );
	world.registerComponent<::engine::ai::senses::HearingSenseComponent>( 50 );
	world.registerComponent<::engine::ai::senses::TouchSenseComponent>( 60 );
	world.registerComponent<::engine::ai::senses::SensoryCortexComponent>( 70 );
}

struct StepExecutionReport {
	uint32_t stepsProcessed = 0u;
	uint32_t movesDispatched = 0u;
	uint32_t movesAdmitted = 0u;
	uint32_t telegraphsDispatched = 0u;
	uint32_t impulsesDispatched = 0u;
	uint32_t audioDispatched = 0u;
	uint32_t audioStruck = 0u;
	uint32_t unhandled = 0u;
	uint32_t failed = 0u;
	float totalAppliedImpulse = 0.0f;
	float lastPanCode = 0.0f;
	float lastCoverScale = 1.0f;
};

inline StepExecutionReport executePlanOnEntity( const Registry& world, Entity entity,
												const AgentAIComponent& ai, const OrraEncounter::Plan& plan,
												const ActuationServices& services ) {
	StepExecutionReport report{};
	const Context<ActuationServices> ctx{ world, services };

	for ( uint16_t i = 0u; i < plan.size; ++i ) {
		const auto& step = plan.steps[i];
		++report.stepsProcessed;
		switch ( step.action ) {
			case OrraEncounter::Action::MoveToSlot:
			case OrraEncounter::Action::MoveToCover:
			case OrraEncounter::Action::RetreatToCover: {
				MoveCommandMsg msg{};
				msg.destination = step.args[1u];
				msg.speedMode = ( step.action == OrraEncounter::Action::RetreatToCover ) ? 2u : step.args[2u];
				msg.isCover = ( step.action != OrraEncounter::Action::MoveToSlot );
				msg.roll = ( step.action == OrraEncounter::Action::RetreatToCover );
				msg.form = ai.form;
				msg.legs = ai.legs;
				msg.core = ai.core;
				msg.arms = ai.arms;
				msg.drive = ai.drive;
				msg.armor = ai.armor;
				msg.wear = ai.armorWear;
				++report.movesDispatched;
				auto res = entity.dispatch( msg ).run( ctx );
				if ( res ) {
					if ( res.value().admitted )
						++report.movesAdmitted;
					report.lastCoverScale = res.value().coverScale;
				} else if ( res.error().index() == 0 && std::get<0>( res.error() ) == Delivery::Unhandled ) {
					++report.unhandled;
				} else {
					++report.failed;
				}
				break;
			}
			case OrraEncounter::Action::TelegraphStrike:
			case OrraEncounter::Action::EnterParryGuard: {
				TelegraphAttackMsg msg{};
				msg.targetId = step.args[1u];
				msg.intensity = float( step.args[2u] ) * 0.01f;
				msg.brace = ( step.action == OrraEncounter::Action::EnterParryGuard ) || ai.braceHeld;
				msg.armor = ai.armor;
				msg.wear = ai.armorWear;
				msg.disabled = ai.weaponDisabled;
				++report.telegraphsDispatched;
				auto res = entity.dispatch( msg ).run( ctx );
				if ( res ) {
					report.lastCoverScale = res.value().coverScale;
				} else if ( res.error().index() == 0 && std::get<0>( res.error() ) == Delivery::Unhandled ) {
					++report.unhandled;
				} else {
					++report.failed;
				}
				break;
			}
			case OrraEncounter::Action::ExecuteStrike: {
				ApplyImpulseMsg msg{};
				msg.targetId = step.args[1u];
				msg.baseImpulse = 25.0f + float( step.args[2u] ) * 0.5f;
				msg.heldGuard = ai.braceHeld;
				msg.armor = ai.armor;
				msg.wear = ai.armorWear;
				msg.disabled = ai.weaponDisabled;
				msg.sourceEntity = entity;
				++report.impulsesDispatched;
				auto res = entity.dispatch( msg ).run( ctx );
				if ( res ) {
					report.totalAppliedImpulse += res.value().appliedImpulse;
					report.lastCoverScale = res.value().coverScale;
				} else if ( res.error().index() == 0 && std::get<0>( res.error() ) == Delivery::Unhandled ) {
					++report.unhandled;
				} else {
					++report.failed;
				}
				break;
			}
			case OrraEncounter::Action::ScanSector:
			case OrraEncounter::Action::SignalAlert: {
				TriggerAudioMsg msg{};
				msg.cueId =
					( step.action == OrraEncounter::Action::SignalAlert ) ? step.args[1u] : step.args[2u];
				msg.addressed = true;
				msg.open = true;
				msg.eligible = true;
				msg.latched = false;
				msg.lateralCm = services.lateralCm;
				msg.rangeCm = services.rangeCm;
				++report.audioDispatched;
				auto res = entity.dispatch( msg ).run( ctx );
				if ( res ) {
					if ( res.value().struck )
						++report.audioStruck;
					report.lastPanCode = res.value().panCode;
				} else if ( res.error().index() == 0 && std::get<0>( res.error() ) == Delivery::Unhandled ) {
					++report.unhandled;
				} else {
					++report.failed;
				}
				break;
			}
			case OrraEncounter::Action::AssignRole:
			case OrraEncounter::Action::ReserveFlankSlot:
			case OrraEncounter::Action::None:
			case OrraEncounter::Action::Count:
				break;
		}
	}
	return report;
}

// ============================================================================
// Multi-Rate Event-Driven Frontier AI Controller (20 Hz Baseline + Event Wakeups)
// Integrates PerceptionSystem + SensoryCortexSystem + SquadDirector +
// TacticalQuerySystem + BeliefAndTheoryOfMindWorld + PersonalityEmotionSystem +
// DrivesAndSchedulesSystem + Dual-Tier OrraEncounter HTN + SystemScheduler.
// Zero mutexes / locks, zero steady-state heap allocations on step/tick!
// ============================================================================

struct EncounterTickMetrics {
	uint32_t periodicTicks = 0u;
	uint32_t eventWakeups = 0u;
	uint32_t alertsProcessed = 0u;
	uint32_t impactsProcessed = 0u;
	uint32_t detachmentsProcessed = 0u;
	uint32_t herdRepairs = 0u;
	uint32_t agentRepairs = 0u;
	uint32_t actionsDispatched = 0u;
	events::SimTimeNs lastEventWakeNs = 0u;
};

using AiEncounterContract =
	tick::DomainContract<tick::Emits<>, tick::Consumes<events::HtnAlertEvent, events::CombatImpactEvent,
													   events::MemberDetachedEvent>>;

class AiEncounterController {
	static constexpr size_t kMaxPack = 8u;
	static constexpr size_t kMaxInvalidatedZones = 8u;
	static constexpr uint32_t kMaxCoverSegments = 32u;

	struct PackSlotBinding {
		Entity entity{};
		uint32_t agentId = 0u;
		uint32_t perceptionSlot = UINT32_MAX;
		uint32_t squadMemberIdx = UINT32_MAX;
		uint32_t beliefSlot = ::engine::ai::character::kInvalidBeliefSlot;
		uint32_t emotionSlot = ::engine::ai::character::PersonalityEmotionSystem::kInvalidSlot;
		uint32_t drivesSlot = ::engine::ai::character::DrivesAndSchedulesSystem::kInvalidSlot;
		uint32_t occupiedCoverIdx = ::engine::ai::kInvalidCoverIdx;
		bool detached = false;
	};

	[[nodiscard]] static ::engine::ai::PerceptionConfig makePerceptionCfg() noexcept {
		::engine::ai::PerceptionConfig c{};
		c.maxAgents = static_cast<uint32_t>( kMaxPack );
		c.maxTargets = 4u;
		c.maxAcousticEventsPerTick = 64u;
		c.losBudgetPerTick = 16u;
		c.parallelMinAgents = 64u; // Deterministic single-thread path for pack <= 8
		return c;
	}

	[[nodiscard]] static ::engine::ai::senses::SensoryCortexConfig makeCortexCfg() noexcept {
		::engine::ai::senses::SensoryCortexConfig c{};
		c.maxEntities = static_cast<uint32_t>( kMaxPack );
		c.maxIncomingObservations = 128u;
		c.maxFusedBeliefsPerEntity = 4u; // Inline fast-path (0 sideband allocs)
		c.maxObsPerEntityPerTick = 16u;
		c.parallelMinEntities = 64u;
		return c;
	}

	[[nodiscard]] static ::engine::ai::SquadDirectorConfig makeSquadDirectorCfg() noexcept {
		::engine::ai::SquadDirectorConfig c{};
		c.maxSquads = 4u;
		c.maxMembersPerSquad = static_cast<uint32_t>( kMaxPack );
		c.maxHungarianMembers = static_cast<uint32_t>( kMaxPack );
		c.maxTokenHoldersPerKind = static_cast<uint32_t>( kMaxPack );
		c.maxTokenCooldowns = 16u;
		return c;
	}

	[[nodiscard]] static ::engine::ai::TacticalQueryConfig makeTacticalQueryCfg() noexcept {
		::engine::ai::TacticalQueryConfig c{};
		c.maxCandidates = 128u;
		c.maxCoverSegments = kMaxCoverSegments;
		c.maxTopResults = 8u; // <= kMaxTacticalTopResults (16) => 0 extraTop allocs!
		c.parallelMinCandidates = 256u;
		return c;
	}

	[[nodiscard]] static ::engine::ai::character::BeliefAndTheoryOfMindConfig makeBeliefCfg() noexcept {
		::engine::ai::character::BeliefAndTheoryOfMindConfig c{};
		c.maxNpcs = static_cast<uint32_t>( kMaxPack );
		c.maxBeliefsPerNpc = 8u;
		c.initialBeliefPoolSlotsPerNpc = 8.0f; // Pre-allocate full 8x8=64 nodes => 0 steady-state allocs!
		c.parallelMinNpcs = 64u;
		return c;
	}

	[[nodiscard]] static ::engine::ai::character::PersonalityAndEmotionConfig makeEmotionCfg() noexcept {
		::engine::ai::character::PersonalityAndEmotionConfig c{};
		c.maxNpcs = static_cast<uint32_t>( kMaxPack );
		c.maxAppraisalEventsPerTick = 128u; // Pre-reserved for burst multi-event ticks across all 8 pack members
		c.parallelMinNpcs = 64u;
		return c;
	}

	[[nodiscard]] static ::engine::ai::character::DrivesAndSchedulesConfig makeDrivesCfg() noexcept {
		::engine::ai::character::DrivesAndSchedulesConfig c{};
		c.maxNpcs = static_cast<uint32_t>( kMaxPack );
		c.maxSchedules = 2u;
		c.maxDriveProfiles = 2u;
		c.parallelMinNpcs = 64u;
		return c;
	}

	Registry* registry_ = nullptr;
	WorldState* world_ = nullptr;
	Entity herdEntity_{};
	std::array<Entity, kMaxPack> packEntities_{};
	std::array<PackSlotBinding, kMaxPack> packBindings_{};
	size_t packCount_ = 0u;

	// Frontier AI Engine Subsystems (all pre-reserved in constructor for 0 steady-state allocs!)
	::engine::ai::PerceptionSystem perception_;
	::engine::ai::senses::SensoryCortexSystem cortex_;
	::engine::ai::SquadDirector squadDirector_;
	::engine::ai::TacticalQuerySystem tacticalQuery_;
	::engine::ai::character::BeliefAndTheoryOfMindWorld beliefWorld_;
	::engine::ai::character::PersonalityEmotionSystem emotionSystem_;
	::engine::ai::character::DrivesAndSchedulesSystem drivesSystem_;

	uint16_t guardPerceptionProfileIdx_ = 0u;
	uint16_t guardCortexProfileIdx_ = 0u;
	uint32_t defaultScheduleId_ = 0u;
	uint32_t primaryTargetSlot_ = 0u;
	uint32_t primaryTargetId_ = 900u;
	Entity primaryTargetEntity_{ 900u, 1u };
	::engine::core::V3 targetPosM_{ 0.0f, 0.0f, 0.0f };
	::engine::core::V3 targetVelMps_{ 0.0f, 0.0f, 0.0f };
	::engine::core::V3 targetForwardM_{ -1.0f, 0.0f, 0.0f };
	bool targetCrouched_ = false;
	bool hasExplicitTargetState_ = false;
	bool explicitTargetActive_ = false;

	::engine::ai::PerceptionEnvironment perceptionEnv_{};
	::engine::ai::character::WeatherContext weather_{};
	FrontierEncounterHtnRelations htnRels_{};

	events::EventCursor<events::HtnAlertEvent> alertCursor_{};
	events::EventCursor<events::CombatImpactEvent> impactCursor_{};
	events::EventCursor<events::MemberDetachedEvent> detachCursor_{};

	ActuationServices services_{};
	EncounterTickMetrics metrics_{};
	uint32_t impactStaminaCost_ = 15u;
	uint32_t minStaminaAfterImpact_ = 5u;
	uint32_t detachedStamina_ = 10u;
	float simTimeSec_ = 0.0f;
	bool sleepWhenCalm_ = false;

	static void markFrontierAiModulesRan() noexcept {
		ORRA_MARK_MODULE_RAN( "AI/Perception" );
		ORRA_MARK_MODULE_RAN( "AI/Senses/SensoryCortex" );
		ORRA_MARK_MODULE_RAN( "AI/SquadDirector" );
		ORRA_MARK_MODULE_RAN( "AI/TacticalQuery" );
		ORRA_MARK_MODULE_RAN( "AI/Character/BeliefAndTheoryOfMind" );
		ORRA_MARK_MODULE_RAN( "AI/Character/PersonalityAndEmotion" );
		ORRA_MARK_MODULE_RAN( "AI/Character/DrivesAndSchedules" );
		ORRA_MARK_MODULE_RAN( "AI/HtnRelationRegistry" );
	}

	[[nodiscard]] uint32_t resolveHerdSquadId() const noexcept {
		if ( const auto* herd = registry_->get<HerdCoordinatorComponent>( herdEntity_ ) )
			return herd->squadId;
		return 1u;
	}

	[[nodiscard]] uint32_t resolveHerdTargetId() const noexcept {
		if ( const auto* herd = registry_->get<HerdCoordinatorComponent>( herdEntity_ ) )
			return herd->targetId;
		return primaryTargetId_;
	}

	[[nodiscard]] ::engine::core::V3 computeMemberPositionM( size_t packIdx,
															 const AgentAIComponent& ai ) const noexcept {
		if ( ai.hasCustomPose )
			return ::engine::core::V3{ ai.posM[0], ai.posM[1], ai.posM[2] };

		float distM = 11.0f;
		if ( world_->containsExact<3u>( uint16_t( OrraEncounter::Relation::ThreatNear ), ai.agentId,
										primaryTargetId_, uint32_t( OrraEncounter::Symbol::BandClose ) ) ) {
			distM = 1.8f;
		} else if ( world_->containsExact<3u>( uint16_t( OrraEncounter::Relation::ThreatNear ), ai.agentId,
											   primaryTargetId_, uint32_t( OrraEncounter::Symbol::BandMid ) ) ) {
			distM = 6.5f;
		} else if ( world_->containsExact<3u>( uint16_t( OrraEncounter::Relation::ThreatNear ), ai.agentId,
											   primaryTargetId_, uint32_t( OrraEncounter::Symbol::BandFar ) ) ) {
			distM = 15.0f;
		}

		float relAngle = 0.0f;
		if ( packIdx > 0u ) {
			const float sign = ( ( packIdx & 1u ) != 0u ) ? 1.0f : -1.0f;
			const float tier = static_cast<float>( ( packIdx + 1u ) / 2u );
			relAngle = sign * ( 1.15f + 0.35f * ( tier - 1.0f ) );
		}
		return ::engine::core::V3{
			targetPosM_.x - std::cos( relAngle ) * distM,
			targetPosM_.y + std::sin( relAngle ) * distM,
			targetPosM_.z,
		};
	}

	[[nodiscard]] ::engine::core::V3 computeMemberForwardM( ::engine::core::V3 posM,
															const AgentAIComponent& ai ) const noexcept {
		if ( ai.hasCustomPose ) {
			return detail::safeNormalize3( ::engine::core::V3{ ai.forwardM[0], ai.forwardM[1], ai.forwardM[2] } );
		}
		return detail::safeNormalize3( targetPosM_ - posM, ::engine::core::V3{ 1.0f, 0.0f, 0.0f } );
	}

	[[nodiscard]] ::engine::core::V3 currentMemberEyePosM( size_t packIdx ) const noexcept {
		if ( packIdx < packCount_ ) {
			const auto& b = packBindings_[packIdx];
			if ( b.perceptionSlot < perception_.agentCount() )
				return perception_.agent( b.perceptionSlot ).eyePosM();
		}
		return targetPosM_ + ::engine::core::V3{ -2.0f, 0.0f, 1.55f };
	}

	[[nodiscard]] ::engine::core::V3 currentMemberForwardM( size_t packIdx ) const noexcept {
		if ( packIdx < packCount_ ) {
			const auto& b = packBindings_[packIdx];
			if ( b.perceptionSlot < perception_.agentCount() )
				return perception_.agent( b.perceptionSlot ).forwardM();
		}
		return ::engine::core::V3{ 1.0f, 0.0f, 0.0f };
	}

	[[nodiscard]] bool isWorldHostileOrAlerted( uint32_t squadId ) const noexcept {
		if ( hasExplicitTargetState_ )
			return explicitTargetActive_;
		if ( world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
										uint32_t( OrraEncounter::Symbol::AlertCombat ) ) ||
			 world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
										uint32_t( OrraEncounter::Symbol::AlertSearch ) ) ) {
			return true;
		}
		return world_->exists( uint16_t( OrraEncounter::Relation::ThreatNear ), 3u, kAny, kAny, kAny );
	}

	void syncCoverGraphFromWorld() noexcept {
		auto& cg = tacticalQuery_.coverGraph();
		auto cur = world_->openQuery( uint16_t( OrraEncounter::Relation::CoverNode ), 3u, kAny, kAny, kAny, kAny );
		std::array<uint32_t, 4> row{};
		while ( world_->next( cur, row ) ) {
			const uint32_t coverId = row[0u];
			const uint32_t zoneId = row[1u];
			const uint32_t stateSym = row[2u];
			const bool openAndClear = ( stateSym == uint32_t( OrraEncounter::Symbol::CoverOpen ) ) &&
									  world_->containsExact<1u>( uint16_t( OrraEncounter::Relation::ZoneClear ),
																 zoneId );

			bool exists = false;
			for ( size_t s = 0u; s < cg.segmentCount(); ++s ) {
				if ( cg.segment( s ).id == coverId ) {
					exists = true;
					if ( !openAndClear && cg.segment( s ).intact() ) {
						(void)cg.invalidateCoverByStructure( zoneId );
					}
					break;
				}
			}
			if ( exists || cg.segmentCount() >= kMaxCoverSegments )
				continue;

			const float ang = static_cast<float>( zoneId % 16u ) * 0.39269908f + 0.52359877f;
			constexpr float kCoverRadM = 5.5f;
			const ::engine::core::V3 mid{
				targetPosM_.x - std::cos( ang ) * kCoverRadM,
				targetPosM_.y + std::sin( ang ) * kCoverRadM,
				targetPosM_.z,
			};
			const ::engine::core::V3 normal =
				detail::safeNormalize3( targetPosM_ - mid, ::engine::core::V3{ 1.0f, 0.0f, 0.0f } );
			const ::engine::core::V3 tangent{ -normal.y, normal.x, 0.0f };
			const auto seg = ::engine::ai::CoverSegment::make(
				coverId, mid - tangent * 1.1f, mid + tangent * 1.1f, normal, 1.35f, 0.90f,
				::engine::ai::CoverHeight::Low, ::engine::ai::LeanSide::Both, zoneId, 0u, false, openAndClear );
			(void)cg.addSegment( seg );
		}
	}

	void initFrontierSubsystems() {
		primaryTargetId_ = resolveHerdTargetId();
		primaryTargetEntity_ = Entity{ primaryTargetId_, 1u };

		::engine::ai::PerceptionProfile guardPerc{};
		guardPerc.teamId = 1u;
		guardPerc.squadId = static_cast<uint16_t>( resolveHerdSquadId() );
		guardPerc.fovealRangeM = 28.0f;
		guardPerc.peripheralRangeM = 18.0f;
		guardPerc.hearingRangeM = 36.0f;
		guardPerc.damageAlertImpulse = 1.0f;
		guardPerceptionProfileIdx_ = perception_.registerProfile( guardPerc );

		::engine::ai::PerceptionTarget tgt{};
		tgt.targetId = primaryTargetId_;
		tgt.posM = targetPosM_ + ::engine::core::V3{ 0.0f, 0.0f, 1.2f };
		tgt.velMps = targetVelMps_;
		tgt.visibilityScale = 1.0f;
		tgt.teamId = 0u;
		tgt.crouched = targetCrouched_;
		tgt.active = isWorldHostileOrAlerted( resolveHerdSquadId() );
		primaryTargetSlot_ = perception_.addTarget( tgt );

		guardCortexProfileIdx_ =
			cortex_.registerProfile( ::engine::ai::senses::CortexProfile::humanGuard() );

		// Pre-register default 24h guard schedule for DrivesAndSchedulesSystem (0 steady-state allocs).
		::engine::ai::character::DailySchedule guardSched{};
		::engine::ai::character::ScheduleBlock dayWatch{};
		dayWatch.startHour = 6.0f;
		dayWatch.endHour = 18.0f;
		dayWatch.activityKind = ::engine::ai::character::ActivityKind::Guard;
		dayWatch.indoorOnly = false;
		dayWatch.weatherSensitive = false;
		dayWatch.smartObjectTag = ::engine::ai::character::smart_object_tags::kPatrolPost;
		dayWatch.priority = 0.85f;
		::engine::ai::character::ScheduleBlock nightPatrol{};
		nightPatrol.startHour = 18.0f;
		nightPatrol.endHour = 6.0f;
		nightPatrol.activityKind = ::engine::ai::character::ActivityKind::Patrol;
		nightPatrol.indoorOnly = false;
		nightPatrol.weatherSensitive = false;
		nightPatrol.smartObjectTag = ::engine::ai::character::smart_object_tags::kPatrolPost;
		nightPatrol.priority = 0.85f;
		guardSched.blocks.push_back( dayWatch );
		guardSched.blocks.push_back( nightPatrol );
		defaultScheduleId_ = drivesSystem_.registerSchedule( guardSched );

		syncCoverGraphFromWorld();
		markFrontierAiModulesRan();
	}

	// Execute all Frontier AI Engine subsystems deterministically with 0 heap allocations.
	void stepFrontierAiSubsystems( float dtSec, events::SimTimeNs simTimeNs, events::DomainId sourceDomain,
								   bool sawEvent ) {
		markFrontierAiModulesRan();

		const float effDt = ( dtSec > 1e-5f ) ? dtSec : ( 1.0f / 240.0f );
		simTimeSec_ += effDt;

		const uint32_t squadId = resolveHerdSquadId();
		primaryTargetId_ = resolveHerdTargetId();
		const bool targetActive = isWorldHostileOrAlerted( squadId ) || sawEvent;

		syncCoverGraphFromWorld();

		// 1. Update Perception target & pack poses (0 allocs)
		perception_.setTargetState( primaryTargetSlot_, targetPosM_ + ::engine::core::V3{ 0.0f, 0.0f, 1.2f },
									targetVelMps_, targetCrouched_, 1.0f, targetActive );

		std::array<::engine::core::V3, kMaxPack> memberPosM{};
		std::array<::engine::core::V3, kMaxPack> memberFwdM{};
		std::array<uint32_t, kMaxPack> memberStamina{};
		std::array<bool, kMaxPack> memberValid{};

		for ( size_t i = 0u; i < packCount_; ++i ) {
			const auto& b = packBindings_[i];
			const auto* ai = registry_->get<AgentAIComponent>( b.entity );
			if ( !ai )
				continue;
			memberValid[i] = true;
			memberStamina[i] = ai->stamina;
			memberPosM[i] = computeMemberPositionM( i, *ai );
			memberFwdM[i] = computeMemberForwardM( memberPosM[i], *ai );

			const ::engine::core::V3 eyeM = memberPosM[i] + ::engine::core::V3{ 0.0f, 0.0f, 1.55f };
			if ( b.perceptionSlot < perception_.agentCount() )
				perception_.setAgentPose( b.perceptionSlot, eyeM, memberFwdM[i] );

			const auto sensoryPose =
				::engine::ai::senses::SensoryPoseComponent::make( eyeM, memberFwdM[i], {}, 1u );
			(void)registry_->replace<::engine::ai::senses::SensoryPoseComponent>( b.entity, sensoryPose );

			if ( b.beliefSlot < beliefWorld_.npcCount() ) {
				const float yawRad = std::atan2( memberFwdM[i].y, memberFwdM[i].x );
				beliefWorld_.updateNpcTransform( b.beliefSlot, memberPosM[i] * 100.0f, yawRad );
				if ( !b.detached )
					beliefWorld_.recordBuddyCheckIn( b.beliefSlot, simTimeSec_ );
			}
		}

		// 2. Tick PerceptionSystem (multi-sense dual-cone sight + hearing + proximity + damage + squad alerts)
		perception_.tick( effDt, perceptionEnv_, ::engine::ai::LosCallback{}, nullptr, simTimeNs, sourceDomain,
						  1u );
		perception_.syncToHtnWorldState( *world_, htnRels_.perception );

		// 3. Bridge live Perception cues into SensoryCortexSystem & BeliefAndTheoryOfMindWorld (0 allocs)
		bool anyPerceptionCombat = false;
		bool anyPerceptionSearch = false;
		for ( size_t i = 0u; i < packCount_; ++i ) {
			if ( !memberValid[i] )
				continue;
			const auto& b = packBindings_[i];
			if ( b.perceptionSlot >= perception_.agentCount() )
				continue;
			const auto& pAg = perception_.agent( b.perceptionSlot );
			const auto* pb = perception_.primaryAgentBelief( b.perceptionSlot );

			if ( pAg.alertState == ::engine::ai::AlertState::Combat ||
				 pAg.alertState == ::engine::ai::AlertState::Alert ) {
				anyPerceptionCombat = true;
			} else if ( pAg.alertState == ::engine::ai::AlertState::Curious ||
						pAg.alertState == ::engine::ai::AlertState::Investigating ||
						pAg.alertState == ::engine::ai::AlertState::Search ) {
				anyPerceptionSearch = true;
			}

			if ( pb != nullptr && pb->isCurrentlyVisible() ) {
				::engine::ai::senses::SensoryObservation sObs{};
				sObs.observerEntity = b.entity;
				sObs.sourceEntity = primaryTargetEntity_;
				sObs.setEstimatedPos( pb->lastKnownPosM() );
				sObs.setBearing( detail::safeNormalize3( pb->lastKnownPosM() - pAg.eyePosM(), memberFwdM[i] ) );
				sObs.uncertaintyRadiusM = 0.45f;
				sObs.intensity = std::clamp( std::max( 0.45f, pAg.awareness01 ), 0.0f, 1.0f );
				sObs.confidence = std::clamp( std::max( 0.55f, pb->confidence01() ), 0.0f, 1.0f );
				sObs.timestampSec = simTimeSec_;
				sObs.chemicalOrSemanticTag =
					::engine::ai::senses::toTagU16( ::engine::ai::senses::SensoryTag::Silhouette );
				sObs.modality = ::engine::ai::senses::SenseModality::Sight;
				sObs.flags = ::engine::ai::senses::SensoryObservation::kFlagValid |
							 ::engine::ai::senses::SensoryObservation::kFlagThreat;
				(void)cortex_.submitObservation( sObs );

				if ( b.beliefSlot < beliefWorld_.npcCount() ) {
					(void)beliefWorld_.recordBelief(
						b.beliefSlot, primaryTargetId_, ::engine::ai::character::BeliefFactKind::HostileLocation,
						::engine::ai::character::BeliefProvenance::SawDirectly, pb->lastKnownPosM() * 100.0f,
						std::clamp( std::max( 0.55f, pb->confidence01() ), 0.0f, 1.0f ), simTimeSec_ );
				}
			}

			if ( pAg.heardThisTick() ) {
				::engine::ai::senses::SensoryObservation hObs{};
				hObs.observerEntity = b.entity;
				hObs.sourceEntity = primaryTargetEntity_;
				hObs.setEstimatedPos( pAg.lastSoundPosM() );
				hObs.setBearing( detail::safeNormalize3( pAg.lastSoundPosM() - pAg.eyePosM(), memberFwdM[i] ) );
				hObs.uncertaintyRadiusM = 2.5f;
				hObs.intensity = std::clamp( pAg.lastSoundStrength01(), 0.25f, 1.0f );
				hObs.confidence = std::clamp( pAg.lastSoundStrength01() * 0.85f + 0.15f, 0.25f, 0.95f );
				hObs.timestampSec = simTimeSec_;
				hObs.chemicalOrSemanticTag =
					::engine::ai::senses::toTagU16( ::engine::ai::senses::SensoryTag::WeaponImpact );
				hObs.modality = ::engine::ai::senses::SenseModality::Hearing;
				hObs.flags = ::engine::ai::senses::SensoryObservation::kFlagValid |
							 ::engine::ai::senses::SensoryObservation::kFlagThreat;
				(void)cortex_.submitObservation( hObs );

				if ( b.beliefSlot < beliefWorld_.npcCount() ) {
					(void)beliefWorld_.recordBelief(
						b.beliefSlot, primaryTargetId_, ::engine::ai::character::BeliefFactKind::HostileLocation,
						::engine::ai::character::BeliefProvenance::HeardCue, pAg.lastSoundPosM() * 100.0f,
						std::clamp( pAg.lastSoundStrength01() * 0.80f + 0.10f, 0.20f, 0.90f ), simTimeSec_ );
				}
			}
		}

		// 4. Tick SensoryCortexSystem (Bayesian cross-modal fusion + attention focus routing)
		cortex_.tick( *registry_, effDt, simTimeSec_, nullptr, simTimeNs, sourceDomain, 1u );
		cortex_.syncSystemToHtnWorldState( *registry_, *world_, htnRels_.cortex );

		// 5. Tick BeliefAndTheoryOfMindWorld (fixed-point belief decay + deduction + 2nd-order ToM)
		std::array<::engine::ai::character::TargetKnowledgeQuery, kMaxPack> tomQueries{};
		std::array<::engine::ai::character::InvestigationTask, kMaxPack> outTasks{};
		std::array<::engine::ai::character::TargetKnowledgeEstimate, kMaxPack> outTom{};
		const size_t beliefN = std::min( packCount_, beliefWorld_.npcCount() );
		for ( size_t i = 0u; i < beliefN; ++i ) {
			const auto& b = packBindings_[i];
			auto& q = tomQueries[i];
			q.observerEntityId = b.agentId;
			q.targetEntityId = primaryTargetId_;
			q.observerPosCm = memberPosM[i] * 100.0f;
			q.targetEyePosCm = ( targetPosM_ + ::engine::core::V3{ 0.0f, 0.0f, 1.55f } ) * 100.0f;
			q.targetForwardDir = targetForwardM_;
			q.isOccluded = !targetActive;
			q.observerPreviouslySpotted = targetActive;
			q.observerRetreating = b.detached || ( memberStamina[i] < 25u );
		}
		if ( beliefN > 0u ) {
			beliefWorld_.evaluateBatch(
				simTimeSec_, effDt,
				std::span<const ::engine::ai::character::TargetKnowledgeQuery>( tomQueries.data(), beliefN ),
				std::span<::engine::ai::character::InvestigationTask>( outTasks.data(), beliefN ),
				std::span<::engine::ai::character::TargetKnowledgeEstimate>( outTom.data(), beliefN ), 1u );
			(void)beliefWorld_.pruneExpiredBeliefs();
		}

		// 6. Tick PersonalityEmotionSystem (OCC appraisals + PAD mood + adrenaline/cortisol stress)
		std::array<::engine::ai::character::EmotionModulation, kMaxPack> outModulations{};
		const size_t emoN = std::min( packCount_, emotionSystem_.agentCount() );
		if ( emoN > 0u ) {
			emotionSystem_.stepBatchParallel(
				effDt, std::span<::engine::ai::character::EmotionModulation>( outModulations.data(), emoN ),
				nullptr, 1u );
		}

		// 7. Tick DrivesAndSchedulesSystem (7-drive homeostatic ODE + hysteretic threat interruption)
		std::array<float, kMaxPack> driveThreats{};
		std::array<::engine::ai::character::ScheduleDecision, kMaxPack> outDriveDecisions{};
		const size_t drvN = std::min( packCount_, drivesSystem_.npcCount() );
		for ( size_t i = 0u; i < drvN; ++i ) {
			const auto& b = packBindings_[i];
			float sensoryT = 0.0f;
			if ( b.perceptionSlot < perception_.agentCount() )
				sensoryT = perception_.agent( b.perceptionSlot ).awareness01;
			if ( const auto* fb = cortex_.primaryEntityBelief( *registry_, b.entity ) ) {
				if ( fb->isThreat() )
					sensoryT = std::max( sensoryT, fb->confidence01() );
			}
			const float stressT =
				( b.emotionSlot < emotionSystem_.agentCount() ) ? emotionSystem_.state( b.emotionSlot ).acuteStress
																: 0.0f;
			driveThreats[i] = std::clamp( std::max( sensoryT, stressT ), 0.0f, 1.0f );
		}
		if ( drvN > 0u ) {
			drivesSystem_.stepBatchParallel(
				effDt, 1.0f / 60.0f, weather_, std::span<const float>( driveThreats.data(), drvN ),
				std::span<::engine::ai::character::ScheduleDecision>( outDriveDecisions.data(), drvN ), nullptr,
				1u );
		}

		// 8. Tick SquadDirector (Hungarian role assignment + maneuver FSM + attack-token cooldowns)
		const auto& coverGraphRef = tacticalQuery_.coverGraph();
		for ( size_t i = 0u; i < packCount_; ++i ) {
			if ( !memberValid[i] )
				continue;
			auto& b = packBindings_[i];
			if ( b.occupiedCoverIdx != ::engine::ai::kInvalidCoverIdx ) {
				if ( b.occupiedCoverIdx >= coverGraphRef.segmentCount() ||
					 !coverGraphRef.segment( b.occupiedCoverIdx ).intact() ||
					 coverGraphRef.segment( b.occupiedCoverIdx ).occupiedByAgentId != b.agentId ) {
					b.occupiedCoverIdx = ::engine::ai::kInvalidCoverIdx;
				}
			}
			if ( b.squadMemberIdx >= squadDirector_.memberCount() )
				continue;
			auto& m = squadDirector_.memberAt( b.squadMemberIdx );
			m.setPosM( memberPosM[i] );
			m.setHealth01( b.detached ? 0.15f
									  : std::clamp( static_cast<float>( memberStamina[i] ) * 0.01f, 0.10f, 1.0f ) );
			m.setFatigue01( std::clamp( 1.0f - static_cast<float>( memberStamina[i] ) * 0.01f, 0.0f, 1.0f ) );
			const auto* pb =
				( b.perceptionSlot < perception_.agentCount() ) ? perception_.primaryAgentBelief( b.perceptionSlot )
																: nullptr;
			m.setHasLosToThreat( pb != nullptr && pb->isCurrentlyVisible() );
			m.setInCover( b.occupiedCoverIdx != ::engine::ai::kInvalidCoverIdx );
			m.setAlive( true );
		}
		if ( squadDirector_.getSquad( static_cast<uint16_t>( squadId ) ) != nullptr ||
			 squadDirector_.squadCount() < squadDirector_.config().maxSquads ) {
			squadDirector_.setSquadThreat( static_cast<uint16_t>( squadId ), targetPosM_, targetActive, false,
										   targetActive || anyPerceptionCombat || anyPerceptionSearch );
		}
		squadDirector_.tick( effDt, nullptr, simTimeNs, sourceDomain );
		squadDirector_.syncToHtnWorldState( *world_, htnRels_.squad );

		// 9. Evaluate TacticalQuerySystem (NEON EQS cover + flanking + ally crowding) &
		//    sync all Frontier AI outputs into AgentAIComponent + compact-64 HTN WorldState!
		(void)world_->retractMatching( htnRels_.bestCover, 3u );
		(void)world_->retractMatching( htnRels_.coverIntactCount, 2u );
		(void)world_->retractMatching( htnRels_.beliefConfidence, 4u );
		(void)world_->retractMatching( htnRels_.theoryOfMind, 4u );
		(void)world_->retractMatching( htnRels_.dominantEmotion, 3u );
		(void)world_->retractMatching( htnRels_.emotionalBias, 3u );
		(void)world_->retractMatching( htnRels_.safetyDrive, 3u );
		(void)world_->assertFact( htnRels_.coverIntactCount, 2u, squadId,
								  tacticalQuery_.coverGraph().intactCount() );

		uint32_t squadBestCoverId = 0u;
		float squadBestCoverScore = -1e9f;
		bool anyCortexHighThreat = false;

		const float crowdingRefM = std::max( 0.5f, tacticalQuery_.config().crowdingRadiusM * 2.5f );

		for ( size_t i = 0u; i < packCount_; ++i ) {
			if ( !memberValid[i] )
				continue;
			auto& b = packBindings_[i];

			std::array<::engine::core::V3, kMaxPack> otherAllies{};
			size_t otherCount = 0u;
			float minAllyDistM = crowdingRefM;
			for ( size_t j = 0u; j < packCount_; ++j ) {
				if ( j == i || !memberValid[j] )
					continue;
				otherAllies[otherCount++] = memberPosM[j];
				const ::engine::core::V3 d = memberPosM[i] - memberPosM[j];
				const float dist = std::sqrt( d.x * d.x + d.y * d.y );
				minAllyDistM = std::min( minAllyDistM, dist );
			}
			const float computedCrowding = std::clamp( 1.0f - minAllyDistM / crowdingRefM, 0.0f, 1.0f );

			const auto emoMod =
				( b.emotionSlot < emoN ) ? outModulations[b.emotionSlot] : ::engine::ai::character::EmotionModulation{};
			const auto emoState = ( b.emotionSlot < emotionSystem_.agentCount() )
									  ? emotionSystem_.state( b.emotionSlot )
									  : ::engine::ai::character::AffectiveState{};

			::engine::ai::TacticalQuerySpec tqSpec{};
			tqSpec.requesterAgentId = b.agentId;
			tqSpec.originM = memberPosM[i];
			tqSpec.threatPosM = targetPosM_;
			tqSpec.threatForwardM = targetForwardM_;
			tqSpec.generatorMask =
				::engine::ai::tactical_gen::kCoverSegments | ::engine::ai::tactical_gen::kFlankingArcs;
			tqSpec.flankArcRings = 1u;
			tqSpec.flankPointsPerSide = 4u;
			tqSpec.coverSearchRadiusM = 24.0f;
			tqSpec.preferredRangeMinM = 2.0f;
			tqSpec.preferredRangeMaxM = 9.0f;
			tqSpec.allyPositions = std::span<const ::engine::core::V3>( otherAllies.data(), otherCount );
			tqSpec.weights.coverQuality = 0.25f + 0.35f * emoMod.coverPriority;
			tqSpec.weights.flankingAngle = 0.25f + 0.15f * std::max( 0.0f, emoMod.aggressionBias );
			tqSpec.weights.crowdingRepulsion = 0.25f;

			const auto tqRes = tacticalQuery_.evaluate( tqSpec, 1u );
			uint32_t agentBestCoverId = 0u;
			float agentBestCoverScore = 0.0f;
			if ( tqRes.valid ) {
				const auto& best = tqRes.best();
				agentBestCoverId = best.coverId;
				agentBestCoverScore = std::max( 0.0f, best.totalScore );
				if ( best.coverIndex != ::engine::ai::kInvalidCoverIdx &&
					 best.coverIndex != b.occupiedCoverIdx ) {
					if ( b.occupiedCoverIdx != ::engine::ai::kInvalidCoverIdx )
						tacticalQuery_.coverGraph().release( b.occupiedCoverIdx, b.agentId );
					if ( tacticalQuery_.coverGraph().occupy( best.coverIndex, b.agentId ) )
						b.occupiedCoverIdx = best.coverIndex;
				}
				if ( best.coverId != 0u && best.totalScore > squadBestCoverScore ) {
					squadBestCoverScore = best.totalScore;
					squadBestCoverId = best.coverId;
				}
				(void)world_->assertFact( htnRels_.bestCover, 3u, b.agentId, agentBestCoverId,
										  detail::toPermille( agentBestCoverScore ) );
			}

			// Synthesize authoritative Frontier AI threatPressure, belief, emotion & drive state
			float percAwareness = 0.0f;
			::engine::ai::AlertState percAlert = ::engine::ai::AlertState::Unaware;
			const ::engine::ai::TargetBelief* primaryPercBelief = nullptr;
			if ( b.perceptionSlot < perception_.agentCount() ) {
				const auto& pAg = perception_.agent( b.perceptionSlot );
				percAwareness = pAg.awareness01;
				percAlert = pAg.alertState;
				primaryPercBelief = perception_.primaryAgentBelief( b.perceptionSlot );
			}

			float fusedConf = 0.0f;
			if ( const auto* fb = cortex_.primaryEntityBelief( *registry_, b.entity ) ) {
				fusedConf = fb->confidence01();
				if ( fb->isThreat() && fusedConf >= 0.70f )
					anyCortexHighThreat = true;
			}

			float beliefConf = 0.0f;
			if ( b.beliefSlot < beliefWorld_.npcCount() ) {
				if ( const auto* sb = beliefWorld_.findStrongestBeliefForSubject( b.beliefSlot, primaryTargetId_ ) ) {
					beliefConf = sb->confidence01.value();
				}
			}
			const uint8_t tomMask = ( i < beliefN ) ? outTom[i].tomTagMask : ::engine::ai::character::tom_tags::kNone;
			const float targetAwarenessOfMe = ( i < beliefN ) ? outTom[i].targetAwarenessOfMe01 : 0.0f;
			const auto invTask =
				( i < beliefN ) ? outTasks[i].kind : ::engine::ai::character::InvestigationTaskKind::None;

			const float safetyDrive = ( b.drivesSlot < drivesSystem_.npcCount() )
										  ? drivesSystem_.drives( b.drivesSlot ).safety
										  : 0.90f;
			const bool driveInterrupted = ( i < drvN ) ? outDriveDecisions[i].isInterrupted : false;

			const float sensoryThreat = std::max( percAwareness, fusedConf );
			const float emoThreat = std::clamp( emoState.acuteStress * 1.10f +
													std::max( 0.0f, emoMod.retreatThreshold - 0.25f ) * 0.65f +
													std::max( 0.0f, -emoMod.aggressionBias ) * 0.35f,
												0.0f, 1.0f );
			const bool posCompromised =
				( tomMask & ::engine::ai::character::tom_tags::kMyPositionCompromised ) != 0u;
			const float cognitiveThreat = std::clamp(
				beliefConf * ( posCompromised ? 0.85f : 0.45f ) + ( 1.0f - safetyDrive ) * 0.40f, 0.0f, 1.0f );
			const float directContactBoost =
				( primaryPercBelief != nullptr &&
				  ( primaryPercBelief->lastChannel == ::engine::ai::StimulusChannel::Damage ||
					primaryPercBelief->lastChannel == ::engine::ai::StimulusChannel::Touch ) &&
				  primaryPercBelief->ageSec < 1.5f )
					? ( 0.30f * primaryPercBelief->confidence01() )
					: 0.0f;
			const float fusedThreatPressure =
				b.detached ? 1.0f
						   : std::clamp( 0.20f * sensoryThreat + 0.50f * emoThreat + 0.25f * cognitiveThreat +
											 directContactBoost,
										 0.0f, 1.0f );

			const ::engine::ai::SquadRole assignedSquadRole =
				( b.squadMemberIdx < squadDirector_.memberCount() )
					? squadDirector_.memberAt( b.squadMemberIdx ).currentRole
					: ::engine::ai::SquadRole::Unassigned;

			// Sync compact-64 Character AI facts into HTN WorldState
			(void)world_->assertFact( htnRels_.beliefConfidence, 4u, b.agentId, primaryTargetId_,
									  detail::toPermille( beliefConf ), static_cast<uint32_t>( invTask ) );
			(void)world_->assertFact( htnRels_.theoryOfMind, 4u, b.agentId, primaryTargetId_,
									  static_cast<uint32_t>( tomMask ),
									  detail::toPermille( targetAwarenessOfMe ) );
			(void)world_->assertFact( htnRels_.dominantEmotion, 3u, b.agentId,
									  static_cast<uint32_t>( emoMod.dominantEmotion ),
									  detail::toPermille( emoState.acuteStress ) );
			(void)world_->assertFact( htnRels_.emotionalBias, 3u, b.agentId,
									  detail::toPermille( 0.5f * ( emoMod.aggressionBias + 1.0f ) ),
									  detail::toPermille( emoMod.retreatThreshold ) );
			(void)world_->assertFact( htnRels_.safetyDrive, 3u, b.agentId, detail::toPermille( safetyDrive ),
									  driveInterrupted ? 1u : 0u );

			(void)registry_->edit<AgentAIComponent>( b.entity, [&]( AgentAIComponent& ai ) noexcept {
				ai.perceptionAlert = percAlert;
				ai.awareness01 = percAwareness;
				ai.fusedConfidence01 = fusedConf;
				ai.beliefConfidence01 = beliefConf;
				ai.squadRole = assignedSquadRole;
				ai.hasAttackToken =
					squadDirector_.hasAttackToken( ai.agentId, ::engine::ai::AttackTokenKind::Melee );
				ai.bestCoverId = agentBestCoverId;
				ai.bestCoverScore = agentBestCoverScore;
				ai.dominantEmotion = emoMod.dominantEmotion;
				ai.aggressionBias = emoMod.aggressionBias;
				ai.fearStress01 = emoState.acuteStress;
				ai.safetyDrive01 = safetyDrive;
				ai.tomTagMask = tomMask;
				ai.investigationTask = invTask;
				ai.spacingCrowding = computedCrowding;
				ai.threatPressure = fusedThreatPressure;
			} );
		}

		// Sync Perception/SensoryCortex alertness escalation to OrraEncounter::Relation::AlertLevel
		if ( anyPerceptionCombat || anyCortexHighThreat ) {
			if ( !world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
											 uint32_t( OrraEncounter::Symbol::AlertCombat ) ) ) {
				world_->retractMatching( uint16_t( OrraEncounter::Relation::AlertLevel ), 2u, squadId, kAny );
				OrraEncounter::assertAlertLevel( *world_, squadId,
												 uint32_t( OrraEncounter::Symbol::AlertCombat ) );
			}
		} else if ( anyPerceptionSearch &&
					!world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
												uint32_t( OrraEncounter::Symbol::AlertCombat ) ) &&
					!world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
												uint32_t( OrraEncounter::Symbol::AlertSearch ) ) ) {
			world_->retractMatching( uint16_t( OrraEncounter::Relation::AlertLevel ), 2u, squadId, kAny );
			OrraEncounter::assertAlertLevel( *world_, squadId, uint32_t( OrraEncounter::Symbol::AlertSearch ) );
		}

		// Mirror Frontier SquadDirector + TacticalQuery state onto HerdCoordinatorComponent
		(void)registry_->edit<HerdCoordinatorComponent>( herdEntity_, [&]( HerdCoordinatorComponent& herd ) noexcept {
			herd.syncFromSquadDirector( squadDirector_, tacticalQuery_.coverGraph() );
			if ( squadBestCoverId != 0u ) {
				herd.lastBestCoverId = squadBestCoverId;
				herd.lastCoverScore = squadBestCoverScore;
			}
		} );
	}

	// Arbitrate melee attack-token budget through Frontier SquadDirector based on the agent's active plan.
	void arbitrateAttackTokenForPlan( AgentAIComponent& ai, events::SimTimeNs simTimeNs,
									  events::DomainId sourceDomain ) noexcept {
		bool wantsTelegraph = false;
		bool wantsExecute = false;
		bool defensiveStance = false;
		for ( uint16_t s = 0u; s < ai.activePlan.size; ++s ) {
			const auto act = ai.activePlan.steps[s].action;
			if ( act == OrraEncounter::Action::TelegraphStrike )
				wantsTelegraph = true;
			else if ( act == OrraEncounter::Action::ExecuteStrike )
				wantsExecute = true;
			else if ( act == OrraEncounter::Action::EnterParryGuard ||
					  act == OrraEncounter::Action::RetreatToCover )
				defensiveStance = true;
		}
		if ( wantsTelegraph || wantsExecute ) {
			const float fatigue = std::clamp( 1.0f - float( ai.stamina ) * 0.01f, 0.0f, 1.0f );
			const float prio =
				1.0f + 0.5f * ai.aggressionBias + 0.3f * ai.beliefConfidence01 - 0.3f * fatigue;
			const auto tokRes = squadDirector_.requestAttackToken(
				ai.agentId, ::engine::ai::AttackTokenKind::Melee, prio, false, wantsTelegraph, 0.0f, nullptr,
				simTimeNs, sourceDomain );
			if ( wantsExecute && ( tokRes == ::engine::ai::TokenRequestResult::Granted ||
								   tokRes == ::engine::ai::TokenRequestResult::AlreadyHeld ||
								   tokRes == ::engine::ai::TokenRequestResult::PreemptedAndGranted ) ) {
				(void)squadDirector_.commitAttackToken( ai.agentId, ::engine::ai::AttackTokenKind::Melee );
			}
		} else if ( defensiveStance ) {
			(void)squadDirector_.releaseAttackToken( ai.agentId, ::engine::ai::AttackTokenKind::Melee, nullptr,
													 simTimeNs, sourceDomain );
		}
		ai.hasAttackToken = squadDirector_.hasAttackToken( ai.agentId, ::engine::ai::AttackTokenKind::Melee );
	}

	void stepPlanningAndActuation( events::SimTimeNs simTimeNs, events::DomainId sourceDomain, bool wokenByEvent,
								   bool sawEvent, bool zoneOverflow, uint64_t invalidatedSubjectMask,
								   const std::array<uint32_t, kMaxPack>& packAgentIds,
								   const std::array<uint32_t, kMaxInvalidatedZones>& invalidatedZones,
								   size_t invalidatedZoneCount, bool& outHasHerd, uint32_t& outHerdSquadId ) {
		// Tier-1 Herd planning or surgical branch repair (single coalesced registry_->edit lookup)
		outHasHerd = false;
		outHerdSquadId = 0u;
		registry_->edit<HerdCoordinatorComponent>( herdEntity_, [&]( HerdCoordinatorComponent& herd ) {
			outHasHerd = true;
			outHerdSquadId = herd.squadId;
			const uint32_t repairsBefore = herd.surgicalRepairs;
			if ( herd.herdPlan.empty() || zoneOverflow ) {
				if ( herd.planHerd( *world_ ) )
					herd.applyRoleAssignments( *world_ );
			} else if ( sawEvent ) {
				const uint32_t fullBefore = herd.fullPlans;
				bool replanned = false;
				for ( size_t z = 0u; z < invalidatedZoneCount && !replanned; ++z ) {
					herd.repairOrReplan( *world_, kAny, invalidatedZones[z] );
					replanned = ( herd.fullPlans > fullBefore );
				}
				for ( uint64_t sm = invalidatedSubjectMask; sm != 0u && !replanned; sm &= sm - 1u ) {
					const size_t idx = static_cast<size_t>( std::countr_zero( sm ) );
					herd.repairOrReplan( *world_, packAgentIds[idx], kAny );
					replanned = ( herd.fullPlans > fullBefore );
				}
				if ( invalidatedZoneCount == 0u && invalidatedSubjectMask == 0u ) {
					herd.repairOrReplan( *world_, kAny, kAny );
				}
			}
			if ( herd.surgicalRepairs > repairsBefore )
				metrics_.herdRepairs += ( herd.surgicalRepairs - repairsBefore );
		} );

		// Tier-2 Individual planning / surgical repair + SquadDirector token arbitration + Entity::dispatch
		services_.simTimeNs = simTimeNs;
		services_.sourceDomain = sourceDomain;
		services_.eventBus = nullptr; // Avoid self-triggering impact loop inside AI tick

		for ( size_t i = 0u; i < packCount_; ++i ) {
			const Entity e = packEntities_[i];
			const bool subjectInvalidated = ( ( invalidatedSubjectMask & ( uint64_t( 1u ) << i ) ) != 0u );
			registry_->edit<AgentAIComponent>( e, [&]( AgentAIComponent& ai ) {
				const uint32_t beforeRepairs = ai.surgicalRepairs;
				if ( ai.activePlan.empty() || zoneOverflow ) {
					ai.planAgent( *world_ );
				} else if ( sawEvent && ( subjectInvalidated || invalidatedZoneCount > 0u ) ) {
					if ( subjectInvalidated ) {
						// kAny zone covers both subject-level and any zone-level invalidations on this agent.
						ai.repairOrReplan( *world_, kAny );
					} else {
						const uint32_t fullBefore = ai.fullPlans;
						for ( size_t z = 0u; z < invalidatedZoneCount; ++z ) {
							ai.repairOrReplan( *world_, invalidatedZones[z] );
							if ( ai.fullPlans > fullBefore )
								break;
						}
					}
				} else if ( !wokenByEvent ) {
					ai.planAgent( *world_ );
				}
				if ( ai.surgicalRepairs > beforeRepairs )
					metrics_.agentRepairs += ( ai.surgicalRepairs - beforeRepairs );

				arbitrateAttackTokenForPlan( ai, simTimeNs, sourceDomain );

				const auto rep = executePlanOnEntity( *registry_, e, ai, ai.activePlan, services_ );
				metrics_.actionsDispatched += rep.movesDispatched + rep.telegraphsDispatched +
											  rep.impulsesDispatched + rep.audioDispatched;
			} );
		}

		// Re-sync SquadDirector token allocations into HTN WorldState & HerdCoordinatorComponent
		squadDirector_.syncToHtnWorldState( *world_, htnRels_.squad );
		(void)registry_->edit<HerdCoordinatorComponent>( herdEntity_, [&]( HerdCoordinatorComponent& herd ) noexcept {
			herd.syncFromSquadDirector( squadDirector_, tacticalQuery_.coverGraph() );
		} );
	}

public:
	AiEncounterController( Registry& reg, WorldState& world, Entity herdEntity )
		: registry_( &reg ),
		  world_( &world ),
		  herdEntity_( herdEntity ),
		  perception_( makePerceptionCfg() ),
		  cortex_( makeCortexCfg() ),
		  squadDirector_( makeSquadDirectorCfg() ),
		  tacticalQuery_( makeTacticalQueryCfg() ),
		  beliefWorld_( makeBeliefCfg() ),
		  emotionSystem_( makeEmotionCfg() ),
		  drivesSystem_( makeDrivesCfg() ) {
		initFrontierSubsystems();
	}

	AiEncounterController( Registry& reg, WorldState& world, Entity herdEntity,
						   const ::game::orra::ai::EncounterBridgeConfig& bridgeCfg )
		: AiEncounterController( reg, world, herdEntity ) {
		applyBridgeConfig( bridgeCfg );
	}

	void applyBridgeConfig( const ::game::orra::ai::EncounterBridgeConfig& cfg ) noexcept {
		services_.blockScale = cfg.blockScale;
		services_.resistAt = cfg.resistAt;
		services_.formFloor = cfg.formFloor;
		services_.legFloor = cfg.legFloor;
		services_.coreFloor = cfg.coreFloor;
		services_.armFloor = cfg.armFloor;
		services_.lateralCm = cfg.defaultLateralCm;
		services_.rangeCm = cfg.defaultRangeCm;
		impactStaminaCost_ = cfg.impactStaminaCost;
		minStaminaAfterImpact_ = cfg.minStaminaAfterImpact;
		detachedStamina_ = cfg.detachedStamina;
	}

	bool addPackMember( Entity e ) {
		if ( packCount_ >= kMaxPack )
			return false;
		const size_t idx = packCount_;
		packEntities_[idx] = e;

		AgentAIComponent fallbackAi{};
		fallbackAi.agentId = static_cast<uint32_t>( idx + 1u );
		fallbackAi.squadId = resolveHerdSquadId();
		const AgentAIComponent* aiPtr = registry_->get<AgentAIComponent>( e );
		const AgentAIComponent& ai = ( aiPtr != nullptr ) ? *aiPtr : fallbackAi;

		const ::engine::core::V3 posM = computeMemberPositionM( idx, ai );
		const ::engine::core::V3 fwdM = computeMemberForwardM( posM, ai );
		const ::engine::core::V3 eyeM = posM + ::engine::core::V3{ 0.0f, 0.0f, 1.55f };

		// Ensure composable Frontier SensoryCortex + Sight/Hearing/Touch components are attached once at setup.
		if ( !registry_->has<::engine::ai::senses::SensoryPoseComponent>( e ) ) {
			(void)registry_->attach( e, ::engine::ai::senses::SensoryPoseComponent::make( eyeM, fwdM, {}, 1u ) );
		}
		if ( !registry_->has<::engine::ai::senses::SightSenseComponent>( e ) ) {
			::engine::ai::senses::SightSenseComponent sight{};
			sight.profileIdx = 0u;
			(void)registry_->attach( e, sight );
		}
		if ( !registry_->has<::engine::ai::senses::HearingSenseComponent>( e ) ) {
			::engine::ai::senses::HearingSenseComponent hearing{};
			hearing.profileIdx = 0u;
			(void)registry_->attach( e, hearing );
		}
		if ( !registry_->has<::engine::ai::senses::TouchSenseComponent>( e ) ) {
			::engine::ai::senses::TouchSenseComponent touch{};
			touch.profileIdx = 0u;
			(void)registry_->attach( e, touch );
		}
		if ( !registry_->has<::engine::ai::senses::SensoryCortexComponent>( e ) ) {
			::engine::ai::senses::SensoryCortexComponent cx{};
			cx.profileIdx = guardCortexProfileIdx_;
			(void)registry_->attach( e, cx );
		}

		PackSlotBinding binding{};
		binding.entity = e;
		binding.agentId = ai.agentId;

		// 1. Register in PerceptionSystem
		binding.perceptionSlot = perception_.addAgentWithProfile(
			ai.agentId, eyeM, fwdM, guardPerceptionProfileIdx_, 1u, static_cast<uint16_t>( ai.squadId ) );
		perception_.bindEntityToAgentSlot( e, binding.perceptionSlot );

		// 2. Register in SquadDirector with role affinities matching pack composition
		::engine::ai::SquadMemberDesc sd{};
		sd.agentId = ai.agentId;
		sd.squadId = static_cast<uint16_t>( ai.squadId );
		sd.posM = posM;
		sd.health01 = std::clamp( float( ai.stamina ) * 0.01f, 0.1f, 1.0f );
		sd.fatigue01 = std::clamp( 1.0f - float( ai.stamina ) * 0.01f, 0.0f, 1.0f );
		sd.maxSpeedMps = 4.6f;
		sd.roleAffinities = { 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
		if ( idx == 0u ) {
			sd.roleAffinities[static_cast<size_t>( ::engine::ai::SquadRole::Anchor )] = 1.6f;
			sd.roleAffinities[static_cast<size_t>( ::engine::ai::SquadRole::Pursue )] = 1.4f;
		} else if ( idx == 1u ) {
			sd.roleAffinities[static_cast<size_t>( ::engine::ai::SquadRole::Flanker )] = 1.6f;
		} else if ( idx == 2u ) {
			sd.roleAffinities[static_cast<size_t>( ::engine::ai::SquadRole::Suppressor )] = 1.5f;
		} else {
			sd.roleAffinities[static_cast<size_t>( ::engine::ai::SquadRole::Lookout )] = 1.5f;
		}
		sd.alive = true;
		sd.hasLosToThreat = isWorldHostileOrAlerted( ai.squadId );
		binding.squadMemberIdx = squadDirector_.addMember( sd );

		// 3. Register in BeliefAndTheoryOfMindWorld (chained buddy roll-call across pack)
		::engine::ai::character::BeliefAgentDesc bd{};
		bd.entityId = ai.agentId;
		bd.buddyEntityId = ( idx > 0u ) ? packBindings_[idx - 1u].agentId : 0u;
		bd.posCm = posM * 100.0f;
		bd.forwardYawRad = std::atan2( fwdM.y, fwdM.x );
		bd.paranoiaBias = 0.30f;
		bd.skepticismBias = 0.20f;
		bd.lastBuddyCheckInSec = simTimeSec_;
		binding.beliefSlot = beliefWorld_.registerNpc( bd );

		// 4. Register in PersonalityEmotionSystem (seeded deterministic squad uniqueness)
		const uint64_t seed =
			( uint64_t( ai.squadId ) << 32u ) ^ ( uint64_t( ai.agentId ) * 0x9e3779b97f4a7c15ull );
		binding.emotionSlot = emotionSystem_.addSeededAgent( ai.agentId, ai.personalityArchetype, seed );

		// 5. Register in DrivesAndSchedulesSystem
		::engine::ai::character::HomeostaticDrives initDrives{};
		initDrives.rest = std::clamp( float( ai.stamina ) * 0.01f, 0.1f, 1.0f );
		initDrives.safety = 0.90f;
		binding.drivesSlot =
			drivesSystem_.addNpc( ai.agentId, defaultScheduleId_, 10.0f, initDrives, 0u, ai.agentId );

		packBindings_[idx] = binding;
		++packCount_;
		return true;
	}

	void setTargetWorldState( ::engine::core::V3 posM, ::engine::core::V3 velMps = {},
							  ::engine::core::V3 forwardM = { -1.0f, 0.0f, 0.0f }, bool crouched = false,
							  bool active = true ) noexcept {
		targetPosM_ = posM;
		targetVelMps_ = velMps;
		targetForwardM_ = detail::safeNormalize3( forwardM, ::engine::core::V3{ -1.0f, 0.0f, 0.0f } );
		targetCrouched_ = crouched;
		hasExplicitTargetState_ = true;
		explicitTargetActive_ = active;
	}

	void setPerceptionEnvironment( const ::engine::ai::PerceptionEnvironment& env ) noexcept {
		perceptionEnv_ = env;
	}

	void setWeatherContext( const ::engine::ai::character::WeatherContext& weather ) noexcept {
		weather_ = weather;
	}

	void setSleepWhenCalm( bool enable ) noexcept { sleepWhenCalm_ = enable; }
	const EncounterTickMetrics& metrics() const noexcept { return metrics_; }

	[[nodiscard]] const ::engine::ai::PerceptionSystem& perception() const noexcept { return perception_; }
	[[nodiscard]] const ::engine::ai::senses::SensoryCortexSystem& sensoryCortex() const noexcept {
		return cortex_;
	}
	[[nodiscard]] const ::engine::ai::SquadDirector& squadDirector() const noexcept { return squadDirector_; }
	[[nodiscard]] const ::engine::ai::TacticalQuerySystem& tacticalQuery() const noexcept {
		return tacticalQuery_;
	}
	[[nodiscard]] const ::engine::ai::character::BeliefAndTheoryOfMindWorld& beliefWorld() const noexcept {
		return beliefWorld_;
	}
	[[nodiscard]] const ::engine::ai::character::PersonalityEmotionSystem& emotionSystem() const noexcept {
		return emotionSystem_;
	}
	[[nodiscard]] const ::engine::ai::character::DrivesAndSchedulesSystem& drivesSystem() const noexcept {
		return drivesSystem_;
	}

	// Direct zero-allocation encounter step (usable outside SystemScheduler as well as inside onTick).
	void stepEncounter( float dtSec, events::SimTimeNs simTimeNs = 0u,
						events::DomainId sourceDomain = tick::domainId( tick::Domain::AiHtnPlanning ) ) {
		++metrics_.periodicTicks;
		stepFrontierAiSubsystems( dtSec, simTimeNs, sourceDomain, false );
		const std::array<uint32_t, kMaxPack> noAgents{};
		const std::array<uint32_t, kMaxInvalidatedZones> noZones{};
		bool hasHerd = false;
		uint32_t herdSquadId = 0u;
		stepPlanningAndActuation( simTimeNs, sourceDomain, false, false, false, 0u, noAgents, noZones, 0u, hasHerd,
								  herdSquadId );
	}

	// Bind 20 Hz AiHtnPlanning domain + immediate event wakeups on SystemScheduler
	// via pure typed fx::Effect over TickEnv (TickClockView + EventRuntime).
	void attachToScheduler( tick::SystemScheduler& scheduler, events::EventBus& bus ) {
		bus.registerEvent<events::HtnAlertEvent>();
		bus.registerEvent<events::CombatImpactEvent>();
		bus.registerEvent<events::MemberDetachedEvent>();
		alertCursor_ = bus.subscribe<events::HtnAlertEvent>();
		impactCursor_ = bus.subscribe<events::CombatImpactEvent>();
		detachCursor_ = bus.subscribe<events::MemberDetachedEvent>();

		syncCoverGraphFromWorld();

		auto cfg = tick::SystemScheduler::preset( tick::Domain::AiHtnPlanning );
		cfg.parallelSafe = false; // Mutates shared Registry/WorldState inside AI domain wave
		scheduler.registerContractDomain<AiEncounterContract>(
			tick::Domain::AiHtnPlanning, cfg,
			fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
				[this]( const tick::TickEnv& env ) { return onTick( env ); } ) );
		scheduler.wakeOnEvent<events::HtnAlertEvent>( tick::Domain::AiHtnPlanning );
		scheduler.wakeOnEvent<events::CombatImpactEvent>( tick::Domain::AiHtnPlanning );
		scheduler.wakeOnEvent<events::MemberDetachedEvent>( tick::Domain::AiHtnPlanning );
	}

	fx::Result<tick::TickOutcome, tick::TickError> onTick( const tick::TickEnv& env ) {
		const auto& clock = env.get<tick::TickClockView>();
		const auto& eventRt = env.get<events::EventRuntime>();
		if ( clock.wokenByEvent ) {
			++metrics_.eventWakeups;
			metrics_.lastEventWakeNs = clock.simTimeNs;
		} else {
			++metrics_.periodicTicks;
		}

		bool sawEvent = false;
		uint64_t invalidatedSubjectMask = 0u;
		std::array<uint32_t, kMaxPack> packAgentIds{};
		std::array<uint32_t, kMaxInvalidatedZones> invalidatedZones{};
		size_t invalidatedZoneCount = 0u;
		bool zoneOverflow = false;
		auto recordZone = [&]( uint32_t zoneId ) noexcept {
			for ( size_t z = 0u; z < invalidatedZoneCount; ++z ) {
				if ( invalidatedZones[z] == zoneId )
					return;
			}
			if ( invalidatedZoneCount < kMaxInvalidatedZones )
				invalidatedZones[invalidatedZoneCount++] = zoneId;
			else
				zoneOverflow = true;
		};

		// 1. Drain HtnAlertEvent via pure typed fx::Effect -> invalidate CoverGraph & ZoneClear,
		//    and feed Frontier Perception, SensoryCortex, BeliefAndTheoryOfMind, and Emotion!
		auto alertSlice = events::drainEffect( alertCursor_ ).run( eventRt );
		if ( !alertSlice ) {
			return fx::Result<tick::TickOutcome, tick::TickError>::failure(
				tick::TickError::fromEvent( alertSlice.error(), clock.domain ) );
		}
		alertSlice.value().forEach( [&]( const events::EventEnvelope<events::HtnAlertEvent>& e ) {
			sawEvent = true;
			++metrics_.alertsProcessed;
			const uint32_t zoneId = e.payload.alertKind;
			const uint32_t squadId = e.payload.groupId ? uint32_t( e.payload.groupId ) : resolveHerdSquadId();
			if ( zoneId != 0u ) {
				OrraEncounter::retractZoneClear( *world_, zoneId );
				(void)tacticalQuery_.coverGraph().invalidateCoverByStructure( zoneId );
				recordZone( zoneId );
			}

			const bool hasAlertPos = ( e.payload.alertPosCm[0] != 0.0f || e.payload.alertPosCm[1] != 0.0f ||
									   e.payload.alertPosCm[2] != 0.0f );
			const ::engine::core::V3 alertPosM =
				hasAlertPos ? ::engine::core::V3{ e.payload.alertPosCm[0] * 0.01f, e.payload.alertPosCm[1] * 0.01f,
												  e.payload.alertPosCm[2] * 0.01f }
							: targetPosM_;
			const float threatLvl = std::clamp( e.payload.threatLevel, 0.1f, 1.0f );

			::engine::ai::AcousticStimulus whistle{};
			whistle.sourceId = primaryTargetId_;
			whistle.posM = alertPosM;
			whistle.loudnessDb = 65.0f + 25.0f * threatLvl;
			whistle.maxRangeM = 45.0f;
			whistle.category = ::engine::ai::SoundCategory::Whistle;
			whistle.sourceTeamId = 0u;
			whistle.delivery = ::engine::ai::AcousticDelivery::Impulse;
			(void)perception_.submitAcousticStimulus( whistle );

			if ( packCount_ > 0u ) {
				const ::engine::core::V3 senderEyeM = currentMemberEyePosM( 0u );
				::engine::ai::AlertSharedEvent shared{};
				shared.senderId = packBindings_[0u].agentId;
				shared.targetId = primaryTargetId_;
				shared.squadId = static_cast<uint16_t>( squadId );
				shared.teamId = 1u;
				shared.senderPosM[0] = senderEyeM.x;
				shared.senderPosM[1] = senderEyeM.y;
				shared.senderPosM[2] = senderEyeM.z;
				shared.reportedPosM[0] = alertPosM.x;
				shared.reportedPosM[1] = alertPosM.y;
				shared.reportedPosM[2] = alertPosM.z;
				shared.confidence01 = std::clamp( 0.55f + 0.35f * threatLvl, 0.0f, 1.0f );
				shared.senderState = ::engine::ai::AlertState::Alert;
				(void)perception_.submitSharedAlert( shared );

				if ( packBindings_[0u].beliefSlot < beliefWorld_.npcCount() ) {
					(void)beliefWorld_.recordBelief(
						packBindings_[0u].beliefSlot, primaryTargetId_,
						::engine::ai::character::BeliefFactKind::AmbushSuspected,
						::engine::ai::character::BeliefProvenance::HeardCue, alertPosM * 100.0f,
						std::clamp( 0.55f + 0.30f * threatLvl, 0.0f, 0.95f ), simTimeSec_ );
				}
			}

			for ( size_t i = 0u; i < packCount_; ++i ) {
				const auto& b = packBindings_[i];
				::engine::ai::senses::SensoryObservation hObs{};
				hObs.observerEntity = b.entity;
				hObs.sourceEntity = primaryTargetEntity_;
				hObs.setEstimatedPos( alertPosM );
				hObs.setBearing(
					detail::safeNormalize3( alertPosM - currentMemberEyePosM( i ), currentMemberForwardM( i ) ) );
				hObs.uncertaintyRadiusM = 3.0f;
				hObs.intensity = threatLvl;
				hObs.confidence = std::clamp( 0.50f + 0.35f * threatLvl, 0.0f, 0.95f );
				hObs.timestampSec = simTimeSec_;
				hObs.chemicalOrSemanticTag =
					::engine::ai::senses::toTagU16( ::engine::ai::senses::SensoryTag::Voice );
				hObs.modality = ::engine::ai::senses::SenseModality::Hearing;
				hObs.flags = ::engine::ai::senses::SensoryObservation::kFlagValid |
							 ::engine::ai::senses::SensoryObservation::kFlagThreat;
				(void)cortex_.submitObservation( hObs );

				if ( i > 0u && packBindings_[0u].beliefSlot < beliefWorld_.npcCount() &&
					 b.beliefSlot < beliefWorld_.npcCount() ) {
					(void)beliefWorld_.relayBeliefToAlly(
						packBindings_[0u].beliefSlot, b.beliefSlot, primaryTargetId_,
						::engine::ai::character::BeliefFactKind::AmbushSuspected, simTimeSec_, false,
						zoneId );
				}
				if ( b.emotionSlot < emotionSystem_.agentCount() ) {
					::engine::ai::character::AppraisalEvent app{};
					app.kind = ::engine::ai::character::AppraisalEventKind::AmbushSurprised;
					app.sourceTag = static_cast<uint16_t>( zoneId );
					app.intensity01 = std::clamp( threatLvl * 0.40f, 0.15f, 0.45f );
					app.proximityWeight01 = 1.0f;
					(void)emotionSystem_.queueAppraisal( b.emotionSlot, app );
				}
			}

			if ( threatLvl >= 0.50f &&
				 !world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), squadId,
											 uint32_t( OrraEncounter::Symbol::AlertCombat ) ) ) {
				world_->retractMatching( uint16_t( OrraEncounter::Relation::AlertLevel ), 2u, squadId, kAny );
				OrraEncounter::assertAlertLevel( *world_, squadId,
												 uint32_t( OrraEncounter::Symbol::AlertCombat ) );
			}
		} );

		// 2. Drain CombatImpactEvent via pure typed fx::Effect -> feed Damage/Touch/Sound/OCC appraisals
		//    into Frontier AI subsystems & apply physical stamina cost!
		auto impactSlice = events::drainEffect( impactCursor_ ).run( eventRt );
		if ( !impactSlice ) {
			return fx::Result<tick::TickOutcome, tick::TickError>::failure(
				tick::TickError::fromEvent( impactSlice.error(), clock.domain ) );
		}
		impactSlice.value().forEach( [&]( const events::EventEnvelope<events::CombatImpactEvent>& e ) {
			sawEvent = true;
			++metrics_.impactsProcessed;
			const bool hasPos = ( e.payload.worldPosCm[0] != 0.0f || e.payload.worldPosCm[1] != 0.0f ||
								  e.payload.worldPosCm[2] != 0.0f );
			const ::engine::core::V3 impactPosM =
				hasPos ? ::engine::core::V3{ e.payload.worldPosCm[0] * 0.01f, e.payload.worldPosCm[1] * 0.01f,
											 e.payload.worldPosCm[2] * 0.01f }
					   : targetPosM_;
			const float mag01 = std::clamp( e.payload.impulseNs / 40.0f, 0.35f, 1.50f );

			::engine::ai::AcousticStimulus clash{};
			clash.sourceId = primaryTargetId_;
			clash.posM = impactPosM;
			clash.loudnessDb = 88.0f;
			clash.maxRangeM = 35.0f;
			clash.category = ::engine::ai::SoundCategory::WeaponImpact;
			clash.sourceTeamId = 0u;
			clash.delivery = ::engine::ai::AcousticDelivery::Impulse;
			(void)perception_.submitAcousticStimulus( clash );

			for ( size_t i = 0u; i < packCount_; ++i ) {
				const auto& b = packBindings_[i];
				if ( packEntities_[i] == e.target || !e.target ) {
					::engine::ai::DamageStimulus dmg{};
					dmg.victimAgentId = b.agentId;
					dmg.attackerId = primaryTargetId_;
					dmg.sourcePosM = impactPosM;
					dmg.magnitude01 = mag01;
					(void)perception_.submitDamageStimulus( dmg );

					::engine::ai::senses::SensoryObservation tObs{};
					tObs.observerEntity = b.entity;
					tObs.sourceEntity = primaryTargetEntity_;
					tObs.setEstimatedPos( impactPosM );
					tObs.setBearing( detail::safeNormalize3( impactPosM - currentMemberEyePosM( i ),
															 currentMemberForwardM( i ) ) );
					tObs.uncertaintyRadiusM = 0.25f;
					tObs.intensity = std::clamp( mag01, 0.45f, 1.0f );
					tObs.confidence = 0.95f;
					tObs.timestampSec = simTimeSec_;
					tObs.chemicalOrSemanticTag =
						::engine::ai::senses::toTagU16( ::engine::ai::senses::SensoryTag::PainImpulse );
					tObs.modality = ::engine::ai::senses::SenseModality::TouchCutaneous;
					tObs.flags = ::engine::ai::senses::SensoryObservation::kFlagValid |
								 ::engine::ai::senses::SensoryObservation::kFlagThreat;
					(void)cortex_.submitObservation( tObs );

					if ( b.beliefSlot < beliefWorld_.npcCount() ) {
						(void)beliefWorld_.recordBelief(
							b.beliefSlot, primaryTargetId_,
							::engine::ai::character::BeliefFactKind::HostileLocation,
							::engine::ai::character::BeliefProvenance::SawDirectly, impactPosM * 100.0f, 0.96f,
							simTimeSec_ );
					}
					if ( b.emotionSlot < emotionSystem_.agentCount() ) {
						::engine::ai::character::AppraisalEvent stagger{};
						stagger.kind = ::engine::ai::character::AppraisalEventKind::WasParried;
						stagger.intensity01 = 1.0f;
						stagger.proximityWeight01 = 1.0f;
						(void)emotionSystem_.queueAppraisal( b.emotionSlot, stagger );

						::engine::ai::character::AppraisalEvent shock{};
						shock.kind = ::engine::ai::character::AppraisalEventKind::AmbushSurprised;
						shock.intensity01 = std::clamp( mag01, 0.65f, 1.0f );
						shock.proximityWeight01 = 1.0f;
						(void)emotionSystem_.queueAppraisal( b.emotionSlot, shock );
					}

					registry_->edit<AgentAIComponent>( packEntities_[i], [&]( AgentAIComponent& ai ) {
						ai.stamina = ( ai.stamina > impactStaminaCost_ )
										 ? std::max( minStaminaAfterImpact_, ai.stamina - impactStaminaCost_ )
										 : minStaminaAfterImpact_;
						invalidatedSubjectMask |= ( uint64_t( 1u ) << i );
						packAgentIds[i] = ai.agentId;
					} );
				} else if ( b.emotionSlot < emotionSystem_.agentCount() ) {
					::engine::ai::character::AppraisalEvent allyHit{};
					allyHit.kind = ::engine::ai::character::AppraisalEventKind::AllyInjured;
					allyHit.intensity01 = 0.55f;
					allyHit.proximityWeight01 = 0.80f;
					(void)emotionSystem_.queueAppraisal( b.emotionSlot, allyHit );
				}
			}
		} );

		// 3. Drain MemberDetachedEvent via pure typed fx::Effect -> feed trauma/clues/appraisals into
		//    Frontier AI subsystems, mark detached agent exhausted & repair!
		auto detachSlice = events::drainEffect( detachCursor_ ).run( eventRt );
		if ( !detachSlice ) {
			return fx::Result<tick::TickOutcome, tick::TickError>::failure(
				tick::TickError::fromEvent( detachSlice.error(), clock.domain ) );
		}
		detachSlice.value().forEach( [&]( const events::EventEnvelope<events::MemberDetachedEvent>& e ) {
			sawEvent = true;
			++metrics_.detachmentsProcessed;
			const bool hasPos = ( e.payload.worldPosCm[0] != 0.0f || e.payload.worldPosCm[1] != 0.0f ||
								  e.payload.worldPosCm[2] != 0.0f );
			const ::engine::core::V3 detPosM =
				hasPos ? ::engine::core::V3{ e.payload.worldPosCm[0] * 0.01f, e.payload.worldPosCm[1] * 0.01f,
											 e.payload.worldPosCm[2] * 0.01f }
					   : targetPosM_;

			::engine::ai::AcousticStimulus snap{};
			snap.sourceId = primaryTargetId_;
			snap.posM = detPosM;
			snap.loudnessDb = 95.0f;
			snap.maxRangeM = 40.0f;
			snap.category = ::engine::ai::SoundCategory::WeaponImpact;
			snap.sourceTeamId = 0u;
			snap.delivery = ::engine::ai::AcousticDelivery::Impulse;
			(void)perception_.submitAcousticStimulus( snap );

			for ( size_t i = 0u; i < packCount_; ++i ) {
				auto& b = packBindings_[i];
				if ( packEntities_[i] == e.payload.parentEntity || packEntities_[i] == e.target ) {
					b.detached = true;

					::engine::ai::DamageStimulus dmg{};
					dmg.victimAgentId = b.agentId;
					dmg.attackerId = primaryTargetId_;
					dmg.sourcePosM = detPosM;
					dmg.magnitude01 = 1.50f;
					(void)perception_.submitDamageStimulus( dmg );

					::engine::ai::TouchStimulus tch{};
					tch.observerAgentId = b.agentId;
					tch.sourceId = primaryTargetId_;
					tch.contactPosM = detPosM;
					tch.strength01 = 1.0f;
					tch.delivery = ::engine::ai::TouchDelivery::Impulse;
					(void)perception_.submitTouchStimulus( tch );

					::engine::ai::senses::SensoryObservation tObs{};
					tObs.observerEntity = b.entity;
					tObs.sourceEntity = primaryTargetEntity_;
					tObs.setEstimatedPos( detPosM );
					tObs.setBearing(
						detail::safeNormalize3( detPosM - currentMemberEyePosM( i ), currentMemberForwardM( i ) ) );
					tObs.uncertaintyRadiusM = 0.20f;
					tObs.intensity = 1.0f;
					tObs.confidence = 0.98f;
					tObs.timestampSec = simTimeSec_;
					tObs.chemicalOrSemanticTag =
						::engine::ai::senses::toTagU16( ::engine::ai::senses::SensoryTag::PainImpulse );
					tObs.modality = ::engine::ai::senses::SenseModality::TouchCutaneous;
					tObs.flags = ::engine::ai::senses::SensoryObservation::kFlagValid |
								 ::engine::ai::senses::SensoryObservation::kFlagThreat;
					(void)cortex_.submitObservation( tObs );

					if ( b.beliefSlot < beliefWorld_.npcCount() ) {
						(void)beliefWorld_.recordBelief(
							b.beliefSlot, primaryTargetId_,
							::engine::ai::character::BeliefFactKind::BloodOrTracks,
							::engine::ai::character::BeliefProvenance::SawDirectly, detPosM * 100.0f, 0.98f,
							simTimeSec_ );
					}
					if ( b.emotionSlot < emotionSystem_.agentCount() ) {
						::engine::ai::character::AppraisalEvent overwhelmed{};
						overwhelmed.kind = ::engine::ai::character::AppraisalEventKind::Outnumbered;
						overwhelmed.intensity01 = 1.0f;
						overwhelmed.proximityWeight01 = 1.0f;
						(void)emotionSystem_.queueAppraisal( b.emotionSlot, overwhelmed );

						::engine::ai::character::AppraisalEvent shock{};
						shock.kind = ::engine::ai::character::AppraisalEventKind::AmbushSurprised;
						shock.intensity01 = 1.0f;
						shock.proximityWeight01 = 1.0f;
						(void)emotionSystem_.queueAppraisal( b.emotionSlot, shock );
					}

					registry_->edit<AgentAIComponent>( packEntities_[i], [&]( AgentAIComponent& ai ) {
						ai.stamina = detachedStamina_;
						invalidatedSubjectMask |= ( uint64_t( 1u ) << i );
						packAgentIds[i] = ai.agentId;
					} );
				} else {
					if ( b.beliefSlot < beliefWorld_.npcCount() ) {
						(void)beliefWorld_.recordBelief(
							b.beliefSlot, primaryTargetId_,
							::engine::ai::character::BeliefFactKind::BloodOrTracks,
							::engine::ai::character::BeliefProvenance::HeardCue, detPosM * 100.0f, 0.75f,
							simTimeSec_ );
					}
					if ( b.emotionSlot < emotionSystem_.agentCount() ) {
						::engine::ai::character::AppraisalEvent allyDown{};
						allyDown.kind = ::engine::ai::character::AppraisalEventKind::AllyKilled;
						allyDown.intensity01 = 0.75f;
						allyDown.proximityWeight01 = 0.85f;
						(void)emotionSystem_.queueAppraisal( b.emotionSlot, allyDown );
					}
				}
			}
		} );

		// 4. Advance all Frontier AI Engine subsystems (0 allocs, deterministic)
		stepFrontierAiSubsystems( static_cast<float>( clock.dtSeconds ), clock.simTimeNs, clock.domain,
								  sawEvent );

		// 5. Tier-1 Herd + Tier-2 Individual HTN Planning / Surgical Repair + Attack Tokens + Actuation
		bool hasHerd = false;
		uint32_t herdSquadId = 0u;
		stepPlanningAndActuation( clock.simTimeNs, clock.domain, clock.wokenByEvent, sawEvent, zoneOverflow,
								  invalidatedSubjectMask, packAgentIds, invalidatedZones, invalidatedZoneCount,
								  hasHerd, herdSquadId );

		if ( sleepWhenCalm_ && !sawEvent && hasHerd &&
			 world_->containsExact<2u>( uint16_t( OrraEncounter::Relation::AlertLevel ), herdSquadId,
										uint32_t( OrraEncounter::Symbol::AlertCalm ) ) ) {
			return fx::Result<tick::TickOutcome, tick::TickError>::success(
				tick::TickOutcome::sleepUntilEvent() );
		}
		return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
	}
};

} // namespace orra::ai
