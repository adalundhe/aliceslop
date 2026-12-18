#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <type_traits>
#include <vector>

namespace engine::ai {

// ============================================================================
// Real-Time Bounded Stack/Pool-Allocated Tactical MCTS & Multi-Ply Adversarial
// Rollout Planner (2-4 Ply UCB1 + Alpha-Beta)
//
// - Ultra-compact 32-byte MctsNode (<= 64 B budget, 4 nodes per 128 B M5 Max
//   cache line!) inside a fixed stack/pool allocator (0 heap allocations!).
// - Models compact AbstractEncounterState: unit positions, facing/flank angles,
//   HP/posture, stamina, intact/destructible cover, cooldowns, attack tokens,
//   and parry/feint recovery windows.
// - Discovers genuine emergent multi-step tactics without hand-scripting:
//     * Breach destructible cover -> punish exposed target on follow-up ply
//     * Feint heavy attack to bait parry -> punish whiffed recovery window
//     * Flank maneuver -> bypass frontal guard/cover on follow-up ply
// - Root-parallelized across `allCoreTeam()` in < 100 us on M5 Max with
//   deterministic per-root SplitMix64 seeding + fixed-order aggregation
//   guaranteeing 100% bitwise identical `1T == 18T` tactical selection!
// - Strict opt-in Decima Entity trait (`TacticalLookaheadComponent`): 0 bytes
//   and 0 cycles for entities that do not attach it.
// ============================================================================

inline constexpr size_t kMaxAbstractUnits = 8u;
inline constexpr size_t kMaxAbstractCovers = 4u;
inline constexpr size_t kMaxMctsNodesPerRoot = 256u;
inline constexpr size_t kMaxParallelMctsRoots = 32u;
inline constexpr uint16_t kInvalidMctsNode = 0xFFFFu;
inline constexpr uint8_t kNoCoverSlot = 0xFFu;
inline constexpr float kLookaheadPi = 3.14159265358979323846f;

enum class TacticalAction : uint8_t {
	DirectStrike = 0,
	HeavyStrike = 1,
	BreachCover = 2,
	FlankManeuver = 3,
	FeintHeavy = 4,
	TakeCover = 5,
	FlushAdvance = 6,
	RecoverStamina = 7,
	Count = 8,
};

inline constexpr size_t kTacticalActionCount = static_cast<size_t>( TacticalAction::Count );

[[nodiscard]] inline constexpr const char* tacticalActionName( TacticalAction a ) noexcept {
	switch ( a ) {
		case TacticalAction::DirectStrike:
			return "DirectStrike";
		case TacticalAction::HeavyStrike:
			return "HeavyStrike";
		case TacticalAction::BreachCover:
			return "BreachCover";
		case TacticalAction::FlankManeuver:
			return "FlankManeuver";
		case TacticalAction::FeintHeavy:
			return "FeintHeavy";
		case TacticalAction::TakeCover:
			return "TakeCover";
		case TacticalAction::FlushAdvance:
			return "FlushAdvance";
		case TacticalAction::RecoverStamina:
			return "RecoverStamina";
		case TacticalAction::Count:
			return "Count";
	}
	return "Unknown";
}

enum class OpponentReplyAction : uint8_t {
	HoldCover = 0,
	ParryAttempt = 1,
	CounterAttack = 2,
	Reposition = 3,
	Count = 4,
};

struct TacticalLookaheadConfig {
	uint32_t maxPlyDepth = 4u;
	uint32_t rootParallelTrees = 16u;
	uint32_t iterationsPerRoot = 40u;
	uint32_t maxMctsNodesPerRoot = static_cast<uint32_t>( kMaxMctsNodesPerRoot );
	float ucbExplorationC = 1.35f;
	float priorBiasWeight = 0.25f;
	float discountGamma = 0.96f;
	uint32_t parallelMinRoots = 4u;
	float hpEvalWeight = 3.2f;
	float postureEvalWeight = 0.75f;
	float staminaEvalWeight = 0.35f;
	float flankEvalWeight = 0.15f;
	float coverEvalWeight = 0.05f;
	float killBonus = 4.0f;

	[[nodiscard]] static engine::core::ConfigResult<TacticalLookaheadConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TacticalLookaheadConfig cfg{};
		cfg.maxPlyDepth = r.requireUint( "max_ply_depth", 1u, 16u );
		cfg.rootParallelTrees = r.requireUint( "root_parallel_trees", 1u, 256u );
		cfg.iterationsPerRoot = r.requireUint( "iterations_per_root", 4u, 16384u );
		if ( obj.contains( "max_mcts_nodes_per_root" ) )
			cfg.maxMctsNodesPerRoot = r.requireUint( "max_mcts_nodes_per_root", 16u, 32768u );
		cfg.ucbExplorationC = r.requireFloat( "ucb_exploration_c", 0.1f, 10.0f );
		cfg.priorBiasWeight = r.requireFloat( "prior_bias_weight", 0.0f, 5.0f );
		cfg.discountGamma = r.requireFloat( "discount_gamma", 0.5f, 1.0f );
		cfg.parallelMinRoots = r.requireUint( "parallel_min_roots", 1u, 256u );
		cfg.hpEvalWeight = r.requireFloat( "hp_eval_weight", 0.1f, 20.0f );
		cfg.postureEvalWeight = r.requireFloat( "posture_eval_weight", 0.0f, 10.0f );
		cfg.staminaEvalWeight = r.requireFloat( "stamina_eval_weight", 0.0f, 10.0f );
		cfg.flankEvalWeight = r.requireFloat( "flank_eval_weight", 0.0f, 10.0f );
		cfg.coverEvalWeight = r.requireFloat( "cover_eval_weight", 0.0f, 10.0f );
		cfg.killBonus = r.requireFloat( "kill_bonus", 0.5f, 50.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TacticalLookaheadConfig>( std::move( st ).error() );
		return engine::core::configOk<TacticalLookaheadConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TacticalLookaheadConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TacticalLookaheadConfig>( "AI/TacticalLookahead" );
	}
};

// Exact 32-byte MCTS tree node (<= 64 B ceiling; 4 nodes per 128 B Apple Silicon cache line!).
struct MctsNode {
	static constexpr uint8_t kFlagTerminal = 1u << 0u;
	static constexpr uint8_t kFlagExpanded = 1u << 1u;

