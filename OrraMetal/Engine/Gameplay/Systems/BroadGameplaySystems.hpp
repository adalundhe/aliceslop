#pragma once
#ifndef ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_HPP_INCLUDED
#define ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_HPP_INCLUDED

// Pure C++20 header-only implementation for OrraMetal Broad Gameplay Systems:
//   1. Gameplay Ability System (GAS) & Composable Status Effect Engine
//   2. 2D Spatial Grid + Weight/Slot Inventory & Atomic Recipe Crafting
//   3. Branching Narrative, Dialogue, Quest DAG & Faction Reputation State Machine
//   4. Dynamic Supply-Demand Economy, Merchant Pricing & Deterministic Weighted Loot
//   5. Interactive Mechanism & Logic Puzzle Graph
//
// Invariants:
//   - Standard C++20 only: no Objective-C runtime headers and no game-layer dependencies.
//   - Strict mirrored JSON config (schema_version: 1, ConfigReader, finishStrict()).
//   - Opt-in zero-cost: disabled subsystems allocate nothing and skip tick work.
//   - Zero steady-state heap allocations in hot tick and evaluation loops.
//   - Deterministic seeded RNG and finite numeric guards (0 NaN / Inf).

#include "Engine/Core/Config.hpp"
#include "Engine/Gameplay/Systems/BroadGameplaySystems.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::gameplay::systems {

// ============================================================================
// Mirrored Configuration Schema (broad_gameplay_systems_config.json)
// ============================================================================

struct GasConfig {
	uint32_t maxTags = 256u;
	uint32_t maxAttributesPerActor = 32u;
	uint32_t maxAbilitiesPerActor = 32u;
	uint32_t maxActiveEffectsPerActor = 64u;
	uint32_t maxModifiersPerEffect = 8u;
	float periodicTickEpsilonSec = 1e-5f;

	[[nodiscard]] bool operator==( const GasConfig& ) const noexcept = default;
};

struct InventoryConfig {
	uint32_t defaultGridWidth = 10u;
	uint32_t defaultGridHeight = 6u;
	uint32_t maxGridWidth = 32u;
	uint32_t maxGridHeight = 32u;
	float maxWeightKg = 60.0f;
	float encumbranceSlowRatio = 0.75f;
	uint32_t maxEquipmentSlots = 16u;
	uint32_t maxItemsPerContainer = 256u;
	float qualityMin = 0.0f;
	float qualityMax = 1.0f;

	[[nodiscard]] bool operator==( const InventoryConfig& ) const noexcept = default;
};

struct NarrativeConfig {
	uint32_t maxBlackboardEntries = 256u;
	uint32_t maxDialogueNodes = 512u;
	uint32_t maxQuests = 256u;
	uint32_t maxObjectivesPerQuest = 16u;
	uint32_t maxFactions = 32u;
	int32_t factionRepMin = -1000;
	int32_t factionRepMax = 1000;
	float factionSpilloverDamping = 0.5f;
	uint32_t skillCheckDiceSides = 100u;

	[[nodiscard]] bool operator==( const NarrativeConfig& ) const noexcept = default;
};

struct EconomyConfig {
	uint32_t maxMarkets = 32u;
	uint32_t maxCommoditiesPerMarket = 128u;
	float defaultPriceElasticity = 0.85f;
	float minPriceMultiplier = 0.25f;
	float maxPriceMultiplier = 4.0f;
	float merchantBuySpread = 1.15f;
	float merchantSellSpread = 0.70f;
	float restockMeanReversionRate = 0.15f;
	uint32_t maxLootTables = 128u;
	uint32_t maxLootEntriesPerTable = 64u;
	float luckWeightScale = 0.25f;

	[[nodiscard]] bool operator==( const EconomyConfig& ) const noexcept = default;
};

struct PuzzleConfig {
	uint32_t maxNodesPerGraph = 256u;
	uint32_t maxEdgesPerGraph = 512u;
	uint32_t maxPropagationPasses = 64u;
	float counterweightTolerance = 0.01f;

	[[nodiscard]] bool operator==( const PuzzleConfig& ) const noexcept = default;
};

struct BroadGameplaySystemsConfig {
	bool enableGas = true;
	bool enableInventoryCrafting = true;
	bool enableNarrativeQuestsFactions = true;
	bool enableEconomyLoot = true;
	bool enablePuzzleGraph = true;
	bool strictZeroAllocSteadyState = true;
	uint64_t deterministicSeed = 133742ull;
	float maxDeltaTimeSec = 0.25f;

	GasConfig gas{};
	InventoryConfig inventory{};
	NarrativeConfig narrative{};
	EconomyConfig economy{};
	PuzzleConfig puzzle{};

	[[nodiscard]] bool operator==( const BroadGameplaySystemsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<BroadGameplaySystemsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		BroadGameplaySystemsConfig cfg{};

		cfg.enableGas = r.requireBool( "enable_gas" );
		cfg.enableInventoryCrafting = r.requireBool( "enable_inventory_crafting" );
		cfg.enableNarrativeQuestsFactions = r.requireBool( "enable_narrative_quests_factions" );
		cfg.enableEconomyLoot = r.requireBool( "enable_economy_loot" );
		cfg.enablePuzzleGraph = r.requireBool( "enable_puzzle_graph" );
		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );
		cfg.deterministicSeed = static_cast<uint64_t>(
			r.requireInt64( "deterministic_seed", 0, std::numeric_limits<int64_t>::max() ) );
		cfg.maxDeltaTimeSec = r.requireFloat( "max_delta_time_sec", 1e-4f, 10.0f );

		r.requireObject( "gas", [&]( engine::core::ConfigReader& g ) {
			cfg.gas.maxTags = g.requireUint( "max_tags", 16u, kMaxTagsCapacity );
			cfg.gas.maxAttributesPerActor =
				g.requireUint( "max_attributes_per_actor", 1u, kMaxAttributesCapacity );
			cfg.gas.maxAbilitiesPerActor = g.requireUint( "max_abilities_per_actor", 1u, 256u );
			cfg.gas.maxActiveEffectsPerActor = g.requireUint( "max_active_effects_per_actor", 1u, 512u );
			cfg.gas.maxModifiersPerEffect =
				g.requireUint( "max_modifiers_per_effect", 1u, kMaxModifiersPerEffectCapacity );
			cfg.gas.periodicTickEpsilonSec = g.requireFloat( "periodic_tick_epsilon_sec", 1e-7f, 0.01f );
		} );

		r.requireObject( "inventory", [&]( engine::core::ConfigReader& inv ) {
			cfg.inventory.defaultGridWidth = inv.requireUint( "default_grid_width", 1u, 64u );
			cfg.inventory.defaultGridHeight = inv.requireUint( "default_grid_height", 1u, 64u );
			cfg.inventory.maxGridWidth = inv.requireUint( "max_grid_width", 1u, 128u );
			cfg.inventory.maxGridHeight = inv.requireUint( "max_grid_height", 1u, 128u );
			cfg.inventory.maxWeightKg = inv.requireFloat( "max_weight_kg", 0.1f, 100000.0f );
			cfg.inventory.encumbranceSlowRatio = inv.requireFloat( "encumbrance_slow_ratio", 0.05f, 1.0f );
			cfg.inventory.maxEquipmentSlots = inv.requireUint( "max_equipment_slots", 1u, 32u );
			cfg.inventory.maxItemsPerContainer = inv.requireUint( "max_items_per_container", 1u, 4096u );
			cfg.inventory.qualityMin = inv.requireFloat( "quality_min", 0.0f, 100.0f );
			cfg.inventory.qualityMax = inv.requireFloat( "quality_max", 0.0f, 100.0f );
			if ( inv.ok() && cfg.inventory.defaultGridWidth > cfg.inventory.maxGridWidth ) {
				inv.fail( engine::core::ConfigErrorCode::RangeViolation, "default_grid_width",
						  "default_grid_width must be <= max_grid_width" );
			}
			if ( inv.ok() && cfg.inventory.defaultGridHeight > cfg.inventory.maxGridHeight ) {
				inv.fail( engine::core::ConfigErrorCode::RangeViolation, "default_grid_height",
						  "default_grid_height must be <= max_grid_height" );
			}
			if ( inv.ok() && cfg.inventory.qualityMin > cfg.inventory.qualityMax ) {
				inv.fail( engine::core::ConfigErrorCode::RangeViolation, "quality_min",
						  "quality_min must be <= quality_max" );
			}
		} );

		r.requireObject( "narrative", [&]( engine::core::ConfigReader& nar ) {
			cfg.narrative.maxBlackboardEntries = nar.requireUint( "max_blackboard_entries", 8u, 4096u );
			cfg.narrative.maxDialogueNodes = nar.requireUint( "max_dialogue_nodes", 4u, 8192u );
			cfg.narrative.maxQuests = nar.requireUint( "max_quests", 4u, 4096u );
			cfg.narrative.maxObjectivesPerQuest =
				nar.requireUint( "max_objectives_per_quest", 1u, kMaxQuestObjectives );
			cfg.narrative.maxFactions = nar.requireUint( "max_factions", 2u, kMaxFactionsCapacity );
			cfg.narrative.factionRepMin = nar.requireInt( "faction_rep_min", -1000000, 0 );
			cfg.narrative.factionRepMax = nar.requireInt( "faction_rep_max", 1, 1000000 );
			cfg.narrative.factionSpilloverDamping = nar.requireFloat( "faction_spillover_damping", 0.0f, 2.0f );
			cfg.narrative.skillCheckDiceSides = nar.requireUint( "skill_check_dice_sides", 2u, 10000u );
			if ( nar.ok() && cfg.narrative.factionRepMin >= cfg.narrative.factionRepMax ) {
				nar.fail( engine::core::ConfigErrorCode::RangeViolation, "faction_rep_min",
						  "faction_rep_min must be < faction_rep_max" );
			}
		} );

		r.requireObject( "economy", [&]( engine::core::ConfigReader& eco ) {
			cfg.economy.maxMarkets = eco.requireUint( "max_markets", 1u, 512u );
			cfg.economy.maxCommoditiesPerMarket = eco.requireUint( "max_commodities_per_market", 1u, 1024u );
			cfg.economy.defaultPriceElasticity = eco.requireFloat( "default_price_elasticity", 0.0f, 10.0f );
			cfg.economy.minPriceMultiplier = eco.requireFloat( "min_price_multiplier", 0.01f, 1.0f );
			cfg.economy.maxPriceMultiplier = eco.requireFloat( "max_price_multiplier", 1.0f, 100.0f );
			cfg.economy.merchantBuySpread = eco.requireFloat( "merchant_buy_spread", 0.5f, 10.0f );
			cfg.economy.merchantSellSpread = eco.requireFloat( "merchant_sell_spread", 0.05f, 10.0f );
			cfg.economy.restockMeanReversionRate =
				eco.requireFloat( "restock_mean_reversion_rate", 0.0f, 100.0f );
			cfg.economy.maxLootTables = eco.requireUint( "max_loot_tables", 1u, 1024u );
			cfg.economy.maxLootEntriesPerTable =
				eco.requireUint( "max_loot_entries_per_table", 1u, kMaxLootEntriesCapacity );
			cfg.economy.luckWeightScale = eco.requireFloat( "luck_weight_scale", 0.0f, 10.0f );
			if ( eco.ok() && cfg.economy.minPriceMultiplier > cfg.economy.maxPriceMultiplier ) {
				eco.fail( engine::core::ConfigErrorCode::RangeViolation, "min_price_multiplier",
						  "min_price_multiplier must be <= max_price_multiplier" );
			}
			if ( eco.ok() && cfg.economy.merchantSellSpread > cfg.economy.merchantBuySpread ) {
				eco.fail( engine::core::ConfigErrorCode::RangeViolation, "merchant_sell_spread",
						  "merchant_sell_spread must be <= merchant_buy_spread" );
			}
		} );

		r.requireObject( "puzzle", [&]( engine::core::ConfigReader& puz ) {
			cfg.puzzle.maxNodesPerGraph = puz.requireUint( "max_nodes_per_graph", 1u, 4096u );
			cfg.puzzle.maxEdgesPerGraph = puz.requireUint( "max_edges_per_graph", 1u, 16384u );
			cfg.puzzle.maxPropagationPasses = puz.requireUint( "max_propagation_passes", 1u, 1024u );
			cfg.puzzle.counterweightTolerance = puz.requireFloat( "counterweight_tolerance", 1e-6f, 100.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<BroadGameplaySystemsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<BroadGameplaySystemsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const BroadGameplaySystemsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<BroadGameplaySystemsConfig>( "Gameplay/Systems/BroadGameplaySystems" );
	}
};

// ============================================================================
// 1. Gameplay Ability System (GAS) & Composable Status Effect Engine
// ============================================================================

class GameplayTagRegistry {
	struct TagEntry {
		uint64_t hash = 0ull;
		uint16_t id = kInvalidTagId;
		uint16_t parentId = kInvalidTagId;
		uint8_t depth = 0u;
		std::array<uint16_t, kMaxTagDepth> ancestorIds{};
		TagBitset512 ancestorMask{};
	};

	uint32_t maxTags_ = 256u;
	uint32_t count_ = 0u;
	std::array<TagEntry, kMaxTagsCapacity> entries_{};

	[[nodiscard]] uint16_t registerSinglePrefix( uint64_t hash, uint16_t parentId ) noexcept {
		for ( uint32_t i = 0u; i < count_; ++i ) {
			if ( entries_[i].hash == hash ) {
				return entries_[i].id;
			}
		}
		if ( count_ >= maxTags_ || count_ >= kMaxTagsCapacity ) {
			return kInvalidTagId;
		}
		const uint16_t id = static_cast<uint16_t>( count_ );
		TagEntry& e = entries_[count_++];
		e.hash = hash;
		e.id = id;
		e.parentId = parentId;
		e.ancestorMask.clear();
		if ( parentId != kInvalidTagId && parentId < count_ ) {
			const TagEntry& p = entries_[parentId];
			e.depth = static_cast<uint8_t>( p.depth + 1u );
			e.ancestorIds = p.ancestorIds;
			e.ancestorMask = p.ancestorMask;
		} else {
			e.depth = 1u;
		}
		if ( e.depth > 0u && e.depth <= kMaxTagDepth ) {
			e.ancestorIds[e.depth - 1u] = id;
		}
		e.ancestorMask.set( id );
		return id;
	}

public:
	explicit GameplayTagRegistry( uint32_t maxTags = 256u ) noexcept
		: maxTags_( std::clamp( maxTags, 1u, kMaxTagsCapacity ) ) {}

	void configure( uint32_t maxTags ) noexcept {
		maxTags_ = std::clamp( maxTags, 1u, kMaxTagsCapacity );
		count_ = 0u;
	}

	void clear() noexcept { count_ = 0u; }

	[[nodiscard]] uint32_t count() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return maxTags_; }

	// Registers dotted path (e.g., "Ability.Attack.Heavy") along with all parent prefixes.
	[[nodiscard]] uint16_t registerTag( std::string_view path ) noexcept {
		const GameplayTagHashPath parsed = GameplayTagHashPath::fromPath( path );
		if ( !parsed ) {
			return kInvalidTagId;
		}
		uint16_t parentId = kInvalidTagId;
		for ( uint8_t d = 0u; d < parsed.depth; ++d ) {
			const uint16_t id = registerSinglePrefix( parsed.ancestorHashes[d], parentId );
			if ( id == kInvalidTagId ) {
				return kInvalidTagId;
			}
			parentId = id;
		}
		return parentId;
	}

	[[nodiscard]] uint16_t findTagByHash( uint64_t hash ) const noexcept {
		for ( uint32_t i = 0u; i < count_; ++i ) {
			if ( entries_[i].hash == hash ) {
				return entries_[i].id;
			}
		}
		return kInvalidTagId;
	}

	[[nodiscard]] uint16_t findTag( std::string_view path ) const noexcept {
		return findTagByHash( fnv1aHash64( path ) );
	}

	[[nodiscard]] bool matches( uint16_t childTagId, uint16_t ancestorOrSelfId ) const noexcept {
		if ( childTagId >= count_ || ancestorOrSelfId >= count_ ) {
			return false;
		}
		return entries_[childTagId].ancestorMask.test( ancestorOrSelfId );
	}

	[[nodiscard]] TagBitset512 ancestorMask( uint16_t tagId ) const noexcept {
		if ( tagId >= count_ ) {
			return TagBitset512{};
		}
		return entries_[tagId].ancestorMask;
	}

	[[nodiscard]] TagBitset512 exactMask( uint16_t tagId ) const noexcept {
		TagBitset512 out{};
		if ( tagId < count_ ) {
			out.set( tagId );
		}
		return out;
	}

	[[nodiscard]] uint8_t ancestorCount( uint16_t tagId ) const noexcept {
		return ( tagId < count_ ) ? entries_[tagId].depth : 0u;
	}

	[[nodiscard]] uint16_t ancestorAt( uint16_t tagId, uint8_t idx ) const noexcept {
		if ( tagId >= count_ || idx >= entries_[tagId].depth ) {
			return kInvalidTagId;
		}
		return entries_[tagId].ancestorIds[idx];
	}
};

class GameplayTagContainer {
	std::array<uint16_t, kMaxTagsCapacity> exactCounts_{};
	std::array<uint16_t, kMaxTagsCapacity> effectiveCounts_{};
	TagBitset512 exactMask_{};
	TagBitset512 effectiveMask_{};

public:
	void clear() noexcept {
		exactCounts_.fill( 0u );
		effectiveCounts_.fill( 0u );
		exactMask_.clear();
		effectiveMask_.clear();
	}

	void addTag( const GameplayTagRegistry& reg, uint16_t tagId ) noexcept {
		if ( tagId >= reg.count() ) {
			return;
		}
		if ( exactCounts_[tagId] < std::numeric_limits<uint16_t>::max() ) {
			++exactCounts_[tagId];
		}
		exactMask_.set( tagId );
		const uint8_t depth = reg.ancestorCount( tagId );
		for ( uint8_t d = 0u; d < depth; ++d ) {
			const uint16_t anc = reg.ancestorAt( tagId, d );
			if ( anc < kMaxTagsCapacity ) {
				if ( effectiveCounts_[anc] < std::numeric_limits<uint16_t>::max() ) {
					++effectiveCounts_[anc];
				}
				effectiveMask_.set( anc );
			}
		}
	}

