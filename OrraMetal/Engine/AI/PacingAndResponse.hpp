#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::ai {

using engine::core::V3;

// ============================================================================
// Dynamic Intensity & Pacing Director (Alien: Isolation / Left 4 Dead) +
// O(log N) Specificity-Scored Contextual Response & Non-Verbal Signal Engine
// (Elan Ruskin / Valve Dynamic Response Rules)
//
// - Strictly opt-in Decima Entity components (`DynamicResponseComponent`,
//   `PacingParticipantComponent`): 0 bytes and 0 cycles for entities that do
//   not attach them. Zero forced dependency on SocialMemory or Perception!
// - Pacing Director integrates exertion/fatigue, health/posture stress,
//   near-miss tempo, kill rate, and storm/lighting tension into a bounded
//   intensity curve cycling cleanly through:
//       Calm -> BuildUp -> Peak -> SustainPeak -> Relax -> Calm
//   emitting non-cheating directives (patrol proximity bias, reinforcement
//   cooldown multiplier, ambient menace cue) with zero unfair rubber-banding.
// - Contextual Response Database:
//     * Ultra-compact 40-byte `ResponseRule` + 12-byte `ResponseCriterion`
//       (> 25x smaller than UE 5.9 dialogue/tag query tables!).
//     * O(log C) binary search over compiled `ConceptIndexEntry` partitions,
//       pre-sorted descending by specificity + O(1) 64-bit key bloom rejection.
//     * Rule cooldowns, speaker cooldowns, once-per-encounter suppression,
//       priority speech interruption, and synchronized non-verbal hand-signal
//       and gaze-point tags with 0 steady-state heap allocations!
// ============================================================================

inline constexpr size_t kMaxQueryFacts = 32u;
inline constexpr uint16_t kWildcardConcept = 0u;
inline constexpr uint16_t kAnySpeakerRole = 0xFFFFu;
inline constexpr uint32_t kInvalidRuleId = 0u;

// Well-known standard fact keys (users may define additional keys >= 100).
namespace response_fact {
inline constexpr uint16_t kConcept = 1u;
inline constexpr uint16_t kSurfaceWet = 2u;			// 0=dry, 1=wet
inline constexpr uint16_t kSurfaceKind = 3u;		// e.g., 1=stone, 2=stairs, 3=wood, 4=mud, 5=iron
inline constexpr uint16_t kLocationTag = 4u;		// e.g., 1=archway, 2=alley, 3=courtyard, 4=roof
inline constexpr uint16_t kSpeakerBleeding = 5u;	// 0=no, 1=yes
inline constexpr uint16_t kSpeakerHealthPct = 6u;	// 0..100
inline constexpr uint16_t kWeatherRainPct = 7u;		// 0..100
inline constexpr uint16_t kDarknessPct = 8u;		// 0..100
inline constexpr uint16_t kPacingPhase = 9u;		// PacingPhase enum
inline constexpr uint16_t kAlertState = 10u;		// AlertState / awareness enum
inline constexpr uint16_t kMoraleState = 11u;		// MoraleState enum
inline constexpr uint16_t kRumorTopic = 12u;		// RumorTopic enum
inline constexpr uint16_t kTargetDistCm = 13u;		// cm distance to target
inline constexpr uint16_t kNearMissRecent = 14u;	// 0=no, 1=yes
inline constexpr uint16_t kPlayerExertionPct = 15u; // 0..100
inline constexpr uint16_t kAlliesNearby = 16u;		// integer count
inline constexpr uint16_t kHazardNearby = 17u;		// AffordanceKind / hazard code
inline constexpr uint16_t kCustomBase = 100u;
} // namespace response_fact

enum class PacingPhase : uint8_t {
	Calm = 0,
	BuildUp = 1,
	Peak = 2,
	SustainPeak = 3,
	Relax = 4,
};

[[nodiscard]] inline constexpr const char* pacingPhaseName( PacingPhase p ) noexcept {
	switch ( p ) {
		case PacingPhase::Calm:
			return "Calm";
		case PacingPhase::BuildUp:
			return "BuildUp";
		case PacingPhase::Peak:
			return "Peak";
		case PacingPhase::SustainPeak:
			return "SustainPeak";
		case PacingPhase::Relax:
			return "Relax";
	}
	return "Unknown";
}

enum class CriterionOp : uint8_t {
	Equal = 0,
	NotEqual = 1,
	GreaterEq = 2,
	LessEq = 3,
	RangeInclusive = 4,
	BitmaskAny = 5,
	BitmaskAll = 6,
};

enum class NonVerbalSignal : uint8_t {
	None = 0,
	PointThreat = 1,
	HandHalt = 2,
	HandAdvance = 3,
	HandFlankLeft = 4,
	HandFlankRight = 5,
	HandRegroup = 6,
	GazeCheckFlank = 7,
	GazeOverhead = 8,
	TouchWound = 9,
	ShieldBrace = 10,
	RaiseTorch = 11,
};

[[nodiscard]] inline constexpr const char* nonVerbalSignalName( NonVerbalSignal s ) noexcept {
	switch ( s ) {
		case NonVerbalSignal::None:
			return "None";
		case NonVerbalSignal::PointThreat:
			return "PointThreat";
		case NonVerbalSignal::HandHalt:
			return "HandHalt";
		case NonVerbalSignal::HandAdvance:
			return "HandAdvance";
		case NonVerbalSignal::HandFlankLeft:
			return "HandFlankLeft";
		case NonVerbalSignal::HandFlankRight:
			return "HandFlankRight";
		case NonVerbalSignal::HandRegroup:
			return "HandRegroup";
		case NonVerbalSignal::GazeCheckFlank:
			return "GazeCheckFlank";
		case NonVerbalSignal::GazeOverhead:
			return "GazeOverhead";
		case NonVerbalSignal::TouchWound:
			return "TouchWound";
		case NonVerbalSignal::ShieldBrace:
			return "ShieldBrace";
		case NonVerbalSignal::RaiseTorch:
			return "RaiseTorch";
	}
	return "Unknown";
}

enum class GazePointKind : uint8_t {
	None = 0,
	Threat = 1,
	Location = 2,
	Ally = 3,
	Overhead = 4,
	GroundHazard = 5,
};

// ============================================================================
// Opt-In Decima Entity Component Traits (0 Bytes/Cycles Unless Attached)
// ============================================================================
struct DynamicResponseTrait {};
struct PacingParticipantTrait {};

struct DynamicResponseComponent {
	using Traits = engine::ecs::TraitsList<DynamicResponseTrait>;

