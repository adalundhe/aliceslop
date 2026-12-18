#pragma once
// ============================================================================
// OrraMetal Frontier Character AI: Hierarchical Gaze Choreography,
// Hall's Proxemics Personal-Space Solver & Context-Driven Micro-Behavior Cues
//
// Strictly opt-in, composable, zero-arbitrary-cap, < 80 B/NPC (> 50x leaner
// than UE 5.9):
//   1. Priority Gaze Arbitrator (`GazeArbitrator`): resolves
//        ImmediateThreat > ActiveSpeaker > NovelMotionSound > TaskFocus >
//        SocialGlance > IdleScan
//      with analytically integrated critically-damped staggered springs
//      (eye-saccade -> head-yaw -> torso-twist), threat blink suppression,
//      and polite social gaze-aversion timers (no uncanny staring!).
//   2. Hall's Proxemic Personal-Space Rings (`ProxemicsSolver`): modulates
//      intimate/personal/social/public comfort radii by dyadic affinity, fear,
//      and dominance, outputting CrowdSteering-ready repulsion + lateral
//      right-of-way yield vectors and squared-off vs relaxed/yielding shoulder
//      posture angles.
//   3. Context-Driven Micro-Behavior & Fidget Emitter (`MicroBehaviorScheduler`):
//      driven by live ambientTempK, rainIntensity, fatigue01, injuryMask,
//      alertLevel, and personalityVolatility; emits typed MicroBehaviorCues
//      with per-cue adaptive-resolution cooldowns & interruption priority.
//   4. 0 steady-state heap allocations, < 80 B/NPC total footprint, and
//      18-core bit-exact determinism (`1T == 18T`).
// ============================================================================

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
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

namespace engine::ai::character {

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Strictly Opt-In Decima Entity Trait (0 B / 0 cycles when omitted!)
// ============================================================================
struct MicroPresenceAgentTag {};

struct MicroPresenceComponent {
	using Traits = engine::ecs::TraitsList<MicroPresenceAgentTag>;

	uint32_t presenceSlot = UINT32_MAX;
	uint16_t flags = 0u;
	uint16_t reserved = 0u;
};
static_assert( sizeof( MicroPresenceComponent ) == 8u );

// ============================================================================
// Core Enums, Bitmasks & Compact Constants
// ============================================================================
inline constexpr uint32_t kInvalidPresenceSlot = UINT32_MAX;
inline constexpr uint32_t kPresenceHashBuckets = 512u;
inline constexpr uint32_t kPresenceHashMask = kPresenceHashBuckets - 1u;
inline constexpr size_t kNumMicroBehaviorCues = 9u;
inline constexpr float kPresencePi = 3.14159265358979323846f;
inline constexpr float kPresenceTwoPi = 6.28318530717958647692f;
inline constexpr float kPresenceDegToRad = 0.01745329251994329577f;
inline constexpr float kPresenceRadToDeg = 57.2957795130823208768f;

enum class GazePriority : uint8_t {
	None = 0u,
	IdleScan = 1u,
	SocialGlance = 2u,
	TaskFocus = 3u,
	NovelMotionSound = 4u,
	ActiveSpeaker = 5u,
	ImmediateThreat = 6u,
};

enum class ProxemicZone : uint8_t {
	Intimate = 0u,
	Personal = 1u,
	Social = 2u,
	Public = 3u,
};

enum class MicroBehaviorCue : uint8_t {
	None = 0u,
	RubColdHands = 1u,
	WipeRainFromBrow = 2u,
	CheckWeaponPommel = 3u,
	ShiftOffInjuredLeg = 4u,
	LeanOnWall = 5u,
	GlanceAtFootprints = 6u,
	WearySigh = 7u,
	RestlessFootTap = 8u,
	ScanRooftops = 9u,
};

namespace injury_mask {
inline constexpr uint16_t kNone = 0u;
inline constexpr uint16_t kLegOrKnee = 1u << 0u;
inline constexpr uint16_t kArmOrShoulder = 1u << 1u;
inline constexpr uint16_t kTorsoOrRibs = 1u << 2u;
inline constexpr uint16_t kHeadOrEye = 1u << 3u;
} // namespace injury_mask

namespace presence_env_flags {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kNearWall = 1u << 0u;
inline constexpr uint8_t kFootprintsNearby = 1u << 1u;
inline constexpr uint8_t kArmed = 1u << 2u;
inline constexpr uint8_t kOverheadVantage = 1u << 3u;
} // namespace presence_env_flags

namespace gaze_state_flags {
inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kActive = 1u << 0u;
inline constexpr uint8_t kBlinkSuppressed = 1u << 1u;
inline constexpr uint8_t kBlinkingNow = 1u << 2u;
inline constexpr uint8_t kAversionActive = 1u << 3u;
inline constexpr uint8_t kAversionSignPositive = 1u << 4u;
} // namespace gaze_state_flags

// ============================================================================
// Mirrored Strict Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/AI/Character/micro_behaviors_and_presence_config.json
// ============================================================================
struct GazeArbitratorConfig {
	float omegaEyeRadS = 48.0f;
	float omegaHeadRadS = 14.0f;
	float omegaTorsoRadS = 4.5f;
	float maxEyeInHeadYawDeg = 35.0f;
	float maxHeadYawDeg = 72.0f;
	float maxTorsoYawDeg = 45.0f;
	float maxPitchDeg = 40.0f;
	float headFollowRatio = 0.85f;
	float torsoFollowRatio = 0.40f;
	float socialGazeAversionThresholdSec = 2.6f;
	float socialGazeAversionDurationSec = 0.9f;
	float socialGazeAversionOffsetDeg = 18.0f;
	float blinkIntervalSec = 3.8f;
	float blinkDurationSec = 0.14f;
};

struct ProxemicsConfig {
	float intimateRadiusCm = 45.0f;
	float personalRadiusCm = 120.0f;
	float socialRadiusCm = 360.0f;
	float publicRadiusCm = 760.0f;
	float minComfortRadiusCm = 50.0f;
	float affinityRadiusShrinkScale = 0.50f;
	float distrustRadiusExpandScale = 0.35f;
	float fearRadiusExpandScale = 0.85f;
	float dominanceRadiusExpandScale = 0.45f;
	float maxRepulsionSpeedMps = 2.2f;
	float lateralYieldWeight = 0.75f;
	float relaxedShoulderAngleDeg = 30.0f;
	float yieldShoulderAngleDeg = 56.0f;
};

struct MicroBehaviorSchedulerConfig {
	float globalCooldownSec = 2.0f;
	float defaultCueDurationSec = 1.6f;
	uint32_t interruptionPriorityMargin = 3u;
	float coldTempThresholdK = 278.15f;
	float rainCueThreshold = 0.35f;
	float fatigueSighThreshold = 0.65f;
	float leanWallFatigueThreshold = 0.45f;
	float weaponCheckAlertThreshold = 0.40f;
	float rooftopScanAlertThreshold = 0.50f;
	float restlessVolatilityThreshold = 0.60f;
	std::array<float, kNumMicroBehaviorCues> cueCooldownsSec{
		12.0f, 10.0f, 14.0f, 11.0f, 16.0f, 9.0f, 13.0f, 8.0f, 10.0f,
	};
};

struct MicroBehaviorsAndPresenceConfig {
	uint32_t maxNpcs = 2048u;
	GazeArbitratorConfig gaze{};
	ProxemicsConfig proxemics{};
	MicroBehaviorSchedulerConfig microBehaviors{};
	uint32_t parallelMinNpcs = 64u;
	uint32_t ueReferenceBytesPerNpc = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<MicroBehaviorsAndPresenceConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MicroBehaviorsAndPresenceConfig c{};
		c.maxNpcs = r.requireUintAtLeast( "max_npcs", 1u );

