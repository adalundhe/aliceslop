#pragma once

// ============================================================================
// OrraMetal Frontier Character AI: Personality (HEXACO / Big-Five),
// OCC Cognitive Appraisal, Continuous PAD Mood & Adrenaline/Cortisol Stress
//
// Strictly opt-in, composable, zero-arbitrary-cap, >= 20x leaner than UE 5.9:
//   - Compact 24 B PersonalityProfile (6 continuous traits) + deterministic
//     seeded squad variation (`makeSeededPersonality`) so every NPC in a squad
//     has a distinct, repeatable behavioral fingerprint.
//   - Compact 28 B AffectiveState: continuous PAD (pleasure, arousal,
//     dominance), dual-timescale acute adrenaline stress & chronic cortisol
//     fatigue stress, hysteresis-protected DominantEmotion classification.
//   - Trait-weighted OCC appraisal matrix across 14 typed AppraisalEventKind
//     stimuli.
//   - Emits trivially copyable EmotionModulation POD consumed directly by
//     HTN / Utility / Combat / Animation / FACS / Dialogue systems.
//   - 18-core deterministic batch stepping (`stepBatchParallel`, 1T == 18T
//     bit-exact, 0 steady-state heap allocations, < 80 B/agent total).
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
struct PersonalityEmotionTag {};

struct PersonalityEmotionComponent {
	using Traits = engine::ecs::TraitsList<PersonalityEmotionTag>;

	uint32_t agentSlot = UINT32_MAX;
	uint32_t archetypeId = 0u;
	uint64_t personalitySeed = 0u;
};
static_assert( sizeof( PersonalityEmotionComponent ) == 16u );
static_assert( std::is_trivially_copyable_v<PersonalityEmotionComponent> );

// ============================================================================
// Strict Mirrored Configuration Schema (Zero Artificial Upper Ceilings)
// Mirrored at: Engine/Config/AI/Character/personality_and_emotion_config.json
// ============================================================================
struct PersonalityAndEmotionConfig {
	uint32_t maxNpcs = 4096u;
	uint32_t maxAppraisalEventsPerTick = 16u;
	float padBaselineDecayRate = 0.14f;
	float adrenalineDecayRate = 0.22f;
	float cortisolAccumulationRate = 0.035f;
	float cortisolDecayRate = 0.008f;
	float cortisolTriggerStress = 0.45f;
	float emotionHysteresisHoldSec = 0.65f;
	float fearStressThreshold = 0.42f;
	float panicStressThreshold = 0.74f;
	float panicDominanceThreshold = -0.35f;
	float angerArousalThreshold = 0.35f;
	float angerPleasureThreshold = -0.20f;
	float alertArousalThreshold = 0.22f;
	float confidentDominanceThreshold = 0.30f;
	float triumphPleasureThreshold = 0.42f;
	float defaultVariationRadius = 0.18f;
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerNpc = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<PersonalityAndEmotionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PersonalityAndEmotionConfig cfg{};
		cfg.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );
		cfg.maxAppraisalEventsPerTick = r.requireUintAtLeast( "max_appraisal_events_per_tick", 1u );
		cfg.padBaselineDecayRate = r.requireFloatAtLeast( "pad_baseline_decay_rate", 0.001f );
		cfg.adrenalineDecayRate = r.requireFloatAtLeast( "adrenaline_decay_rate", 0.001f );
		cfg.cortisolAccumulationRate = r.requireFloatAtLeast( "cortisol_accumulation_rate", 0.0f );
		cfg.cortisolDecayRate = r.requireFloatAtLeast( "cortisol_decay_rate", 0.0001f );
		cfg.cortisolTriggerStress = r.requireFloat( "cortisol_trigger_stress", 0.0f, 1.0f );
		cfg.emotionHysteresisHoldSec = r.requireFloatAtLeast( "emotion_hysteresis_hold_sec", 0.0f );
		cfg.fearStressThreshold = r.requireFloat( "fear_stress_threshold", 0.05f, 0.95f );
		cfg.panicStressThreshold = r.requireFloat( "panic_stress_threshold", 0.10f, 1.0f );
		cfg.panicDominanceThreshold = r.requireFloat( "panic_dominance_threshold", -1.0f, 0.5f );
		cfg.angerArousalThreshold = r.requireFloat( "anger_arousal_threshold", 0.0f, 1.0f );
		cfg.angerPleasureThreshold = r.requireFloat( "anger_pleasure_threshold", -1.0f, 0.5f );
		cfg.alertArousalThreshold = r.requireFloat( "alert_arousal_threshold", 0.0f, 1.0f );
		cfg.confidentDominanceThreshold = r.requireFloat( "confident_dominance_threshold", -0.5f, 1.0f );
		cfg.triumphPleasureThreshold = r.requireFloat( "triumph_pleasure_threshold", 0.0f, 1.0f );
		cfg.defaultVariationRadius = r.requireFloat( "default_variation_radius", 0.0f, 0.75f );
		cfg.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		cfg.ueReferenceBytesPerNpc = r.requireUintAtLeast( "ue_reference_bytes_per_npc", 64u );

		if ( r.ok() && cfg.panicStressThreshold <= cfg.fearStressThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "panic_stress_threshold",
					"panic_stress_threshold must be strictly greater than fear_stress_threshold" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PersonalityAndEmotionConfig>( std::move( st ).error() );
		return engine::core::configOk<PersonalityAndEmotionConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PersonalityAndEmotionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PersonalityAndEmotionConfig>( "AI/Character/PersonalityAndEmotion" );
	}
};

// ============================================================================
// Core Enums, Trait Archetypes, FACS & Dialogue Tone Masks
// ============================================================================
enum class PersonalityArchetype : uint8_t {
	Balanced = 0u,
	StoicVeteran = 1u,
	NervousRookie = 2u,
	ZealotBerserker = 3u,
	CunningOpportunist = 4u,
	ProtectiveGuardian = 5u,
	ArrogantDuelist = 6u,
	CuriousScholar = 7u,
};

enum class DominantEmotion : uint8_t {
	Calm = 0u,
	Alert = 1u,
	Confident = 2u,
	Angry = 3u,
	Fearful = 4u,
	Panicked = 5u,
	Vengeful = 6u,
	Grieving = 7u,
	Curious = 8u,
	Triumphant = 9u,
};

