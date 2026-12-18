#pragma once

// ============================================================================
// OrraMetal Frontier Character AI: Individual Fighting Signature, Readable
// Tells, Bounded Human Motor Imperfection & Mid-Duel Respect / Tilt
//
// Strictly opt-in, composable, zero-arbitrary-cap, >= 20x leaner than UE 5.9:
//   - Compact 40 B CombatStyleProfile: preferred engagement envelope (cm),
//     stance, cadence rhythm, feint/bait/riposte ratios, environmental
//     opportunism, signature combo bias, readable telegraph tell style, and
//     individual human baseline reaction latency (180-340 ms).
//   - Bounded Human Motor Imperfection: deterministic shifted log-normal
//     reaction latency strictly >= minHumanReactionMs (NEVER 0 ms robotic
//     input reading!), monotonically degraded by surprise, darkness, fatigue,
//     acute stress, cognitive load, and whiff over-commitment recovery;
//     stress-scaled aim/lead angular jitter; and probabilistic micro-hesitation
//     against opponent feints or dominant pressure.
//   - Compact 32 B DuelMomentumState: mid-duel respect & tilt tracking where
//     arrogant duelists drop flashy taunts/feints and tighten guard after
//     consecutive opponent parries, berserkers escalate tempo when wounded,
//     and timid fighters disengage when outclassed.
//   - Emits trivially copyable CombatDecisionModulation POD (0 steady-state
//     heap allocs, 84 B/fighter persistent storage < 96 B budget, 18-core
//     deterministic batch stepping 1T == 18T).
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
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
#include <type_traits>
#include <vector>

namespace engine::ai::character {

// ============================================================================
// Strictly Opt-In Decima Entity Component (0 B / 0 cycles unless attached)
// ============================================================================
struct CombatStyleQuirksTag {};

struct CombatStyleQuirksComponent {
	using Traits = engine::ecs::TraitsList<CombatStyleQuirksTag>;

	uint32_t fighterSlot = UINT32_MAX;
	uint32_t styleArchetypeId = 0u;
	uint64_t styleSeed = 0u;
};
static_assert( sizeof( CombatStyleQuirksComponent ) == 16u );
static_assert( std::is_trivially_copyable_v<CombatStyleQuirksComponent> );

// ============================================================================
// Strict Mirrored Configuration Schema (Zero Artificial Upper Ceilings)
// Mirrored at: Engine/Config/AI/Character/combat_style_and_motor_quirks_config.json
// ============================================================================
struct CombatStyleAndMotorQuirksConfig {
	uint32_t maxNpcs = 4096u;
	float minHumanReactionMs = 160.0f;
	float defaultBaseReactionMs = 235.0f;
	float reactionLogNormalSigma = 0.16f;
	float surpriseLatencyPenaltyMs = 95.0f;
	float darknessLatencyPenaltyMs = 65.0f;
	float fatigueLatencyPenaltyMs = 80.0f;
	float stressLatencyPenaltyMs = 55.0f;
	float cognitiveLoadLatencyPenaltyMs = 70.0f;
	float stressExtraLatencyScaleMs = 35.0f;
	float whiffRecoveryLatencyPenaltyMs = 90.0f;
	float whiffRecoveryDecayRate = 1.8f;
	float baseAimJitterRad = 0.012f;
	float stressAimJitterRad = 0.085f;
	float fatigueAimJitterRad = 0.045f;
	float maxAimJitterRad = 0.28f;
	uint32_t arrogantHumbleParryStreak = 2u;
	float respectGainOnParried = 0.36f;
	float respectDecayRate = 0.04f;
	float berserkerWoundTempoBoost = 0.28f;
	float timidDisengageTiltThreshold = -0.55f;
	float hesitationBaseProb = 0.06f;
	float hesitationFeintBonus = 0.42f;
	float hesitationDominanceBonus = 0.25f;
	float defaultStyleVariationRadius = 0.15f;
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerFighter = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<CombatStyleAndMotorQuirksConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CombatStyleAndMotorQuirksConfig cfg{};
		cfg.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );
		cfg.minHumanReactionMs = r.requireFloat( "min_human_reaction_ms", 80.0f, 500.0f );
		cfg.defaultBaseReactionMs = r.requireFloat( "default_base_reaction_ms", 100.0f, 600.0f );
		cfg.reactionLogNormalSigma = r.requireFloat( "reaction_log_normal_sigma", 0.01f, 0.75f );
		cfg.surpriseLatencyPenaltyMs = r.requireFloatAtLeast( "surprise_latency_penalty_ms", 0.0f );
		cfg.darknessLatencyPenaltyMs = r.requireFloatAtLeast( "darkness_latency_penalty_ms", 0.0f );
		cfg.fatigueLatencyPenaltyMs = r.requireFloatAtLeast( "fatigue_latency_penalty_ms", 0.0f );
		cfg.stressLatencyPenaltyMs = r.requireFloatAtLeast( "stress_latency_penalty_ms", 0.0f );
		cfg.cognitiveLoadLatencyPenaltyMs = r.requireFloatAtLeast( "cognitive_load_latency_penalty_ms", 0.0f );
		cfg.stressExtraLatencyScaleMs = r.requireFloatAtLeast( "stress_extra_latency_scale_ms", 0.0f );
		cfg.whiffRecoveryLatencyPenaltyMs = r.requireFloatAtLeast( "whiff_recovery_latency_penalty_ms", 0.0f );
		cfg.whiffRecoveryDecayRate = r.requireFloatAtLeast( "whiff_recovery_decay_rate", 0.05f );
		cfg.baseAimJitterRad = r.requireFloat( "base_aim_jitter_rad", 0.0f, 0.5f );
		cfg.stressAimJitterRad = r.requireFloat( "stress_aim_jitter_rad", 0.0f, 1.0f );
		cfg.fatigueAimJitterRad = r.requireFloat( "fatigue_aim_jitter_rad", 0.0f, 1.0f );
		cfg.maxAimJitterRad = r.requireFloat( "max_aim_jitter_rad", 0.01f, 1.5f );
		cfg.arrogantHumbleParryStreak = r.requireUintAtLeast( "arrogant_humble_parry_streak", 1u );
		cfg.respectGainOnParried = r.requireFloat( "respect_gain_on_parried", 0.05f, 1.0f );
		cfg.respectDecayRate = r.requireFloatAtLeast( "respect_decay_rate", 0.0f );
		cfg.berserkerWoundTempoBoost = r.requireFloat( "berserker_wound_tempo_boost", 0.0f, 1.0f );
		cfg.timidDisengageTiltThreshold = r.requireFloat( "timid_disengage_tilt_threshold", -1.0f, -0.05f );
		cfg.hesitationBaseProb = r.requireFloat( "hesitation_base_prob", 0.0f, 0.9f );
		cfg.hesitationFeintBonus = r.requireFloat( "hesitation_feint_bonus", 0.0f, 1.0f );
		cfg.hesitationDominanceBonus = r.requireFloat( "hesitation_dominance_bonus", 0.0f, 1.0f );
		cfg.defaultStyleVariationRadius = r.requireFloat( "default_style_variation_radius", 0.0f, 0.5f );
		cfg.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		cfg.ueReferenceBytesPerFighter = r.requireUintAtLeast( "ue_reference_bytes_per_fighter", 64u );

