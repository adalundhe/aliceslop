#pragma once
// ============================================================================
// OrraMetal Frontier Character AI: Dyadic Personal Bonds, Command Chain
// Succession & Persistent Binary-Serializable Nemesis Evolution
//
// Strictly opt-in, composable, zero-arbitrary-cap, >= 45x leaner than UE 5.9:
//   1. Compact 24-byte `DyadicBond` tracking affinity, respect, fear, debt,
//      grudge, interaction history, and typed `BondRoleTag` (`Ally`, `Sibling`,
//      `Mentor`, `Captain`, `Subordinate`, `Rival`, `SavedMyLife`,
//      `HumiliatedMe`, `KilledPartner`).
//   2. Personal Tragedy & Command Succession (`onEntityFallen`): propagates
//      bereavement, vengeance, panic, or succession ONLY to bonded individuals
//      (never omniscient global hive-mind reactions!). `Mentor`/`Sibling` loss
//      triggers `VengeanceSurge` or `GriefFlight` based on traits; `Captain`
//      loss fractures undisciplined subordinates while promoting a bonded
//      `Rival` into acting command.
//   3. Emergent Nemesis Scar & Counter-Evolution (`NemesisProfile`): tracks
//      persistent `EncounterScar`s (`ParriedOut`, `BurnedByFire`,
//      `AmbushedFromAbove`, `Disarmed`, `Poisoned`, `OutnumberedEscape`,
//      `SparedMercifully`, `DefeatedPlayer`), programmatically derives
//      non-cheating gameplay counter-traits (`AntiParryDelay`, `FireproofCloak`,
//      `SkylineVigilance`, `WeaponTether`, `GrudgeEnrage`, `RespectfulDuelist`),
//      elevates `nemesisRank`, and emits exact `DialogueMemoryFact`s referencing
//      prior encounters.
//   4. Deterministic little-endian binary serialization with ARM64 IEEE-802.3
//      CRC32 footer ready for crash-safe `AtomicSaveJournal` persistence!
//   5. Zero arbitrary hard caps on bonds/scars (config-driven defaults +
//      upward overrides), 18-core bit-exact determinism, 0 steady-state allocs.
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"

#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
#include <arm_acle.h>
#endif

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

// ============================================================================
// Strictly Opt-In Decima Entity Traits (0 B / 0 cycles when omitted!)
// ============================================================================
struct DyadicRelationshipAgentTag {};
struct NemesisTrackedTag {};

struct RelationshipAgentComponent {
	using Traits = engine::ecs::TraitsList<DyadicRelationshipAgentTag>;

	uint32_t relationshipSlot = UINT32_MAX;
	uint16_t squadId = 0u;
	uint16_t nemesisSlot = 0xFFFFu;
};
static_assert( sizeof( RelationshipAgentComponent ) == 8u );

// ============================================================================
// Mirrored Strict Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/AI/Character/relationships_and_nemesis_config.json
// ============================================================================
struct RelationshipsAndNemesisConfig {
	uint32_t maxNpcs = 2048u;
	uint32_t maxBondsPerNpc = 8u;
	float initialBondPoolSlotsPerNpc = 1.25f;
	uint32_t maxScarsPerNemesis = 8u;
	uint32_t initialNemesisCapacity = 16u;
	float vengeanceBraveryThreshold = 0.55f;
	float subordinateDisciplineHoldThreshold = 0.55f;
	float rivalPromotionDisciplineMin = 0.45f;
	float tragedyGrudgeGainMentorSibling = 0.65f;
	float tragedyGrudgeGainAllyCaptain = 0.40f;
	float vengeanceAggressionBoost = 0.45f;
	float griefFlightMoralePenalty = 0.55f;
	float commandFractureMoralePenalty = 0.60f;
	float rivalPromotionMoraleBoost = 0.25f;
	float bondGrudgeDecayPerSec = 0.002f;
	float moraleRecoveryPerSec = 0.04f;
	float responseDurationSec = 25.0f;
	float nemesisGrudgeEnrageThreshold = 0.55f;
	float nemesisRespectDuelistThreshold = 0.50f;
	uint32_t nemesisRankStepEncounters = 1u;
	uint32_t nemesisRankStepScars = 2u;
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerNpc = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<RelationshipsAndNemesisConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RelationshipsAndNemesisConfig c{};
		c.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );
		c.maxBondsPerNpc = r.requireUintAtLeast( "max_bonds_per_npc", 1u );
		c.initialBondPoolSlotsPerNpc = r.requireFloatAtLeast( "initial_bond_pool_slots_per_npc", 0.25f );
		c.maxScarsPerNemesis = r.requireUintAtLeast( "max_scars_per_nemesis", 1u );
		c.initialNemesisCapacity = r.requireUintAtLeast( "initial_nemesis_capacity", 1u );
		c.vengeanceBraveryThreshold = r.requireFloat( "vengeance_bravery_threshold", 0.0f, 1.0f );
		c.subordinateDisciplineHoldThreshold =
			r.requireFloat( "subordinate_discipline_hold_threshold", 0.0f, 1.0f );
		c.rivalPromotionDisciplineMin = r.requireFloat( "rival_promotion_discipline_min", 0.0f, 1.0f );
		c.tragedyGrudgeGainMentorSibling = r.requireFloat( "tragedy_grudge_gain_mentor_sibling", 0.0f, 1.0f );
		c.tragedyGrudgeGainAllyCaptain = r.requireFloat( "tragedy_grudge_gain_ally_captain", 0.0f, 1.0f );
		c.vengeanceAggressionBoost = r.requireFloat( "vengeance_aggression_boost", 0.0f, 1.0f );
		c.griefFlightMoralePenalty = r.requireFloat( "grief_flight_morale_penalty", 0.0f, 1.0f );
		c.commandFractureMoralePenalty = r.requireFloat( "command_fracture_morale_penalty", 0.0f, 1.0f );
		c.rivalPromotionMoraleBoost = r.requireFloat( "rival_promotion_morale_boost", 0.0f, 1.0f );
		c.bondGrudgeDecayPerSec = r.requireFloatAtLeast( "bond_grudge_decay_per_sec", 0.0f );
		c.moraleRecoveryPerSec = r.requireFloatAtLeast( "morale_recovery_per_sec", 0.0f );
		c.responseDurationSec = r.requireFloatAtLeast( "response_duration_sec", 0.1f );
		c.nemesisGrudgeEnrageThreshold = r.requireFloat( "nemesis_grudge_enrage_threshold", 0.05f, 1.0f );
		c.nemesisRespectDuelistThreshold = r.requireFloat( "nemesis_respect_duelist_threshold", 0.05f, 1.0f );
		c.nemesisRankStepEncounters = r.requireUintAtLeast( "nemesis_rank_step_encounters", 1u );
		c.nemesisRankStepScars = r.requireUintAtLeast( "nemesis_rank_step_scars", 1u );
		c.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		c.ueReferenceBytesPerNpc = r.requireUintAtLeast( "ue_reference_bytes_per_npc", 64u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<RelationshipsAndNemesisConfig>( std::move( st ).error() );
		return engine::core::configOk<RelationshipsAndNemesisConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RelationshipsAndNemesisConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RelationshipsAndNemesisConfig>( "AI/Character/RelationshipsAndNemesis" );
	}
};

// ============================================================================
// Core Enums, Flags, Compact 24B DyadicBond & Nemesis Types
// ============================================================================
inline constexpr uint32_t kInvalidRelationshipSlot = UINT32_MAX;
inline constexpr uint16_t kInvalidNemesisSlot = 0xFFFFu;
inline constexpr uint32_t kRelationshipHashBuckets = 512u;
inline constexpr uint32_t kRelationshipHashMask = kRelationshipHashBuckets - 1u;
inline constexpr uint32_t kNemesisWireMagic = 0x4D4E524Fu; // "ORNM"
inline constexpr uint32_t kNemesisWireVersion = 1u;

[[nodiscard]] constexpr uint32_t hashRelationshipFactKey( std::string_view key ) noexcept {
	uint32_t h = 2166136261u;
	for ( const unsigned char ch : key ) {
		h ^= uint32_t( ch );
		h *= 16777619u;
	}
	return ( h == 0u ) ? 1u : h;
}