	void removeTag( const GameplayTagRegistry& reg, uint16_t tagId ) noexcept {
		if ( tagId >= reg.count() || exactCounts_[tagId] == 0u ) {
			return;
		}
		--exactCounts_[tagId];
		if ( exactCounts_[tagId] == 0u ) {
			exactMask_.reset( tagId );
		}
		const uint8_t depth = reg.ancestorCount( tagId );
		for ( uint8_t d = 0u; d < depth; ++d ) {
			const uint16_t anc = reg.ancestorAt( tagId, d );
			if ( anc < kMaxTagsCapacity && effectiveCounts_[anc] > 0u ) {
				--effectiveCounts_[anc];
				if ( effectiveCounts_[anc] == 0u ) {
					effectiveMask_.reset( anc );
				}
			}
		}
	}

	void addTags( const GameplayTagRegistry& reg, const TagBitset512& mask ) noexcept {
		for ( uint32_t w = 0u; w < kTagBitsetWords; ++w ) {
			uint64_t bits = mask.words[w];
			while ( bits != 0ull ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( bits ) );
				addTag( reg, static_cast<uint16_t>( ( w << 6u ) + bit ) );
				bits &= ( bits - 1ull );
			}
		}
	}

	void removeTags( const GameplayTagRegistry& reg, const TagBitset512& mask ) noexcept {
		for ( uint32_t w = 0u; w < kTagBitsetWords; ++w ) {
			uint64_t bits = mask.words[w];
			while ( bits != 0ull ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( bits ) );
				removeTag( reg, static_cast<uint16_t>( ( w << 6u ) + bit ) );
				bits &= ( bits - 1ull );
			}
		}
	}

	[[nodiscard]] bool hasTag( uint16_t tagId ) const noexcept { return effectiveMask_.test( tagId ); }
	[[nodiscard]] bool hasTagExact( uint16_t tagId ) const noexcept { return exactMask_.test( tagId ); }
	[[nodiscard]] bool hasAll( const TagBitset512& required ) const noexcept {
		return effectiveMask_.hasAll( required );
	}
	[[nodiscard]] bool hasAny( const TagBitset512& query ) const noexcept {
		return effectiveMask_.hasAny( query );
	}
	[[nodiscard]] uint16_t exactRefCount( uint16_t tagId ) const noexcept {
		return tagId < kMaxTagsCapacity ? exactCounts_[tagId] : 0u;
	}
	[[nodiscard]] const TagBitset512& effectiveMask() const noexcept { return effectiveMask_; }
	[[nodiscard]] const TagBitset512& exactMask() const noexcept { return exactMask_; }
};

class AttributeSet {
	uint32_t maxAttributes_ = kMaxAttributesCapacity;
	std::array<AttributeEntry, kMaxAttributesCapacity> entries_{};

	[[nodiscard]] static float clampAttribute( const AttributeEntry& e, float val ) noexcept {
		const float safe = finiteFloatOr( val, e.baseValue );
		return std::clamp( safe, e.minValue, e.maxValue );
	}

public:
	explicit AttributeSet( uint32_t maxAttributes = kMaxAttributesCapacity ) noexcept
		: maxAttributes_( std::clamp( maxAttributes, 1u, kMaxAttributesCapacity ) ) {}

	void configure( uint32_t maxAttributes ) noexcept {
		maxAttributes_ = std::clamp( maxAttributes, 1u, kMaxAttributesCapacity );
		for ( auto& e : entries_ ) {
			e = AttributeEntry{};
		}
	}

	bool defineAttribute( uint16_t attrId, std::string_view name, float baseVal, float minVal,
						  float maxVal ) noexcept {
		if ( attrId >= maxAttributes_ || attrId >= kMaxAttributesCapacity ) {
			return false;
		}
		if ( !std::isfinite( baseVal ) || !std::isfinite( minVal ) || !std::isfinite( maxVal ) ||
			 minVal > maxVal ) {
			return false;
		}
		AttributeEntry& e = entries_[attrId];
		e.nameHash = fnv1aHash64( name );
		e.minValue = minVal;
		e.maxValue = maxVal;
		e.baseValue = std::clamp( baseVal, minVal, maxVal );
		e.currentValue = e.baseValue;
		e.defined = true;
		return true;
	}

	[[nodiscard]] bool isDefined( uint16_t attrId ) const noexcept {
		return attrId < maxAttributes_ && entries_[attrId].defined;
	}

	[[nodiscard]] float baseValue( uint16_t attrId ) const noexcept {
		return isDefined( attrId ) ? entries_[attrId].baseValue : 0.0f;
	}

	[[nodiscard]] float currentValue( uint16_t attrId ) const noexcept {
		return isDefined( attrId ) ? entries_[attrId].currentValue : 0.0f;
	}

	[[nodiscard]] float minValue( uint16_t attrId ) const noexcept {
		return isDefined( attrId ) ? entries_[attrId].minValue : 0.0f;
	}

	[[nodiscard]] float maxValue( uint16_t attrId ) const noexcept {
		return isDefined( attrId ) ? entries_[attrId].maxValue : 0.0f;
	}

	void setBaseValue( uint16_t attrId, float newBase ) noexcept {
		if ( !isDefined( attrId ) ) {
			return;
		}
		AttributeEntry& e = entries_[attrId];
		e.baseValue = clampAttribute( e, newBase );
		e.currentValue = e.baseValue;
	}

	void applyBaseModifier( const AttributeModifierSpec& mod, uint32_t stackCount = 1u ) noexcept {
		if ( !isDefined( mod.attributeId ) || !std::isfinite( mod.magnitude ) ) {
			return;
		}
		AttributeEntry& e = entries_[mod.attributeId];
		const uint32_t effStacks = mod.scaleByStacks ? std::max( 1u, stackCount ) : 1u;
		float v = e.baseValue;
		switch ( mod.op ) {
			case ModifierOp::Additive:
				v += mod.magnitude * static_cast<float>( effStacks );
				break;
			case ModifierOp::Multiplicative:
				for ( uint32_t s = 0u; s < effStacks; ++s ) {
					v *= mod.magnitude;
				}
				break;
			case ModifierOp::Override:
				v = mod.magnitude;
				break;
		}
		e.baseValue = clampAttribute( e, v );
		e.currentValue = e.baseValue;
	}

	struct ActiveModifierInput {
		AttributeModifierSpec spec{};
		uint32_t stackCount = 1u;
		uint64_t order = 0ull;
	};

	// Deterministic ordered evaluation: Base -> Additive -> Multiplicative -> Override -> Clamp[min, max].
	void recalculate( std::span<const ActiveModifierInput> activeModifiers ) noexcept {
		for ( uint32_t attrId = 0u; attrId < maxAttributes_; ++attrId ) {
			AttributeEntry& e = entries_[attrId];
			if ( !e.defined ) {
				continue;
			}
			double addSum = 0.0;
			double multProd = 1.0;
			bool hasOverride = false;
			int32_t bestPriority = std::numeric_limits<int32_t>::min();
			uint64_t bestOrder = 0ull;
			float overrideMag = e.baseValue;

			for ( const ActiveModifierInput& item : activeModifiers ) {
				if ( item.spec.attributeId != attrId || !std::isfinite( item.spec.magnitude ) ) {
					continue;
				}
				const uint32_t effStacks = item.spec.scaleByStacks ? std::max( 1u, item.stackCount ) : 1u;
				switch ( item.spec.op ) {
					case ModifierOp::Additive:
						addSum += static_cast<double>( item.spec.magnitude ) * static_cast<double>( effStacks );
						break;
					case ModifierOp::Multiplicative:
						for ( uint32_t s = 0u; s < effStacks; ++s ) {
							multProd *= static_cast<double>( item.spec.magnitude );
						}
						break;
					case ModifierOp::Override:
						if ( !hasOverride || item.spec.priority > bestPriority ||
							 ( item.spec.priority == bestPriority && item.order >= bestOrder ) ) {
							hasOverride = true;
							bestPriority = item.spec.priority;
							bestOrder = item.order;
							overrideMag = item.spec.magnitude;
						}
						break;
				}
			}

			double computed = ( static_cast<double>( e.baseValue ) + addSum ) * multProd;
			if ( hasOverride ) {
				computed = static_cast<double>( overrideMag );
			}
			e.currentValue = clampAttribute( e, static_cast<float>( finiteDoubleOr( computed, e.baseValue ) ) );
		}
	}
};

class GasCatalog {
	std::vector<GameplayEffectSpec> effects_{};
	std::vector<GameplayAbilitySpec> abilities_{};

public:
	void clear() noexcept {
		effects_.clear();
		abilities_.clear();
	}

	bool registerEffect( const GameplayEffectSpec& spec ) {
		if ( spec.effectId == kInvalidId || spec.modifierCount > kMaxModifiersPerEffectCapacity ||
			 !std::isfinite( spec.durationSec ) || spec.durationSec < 0.0f ||
			 !std::isfinite( spec.periodSec ) || spec.periodSec < 0.0f ||
			 ( spec.periodSec > 0.0f && spec.periodSec < 1e-3f ) ) {
			return false;
		}
		for ( auto& existing : effects_ ) {
			if ( existing.effectId == spec.effectId ) {
				existing = spec;
				return true;
			}
		}
		effects_.push_back( spec );
		return true;
	}

	bool registerAbility( const GameplayAbilitySpec& spec ) {
		if ( spec.abilityId == kInvalidId || !std::isfinite( spec.channelTickIntervalSec ) ||
			 spec.channelTickIntervalSec < 0.0f ||
			 ( spec.channelTickIntervalSec > 0.0f && spec.channelTickIntervalSec < 1e-3f ) ) {
			return false;
		}
		for ( auto& existing : abilities_ ) {
			if ( existing.abilityId == spec.abilityId ) {
				existing = spec;
				return true;
			}
		}
		abilities_.push_back( spec );
		return true;
	}

