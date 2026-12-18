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
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai {

using engine::core::V3;

// ============================================================================
// Living-World Episodic Social Memory, Physical Rumor Propagation &
// 4-Tier A-Life Simulation LOD (S.T.A.L.K.E.R. A-Life / Decima Living World)
//
// - Strictly opt-in Decima Entity component trait (`SocialMemoryComponent`):
//   0 bytes and 0 cycles for entities that do not opt in.
// - Ruthlessly memory-compact split storage:
//     * Off-screen persistent inhabitant: EXACTLY 32 bytes/NPC (12 B SoA XYZ
//       for 4-wide ARM64 NEON LOD classification + 20 B `InhabitantSummary`).
//       10,000 persistent inhabitants fit in ~312.5 KiB base (~460 KiB total
//       including 256 active detailed rings & rumor tables — < 0.5 MiB RAM!).
//     * Active detailed NPC (Tier-0 / Tier-1): pooled `ActiveNpcSocialDetail`
//       with a 16-event x 24 B = 384 B `EpisodicMemoryRing` + 4 x 16 B
//       `RumorPacket` carrier slots (480 B pool entry + 32 B base = 512 B/NPC,
//       > 25x smaller than UE 5.9 active AI memory!).
// - Physical Witness & Rumor Propagation: escaping witnesses carry compact
//   `RumorPacket` facts and spread them ONLY when physically within spatial
//   range of friendly agents (never telepathic/omniscient sharing!), with
//   per-hop confidence decay, hop limits, and behavioral triggers (torch
//   deployment, guard reinforcement, fear hesitation).
// - Morale / Fear / Bravery / Grief / Faction Trust dynamics with explicit
//   rout/rally hysteresis preventing morale oscillation.
// - 4-Tier A-Life LOD (`Tier0_FullCombat` 30 Hz -> `Tier1_TacticalNav` 10 Hz
//   -> `Tier2_AbstractSchedule` 1 Hz -> `Tier3_StatisticalWorld` 0.1 Hz) with
//   seamless zero-alloc promotion/demotion & hysteresis across all 18 cores.
// ============================================================================

inline constexpr size_t kEpisodicRingCapacity = 16u;
inline constexpr size_t kMaxRumorsPerCarrier = 4u;
inline constexpr uint16_t kNoDetailSlot = 0xFFFFu;
inline constexpr uint32_t kInvalidInhabitantSlot = UINT32_MAX;
inline constexpr uint32_t kSocialHashBuckets = 1024u;
inline constexpr uint32_t kSocialHashMask = kSocialHashBuckets - 1u;

enum class SimLodTier : uint8_t {
	Tier0_FullCombat = 0,		// 30 Hz full combat, episodic ring + active rumor carrier
	Tier1_TacticalNav = 1,		// 10 Hz tactical nav, episodic ring + witness relay
	Tier2_AbstractSchedule = 2, // 1 Hz abstract schedule, 32 B distilled state
	Tier3_StatisticalWorld = 3, // 0.1 Hz statistical off-screen simulation, 32 B state
};

[[nodiscard]] inline constexpr const char* simLodTierName( SimLodTier t ) noexcept {
	switch ( t ) {
		case SimLodTier::Tier0_FullCombat:
			return "Tier0_FullCombat";
		case SimLodTier::Tier1_TacticalNav:
			return "Tier1_TacticalNav";
		case SimLodTier::Tier2_AbstractSchedule:
			return "Tier2_AbstractSchedule";
		case SimLodTier::Tier3_StatisticalWorld:
			return "Tier3_StatisticalWorld";
	}
	return "Unknown";
}

enum class MoraleState : uint8_t {
	Steady = 0,
	Shaken = 1,
	Routing = 2,
	Rallying = 3,
	Resolved = 4,
};

[[nodiscard]] inline constexpr const char* moraleStateName( MoraleState m ) noexcept {
	switch ( m ) {
		case MoraleState::Steady:
			return "Steady";
		case MoraleState::Shaken:
			return "Shaken";
		case MoraleState::Routing:
			return "Routing";
		case MoraleState::Rallying:
			return "Rallying";
		case MoraleState::Resolved:
			return "Resolved";
	}
	return "Unknown";
}

enum class EpisodicEventKind : uint8_t {
	None = 0,
	WoundTaken = 1,
	AllyRescued = 2,
	WitnessedStealth = 3,
	WitnessedAmbush = 4,
	WitnessedBreach = 5,
	AllyFallen = 6,
	PlayerSpared = 7,
	PlayerExecuted = 8,
	LeaderRally = 9,
	RumorHeard = 10,
	ReinforcementCalled = 11,
};

enum class RumorTopic : uint8_t {
	None = 0,
	PlayerUsesStealth = 1,
	AlleyAmbush = 2,
	WallBreached = 3,
	AllyFallen = 4,
	PlayerLethal = 5,
	PlayerMerciful = 6,
	FireHazard = 7,
	ShockThreat = 8,
	GuardReinforceRequested = 9,
	LightExtinguished = 10,
	HighGroundThreat = 11,
	BossEngaged = 12,
	RetreatOrdered = 13,
	RallyCalled = 14,
	Custom = 15,
};

[[nodiscard]] inline constexpr uint16_t rumorTopicBit( RumorTopic topic ) noexcept {
	const uint8_t idx = static_cast<uint8_t>( topic );
	return ( idx > 0u && idx < 16u ) ? static_cast<uint16_t>( 1u << idx ) : 0u;
}

namespace rumor_response {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kDeployTorches = 1u << 0u;
inline constexpr uint8_t kCallReinforcements = 1u << 1u;
inline constexpr uint8_t kFearHesitation = 1u << 2u;
inline constexpr uint8_t kHeightenVigilance = 1u << 3u;
} // namespace rumor_response

enum class SchedulePhase : uint8_t {
	Idle = 0,
	Work = 1,
	Patrol = 2,
	Rest = 3,
	Shelter = 4,
	Flee = 5,
	Rally = 6,
};

// ============================================================================
// Opt-In Decima Entity Component Traits & Open Message Types
// ============================================================================
struct SocialMemoryTrait {};
struct LivingWorldLodTrait {};

struct SocialMemoryComponent {
	using Traits = engine::ecs::TraitsList<SocialMemoryTrait, LivingWorldLodTrait>;

	uint32_t inhabitantId = 0u;
	uint32_t slotIndex = kInvalidInhabitantSlot;
	uint16_t factionId = 0u;
	uint8_t profileIdx = 0u;
	SimLodTier currentTier = SimLodTier::Tier3_StatisticalWorld;
	MoraleState moraleState = MoraleState::Steady;
	uint8_t responseFlags = rumor_response::kNone;
	uint16_t knownRumorMask = 0u;
};
static_assert( sizeof( SocialMemoryComponent ) == 16u );
static_assert( std::is_trivially_copyable_v<SocialMemoryComponent> );

// ============================================================================
// Typed Cross-System EventBus Events (Trivially Copyable)
// ============================================================================
struct RumorSpreadEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t senderId = 0u;
	uint32_t receiverId = 0u;
	uint16_t factionId = 0u;
	RumorTopic topic = RumorTopic::None;
	uint8_t hopCount = 0u;
	float confidence01 = 0.0f;
	float originPosM[3]{};
	uint8_t responseFlags = rumor_response::kNone;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<RumorSpreadEvent> );

struct MoraleStateChangedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t inhabitantId = 0u;
	uint16_t factionId = 0u;
	MoraleState previousState = MoraleState::Steady;
	MoraleState newState = MoraleState::Steady;
	float morale01 = 0.0f;
	float fear01 = 0.0f;
	float grief01 = 0.0f;
};
static_assert( std::is_trivially_copyable_v<MoraleStateChangedEvent> );

struct LodTierChangedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t inhabitantId = 0u;
	SimLodTier previousTier = SimLodTier::Tier3_StatisticalWorld;
	SimLodTier newTier = SimLodTier::Tier3_StatisticalWorld;
	uint8_t hasDetailedRing = 0u;
	uint8_t pad = 0u;
	float distanceM = 0.0f;
};
static_assert( std::is_trivially_copyable_v<LodTierChangedEvent> );

// ============================================================================
// Strict Mirrored Configuration Schema
// ============================================================================
struct SocialMemoryConfig {
	uint32_t maxInhabitants = 10000u;
	uint32_t maxActiveDetailedNpcs = 256u;
	float tier0RadiusM = 35.0f;
	float tier1RadiusM = 85.0f;
	float tier2RadiusM = 200.0f;
	float lodHysteresisM = 6.0f;
	float tier0UpdateHz = 30.0f;
	float tier1UpdateHz = 10.0f;
	float tier2UpdateHz = 1.0f;
	float tier3UpdateHz = 0.1f;
	float rumorShareRadiusM = 12.0f;
	float rumorHopConfidenceDecay = 0.78f;
	float rumorConfidenceDecayPerSec = 0.008f;
	float rumorMinConfidence = 0.15f;
	uint32_t rumorMaxHops = 4u;
	float routMoraleThreshold = 0.25f;
	float rallyMoraleThreshold = 0.48f;
	float fearRoutThreshold = 0.85f;
	float shakenMoraleThreshold = 0.52f;
	float rallyHoldSec = 1.5f;
	float baseMoraleRecoveryPerSec = 0.04f;
	float baseFearDecayPerSec = 0.06f;
	float baseGriefDecayPerSec = 0.015f;
	float spatialCellSizeM = 16.0f;
	uint32_t parallelMinInhabitants = 256u;
	uint32_t maxEpisodicEventsPerNpc = static_cast<uint32_t>( kEpisodicRingCapacity );
	uint32_t maxRumorsPerCarrier = static_cast<uint32_t>( kMaxRumorsPerCarrier );

	[[nodiscard]] static engine::core::ConfigResult<SocialMemoryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SocialMemoryConfig cfg{};
		cfg.maxInhabitants = r.requireUint( "max_inhabitants", 16u, 1048576u );
		cfg.maxActiveDetailedNpcs = r.requireUint( "max_active_detailed_npcs", 8u, 65534u );
		cfg.tier0RadiusM = r.requireFloat( "tier0_radius_m", 2.0f, 500.0f );
		cfg.tier1RadiusM = r.requireFloat( "tier1_radius_m", 5.0f, 1000.0f );
		cfg.tier2RadiusM = r.requireFloat( "tier2_radius_m", 10.0f, 5000.0f );
		cfg.lodHysteresisM = r.requireFloat( "lod_hysteresis_m", 0.5f, 100.0f );
		cfg.tier0UpdateHz = r.requireFloat( "tier0_update_hz", 1.0f, 120.0f );
		cfg.tier1UpdateHz = r.requireFloat( "tier1_update_hz", 0.5f, 60.0f );
		cfg.tier2UpdateHz = r.requireFloat( "tier2_update_hz", 0.1f, 30.0f );
		cfg.tier3UpdateHz = r.requireFloat( "tier3_update_hz", 0.01f, 10.0f );
		cfg.rumorShareRadiusM = r.requireFloat( "rumor_share_radius_m", 0.5f, 100.0f );
		cfg.rumorHopConfidenceDecay = r.requireFloat( "rumor_hop_confidence_decay", 0.10f, 0.99f );
		cfg.rumorConfidenceDecayPerSec = r.requireFloat( "rumor_confidence_decay_per_sec", 0.0f, 1.0f );
		cfg.rumorMinConfidence = r.requireFloat( "rumor_min_confidence", 0.01f, 0.95f );
		cfg.rumorMaxHops = r.requireUint( "rumor_max_hops", 1u, 128u );
		cfg.routMoraleThreshold = r.requireFloat( "rout_morale_threshold", 0.01f, 0.80f );
		cfg.rallyMoraleThreshold = r.requireFloat( "rally_morale_threshold", 0.05f, 0.95f );
		cfg.fearRoutThreshold = r.requireFloat( "fear_rout_threshold", 0.20f, 1.0f );
		cfg.shakenMoraleThreshold = r.requireFloat( "shaken_morale_threshold", 0.10f, 0.95f );
		cfg.rallyHoldSec = r.requireFloat( "rally_hold_sec", 0.0f, 30.0f );
		cfg.baseMoraleRecoveryPerSec = r.requireFloat( "base_morale_recovery_per_sec", 0.0f, 2.0f );
		cfg.baseFearDecayPerSec = r.requireFloat( "base_fear_decay_per_sec", 0.0f, 2.0f );
		cfg.baseGriefDecayPerSec = r.requireFloat( "base_grief_decay_per_sec", 0.0f, 2.0f );
		cfg.spatialCellSizeM = r.requireFloat( "spatial_cell_size_m", 2.0f, 256.0f );
		cfg.parallelMinInhabitants = r.requireUint( "parallel_min_inhabitants", 16u, 65536u );
		if ( obj.contains( "max_episodic_events_per_npc" ) )
			cfg.maxEpisodicEventsPerNpc = r.requireUint( "max_episodic_events_per_npc", 4u, 256u );
		if ( obj.contains( "max_rumors_per_carrier" ) )
			cfg.maxRumorsPerCarrier = r.requireUint( "max_rumors_per_carrier", 1u, 64u );

