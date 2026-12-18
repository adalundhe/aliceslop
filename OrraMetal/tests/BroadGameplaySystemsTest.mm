// Comprehensive verification suite for OrraMetal Broad Gameplay Systems:
//   - OrraMetal/Engine/Gameplay/Systems/BroadGameplaySystems.h
//   - OrraMetal/Engine/Gameplay/Systems/BroadGameplaySystems.hpp
//   - OrraMetal/Engine/Config/Gameplay/Systems/broad_gameplay_systems_config.json

#import <Foundation/Foundation.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Gameplay/Systems/BroadGameplaySystems.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

// Suite 0: Mirrored config, positive/negative overrides, opt-in zero-cost, deterministic RNG.
void testConfigOverridesZeroCostAndRng() {
	using namespace engine::core;
	using namespace engine::gameplay::systems;

	ConfigRegistry reg;
	auto defRes = BroadGameplaySystemsConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( defRes ) );
	if ( !defRes ) {
		std::cerr << "[FAIL] Default config load failed: " << defRes.error().format() << "\n";
		return;
	}

	const BroadGameplaySystemsConfig& cfg = *defRes.value();
	CHECK( cfg.enableGas );
	CHECK( cfg.enableInventoryCrafting );
	CHECK( cfg.enableNarrativeQuestsFactions );
	CHECK( cfg.enableEconomyLoot );
	CHECK( cfg.enablePuzzleGraph );
	CHECK( cfg.strictZeroAllocSteadyState );
	CHECK( cfg.deterministicSeed == 133742ull );
	CHECK_NEAR( cfg.maxDeltaTimeSec, 0.25f, 1e-6f );
	CHECK( cfg.gas.maxTags == 256u );
	CHECK( cfg.inventory.defaultGridWidth == 10u );
	CHECK( cfg.inventory.defaultGridHeight == 6u );
	CHECK_NEAR( cfg.inventory.maxWeightKg, 60.0f, 1e-5f );
	CHECK( cfg.narrative.maxFactions == 32u );
	CHECK( cfg.narrative.factionRepMin == -1000 );
	CHECK( cfg.narrative.factionRepMax == 1000 );
	CHECK_NEAR( cfg.narrative.factionSpilloverDamping, 0.5f, 1e-6f );
	CHECK_NEAR( cfg.economy.defaultPriceElasticity, 0.85f, 1e-6f );
	CHECK_NEAR( cfg.economy.merchantBuySpread, 1.15f, 1e-6f );
	CHECK_NEAR( cfg.economy.merchantSellSpread, 0.70f, 1e-6f );
	CHECK( cfg.puzzle.maxNodesPerGraph == 256u );

	// Positive nested partial override keeps sibling defaults intact.
	reg.setEngineOverrideJson( "Gameplay/Systems/BroadGameplaySystems",
							   R"({"gas": {"max_tags": 384}, "economy": {"default_price_elasticity": 1.25}})" );
	auto upRes = reg.reloadIfModified( "Engine/Gameplay/Systems/BroadGameplaySystems" );
	CHECK( static_cast<bool>( upRes ) );
	if ( upRes ) {
		CHECK( upRes.value() == ReloadStatus::Reloaded );
		const auto& updated = reg.get<BroadGameplaySystemsConfig>();
		CHECK( updated.gas.maxTags == 384u );
		CHECK( updated.gas.maxAttributesPerActor == 32u );
		CHECK_NEAR( updated.economy.defaultPriceElasticity, 1.25f, 1e-6f );
		CHECK_NEAR( updated.economy.merchantBuySpread, 1.15f, 1e-6f );
	}

	// Negative override suite: all invalid patches must fail loudly & leave valid generation untouched.
	const std::pair<const char*, ConfigErrorCode> badPatches[] = {
		{ R"({"max_delta_time_sec": -0.1})", ConfigErrorCode::RangeViolation },
		{ R"({"gas": {"max_tags": 2048}})", ConfigErrorCode::RangeViolation },
		{ R"({"inventory": {"default_grid_width": 40, "max_grid_width": 32}})",
		  ConfigErrorCode::RangeViolation },
		{ R"({"inventory": {"quality_min": 0.9, "quality_max": 0.2}})", ConfigErrorCode::RangeViolation },
		{ R"({"narrative": {"faction_rep_min": 0, "faction_rep_max": 0}})", ConfigErrorCode::RangeViolation },
		{ R"({"economy": {"merchant_buy_spread": 0.8, "merchant_sell_spread": 0.9}})",
		  ConfigErrorCode::RangeViolation },
		{ R"({"economy": {"default_price_elasticity": -0.5}})", ConfigErrorCode::RangeViolation },
		{ R"({"enable_gas": "true"})", ConfigErrorCode::TypeMismatch },
		{ R"({"gas": {"max_tags": 256.5}})", ConfigErrorCode::TypeMismatch },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_top_key": true})", ConfigErrorCode::UnknownKey },
		{ R"({"puzzle": {"unknown_puzzle_key": 7}})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expectedCode] : badPatches ) {
		reg.setEngineOverrideJson( "Gameplay/Systems/BroadGameplaySystems", patch );
		auto bad = reg.reloadIfModified( "Engine/Gameplay/Systems/BroadGameplaySystems" );
		CHECK( !bad );
		if ( !bad ) {
			CHECK( bad.error().code == expectedCode );
		}
		CHECK( reg.get<BroadGameplaySystemsConfig>().gas.maxTags == 384u );
	}

	// Missing required key negative control.
	auto parsedMissing = parseConfigJson( R"({"schema_version": 1, "enable_gas": true})", "missing_bgs.json" );
	CHECK( static_cast<bool>( parsedMissing ) );
	if ( parsedMissing ) {
		auto res =
			BroadGameplaySystemsConfig::fromConfig( parsedMissing.value().asObject(), "missing_bgs.json" );
		CHECK( !res );
		if ( !res ) {
			CHECK( res.error().code == ConfigErrorCode::MissingRequiredKey );
		}
	}

	// Opt-in zero-cost: all subsystems disabled => 0 heap allocations during configure + 1000 ticks.
	BroadGameplaySystemsConfig disabledCfg = cfg;
	disabledCfg.enableGas = false;
	disabledCfg.enableInventoryCrafting = false;
	disabledCfg.enableNarrativeQuestsFactions = false;
	disabledCfg.enableEconomyLoot = false;
	disabledCfg.enablePuzzleGraph = false;

	uint64_t disabledAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		BroadGameplaySystemsWorld optOutWorld( disabledCfg );
		for ( int i = 0; i < 1000; ++i ) {
			optOutWorld.tick( 0.016f );
		}
		disabledAllocs = probe.allocations();
	}
	CHECK( disabledAllocs == 0ull );

	// Deterministic seeded RNG replay & distribution bounds.
	DeterministicRng rngA( 133742ull );
	DeterministicRng rngB( 133742ull );
	DeterministicRng rngC( 999999ull );
	uint32_t diffCount = 0u;
	for ( int i = 0; i < 512; ++i ) {
		const uint32_t a = rngA.nextU32();
		const uint32_t b = rngB.nextU32();
		const uint32_t c = rngC.nextU32();
		CHECK( a == b );
		if ( a != c ) {
			++diffCount;
		}
		const float f = rngA.nextFloat01();
		const float fb = rngB.nextFloat01();
		CHECK( f == fb );
		CHECK( std::isfinite( f ) && f >= 0.0f && f < 1.0f );
	}
	CHECK( diffCount > 400u );

	std::cout
		<< "[PASS] Suite 0: Mirrored config + negative overrides + opt-in zero-cost + deterministic RNG\n";
}

