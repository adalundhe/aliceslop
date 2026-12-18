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

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Decima-Class Multi-Channel Sensory Perception & Belief Memory
//
// - Ruthlessly memory-compact Decima Resource/Instance split: immutable
//   PerceptionProfile shared via 16-bit index across thousands of instances;
//   32-byte TargetBelief, 16-byte LosCacheEntry, 188-byte PerceptionAgentState
//   (376 B/agent total including 4-target belief memory, continuous-time LOS
//   cache, independent visual sight-age tracking, sub-LSB residuals, and scratch).
// - Dual-cone Sight (foveal + peripheral frustums with vertical FOV, ambient
//   light / rain / fog / crouch visibility attenuation, time-sliced LOS
//   occlusion callback).
// - Hearing (inverse-square + surface attenuation, rain/wind noise-floor
//   masking, sound category tags).
// - Damage / Touch / Proximity stimuli.
// - Explicit Alertness State Machine with hysteresis:
//     Unaware -> Curious -> Investigating -> Alert -> Combat -> Search -> Return
// - Per-target Belief & Decay Memory (last-known position, extrapolated
//   velocity prediction, confidence [0..1], age) and squad-shared alerts
//   (never omniscient player cheating).
// - Direct bridge syncToHtnWorldState(htn::WorldState&) emitting SeesTarget,
//   HeardStimulus, LastKnownPos, and AlertState tuples.
// - SoA batch evaluation across all 18 cores (allCoreTeam()) + 4-wide ARM64
//   NEON cone/distance filtering, 0 heap allocations in steady-state tick().
// ============================================================================

inline constexpr size_t kMaxBeliefsPerAgent = 4u;
inline constexpr size_t kMaxLosCandidatesPerAgent = 4u;
inline constexpr size_t kMaxLosCachePerAgent = 4u;
inline constexpr float kPerceptionSpeedOfSoundMps = 343.0f;

enum class AlertState : uint8_t {
	Unaware = 0,
	Curious = 1,
	Investigating = 2,
	Alert = 3,
	Combat = 4,
	Search = 5,
	Return = 6,
};

[[nodiscard]] inline constexpr const char* alertStateName( AlertState s ) noexcept {
	switch ( s ) {
		case AlertState::Unaware:
			return "Unaware";
		case AlertState::Curious:
			return "Curious";
		case AlertState::Investigating:
			return "Investigating";
		case AlertState::Alert:
			return "Alert";
		case AlertState::Combat:
			return "Combat";
		case AlertState::Search:
			return "Search";
		case AlertState::Return:
			return "Return";
	}
	return "Unknown";
}

enum class StimulusChannel : uint8_t {
	None = 0,
	SightFoveal = 1,
	SightPeripheral = 2,
	Hearing = 3,
	Damage = 4,
	Touch = 5,
	Proximity = 6,
	SharedAlert = 7,
};

enum class SoundCategory : uint8_t {
	Generic = 0,
	Footstep = 1,
	Voice = 2,
	WeaponImpact = 3,
	Explosion = 4,
	GlassBreak = 5,
	Foliage = 6,
	Whistle = 7,
};

// Trivially copyable cross-system EventBus events for perception & squad comms.
struct StimulusPerceivedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t observerId = 0u;
	uint32_t sourceId = 0u;
	float posM[3]{};
	float strength01 = 0.f;
	StimulusChannel channel = StimulusChannel::None;
	SoundCategory soundCategory = SoundCategory::Generic;
	AlertState alertState = AlertState::Unaware;
	uint8_t pad = 0u;
};
static_assert( std::is_trivially_copyable_v<StimulusPerceivedEvent> );

struct AlertSharedEvent {
	static constexpr size_t kRingCapacity = 256u;
	uint32_t senderId = 0u;
	uint32_t targetId = 0u;
	uint16_t squadId = 0u;
	uint16_t teamId = 0u;
	float senderPosM[3]{};
	float reportedPosM[3]{};
	float reportedVelMps[3]{};
	float confidence01 = 0.f;
	AlertState senderState = AlertState::Unaware;
	uint8_t pad[3]{};
};
static_assert( std::is_trivially_copyable_v<AlertSharedEvent> );

struct PerceptionConfig {
	uint32_t maxAgents = 512u;
	uint32_t maxTargets = 128u;
	uint32_t maxAcousticEventsPerTick = 256u;
	uint32_t losBudgetPerTick = 64u;
	uint32_t maxBeliefsPerAgent = uint32_t( kMaxBeliefsPerAgent );
	uint32_t maxLosCandidatesPerAgent = uint32_t( kMaxLosCandidatesPerAgent );
	uint32_t maxLosCachePerAgent = uint32_t( kMaxLosCachePerAgent );
	float curiousThreshold = 0.15f;
	float investigatingThreshold = 0.40f;
	float alertThreshold = 0.70f;
	float combatThreshold = 0.95f;
	float hysteresisMargin = 0.08f;
	float searchDurationSec = 6.0f;
	float returnDurationSec = 4.0f;
	float defaultBeliefDecayRate = 0.12f;
	float defaultMaxExtrapolationSec = 2.5f;
	float rainSightAttenuationMax = 0.45f;
	float fogSightAttenuationMax = 0.65f;
	float crouchVisibilityFactor = 0.60f;
	float rainHearingNoiseFloorDb = 28.0f;
	float windHearingNoiseFloorDb = 18.0f;
	float squadShareConfidenceScale = 0.85f;
	float squadShareRadiusM = 25.0f;
	uint32_t parallelMinAgents = 32u;

	[[nodiscard]] static engine::core::ConfigResult<PerceptionConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PerceptionConfig cfg{};
		cfg.maxAgents = r.requireUint( "max_agents", 1u, 1048576u );
		cfg.maxTargets = r.requireUint( "max_targets", 1u, 65536u );
		cfg.maxAcousticEventsPerTick = r.requireUint( "max_acoustic_events_per_tick", 1u, 65536u );
		cfg.losBudgetPerTick = r.requireUint( "los_budget_per_tick", 1u, 1048576u );
		if ( obj.contains( "max_beliefs_per_agent" ) )
			cfg.maxBeliefsPerAgent = r.requireUint( "max_beliefs_per_agent", 1u, 128u );
		if ( obj.contains( "max_los_candidates_per_agent" ) )
			cfg.maxLosCandidatesPerAgent = r.requireUint( "max_los_candidates_per_agent", 1u, 64u );
		if ( obj.contains( "max_los_cache_per_agent" ) )
			cfg.maxLosCachePerAgent = r.requireUint( "max_los_cache_per_agent", 1u, 128u );
		cfg.curiousThreshold = r.requireFloat( "curious_threshold", 0.01f, 0.99f );
		cfg.investigatingThreshold = r.requireFloat( "investigating_threshold", 0.02f, 0.99f );
		cfg.alertThreshold = r.requireFloat( "alert_threshold", 0.05f, 0.99f );
		cfg.combatThreshold = r.requireFloat( "combat_threshold", 0.10f, 1.0f );
		cfg.hysteresisMargin = r.requireFloat( "hysteresis_margin", 0.0f, 0.40f );
		cfg.searchDurationSec = r.requireFloat( "search_duration_sec", 0.1f, 120.0f );
		cfg.returnDurationSec = r.requireFloat( "return_duration_sec", 0.1f, 120.0f );
		cfg.defaultBeliefDecayRate = r.requireFloat( "default_belief_decay_rate", 0.001f, 10.0f );
		cfg.defaultMaxExtrapolationSec = r.requireFloat( "default_max_extrapolation_sec", 0.0f, 30.0f );
		cfg.rainSightAttenuationMax = r.requireFloat( "rain_sight_attenuation_max", 0.0f, 0.95f );
		cfg.fogSightAttenuationMax = r.requireFloat( "fog_sight_attenuation_max", 0.0f, 0.95f );
		cfg.crouchVisibilityFactor = r.requireFloat( "crouch_visibility_factor", 0.05f, 1.0f );
		cfg.rainHearingNoiseFloorDb = r.requireFloat( "rain_hearing_noise_floor_db", 0.0f, 100.0f );
		cfg.windHearingNoiseFloorDb = r.requireFloat( "wind_hearing_noise_floor_db", 0.0f, 100.0f );
		cfg.squadShareConfidenceScale = r.requireFloat( "squad_share_confidence_scale", 0.1f, 1.0f );
		cfg.squadShareRadiusM = r.requireFloat( "squad_share_radius_m", 0.5f, 500.0f );
		cfg.parallelMinAgents = r.requireUint( "parallel_min_agents", 1u, 65536u );
		if ( r.ok() && !( cfg.curiousThreshold < cfg.investigatingThreshold &&
						  cfg.investigatingThreshold < cfg.alertThreshold &&
						  cfg.alertThreshold < cfg.combatThreshold ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "curious_threshold",
					"alertness thresholds must be strictly increasing" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<PerceptionConfig>( std::move( st ).error() );
		return engine::core::configOk<PerceptionConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PerceptionConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PerceptionConfig>( "AI/Perception" );
	}
};

struct PerceptionEnvironment {
	float ambientLight01 = 1.0f;	   // [0..1] 0=pitch dark, 1=daylight
	float rainIntensity01 = 0.0f;	   // [0..1]
	float fogDensity01 = 0.0f;		   // [0..1]
	float windIntensity01 = 0.0f;	   // [0..1]
	float ambientNoiseFloorDb = 20.0f; // Baseline ambient acoustic floor (dB SPL)
};

// Shared immutable Decima sensory resource (deduplicated once per archetype, 0 per-agent duplication).
struct PerceptionProfile {
	float fovealRangeM = 28.0f;
	float fovealHalfAngleRad = 0.45f;
	float peripheralRangeM = 16.0f;
	float peripheralHalfAngleRad = 1.15f;
	float verticalHalfAngleRad = 0.65f;
	float fovealGainPerSec = 1.80f;
	float peripheralGainPerSec = 0.75f;
	float lowLightSensitivity = 0.35f;
	float hearingRangeM = 30.0f;
	float hearingSensitivityDb = 32.0f;
	float hearingGainScale = 0.85f;
	float proximityRadiusM = 2.2f;
	float proximityGainPerSec = 2.50f;
	float damageAlertImpulse = 1.0f;
	float alertnessDecayPerSec = 0.14f;
	float beliefDecayRate = 0.12f;
	float searchDurationSec = 6.0f;
	float returnDurationSec = 4.0f;
	float maxExtrapolationSec = 2.5f;
	uint16_t teamId = 1u;
	uint16_t squadId = 0u;
};

struct PerceptionTarget {
	uint32_t targetId = 0u;
	V3 posM{};
	V3 velMps{};
	float visibilityScale = 1.0f;
	uint16_t teamId = 0u;
	bool crouched = false;
	bool active = true;
};

enum class AcousticDelivery : uint8_t {
	Auto = 0,		// Impulses (Explosion/WeaponImpact/GlassBreak) apply once; sustained categories integrate * dtSec
	Continuous = 1, // Rate-based per-tick sound stream: awareness gain integrates as strength * dtSec
	Impulse = 2,	// Discrete one-shot transient sound: awareness gain adds strength once
};

[[nodiscard]] inline constexpr bool isImpulseAcoustic( SoundCategory category,
													   AcousticDelivery delivery ) noexcept {
	if ( delivery == AcousticDelivery::Impulse )
		return true;
	if ( delivery == AcousticDelivery::Continuous )
		return false;
	return category == SoundCategory::Explosion || category == SoundCategory::WeaponImpact ||
		   category == SoundCategory::GlassBreak;
}

struct AcousticStimulus {
	uint32_t sourceId = 0u;
	V3 posM{};
	float loudnessDb = 65.0f;
	float maxRangeM = 35.0f;
	float surfaceAttenuationDb = 0.0f;
	SoundCategory category = SoundCategory::Generic;
	uint16_t sourceTeamId = 0u;
	AcousticDelivery delivery = AcousticDelivery::Auto;
	float occurrenceOffsetSec = 0.0f; // Discrete impulse occurrence offset within [0, dt] (0 = start of tick)
};

struct DamageStimulus {
	uint32_t victimAgentId = 0u;
	uint32_t attackerId = 0u;
	V3 sourcePosM{};
	float magnitude01 = 1.0f;
};

enum class TouchDelivery : uint8_t {
	Impulse = 0,	// Discrete contact/strike/grab/pain event: awareness gain adds strength once
	Continuous = 1, // Sustained per-tick contact/thermal/ambient stream: integrates strength * dtSec
};

struct TouchStimulus {
	uint32_t observerAgentId = 0u;
	uint32_t sourceId = 0u;
	V3 contactPosM{};
	float strength01 = 0.75f;
	TouchDelivery delivery = TouchDelivery::Impulse;
	float maxAwareness01 = 1.0f; // Ceiling for continuous ambient/non-threat cues (1.0 = uncapped)
};

// Compact 32-byte per-target belief record (4 beliefs = 128 B = 1 M5 Max cache line!).
struct TargetBelief {
	static constexpr uint8_t kFlagActive = 1u << 0u;
	static constexpr uint8_t kFlagVisible = 1u << 1u;
	static constexpr uint8_t kFlagEverSeen = 1u << 2u;