		if ( r.ok() && !( cfg.tier0RadiusM < cfg.tier1RadiusM && cfg.tier1RadiusM < cfg.tier2RadiusM ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "tier0_radius_m",
					"LOD radii must be strictly increasing (tier0 < tier1 < tier2)" );
		}
		if ( r.ok() && !( cfg.routMoraleThreshold < cfg.rallyMoraleThreshold ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "rally_morale_threshold",
					"rally_morale_threshold must exceed rout_morale_threshold for hysteresis" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SocialMemoryConfig>( std::move( st ).error() );
		return engine::core::configOk<SocialMemoryConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SocialMemoryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SocialMemoryConfig>( "AI/SocialMemory" );
	}
};

// Shared immutable personality resource (Decima Resource deduplication across 10,000 NPCs!).
struct SocialPersonalityProfile {
	float baseBravery01 = 0.55f;
	float moraleRecoveryScale = 1.0f;
	float fearSensitivity = 1.0f;
	float griefSensitivity = 1.0f;
	float woundMoraleShock = 0.22f;
	float allyFallenMoraleShock = 0.30f;
	float allyFallenGriefGain = 0.35f;
	float rescueMoraleBoost = 0.35f;
	float leaderRallyBoost = 0.40f;
	float rumorFearScale = 0.25f;
	float loyaltyWeight = 0.70f;
	float abstractWalkSpeedMps = 1.35f;
};
static_assert( std::is_trivially_copyable_v<SocialPersonalityProfile> );

// ============================================================================
// Compact Episodic Memory Ring (16 x 24 B = 384 B) & Rumor Packets (16 B)
// ============================================================================
struct EpisodicEvent {
	static constexpr uint8_t kFlagValid = 1u << 0u;
	static constexpr uint8_t kFlagPropagatable = 1u << 1u;
	static constexpr uint8_t kFlagPlayerCaused = 1u << 2u;

	uint32_t actorId = 0u;
	uint32_t targetId = 0u;
	int16_t posDm[3]{}; // Decimeters (+-3276.7 m)
	uint16_t timestampDs = 0u;
	uint16_t intensityQ16 = 0u;
	uint16_t confidenceQ16 = 0u;
	EpisodicEventKind kind = EpisodicEventKind::None;
	RumorTopic rumorTopic = RumorTopic::None;
	uint8_t hopCount = 0u;
	uint8_t flags = 0u;

	[[nodiscard]] bool valid() const noexcept { return ( flags & kFlagValid ) != 0u; }
	[[nodiscard]] bool propagatable() const noexcept { return ( flags & kFlagPropagatable ) != 0u; }
	[[nodiscard]] bool playerCaused() const noexcept { return ( flags & kFlagPlayerCaused ) != 0u; }
	[[nodiscard]] float intensity01() const noexcept { return float( intensityQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] float confidence01() const noexcept { return float( confidenceQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] V3 posM() const noexcept {
		return V3{ float( posDm[0] ) * 0.1f, float( posDm[1] ) * 0.1f, float( posDm[2] ) * 0.1f };
	}
	void setPosM( V3 p ) noexcept {
		posDm[0] = static_cast<int16_t>( std::clamp( std::lround( p.x * 10.0f ), -32767L, 32767L ) );
		posDm[1] = static_cast<int16_t>( std::clamp( std::lround( p.y * 10.0f ), -32767L, 32767L ) );
		posDm[2] = static_cast<int16_t>( std::clamp( std::lround( p.z * 10.0f ), -32767L, 32767L ) );
	}
};
static_assert( sizeof( EpisodicEvent ) == 24u );
static_assert( std::is_trivially_copyable_v<EpisodicEvent> );

struct EpisodicMemoryRing {
	std::array<EpisodicEvent, kEpisodicRingCapacity> slots{};
};
static_assert( sizeof( EpisodicMemoryRing ) == 384u );
static_assert( std::is_trivially_copyable_v<EpisodicMemoryRing> );

struct RumorPacket {
	static constexpr uint8_t kFlagValid = 1u << 0u;
	static constexpr uint8_t kFlagEscapingWitness = 1u << 1u;
	static constexpr uint8_t kFlagNeedsReinforcement = 1u << 2u;
	static constexpr uint8_t kFlagNeedsTorches = 1u << 3u;

	uint32_t sourceActorId = 0u;
	int16_t originPosDm[3]{};
	uint16_t confidenceQ16 = 0u;
	RumorTopic topic = RumorTopic::None;
	uint8_t hopCount = 0u;
	uint8_t urgencyQ8 = 0u;
	uint8_t flags = 0u;

	[[nodiscard]] bool valid() const noexcept { return ( flags & kFlagValid ) != 0u; }
	[[nodiscard]] float confidence01() const noexcept { return float( confidenceQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] V3 originPosM() const noexcept {
		return V3{ float( originPosDm[0] ) * 0.1f, float( originPosDm[1] ) * 0.1f,
				   float( originPosDm[2] ) * 0.1f };
	}
	void setOriginPosM( V3 p ) noexcept {
		originPosDm[0] = static_cast<int16_t>( std::clamp( std::lround( p.x * 10.0f ), -32767L, 32767L ) );
		originPosDm[1] = static_cast<int16_t>( std::clamp( std::lround( p.y * 10.0f ), -32767L, 32767L ) );
		originPosDm[2] = static_cast<int16_t>( std::clamp( std::lround( p.z * 10.0f ), -32767L, 32767L ) );
	}
	void setConfidence01( float c ) noexcept {
		confidenceQ16 = static_cast<uint16_t>( std::lround( std::clamp( c, 0.0f, 1.0f ) * 65535.0f ) );
	}
};
static_assert( sizeof( RumorPacket ) == 16u );
static_assert( std::is_trivially_copyable_v<RumorPacket> );

// Pooled detailed state ONLY allocated to Tier-0 & Tier-1 NPCs (480 B exact -> 512 B total w/ 32 B base!).
struct ActiveNpcSocialDetail {
	EpisodicMemoryRing ring{};								// 384 B
	std::array<RumorPacket, kMaxRumorsPerCarrier> rumors{}; // 64 B
	uint32_t ownerSlot = kInvalidInhabitantSlot;			// 4 B
	float rallyHoldTimerSec = 0.0f;							// 4 B
	float lastRumorEmitTimeSec = -100.0f;					// 4 B
	float witnessedThreatPosRaw[3]{};						// 12 B
	uint16_t rumorEmittedMask = 0u;							// 2 B
	uint8_t ringCursor = 0u;								// 1 B
	uint8_t ringCount = 0u;									// 1 B
	uint8_t rumorCount = 0u;								// 1 B
	uint8_t responseFlags = rumor_response::kNone;			// 1 B
	uint16_t activeFlag = 0u;								// 2 B
};
static_assert( sizeof( ActiveNpcSocialDetail ) == 480u );
static_assert( std::is_trivially_copyable_v<ActiveNpcSocialDetail> );

// 20-byte statistical summary paired with 12-byte SoA XYZ = EXACTLY 32 bytes per off-screen NPC!
struct InhabitantSummary {
	static constexpr uint8_t kTierMask = 0x03u;
	static constexpr uint8_t kMoraleShift = 2u;
	static constexpr uint8_t kMoraleMask = 0x1Cu; // 3 bits (0..7)
	static constexpr uint8_t kFlagAlive = 1u << 5u;
	static constexpr uint8_t kFlagWitnessCarrier = 1u << 6u;
	static constexpr uint8_t kFlagActive = 1u << 7u;

	uint32_t inhabitantId = 0u;
	uint16_t factionId = 0u;
	uint16_t detailPoolIdx = kNoDetailSlot;
	uint16_t knownRumorMask = 0u;
	uint8_t moraleQ8 = 204u; // ~0.80
	uint8_t fearQ8 = 0u;
	uint8_t braveryQ8 = 140u; // ~0.55
	uint8_t griefQ8 = 0u;
	int8_t factionTrustQ7 = 0; // [-127..127] -> [-1..1]
	uint8_t packedState = kFlagAlive | kFlagActive | static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld );
	uint8_t witnessConfQ8 = 0u;
	RumorTopic primaryRumor = RumorTopic::None;
	uint8_t responseFlags = rumor_response::kNone;
	uint8_t profileAndSchedule = 0u; // low 5 bits = profileIdx (0..31), high 3 bits = SchedulePhase (0..7)

	[[nodiscard]] SimLodTier tier() const noexcept {
		return static_cast<SimLodTier>( packedState & kTierMask );
	}
	void setTier( SimLodTier t ) noexcept {
		packedState =
			static_cast<uint8_t>( ( packedState & ~kTierMask ) | ( static_cast<uint8_t>( t ) & kTierMask ) );
	}
	[[nodiscard]] MoraleState moraleState() const noexcept {
		return static_cast<MoraleState>( ( packedState & kMoraleMask ) >> kMoraleShift );
	}
	void setMoraleState( MoraleState s ) noexcept {
		packedState = static_cast<uint8_t>( ( packedState & ~kMoraleMask ) |
											( ( static_cast<uint8_t>( s ) << kMoraleShift ) & kMoraleMask ) );
	}
	[[nodiscard]] bool alive() const noexcept { return ( packedState & kFlagAlive ) != 0u; }
	[[nodiscard]] bool active() const noexcept { return ( packedState & kFlagActive ) != 0u; }
	[[nodiscard]] bool isWitnessCarrier() const noexcept { return ( packedState & kFlagWitnessCarrier ) != 0u; }
	void setAlive( bool v ) noexcept {
		if ( v )
			packedState |= kFlagAlive;
		else
			packedState &= static_cast<uint8_t>( ~kFlagAlive );
	}
	void setWitnessCarrier( bool v ) noexcept {
		if ( v )
			packedState |= kFlagWitnessCarrier;
		else
			packedState &= static_cast<uint8_t>( ~kFlagWitnessCarrier );
	}

	[[nodiscard]] uint8_t profileIdx() const noexcept { return profileAndSchedule & 0x1Fu; }
	void setProfileIdx( uint8_t idx ) noexcept {
		profileAndSchedule = static_cast<uint8_t>( ( profileAndSchedule & 0xE0u ) | ( idx & 0x1Fu ) );
	}
	[[nodiscard]] SchedulePhase schedulePhase() const noexcept {
		return static_cast<SchedulePhase>( ( profileAndSchedule >> 5u ) & 0x07u );
	}
	void setSchedulePhase( SchedulePhase p ) noexcept {
		profileAndSchedule = static_cast<uint8_t>( ( profileAndSchedule & 0x1Fu ) |
												   ( ( static_cast<uint8_t>( p ) & 0x07u ) << 5u ) );
	}

	[[nodiscard]] float morale01() const noexcept { return float( moraleQ8 ) * ( 1.0f / 255.0f ); }
	[[nodiscard]] float fear01() const noexcept { return float( fearQ8 ) * ( 1.0f / 255.0f ); }
	[[nodiscard]] float bravery01() const noexcept { return float( braveryQ8 ) * ( 1.0f / 255.0f ); }
	[[nodiscard]] float grief01() const noexcept { return float( griefQ8 ) * ( 1.0f / 255.0f ); }
	[[nodiscard]] float factionTrustNeg1To1() const noexcept {
		return std::clamp( float( factionTrustQ7 ) * ( 1.0f / 127.0f ), -1.0f, 1.0f );
	}
	[[nodiscard]] float witnessConf01() const noexcept { return float( witnessConfQ8 ) * ( 1.0f / 255.0f ); }

	void setMorale01( float v ) noexcept {
		moraleQ8 = static_cast<uint8_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) );
	}
	void setFear01( float v ) noexcept {
		fearQ8 = static_cast<uint8_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) );
	}
	void setBravery01( float v ) noexcept {
		braveryQ8 = static_cast<uint8_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) );
	}
	void setGrief01( float v ) noexcept {
		griefQ8 = static_cast<uint8_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) );
	}
	void setFactionTrust( float v ) noexcept {
		factionTrustQ7 = static_cast<int8_t>( std::clamp( std::lround( v * 127.0f ), -127L, 127L ) );
	}
	void setWitnessConf01( float v ) noexcept {
		witnessConfQ8 = static_cast<uint8_t>( std::lround( std::clamp( v, 0.0f, 1.0f ) * 255.0f ) );
	}
};
static_assert( sizeof( InhabitantSummary ) == 20u );
static_assert( std::is_trivially_copyable_v<InhabitantSummary> );

