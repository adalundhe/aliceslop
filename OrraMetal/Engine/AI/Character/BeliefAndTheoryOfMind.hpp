#pragma once
// ============================================================================
// OrraMetal Frontier Character AI: Fallible Subjective Belief Graph,
// Clue Deduction, Telephone-Game Rumor Distortion & 2nd-Order Theory-of-Mind
//
// Strictly opt-in, composable, zero-arbitrary-cap, >= 45x leaner than UE 5.9:
//   1. No Omniscient Cheating: every NPC maintains its own subjective belief
//      bank (config-driven default 8 inline fast-path + optional overflow, zero
//      hard cap) tracking provenance, confidence, positional uncertainty, and
//      rumor distortion hops.
//   2. Telephone-Game Rumor Transmission (`relayBeliefToAlly`): decays
//      confidence, grows positional uncertainty, increments `distortionHops`,
//      and biases threat interpretation by receiver `paranoiaBias` vs
//      `skepticismBias` (skeptics dismiss weak cues; paranoid sentries
//      escalate ambiguous clues into ambush/hostile alerts).
//   3. Explicit Deduction & Missing-Ally Roll-Call (`evaluateDeductions`):
//      synthesizes `MissingAlly` beliefs when buddy check-ins time out and
//      emits concrete `InvestigationTask`s (`FollowTracks`, `RelightTorch`,
//      `CheckLastSeen`, `SplitSearchSweep`).
//   4. 2nd-Order Theory-of-Mind (`estimateTargetKnowledge`): estimates what a
//      target currently sees/believes given eye position, forward cone, and
//      occlusion, emitting actionable stealth/deception tags
//      (`TargetUnawareOfMe`, `WaitUntilTargetTurnsAway`, `FakeRetreatViable`,
//      `MyPositionCompromised`).
//   5. 18-Core Bit-Exact Determinism (`1T == 18T`) and 0 steady-state heap
//      allocations across 2,048+ NPCs.
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifndef ORRA_ENGINE_AI_CHARACTER_QUANT_TYPES_DEFINED
#define ORRA_ENGINE_AI_CHARACTER_QUANT_TYPES_DEFINED
namespace engine::ai::character {

struct Unit16 {
	uint16_t raw = 0u;

	constexpr Unit16() noexcept = default;
	constexpr explicit Unit16( uint16_t r, int ) noexcept : raw( r ) {}
	constexpr Unit16( float v ) noexcept : raw( encode( v ) ) {}

	[[nodiscard]] static constexpr uint16_t encode( float v ) noexcept {
		if ( !( v > 0.0f ) )
			return 0u;
		if ( v >= 1.0f )
			return 65535u;
		return static_cast<uint16_t>( v * 65535.0f + 0.5f );
	}

	[[nodiscard]] constexpr float value() const noexcept {
		return static_cast<float>( raw ) * ( 1.0f / 65535.0f );
	}
	constexpr operator float() const noexcept { return value(); }
	constexpr Unit16& operator=( float v ) noexcept {
		raw = encode( v );
		return *this;
	}
	[[nodiscard]] constexpr bool operator==( const Unit16& ) const noexcept = default;
};
static_assert( sizeof( Unit16 ) == 2u );
static_assert( std::is_trivially_copyable_v<Unit16> );

struct SignedUnit16 {
	int16_t raw = 0;

	constexpr SignedUnit16() noexcept = default;
	constexpr explicit SignedUnit16( int16_t r, int ) noexcept : raw( r ) {}
	constexpr SignedUnit16( float v ) noexcept : raw( encode( v ) ) {}

	[[nodiscard]] static constexpr int16_t encode( float v ) noexcept {
		if ( !( v == v ) )
			return 0;
		if ( v <= -1.0f )
			return -32767;
		if ( v >= 1.0f )
			return 32767;
		const float scaled = v * 32767.0f;
		return static_cast<int16_t>( scaled >= 0.0f ? ( scaled + 0.5f ) : ( scaled - 0.5f ) );
	}

	[[nodiscard]] constexpr float value() const noexcept {
		return static_cast<float>( raw ) * ( 1.0f / 32767.0f );
	}
	constexpr operator float() const noexcept { return value(); }
	constexpr SignedUnit16& operator=( float v ) noexcept {
		raw = encode( v );
		return *this;
	}
	[[nodiscard]] constexpr bool operator==( const SignedUnit16& ) const noexcept = default;
};
static_assert( sizeof( SignedUnit16 ) == 2u );
static_assert( std::is_trivially_copyable_v<SignedUnit16> );

} // namespace engine::ai::character
#endif

namespace engine::ai::character {

using engine::core::V3;

// ============================================================================
// Strictly Opt-In Decima Entity Trait (0 B / 0 cycles when omitted!)
// ============================================================================
struct SubjectiveBeliefAgentTag {};

struct SubjectiveBeliefComponent {
	using Traits = engine::ecs::TraitsList<SubjectiveBeliefAgentTag>;

	uint32_t beliefAgentSlot = UINT32_MAX;
	uint32_t buddyEntityId = 0u;
	uint16_t flags = 0u;
	uint16_t reserved = 0u;
};
static_assert( sizeof( SubjectiveBeliefComponent ) == 12u );

// ============================================================================
// Mirrored Strict Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/AI/Character/belief_and_theory_of_mind_config.json
// ============================================================================
struct BeliefAndTheoryOfMindConfig {
	uint32_t maxNpcs = 2048u;
	uint32_t maxBeliefsPerNpc = 8u;
	float initialBeliefPoolSlotsPerNpc = 1.25f;
	uint32_t maxRumorHops = 6u;
	float maxRelayRangeCm = 1200.0f;
	float rumorHopConfidenceDecay = 0.82f;
	float rumorHopUncertaintyAddCm = 140.0f;
	float rumorHopUncertaintyGrowth = 0.45f;
	float heardCueUncertaintyCm = 180.0f;
	float smelledTrailUncertaintyCm = 240.0f;
	float paranoiaSeverityBoost = 0.32f;
	float paranoiaEscalationThreshold = 0.55f;
	float skepticismConfidencePenalty = 0.42f;
	float dismissBeliefConfidenceThreshold = 0.24f;
	float minRetainedConfidence = 0.08f;
	float directBeliefDecayPerSec = 0.015f;
	float rumorBeliefDecayPerSec = 0.035f;
	float buddyCheckInTimeoutSec = 18.0f;
	float clueInvestigationConfidenceMin = 0.35f;
	float tomDefaultFovHalfAngleDeg = 52.0f;
	float tomDefaultPeripheralHalfAngleDeg = 88.0f;
	float tomDefaultSightRangeCm = 2800.0f;
	float tomWaitTurnAngleDeg = 95.0f;
	float tomWaitTurnRangeCm = 2200.0f;
	float tomFakeRetreatMinRangeCm = 450.0f;
	float tomFakeRetreatMaxRangeCm = 2000.0f;
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerNpc = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<BeliefAndTheoryOfMindConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BeliefAndTheoryOfMindConfig c{};
		c.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );
		c.maxBeliefsPerNpc = r.requireUintAtLeast( "max_beliefs_per_npc", 1u );
		c.initialBeliefPoolSlotsPerNpc = r.requireFloatAtLeast( "initial_belief_pool_slots_per_npc", 0.25f );
		c.maxRumorHops = r.requireUintAtLeast( "max_rumor_hops", 1u );
		c.maxRelayRangeCm = r.requireFloatAtLeast( "max_relay_range_cm", 1.0f );
		c.rumorHopConfidenceDecay = r.requireFloat( "rumor_hop_confidence_decay", 0.05f, 1.0f );
		c.rumorHopUncertaintyAddCm = r.requireFloatAtLeast( "rumor_hop_uncertainty_add_cm", 0.0f );
		c.rumorHopUncertaintyGrowth = r.requireFloatAtLeast( "rumor_hop_uncertainty_growth", 0.0f );
		c.heardCueUncertaintyCm = r.requireFloatAtLeast( "heard_cue_uncertainty_cm", 0.0f );
		c.smelledTrailUncertaintyCm = r.requireFloatAtLeast( "smelled_trail_uncertainty_cm", 0.0f );
		c.paranoiaSeverityBoost = r.requireFloat( "paranoia_severity_boost", 0.0f, 1.0f );
		c.paranoiaEscalationThreshold = r.requireFloat( "paranoia_escalation_threshold", 0.05f, 1.0f );
		c.skepticismConfidencePenalty = r.requireFloat( "skepticism_confidence_penalty", 0.0f, 1.0f );
		c.dismissBeliefConfidenceThreshold =
			r.requireFloat( "dismiss_belief_confidence_threshold", 0.01f, 0.99f );
		c.minRetainedConfidence = r.requireFloat( "min_retained_confidence", 0.001f, 0.99f );
		c.directBeliefDecayPerSec = r.requireFloatAtLeast( "direct_belief_decay_per_sec", 0.0f );
		c.rumorBeliefDecayPerSec = r.requireFloatAtLeast( "rumor_belief_decay_per_sec", 0.0f );
		c.buddyCheckInTimeoutSec = r.requireFloatAtLeast( "buddy_check_in_timeout_sec", 0.1f );
		c.clueInvestigationConfidenceMin = r.requireFloat( "clue_investigation_confidence_min", 0.01f, 1.0f );
		c.tomDefaultFovHalfAngleDeg = r.requireFloat( "tom_default_fov_half_angle_deg", 1.0f, 180.0f );
		c.tomDefaultPeripheralHalfAngleDeg =
			r.requireFloat( "tom_default_peripheral_half_angle_deg", 1.0f, 180.0f );
		c.tomDefaultSightRangeCm = r.requireFloatAtLeast( "tom_default_sight_range_cm", 10.0f );
		c.tomWaitTurnAngleDeg = r.requireFloat( "tom_wait_turn_angle_deg", 1.0f, 180.0f );
		c.tomWaitTurnRangeCm = r.requireFloatAtLeast( "tom_wait_turn_range_cm", 10.0f );
		c.tomFakeRetreatMinRangeCm = r.requireFloatAtLeast( "tom_fake_retreat_min_range_cm", 0.0f );
		c.tomFakeRetreatMaxRangeCm = r.requireFloatAtLeast( "tom_fake_retreat_max_range_cm", 10.0f );
		c.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		c.ueReferenceBytesPerNpc = r.requireUintAtLeast( "ue_reference_bytes_per_npc", 64u );