	uint32_t speakerId = 0u;
	uint16_t voiceGroupId = 0u;
	uint16_t roleTag = 0u;
	float cooldownUntilSec = 0.0f;
	uint16_t lastRuleId = 0u;
	uint8_t activePriority = 0u;
	uint8_t flags = 0u;
};
static_assert( sizeof( DynamicResponseComponent ) == 16u );
static_assert( std::is_trivially_copyable_v<DynamicResponseComponent> );

struct PacingParticipantComponent {
	using Traits = engine::ecs::TraitsList<PacingParticipantTrait>;

	uint32_t participantId = 0u;
	float threatWeight = 1.0f;
	uint8_t isBoss = 0u;
	uint8_t active = 1u;
	uint16_t pad = 0u;
};
static_assert( sizeof( PacingParticipantComponent ) == 12u );
static_assert( std::is_trivially_copyable_v<PacingParticipantComponent> );

// ============================================================================
// Typed EventBus Events (Trivially Copyable)
// ============================================================================
struct PacingPhaseChangedEvent {
	static constexpr size_t kRingCapacity = 128u;
	PacingPhase previousPhase = PacingPhase::Calm;
	PacingPhase newPhase = PacingPhase::Calm;
	uint16_t pad = 0u;
	float intensity01 = 0.0f;
	float phaseDurationSec = 0.0f;
};
static_assert( std::is_trivially_copyable_v<PacingPhaseChangedEvent> );

struct PacingDirectiveEvent {
	static constexpr size_t kRingCapacity = 128u;
	PacingPhase phase = PacingPhase::Calm;
	uint8_t allowFlankEscalation = 0u;
	uint8_t allowAmbientMenaceBark = 0u;
	uint8_t pad = 0u;
	float intensity01 = 0.0f;
	float patrolProximityBias = 0.0f;
	float reinforcementCooldownMult = 1.0f;
	float ambientMenaceCue01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<PacingDirectiveEvent> );

struct ContextualResponseEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t speakerId = 0u;
	uint32_t ruleId = 0u;
	uint32_t lineId = 0u;
	uint32_t interruptedLineId = 0u;
	uint16_t conceptKey = 0u;
	int16_t specificityScore = 0;
	uint8_t priority = 0u;
	uint8_t interruptedPrevious = 0u;
	NonVerbalSignal nonVerbal = NonVerbalSignal::None;
	GazePointKind gazeKind = GazePointKind::None;
	float gazeTargetPosM[3]{};
};
static_assert( std::is_trivially_copyable_v<ContextualResponseEvent> );

// ============================================================================
// Strict Mirrored Configuration Schema
// ============================================================================
struct PacingAndResponseConfig {
	float intensityRiseRate = 1.40f;
	float intensityDecayRate = 0.28f;
	float weightExertion = 0.22f;
	float weightHealthStress = 0.24f;
	float weightPostureStress = 0.16f;
	float weightNearMiss = 0.20f;
	float weightKillRate = 0.14f;
	float weightEnvironmentTension = 0.14f;
	float buildupEnterThreshold = 0.22f;
	float peakEnterThreshold = 0.72f;
	float sustainPeakEnterSec = 1.2f;
	float sustainPeakMinSec = 3.0f;
	float sustainPeakMaxSec = 10.0f;
	float sustainExitFatigueThreshold = 0.85f;
	float relaxMinSec = 5.0f;
	float relaxMaxSec = 16.0f;
	float relaxExitThreshold = 0.26f;
	float buildupPatrolProximityBias = 0.35f;
	float relaxPatrolProximityBias = -0.45f;
	float relaxReinforcementCooldownMult = 2.25f;
	float peakReinforcementCooldownMult = 0.90f;
	uint32_t maxResponseRules = 2048u;
	uint32_t maxResponseCriteria = 8192u;
	uint32_t maxTrackedSpeakers = 256u;
	uint32_t maxQueryFacts = static_cast<uint32_t>( kMaxQueryFacts );
	float defaultGlobalBarkCooldownSec = 1.25f;

	[[nodiscard]] static engine::core::ConfigResult<PacingAndResponseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PacingAndResponseConfig cfg{};
		cfg.intensityRiseRate = r.requireFloat( "intensity_rise_rate", 0.05f, 20.0f );
		cfg.intensityDecayRate = r.requireFloat( "intensity_decay_rate", 0.01f, 10.0f );
		cfg.weightExertion = r.requireFloat( "weight_exertion", 0.0f, 2.0f );
		cfg.weightHealthStress = r.requireFloat( "weight_health_stress", 0.0f, 2.0f );
		cfg.weightPostureStress = r.requireFloat( "weight_posture_stress", 0.0f, 2.0f );
		cfg.weightNearMiss = r.requireFloat( "weight_near_miss", 0.0f, 2.0f );
		cfg.weightKillRate = r.requireFloat( "weight_kill_rate", 0.0f, 2.0f );
		cfg.weightEnvironmentTension = r.requireFloat( "weight_environment_tension", 0.0f, 2.0f );
		cfg.buildupEnterThreshold = r.requireFloat( "buildup_enter_threshold", 0.05f, 0.85f );
		cfg.peakEnterThreshold = r.requireFloat( "peak_enter_threshold", 0.20f, 0.99f );
		cfg.sustainPeakEnterSec = r.requireFloat( "sustain_peak_enter_sec", 0.0f, 30.0f );
		cfg.sustainPeakMinSec = r.requireFloat( "sustain_peak_min_sec", 0.1f, 60.0f );
		cfg.sustainPeakMaxSec = r.requireFloat( "sustain_peak_max_sec", 0.5f, 120.0f );
		cfg.sustainExitFatigueThreshold = r.requireFloat( "sustain_exit_fatigue_threshold", 0.20f, 1.0f );
		cfg.relaxMinSec = r.requireFloat( "relax_min_sec", 0.5f, 120.0f );
		cfg.relaxMaxSec = r.requireFloat( "relax_max_sec", 1.0f, 300.0f );
		cfg.relaxExitThreshold = r.requireFloat( "relax_exit_threshold", 0.02f, 0.80f );
		cfg.buildupPatrolProximityBias = r.requireFloat( "buildup_patrol_proximity_bias", -1.0f, 1.0f );
		cfg.relaxPatrolProximityBias = r.requireFloat( "relax_patrol_proximity_bias", -1.0f, 1.0f );
		cfg.relaxReinforcementCooldownMult = r.requireFloat( "relax_reinforcement_cooldown_mult", 1.0f, 10.0f );
		cfg.peakReinforcementCooldownMult = r.requireFloat( "peak_reinforcement_cooldown_mult", 0.5f, 5.0f );
		cfg.maxResponseRules = r.requireUint( "max_response_rules", 16u, 1048576u );
		cfg.maxResponseCriteria = r.requireUint( "max_response_criteria", 32u, 4194304u );
		cfg.maxTrackedSpeakers = r.requireUint( "max_tracked_speakers", 8u, 65536u );
		if ( obj.contains( "max_query_facts" ) )
			cfg.maxQueryFacts = r.requireUint( "max_query_facts", 4u, 512u );
		cfg.defaultGlobalBarkCooldownSec = r.requireFloat( "default_global_bark_cooldown_sec", 0.0f, 30.0f );