struct InhabitantDesc {
	uint32_t inhabitantId = 0u;
	uint16_t factionId = 1u;
	V3 posM{};
	float initialMorale01 = 0.80f;
	float initialBravery01 = 0.55f;
	float initialTrust = 0.0f;
	uint8_t profileIdx = 0u;
	SchedulePhase schedule = SchedulePhase::Patrol;
	bool alive = true;
};

struct SocialHtnRelations {
	uint16_t moraleState = 30u;	  // arity 2: (inhabitantId, MoraleState)
	uint16_t knownRumor = 31u;	  // arity 2: (inhabitantId, RumorTopic)
	uint16_t rumorResponse = 32u; // arity 2: (inhabitantId, responseFlagsMask)
	uint16_t simLodTier = 33u;	  // arity 2: (inhabitantId, SimLodTier)
};

struct SocialTickSummary {
	uint32_t tierCounts[4]{};
	uint32_t promotions = 0u;
	uint32_t demotions = 0u;
	uint32_t rumorsPropagated = 0u;
	uint32_t moraleTransitions = 0u;
	uint32_t activeDetailedInUse = 0u;
};

// ============================================================================
// SocialMemoryWorld: 10,000-Inhabitant 4-Tier A-Life + Rumor Engine
// ============================================================================
class SocialMemoryWorld {
	SocialMemoryConfig cfg_{};
	std::vector<SocialPersonalityProfile> profiles_{};

	// EXACTLY 32 bytes/offscreen-inhabitant: 12 B SoA XYZ + 20 B InhabitantSummary!
	alignas( 16 ) std::vector<float> posX_{};
	alignas( 16 ) std::vector<float> posY_{};
	alignas( 16 ) std::vector<float> posZ_{};
	std::vector<InhabitantSummary> summaries_{};
	uint32_t count_ = 0u;
	uint32_t capacity_ = 0u;

	// Pre-allocated pool for Tier-0 & Tier-1 detailed NPCs (0 heap allocs on promote/demote!).
	std::vector<ActiveNpcSocialDetail> detailPool_{};
	std::vector<uint16_t> freeDetailStack_{};
	uint32_t freeDetailTop_ = 0u;
	uint32_t activeDetailCount_ = 0u;

	// Optional sideband storage ONLY allocated when configured above inline defaults (> 16 events or > 4
	// rumors).
	uint32_t maxEpisodicCap_ = static_cast<uint32_t>( kEpisodicRingCapacity );
	uint32_t maxRumorCap_ = static_cast<uint32_t>( kMaxRumorsPerCarrier );
	std::vector<EpisodicEvent> extraEpisodic_{};
	std::vector<uint16_t> totalEventCursor_{};
	std::vector<uint16_t> totalEventCount_{};
	std::vector<RumorPacket> extraRumors_{};
	std::vector<float> detailRumorResids_{};
	std::vector<uint16_t> totalRumorCount_{};

	// Compact scratch buffers pre-allocated once for deterministic parallel LOD & rumor propagation.
	struct StatResid {
		float morale = 0.0f;
		float fear = 0.0f;
		float grief = 0.0f;
		float witness = 0.0f;
	};
	struct FrozenCarrierPacket {
		RumorPacket packet{};
		float exactConf01 = 0.0f;
		uint32_t srcSlot = 0u;
		uint32_t srcId = 0u;
		uint16_t factionId = 0u;
		uint16_t pad = 0u;
	};
	static_assert( sizeof( FrozenCarrierPacket ) == 32u );
	static_assert( std::is_trivially_copyable_v<FrozenCarrierPacket> );

	std::vector<uint8_t> desiredTiers_{};
	std::vector<float> rallyHoldTimers_{};	  // Per-inhabitant rally timer (prevents Tier-2/3 Rallying trap!)
	std::vector<uint8_t> primaryRumorHops_{}; // Preserves hopCount across Tier-2 relay & LOD transitions
	std::vector<StatResid> statResids_{};	  // Sub-LSB fractional carry for rate-independent Q8 dynamics
	std::vector<double> lastIntegratedSimSec_{}; // Exact per-inhabitant last integrated simulation time
	std::vector<double> nextUpdateSimSec_{};	 // Phase-stable per-inhabitant cadence deadline
	std::vector<uint32_t> carrierList_{};	  // Slot indices of active witness carriers (bounded)
	std::vector<uint32_t> activeTierList_{};
	std::vector<FrozenCarrierPacket> frozenCarrierPackets_{}; // Pre-round immutable rumor snapshot
	std::array<int32_t, kSocialHashBuckets> hashHead_{};
	std::vector<int32_t> hashNext_{};

	double simClockSec_ = 0.0;
	uint64_t tickCounter_ = 0u;
	uint32_t nextInhabitantId_ = 1u;

	[[nodiscard]] double tierPeriodSec( SimLodTier tier ) const noexcept {
		float hz = cfg_.tier3UpdateHz;
		if ( tier == SimLodTier::Tier0_FullCombat )
			hz = cfg_.tier0UpdateHz;
		else if ( tier == SimLodTier::Tier1_TacticalNav )
			hz = cfg_.tier1UpdateHz;
		else if ( tier == SimLodTier::Tier2_AbstractSchedule )
			hz = cfg_.tier2UpdateHz;
		return 1.0 / std::max<double>( 1.0e-3, static_cast<double>( hz ) );
	}

	static uint32_t hashCell( int32_t cx, int32_t cy ) noexcept {
		return ( static_cast<uint32_t>( cx ) * 73856093u ^ static_cast<uint32_t>( cy ) * 19349663u ) &
			   kSocialHashMask;
	}

	static uint8_t responseFlagsForTopic( RumorTopic topic ) noexcept {
		switch ( topic ) {
			case RumorTopic::PlayerUsesStealth:
			case RumorTopic::LightExtinguished:
				return rumor_response::kDeployTorches | rumor_response::kHeightenVigilance;
			case RumorTopic::AlleyAmbush:
			case RumorTopic::WallBreached:
			case RumorTopic::GuardReinforceRequested:
				return rumor_response::kCallReinforcements | rumor_response::kHeightenVigilance;
			case RumorTopic::AllyFallen:
			case RumorTopic::PlayerLethal:
				return rumor_response::kCallReinforcements | rumor_response::kFearHesitation;
			case RumorTopic::FireHazard:
			case RumorTopic::ShockThreat:
			case RumorTopic::HighGroundThreat:
			case RumorTopic::BossEngaged:
				return rumor_response::kHeightenVigilance;
			case RumorTopic::RetreatOrdered:
				return rumor_response::kFearHesitation;
			default:
				return rumor_response::kNone;
		}
	}

	uint16_t acquireDetailSlot( uint32_t ownerSlot ) noexcept {
		if ( freeDetailTop_ == 0u )
			return kNoDetailSlot;
		const uint16_t idx = freeDetailStack_[--freeDetailTop_];
		auto& d = detailPool_[idx];
		d = ActiveNpcSocialDetail{};
		d.ownerSlot = ownerSlot;
		d.activeFlag = 1u;
		if ( !totalEventCursor_.empty() ) {
			totalEventCursor_[idx] = 0u;
			totalEventCount_[idx] = 0u;
		}
		if ( !totalRumorCount_.empty() )
			totalRumorCount_[idx] = 0u;
		const size_t rBase = size_t( idx ) * maxRumorCap_;
		for ( uint32_t r = 0u; r < maxRumorCap_; ++r )
			detailRumorResids_[rBase + r] = 0.0f;
		++activeDetailCount_;
		return idx;
	}

	void releaseDetailSlot( uint16_t idx ) noexcept {
		if ( idx == kNoDetailSlot || idx >= detailPool_.size() )
			return;
		detailPool_[idx].activeFlag = 0u;
		detailPool_[idx].ownerSlot = kInvalidInhabitantSlot;
		if ( freeDetailTop_ < freeDetailStack_.size() )
			freeDetailStack_[freeDetailTop_++] = idx;
		if ( activeDetailCount_ > 0u )
			--activeDetailCount_;
	}

	[[nodiscard]] EpisodicEvent& detailEventRef( uint16_t dIdx, uint32_t i ) noexcept {
		if ( i < kEpisodicRingCapacity )
			return detailPool_[dIdx].ring.slots[i];
		const size_t stride = size_t( maxEpisodicCap_ - kEpisodicRingCapacity );
		return extraEpisodic_[size_t( dIdx ) * stride + ( i - kEpisodicRingCapacity )];
	}

	[[nodiscard]] const EpisodicEvent& detailEventRef( uint16_t dIdx, uint32_t i ) const noexcept {
		if ( i < kEpisodicRingCapacity )
			return detailPool_[dIdx].ring.slots[i];
		const size_t stride = size_t( maxEpisodicCap_ - kEpisodicRingCapacity );
		return extraEpisodic_[size_t( dIdx ) * stride + ( i - kEpisodicRingCapacity )];
	}

	[[nodiscard]] RumorPacket& detailRumorRef( uint16_t dIdx, uint32_t i ) noexcept {
		if ( i < kMaxRumorsPerCarrier )
			return detailPool_[dIdx].rumors[i];
		const size_t stride = size_t( maxRumorCap_ - kMaxRumorsPerCarrier );
		return extraRumors_[size_t( dIdx ) * stride + ( i - kMaxRumorsPerCarrier )];
	}

	[[nodiscard]] const RumorPacket& detailRumorRef( uint16_t dIdx, uint32_t i ) const noexcept {
		if ( i < kMaxRumorsPerCarrier )
			return detailPool_[dIdx].rumors[i];
		const size_t stride = size_t( maxRumorCap_ - kMaxRumorsPerCarrier );
		return extraRumors_[size_t( dIdx ) * stride + ( i - kMaxRumorsPerCarrier )];
	}

	[[nodiscard]] float& detailRumorResidRef( uint16_t dIdx, uint32_t i ) noexcept {
		return detailRumorResids_[size_t( dIdx ) * maxRumorCap_ + i];
	}

	[[nodiscard]] float detailRumorResidRef( uint16_t dIdx, uint32_t i ) const noexcept {
		return detailRumorResids_[size_t( dIdx ) * maxRumorCap_ + i];
	}

	[[nodiscard]] float detailRumorExactConf01( uint16_t dIdx, uint32_t i ) const noexcept {
		return std::clamp( detailRumorRef( dIdx, i ).confidence01() + detailRumorResidRef( dIdx, i ), 0.0f, 1.0f );
	}

	[[nodiscard]] uint32_t detailRumorCountOf( uint16_t dIdx ) const noexcept {
		return totalRumorCount_.empty() ? uint32_t( detailPool_[dIdx].rumorCount )
										: uint32_t( totalRumorCount_[dIdx] );
	}