	[[nodiscard]] const GameplayEffectSpec* findEffect( uint32_t effectId ) const noexcept {
		for ( const auto& e : effects_ ) {
			if ( e.effectId == effectId ) {
				return &e;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const GameplayAbilitySpec* findAbility( uint32_t abilityId ) const noexcept {
		for ( const auto& a : abilities_ ) {
			if ( a.abilityId == abilityId ) {
				return &a;
			}
		}
		return nullptr;
	}
};

class GasActor {
public:
	struct ActiveEffectSlot {
		uint32_t effectId = kInvalidId;
		uint32_t sourceActorId = kInvalidId;
		uint32_t stacks = 0u;
		uint64_t appliedOrder = 0ull;
		float remainingSec = 0.0f;
		float periodicAccumSec = 0.0f;
		uint32_t periodicTicksExecuted = 0u;
		bool alive = false;
	};

	struct AbilitySlot {
		uint32_t abilityId = kInvalidId;
		AbilityPhase phase = AbilityPhase::Idle;
		float phaseRemainingSec = 0.0f;
		float channelTickAccumSec = 0.0f;
		float cooldownRemainingSec = 0.0f;
		uint32_t activationCount = 0u;
		uint32_t channelTicksExecuted = 0u;
		GasActor* pendingTarget = nullptr;
		bool granted = false;
	};

private:
	uint32_t actorId_ = 0u;
	GasConfig cfg_{};
	float maxDt_ = 0.25f;
	uint64_t nextOrder_ = 1ull;
	GameplayTagContainer tags_{};
	AttributeSet attributes_{};
	std::vector<ActiveEffectSlot> activeEffects_{};
	std::vector<AbilitySlot> abilities_{};
	std::vector<AttributeSet::ActiveModifierInput> scratchModifiers_{};

	void rebuildAttributes( const GasCatalog& catalog ) noexcept {
		scratchModifiers_.clear();
		for ( const auto& slot : activeEffects_ ) {
			if ( !slot.alive ) {
				continue;
			}
			const GameplayEffectSpec* spec = catalog.findEffect( slot.effectId );
			if ( !spec || spec->durationPolicy == EffectDurationPolicy::Instant || spec->periodSec > 0.0f ) {
				continue;
			}
			const uint32_t modCap = std::min( spec->modifierCount, cfg_.maxModifiersPerEffect );
			for ( uint32_t m = 0u; m < modCap; ++m ) {
				if ( scratchModifiers_.size() < scratchModifiers_.capacity() ) {
					scratchModifiers_.push_back( AttributeSet::ActiveModifierInput{
						spec->modifiers[m],
						slot.stacks,
						slot.appliedOrder,
					} );
				}
			}
		}
		attributes_.recalculate( scratchModifiers_ );
	}

	void executeEffectModifiersOnBase( const GameplayEffectSpec& spec, uint32_t stacks ) noexcept {
		const uint32_t modCap = std::min( spec.modifierCount, cfg_.maxModifiersPerEffect );
		for ( uint32_t m = 0u; m < modCap; ++m ) {
			attributes_.applyBaseModifier( spec.modifiers[m], stacks );
		}
	}

	void removeEffectAt( uint32_t idx, const GasCatalog& catalog, const GameplayTagRegistry& tagReg ) noexcept {
		ActiveEffectSlot& slot = activeEffects_[idx];
		if ( !slot.alive ) {
			return;
		}
		if ( const GameplayEffectSpec* spec = catalog.findEffect( slot.effectId ) ) {
			if ( spec->effectTag != kInvalidTagId ) {
				tags_.removeTag( tagReg, spec->effectTag );
			}
			tags_.removeTags( tagReg, spec->grantedTags );
		}
		slot = ActiveEffectSlot{};
	}

	void finishAbilitySlot( AbilitySlot& slot, const GameplayAbilitySpec& spec,
							const GameplayTagRegistry& tagReg ) noexcept {
		if ( slot.phase != AbilityPhase::Idle ) {
			tags_.removeTags( tagReg, spec.activeGrantedTags );
			slot.phase = AbilityPhase::Idle;
			slot.phaseRemainingSec = 0.0f;
			slot.channelTickAccumSec = 0.0f;
			slot.pendingTarget = nullptr;
		}
	}

	void enterPostCastPhase( AbilitySlot& slot, const GameplayAbilitySpec& spec, const GasCatalog& catalog,
							 const GameplayTagRegistry& tagReg ) noexcept {
		if ( spec.onCastCompleteEffectId != kInvalidId ) {
			GasActor* receiver = slot.pendingTarget ? slot.pendingTarget : this;
			(void)receiver->applyEffect( spec.onCastCompleteEffectId, actorId_, catalog, tagReg );
		}
		if ( spec.channelDurationSec > 0.0f ) {
			slot.phase = AbilityPhase::Channeling;
			slot.phaseRemainingSec = spec.channelDurationSec;
			slot.channelTickAccumSec = 0.0f;
		} else if ( spec.recoveryDurationSec > 0.0f ) {
			slot.phase = AbilityPhase::Recovery;
			slot.phaseRemainingSec = spec.recoveryDurationSec;
		} else {
			finishAbilitySlot( slot, spec, tagReg );
		}
	}

public:
	void configure( uint32_t actorId, const GasConfig& cfg, float maxDt ) {
		actorId_ = actorId;
		cfg_ = cfg;
		maxDt_ = ( std::isfinite( maxDt ) && maxDt > 0.0f ) ? maxDt : 0.25f;
		nextOrder_ = 1ull;
		tags_.clear();
		attributes_.configure( cfg_.maxAttributesPerActor );
		activeEffects_.assign( cfg_.maxActiveEffectsPerActor, ActiveEffectSlot{} );
		abilities_.assign( cfg_.maxAbilitiesPerActor, AbilitySlot{} );
		scratchModifiers_.clear();
		scratchModifiers_.reserve( static_cast<size_t>( cfg_.maxActiveEffectsPerActor ) *
								   static_cast<size_t>( cfg_.maxModifiersPerEffect ) );
	}

	[[nodiscard]] uint32_t actorId() const noexcept { return actorId_; }
	[[nodiscard]] GameplayTagContainer& tags() noexcept { return tags_; }
	[[nodiscard]] const GameplayTagContainer& tags() const noexcept { return tags_; }
	[[nodiscard]] AttributeSet& attributes() noexcept { return attributes_; }
	[[nodiscard]] const AttributeSet& attributes() const noexcept { return attributes_; }

	bool grantAbility( uint32_t abilityId ) noexcept {
		for ( const auto& slot : abilities_ ) {
			if ( slot.granted && slot.abilityId == abilityId ) {
				return true;
			}
		}
		for ( auto& slot : abilities_ ) {
			if ( !slot.granted ) {
				slot = AbilitySlot{};
				slot.abilityId = abilityId;
				slot.granted = true;
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] const AbilitySlot* findAbilitySlot( uint32_t abilityId ) const noexcept {
		for ( const auto& slot : abilities_ ) {
			if ( slot.granted && slot.abilityId == abilityId ) {
				return &slot;
			}
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t activeEffectCount() const noexcept {
		uint32_t n = 0u;
		for ( const auto& slot : activeEffects_ ) {
			if ( slot.alive ) {
				++n;
			}
		}
		return n;
	}

	[[nodiscard]] const ActiveEffectSlot* findActiveEffect( uint32_t effectId ) const noexcept {
		for ( const auto& slot : activeEffects_ ) {
			if ( slot.alive && slot.effectId == effectId ) {
				return &slot;
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool isBlockedByImmunity( const TagBitset512& immunityTags,
											const GameplayTagRegistry& tagReg ) const noexcept {
		if ( immunityTags.empty() ) {
			return false;
		}
		if ( tags_.hasAny( immunityTags ) ) {
			return true;
		}
		for ( uint32_t w = 0u; w < kTagBitsetWords; ++w ) {
			uint64_t bits = immunityTags.words[w];
			while ( bits != 0ull ) {
				const uint32_t bit = static_cast<uint32_t>( std::countr_zero( bits ) );
				const uint16_t tagId = static_cast<uint16_t>( ( w << 6u ) + bit );
				if ( tags_.exactMask().hasAny( tagReg.ancestorMask( tagId ) ) ) {
					return true;
				}
				bits &= ( bits - 1ull );
			}
		}
		return false;
	}

	uint32_t removeEffectsWithTags( const TagBitset512& tagMask, const GasCatalog& catalog,
									const GameplayTagRegistry& tagReg ) noexcept {
		if ( tagMask.empty() ) {
			return 0u;
		}
		uint32_t removed = 0u;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( activeEffects_.size() ); ++i ) {
			if ( !activeEffects_[i].alive ) {
				continue;
			}
			const GameplayEffectSpec* spec = catalog.findEffect( activeEffects_[i].effectId );
			if ( !spec ) {
				continue;
			}
			bool match = false;
			if ( spec->effectTag != kInvalidTagId &&
				 tagReg.ancestorMask( spec->effectTag ).hasAny( tagMask ) ) {
				match = true;
			} else if ( spec->grantedTags.any() ) {
				for ( uint32_t w = 0u; w < kTagBitsetWords && !match; ++w ) {
					uint64_t bits = spec->grantedTags.words[w];
					while ( bits != 0ull ) {
						const uint32_t bit = static_cast<uint32_t>( std::countr_zero( bits ) );
						const uint16_t grantedId = static_cast<uint16_t>( ( w << 6u ) + bit );
						if ( tagReg.ancestorMask( grantedId ).hasAny( tagMask ) ) {
							match = true;
							break;
						}
						bits &= ( bits - 1ull );
					}
				}
			}
			if ( match ) {
				removeEffectAt( i, catalog, tagReg );
				++removed;
			}
		}
		if ( removed > 0u ) {
			rebuildAttributes( catalog );
		}
		return removed;
	}

	uint32_t cancelAbilitiesWithTags( const TagBitset512& cancelMask, const GasCatalog& catalog,
									  const GameplayTagRegistry& tagReg ) noexcept {
		if ( cancelMask.empty() ) {
			return 0u;
		}
		uint32_t canceled = 0u;
		for ( auto& slot : abilities_ ) {
			if ( !slot.granted || slot.phase == AbilityPhase::Idle ) {
				continue;
			}
			const GameplayAbilitySpec* spec = catalog.findAbility( slot.abilityId );
			if ( !spec || spec->abilityTag == kInvalidTagId ) {
				continue;
			}
			if ( tagReg.ancestorMask( spec->abilityTag ).hasAny( cancelMask ) ) {
				finishAbilitySlot( slot, *spec, tagReg );
				++canceled;
			}
		}
		return canceled;
	}

	EffectApplyStatus applyEffect( uint32_t effectId, uint32_t sourceActorId, const GasCatalog& catalog,
								   const GameplayTagRegistry& tagReg ) noexcept {
		const GameplayEffectSpec* spec = catalog.findEffect( effectId );
		if ( !spec ) {
			return EffectApplyStatus::SpecNotFound;
		}
		if ( isBlockedByImmunity( spec->immunityTags, tagReg ) ) {
			return EffectApplyStatus::BlockedByImmunity;
		}
		if ( spec->applicationRequiredTags.any() && !tags_.hasAll( spec->applicationRequiredTags ) ) {
			return EffectApplyStatus::MissingRequiredTags;
		}
		if ( spec->applicationBlockedTags.any() && tags_.hasAny( spec->applicationBlockedTags ) ) {
			return EffectApplyStatus::BlockedByTags;
		}

		if ( spec->removeEffectsWithTags.any() ) {
			(void)removeEffectsWithTags( spec->removeEffectsWithTags, catalog, tagReg );
		}

		if ( spec->durationPolicy == EffectDurationPolicy::Instant ) {
			executeEffectModifiersOnBase( *spec, 1u );
			rebuildAttributes( catalog );
			return EffectApplyStatus::Applied;
		}

		if ( spec->stackingPolicy != EffectStackingPolicy::None ) {
			for ( auto& slot : activeEffects_ ) {
				if ( !slot.alive || slot.effectId != effectId ) {
					continue;
				}
				if ( spec->stackingPolicy == EffectStackingPolicy::AggregateBySource &&
					 slot.sourceActorId != sourceActorId ) {
					continue;
				}
				const uint32_t cap = std::max( 1u, spec->maxStacks );
				if ( slot.stacks >= cap ) {
					if ( spec->overflowPolicy == EffectStackOverflowPolicy::RejectWhenFull ) {
						return EffectApplyStatus::StackLimitReached;
					}
				} else {
					++slot.stacks;
				}
				if ( spec->durationPolicy == EffectDurationPolicy::Duration ) {
					if ( spec->refreshPolicy == EffectDurationRefreshPolicy::RefreshOnApplication ) {
						slot.remainingSec = std::max( 0.0f, finiteFloatOr( spec->durationSec, 0.0f ) );
					} else if ( spec->refreshPolicy == EffectDurationRefreshPolicy::ExtendOnApplication ) {
						slot.remainingSec += std::max( 0.0f, finiteFloatOr( spec->durationSec, 0.0f ) );
					}
				}
				slot.appliedOrder = nextOrder_++;
				rebuildAttributes( catalog );
				return EffectApplyStatus::Stacked;
			}
		}

		for ( auto& slot : activeEffects_ ) {
			if ( !slot.alive ) {
				slot = ActiveEffectSlot{};
				slot.effectId = effectId;
				slot.sourceActorId = sourceActorId;
				slot.stacks = 1u;
				slot.appliedOrder = nextOrder_++;
				slot.remainingSec = ( spec->durationPolicy == EffectDurationPolicy::Duration )
										? std::max( 0.0f, finiteFloatOr( spec->durationSec, 0.0f ) )
										: 0.0f;
				slot.periodicAccumSec = 0.0f;
				slot.periodicTicksExecuted = 0u;
				slot.alive = true;

				if ( spec->effectTag != kInvalidTagId ) {
					tags_.addTag( tagReg, spec->effectTag );
				}
				tags_.addTags( tagReg, spec->grantedTags );

				if ( spec->periodSec > 0.0f && spec->executePeriodicOnApplication ) {
					executeEffectModifiersOnBase( *spec, slot.stacks );
					++slot.periodicTicksExecuted;
				}
				rebuildAttributes( catalog );
				return EffectApplyStatus::Applied;
			}
		}
		return EffectApplyStatus::PoolFull;
	}

	AbilityActivateStatus tryActivateAbility( uint32_t abilityId, const GasCatalog& catalog,
											  const GameplayTagRegistry& tagReg,
											  GasActor* targetActor = nullptr ) noexcept {
		AbilitySlot* targetSlot = nullptr;
		for ( auto& slot : abilities_ ) {
			if ( slot.granted && slot.abilityId == abilityId ) {
				targetSlot = &slot;
				break;
			}
		}
		if ( !targetSlot ) {
			return AbilityActivateStatus::NotGranted;
		}
		const GameplayAbilitySpec* spec = catalog.findAbility( abilityId );
		if ( !spec ) {
			return AbilityActivateStatus::SpecNotFound;
		}
		if ( targetSlot->phase != AbilityPhase::Idle ) {
			return AbilityActivateStatus::AlreadyActive;
		}
		if ( targetSlot->cooldownRemainingSec > 0.0f ) {
			return AbilityActivateStatus::OnCooldown;
		}
		if ( spec->activationRequiredTags.any() && !tags_.hasAll( spec->activationRequiredTags ) ) {
			return AbilityActivateStatus::MissingRequiredTags;
		}
		if ( spec->activationBlockedTags.any() && tags_.hasAny( spec->activationBlockedTags ) ) {
			return AbilityActivateStatus::BlockedByTags;
		}

		if ( spec->abilityTag != kInvalidTagId ) {
			const TagBitset512 incomingMask = tagReg.ancestorMask( spec->abilityTag );
			for ( const auto& other : abilities_ ) {
				if ( !other.granted || other.phase == AbilityPhase::Idle ) {
					continue;
				}
				const GameplayAbilitySpec* otherSpec = catalog.findAbility( other.abilityId );
				if ( otherSpec && otherSpec->blockAbilitiesWithTags.hasAny( incomingMask ) ) {
					return AbilityActivateStatus::BlockedByActiveAbility;
				}
			}
		}

		if ( spec->costAttributeId != kInvalidAttributeId && spec->costAmount > 0.0f ) {
			if ( !attributes_.isDefined( spec->costAttributeId ) ||
				 attributes_.currentValue( spec->costAttributeId ) + 1e-5f < spec->costAmount ) {
				return AbilityActivateStatus::InsufficientCost;
			}
		}

		if ( spec->costAttributeId != kInvalidAttributeId && spec->costAmount > 0.0f ) {
			AttributeModifierSpec costMod{};
			costMod.attributeId = spec->costAttributeId;
			costMod.op = ModifierOp::Additive;
			costMod.magnitude = -spec->costAmount;
			costMod.scaleByStacks = false;
			attributes_.applyBaseModifier( costMod, 1u );
			rebuildAttributes( catalog );
		}

		if ( spec->cancelAbilitiesWithTags.any() ) {
			(void)cancelAbilitiesWithTags( spec->cancelAbilitiesWithTags, catalog, tagReg );
		}

		targetSlot->cooldownRemainingSec = std::max( 0.0f, finiteFloatOr( spec->cooldownSec, 0.0f ) );
		targetSlot->pendingTarget = targetActor;
		++targetSlot->activationCount;
		tags_.addTags( tagReg, spec->activeGrantedTags );

		if ( spec->castDurationSec > 0.0f ) {
			targetSlot->phase = AbilityPhase::Casting;
			targetSlot->phaseRemainingSec = spec->castDurationSec;
		} else {
			enterPostCastPhase( *targetSlot, *spec, catalog, tagReg );
		}
		return AbilityActivateStatus::Activated;
	}

	void tick( float dt, const GasCatalog& catalog, const GameplayTagRegistry& tagReg ) noexcept {
		const float safeDt = sanitizeDeltaTime( dt, maxDt_ );
		if ( safeDt <= 0.0f ) {
			return;
		}
		const float eps = std::max( 0.0f, finiteFloatOr( cfg_.periodicTickEpsilonSec, 1e-5f ) );
		constexpr uint32_t kMaxPeriodicTicksPerStep = 256u;

		for ( auto& slot : abilities_ ) {
			if ( !slot.granted ) {
				continue;
			}
			if ( slot.cooldownRemainingSec > 0.0f ) {
				slot.cooldownRemainingSec = std::max( 0.0f, slot.cooldownRemainingSec - safeDt );
			}
			if ( slot.phase == AbilityPhase::Idle ) {
				continue;
			}
			const GameplayAbilitySpec* spec = catalog.findAbility( slot.abilityId );
			if ( !spec ) {
				slot.phase = AbilityPhase::Idle;
				continue;
			}
			float remainingStep = safeDt;
			uint32_t phaseIters = 0u;
			while ( remainingStep > eps && slot.phase != AbilityPhase::Idle && phaseIters < 8u ) {
				++phaseIters;
				if ( slot.phase == AbilityPhase::Casting ) {
					const float take = std::min( remainingStep, slot.phaseRemainingSec );
					slot.phaseRemainingSec -= take;
					remainingStep -= take;
					if ( slot.phaseRemainingSec <= eps ) {
						enterPostCastPhase( slot, *spec, catalog, tagReg );
					}
				} else if ( slot.phase == AbilityPhase::Channeling ) {
					const float take = std::min( remainingStep, slot.phaseRemainingSec );
					slot.phaseRemainingSec -= take;
					remainingStep -= take;
					if ( spec->channelTickIntervalSec >= 1e-3f && spec->onChannelTickEffectId != kInvalidId ) {
						const float tickEps = std::min( eps, 0.25f * spec->channelTickIntervalSec );
						slot.channelTickAccumSec += take;
						uint32_t ticksThisStep = 0u;
						while ( slot.channelTickAccumSec + tickEps >= spec->channelTickIntervalSec &&
								ticksThisStep < kMaxPeriodicTicksPerStep ) {
							slot.channelTickAccumSec -= spec->channelTickIntervalSec;
							GasActor* receiver = slot.pendingTarget ? slot.pendingTarget : this;
							(void)receiver->applyEffect( spec->onChannelTickEffectId, actorId_, catalog,
														 tagReg );
							++slot.channelTicksExecuted;
							++ticksThisStep;
						}
						if ( ticksThisStep >= kMaxPeriodicTicksPerStep &&
							 slot.channelTickAccumSec >= spec->channelTickIntervalSec ) {
							slot.channelTickAccumSec =
								std::fmod( slot.channelTickAccumSec, spec->channelTickIntervalSec );
						}
					}
					if ( slot.phaseRemainingSec <= eps ) {
						if ( spec->recoveryDurationSec > 0.0f ) {
							slot.phase = AbilityPhase::Recovery;
							slot.phaseRemainingSec = spec->recoveryDurationSec;
						} else {
							finishAbilitySlot( slot, *spec, tagReg );
						}
					}
				} else if ( slot.phase == AbilityPhase::Recovery ) {
					const float take = std::min( remainingStep, slot.phaseRemainingSec );
					slot.phaseRemainingSec -= take;
					remainingStep -= take;
					if ( slot.phaseRemainingSec <= eps ) {
						finishAbilitySlot( slot, *spec, tagReg );
					}
				}
			}
		}

		bool attrsDirty = false;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( activeEffects_.size() ); ++i ) {
			ActiveEffectSlot& slot = activeEffects_[i];
			if ( !slot.alive ) {
				continue;
			}
			const GameplayEffectSpec* spec = catalog.findEffect( slot.effectId );
			if ( !spec ) {
				slot = ActiveEffectSlot{};
				attrsDirty = true;
				continue;
			}
			const float step = ( spec->durationPolicy == EffectDurationPolicy::Duration )
								   ? std::min( safeDt, slot.remainingSec )
								   : safeDt;
			if ( spec->periodSec >= 1e-3f && step > 0.0f ) {
				const float tickEps = std::min( eps, 0.25f * spec->periodSec );
				slot.periodicAccumSec += step;
				uint32_t ticksThisStep = 0u;
				while ( slot.periodicAccumSec + tickEps >= spec->periodSec &&
						ticksThisStep < kMaxPeriodicTicksPerStep ) {
					slot.periodicAccumSec -= spec->periodSec;
					executeEffectModifiersOnBase( *spec, slot.stacks );
					++slot.periodicTicksExecuted;
					attrsDirty = true;
					++ticksThisStep;
				}
				if ( ticksThisStep >= kMaxPeriodicTicksPerStep && slot.periodicAccumSec >= spec->periodSec ) {
					slot.periodicAccumSec = std::fmod( slot.periodicAccumSec, spec->periodSec );
				}
			}
			if ( spec->durationPolicy == EffectDurationPolicy::Duration ) {
				slot.remainingSec = std::max( 0.0f, slot.remainingSec - step );
				if ( slot.remainingSec <= eps ) {
					removeEffectAt( i, catalog, tagReg );
					attrsDirty = true;
				}
			}
		}
		if ( attrsDirty ) {
			rebuildAttributes( catalog );
		}
	}
};

// ============================================================================
// 2. Spatial Grid + Weight/Slot Inventory & Atomic Recipe Crafting
// ============================================================================

class ItemCatalog {
	std::vector<ItemDef> defs_{};

public:
	void clear() noexcept { defs_.clear(); }

	bool registerItem( const ItemDef& def ) {
		if ( def.itemDefId == kInvalidId || def.width == 0u || def.height == 0u || def.maxStack == 0u ||
			 !std::isfinite( def.unitWeightKg ) || def.unitWeightKg < 0.0f ||
			 !std::isfinite( def.baseQuality ) ) {
			return false;
		}
		for ( auto& d : defs_ ) {
			if ( d.itemDefId == def.itemDefId ) {
				d = def;
				return true;
			}
		}
		defs_.push_back( def );
		return true;
	}

	[[nodiscard]] const ItemDef* findItem( uint32_t itemDefId ) const noexcept {
		for ( const auto& d : defs_ ) {
			if ( d.itemDefId == itemDefId ) {
				return &d;
			}
		}
		return nullptr;
	}
};

class SpatialInventory {
	InventoryConfig cfg_{};
	uint32_t width_ = 10u;
	uint32_t height_ = 6u;
	float totalWeightKg_ = 0.0f;
	uint32_t nextInstanceId_ = 1u;

	std::vector<uint32_t> cells_{};
	std::vector<InventoryItemInstance> items_{};
	std::vector<uint32_t> equippedSlots_{};

	// Pre-allocated scratch buffers enabling zero-allocation atomic rollback.
	std::vector<uint32_t> rollbackCells_{};
	std::vector<InventoryItemInstance> rollbackItems_{};
	std::vector<uint32_t> rollbackEquipped_{};
	float rollbackTotalWeightKg_ = 0.0f;
	uint32_t rollbackNextInstanceId_ = 1u;
	bool inTransaction_ = false;

	[[nodiscard]] static uint32_t effectiveWidth( const ItemDef& def, bool rotated ) noexcept {
		return rotated ? static_cast<uint32_t>( def.height ) : static_cast<uint32_t>( def.width );
	}

	[[nodiscard]] static uint32_t effectiveHeight( const ItemDef& def, bool rotated ) noexcept {
		return rotated ? static_cast<uint32_t>( def.width ) : static_cast<uint32_t>( def.height );
	}

	[[nodiscard]] bool rectInBounds( uint32_t x, uint32_t y, uint32_t w, uint32_t h ) const noexcept {
		if ( x >= width_ || y >= height_ || w == 0u || h == 0u || w > width_ - x || h > height_ - y ) {
			return false;
		}
		return static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ) <= cells_.size();
	}

	void markCells( uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t value ) noexcept {
		if ( !rectInBounds( x, y, w, h ) ) {
			return;
		}
		for ( uint32_t row = y; row < y + h; ++row ) {
			const uint32_t rowOffset = row * width_;
			for ( uint32_t col = x; col < x + w; ++col ) {
				cells_[rowOffset + col] = value;
			}
		}
	}

	[[nodiscard]] bool cellsFree( uint32_t x, uint32_t y, uint32_t w, uint32_t h ) const noexcept {
		if ( !rectInBounds( x, y, w, h ) ) {
			return false;
		}
		for ( uint32_t row = y; row < y + h; ++row ) {
			const uint32_t rowOffset = row * width_;
			for ( uint32_t col = x; col < x + w; ++col ) {
				if ( cells_[rowOffset + col] != kEmptyGridCell ) {
					return false;
				}
			}
		}
		return true;
	}

	void recomputeWeight( const ItemCatalog& catalog ) noexcept {
		double sum = 0.0;
		for ( const auto& inst : items_ ) {
			if ( !inst.alive ) {
				continue;
			}
			if ( const ItemDef* def = catalog.findItem( inst.itemDefId ) ) {
				sum += static_cast<double>( def->unitWeightKg ) * static_cast<double>( inst.quantity );
			}
		}
		totalWeightKg_ = static_cast<float>( finiteDoubleOr( sum, 0.0 ) );
	}

	[[nodiscard]] uint32_t findSlotByInstanceId( uint32_t instanceId ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( items_.size() ); ++i ) {
			if ( items_[i].alive && items_[i].instanceId == instanceId ) {
				return i;
			}
		}
		return kInvalidId;
	}

	[[nodiscard]] uint32_t findFreeItemSlot() const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( items_.size() ); ++i ) {
			if ( !items_[i].alive ) {
				return i;
			}
		}
		return kInvalidId;
	}

public:
	void configure( const InventoryConfig& cfg, uint32_t gridWidth = 0u, uint32_t gridHeight = 0u ) {
		cfg_ = cfg;
		width_ = ( gridWidth > 0u ) ? std::min( gridWidth, cfg_.maxGridWidth ) : cfg_.defaultGridWidth;
		height_ = ( gridHeight > 0u ) ? std::min( gridHeight, cfg_.maxGridHeight ) : cfg_.defaultGridHeight;
		totalWeightKg_ = 0.0f;
		nextInstanceId_ = 1u;
		inTransaction_ = false;

		const size_t cellCount = static_cast<size_t>( width_ ) * static_cast<size_t>( height_ );
		cells_.assign( cellCount, kEmptyGridCell );
		items_.assign( cfg_.maxItemsPerContainer, InventoryItemInstance{} );
		equippedSlots_.assign( cfg_.maxEquipmentSlots, kEmptyGridCell );

		rollbackCells_.assign( cellCount, kEmptyGridCell );
		rollbackItems_.assign( cfg_.maxItemsPerContainer, InventoryItemInstance{} );
		rollbackEquipped_.assign( cfg_.maxEquipmentSlots, kEmptyGridCell );
	}

	void beginTransaction() noexcept {
		std::copy( cells_.begin(), cells_.end(), rollbackCells_.begin() );
		std::copy( items_.begin(), items_.end(), rollbackItems_.begin() );
		std::copy( equippedSlots_.begin(), equippedSlots_.end(), rollbackEquipped_.begin() );
		rollbackTotalWeightKg_ = totalWeightKg_;
		rollbackNextInstanceId_ = nextInstanceId_;
		inTransaction_ = true;
	}

	void commitTransaction() noexcept { inTransaction_ = false; }

	void rollbackTransaction() noexcept {
		if ( !inTransaction_ ) {
			return;
		}
		std::copy( rollbackCells_.begin(), rollbackCells_.end(), cells_.begin() );
		std::copy( rollbackItems_.begin(), rollbackItems_.end(), items_.begin() );
		std::copy( rollbackEquipped_.begin(), rollbackEquipped_.end(), equippedSlots_.begin() );
		totalWeightKg_ = rollbackTotalWeightKg_;
		nextInstanceId_ = rollbackNextInstanceId_;
		inTransaction_ = false;
	}

	[[nodiscard]] uint32_t gridWidth() const noexcept { return width_; }
	[[nodiscard]] uint32_t gridHeight() const noexcept { return height_; }
	[[nodiscard]] float totalWeightKg() const noexcept { return totalWeightKg_; }
	[[nodiscard]] float maxWeightKg() const noexcept { return cfg_.maxWeightKg; }

	[[nodiscard]] float encumbranceRatio() const noexcept {
		if ( cfg_.maxWeightKg <= 0.0f ) {
			return 0.0f;
		}
		return finiteFloatOr( totalWeightKg_ / cfg_.maxWeightKg, 0.0f );
	}

	[[nodiscard]] bool isOverEncumbered() const noexcept {
		return encumbranceRatio() > cfg_.encumbranceSlowRatio;
	}

	[[nodiscard]] float movementSpeedMultiplier() const noexcept {
		const float r = encumbranceRatio();
		if ( r <= cfg_.encumbranceSlowRatio ) {
			return 1.0f;
		}
		const float span = std::max( 1e-4f, 1.0f - cfg_.encumbranceSlowRatio );
		const float t = std::clamp( ( r - cfg_.encumbranceSlowRatio ) / span, 0.0f, 1.0f );
		return std::clamp( 1.0f - 0.75f * t, 0.25f, 1.0f );
	}

	[[nodiscard]] uint32_t countOfItem( uint32_t itemDefId ) const noexcept {
		uint32_t total = 0u;
		for ( const auto& inst : items_ ) {
			if ( inst.alive && inst.itemDefId == itemDefId ) {
				total += inst.quantity;
			}
		}
		return total;
	}

	[[nodiscard]] uint32_t activeInstanceCount() const noexcept {
		uint32_t n = 0u;
		for ( const auto& inst : items_ ) {
			if ( inst.alive ) {
				++n;
			}
		}
		return n;
	}

	[[nodiscard]] const InventoryItemInstance* findInstance( uint32_t instanceId ) const noexcept {
		const uint32_t idx = findSlotByInstanceId( instanceId );
		return idx != kInvalidId ? &items_[idx] : nullptr;
	}

	[[nodiscard]] uint32_t cellOccupantInstanceId( uint32_t x, uint32_t y ) const noexcept {
		if ( x >= width_ || y >= height_ ) {
			return kEmptyGridCell;
		}
		const uint32_t slotIdx = cells_[y * width_ + x];
		if ( slotIdx == kEmptyGridCell || slotIdx >= items_.size() || !items_[slotIdx].alive ) {
			return kEmptyGridCell;
		}
		return items_[slotIdx].instanceId;
	}

	[[nodiscard]] InventoryError canPlaceAt( const ItemCatalog& catalog, uint32_t itemDefId, uint32_t x,
											 uint32_t y, bool rotated, uint32_t quantity ) const noexcept {
		const ItemDef* def = catalog.findItem( itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}
		if ( quantity == 0u ) {
			return InventoryError::InvalidQuantity;
		}
		if ( quantity > def->maxStack ) {
			return InventoryError::StackOverflow;
		}
		if ( rotated && !def->rotatable ) {
			return InventoryError::RotationDisallowed;
		}
		const uint32_t w = effectiveWidth( *def, rotated );
		const uint32_t h = effectiveHeight( *def, rotated );
		if ( !rectInBounds( x, y, w, h ) ) {
			return InventoryError::OutOfBounds;
		}
		if ( !cellsFree( x, y, w, h ) ) {
			return InventoryError::CellOccupied;
		}
		const float addedWeight = def->unitWeightKg * static_cast<float>( quantity );
		if ( totalWeightKg_ + addedWeight > cfg_.maxWeightKg + 1e-4f ) {
			return InventoryError::ExceedsWeightLimit;
		}
		return InventoryError::None;
	}

	InventoryError placeAt( const ItemCatalog& catalog, uint32_t itemDefId, uint32_t x, uint32_t y,
							bool rotated, uint32_t quantity, float quality,
							uint32_t* outInstanceId = nullptr ) noexcept {
		const InventoryError check = canPlaceAt( catalog, itemDefId, x, y, rotated, quantity );
		if ( check != InventoryError::None ) {
			return check;
		}
		const uint32_t slotIdx = findFreeItemSlot();
		if ( slotIdx == kInvalidId ) {
			return InventoryError::ContainerFull;
		}
		const ItemDef* def = catalog.findItem( itemDefId );
		const uint32_t w = effectiveWidth( *def, rotated );
		const uint32_t h = effectiveHeight( *def, rotated );

		InventoryItemInstance& inst = items_[slotIdx];
		inst = InventoryItemInstance{};
		inst.instanceId = nextInstanceId_++;
		inst.itemDefId = itemDefId;
		inst.quantity = quantity;
		inst.gridX = static_cast<uint16_t>( x );
		inst.gridY = static_cast<uint16_t>( y );
		inst.rotated = rotated;
		inst.equipped = false;
		inst.equippedSlot = 0xFFFFu;
		inst.quality =
			std::clamp( finiteFloatOr( quality, def->baseQuality ), cfg_.qualityMin, cfg_.qualityMax );
		inst.alive = true;

		markCells( x, y, w, h, slotIdx );
		recomputeWeight( catalog );
		if ( outInstanceId ) {
			*outInstanceId = inst.instanceId;
		}
		return InventoryError::None;
	}

	// Atomically stacks into existing stacks then packs remaining units with optional rotation.
	InventoryError autoInsert( const ItemCatalog& catalog, uint32_t itemDefId, uint32_t quantity, float quality,
							   uint32_t* outFirstInstanceId = nullptr ) noexcept {
		const ItemDef* def = catalog.findItem( itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}
		if ( quantity == 0u ) {
			return InventoryError::InvalidQuantity;
		}
		const float clampedQuality =
			std::clamp( finiteFloatOr( quality, def->baseQuality ), cfg_.qualityMin, cfg_.qualityMax );
		const float totalAddedWeight = def->unitWeightKg * static_cast<float>( quantity );
		if ( totalWeightKg_ + totalAddedWeight > cfg_.maxWeightKg + 1e-4f ) {
			return InventoryError::ExceedsWeightLimit;
		}

		const bool ownsTx = !inTransaction_;
		if ( ownsTx ) {
			beginTransaction();
		}

		uint32_t remaining = quantity;
		uint32_t firstId = kInvalidId;

		if ( def->maxStack > 1u ) {
			for ( auto& inst : items_ ) {
				if ( remaining == 0u ) {
					break;
				}
				if ( !inst.alive || inst.equipped || inst.itemDefId != itemDefId ||
					 inst.quantity >= def->maxStack ) {
					continue;
				}
				const uint32_t space = def->maxStack - inst.quantity;
				const uint32_t add = std::min( remaining, space );
				const double blended =
					( static_cast<double>( inst.quality ) * static_cast<double>( inst.quantity ) +
					  static_cast<double>( clampedQuality ) * static_cast<double>( add ) ) /
					static_cast<double>( inst.quantity + add );
				inst.quality = std::clamp( static_cast<float>( blended ), cfg_.qualityMin, cfg_.qualityMax );
				inst.quantity += add;
				remaining -= add;
				if ( firstId == kInvalidId ) {
					firstId = inst.instanceId;
				}
			}
			recomputeWeight( catalog );
		}

		while ( remaining > 0u ) {
			const uint32_t chunk = std::min( remaining, def->maxStack );
			bool placed = false;
			const uint32_t rotAttempts = def->rotatable ? 2u : 1u;
			for ( uint32_t r = 0u; r < rotAttempts && !placed; ++r ) {
				const bool rot = ( r == 1u );
				const uint32_t w = effectiveWidth( *def, rot );
				const uint32_t h = effectiveHeight( *def, rot );
				if ( w == 0u || h == 0u || w > width_ || h > height_ ) {
					continue;
				}
				for ( uint32_t y = 0u; y <= height_ - h && !placed; ++y ) {
					for ( uint32_t x = 0u; x <= width_ - w && !placed; ++x ) {
						if ( cellsFree( x, y, w, h ) ) {
							uint32_t createdId = kInvalidId;
							const InventoryError err =
								placeAt( catalog, itemDefId, x, y, rot, chunk, clampedQuality, &createdId );
							if ( err == InventoryError::None ) {
								if ( firstId == kInvalidId ) {
									firstId = createdId;
								}
								placed = true;
							}
						}
					}
				}
			}
			if ( !placed ) {
				if ( ownsTx ) {
					rollbackTransaction();
				}
				return InventoryError::CellOccupied;
			}
			remaining -= chunk;
		}

		if ( ownsTx ) {
			commitTransaction();
		}
		if ( outFirstInstanceId ) {
			*outFirstInstanceId = firstId;
		}
		return InventoryError::None;
	}

	InventoryError moveItem( const ItemCatalog& catalog, uint32_t instanceId, uint32_t newX, uint32_t newY,
							 bool newRotated ) noexcept {
		const uint32_t slotIdx = findSlotByInstanceId( instanceId );
		if ( slotIdx == kInvalidId || items_[slotIdx].equipped ) {
			return InventoryError::InvalidInstance;
		}
		const ItemDef* def = catalog.findItem( items_[slotIdx].itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}
		if ( newRotated && !def->rotatable ) {
			return InventoryError::RotationDisallowed;
		}
		const uint32_t oldX = items_[slotIdx].gridX;
		const uint32_t oldY = items_[slotIdx].gridY;
		const uint32_t oldW = effectiveWidth( *def, items_[slotIdx].rotated );
		const uint32_t oldH = effectiveHeight( *def, items_[slotIdx].rotated );
		const uint32_t newW = effectiveWidth( *def, newRotated );
		const uint32_t newH = effectiveHeight( *def, newRotated );

		if ( !rectInBounds( newX, newY, newW, newH ) ) {
			return InventoryError::OutOfBounds;
		}

		markCells( oldX, oldY, oldW, oldH, kEmptyGridCell );
		if ( !cellsFree( newX, newY, newW, newH ) ) {
			markCells( oldX, oldY, oldW, oldH, slotIdx );
			return InventoryError::CellOccupied;
		}

		items_[slotIdx].gridX = static_cast<uint16_t>( newX );
		items_[slotIdx].gridY = static_cast<uint16_t>( newY );
		items_[slotIdx].rotated = newRotated;
		markCells( newX, newY, newW, newH, slotIdx );
		return InventoryError::None;
	}

	InventoryError rotateItemInPlace( const ItemCatalog& catalog, uint32_t instanceId ) noexcept {
		const uint32_t slotIdx = findSlotByInstanceId( instanceId );
		if ( slotIdx == kInvalidId || items_[slotIdx].equipped ) {
			return InventoryError::InvalidInstance;
		}
		return moveItem( catalog, instanceId, items_[slotIdx].gridX, items_[slotIdx].gridY,
						 !items_[slotIdx].rotated );
	}

	InventoryError equipItem( const ItemCatalog& catalog, uint32_t instanceId, uint32_t equipSlot ) noexcept {
		if ( equipSlot >= cfg_.maxEquipmentSlots || equipSlot >= 32u ) {
			return InventoryError::InvalidEquipSlot;
		}
		if ( equippedSlots_[equipSlot] != kEmptyGridCell ) {
			return InventoryError::EquipSlotOccupied;
		}
		const uint32_t slotIdx = findSlotByInstanceId( instanceId );
		if ( slotIdx == kInvalidId || items_[slotIdx].equipped ) {
			return InventoryError::InvalidInstance;
		}
		const ItemDef* def = catalog.findItem( items_[slotIdx].itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}
		if ( ( def->equipSlotMask & ( 1u << equipSlot ) ) == 0u ) {
			return InventoryError::IncompatibleEquipSlot;
		}

		const uint32_t w = effectiveWidth( *def, items_[slotIdx].rotated );
		const uint32_t h = effectiveHeight( *def, items_[slotIdx].rotated );
		markCells( items_[slotIdx].gridX, items_[slotIdx].gridY, w, h, kEmptyGridCell );

		items_[slotIdx].equipped = true;
		items_[slotIdx].equippedSlot = static_cast<uint16_t>( equipSlot );
		equippedSlots_[equipSlot] = slotIdx;
		return InventoryError::None;
	}

	InventoryError unequipItem( const ItemCatalog& catalog, uint32_t equipSlot ) noexcept {
		if ( equipSlot >= cfg_.maxEquipmentSlots ) {
			return InventoryError::InvalidEquipSlot;
		}
		const uint32_t slotIdx = equippedSlots_[equipSlot];
		if ( slotIdx == kEmptyGridCell || slotIdx >= items_.size() || !items_[slotIdx].alive ) {
			return InventoryError::EquipSlotEmpty;
		}
		const ItemDef* def = catalog.findItem( items_[slotIdx].itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}
		const uint32_t rotAttempts = def->rotatable ? 2u : 1u;
		for ( uint32_t r = 0u; r < rotAttempts; ++r ) {
			const bool rot = ( r == 1u );
			const uint32_t w = effectiveWidth( *def, rot );
			const uint32_t h = effectiveHeight( *def, rot );
			if ( w == 0u || h == 0u || w > width_ || h > height_ ) {
				continue;
			}
			for ( uint32_t y = 0u; y <= height_ - h; ++y ) {
				for ( uint32_t x = 0u; x <= width_ - w; ++x ) {
					if ( cellsFree( x, y, w, h ) ) {
						items_[slotIdx].equipped = false;
						items_[slotIdx].equippedSlot = 0xFFFFu;
						items_[slotIdx].gridX = static_cast<uint16_t>( x );
						items_[slotIdx].gridY = static_cast<uint16_t>( y );
						items_[slotIdx].rotated = rot;
						equippedSlots_[equipSlot] = kEmptyGridCell;
						markCells( x, y, w, h, slotIdx );
						return InventoryError::None;
					}
				}
			}
		}
		return InventoryError::CellOccupied;
	}

	[[nodiscard]] uint32_t equippedInstanceId( uint32_t equipSlot ) const noexcept {
		if ( equipSlot >= cfg_.maxEquipmentSlots ) {
			return kInvalidId;
		}
		const uint32_t slotIdx = equippedSlots_[equipSlot];
		if ( slotIdx == kEmptyGridCell || slotIdx >= items_.size() || !items_[slotIdx].alive ) {
			return kInvalidId;
		}
		return items_[slotIdx].instanceId;
	}

	// Deterministically consumes units in ascending instanceId order; returns weighted average consumed
	// quality.
	InventoryError consumeByDef( const ItemCatalog& catalog, uint32_t itemDefId, uint32_t quantity,
								 float* outAvgQuality = nullptr ) noexcept {
		if ( quantity == 0u ) {
			return InventoryError::InvalidQuantity;
		}
		if ( countOfItem( itemDefId ) < quantity ) {
			return InventoryError::InsufficientQuantity;
		}
		const ItemDef* def = catalog.findItem( itemDefId );
		if ( !def ) {
			return InventoryError::InvalidItemDef;
		}

		uint32_t remaining = quantity;
		double qualitySum = 0.0;

		while ( remaining > 0u ) {
			uint32_t bestIdx = kInvalidId;
			uint32_t bestInstanceId = std::numeric_limits<uint32_t>::max();
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( items_.size() ); ++i ) {
				if ( items_[i].alive && items_[i].itemDefId == itemDefId &&
					 items_[i].instanceId < bestInstanceId ) {
					bestInstanceId = items_[i].instanceId;
					bestIdx = i;
				}
			}
			if ( bestIdx == kInvalidId ) {
				break;
			}
			InventoryItemInstance& inst = items_[bestIdx];
			const uint32_t take = std::min( remaining, inst.quantity );
			qualitySum += static_cast<double>( inst.quality ) * static_cast<double>( take );
			inst.quantity -= take;
			remaining -= take;
			if ( inst.quantity == 0u ) {
				if ( inst.equipped && inst.equippedSlot < cfg_.maxEquipmentSlots ) {
					equippedSlots_[inst.equippedSlot] = kEmptyGridCell;
				} else {
					const uint32_t w = effectiveWidth( *def, inst.rotated );
					const uint32_t h = effectiveHeight( *def, inst.rotated );
					markCells( inst.gridX, inst.gridY, w, h, kEmptyGridCell );
				}
				inst = InventoryItemInstance{};
			}
		}

		recomputeWeight( catalog );
		if ( outAvgQuality ) {
			*outAvgQuality = static_cast<float>( qualitySum / static_cast<double>( quantity ) );
		}
		return InventoryError::None;
	}

	// Stable state fingerprint for verifying byte-exact atomic rollback.
	[[nodiscard]] uint64_t stateFingerprint() const noexcept {
		uint64_t h = kFnv1aOffsetBasis;
		auto mixU32 = [&]( uint32_t v ) {
			h ^= static_cast<uint64_t>( v );
			h *= kFnv1aPrime;
		};
		mixU32( width_ );
		mixU32( height_ );
		mixU32( nextInstanceId_ );
		for ( uint32_t c : cells_ ) {
			mixU32( c );
		}
		for ( uint32_t eq : equippedSlots_ ) {
			mixU32( eq );
		}
		for ( const auto& inst : items_ ) {
			mixU32( inst.alive ? 1u : 0u );
			if ( inst.alive ) {
				mixU32( inst.instanceId );
				mixU32( inst.itemDefId );
				mixU32( inst.quantity );
				mixU32( inst.gridX );
				mixU32( inst.gridY );
				mixU32( inst.rotated ? 1u : 0u );
				mixU32( inst.equipped ? 1u : 0u );
				uint32_t qBits = 0u;
				std::memcpy( &qBits, &inst.quality, sizeof( uint32_t ) );
				mixU32( qBits );
			}
		}
		return h;
	}
};

class CraftingSystem {
	InventoryConfig cfg_{};
	std::vector<CraftingRecipeDef> recipes_{};

public:
	void configure( const InventoryConfig& cfg ) {
		cfg_ = cfg;
		recipes_.clear();
	}

	bool registerRecipe( const CraftingRecipeDef& recipe ) {
		if ( recipe.recipeId == kInvalidId || recipe.ingredientCount > kMaxRecipeIngredients ||
			 recipe.outputCount == 0u || recipe.outputCount > kMaxRecipeOutputs ) {
			return false;
		}
		for ( auto& r : recipes_ ) {
			if ( r.recipeId == recipe.recipeId ) {
				r = recipe;
				return true;
			}
		}
		recipes_.push_back( recipe );
		return true;
	}

	[[nodiscard]] const CraftingRecipeDef* findRecipe( uint32_t recipeId ) const noexcept {
		for ( const auto& r : recipes_ ) {
			if ( r.recipeId == recipeId ) {
				return &r;
			}
		}
		return nullptr;
	}

	// Executes recipe transactionally; rolls back all consumed ingredients if any output fails to place.
	CraftResult craft( SpatialInventory& inventory, const ItemCatalog& catalog, uint32_t recipeId,
					   uint64_t activeWorkstationTags, float crafterSkill01 = 0.0f ) const noexcept {
		CraftResult res{};
		const CraftingRecipeDef* recipe = findRecipe( recipeId );
		if ( !recipe ) {
			res.error = CraftError::RecipeNotFound;
			return res;
		}
		if ( ( activeWorkstationTags & recipe->requiredWorkstationTags ) != recipe->requiredWorkstationTags ) {
			res.error = CraftError::MissingWorkstation;
			return res;
		}

		for ( uint32_t i = 0u; i < recipe->ingredientCount; ++i ) {
			const auto& ing = recipe->ingredients[i];
			if ( inventory.countOfItem( ing.itemDefId ) < ing.quantity ) {
				res.error = CraftError::MissingIngredients;
				return res;
			}
		}

		inventory.beginTransaction();

		double weightedQualitySum = 0.0;
		double totalQualityWeight = 0.0;
		for ( uint32_t i = 0u; i < recipe->ingredientCount; ++i ) {
			const auto& ing = recipe->ingredients[i];
			float avgQ = 0.0f;
			const InventoryError err = inventory.consumeByDef( catalog, ing.itemDefId, ing.quantity, &avgQ );
			if ( err != InventoryError::None ) {
				inventory.rollbackTransaction();
				res.error = CraftError::MissingIngredients;
				res.rolledBack = true;
				return res;
			}
			const double w = std::max( 0.0, static_cast<double>( finiteFloatOr( ing.qualityWeight, 1.0f ) ) ) *
							 static_cast<double>( ing.quantity );
			weightedQualitySum += static_cast<double>( avgQ ) * w;
			totalQualityWeight += w;
		}

		const float safeSkill = std::clamp( finiteFloatOr( crafterSkill01, 0.0f ), 0.0f, 1.0f );
		const float baseInherited = ( totalQualityWeight > 0.0 )
										? static_cast<float>( weightedQualitySum / totalQualityWeight )
										: cfg_.qualityMin;
		const float inheritedQuality =
			std::clamp( baseInherited + finiteFloatOr( recipe->skillQualityBonus, 0.0f ) * safeSkill,
						cfg_.qualityMin, cfg_.qualityMax );

		uint32_t createdCount = 0u;
		for ( uint32_t o = 0u; o < recipe->outputCount; ++o ) {
			const auto& out = recipe->outputs[o];
			const ItemDef* outDef = catalog.findItem( out.itemDefId );
			if ( !outDef ) {
				inventory.rollbackTransaction();
				res.error = CraftError::OutputFailedRolledBack;
				res.rolledBack = true;
				return res;
			}
			const float q = out.inheritQuality ? inheritedQuality : outDef->baseQuality;
			const InventoryError insErr = inventory.autoInsert( catalog, out.itemDefId, out.quantity, q );
			if ( insErr != InventoryError::None ) {
				inventory.rollbackTransaction();
				res.error = CraftError::OutputFailedRolledBack;
				res.rolledBack = true;
				return res;
			}
			createdCount += out.quantity;
		}

		inventory.commitTransaction();
		res.error = CraftError::None;
		res.outputQuality = inheritedQuality;
		res.outputsCreated = createdCount;
		res.rolledBack = false;
		return res;
	}
};

// ============================================================================
// 3. Branching Narrative, Dialogue, Quest DAG & Faction Reputation Matrix
// ============================================================================

class WorldBlackboard {
	struct Entry {
		uint64_t keyHash = 0ull;
		bool hasBool = false;
		bool boolValue = false;
		bool hasInt = false;
		int64_t intValue = 0;
		bool occupied = false;
	};

	uint32_t maxEntries_ = 256u;
	std::vector<Entry> entries_{};

	[[nodiscard]] uint32_t findOrAlloc( uint64_t keyHash ) noexcept {
		uint32_t freeIdx = kInvalidId;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( entries_.size() ); ++i ) {
			if ( entries_[i].occupied ) {
				if ( entries_[i].keyHash == keyHash ) {
					return i;
				}
			} else if ( freeIdx == kInvalidId ) {
				freeIdx = i;
			}
		}
		if ( freeIdx != kInvalidId ) {
			entries_[freeIdx] = Entry{};
			entries_[freeIdx].keyHash = keyHash;
			entries_[freeIdx].occupied = true;
		}
		return freeIdx;
	}

	[[nodiscard]] uint32_t findIndex( uint64_t keyHash ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( entries_.size() ); ++i ) {
			if ( entries_[i].occupied && entries_[i].keyHash == keyHash ) {
				return i;
			}
		}
		return kInvalidId;
	}

public:
	void configure( uint32_t maxEntries ) {
		maxEntries_ = std::max( 1u, maxEntries );
		entries_.assign( maxEntries_, Entry{} );
	}

	bool setFlag( uint64_t keyHash, bool val ) noexcept {
		const uint32_t idx = findOrAlloc( keyHash );
		if ( idx == kInvalidId ) {
			return false;
		}
		entries_[idx].hasBool = true;
		entries_[idx].boolValue = val;
		return true;
	}

	bool setFlag( std::string_view key, bool val ) noexcept { return setFlag( fnv1aHash64( key ), val ); }

	[[nodiscard]] bool getFlag( uint64_t keyHash, bool defaultVal = false ) const noexcept {
		const uint32_t idx = findIndex( keyHash );
		if ( idx == kInvalidId || !entries_[idx].hasBool ) {
			return defaultVal;
		}
		return entries_[idx].boolValue;
	}

	[[nodiscard]] bool getFlag( std::string_view key, bool defaultVal = false ) const noexcept {
		return getFlag( fnv1aHash64( key ), defaultVal );
	}

	bool setInt( uint64_t keyHash, int64_t val ) noexcept {
		const uint32_t idx = findOrAlloc( keyHash );
		if ( idx == kInvalidId ) {
			return false;
		}
		entries_[idx].hasInt = true;
		entries_[idx].intValue = val;
		return true;
	}

	bool setInt( std::string_view key, int64_t val ) noexcept { return setInt( fnv1aHash64( key ), val ); }

	bool addInt( uint64_t keyHash, int64_t delta ) noexcept {
		const int64_t cur = getInt( keyHash, 0 );
		return setInt( keyHash, cur + delta );
	}

	[[nodiscard]] int64_t getInt( uint64_t keyHash, int64_t defaultVal = 0 ) const noexcept {
		const uint32_t idx = findIndex( keyHash );
		if ( idx == kInvalidId || !entries_[idx].hasInt ) {
			return defaultVal;
		}
		return entries_[idx].intValue;
	}

	[[nodiscard]] int64_t getInt( std::string_view key, int64_t defaultVal = 0 ) const noexcept {
		return getInt( fnv1aHash64( key ), defaultVal );
	}
};

class FactionSystem {
	NarrativeConfig cfg_{};
	uint32_t factionCount_ = 0u;
	std::vector<int32_t> reputations_{};
	std::vector<float> relationMatrix_{};

public:
	void configure( const NarrativeConfig& cfg ) {
		cfg_ = cfg;
		factionCount_ = cfg_.maxFactions;
		reputations_.assign( factionCount_, 0 );
		relationMatrix_.assign( static_cast<size_t>( factionCount_ ) * static_cast<size_t>( factionCount_ ),
								0.0f );
		for ( uint32_t i = 0u; i < factionCount_; ++i ) {
			relationMatrix_[static_cast<size_t>( i ) * factionCount_ + i] = 1.0f;
		}
	}