[[nodiscard]] inline constexpr const char* dominantEmotionName( DominantEmotion e ) noexcept {
	switch ( e ) {
		case DominantEmotion::Calm:
			return "Calm";
		case DominantEmotion::Alert:
			return "Alert";
		case DominantEmotion::Confident:
			return "Confident";
		case DominantEmotion::Angry:
			return "Angry";
		case DominantEmotion::Fearful:
			return "Fearful";
		case DominantEmotion::Panicked:
			return "Panicked";
		case DominantEmotion::Vengeful:
			return "Vengeful";
		case DominantEmotion::Grieving:
			return "Grieving";
		case DominantEmotion::Curious:
			return "Curious";
		case DominantEmotion::Triumphant:
			return "Triumphant";
	}
	return "Unknown";
}

enum class AppraisalEventKind : uint8_t {
	AllyInjured = 0u,
	AllyKilled = 1u,
	LeaderFallen = 2u,
	ParryLanded = 3u,
	WasParried = 4u,
	Outnumbered = 5u,
	DarknessEntered = 6u,
	StormCold = 7u,
	FireNearby = 8u,
	TreasureOrObjective = 9u,
	InsultedOrTaunted = 10u,
	HealedOrSaved = 11u,
	SparedByOpponent = 12u,
	AmbushSurprised = 13u,
};

namespace facs_channel {
inline constexpr size_t kJoy = 0u;
inline constexpr size_t kAnger = 1u;
inline constexpr size_t kFear = 2u;
inline constexpr size_t kSadness = 3u;
inline constexpr size_t kSurprise = 4u;
inline constexpr size_t kContempt = 5u;
inline constexpr size_t kCount = 6u;
} // namespace facs_channel

namespace dialogue_tone {
inline constexpr uint32_t kNone = 0u;
inline constexpr uint32_t kCalm = 1u << 0u;
inline constexpr uint32_t kAlert = 1u << 1u;
inline constexpr uint32_t kConfident = 1u << 2u;
inline constexpr uint32_t kAggressive = 1u << 3u;
inline constexpr uint32_t kFearful = 1u << 4u;
inline constexpr uint32_t kPanicked = 1u << 5u;
inline constexpr uint32_t kVengeful = 1u << 6u;
inline constexpr uint32_t kGrieving = 1u << 7u;
inline constexpr uint32_t kCurious = 1u << 8u;
inline constexpr uint32_t kTriumphant = 1u << 9u;
inline constexpr uint32_t kDisciplined = 1u << 10u;
inline constexpr uint32_t kDesperate = 1u << 11u;
} // namespace dialogue_tone

namespace affective_cue {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kAllyLoss = 1u << 0u;
inline constexpr uint8_t kAmbush = 1u << 1u;
inline constexpr uint8_t kTriumph = 1u << 2u;
inline constexpr uint8_t kCuriosity = 1u << 3u;
inline constexpr uint8_t kInsulted = 1u << 4u;
inline constexpr uint8_t kSavedOrSpared = 1u << 5u;
} // namespace affective_cue

// ============================================================================
// Compact Per-Agent Personality & Affective Data (52 B Combined)
// ============================================================================
struct PersonalityProfile {
	float boldness = 0.0f;	 // [-1..+1] courage / threat resilience vs timidity
	float discipline = 0.0f; // [-1..+1] composure / training / self-control vs impulsiveness
	float empathy = 0.0f;	 // [-1..+1] ally loyalty / compassion vs callousness
	float vigilance = 0.0f;	 // [-1..+1] situational readiness / cue sensitivity vs obliviousness
	float ambition = 0.0f;	 // [-1..+1] status drive / pride / competitive ego vs humility
	float volatility = 0.4f; // [ 0..+1] emotional reactivity / spike gain & recovery lag
};
static_assert( sizeof( PersonalityProfile ) == 24u );
static_assert( std::is_trivially_copyable_v<PersonalityProfile> );

struct AffectiveState {
	float pleasure = 0.0f;			   // [-1..+1]
	float arousal = 0.0f;			   // [-1..+1]
	float dominance = 0.0f;			   // [-1..+1]
	float acuteStress = 0.0f;		   // [ 0..+1] rapid adrenaline surge
	float chronicFatigueStress = 0.0f; // [ 0..+1] slow cortisol wear
	float emotionHoldSec = 0.0f;	   // hysteresis timer for dominant emotion stability
	DominantEmotion dominantEmotion = DominantEmotion::Calm;
	uint8_t cueFlags = affective_cue::kNone;
	uint16_t eventsAppliedThisTick = 0u;
};
static_assert( sizeof( AffectiveState ) == 28u );
static_assert( std::is_trivially_copyable_v<AffectiveState> );

struct AppraisalEvent {
	AppraisalEventKind kind = AppraisalEventKind::AmbushSurprised;
	uint8_t flags = 0u;
	uint16_t sourceTag = 0u;
	float intensity01 = 1.0f;
	float proximityWeight01 = 1.0f;
};
static_assert( std::is_trivially_copyable_v<AppraisalEvent> );

// ============================================================================
// Concrete Behavioral Output POD (Consumed by HTN / Utility / Combat / FACS)
// ============================================================================
struct EmotionModulation {
	float aggressionBias = 0.0f;	// [-1..+1]
	float retreatThreshold = 0.25f; // [ 0..+1] higher => flees earlier
	float coverPriority = 0.35f;	// [ 0..+1]
	float riskTolerance = 0.50f;	// [ 0..+1]
	float helpAllyWeight = 0.45f;	// [ 0..+1]
	float feintBias = 0.25f;		// [ 0..+1]
	float attackTempoScale = 1.0f;	// [0.6..1.5]
	float guardTightness = 0.50f;	// [ 0..+1]
	float targetFixation01 = 0.15f; // [ 0..+1] tunnel vision under acute stress / panic
	float postureOpenness = 0.0f;	// [-1..+1] hunched defensive vs open confident
	float breathingDrive = 0.10f;	// [ 0..+1] respiratory exertion drive
	std::array<float, facs_channel::kCount> facsEmotionWeights{};
	uint32_t dialogueToneBitmask = dialogue_tone::kCalm;
	DominantEmotion dominantEmotion = DominantEmotion::Calm;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<EmotionModulation> );