		if ( r.ok() && c.minRetainedConfidence > c.dismissBeliefConfidenceThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_retained_confidence",
					"min_retained_confidence must be <= dismiss_belief_confidence_threshold" );
		}
		if ( r.ok() && c.tomDefaultFovHalfAngleDeg > c.tomDefaultPeripheralHalfAngleDeg ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "tom_default_fov_half_angle_deg",
					"tom_default_fov_half_angle_deg must be <= tom_default_peripheral_half_angle_deg" );
		}
		if ( r.ok() && c.tomFakeRetreatMinRangeCm > c.tomFakeRetreatMaxRangeCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "tom_fake_retreat_min_range_cm",
					"tom_fake_retreat_min_range_cm must be <= tom_fake_retreat_max_range_cm" );
		}

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<BeliefAndTheoryOfMindConfig>( std::move( st ).error() );
		return engine::core::configOk<BeliefAndTheoryOfMindConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const BeliefAndTheoryOfMindConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<BeliefAndTheoryOfMindConfig>( "AI/Character/BeliefAndTheoryOfMind" );
	}
};

// ============================================================================
// Core Enums, Flags & Compact PODs
// ============================================================================
inline constexpr uint32_t kInvalidBeliefSlot = UINT32_MAX;
inline constexpr uint32_t kBeliefHashBuckets = 512u;
inline constexpr uint32_t kBeliefHashMask = kBeliefHashBuckets - 1u;
inline constexpr float kBeliefDegToRad = 0.01745329251994329577f;
inline constexpr float kBeliefRadToDeg = 57.2957795130823208768f;
inline constexpr float kBeliefTwoPi = 6.28318530717958647692f;

enum class BeliefFactKind : uint8_t {
	None = 0u,
	HostileLocation = 1u,
	MissingAlly = 2u,
	ExtinguishedLight = 3u,
	OpenedDoor = 4u,
	BloodOrTracks = 5u,
	AmbushSuspected = 6u,
	SafeZone = 7u,
};

enum class BeliefProvenance : uint8_t {
	SawDirectly = 0u,
	HeardCue = 1u,
	SmelledTrail = 2u,
	ToldByAlly = 3u,
	InferredFromClue = 4u,
};

enum class InvestigationTaskKind : uint8_t {
	None = 0u,
	FollowTracks = 1u,
	RelightTorch = 2u,
	CheckLastSeen = 3u,
	SplitSearchSweep = 4u,
};

enum class RelayOutcome : uint8_t {
	RejectedInvalid = 0u,
	RejectedOutOfRange = 1u,
	RejectedMaxHops = 2u,
	DismissedBySkeptic = 3u,
	IgnoredWeakerThanKnown = 4u,
	Accepted = 5u,
	EscalatedByParanoia = 6u,
};

namespace belief_flags {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kActive = 1u << 0u;
inline constexpr uint8_t kEscalated = 1u << 1u;
inline constexpr uint8_t kDeduced = 1u << 2u;
inline constexpr uint8_t kPinned = 1u << 3u;
} // namespace belief_flags

namespace tom_tags {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kTargetUnawareOfMe = 1u << 0u;
inline constexpr uint8_t kWaitUntilTargetTurnsAway = 1u << 1u;
inline constexpr uint8_t kFakeRetreatViable = 1u << 2u;
inline constexpr uint8_t kMyPositionCompromised = 1u << 3u;
} // namespace tom_tags

struct SubjectiveBelief {
	uint32_t subjectId = 0u;
	float posX = 0.0f;
	float posY = 0.0f;
	float posZ = 0.0f;
	float timestampSec = 0.0f;
	Unit16 confidence01{};
	uint16_t uncertaintyCm = 0u;
	BeliefFactKind factKind = BeliefFactKind::None;
	BeliefProvenance provenance = BeliefProvenance::SawDirectly;
	uint8_t distortionHops = 0u;
	uint8_t flags = belief_flags::kActive;

	[[nodiscard]] V3 posCm() const noexcept { return V3{ posX, posY, posZ }; }
	void setPosCm( V3 p ) noexcept {
		posX = p.x;
		posY = p.y;
		posZ = p.z;
	}
};
static_assert( sizeof( SubjectiveBelief ) == 28u );
static_assert( std::is_trivially_copyable_v<SubjectiveBelief> );

struct InvestigationTask {
	uint32_t observerEntityId = 0u;
	uint32_t subjectId = 0u;
	float targetX = 0.0f;
	float targetY = 0.0f;
	float targetZ = 0.0f;
	float urgency01 = 0.0f;
	InvestigationTaskKind kind = InvestigationTaskKind::None;
	BeliefFactKind triggerFact = BeliefFactKind::None;
	uint8_t splitSweepSector = 0u;
	uint8_t reserved = 0u;

	[[nodiscard]] V3 targetPosCm() const noexcept { return V3{ targetX, targetY, targetZ }; }
	void setTargetPosCm( V3 p ) noexcept {
		targetX = p.x;
		targetY = p.y;
		targetZ = p.z;
	}
};
static_assert( sizeof( InvestigationTask ) == 28u );

struct TargetKnowledgeQuery {
	uint32_t observerEntityId = 0u;
	uint32_t targetEntityId = 0u;
	V3 observerPosCm{ 0.0f, 0.0f, 0.0f };
	V3 targetEyePosCm{ 0.0f, 0.0f, 0.0f };
	V3 targetForwardDir{ 1.0f, 0.0f, 0.0f };
	float targetFovHalfAngleDeg = 0.0f;		   // 0 = use config default
	float targetPeripheralHalfAngleDeg = 0.0f; // 0 = use config default
	float targetMaxSightRangeCm = 0.0f;		   // 0 = use config default
	bool isOccluded = false;
	bool observerPreviouslySpotted = false;
	bool observerRetreating = false;
};

struct TargetKnowledgeEstimate {
	uint32_t observerEntityId = 0u;
	uint32_t targetEntityId = 0u;
	float targetAwarenessOfMe01 = 0.0f;
	float angleFromTargetForwardDeg = 0.0f;
	float distanceCm = 0.0f;
	uint8_t tomTagMask = tom_tags::kNone;
	uint8_t hasLineOfSightToMe = 0u;
	uint8_t targetFacingMe = 0u;
	uint8_t reserved = 0u;

	[[nodiscard]] bool hasTag( uint8_t tag ) const noexcept { return ( tomTagMask & tag ) != 0u; }
};
static_assert( sizeof( TargetKnowledgeEstimate ) == 24u );

