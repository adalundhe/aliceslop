#pragma once

// ============================================================================
// OrraMetal Engine-Generic Kinetic Parkour, Momentum-vs-Mastery Agency,
// Continuous Chain Composition, Load-Balance Footing & Extended Movement Modes
//
// Zero-allocation (steady-state), lock-free, pure C++20 engine subsystem
// built directly on CharacterTypes, CharacterMovementController,
// TraversalDetector, and Frontier SceneQueryWorld.
//
// Core capabilities:
//   - Orthogonal Momentum-Flow <-> Mastery-Timing ParkourAgencyProfile
//     (AutoFlow / BufferedIntent / PrecisionTimed + per-action TimingGrade)
//   - Self-deriving CharacterArchetypeProfile (observable physical specs ->
//     exact ballistic jump gravity/takeoff, stopping deceleration, posture
//     capsules, and LocomotionResponseMode scaling + 8 ready-to-play presets)
//   - LoadBalanceAndFootingSolver (carried-mass CoM inverted-pendulum balance,
//     terrain friction/wetness/mud/water drag, active L/R strap bracing,
//     steep downhill heel-braking/skidding, stumble-recovery step triggers)
//   - ExtendedMovementMode suite:
//       Prone (3-posture ceiling-checked Standing <-> Crouched <-> Prone),
//       Sliding (downhill acceleration + low-ceiling auto-hold),
//       WallRunningLeft / WallRunningRight (parabolic arc + Wall-Kick chains),
//       SkillRoll (timed fall-impact-to-forward-flow conversion),
//       QuickTurn180 (momentum-preserving instant 180 flip),
//       AirDash (capability-gated mid-air burst),
//       Enemy Vault-Over (combat parkour vault anchors),
//       GrappleSwinging (pendulum tension + tangential release boost),
//       GrappleZipping (high-speed vantage perch pull),
//       Ziplining (cable tangent glide + momentum launch),
//       Gliding (lift/sink polar aerodynamics + banked turn),
//       Swimming (buoyancy surface swim + 3D dive/surface + wading hysteresis),
//       BoostedFlight (3D hover, omnidirectional boost, quick-boost, assault-boost)
//   - ContinuousTraversalComposer (lookahead Move N -> Move N+1 handoff
//     contracts + complete world-space ParkourRigContacts & per-limb wattage)
//
// Strictly engine-generic. Right-handed Z-up (+Z up, +X forward at yaw=0,
// centimetres, radians, seconds, kilograms, Watts).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Character/CharacterMovementController.hpp"
#include "Engine/Character/TraversalDetector.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::character {

// ============================================================================
// 1. Core Kinetic Parkour & Agency Enumerations
// ============================================================================

enum class ParkourTriggerPolicy : uint8_t {
	AutoFlow = 0,
	BufferedIntent = 1,
	PrecisionTimed = 2,
};

enum class ParkourTimingGrade : uint8_t {
	None = 0,
	Assisted = 1,
	Standard = 2,
	Clean = 3,
	PerfectMastery = 4,
};

enum class LocomotionResponseMode : uint8_t {
	WeightedRealistic = 0,
	ResponsiveAlternative = 1,
};

enum class ExtendedMovementMode : uint8_t {
	None = 0,
	Prone = 1,
	Sliding = 2,
	WallRunningLeft = 3,
	WallRunningRight = 4,
	GrappleSwinging = 5,
	GrappleZipping = 6,
	Ziplining = 7,
	Gliding = 8,
	Swimming = 9,
	BoostedFlight = 10,
};

enum class ParkourVerticalIntent : uint8_t {
	Neutral = 0,
	ParkourUp = 1,
	ParkourDown = 2,
};

// ============================================================================
// 2. Internal Zero-Allocation Math & Geometry Helpers (`kinetic_parkour_detail`)
// ============================================================================

