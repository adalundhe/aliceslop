// Gameplay: trade, loot, packs, factions, puzzles and abilities, each of the systems one config covers.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Gameplay/Systems/BroadGameplaySystems.hpp"

using namespace engine::gameplay::systems;
namespace fx = engine::fx;

namespace {

// --- Trade --------------------------------------------------------------------------------------------

struct Trade {
	// Bought in one step, or sold when below zero.
	int32_t tradeUnits = 0;
};

struct Commodity {
	int64_t basePriceMinor = 1000;
	float targetStock = 50.f, initialStock = 50.f;
	int64_t walletMinor = 200000;
};

struct Market {
	EconomySystem economy;
	int64_t walletMinor = 0;
};

struct Traded {
	float stock = 0.f;
	int64_t spotUnitPriceMinor = 0, buyUnitPriceMinor = 0, sellUnitPriceMinor = 0;
	float scarcityMultiplier = 0.f;
	int64_t walletMinor = 0, tradeTotalMinor = 0;
	EconomyError error = EconomyError::None;
};

// --- Loot ---------------------------------------------------------------------------------------------

// The weights of the boss table's four rarities, and how long one may go without the rarest.
struct Table {
	float common = 800.f, uncommon = 150.f, rare = 45.f, legendary = 5.f;
	uint32_t pityThresholdRolls = 30;
	float luck = 0.f;
	uint64_t seed = 77777;
};

struct Chest {
	LootTableSystem loot;
	DeterministicRng rng;
};

struct Looted {
	LootRarity rarity = LootRarity::Common;
	bool fromPityGuarantee = false;
	uint32_t pityMissCount = 0, drops = 0;
	std::vector<LootDrop> dropped;
};

// --- A pack -------------------------------------------------------------------------------------------

struct Load {
	uint32_t rifles = 2, helmets = 1, crates = 1, ammo = 45, anvils = 0;
};

struct Pack {
	uint32_t instances = 0, refused = 0;
	// Why the first of those that did not go in was refused.
	InventoryError error = InventoryError::None;
	float totalWeightKg = 0.f, encumbranceRatio = 0.f, movementSpeedMultiplier = 0.f;
	bool overEncumbered = false;
	std::vector<InventoryItemInstance> items;
};

constexpr std::array<ItemDef, 5> itemDefs{ {
	{ 1u, 3u, 2u, true, 1u, 3.5f, 1u << 1u, 0ull, .8f },  // rifle
	{ 2u, 2u, 2u, true, 1u, 1.5f, 1u << 0u, 0ull, .7f },  // helmet
	{ 3u, 2u, 1u, false, 1u, 2.f, 0u, 0ull, .5f },		  // crate
	{ 4u, 1u, 1u, true, 30u, .05f, 0u, 0ull, .6f },		  // ammunition, thirty to a stack
	{ 5u, 1u, 1u, true, 1u, 15.f, 0u, 0ull, .5f },		  // anvil
} };

struct Packed {
	ItemCatalog catalog;
	SpatialInventory inventory;
	Pack told;
};

[[nodiscard]] Packed packed( const BroadGameplaySystemsConfig& config, const Load& in ) {
	Packed out;
	for ( const ItemDef& def : itemDefs )
		(void)out.catalog.registerItem( def );
	out.inventory.configure( config.inventory );
	const auto insert = [&]( uint32_t item, uint32_t quantity ) {
		if ( !quantity )
			return;
		if ( const InventoryError error = out.inventory.autoInsert( out.catalog, item, quantity, .8f ); error != InventoryError::None ) {
			++out.told.refused;
			if ( out.told.error == InventoryError::None )
				out.told.error = error;
		}
	};
	for ( uint32_t i = 0; i < in.rifles; ++i )
		insert( 1u, 1u );
	for ( uint32_t i = 0; i < in.helmets; ++i )
		insert( 2u, 1u );
	for ( uint32_t i = 0; i < in.crates; ++i )
		insert( 3u, 1u );
	insert( 4u, in.ammo );
	for ( uint32_t i = 0; i < in.anvils; ++i )
		insert( 5u, 1u );
	out.told.instances = out.inventory.activeInstanceCount();
	out.told.totalWeightKg = out.inventory.totalWeightKg();
	out.told.encumbranceRatio = out.inventory.encumbranceRatio();
	out.told.movementSpeedMultiplier = out.inventory.movementSpeedMultiplier();
	out.told.overEncumbered = out.inventory.isOverEncumbered();
	// Instances are numbered from one as they go in.
	for ( uint32_t id = 0; out.told.items.size() < out.told.instances && id < 4096; ++id )
		if ( const InventoryItemInstance* item = out.inventory.findInstance( id ) )
			out.told.items.push_back( *item );
	return out;
}

// --- Factions -----------------------------------------------------------------------------------------

struct Deed {
	int32_t reputationDelta = 200;
	// How the two others feel about the one it is done for, from -1 to 1.
	float merchantsAffinity = .8f, raidersAffinity = -.8f;
	bool enableSpillover = true;
};

struct Standings {
	int32_t wardens = 0, merchants = 0, raiders = 0;
	FactionStanding wardensStanding{}, merchantsStanding{}, raidersStanding{};
};

// --- A puzzle -----------------------------------------------------------------------------------------

struct Hands {
	bool leverA = false, leverB = false, resetLever = false, keyTurned = false;
	float plateLoadKg = 0.f, counterweightKg = 0.f;
};

struct Mechanism {
	float bridgeHoldSec = 1.f, plateThresholdKg = 50.f, counterweightTargetKg = 10.f;
};

struct Opened {
	bool xorGate = false, andGate = false, latch = false, door = false;
	bool plate = false, bridge = false, trap = false;
	PuzzleEvaluationSummary summary{};
};

enum Node : uint32_t { Lock = 1, LeverA, LeverB, Xor, And, Reset, Latch, Door, Plate, Pulse, Bridge, Weight, Trap };

// --- Abilities ----------------------------------------------------------------------------------------

struct Presses {
	bool heavy = false, evade = false, burn = false;
};

struct HeavyStrike {
	float costAmount = 30.f, cooldownSec = 2.f, castDurationSec = .4f, recoveryDurationSec = .3f, damage = 25.f;
	float burnPerStack = 10.f, burnDurationSec = 3.f, burnPeriodSec = 1.f;
	uint32_t burnMaxStacks = 3;
};

struct Actors {
	GasCatalog catalog;
	GameplayTagRegistry tags;
	GasActor caster, target;
	Presses held;