	uint32_t targetId = 0u;
	float lastKnownPosRaw[3]{};
	float ageSec = 0.0f;
	int16_t velCmps[3]{};  // +-327.67 m/s at 1 cm/s precision
	uint16_t confQ16 = 0u; // [0..65535] -> [0..1]
	uint16_t lastSeenCs = 65535u;
	StimulusChannel lastChannel = StimulusChannel::None;
	uint8_t flags = 0u;

	[[nodiscard]] bool isActive() const noexcept { return ( flags & kFlagActive ) != 0u; }
	[[nodiscard]] bool isCurrentlyVisible() const noexcept { return ( flags & kFlagVisible ) != 0u; }
	[[nodiscard]] bool hasBeenSeen() const noexcept { return ( flags & kFlagEverSeen ) != 0u; }
	[[nodiscard]] float confidence01() const noexcept { return float( confQ16 ) * ( 1.0f / 65535.0f ); }
	[[nodiscard]] V3 lastKnownPosM() const noexcept {
		return V3{ lastKnownPosRaw[0], lastKnownPosRaw[1], lastKnownPosRaw[2] };
	}
	[[nodiscard]] V3 lastKnownVelMps() const noexcept {
		return V3{ float( velCmps[0] ) * 0.01f, float( velCmps[1] ) * 0.01f, float( velCmps[2] ) * 0.01f };
	}
	[[nodiscard]] V3 predictedPosM( float maxExtrapolationSec ) const noexcept {
		const float extrapT = std::min( ageSec, maxExtrapolationSec );
		return lastKnownPosM() + lastKnownVelMps() * extrapT;
	}

	void setActive( bool v ) noexcept {
		if ( v )
			flags |= kFlagActive;
		else
			flags &= static_cast<uint8_t>( ~kFlagActive );
	}
	void setCurrentlyVisible( bool v ) noexcept {
		if ( v )
			flags |= kFlagVisible;
		else
			flags &= static_cast<uint8_t>( ~kFlagVisible );
	}
	void setHasBeenSeen( bool v ) noexcept {
		if ( v )
			flags |= kFlagEverSeen;
		else
			flags &= static_cast<uint8_t>( ~kFlagEverSeen );
	}
	void setConfidence01( float c ) noexcept {
		confQ16 = static_cast<uint16_t>( std::lround( std::clamp( c, 0.0f, 1.0f ) * 65535.0f ) );
	}
	void setPos( V3 p ) noexcept {
		lastKnownPosRaw[0] = p.x;
		lastKnownPosRaw[1] = p.y;
		lastKnownPosRaw[2] = p.z;
	}
	void setVel( V3 v ) noexcept {
		velCmps[0] = static_cast<int16_t>( std::clamp( std::lround( v.x * 100.0f ), -32767L, 32767L ) );
		velCmps[1] = static_cast<int16_t>( std::clamp( std::lround( v.y * 100.0f ), -32767L, 32767L ) );
		velCmps[2] = static_cast<int16_t>( std::clamp( std::lround( v.z * 100.0f ), -32767L, 32767L ) );
	}
};
static_assert( sizeof( TargetBelief ) == 32u );
static_assert( std::is_trivially_copyable_v<TargetBelief> );

// Compact 188-byte per-agent perception instance (profile shared via 16-bit index!).
struct PerceptionAgentState {
	static constexpr uint8_t kFlagActive = 1u << 0u;
	static constexpr uint8_t kFlagHadVisualLock = 1u << 1u;
	static constexpr uint8_t kFlagHeardThisTick = 1u << 2u;

	uint32_t agentId = 0u;
	float eyePosRaw[3]{};
	float forwardRaw[3]{ 1.f, 0.f, 0.f };
	float lastSoundPosRaw[3]{};
	float awareness01 = 0.0f;
	float stateTimerSec = 0.0f;
	uint16_t profileIdx = 0u;
	uint16_t teamId = 1u;
	uint16_t squadId = 0u;
	uint16_t lastSoundStrengthQ16 = 0u;
	AlertState alertState = AlertState::Unaware;
	AlertState previousAlertState = AlertState::Unaware;
	SoundCategory lastSoundCategory = SoundCategory::Generic;
	uint8_t flags = kFlagActive;
	std::array<TargetBelief, kMaxBeliefsPerAgent> beliefs{};

	[[nodiscard]] V3 eyePosM() const noexcept { return V3{ eyePosRaw[0], eyePosRaw[1], eyePosRaw[2] }; }
	[[nodiscard]] V3 forwardM() const noexcept { return V3{ forwardRaw[0], forwardRaw[1], forwardRaw[2] }; }
	[[nodiscard]] V3 lastSoundPosM() const noexcept {
		return V3{ lastSoundPosRaw[0], lastSoundPosRaw[1], lastSoundPosRaw[2] };
	}
	[[nodiscard]] bool isActive() const noexcept { return ( flags & kFlagActive ) != 0u; }
	[[nodiscard]] bool hadVisualLock() const noexcept { return ( flags & kFlagHadVisualLock ) != 0u; }
	[[nodiscard]] bool heardThisTick() const noexcept { return ( flags & kFlagHeardThisTick ) != 0u; }
	[[nodiscard]] float lastSoundStrength01() const noexcept {
		return float( lastSoundStrengthQ16 ) * ( 1.0f / 65535.0f );
	}

	void setEyePos( V3 p ) noexcept {
		eyePosRaw[0] = p.x;
		eyePosRaw[1] = p.y;
		eyePosRaw[2] = p.z;
	}
	void setForward( V3 f ) noexcept {
		forwardRaw[0] = f.x;
		forwardRaw[1] = f.y;
		forwardRaw[2] = f.z;
	}
	void setFlag( uint8_t bit, bool v ) noexcept {
		if ( v )
			flags |= bit;
		else
			flags &= static_cast<uint8_t>( ~bit );
	}

	[[nodiscard]] const TargetBelief* primaryBelief() const noexcept {
		const TargetBelief* best = nullptr;
		for ( const auto& b : beliefs ) {
			if ( !b.isActive() )
				continue;
			if ( !best || b.confQ16 > best->confQ16 )
				best = &b;
		}
		return best;
	}

	[[nodiscard]] const TargetBelief* findBelief( uint32_t targetId ) const noexcept {
		for ( const auto& b : beliefs ) {
			if ( b.isActive() && b.targetId == targetId )
				return &b;
		}
		return nullptr;
	}
};
static_assert( sizeof( PerceptionAgentState ) == 188u );
static_assert( std::is_trivially_copyable_v<PerceptionAgentState> );

// Configurable HTN WorldState relation IDs for Perception bridge.
struct PerceptionHtnRelations {
	uint16_t seesTarget = 10u;	  // arity 2: (agentId, targetId)
	uint16_t heardStimulus = 11u; // arity 3: (agentId, soundCategory, intensityPermille)
	uint16_t lastKnownPos = 12u;  // arity 4: (agentId, encXCm, encYCm, encZCm)
	uint16_t alertState = 13u;	  // arity 2: (agentId, AlertState)
};

// Exact reversible centimetre encoding for 3D positions stored in uint32_t HTN tuple fields.
[[nodiscard]] inline uint32_t encodeHtnCoordM( float meters ) noexcept {
	const int32_t cm = static_cast<int32_t>( std::lround( meters * 100.0f ) );
	return static_cast<uint32_t>( cm );
}

[[nodiscard]] inline float decodeHtnCoordM( uint32_t encoded ) noexcept {
	return static_cast<float>( static_cast<int32_t>( encoded ) ) * 0.01f;
}

// Zero-allocation LOS occlusion callback handle (returns true if line of sight is unobstructed).
struct LosCallback {
	using Fn = bool ( * )( void* ctx, V3 fromM, V3 toM, uint32_t observerId, uint32_t targetId ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] bool test( V3 fromM, V3 toM, uint32_t observerId, uint32_t targetId ) const noexcept {
		return fn ? fn( ctx, fromM, toM, observerId, targetId ) : true;
	}

	template <class Callable> static LosCallback bind( Callable& callable ) noexcept {
		return LosCallback{
			[]( void* p, V3 fromM, V3 toM, uint32_t obsId, uint32_t tgtId ) noexcept -> bool {
				return ( *static_cast<Callable*>( p ) )( fromM, toM, obsId, tgtId );
			},
			std::addressof( callable ),
		};
	}
};

class PerceptionSystem {
	struct LosCandidate {
		uint16_t targetIdx = 0u;
		uint16_t gainQ12 = 0u; // [0..16.0] gain/s at 1/4096 precision
		uint16_t distCm = 0u;
		StimulusChannel channel = StimulusChannel::None;
		uint8_t losClear = 0u;
	};
	static_assert( sizeof( LosCandidate ) == 8u );

	struct LosCacheEntry {
		double lastCheckSec = 0.0;
		uint32_t targetId = 0u;
		uint8_t flags = 0u; // bit 0: valid, bit 1: visible
		uint8_t pad[3]{};
	};
	static_assert( sizeof( LosCacheEntry ) == 16u );

	struct PerAgentScratch {
		static constexpr uint8_t kHasContSound = 1u << 0u;
		static constexpr uint8_t kHasImpSound = 1u << 1u;
		static constexpr uint8_t kHasMultiImpSound = 1u << 2u;
		static constexpr uint8_t kEmitStimulus = 1u << 3u;
		static constexpr uint8_t kEmitShare = 1u << 4u;

		std::array<LosCandidate, kMaxLosCandidatesPerAgent> losCandidates{}; // 32 B
		uint32_t stimSourceId = 0u;
		float stimPosM[3]{};
		uint32_t contSoundIdx = UINT32_MAX;
		uint32_t impSoundIdx = UINT32_MAX;
		uint16_t contSoundStrengthQ16 = 0u;
		uint16_t impSoundStrengthQ16 = 0u;
		uint16_t proxTargetIdx = 0xFFFFu;
		uint16_t proxStrengthQ12 = 0u;
		uint16_t stimStrengthQ16 = 0u;
		uint8_t losCandidateCount = 0u;
		SoundCategory soundCategory = SoundCategory::Generic;
		StimulusChannel stimChannel = StimulusChannel::None;
		uint8_t flags = 0u;
		uint8_t pad[2]{};
	};
	static_assert( sizeof( PerAgentScratch ) == 72u );