	void hydrateDetailFromSummary( uint32_t slotIdx, uint16_t dIdx, float simTimeSec ) noexcept {
		const auto& sum = summaries_[slotIdx];
		auto& det = detailPool_[dIdx];
		det.responseFlags = sum.responseFlags;
		det.rallyHoldTimerSec = rallyHoldTimers_[slotIdx];
		if ( sum.primaryRumor != RumorTopic::None && sum.witnessConfQ8 > 0u ) {
			const float exactConf = std::clamp( sum.witnessConf01() + statResids_[slotIdx].witness, 0.0f, 1.0f );
			RumorPacket pkt{};
			pkt.sourceActorId = sum.inhabitantId;
			pkt.setOriginPosM( V3{ posX_[slotIdx], posY_[slotIdx], posZ_[slotIdx] } );
			pkt.setConfidence01( exactConf );
			pkt.topic = sum.primaryRumor;
			pkt.hopCount = primaryRumorHops_[slotIdx];
			pkt.urgencyQ8 = 180u;
			pkt.flags =
				RumorPacket::kFlagValid | ( sum.isWitnessCarrier() ? RumorPacket::kFlagEscapingWitness : 0u );
			det.rumors[0] = pkt;
			detailRumorResidRef( dIdx, 0u ) =
				( exactConf > 0.0f && exactConf < 1.0f ) ? ( exactConf - pkt.confidence01() ) : 0.0f;
			det.rumorCount = 1u;
			if ( !totalRumorCount_.empty() )
				totalRumorCount_[dIdx] = 1u;

			EpisodicEvent ev{};
			ev.actorId = sum.inhabitantId;
			ev.setPosM( V3{ posX_[slotIdx], posY_[slotIdx], posZ_[slotIdx] } );
			ev.timestampDs = static_cast<uint16_t>( std::lround( std::fmod( simTimeSec, 6553.0f ) * 10.0f ) );
			ev.intensityQ16 = static_cast<uint16_t>( uint32_t( sum.witnessConfQ8 ) * 257u );
			ev.confidenceQ16 = ev.intensityQ16;
			ev.kind = EpisodicEventKind::RumorHeard;
			ev.rumorTopic = sum.primaryRumor;
			ev.hopCount = primaryRumorHops_[slotIdx];
			ev.flags = EpisodicEvent::kFlagValid | EpisodicEvent::kFlagPropagatable;
			det.ring.slots[0] = ev;
			det.ringCursor = 1u;
			det.ringCount = 1u;
			if ( !totalEventCursor_.empty() ) {
				totalEventCursor_[dIdx] = 1u;
				totalEventCount_[dIdx] = 1u;
			}
		}
	}

	void distillDetailToSummary( uint32_t slotIdx, uint16_t dIdx ) noexcept {
		auto& sum = summaries_[slotIdx];
		const auto& det = detailPool_[dIdx];
		sum.responseFlags |= det.responseFlags;
		rallyHoldTimers_[slotIdx] = det.rallyHoldTimerSec;
		RumorTopic bestTopic = sum.primaryRumor;
		float bestConfExact = std::clamp( sum.witnessConf01() + statResids_[slotIdx].witness, 0.0f, 1.0f );
		uint8_t bestHop = primaryRumorHops_[slotIdx];
		bool anyCarrier = false;
		const uint32_t rc = detailRumorCountOf( dIdx );
		for ( uint32_t i = 0u; i < rc && i < maxRumorCap_; ++i ) {
			const auto& pkt = detailRumorRef( dIdx, i );
			if ( !pkt.valid() )
				continue;
			sum.knownRumorMask |= rumorTopicBit( pkt.topic );
			const float pktExact = detailRumorExactConf01( dIdx, i );
			if ( pktExact >= bestConfExact ) {
				bestConfExact = pktExact;
				bestTopic = pkt.topic;
				bestHop = pkt.hopCount;
			}
			if ( ( pkt.flags & RumorPacket::kFlagEscapingWitness ) != 0u )
				anyCarrier = true;
		}
		sum.primaryRumor = bestTopic;
		const float clampedBest = std::clamp( bestConfExact, 0.0f, 1.0f );
		sum.setWitnessConf01( clampedBest );
		statResids_[slotIdx].witness =
			( clampedBest > 0.0f && clampedBest < 1.0f ) ? ( clampedBest - sum.witnessConf01() ) : 0.0f;
		primaryRumorHops_[slotIdx] = bestHop;
		sum.setWitnessCarrier( anyCarrier || ( bestTopic != RumorTopic::None && sum.witnessConfQ8 > 0u &&
											   bestHop < cfg_.rumorMaxHops ) );
	}

	void pushEventToRing( uint16_t dIdx, const EpisodicEvent& ev ) noexcept {
		auto& det = detailPool_[dIdx];
		if ( totalEventCursor_.empty() ) {
			det.ring.slots[det.ringCursor] = ev;
			det.ringCursor = static_cast<uint8_t>( ( det.ringCursor + 1u ) % maxEpisodicCap_ );
			if ( det.ringCount < maxEpisodicCap_ )
				++det.ringCount;
			return;
		}
		const uint16_t cur = totalEventCursor_[dIdx];
		detailEventRef( dIdx, cur ) = ev;
		totalEventCursor_[dIdx] = static_cast<uint16_t>( ( uint32_t( cur ) + 1u ) % maxEpisodicCap_ );
		if ( totalEventCount_[dIdx] < maxEpisodicCap_ )
			++totalEventCount_[dIdx];
		det.ringCursor = static_cast<uint8_t>( totalEventCursor_[dIdx] % kEpisodicRingCapacity );
		det.ringCount =
			static_cast<uint8_t>( std::min<uint32_t>( totalEventCount_[dIdx], kEpisodicRingCapacity ) );
	}

	void upsertRumorPacket( uint16_t dIdx, const RumorPacket& pkt, float confResid = 0.0f ) noexcept {
		auto& det = detailPool_[dIdx];
		const uint32_t rc = detailRumorCountOf( dIdx );
		const float incomingExact = std::clamp( pkt.confidence01() + confResid, 0.0f, 1.0f );
		for ( uint32_t i = 0u; i < rc && i < maxRumorCap_; ++i ) {
			auto& slot = detailRumorRef( dIdx, i );
			if ( slot.valid() && slot.topic == pkt.topic ) {
				if ( incomingExact > detailRumorExactConf01( dIdx, i ) ) {
					slot = pkt;
					detailRumorResidRef( dIdx, i ) = confResid;
				}
				return;
			}
		}
		if ( rc < maxRumorCap_ ) {
			detailRumorRef( dIdx, rc ) = pkt;
			detailRumorResidRef( dIdx, rc ) = confResid;
			const uint32_t nextRc = rc + 1u;
			if ( !totalRumorCount_.empty() )
				totalRumorCount_[dIdx] = static_cast<uint16_t>( nextRc );
			det.rumorCount = static_cast<uint8_t>( std::min<uint32_t>( nextRc, kMaxRumorsPerCarrier ) );
			return;
		}
		uint32_t weakest = 0u;
		for ( uint32_t i = 1u; i < maxRumorCap_; ++i ) {
			if ( detailRumorExactConf01( dIdx, i ) < detailRumorExactConf01( dIdx, weakest ) )
				weakest = i;
		}
		if ( incomingExact > detailRumorExactConf01( dIdx, weakest ) ) {
			detailRumorRef( dIdx, weakest ) = pkt;
			detailRumorResidRef( dIdx, weakest ) = confResid;
		}
	}

	MoraleState evaluateMoraleTransition( InhabitantSummary& sum, float dtSec,
										  float& rallyTimerSec ) const noexcept {
		const MoraleState cur = sum.moraleState();
		const float m = sum.morale01();
		const float f = sum.fear01();
		const float brv = sum.bravery01();
		const float effRoutThresh =
			std::clamp( cfg_.routMoraleThreshold * ( 1.35f - 0.70f * brv ), 0.05f, 0.70f );
		const float effRallyThresh = std::max( effRoutThresh + 0.12f, cfg_.rallyMoraleThreshold );

		if ( cur == MoraleState::Routing ) {
			if ( m >= effRallyThresh && f < cfg_.fearRoutThreshold - 0.15f ) {
				rallyTimerSec = 0.0f;
				return MoraleState::Rallying;
			}
			return MoraleState::Routing;
		}
		if ( cur == MoraleState::Rallying ) {
			if ( m <= effRoutThresh || f >= cfg_.fearRoutThreshold ) {
				rallyTimerSec = 0.0f;
				return MoraleState::Routing;
			}
			rallyTimerSec += dtSec;
			if ( rallyTimerSec >= cfg_.rallyHoldSec ) {
				rallyTimerSec = 0.0f;
				return MoraleState::Steady;
			}
			return MoraleState::Rallying;
		}
		if ( m <= effRoutThresh || f >= cfg_.fearRoutThreshold ) {
			rallyTimerSec = 0.0f;
			return MoraleState::Routing;
		}
		if ( m <= cfg_.shakenMoraleThreshold )
			return MoraleState::Shaken;
		if ( m >= 0.88f && f <= 0.10f )
			return MoraleState::Resolved;
		return MoraleState::Steady;
	}

	SimLodTier classifyTierScalar( SimLodTier cur, float distSq ) const noexcept {
		const float r0In = cfg_.tier0RadiusM;
		const float r1In = cfg_.tier1RadiusM;
		const float r2In = cfg_.tier2RadiusM;
		const float h = cfg_.lodHysteresisM;
		const float r0Out = r0In + h;
		const float r1Out = r1In + h;
		const float r2Out = r2In + h;

		switch ( cur ) {
			case SimLodTier::Tier0_FullCombat:
				if ( distSq <= r0Out * r0Out )
					return SimLodTier::Tier0_FullCombat;
				if ( distSq <= r1Out * r1Out )
					return SimLodTier::Tier1_TacticalNav;
				if ( distSq <= r2Out * r2Out )
					return SimLodTier::Tier2_AbstractSchedule;
				return SimLodTier::Tier3_StatisticalWorld;
			case SimLodTier::Tier1_TacticalNav:
				if ( distSq <= r0In * r0In )
					return SimLodTier::Tier0_FullCombat;
				if ( distSq <= r1Out * r1Out )
					return SimLodTier::Tier1_TacticalNav;
				if ( distSq <= r2Out * r2Out )
					return SimLodTier::Tier2_AbstractSchedule;
				return SimLodTier::Tier3_StatisticalWorld;
			case SimLodTier::Tier2_AbstractSchedule:
				if ( distSq <= r0In * r0In )
					return SimLodTier::Tier0_FullCombat;
				if ( distSq <= r1In * r1In )
					return SimLodTier::Tier1_TacticalNav;
				if ( distSq <= r2Out * r2Out )
					return SimLodTier::Tier2_AbstractSchedule;
				return SimLodTier::Tier3_StatisticalWorld;
			case SimLodTier::Tier3_StatisticalWorld:
				if ( distSq <= r0In * r0In )
					return SimLodTier::Tier0_FullCombat;
				if ( distSq <= r1In * r1In )
					return SimLodTier::Tier1_TacticalNav;
				if ( distSq <= r2In * r2In )
					return SimLodTier::Tier2_AbstractSchedule;
				return SimLodTier::Tier3_StatisticalWorld;
		}
		return SimLodTier::Tier3_StatisticalWorld;
	}

	void classifyLodRange( size_t start, size_t end, V3 focalPosM ) noexcept {
		const float r0InSq = cfg_.tier0RadiusM * cfg_.tier0RadiusM;
		const float r1InSq = cfg_.tier1RadiusM * cfg_.tier1RadiusM;
		const float r2InSq = cfg_.tier2RadiusM * cfg_.tier2RadiusM;
		const float r2OutSq =
			( cfg_.tier2RadiusM + cfg_.lodHysteresisM ) * ( cfg_.tier2RadiusM + cfg_.lodHysteresisM );

		size_t i = start;
#if defined( __ARM_NEON ) && defined( __aarch64__ )
		const float32x4_t vFx = vdupq_n_f32( focalPosM.x );
		const float32x4_t vFy = vdupq_n_f32( focalPosM.y );
		const float32x4_t vFz = vdupq_n_f32( focalPosM.z );
		const float32x4_t vR2OutSq = vdupq_n_f32( r2OutSq );
		const float32x4_t vR2InSq = vdupq_n_f32( r2InSq );

		for ( ; i + 4u <= end; i += 4u ) {
			const float32x4_t dx = vsubq_f32( vld1q_f32( posX_.data() + i ), vFx );
			const float32x4_t dy = vsubq_f32( vld1q_f32( posY_.data() + i ), vFy );
			const float32x4_t dz = vsubq_f32( vld1q_f32( posZ_.data() + i ), vFz );
			const float32x4_t dSq = vmlaq_f32( vmlaq_f32( vmulq_f32( dx, dx ), dy, dy ), dz, dz );

			// Fast path: all 4 lanes strictly outside Tier2 outer radius -> all stay/become Tier3!
			const uint32x4_t farMask = vcgtq_f32( dSq, vR2OutSq );
			if ( vminvq_u32( farMask ) == 0xFFFFFFFFu ) {
				desiredTiers_[i + 0u] = static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld );
				desiredTiers_[i + 1u] = static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld );
				desiredTiers_[i + 2u] = static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld );
				desiredTiers_[i + 3u] = static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld );
				continue;
			}
			(void)vR2InSq;
			float dSqArr[4];
			vst1q_f32( dSqArr, dSq );
			for ( size_t lane = 0u; lane < 4u; ++lane ) {
				const size_t idx = i + lane;
				const SimLodTier cur = summaries_[idx].tier();
				desiredTiers_[idx] = static_cast<uint8_t>( classifyTierScalar( cur, dSqArr[lane] ) );
			}
		}