struct RelayResult {
	RelayOutcome outcome = RelayOutcome::RejectedInvalid;
	SubjectiveBelief transmittedBelief{};
};

// ============================================================================
// Standalone Composable SubjectiveBeliefBank:
//   8 Inline Fast-Path Slots + Optional Overflow Vector (Zero Hard Cap!)
// ============================================================================
class SubjectiveBeliefBank {
public:
	static constexpr uint32_t kInlineFastPathCapacity = 8u;

private:
	std::array<SubjectiveBelief, kInlineFastPathCapacity> inlineSlots_{};
	std::vector<SubjectiveBelief> overflowSlots_{};
	uint32_t count_ = 0u;
	uint32_t maxBeliefs_ = kInlineFastPathCapacity;

	[[nodiscard]] static float beliefSalience( const SubjectiveBelief& b, float nowSec ) noexcept {
		const float age = std::max( 0.0f, nowSec - b.timestampSec );
		const float recency = 1.0f / ( 1.0f + age * 0.05f );
		const float directBonus = ( b.provenance == BeliefProvenance::SawDirectly ) ? 1.25f : 1.0f;
		const float hopPenalty = 1.0f / ( 1.0f + 0.25f * float( b.distortionHops ) );
		return b.confidence01.value() * recency * directBonus * hopPenalty;
	}

	[[nodiscard]] SubjectiveBelief& slotMut( uint32_t idx ) noexcept {
		return ( idx < kInlineFastPathCapacity ) ? inlineSlots_[idx]
												 : overflowSlots_[idx - kInlineFastPathCapacity];
	}

public:
	explicit SubjectiveBeliefBank( uint32_t maxBeliefs = kInlineFastPathCapacity ) noexcept
		: maxBeliefs_( std::max( 1u, maxBeliefs ) ) {}

	void setMaxBeliefs( uint32_t maxBeliefs ) {
		maxBeliefs_ = std::max( 1u, maxBeliefs );
		if ( count_ > maxBeliefs_ ) {
			count_ = maxBeliefs_;
			if ( count_ <= kInlineFastPathCapacity )
				overflowSlots_.clear();
			else
				overflowSlots_.resize( count_ - kInlineFastPathCapacity );
		}
	}

	void reserveCapacity( uint32_t limit ) {
		maxBeliefs_ = std::max( 1u, limit );
		if ( maxBeliefs_ > kInlineFastPathCapacity )
			overflowSlots_.reserve( maxBeliefs_ - kInlineFastPathCapacity );
	}

	void clear() noexcept {
		count_ = 0u;
		overflowSlots_.clear();
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t maxBeliefs() const noexcept { return maxBeliefs_; }
	[[nodiscard]] uint32_t inlineCount() const noexcept { return std::min( count_, kInlineFastPathCapacity ); }
	[[nodiscard]] uint32_t overflowCount() const noexcept {
		return ( count_ > kInlineFastPathCapacity ) ? ( count_ - kInlineFastPathCapacity ) : 0u;
	}

	[[nodiscard]] const SubjectiveBelief& at( uint32_t idx ) const noexcept {
		return ( idx < kInlineFastPathCapacity ) ? inlineSlots_[idx]
												 : overflowSlots_[idx - kInlineFastPathCapacity];
	}

	[[nodiscard]] const SubjectiveBelief* find( uint32_t subjectId, BeliefFactKind kind ) const noexcept {
		for ( uint32_t i = 0u; i < count_; ++i ) {
			const SubjectiveBelief& b = at( i );
			if ( b.subjectId == subjectId && b.factKind == kind )
				return &b;
		}
		return nullptr;
	}

	bool upsert( const SubjectiveBelief& incoming, float nowSec ) {
		for ( uint32_t i = 0u; i < count_; ++i ) {
			SubjectiveBelief& existing = slotMut( i );
			if ( existing.subjectId == incoming.subjectId && existing.factKind == incoming.factKind ) {
				const bool incomingStronger =
					( incoming.provenance == BeliefProvenance::SawDirectly &&
					  existing.provenance != BeliefProvenance::SawDirectly ) ||
					( incoming.timestampSec >= existing.timestampSec &&
					  incoming.confidence01.value() + 0.05f >= existing.confidence01.value() ) ||
					( incoming.confidence01.value() > existing.confidence01.value() + 0.10f );
				if ( !incomingStronger )
					return false;
				existing = incoming;
				return true;
			}
		}

		if ( count_ < maxBeliefs_ ) {
			if ( count_ < kInlineFastPathCapacity ) {
				inlineSlots_[count_] = incoming;
			} else {
				const size_t ovIdx = size_t( count_ - kInlineFastPathCapacity );
				if ( ovIdx < overflowSlots_.size() )
					overflowSlots_[ovIdx] = incoming;
				else
					overflowSlots_.push_back( incoming );
			}
			++count_;
			return true;
		}

		uint32_t victimIdx = 0u;
		float minSal = beliefSalience( at( 0u ), nowSec );
		for ( uint32_t i = 1u; i < count_; ++i ) {
			const float sal = beliefSalience( at( i ), nowSec );
			if ( sal < minSal ) {
				minSal = sal;
				victimIdx = i;
			}
		}
		if ( beliefSalience( incoming, nowSec ) >= minSal ) {
			slotMut( victimIdx ) = incoming;
			return true;
		}
		return false;
	}
};

// ============================================================================
// High-Density Multi-NPC Belief, Rumor Distortion & Theory-of-Mind World
// ============================================================================
struct BeliefAgentDesc {
	uint32_t entityId = 0u;
	uint32_t buddyEntityId = 0u;
	V3 posCm{ 0.0f, 0.0f, 0.0f };
	float forwardYawRad = 0.0f;
	float paranoiaBias = 0.25f;
	float skepticismBias = 0.25f;
	float lastBuddyCheckInSec = 0.0f;
};

namespace belief_detail {

[[nodiscard]] inline uint64_t hashMix64( uint64_t x ) noexcept {
	x += 0x9e3779b97f4a7c15ull;
	x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ull;
	x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebull;
	return x ^ ( x >> 31 );
}

[[nodiscard]] inline float hashToUnitSigned( uint64_t h ) noexcept {
	const uint32_t bits = static_cast<uint32_t>( h & 0x00FFFFFFu );
	return ( static_cast<float>( bits ) * ( 2.0f / 16777215.0f ) ) - 1.0f;
}

[[nodiscard]] inline float normalizeAngleRad( float a ) noexcept {
	constexpr float kPi = 3.14159265358979323846f;
	if ( !std::isfinite( a ) )
		return 0.0f;
	if ( a >= -kPi && a <= kPi )
		return a;
	a = std::fmod( a + kPi, kBeliefTwoPi );
	if ( a < 0.0f )
		a += kBeliefTwoPi;
	return a - kPi;
}

[[nodiscard]] inline int16_t encodeYawQ( float rad ) noexcept {
	const float a = normalizeAngleRad( rad );
	const float scaled = a * 10000.0f;
	return static_cast<int16_t>( std::clamp( scaled, -32767.0f, 32767.0f ) );
}

[[nodiscard]] inline float decodeYawQ( int16_t q ) noexcept {
	return static_cast<float>( q ) * 0.0001f;
}

} // namespace belief_detail

class BeliefAndTheoryOfMindWorld {
public:
	struct AgentState {
		uint32_t entityId = 0u;
		uint32_t buddyEntityId = 0u;
		float posX = 0.0f;
		float posY = 0.0f;
		float posZ = 0.0f;
		float lastBuddyCheckInSec = 0.0f;
		uint32_t beliefHead = kInvalidBeliefSlot;
		int16_t forwardYawQ = 0;
		Unit16 paranoiaBias{};
		Unit16 skepticismBias{};
		uint16_t beliefCount = 0u;
		uint8_t tomTagMask = tom_tags::kNone;
		InvestigationTaskKind pendingTask = InvestigationTaskKind::None;
		uint8_t taskUrgencyQ8 = 0u;
		uint8_t flags = 0u;
	};
	static_assert( sizeof( AgentState ) == 40u );

	struct BeliefNode {
		SubjectiveBelief belief{};
		uint32_t nextNode = kInvalidBeliefSlot;
	};
	static_assert( sizeof( BeliefNode ) == 32u );

private:
	static constexpr uint8_t kAgentFlagActive = 1u << 0u;
	static constexpr uint8_t kAgentFlagHasBuddy = 1u << 1u;