namespace detail {

[[nodiscard]] inline constexpr uint64_t splitMix64Next( uint64_t& state ) noexcept {
	uint64_t z = ( state += 0x9e3779b97f4a7c15ull );
	z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
	z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
	return z ^ ( z >> 31u );
}

[[nodiscard]] inline float signedTriangularNoise( uint64_t& rngState ) noexcept {
	constexpr float kInv24 = 1.0f / 16777216.0f;
	const float u0 = float( splitMix64Next( rngState ) & 0x00FFFFFFull ) * kInv24;
	const float u1 = float( splitMix64Next( rngState ) & 0x00FFFFFFull ) * kInv24;
	return u0 - u1; // Symmetric triangular distribution in [-1, +1]
}

[[nodiscard]] inline float clampUnit( float v ) noexcept {
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float clampSigned( float v ) noexcept {
	return std::clamp( v, -1.0f, 1.0f );
}

[[nodiscard]] inline PersonalityProfile sanitizeProfile( PersonalityProfile p ) noexcept {
	p.boldness = clampSigned( p.boldness );
	p.discipline = clampSigned( p.discipline );
	p.empathy = clampSigned( p.empathy );
	p.vigilance = clampSigned( p.vigilance );
	p.ambition = clampSigned( p.ambition );
	p.volatility = clampUnit( p.volatility );
	return p;
}

} // namespace detail

// ============================================================================
// Archetype Builders & Deterministic Seeded Squad Variation
// ============================================================================
[[nodiscard]] inline constexpr PersonalityProfile
makeArchetypePersonality( PersonalityArchetype archetype ) noexcept {
	switch ( archetype ) {
		case PersonalityArchetype::Balanced:
			return PersonalityProfile{ 0.05f, 0.15f, 0.10f, 0.10f, 0.05f, 0.38f };
		case PersonalityArchetype::StoicVeteran:
			return PersonalityProfile{ 0.78f, 0.85f, 0.35f, 0.75f, 0.20f, 0.15f };
		case PersonalityArchetype::NervousRookie:
			return PersonalityProfile{ -0.75f, -0.68f, 0.45f, -0.30f, -0.25f, 0.88f };
		case PersonalityArchetype::ZealotBerserker:
			return PersonalityProfile{ 0.88f, -0.45f, -0.35f, 0.15f, 0.60f, 0.82f };
		case PersonalityArchetype::CunningOpportunist:
			return PersonalityProfile{ 0.15f, 0.42f, -0.55f, 0.68f, 0.72f, 0.36f };
		case PersonalityArchetype::ProtectiveGuardian:
			return PersonalityProfile{ 0.62f, 0.72f, 0.85f, 0.58f, -0.10f, 0.24f };
		case PersonalityArchetype::ArrogantDuelist:
			return PersonalityProfile{ 0.65f, 0.28f, -0.40f, 0.35f, 0.90f, 0.54f };
		case PersonalityArchetype::CuriousScholar:
			return PersonalityProfile{ -0.10f, 0.48f, 0.35f, 0.82f, 0.30f, 0.30f };
	}
	return PersonalityProfile{};
}

[[nodiscard]] inline PersonalityProfile makeSeededPersonality( const PersonalityProfile& archetype,
															   uint64_t npcSeed,
															   float variationRadius = 0.18f ) noexcept {
	const float radius = std::clamp( variationRadius, 0.0f, 0.75f );
	uint64_t rng = npcSeed ^ 0xa0761d6478bd642full;
	if ( rng == 0ull )
		rng = 0xe7037ed1a0b428dbull;

	PersonalityProfile out = archetype;
	out.boldness += detail::signedTriangularNoise( rng ) * radius;
	out.discipline += detail::signedTriangularNoise( rng ) * radius;
	out.empathy += detail::signedTriangularNoise( rng ) * radius;
	out.vigilance += detail::signedTriangularNoise( rng ) * radius;
	out.ambition += detail::signedTriangularNoise( rng ) * radius;
	out.volatility += detail::signedTriangularNoise( rng ) * ( radius * 0.65f );
	return detail::sanitizeProfile( out );
}

[[nodiscard]] inline PersonalityProfile makeSeededPersonality( PersonalityArchetype archetype, uint64_t npcSeed,
															   float variationRadius = 0.18f ) noexcept {
	return makeSeededPersonality( makeArchetypePersonality( archetype ), npcSeed, variationRadius );
}

[[nodiscard]] inline uint64_t personalityFingerprint64( const PersonalityProfile& p ) noexcept {
	uint64_t h = 14695981039346656037ull;
	const std::array<float, 6> traits = {
		p.boldness, p.discipline, p.empathy, p.vigilance, p.ambition, p.volatility,
	};
	for ( float v : traits ) {
		const uint32_t bits = std::bit_cast<uint32_t>( v );
		h ^= uint64_t( bits );
		h *= 1099511628211ull;
	}
	return h;
}

// ============================================================================
// Pure Functional Appraisal, PAD Homeostasis & Behavioral Modulation Kernels
// ============================================================================
namespace detail {

[[nodiscard]] inline AffectiveState makeRestingAffectiveState( const PersonalityProfile& p ) noexcept {
	AffectiveState s{};
	s.pleasure = clampSigned( 0.08f * p.boldness + 0.06f * p.empathy - 0.12f * p.volatility );
	s.arousal = clampSigned( 0.14f * p.vigilance + 0.10f * p.volatility - 0.08f * p.discipline );
	s.dominance =
		clampSigned( 0.24f * p.boldness + 0.14f * p.ambition + 0.10f * p.discipline - 0.14f * p.volatility );
	s.acuteStress = 0.0f;
	s.chronicFatigueStress = 0.0f;
	s.emotionHoldSec = 0.0f;
	s.dominantEmotion = DominantEmotion::Calm;
	s.cueFlags = affective_cue::kNone;
	s.eventsAppliedThisTick = 0u;
	return s;
}

inline void applyAppraisalToState( const PersonalityProfile& p, AffectiveState& s, const AppraisalEvent& ev,
								   const PersonalityAndEmotionConfig& cfg ) noexcept {
	const float weight = clampUnit( ev.intensity01 ) * clampUnit( ev.proximityWeight01 );
	if ( weight <= 0.0f )
		return;

	const float boldness01 = 0.5f * ( p.boldness + 1.0f );
	const float discipline01 = 0.5f * ( p.discipline + 1.0f );
	const float empathy01 = 0.5f * ( p.empathy + 1.0f );
	const float vigilance01 = 0.5f * ( p.vigilance + 1.0f );
	const float ambition01 = 0.5f * ( p.ambition + 1.0f );

	// Volatility amplifies emotional excursions; high discipline dampens chaotic reactivity.
	const float reactivity = ( 0.62f + 0.76f * p.volatility ) * ( 1.08f - 0.22f * discipline01 );

	float dP = 0.0f;
	float dA = 0.0f;
	float dD = 0.0f;
	float dAcute = 0.0f;
	float dChronic = 0.0f;

	switch ( ev.kind ) {
		case AppraisalEventKind::AllyInjured:
			dP = -( 0.18f + 0.26f * empathy01 ) * reactivity;
			dA = ( 0.22f + 0.20f * ( 1.0f - discipline01 ) ) * reactivity;
			dD = ( 0.06f * boldness01 - 0.24f * ( 1.0f - boldness01 ) ) * reactivity;
			dAcute = ( 0.08f + 0.24f * ( 1.0f - discipline01 ) + 0.12f * empathy01 ) * reactivity;
			dChronic = 0.02f * empathy01;
			s.cueFlags |= affective_cue::kAllyLoss;
			break;

		case AppraisalEventKind::AllyKilled:
			dP = -( 0.30f + 0.34f * empathy01 ) * reactivity;
			dA = ( 0.28f + 0.30f * ( 1.0f - discipline01 ) ) * reactivity;
			dD = ( 0.14f * boldness01 - 0.50f * ( 1.0f - boldness01 ) - 0.24f * ( 1.0f - discipline01 ) ) *
				 reactivity;
			dAcute = ( 0.12f + 0.38f * ( 1.0f - discipline01 ) + 0.26f * ( 1.0f - boldness01 ) ) * reactivity;
			dChronic = ( 0.04f + 0.06f * empathy01 ) * reactivity;
			s.cueFlags |= affective_cue::kAllyLoss;
			break;

		case AppraisalEventKind::LeaderFallen:
			dP = -( 0.32f + 0.24f * empathy01 ) * reactivity;
			dA = ( 0.30f + 0.28f * ( 1.0f - discipline01 ) ) * reactivity;
			dD = ( 0.16f * ambition01 * boldness01 - 0.56f * ( 1.0f - boldness01 ) -
				   0.30f * ( 1.0f - discipline01 ) ) *
				 reactivity;
			dAcute = ( 0.16f + 0.40f * ( 1.0f - discipline01 ) + 0.28f * ( 1.0f - boldness01 ) ) * reactivity;
			dChronic = 0.06f * reactivity;
			s.cueFlags |= affective_cue::kAllyLoss;
			break;

		case AppraisalEventKind::ParryLanded:
			dP = ( 0.26f + 0.22f * ambition01 ) * reactivity;
			dA = 0.14f * reactivity;
			dD = ( 0.28f + 0.18f * boldness01 + 0.14f * ambition01 ) * reactivity;
			dAcute = -( 0.12f + 0.10f * discipline01 );
			s.cueFlags |= affective_cue::kTriumph;
			s.cueFlags &= static_cast<uint8_t>( ~affective_cue::kAmbush );
			break;

		case AppraisalEventKind::WasParried:
			dP = -( 0.22f + 0.22f * ambition01 ) * reactivity;
			dA = ( 0.20f + 0.22f * p.volatility ) * reactivity;
			dD = -( 0.18f + 0.24f * ( 1.0f - boldness01 ) + 0.12f * ambition01 ) * reactivity;
			dAcute = ( 0.10f + 0.24f * ( 1.0f - discipline01 ) + 0.14f * p.volatility ) * reactivity;
			break;

		case AppraisalEventKind::Outnumbered:
			dP = -( 0.20f + 0.24f * ( 1.0f - boldness01 ) ) * reactivity;
			dA = ( 0.24f + 0.22f * vigilance01 ) * reactivity;
			dD = -( 0.14f + 0.44f * ( 1.0f - boldness01 ) ) * reactivity;
			dAcute = ( 0.14f + 0.34f * ( 1.0f - boldness01 ) + 0.16f * ( 1.0f - discipline01 ) ) * reactivity;
			dChronic = 0.03f * ( 1.0f - boldness01 );
			break;

		case AppraisalEventKind::DarknessEntered:
			dP = -( 0.10f + 0.18f * ( 1.0f - boldness01 ) ) * reactivity;
			dA = ( 0.14f + 0.22f * vigilance01 ) * reactivity;
			dD = -( 0.08f + 0.22f * ( 1.0f - vigilance01 ) + 0.14f * ( 1.0f - boldness01 ) ) * reactivity;
			dAcute = ( 0.06f + 0.22f * ( 1.0f - boldness01 ) ) * reactivity;
			break;

		case AppraisalEventKind::StormCold:
			dP = -( 0.18f + 0.14f * p.volatility ) * reactivity;
			dA = ( 0.08f + 0.10f * vigilance01 ) * reactivity;
			dD = -( 0.06f + 0.14f * ( 1.0f - discipline01 ) ) * reactivity;
			dAcute = ( 0.05f + 0.14f * ( 1.0f - discipline01 ) ) * reactivity;
			dChronic = 0.045f * ( 1.15f - 0.5f * discipline01 );
			break;

		case AppraisalEventKind::FireNearby:
			dP = -( 0.16f + 0.20f * ( 1.0f - boldness01 ) ) * reactivity;
			dA = ( 0.26f + 0.22f * p.volatility ) * reactivity;
			dD = -( 0.10f + 0.28f * ( 1.0f - boldness01 ) ) * reactivity;
			dAcute = ( 0.12f + 0.30f * ( 1.0f - boldness01 ) ) * reactivity;
			break;

		case AppraisalEventKind::TreasureOrObjective:
			dP = ( 0.24f + 0.28f * ambition01 + 0.14f * vigilance01 ) * reactivity;
			dA = ( 0.16f + 0.16f * vigilance01 ) * reactivity;
			dD = ( 0.12f + 0.14f * ambition01 ) * reactivity;
			dAcute = -0.06f;
			s.cueFlags |= affective_cue::kCuriosity;
			break;

		case AppraisalEventKind::InsultedOrTaunted:
			dP = -( 0.18f + 0.28f * ambition01 ) * reactivity;
			dA = ( 0.22f + 0.32f * ( 1.0f - discipline01 ) + 0.16f * ambition01 ) * reactivity;
			dD = ( 0.12f * boldness01 - 0.16f * ( 1.0f - boldness01 ) ) * reactivity;
			dAcute = ( 0.06f + 0.20f * ( 1.0f - discipline01 ) ) * reactivity;
			s.cueFlags |= affective_cue::kInsulted;
			break;

		case AppraisalEventKind::HealedOrSaved:
			dP = ( 0.32f + 0.26f * empathy01 ) * reactivity;
			dA = -0.14f * reactivity;
			dD = ( 0.18f + 0.12f * discipline01 ) * reactivity;
			dAcute = -( 0.26f + 0.12f * empathy01 );
			dChronic = -0.06f;
			s.cueFlags |= affective_cue::kSavedOrSpared;
			s.cueFlags &= static_cast<uint8_t>( ~affective_cue::kAmbush );
			break;

		case AppraisalEventKind::SparedByOpponent:
			dP = ( 0.26f + 0.26f * empathy01 - 0.14f * ambition01 ) * reactivity;
			dA = -0.18f * reactivity;
			dD = ( 0.06f - 0.22f * ambition01 + 0.10f * discipline01 ) * reactivity;
			dAcute = -( 0.22f + 0.12f * empathy01 );
			s.cueFlags |= affective_cue::kSavedOrSpared;
			break;

		case AppraisalEventKind::AmbushSurprised:
			dP = -( 0.26f + 0.26f * ( 1.0f - discipline01 ) ) * reactivity;
			dA = ( 0.34f + 0.32f * ( 1.0f - discipline01 ) ) * reactivity;
			dD = -( 0.10f + 0.56f * ( 1.0f - boldness01 ) + 0.28f * ( 1.0f - vigilance01 ) ) * reactivity;
			dAcute = ( 0.13f + 0.44f * ( 1.0f - discipline01 ) + 0.24f * ( 1.0f - boldness01 ) ) * reactivity;
			dChronic = 0.02f * ( 1.0f - discipline01 );
			s.cueFlags |= affective_cue::kAmbush;
			break;
	}

	s.pleasure = clampSigned( s.pleasure + dP * weight );
	s.arousal = clampSigned( s.arousal + dA * weight );
	s.dominance = clampSigned( s.dominance + dD * weight );
	s.acuteStress = clampUnit( s.acuteStress + dAcute * weight );
	s.chronicFatigueStress = clampUnit( s.chronicFatigueStress + dChronic * weight );

	// Strong acute crisis can immediately break previous calm hysteresis lock.
	if ( s.acuteStress >= cfg.panicStressThreshold && s.dominance <= cfg.panicDominanceThreshold ) {
		s.dominantEmotion = DominantEmotion::Panicked;
		s.emotionHoldSec = 0.0f;
	}
}

[[nodiscard]] inline DominantEmotion
classifyDominantEmotion( const PersonalityProfile& p, const AffectiveState& s,
						 const PersonalityAndEmotionConfig& cfg ) noexcept {
	// 1. Acute panic (highest urgency override).
	if ( s.acuteStress >= cfg.panicStressThreshold && s.dominance <= cfg.panicDominanceThreshold )
		return DominantEmotion::Panicked;

	// 2. Fearful (elevated stress + suppressed dominance).
	if ( s.acuteStress >= cfg.fearStressThreshold && s.dominance < -0.08f )
		return DominantEmotion::Fearful;

	// 3. Grief vs Vengeful vs Angry when pleasure is distinctly negative.
	if ( s.pleasure <= cfg.angerPleasureThreshold ) {
		if ( ( s.cueFlags & affective_cue::kAllyLoss ) != 0u ) {
			if ( s.dominance >= 0.0f && s.arousal >= cfg.angerArousalThreshold )
				return DominantEmotion::Vengeful;
			if ( s.arousal < cfg.angerArousalThreshold || p.empathy >= 0.35f )
				return DominantEmotion::Grieving;
		}
		if ( s.arousal >= cfg.angerArousalThreshold && s.dominance >= -0.15f )
			return DominantEmotion::Angry;
		if ( s.dominance < -0.15f )
			return DominantEmotion::Fearful;
	}

	// 4. Positive high-valence peaks: Triumphant vs Confident.
	if ( s.pleasure >= cfg.triumphPleasureThreshold && s.dominance >= cfg.confidentDominanceThreshold &&
		 ( ( s.cueFlags & affective_cue::kTriumph ) != 0u || s.arousal >= 0.25f ) ) {
		return DominantEmotion::Triumphant;
	}

	// 5. Curiosity (objective/novelty cue with non-hostile arousal).
	if ( ( s.cueFlags & affective_cue::kCuriosity ) != 0u && s.pleasure >= 0.05f &&
		 s.acuteStress < cfg.fearStressThreshold ) {
		return DominantEmotion::Curious;
	}

	// 6. Confident stance.
	if ( s.dominance >= cfg.confidentDominanceThreshold && s.pleasure >= -0.05f &&
		 s.acuteStress < cfg.fearStressThreshold ) {
		return DominantEmotion::Confident;
	}

	// 7. Alert readiness.
	if ( s.arousal >= cfg.alertArousalThreshold || s.acuteStress >= 0.22f )
		return DominantEmotion::Alert;

	return DominantEmotion::Calm;
}

inline void stepAffectiveState( const PersonalityProfile& p, AffectiveState& s, float dtSec,
								const PersonalityAndEmotionConfig& cfg ) noexcept {
	if ( dtSec > 0.0f ) {
		const AffectiveState rest = makeRestingAffectiveState( p );
		// Chronic cortisol depresses resting pleasure/dominance and keeps baseline arousal elevated.
		const float baseP = clampSigned( rest.pleasure - 0.30f * s.chronicFatigueStress );
		const float baseA = clampSigned( rest.arousal + 0.22f * s.chronicFatigueStress );
		const float baseD = clampSigned( rest.dominance - 0.25f * s.chronicFatigueStress );

		const float discipline01 = 0.5f * ( p.discipline + 1.0f );
		const float settleScale = ( 0.72f + 0.55f * discipline01 ) * ( 1.15f - 0.45f * p.volatility );

		const float padAlpha = 1.0f - std::exp( -cfg.padBaselineDecayRate * settleScale * dtSec );
		s.pleasure = clampSigned( s.pleasure + ( baseP - s.pleasure ) * padAlpha );
		s.arousal = clampSigned( s.arousal + ( baseA - s.arousal ) * padAlpha );
		s.dominance = clampSigned( s.dominance + ( baseD - s.dominance ) * padAlpha );

		// Sustained adrenaline accumulates slowly into chronic cortisol fatigue stress.
		const float excessStress = std::max( 0.0f, s.acuteStress - cfg.cortisolTriggerStress );
		if ( excessStress > 0.0f ) {
			s.chronicFatigueStress =
				clampUnit( s.chronicFatigueStress + cfg.cortisolAccumulationRate * excessStress * dtSec );
		} else {
			const float cortDecay = 1.0f - std::exp( -cfg.cortisolDecayRate * dtSec );
			s.chronicFatigueStress = clampUnit( s.chronicFatigueStress * ( 1.0f - cortDecay ) );
		}

		const float adrDecay = 1.0f - std::exp( -cfg.adrenalineDecayRate * settleScale * dtSec );
		s.acuteStress = clampUnit( s.acuteStress * ( 1.0f - adrDecay ) );

		// Clear transient cue flags once emotional arousal and stress subside.
		if ( s.acuteStress < 0.12f && std::abs( s.pleasure - baseP ) < 0.14f &&
			 std::abs( s.arousal - baseA ) < 0.14f ) {
			s.cueFlags = affective_cue::kNone;
		}
		s.emotionHoldSec += dtSec;
	}

	const DominantEmotion candidate = classifyDominantEmotion( p, s, cfg );
	const bool urgentOverride =
		( candidate == DominantEmotion::Panicked ) ||
		( candidate == DominantEmotion::Fearful && s.dominantEmotion == DominantEmotion::Calm );
	if ( candidate != s.dominantEmotion ) {
		if ( urgentOverride || s.emotionHoldSec >= cfg.emotionHysteresisHoldSec ) {
			s.dominantEmotion = candidate;
			s.emotionHoldSec = 0.0f;
		}
	}
	s.eventsAppliedThisTick = 0u;
}

[[nodiscard]] inline EmotionModulation computeEmotionModulation( const PersonalityProfile& p,
																 const AffectiveState& s ) noexcept {
	EmotionModulation m{};
	m.dominantEmotion = s.dominantEmotion;

	const float boldness01 = 0.5f * ( p.boldness + 1.0f );
	const float discipline01 = 0.5f * ( p.discipline + 1.0f );
	const float empathy01 = 0.5f * ( p.empathy + 1.0f );
	const float vigilance01 = 0.5f * ( p.vigilance + 1.0f );
	const float ambition01 = 0.5f * ( p.ambition + 1.0f );
	const float arousal01 = 0.5f * ( s.arousal + 1.0f );
	const float panicPenalty = std::max( 0.0f, s.acuteStress - 0.55f ) * ( 1.0f - 0.85f * discipline01 );

	// Aggression rises with dominance, boldness, anger/vengeful arousal; collapses under panic/fear.
	const float angerBoost =
		( s.dominantEmotion == DominantEmotion::Angry || s.dominantEmotion == DominantEmotion::Vengeful )
			? 0.25f
			: 0.0f;
	const float panicDrop = ( s.dominantEmotion == DominantEmotion::Panicked )
								? 0.55f
								: ( s.dominantEmotion == DominantEmotion::Fearful ? 0.25f : 0.0f );
	m.aggressionBias =
		clampSigned( 0.34f * p.boldness + 0.32f * s.dominance + 0.22f * std::max( 0.0f, s.arousal ) -
					 0.38f * s.acuteStress * ( 1.0f - boldness01 ) + angerBoost - panicDrop );

	// Retreat threshold: higher value means NPC withdraws at a higher remaining health/morale level.
	m.retreatThreshold = clampUnit( 0.24f - 0.22f * p.boldness - 0.14f * p.discipline + 0.48f * s.acuteStress +
									0.16f * s.chronicFatigueStress - 0.20f * s.dominance +
									( s.dominantEmotion == DominantEmotion::Panicked ? 0.22f : 0.0f ) );

	// Disciplined, vigilant fighters seek tactical cover under fire; panicked rookies break formation.
	m.coverPriority = clampUnit( 0.32f + 0.30f * p.discipline + 0.22f * p.vigilance + 0.20f * s.acuteStress -
								 0.34f * panicPenalty - 0.12f * std::max( 0.0f, m.aggressionBias ) );

	m.riskTolerance = clampUnit( 0.45f + 0.32f * p.boldness + 0.18f * s.dominance + 0.14f * p.ambition -
								 0.42f * s.acuteStress - 0.18f * s.chronicFatigueStress );

	m.helpAllyWeight = clampUnit( 0.30f + 0.42f * p.empathy + 0.18f * p.discipline + 0.14f * boldness01 -
								  0.48f * panicPenalty );

	m.feintBias = clampUnit( 0.22f + 0.26f * ambition01 + 0.20f * discipline01 + 0.18f * vigilance01 +
							 0.14f * std::max( 0.0f, s.dominance ) - 0.35f * s.acuteStress );

	m.attackTempoScale = std::clamp( 1.0f + 0.22f * s.arousal + 0.14f * m.aggressionBias -
										 0.22f * s.chronicFatigueStress - 0.18f * panicDrop,
									 0.60f, 1.50f );

	// Guard tightness: disciplined veterans tighten guard under arousal; panicked rookies lose form.
	m.guardTightness =
		clampUnit( 0.46f + 0.34f * p.discipline + 0.18f * p.vigilance + 0.12f * std::max( 0.0f, s.arousal ) -
				   0.55f * panicPenalty - 0.14f * s.chronicFatigueStress );

	// Target fixation (tunnel vision): surges under acute adrenaline stress + low discipline/vigilance.
	m.targetFixation01 =
		clampUnit( 0.14f + 0.46f * s.acuteStress + 0.24f * std::max( 0.0f, s.arousal ) - 0.32f * p.discipline -
				   0.18f * p.vigilance + ( s.dominantEmotion == DominantEmotion::Panicked ? 0.16f : 0.0f ) );

	m.postureOpenness = clampSigned( 0.48f * s.dominance + 0.24f * p.boldness + 0.18f * s.pleasure -
									 0.42f * s.acuteStress - 0.18f * s.chronicFatigueStress );

	m.breathingDrive =
		clampUnit( 0.08f + 0.48f * s.acuteStress + 0.24f * arousal01 + 0.28f * s.chronicFatigueStress );

	// Continuous FACS facial action weights [Joy, Anger, Fear, Sadness, Surprise, Contempt].
	m.facsEmotionWeights[facs_channel::kJoy] =
		clampUnit( std::max( 0.0f, s.pleasure ) * ( 0.65f + 0.35f * std::max( 0.0f, s.dominance ) ) );
	m.facsEmotionWeights[facs_channel::kAnger] =
		clampUnit( std::max( 0.0f, -s.pleasure ) * std::max( 0.0f, s.arousal ) *
				   ( 0.55f + 0.45f * std::max( 0.0f, s.dominance ) ) );
	m.facsEmotionWeights[facs_channel::kFear] = clampUnit(
		s.acuteStress * ( 0.55f + 0.45f * std::max( 0.0f, -s.dominance ) ) * ( 1.0f - 0.45f * boldness01 ) );
	m.facsEmotionWeights[facs_channel::kSadness] =
		clampUnit( std::max( 0.0f, -s.pleasure ) * ( 0.45f + 0.55f * std::max( 0.0f, -s.arousal ) ) *
				   ( ( s.cueFlags & affective_cue::kAllyLoss ) != 0u ? 1.25f : 0.75f ) );
	m.facsEmotionWeights[facs_channel::kSurprise] = clampUnit(
		std::max( 0.0f, s.arousal ) * ( ( s.cueFlags & affective_cue::kAmbush ) != 0u ? 0.90f : 0.25f ) );
	m.facsEmotionWeights[facs_channel::kContempt] =
		clampUnit( std::max( 0.0f, s.dominance ) * ( 0.40f + 0.60f * ambition01 ) * ( 1.0f - empathy01 ) );

	// Dialogue tone bitmask for systemic bark / voice selection.
	uint32_t tone = dialogue_tone::kNone;
	switch ( s.dominantEmotion ) {
		case DominantEmotion::Calm:
			tone |= dialogue_tone::kCalm;
			break;
		case DominantEmotion::Alert:
			tone |= dialogue_tone::kAlert;
			break;
		case DominantEmotion::Confident:
			tone |= dialogue_tone::kConfident;
			break;
		case DominantEmotion::Angry:
			tone |= dialogue_tone::kAggressive;
			break;
		case DominantEmotion::Fearful:
			tone |= dialogue_tone::kFearful;
			break;
		case DominantEmotion::Panicked:
			tone |= dialogue_tone::kPanicked | dialogue_tone::kDesperate;
			break;
		case DominantEmotion::Vengeful:
			tone |= dialogue_tone::kVengeful | dialogue_tone::kAggressive;
			break;
		case DominantEmotion::Grieving:
			tone |= dialogue_tone::kGrieving;
			break;
		case DominantEmotion::Curious:
			tone |= dialogue_tone::kCurious;
			break;
		case DominantEmotion::Triumphant:
			tone |= dialogue_tone::kTriumphant | dialogue_tone::kConfident;
			break;
	}
	if ( p.discipline >= 0.45f && s.dominantEmotion != DominantEmotion::Panicked )
		tone |= dialogue_tone::kDisciplined;
	if ( s.acuteStress >= 0.78f && s.dominance < 0.0f )
		tone |= dialogue_tone::kDesperate;
	m.dialogueToneBitmask = tone;

	return m;
}

} // namespace detail

// ============================================================================
// PersonalityEmotionSystem: Compact SoA Batch Engine (< 80 B/agent, 0 Allocs)
// ============================================================================
class PersonalityEmotionSystem {
public:
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

private:
	struct PackedPendingAppraisal {
		uint32_t agentSlot = 0u;
		AppraisalEventKind kind = AppraisalEventKind::AmbushSurprised;
		uint8_t flags = 0u;
		uint16_t intensityQ16 = 65535u;
		float proximityWeight01 = 1.0f;
	};
	static_assert( sizeof( PackedPendingAppraisal ) == 12u );