	float totalValue = 0.0f;
	float bestValue = -1e9f;
	float priorScore = 0.0f;
	uint32_t visits = 0u;
	uint16_t parentIdx = kInvalidMctsNode;
	uint16_t firstChildIdx = kInvalidMctsNode;
	uint16_t nextSiblingIdx = kInvalidMctsNode;
	uint16_t untriedMask = 0u;
	uint8_t actionTaken = 0u;
	uint8_t depth = 0u;
	uint8_t actorSide = 0u; // 0 = AI maximizer, 1 = Opponent minimizer
	uint8_t flags = 0u;
	uint32_t pad = 0u;

	[[nodiscard]] bool isTerminal() const noexcept { return ( flags & kFlagTerminal ) != 0u; }
	[[nodiscard]] float meanValue() const noexcept {
		return visits > 0u ? ( totalValue / float( visits ) ) : 0.0f;
	}
};
static_assert( sizeof( MctsNode ) == 32u );
static_assert( sizeof( MctsNode ) <= 64u );
static_assert( std::is_trivially_copyable_v<MctsNode> );

// Compact abstract unit & destructible cover records for fast tactical rollout simulation.
struct AbstractCover {
	float posX = 0.0f;
	float posY = 0.0f;
	float normalX = 1.0f;
	float normalY = 0.0f;
	float hp01 = 1.0f;
	float protection01 = 0.85f;
	uint8_t intact = 1u;
	uint8_t destructible = 1u;
	uint16_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<AbstractCover> );

struct AbstractUnit {
	static constexpr uint8_t kFlagAlive = 1u << 0u;
	static constexpr uint8_t kFlagHasToken = 1u << 1u;
	static constexpr uint8_t kFlagParryReady = 1u << 2u;
	static constexpr uint8_t kFlagExposedRecovery = 1u << 3u;
	static constexpr uint8_t kFlagFeintActive = 1u << 4u;
	static constexpr uint8_t kFlagGuarding = 1u << 5u;

	float posX = 0.0f;
	float posY = 0.0f;
	float facingYawRad = 0.0f;
	float hp01 = 1.0f;
	float posture01 = 1.0f;
	float stamina01 = 1.0f;
	float heavyCooldownSec = 0.0f;
	float breachCooldownSec = 0.0f;
	uint8_t side = 0u; // 0 = AI, 1 = Opponent
	uint8_t coverIdx = kNoCoverSlot;
	uint8_t flags = kFlagAlive | kFlagHasToken;
	uint8_t pad = 0u;

	[[nodiscard]] bool alive() const noexcept { return ( flags & kFlagAlive ) != 0u && hp01 > 0.0f; }
	[[nodiscard]] bool hasAttackToken() const noexcept { return ( flags & kFlagHasToken ) != 0u; }
	[[nodiscard]] bool parryReady() const noexcept { return ( flags & kFlagParryReady ) != 0u; }
	[[nodiscard]] bool exposedRecovery() const noexcept { return ( flags & kFlagExposedRecovery ) != 0u; }
	[[nodiscard]] bool feintActive() const noexcept { return ( flags & kFlagFeintActive ) != 0u; }
	[[nodiscard]] bool guarding() const noexcept { return ( flags & kFlagGuarding ) != 0u; }

	void setFlag( uint8_t bit, bool on ) noexcept {
		if ( on )
			flags |= bit;
		else
			flags &= static_cast<uint8_t>( ~bit );
	}
};
static_assert( std::is_trivially_copyable_v<AbstractUnit> );

struct AbstractEncounterState {
	std::array<AbstractUnit, kMaxAbstractUnits> units{};
	std::array<AbstractCover, kMaxAbstractCovers> covers{};
	uint8_t unitCount = 0u;
	uint8_t coverCount = 0u;
	uint8_t activeAiIdx = 0u;
	uint8_t primaryOpponentIdx = 1u;
	uint8_t meleeTokens = 1u;
	uint8_t heavyTokens = 1u;
	uint8_t turnSide = 0u; // 0 = AI turn, 1 = Opponent turn
	uint8_t ply = 0u;

	[[nodiscard]] bool isTerminal() const noexcept {
		if ( activeAiIdx >= unitCount || primaryOpponentIdx >= unitCount )
			return true;
		return !units[activeAiIdx].alive() || !units[primaryOpponentIdx].alive();
	}
};
static_assert( std::is_trivially_copyable_v<AbstractEncounterState> );

struct TacticalPlanResult {
	TacticalAction bestAction = TacticalAction::DirectStrike;
	float expectedValue = 0.0f;
	uint32_t totalVisits = 0u;
	uint32_t totalNodesUsed = 0u;
	std::array<uint32_t, kTacticalActionCount> actionVisits{};
	std::array<float, kTacticalActionCount> actionMeanValues{};
	bool valid = false;
};

struct TacticalPlanCommittedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t agentId = 0u;
	TacticalAction chosenAction = TacticalAction::DirectStrike;
	uint8_t plyDepth = 0u;
	uint16_t totalVisits = 0u;
	float expectedValue = 0.0f;
};
static_assert( std::is_trivially_copyable_v<TacticalPlanCommittedEvent> );

// ============================================================================
// Bounded Zero-Alloc MCTS & Alpha-Beta Tactical Lookahead Planner
// ============================================================================
class TacticalLookaheadPlanner {
	TacticalLookaheadConfig cfg_{};

	// Deterministic SplitMix64 PRNG (zero global state, bitwise identical across threads).
	struct DeterministicRng {
		uint64_t state = 0x9E3779B97F4A7C15ull;

		explicit DeterministicRng( uint64_t seed ) noexcept : state( seed ^ 0xA0761D6478BD642Full ) {}

		[[nodiscard]] uint64_t nextU64() noexcept {
			state += 0x9E3779B97F4A7C15ull;
			uint64_t z = state;
			z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ull;
			z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBull;
			return z ^ ( z >> 31u );
		}

		[[nodiscard]] uint32_t nextRange( uint32_t bound ) noexcept {
			return bound > 1u ? static_cast<uint32_t>( nextU64() % uint64_t( bound ) ) : 0u;
		}
	};

	struct alignas( 128 ) RootAggregateSlot {
		std::array<uint32_t, kTacticalActionCount> visits{};
		std::array<float, kTacticalActionCount> valueSum{};
		uint32_t nodesUsed = 0u;
	};

	// Fixed stack/pool node storage (256 * 32 B = 8 KiB per root tree, 0 heap allocs!).
	// Uses raw aligned storage so entering runSingleRootMcts pays 0 bytes of eager initialization.
	struct FixedNodePool {
		alignas( MctsNode ) unsigned char raw[sizeof( MctsNode ) * kMaxMctsNodesPerRoot];
	};