	BeliefAndTheoryOfMindConfig cfg_{};
	std::vector<AgentState> agents_{};
	std::vector<int32_t> hashNext_{};
	std::array<int32_t, kBeliefHashBuckets> hashBuckets_{};
	std::vector<BeliefNode> beliefPool_{};
	// Signed 16-bit sub-LSB remainder paired with each BeliefNode's Unit16 confidence01, giving exact
	// 32-bit fixed-point decay precision [0, 65535*65536] (eliminates high-tick-rate decay freeze while
	// keeping SubjectiveBelief == 28 B and BeliefNode == 32 B unchanged!).
	std::vector<int16_t> beliefConfFrac_{};
	uint32_t freeListHead_ = kInvalidBeliefSlot;
	uint32_t poolUsedHighWater_ = 0u;

	static constexpr uint32_t kMaxConfidenceQ32 = 65535u * 65536u;

	[[nodiscard]] static constexpr uint32_t unpackConfidenceQ32( Unit16 u16, int16_t frac ) noexcept {
		const int64_t combined = ( static_cast<int64_t>( u16.raw ) << 16u ) + static_cast<int64_t>( frac );
		if ( combined <= 0 )
			return 0u;
		if ( combined >= static_cast<int64_t>( kMaxConfidenceQ32 ) )
			return kMaxConfidenceQ32;
		return static_cast<uint32_t>( combined );
	}

	static constexpr void packConfidenceQ32( uint32_t raw32, Unit16& outU16, int16_t& outFrac ) noexcept {
		const uint32_t clamped = ( raw32 > kMaxConfidenceQ32 ) ? kMaxConfidenceQ32 : raw32;
		const uint32_t rounded = ( clamped + 32768u ) >> 16u;
		outU16.raw = static_cast<uint16_t>( rounded );
		const int64_t diff = static_cast<int64_t>( clamped ) - ( static_cast<int64_t>( rounded ) << 16u );
		outFrac = static_cast<int16_t>( diff );
	}

	static void encodeConfidenceQ32( float v, Unit16& outU16, int16_t& outFrac ) noexcept {
		if ( !( v > 0.0f ) ) {
			outU16.raw = 0u;
			outFrac = 0;
			return;
		}
		if ( v >= 1.0f ) {
			outU16.raw = 65535u;
			outFrac = 0;
			return;
		}
		const double scaled = static_cast<double>( v ) * static_cast<double>( kMaxConfidenceQ32 );
		const uint32_t raw32 = static_cast<uint32_t>(
			std::clamp( std::llround( scaled ), 0LL, static_cast<long long>( kMaxConfidenceQ32 ) ) );
		packConfidenceQ32( raw32, outU16, outFrac );
	}

	[[nodiscard]] static uint32_t hashBucket( uint32_t entityId ) noexcept {
		return ( ( entityId * 2654435761u ) >> 16u ) & kBeliefHashMask;
	}

	[[nodiscard]] static float computeSalience( const SubjectiveBelief& b, float nowSec ) noexcept {
		const float age = std::max( 0.0f, nowSec - b.timestampSec );
		const float recency = 1.0f / ( 1.0f + age * 0.05f );
		const float directBonus = ( b.provenance == BeliefProvenance::SawDirectly ) ? 1.25f : 1.0f;
		const float hopPenalty = 1.0f / ( 1.0f + 0.25f * float( b.distortionHops ) );
		return b.confidence01.value() * recency * directBonus * hopPenalty;
	}

	[[nodiscard]] uint32_t allocateBeliefNode() {
		if ( freeListHead_ != kInvalidBeliefSlot ) {
			const uint32_t idx = freeListHead_;
			freeListHead_ = beliefPool_[idx].nextNode;
			beliefPool_[idx].nextNode = kInvalidBeliefSlot;
			beliefConfFrac_[idx] = 0;
			return idx;
		}
		if ( poolUsedHighWater_ < static_cast<uint32_t>( beliefPool_.size() ) ) {
			const uint32_t idx = poolUsedHighWater_++;
			beliefPool_[idx].nextNode = kInvalidBeliefSlot;
			beliefConfFrac_[idx] = 0;
			return idx;
		}
		const uint32_t idx = static_cast<uint32_t>( beliefPool_.size() );
		beliefPool_.push_back( BeliefNode{} );
		beliefConfFrac_.push_back( 0 );
		poolUsedHighWater_ = idx + 1u;
		return idx;
	}

	void releaseBeliefNode( uint32_t idx ) noexcept {
		beliefPool_[idx].belief.flags = belief_flags::kNone;
		beliefConfFrac_[idx] = 0;
		beliefPool_[idx].nextNode = freeListHead_;
		freeListHead_ = idx;
	}

	bool upsertBeliefInternal( uint32_t agentSlot, const SubjectiveBelief& incoming, float nowSec,
							   bool allowPoolGrowth, int16_t incomingConfFrac = 0 ) {
		AgentState& a = agents_[agentSlot];
		uint32_t cur = a.beliefHead;
		while ( cur != kInvalidBeliefSlot ) {
			SubjectiveBelief& ex = beliefPool_[cur].belief;
			if ( ex.subjectId == incoming.subjectId && ex.factKind == incoming.factKind ) {
				const bool directBeatsIndirect = ( incoming.provenance == BeliefProvenance::SawDirectly &&
												   ex.provenance != BeliefProvenance::SawDirectly );
				const bool indirectOverDirect =
					( incoming.provenance != BeliefProvenance::SawDirectly &&
					  ex.provenance == BeliefProvenance::SawDirectly && ( nowSec - ex.timestampSec ) < 15.0f );
				if ( indirectOverDirect && incoming.confidence01.value() <= ex.confidence01.value() )
					return false;
				if ( directBeatsIndirect ||
					 ( incoming.timestampSec >= ex.timestampSec &&
					   incoming.confidence01.value() + 0.05f >= ex.confidence01.value() ) ||
					 incoming.confidence01.value() > ex.confidence01.value() + 0.10f ) {
					ex = incoming;
					beliefConfFrac_[cur] = incomingConfFrac;
					return true;
				}
				return false;
			}
			cur = beliefPool_[cur].nextNode;
		}

		const bool hasFreePoolSlot = ( freeListHead_ != kInvalidBeliefSlot ) ||
									 ( poolUsedHighWater_ < static_cast<uint32_t>( beliefPool_.size() ) );
		if ( a.beliefCount < cfg_.maxBeliefsPerNpc && ( hasFreePoolSlot || allowPoolGrowth ) ) {
			const uint32_t nodeIdx = allocateBeliefNode();
			beliefPool_[nodeIdx].belief = incoming;
			beliefConfFrac_[nodeIdx] = incomingConfFrac;
			beliefPool_[nodeIdx].nextNode = a.beliefHead;
			a.beliefHead = nodeIdx;
			++a.beliefCount;
			return true;
		}

		if ( a.beliefHead == kInvalidBeliefSlot ) {
			if ( !allowPoolGrowth && !hasFreePoolSlot )
				return false;
			const uint32_t nodeIdx = allocateBeliefNode();
			beliefPool_[nodeIdx].belief = incoming;
			beliefConfFrac_[nodeIdx] = incomingConfFrac;
			beliefPool_[nodeIdx].nextNode = kInvalidBeliefSlot;
			a.beliefHead = nodeIdx;
			a.beliefCount = 1u;
			return true;
		}

		uint32_t victimNode = a.beliefHead;
		float minSal = computeSalience( beliefPool_[victimNode].belief, nowSec );
		cur = beliefPool_[victimNode].nextNode;
		while ( cur != kInvalidBeliefSlot ) {
			const float sal = computeSalience( beliefPool_[cur].belief, nowSec );
			if ( sal < minSal ) {
				minSal = sal;
				victimNode = cur;
			}
			cur = beliefPool_[cur].nextNode;
		}
		if ( computeSalience( incoming, nowSec ) >= minSal ) {
			beliefPool_[victimNode].belief = incoming;
			beliefConfFrac_[victimNode] = incomingConfFrac;
			return true;
		}
		return false;
	}

public:
	BeliefAndTheoryOfMindWorld() { init( BeliefAndTheoryOfMindConfig{} ); }
	explicit BeliefAndTheoryOfMindWorld( const BeliefAndTheoryOfMindConfig& cfg ) { init( cfg ); }

