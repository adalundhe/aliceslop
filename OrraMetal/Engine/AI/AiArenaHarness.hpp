#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::ai {

using engine::core::V3;

// ============================================================================
// Headless 1,000x-Real-Time 18-Core AI Self-Play, Balance & Behavioral
// Regression Arena Harness
//
// - Strictly opt-in & zero forced coupling: runs standalone via clean value
//   types, optional Decima Entity `ArenaParticipantComponent`, EventBus events,
//   `fx::Effect` helpers, and pluggable custom scenario step hooks.
// - Concurrently simulates N seeded squad / stealth / boss / rout-rally
//   encounters across all 18 M5 Max cores (`allCoreTeam().parallelForDeterministic`)
//   with ZERO steady-state heap allocations and exact bitwise `1T == 18T`
//   deterministic replay digests!
// - Automated behavioral defect detectors:
//     * Stuck agent (wants movement but low displacement over sliding window)
//     * Oscillating agent (rapid heading reversals without net progress)
//     * Unfair frame-1 / simultaneous dogpile violation (> max attack tokens)
//     * Infinite pacing stall (frozen phase / zero combat progress)
//     * Broken retreat/rally loop (morale state ping-pong lacking hysteresis)
//     * Non-finite state guard (NaN / Inf)
// - Reports balance distributions (win rate, mean/p50/p90 TTK), simulated
//   ticks/sec & real-time speed multiplier, and CI regression digest!
// ============================================================================

inline constexpr size_t kArenaMaxAgentsPerEncounter = 16u;

enum class ArenaScenarioKind : uint8_t {
	SquadSkirmish = 0,
	StealthPatrol = 1,
	BossDuel = 2,
	MoraleRoutAndRally = 3,
};

[[nodiscard]] inline constexpr const char* arenaScenarioName( ArenaScenarioKind k ) noexcept {
	switch ( k ) {
		case ArenaScenarioKind::SquadSkirmish:
			return "SquadSkirmish";
		case ArenaScenarioKind::StealthPatrol:
			return "StealthPatrol";
		case ArenaScenarioKind::BossDuel:
			return "BossDuel";
		case ArenaScenarioKind::MoraleRoutAndRally:
			return "MoraleRoutAndRally";
	}
	return "Unknown";
}

enum class ArenaWinner : uint8_t {
	Draw = 0,
	Player = 1,
	AiSquad = 2,
	Timeout = 3,
};

namespace arena_defect {
inline constexpr uint32_t kNone = 0u;
inline constexpr uint32_t kStuckAgent = 1u << 0u;
inline constexpr uint32_t kOscillatingAgent = 1u << 1u;
inline constexpr uint32_t kFrame1Dogpile = 1u << 2u;
inline constexpr uint32_t kInfinitePacingStall = 1u << 3u;
inline constexpr uint32_t kBrokenRetreatRallyLoop = 1u << 4u;
inline constexpr uint32_t kNonFiniteState = 1u << 5u;
} // namespace arena_defect

namespace arena_inject {
inline constexpr uint32_t kNone = 0u;
inline constexpr uint32_t kStuckAgent = 1u << 0u;
inline constexpr uint32_t kOscillatingAgent = 1u << 1u;
inline constexpr uint32_t kFrame1Dogpile = 1u << 2u;
inline constexpr uint32_t kPacingStall = 1u << 3u;
inline constexpr uint32_t kBrokenRallyLoop = 1u << 4u;
} // namespace arena_inject

// ============================================================================
// Opt-In Decima Entity Component Trait (0 Bytes/Cycles Unless Attached)
// ============================================================================
struct ArenaParticipantTrait {};

struct ArenaParticipantComponent {
	using Traits = engine::ecs::TraitsList<ArenaParticipantTrait>;

	uint32_t actorId = 0u;
	uint32_t encounterIndex = 0u;
	uint16_t teamId = 0u;
	uint8_t roleKind = 0u;
	uint8_t flags = 0u;
};
static_assert( sizeof( ArenaParticipantComponent ) == 12u );
static_assert( std::is_trivially_copyable_v<ArenaParticipantComponent> );

// ============================================================================
// Typed Cross-System EventBus Events
// ============================================================================
struct ArenaDefectDetectedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t encounterIndex = 0u;
	uint32_t offendingAgentId = 0u;
	uint32_t defectMask = arena_defect::kNone;
	uint32_t detectedAtTick = 0u;
	uint64_t encounterSeed = 0u;
};
static_assert( std::is_trivially_copyable_v<ArenaDefectDetectedEvent> );

struct ArenaBatchCompletedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t totalEncounters = 0u;
	uint32_t totalDefectEncounters = 0u;
	float playerWinRate01 = 0.0f;
	float meanTtkSec = 0.0f;
	uint64_t totalSimTicks = 0u;
	uint64_t replayDigest = 0u;
};
static_assert( std::is_trivially_copyable_v<ArenaBatchCompletedEvent> );

// ============================================================================
// Strict Mirrored Configuration Schema
// ============================================================================
struct AiArenaHarnessConfig {
	uint32_t maxEncountersPerBatch = 1024u;
	float fixedDtSec = 0.05f;			  // 20 Hz headless AI decision tick
	uint32_t maxTicksPerEncounter = 600u; // 30 seconds simulated time per encounter
	uint32_t maxSimultaneousAttacks = 2u;
	uint32_t dogpileEarlyTicks = 2u;
	float dogpileWindowSec = 0.25f;
	float stuckWindowSec = 2.0f;
	float stuckMinDisplacementM = 0.35f;
	float oscillationWindowSec = 2.0f;
	uint32_t oscillationReversalLimit = 5u;
	float oscillationMinNetProgressM = 0.65f;
	float pacingStallLimitSec = 10.0f;
	float retreatRallyWindowSec = 4.0f;
	uint32_t maxRetreatRallyTransitions = 4u;
	float defaultArenaRadiusM = 24.0f;
	uint32_t parallelMinEncounters = 4u;
	uint32_t maxAgentsPerEncounter = static_cast<uint32_t>( kArenaMaxAgentsPerEncounter );