		r.requireObject( "gaze", [&]( engine::core::ConfigReader& g ) {
			c.gaze.omegaEyeRadS = g.requireFloatAtLeast( "omega_eye_rad_s", 1.0f );
			c.gaze.omegaHeadRadS = g.requireFloatAtLeast( "omega_head_rad_s", 0.5f );
			c.gaze.omegaTorsoRadS = g.requireFloatAtLeast( "omega_torso_rad_s", 0.2f );
			c.gaze.maxEyeInHeadYawDeg = g.requireFloat( "max_eye_in_head_yaw_deg", 5.0f, 65.0f );
			c.gaze.maxHeadYawDeg = g.requireFloat( "max_head_yaw_deg", 10.0f, 110.0f );
			c.gaze.maxTorsoYawDeg = g.requireFloat( "max_torso_yaw_deg", 5.0f, 90.0f );
			c.gaze.maxPitchDeg = g.requireFloat( "max_pitch_deg", 5.0f, 85.0f );
			c.gaze.headFollowRatio = g.requireFloat( "head_follow_ratio", 0.1f, 1.0f );
			c.gaze.torsoFollowRatio = g.requireFloat( "torso_follow_ratio", 0.05f, 1.0f );
			c.gaze.socialGazeAversionThresholdSec =
				g.requireFloatAtLeast( "social_gaze_aversion_threshold_sec", 0.2f );
			c.gaze.socialGazeAversionDurationSec =
				g.requireFloatAtLeast( "social_gaze_aversion_duration_sec", 0.1f );
			c.gaze.socialGazeAversionOffsetDeg =
				g.requireFloat( "social_gaze_aversion_offset_deg", 2.0f, 60.0f );
			c.gaze.blinkIntervalSec = g.requireFloatAtLeast( "blink_interval_sec", 0.3f );
			c.gaze.blinkDurationSec = g.requireFloat( "blink_duration_sec", 0.03f, 0.5f );

			if ( g.ok() && !( c.gaze.omegaEyeRadS > c.gaze.omegaHeadRadS &&
							  c.gaze.omegaHeadRadS > c.gaze.omegaTorsoRadS ) ) {
				g.fail( engine::core::ConfigErrorCode::RangeViolation, "omega_eye_rad_s",
						"require omega_eye_rad_s > omega_head_rad_s > omega_torso_rad_s" );
			}
		} );

		r.requireObject( "proxemics", [&]( engine::core::ConfigReader& p ) {
			c.proxemics.intimateRadiusCm = p.requireFloatAtLeast( "intimate_radius_cm", 5.0f );
			c.proxemics.personalRadiusCm = p.requireFloatAtLeast( "personal_radius_cm", 10.0f );
			c.proxemics.socialRadiusCm = p.requireFloatAtLeast( "social_radius_cm", 20.0f );
			c.proxemics.publicRadiusCm = p.requireFloatAtLeast( "public_radius_cm", 40.0f );
			c.proxemics.minComfortRadiusCm = p.requireFloatAtLeast( "min_comfort_radius_cm", 5.0f );
			c.proxemics.affinityRadiusShrinkScale =
				p.requireFloat( "affinity_radius_shrink_scale", 0.0f, 0.9f );
			c.proxemics.distrustRadiusExpandScale =
				p.requireFloat( "distrust_radius_expand_scale", 0.0f, 3.0f );
			c.proxemics.fearRadiusExpandScale = p.requireFloat( "fear_radius_expand_scale", 0.0f, 5.0f );
			c.proxemics.dominanceRadiusExpandScale =
				p.requireFloat( "dominance_radius_expand_scale", 0.0f, 3.0f );
			c.proxemics.maxRepulsionSpeedMps = p.requireFloatAtLeast( "max_repulsion_speed_mps", 0.05f );
			c.proxemics.lateralYieldWeight = p.requireFloat( "lateral_yield_weight", 0.0f, 2.0f );
			c.proxemics.relaxedShoulderAngleDeg = p.requireFloat( "relaxed_shoulder_angle_deg", 0.0f, 85.0f );
			c.proxemics.yieldShoulderAngleDeg = p.requireFloat( "yield_shoulder_angle_deg", 0.0f, 89.0f );

			if ( p.ok() && !( c.proxemics.intimateRadiusCm < c.proxemics.personalRadiusCm &&
							  c.proxemics.personalRadiusCm < c.proxemics.socialRadiusCm &&
							  c.proxemics.socialRadiusCm < c.proxemics.publicRadiusCm ) ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "intimate_radius_cm",
						"require intimate < personal < social < public proxemic radii" );
			}
		} );

		r.requireObject( "micro_behaviors", [&]( engine::core::ConfigReader& m ) {
			c.microBehaviors.globalCooldownSec = m.requireFloatAtLeast( "global_cooldown_sec", 0.0f );
			c.microBehaviors.defaultCueDurationSec = m.requireFloatAtLeast( "default_cue_duration_sec", 0.1f );
			c.microBehaviors.interruptionPriorityMargin =
				m.requireUint( "interruption_priority_margin", 1u, 15u );
			c.microBehaviors.coldTempThresholdK = m.requireFloat( "cold_temp_threshold_k", 150.0f, 350.0f );
			c.microBehaviors.rainCueThreshold = m.requireFloat( "rain_cue_threshold", 0.01f, 1.0f );
			c.microBehaviors.fatigueSighThreshold = m.requireFloat( "fatigue_sigh_threshold", 0.05f, 1.0f );
			c.microBehaviors.leanWallFatigueThreshold =
				m.requireFloat( "lean_wall_fatigue_threshold", 0.05f, 1.0f );
			c.microBehaviors.weaponCheckAlertThreshold =
				m.requireFloat( "weapon_check_alert_threshold", 0.05f, 1.0f );
			c.microBehaviors.rooftopScanAlertThreshold =
				m.requireFloat( "rooftop_scan_alert_threshold", 0.05f, 1.0f );
			c.microBehaviors.restlessVolatilityThreshold =
				m.requireFloat( "restless_volatility_threshold", 0.05f, 1.0f );
			m.requireFloatArray( "cue_cooldowns_sec", std::span<float>( c.microBehaviors.cueCooldownsSec ),
								 0.1f, 3600.0f );
		} );