	PerceptionConfig cfg_{};
	std::vector<PerceptionProfile> profiles_{}; // Shared immutable sensory resources!
	std::vector<PerceptionAgentState> agents_{};
	size_t losCacheStride_ = kMaxLosCachePerAgent;
	size_t extraBeliefStride_ = 0u;
	size_t extraLosCandStride_ = 0u;
	std::vector<LosCacheEntry> losCachesFlat_{};
	std::vector<TargetBelief> extraBeliefs_{};
	std::vector<double> beliefLastSeenAgeSec_{};
	std::vector<float> beliefConfResid_{};
	std::vector<LosCandidate> extraLosCandidates_{};
	std::vector<PerAgentScratch> scratch_{};
	static constexpr double kNeverSeenAgeSec = -1.0;
	double simTimeSec_ = 0.0;

	// SoA target buffers padded to multiples of 4 for 4-wide ARM64 NEON sight filtering.
	std::vector<PerceptionTarget> targets_{};
	alignas( 16 ) std::vector<float> tgtPosX_{};
	alignas( 16 ) std::vector<float> tgtPosY_{};
	alignas( 16 ) std::vector<float> tgtPosZ_{};
	alignas( 16 ) std::vector<float> tgtVisFactor_{};
	std::vector<uint16_t> tgtTeam_{};
	std::vector<uint8_t> tgtActive_{};

	// Pre-allocated per-tick stimulus queues (cleared by count=0, zero heap allocs!).
	std::vector<AcousticStimulus> acousticQueue_{};
	size_t acousticCount_ = 0u;
	std::vector<DamageStimulus> damageQueue_{};
	size_t damageCount_ = 0u;
	std::vector<TouchStimulus> touchQueue_{};
	size_t touchCount_ = 0u;
	std::vector<AlertSharedEvent> sharedAlertQueue_{};
	size_t sharedAlertCount_ = 0u;

	uint32_t losRoundRobinCursor_ = 0u;
	uint32_t lastTickLosChecks_ = 0u;
	uint32_t zeroRequestedAgentSlot_ = UINT32_MAX;
	std::vector<std::pair<engine::ecs::Entity, uint32_t>> entityAgentBindings_{};

	static V3 safeNormalize3( V3 v, V3 fallback = V3{ 1.f, 0.f, 0.f } ) noexcept {
		const float l2 = simd_length_squared( v );
		return ( l2 > 1e-12f && std::isfinite( l2 ) ) ? ( v * ( 1.f / std::sqrt( l2 ) ) ) : fallback;
	}

	static float clamp01( float x ) noexcept { return std::clamp( x, 0.0f, 1.0f ); }

	void syncTargetSoA() noexcept {
		const size_t n = targets_.size();
		const size_t padded = ( n + 3u ) & ~size_t( 3u );
		for ( size_t i = 0u; i < n; ++i ) {
			const auto& t = targets_[i];
			tgtPosX_[i] = t.posM.x;
			tgtPosY_[i] = t.posM.y;
			tgtPosZ_[i] = t.posM.z;
			const float crouchMul = t.crouched ? cfg_.crouchVisibilityFactor : 1.0f;
			tgtVisFactor_[i] = std::clamp( t.visibilityScale * crouchMul, 0.05f, 2.0f );
			tgtTeam_[i] = t.teamId;
			tgtActive_[i] = t.active ? 1u : 0u;
		}
		for ( size_t i = n; i < padded; ++i ) {
			tgtPosX_[i] = 1e9f;
			tgtPosY_[i] = 1e9f;
			tgtPosZ_[i] = 1e9f;
			tgtVisFactor_[i] = 0.0f;
			tgtTeam_[i] = 0xFFFFu;
			tgtActive_[i] = 0u;
		}
	}

	size_t maxBeliefsPerAgent() const noexcept { return kMaxBeliefsPerAgent + extraBeliefStride_; }
	size_t maxLosCandidatesPerAgent() const noexcept { return kMaxLosCandidatesPerAgent + extraLosCandStride_; }

	TargetBelief& beliefAt( size_t agentIdx, size_t bIdx ) noexcept {
		return bIdx < kMaxBeliefsPerAgent
				   ? agents_[agentIdx].beliefs[bIdx]
				   : extraBeliefs_[agentIdx * extraBeliefStride_ + ( bIdx - kMaxBeliefsPerAgent )];
	}
	const TargetBelief& beliefAt( size_t agentIdx, size_t bIdx ) const noexcept {
		return bIdx < kMaxBeliefsPerAgent
				   ? agents_[agentIdx].beliefs[bIdx]
				   : extraBeliefs_[agentIdx * extraBeliefStride_ + ( bIdx - kMaxBeliefsPerAgent )];
	}
	LosCandidate& losCandAt( size_t agentIdx, size_t cIdx ) noexcept {
		return cIdx < kMaxLosCandidatesPerAgent
				   ? scratch_[agentIdx].losCandidates[cIdx]
				   : extraLosCandidates_[agentIdx * extraLosCandStride_ + ( cIdx - kMaxLosCandidatesPerAgent )];
	}
	double& beliefLastSeenAgeAt( size_t agentIdx, size_t bIdx ) noexcept {
		return beliefLastSeenAgeSec_[agentIdx * maxBeliefsPerAgent() + bIdx];
	}
	double beliefLastSeenAgeAt( size_t agentIdx, size_t bIdx ) const noexcept {
		return beliefLastSeenAgeSec_[agentIdx * maxBeliefsPerAgent() + bIdx];
	}
	float& beliefConfResidAt( size_t agentIdx, size_t bIdx ) noexcept {
		return beliefConfResid_[agentIdx * maxBeliefsPerAgent() + bIdx];
	}
	float beliefConfResidAt( size_t agentIdx, size_t bIdx ) const noexcept {
		return beliefConfResid_[agentIdx * maxBeliefsPerAgent() + bIdx];
	}
	[[nodiscard]] float exactBeliefConfidence01( size_t agentIdx, size_t bIdx ) const noexcept {
		return clamp01( beliefAt( agentIdx, bIdx ).confidence01() + beliefConfResidAt( agentIdx, bIdx ) );
	}
	void setBeliefConfidence01( size_t agentIdx, size_t bIdx, float conf ) noexcept {
		const float c = clamp01( conf );
		auto& b = beliefAt( agentIdx, bIdx );
		b.setConfidence01( c );
		beliefConfResidAt( agentIdx, bIdx ) = ( c > 0.0f && c < 1.0f ) ? ( c - b.confidence01() ) : 0.0f;
	}

	size_t acquireBeliefSlotIndex( size_t agentIdx, uint32_t targetId ) noexcept {
		const size_t nB = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < nB; ++i ) {
			auto& b = beliefAt( agentIdx, i );
			if ( b.isActive() && b.targetId == targetId )
				return i;
		}
		for ( size_t i = 0u; i < nB; ++i ) {
			auto& b = beliefAt( agentIdx, i );
			if ( !b.isActive() ) {
				b = TargetBelief{};
				b.targetId = targetId;
				b.setActive( true );
				beliefLastSeenAgeAt( agentIdx, i ) = kNeverSeenAgeSec;
				beliefConfResidAt( agentIdx, i ) = 0.0f;
				return i;
			}
		}
		size_t worst = 0u;
		for ( size_t i = 1u; i < nB; ++i ) {
			if ( beliefAt( agentIdx, i ).confQ16 < beliefAt( agentIdx, worst ).confQ16 )
				worst = i;
		}
		auto& dst = beliefAt( agentIdx, worst );
		dst = TargetBelief{};
		dst.targetId = targetId;
		dst.setActive( true );
		beliefLastSeenAgeAt( agentIdx, worst ) = kNeverSeenAgeSec;
		beliefConfResidAt( agentIdx, worst ) = 0.0f;
		return worst;
	}

	size_t findLosCacheIndex( size_t agentIdx, uint32_t targetId ) const noexcept {
		const size_t base = agentIdx * losCacheStride_;
		for ( size_t i = 0u; i < losCacheStride_; ++i ) {
			const auto& e = losCachesFlat_[base + i];
			if ( ( e.flags & 1u ) != 0u && e.targetId == targetId )
				return base + i;
		}
		return SIZE_MAX;
	}

	size_t upsertLosCacheIndex( size_t agentIdx, uint32_t targetId ) noexcept {
		const size_t existing = findLosCacheIndex( agentIdx, targetId );
		if ( existing != SIZE_MAX )
			return existing;
		const size_t base = agentIdx * losCacheStride_;
		for ( size_t i = 0u; i < losCacheStride_; ++i ) {
			auto& e = losCachesFlat_[base + i];
			if ( ( e.flags & 1u ) == 0u ) {
				e = LosCacheEntry{ simTimeSec_, targetId, 1u, {} };
				return base + i;
			}
		}
		size_t oldest = 0u;
		for ( size_t i = 1u; i < losCacheStride_; ++i ) {
			if ( losCachesFlat_[base + i].lastCheckSec < losCachesFlat_[base + oldest].lastCheckSec )
				oldest = i;
		}
		losCachesFlat_[base + oldest] = LosCacheEntry{ simTimeSec_, targetId, 1u, {} };
		return base + oldest;
	}

	[[nodiscard]] static uint16_t evaluateAcousticStrengthQ16( const AcousticStimulus& stim, V3 eyePos,
															   const PerceptionProfile& prof,
															   float effectiveThresholdDb,
															   uint16_t agTeamId ) noexcept {
		if ( stim.sourceTeamId == agTeamId )
			return 0u;
		const V3 diff = stim.posM - eyePos;
		const float maxR = std::min( stim.maxRangeM, prof.hearingRangeM );
		const float dSq = simd_length_squared( diff );
		if ( dSq > maxR * maxR )
			return 0u;
		const float distM = std::sqrt( std::max( 0.0f, dSq ) );
		const float spreadLossDb = 20.0f * std::log10( std::max( 1.0f, distM ) );
		const float receivedDb = stim.loudnessDb - spreadLossDb - stim.surfaceAttenuationDb;
		const float snrDb = receivedDb - effectiveThresholdDb;
		if ( snrDb <= 0.0f )
			return 0u;
		const float clampedStrength = clamp01( clamp01( snrDb / 35.0f ) * prof.hearingGainScale );
		return static_cast<uint16_t>( std::lround( clampedStrength * 65535.0f ) );
	}