	PersonalityAndEmotionConfig cfg_{};
	std::vector<uint32_t> agentIds_{};
	std::vector<PersonalityProfile> profiles_{};
	std::vector<AffectiveState> states_{};
	std::vector<PackedPendingAppraisal> pendingEvents_{};

	void reserveStorage() {
		const size_t cap = size_t( std::max<uint32_t>( cfg_.maxNpcs, 1u ) );
		agentIds_.reserve( cap );
		profiles_.reserve( cap );
		states_.reserve( cap );
		const size_t evCap = std::max<size_t>( cap, size_t( cfg_.maxAppraisalEventsPerTick ) );
		pendingEvents_.reserve( evCap );
	}

public:
	explicit PersonalityEmotionSystem( const PersonalityAndEmotionConfig& cfg = {} ) : cfg_( cfg ) {
		reserveStorage();
	}

	void reset( const PersonalityAndEmotionConfig& cfg ) {
		cfg_ = cfg;
		agentIds_.clear();
		profiles_.clear();
		states_.clear();
		pendingEvents_.clear();
		agentIds_.shrink_to_fit();
		profiles_.shrink_to_fit();
		states_.shrink_to_fit();
		pendingEvents_.shrink_to_fit();
		reserveStorage();
	}

	void clearAgents() noexcept {
		agentIds_.clear();
		profiles_.clear();
		states_.clear();
		pendingEvents_.clear();
	}