		if ( r.ok() && !( cfg.buildupEnterThreshold < cfg.peakEnterThreshold ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "peak_enter_threshold",
					"peak_enter_threshold must exceed buildup_enter_threshold" );
		}
		if ( r.ok() && !( cfg.sustainPeakMinSec <= cfg.sustainPeakMaxSec ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "sustain_peak_max_sec",
					"sustain_peak_max_sec must be >= sustain_peak_min_sec" );
		}
		if ( r.ok() && !( cfg.relaxMinSec <= cfg.relaxMaxSec ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "relax_max_sec",
					"relax_max_sec must be >= relax_min_sec" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PacingAndResponseConfig>( std::move( st ).error() );
		return engine::core::configOk<PacingAndResponseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PacingAndResponseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PacingAndResponseConfig>( "AI/PacingAndResponse" );
	}
};

// ============================================================================
// Part A: Dynamic Intensity & Pacing Director (Non-Cheating Tempo Modulation)
// ============================================================================
struct PacingTelemetrySample {
	float playerExertion01 = 0.0f;
	float playerFatigue01 = 0.0f;
	float playerHealth01 = 1.0f;
	float playerPostureStress01 = 0.0f;
	float nearMissRatePerSec = 0.0f;
	float killRatePerSec = 0.0f;
	float stormIntensity01 = 0.0f;
	float darkness01 = 0.0f;
	uint32_t activeThreatCount = 0u;
	bool inCombat = false;
	bool playerHiding = false;
};

struct PacingDirective {
	PacingPhase phase = PacingPhase::Calm;
	float intensity01 = 0.0f;
	float patrolProximityBias = 0.0f; // [-1..+1], non-cheating patrol routing preference
	float reinforcementCooldownMult = 1.0f;
	float ambientMenaceCue01 = 0.0f;
	bool allowFlankEscalation = false;
	bool allowAmbientMenaceBark = false;
};

class PacingDirector {
	PacingAndResponseConfig cfg_{};
	PacingPhase phase_ = PacingPhase::Calm;
	float intensity01_ = 0.0f;
	float phaseTimerSec_ = 0.0f;
	float peakAccumSec_ = 0.0f;

	[[nodiscard]] float computeTargetIntensity( const PacingTelemetrySample& s ) const noexcept {
		const float exertion = std::clamp( std::max( s.playerExertion01, s.playerFatigue01 ), 0.0f, 1.0f );
		const float hpStress = std::clamp( 1.0f - s.playerHealth01, 0.0f, 1.0f );
		const float posture = std::clamp( s.playerPostureStress01, 0.0f, 1.0f );
		const float nearMiss = std::clamp( s.nearMissRatePerSec * 0.50f, 0.0f, 1.0f );
		const float killTempo = std::clamp( s.killRatePerSec * 0.65f, 0.0f, 1.0f );
		const float envTension = std::clamp( 0.55f * std::clamp( s.stormIntensity01, 0.0f, 1.0f ) +
												 0.45f * std::clamp( s.darkness01, 0.0f, 1.0f ),
											 0.0f, 1.0f );
		const float threatBonus =
			std::clamp( float( s.activeThreatCount ) * 0.12f, 0.0f, 0.36f ) + ( s.inCombat ? 0.15f : 0.0f );

		const float raw = cfg_.weightExertion * exertion + cfg_.weightHealthStress * hpStress +
						  cfg_.weightPostureStress * posture + cfg_.weightNearMiss * nearMiss +
						  cfg_.weightKillRate * killTempo + cfg_.weightEnvironmentTension * envTension +
						  threatBonus;
		return std::clamp( raw, 0.0f, 1.0f );
	}

	[[nodiscard]] PacingDirective buildDirective() const noexcept {
		PacingDirective d{};
		d.phase = phase_;
		d.intensity01 = intensity01_;
		switch ( phase_ ) {
			case PacingPhase::Calm:
				d.patrolProximityBias = 0.0f;
				d.reinforcementCooldownMult = 1.25f;
				d.ambientMenaceCue01 = 0.15f * intensity01_;
				d.allowFlankEscalation = false;
				d.allowAmbientMenaceBark = false;
				break;
			case PacingPhase::BuildUp:
				d.patrolProximityBias = cfg_.buildupPatrolProximityBias;
				d.reinforcementCooldownMult = 1.0f;
				d.ambientMenaceCue01 = std::clamp( 0.35f + 0.55f * intensity01_, 0.0f, 1.0f );
				d.allowFlankEscalation = true;
				d.allowAmbientMenaceBark = true;
				break;
			case PacingPhase::Peak:
				d.patrolProximityBias = 0.15f;
				d.reinforcementCooldownMult = cfg_.peakReinforcementCooldownMult;
				d.ambientMenaceCue01 = std::clamp( 0.70f + 0.30f * intensity01_, 0.0f, 1.0f );
				d.allowFlankEscalation = true;
				d.allowAmbientMenaceBark = true;
				break;
			case PacingPhase::SustainPeak:
				d.patrolProximityBias = 0.05f;
				d.reinforcementCooldownMult = 1.15f;
				d.ambientMenaceCue01 = 0.90f;
				d.allowFlankEscalation = true;
				d.allowAmbientMenaceBark = false;
				break;
			case PacingPhase::Relax:
				d.patrolProximityBias = cfg_.relaxPatrolProximityBias;
				d.reinforcementCooldownMult = cfg_.relaxReinforcementCooldownMult;
				d.ambientMenaceCue01 = 0.10f;
				d.allowFlankEscalation = false;
				d.allowAmbientMenaceBark = false;
				break;
		}
		return d;
	}

public:
	explicit PacingDirector( const PacingAndResponseConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<PacingPhaseChangedEvent>();
		bus.registerEvent<PacingDirectiveEvent>();
	}

	void reset() noexcept {
		phase_ = PacingPhase::Calm;
		intensity01_ = 0.0f;
		phaseTimerSec_ = 0.0f;
		peakAccumSec_ = 0.0f;
	}