	[[nodiscard]] uint32_t maxFactions() const noexcept { return factionCount_; }

	void setRelation( uint32_t factionA, uint32_t factionB, float affinityMinus1To1,
					  bool symmetric = true ) noexcept {
		if ( factionA >= factionCount_ || factionB >= factionCount_ || factionA == factionB ) {
			return;
		}
		const float clamped = std::clamp( finiteFloatOr( affinityMinus1To1, 0.0f ), -1.0f, 1.0f );
		relationMatrix_[static_cast<size_t>( factionA ) * factionCount_ + factionB] = clamped;
		if ( symmetric ) {
			relationMatrix_[static_cast<size_t>( factionB ) * factionCount_ + factionA] = clamped;
		}
	}

	[[nodiscard]] float relation( uint32_t factionA, uint32_t factionB ) const noexcept {
		if ( factionA >= factionCount_ || factionB >= factionCount_ ) {
			return 0.0f;
		}
		return relationMatrix_[static_cast<size_t>( factionA ) * factionCount_ + factionB];
	}

	void setReputation( uint32_t factionId, int32_t value ) noexcept {
		if ( factionId >= factionCount_ ) {
			return;
		}
		reputations_[factionId] = std::clamp( value, cfg_.factionRepMin, cfg_.factionRepMax );
	}