	void evaluateAgentBroadphase( size_t agentIdx, const PerceptionEnvironment& env ) noexcept {
		const auto& ag = agents_[agentIdx];
		auto& sc = scratch_[agentIdx];
		sc.losCandidateCount = 0u;
		sc.proxTargetIdx = 0xFFFFu;
		sc.proxStrengthQ12 = 0u;
		sc.contSoundIdx = UINT32_MAX;
		sc.impSoundIdx = UINT32_MAX;
		sc.contSoundStrengthQ16 = 0u;
		sc.impSoundStrengthQ16 = 0u;
		sc.soundCategory = SoundCategory::Generic;
		sc.flags = 0u;

		if ( !ag.isActive() )
			return;

		const auto& prof = profiles_[ag.profileIdx];
		const float lightFactor =
			prof.lowLightSensitivity + ( 1.0f - prof.lowLightSensitivity ) * clamp01( env.ambientLight01 );
		const float rainFactor = 1.0f - cfg_.rainSightAttenuationMax * clamp01( env.rainIntensity01 );
		const float fogFactor = 1.0f - cfg_.fogSightAttenuationMax * clamp01( env.fogDensity01 );
		const float envVisMult = std::clamp( lightFactor * rainFactor * fogFactor, 0.05f, 1.0f );

		const float fovRangeBase = prof.fovealRangeM * envVisMult;
		const float perRangeBase = prof.peripheralRangeM * envVisMult;
		const float maxRangeBase = std::max( fovRangeBase, perRangeBase );
		const float proxRad = prof.proximityRadiusM;
		const float proxRadSq = proxRad * proxRad;

		const float cosFov = std::cos( std::clamp( prof.fovealHalfAngleRad, 0.02f, 1.56f ) );
		const float cosPer = std::cos( std::clamp( prof.peripheralHalfAngleRad, 0.02f, 1.56f ) );
		const float cosFovSq = cosFov * cosFov;
		const float cosPerSq = cosPer * cosPer;
		const float tanVert = std::tan( std::clamp( prof.verticalHalfAngleRad, 0.02f, 1.55f ) );
		const float tanVertSq = tanVert * tanVert;

		const float hFwdLenSq = ag.forwardRaw[0] * ag.forwardRaw[0] + ag.forwardRaw[1] * ag.forwardRaw[1];
		const float invHFwd = hFwdLenSq > 1e-10f ? ( 1.0f / std::sqrt( hFwdLenSq ) ) : 1.0f;
		const float fwdX = hFwdLenSq > 1e-10f ? ag.forwardRaw[0] * invHFwd : 1.0f;
		const float fwdY = hFwdLenSq > 1e-10f ? ag.forwardRaw[1] * invHFwd : 0.0f;

		const size_t nTargets = targets_.size();
		const float ox = ag.eyePosRaw[0];
		const float oy = ag.eyePosRaw[1];
		const float oz = ag.eyePosRaw[2];

		auto evalScalarTarget = [&]( size_t tIdx ) noexcept {
			if ( !tgtActive_[tIdx] || tgtTeam_[tIdx] == ag.teamId )
				return;
			const float dx = tgtPosX_[tIdx] - ox;
			const float dy = tgtPosY_[tIdx] - oy;
			const float dz = tgtPosZ_[tIdx] - oz;
			const float hSq = dx * dx + dy * dy;
			const float dSq = hSq + dz * dz;

			if ( dSq <= proxRadSq ) {
				const float dist = std::sqrt( std::max( 0.0f, dSq ) );
				const float pGain =
					prof.proximityGainPerSec * ( 1.0f - 0.5f * ( dist / std::max( 0.1f, proxRad ) ) );
				const uint16_t pQ12 =
					static_cast<uint16_t>( std::clamp( std::lround( pGain * 4096.0f ), 0L, 65535L ) );
				if ( pQ12 > sc.proxStrengthQ12 ) {
					sc.proxStrengthQ12 = pQ12;
					sc.proxTargetIdx = static_cast<uint16_t>( tIdx );
				}
			}

			const float vis = tgtVisFactor_[tIdx];
			const float effFovRange = fovRangeBase * vis;
			const float effPerRange = perRangeBase * vis;
			const float effMaxRange = maxRangeBase * vis;
			if ( dSq > effMaxRange * effMaxRange )
				return;

			if ( hSq > 1e-6f ) {
				if ( dz * dz > tanVertSq * hSq )
					return;
			} else if ( std::fabs( dz ) > proxRad ) {
				return;
			}

			const float hDot = dx * fwdX + dy * fwdY;
			if ( hDot <= 0.0f )
				return;
			const float hDotSq = hDot * hDot;

			StimulusChannel ch = StimulusChannel::None;
			float gain = 0.0f;
			const float dist = std::sqrt( std::max( 0.0f, dSq ) );

			if ( dSq <= effFovRange * effFovRange && hDotSq >= cosFovSq * hSq ) {
				ch = StimulusChannel::SightFoveal;
				const float rangeFalloff = 1.0f - 0.60f * ( dist / std::max( 0.1f, effFovRange ) );
				gain = prof.fovealGainPerSec * envVisMult * vis * std::max( 0.15f, rangeFalloff );
			} else if ( dSq <= effPerRange * effPerRange && hDotSq >= cosPerSq * hSq ) {
				ch = StimulusChannel::SightPeripheral;
				const float rangeFalloff = 1.0f - 0.65f * ( dist / std::max( 0.1f, effPerRange ) );
				gain = prof.peripheralGainPerSec * envVisMult * vis * std::max( 0.10f, rangeFalloff );
			} else {
				return;
			}

			const LosCandidate cand{
				static_cast<uint16_t>( tIdx ),
				static_cast<uint16_t>( std::clamp( std::lround( gain * 4096.0f ), 0L, 65535L ) ),
				static_cast<uint16_t>( std::clamp( std::lround( dist * 100.0f ), 0L, 65535L ) ),
				ch,
				0u,
			};

			const size_t maxCands = maxLosCandidatesPerAgent();
			if ( sc.losCandidateCount < maxCands ) {
				losCandAt( agentIdx, sc.losCandidateCount++ ) = cand;
			} else {
				size_t weakest = 0u;
				for ( size_t k = 1u; k < maxCands; ++k ) {
					if ( losCandAt( agentIdx, k ).gainQ12 < losCandAt( agentIdx, weakest ).gainQ12 )
						weakest = k;
				}
				if ( cand.gainQ12 > losCandAt( agentIdx, weakest ).gainQ12 )
					losCandAt( agentIdx, weakest ) = cand;
			}
		};

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		static constexpr uint32_t kLaneBits[4] = { 1u, 2u, 4u, 8u };
		const uint32x4_t vLaneBits = vld1q_u32( kLaneBits );
		const float32x4_t vOx = vdupq_n_f32( ox );
		const float32x4_t vOy = vdupq_n_f32( oy );
		const float32x4_t vOz = vdupq_n_f32( oz );
		const float32x4_t vFwdX = vdupq_n_f32( fwdX );
		const float32x4_t vFwdY = vdupq_n_f32( fwdY );
		const float32x4_t vMaxRangeBase = vdupq_n_f32( maxRangeBase );
		const float32x4_t vProxRadSq = vdupq_n_f32( proxRadSq );
		const float32x4_t vCosPerSq = vdupq_n_f32( cosPerSq );
		const float32x4_t vTanVertSq = vdupq_n_f32( tanVertSq );
		const float32x4_t vZero = vdupq_n_f32( 0.0f );

		size_t tIdx = 0u;
		for ( ; tIdx + 4u <= nTargets; tIdx += 4u ) {
			const float32x4_t dx = vsubq_f32( vld1q_f32( tgtPosX_.data() + tIdx ), vOx );
			const float32x4_t dy = vsubq_f32( vld1q_f32( tgtPosY_.data() + tIdx ), vOy );
			const float32x4_t dz = vsubq_f32( vld1q_f32( tgtPosZ_.data() + tIdx ), vOz );
			const float32x4_t vis = vld1q_f32( tgtVisFactor_.data() + tIdx );

			const float32x4_t hSq = vmlaq_f32( vmulq_f32( dx, dx ), dy, dy );
			const float32x4_t dSq = vmlaq_f32( hSq, dz, dz );

			const float32x4_t effMax = vmulq_f32( vMaxRangeBase, vis );
			const float32x4_t effMaxSq = vmulq_f32( effMax, effMax );

			const uint32x4_t inProx = vcleq_f32( dSq, vProxRadSq );
			const uint32x4_t inRange = vcleq_f32( dSq, effMaxSq );

			const float32x4_t hDot = vmlaq_f32( vmulq_f32( dx, vFwdX ), dy, vFwdY );
			const uint32x4_t inFront = vcgtq_f32( hDot, vZero );
			const uint32x4_t inCone = vcgeq_f32( vmulq_f32( hDot, hDot ), vmulq_f32( vCosPerSq, hSq ) );
			const uint32x4_t inVert = vcleq_f32( vmulq_f32( dz, dz ), vmulq_f32( vTanVertSq, hSq ) );

			const uint32x4_t sightPass =
				vandq_u32( vandq_u32( inRange, inFront ), vandq_u32( inCone, inVert ) );
			const uint32x4_t pass = vorrq_u32( inProx, sightPass );
			uint32_t mask = vaddvq_u32( vandq_u32( pass, vLaneBits ) );
			while ( mask ) {
				const uint32_t lane = static_cast<uint32_t>( std::countr_zero( mask ) );
				mask &= mask - 1u;
				evalScalarTarget( tIdx + lane );
			}
		}
		for ( ; tIdx < nTargets; ++tIdx )
			evalScalarTarget( tIdx );
#else
		for ( size_t tIdx = 0u; tIdx < nTargets; ++tIdx )
			evalScalarTarget( tIdx );
#endif

		for ( uint8_t a = 1u; a < sc.losCandidateCount; ++a ) {
			const LosCandidate key = losCandAt( agentIdx, a );
			uint8_t b = a;
			while ( b > 0u && ( key.distCm < losCandAt( agentIdx, b - 1u ).distCm ||
								( key.distCm == losCandAt( agentIdx, b - 1u ).distCm &&
								  key.targetIdx < losCandAt( agentIdx, b - 1u ).targetIdx ) ) ) {
				losCandAt( agentIdx, b ) = losCandAt( agentIdx, b - 1u );
				--b;
			}
			losCandAt( agentIdx, b ) = key;
		}

		// Acoustic evaluation: inverse-square + surface + weather noise-floor masking.
		// Track continuous (held-rate) and discrete-impulse acoustic cues independently using
		// dt-independent physical strength so tick rate NEVER inverts selection or drops either cue!
		const float weatherNoiseDb = env.ambientNoiseFloorDb +
									 cfg_.rainHearingNoiseFloorDb * clamp01( env.rainIntensity01 ) +
									 cfg_.windHearingNoiseFloorDb * clamp01( env.windIntensity01 );
		const float effectiveThresholdDb = std::max( weatherNoiseDb, prof.hearingSensitivityDb );
		const V3 eyePos = ag.eyePosM();

		for ( size_t sIdx = 0u; sIdx < acousticCount_; ++sIdx ) {
			const auto& stim = acousticQueue_[sIdx];
			const uint16_t sQ16 =
				evaluateAcousticStrengthQ16( stim, eyePos, prof, effectiveThresholdDb, ag.teamId );
			if ( sQ16 == 0u )
				continue;
			const bool isImpulse = isImpulseAcoustic( stim.category, stim.delivery );
			if ( isImpulse ) {
				if ( ( sc.flags & PerAgentScratch::kHasImpSound ) != 0u )
					sc.flags |= PerAgentScratch::kHasMultiImpSound;
				if ( ( sc.flags & PerAgentScratch::kHasImpSound ) == 0u || sQ16 > sc.impSoundStrengthQ16 ||
					 ( sQ16 == sc.impSoundStrengthQ16 && stim.sourceId < acousticQueue_[sc.impSoundIdx].sourceId ) ) {
					sc.flags |= PerAgentScratch::kHasImpSound;
					sc.impSoundIdx = static_cast<uint32_t>( sIdx );
					sc.impSoundStrengthQ16 = sQ16;
				}
			} else {
				if ( ( sc.flags & PerAgentScratch::kHasContSound ) == 0u || sQ16 > sc.contSoundStrengthQ16 ||
					 ( sQ16 == sc.contSoundStrengthQ16 && stim.sourceId < acousticQueue_[sc.contSoundIdx].sourceId ) ) {
					sc.flags |= PerAgentScratch::kHasContSound;
					sc.contSoundIdx = static_cast<uint32_t>( sIdx );
					sc.contSoundStrengthQ16 = sQ16;
				}
			}
		}
	}

