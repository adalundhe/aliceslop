#pragma once
#ifndef ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_H_INCLUDED
#define ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_H_INCLUDED

// Pure C++20 POD ABI, enums, fixed-size tag bitsets, and deterministic PRNG primitives
// for OrraMetal Broad Gameplay Systems:
//   1. Gameplay Ability System (GAS) & Composable Status Effects
//   2. 2D Spatial Grid + Weight/Slot Inventory & Atomic Recipe Crafting
//   3. Branching Narrative, Dialogue, Quest DAG & Faction Reputation Matrix
//   4. Dynamic Supply-Demand Economy & Deterministic Weighted Loot Tables
//   5. Interactive Mechanism & Logic Puzzle Graph
//
// Standard C++20 only: no Objective-C runtime headers and no game-layer dependencies.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>

namespace engine::gameplay::systems {

inline constexpr uint32_t kInvalidId = 0xFFFFFFFFu;
inline constexpr uint16_t kInvalidTagId = 0xFFFFu;
inline constexpr uint16_t kInvalidAttributeId = 0xFFFFu;
inline constexpr uint32_t kEmptyGridCell = 0xFFFFFFFFu;

// Structural compile-time inline upper bounds (runtime limits are enforced from config).
inline constexpr uint32_t kMaxTagDepth = 8u;
inline constexpr uint32_t kTagBitsetWords = 8u;
inline constexpr uint32_t kMaxTagsCapacity = kTagBitsetWords * 64u;
inline constexpr uint32_t kMaxAttributesCapacity = 32u;
inline constexpr uint32_t kMaxModifiersPerEffectCapacity = 8u;
inline constexpr uint32_t kMaxRecipeIngredients = 8u;
inline constexpr uint32_t kMaxRecipeOutputs = 4u;
inline constexpr uint32_t kMaxDialogueConditions = 4u;
inline constexpr uint32_t kMaxDialogueEffects = 4u;
inline constexpr uint32_t kMaxDialogueChoices = 8u;
inline constexpr uint32_t kMaxQuestPrerequisites = 4u;
inline constexpr uint32_t kMaxQuestObjectives = 16u;
inline constexpr uint32_t kMaxQuestStages = 8u;
inline constexpr uint32_t kMaxLootEntriesCapacity = 64u;
inline constexpr uint32_t kMaxLootRecursionDepth = 8u;
inline constexpr uint32_t kMaxFactionsCapacity = 64u;

inline constexpr uint64_t kFnv1aOffsetBasis = 14695981039346656037ull;
inline constexpr uint64_t kFnv1aPrime = 1099511628211ull;

[[nodiscard]] constexpr uint64_t fnv1aHash64( std::string_view text ) noexcept {
	uint64_t h = kFnv1aOffsetBasis;
	for ( const char ch : text ) {
		h ^= static_cast<uint64_t>( static_cast<unsigned char>( ch ) );
		h *= kFnv1aPrime;
	}
	return h;
}

[[nodiscard]] inline float finiteFloatOr( float value, float fallback ) noexcept {
	return std::isfinite( value ) ? value : fallback;
}

[[nodiscard]] inline double finiteDoubleOr( double value, double fallback ) noexcept {
	return std::isfinite( value ) ? value : fallback;
}

[[nodiscard]] inline float sanitizeDeltaTime( float dt, float maxDt ) noexcept {
	if ( !std::isfinite( dt ) || dt <= 0.0f ) {
		return 0.0f;
	}
	const float cap = ( std::isfinite( maxDt ) && maxDt > 0.0f ) ? maxDt : 0.25f;
	return dt < cap ? dt : cap;
}

// ============================================================================
// Deterministic Seeded PCG32 PRNG (Trivially Copyable, Zero Heap Allocations)
// ============================================================================

struct DeterministicRng {
	uint64_t state = 0x853c49e6748fea9bull;
	uint64_t inc = 0xda3e39cb94b95bdbull;

	static constexpr uint64_t kMultiplier = 6364136223846793005ull;

	constexpr DeterministicRng() noexcept = default;

	constexpr explicit DeterministicRng( uint64_t seedVal, uint64_t streamId = 1ull ) noexcept {
		seed( seedVal, streamId );
	}

