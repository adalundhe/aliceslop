#pragma once
// ============================================================================
// OrraMetal Frontier AI: Zero-Latency Emergent Systemic Dialogue Synthesizer &
// Long-Horizon Contextual Bandit / Thompson-Sampling Campaign Director
//
// Strictly opt-in, composable, zero-arbitrary-cap, compact memory layout:
//   - EmergentDialogueSystem: 64 B CompiledRule core (226,048 B / 441.5 B/rule all-in
//     at default 512-rule pool = 4.64x leaner vs 2,048 B/rule UE reference).
//   - CampaignAdaptationDirector: 32 B BanditArmPosterior core (~1.80 KiB RAM / 1,540 B
//     wire at default 4x6 director = 13.4x RAM / 16.0x wire vs 1,024 B/arm UE reference).
//   1. EmergentDialogueSystem:
//        - Fact-driven Valve / Left4Dead / Horizon-style Concept & Rule Matcher
//          over live world/faction/trust/weather/combat/exertion facts
//          (FactKey + 8B tagged FactValue with float/int/enum/bool predicates).
//        - Specificity-scored rule selection with O(1) concept bucket dispatch.
//        - Per-speaker & global cooldowns + speech locks (zero steady-state allocs).
//        - Priority preemption & interruption stack (combat alert cleanly
//          interrupts ambient gossip and preserves checkpoint for resume/react).
//        - Multi-speaker turn-taking exchanges (< 5 us/query, 0 hot-path allocs).
//   2. CampaignAdaptationDirector:
//        - Contextual Multi-Armed Bandit using conjugate Beta-Bernoulli +
//          Gaussian Thompson Sampling with discounted sliding-window recency
//          decay (rapidly adapts when the player switches build/playstyle!).
//        - Built-in Anti-Frustration & Fun Guardrails: exact sliding-window
//          counter-dominance ceiling (`max_counter_dominance`), exploration
//          floor (`min_exploration_epsilon`), and consecutive-loss mercy relief.
//        - Deterministic little-endian binary serialization with CRC32 footer
//          for crash-safe `AtomicSaveJournal` persistence!
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

namespace engine::ai::frontier {

// ============================================================================
// Strictly Opt-In Decima Entity Traits (0 B / 0 cycles when omitted!)
// ============================================================================
struct EmergentDialogueSpeakerTag {};
struct CampaignDirectorListenerTag {};

struct EmergentDialogueSpeakerComponent {
	using Traits = engine::ecs::TraitsList<EmergentDialogueSpeakerTag>;

	uint32_t speakerId = 0u;
	uint32_t activeConversationSlot = UINT32_MAX;
	uint8_t factionId = 0u;
	uint8_t roleMask = 0xFFu;
	uint16_t flags = 0u;
};
static_assert( sizeof( EmergentDialogueSpeakerComponent ) == 12u );

struct CampaignDirectorListenerComponent {
	using Traits = engine::ecs::TraitsList<CampaignDirectorListenerTag>;

	uint32_t activeContextId = 0u;
	uint32_t assignedTacticId = 0u;
};
static_assert( sizeof( CampaignDirectorListenerComponent ) == 8u );

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/AI/Frontier/emergent_dialogue_and_campaign_adaptation_config.json
// ============================================================================
struct EmergentDialogueConfig {
	uint32_t defaultMaxRules = 512u;
	uint32_t defaultMaxCriteria = 2048u;
	uint32_t defaultMaxConcepts = 128u;
	uint32_t defaultMaxWorldFacts = 256u;
	uint32_t defaultMaxSpeakers = 256u;
	uint32_t defaultMaxFactsPerSpeaker = 16u;
	uint32_t defaultMaxActiveConversations = 32u;
	uint32_t defaultMaxParticipantsPerConversation = 8u;
	uint32_t defaultMaxCooldownEntries = 2048u;
	uint32_t defaultMaxEventsPerStep = 128u;
	float defaultSpeakerCooldownSec = 8.0f;
	float defaultGlobalCooldownSec = 3.0f;
	float defaultFollowupDelaySec = 0.45f;
	float defaultResumeWindowSec = 20.0f;
	float specificityCriterionWeight = 10.0f;
	float optionalCriterionWeight = 2.5f;
	float noveltyBonusWeight = 1.5f;
	uint32_t preemptionPriorityMargin = 20u;
	uint32_t ueReferenceBytesPerRule = 2048u;
};

struct CampaignAdaptationConfig {
	uint32_t defaultNumContexts = 4u;
	uint32_t defaultNumTactics = 6u;
	uint32_t dominanceWindowEncounters = 40u;
	uint32_t minWindowForDominanceClamp = 6u;
	float priorAlpha = 1.5f;
	float priorBeta = 1.5f;
	float priorGaussMean = 0.5f;
	float priorGaussPrecision = 12.0f;
	float observationNoiseVariance = 0.08f;
	float recencyDecayGamma = 0.96f;
	float rewardEmaAlpha = 0.20f;
	float thompsonBetaWeight = 0.65f;
	float minExplorationEpsilon = 0.10f;
	float maxCounterDominance = 0.85f;
	uint32_t antiFrustrationLossStreak = 3u;
	float antiFrustrationMercyExploreProb = 0.65f;
	uint32_t ueReferenceBytesPerArm = 1024u;
};

struct EmergentDialogueAndCampaignAdaptationConfig {
	EmergentDialogueConfig dialogue{};
	CampaignAdaptationConfig campaignDirector{};

	[[nodiscard]] static engine::core::ConfigResult<EmergentDialogueAndCampaignAdaptationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EmergentDialogueAndCampaignAdaptationConfig c{};

		r.requireObject( "dialogue", [&]( engine::core::ConfigReader& d ) {
			c.dialogue.defaultMaxRules = d.requireUintAtLeast( "default_max_rules", 1u );
			c.dialogue.defaultMaxCriteria = d.requireUintAtLeast( "default_max_criteria", 1u );
			c.dialogue.defaultMaxConcepts = d.requireUintAtLeast( "default_max_concepts", 1u );
			c.dialogue.defaultMaxWorldFacts = d.requireUintAtLeast( "default_max_world_facts", 1u );
			c.dialogue.defaultMaxSpeakers = d.requireUintAtLeast( "default_max_speakers", 1u );
			c.dialogue.defaultMaxFactsPerSpeaker = d.requireUintAtLeast( "default_max_facts_per_speaker", 1u );
			c.dialogue.defaultMaxActiveConversations =
				d.requireUintAtLeast( "default_max_active_conversations", 1u );
			c.dialogue.defaultMaxParticipantsPerConversation =
				d.requireUintAtLeast( "default_max_participants_per_conversation", 2u );
			c.dialogue.defaultMaxCooldownEntries = d.requireUintAtLeast( "default_max_cooldown_entries", 8u );
			c.dialogue.defaultMaxEventsPerStep = d.requireUintAtLeast( "default_max_events_per_step", 1u );
			c.dialogue.defaultSpeakerCooldownSec =
				d.requireFloatAtLeast( "default_speaker_cooldown_sec", 0.0f );
			c.dialogue.defaultGlobalCooldownSec = d.requireFloatAtLeast( "default_global_cooldown_sec", 0.0f );
			c.dialogue.defaultFollowupDelaySec = d.requireFloatAtLeast( "default_followup_delay_sec", 0.0f );
			c.dialogue.defaultResumeWindowSec = d.requireFloatAtLeast( "default_resume_window_sec", 0.0f );
			c.dialogue.specificityCriterionWeight =
				d.requireFloatAtLeast( "specificity_criterion_weight", 0.01f );
			c.dialogue.optionalCriterionWeight = d.requireFloatAtLeast( "optional_criterion_weight", 0.0f );
			c.dialogue.noveltyBonusWeight = d.requireFloatAtLeast( "novelty_bonus_weight", 0.0f );
			c.dialogue.preemptionPriorityMargin = d.requireUint( "preemption_priority_margin", 1u, 255u );
			c.dialogue.ueReferenceBytesPerRule = d.requireUintAtLeast( "ue_reference_bytes_per_rule", 64u );
		} );

		r.requireObject( "campaign_director", [&]( engine::core::ConfigReader& b ) {
			c.campaignDirector.defaultNumContexts = b.requireUintAtLeast( "default_num_contexts", 1u );
			c.campaignDirector.defaultNumTactics = b.requireUintAtLeast( "default_num_tactics", 2u );
			c.campaignDirector.dominanceWindowEncounters =
				b.requireUintAtLeast( "dominance_window_encounters", 2u );
			c.campaignDirector.minWindowForDominanceClamp =
				b.requireUintAtLeast( "min_window_for_dominance_clamp", 1u );
			c.campaignDirector.priorAlpha = b.requireFloatAtLeast( "prior_alpha", 0.05f );
			c.campaignDirector.priorBeta = b.requireFloatAtLeast( "prior_beta", 0.05f );
			c.campaignDirector.priorGaussMean = b.requireFloat( "prior_gauss_mean", 0.0f, 1.0f );
			c.campaignDirector.priorGaussPrecision = b.requireFloatAtLeast( "prior_gauss_precision", 0.01f );
			c.campaignDirector.observationNoiseVariance =
				b.requireFloatAtLeast( "observation_noise_variance", 1e-4f );
			c.campaignDirector.recencyDecayGamma = b.requireFloat( "recency_decay_gamma", 0.01f, 1.0f );
			c.campaignDirector.rewardEmaAlpha = b.requireFloat( "reward_ema_alpha", 0.001f, 1.0f );
			c.campaignDirector.thompsonBetaWeight = b.requireFloat( "thompson_beta_weight", 0.0f, 1.0f );
			c.campaignDirector.minExplorationEpsilon = b.requireFloat( "min_exploration_epsilon", 0.0f, 0.95f );
			c.campaignDirector.maxCounterDominance = b.requireFloat( "max_counter_dominance", 0.10f, 1.0f );
			c.campaignDirector.antiFrustrationLossStreak =
				b.requireUintAtLeast( "anti_frustration_loss_streak", 1u );
			c.campaignDirector.antiFrustrationMercyExploreProb =
				b.requireFloat( "anti_frustration_mercy_explore_prob", 0.0f, 1.0f );
			c.campaignDirector.ueReferenceBytesPerArm =
				b.requireUintAtLeast( "ue_reference_bytes_per_arm", 64u );

			if ( b.ok() && c.campaignDirector.minWindowForDominanceClamp >
							   c.campaignDirector.dominanceWindowEncounters ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "min_window_for_dominance_clamp",
						"min_window_for_dominance_clamp must be <= dominance_window_encounters" );
			}
			const float uniformShare = 1.0f / float( c.campaignDirector.defaultNumTactics );
			if ( b.ok() && c.campaignDirector.maxCounterDominance < uniformShare ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "max_counter_dominance",
						"max_counter_dominance must be >= 1 / default_num_tactics" );
			}
		} );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EmergentDialogueAndCampaignAdaptationConfig>(
				std::move( st ).error() );
		return engine::core::configOk<EmergentDialogueAndCampaignAdaptationConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EmergentDialogueAndCampaignAdaptationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EmergentDialogueAndCampaignAdaptationConfig>(
			"AI/Frontier/EmergentDialogueAndCampaignAdaptation" );
	}
};

// ============================================================================
// PART 1: Emergent Systemic Dialogue & Multi-Agent Conversation Synthesizer
// ============================================================================

using FactKey = uint32_t;
using ConceptId = uint32_t;

inline constexpr FactKey kInvalidFactKey = 0u;
inline constexpr ConceptId kInvalidConceptId = 0u;
inline constexpr uint32_t kInvalidDialogueIndex = UINT32_MAX;

[[nodiscard]] constexpr uint32_t hashAiTag32( std::string_view s ) noexcept {
	uint32_t h = 2166136261u;
	for ( const unsigned char ch : s ) {
		h ^= uint32_t( ch );
		h *= 16777619u;
	}
	return ( h == 0u ) ? 1u : h;
}

[[nodiscard]] constexpr FactKey hashFactKey( std::string_view name ) noexcept {
	return hashAiTag32( name );
}

[[nodiscard]] constexpr ConceptId hashConcept( std::string_view name ) noexcept {
	return hashAiTag32( name );
}

// Built-in canonical fact keys for systemic world / social / combat grounding.
namespace dialogue_facts {
inline constexpr FactKey kWeatherKind = hashFactKey( "world.weather_kind" );
inline constexpr FactKey kRainIntensity = hashFactKey( "world.rain_intensity" );
inline constexpr FactKey kTimeOfDayHour = hashFactKey( "world.time_of_day_hour" );
inline constexpr FactKey kCombatAlertLevel = hashFactKey( "combat.alert_level" );
inline constexpr FactKey kThreatDistanceM = hashFactKey( "combat.threat_distance_m" );
inline constexpr FactKey kFactionId = hashFactKey( "speaker.faction_id" );
inline constexpr FactKey kTrustScore = hashFactKey( "speaker.trust" );
inline constexpr FactKey kExertionLevel = hashFactKey( "speaker.exertion" );
inline constexpr FactKey kMoraleState = hashFactKey( "speaker.morale_state" );
inline constexpr FactKey kTurnIndex = hashFactKey( "dialogue.turn_index" );
inline constexpr FactKey kWasInterrupted = hashFactKey( "dialogue.was_interrupted" );
} // namespace dialogue_facts