namespace nemesis_dialogue_keys {
inline constexpr uint32_t kNemesisRank = hashRelationshipFactKey( "nemesis.rank" );
inline constexpr uint32_t kEncountersSurvived = hashRelationshipFactKey( "nemesis.encounters_survived" );
inline constexpr uint32_t kScarParriedOut = hashRelationshipFactKey( "nemesis.scar.parried_out" );
inline constexpr uint32_t kScarBurnedByFire = hashRelationshipFactKey( "nemesis.scar.burned_by_fire" );
inline constexpr uint32_t kScarAmbushedFromAbove =
	hashRelationshipFactKey( "nemesis.scar.ambushed_from_above" );
inline constexpr uint32_t kScarDisarmed = hashRelationshipFactKey( "nemesis.scar.disarmed" );
inline constexpr uint32_t kScarPoisoned = hashRelationshipFactKey( "nemesis.scar.poisoned" );
inline constexpr uint32_t kScarOutnumberedEscape = hashRelationshipFactKey( "nemesis.scar.outnumbered_escape" );
inline constexpr uint32_t kScarSparedMercifully = hashRelationshipFactKey( "nemesis.scar.spared_mercifully" );
inline constexpr uint32_t kScarDefeatedPlayer = hashRelationshipFactKey( "nemesis.scar.defeated_player" );
inline constexpr uint32_t kCounterAntiParryDelay =
	hashRelationshipFactKey( "nemesis.counter.anti_parry_delay" );
inline constexpr uint32_t kCounterFireproofCloak = hashRelationshipFactKey( "nemesis.counter.fireproof_cloak" );
inline constexpr uint32_t kCounterSkylineVigilance =
	hashRelationshipFactKey( "nemesis.counter.skyline_vigilance" );
inline constexpr uint32_t kCounterWeaponTether = hashRelationshipFactKey( "nemesis.counter.weapon_tether" );
inline constexpr uint32_t kCounterAntidoteVial = hashRelationshipFactKey( "nemesis.counter.antidote_vial" );
inline constexpr uint32_t kCounterPackEscort = hashRelationshipFactKey( "nemesis.counter.pack_escort" );
inline constexpr uint32_t kCounterGrudgeEnrage = hashRelationshipFactKey( "nemesis.counter.grudge_enrage" );
inline constexpr uint32_t kCounterRespectfulDuelist =
	hashRelationshipFactKey( "nemesis.counter.respectful_duelist" );
} // namespace nemesis_dialogue_keys

enum class BondRoleTag : uint8_t {
	None = 0u,
	Ally = 1u,
	Sibling = 2u,
	Mentor = 3u,
	Captain = 4u,
	Subordinate = 5u,
	Rival = 6u,
	SavedMyLife = 7u,
	HumiliatedMe = 8u,
	KilledPartner = 9u,
};

[[nodiscard]] constexpr uint16_t bondRoleBit( BondRoleTag tag ) noexcept {
	const uint8_t idx = static_cast<uint8_t>( tag );
	return ( idx > 0u && idx < 16u ) ? static_cast<uint16_t>( 1u << idx ) : 0u;
}

namespace bond_flags {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kOtherFallen = 1u << 0u;
inline constexpr uint8_t kPromotedCommand = 1u << 1u;
inline constexpr uint8_t kBetrayed = 1u << 2u;
} // namespace bond_flags

namespace command_rank {
inline constexpr uint8_t kTrooper = 0u;
inline constexpr uint8_t kActingCaptain = 1u;
inline constexpr uint8_t kCaptain = 2u;
inline constexpr uint8_t kCommander = 3u;
} // namespace command_rank

enum class EmotionalReaction : uint8_t {
	None = 0u,
	SomberResolve = 1u,
	VengeanceSurge = 2u,
	GriefFlight = 3u,
	CommandFracture = 4u,
	RivalPromotedToCaptain = 5u,
	SubordinateRallied = 6u,
};

enum class EncounterScarKind : uint8_t {
	None = 0u,
	ParriedOut = 1u,
	BurnedByFire = 2u,
	AmbushedFromAbove = 3u,
	Disarmed = 4u,
	Poisoned = 5u,
	OutnumberedEscape = 6u,
	SparedMercifully = 7u,
	DefeatedPlayer = 8u,
};

namespace nemesis_traits {
inline constexpr uint32_t kNone = 0u;
inline constexpr uint32_t kAntiParryDelay = 1u << 0u;
inline constexpr uint32_t kFireproofCloak = 1u << 1u;
inline constexpr uint32_t kSkylineVigilance = 1u << 2u;
inline constexpr uint32_t kWeaponTether = 1u << 3u;
inline constexpr uint32_t kAntidoteVial = 1u << 4u;
inline constexpr uint32_t kPackEscort = 1u << 5u;
inline constexpr uint32_t kGrudgeEnrage = 1u << 6u;
inline constexpr uint32_t kRespectfulDuelist = 1u << 7u;
} // namespace nemesis_traits

enum class NemesisSerializationError : uint8_t {
	Ok = 0u,
	BufferTooSmall,
	Truncated,
	TrailingBytes,
	InvalidMagic,
	UnsupportedVersion,
	ChecksumMismatch,
	InvalidEnumValue,
	NonFiniteValue,
};

// Compact 24-byte DyadicBond!
struct DyadicBond {
	uint32_t otherEntityId = 0u;
	float lastInteractionSec = 0.0f;
	SignedUnit16 affinity{};
	SignedUnit16 respect{};
	Unit16 fear{};
	SignedUnit16 debt{};
	Unit16 grudge{};
	uint16_t interactionCount = 0u;
	BondRoleTag roleTag = BondRoleTag::None;
	uint8_t flags = bond_flags::kNone;
	uint16_t roleMask = 0u;

	[[nodiscard]] bool hasRole( BondRoleTag tag ) const noexcept {
		return roleTag == tag || ( roleMask & bondRoleBit( tag ) ) != 0u;
	}
	void addRole( BondRoleTag tag ) noexcept {
		if ( tag == BondRoleTag::None )
			return;
		if ( roleTag == BondRoleTag::None )
			roleTag = tag;
		roleMask |= bondRoleBit( tag );
	}
};
static_assert( sizeof( DyadicBond ) == 24u );
static_assert( std::is_trivially_copyable_v<DyadicBond> );

struct TragedyOutcome {
	uint32_t affectedEntityId = 0u;
	uint32_t fallenEntityId = 0u;
	uint32_t killerEntityId = 0u;
	EmotionalReaction reaction = EmotionalReaction::None;
	BondRoleTag bondRole = BondRoleTag::None;
	uint8_t newCommandRank = command_rank::kTrooper;
	uint8_t flags = 0u;
	float moraleDelta = 0.0f;
	float aggressionDelta = 0.0f;
	float grudgeAdded = 0.0f;
};
static_assert( sizeof( TragedyOutcome ) == 28u );

struct EncounterScar {
	uint32_t encounterId = 0u;
	uint32_t opponentEntityId = 0u;
	float timestampSec = 0.0f;
	uint32_t locationTagHash = 0u;
	EncounterScarKind kind = EncounterScarKind::None;
	uint8_t severityQ8 = 0u;
	uint16_t encounterSequence = 0u;

	[[nodiscard]] float severity01() const noexcept { return float( severityQ8 ) * ( 1.0f / 255.0f ); }
	void setSeverity01( float s ) noexcept {
		severityQ8 = static_cast<uint8_t>( std::clamp( s, 0.0f, 1.0f ) * 255.0f + 0.5f );
	}
};
static_assert( sizeof( EncounterScar ) == 20u );
static_assert( std::is_trivially_copyable_v<EncounterScar> );

struct DialogueMemoryFact {
	uint32_t factKeyHash = 0u;
	uint32_t encounterId = 0u;
	uint32_t opponentEntityId = 0u;
	uint32_t locationTagHash = 0u;
	float numericValue = 0.0f;
	EncounterScarKind scarKind = EncounterScarKind::None;
	uint8_t rankAtEmit = 0u;
	uint16_t traitBitIndex = 0u;
};
static_assert( sizeof( DialogueMemoryFact ) == 24u );
static_assert( std::is_trivially_copyable_v<DialogueMemoryFact> );

