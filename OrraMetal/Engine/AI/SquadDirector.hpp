#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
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
// Decima Dual-Tier Herd / Squad Coordinator & Combat Director
//
// - Ruthlessly memory-compact: 32-byte SquadMemberState (4 members per 128 B
//   Apple Silicon cache line!) with deduplicated immutable RoleAffinityProfile
//   resources shared across thousands of instances.
// - Tier 1 (Squad Coordinator): Synchronized group maneuvers (Pincer,
//   FlushFromCover, Regroup, AlertCascade, Patrol, Investigate) + deterministic
//   Hungarian (Kuhn-Munkres) role assignment (Lookout, Flanker, Suppressor,
//   Anchor, Pursue, Support) with hold timers & hysteresis preventing role
//   thrashing.
// - Tier 2 (Combat Attack Token Director): Fair, readable Melee/Ranged/Heavy
//   token pools with per-agent post-release cooldowns, inter-attack stagger
//   windows, difficulty scaling, and priority/telegraph/boss preemption.
// - Emits typed EventBus events & syncs HasRole, HasAttackToken, and
//   SquadState directly into htn::WorldState with 0 steady-state heap allocs.
// ============================================================================

inline constexpr size_t kMaxHungarianMembers = 16u;
inline constexpr size_t kMaxTokenHoldersPerKind = 16u;
inline constexpr size_t kMaxTokenCooldowns = 128u;

enum class SquadRole : uint8_t {
	Unassigned = 0,
	Lookout = 1,
	Flanker = 2,
	Suppressor = 3,
	Anchor = 4,
	Pursue = 5,
	Support = 6,
	Count = 7,
};

[[nodiscard]] inline constexpr const char* squadRoleName( SquadRole r ) noexcept {
	switch ( r ) {
		case SquadRole::Unassigned:
			return "Unassigned";
		case SquadRole::Lookout:
			return "Lookout";
		case SquadRole::Flanker:
			return "Flanker";
		case SquadRole::Suppressor:
			return "Suppressor";
		case SquadRole::Anchor:
			return "Anchor";
		case SquadRole::Pursue:
			return "Pursue";
		case SquadRole::Support:
			return "Support";
		case SquadRole::Count:
			return "Count";
	}
	return "Unknown";
}

enum class SquadManeuver : uint8_t {
	Idle = 0,
	Patrol = 1,
	Investigate = 2,
	Pincer = 3,
	FlushFromCover = 4,
	Regroup = 5,
	AlertCascade = 6,
};

[[nodiscard]] inline constexpr const char* squadManeuverName( SquadManeuver m ) noexcept {
	switch ( m ) {
		case SquadManeuver::Idle:
			return "Idle";
		case SquadManeuver::Patrol:
			return "Patrol";
		case SquadManeuver::Investigate:
			return "Investigate";
		case SquadManeuver::Pincer:
			return "Pincer";
		case SquadManeuver::FlushFromCover:
			return "FlushFromCover";
		case SquadManeuver::Regroup:
			return "Regroup";
		case SquadManeuver::AlertCascade:
			return "AlertCascade";
	}
	return "Unknown";
}

enum class AttackTokenKind : uint8_t {
	Melee = 0,
	Ranged = 1,
	Heavy = 2,
	Count = 3,
};

enum class AttackTokenEventAction : uint8_t {
	Granted = 0,
	Released = 1,
	Expired = 2,
	Preempted = 3,
};

enum class TokenRequestResult : uint8_t {
	Granted = 0,
	AlreadyHeld = 1,
	PreemptedAndGranted = 2,
	DeniedCooldown = 3,
	DeniedStagger = 4,
	DeniedBudgetFull = 5,
};

struct SquadRoleAssignedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t agentId = 0u;
	uint16_t squadId = 0u;
	SquadRole previousRole = SquadRole::Unassigned;
	SquadRole newRole = SquadRole::Unassigned;
	float assignmentScore = 0.0f;
};
static_assert( std::is_trivially_copyable_v<SquadRoleAssignedEvent> );

struct SquadManeuverEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint16_t squadId = 0u;
	SquadManeuver previousManeuver = SquadManeuver::Idle;
	SquadManeuver newManeuver = SquadManeuver::Idle;
	uint32_t aliveMembers = 0u;
	float focalPosM[3]{};
};
static_assert( std::is_trivially_copyable_v<SquadManeuverEvent> );

struct AttackTokenEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t agentId = 0u;
	uint32_t preemptedAgentId = 0u;
	AttackTokenKind kind = AttackTokenKind::Melee;
	AttackTokenEventAction action = AttackTokenEventAction::Granted;
	uint16_t pad = 0u;
	float priorityScore = 0.0f;
};
static_assert( std::is_trivially_copyable_v<AttackTokenEvent> );

struct SquadDirectorConfig {
	uint32_t maxSquads = 64u;
	uint32_t maxMembersPerSquad = 16u;
	uint32_t maxHungarianMembers = uint32_t( kMaxHungarianMembers );
	uint32_t maxTokenHoldersPerKind = uint32_t( kMaxTokenHoldersPerKind );
	uint32_t maxTokenCooldowns = uint32_t( kMaxTokenCooldowns );
	float minRoleHoldSec = 2.5f;
	float roleSwitchHysteresisBonus = 0.45f;
	float roleHoldLockBonus = 1.25f;
	float regroupCasualtyRatio = 0.45f;
	float regroupSpreadRadiusM = 28.0f;
	float difficultyScale = 1.0f;
	uint32_t meleeTokenBaseCapacity = 2u;
	uint32_t rangedTokenBaseCapacity = 2u;
	uint32_t heavyTokenBaseCapacity = 1u;
	float tokenDefaultHoldSec = 3.0f;
	float tokenPostReleaseCooldownSec = 2.0f;
	float tokenGlobalReissueDelaySec = 0.45f;
	float preemptPriorityMargin = 0.35f;
	float telegraphedPriorityBonus = 0.40f;
	float bossPriorityBonus = 2.50f;