// Suite 1: GAS hierarchical tags, ordered modifier pipeline, ability lifecycle, periodic DOT & immunity.
void testGameplayAbilitySystem() {
	using namespace engine::gameplay::systems;

	// Compile-time hierarchical tag prefix matching.
	constexpr GameplayTagHashPath kTagHeavy = GameplayTagHashPath::fromPath( "Ability.Attack.Heavy" );
	constexpr GameplayTagHashPath kTagAttack = GameplayTagHashPath::fromPath( "Ability.Attack" );
	constexpr GameplayTagHashPath kTagState = GameplayTagHashPath::fromPath( "State" );
	static_assert( kTagHeavy.matches( kTagAttack ) );
	static_assert( !kTagHeavy.matches( kTagState ) );

	GasConfig gasCfg{};
	GameplayTagRegistry tagReg( gasCfg.maxTags );
	const uint16_t tState = tagReg.registerTag( "State" );
	const uint16_t tBurning = tagReg.registerTag( "State.Burning" );
	const uint16_t tPoisoned = tagReg.registerTag( "State.Poisoned" );
	const uint16_t tGrounded = tagReg.registerTag( "State.Grounded" );
	const uint16_t tStunned = tagReg.registerTag( "State.Stunned" );
	const uint16_t tAttacking = tagReg.registerTag( "State.Attacking" );
	const uint16_t tAttack = tagReg.registerTag( "Ability.Attack" );
	const uint16_t tHeavy = tagReg.registerTag( "Ability.Attack.Heavy" );
	const uint16_t tLight = tagReg.registerTag( "Ability.Attack.Light" );
	const uint16_t tEvade = tagReg.registerTag( "Ability.Evade" );
	const uint16_t tChannel = tagReg.registerTag( "Ability.Channel" );
	const uint16_t tImmunity = tagReg.registerTag( "Immunity" );
	const uint16_t tImmunityPoison = tagReg.registerTag( "Immunity.Poison" );
	const uint16_t tImmunityFire = tagReg.registerTag( "Immunity.Fire" );

	CHECK( tagReg.matches( tBurning, tState ) );
	CHECK( tagReg.matches( tHeavy, tAttack ) );
	CHECK( !tagReg.matches( tBurning, tAttack ) );
	CHECK( tagReg.matches( tImmunityPoison, tImmunity ) );

	constexpr uint16_t kAttrHealth = 0u;
	constexpr uint16_t kAttrMana = 1u;
	constexpr uint16_t kAttrAttack = 2u;

	GasCatalog catalog;

	// Effect 1: +20 Additive AttackPower (stacks up to 2 -> +40), duration 5s.
	GameplayEffectSpec addBuff{};
	addBuff.effectId = 1u;
	addBuff.durationPolicy = EffectDurationPolicy::Duration;
	addBuff.stackingPolicy = EffectStackingPolicy::AggregateByTarget;
	addBuff.maxStacks = 2u;
	addBuff.durationSec = 5.0f;
	addBuff.modifiers[0] = AttributeModifierSpec{ kAttrAttack, ModifierOp::Additive, true, 20.0f, 0 };
	addBuff.modifierCount = 1u;
	CHECK( catalog.registerEffect( addBuff ) );

	// Effect 2: *1.5 Multiplicative AttackPower, duration 5s.
	GameplayEffectSpec multBuff{};
	multBuff.effectId = 2u;
	multBuff.durationPolicy = EffectDurationPolicy::Duration;
	multBuff.durationSec = 5.0f;
	multBuff.modifiers[0] = AttributeModifierSpec{ kAttrAttack, ModifierOp::Multiplicative, true, 1.5f, 0 };
	multBuff.modifierCount = 1u;
	CHECK( catalog.registerEffect( multBuff ) );

	// Effect 3 & 4: Priority-ordered Overrides.
	GameplayEffectSpec ovLow{};
	ovLow.effectId = 3u;
	ovLow.durationPolicy = EffectDurationPolicy::Duration;
	ovLow.durationSec = 2.0f;
	ovLow.modifiers[0] = AttributeModifierSpec{ kAttrAttack, ModifierOp::Override, false, 75.0f, 1 };
	ovLow.modifierCount = 1u;
	CHECK( catalog.registerEffect( ovLow ) );

	GameplayEffectSpec ovHigh{};
	ovHigh.effectId = 4u;
	ovHigh.durationPolicy = EffectDurationPolicy::Duration;
	ovHigh.durationSec = 1.0f;
	ovHigh.modifiers[0] = AttributeModifierSpec{ kAttrAttack, ModifierOp::Override, false, 320.0f, 5 };
	ovHigh.modifierCount = 1u;
	CHECK( catalog.registerEffect( ovHigh ) );

	// Effect 5: Stackable Periodic Burn DOT (-10 HP/stack/sec for 3.0s, max 3 stacks, Refresh +
	// RejectWhenFull).
	GameplayEffectSpec burnDot{};
	burnDot.effectId = 5u;
	burnDot.durationPolicy = EffectDurationPolicy::Duration;
	burnDot.stackingPolicy = EffectStackingPolicy::AggregateByTarget;
	burnDot.refreshPolicy = EffectDurationRefreshPolicy::RefreshOnApplication;
	burnDot.overflowPolicy = EffectStackOverflowPolicy::RejectWhenFull;
	burnDot.maxStacks = 3u;
	burnDot.durationSec = 3.0f;
	burnDot.periodSec = 1.0f;
	burnDot.effectTag = tBurning;
	burnDot.modifiers[0] = AttributeModifierSpec{ kAttrHealth, ModifierOp::Additive, true, -10.0f, 0 };
	burnDot.modifierCount = 1u;
	CHECK( catalog.registerEffect( burnDot ) );

	// Effect 6: Poison DOT blocked by Immunity.Poison (or parent Immunity).
	GameplayEffectSpec poisonDot{};
	poisonDot.effectId = 6u;
	poisonDot.durationPolicy = EffectDurationPolicy::Duration;
	poisonDot.durationSec = 4.0f;
	poisonDot.periodSec = 1.0f;
	poisonDot.effectTag = tPoisoned;
	poisonDot.immunityTags.set( tImmunityPoison );
	poisonDot.modifiers[0] = AttributeModifierSpec{ kAttrHealth, ModifierOp::Additive, true, -5.0f, 0 };
	poisonDot.modifierCount = 1u;
	CHECK( catalog.registerEffect( poisonDot ) );

	// Effect 7: Instant Strike Damage (-25 HP).
	GameplayEffectSpec strikeDmg{};
	strikeDmg.effectId = 7u;
	strikeDmg.durationPolicy = EffectDurationPolicy::Instant;
	strikeDmg.modifiers[0] = AttributeModifierSpec{ kAttrHealth, ModifierOp::Additive, false, -25.0f, 0 };
	strikeDmg.modifierCount = 1u;
	CHECK( catalog.registerEffect( strikeDmg ) );

	// Effect 8: Instant Channel Tick Heal (+5 HP).
	GameplayEffectSpec channelHeal{};
	channelHeal.effectId = 8u;
	channelHeal.durationPolicy = EffectDurationPolicy::Instant;
	channelHeal.modifiers[0] = AttributeModifierSpec{ kAttrHealth, ModifierOp::Additive, false, 5.0f, 0 };
	channelHeal.modifierCount = 1u;
	CHECK( catalog.registerEffect( channelHeal ) );

	// Effect 9: Cleanse removing all effects under "State".
	GameplayEffectSpec cleanse{};
	cleanse.effectId = 9u;
	cleanse.durationPolicy = EffectDurationPolicy::Instant;
	cleanse.removeEffectsWithTags.set( tState );
	CHECK( catalog.registerEffect( cleanse ) );

	// Abilities.
	GameplayAbilitySpec heavySpec{};
	heavySpec.abilityId = 101u;
	heavySpec.abilityTag = tHeavy;
	heavySpec.costAttributeId = kAttrMana;
	heavySpec.costAmount = 30.0f;
	heavySpec.cooldownSec = 2.0f;
	heavySpec.castDurationSec = 0.2f;
	heavySpec.recoveryDurationSec = 0.1f;
	heavySpec.onCastCompleteEffectId = 7u;
	heavySpec.activationRequiredTags.set( tGrounded );
	heavySpec.activationBlockedTags.set( tStunned );
	heavySpec.blockAbilitiesWithTags.set( tAttack );
	heavySpec.activeGrantedTags.set( tAttacking );
	CHECK( catalog.registerAbility( heavySpec ) );

	GameplayAbilitySpec lightSpec{};
	lightSpec.abilityId = 102u;
	lightSpec.abilityTag = tLight;
	lightSpec.castDurationSec = 0.1f;
	CHECK( catalog.registerAbility( lightSpec ) );

	GameplayAbilitySpec evadeSpec{};
	evadeSpec.abilityId = 103u;
	evadeSpec.abilityTag = tEvade;
	evadeSpec.recoveryDurationSec = 0.05f;
	evadeSpec.cancelAbilitiesWithTags.set( tAttack );
	CHECK( catalog.registerAbility( evadeSpec ) );

	GameplayAbilitySpec channelSpec{};
	channelSpec.abilityId = 104u;
	channelSpec.abilityTag = tChannel;
	channelSpec.castDurationSec = 0.1f;
	channelSpec.channelDurationSec = 0.4f;
	channelSpec.channelTickIntervalSec = 0.2f;
	channelSpec.recoveryDurationSec = 0.1f;
	channelSpec.onChannelTickEffectId = 8u;
	CHECK( catalog.registerAbility( channelSpec ) );

	GasActor caster;
	GasActor target;
	caster.configure( 1u, gasCfg, 0.25f );
	target.configure( 2u, gasCfg, 0.25f );
	CHECK( caster.attributes().defineAttribute( kAttrHealth, "Health", 200.0f, 0.0f, 200.0f ) );
	CHECK( caster.attributes().defineAttribute( kAttrMana, "Mana", 50.0f, 0.0f, 100.0f ) );
	CHECK( caster.attributes().defineAttribute( kAttrAttack, "AttackPower", 100.0f, 0.0f, 500.0f ) );
	CHECK( target.attributes().defineAttribute( kAttrHealth, "Health", 200.0f, 0.0f, 200.0f ) );

	// 1A. Ordered Additive -> Multiplicative -> Override modifier pipeline proof.
	CHECK( caster.applyEffect( 1u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK( caster.applyEffect( 1u, 1u, catalog, tagReg ) == EffectApplyStatus::Stacked );
	CHECK( caster.applyEffect( 2u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	// Independent oracle: (100 + 2 * 20) * 1.5 = 210.0 (additive strictly precedes multiplicative).
	CHECK_NEAR( caster.attributes().baseValue( kAttrAttack ), 100.0f, 1e-4f );
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 210.0f, 1e-4f );

	CHECK( caster.applyEffect( 3u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 75.0f, 1e-4f );
	CHECK( caster.applyEffect( 4u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 320.0f, 1e-4f );

	// Tick 1.0s -> high-priority override expires, lower-priority override takes over (75.0).
	for ( int i = 0; i < 4; ++i ) {
		caster.tick( 0.25f, catalog, tagReg );
	}
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 75.0f, 1e-4f );
	// Tick another 1.0s -> lower override expires, back to (100 + 40) * 1.5 = 210.0.
	for ( int i = 0; i < 4; ++i ) {
		caster.tick( 0.25f, catalog, tagReg );
	}
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 210.0f, 1e-4f );
	// Tick another 3.0s -> buffs expire, cleanly reverts to base 100.0.
	for ( int i = 0; i < 12; ++i ) {
		caster.tick( 0.25f, catalog, tagReg );
	}
	CHECK_NEAR( caster.attributes().currentValue( kAttrAttack ), 100.0f, 1e-4f );

	// 1B. Ability tag gating, cost, cooldown, hierarchical block, cancel, and cast/channel/recovery.
	CHECK( caster.grantAbility( 101u ) );
	CHECK( caster.grantAbility( 102u ) );
	CHECK( caster.grantAbility( 103u ) );
	CHECK( caster.grantAbility( 104u ) );

	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) ==
		   AbilityActivateStatus::MissingRequiredTags );
	caster.tags().addTag( tagReg, tGrounded );
	caster.tags().addTag( tagReg, tStunned );
	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) ==
		   AbilityActivateStatus::BlockedByTags );
	caster.tags().removeTag( tagReg, tStunned );

	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) == AbilityActivateStatus::Activated );
	CHECK_NEAR( caster.attributes().currentValue( kAttrMana ), 20.0f, 1e-4f );
	CHECK( caster.tags().hasTag( tAttacking ) );
	CHECK( caster.findAbilitySlot( 101u )->phase == AbilityPhase::Casting );

	// Hierarchical block: active HeavyStrike blocks Ability.Attack, so Ability.Attack.Light is blocked!
	CHECK( caster.tryActivateAbility( 102u, catalog, tagReg ) ==
		   AbilityActivateStatus::BlockedByActiveAbility );

	// Evade cancels active Ability.Attack (HeavyStrike) before cast completes => target takes 0 damage!
	CHECK( caster.tryActivateAbility( 103u, catalog, tagReg ) == AbilityActivateStatus::Activated );
	CHECK( caster.findAbilitySlot( 101u )->phase == AbilityPhase::Idle );
	CHECK( !caster.tags().hasTag( tAttacking ) );
	CHECK_NEAR( target.attributes().currentValue( kAttrHealth ), 200.0f, 1e-4f );

	// Cooldown gate while remaining > 0.
	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) == AbilityActivateStatus::OnCooldown );
	for ( int i = 0; i < 8; ++i ) {
		caster.tick( 0.25f, catalog, tagReg );
	}
	// Cooldown elapsed, but Mana is 20 < 30 => InsufficientCost.
	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) ==
		   AbilityActivateStatus::InsufficientCost );
	caster.attributes().setBaseValue( kAttrMana, 60.0f );
	CHECK( caster.tryActivateAbility( 101u, catalog, tagReg, &target ) == AbilityActivateStatus::Activated );
	// Cast completes at 0.2s -> target takes -25 HP, enters Recovery, then returns Idle at 0.3s.
	caster.tick( 0.20f, catalog, tagReg );
	CHECK_NEAR( target.attributes().currentValue( kAttrHealth ), 175.0f, 1e-4f );
	CHECK( caster.findAbilitySlot( 101u )->phase == AbilityPhase::Recovery );
	caster.tick( 0.15f, catalog, tagReg );
	CHECK( caster.findAbilitySlot( 101u )->phase == AbilityPhase::Idle );

	// Channeling ability executes cast -> 2 channel ticks (+10 HP) -> recovery -> idle.
	caster.attributes().setBaseValue( kAttrHealth, 150.0f );
	CHECK( caster.tryActivateAbility( 104u, catalog, tagReg ) == AbilityActivateStatus::Activated );
	caster.tick( 0.10f, catalog, tagReg );
	CHECK( caster.findAbilitySlot( 104u )->phase == AbilityPhase::Channeling );
	caster.tick( 0.20f, catalog, tagReg );
	caster.tick( 0.20f, catalog, tagReg );
	CHECK_NEAR( caster.attributes().currentValue( kAttrHealth ), 160.0f, 1e-4f );
	CHECK( caster.findAbilitySlot( 104u )->channelTicksExecuted == 2u );
	CHECK( caster.findAbilitySlot( 104u )->phase == AbilityPhase::Recovery );
	caster.tick( 0.10f, catalog, tagReg );
	CHECK( caster.findAbilitySlot( 104u )->phase == AbilityPhase::Idle );

	// 1C. Stackable periodic Burn DOT + refresh + stack limit + expiration + cleanse.
	target.attributes().setBaseValue( kAttrHealth, 200.0f );
	CHECK( target.applyEffect( 5u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK( target.tags().hasTag( tBurning ) );
	CHECK( target.tags().hasTag( tState ) );
	target.tick( 0.25f, catalog, tagReg );
	target.tick( 0.25f, catalog, tagReg );
	CHECK_NEAR( target.findActiveEffect( 5u )->remainingSec, 2.5f, 1e-4f );

	// Stack 2 refreshes duration back to 3.0s; stack 3 reaches cap; stack 4 rejected.
	CHECK( target.applyEffect( 5u, 1u, catalog, tagReg ) == EffectApplyStatus::Stacked );
	CHECK_NEAR( target.findActiveEffect( 5u )->remainingSec, 3.0f, 1e-4f );
	CHECK( target.applyEffect( 5u, 1u, catalog, tagReg ) == EffectApplyStatus::Stacked );
	CHECK( target.applyEffect( 5u, 1u, catalog, tagReg ) == EffectApplyStatus::StackLimitReached );
	CHECK( target.findActiveEffect( 5u )->stacks == 3u );

	// First periodic tick happens at +0.5s (total 1.0s since apply) for -30 HP, then +1.5s (-30), then +2.5s
	// (-30), expires at +3.0s.
	for ( int i = 0; i < 12; ++i ) {
		target.tick( 0.25f, catalog, tagReg );
	}
	CHECK( target.findActiveEffect( 5u ) == nullptr );
	CHECK( !target.tags().hasTag( tBurning ) );
	CHECK_NEAR( target.attributes().currentValue( kAttrHealth ), 110.0f, 1e-4f );

	// Cleanse removes active Burn via parent tag "State".
	CHECK( target.applyEffect( 5u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK( target.tags().hasTag( tBurning ) );
	CHECK( target.applyEffect( 9u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK( target.activeEffectCount() == 0u );
	CHECK( !target.tags().hasTag( tBurning ) );

	// 1D. Immunity gating: Immunity.Poison blocks Poison, Immunity.Fire does NOT, parent Immunity DOES.
	target.tags().addTag( tagReg, tImmunityFire );
	CHECK( target.applyEffect( 6u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	CHECK( target.applyEffect( 9u, 1u, catalog, tagReg ) == EffectApplyStatus::Applied );
	target.tags().removeTag( tagReg, tImmunityFire );

	target.tags().addTag( tagReg, tImmunityPoison );
	CHECK( target.applyEffect( 6u, 1u, catalog, tagReg ) == EffectApplyStatus::BlockedByImmunity );
	CHECK( !target.tags().hasTag( tPoisoned ) );
	target.tags().removeTag( tagReg, tImmunityPoison );

	target.tags().addTag( tagReg, tImmunity );
	CHECK( target.applyEffect( 6u, 1u, catalog, tagReg ) == EffectApplyStatus::BlockedByImmunity );

	std::cout << "[PASS] Suite 1: GAS hierarchical tags + modifier order + ability phases + periodic DOT + "
				 "immunity\n";
}

// Suite 2: Spatial 2D inventory packing/rotation/collision/stacking/equip + atomic crafting rollback.
void testInventoryAndCrafting() {
	using namespace engine::gameplay::systems;

	constexpr uint64_t kWsForge = 1ull << 0u;
	constexpr uint64_t kWsAlchemy = 1ull << 1u;

	ItemCatalog catalog;
	CHECK( catalog.registerItem( ItemDef{ 1u, 3u, 2u, true, 1u, 3.5f, 1u << 1u, 0ull, 0.8f } ) ); // Rifle 3x2
	CHECK( catalog.registerItem( ItemDef{ 2u, 2u, 1u, false, 1u, 2.0f, 0u, 0ull, 0.5f } ) ); // Rigid Crate 2x1
	CHECK(
		catalog.registerItem( ItemDef{ 3u, 1u, 1u, true, 30u, 0.05f, 0u, 0ull, 0.6f } ) ); // Ammo 1x1 stack 30
	CHECK(
		catalog.registerItem( ItemDef{ 4u, 2u, 2u, true, 1u, 1.5f, 1u << 0u, 0ull, 0.7f } ) ); // Helmet slot 0
	CHECK( catalog.registerItem( ItemDef{ 10u, 1u, 1u, true, 10u, 0.5f, 0u, 0ull, 0.8f } ) );  // Iron Ingot
	CHECK( catalog.registerItem( ItemDef{ 11u, 1u, 1u, true, 10u, 0.25f, 0u, 0ull, 0.5f } ) ); // Leather Wrap
	CHECK( catalog.registerItem(
		ItemDef{ 12u, 4u, 1u, true, 1u, 2.0f, 1u << 2u, 0ull, 0.5f } ) ); // Forged Blade 4x1
	CHECK(
		catalog.registerItem( ItemDef{ 13u, 1u, 1u, true, 1u, 15.0f, 0u, 0ull, 0.5f } ) ); // Heavy Anvil 15kg

	InventoryConfig invCfg{};
	invCfg.defaultGridWidth = 6u;
	invCfg.defaultGridHeight = 4u;
	invCfg.maxWeightKg = 20.0f;
	invCfg.encumbranceSlowRatio = 0.75f;

	SpatialInventory inv;
	inv.configure( invCfg );

	// 2A. 2D placement, collision, rotation rejection, and automatic rotation fit.
	uint32_t rifleA = kInvalidId;
	CHECK( inv.placeAt( catalog, 1u, 0u, 0u, false, 1u, 0.8f, &rifleA ) == InventoryError::None );
	CHECK( inv.cellOccupantInstanceId( 2u, 1u ) == rifleA );
	CHECK( inv.cellOccupantInstanceId( 3u, 1u ) == kEmptyGridCell );

	// Overlap collision rejected.
	CHECK( inv.placeAt( catalog, 2u, 2u, 1u, false, 1u, 0.5f ) == InventoryError::CellOccupied );
	// Non-rotatable item rejects rotation.
	CHECK( inv.placeAt( catalog, 2u, 3u, 0u, true, 1u, 0.5f ) == InventoryError::RotationDisallowed );
	// Out of bounds rejected.
	CHECK( inv.placeAt( catalog, 1u, 4u, 0u, false, 1u, 0.8f ) == InventoryError::OutOfBounds );

	// Fill column 3 rows 0..3 so remaining right side is 2x4 (x=4..5, y=0..3): only rotated 2x3 Rifle fits!
	CHECK( inv.placeAt( catalog, 10u, 3u, 0u, false, 1u, 0.8f ) == InventoryError::None );
	CHECK( inv.placeAt( catalog, 10u, 3u, 1u, false, 1u, 0.8f ) == InventoryError::None );
	CHECK( inv.placeAt( catalog, 10u, 3u, 2u, false, 1u, 0.8f ) == InventoryError::None );
	CHECK( inv.placeAt( catalog, 10u, 3u, 3u, false, 1u, 0.8f ) == InventoryError::None );
	// Block bottom left (0..2, 2..3) with crates & items so only (4..5, 0..3) can accept a 3x2 rotated to 2x3.
	CHECK( inv.placeAt( catalog, 2u, 0u, 2u, false, 1u, 0.5f ) == InventoryError::None );
	CHECK( inv.placeAt( catalog, 2u, 0u, 3u, false, 1u, 0.5f ) == InventoryError::None );

	uint32_t rifleB = kInvalidId;
	CHECK( inv.autoInsert( catalog, 1u, 1u, 0.9f, &rifleB ) == InventoryError::None );
	const InventoryItemInstance* rifleBInst = inv.findInstance( rifleB );
	CHECK( rifleBInst != nullptr );
	if ( rifleBInst ) {
		CHECK( rifleBInst->rotated == true );
		CHECK( rifleBInst->gridX == 4u && rifleBInst->gridY == 0u );
	}

	// 2B. Stacking + blended quality + weight limit + encumbrance slowdown.
	SpatialInventory pack;
	pack.configure( invCfg );
	CHECK( pack.autoInsert( catalog, 3u, 20u, 0.4f ) == InventoryError::None );
	CHECK( pack.autoInsert( catalog, 3u, 25u, 0.8f ) == InventoryError::None );
	CHECK( pack.countOfItem( 3u ) == 45u );
	CHECK( pack.activeInstanceCount() == 2u ); // 30 + 15
	CHECK_NEAR( pack.totalWeightKg(), 45.0f * 0.05f, 1e-4f );
	CHECK( !pack.isOverEncumbered() );
	CHECK_NEAR( pack.movementSpeedMultiplier(), 1.0f, 1e-5f );

	// Add 15kg Anvil => total 17.25kg (> 15.0kg slow threshold) => over-encumbered!
	CHECK( pack.autoInsert( catalog, 13u, 1u, 0.5f ) == InventoryError::None );
	CHECK( pack.isOverEncumbered() );
	CHECK( pack.movementSpeedMultiplier() < 1.0f && pack.movementSpeedMultiplier() >= 0.25f );
	// Adding second 15kg Anvil exceeds 20kg maxWeightKg => rejected cleanly.
	CHECK( pack.autoInsert( catalog, 13u, 1u, 0.5f ) == InventoryError::ExceedsWeightLimit );
	CHECK( pack.countOfItem( 13u ) == 1u );

	// 2C. Equipment slot constraint & unequip round-trip.
	uint32_t helmetId = kInvalidId;
	CHECK( pack.autoInsert( catalog, 4u, 1u, 0.7f, &helmetId ) == InventoryError::None );
	CHECK( pack.equipItem( catalog, helmetId, 1u ) == InventoryError::IncompatibleEquipSlot );
	CHECK( pack.equipItem( catalog, helmetId, 0u ) == InventoryError::None );
	CHECK( pack.equippedInstanceId( 0u ) == helmetId );
	CHECK( pack.findInstance( helmetId )->equipped == true );
	CHECK( pack.unequipItem( catalog, 0u ) == InventoryError::None );
	CHECK( pack.equippedInstanceId( 0u ) == kInvalidId );
	CHECK( pack.findInstance( helmetId )->equipped == false );

	// 2D. Multi-ingredient recipe crafting with workstation tags, quality inheritance & atomic rollback.
	CraftingSystem craftSys;
	craftSys.configure( invCfg );
	CraftingRecipeDef bladeRecipe{};
	bladeRecipe.recipeId = 500u;
	bladeRecipe.requiredWorkstationTags = kWsForge;
	bladeRecipe.ingredients[0] = CraftingIngredient{ 10u, 2u, 2.0f }; // 2x Iron Ingot (weight 2)
	bladeRecipe.ingredients[1] = CraftingIngredient{ 11u, 1u, 1.0f }; // 1x Leather Wrap (weight 1)
	bladeRecipe.ingredientCount = 2u;
	bladeRecipe.outputs[0] = CraftingOutput{ 12u, 1u, true }; // 4x1 Forged Blade
	bladeRecipe.outputCount = 1u;
	bladeRecipe.skillQualityBonus = 0.1f;
	CHECK( craftSys.registerRecipe( bladeRecipe ) );

	// Construct tight 3x3 inventory where 4x1 Blade CANNOT fit even after ingredients are consumed!
	SpatialInventory tightInv;
	tightInv.configure( invCfg, 3u, 3u );
	CHECK( tightInv.placeAt( catalog, 10u, 0u, 0u, false, 2u, 0.8f ) == InventoryError::None );
	CHECK( tightInv.placeAt( catalog, 11u, 1u, 0u, false, 1u, 0.5f ) == InventoryError::None );

	// Missing workstation check.
	CHECK( craftSys.craft( tightInv, catalog, 500u, kWsAlchemy, 0.5f ).error ==
		   CraftError::MissingWorkstation );

	// Atomic rollback proof: output 4x1 cannot fit in 3x3 => must roll back all consumed ingredients
	// identically!
	const uint64_t fpBefore = tightInv.stateFingerprint();
	const float weightBefore = tightInv.totalWeightKg();
	const CraftResult failRes = craftSys.craft( tightInv, catalog, 500u, kWsForge, 0.5f );
	CHECK( !failRes );
	CHECK( failRes.error == CraftError::OutputFailedRolledBack );
	CHECK( failRes.rolledBack == true );
	CHECK( tightInv.stateFingerprint() == fpBefore );
	CHECK( tightInv.countOfItem( 10u ) == 2u );
	CHECK( tightInv.countOfItem( 11u ) == 1u );
	CHECK( tightInv.countOfItem( 12u ) == 0u );
	CHECK_NEAR( tightInv.totalWeightKg(), weightBefore, 1e-5f );

	// Sufficient 6x4 inventory => craft succeeds with exact weighted inherited quality + skill bonus!
	SpatialInventory benchInv;
	benchInv.configure( invCfg, 6u, 4u );
	CHECK( benchInv.autoInsert( catalog, 10u, 2u, 0.8f ) == InventoryError::None );
	CHECK( benchInv.autoInsert( catalog, 11u, 1u, 0.5f ) == InventoryError::None );
	const CraftResult okRes = craftSys.craft( benchInv, catalog, 500u, kWsForge, 0.5f );
	CHECK( static_cast<bool>( okRes ) );
	// Independent oracle: (2*2*0.8 + 1*1*0.5) / (2*2 + 1*1) + 0.1*0.5 = 3.7/5.0 + 0.05 = 0.79.
	CHECK_NEAR( okRes.outputQuality, 0.79f, 1e-4f );
	CHECK( benchInv.countOfItem( 10u ) == 0u );
	CHECK( benchInv.countOfItem( 11u ) == 0u );
	CHECK( benchInv.countOfItem( 12u ) == 1u );

	std::cout
		<< "[PASS] Suite 2: 2D spatial inventory rotation/collision/stack/equip + crafting atomic rollback\n";
}

// Suite 3: Branching narrative dialogue predicates + skill checks + Quest DAG + Faction spillover.
void testNarrativeQuestsAndFactions() {
	using namespace engine::gameplay::systems;

	NarrativeConfig narCfg{};
	InventoryConfig invCfg{};
	WorldBlackboard bb;
	bb.configure( narCfg.maxBlackboardEntries );
	FactionSystem factions;
	factions.configure( narCfg );
	QuestSystem quests;
	quests.configure( narCfg );
	DialogueEngine dialogue;
	dialogue.configure( narCfg );
	ItemCatalog items;
	CHECK( items.registerItem( ItemDef{ 77u, 1u, 1u, true, 5u, 0.1f, 0u, 0ull, 1.0f } ) ); // Pass Token
	SpatialInventory inv;
	inv.configure( invCfg );

	WorldMutationContext ctx{ &bb, &factions, &inv, &items, &quests };

	// 3A. Pairwise faction relationship matrix + cascading sympathy/hostility spillover.
	constexpr uint32_t kFacWardens = 0u;
	constexpr uint32_t kFacMerchants = 1u;
	constexpr uint32_t kFacRaiders = 2u;
	factions.setRelation( kFacWardens, kFacMerchants, 0.8f, true );
	factions.setRelation( kFacWardens, kFacRaiders, -0.8f, true );

	factions.modifyReputation( kFacWardens, 200, true );
	// Independent oracle: Wardens +200, Merchants +round(200*0.8*0.5)=+80, Raiders +round(200*-0.8*0.5)=-80.
	CHECK( factions.reputation( kFacWardens ) == 200 );
	CHECK( factions.reputation( kFacMerchants ) == 80 );
	CHECK( factions.reputation( kFacRaiders ) == -80 );
	CHECK( factions.standing( kFacWardens ) == FactionStanding::Friendly );

	factions.modifyReputation( kFacWardens, -100, true );
	CHECK( factions.reputation( kFacWardens ) == 100 );
	CHECK( factions.reputation( kFacMerchants ) == 40 );
	CHECK( factions.reputation( kFacRaiders ) == -40 );

	// 3B. Multi-stage Quest DAG (optional/required/fail objectives + automatic prerequisite unlock + cycle
	// reject).
	QuestDef q1{};
	q1.questId = 100u;
	q1.stageCount = 2u;
	q1.objectives[0] = QuestObjectiveDef{ 1u, 0u, ObjectiveKind::Required, 2 };
	q1.objectives[1] = QuestObjectiveDef{ 2u, 0u, ObjectiveKind::Optional, 1 };
	q1.objectives[2] = QuestObjectiveDef{ 3u, 1u, ObjectiveKind::Required, 1 };
	q1.objectiveCount = 3u;
	q1.onCompleteMutations[0] = WorldMutation{
		WorldMutationKind::SetFlag, true, fnv1aHash64( "q100_done" ), kInvalidId, kInvalidId, 0, 0.5f };
	q1.onCompleteCount = 1u;
	CHECK( quests.registerQuest( q1 ) == QuestError::None );

	QuestDef q2{};
	q2.questId = 200u;
	q2.stageCount = 1u;
	q2.prerequisiteQuestIds[0] = 100u;
	q2.prerequisiteCount = 1u;
	q2.objectives[0] = QuestObjectiveDef{ 10u, 0u, ObjectiveKind::Required, 1 };
	q2.objectiveCount = 1u;
	CHECK( quests.registerQuest( q2 ) == QuestError::None );
	CHECK( quests.status( 200u ) == QuestStatus::Locked );

	// Cycle prevention proof: self-loop and back-edge rejected.
	QuestDef qSelfCycle{};
	qSelfCycle.questId = 250u;
	qSelfCycle.stageCount = 1u;
	qSelfCycle.prerequisiteQuestIds[0] = 250u;
	qSelfCycle.prerequisiteCount = 1u;
	CHECK( quests.registerQuest( qSelfCycle ) == QuestError::PrerequisiteCycle );

	// Quest 300 tests FailCondition objective.
	QuestDef q3{};
	q3.questId = 300u;
	q3.stageCount = 1u;
	q3.objectives[0] = QuestObjectiveDef{ 20u, 0u, ObjectiveKind::Required, 1 };
	q3.objectives[1] = QuestObjectiveDef{ 21u, 0u, ObjectiveKind::FailCondition, 1 };
	q3.objectiveCount = 2u;
	q3.onFailMutations[0] = WorldMutation{
		WorldMutationKind::SetFlag, true, fnv1aHash64( "q300_failed" ), kInvalidId, kInvalidId, 0, 0.5f };
	q3.onFailCount = 1u;
	CHECK( quests.registerQuest( q3 ) == QuestError::None );
	CHECK( quests.startQuest( 300u ) == QuestError::None );
	CHECK( quests.progressObjective( 300u, 21u, 1, ctx ) == QuestError::None );
	CHECK( quests.status( 300u ) == QuestStatus::Failed );
	CHECK( bb.getFlag( "q300_failed", false ) == true );

	// Progress Quest 100 stage 0 Required without Optional -> advances to Stage 1 -> completes -> unlocks Quest
	// 200!
	CHECK( quests.startQuest( 100u ) == QuestError::None );
	CHECK( quests.progressObjective( 100u, 1u, 1, ctx ) == QuestError::None );
	CHECK( quests.activeStage( 100u ) == 0u );
	CHECK( quests.progressObjective( 100u, 1u, 1, ctx ) == QuestError::None );
	CHECK( quests.activeStage( 100u ) == 1u );
	CHECK( quests.progressObjective( 100u, 3u, 1, ctx ) == QuestError::None );
	CHECK( quests.status( 100u ) == QuestStatus::Completed );
	CHECK( bb.getFlag( "q100_done", false ) == true );
	CHECK( quests.status( 200u ) == QuestStatus::Available );

	// 3C. Branching dialogue predicates + skill-check roll + consequence mutations.
	DialogueNodeDef rootNode{};
	rootNode.nodeId = 1u;
	rootNode.speakerId = 10u;

	// Choice 1: gated by flag + int >= + factionRep >= + hasItem.
	DialogueChoiceDef gatedChoice{};
	gatedChoice.choiceId = 11u;
	gatedChoice.nextNodeId = 2u;
	gatedChoice.conditions[0] =
		WorldPredicate{ PredicateKind::FlagEquals, true, false, fnv1aHash64( "q100_done" ), 0u, 0 };
	gatedChoice.conditions[1] =
		WorldPredicate{ PredicateKind::IntAtLeast, true, false, fnv1aHash64( "speech" ), 0u, 15 };
	gatedChoice.conditions[2] =
		WorldPredicate{ PredicateKind::FactionRepAtLeast, true, false, 0ull, kFacWardens, 50 };
	gatedChoice.conditions[3] = WorldPredicate{ PredicateKind::HasItemAtLeast, true, false, 0ull, 77u, 1 };
	gatedChoice.conditionCount = 4u;
	gatedChoice.onSuccessMutations[0] =
		WorldMutation{ WorldMutationKind::AddFactionRep, true, 0ull, kFacWardens, kInvalidId, 100, 0.5f };
	gatedChoice.onSuccessCount = 1u;

	// Choice 2: deterministic skill check branching to node 3 (pass) or node 4 (fail).
	DialogueChoiceDef skillChoice{};
	skillChoice.choiceId = 12u;
	skillChoice.nextNodeId = 3u;
	skillChoice.failNextNodeId = 4u;
	skillChoice.hasSkillCheck = true;
	skillChoice.skillKeyHash = fnv1aHash64( "speech" );
	skillChoice.skillDifficulty = 120; // With speech = 10, max d100+10 = 110 < 120 => guaranteed fail!
	skillChoice.onSuccessMutations[0] = WorldMutation{
		WorldMutationKind::SetFlag, true, fnv1aHash64( "persuaded" ), kInvalidId, kInvalidId, 0, 0.5f };
	skillChoice.onSuccessCount = 1u;
	skillChoice.onFailMutations[0] = WorldMutation{
		WorldMutationKind::SetFlag, true, fnv1aHash64( "persuade_failed" ), kInvalidId, kInvalidId, 0, 0.5f };
	skillChoice.onFailCount = 1u;

	rootNode.choices[0] = gatedChoice;
	rootNode.choices[1] = skillChoice;
	rootNode.choiceCount = 2u;
	CHECK( dialogue.registerNode( rootNode ) );

	DialogueNodeDef passNode{};
	passNode.nodeId = 2u;
	passNode.onEnterMutations[0] = WorldMutation{
		WorldMutationKind::SetFlag, true, fnv1aHash64( "entered_node_2" ), kInvalidId, kInvalidId, 0, 0.5f };
	passNode.onEnterCount = 1u;
	CHECK( dialogue.registerNode( passNode ) );

	bb.setInt( "speech", 10 );
	std::array<uint32_t, 8> avail{};
	// Choice 11 hidden because speech=10 < 15 and item 77 missing.
	CHECK( dialogue.getAvailableChoices( 1u, ctx.asReadOnly(), avail ) == 1u );
	CHECK( avail[0] == 12u );

	DeterministicRng dlgRng( 4242ull );
	CHECK( dialogue.selectChoice( 1u, 11u, ctx, dlgRng ).error == DialogueError::ConditionNotMet );

	// Skill check fails deterministically and applies onFailMutations.
	const DialogueStepResult failRoll = dialogue.selectChoice( 1u, 12u, ctx, dlgRng );
	CHECK( static_cast<bool>( failRoll ) );
	CHECK( failRoll.skillCheckAttempted && !failRoll.skillCheckPassed );
	CHECK( failRoll.nextNodeId == 4u );
	CHECK( bb.getFlag( "persuade_failed", false ) == true );

	// Satisfy all 4 predicates => Choice 11 unlocks, transitions to node 2, applies faction spillover +
	// onEnter!
	bb.setInt( "speech", 25 );
	CHECK( inv.autoInsert( items, 77u, 1u, 1.0f ) == InventoryError::None );
	CHECK( dialogue.getAvailableChoices( 1u, ctx.asReadOnly(), avail ) == 2u );
	const DialogueStepResult okChoice = dialogue.selectChoice( 1u, 11u, ctx, dlgRng );
	CHECK( static_cast<bool>( okChoice ) );
	CHECK( okChoice.nextNodeId == 2u );
	CHECK( bb.getFlag( "entered_node_2", false ) == true );
	CHECK( factions.reputation( kFacWardens ) == 200 );
	CHECK( factions.reputation( kFacMerchants ) == 80 );

	std::cout << "[PASS] Suite 3: Narrative dialogue gating + skill check + Quest DAG + Faction spillover\n";
}

// Suite 4: Elasticity-driven supply/demand economy + restock mean-reversion + hierarchical pity/luck loot.
void testEconomyAndLootTables() {
	using namespace engine::gameplay::systems;

	EconomyConfig ecoCfg{};
	EconomySystem eco;
	eco.configure( ecoCfg, 0.25f );

	CHECK( eco.createMarket( 1u ) == EconomyError::None );
	CHECK( eco.createMarket( 2u ) == EconomyError::None );

	CommoditySpec ironSpec{ 10u, 1000, 50.0f, 50.0f, 0.85f, 0.15f };
	CHECK( eco.registerCommodity( 1u, ironSpec ) == EconomyError::None );
	CHECK( eco.registerCommodity( 2u, ironSpec ) == EconomyError::None );

	// 4A. Equilibrium price + spread non-arbitrage invariant.
	const MarketQuote qEq = eco.quote( 1u, 10u, 1u );
	CHECK( static_cast<bool>( qEq ) );
	CHECK( qEq.spotUnitPriceMinor == 1000 );
	CHECK( qEq.buyTotalPriceMinor > qEq.spotUnitPriceMinor );
	CHECK( qEq.sellTotalPriceMinor < qEq.spotUnitPriceMinor );

	// Insufficient funds check leaves stock untouched.
	const TradeReceipt broke = eco.buyFromMarket( 1u, 10u, 5u, 100 );
	CHECK( broke.error == EconomyError::InsufficientBuyerFunds );
	CHECK_NEAR( eco.currentStock( 1u, 10u ), 50.0f, 1e-5f );

	// Buying 30 units in Market 1 spikes local price while Market 2 remains unaffected.
	const TradeReceipt bought = eco.buyFromMarket( 1u, 10u, 30u, 1000000 );
	CHECK( static_cast<bool>( bought ) );
	CHECK_NEAR( bought.stockAfter, 20.0f, 1e-4f );
	const MarketQuote qM1Scarce = eco.quote( 1u, 10u, 1u );
	const MarketQuote qM2StillEq = eco.quote( 2u, 10u, 1u );
	const int64_t expectedScarceSpot =
		static_cast<int64_t>( std::llround( 1000.0 * std::pow( 51.0 / 21.0, 0.85 ) ) );
	CHECK( qM1Scarce.spotUnitPriceMinor == expectedScarceSpot );
	CHECK( qM1Scarce.spotUnitPriceMinor > 2000 );
	CHECK( qM2StillEq.spotUnitPriceMinor == 1000 );

	// Selling 80 units into Market 2 depresses local price.
	const TradeReceipt sold = eco.sellToMarket( 2u, 10u, 80u, 0 );
	CHECK( static_cast<bool>( sold ) );
	CHECK_NEAR( sold.stockAfter, 130.0f, 1e-4f );
	const MarketQuote qM2Glut = eco.quote( 2u, 10u, 1u );
	const int64_t expectedGlutSpot =
		static_cast<int64_t>( std::llround( 1000.0 * std::pow( 51.0 / 131.0, 0.85 ) ) );
	CHECK( qM2Glut.spotUnitPriceMinor == expectedGlutSpot );
	CHECK( qM2Glut.spotUnitPriceMinor < 500 );

	// Periodic restock mean-reversion moves both markets monotonically back toward equilibrium 50.
	for ( int i = 0; i < 160; ++i ) {
		eco.tick( 0.25f ); // 40s total, exp(-0.15 * 40) = exp(-6) ~= 0.00248
	}
	CHECK_NEAR( eco.currentStock( 1u, 10u ), 50.0f, 0.25f );
	CHECK_NEAR( eco.currentStock( 2u, 10u ), 50.0f, 0.25f );
	CHECK( std::llabs( eco.quote( 1u, 10u, 1u ).spotUnitPriceMinor - 1000 ) <= 5 );
	CHECK( std::llabs( eco.quote( 2u, 10u, 1u ).spotUnitPriceMinor - 1000 ) <= 5 );

	// 4B. Hierarchical seeded loot table with guaranteed drop, pity timer guarantee, and luck scaling.
	LootTableSystem loot;
	loot.configure( ecoCfg );

	// Child sub-table (table 20): drops Relic 7001.
	LootTableSpec subTable{};
	subTable.tableId = 20u;
	subTable.rollCount = 1u;
	subTable.entries[0] = LootEntrySpec{ false, false, LootRarity::Legendary, 7001u, 1.0f, 1u, 1u };
	subTable.entryCount = 1u;
	CHECK( loot.registerTable( subTable ) );

	// Main boss table (table 10): 1 guaranteed coin drop + 1 weighted roll with pity at roll 5!
	LootTableSpec bossTable{};
	bossTable.tableId = 10u;
	bossTable.rollCount = 1u;
	bossTable.pityRarityThreshold = LootRarity::Legendary;
	bossTable.pityThresholdRolls = 5u;
	bossTable.entries[0] = LootEntrySpec{ false, true, LootRarity::Common, 9001u, 1.0f, 5u, 5u }; // Guaranteed
	bossTable.entries[1] = LootEntrySpec{ false, false, LootRarity::Common, 1001u, 1.0e6f, 1u, 1u };
	bossTable.entries[2] =
		LootEntrySpec{ true, false, LootRarity::Legendary, 20u, 1.0e-6f, 1u, 1u }; // Sub-table!
	bossTable.entryCount = 3u;
	CHECK( loot.registerTable( bossTable ) );

	DeterministicRng lootRng( 77777ull );
	std::array<LootDrop, 8> drops{};
	bool hitPityLegendary = false;
	for ( int attempt = 1; attempt <= 5; ++attempt ) {
		const uint32_t n = loot.rollTable( 10u, 0.0f, lootRng, drops );
		CHECK( n == 2u );
		CHECK( drops[0].itemDefId == 9001u && drops[0].quantity == 5u && drops[0].fromGuaranteedPool );
		if ( drops[1].itemDefId == 7001u ) {
			CHECK( drops[1].rarity == LootRarity::Legendary );
			if ( attempt == 5 ) {
				CHECK( drops[1].fromPityGuarantee );
			}
			hitPityLegendary = true;
			break;
		}
	}
	CHECK( hitPityLegendary );
	CHECK( loot.pityMissCount( 10u ) == 0u );

	// Luck modifier statistical monotonicity proof (seeded deterministic 2000-trial A/B).
	LootTableSpec luckTable{};
	luckTable.tableId = 30u;
	luckTable.rollCount = 1u;
	luckTable.pityThresholdRolls = 0u;
	luckTable.entries[0] = LootEntrySpec{ false, false, LootRarity::Common, 1u, 80.0f, 1u, 1u };
	luckTable.entries[1] = LootEntrySpec{ false, false, LootRarity::Legendary, 2u, 10.0f, 1u, 1u };
	luckTable.entryCount = 2u;
	CHECK( loot.registerTable( luckTable ) );

	DeterministicRng rngLow( 2026ull );
	DeterministicRng rngHigh( 2026ull );
	uint32_t legLow = 0u;
	uint32_t legHigh = 0u;
	for ( int i = 0; i < 2000; ++i ) {
		if ( loot.rollTable( 30u, 0.0f, rngLow, drops ) == 1u && drops[0].rarity == LootRarity::Legendary ) {
			++legLow;
		}
		if ( loot.rollTable( 30u, 5.0f, rngHigh, drops ) == 1u && drops[0].rarity == LootRarity::Legendary ) {
			++legHigh;
		}
	}
	// Expected: low ~ 10/90 = 11.1% (~222), high ~ 60/140 = 42.9% (~857).
	CHECK( legHigh > legLow + 400u );

	std::cout
		<< "[PASS] Suite 4: Dynamic scarcity pricing + mean-reversion restock + pity & luck loot tables\n";
}

// Suite 5: Interactive Mechanism & Logic Puzzle Graph (gates, latches, timers, cycle-safe delay latch).
void testPuzzleGraph() {
	using namespace engine::gameplay::systems;

	PuzzleConfig puzCfg{};
	PuzzleGraph graph;
	graph.configure( puzCfg, 0.25f );

	// Mechanism chain: AND(KeyedLock, XOR(LeverA, LeverB)) -> SrLatch.Set; ResetLever -> SrLatch.Reset; SrLatch
	// -> Door.
	CHECK( graph.addNode( PuzzleNodeSpec{ 1u, PuzzleNodeKind::KeyedLock, false, 0.0f, 0.0f, 99u } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 2u, PuzzleNodeKind::Lever, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 3u, PuzzleNodeKind::Lever, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 4u, PuzzleNodeKind::XorGate, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 5u, PuzzleNodeKind::AndGate, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 6u, PuzzleNodeKind::Lever, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None ); // Reset lever
	CHECK( graph.addNode( PuzzleNodeSpec{ 7u, PuzzleNodeKind::SrLatch, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 8u, PuzzleNodeKind::Door, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );

	// PressurePlate -> TimerPulse(0.5s) -> Bridge; Counterweight(10kg) -> Trap.
	CHECK( graph.addNode( PuzzleNodeSpec{ 9u, PuzzleNodeKind::PressurePlate, false, 50.0f, 0.0f,
										  kInvalidId } ) == PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 10u, PuzzleNodeKind::TimerPulse, false, 0.0f, 0.5f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 11u, PuzzleNodeKind::Bridge, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 12u, PuzzleNodeKind::Counterweight, false, 10.0f, 0.0f,
										  kInvalidId } ) == PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 13u, PuzzleNodeKind::Trap, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );

	// Cycle-safe feedback loop: DelayLatch (20) -> NotGate (21) -> DelayLatch (20).
	CHECK( graph.addNode( PuzzleNodeSpec{ 20u, PuzzleNodeKind::DelayLatch, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );
	CHECK( graph.addNode( PuzzleNodeSpec{ 21u, PuzzleNodeKind::NotGate, false, 0.0f, 0.0f, kInvalidId } ) ==
		   PuzzleError::None );

	CHECK( graph.addEdge( PuzzleEdgeSpec{ 2u, 4u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 3u, 4u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 1u, 5u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 4u, 5u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 5u, 7u, 0u, false } ) == PuzzleError::None ); // Set
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 6u, 7u, 1u, false } ) == PuzzleError::None ); // Reset
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 7u, 8u, 0u, false } ) == PuzzleError::None );

	CHECK( graph.addEdge( PuzzleEdgeSpec{ 9u, 10u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 10u, 11u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 12u, 13u, 0u, false } ) == PuzzleError::None );

	CHECK( graph.addEdge( PuzzleEdgeSpec{ 20u, 21u, 0u, false } ) == PuzzleError::None );
	CHECK( graph.addEdge( PuzzleEdgeSpec{ 21u, 20u, 0u, false } ) == PuzzleError::None );

	const PuzzleEvaluationSummary initSum = graph.evaluateInstant();
	CHECK( !initSum.combinationalCycleDetected );
	CHECK( initSum.passesExecuted == 1u );
	CHECK( !graph.isNodeActive( 8u ) );

	// Wrong key rejected, right key unlocks KeyedLock.
	CHECK( graph.tryUnlockWithKey( 1u, 42u ) == PuzzleError::WrongKey );
	CHECK( !graph.isNodeActive( 1u ) );
	CHECK( graph.tryUnlockWithKey( 1u, 99u ) == PuzzleError::None );
	CHECK( graph.isNodeActive( 1u ) );
	CHECK( !graph.isNodeActive( 8u ) ); // XOR(0,0)=0 => Door still closed.

	// Flip LeverA => XOR(1,0)=1 => AND(1,1)=1 => SR Latch sets => Door opens instantaneously!
	CHECK( graph.setLever( 2u, true ) == PuzzleError::None );
	CHECK( graph.isNodeActive( 4u ) );
	CHECK( graph.isNodeActive( 5u ) );
	CHECK( graph.isNodeActive( 7u ) );
	CHECK( graph.isNodeActive( 8u ) );

	// Flip LeverB => XOR(1,1)=0 => AND=0, yet SR Latch holds Door OPEN!
	CHECK( graph.setLever( 3u, true ) == PuzzleError::None );
	CHECK( !graph.isNodeActive( 4u ) );
	CHECK( !graph.isNodeActive( 5u ) );
	CHECK( graph.isNodeActive( 8u ) );

	// Pulse ResetLever => SR Latch resets => Door closes!
	CHECK( graph.setLever( 6u, true ) == PuzzleError::None );
	CHECK( !graph.isNodeActive( 8u ) );

	// PressurePlate triggers TimerPulse -> Bridge extends and stays open after load removed until timer
	// expires.
	CHECK( graph.setPressureLoad( 9u, 60.0f ) == PuzzleError::None );
	CHECK( graph.isNodeActive( 11u ) );
	CHECK( graph.setPressureLoad( 9u, 0.0f ) == PuzzleError::None );
	CHECK( graph.isNodeActive( 11u ) );
	(void)graph.tick( 0.25f );
	CHECK( graph.isNodeActive( 11u ) );
	(void)graph.tick( 0.25f );
	CHECK( !graph.isNodeActive( 11u ) );

	// Counterweight balance window activates Trap only inside [10 - 0.01, 10 + 0.01].
	CHECK( graph.setPressureLoad( 12u, 9.5f ) == PuzzleError::None );
	CHECK( !graph.isNodeActive( 13u ) );
	CHECK( graph.setPressureLoad( 12u, 10.005f ) == PuzzleError::None );
	CHECK( graph.isNodeActive( 13u ) );
	CHECK( graph.setPressureLoad( 12u, 10.5f ) == PuzzleError::None );
	CHECK( !graph.isNodeActive( 13u ) );

	// Cycle-safe DelayLatch oscillator toggles deterministically on each tick without infinite loop.
	const bool d0 = graph.isNodeActive( 20u );
	(void)graph.tick( 0.016f );
	const bool d1 = graph.isNodeActive( 20u );
	(void)graph.tick( 0.016f );
	const bool d2 = graph.isNodeActive( 20u );
	CHECK( d1 == !d0 );
	CHECK( d2 == d0 );

	// Direct unlatched combinational cycle terminates safely within maxPropagationPasses.
	PuzzleGraph cycleGraph;
	cycleGraph.configure( puzCfg, 0.25f );
	CHECK( cycleGraph.addNode( PuzzleNodeSpec{ 30u, PuzzleNodeKind::NotGate, false, 0.0f, 0.0f,
											   kInvalidId } ) == PuzzleError::None );
	CHECK( cycleGraph.addNode( PuzzleNodeSpec{ 31u, PuzzleNodeKind::NotGate, false, 0.0f, 0.0f,
											   kInvalidId } ) == PuzzleError::None );
	CHECK( cycleGraph.addEdge( PuzzleEdgeSpec{ 30u, 31u, 0u, false } ) == PuzzleError::None );
	CHECK( cycleGraph.addEdge( PuzzleEdgeSpec{ 31u, 30u, 0u, false } ) == PuzzleError::None );
	const PuzzleEvaluationSummary cycSum = cycleGraph.evaluateInstant();
	CHECK( cycSum.combinationalCycleDetected );
	CHECK( cycSum.passesExecuted <= puzCfg.maxPropagationPasses );

	std::cout << "[PASS] Suite 5: Puzzle graph AND/XOR/NOT/SR-latch/DelayLatch/timers/locks/counterweight\n";
}

// Suite 6: Zero steady-state allocations in hot tick loops + adversarial NaN/Inf numeric safety.
void testZeroSteadyStateAllocsAndNumericSafety() {
	using namespace engine::core;
	using namespace engine::gameplay::systems;

	ConfigRegistry reg;
	auto cfgRes = BroadGameplaySystemsConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( cfgRes ) );
	if ( !cfgRes ) {
		return;
	}

	BroadGameplaySystemsWorld world( *cfgRes.value(), 2u );

	// Populate active workloads across all 5 subsystems before entering zero-alloc probe.
	const uint16_t tBurn = world.tagRegistry().registerTag( "State.Burning" );
	GameplayEffectSpec dot{};
	dot.effectId = 1u;
	dot.durationPolicy = EffectDurationPolicy::Infinite;
	dot.periodSec = 0.25f;
	dot.effectTag = tBurn;
	dot.modifiers[0] = AttributeModifierSpec{ 0u, ModifierOp::Additive, true, -1.0f, 0 };
	dot.modifierCount = 1u;
	CHECK( world.gasCatalog().registerEffect( dot ) );
	CHECK( world.gasActors()[0].attributes().defineAttribute( 0u, "Health", 1000.0f, 0.0f, 1000.0f ) );
	CHECK( world.gasActors()[0].applyEffect( 1u, 2u, world.gasCatalog(), world.tagRegistry() ) ==
		   EffectApplyStatus::Applied );

	CHECK( world.economy().createMarket( 1u ) == EconomyError::None );
	CHECK( world.economy().registerCommodity( 1u, CommoditySpec{ 1u, 500, 100.0f, 20.0f, 0.85f, 0.2f } ) ==
		   EconomyError::None );

	LootTableSpec lt{};
	lt.tableId = 1u;
	lt.rollCount = 2u;
	lt.entries[0] = LootEntrySpec{ false, false, LootRarity::Common, 1u, 10.0f, 1u, 2u };
	lt.entries[1] = LootEntrySpec{ false, false, LootRarity::Rare, 2u, 2.0f, 1u, 1u };
	lt.entryCount = 2u;
	CHECK( world.loot().registerTable( lt ) );

	CHECK( world.puzzle().addNode( PuzzleNodeSpec{ 1u, PuzzleNodeKind::DelayLatch, false, 0.0f, 0.0f,
												   kInvalidId } ) == PuzzleError::None );
	CHECK( world.puzzle().addNode( PuzzleNodeSpec{ 2u, PuzzleNodeKind::NotGate, false, 0.0f, 0.0f,
												   kInvalidId } ) == PuzzleError::None );
	CHECK( world.puzzle().addEdge( PuzzleEdgeSpec{ 1u, 2u, 0u, false } ) == PuzzleError::None );
	CHECK( world.puzzle().addEdge( PuzzleEdgeSpec{ 2u, 1u, 0u, false } ) == PuzzleError::None );
	(void)world.puzzle().evaluateInstant();

	// Warm-up tick.
	world.tick( 0.016f );

	std::array<LootDrop, 4> drops{};
	uint64_t steadyAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		for ( int i = 0; i < 500; ++i ) {
			world.tick( 0.016f );
			(void)world.economy().quote( 1u, 1u, 3u );
			(void)world.loot().rollTable( 1u, 1.5f, world.rng(), drops );
		}
		steadyAllocs = probe.allocations();
	}
	CHECK( steadyAllocs == 0ull );

	// Adversarial NaN / Inf / negative dt numeric safety check.
	const float kNan = std::numeric_limits<float>::quiet_NaN();
	const float kInf = std::numeric_limits<float>::infinity();
	world.tick( kNan );
	world.tick( kInf );
	world.tick( -kInf );
	world.tick( -5.0f );
	world.tick( 10000.0f );
	(void)world.loot().rollTable( 1u, kNan, world.rng(), drops );
	(void)world.loot().rollTable( 1u, kInf, world.rng(), drops );

	const float hp = world.gasActors()[0].attributes().currentValue( 0u );
	const float stock = world.economy().currentStock( 1u, 1u );
	const MarketQuote q = world.economy().quote( 1u, 1u, 1u );
	const float moveMult = world.inventory().movementSpeedMultiplier();
	CHECK( std::isfinite( hp ) && hp >= 0.0f && hp <= 1000.0f );
	CHECK( std::isfinite( stock ) && stock >= 0.0f );
	CHECK( std::isfinite( q.scarcityMultiplier ) && q.spotUnitPriceMinor >= 1 );
	CHECK( std::isfinite( moveMult ) && moveMult >= 0.25f && moveMult <= 1.0f );

	std::cout
		<< "[PASS] Suite 6: 0 steady-state allocs across 500 ticks + 0 NaN/Inf under adversarial inputs\n";
}

} // namespace

int main() {
	@autoreleasepool {
		testConfigOverridesZeroCostAndRng();
		testGameplayAbilitySystem();
		testInventoryAndCrafting();
		testNarrativeQuestsAndFactions();
		testEconomyAndLootTables();
		testPuzzleGraph();
		testZeroSteadyStateAllocsAndNumericSafety();
	}

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] BroadGameplaySystemsTest failed with " << gFailures << " error(s).\n";
		return 1;
	}
	std::cout << "[PASS] BroadGameplaySystemsTest: ALL 7 SUITES PASSED (0 failures).\n";
	return 0;
}