		if ( r.ok() && cfg.defaultBaseReactionMs < cfg.minHumanReactionMs ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_base_reaction_ms",
					"default_base_reaction_ms must be >= min_human_reaction_ms" );
		}
		if ( r.ok() && cfg.baseAimJitterRad > cfg.maxAimJitterRad ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "base_aim_jitter_rad",
					"base_aim_jitter_rad must be <= max_aim_jitter_rad" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CombatStyleAndMotorQuirksConfig>( std::move( st ).error() );
		return engine::core::configOk<CombatStyleAndMotorQuirksConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CombatStyleAndMotorQuirksConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CombatStyleAndMotorQuirksConfig>( "AI/Character/CombatStyleAndMotorQuirks" );
	}
};

// ============================================================================
// Stance, Cadence, Tell, Archetype & Mid-Duel Event Enums
// ============================================================================
enum class CombatStance : uint8_t {
	Orthodox = 0u,
	Southpaw = 1u,
	HighGuard = 2u,
	LowGuard = 3u,
	CounterStance = 4u,
	AggressiveBrawler = 5u,
};

enum class CadenceStyle : uint8_t {
	Metronomic = 0u,
	SyncopatedDelayed = 1u,
	BurstFlurry = 2u,
	MeasuredPatient = 3u,
};

enum class TellStyle : uint8_t {
	ShoulderHitch = 0u,
	FootShift = 1u,
	GripRegrip = 2u,
	BreathIntake = 3u,
	GlanceDrop = 4u,
};

enum class CombatStyleArchetype : uint8_t {
	DisciplinedSwordsman = 0u,
	ArrogantDuelist = 1u,
	FrenziedBerserker = 2u,
	TimidSkirmisher = 3u,
	PatientCounterFighter = 4u,
	OpportunisticBrawler = 5u,
};

enum class DuelEventKind : uint8_t {
	HitLanded = 0u,
	HitTaken = 1u,
	ParriedOpponent = 2u,
	WasParried = 3u,
	WhiffedAttack = 4u,
	OpponentFeinted = 5u,
	OpponentTaunted = 6u,
	StaminaRecovered = 7u,
};

namespace duel_flag {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kHumbled = 1u << 0u;	 // Arrogant fighter humbled by consecutive parries
inline constexpr uint8_t kEnraged = 1u << 1u;	 // Berserker escalated after taking wounds
inline constexpr uint8_t kOutclassed = 1u << 2u; // Timid fighter outclassed -> disengage bias
} // namespace duel_flag

// ============================================================================
// Compact Per-Fighter Profile (40 B) & Mid-Duel Momentum State (32 B)
// ============================================================================
struct CombatStyleProfile {
	float preferredRangeMinCm = 115.0f;
	float preferredRangeMaxCm = 205.0f;
	float feintRatio = 0.25f;				// [0..1]
	float baitRatio = 0.22f;				// [0..1]
	float ripostePreference = 0.45f;		// [0..1]
	float environmentalOpportunism = 0.30f; // [0..1] shove/push toward ledge/fire/ice
	float signatureComboBias = 0.40f;		// [0..1]
	float baseReactionMs = 235.0f;			// [180..340] human baseline visual-motor reaction
	float baseTellDurationMs = 175.0f;		// readable pre-strike telegraph duration
	CombatStance stance = CombatStance::Orthodox;
	CadenceStyle cadenceStyle = CadenceStyle::Metronomic;
	TellStyle tellStyle = TellStyle::ShoulderHitch;
	CombatStyleArchetype archetype = CombatStyleArchetype::DisciplinedSwordsman;
};
static_assert( sizeof( CombatStyleProfile ) == 40u );
static_assert( std::is_trivially_copyable_v<CombatStyleProfile> );