	explicit Actors( const BroadGameplaySystemsConfig& config ) : tags( config.gas.maxTags ) {}
};

struct Acted {
	AbilityPhase phase = AbilityPhase::Idle;
	float phaseRemainingSec = 0.f, cooldownRemainingSec = 0.f, mana = 0.f, targetHealth = 0.f;
	uint32_t burnStacks = 0;
	float burnRemainingSec = 0.f;
	// What the engine said to a press in this step, when there was one.
	AbilityActivateStatus activated = AbilityActivateStatus::Activated;
	EffectApplyStatus applied = EffectApplyStatus::Applied;
};

const orra::bench::Bound systems{ []( orra::bench::Bindings& bind ) {
	constexpr std::string_view header = "OrraMetal/Engine/Gameplay/Systems/BroadGameplaySystems.hpp";

	bind.at( header, "Supply-demand pricing, trade and restock" )
		.config<BroadGameplaySystemsConfig>()
		.input<Trade>()
		.input<Commodity>( "commodity" )
		.limit( "tradeUnits", -100, 100 )
		.limit( "commodity.targetStock", 1., 500. )
		.make( []( const BroadGameplaySystemsConfig& config, const Commodity& in ) {
			Market made;
			made.economy.configure( config.economy, config.maxDeltaTimeSec );
			(void)made.economy.createMarket( 1u );
			// Elasticity and restocking are the config's own.
			(void)made.economy.registerCommodity( 1u, { 10u, in.basePriceMinor, in.targetStock, in.initialStock, -1.f, -1.f } );
			made.walletMinor = in.walletMinor;
			return made;
		} )
		.step( []( Market& market, const Trade& in, float dt ) {
			Traded out;
			if ( in.tradeUnits ) {
				const TradeReceipt receipt =
					in.tradeUnits > 0 ? market.economy.buyFromMarket( 1u, 10u, uint32_t( in.tradeUnits ), market.walletMinor )
									  : market.economy.sellToMarket( 1u, 10u, uint32_t( -in.tradeUnits ), market.walletMinor );
				out.error = receipt.error;
				out.tradeTotalMinor = receipt.totalPriceMinor;
				market.walletMinor = receipt.remainingWalletMinor;
			}
			const MarketQuote quote = market.economy.quote( 1u, 10u, 1u );
			out.stock = market.economy.currentStock( 1u, 10u );
			out.spotUnitPriceMinor = quote.spotUnitPriceMinor;
			out.buyUnitPriceMinor = quote.buyTotalPriceMinor;
			out.sellUnitPriceMinor = quote.sellTotalPriceMinor;
			out.scarcityMultiplier = quote.scarcityMultiplier;
			out.walletMinor = market.walletMinor;
			market.economy.tick( dt );
			return out;
		} )
		// Thirty are bought at once, and a good while later eighty are sold.
		.over( "tradeUnits", { { 0., 0. }, { 2., 30. }, { 2.1, 0. }, { 20., -80. }, { 20.1, 0. } } )
		.during( 40., 10. );

	bind.at( header, "Weighted loot rolls with luck and pity", "Loot" )
		.config<BroadGameplaySystemsConfig>()
		.input<Table>()
		.limit( "common", 0., 2000. )
		.limit( "uncommon", 0., 2000. )
		.limit( "rare", 0., 2000. )
		.limit( "legendary", 0., 2000. )
		.limit( "pityThresholdRolls", 0, 200 )
		.limit( "luck", 0., 20. )
		.make( []( const BroadGameplaySystemsConfig& config, const Table& in ) {
			Chest made{ {}, DeterministicRng( in.seed ) };
			made.loot.configure( config.economy );
			LootTableSpec table;
			table.tableId = 10u;
			table.pityRarityThreshold = LootRarity::Legendary;
			table.pityThresholdRolls = in.pityThresholdRolls;
			table.entries[0] = { false, true, LootRarity::Common, 9001u, 1.f, 5u, 5u };
			table.entries[1] = { false, false, LootRarity::Common, 1001u, in.common, 1u, 3u };
			table.entries[2] = { false, false, LootRarity::Uncommon, 2001u, in.uncommon, 1u, 1u };
			table.entries[3] = { false, false, LootRarity::Rare, 3001u, in.rare, 1u, 1u };
			table.entries[4] = { false, false, LootRarity::Legendary, 7001u, in.legendary, 1u, 1u };
			table.entryCount = 5u;
			(void)made.loot.registerTable( table );
			return made;
		} )
		// One step is one roll. The first of its drops is the one everybody gets.
		.step( []( Chest& chest, const Table& in ) {
			std::array<LootDrop, 8> drops{};
			Looted out;
			out.drops = chest.loot.rollTable( 10u, in.luck, chest.rng, drops );
			out.dropped.assign( drops.begin(), drops.begin() + std::min<size_t>( out.drops, drops.size() ) );
			if ( out.drops > 1 ) {
				out.rarity = drops[1].rarity;
				out.fromPityGuarantee = drops[1].fromPityGuarantee;
			}
			out.pityMissCount = chest.loot.pityMissCount( 10u );
			return out;
		} )
		.during( 120., 1. );

	bind.at( header, "Grid inventory packing, weight and encumbrance", "Inventory" )
		.config<BroadGameplaySystemsConfig>()
		.input<Load>()
		.limit( "rifles", 0, 20 )
		.limit( "helmets", 0, 20 )
		.limit( "crates", 0, 20 )
		.limit( "ammo", 0, 900 )
		.limit( "anvils", 0, 6 )
		.answer( []( const Load& in, const BroadGameplaySystemsConfig& config ) { return packed( config, in ).told; } )
		.figure( []( const Load& in, const BroadGameplaySystemsConfig& config ) {
			const Packed pack = packed( config, in );
			orra::bench::Figure figure( "cells" );
			const double high = pack.inventory.gridHeight();
			figure.box( "ground", { 0., 0. }, { double( pack.inventory.gridWidth() ), high } );
			constexpr std::array<std::string_view, 5> tones{ "first", "second", "third", "fourth", "fifth" };
			constexpr std::array<std::string_view, 5> names{ "Rifle", "Helmet", "Crate", "Ammo", "Anvil" };
			for ( const InventoryItemInstance& item : pack.told.items ) {
				const ItemDef& def = itemDefs[item.itemDefId - 1];
				const double wide = item.rotated ? def.height : def.width, tall = item.rotated ? def.width : def.height;
				// Rows are counted from the top.
				figure.box( tones[item.itemDefId - 1], { item.gridX + .06, high - item.gridY - tall + .06 },
							{ item.gridX + wide - .06, high - item.gridY - .06 }, names[item.itemDefId - 1] );
			}
			return figure;
		} )
		.sweep( "ammo", 0, 900 );

	bind.at( header, "Faction reputation spillover to allies and enemies", "Factions" )
		.config<BroadGameplaySystemsConfig>()
		.input<Deed>()
		.limit( "merchantsAffinity", -1., 1. )
		.limit( "raidersAffinity", -1., 1. )
		.answer( []( const Deed& in, const BroadGameplaySystemsConfig& config ) {
			FactionSystem factions;
			factions.configure( config.narrative );
			factions.setRelation( 0u, 1u, in.merchantsAffinity, true );
			factions.setRelation( 0u, 2u, in.raidersAffinity, true );
			factions.modifyReputation( 0u, in.reputationDelta, in.enableSpillover );
			return Standings{ factions.reputation( 0u ), factions.reputation( 1u ), factions.reputation( 2u ),
							  factions.standing( 0u ),	 factions.standing( 1u ),	factions.standing( 2u ) };
		} )
		.sweep( "reputationDelta", -1500, 1500 );

	bind.at( header, "Logic gates, latch and timers of a mechanism", "Puzzle" )
		.config<BroadGameplaySystemsConfig>()
		.input<Hands>()
		.input<Mechanism>( "mechanism" )
		.limit( "plateLoadKg", 0., 200. )
		.limit( "counterweightKg", 0., 20. )
		// A key in a lock and one of two levers set a latch that opens a door. A plate holds a bridge out for a while,
		// and a weight that is just right springs a trap.
		.make( []( const BroadGameplaySystemsConfig& config, const Mechanism& in ) {
			PuzzleGraph graph;
			graph.configure( config.puzzle, config.maxDeltaTimeSec );
			const auto node = [&]( uint32_t id, PuzzleNodeKind kind, float threshold = 0.f, float seconds = 0.f, uint32_t key = kInvalidId ) {
				(void)graph.addNode( { id, kind, false, threshold, seconds, key } );
			};
			node( Lock, PuzzleNodeKind::KeyedLock, 0.f, 0.f, 99u );
			node( LeverA, PuzzleNodeKind::Lever );
			node( LeverB, PuzzleNodeKind::Lever );
			node( Xor, PuzzleNodeKind::XorGate );
			node( And, PuzzleNodeKind::AndGate );
			node( Reset, PuzzleNodeKind::Lever );
			node( Latch, PuzzleNodeKind::SrLatch );
			node( Door, PuzzleNodeKind::Door );
			node( Plate, PuzzleNodeKind::PressurePlate, in.plateThresholdKg );
			node( Pulse, PuzzleNodeKind::TimerPulse, 0.f, in.bridgeHoldSec );
			node( Bridge, PuzzleNodeKind::Bridge );
			node( Weight, PuzzleNodeKind::Counterweight, in.counterweightTargetKg );
			node( Trap, PuzzleNodeKind::Trap );
			const std::array<PuzzleEdgeSpec, 10> edges{ { { LeverA, Xor, 0u, false }, { LeverB, Xor, 0u, false },
														  { Lock, And, 0u, false }, { Xor, And, 0u, false },
														  { And, Latch, 0u, false }, { Reset, Latch, 1u, false },
														  { Latch, Door, 0u, false }, { Plate, Pulse, 0u, false },
														  { Pulse, Bridge, 0u, false }, { Weight, Trap, 0u, false } } };
			for ( const PuzzleEdgeSpec& edge : edges )
				(void)graph.addEdge( edge );
			return graph;
		} )
		.step( []( PuzzleGraph& graph, const Hands& in, float dt ) {
			(void)graph.setLever( LeverA, in.leverA );
			(void)graph.setLever( LeverB, in.leverB );
			(void)graph.setLever( Reset, in.resetLever );
			if ( in.keyTurned )
				(void)graph.tryUnlockWithKey( Lock, 99u );
			(void)graph.setPressureLoad( Plate, in.plateLoadKg );
			(void)graph.setPressureLoad( Weight, in.counterweightKg );
			Opened out;
			out.summary = graph.tick( dt );
			out.xorGate = graph.isNodeActive( Xor );
			out.andGate = graph.isNodeActive( And );
			out.latch = graph.isNodeActive( Latch );
			out.door = graph.isNodeActive( Door );
			out.plate = graph.isNodeActive( Plate );
			out.bridge = graph.isNodeActive( Bridge );
			out.trap = graph.isNodeActive( Trap );
			return out;
		} )
		.over( "keyTurned", { { 0., 0. }, { .5, 1. } } )
		.over( "leverA", { { 0., 0. }, { 1., 1. } } )
		.over( "leverB", { { 0., 0. }, { 2., 1. }, { 3.2, 0. } } )
		.over( "resetLever", { { 0., 0. }, { 2.6, 1. }, { 2.8, 0. } } )
		.over( "plateLoadKg", { { 1., 0. }, { 1., 60. }, { 1.4, 60. }, { 1.4, 0. } } )
		.over( "counterweightKg", { { 2., 9.5 }, { 3.6, 10.5 } } )
		.during( 4., 60. );

	bind.at( header, "Ability cast, cancel, cooldown and damage over time", "Abilities" )
		.config<BroadGameplaySystemsConfig>()
		.input<Presses>()
		.input<HeavyStrike>( "heavyStrike" )
		.limit( "heavyStrike.burnPeriodSec", .05, 5. )
		.limit( "heavyStrike.burnMaxStacks", 1, 10 )
		.make( []( const BroadGameplaySystemsConfig& config, const HeavyStrike& in ) {
			Actors made( config );
			constexpr uint16_t health = 0u, mana = 1u;
			const uint16_t attack = made.tags.registerTag( "Ability.Attack" );
			const uint16_t heavy = made.tags.registerTag( "Ability.Attack.Heavy" );
			const uint16_t evade = made.tags.registerTag( "Ability.Evade" );
			const uint16_t burning = made.tags.registerTag( "State.Burning" );
			GameplayEffectSpec damage;
			damage.effectId = 7u;
			damage.modifiers[0] = { health, ModifierOp::Additive, false, -in.damage, 0 };
			damage.modifierCount = 1u;
			(void)made.catalog.registerEffect( damage );
			GameplayEffectSpec burn;
			burn.effectId = 5u;
			burn.durationPolicy = EffectDurationPolicy::Duration;
			burn.stackingPolicy = EffectStackingPolicy::AggregateByTarget;
			burn.overflowPolicy = EffectStackOverflowPolicy::RejectWhenFull;
			burn.maxStacks = in.burnMaxStacks;
			burn.durationSec = in.burnDurationSec;
			burn.periodSec = in.burnPeriodSec;
			burn.effectTag = burning;
			burn.modifiers[0] = { health, ModifierOp::Additive, true, -in.burnPerStack, 0 };
			burn.modifierCount = 1u;
			(void)made.catalog.registerEffect( burn );
			GameplayAbilitySpec strike;
			strike.abilityId = 101u;
			strike.abilityTag = heavy;
			strike.costAttributeId = mana;
			strike.costAmount = in.costAmount;
			strike.cooldownSec = in.cooldownSec;
			strike.castDurationSec = in.castDurationSec;
			strike.recoveryDurationSec = in.recoveryDurationSec;
			strike.onCastCompleteEffectId = 7u;
			(void)made.catalog.registerAbility( strike );
			GameplayAbilitySpec dodge;
			dodge.abilityId = 103u;
			dodge.abilityTag = evade;
			dodge.recoveryDurationSec = .05f;
			dodge.cancelAbilitiesWithTags.set( attack );
			(void)made.catalog.registerAbility( dodge );
			made.caster.configure( 1u, config.gas, config.maxDeltaTimeSec );
			made.target.configure( 2u, config.gas, config.maxDeltaTimeSec );
			(void)made.caster.attributes().defineAttribute( mana, "Mana", 100.f, 0.f, 100.f );
			(void)made.target.attributes().defineAttribute( health, "Health", 200.f, 0.f, 200.f );
			(void)made.caster.grantAbility( 101u );
			(void)made.caster.grantAbility( 103u );
			return std::make_unique<Actors>( std::move( made ) );
		} )
		.step( []( Actors& actors, const Presses& in, float dt ) {
			Acted out;
			const Presses held = std::exchange( actors.held, in );
			if ( in.heavy && !held.heavy )
				out.activated = actors.caster.tryActivateAbility( 101u, actors.catalog, actors.tags, &actors.target );
			if ( in.evade && !held.evade )
				out.activated = actors.caster.tryActivateAbility( 103u, actors.catalog, actors.tags );
			if ( in.burn && !held.burn )
				out.applied = actors.target.applyEffect( 5u, 1u, actors.catalog, actors.tags );
			actors.caster.tick( dt, actors.catalog, actors.tags );
			actors.target.tick( dt, actors.catalog, actors.tags );
			const auto* strike = actors.caster.findAbilitySlot( 101u );
			out.phase = strike->phase;
			out.phaseRemainingSec = strike->phaseRemainingSec;
			out.cooldownRemainingSec = strike->cooldownRemainingSec;
			out.mana = actors.caster.attributes().currentValue( 1u );
			out.targetHealth = actors.target.attributes().currentValue( 0u );
			if ( const auto* burn = actors.target.findActiveEffect( 5u ) ) {
				out.burnStacks = burn->stacks;
				out.burnRemainingSec = burn->remainingSec;
			}
			return out;
		} )
		// The first strike is cut short by an evade, the second comes too soon and the third lands. Then it burns.
		.over( "heavy", { { 0., 0. }, { .5, 1. }, { .6, 0. }, { 1.5, 1. }, { 1.6, 0. }, { 2.6, 1. }, { 2.7, 0. } } )
		.over( "evade", { { 0., 0. }, { .7, 1. }, { .8, 0. } } )
		.over( "burn", { { 0., 0. }, { 3.5, 1. }, { 3.6, 0. }, { 4., 1. }, { 4.1, 0. } } )
		.during( 8., 60. );
} };

} // namespace