	[[nodiscard]] static engine::core::ConfigResult<AiArenaHarnessConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AiArenaHarnessConfig cfg{};
		cfg.maxEncountersPerBatch = r.requireUint( "max_encounters_per_batch", 1u, 1048576u );
		cfg.fixedDtSec = r.requireFloat( "fixed_dt_sec", 0.005f, 0.25f );
		cfg.maxTicksPerEncounter = r.requireUint( "max_ticks_per_encounter", 10u, 10000000u );
		cfg.maxSimultaneousAttacks = r.requireUint( "max_simultaneous_attacks", 1u, 256u );
		cfg.dogpileEarlyTicks = r.requireUint( "dogpile_early_ticks", 1u, 1000u );
		cfg.dogpileWindowSec = r.requireFloat( "dogpile_window_sec", 0.05f, 5.0f );
		cfg.stuckWindowSec = r.requireFloat( "stuck_window_sec", 0.25f, 30.0f );
		cfg.stuckMinDisplacementM = r.requireFloat( "stuck_min_displacement_m", 0.02f, 10.0f );
		cfg.oscillationWindowSec = r.requireFloat( "oscillation_window_sec", 0.25f, 30.0f );
		cfg.oscillationReversalLimit = r.requireUint( "oscillation_reversal_limit", 2u, 10000u );
		cfg.oscillationMinNetProgressM = r.requireFloat( "oscillation_min_net_progress_m", 0.05f, 10.0f );
		cfg.pacingStallLimitSec = r.requireFloat( "pacing_stall_limit_sec", 1.0f, 120.0f );
		cfg.retreatRallyWindowSec = r.requireFloat( "retreat_rally_window_sec", 0.5f, 60.0f );
		cfg.maxRetreatRallyTransitions = r.requireUint( "max_retreat_rally_transitions", 2u, 10000u );
		cfg.defaultArenaRadiusM = r.requireFloat( "default_arena_radius_m", 4.0f, 500.0f );
		cfg.parallelMinEncounters = r.requireUint( "parallel_min_encounters", 1u, 65536u );
		if ( obj.contains( "max_agents_per_encounter" ) )
			cfg.maxAgentsPerEncounter = r.requireUint( "max_agents_per_encounter", 1u, 256u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AiArenaHarnessConfig>( std::move( st ).error() );
		return engine::core::configOk<AiArenaHarnessConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AiArenaHarnessConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AiArenaHarnessConfig>( "AI/AiArenaHarness" );
	}
};

// ============================================================================
// Encounter Spec, Compact Outcome Record & Batch Regression Report
// ============================================================================
struct ArenaEncounterSpec {
	ArenaScenarioKind scenario = ArenaScenarioKind::SquadSkirmish;
	uint32_t enemyCount = 4u;
	float playerMaxHp = 100.0f;
	float enemyMaxHp = 45.0f;
	float playerDps = 26.0f;
	float enemyAttackDamage = 11.0f;
	float enemyMoveSpeedMps = 4.2f;
	float playerMoveSpeedMps = 4.8f;
	float attackRangeM = 2.2f;
	float tokenStaggerSec = 0.40f;
	uint32_t injectionFlags = arena_inject::kNone;
};

// Compact 64-byte per-encounter outcome record (2 records per 128 B cache line!).
struct ArenaEncounterOutcome {
	uint64_t seed = 0u;
	uint64_t stateDigest = 0u;
	uint32_t encounterIndex = 0u;
	uint32_t ticksSimulated = 0u;
	uint32_t defectMask = arena_defect::kNone;
	uint32_t firstDefectTick = 0u;
	uint32_t offendingAgentId = 0u;
	float timeToKillSec = 0.0f;
	float playerRemainingHp = 0.0f;
	float peakIntensity01 = 0.0f;
	uint16_t enemiesDefeated = 0u;
	uint16_t enemiesInitial = 0u;
	uint16_t simultaneousAttackPeak = 0u;
	uint16_t maxRallyFlipCount = 0u;
	ArenaWinner winner = ArenaWinner::Draw;
	ArenaScenarioKind scenario = ArenaScenarioKind::SquadSkirmish;
	uint16_t pad = 0u;
	uint32_t totalAttacksIssued = 0u;
};
static_assert( sizeof( ArenaEncounterOutcome ) == 64u );
static_assert( std::is_trivially_copyable_v<ArenaEncounterOutcome> );

struct ArenaBatchReport {
	uint32_t totalEncounters = 0u;
	uint32_t playerWins = 0u;
	uint32_t aiWins = 0u;
	uint32_t draws = 0u;
	uint32_t timeouts = 0u;

	float playerWinRate01 = 0.0f;
	float aiWinRate01 = 0.0f;
	float meanTtkSec = 0.0f;
	float p50TtkSec = 0.0f;
	float p90TtkSec = 0.0f;
	float minTtkSec = 0.0f;
	float maxTtkSec = 0.0f;

	uint32_t stuckCount = 0u;
	uint32_t oscillatingCount = 0u;
	uint32_t dogpileCount = 0u;
	uint32_t pacingStallCount = 0u;
	uint32_t brokenRallyCount = 0u;
	uint32_t nonFiniteCount = 0u;
	uint32_t totalDefectEncounters = 0u;