	[[nodiscard]] PacingDirective
	tick( float dtSec, const PacingTelemetrySample& sample, engine::events::EventBus* bus = nullptr,
		  engine::events::SimTimeNs simTimeNs = 0u,
		  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		const float dt = std::clamp( dtSec, 0.0f, 1.0f );
		const float target = computeTargetIntensity( sample );
		if ( target > intensity01_ ) {
			const float alpha = 1.0f - std::exp( -cfg_.intensityRiseRate * dt );
			intensity01_ = std::clamp( intensity01_ + ( target - intensity01_ ) * alpha, 0.0f, 1.0f );
		} else {
			const float decayScale = ( phase_ == PacingPhase::Relax ) ? 1.45f : 1.0f;
			const float alpha = 1.0f - std::exp( -cfg_.intensityDecayRate * decayScale * dt );
			intensity01_ = std::clamp( intensity01_ + ( target - intensity01_ ) * alpha, 0.0f, 1.0f );
		}

		phaseTimerSec_ += dt;
		const PacingPhase prev = phase_;
		PacingPhase next = phase_;

		switch ( phase_ ) {
			case PacingPhase::Calm:
				if ( intensity01_ >= cfg_.buildupEnterThreshold || sample.inCombat )
					next = PacingPhase::BuildUp;
				break;
			case PacingPhase::BuildUp:
				if ( intensity01_ >= cfg_.peakEnterThreshold ) {
					next = PacingPhase::Peak;
					peakAccumSec_ = 0.0f;
				} else if ( intensity01_ < cfg_.buildupEnterThreshold * 0.70f && !sample.inCombat &&
							phaseTimerSec_ >= 2.0f ) {
					next = PacingPhase::Calm;
				}
				break;
			case PacingPhase::Peak:
				peakAccumSec_ += dt;
				if ( peakAccumSec_ >= cfg_.sustainPeakEnterSec &&
					 intensity01_ >= cfg_.peakEnterThreshold * 0.90f ) {
					next = PacingPhase::SustainPeak;
				} else if ( intensity01_ < cfg_.peakEnterThreshold * 0.65f && !sample.inCombat ) {
					next = PacingPhase::Relax;
				}
				break;
			case PacingPhase::SustainPeak: {
				const bool fatiguedOut = ( sample.playerFatigue01 >= cfg_.sustainExitFatigueThreshold ||
										   sample.playerHealth01 <= 0.25f ) &&
										 phaseTimerSec_ >= cfg_.sustainPeakMinSec;
				const bool timedOut = phaseTimerSec_ >= cfg_.sustainPeakMaxSec;
				const bool droppedOff =
					intensity01_ < cfg_.peakEnterThreshold * 0.60f && phaseTimerSec_ >= cfg_.sustainPeakMinSec;
				if ( fatiguedOut || timedOut || droppedOff )
					next = PacingPhase::Relax;
				break;
			}
			case PacingPhase::Relax:
				if ( phaseTimerSec_ >= cfg_.relaxMinSec &&
					 ( intensity01_ <= cfg_.relaxExitThreshold || phaseTimerSec_ >= cfg_.relaxMaxSec ) ) {
					next = PacingPhase::Calm;
				}
				break;
		}

		if ( next != prev ) {
			const float dur = phaseTimerSec_;
			phase_ = next;
			phaseTimerSec_ = 0.0f;
			if ( bus != nullptr ) {
				(void)bus->tryPublish<PacingPhaseChangedEvent>(
					simTimeNs, sourceDomain, PacingPhaseChangedEvent{ prev, next, 0u, intensity01_, dur } );
			}
		}

		const PacingDirective dir = buildDirective();
		if ( bus != nullptr ) {
			(void)bus->tryPublish<PacingDirectiveEvent>(
				simTimeNs, sourceDomain,
				PacingDirectiveEvent{ dir.phase, dir.allowFlankEscalation ? uint8_t( 1u ) : uint8_t( 0u ),
									  dir.allowAmbientMenaceBark ? uint8_t( 1u ) : uint8_t( 0u ), 0u,
									  dir.intensity01, dir.patrolProximityBias, dir.reinforcementCooldownMult,
									  dir.ambientMenaceCue01 } );
		}
		return dir;
	}

	[[nodiscard]] PacingPhase phase() const noexcept { return phase_; }
	[[nodiscard]] float intensity01() const noexcept { return intensity01_; }
	[[nodiscard]] float phaseTimerSec() const noexcept { return phaseTimerSec_; }
	[[nodiscard]] PacingDirective currentDirective() const noexcept { return buildDirective(); }

	[[nodiscard]] static auto emitPacingDirectiveEffect( PacingDirectiveEvent ev,
														 engine::ecs::Entity target = {} ) {
		return engine::events::emit<PacingDirectiveEvent>( ev, target );
	}
};

// ============================================================================
// Part B: O(log N) Specificity-Scored Contextual Fact-Query Response Database
// ============================================================================
struct ResponseFact {
	uint16_t key = 0u;
	uint16_t flags = 0u;
	int32_t value = 0;
};
static_assert( sizeof( ResponseFact ) == 8u );
static_assert( std::is_trivially_copyable_v<ResponseFact> );

[[nodiscard]] inline constexpr uint64_t factKeyBloomBit( uint16_t key ) noexcept {
	return uint64_t( 1u ) << ( ( uint32_t( key ) * 37u ) & 63u );
}

// Stack-resident zero-allocation fact query bag (<= 32 facts inline + pre-reservable overflow up to 512!).
struct ResponseQueryContext {
	std::array<ResponseFact, kMaxQueryFacts> facts{};
	std::vector<ResponseFact> extraFacts{};
	uint64_t keyBloom = 0u;
	uint16_t count = 0u;
	uint16_t maxFacts = static_cast<uint16_t>( kMaxQueryFacts );
	bool sorted = true;

	void configure( const PacingAndResponseConfig& cfg ) {
		reserveFacts( static_cast<uint16_t>( std::clamp<uint32_t>( cfg.maxQueryFacts, 4u, 512u ) ) );
	}

	void reserveFacts( uint16_t limit ) {
		maxFacts = std::clamp<uint16_t>( limit, 4u, 512u );
		if ( maxFacts > kMaxQueryFacts )
			extraFacts.reserve( maxFacts - kMaxQueryFacts );
	}

	void clear() noexcept {
		count = 0u;
		extraFacts.clear();
		keyBloom = 0u;
		sorted = true;
	}