struct DuelMomentumState {
	float respectForOpponent = 0.15f; // [0..1]
	float tiltLevel = 0.0f;			  // [-1..+1] (-1 = rattled/timid, +1 = berserk/overcommitting)
	float whiffRecoverySec = 0.0f;	  // [0..2] residual penalty from an over-committed miss
	float comboRhythmPhase = 0.0f;	  // [0..1] cadence beat progression
	float guardAdjustment = 0.0f;	  // [-0.5..+0.5] dynamic guard tightening / loosening
	int8_t consecutiveHitsLanded = 0;
	int8_t consecutiveHitsTaken = 0;
	uint8_t consecutiveParriedByOpponent = 0u;
	uint8_t consecutiveParriesLanded = 0u;
	uint8_t consecutiveWhiffs = 0u;
	uint8_t consecutiveOpponentFeints = 0u;
	uint8_t totalHitsTaken = 0u;
	uint8_t duelFlags = duel_flag::kNone;
	uint32_t decisionCounter = 0u;
};
static_assert( sizeof( DuelMomentumState ) == 32u );
static_assert( std::is_trivially_copyable_v<DuelMomentumState> );

// ============================================================================
// Bounded Human Imperfection Input Context & Decision Modulation Output POD
// ============================================================================
struct HumanMotorImperfection {
	float surprise01 = 0.0f;
	float darkness01 = 0.0f;
	float fatigue01 = 0.0f;
	float acuteStress01 = 0.0f;
	float cognitiveLoad01 = 0.0f;
	float opponentDominance01 = 0.0f;
	float selfHealthFraction01 = 1.0f;
	float emotionFeintBias = 0.5f;
	float emotionGuardTightness = 0.5f;
	float emotionTempoScale = 1.0f;
	bool opponentFeinted = false;
	bool hazardNearOpponent = false;
};
static_assert( std::is_trivially_copyable_v<HumanMotorImperfection> );

struct CombatDecisionModulation {
	float effectiveReactionDelayMs = 235.0f; // strictly >= minHumanReactionMs (never 0 ms!)
	float telegraphTellDurationMs = 175.0f;
	float cadenceDelayOffsetMs = 0.0f;
	float aimJitterRad = 0.0f;
	float aimJitterSigmaRad = 0.012f;
	float commitDepth01 = 0.5f;
	float effectiveFeintProb = 0.25f;
	float effectiveGuardTightness = 0.5f;
	float effectiveTempoScale = 1.0f;
	TellStyle activeTellKind = TellStyle::ShoulderHitch;
	bool shouldFeint = false;
	bool shouldBait = false;
	bool shouldHesitate = false;
	bool shouldExploitHazard = false;
	bool shouldTaunt = false;
	bool shouldDisengage = false;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<CombatDecisionModulation> );