enum class FactValueKind : uint8_t {
	Float = 0u,
	Int = 1u,
	Enum = 2u,
	Bool = 3u,
};

struct FactValue {
	FactValueKind kind = FactValueKind::Float;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;
	uint8_t pad2 = 0u;
	union {
		float f;
		int32_t i;
		uint32_t e;
	} raw{ 0.0f };

	[[nodiscard]] static constexpr FactValue fromFloat( float v ) noexcept {
		FactValue out{};
		out.kind = FactValueKind::Float;
		out.raw.f = v;
		return out;
	}
	[[nodiscard]] static constexpr FactValue fromInt( int32_t v ) noexcept {
		FactValue out{};
		out.kind = FactValueKind::Int;
		out.raw.i = v;
		return out;
	}
	[[nodiscard]] static constexpr FactValue fromEnum( uint32_t v ) noexcept {
		FactValue out{};
		out.kind = FactValueKind::Enum;
		out.raw.e = v;
		return out;
	}
	[[nodiscard]] static constexpr FactValue fromBool( bool v ) noexcept {
		FactValue out{};
		out.kind = FactValueKind::Bool;
		out.raw.e = v ? 1u : 0u;
		return out;
	}

	[[nodiscard]] double asNumeric() const noexcept {
		switch ( kind ) {
			case FactValueKind::Float:
				return double( raw.f );
			case FactValueKind::Int:
				return double( raw.i );
			case FactValueKind::Enum:
			case FactValueKind::Bool:
				return double( raw.e );
		}
		return 0.0;
	}

	[[nodiscard]] uint32_t asBits() const noexcept {
		switch ( kind ) {
			case FactValueKind::Int:
				return static_cast<uint32_t>( raw.i );
			case FactValueKind::Enum:
			case FactValueKind::Bool:
				return raw.e;
			case FactValueKind::Float:
				return static_cast<uint32_t>( raw.f );
		}
		return 0u;
	}
};
static_assert( sizeof( FactValue ) == 8u );

struct FactEntry {
	FactKey key = kInvalidFactKey;
	FactValue value{};
};
static_assert( sizeof( FactEntry ) == 12u );

enum class FactPredicateOp : uint8_t {
	Equal = 0u,
	NotEqual = 1u,
	Less = 2u,
	LessEqual = 3u,
	Greater = 4u,
	GreaterEqual = 5u,
	InRange = 6u,
	BitMaskAny = 7u,
	BitMaskAll = 8u,
	Exists = 9u,
};

struct FactCriterion {
	FactKey key = kInvalidFactKey;
	FactPredicateOp op = FactPredicateOp::Equal;
	uint8_t weight = 1u;
	uint8_t required = 1u;
	uint8_t reserved = 0u;
	FactValue minVal{};
	FactValue maxVal{};

	[[nodiscard]] static constexpr FactCriterion eq( FactKey k, FactValue v, uint8_t w = 1u,
													 bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::Equal, w, uint8_t( req ? 1u : 0u ), 0u, v, v };
	}
	[[nodiscard]] static constexpr FactCriterion neq( FactKey k, FactValue v, uint8_t w = 1u,
													  bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::NotEqual, w, uint8_t( req ? 1u : 0u ), 0u, v, v };
	}
	[[nodiscard]] static constexpr FactCriterion range( FactKey k, FactValue lo, FactValue hi, uint8_t w = 1u,
														bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::InRange, w, uint8_t( req ? 1u : 0u ), 0u, lo, hi };
	}
	[[nodiscard]] static constexpr FactCriterion ge( FactKey k, FactValue lo, uint8_t w = 1u,
													 bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::GreaterEqual, w, uint8_t( req ? 1u : 0u ), 0u, lo, lo };
	}
	[[nodiscard]] static constexpr FactCriterion le( FactKey k, FactValue hi, uint8_t w = 1u,
													 bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::LessEqual, w, uint8_t( req ? 1u : 0u ), 0u, hi, hi };
	}
	[[nodiscard]] static constexpr FactCriterion exists( FactKey k, uint8_t w = 1u, bool req = true ) noexcept {
		return FactCriterion{ k, FactPredicateOp::Exists, w, uint8_t( req ? 1u : 0u ), 0u, {}, {} };
	}

	[[nodiscard]] bool evaluate( const FactValue& actual ) const noexcept {
		switch ( op ) {
			case FactPredicateOp::Exists:
				return true;
			case FactPredicateOp::Equal:
				if ( actual.kind == FactValueKind::Float || minVal.kind == FactValueKind::Float )
					return std::abs( actual.asNumeric() - minVal.asNumeric() ) <= 1e-4;
				return actual.asBits() == minVal.asBits();
			case FactPredicateOp::NotEqual:
				if ( actual.kind == FactValueKind::Float || minVal.kind == FactValueKind::Float )
					return std::abs( actual.asNumeric() - minVal.asNumeric() ) > 1e-4;
				return actual.asBits() != minVal.asBits();
			case FactPredicateOp::Less:
				return actual.asNumeric() < minVal.asNumeric();
			case FactPredicateOp::LessEqual:
				return actual.asNumeric() <= minVal.asNumeric();
			case FactPredicateOp::Greater:
				return actual.asNumeric() > minVal.asNumeric();
			case FactPredicateOp::GreaterEqual:
				return actual.asNumeric() >= minVal.asNumeric();
			case FactPredicateOp::InRange: {
				const double v = actual.asNumeric();
				return v >= minVal.asNumeric() && v <= maxVal.asNumeric();
			}
			case FactPredicateOp::BitMaskAny:
				return ( actual.asBits() & minVal.asBits() ) != 0u;
			case FactPredicateOp::BitMaskAll:
				return ( actual.asBits() & minVal.asBits() ) == minVal.asBits();
		}
		return false;
	}
};
static_assert( sizeof( FactCriterion ) == 24u );

// Zero-allocation fixed-capacity open-addressed hash table for FactKey -> FactValue.
class FixedFactTable {
	struct Slot {
		FactKey key = kInvalidFactKey;
		FactValue value{};
		uint8_t occupied = 0u;
		uint8_t pad[3]{};
	};

	std::vector<Slot> slots_{};
	uint32_t mask_ = 0u;
	uint32_t count_ = 0u;
	uint32_t maxFacts_ = 0u;

	[[nodiscard]] static uint32_t mix32( uint32_t x ) noexcept {
		x ^= x >> 16u;
		x *= 0x7FEB352Du;
		x ^= x >> 15u;
		x *= 0x846CA68Bu;
		x ^= x >> 16u;
		return x;
	}

public:
	void init( uint32_t maxFacts ) {
		maxFacts_ = std::max( 1u, maxFacts );
		const uint32_t cap = std::bit_ceil( std::max( 8u, maxFacts_ * 2u ) );
		slots_.assign( cap, Slot{} );
		mask_ = cap - 1u;
		count_ = 0u;
	}

	void clear() noexcept {
		for ( auto& s : slots_ ) {
			s.occupied = 0u;
			s.key = kInvalidFactKey;
		}
		count_ = 0u;
	}

	bool set( FactKey key, FactValue value ) noexcept {
		if ( key == kInvalidFactKey || slots_.empty() )
			return false;
		uint32_t idx = mix32( key ) & mask_;
		for ( uint32_t probe = 0u; probe <= mask_; ++probe ) {
			Slot& s = slots_[idx];
			if ( s.occupied == 0u ) {
				if ( count_ >= maxFacts_ )
					return false;
				s.key = key;
				s.value = value;
				s.occupied = 1u;
				++count_;
				return true;
			}
			if ( s.key == key ) {
				s.value = value;
				return true;
			}
			idx = ( idx + 1u ) & mask_;
		}
		return false;
	}

	[[nodiscard]] const FactValue* find( FactKey key ) const noexcept {
		if ( key == kInvalidFactKey || slots_.empty() )
			return nullptr;
		uint32_t idx = mix32( key ) & mask_;
		for ( uint32_t probe = 0u; probe <= mask_; ++probe ) {
			const Slot& s = slots_[idx];
			if ( s.occupied == 0u )
				return nullptr;
			if ( s.key == key )
				return &s.value;
			idx = ( idx + 1u ) & mask_;
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return maxFacts_; }
	[[nodiscard]] size_t memoryBytes() const noexcept { return slots_.capacity() * sizeof( Slot ); }
};

enum : uint16_t {
	kDialogueRuleFlagOnceOnly = 1u << 0u,
	kDialogueRuleFlagWriteMemory = 1u << 1u,
};

struct DialogueRuleDesc {
	uint32_t ruleId = 0u;
	ConceptId conceptId = kInvalidConceptId;
	uint32_t responseLineId = 0u;
	uint8_t priority = 20u;
	uint8_t roleMask = 0xFFu;
	uint16_t flags = 0u;
	float speakerCooldownSec = -1.0f; // < 0 uses config default
	float globalCooldownSec = -1.0f;  // < 0 uses config default
	float lineDurationSec = 2.0f;
	float specificityBias = 0.0f;
	ConceptId followupConceptId = kInvalidConceptId;
	float followupDelaySec = -1.0f; // < 0 uses config default
	ConceptId resumeConceptId = kInvalidConceptId;
	FactKey memoryWriteKey = kInvalidFactKey;
	FactValue memoryWriteVal{};
	std::span<const FactCriterion> criteria{};
};

struct DialogueQueryResult {
	bool matched = false;
	uint32_t ruleIndex = kInvalidDialogueIndex;
	uint32_t ruleId = 0u;
	uint32_t responseLineId = 0u;
	uint8_t priority = 0u;
	uint16_t matchedCriteriaCount = 0u;
	float specificityScore = 0.0f;
	ConceptId followupConceptId = kInvalidConceptId;
	float lineDurationSec = 0.0f;
};

enum class DialogueEventKind : uint8_t {
	None = 0u,
	LineStarted = 1u,
	LineFinished = 2u,
	LineInterrupted = 3u,
	ConversationStarted = 4u,
	ConversationCompleted = 5u,
	ConversationResumed = 6u,
};

struct DialogueEvent {
	DialogueEventKind kind = DialogueEventKind::None;
	uint8_t priority = 0u;
	uint16_t turnIndex = 0u;
	uint32_t conversationId = 0u;
	uint32_t speakerId = 0u;
	uint32_t ruleId = 0u;
	uint32_t responseLineId = 0u;
	ConceptId conceptId = kInvalidConceptId;
	uint32_t interruptedRuleId = 0u;
	uint32_t interruptedLineId = 0u;
	float timestampSec = 0.0f;
	float specificityScore = 0.0f;
};
static_assert( sizeof( DialogueEvent ) == 40u );

enum class ConversationState : uint8_t {
	Idle = 0u,
	Speaking = 1u,
	WaitingForTurn = 2u,
	Interrupted = 3u,
	Completed = 4u,
};

struct DialogueMemoryFootprint {
	size_t ruleAndCriteriaBytes = 0u;
	size_t factTablesBytes = 0u;
	size_t cooldownAndConvBytes = 0u;
	size_t totalBytes = 0u;
	double bytesPerRuleAllIn = 0.0;
	size_t ueReferenceBytes = 0u;
	double reductionVsUe = 0.0;
};

class EmergentDialogueSystem {
	struct CompiledRule {
		uint32_t ruleId = 0u;
		ConceptId conceptId = kInvalidConceptId;
		uint32_t responseLineId = 0u;
		uint32_t criteriaOffset = 0u;
		uint16_t criteriaCount = 0u;
		uint16_t flags = 0u;
		uint8_t priority = 20u;
		uint8_t roleMask = 0xFFu;
		uint16_t pad = 0u;
		float speakerCooldownSec = 8.0f;
		float globalCooldownSec = 3.0f;
		float lineDurationSec = 2.0f;
		float specificityBias = 0.0f;
		ConceptId followupConceptId = kInvalidConceptId;
		float followupDelaySec = 0.45f;
		ConceptId resumeConceptId = kInvalidConceptId;
		FactKey memoryWriteKey = kInvalidFactKey;
		FactValue memoryWriteVal{};
	};

	struct ConceptBucket {
		ConceptId conceptId = kInvalidConceptId;
		uint32_t startOffset = 0u;
		uint32_t count = 0u;
		uint8_t occupied = 0u;
	};

	struct CooldownSlot {
		uint64_t key = 0u; // (uint64_t(speakerId) << 32) | ruleIndex
		float expiresAtSec = -1e9f;
		uint8_t occupied = 0u;
	};

	struct SpeakerRecord {
		uint32_t speakerId = 0u;
		uint8_t occupied = 0u;
		uint8_t roleMask = 0xFFu;
		uint8_t currentPriority = 0u;
		uint8_t factCount = 0u;
		uint32_t activeConvSlot = kInvalidDialogueIndex;
		float busyUntilSec = -1e9f;
		uint32_t factBaseOffset = 0u;
	};