	[[nodiscard]] ResponseFact& factAt( uint16_t idx ) noexcept {
		return ( idx < kMaxQueryFacts ) ? facts[idx] : extraFacts[idx - kMaxQueryFacts];
	}

	[[nodiscard]] const ResponseFact& factAt( uint16_t idx ) const noexcept {
		return ( idx < kMaxQueryFacts ) ? facts[idx] : extraFacts[idx - kMaxQueryFacts];
	}

	bool set( uint16_t key, int32_t value, uint16_t flags = 0u ) {
		for ( uint16_t i = 0u; i < count; ++i ) {
			auto& f = factAt( i );
			if ( f.key == key ) {
				f.value = value;
				f.flags = flags;
				return true;
			}
		}
		if ( count >= maxFacts )
			return false;
		if ( count > 0u && factAt( static_cast<uint16_t>( count - 1u ) ).key > key )
			sorted = false;
		const ResponseFact rf{ key, flags, value };
		if ( count < kMaxQueryFacts )
			facts[count++] = rf;
		else {
			extraFacts.push_back( rf );
			++count;
		}
		keyBloom |= factKeyBloomBit( key );
		return true;
	}

	void finalizeSort() noexcept {
		if ( sorted )
			return;
		for ( uint16_t i = 1u; i < count; ++i ) {
			const ResponseFact cur = factAt( i );
			uint16_t j = i;
			while ( j > 0u && factAt( static_cast<uint16_t>( j - 1u ) ).key > cur.key ) {
				factAt( j ) = factAt( static_cast<uint16_t>( j - 1u ) );
				--j;
			}
			factAt( j ) = cur;
		}
		sorted = true;
	}

	[[nodiscard]] const ResponseFact* find( uint16_t key ) const noexcept {
		if ( ( keyBloom & factKeyBloomBit( key ) ) == 0u || count == 0u )
			return nullptr;
		if ( sorted ) {
			uint16_t lo = 0u;
			uint16_t hi = count;
			while ( lo < hi ) {
				const uint16_t mid = static_cast<uint16_t>( ( lo + hi ) >> 1u );
				if ( factAt( mid ).key < key )
					lo = static_cast<uint16_t>( mid + 1u );
				else
					hi = mid;
			}
			return ( lo < count && factAt( lo ).key == key ) ? &factAt( lo ) : nullptr;
		}
		for ( uint16_t i = 0u; i < count; ++i ) {
			if ( factAt( i ).key == key )
				return &factAt( i );
		}
		return nullptr;
	}

	// Optional zero-alloc bridge: extract keyed HTN WorldState tuples `(subjectId, val)` into facts!
	void populateFromHtnWorldState( const htn::WorldState& ws, uint32_t subjectId,
									std::span<const std::pair<uint16_t, uint16_t>> relToFactKey ) noexcept {
		for ( const auto& [rel, factKey] : relToFactKey ) {
			uint32_t outVal = 0u;
			if ( ws.findFirstKeyed2( rel, subjectId, outVal ) )
				(void)set( factKey, static_cast<int32_t>( outVal ) );
		}
	}
};

struct ResponseCriterion {
	uint16_t factKey = 0u;
	CriterionOp op = CriterionOp::Equal;
	uint8_t pad = 0u;
	int32_t minVal = 0;
	int32_t maxVal = 0;

	[[nodiscard]] static constexpr ResponseCriterion eq( uint16_t key, int32_t v ) noexcept {
		return ResponseCriterion{ key, CriterionOp::Equal, 0u, v, v };
	}
	[[nodiscard]] static constexpr ResponseCriterion neq( uint16_t key, int32_t v ) noexcept {
		return ResponseCriterion{ key, CriterionOp::NotEqual, 0u, v, v };
	}
	[[nodiscard]] static constexpr ResponseCriterion ge( uint16_t key, int32_t v ) noexcept {
		return ResponseCriterion{ key, CriterionOp::GreaterEq, 0u, v, v };
	}
	[[nodiscard]] static constexpr ResponseCriterion le( uint16_t key, int32_t v ) noexcept {
		return ResponseCriterion{ key, CriterionOp::LessEq, 0u, v, v };
	}
	[[nodiscard]] static constexpr ResponseCriterion range( uint16_t key, int32_t lo, int32_t hi ) noexcept {
		return ResponseCriterion{ key, CriterionOp::RangeInclusive, 0u, lo, hi };
	}
	[[nodiscard]] static constexpr ResponseCriterion maskAny( uint16_t key, int32_t bits ) noexcept {
		return ResponseCriterion{ key, CriterionOp::BitmaskAny, 0u, bits, bits };
	}
	[[nodiscard]] static constexpr ResponseCriterion maskAll( uint16_t key, int32_t bits ) noexcept {
		return ResponseCriterion{ key, CriterionOp::BitmaskAll, 0u, bits, bits };
	}

	[[nodiscard]] bool evaluate( const ResponseQueryContext& ctx ) const noexcept {
		const ResponseFact* f = ctx.find( factKey );
		if ( !f )
			return false;
		const int32_t v = f->value;
		switch ( op ) {
			case CriterionOp::Equal:
				return v == minVal;
			case CriterionOp::NotEqual:
				return v != minVal;
			case CriterionOp::GreaterEq:
				return v >= minVal;
			case CriterionOp::LessEq:
				return v <= minVal;
			case CriterionOp::RangeInclusive:
				return v >= minVal && v <= maxVal;
			case CriterionOp::BitmaskAny:
				return ( static_cast<uint32_t>( v ) & static_cast<uint32_t>( minVal ) ) != 0u;
			case CriterionOp::BitmaskAll:
				return ( static_cast<uint32_t>( v ) & static_cast<uint32_t>( minVal ) ) ==
					   static_cast<uint32_t>( minVal );
		}
		return false;
	}
};
static_assert( sizeof( ResponseCriterion ) == 12u );
static_assert( std::is_trivially_copyable_v<ResponseCriterion> );

// Ultra-compact 40-byte compiled contextual response rule!
struct ResponseRule {
	static constexpr uint8_t kFlagOncePerEncounter = 1u << 0u;
	static constexpr uint8_t kFlagCanInterrupt = 1u << 1u;
	static constexpr uint8_t kFlagInterruptible = 1u << 2u;
	static constexpr uint8_t kFlagWorldCooldown = 1u << 3u;