		c.parallelMinNpcs = r.requireUintAtLeast( "parallel_min_npcs", 1u );
		c.ueReferenceBytesPerNpc = r.requireUintAtLeast( "ue_reference_bytes_per_npc", 64u );

		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<MicroBehaviorsAndPresenceConfig>( std::move( st ).error() );
		return engine::core::configOk<MicroBehaviorsAndPresenceConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MicroBehaviorsAndPresenceConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MicroBehaviorsAndPresenceConfig>( "AI/Character/MicroBehaviorsAndPresence" );
	}
};

// ============================================================================
// Input & Output Structures
// ============================================================================
struct GazeCandidate {
	uint32_t targetId = 0u;
	float targetYawRelRad = 0.0f;
	float targetPitchRad = 0.0f;
	float salience01 = 1.0f;
	GazePriority priority = GazePriority::IdleScan;
	bool isSocialFace = false;
};

struct GazePoseOutput {
	uint32_t targetId = 0u;
	float eyeYawRad = 0.0f;
	float eyeInHeadYawRad = 0.0f;
	float headYawRad = 0.0f;
	float torsoYawRad = 0.0f;
	float eyePitchRad = 0.0f;
	float headPitchRad = 0.0f;
	GazePriority activePriority = GazePriority::None;
	bool blinkSuppressed = false;
	bool blinkingNow = false;
	bool gazeAversionActive = false;
};
static_assert( sizeof( GazePoseOutput ) == 32u );

struct ProxemicNeighbor {
	uint32_t entityId = 0u;
	V2 posCm{ 0.0f, 0.0f };
	float affinity = 0.0f;	// [-1, +1]
	float fear = 0.0f;		// [0, 1]
	float dominance = 0.0f; // [-1, +1] positive = neighbor dominates self
};

struct ProxemicSolution {
	V2 steerRepulsionMps{ 0.0f, 0.0f };
	float shoulderAngleRad = 0.0f;
	float yieldFactor01 = 0.0f;
	float effectiveComfortRadiusCm = 120.0f;
	ProxemicZone closestZone = ProxemicZone::Public;
	uint8_t reserved0 = 0u;
	uint8_t reserved1 = 0u;
	uint8_t reserved2 = 0u;
};
static_assert( sizeof( ProxemicSolution ) == 24u );

struct MicroBehaviorContext {
	float ambientTempK = 290.15f;
	float rainIntensity01 = 0.0f;
	float fatigue01 = 0.0f;
	float alertLevel01 = 0.0f;
	float personalityVolatility01 = 0.3f;
	uint16_t injuryMask = injury_mask::kNone;
	uint8_t envFlags = presence_env_flags::kNone;
	uint8_t movementState = 0u; // 0 = stationary, 1 = walk, 2 = combat/sprint
};

struct MicroBehaviorEmitResult {
	MicroBehaviorCue emittedCue = MicroBehaviorCue::None;
	MicroBehaviorCue activeCue = MicroBehaviorCue::None;
	uint8_t activePriority = 0u;
	bool interruptedPrevious = false;
};
static_assert( sizeof( MicroBehaviorEmitResult ) == 4u );

// ============================================================================
// Compact 72-Byte Per-NPC Presence State (< 80 B/NPC total including lookup!)
// ============================================================================
struct NpcPresenceState {
	uint32_t entityId = 0u;
	uint32_t gazeTargetId = 0u;
	float eyeYawRad = 0.0f;
	float eyeYawVel = 0.0f;
	float headYawRad = 0.0f;
	float headYawVel = 0.0f;
	float torsoYawRad = 0.0f;
	float torsoYawVel = 0.0f;
	float proxemicSteerX = 0.0f;
	float proxemicSteerY = 0.0f;
	int16_t eyePitchQ = 0;
	int16_t headPitchQ = 0;
	int16_t shoulderAngleQ = 0;
	uint16_t socialStareMs = 0u;
	uint16_t aversionRemainMs = 0u;
	uint16_t blinkTimerMs = 0u;
	uint16_t activeCueRemainCs = 0u;
	uint16_t globalCooldownMs = 0u;
	uint16_t subStepMs = 0u;
	uint8_t gazePriorityAndZone = 0u; // low 4b = GazePriority, high 4b = ProxemicZone
	uint8_t gazeFlags = gaze_state_flags::kActive;
	uint8_t activeCueAndPrio = 0u; // low 4b = MicroBehaviorCue, high 4b = priority (0..15)
	uint8_t proxemicYieldQ = 0u;
	uint8_t rngStep = 0u;
	std::array<uint8_t, kNumMicroBehaviorCues> cueCooldownSteps{};

	[[nodiscard]] GazePriority gazePriority() const noexcept {
		return static_cast<GazePriority>( gazePriorityAndZone & 0x0Fu );
	}
	void setGazePriority( GazePriority p ) noexcept {
		gazePriorityAndZone =
			static_cast<uint8_t>( ( gazePriorityAndZone & 0xF0u ) | ( static_cast<uint8_t>( p ) & 0x0Fu ) );
	}

	[[nodiscard]] ProxemicZone proxemicZone() const noexcept {
		return static_cast<ProxemicZone>( ( gazePriorityAndZone >> 4u ) & 0x0Fu );
	}
	void setProxemicZone( ProxemicZone z ) noexcept {
		gazePriorityAndZone = static_cast<uint8_t>( ( gazePriorityAndZone & 0x0Fu ) |
													( ( static_cast<uint8_t>( z ) & 0x0Fu ) << 4u ) );
	}

	[[nodiscard]] MicroBehaviorCue activeCue() const noexcept {
		return static_cast<MicroBehaviorCue>( activeCueAndPrio & 0x0Fu );
	}
	[[nodiscard]] uint8_t activeCuePriority() const noexcept {
		return static_cast<uint8_t>( ( activeCueAndPrio >> 4u ) & 0x0Fu );
	}
	void setActiveCue( MicroBehaviorCue c, uint8_t prio ) noexcept {
		activeCueAndPrio = static_cast<uint8_t>( ( static_cast<uint8_t>( c ) & 0x0Fu ) |
												 ( ( std::min<uint8_t>( 15u, prio ) & 0x0Fu ) << 4u ) );
	}
};
static_assert( sizeof( NpcPresenceState ) == 72u );
static_assert( std::is_trivially_copyable_v<NpcPresenceState> );