	uint64_t totalSimTicks = 0u;
	double totalSimTimeSec = 0.0;
	double wallTimeSec = 0.0;
	double simulatedTicksPerSec = 0.0;
	double realtimeMultiplier = 0.0;
	uint64_t deterministicReplayDigest = 0u;
};

// Lightweight state snapshot passed to optional custom pluggable scenario callbacks!
struct ArenaAgentSimState {
	uint32_t agentId = 0u;
	float posX = 0.0f;
	float posY = 0.0f;
	float velX = 0.0f;
	float velY = 0.0f;
	float hp = 45.0f;
	float morale01 = 0.85f;
	float attackCooldownSec = 0.0f;
	float tokenLeaseRemainingSec = 0.0f;
	float stuckAccumSec = 0.0f;
	float stuckAnchorX = 0.0f;
	float stuckAnchorY = 0.0f;
	float oscWindowSec = 0.0f;
	float oscAnchorX = 0.0f;
	float oscAnchorY = 0.0f;
	float prevDirX = 0.0f;
	float prevDirY = 0.0f;
	float rallyWindowSec = 0.0f;
	uint16_t oscReversals = 0u;
	uint16_t rallyFlips = 0u;
	uint8_t alive = 1u;
	uint8_t wantsMove = 0u;
	uint8_t routing = 0u;
	uint8_t attackedThisTick = 0u;
};

struct ArenaEncounterState {
	float playerX = 0.0f;
	float playerY = 0.0f;
	float playerHp = 100.0f;
	float playerAttackCooldownSec = 0.0f;
	float pacingIntensity01 = 0.2f;
	float pacingPhaseTimerSec = 0.0f;
	float timeSinceProgressSec = 0.0f;
	float globalTokenStaggerSec = 0.0f;
	uint8_t pacingPhase = 1u;
	uint8_t activeAttackTokens = 0u;
	uint16_t enemyCount = 0u;
	std::array<ArenaAgentSimState, kArenaMaxAgentsPerEncounter> enemies{};
	std::vector<ArenaAgentSimState> extraEnemies{};

	[[nodiscard]] ArenaAgentSimState& enemyAt( uint16_t idx ) noexcept {
		return ( idx < kArenaMaxAgentsPerEncounter ) ? enemies[idx]
													 : extraEnemies[idx - kArenaMaxAgentsPerEncounter];
	}
	[[nodiscard]] const ArenaAgentSimState& enemyAt( uint16_t idx ) const noexcept {
		return ( idx < kArenaMaxAgentsPerEncounter ) ? enemies[idx]
													 : extraEnemies[idx - kArenaMaxAgentsPerEncounter];
	}
};

// Optional custom scenario callback so users can plug any game/AI system into the 18-core harness!
struct ArenaCustomStepHook {
	using Fn = void ( * )( void* ctx, ArenaEncounterState& state, uint32_t tickIndex, float dtSec,
						   uint64_t& rngState ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	template <class Callable> static ArenaCustomStepHook bind( Callable& callable ) noexcept {
		return ArenaCustomStepHook{
			[]( void* p, ArenaEncounterState& st, uint32_t tick, float dt, uint64_t& rng ) noexcept {
				( *static_cast<Callable*>( p ) )( st, tick, dt, rng );
			},
			std::addressof( callable ),
		};
	}
};

// ============================================================================
// AiArenaHarness: 18-Core Deterministic Self-Play & Defect Detection Engine
// ============================================================================
class AiArenaHarness {
	struct WorkerSimScratch {
		ArenaEncounterState state{};
		std::vector<uint8_t> prevRouting{};
		std::vector<uint16_t> attackRing{};
	};

	AiArenaHarnessConfig cfg_{};
	std::vector<ArenaEncounterOutcome> outcomes_{};
	std::vector<float> ttkScratch_{};
	mutable std::vector<WorkerSimScratch> workerScratch_{};
	uint32_t lastBatchCount_ = 0u;

	static uint64_t splitMix64( uint64_t& state ) noexcept {
		uint64_t z = ( state += 0x9e3779b97f4a7c15ull );
		z = ( z ^ ( z >> 30u ) ) * 0xbf58476d1ce4e5b9ull;
		z = ( z ^ ( z >> 27u ) ) * 0x94d049bb133111ebull;
		return z ^ ( z >> 31u );
	}

	static float randUnit( uint64_t& state ) noexcept {
		return float( splitMix64( state ) >> 40u ) * ( 1.0f / 16777216.0f );
	}

	static uint64_t hashMix( uint64_t h, uint64_t v ) noexcept {
		h ^= v + 0x9e3779b97f4a7c15ull + ( h << 6u ) + ( h >> 2u );
		return h * 0x100000001b3ull;
	}

	static uint32_t floatBits( float v ) noexcept {
		uint32_t b = 0u;
		std::memcpy( &b, &v, sizeof( uint32_t ) );
		return b;
	}