	void init( const BeliefAndTheoryOfMindConfig& cfg ) {
		cfg_ = cfg;
		agents_.clear();
		agents_.reserve( cfg_.maxNpcs );
		hashNext_.clear();
		hashNext_.reserve( cfg_.maxNpcs );
		hashBuckets_.fill( -1 );

		const size_t initialPool =
			std::max<size_t>( size_t( cfg_.maxBeliefsPerNpc ),
							  static_cast<size_t>( std::ceil( double( cfg_.maxNpcs ) *
															  double( cfg_.initialBeliefPoolSlotsPerNpc ) ) ) );
		beliefPool_.clear();
		beliefPool_.resize( initialPool );
		beliefConfFrac_.assign( initialPool, 0 );
		freeListHead_ = kInvalidBeliefSlot;
		poolUsedHighWater_ = 0u;
	}

	void clear() noexcept {
		agents_.clear();
		hashNext_.clear();
		hashBuckets_.fill( -1 );
		freeListHead_ = kInvalidBeliefSlot;
		poolUsedHighWater_ = 0u;
	}

	[[nodiscard]] uint32_t registerNpc( const BeliefAgentDesc& desc ) {
		const uint32_t slot = static_cast<uint32_t>( agents_.size() );
		AgentState a{};
		a.entityId = desc.entityId;
		a.buddyEntityId = desc.buddyEntityId;
		a.posX = desc.posCm.x;
		a.posY = desc.posCm.y;
		a.posZ = desc.posCm.z;
		a.lastBuddyCheckInSec = desc.lastBuddyCheckInSec;
		a.beliefHead = kInvalidBeliefSlot;
		a.forwardYawQ = belief_detail::encodeYawQ( desc.forwardYawRad );
		a.paranoiaBias = desc.paranoiaBias;
		a.skepticismBias = desc.skepticismBias;
		a.beliefCount = 0u;
		a.tomTagMask = tom_tags::kNone;
		a.pendingTask = InvestigationTaskKind::None;
		a.taskUrgencyQ8 = 0u;
		a.flags = kAgentFlagActive | ( desc.buddyEntityId != 0u ? kAgentFlagHasBuddy : 0u );
		agents_.push_back( a );

		const uint32_t bucket = hashBucket( desc.entityId );
		hashNext_.push_back( hashBuckets_[bucket] );
		hashBuckets_[bucket] = static_cast<int32_t>( slot );
		return slot;
	}

	[[nodiscard]] uint32_t findNpcSlot( uint32_t entityId ) const noexcept {
		int32_t idx = hashBuckets_[hashBucket( entityId )];
		while ( idx >= 0 ) {
			const uint32_t u = static_cast<uint32_t>( idx );
			if ( agents_[u].entityId == entityId )
				return u;
			idx = hashNext_[u];
		}
		return kInvalidBeliefSlot;
	}

	void updateNpcTransform( uint32_t slot, V3 posCm, float forwardYawRad ) noexcept {
		if ( slot >= agents_.size() )
			return;
		agents_[slot].posX = posCm.x;
		agents_[slot].posY = posCm.y;
		agents_[slot].posZ = posCm.z;
		agents_[slot].forwardYawQ = belief_detail::encodeYawQ( forwardYawRad );
	}

	void recordBuddyCheckIn( uint32_t slot, float nowSec ) noexcept {
		if ( slot < agents_.size() )
			agents_[slot].lastBuddyCheckInSec = nowSec;
	}

	// Records a direct observation, sensory cue, or deduced belief on a single NPC.
	bool recordBelief( uint32_t agentSlot, uint32_t subjectId, BeliefFactKind factKind,
					   BeliefProvenance provenance, V3 posCm, float confidence01, float timestampSec,
					   uint16_t explicitUncertaintyCm = UINT16_MAX ) {
		if ( agentSlot >= agents_.size() || factKind == BeliefFactKind::None )
			return false;
		SubjectiveBelief b{};
		b.subjectId = subjectId;
		b.setPosCm( posCm );
		b.timestampSec = timestampSec;
		int16_t confFrac = 0;
		encodeConfidenceQ32( std::clamp( confidence01, 0.0f, 1.0f ), b.confidence01, confFrac );
		b.factKind = factKind;
		b.provenance = provenance;
		b.distortionHops = 0u;
		b.flags = belief_flags::kActive |
				  ( provenance == BeliefProvenance::InferredFromClue ? belief_flags::kDeduced : 0u );

		if ( explicitUncertaintyCm != UINT16_MAX ) {
			b.uncertaintyCm = explicitUncertaintyCm;
		} else {
			switch ( provenance ) {
				case BeliefProvenance::SawDirectly:
					b.uncertaintyCm = 0u;
					break;
				case BeliefProvenance::HeardCue:
					b.uncertaintyCm =
						static_cast<uint16_t>( std::clamp( cfg_.heardCueUncertaintyCm, 0.0f, 65535.0f ) );
					break;
				case BeliefProvenance::SmelledTrail:
					b.uncertaintyCm =
						static_cast<uint16_t>( std::clamp( cfg_.smelledTrailUncertaintyCm, 0.0f, 65535.0f ) );
					break;
				case BeliefProvenance::ToldByAlly:
					b.uncertaintyCm =
						static_cast<uint16_t>( std::clamp( cfg_.rumorHopUncertaintyAddCm, 0.0f, 65535.0f ) );
					break;
				case BeliefProvenance::InferredFromClue:
					b.uncertaintyCm = static_cast<uint16_t>(
						std::clamp( cfg_.heardCueUncertaintyCm * 0.5f, 0.0f, 65535.0f ) );
					break;
			}
		}
		return upsertBeliefInternal( agentSlot, b, timestampSec, true, confFrac );
	}

	[[nodiscard]] const SubjectiveBelief* findBelief( uint32_t agentSlot, uint32_t subjectId,
													  BeliefFactKind kind ) const noexcept {
		if ( agentSlot >= agents_.size() )
			return nullptr;
		uint32_t cur = agents_[agentSlot].beliefHead;
		while ( cur != kInvalidBeliefSlot ) {
			const SubjectiveBelief& b = beliefPool_[cur].belief;
			if ( b.subjectId == subjectId && b.factKind == kind )
				return &b;
			cur = beliefPool_[cur].nextNode;
		}
		return nullptr;
	}

	[[nodiscard]] const SubjectiveBelief* findStrongestBeliefForSubject( uint32_t agentSlot,
																		 uint32_t subjectId ) const noexcept {
		if ( agentSlot >= agents_.size() )
			return nullptr;
		const SubjectiveBelief* best = nullptr;
		uint32_t cur = agents_[agentSlot].beliefHead;
		while ( cur != kInvalidBeliefSlot ) {
			const SubjectiveBelief& b = beliefPool_[cur].belief;
			if ( b.subjectId == subjectId &&
				 ( !best || b.confidence01.value() > best->confidence01.value() ) ) {
				best = &b;
			}
			cur = beliefPool_[cur].nextNode;
		}
		return best;
	}

	[[nodiscard]] uint32_t beliefCount( uint32_t agentSlot ) const noexcept {
		return agentSlot < agents_.size() ? uint32_t( agents_[agentSlot].beliefCount ) : 0u;
	}

	[[nodiscard]] SubjectiveBeliefBank exportBeliefBank( uint32_t agentSlot ) const {
		SubjectiveBeliefBank bank( cfg_.maxBeliefsPerNpc );
		if ( agentSlot >= agents_.size() )
			return bank;
		bank.reserveCapacity( cfg_.maxBeliefsPerNpc );
		uint32_t cur = agents_[agentSlot].beliefHead;
		while ( cur != kInvalidBeliefSlot ) {
			(void)bank.upsert( beliefPool_[cur].belief, beliefPool_[cur].belief.timestampSec );
			cur = beliefPool_[cur].nextNode;
		}
		return bank;
	}