namespace presence_detail {

[[nodiscard]] inline float wrapAngleRad( float a ) noexcept {
	if ( !std::isfinite( a ) )
		return 0.0f;
	if ( a >= -kPresencePi && a <= kPresencePi )
		return a;
	a = std::fmod( a + kPresencePi, kPresenceTwoPi );
	if ( a < 0.0f )
		a += kPresenceTwoPi;
	return a - kPresencePi;
}

inline void stepCriticallyDampedSpring( float& x, float& v, float goal, float omega, float dt ) noexcept {
	const float j0 = x - goal;
	const float j1 = v + j0 * omega;
	const float e = std::exp( -omega * dt );
	x = goal + ( j0 + j1 * dt ) * e;
	v = ( v - j1 * omega * dt ) * e;
}

[[nodiscard]] inline int16_t encodeAngleQ( float rad ) noexcept {
	return static_cast<int16_t>( std::clamp( rad * 10000.0f, -32767.0f, 32767.0f ) );
}

[[nodiscard]] inline float decodeAngleQ( int16_t q ) noexcept {
	return static_cast<float>( q ) * 0.0001f;
}

} // namespace presence_detail

// ============================================================================
// Stateless Composable Solvers (GazeArbitrator, ProxemicsSolver, MicroBehaviorScheduler)
// ============================================================================
struct GazeArbitrator {
	[[nodiscard]] static GazePoseOutput step( NpcPresenceState& st, std::span<const GazeCandidate> candidates,
											  float dtSec, const GazeArbitratorConfig& cfg ) noexcept {
		GazePoseOutput out{};
		const float dt = std::max( 0.0f, dtSec );
		const uint32_t dtMs = static_cast<uint32_t>( std::clamp( dt * 1000.0f + 0.5f, 0.0f, 60000.0f ) );

		// 1. Strict priority arbitration: ImmediateThreat > ActiveSpeaker > NovelMotionSound >
		//    TaskFocus > SocialGlance > IdleScan (tie-break by salience then lowest targetId).
		const GazeCandidate* chosen = nullptr;
		for ( const GazeCandidate& c : candidates ) {
			if ( c.priority == GazePriority::None )
				continue;
			if ( !chosen || static_cast<uint8_t>( c.priority ) > static_cast<uint8_t>( chosen->priority ) ||
				 ( c.priority == chosen->priority &&
				   ( c.salience01 > chosen->salience01 ||
					 ( c.salience01 == chosen->salience01 && c.targetId < chosen->targetId ) ) ) ) {
				chosen = &c;
			}
		}

		const GazePriority prio = chosen ? chosen->priority : GazePriority::None;
		const uint32_t targetId = chosen ? chosen->targetId : 0u;
		const bool isThreat = ( prio == GazePriority::ImmediateThreat );
		const bool isSocial = ( chosen != nullptr && !isThreat &&
								( chosen->isSocialFace || prio == GazePriority::SocialGlance ||
								  prio == GazePriority::ActiveSpeaker ) );

		st.setGazePriority( prio );
		st.gazeTargetId = targetId;

		// 2. Polite social gaze-aversion timer (immediately cancelled by ImmediateThreat!).
		if ( isThreat ) {
			st.socialStareMs = 0u;
			st.aversionRemainMs = 0u;
			st.gazeFlags &= static_cast<uint8_t>( ~gaze_state_flags::kAversionActive );
		} else {
			if ( st.aversionRemainMs > 0u ) {
				st.aversionRemainMs =
					( st.aversionRemainMs > dtMs ) ? static_cast<uint16_t>( st.aversionRemainMs - dtMs ) : 0u;
				if ( st.aversionRemainMs == 0u )
					st.gazeFlags &= static_cast<uint8_t>( ~gaze_state_flags::kAversionActive );
			}
			if ( isSocial && st.aversionRemainMs == 0u ) {
				const uint32_t nextStare = uint32_t( st.socialStareMs ) + dtMs;
				const uint32_t threshMs =
					static_cast<uint32_t>( cfg.socialGazeAversionThresholdSec * 1000.0f + 0.5f );
				if ( nextStare >= threshMs ) {
					st.socialStareMs = 0u;
					st.aversionRemainMs = static_cast<uint16_t>(
						std::clamp( cfg.socialGazeAversionDurationSec * 1000.0f + 0.5f, 1.0f, 65535.0f ) );
					st.gazeFlags |= gaze_state_flags::kAversionActive;
					st.gazeFlags ^= gaze_state_flags::kAversionSignPositive;
				} else {
					st.socialStareMs = static_cast<uint16_t>( std::min<uint32_t>( 65535u, nextStare ) );
				}
			} else if ( !isSocial ) {
				st.socialStareMs = 0u;
			}
		}

		// 3. Threat blink suppression vs natural blink cadence.
		if ( isThreat ) {
			st.gazeFlags |= gaze_state_flags::kBlinkSuppressed;
			st.gazeFlags &= static_cast<uint8_t>( ~gaze_state_flags::kBlinkingNow );
		} else {
			st.gazeFlags &= static_cast<uint8_t>( ~gaze_state_flags::kBlinkSuppressed );
			const uint16_t blinkIntervalMs =
				static_cast<uint16_t>( std::clamp( cfg.blinkIntervalSec * 1000.0f + 0.5f, 300.0f, 60000.0f ) );
			const uint16_t blinkDurMs =
				static_cast<uint16_t>( std::clamp( cfg.blinkDurationSec * 1000.0f + 0.5f, 30.0f, 500.0f ) );
			if ( st.blinkTimerMs == 0u )
				st.blinkTimerMs = blinkIntervalMs;
			if ( st.blinkTimerMs > dtMs ) {
				st.blinkTimerMs = static_cast<uint16_t>( st.blinkTimerMs - dtMs );
			} else {
				st.blinkTimerMs = blinkIntervalMs;
			}
			if ( st.blinkTimerMs <= blinkDurMs )
				st.gazeFlags |= gaze_state_flags::kBlinkingNow;
			else
				st.gazeFlags &= static_cast<uint8_t>( ~gaze_state_flags::kBlinkingNow );
		}

		// 4. Staggered Eye-Saccade -> Head-Yaw -> Torso-Twist spring kinematics.
		float desiredYaw = chosen ? presence_detail::wrapAngleRad( chosen->targetYawRelRad ) : 0.0f;
		float desiredPitch = chosen ? chosen->targetPitchRad : 0.0f;
		const bool aversionActive = ( st.gazeFlags & gaze_state_flags::kAversionActive ) != 0u;
		if ( aversionActive ) {
			const float sign =
				( ( st.gazeFlags & gaze_state_flags::kAversionSignPositive ) != 0u ) ? 1.0f : -1.0f;
			desiredYaw = presence_detail::wrapAngleRad( desiredYaw + sign * cfg.socialGazeAversionOffsetDeg *
																		 kPresenceDegToRad );
		}

		const float maxEyeInHead = cfg.maxEyeInHeadYawDeg * kPresenceDegToRad;
		const float maxHead = cfg.maxHeadYawDeg * kPresenceDegToRad;
		const float maxTorso = cfg.maxTorsoYawDeg * kPresenceDegToRad;
		const float maxPitch = cfg.maxPitchDeg * kPresenceDegToRad;
		const float maxCombinedYaw = maxHead + maxEyeInHead;

		const float clampedYaw = std::clamp( desiredYaw, -maxCombinedYaw, maxCombinedYaw );
		const float headGoal = std::clamp( clampedYaw * cfg.headFollowRatio, -maxHead, maxHead );
		const float torsoGoal = std::clamp( clampedYaw * cfg.torsoFollowRatio, -maxTorso, maxTorso );

		if ( dt > 0.0f ) {
			presence_detail::stepCriticallyDampedSpring( st.torsoYawRad, st.torsoYawVel, torsoGoal,
														 cfg.omegaTorsoRadS, dt );
			presence_detail::stepCriticallyDampedSpring( st.headYawRad, st.headYawVel, headGoal,
														 cfg.omegaHeadRadS, dt );
			presence_detail::stepCriticallyDampedSpring( st.eyeYawRad, st.eyeYawVel, clampedYaw,
														 cfg.omegaEyeRadS, dt );

			// Enforce physiological eye-in-orbit limit relative to current head orientation.
			const float eyeDelta = std::clamp( st.eyeYawRad - st.headYawRad, -maxEyeInHead, maxEyeInHead );
			st.eyeYawRad = st.headYawRad + eyeDelta;

			// Smooth pitch tracking (eye leads head).
			const float pitchGoal = std::clamp( desiredPitch, -maxPitch, maxPitch );
			const float curEyePitch = presence_detail::decodeAngleQ( st.eyePitchQ );
			const float curHeadPitch = presence_detail::decodeAngleQ( st.headPitchQ );
			const float eyePitchAlpha = 1.0f - std::exp( -cfg.omegaEyeRadS * 0.5f * dt );
			const float headPitchAlpha = 1.0f - std::exp( -cfg.omegaHeadRadS * 0.5f * dt );
			st.eyePitchQ =
				presence_detail::encodeAngleQ( curEyePitch + ( pitchGoal - curEyePitch ) * eyePitchAlpha );
			st.headPitchQ = presence_detail::encodeAngleQ(
				curHeadPitch + ( pitchGoal * cfg.headFollowRatio - curHeadPitch ) * headPitchAlpha );
		}

		out.targetId = targetId;
		out.activePriority = prio;
		out.eyeYawRad = st.eyeYawRad;
		out.headYawRad = st.headYawRad;
		out.torsoYawRad = st.torsoYawRad;
		out.eyeInHeadYawRad = std::clamp( st.eyeYawRad - st.headYawRad, -maxEyeInHead, maxEyeInHead );
		out.eyePitchRad = presence_detail::decodeAngleQ( st.eyePitchQ );
		out.headPitchRad = presence_detail::decodeAngleQ( st.headPitchQ );
		out.blinkSuppressed = ( st.gazeFlags & gaze_state_flags::kBlinkSuppressed ) != 0u;
		out.blinkingNow = ( st.gazeFlags & gaze_state_flags::kBlinkingNow ) != 0u;
		out.gazeAversionActive = aversionActive;
		return out;
	}
};