	void initEncounterState( ArenaEncounterState& st, const ArenaEncounterSpec& spec,
							 uint64_t& rng ) const noexcept {
		st.playerX = 0.0f;
		st.playerY = 0.0f;
		st.playerHp = spec.playerMaxHp;
		st.playerAttackCooldownSec = 0.0f;
		st.pacingIntensity01 = ( spec.scenario == ArenaScenarioKind::StealthPatrol ) ? 0.12f : 0.35f;
		st.pacingPhaseTimerSec = 0.0f;
		st.timeSinceProgressSec = 0.0f;
		st.globalTokenStaggerSec = 0.0f;
		st.pacingPhase = 1u;
		st.activeAttackTokens = 0u;

		const uint32_t maxCap = std::clamp<uint32_t>( cfg_.maxAgentsPerEncounter, 1u, 256u );
		const uint16_t nEnemies = static_cast<uint16_t>( std::clamp<uint32_t>( spec.enemyCount, 1u, maxCap ) );
		st.enemyCount = nEnemies;

		for ( uint16_t i = 0u; i < nEnemies; ++i ) {
			auto& e = st.enemyAt( i );
			e = ArenaAgentSimState{};
			e.agentId = uint32_t( i ) + 1u;
			const float ang =
				( 6.2831853f * float( i ) ) / float( nEnemies ) + ( randUnit( rng ) - 0.5f ) * 0.45f;
			const float spawnR = ( spec.scenario == ArenaScenarioKind::BossDuel )
									 ? ( 7.5f + randUnit( rng ) * 3.0f )
									 : ( 8.0f + randUnit( rng ) * 7.0f );
			e.posX = std::cos( ang ) * spawnR;
			e.posY = std::sin( ang ) * spawnR;
			e.stuckAnchorX = e.posX;
			e.stuckAnchorY = e.posY;
			e.oscAnchorX = e.posX;
			e.oscAnchorY = e.posY;
			e.hp = ( spec.scenario == ArenaScenarioKind::BossDuel && i == 0u ) ? ( spec.enemyMaxHp * 3.0f )
																			   : spec.enemyMaxHp;
			e.morale01 = 0.78f + randUnit( rng ) * 0.18f;
			e.attackCooldownSec = 0.25f + float( i ) * 0.18f + randUnit( rng ) * 0.20f;
			e.alive = 1u;
		}
	}