	constexpr void seed( uint64_t seedVal, uint64_t streamId = 1ull ) noexcept {
		state = 0ull;
		inc = ( streamId << 1u ) | 1ull;
		(void)nextU32();
		state += seedVal;
		(void)nextU32();
	}

	[[nodiscard]] constexpr uint32_t nextU32() noexcept {
		const uint64_t oldState = state;
		state = oldState * kMultiplier + inc;
		const uint32_t xorshifted = static_cast<uint32_t>( ( ( oldState >> 18u ) ^ oldState ) >> 27u );
		const uint32_t rot = static_cast<uint32_t>( oldState >> 59u );
		return ( xorshifted >> rot ) | ( xorshifted << ( ( 0u - rot ) & 31u ) );
	}

	[[nodiscard]] constexpr uint64_t nextU64() noexcept {
		const uint64_t hi = static_cast<uint64_t>( nextU32() );
		const uint64_t lo = static_cast<uint64_t>( nextU32() );
		return ( hi << 32u ) | lo;
	}

	// Uniform float strictly in [0.0f, 1.0f) using top 24 bits.
	[[nodiscard]] constexpr float nextFloat01() noexcept {
		constexpr float kInv2Pow24 = 1.0f / 16777216.0f;
		return static_cast<float>( nextU32() >> 8u ) * kInv2Pow24;
	}

	// Uniform double strictly in [0.0, 1.0) using top 53 bits.
	[[nodiscard]] constexpr double nextDouble01() noexcept {
		constexpr double kInv2Pow53 = 1.0 / 9007199254740992.0;
		return static_cast<double>( nextU64() >> 11u ) * kInv2Pow53;
	}

	// Unbiased uniform uint32_t in [0, bound - 1].
	[[nodiscard]] constexpr uint32_t nextBounded( uint32_t bound ) noexcept {
		if ( bound <= 1u ) {
			return 0u;
		}
		const uint32_t threshold = ( 0u - bound ) % bound;
		for ( ;; ) {
			const uint32_t r = nextU32();
			if ( r >= threshold ) {
				return r % bound;
			}
		}
	}

	// Inclusive uniform uint32_t in [minVal, maxVal].
	[[nodiscard]] constexpr uint32_t nextRangeU32( uint32_t minVal, uint32_t maxVal ) noexcept {
		if ( maxVal <= minVal ) {
			return minVal;
		}
		const uint64_t span = static_cast<uint64_t>( maxVal ) - static_cast<uint64_t>( minVal ) + 1ull;
		if ( span > 0xFFFFFFFFull ) {
			return nextU32();
		}
		return minVal + nextBounded( static_cast<uint32_t>( span ) );
	}

	// Standard die roll returning [1, sides].
	[[nodiscard]] constexpr int32_t rollDie( uint32_t sides ) noexcept {
		const uint32_t safeSides = sides == 0u ? 1u : sides;
		return static_cast<int32_t>( nextBounded( safeSides ) + 1u );
	}
};

static_assert( std::is_trivially_copyable_v<DeterministicRng> );
static_assert( sizeof( DeterministicRng ) == 16u );

// ============================================================================
// 1. GAS Shared POD Types
// ============================================================================

struct GameplayTagHashPath {
	uint64_t hash = 0ull;
	std::array<uint64_t, kMaxTagDepth> ancestorHashes{};
	uint8_t depth = 0u;

	[[nodiscard]] constexpr explicit operator bool() const noexcept { return hash != 0ull && depth > 0u; }
	[[nodiscard]] constexpr bool operator==( const GameplayTagHashPath& rhs ) const noexcept {
		return hash == rhs.hash && depth == rhs.depth;
	}

	[[nodiscard]] static constexpr GameplayTagHashPath fromPath( std::string_view path ) noexcept {
		GameplayTagHashPath out{};
		if ( path.empty() ) {
			return out;
		}
		uint64_t h = kFnv1aOffsetBasis;
		size_t segStart = 0u;
		for ( size_t i = 0u; i <= path.size(); ++i ) {
			const bool atEnd = ( i == path.size() );
			if ( atEnd || path[i] == '.' ) {
				if ( i == segStart || out.depth >= kMaxTagDepth ) {
					return GameplayTagHashPath{};
				}
				out.ancestorHashes[out.depth++] = h;
				if ( !atEnd ) {
					h ^= static_cast<uint64_t>( static_cast<unsigned char>( '.' ) );
					h *= kFnv1aPrime;
					segStart = i + 1u;
				}
			} else {
				h ^= static_cast<uint64_t>( static_cast<unsigned char>( path[i] ) );
				h *= kFnv1aPrime;
			}
		}
		out.hash = out.ancestorHashes[out.depth - 1u];
		return out;
	}