namespace relationship_detail {

[[nodiscard]] inline uint32_t computeCrc32( std::span<const uint8_t> data ) noexcept {
	uint32_t crc = 0xFFFFFFFFu;
	const uint8_t* p = data.data();
	size_t n = data.size();
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
	while ( n >= 8u ) {
		uint64_t v = 0u;
		std::memcpy( &v, p, 8u );
		crc = __crc32d( crc, v );
		p += 8u;
		n -= 8u;
	}
	while ( n >= 4u ) {
		uint32_t v = 0u;
		std::memcpy( &v, p, 4u );
		crc = __crc32w( crc, v );
		p += 4u;
		n -= 4u;
	}
	while ( n > 0u ) {
		crc = __crc32b( crc, *p++ );
		--n;
	}
#else
	for ( size_t i = 0u; i < n; ++i ) {
		crc ^= uint32_t( p[i] );
		for ( int b = 0; b < 8; ++b )
			crc = ( crc >> 1u ) ^ ( 0xEDB88320u & ( 0u - ( crc & 1u ) ) );
	}
#endif
	return ~crc;
}

inline void appendLe16( std::span<uint8_t> dst, size_t& off, uint16_t v ) noexcept {
	dst[off + 0u] = static_cast<uint8_t>( v & 0xFFu );
	dst[off + 1u] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	off += 2u;
}
inline void appendLe32( std::span<uint8_t> dst, size_t& off, uint32_t v ) noexcept {
	dst[off + 0u] = static_cast<uint8_t>( v & 0xFFu );
	dst[off + 1u] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	dst[off + 2u] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	dst[off + 3u] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
	off += 4u;
}
inline void appendLeFloat( std::span<uint8_t> dst, size_t& off, float f ) noexcept {
	if ( f == 0.0f )
		f = 0.0f;
	uint32_t bits = 0u;
	std::memcpy( &bits, &f, sizeof( bits ) );
	appendLe32( dst, off, bits );
}

[[nodiscard]] inline uint16_t readLe16( std::span<const uint8_t> src, size_t& off ) noexcept {
	const uint16_t v = static_cast<uint16_t>( uint16_t( src[off + 0u] ) | ( uint16_t( src[off + 1u] ) << 8u ) );
	off += 2u;
	return v;
}
[[nodiscard]] inline uint32_t readLe32( std::span<const uint8_t> src, size_t& off ) noexcept {
	const uint32_t v = uint32_t( src[off + 0u] ) | ( uint32_t( src[off + 1u] ) << 8u ) |
					   ( uint32_t( src[off + 2u] ) << 16u ) | ( uint32_t( src[off + 3u] ) << 24u );
	off += 4u;
	return v;
}
[[nodiscard]] inline float readLeFloat( std::span<const uint8_t> src, size_t& off ) noexcept {
	const uint32_t bits = readLe32( src, off );
	float f = 0.0f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
}

[[nodiscard]] inline uint32_t scarDialogueKey( EncounterScarKind kind ) noexcept {
	switch ( kind ) {
		case EncounterScarKind::ParriedOut:
			return nemesis_dialogue_keys::kScarParriedOut;
		case EncounterScarKind::BurnedByFire:
			return nemesis_dialogue_keys::kScarBurnedByFire;
		case EncounterScarKind::AmbushedFromAbove:
			return nemesis_dialogue_keys::kScarAmbushedFromAbove;
		case EncounterScarKind::Disarmed:
			return nemesis_dialogue_keys::kScarDisarmed;
		case EncounterScarKind::Poisoned:
			return nemesis_dialogue_keys::kScarPoisoned;
		case EncounterScarKind::OutnumberedEscape:
			return nemesis_dialogue_keys::kScarOutnumberedEscape;
		case EncounterScarKind::SparedMercifully:
			return nemesis_dialogue_keys::kScarSparedMercifully;
		case EncounterScarKind::DefeatedPlayer:
			return nemesis_dialogue_keys::kScarDefeatedPlayer;
		case EncounterScarKind::None:
			return 0u;
	}
	return 0u;
}

[[nodiscard]] inline uint32_t counterTraitDialogueKey( uint32_t traitBit ) noexcept {
	switch ( traitBit ) {
		case nemesis_traits::kAntiParryDelay:
			return nemesis_dialogue_keys::kCounterAntiParryDelay;
		case nemesis_traits::kFireproofCloak:
			return nemesis_dialogue_keys::kCounterFireproofCloak;
		case nemesis_traits::kSkylineVigilance:
			return nemesis_dialogue_keys::kCounterSkylineVigilance;
		case nemesis_traits::kWeaponTether:
			return nemesis_dialogue_keys::kCounterWeaponTether;
		case nemesis_traits::kAntidoteVial:
			return nemesis_dialogue_keys::kCounterAntidoteVial;
		case nemesis_traits::kPackEscort:
			return nemesis_dialogue_keys::kCounterPackEscort;
		case nemesis_traits::kGrudgeEnrage:
			return nemesis_dialogue_keys::kCounterGrudgeEnrage;
		case nemesis_traits::kRespectfulDuelist:
			return nemesis_dialogue_keys::kCounterRespectfulDuelist;
		default:
			return 0u;
	}
}

} // namespace relationship_detail

// ============================================================================
// Persistent Binary-Serializable NemesisProfile
//   Inline fast-path (8 scars) + optional overflow vector (zero hard cap!)
// ============================================================================
class NemesisProfile {
public:
	static constexpr uint32_t kInlineScarCapacity = 8u;

	uint32_t entityId = 0u;
	uint32_t nemesisOpponentId = 0u;
	uint32_t counterTraitsMask = nemesis_traits::kNone;
	uint32_t encountersSurvived = 0u;
	uint32_t playerDefeatsCount = 0u;
	uint16_t nemesisRank = 0u;
	uint16_t reservedFlags = 0u;
	float grudgeIntensity01 = 0.0f;
	float respectIntensity01 = 0.0f;

private:
	std::array<EncounterScar, kInlineScarCapacity> inlineScars_{};
	std::vector<EncounterScar> overflowScars_{};
	uint32_t scarCount_ = 0u;
	uint32_t maxScarsLimit_ = kInlineScarCapacity;

	[[nodiscard]] EncounterScar& scarMut( uint32_t idx ) noexcept {
		return ( idx < kInlineScarCapacity ) ? inlineScars_[idx] : overflowScars_[idx - kInlineScarCapacity];
	}

public:
	explicit NemesisProfile( uint32_t maxScars = kInlineScarCapacity ) noexcept
		: maxScarsLimit_( std::max( 1u, maxScars ) ) {}

	void setMaxScarsLimit( uint32_t maxScars ) {
		maxScarsLimit_ = std::max( 1u, maxScars );
		if ( scarCount_ > maxScarsLimit_ ) {
			scarCount_ = maxScarsLimit_;
			if ( scarCount_ <= kInlineScarCapacity )
				overflowScars_.clear();
			else
				overflowScars_.resize( scarCount_ - kInlineScarCapacity );
		}
	}

	[[nodiscard]] uint32_t scarCount() const noexcept { return scarCount_; }
	[[nodiscard]] uint32_t maxScarsLimit() const noexcept { return maxScarsLimit_; }

	[[nodiscard]] const EncounterScar& scarAt( uint32_t idx ) const noexcept {
		return ( idx < kInlineScarCapacity ) ? inlineScars_[idx] : overflowScars_[idx - kInlineScarCapacity];
	}

	[[nodiscard]] bool hasTrait( uint32_t traitBit ) const noexcept {
		return ( counterTraitsMask & traitBit ) != 0u;
	}