	struct ActiveConversation {
		uint32_t conversationId = 0u;
		uint32_t participantOffset = 0u;
		uint32_t participantCount = 0u;
		uint32_t currentSpeakerId = 0u;
		uint32_t currentRuleIndex = kInvalidDialogueIndex;
		uint32_t currentRuleId = 0u;
		uint32_t currentLineId = 0u;
		ConceptId currentConceptId = kInvalidConceptId;
		uint8_t currentPriority = 0u;
		ConversationState state = ConversationState::Idle;
		uint16_t turnIndex = 0u;
		uint16_t maxTurns = 3u;
		uint16_t pad = 0u;
		float lineEndSec = 0.0f;
		float nextTurnDueSec = 0.0f;
		ConceptId pendingFollowupConcept = kInvalidConceptId;
		uint32_t pendingFollowupSpeakerId = 0u;
		// Interruption checkpoint for clean resume/react!
		ConceptId interruptedResumeConcept = kInvalidConceptId;
		uint32_t interruptedRuleIndex = kInvalidDialogueIndex;
		uint32_t interruptedRuleId = 0u;
		uint32_t interruptedLineId = 0u;
		uint32_t interruptedSpeakerId = 0u;
		uint16_t interruptedTurnIndex = 0u;
		uint8_t interruptedPriority = 0u;
		uint8_t hasInterruptedCheckpoint = 0u;
		float interruptedAtSec = 0.0f;
		float resumeWindowSec = 20.0f;
	};

	EmergentDialogueConfig cfg_{};

	// Rule & concept storage (flat contiguous, indexed once at setup)
	std::vector<CompiledRule> rules_{};
	std::vector<FactCriterion> criteriaPool_{};
	std::vector<uint32_t> conceptSortedRuleIndices_{};
	std::vector<ConceptBucket> conceptBuckets_{};
	uint32_t conceptBucketMask_ = 0u;
	bool indexDirty_ = false;

	// Global & per-speaker cooldowns (0 hot allocs!)
	std::vector<float> ruleGlobalExpiresSec_{};
	std::vector<uint32_t> ruleSpokenCount_{};
	std::vector<CooldownSlot> speakerCooldowns_{};
	uint32_t speakerCooldownMask_ = 0u;

	// Fact tables (world + pre-allocated per-speaker facts, 0 hot allocs!)
	FixedFactTable worldFacts_{};
	std::vector<SpeakerRecord> speakers_{};
	std::vector<uint32_t> speakerHashSlots_{};
	uint32_t speakerHashMask_ = 0u;
	uint32_t speakerCount_ = 0u;
	std::vector<FactEntry> speakerFactPool_{};

	// Active multi-speaker conversations (0 hot allocs!)
	std::vector<ActiveConversation> conversations_{};
	std::vector<uint32_t> conversationParticipants_{};
	uint32_t nextConversationId_ = 1u;

	[[nodiscard]] static uint32_t mix32( uint32_t x ) noexcept {
		x ^= x >> 16u;
		x *= 0x7FEB352Du;
		x ^= x >> 15u;
		x *= 0x846CA68Bu;
		x ^= x >> 16u;
		return x;
	}

	[[nodiscard]] static uint64_t mix64( uint64_t x ) noexcept {
		x ^= x >> 30u;
		x *= 0xBF58476D1CE4E5B9ull;
		x ^= x >> 27u;
		x *= 0x94D049BB133111EBull;
		x ^= x >> 31u;
		return x;
	}

	[[nodiscard]] uint32_t findSpeakerSlot( uint32_t speakerId ) const noexcept {
		if ( speakerHashSlots_.empty() )
			return kInvalidDialogueIndex;
		uint32_t idx = mix32( speakerId ) & speakerHashMask_;
		for ( uint32_t probe = 0u; probe <= speakerHashMask_; ++probe ) {
			const uint32_t slot = speakerHashSlots_[idx];
			if ( slot == kInvalidDialogueIndex )
				return kInvalidDialogueIndex;
			if ( speakers_[slot].speakerId == speakerId )
				return slot;
			idx = ( idx + 1u ) & speakerHashMask_;
		}
		return kInvalidDialogueIndex;
	}

	[[nodiscard]] uint32_t findOrCreateSpeakerSlot( uint32_t speakerId ) noexcept {
		if ( speakerHashSlots_.empty() )
			return kInvalidDialogueIndex;
		uint32_t idx = mix32( speakerId ) & speakerHashMask_;
		for ( uint32_t probe = 0u; probe <= speakerHashMask_; ++probe ) {
			const uint32_t slot = speakerHashSlots_[idx];
			if ( slot == kInvalidDialogueIndex ) {
				if ( speakerCount_ >= cfg_.defaultMaxSpeakers )
					return kInvalidDialogueIndex;
				const uint32_t newSlot = speakerCount_++;
				SpeakerRecord& rec = speakers_[newSlot];
				rec.speakerId = speakerId;
				rec.occupied = 1u;
				rec.roleMask = 0xFFu;
				rec.currentPriority = 0u;
				rec.factCount = 0u;
				rec.activeConvSlot = kInvalidDialogueIndex;
				rec.busyUntilSec = -1e9f;
				rec.factBaseOffset = newSlot * cfg_.defaultMaxFactsPerSpeaker;
				speakerHashSlots_[idx] = newSlot;
				return newSlot;
			}
			if ( speakers_[slot].speakerId == speakerId )
				return slot;
			idx = ( idx + 1u ) & speakerHashMask_;
		}
		return kInvalidDialogueIndex;
	}

	[[nodiscard]] const FactValue* lookupLayeredFact( FactKey key, uint32_t speakerSlot,
													  std::span<const FactEntry> localFacts,
													  const FactEntry* extraFact = nullptr ) const noexcept {
		if ( extraFact != nullptr && extraFact->key == key )
			return &extraFact->value;
		for ( const auto& f : localFacts ) {
			if ( f.key == key )
				return &f.value;
		}
		if ( speakerSlot != kInvalidDialogueIndex ) {
			const SpeakerRecord& sp = speakers_[speakerSlot];
			const uint32_t base = sp.factBaseOffset;
			for ( uint32_t i = 0u; i < sp.factCount; ++i ) {
				if ( speakerFactPool_[base + i].key == key )
					return &speakerFactPool_[base + i].value;
			}
		}
		return worldFacts_.find( key );
	}

	[[nodiscard]] bool isSpeakerCooldownActive( uint32_t speakerId, uint32_t ruleIdx,
												float nowSec ) const noexcept {
		if ( speakerCooldowns_.empty() )
			return false;
		const uint64_t key = ( uint64_t( speakerId ) << 32u ) | uint64_t( ruleIdx );
		uint32_t idx = uint32_t( mix64( key ) ) & speakerCooldownMask_;
		for ( uint32_t probe = 0u; probe < 32u && probe <= speakerCooldownMask_; ++probe ) {
			const CooldownSlot& s = speakerCooldowns_[idx];
			if ( s.occupied == 0u )
				return false;
			if ( s.key == key )
				return nowSec < s.expiresAtSec;
			idx = ( idx + 1u ) & speakerCooldownMask_;
		}
		return false;
	}

	void recordSpeakerCooldown( uint32_t speakerId, uint32_t ruleIdx, float nowSec,
								float cooldownSec ) noexcept {
		if ( speakerCooldowns_.empty() || cooldownSec <= 0.0f )
			return;
		const uint64_t key = ( uint64_t( speakerId ) << 32u ) | uint64_t( ruleIdx );
		const float expires = nowSec + cooldownSec;
		uint32_t idx = uint32_t( mix64( key ) ) & speakerCooldownMask_;
		uint32_t oldestIdx = idx;
		float oldestExpire = 1e30f;

		for ( uint32_t probe = 0u; probe < 32u && probe <= speakerCooldownMask_; ++probe ) {
			CooldownSlot& s = speakerCooldowns_[idx];
			if ( s.occupied == 0u || s.key == key || s.expiresAtSec <= nowSec ) {
				s.key = key;
				s.expiresAtSec = expires;
				s.occupied = 1u;
				return;
			}
			if ( s.expiresAtSec < oldestExpire ) {
				oldestExpire = s.expiresAtSec;
				oldestIdx = idx;
			}
			idx = ( idx + 1u ) & speakerCooldownMask_;
		}
		// Evict oldest entry in probe window — guarantees O(1) and 0 heap allocations!
		speakerCooldowns_[oldestIdx] = CooldownSlot{ key, expires, 1u };
	}

	[[nodiscard]] const ConceptBucket* findConceptBucket( ConceptId conceptId ) const noexcept {
		if ( conceptBuckets_.empty() || conceptId == kInvalidConceptId )
			return nullptr;
		uint32_t idx = mix32( conceptId ) & conceptBucketMask_;
		for ( uint32_t probe = 0u; probe <= conceptBucketMask_; ++probe ) {
			const ConceptBucket& b = conceptBuckets_[idx];
			if ( b.occupied == 0u )
				return nullptr;
			if ( b.conceptId == conceptId )
				return &b;
			idx = ( idx + 1u ) & conceptBucketMask_;
		}
		return nullptr;
	}

	void commitRuleSpoken( uint32_t ruleIdx, uint32_t speakerId, float nowSec ) noexcept {
		const CompiledRule& r = rules_[ruleIdx];
		if ( r.globalCooldownSec > 0.0f )
			ruleGlobalExpiresSec_[ruleIdx] = nowSec + r.globalCooldownSec;
		++ruleSpokenCount_[ruleIdx];
		recordSpeakerCooldown( speakerId, ruleIdx, nowSec, r.speakerCooldownSec );
		if ( ( r.flags & kDialogueRuleFlagWriteMemory ) != 0u && r.memoryWriteKey != kInvalidFactKey )
			(void)worldFacts_.set( r.memoryWriteKey, r.memoryWriteVal );
	}

public:
	explicit EmergentDialogueSystem( const EmergentDialogueConfig& cfg = {} ) { init( cfg ); }

	void init( const EmergentDialogueConfig& cfg ) {
		cfg_ = cfg;
		rules_.clear();
		rules_.reserve( cfg_.defaultMaxRules );
		criteriaPool_.clear();
		criteriaPool_.reserve( cfg_.defaultMaxCriteria );
		conceptSortedRuleIndices_.clear();
		conceptSortedRuleIndices_.reserve( cfg_.defaultMaxRules );

		const uint32_t conceptCap = std::bit_ceil( std::max( 8u, cfg_.defaultMaxConcepts * 2u ) );
		conceptBuckets_.assign( conceptCap, ConceptBucket{} );
		conceptBucketMask_ = conceptCap - 1u;
		indexDirty_ = false;

		ruleGlobalExpiresSec_.clear();
		ruleGlobalExpiresSec_.reserve( cfg_.defaultMaxRules );
		ruleSpokenCount_.clear();
		ruleSpokenCount_.reserve( cfg_.defaultMaxRules );

		const uint32_t cdCap = std::bit_ceil( std::max( 16u, cfg_.defaultMaxCooldownEntries * 2u ) );
		speakerCooldowns_.assign( cdCap, CooldownSlot{} );
		speakerCooldownMask_ = cdCap - 1u;

		worldFacts_.init( cfg_.defaultMaxWorldFacts );

		speakers_.assign( cfg_.defaultMaxSpeakers, SpeakerRecord{} );
		const uint32_t spHashCap = std::bit_ceil( std::max( 16u, cfg_.defaultMaxSpeakers * 2u ) );
		speakerHashSlots_.assign( spHashCap, kInvalidDialogueIndex );
		speakerHashMask_ = spHashCap - 1u;
		speakerCount_ = 0u;
		speakerFactPool_.assign( size_t( cfg_.defaultMaxSpeakers ) * size_t( cfg_.defaultMaxFactsPerSpeaker ),
								 FactEntry{} );

		conversations_.assign( cfg_.defaultMaxActiveConversations, ActiveConversation{} );
		conversationParticipants_.assign( size_t( cfg_.defaultMaxActiveConversations ) *
											  size_t( cfg_.defaultMaxParticipantsPerConversation ),
										  0u );
		for ( uint32_t i = 0u; i < cfg_.defaultMaxActiveConversations; ++i ) {
			conversations_[i].participantOffset = i * cfg_.defaultMaxParticipantsPerConversation;
			conversations_[i].state = ConversationState::Idle;
		}
		nextConversationId_ = 1u;
	}