	void integrateAgentBeliefsAndState( size_t agentIdx, float dtSec, const PerceptionEnvironment& env ) noexcept {
		auto& ag = agents_[agentIdx];
		auto& sc = scratch_[agentIdx];
		if ( !ag.isActive() )
			return;

		const auto& prof = profiles_[ag.profileIdx];
		ag.previousAlertState = ag.alertState;
		ag.setFlag( PerceptionAgentState::kFlagHeardThisTick, false );

		const float decayMult = ( dtSec > 0.0f ) ? std::exp( -prof.beliefDecayRate * dtSec ) : 1.0f;
		const size_t nBeliefs = maxBeliefsPerAgent();
		for ( size_t bi = 0u; bi < nBeliefs; ++bi ) {
			auto& b = beliefAt( agentIdx, bi );
			if ( !b.isActive() )
				continue;
			if ( dtSec > 0.0f ) {
				b.setCurrentlyVisible( false );
				b.ageSec += dtSec;
				double& sightAge = beliefLastSeenAgeAt( agentIdx, bi );
				if ( sightAge >= 0.0 ) {
					sightAge += static_cast<double>( dtSec );
					const double cs = std::round( sightAge * 100.0 );
					b.lastSeenCs = static_cast<uint16_t>( std::min( 65534.0, cs ) );
				} else {
					b.lastSeenCs = 65535u;
				}
				setBeliefConfidence01( agentIdx, bi, exactBeliefConfidence01( agentIdx, bi ) * decayMult );
			}
		}

		float totalAwarenessGain = 0.0f;
		float sustainedAwarenessFloor = 0.0f;
		bool anyDirectSight = false;
		bool anyStimulus = false;
		StimulusChannel strongestChannel = StimulusChannel::None;
		SoundCategory strongestSoundCat = SoundCategory::Generic;
		uint32_t strongestSourceId = 0u;
		V3 strongestPosM = ag.eyePosM();
		float strongestSalience = -1.0f;

		auto noteStimulus = [&]( StimulusChannel ch, uint32_t srcId, V3 posM, float salience,
								 SoundCategory soundCat = SoundCategory::Generic ) noexcept {
			anyStimulus = true;
			if ( salience > strongestSalience ||
				 ( salience == strongestSalience && srcId < strongestSourceId ) ) {
				strongestSalience = salience;
				strongestChannel = ch;
				strongestSoundCat = soundCat;
				strongestSourceId = srcId;
				strongestPosM = posM;
			}
		};

		// 1. LOS-confirmed visual observations
		if ( dtSec > 0.0f ) {
			for ( uint8_t k = 0u; k < sc.losCandidateCount; ++k ) {
				const auto& cand = losCandAt( agentIdx, k );
				if ( !cand.losClear )
					continue;
				const auto& tgt = targets_[cand.targetIdx];
				const size_t bi = acquireBeliefSlotIndex( agentIdx, tgt.targetId );
				auto& b = beliefAt( agentIdx, bi );
				b.setPos( tgt.posM );
				b.setVel( tgt.velMps );
				b.ageSec = 0.0f;
				b.lastSeenCs = 0u;
				beliefLastSeenAgeAt( agentIdx, bi ) = 0.0;
				b.setHasBeenSeen( true );
				b.setCurrentlyVisible( true );
				b.lastChannel = cand.channel;
				const float rawGain = float( cand.gainQ12 ) * ( 1.0f / 4096.0f );
				const float delta = rawGain * dtSec;
				setBeliefConfidence01( agentIdx, bi,
									   exactBeliefConfidence01( agentIdx, bi ) +
										   std::max( delta, 0.35f * dtSec ) );
				totalAwarenessGain += delta;
				anyDirectSight = true;
				noteStimulus( cand.channel, tgt.targetId, tgt.posM, clamp01( rawGain ) );
			}

			// 2. Proximity stimulus
			if ( sc.proxTargetIdx != 0xFFFFu ) {
				const auto& tgt = targets_[sc.proxTargetIdx];
				const size_t bi = acquireBeliefSlotIndex( agentIdx, tgt.targetId );
				auto& b = beliefAt( agentIdx, bi );
				b.setPos( tgt.posM );
				b.setVel( tgt.velMps );
				b.ageSec = 0.0f;
				b.lastChannel = StimulusChannel::Proximity;
				const float proxRate = float( sc.proxStrengthQ12 ) * ( 1.0f / 4096.0f );
				const float delta = proxRate * dtSec;
				setBeliefConfidence01( agentIdx, bi,
									   std::max( exactBeliefConfidence01( agentIdx, bi ), 0.65f ) + delta );
				totalAwarenessGain += delta;
				noteStimulus( StimulusChannel::Proximity, tgt.targetId, tgt.posM, clamp01( proxRate ) );
			}
		}

		// 3. Acoustic stimuli: integrate held continuous cue AND apply discrete impulse(s) independently
		// without letting tick length dt invert winner selection or drop retained evidence!
		const bool hasContSound =
			( sc.flags & PerAgentScratch::kHasContSound ) != 0u && sc.contSoundIdx < acousticCount_;
		const bool hasImpSound =
			( sc.flags & PerAgentScratch::kHasImpSound ) != 0u && sc.impSoundIdx < acousticCount_;
		const bool hasMultiImp = ( sc.flags & PerAgentScratch::kHasMultiImpSound ) != 0u;
		float contAcousticRate = 0.0f;
		float singleImpStrength = 0.0f;
		float singleImpOffsetSec = 0.0f;

		auto applyAcousticBelief = [&]( const AcousticStimulus& stim, float sStrength ) noexcept {
			const uint32_t beliefId = stim.sourceId != 0u ? stim.sourceId : 0x80000000u;
			const size_t bi = acquireBeliefSlotIndex( agentIdx, beliefId );
			auto& b = beliefAt( agentIdx, bi );
			if ( !b.isCurrentlyVisible() ) {
				b.setPos( stim.posM );
				b.setVel( V3{ 0.f, 0.f, 0.f } );
				b.ageSec = 0.0f;
				b.lastChannel = StimulusChannel::Hearing;
				setBeliefConfidence01( agentIdx, bi,
									   std::max( exactBeliefConfidence01( agentIdx, bi ), sStrength * 0.85f ) );
			}
		};

		if ( hasContSound || hasImpSound ) {
			ag.setFlag( PerceptionAgentState::kFlagHeardThisTick, true );

			uint16_t displayQ16 = 0u;
			uint32_t displaySrcId = UINT32_MAX;
			SoundCategory displayCat = SoundCategory::Generic;
			V3 displayPos = ag.eyePosM();

			auto considerDisplaySound = [&]( const AcousticStimulus& stim, uint16_t sQ16 ) noexcept {
				if ( sQ16 > displayQ16 || ( sQ16 == displayQ16 && stim.sourceId < displaySrcId ) ) {
					displayQ16 = sQ16;
					displaySrcId = stim.sourceId;
					displayCat = stim.category;
					displayPos = stim.posM;
				}
			};

			if ( hasContSound ) {
				const auto& cStim = acousticQueue_[sc.contSoundIdx];
				contAcousticRate = float( sc.contSoundStrengthQ16 ) * ( 1.0f / 65535.0f );
				applyAcousticBelief( cStim, contAcousticRate );
				considerDisplaySound( cStim, sc.contSoundStrengthQ16 );
				noteStimulus( StimulusChannel::Hearing, cStim.sourceId, cStim.posM, contAcousticRate,
							  cStim.category );
			}

			if ( hasImpSound ) {
				if ( !hasMultiImp ) {
					const auto& iStim = acousticQueue_[sc.impSoundIdx];
					singleImpStrength = float( sc.impSoundStrengthQ16 ) * ( 1.0f / 65535.0f );
					singleImpOffsetSec = std::clamp( iStim.occurrenceOffsetSec, 0.0f, dtSec );
					applyAcousticBelief( iStim, singleImpStrength );
					considerDisplaySound( iStim, sc.impSoundStrengthQ16 );
					noteStimulus( StimulusChannel::Hearing, iStim.sourceId, iStim.posM, singleImpStrength,
								  iStim.category );
				} else {
					const float weatherNoiseDb =
						env.ambientNoiseFloorDb + cfg_.rainHearingNoiseFloorDb * clamp01( env.rainIntensity01 ) +
						cfg_.windHearingNoiseFloorDb * clamp01( env.windIntensity01 );
					const float effectiveThresholdDb = std::max( weatherNoiseDb, prof.hearingSensitivityDb );
					const V3 eyePos = ag.eyePosM();
					for ( size_t sIdx = 0u; sIdx < acousticCount_; ++sIdx ) {
						const auto& iStim = acousticQueue_[sIdx];
						if ( !isImpulseAcoustic( iStim.category, iStim.delivery ) )
							continue;
						const uint16_t sQ16 =
							evaluateAcousticStrengthQ16( iStim, eyePos, prof, effectiveThresholdDb, ag.teamId );
						if ( sQ16 == 0u )
							continue;
						const float iStr = float( sQ16 ) * ( 1.0f / 65535.0f );
						applyAcousticBelief( iStim, iStr );
						considerDisplaySound( iStim, sQ16 );
						noteStimulus( StimulusChannel::Hearing, iStim.sourceId, iStim.posM, iStr, iStim.category );
					}
				}
			}

			ag.lastSoundCategory = displayCat;
			ag.lastSoundStrengthQ16 = displayQ16;
			ag.lastSoundPosRaw[0] = displayPos.x;
			ag.lastSoundPosRaw[1] = displayPos.y;
			ag.lastSoundPosRaw[2] = displayPos.z;
			sc.soundCategory = displayCat;
		}

		// 4. Direct damage stimuli
		for ( size_t dIdx = 0u; dIdx < damageCount_; ++dIdx ) {
			const auto& dmg = damageQueue_[dIdx];
			if ( dmg.victimAgentId != ag.agentId )
				continue;
			const float impulse = prof.damageAlertImpulse * std::clamp( dmg.magnitude01, 0.1f, 2.0f );
			totalAwarenessGain += impulse;
			if ( dmg.attackerId != 0u ) {
				const size_t bi = acquireBeliefSlotIndex( agentIdx, dmg.attackerId );
				auto& b = beliefAt( agentIdx, bi );
				b.setPos( dmg.sourcePosM );
				b.setVel( V3{ 0.f, 0.f, 0.f } );
				b.ageSec = 0.0f;
				b.lastChannel = StimulusChannel::Damage;
				setBeliefConfidence01( agentIdx, bi, std::max( exactBeliefConfidence01( agentIdx, bi ), 0.90f ) );
			}
			noteStimulus( StimulusChannel::Damage, dmg.attackerId, dmg.sourcePosM, impulse );
		}

		// 5. Direct touch stimuli
		for ( size_t tIdx = 0u; tIdx < touchCount_; ++tIdx ) {
			const auto& tch = touchQueue_[tIdx];
			if ( tch.observerAgentId != ag.agentId )
				continue;
			float gain = 0.0f;
			float beliefTargetConf = 0.80f;
			if ( tch.delivery == TouchDelivery::Continuous ) {
				const float rate = std::clamp( tch.strength01, 0.0f, 1.5f );
				const float cap = clamp01( tch.maxAwareness01 );
				const float headroom = std::max( 0.0f, cap - ( ag.awareness01 + totalAwarenessGain ) );
				gain = std::min( rate * dtSec, headroom );
				sustainedAwarenessFloor = std::max( sustainedAwarenessFloor, std::min( ag.awareness01, cap ) );
				beliefTargetConf = clamp01( tch.strength01 );
			} else {
				gain = std::clamp( tch.strength01, 0.05f, 1.5f );
			}
			totalAwarenessGain += gain;
			if ( tch.sourceId != 0u ) {
				const size_t bi = acquireBeliefSlotIndex( agentIdx, tch.sourceId );
				auto& b = beliefAt( agentIdx, bi );
				b.setPos( tch.contactPosM );
				b.setVel( V3{ 0.f, 0.f, 0.f } );
				b.ageSec = 0.0f;
				b.lastChannel = StimulusChannel::Touch;
				const float curConf = exactBeliefConfidence01( agentIdx, bi );
				if ( tch.delivery == TouchDelivery::Continuous ) {
					const float nextTouchConf = std::min(
						beliefTargetConf, curConf + std::clamp( tch.strength01, 0.0f, 1.5f ) * dtSec );
					setBeliefConfidence01( agentIdx, bi, std::max( curConf, nextTouchConf ) );
				} else {
					setBeliefConfidence01( agentIdx, bi, std::max( curConf, beliefTargetConf ) );
				}
			}
			noteStimulus( StimulusChannel::Touch, tch.sourceId, tch.contactPosM, clamp01( tch.strength01 ) );
		}

		// 6. Squad-shared alerts (strictly sender's reported belief, never true target pos!)
		const float shareRadSq = cfg_.squadShareRadiusM * cfg_.squadShareRadiusM;
		const V3 agEye = ag.eyePosM();
		for ( size_t aIdx = 0u; aIdx < sharedAlertCount_; ++aIdx ) {
			const auto& sh = sharedAlertQueue_[aIdx];
			if ( sh.senderId == ag.agentId || sh.teamId != ag.teamId )
				continue;
			if ( sh.squadId != 0u && ag.squadId != 0u && sh.squadId != ag.squadId )
				continue;
			const V3 sPos{ sh.senderPosM[0], sh.senderPosM[1], sh.senderPosM[2] };
			if ( simd_length_squared( sPos - agEye ) > shareRadSq )
				continue;
			const V3 rPos{ sh.reportedPosM[0], sh.reportedPosM[1], sh.reportedPosM[2] };
			const V3 rVel{ sh.reportedVelMps[0], sh.reportedVelMps[1], sh.reportedVelMps[2] };
			if ( sh.targetId != 0u ) {
				const size_t bi = acquireBeliefSlotIndex( agentIdx, sh.targetId );
				auto& b = beliefAt( agentIdx, bi );
				if ( !b.isCurrentlyVisible() && sh.confidence01 > exactBeliefConfidence01( agentIdx, bi ) ) {
					b.setPos( rPos );
					b.setVel( rVel );
					b.ageSec = 0.0f;
					b.lastChannel = StimulusChannel::SharedAlert;
					setBeliefConfidence01( agentIdx, bi, sh.confidence01 );
				}
			}
			const float shareBoost = clamp01( sh.confidence01 ) * 0.75f;
			if ( ag.awareness01 < shareBoost )
				totalAwarenessGain = std::max( totalAwarenessGain, shareBoost - ag.awareness01 );
			noteStimulus( StimulusChannel::SharedAlert, sh.targetId, rPos, shareBoost );
		}

		// Prune stale beliefs only AFTER this tick's stimuli have been integrated so high tick rates
		// (120/144/240 Hz) accumulate active visual/sensory confidence without wiping sub-0.01 per-tick gains.
		for ( size_t bi = 0u; bi < nBeliefs; ++bi ) {
			auto& b = beliefAt( agentIdx, bi );
			if ( !b.isActive() )
				continue;
			if ( !b.isCurrentlyVisible() && b.ageSec > 0.0f && exactBeliefConfidence01( agentIdx, bi ) < 0.01f ) {
				b.setActive( false );
				b.setHasBeenSeen( false );
				b.confQ16 = 0u;
				b.lastSeenCs = 65535u;
				beliefLastSeenAgeAt( agentIdx, bi ) = kNeverSeenAgeSec;
				beliefConfResidAt( agentIdx, bi ) = 0.0f;
			}
		}

		// 7. Awareness scalar & explicit AlertState machine with hysteresis
		if ( anyDirectSight )
			ag.setFlag( PerceptionAgentState::kFlagHadVisualLock, true );

		double awD = static_cast<double>( ag.awareness01 );
		bool anyAwarenessInput = ( totalAwarenessGain > 0.0f );

		if ( hasContSound || hasImpSound ) {
			anyAwarenessInput = true;
			if ( !hasImpSound ) {
				if ( contAcousticRate > 0.0f && dtSec > 0.0f ) {
					awD = std::clamp(
						awD + ( 1.0 - awD ) * ( -std::expm1( -double( contAcousticRate ) * double( dtSec ) ) ),
						0.0, 1.0 );
				}
			} else if ( !hasMultiImp ) {
				const double tau = static_cast<double>( singleImpOffsetSec );
				if ( contAcousticRate > 0.0f && tau > 0.0 ) {
					awD = std::clamp(
						awD + ( 1.0 - awD ) * ( -std::expm1( -double( contAcousticRate ) * tau ) ), 0.0, 1.0 );
				}
				awD = std::clamp( awD + static_cast<double>( singleImpStrength ), 0.0, 1.0 );
				const double rem = std::max( 0.0, static_cast<double>( dtSec ) - tau );
				if ( contAcousticRate > 0.0f && rem > 0.0 ) {
					awD = std::clamp(
						awD + ( 1.0 - awD ) * ( -std::expm1( -double( contAcousticRate ) * rem ) ), 0.0, 1.0 );
				}
			} else {
				const float weatherNoiseDb =
					env.ambientNoiseFloorDb + cfg_.rainHearingNoiseFloorDb * clamp01( env.rainIntensity01 ) +
					cfg_.windHearingNoiseFloorDb * clamp01( env.windIntensity01 );
				const float effectiveThresholdDb = std::max( weatherNoiseDb, prof.hearingSensitivityDb );
				const V3 eyePos = ag.eyePosM();
				double curT = 0.0;
				size_t lastIdx = SIZE_MAX;
				while ( true ) {
					bool found = false;
					double bestT = 0.0;
					size_t bestIdx = 0u;
					double bestStr = 0.0;
					for ( size_t sIdx = 0u; sIdx < acousticCount_; ++sIdx ) {
						const auto& iStim = acousticQueue_[sIdx];
						if ( !isImpulseAcoustic( iStim.category, iStim.delivery ) )
							continue;
						const uint16_t sQ16 =
							evaluateAcousticStrengthQ16( iStim, eyePos, prof, effectiveThresholdDb, ag.teamId );
						if ( sQ16 == 0u )
							continue;
						const double t =
							static_cast<double>( std::clamp( iStim.occurrenceOffsetSec, 0.0f, dtSec ) );
						const bool afterLast =
							( lastIdx == SIZE_MAX ) || ( t > curT ) || ( t == curT && sIdx > lastIdx );
						if ( !afterLast )
							continue;
						if ( !found || t < bestT || ( t == bestT && sIdx < bestIdx ) ) {
							found = true;
							bestT = t;
							bestIdx = sIdx;
							bestStr = double( sQ16 ) * ( 1.0 / 65535.0 );
						}
					}
					if ( !found )
						break;
					const double seg = std::max( 0.0, bestT - curT );
					if ( contAcousticRate > 0.0f && seg > 0.0 ) {
						awD = std::clamp(
							awD + ( 1.0 - awD ) * ( -std::expm1( -double( contAcousticRate ) * seg ) ), 0.0,
							1.0 );
					}
					awD = std::clamp( awD + bestStr, 0.0, 1.0 );
					curT = bestT;
					lastIdx = bestIdx;
				}
				const double tail = std::max( 0.0, static_cast<double>( dtSec ) - curT );
				if ( contAcousticRate > 0.0f && tail > 0.0 ) {
					awD = std::clamp(
						awD + ( 1.0 - awD ) * ( -std::expm1( -double( contAcousticRate ) * tail ) ), 0.0, 1.0 );
				}
			}
		}

		if ( totalAwarenessGain > 0.0f )
			awD = std::clamp( awD + static_cast<double>( totalAwarenessGain ), 0.0, 1.0 );

		if ( anyAwarenessInput )
			ag.awareness01 = static_cast<float>( awD );
		else
			ag.awareness01 =
				std::max( sustainedAwarenessFloor, clamp01( ag.awareness01 - prof.alertnessDecayPerSec * dtSec ) );

		const float h = cfg_.hysteresisMargin;
		const float aw = ag.awareness01;
		ag.stateTimerSec += dtSec;

		auto transitionTo = [&]( AlertState next ) noexcept {
			if ( ag.alertState != next ) {
				ag.alertState = next;
				ag.stateTimerSec = 0.0f;
			}
		};

		auto escalateFromAwareness = [&]() noexcept -> bool {
			if ( aw >= cfg_.combatThreshold ) {
				transitionTo( AlertState::Combat );
				return true;
			}
			if ( aw >= cfg_.alertThreshold &&
				 ( ag.alertState == AlertState::Unaware || ag.alertState == AlertState::Curious ||
				   ag.alertState == AlertState::Investigating || ag.alertState == AlertState::Return ) ) {
				transitionTo( AlertState::Alert );
				return true;
			}
			if ( aw >= cfg_.investigatingThreshold &&
				 ( ag.alertState == AlertState::Unaware || ag.alertState == AlertState::Curious ||
				   ag.alertState == AlertState::Return ) ) {
				transitionTo( AlertState::Investigating );
				return true;
			}
			if ( aw >= cfg_.curiousThreshold &&
				 ( ag.alertState == AlertState::Unaware || ag.alertState == AlertState::Return ) ) {
				transitionTo( AlertState::Curious );
				return true;
			}
			return false;
		};

		switch ( ag.alertState ) {
			case AlertState::Unaware:
				(void)escalateFromAwareness();
				break;
			case AlertState::Curious:
				if ( !escalateFromAwareness() && aw < std::max( 0.0f, cfg_.curiousThreshold - h ) )
					transitionTo( AlertState::Unaware );
				break;
			case AlertState::Investigating:
				if ( !escalateFromAwareness() && aw < std::max( 0.0f, cfg_.investigatingThreshold - h ) )
					transitionTo( AlertState::Curious );
				break;
			case AlertState::Alert:
				if ( !escalateFromAwareness() && aw < std::max( 0.0f, cfg_.alertThreshold - h ) ) {
					transitionTo( ag.hadVisualLock() ? AlertState::Search : AlertState::Investigating );
				}
				break;
			case AlertState::Combat:
				if ( !anyDirectSight && aw < std::max( 0.0f, cfg_.combatThreshold - h ) )
					transitionTo( AlertState::Search );
				break;
			case AlertState::Search: {
				const float searchDur =
					prof.searchDurationSec > 0.0f ? prof.searchDurationSec : cfg_.searchDurationSec;
				if ( aw >= cfg_.combatThreshold )
					transitionTo( AlertState::Combat );
				else if ( anyDirectSight && aw >= cfg_.alertThreshold )
					transitionTo( AlertState::Alert );
				else if ( ag.stateTimerSec >= searchDur && aw < std::max( 0.0f, cfg_.alertThreshold - h ) )
					transitionTo( AlertState::Return );
				break;
			}
			case AlertState::Return: {
				const float retDur =
					prof.returnDurationSec > 0.0f ? prof.returnDurationSec : cfg_.returnDurationSec;
				if ( !escalateFromAwareness() && ag.stateTimerSec >= retDur &&
					 aw < std::max( 0.0f, cfg_.curiousThreshold - h ) ) {
					ag.setFlag( PerceptionAgentState::kFlagHadVisualLock, false );
					transitionTo( AlertState::Unaware );
				}
				break;
			}
		}

		// 8. Stage compact event metadata in disjoint per-agent scratch
		if ( anyStimulus ) {
			sc.flags |= PerAgentScratch::kEmitStimulus;
			sc.stimSourceId = strongestSourceId;
			sc.stimPosM[0] = strongestPosM.x;
			sc.stimPosM[1] = strongestPosM.y;
			sc.stimPosM[2] = strongestPosM.z;
			sc.stimStrengthQ16 = static_cast<uint16_t>( std::lround( clamp01( strongestSalience ) * 65535.0f ) );
			sc.stimChannel = strongestChannel;
			if ( strongestChannel == StimulusChannel::Hearing )
				sc.soundCategory = strongestSoundCat;
		}

		const bool enteredHighAlert =
			( ag.alertState == AlertState::Alert || ag.alertState == AlertState::Combat ) &&
			( ag.previousAlertState != AlertState::Alert && ag.previousAlertState != AlertState::Combat );
		if ( enteredHighAlert && ag.squadId != 0u && primaryAgentBelief( agentIdx ) != nullptr ) {
			sc.flags |= PerAgentScratch::kEmitShare;
		}
	}

public:
	explicit PerceptionSystem( const PerceptionConfig& cfg = {} ) : cfg_( cfg ) {
		losCacheStride_ = std::clamp<size_t>( cfg_.maxLosCachePerAgent, 1u, 128u );
		extraBeliefStride_ = cfg_.maxBeliefsPerAgent > kMaxBeliefsPerAgent
								 ? ( size_t( cfg_.maxBeliefsPerAgent ) - kMaxBeliefsPerAgent )
								 : 0u;
		extraLosCandStride_ = cfg_.maxLosCandidatesPerAgent > kMaxLosCandidatesPerAgent
								  ? ( size_t( cfg_.maxLosCandidatesPerAgent ) - kMaxLosCandidatesPerAgent )
								  : 0u;
		reserve( cfg_.maxAgents, cfg_.maxTargets );
	}