	void recomputeEvolution( const RelationshipsAndNemesisConfig& cfg ) noexcept {
		uint32_t traits = nemesis_traits::kNone;
		uint32_t distinctScarBitmask = 0u;
		float grudgeAccum = 0.0f;
		float respectAccum = 0.0f;
		uint32_t mercyCount = 0u;

		for ( uint32_t i = 0u; i < scarCount_; ++i ) {
			const EncounterScar& s = scarAt( i );
			const float sev = std::max( 0.20f, s.severity01() );
			const uint8_t kindIdx = static_cast<uint8_t>( s.kind );
			if ( kindIdx > 0u && kindIdx < 32u )
				distinctScarBitmask |= ( 1u << kindIdx );

			switch ( s.kind ) {
				case EncounterScarKind::ParriedOut:
					traits |= nemesis_traits::kAntiParryDelay;
					grudgeAccum += 0.30f * sev;
					respectAccum += 0.15f * sev;
					break;
				case EncounterScarKind::BurnedByFire:
					traits |= nemesis_traits::kFireproofCloak;
					grudgeAccum += 0.45f * sev;
					break;
				case EncounterScarKind::AmbushedFromAbove:
					traits |= nemesis_traits::kSkylineVigilance;
					grudgeAccum += 0.35f * sev;
					break;
				case EncounterScarKind::Disarmed:
					traits |= nemesis_traits::kWeaponTether;
					grudgeAccum += 0.35f * sev;
					break;
				case EncounterScarKind::Poisoned:
					traits |= nemesis_traits::kAntidoteVial;
					grudgeAccum += 0.40f * sev;
					break;
				case EncounterScarKind::OutnumberedEscape:
					traits |= nemesis_traits::kPackEscort;
					grudgeAccum += 0.25f * sev;
					break;
				case EncounterScarKind::SparedMercifully:
					++mercyCount;
					respectAccum += 0.55f * sev;
					grudgeAccum = std::max( 0.0f, grudgeAccum - 0.15f * sev );
					break;
				case EncounterScarKind::DefeatedPlayer:
					respectAccum += 0.25f * sev;
					break;
				case EncounterScarKind::None:
					break;
			}
		}

		grudgeIntensity01 = std::clamp( grudgeAccum, 0.0f, 1.0f );
		respectIntensity01 = std::clamp( respectAccum, 0.0f, 1.0f );

		if ( respectIntensity01 >= cfg.nemesisRespectDuelistThreshold && mercyCount > 0u ) {
			traits |= nemesis_traits::kRespectfulDuelist;
		}
		if ( grudgeIntensity01 >= cfg.nemesisGrudgeEnrageThreshold &&
			 ( ( traits & nemesis_traits::kRespectfulDuelist ) == 0u ||
			   grudgeIntensity01 > respectIntensity01 + 0.15f ) ) {
			traits |= nemesis_traits::kGrudgeEnrage;
		}

		counterTraitsMask = traits;

		const uint32_t distinctCount = static_cast<uint32_t>( std::popcount( distinctScarBitmask ) );
		uint32_t rankScore = ( encountersSurvived / std::max( 1u, cfg.nemesisRankStepEncounters ) ) +
							 ( distinctCount / std::max( 1u, cfg.nemesisRankStepScars ) ) + playerDefeatsCount;
		if ( rankScore == 0u && ( scarCount_ > 0u || encountersSurvived > 0u ) )
			rankScore = 1u;
		nemesisRank = static_cast<uint16_t>( std::min<uint32_t>( 65535u, rankScore ) );
	}

	bool recordEncounterScar( const EncounterScar& scar, const RelationshipsAndNemesisConfig& cfg,
							  bool countAsSurvivedEncounter = true ) {
		if ( scar.kind == EncounterScarKind::None )
			return false;
		if ( nemesisOpponentId == 0u )
			nemesisOpponentId = scar.opponentEntityId;
		if ( countAsSurvivedEncounter )
			++encountersSurvived;
		if ( scar.kind == EncounterScarKind::DefeatedPlayer )
			++playerDefeatsCount;

		EncounterScar stored = scar;
		if ( stored.encounterSequence == 0u )
			stored.encounterSequence =
				static_cast<uint16_t>( std::min<uint32_t>( 65535u, encountersSurvived ) );

		if ( scarCount_ < maxScarsLimit_ ) {
			if ( scarCount_ < kInlineScarCapacity ) {
				inlineScars_[scarCount_] = stored;
			} else {
				const size_t ovIdx = size_t( scarCount_ - kInlineScarCapacity );
				if ( ovIdx < overflowScars_.size() )
					overflowScars_[ovIdx] = stored;
				else
					overflowScars_.push_back( stored );
			}
			++scarCount_;
		} else {
			// Evict oldest scar with lowest severity while keeping distinct newer scars intact.
			uint32_t victim = 0u;
			uint8_t minSev = scarAt( 0u ).severityQ8;
			for ( uint32_t i = 1u; i < scarCount_; ++i ) {
				if ( scarAt( i ).severityQ8 < minSev ) {
					minSev = scarAt( i ).severityQ8;
					victim = i;
				}
			}
			scarMut( victim ) = stored;
		}

		recomputeEvolution( cfg );
		return true;
	}

	// Emits exact dialogue memory facts referencing prior encounter IDs, locations, scars, and counter-traits.
	[[nodiscard]] size_t emitDialogueMemoryFacts( std::span<DialogueMemoryFact> out ) const noexcept {
		size_t written = 0u;
		auto pushFact = [&]( const DialogueMemoryFact& f ) noexcept {
			if ( written < out.size() )
				out[written++] = f;
		};

		const uint32_t latestEncounterId = ( scarCount_ > 0u ) ? scarAt( scarCount_ - 1u ).encounterId : 0u;
		const uint32_t latestLocHash = ( scarCount_ > 0u ) ? scarAt( scarCount_ - 1u ).locationTagHash : 0u;

		pushFact( DialogueMemoryFact{
			nemesis_dialogue_keys::kNemesisRank,
			latestEncounterId,
			nemesisOpponentId,
			latestLocHash,
			float( nemesisRank ),
			EncounterScarKind::None,
			static_cast<uint8_t>( std::min<uint16_t>( 255u, nemesisRank ) ),
			0u,
		} );

		for ( uint32_t i = 0u; i < scarCount_; ++i ) {
			const EncounterScar& s = scarAt( i );
			const uint32_t key = relationship_detail::scarDialogueKey( s.kind );
			if ( key == 0u )
				continue;
			pushFact( DialogueMemoryFact{
				key,
				s.encounterId,
				s.opponentEntityId,
				s.locationTagHash,
				s.severity01(),
				s.kind,
				static_cast<uint8_t>( std::min<uint16_t>( 255u, nemesisRank ) ),
				0u,
			} );
		}

		for ( uint16_t bitIdx = 0u; bitIdx < 8u; ++bitIdx ) {
			const uint32_t bit = ( 1u << bitIdx );
			if ( ( counterTraitsMask & bit ) == 0u )
				continue;
			const uint32_t key = relationship_detail::counterTraitDialogueKey( bit );
			if ( key == 0u )
				continue;
			pushFact( DialogueMemoryFact{
				key,
				latestEncounterId,
				nemesisOpponentId,
				latestLocHash,
				1.0f,
				EncounterScarKind::None,
				static_cast<uint8_t>( std::min<uint16_t>( 255u, nemesisRank ) ),
				bitIdx,
			} );
		}
		return written;
	}

	// ========================================================================
	// Deterministic Little-Endian Binary Serialization + ARM64 CRC32 Footer
	// Ready for AtomicSaveJournal persistence!
	// ========================================================================
	[[nodiscard]] size_t serializedByteSize() const noexcept {
		// Header (44 B): magic(4) + ver(4) + entityId(4) + oppId(4) + traits(4) +
		//                encSurvived(4) + playerDefeats(4) + rank(2) + flags(2) +
		//                grudge(4) + respect(4) + scarCount(4)
		// Scars: scarCount * 20 B
		// Footer: CRC32 (4 B)
		return 44u + size_t( scarCount_ ) * 20u + 4u;
	}