namespace combat_detail {

inline constexpr float kTwoPi = 6.2831853071795864769f;

[[nodiscard]] inline constexpr uint64_t hashStep64( uint64_t x ) noexcept {
	x += 0x9e3779b97f4a7c15ull;
	x = ( x ^ ( x >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	x = ( x ^ ( x >> 27u ) ) * 0x94d049bb133111ebull;
	return x ^ ( x >> 31u );
}

[[nodiscard]] inline float uniform01( uint64_t seed, uint64_t stream, uint32_t counter ) noexcept {
	const uint64_t h = hashStep64( seed ^ ( stream * 0xd6e8feb86659fd93ull ) ^ ( uint64_t( counter ) << 17u ) );
	return float( h & 0x00FFFFFFull ) * ( 1.0f / 16777216.0f );
}

// Deterministic bounded standard normal N(0, 1) clamped to [-2.5, +2.5].
[[nodiscard]] inline float boundedNormalZ( uint64_t seed, uint64_t stream, uint32_t counter ) noexcept {
	const float u1 = std::max( 1.0e-6f, uniform01( seed, stream, counter ) );
	const float u2 = uniform01( seed, stream ^ 0x517cc1b727220a95ull, counter + 1u );
	const float mag = std::sqrt( -2.0f * std::log( u1 ) );
	const float z = mag * std::cos( kTwoPi * u2 );
	return std::clamp( z, -2.5f, 2.5f );
}

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline CombatStyleProfile sanitizeStyle( CombatStyleProfile s ) noexcept {
	s.preferredRangeMinCm = std::clamp( s.preferredRangeMinCm, 40.0f, 500.0f );
	s.preferredRangeMaxCm = std::clamp( s.preferredRangeMaxCm, s.preferredRangeMinCm + 25.0f, 700.0f );
	s.feintRatio = clamp01( s.feintRatio );
	s.baitRatio = clamp01( s.baitRatio );
	s.ripostePreference = clamp01( s.ripostePreference );
	s.environmentalOpportunism = clamp01( s.environmentalOpportunism );
	s.signatureComboBias = clamp01( s.signatureComboBias );
	s.baseReactionMs = std::clamp( s.baseReactionMs, 180.0f, 340.0f );
	s.baseTellDurationMs = std::clamp( s.baseTellDurationMs, 95.0f, 360.0f );
	return s;
}

} // namespace combat_detail

// ============================================================================
// Archetype Builders & Deterministic Seeded Combat Style Fingerprinting
// ============================================================================
[[nodiscard]] inline constexpr CombatStyleProfile
makeArchetypeCombatStyle( CombatStyleArchetype archetype ) noexcept {
	switch ( archetype ) {
		case CombatStyleArchetype::DisciplinedSwordsman:
			return CombatStyleProfile{ 120.0f,
									   200.0f,
									   0.30f,
									   0.28f,
									   0.62f,
									   0.35f,
									   0.48f,
									   210.0f,
									   165.0f,
									   CombatStance::Orthodox,
									   CadenceStyle::MeasuredPatient,
									   TellStyle::FootShift,
									   archetype };
		case CombatStyleArchetype::ArrogantDuelist:
			return CombatStyleProfile{ 125.0f,
									   215.0f,
									   0.68f,
									   0.56f,
									   0.55f,
									   0.32f,
									   0.72f,
									   205.0f,
									   155.0f,
									   CombatStance::Southpaw,
									   CadenceStyle::SyncopatedDelayed,
									   TellStyle::GripRegrip,
									   archetype };
		case CombatStyleArchetype::FrenziedBerserker:
			return CombatStyleProfile{ 85.0f,
									   160.0f,
									   0.14f,
									   0.10f,
									   0.22f,
									   0.55f,
									   0.80f,
									   230.0f,
									   185.0f,
									   CombatStance::AggressiveBrawler,
									   CadenceStyle::BurstFlurry,
									   TellStyle::BreathIntake,
									   archetype };
		case CombatStyleArchetype::TimidSkirmisher:
			return CombatStyleProfile{ 150.0f,
									   250.0f,
									   0.22f,
									   0.42f,
									   0.35f,
									   0.48f,
									   0.25f,
									   275.0f,
									   205.0f,
									   CombatStance::LowGuard,
									   CadenceStyle::MeasuredPatient,
									   TellStyle::GlanceDrop,
									   archetype };
		case CombatStyleArchetype::PatientCounterFighter:
			return CombatStyleProfile{ 130.0f,
									   210.0f,
									   0.26f,
									   0.66f,
									   0.85f,
									   0.42f,
									   0.36f,
									   195.0f,
									   160.0f,
									   CombatStance::CounterStance,
									   CadenceStyle::SyncopatedDelayed,
									   TellStyle::ShoulderHitch,
									   archetype };
		case CombatStyleArchetype::OpportunisticBrawler:
			return CombatStyleProfile{ 90.0f,
									   175.0f,
									   0.34f,
									   0.38f,
									   0.30f,
									   0.86f,
									   0.54f,
									   245.0f,
									   190.0f,
									   CombatStance::HighGuard,
									   CadenceStyle::Metronomic,
									   TellStyle::ShoulderHitch,
									   archetype };
	}
	return CombatStyleProfile{};
}

[[nodiscard]] inline CombatStyleProfile makeSeededCombatStyle( const CombatStyleProfile& base, uint64_t npcSeed,
															   float variationRadius = 0.15f ) noexcept {
	const float r = std::clamp( variationRadius, 0.0f, 0.5f );
	auto tri = [&]( uint64_t stream ) noexcept -> float {
		return combat_detail::uniform01( npcSeed, stream, 0u ) -
			   combat_detail::uniform01( npcSeed, stream + 101u, 1u );
	};
	CombatStyleProfile out = base;
	out.preferredRangeMinCm += tri( 1u ) * 22.0f * ( r / 0.15f );
	out.preferredRangeMaxCm += tri( 2u ) * 28.0f * ( r / 0.15f );
	out.feintRatio += tri( 3u ) * r;
	out.baitRatio += tri( 4u ) * r;
	out.ripostePreference += tri( 5u ) * r;
	out.environmentalOpportunism += tri( 6u ) * r;
	out.signatureComboBias += tri( 7u ) * r;
	out.baseReactionMs += tri( 8u ) * 32.0f * ( r / 0.15f );
	out.baseTellDurationMs += tri( 9u ) * 24.0f * ( r / 0.15f );
	// Small chance to vary readable tell signature within squad.
	const uint64_t tellHash = combat_detail::hashStep64( npcSeed ^ 0x3141592653589793ull );
	if ( ( tellHash & 3u ) == 0u )
		out.tellStyle = static_cast<TellStyle>( ( tellHash >> 8u ) % 5u );
	return combat_detail::sanitizeStyle( out );
}

[[nodiscard]] inline CombatStyleProfile makeSeededCombatStyle( CombatStyleArchetype archetype, uint64_t npcSeed,
															   float variationRadius = 0.15f ) noexcept {
	return makeSeededCombatStyle( makeArchetypeCombatStyle( archetype ), npcSeed, variationRadius );
}

[[nodiscard]] inline uint64_t combatStyleFingerprint64( const CombatStyleProfile& s ) noexcept {
	uint64_t h = 14695981039346656037ull;
	auto mix = [&]( uint32_t v ) noexcept {
		h ^= uint64_t( v );
		h *= 1099511628211ull;
	};
	mix( std::bit_cast<uint32_t>( s.preferredRangeMinCm ) );
	mix( std::bit_cast<uint32_t>( s.preferredRangeMaxCm ) );
	mix( std::bit_cast<uint32_t>( s.feintRatio ) );
	mix( std::bit_cast<uint32_t>( s.baitRatio ) );
	mix( std::bit_cast<uint32_t>( s.ripostePreference ) );
	mix( std::bit_cast<uint32_t>( s.environmentalOpportunism ) );
	mix( std::bit_cast<uint32_t>( s.signatureComboBias ) );
	mix( std::bit_cast<uint32_t>( s.baseReactionMs ) );
	mix( std::bit_cast<uint32_t>( s.baseTellDurationMs ) );
	mix( uint32_t( s.stance ) | ( uint32_t( s.cadenceStyle ) << 8u ) | ( uint32_t( s.tellStyle ) << 16u ) );
	return h;
}

// ============================================================================
// Pure Functional Mid-Duel Momentum Update & Decision Modulation Kernels
// ============================================================================
namespace combat_detail {

inline void applyDuelEvent( const CombatStyleProfile& style, DuelMomentumState& m, DuelEventKind ev,
							float intensity01, const CombatStyleAndMotorQuirksConfig& cfg ) noexcept {
	const float w = clamp01( intensity01 );
	if ( w <= 0.0f )
		return;

	switch ( ev ) {
		case DuelEventKind::HitLanded:
			m.consecutiveHitsLanded = static_cast<int8_t>( std::min<int>( 120, m.consecutiveHitsLanded + 1 ) );
			m.consecutiveHitsTaken = 0;
			m.consecutiveParriedByOpponent = 0u;
			m.consecutiveWhiffs = 0u;
			m.respectForOpponent = clamp01( m.respectForOpponent - 0.08f * w );
			m.tiltLevel = std::clamp( m.tiltLevel + 0.14f * w, -1.0f, 1.0f );
			m.guardAdjustment = std::clamp( m.guardAdjustment - 0.05f * w, -0.5f, 0.5f );
			break;

		case DuelEventKind::HitTaken:
			m.consecutiveHitsTaken = static_cast<int8_t>( std::min<int>( 120, m.consecutiveHitsTaken + 1 ) );
			m.totalHitsTaken = static_cast<uint8_t>( std::min<int>( 255, int( m.totalHitsTaken ) + 1 ) );
			m.consecutiveHitsLanded = 0;
			m.respectForOpponent = clamp01( m.respectForOpponent + 0.22f * w );
			if ( style.archetype == CombatStyleArchetype::FrenziedBerserker ) {
				m.tiltLevel = std::clamp( m.tiltLevel + 0.34f * w, -1.0f, 1.0f );
				m.duelFlags |= duel_flag::kEnraged;
				m.guardAdjustment = std::clamp( m.guardAdjustment - 0.08f * w, -0.5f, 0.5f );
			} else if ( style.archetype == CombatStyleArchetype::TimidSkirmisher ) {
				m.tiltLevel = std::clamp( m.tiltLevel - 0.36f * w, -1.0f, 1.0f );
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.14f * w, -0.5f, 0.5f );
				if ( m.tiltLevel <= cfg.timidDisengageTiltThreshold )
					m.duelFlags |= duel_flag::kOutclassed;
			} else {
				m.tiltLevel = std::clamp( m.tiltLevel - 0.12f * w, -1.0f, 1.0f );
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.10f * w, -0.5f, 0.5f );
			}
			break;

		case DuelEventKind::ParriedOpponent:
			m.consecutiveParriesLanded =
				static_cast<uint8_t>( std::min<int>( 255, int( m.consecutiveParriesLanded ) + 1 ) );
			m.consecutiveParriedByOpponent = 0u;
			m.respectForOpponent = clamp01( m.respectForOpponent - 0.10f * w );
			m.tiltLevel = std::clamp( m.tiltLevel + 0.12f * w, -1.0f, 1.0f );
			break;

		case DuelEventKind::WasParried:
			m.consecutiveParriedByOpponent =
				static_cast<uint8_t>( std::min<int>( 255, int( m.consecutiveParriedByOpponent ) + 1 ) );
			m.consecutiveHitsLanded = 0;
			m.respectForOpponent = clamp01( m.respectForOpponent + cfg.respectGainOnParried * w );
			if ( style.archetype == CombatStyleArchetype::ArrogantDuelist ) {
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.22f * w, -0.5f, 0.5f );
				if ( m.consecutiveParriedByOpponent >= cfg.arrogantHumbleParryStreak ) {
					m.duelFlags |= duel_flag::kHumbled;
					m.respectForOpponent = std::max( m.respectForOpponent, 0.72f );
					m.guardAdjustment = std::max( m.guardAdjustment, 0.36f );
				}
			} else if ( style.archetype == CombatStyleArchetype::FrenziedBerserker ) {
				m.tiltLevel = std::clamp( m.tiltLevel + 0.20f * w, -1.0f, 1.0f );
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.04f * w, -0.5f, 0.5f );
			} else if ( style.archetype == CombatStyleArchetype::TimidSkirmisher ) {
				m.tiltLevel = std::clamp( m.tiltLevel - 0.32f * w, -1.0f, 1.0f );
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.18f * w, -0.5f, 0.5f );
				if ( m.tiltLevel <= cfg.timidDisengageTiltThreshold ||
					 m.consecutiveParriedByOpponent >= cfg.arrogantHumbleParryStreak ) {
					m.duelFlags |= duel_flag::kOutclassed;
				}
			} else {
				m.guardAdjustment = std::clamp( m.guardAdjustment + 0.14f * w, -0.5f, 0.5f );
			}
			break;

		case DuelEventKind::WhiffedAttack:
			m.consecutiveWhiffs = static_cast<uint8_t>( std::min<int>( 255, int( m.consecutiveWhiffs ) + 1 ) );
			// Over-commitment recovery penalty scales with archetype aggression and intensity.
			m.whiffRecoverySec =
				std::clamp( m.whiffRecoverySec + ( 0.35f + 0.35f * style.signatureComboBias ) * w, 0.0f, 2.0f );
			m.tiltLevel = std::clamp( m.tiltLevel - 0.08f * w, -1.0f, 1.0f );
			break;

		case DuelEventKind::OpponentFeinted:
			m.consecutiveOpponentFeints =
				static_cast<uint8_t>( std::min<int>( 255, int( m.consecutiveOpponentFeints ) + 1 ) );
			m.respectForOpponent = clamp01( m.respectForOpponent + 0.08f * w );
			break;

		case DuelEventKind::OpponentTaunted:
			if ( style.archetype == CombatStyleArchetype::FrenziedBerserker ||
				 style.archetype == CombatStyleArchetype::ArrogantDuelist ) {
				m.tiltLevel = std::clamp( m.tiltLevel + 0.18f * w, -1.0f, 1.0f );
			} else if ( style.archetype == CombatStyleArchetype::TimidSkirmisher ) {
				m.tiltLevel = std::clamp( m.tiltLevel - 0.18f * w, -1.0f, 1.0f );
			}
			break;

		case DuelEventKind::StaminaRecovered:
			m.whiffRecoverySec = std::max( 0.0f, m.whiffRecoverySec - 0.40f * w );
			break;
	}
}

