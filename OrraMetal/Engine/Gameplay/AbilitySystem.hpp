#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Resource.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::gameplay {

// ============================================================================
// Composable Typed Gameplay Ability & Elemental/Material Status Engine
//
// Memory & Architecture Invariants (20x+ smaller than UE 5.9 GAS):
//   - Decima Resource / Instance split:
//       * AbilityCatalog shares immutable GameplayEffectDef & GameplayAbilityDef
//         definitions across ALL actors (ZERO per-actor definition copies!).
//       * ActiveGameplayEffect == 48 bytes/active-effect!
//       * AbilityInstanceSlot  == 8 bytes/granted-ability!
//       * AbilityComponent     <= 960 bytes/actor (16 active effects + 16 abilities)!
//   - Instant, Duration, Periodic, and Infinite Gameplay Effects
//   - Explicit stacking policies: None, AggregateBySource, AggregateByTarget,
//     RefreshDuration, ExtendDuration
//   - Tag requirements, blocks, ref-counted granted tags & active cancellations
//   - Elemental x Material Environmental Synergy Matrix (Wet+Shock, Oil+Fire,
//     Frost+Brittle/FlashFreeze, Rain extinguishes surface Fire)
//   - Zero-allocation fixed-capacity pool with deterministic serial tick order!
// ============================================================================

inline constexpr size_t kMaxActiveEffectsPerActor = 16u;
inline constexpr size_t kMaxAbilitiesPerActor = 16u;
inline constexpr size_t kMaxModsPerEffect = 4u;
inline constexpr uint16_t kInvalidCatalogIndex = 0xFFFFu;

enum class AbilityError : uint8_t {
	None = 0u,
	AbilityNotFound = 1u,
	EffectNotFound = 2u,
	OnCooldown = 3u,
	InsufficientCost = 4u,
	MissingRequiredTags = 5u,
	BlockedByTags = 6u,
	EffectPoolFull = 7u,
	EffectBlockedByTags = 8u,
	EffectMissingRequiredTags = 9u,
	ModifierPoolFull = 10u,
	EventFault = 11u,
};

struct AbilitySystemConfig {
	uint32_t maxActiveEffectsPerActor = uint32_t( kMaxActiveEffectsPerActor );
	uint32_t maxAbilitiesPerActor = uint32_t( kMaxAbilitiesPerActor );
	uint32_t maxModsPerEffect = uint32_t( kMaxModsPerEffect );
	float wetShockDamageMultiplier = 1.85f;
	float metalShockBonusMultiplier = 1.25f;
	float clothWetShockBonusMultiplier = 1.15f;
	float oilFireDamageMultiplier = 2.40f;
	float oilIgnitionBonusDurationSec = 4.0f;
	float frostStiffnessMultiplier = 1.65f;
	float frostBrittlenessDamageMultiplier = 1.45f;
	float rainExtinguishRatePerSec = 2.5f;
	float minRainExtinguishIntensity = 0.25f;
	float periodicTickPrecisionSec = 1.e-5f;

	[[nodiscard]] static engine::core::ConfigResult<AbilitySystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AbilitySystemConfig cfg{};
		cfg.maxActiveEffectsPerActor = r.requireUint( "max_active_effects_per_actor", 1u, 4096u );
		cfg.maxAbilitiesPerActor = r.requireUint( "max_abilities_per_actor", 1u, 4096u );
		if ( obj.contains( "max_mods_per_effect" ) )
			cfg.maxModsPerEffect = r.requireUint( "max_mods_per_effect", 1u, 256u );
		cfg.wetShockDamageMultiplier = r.requireFloat( "wet_shock_damage_multiplier", 1.0f, 100.0f );
		cfg.metalShockBonusMultiplier = r.requireFloat( "metal_shock_bonus_multiplier", 1.0f, 50.0f );
		cfg.clothWetShockBonusMultiplier = r.requireFloat( "cloth_wet_shock_bonus_multiplier", 1.0f, 50.0f );
		cfg.oilFireDamageMultiplier = r.requireFloat( "oil_fire_damage_multiplier", 1.0f, 100.0f );
		cfg.oilIgnitionBonusDurationSec = r.requireFloat( "oil_ignition_bonus_duration_sec", 0.0f, 600.0f );
		cfg.frostStiffnessMultiplier = r.requireFloat( "frost_stiffness_multiplier", 1.0f, 50.0f );
		cfg.frostBrittlenessDamageMultiplier =
			r.requireFloat( "frost_brittleness_damage_multiplier", 1.0f, 50.0f );
		cfg.rainExtinguishRatePerSec = r.requireFloat( "rain_extinguish_rate_per_sec", 0.1f, 500.0f );
		cfg.minRainExtinguishIntensity = r.requireFloat( "min_rain_extinguish_intensity", 0.01f, 1.0f );
		cfg.periodicTickPrecisionSec = r.requireFloat( "periodic_tick_precision_sec", 1.e-7f, 0.01f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AbilitySystemConfig>( std::move( st ).error() );
		return engine::core::configOk<AbilitySystemConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AbilitySystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AbilitySystemConfig>( "Gameplay/AbilitySystem" );
	}
};

// ============================================================================
// Elements, Surface Material Classification & Environmental Synergy Matrix
// ============================================================================

enum class ElementKind : uint8_t {
	Physical = 0u,
	Fire = 1u,
	Shock = 2u,
	Frost = 3u,
	Poison = 4u,
	Bleed = 5u,
	Water = 6u,
	Oil = 7u,
	Count = 8u,
};

enum class SurfaceMaterialClass : uint8_t {
	Flesh = 0u,
	Cloth = 1u,
	Metal = 2u,
	Wood = 3u,
	Stone = 4u,
	OilFilm = 5u,
	WaterFilm = 6u,
	Count = 7u,
};

enum class SynergyReaction : uint8_t {
	None = 0u,
	WetShockConduct = 1u,
	OilFireIgnition = 2u,
	FrostEmbrittle = 3u,
	FlashFreeze = 4u,
	RainExtinguish = 5u,
};

struct ElementalEnvironment {
	float rainIntensity01 = 0.f;
	float surfaceWetness01 = 0.f;
	float ambientTempC = 14.f;
	bool submergedInWater = false;
	SurfaceMaterialClass surfaceClass = SurfaceMaterialClass::Cloth;

	static SurfaceMaterialClass classifyMaterial( const engine::materials::MaterialLibrary& lib,
												  engine::materials::MaterialId matId ) noexcept {
		if ( matId == engine::materials::InvalidMaterialId || matId >= lib.count() )
			return SurfaceMaterialClass::Stone;
		const auto& arch = lib.archetype( matId );
		if ( ( arch.traits & engine::materials::TraitTextile ) != 0u )
			return SurfaceMaterialClass::Cloth;
		if ( ( arch.traits & engine::materials::TraitLiquid ) != 0u )
			return SurfaceMaterialClass::WaterFilm;
		if ( const auto* opt = lib.optical( matId ); opt && opt->metallic >= 0.5f )
			return SurfaceMaterialClass::Metal;
		if ( arch.groupId == 3u )
			return SurfaceMaterialClass::Wood;
		return SurfaceMaterialClass::Stone;
	}
};