struct ProxemicsSolver {
	[[nodiscard]] static ProxemicZone classifyZone( float distCm, const ProxemicsConfig& cfg ) noexcept {
		if ( distCm <= cfg.intimateRadiusCm )
			return ProxemicZone::Intimate;
		if ( distCm <= cfg.personalRadiusCm )
			return ProxemicZone::Personal;
		if ( distCm <= cfg.socialRadiusCm )
			return ProxemicZone::Social;
		return ProxemicZone::Public;
	}

	[[nodiscard]] static float computeComfortRadiusCm( float affinity, float fear, float dominance,
													   const ProxemicsConfig& cfg ) noexcept {
		const float aff = std::clamp( affinity, -1.0f, 1.0f );
		const float f = std::clamp( fear, 0.0f, 1.0f );
		const float dom = std::clamp( dominance, -1.0f, 1.0f );

		float scale = 1.0f;
		if ( aff > 0.0f )
			scale -= aff * cfg.affinityRadiusShrinkScale;
		else
			scale += ( -aff ) * cfg.distrustRadiusExpandScale;

		scale += f * cfg.fearRadiusExpandScale;
		if ( dom > 0.0f )
			scale += dom * cfg.dominanceRadiusExpandScale;

		return std::max( cfg.minComfortRadiusCm, cfg.personalRadiusCm * scale );
	}