inline void stepMomentumState( DuelMomentumState& m, float dtSec,
							   const CombatStyleAndMotorQuirksConfig& cfg ) noexcept {
	if ( dtSec <= 0.0f )
		return;
	const float whiffDecay = std::exp( -cfg.whiffRecoveryDecayRate * dtSec );
	m.whiffRecoverySec =
		( m.whiffRecoverySec * whiffDecay < 1.0e-4f ) ? 0.0f : ( m.whiffRecoverySec * whiffDecay );

	const float respectDecay = std::exp( -cfg.respectDecayRate * dtSec );
	// Humbled fighters keep elevated respect floor so they don't immediately revert to recklessness.
	const float respectFloor = ( ( m.duelFlags & duel_flag::kHumbled ) != 0u ) ? 0.45f : 0.10f;
	m.respectForOpponent = respectFloor + ( m.respectForOpponent - respectFloor ) * respectDecay;

	const float tiltDecay = std::exp( -0.06f * dtSec );
	m.tiltLevel *= tiltDecay;
	m.comboRhythmPhase = std::fmod( m.comboRhythmPhase + dtSec * 1.15f, 1.0f );
}

[[nodiscard]] inline CombatDecisionModulation
evaluateCombatDecision( const CombatStyleProfile& style, const DuelMomentumState& m,
						const HumanMotorImperfection& imp, uint64_t fighterSeed, uint32_t sampleTick,
						const CombatStyleAndMotorQuirksConfig& cfg ) noexcept {
	CombatDecisionModulation out{};
	out.activeTellKind = style.tellStyle;

	const float surprise = clamp01( imp.surprise01 );
	const float darkness = clamp01( imp.darkness01 );
	const float fatigue = clamp01( imp.fatigue01 );
	const float stress = clamp01( imp.acuteStress01 );
	const float cogLoad = clamp01( imp.cognitiveLoad01 );
	const float oppDom = clamp01( imp.opponentDominance01 );
	const float health01 = clamp01( imp.selfHealthFraction01 );

	// 1. Bounded Human Shifted Log-Normal Reaction Latency (strictly >= minHumanReactionMs, NEVER 0 ms).
	const float floorMs = cfg.minHumanReactionMs;
	const float effectiveBaseMs = std::max( style.baseReactionMs, floorMs + 10.0f );
	const float whiffPenaltyMs = std::min( 1.0f, m.whiffRecoverySec ) * cfg.whiffRecoveryLatencyPenaltyMs;
	const float degradationMs = surprise * cfg.surpriseLatencyPenaltyMs +
								darkness * cfg.darknessLatencyPenaltyMs +
								fatigue * cfg.fatigueLatencyPenaltyMs + stress * cfg.stressLatencyPenaltyMs +
								cogLoad * cfg.cognitiveLoadLatencyPenaltyMs + whiffPenaltyMs;

	const float meanShiftMs = std::max( 10.0f, ( effectiveBaseMs - floorMs ) + degradationMs );
	const float sigma = cfg.reactionLogNormalSigma;
	const float zLat = boundedNormalZ( fighterSeed, 11u, sampleTick );
	const float logNormScale = std::exp( -0.5f * sigma * sigma + sigma * zLat );
	const float uSkew = uniform01( fighterSeed, 13u, sampleTick );
	const float extraPositiveSkewMs = ( stress + fatigue ) * cfg.stressExtraLatencyScaleMs * uSkew;
	out.effectiveReactionDelayMs =
		std::max( floorMs, floorMs + meanShiftMs * logNormScale + extraPositiveSkewMs );

	// 2. Dynamic Respect / Tilt Modulation of Guard, Feint, Taunt, Tempo & Disengage.
	const bool isHumbled = ( m.duelFlags & duel_flag::kHumbled ) != 0u;
	const bool isBerserker = ( style.archetype == CombatStyleArchetype::FrenziedBerserker );
	const bool isArrogant = ( style.archetype == CombatStyleArchetype::ArrogantDuelist );
	const bool isTimid = ( style.archetype == CombatStyleArchetype::TimidSkirmisher );

	const float woundFactor = clamp01( 1.0f - health01 ) + 0.18f * std::min( 4.0f, float( m.totalHitsTaken ) );
	const float berserkEscalation =
		isBerserker ? clamp01( woundFactor * 0.65f + std::max( 0.0f, m.tiltLevel ) * 0.60f ) : 0.0f;

	float baseGuard = 0.50f;
	switch ( style.stance ) {
		case CombatStance::HighGuard:
		case CombatStance::CounterStance:
			baseGuard = 0.68f;
			break;
		case CombatStance::Orthodox:
		case CombatStance::LowGuard:
			baseGuard = 0.56f;
			break;
		case CombatStance::Southpaw:
			baseGuard = isArrogant ? 0.40f : 0.54f;
			break;
		case CombatStance::AggressiveBrawler:
			baseGuard = 0.34f;
			break;
	}
	const float emoGuardBlend = 0.5f * ( baseGuard + clamp01( imp.emotionGuardTightness ) );
	out.effectiveGuardTightness =
		clamp01( emoGuardBlend + m.guardAdjustment + 0.26f * m.respectForOpponent - 0.22f * berserkEscalation +
				 ( isHumbled ? 0.22f : 0.0f ) - 0.14f * fatigue );

	float feintProb = style.feintRatio * ( 0.65f + 0.70f * clamp01( imp.emotionFeintBias ) );
	if ( isArrogant && isHumbled ) {
		// Humbled arrogant duelist abandons flashy over-feinting for disciplined fundamentals.
		feintProb *= 0.28f;
	} else {
		feintProb *= ( 1.0f - 0.35f * m.respectForOpponent - 0.25f * fatigue );
	}
	out.effectiveFeintProb = clamp01( feintProb );

	const float baitProb = clamp01( style.baitRatio * ( 0.85f + 0.30f * m.respectForOpponent ) *
									( 1.0f - 0.30f * berserkEscalation ) );

	float tempo = std::clamp( imp.emotionTempoScale, 0.65f, 1.45f );
	if ( isBerserker )
		tempo += cfg.berserkerWoundTempoBoost * berserkEscalation;
	if ( isArrogant && isHumbled )
		tempo *= 0.90f; // Measured cautious pacing after getting parried repeatedly.
	tempo *= ( 1.0f - 0.18f * fatigue );
	out.effectiveTempoScale = std::clamp( tempo, 0.60f, 1.60f );

	// 3. Cadence Delay Offset & Readable Telegraph Tell Duration.
	float cadenceMs = 0.0f;
	switch ( style.cadenceStyle ) {
		case CadenceStyle::Metronomic:
			cadenceMs = 0.0f;
			break;
		case CadenceStyle::SyncopatedDelayed: {
			const float syncBeat = ( m.comboRhythmPhase > 0.45f ) ? 1.0f : 0.35f;
			cadenceMs = ( 55.0f + 95.0f * syncBeat ) * ( isHumbled ? 0.55f : 1.0f );
			break;
		}
		case CadenceStyle::BurstFlurry:
			cadenceMs = -35.0f - 30.0f * berserkEscalation;
			break;
		case CadenceStyle::MeasuredPatient:
			cadenceMs = 35.0f + 55.0f * m.respectForOpponent;
			break;
	}
	out.cadenceDelayOffsetMs = cadenceMs / out.effectiveTempoScale;
	out.telegraphTellDurationMs = std::clamp(
		style.baseTellDurationMs * ( 1.0f + 0.22f * fatigue ) / out.effectiveTempoScale, 85.0f, 420.0f );

	// 4. Commit Depth (Over-commitment vs Disciplined Control).
	out.commitDepth01 = clamp01( 0.42f + 0.30f * style.signatureComboBias + 0.28f * berserkEscalation -
								 0.32f * m.respectForOpponent - ( isHumbled ? 0.20f : 0.0f ) +
								 0.15f * std::max( 0.0f, m.tiltLevel ) );

	// 5. Stress/Fatigue-Scaled Aim & Lead Angular Jitter (Bounded).
	const float jitterSigma =
		std::min( cfg.maxAimJitterRad, cfg.baseAimJitterRad + stress * cfg.stressAimJitterRad +
										   fatigue * cfg.fatigueAimJitterRad + surprise * 0.04f +
										   std::max( 0.0f, m.tiltLevel ) * 0.025f );
	const float zAim = boundedNormalZ( fighterSeed, 23u, sampleTick );
	out.aimJitterSigmaRad = jitterSigma;
	out.aimJitterRad = std::clamp( zAim * jitterSigma, -cfg.maxAimJitterRad, cfg.maxAimJitterRad );

	// 6. Probabilistic Decisions: Feint, Bait, Micro-Hesitation, Hazard Opportunism, Taunt, Disengage.
	const float rFeint = uniform01( fighterSeed, 31u, sampleTick );
	const float rBait = uniform01( fighterSeed, 37u, sampleTick );
	const float rHes = uniform01( fighterSeed, 41u, sampleTick );
	const float rHaz = uniform01( fighterSeed, 43u, sampleTick );

	out.shouldFeint = ( rFeint < out.effectiveFeintProb );
	out.shouldBait = ( !out.shouldFeint ) && ( rBait < baitProb );

	const float hesProb =
		clamp01( cfg.hesitationBaseProb + ( imp.opponentFeinted ? cfg.hesitationFeintBonus : 0.0f ) +
				 oppDom * cfg.hesitationDominanceBonus + cogLoad * 0.16f + m.respectForOpponent * 0.12f -
				 berserkEscalation * 0.28f );
	out.shouldHesitate = ( rHes < hesProb );

	const float hazardProb =
		imp.hazardNearOpponent
			? clamp01( style.environmentalOpportunism * ( 0.85f + 0.25f * ( 1.0f - m.respectForOpponent ) ) )
			: 0.0f;
	out.shouldExploitHazard = imp.hazardNearOpponent && ( rHaz < hazardProb );

	// Flashy taunts ONLY when arrogant & NOT humbled & opponent not dominating.
	out.shouldTaunt =
		isArrogant && !isHumbled && m.respectForOpponent < 0.40f && oppDom < 0.65f && health01 > 0.45f;

	// Timid fighters disengage when outclassed or severely rattled.
	out.shouldDisengage = ( ( m.duelFlags & duel_flag::kOutclassed ) != 0u ) ||
						  ( isTimid && ( m.tiltLevel <= cfg.timidDisengageTiltThreshold ||
										 ( oppDom >= 0.75f && health01 < 0.60f ) ) );

	return out;
}

} // namespace combat_detail