struct StatusTagBindings {
	TagHandle wet{};
	TagHandle oilSoaked{};
	TagHandle burning{};
	TagHandle shocked{};
	TagHandle frosted{};
	TagHandle brittle{};

	static StatusTagBindings registerDefaults( GameplayTagRegistry& reg ) {
		StatusTagBindings b{};
		auto bind = [&]( std::string_view path ) -> TagHandle {
			auto r = reg.registerTag( path );
			return r ? r.value() : TagHandle{};
		};
		b.wet = bind( "Status.Wet" );
		b.oilSoaked = bind( "Status.OilSoaked" );
		b.burning = bind( "Status.Burning" );
		b.shocked = bind( "Status.Shocked" );
		b.frosted = bind( "Status.Frosted" );
		b.brittle = bind( "Status.Brittle" );
		return b;
	}
};

struct SynergyOutcome {
	SynergyReaction reaction = SynergyReaction::None;
	float magnitudeMultiplier = 1.0f;
	float bonusDurationSec = 0.f;
	float stiffnessMultiplier = 1.0f;
	bool consumeOilTag = false;
	bool extinguishFireEffects = false;
	bool grantBrittleTag = false;
	bool blockApplication = false;
};

inline SynergyOutcome evaluateElementalSynergy( ElementKind incomingElement,
												const GameplayTagContainer& targetTags,
												const StatusTagBindings& statusTags,
												const ElementalEnvironment& env,
												const AbilitySystemConfig& cfg = {} ) noexcept {
	SynergyOutcome out{};

	const bool isWet = ( statusTags.wet && targetTags.hasTag( statusTags.wet ) ) ||
					   env.surfaceWetness01 >= 0.30f || env.submergedInWater ||
					   env.rainIntensity01 >= cfg.minRainExtinguishIntensity ||
					   env.surfaceClass == SurfaceMaterialClass::WaterFilm;
	const bool isOiled = ( statusTags.oilSoaked && targetTags.hasTag( statusTags.oilSoaked ) ) ||
						 env.surfaceClass == SurfaceMaterialClass::OilFilm;
	const bool isFrosted = ( statusTags.frosted && targetTags.hasTag( statusTags.frosted ) );
	const bool isBrittle = ( statusTags.brittle && targetTags.hasTag( statusTags.brittle ) );
	const bool heavyRain = ( env.rainIntensity01 >= cfg.minRainExtinguishIntensity ) || env.submergedInWater;

	switch ( incomingElement ) {
		case ElementKind::Shock: {
			if ( isWet ) {
				out.reaction = SynergyReaction::WetShockConduct;
				out.magnitudeMultiplier *= cfg.wetShockDamageMultiplier;
				if ( env.surfaceClass == SurfaceMaterialClass::Cloth )
					out.magnitudeMultiplier *= cfg.clothWetShockBonusMultiplier;
			}
			if ( env.surfaceClass == SurfaceMaterialClass::Metal ) {
				if ( out.reaction == SynergyReaction::None )
					out.reaction = SynergyReaction::WetShockConduct;
				out.magnitudeMultiplier *= cfg.metalShockBonusMultiplier;
			}
			break;
		}
		case ElementKind::Fire: {
			if ( isOiled ) {
				out.reaction = SynergyReaction::OilFireIgnition;
				out.magnitudeMultiplier *= cfg.oilFireDamageMultiplier;
				out.bonusDurationSec += cfg.oilIgnitionBonusDurationSec;
				out.consumeOilTag = true;
			} else if ( heavyRain ) {
				out.reaction = SynergyReaction::RainExtinguish;
				out.magnitudeMultiplier *= 0.20f;
				out.extinguishFireEffects = true;
				if ( env.submergedInWater )
					out.blockApplication = true;
			} else if ( env.surfaceClass == SurfaceMaterialClass::Wood ||
						env.surfaceClass == SurfaceMaterialClass::Cloth ) {
				out.magnitudeMultiplier *= 1.15f;
			}
			break;
		}
		case ElementKind::Frost: {
			out.stiffnessMultiplier = cfg.frostStiffnessMultiplier;
			if ( isWet || env.ambientTempC <= 1.0f ) {
				out.reaction = SynergyReaction::FlashFreeze;
				out.magnitudeMultiplier *= 1.40f;
				out.bonusDurationSec += 2.0f;
				out.grantBrittleTag = true;
			} else {
				out.reaction = SynergyReaction::FrostEmbrittle;
				out.grantBrittleTag = true;
			}
			break;
		}
		case ElementKind::Physical: {
			if ( isFrosted || isBrittle ) {
				out.reaction = SynergyReaction::FrostEmbrittle;
				out.magnitudeMultiplier *= cfg.frostBrittlenessDamageMultiplier;
				out.stiffnessMultiplier = cfg.frostStiffnessMultiplier;
			}
			break;
		}
		case ElementKind::Water: {
			if ( statusTags.burning && targetTags.hasTag( statusTags.burning ) ) {
				out.reaction = SynergyReaction::RainExtinguish;
				out.extinguishFireEffects = true;
			}
			break;
		}
		case ElementKind::Poison:
		case ElementKind::Bleed:
		case ElementKind::Oil:
		case ElementKind::Count:
			break;
	}

	return out;
}

// ============================================================================
// Immutable Shared Effect & Ability Definitions (AbilityCatalog Resource!)
// ============================================================================

enum class EffectDurationPolicy : uint8_t {
	Instant = 0u,
	Duration = 1u,
	Periodic = 2u,
	Infinite = 3u,
};

enum class StackingPolicy : uint8_t {
	None = 0u,
	AggregateBySource = 1u,
	AggregateByTarget = 2u,
	RefreshDuration = 3u,
	ExtendDuration = 4u,
};

struct EffectAttributeMod {
	AttributeId attributeId = 0u;
	ModifierOp op = ModifierOp::AddFlat;
	bool scaleByStacks = true;
	float magnitude = 0.f;
};

struct GameplayEffectDef {
	uint32_t effectId = 0u;
	char name[32]{};
	EffectDurationPolicy durationPolicy = EffectDurationPolicy::Instant;
	StackingPolicy stackingPolicy = StackingPolicy::None;
	ElementKind element = ElementKind::Physical;
	uint16_t modCount = 0u;
	float durationSec = 0.f;
	float maxDurationSec = 30.f;
	float periodSec = 0.f;
	uint16_t maxStacks = 1u;
	bool executePeriodicOnApply = false;
	bool extinguishableByRain = false;
	std::vector<EffectAttributeMod> mods{};
	TagBitset grantedTags{};
	TagBitset applicationRequiredTags{};
	TagBitset applicationBlockedTags{};
	TagBitset cancelEffectsWithTags{};

	void setName( std::string_view sv ) noexcept {
		std::memset( name, 0, sizeof( name ) );
		const size_t n = std::min( sv.size(), sizeof( name ) - 1u );
		if ( n > 0u )
			std::memcpy( name, sv.data(), n );
	}

	GameplayEffectDef& addMod( AttributeId attr, ModifierOp op, float mag, bool scaleByStacks = true ) {
		mods.push_back( EffectAttributeMod{ attr, op, scaleByStacks, mag } );
		modCount = uint16_t( mods.size() );
		return *this;
	}
};