	// Setup-time rule registration (respects configured capacity without hardcoded ceilings).
	bool addRule( const DialogueRuleDesc& desc ) {
		if ( desc.conceptId == kInvalidConceptId )
			return false;
		if ( rules_.size() >= cfg_.defaultMaxRules )
			return false;
		if ( criteriaPool_.size() + desc.criteria.size() > cfg_.defaultMaxCriteria )
			return false;

		CompiledRule r{};
		r.ruleId = desc.ruleId;
		r.conceptId = desc.conceptId;
		r.responseLineId = desc.responseLineId;
		r.criteriaOffset = uint32_t( criteriaPool_.size() );
		r.criteriaCount = uint16_t( desc.criteria.size() );
		r.flags = desc.flags;
		r.priority = desc.priority;
		r.roleMask = desc.roleMask;
		r.speakerCooldownSec =
			( desc.speakerCooldownSec >= 0.0f ) ? desc.speakerCooldownSec : cfg_.defaultSpeakerCooldownSec;
		r.globalCooldownSec =
			( desc.globalCooldownSec >= 0.0f ) ? desc.globalCooldownSec : cfg_.defaultGlobalCooldownSec;
		r.lineDurationSec = std::max( 0.05f, desc.lineDurationSec );
		r.specificityBias = desc.specificityBias;
		r.followupConceptId = desc.followupConceptId;
		r.followupDelaySec =
			( desc.followupDelaySec >= 0.0f ) ? desc.followupDelaySec : cfg_.defaultFollowupDelaySec;
		r.resumeConceptId = desc.resumeConceptId;
		r.memoryWriteKey = desc.memoryWriteKey;
		r.memoryWriteVal = desc.memoryWriteVal;

		for ( const auto& c : desc.criteria )
			criteriaPool_.push_back( c );

		rules_.push_back( r );
		ruleGlobalExpiresSec_.push_back( -1e9f );
		ruleSpokenCount_.push_back( 0u );
		indexDirty_ = true;
		return true;
	}

	// Builds the contiguous O(1) Concept -> Rules lookup index (call once after loading rules).
	void compileRuleIndex() {
		const size_t n = rules_.size();
		conceptSortedRuleIndices_.resize( n );
		for ( size_t i = 0u; i < n; ++i )
			conceptSortedRuleIndices_[i] = uint32_t( i );

		std::sort( conceptSortedRuleIndices_.begin(), conceptSortedRuleIndices_.end(),
				   [&]( uint32_t a, uint32_t b ) {
					   const auto& ra = rules_[a];
					   const auto& rb = rules_[b];
					   if ( ra.conceptId != rb.conceptId )
						   return ra.conceptId < rb.conceptId;
					   if ( ra.criteriaCount != rb.criteriaCount )
						   return ra.criteriaCount > rb.criteriaCount;
					   if ( ra.priority != rb.priority )
						   return ra.priority > rb.priority;
					   return ra.ruleId < rb.ruleId;
				   } );

		for ( auto& b : conceptBuckets_ )
			b = ConceptBucket{};

		size_t i = 0u;
		while ( i < n ) {
			const ConceptId cid = rules_[conceptSortedRuleIndices_[i]].conceptId;
			size_t j = i + 1u;
			while ( j < n && rules_[conceptSortedRuleIndices_[j]].conceptId == cid )
				++j;

			uint32_t slot = mix32( cid ) & conceptBucketMask_;
			for ( uint32_t probe = 0u; probe <= conceptBucketMask_; ++probe ) {
				if ( conceptBuckets_[slot].occupied == 0u ) {
					conceptBuckets_[slot] = ConceptBucket{ cid, uint32_t( i ), uint32_t( j - i ), 1u };
					break;
				}
				slot = ( slot + 1u ) & conceptBucketMask_;
			}
			i = j;
		}
		indexDirty_ = false;
	}

	// Zero-allocation world & speaker fact setters.
	bool setWorldFact( FactKey key, FactValue value ) noexcept { return worldFacts_.set( key, value ); }

	bool registerSpeaker( uint32_t speakerId, uint8_t roleMask = 0xFFu ) noexcept {
		const uint32_t slot = findOrCreateSpeakerSlot( speakerId );
		if ( slot == kInvalidDialogueIndex )
			return false;
		speakers_[slot].roleMask = roleMask;
		return true;
	}

	bool setSpeakerFact( uint32_t speakerId, FactKey key, FactValue value ) noexcept {
		if ( key == kInvalidFactKey )
			return false;
		const uint32_t slot = findOrCreateSpeakerSlot( speakerId );
		if ( slot == kInvalidDialogueIndex )
			return false;
		SpeakerRecord& sp = speakers_[slot];
		const uint32_t base = sp.factBaseOffset;
		for ( uint32_t i = 0u; i < sp.factCount; ++i ) {
			if ( speakerFactPool_[base + i].key == key ) {
				speakerFactPool_[base + i].value = value;
				return true;
			}
		}
		if ( sp.factCount >= cfg_.defaultMaxFactsPerSpeaker )
			return false;
		speakerFactPool_[base + sp.factCount] = FactEntry{ key, value };
		++sp.factCount;
		return true;
	}

	// Zero-allocation specificity-scored Concept query (< 5 us/query!).
	[[nodiscard]] DialogueQueryResult queryBestRule( ConceptId conceptId, uint32_t speakerId, float nowSec,
													 std::span<const FactEntry> localFacts = {},
													 const FactEntry* extraFact = nullptr ) const noexcept {
		DialogueQueryResult best{};
		if ( indexDirty_ )
			return best;
		const ConceptBucket* bucket = findConceptBucket( conceptId );
		if ( bucket == nullptr )
			return best;

		const uint32_t spSlot = findSpeakerSlot( speakerId );
		const uint8_t spRole = ( spSlot != kInvalidDialogueIndex ) ? speakers_[spSlot].roleMask : 0xFFu;

		float bestScore = -1e30f;
		uint8_t bestPrio = 0u;
		uint32_t bestSpokenCnt = UINT32_MAX;

		for ( uint32_t k = 0u; k < bucket->count; ++k ) {
			const uint32_t ruleIdx = conceptSortedRuleIndices_[bucket->startOffset + k];
			const CompiledRule& r = rules_[ruleIdx];

			if ( ( r.roleMask & spRole ) == 0u )
				continue;
			if ( ( r.flags & kDialogueRuleFlagOnceOnly ) != 0u && ruleSpokenCount_[ruleIdx] > 0u )
				continue;
			if ( nowSec < ruleGlobalExpiresSec_[ruleIdx] )
				continue;
			if ( isSpeakerCooldownActive( speakerId, ruleIdx, nowSec ) )
				continue;

			bool allRequiredOk = true;
			float reqWeightSum = 0.0f;
			float optWeightSum = 0.0f;
			uint16_t matchedCount = 0u;

			const uint32_t cEnd = r.criteriaOffset + uint32_t( r.criteriaCount );
			for ( uint32_t ci = r.criteriaOffset; ci < cEnd; ++ci ) {
				const FactCriterion& crit = criteriaPool_[ci];
				const FactValue* val = lookupLayeredFact( crit.key, spSlot, localFacts, extraFact );
				const bool ok = ( val != nullptr ) && crit.evaluate( *val );
				if ( ok ) {
					++matchedCount;
					if ( crit.required != 0u )
						reqWeightSum += float( crit.weight );
					else
						optWeightSum += float( crit.weight );
				} else if ( crit.required != 0u ) {
					allRequiredOk = false;
					break;
				}
			}

			if ( !allRequiredOk )
				continue;

			const uint32_t spokenCnt = ruleSpokenCount_[ruleIdx];
			const float novelty = cfg_.noveltyBonusWeight / ( 1.0f + float( spokenCnt ) );
			const float score = reqWeightSum * cfg_.specificityCriterionWeight +
								optWeightSum * cfg_.optionalCriterionWeight + r.specificityBias + novelty;

			const bool better =
				( !best.matched ) || ( score > bestScore + 1e-5f ) ||
				( std::abs( score - bestScore ) <= 1e-5f &&
				  ( r.priority > bestPrio || ( r.priority == bestPrio && spokenCnt < bestSpokenCnt ) ) );

			if ( better ) {
				best.matched = true;
				best.ruleIndex = ruleIdx;
				best.ruleId = r.ruleId;
				best.responseLineId = r.responseLineId;
				best.priority = r.priority;
				best.matchedCriteriaCount = matchedCount;
				best.specificityScore = score;
				best.followupConceptId = r.followupConceptId;
				best.lineDurationSec = r.lineDurationSec;
				bestScore = score;
				bestPrio = r.priority;
				bestSpokenCnt = spokenCnt;
			}
		}
		return best;
	}

	// Starts a multi-speaker turn-taking exchange (0 heap allocs!).
	// Returns conversationId (> 0) on success, 0 on failure.
	uint32_t startConversation( std::span<const uint32_t> participants, ConceptId initialConcept, float nowSec,
								uint16_t maxTurns, std::span<const FactEntry> localFacts = {},
								DialogueEvent* outStartEvent = nullptr ) noexcept {
		if ( indexDirty_ || participants.size() < 2u ||
			 participants.size() > cfg_.defaultMaxParticipantsPerConversation || maxTurns == 0u )
			return 0u;

		uint32_t freeSlot = kInvalidDialogueIndex;
		for ( uint32_t i = 0u; i < conversations_.size(); ++i ) {
			if ( conversations_[i].state == ConversationState::Idle ||
				 conversations_[i].state == ConversationState::Completed ) {
				freeSlot = i;
				break;
			}
		}
		if ( freeSlot == kInvalidDialogueIndex )
			return 0u;

		const uint32_t firstSpeaker = participants[0];
		const FactEntry turnFact{ dialogue_facts::kTurnIndex, FactValue::fromInt( 0 ) };
		const DialogueQueryResult q =
			queryBestRule( initialConcept, firstSpeaker, nowSec, localFacts, &turnFact );
		if ( !q.matched )
			return 0u;

		const CompiledRule& r = rules_[q.ruleIndex];
		commitRuleSpoken( q.ruleIndex, firstSpeaker, nowSec );

		ActiveConversation& conv = conversations_[freeSlot];
		conv.conversationId = nextConversationId_++;
		conv.participantCount = uint32_t( participants.size() );
		for ( uint32_t p = 0u; p < conv.participantCount; ++p ) {
			conversationParticipants_[conv.participantOffset + p] = participants[p];
			const uint32_t spSlot = findOrCreateSpeakerSlot( participants[p] );
			if ( spSlot != kInvalidDialogueIndex )
				speakers_[spSlot].activeConvSlot = freeSlot;
		}

		conv.currentSpeakerId = firstSpeaker;
		conv.currentRuleIndex = q.ruleIndex;
		conv.currentRuleId = r.ruleId;
		conv.currentLineId = r.responseLineId;
		conv.currentConceptId = initialConcept;
		conv.currentPriority = r.priority;
		conv.state = ConversationState::Speaking;
		conv.turnIndex = 0u;
		conv.maxTurns = maxTurns;
		conv.lineEndSec = nowSec + r.lineDurationSec;
		conv.nextTurnDueSec = conv.lineEndSec + r.followupDelaySec;
		conv.pendingFollowupConcept = r.followupConceptId;
		conv.pendingFollowupSpeakerId = participants[1 % participants.size()];
		conv.hasInterruptedCheckpoint = 0u;
		conv.resumeWindowSec = cfg_.defaultResumeWindowSec;

		const uint32_t firstSlot = findOrCreateSpeakerSlot( firstSpeaker );
		if ( firstSlot != kInvalidDialogueIndex ) {
			speakers_[firstSlot].busyUntilSec = conv.lineEndSec;
			speakers_[firstSlot].currentPriority = r.priority;
		}

		if ( outStartEvent != nullptr ) {
			*outStartEvent = DialogueEvent{
				DialogueEventKind::LineStarted,
				r.priority,
				0u,
				conv.conversationId,
				firstSpeaker,
				r.ruleId,
				r.responseLineId,
				initialConcept,
				0u,
				0u,
				nowSec,
				q.specificityScore,
			};
		}
		return conv.conversationId;
	}