	[[nodiscard]] static ProxemicSolution solve( NpcPresenceState& st, V2 selfPosCm, V2 selfForward,
												 std::span<const ProxemicNeighbor> neighbors,
												 const ProxemicsConfig& cfg ) noexcept {
		ProxemicSolution sol{};
		sol.closestZone = ProxemicZone::Public;
		sol.effectiveComfortRadiusCm = cfg.personalRadiusCm;

		float steerX = 0.0f;
		float steerY = 0.0f;
		float maxYield = 0.0f;
		float closestDistCm = std::numeric_limits<float>::max();
		float dominantAffinity = 0.0f;
		float dominantFear = 0.0f;
		float dominantDom = 0.0f;
		bool hadNeighbor = false;

		const float fwdLen = std::sqrt( selfForward.x * selfForward.x + selfForward.y * selfForward.y );
		const float fx = ( fwdLen > 1e-5f ) ? ( selfForward.x / fwdLen ) : 1.0f;
		const float fy = ( fwdLen > 1e-5f ) ? ( selfForward.y / fwdLen ) : 0.0f;

		for ( const ProxemicNeighbor& nb : neighbors ) {
			const float dx = selfPosCm.x - nb.posCm.x;
			const float dy = selfPosCm.y - nb.posCm.y;
			const float distSq = dx * dx + dy * dy;
			const float distCm = std::sqrt( distSq );
			const float comfortCm = computeComfortRadiusCm( nb.affinity, nb.fear, nb.dominance, cfg );

			if ( distCm < closestDistCm ) {
				closestDistCm = distCm;
				sol.closestZone = classifyZone( distCm, cfg );
				sol.effectiveComfortRadiusCm = comfortCm;
				dominantAffinity = nb.affinity;
				dominantFear = nb.fear;
				dominantDom = nb.dominance;
				hadNeighbor = true;
			}

			if ( distCm < comfortCm ) {
				const float pen01 =
					std::clamp( ( comfortCm - distCm ) / std::max( 1.0f, comfortCm ), 0.0f, 1.0f );
				float awayX = 0.0f;
				float awayY = 0.0f;
				if ( distCm > 1e-3f ) {
					awayX = dx / distCm;
					awayY = dy / distCm;
				} else {
					awayX = -fx;
					awayY = -fy;
				}

				const float yield = std::clamp( std::clamp( nb.fear, 0.0f, 1.0f ) * 0.75f +
													std::max( 0.0f, nb.dominance ) * 0.55f,
												0.0f, 1.0f );
				maxYield = std::max( maxYield, yield );

				// Radial repulsion away from intruder + lateral right-of-way yield when
				// intimidated/subordinate.
				const float mag = cfg.maxRepulsionSpeedMps * pen01 * ( 0.65f + 0.60f * yield );
				steerX += awayX * mag;
				steerY += awayY * mag;

				if ( yield > 0.05f ) {
					// Perpendicular right-hand sidestep vector relative to approach axis.
					const float latX = -awayY;
					const float latY = awayX;
					const float latMag = cfg.maxRepulsionSpeedMps * pen01 * yield * cfg.lateralYieldWeight;
					steerX += latX * latMag;
					steerY += latY * latMag;
				}
			}
		}

		// Clamp combined repulsion magnitude cleanly for CrowdSteering consumption.
		const float steerLen = std::sqrt( steerX * steerX + steerY * steerY );
		if ( steerLen > cfg.maxRepulsionSpeedMps && steerLen > 1e-6f ) {
			const float inv = cfg.maxRepulsionSpeedMps / steerLen;
			steerX *= inv;
			steerY *= inv;
		}

		// Shoulder orientation: squared-off (0 rad) for confrontation, relaxed (~30 deg) for friends,
		// turned-aside (~56 deg) when yielding to a dominant/feared entity.
		float shoulderRad = 0.0f;
		if ( hadNeighbor ) {
			if ( maxYield > 0.25f || dominantFear > 0.35f || dominantDom > 0.35f ) {
				const float t = std::clamp( std::max( maxYield, dominantFear ), 0.0f, 1.0f );
				shoulderRad = cfg.yieldShoulderAngleDeg * kPresenceDegToRad * t;
			} else if ( dominantAffinity >= 0.0f ) {
				shoulderRad =
					cfg.relaxedShoulderAngleDeg * kPresenceDegToRad * ( 0.5f + 0.5f * dominantAffinity );
			} else {
				// Hostile / distrustful non-fearful stance: squared-off chest facing target!
				shoulderRad = 0.0f;
			}
		}

		sol.steerRepulsionMps = V2{ steerX, steerY };
		sol.shoulderAngleRad = shoulderRad;
		sol.yieldFactor01 = maxYield;

		st.proxemicSteerX = steerX;
		st.proxemicSteerY = steerY;
		st.shoulderAngleQ = presence_detail::encodeAngleQ( shoulderRad );
		st.setProxemicZone( sol.closestZone );
		st.proxemicYieldQ = static_cast<uint8_t>( std::clamp( maxYield * 255.0f + 0.5f, 0.0f, 255.0f ) );
		return sol;
	}
};

struct MicroBehaviorScheduler {
	[[nodiscard]] static uint16_t computeCooldownStepMs( const MicroBehaviorSchedulerConfig& cfg ) noexcept {
		float maxCd = 1.0f;
		for ( float cd : cfg.cueCooldownsSec )
			maxCd = std::max( maxCd, cd );
		const float neededMs = ( maxCd * 1000.0f ) / 250.0f;
		return static_cast<uint16_t>( std::clamp( std::ceil( neededMs ), 100.0f, 60000.0f ) );
	}