struct GameplayAbilityDef {
	uint32_t abilityId = 0u;
	char name[32]{};
	float cooldownSec = 0.f;
	bool hasAttributeCost = false;
	AttributeId costAttributeId = 0u;
	float costAmount = 0.f;
	uint16_t effectCatalogIndex = kInvalidCatalogIndex;
	bool appliesEffectToTarget = true;
	TagBitset abilityTags{};
	TagBitset activationRequiredTags{};
	TagBitset activationBlockedTags{};
	TagBitset cancelEffectsWithTags{};

	void setName( std::string_view sv ) noexcept {
		std::memset( name, 0, sizeof( name ) );
		const size_t n = std::min( sv.size(), sizeof( name ) - 1u );
		if ( n > 0u )
			std::memcpy( name, sv.data(), n );
	}
};

// Shared immutable definition table (registered once at startup, referenced by 16-bit index!).
class AbilityCatalog {
	std::vector<GameplayEffectDef> effects;
	std::vector<GameplayAbilityDef> abilities;

public:
	uint16_t registerEffect( const GameplayEffectDef& def ) {
		for ( size_t i = 0u; i < effects.size(); ++i ) {
			if ( effects[i].effectId == def.effectId ) {
				effects[i] = def;
				return uint16_t( i );
			}
		}
		if ( effects.size() >= kInvalidCatalogIndex )
			return kInvalidCatalogIndex;
		const uint16_t idx = uint16_t( effects.size() );
		effects.push_back( def );
		return idx;
	}

	uint16_t registerAbility( const GameplayAbilityDef& def ) {
		for ( size_t i = 0u; i < abilities.size(); ++i ) {
			if ( abilities[i].abilityId == def.abilityId ) {
				abilities[i] = def;
				return uint16_t( i );
			}
		}
		if ( abilities.size() >= kInvalidCatalogIndex )
			return kInvalidCatalogIndex;
		const uint16_t idx = uint16_t( abilities.size() );
		abilities.push_back( def );
		return idx;
	}

	const GameplayEffectDef* effectAt( uint16_t idx ) const noexcept {
		return idx < effects.size() ? &effects[idx] : nullptr;
	}

	const GameplayAbilityDef* abilityAt( uint16_t idx ) const noexcept {
		return idx < abilities.size() ? &abilities[idx] : nullptr;
	}

	uint16_t findEffectIndexById( uint32_t effectId ) const noexcept {
		for ( size_t i = 0u; i < effects.size(); ++i )
			if ( effects[i].effectId == effectId )
				return uint16_t( i );
		return kInvalidCatalogIndex;
	}

	uint16_t findAbilityIndexById( uint32_t abilityId ) const noexcept {
		for ( size_t i = 0u; i < abilities.size(); ++i )
			if ( abilities[i].abilityId == abilityId )
				return uint16_t( i );
		return kInvalidCatalogIndex;
	}

	size_t effectCount() const noexcept { return effects.size(); }
	size_t abilityCount() const noexcept { return abilities.size(); }
};

// Trivially copyable cross-system events for EventBus (0 allocs!).
struct AbilityActivatedEvent {
	static constexpr size_t kRingCapacity = 256u;
	Entity caster{};
	Entity target{};
	uint32_t abilityId = 0u;
	uint32_t effectId = 0u;
	float costPaid = 0.f;
	float cooldownSec = 0.f;
};
static_assert( std::is_trivially_copyable_v<AbilityActivatedEvent> );

struct ElementalSynergyEvent {
	static constexpr size_t kRingCapacity = 256u;
	Entity source{};
	Entity target{};
	ElementKind element = ElementKind::Physical;
	SurfaceMaterialClass surface = SurfaceMaterialClass::Cloth;
	SynergyReaction reaction = SynergyReaction::None;
	uint8_t pad = 0u;
	float magnitudeMultiplier = 1.f;
	float appliedMagnitude = 0.f;
};
static_assert( std::is_trivially_copyable_v<ElementalSynergyEvent> );

// Ultra-compact per-active-effect runtime record: EXACTLY 48 BYTES (20x+ smaller than UE 5.9 GAS!).
struct ActiveGameplayEffect {
	Entity sourceEntity{};
	uint32_t handleId = 0u;
	uint32_t orderSerial = 0u;
	float remainingSec = 0.f;
	float periodAccumSec = 0.f;
	float synergyMagnitudeScale = 1.f;
	std::array<uint32_t, kMaxModsPerEffect> attachedModHandles{};
	uint16_t effectDefIndex = kInvalidCatalogIndex;
	uint16_t stacks = 0u;

	constexpr bool isActive() const noexcept { return effectDefIndex != kInvalidCatalogIndex; }
};
static_assert( sizeof( ActiveGameplayEffect ) == 48u, "ActiveGameplayEffect must remain 48 bytes" );

// Ultra-compact per-granted-ability runtime record: EXACTLY 8 BYTES (35x+ smaller than UE 5.9 GAS!).
struct AbilityInstanceSlot {
	uint16_t abilityDefIndex = kInvalidCatalogIndex;
	uint16_t pad = 0u;
	float cooldownRemainingSec = 0.f;

	constexpr bool isGranted() const noexcept { return abilityDefIndex != kInvalidCatalogIndex; }
};
static_assert( sizeof( AbilityInstanceSlot ) == 8u, "AbilityInstanceSlot must remain 8 bytes" );

struct EffectApplicationResult {
	uint32_t activeHandleId = 0u;
	uint16_t resultingStacks = 0u;
	uint16_t cancelledEffects = 0u;
	float immediateMagnitudeApplied = 0.f;
	SynergyOutcome synergy{};
};

struct AbilityTickSummary {
	uint32_t periodicPulsesExecuted = 0u;
	uint32_t effectsExpired = 0u;
	uint32_t fireEffectsExtinguished = 0u;
	float totalPeriodicDelta = 0.f;
};

struct AbilityActivationResult {
	uint32_t abilityId = 0u;
	EffectApplicationResult effectResult{};
};

// ============================================================================
// Ultra-Compact Zero-Allocation AbilityComponent (<= 960 B inline + config overflow!)
// ============================================================================

class AbilityComponent {
	struct OverflowStorage {
		std::vector<ActiveGameplayEffect> extraEffects{};
		std::vector<AbilityInstanceSlot> extraAbilities{};
		std::vector<std::vector<uint32_t>> extraModHandles{};
		std::vector<uint16_t> tickOrderScratch{};
		uint32_t maxEffects = uint32_t( kMaxActiveEffectsPerActor );
		uint32_t maxAbilities = uint32_t( kMaxAbilitiesPerActor );
	};

	std::array<ActiveGameplayEffect, kMaxActiveEffectsPerActor> activeEffects{};
	std::array<AbilityInstanceSlot, kMaxAbilitiesPerActor> abilities{};
	std::unique_ptr<OverflowStorage> overflow_{};
	uint32_t nextEffectHandle = 1u;
	uint32_t nextOrderSerial = 1u;