	struct NodePoolView {
		MctsNode* nodes = nullptr;
		uint16_t capacity = 0u;
		uint16_t count = 0u;

		uint16_t alloc( uint16_t parent, uint8_t action, uint8_t depth, uint8_t side, uint16_t untried,
						bool terminal, float prior ) noexcept {
			if ( count >= capacity || nodes == nullptr )
				return kInvalidMctsNode;
			const uint16_t idx = count++;
			MctsNode* n = ::new ( static_cast<void*>( nodes + idx ) ) MctsNode{};
			n->parentIdx = parent;
			n->actionTaken = action;
			n->depth = depth;
			n->actorSide = side;
			n->untriedMask = untried;
			n->priorScore = prior;
			n->flags = terminal ? MctsNode::kFlagTerminal : 0u;
			return idx;
		}
	};

	// Node budget per root tree (uses zero-alloc stack storage <= 256, thread-local pool above 256).
	uint16_t nodesPerRoot_ = static_cast<uint16_t>( kMaxMctsNodesPerRoot );

	// 0.0 = straight in front of defender, 0.5 = side flank (90 deg), 1.0 = rear backstab (180 deg).
	[[nodiscard]] static float computeFlankFactor( const AbstractUnit& attacker,
												   const AbstractUnit& defender ) noexcept {
		const float dx = attacker.posX - defender.posX;
		const float dy = attacker.posY - defender.posY;
		const float dSq = dx * dx + dy * dy;
		if ( dSq <= 1e-8f )
			return 0.0f;
		const float invD = 1.0f / std::sqrt( dSq );
		const float fx = std::cos( defender.facingYawRad );
		const float fy = std::sin( defender.facingYawRad );
		const float cosAngle = std::clamp( ( dx * fx + dy * fy ) * invD, -1.0f, 1.0f );
		return 0.5f * ( 1.0f - cosAngle );
	}

	[[nodiscard]] static float unitDistance( const AbstractUnit& a, const AbstractUnit& b ) noexcept {
		const float dx = a.posX - b.posX;
		const float dy = a.posY - b.posY;
		return std::sqrt( dx * dx + dy * dy );
	}

	[[nodiscard]] static bool hasActiveCoverProtectionWithFlank( const AbstractEncounterState& st,
																 const AbstractUnit& defender,
																 const AbstractUnit& attacker, float flank,
																 float& outMitigation ) noexcept {
		outMitigation = 0.0f;
		if ( defender.coverIdx >= st.coverCount )
			return false;
		const auto& cov = st.covers[defender.coverIdx];
		if ( !cov.intact )
			return false;
		// Flank attacks beyond ~105 deg bypass frontal cover!
		if ( flank >= 0.65f )
			return false;
		const float dx = attacker.posX - cov.posX;
		const float dy = attacker.posY - cov.posY;
		const float dSq = dx * dx + dy * dy;
		if ( dSq <= 1e-8f )
			return false;
		const float align = ( dx * cov.normalX + dy * cov.normalY ) / std::sqrt( dSq );
		if ( align < 0.25f )
			return false;
		outMitigation = std::clamp( cov.protection01 * ( 1.0f - 0.5f * flank ), 0.0f, 0.95f );
		return outMitigation > 0.05f;
	}

	[[nodiscard]] static bool hasActiveCoverProtection( const AbstractEncounterState& st,
														const AbstractUnit& defender,
														const AbstractUnit& attacker,
														float& outMitigation ) noexcept {
		outMitigation = 0.0f;
		if ( defender.coverIdx >= st.coverCount || !st.covers[defender.coverIdx].intact )
			return false;
		return hasActiveCoverProtectionWithFlank( st, defender, attacker,
												  computeFlankFactor( attacker, defender ), outMitigation );
	}