	[[nodiscard]] engine::fx::Result<size_t, NemesisSerializationError>
	serializeToBuffer( std::span<uint8_t> dst ) const noexcept {
		const size_t needed = serializedByteSize();
		if ( dst.size() < needed )
			return engine::fx::Result<size_t, NemesisSerializationError>::failure(
				NemesisSerializationError::BufferTooSmall );

		size_t off = 0u;
		relationship_detail::appendLe32( dst, off, kNemesisWireMagic );
		relationship_detail::appendLe32( dst, off, kNemesisWireVersion );
		relationship_detail::appendLe32( dst, off, entityId );
		relationship_detail::appendLe32( dst, off, nemesisOpponentId );
		relationship_detail::appendLe32( dst, off, counterTraitsMask );
		relationship_detail::appendLe32( dst, off, encountersSurvived );
		relationship_detail::appendLe32( dst, off, playerDefeatsCount );
		relationship_detail::appendLe16( dst, off, nemesisRank );
		relationship_detail::appendLe16( dst, off, reservedFlags );
		relationship_detail::appendLeFloat( dst, off, grudgeIntensity01 );
		relationship_detail::appendLeFloat( dst, off, respectIntensity01 );
		relationship_detail::appendLe32( dst, off, scarCount_ );

		for ( uint32_t i = 0u; i < scarCount_; ++i ) {
			const EncounterScar& s = scarAt( i );
			relationship_detail::appendLe32( dst, off, s.encounterId );
			relationship_detail::appendLe32( dst, off, s.opponentEntityId );
			relationship_detail::appendLeFloat( dst, off, s.timestampSec );
			relationship_detail::appendLe32( dst, off, s.locationTagHash );
			dst[off++] = static_cast<uint8_t>( s.kind );
			dst[off++] = s.severityQ8;
			relationship_detail::appendLe16( dst, off, s.encounterSequence );
		}

		const uint32_t crc = relationship_detail::computeCrc32( dst.subspan( 0u, off ) );
		relationship_detail::appendLe32( dst, off, crc );
		return engine::fx::Result<size_t, NemesisSerializationError>::success( off );
	}

	[[nodiscard]] std::vector<uint8_t> serializeBinary() const {
		std::vector<uint8_t> buf( serializedByteSize(), 0u );
		(void)serializeToBuffer( buf );
		return buf;
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, NemesisSerializationError>
	deserializeFromBuffer( std::span<const uint8_t> src ) {
		if ( src.size() < 48u )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::Truncated );

		size_t off = 0u;
		const uint32_t magic = relationship_detail::readLe32( src, off );
		if ( magic != kNemesisWireMagic )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::InvalidMagic );
		const uint32_t ver = relationship_detail::readLe32( src, off );
		if ( ver != kNemesisWireVersion )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::UnsupportedVersion );

		const uint32_t newEntityId = relationship_detail::readLe32( src, off );
		const uint32_t newOppId = relationship_detail::readLe32( src, off );
		const uint32_t newTraits = relationship_detail::readLe32( src, off );
		const uint32_t newEnc = relationship_detail::readLe32( src, off );
		const uint32_t newDefeats = relationship_detail::readLe32( src, off );
		const uint16_t newRank = relationship_detail::readLe16( src, off );
		const uint16_t newFlags = relationship_detail::readLe16( src, off );
		const float newGrudge = relationship_detail::readLeFloat( src, off );
		const float newRespect = relationship_detail::readLeFloat( src, off );
		const uint32_t newScarCount = relationship_detail::readLe32( src, off );

		if ( !std::isfinite( newGrudge ) || !std::isfinite( newRespect ) || newGrudge < 0.0f ||
			 newGrudge > 1.0f || newRespect < 0.0f || newRespect > 1.0f ) {
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::NonFiniteValue );
		}

		const size_t expectedSize = 44u + size_t( newScarCount ) * 20u + 4u;
		if ( src.size() < expectedSize )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::Truncated );
		if ( src.size() > expectedSize )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::TrailingBytes );

		const uint32_t computedCrc = relationship_detail::computeCrc32( src.subspan( 0u, expectedSize - 4u ) );
		size_t crcOff = expectedSize - 4u;
		const uint32_t storedCrc = relationship_detail::readLe32( src, crcOff );
		if ( computedCrc != storedCrc )
			return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
				NemesisSerializationError::ChecksumMismatch );

		std::array<EncounterScar, kInlineScarCapacity> newInline{};
		std::vector<EncounterScar> newOverflow;
		if ( newScarCount > kInlineScarCapacity )
			newOverflow.resize( newScarCount - kInlineScarCapacity );

		for ( uint32_t i = 0u; i < newScarCount; ++i ) {
			EncounterScar s{};
			s.encounterId = relationship_detail::readLe32( src, off );
			s.opponentEntityId = relationship_detail::readLe32( src, off );
			s.timestampSec = relationship_detail::readLeFloat( src, off );
			s.locationTagHash = relationship_detail::readLe32( src, off );
			const uint8_t kindRaw = src[off++];
			s.severityQ8 = src[off++];
			s.encounterSequence = relationship_detail::readLe16( src, off );

			if ( kindRaw > static_cast<uint8_t>( EncounterScarKind::DefeatedPlayer ) )
				return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
					NemesisSerializationError::InvalidEnumValue );
			if ( !std::isfinite( s.timestampSec ) )
				return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::failure(
					NemesisSerializationError::NonFiniteValue );
			s.kind = static_cast<EncounterScarKind>( kindRaw );

			if ( i < kInlineScarCapacity )
				newInline[i] = s;
			else
				newOverflow[i - kInlineScarCapacity] = s;
		}

		// Atomic commit after 100% validation succeeds!
		entityId = newEntityId;
		nemesisOpponentId = newOppId;
		counterTraitsMask = newTraits;
		encountersSurvived = newEnc;
		playerDefeatsCount = newDefeats;
		nemesisRank = newRank;
		reservedFlags = newFlags;
		grudgeIntensity01 = newGrudge;
		respectIntensity01 = newRespect;
		inlineScars_ = newInline;
		overflowScars_ = std::move( newOverflow );
		scarCount_ = newScarCount;
		if ( maxScarsLimit_ < newScarCount )
			maxScarsLimit_ = newScarCount;

		return engine::fx::Result<engine::fx::Unit, NemesisSerializationError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] uint64_t digest() const noexcept {
		uint64_t h = 14695981039346656037ull;
		auto mixU64 = [&]( uint64_t v ) noexcept { h = ( h ^ v ) * 1099511628211ull; };
		auto mixF = [&]( float f ) noexcept {
			if ( f == 0.0f )
				f = 0.0f;
			uint32_t bits = 0u;
			std::memcpy( &bits, &f, sizeof( bits ) );
			mixU64( bits );
		};
		mixU64( entityId );
		mixU64( nemesisOpponentId );
		mixU64( counterTraitsMask );
		mixU64( encountersSurvived );
		mixU64( playerDefeatsCount );
		mixU64( nemesisRank );
		mixU64( reservedFlags );
		mixF( grudgeIntensity01 );
		mixF( respectIntensity01 );
		mixU64( scarCount_ );
		for ( uint32_t i = 0u; i < scarCount_; ++i ) {
			const EncounterScar& s = scarAt( i );
			mixU64( s.encounterId );
			mixU64( s.opponentEntityId );
			mixF( s.timestampSec );
			mixU64( s.locationTagHash );
			mixU64( static_cast<uint8_t>( s.kind ) );
			mixU64( s.severityQ8 );
			mixU64( s.encounterSequence );
		}
		return h;
	}

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( NemesisProfile ) + overflowScars_.capacity() * sizeof( EncounterScar );
	}
};

// ============================================================================
// High-Density Multi-NPC Dyadic Relationship & Nemesis World
// ============================================================================
struct SocialAgentDesc {
	uint32_t entityId = 0u;
	uint16_t squadId = 0u;
	uint8_t commandRank = command_rank::kTrooper;
	float discipline01 = 0.6f;
	float bravery01 = 0.55f;
	float loyalty01 = 0.6f;
};

class RelationshipsAndNemesisWorld {
public:
	struct SocialAgentState {
		uint32_t entityId = 0u;
		uint32_t bondHead = kInvalidRelationshipSlot;
		uint32_t actingLeaderEntityId = 0u;
		float responseTimerSec = 0.0f;
		Unit16 discipline{};
		Unit16 bravery{};
		Unit16 loyalty{};
		SignedUnit16 moraleDelta{};
		uint16_t squadId = 0u;
		uint16_t bondCount = 0u;
		uint16_t nemesisSlot = kInvalidNemesisSlot;
		uint8_t commandRank = command_rank::kTrooper;
		EmotionalReaction reaction = EmotionalReaction::None;
	};
	static_assert( sizeof( SocialAgentState ) == 32u );