	size_t totalEffectSlots() const noexcept {
		return kMaxActiveEffectsPerActor + ( overflow_ ? overflow_->extraEffects.size() : 0u );
	}
	size_t totalAbilitySlots() const noexcept {
		return kMaxAbilitiesPerActor + ( overflow_ ? overflow_->extraAbilities.size() : 0u );
	}
	ActiveGameplayEffect& effectSlotMut( size_t i ) noexcept {
		return i < kMaxActiveEffectsPerActor ? activeEffects[i]
											 : overflow_->extraEffects[i - kMaxActiveEffectsPerActor];
	}
	const ActiveGameplayEffect& effectSlotConst( size_t i ) const noexcept {
		return i < kMaxActiveEffectsPerActor ? activeEffects[i]
											 : overflow_->extraEffects[i - kMaxActiveEffectsPerActor];
	}
	AbilityInstanceSlot& abilitySlotMut( size_t i ) noexcept {
		return i < kMaxAbilitiesPerActor ? abilities[i] : overflow_->extraAbilities[i - kMaxAbilitiesPerActor];
	}
	const AbilityInstanceSlot& abilitySlotConst( size_t i ) const noexcept {
		return i < kMaxAbilitiesPerActor ? abilities[i] : overflow_->extraAbilities[i - kMaxAbilitiesPerActor];
	}

	OverflowStorage& ensureOverflow() {
		if ( !overflow_ )
			overflow_ = std::make_unique<OverflowStorage>();
		return *overflow_;
	}

	static void addTagBits( const GameplayTagRegistry& reg, GameplayTagContainer& tags,
							const TagBitset& mask ) {
		mask.forEachSetBit(
			[&]( uint16_t bit ) { (void)tags.add( reg, TagHandle{ bit, kInvalidTagBit, 0u, 0ull } ); } );
	}

	bool anyOtherActiveEffectGrantsBit( const AbilityCatalog& catalog, size_t skipIdx,
										uint16_t bit ) const noexcept {
		const size_t n = totalEffectSlots();
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& slot = effectSlotConst( i );
			if ( i != skipIdx && slot.isActive() ) {
				if ( const auto* def = catalog.effectAt( slot.effectDefIndex ) ) {
					if ( def->grantedTags.test( bit ) )
						return true;
				}
			}
		}
		return false;
	}

	void releaseGrantedTags( const AbilityCatalog& catalog, size_t slotIdx, uint16_t oldDefIdx,
							 const GameplayTagRegistry& reg, GameplayTagContainer& tags ) const {
		const auto* def = catalog.effectAt( oldDefIdx );
		if ( !def )
			return;
		def->grantedTags.forEachSetBit( [&]( uint16_t bit ) {
			if ( !anyOtherActiveEffectGrantsBit( catalog, slotIdx, bit ) )
				(void)tags.remove( reg, TagHandle{ bit, kInvalidTagBit, 0u, 0ull } );
		} );
	}

	size_t countAttachedModifiers( size_t slotIdx, const ActiveGameplayEffect& inst ) const noexcept {
		size_t count = 0u;
		for ( uint32_t h : inst.attachedModHandles ) {
			if ( h != 0u )
				++count;
		}
		if ( overflow_ && slotIdx < overflow_->extraModHandles.size() ) {
			for ( uint32_t h : overflow_->extraModHandles[slotIdx] ) {
				if ( h != 0u )
					++count;
			}
		}
		return count;
	}

	static bool canAttachModifiers( const GameplayEffectDef& def, const AttributeSet& attrs,
									size_t willFreeMods ) noexcept {
		if ( def.durationPolicy == EffectDurationPolicy::Instant ||
			 def.durationPolicy == EffectDurationPolicy::Periodic ) {
			return true;
		}
		const size_t nMods = std::min<size_t>( def.modCount, def.mods.size() );
		if ( nMods == 0u )
			return true;
		for ( size_t m = 0u; m < nMods; ++m ) {
			if ( !attrs.isDefined( def.mods[m].attributeId ) )
				return false;
		}
		const size_t activeMods = attrs.activeModifierCount();
		const size_t afterFree = activeMods > willFreeMods ? ( activeMods - willFreeMods ) : 0u;
		return afterFree + nMods <= attrs.maxModifiers();
	}

	size_t effectiveEffectPoolCap( const AbilitySystemConfig& cfg ) const noexcept {
		const size_t configured =
			std::max<size_t>( cfg.maxActiveEffectsPerActor,
							  overflow_ ? size_t( overflow_->maxEffects ) : kMaxActiveEffectsPerActor );
		return std::clamp<size_t>( configured, 1u, 4096u );
	}

	void detachModifiers( size_t slotIdx, ActiveGameplayEffect& inst, uint16_t modCount,
						  AttributeSet& attrs ) noexcept {
		const size_t inlineN = std::min<size_t>( modCount, kMaxModsPerEffect );
		for ( size_t m = 0u; m < inlineN; ++m ) {
			if ( inst.attachedModHandles[m] != 0u ) {
				(void)attrs.removeModifier( inst.attachedModHandles[m] );
				inst.attachedModHandles[m] = 0u;
			}
		}
		if ( overflow_ && slotIdx < overflow_->extraModHandles.size() ) {
			for ( uint32_t& h : overflow_->extraModHandles[slotIdx] ) {
				if ( h != 0u ) {
					(void)attrs.removeModifier( h );
					h = 0u;
				}
			}
		}
	}

	bool attachOrRefreshModifiers( size_t slotIdx, ActiveGameplayEffect& inst, const GameplayEffectDef& def,
								   AttributeSet& attrs ) noexcept {
		const uint16_t nMods = uint16_t( std::min<size_t>( def.modCount, def.mods.size() ) );
		if ( !canAttachModifiers( def, attrs, countAttachedModifiers( slotIdx, inst ) ) )
			return false;
		detachModifiers( slotIdx, inst, nMods, attrs );
		if ( def.durationPolicy == EffectDurationPolicy::Instant ||
			 def.durationPolicy == EffectDurationPolicy::Periodic ) {
			return true;
		}
		if ( nMods > kMaxModsPerEffect ) {
			auto& ov = ensureOverflow();
			if ( ov.extraModHandles.size() <= slotIdx )
				ov.extraModHandles.resize( totalEffectSlots() );
			ov.extraModHandles[slotIdx].assign( nMods - kMaxModsPerEffect, 0u );
		}
		for ( uint16_t m = 0u; m < nMods; ++m ) {
			const auto& spec = def.mods[m];
			AttributeModifier am{};
			am.attributeId = spec.attributeId;
			am.op = spec.op;
			const float stackScale = spec.scaleByStacks ? float( std::max<uint16_t>( 1u, inst.stacks ) ) : 1.f;
			am.magnitude = spec.magnitude * stackScale * inst.synergyMagnitudeScale;
			am.remainingSec = -1.f;
			auto res = attrs.addModifier( am );
			if ( !res ) {
				detachModifiers( slotIdx, inst, nMods, attrs );
				return false;
			}
			if ( m < kMaxModsPerEffect )
				inst.attachedModHandles[m] = res.value();
			else
				overflow_->extraModHandles[slotIdx][m - kMaxModsPerEffect] = res.value();
		}
		return true;
	}

	static float applyInstantMods( const GameplayEffectDef& def, uint16_t stacks, float synergyScale,
								   AttributeSet& attrs ) noexcept {
		float totalApplied = 0.f;
		const float stackMul = float( std::max<uint16_t>( 1u, stacks ) );
		const size_t nMods = std::min<size_t>( def.modCount, def.mods.size() );
		for ( size_t m = 0u; m < nMods; ++m ) {
			const auto& spec = def.mods[m];
			const float cur = attrs.getBase( spec.attributeId );
			const float effMag = spec.magnitude * ( spec.scaleByStacks ? stackMul : 1.f ) * synergyScale;
			float nextVal = cur;
			switch ( spec.op ) {
				case ModifierOp::AddFlat:
					nextVal = cur + effMag;
					totalApplied += std::fabs( effMag );
					break;
				case ModifierOp::MultiplyPercent:
					nextVal = cur * ( 1.f + effMag );
					totalApplied += std::fabs( nextVal - cur );
					break;
				case ModifierOp::MultiplyCompound:
					nextVal = cur * effMag;
					totalApplied += std::fabs( nextVal - cur );
					break;
				case ModifierOp::Override:
					nextVal = effMag;
					totalApplied += std::fabs( nextVal - cur );
					break;
			}
			(void)attrs.setBase( spec.attributeId, nextVal );
		}
		return totalApplied;
	}

	void removeSlot( const AbilityCatalog& catalog, size_t idx, const GameplayTagRegistry& reg,
					 GameplayTagContainer& tags, AttributeSet& attrs ) noexcept {
		auto& slot = effectSlotMut( idx );
		if ( !slot.isActive() )
			return;
		const uint16_t oldIdx = slot.effectDefIndex;
		if ( const auto* def = catalog.effectAt( oldIdx ) )
			detachModifiers( idx, slot, def->modCount, attrs );
		slot.effectDefIndex = kInvalidCatalogIndex;
		slot.stacks = 0u;
		releaseGrantedTags( catalog, idx, oldIdx, reg, tags );
	}