// ============================================================================
// CombatStyleSystem: Compact SoA Batch Engine (< 96 B/fighter, 0 Allocs)
// ============================================================================
class CombatStyleSystem {
public:
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

private:
	CombatStyleAndMotorQuirksConfig cfg_{};
	std::vector<uint32_t> fighterIds_{};
	std::vector<uint64_t> fighterSeeds_{};
	std::vector<CombatStyleProfile> styles_{};
	std::vector<DuelMomentumState> momentum_{};

	void reserveStorage() {
		const size_t cap = size_t( std::max<uint32_t>( cfg_.maxNpcs, 1u ) );
		fighterIds_.reserve( cap );
		fighterSeeds_.reserve( cap );
		styles_.reserve( cap );
		momentum_.reserve( cap );
	}

public:
	explicit CombatStyleSystem( const CombatStyleAndMotorQuirksConfig& cfg = {} ) : cfg_( cfg ) {
		reserveStorage();
	}

	void reset( const CombatStyleAndMotorQuirksConfig& cfg ) {
		cfg_ = cfg;
		fighterIds_.clear();
		fighterSeeds_.clear();
		styles_.clear();
		momentum_.clear();
		fighterIds_.shrink_to_fit();
		fighterSeeds_.shrink_to_fit();
		styles_.shrink_to_fit();
		momentum_.shrink_to_fit();
		reserveStorage();
	}