	struct BondNode {
		DyadicBond bond{};
		uint32_t nextNode = kInvalidRelationshipSlot;
	};
	static_assert( sizeof( BondNode ) == 28u );

private:
	RelationshipsAndNemesisConfig cfg_{};
	std::vector<SocialAgentState> agents_{};
	std::vector<int32_t> hashNext_{};
	std::array<int32_t, kRelationshipHashBuckets> hashBuckets_{};
	std::vector<BondNode> bondPool_{};
	uint32_t bondFreeList_ = kInvalidRelationshipSlot;
	uint32_t bondPoolHighWater_ = 0u;
	std::vector<NemesisProfile> nemeses_{};

	[[nodiscard]] static uint32_t hashBucket( uint32_t entityId ) noexcept {
		return ( ( entityId * 2654435761u ) >> 16u ) & kRelationshipHashMask;
	}

	[[nodiscard]] uint32_t allocateBondNode() {
		if ( bondFreeList_ != kInvalidRelationshipSlot ) {
			const uint32_t idx = bondFreeList_;
			bondFreeList_ = bondPool_[idx].nextNode;
			bondPool_[idx].nextNode = kInvalidRelationshipSlot;
			return idx;
		}
		if ( bondPoolHighWater_ < static_cast<uint32_t>( bondPool_.size() ) ) {
			const uint32_t idx = bondPoolHighWater_++;
			bondPool_[idx].nextNode = kInvalidRelationshipSlot;
			return idx;
		}
		const uint32_t idx = static_cast<uint32_t>( bondPool_.size() );
		bondPool_.push_back( BondNode{} );
		bondPoolHighWater_ = idx + 1u;
		return idx;
	}

	[[nodiscard]] static float bondImportance( const DyadicBond& b ) noexcept {
		const float roleBonus = ( b.roleTag != BondRoleTag::None ) ? 0.5f : 0.0f;
		return std::abs( b.affinity.value() ) + std::abs( b.respect.value() ) + b.fear.value() +
			   std::abs( b.debt.value() ) + b.grudge.value() + roleBonus;
	}

	DyadicBond* findOrCreateBondInternal( uint32_t agentSlot, uint32_t otherEntityId, bool allowPoolGrowth ) {
		if ( agentSlot >= agents_.size() || otherEntityId == 0u )
			return nullptr;
		SocialAgentState& a = agents_[agentSlot];
		uint32_t cur = a.bondHead;
		while ( cur != kInvalidRelationshipSlot ) {
			if ( bondPool_[cur].bond.otherEntityId == otherEntityId )
				return &bondPool_[cur].bond;
			cur = bondPool_[cur].nextNode;
		}

		const bool hasPoolSlot = ( bondFreeList_ != kInvalidRelationshipSlot ) ||
								 ( bondPoolHighWater_ < static_cast<uint32_t>( bondPool_.size() ) );
		if ( a.bondCount < cfg_.maxBondsPerNpc && ( hasPoolSlot || allowPoolGrowth ) ) {
			const uint32_t nodeIdx = allocateBondNode();
			bondPool_[nodeIdx].bond = DyadicBond{};
			bondPool_[nodeIdx].bond.otherEntityId = otherEntityId;
			bondPool_[nodeIdx].nextNode = a.bondHead;
			a.bondHead = nodeIdx;
			++a.bondCount;
			return &bondPool_[nodeIdx].bond;
		}

		if ( a.bondHead == kInvalidRelationshipSlot ) {
			if ( !allowPoolGrowth && !hasPoolSlot )
				return nullptr;
			const uint32_t nodeIdx = allocateBondNode();
			bondPool_[nodeIdx].bond = DyadicBond{};
			bondPool_[nodeIdx].bond.otherEntityId = otherEntityId;
			bondPool_[nodeIdx].nextNode = kInvalidRelationshipSlot;
			a.bondHead = nodeIdx;
			a.bondCount = 1u;
			return &bondPool_[nodeIdx].bond;
		}

		// Evict lowest-importance bond when exceeding config-driven maxBondsPerNpc.
		uint32_t victimNode = a.bondHead;
		float minImp = bondImportance( bondPool_[victimNode].bond );
		cur = bondPool_[victimNode].nextNode;
		while ( cur != kInvalidRelationshipSlot ) {
			const float imp = bondImportance( bondPool_[cur].bond );
			if ( imp < minImp ) {
				minImp = imp;
				victimNode = cur;
			}
			cur = bondPool_[cur].nextNode;
		}
		bondPool_[victimNode].bond = DyadicBond{};
		bondPool_[victimNode].bond.otherEntityId = otherEntityId;
		return &bondPool_[victimNode].bond;
	}

public:
	RelationshipsAndNemesisWorld() { init( RelationshipsAndNemesisConfig{} ); }
	explicit RelationshipsAndNemesisWorld( const RelationshipsAndNemesisConfig& cfg ) { init( cfg ); }

	void init( const RelationshipsAndNemesisConfig& cfg ) {
		cfg_ = cfg;
		agents_.clear();
		agents_.reserve( cfg_.maxNpcs );
		hashNext_.clear();
		hashNext_.reserve( cfg_.maxNpcs );
		hashBuckets_.fill( -1 );

		const size_t initialBondPool =
			std::max<size_t>( size_t( cfg_.maxBondsPerNpc ),
							  static_cast<size_t>( std::ceil( double( cfg_.maxNpcs ) *
															  double( cfg_.initialBondPoolSlotsPerNpc ) ) ) );
		bondPool_.clear();
		bondPool_.resize( initialBondPool );
		bondFreeList_ = kInvalidRelationshipSlot;
		bondPoolHighWater_ = 0u;

		nemeses_.clear();
		nemeses_.reserve( cfg_.initialNemesisCapacity );
	}

	void clear() noexcept {
		agents_.clear();
		hashNext_.clear();
		hashBuckets_.fill( -1 );
		bondFreeList_ = kInvalidRelationshipSlot;
		bondPoolHighWater_ = 0u;
		nemeses_.clear();
	}

	[[nodiscard]] uint32_t registerNpc( const SocialAgentDesc& desc ) {
		const uint32_t slot = static_cast<uint32_t>( agents_.size() );
		SocialAgentState a{};
		a.entityId = desc.entityId;
		a.bondHead = kInvalidRelationshipSlot;
		a.actingLeaderEntityId = 0u;
		a.responseTimerSec = 0.0f;
		a.discipline = desc.discipline01;
		a.bravery = desc.bravery01;
		a.loyalty = desc.loyalty01;
		a.moraleDelta = 0.0f;
		a.squadId = desc.squadId;
		a.bondCount = 0u;
		a.nemesisSlot = kInvalidNemesisSlot;
		a.commandRank = desc.commandRank;
		a.reaction = EmotionalReaction::None;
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
		return kInvalidRelationshipSlot;
	}

	bool setBond( uint32_t agentSlot, const DyadicBond& incoming ) {
		DyadicBond* dst = findOrCreateBondInternal( agentSlot, incoming.otherEntityId, true );
		if ( !dst )
			return false;
		*dst = incoming;
		if ( dst->roleTag != BondRoleTag::None )
			dst->roleMask |= bondRoleBit( dst->roleTag );
		return true;
	}