	[[nodiscard]] static MicroBehaviorEmitResult step( NpcPresenceState& st, const MicroBehaviorContext& ctx,
													   float dtSec, const MicroBehaviorSchedulerConfig& cfg,
													   uint16_t cooldownStepMs ) noexcept {
		MicroBehaviorEmitResult res{};
		const float dt = std::isfinite( dtSec ) ? std::max( 0.0f, dtSec ) : 0.0f;
		const uint32_t dtMs =
			( dt > 0.0f ) ? std::max<uint32_t>(
								1u, static_cast<uint32_t>( std::clamp( dt * 1000.0f + 0.5f, 0.0f, 60000.0f ) ) )
						  : 0u;
		// Derive elapsed centiseconds from subStepMs residual so 240 Hz / 1000 Hz frames never round to 0 cs!
		const uint32_t dtCs = ( ( uint32_t( st.subStepMs ) % 10u ) + dtMs ) / 10u;
		const uint16_t stepMs = std::max<uint16_t>( 100u, cooldownStepMs );

		// 1. Advance active cue timer, global cooldown, and per-cue cooldown steps.
		if ( st.activeCueRemainCs > 0u ) {
			st.activeCueRemainCs =
				( st.activeCueRemainCs > dtCs ) ? static_cast<uint16_t>( st.activeCueRemainCs - dtCs ) : 0u;
			if ( st.activeCueRemainCs == 0u )
				st.setActiveCue( MicroBehaviorCue::None, 0u );
		}
		if ( st.globalCooldownMs > 0u ) {
			st.globalCooldownMs =
				( st.globalCooldownMs > dtMs ) ? static_cast<uint16_t>( st.globalCooldownMs - dtMs ) : 0u;
		}
		uint32_t accum = uint32_t( st.subStepMs ) + dtMs;
		if ( accum >= stepMs ) {
			const uint32_t ticks = accum / stepMs;
			accum %= stepMs;
			for ( uint8_t& cd : st.cueCooldownSteps ) {
				cd = ( cd > ticks ) ? static_cast<uint8_t>( cd - ticks ) : 0u;
			}
		}
		st.subStepMs = static_cast<uint16_t>( accum );

		// 2. Score context-eligible cues whose per-cue cooldown has expired.
		MicroBehaviorCue bestCue = MicroBehaviorCue::None;
		uint8_t bestPrio = 0u;
		float bestScore = 0.0f;

		auto consider = [&]( MicroBehaviorCue cue, bool eligible, uint8_t prio, float score ) noexcept {
			if ( !eligible )
				return;
			const size_t idx = size_t( static_cast<uint8_t>( cue ) - 1u );
			if ( idx >= kNumMicroBehaviorCues || st.cueCooldownSteps[idx] > 0u )
				return;
			if ( prio > bestPrio || ( prio == bestPrio && score > bestScore ) ) {
				bestCue = cue;
				bestPrio = prio;
				bestScore = score;
			}
		};

		const bool notSprinting = ( ctx.movementState < 2u );
		const bool stationary = ( ctx.movementState == 0u );

		// Physical injury compensation & tactical vigilance carry highest priority.
		consider( MicroBehaviorCue::ShiftOffInjuredLeg,
				  ( ctx.injuryMask & injury_mask::kLegOrKnee ) != 0u && notSprinting, 9u,
				  1.0f + ctx.fatigue01 * 0.5f );
		consider( MicroBehaviorCue::ScanRooftops,
				  ctx.alertLevel01 >= cfg.rooftopScanAlertThreshold &&
					  ( ctx.envFlags & presence_env_flags::kOverheadVantage ) != 0u,
				  8u, ctx.alertLevel01 );
		consider( MicroBehaviorCue::CheckWeaponPommel,
				  ctx.alertLevel01 >= cfg.weaponCheckAlertThreshold &&
					  ( ctx.envFlags & presence_env_flags::kArmed ) != 0u,
				  7u, ctx.alertLevel01 );
		consider( MicroBehaviorCue::GlanceAtFootprints,
				  ( ctx.envFlags & presence_env_flags::kFootprintsNearby ) != 0u && notSprinting, 7u,
				  0.8f + ctx.alertLevel01 * 0.2f );
		consider( MicroBehaviorCue::RubColdHands, ctx.ambientTempK <= cfg.coldTempThresholdK && notSprinting,
				  6u, std::max( 0.1f, ( cfg.coldTempThresholdK - ctx.ambientTempK ) * 0.1f + 0.5f ) );
		consider( MicroBehaviorCue::WipeRainFromBrow,
				  ctx.rainIntensity01 >= cfg.rainCueThreshold && notSprinting, 6u, ctx.rainIntensity01 );
		consider( MicroBehaviorCue::WearySigh, ctx.fatigue01 >= cfg.fatigueSighThreshold && notSprinting, 5u,
				  ctx.fatigue01 );
		consider( MicroBehaviorCue::LeanOnWall,
				  stationary && ctx.alertLevel01 < 0.25f && ctx.fatigue01 >= cfg.leanWallFatigueThreshold &&
					  ( ctx.envFlags & presence_env_flags::kNearWall ) != 0u,
				  4u, ctx.fatigue01 );
		consider( MicroBehaviorCue::RestlessFootTap,
				  stationary && ctx.alertLevel01 < 0.5f &&
					  ctx.personalityVolatility01 >= cfg.restlessVolatilityThreshold,
				  3u, ctx.personalityVolatility01 );

		// 3. Enforce global cooldown & clean interruption priority margin.
		if ( bestCue != MicroBehaviorCue::None ) {
			const MicroBehaviorCue curCue = st.activeCue();
			const uint8_t curPrio = st.activeCuePriority();
			const bool canStartFresh = ( curCue == MicroBehaviorCue::None && st.globalCooldownMs == 0u );
			const bool canInterrupt =
				( curCue != MicroBehaviorCue::None &&
				  uint32_t( bestPrio ) >= uint32_t( curPrio ) + cfg.interruptionPriorityMargin );

			if ( canStartFresh || canInterrupt ) {
				const size_t idx = size_t( static_cast<uint8_t>( bestCue ) - 1u );
				const float cdSec = cfg.cueCooldownsSec[idx];
				const uint32_t cdSteps =
					static_cast<uint32_t>( std::ceil( ( cdSec * 1000.0f ) / float( stepMs ) ) );
				st.cueCooldownSteps[idx] = static_cast<uint8_t>( std::clamp<uint32_t>( cdSteps, 1u, 255u ) );
				st.setActiveCue( bestCue, bestPrio );
				st.activeCueRemainCs = static_cast<uint16_t>(
					std::clamp( cfg.defaultCueDurationSec * 100.0f + 0.5f, 10.0f, 65535.0f ) );
				st.globalCooldownMs = static_cast<uint16_t>(
					std::clamp( cfg.globalCooldownSec * 1000.0f + 0.5f, 0.0f, 65535.0f ) );
				++st.rngStep;

				res.emittedCue = bestCue;
				res.interruptedPrevious = canInterrupt;
			}
		}

		res.activeCue = st.activeCue();
		res.activePriority = st.activeCuePriority();
		return res;
	}
};

// ============================================================================
// High-Density Multi-NPC Presence World (< 80 B/NPC, 0 Allocs, 1T == 18T!)
// ============================================================================
struct PresenceBatchInput {
	V2 selfPosCm{ 0.0f, 0.0f };
	V2 selfForward{ 1.0f, 0.0f };
	GazeCandidate primaryGaze{};
	GazeCandidate secondaryGaze{};
	ProxemicNeighbor nearestNeighbor{};
	bool hasNearestNeighbor = false;
	MicroBehaviorContext microCtx{};
};

struct PresenceBatchOutput {
	GazePoseOutput gaze{};
	ProxemicSolution proxemics{};
	MicroBehaviorEmitResult micro{};
	uint32_t reservedPad = 0u;
};
static_assert( sizeof( PresenceBatchOutput ) == 64u );

class MicroBehaviorsAndPresenceWorld {
	MicroBehaviorsAndPresenceConfig cfg_{};
	uint16_t cooldownStepMs_ = 100u;
	std::vector<NpcPresenceState> agents_{};
	std::vector<int32_t> hashNext_{};
	std::array<int32_t, kPresenceHashBuckets> hashBuckets_{};

	[[nodiscard]] static uint32_t hashBucket( uint32_t entityId ) noexcept {
		return ( ( entityId * 2654435761u ) >> 16u ) & kPresenceHashMask;
	}

public:
	MicroBehaviorsAndPresenceWorld() { init( MicroBehaviorsAndPresenceConfig{} ); }
	explicit MicroBehaviorsAndPresenceWorld( const MicroBehaviorsAndPresenceConfig& cfg ) { init( cfg ); }

	void init( const MicroBehaviorsAndPresenceConfig& cfg ) {
		cfg_ = cfg;
		cooldownStepMs_ = MicroBehaviorScheduler::computeCooldownStepMs( cfg_.microBehaviors );
		agents_.clear();
		agents_.reserve( cfg_.maxNpcs );
		hashNext_.clear();
		hashNext_.reserve( cfg_.maxNpcs );
		hashBuckets_.fill( -1 );
	}