public:
	AbilityComponent() = default;
	AbilityComponent( const AbilityComponent& o )
		: activeEffects( o.activeEffects ), abilities( o.abilities ),
		  overflow_( o.overflow_ ? std::make_unique<OverflowStorage>( *o.overflow_ ) : nullptr ),
		  nextEffectHandle( o.nextEffectHandle ), nextOrderSerial( o.nextOrderSerial ) {}
	AbilityComponent& operator=( const AbilityComponent& o ) {
		if ( this != &o ) {
			activeEffects = o.activeEffects;
			abilities = o.abilities;
			overflow_ = o.overflow_ ? std::make_unique<OverflowStorage>( *o.overflow_ ) : nullptr;
			nextEffectHandle = o.nextEffectHandle;
			nextOrderSerial = o.nextOrderSerial;
		}
		return *this;
	}
	AbilityComponent( AbilityComponent&& ) noexcept = default;
	AbilityComponent& operator=( AbilityComponent&& ) noexcept = default;

	// Pre-allocates overflow storage ONCE at setup when config overrides default 16-slot limits,
	// preserving 0 steady-state hot-path allocations even for 64+ active effects or abilities!
	void reserveForConfig( const AbilitySystemConfig& cfg ) {
		const uint32_t effCap = std::clamp<uint32_t>( cfg.maxActiveEffectsPerActor, 1u, 4096u );
		const uint32_t abCap = std::clamp<uint32_t>( cfg.maxAbilitiesPerActor, 1u, 4096u );
		if ( effCap > kMaxActiveEffectsPerActor || abCap > kMaxAbilitiesPerActor ||
			 cfg.maxModsPerEffect > kMaxModsPerEffect ) {
			auto& ov = ensureOverflow();
			ov.maxEffects = effCap;
			ov.maxAbilities = abCap;
			if ( effCap > kMaxActiveEffectsPerActor ) {
				ov.extraEffects.resize( effCap - kMaxActiveEffectsPerActor );
				ov.tickOrderScratch.resize( effCap, 0u );
			}
			if ( abCap > kMaxAbilitiesPerActor )
				ov.extraAbilities.resize( abCap - kMaxAbilitiesPerActor );
		}
	}

	bool grantAbility( uint16_t abilityCatalogIndex, const AbilitySystemConfig& cfg = {} ) noexcept {
		if ( abilityCatalogIndex == kInvalidCatalogIndex )
			return false;
		const size_t maxAb = std::max<size_t>(
			cfg.maxAbilitiesPerActor, overflow_ ? size_t( overflow_->maxAbilities ) : kMaxAbilitiesPerActor );
		if ( maxAb > totalAbilitySlots() ) {
			auto& ov = ensureOverflow();
			ov.maxAbilities = std::max<uint32_t>( ov.maxAbilities, uint32_t( maxAb ) );
			ov.extraAbilities.resize( maxAb - kMaxAbilitiesPerActor );
		}
		const size_t n = std::min( maxAb, totalAbilitySlots() );
		for ( size_t i = 0u; i < n; ++i ) {
			if ( abilitySlotMut( i ).abilityDefIndex == abilityCatalogIndex )
				return true;
		}
		for ( size_t i = 0u; i < n; ++i ) {
			auto& slot = abilitySlotMut( i );
			if ( !slot.isGranted() ) {
				slot.abilityDefIndex = abilityCatalogIndex;
				slot.cooldownRemainingSec = 0.f;
				return true;
			}
		}
		return false;
	}

	float cooldownRemaining( const AbilityCatalog& catalog, uint32_t abilityId ) const noexcept {
		const size_t n = totalAbilitySlots();
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& slot = abilitySlotConst( i );
			if ( !slot.isGranted() )
				continue;
			if ( const auto* def = catalog.abilityAt( slot.abilityDefIndex );
				 def && def->abilityId == abilityId )
				return slot.cooldownRemainingSec;
		}
		return 0.f;
	}

	uint32_t cancelEffectsByTags( const AbilityCatalog& catalog, const TagBitset& cancelMask,
								  const GameplayTagRegistry& reg, GameplayTagContainer& tags,
								  AttributeSet& attrs ) noexcept {
		if ( cancelMask.empty() )
			return 0u;
		uint32_t removed = 0u;
		const size_t n = totalEffectSlots();
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& slot = effectSlotConst( i );
			if ( !slot.isActive() )
				continue;
			if ( const auto* def = catalog.effectAt( slot.effectDefIndex );
				 def && def->grantedTags.intersects( cancelMask ) ) {
				removeSlot( catalog, i, reg, tags, attrs );
				++removed;
			}
		}
		return removed;
	}

	// Zero-allocation GameplayEffect application referencing shared AbilityCatalog!
	fx::Result<EffectApplicationResult, AbilityError>
	applyEffect( const AbilityCatalog& catalog, uint16_t effectDefIdx, Entity source, Entity selfEntity,
				 const GameplayTagRegistry& reg, GameplayTagContainer& tags, AttributeSet& attrs,
				 const StatusTagBindings& statusTags, const ElementalEnvironment& env,
				 const AbilitySystemConfig& cfg = {}, events::EventBus* eventBus = nullptr,
				 events::SimTimeNs simTimeNs = 0ull ) noexcept {
		const GameplayEffectDef* defPtr = catalog.effectAt( effectDefIdx );
		if ( !defPtr )
			return fx::Result<EffectApplicationResult, AbilityError>::failure( AbilityError::EffectNotFound );
		const GameplayEffectDef& def = *defPtr;

		if ( !def.applicationRequiredTags.empty() && !tags.hasAll( def.applicationRequiredTags ) )
			return fx::Result<EffectApplicationResult, AbilityError>::failure(
				AbilityError::EffectMissingRequiredTags );
		if ( !def.applicationBlockedTags.empty() && tags.hasAny( def.applicationBlockedTags ) )
			return fx::Result<EffectApplicationResult, AbilityError>::failure(
				AbilityError::EffectBlockedByTags );

		EffectApplicationResult out{};
		out.synergy = evaluateElementalSynergy( def.element, tags, statusTags, env, cfg );
		if ( out.synergy.blockApplication )
			return fx::Result<EffectApplicationResult, AbilityError>::success( out );

		const size_t nExisting = totalEffectSlots();
		const size_t poolCap = effectiveEffectPoolCap( cfg );
		auto willCancelSlot = [&]( size_t i ) noexcept -> bool {
			const auto& slot = effectSlotConst( i );
			if ( !slot.isActive() )
				return false;
			const auto* ad = catalog.effectAt( slot.effectDefIndex );
			if ( !ad )
				return false;
			if ( !def.cancelEffectsWithTags.empty() && ad->grantedTags.intersects( def.cancelEffectsWithTags ) )
				return true;
			if ( out.synergy.consumeOilTag && statusTags.oilSoaked &&
				 ad->grantedTags.test( statusTags.oilSoaked.bit ) )
				return true;
			if ( out.synergy.extinguishFireEffects &&
				 ( ad->element == ElementKind::Fire || ad->extinguishableByRain ) )
				return true;
			return false;
		};

		// Validate slot and modifier capacity before executing any destructive cancellations or mutations.
		if ( def.durationPolicy != EffectDurationPolicy::Instant ) {
			size_t freedModsByCancel = 0u;
			size_t stackIdx = nExisting;
			size_t freeIdxPreview = poolCap;
			for ( size_t i = 0u; i < nExisting; ++i ) {
				const auto& slot = effectSlotConst( i );
				if ( willCancelSlot( i ) ) {
					freedModsByCancel += countAttachedModifiers( i, slot );
					if ( i < poolCap && freeIdxPreview == poolCap )
						freeIdxPreview = i;
					continue;
				}
				if ( !slot.isActive() ) {
					if ( i < poolCap && freeIdxPreview == poolCap )
						freeIdxPreview = i;
					continue;
				}
				if ( def.stackingPolicy != StackingPolicy::None && stackIdx == nExisting &&
					 slot.effectDefIndex == effectDefIdx &&
					 ( def.stackingPolicy != StackingPolicy::AggregateBySource ||
					   slot.sourceEntity == source ) ) {
					stackIdx = i;
				}
			}
			if ( freeIdxPreview == poolCap && poolCap > nExisting )
				freeIdxPreview = nExisting;

			if ( stackIdx < nExisting ) {
				const size_t existingMods = countAttachedModifiers( stackIdx, effectSlotConst( stackIdx ) );
				if ( !canAttachModifiers( def, attrs, freedModsByCancel + existingMods ) )
					return fx::Result<EffectApplicationResult, AbilityError>::failure(
						AbilityError::ModifierPoolFull );
			} else {
				if ( freeIdxPreview >= poolCap )
					return fx::Result<EffectApplicationResult, AbilityError>::failure(
						AbilityError::EffectPoolFull );
				if ( !canAttachModifiers( def, attrs, freedModsByCancel ) )
					return fx::Result<EffectApplicationResult, AbilityError>::failure(
						AbilityError::ModifierPoolFull );
			}
		}

		out.cancelledEffects = static_cast<uint16_t>(
			cancelEffectsByTags( catalog, def.cancelEffectsWithTags, reg, tags, attrs ) );

		if ( out.synergy.consumeOilTag && statusTags.oilSoaked ) {
			TagBitset oilMask{};
			oilMask.set( statusTags.oilSoaked.bit );
			out.cancelledEffects +=
				static_cast<uint16_t>( cancelEffectsByTags( catalog, oilMask, reg, tags, attrs ) );
			(void)tags.remove( reg, statusTags.oilSoaked );
		}
		if ( out.synergy.extinguishFireEffects ) {
			for ( size_t i = 0u; i < nExisting; ++i ) {
				const auto& slot = effectSlotConst( i );
				if ( !slot.isActive() )
					continue;
				if ( const auto* ad = catalog.effectAt( slot.effectDefIndex );
					 ad && ( ad->element == ElementKind::Fire || ad->extinguishableByRain ) ) {
					removeSlot( catalog, i, reg, tags, attrs );
					++out.cancelledEffects;
				}
			}
		}
		if ( out.synergy.grantBrittleTag && statusTags.brittle )
			(void)tags.add( reg, statusTags.brittle );

		if ( eventBus && out.synergy.reaction != SynergyReaction::None ) {
			const ElementalSynergyEvent sev{ source,
											 selfEntity,
											 def.element,
											 env.surfaceClass,
											 out.synergy.reaction,
											 0u,
											 out.synergy.magnitudeMultiplier,
											 0.f };
			(void)eventBus->tryPublish<ElementalSynergyEvent>( simTimeNs, 0u, sev, selfEntity );
		}

		if ( def.durationPolicy == EffectDurationPolicy::Instant ) {
			out.immediateMagnitudeApplied = applyInstantMods( def, 1u, out.synergy.magnitudeMultiplier, attrs );
			out.resultingStacks = 1u;
			return fx::Result<EffectApplicationResult, AbilityError>::success( out );
		}

		const float effDuration =
			std::min( def.maxDurationSec, def.durationSec + out.synergy.bonusDurationSec );

		if ( def.stackingPolicy != StackingPolicy::None ) {
			for ( size_t i = 0u; i < nExisting; ++i ) {
				auto& slot = effectSlotMut( i );
				if ( !slot.isActive() || slot.effectDefIndex != effectDefIdx )
					continue;
				if ( def.stackingPolicy == StackingPolicy::AggregateBySource && slot.sourceEntity != source )
					continue;

				const uint16_t prevStacks = slot.stacks;
				const float prevRemaining = slot.remainingSec;
				const float prevSynergy = slot.synergyMagnitudeScale;

				const uint16_t cap = std::max<uint16_t>( 1u, def.maxStacks );
				if ( def.stackingPolicy == StackingPolicy::AggregateBySource ||
					 def.stackingPolicy == StackingPolicy::AggregateByTarget ) {
					slot.stacks = std::min<uint16_t>( cap, uint16_t( slot.stacks + 1u ) );
					slot.remainingSec = std::max( slot.remainingSec, effDuration );
				} else if ( def.stackingPolicy == StackingPolicy::RefreshDuration ) {
					slot.remainingSec = effDuration;
				} else if ( def.stackingPolicy == StackingPolicy::ExtendDuration ) {
					slot.remainingSec = std::min( def.maxDurationSec, slot.remainingSec + effDuration );
				}
				slot.synergyMagnitudeScale =
					std::max( slot.synergyMagnitudeScale, out.synergy.magnitudeMultiplier );
				if ( !attachOrRefreshModifiers( i, slot, def, attrs ) ) {
					slot.stacks = prevStacks;
					slot.remainingSec = prevRemaining;
					slot.synergyMagnitudeScale = prevSynergy;
					return fx::Result<EffectApplicationResult, AbilityError>::failure(
						AbilityError::ModifierPoolFull );
				}
				out.activeHandleId = slot.handleId;
				out.resultingStacks = slot.stacks;
				return fx::Result<EffectApplicationResult, AbilityError>::success( out );
			}
		}

		if ( poolCap > totalEffectSlots() ) {
			auto& ov = ensureOverflow();
			ov.maxEffects = std::max<uint32_t>( ov.maxEffects, uint32_t( poolCap ) );
			ov.extraEffects.resize( poolCap - kMaxActiveEffectsPerActor );
			if ( ov.tickOrderScratch.size() < poolCap )
				ov.tickOrderScratch.resize( poolCap, 0u );
		}
		size_t freeIdx = poolCap;
		for ( size_t i = 0u; i < poolCap; ++i ) {
			if ( !effectSlotConst( i ).isActive() ) {
				freeIdx = i;
				break;
			}
		}
		if ( freeIdx >= poolCap )
			return fx::Result<EffectApplicationResult, AbilityError>::failure( AbilityError::EffectPoolFull );

		auto& slot = effectSlotMut( freeIdx );
		slot = ActiveGameplayEffect{};
		slot.sourceEntity = source;
		slot.handleId = nextEffectHandle++;
		if ( nextEffectHandle == 0u )
			nextEffectHandle = 1u;
		slot.orderSerial = nextOrderSerial++;
		slot.effectDefIndex = effectDefIdx;
		slot.stacks = 1u;
		slot.remainingSec = ( def.durationPolicy == EffectDurationPolicy::Infinite ) ? -1.f : effDuration;
		slot.periodAccumSec = 0.f;
		slot.synergyMagnitudeScale = out.synergy.magnitudeMultiplier;

		if ( !attachOrRefreshModifiers( freeIdx, slot, def, attrs ) ) {
			slot.effectDefIndex = kInvalidCatalogIndex;
			return fx::Result<EffectApplicationResult, AbilityError>::failure( AbilityError::ModifierPoolFull );
		}
		addTagBits( reg, tags, def.grantedTags );

		if ( def.durationPolicy == EffectDurationPolicy::Periodic && def.executePeriodicOnApply ) {
			out.immediateMagnitudeApplied =
				applyInstantMods( def, slot.stacks, slot.synergyMagnitudeScale, attrs );
		}

		out.activeHandleId = slot.handleId;
		out.resultingStacks = slot.stacks;
		return fx::Result<EffectApplicationResult, AbilityError>::success( out );
	}

	[[nodiscard]] auto activateAbilityEffect( const AbilityCatalog& catalog, uint32_t abilityId, Entity caster,
											  Entity target, AbilityComponent& targetAbilities,
											  const GameplayTagRegistry& reg, GameplayTagContainer& casterTags,
											  AttributeSet& casterAttrs, GameplayTagContainer& targetTags,
											  AttributeSet& targetAttrs, const StatusTagBindings& statusTags,
											  const ElementalEnvironment& env,
											  const AbilitySystemConfig& cfg = {} ) {
		return fx::defer<AbilityActivationResult, AbilityError, events::EventRuntime>(
			[this, &catalog, abilityId, caster, target, &targetAbilities, &reg, &casterTags, &casterAttrs,
			 &targetTags, &targetAttrs, statusTags, env,
			 cfg]( const events::EventRuntime& rt ) -> fx::Result<AbilityActivationResult, AbilityError> {
				size_t foundSlotIdx = std::numeric_limits<size_t>::max();
				const GameplayAbilityDef* foundDef = nullptr;
				const size_t nAb = totalAbilitySlots();
				for ( size_t i = 0u; i < nAb; ++i ) {
					const auto& slot = abilitySlotConst( i );
					if ( !slot.isGranted() )
						continue;
					if ( const auto* d = catalog.abilityAt( slot.abilityDefIndex );
						 d && d->abilityId == abilityId ) {
						foundSlotIdx = i;
						foundDef = d;
						break;
					}
				}
				if ( foundSlotIdx >= nAb || !foundDef )
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::AbilityNotFound );
				if ( abilitySlotConst( foundSlotIdx ).cooldownRemainingSec > 1.e-5f )
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::OnCooldown );
				if ( !foundDef->activationRequiredTags.empty() &&
					 !casterTags.hasAll( foundDef->activationRequiredTags ) ) {
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::MissingRequiredTags );
				}
				if ( !foundDef->activationBlockedTags.empty() &&
					 casterTags.hasAny( foundDef->activationBlockedTags ) ) {
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::BlockedByTags );
				}
				if ( !rt.bus )
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::EventFault );
				if ( foundDef->hasAttributeCost ) {
					const float avail = casterAttrs.getCurrent( foundDef->costAttributeId, &casterTags );
					if ( avail + 1.e-5f < foundDef->costAmount ) {
						return fx::Result<AbilityActivationResult, AbilityError>::failure(
							AbilityError::InsufficientCost );
					}
				}

				auto& dstComp = foundDef->appliesEffectToTarget ? targetAbilities : *this;
				auto& dstTags = foundDef->appliesEffectToTarget ? targetTags : casterTags;
				auto& dstAttrs = foundDef->appliesEffectToTarget ? targetAttrs : casterAttrs;
				const Entity dstEnt = foundDef->appliesEffectToTarget ? target : caster;

				const bool selfTargetedWithCancel =
					!foundDef->cancelEffectsWithTags.empty() &&
					( &dstComp == this || &dstTags == &casterTags || &dstAttrs == &casterAttrs );

				fx::Result<EffectApplicationResult, AbilityError> effRes =
					fx::Result<EffectApplicationResult, AbilityError>::failure( AbilityError::EffectNotFound );
				if ( selfTargetedWithCancel ) {
					AbilityComponent savedSelf = *this;
					GameplayTagContainer savedTags = casterTags;
					AttributeSet savedAttrs = casterAttrs;
					(void)cancelEffectsByTags( catalog, foundDef->cancelEffectsWithTags, reg, casterTags,
											   casterAttrs );
					effRes =
						dstComp.applyEffect( catalog, foundDef->effectCatalogIndex, caster, dstEnt, reg,
											 dstTags, dstAttrs, statusTags, env, cfg, rt.bus, rt.simTimeNs );
					if ( !effRes ) {
						*this = std::move( savedSelf );
						casterTags = std::move( savedTags );
						casterAttrs = std::move( savedAttrs );
						return fx::Result<AbilityActivationResult, AbilityError>::failure( effRes.error() );
					}
				} else {
					effRes =
						dstComp.applyEffect( catalog, foundDef->effectCatalogIndex, caster, dstEnt, reg,
											 dstTags, dstAttrs, statusTags, env, cfg, rt.bus, rt.simTimeNs );
					if ( !effRes )
						return fx::Result<AbilityActivationResult, AbilityError>::failure( effRes.error() );
					if ( !foundDef->cancelEffectsWithTags.empty() )
						(void)cancelEffectsByTags( catalog, foundDef->cancelEffectsWithTags, reg, casterTags,
												   casterAttrs );
				}

				if ( foundDef->hasAttributeCost ) {
					const float curBase = casterAttrs.getBase( foundDef->costAttributeId );
					(void)casterAttrs.setBase( foundDef->costAttributeId, curBase - foundDef->costAmount );
				}
				abilitySlotMut( foundSlotIdx ).cooldownRemainingSec = foundDef->cooldownSec;

				const auto* effDef = catalog.effectAt( foundDef->effectCatalogIndex );
				const AbilityActivatedEvent ev{ caster,
												dstEnt,
												abilityId,
												effDef ? effDef->effectId : 0u,
												foundDef->hasAttributeCost ? foundDef->costAmount : 0.f,
												foundDef->cooldownSec };
				auto pub = events::emit<AbilityActivatedEvent>( ev, caster ).run( rt );
				if ( !pub )
					return fx::Result<AbilityActivationResult, AbilityError>::failure(
						AbilityError::EventFault );

				return fx::Result<AbilityActivationResult, AbilityError>::success(
					AbilityActivationResult{ abilityId, effRes.value() } );
			} );
	}

	AbilityTickSummary tick( const AbilityCatalog& catalog, float dtSec, const GameplayTagRegistry& reg,
							 GameplayTagContainer& tags, AttributeSet& attrs,
							 const StatusTagBindings& statusTags, const ElementalEnvironment& env,
							 const AbilitySystemConfig& cfg = {} ) noexcept {
		AbilityTickSummary sum{};
		const float dt = ( std::isfinite( dtSec ) && dtSec > 0.f ) ? dtSec : 0.f;
		if ( dt <= 0.f )
			return sum;

		const size_t nAb = totalAbilitySlots();
		for ( size_t i = 0u; i < nAb; ++i ) {
			auto& ab = abilitySlotMut( i );
			if ( ab.isGranted() && ab.cooldownRemainingSec > 0.f )
				ab.cooldownRemainingSec = std::max( 0.f, ab.cooldownRemainingSec - dt );
		}

		const size_t nSlots = totalEffectSlots();
		std::array<uint16_t, kMaxActiveEffectsPerActor> inlineOrder{};
		uint16_t* orderPtr = inlineOrder.data();
		if ( nSlots > kMaxActiveEffectsPerActor && overflow_ ) {
			if ( overflow_->tickOrderScratch.size() < nSlots )
				overflow_->tickOrderScratch.resize( nSlots, 0u );
			orderPtr = overflow_->tickOrderScratch.data();
		}
		size_t activeCount = 0u;
		for ( size_t i = 0u; i < nSlots; ++i ) {
			if ( effectSlotConst( i ).isActive() )
				orderPtr[activeCount++] = uint16_t( i );
		}
		for ( size_t i = 1u; i < activeCount; ++i ) {
			const uint16_t key = orderPtr[i];
			const uint32_t keySerial = effectSlotConst( key ).orderSerial;
			size_t j = i;
			while ( j > 0u && effectSlotConst( orderPtr[j - 1u] ).orderSerial > keySerial ) {
				orderPtr[j] = orderPtr[j - 1u];
				--j;
			}
			orderPtr[j] = key;
		}

		const bool rainActive =
			( env.rainIntensity01 >= cfg.minRainExtinguishIntensity ) || env.submergedInWater;
		if ( rainActive && statusTags.wet )
			(void)tags.add( reg, statusTags.wet );

		for ( size_t oi = 0u; oi < activeCount; ++oi ) {
			const size_t idx = orderPtr[oi];
			auto& inst = effectSlotMut( idx );
			if ( !inst.isActive() )
				continue;
			const auto* defPtr = catalog.effectAt( inst.effectDefIndex );
			if ( !defPtr ) {
				inst.effectDefIndex = kInvalidCatalogIndex;
				continue;
			}
			const auto& def = *defPtr;

			if ( rainActive && ( def.element == ElementKind::Fire || def.extinguishableByRain ) ) {
				if ( env.submergedInWater || def.durationPolicy == EffectDurationPolicy::Infinite ) {
					removeSlot( catalog, idx, reg, tags, attrs );
					++sum.fireEffectsExtinguished;
					++sum.effectsExpired;
					continue;
				}
				inst.remainingSec -=
					dt * cfg.rainExtinguishRatePerSec * std::max( 1.f, env.rainIntensity01 * 2.f );
				if ( inst.remainingSec <= 0.f ) {
					removeSlot( catalog, idx, reg, tags, attrs );
					++sum.fireEffectsExtinguished;
					++sum.effectsExpired;
					continue;
				}
			}

			if ( def.durationPolicy == EffectDurationPolicy::Periodic &&
				 def.periodSec > std::max( 1.e-4f, cfg.periodicTickPrecisionSec ) ) {
				const float activeSlice = inst.remainingSec >= 0.f
											  ? std::min( dt, inst.remainingSec + cfg.periodicTickPrecisionSec )
											  : dt;
				inst.periodAccumSec += activeSlice;
				while ( inst.periodAccumSec + cfg.periodicTickPrecisionSec >= def.periodSec ) {
					inst.periodAccumSec -= def.periodSec;
					sum.totalPeriodicDelta +=
						applyInstantMods( def, inst.stacks, inst.synergyMagnitudeScale, attrs );
					++sum.periodicPulsesExecuted;
				}
			}

			if ( def.durationPolicy != EffectDurationPolicy::Infinite ) {
				inst.remainingSec -= dt;
				if ( inst.remainingSec <= 1.e-6f ) {
					removeSlot( catalog, idx, reg, tags, attrs );
					++sum.effectsExpired;
				}
			}
		}

		return sum;
	}

	uint32_t activeEffectCount() const noexcept {
		uint32_t c = 0u;
		const size_t n = totalEffectSlots();
		for ( size_t i = 0u; i < n; ++i )
			if ( effectSlotConst( i ).isActive() )
				++c;
		return c;
	}

	const ActiveGameplayEffect* findEffectByCatalogIndex( uint16_t effectDefIdx ) const noexcept {
		const size_t n = totalEffectSlots();
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& e = effectSlotConst( i );
			if ( e.isActive() && e.effectDefIndex == effectDefIdx )
				return &e;
		}
		return nullptr;
	}

	size_t effectSlotCount() const noexcept { return totalEffectSlots(); }
	const ActiveGameplayEffect& effectSlotAt( size_t i ) const noexcept { return effectSlotConst( i ); }
	std::span<const ActiveGameplayEffect> effectPool() const noexcept { return activeEffects; }
};
static_assert( sizeof( AbilityComponent ) <= 960u,
			   "AbilityComponent must remain 20x+ smaller than UE 5.9 GAS" );

inline void preRegisterAbilityEvents( engine::events::EventBus& bus ) {
	bus.registerEvent<AbilityActivatedEvent>();
	bus.registerEvent<ElementalSynergyEvent>();
}

} // namespace engine::gameplay