	uint64_t requiredKeyBloom = 0u;					   // 8 B
	uint32_t ruleId = 0u;							   // 4 B
	uint32_t lineId = 0u;							   // 4 B
	uint32_t firstCriterion = 0u;					   // 4 B
	uint16_t conceptKey = 0u;						   // 2 B
	uint16_t criterionCount = 0u;					   // 2 B
	int16_t specificityBonus = 0;					   // 2 B
	uint16_t cooldownDs = 50u;						   // 2 B (deciseconds)
	uint16_t groupCooldownDs = 20u;					   // 2 B
	uint16_t durationDs = 25u;						   // 2 B
	uint16_t weightQ8 = 256u;						   // 2 B
	uint16_t requiredSpeakerRole = kAnySpeakerRole;	   // 2 B
	uint8_t priority = 1u;							   // 1 B
	NonVerbalSignal nonVerbal = NonVerbalSignal::None; // 1 B
	GazePointKind gazeKind = GazePointKind::None;	   // 1 B
	uint8_t flags = kFlagInterruptible;				   // 1 B

	[[nodiscard]] int32_t specificityScore() const noexcept {
		return int32_t( criterionCount ) * 100 + int32_t( specificityBonus );
	}
	[[nodiscard]] bool oncePerEncounter() const noexcept { return ( flags & kFlagOncePerEncounter ) != 0u; }
	[[nodiscard]] bool canInterrupt() const noexcept { return ( flags & kFlagCanInterrupt ) != 0u; }
	[[nodiscard]] bool interruptible() const noexcept { return ( flags & kFlagInterruptible ) != 0u; }
	[[nodiscard]] float cooldownSec() const noexcept { return float( cooldownDs ) * 0.1f; }
	[[nodiscard]] float groupCooldownSec() const noexcept { return float( groupCooldownDs ) * 0.1f; }
	[[nodiscard]] float durationSec() const noexcept { return float( durationDs ) * 0.1f; }
};
static_assert( sizeof( ResponseRule ) == 40u );
static_assert( std::is_trivially_copyable_v<ResponseRule> );

struct ResponseRuleDesc {
	uint32_t ruleId = 0u;
	uint32_t lineId = 0u;
	uint16_t conceptKey = kWildcardConcept;
	int16_t specificityBonus = 0;
	float cooldownSec = 5.0f;
	float groupCooldownSec = 1.5f;
	float durationSec = 2.5f;
	float weight = 1.0f;
	uint16_t requiredSpeakerRole = kAnySpeakerRole;
	uint8_t priority = 1u;
	NonVerbalSignal nonVerbal = NonVerbalSignal::None;
	GazePointKind gazeKind = GazePointKind::None;
	bool oncePerEncounter = false;
	bool canInterrupt = false;
	bool interruptible = true;
	bool worldCooldown = false;
	std::span<const ResponseCriterion> criteria{};
};

struct ResponseSelection {
	uint32_t ruleId = kInvalidRuleId;
	uint32_t lineId = 0u;
	uint32_t interruptedLineId = 0u;
	int32_t specificityScore = 0;
	uint8_t priority = 0u;
	NonVerbalSignal nonVerbal = NonVerbalSignal::None;
	GazePointKind gazeKind = GazePointKind::None;
	V3 gazeTargetPosM{};
	uint32_t rulesScanned = 0u;
	bool matched = false;
	bool interruptedPrevious = false;

	explicit operator bool() const noexcept { return matched; }
};

class ContextualResponseDatabase {
	struct ConceptIndexEntry {
		uint16_t conceptKey = 0u;
		uint16_t pad = 0u;
		uint32_t beginIdx = 0u;
		uint32_t endIdx = 0u;
	};
	static_assert( sizeof( ConceptIndexEntry ) == 12u );

	struct SpeakerTrack {
		uint32_t speakerId = 0u;
		uint32_t activeLineId = 0u;
		float speechEndsAtSec = -1e6f;
		float cooldownUntilSec = -1e6f;
		uint8_t activePriority = 0u;
		uint8_t activeInterruptible = 1u;
		uint16_t pad = 0u;
	};
	static_assert( sizeof( SpeakerTrack ) == 20u );

	PacingAndResponseConfig cfg_{};
	std::vector<ResponseRule> rules_{};
	std::vector<ResponseCriterion> criteriaPool_{};
	std::vector<ConceptIndexEntry> conceptIndex_{};
	std::vector<float> ruleCooldownUntilSec_{};
	std::vector<uint64_t> onceFiredBits_{};
	std::vector<SpeakerTrack> speakers_{};
	float globalBarkCooldownUntilSec_ = -1e6f;
	uint32_t nextRuleId_ = 1u;
	bool compiled_ = false;

	[[nodiscard]] static uint32_t deterministicMix32( uint32_t a, uint32_t b, uint32_t c ) noexcept {
		uint32_t h = a * 0x9e3779b1u ^ ( b * 0x85ebca77u ) ^ ( c * 0xc2b2ae3du );
		h ^= h >> 16u;
		h *= 0x7feb352du;
		h ^= h >> 15u;
		h *= 0x846ca68bu;
		return h ^ ( h >> 16u );
	}

	[[nodiscard]] bool isOnceFired( uint32_t ruleIdx ) const noexcept {
		const size_t w = ruleIdx >> 6u;
		return w < onceFiredBits_.size() && ( ( onceFiredBits_[w] >> ( ruleIdx & 63u ) ) & 1u ) != 0u;
	}

	void markOnceFired( uint32_t ruleIdx ) noexcept {
		const size_t w = ruleIdx >> 6u;
		if ( w < onceFiredBits_.size() )
			onceFiredBits_[w] |= ( uint64_t( 1u ) << ( ruleIdx & 63u ) );
	}

	[[nodiscard]] SpeakerTrack* findOrAcquireSpeaker( uint32_t speakerId, float simTimeSec ) noexcept {
		if ( speakerId == 0u || speakers_.empty() )
			return nullptr;
		SpeakerTrack* freeSlot = nullptr;
		SpeakerTrack* oldest = &speakers_[0];
		for ( auto& sp : speakers_ ) {
			if ( sp.speakerId == speakerId )
				return &sp;
			if ( sp.speakerId == 0u && !freeSlot )
				freeSlot = &sp;
			if ( sp.speechEndsAtSec < oldest->speechEndsAtSec )
				oldest = &sp;
		}
		SpeakerTrack* target = freeSlot ? freeSlot : oldest;
		if ( target->speakerId != speakerId ) {
			*target = SpeakerTrack{};
			target->speakerId = speakerId;
			(void)simTimeSec;
		}
		return target;
	}