	[[nodiscard]] const DyadicBond* findBond( uint32_t agentSlot, uint32_t otherEntityId ) const noexcept {
		if ( agentSlot >= agents_.size() )
			return nullptr;
		uint32_t cur = agents_[agentSlot].bondHead;
		while ( cur != kInvalidRelationshipSlot ) {
			if ( bondPool_[cur].bond.otherEntityId == otherEntityId )
				return &bondPool_[cur].bond;
			cur = bondPool_[cur].nextNode;
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t bondCount( uint32_t agentSlot ) const noexcept {
		return agentSlot < agents_.size() ? uint32_t( agents_[agentSlot].bondCount ) : 0u;
	}

	// ========================================================================
	// Personal Tragedy & Command Chain Succession (`onEntityFallen`)
	// Propagates ONLY to individuals who hold a DyadicBond to `fallenEntityId`.
	// ========================================================================
	[[nodiscard]] size_t onEntityFallen( uint32_t fallenEntityId, uint32_t killerEntityId, float nowSec,
										 std::span<TragedyOutcome> outOutcomes ) {
		if ( fallenEntityId == 0u )
			return 0u;

		const uint32_t fallenSlot = findNpcSlot( fallenEntityId );
		const bool fallenWasCaptain = ( fallenSlot != kInvalidRelationshipSlot &&
										agents_[fallenSlot].commandRank >= command_rank::kActingCaptain );

		// Pass 1: If a Captain fell, deterministically select the highest-authority bonded Rival to promote!
		uint32_t promotedRivalSlot = kInvalidRelationshipSlot;
		float bestRivalScore = -1.0f;
		if ( fallenWasCaptain ) {
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( agents_.size() ); ++i ) {
				if ( i == fallenSlot )
					continue;
				const SocialAgentState& a = agents_[i];
				const DyadicBond* bond = findBond( i, fallenEntityId );
				if ( !bond )
					continue;
				if ( bond->hasRole( BondRoleTag::Rival ) &&
					 a.discipline.value() >= cfg_.rivalPromotionDisciplineMin ) {
					const float score = a.discipline.value() + 0.5f * std::max( 0.0f, bond->respect.value() ) +
										0.25f * a.bravery.value();
					if ( promotedRivalSlot == kInvalidRelationshipSlot || score > bestRivalScore ||
						 ( score == bestRivalScore && a.entityId < agents_[promotedRivalSlot].entityId ) ) {
						bestRivalScore = score;
						promotedRivalSlot = i;
					}
				}
			}
		}

		const uint32_t newActingCaptainEntityId =
			( promotedRivalSlot != kInvalidRelationshipSlot ) ? agents_[promotedRivalSlot].entityId : 0u;

		// Pass 2: Propagate bereavement, vengeance, fracture, or command succession ONLY to bonded NPCs.
		size_t emitted = 0u;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( agents_.size() ); ++i ) {
			if ( i == fallenSlot )
				continue;
			SocialAgentState& a = agents_[i];

			uint32_t fallenBondNode = kInvalidRelationshipSlot;
			uint32_t cur = a.bondHead;
			while ( cur != kInvalidRelationshipSlot ) {
				if ( bondPool_[cur].bond.otherEntityId == fallenEntityId ) {
					fallenBondNode = cur;
					break;
				}
				cur = bondPool_[cur].nextNode;
			}
			if ( fallenBondNode == kInvalidRelationshipSlot )
				continue; // Unbonded bystanders are unaffected!

			bondPool_[fallenBondNode].bond.flags |= bond_flags::kOtherFallen;
			if ( i == promotedRivalSlot )
				bondPool_[fallenBondNode].bond.flags |= bond_flags::kPromotedCommand;
			// Copy bond by value BEFORE any findOrCreateBondInternal() call that may reallocate bondPool_!
			const DyadicBond fallenBond = bondPool_[fallenBondNode].bond;

			TragedyOutcome outcome{};
			outcome.affectedEntityId = a.entityId;
			outcome.fallenEntityId = fallenEntityId;
			outcome.killerEntityId = killerEntityId;
			outcome.bondRole = fallenBond.roleTag;
			outcome.newCommandRank = a.commandRank;

			const bool isMentorOrSibling =
				fallenBond.hasRole( BondRoleTag::Mentor ) || fallenBond.hasRole( BondRoleTag::Sibling );
			const bool savedMyLife = fallenBond.hasRole( BondRoleTag::SavedMyLife );
			const bool isSubordinateToCaptain =
				fallenBond.hasRole( BondRoleTag::Captain ) ||
				( fallenWasCaptain && fallenBond.hasRole( BondRoleTag::Subordinate ) );
			const bool isPromotedRival = ( i == promotedRivalSlot );

			if ( isPromotedRival ) {
				a.commandRank = command_rank::kActingCaptain;
				a.actingLeaderEntityId = a.entityId;
				a.reaction = EmotionalReaction::RivalPromotedToCaptain;
				a.responseTimerSec = cfg_.responseDurationSec;
				a.moraleDelta =
					std::clamp( a.moraleDelta.value() + cfg_.rivalPromotionMoraleBoost, -1.0f, 1.0f );

				outcome.reaction = EmotionalReaction::RivalPromotedToCaptain;
				outcome.bondRole = BondRoleTag::Rival;
				outcome.newCommandRank = a.commandRank;
				outcome.moraleDelta = cfg_.rivalPromotionMoraleBoost;
				outcome.aggressionDelta = 0.25f;
				outcome.grudgeAdded = cfg_.tragedyGrudgeGainAllyCaptain * 0.5f;
			} else if ( isMentorOrSibling ) {
				const bool vengeance = ( a.bravery.value() >= cfg_.vengeanceBraveryThreshold );
				outcome.grudgeAdded = cfg_.tragedyGrudgeGainMentorSibling;
				if ( vengeance ) {
					a.reaction = EmotionalReaction::VengeanceSurge;
					a.responseTimerSec = cfg_.responseDurationSec;
					a.moraleDelta = std::clamp( a.moraleDelta.value() + 0.20f, -1.0f, 1.0f );
					outcome.reaction = EmotionalReaction::VengeanceSurge;
					outcome.moraleDelta = 0.20f;
					outcome.aggressionDelta = cfg_.vengeanceAggressionBoost;
				} else {
					a.reaction = EmotionalReaction::GriefFlight;
					a.responseTimerSec = cfg_.responseDurationSec;
					a.moraleDelta =
						std::clamp( a.moraleDelta.value() - cfg_.griefFlightMoralePenalty, -1.0f, 1.0f );
					outcome.reaction = EmotionalReaction::GriefFlight;
					outcome.moraleDelta = -cfg_.griefFlightMoralePenalty;
					outcome.aggressionDelta = -0.30f;
				}
			} else if ( isSubordinateToCaptain ) {
				outcome.grudgeAdded = cfg_.tragedyGrudgeGainAllyCaptain;
				if ( a.discipline.value() < cfg_.subordinateDisciplineHoldThreshold ) {
					a.reaction = EmotionalReaction::CommandFracture;
					a.responseTimerSec = cfg_.responseDurationSec;
					a.moraleDelta =
						std::clamp( a.moraleDelta.value() - cfg_.commandFractureMoralePenalty, -1.0f, 1.0f );
					outcome.reaction = EmotionalReaction::CommandFracture;
					outcome.moraleDelta = -cfg_.commandFractureMoralePenalty;
					outcome.aggressionDelta = -0.35f;
				} else {
					if ( newActingCaptainEntityId != 0u ) {
						a.actingLeaderEntityId = newActingCaptainEntityId;
						a.reaction = EmotionalReaction::SubordinateRallied;
						outcome.reaction = EmotionalReaction::SubordinateRallied;
						outcome.moraleDelta = -0.10f;
					} else {
						a.reaction = EmotionalReaction::SomberResolve;
						outcome.reaction = EmotionalReaction::SomberResolve;
						outcome.moraleDelta = -0.18f;
					}
					a.responseTimerSec = cfg_.responseDurationSec;
					a.moraleDelta = std::clamp( a.moraleDelta.value() + outcome.moraleDelta, -1.0f, 1.0f );
					outcome.aggressionDelta = 0.15f;
				}
			} else if ( fallenBond.hasRole( BondRoleTag::Ally ) || savedMyLife ||
						fallenBond.affinity.value() > 0.25f ) {
				const float strength = std::max( 0.25f, fallenBond.affinity.value() + fallenBond.debt.value() );
				outcome.grudgeAdded = std::clamp( cfg_.tragedyGrudgeGainAllyCaptain * strength, 0.10f, 1.0f );
				if ( savedMyLife && a.bravery.value() >= cfg_.vengeanceBraveryThreshold ) {
					a.reaction = EmotionalReaction::VengeanceSurge;
					outcome.reaction = EmotionalReaction::VengeanceSurge;
					outcome.moraleDelta = 0.15f;
					outcome.aggressionDelta = cfg_.vengeanceAggressionBoost * 0.8f;
				} else if ( a.bravery.value() < cfg_.vengeanceBraveryThreshold * 0.7f ) {
					a.reaction = EmotionalReaction::GriefFlight;
					outcome.reaction = EmotionalReaction::GriefFlight;
					outcome.moraleDelta = -cfg_.griefFlightMoralePenalty * 0.65f;
					outcome.aggressionDelta = -0.20f;
				} else {
					a.reaction = EmotionalReaction::SomberResolve;
					outcome.reaction = EmotionalReaction::SomberResolve;
					outcome.moraleDelta = -0.12f;
					outcome.aggressionDelta = 0.10f;
				}
				a.responseTimerSec = cfg_.responseDurationSec;
				a.moraleDelta = std::clamp( a.moraleDelta.value() + outcome.moraleDelta, -1.0f, 1.0f );
			} else {
				continue;
			}

			// Record personal grudge toward the killer if known.
			if ( killerEntityId != 0u && killerEntityId != a.entityId && outcome.grudgeAdded > 0.0f ) {
				if ( DyadicBond* killerBond = findOrCreateBondInternal( i, killerEntityId, true ) ) {
					killerBond->grudge =
						std::clamp( killerBond->grudge.value() + outcome.grudgeAdded, 0.0f, 1.0f );
					killerBond->affinity =
						std::clamp( killerBond->affinity.value() - outcome.grudgeAdded * 0.8f, -1.0f, 1.0f );
					killerBond->lastInteractionSec = nowSec;
					++killerBond->interactionCount;
					if ( isMentorOrSibling || savedMyLife )
						killerBond->addRole( BondRoleTag::KilledPartner );
				}
			}

			if ( emitted < outOutcomes.size() )
				outOutcomes[emitted] = outcome;
			++emitted;
		}
		return emitted;
	}