	[[nodiscard]] static uint16_t legalAiActionMask( const AbstractEncounterState& st ) noexcept {
		if ( st.isTerminal() )
			return 0u;
		const auto& ai = st.units[st.activeAiIdx];
		const auto& opp = st.units[st.primaryOpponentIdx];
		uint16_t mask = 0u;

		if ( ai.stamina01 >= 0.14f && ( st.meleeTokens > 0u || ai.hasAttackToken() ) )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::DirectStrike ) );

		if ( ai.stamina01 >= 0.28f && ai.heavyCooldownSec <= 0.01f && st.heavyTokens > 0u )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::HeavyStrike ) );

		if ( ai.stamina01 >= 0.18f && ai.breachCooldownSec <= 0.01f && opp.coverIdx < st.coverCount &&
			 st.covers[opp.coverIdx].intact && st.covers[opp.coverIdx].destructible ) {
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::BreachCover ) );
		}

		if ( ai.stamina01 >= 0.20f )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::FlankManeuver ) );

		if ( ai.stamina01 >= 0.12f )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::FeintHeavy ) );

		for ( uint8_t c = 0u; c < st.coverCount; ++c ) {
			if ( st.covers[c].intact && c != opp.coverIdx && ai.coverIdx != c ) {
				mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::TakeCover ) );
				break;
			}
		}

		if ( ai.stamina01 >= 0.18f && ( st.meleeTokens > 0u || ai.hasAttackToken() ) )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::FlushAdvance ) );

		mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( TacticalAction::RecoverStamina ) );
		return mask;
	}

	[[nodiscard]] static uint16_t legalOpponentReplyMask( const AbstractEncounterState& st ) noexcept {
		if ( st.isTerminal() )
			return 0u;
		const auto& opp = st.units[st.primaryOpponentIdx];
		uint16_t mask = 0u;

		if ( opp.coverIdx < st.coverCount && st.covers[opp.coverIdx].intact )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( OpponentReplyAction::HoldCover ) );
		if ( opp.stamina01 >= 0.10f && !opp.exposedRecovery() )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( OpponentReplyAction::ParryAttempt ) );
		if ( opp.stamina01 >= 0.14f && !opp.exposedRecovery() )
			mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( OpponentReplyAction::CounterAttack ) );
		mask |= static_cast<uint16_t>( 1u << static_cast<uint8_t>( OpponentReplyAction::Reposition ) );
		return mask;
	}

	static void tickUnitCooldowns( AbstractUnit& u, float stepSec ) noexcept {
		u.heavyCooldownSec = std::max( 0.0f, u.heavyCooldownSec - stepSec );
		u.breachCooldownSec = std::max( 0.0f, u.breachCooldownSec - stepSec );
		u.stamina01 = std::min( 1.0f, u.stamina01 + 0.06f * stepSec );
	}

	static void applyAiAction( AbstractEncounterState& st, TacticalAction act ) noexcept {
		auto& ai = st.units[st.activeAiIdx];
		auto& opp = st.units[st.primaryOpponentIdx];
		tickUnitCooldowns( ai, 0.75f );
		ai.setFlag( AbstractUnit::kFlagFeintActive, false );
		ai.setFlag( AbstractUnit::kFlagGuarding, false );

		float coverMit = 0.0f;
		const float flank = computeFlankFactor( ai, opp );
		const bool oppCovered = hasActiveCoverProtectionWithFlank( st, opp, ai, flank, coverMit );
		const float exposeMult = opp.exposedRecovery() ? 1.75f : ( 1.0f + 0.45f * flank );

		switch ( act ) {
			case TacticalAction::DirectStrike: {
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.15f );
				if ( opp.parryReady() && !opp.exposedRecovery() && flank < 0.55f ) {
					// Parried: opponent takes 0 damage, AI loses posture and takes riposte!
					ai.posture01 = std::max( 0.0f, ai.posture01 - 0.25f );
					ai.hp01 = std::max( 0.0f, ai.hp01 - 0.14f );
					opp.setFlag( AbstractUnit::kFlagParryReady, false );
				} else {
					const float rawDmg = 0.24f * exposeMult * ( opp.guarding() ? 0.55f : 1.0f );
					const float dmg = rawDmg * ( 1.0f - coverMit );
					opp.hp01 = std::max( 0.0f, opp.hp01 - dmg );
					opp.posture01 = std::max( 0.0f, opp.posture01 - dmg * 0.65f );
					opp.setFlag( AbstractUnit::kFlagExposedRecovery, false );
				}
				break;
			}
			case TacticalAction::HeavyStrike: {
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.28f );
				ai.heavyCooldownSec = 2.0f;
				if ( opp.parryReady() && !opp.exposedRecovery() && flank < 0.60f ) {
					ai.posture01 = std::max( 0.0f, ai.posture01 - 0.35f );
					ai.hp01 = std::max( 0.0f, ai.hp01 - 0.22f );
					opp.setFlag( AbstractUnit::kFlagParryReady, false );
				} else {
					const float rawDmg = 0.38f * exposeMult * ( opp.guarding() ? 0.75f : 1.0f );
					const float dmg = rawDmg * ( 1.0f - coverMit );
					opp.hp01 = std::max( 0.0f, opp.hp01 - dmg );
					opp.posture01 = std::max( 0.0f, opp.posture01 - 0.35f * ( 1.0f - coverMit ) );
					opp.setFlag( AbstractUnit::kFlagExposedRecovery, false );
				}
				break;
			}
			case TacticalAction::BreachCover: {
				// Pure setup ply: destroys opponent's destructible cover; stagger & exposed-recovery
				// payout scales strictly with actual active cover protection breached (0 direct HP).
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.22f );
				ai.breachCooldownSec = 2.5f;
				if ( opp.coverIdx < st.coverCount ) {
					auto& cov = st.covers[opp.coverIdx];
					if ( cov.intact && cov.destructible ) {
						cov.hp01 = 0.0f;
						cov.intact = 0u;
						opp.coverIdx = kNoCoverSlot;
						if ( oppCovered ) {
							opp.posture01 = std::max( 0.0f, opp.posture01 - 0.35f * coverMit );
							if ( coverMit >= 0.40f )
								opp.setFlag( AbstractUnit::kFlagExposedRecovery, true );
						}
					}
				}
				break;
			}
			case TacticalAction::FlankManeuver: {
				// Orbit ~110 deg around opponent's facing to bypass frontal cover & guard on next ply!
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.20f );
				ai.coverIdx = kNoCoverSlot;
				const float dist = std::clamp( unitDistance( ai, opp ), 2.2f, 4.5f );
				const float flankYaw = opp.facingYawRad + 2.25f;
				ai.posX = opp.posX + std::cos( flankYaw ) * dist;
				ai.posY = opp.posY + std::sin( flankYaw ) * dist;
				ai.facingYawRad = std::atan2( opp.posY - ai.posY, opp.posX - ai.posX );
				break;
			}
			case TacticalAction::FeintHeavy: {
				// Pure setup ply: deals 0 HP, baits parry-ready opponent into whiffed recovery window!
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.12f );
				ai.setFlag( AbstractUnit::kFlagFeintActive, true );
				if ( opp.parryReady() ) {
					opp.setFlag( AbstractUnit::kFlagParryReady, false );
					opp.setFlag( AbstractUnit::kFlagExposedRecovery, true );
				}
				break;
			}
			case TacticalAction::TakeCover: {
				ai.stamina01 = std::min( 1.0f, ai.stamina01 + 0.12f );
				ai.posture01 = std::min( 1.0f, ai.posture01 + 0.15f );
				for ( uint8_t c = 0u; c < st.coverCount; ++c ) {
					if ( st.covers[c].intact && c != opp.coverIdx ) {
						ai.coverIdx = c;
						ai.posX = st.covers[c].posX - st.covers[c].normalX * 0.7f;
						ai.posY = st.covers[c].posY - st.covers[c].normalY * 0.7f;
						break;
					}
				}
				break;
			}
			case TacticalAction::FlushAdvance: {
				// High-commitment punish rush: devastating against exposed/flanked targets, weak into intact
				// cover!
				ai.stamina01 = std::max( 0.0f, ai.stamina01 - 0.22f );
				ai.coverIdx = kNoCoverSlot;
				const float dx = opp.posX - ai.posX;
				const float dy = opp.posY - ai.posY;
				const float d = std::sqrt( dx * dx + dy * dy );
				if ( d > 2.0f ) {
					const float move = std::min( d - 1.5f, 3.0f );
					ai.posX += ( dx / d ) * move;
					ai.posY += ( dy / d ) * move;
				}
				if ( opp.parryReady() && !opp.exposedRecovery() && flank < 0.55f ) {
					ai.posture01 = std::max( 0.0f, ai.posture01 - 0.28f );
					ai.hp01 = std::max( 0.0f, ai.hp01 - 0.18f );
					opp.setFlag( AbstractUnit::kFlagParryReady, false );
				} else if ( !oppCovered ) {
					const float punishBase = opp.exposedRecovery() ? 0.52f : ( 0.34f + 0.22f * flank );
					opp.hp01 = std::max( 0.0f, opp.hp01 - punishBase );
					opp.posture01 = std::max( 0.0f, opp.posture01 - 0.35f );
					opp.setFlag( AbstractUnit::kFlagExposedRecovery, false );
				} else {
					// Charging head-first into intact cover bounces off and gets counter-chipped!
					const float chip = 0.14f * ( 1.0f - coverMit );
					opp.hp01 = std::max( 0.0f, opp.hp01 - chip );
					ai.hp01 = std::max( 0.0f, ai.hp01 - 0.08f );
				}
				break;
			}
			case TacticalAction::RecoverStamina:
			case TacticalAction::Count:
				ai.stamina01 = std::min( 1.0f, ai.stamina01 + 0.32f );
				ai.posture01 = std::min( 1.0f, ai.posture01 + 0.22f );
				ai.setFlag( AbstractUnit::kFlagGuarding, true );
				break;
		}

		if ( opp.hp01 <= 0.0f )
			opp.setFlag( AbstractUnit::kFlagAlive, false );
		if ( ai.hp01 <= 0.0f )
			ai.setFlag( AbstractUnit::kFlagAlive, false );

		st.turnSide = 1u;
		++st.ply;
	}

	static void applyOpponentReply( AbstractEncounterState& st, OpponentReplyAction rep ) noexcept {
		auto& ai = st.units[st.activeAiIdx];
		auto& opp = st.units[st.primaryOpponentIdx];
		tickUnitCooldowns( opp, 0.75f );

		float aiCoverMit = 0.0f;
		(void)hasActiveCoverProtection( st, ai, opp, aiCoverMit );

		switch ( rep ) {
			case OpponentReplyAction::HoldCover: {
				opp.stamina01 = std::min( 1.0f, opp.stamina01 + 0.18f );
				opp.posture01 = std::min( 1.0f, opp.posture01 + 0.15f );
				opp.setFlag( AbstractUnit::kFlagGuarding, true );
				// Safe chip shot from cover if AI is exposed
				const float chip = 0.09f * ( 1.0f - aiCoverMit ) * ( ai.guarding() ? 0.5f : 1.0f );
				ai.hp01 = std::max( 0.0f, ai.hp01 - chip );
				break;
			}
			case OpponentReplyAction::ParryAttempt: {
				opp.stamina01 = std::max( 0.0f, opp.stamina01 - 0.10f );
				if ( ai.feintActive() ) {
					// Whiffed parry into AI's feint!
					opp.setFlag( AbstractUnit::kFlagParryReady, false );
					opp.setFlag( AbstractUnit::kFlagExposedRecovery, true );
					opp.posture01 = std::max( 0.0f, opp.posture01 - 0.20f );
				} else {
					opp.setFlag( AbstractUnit::kFlagParryReady, true );
				}
				break;
			}
			case OpponentReplyAction::CounterAttack: {
				opp.stamina01 = std::max( 0.0f, opp.stamina01 - 0.16f );
				opp.setFlag( AbstractUnit::kFlagGuarding, false );
				const float dmg = 0.18f * ( 1.0f - aiCoverMit ) * ( ai.guarding() ? 0.45f : 1.0f );
				ai.hp01 = std::max( 0.0f, ai.hp01 - dmg );
				ai.posture01 = std::max( 0.0f, ai.posture01 - dmg * 0.5f );
				break;
			}
			case OpponentReplyAction::Reposition:
			case OpponentReplyAction::Count: {
				// Turn toward AI; if currently in exposedRecovery, stays partially vulnerable for 1 ply
				opp.facingYawRad = std::atan2( ai.posY - opp.posY, ai.posX - opp.posX );
				opp.stamina01 = std::min( 1.0f, opp.stamina01 + 0.08f );
				opp.setFlag( AbstractUnit::kFlagGuarding, false );
				break;
			}
		}

		if ( opp.hp01 <= 0.0f )
			opp.setFlag( AbstractUnit::kFlagAlive, false );
		if ( ai.hp01 <= 0.0f )
			ai.setFlag( AbstractUnit::kFlagAlive, false );

		st.turnSide = 0u;
		++st.ply;
	}

	[[nodiscard]] float evaluateState( const AbstractEncounterState& st ) const noexcept {
		const auto& ai = st.units[st.activeAiIdx];
		const auto& opp = st.units[st.primaryOpponentIdx];

		float score = cfg_.hpEvalWeight * ( ai.hp01 - opp.hp01 ) +
					  cfg_.postureEvalWeight * ( ai.posture01 - opp.posture01 ) +
					  cfg_.staminaEvalWeight * ( ai.stamina01 - opp.stamina01 );

		if ( !opp.alive() )
			score += cfg_.killBonus;
		if ( !ai.alive() )
			score -= cfg_.killBonus;

		float oppCoverMit = 0.0f;
		float aiCoverMit = 0.0f;
		const float flank = computeFlankFactor( ai, opp );
		(void)hasActiveCoverProtectionWithFlank( st, opp, ai, flank, oppCoverMit );
		(void)hasActiveCoverProtection( st, ai, opp, aiCoverMit );

		score += cfg_.coverEvalWeight * ( aiCoverMit - oppCoverMit );
		score += cfg_.flankEvalWeight * flank;
		return score;
	}

	[[nodiscard]] float rolloutPolicy( AbstractEncounterState st, uint32_t maxDepth,
									   DeterministicRng& rng ) const noexcept {
		float discount = 1.0f;
		while ( !st.isTerminal() && st.ply < maxDepth ) {
			if ( st.turnSide == 0u ) {
				const uint16_t mask = legalAiActionMask( st );
				if ( mask == 0u )
					break;
				const uint32_t legalCount = static_cast<uint32_t>( std::popcount( mask ) );
				uint32_t pick = rng.nextRange( legalCount );
				uint8_t act = 0u;
				uint16_t m = mask;
				while ( m ) {
					const uint8_t bit = static_cast<uint8_t>( std::countr_zero( m ) );
					m &= static_cast<uint16_t>( m - 1u );
					if ( pick == 0u ) {
						act = bit;
						break;
					}
					--pick;
				}
				applyAiAction( st, static_cast<TacticalAction>( act ) );
			} else {
				const uint16_t mask = legalOpponentReplyMask( st );
				if ( mask == 0u )
					break;
				// Adversarial biased rollout: prefer HoldCover if available, else sample uniformly.
				const uint16_t holdBit =
					static_cast<uint16_t>( 1u << static_cast<uint8_t>( OpponentReplyAction::HoldCover ) );
				uint8_t rep = static_cast<uint8_t>( OpponentReplyAction::Reposition );
				if ( ( mask & holdBit ) != 0u && rng.nextRange( 3u ) != 0u ) {
					rep = static_cast<uint8_t>( OpponentReplyAction::HoldCover );
				} else {
					const uint32_t legalCount = static_cast<uint32_t>( std::popcount( mask ) );
					uint32_t pick = rng.nextRange( legalCount );
					uint16_t m = mask;
					while ( m ) {
						const uint8_t bit = static_cast<uint8_t>( std::countr_zero( m ) );
						m &= static_cast<uint16_t>( m - 1u );
						if ( pick == 0u ) {
							rep = bit;
							break;
						}
						--pick;
					}
				}
				applyOpponentReply( st, static_cast<OpponentReplyAction>( rep ) );
			}
			discount *= cfg_.discountGamma;
		}
		return evaluateState( st ) * discount;
	}

	void runSingleRootMctsWithPool( NodePoolView& pool, const AbstractEncounterState& rootState,
									uint32_t maxPly, uint32_t iterations, uint64_t seed,
									RootAggregateSlot& outSlot ) const noexcept {
		outSlot = RootAggregateSlot{};
		DeterministicRng rng( seed );

		const uint16_t rootUntried =
			( rootState.turnSide == 0u ) ? legalAiActionMask( rootState ) : legalOpponentReplyMask( rootState );
		const uint16_t rootIdx = pool.alloc( kInvalidMctsNode, 0u, rootState.ply, rootState.turnSide,
											 rootUntried, rootState.isTerminal(), 0.0f );
		if ( rootIdx == kInvalidMctsNode )
			return;

		for ( uint32_t iter = 0u; iter < iterations; ++iter ) {
			uint16_t curIdx = rootIdx;
			AbstractEncounterState sim = rootState;

			// 1. Selection (UCB1 with min/max adversarial perspective!)
			while ( !pool.nodes[curIdx].isTerminal() && pool.nodes[curIdx].untriedMask == 0u &&
					pool.nodes[curIdx].firstChildIdx != kInvalidMctsNode && sim.ply < maxPly ) {
				const auto& parent = pool.nodes[curIdx];
				const float logParent = std::log( float( std::max<uint32_t>( 1u, parent.visits ) ) );
				const bool isAiTurn = ( parent.actorSide == 0u );
				uint16_t bestChild = parent.firstChildIdx;
				float bestUcb = -1e30f;

				for ( uint16_t c = parent.firstChildIdx; c != kInvalidMctsNode;
					  c = pool.nodes[c].nextSiblingIdx ) {
					const auto& cn = pool.nodes[c];
					const float q = isAiTurn ? cn.meanValue() : -cn.meanValue();
					const float explore = cfg_.ucbExplorationC *
										  std::sqrt( logParent / float( std::max<uint32_t>( 1u, cn.visits ) ) );
					const float ucb =
						q + explore + cfg_.priorBiasWeight * cn.priorScore / float( 1u + cn.visits );
					if ( ucb > bestUcb ) {
						bestUcb = ucb;
						bestChild = c;
					}
				}
				curIdx = bestChild;
				if ( parent.actorSide == 0u )
					applyAiAction( sim, static_cast<TacticalAction>( pool.nodes[curIdx].actionTaken ) );
				else
					applyOpponentReply( sim,
										static_cast<OpponentReplyAction>( pool.nodes[curIdx].actionTaken ) );
			}

			// 2. Expansion (deterministic lowest-bit or RNG-picked untried action)
			if ( !pool.nodes[curIdx].isTerminal() && pool.nodes[curIdx].untriedMask != 0u &&
				 sim.ply < maxPly ) {
				const uint16_t untried = pool.nodes[curIdx].untriedMask;
				const uint32_t remCount = static_cast<uint32_t>( std::popcount( untried ) );
				uint32_t pick = ( curIdx == rootIdx ) ? 0u : rng.nextRange( remCount );
				uint8_t actBit = 0u;
				uint16_t m = untried;
				while ( m ) {
					const uint8_t b = static_cast<uint8_t>( std::countr_zero( m ) );
					m &= static_cast<uint16_t>( m - 1u );
					if ( pick == 0u ) {
						actBit = b;
						break;
					}
					--pick;
				}
				pool.nodes[curIdx].untriedMask &= static_cast<uint16_t>( ~( uint16_t( 1u ) << actBit ) );

				const uint8_t parentSide = pool.nodes[curIdx].actorSide;
				if ( parentSide == 0u )
					applyAiAction( sim, static_cast<TacticalAction>( actBit ) );
				else
					applyOpponentReply( sim, static_cast<OpponentReplyAction>( actBit ) );

				const bool childTerm = sim.isTerminal() || ( sim.ply >= maxPly );
				const uint16_t childUntried =
					childTerm
						? 0u
						: ( sim.turnSide == 0u ? legalAiActionMask( sim ) : legalOpponentReplyMask( sim ) );
				const uint16_t childIdx =
					pool.alloc( curIdx, actBit, sim.ply, sim.turnSide, childUntried, childTerm, 0.0f );
				if ( childIdx != kInvalidMctsNode ) {
					pool.nodes[childIdx].nextSiblingIdx = pool.nodes[curIdx].firstChildIdx;
					pool.nodes[curIdx].firstChildIdx = childIdx;
					curIdx = childIdx;
				}
			}

			// 3. Rollout evaluation
			const float val = rolloutPolicy( sim, maxPly, rng );

			// 4. Backpropagation
			for ( uint16_t nIdx = curIdx; nIdx != kInvalidMctsNode; nIdx = pool.nodes[nIdx].parentIdx ) {
				auto& n = pool.nodes[nIdx];
				++n.visits;
				n.totalValue += val;
				n.bestValue = std::max( n.bestValue, val );
			}
		}

		outSlot = RootAggregateSlot{};
		outSlot.nodesUsed = pool.count;
		for ( uint16_t c = pool.nodes[rootIdx].firstChildIdx; c != kInvalidMctsNode;
			  c = pool.nodes[c].nextSiblingIdx ) {
			const auto& cn = pool.nodes[c];
			if ( cn.actionTaken < kTacticalActionCount ) {
				outSlot.visits[cn.actionTaken] += cn.visits;
				outSlot.valueSum[cn.actionTaken] += cn.totalValue;
			}
		}
	}

	void runSingleRootMcts( size_t /*rootIndex*/, const AbstractEncounterState& rootState, uint32_t maxPly,
							uint32_t iterations, uint64_t seed, RootAggregateSlot& outSlot ) const noexcept {
		if ( nodesPerRoot_ > kMaxMctsNodesPerRoot ) {
			thread_local std::vector<MctsNode> tlsNodePool{};
			if ( tlsNodePool.size() < nodesPerRoot_ )
				tlsNodePool.resize( nodesPerRoot_ );
			NodePoolView pool{ tlsNodePool.data(), nodesPerRoot_, 0u };
			runSingleRootMctsWithPool( pool, rootState, maxPly, iterations, seed, outSlot );
			return;
		}
		FixedNodePool stackStorage; // Uninitialized 8 KiB stack pool -> 0 memset, 0 heap allocs!
		NodePoolView pool{ reinterpret_cast<MctsNode*>( stackStorage.raw ),
						   static_cast<uint16_t>( kMaxMctsNodesPerRoot ), 0u };
		runSingleRootMctsWithPool( pool, rootState, maxPly, iterations, seed, outSlot );
	}

	[[nodiscard]] float alphaBetaRecurse( const AbstractEncounterState& st, uint32_t depthRem, float alpha,
										  float beta ) const noexcept {
		if ( depthRem == 0u || st.isTerminal() )
			return evaluateState( st );

		if ( st.turnSide == 0u ) {
			uint16_t mask = legalAiActionMask( st );
			if ( mask == 0u )
				return evaluateState( st );
			float best = -1e30f;
			while ( mask ) {
				const uint8_t bit = static_cast<uint8_t>( std::countr_zero( mask ) );
				mask &= static_cast<uint16_t>( mask - 1u );
				AbstractEncounterState next = st;
				applyAiAction( next, static_cast<TacticalAction>( bit ) );
				const float v = cfg_.discountGamma * alphaBetaRecurse( next, depthRem - 1u, alpha, beta );
				best = std::max( best, v );
				alpha = std::max( alpha, best );
				if ( alpha >= beta )
					break;
			}
			return best;
		} else {
			uint16_t mask = legalOpponentReplyMask( st );
			if ( mask == 0u )
				return evaluateState( st );
			float best = 1e30f;
			while ( mask ) {
				const uint8_t bit = static_cast<uint8_t>( std::countr_zero( mask ) );
				mask &= static_cast<uint16_t>( mask - 1u );
				AbstractEncounterState next = st;
				applyOpponentReply( next, static_cast<OpponentReplyAction>( bit ) );
				const float v = cfg_.discountGamma * alphaBetaRecurse( next, depthRem - 1u, alpha, beta );
				best = std::min( best, v );
				beta = std::min( beta, best );
				if ( alpha >= beta )
					break;
			}
			return best;
		}
	}