	// Telephone-game rumor transmission between two allies (never omniscient!):
	// decays precision, increments distortionHops, perturbs position within
	// uncertainty envelope, and biases acceptance/escalation by receiver traits.
	[[nodiscard]] RelayResult relayBeliefToAlly( uint32_t speakerSlot, uint32_t listenerSlot,
												 uint32_t subjectId, BeliefFactKind factKind, float nowSec,
												 bool enforceRange = true, uint32_t deterministicSalt = 0u ) {
		RelayResult res{};
		if ( speakerSlot >= agents_.size() || listenerSlot >= agents_.size() || speakerSlot == listenerSlot ) {
			res.outcome = RelayOutcome::RejectedInvalid;
			return res;
		}
		const AgentState& speaker = agents_[speakerSlot];
		const AgentState& listener = agents_[listenerSlot];

		if ( enforceRange ) {
			const float dx = speaker.posX - listener.posX;
			const float dy = speaker.posY - listener.posY;
			const float dz = speaker.posZ - listener.posZ;
			const float distSq = dx * dx + dy * dy + dz * dz;
			if ( distSq > cfg_.maxRelayRangeCm * cfg_.maxRelayRangeCm ) {
				res.outcome = RelayOutcome::RejectedOutOfRange;
				return res;
			}
		}

		const SubjectiveBelief* src = findBelief( speakerSlot, subjectId, factKind );
		if ( !src ) {
			res.outcome = RelayOutcome::RejectedInvalid;
			return res;
		}
		if ( uint32_t( src->distortionHops ) >= cfg_.maxRumorHops ) {
			res.outcome = RelayOutcome::RejectedMaxHops;
			return res;
		}

		SubjectiveBelief relayed = *src;
		const uint8_t nextHops = static_cast<uint8_t>( std::min<uint32_t>( 255u, src->distortionHops + 1u ) );
		relayed.distortionHops = nextHops;
		relayed.provenance = BeliefProvenance::ToldByAlly;
		relayed.timestampSec = nowSec;

		const float hopAddCm =
			cfg_.rumorHopUncertaintyAddCm * ( 1.0f + cfg_.rumorHopUncertaintyGrowth * float( nextHops - 1u ) );
		const float newUncCm = std::min( 65535.0f, float( src->uncertaintyCm ) + hopAddCm );
		relayed.uncertaintyCm = static_cast<uint16_t>( newUncCm + 0.5f );

		// Deterministic positional drift proportional to added hop uncertainty.
		const uint64_t seed = ( uint64_t( speaker.entityId ) << 32u ) ^ uint64_t( listener.entityId ) ^
							  ( uint64_t( subjectId ) * 0x9e3779b97f4a7c15ull ) ^
							  ( uint64_t( nextHops ) << 8u ) ^ uint64_t( deterministicSalt );
		const uint64_t h1 = belief_detail::hashMix64( seed );
		const uint64_t h2 = belief_detail::hashMix64( h1 );
		const float driftMag = hopAddCm * 0.65f;
		const float angle = belief_detail::hashToUnitSigned( h1 ) * 3.14159265358979323846f;
		const float radiusScale = 0.35f + 0.65f * std::abs( belief_detail::hashToUnitSigned( h2 ) );
		relayed.posX += std::cos( angle ) * driftMag * radiusScale;
		relayed.posY += std::sin( angle ) * driftMag * radiusScale;

		// Receiver cognitive bias: skepticism discounts secondhand weak cues;
		// paranoia amplifies threat severity and escalates ambiguous clues.
		const float paranoia = listener.paranoiaBias.value();
		const float skepticism = listener.skepticismBias.value();
		const bool weakSource = ( src->provenance == BeliefProvenance::HeardCue ||
								  src->provenance == BeliefProvenance::ToldByAlly ||
								  src->provenance == BeliefProvenance::SmelledTrail );
		const float baseConf = src->confidence01.value() * cfg_.rumorHopConfidenceDecay;
		const float skepticismDrop =
			skepticism * cfg_.skepticismConfidencePenalty * ( weakSource ? 1.15f : 0.70f );
		const float paranoiaBoost = paranoia * cfg_.paranoiaSeverityBoost;
		const float adjustedConf = std::clamp( baseConf + paranoiaBoost - skepticismDrop, 0.0f, 1.0f );
		int16_t relayedConfFrac = 0;
		encodeConfidenceQ32( adjustedConf, relayed.confidence01, relayedConfFrac );

		if ( adjustedConf < cfg_.dismissBeliefConfidenceThreshold ) {
			res.outcome = RelayOutcome::DismissedBySkeptic;
			res.transmittedBelief = relayed;
			return res;
		}

		bool escalated = false;
		if ( paranoia >= cfg_.paranoiaEscalationThreshold && paranoia > skepticism + 0.15f ) {
			if ( relayed.factKind == BeliefFactKind::ExtinguishedLight ||
				 relayed.factKind == BeliefFactKind::OpenedDoor ||
				 relayed.factKind == BeliefFactKind::BloodOrTracks ) {
				relayed.factKind = BeliefFactKind::AmbushSuspected;
				relayed.flags |= belief_flags::kEscalated;
				escalated = true;
			} else if ( relayed.factKind == BeliefFactKind::HostileLocation &&
						adjustedConf > src->confidence01.value() * cfg_.rumorHopConfidenceDecay + 0.05f ) {
				relayed.flags |= belief_flags::kEscalated;
				escalated = true;
			}
		}

		res.transmittedBelief = relayed;
		if ( !upsertBeliefInternal( listenerSlot, relayed, nowSec, true, relayedConfFrac ) ) {
			res.outcome = RelayOutcome::IgnoredWeakerThanKnown;
			return res;
		}
		res.outcome = escalated ? RelayOutcome::EscalatedByParanoia : RelayOutcome::Accepted;
		return res;
	}