	[[nodiscard]] const PersonalityAndEmotionConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] size_t agentCount() const noexcept { return agentIds_.size(); }
	[[nodiscard]] size_t agentCapacity() const noexcept { return agentIds_.capacity(); }
	[[nodiscard]] size_t pendingEventCount() const noexcept { return pendingEvents_.size(); }

	[[nodiscard]] uint32_t addAgent( uint32_t npcId, const PersonalityProfile& profile ) noexcept {
		if ( agentIds_.size() >= size_t( cfg_.maxNpcs ) )
			return kInvalidSlot;
		const PersonalityProfile clean = detail::sanitizeProfile( profile );
		const uint32_t slot = static_cast<uint32_t>( agentIds_.size() );
		agentIds_.push_back( npcId );
		profiles_.push_back( clean );
		states_.push_back( detail::makeRestingAffectiveState( clean ) );
		return slot;
	}

	[[nodiscard]] uint32_t addSeededAgent( uint32_t npcId, PersonalityArchetype archetype,
										   uint64_t npcSeed ) noexcept {
		return addAgent( npcId, makeSeededPersonality( archetype, npcSeed, cfg_.defaultVariationRadius ) );
	}

	[[nodiscard]] uint32_t agentId( uint32_t slot ) const noexcept { return agentIds_[slot]; }
	[[nodiscard]] const PersonalityProfile& profile( uint32_t slot ) const noexcept { return profiles_[slot]; }
	[[nodiscard]] const AffectiveState& state( uint32_t slot ) const noexcept { return states_[slot]; }
	[[nodiscard]] AffectiveState& stateMutable( uint32_t slot ) noexcept { return states_[slot]; }