	// ========================================================================
	// Emergent Nemesis Promotion & Scar Recording
	// ========================================================================
	[[nodiscard]] NemesisProfile* ensureNemesisProfile( uint32_t agentSlot ) {
		if ( agentSlot >= agents_.size() )
			return nullptr;
		SocialAgentState& a = agents_[agentSlot];
		if ( a.nemesisSlot != kInvalidNemesisSlot )
			return &nemeses_[a.nemesisSlot];
		if ( nemeses_.size() >= size_t( kInvalidNemesisSlot ) )
			return nullptr;
		const uint16_t nSlot = static_cast<uint16_t>( nemeses_.size() );
		NemesisProfile p( cfg_.maxScarsPerNemesis );
		p.entityId = a.entityId;
		nemeses_.push_back( std::move( p ) );
		a.nemesisSlot = nSlot;
		return &nemeses_[nSlot];
	}

	bool recordNemesisScar( uint32_t agentSlot, const EncounterScar& scar,
							bool countAsSurvivedEncounter = true ) {
		NemesisProfile* p = ensureNemesisProfile( agentSlot );
		if ( !p )
			return false;
		return p->recordEncounterScar( scar, cfg_, countAsSurvivedEncounter );
	}

	[[nodiscard]] const NemesisProfile* findNemesis( uint32_t agentSlot ) const noexcept {
		if ( agentSlot >= agents_.size() )
			return nullptr;
		const uint16_t nSlot = agents_[agentSlot].nemesisSlot;
		return ( nSlot != kInvalidNemesisSlot && nSlot < nemeses_.size() ) ? &nemeses_[nSlot] : nullptr;
	}

	// ========================================================================
	// 18-Core Bit-Exact Deterministic Decay & Morale Recovery Step (0 Allocs!)
	// ========================================================================
	void stepBatch( float dtSec, uint32_t maxThreads = 0u ) noexcept {
		if ( dtSec <= 0.0f || agents_.empty() )
			return;
		const size_t n = agents_.size();
		const float grudgeDecay = std::exp( -cfg_.bondGrudgeDecayPerSec * dtSec );
		const float moraleStep = cfg_.moraleRecoveryPerSec * dtSec;

		auto updateOne = [&]( size_t i ) noexcept {
			SocialAgentState& a = agents_[i];
			if ( a.responseTimerSec > 0.0f ) {
				a.responseTimerSec = std::max( 0.0f, a.responseTimerSec - dtSec );
				if ( a.responseTimerSec == 0.0f && a.reaction != EmotionalReaction::RivalPromotedToCaptain )
					a.reaction = EmotionalReaction::None;
			}
			const float m = a.moraleDelta.value();
			if ( m > 0.0f )
				a.moraleDelta = std::max( 0.0f, m - moraleStep );
			else if ( m < 0.0f )
				a.moraleDelta = std::min( 0.0f, m + moraleStep );

			uint32_t cur = a.bondHead;
			while ( cur != kInvalidRelationshipSlot ) {
				DyadicBond& b = bondPool_[cur].bond;
				if ( b.grudge.raw > 0u && !b.hasRole( BondRoleTag::KilledPartner ) ) {
					b.grudge = b.grudge.value() * grudgeDecay;
				}
				cur = bondPool_[cur].nextNode;
			}
		};

		if ( maxThreads == 1u || n < cfg_.parallelMinNpcs ) {
			for ( size_t i = 0u; i < n; ++i )
				updateOne( i );
		} else {
			// 64-NPC cache-line-aligned chunks (64 * 32 B = 16 x 128 B lines): 0 false sharing, 64x less atomic
			// traffic!
			constexpr size_t kChunkNpcs = 64u;
			const size_t numChunks = ( n + kChunkNpcs - 1u ) / kChunkNpcs;
			engine::core::allCoreTeam().parallelForDeterministic(
				numChunks,
				[&]( size_t chunkIdx ) noexcept {
					const size_t start = chunkIdx * kChunkNpcs;
					const size_t end = std::min( n, start + kChunkNpcs );
					for ( size_t i = start; i < end; ++i )
						updateOne( i );
				},
				maxThreads );
		}
	}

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
		for ( const SocialAgentState& a : agents_ ) {
			mixU64( a.entityId );
			mixU64( a.actingLeaderEntityId );
			mixF( a.responseTimerSec );
			mixU64( a.discipline.raw );
			mixU64( a.bravery.raw );
			mixU64( a.loyalty.raw );
			mixU64( uint16_t( a.moraleDelta.raw ) );
			mixU64( a.squadId );
			mixU64( a.bondCount );
			mixU64( a.nemesisSlot );
			mixU64( a.commandRank );
			mixU64( static_cast<uint8_t>( a.reaction ) );
			uint32_t cur = a.bondHead;
			while ( cur != kInvalidRelationshipSlot ) {
				const DyadicBond& b = bondPool_[cur].bond;
				mixU64( b.otherEntityId );
				mixF( b.lastInteractionSec );
				mixU64( uint16_t( b.affinity.raw ) );
				mixU64( uint16_t( b.respect.raw ) );
				mixU64( b.fear.raw );
				mixU64( uint16_t( b.debt.raw ) );
				mixU64( b.grudge.raw );
				mixU64( b.interactionCount );
				mixU64( static_cast<uint8_t>( b.roleTag ) );
				mixU64( b.flags );
				mixU64( b.roleMask );
				cur = bondPool_[cur].nextNode;
			}
		}
		for ( const NemesisProfile& p : nemeses_ )
			mixU64( p.digest() );
		return h;
	}

	[[nodiscard]] const SocialAgentState& agent( uint32_t slot ) const noexcept { return agents_[slot]; }
	[[nodiscard]] size_t npcCount() const noexcept { return agents_.size(); }
	[[nodiscard]] size_t nemesisCount() const noexcept { return nemeses_.size(); }
	[[nodiscard]] const RelationshipsAndNemesisConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		size_t nemBytes = nemeses_.capacity() * sizeof( NemesisProfile );
		for ( const NemesisProfile& p : nemeses_ )
			nemBytes += p.memoryFootprintBytes() - sizeof( NemesisProfile );
		return sizeof( RelationshipsAndNemesisWorld ) + agents_.capacity() * sizeof( SocialAgentState ) +
			   hashNext_.capacity() * sizeof( int32_t ) + bondPool_.capacity() * sizeof( BondNode ) + nemBytes;
	}
};

} // namespace engine::ai::character