	void clearFighters() noexcept {
		fighterIds_.clear();
		fighterSeeds_.clear();
		styles_.clear();
		momentum_.clear();
	}

	[[nodiscard]] const CombatStyleAndMotorQuirksConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t fighterCount() const noexcept { return fighterIds_.size(); }
	[[nodiscard]] size_t fighterCapacity() const noexcept { return fighterIds_.capacity(); }

	[[nodiscard]] uint32_t addFighter( uint32_t npcId, uint64_t fighterSeed,
									   const CombatStyleProfile& style ) noexcept {
		if ( fighterIds_.size() >= size_t( cfg_.maxNpcs ) )
			return kInvalidSlot;
		const uint32_t slot = static_cast<uint32_t>( fighterIds_.size() );
		fighterIds_.push_back( npcId );
		fighterSeeds_.push_back( fighterSeed );
		styles_.push_back( combat_detail::sanitizeStyle( style ) );
		momentum_.push_back( DuelMomentumState{} );
		return slot;
	}

	[[nodiscard]] uint32_t addSeededFighter( uint32_t npcId, CombatStyleArchetype archetype,
											 uint64_t fighterSeed ) noexcept {
		return addFighter( npcId, fighterSeed,
						   makeSeededCombatStyle( archetype, fighterSeed, cfg_.defaultStyleVariationRadius ) );
	}