namespace kinetic_parkour_detail {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTwoPi = 2.0f * kPi;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kStdGravityCmS2 = 981.0f;

[[nodiscard]] inline float clamp01( float v ) noexcept {
	if ( !std::isfinite( v ) ) {
		return 0.0f;
	}
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float sanitizeFinite( float v, float fallback = 0.0f ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline bool vec3ExactEq( V3 a, V3 b ) noexcept {
	return a.x == b.x && a.y == b.y && a.z == b.z;
}

[[nodiscard]] inline float wrapAnglePi( float angleRad ) noexcept {
	if ( !std::isfinite( angleRad ) ) {
		return 0.0f;
	}
	float a = std::fmod( angleRad + kPi, kTwoPi );
	if ( a < 0.0f ) {
		a += kTwoPi;
	}
	return a - kPi;
}

[[nodiscard]] inline float stepYawToward( float currentYawRad, float targetYawRad, float maxStepRad ) noexcept {
	const float err = wrapAnglePi( targetYawRad - currentYawRad );
	const float step = std::clamp( err, -maxStepRad, maxStepRad );
	return wrapAnglePi( currentYawRad + step );
}

[[nodiscard]] inline V3 forwardFromYaw( float yawRad ) noexcept {
	return V3{ std::cos( yawRad ), std::sin( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 leftFromYaw( float yawRad ) noexcept {
	return V3{ -std::sin( yawRad ), std::cos( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 rightFromYaw( float yawRad ) noexcept {
	return V3{ std::sin( yawRad ), -std::cos( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 safeNormalize3D( V3 v, V3 fallback ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !( lenSq > 1e-10f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline V3 safeNormalizeXY( V3 v, V3 fallback ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y;
	if ( !( lenSq > 1e-10f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( lenSq );
	return V3{ v.x * inv, v.y * inv, 0.0f };
}

[[nodiscard]] inline V2 safeNormalize2D( V2 v, V2 fallback ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !( lenSq > 1e-10f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline float horizLength( V3 v ) noexcept {
	return std::hypot( v.x, v.y );
}

[[nodiscard]] inline float yawFromDirXY( V3 dirXY ) noexcept {
	return std::atan2( dirXY.y, dirXY.x );
}

[[nodiscard]] inline float standingHeightFromBody( const CharacterBodySpec& body ) noexcept {
	return 2.0f * ( std::max( 0.0f, body.standingHalfHeightCm ) + std::max( 1.0f, body.capsuleRadiusCm ) );
}

[[nodiscard]] inline float crouchedHeightFromBody( const CharacterBodySpec& body ) noexcept {
	return 2.0f * ( std::max( 0.0f, body.crouchedHalfHeightCm ) + std::max( 1.0f, body.capsuleRadiusCm ) );
}

[[nodiscard]] inline V3 capsuleCenterFromFeet( V3 feetPosCm, float radiusCm, float halfHeightCm ) noexcept {
	return feetPosCm + V3{ 0.0f, 0.0f, radiusCm + halfHeightCm };
}

[[nodiscard]] inline V3 feetFromCapsuleCenter( V3 centerCm, float radiusCm, float halfHeightCm ) noexcept {
	return centerCm - V3{ 0.0f, 0.0f, radiusCm + halfHeightCm };
}

[[nodiscard]] inline float smoothstep01( float u ) noexcept {
	const float t = clamp01( u );
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline engine::physics::collision::frontier::SceneQueryHit
castRay( const engine::physics::collision::frontier::SceneQueryWorld& world, V3 originCm, V3 unitDir,
		 float maxDistCm, uint32_t layerMask ) noexcept {
	using engine::physics::collision::frontier::RayQuery;
	using engine::physics::collision::frontier::SceneQueryHit;
	if ( !( maxDistCm > 1e-4f && std::isfinite( maxDistCm ) ) ) {
		return SceneQueryHit{};
	}
	RayQuery q{};
	q.originCm = originCm;
	q.dir = unitDir;
	q.maxDistCm = maxDistCm;
	q.layerMask = layerMask;
	return world.raycastClosest( q );
}

[[nodiscard]] inline bool
hasLineOfSight( const engine::physics::collision::frontier::SceneQueryWorld& world, V3 fromCm, V3 toCm,
				uint32_t layerMask ) noexcept {
	const V3 delta = toCm - fromCm;
	const float dist = simd_length( delta );
	if ( !( dist > 2.5f && std::isfinite( dist ) ) ) {
		return true;
	}
	const auto hit = castRay( world, fromCm, delta * ( 1.0f / dist ), dist - 2.0f, layerMask );
	return !hit.hit;
}

[[nodiscard]] inline bool
hasCapsuleClearanceAt( const engine::physics::collision::frontier::SceneQueryWorld& world, V3 feetPosCm,
					   float radiusCm, float halfHeightCm, uint32_t layerMask ) noexcept {
	using engine::physics::collision::frontier::CharacterCapsule;
	const float r = std::max( 2.0f, radiusCm );
	const float h = std::max( 1.0f, halfHeightCm );
	const float totalH = 2.0f * ( r + h );

	// Upward center ray quickly catches thin overhead beams/ceilings.
	const V3 rayOrigin = feetPosCm + V3{ 0.0f, 0.0f, std::min( r, 0.45f * totalH ) };
	const float rayDist = std::max( 1.0f, totalH - std::min( r, 0.45f * totalH ) + 1.5f );
	const auto upHit = castRay( world, rayOrigin, V3{ 0.0f, 0.0f, 1.0f }, rayDist, layerMask );
	if ( upHit.hit ) {
		return false;
	}

	// Exact capsule volume check lifted slightly off floor to avoid resting-ground false positives.
	CharacterCapsule cap{};
	cap.radiusCm = std::max( 1.0f, r - 0.75f );
	cap.halfHeightCm = std::max( 0.5f, h - 0.5f );
	cap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
	cap.centerCm = feetPosCm + V3{ 0.0f, 0.0f, r + h + 2.0f };
	return world.minDistanceToScene( cap, layerMask ) >= 0.0f;
}

[[nodiscard]] inline V3 closestPointOnSegment( V3 p, V3 a, V3 b, float& outT ) noexcept {
	const V3 ab = b - a;
	const float lenSq = simd_length_squared( ab );
	if ( !( lenSq > 1e-8f && std::isfinite( lenSq ) ) ) {
		outT = 0.0f;
		return a;
	}
	outT = std::clamp( simd_dot( p - a, ab ) / lenSq, 0.0f, 1.0f );
	return a + ab * outT;
}

} // namespace kinetic_parkour_detail

// ============================================================================
// 3. Strict Mirrored Configuration Schema
// (`Engine/Config/Character/kinetic_parkour_and_flow_config.json`)
// ============================================================================

struct KineticParkourAndFlowConfig {
	// Anchor & zipline registry pre-allocation and optional ceilings (0 = unbounded)
	uint32_t initialGrappleCapacity = 32u;
	uint32_t maxGrappleAnchors = 0u;
	uint32_t initialZiplineCapacity = 16u;
	uint32_t maxZiplines = 0u;

	// Load-balance & terrain footing parameters
	float postureStiffnessRadS2 = 28.0f;
	float postureDampingPerSec = 7.5f;
	float loadComHeightRisePerRatio = 0.22f;
	float loadTorqueAmplification = 0.85f;
	float loadPendulumGain = 0.65f;
	float braceCounterTorqueRadS2 = 18.0f;
	float braceSymStiffnessRadS2 = 24.0f;
	float braceSymDampingPerSec = 6.0f;
	float braceBothSpeedPenalty01 = 0.18f;
	float maxLateralTiltRad = 0.78f;
	float stumbleTiltThresholdRad = 0.42f;
	float stumbleInstabilityThreshold01 = 0.78f;
	float downhillBrakeSlopeDeg = 18.0f;
	float downhillSkidMinSpeedCmS = 220.0f;
	float mudDragPerCm = 0.035f;
	float wadingMaxSpeedPenalty01 = 0.58f;
	float loadSpeedPenaltyPerRatio = 0.34f;
	float loadCarryWorkCoeff = 0.42f;
	float terrainDragPowerPerKgMps = 4.8f;
	float bracePowerW = 22.0f;
	float balanceCorrectionPowerPerKg = 1.35f;

	// Prone & Crouch-Slide parameters
	float proneSpeedFractionOfWalk = 0.42f;
	float slideMinEntrySpeedCmS = 240.0f;
	float slideMinExitSpeedCmS = 95.0f;
	float slideEntryBoostScale = 1.12f;
	float slideFrictionDecelCmS2 = 460.0f;
	float slideMaxDurationSec = 1.35f;
	float slideClearanceHeightCm = 76.0f;
	float slideSteerRateRadS = 1.8f;

	// Wall-Run & Wall-Kick parameters
	float wallRunProbeDistCm = 48.0f;
	float wallRunWallOffsetCm = 6.0f;
	float wallRunMaxNormalZ = 0.25f;
	float wallRunMinEntrySpeedCmS = 260.0f;
	float wallRunMinMaintainSpeedCmS = 190.0f;
	float wallRunMinTangentDot = 0.35f;
	float wallRunMaxDurationSec = 1.65f;
	float wallRunInitialUpSpeedCmS = 175.0f;
	float wallRunGravityScale = 0.32f;
	float wallRunBodyBankRad = 0.42f;
	float wallKickAwaySpeedCmS = 430.0f;
	float wallKickUpSpeedCmS = 440.0f;
	float wallReattachCooldownSec = 0.28f;

	// Skill-Roll, Quick-180, Air-Dash, Enemy Vault-Over
	float skillRollMinImpactSpeedCmS = 420.0f;
	float skillRollDurationSec = 0.46f;
	float skillRollImpactToForwardRatio = 0.32f;
	float skillRollMaxImpactBonusCmS = 220.0f;
	float quickTurn180DurationSec = 0.16f;
	float airDashSpeedCmS = 980.0f;
	float airDashUpLiftCmS = 90.0f;
	float airDashCooldownSec = 0.65f;
	uint32_t airDashMaxCharges = 1u;
	float enemyVaultMaxRangeCm = 165.0f;
	float enemyVaultClearanceMarginCm = 28.0f;

	// Grapple Swing / Zip & Zipline
	float grappleMinFacingDot = 0.25f;
	float grappleMinRopeLengthCm = 140.0f;
	float grappleSwingPumpAccelCmS2 = 680.0f;
	float grappleReelSpeedCmS = 240.0f;
	float grappleReleaseTangentBoostCmS = 240.0f;
	float grappleReleaseUpBoostCmS = 310.0f;
	float grappleZipSpeedCmS = 1450.0f;
	float grappleZipArrivalRadiusCm = 75.0f;
	float ziplineMinSpeedCmS = 460.0f;
	float ziplineMaxSpeedCmS = 1350.0f;
	float ziplineHangClearanceCm = 18.0f;

	// Gliding, Swimming, and 3D Boosted Flight
	float glideMinHeightAboveGroundCm = 90.0f;
	float glideEntryMaxVerticalSpeedCmS = 120.0f;
	float glideCruiseSpeedCmS = 720.0f;
	float glideMaxAirspeedCmS = 1450.0f;
	float glideBaseSinkSpeedCmS = 185.0f;
	float glideDiveAccelCmS2 = 620.0f;
	float glideTurnRateRadS = 2.1f;
	float swimEntrySubmersionRatio = 0.62f;
	float swimExitSubmersionRatio = 0.48f;
	float swimSurfaceSpeedCmS = 215.0f;
	float swimSprintSpeedCmS = 325.0f;
	float swimBuoyancyStiffnessPerSec2 = 16.0f;
	float swimWaterDragPerSec = 3.8f;
	float boostFlightCruiseSpeedCmS = 1100.0f;
	float boostFlightVerticalSpeedCmS = 650.0f;
	float boostFlightAccelCmS2 = 2600.0f;
	float quickBoostImpulseCmS = 1650.0f;
	float quickBoostCooldownSec = 0.42f;
	float assaultBoostSpeedCmS = 2200.0f;

	// Chain composition & flow momentum
	float chainLookaheadHorizonSec = 0.42f;
	float flowDecayPerSec = 0.24f;
	float defaultHandoffBlendSec = 0.14f;
	float defaultInertializeHalfLifeSec = 0.09f;

	[[nodiscard]] bool operator==( const KineticParkourAndFlowConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<KineticParkourAndFlowConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		KineticParkourAndFlowConfig cfg{};

		cfg.initialGrappleCapacity = r.requireUintAtLeast( "initial_grapple_capacity", 0u );
		cfg.maxGrappleAnchors = r.requireUintAtLeast( "max_grapple_anchors", 0u );
		cfg.initialZiplineCapacity = r.requireUintAtLeast( "initial_zipline_capacity", 0u );
		cfg.maxZiplines = r.requireUintAtLeast( "max_ziplines", 0u );

		cfg.postureStiffnessRadS2 = r.requireFloatAtLeast( "posture_stiffness_rad_s2", 0.1f );
		cfg.postureDampingPerSec = r.requireFloatAtLeast( "posture_damping_per_sec", 0.0f );
		cfg.loadComHeightRisePerRatio = r.requireFloatAtLeast( "load_com_height_rise_per_ratio", 0.0f );
		cfg.loadTorqueAmplification = r.requireFloatAtLeast( "load_torque_amplification", 0.0f );
		cfg.loadPendulumGain = r.requireFloatAtLeast( "load_pendulum_gain", 0.0f );
		cfg.braceCounterTorqueRadS2 = r.requireFloatAtLeast( "brace_counter_torque_rad_s2", 0.0f );
		cfg.braceSymStiffnessRadS2 = r.requireFloatAtLeast( "brace_sym_stiffness_rad_s2", 0.0f );
		cfg.braceSymDampingPerSec = r.requireFloatAtLeast( "brace_sym_damping_per_sec", 0.0f );
		cfg.braceBothSpeedPenalty01 = r.requireFloat( "brace_both_speed_penalty_01", 0.0f, 0.85f );
		cfg.maxLateralTiltRad = r.requireFloat( "max_lateral_tilt_rad", 0.1f, 1.5f );
		cfg.stumbleTiltThresholdRad = r.requireFloat( "stumble_tilt_threshold_rad", 0.05f, 1.4f );
		cfg.stumbleInstabilityThreshold01 = r.requireFloat( "stumble_instability_threshold_01", 0.1f, 1.0f );
		cfg.downhillBrakeSlopeDeg = r.requireFloat( "downhill_brake_slope_deg", 1.0f, 75.0f );
		cfg.downhillSkidMinSpeedCmS = r.requireFloatAtLeast( "downhill_skid_min_speed_cm_s", 1.0f );
		cfg.mudDragPerCm = r.requireFloatAtLeast( "mud_drag_per_cm", 0.0f );
		cfg.wadingMaxSpeedPenalty01 = r.requireFloat( "wading_max_speed_penalty_01", 0.0f, 0.90f );
		cfg.loadSpeedPenaltyPerRatio = r.requireFloatAtLeast( "load_speed_penalty_per_ratio", 0.0f );
		cfg.loadCarryWorkCoeff = r.requireFloatAtLeast( "load_carry_work_coeff", 0.0f );
		cfg.terrainDragPowerPerKgMps = r.requireFloatAtLeast( "terrain_drag_power_per_kg_mps", 0.0f );
		cfg.bracePowerW = r.requireFloatAtLeast( "brace_power_w", 0.0f );
		cfg.balanceCorrectionPowerPerKg = r.requireFloatAtLeast( "balance_correction_power_per_kg", 0.0f );

		cfg.proneSpeedFractionOfWalk = r.requireFloat( "prone_speed_fraction_of_walk", 0.05f, 1.0f );
		cfg.slideMinEntrySpeedCmS = r.requireFloatAtLeast( "slide_min_entry_speed_cm_s", 1.0f );
		cfg.slideMinExitSpeedCmS = r.requireFloatAtLeast( "slide_min_exit_speed_cm_s", 1.0f );
		cfg.slideEntryBoostScale = r.requireFloat( "slide_entry_boost_scale", 0.5f, 2.5f );
		cfg.slideFrictionDecelCmS2 = r.requireFloatAtLeast( "slide_friction_decel_cm_s2", 1.0f );
		cfg.slideMaxDurationSec = r.requireFloatAtLeast( "slide_max_duration_sec", 0.1f );
		cfg.slideClearanceHeightCm = r.requireFloatAtLeast( "slide_clearance_height_cm", 10.0f );
		cfg.slideSteerRateRadS = r.requireFloatAtLeast( "slide_steer_rate_rad_s", 0.0f );

		cfg.wallRunProbeDistCm = r.requireFloatAtLeast( "wall_run_probe_dist_cm", 5.0f );
		cfg.wallRunWallOffsetCm = r.requireFloatAtLeast( "wall_run_wall_offset_cm", 0.0f );
		cfg.wallRunMaxNormalZ = r.requireFloat( "wall_run_max_normal_z", 0.01f, 0.75f );
		cfg.wallRunMinEntrySpeedCmS = r.requireFloatAtLeast( "wall_run_min_entry_speed_cm_s", 1.0f );
		cfg.wallRunMinMaintainSpeedCmS = r.requireFloatAtLeast( "wall_run_min_maintain_speed_cm_s", 1.0f );
		cfg.wallRunMinTangentDot = r.requireFloat( "wall_run_min_tangent_dot", 0.0f, 0.99f );
		cfg.wallRunMaxDurationSec = r.requireFloatAtLeast( "wall_run_max_duration_sec", 0.1f );
		cfg.wallRunInitialUpSpeedCmS = r.requireFloatAtLeast( "wall_run_initial_up_speed_cm_s", 0.0f );
		cfg.wallRunGravityScale = r.requireFloat( "wall_run_gravity_scale", 0.0f, 1.5f );
		cfg.wallRunBodyBankRad = r.requireFloat( "wall_run_body_bank_rad", 0.0f, 1.2f );
		cfg.wallKickAwaySpeedCmS = r.requireFloatAtLeast( "wall_kick_away_speed_cm_s", 1.0f );
		cfg.wallKickUpSpeedCmS = r.requireFloatAtLeast( "wall_kick_up_speed_cm_s", 1.0f );
		cfg.wallReattachCooldownSec = r.requireFloatAtLeast( "wall_reattach_cooldown_sec", 0.0f );

		cfg.skillRollMinImpactSpeedCmS = r.requireFloatAtLeast( "skill_roll_min_impact_speed_cm_s", 1.0f );
		cfg.skillRollDurationSec = r.requireFloatAtLeast( "skill_roll_duration_sec", 0.05f );
		cfg.skillRollImpactToForwardRatio = r.requireFloat( "skill_roll_impact_to_forward_ratio", 0.0f, 1.5f );
		cfg.skillRollMaxImpactBonusCmS = r.requireFloatAtLeast( "skill_roll_max_impact_bonus_cm_s", 0.0f );
		cfg.quickTurn180DurationSec = r.requireFloatAtLeast( "quick_turn_180_duration_sec", 0.02f );
		cfg.airDashSpeedCmS = r.requireFloatAtLeast( "air_dash_speed_cm_s", 10.0f );
		cfg.airDashUpLiftCmS = r.requireFloatAtLeast( "air_dash_up_lift_cm_s", 0.0f );
		cfg.airDashCooldownSec = r.requireFloatAtLeast( "air_dash_cooldown_sec", 0.0f );
		cfg.airDashMaxCharges = r.requireUintAtLeast( "air_dash_max_charges", 1u );
		cfg.enemyVaultMaxRangeCm = r.requireFloatAtLeast( "enemy_vault_max_range_cm", 10.0f );
		cfg.enemyVaultClearanceMarginCm = r.requireFloatAtLeast( "enemy_vault_clearance_margin_cm", 0.0f );

		cfg.grappleMinFacingDot = r.requireFloat( "grapple_min_facing_dot", -1.0f, 1.0f );
		cfg.grappleMinRopeLengthCm = r.requireFloatAtLeast( "grapple_min_rope_length_cm", 10.0f );
		cfg.grappleSwingPumpAccelCmS2 = r.requireFloatAtLeast( "grapple_swing_pump_accel_cm_s2", 0.0f );
		cfg.grappleReelSpeedCmS = r.requireFloatAtLeast( "grapple_reel_speed_cm_s", 0.0f );
		cfg.grappleReleaseTangentBoostCmS = r.requireFloatAtLeast( "grapple_release_tangent_boost_cm_s", 0.0f );
		cfg.grappleReleaseUpBoostCmS = r.requireFloatAtLeast( "grapple_release_up_boost_cm_s", 0.0f );
		cfg.grappleZipSpeedCmS = r.requireFloatAtLeast( "grapple_zip_speed_cm_s", 10.0f );
		cfg.grappleZipArrivalRadiusCm = r.requireFloatAtLeast( "grapple_zip_arrival_radius_cm", 5.0f );
		cfg.ziplineMinSpeedCmS = r.requireFloatAtLeast( "zipline_min_speed_cm_s", 10.0f );
		cfg.ziplineMaxSpeedCmS = r.requireFloatAtLeast( "zipline_max_speed_cm_s", 10.0f );
		cfg.ziplineHangClearanceCm = r.requireFloatAtLeast( "zipline_hang_clearance_cm", 0.0f );

		cfg.glideMinHeightAboveGroundCm = r.requireFloatAtLeast( "glide_min_height_above_ground_cm", 0.0f );
		cfg.glideEntryMaxVerticalSpeedCmS = r.requireFloatAtLeast( "glide_entry_max_vertical_speed_cm_s", -5000.0f );
		cfg.glideCruiseSpeedCmS = r.requireFloatAtLeast( "glide_cruise_speed_cm_s", 10.0f );
		cfg.glideMaxAirspeedCmS = r.requireFloatAtLeast( "glide_max_airspeed_cm_s", 10.0f );
		cfg.glideBaseSinkSpeedCmS = r.requireFloatAtLeast( "glide_base_sink_speed_cm_s", 1.0f );
		cfg.glideDiveAccelCmS2 = r.requireFloatAtLeast( "glide_dive_accel_cm_s2", 0.0f );
		cfg.glideTurnRateRadS = r.requireFloatAtLeast( "glide_turn_rate_rad_s", 0.05f );
		cfg.swimEntrySubmersionRatio = r.requireFloat( "swim_entry_submersion_ratio", 0.1f, 0.98f );
		cfg.swimExitSubmersionRatio = r.requireFloat( "swim_exit_submersion_ratio", 0.05f, 0.95f );
		cfg.swimSurfaceSpeedCmS = r.requireFloatAtLeast( "swim_surface_speed_cm_s", 10.0f );
		cfg.swimSprintSpeedCmS = r.requireFloatAtLeast( "swim_sprint_speed_cm_s", 10.0f );
		cfg.swimBuoyancyStiffnessPerSec2 = r.requireFloatAtLeast( "swim_buoyancy_stiffness_per_sec2", 0.1f );
		cfg.swimWaterDragPerSec = r.requireFloatAtLeast( "swim_water_drag_per_sec", 0.1f );
		cfg.boostFlightCruiseSpeedCmS = r.requireFloatAtLeast( "boost_flight_cruise_speed_cm_s", 10.0f );
		cfg.boostFlightVerticalSpeedCmS = r.requireFloatAtLeast( "boost_flight_vertical_speed_cm_s", 10.0f );
		cfg.boostFlightAccelCmS2 = r.requireFloatAtLeast( "boost_flight_accel_cm_s2", 10.0f );
		cfg.quickBoostImpulseCmS = r.requireFloatAtLeast( "quick_boost_impulse_cm_s", 10.0f );
		cfg.quickBoostCooldownSec = r.requireFloatAtLeast( "quick_boost_cooldown_sec", 0.0f );
		cfg.assaultBoostSpeedCmS = r.requireFloatAtLeast( "assault_boost_speed_cm_s", 10.0f );

		cfg.chainLookaheadHorizonSec = r.requireFloatAtLeast( "chain_lookahead_horizon_sec", 0.02f );
		cfg.flowDecayPerSec = r.requireFloatAtLeast( "flow_decay_per_sec", 0.0f );
		cfg.defaultHandoffBlendSec = r.requireFloatAtLeast( "default_handoff_blend_sec", 0.01f );
		cfg.defaultInertializeHalfLifeSec = r.requireFloatAtLeast( "default_inertialize_half_life_sec", 0.01f );

		// Cross-field physical invariants
		if ( r.ok() && cfg.stumbleTiltThresholdRad > cfg.maxLateralTiltRad ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "stumble_tilt_threshold_rad",
					"stumble_tilt_threshold_rad must be <= max_lateral_tilt_rad" );
		}
		if ( r.ok() && cfg.slideMinExitSpeedCmS > cfg.slideMinEntrySpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "slide_min_exit_speed_cm_s",
					"slide_min_exit_speed_cm_s must be <= slide_min_entry_speed_cm_s" );
		}
		if ( r.ok() && cfg.wallRunMinMaintainSpeedCmS > cfg.wallRunMinEntrySpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "wall_run_min_maintain_speed_cm_s",
					"wall_run_min_maintain_speed_cm_s must be <= wall_run_min_entry_speed_cm_s" );
		}
		if ( r.ok() && cfg.ziplineMinSpeedCmS > cfg.ziplineMaxSpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "zipline_min_speed_cm_s",
					"zipline_min_speed_cm_s must be <= zipline_max_speed_cm_s" );
		}
		if ( r.ok() && cfg.glideCruiseSpeedCmS > cfg.glideMaxAirspeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "glide_cruise_speed_cm_s",
					"glide_cruise_speed_cm_s must be <= glide_max_airspeed_cm_s" );
		}
		if ( r.ok() && cfg.swimExitSubmersionRatio >= cfg.swimEntrySubmersionRatio ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "swim_exit_submersion_ratio",
					"swim_exit_submersion_ratio must be strictly less than swim_entry_submersion_ratio" );
		}
		if ( r.ok() && cfg.swimSurfaceSpeedCmS > cfg.swimSprintSpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "swim_surface_speed_cm_s",
					"swim_surface_speed_cm_s must be <= swim_sprint_speed_cm_s" );
		}
		if ( r.ok() && cfg.boostFlightCruiseSpeedCmS > cfg.assaultBoostSpeedCmS ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "boost_flight_cruise_speed_cm_s",
					"boost_flight_cruise_speed_cm_s must be <= assault_boost_speed_cm_s" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<KineticParkourAndFlowConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<KineticParkourAndFlowConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const KineticParkourAndFlowConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<KineticParkourAndFlowConfig>( "Character/KineticParkourAndFlow" );
	}
};

// ============================================================================
// 4. Orthogonal Momentum-Flow <-> Mastery-Timing Agency Profile
// ============================================================================

struct TimingEvalResult {
	bool accepted = false;
	ParkourTimingGrade grade = ParkourTimingGrade::None;
	float momentumRetention01 = 0.0f;
	float speedBoostFactor = 1.0f;
	float metabolicScale = 1.0f;

	[[nodiscard]] bool operator==( const TimingEvalResult& ) const noexcept = default;
};

struct ParkourAgencyProfile {
	ParkourTriggerPolicy vaultPolicy = ParkourTriggerPolicy::BufferedIntent;
	ParkourTriggerPolicy wallRunPolicy = ParkourTriggerPolicy::BufferedIntent;
	ParkourTriggerPolicy wallKickPolicy = ParkourTriggerPolicy::PrecisionTimed;
	ParkourTriggerPolicy skillRollPolicy = ParkourTriggerPolicy::PrecisionTimed;
	ParkourTriggerPolicy ledgeCatchPolicy = ParkourTriggerPolicy::AutoFlow;
	ParkourTriggerPolicy grapplePolicy = ParkourTriggerPolicy::BufferedIntent;

	float masteryPerfectWindowSec = 0.09f;
	float cleanWindowSec = 0.18f;
	float assistedFallbackRetention01 = 0.78f;
	float standardRetention01 = 0.88f;
	float cleanRetention01 = 0.96f;
	float perfectMasteryRetention01 = 1.04f;
	float perfectMasterySpeedBoost01 = 0.12f;
	float perfectMasteryMetabolicDiscount01 = 0.18f;
	float chainLookaheadNormalizedTime = 0.60f;

	[[nodiscard]] bool operator==( const ParkourAgencyProfile& ) const noexcept = default;

	[[nodiscard]] static constexpr ParkourAgencyProfile momentumFlow() noexcept {
		ParkourAgencyProfile p{};
		p.vaultPolicy = ParkourTriggerPolicy::AutoFlow;
		p.wallRunPolicy = ParkourTriggerPolicy::AutoFlow;
		p.wallKickPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.skillRollPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.ledgeCatchPolicy = ParkourTriggerPolicy::AutoFlow;
		p.grapplePolicy = ParkourTriggerPolicy::AutoFlow;
		p.masteryPerfectWindowSec = 0.12f;
		p.cleanWindowSec = 0.24f;
		p.assistedFallbackRetention01 = 0.86f;
		p.standardRetention01 = 0.92f;
		p.cleanRetention01 = 0.98f;
		p.perfectMasteryRetention01 = 1.06f;
		p.perfectMasterySpeedBoost01 = 0.14f;
		p.perfectMasteryMetabolicDiscount01 = 0.20f;
		p.chainLookaheadNormalizedTime = 0.55f;
		return p;
	}

	[[nodiscard]] static constexpr ParkourAgencyProfile balancedHybrid() noexcept {
		ParkourAgencyProfile p{};
		p.vaultPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.wallRunPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.wallKickPolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.skillRollPolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.ledgeCatchPolicy = ParkourTriggerPolicy::AutoFlow;
		p.grapplePolicy = ParkourTriggerPolicy::BufferedIntent;
		p.masteryPerfectWindowSec = 0.09f;
		p.cleanWindowSec = 0.18f;
		p.assistedFallbackRetention01 = 0.78f;
		p.standardRetention01 = 0.88f;
		p.cleanRetention01 = 0.96f;
		p.perfectMasteryRetention01 = 1.04f;
		p.perfectMasterySpeedBoost01 = 0.12f;
		p.perfectMasteryMetabolicDiscount01 = 0.18f;
		p.chainLookaheadNormalizedTime = 0.60f;
		return p;
	}

	[[nodiscard]] static constexpr ParkourAgencyProfile masteryPrecision() noexcept {
		ParkourAgencyProfile p{};
		p.vaultPolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.wallRunPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.wallKickPolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.skillRollPolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.ledgeCatchPolicy = ParkourTriggerPolicy::BufferedIntent;
		p.grapplePolicy = ParkourTriggerPolicy::PrecisionTimed;
		p.masteryPerfectWindowSec = 0.065f;
		p.cleanWindowSec = 0.14f;
		p.assistedFallbackRetention01 = 0.68f;
		p.standardRetention01 = 0.86f;
		p.cleanRetention01 = 0.97f;
		p.perfectMasteryRetention01 = 1.10f;
		p.perfectMasterySpeedBoost01 = 0.18f;
		p.perfectMasteryMetabolicDiscount01 = 0.25f;
		p.chainLookaheadNormalizedTime = 0.65f;
		return p;
	}

	[[nodiscard]] TimingEvalResult evaluateTiming( ParkourTriggerPolicy policy, float absTimingErrorSec,
												   bool inputPressed, bool flowHeld ) const noexcept {
		TimingEvalResult out{};
		const float err = std::isfinite( absTimingErrorSec ) ? std::fabs( absTimingErrorSec ) : 1e6f;
		const float perfectWin = std::max( 0.005f, masteryPerfectWindowSec );
		const float cleanWin = std::max( perfectWin, cleanWindowSec );
		const float precisionMaxWin = cleanWin * 1.50f;
		const float boostMax = std::clamp( perfectMasterySpeedBoost01, 0.0f, 1.0f );
		const float discMax = std::clamp( perfectMasteryMetabolicDiscount01, 0.0f, 0.75f );

		auto makePerfect = [&]() noexcept {
			out.accepted = true;
			out.grade = ParkourTimingGrade::PerfectMastery;
			out.momentumRetention01 = std::max( 0.0f, perfectMasteryRetention01 );
			out.speedBoostFactor = 1.0f + boostMax;
			out.metabolicScale = 1.0f - discMax;
			return out;
		};
		auto makeClean = [&]() noexcept {
			out.accepted = true;
			out.grade = ParkourTimingGrade::Clean;
			out.momentumRetention01 = std::max( 0.0f, cleanRetention01 );
			out.speedBoostFactor = 1.0f + 0.45f * boostMax;
			out.metabolicScale = 1.0f - 0.45f * discMax;
			return out;
		};
		auto makeStandard = [&]() noexcept {
			out.accepted = true;
			out.grade = ParkourTimingGrade::Standard;
			out.momentumRetention01 = std::max( 0.0f, standardRetention01 );
			out.speedBoostFactor = 1.0f;
			out.metabolicScale = 1.0f;
			return out;
		};
		auto makeAssisted = [&]() noexcept {
			out.accepted = true;
			out.grade = ParkourTimingGrade::Assisted;
			out.momentumRetention01 = std::max( 0.0f, assistedFallbackRetention01 );
			out.speedBoostFactor = 1.0f;
			out.metabolicScale = 1.06f;
			return out;
		};

		switch ( policy ) {
			case ParkourTriggerPolicy::AutoFlow:
				if ( inputPressed ) {
					if ( err <= perfectWin ) {
						return makePerfect();
					}
					if ( err <= cleanWin ) {
						return makeClean();
					}
					return makeStandard();
				}
				if ( flowHeld ) {
					return makeAssisted();
				}
				return out;

			case ParkourTriggerPolicy::BufferedIntent:
				if ( !inputPressed ) {
					return out;
				}
				if ( err <= perfectWin ) {
					return makePerfect();
				}
				if ( err <= cleanWin ) {
					return makeClean();
				}
				return makeStandard();

			case ParkourTriggerPolicy::PrecisionTimed:
				if ( !inputPressed || err > precisionMaxWin ) {
					return out;
				}
				if ( err <= perfectWin ) {
					return makePerfect();
				}
				if ( err <= cleanWin ) {
					return makeClean();
				}
				return makeStandard();
		}
		return out;
	}
};

// ============================================================================
// 5. Capability-Gated Archetype Profile & Analytical Self-Derivation
// ============================================================================

struct CharacterCapabilities {
	bool canCrouch = true;
	bool canProne = false;
	bool canSlide = true;
	bool canVault = true;
	bool canMantle = true;
	bool canLedgeHang = true;
	bool canClimbLadder = true;
	bool canWallRun = false;
	bool canWallKick = false;
	bool canSkillRoll = true;
	bool canQuickTurn180 = true;
	bool canAirDash = false;
	bool canGrappleSwing = false;
	bool canGrappleZip = false;
	bool canZipline = true;
	bool canSwim = true;
	bool canGlide = false;
	bool canBoostFlight = false;
	bool canEnemyVaultOver = false;
	bool useQuickstepWhenLockedOn = true;

	[[nodiscard]] bool operator==( const CharacterCapabilities& ) const noexcept = default;
};

struct CharacterArchetypeProfile {
	// Observable physical dimensions & mass
	float standingHeightCm = 168.0f;
	float crouchedHeightCm = 116.0f;
	float proneHeightCm = 52.0f;
	float capsuleRadiusCm = 26.0f;
	float bodyMassKg = 60.0f;
	float carriedMassKg = 0.0f;

	// Observable locomotion speeds & ballistic jump targets
	float walkSpeedCmS = 140.0f;
	float jogSpeedCmS = 280.0f;
	float runSpeedCmS = 440.0f;
	float dashSpeedCmS = 620.0f;
	float jumpApexHeightCm = 110.0f;
	float timeToJumpApexSec = 0.47f;
	float stoppingDistanceCm = 35.0f;
	float turnResponsiveness01 = 0.62f;

	// Per-limb physiological capacity floors [0, 1] for traversal gating
	float perLimbHaulLegMin01 = 0.18f;
	float perLimbHaulHandMin01 = 0.20f;
	float perLimbGripMin01 = 0.15f;
	float perLimbVaultMin01 = 0.12f;

	LocomotionResponseMode responseMode = LocomotionResponseMode::WeightedRealistic;
	CharacterCapabilities capabilities{};
	ParkourAgencyProfile agency = ParkourAgencyProfile::balancedHybrid();

	[[nodiscard]] bool operator==( const CharacterArchetypeProfile& ) const noexcept = default;

	// Analytically derives capsule dimensions, anthropometrics, speeds, and exact ballistic takeoff velocity
	// (`v0 = 2 * H / T`) from observable physical dimensions and jump targets.
	[[nodiscard]] CharacterBodySpec deriveBodySpec() const noexcept {
		CharacterBodySpec spec{};
		const float r = std::max( 5.0f, kinetic_parkour_detail::sanitizeFinite( capsuleRadiusCm, 26.0f ) );
		const float standH =
			std::max( 2.0f * r + 2.0f, kinetic_parkour_detail::sanitizeFinite( standingHeightCm, 168.0f ) );
		const float crouchH = std::clamp( kinetic_parkour_detail::sanitizeFinite( crouchedHeightCm, 116.0f ),
										  2.0f * r + 1.0f, standH );

		spec.capsuleRadiusCm = r;
		spec.standingHalfHeightCm = std::max( 1.0f, 0.5f * standH - r );
		spec.crouchedHalfHeightCm = std::max( 1.0f, 0.5f * crouchH - r );
		spec.eyeHeightStandingCm = standH * 0.915f;
		spec.eyeHeightCrouchedCm = crouchH * 0.845f;
		spec.shoulderWidthCm = std::clamp( standH * 0.226f, r * 1.15f, standH * 0.45f );
		spec.armReachUpCm = standH * 1.22f;
		spec.handGripRadiusCm = std::clamp( standH * 0.030f, 3.0f, 35.0f );

		spec.bodyMassKg = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( bodyMassKg, 60.0f ) );
		spec.carriedMassKg = std::max( 0.0f, kinetic_parkour_detail::sanitizeFinite( carriedMassKg, 0.0f ) );

		spec.walkSpeedCmS = std::max( 10.0f, kinetic_parkour_detail::sanitizeFinite( walkSpeedCmS, 140.0f ) );
		spec.jogSpeedCmS =
			std::max( spec.walkSpeedCmS, kinetic_parkour_detail::sanitizeFinite( jogSpeedCmS, 280.0f ) );
		spec.runSpeedCmS =
			std::max( spec.jogSpeedCmS, kinetic_parkour_detail::sanitizeFinite( runSpeedCmS, 440.0f ) );
		spec.dashSpeedCmS =
			std::max( spec.runSpeedCmS, kinetic_parkour_detail::sanitizeFinite( dashSpeedCmS, 620.0f ) );
		spec.crouchSpeedCmS = std::max( 10.0f, spec.walkSpeedCmS * 0.82f );

		const float apexH = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( jumpApexHeightCm, 110.0f ) );
		const float tApex = std::max( 0.05f, kinetic_parkour_detail::sanitizeFinite( timeToJumpApexSec, 0.47f ) );
		spec.jumpTakeoffSpeedCmS = ( 2.0f * apexH ) / tApex;

		const float loadRatio = spec.carriedMassKg / spec.bodyMassKg;
		const float agileScale = std::clamp( 1.0f / ( 1.0f + 0.35f * loadRatio ), 0.45f, 1.0f );
		spec.climbSpeedCmS = std::max( 45.0f, spec.walkSpeedCmS * 0.96f * agileScale );
		spec.shimmySpeedCmS = std::max( 35.0f, spec.walkSpeedCmS * 0.68f * agileScale );
		spec.rollDistanceCm = std::clamp( spec.runSpeedCmS * 0.52f * agileScale, 90.0f, 600.0f );
		spec.rollDurationSec =
			std::clamp( spec.rollDistanceCm / std::max( 120.0f, spec.runSpeedCmS * 0.93f ), 0.28f, 0.95f );
		spec.sidestepDistanceCm = std::clamp( spec.runSpeedCmS * 0.285f * agileScale, 60.0f, 400.0f );
		spec.sidestepDurationSec =
			std::clamp( spec.sidestepDistanceCm / std::max( 100.0f, spec.runSpeedCmS * 0.84f ), 0.18f, 0.70f );
		spec.backstepDistanceCm = std::clamp( spec.runSpeedCmS * 0.33f * agileScale, 70.0f, 450.0f );
		spec.backstepDurationSec =
			std::clamp( spec.backstepDistanceCm / std::max( 100.0f, spec.runSpeedCmS * 0.86f ), 0.20f, 0.75f );
		return spec;
	}

	// Analytically populates CharacterMovementControllerConfig from jump kinematics (`g = 2 * H / T^2`),
	// stopping distance (`a_decel = v_run^2 / (2 * d_stop)`), mass inertia, and LocomotionResponseMode.
	void applyToMovementConfig( CharacterMovementControllerConfig& outCfg ) const noexcept {
		const float apexH = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( jumpApexHeightCm, 110.0f ) );
		const float tApex = std::max( 0.05f, kinetic_parkour_detail::sanitizeFinite( timeToJumpApexSec, 0.47f ) );
		const float g = ( 2.0f * apexH ) / ( tApex * tApex );
		const float vRun = std::max( 20.0f, kinetic_parkour_detail::sanitizeFinite( runSpeedCmS, 440.0f ) );
		const float dStop = std::max( 5.0f, kinetic_parkour_detail::sanitizeFinite( stoppingDistanceCm, 35.0f ) );
		const float resp = std::clamp( kinetic_parkour_detail::sanitizeFinite( turnResponsiveness01, 0.62f ), 0.05f, 1.0f );
		const float bMass = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( bodyMassKg, 60.0f ) );
		const float cMass = std::max( 0.0f, kinetic_parkour_detail::sanitizeFinite( carriedMassKg, 0.0f ) );
		const float loadRatio = cMass / bMass;
		const float inertiaDamp = 1.0f / ( 1.0f + 0.45f * loadRatio );

		const bool responsiveAlt = ( responseMode == LocomotionResponseMode::ResponsiveAlternative );
		const float accelModeMul = responsiveAlt ? 1.45f : 1.0f;
		const float decelModeMul = responsiveAlt ? 1.55f : 1.0f;
		const float turnModeMul = responsiveAlt ? 1.65f : 1.0f;
		const float airModeMul = responsiveAlt ? 1.35f : 1.0f;

		const float baseDecel = ( vRun * vRun ) / ( 2.0f * dStop );
		outCfg.gravityCmS2 = g;
		outCfg.groundDecelCmS2 = std::max( 50.0f, baseDecel * decelModeMul * inertiaDamp );
		outCfg.groundAccelCmS2 =
			std::max( 50.0f, baseDecel * ( 0.70f + 0.40f * resp ) * accelModeMul * inertiaDamp );
		outCfg.crouchAccelCmS2 = std::max( 40.0f, outCfg.groundAccelCmS2 * 0.68f );
		outCfg.turnRateRadPerSec =
			std::clamp( ( 4.0f + 12.0f * resp ) * turnModeMul * std::sqrt( inertiaDamp ), 1.5f, 34.0f );
		outCfg.airControlFactor = std::clamp( ( 0.22f + 0.34f * resp ) * airModeMul, 0.10f, 0.95f );
		outCfg.pivotTurnAngleRad = responsiveAlt ? 2.60f : 2.15f;
		outCfg.hardLandingSpeedCmS =
			std::max( 300.0f, std::sqrt( 2.0f * g * std::max( 180.0f, apexH * 2.4f ) ) );
		outCfg.terminalFallSpeedCmS = std::max( outCfg.hardLandingSpeedCmS * 2.0f, 3.2f * g );
	}

	[[nodiscard]] CharacterMovementControllerConfig
	deriveMovementConfig( const CharacterMovementControllerConfig& baseCfg = {} ) const noexcept {
		CharacterMovementControllerConfig cfg = baseCfg;
		applyToMovementConfig( cfg );
		return cfg;
	}

	// ---- Ready-to-play named archetype presets ----

	[[nodiscard]] static constexpr CharacterArchetypeProfile agileDancer() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 168.0f;
		p.crouchedHeightCm = 112.0f;
		p.proneHeightCm = 48.0f;
		p.capsuleRadiusCm = 24.0f;
		p.bodyMassKg = 56.0f;
		p.carriedMassKg = 2.0f;
		p.walkSpeedCmS = 148.0f;
		p.jogSpeedCmS = 300.0f;
		p.runSpeedCmS = 470.0f;
		p.dashSpeedCmS = 650.0f;
		p.jumpApexHeightCm = 118.0f;
		p.timeToJumpApexSec = 0.48f;
		p.stoppingDistanceCm = 32.0f;
		p.turnResponsiveness01 = 0.80f;
		p.perLimbHaulLegMin01 = 0.14f;
		p.perLimbHaulHandMin01 = 0.18f;
		p.perLimbGripMin01 = 0.14f;
		p.perLimbVaultMin01 = 0.10f;
		p.responseMode = LocomotionResponseMode::WeightedRealistic;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = false;
		p.capabilities.canSkillRoll = true;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = false;
		p.capabilities.canGrappleZip = false;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = false;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::balancedHybrid();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile stealthAssassin() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 172.0f;
		p.crouchedHeightCm = 108.0f;
		p.proneHeightCm = 46.0f;
		p.capsuleRadiusCm = 25.0f;
		p.bodyMassKg = 66.0f;
		p.carriedMassKg = 5.0f;
		p.walkSpeedCmS = 145.0f;
		p.jogSpeedCmS = 295.0f;
		p.runSpeedCmS = 485.0f;
		p.dashSpeedCmS = 660.0f;
		p.jumpApexHeightCm = 122.0f;
		p.timeToJumpApexSec = 0.49f;
		p.stoppingDistanceCm = 34.0f;
		p.turnResponsiveness01 = 0.76f;
		p.perLimbHaulLegMin01 = 0.15f;
		p.perLimbHaulHandMin01 = 0.15f;
		p.perLimbGripMin01 = 0.12f;
		p.perLimbVaultMin01 = 0.10f;
		p.responseMode = LocomotionResponseMode::WeightedRealistic;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = true;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = true;
		p.capabilities.canSkillRoll = true;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = true;
		p.capabilities.canGrappleZip = true;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = true;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::balancedHybrid();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile samuraiDuelist() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 178.0f;
		p.crouchedHeightCm = 118.0f;
		p.proneHeightCm = 54.0f;
		p.capsuleRadiusCm = 27.0f;
		p.bodyMassKg = 76.0f;
		p.carriedMassKg = 12.0f;
		p.walkSpeedCmS = 142.0f;
		p.jogSpeedCmS = 285.0f;
		p.runSpeedCmS = 460.0f;
		p.dashSpeedCmS = 640.0f;
		p.jumpApexHeightCm = 112.0f;
		p.timeToJumpApexSec = 0.46f;
		p.stoppingDistanceCm = 30.0f;
		p.turnResponsiveness01 = 0.84f;
		p.perLimbHaulLegMin01 = 0.16f;
		p.perLimbHaulHandMin01 = 0.16f;
		p.perLimbGripMin01 = 0.14f;
		p.perLimbVaultMin01 = 0.12f;
		p.responseMode = LocomotionResponseMode::ResponsiveAlternative;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = true;
		p.capabilities.canSkillRoll = true;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = true;
		p.capabilities.canGrappleZip = true;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = false;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::masteryPrecision();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile kineticParkourRunner() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 170.0f;
		p.crouchedHeightCm = 106.0f;
		p.proneHeightCm = 48.0f;
		p.capsuleRadiusCm = 24.0f;
		p.bodyMassKg = 60.0f;
		p.carriedMassKg = 1.5f;
		p.walkSpeedCmS = 155.0f;
		p.jogSpeedCmS = 330.0f;
		p.runSpeedCmS = 540.0f;
		p.dashSpeedCmS = 720.0f;
		p.jumpApexHeightCm = 135.0f;
		p.timeToJumpApexSec = 0.50f;
		p.stoppingDistanceCm = 36.0f;
		p.turnResponsiveness01 = 0.88f;
		p.perLimbHaulLegMin01 = 0.12f;
		p.perLimbHaulHandMin01 = 0.14f;
		p.perLimbGripMin01 = 0.12f;
		p.perLimbVaultMin01 = 0.08f;
		p.responseMode = LocomotionResponseMode::ResponsiveAlternative;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = true;
		p.capabilities.canWallKick = true;
		p.capabilities.canSkillRoll = true;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = true;
		p.capabilities.canGrappleSwing = true;
		p.capabilities.canGrappleZip = false;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = true;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::momentumFlow();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile predatorBrawler() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 188.0f;
		p.crouchedHeightCm = 124.0f;
		p.proneHeightCm = 58.0f;
		p.capsuleRadiusCm = 30.0f;
		p.bodyMassKg = 95.0f;
		p.carriedMassKg = 12.0f;
		p.walkSpeedCmS = 148.0f;
		p.jogSpeedCmS = 295.0f;
		p.runSpeedCmS = 475.0f;
		p.dashSpeedCmS = 640.0f;
		p.jumpApexHeightCm = 120.0f;
		p.timeToJumpApexSec = 0.48f;
		p.stoppingDistanceCm = 34.0f;
		p.turnResponsiveness01 = 0.82f;
		p.perLimbHaulLegMin01 = 0.15f;
		p.perLimbHaulHandMin01 = 0.14f;
		p.perLimbGripMin01 = 0.12f;
		p.perLimbVaultMin01 = 0.10f;
		p.responseMode = LocomotionResponseMode::ResponsiveAlternative;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = false;
		p.capabilities.canSkillRoll = true;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = true;
		p.capabilities.canGrappleZip = true;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = true;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = true;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::balancedHybrid();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile heavyLoadCarrier() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 180.0f;
		p.crouchedHeightCm = 124.0f;
		p.proneHeightCm = 62.0f;
		p.capsuleRadiusCm = 29.0f;
		p.bodyMassKg = 80.0f;
		p.carriedMassKg = 45.0f;
		p.walkSpeedCmS = 125.0f;
		p.jogSpeedCmS = 235.0f;
		p.runSpeedCmS = 355.0f;
		p.dashSpeedCmS = 440.0f;
		p.jumpApexHeightCm = 78.0f;
		p.timeToJumpApexSec = 0.42f;
		p.stoppingDistanceCm = 72.0f;
		p.turnResponsiveness01 = 0.42f;
		p.perLimbHaulLegMin01 = 0.28f;
		p.perLimbHaulHandMin01 = 0.30f;
		p.perLimbGripMin01 = 0.25f;
		p.perLimbVaultMin01 = 0.25f;
		p.responseMode = LocomotionResponseMode::WeightedRealistic;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = false;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = true;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = false;
		p.capabilities.canSkillRoll = false;
		p.capabilities.canQuickTurn180 = false;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = false;
		p.capabilities.canGrappleZip = false;
		p.capabilities.canZipline = true;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = false;
		p.capabilities.useQuickstepWhenLockedOn = false;
		p.agency = ParkourAgencyProfile::balancedHybrid();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile boostedMechFrame() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 950.0f;
		p.crouchedHeightCm = 720.0f;
		p.proneHeightCm = 480.0f;
		p.capsuleRadiusCm = 115.0f;
		p.bodyMassKg = 42000.0f;
		p.carriedMassKg = 6000.0f;
		p.walkSpeedCmS = 520.0f;
		p.jogSpeedCmS = 980.0f;
		p.runSpeedCmS = 1600.0f;
		p.dashSpeedCmS = 3200.0f;
		p.jumpApexHeightCm = 600.0f;
		p.timeToJumpApexSec = 0.78f;
		p.stoppingDistanceCm = 220.0f;
		p.turnResponsiveness01 = 0.90f;
		p.perLimbHaulLegMin01 = 0.10f;
		p.perLimbHaulHandMin01 = 0.10f;
		p.perLimbGripMin01 = 0.10f;
		p.perLimbVaultMin01 = 0.10f;
		p.responseMode = LocomotionResponseMode::ResponsiveAlternative;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = false;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = true;
		p.capabilities.canVault = false;
		p.capabilities.canMantle = false;
		p.capabilities.canLedgeHang = false;
		p.capabilities.canClimbLadder = false;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = true;
		p.capabilities.canSkillRoll = false;
		p.capabilities.canQuickTurn180 = true;
		p.capabilities.canAirDash = true;
		p.capabilities.canGrappleSwing = false;
		p.capabilities.canGrappleZip = false;
		p.capabilities.canZipline = false;
		p.capabilities.canSwim = false;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = true;
		p.capabilities.canEnemyVaultOver = false;
		p.capabilities.useQuickstepWhenLockedOn = true;
		p.agency = ParkourAgencyProfile::masteryPrecision();
		return p;
	}

	[[nodiscard]] static constexpr CharacterArchetypeProfile genericHumanoidNpc() noexcept {
		CharacterArchetypeProfile p{};
		p.standingHeightCm = 175.0f;
		p.crouchedHeightCm = 118.0f;
		p.proneHeightCm = 54.0f;
		p.capsuleRadiusCm = 26.0f;
		p.bodyMassKg = 72.0f;
		p.carriedMassKg = 0.0f;
		p.walkSpeedCmS = 135.0f;
		p.jogSpeedCmS = 265.0f;
		p.runSpeedCmS = 410.0f;
		p.dashSpeedCmS = 520.0f;
		p.jumpApexHeightCm = 95.0f;
		p.timeToJumpApexSec = 0.45f;
		p.stoppingDistanceCm = 44.0f;
		p.turnResponsiveness01 = 0.58f;
		p.perLimbHaulLegMin01 = 0.22f;
		p.perLimbHaulHandMin01 = 0.24f;
		p.perLimbGripMin01 = 0.20f;
		p.perLimbVaultMin01 = 0.18f;
		p.responseMode = LocomotionResponseMode::WeightedRealistic;
		p.capabilities = CharacterCapabilities{};
		p.capabilities.canCrouch = true;
		p.capabilities.canProne = false;
		p.capabilities.canSlide = false;
		p.capabilities.canVault = true;
		p.capabilities.canMantle = true;
		p.capabilities.canLedgeHang = false;
		p.capabilities.canClimbLadder = true;
		p.capabilities.canWallRun = false;
		p.capabilities.canWallKick = false;
		p.capabilities.canSkillRoll = false;
		p.capabilities.canQuickTurn180 = false;
		p.capabilities.canAirDash = false;
		p.capabilities.canGrappleSwing = false;
		p.capabilities.canGrappleZip = false;
		p.capabilities.canZipline = false;
		p.capabilities.canSwim = true;
		p.capabilities.canGlide = false;
		p.capabilities.canBoostFlight = false;
		p.capabilities.canEnemyVaultOver = false;
		p.capabilities.useQuickstepWhenLockedOn = false;
		p.agency = ParkourAgencyProfile::balancedHybrid();
		return p;
	}
};

// ============================================================================
// 6. Terrain Surface & Carried-Mass Load-Balance Footing Solver
// ============================================================================

struct TerrainSurfaceState {
	float frictionCoeff = 1.0f;   // 1.0 dry stone, 0.45 wet stone, 0.30 mud/ice
	float wetness01 = 0.0f;       // [0, 1] surface slickness
	float mudDepthCm = 0.0f;      // Soft mud/snow sink depth in cm
	float waterDepthCm = 0.0f;    // Water column depth above footing surface
	float waterSurfaceZCm = 0.0f; // World Z of water plane
	bool hasWater = false;

	[[nodiscard]] bool operator==( const TerrainSurfaceState& ) const noexcept = default;
};

struct LoadBalanceInput {
	CharacterBodySpec body{};
	TerrainSurfaceState terrain{};
	V3 velocityCmS{};
	V3 accelCmS2{};
	float yawRad = 0.0f;
	V3 groundNormal{ 0.0f, 0.0f, 1.0f };
	float braceLeft01 = 0.0f;
	float braceRight01 = 0.0f;
	float dtSec = 0.0166667f;
};

struct LoadBalanceState {
	float lateralTiltRad = 0.0f;      // +right, -left
	float lateralTiltVelRadS = 0.0f;
	float pitchLeanRad = 0.0f;        // +forward lean, -backward heel-brake lean
	float instability01 = 0.0f;
	float braceLeft01 = 0.0f;
	float braceRight01 = 0.0f;
	float effectiveSpeedScale01 = 1.0f;
	float tractionSlip01 = 0.0f;
	bool stumbleStepRequired = false;
	bool downhillSkidding = false;
	V2 stumbleRecoveryDirXY{};
	float extraMetabolicPowerW = 0.0f;
};

class LoadBalanceAndFootingSolver {
	KineticParkourAndFlowConfig cfg_{};
	LoadBalanceState state_{};

public:
	explicit LoadBalanceAndFootingSolver( const KineticParkourAndFlowConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const KineticParkourAndFlowConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const KineticParkourAndFlowConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const LoadBalanceState& state() const noexcept { return state_; }

	void reset() noexcept { state_ = LoadBalanceState{}; }

	const LoadBalanceState& step( const CharacterBodySpec& body, const TerrainSurfaceState& terrain,
								  V3 velocityCmS, V3 accelCmS2, float yawRad, V3 groundNormal,
								  float braceLeft01, float braceRight01, float dtSec ) noexcept {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return state_;
		}
		const float dt = std::min( dtSec, 0.05f );
		const float gMps2 = kinetic_parkour_detail::kStdGravityCmS2 * 0.01f;

		const float bodyMass = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( body.bodyMassKg, 60.0f ) );
		const float carriedMass =
			std::max( 0.0f, kinetic_parkour_detail::sanitizeFinite( body.carriedMassKg, 0.0f ) );
		const float totalMass = bodyMass + carriedMass;
		const float loadRatio = carriedMass / bodyMass;

		const float standHM = std::max( 0.5f, kinetic_parkour_detail::standingHeightFromBody( body ) * 0.01f );
		const float comHeightM =
			standHM * ( 0.55f + cfg_.loadComHeightRisePerRatio * std::min( loadRatio, 2.0f ) );
		const float invComM = 1.0f / std::max( 0.35f, comHeightM );
		const float omega0Sq = gMps2 * invComM;

		const float yaw = kinetic_parkour_detail::wrapAnglePi( yawRad );
		const V3 fwd = kinetic_parkour_detail::forwardFromYaw( yaw );
		const V3 right = kinetic_parkour_detail::rightFromYaw( yaw );
		const V3 nGround = kinetic_parkour_detail::safeNormalize3D( groundNormal, V3{ 0.0f, 0.0f, 1.0f } );

		const float bL = kinetic_parkour_detail::clamp01( braceLeft01 );
		const float bR = kinetic_parkour_detail::clamp01( braceRight01 );
		const float bothBrace = std::min( bL, bR );
		state_.braceLeft01 = bL;
		state_.braceRight01 = bR;

		const float wetness = kinetic_parkour_detail::clamp01( terrain.wetness01 );
		const float baseFriction =
			std::clamp( kinetic_parkour_detail::sanitizeFinite( terrain.frictionCoeff, 1.0f ), 0.05f, 2.0f );
		const float effectiveFriction = std::clamp( baseFriction * ( 1.0f - 0.35f * wetness ), 0.08f, 1.5f );

		// Slope projections in character local basis (+slopeRight tilts down to character's right;
		// +slopeFwd tilts downhill in front of character).
		const float slopeRight = simd_dot( nGround, right );
		const float slopeFwd = simd_dot( nGround, fwd );
		const float slopeAngleRad = std::acos( std::clamp( nGround.z, -1.0f, 1.0f ) );

		// Lateral perturbation torque (side-cut inertial sway + side-slope gravity pull)
		const float aLatMps2 = simd_dot( accelCmS2, right ) * 0.01f;
		const float gLatMps2 = gMps2 * slopeRight;
		const float torqueAmp = 1.0f + cfg_.loadTorqueAmplification * loadRatio;
		const float extTorqueRadS2 = ( ( -aLatMps2 + gLatMps2 ) * invComM ) * torqueAmp;

		// Active strap bracing: right brace pulls leftward (-), left brace pulls rightward (+);
		// holding both braces adds high symmetric restorative stiffness and damping.
		const float braceTorqueRadS2 = ( bL - bR ) * cfg_.braceCounterTorqueRadS2;
		const float stiffness =
			cfg_.postureStiffnessRadS2 * std::clamp( effectiveFriction, 0.25f, 1.0f ) /
				( 1.0f + 0.55f * loadRatio ) +
			bothBrace * cfg_.braceSymStiffnessRadS2;
		const float damping = cfg_.postureDampingPerSec + bothBrace * cfg_.braceSymDampingPerSec;
		const float pendulumDestab =
			omega0Sq * cfg_.loadPendulumGain * loadRatio * std::sin( state_.lateralTiltRad );

		// Exact analytical damped harmonic oscillator integration for x'' + c*x' + k*x = f_ext
		// so posture sway/recovery is unconditionally stable and invariant across tick rates.
		const float fExt = extTorqueRadS2 + braceTorqueRadS2 + pendulumDestab;
		const float x0 = state_.lateralTiltRad;
		const float v0 = state_.lateralTiltVelRadS;
		if ( stiffness > 1e-5f ) {
			const float xEq = fExt / stiffness;
			const float u0 = x0 - xEq;
			const float gamma = 0.5f * damping;
			const float disc = stiffness - gamma * gamma;
			float u1 = u0;
			float v1 = v0;
			if ( disc > 1e-6f ) {
				const float w = std::sqrt( disc );
				const float e = std::exp( -gamma * dt );
				const float cw = std::cos( w * dt );
				const float sw = std::sin( w * dt );
				u1 = e * ( u0 * cw + ( ( v0 + gamma * u0 ) / w ) * sw );
				v1 = e * ( v0 * cw - ( ( gamma * v0 + stiffness * u0 ) / w ) * sw );
			} else if ( disc < -1e-6f ) {
				const float r = std::sqrt( -disc );
				const float r1 = -gamma + r;
				const float r2 = -gamma - r;
				const float c1 = ( v0 - r2 * u0 ) / ( 2.0f * r );
				const float c2 = u0 - c1;
				const float e1 = std::exp( r1 * dt );
				const float e2 = std::exp( r2 * dt );
				u1 = c1 * e1 + c2 * e2;
				v1 = c1 * r1 * e1 + c2 * r2 * e2;
			} else {
				const float e = std::exp( -gamma * dt );
				u1 = e * ( u0 + ( v0 + gamma * u0 ) * dt );
				v1 = e * ( v0 - ( gamma * v0 + gamma * gamma * u0 ) * dt );
			}
			state_.lateralTiltRad = xEq + u1;
			state_.lateralTiltVelRadS = v1;
		} else if ( damping > 1e-5f ) {
			const float vEq = fExt / damping;
			const float e = std::exp( -damping * dt );
			state_.lateralTiltVelRadS = vEq + ( v0 - vEq ) * e;
			state_.lateralTiltRad = x0 + vEq * dt + ( v0 - vEq ) * ( 1.0f - e ) / damping;
		} else {
			state_.lateralTiltRad = x0 + v0 * dt + 0.5f * fExt * dt * dt;
			state_.lateralTiltVelRadS = v0 + fExt * dt;
		}

		if ( state_.lateralTiltRad > cfg_.maxLateralTiltRad ) {
			state_.lateralTiltRad = cfg_.maxLateralTiltRad;
			state_.lateralTiltVelRadS = std::min( 0.0f, state_.lateralTiltVelRadS );
		} else if ( state_.lateralTiltRad < -cfg_.maxLateralTiltRad ) {
			state_.lateralTiltRad = -cfg_.maxLateralTiltRad;
			state_.lateralTiltVelRadS = std::max( 0.0f, state_.lateralTiltVelRadS );
		}

		// Traction slip & downhill heel-braking/skidding
		const float horizSpeedCmS = kinetic_parkour_detail::horizLength( velocityCmS );
		const float horizSpeedMps = horizSpeedCmS * 0.01f;
		const float horizAccelMps2 = kinetic_parkour_detail::horizLength( accelCmS2 ) * 0.01f;
		const float tanSlope = std::tan( std::min( slopeAngleRad, 1.35f ) );
		const float muRequired = ( tanSlope + horizAccelMps2 / gMps2 ) * ( 1.0f + 0.25f * loadRatio );
		state_.tractionSlip01 =
			kinetic_parkour_detail::clamp01( ( muRequired - effectiveFriction ) / std::max( 0.15f, effectiveFriction ) );

		const float fwdSpeedCmS = simd_dot( velocityCmS, fwd );
		const float brakeSinThresh = std::sin( cfg_.downhillBrakeSlopeDeg * kinetic_parkour_detail::kDegToRad );
		const bool steepDownhill = ( slopeFwd > brakeSinThresh ) && ( fwdSpeedCmS > 25.0f );
		state_.downhillSkidding =
			steepDownhill && ( horizSpeedCmS >= cfg_.downhillSkidMinSpeedCmS || state_.tractionSlip01 >= 0.35f );

		// Pitch lean: lean forward climbing uphill or accelerating under load; lean back on heels braking downhill!
		const float aFwdMps2 = simd_dot( accelCmS2, fwd ) * 0.01f;
		float targetPitchRad = std::clamp( aFwdMps2 * 0.045f - slopeFwd * 0.65f, -0.55f, 0.55f );
		if ( state_.downhillSkidding ) {
			targetPitchRad =
				std::min( targetPitchRad, -0.28f - 0.24f * std::max( state_.tractionSlip01, slopeFwd ) );
		} else if ( loadRatio > 0.15f && fwdSpeedCmS > 20.0f ) {
			targetPitchRad += std::min( 0.22f, 0.14f * loadRatio );
		}
		const float pitchAlpha = 1.0f - std::exp( -10.0f * dt );
		state_.pitchLeanRad += ( targetPitchRad - state_.pitchLeanRad ) * pitchAlpha;

		// Terrain drag (mud depth + wading depth) & carried-load speed scaling
		const float mudDepth = std::max( 0.0f, kinetic_parkour_detail::sanitizeFinite( terrain.mudDepthCm, 0.0f ) );
		const float mudFactor = 1.0f / ( 1.0f + cfg_.mudDragPerCm * mudDepth );

		const float standHCm = std::max( 50.0f, kinetic_parkour_detail::standingHeightFromBody( body ) );
		const float waterDepth =
			terrain.hasWater ? std::max( 0.0f, kinetic_parkour_detail::sanitizeFinite( terrain.waterDepthCm, 0.0f ) )
							 : 0.0f;
		const float wadingFrac = kinetic_parkour_detail::clamp01( waterDepth / ( 0.65f * standHCm ) );
		const float waterFactor = std::clamp( 1.0f - cfg_.wadingMaxSpeedPenalty01 * wadingFrac, 0.28f, 1.0f );

		const float loadFactor = 1.0f / ( 1.0f + cfg_.loadSpeedPenaltyPerRatio * loadRatio );
		const float braceFactor = 1.0f - cfg_.braceBothSpeedPenalty01 * bothBrace;
		const float slipFactor = 1.0f - 0.30f * state_.tractionSlip01;
		state_.effectiveSpeedScale01 =
			std::clamp( mudFactor * waterFactor * loadFactor * braceFactor * slipFactor, 0.20f, 1.0f );

		// Instability & stumble-recovery step direction
		const float tiltFrac = std::fabs( state_.lateralTiltRad ) / std::max( 0.05f, cfg_.stumbleTiltThresholdRad );
		state_.instability01 = kinetic_parkour_detail::clamp01(
			std::max( tiltFrac * 0.85f, 0.55f * tiltFrac + 0.45f * state_.tractionSlip01 ) );
		state_.stumbleStepRequired = ( std::fabs( state_.lateralTiltRad ) >= cfg_.stumbleTiltThresholdRad ) ||
									 ( state_.instability01 >= cfg_.stumbleInstabilityThreshold01 ) ||
									 ( state_.downhillSkidding && state_.tractionSlip01 >= 0.72f );

		if ( state_.stumbleStepRequired ) {
			const float tiltSign = ( state_.lateralTiltRad >= 0.0f ) ? 1.0f : -1.0f;
			const V2 latDir{ right.x * tiltSign, right.y * tiltSign };
			const V2 velDir = kinetic_parkour_detail::safeNormalize2D( V2{ velocityCmS.x, velocityCmS.y },
																	   V2{ fwd.x, fwd.y } );
			state_.stumbleRecoveryDirXY =
				kinetic_parkour_detail::safeNormalize2D( latDir * 0.72f + velDir * 0.28f, latDir );
		} else {
			state_.stumbleRecoveryDirXY = V2{ 0.0f, 0.0f };
		}

		// Extra metabolic power demand in Watts (feeds PhysiologyExertionSystem)
		const float carryWorkW = carriedMass * gMps2 * horizSpeedMps * cfg_.loadCarryWorkCoeff;
		const float terrainPenalty01 = kinetic_parkour_detail::clamp01( 1.0f - mudFactor * waterFactor );
		const float terrainDragW = terrainPenalty01 * totalMass * horizSpeedMps * cfg_.terrainDragPowerPerKgMps;
		const float braceW = ( bL + bR ) * cfg_.bracePowerW;
		const float balanceW = state_.instability01 * totalMass * cfg_.balanceCorrectionPowerPerKg;
		state_.extraMetabolicPowerW = std::max( 0.0f, carryWorkW + terrainDragW + braceW + balanceW );

		return state_;
	}

	const LoadBalanceState& step( const LoadBalanceInput& in ) noexcept {
		return step( in.body, in.terrain, in.velocityCmS, in.accelCmS2, in.yawRad, in.groundNormal,
					 in.braceLeft01, in.braceRight01, in.dtSec );
	}
};

// ============================================================================
// 7. World Anchor Registries, Rig Contacts & Traversal Handoff Contracts
// ============================================================================

struct GrappleAnchor {
	uint64_t id = 0u;
	V3 worldPosCm{};
	V3 approachNormal{ 0.0f, -1.0f, 0.0f };
	float maxRangeCm = 1800.0f;
	bool allowSwing = true;
	bool allowZip = true;
	bool isVantagePerch = false;

	[[nodiscard]] bool operator==( const GrappleAnchor& o ) const noexcept {
		return id == o.id && kinetic_parkour_detail::vec3ExactEq( worldPosCm, o.worldPosCm ) &&
			   kinetic_parkour_detail::vec3ExactEq( approachNormal, o.approachNormal ) &&
			   maxRangeCm == o.maxRangeCm && allowSwing == o.allowSwing && allowZip == o.allowZip &&
			   isVantagePerch == o.isVantagePerch;
	}
};

struct ZiplineCable {
	uint64_t id = 0u;
	V3 startPosCm{};
	V3 endPosCm{};
	float entryRadiusCm = 140.0f;

	[[nodiscard]] bool operator==( const ZiplineCable& o ) const noexcept {
		return id == o.id && kinetic_parkour_detail::vec3ExactEq( startPosCm, o.startPosCm ) &&
			   kinetic_parkour_detail::vec3ExactEq( endPosCm, o.endPosCm ) &&
			   entryRadiusCm == o.entryRadiusCm;
	}
};

struct ParkourRigContacts {
	V3 leftHandPosCm{};
	V3 leftHandNormal{ 0.0f, 0.0f, 1.0f };
	V3 rightHandPosCm{};
	V3 rightHandNormal{ 0.0f, 0.0f, 1.0f };
	V3 leftFootPosCm{};
	V3 leftFootNormal{ 0.0f, 0.0f, 1.0f };
	V3 rightFootPosCm{};
	V3 rightFootNormal{ 0.0f, 0.0f, 1.0f };
	V3 pelvisArcPosCm{};
	V3 wallContactNormal{ 0.0f, 0.0f, 1.0f };
	float spineBankRad = 0.0f;
	float spinePitchRad = 0.0f;
	float spineTwistRad = 0.0f;
	bool leftHandActive = false;
	bool rightHandActive = false;
	bool leftFootActive = false;
	bool rightFootActive = false;
	float legPowerW = 0.0f;
	float leftArmPowerW = 0.0f;
	float rightArmPowerW = 0.0f;
	float gripPowerW = 0.0f;
};

struct TraversalHandoffContract {
	bool hasNextChainedMove = false;
	TraversalOpportunity nextOpportunity{};
	ExtendedMovementMode nextExtendedMode = ExtendedMovementMode::None;
	uint8_t exitSupportFoot = 2u; // 0 = left, 1 = right, 2 = both
	float exitSpeedCmS = 0.0f;
	float handoffBlendSec = 0.14f;
	float inertializeHalfLifeSec = 0.09f;
	ParkourTimingGrade lastGrade = ParkourTimingGrade::None;
	uint32_t chainComboCount = 0u;
	float flowMomentum01 = 0.0f;
};

// ============================================================================
// 8. Extended Kinetic Input & Runtime State
// ============================================================================

struct ExtendedKineticInput {
	CharacterIntent intent{};
	ParkourVerticalIntent verticalIntent = ParkourVerticalIntent::Neutral;
	TerrainSurfaceState terrain{};
	CharacterMovementState baseMovement{};
	bool syncFromBaseMovement = true;

	// Explicit kinetic triggers & holds
	bool parkourFlowHeld = false;
	bool slideOrProneHeld = false;
	bool proneTogglePressed = false;
	bool skillRollPressed = false;
	bool quickTurn180Pressed = false;
	bool airDashPressed = false;
	bool grapplePressed = false;
	bool grappleHeld = false;
	bool grappleZipRequested = false;
	bool ziplineInteractPressed = false;
	bool glideHeld = false;
	bool boostFlightTogglePressed = false;
	bool boostHoverHeld = false;
	bool quickBoostPressed = false;
	bool assaultBoostHeld = false;
	float verticalFlightAxis = 0.0f; // [-1, +1] dive/surface or descend/ascend

	// Measured timing error (seconds) from ideal window (0.0 = exact on-beat input)
	float actionTimingErrorSec = 0.0f;

	// Active left/right load strap bracing [0, 1]
	float braceLeft01 = 0.0f;
	float braceRight01 = 0.0f;

	// Optional combat parkour enemy vault-over target
	bool hasEnemyVaultTarget = false;
	V3 enemyVaultTargetPosCm{};
	float enemyVaultTargetHeightCm = 175.0f;

	// Physiology exertion capacity [0, 1] & scene query mask
	float exertionCapacity01 = 1.0f;
	uint32_t collisionLayerMask = ~0u;
};

struct ExtendedKineticState {
	ExtendedMovementMode mode = ExtendedMovementMode::None;
	V3 feetPositionCm{};
	V3 velocityCmS{};
	float yawRad = 0.0f;
	float currentHalfHeightCm = 58.0f;
	float currentRadiusCm = 26.0f;

	float modeElapsedSec = 0.0f;
	float modeNormalizedTime = 0.0f;
	bool modeChangedThisTick = false;
	bool ceilingBlockedRise = false;

	// Wall-run & wall-kick tracking
	V3 wallNormal{};
	uint64_t wallColliderId = 0u;
	uint32_t wallKickChainCount = 0u;
	float wallRunRemainingSec = 0.0f;
	bool wallKickTriggeredThisTick = false;

	// Skill-roll, Quick-180, Air-dash, Enemy vault-over
	bool skillRollActive = false;
	float skillRollTimerSec = 0.0f;
	float landingImpactMitigation01 = 0.0f;
	bool quickTurn180Active = false;
	float quickTurnElapsedSec = 0.0f;
	float quickTurnStartYawRad = 0.0f;
	float quickTurnTargetYawRad = 0.0f;
	uint32_t airDashChargesRemaining = 1u;
	float airDashCooldownSec = 0.0f;
	bool airDashTriggeredThisTick = false;
	bool enemyVaultTriggeredThisTick = false;
	V3 enemyVaultApexCm{};

	// Active grapple or zipline anchor state
	uint64_t activeAnchorId = 0u;
	V3 activeAnchorPosCm{};
	float grappleRopeLengthCm = 0.0f;
	float ziplineProgress01 = 0.0f;
	bool grappleReleaseBoostThisTick = false;

	// Gliding, Swimming, Boosted Flight diagnostics
	float glideBankAngleRad = 0.0f;
	float glideAirspeedCmS = 0.0f;
	float swimSubmersion01 = 0.0f;
	bool swimUnderwater = false;
	bool assaultBoostActive = false;
	float quickBoostCooldownSec = 0.0f;
	bool quickBoostTriggeredThisTick = false;

	// Mastery & chain flow telemetry
	ParkourTimingGrade lastTimingGrade = ParkourTimingGrade::None;
	uint32_t chainComboCount = 0u;
	float flowMomentum01 = 0.0f;
	float totalMetabolicPowerW = 0.0f;

	// Embedded load-balance state, world-space rig contacts, and lookahead handoff contract
	LoadBalanceState loadBalance{};
	ParkourRigContacts rigContacts{};
	TraversalHandoffContract handoff{};
};

// ============================================================================
// 9. Shared Zero-Allocation Probe Utilities (Wall-Run, Grapple, Zipline)
// ============================================================================

struct WallRunProbeHit {
	bool found = false;
	bool isRightSide = false;
	uint64_t colliderId = 0u;
	V3 contactPointCm{};
	V3 wallNormal{};
	V3 wallTangentXY{};
	float distanceCm = 0.0f;
};

struct GrappleProbeHit {
	bool found = false;
	GrappleAnchor anchor{};
	float distanceCm = 0.0f;
	float score = 0.0f;
};

struct ZiplineProbeHit {
	bool found = false;
	ZiplineCable cable{};
	V3 closestPointCm{};
	V3 travelTangent{};
	float progress01 = 0.0f;
	float distanceCm = 0.0f;
	bool reversedDirection = false;
};

namespace kinetic_parkour_detail {

[[nodiscard]] inline WallRunProbeHit
probeWallRunAt( const engine::physics::collision::frontier::SceneQueryWorld& world,
				const KineticParkourAndFlowConfig& cfg, const CharacterBodySpec& body, V3 feetPosCm,
				V3 velocityCmS, float yawRad, uint64_t ignoredColliderId, uint32_t layerMask,
				int8_t sideFilter = 0 ) noexcept {
	WallRunProbeHit best{};
	const float standH = standingHeightFromBody( body );
	const V3 fwdXY = forwardFromYaw( yawRad );
	const V3 leftXY = leftFromYaw( yawRad );
	const V3 rightXY = rightFromYaw( yawRad );
	const V3 velDirXY = safeNormalizeXY( velocityCmS, fwdXY );
	const V3 probeOrigin = feetPosCm + V3{ 0.0f, 0.0f, 0.56f * standH };
	const float maxProbeDist = std::max( 5.0f, body.capsuleRadiusCm + cfg.wallRunProbeDistCm );

	auto testSide = [&]( bool isRight, V3 sideDir ) noexcept {
		// Cast both direct lateral and 25-degree forward-angled probe for crisp entry angles.
		const std::array<V3, 2> dirs = {
			sideDir,
			safeNormalizeXY( sideDir * 0.906f + fwdXY * 0.423f, sideDir ),
		};
		for ( const V3& d : dirs ) {
			const auto hit = castRay( world, probeOrigin, d, maxProbeDist, layerMask );
			if ( !hit.hit || hit.colliderId == ignoredColliderId ) {
				continue;
			}
			if ( std::fabs( hit.normal.z ) > cfg.wallRunMaxNormalZ ) {
				continue;
			}
			const V3 wallN = safeNormalizeXY( hit.normal, -sideDir );
			// Right wall normal points left; wall tangent forward is (wallN x +Z) for right wall,
			// (+Z x wallN) for left wall — align with character forward/velocity!
			V3 tangent = isRight ? V3{ wallN.y, -wallN.x, 0.0f } : V3{ -wallN.y, wallN.x, 0.0f };
			tangent = safeNormalizeXY( tangent, fwdXY );
			if ( simd_dot( tangent, fwdXY ) < 0.0f ) {
				tangent = -tangent;
			}
			const float alignDot = std::max( simd_dot( tangent, fwdXY ), simd_dot( tangent, velDirXY ) );
			if ( alignDot < cfg.wallRunMinTangentDot ) {
				continue;
			}
			if ( !best.found || hit.t < best.distanceCm ) {
				best.found = true;
				best.isRightSide = isRight;
				best.colliderId = hit.colliderId;
				best.contactPointCm = hit.pointCm;
				best.wallNormal = wallN;
				best.wallTangentXY = tangent;
				best.distanceCm = hit.t;
			}
		}
	};

	if ( sideFilter <= 0 ) {
		testSide( false, leftXY );
	}
	if ( sideFilter >= 0 ) {
		testSide( true, rightXY );
	}
	return best;
}

[[nodiscard]] inline GrappleProbeHit
probeGrappleAnchorsAt( const engine::physics::collision::frontier::SceneQueryWorld& world,
					   const KineticParkourAndFlowConfig& cfg, const CharacterBodySpec& body,
					   std::span<const GrappleAnchor> anchors, V3 feetPosCm, float yawRad, bool allowSwing,
					   bool allowZip, bool preferZip, uint32_t layerMask ) noexcept {
	GrappleProbeHit best{};
	if ( anchors.empty() || ( !allowSwing && !allowZip ) ) {
		return best;
	}
	const V3 eyePos = feetPosCm + V3{ 0.0f, 0.0f, body.eyeHeightStandingCm };
	const V3 fwdXY = forwardFromYaw( yawRad );

	for ( const GrappleAnchor& a : anchors ) {
		const bool canUseSwing = allowSwing && a.allowSwing;
		const bool canUseZip = allowZip && a.allowZip;
		if ( !canUseSwing && !canUseZip ) {
			continue;
		}
		const V3 toAnchor = a.worldPosCm - eyePos;
		const float dist = simd_length( toAnchor );
		if ( !( dist > 20.0f && dist <= std::max( 50.0f, a.maxRangeCm ) ) ) {
			continue;
		}
		// Swing anchors must be at least slightly elevated relative to feet.
		if ( !canUseZip && a.worldPosCm.z < feetPosCm.z + body.eyeHeightStandingCm * 0.5f ) {
			continue;
		}
		const V3 toAnchorXY = safeNormalizeXY( toAnchor, fwdXY );
		const float facingDot = simd_dot( fwdXY, toAnchorXY );
		if ( facingDot < cfg.grappleMinFacingDot ) {
			continue;
		}
		if ( !hasLineOfSight( world, eyePos, a.worldPosCm, layerMask ) ) {
			continue;
		}
		const float distFrac = 1.0f - ( dist / std::max( 50.0f, a.maxRangeCm ) );
		float score = 2.0f * facingDot + distFrac;
		if ( preferZip && canUseZip ) {
			score += a.isVantagePerch ? 0.55f : 0.30f;
		} else if ( !preferZip && canUseSwing ) {
			score += 0.25f;
		}
		if ( !best.found || score > best.score ||
			 ( std::fabs( score - best.score ) <= 1e-5f && a.id < best.anchor.id ) ) {
			best.found = true;
			best.anchor = a;
			best.distanceCm = dist;
			best.score = score;
		}
	}
	return best;
}

[[nodiscard]] inline ZiplineProbeHit
probeZiplinesAt( const CharacterBodySpec& body, std::span<const ZiplineCable> cables, V3 feetPosCm,
				 V3 velocityCmS, float yawRad ) noexcept {
	ZiplineProbeHit best{};
	if ( cables.empty() ) {
		return best;
	}
	const float standH = standingHeightFromBody( body );
	const V3 handsPos = feetPosCm + V3{ 0.0f, 0.0f, standH };
	const V3 approachDir = safeNormalizeXY( velocityCmS, forwardFromYaw( yawRad ) );

	for ( const ZiplineCable& c : cables ) {
		const V3 seg = c.endPosCm - c.startPosCm;
		const float segLen = simd_length( seg );
		if ( !( segLen > 20.0f ) ) {
			continue;
		}
		float t = 0.0f;
		const V3 closest = closestPointOnSegment( handsPos, c.startPosCm, c.endPosCm, t );
		const float dist = simd_length( closest - handsPos );
		if ( dist > std::max( 10.0f, c.entryRadiusCm ) ) {
			continue;
		}
		// Prefer downhill direction; if nearly level, align with approach direction.
		const V3 dirStartToEnd = seg * ( 1.0f / segLen );
		bool reversed = false;
		if ( std::fabs( dirStartToEnd.z ) > 0.05f ) {
			reversed = ( dirStartToEnd.z > 0.0f );
		} else {
			reversed = ( simd_dot( dirStartToEnd, approachDir ) < 0.0f );
		}
		const float progress = reversed ? ( 1.0f - t ) : t;
		if ( progress >= 0.96f ) {
			continue; // Already at terminal anchor
		}
		if ( !best.found || dist < best.distanceCm ||
			 ( std::fabs( dist - best.distanceCm ) <= 1e-4f && c.id < best.cable.id ) ) {
			best.found = true;
			best.cable = c;
			best.closestPointCm = closest;
			best.travelTangent = reversed ? -dirStartToEnd : dirStartToEnd;
			best.progress01 = progress;
			best.distanceCm = dist;
			best.reversedDirection = reversed;
		}
	}
	return best;
}

[[nodiscard]] inline ParkourRigContacts
buildParkourRigContacts( const CharacterBodySpec& body, const CharacterMovementState& baseMov,
						 const ExtendedKineticState& ext, const KineticParkourAndFlowConfig& cfg,
						 const LoadBalanceState& lb ) noexcept {
	ParkourRigContacts c{};
	const float standH = standingHeightFromBody( body );
	const float halfShoulder = 0.5f * std::max( 16.0f, body.shoulderWidthCm );
	const float hipHalf = 0.36f * std::max( 16.0f, body.shoulderWidthCm );
	const float totalMass = std::max( 1.0f, body.bodyMassKg + body.carriedMassKg );

	const bool useExtPose = ( ext.mode != ExtendedMovementMode::None || ext.skillRollActive ||
							  ext.quickTurn180Active || ext.airDashTriggeredThisTick ||
							  ext.enemyVaultTriggeredThisTick || ext.wallKickTriggeredThisTick ||
							  ext.grappleReleaseBoostThisTick );
	const V3 pos = useExtPose ? ext.feetPositionCm : baseMov.feetPositionCm;
	const V3 vel = useExtPose ? ext.velocityCmS : baseMov.velocityCmS;
	const float yaw = useExtPose ? ext.yawRad : baseMov.yawRad;
	const V3 fwd = forwardFromYaw( yaw );
	const V3 left = leftFromYaw( yaw );
	const V3 right = rightFromYaw( yaw );
	const V3 up{ 0.0f, 0.0f, 1.0f };
	const float speedMps = simd_length( vel ) * 0.01f;

	c.pelvisArcPosCm = pos + up * ( 0.54f * standH );
	c.wallContactNormal = up;

	switch ( ext.mode ) {
		case ExtendedMovementMode::WallRunningLeft:
		case ExtendedMovementMode::WallRunningRight: {
			const bool isRight = ( ext.mode == ExtendedMovementMode::WallRunningRight );
			const V3 wallN = safeNormalizeXY( ext.wallNormal, isRight ? left : right );
			const V3 toWall = -wallN;
			const float stride = std::sin( ext.modeElapsedSec * 14.0f );
			const float wallDist = body.capsuleRadiusCm + cfg.wallRunWallOffsetCm;
			c.wallContactNormal = wallN;
			c.spineBankRad = isRight ? -cfg.wallRunBodyBankRad : cfg.wallRunBodyBankRad;
			c.spinePitchRad = 0.18f;
			c.spineTwistRad = isRight ? 0.16f : -0.16f;
			c.pelvisArcPosCm = pos + up * ( 0.56f * standH ) + wallN * 8.0f;

			const V3 handWallPt = pos + up * ( 0.78f * standH ) + toWall * wallDist + fwd * 14.0f;
			if ( isRight ) {
				c.rightHandActive = true;
				c.rightHandPosCm = handWallPt;
				c.rightHandNormal = wallN;
				c.leftHandPosCm = pos + up * ( 0.68f * standH ) + left * ( halfShoulder + 12.0f ) - fwd * 10.0f;
				c.leftHandNormal = left;
			} else {
				c.leftHandActive = true;
				c.leftHandPosCm = handWallPt;
				c.leftHandNormal = wallN;
				c.rightHandPosCm = pos + up * ( 0.68f * standH ) + right * ( halfShoulder + 12.0f ) - fwd * 10.0f;
				c.rightHandNormal = right;
			}
			c.leftFootActive = ( stride >= 0.0f );
			c.rightFootActive = ( stride < 0.0f );
			c.leftFootPosCm = pos + up * ( 0.14f * standH ) + toWall * wallDist + fwd * ( 22.0f * stride );
			c.rightFootPosCm = pos + up * ( 0.14f * standH ) + toWall * wallDist - fwd * ( 22.0f * stride );
			c.leftFootNormal = wallN;
			c.rightFootNormal = wallN;
			c.legPowerW = totalMass * ( 4.2f + 1.1f * speedMps );
			c.leftArmPowerW = isRight ? 18.0f : 42.0f;
			c.rightArmPowerW = isRight ? 42.0f : 18.0f;
			c.gripPowerW = 14.0f;
			return c;
		}

		case ExtendedMovementMode::Sliding: {
			c.pelvisArcPosCm = pos + up * ( 0.24f * standH );
			c.spinePitchRad = -0.68f;
			c.spineBankRad = std::clamp( -lb.lateralTiltRad * 0.45f, -0.35f, 0.35f );
			c.spineTwistRad = 0.28f;
			c.leftFootActive = true;
			c.rightFootActive = true;
			c.leftFootPosCm = pos + fwd * 44.0f + left * ( hipHalf * 0.7f );
			c.rightFootPosCm = pos - fwd * 12.0f + right * ( hipHalf * 1.1f );
			c.leftFootNormal = baseMov.groundNormal;
			c.rightFootNormal = baseMov.groundNormal;
			c.rightHandActive = true;
			c.rightHandPosCm = pos - fwd * 18.0f + right * ( halfShoulder + 10.0f ) + up * 4.0f;
			c.rightHandNormal = baseMov.groundNormal;
			c.leftHandPosCm = pos + fwd * 18.0f + left * halfShoulder + up * 34.0f;
			c.leftHandNormal = up;
			c.legPowerW = totalMass * ( 2.2f + 0.35f * speedMps );
			c.rightArmPowerW = 24.0f;
			c.leftArmPowerW = 10.0f;
			return c;
		}

		case ExtendedMovementMode::Prone: {
			const float phase = std::sin( ext.modeElapsedSec * 6.5f );
			const float crawlAmp = ( speedMps > 0.08f ) ? 16.0f : 0.0f;
			c.pelvisArcPosCm = pos + up * 18.0f;
			c.spinePitchRad = 1.35f;
			c.spineTwistRad = 0.14f * phase;
			c.leftHandActive = true;
			c.rightHandActive = true;
			c.leftFootActive = true;
			c.rightFootActive = true;
			c.leftHandPosCm = pos + fwd * ( 46.0f + crawlAmp * phase ) + left * halfShoulder;
			c.rightHandPosCm = pos + fwd * ( 46.0f - crawlAmp * phase ) + right * halfShoulder;
			c.leftFootPosCm = pos - fwd * ( 58.0f - crawlAmp * phase ) + left * hipHalf;
			c.rightFootPosCm = pos - fwd * ( 58.0f + crawlAmp * phase ) + right * hipHalf;
			c.leftHandNormal = baseMov.groundNormal;
			c.rightHandNormal = baseMov.groundNormal;
			c.leftFootNormal = baseMov.groundNormal;
			c.rightFootNormal = baseMov.groundNormal;
			c.legPowerW = totalMass * ( 0.8f + 1.4f * speedMps );
			c.leftArmPowerW = totalMass * ( 0.5f + 0.9f * speedMps );
			c.rightArmPowerW = totalMass * ( 0.5f + 0.9f * speedMps );
			c.gripPowerW = 12.0f * speedMps;
			return c;
		}

		case ExtendedMovementMode::GrappleSwinging:
		case ExtendedMovementMode::GrappleZipping: {
			const V3 toAnchor = safeNormalize3D( ext.activeAnchorPosCm - c.pelvisArcPosCm, up );
			c.wallContactNormal = -toAnchor;
			c.spinePitchRad = std::clamp( simd_dot( toAnchor, fwd ) * 0.75f, -0.85f, 0.85f );
			c.spineBankRad = std::clamp( simd_dot( toAnchor, right ) * 0.65f, -0.75f, 0.75f );
			c.rightHandActive = true;
			c.rightHandPosCm = pos + up * ( 0.92f * standH ) + toAnchor * ( 0.36f * standH );
			c.rightHandNormal = -toAnchor;
			c.leftHandActive = ( ext.mode == ExtendedMovementMode::GrappleZipping );
			c.leftHandPosCm = c.rightHandPosCm - toAnchor * 10.0f + left * 6.0f;
			c.leftHandNormal = -toAnchor;
			c.leftFootPosCm = pos + left * hipHalf - fwd * 12.0f;
			c.rightFootPosCm = pos + right * hipHalf + fwd * 8.0f;
			const float gForce = ( ext.mode == ExtendedMovementMode::GrappleSwinging ) ? 1.45f : 1.15f;
			c.gripPowerW = totalMass * 1.9f * gForce;
			c.rightArmPowerW = totalMass * 2.4f * gForce;
			c.leftArmPowerW = c.leftHandActive ? ( totalMass * 1.8f ) : 14.0f;
			c.legPowerW = totalMass * 0.6f;
			return c;
		}

		case ExtendedMovementMode::Ziplining: {
			const V3 handlePos = pos + up * ( standH + cfg.ziplineHangClearanceCm );
			c.pelvisArcPosCm = pos + up * ( 0.50f * standH ) - fwd * 10.0f;
			c.spinePitchRad = -0.22f;
			c.leftHandActive = true;
			c.rightHandActive = true;
			c.leftHandPosCm = handlePos + left * 11.0f;
			c.rightHandPosCm = handlePos + right * 11.0f;
			c.leftHandNormal = V3{ 0.0f, 0.0f, -1.0f };
			c.rightHandNormal = V3{ 0.0f, 0.0f, -1.0f };
			c.leftFootPosCm = pos - fwd * 22.0f + left * hipHalf;
			c.rightFootPosCm = pos - fwd * 14.0f + right * hipHalf;
			c.gripPowerW = totalMass * 2.1f;
			c.leftArmPowerW = totalMass * 1.35f;
			c.rightArmPowerW = totalMass * 1.35f;
			c.legPowerW = 18.0f;
			return c;
		}

		case ExtendedMovementMode::Gliding: {
			const float wingspanHalf = 0.65f * standH;
			const float speedHoriz = std::max( 1.0f, horizLength( vel ) );
			c.spineBankRad = ext.glideBankAngleRad;
			c.spinePitchRad = std::clamp( std::atan2( -vel.z, speedHoriz ) + 0.55f, 0.15f, 1.35f );
			c.leftHandActive = true;
			c.rightHandActive = true;
			c.leftHandPosCm = c.pelvisArcPosCm + left * wingspanHalf + up * ( 0.16f * standH );
			c.rightHandPosCm = c.pelvisArcPosCm + right * wingspanHalf + up * ( 0.16f * standH );
			c.leftHandNormal = up;
			c.rightHandNormal = up;
			c.leftFootPosCm = pos - fwd * 24.0f + left * hipHalf;
			c.rightFootPosCm = pos - fwd * 24.0f + right * hipHalf;
			c.leftArmPowerW = totalMass * 0.75f;
			c.rightArmPowerW = totalMass * 0.75f;
			c.gripPowerW = totalMass * 0.45f;
			c.legPowerW = totalMass * 0.25f;
			return c;
		}

		case ExtendedMovementMode::Swimming: {
			const float stroke = std::sin( ext.modeElapsedSec * 5.2f );
			const float strokeCos = std::cos( ext.modeElapsedSec * 5.2f );
			c.pelvisArcPosCm = pos + up * ( 0.50f * standH );
			c.spinePitchRad = ext.swimUnderwater ? 1.32f : 1.12f;
			c.spineTwistRad = 0.24f * stroke;
			c.leftHandActive = true;
			c.rightHandActive = true;
			c.leftFootActive = true;
			c.rightFootActive = true;
			c.leftHandPosCm = c.pelvisArcPosCm + fwd * ( 38.0f * stroke ) + left * ( halfShoulder + 12.0f ) +
							  up * ( 14.0f * strokeCos );
			c.rightHandPosCm = c.pelvisArcPosCm - fwd * ( 38.0f * stroke ) + right * ( halfShoulder + 12.0f ) -
							   up * ( 14.0f * strokeCos );
			c.leftFootPosCm = pos - fwd * 45.0f + left * hipHalf + up * ( 14.0f * stroke );
			c.rightFootPosCm = pos - fwd * 45.0f + right * hipHalf - up * ( 14.0f * stroke );
			c.legPowerW = totalMass * ( 1.4f + 1.8f * speedMps );
			c.leftArmPowerW = totalMass * ( 1.1f + 1.4f * speedMps );
			c.rightArmPowerW = totalMass * ( 1.1f + 1.4f * speedMps );
			return c;
		}

		case ExtendedMovementMode::BoostedFlight: {
			const float fwdSpd = simd_dot( vel, fwd );
			const float latSpd = simd_dot( vel, right );
			c.spinePitchRad = std::clamp( fwdSpd / std::max( 400.0f, cfg.assaultBoostSpeedCmS ) * 0.70f, -0.45f, 0.75f );
			c.spineBankRad = std::clamp( latSpd / std::max( 400.0f, cfg.boostFlightCruiseSpeedCmS ) * 0.65f, -0.70f, 0.70f );
			c.leftFootPosCm = pos + left * hipHalf - fwd * ( 0.14f * standH );
			c.rightFootPosCm = pos + right * hipHalf - fwd * ( 0.10f * standH );
			c.leftHandPosCm = c.pelvisArcPosCm + left * ( halfShoulder * 1.4f ) + fwd * ( 0.16f * standH );
			c.rightHandPosCm = c.pelvisArcPosCm + right * ( halfShoulder * 1.4f ) + fwd * ( 0.16f * standH );
			c.legPowerW = 0.0f; // Thruster-driven flight
			return c;
		}

		case ExtendedMovementMode::None:
			break;
	}

	// Base movement modes (Vaulting / Mantling / Hanging / Grounded / SkillRoll)
	if ( baseMov.mode == MovementMode::Vaulting || baseMov.mode == MovementMode::Mantling ) {
		const TraversalOpportunity& opp = baseMov.activeTraversal;
		const float u = clamp01( baseMov.traversalNormalizedTime );
		c.wallContactNormal = opp.wallNormal;
		c.pelvisArcPosCm = pos + up * ( 0.56f * standH );
		if ( baseMov.mode == MovementMode::Vaulting ) {
			const bool leftOnly = ( opp.vaultHand == VaultHandedness::LeftHand );
			const bool rightOnly = ( opp.vaultHand == VaultHandedness::RightHand );
			c.leftHandActive = ( leftOnly || opp.vaultHand == VaultHandedness::TwoHanded ) && ( u >= 0.18f && u <= 0.62f );
			c.rightHandActive = ( rightOnly || opp.vaultHand == VaultHandedness::TwoHanded ) && ( u >= 0.18f && u <= 0.62f );
			c.spineBankRad = leftOnly ? 0.36f : ( rightOnly ? -0.36f : 0.0f );
			c.spinePitchRad = 0.42f * std::sin( u * kPi );
		} else {
			c.leftHandActive = ( u >= 0.15f && u <= 0.78f );
			c.rightHandActive = ( u >= 0.15f && u <= 0.78f );
			c.spinePitchRad = 0.55f * std::sin( u * kPi );
		}
		c.leftHandPosCm = opp.leftHandAnchorCm;
		c.rightHandPosCm = opp.rightHandAnchorCm;
		c.leftHandNormal = opp.surfaceNormal;
		c.rightHandNormal = opp.surfaceNormal;
		c.leftFootActive = ( u < 0.18f || u > 0.85f );
		c.rightFootActive = ( u < 0.18f || u > 0.85f );
		c.leftFootPosCm = ( u < 0.5f ) ? opp.approachPosCm : opp.landingPosCm;
		c.rightFootPosCm = ( u < 0.5f ) ? opp.approachPosCm : opp.landingPosCm;
		c.leftFootNormal = opp.landingNormal;
		c.rightFootNormal = opp.landingNormal;
		c.legPowerW = totalMass * 3.8f;
		c.leftArmPowerW = c.leftHandActive ? ( totalMass * 2.6f ) : 12.0f;
		c.rightArmPowerW = c.rightHandActive ? ( totalMass * 2.6f ) : 12.0f;
		c.gripPowerW = ( c.leftHandActive || c.rightHandActive ) ? ( totalMass * 1.4f ) : 0.0f;
		return c;
	}

	if ( ext.enemyVaultTriggeredThisTick ) {
		c.pelvisArcPosCm = ext.enemyVaultApexCm;
		c.spinePitchRad = 0.48f;
		c.spineBankRad = 0.25f;
		c.leftHandActive = true;
		c.rightHandActive = true;
		c.leftHandPosCm = ext.enemyVaultApexCm - up * 32.0f + left * ( 0.5f * halfShoulder );
		c.rightHandPosCm = ext.enemyVaultApexCm - up * 32.0f + right * ( 0.5f * halfShoulder );
		c.leftHandNormal = up;
		c.rightHandNormal = up;
		c.leftFootActive = true;
		c.rightFootActive = true;
		c.leftFootPosCm = pos + left * hipHalf;
		c.rightFootPosCm = pos + right * hipHalf;
		c.leftFootNormal = baseMov.groundNormal;
		c.rightFootNormal = baseMov.groundNormal;
		c.legPowerW = totalMass * 4.4f;
		c.leftArmPowerW = totalMass * 1.9f;
		c.rightArmPowerW = totalMass * 1.9f;
		c.gripPowerW = totalMass * 1.1f;
		return c;
	}

	if ( ext.skillRollActive ) {
		const float u = 1.0f - clamp01( ext.skillRollTimerSec / std::max( 0.05f, cfg.skillRollDurationSec ) );
		c.pelvisArcPosCm = pos + up * ( 0.30f * standH );
		c.spinePitchRad = u * kTwoPi;
		c.spineBankRad = 0.32f;
		c.rightHandActive = ( u < 0.45f );
		c.rightHandPosCm = pos + fwd * 26.0f + right * 14.0f;
		c.rightHandNormal = baseMov.groundNormal;
		c.leftFootActive = ( u > 0.75f );
		c.rightFootActive = ( u > 0.75f );
		c.leftFootPosCm = pos + left * hipHalf;
		c.rightFootPosCm = pos + right * hipHalf;
		c.legPowerW = totalMass * 3.2f;
		c.rightArmPowerW = totalMass * 1.6f;
		return c;
	}

	// Grounded / crouched / airborne baseline contacts with load-balance tilt
	c.spineBankRad = lb.lateralTiltRad;
	c.spinePitchRad = lb.pitchLeanRad;
	c.leftFootActive = baseMov.grounded;
	c.rightFootActive = baseMov.grounded;
	c.leftFootPosCm = pos + left * hipHalf;
	c.rightFootPosCm = pos + right * hipHalf;
	c.leftFootNormal = baseMov.groundNormal;
	c.rightFootNormal = baseMov.groundNormal;
	c.leftHandPosCm = c.pelvisArcPosCm + left * ( halfShoulder + 6.0f ) + up * 6.0f;
	c.rightHandPosCm = c.pelvisArcPosCm + right * ( halfShoulder + 6.0f ) + up * 6.0f;
	c.legPowerW = std::max( 0.0f, baseMov.mechanicalPowerDemandW ) + lb.extraMetabolicPowerW;
	c.leftArmPowerW = lb.braceLeft01 * cfg.bracePowerW;
	c.rightArmPowerW = lb.braceRight01 * cfg.bracePowerW;
	c.gripPowerW = ( lb.braceLeft01 + lb.braceRight01 ) * ( 0.6f * cfg.bracePowerW );
	return c;
}

} // namespace kinetic_parkour_detail

// ============================================================================
// 10. ContinuousTraversalComposer (Move N -> Move N+1 Lookahead Chaining)
// ============================================================================

struct ChainLookaheadContext {
	CharacterMovementState baseMovement{};
	ExtendedKineticState extendedState{};
	CharacterArchetypeProfile profile{};
	TerrainSurfaceState terrain{};
	HandAvailability handAvailability = HandAvailability::BothFree;
	ParkourVerticalIntent verticalIntent = ParkourVerticalIntent::Neutral;
	uint64_t ignoredWallColliderId = 0u;
	uint32_t collisionLayerMask = ~0u;
};

class ContinuousTraversalComposer {
	KineticParkourAndFlowConfig cfg_{};

public:
	explicit ContinuousTraversalComposer( const KineticParkourAndFlowConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const KineticParkourAndFlowConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const KineticParkourAndFlowConfig& config() const noexcept { return cfg_; }

	// Zero-allocation lookahead composer: predicts Move N exit state & velocity, probes
	// TraversalDetector + wall-run / grapple / zipline / low-gap slide opportunities at
	// Move N's predicted exit, and emits a deterministic TraversalHandoffContract (+ rig contacts).
	[[nodiscard]] TraversalHandoffContract
	composeChainLookahead( const engine::physics::collision::frontier::SceneQueryWorld& world,
						   const TraversalDetector* detector,
						   std::span<const GrappleAnchor> grappleAnchors,
						   std::span<const ZiplineCable> ziplines,
						   const ChainLookaheadContext& ctx,
						   ParkourRigContacts* outRigContacts = nullptr ) const noexcept {
		TraversalHandoffContract out{};
		const CharacterBodySpec body = ctx.profile.deriveBodySpec();
		const auto& baseMov = ctx.baseMovement;
		const auto& ext = ctx.extendedState;
		const auto& caps = ctx.profile.capabilities;

		out.lastGrade = ext.lastTimingGrade;
		out.chainComboCount = ext.chainComboCount;
		out.flowMomentum01 = ext.flowMomentum01;

		// Tighten handoff blend & inertialization half-life at high flow / PerfectMastery
		const float masterySpeedup =
			( ext.lastTimingGrade == ParkourTimingGrade::PerfectMastery )
				? 0.72f
				: ( ext.lastTimingGrade == ParkourTimingGrade::Clean ? 0.85f : 1.0f );
		out.handoffBlendSec = std::max( 0.04f, cfg_.defaultHandoffBlendSec * masterySpeedup );
		out.inertializeHalfLifeSec = std::max( 0.03f, cfg_.defaultInertializeHalfLifeSec * masterySpeedup );

		if ( outRigContacts != nullptr ) {
			*outRigContacts = kinetic_parkour_detail::buildParkourRigContacts(
				body, baseMov, ext, cfg_, ext.loadBalance );
		}

		// Predict exit pose, exit velocity, exit support foot, and whether lookahead window is open
		const bool useExtLaunchPose =
			( ext.mode != ExtendedMovementMode::None || ext.wallKickTriggeredThisTick ||
			  ext.airDashTriggeredThisTick || ext.grappleReleaseBoostThisTick || ext.skillRollActive ||
			  ext.enemyVaultTriggeredThisTick );
		V3 exitPos = useExtLaunchPose ? ext.feetPositionCm : baseMov.feetPositionCm;
		V3 exitVel = useExtLaunchPose ? ext.velocityCmS : baseMov.velocityCmS;
		float exitYaw = useExtLaunchPose ? ext.yawRad : baseMov.yawRad;
		MovementMode predictedMode = MovementMode::Airborne;
		uint64_t ignoreWallId = ctx.ignoredWallColliderId;
		bool lookaheadEligible = false;

		const float horizon = std::max( 0.05f, cfg_.chainLookaheadHorizonSec );
		const float gCmS2 = ( 2.0f * std::max( 1.0f, ctx.profile.jumpApexHeightCm ) ) /
							( std::max( 0.05f, ctx.profile.timeToJumpApexSec ) *
							  std::max( 0.05f, ctx.profile.timeToJumpApexSec ) );

		if ( ext.mode != ExtendedMovementMode::None ) {
			lookaheadEligible = true;
			switch ( ext.mode ) {
				case ExtendedMovementMode::WallRunningLeft:
				case ExtendedMovementMode::WallRunningRight: {
					const float tRem = std::min( horizon, std::max( 0.12f, ext.wallRunRemainingSec ) );
					exitPos = ext.feetPositionCm + ext.velocityCmS * tRem;
					exitPos.z -= 0.5f * gCmS2 * cfg_.wallRunGravityScale * tRem * tRem;
					exitVel = ext.velocityCmS;
					exitVel.z -= gCmS2 * cfg_.wallRunGravityScale * tRem;
					ignoreWallId = ext.wallColliderId;
					out.exitSupportFoot = ( ext.mode == ExtendedMovementMode::WallRunningLeft ) ? 1u : 0u;
					predictedMode = MovementMode::Airborne;
					break;
				}
				case ExtendedMovementMode::Sliding: {
					exitPos = ext.feetPositionCm + ext.velocityCmS * horizon;
					exitVel = ext.velocityCmS;
					out.exitSupportFoot = 0u;
					predictedMode = MovementMode::Grounded;
					break;
				}
				case ExtendedMovementMode::GrappleSwinging:
				case ExtendedMovementMode::GrappleZipping:
				case ExtendedMovementMode::Ziplining:
				case ExtendedMovementMode::Gliding:
				case ExtendedMovementMode::BoostedFlight: {
					exitPos = ext.feetPositionCm + ext.velocityCmS * horizon;
					exitVel = ext.velocityCmS;
					out.exitSupportFoot = 2u;
					predictedMode = MovementMode::Airborne;
					break;
				}
				case ExtendedMovementMode::Prone:
				case ExtendedMovementMode::Swimming:
					lookaheadEligible = false;
					out.exitSupportFoot = 2u;
					break;
				case ExtendedMovementMode::None:
					break;
			}
		} else if ( baseMov.mode == MovementMode::Vaulting || baseMov.mode == MovementMode::Mantling ) {
			lookaheadEligible =
				( baseMov.traversalNormalizedTime >= ctx.profile.agency.chainLookaheadNormalizedTime );
			exitPos = baseMov.activeTraversal.landingPosCm;
			exitYaw = baseMov.activeTraversal.targetYawRad;
			const V3 fwdExit = kinetic_parkour_detail::forwardFromYaw( exitYaw );
			const float exitSpd = std::max( kinetic_parkour_detail::horizLength( baseMov.velocityCmS ),
											body.jogSpeedCmS );
			exitVel = fwdExit * exitSpd;
			predictedMode = MovementMode::Grounded;
			if ( baseMov.mode == MovementMode::Vaulting ) {
				out.exitSupportFoot =
					( baseMov.activeTraversal.vaultHand == VaultHandedness::RightHand ) ? 0u : 1u;
			} else {
				out.exitSupportFoot = 1u;
			}
		} else if ( baseMov.mode == MovementMode::Airborne || ext.skillRollActive ||
					ext.wallKickTriggeredThisTick || ext.airDashTriggeredThisTick ||
					ext.grappleReleaseBoostThisTick ) {
			lookaheadEligible = true;
			const V3 srcPos = useExtLaunchPose ? ext.feetPositionCm : baseMov.feetPositionCm;
			const V3 srcVel = useExtLaunchPose ? ext.velocityCmS : baseMov.velocityCmS;
			exitPos = srcPos + srcVel * horizon;
			exitPos.z -= 0.5f * gCmS2 * horizon * horizon;
			exitVel = srcVel;
			exitVel.z -= gCmS2 * horizon;
			out.exitSupportFoot = 2u;
			predictedMode = MovementMode::Airborne;
		} else {
			// Grounded high-speed run lookahead for seamless slide/vault priming
			const float spd = kinetic_parkour_detail::horizLength( baseMov.velocityCmS );
			lookaheadEligible = ( spd >= body.jogSpeedCmS * 0.85f );
			exitPos = baseMov.feetPositionCm + baseMov.velocityCmS * ( 0.5f * horizon );
			exitVel = baseMov.velocityCmS;
			predictedMode = MovementMode::Grounded;
			out.exitSupportFoot = 2u;
		}

		out.exitSpeedCmS = simd_length( exitVel );
		if ( !lookaheadEligible ) {
			return out;
		}

		const V3 exitFwd = kinetic_parkour_detail::safeNormalizeXY(
			exitVel, kinetic_parkour_detail::forwardFromYaw( exitYaw ) );
		exitYaw = kinetic_parkour_detail::yawFromDirXY( exitFwd );

		// 1. Probe TraversalDetector at predicted exit pose for chained Vault / Mantle / Ledge / Ladder / DropOff
		if ( detector != nullptr ) {
			TraversalQueryContext q{};
			q.feetPositionCm = exitPos;
			q.velocityCmS = exitVel;
			q.forwardDirXY = V2{ exitFwd.x, exitFwd.y };
			q.yawRad = exitYaw;
			q.currentMode = predictedMode;
			q.handAvailability = ctx.handAvailability;
			q.collisionLayerMask = ctx.collisionLayerMask;
			q.wantDropToHang = ( ctx.verticalIntent == ParkourVerticalIntent::ParkourDown );
			q.wantVaultOrClimb = ( ctx.verticalIntent != ParkourVerticalIntent::ParkourDown );

			const TraversalDetectionResult det = detector->detect( world, body, q );
			if ( det.found ) {
				bool allowed = true;
				switch ( det.best.kind ) {
					case TraversalOpportunityKind::Vault:
						allowed = caps.canVault;
						break;
					case TraversalOpportunityKind::Mantle:
						allowed = caps.canMantle;
						break;
					case TraversalOpportunityKind::LedgeCatch:
					case TraversalOpportunityKind::LedgeDropToHang:
						allowed = caps.canLedgeHang;
						break;
					case TraversalOpportunityKind::LadderMountBottom:
					case TraversalOpportunityKind::LadderMountTop:
					case TraversalOpportunityKind::LadderAirCatch:
						allowed = caps.canClimbLadder;
						break;
					case TraversalOpportunityKind::DropOff:
						allowed = true;
						break;
					case TraversalOpportunityKind::None:
						allowed = false;
						break;
				}
				if ( allowed ) {
					out.hasNextChainedMove = true;
					out.nextOpportunity = det.best;
					out.nextExtendedMode = ExtendedMovementMode::None;
					return out;
				}
			}
		}

		// 2. Probe lateral Wall-Run opportunity at predicted exit pose
		if ( caps.canWallRun && kinetic_parkour_detail::horizLength( exitVel ) >= cfg_.wallRunMinEntrySpeedCmS ) {
			const WallRunProbeHit wallHit = kinetic_parkour_detail::probeWallRunAt(
				world, cfg_, body, exitPos, exitVel, exitYaw, ignoreWallId, ctx.collisionLayerMask );
			if ( wallHit.found ) {
				out.hasNextChainedMove = true;
				out.nextExtendedMode =
					wallHit.isRightSide ? ExtendedMovementMode::WallRunningRight : ExtendedMovementMode::WallRunningLeft;
				return out;
			}
		}

		// 3. Probe Zipline cable at predicted exit pose
		if ( caps.canZipline && !ziplines.empty() && ext.mode != ExtendedMovementMode::Ziplining ) {
			const ZiplineProbeHit zipHit =
				kinetic_parkour_detail::probeZiplinesAt( body, ziplines, exitPos, exitVel, exitYaw );
			if ( zipHit.found ) {
				out.hasNextChainedMove = true;
				out.nextExtendedMode = ExtendedMovementMode::Ziplining;
				return out;
			}
		}

		// 4. Probe Grapple anchor at predicted exit pose
		if ( ( caps.canGrappleSwing || caps.canGrappleZip ) && !grappleAnchors.empty() &&
			 ext.mode != ExtendedMovementMode::GrappleSwinging &&
			 ext.mode != ExtendedMovementMode::GrappleZipping ) {
			const GrappleProbeHit gHit = kinetic_parkour_detail::probeGrappleAnchorsAt(
				world, cfg_, body, grappleAnchors, exitPos, exitYaw, caps.canGrappleSwing, caps.canGrappleZip,
				!caps.canGrappleSwing, ctx.collisionLayerMask );
			if ( gHit.found ) {
				out.hasNextChainedMove = true;
				out.nextExtendedMode = ( caps.canGrappleSwing && gHit.anchor.allowSwing )
										   ? ExtendedMovementMode::GrappleSwinging
										   : ExtendedMovementMode::GrappleZipping;
				return out;
			}
		}

		// 5. Probe low overhead gap ahead that invites a seamless Crouch-Slide chain
		if ( caps.canSlide && predictedMode == MovementMode::Grounded &&
			 kinetic_parkour_detail::horizLength( exitVel ) >= cfg_.slideMinEntrySpeedCmS ) {
			const float standH = kinetic_parkour_detail::standingHeightFromBody( body );
			const float r = std::max( 4.0f, body.capsuleRadiusCm );
			const float slideH = std::min( cfg_.slideClearanceHeightCm,
										   kinetic_parkour_detail::crouchedHeightFromBody( body ) );
			const V3 aheadFeet = exitPos + exitFwd * std::max( 60.0f, r * 2.5f );
			const bool standBlocked = !kinetic_parkour_detail::hasCapsuleClearanceAt(
				world, aheadFeet, r, body.standingHalfHeightCm, ctx.collisionLayerMask );
			const float slideRad = std::min( r, std::max( 4.0f, 0.45f * slideH ) );
			const float slideHalf = std::max( 1.0f, 0.5f * slideH - slideRad );
			const bool slideClear = kinetic_parkour_detail::hasCapsuleClearanceAt(
				world, aheadFeet, slideRad, slideHalf, ctx.collisionLayerMask );
			if ( standBlocked && slideClear && standH > slideH + 10.0f ) {
				out.hasNextChainedMove = true;
				out.nextExtendedMode = ExtendedMovementMode::Sliding;
				return out;
			}
		}

		return out;
	}
};

// ============================================================================
// 11. KineticFlowEngine (Unified Extended Modes + Load-Balance + Chaining)
// ============================================================================

class KineticFlowEngine {
	using SceneQueryWorld = engine::physics::collision::frontier::SceneQueryWorld;
	using CharacterCapsule = engine::physics::collision::frontier::CharacterCapsule;
	using CharacterMoveResult = engine::physics::collision::frontier::CharacterMoveResult;
	using CharacterMoveWorkspace = engine::physics::collision::frontier::CharacterMoveWorkspace;
	using ScrewCcdAndSceneQueriesConfig =
		engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig;

	KineticParkourAndFlowConfig cfg_{};
	LoadBalanceAndFootingSolver loadBalanceSolver_{};
	ContinuousTraversalComposer composer_{};
	CharacterMoveWorkspace moveWorkspace_{};

	std::vector<GrappleAnchor> grappleAnchors_{};
	std::vector<ZiplineCable> ziplines_{};

	ExtendedKineticState state_{};

	// Internal continuous tracking (zero steady-state allocs, lock-free)
	V3 prevVelocityCmS_{};
	bool hasPrevVelocity_ = false;
	uint64_t lastKickedWallId_ = 0u;
	float wallReattachCooldownTimerSec_ = 0.0f;
	ZiplineCable activeZipline_{};
	bool activeZiplineReversed_ = false;
	GrappleAnchor activeGrappleAnchor_{};

	void reserveInitialStorage() {
		const uint32_t gCap = ( cfg_.maxGrappleAnchors > 0u )
								  ? std::min( cfg_.initialGrappleCapacity, cfg_.maxGrappleAnchors )
								  : cfg_.initialGrappleCapacity;
		if ( gCap > 0u && grappleAnchors_.capacity() < gCap ) {
			grappleAnchors_.reserve( gCap );
		}
		const uint32_t zCap = ( cfg_.maxZiplines > 0u )
								  ? std::min( cfg_.initialZiplineCapacity, cfg_.maxZiplines )
								  : cfg_.initialZiplineCapacity;
		if ( zCap > 0u && ziplines_.capacity() < zCap ) {
			ziplines_.reserve( zCap );
		}
	}

	[[nodiscard]] static float derivedGravityCmS2( const CharacterArchetypeProfile& profile ) noexcept {
		const float H = std::max( 1.0f, kinetic_parkour_detail::sanitizeFinite( profile.jumpApexHeightCm, 110.0f ) );
		const float T = std::max( 0.05f, kinetic_parkour_detail::sanitizeFinite( profile.timeToJumpApexSec, 0.47f ) );
		return ( 2.0f * H ) / ( T * T );
	}

	void applyTimingOutcome( const TimingEvalResult& timing, float flowGain ) noexcept {
		if ( !timing.accepted ) {
			return;
		}
		state_.lastTimingGrade = timing.grade;
		++state_.chainComboCount;
		float gradeBonus = 0.0f;
		switch ( timing.grade ) {
			case ParkourTimingGrade::PerfectMastery:
				gradeBonus = 0.32f;
				break;
			case ParkourTimingGrade::Clean:
				gradeBonus = 0.22f;
				break;
			case ParkourTimingGrade::Standard:
				gradeBonus = 0.14f;
				break;
			case ParkourTimingGrade::Assisted:
				gradeBonus = 0.08f;
				break;
			case ParkourTimingGrade::None:
				break;
		}
		state_.flowMomentum01 = kinetic_parkour_detail::clamp01( state_.flowMomentum01 + flowGain + gradeBonus );
	}

	void enterMode( ExtendedMovementMode nextMode ) noexcept {
		if ( state_.mode != nextMode ) {
			state_.mode = nextMode;
			state_.modeElapsedSec = 0.0f;
			state_.modeNormalizedTime = 0.0f;
			state_.modeChangedThisTick = true;
		}
	}

	[[nodiscard]] CharacterMoveResult moveCapsule( const SceneQueryWorld& world, V3 deltaCm, bool wasGrounded,
												   uint32_t layerMask ) {
		CharacterCapsule cap{};
		cap.radiusCm = state_.currentRadiusCm;
		cap.halfHeightCm = state_.currentHalfHeightCm;
		cap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
		cap.centerCm = kinetic_parkour_detail::capsuleCenterFromFeet( state_.feetPositionCm, state_.currentRadiusCm,
																	  state_.currentHalfHeightCm );
		// Separate a flush-on-floor capsule by skinWidth before sweeping so grounded step-down snap
		// never reports startedPenetrating on frame 0 after reset() or posture height changes.
		if ( wasGrounded ) {
			const float initialDist = world.minDistanceToScene( cap, layerMask );
			if ( initialDist <= 0.0f ) {
				const float lift = std::max( 0.05f, world.config().characterSkinWidthCm + 0.05f );
				CharacterCapsule lifted = cap;
				lifted.centerCm.z += lift;
				if ( world.minDistanceToScene( lifted, layerMask ) > initialDist ) {
					cap = lifted;
				}
			}
		}
		const CharacterMoveResult res =
			world.moveCharacterCapsule( cap, deltaCm, wasGrounded, moveWorkspace_, layerMask );
		state_.feetPositionCm = kinetic_parkour_detail::feetFromCapsuleCenter(
			res.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
		return res;
	}

	void computeLowCapsule( const CharacterBodySpec& body, float targetHeightCm, float& outRadiusCm,
							float& outHalfHeightCm ) const noexcept {
		const float baseR = std::max( 4.0f, body.capsuleRadiusCm );
		const float h = std::max( 16.0f, targetHeightCm );
		outRadiusCm = std::min( baseR, std::max( 4.0f, 0.45f * h ) );
		outHalfHeightCm = std::max( 1.0f, 0.5f * h - outRadiusCm );
	}

	void restoreStandingCapsule( const CharacterBodySpec& body ) noexcept {
		state_.currentRadiusCm = body.capsuleRadiusCm;
		state_.currentHalfHeightCm = body.standingHalfHeightCm;
	}

	void tryEvaluateSkillRoll( const CharacterArchetypeProfile& profile, const CharacterBodySpec& body,
							   const ExtendedKineticInput& input ) noexcept {
		if ( !profile.capabilities.canSkillRoll || state_.skillRollActive ) {
			return;
		}
		const auto& bm = input.baseMovement;
		if ( !( bm.landedThisTick || bm.hardLandedThisTick ) ) {
			return;
		}
		const float impactSpeed = std::max( std::fabs( bm.landingImpactSpeedCmS ), std::fabs( bm.velocityCmS.z ) );
		if ( impactSpeed < cfg_.skillRollMinImpactSpeedCmS ) {
			return;
		}
		const bool pressed =
			input.skillRollPressed || input.intent.dodgePressed || input.intent.crouchTogglePressed;
		const bool flowHeld = input.parkourFlowHeld || input.slideOrProneHeld || input.intent.crouchHeld;
		const TimingEvalResult timing = profile.agency.evaluateTiming(
			profile.agency.skillRollPolicy, input.actionTimingErrorSec, pressed, flowHeld );
		if ( !timing.accepted ) {
			return;
		}

		state_.skillRollActive = true;
		state_.skillRollTimerSec = cfg_.skillRollDurationSec;
		switch ( timing.grade ) {
			case ParkourTimingGrade::PerfectMastery:
				state_.landingImpactMitigation01 = 0.92f;
				break;
			case ParkourTimingGrade::Clean:
				state_.landingImpactMitigation01 = 0.80f;
				break;
			case ParkourTimingGrade::Standard:
				state_.landingImpactMitigation01 = 0.65f;
				break;
			case ParkourTimingGrade::Assisted:
				state_.landingImpactMitigation01 = 0.50f;
				break;
			case ParkourTimingGrade::None:
				state_.landingImpactMitigation01 = 0.0f;
				break;
		}

		const V3 rollDir = kinetic_parkour_detail::safeNormalizeXY(
			V3{ input.intent.moveWorldXY.x, input.intent.moveWorldXY.y, 0.0f },
			kinetic_parkour_detail::safeNormalizeXY( state_.velocityCmS,
													 kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) ) );
		const float currHoriz = kinetic_parkour_detail::horizLength( state_.velocityCmS );
		const float impactBonus = std::min( cfg_.skillRollMaxImpactBonusCmS,
											impactSpeed * cfg_.skillRollImpactToForwardRatio *
												timing.momentumRetention01 );
		const float baseTarget = std::max( currHoriz, body.runSpeedCmS * timing.momentumRetention01 );
		const float finalSpeed =
			std::min( body.dashSpeedCmS * 1.30f, baseTarget * timing.speedBoostFactor + impactBonus );
		state_.velocityCmS = V3{ rollDir.x * finalSpeed, rollDir.y * finalSpeed, 0.0f };
		state_.yawRad = kinetic_parkour_detail::yawFromDirXY( rollDir );
		applyTimingOutcome( timing, 0.14f );
	}

	void tryEvaluateQuickTurn180( const CharacterArchetypeProfile& profile, const ExtendedKineticInput& input,
								  float dtSec ) noexcept {
		if ( profile.capabilities.canQuickTurn180 && input.quickTurn180Pressed && !state_.quickTurn180Active ) {
			state_.quickTurn180Active = true;
			state_.quickTurnElapsedSec = 0.0f;
			state_.quickTurnStartYawRad = state_.yawRad;
			state_.quickTurnTargetYawRad = kinetic_parkour_detail::wrapAnglePi( state_.yawRad + kinetic_parkour_detail::kPi );
		}
		if ( state_.quickTurn180Active ) {
			state_.quickTurnElapsedSec += dtSec;
			const float dur = std::max( 0.02f, cfg_.quickTurn180DurationSec );
			const float u = kinetic_parkour_detail::smoothstep01( state_.quickTurnElapsedSec / dur );
			const float delta =
				kinetic_parkour_detail::wrapAnglePi( state_.quickTurnTargetYawRad - state_.quickTurnStartYawRad );
			state_.yawRad = kinetic_parkour_detail::wrapAnglePi( state_.quickTurnStartYawRad + delta * u );
			if ( state_.quickTurnElapsedSec >= dur ) {
				state_.yawRad = state_.quickTurnTargetYawRad;
				state_.quickTurn180Active = false;
			}
		}
	}

	void tryEvaluateAirDash( const CharacterArchetypeProfile& profile, const ExtendedKineticInput& input ) noexcept {
		if ( !profile.capabilities.canAirDash || !input.airDashPressed ) {
			return;
		}
		const bool isAirborne =
			( state_.mode == ExtendedMovementMode::None && !input.baseMovement.grounded ) ||
			state_.mode == ExtendedMovementMode::Gliding || state_.mode == ExtendedMovementMode::BoostedFlight;
		if ( !isAirborne || state_.airDashChargesRemaining == 0u || state_.airDashCooldownSec > 0.0f ) {
			return;
		}
		const V3 dashDir = kinetic_parkour_detail::safeNormalizeXY(
			V3{ input.intent.moveWorldXY.x, input.intent.moveWorldXY.y, 0.0f },
			kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) );
		state_.velocityCmS = V3{ dashDir.x * cfg_.airDashSpeedCmS, dashDir.y * cfg_.airDashSpeedCmS,
								 std::max( state_.velocityCmS.z * 0.20f, cfg_.airDashUpLiftCmS ) };
		state_.yawRad = kinetic_parkour_detail::yawFromDirXY( dashDir );
		--state_.airDashChargesRemaining;
		state_.airDashCooldownSec = cfg_.airDashCooldownSec;
		state_.airDashTriggeredThisTick = true;
		state_.flowMomentum01 = kinetic_parkour_detail::clamp01( state_.flowMomentum01 + 0.16f );
	}

	void tryEvaluateEnemyVaultOver( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
									const CharacterBodySpec& body, const ExtendedKineticInput& input ) {
		if ( !profile.capabilities.canEnemyVaultOver || !input.hasEnemyVaultTarget ) {
			return;
		}
		const bool triggered =
			input.intent.traversalPressed || input.intent.jumpPressed || input.intent.dodgePressed;
		if ( !triggered ) {
			return;
		}
		const V3 toEnemy = input.enemyVaultTargetPosCm - state_.feetPositionCm;
		const float horizDist = kinetic_parkour_detail::horizLength( toEnemy );
		if ( horizDist > cfg_.enemyVaultMaxRangeCm || horizDist < 10.0f ) {
			return;
		}
		const V3 vaultDir = kinetic_parkour_detail::safeNormalizeXY(
			toEnemy, kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) );
		const float landingOffset = std::max( body.capsuleRadiusCm * 2.5f, 75.0f );
		const V3 landingPos =
			V3{ input.enemyVaultTargetPosCm.x + vaultDir.x * landingOffset,
				input.enemyVaultTargetPosCm.y + vaultDir.y * landingOffset, state_.feetPositionCm.z };
		if ( !kinetic_parkour_detail::hasCapsuleClearanceAt(
				 world, landingPos, body.capsuleRadiusCm, body.standingHalfHeightCm, input.collisionLayerMask ) ) {
			return;
		}
		const float clearanceZ = input.enemyVaultTargetPosCm.z +
								 std::max( 80.0f, input.enemyVaultTargetHeightCm ) +
								 cfg_.enemyVaultClearanceMarginCm;
		const float preserveSpeed =
			std::max( kinetic_parkour_detail::horizLength( state_.velocityCmS ), body.runSpeedCmS );
		state_.feetPositionCm = landingPos;
		state_.velocityCmS = V3{ vaultDir.x * preserveSpeed, vaultDir.y * preserveSpeed, 0.0f };
		state_.yawRad = kinetic_parkour_detail::yawFromDirXY( -vaultDir );
		state_.enemyVaultTriggeredThisTick = true;
		state_.enemyVaultApexCm =
			V3{ input.enemyVaultTargetPosCm.x, input.enemyVaultTargetPosCm.y, clearanceZ };
		++state_.chainComboCount;
		state_.flowMomentum01 = kinetic_parkour_detail::clamp01( state_.flowMomentum01 + 0.20f );
	}

	// ---- Mode Entry Arbitrator (when currently in ExtendedMovementMode::None) ----
	void evaluateExtendedModeEntries( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
									  const CharacterBodySpec& body, const ExtendedKineticInput& input ) {
		const auto& caps = profile.capabilities;
		const auto& bm = input.baseMovement;
		const float standH = kinetic_parkour_detail::standingHeightFromBody( body );

		// 1. Swimming entry (deep water submersion takes physical priority)
		if ( caps.canSwim && input.terrain.hasWater ) {
			const float submersionDepth = input.terrain.waterSurfaceZCm - state_.feetPositionCm.z;
			const float submersionRatio = submersionDepth / std::max( 10.0f, standH );
			if ( submersionRatio >= cfg_.swimEntrySubmersionRatio ) {
				enterMode( ExtendedMovementMode::Swimming );
				restoreStandingCapsule( body );
				state_.swimSubmersion01 = kinetic_parkour_detail::clamp01( submersionRatio );
				return;
			}
		}

		// 2. 3D Boosted Flight entry (capability-gated mech/jetpack mode)
		if ( caps.canBoostFlight &&
			 ( input.boostFlightTogglePressed ||
			   ( !bm.grounded && ( input.boostHoverHeld || input.assaultBoostHeld ) ) ) ) {
			enterMode( ExtendedMovementMode::BoostedFlight );
			restoreStandingCapsule( body );
			return;
		}

		// 3. Zipline entry
		if ( caps.canZipline && !ziplines_.empty() &&
			 ( input.ziplineInteractPressed || input.intent.traversalPressed ||
			   ( !bm.grounded && input.parkourFlowHeld ) ) ) {
			const ZiplineProbeHit zHit = kinetic_parkour_detail::probeZiplinesAt(
				body, ziplines_, state_.feetPositionCm, state_.velocityCmS, state_.yawRad );
			if ( zHit.found ) {
				activeZipline_ = zHit.cable;
				activeZiplineReversed_ = zHit.reversedDirection;
				state_.activeAnchorId = zHit.cable.id;
				state_.activeAnchorPosCm = zHit.closestPointCm;
				state_.ziplineProgress01 = zHit.progress01;
				const float entrySpd =
					std::clamp( simd_length( state_.velocityCmS ), cfg_.ziplineMinSpeedCmS, cfg_.ziplineMaxSpeedCmS );
				state_.velocityCmS = zHit.travelTangent * entrySpd;
				state_.yawRad = kinetic_parkour_detail::yawFromDirXY( zHit.travelTangent );
				restoreStandingCapsule( body );
				enterMode( ExtendedMovementMode::Ziplining );
				return;
			}
		}

		// 4. Grapple Swing / Grapple Zip entry
		if ( ( caps.canGrappleSwing || caps.canGrappleZip ) && !grappleAnchors_.empty() &&
			 ( input.grapplePressed || ( input.grappleHeld && !bm.grounded ) ||
			   ( input.parkourFlowHeld && !bm.grounded && input.verticalIntent == ParkourVerticalIntent::ParkourUp ) ) ) {
			const bool preferZip =
				input.grappleZipRequested || !caps.canGrappleSwing;
			const GrappleProbeHit gHit = kinetic_parkour_detail::probeGrappleAnchorsAt(
				world, cfg_, body, grappleAnchors_, state_.feetPositionCm, state_.yawRad, caps.canGrappleSwing,
				caps.canGrappleZip, preferZip, input.collisionLayerMask );
			if ( gHit.found ) {
				const TimingEvalResult timing = profile.agency.evaluateTiming(
					profile.agency.grapplePolicy, input.actionTimingErrorSec,
					input.grapplePressed || input.grappleZipRequested, input.parkourFlowHeld || input.grappleHeld );
				if ( timing.accepted ) {
					activeGrappleAnchor_ = gHit.anchor;
					state_.activeAnchorId = gHit.anchor.id;
					state_.activeAnchorPosCm = gHit.anchor.worldPosCm;
					restoreStandingCapsule( body );
					applyTimingOutcome( timing, 0.12f );
					const bool doZip = ( preferZip && caps.canGrappleZip && gHit.anchor.allowZip ) ||
									   ( !gHit.anchor.allowSwing && caps.canGrappleZip && gHit.anchor.allowZip );
					if ( doZip ) {
						enterMode( ExtendedMovementMode::GrappleZipping );
					} else {
						const V3 handPos = state_.feetPositionCm + V3{ 0.0f, 0.0f, 0.90f * standH };
						state_.grappleRopeLengthCm = std::clamp( simd_length( gHit.anchor.worldPosCm - handPos ),
																 cfg_.grappleMinRopeLengthCm, gHit.anchor.maxRangeCm );
						enterMode( ExtendedMovementMode::GrappleSwinging );
					}
					return;
				}
			}
		}

		// 5. Wall-Run entry (airborne or running adjacent to vertical wall)
		if ( caps.canWallRun && ( !bm.grounded || input.verticalIntent == ParkourVerticalIntent::ParkourUp ) &&
			 input.verticalIntent != ParkourVerticalIntent::ParkourDown ) {
			const float horizSpd = kinetic_parkour_detail::horizLength( state_.velocityCmS );
			if ( horizSpd >= cfg_.wallRunMinEntrySpeedCmS ) {
				const uint64_t ignoreId = ( wallReattachCooldownTimerSec_ > 0.0f ) ? lastKickedWallId_ : 0u;
				const WallRunProbeHit wHit = kinetic_parkour_detail::probeWallRunAt(
					world, cfg_, body, state_.feetPositionCm, state_.velocityCmS, state_.yawRad, ignoreId,
					input.collisionLayerMask );
				if ( wHit.found ) {
					const TimingEvalResult timing = profile.agency.evaluateTiming(
						profile.agency.wallRunPolicy, input.actionTimingErrorSec,
						input.intent.jumpPressed || input.intent.traversalPressed,
						input.parkourFlowHeld || input.intent.jumpHeld || input.intent.sprintHeld );
					if ( timing.accepted ) {
						state_.wallNormal = wHit.wallNormal;
						state_.wallColliderId = wHit.colliderId;
						state_.wallRunRemainingSec = cfg_.wallRunMaxDurationSec;
						const float runSpd =
							std::max( horizSpd * timing.momentumRetention01, cfg_.wallRunMinEntrySpeedCmS ) *
							timing.speedBoostFactor;
						state_.velocityCmS = V3{
							wHit.wallTangentXY.x * runSpd,
							wHit.wallTangentXY.y * runSpd,
							std::max( state_.velocityCmS.z * 0.45f,
									  cfg_.wallRunInitialUpSpeedCmS * timing.speedBoostFactor ),
						};
						state_.yawRad = kinetic_parkour_detail::yawFromDirXY( wHit.wallTangentXY );
						state_.airDashChargesRemaining = cfg_.airDashMaxCharges;
						restoreStandingCapsule( body );
						applyTimingOutcome( timing, 0.14f );
						enterMode( wHit.isRightSide ? ExtendedMovementMode::WallRunningRight
													: ExtendedMovementMode::WallRunningLeft );
						return;
					}
				}
			}
		}

		// 6. Gliding entry (airborne high above ground while holding glide)
		if ( caps.canGlide && !bm.grounded && input.glideHeld &&
			 state_.velocityCmS.z <= cfg_.glideEntryMaxVerticalSpeedCmS ) {
			const auto groundHit = kinetic_parkour_detail::castRay(
				world, state_.feetPositionCm + V3{ 0.0f, 0.0f, 10.0f }, V3{ 0.0f, 0.0f, -1.0f },
				cfg_.glideMinHeightAboveGroundCm + 15.0f, input.collisionLayerMask );
			const float heightAboveGround =
				groundHit.hit ? std::max( 0.0f, groundHit.t - 10.0f ) : ( cfg_.glideMinHeightAboveGroundCm + 100.0f );
			if ( heightAboveGround >= cfg_.glideMinHeightAboveGroundCm ) {
				state_.glideBankAngleRad = 0.0f;
				state_.glideAirspeedCmS =
					std::clamp( kinetic_parkour_detail::horizLength( state_.velocityCmS ), cfg_.glideCruiseSpeedCmS,
								cfg_.glideMaxAirspeedCmS );
				restoreStandingCapsule( body );
				enterMode( ExtendedMovementMode::Gliding );
				return;
			}
		}

		// 7. Crouch-Slide entry (high-speed grounded crouch/slide or ParkourDown)
		if ( caps.canSlide && bm.grounded ) {
			const float horizSpd = kinetic_parkour_detail::horizLength( state_.velocityCmS );
			const bool wantSlide = input.slideOrProneHeld || input.intent.crouchHeld ||
								   input.intent.crouchTogglePressed ||
								   ( input.verticalIntent == ParkourVerticalIntent::ParkourDown );
			if ( wantSlide && horizSpd >= cfg_.slideMinEntrySpeedCmS ) {
				const V3 slideDir = kinetic_parkour_detail::safeNormalizeXY(
					state_.velocityCmS, kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) );
				const float boostedSpd =
					std::min( body.dashSpeedCmS * 1.25f, horizSpd * cfg_.slideEntryBoostScale );
				state_.velocityCmS = V3{ slideDir.x * boostedSpd, slideDir.y * boostedSpd, 0.0f };
				state_.yawRad = kinetic_parkour_detail::yawFromDirXY( slideDir );
				const float slideH =
					std::min( cfg_.slideClearanceHeightCm, kinetic_parkour_detail::crouchedHeightFromBody( body ) );
				computeLowCapsule( body, slideH, state_.currentRadiusCm, state_.currentHalfHeightCm );
				enterMode( ExtendedMovementMode::Sliding );
				return;
			}
		}

		// 8. Prone entry (3-posture Standing <-> Crouched <-> Prone)
		if ( caps.canProne && bm.grounded ) {
			const bool wantProne =
				input.proneTogglePressed ||
				( bm.crouched && input.verticalIntent == ParkourVerticalIntent::ParkourDown &&
				  input.slideOrProneHeld );
			if ( wantProne ) {
				computeLowCapsule( body, profile.proneHeightCm, state_.currentRadiusCm,
								   state_.currentHalfHeightCm );
				enterMode( ExtendedMovementMode::Prone );
				return;
			}
		}
	}

	// ---- Individual Active Mode Steppers ----

	void stepProne( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
					const CharacterBodySpec& body, const ExtendedKineticInput& input, float dtSec ) {
		// Check exit to Crouched or Standing (strictly ceiling-checked; ignore entry-tick toggle)
		const bool wantRise = !state_.modeChangedThisTick &&
							  ( input.proneTogglePressed || input.intent.jumpPressed ||
								( input.verticalIntent == ParkourVerticalIntent::ParkourUp ) );
		if ( wantRise ) {
			const bool standClear = kinetic_parkour_detail::hasCapsuleClearanceAt(
				world, state_.feetPositionCm, body.capsuleRadiusCm, body.standingHalfHeightCm,
				input.collisionLayerMask );
			const bool crouchClear =
				profile.capabilities.canCrouch &&
				kinetic_parkour_detail::hasCapsuleClearanceAt( world, state_.feetPositionCm, body.capsuleRadiusCm,
															   body.crouchedHalfHeightCm, input.collisionLayerMask );
			if ( standClear ) {
				state_.ceilingBlockedRise = false;
				restoreStandingCapsule( body );
				enterMode( ExtendedMovementMode::None );
				return;
			}
			if ( crouchClear ) {
				state_.ceilingBlockedRise = true; // Could only rise to crouch, not full standing
				state_.currentRadiusCm = body.capsuleRadiusCm;
				state_.currentHalfHeightCm = body.crouchedHalfHeightCm;
				enterMode( ExtendedMovementMode::None );
				return;
			}
			state_.ceilingBlockedRise = true;
		}

		// Crawl locomotion on ground
		const float cap01 = kinetic_parkour_detail::clamp01( input.exertionCapacity01 );
		const float maxCrawlSpd = body.walkSpeedCmS * cfg_.proneSpeedFractionOfWalk *
								  state_.loadBalance.effectiveSpeedScale01 * ( 0.65f + 0.35f * cap01 );
		const V2 moveIn = input.intent.moveWorldXY;
		const float moveMag = std::min( 1.0f, simd_length( moveIn ) );
		V3 desiredVel{};
		if ( moveMag > 0.05f ) {
			const V2 dir = moveIn * ( 1.0f / moveMag );
			desiredVel = V3{ dir.x * maxCrawlSpd * moveMag, dir.y * maxCrawlSpd * moveMag, 0.0f };
			const float targetYaw = std::atan2( dir.y, dir.x );
			state_.yawRad = kinetic_parkour_detail::stepYawToward( state_.yawRad, targetYaw, 6.0f * dtSec );
		}
		const float blend = 1.0f - std::exp( -10.0f * dtSec );
		state_.velocityCmS.x += ( desiredVel.x - state_.velocityCmS.x ) * blend;
		state_.velocityCmS.y += ( desiredVel.y - state_.velocityCmS.y ) * blend;
		state_.velocityCmS.z = 0.0f;

		const CharacterMoveResult mv = moveCapsule(
			world, V3{ state_.velocityCmS.x * dtSec, state_.velocityCmS.y * dtSec, 0.0f }, true,
			input.collisionLayerMask );
		state_.velocityCmS = V3{ mv.achievedDeltaCm.x / dtSec, mv.achievedDeltaCm.y / dtSec, 0.0f };
		if ( !mv.grounded ) {
			// Crawled off a ledge -> drop cleanly to airborne
			restoreStandingCapsule( body );
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepSliding( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
					  const CharacterBodySpec& body, const ExtendedKineticInput& input, float dtSec ) {
		const float gCmS2 = derivedGravityCmS2( profile );
		const V3 groundN = kinetic_parkour_detail::safeNormalize3D( input.baseMovement.groundNormal, V3{ 0.0f, 0.0f, 1.0f } );
		V3 slideDir = kinetic_parkour_detail::safeNormalizeXY(
			state_.velocityCmS, kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) );

		// Gentle lateral steering during slide
		if ( simd_length_squared( input.intent.moveWorldXY ) > 0.04f ) {
			const V2 steer2 = kinetic_parkour_detail::safeNormalize2D(
				input.intent.moveWorldXY, V2{ slideDir.x, slideDir.y } );
			const float targetYaw = std::atan2( steer2.y, steer2.x );
			const float nextYaw =
				kinetic_parkour_detail::stepYawToward( state_.yawRad, targetYaw, cfg_.slideSteerRateRadS * dtSec );
			state_.yawRad = nextYaw;
			slideDir = kinetic_parkour_detail::forwardFromYaw( nextYaw );
		}

		// Slope projection: positive dot(groundN, slideDir) means sliding DOWNHILL -> accelerates!
		const float slopeProj = simd_dot( groundN, slideDir );
		const float friction =
			std::clamp( kinetic_parkour_detail::sanitizeFinite( input.terrain.frictionCoeff, 1.0f ) *
							( 1.0f - 0.35f * kinetic_parkour_detail::clamp01( input.terrain.wetness01 ) ),
						0.15f, 1.5f );
		float speed = kinetic_parkour_detail::horizLength( state_.velocityCmS );
		const float slopeAccel = gCmS2 * slopeProj;
		const float dragDecel = cfg_.slideFrictionDecelCmS2 * friction;
		speed = std::clamp( speed + ( slopeAccel - dragDecel ) * dtSec, 0.0f, body.dashSpeedCmS * 1.45f );

		// Check overhead standing clearance for low-ceiling auto-hold!
		const bool canStandHere = kinetic_parkour_detail::hasCapsuleClearanceAt(
			world, state_.feetPositionCm, body.capsuleRadiusCm, body.standingHalfHeightCm,
			input.collisionLayerMask );
		state_.ceilingBlockedRise = !canStandHere;

		// Slide-jump cancel when ceiling permits
		if ( !state_.modeChangedThisTick && input.intent.jumpPressed && canStandHere ) {
			const float jumpSpeed = body.jumpTakeoffSpeedCmS * 0.96f;
			state_.velocityCmS = V3{ slideDir.x * std::max( speed, body.jogSpeedCmS ),
									 slideDir.y * std::max( speed, body.jogSpeedCmS ), jumpSpeed };
			restoreStandingCapsule( body );
			enterMode( ExtendedMovementMode::None );
			return;
		}

		// If under a low ceiling gap, maintain minimum creep speed so character finishes clearing the gap
		if ( !canStandHere && speed < cfg_.slideMinExitSpeedCmS ) {
			if ( simd_length_squared( input.intent.moveWorldXY ) > 0.04f ) {
				speed = std::max( speed, body.crouchSpeedCmS * 0.85f );
			}
		}

		state_.velocityCmS = V3{ slideDir.x * speed, slideDir.y * speed, 0.0f };
		const CharacterMoveResult mv = moveCapsule(
			world, V3{ state_.velocityCmS.x * dtSec, state_.velocityCmS.y * dtSec, 0.0f }, true,
			input.collisionLayerMask );
		const float achievedHoriz = kinetic_parkour_detail::horizLength( mv.achievedDeltaCm * ( 1.0f / dtSec ) );
		state_.velocityCmS = V3{ slideDir.x * achievedHoriz, slideDir.y * achievedHoriz, mv.achievedDeltaCm.z / dtSec };
		state_.modeNormalizedTime =
			kinetic_parkour_detail::clamp01( state_.modeElapsedSec / std::max( 0.1f, cfg_.slideMaxDurationSec ) );

		const bool downhillAccelerating = ( slopeAccel > dragDecel * 0.85f );
		const bool playerWantsContinue = input.slideOrProneHeld || input.intent.crouchHeld || downhillAccelerating;
		const bool exitRequested =
			!state_.modeChangedThisTick &&
			( ( !playerWantsContinue ) || ( achievedHoriz < cfg_.slideMinExitSpeedCmS ) ||
			  ( state_.modeElapsedSec >= cfg_.slideMaxDurationSec && !downhillAccelerating ) );

		if ( !mv.grounded ) {
			// Slid off a ledge/roof edge: exit smoothly to airborne with full forward momentum!
			restoreStandingCapsule( body );
			state_.ceilingBlockedRise = false;
			enterMode( ExtendedMovementMode::None );
			return;
		}

		if ( exitRequested ) {
			const bool standClearNow = kinetic_parkour_detail::hasCapsuleClearanceAt(
				world, state_.feetPositionCm, body.capsuleRadiusCm, body.standingHalfHeightCm,
				input.collisionLayerMask );
			if ( standClearNow ) {
				state_.ceilingBlockedRise = false;
				restoreStandingCapsule( body );
				enterMode( ExtendedMovementMode::None );
			} else {
				// Hold low slide/prone profile cleanly under low ceiling!
				state_.ceilingBlockedRise = true;
				if ( profile.capabilities.canProne && achievedHoriz < cfg_.slideMinExitSpeedCmS * 0.5f ) {
					computeLowCapsule( body, profile.proneHeightCm, state_.currentRadiusCm,
									   state_.currentHalfHeightCm );
					enterMode( ExtendedMovementMode::Prone );
				}
			}
		}
	}

	void stepWallRun( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
					  const CharacterBodySpec& body, const ExtendedKineticInput& input, float dtSec ) {
		const bool isRight = ( state_.mode == ExtendedMovementMode::WallRunningRight );
		const float gCmS2 = derivedGravityCmS2( profile );

		// Re-probe ONLY the active wall side so narrow corridors never confuse opposite walls
		const int8_t activeSideFilter = isRight ? int8_t{ 1 } : int8_t{ -1 };
		const WallRunProbeHit wHit = kinetic_parkour_detail::probeWallRunAt(
			world, cfg_, body, state_.feetPositionCm, state_.velocityCmS, state_.yawRad, 0u,
			input.collisionLayerMask, activeSideFilter );
		const bool wallStillPresent = wHit.found && ( wHit.isRightSide == isRight );

		if ( !wallStillPresent ) {
			// Wall ended -> detach cleanly preserving tangential momentum
			enterMode( ExtendedMovementMode::None );
			return;
		}
		state_.wallNormal = wHit.wallNormal;
		state_.wallColliderId = wHit.colliderId;

		// Check Wall-Kick chain trigger (skip entry tick so entry jump press doesn't self-kick)
		if ( !state_.modeChangedThisTick && profile.capabilities.canWallKick &&
			 ( input.intent.jumpPressed ||
			   ( input.parkourFlowHeld && state_.wallRunRemainingSec <= 0.14f ) ) ) {
			const TimingEvalResult timing = profile.agency.evaluateTiming(
				profile.agency.wallKickPolicy, input.actionTimingErrorSec, input.intent.jumpPressed,
				input.parkourFlowHeld );
			if ( timing.accepted ) {
				const float fwdSpd = std::max( kinetic_parkour_detail::horizLength( state_.velocityCmS ),
											   cfg_.wallRunMinEntrySpeedCmS );
				const float retainedFwd = fwdSpd * timing.momentumRetention01 * timing.speedBoostFactor;
				const float awaySpd = cfg_.wallKickAwaySpeedCmS * timing.speedBoostFactor;
				const float upSpd = cfg_.wallKickUpSpeedCmS * timing.speedBoostFactor;
				const V3 launchXY = wHit.wallTangentXY * retainedFwd + wHit.wallNormal * awaySpd;
				state_.velocityCmS = V3{ launchXY.x, launchXY.y, upSpd };
				state_.yawRad = kinetic_parkour_detail::yawFromDirXY( launchXY );
				++state_.wallKickChainCount;
				state_.wallKickTriggeredThisTick = true;
				lastKickedWallId_ = state_.wallColliderId;
				wallReattachCooldownTimerSec_ = cfg_.wallReattachCooldownSec;
				applyTimingOutcome( timing, 0.16f );
				enterMode( ExtendedMovementMode::None );
				return;
			}
		}

		// Drop release cancels wall-run immediately
		if ( input.intent.dropOrReleasePressed || input.verticalIntent == ParkourVerticalIntent::ParkourDown ) {
			lastKickedWallId_ = state_.wallColliderId;
			wallReattachCooldownTimerSec_ = cfg_.wallReattachCooldownSec;
			enterMode( ExtendedMovementMode::None );
			return;
		}

		// Parabolic wall-run kinematics along wall tangent with reduced gravity
		const float horizSpd = kinetic_parkour_detail::horizLength( state_.velocityCmS );
		const float targetSpd = std::max( horizSpd, cfg_.wallRunMinMaintainSpeedCmS );
		const float nextVz = state_.velocityCmS.z - gCmS2 * cfg_.wallRunGravityScale * dtSec;

		// Maintain exact comfortable wall offset along wall normal
		const float desiredDist = body.capsuleRadiusCm + cfg_.wallRunWallOffsetCm;
		const float normalCorrection = std::clamp( desiredDist - wHit.distanceCm, -18.0f, 18.0f );
		const V3 stepDelta =
			V3{ wHit.wallTangentXY.x * targetSpd * dtSec + wHit.wallNormal.x * normalCorrection,
				wHit.wallTangentXY.y * targetSpd * dtSec + wHit.wallNormal.y * normalCorrection,
				nextVz * dtSec };

		const CharacterMoveResult mv = moveCapsule( world, stepDelta, false, input.collisionLayerMask );
		state_.velocityCmS = V3{ wHit.wallTangentXY.x * targetSpd, wHit.wallTangentXY.y * targetSpd, nextVz };
		state_.yawRad = kinetic_parkour_detail::yawFromDirXY( wHit.wallTangentXY );
		state_.wallRunRemainingSec = std::max( 0.0f, cfg_.wallRunMaxDurationSec - state_.modeElapsedSec );
		state_.modeNormalizedTime =
			kinetic_parkour_detail::clamp01( state_.modeElapsedSec / std::max( 0.1f, cfg_.wallRunMaxDurationSec ) );

		if ( mv.grounded || state_.wallRunRemainingSec <= 0.0f ||
			 kinetic_parkour_detail::horizLength( mv.achievedDeltaCm * ( 1.0f / dtSec ) ) <
				 cfg_.wallRunMinMaintainSpeedCmS * 0.55f ) {
			lastKickedWallId_ = state_.wallColliderId;
			wallReattachCooldownTimerSec_ = cfg_.wallReattachCooldownSec;
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepGrappleSwing( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
						   const CharacterBodySpec& body, const ExtendedKineticInput& input, float dtSec ) {
		const float gCmS2 = derivedGravityCmS2( profile );
		const float standH = kinetic_parkour_detail::standingHeightFromBody( body );
		const V3 anchor = state_.activeAnchorPosCm;
		const V3 handOffset{ 0.0f, 0.0f, 0.90f * standH };

		// Optional rope reel-in / reel-out
		if ( std::fabs( input.intent.climbVerticalAxis ) > 0.05f ) {
			state_.grappleRopeLengthCm = std::clamp(
				state_.grappleRopeLengthCm - input.intent.climbVerticalAxis * cfg_.grappleReelSpeedCmS * dtSec,
				cfg_.grappleMinRopeLengthCm, activeGrappleAnchor_.maxRangeCm );
		}

		// Pendulum forces: gravity + player tangential swing pump
		V3 vel = state_.velocityCmS;
		vel.z -= gCmS2 * dtSec;

		const V3 handPos = state_.feetPositionCm + handOffset;
		const V3 fromAnchor = handPos - anchor;
		const V3 rHat = kinetic_parkour_detail::safeNormalize3D( fromAnchor, V3{ 0.0f, 0.0f, -1.0f } );

		if ( simd_length_squared( input.intent.moveWorldXY ) > 0.02f ) {
			const V3 pumpDir{ input.intent.moveWorldXY.x, input.intent.moveWorldXY.y, 0.0f };
			// Project pump onto tangent plane perpendicular to taut rope
			const V3 tangentPump = pumpDir - rHat * simd_dot( pumpDir, rHat );
			vel += tangentPump * ( cfg_.grappleSwingPumpAccelCmS2 * dtSec );
		}

		// Enforce inextensible rope pendulum constraint when rope is taut
		V3 predictedHand = handPos + vel * dtSec;
		const V3 predFromAnchor = predictedHand - anchor;
		const float predDist = simd_length( predFromAnchor );
		if ( predDist >= state_.grappleRopeLengthCm && predDist > 1e-4f ) {
			const V3 predRHat = predFromAnchor * ( 1.0f / predDist );
			predictedHand = anchor + predRHat * state_.grappleRopeLengthCm;
			// Remove outward radial velocity, preserving 100% tangential pendulum velocity!
			const float radialOut = simd_dot( vel, predRHat );
			if ( radialOut > 0.0f ) {
				vel -= predRHat * radialOut;
			}
		}

		const V3 desiredDelta = ( predictedHand - handOffset ) - state_.feetPositionCm;
		const CharacterMoveResult mv = moveCapsule( world, desiredDelta, false, input.collisionLayerMask );
		state_.velocityCmS = vel;
		if ( kinetic_parkour_detail::horizLength( vel ) > 20.0f ) {
			state_.yawRad = kinetic_parkour_detail::yawFromDirXY( vel );
		}

		// Tangential release boost on jump or release!
		const bool wantRelease =
			!state_.modeChangedThisTick &&
			( input.intent.jumpPressed || input.intent.dropOrReleasePressed ||
			  ( !input.grappleHeld && state_.modeElapsedSec > 0.08f ) );
		if ( wantRelease || mv.grounded ) {
			if ( !mv.grounded && !input.intent.dropOrReleasePressed ) {
				const TimingEvalResult timing = profile.agency.evaluateTiming(
					profile.agency.grapplePolicy, input.actionTimingErrorSec, input.intent.jumpPressed,
					!input.grappleHeld );
				const float boostMul = timing.accepted ? timing.speedBoostFactor : 1.0f;
				const V3 tangentDir = kinetic_parkour_detail::safeNormalizeXY(
					state_.velocityCmS, kinetic_parkour_detail::forwardFromYaw( state_.yawRad ) );
				state_.velocityCmS += tangentDir * ( cfg_.grappleReleaseTangentBoostCmS * boostMul );
				state_.velocityCmS.z =
					std::max( state_.velocityCmS.z, 0.0f ) + cfg_.grappleReleaseUpBoostCmS * boostMul;
				state_.grappleReleaseBoostThisTick = true;
				if ( timing.accepted ) {
					applyTimingOutcome( timing, 0.14f );
				}
			}
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepGrappleZip( const SceneQueryWorld& world, const CharacterBodySpec& body,
						 const ExtendedKineticInput& input, float dtSec ) {
		const float standH = kinetic_parkour_detail::standingHeightFromBody( body );
		const V3 targetFeet = activeGrappleAnchor_.isVantagePerch
								  ? ( state_.activeAnchorPosCm + V3{ 0.0f, 0.0f, 6.0f } )
								  : ( state_.activeAnchorPosCm - V3{ 0.0f, 0.0f, 0.55f * standH } );
		const V3 toTarget = targetFeet - state_.feetPositionCm;
		const float dist = simd_length( toTarget );

		if ( input.intent.dropOrReleasePressed ) {
			enterMode( ExtendedMovementMode::None );
			return;
		}
		if ( dist <= cfg_.grappleZipArrivalRadiusCm ) {
			state_.feetPositionCm = targetFeet;
			if ( activeGrappleAnchor_.isVantagePerch ) {
				state_.velocityCmS = V3{ 0.0f, 0.0f, 0.0f };
			} else {
				const V3 fwd = kinetic_parkour_detail::forwardFromYaw( state_.yawRad );
				state_.velocityCmS = fwd * ( cfg_.grappleReleaseTangentBoostCmS ) +
									 V3{ 0.0f, 0.0f, cfg_.grappleReleaseUpBoostCmS };
			}
			enterMode( ExtendedMovementMode::None );
			return;
		}

		const V3 dir = toTarget * ( 1.0f / dist );
		const float stepDist = std::min( dist, cfg_.grappleZipSpeedCmS * dtSec );
		const CharacterMoveResult mv = moveCapsule( world, dir * stepDist, false, input.collisionLayerMask );
		state_.velocityCmS = dir * cfg_.grappleZipSpeedCmS;
		if ( kinetic_parkour_detail::horizLength( dir ) > 0.05f ) {
			state_.yawRad = kinetic_parkour_detail::yawFromDirXY( dir );
		}
		if ( mv.collided && simd_length( mv.achievedDeltaCm ) < 0.2f * stepDist ) {
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepZipline( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
					  const CharacterBodySpec& body, const ExtendedKineticInput& input, float dtSec ) {
		const float gCmS2 = derivedGravityCmS2( profile );
		const float standH = kinetic_parkour_detail::standingHeightFromBody( body );
		const V3 startPt = activeZiplineReversed_ ? activeZipline_.endPosCm : activeZipline_.startPosCm;
		const V3 endPt = activeZiplineReversed_ ? activeZipline_.startPosCm : activeZipline_.endPosCm;
		const V3 seg = endPt - startPt;
		const float segLen = std::max( 1.0f, simd_length( seg ) );
		const V3 tangent = seg * ( 1.0f / segLen );

		// Gravity acceleration along downhill cable tangent
		float speed = std::clamp( simd_length( state_.velocityCmS ), cfg_.ziplineMinSpeedCmS, cfg_.ziplineMaxSpeedCmS );
		const float slopeAccel = gCmS2 * ( -tangent.z );
		speed = std::clamp( speed + slopeAccel * dtSec, cfg_.ziplineMinSpeedCmS, cfg_.ziplineMaxSpeedCmS );

		const float dProgress = ( speed * dtSec ) / segLen;
		state_.ziplineProgress01 = std::min( 1.0f, state_.ziplineProgress01 + dProgress );
		const V3 cablePt = startPt + seg * state_.ziplineProgress01;
		state_.activeAnchorPosCm = cablePt;

		const V3 desiredFeet = cablePt - V3{ 0.0f, 0.0f, standH + cfg_.ziplineHangClearanceCm };
		const CharacterMoveResult mv =
			moveCapsule( world, desiredFeet - state_.feetPositionCm, false, input.collisionLayerMask );
		state_.velocityCmS = tangent * speed;
		state_.yawRad = kinetic_parkour_detail::yawFromDirXY( tangent );
		state_.modeNormalizedTime = state_.ziplineProgress01;

		const bool manualDetach =
			!state_.modeChangedThisTick && ( input.intent.jumpPressed || input.intent.dropOrReleasePressed );
		if ( manualDetach || state_.ziplineProgress01 >= 0.995f || mv.grounded ) {
			if ( !state_.modeChangedThisTick && input.intent.jumpPressed ) {
				state_.velocityCmS.z = std::max( state_.velocityCmS.z, body.jumpTakeoffSpeedCmS * 0.72f );
			}
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepGliding( const SceneQueryWorld& world, const CharacterBodySpec& body, const ExtendedKineticInput& input,
					  float dtSec ) {
		if ( !input.glideHeld || input.intent.dropOrReleasePressed ) {
			enterMode( ExtendedMovementMode::None );
			return;
		}
		const V3 fwd = kinetic_parkour_detail::forwardFromYaw( state_.yawRad );
		const V3 right = kinetic_parkour_detail::rightFromYaw( state_.yawRad );
		const V3 move3{ input.intent.moveWorldXY.x, input.intent.moveWorldXY.y, 0.0f };
		const float pitchInput = std::clamp( simd_dot( move3, fwd ), -1.0f, 1.0f );   // +dive, -pull-up
		const float bankInput = std::clamp( simd_dot( move3, right ), -1.0f, 1.0f );

		// Smooth banked turn
		const float targetBank = bankInput * 0.65f;
		state_.glideBankAngleRad += ( targetBank - state_.glideBankAngleRad ) * ( 1.0f - std::exp( -7.0f * dtSec ) );
		state_.yawRad = kinetic_parkour_detail::wrapAnglePi(
			state_.yawRad - std::sin( state_.glideBankAngleRad ) * cfg_.glideTurnRateRadS * dtSec );

		// Lift/sink polar aerodynamics: diving builds airspeed; pulling up converts excess airspeed to swoop lift!
		float airspeed = std::clamp( state_.glideAirspeedCmS, cfg_.glideCruiseSpeedCmS * 0.65f, cfg_.glideMaxAirspeedCmS );
		float sinkSpeed = cfg_.glideBaseSinkSpeedCmS;

		if ( pitchInput > 0.05f ) {
			// Dive: steepen sink, build airspeed rapidly
			airspeed = std::min( cfg_.glideMaxAirspeedCmS, airspeed + cfg_.glideDiveAccelCmS2 * pitchInput * dtSec );
			sinkSpeed = cfg_.glideBaseSinkSpeedCmS * ( 1.0f + 2.2f * pitchInput );
		} else if ( pitchInput < -0.05f ) {
			// Pull-up swoop: trade excess airspeed above cruise into vertical lift
			const float pull = -pitchInput;
			const float excess = std::max( 0.0f, airspeed - cfg_.glideCruiseSpeedCmS );
			const float liftGain = std::min( 420.0f, excess * 0.65f * pull );
			sinkSpeed = cfg_.glideBaseSinkSpeedCmS * ( 1.0f - 0.35f * pull ) - liftGain;
			airspeed = std::max( cfg_.glideCruiseSpeedCmS * 0.72f,
								 airspeed - cfg_.glideDiveAccelCmS2 * 0.85f * pull * dtSec );
		} else {
			// Gentle relaxation back toward cruise airspeed
			airspeed += ( cfg_.glideCruiseSpeedCmS - airspeed ) * ( 1.0f - std::exp( -1.5f * dtSec ) );
		}

		// Slight bank sink penalty (banking reduces vertical lift component by cos(bank))
		sinkSpeed += ( 1.0f - std::cos( state_.glideBankAngleRad ) ) * cfg_.glideBaseSinkSpeedCmS * 1.4f;
		state_.glideAirspeedCmS = airspeed;

		const V3 newFwd = kinetic_parkour_detail::forwardFromYaw( state_.yawRad );
		state_.velocityCmS = V3{ newFwd.x * airspeed, newFwd.y * airspeed, -sinkSpeed };
		const CharacterMoveResult mv =
			moveCapsule( world, state_.velocityCmS * dtSec, false, input.collisionLayerMask );
		if ( mv.grounded ) {
			restoreStandingCapsule( body );
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepSwimming( const SceneQueryWorld& world, const CharacterBodySpec& body, const ExtendedKineticInput& input,
					   float dtSec ) {
		const float standH = kinetic_parkour_detail::standingHeightFromBody( body );
		if ( !input.terrain.hasWater ) {
			state_.swimSubmersion01 = 0.0f;
			state_.swimUnderwater = false;
			enterMode( ExtendedMovementMode::None );
			return;
		}
		const float submersionDepth = input.terrain.waterSurfaceZCm - state_.feetPositionCm.z;
		const float submersionRatio = submersionDepth / std::max( 10.0f, standH );
		state_.swimSubmersion01 = kinetic_parkour_detail::clamp01( submersionRatio );

		// Exit swimming with hysteresis back to wading/grounded
		if ( submersionRatio < cfg_.swimExitSubmersionRatio ) {
			state_.swimUnderwater = false;
			enterMode( ExtendedMovementMode::None );
			return;
		}

		const float cap01 = kinetic_parkour_detail::clamp01( input.exertionCapacity01 );
		const float maxSwimSpd =
			( input.intent.sprintHeld ? cfg_.swimSprintSpeedCmS : cfg_.swimSurfaceSpeedCmS ) *
			( 0.68f + 0.32f * cap01 );

		V3 desiredVel{};
		const V2 moveIn = input.intent.moveWorldXY;
		const float moveMag = std::min( 1.0f, simd_length( moveIn ) );
		if ( moveMag > 0.04f ) {
			const V2 dir = moveIn * ( 1.0f / moveMag );
			desiredVel.x = dir.x * maxSwimSpd * moveMag;
			desiredVel.y = dir.y * maxSwimSpd * moveMag;
			state_.yawRad =
				kinetic_parkour_detail::stepYawToward( state_.yawRad, std::atan2( dir.y, dir.x ), 5.5f * dtSec );
		}

		// Vertical swim input: dive (`verticalFlightAxis < 0` or crouchHeld) vs surface (`> 0` or jumpHeld)
		float vertAxis = std::clamp( input.verticalFlightAxis, -1.0f, 1.0f );
		if ( input.intent.crouchHeld ) {
			vertAxis = std::min( vertAxis, -0.8f );
		}
		if ( input.intent.jumpHeld ) {
			vertAxis = std::max( vertAxis, 0.8f );
		}

		const float surfaceFeetZ = input.terrain.waterSurfaceZCm - standH * 0.78f;
		if ( std::fabs( vertAxis ) > 0.08f ) {
			desiredVel.z = vertAxis * ( maxSwimSpd * 0.75f );
		} else {
			// Buoyancy spring smoothly holds chest-level waterline when at surface
			const float zErr = surfaceFeetZ - state_.feetPositionCm.z;
			desiredVel.z = std::clamp( zErr * cfg_.swimBuoyancyStiffnessPerSec2 * 0.25f, -maxSwimSpd, maxSwimSpd );
		}

		// Quadratic-like viscous drag toward target swim velocity
		const float dragAlpha = 1.0f - std::exp( -cfg_.swimWaterDragPerSec * dtSec );
		state_.velocityCmS += ( desiredVel - state_.velocityCmS ) * dragAlpha;

		// Prevent bobbing high above water plane unless jumping out at surface
		const CharacterMoveResult mv =
			moveCapsule( world, state_.velocityCmS * dtSec, false, input.collisionLayerMask );
		if ( state_.feetPositionCm.z > surfaceFeetZ + 12.0f && !input.intent.jumpPressed ) {
			state_.feetPositionCm.z = surfaceFeetZ + 12.0f;
			state_.velocityCmS.z = std::min( 0.0f, state_.velocityCmS.z );
		}
		state_.swimUnderwater = ( ( input.terrain.waterSurfaceZCm - state_.feetPositionCm.z ) > standH * 0.96f );
		if ( mv.grounded && ( ( input.terrain.waterSurfaceZCm - state_.feetPositionCm.z ) / standH ) <
								cfg_.swimExitSubmersionRatio ) {
			state_.swimUnderwater = false;
			enterMode( ExtendedMovementMode::None );
		}
	}

	void stepBoostedFlight( const SceneQueryWorld& world, const ExtendedKineticInput& input, float dtSec ) {
		if ( !state_.modeChangedThisTick && input.boostFlightTogglePressed && state_.modeElapsedSec > 0.05f ) {
			state_.assaultBoostActive = false;
			enterMode( ExtendedMovementMode::None );
			return;
		}

		state_.assaultBoostActive = input.assaultBoostHeld;
		const V3 fwd = kinetic_parkour_detail::forwardFromYaw( state_.yawRad );
		V3 desiredVel{};

		if ( state_.assaultBoostActive ) {
			// High-speed forward assault-boost with gentle lateral steering
			if ( simd_length_squared( input.intent.moveWorldXY ) > 0.04f ) {
				const float targetYaw = std::atan2( input.intent.moveWorldXY.y, input.intent.moveWorldXY.x );
				state_.yawRad = kinetic_parkour_detail::stepYawToward( state_.yawRad, targetYaw, 3.2f * dtSec );
			}
			const V3 boostFwd = kinetic_parkour_detail::forwardFromYaw( state_.yawRad );
			desiredVel = V3{ boostFwd.x * cfg_.assaultBoostSpeedCmS, boostFwd.y * cfg_.assaultBoostSpeedCmS,
							 std::clamp( input.verticalFlightAxis, -1.0f, 1.0f ) * cfg_.boostFlightVerticalSpeedCmS };
		} else {
			// Omnidirectional 3D boost/hover flight
			const V2 moveIn = input.intent.moveWorldXY;
			const float moveMag = std::min( 1.0f, simd_length( moveIn ) );
			if ( moveMag > 0.04f ) {
				const V2 dir = moveIn * ( 1.0f / moveMag );
				desiredVel.x = dir.x * cfg_.boostFlightCruiseSpeedCmS * moveMag;
				desiredVel.y = dir.y * cfg_.boostFlightCruiseSpeedCmS * moveMag;
				if ( input.intent.hasExplicitFacing ) {
					state_.yawRad = kinetic_parkour_detail::stepYawToward(
						state_.yawRad, input.intent.desiredFacingYawRad, 14.0f * dtSec );
				} else {
					state_.yawRad = kinetic_parkour_detail::stepYawToward(
						state_.yawRad, std::atan2( dir.y, dir.x ), 10.0f * dtSec );
				}
			}
			float vert = std::clamp( input.verticalFlightAxis, -1.0f, 1.0f );
			if ( input.intent.jumpHeld ) {
				vert = std::max( vert, 1.0f );
			}
			if ( input.intent.crouchHeld ) {
				vert = std::min( vert, -1.0f );
			}
			desiredVel.z = vert * cfg_.boostFlightVerticalSpeedCmS;
		}

		// Accelerate smoothly toward desired 3D boost velocity
		const V3 velErr = desiredVel - state_.velocityCmS;
		const float errLen = simd_length( velErr );
		const float maxStep = cfg_.boostFlightAccelCmS2 * dtSec;
		if ( errLen <= maxStep || errLen <= 1e-5f ) {
			state_.velocityCmS = desiredVel;
		} else {
			state_.velocityCmS += velErr * ( maxStep / errLen );
		}

		// Quick-Boost instant directional burst with short cooldown
		if ( input.quickBoostPressed && state_.quickBoostCooldownSec <= 0.0f ) {
			const V3 qbDir = kinetic_parkour_detail::safeNormalizeXY(
				V3{ input.intent.moveWorldXY.x, input.intent.moveWorldXY.y, 0.0f }, fwd );
			state_.velocityCmS = V3{ qbDir.x * cfg_.quickBoostImpulseCmS, qbDir.y * cfg_.quickBoostImpulseCmS,
									 state_.velocityCmS.z };
			state_.quickBoostCooldownSec = cfg_.quickBoostCooldownSec;
			state_.quickBoostTriggeredThisTick = true;
		}

		const CharacterMoveResult mv =
			moveCapsule( world, state_.velocityCmS * dtSec, false, input.collisionLayerMask );
		if ( mv.grounded && desiredVel.z < -20.0f && !input.boostHoverHeld && !input.assaultBoostHeld ) {
			state_.assaultBoostActive = false;
			enterMode( ExtendedMovementMode::None );
		}
	}

public:
	explicit KineticFlowEngine( const KineticParkourAndFlowConfig& cfg = {},
								const ScrewCcdAndSceneQueriesConfig& physCfg = {} )
		: cfg_( cfg ), loadBalanceSolver_( cfg ), composer_( cfg ), moveWorkspace_( physCfg ) {
		reserveInitialStorage();
		state_.airDashChargesRemaining = cfg_.airDashMaxCharges;
	}

	void configure( const KineticParkourAndFlowConfig& cfg ) {
		cfg_ = cfg;
		loadBalanceSolver_.configure( cfg );
		composer_.configure( cfg );
		reserveInitialStorage();
	}

	void reserveWorkspace( const ScrewCcdAndSceneQueriesConfig& physCfg ) { moveWorkspace_.reserve( physCfg ); }

	void reset( V3 feetPosCm = {}, V3 velocityCmS = {}, float yawRad = 0.0f ) noexcept {
		state_ = ExtendedKineticState{};
		state_.feetPositionCm = feetPosCm;
		state_.velocityCmS = velocityCmS;
		state_.yawRad = kinetic_parkour_detail::wrapAnglePi( yawRad );
		state_.airDashChargesRemaining = cfg_.airDashMaxCharges;
		loadBalanceSolver_.reset();
		prevVelocityCmS_ = velocityCmS;
		hasPrevVelocity_ = false;
		lastKickedWallId_ = 0u;
		wallReattachCooldownTimerSec_ = 0.0f;
	}

	[[nodiscard]] const KineticParkourAndFlowConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const ExtendedKineticState& state() const noexcept { return state_; }
	[[nodiscard]] const LoadBalanceAndFootingSolver& loadBalanceSolver() const noexcept { return loadBalanceSolver_; }
	[[nodiscard]] const ContinuousTraversalComposer& composer() const noexcept { return composer_; }

	// ---- Grapple Anchor Registry (Setup-time; 0 steady-state allocs during step/probe) ----

	bool registerGrappleAnchor( const GrappleAnchor& anchor ) {
		for ( GrappleAnchor& existing : grappleAnchors_ ) {
			if ( existing.id == anchor.id && anchor.id != 0u ) {
				existing = anchor;
				return true;
			}
		}
		if ( cfg_.maxGrappleAnchors > 0u &&
			 grappleAnchors_.size() >= static_cast<size_t>( cfg_.maxGrappleAnchors ) ) {
			return false;
		}
		grappleAnchors_.push_back( anchor );
		return true;
	}

	bool unregisterGrappleAnchor( uint64_t id ) noexcept {
		for ( size_t i = 0u; i < grappleAnchors_.size(); ++i ) {
			if ( grappleAnchors_[i].id == id ) {
				grappleAnchors_.erase( grappleAnchors_.begin() + static_cast<std::ptrdiff_t>( i ) );
				return true;
			}
		}
		return false;
	}

	void clearGrappleAnchors() noexcept { grappleAnchors_.clear(); }
	[[nodiscard]] const std::vector<GrappleAnchor>& grappleAnchors() const noexcept { return grappleAnchors_; }

	// ---- Zipline Cable Registry (Setup-time; 0 steady-state allocs during step/probe) ----

	bool registerZipline( const ZiplineCable& cable ) {
		for ( ZiplineCable& existing : ziplines_ ) {
			if ( existing.id == cable.id && cable.id != 0u ) {
				existing = cable;
				return true;
			}
		}
		if ( cfg_.maxZiplines > 0u && ziplines_.size() >= static_cast<size_t>( cfg_.maxZiplines ) ) {
			return false;
		}
		ziplines_.push_back( cable );
		return true;
	}

	bool unregisterZipline( uint64_t id ) noexcept {
		for ( size_t i = 0u; i < ziplines_.size(); ++i ) {
			if ( ziplines_[i].id == id ) {
				ziplines_.erase( ziplines_.begin() + static_cast<std::ptrdiff_t>( i ) );
				return true;
			}
		}
		return false;
	}

	void clearZiplines() noexcept { ziplines_.clear(); }
	[[nodiscard]] const std::vector<ZiplineCable>& ziplines() const noexcept { return ziplines_; }

	// ---- Zero-Allocation Standalone Probes ----

	[[nodiscard]] bool hasCapsuleClearance( const SceneQueryWorld& world, V3 feetPosCm, float radiusCm,
											float halfHeightCm, uint32_t layerMask = ~0u ) const noexcept {
		return kinetic_parkour_detail::hasCapsuleClearanceAt( world, feetPosCm, radiusCm, halfHeightCm, layerMask );
	}

	[[nodiscard]] WallRunProbeHit probeWallRunSide( const SceneQueryWorld& world, const CharacterBodySpec& body,
													V3 feetPosCm, V3 velocityCmS, float yawRad,
													uint32_t layerMask = ~0u,
													uint64_t ignoredColliderId = 0u ) const noexcept {
		return kinetic_parkour_detail::probeWallRunAt( world, cfg_, body, feetPosCm, velocityCmS, yawRad,
													   ignoredColliderId, layerMask );
	}

	[[nodiscard]] GrappleProbeHit probeBestGrappleAnchor( const SceneQueryWorld& world,
														  const CharacterBodySpec& body, V3 feetPosCm, float yawRad,
														  bool allowSwing = true, bool allowZip = true,
														  bool preferZip = false,
														  uint32_t layerMask = ~0u ) const noexcept {
		return kinetic_parkour_detail::probeGrappleAnchorsAt( world, cfg_, body, grappleAnchors_, feetPosCm, yawRad,
															  allowSwing, allowZip, preferZip, layerMask );
	}

	[[nodiscard]] ZiplineProbeHit probeBestZipline( const CharacterBodySpec& body, V3 feetPosCm, V3 velocityCmS,
													float yawRad ) const noexcept {
		return kinetic_parkour_detail::probeZiplinesAt( body, ziplines_, feetPosCm, velocityCmS, yawRad );
	}

	// ---- ContinuousTraversalComposer Lookahead Forwarding ----

	[[nodiscard]] TraversalHandoffContract
	composeChainLookahead( const SceneQueryWorld& world, const TraversalDetector* detector,
						   const CharacterArchetypeProfile& profile, const CharacterMovementState& baseMovement,
						   const TerrainSurfaceState& terrain = {},
						   HandAvailability handAvailability = HandAvailability::BothFree,
						   ParkourVerticalIntent verticalIntent = ParkourVerticalIntent::Neutral,
						   uint32_t collisionLayerMask = ~0u,
						   ParkourRigContacts* outRigContacts = nullptr ) const noexcept {
		ChainLookaheadContext ctx{};
		ctx.baseMovement = baseMovement;
		ctx.extendedState = state_;
		ctx.profile = profile;
		ctx.terrain = terrain;
		ctx.handAvailability = handAvailability;
		ctx.verticalIntent = verticalIntent;
		ctx.ignoredWallColliderId = ( wallReattachCooldownTimerSec_ > 0.0f ) ? lastKickedWallId_ : 0u;
		ctx.collisionLayerMask = collisionLayerMask;
		return composer_.composeChainLookahead( world, detector, grappleAnchors_, ziplines_, ctx, outRigContacts );
	}

	// ---- Main Zero-Allocation Per-Tick Step ----

	const ExtendedKineticState& step( const SceneQueryWorld& world, const CharacterArchetypeProfile& profile,
									  const ExtendedKineticInput& input, float dtSec,
									  const TraversalDetector* detector = nullptr ) {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return state_;
		}
		const float dt = std::min( dtSec, 0.05f );
		const CharacterBodySpec body = profile.deriveBodySpec();

		// Clear single-tick event pulses
		state_.modeChangedThisTick = false;
		state_.wallKickTriggeredThisTick = false;
		state_.airDashTriggeredThisTick = false;
		state_.enemyVaultTriggeredThisTick = false;
		state_.grappleReleaseBoostThisTick = false;
		state_.quickBoostTriggeredThisTick = false;
		state_.landingImpactMitigation01 = 0.0f;

		// Advance cooldowns & flow decay
		wallReattachCooldownTimerSec_ = std::max( 0.0f, wallReattachCooldownTimerSec_ - dt );
		state_.airDashCooldownSec = std::max( 0.0f, state_.airDashCooldownSec - dt );
		state_.quickBoostCooldownSec = std::max( 0.0f, state_.quickBoostCooldownSec - dt );
		state_.flowMomentum01 = std::max( 0.0f, state_.flowMomentum01 - cfg_.flowDecayPerSec * dt );
		if ( state_.flowMomentum01 <= 0.01f && state_.mode == ExtendedMovementMode::None &&
			 input.baseMovement.grounded && kinetic_parkour_detail::horizLength( input.baseMovement.velocityCmS ) < 20.0f ) {
			state_.chainComboCount = 0u;
		}
		if ( state_.skillRollActive ) {
			state_.skillRollTimerSec = std::max( 0.0f, state_.skillRollTimerSec - dt );
			if ( state_.skillRollTimerSec <= 0.0f ) {
				state_.skillRollActive = false;
			}
		}

		// Sync pose/velocity from base movement controller whenever not actively overriding movement
		if ( state_.mode == ExtendedMovementMode::None && input.syncFromBaseMovement ) {
			state_.feetPositionCm = input.baseMovement.feetPositionCm;
			state_.velocityCmS = input.baseMovement.velocityCmS;
			if ( !state_.quickTurn180Active ) {
				state_.yawRad = kinetic_parkour_detail::wrapAnglePi( input.baseMovement.yawRad );
			}
			state_.currentRadiusCm =
				( input.baseMovement.currentRadiusCm > 1.0f ) ? input.baseMovement.currentRadiusCm : body.capsuleRadiusCm;
			state_.currentHalfHeightCm = ( input.baseMovement.currentHalfHeightCm > 0.5f )
											 ? input.baseMovement.currentHalfHeightCm
											 : body.standingHalfHeightCm;
		}

		// Refill air-dash charges and clear wall-kick chain on landing
		if ( state_.mode == ExtendedMovementMode::None && input.baseMovement.grounded ) {
			state_.airDashChargesRemaining = cfg_.airDashMaxCharges;
			state_.wallKickChainCount = 0u;
		}

		// Compute instantaneous acceleration for Load-Balance solver
		const V3 accelCmS2 = hasPrevVelocity_ ? ( ( state_.velocityCmS - prevVelocityCmS_ ) * ( 1.0f / dt ) ) : V3{};
		state_.loadBalance = loadBalanceSolver_.step( body, input.terrain, state_.velocityCmS, accelCmS2,
													  state_.yawRad, input.baseMovement.groundNormal,
													  input.braceLeft01, input.braceRight01, dt );

		// Evaluate skill-roll, quick-180, air-dash, and enemy vault-over overlays
		if ( state_.mode == ExtendedMovementMode::None ) {
			tryEvaluateSkillRoll( profile, body, input );
			tryEvaluateEnemyVaultOver( world, profile, body, input );
		}
		tryEvaluateQuickTurn180( profile, input, dt );
		tryEvaluateAirDash( profile, input );

		// Evaluate mode entry if still in None
		if ( state_.mode == ExtendedMovementMode::None ) {
			evaluateExtendedModeEntries( world, profile, body, input );
		}

		// Step active extended mode
		state_.modeElapsedSec += dt;
		switch ( state_.mode ) {
			case ExtendedMovementMode::None:
				break;
			case ExtendedMovementMode::Prone:
				stepProne( world, profile, body, input, dt );
				break;
			case ExtendedMovementMode::Sliding:
				stepSliding( world, profile, body, input, dt );
				break;
			case ExtendedMovementMode::WallRunningLeft:
			case ExtendedMovementMode::WallRunningRight:
				stepWallRun( world, profile, body, input, dt );
				break;
			case ExtendedMovementMode::GrappleSwinging:
				stepGrappleSwing( world, profile, body, input, dt );
				break;
			case ExtendedMovementMode::GrappleZipping:
				stepGrappleZip( world, body, input, dt );
				break;
			case ExtendedMovementMode::Ziplining:
				stepZipline( world, profile, body, input, dt );
				break;
			case ExtendedMovementMode::Gliding:
				stepGliding( world, body, input, dt );
				break;
			case ExtendedMovementMode::Swimming:
				stepSwimming( world, body, input, dt );
				break;
			case ExtendedMovementMode::BoostedFlight:
				stepBoostedFlight( world, input, dt );
				break;
		}

		prevVelocityCmS_ = state_.velocityCmS;
		hasPrevVelocity_ = true;

		// Compose Move N -> Move N+1 lookahead handoff contract & world-space ParkourRigContacts
		state_.handoff = composeChainLookahead( world, detector, profile, input.baseMovement, input.terrain,
												input.intent.handAvailability, input.verticalIntent,
												input.collisionLayerMask, &state_.rigContacts );
		state_.totalMetabolicPowerW = state_.rigContacts.legPowerW + state_.rigContacts.leftArmPowerW +
									  state_.rigContacts.rightArmPowerW + state_.rigContacts.gripPowerW;
		return state_;
	}
};

} // namespace engine::character