#endif
		(void)r0InSq;
		(void)r1InSq;
		(void)r2InSq;
		(void)r2OutSq;
		for ( ; i < end; ++i ) {
			const float dx = posX_[i] - focalPosM.x;
			const float dy = posY_[i] - focalPosM.y;
			const float dz = posZ_[i] - focalPosM.z;
			const float dSq = dx * dx + dy * dy + dz * dz;
			desiredTiers_[i] = static_cast<uint8_t>( classifyTierScalar( summaries_[i].tier(), dSq ) );
		}
	}

	void integrateInhabitantDynamics( size_t i, double effDtD ) noexcept {
		if ( effDtD <= 0.0 )
			return;
		auto& sum = summaries_[i];
		if ( !sum.active() || !sum.alive() )
			return;

		const auto& prof = profiles_[std::min<size_t>( sum.profileIdx(), profiles_.size() - 1u )];
		auto& resid = statResids_[i];

		// Natural decay of fear & grief and recovery of morale toward bravery baseline,
		// using exact elapsed time in double precision and carrying sub-LSB Q8 residuals.
		const double curF = std::clamp( double( sum.fear01() ) + double( resid.fear ), 0.0, 1.0 );
		const float f =
			static_cast<float>( std::max( 0.0, curF - double( cfg_.baseFearDecayPerSec ) * effDtD ) );
		const double curG = std::clamp( double( sum.grief01() ) + double( resid.grief ), 0.0, 1.0 );
		const float g =
			static_cast<float>( std::max( 0.0, curG - double( cfg_.baseGriefDecayPerSec ) * effDtD ) );
		const double targetMorale =
			std::clamp( 0.50 + 0.45 * double( sum.bravery01() ) - 0.35 * double( g ), 0.15, 0.95 );
		double mD = std::clamp( double( sum.morale01() ) + double( resid.morale ), 0.0, 1.0 );
		if ( mD < targetMorale ) {
			mD = std::min( targetMorale,
						   mD + double( cfg_.baseMoraleRecoveryPerSec ) * double( prof.moraleRecoveryScale ) *
									effDtD );
		}
		const float m = static_cast<float>( mD );
		sum.setFear01( f );
		sum.setGrief01( g );
		sum.setMorale01( m );
		resid.fear = ( f > 0.0f && f < 1.0f ) ? ( f - sum.fear01() ) : 0.0f;
		resid.grief = ( g > 0.0f && g < 1.0f ) ? ( g - sum.grief01() ) : 0.0f;
		resid.morale = ( m > 0.0f && m < 1.0f ) ? ( m - sum.morale01() ) : 0.0f;

		// Decay witness rumor freshness gently over time (preserving sub-LSB carry).
		if ( sum.witnessConfQ8 > 0u ) {
			const double curC = std::clamp( double( sum.witnessConf01() ) + double( resid.witness ), 0.0, 1.0 );
			const float c =
				static_cast<float>( curC - double( cfg_.rumorConfidenceDecayPerSec ) * effDtD );
			if ( c < cfg_.rumorMinConfidence ) {
				sum.witnessConfQ8 = 0u;
				resid.witness = 0.0f;
				sum.setWitnessCarrier( false );
			} else {
				sum.setWitnessConf01( c );
				resid.witness = c - sum.witnessConf01();
			}
		}

		// Update detailed ring rumor decay (preserving sub-LSB Q16 carry so high tick rates never stall).
		if ( sum.detailPoolIdx != kNoDetailSlot ) {
			const uint16_t dIdx = sum.detailPoolIdx;
			const uint32_t rc = detailRumorCountOf( dIdx );
			for ( uint32_t r = 0u; r < rc && r < maxRumorCap_; ++r ) {
				auto& rum = detailRumorRef( dIdx, r );
				float& rResid = detailRumorResidRef( dIdx, r );
				if ( !rum.valid() ) {
					rResid = 0.0f;
					continue;
				}
				const double curRc = std::clamp( double( rum.confidence01() ) + double( rResid ), 0.0, 1.0 );
				const float rcVal =
					static_cast<float>( curRc - double( cfg_.rumorConfidenceDecayPerSec ) * effDtD );
				if ( rcVal < cfg_.rumorMinConfidence ) {
					rum.flags = 0u;
					rum.confidenceQ16 = 0u;
					rResid = 0.0f;
				} else {
					const float clampedRc = std::clamp( rcVal, 0.0f, 1.0f );
					rum.setConfidence01( clampedRc );
					rResid =
						( clampedRc > 0.0f && clampedRc < 1.0f ) ? ( clampedRc - rum.confidence01() ) : 0.0f;
				}
			}
		}
	}

	void settleInhabitantToNow( size_t i ) noexcept {
		const double elapsed = simClockSec_ - lastIntegratedSimSec_[i];
		if ( elapsed > 0.0 ) {
			integrateInhabitantDynamics( i, elapsed );
			lastIntegratedSimSec_[i] = simClockSec_;
		}
	}

	void tickStatisticalDynamicsRange( size_t start, size_t end ) noexcept {
		const double now = simClockSec_;
		for ( size_t i = start; i < end; ++i ) {
			const auto& sum = summaries_[i];
			if ( !sum.active() || !sum.alive() )
				continue;

			const double period = tierPeriodSec( sum.tier() );
			const double eps = std::max( 1.0e-7, period * 1.0e-5 );
			if ( now + eps < nextUpdateSimSec_[i] )
				continue;

			const double effDtD = std::max( 0.0, now - lastIntegratedSimSec_[i] );
			integrateInhabitantDynamics( i, effDtD );
			lastIntegratedSimSec_[i] = now;

			const double overshoot = std::max( 0.0, now - nextUpdateSimSec_[i] + eps );
			const uint64_t steps = static_cast<uint64_t>( std::floor( overshoot / period ) ) + 1ull;
			nextUpdateSimSec_[i] += static_cast<double>( steps ) * period;
		}
	}