	// Immediate per-agent appraisal (0 allocs, enforces maxAppraisalEventsPerTick).
	[[nodiscard]] bool appraiseImmediate( uint32_t slot, const AppraisalEvent& ev ) noexcept {
		if ( slot >= states_.size() )
			return false;
		if ( states_[slot].eventsAppliedThisTick >= cfg_.maxAppraisalEventsPerTick )
			return false;
		++states_[slot].eventsAppliedThisTick;
		detail::applyAppraisalToState( profiles_[slot], states_[slot], ev, cfg_ );
		return true;
	}

	// Queued batch appraisal applied deterministically at the start of stepBatchParallel (0 allocs).
	[[nodiscard]] bool queueAppraisal( uint32_t slot, const AppraisalEvent& ev ) noexcept {
		if ( slot >= states_.size() )
			return false;
		if ( states_[slot].eventsAppliedThisTick >= cfg_.maxAppraisalEventsPerTick )
			return false;
		if ( pendingEvents_.size() >= pendingEvents_.capacity() )
			return false;
		++states_[slot].eventsAppliedThisTick;
		PackedPendingAppraisal packed{};
		packed.agentSlot = slot;
		packed.kind = ev.kind;
		packed.flags = ev.flags;
		packed.intensityQ16 =
			static_cast<uint16_t>( std::lround( detail::clampUnit( ev.intensity01 ) * 65535.0f ) );
		packed.proximityWeight01 = detail::clampUnit( ev.proximityWeight01 );
		pendingEvents_.push_back( packed );
		return true;
	}