	[[nodiscard]] static engine::core::ConfigResult<SquadDirectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SquadDirectorConfig cfg{};
		cfg.maxSquads = r.requireUint( "max_squads", 1u, 65536u );
		cfg.maxMembersPerSquad = r.requireUint( "max_members_per_squad", 1u, 1024u );
		if ( obj.contains( "max_hungarian_members" ) )
			cfg.maxHungarianMembers = r.requireUint( "max_hungarian_members", 1u, 256u );
		if ( obj.contains( "max_token_holders_per_kind" ) )
			cfg.maxTokenHoldersPerKind = r.requireUint( "max_token_holders_per_kind", 1u, 1024u );
		if ( obj.contains( "max_token_cooldowns" ) )
			cfg.maxTokenCooldowns = r.requireUint( "max_token_cooldowns", 1u, 65536u );
		cfg.minRoleHoldSec = r.requireFloat( "min_role_hold_sec", 0.0f, 30.0f );
		cfg.roleSwitchHysteresisBonus = r.requireFloat( "role_switch_hysteresis_bonus", 0.0f, 10.0f );
		cfg.roleHoldLockBonus = r.requireFloat( "role_hold_lock_bonus", 0.0f, 10.0f );
		cfg.regroupCasualtyRatio = r.requireFloat( "regroup_casualty_ratio", 0.05f, 0.99f );
		cfg.regroupSpreadRadiusM = r.requireFloat( "regroup_spread_radius_m", 2.0f, 500.0f );
		cfg.difficultyScale = r.requireFloat( "difficulty_scale", 0.25f, 4.0f );
		cfg.meleeTokenBaseCapacity = r.requireUint( "melee_token_base_capacity", 0u, 1024u );
		cfg.rangedTokenBaseCapacity = r.requireUint( "ranged_token_base_capacity", 0u, 1024u );
		cfg.heavyTokenBaseCapacity = r.requireUint( "heavy_token_base_capacity", 0u, 1024u );
		cfg.tokenDefaultHoldSec = r.requireFloat( "token_default_hold_sec", 0.1f, 30.0f );
		cfg.tokenPostReleaseCooldownSec = r.requireFloat( "token_post_release_cooldown_sec", 0.0f, 30.0f );
		cfg.tokenGlobalReissueDelaySec = r.requireFloat( "token_global_reissue_delay_sec", 0.0f, 10.0f );
		cfg.preemptPriorityMargin = r.requireFloat( "preempt_priority_margin", 0.0f, 10.0f );
		cfg.telegraphedPriorityBonus = r.requireFloat( "telegraphed_priority_bonus", 0.0f, 10.0f );
		cfg.bossPriorityBonus = r.requireFloat( "boss_priority_bonus", 0.0f, 20.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SquadDirectorConfig>( std::move( st ).error() );
		return engine::core::configOk<SquadDirectorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SquadDirectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SquadDirectorConfig>( "AI/SquadDirector" );
	}
};

// Shared immutable role affinity resource (deduplicated across instances!).
using RoleAffinityTable = std::array<float, static_cast<size_t>( SquadRole::Count )>;

// Ergonomic creation descriptor passed to SquadDirector::addMember.
struct SquadMemberDesc {
	uint32_t agentId = 0u;
	uint16_t squadId = 0u;
	V3 posM{};
	float health01 = 1.0f;
	float fatigue01 = 0.0f;
	float maxSpeedMps = 4.5f;
	RoleAffinityTable roleAffinities{ 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
	bool alive = true;
	bool hasLosToThreat = false;
	bool inCover = false;
	bool isBoss = false;
};

// Ultra-compact 32-byte squad member instance (4 members per 128 B cache line!).
struct SquadMemberState {
	static constexpr uint8_t kFlagAlive = 1u << 0u;
	static constexpr uint8_t kFlagHasLos = 1u << 1u;
	static constexpr uint8_t kFlagInCover = 1u << 2u;
	static constexpr uint8_t kFlagIsBoss = 1u << 3u;

	uint32_t agentId = 0u;
	float posRaw[3]{};
	uint16_t squadId = 0u;
	uint16_t affinityProfileIdx = 0u;
	uint16_t healthQ16 = 65535u;
	uint16_t fatigueQ16 = 0u;
	uint16_t maxSpeedCmps = 450u;
	uint16_t roleHoldCs = 0u;
	SquadRole currentRole = SquadRole::Unassigned;
	uint8_t flags = kFlagAlive;
	uint16_t pad = 0u;