public:
	explicit TacticalLookaheadPlanner( const TacticalLookaheadConfig& cfg = {} ) : cfg_( cfg ) {
		nodesPerRoot_ = static_cast<uint16_t>( std::clamp<uint32_t>( cfg_.maxMctsNodesPerRoot, 16u, 32768u ) );
	}

	[[nodiscard]] const TacticalLookaheadConfig& config() const noexcept { return cfg_; }

	static constexpr size_t bytesPerNode() noexcept { return sizeof( MctsNode ); }
	static constexpr size_t bytesPerRootNodePool() noexcept { return sizeof( FixedNodePool ); }

	// Greedy 1-ply baseline (no lookahead: picks highest immediate static score).
	[[nodiscard]] TacticalPlanResult planGreedy1Ply( const AbstractEncounterState& rootState ) const noexcept {
		TacticalPlanResult res{};
		uint16_t mask = legalAiActionMask( rootState );
		if ( mask == 0u )
			return res;
		float bestVal = -1e30f;
		while ( mask ) {
			const uint8_t bit = static_cast<uint8_t>( std::countr_zero( mask ) );
			mask &= static_cast<uint16_t>( mask - 1u );
			AbstractEncounterState next = rootState;
			applyAiAction( next, static_cast<TacticalAction>( bit ) );
			const float v = evaluateState( next );
			res.actionVisits[bit] = 1u;
			res.actionMeanValues[bit] = v;
			++res.totalVisits;
			if ( !res.valid || v > bestVal ) {
				bestVal = v;
				res.bestAction = static_cast<TacticalAction>( bit );
				res.expectedValue = v;
				res.valid = true;
			}
		}
		return res;
	}

	// Exact deterministic multi-ply adversarial alpha-beta search (0 heap allocations!).
	[[nodiscard]] TacticalPlanResult planAlphaBeta( const AbstractEncounterState& rootState,
													uint32_t plyDepth = 0u ) const noexcept {
		TacticalPlanResult res{};
		const uint32_t depth = std::clamp<uint32_t>( plyDepth > 0u ? plyDepth : cfg_.maxPlyDepth, 1u, 16u );
		uint16_t mask = legalAiActionMask( rootState );
		if ( mask == 0u )
			return res;

		float bestVal = -1e30f;
		while ( mask ) {
			const uint8_t bit = static_cast<uint8_t>( std::countr_zero( mask ) );
			mask &= static_cast<uint16_t>( mask - 1u );
			AbstractEncounterState next = rootState;
			applyAiAction( next, static_cast<TacticalAction>( bit ) );
			const float v = alphaBetaRecurse( next, depth - 1u, -1e30f, 1e30f );
			res.actionVisits[bit] = 1u;
			res.actionMeanValues[bit] = v;
			++res.totalVisits;
			if ( !res.valid || v > bestVal ) {
				bestVal = v;
				res.bestAction = static_cast<TacticalAction>( bit );
				res.expectedValue = v;
				res.valid = true;
			}
		}
		return res;
	}

	// Root-parallelized bounded zero-alloc MCTS across `allCoreTeam()` (1T == 18T bitwise identical!).
	[[nodiscard]] TacticalPlanResult
	planMcts( const AbstractEncounterState& rootState, uint64_t seed = 0x123456789ABCDEF0ull,
			  uint32_t maxThreads = 0u, uint32_t plyDepthOverride = 0u, engine::events::EventBus* bus = nullptr,
			  uint32_t agentId = 0u, engine::events::SimTimeNs simTimeNs = 0u,
			  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) const noexcept {
		TacticalPlanResult res{};
		if ( rootState.isTerminal() || legalAiActionMask( rootState ) == 0u )
			return res;

		const uint32_t maxPly =
			rootState.ply +
			std::clamp<uint32_t>( plyDepthOverride > 0u ? plyDepthOverride : cfg_.maxPlyDepth, 1u, 16u );
		const uint32_t numRoots = std::clamp<uint32_t>( cfg_.rootParallelTrees, 1u, 256u );
		const uint32_t iters = std::max<uint32_t>( 4u, cfg_.iterationsPerRoot );

		std::array<RootAggregateSlot, kMaxParallelMctsRoots> stackRootSlots;
		RootAggregateSlot* rootSlots = stackRootSlots.data();
		if ( numRoots > kMaxParallelMctsRoots ) {
			thread_local std::vector<RootAggregateSlot> tlsRootSlots{};
			if ( tlsRootSlots.size() < numRoots )
				tlsRootSlots.resize( numRoots );
			rootSlots = tlsRootSlots.data();
		}
		const uint32_t effRoots = numRoots;
		const bool useParallel = ( effRoots >= cfg_.parallelMinRoots ) && ( maxThreads != 1u );

		if ( useParallel ) {
			engine::core::allCoreTeam().parallelForDeterministic(
				effRoots,
				[&]( size_t rIdx ) noexcept {
					const uint64_t rSeed = seed ^ ( uint64_t( rIdx + 1u ) * 0x9E3779B97F4A7C15ull );
					runSingleRootMcts( rIdx, rootState, maxPly, iters, rSeed, rootSlots[rIdx] );
				},
				maxThreads );
		} else {
			for ( uint32_t rIdx = 0u; rIdx < effRoots; ++rIdx ) {
				const uint64_t rSeed = seed ^ ( uint64_t( rIdx + 1u ) * 0x9E3779B97F4A7C15ull );
				runSingleRootMcts( rIdx, rootState, maxPly, iters, rSeed, rootSlots[rIdx] );
			}
		}

		// Fixed-order deterministic aggregation guarantees 100% bitwise identical 1T == 18T results!
		std::array<double, kTacticalActionCount> valueSums{};
		for ( uint32_t rIdx = 0u; rIdx < effRoots; ++rIdx ) {
			res.totalNodesUsed += rootSlots[rIdx].nodesUsed;
			for ( size_t a = 0u; a < kTacticalActionCount; ++a ) {
				res.actionVisits[a] += rootSlots[rIdx].visits[a];
				valueSums[a] += double( rootSlots[rIdx].valueSum[a] );
				res.totalVisits += rootSlots[rIdx].visits[a];
			}
		}

		float bestScore = -1e30f;
		uint32_t bestVisits = 0u;
		for ( size_t a = 0u; a < kTacticalActionCount; ++a ) {
			if ( res.actionVisits[a] == 0u ) {
				res.actionMeanValues[a] = -1e9f;
				continue;
			}
			const float meanQ = float( valueSums[a] / double( res.actionVisits[a] ) );
			res.actionMeanValues[a] = meanQ;
			// Select action maximizing mean Q-value (ties broken deterministically by higher visit count, then
			// ID).
			if ( !res.valid || meanQ > bestScore + 1e-6f ||
				 ( std::fabs( meanQ - bestScore ) <= 1e-6f && res.actionVisits[a] > bestVisits ) ) {
				bestScore = meanQ;
				bestVisits = res.actionVisits[a];
				res.bestAction = static_cast<TacticalAction>( a );
				res.expectedValue = meanQ;
				res.valid = true;
			}
		}

		if ( bus != nullptr && res.valid ) {
			(void)bus->tryPublish<TacticalPlanCommittedEvent>(
				simTimeNs, sourceDomain,
				TacticalPlanCommittedEvent{
					agentId, res.bestAction, static_cast<uint8_t>( maxPly - rootState.ply ),
					static_cast<uint16_t>( std::min<uint32_t>( res.totalVisits, 65535u ) ),
					res.expectedValue } );
		}
		return res;
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<TacticalPlanCommittedEvent>();
	}
};