	void stepBuiltinScenario( ArenaEncounterState& st, const ArenaEncounterSpec& spec, uint32_t tick, float dt,
							  uint64_t& rng ) const noexcept {
		st.globalTokenStaggerSec = std::max( 0.0f, st.globalTokenStaggerSec - dt );
		st.playerAttackCooldownSec = std::max( 0.0f, st.playerAttackCooldownSec - dt );

		// Count active tokens & living enemies
		uint8_t activeTokens = 0u;
		uint32_t nearestIdx = UINT32_MAX;
		float nearestDistSq = 1e9f;
		for ( uint16_t i = 0u; i < st.enemyCount; ++i ) {
			auto& e = st.enemyAt( i );
			e.attackedThisTick = 0u;
			if ( !e.alive )
				continue;
			e.attackCooldownSec = std::max( 0.0f, e.attackCooldownSec - dt );
			if ( e.tokenLeaseRemainingSec > 0.0f ) {
				e.tokenLeaseRemainingSec = std::max( 0.0f, e.tokenLeaseRemainingSec - dt );
				if ( e.tokenLeaseRemainingSec > 0.0f )
					++activeTokens;
			}
			const float dx = e.posX - st.playerX;
			const float dy = e.posY - st.playerY;
			const float d2 = dx * dx + dy * dy;
			if ( d2 < nearestDistSq ) {
				nearestDistSq = d2;
				nearestIdx = i;
			}
		}
		st.activeAttackTokens = activeTokens;

		// Intentional pacing stall injection (negative control!)
		const bool injectStall = ( spec.injectionFlags & arena_inject::kPacingStall ) != 0u;

		// Player AI bot movement & combat response
		if ( !injectStall && nearestIdx != UINT32_MAX && st.playerHp > 0.0f ) {
			auto& target = st.enemyAt( static_cast<uint16_t>( nearestIdx ) );
			const float dx = target.posX - st.playerX;
			const float dy = target.posY - st.playerY;
			const float dist = std::sqrt( std::max( 1e-6f, dx * dx + dy * dy ) );
			if ( dist > spec.attackRangeM * 0.90f ) {
				const float step = std::min( dist - spec.attackRangeM * 0.80f, spec.playerMoveSpeedMps * dt );
				st.playerX += ( dx / dist ) * step;
				st.playerY += ( dy / dist ) * step;
			} else if ( st.playerAttackCooldownSec <= 0.0f ) {
				const float dmg = spec.playerDps * 0.45f * ( 0.85f + 0.30f * randUnit( rng ) );
				target.hp -= dmg;
				target.morale01 = std::max( 0.0f, target.morale01 - 0.24f );
				st.playerAttackCooldownSec = 0.45f;
				st.timeSinceProgressSec = 0.0f;
				if ( target.hp <= 0.0f ) {
					target.hp = 0.0f;
					target.alive = 0u;
					target.tokenLeaseRemainingSec = 0.0f;
					// Witnessed ally fallen morale hit on surviving allies
					for ( uint16_t j = 0u; j < st.enemyCount; ++j ) {
						if ( st.enemyAt( j ).alive )
							st.enemyAt( j ).morale01 = std::max( 0.0f, st.enemyAt( j ).morale01 - 0.16f );
					}
				}
			}
		}

		// Enemy squad behavior with attack tokens, flanking, morale rout/rally, and optional defect injections!
		for ( uint16_t i = 0u; i < st.enemyCount; ++i ) {
			auto& e = st.enemyAt( i );
			if ( !e.alive )
				continue;

			// Negative control 1: injected stuck agent (agent 0 wants to move but stays pinned)
			if ( i == 0u && ( spec.injectionFlags & arena_inject::kStuckAgent ) != 0u ) {
				e.wantsMove = 1u;
				e.velX = 0.0f;
				e.velY = 0.0f;
				continue;
			}

			// Negative control 2: injected oscillating agent (agent 0 rapidly flips heading back & forth)
			if ( i == 0u && ( spec.injectionFlags & arena_inject::kOscillatingAgent ) != 0u ) {
				e.wantsMove = 1u;
				const float sign = ( tick & 1u ) ? 1.0f : -1.0f;
				e.velX = sign * 2.5f;
				e.velY = 0.0f;
				e.posX += e.velX * dt;
				continue;
			}

			// Negative control 3: injected unfair frame-1 simultaneous dogpile (all enemies ignore token cap!)
			if ( ( spec.injectionFlags & arena_inject::kFrame1Dogpile ) != 0u &&
				 tick <= cfg_.dogpileEarlyTicks ) {
				e.attackedThisTick = 1u;
				st.playerHp = std::max( 0.0f, st.playerHp - spec.enemyAttackDamage * 0.5f );
				st.timeSinceProgressSec = 0.0f;
				continue;
			}

			// Negative control 4: injected broken retreat/rally loop (missing hysteresis ping-pong!)
			if ( i == 0u && ( spec.injectionFlags & arena_inject::kBrokenRallyLoop ) != 0u ) {
				e.routing = static_cast<uint8_t>( tick & 1u );
			} else {
				// Clean morale hysteresis (rout <= 0.25, rally >= 0.50!)
				if ( e.routing == 0u && e.morale01 <= 0.25f ) {
					e.routing = 1u;
				} else if ( e.routing != 0u ) {
					e.morale01 = std::min( 1.0f, e.morale01 + 0.14f * dt );
					if ( e.morale01 >= 0.50f )
						e.routing = 0u;
				}
			}

			if ( injectStall ) {
				e.wantsMove = 0u;
				e.velX = 0.0f;
				e.velY = 0.0f;
				continue;
			}

			const float dx = st.playerX - e.posX;
			const float dy = st.playerY - e.posY;
			const float dist = std::sqrt( std::max( 1e-6f, dx * dx + dy * dy ) );
			const float dirX = dx / dist;
			const float dirY = dy / dist;

			if ( e.routing != 0u ) {
				// Retreat cleanly away from player until rallied
				e.wantsMove = 1u;
				e.velX = -dirX * spec.enemyMoveSpeedMps;
				e.velY = -dirY * spec.enemyMoveSpeedMps;
				e.posX += e.velX * dt;
				e.posY += e.velY * dt;
				continue;
			}

			if ( dist > spec.attackRangeM ) {
				// Approach with gentle flank tangent spread so squad surrounds rather than stacks!
				const float flankSign = ( i & 1u ) ? 1.0f : -1.0f;
				const float flankWeight = ( dist > 4.0f ) ? 0.25f : 0.08f;
				const float tx = -dirY * flankSign;
				const float ty = dirX * flankSign;
				const float mx = dirX + tx * flankWeight;
				const float my = dirY + ty * flankWeight;
				const float mLen = std::sqrt( std::max( 1e-6f, mx * mx + my * my ) );
				e.wantsMove = 1u;
				e.velX = ( mx / mLen ) * spec.enemyMoveSpeedMps;
				e.velY = ( my / mLen ) * spec.enemyMoveSpeedMps;
				e.posX += e.velX * dt;
				e.posY += e.velY * dt;
			} else {
				e.wantsMove = 0u;
				e.velX = 0.0f;
				e.velY = 0.0f;

				// Fair Attack-Token gated attack execution (respects maxSimultaneousAttacks + stagger!)
				bool canAttack = ( e.attackCooldownSec <= 0.0f );
				if ( canAttack && e.tokenLeaseRemainingSec <= 0.0f ) {
					if ( st.activeAttackTokens < cfg_.maxSimultaneousAttacks &&
						 st.globalTokenStaggerSec <= 0.0f ) {
						e.tokenLeaseRemainingSec = 0.90f;
						++st.activeAttackTokens;
						st.globalTokenStaggerSec = spec.tokenStaggerSec;
					} else {
						canAttack = false;
					}
				}
				if ( canAttack ) {
					e.attackedThisTick = 1u;
					e.attackCooldownSec = 1.15f + randUnit( rng ) * 0.35f;
					e.tokenLeaseRemainingSec = 0.0f;
					if ( st.activeAttackTokens > 0u )
						--st.activeAttackTokens;
					const float dmg = spec.enemyAttackDamage * ( 0.85f + 0.30f * randUnit( rng ) );
					st.playerHp = std::max( 0.0f, st.playerHp - dmg );
					st.timeSinceProgressSec = 0.0f;
				}
			}
		}

		// Update pacing phase cleanly unless pacing stall injected
		st.timeSinceProgressSec += dt;
		st.pacingPhaseTimerSec += dt;
		if ( !injectStall ) {
			const float hpLoss =
				1.0f - std::clamp( st.playerHp / std::max( 1.0f, spec.playerMaxHp ), 0.0f, 1.0f );
			st.pacingIntensity01 =
				std::clamp( 0.25f + 0.55f * hpLoss + 0.10f * float( st.activeAttackTokens ), 0.0f, 1.0f );
			if ( st.pacingPhase == 1u && st.pacingIntensity01 >= 0.55f ) {
				st.pacingPhase = 2u;
				st.pacingPhaseTimerSec = 0.0f;
			} else if ( st.pacingPhase == 2u && st.pacingPhaseTimerSec >= 3.0f ) {
				st.pacingPhase = 4u;
				st.pacingPhaseTimerSec = 0.0f;
			} else if ( st.pacingPhase == 4u && st.pacingPhaseTimerSec >= 2.5f ) {
				st.pacingPhase = 1u;
				st.pacingPhaseTimerSec = 0.0f;
			}
		}
	}