	[[nodiscard]] constexpr bool matches( const GameplayTagHashPath& ancestorOrSelf ) const noexcept {
		if ( !ancestorOrSelf || depth < ancestorOrSelf.depth ) {
			return false;
		}
		return ancestorHashes[ancestorOrSelf.depth - 1u] == ancestorOrSelf.hash;
	}
};

static_assert( std::is_trivially_copyable_v<GameplayTagHashPath> );

// Fixed 512-bit tag bitmask (64 bytes, zero heap allocations).
struct TagBitset512 {
	std::array<uint64_t, kTagBitsetWords> words{};

	constexpr void clear() noexcept { words.fill( 0ull ); }

	constexpr void set( uint16_t bit ) noexcept {
		if ( bit < kMaxTagsCapacity ) {
			words[bit >> 6u] |= ( 1ull << ( bit & 63u ) );
		}
	}

	constexpr void reset( uint16_t bit ) noexcept {
		if ( bit < kMaxTagsCapacity ) {
			words[bit >> 6u] &= ~( 1ull << ( bit & 63u ) );
		}
	}

	[[nodiscard]] constexpr bool test( uint16_t bit ) const noexcept {
		if ( bit >= kMaxTagsCapacity ) {
			return false;
		}
		return ( words[bit >> 6u] & ( 1ull << ( bit & 63u ) ) ) != 0ull;
	}

	[[nodiscard]] constexpr bool empty() const noexcept {
		uint64_t acc = 0ull;
		for ( uint64_t w : words ) {
			acc |= w;
		}
		return acc == 0ull;
	}

	[[nodiscard]] constexpr bool any() const noexcept { return !empty(); }

	[[nodiscard]] constexpr uint32_t count() const noexcept {
		uint32_t total = 0u;
		for ( uint64_t w : words ) {
			total += static_cast<uint32_t>( std::popcount( w ) );
		}
		return total;
	}

	constexpr void mergeOr( const TagBitset512& rhs ) noexcept {
		for ( uint32_t i = 0u; i < kTagBitsetWords; ++i ) {
			words[i] |= rhs.words[i];
		}
	}