	// Submits a high-priority utterance / alert for `speakerId`.
	// If the speaker is in a lower-priority conversation (margin >= preemptionPriorityMargin),
	// cleanly interrupts it (preserving resume checkpoint!) and emits LineInterrupted + LineStarted.
	// Returns number of events written to `outEvents` (0 heap allocs!).
	uint32_t submitUtteranceWithPreemption( uint32_t speakerId, ConceptId conceptId, float nowSec,
											std::span<const FactEntry> localFacts,
											std::span<DialogueEvent> outEvents ) noexcept {
		if ( indexDirty_ )
			return 0u;
		const DialogueQueryResult q = queryBestRule( conceptId, speakerId, nowSec, localFacts );
		if ( !q.matched )
			return 0u;

		const CompiledRule& incoming = rules_[q.ruleIndex];
		const uint32_t spSlot = findOrCreateSpeakerSlot( speakerId );
		uint32_t emitted = 0u;

		uint32_t interruptedRuleId = 0u;
		uint32_t interruptedLineId = 0u;
		uint32_t activeConvId = 0u;

		if ( spSlot != kInvalidDialogueIndex ) {
			SpeakerRecord& sp = speakers_[spSlot];
			// Check if speaker is busy with an equal/higher-priority standalone utterance.
			if ( nowSec < sp.busyUntilSec &&
				 uint32_t( incoming.priority ) <
					 uint32_t( sp.currentPriority ) + cfg_.preemptionPriorityMargin ) {
				return 0u;
			}
			// Check active conversation preemption!
			if ( sp.activeConvSlot != kInvalidDialogueIndex ) {
				ActiveConversation& conv = conversations_[sp.activeConvSlot];
				if ( conv.state == ConversationState::Speaking ||
					 conv.state == ConversationState::WaitingForTurn ) {
					if ( uint32_t( incoming.priority ) <
						 uint32_t( conv.currentPriority ) + cfg_.preemptionPriorityMargin ) {
						return 0u;
					}
					activeConvId = conv.conversationId;
					interruptedRuleId = conv.currentRuleId;
					interruptedLineId = conv.currentLineId;

					// Preserve exact resume checkpoint!
					const CompiledRule& prevRule = rules_[conv.currentRuleIndex];
					conv.interruptedResumeConcept = ( prevRule.resumeConceptId != kInvalidConceptId )
														? prevRule.resumeConceptId
														: ( ( conv.pendingFollowupConcept != kInvalidConceptId )
																? conv.pendingFollowupConcept
																: conv.currentConceptId );
					conv.interruptedRuleIndex = conv.currentRuleIndex;
					conv.interruptedRuleId = conv.currentRuleId;
					conv.interruptedLineId = conv.currentLineId;
					conv.interruptedSpeakerId = conv.currentSpeakerId;
					conv.interruptedTurnIndex = conv.turnIndex;
					conv.interruptedPriority = conv.currentPriority;
					conv.interruptedAtSec = nowSec;
					conv.hasInterruptedCheckpoint = 1u;
					conv.state = ConversationState::Interrupted;

					if ( emitted < outEvents.size() ) {
						outEvents[emitted++] = DialogueEvent{
							DialogueEventKind::LineInterrupted,
							incoming.priority,
							conv.turnIndex,
							conv.conversationId,
							conv.currentSpeakerId,
							incoming.ruleId,
							incoming.responseLineId,
							conceptId,
							interruptedRuleId,
							interruptedLineId,
							nowSec,
							q.specificityScore,
						};
					}
				}
			}

			sp.busyUntilSec = nowSec + incoming.lineDurationSec;
			sp.currentPriority = incoming.priority;
		}

		commitRuleSpoken( q.ruleIndex, speakerId, nowSec );
		if ( emitted < outEvents.size() ) {
			outEvents[emitted++] = DialogueEvent{
				DialogueEventKind::LineStarted,
				incoming.priority,
				0u,
				activeConvId,
				speakerId,
				incoming.ruleId,
				incoming.responseLineId,
				conceptId,
				interruptedRuleId,
				interruptedLineId,
				nowSec,
				q.specificityScore,
			};
		}
		return emitted;
	}

	// Attempts to cleanly resume or react after an interrupted conversation within its resume window!
	bool tryResumeInterrupted( uint32_t conversationId, float nowSec,
							   std::span<const FactEntry> localFacts = {},
							   DialogueEvent* outResumeEvent = nullptr ) noexcept {
		if ( indexDirty_ || conversationId == 0u )
			return false;
		for ( uint32_t i = 0u; i < conversations_.size(); ++i ) {
			ActiveConversation& conv = conversations_[i];
			if ( conv.conversationId != conversationId || conv.state != ConversationState::Interrupted ||
				 conv.hasInterruptedCheckpoint == 0u )
				continue;

			if ( ( nowSec - conv.interruptedAtSec ) > conv.resumeWindowSec ) {
				conv.state = ConversationState::Completed;
				conv.hasInterruptedCheckpoint = 0u;
				for ( uint32_t p = 0u; p < conv.participantCount; ++p ) {
					const uint32_t pid = conversationParticipants_[conv.participantOffset + p];
					const uint32_t spSlot = findSpeakerSlot( pid );
					if ( spSlot != kInvalidDialogueIndex && speakers_[spSlot].activeConvSlot == i )
						speakers_[spSlot].activeConvSlot = kInvalidDialogueIndex;
				}
				return false;
			}

			// Ensure none of the participants are still mid-alert.
			for ( uint32_t p = 0u; p < conv.participantCount; ++p ) {
				const uint32_t pid = conversationParticipants_[conv.participantOffset + p];
				const uint32_t spSlot = findSpeakerSlot( pid );
				if ( spSlot != kInvalidDialogueIndex && nowSec < speakers_[spSlot].busyUntilSec )
					return false;
			}

			const uint32_t resumeSpeaker = conv.interruptedSpeakerId;
			const FactEntry intFact{ dialogue_facts::kWasInterrupted, FactValue::fromBool( true ) };
			const DialogueQueryResult q =
				queryBestRule( conv.interruptedResumeConcept, resumeSpeaker, nowSec, localFacts, &intFact );
			if ( !q.matched )
				return false;

			const CompiledRule& r = rules_[q.ruleIndex];
			commitRuleSpoken( q.ruleIndex, resumeSpeaker, nowSec );

			conv.currentSpeakerId = resumeSpeaker;
			conv.currentRuleIndex = q.ruleIndex;
			conv.currentRuleId = r.ruleId;
			conv.currentLineId = r.responseLineId;
			conv.currentConceptId = conv.interruptedResumeConcept;
			conv.currentPriority = r.priority;
			conv.state = ConversationState::Speaking;
			conv.lineEndSec = nowSec + r.lineDurationSec;
			conv.nextTurnDueSec = conv.lineEndSec + r.followupDelaySec;
			conv.pendingFollowupConcept = r.followupConceptId;
			conv.hasInterruptedCheckpoint = 0u;

			const uint32_t spSlot = findOrCreateSpeakerSlot( resumeSpeaker );
			if ( spSlot != kInvalidDialogueIndex ) {
				speakers_[spSlot].busyUntilSec = conv.lineEndSec;
				speakers_[spSlot].currentPriority = r.priority;
			}

			if ( outResumeEvent != nullptr ) {
				*outResumeEvent = DialogueEvent{
					DialogueEventKind::ConversationResumed,
					r.priority,
					conv.turnIndex,
					conv.conversationId,
					resumeSpeaker,
					r.ruleId,
					r.responseLineId,
					conv.currentConceptId,
					conv.interruptedRuleId,
					conv.interruptedLineId,
					nowSec,
					q.specificityScore,
				};
			}
			return true;
		}
		return false;
	}

	// Advances all multi-speaker turn-taking conversations with ZERO heap allocations!
	uint32_t stepConversations( float nowSec, std::span<const FactEntry> localFacts,
								std::span<DialogueEvent> outEvents ) noexcept {
		uint32_t emitted = 0u;
		for ( uint32_t i = 0u; i < conversations_.size(); ++i ) {
			ActiveConversation& conv = conversations_[i];
			if ( conv.state == ConversationState::Speaking && nowSec >= conv.lineEndSec ) {
				if ( emitted < outEvents.size() ) {
					outEvents[emitted++] = DialogueEvent{
						DialogueEventKind::LineFinished,
						conv.currentPriority,
						conv.turnIndex,
						conv.conversationId,
						conv.currentSpeakerId,
						conv.currentRuleId,
						conv.currentLineId,
						conv.currentConceptId,
						0u,
						0u,
						nowSec,
						0.0f,
					};
				}

				if ( uint32_t( conv.turnIndex ) + 1u >= uint32_t( conv.maxTurns ) ||
					 conv.pendingFollowupConcept == kInvalidConceptId ) {
					conv.state = ConversationState::Completed;
					for ( uint32_t p = 0u; p < conv.participantCount; ++p ) {
						const uint32_t pid = conversationParticipants_[conv.participantOffset + p];
						const uint32_t spSlot = findSpeakerSlot( pid );
						if ( spSlot != kInvalidDialogueIndex && speakers_[spSlot].activeConvSlot == i )
							speakers_[spSlot].activeConvSlot = kInvalidDialogueIndex;
					}
					if ( emitted < outEvents.size() ) {
						outEvents[emitted++] = DialogueEvent{
							DialogueEventKind::ConversationCompleted,
							conv.currentPriority,
							conv.turnIndex,
							conv.conversationId,
							conv.currentSpeakerId,
							conv.currentRuleId,
							conv.currentLineId,
							conv.currentConceptId,
							0u,
							0u,
							nowSec,
							0.0f,
						};
					}
					continue;
				}
				conv.state = ConversationState::WaitingForTurn;
			}

			if ( conv.state == ConversationState::WaitingForTurn && nowSec >= conv.nextTurnDueSec ) {
				const uint16_t nextTurn = uint16_t( conv.turnIndex + 1u );
				const uint32_t nextSpeaker =
					conversationParticipants_[conv.participantOffset + ( nextTurn % conv.participantCount )];
				const FactEntry turnFact{ dialogue_facts::kTurnIndex,
										  FactValue::fromInt( int32_t( nextTurn ) ) };
				const DialogueQueryResult q =
					queryBestRule( conv.pendingFollowupConcept, nextSpeaker, nowSec, localFacts, &turnFact );

				if ( !q.matched ) {
					conv.state = ConversationState::Completed;
					for ( uint32_t p = 0u; p < conv.participantCount; ++p ) {
						const uint32_t pid = conversationParticipants_[conv.participantOffset + p];
						const uint32_t spSlot = findSpeakerSlot( pid );
						if ( spSlot != kInvalidDialogueIndex && speakers_[spSlot].activeConvSlot == i )
							speakers_[spSlot].activeConvSlot = kInvalidDialogueIndex;
					}
					if ( emitted < outEvents.size() ) {
						outEvents[emitted++] = DialogueEvent{
							DialogueEventKind::ConversationCompleted,
							conv.currentPriority,
							conv.turnIndex,
							conv.conversationId,
							conv.currentSpeakerId,
							conv.currentRuleId,
							conv.currentLineId,
							conv.currentConceptId,
							0u,
							0u,
							nowSec,
							0.0f,
						};
					}
					continue;
				}

				const CompiledRule& r = rules_[q.ruleIndex];
				commitRuleSpoken( q.ruleIndex, nextSpeaker, nowSec );

				conv.turnIndex = nextTurn;
				conv.currentSpeakerId = nextSpeaker;
				conv.currentRuleIndex = q.ruleIndex;
				conv.currentRuleId = r.ruleId;
				conv.currentLineId = r.responseLineId;
				conv.currentConceptId = conv.pendingFollowupConcept;
				conv.currentPriority = r.priority;
				conv.state = ConversationState::Speaking;
				conv.lineEndSec = nowSec + r.lineDurationSec;
				conv.nextTurnDueSec = conv.lineEndSec + r.followupDelaySec;
				conv.pendingFollowupConcept = r.followupConceptId;
				conv.pendingFollowupSpeakerId =
					conversationParticipants_[conv.participantOffset +
											  ( ( nextTurn + 1u ) % conv.participantCount )];

				const uint32_t spSlot = findOrCreateSpeakerSlot( nextSpeaker );
				if ( spSlot != kInvalidDialogueIndex ) {
					speakers_[spSlot].busyUntilSec = conv.lineEndSec;
					speakers_[spSlot].currentPriority = r.priority;
				}

				if ( emitted < outEvents.size() ) {
					outEvents[emitted++] = DialogueEvent{
						DialogueEventKind::LineStarted,
						r.priority,
						conv.turnIndex,
						conv.conversationId,
						nextSpeaker,
						r.ruleId,
						r.responseLineId,
						conv.currentConceptId,
						0u,
						0u,
						nowSec,
						q.specificityScore,
					};
				}
			}
		}
		return emitted;
	}

	[[nodiscard]] ConversationState conversationState( uint32_t conversationId ) const noexcept {
		for ( const auto& c : conversations_ ) {
			if ( c.conversationId == conversationId )
				return c.state;
		}
		return ConversationState::Idle;
	}

	[[nodiscard]] const EmergentDialogueConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t ruleCount() const noexcept { return uint32_t( rules_.size() ); }
	[[nodiscard]] uint32_t worldFactCount() const noexcept { return worldFacts_.size(); }