	[[nodiscard]] int32_t reputation( uint32_t factionId ) const noexcept {
		return ( factionId < factionCount_ ) ? reputations_[factionId] : 0;
	}

	// Modifies factionId reputation and applies single-hop sympathy/hostility spillover across related
	// factions.
	void modifyReputation( uint32_t factionId, int32_t delta, bool enableSpillover = true ) noexcept {
		if ( factionId >= factionCount_ || delta == 0 ) {
			return;
		}
		const int64_t nextPrimary = std::clamp<int64_t>( static_cast<int64_t>( reputations_[factionId] ) +
															 static_cast<int64_t>( delta ),
														 cfg_.factionRepMin, cfg_.factionRepMax );
		reputations_[factionId] = static_cast<int32_t>( nextPrimary );

		if ( !enableSpillover || cfg_.factionSpilloverDamping <= 0.0f ) {
			return;
		}
		for ( uint32_t other = 0u; other < factionCount_; ++other ) {
			if ( other == factionId ) {
				continue;
			}
			const float rel = relationMatrix_[static_cast<size_t>( factionId ) * factionCount_ + other];
			if ( std::fabs( rel ) <= 1e-6f ) {
				continue;
			}
			const int64_t spill =
				static_cast<int64_t>( std::llround( static_cast<double>( delta ) * static_cast<double>( rel ) *
													static_cast<double>( cfg_.factionSpilloverDamping ) ) );
			if ( spill != 0 ) {
				const int64_t nextOther =
					std::clamp<int64_t>( static_cast<int64_t>( reputations_[other] ) + spill,
										 cfg_.factionRepMin, cfg_.factionRepMax );
				reputations_[other] = static_cast<int32_t>( nextOther );
			}
		}
	}

	[[nodiscard]] FactionStanding standing( uint32_t factionId ) const noexcept {
		const int32_t rep = reputation( factionId );
		const double negSpan = std::max( 1.0, -static_cast<double>( cfg_.factionRepMin ) );
		const double posSpan = std::max( 1.0, static_cast<double>( cfg_.factionRepMax ) );
		if ( rep <= static_cast<int32_t>( -0.5 * negSpan ) ) {
			return FactionStanding::Hostile;
		}
		if ( rep <= static_cast<int32_t>( -0.1 * negSpan ) ) {
			return FactionStanding::Unfriendly;
		}
		if ( rep >= static_cast<int32_t>( 0.5 * posSpan ) ) {
			return FactionStanding::Allied;
		}
		if ( rep >= static_cast<int32_t>( 0.1 * posSpan ) ) {
			return FactionStanding::Friendly;
		}
		return FactionStanding::Neutral;
	}
};

class QuestSystem;

struct WorldPredicateContext {
	const WorldBlackboard* blackboard = nullptr;
	const FactionSystem* factions = nullptr;
	const SpatialInventory* inventory = nullptr;
	const QuestSystem* quests = nullptr;
};

struct WorldMutationContext {
	WorldBlackboard* blackboard = nullptr;
	FactionSystem* factions = nullptr;
	SpatialInventory* inventory = nullptr;
	const ItemCatalog* itemCatalog = nullptr;
	QuestSystem* quests = nullptr;

	[[nodiscard]] WorldPredicateContext asReadOnly() const noexcept {
		return WorldPredicateContext{ blackboard, factions, inventory, quests };
	}
};

class QuestSystem {
public:
	struct QuestRuntime {
		QuestDef def{};
		QuestStatus status = QuestStatus::Locked;
		uint32_t activeStage = 0u;
		std::array<int32_t, kMaxQuestObjectives> objectiveProgress{};
		std::array<bool, kMaxQuestObjectives> objectiveCompleted{};
		std::array<bool, kMaxQuestObjectives> objectiveFailed{};
		bool occupied = false;
	};

private:
	NarrativeConfig cfg_{};
	std::vector<QuestRuntime> quests_{};
	std::vector<uint8_t> scratchVisited_{};
	std::vector<uint32_t> scratchStack_{};

	[[nodiscard]] uint32_t findQuestIndex( uint32_t questId ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( quests_.size() ); ++i ) {
			if ( quests_[i].occupied && quests_[i].def.questId == questId ) {
				return i;
			}
		}
		return kInvalidId;
	}

	// Returns true if following prerequisite edges from startQuestId can reach targetQuestId.
	[[nodiscard]] bool reachesPrerequisite( uint32_t startQuestId, uint32_t targetQuestId ) noexcept {
		std::fill( scratchVisited_.begin(), scratchVisited_.end(), uint8_t{ 0u } );
		scratchStack_.clear();
		const uint32_t startIdx = findQuestIndex( startQuestId );
		if ( startIdx == kInvalidId ) {
			return false;
		}
		scratchStack_.push_back( startIdx );
		while ( !scratchStack_.empty() ) {
			const uint32_t idx = scratchStack_.back();
			scratchStack_.pop_back();
			if ( scratchVisited_[idx] != 0u ) {
				continue;
			}
			scratchVisited_[idx] = 1u;
			const auto& def = quests_[idx].def;
			const uint32_t prereqCount = std::min( def.prerequisiteCount, kMaxQuestPrerequisites );
			for ( uint32_t p = 0u; p < prereqCount; ++p ) {
				const uint32_t prereqId = def.prerequisiteQuestIds[p];
				if ( prereqId == targetQuestId ) {
					return true;
				}
				const uint32_t pIdx = findQuestIndex( prereqId );
				if ( pIdx != kInvalidId && scratchVisited_[pIdx] == 0u ) {
					scratchStack_.push_back( pIdx );
				}
			}
		}
		return false;
	}

public:
	void configure( const NarrativeConfig& cfg ) {
		cfg_ = cfg;
		quests_.assign( cfg_.maxQuests, QuestRuntime{} );
		scratchVisited_.assign( cfg_.maxQuests, 0u );
		scratchStack_.clear();
		scratchStack_.reserve( cfg_.maxQuests );
	}

	QuestError registerQuest( const QuestDef& def ) noexcept {
		if ( def.questId == kInvalidId || def.stageCount == 0u || def.stageCount > kMaxQuestStages ||
			 def.prerequisiteCount > kMaxQuestPrerequisites ||
			 def.unlockPredicateCount > kMaxDialogueConditions ||
			 def.objectiveCount > cfg_.maxObjectivesPerQuest || def.objectiveCount > kMaxQuestObjectives ||
			 def.onCompleteCount > kMaxDialogueEffects || def.onFailCount > kMaxDialogueEffects ) {
			return QuestError::QuestNotFound;
		}
		if ( findQuestIndex( def.questId ) != kInvalidId ) {
			return QuestError::DuplicateQuest;
		}

		// DAG cycle prevention: reject self-edges and cycles through existing prerequisite chains.
		for ( uint32_t p = 0u; p < def.prerequisiteCount; ++p ) {
			const uint32_t prereqId = def.prerequisiteQuestIds[p];
			if ( prereqId == def.questId || reachesPrerequisite( prereqId, def.questId ) ) {
				return QuestError::PrerequisiteCycle;
			}
		}

		for ( auto& slot : quests_ ) {
			if ( !slot.occupied ) {
				slot = QuestRuntime{};
				slot.def = def;
				slot.status = ( def.prerequisiteCount == 0u && def.unlockPredicateCount == 0u )
								  ? ( def.autoStartOnUnlock ? QuestStatus::Active : QuestStatus::Available )
								  : QuestStatus::Locked;
				slot.activeStage = 0u;
				slot.occupied = true;
				return QuestError::None;
			}
		}
		return QuestError::CapacityFull;
	}