	[[nodiscard]] constexpr bool hasAll( const TagBitset512& required ) const noexcept {
		for ( uint32_t i = 0u; i < kTagBitsetWords; ++i ) {
			if ( ( words[i] & required.words[i] ) != required.words[i] ) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] constexpr bool hasAny( const TagBitset512& query ) const noexcept {
		for ( uint32_t i = 0u; i < kTagBitsetWords; ++i ) {
			if ( ( words[i] & query.words[i] ) != 0ull ) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] constexpr bool operator==( const TagBitset512& rhs ) const noexcept {
		return words == rhs.words;
	}
};

static_assert( std::is_trivially_copyable_v<TagBitset512> );
static_assert( sizeof( TagBitset512 ) == 64u );

enum class ModifierOp : uint8_t {
	Additive = 0u,
	Multiplicative = 1u,
	Override = 2u,
};

enum class AbilityPhase : uint8_t {
	Idle = 0u,
	Casting = 1u,
	Channeling = 2u,
	Recovery = 3u,
};

enum class AbilityActivateStatus : uint8_t {
	Activated = 0u,
	AlreadyActive = 1u,
	NotGranted = 2u,
	SpecNotFound = 3u,
	OnCooldown = 4u,
	InsufficientCost = 5u,
	MissingRequiredTags = 6u,
	BlockedByTags = 7u,
	BlockedByActiveAbility = 8u,
	SubsystemDisabled = 9u,
};

enum class EffectDurationPolicy : uint8_t {
	Instant = 0u,
	Duration = 1u,
	Infinite = 2u,
};

enum class EffectStackingPolicy : uint8_t {
	None = 0u,
	AggregateByTarget = 1u,
	AggregateBySource = 2u,
};

enum class EffectDurationRefreshPolicy : uint8_t {
	NeverRefresh = 0u,
	RefreshOnApplication = 1u,
	ExtendOnApplication = 2u,
};

enum class EffectStackOverflowPolicy : uint8_t {
	ClampAtMax = 0u,
	RejectWhenFull = 1u,
};

enum class EffectApplyStatus : uint8_t {
	Applied = 0u,
	Stacked = 1u,
	BlockedByImmunity = 2u,
	MissingRequiredTags = 3u,
	BlockedByTags = 4u,
	StackLimitReached = 5u,
	PoolFull = 6u,
	SpecNotFound = 7u,
	SubsystemDisabled = 8u,
};

struct AttributeEntry {
	uint64_t nameHash = 0ull;
	float baseValue = 0.0f;
	float currentValue = 0.0f;
	float minValue = -1.0e9f;
	float maxValue = 1.0e9f;
	bool defined = false;
};

struct AttributeModifierSpec {
	uint16_t attributeId = kInvalidAttributeId;
	ModifierOp op = ModifierOp::Additive;
	bool scaleByStacks = true;
	float magnitude = 0.0f;
	int32_t priority = 0;
};

struct GameplayEffectSpec {
	uint32_t effectId = kInvalidId;
	EffectDurationPolicy durationPolicy = EffectDurationPolicy::Instant;
	EffectStackingPolicy stackingPolicy = EffectStackingPolicy::None;
	EffectDurationRefreshPolicy refreshPolicy = EffectDurationRefreshPolicy::RefreshOnApplication;
	EffectStackOverflowPolicy overflowPolicy = EffectStackOverflowPolicy::ClampAtMax;
	bool executePeriodicOnApplication = false;
	float durationSec = 0.0f;
	float periodSec = 0.0f;
	uint32_t maxStacks = 1u;
	uint16_t effectTag = kInvalidTagId;
	TagBitset512 grantedTags{};
	TagBitset512 applicationRequiredTags{};
	TagBitset512 applicationBlockedTags{};
	TagBitset512 immunityTags{};
	TagBitset512 removeEffectsWithTags{};
	std::array<AttributeModifierSpec, kMaxModifiersPerEffectCapacity> modifiers{};
	uint32_t modifierCount = 0u;
};

struct GameplayAbilitySpec {
	uint32_t abilityId = kInvalidId;
	uint16_t abilityTag = kInvalidTagId;
	uint16_t costAttributeId = kInvalidAttributeId;
	float costAmount = 0.0f;
	float cooldownSec = 0.0f;
	float castDurationSec = 0.0f;
	float channelDurationSec = 0.0f;
	float channelTickIntervalSec = 0.0f;
	float recoveryDurationSec = 0.0f;
	uint32_t onCastCompleteEffectId = kInvalidId;
	uint32_t onChannelTickEffectId = kInvalidId;
	TagBitset512 activationRequiredTags{};
	TagBitset512 activationBlockedTags{};
	TagBitset512 cancelAbilitiesWithTags{};
	TagBitset512 blockAbilitiesWithTags{};
	TagBitset512 activeGrantedTags{};
};

static_assert( std::is_trivially_copyable_v<AttributeEntry> );
static_assert( std::is_trivially_copyable_v<AttributeModifierSpec> );
static_assert( std::is_trivially_copyable_v<GameplayEffectSpec> );
static_assert( std::is_trivially_copyable_v<GameplayAbilitySpec> );

// ============================================================================
// 2. Spatial Inventory & Crafting Shared POD Types
// ============================================================================

enum class InventoryError : uint8_t {
	None = 0u,
	InvalidItemDef = 1u,
	InvalidInstance = 2u,
	InvalidQuantity = 3u,
	OutOfBounds = 4u,
	CellOccupied = 5u,
	RotationDisallowed = 6u,
	ExceedsWeightLimit = 7u,
	StackOverflow = 8u,
	ContainerFull = 9u,
	InvalidEquipSlot = 10u,
	IncompatibleEquipSlot = 11u,
	EquipSlotOccupied = 12u,
	EquipSlotEmpty = 13u,
	InsufficientQuantity = 14u,
	SubsystemDisabled = 15u,
};

enum class CraftError : uint8_t {
	None = 0u,
	RecipeNotFound = 1u,
	MissingWorkstation = 2u,
	MissingIngredients = 3u,
	OutputFailedRolledBack = 4u,
	SubsystemDisabled = 5u,
};

struct ItemDef {
	uint32_t itemDefId = kInvalidId;
	uint16_t width = 1u;
	uint16_t height = 1u;
	bool rotatable = true;
	uint32_t maxStack = 1u;
	float unitWeightKg = 0.0f;
	uint32_t equipSlotMask = 0u;
	uint64_t categoryTagMask = 0ull;
	float baseQuality = 0.5f;
};

struct InventoryItemInstance {
	uint32_t instanceId = kInvalidId;
	uint32_t itemDefId = kInvalidId;
	uint32_t quantity = 0u;
	uint16_t gridX = 0u;
	uint16_t gridY = 0u;
	bool rotated = false;
	bool equipped = false;
	uint16_t equippedSlot = 0xFFFFu;
	float quality = 0.5f;
	bool alive = false;
};

struct CraftingIngredient {
	uint32_t itemDefId = kInvalidId;
	uint32_t quantity = 1u;
	float qualityWeight = 1.0f;
};

struct CraftingOutput {
	uint32_t itemDefId = kInvalidId;
	uint32_t quantity = 1u;
	bool inheritQuality = true;
};

struct CraftingRecipeDef {
	uint32_t recipeId = kInvalidId;
	uint64_t requiredWorkstationTags = 0ull;
	std::array<CraftingIngredient, kMaxRecipeIngredients> ingredients{};
	uint32_t ingredientCount = 0u;
	std::array<CraftingOutput, kMaxRecipeOutputs> outputs{};
	uint32_t outputCount = 0u;
	float skillQualityBonus = 0.0f;
};

struct CraftResult {
	CraftError error = CraftError::None;
	float outputQuality = 0.0f;
	uint32_t outputsCreated = 0u;
	bool rolledBack = false;

	[[nodiscard]] constexpr explicit operator bool() const noexcept { return error == CraftError::None; }
};

static_assert( std::is_trivially_copyable_v<ItemDef> );
static_assert( std::is_trivially_copyable_v<InventoryItemInstance> );
static_assert( std::is_trivially_copyable_v<CraftingRecipeDef> );
static_assert( std::is_trivially_copyable_v<CraftResult> );

// ============================================================================
// 3. Narrative, Dialogue, Quest DAG & Faction Shared POD Types
// ============================================================================

enum class PredicateKind : uint8_t {
	FlagEquals = 0u,
	IntAtLeast = 1u,
	IntAtMost = 2u,
	IntEquals = 3u,
	FactionRepAtLeast = 4u,
	FactionRepAtMost = 5u,
	HasItemAtLeast = 6u,
	QuestStageAtLeast = 7u,
	QuestCompleted = 8u,
};

enum class WorldMutationKind : uint8_t {
	SetFlag = 0u,
	SetInt = 1u,
	AddInt = 2u,
	AddFactionRep = 3u,
	GrantItem = 4u,
	RemoveItem = 5u,
	StartQuest = 6u,
	AdvanceQuestObjective = 7u,
	FailQuest = 8u,
};

enum class QuestStatus : uint8_t {
	Locked = 0u,
	Available = 1u,
	Active = 2u,
	Completed = 3u,
	Failed = 4u,
};

enum class ObjectiveKind : uint8_t {
	Required = 0u,
	Optional = 1u,
	FailCondition = 2u,
};

enum class FactionStanding : uint8_t {
	Hostile = 0u,
	Unfriendly = 1u,
	Neutral = 2u,
	Friendly = 3u,
	Allied = 4u,
};

enum class DialogueError : uint8_t {
	None = 0u,
	NodeNotFound = 1u,
	ChoiceNotFound = 2u,
	ConditionNotMet = 3u,
	SubsystemDisabled = 4u,
};

enum class QuestError : uint8_t {
	None = 0u,
	QuestNotFound = 1u,
	ObjectiveNotFound = 2u,
	DuplicateQuest = 3u,
	CapacityFull = 4u,
	PrerequisiteCycle = 5u,
	NotAvailable = 6u,
	NotActive = 7u,
	SubsystemDisabled = 8u,
};

struct WorldPredicate {
	PredicateKind kind = PredicateKind::FlagEquals;
	bool expectedBool = true;
	bool negate = false;
	uint64_t keyHash = 0ull;
	uint32_t targetId = kInvalidId;
	int64_t threshold = 0;
};

struct WorldMutation {
	WorldMutationKind kind = WorldMutationKind::SetFlag;
	bool boolValue = true;
	uint64_t keyHash = 0ull;
	uint32_t targetId = kInvalidId;
	uint32_t secondaryId = kInvalidId;
	int64_t amount = 0;
	float quality = 0.5f;
};

struct DialogueChoiceDef {
	uint32_t choiceId = kInvalidId;
	uint32_t nextNodeId = kInvalidId;
	uint32_t failNextNodeId = kInvalidId;
	std::array<WorldPredicate, kMaxDialogueConditions> conditions{};
	uint32_t conditionCount = 0u;
	bool hasSkillCheck = false;
	uint64_t skillKeyHash = 0ull;
	int32_t skillDifficulty = 0;
	std::array<WorldMutation, kMaxDialogueEffects> onSuccessMutations{};
	uint32_t onSuccessCount = 0u;
	std::array<WorldMutation, kMaxDialogueEffects> onFailMutations{};
	uint32_t onFailCount = 0u;
};

struct DialogueNodeDef {
	uint32_t nodeId = kInvalidId;
	uint32_t speakerId = 0u;
	std::array<WorldMutation, kMaxDialogueEffects> onEnterMutations{};
	uint32_t onEnterCount = 0u;
	std::array<DialogueChoiceDef, kMaxDialogueChoices> choices{};
	uint32_t choiceCount = 0u;
};

struct DialogueStepResult {
	DialogueError error = DialogueError::None;
	bool skillCheckAttempted = false;
	bool skillCheckPassed = true;
	int32_t skillRoll = 0;
	int32_t skillTotal = 0;
	uint32_t nextNodeId = kInvalidId;

	[[nodiscard]] constexpr explicit operator bool() const noexcept { return error == DialogueError::None; }
};

struct QuestObjectiveDef {
	uint32_t objectiveId = kInvalidId;
	uint32_t stageIndex = 0u;
	ObjectiveKind kind = ObjectiveKind::Required;
	int32_t targetCount = 1;
};

struct QuestDef {
	uint32_t questId = kInvalidId;
	bool autoStartOnUnlock = false;
	uint32_t stageCount = 1u;
	std::array<uint32_t, kMaxQuestPrerequisites> prerequisiteQuestIds{};
	uint32_t prerequisiteCount = 0u;
	std::array<WorldPredicate, kMaxDialogueConditions> unlockPredicates{};
	uint32_t unlockPredicateCount = 0u;
	std::array<QuestObjectiveDef, kMaxQuestObjectives> objectives{};
	uint32_t objectiveCount = 0u;
	std::array<WorldMutation, kMaxDialogueEffects> onCompleteMutations{};
	uint32_t onCompleteCount = 0u;
	std::array<WorldMutation, kMaxDialogueEffects> onFailMutations{};
	uint32_t onFailCount = 0u;
};

static_assert( std::is_trivially_copyable_v<WorldPredicate> );
static_assert( std::is_trivially_copyable_v<WorldMutation> );
static_assert( std::is_trivially_copyable_v<DialogueChoiceDef> );
static_assert( std::is_trivially_copyable_v<DialogueNodeDef> );
static_assert( std::is_trivially_copyable_v<DialogueStepResult> );
static_assert( std::is_trivially_copyable_v<QuestDef> );

// ============================================================================
// 4. Economy & Deterministic Weighted Loot Shared POD Types
// ============================================================================

enum class EconomyError : uint8_t {
	None = 0u,
	MarketNotFound = 1u,
	CommodityNotFound = 2u,
	InvalidQuantity = 3u,
	InsufficientMarketStock = 4u,
	InsufficientBuyerFunds = 5u,
	CapacityFull = 6u,
	SubsystemDisabled = 7u,
};

enum class LootRarity : uint8_t {
	Common = 0u,
	Uncommon = 1u,
	Rare = 2u,
	Epic = 3u,
	Legendary = 4u,
};

struct CommoditySpec {
	uint32_t commodityId = kInvalidId;
	int64_t basePriceMinor = 100;
	float targetStock = 50.0f;
	float initialStock = 50.0f;
	float elasticity = -1.0f;		 // < 0 uses config default
	float restockRatePerSec = -1.0f; // < 0 uses config default
};

struct MarketQuote {
	EconomyError error = EconomyError::None;
	int64_t spotUnitPriceMinor = 0;
	int64_t buyTotalPriceMinor = 0;
	int64_t sellTotalPriceMinor = 0;
	float scarcityMultiplier = 1.0f;

	[[nodiscard]] constexpr explicit operator bool() const noexcept { return error == EconomyError::None; }
};

struct TradeReceipt {
	EconomyError error = EconomyError::None;
	uint32_t quantityTraded = 0u;
	int64_t totalPriceMinor = 0;
	int64_t remainingWalletMinor = 0;
	float stockAfter = 0.0f;

	[[nodiscard]] constexpr explicit operator bool() const noexcept { return error == EconomyError::None; }
};

struct LootEntrySpec {
	bool isSubTable = false;
	bool guaranteed = false;
	LootRarity rarity = LootRarity::Common;
	uint32_t targetId = kInvalidId;
	float baseWeight = 1.0f;
	uint32_t minQuantity = 1u;
	uint32_t maxQuantity = 1u;
};

struct LootTableSpec {
	uint32_t tableId = kInvalidId;
	uint32_t rollCount = 1u;
	LootRarity pityRarityThreshold = LootRarity::Legendary;
	uint32_t pityThresholdRolls = 0u;
	std::array<LootEntrySpec, kMaxLootEntriesCapacity> entries{};
	uint32_t entryCount = 0u;
};

struct LootDrop {
	uint32_t itemDefId = kInvalidId;
	uint32_t quantity = 0u;
	LootRarity rarity = LootRarity::Common;
	bool fromGuaranteedPool = false;
	bool fromPityGuarantee = false;
};

static_assert( std::is_trivially_copyable_v<CommoditySpec> );
static_assert( std::is_trivially_copyable_v<MarketQuote> );
static_assert( std::is_trivially_copyable_v<TradeReceipt> );
static_assert( std::is_trivially_copyable_v<LootEntrySpec> );
static_assert( std::is_trivially_copyable_v<LootTableSpec> );
static_assert( std::is_trivially_copyable_v<LootDrop> );

// ============================================================================
// 5. Interactive Mechanism & Logic Puzzle Graph Shared POD Types
// ============================================================================

enum class PuzzleNodeKind : uint8_t {
	PressurePlate = 0u,
	Lever = 1u,
	Counterweight = 2u,
	KeyedLock = 3u,
	TimerPulse = 4u,
	TimerDelay = 5u,
	AndGate = 6u,
	OrGate = 7u,
	XorGate = 8u,
	NotGate = 9u,
	SrLatch = 10u,
	DelayLatch = 11u,
	Door = 12u,
	Bridge = 13u,
	Trap = 14u,
};

enum class PuzzleError : uint8_t {
	None = 0u,
	NodeNotFound = 1u,
	DuplicateNode = 2u,
	CapacityFull = 3u,
	InvalidNodeKind = 4u,
	WrongKey = 5u,
	SubsystemDisabled = 6u,
};

struct PuzzleNodeSpec {
	uint32_t nodeId = kInvalidId;
	PuzzleNodeKind kind = PuzzleNodeKind::Lever;
	bool initialState = false;
	float thresholdValue = 1.0f;
	float durationSec = 0.0f;
	uint32_t requiredKeyItemId = kInvalidId;
};

struct PuzzleEdgeSpec {
	uint32_t fromNodeId = kInvalidId;
	uint32_t toNodeId = kInvalidId;
	uint8_t inputPort = 0u; // 0 = primary / Set, 1 = Reset (for SrLatch)
	bool invertSignal = false;
};

struct PuzzleEvaluationSummary {
	uint32_t passesExecuted = 0u;
	uint32_t activeActuators = 0u;
	bool combinationalCycleDetected = false;
	bool converged = true;
};

static_assert( std::is_trivially_copyable_v<PuzzleNodeSpec> );
static_assert( std::is_trivially_copyable_v<PuzzleEdgeSpec> );
static_assert( std::is_trivially_copyable_v<PuzzleEvaluationSummary> );

} // namespace engine::gameplay::systems

#endif // ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_H_INCLUDED