	[[nodiscard]] DialogueMemoryFootprint memoryFootprint() const noexcept {
		DialogueMemoryFootprint m{};
		m.ruleAndCriteriaBytes = rules_.capacity() * sizeof( CompiledRule ) +
								 criteriaPool_.capacity() * sizeof( FactCriterion ) +
								 conceptSortedRuleIndices_.capacity() * sizeof( uint32_t ) +
								 conceptBuckets_.capacity() * sizeof( ConceptBucket );
		m.factTablesBytes = worldFacts_.memoryBytes() + speakers_.capacity() * sizeof( SpeakerRecord ) +
							speakerHashSlots_.capacity() * sizeof( uint32_t ) +
							speakerFactPool_.capacity() * sizeof( FactEntry );
		m.cooldownAndConvBytes = ruleGlobalExpiresSec_.capacity() * sizeof( float ) +
								 ruleSpokenCount_.capacity() * sizeof( uint32_t ) +
								 speakerCooldowns_.capacity() * sizeof( CooldownSlot ) +
								 conversations_.capacity() * sizeof( ActiveConversation ) +
								 conversationParticipants_.capacity() * sizeof( uint32_t );
		m.totalBytes = m.ruleAndCriteriaBytes + m.factTablesBytes + m.cooldownAndConvBytes;
		const size_t ruleCap = std::max<size_t>( 1u, size_t( cfg_.defaultMaxRules ) );
		m.bytesPerRuleAllIn = double( m.totalBytes ) / double( ruleCap );
		m.ueReferenceBytes = ruleCap * size_t( cfg_.ueReferenceBytesPerRule );
		m.reductionVsUe =
			( m.totalBytes > 0u ) ? ( double( m.ueReferenceBytes ) / double( m.totalBytes ) ) : 0.0;
		return m;
	}
};

// ============================================================================
// PART 2: Contextual Multi-Armed Bandit / Thompson-Sampling Campaign Director
// ============================================================================

enum class TacticalDoctrine : uint32_t {
	Flank = 0u,
	Ambush = 1u,
	RangedSuppression = 2u,
	ShieldWall = 3u,
	FireFlush = 4u,
	RetreatRegroup = 5u,
};

enum class EncounterContext : uint32_t {
	Stealth = 0u,
	OpenField = 1u,
	Indoors = 2u,
	NightRain = 3u,
};

[[nodiscard]] inline constexpr std::string_view tacticalDoctrineName( uint32_t id ) noexcept {
	switch ( id ) {
		case 0u:
			return "Flank";
		case 1u:
			return "Ambush";
		case 2u:
			return "RangedSuppression";
		case 3u:
			return "ShieldWall";
		case 4u:
			return "FireFlush";
		case 5u:
			return "RetreatRegroup";
		default:
			return "CustomDoctrine";
	}
}

[[nodiscard]] inline constexpr std::string_view encounterContextName( uint32_t id ) noexcept {
	switch ( id ) {
		case 0u:
			return "Stealth";
		case 1u:
			return "OpenField";
		case 2u:
			return "Indoors";
		case 3u:
			return "NightRain";
		default:
			return "CustomContext";
	}
}

// Compact 32-byte conjugate Beta-Bernoulli + Gaussian posterior for one (context, tactic) arm.
struct BanditArmPosterior {
	float alpha = 1.5f;
	float beta = 1.5f;
	float gaussMean = 0.5f;
	float gaussPrecision = 2.0f;
	float effectivePulls = 0.0f;
	uint32_t totalPulls = 0u;
	float recentRewardEma = 0.5f;
	uint32_t lastEncounterIndex = 0u;

	[[nodiscard]] float betaMean() const noexcept { return alpha / std::max( alpha + beta, 1e-6f ); }
};
static_assert( sizeof( BanditArmPosterior ) == 32u );

struct TacticSelectionDecision {
	uint32_t contextId = 0u;
	uint32_t tacticId = 0u;
	float sampledScore = 0.0f;
	float posteriorMean = 0.5f;
	float windowDominanceBefore = 0.0f;
	bool wasExploration = false;
	bool wasDominanceClamped = false;
	bool wasAntiFrustrationMercy = false;
};

enum class CampaignSerializationError : uint8_t {
	Ok = 0u,
	BufferTooSmall,
	Truncated,
	TrailingBytes,
	InvalidMagic,
	UnsupportedVersion,
	DimensionMismatch,
	NonFiniteValue,
	ChecksumMismatch,
};

inline constexpr uint32_t kCampaignBanditMagic = 0x4442434Fu; // "OCBD"
inline constexpr uint32_t kCampaignBanditWireVersion = 1u;

class CampaignAdaptationDirector {
	struct ContextWindowMeta {
		uint32_t writeCursor = 0u;
		uint32_t filled = 0u;
		uint32_t encountersInContext = 0u;
		uint32_t reserved = 0u;
	};
	static_assert( sizeof( ContextWindowMeta ) == 16u );

	// Deterministic Xoshiro256** PRNG (exact state serialization for AtomicSaveJournal!)
	struct Xoshiro256 {
		std::array<uint64_t, 4> s{ 0x9E3779B97F4A7C15ull, 0xBF58476D1CE4E5B9ull, 0x94D049BB133111EBull,
								   0xD1B54A32D192ED03ull };

		static uint64_t splitMix64( uint64_t& x ) noexcept {
			uint64_t z = ( x += 0x9E3779B97F4A7C15ull );
			z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
			z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
			return z ^ ( z >> 31u );
		}

		void seed( uint64_t seedVal ) noexcept {
			uint64_t x = seedVal ? seedVal : 0x5EED123456789ABCu;
			for ( size_t i = 0u; i < 4u; ++i )
				s[i] = splitMix64( x );
		}

		[[nodiscard]] uint64_t nextU64() noexcept {
			const uint64_t result = std::rotl( s[1] * 5ull, 7 ) * 9ull;
			const uint64_t t = s[1] << 17u;
			s[2] ^= s[0];
			s[3] ^= s[1];
			s[1] ^= s[2];
			s[0] ^= s[3];
			s[2] ^= t;
			s[3] = std::rotl( s[3], 45 );
			return result;
		}

		// Uniform double in (0, 1) strictly open to avoid log(0).
		[[nodiscard]] double nextOpen01() noexcept {
			const uint64_t u = nextU64() >> 11u; // 53 bits
			return ( double( u ) + 0.5 ) * ( 1.0 / 9007199254740992.0 );
		}

		[[nodiscard]] double nextNormal() noexcept {
			const double u1 = nextOpen01();
			const double u2 = nextOpen01();
			return std::sqrt( -2.0 * std::log( u1 ) ) * std::cos( 6.28318530717958647692 * u2 );
		}

		// Exact Marsaglia & Tsang (2000) Gamma(shape, 1) sampler for arbitrary shape > 0.
		[[nodiscard]] double nextGamma( double shape ) noexcept {
			if ( shape < 1.0 ) {
				const double u = nextOpen01();
				return nextGamma( shape + 1.0 ) * std::pow( u, 1.0 / std::max( shape, 1e-6 ) );
			}
			const double d = shape - ( 1.0 / 3.0 );
			const double c = 1.0 / std::sqrt( 9.0 * d );
			for ( int iter = 0; iter < 64; ++iter ) {
				const double x = nextNormal();
				const double vBase = 1.0 + c * x;
				if ( vBase <= 0.0 )
					continue;
				const double v = vBase * vBase * vBase;
				const double u = nextOpen01();
				const double x2 = x * x;
				if ( u < 1.0 - 0.0331 * x2 * x2 )
					return d * v;
				if ( std::log( u ) < 0.5 * x2 + d * ( 1.0 - v + std::log( v ) ) )
					return d * v;
			}
			return d;
		}

		[[nodiscard]] float nextBeta( float alpha, float beta ) noexcept {
			const double gx = nextGamma( std::max( double( alpha ), 0.05 ) );
			const double gy = nextGamma( std::max( double( beta ), 0.05 ) );
			const double denom = gx + gy;
			return ( denom > 1e-12 ) ? float( std::clamp( gx / denom, 0.0, 1.0 ) ) : 0.5f;
		}
	};

	CampaignAdaptationConfig cfg_{};
	uint32_t numContexts_ = 4u;
	uint32_t numTactics_ = 6u;
	uint32_t windowSize_ = 40u;
	uint64_t totalEncounters_ = 0u;
	uint32_t playerLossStreak_ = 0u;
	Xoshiro256 rng_{};

	std::vector<BanditArmPosterior> arms_{};	  // [ctx * numTactics + tactic]
	std::vector<ContextWindowMeta> windowMeta_{}; // [ctx]
	std::vector<uint32_t> windowHistory_{};		  // [ctx * windowSize + pos] -> tacticId
	std::vector<uint32_t> windowCounts_{};		  // [ctx * numTactics + tactic] -> O(1) dominance lookup!
	std::vector<uint8_t> scratchEligibleMask_{};  // [numTactics] (0 hot allocs!)
	std::vector<float> scratchScores_{};		  // [numTactics] (0 hot allocs!)

	static void appendLe32( std::span<uint8_t> dst, size_t& off, uint32_t v ) noexcept {
		dst[off + 0u] = uint8_t( v & 0xFFu );
		dst[off + 1u] = uint8_t( ( v >> 8u ) & 0xFFu );
		dst[off + 2u] = uint8_t( ( v >> 16u ) & 0xFFu );
		dst[off + 3u] = uint8_t( ( v >> 24u ) & 0xFFu );
		off += 4u;
	}
	static void appendLe64( std::span<uint8_t> dst, size_t& off, uint64_t v ) noexcept {
		for ( size_t i = 0u; i < 8u; ++i )
			dst[off + i] = uint8_t( ( v >> ( i * 8u ) ) & 0xFFu );
		off += 8u;
	}
	static void appendLeFloat( std::span<uint8_t> dst, size_t& off, float f ) noexcept {
		uint32_t bits = 0u;
		std::memcpy( &bits, &f, sizeof( bits ) );
		appendLe32( dst, off, bits );
	}
	[[nodiscard]] static uint32_t readLe32( std::span<const uint8_t> src, size_t& off ) noexcept {
		const uint32_t v = uint32_t( src[off + 0u] ) | ( uint32_t( src[off + 1u] ) << 8u ) |
						   ( uint32_t( src[off + 2u] ) << 16u ) | ( uint32_t( src[off + 3u] ) << 24u );
		off += 4u;
		return v;
	}
	[[nodiscard]] static uint64_t readLe64( std::span<const uint8_t> src, size_t& off ) noexcept {
		uint64_t v = 0u;
		for ( size_t i = 0u; i < 8u; ++i )
			v |= uint64_t( src[off + i] ) << ( i * 8u );
		off += 8u;
		return v;
	}
	[[nodiscard]] static float readLeFloat( std::span<const uint8_t> src, size_t& off ) noexcept {
		const uint32_t bits = readLe32( src, off );
		float f = 0.0f;
		std::memcpy( &f, &bits, sizeof( f ) );
		return f;
	}

	[[nodiscard]] BanditArmPosterior makePriorArm() const noexcept {
		BanditArmPosterior p{};
		p.alpha = cfg_.priorAlpha;
		p.beta = cfg_.priorBeta;
		p.gaussMean = cfg_.priorGaussMean;
		p.gaussPrecision = cfg_.priorGaussPrecision;
		p.effectivePulls = 0.0f;
		p.totalPulls = 0u;
		p.recentRewardEma = cfg_.priorGaussMean;
		p.lastEncounterIndex = 0u;
		return p;
	}

	void pushWindowSelection( uint32_t ctx, uint32_t tacticId ) noexcept {
		ContextWindowMeta& wm = windowMeta_[ctx];
		const size_t histBase = size_t( ctx ) * size_t( windowSize_ );
		const size_t cntBase = size_t( ctx ) * size_t( numTactics_ );
		if ( wm.filled == windowSize_ ) {
			const uint32_t evicted = windowHistory_[histBase + wm.writeCursor];
			if ( evicted < numTactics_ && windowCounts_[cntBase + evicted] > 0u )
				--windowCounts_[cntBase + evicted];
		} else {
			++wm.filled;
		}
		windowHistory_[histBase + wm.writeCursor] = tacticId;
		++windowCounts_[cntBase + tacticId];
		wm.writeCursor = ( wm.writeCursor + 1u ) % windowSize_;
		++wm.encountersInContext;
	}

	[[nodiscard]] float projectedWindowShare( uint32_t ctx, uint32_t tacticId ) const noexcept {
		const ContextWindowMeta& wm = windowMeta_[ctx];
		const size_t cntBase = size_t( ctx ) * size_t( numTactics_ );
		const uint32_t curCnt = windowCounts_[cntBase + tacticId];
		if ( wm.filled < windowSize_ ) {
			return float( curCnt + 1u ) / float( wm.filled + 1u );
		}
		const size_t histBase = size_t( ctx ) * size_t( windowSize_ );
		const uint32_t willEvict = windowHistory_[histBase + wm.writeCursor];
		const uint32_t nextCnt = curCnt + 1u - ( willEvict == tacticId ? 1u : 0u );
		return float( nextCnt ) / float( windowSize_ );
	}

	[[nodiscard]] float currentWindowShare( uint32_t ctx, uint32_t tacticId ) const noexcept {
		const ContextWindowMeta& wm = windowMeta_[ctx];
		if ( wm.filled == 0u )
			return 0.0f;
		return float( windowCounts_[size_t( ctx ) * size_t( numTactics_ ) + tacticId] ) / float( wm.filled );
	}

public:
	explicit CampaignAdaptationDirector( const CampaignAdaptationConfig& cfg = {},
										 uint64_t seedVal = 0xCA49A16Bull ) {
		init( cfg, seedVal );
	}