	// Single-NPC deduction + missing-ally roll-call evaluation (zero steady-state allocs).
	[[nodiscard]] InvestigationTask evaluateDeductionsForAgent( uint32_t agentSlot, float nowSec,
																float dtSec ) noexcept {
		InvestigationTask task{};
		if ( agentSlot >= agents_.size() )
			return task;
		AgentState& a = agents_[agentSlot];
		task.observerEntityId = a.entityId;

		// 1. Decay existing beliefs (in-place, zero allocations, full 32-bit fixed-point precision so
		//    high tick rates 60-240 Hz match exact exp(-k * t) without Unit16 rounding freeze!).
		if ( dtSec > 0.0f ) {
			const double directFactor = std::exp( -static_cast<double>( cfg_.directBeliefDecayPerSec ) *
												  static_cast<double>( dtSec ) );
			const double rumorFactor = std::exp( -static_cast<double>( cfg_.rumorBeliefDecayPerSec ) *
												 static_cast<double>( dtSec ) );
			uint32_t cur = a.beliefHead;
			while ( cur != kInvalidBeliefSlot ) {
				SubjectiveBelief& b = beliefPool_[cur].belief;
				if ( ( b.flags & belief_flags::kPinned ) == 0u ) {
					const double decay =
						( b.provenance == BeliefProvenance::SawDirectly ) ? directFactor : rumorFactor;
					const uint32_t raw32 = unpackConfidenceQ32( b.confidence01, beliefConfFrac_[cur] );
					const double nextD = static_cast<double>( raw32 ) * decay;
					const uint32_t next32 = static_cast<uint32_t>(
						std::clamp( std::llround( nextD ), 0LL, static_cast<long long>( kMaxConfidenceQ32 ) ) );
					packConfidenceQ32( next32, b.confidence01, beliefConfFrac_[cur] );
				}
				cur = beliefPool_[cur].nextNode;
			}
		}

		// 2. Missing-ally roll-call check.
		bool hasMissingAlly = false;
		V3 missingPos{ a.posX, a.posY, a.posZ };
		float missingConf = 0.0f;
		if ( ( a.flags & kAgentFlagHasBuddy ) != 0u && a.buddyEntityId != 0u ) {
			const float elapsed = nowSec - a.lastBuddyCheckInSec;
			if ( elapsed >= cfg_.buddyCheckInTimeoutSec ) {
				const uint32_t buddySlot = findNpcSlot( a.buddyEntityId );
				if ( buddySlot != kInvalidBeliefSlot ) {
					missingPos =
						V3{ agents_[buddySlot].posX, agents_[buddySlot].posY, agents_[buddySlot].posZ };
				}
				const float overdueRatio =
					( elapsed - cfg_.buddyCheckInTimeoutSec ) / std::max( 1.0f, cfg_.buddyCheckInTimeoutSec );
				missingConf = std::clamp( 0.65f + overdueRatio * 0.30f, 0.60f, 0.98f );
				hasMissingAlly = true;

				// Update existing MissingAlly belief in-place if already present (zero pool contention!).
				uint32_t cur = a.beliefHead;
				bool updatedExisting = false;
				while ( cur != kInvalidBeliefSlot ) {
					SubjectiveBelief& b = beliefPool_[cur].belief;
					if ( b.subjectId == a.buddyEntityId && b.factKind == BeliefFactKind::MissingAlly ) {
						b.setPosCm( missingPos );
						b.timestampSec = nowSec;
						encodeConfidenceQ32( missingConf, b.confidence01, beliefConfFrac_[cur] );
						b.uncertaintyCm = static_cast<uint16_t>(
							std::clamp( cfg_.heardCueUncertaintyCm * 0.5f, 0.0f, 65535.0f ) );
						b.provenance = BeliefProvenance::InferredFromClue;
						b.flags |= belief_flags::kDeduced;
						updatedExisting = true;
						break;
					}
					cur = beliefPool_[cur].nextNode;
				}
				if ( !updatedExisting ) {
					SubjectiveBelief deduced{};
					deduced.subjectId = a.buddyEntityId;
					deduced.setPosCm( missingPos );
					deduced.timestampSec = nowSec;
					int16_t deducedFrac = 0;
					encodeConfidenceQ32( missingConf, deduced.confidence01, deducedFrac );
					deduced.uncertaintyCm = static_cast<uint16_t>(
						std::clamp( cfg_.heardCueUncertaintyCm * 0.5f, 0.0f, 65535.0f ) );
					deduced.factKind = BeliefFactKind::MissingAlly;
					deduced.provenance = BeliefProvenance::InferredFromClue;
					deduced.distortionHops = 0u;
					deduced.flags = belief_flags::kActive | belief_flags::kDeduced;
					(void)upsertBeliefInternal( agentSlot, deduced, nowSec, false, deducedFrac );
				}
			}
		}

		// 3. Synthesize highest-urgency investigation task from subjective beliefs.
		bool hasAmbush = false;
		bool hasSecondaryClue = false;
		uint32_t clueCount = 0u;
		float bestScore = 0.0f;
		InvestigationTaskKind bestKind = InvestigationTaskKind::None;
		BeliefFactKind bestTrigger = BeliefFactKind::None;
		uint32_t bestSubject = 0u;
		V3 bestPos{ a.posX, a.posY, a.posZ };

		uint32_t cur = a.beliefHead;
		while ( cur != kInvalidBeliefSlot ) {
			const SubjectiveBelief& b = beliefPool_[cur].belief;
			const float conf = b.confidence01.value();
			if ( conf >= cfg_.clueInvestigationConfidenceMin ) {
				InvestigationTaskKind candKind = InvestigationTaskKind::None;
				float priorityWeight = 0.0f;
				switch ( b.factKind ) {
					case BeliefFactKind::AmbushSuspected:
						hasAmbush = true;
						candKind = InvestigationTaskKind::SplitSearchSweep;
						priorityWeight = 1.35f;
						break;
					case BeliefFactKind::HostileLocation:
						candKind = InvestigationTaskKind::CheckLastSeen;
						priorityWeight = 1.20f;
						++clueCount;
						break;
					case BeliefFactKind::MissingAlly:
						hasMissingAlly = true;
						candKind = InvestigationTaskKind::CheckLastSeen;
						priorityWeight = 1.15f;
						break;
					case BeliefFactKind::BloodOrTracks:
						hasSecondaryClue = true;
						candKind = InvestigationTaskKind::FollowTracks;
						priorityWeight = 1.05f;
						++clueCount;
						break;
					case BeliefFactKind::ExtinguishedLight:
						hasSecondaryClue = true;
						candKind = InvestigationTaskKind::RelightTorch;
						priorityWeight = 0.95f;
						++clueCount;
						break;
					case BeliefFactKind::OpenedDoor:
						hasSecondaryClue = true;
						candKind = InvestigationTaskKind::CheckLastSeen;
						priorityWeight = 0.90f;
						++clueCount;
						break;
					case BeliefFactKind::SafeZone:
					case BeliefFactKind::None:
						break;
				}
				const float score = conf * priorityWeight;
				if ( candKind != InvestigationTaskKind::None && score > bestScore ) {
					bestScore = score;
					bestKind = candKind;
					bestTrigger = b.factKind;
					bestSubject = b.subjectId;
					bestPos = b.posCm();
				}
			}
			cur = beliefPool_[cur].nextNode;
		}

		// Compound deduction: MissingAlly + another corroborating clue -> SplitSearchSweep!
		if ( !hasAmbush && hasMissingAlly && ( hasSecondaryClue || clueCount >= 2u ) ) {
			bestKind = InvestigationTaskKind::SplitSearchSweep;
			bestScore = std::min( 1.0f, std::max( bestScore, missingConf ) * 1.15f );
		}

		task.kind = bestKind;
		task.triggerFact = bestTrigger;
		task.subjectId = bestSubject;
		task.setTargetPosCm( bestPos );
		task.urgency01 = std::clamp( bestScore, 0.0f, 1.0f );
		task.splitSweepSector = static_cast<uint8_t>( a.entityId & 3u );

		a.pendingTask = task.kind;
		a.taskUrgencyQ8 = static_cast<uint8_t>( std::clamp( task.urgency01 * 255.0f + 0.5f, 0.0f, 255.0f ) );
		return task;
	}

	// Sequential belief pruning (call outside parallel wave when reclaiming expired slots).
	uint32_t pruneExpiredBeliefs() noexcept {
		uint32_t pruned = 0u;
		for ( AgentState& a : agents_ ) {
			uint32_t prev = kInvalidBeliefSlot;
			uint32_t cur = a.beliefHead;
			while ( cur != kInvalidBeliefSlot ) {
				const uint32_t next = beliefPool_[cur].nextNode;
				const SubjectiveBelief& b = beliefPool_[cur].belief;
				if ( ( b.flags & belief_flags::kPinned ) == 0u &&
					 b.confidence01.value() < cfg_.minRetainedConfidence ) {
					if ( prev == kInvalidBeliefSlot )
						a.beliefHead = next;
					else
						beliefPool_[prev].nextNode = next;
					releaseBeliefNode( cur );
					if ( a.beliefCount > 0u )
						--a.beliefCount;
					++pruned;
				} else {
					prev = cur;
				}
				cur = next;
			}
		}
		return pruned;
	}