	ArenaEncounterOutcome runSingleEncounter( uint32_t encounterIdx, uint64_t encounterSeed,
											  const ArenaEncounterSpec& spec, ArenaCustomStepHook customHook,
											  WorkerSimScratch* workerScratch = nullptr ) const noexcept {
		ArenaEncounterOutcome out{};
		out.seed = encounterSeed;
		out.encounterIndex = encounterIdx;
		out.scenario = spec.scenario;

		uint64_t rng = encounterSeed;
		ArenaEncounterState stackSt{};
		ArenaEncounterState& st = ( workerScratch != nullptr ) ? workerScratch->state : stackSt;
		initEncounterState( st, spec, rng );
		out.enemiesInitial = st.enemyCount;

		const float dt = cfg_.fixedDtSec;
		const uint32_t maxTicks = cfg_.maxTicksPerEncounter;

		std::array<uint8_t, kArenaMaxAgentsPerEncounter> stackPrevRouting{};
		uint8_t* prevRouting =
			( workerScratch != nullptr && workerScratch->prevRouting.size() >= st.enemyCount )
				? workerScratch->prevRouting.data()
				: stackPrevRouting.data();
		for ( uint16_t i = 0u; i < st.enemyCount; ++i )
			prevRouting[i] = st.enemyAt( i ).routing;

		// Rolling ring buffer for simultaneous attack count within dogpileWindowSec!
		const uint32_t dogpileWindowTicks =
			std::max<uint32_t>( 1u, static_cast<uint32_t>( std::ceil( cfg_.dogpileWindowSec / dt ) ) );
		std::array<uint16_t, 64> stackAttackRing{};
		uint16_t* recentAttacksRing = stackAttackRing.data();
		uint32_t ringMod = std::min<uint32_t>( dogpileWindowTicks, 64u );
		if ( workerScratch != nullptr && workerScratch->attackRing.size() >= dogpileWindowTicks ) {
			recentAttacksRing = workerScratch->attackRing.data();
			ringMod = dogpileWindowTicks;
			std::fill( recentAttacksRing, recentAttacksRing + ringMod, uint16_t( 0u ) );
		}
		uint32_t rollingAttackSum = 0u;

		auto flagDefect = [&]( uint32_t bit, uint32_t agentId, uint32_t tick ) noexcept {
			if ( ( out.defectMask & bit ) == 0u ) {
				if ( out.defectMask == arena_defect::kNone ) {
					out.firstDefectTick = tick;
					out.offendingAgentId = agentId;
				}
				out.defectMask |= bit;
			}
		};

		uint64_t digest = 14695981039346656037ull;
		digest = hashMix( digest, encounterSeed );

		uint32_t tick = 0u;
		for ( ; tick < maxTicks; ++tick ) {
			if ( customHook.fn != nullptr )
				customHook.fn( customHook.ctx, st, tick, dt, rng );
			else
				stepBuiltinScenario( st, spec, tick, dt, rng );

			if ( !std::isfinite( st.playerX ) || !std::isfinite( st.playerY ) ||
				 !std::isfinite( st.playerHp ) || !std::isfinite( st.pacingIntensity01 ) ) {
				flagDefect( arena_defect::kNonFiniteState, 0u, tick );
			}
			out.peakIntensity01 = std::max( out.peakIntensity01, st.pacingIntensity01 );

			uint16_t attacksThisTick = 0u;
			uint16_t aliveEnemies = 0u;

			for ( uint16_t i = 0u; i < st.enemyCount; ++i ) {
				auto& e = st.enemyAt( i );
				if ( !e.alive )
					continue;
				++aliveEnemies;

				if ( !std::isfinite( e.posX ) || !std::isfinite( e.posY ) || !std::isfinite( e.velX ) ||
					 !std::isfinite( e.velY ) || !std::isfinite( e.hp ) ) {
					flagDefect( arena_defect::kNonFiniteState, e.agentId, tick );
				}

				if ( e.attackedThisTick != 0u ) {
					++attacksThisTick;
					++out.totalAttacksIssued;
				}

				// 1. Stuck agent detector
				if ( e.wantsMove != 0u ) {
					e.stuckAccumSec += dt;
					const float moved = std::hypot( e.posX - e.stuckAnchorX, e.posY - e.stuckAnchorY );
					if ( moved >= cfg_.stuckMinDisplacementM ) {
						e.stuckAccumSec = 0.0f;
						e.stuckAnchorX = e.posX;
						e.stuckAnchorY = e.posY;
					} else if ( e.stuckAccumSec >= cfg_.stuckWindowSec ) {
						flagDefect( arena_defect::kStuckAgent, e.agentId, tick );
					}
				} else {
					e.stuckAccumSec = 0.0f;
					e.stuckAnchorX = e.posX;
					e.stuckAnchorY = e.posY;
				}

				// 2. Oscillating agent detector
				const float spdSq = e.velX * e.velX + e.velY * e.velY;
				if ( spdSq > 0.04f ) {
					const float invSpd = 1.0f / std::sqrt( spdSq );
					const float dx = e.velX * invSpd;
					const float dy = e.velY * invSpd;
					if ( e.prevDirX != 0.0f || e.prevDirY != 0.0f ) {
						if ( dx * e.prevDirX + dy * e.prevDirY < -0.50f )
							++e.oscReversals;
					}
					e.prevDirX = dx;
					e.prevDirY = dy;
				}
				e.oscWindowSec += dt;
				if ( e.oscWindowSec >= cfg_.oscillationWindowSec ) {
					const float netProg = std::hypot( e.posX - e.oscAnchorX, e.posY - e.oscAnchorY );
					if ( e.oscReversals >= cfg_.oscillationReversalLimit &&
						 netProg < cfg_.oscillationMinNetProgressM ) {
						flagDefect( arena_defect::kOscillatingAgent, e.agentId, tick );
					}
					e.oscWindowSec = 0.0f;
					e.oscReversals = 0u;
					e.oscAnchorX = e.posX;
					e.oscAnchorY = e.posY;
				}

				// 3. Broken retreat / rally oscillation loop detector
				if ( e.routing != prevRouting[i] ) {
					++e.rallyFlips;
					prevRouting[i] = e.routing;
					out.maxRallyFlipCount = std::max( out.maxRallyFlipCount, e.rallyFlips );
				}
				e.rallyWindowSec += dt;
				if ( e.rallyFlips >= cfg_.maxRetreatRallyTransitions ) {
					flagDefect( arena_defect::kBrokenRetreatRallyLoop, e.agentId, tick );
				} else if ( e.rallyWindowSec >= cfg_.retreatRallyWindowSec ) {
					e.rallyWindowSec = 0.0f;
					e.rallyFlips = 0u;
				}
			}

			// 4. Unfair frame-1 / simultaneous dogpile detector
			const uint32_t slot = tick % ringMod;
			rollingAttackSum -= recentAttacksRing[slot];
			recentAttacksRing[slot] = attacksThisTick;
			rollingAttackSum += attacksThisTick;
			out.simultaneousAttackPeak =
				std::max<uint16_t>( out.simultaneousAttackPeak, static_cast<uint16_t>( rollingAttackSum ) );
			if ( ( tick <= cfg_.dogpileEarlyTicks && attacksThisTick > cfg_.maxSimultaneousAttacks ) ||
				 rollingAttackSum > cfg_.maxSimultaneousAttacks ) {
				flagDefect( arena_defect::kFrame1Dogpile, 0u, tick );
			}

			// 5. Infinite pacing stall detector
			if ( aliveEnemies > 0u && st.playerHp > 0.0f &&
				 st.timeSinceProgressSec >= cfg_.pacingStallLimitSec &&
				 st.pacingPhaseTimerSec >= cfg_.pacingStallLimitSec ) {
				flagDefect( arena_defect::kInfinitePacingStall, 0u, tick );
			}

			// Termination checks
			if ( aliveEnemies == 0u || st.playerHp <= 0.0f ) {
				++tick;
				break;
			}
		}

		uint16_t defeated = 0u;
		for ( uint16_t i = 0u; i < st.enemyCount; ++i ) {
			const auto& e = st.enemyAt( i );
			if ( !e.alive )
				++defeated;
			digest =
				hashMix( digest, uint64_t( floatBits( e.posX ) ) | ( uint64_t( floatBits( e.posY ) ) << 32u ) );
			digest = hashMix( digest, floatBits( e.hp ) );
		}

		out.ticksSimulated = tick;
		out.timeToKillSec = float( tick ) * dt;
		out.playerRemainingHp = st.playerHp;
		out.enemiesDefeated = defeated;

		if ( defeated == st.enemyCount && st.playerHp > 0.0f )
			out.winner = ArenaWinner::Player;
		else if ( st.playerHp <= 0.0f && defeated < st.enemyCount )
			out.winner = ArenaWinner::AiSquad;
		else if ( defeated == st.enemyCount && st.playerHp <= 0.0f )
			out.winner = ArenaWinner::Draw;
		else
			out.winner = ArenaWinner::Timeout;

		digest = hashMix( digest, uint64_t( out.ticksSimulated ) | ( uint64_t( out.defectMask ) << 32u ) );
		digest = hashMix( digest,
						  uint64_t( out.winner ) | ( uint64_t( floatBits( out.playerRemainingHp ) ) << 32u ) );
		out.stateDigest = digest;
		return out;
	}

public:
	explicit AiArenaHarness( const AiArenaHarnessConfig& cfg = {} ) : cfg_( cfg ) {
		outcomes_.resize( cfg_.maxEncountersPerBatch );
		ttkScratch_.resize( cfg_.maxEncountersPerBatch );
		const uint32_t maxAgents = std::clamp<uint32_t>( cfg_.maxAgentsPerEncounter, 1u, 256u );
		const uint32_t dogpileTicks = std::max<uint32_t>(
			1u,
			static_cast<uint32_t>( std::ceil( cfg_.dogpileWindowSec / std::max( 0.001f, cfg_.fixedDtSec ) ) ) );
		if ( maxAgents > kArenaMaxAgentsPerEncounter || dogpileTicks > 64u ) {
			const size_t nWorkers = std::max<size_t>( 1u, engine::core::allCoreTeam().maxThreads() ) + 1u;
			workerScratch_.resize( nWorkers );
			for ( auto& ws : workerScratch_ ) {
				if ( maxAgents > kArenaMaxAgentsPerEncounter )
					ws.state.extraEnemies.resize( maxAgents - kArenaMaxAgentsPerEncounter );
				ws.prevRouting.resize( maxAgents, 0u );
				ws.attackRing.resize( std::max<uint32_t>( 64u, dogpileTicks ), 0u );
			}
		}
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<ArenaDefectDetectedEvent>();
		bus.registerEvent<ArenaBatchCompletedEvent>();
	}