	void reserve( size_t maxAgents, size_t maxTargets ) {
		const size_t padTargets = ( maxTargets + 3u ) & ~size_t( 3u );
		profiles_.reserve( 32u );
		agents_.reserve( maxAgents );
		losCachesFlat_.reserve( maxAgents * losCacheStride_ );
		beliefLastSeenAgeSec_.reserve( maxAgents * maxBeliefsPerAgent() );
		beliefConfResid_.reserve( maxAgents * maxBeliefsPerAgent() );
		if ( extraBeliefStride_ > 0u )
			extraBeliefs_.reserve( maxAgents * extraBeliefStride_ );
		if ( extraLosCandStride_ > 0u )
			extraLosCandidates_.reserve( maxAgents * extraLosCandStride_ );
		scratch_.reserve( maxAgents );
		targets_.reserve( maxTargets );
		tgtPosX_.resize( padTargets, 1e9f );
		tgtPosY_.resize( padTargets, 1e9f );
		tgtPosZ_.resize( padTargets, 1e9f );
		tgtVisFactor_.resize( padTargets, 0.0f );
		tgtTeam_.resize( padTargets, 0xFFFFu );
		tgtActive_.resize( padTargets, 0u );
		acousticQueue_.resize( cfg_.maxAcousticEventsPerTick );
		damageQueue_.resize( cfg_.maxAcousticEventsPerTick );
		touchQueue_.resize( cfg_.maxAcousticEventsPerTick );
		sharedAlertQueue_.resize( cfg_.maxAcousticEventsPerTick );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<StimulusPerceivedEvent>();
		bus.registerEvent<AlertSharedEvent>();
	}