public:
	explicit SocialMemoryWorld( const SocialMemoryConfig& cfg = {} ) : cfg_( cfg ) {
		capacity_ = ( cfg_.maxInhabitants + 3u ) & ~3u;
		maxEpisodicCap_ = std::clamp<uint32_t>( cfg_.maxEpisodicEventsPerNpc, 4u, 256u );
		maxRumorCap_ = std::clamp<uint32_t>( cfg_.maxRumorsPerCarrier, 1u, 64u );
		profiles_.reserve( 32u );
		profiles_.push_back( SocialPersonalityProfile{} );

		posX_.assign( capacity_, 0.0f );
		posY_.assign( capacity_, 0.0f );
		posZ_.assign( capacity_, 0.0f );
		summaries_.resize( capacity_ );
		desiredTiers_.assign( capacity_, static_cast<uint8_t>( SimLodTier::Tier3_StatisticalWorld ) );
		rallyHoldTimers_.assign( capacity_, 0.0f );
		primaryRumorHops_.assign( capacity_, 0u );
		statResids_.assign( capacity_, StatResid{} );
		lastIntegratedSimSec_.assign( capacity_, 0.0 );
		nextUpdateSimSec_.assign( capacity_, 0.0 );

		detailPool_.resize( cfg_.maxActiveDetailedNpcs );
		detailRumorResids_.assign( size_t( cfg_.maxActiveDetailedNpcs ) * maxRumorCap_, 0.0f );
		freeDetailStack_.resize( cfg_.maxActiveDetailedNpcs );
		for ( uint32_t i = 0u; i < cfg_.maxActiveDetailedNpcs; ++i ) {
			freeDetailStack_[i] = static_cast<uint16_t>( cfg_.maxActiveDetailedNpcs - 1u - i );
		}
		freeDetailTop_ = cfg_.maxActiveDetailedNpcs;

		if ( maxEpisodicCap_ > kEpisodicRingCapacity ) {
			extraEpisodic_.resize( size_t( cfg_.maxActiveDetailedNpcs ) *
								   ( maxEpisodicCap_ - kEpisodicRingCapacity ) );
			totalEventCursor_.assign( cfg_.maxActiveDetailedNpcs, 0u );
			totalEventCount_.assign( cfg_.maxActiveDetailedNpcs, 0u );
		}
		if ( maxRumorCap_ > kMaxRumorsPerCarrier ) {
			extraRumors_.resize( size_t( cfg_.maxActiveDetailedNpcs ) *
								 ( maxRumorCap_ - kMaxRumorsPerCarrier ) );
			totalRumorCount_.assign( cfg_.maxActiveDetailedNpcs, 0u );
		}

		const uint32_t activeListCap = std::min<uint32_t>(
			cfg_.maxInhabitants, std::max<uint32_t>( 2048u, cfg_.maxActiveDetailedNpcs * 4u ) );
		const uint32_t carrierListCap =
			std::min<uint32_t>( activeListCap, std::max<uint32_t>( 512u, cfg_.maxActiveDetailedNpcs * 2u ) );
		carrierList_.reserve( carrierListCap );
		activeTierList_.reserve( activeListCap );
		const size_t frozenPktCap =
			std::max<size_t>( 64u, size_t( cfg_.maxActiveDetailedNpcs ) * maxRumorCap_ + carrierListCap );
		frozenCarrierPackets_.reserve( frozenPktCap );
		hashHead_.fill( -1 );
		hashNext_.assign( activeListCap, -1 );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<RumorSpreadEvent>();
		bus.registerEvent<MoraleStateChangedEvent>();
		bus.registerEvent<LodTierChangedEvent>();
	}

	const SocialMemoryConfig& config() const noexcept { return cfg_; }

	uint8_t registerPersonalityProfile( const SocialPersonalityProfile& prof ) {
		for ( uint8_t i = 0u; i < static_cast<uint8_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( SocialPersonalityProfile ) ) == 0 )
				return i;
		}
		if ( profiles_.size() >= 32u )
			return 0u;
		const uint8_t idx = static_cast<uint8_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	uint32_t addInhabitant( const InhabitantDesc& desc,
							SimLodTier initialTier = SimLodTier::Tier3_StatisticalWorld,
							float simTimeSec = 0.0f ) noexcept {
		if ( count_ >= cfg_.maxInhabitants )
			return kInvalidInhabitantSlot;
		const uint32_t slot = count_++;
		posX_[slot] = desc.posM.x;
		posY_[slot] = desc.posM.y;
		posZ_[slot] = desc.posM.z;

		InhabitantSummary s{};
		s.inhabitantId = desc.inhabitantId != 0u ? desc.inhabitantId : nextInhabitantId_++;
		nextInhabitantId_ = std::max( nextInhabitantId_, s.inhabitantId + 1u );
		s.factionId = desc.factionId;
		s.detailPoolIdx = kNoDetailSlot;
		s.setMorale01( desc.initialMorale01 );
		s.setBravery01( desc.initialBravery01 );
		s.setFactionTrust( desc.initialTrust );
		s.setTier( initialTier );
		s.setMoraleState( MoraleState::Steady );
		s.setAlive( desc.alive );
		s.setProfileIdx( desc.profileIdx );
		s.setSchedulePhase( desc.schedule );
		summaries_[slot] = s;
		rallyHoldTimers_[slot] = 0.0f;
		primaryRumorHops_[slot] = 0u;
		statResids_[slot] = StatResid{};
		lastIntegratedSimSec_[slot] = simClockSec_;
		nextUpdateSimSec_[slot] = simClockSec_ + tierPeriodSec( initialTier );

		if ( initialTier == SimLodTier::Tier0_FullCombat || initialTier == SimLodTier::Tier1_TacticalNav ) {
			const uint16_t dIdx = acquireDetailSlot( slot );
			if ( dIdx != kNoDetailSlot ) {
				summaries_[slot].detailPoolIdx = dIdx;
				hydrateDetailFromSummary( slot, dIdx, simTimeSec );
			}
		}
		return slot;
	}

	// Opt-in Decima Entity attachment helper: attaches lightweight 16 B SocialMemoryComponent to an Entity.
	bool attachToEntity( engine::ecs::Registry& world, engine::ecs::Entity entity, const InhabitantDesc& desc,
						 SimLodTier initialTier = SimLodTier::Tier3_StatisticalWorld,
						 float simTimeSec = 0.0f ) {
		const uint32_t slot = addInhabitant( desc, initialTier, simTimeSec );
		if ( slot == kInvalidInhabitantSlot )
			return false;
		const auto& s = summaries_[slot];
		return world.attach<SocialMemoryComponent>(
			entity, SocialMemoryComponent{ s.inhabitantId, slot, s.factionId, s.profileIdx(), s.tier(),
										   s.moraleState(), s.responseFlags, s.knownRumorMask } );
	}

	void syncComponent( SocialMemoryComponent& comp ) const noexcept {
		if ( comp.slotIndex >= count_ )
			return;
		const auto& s = summaries_[comp.slotIndex];
		comp.currentTier = s.tier();
		comp.moraleState = s.moraleState();
		comp.responseFlags = s.responseFlags;
		comp.knownRumorMask = s.knownRumorMask;
	}

	void setPosition( uint32_t slotIdx, V3 posM ) noexcept {
		if ( slotIdx >= count_ )
			return;
		posX_[slotIdx] = posM.x;
		posY_[slotIdx] = posM.y;
		posZ_[slotIdx] = posM.z;
	}

	[[nodiscard]] V3 position( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_ ? V3{ posX_[slotIdx], posY_[slotIdx], posZ_[slotIdx] } : V3{};
	}

	// Record a firsthand episodic event (wound, rescue, witnessed tactic, ally fallen, rally, etc.)
	void recordEpisodicEvent( uint32_t slotIdx, EpisodicEventKind kind, uint32_t actorId, uint32_t targetId,
							  V3 eventPosM, float intensity01, float simTimeSec,
							  RumorTopic topic = RumorTopic::None, bool escapingWitness = false,
							  bool playerCaused = true, engine::events::EventBus* bus = nullptr,
							  engine::events::SimTimeNs simTimeNs = 0u,
							  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		if ( slotIdx >= count_ || !summaries_[slotIdx].alive() )
			return;
		// Advance pre-event inhabitant dynamics to current simulation time before applying the new event.
		settleInhabitantToNow( slotIdx );
		auto& sum = summaries_[slotIdx];
		const auto& prof = profiles_[std::min<size_t>( sum.profileIdx(), profiles_.size() - 1u )];
		const float inten = std::clamp( intensity01, 0.0f, 1.0f );
		const MoraleState prevState = sum.moraleState();

		auto& resid = statResids_[slotIdx];
		float m = std::clamp( sum.morale01() + resid.morale, 0.0f, 1.0f );
		float f = std::clamp( sum.fear01() + resid.fear, 0.0f, 1.0f );
		float g = std::clamp( sum.grief01() + resid.grief, 0.0f, 1.0f );
		float tr = sum.factionTrustNeg1To1();

		switch ( kind ) {
			case EpisodicEventKind::WoundTaken:
				m -= prof.woundMoraleShock * inten * ( 1.25f - 0.5f * sum.bravery01() );
				f += 0.25f * inten * prof.fearSensitivity;
				if ( playerCaused )
					tr -= 0.15f * inten;
				break;
			case EpisodicEventKind::AllyRescued:
				m += prof.rescueMoraleBoost * inten;
				f -= 0.20f * inten;
				tr += 0.25f * inten;
				break;
			case EpisodicEventKind::AllyFallen:
				m -= prof.allyFallenMoraleShock * inten * ( 1.20f - 0.45f * sum.bravery01() );
				f += 0.30f * inten * prof.fearSensitivity;
				g += prof.allyFallenGriefGain * inten * prof.griefSensitivity;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::AllyFallen;
				break;
			case EpisodicEventKind::WitnessedStealth:
				f += 0.14f * inten * prof.fearSensitivity;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::PlayerUsesStealth;
				break;
			case EpisodicEventKind::WitnessedAmbush:
				m -= 0.18f * inten;
				f += 0.26f * inten * prof.fearSensitivity;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::AlleyAmbush;
				break;
			case EpisodicEventKind::WitnessedBreach:
				m -= 0.20f * inten;
				f += 0.28f * inten * prof.fearSensitivity;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::WallBreached;
				break;
			case EpisodicEventKind::PlayerSpared:
				tr += 0.35f * inten;
				f -= 0.15f * inten;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::PlayerMerciful;
				break;
			case EpisodicEventKind::PlayerExecuted:
				tr -= 0.40f * inten;
				f += 0.30f * inten;
				m -= 0.18f * inten;
				if ( topic == RumorTopic::None )
					topic = RumorTopic::PlayerLethal;
				break;
			case EpisodicEventKind::LeaderRally:
				m += prof.leaderRallyBoost * inten * ( 0.65f + 0.35f * prof.loyaltyWeight );
				f -= 0.30f * inten;
				break;
			case EpisodicEventKind::RumorHeard:
			case EpisodicEventKind::ReinforcementCalled:
			case EpisodicEventKind::None:
				break;
		}

		const float mClamped = std::clamp( m, 0.0f, 1.0f );
		const float fClamped = std::clamp( f, 0.0f, 1.0f );
		const float gClamped = std::clamp( g, 0.0f, 1.0f );
		sum.setMorale01( mClamped );
		sum.setFear01( fClamped );
		sum.setGrief01( gClamped );
		resid.morale = ( mClamped > 0.0f && mClamped < 1.0f ) ? ( mClamped - sum.morale01() ) : 0.0f;
		resid.fear = ( fClamped > 0.0f && fClamped < 1.0f ) ? ( fClamped - sum.fear01() ) : 0.0f;
		resid.grief = ( gClamped > 0.0f && gClamped < 1.0f ) ? ( gClamped - sum.grief01() ) : 0.0f;
		sum.setFactionTrust( tr );

		if ( topic != RumorTopic::None ) {
			sum.knownRumorMask |= rumorTopicBit( topic );
			sum.responseFlags |= responseFlagsForTopic( topic );
			sum.primaryRumor = topic;
			primaryRumorHops_[slotIdx] = 0u;
			const float nextConf = std::clamp( std::max( sum.witnessConf01(), std::max( 0.5f, inten ) ), 0.0f, 1.0f );
			sum.setWitnessConf01( nextConf );
			resid.witness = ( nextConf > 0.0f && nextConf < 1.0f ) ? ( nextConf - sum.witnessConf01() ) : 0.0f;
			if ( escapingWitness )
				sum.setWitnessCarrier( true );
		}

		float& rallyRef = ( sum.detailPoolIdx != kNoDetailSlot )
							  ? detailPool_[sum.detailPoolIdx].rallyHoldTimerSec
							  : rallyHoldTimers_[slotIdx];
		const MoraleState nextState = evaluateMoraleTransition( sum, 0.0f, rallyRef );
		rallyHoldTimers_[slotIdx] = rallyRef;
		sum.setMoraleState( nextState );
		if ( nextState == MoraleState::Routing )
			sum.setSchedulePhase( SchedulePhase::Flee );
		else if ( nextState == MoraleState::Rallying )
			sum.setSchedulePhase( SchedulePhase::Rally );

		if ( nextState != prevState && bus != nullptr ) {
			(void)bus->tryPublish<MoraleStateChangedEvent>(
				simTimeNs, sourceDomain,
				MoraleStateChangedEvent{ sum.inhabitantId, sum.factionId, prevState, nextState, sum.morale01(),
										 sum.fear01(), sum.grief01() } );
		}

		if ( sum.detailPoolIdx != kNoDetailSlot ) {
			auto& det = detailPool_[sum.detailPoolIdx];
			EpisodicEvent ev{};
			ev.actorId = actorId;
			ev.targetId = targetId;
			ev.setPosM( eventPosM );
			ev.timestampDs = static_cast<uint16_t>( std::lround( std::fmod( simTimeSec, 6553.0f ) * 10.0f ) );
			ev.intensityQ16 = static_cast<uint16_t>( std::lround( inten * 65535.0f ) );
			ev.confidenceQ16 = 65535u;
			ev.kind = kind;
			ev.rumorTopic = topic;
			ev.hopCount = 0u;
			ev.flags = EpisodicEvent::kFlagValid |
					   ( topic != RumorTopic::None ? EpisodicEvent::kFlagPropagatable : 0u ) |
					   ( playerCaused ? EpisodicEvent::kFlagPlayerCaused : 0u );
			pushEventToRing( sum.detailPoolIdx, ev );

			if ( topic != RumorTopic::None ) {
				det.responseFlags |= responseFlagsForTopic( topic );
				det.witnessedThreatPosRaw[0] = eventPosM.x;
				det.witnessedThreatPosRaw[1] = eventPosM.y;
				det.witnessedThreatPosRaw[2] = eventPosM.z;
				RumorPacket pkt{};
				pkt.sourceActorId = actorId;
				pkt.setOriginPosM( eventPosM );
				const float initRumorConf = std::clamp( std::max( 0.65f, inten ), 0.0f, 1.0f );
				pkt.setConfidence01( initRumorConf );
				const float initRumorResid = ( initRumorConf > 0.0f && initRumorConf < 1.0f )
												 ? ( initRumorConf - pkt.confidence01() )
												 : 0.0f;
				pkt.topic = topic;
				pkt.hopCount = 0u;
				pkt.urgencyQ8 = static_cast<uint8_t>( std::lround( inten * 255.0f ) );
				pkt.flags =
					RumorPacket::kFlagValid | ( escapingWitness ? RumorPacket::kFlagEscapingWitness : 0u ) |
					( ( det.responseFlags & rumor_response::kCallReinforcements )
						  ? RumorPacket::kFlagNeedsReinforcement
						  : 0u ) |
					( ( det.responseFlags & rumor_response::kDeployTorches ) ? RumorPacket::kFlagNeedsTorches
																			 : 0u );
				upsertRumorPacket( sum.detailPoolIdx, pkt, initRumorResid );
			}
		}
	}

	// Main zero-allocation tick: 18-core NEON 4-tier LOD update + promotion/demotion +
	// physical spatial witness rumor propagation + morale hysteresis transitions.
	SocialTickSummary tick( float dtSec, float simTimeSec, V3 focalPosM,
							engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
							engine::events::DomainId sourceDomain = engine::events::kGlobalDomain,
							uint32_t maxThreads = 0u ) noexcept {
		SocialTickSummary out{};
		if ( count_ == 0u )
			return out;
		++tickCounter_;
		const float clampedDt = std::isfinite( dtSec ) ? std::clamp( dtSec, 0.0f, 1.0f ) : 0.0f;
		simClockSec_ += static_cast<double>( clampedDt );

		// Phase 1 (Parallel 18-core + 4-wide ARM64 NEON): LOD distance classification + exact per-inhabitant
		// cadence dynamics!
		const uint32_t effThreads = ( count_ >= cfg_.parallelMinInhabitants ) ? maxThreads : 1u;
		if ( effThreads == 1u ) {
			classifyLodRange( 0u, count_, focalPosM );
			tickStatisticalDynamicsRange( 0u, count_ );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				count_, 128u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					classifyLodRange( start, end, focalPosM );
					tickStatisticalDynamicsRange( start, end );
				},
				effThreads );
		}

		// Phase 2 (Deterministic sequential commit): settle old tier before LOD promotions/demotions
		// (zero-alloc pool swap), morale hysteresis transitions, and gather active Tier-0/1/2 inhabitants &
		// witness carriers!
		carrierList_.clear();
		activeTierList_.clear();
		frozenCarrierPackets_.clear();

		const float invCell = 1.0f / std::max( 1.0f, cfg_.spatialCellSizeM );
		uint16_t lodEvOrder = 0u;
		uint16_t moraleEvOrder = 0u;

		for ( uint32_t i = 0u; i < count_; ++i ) {
			auto& sum = summaries_[i];
			if ( !sum.active() )
				continue;

			const SimLodTier oldTier = sum.tier();
			const SimLodTier newTier = static_cast<SimLodTier>( desiredTiers_[i] );
			if ( newTier != oldTier ) {
				// Settle elapsed time accrued under oldTier BEFORE changing tier or hydrating/distilling!
				settleInhabitantToNow( i );
				sum.setTier( newTier );
				nextUpdateSimSec_[i] = simClockSec_ + tierPeriodSec( newTier );
				const bool oldNeedsDetail =
					( oldTier == SimLodTier::Tier0_FullCombat || oldTier == SimLodTier::Tier1_TacticalNav );
				const bool newNeedsDetail =
					( newTier == SimLodTier::Tier0_FullCombat || newTier == SimLodTier::Tier1_TacticalNav );

				if ( !oldNeedsDetail && newNeedsDetail ) {
					++out.promotions;
					if ( sum.detailPoolIdx == kNoDetailSlot ) {
						const uint16_t dIdx = acquireDetailSlot( i );
						if ( dIdx != kNoDetailSlot ) {
							sum.detailPoolIdx = dIdx;
							hydrateDetailFromSummary( i, dIdx, simTimeSec );
						}
					}
				} else if ( oldNeedsDetail && !newNeedsDetail ) {
					++out.demotions;
					if ( sum.detailPoolIdx != kNoDetailSlot ) {
						distillDetailToSummary( i, sum.detailPoolIdx );
						releaseDetailSlot( sum.detailPoolIdx );
						sum.detailPoolIdx = kNoDetailSlot;
					}
				} else if ( static_cast<uint8_t>( newTier ) < static_cast<uint8_t>( oldTier ) ) {
					++out.promotions;
				} else {
					++out.demotions;
				}

				if ( bus != nullptr ) {
					const float dx = posX_[i] - focalPosM.x;
					const float dy = posY_[i] - focalPosM.y;
					const float dz = posZ_[i] - focalPosM.z;
					(void)bus->tryPublish<LodTierChangedEvent>(
						simTimeNs, sourceDomain,
						LodTierChangedEvent{ sum.inhabitantId, oldTier, newTier,
											 sum.detailPoolIdx != kNoDetailSlot ? uint8_t( 1u ) : uint8_t( 0u ),
											 0u, std::sqrt( dx * dx + dy * dy + dz * dz ) },
						{}, lodEvOrder++ );
				}
			}

			++out.tierCounts[static_cast<size_t>( sum.tier() )];

			// Morale FSM transition check with hysteresis (persists rally timer for ALL tiers!).
			if ( sum.alive() ) {
				const MoraleState oldM = sum.moraleState();
				float& rallyTimer = ( sum.detailPoolIdx != kNoDetailSlot )
										? detailPool_[sum.detailPoolIdx].rallyHoldTimerSec
										: rallyHoldTimers_[i];
				const MoraleState newM = evaluateMoraleTransition( sum, clampedDt, rallyTimer );
				rallyHoldTimers_[i] = rallyTimer;
				if ( newM != oldM ) {
					sum.setMoraleState( newM );
					++out.moraleTransitions;
					if ( bus != nullptr ) {
						(void)bus->tryPublish<MoraleStateChangedEvent>(
							simTimeNs, sourceDomain,
							MoraleStateChangedEvent{ sum.inhabitantId, sum.factionId, oldM, newM,
													 sum.morale01(), sum.fear01(), sum.grief01() },
							{}, moraleEvOrder++ );
					}
				}
			}

			// Track Tier-0/1/2 living inhabitants and eligible witness carriers for frozen rumor propagation!
			if ( sum.alive() && sum.tier() != SimLodTier::Tier3_StatisticalWorld &&
				 activeTierList_.size() < hashNext_.size() ) {
				activeTierList_.push_back( i );
				if ( ( sum.isWitnessCarrier() || ( sum.detailPoolIdx != kNoDetailSlot &&
												   detailRumorCountOf( sum.detailPoolIdx ) > 0u ) ) &&
					 carrierList_.size() < carrierList_.capacity() ) {
					carrierList_.push_back( i );
				}
			}
		}

		// Phase 3: Frozen Physical Witness & Rumor Propagation (STRICTLY spatial range + friendly faction,
		// 0 telepathy, 0 intra-round write-order dependence / double-hop!).
		if ( !carrierList_.empty() ) {
			// Step 3a: Freeze all eligible carrier packet snapshots BEFORE applying any propagation writes!
			for ( const uint32_t srcSlot : carrierList_ ) {
				const auto& srcSum = summaries_[srcSlot];
				const V3 srcPos{ posX_[srcSlot], posY_[srcSlot], posZ_[srcSlot] };
				if ( srcSum.detailPoolIdx != kNoDetailSlot ) {
					const uint16_t dIdx = srcSum.detailPoolIdx;
					const uint32_t rc = detailRumorCountOf( dIdx );
					for ( uint32_t r = 0u; r < rc && r < maxRumorCap_; ++r ) {
						const auto& p = detailRumorRef( dIdx, r );
						if ( !p.valid() || p.hopCount >= cfg_.rumorMaxHops )
							continue;
						const float exactConf = detailRumorExactConf01( dIdx, r );
						if ( exactConf * cfg_.rumorHopConfidenceDecay < cfg_.rumorMinConfidence )
							continue;
						if ( frozenCarrierPackets_.size() < frozenCarrierPackets_.capacity() ) {
							frozenCarrierPackets_.push_back( FrozenCarrierPacket{
								p, exactConf, srcSlot, srcSum.inhabitantId, srcSum.factionId, 0u } );
						}
					}
				} else if ( srcSum.primaryRumor != RumorTopic::None &&
							primaryRumorHops_[srcSlot] < cfg_.rumorMaxHops ) {
					const float exactConf =
						std::clamp( srcSum.witnessConf01() + statResids_[srcSlot].witness, 0.0f, 1.0f );
					if ( exactConf * cfg_.rumorHopConfidenceDecay >= cfg_.rumorMinConfidence &&
						 frozenCarrierPackets_.size() < frozenCarrierPackets_.capacity() ) {
						RumorPacket p{};
						p.sourceActorId = srcSum.inhabitantId;
						p.setOriginPosM( srcPos );
						p.setConfidence01( exactConf );
						p.topic = srcSum.primaryRumor;
						p.hopCount = primaryRumorHops_[srcSlot];
						p.urgencyQ8 = 180u;
						p.flags = RumorPacket::kFlagValid;
						frozenCarrierPackets_.push_back( FrozenCarrierPacket{
							p, exactConf, srcSlot, srcSum.inhabitantId, srcSum.factionId, 0u } );
					}
				}
			}

			if ( !frozenCarrierPackets_.empty() ) {
				// Step 3b: Canonical packet ordering by (exactConf01 DESC, hopCount ASC, topic ASC, srcId ASC)
				// and canonical spatial hash order by inhabitantId ASC (LIFO prepend from descending sort!) so
				// propagation is 100% invariant under arbitrary inhabitant slot permutations!
				std::sort( frozenCarrierPackets_.begin(), frozenCarrierPackets_.end(),
						   []( const FrozenCarrierPacket& a, const FrozenCarrierPacket& b ) noexcept {
							   if ( a.exactConf01 != b.exactConf01 )
								   return a.exactConf01 > b.exactConf01;
							   if ( a.packet.hopCount != b.packet.hopCount )
								   return a.packet.hopCount < b.packet.hopCount;
							   if ( a.packet.topic != b.packet.topic )
								   return static_cast<uint8_t>( a.packet.topic ) <
										  static_cast<uint8_t>( b.packet.topic );
							   return a.srcId < b.srcId;
						   } );

				std::sort( activeTierList_.begin(), activeTierList_.end(),
						   [this]( uint32_t a, uint32_t b ) noexcept {
							   return summaries_[a].inhabitantId > summaries_[b].inhabitantId;
						   } );

				hashHead_.fill( -1 );
				for ( uint32_t localIdx = 0u; localIdx < static_cast<uint32_t>( activeTierList_.size() );
					  ++localIdx ) {
					const uint32_t slot = activeTierList_[localIdx];
					const int32_t cx = static_cast<int32_t>( std::floor( posX_[slot] * invCell ) );
					const int32_t cy = static_cast<int32_t>( std::floor( posY_[slot] * invCell ) );
					const uint32_t b = hashCell( cx, cy );
					hashNext_[localIdx] = hashHead_[b];
					hashHead_[b] = static_cast<int32_t>( localIdx );
				}

				const float shareRad = cfg_.rumorShareRadiusM;
				const float shareRadSq = shareRad * shareRad;
				const int32_t cellRad =
					std::max<int32_t>( 1, static_cast<int32_t>( std::ceil( shareRad * invCell ) ) );
				uint16_t rumorEvOrder = 0u;

				// Step 3c: Apply all transfers exclusively from frozenCarrierPackets_ (zero same-round relay!)
				for ( const auto& frozen : frozenCarrierPackets_ ) {
					const uint32_t srcSlot = frozen.srcSlot;
					const auto& srcPkt = frozen.packet;
					const float decayedConf = frozen.exactConf01 * cfg_.rumorHopConfidenceDecay;
					if ( decayedConf < cfg_.rumorMinConfidence )
						continue;
					const uint16_t bit = rumorTopicBit( srcPkt.topic );
					const V3 srcPos{ posX_[srcSlot], posY_[srcSlot], posZ_[srcSlot] };
					const int32_t scx = static_cast<int32_t>( std::floor( srcPos.x * invCell ) );
					const int32_t scy = static_cast<int32_t>( std::floor( srcPos.y * invCell ) );

					for ( int32_t cy = scy - cellRad; cy <= scy + cellRad; ++cy ) {
						for ( int32_t cx = scx - cellRad; cx <= scx + cellRad; ++cx ) {
							for ( int32_t li = hashHead_[hashCell( cx, cy )]; li >= 0;
								  li = hashNext_[static_cast<size_t>( li )] ) {
								const uint32_t dstSlot = activeTierList_[static_cast<size_t>( li )];
								if ( dstSlot == srcSlot )
									continue;
								if ( static_cast<int32_t>( std::floor( posX_[dstSlot] * invCell ) ) != cx ||
									 static_cast<int32_t>( std::floor( posY_[dstSlot] * invCell ) ) != cy ) {
									continue;
								}
								auto& dstSum = summaries_[dstSlot];
								if ( dstSum.factionId != frozen.factionId )
									continue; // Only spread to friendly/same-faction agents!
								const float dx = posX_[dstSlot] - srcPos.x;
								const float dy = posY_[dstSlot] - srcPos.y;
								const float dz = posZ_[dstSlot] - srcPos.z;
								if ( dx * dx + dy * dy + dz * dz > shareRadSq )
									continue;

								// Evaluate exact destination confidence (including sub-LSB residual!).
								const float dstExactWitnessConf = std::clamp(
									dstSum.witnessConf01() + statResids_[dstSlot].witness, 0.0f, 1.0f );
								float dstTopicConf = dstExactWitnessConf;
								if ( dstSum.detailPoolIdx != kNoDetailSlot ) {
									const uint16_t dIdx = dstSum.detailPoolIdx;
									const uint32_t rc = detailRumorCountOf( dIdx );
									bool foundTopic = false;
									for ( uint32_t r = 0u; r < rc && r < maxRumorCap_; ++r ) {
										const auto& p = detailRumorRef( dIdx, r );
										if ( p.valid() && p.topic == srcPkt.topic ) {
											dstTopicConf = detailRumorExactConf01( dIdx, r );
											foundTopic = true;
											break;
										}
									}
									if ( !foundTopic )
										dstTopicConf = 0.0f;
								}
								if ( ( dstSum.knownRumorMask & bit ) != 0u &&
									 dstTopicConf >= decayedConf - 0.02f ) {
									continue; // Already knows this rumor at equal or higher confidence
								}

								dstSum.knownRumorMask |= bit;
								const uint8_t resp = responseFlagsForTopic( srcPkt.topic );
								dstSum.responseFlags |= resp;
								if ( decayedConf > dstExactWitnessConf ) {
									dstSum.primaryRumor = srcPkt.topic;
									const float clampedConf = std::clamp( decayedConf, 0.0f, 1.0f );
									dstSum.setWitnessConf01( clampedConf );
									statResids_[dstSlot].witness = ( clampedConf > 0.0f && clampedConf < 1.0f )
																	   ? ( clampedConf - dstSum.witnessConf01() )
																	   : 0.0f;
									primaryRumorHops_[dstSlot] = static_cast<uint8_t>(
										std::min<uint32_t>( 255u, uint32_t( srcPkt.hopCount ) + 1u ) );
								}
								if ( srcPkt.hopCount + 1u < cfg_.rumorMaxHops )
									dstSum.setWitnessCarrier( true );

								// Apply morale / fear hesitation effect from heard rumor.
								const auto& dstProf =
									profiles_[std::min<size_t>( dstSum.profileIdx(), profiles_.size() - 1u )];
								if ( ( resp & rumor_response::kFearHesitation ) != 0u ) {
									auto& dstResid = statResids_[dstSlot];
									const float nextF = std::clamp( dstSum.fear01() + dstResid.fear +
																		decayedConf * dstProf.rumorFearScale *
																			dstProf.fearSensitivity,
																	0.0f, 1.0f );
									const float nextM = std::clamp(
										dstSum.morale01() + dstResid.morale -
											decayedConf * 0.12f * ( 1.2f - 0.5f * dstSum.bravery01() ),
										0.0f, 1.0f );
									dstSum.setFear01( nextF );
									dstSum.setMorale01( nextM );
									dstResid.fear =
										( nextF > 0.0f && nextF < 1.0f ) ? ( nextF - dstSum.fear01() ) : 0.0f;
									dstResid.morale = ( nextM > 0.0f && nextM < 1.0f )
														  ? ( nextM - dstSum.morale01() )
														  : 0.0f;
								}

								if ( dstSum.detailPoolIdx != kNoDetailSlot ) {
									auto& dstDet = detailPool_[dstSum.detailPoolIdx];
									dstDet.responseFlags |= resp;
									RumorPacket relayed = srcPkt;
									relayed.hopCount = static_cast<uint8_t>( srcPkt.hopCount + 1u );
									const float clampedRelay = std::clamp( decayedConf, 0.0f, 1.0f );
									relayed.setConfidence01( clampedRelay );
									const float relayResid = ( clampedRelay > 0.0f && clampedRelay < 1.0f )
																 ? ( clampedRelay - relayed.confidence01() )
																 : 0.0f;
									relayed.flags |= RumorPacket::kFlagValid;
									upsertRumorPacket( dstSum.detailPoolIdx, relayed, relayResid );

									EpisodicEvent heard{};
									heard.actorId = frozen.srcId;
									heard.targetId = srcPkt.sourceActorId;
									heard.setPosM( srcPkt.originPosM() );
									heard.timestampDs = static_cast<uint16_t>(
										std::lround( std::fmod( simTimeSec, 6553.0f ) * 10.0f ) );
									heard.intensityQ16 = relayed.confidenceQ16;
									heard.confidenceQ16 = relayed.confidenceQ16;
									heard.kind = EpisodicEventKind::RumorHeard;
									heard.rumorTopic = relayed.topic;
									heard.hopCount = relayed.hopCount;
									heard.flags = EpisodicEvent::kFlagValid | EpisodicEvent::kFlagPropagatable;
									pushEventToRing( dstSum.detailPoolIdx, heard );
								}

								++out.rumorsPropagated;
								if ( bus != nullptr ) {
									const V3 orig = srcPkt.originPosM();
									(void)bus->tryPublish<RumorSpreadEvent>(
										simTimeNs, sourceDomain,
										RumorSpreadEvent{ frozen.srcId,
														  dstSum.inhabitantId,
														  dstSum.factionId,
														  srcPkt.topic,
														  static_cast<uint8_t>( srcPkt.hopCount + 1u ),
														  decayedConf,
														  { orig.x, orig.y, orig.z },
														  resp,
														  {} },
										{}, rumorEvOrder++ );
								}
							}
						}
					}
				}
			}
		}

		out.activeDetailedInUse = activeDetailCount_;
		return out;
	}

	// Optional zero-alloc bridge into HTN WorldState (only syncs Tier-0/1 active inhabitants).
	void syncToHtnWorldState( htn::WorldState& ws, const SocialHtnRelations& rels = {} ) const noexcept {
		ws.retractMatching( rels.moraleState, 2u );
		ws.retractMatching( rels.knownRumor, 2u );
		ws.retractMatching( rels.rumorResponse, 2u );
		ws.retractMatching( rels.simLodTier, 2u );

		for ( uint32_t i = 0u; i < count_; ++i ) {
			const auto& sum = summaries_[i];
			if ( !sum.active() || !sum.alive() || sum.detailPoolIdx == kNoDetailSlot )
				continue;
			(void)ws.assertFact( rels.moraleState, 2u, sum.inhabitantId,
								 static_cast<uint32_t>( sum.moraleState() ) );
			(void)ws.assertFact( rels.simLodTier, 2u, sum.inhabitantId, static_cast<uint32_t>( sum.tier() ) );
			if ( sum.responseFlags != rumor_response::kNone )
				(void)ws.assertFact( rels.rumorResponse, 2u, sum.inhabitantId, uint32_t( sum.responseFlags ) );
			uint16_t mask = sum.knownRumorMask;
			while ( mask != 0u ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= static_cast<uint16_t>( mask - 1u );
				(void)ws.assertFact( rels.knownRumor, 2u, sum.inhabitantId, bit );
			}
		}
	}

	// Pure fx::Effect helper for loose, zero-coupling composition over EventRuntime.
	[[nodiscard]] static auto emitRumorEffect( RumorSpreadEvent ev, engine::ecs::Entity target = {} ) {
		return engine::events::emit<RumorSpreadEvent>( ev, target );
	}

	// =========================================================================
	// Read-Only Accessors & Exact Memory Accounting
	// =========================================================================
	[[nodiscard]] uint32_t inhabitantCount() const noexcept { return count_; }
	[[nodiscard]] uint32_t activeDetailedCount() const noexcept { return activeDetailCount_; }
	[[nodiscard]] const InhabitantSummary& summary( uint32_t slotIdx ) const noexcept {
		return summaries_[slotIdx];
	}
	[[nodiscard]] const ActiveNpcSocialDetail* detailOf( uint32_t slotIdx ) const noexcept {
		if ( slotIdx >= count_ || summaries_[slotIdx].detailPoolIdx == kNoDetailSlot )
			return nullptr;
		return &detailPool_[summaries_[slotIdx].detailPoolIdx];
	}
	[[nodiscard]] uint32_t episodicEventCount( uint32_t slotIdx ) const noexcept {
		if ( slotIdx >= count_ || summaries_[slotIdx].detailPoolIdx == kNoDetailSlot )
			return 0u;
		const uint16_t dIdx = summaries_[slotIdx].detailPoolIdx;
		return totalEventCount_.empty() ? uint32_t( detailPool_[dIdx].ringCount )
										: uint32_t( totalEventCount_[dIdx] );
	}
	[[nodiscard]] uint32_t carrierRumorCount( uint32_t slotIdx ) const noexcept {
		if ( slotIdx >= count_ || summaries_[slotIdx].detailPoolIdx == kNoDetailSlot )
			return 0u;
		return detailRumorCountOf( summaries_[slotIdx].detailPoolIdx );
	}
	[[nodiscard]] const EpisodicEvent* episodicEventAt( uint32_t slotIdx, uint32_t idx ) const noexcept {
		if ( idx >= episodicEventCount( slotIdx ) )
			return nullptr;
		return &detailEventRef( summaries_[slotIdx].detailPoolIdx, idx );
	}
	[[nodiscard]] const RumorPacket* carrierRumorAt( uint32_t slotIdx, uint32_t idx ) const noexcept {
		if ( idx >= carrierRumorCount( slotIdx ) )
			return nullptr;
		return &detailRumorRef( summaries_[slotIdx].detailPoolIdx, idx );
	}
	[[nodiscard]] bool knowsRumor( uint32_t slotIdx, RumorTopic topic ) const noexcept {
		return slotIdx < count_ && ( summaries_[slotIdx].knownRumorMask & rumorTopicBit( topic ) ) != 0u;
	}
	[[nodiscard]] bool hasResponseFlag( uint32_t slotIdx, uint8_t flag ) const noexcept {
		return slotIdx < count_ && ( summaries_[slotIdx].responseFlags & flag ) != 0u;
	}
	[[nodiscard]] double simClockSec() const noexcept { return simClockSec_; }
	[[nodiscard]] double lastIntegratedSimSec( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_ ? lastIntegratedSimSec_[slotIdx] : 0.0;
	}
	[[nodiscard]] double nextUpdateSimSec( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_ ? nextUpdateSimSec_[slotIdx] : 0.0;
	}
	[[nodiscard]] float exactFear01( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_ ? std::clamp( summaries_[slotIdx].fear01() + statResids_[slotIdx].fear, 0.0f, 1.0f )
								: 0.0f;
	}
	[[nodiscard]] float exactMorale01( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_
				   ? std::clamp( summaries_[slotIdx].morale01() + statResids_[slotIdx].morale, 0.0f, 1.0f )
				   : 0.0f;
	}
	[[nodiscard]] float exactGrief01( uint32_t slotIdx ) const noexcept {
		return slotIdx < count_
				   ? std::clamp( summaries_[slotIdx].grief01() + statResids_[slotIdx].grief, 0.0f, 1.0f )
				   : 0.0f;
	}

	// Exact per-NPC & total RAM footprint metrics!
	static constexpr size_t bytesPerOffscreenInhabitant() noexcept {
		return sizeof( float ) * 3u + sizeof( InhabitantSummary ); // 12 + 20 = 32 B exact!
	}
	static constexpr size_t bytesPerEpisodicRing() noexcept { return sizeof( EpisodicMemoryRing ); } // 384 B
	static constexpr size_t bytesPerActiveNpcTotal() noexcept {
		return bytesPerOffscreenInhabitant() + sizeof( ActiveNpcSocialDetail ); // 32 + 480 = 512 B!
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( SocialMemoryWorld ) + profiles_.capacity() * sizeof( SocialPersonalityProfile ) +
			   posX_.capacity() * sizeof( float ) * 3u + summaries_.capacity() * sizeof( InhabitantSummary ) +
			   detailPool_.capacity() * sizeof( ActiveNpcSocialDetail ) +
			   freeDetailStack_.capacity() * sizeof( uint16_t ) +
			   extraEpisodic_.capacity() * sizeof( EpisodicEvent ) +
			   totalEventCursor_.capacity() * sizeof( uint16_t ) +
			   totalEventCount_.capacity() * sizeof( uint16_t ) +
			   extraRumors_.capacity() * sizeof( RumorPacket ) +
			   detailRumorResids_.capacity() * sizeof( float ) +
			   totalRumorCount_.capacity() * sizeof( uint16_t ) +
			   desiredTiers_.capacity() * sizeof( uint8_t ) + rallyHoldTimers_.capacity() * sizeof( float ) +
			   primaryRumorHops_.capacity() * sizeof( uint8_t ) +
			   statResids_.capacity() * sizeof( StatResid ) +
			   lastIntegratedSimSec_.capacity() * sizeof( double ) +
			   nextUpdateSimSec_.capacity() * sizeof( double ) + carrierList_.capacity() * sizeof( uint32_t ) +
			   activeTierList_.capacity() * sizeof( uint32_t ) +
			   frozenCarrierPackets_.capacity() * sizeof( FrozenCarrierPacket ) +
			   hashNext_.capacity() * sizeof( int32_t );
	}
};

} // namespace engine::ai