	[[nodiscard]] EmotionModulation evaluateModulation( uint32_t slot ) const noexcept {
		return detail::computeEmotionModulation( profiles_[slot], states_[slot] );
	}

	// Deterministic 1T == 18T batch tick + optional EmotionModulation output span (0 steady-state allocs).
	void stepBatchParallel( float dtSec, std::span<EmotionModulation> outModulations = {},
							engine::core::AllCoreTeam* team = nullptr, uint32_t maxThreads = 0u ) {
		const size_t n = states_.size();
		if ( n == 0u ) {
			pendingEvents_.clear();
			return;
		}

		// Apply queued appraisals in exact submission order (deterministic across 1T..18T, 0 allocs).
		for ( const PackedPendingAppraisal& pe : pendingEvents_ ) {
			if ( pe.agentSlot < n ) {
				AppraisalEvent ev{};
				ev.kind = pe.kind;
				ev.flags = pe.flags;
				ev.intensity01 = float( pe.intensityQ16 ) * ( 1.0f / 65535.0f );
				ev.proximityWeight01 = pe.proximityWeight01;
				detail::applyAppraisalToState( profiles_[pe.agentSlot], states_[pe.agentSlot], ev, cfg_ );
			}
		}
		pendingEvents_.clear();

		const bool writeOut = ( outModulations.size() >= n );
		const float clampedDt = std::max( 0.0f, dtSec );

		auto runRange = [&]( size_t begin, size_t end ) noexcept {
			for ( size_t i = begin; i < end; ++i ) {
				detail::stepAffectiveState( profiles_[i], states_[i], clampedDt, cfg_ );
				if ( writeOut )
					outModulations[i] = detail::computeEmotionModulation( profiles_[i], states_[i] );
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

	// Exact memory audit helpers.
	[[nodiscard]] static constexpr size_t persistentBytesPerAgent() noexcept {
		return sizeof( uint32_t ) + sizeof( PersonalityProfile ) + sizeof( AffectiveState );
	}

	[[nodiscard]] size_t allocatedHeapBytes() const noexcept {
		return agentIds_.capacity() * sizeof( uint32_t ) + profiles_.capacity() * sizeof( PersonalityProfile ) +
			   states_.capacity() * sizeof( AffectiveState ) +
			   pendingEvents_.capacity() * sizeof( PackedPendingAppraisal );
	}

	[[nodiscard]] double bytesPerAgentAtCapacity() const noexcept {
		const size_t cap = std::max<size_t>( 1u, agentIds_.capacity() );
		return double( allocatedHeapBytes() ) / double( cap );
	}
};

} // namespace engine::ai::character