	const PerceptionConfig& config() const noexcept { return cfg_; }
	void setConfig( const PerceptionConfig& cfg ) noexcept { cfg_ = cfg; }

	// Deduplicated shared profile registration (Decima Resource sharing across thousands of agents!).
	uint16_t registerProfile( const PerceptionProfile& profile ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &profile, sizeof( PerceptionProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( profile );
		return idx;
	}

	uint32_t addAgent( uint32_t agentId, V3 eyePosM, V3 forwardM, const PerceptionProfile& profile ) {
		const uint16_t pIdx = registerProfile( profile );
		return addAgentWithProfile( agentId, eyePosM, forwardM, pIdx, profile.teamId, profile.squadId );
	}

	uint32_t addAgentWithProfile( uint32_t agentId, V3 eyePosM, V3 forwardM, uint16_t profileIdx,
								  uint16_t teamId, uint16_t squadId ) {
		const uint32_t slot = static_cast<uint32_t>( agents_.size() );
		PerceptionAgentState st{};
		if ( agentId != 0u ) {
			st.agentId = agentId;
		} else {
			st.agentId = 0x80000000u + slot;
			if ( zeroRequestedAgentSlot_ == UINT32_MAX )
				zeroRequestedAgentSlot_ = slot;
		}
		st.setEyePos( eyePosM );
		st.setForward( safeNormalize3( forwardM ) );
		st.profileIdx = profileIdx;
		st.teamId = teamId;
		st.squadId = squadId;
		st.flags = PerceptionAgentState::kFlagActive;
		agents_.push_back( st );
		losCachesFlat_.resize( agents_.size() * losCacheStride_ );
		beliefLastSeenAgeSec_.resize( agents_.size() * maxBeliefsPerAgent(), kNeverSeenAgeSec );
		beliefConfResid_.resize( agents_.size() * maxBeliefsPerAgent(), 0.0f );
		if ( extraBeliefStride_ > 0u )
			extraBeliefs_.resize( agents_.size() * extraBeliefStride_ );
		if ( extraLosCandStride_ > 0u )
			extraLosCandidates_.resize( agents_.size() * extraLosCandStride_ );
		scratch_.emplace_back();
		return slot;
	}

	void bindEntityToAgentSlot( engine::ecs::Entity e, uint32_t slot ) {
		if ( !static_cast<bool>( e ) || slot >= agents_.size() )
			return;
		for ( auto& kv : entityAgentBindings_ ) {
			if ( kv.first.index == e.index ) {
				kv.first = e;
				kv.second = slot;
				return;
			}
		}
		entityAgentBindings_.emplace_back( e, slot );
	}

	uint32_t addAgentForEntity( engine::ecs::Entity e, V3 eyePosM, V3 forwardM,
								const PerceptionProfile& profile ) {
		const uint32_t slot = addAgent( e.index, eyePosM, forwardM, profile );
		bindEntityToAgentSlot( e, slot );
		return slot;
	}

	[[nodiscard]] uint32_t resolveAgentIdForEntity( engine::ecs::Entity e ) const noexcept {
		if ( !static_cast<bool>( e ) )
			return 0u;
		for ( const auto& kv : entityAgentBindings_ ) {
			if ( kv.first == e && kv.second < agents_.size() )
				return agents_[kv.second].agentId;
		}
		if ( e.index == 0u && zeroRequestedAgentSlot_ < agents_.size() )
			return agents_[zeroRequestedAgentSlot_].agentId;
		if ( e.index != 0u ) {
			for ( const auto& ag : agents_ ) {
				if ( ag.agentId == e.index )
					return ag.agentId;
			}
		}
		return ( e.index != 0u ) ? e.index : 0x80000000u;
	}

	[[nodiscard]] uint32_t encodeSourceIdForEntity( engine::ecs::Entity src ) const noexcept {
		if ( !static_cast<bool>( src ) )
			return 0u;
		for ( const auto& kv : entityAgentBindings_ ) {
			if ( kv.first == src && kv.second < agents_.size() )
				return agents_[kv.second].agentId;
		}
		if ( src.index == 0u ) {
			return ( zeroRequestedAgentSlot_ < agents_.size() ) ? agents_[zeroRequestedAgentSlot_].agentId
																: 0x80000000u;
		}
		return src.index;
	}

	uint32_t addTarget( const PerceptionTarget& target ) {
		const uint32_t slot = static_cast<uint32_t>( targets_.size() );
		targets_.push_back( target );
		if ( targets_[slot].targetId == 0u )
			targets_[slot].targetId = slot + 1u;
		const size_t padded = ( targets_.size() + 3u ) & ~size_t( 3u );
		if ( tgtPosX_.size() < padded ) {
			tgtPosX_.resize( padded, 1e9f );
			tgtPosY_.resize( padded, 1e9f );
			tgtPosZ_.resize( padded, 1e9f );
			tgtVisFactor_.resize( padded, 0.0f );
			tgtTeam_.resize( padded, 0xFFFFu );
			tgtActive_.resize( padded, 0u );
		}
		return slot;
	}

	void setAgentPose( uint32_t slot, V3 eyePosM, V3 forwardM ) noexcept {
		if ( slot < agents_.size() ) {
			agents_[slot].setEyePos( eyePosM );
			agents_[slot].setForward( safeNormalize3( forwardM ) );
		}
	}

	void setAgentActive( uint32_t slot, bool active ) noexcept {
		if ( slot < agents_.size() )
			agents_[slot].setFlag( PerceptionAgentState::kFlagActive, active );
	}

	void setTargetState( uint32_t slot, V3 posM, V3 velMps, bool crouched = false, float visibilityScale = 1.0f,
						 bool active = true ) noexcept {
		if ( slot < targets_.size() ) {
			targets_[slot].posM = posM;
			targets_[slot].velMps = velMps;
			targets_[slot].crouched = crouched;
			targets_[slot].visibilityScale = visibilityScale;
			targets_[slot].active = active;
		}
	}

	bool submitAcousticStimulus( const AcousticStimulus& stim ) noexcept {
		if ( acousticCount_ >= acousticQueue_.size() )
			return false;
		acousticQueue_[acousticCount_++] = stim;
		return true;
	}

	bool submitDamageStimulus( const DamageStimulus& dmg ) noexcept {
		if ( damageCount_ >= damageQueue_.size() )
			return false;
		damageQueue_[damageCount_++] = dmg;
		return true;
	}

	bool submitTouchStimulus( const TouchStimulus& tch ) noexcept {
		if ( touchCount_ >= touchQueue_.size() )
			return false;
		touchQueue_[touchCount_++] = tch;
		return true;
	}

	bool submitSharedAlert( const AlertSharedEvent& ev ) noexcept {
		if ( sharedAlertCount_ >= sharedAlertQueue_.size() )
			return false;
		sharedAlertQueue_[sharedAlertCount_++] = ev;
		return true;
	}

	void tick( float dtSec, const PerceptionEnvironment& env, LosCallback los = {},
			   engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId sourceDomain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		if ( !std::isfinite( dtSec ) || dtSec < 0.0f ) {
			lastTickLosChecks_ = 0u;
			return;
		}
		if ( agents_.empty() ) {
			acousticCount_ = 0u;
			damageCount_ = 0u;
			touchCount_ = 0u;
			sharedAlertCount_ = 0u;
			lastTickLosChecks_ = 0u;
			return;
		}
		if ( dtSec == 0.0f && acousticCount_ == 0u && damageCount_ == 0u && touchCount_ == 0u &&
			 sharedAlertCount_ == 0u ) {
			lastTickLosChecks_ = 0u;
			return;
		}

		simTimeSec_ += static_cast<double>( dtSec );
		syncTargetSoA();

		const size_t nAgents = agents_.size();
		const uint32_t effectiveThreads = ( nAgents >= cfg_.parallelMinAgents ) ? maxThreads : 1u;

		// Phase 1: Parallel 18-core + 4-wide NEON cone/distance/acoustic broadphase
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < nAgents; ++i )
				evaluateAgentBroadphase( i, env );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				nAgents, [&]( size_t i ) noexcept { evaluateAgentBroadphase( i, env ); }, effectiveThreads );
		}

		// Phase 2: Deterministic time-sliced LOS occlusion pass (capped by losBudgetPerTick)
		uint32_t losUsed = 0u;
		if ( dtSec > 0.0f ) {
			const uint32_t budget = cfg_.losBudgetPerTick;
			const uint32_t startCursor =
				nAgents > 0u ? ( losRoundRobinCursor_ % static_cast<uint32_t>( nAgents ) ) : 0u;
			uint32_t nextCursor = startCursor;

			for ( size_t step = 0u; step < nAgents; ++step ) {
				const size_t i = ( static_cast<size_t>( startCursor ) + step ) % nAgents;
				const auto& ag = agents_[i];
				auto& sc = scratch_[i];
				if ( !ag.isActive() || sc.losCandidateCount == 0u )
					continue;

				const V3 eye = ag.eyePosM();
				for ( uint8_t k = 0u; k < sc.losCandidateCount; ++k ) {
					auto& cand = losCandAt( i, k );
					const auto& tgt = targets_[cand.targetIdx];
					if ( losUsed < budget ) {
						const bool clear = los.test( eye, tgt.posM, ag.agentId, tgt.targetId );
						const size_t cacheFlat = upsertLosCacheIndex( i, tgt.targetId );
						auto& entry = losCachesFlat_[cacheFlat];
						entry.lastCheckSec = simTimeSec_;
						entry.flags = static_cast<uint8_t>( 1u | ( clear ? 2u : 0u ) );
						cand.losClear = clear ? 1u : 0u;
						++losUsed;
						nextCursor = static_cast<uint32_t>( ( i + 1u ) % nAgents );
					} else {
						const size_t cacheFlat = findLosCacheIndex( i, tgt.targetId );
						if ( cacheFlat != SIZE_MAX ) {
							const auto& cached = losCachesFlat_[cacheFlat];
							const double ageSec = std::max( 0.0, simTimeSec_ - cached.lastCheckSec );
							cand.losClear = ( ageSec <= 1.0 + 1e-5 && ( cached.flags & 2u ) != 0u ) ? 1u : 0u;
						} else {
							cand.losClear = 0u;
						}
					}
				}
			}
			losRoundRobinCursor_ = nextCursor;
		}
		lastTickLosChecks_ = losUsed;

		// Phase 3: Parallel 18-core belief integration & alertness state machine
		if ( effectiveThreads == 1u ) {
			for ( size_t i = 0u; i < nAgents; ++i )
				integrateAgentBeliefsAndState( i, dtSec, env );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				nAgents, [&]( size_t i ) noexcept { integrateAgentBeliefsAndState( i, dtSec, env ); },
				effectiveThreads );
		}

		// Phase 4: Deterministic event emission & next-tick squad alert staging (0 allocs!)
		uint16_t order = 0u;
		size_t nextShared = 0u;
		for ( size_t i = 0u; i < nAgents; ++i ) {
			const auto& ag = agents_[i];
			const auto& sc = scratch_[i];
			if ( bus != nullptr && ( sc.flags & PerAgentScratch::kEmitStimulus ) != 0u ) {
				const StimulusPerceivedEvent ev{
					ag.agentId,
					sc.stimSourceId,
					{ sc.stimPosM[0], sc.stimPosM[1], sc.stimPosM[2] },
					float( sc.stimStrengthQ16 ) * ( 1.0f / 65535.0f ),
					sc.stimChannel,
					sc.soundCategory,
					ag.alertState,
					0u,
				};
				(void)bus->tryPublish<StimulusPerceivedEvent>( simTimeNs, sourceDomain, ev, {}, order++ );
			}
			if ( ( sc.flags & PerAgentScratch::kEmitShare ) != 0u ) {
				if ( const auto* pb = primaryAgentBelief( i ) ) {
					const V3 v = pb->lastKnownVelMps();
					const AlertSharedEvent sh{
						ag.agentId,
						pb->targetId,
						ag.squadId,
						ag.teamId,
						{ ag.eyePosRaw[0], ag.eyePosRaw[1], ag.eyePosRaw[2] },
						{ pb->lastKnownPosRaw[0], pb->lastKnownPosRaw[1], pb->lastKnownPosRaw[2] },
						{ v.x, v.y, v.z },
						clamp01( pb->confidence01() * cfg_.squadShareConfidenceScale ),
						ag.alertState,
						{ 0u, 0u, 0u },
					};
					if ( bus != nullptr )
						(void)bus->tryPublish<AlertSharedEvent>( simTimeNs, sourceDomain, sh, {}, order++ );
					if ( nextShared < sharedAlertQueue_.size() )
						sharedAlertQueue_[nextShared++] = sh;
				}
			}
		}

		acousticCount_ = 0u;
		damageCount_ = 0u;
		touchCount_ = 0u;
		sharedAlertCount_ = nextShared;
	}

	void syncToHtnWorldState( htn::WorldState& ws, const PerceptionHtnRelations& rels = {} ) const noexcept {
		(void)ws.retractMatching( rels.seesTarget, 2u );
		(void)ws.retractMatching( rels.heardStimulus, 3u );
		(void)ws.retractMatching( rels.lastKnownPos, 4u );
		(void)ws.retractMatching( rels.alertState, 2u );
		const size_t nBeliefs = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < agents_.size(); ++i ) {
			const auto& ag = agents_[i];
			if ( !ag.isActive() )
				continue;
			const uint32_t aid = ag.agentId;
			(void)ws.assertFact( rels.alertState, 2u, aid, static_cast<uint32_t>( ag.alertState ) );
			for ( size_t bi = 0u; bi < nBeliefs; ++bi ) {
				const auto& b = beliefAt( i, bi );
				if ( b.isActive() && b.isCurrentlyVisible() )
					(void)ws.assertFact( rels.seesTarget, 2u, aid, b.targetId );
			}
			if ( ag.heardThisTick() ) {
				const uint32_t permille =
					static_cast<uint32_t>( std::lround( ag.lastSoundStrength01() * 1000.0f ) );
				(void)ws.assertFact( rels.heardStimulus, 3u, aid, static_cast<uint32_t>( ag.lastSoundCategory ),
									 permille );
			}
			if ( const auto* pb = primaryAgentBelief( i ) ) {
				const float maxExtrap = profiles_[ag.profileIdx].maxExtrapolationSec;
				const V3 pos = pb->isCurrentlyVisible() ? pb->lastKnownPosM() : pb->predictedPosM( maxExtrap );
				(void)ws.assertFact( rels.lastKnownPos, 4u, aid, encodeHtnCoordM( pos.x ),
									 encodeHtnCoordM( pos.y ), encodeHtnCoordM( pos.z ) );
			}
		}
	}

	[[nodiscard]] const TargetBelief* primaryAgentBelief( size_t agentIdx ) const noexcept {
		if ( agentIdx >= agents_.size() )
			return nullptr;
		const TargetBelief* best = nullptr;
		const size_t nB = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < nB; ++i ) {
			const auto& b = beliefAt( agentIdx, i );
			if ( !b.isActive() )
				continue;
			if ( !best || b.confQ16 > best->confQ16 )
				best = &b;
		}
		return best;
	}

	[[nodiscard]] const TargetBelief* findAgentBelief( size_t agentIdx, uint32_t targetId ) const noexcept {
		if ( agentIdx >= agents_.size() )
			return nullptr;
		const size_t nB = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < nB; ++i ) {
			const auto& b = beliefAt( agentIdx, i );
			if ( b.isActive() && b.targetId == targetId )
				return &b;
		}
		return nullptr;
	}

	[[nodiscard]] double beliefLastSeenAgeSec( size_t agentIdx, uint32_t targetId ) const noexcept {
		if ( agentIdx >= agents_.size() )
			return kNeverSeenAgeSec;
		const size_t nB = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < nB; ++i ) {
			const auto& b = beliefAt( agentIdx, i );
			if ( b.isActive() && b.targetId == targetId )
				return beliefLastSeenAgeAt( agentIdx, i );
		}
		return kNeverSeenAgeSec;
	}

	[[nodiscard]] double simTimeSec() const noexcept { return simTimeSec_; }

	[[nodiscard]] uint32_t activeAgentBeliefCount( size_t agentIdx ) const noexcept {
		if ( agentIdx >= agents_.size() )
			return 0u;
		uint32_t c = 0u;
		const size_t nB = maxBeliefsPerAgent();
		for ( size_t i = 0u; i < nB; ++i ) {
			if ( beliefAt( agentIdx, i ).isActive() )
				++c;
		}
		return c;
	}

	// Exact memory footprint telemetry
	static constexpr size_t bytesPerAgentInstance() noexcept {
		return sizeof( PerceptionAgentState ) + sizeof( std::array<LosCacheEntry, kMaxLosCachePerAgent> ) +
			   sizeof( double ) * kMaxBeliefsPerAgent + sizeof( float ) * kMaxBeliefsPerAgent +
			   sizeof( PerAgentScratch );
	}

	size_t memoryFootprintBytes() const noexcept {
		return sizeof( PerceptionSystem ) + profiles_.capacity() * sizeof( PerceptionProfile ) +
			   agents_.capacity() * sizeof( PerceptionAgentState ) +
			   losCachesFlat_.capacity() * sizeof( LosCacheEntry ) +
			   extraBeliefs_.capacity() * sizeof( TargetBelief ) +
			   beliefLastSeenAgeSec_.capacity() * sizeof( double ) +
			   beliefConfResid_.capacity() * sizeof( float ) +
			   extraLosCandidates_.capacity() * sizeof( LosCandidate ) +
			   scratch_.capacity() * sizeof( PerAgentScratch ) +
			   targets_.capacity() * sizeof( PerceptionTarget ) + tgtPosX_.capacity() * sizeof( float ) * 4u +
			   tgtTeam_.capacity() * sizeof( uint16_t ) + tgtActive_.capacity() * sizeof( uint8_t ) +
			   acousticQueue_.capacity() * sizeof( AcousticStimulus ) +
			   damageQueue_.capacity() * sizeof( DamageStimulus ) +
			   touchQueue_.capacity() * sizeof( TouchStimulus ) +
			   sharedAlertQueue_.capacity() * sizeof( AlertSharedEvent );
	}

	size_t agentCount() const noexcept { return agents_.size(); }
	size_t profileCount() const noexcept { return profiles_.size(); }
	size_t targetCount() const noexcept { return targets_.size(); }
	PerceptionAgentState& agent( uint32_t slot ) noexcept { return agents_[slot]; }
	const PerceptionAgentState& agent( uint32_t slot ) const noexcept { return agents_[slot]; }
	const PerceptionProfile& profileOf( uint32_t slot ) const noexcept {
		return profiles_[agents_[slot].profileIdx];
	}
	const PerceptionTarget& target( uint32_t slot ) const noexcept { return targets_[slot]; }
	uint32_t lastTickLosChecks() const noexcept { return lastTickLosChecks_; }
};

} // namespace engine::ai