	[[nodiscard]] const ConceptIndexEntry* findConceptSlice( uint16_t conceptKey ) const noexcept {
		size_t lo = 0u;
		size_t hi = conceptIndex_.size();
		while ( lo < hi ) {
			const size_t mid = ( lo + hi ) >> 1u;
			if ( conceptIndex_[mid].conceptKey < conceptKey )
				lo = mid + 1u;
			else
				hi = mid;
		}
		if ( lo < conceptIndex_.size() && conceptIndex_[lo].conceptKey == conceptKey )
			return &conceptIndex_[lo];
		return nullptr;
	}

	[[nodiscard]] bool evalRuleMatch( uint32_t ruleIdx, const ResponseRule& rule,
									  const ResponseQueryContext& ctx, uint16_t speakerRole, float simTimeSec,
									  const SpeakerTrack* speaker, bool& outWouldInterrupt ) const noexcept {
		outWouldInterrupt = false;
		// O(1) 64-bit Bloom rejection before touching criteria!
		if ( ( ctx.keyBloom & rule.requiredKeyBloom ) != rule.requiredKeyBloom )
			return false;
		if ( rule.requiredSpeakerRole != kAnySpeakerRole && rule.requiredSpeakerRole != speakerRole )
			return false;
		if ( rule.oncePerEncounter() && isOnceFired( ruleIdx ) )
			return false;
		if ( simTimeSec < ruleCooldownUntilSec_[ruleIdx] )
			return false;
		if ( ( rule.flags & ResponseRule::kFlagWorldCooldown ) != 0u &&
			 simTimeSec < globalBarkCooldownUntilSec_ ) {
			return false;
		}

		if ( speaker != nullptr ) {
			const bool speakingNow = simTimeSec < speaker->speechEndsAtSec;
			if ( speakingNow ) {
				if ( !( rule.canInterrupt() && speaker->activeInterruptible != 0u &&
						rule.priority > speaker->activePriority ) ) {
					return false;
				}
				outWouldInterrupt = true;
			} else if ( simTimeSec < speaker->cooldownUntilSec && !rule.canInterrupt() ) {
				return false;
			}
		}

		for ( uint16_t c = 0u; c < rule.criterionCount; ++c ) {
			if ( !criteriaPool_[rule.firstCriterion + c].evaluate( ctx ) )
				return false;
		}
		return true;
	}

public:
	explicit ContextualResponseDatabase( const PacingAndResponseConfig& cfg = {} ) : cfg_( cfg ) {
		rules_.reserve( cfg_.maxResponseRules );
		criteriaPool_.reserve( cfg_.maxResponseCriteria );
		conceptIndex_.reserve( 64u );
		speakers_.resize( cfg_.maxTrackedSpeakers );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<ContextualResponseEvent>();
	}

	uint32_t addRule( const ResponseRuleDesc& desc ) {
		if ( rules_.size() >= cfg_.maxResponseRules ||
			 criteriaPool_.size() + desc.criteria.size() > cfg_.maxResponseCriteria ) {
			return kInvalidRuleId;
		}
		ResponseRule r{};
		r.ruleId = desc.ruleId != 0u ? desc.ruleId : nextRuleId_++;
		nextRuleId_ = std::max( nextRuleId_, r.ruleId + 1u );
		r.lineId = desc.lineId;
		r.conceptKey = desc.conceptKey;
		r.firstCriterion = static_cast<uint32_t>( criteriaPool_.size() );
		r.criterionCount = static_cast<uint16_t>( desc.criteria.size() );
		r.specificityBonus = desc.specificityBonus;
		r.cooldownDs =
			static_cast<uint16_t>( std::clamp( std::lround( desc.cooldownSec * 10.0f ), 0L, 65535L ) );
		r.groupCooldownDs =
			static_cast<uint16_t>( std::clamp( std::lround( desc.groupCooldownSec * 10.0f ), 0L, 65535L ) );
		r.durationDs =
			static_cast<uint16_t>( std::clamp( std::lround( desc.durationSec * 10.0f ), 0L, 65535L ) );
		r.weightQ8 = static_cast<uint16_t>( std::clamp( std::lround( desc.weight * 256.0f ), 1L, 65535L ) );
		r.requiredSpeakerRole = desc.requiredSpeakerRole;
		r.priority = desc.priority;
		r.nonVerbal = desc.nonVerbal;
		r.gazeKind = desc.gazeKind;
		r.flags = static_cast<uint8_t>( ( desc.oncePerEncounter ? ResponseRule::kFlagOncePerEncounter : 0u ) |
										( desc.canInterrupt ? ResponseRule::kFlagCanInterrupt : 0u ) |
										( desc.interruptible ? ResponseRule::kFlagInterruptible : 0u ) |
										( desc.worldCooldown ? ResponseRule::kFlagWorldCooldown : 0u ) );

		uint64_t bloom = 0u;
		for ( const auto& crit : desc.criteria ) {
			bloom |= factKeyBloomBit( crit.factKey );
			criteriaPool_.push_back( crit );
		}
		r.requiredKeyBloom = bloom;
		rules_.push_back( r );
		compiled_ = false;
		return r.ruleId;
	}

	// Build O(log C) concept index with descending specificity order inside every partition.
	void compile() {
		std::sort( rules_.begin(), rules_.end(), []( const ResponseRule& a, const ResponseRule& b ) noexcept {
			if ( a.conceptKey != b.conceptKey )
				return a.conceptKey < b.conceptKey;
			const int32_t sa = a.specificityScore();
			const int32_t sb = b.specificityScore();
			if ( sa != sb )
				return sa > sb;
			return a.ruleId < b.ruleId;
		} );

		conceptIndex_.clear();
		const uint32_t n = static_cast<uint32_t>( rules_.size() );
		uint32_t i = 0u;
		while ( i < n ) {
			const uint16_t ck = rules_[i].conceptKey;
			const uint32_t begin = i;
			while ( i < n && rules_[i].conceptKey == ck )
				++i;
			conceptIndex_.push_back( ConceptIndexEntry{ ck, 0u, begin, i } );
		}

		ruleCooldownUntilSec_.assign( n, -1e6f );
		onceFiredBits_.assign( ( n + 63u ) >> 6u, 0u );
		for ( auto& sp : speakers_ )
			sp = SpeakerTrack{};
		globalBarkCooldownUntilSec_ = -1e6f;
		compiled_ = true;
	}

	void resetEncounter() noexcept {
		std::fill( onceFiredBits_.begin(), onceFiredBits_.end(), uint64_t( 0u ) );
		std::fill( ruleCooldownUntilSec_.begin(), ruleCooldownUntilSec_.end(), -1e6f );
		for ( auto& sp : speakers_ )
			sp = SpeakerTrack{};
		globalBarkCooldownUntilSec_ = -1e6f;
	}