	const AiArenaHarnessConfig& config() const noexcept { return cfg_; }

	// Execute `encounterCount` deterministic encounters concurrently across up to 18 cores (0 steady-state
	// allocs!).
	[[nodiscard]] ArenaBatchReport
	runBatch( uint32_t encounterCount, uint64_t baseSeed, const ArenaEncounterSpec& spec,
			  uint32_t maxThreads = 0u, ArenaCustomStepHook customHook = {},
			  engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			  engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		ArenaBatchReport rep{};
		const uint32_t n = std::min<uint32_t>( encounterCount, static_cast<uint32_t>( outcomes_.size() ) );
		lastBatchCount_ = n;
		if ( n == 0u )
			return rep;

		const auto t0 = std::chrono::steady_clock::now();
		const uint32_t effThreads = ( n >= cfg_.parallelMinEncounters ) ? maxThreads : 1u;

		auto runRange = [&]( size_t begin, size_t end, uint32_t workerId ) noexcept {
			WorkerSimScratch* ws =
				workerScratch_.empty()
					? nullptr
					: &workerScratch_[workerId % static_cast<uint32_t>( workerScratch_.size() )];
			for ( size_t i = begin; i < end; ++i ) {
				const uint32_t idx = static_cast<uint32_t>( i );
				uint64_t seedMixer =
					baseSeed ^ ( uint64_t( idx ) * 0x9e3779b97f4a7c15ull + 0x517cc1b727220a95ull );
				const uint64_t encSeed = splitMix64( seedMixer );
				outcomes_[idx] = runSingleEncounter( idx, encSeed, spec, customHook, ws );
			}
		};

		if ( effThreads == 1u ) {
			runRange( 0u, n, 0u );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic( n, 1u, runRange, effThreads );
		}

		const auto t1 = std::chrono::steady_clock::now();
		rep.wallTimeSec = std::chrono::duration<double>( t1 - t0 ).count();
		rep.totalEncounters = n;

		double ttkSum = 0.0;
		float minTtk = std::numeric_limits<float>::infinity();
		float maxTtk = 0.0f;
		uint64_t batchDigest = 14695981039346656037ull;
		uint16_t evOrder = 0u;

		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& o = outcomes_[i];
			batchDigest = hashMix( batchDigest, o.stateDigest );
			rep.totalSimTicks += o.ticksSimulated;
			ttkScratch_[i] = o.timeToKillSec;
			ttkSum += double( o.timeToKillSec );
			minTtk = std::min( minTtk, o.timeToKillSec );
			maxTtk = std::max( maxTtk, o.timeToKillSec );

			switch ( o.winner ) {
				case ArenaWinner::Player:
					++rep.playerWins;
					break;
				case ArenaWinner::AiSquad:
					++rep.aiWins;
					break;
				case ArenaWinner::Draw:
					++rep.draws;
					break;
				case ArenaWinner::Timeout:
					++rep.timeouts;
					break;
			}

			if ( o.defectMask != arena_defect::kNone ) {
				++rep.totalDefectEncounters;
				if ( ( o.defectMask & arena_defect::kStuckAgent ) != 0u )
					++rep.stuckCount;
				if ( ( o.defectMask & arena_defect::kOscillatingAgent ) != 0u )
					++rep.oscillatingCount;
				if ( ( o.defectMask & arena_defect::kFrame1Dogpile ) != 0u )
					++rep.dogpileCount;
				if ( ( o.defectMask & arena_defect::kInfinitePacingStall ) != 0u )
					++rep.pacingStallCount;
				if ( ( o.defectMask & arena_defect::kBrokenRetreatRallyLoop ) != 0u )
					++rep.brokenRallyCount;
				if ( ( o.defectMask & arena_defect::kNonFiniteState ) != 0u )
					++rep.nonFiniteCount;

				if ( bus != nullptr ) {
					(void)bus->tryPublish<ArenaDefectDetectedEvent>(
						simTimeNs, sourceDomain,
						ArenaDefectDetectedEvent{ o.encounterIndex, o.offendingAgentId, o.defectMask,
												  o.firstDefectTick, o.seed },
						{}, evOrder++ );
				}
			}
		}