	[[nodiscard]] const QuestRuntime* findQuest( uint32_t questId ) const noexcept {
		const uint32_t idx = findQuestIndex( questId );
		return idx != kInvalidId ? &quests_[idx] : nullptr;
	}

	[[nodiscard]] QuestStatus status( uint32_t questId ) const noexcept {
		const QuestRuntime* q = findQuest( questId );
		return q ? q->status : QuestStatus::Locked;
	}

	[[nodiscard]] uint32_t activeStage( uint32_t questId ) const noexcept {
		const QuestRuntime* q = findQuest( questId );
		return q ? q->activeStage : 0u;
	}

	QuestError startQuest( uint32_t questId ) noexcept {
		const uint32_t idx = findQuestIndex( questId );
		if ( idx == kInvalidId ) {
			return QuestError::QuestNotFound;
		}
		if ( quests_[idx].status != QuestStatus::Available ) {
			return QuestError::NotAvailable;
		}
		quests_[idx].status = QuestStatus::Active;
		return QuestError::None;
	}

	uint32_t evaluateUnlocks( const WorldPredicateContext& ctx ) noexcept;
	QuestError progressObjective( uint32_t questId, uint32_t objectiveId, int32_t delta,
								  WorldMutationContext& mutCtx ) noexcept;
	QuestError failQuest( uint32_t questId, WorldMutationContext& mutCtx ) noexcept;
};

[[nodiscard]] inline bool evaluateWorldPredicate( const WorldPredicate& pred,
												  const WorldPredicateContext& ctx ) noexcept {
	bool result = false;
	switch ( pred.kind ) {
		case PredicateKind::FlagEquals:
			result = ctx.blackboard && ( ctx.blackboard->getFlag( pred.keyHash, false ) == pred.expectedBool );
			break;
		case PredicateKind::IntAtLeast:
			result = ctx.blackboard && ( ctx.blackboard->getInt( pred.keyHash, 0 ) >= pred.threshold );
			break;
		case PredicateKind::IntAtMost:
			result = ctx.blackboard && ( ctx.blackboard->getInt( pred.keyHash, 0 ) <= pred.threshold );
			break;
		case PredicateKind::IntEquals:
			result = ctx.blackboard && ( ctx.blackboard->getInt( pred.keyHash, 0 ) == pred.threshold );
			break;
		case PredicateKind::FactionRepAtLeast:
			result = ctx.factions &&
					 ( static_cast<int64_t>( ctx.factions->reputation( pred.targetId ) ) >= pred.threshold );
			break;
		case PredicateKind::FactionRepAtMost:
			result = ctx.factions &&
					 ( static_cast<int64_t>( ctx.factions->reputation( pred.targetId ) ) <= pred.threshold );
			break;
		case PredicateKind::HasItemAtLeast:
			result = ctx.inventory &&
					 ( static_cast<int64_t>( ctx.inventory->countOfItem( pred.targetId ) ) >= pred.threshold );
			break;
		case PredicateKind::QuestStageAtLeast:
			result = ctx.quests &&
					 ( static_cast<int64_t>( ctx.quests->activeStage( pred.targetId ) ) >= pred.threshold );
			break;
		case PredicateKind::QuestCompleted:
			result = ctx.quests && ( ctx.quests->status( pred.targetId ) == QuestStatus::Completed );
			break;
	}
	return pred.negate ? !result : result;
}

inline void applyWorldMutation( const WorldMutation& mut, WorldMutationContext& ctx ) noexcept {
	switch ( mut.kind ) {
		case WorldMutationKind::SetFlag:
			if ( ctx.blackboard ) {
				(void)ctx.blackboard->setFlag( mut.keyHash, mut.boolValue );
			}
			break;
		case WorldMutationKind::SetInt:
			if ( ctx.blackboard ) {
				(void)ctx.blackboard->setInt( mut.keyHash, mut.amount );
			}
			break;
		case WorldMutationKind::AddInt:
			if ( ctx.blackboard ) {
				(void)ctx.blackboard->addInt( mut.keyHash, mut.amount );
			}
			break;
		case WorldMutationKind::AddFactionRep:
			if ( ctx.factions ) {
				ctx.factions->modifyReputation( mut.targetId, static_cast<int32_t>( mut.amount ), true );
			}
			break;
		case WorldMutationKind::GrantItem:
			if ( ctx.inventory && ctx.itemCatalog && mut.amount > 0 ) {
				(void)ctx.inventory->autoInsert( *ctx.itemCatalog, mut.targetId,
												 static_cast<uint32_t>( mut.amount ), mut.quality );
			}
			break;
		case WorldMutationKind::RemoveItem:
			if ( ctx.inventory && ctx.itemCatalog && mut.amount > 0 ) {
				(void)ctx.inventory->consumeByDef( *ctx.itemCatalog, mut.targetId,
												   static_cast<uint32_t>( mut.amount ) );
			}
			break;
		case WorldMutationKind::StartQuest:
			if ( ctx.quests ) {
				(void)ctx.quests->startQuest( mut.targetId );
			}
			break;
		case WorldMutationKind::AdvanceQuestObjective:
			if ( ctx.quests ) {
				(void)ctx.quests->progressObjective( mut.targetId, mut.secondaryId,
													 static_cast<int32_t>( mut.amount ), ctx );
			}
			break;
		case WorldMutationKind::FailQuest:
			if ( ctx.quests ) {
				(void)ctx.quests->failQuest( mut.targetId, ctx );
			}
			break;
	}
}

inline uint32_t QuestSystem::evaluateUnlocks( const WorldPredicateContext& ctx ) noexcept {
	uint32_t unlockedTotal = 0u;
	bool changed = true;
	uint32_t guard = 0u;
	const uint32_t maxIter = static_cast<uint32_t>( quests_.size() ) + 1u;

	while ( changed && guard < maxIter ) {
		changed = false;
		++guard;
		for ( auto& q : quests_ ) {
			if ( !q.occupied || q.status != QuestStatus::Locked ) {
				continue;
			}
			bool ready = true;
			const uint32_t prereqCount = std::min( q.def.prerequisiteCount, kMaxQuestPrerequisites );
			for ( uint32_t p = 0u; p < prereqCount; ++p ) {
				if ( status( q.def.prerequisiteQuestIds[p] ) != QuestStatus::Completed ) {
					ready = false;
					break;
				}
			}
			if ( ready ) {
				const uint32_t predCount = std::min( q.def.unlockPredicateCount, kMaxDialogueConditions );
				for ( uint32_t c = 0u; c < predCount; ++c ) {
					if ( !evaluateWorldPredicate( q.def.unlockPredicates[c], ctx ) ) {
						ready = false;
						break;
					}
				}
			}
			if ( ready ) {
				q.status = q.def.autoStartOnUnlock ? QuestStatus::Active : QuestStatus::Available;
				++unlockedTotal;
				changed = true;
			}
		}
	}
	return unlockedTotal;
}

inline QuestError QuestSystem::failQuest( uint32_t questId, WorldMutationContext& mutCtx ) noexcept {
	const uint32_t idx = findQuestIndex( questId );
	if ( idx == kInvalidId ) {
		return QuestError::QuestNotFound;
	}
	QuestRuntime& q = quests_[idx];
	if ( q.status != QuestStatus::Active ) {
		return QuestError::NotActive;
	}
	q.status = QuestStatus::Failed;
	const uint32_t failMutCount = std::min( q.def.onFailCount, kMaxDialogueEffects );
	for ( uint32_t m = 0u; m < failMutCount; ++m ) {
		applyWorldMutation( q.def.onFailMutations[m], mutCtx );
	}
	return QuestError::None;
}

inline QuestError QuestSystem::progressObjective( uint32_t questId, uint32_t objectiveId, int32_t delta,
												  WorldMutationContext& mutCtx ) noexcept {
	const uint32_t idx = findQuestIndex( questId );
	if ( idx == kInvalidId ) {
		return QuestError::QuestNotFound;
	}
	QuestRuntime& q = quests_[idx];
	if ( q.status != QuestStatus::Active ) {
		return QuestError::NotActive;
	}

	uint32_t objIdx = kInvalidId;
	const uint32_t objCount = std::min( q.def.objectiveCount, kMaxQuestObjectives );
	for ( uint32_t i = 0u; i < objCount; ++i ) {
		if ( q.def.objectives[i].objectiveId == objectiveId &&
			 q.def.objectives[i].stageIndex == q.activeStage ) {
			objIdx = i;
			break;
		}
	}
	if ( objIdx == kInvalidId ) {
		return QuestError::ObjectiveNotFound;
	}

	const QuestObjectiveDef& objDef = q.def.objectives[objIdx];
	const int64_t updated = std::max<int64_t>( 0, static_cast<int64_t>( q.objectiveProgress[objIdx] ) + delta );
	q.objectiveProgress[objIdx] =
		static_cast<int32_t>( std::min<int64_t>( updated, std::numeric_limits<int32_t>::max() ) );

	if ( q.objectiveProgress[objIdx] >= objDef.targetCount ) {
		if ( objDef.kind == ObjectiveKind::FailCondition ) {
			q.objectiveFailed[objIdx] = true;
			return failQuest( questId, mutCtx );
		}
		q.objectiveCompleted[objIdx] = true;
	}

	bool hasRequiredInStage = false;
	bool allRequiredDone = true;
	for ( uint32_t i = 0u; i < objCount; ++i ) {
		if ( q.def.objectives[i].stageIndex == q.activeStage &&
			 q.def.objectives[i].kind == ObjectiveKind::Required ) {
			hasRequiredInStage = true;
			if ( !q.objectiveCompleted[i] ) {
				allRequiredDone = false;
				break;
			}
		}
	}

	if ( hasRequiredInStage && allRequiredDone ) {
		++q.activeStage;
		if ( q.activeStage >= q.def.stageCount ) {
			q.status = QuestStatus::Completed;
			const uint32_t completeMutCount = std::min( q.def.onCompleteCount, kMaxDialogueEffects );
			for ( uint32_t m = 0u; m < completeMutCount; ++m ) {
				applyWorldMutation( q.def.onCompleteMutations[m], mutCtx );
			}
			(void)evaluateUnlocks( mutCtx.asReadOnly() );
		}
	}
	return QuestError::None;
}

class DialogueEngine {
	NarrativeConfig cfg_{};
	std::vector<DialogueNodeDef> nodes_{};

	[[nodiscard]] const DialogueNodeDef* findNode( uint32_t nodeId ) const noexcept {
		for ( const auto& n : nodes_ ) {
			if ( n.nodeId == nodeId ) {
				return &n;
			}
		}
		return nullptr;
	}

public:
	void configure( const NarrativeConfig& cfg ) {
		cfg_ = cfg;
		nodes_.clear();
		nodes_.reserve( cfg_.maxDialogueNodes );
	}

	bool registerNode( const DialogueNodeDef& node ) {
		if ( node.nodeId == kInvalidId || node.choiceCount > kMaxDialogueChoices ||
			 node.onEnterCount > kMaxDialogueEffects ) {
			return false;
		}
		for ( uint32_t c = 0u; c < node.choiceCount; ++c ) {
			const auto& choice = node.choices[c];
			if ( choice.conditionCount > kMaxDialogueConditions ||
				 choice.onSuccessCount > kMaxDialogueEffects || choice.onFailCount > kMaxDialogueEffects ) {
				return false;
			}
		}
		for ( auto& existing : nodes_ ) {
			if ( existing.nodeId == node.nodeId ) {
				existing = node;
				return true;
			}
		}
		if ( nodes_.size() >= cfg_.maxDialogueNodes ) {
			return false;
		}
		nodes_.push_back( node );
		return true;
	}

	[[nodiscard]] uint32_t getAvailableChoices( uint32_t nodeId, const WorldPredicateContext& ctx,
												std::span<uint32_t> outChoiceIds ) const noexcept {
		const DialogueNodeDef* node = findNode( nodeId );
		if ( !node ) {
			return 0u;
		}
		uint32_t written = 0u;
		const uint32_t choiceCount = std::min( node->choiceCount, kMaxDialogueChoices );
		for ( uint32_t c = 0u; c < choiceCount; ++c ) {
			const auto& choice = node->choices[c];
			bool allowed = true;
			const uint32_t condCount = std::min( choice.conditionCount, kMaxDialogueConditions );
			for ( uint32_t p = 0u; p < condCount; ++p ) {
				if ( !evaluateWorldPredicate( choice.conditions[p], ctx ) ) {
					allowed = false;
					break;
				}
			}
			if ( allowed ) {
				if ( written < static_cast<uint32_t>( outChoiceIds.size() ) ) {
					outChoiceIds[written] = choice.choiceId;
				}
				++written;
			}
		}
		return written;
	}

	DialogueStepResult selectChoice( uint32_t nodeId, uint32_t choiceId, WorldMutationContext& mutCtx,
									 DeterministicRng& rng ) const noexcept {
		DialogueStepResult res{};
		const DialogueNodeDef* node = findNode( nodeId );
		if ( !node ) {
			res.error = DialogueError::NodeNotFound;
			return res;
		}
		const DialogueChoiceDef* chosen = nullptr;
		const uint32_t choiceCount = std::min( node->choiceCount, kMaxDialogueChoices );
		for ( uint32_t c = 0u; c < choiceCount; ++c ) {
			if ( node->choices[c].choiceId == choiceId ) {
				chosen = &node->choices[c];
				break;
			}
		}
		if ( !chosen ) {
			res.error = DialogueError::ChoiceNotFound;
			return res;
		}

		const WorldPredicateContext readCtx = mutCtx.asReadOnly();
		const uint32_t condCount = std::min( chosen->conditionCount, kMaxDialogueConditions );
		for ( uint32_t p = 0u; p < condCount; ++p ) {
			if ( !evaluateWorldPredicate( chosen->conditions[p], readCtx ) ) {
				res.error = DialogueError::ConditionNotMet;
				return res;
			}
		}

		bool passed = true;
		if ( chosen->hasSkillCheck ) {
			res.skillCheckAttempted = true;
			const int64_t skillVal =
				mutCtx.blackboard ? mutCtx.blackboard->getInt( chosen->skillKeyHash, 0 ) : 0;
			res.skillRoll = rng.rollDie( cfg_.skillCheckDiceSides );
			const int64_t total = skillVal + static_cast<int64_t>( res.skillRoll );
			res.skillTotal = static_cast<int32_t>( std::clamp<int64_t>(
				total, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max() ) );
			passed = ( total >= static_cast<int64_t>( chosen->skillDifficulty ) );
		}
		res.skillCheckPassed = passed;

		if ( passed ) {
			const uint32_t successCount = std::min( chosen->onSuccessCount, kMaxDialogueEffects );
			for ( uint32_t m = 0u; m < successCount; ++m ) {
				applyWorldMutation( chosen->onSuccessMutations[m], mutCtx );
			}
			res.nextNodeId = chosen->nextNodeId;
		} else {
			const uint32_t failCount = std::min( chosen->onFailCount, kMaxDialogueEffects );
			for ( uint32_t m = 0u; m < failCount; ++m ) {
				applyWorldMutation( chosen->onFailMutations[m], mutCtx );
			}
			res.nextNodeId = chosen->failNextNodeId;
		}

		if ( res.nextNodeId != kInvalidId ) {
			if ( const DialogueNodeDef* nextNode = findNode( res.nextNodeId ) ) {
				const uint32_t enterCount = std::min( nextNode->onEnterCount, kMaxDialogueEffects );
				for ( uint32_t m = 0u; m < enterCount; ++m ) {
					applyWorldMutation( nextNode->onEnterMutations[m], mutCtx );
				}
			}
		}

		if ( mutCtx.quests ) {
			(void)mutCtx.quests->evaluateUnlocks( mutCtx.asReadOnly() );
		}
		res.error = DialogueError::None;
		return res;
	}
};

// ============================================================================
// 4. Dynamic Supply-Demand Economy & Deterministic Weighted Loot Tables
// ============================================================================

class EconomySystem {
	struct CommodityState {
		uint32_t commodityId = kInvalidId;
		int64_t basePriceMinor = 100;
		float currentStock = 0.0f;
		float targetStock = 1.0f;
		float elasticity = 0.85f;
		float restockRatePerSec = 0.15f;
		int64_t boughtVolume = 0;
		int64_t soldVolume = 0;
		bool alive = false;
	};

	struct MarketState {
		uint32_t marketId = kInvalidId;
		bool alive = false;
		std::vector<CommodityState> commodities{};
	};

	EconomyConfig cfg_{};
	float maxDt_ = 0.25f;
	std::vector<MarketState> markets_{};