	void init( const CampaignAdaptationConfig& cfg, uint64_t seedVal = 0xCA49A16Bull ) {
		cfg_ = cfg;
		numContexts_ = std::max( 1u, cfg_.defaultNumContexts );
		numTactics_ = std::max( 2u, cfg_.defaultNumTactics );
		windowSize_ = std::max( 2u, cfg_.dominanceWindowEncounters );
		totalEncounters_ = 0u;
		playerLossStreak_ = 0u;
		rng_.seed( seedVal );

		arms_.assign( size_t( numContexts_ ) * size_t( numTactics_ ), makePriorArm() );
		windowMeta_.assign( numContexts_, ContextWindowMeta{} );
		windowHistory_.assign( size_t( numContexts_ ) * size_t( windowSize_ ), 0u );
		windowCounts_.assign( size_t( numContexts_ ) * size_t( numTactics_ ), 0u );
		scratchEligibleMask_.assign( numTactics_, 1u );
		scratchScores_.assign( numTactics_, 0.0f );
	}

	// Selects a tactical doctrine for `contextId` using Hybrid Beta-Bernoulli + Gaussian
	// Thompson Sampling with strict Anti-Frustration & Counter-Dominance Guardrails (0 allocs!).
	[[nodiscard]] TacticSelectionDecision selectTactic( uint32_t contextId ) noexcept {
		const uint32_t ctx = ( contextId < numContexts_ ) ? contextId : 0u;
		const size_t armBase = size_t( ctx ) * size_t( numTactics_ );
		const ContextWindowMeta& wm = windowMeta_[ctx];

		// 1. Sample Thompson scores for every arm & locate top posterior arm.
		uint32_t topPosteriorArm = 0u;
		float topPosteriorMean = -1.0f;
		for ( uint32_t a = 0u; a < numTactics_; ++a ) {
			const BanditArmPosterior& arm = arms_[armBase + a];
			const float sBeta = rng_.nextBeta( arm.alpha, arm.beta );
			const float stdDev = 1.0f / std::sqrt( std::max( arm.gaussPrecision, 1e-4f ) );
			const float sGauss = std::clamp( arm.gaussMean + float( rng_.nextNormal() ) * stdDev, 0.0f, 1.0f );
			const float score = cfg_.thompsonBetaWeight * sBeta + ( 1.0f - cfg_.thompsonBetaWeight ) * sGauss;
			scratchScores_[a] = score;
			const float postMean =
				cfg_.thompsonBetaWeight * arm.betaMean() + ( 1.0f - cfg_.thompsonBetaWeight ) * arm.gaussMean;
			if ( postMean > topPosteriorMean ) {
				topPosteriorMean = postMean;
				topPosteriorArm = a;
			}
			scratchEligibleMask_[a] = 1u;
		}

		// 2. Enforce exact sliding-window Counter-Dominance Ceiling!
		bool anyClamped = false;
		uint32_t eligibleCount = numTactics_;
		if ( wm.filled >= cfg_.minWindowForDominanceClamp ) {
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				if ( projectedWindowShare( ctx, a ) > cfg_.maxCounterDominance + 1e-6f ) {
					scratchEligibleMask_[a] = 0u;
					anyClamped = true;
					--eligibleCount;
				}
			}
		}
		// Safety fallback if rounding clamped every arm: unlock the least-used arm.
		if ( eligibleCount == 0u ) {
			uint32_t leastArm = 0u;
			uint32_t leastCnt = UINT32_MAX;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				const uint32_t cnt = windowCounts_[armBase + a];
				if ( cnt < leastCnt ) {
					leastCnt = cnt;
					leastArm = a;
				}
			}
			scratchEligibleMask_[leastArm] = 1u;
			eligibleCount = 1u;
		}

		// 3. Anti-Frustration Mercy Relief (when player suffered >= loss-streak defeats)
		bool mercyTriggered = false;
		if ( playerLossStreak_ >= cfg_.antiFrustrationLossStreak && eligibleCount > 1u &&
			 scratchEligibleMask_[topPosteriorArm] != 0u ) {
			if ( float( rng_.nextOpen01() ) < cfg_.antiFrustrationMercyExploreProb ) {
				scratchEligibleMask_[topPosteriorArm] = 0u;
				--eligibleCount;
				mercyTriggered = true;
			}
		}