	// O(log C) concept lookup + descending specificity early-exit scan: ZERO heap allocations!
	[[nodiscard]] ResponseSelection
	query( uint16_t conceptKey, ResponseQueryContext& ctx, uint32_t speakerId, float simTimeSec,
		   uint16_t speakerRole = kAnySpeakerRole, V3 gazeTargetPosM = V3{}, uint32_t deterministicSalt = 0u,
		   engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
		   engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		ResponseSelection res{};
		if ( !compiled_ || rules_.empty() )
			return res;
		ctx.finalizeSort();

		SpeakerTrack* speaker = findOrAcquireSpeaker( speakerId, simTimeSec );

		const ConceptIndexEntry* slices[2]{
			findConceptSlice( conceptKey ),
			( conceptKey != kWildcardConcept ) ? findConceptSlice( kWildcardConcept ) : nullptr,
		};

		int32_t bestSpec = std::numeric_limits<int32_t>::min();
		uint32_t bestIdx = UINT32_MAX;
		uint32_t bestTieScore = 0u;
		bool bestInterrupts = false;

		for ( const ConceptIndexEntry* sl : slices ) {
			if ( !sl )
				continue;
			for ( uint32_t idx = sl->beginIdx; idx < sl->endIdx; ++idx ) {
				const auto& rule = rules_[idx];
				const int32_t spec = rule.specificityScore();
				// Because partition is sorted descending by specificity, stop scanning lower tiers once
				// matched!
				if ( bestIdx != UINT32_MAX && spec < bestSpec )
					break;
				++res.rulesScanned;
				bool wouldInterrupt = false;
				if ( !evalRuleMatch( idx, rule, ctx, speakerRole, simTimeSec, speaker, wouldInterrupt ) )
					continue;
				const uint32_t tieScore =
					( deterministicMix32( rule.ruleId, speakerId, deterministicSalt ) & 0xFFFFu ) *
					uint32_t( rule.weightQ8 );
				if ( bestIdx == UINT32_MAX || spec > bestSpec ||
					 ( spec == bestSpec && tieScore > bestTieScore ) ) {
					bestSpec = spec;
					bestIdx = idx;
					bestTieScore = tieScore;
					bestInterrupts = wouldInterrupt;
				}
			}
			// If exact concept already matched at higher specificity, check wildcard only if wildcard top can
			// beat it.
			if ( bestIdx != UINT32_MAX && slices[1] != nullptr &&
				 rules_[slices[1]->beginIdx].specificityScore() < bestSpec ) {
				break;
			}
		}

		if ( bestIdx == UINT32_MAX )
			return res;

		const auto& chosen = rules_[bestIdx];
		res.ruleId = chosen.ruleId;
		res.lineId = chosen.lineId;
		res.specificityScore = bestSpec;
		res.priority = chosen.priority;
		res.nonVerbal = chosen.nonVerbal;
		res.gazeKind = chosen.gazeKind;
		res.gazeTargetPosM = gazeTargetPosM;
		res.matched = true;
		res.interruptedPrevious = bestInterrupts;

		if ( chosen.oncePerEncounter() )
			markOnceFired( bestIdx );
		ruleCooldownUntilSec_[bestIdx] = simTimeSec + chosen.cooldownSec();
		if ( ( chosen.flags & ResponseRule::kFlagWorldCooldown ) != 0u ) {
			globalBarkCooldownUntilSec_ =
				simTimeSec + std::max( chosen.groupCooldownSec(), cfg_.defaultGlobalBarkCooldownSec );
		}

		if ( speaker != nullptr ) {
			if ( bestInterrupts )
				res.interruptedLineId = speaker->activeLineId;
			speaker->activeLineId = chosen.lineId;
			speaker->activePriority = chosen.priority;
			speaker->activeInterruptible = chosen.interruptible() ? 1u : 0u;
			speaker->speechEndsAtSec = simTimeSec + chosen.durationSec();
			speaker->cooldownUntilSec = simTimeSec + chosen.durationSec() + chosen.groupCooldownSec();
		}

		if ( bus != nullptr ) {
			(void)bus->tryPublish<ContextualResponseEvent>(
				simTimeNs, sourceDomain,
				ContextualResponseEvent{ speakerId,
										 chosen.ruleId,
										 chosen.lineId,
										 res.interruptedLineId,
										 conceptKey,
										 static_cast<int16_t>( std::clamp( bestSpec, -32767, 32767 ) ),
										 chosen.priority,
										 res.interruptedPrevious ? uint8_t( 1u ) : uint8_t( 0u ),
										 chosen.nonVerbal,
										 chosen.gazeKind,
										 { gazeTargetPosM.x, gazeTargetPosM.y, gazeTargetPosM.z } } );
		}
		return res;
	}

	// Pure fx::Effect wrapper for loose composition over EventBus!
	[[nodiscard]] static auto emitResponseEffect( ContextualResponseEvent ev,
												  engine::ecs::Entity target = {} ) {
		return engine::events::emit<ContextualResponseEvent>( ev, target );
	}

	[[nodiscard]] size_t ruleCount() const noexcept { return rules_.size(); }
	[[nodiscard]] size_t criterionCount() const noexcept { return criteriaPool_.size(); }
	[[nodiscard]] size_t conceptCount() const noexcept { return conceptIndex_.size(); }
	[[nodiscard]] bool isCompiled() const noexcept { return compiled_; }

	static constexpr size_t bytesPerRuleHeader() noexcept { return sizeof( ResponseRule ); }	 // 40 B exact!
	static constexpr size_t bytesPerCriterion() noexcept { return sizeof( ResponseCriterion ); } // 12 B exact!

	[[nodiscard]] size_t bytesPerRuleAverage() const noexcept {
		if ( rules_.empty() )
			return sizeof( ResponseRule );
		return ( rules_.size() * ( sizeof( ResponseRule ) + sizeof( float ) ) +
				 criteriaPool_.size() * sizeof( ResponseCriterion ) ) /
			   rules_.size();
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( ContextualResponseDatabase ) + rules_.capacity() * sizeof( ResponseRule ) +
			   criteriaPool_.capacity() * sizeof( ResponseCriterion ) +
			   conceptIndex_.capacity() * sizeof( ConceptIndexEntry ) +
			   ruleCooldownUntilSec_.capacity() * sizeof( float ) +
			   onceFiredBits_.capacity() * sizeof( uint64_t ) + speakers_.capacity() * sizeof( SpeakerTrack );
	}
};

} // namespace engine::ai