	// ========================================================================
	// 2nd-Order Theory-of-Mind: Estimates what a target currently sees/believes
	// ========================================================================
	[[nodiscard]] TargetKnowledgeEstimate
	estimateTargetKnowledge( const TargetKnowledgeQuery& q ) const noexcept {
		TargetKnowledgeEstimate out{};
		out.observerEntityId = q.observerEntityId;
		out.targetEntityId = q.targetEntityId;

		const float fovHalf =
			( q.targetFovHalfAngleDeg > 0.0f ) ? q.targetFovHalfAngleDeg : cfg_.tomDefaultFovHalfAngleDeg;
		const float periphHalf = ( q.targetPeripheralHalfAngleDeg > 0.0f )
									 ? q.targetPeripheralHalfAngleDeg
									 : cfg_.tomDefaultPeripheralHalfAngleDeg;
		const float maxRange =
			( q.targetMaxSightRangeCm > 0.0f ) ? q.targetMaxSightRangeCm : cfg_.tomDefaultSightRangeCm;

		const float dx = q.observerPosCm.x - q.targetEyePosCm.x;
		const float dy = q.observerPosCm.y - q.targetEyePosCm.y;
		const float dz = q.observerPosCm.z - q.targetEyePosCm.z;
		const float distSq = dx * dx + dy * dy + dz * dz;
		const float dist = std::sqrt( distSq );
		out.distanceCm = dist;

		float fwdX = q.targetForwardDir.x;
		float fwdY = q.targetForwardDir.y;
		float fwdZ = q.targetForwardDir.z;
		const float fwdLen = std::sqrt( fwdX * fwdX + fwdY * fwdY + fwdZ * fwdZ );
		if ( fwdLen > 1e-6f ) {
			fwdX /= fwdLen;
			fwdY /= fwdLen;
			fwdZ /= fwdLen;
		} else {
			fwdX = 1.0f;
			fwdY = 0.0f;
			fwdZ = 0.0f;
		}

		float cosTheta = 1.0f;
		if ( dist > 1e-4f ) {
			cosTheta = std::clamp( ( dx * fwdX + dy * fwdY + dz * fwdZ ) / dist, -1.0f, 1.0f );
		}
		const float angleDeg = std::acos( cosTheta ) * kBeliefRadToDeg;
		out.angleFromTargetForwardDeg = angleDeg;

		const bool inRange = ( dist <= maxRange );
		const bool inPrimaryCone = ( angleDeg <= fovHalf );
		const bool inPeriphCone = ( angleDeg <= periphHalf );
		const bool inWaitArc = ( angleDeg <= cfg_.tomWaitTurnAngleDeg && dist <= cfg_.tomWaitTurnRangeCm );

		out.hasLineOfSightToMe = ( !q.isOccluded && inRange ) ? 1u : 0u;
		out.targetFacingMe = inPrimaryCone ? 1u : 0u;

		float awareness = 0.0f;
		if ( !q.isOccluded && inRange ) {
			const float rangeAtten = 1.0f - std::clamp( dist / maxRange, 0.0f, 1.0f ) * 0.45f;
			if ( inPrimaryCone ) {
				const float coneFactor = 1.0f - 0.30f * ( angleDeg / std::max( 1.0f, fovHalf ) );
				awareness = std::clamp( rangeAtten * coneFactor, 0.0f, 1.0f );
			} else if ( inPeriphCone ) {
				const float denom = std::max( 1.0f, periphHalf - fovHalf );
				const float t = ( angleDeg - fovHalf ) / denom;
				awareness = std::clamp( rangeAtten * 0.35f * ( 1.0f - t ), 0.0f, 0.40f );
			}
		} else if ( q.observerPreviouslySpotted ) {
			awareness = 0.30f;
		}
		out.targetAwarenessOfMe01 = awareness;

		uint8_t tags = tom_tags::kNone;
		if ( !q.isOccluded && inRange && inPrimaryCone ) {
			tags |= tom_tags::kMyPositionCompromised;
			if ( q.observerPreviouslySpotted && q.observerRetreating && dist >= cfg_.tomFakeRetreatMinRangeCm &&
				 dist <= cfg_.tomFakeRetreatMaxRangeCm ) {
				tags |= tom_tags::kFakeRetreatViable;
			}
		} else {
			if ( awareness < 0.45f )
				tags |= tom_tags::kTargetUnawareOfMe;
			if ( inWaitArc )
				tags |= tom_tags::kWaitUntilTargetTurnsAway;
			if ( q.observerPreviouslySpotted && q.observerRetreating && q.isOccluded &&
				 dist >= cfg_.tomFakeRetreatMinRangeCm && dist <= cfg_.tomFakeRetreatMaxRangeCm ) {
				tags |= tom_tags::kFakeRetreatViable;
			}
		}

		out.tomTagMask = tags;
		return out;
	}

	// ========================================================================
	// 18-Core Bit-Exact Deterministic Batch Evaluation (0 Steady-State Allocs!)
	// ========================================================================
	void evaluateBatch( float nowSec, float dtSec, std::span<const TargetKnowledgeQuery> tomQueries,
						std::span<InvestigationTask> outTasks, std::span<TargetKnowledgeEstimate> outTom,
						uint32_t maxThreads = 0u ) noexcept {
		const size_t nAgents = agents_.size();
		if ( nAgents == 0u )
			return;
		const size_t taskCap = outTasks.size();
		const size_t tomCount = std::min( tomQueries.size(), outTom.size() );

		// Phase 1 (serial if any missing-ally roll-call might touch the shared belief pool free list):
		// Pre-ensure every overdue buddy already has a belief slot so parallel decay+deduction is 100%
		// disjoint and lock-free!
		for ( size_t i = 0u; i < nAgents; ++i ) {
			AgentState& a = agents_[i];
			if ( ( a.flags & kAgentFlagHasBuddy ) != 0u && a.buddyEntityId != 0u &&
				 ( nowSec - a.lastBuddyCheckInSec ) >= cfg_.buddyCheckInTimeoutSec ) {
				if ( !findBelief( static_cast<uint32_t>( i ), a.buddyEntityId, BeliefFactKind::MissingAlly ) ) {
					SubjectiveBelief placeholder{};
					placeholder.subjectId = a.buddyEntityId;
					placeholder.setPosCm( V3{ a.posX, a.posY, a.posZ } );
					placeholder.timestampSec = nowSec;
					int16_t placeholderFrac = 0;
					encodeConfidenceQ32( 0.65f, placeholder.confidence01, placeholderFrac );
					placeholder.uncertaintyCm = static_cast<uint16_t>(
						std::clamp( cfg_.heardCueUncertaintyCm * 0.5f, 0.0f, 65535.0f ) );
					placeholder.factKind = BeliefFactKind::MissingAlly;
					placeholder.provenance = BeliefProvenance::InferredFromClue;
					placeholder.flags = belief_flags::kActive | belief_flags::kDeduced;
					(void)upsertBeliefInternal( static_cast<uint32_t>( i ), placeholder, nowSec, false,
												placeholderFrac );
				}
			}
		}

		// Phase 2: 18-core deterministic parallel decay, deduction, and 2nd-order Theory-of-Mind!
		auto runAgent = [&]( size_t i ) noexcept {
			const InvestigationTask task =
				evaluateDeductionsForAgent( static_cast<uint32_t>( i ), nowSec, dtSec );
			if ( i < taskCap )
				outTasks[i] = task;
			if ( i < tomCount ) {
				const TargetKnowledgeEstimate est = estimateTargetKnowledge( tomQueries[i] );
				outTom[i] = est;
				if ( tomQueries[i].observerEntityId == 0u ||
					 tomQueries[i].observerEntityId == agents_[i].entityId ) {
					agents_[i].tomTagMask = est.tomTagMask;
				}
			}
		};

		if ( maxThreads == 1u || nAgents < cfg_.parallelMinNpcs ) {
			for ( size_t i = 0u; i < nAgents; ++i )
				runAgent( i );
		} else {
			// 64-NPC cache-line-aligned chunks (64 * 40 B = 20 x 128 B lines): 0 false sharing, 64x less atomic
			// traffic!
			constexpr size_t kChunkNpcs = 64u;
			const size_t numChunks = ( nAgents + kChunkNpcs - 1u ) / kChunkNpcs;
			engine::core::allCoreTeam().parallelForDeterministic(
				numChunks,
				[&]( size_t chunkIdx ) noexcept {
					const size_t start = chunkIdx * kChunkNpcs;
					const size_t end = std::min( nAgents, start + kChunkNpcs );
					for ( size_t i = start; i < end; ++i )
						runAgent( i );
				},
				maxThreads );
		}
	}

	// Deterministic 64-bit state digest for 1T == 18T bitwise verification.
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
		for ( const AgentState& a : agents_ ) {
			mixU64( a.entityId );
			mixU64( a.buddyEntityId );
			mixF( a.posX );
			mixF( a.posY );
			mixF( a.posZ );
			mixF( a.lastBuddyCheckInSec );
			mixU64( uint16_t( a.forwardYawQ ) );
			mixU64( a.paranoiaBias.raw );
			mixU64( a.skepticismBias.raw );
			mixU64( a.beliefCount );
			mixU64( a.tomTagMask );
			mixU64( static_cast<uint8_t>( a.pendingTask ) );
			mixU64( a.taskUrgencyQ8 );
			uint32_t cur = a.beliefHead;
			while ( cur != kInvalidBeliefSlot ) {
				const SubjectiveBelief& b = beliefPool_[cur].belief;
				mixU64( b.subjectId );
				mixF( b.posX );
				mixF( b.posY );
				mixF( b.posZ );
				mixF( b.timestampSec );
				mixU64( b.confidence01.raw );
				mixU64( b.uncertaintyCm );
				mixU64( static_cast<uint8_t>( b.factKind ) );
				mixU64( static_cast<uint8_t>( b.provenance ) );
				mixU64( b.distortionHops );
				mixU64( b.flags );
				cur = beliefPool_[cur].nextNode;
			}
		}
		return h;
	}

	[[nodiscard]] const AgentState& agent( uint32_t slot ) const noexcept { return agents_[slot]; }
	[[nodiscard]] size_t npcCount() const noexcept { return agents_.size(); }
	[[nodiscard]] const BeliefAndTheoryOfMindConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( BeliefAndTheoryOfMindWorld ) + agents_.capacity() * sizeof( AgentState ) +
			   hashNext_.capacity() * sizeof( int32_t ) + beliefPool_.capacity() * sizeof( BeliefNode ) +
			   beliefConfFrac_.capacity() * sizeof( int16_t );
	}
};

} // namespace engine::ai::character