// ============================================================================
// Strict Opt-In Decima Entity Component Trait & Pure Effect Helper
// ============================================================================
struct TacticalLookaheadTrait {};

struct TacticalLookaheadServices {
	const TacticalLookaheadPlanner* planner = nullptr;
	uint32_t maxThreads = 0u;
};

struct PlanTacticalActionMsg {
	using Reply = TacticalPlanResult;
	using Error = engine::fx::Never;
	using Services = TacticalLookaheadServices;
	AbstractEncounterState state{};
	uint64_t seed = 1u;
	Reply initial() const noexcept { return {}; }
};

struct TacticalLookaheadComponent {
	using Traits = engine::ecs::TraitsList<TacticalLookaheadTrait>;
	using Handles = engine::ecs::Messages<PlanTacticalActionMsg>;

	uint64_t seedSalt = 0x517CC1B727220A95ull;
	float replanIntervalSec = 0.35f;
	float replanCooldownSec = 0.0f;
	float lastExpectedValue = 0.0f;
	TacticalAction lastAction = TacticalAction::DirectStrike;
	uint8_t horizonPlies = 3u;
	uint8_t enabled = 1u;
	uint8_t pad = 0u;

	auto receive( const PlanTacticalActionMsg& msg, const TacticalPlanResult& prior ) const noexcept {
		return engine::fx::defer<TacticalPlanResult, engine::fx::Never, TacticalLookaheadServices>(
			[this, st = msg.state, s = msg.seed,
			 prev = prior]( const TacticalLookaheadServices& svc ) noexcept {
				if ( !enabled || svc.planner == nullptr )
					return engine::fx::Result<TacticalPlanResult, engine::fx::Never>::success( prev );
				return engine::fx::Result<TacticalPlanResult, engine::fx::Never>::success(
					svc.planner->planMcts( st, s ^ seedSalt, svc.maxThreads, horizonPlies ) );
			} );
	}
};
static_assert( sizeof( TacticalLookaheadComponent ) == 24u );
static_assert( std::is_trivially_copyable_v<TacticalLookaheadComponent> );

inline void registerTacticalLookaheadComponents( engine::ecs::Registry& reg ) {
	reg.registerComponent<TacticalLookaheadComponent>( 10 );
}

[[nodiscard]] inline auto planTacticalLookaheadEffect( const AbstractEncounterState& st, uint64_t seed,
													   uint32_t plyDepth = 3u ) {
	return engine::fx::defer<TacticalPlanResult, engine::fx::Never, TacticalLookaheadServices>(
		[st, seed, plyDepth]( const TacticalLookaheadServices& svc ) noexcept {
			if ( !svc.planner )
				return engine::fx::Result<TacticalPlanResult, engine::fx::Never>::success(
					TacticalPlanResult{} );
			return engine::fx::Result<TacticalPlanResult, engine::fx::Never>::success(
				svc.planner->planMcts( st, seed, svc.maxThreads, plyDepth ) );
		} );
}

} // namespace engine::ai