	[[nodiscard]] MarketState* findMarket( uint32_t marketId ) noexcept {
		for ( auto& m : markets_ ) {
			if ( m.alive && m.marketId == marketId ) {
				return &m;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const MarketState* findMarket( uint32_t marketId ) const noexcept {
		for ( const auto& m : markets_ ) {
			if ( m.alive && m.marketId == marketId ) {
				return &m;
			}
		}
		return nullptr;
	}

	[[nodiscard]] static CommodityState* findCommodity( MarketState& m, uint32_t commodityId ) noexcept {
		for ( auto& c : m.commodities ) {
			if ( c.alive && c.commodityId == commodityId ) {
				return &c;
			}
		}
		return nullptr;
	}

	[[nodiscard]] static const CommodityState* findCommodity( const MarketState& m,
															  uint32_t commodityId ) noexcept {
		for ( const auto& c : m.commodities ) {
			if ( c.alive && c.commodityId == commodityId ) {
				return &c;
			}
		}
		return nullptr;
	}

	[[nodiscard]] double scarcityMultiplierAtStock( const CommodityState& c, double stock ) const noexcept {
		const double s0 = std::max( 1.0, static_cast<double>( c.targetStock ) );
		const double s = std::max( 0.0, stock );
		const double ratio = ( s0 + 1.0 ) / ( s + 1.0 );
		const double raw = std::pow( ratio, static_cast<double>( c.elasticity ) );
		const double finite = finiteDoubleOr( raw, 1.0 );
		return std::clamp( finite, static_cast<double>( cfg_.minPriceMultiplier ),
						   static_cast<double>( cfg_.maxPriceMultiplier ) );
	}

	[[nodiscard]] int64_t unitPriceFromStock( const CommodityState& c, double stock,
											  double spread ) const noexcept {
		const double mult = scarcityMultiplierAtStock( c, stock );
		const double raw = static_cast<double>( c.basePriceMinor ) * mult * spread;
		return std::max<int64_t>( 1, static_cast<int64_t>( std::llround( finiteDoubleOr( raw, 1.0 ) ) ) );
	}

public:
	void configure( const EconomyConfig& cfg, float maxDt ) {
		cfg_ = cfg;
		maxDt_ = ( std::isfinite( maxDt ) && maxDt > 0.0f ) ? maxDt : 0.25f;
		markets_.clear();
		markets_.resize( cfg_.maxMarkets );
		for ( auto& m : markets_ ) {
			m.alive = false;
			m.marketId = kInvalidId;
			m.commodities.assign( cfg_.maxCommoditiesPerMarket, CommodityState{} );
		}
	}

	EconomyError createMarket( uint32_t marketId ) noexcept {
		if ( marketId == kInvalidId ) {
			return EconomyError::MarketNotFound;
		}
		if ( findMarket( marketId ) ) {
			return EconomyError::None;
		}
		for ( auto& m : markets_ ) {
			if ( !m.alive ) {
				m.alive = true;
				m.marketId = marketId;
				for ( auto& c : m.commodities ) {
					c = CommodityState{};
				}
				return EconomyError::None;
			}
		}
		return EconomyError::CapacityFull;
	}

	EconomyError registerCommodity( uint32_t marketId, const CommoditySpec& spec ) noexcept {
		MarketState* m = findMarket( marketId );
		if ( !m ) {
			return EconomyError::MarketNotFound;
		}
		if ( spec.commodityId == kInvalidId || spec.basePriceMinor <= 0 || !std::isfinite( spec.targetStock ) ||
			 spec.targetStock <= 0.0f || !std::isfinite( spec.initialStock ) || spec.initialStock < 0.0f ) {
			return EconomyError::CommodityNotFound;
		}
		CommodityState* slot = findCommodity( *m, spec.commodityId );
		if ( !slot ) {
			for ( auto& c : m->commodities ) {
				if ( !c.alive ) {
					slot = &c;
					break;
				}
			}
		}
		if ( !slot ) {
			return EconomyError::CapacityFull;
		}
		slot->commodityId = spec.commodityId;
		slot->basePriceMinor = spec.basePriceMinor;
		slot->targetStock = spec.targetStock;
		slot->currentStock = spec.initialStock;
		slot->elasticity = ( std::isfinite( spec.elasticity ) && spec.elasticity >= 0.0f )
							   ? spec.elasticity
							   : cfg_.defaultPriceElasticity;
		slot->restockRatePerSec = ( std::isfinite( spec.restockRatePerSec ) && spec.restockRatePerSec >= 0.0f )
									  ? spec.restockRatePerSec
									  : cfg_.restockMeanReversionRate;
		slot->boughtVolume = 0;
		slot->soldVolume = 0;
		slot->alive = true;
		return EconomyError::None;
	}

	[[nodiscard]] float currentStock( uint32_t marketId, uint32_t commodityId ) const noexcept {
		const MarketState* m = findMarket( marketId );
		if ( !m ) {
			return 0.0f;
		}
		const CommodityState* c = findCommodity( *m, commodityId );
		return c ? c->currentStock : 0.0f;
	}

	[[nodiscard]] MarketQuote quote( uint32_t marketId, uint32_t commodityId,
									 uint32_t quantity = 1u ) const noexcept {
		MarketQuote q{};
		if ( quantity == 0u ) {
			q.error = EconomyError::InvalidQuantity;
			return q;
		}
		const MarketState* m = findMarket( marketId );
		if ( !m ) {
			q.error = EconomyError::MarketNotFound;
			return q;
		}
		const CommodityState* c = findCommodity( *m, commodityId );
		if ( !c ) {
			q.error = EconomyError::CommodityNotFound;
			return q;
		}
		const double mult = scarcityMultiplierAtStock( *c, static_cast<double>( c->currentStock ) );
		q.scarcityMultiplier = static_cast<float>( mult );
		q.spotUnitPriceMinor = unitPriceFromStock( *c, static_cast<double>( c->currentStock ), 1.0 );

		int64_t buySum = 0;
		int64_t sellSum = 0;
		for ( uint32_t i = 0u; i < quantity; ++i ) {
			const double stockForBuy =
				std::max( 0.0, static_cast<double>( c->currentStock ) - static_cast<double>( i ) );
			buySum += unitPriceFromStock( *c, stockForBuy, static_cast<double>( cfg_.merchantBuySpread ) );
			const double stockForSell = static_cast<double>( c->currentStock ) + static_cast<double>( i );
			sellSum += unitPriceFromStock( *c, stockForSell, static_cast<double>( cfg_.merchantSellSpread ) );
		}
		q.buyTotalPriceMinor = buySum;
		q.sellTotalPriceMinor = sellSum;
		q.error = EconomyError::None;
		return q;
	}

	TradeReceipt buyFromMarket( uint32_t marketId, uint32_t commodityId, uint32_t quantity,
								int64_t buyerWalletMinor ) noexcept {
		TradeReceipt receipt{};
		receipt.remainingWalletMinor = buyerWalletMinor;
		if ( quantity == 0u ) {
			receipt.error = EconomyError::InvalidQuantity;
			return receipt;
		}
		MarketState* m = findMarket( marketId );
		if ( !m ) {
			receipt.error = EconomyError::MarketNotFound;
			return receipt;
		}
		CommodityState* c = findCommodity( *m, commodityId );
		if ( !c ) {
			receipt.error = EconomyError::CommodityNotFound;
			return receipt;
		}
		if ( c->currentStock + 1e-4f < static_cast<float>( quantity ) ) {
			receipt.error = EconomyError::InsufficientMarketStock;
			receipt.stockAfter = c->currentStock;
			return receipt;
		}
		const MarketQuote q = quote( marketId, commodityId, quantity );
		if ( buyerWalletMinor < q.buyTotalPriceMinor ) {
			receipt.error = EconomyError::InsufficientBuyerFunds;
			receipt.stockAfter = c->currentStock;
			return receipt;
		}
		c->currentStock = std::max( 0.0f, c->currentStock - static_cast<float>( quantity ) );
		c->boughtVolume += static_cast<int64_t>( quantity );

		receipt.error = EconomyError::None;
		receipt.quantityTraded = quantity;
		receipt.totalPriceMinor = q.buyTotalPriceMinor;
		receipt.remainingWalletMinor = buyerWalletMinor - q.buyTotalPriceMinor;
		receipt.stockAfter = c->currentStock;
		return receipt;
	}

	TradeReceipt sellToMarket( uint32_t marketId, uint32_t commodityId, uint32_t quantity,
							   int64_t sellerWalletMinor ) noexcept {
		TradeReceipt receipt{};
		receipt.remainingWalletMinor = sellerWalletMinor;
		if ( quantity == 0u ) {
			receipt.error = EconomyError::InvalidQuantity;
			return receipt;
		}
		MarketState* m = findMarket( marketId );
		if ( !m ) {
			receipt.error = EconomyError::MarketNotFound;
			return receipt;
		}
		CommodityState* c = findCommodity( *m, commodityId );
		if ( !c ) {
			receipt.error = EconomyError::CommodityNotFound;
			return receipt;
		}
		const MarketQuote q = quote( marketId, commodityId, quantity );
		c->currentStock += static_cast<float>( quantity );
		c->soldVolume += static_cast<int64_t>( quantity );

		receipt.error = EconomyError::None;
		receipt.quantityTraded = quantity;
		receipt.totalPriceMinor = q.sellTotalPriceMinor;
		receipt.remainingWalletMinor = sellerWalletMinor + q.sellTotalPriceMinor;
		receipt.stockAfter = c->currentStock;
		return receipt;
	}

	// Exact exponential mean-reversion toward targetStock; unconditionally stable & zero allocations.
	void tick( float dt ) noexcept {
		const float safeDt = sanitizeDeltaTime( dt, maxDt_ );
		if ( safeDt <= 0.0f ) {
			return;
		}
		for ( auto& m : markets_ ) {
			if ( !m.alive ) {
				continue;
			}
			for ( auto& c : m.commodities ) {
				if ( !c.alive || c.restockRatePerSec <= 0.0f ) {
					continue;
				}
				const double decay =
					std::exp( -static_cast<double>( c.restockRatePerSec ) * static_cast<double>( safeDt ) );
				const double nextStock =
					static_cast<double>( c.targetStock ) +
					( static_cast<double>( c.currentStock ) - static_cast<double>( c.targetStock ) ) * decay;
				c.currentStock =
					static_cast<float>( std::max( 0.0, finiteDoubleOr( nextStock, c.targetStock ) ) );
			}
		}
	}
};

class LootTableSystem {
	EconomyConfig cfg_{};
	std::vector<LootTableSpec> tables_{};
	std::vector<uint8_t> occupied_{};
	std::vector<uint32_t> pityMissCounters_{};

	[[nodiscard]] uint32_t findTableIndex( uint32_t tableId ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tables_.size() ); ++i ) {
			if ( occupied_[i] != 0u && tables_[i].tableId == tableId ) {
				return i;
			}
		}
		return kInvalidId;
	}

	void emitDrop( const LootEntrySpec& entry, bool fromGuaranteed, bool fromPity, float luck,
				   DeterministicRng& rng, std::span<LootDrop> outDrops, uint32_t& writeCount,
				   uint32_t depth ) noexcept {
		if ( entry.isSubTable ) {
			const uint32_t subIdx = findTableIndex( entry.targetId );
			if ( subIdx != kInvalidId ) {
				rollTableImpl( subIdx, luck, rng, outDrops, writeCount, depth + 1u, fromGuaranteed, fromPity );
			}
			return;
		}
		const uint32_t qty =
			rng.nextRangeU32( entry.minQuantity, std::max( entry.minQuantity, entry.maxQuantity ) );
		if ( writeCount < static_cast<uint32_t>( outDrops.size() ) ) {
			outDrops[writeCount] = LootDrop{
				entry.targetId, qty, entry.rarity, fromGuaranteed, fromPity,
			};
		}
		++writeCount;
	}

	void rollTableImpl( uint32_t tableIdx, float luck, DeterministicRng& rng, std::span<LootDrop> outDrops,
						uint32_t& writeCount, uint32_t depth, bool inheritGuaranteed,
						bool inheritPity ) noexcept {
		if ( depth >= kMaxLootRecursionDepth || tableIdx >= tables_.size() || occupied_[tableIdx] == 0u ) {
			return;
		}
		const LootTableSpec& table = tables_[tableIdx];
		const uint32_t entryCap = std::min( table.entryCount, cfg_.maxLootEntriesPerTable );

		// Phase 1: Guaranteed drop pool.
		for ( uint32_t i = 0u; i < entryCap; ++i ) {
			if ( table.entries[i].guaranteed ) {
				emitDrop( table.entries[i], true, inheritPity, luck, rng, outDrops, writeCount, depth );
			}
		}

		// Phase 2: Weighted rolls with luck scaling and pity guarantee.
		const double safeLuck = std::max( 0.0, static_cast<double>( finiteFloatOr( luck, 0.0f ) ) );
		const double luckScale = static_cast<double>( cfg_.luckWeightScale );

		for ( uint32_t r = 0u; r < table.rollCount; ++r ) {
			const bool pityTriggered = ( table.pityThresholdRolls > 0u ) &&
									   ( pityMissCounters_[tableIdx] + 1u >= table.pityThresholdRolls );

			auto computeWeights = [&]( bool restrictToPityTier, double& outTotalWeight ) -> uint32_t {
				outTotalWeight = 0.0;
				uint32_t eligible = 0u;
				for ( uint32_t i = 0u; i < entryCap; ++i ) {
					const auto& e = table.entries[i];
					if ( e.guaranteed ) {
						continue;
					}
					if ( restrictToPityTier && static_cast<uint8_t>( e.rarity ) <
												   static_cast<uint8_t>( table.pityRarityThreshold ) ) {
						continue;
					}
					const double baseW =
						std::max( 0.0, static_cast<double>( finiteFloatOr( e.baseWeight, 0.0f ) ) );
					const double tier = static_cast<double>( static_cast<uint8_t>( e.rarity ) );
					const double effW = baseW * ( 1.0 + safeLuck * luckScale * tier );
					if ( effW > 0.0 ) {
						outTotalWeight += effW;
						++eligible;
					}
				}
				return eligible;
			};

			double totalWeight = 0.0;
			bool restricted = pityTriggered;
			uint32_t eligibleCount = computeWeights( restricted, totalWeight );
			if ( restricted && ( eligibleCount == 0u || totalWeight <= 0.0 ) ) {
				restricted = false;
				eligibleCount = computeWeights( false, totalWeight );
			}
			if ( eligibleCount == 0u || totalWeight <= 0.0 ) {
				continue;
			}

			const double draw = rng.nextDouble01() * totalWeight;
			double accum = 0.0;
			uint32_t pickedIdx = kInvalidId;
			for ( uint32_t i = 0u; i < entryCap; ++i ) {
				const auto& e = table.entries[i];
				if ( e.guaranteed ) {
					continue;
				}
				if ( restricted &&
					 static_cast<uint8_t>( e.rarity ) < static_cast<uint8_t>( table.pityRarityThreshold ) ) {
					continue;
				}
				const double baseW =
					std::max( 0.0, static_cast<double>( finiteFloatOr( e.baseWeight, 0.0f ) ) );
				const double tier = static_cast<double>( static_cast<uint8_t>( e.rarity ) );
				const double effW = baseW * ( 1.0 + safeLuck * luckScale * tier );
				if ( effW <= 0.0 ) {
					continue;
				}
				pickedIdx = i;
				accum += effW;
				if ( draw < accum ) {
					break;
				}
			}

			if ( pickedIdx != kInvalidId ) {
				const auto& picked = table.entries[pickedIdx];
				const bool hitHighRarity =
					static_cast<uint8_t>( picked.rarity ) >= static_cast<uint8_t>( table.pityRarityThreshold );
				if ( table.pityThresholdRolls > 0u ) {
					if ( hitHighRarity || restricted ) {
						pityMissCounters_[tableIdx] = 0u;
					} else {
						++pityMissCounters_[tableIdx];
					}
				}
				emitDrop( picked, inheritGuaranteed, inheritPity || restricted, luck, rng, outDrops, writeCount,
						  depth );
			}
		}
	}

public:
	void configure( const EconomyConfig& cfg ) {
		cfg_ = cfg;
		tables_.assign( cfg_.maxLootTables, LootTableSpec{} );
		occupied_.assign( cfg_.maxLootTables, 0u );
		pityMissCounters_.assign( cfg_.maxLootTables, 0u );
	}

	bool registerTable( const LootTableSpec& spec ) noexcept {
		if ( spec.tableId == kInvalidId || spec.entryCount > cfg_.maxLootEntriesPerTable ||
			 spec.entryCount > kMaxLootEntriesCapacity ) {
			return false;
		}
		const uint32_t existing = findTableIndex( spec.tableId );
		if ( existing != kInvalidId ) {
			tables_[existing] = spec;
			pityMissCounters_[existing] = 0u;
			return true;
		}
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( tables_.size() ); ++i ) {
			if ( occupied_[i] == 0u ) {
				tables_[i] = spec;
				occupied_[i] = 1u;
				pityMissCounters_[i] = 0u;
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] uint32_t pityMissCount( uint32_t tableId ) const noexcept {
		const uint32_t idx = findTableIndex( tableId );
		return idx != kInvalidId ? pityMissCounters_[idx] : 0u;
	}

	void resetPity( uint32_t tableId ) noexcept {
		const uint32_t idx = findTableIndex( tableId );
		if ( idx != kInvalidId ) {
			pityMissCounters_[idx] = 0u;
		}
	}

	uint32_t rollTable( uint32_t tableId, float luck, DeterministicRng& rng,
						std::span<LootDrop> outDrops ) noexcept {
		const uint32_t idx = findTableIndex( tableId );
		if ( idx == kInvalidId ) {
			return 0u;
		}
		uint32_t writeCount = 0u;
		rollTableImpl( idx, luck, rng, outDrops, writeCount, 0u, false, false );
		return writeCount;
	}
};

// ============================================================================
// 5. Interactive Mechanism & Logic Puzzle Graph
// ============================================================================

class PuzzleGraph {
	struct NodeRuntime {
		PuzzleNodeSpec spec{};
		bool active = false;
		bool prevInput = false;
		bool latchedNextState = false;
		bool hasPendingLatch = false;
		float currentLoad = 0.0f;
		float timerRemainingSec = 0.0f;
		bool unlocked = false;
		bool occupied = false;
	};

	PuzzleConfig cfg_{};
	float maxDt_ = 0.25f;
	std::vector<NodeRuntime> nodes_{};
	std::vector<PuzzleEdgeSpec> edges_{};
	uint32_t nodeCount_ = 0u;
	uint32_t edgeCount_ = 0u;

	// Pre-allocated topological evaluation scratch buffers (zero steady-state allocs).
	std::vector<uint32_t> topoOrder_{};
	std::vector<uint32_t> inDegree_{};
	std::vector<uint32_t> kahnQueue_{};
	std::vector<uint8_t> inTopo_{};
	bool topologyDirty_ = true;
	bool hasCombinationalCycle_ = false;
	PuzzleEvaluationSummary lastSummary_{};

	[[nodiscard]] uint32_t findNodeIndex( uint32_t nodeId ) const noexcept {
		for ( uint32_t i = 0u; i < nodeCount_; ++i ) {
			if ( nodes_[i].occupied && nodes_[i].spec.nodeId == nodeId ) {
				return i;
			}
		}
		return kInvalidId;
	}

	void rebuildTopology() noexcept {
		topoOrder_.clear();
		kahnQueue_.clear();
		std::fill( inDegree_.begin(), inDegree_.begin() + static_cast<std::ptrdiff_t>( nodeCount_ ), 0u );
		std::fill( inTopo_.begin(), inTopo_.begin() + static_cast<std::ptrdiff_t>( nodeCount_ ),
				   uint8_t{ 0u } );

		for ( uint32_t e = 0u; e < edgeCount_; ++e ) {
			const uint32_t fromIdx = findNodeIndex( edges_[e].fromNodeId );
			const uint32_t toIdx = findNodeIndex( edges_[e].toNodeId );
			if ( fromIdx == kInvalidId || toIdx == kInvalidId ) {
				continue;
			}
			// DelayLatch outputs act as clocked register boundaries, breaking feedback cycles cleanly.
			if ( nodes_[fromIdx].spec.kind == PuzzleNodeKind::DelayLatch ) {
				continue;
			}
			++inDegree_[toIdx];
		}

		for ( uint32_t i = 0u; i < nodeCount_; ++i ) {
			if ( inDegree_[i] == 0u ) {
				kahnQueue_.push_back( i );
			}
		}

		uint32_t qHead = 0u;
		while ( qHead < static_cast<uint32_t>( kahnQueue_.size() ) ) {
			const uint32_t u = kahnQueue_[qHead++];
			topoOrder_.push_back( u );
			inTopo_[u] = 1u;
			if ( nodes_[u].spec.kind == PuzzleNodeKind::DelayLatch ) {
				continue;
			}
			for ( uint32_t e = 0u; e < edgeCount_; ++e ) {
				if ( edges_[e].fromNodeId != nodes_[u].spec.nodeId ) {
					continue;
				}
				const uint32_t v = findNodeIndex( edges_[e].toNodeId );
				if ( v != kInvalidId && inDegree_[v] > 0u ) {
					--inDegree_[v];
					if ( inDegree_[v] == 0u ) {
						kahnQueue_.push_back( v );
					}
				}
			}
		}

		hasCombinationalCycle_ = ( topoOrder_.size() < nodeCount_ );
		if ( hasCombinationalCycle_ ) {
			for ( uint32_t i = 0u; i < nodeCount_; ++i ) {
				if ( inTopo_[i] == 0u ) {
					topoOrder_.push_back( i );
				}
			}
		}
		topologyDirty_ = false;
	}

	bool evaluateNode( uint32_t idx ) noexcept {
		NodeRuntime& n = nodes_[idx];
		const bool oldActive = n.active;

		uint32_t totalInputs = 0u;
		uint32_t activeInputs = 0u;
		bool port0High = false;
		bool port1High = false;

		for ( uint32_t e = 0u; e < edgeCount_; ++e ) {
			if ( edges_[e].toNodeId != n.spec.nodeId ) {
				continue;
			}
			const uint32_t fromIdx = findNodeIndex( edges_[e].fromNodeId );
			if ( fromIdx == kInvalidId ) {
				continue;
			}
			bool sig = nodes_[fromIdx].active;
			if ( edges_[e].invertSignal ) {
				sig = !sig;
			}
			++totalInputs;
			if ( sig ) {
				++activeInputs;
				if ( edges_[e].inputPort == 0u ) {
					port0High = true;
				} else if ( edges_[e].inputPort == 1u ) {
					port1High = true;
				}
			}
		}

		switch ( n.spec.kind ) {
			case PuzzleNodeKind::PressurePlate:
				n.active = ( n.currentLoad >= n.spec.thresholdValue );
				break;
			case PuzzleNodeKind::Lever:
				break;
			case PuzzleNodeKind::Counterweight:
				n.active =
					( std::fabs( n.currentLoad - n.spec.thresholdValue ) <= cfg_.counterweightTolerance );
				break;
			case PuzzleNodeKind::KeyedLock:
				n.active = n.unlocked;
				break;
			case PuzzleNodeKind::TimerPulse: {
				const bool inHigh = ( activeInputs > 0u );
				if ( inHigh && !n.prevInput ) {
					n.timerRemainingSec = std::max( 0.0f, finiteFloatOr( n.spec.durationSec, 0.0f ) );
				}
				n.prevInput = inHigh;
				n.active = ( n.timerRemainingSec > 0.0f ) || ( n.spec.durationSec <= 0.0f && inHigh );
				break;
			}
			case PuzzleNodeKind::TimerDelay: {
				const bool inHigh = ( activeInputs > 0u );
				if ( !inHigh ) {
					n.timerRemainingSec = 0.0f;
					n.active = false;
				} else {
					if ( !n.prevInput ) {
						n.timerRemainingSec = std::max( 0.0f, finiteFloatOr( n.spec.durationSec, 0.0f ) );
					}
					n.active = ( n.timerRemainingSec <= 0.0f );
				}
				n.prevInput = inHigh;
				break;
			}
			case PuzzleNodeKind::AndGate:
				n.active = ( totalInputs > 0u ) && ( activeInputs == totalInputs );
				break;
			case PuzzleNodeKind::OrGate:
				n.active = ( activeInputs > 0u );
				break;
			case PuzzleNodeKind::XorGate:
				n.active = ( ( activeInputs & 1u ) == 1u );
				break;
			case PuzzleNodeKind::NotGate:
				n.active = ( activeInputs == 0u );
				break;
			case PuzzleNodeKind::SrLatch:
				if ( port1High ) {
					n.active = false;
				} else if ( port0High ) {
					n.active = true;
				}
				break;
			case PuzzleNodeKind::DelayLatch: {
				const bool inHigh = ( activeInputs > 0u );
				if ( inHigh == n.active ) {
					n.latchedNextState = inHigh;
					n.hasPendingLatch = false;
					n.timerRemainingSec = 0.0f;
				} else if ( !n.hasPendingLatch || inHigh != n.latchedNextState ) {
					n.latchedNextState = inHigh;
					n.hasPendingLatch = true;
					n.timerRemainingSec = std::max( 0.0f, finiteFloatOr( n.spec.durationSec, 0.0f ) );
				}
				break;
			}
			case PuzzleNodeKind::Door:
			case PuzzleNodeKind::Bridge:
			case PuzzleNodeKind::Trap:
				n.active = ( activeInputs > 0u );
				break;
		}
		return n.active != oldActive;
	}

	[[nodiscard]] static bool isActuator( PuzzleNodeKind k ) noexcept {
		return k == PuzzleNodeKind::Door || k == PuzzleNodeKind::Bridge || k == PuzzleNodeKind::Trap;
	}

public:
	void configure( const PuzzleConfig& cfg, float maxDt ) {
		cfg_ = cfg;
		maxDt_ = ( std::isfinite( maxDt ) && maxDt > 0.0f ) ? maxDt : 0.25f;
		nodes_.assign( cfg_.maxNodesPerGraph, NodeRuntime{} );
		edges_.assign( cfg_.maxEdgesPerGraph, PuzzleEdgeSpec{} );
		topoOrder_.clear();
		topoOrder_.reserve( cfg_.maxNodesPerGraph );
		inDegree_.assign( cfg_.maxNodesPerGraph, 0u );
		kahnQueue_.clear();
		kahnQueue_.reserve( cfg_.maxNodesPerGraph );
		inTopo_.assign( cfg_.maxNodesPerGraph, 0u );
		nodeCount_ = 0u;
		edgeCount_ = 0u;
		topologyDirty_ = true;
		hasCombinationalCycle_ = false;
		lastSummary_ = PuzzleEvaluationSummary{};
	}

	PuzzleError addNode( const PuzzleNodeSpec& spec ) noexcept {
		if ( spec.nodeId == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( findNodeIndex( spec.nodeId ) != kInvalidId ) {
			return PuzzleError::DuplicateNode;
		}
		if ( nodeCount_ >= cfg_.maxNodesPerGraph ) {
			return PuzzleError::CapacityFull;
		}
		NodeRuntime& n = nodes_[nodeCount_++];
		n = NodeRuntime{};
		n.spec = spec;
		n.active = spec.initialState;
		n.latchedNextState = spec.initialState;
		n.unlocked = ( spec.kind == PuzzleNodeKind::KeyedLock ) && spec.initialState;
		n.occupied = true;
		topologyDirty_ = true;
		return PuzzleError::None;
	}

	PuzzleError addEdge( const PuzzleEdgeSpec& edge ) noexcept {
		if ( findNodeIndex( edge.fromNodeId ) == kInvalidId || findNodeIndex( edge.toNodeId ) == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( edgeCount_ >= cfg_.maxEdgesPerGraph ) {
			return PuzzleError::CapacityFull;
		}
		edges_[edgeCount_++] = edge;
		topologyDirty_ = true;
		return PuzzleError::None;
	}

	PuzzleEvaluationSummary evaluateInstant() noexcept {
		if ( topologyDirty_ ) {
			rebuildTopology();
		}
		PuzzleEvaluationSummary sum{};
		sum.combinationalCycleDetected = hasCombinationalCycle_;

		uint32_t passes = 0u;
		bool changed = false;
		do {
			changed = false;
			++passes;
			for ( uint32_t idx : topoOrder_ ) {
				if ( evaluateNode( idx ) ) {
					changed = true;
				}
			}
		} while ( hasCombinationalCycle_ && changed && passes < cfg_.maxPropagationPasses );

		sum.passesExecuted = passes;
		sum.converged = !changed || !hasCombinationalCycle_;
		for ( uint32_t i = 0u; i < nodeCount_; ++i ) {
			if ( isActuator( nodes_[i].spec.kind ) && nodes_[i].active ) {
				++sum.activeActuators;
			}
		}
		lastSummary_ = sum;
		return sum;
	}

	PuzzleError setLever( uint32_t nodeId, bool active ) noexcept {
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( nodes_[idx].spec.kind != PuzzleNodeKind::Lever ) {
			return PuzzleError::InvalidNodeKind;
		}
		nodes_[idx].active = active;
		(void)evaluateInstant();
		return PuzzleError::None;
	}

	PuzzleError setPressureLoad( uint32_t nodeId, float loadKg ) noexcept {
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( nodes_[idx].spec.kind != PuzzleNodeKind::PressurePlate &&
			 nodes_[idx].spec.kind != PuzzleNodeKind::Counterweight ) {
			return PuzzleError::InvalidNodeKind;
		}
		nodes_[idx].currentLoad = std::max( 0.0f, finiteFloatOr( loadKg, 0.0f ) );
		(void)evaluateInstant();
		return PuzzleError::None;
	}

	PuzzleError tryUnlockWithKey( uint32_t nodeId, uint32_t keyItemId ) noexcept {
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( nodes_[idx].spec.kind != PuzzleNodeKind::KeyedLock ) {
			return PuzzleError::InvalidNodeKind;
		}
		if ( nodes_[idx].spec.requiredKeyItemId != keyItemId ) {
			return PuzzleError::WrongKey;
		}
		nodes_[idx].unlocked = true;
		nodes_[idx].active = true;
		(void)evaluateInstant();
		return PuzzleError::None;
	}

	PuzzleError triggerTimer( uint32_t nodeId ) noexcept {
		const uint32_t idx = findNodeIndex( nodeId );
		if ( idx == kInvalidId ) {
			return PuzzleError::NodeNotFound;
		}
		if ( nodes_[idx].spec.kind != PuzzleNodeKind::TimerPulse ) {
			return PuzzleError::InvalidNodeKind;
		}
		nodes_[idx].timerRemainingSec = std::max( 0.0f, finiteFloatOr( nodes_[idx].spec.durationSec, 0.0f ) );
		nodes_[idx].active = ( nodes_[idx].timerRemainingSec > 0.0f );
		(void)evaluateInstant();
		return PuzzleError::None;
	}

	[[nodiscard]] bool isNodeActive( uint32_t nodeId ) const noexcept {
		const uint32_t idx = findNodeIndex( nodeId );
		return idx != kInvalidId ? nodes_[idx].active : false;
	}

	[[nodiscard]] const PuzzleEvaluationSummary& lastSummary() const noexcept { return lastSummary_; }

	PuzzleEvaluationSummary tick( float dt ) noexcept {
		const float safeDt = sanitizeDeltaTime( dt, maxDt_ );
		if ( safeDt <= 0.0f ) {
			return lastSummary_;
		}
		for ( uint32_t i = 0u; i < nodeCount_; ++i ) {
			NodeRuntime& n = nodes_[i];
			if ( n.spec.kind == PuzzleNodeKind::TimerPulse ) {
				if ( n.timerRemainingSec > 0.0f ) {
					n.timerRemainingSec = std::max( 0.0f, n.timerRemainingSec - safeDt );
				}
			} else if ( n.spec.kind == PuzzleNodeKind::TimerDelay ) {
				if ( n.prevInput && n.timerRemainingSec > 0.0f ) {
					n.timerRemainingSec = std::max( 0.0f, n.timerRemainingSec - safeDt );
				}
			} else if ( n.spec.kind == PuzzleNodeKind::DelayLatch ) {
				if ( n.spec.durationSec <= 0.0f ) {
					if ( n.hasPendingLatch ) {
						n.active = n.latchedNextState;
						n.hasPendingLatch = false;
					}
				} else if ( n.hasPendingLatch ) {
					n.timerRemainingSec = std::max( 0.0f, n.timerRemainingSec - safeDt );
					if ( n.timerRemainingSec <= 0.0f ) {
						n.active = n.latchedNextState;
						n.hasPendingLatch = false;
					}
				}
			}
		}
		return evaluateInstant();
	}
};

// ============================================================================
// Unified Opt-In Zero-Cost Gameplay Systems Facade
// ============================================================================

class BroadGameplaySystemsWorld {
	BroadGameplaySystemsConfig cfg_{};
	DeterministicRng rng_{};
	bool configured_ = false;

	GameplayTagRegistry tagRegistry_{};
	GasCatalog gasCatalog_{};
	std::vector<GasActor> gasActors_{};

	ItemCatalog itemCatalog_{};
	SpatialInventory playerInventory_{};
	CraftingSystem crafting_{};

	WorldBlackboard blackboard_{};
	FactionSystem factions_{};
	QuestSystem quests_{};
	DialogueEngine dialogue_{};

	EconomySystem economy_{};
	LootTableSystem loot_{};

	PuzzleGraph puzzle_{};

public:
	BroadGameplaySystemsWorld() = default;

	explicit BroadGameplaySystemsWorld( const BroadGameplaySystemsConfig& cfg,
										uint32_t initialGasActors = 0u ) {
		configure( cfg, initialGasActors );
	}

	void configure( const BroadGameplaySystemsConfig& cfg, uint32_t initialGasActors = 0u ) {
		cfg_ = cfg;
		rng_.seed( cfg_.deterministicSeed );
		configured_ = true;

		// Opt-in zero-cost: only allocate subsystem storage when enabled in config.
		gasActors_.clear();
		if ( cfg_.enableGas ) {
			tagRegistry_.configure( cfg_.gas.maxTags );
			gasCatalog_.clear();
			gasActors_.resize( initialGasActors );
			for ( uint32_t i = 0u; i < initialGasActors; ++i ) {
				gasActors_[i].configure( i + 1u, cfg_.gas, cfg_.maxDeltaTimeSec );
			}
		} else {
			tagRegistry_.clear();
			gasCatalog_.clear();
		}

		if ( cfg_.enableInventoryCrafting ) {
			itemCatalog_.clear();
			playerInventory_.configure( cfg_.inventory );
			crafting_.configure( cfg_.inventory );
		}

		if ( cfg_.enableNarrativeQuestsFactions ) {
			blackboard_.configure( cfg_.narrative.maxBlackboardEntries );
			factions_.configure( cfg_.narrative );
			quests_.configure( cfg_.narrative );
			dialogue_.configure( cfg_.narrative );
		}

		if ( cfg_.enableEconomyLoot ) {
			economy_.configure( cfg_.economy, cfg_.maxDeltaTimeSec );
			loot_.configure( cfg_.economy );
		}

		if ( cfg_.enablePuzzleGraph ) {
			puzzle_.configure( cfg_.puzzle, cfg_.maxDeltaTimeSec );
		}
	}

	[[nodiscard]] const BroadGameplaySystemsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] DeterministicRng& rng() noexcept { return rng_; }
	[[nodiscard]] const DeterministicRng& rng() const noexcept { return rng_; }

	[[nodiscard]] GameplayTagRegistry& tagRegistry() noexcept { return tagRegistry_; }
	[[nodiscard]] GasCatalog& gasCatalog() noexcept { return gasCatalog_; }
	[[nodiscard]] std::vector<GasActor>& gasActors() noexcept { return gasActors_; }

	[[nodiscard]] ItemCatalog& itemCatalog() noexcept { return itemCatalog_; }
	[[nodiscard]] SpatialInventory& inventory() noexcept { return playerInventory_; }
	[[nodiscard]] CraftingSystem& crafting() noexcept { return crafting_; }

	[[nodiscard]] WorldBlackboard& blackboard() noexcept { return blackboard_; }
	[[nodiscard]] FactionSystem& factions() noexcept { return factions_; }
	[[nodiscard]] QuestSystem& quests() noexcept { return quests_; }
	[[nodiscard]] DialogueEngine& dialogue() noexcept { return dialogue_; }

	[[nodiscard]] EconomySystem& economy() noexcept { return economy_; }
	[[nodiscard]] LootTableSystem& loot() noexcept { return loot_; }

	[[nodiscard]] PuzzleGraph& puzzle() noexcept { return puzzle_; }

	[[nodiscard]] WorldMutationContext narrativeContext() noexcept {
		return WorldMutationContext{
			cfg_.enableNarrativeQuestsFactions ? &blackboard_ : nullptr,
			cfg_.enableNarrativeQuestsFactions ? &factions_ : nullptr,
			cfg_.enableInventoryCrafting ? &playerInventory_ : nullptr,
			cfg_.enableInventoryCrafting ? &itemCatalog_ : nullptr,
			cfg_.enableNarrativeQuestsFactions ? &quests_ : nullptr,
		};
	}

	// Steady-state hot tick: strictly zero heap allocations across all enabled subsystems.
	void tick( float dt ) noexcept {
		if ( !configured_ ) {
			return;
		}
		const float safeDt = sanitizeDeltaTime( dt, cfg_.maxDeltaTimeSec );
		if ( safeDt <= 0.0f ) {
			return;
		}
		if ( cfg_.enableGas ) {
			for ( auto& actor : gasActors_ ) {
				actor.tick( safeDt, gasCatalog_, tagRegistry_ );
			}
		}
		if ( cfg_.enableEconomyLoot ) {
			economy_.tick( safeDt );
		}
		if ( cfg_.enablePuzzleGraph ) {
			(void)puzzle_.tick( safeDt );
		}
	}
};

} // namespace engine::gameplay::systems

#endif // ORRA_ENGINE_GAMEPLAY_SYSTEMS_BROAD_GAMEPLAY_SYSTEMS_HPP_INCLUDED