	[[nodiscard]] uint32_t fighterId( uint32_t slot ) const noexcept { return fighterIds_[slot]; }
	[[nodiscard]] uint64_t fighterSeed( uint32_t slot ) const noexcept { return fighterSeeds_[slot]; }
	[[nodiscard]] const CombatStyleProfile& style( uint32_t slot ) const noexcept { return styles_[slot]; }
	[[nodiscard]] const DuelMomentumState& momentum( uint32_t slot ) const noexcept { return momentum_[slot]; }
	[[nodiscard]] DuelMomentumState& momentumMutable( uint32_t slot ) noexcept { return momentum_[slot]; }

	void recordDuelEvent( uint32_t slot, DuelEventKind ev, float intensity01 = 1.0f ) noexcept {
		if ( slot >= momentum_.size() )
			return;
		combat_detail::applyDuelEvent( styles_[slot], momentum_[slot], ev, intensity01, cfg_ );
	}

	[[nodiscard]] CombatDecisionModulation evaluateDecision( uint32_t slot, const HumanMotorImperfection& imp,
															 uint32_t sampleTick ) const noexcept {
		return combat_detail::evaluateCombatDecision( styles_[slot], momentum_[slot], imp, fighterSeeds_[slot],
													  sampleTick, cfg_ );
	}

	// Deterministic 1T == 18T batch momentum step + decision modulation evaluation (0 steady-state allocs).
	void stepBatchParallel( float dtSec, std::span<const HumanMotorImperfection> imperfections,
							std::span<CombatDecisionModulation> outModulations,
							engine::core::AllCoreTeam* team = nullptr, uint32_t maxThreads = 0u ) {
		const size_t n = momentum_.size();
		if ( n == 0u )
			return;
		const float clampedDt = std::max( 0.0f, dtSec );
		const bool hasImperfections = ( imperfections.size() >= n );
		const bool writeOut = ( outModulations.size() >= n );

		auto runRange = [&]( size_t begin, size_t end ) noexcept {
			const HumanMotorImperfection defaultImp{};
			for ( size_t i = begin; i < end; ++i ) {
				combat_detail::stepMomentumState( momentum_[i], clampedDt, cfg_ );
				const uint32_t tick = ++momentum_[i].decisionCounter;
				if ( writeOut ) {
					const HumanMotorImperfection& imp = hasImperfections ? imperfections[i] : defaultImp;
					outModulations[i] = combat_detail::evaluateCombatDecision( styles_[i], momentum_[i], imp,
																			   fighterSeeds_[i], tick, cfg_ );
				}
			}
		};

		if ( maxThreads == 1u || n < size_t( cfg_.parallelMinNpcs ) ) {
			runRange( 0u, n );
			return;
		}

		engine::core::AllCoreTeam& activeTeam = ( team != nullptr ) ? *team : engine::core::allCoreTeam();
		constexpr size_t kMinChunk = 128u;
		activeTeam.parallelForRangesDynamic(
			n, kMinChunk, [&]( size_t start, size_t end, uint32_t ) noexcept { runRange( start, end ); },
			maxThreads, engine::core::ExecutionTier::AllCores );
	}

	[[nodiscard]] static constexpr size_t persistentBytesPerFighter() noexcept {
		return sizeof( uint32_t ) + sizeof( uint64_t ) + sizeof( CombatStyleProfile ) +
			   sizeof( DuelMomentumState );
	}

	[[nodiscard]] size_t allocatedHeapBytes() const noexcept {
		return fighterIds_.capacity() * sizeof( uint32_t ) + fighterSeeds_.capacity() * sizeof( uint64_t ) +
			   styles_.capacity() * sizeof( CombatStyleProfile ) +
			   momentum_.capacity() * sizeof( DuelMomentumState );
	}

	[[nodiscard]] double bytesPerFighterAtCapacity() const noexcept {
		const size_t cap = std::max<size_t>( 1u, fighterIds_.capacity() );
		return double( allocatedHeapBytes() ) / double( cap );
	}
};

} // namespace engine::ai::character