		std::sort( ttkScratch_.begin(), ttkScratch_.begin() + n );
		rep.playerWinRate01 = float( rep.playerWins ) / float( n );
		rep.aiWinRate01 = float( rep.aiWins ) / float( n );
		rep.meanTtkSec = float( ttkSum / double( n ) );
		rep.minTtkSec = std::isfinite( minTtk ) ? minTtk : 0.0f;
		rep.maxTtkSec = maxTtk;
		rep.p50TtkSec = ttkScratch_[n / 2u];
		rep.p90TtkSec = ttkScratch_[std::min<uint32_t>( n - 1u, ( n * 9u ) / 10u )];
		rep.totalSimTimeSec = double( rep.totalSimTicks ) * double( cfg_.fixedDtSec );
		rep.simulatedTicksPerSec =
			rep.wallTimeSec > 1e-9 ? ( double( rep.totalSimTicks ) / rep.wallTimeSec ) : 0.0;
		rep.realtimeMultiplier = rep.wallTimeSec > 1e-9 ? ( rep.totalSimTimeSec / rep.wallTimeSec ) : 0.0;
		rep.deterministicReplayDigest = batchDigest;

		if ( bus != nullptr ) {
			(void)bus->tryPublish<ArenaBatchCompletedEvent>(
				simTimeNs, sourceDomain,
				ArenaBatchCompletedEvent{ rep.totalEncounters, rep.totalDefectEncounters, rep.playerWinRate01,
										  rep.meanTtkSec, rep.totalSimTicks, rep.deterministicReplayDigest } );
		}
		return rep;
	}

	// Pure fx::Effect helper for loose EventBus wiring!
	[[nodiscard]] static auto emitBatchCompletedEffect( ArenaBatchCompletedEvent ev,
														engine::ecs::Entity target = {} ) {
		return engine::events::emit<ArenaBatchCompletedEvent>( ev, target );
	}

	[[nodiscard]] std::span<const ArenaEncounterOutcome> lastOutcomes( uint32_t count ) const noexcept {
		return std::span<const ArenaEncounterOutcome>( outcomes_.data(),
													   std::min<size_t>( count, lastBatchCount_ ) );
	}

	static constexpr size_t bytesPerEncounterOutcome() noexcept { return sizeof( ArenaEncounterOutcome ); }
	static constexpr size_t bytesPerStackSimState() noexcept { return sizeof( ArenaEncounterState ); }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( AiArenaHarness ) + outcomes_.capacity() * sizeof( ArenaEncounterOutcome ) +
			   ttkScratch_.capacity() * sizeof( float );
	}
};

} // namespace engine::ai