	[[nodiscard]] V3 posM() const noexcept { return V3{ posRaw[0], posRaw[1], posRaw[2] }; }
	void setPosM( V3 p ) noexcept {
		posRaw[0] = p.x;
		posRaw[1] = p.y;
		posRaw[2] = p.z;
	}
	[[nodiscard]] float health01() const noexcept { return float( healthQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] float fatigue01() const noexcept { return float( fatigueQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] float maxSpeedMps() const noexcept { return float( maxSpeedCmps ) * 0.01f; }
	[[nodiscard]] float roleHoldTimerSec() const noexcept { return float( roleHoldCs ) * 0.01f; }

	[[nodiscard]] bool alive() const noexcept { return ( flags & kFlagAlive ) != 0u; }
	[[nodiscard]] bool hasLosToThreat() const noexcept { return ( flags & kFlagHasLos ) != 0u; }
	[[nodiscard]] bool inCover() const noexcept { return ( flags & kFlagInCover ) != 0u; }
	[[nodiscard]] bool isBoss() const noexcept { return ( flags & kFlagIsBoss ) != 0u; }

	void setFlag( uint8_t bit, bool v ) noexcept {
		if ( v )
			flags |= bit;
		else
			flags &= static_cast<uint8_t>( ~bit );
	}
	void setAlive( bool v ) noexcept { setFlag( kFlagAlive, v ); }
	void setHasLosToThreat( bool v ) noexcept { setFlag( kFlagHasLos, v ); }
	void setInCover( bool v ) noexcept { setFlag( kFlagInCover, v ); }
	void setIsBoss( bool v ) noexcept { setFlag( kFlagIsBoss, v ); }
	void setHealth01( float h ) noexcept {
		healthQ16 = static_cast<uint16_t>( std::lround( std::clamp( h, 0.0f, 1.0f ) * 65535.0f ) );
	}
	void setFatigue01( float f ) noexcept {
		fatigueQ16 = static_cast<uint16_t>( std::lround( std::clamp( f, 0.0f, 1.0f ) * 65535.0f ) );
	}
};
static_assert( sizeof( SquadMemberState ) == 32u );
static_assert( std::is_trivially_copyable_v<SquadMemberState> );

struct SquadStateInfo {
	uint16_t squadId = 0u;
	SquadManeuver maneuver = SquadManeuver::Idle;
	SquadManeuver forcedManeuver = SquadManeuver::Idle;
	bool hasForcedManeuver = false;
	V3 threatPosM{};
	bool threatKnown = false;
	bool threatBehindCover = false;
	bool anyMemberAlerted = false;
	bool alertCascadeComplete = false;
	float maneuverTimerSec = 0.0f;
	uint32_t peakMemberCount = 0u;
	uint32_t aliveCount = 0u;
	V3 centroidM{};
};

struct SquadHtnRelations {
	uint16_t hasRole = 20u;		   // arity 2: (agentId, SquadRole)
	uint16_t hasAttackToken = 21u; // arity 2: (agentId, AttackTokenKind)
	uint16_t squadState = 22u;	   // arity 2: (squadId, SquadManeuver)
};

class SquadDirector {
	struct TokenLease {
		uint32_t agentId = 0u;
		float remainingSec = 0.0f;
		float priority = 0.0f;
		bool isBoss = false;
		bool committed = false;
		bool active = false;
	};

	struct TokenCooldown {
		uint32_t agentId = 0u;
		float remainingSec = 0.0f;
		bool active = false;
	};

	struct TokenPool {
		std::vector<TokenLease> leases{};
		std::vector<TokenCooldown> cooldowns{};
		float globalStaggerTimerSec = 0.0f;
		uint32_t activeCount = 0u;
	};

	struct HungarianScratch {
		uint32_t maxN = 16u;
		std::vector<uint32_t> squadMemberIndices{};
		std::vector<SquadRole> roleTemplate{};
		std::vector<float> scoreMat{};
		std::vector<uint32_t> assignedSlot{};
		std::vector<double> u{};
		std::vector<double> v{};
		std::vector<uint32_t> p{};
		std::vector<uint32_t> way{};
		std::vector<double> minv{};
		std::vector<uint8_t> used{};

		void reserve( uint32_t n ) {
			maxN = std::clamp<uint32_t>( n, 1u, 256u );
			squadMemberIndices.resize( maxN, 0u );
			roleTemplate.resize( maxN, SquadRole::Unassigned );
			scoreMat.resize( size_t( maxN ) * size_t( maxN ), 0.0f );
			assignedSlot.resize( maxN, 0u );
			u.resize( size_t( maxN ) + 1u, 0.0 );
			v.resize( size_t( maxN ) + 1u, 0.0 );
			p.resize( size_t( maxN ) + 1u, 0u );
			way.resize( size_t( maxN ) + 1u, 0u );
			minv.resize( size_t( maxN ) + 1u, 0.0 );
			used.resize( size_t( maxN ) + 1u, 0u );
		}
	};

	SquadDirectorConfig cfg_{};
	std::vector<RoleAffinityTable> affinityProfiles_{}; // Shared deduplicated role affinities
	std::vector<SquadStateInfo> squads_{};
	std::vector<SquadMemberState> members_{};
	std::array<TokenPool, static_cast<size_t>( AttackTokenKind::Count )> tokenPools_{};
	HungarianScratch hungarian_{};
	float roleHoldFracCs_ =
		0.0f; // Accumulates sub-centisecond time so 240 Hz ticks advance roleHoldCs accurately!

	void initPoolsFromConfig() {
		const uint32_t holdersCap = std::clamp<uint32_t>( cfg_.maxTokenHoldersPerKind, 1u, 1024u );
		const uint32_t cooldownCap = std::clamp<uint32_t>( cfg_.maxTokenCooldowns, 1u, 65536u );
		for ( auto& pool : tokenPools_ ) {
			if ( pool.leases.size() < holdersCap )
				pool.leases.resize( holdersCap );
			if ( pool.cooldowns.size() < cooldownCap )
				pool.cooldowns.resize( cooldownCap );
		}
		const uint32_t hCap =
			std::clamp<uint32_t>( std::max( cfg_.maxHungarianMembers, cfg_.maxMembersPerSquad ), 1u, 256u );
		hungarian_.reserve( hCap );
	}

	static size_t kindIdx( AttackTokenKind k ) noexcept {
		return std::min<size_t>( static_cast<size_t>( k ), static_cast<size_t>( AttackTokenKind::Count ) - 1u );
	}

	uint32_t effectiveTokenCapacity( AttackTokenKind k ) const noexcept {
		uint32_t base = 0u;
		switch ( k ) {
			case AttackTokenKind::Melee:
				base = cfg_.meleeTokenBaseCapacity;
				break;
			case AttackTokenKind::Ranged:
				base = cfg_.rangedTokenBaseCapacity;
				break;
			case AttackTokenKind::Heavy:
				base = cfg_.heavyTokenBaseCapacity;
				break;
			case AttackTokenKind::Count:
				break;
		}
		if ( base == 0u )
			return 0u;
		const uint32_t scaled =
			static_cast<uint32_t>( std::max( 1L, std::lround( float( base ) * cfg_.difficultyScale ) ) );
		const uint32_t poolCap = static_cast<uint32_t>( tokenPools_[kindIdx( k )].leases.size() );
		return std::min<uint32_t>( scaled, poolCap );
	}

	void addCooldown( TokenPool& pool, uint32_t agentId, float durationSec ) noexcept {
		if ( durationSec <= 0.0f || agentId == 0u || pool.cooldowns.empty() )
			return;
		for ( auto& c : pool.cooldowns ) {
			if ( c.active && c.agentId == agentId ) {
				c.remainingSec = std::max( c.remainingSec, durationSec );
				return;
			}
		}
		for ( auto& c : pool.cooldowns ) {
			if ( !c.active ) {
				c = TokenCooldown{ agentId, durationSec, true };
				return;
			}
		}
		size_t shortest = 0u;
		for ( size_t i = 1u; i < pool.cooldowns.size(); ++i ) {
			if ( pool.cooldowns[i].remainingSec < pool.cooldowns[shortest].remainingSec )
				shortest = i;
		}
		pool.cooldowns[shortest] = TokenCooldown{ agentId, durationSec, true };
	}

	bool isOnCooldown( const TokenPool& pool, uint32_t agentId ) const noexcept {
		for ( const auto& c : pool.cooldowns ) {
			if ( c.active && c.agentId == agentId && c.remainingSec > 0.0f )
				return true;
		}
		return false;
	}

	static void fillManeuverRoleTemplate( SquadManeuver maneuver, uint32_t count,
										  std::span<SquadRole> outRoles ) noexcept {
		static constexpr std::array<SquadRole, 6> kPincer = {
			SquadRole::Anchor,	   SquadRole::Flanker, SquadRole::Flanker,
			SquadRole::Suppressor, SquadRole::Pursue,  SquadRole::Support,
		};
		static constexpr std::array<SquadRole, 6> kFlush = {
			SquadRole::Suppressor, SquadRole::Flanker, SquadRole::Anchor,
			SquadRole::Flanker,	   SquadRole::Pursue,  SquadRole::Support,
		};
		static constexpr std::array<SquadRole, 6> kRegroup = {
			SquadRole::Anchor,	SquadRole::Support, SquadRole::Suppressor,
			SquadRole::Lookout, SquadRole::Anchor,	SquadRole::Support,
		};
		static constexpr std::array<SquadRole, 6> kCascade = {
			SquadRole::Lookout, SquadRole::Pursue, SquadRole::Suppressor,
			SquadRole::Flanker, SquadRole::Anchor, SquadRole::Support,
		};
		static constexpr std::array<SquadRole, 6> kInvestigate = {
			SquadRole::Pursue,	SquadRole::Lookout, SquadRole::Flanker,
			SquadRole::Support, SquadRole::Anchor,	SquadRole::Lookout,
		};
		static constexpr std::array<SquadRole, 6> kPatrol = {
			SquadRole::Lookout, SquadRole::Anchor, SquadRole::Support,
			SquadRole::Lookout, SquadRole::Anchor, SquadRole::Support,
		};

		const std::array<SquadRole, 6>* pattern = &kPatrol;
		switch ( maneuver ) {
			case SquadManeuver::Idle:
			case SquadManeuver::Patrol:
				pattern = &kPatrol;
				break;
			case SquadManeuver::Investigate:
				pattern = &kInvestigate;
				break;
			case SquadManeuver::Pincer:
				pattern = &kPincer;
				break;
			case SquadManeuver::FlushFromCover:
				pattern = &kFlush;
				break;
			case SquadManeuver::Regroup:
				pattern = &kRegroup;
				break;
			case SquadManeuver::AlertCascade:
				pattern = &kCascade;
				break;
		}
		const uint32_t n = std::min<uint32_t>( count, static_cast<uint32_t>( outRoles.size() ) );
		for ( uint32_t i = 0u; i < n; ++i )
			outRoles[i] = ( *pattern )[i % pattern->size()];
	}

	float evaluateRoleUtility( const SquadMemberState& m, SquadRole role,
							   const SquadStateInfo& sq ) const noexcept {
		const size_t rIdx = static_cast<size_t>( role );
		const auto& aff = affinityProfiles_[m.affinityProfileIdx];
		float score = ( rIdx < aff.size() ) ? aff[rIdx] : 1.0f;

		const float distToThreat = sq.threatKnown ? simd_length( m.posM() - sq.threatPosM ) : 10.0f;
		const float prox01 = 1.0f / ( 1.0f + distToThreat * 0.1f );
		const float vigor01 = std::clamp( 1.0f - m.fatigue01(), 0.0f, 1.0f );
		const float hp = m.health01();

		switch ( role ) {
			case SquadRole::Anchor:
				score += 0.45f * hp + ( m.inCover() ? 0.35f : 0.0f ) + ( m.isBoss() ? 0.50f : 0.0f );
				break;
			case SquadRole::Flanker:
				score += 0.45f * vigor01 + 0.10f * std::clamp( m.maxSpeedMps() / 6.0f, 0.0f, 1.5f );
				break;
			case SquadRole::Suppressor:
				score += ( m.hasLosToThreat() ? 0.55f : -0.15f ) + ( m.inCover() ? 0.25f : 0.0f );
				break;
			case SquadRole::Pursue:
				score += 0.60f * prox01 + 0.30f * vigor01;
				break;
			case SquadRole::Lookout:
				score += ( m.hasLosToThreat() ? 0.40f : 0.0f ) + 0.25f * ( 1.0f - prox01 );
				break;
			case SquadRole::Support:
				score += 0.35f * ( 1.0f - hp ) + 0.25f * ( 1.0f - prox01 );
				break;
			case SquadRole::Unassigned:
			case SquadRole::Count:
				break;
		}

		if ( m.currentRole == role ) {
			score += cfg_.roleSwitchHysteresisBonus;
			if ( m.roleHoldTimerSec() < cfg_.minRoleHoldSec )
				score += cfg_.roleHoldLockBonus;
		}
		return score;
	}

	static void solveHungarianMaxWeight( HungarianScratch& hs, uint32_t n ) noexcept {
		if ( n == 0u )
			return;
		const size_t stride = hs.maxN;
		// Sanitize non-finite weights (NaN / +-Inf) so Kuhn-Munkres pivoting can never stall or loop!
		double maxScore = -1e30;
		for ( uint32_t i = 0u; i < n; ++i ) {
			for ( uint32_t j = 0u; j < n; ++j ) {
				float& cell = hs.scoreMat[size_t( i ) * stride + j];
				if ( !std::isfinite( cell ) )
					cell = -1e6f;
				maxScore = std::max( maxScore, double( cell ) );
			}
		}

		std::fill( hs.u.begin(), hs.u.begin() + ptrdiff_t( n + 1u ), 0.0 );
		std::fill( hs.v.begin(), hs.v.begin() + ptrdiff_t( n + 1u ), 0.0 );
		std::fill( hs.p.begin(), hs.p.begin() + ptrdiff_t( n + 1u ), 0u );
		std::fill( hs.way.begin(), hs.way.begin() + ptrdiff_t( n + 1u ), 0u );

		for ( uint32_t i = 1u; i <= n; ++i ) {
			hs.p[0] = i;
			uint32_t j0 = 0u;
			std::fill( hs.minv.begin(), hs.minv.begin() + ptrdiff_t( n + 1u ),
					   std::numeric_limits<double>::infinity() );
			std::fill( hs.used.begin(), hs.used.begin() + ptrdiff_t( n + 1u ), uint8_t( 0u ) );

			uint32_t guard = 0u;
			do {
				hs.used[j0] = 1u;
				const uint32_t i0 = hs.p[j0];
				double delta = std::numeric_limits<double>::infinity();
				uint32_t j1 = 0u;
				for ( uint32_t j = 1u; j <= n; ++j ) {
					if ( hs.used[j] )
						continue;
					const double cost =
						maxScore - double( hs.scoreMat[size_t( i0 - 1u ) * stride + ( j - 1u )] );
					const double cur = cost - hs.u[i0] - hs.v[j];
					if ( cur < hs.minv[j] ) {
						hs.minv[j] = cur;
						hs.way[j] = j0;
					}
					if ( hs.minv[j] < delta ) {
						delta = hs.minv[j];
						j1 = j;
					}
				}
				if ( j1 == 0u || !std::isfinite( delta ) )
					break;
				for ( uint32_t j = 0u; j <= n; ++j ) {
					if ( hs.used[j] ) {
						hs.u[hs.p[j]] += delta;
						hs.v[j] -= delta;
					} else {
						hs.minv[j] -= delta;
					}
				}
				j0 = j1;
			} while ( hs.p[j0] != 0u && ++guard <= n + 1u );

			uint32_t augGuard = 0u;
			do {
				const uint32_t j1 = hs.way[j0];
				hs.p[j0] = hs.p[j1];
				j0 = j1;
			} while ( j0 != 0u && ++augGuard <= n + 1u );
		}

		for ( uint32_t i = 0u; i < n; ++i )
			hs.assignedSlot[i] = i;
		for ( uint32_t j = 1u; j <= n; ++j ) {
			if ( hs.p[j] >= 1u && hs.p[j] <= n )
				hs.assignedSlot[hs.p[j] - 1u] = j - 1u;
		}
	}

	SquadStateInfo* findSquad( uint16_t squadId ) noexcept {
		for ( auto& sq : squads_ ) {
			if ( sq.squadId == squadId )
				return &sq;
		}
		return nullptr;
	}

	const SquadStateInfo* findSquad( uint16_t squadId ) const noexcept {
		for ( const auto& sq : squads_ ) {
			if ( sq.squadId == squadId )
				return &sq;
		}
		return nullptr;
	}

	SquadStateInfo& ensureSquad( uint16_t squadId ) {
		if ( auto* existing = findSquad( squadId ) )
			return *existing;
		SquadStateInfo sq{};
		sq.squadId = squadId;
		squads_.push_back( sq );
		return squads_.back();
	}

public:
	explicit SquadDirector( const SquadDirectorConfig& cfg = {} ) : cfg_( cfg ) {
		affinityProfiles_.reserve( 32u );
		squads_.reserve( cfg_.maxSquads );
		members_.reserve( cfg_.maxSquads * cfg_.maxMembersPerSquad );
		initPoolsFromConfig();
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<SquadRoleAssignedEvent>();
		bus.registerEvent<SquadManeuverEvent>();
		bus.registerEvent<AttackTokenEvent>();
	}

	const SquadDirectorConfig& config() const noexcept { return cfg_; }
	void setDifficultyScale( float scale ) noexcept { cfg_.difficultyScale = std::clamp( scale, 0.25f, 4.0f ); }
	float difficultyScale() const noexcept { return cfg_.difficultyScale; }

	// Deduplicated shared role affinity profile registration (Decima Resource sharing).
	uint16_t registerAffinityProfile( const RoleAffinityTable& table ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( affinityProfiles_.size() ); ++i ) {
			if ( std::memcmp( affinityProfiles_[i].data(), table.data(), sizeof( RoleAffinityTable ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( affinityProfiles_.size() );
		affinityProfiles_.push_back( table );
		return idx;
	}

	uint32_t addMember( const SquadMemberDesc& d ) {
		const uint16_t affIdx = registerAffinityProfile( d.roleAffinities );
		SquadMemberState m{};
		m.agentId = d.agentId;
		m.squadId = d.squadId;
		m.setPosM( d.posM );
		m.affinityProfileIdx = affIdx;
		m.setHealth01( d.health01 );
		m.setFatigue01( d.fatigue01 );
		m.maxSpeedCmps =
			static_cast<uint16_t>( std::clamp( std::lround( d.maxSpeedMps * 100.0f ), 0L, 65535L ) );
		m.flags = static_cast<uint8_t>( ( d.alive ? SquadMemberState::kFlagAlive : 0u ) |
										( d.hasLosToThreat ? SquadMemberState::kFlagHasLos : 0u ) |
										( d.inCover ? SquadMemberState::kFlagInCover : 0u ) |
										( d.isBoss ? SquadMemberState::kFlagIsBoss : 0u ) );
		const uint32_t idx = static_cast<uint32_t>( members_.size() );
		members_.push_back( m );
		if ( d.squadId != 0u ) {
			auto& sq = ensureSquad( d.squadId );
			++sq.peakMemberCount;
		}
		return idx;
	}

	void setMemberAffinityProfile( uint32_t agentId, const RoleAffinityTable& table ) {
		if ( auto* m = findMember( agentId ) )
			m->affinityProfileIdx = registerAffinityProfile( table );
	}

	SquadMemberState* findMember( uint32_t agentId ) noexcept {
		for ( auto& m : members_ ) {
			if ( m.agentId == agentId )
				return &m;
		}
		return nullptr;
	}

	const SquadMemberState* findMember( uint32_t agentId ) const noexcept {
		for ( const auto& m : members_ ) {
			if ( m.agentId == agentId )
				return &m;
		}
		return nullptr;
	}

	void setSquadThreat( uint16_t squadId, V3 threatPosM, bool threatKnown, bool threatBehindCover = false,
						 bool anyMemberAlerted = false ) {
		if ( squadId == 0u )
			return;
		auto& sq = ensureSquad( squadId );
		sq.threatPosM = threatPosM;
		sq.threatKnown = threatKnown;
		sq.threatBehindCover = threatBehindCover;
		sq.anyMemberAlerted = anyMemberAlerted || threatKnown;
		if ( !sq.anyMemberAlerted )
			sq.alertCascadeComplete = false;
	}

	void orderManeuver( uint16_t squadId, SquadManeuver maneuver ) {
		if ( squadId == 0u )
			return;
		auto& sq = ensureSquad( squadId );
		sq.forcedManeuver = maneuver;
		sq.hasForcedManeuver = true;
	}

	void clearForcedManeuver( uint16_t squadId ) noexcept {
		if ( auto* sq = findSquad( squadId ) )
			sq->hasForcedManeuver = false;
	}

	uint32_t tokenCapacity( AttackTokenKind kind ) const noexcept { return effectiveTokenCapacity( kind ); }

	uint32_t activeTokenCount( AttackTokenKind kind ) const noexcept {
		return tokenPools_[kindIdx( kind )].activeCount;
	}

	bool hasAttackToken( uint32_t agentId, AttackTokenKind kind ) const noexcept {
		const auto& pool = tokenPools_[kindIdx( kind )];
		for ( const auto& lease : pool.leases ) {
			if ( lease.active && lease.agentId == agentId )
				return true;
		}
		return false;
	}

	TokenRequestResult
	requestAttackToken( uint32_t agentId, AttackTokenKind kind, float priorityScore,
						bool isBossOverride = false, bool isTelegraphed = false, float holdDurationSec = 0.0f,
						engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
						engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		auto& pool = tokenPools_[kindIdx( kind )];
		const uint32_t cap = effectiveTokenCapacity( kind );
		const float duration = holdDurationSec > 0.0f ? holdDurationSec : cfg_.tokenDefaultHoldSec;
		const float effPriority = priorityScore + ( isTelegraphed ? cfg_.telegraphedPriorityBonus : 0.0f ) +
								  ( isBossOverride ? cfg_.bossPriorityBonus : 0.0f );

		for ( auto& lease : pool.leases ) {
			if ( lease.active && lease.agentId == agentId ) {
				lease.priority = std::max( lease.priority, effPriority );
				lease.remainingSec = std::max( lease.remainingSec, duration );
				return TokenRequestResult::AlreadyHeld;
			}
		}

		if ( cap == 0u )
			return TokenRequestResult::DeniedBudgetFull;

		if ( !isBossOverride && isOnCooldown( pool, agentId ) )
			return TokenRequestResult::DeniedCooldown;

		if ( !isBossOverride && pool.globalStaggerTimerSec > 0.0f )
			return TokenRequestResult::DeniedStagger;

		if ( pool.activeCount < cap ) {
			for ( auto& lease : pool.leases ) {
				if ( !lease.active ) {
					lease = TokenLease{ agentId, duration, effPriority, isBossOverride, false, true };
					++pool.activeCount;
					if ( !isBossOverride )
						pool.globalStaggerTimerSec = cfg_.tokenGlobalReissueDelaySec;
					if ( bus != nullptr ) {
						(void)bus->tryPublish<AttackTokenEvent>(
							simTimeNs, sourceDomain,
							AttackTokenEvent{ agentId, 0u, kind, AttackTokenEventAction::Granted, 0u,
											  effPriority } );
					}
					return TokenRequestResult::Granted;
				}
			}
		}

		const size_t leaseCap = pool.leases.size();
		size_t victimIdx = leaseCap;
		float lowestPrio = std::numeric_limits<float>::infinity();
		for ( size_t i = 0u; i < leaseCap; ++i ) {
			const auto& lease = pool.leases[i];
			if ( !lease.active || lease.committed )
				continue;
			if ( lease.isBoss && !isBossOverride )
				continue;
			if ( lease.priority < lowestPrio ) {
				lowestPrio = lease.priority;
				victimIdx = i;
			}
		}

		if ( victimIdx < leaseCap &&
			 ( isBossOverride || effPriority >= lowestPrio + cfg_.preemptPriorityMargin ) ) {
			const uint32_t preemptedId = pool.leases[victimIdx].agentId;
			pool.leases[victimIdx] = TokenLease{ agentId, duration, effPriority, isBossOverride, false, true };
			if ( !isBossOverride )
				pool.globalStaggerTimerSec = cfg_.tokenGlobalReissueDelaySec;
			if ( bus != nullptr ) {
				(void)bus->tryPublish<AttackTokenEvent>( simTimeNs, sourceDomain,
														 AttackTokenEvent{ preemptedId, agentId, kind,
																		   AttackTokenEventAction::Preempted,
																		   0u, lowestPrio } );
				(void)bus->tryPublish<AttackTokenEvent>( simTimeNs, sourceDomain,
														 AttackTokenEvent{ agentId, preemptedId, kind,
																		   AttackTokenEventAction::Granted, 0u,
																		   effPriority } );
			}
			return TokenRequestResult::PreemptedAndGranted;
		}

		return TokenRequestResult::DeniedBudgetFull;
	}

	bool commitAttackToken( uint32_t agentId, AttackTokenKind kind ) noexcept {
		auto& pool = tokenPools_[kindIdx( kind )];
		for ( auto& lease : pool.leases ) {
			if ( lease.active && lease.agentId == agentId ) {
				lease.committed = true;
				return true;
			}
		}
		return false;
	}

	bool releaseAttackToken( uint32_t agentId, AttackTokenKind kind, engine::events::EventBus* bus = nullptr,
							 engine::events::SimTimeNs simTimeNs = 0u,
							 engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		auto& pool = tokenPools_[kindIdx( kind )];
		for ( auto& lease : pool.leases ) {
			if ( lease.active && lease.agentId == agentId ) {
				const float prio = lease.priority;
				lease = TokenLease{};
				if ( pool.activeCount > 0u )
					--pool.activeCount;
				addCooldown( pool, agentId, cfg_.tokenPostReleaseCooldownSec );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<AttackTokenEvent>(
						simTimeNs, sourceDomain,
						AttackTokenEvent{ agentId, 0u, kind, AttackTokenEventAction::Released, 0u, prio } );
				}
				return true;
			}
		}
		return false;
	}

	void tick( float dtSec, engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		if ( dtSec <= 0.0f )
			return;

		uint16_t order = 0u;

		for ( size_t k = 0u; k < static_cast<size_t>( AttackTokenKind::Count ); ++k ) {
			auto& pool = tokenPools_[k];
			const auto kind = static_cast<AttackTokenKind>( k );
			pool.globalStaggerTimerSec = std::max( 0.0f, pool.globalStaggerTimerSec - dtSec );

			for ( auto& lease : pool.leases ) {
				if ( !lease.active )
					continue;
				lease.remainingSec -= dtSec;
				if ( lease.remainingSec <= 0.0f ) {
					const uint32_t expiredId = lease.agentId;
					const float prio = lease.priority;
					lease = TokenLease{};
					if ( pool.activeCount > 0u )
						--pool.activeCount;
					addCooldown( pool, expiredId, cfg_.tokenPostReleaseCooldownSec );
					if ( bus != nullptr ) {
						(void)bus->tryPublish<AttackTokenEvent>(
							simTimeNs, sourceDomain,
							AttackTokenEvent{ expiredId, 0u, kind, AttackTokenEventAction::Expired, 0u, prio },
							{}, order++ );
					}
				}
			}

			for ( auto& cd : pool.cooldowns ) {
				if ( !cd.active )
					continue;
				cd.remainingSec -= dtSec;
				if ( cd.remainingSec <= 0.0f ) {
					cd.active = false;
					cd.remainingSec = 0.0f;
				}
			}
		}

		roleHoldFracCs_ += std::clamp( dtSec * 100.0f, 0.0f, 60000.0f );
		const uint32_t dtCs = static_cast<uint32_t>( roleHoldFracCs_ );
		roleHoldFracCs_ -= float( dtCs );
		for ( auto& m : members_ ) {
			if ( m.alive() )
				m.roleHoldCs =
					static_cast<uint16_t>( std::min<uint32_t>( 65535u, uint32_t( m.roleHoldCs ) + dtCs ) );
			else
				m.currentRole = SquadRole::Unassigned;
		}

		const uint32_t hCap = hungarian_.maxN;
		for ( auto& sq : squads_ ) {
			sq.maneuverTimerSec += dtSec;
			uint32_t aliveCount = 0u;
			V3 sumPos{ 0.f, 0.f, 0.f };
			for ( uint32_t idx = 0u; idx < static_cast<uint32_t>( members_.size() ); ++idx ) {
				const auto& m = members_[idx];
				if ( m.squadId != sq.squadId || !m.alive() )
					continue;
				sumPos += m.posM();
				if ( aliveCount < hCap )
					hungarian_.squadMemberIndices[aliveCount] = idx;
				++aliveCount;
			}
			sq.aliveCount = aliveCount;
			if ( aliveCount == 0u ) {
				sq.maneuver = SquadManeuver::Idle;
				continue;
			}
			sq.centroidM = sumPos * ( 1.0f / float( aliveCount ) );

			float maxSpread = 0.0f;
			for ( uint32_t k = 0u; k < std::min<uint32_t>( aliveCount, hCap ); ++k ) {
				maxSpread =
					std::max( maxSpread,
							  simd_length( members_[hungarian_.squadMemberIndices[k]].posM() - sq.centroidM ) );
			}

			const SquadManeuver prevManeuver = sq.maneuver;
			SquadManeuver nextManeuver = prevManeuver;
			if ( sq.hasForcedManeuver ) {
				nextManeuver = sq.forcedManeuver;
			} else if ( !sq.anyMemberAlerted && !sq.threatKnown ) {
				nextManeuver = SquadManeuver::Patrol;
			} else if ( sq.anyMemberAlerted && !sq.alertCascadeComplete ) {
				nextManeuver = SquadManeuver::AlertCascade;
				if ( prevManeuver == SquadManeuver::AlertCascade && sq.maneuverTimerSec >= 0.5f )
					sq.alertCascadeComplete = true;
			} else {
				const float casualtyRatio = sq.peakMemberCount > 1u
												? ( 1.0f - float( aliveCount ) / float( sq.peakMemberCount ) )
												: 0.0f;
				if ( ( casualtyRatio >= cfg_.regroupCasualtyRatio && aliveCount >= 2u ) ||
					 maxSpread > cfg_.regroupSpreadRadiusM ) {
					nextManeuver = SquadManeuver::Regroup;
				} else if ( sq.threatKnown && sq.threatBehindCover ) {
					nextManeuver = SquadManeuver::FlushFromCover;
				} else if ( sq.threatKnown && aliveCount >= 2u ) {
					nextManeuver = SquadManeuver::Pincer;
				} else {
					nextManeuver = SquadManeuver::Investigate;
				}
			}

			if ( nextManeuver != prevManeuver ) {
				sq.maneuver = nextManeuver;
				sq.maneuverTimerSec = 0.0f;
				if ( bus != nullptr ) {
					const V3 focal = sq.threatKnown ? sq.threatPosM : sq.centroidM;
					(void)bus->tryPublish<SquadManeuverEvent>(
						simTimeNs, sourceDomain,
						SquadManeuverEvent{
							sq.squadId, prevManeuver, nextManeuver, aliveCount, { focal.x, focal.y, focal.z } },
						{}, order++ );
				}
			}

			const uint32_t n = std::min<uint32_t>( aliveCount, hCap );
			fillManeuverRoleTemplate( sq.maneuver, n, hungarian_.roleTemplate );
			for ( uint32_t i = 0u; i < n; ++i ) {
				const auto& m = members_[hungarian_.squadMemberIndices[i]];
				for ( uint32_t j = 0u; j < n; ++j )
					hungarian_.scoreMat[size_t( i ) * size_t( hCap ) + j] =
						evaluateRoleUtility( m, hungarian_.roleTemplate[j], sq );
			}
			solveHungarianMaxWeight( hungarian_, n );

			for ( uint32_t i = 0u; i < n; ++i ) {
				auto& m = members_[hungarian_.squadMemberIndices[i]];
				const uint32_t slotJ = hungarian_.assignedSlot[i];
				const SquadRole newRole = hungarian_.roleTemplate[slotJ];
				if ( m.currentRole != newRole ) {
					const SquadRole prevRole = m.currentRole;
					m.currentRole = newRole;
					m.roleHoldCs = 0u;
					if ( bus != nullptr ) {
						(void)bus->tryPublish<SquadRoleAssignedEvent>(
							simTimeNs, sourceDomain,
							SquadRoleAssignedEvent{ m.agentId, sq.squadId, prevRole, newRole,
													hungarian_.scoreMat[size_t( i ) * size_t( hCap ) + slotJ] },
							{}, order++ );
					}
				}
			}

			if ( aliveCount > hCap ) {
				uint32_t seen = 0u;
				for ( auto& m : members_ ) {
					if ( m.squadId != sq.squadId || !m.alive() )
						continue;
					if ( seen++ < hCap )
						continue;
					SquadRole bestRole = SquadRole::Pursue;
					float bestScore = -1e9f;
					for ( uint8_t r = 1u; r < static_cast<uint8_t>( SquadRole::Count ); ++r ) {
						const auto role = static_cast<SquadRole>( r );
						const float sc = evaluateRoleUtility( m, role, sq );
						if ( sc > bestScore ) {
							bestScore = sc;
							bestRole = role;
						}
					}
					if ( m.currentRole != bestRole ) {
						m.currentRole = bestRole;
						m.roleHoldCs = 0u;
					}
				}
			}
		}
	}

	void syncToHtnWorldState( htn::WorldState& ws, const SquadHtnRelations& rels = {} ) const noexcept {
		(void)ws.retractMatching( rels.hasRole, 2u );
		(void)ws.retractMatching( rels.hasAttackToken, 2u );
		(void)ws.retractMatching( rels.squadState, 2u );

		for ( const auto& m : members_ ) {
			if ( m.alive() && m.currentRole != SquadRole::Unassigned )
				(void)ws.assertFact( rels.hasRole, 2u, m.agentId, static_cast<uint32_t>( m.currentRole ) );
		}

		for ( size_t k = 0u; k < static_cast<size_t>( AttackTokenKind::Count ); ++k ) {
			const auto& pool = tokenPools_[k];
			for ( const auto& lease : pool.leases ) {
				if ( lease.active )
					(void)ws.assertFact( rels.hasAttackToken, 2u, lease.agentId, static_cast<uint32_t>( k ) );
			}
		}

		for ( const auto& sq : squads_ ) {
			if ( sq.aliveCount > 0u )
				(void)ws.assertFact( rels.squadState, 2u, static_cast<uint32_t>( sq.squadId ),
									 static_cast<uint32_t>( sq.maneuver ) );
		}
	}

	static constexpr size_t bytesPerMember() noexcept { return sizeof( SquadMemberState ); }
	size_t memoryFootprintBytes() const noexcept {
		return sizeof( SquadDirector ) + affinityProfiles_.capacity() * sizeof( RoleAffinityTable ) +
			   squads_.capacity() * sizeof( SquadStateInfo ) + members_.capacity() * sizeof( SquadMemberState );
	}

	size_t squadCount() const noexcept { return squads_.size(); }
	size_t memberCount() const noexcept { return members_.size(); }
	size_t affinityProfileCount() const noexcept { return affinityProfiles_.size(); }
	const SquadStateInfo& squadAt( size_t idx ) const noexcept { return squads_[idx]; }
	const SquadStateInfo* getSquad( uint16_t squadId ) const noexcept { return findSquad( squadId ); }
	SquadMemberState& memberAt( size_t idx ) noexcept { return members_[idx]; }
	const SquadMemberState& memberAt( size_t idx ) const noexcept { return members_[idx]; }
	std::span<const SquadMemberState> members() const noexcept { return members_; }
};

} // namespace engine::ai