	void clear() noexcept {
		agents_.clear();
		hashNext_.clear();
		hashBuckets_.fill( -1 );
	}

	[[nodiscard]] uint32_t registerNpc( uint32_t entityId ) {
		const uint32_t slot = static_cast<uint32_t>( agents_.size() );
		NpcPresenceState st{};
		st.entityId = entityId;
		st.gazeFlags = gaze_state_flags::kActive;
		// Deterministically stagger initial blink timers so crowds never blink in unison!
		const uint32_t baseBlinkMs =
			static_cast<uint32_t>( std::clamp( cfg_.gaze.blinkIntervalSec * 1000.0f, 400.0f, 60000.0f ) );
		st.blinkTimerMs =
			static_cast<uint16_t>( 350u + ( ( entityId * 2654435761u ) % std::max( 1u, baseBlinkMs - 300u ) ) );
		agents_.push_back( st );

		const uint32_t bucket = hashBucket( entityId );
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
		return kInvalidPresenceSlot;
	}

	[[nodiscard]] GazePoseOutput stepGaze( uint32_t slot, std::span<const GazeCandidate> candidates,
										   float dtSec ) noexcept {
		if ( slot >= agents_.size() )
			return GazePoseOutput{};
		return GazeArbitrator::step( agents_[slot], candidates, dtSec, cfg_.gaze );
	}

	[[nodiscard]] ProxemicSolution solveProxemics( uint32_t slot, V2 selfPosCm, V2 selfForward,
												   std::span<const ProxemicNeighbor> neighbors ) noexcept {
		if ( slot >= agents_.size() )
			return ProxemicSolution{};
		return ProxemicsSolver::solve( agents_[slot], selfPosCm, selfForward, neighbors, cfg_.proxemics );
	}

	[[nodiscard]] MicroBehaviorEmitResult stepMicroBehaviors( uint32_t slot, const MicroBehaviorContext& ctx,
															  float dtSec ) noexcept {
		if ( slot >= agents_.size() )
			return MicroBehaviorEmitResult{};
		return MicroBehaviorScheduler::step( agents_[slot], ctx, dtSec, cfg_.microBehaviors, cooldownStepMs_ );
	}

	// 18-Core Bit-Exact Deterministic Batch Step (0 Steady-State Allocs!)
	void stepBatch( std::span<const PresenceBatchInput> inputs, std::span<PresenceBatchOutput> outputs,
					float dtSec, uint32_t maxThreads = 0u ) noexcept {
		const size_t n = std::min( agents_.size(), inputs.size() );
		if ( n == 0u )
			return;
		const size_t outCap = outputs.size();

		auto runOne = [&]( size_t i ) noexcept {
			const PresenceBatchInput& in = inputs[i];
			NpcPresenceState& st = agents_[i];
			const std::array<GazeCandidate, 2> gazeCands = { in.primaryGaze, in.secondaryGaze };
			const GazePoseOutput g = GazeArbitrator::step( st, gazeCands, dtSec, cfg_.gaze );

			ProxemicSolution p{};
			if ( in.hasNearestNeighbor ) {
				const std::array<ProxemicNeighbor, 1> nb = { in.nearestNeighbor };
				p = ProxemicsSolver::solve( st, in.selfPosCm, in.selfForward, nb, cfg_.proxemics );
			} else {
				p = ProxemicsSolver::solve( st, in.selfPosCm, in.selfForward, {}, cfg_.proxemics );
			}

			const MicroBehaviorEmitResult m =
				MicroBehaviorScheduler::step( st, in.microCtx, dtSec, cfg_.microBehaviors, cooldownStepMs_ );

			if ( i < outCap ) {
				outputs[i].gaze = g;
				outputs[i].proxemics = p;
				outputs[i].micro = m;
			}
		};

		if ( maxThreads == 1u || n < cfg_.parallelMinNpcs ) {
			for ( size_t i = 0u; i < n; ++i )
				runOne( i );
		} else {
			// 64-NPC cache-line-aligned chunks (64 * 72 B = 36 x 128 B lines): 0 false sharing, 64x less atomic
			// traffic!
			constexpr size_t kChunkNpcs = 64u;
			const size_t numChunks = ( n + kChunkNpcs - 1u ) / kChunkNpcs;
			engine::core::allCoreTeam().parallelForDeterministic(
				numChunks,
				[&]( size_t chunkIdx ) noexcept {
					const size_t start = chunkIdx * kChunkNpcs;
					const size_t end = std::min( n, start + kChunkNpcs );
					for ( size_t i = start; i < end; ++i )
						runOne( i );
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
		for ( const NpcPresenceState& s : agents_ ) {
			mixU64( s.entityId );
			mixU64( s.gazeTargetId );
			mixF( s.eyeYawRad );
			mixF( s.eyeYawVel );
			mixF( s.headYawRad );
			mixF( s.headYawVel );
			mixF( s.torsoYawRad );
			mixF( s.torsoYawVel );
			mixF( s.proxemicSteerX );
			mixF( s.proxemicSteerY );
			mixU64( uint16_t( s.eyePitchQ ) );
			mixU64( uint16_t( s.headPitchQ ) );
			mixU64( uint16_t( s.shoulderAngleQ ) );
			mixU64( s.socialStareMs );
			mixU64( s.aversionRemainMs );
			mixU64( s.blinkTimerMs );
			mixU64( s.activeCueRemainCs );
			mixU64( s.globalCooldownMs );
			mixU64( s.subStepMs );
			mixU64( s.gazePriorityAndZone );
			mixU64( s.gazeFlags );
			mixU64( s.activeCueAndPrio );
			mixU64( s.proxemicYieldQ );
			mixU64( s.rngStep );
			for ( uint8_t cd : s.cueCooldownSteps )
				mixU64( cd );
		}
		return h;
	}

	[[nodiscard]] const NpcPresenceState& agent( uint32_t slot ) const noexcept { return agents_[slot]; }
	[[nodiscard]] size_t npcCount() const noexcept { return agents_.size(); }
	[[nodiscard]] uint16_t cooldownStepMs() const noexcept { return cooldownStepMs_; }
	[[nodiscard]] const MicroBehaviorsAndPresenceConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t memoryFootprintBytes() const noexcept {
		return sizeof( MicroBehaviorsAndPresenceWorld ) + agents_.capacity() * sizeof( NpcPresenceState ) +
			   hashNext_.capacity() * sizeof( int32_t );
	}
};

} // namespace engine::ai::character