		// 4. Exploration Floor (min_exploration_epsilon)
		bool explored = false;
		uint32_t chosen = 0u;
		if ( float( rng_.nextOpen01() ) < cfg_.minExplorationEpsilon && eligibleCount > 1u ) {
			explored = true;
			const uint32_t pick = uint32_t( rng_.nextU64() % uint64_t( eligibleCount ) );
			uint32_t seen = 0u;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				if ( scratchEligibleMask_[a] != 0u ) {
					if ( seen == pick ) {
						chosen = a;
						break;
					}
					++seen;
				}
			}
		} else {
			// Pick highest Thompson-sampled eligible arm
			float bestScore = -1e30f;
			uint32_t unconstrainedBest = 0u;
			float unconstrainedScore = -1e30f;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				if ( scratchScores_[a] > unconstrainedScore ) {
					unconstrainedScore = scratchScores_[a];
					unconstrainedBest = a;
				}
				if ( scratchEligibleMask_[a] != 0u && scratchScores_[a] > bestScore ) {
					bestScore = scratchScores_[a];
					chosen = a;
				}
			}
			anyClamped = anyClamped && ( unconstrainedBest != chosen );
		}

		const float domBefore = currentWindowShare( ctx, chosen );
		pushWindowSelection( ctx, chosen );

		const BanditArmPosterior& chosenArm = arms_[armBase + chosen];
		TacticSelectionDecision dec{};
		dec.contextId = ctx;
		dec.tacticId = chosen;
		dec.sampledScore = scratchScores_[chosen];
		dec.posteriorMean = cfg_.thompsonBetaWeight * chosenArm.betaMean() +
							( 1.0f - cfg_.thompsonBetaWeight ) * chosenArm.gaussMean;
		dec.windowDominanceBefore = domBefore;
		dec.wasExploration = explored;
		dec.wasDominanceClamped = anyClamped;
		dec.wasAntiFrustrationMercy = mercyTriggered;
		return dec;
	}

	// Contextual-feature blended selection across multiple weighted contexts (e.g. 0.7*Stealth +
	// 0.3*NightRain).
	[[nodiscard]] TacticSelectionDecision
	selectTacticWeighted( std::span<const float> contextWeights ) noexcept {
		uint32_t dominantCtx = 0u;
		float bestW = -1.0f;
		float wSum = 0.0f;
		const uint32_t limit = std::min<uint32_t>( uint32_t( contextWeights.size() ), numContexts_ );
		for ( uint32_t c = 0u; c < limit; ++c ) {
			const float w = std::max( 0.0f, contextWeights[c] );
			wSum += w;
			if ( w > bestW ) {
				bestW = w;
				dominantCtx = c;
			}
		}
		if ( wSum <= 1e-6f )
			return selectTactic( 0u );

		const float invW = 1.0f / wSum;
		const ContextWindowMeta& wm = windowMeta_[dominantCtx];
		const size_t domBase = size_t( dominantCtx ) * size_t( numTactics_ );
		uint32_t eligibleCount = numTactics_;
		bool anyClamped = false;
		uint32_t topPosteriorArm = 0u;
		float topPosteriorMean = -1.0f;

		for ( uint32_t a = 0u; a < numTactics_; ++a ) {
			float blendAlpha = 0.0f;
			float blendBeta = 0.0f;
			float blendMean = 0.0f;
			float blendPrec = 0.0f;
			for ( uint32_t c = 0u; c < limit; ++c ) {
				const float w = std::max( 0.0f, contextWeights[c] ) * invW;
				if ( w <= 0.0f )
					continue;
				const BanditArmPosterior& arm = arms_[size_t( c ) * size_t( numTactics_ ) + a];
				blendAlpha += w * arm.alpha;
				blendBeta += w * arm.beta;
				blendMean += w * arm.gaussMean;
				blendPrec += w * arm.gaussPrecision;
			}
			const float sBeta = rng_.nextBeta( blendAlpha, blendBeta );
			const float sGauss =
				std::clamp( blendMean + float( rng_.nextNormal() ) / std::sqrt( std::max( blendPrec, 1e-4f ) ),
							0.0f, 1.0f );
			scratchScores_[a] = cfg_.thompsonBetaWeight * sBeta + ( 1.0f - cfg_.thompsonBetaWeight ) * sGauss;
			const float blendBetaMean = blendAlpha / std::max( blendAlpha + blendBeta, 1e-6f );
			const float postMean =
				cfg_.thompsonBetaWeight * blendBetaMean + ( 1.0f - cfg_.thompsonBetaWeight ) * blendMean;
			if ( postMean > topPosteriorMean ) {
				topPosteriorMean = postMean;
				topPosteriorArm = a;
			}
			scratchEligibleMask_[a] = 1u;
			if ( wm.filled >= cfg_.minWindowForDominanceClamp &&
				 projectedWindowShare( dominantCtx, a ) > cfg_.maxCounterDominance + 1e-6f ) {
				scratchEligibleMask_[a] = 0u;
				anyClamped = true;
				--eligibleCount;
			}
		}
		if ( eligibleCount == 0u ) {
			uint32_t leastArm = 0u;
			uint32_t leastCnt = UINT32_MAX;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				const uint32_t cnt = windowCounts_[domBase + a];
				if ( cnt < leastCnt ) {
					leastCnt = cnt;
					leastArm = a;
				}
			}
			scratchEligibleMask_[leastArm] = 1u;
			eligibleCount = 1u;
		}

		bool mercyTriggered = false;
		if ( playerLossStreak_ >= cfg_.antiFrustrationLossStreak && eligibleCount > 1u &&
			 scratchEligibleMask_[topPosteriorArm] != 0u ) {
			if ( float( rng_.nextOpen01() ) < cfg_.antiFrustrationMercyExploreProb ) {
				scratchEligibleMask_[topPosteriorArm] = 0u;
				--eligibleCount;
				mercyTriggered = true;
			}
		}

		bool explored = false;
		uint32_t chosen = 0u;
		if ( float( rng_.nextOpen01() ) < cfg_.minExplorationEpsilon && eligibleCount > 1u ) {
			explored = true;
			const uint32_t pick = uint32_t( rng_.nextU64() % uint64_t( eligibleCount ) );
			uint32_t seen = 0u;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				if ( scratchEligibleMask_[a] != 0u ) {
					if ( seen == pick ) {
						chosen = a;
						break;
					}
					++seen;
				}
			}
		} else {
			float bestScore = -1e30f;
			uint32_t unconstrainedBest = 0u;
			float unconstrainedScore = -1e30f;
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				if ( scratchScores_[a] > unconstrainedScore ) {
					unconstrainedScore = scratchScores_[a];
					unconstrainedBest = a;
				}
				if ( scratchEligibleMask_[a] != 0u && scratchScores_[a] > bestScore ) {
					bestScore = scratchScores_[a];
					chosen = a;
				}
			}
			anyClamped = anyClamped && ( unconstrainedBest != chosen );
		}

		const float domBefore = currentWindowShare( dominantCtx, chosen );
		pushWindowSelection( dominantCtx, chosen );

		const BanditArmPosterior& arm = arms_[domBase + chosen];
		return TacticSelectionDecision{
			dominantCtx,
			chosen,
			scratchScores_[chosen],
			cfg_.thompsonBetaWeight * arm.betaMean() + ( 1.0f - cfg_.thompsonBetaWeight ) * arm.gaussMean,
			domBefore,
			explored,
			anyClamped,
			mercyTriggered,
		};
	}

	// Records encounter outcome for `(contextId, tacticId)`:
	//   - Applies sliding-window recency decay (`recencyDecayGamma`) across context `c`
	//     so the posterior smoothly adapts whenever the player switches build/playstyle!
	//   - Performs exact conjugate Beta-Bernoulli + Normal-Normal posterior update.
	//   - Updates player loss-streak counter for Anti-Frustration Mercy Guardrail.
	void recordOutcome( uint32_t contextId, uint32_t tacticId, float tacticalEffectiveness01,
						bool playerDefeated = false ) noexcept {
		if ( contextId >= numContexts_ || tacticId >= numTactics_ || !std::isfinite( tacticalEffectiveness01 ) )
			return;

		++totalEncounters_;
		if ( playerDefeated )
			++playerLossStreak_;
		else
			playerLossStreak_ = 0u;

		const float r = std::clamp( tacticalEffectiveness01, 0.0f, 1.0f );
		const float gamma = std::clamp( cfg_.recencyDecayGamma, 0.0f, 1.0f );
		const size_t armBase = size_t( contextId ) * size_t( numTactics_ );
		const float priorWeighted = cfg_.priorGaussPrecision * cfg_.priorGaussMean;

		// 1. Discounted Thompson Sampling recency decay toward neutral prior across context arms.
		if ( gamma < 1.0f ) {
			for ( uint32_t a = 0u; a < numTactics_; ++a ) {
				BanditArmPosterior& arm = arms_[armBase + a];
				arm.alpha = cfg_.priorAlpha + gamma * ( arm.alpha - cfg_.priorAlpha );
				arm.beta = cfg_.priorBeta + gamma * ( arm.beta - cfg_.priorBeta );
				const float excessPrec = std::max( 0.0f, arm.gaussPrecision - cfg_.priorGaussPrecision );
				const float decayedExcessPrec = gamma * excessPrec;
				const float nextPrec = cfg_.priorGaussPrecision + decayedExcessPrec;
				if ( decayedExcessPrec <= 1e-6f ) {
					arm.gaussMean = cfg_.priorGaussMean;
					arm.gaussPrecision = cfg_.priorGaussPrecision;
				} else {
					const float obsWeighted = arm.gaussPrecision * arm.gaussMean - priorWeighted;
					arm.gaussMean =
						std::clamp( ( priorWeighted + gamma * obsWeighted ) / nextPrec, 0.0f, 1.0f );
					arm.gaussPrecision = nextPrec;
				}
				arm.effectivePulls *= gamma;
			}
		}

		// 2. Conjugate posterior update on selected arm.
		BanditArmPosterior& chosen = arms_[armBase + tacticId];
		chosen.alpha += r;
		chosen.beta += ( 1.0f - r );
		const float obsPrec = 1.0f / std::max( cfg_.observationNoiseVariance, 1e-4f );
		const float newPrec = chosen.gaussPrecision + obsPrec;
		chosen.gaussMean = ( chosen.gaussPrecision * chosen.gaussMean + obsPrec * r ) / newPrec;
		chosen.gaussPrecision = newPrec;
		chosen.effectivePulls += 1.0f;
		++chosen.totalPulls;
		chosen.recentRewardEma += cfg_.rewardEmaAlpha * ( r - chosen.recentRewardEma );
		chosen.lastEncounterIndex = uint32_t( totalEncounters_ );
	}

	// ========================================================================
	// Exact Deterministic Binary Serialization for AtomicSaveJournal Persistence
	// ========================================================================
	[[nodiscard]] size_t serializedByteSize() const noexcept {
		// Header (64 B): magic(4) + ver(4) + numCtx(4) + numTac(4) + winSz(4) + lossStreak(4) +
		//                totalEnc(8) + rngState(32)
		// ContextWindowMeta: numCtx * 16 B
		// WindowHistory: numCtx * winSz * 4 B
		// Arms: numCtx * numTac * 32 B
		// Footer: CRC32 (4 B)
		return 64u + size_t( numContexts_ ) * 16u + size_t( numContexts_ ) * size_t( windowSize_ ) * 4u +
			   size_t( numContexts_ ) * size_t( numTactics_ ) * 32u + 4u;
	}

	// Zero-allocation serialize into caller-owned buffer.
	[[nodiscard]] engine::fx::Result<size_t, CampaignSerializationError>
	serializeToBuffer( std::span<uint8_t> dst ) const noexcept {
		const size_t needed = serializedByteSize();
		if ( dst.size() < needed )
			return engine::fx::Result<size_t, CampaignSerializationError>::failure(
				CampaignSerializationError::BufferTooSmall );

		size_t off = 0u;
		appendLe32( dst, off, kCampaignBanditMagic );
		appendLe32( dst, off, kCampaignBanditWireVersion );
		appendLe32( dst, off, numContexts_ );
		appendLe32( dst, off, numTactics_ );
		appendLe32( dst, off, windowSize_ );
		appendLe32( dst, off, playerLossStreak_ );
		appendLe64( dst, off, totalEncounters_ );
		for ( size_t i = 0u; i < 4u; ++i )
			appendLe64( dst, off, rng_.s[i] );

		for ( const auto& wm : windowMeta_ ) {
			appendLe32( dst, off, wm.writeCursor );
			appendLe32( dst, off, wm.filled );
			appendLe32( dst, off, wm.encountersInContext );
			appendLe32( dst, off, wm.reserved );
		}
		for ( uint32_t h : windowHistory_ )
			appendLe32( dst, off, h );

		for ( const auto& arm : arms_ ) {
			appendLeFloat( dst, off, arm.alpha );
			appendLeFloat( dst, off, arm.beta );
			appendLeFloat( dst, off, arm.gaussMean );
			appendLeFloat( dst, off, arm.gaussPrecision );
			appendLeFloat( dst, off, arm.effectivePulls );
			appendLe32( dst, off, arm.totalPulls );
			appendLeFloat( dst, off, arm.recentRewardEma );
			appendLe32( dst, off, arm.lastEncounterIndex );
		}

		const uint32_t crc = engine::core::fastCrc32( dst.subspan( 0u, off ) );
		appendLe32( dst, off, crc );
		return engine::fx::Result<size_t, CampaignSerializationError>::success( off );
	}

	[[nodiscard]] std::vector<uint8_t> serializeBinary() const {
		std::vector<uint8_t> buf( serializedByteSize(), 0u );
		(void)serializeToBuffer( buf );
		return buf;
	}

	// Strictly validates magic, version, CRC32, dimensions, and finite floats before mutating state!
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, CampaignSerializationError>
	deserializeFromBuffer( std::span<const uint8_t> src ) {
		if ( src.size() < 68u )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::Truncated );

		size_t off = 0u;
		const uint32_t magic = readLe32( src, off );
		if ( magic != kCampaignBanditMagic )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::InvalidMagic );
		const uint32_t ver = readLe32( src, off );
		if ( ver != kCampaignBanditWireVersion )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::UnsupportedVersion );

		const uint32_t nCtx = readLe32( src, off );
		const uint32_t nTac = readLe32( src, off );
		const uint32_t wSz = readLe32( src, off );
		const uint32_t lossStreak = readLe32( src, off );
		const uint64_t totEnc = readLe64( src, off );
		std::array<uint64_t, 4> rngS{};
		for ( size_t i = 0u; i < 4u; ++i )
			rngS[i] = readLe64( src, off );

		if ( nCtx == 0u || nTac < 2u || wSz < 2u )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::DimensionMismatch );

		// Overflow-safe 128-bit size check prevents crafted headers from wrapping 64-bit size_t to 68 B!
		const unsigned __int128 expected128 =
			static_cast<unsigned __int128>( 68u ) + static_cast<unsigned __int128>( nCtx ) * 16u +
			static_cast<unsigned __int128>( nCtx ) * static_cast<unsigned __int128>( wSz ) * 4u +
			static_cast<unsigned __int128>( nCtx ) * static_cast<unsigned __int128>( nTac ) * 32u;
		if ( expected128 > static_cast<unsigned __int128>( src.size() ) )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::Truncated );
		const size_t expectedSize = static_cast<size_t>( expected128 );
		if ( src.size() > expectedSize )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::TrailingBytes );

		const uint32_t actualCrc = engine::core::fastCrc32( src.subspan( 0u, expectedSize - 4u ) );
		size_t crcOff = expectedSize - 4u;
		const uint32_t storedCrc = readLe32( src, crcOff );
		if ( actualCrc != storedCrc )
			return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
				CampaignSerializationError::ChecksumMismatch );

		std::vector<ContextWindowMeta> newMeta( nCtx );
		for ( uint32_t c = 0u; c < nCtx; ++c ) {
			newMeta[c].writeCursor = readLe32( src, off );
			newMeta[c].filled = readLe32( src, off );
			newMeta[c].encountersInContext = readLe32( src, off );
			newMeta[c].reserved = readLe32( src, off );
			if ( newMeta[c].writeCursor >= wSz || newMeta[c].filled > wSz )
				return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
					CampaignSerializationError::DimensionMismatch );
		}

		std::vector<uint32_t> newHist( size_t( nCtx ) * size_t( wSz ), 0u );
		std::vector<uint32_t> newCounts( size_t( nCtx ) * size_t( nTac ), 0u );
		for ( uint32_t c = 0u; c < nCtx; ++c ) {
			const size_t hBase = size_t( c ) * size_t( wSz );
			const size_t cBase = size_t( c ) * size_t( nTac );
			for ( uint32_t k = 0u; k < wSz; ++k ) {
				const uint32_t tid = readLe32( src, off );
				if ( tid >= nTac )
					return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
						CampaignSerializationError::DimensionMismatch );
				newHist[hBase + k] = tid;
			}
			// Recompute exact active window counts from circular buffer!
			const uint32_t filled = newMeta[c].filled;
			if ( filled == wSz ) {
				for ( uint32_t k = 0u; k < wSz; ++k )
					++newCounts[cBase + newHist[hBase + k]];
			} else {
				for ( uint32_t k = 0u; k < filled; ++k )
					++newCounts[cBase + newHist[hBase + k]];
			}
		}

		std::vector<BanditArmPosterior> newArms( size_t( nCtx ) * size_t( nTac ) );
		for ( auto& arm : newArms ) {
			arm.alpha = readLeFloat( src, off );
			arm.beta = readLeFloat( src, off );
			arm.gaussMean = readLeFloat( src, off );
			arm.gaussPrecision = readLeFloat( src, off );
			arm.effectivePulls = readLeFloat( src, off );
			arm.totalPulls = readLe32( src, off );
			arm.recentRewardEma = readLeFloat( src, off );
			arm.lastEncounterIndex = readLe32( src, off );
			if ( !std::isfinite( arm.alpha ) || !std::isfinite( arm.beta ) || !std::isfinite( arm.gaussMean ) ||
				 !std::isfinite( arm.gaussPrecision ) || !std::isfinite( arm.effectivePulls ) ||
				 !std::isfinite( arm.recentRewardEma ) || arm.alpha <= 0.0f || arm.beta <= 0.0f ||
				 arm.gaussPrecision <= 0.0f ) {
				return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::failure(
					CampaignSerializationError::NonFiniteValue );
			}
		}

		// Atomic commit after 100% validation succeeds!
		numContexts_ = nCtx;
		numTactics_ = nTac;
		windowSize_ = wSz;
		totalEncounters_ = totEnc;
		playerLossStreak_ = lossStreak;
		rng_.s = rngS;
		windowMeta_ = std::move( newMeta );
		windowHistory_ = std::move( newHist );
		windowCounts_ = std::move( newCounts );
		arms_ = std::move( newArms );
		scratchEligibleMask_.assign( numTactics_, 1u );
		scratchScores_.assign( numTactics_, 0.0f );
		return engine::fx::Result<engine::fx::Unit, CampaignSerializationError>::success( engine::fx::Unit{} );
	}

	// Deterministic 64-bit state digest for exact save/restore parity verification.
	[[nodiscard]] uint64_t stateDigest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		auto mixU64 = [&]( uint64_t v ) noexcept { h = ( h ^ v ) * 1099511628211ull; };
		auto mixF = [&]( float f ) noexcept {
			if ( f == 0.0f )
				f = 0.0f;
			uint32_t bits = 0u;
			std::memcpy( &bits, &f, sizeof( bits ) );
			mixU64( bits );
		};
		mixU64( numContexts_ );
		mixU64( numTactics_ );
		mixU64( windowSize_ );
		mixU64( totalEncounters_ );
		mixU64( playerLossStreak_ );
		for ( uint64_t s : rng_.s )
			mixU64( s );
		for ( const auto& wm : windowMeta_ ) {
			mixU64( wm.writeCursor );
			mixU64( wm.filled );
			mixU64( wm.encountersInContext );
		}
		for ( uint32_t v : windowHistory_ )
			mixU64( v );
		for ( const auto& arm : arms_ ) {
			mixF( arm.alpha );
			mixF( arm.beta );
			mixF( arm.gaussMean );
			mixF( arm.gaussPrecision );
			mixF( arm.effectivePulls );
			mixU64( arm.totalPulls );
			mixF( arm.recentRewardEma );
			mixU64( arm.lastEncounterIndex );
		}
		return h;
	}

	[[nodiscard]] const BanditArmPosterior& arm( uint32_t contextId, uint32_t tacticId ) const noexcept {
		return arms_[size_t( contextId ) * size_t( numTactics_ ) + tacticId];
	}
	[[nodiscard]] float windowSelectionShare( uint32_t contextId, uint32_t tacticId ) const noexcept {
		return ( contextId < numContexts_ && tacticId < numTactics_ )
				   ? currentWindowShare( contextId, tacticId )
				   : 0.0f;
	}
	[[nodiscard]] uint32_t numContexts() const noexcept { return numContexts_; }
	[[nodiscard]] uint32_t numTactics() const noexcept { return numTactics_; }
	[[nodiscard]] uint64_t totalEncounters() const noexcept { return totalEncounters_; }
	[[nodiscard]] uint32_t playerLossStreak() const noexcept { return playerLossStreak_; }
	[[nodiscard]] const CampaignAdaptationConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( CampaignAdaptationDirector ) + arms_.capacity() * sizeof( BanditArmPosterior ) +
			   windowMeta_.capacity() * sizeof( ContextWindowMeta ) +
			   windowHistory_.capacity() * sizeof( uint32_t ) + windowCounts_.capacity() * sizeof( uint32_t ) +
			   scratchEligibleMask_.capacity() * sizeof( uint8_t ) +
			   scratchScores_.capacity() * sizeof( float );
	}
};

} // namespace engine::ai::frontier
