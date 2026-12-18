#pragma once

// ============================================================================
// OrraMetal Engine-Generic Character Movement Controller
//
// Zero-allocation, lock-free, pure C++20 capsule locomotion & traversal solver
// driven solely by CharacterBodySpec + mirrored JSON config. Serves both human
// players and AI/NPC characters through the shared CharacterIntent vocabulary.
//
// Handles all 10 MovementMode states:
//   Grounded, Crouched, Airborne, Hanging, Climbing, Vaulting, Mantling,
//   Dodging, RootMotionLocked, RagdollRecovery.
//
// Coordinate convention: right-handed Z-up (+Z up, +X forward at yaw=0,
// centimetres, radians, seconds). Built directly on SceneQueryWorld
// collide-and-slide, sphere casts, and raycasts with reusable workspace.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string_view>
#include <utility>

namespace engine::character {

// ============================================================================
// Mirrored Config Schema
// (`Engine/Config/Character/character_movement_controller_config.json`)
// ============================================================================

struct CharacterMovementControllerConfig {
	float gravityCmS2 = engine::physics::rigid::gravityCmS2;
	float terminalFallSpeedCmS = 3200.0f;
	float airControlFactor = 0.38f;
	float apexGravityScale = 0.68f;
	float apexSpeedThresholdCmS = 85.0f;
	float jumpCutGravityMultiplier = 2.1f;

	float coyoteTimeSec = 0.12f;
	float jumpBufferSec = 0.14f;
	float hardLandingSpeedCmS = 720.0f;

	float groundAccelCmS2 = 2400.0f;
	float groundDecelCmS2 = 2800.0f;
	float crouchAccelCmS2 = 1600.0f;
	float turnRateRadPerSec = 11.5f;
	float pivotTurnAngleRad = 2.25f;

	float steepSlopeSlideAccelCmS2 = 650.0f;
	float maxWalkableSlopeDeg = 48.0f;
	float uncrouchClearanceMarginCm = 4.0f;

	float hangVerticalOffsetCm = -15.0f;
	float hangWallOffsetCm = 28.0f;
	float hangPullUpDurationSec = 0.58f;
	float vaultDefaultDurationSec = 0.48f;
	float mantleDefaultDurationSec = 0.62f;

	float ladderSnapSpeedCmS = 420.0f;
	float ladderDismountTopOffsetCm = 45.0f;

	float minAnalogMoveThreshold = 0.05f;
	float walkToJogThreshold01 = 0.42f;
	float jogToRunThreshold01 = 0.80f;

	float exertionSpeedFloorScale = 0.65f;
	float exertionJumpFloorScale = 0.72f;

	[[nodiscard]] bool operator==( const CharacterMovementControllerConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<CharacterMovementControllerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CharacterMovementControllerConfig cfg{};
		cfg.gravityCmS2 = r.requireFloatAtLeast( "gravity_cm_s2", 0.0f );
		cfg.terminalFallSpeedCmS = r.requireFloatAtLeast( "terminal_fall_speed_cm_s", 1.0f );
		cfg.airControlFactor = r.requireFloat( "air_control_factor", 0.0f, 1.0f );
		cfg.apexGravityScale = r.requireFloat( "apex_gravity_scale", 0.05f, 2.0f );
		cfg.apexSpeedThresholdCmS = r.requireFloatAtLeast( "apex_speed_threshold_cm_s", 0.0f );
		cfg.jumpCutGravityMultiplier = r.requireFloatAtLeast( "jump_cut_gravity_multiplier", 1.0f );

		cfg.coyoteTimeSec = r.requireFloatAtLeast( "coyote_time_sec", 0.0f );
		cfg.jumpBufferSec = r.requireFloatAtLeast( "jump_buffer_sec", 0.0f );
		cfg.hardLandingSpeedCmS = r.requireFloatAtLeast( "hard_landing_speed_cm_s", 1.0f );

		cfg.groundAccelCmS2 = r.requireFloatAtLeast( "ground_accel_cm_s2", 1.0f );
		cfg.groundDecelCmS2 = r.requireFloatAtLeast( "ground_decel_cm_s2", 1.0f );
		cfg.crouchAccelCmS2 = r.requireFloatAtLeast( "crouch_accel_cm_s2", 1.0f );
		cfg.turnRateRadPerSec = r.requireFloatAtLeast( "turn_rate_rad_per_sec", 0.1f );
		cfg.pivotTurnAngleRad = r.requireFloat( "pivot_turn_angle_rad", 0.1f, 3.1415926f );

		cfg.steepSlopeSlideAccelCmS2 = r.requireFloatAtLeast( "steep_slope_slide_accel_cm_s2", 0.0f );
		cfg.maxWalkableSlopeDeg = r.requireFloat( "max_walkable_slope_deg", 1.0f, 89.0f );
		cfg.uncrouchClearanceMarginCm = r.requireFloatAtLeast( "uncrouch_clearance_margin_cm", 0.0f );

		cfg.hangVerticalOffsetCm = r.requireFloatAtLeast( "hang_vertical_offset_cm", -1000.0f );
		cfg.hangWallOffsetCm = r.requireFloatAtLeast( "hang_wall_offset_cm", 0.0f );
		cfg.hangPullUpDurationSec = r.requireFloatAtLeast( "hang_pull_up_duration_sec", 0.05f );
		cfg.vaultDefaultDurationSec = r.requireFloatAtLeast( "vault_default_duration_sec", 0.05f );
		cfg.mantleDefaultDurationSec = r.requireFloatAtLeast( "mantle_default_duration_sec", 0.05f );

		cfg.ladderSnapSpeedCmS = r.requireFloatAtLeast( "ladder_snap_speed_cm_s", 1.0f );
		cfg.ladderDismountTopOffsetCm = r.requireFloatAtLeast( "ladder_dismount_top_offset_cm", 0.0f );

		cfg.minAnalogMoveThreshold = r.requireFloat( "min_analog_move_threshold", 0.0f, 0.5f );
		cfg.walkToJogThreshold01 = r.requireFloat( "walk_to_jog_threshold_01", 0.05f, 0.95f );
		cfg.jogToRunThreshold01 = r.requireFloat( "jog_to_run_threshold_01", 0.1f, 1.0f );

		cfg.exertionSpeedFloorScale = r.requireFloat( "exertion_speed_floor_scale", 0.1f, 1.0f );
		cfg.exertionJumpFloorScale = r.requireFloat( "exertion_jump_floor_scale", 0.1f, 1.0f );

		if ( r.ok() && cfg.walkToJogThreshold01 <= cfg.minAnalogMoveThreshold ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "walk_to_jog_threshold_01",
					"walk_to_jog_threshold_01 must be greater than min_analog_move_threshold" );
		}
		if ( r.ok() && cfg.jogToRunThreshold01 < cfg.walkToJogThreshold01 ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "jog_to_run_threshold_01",
					"jog_to_run_threshold_01 must be >= walk_to_jog_threshold_01" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CharacterMovementControllerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CharacterMovementControllerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CharacterMovementControllerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CharacterMovementControllerConfig>(
			"Character/CharacterMovementController" );
	}
};

// ============================================================================
// Auxiliary Inputs & Full Runtime Movement State
// ============================================================================

struct MovingPlatformMotion {
	uint64_t colliderId = 0u;
	V3 linearDeltaCm{};
	float yawDeltaRad = 0.0f;
	V3 pivotWorldCm{};
	bool active = false;
};

struct RootMotionOverride {
	V3 deltaWorldCm{};
	float deltaYawRad = 0.0f;
	float translationAuthority01 = 0.0f;
	float rotationAuthority01 = 0.0f;
	bool ignoreGravity = false;
};

struct CharacterMovementState {
	MovementMode mode = MovementMode::Grounded;
	GaitKind gait = GaitKind::Idle;
	DodgeKind activeDodge = DodgeKind::None;
	HangStyle hangStyle = HangStyle::None;

	V3 feetPositionCm{};
	V3 velocityCmS{};
	float yawRad = 0.0f;
	float angularVelocityRadS = 0.0f;

	float currentHalfHeightCm = 58.0f;
	float currentRadiusCm = 26.0f;

	bool grounded = true;
	bool crouched = false;
	bool onSteepSlope = false;
	bool steppedUp = false;
	bool snappedDown = false;
	bool blockedUncrouch = false;
	bool landedThisTick = false;
	bool hardLandedThisTick = false;
	bool jumpLaunchedThisTick = false;
	bool pivotTurnTriggered = false;

	V3 groundNormal{ 0.0f, 0.0f, 1.0f };
	uint64_t supportColliderId = 0u;
	float groundSlopeRad = 0.0f;
	float stepHeightCm = 0.0f;
	float landingImpactSpeedCmS = 0.0f;

	float coyoteTimerSec = 0.0f;
	float jumpBufferTimerSec = 0.0f;
	float airborneTimeSec = 0.0f;
	float modeElapsedSec = 0.0f;

	// Active traversal / dodge state
	TraversalOpportunity activeTraversal{};
	LadderDescriptor activeLadder{};
	float traversalNormalizedTime = 0.0f;
	float traversalDurationSec = 0.0f;
	float ladderHeightCm = 0.0f;
	V3 dodgeDirXY{};
	float dodgeDistanceCm = 0.0f;
	float dodgeDurationSec = 0.0f;
	float dodgePrevProgress = 0.0f;

	// Instantaneous mechanical power demand in Watts for PhysiologyExertionSystem
	float mechanicalPowerDemandW = 0.0f;

	// Locomotion blend-space & orientation-warping coordinates
	float localSpeedRatio01 = 0.0f;
	float localMoveAngleRad = 0.0f;
};

struct CharacterMoveStepInput {
	CharacterIntent intent{};
	RootMotionOverride rootMotion{};
	MovingPlatformMotion platform{};
	const TraversalOpportunity* requestedTraversal = nullptr;
	const LadderDescriptor* requestedLadder = nullptr;
	float exertionCapacity01 = 1.0f;
	uint32_t collisionLayerMask = ~0u;
	bool allowRootMotionLock = false;
};

// ============================================================================
// Internal Math & Kinematics Helpers (`movement_detail`)
// ============================================================================

namespace movement_detail {

[[nodiscard]] inline float clamp01( float v ) noexcept {
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float wrapAnglePi( float angleRad ) noexcept {
	if ( !std::isfinite( angleRad ) ) {
		return 0.0f;
	}
	constexpr float kPi = std::numbers::pi_v<float>;
	constexpr float kTwoPi = 2.0f * kPi;
	float a = std::fmod( angleRad + kPi, kTwoPi );
	if ( a < 0.0f ) {
		a += kTwoPi;
	}
	return a - kPi;
}

[[nodiscard]] inline V3 forwardFromYaw( float yawRad ) noexcept {
	return V3{ std::cos( yawRad ), std::sin( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 rightFromYaw( float yawRad ) noexcept {
	return V3{ std::sin( yawRad ), -std::cos( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 leftFromYaw( float yawRad ) noexcept {
	return V3{ -std::sin( yawRad ), std::cos( yawRad ), 0.0f };
}

[[nodiscard]] inline V2 normalize2DOr( V2 v, V2 fallback ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-10f ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline V3 normalizeXYOr( V3 v, V3 fallback ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y;
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-10f ) {
		return fallback;
	}
	const float invLen = 1.0f / std::sqrt( lenSq );
	return V3{ v.x * invLen, v.y * invLen, 0.0f };
}

[[nodiscard]] inline V3 normalize3DOr( V3 v, V3 fallback ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !std::isfinite( lenSq ) || lenSq <= 1e-10f ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

[[nodiscard]] inline V3 capsuleCenterFromFeet( V3 feetPosCm, float radiusCm, float halfHeightCm ) noexcept {
	return feetPosCm + V3{ 0.0f, 0.0f, radiusCm + halfHeightCm };
}

[[nodiscard]] inline V3 feetFromCapsuleCenter( V3 centerCm, float radiusCm, float halfHeightCm ) noexcept {
	return centerCm - V3{ 0.0f, 0.0f, radiusCm + halfHeightCm };
}

[[nodiscard]] inline float stepYawToward( float currentYawRad, float targetYawRad, float maxStepRad ) noexcept {
	const float err = wrapAnglePi( targetYawRad - currentYawRad );
	const float delta = std::clamp( err, -maxStepRad, maxStepRad );
	return wrapAnglePi( currentYawRad + delta );
}

// Exact piecewise-linear displacement integral for constant-acceleration horizontal velocity ramp
// v0 -> v1 over dtSec (invariant under arbitrary dt subdivision when cruising or accelerating).
[[nodiscard]] inline V2 exactRampDeltaXY( V2 v0, V2 v1, float accelCmS2, float dtSec ) noexcept {
	if ( dtSec <= 0.0f ) {
		return V2{ 0.0f, 0.0f };
	}
	const float dvLen = simd_length( v1 - v0 );
	if ( accelCmS2 <= 1e-6f || dvLen <= 1e-6f ) {
		return v1 * dtSec;
	}
	const float tRamp = std::min( dtSec, dvLen / accelCmS2 );
	const float tCruise = dtSec - tRamp;
	return ( v0 + v1 ) * ( 0.5f * tRamp ) + v1 * tCruise;
}

[[nodiscard]] inline V3 evalQuadraticAnchorArc( V3 p0, V3 apex, V3 p2, float u ) noexcept {
	// Quadratic Bezier passing exactly through p0 (u=0), apex (u=0.5), and p2 (u=1).
	const V3 control = 2.0f * apex - 0.5f * ( p0 + p2 );
	const float om = 1.0f - u;
	return ( om * om ) * p0 + ( 2.0f * om * u ) * control + ( u * u ) * p2;
}

[[nodiscard]] inline V3 steepestDescentDir( V3 normal ) noexcept {
	const V3 raw{ normal.x * normal.z, normal.y * normal.z, normal.z * normal.z - 1.0f };
	return normalize3DOr( raw, V3{ 0.0f, 0.0f, -1.0f } );
}

} // namespace movement_detail

// ============================================================================
// CharacterMovementController
// ============================================================================

class CharacterMovementController {
	using SceneQueryWorld = engine::physics::collision::frontier::SceneQueryWorld;
	using CharacterCapsule = engine::physics::collision::frontier::CharacterCapsule;
	using CharacterMoveResult = engine::physics::collision::frontier::CharacterMoveResult;
	using CharacterMoveWorkspace = engine::physics::collision::frontier::CharacterMoveWorkspace;
	using SceneQueryHit = engine::physics::collision::frontier::SceneQueryHit;
	using RayQuery = engine::physics::collision::frontier::RayQuery;
	using ScrewCcdAndSceneQueriesConfig =
		engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig;

	CharacterMovementControllerConfig cfg_{};
	CharacterBodySpec body_{};
	CharacterMoveWorkspace workspace_{};
	CharacterMovementState state_{};

	// Internal continuous state (zero heap allocations, zero locks)
	bool crouchToggled_ = false;
	bool launchedByJump_ = false;
	bool jumpCutActive_ = false;
	bool pendingBufferedJumpOnLand_ = false;
	V3 traversalStartPosCm_{};
	float traversalStartYawRad_ = 0.0f;
	float vaultEntrySpeedCmS_ = 0.0f;
	float dodgeElapsedSec_ = 0.0f;

	[[nodiscard]] float cosMaxWalkableSlope() const noexcept {
		return std::cos( cfg_.maxWalkableSlopeDeg * ( std::numbers::pi_v<float> / 180.0f ) );
	}

	[[nodiscard]] float totalMassKg() const noexcept {
		return std::max( 1.0f, body_.bodyMassKg + body_.carriedMassKg );
	}

	[[nodiscard]] float gravityMps2() const noexcept { return cfg_.gravityCmS2 * 0.01f; }

	[[nodiscard]] float standingTotalHeightCm() const noexcept {
		return 2.0f * ( body_.standingHalfHeightCm + body_.capsuleRadiusCm );
	}

	[[nodiscard]] V3 hangFeetForEdge( V3 edgePointCm, V3 wallNormalXY ) const noexcept {
		const float capTopZ = edgePointCm.z + cfg_.hangVerticalOffsetCm;
		const float feetZ = capTopZ - standingTotalHeightCm();
		return V3{ edgePointCm.x + wallNormalXY.x * cfg_.hangWallOffsetCm,
				   edgePointCm.y + wallNormalXY.y * cfg_.hangWallOffsetCm, feetZ };
	}

	struct SupportProbeResult {
		SceneQueryHit hit{};
		float normalGapCm = 0.0f;
	};

	// Zero-allocation downward support probe identifying supportColliderId, exact normal, and contact gap.
	[[nodiscard]] bool isTrueSteepSlopeUnderFeet( const SceneQueryWorld& world, V3 feetPosCm, float radiusCm,
												  float cosMaxSlope, const SupportProbeResult& probe,
												  uint32_t layerMask ) const noexcept {
		if ( !probeContactsSurface( probe ) || probe.hit.normal.z <= 0.05f ||
			 probe.hit.normal.z >= cosMaxSlope ) {
			return false;
		}
		// Distinguish a real steep ramp from a capsule hemisphere grazing a sharp 90-degree ledge corner:
		// a genuine sloped face continues beneath the foot center with a steep face normal, whereas
		// stepping past a horizontal ledge drops a center ray into empty air (or onto the flat top).
		const float rayOffsetCm = std::max( 4.0f, radiusCm );
		const float maxDropCm = std::max( 16.0f, radiusCm * 3.0f );
		RayQuery centerRay{};
		centerRay.originCm = feetPosCm + V3{ 0.0f, 0.0f, rayOffsetCm };
		centerRay.dir = V3{ 0.0f, 0.0f, -1.0f };
		centerRay.maxDistCm = rayOffsetCm + maxDropCm;
		centerRay.layerMask = layerMask;
		const SceneQueryHit centerHit = world.raycastClosest( centerRay );
		return centerHit.hit && centerHit.normal.z > 0.05f && centerHit.normal.z < cosMaxSlope;
	}

	[[nodiscard]] SupportProbeResult probeSupportBelow( const SceneQueryWorld& world, V3 feetPosCm,
														float radiusCm, uint32_t layerMask ) const noexcept {
		constexpr float kProbeDropCm = 14.0f;
		const float probeRadius = std::max( 1.0f, radiusCm - 1.0f );
		const V3 startCm = feetPosCm + V3{ 0.0f, 0.0f, radiusCm + 1.0f };
		const SceneQueryHit hit =
			world.sphereCastClosest( startCm, probeRadius, V3{ 0.0f, 0.0f, -kProbeDropCm }, layerMask );
		if ( hit.hit ) {
			const float gapCm =
				hit.startedPenetrating ? 0.0f : ( hit.t * kProbeDropCm * std::max( 0.1f, hit.normal.z ) );
			return SupportProbeResult{ hit, gapCm };
		}
		const float rayOffsetCm = std::max( 4.0f, radiusCm );
		RayQuery ray{};
		ray.originCm = feetPosCm + V3{ 0.0f, 0.0f, rayOffsetCm };
		ray.dir = V3{ 0.0f, 0.0f, -1.0f };
		ray.maxDistCm = rayOffsetCm + kProbeDropCm;
		ray.layerMask = layerMask;
		const SceneQueryHit rayHit = world.raycastClosest( ray );
		const float gapCm =
			( !rayHit.hit || rayHit.startedPenetrating )
				? 0.0f
				: ( std::max( 0.0f, rayHit.t - rayOffsetCm ) * std::max( 0.1f, rayHit.normal.z ) );
		return SupportProbeResult{ rayHit, gapCm };
	}

	// Returns true when a downward support probe actually contacts the probed surface (not far below in air).
	[[nodiscard]] static bool probeContactsSurface( const SupportProbeResult& probe ) noexcept {
		return probe.hit.hit && ( probe.hit.startedPenetrating || probe.normalGapCm <= 4.5f );
	}

	// Separates a capsule placed flush on a floor (zero clearance) up to skinWidth so moveCharacterCapsule
	// never triggers startedPenetrating on frame 0 after reset() or external placement.
	[[nodiscard]] CharacterCapsule ensureCapsuleSeparated( const SceneQueryWorld& world, CharacterCapsule cap,
														   uint32_t layerMask ) const noexcept {
		const float initialDist = world.minDistanceToScene( cap, layerMask );
		if ( initialDist > 0.0f ) {
			return cap;
		}
		const float lift = std::max( 0.05f, world.config().characterSkinWidthCm + 0.05f );
		CharacterCapsule lifted = cap;
		lifted.centerCm.z += lift;
		if ( world.minDistanceToScene( lifted, layerMask ) > initialDist ) {
			return lifted;
		}
		return cap;
	}

	// Zero-allocation ceiling clearance check at an arbitrary candidate feet position.
	// Uses full standing capsule radius + skinWidth so uncrouching past an overhang lip
	// can never embed the standing capsule into the doorway/ceiling corner.
	[[nodiscard]] bool hasStandingClearanceAt( const SceneQueryWorld& world, V3 feetPosCm,
											   float currentHalfHeightCm, uint32_t layerMask ) const noexcept {
		const float deltaTopCm = 2.0f * ( body_.standingHalfHeightCm - currentHalfHeightCm );
		if ( deltaTopCm <= 1e-4f ) {
			return true;
		}
		const float radius = body_.capsuleRadiusCm;
		const float skin = std::max( 0.05f, world.config().characterSkinWidthCm );
		const float probeRadius = radius + skin;
		const float startSphereZ = feetPosCm.z + radius + 2.0f * currentHalfHeightCm;
		const float sweepDist = deltaTopCm + cfg_.uncrouchClearanceMarginCm;
		const SceneQueryHit hit = world.sphereCastClosest(
			V3{ feetPosCm.x, feetPosCm.y, startSphereZ }, probeRadius, V3{ 0.0f, 0.0f, sweepDist }, layerMask );
		if ( hit.hit ) {
			return false;
		}
		CharacterCapsule standingCap{};
		standingCap.radiusCm = radius;
		standingCap.halfHeightCm = body_.standingHalfHeightCm;
		standingCap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
		standingCap.centerCm = movement_detail::capsuleCenterFromFeet(
			feetPosCm + V3{ 0.0f, 0.0f, skin }, radius, body_.standingHalfHeightCm );
		return world.minDistanceToScene( standingCap, layerMask ) > 0.0f;
	}

	// Computes moving-platform world displacement and applies it safely via capsule sweep.
	void applyMovingPlatformCarry( const SceneQueryWorld& world, const MovingPlatformMotion& platform,
								   uint32_t layerMask ) {
		if ( !platform.active || !state_.grounded ) {
			return;
		}
		if ( state_.supportColliderId == 0u && platform.colliderId != 0u ) {
			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, layerMask );
			if ( sup.hit.hit ) {
				state_.supportColliderId = sup.hit.colliderId;
			}
		}
		if ( platform.colliderId != 0u && state_.supportColliderId != platform.colliderId ) {
			return;
		}

		const V3 rel = state_.feetPositionCm - platform.pivotWorldCm;
		const float c = std::cos( platform.yawDeltaRad );
		const float s = std::sin( platform.yawDeltaRad );
		const V3 rotRel{ rel.x * c - rel.y * s, rel.x * s + rel.y * c, rel.z };
		const V3 carryDeltaCm = platform.linearDeltaCm + ( rotRel - rel );
		state_.yawRad = movement_detail::wrapAnglePi( state_.yawRad + platform.yawDeltaRad );

		if ( simd_length_squared( carryDeltaCm ) > 1e-10f ) {
			const CharacterCapsule startCap = ensureCapsuleSeparated( world, activeCapsule(), layerMask );
			const CharacterMoveResult carryRes =
				world.moveCharacterCapsule( startCap, carryDeltaCm, true, workspace_, layerMask );
			state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
				carryRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
		}
	}

	// Checks for requested traversal/ladder entry when currently in a free locomotion mode.
	[[nodiscard]] bool tryConsumeTraversalRequest( const CharacterMoveStepInput& input ) noexcept {
		if ( input.requestedTraversal != nullptr &&
			 input.requestedTraversal->kind != TraversalOpportunityKind::None ) {
			return beginTraversal( *input.requestedTraversal, input.requestedLadder );
		}
		if ( input.requestedLadder != nullptr ) {
			TraversalOpportunity synth{};
			synth.kind = ( state_.mode == MovementMode::Airborne )
							 ? TraversalOpportunityKind::LadderAirCatch
							 : TraversalOpportunityKind::LadderMountBottom;
			synth.surfaceId = input.requestedLadder->ladderId;
			synth.edgePointCm = input.requestedLadder->topCenterCm;
			synth.wallNormal = input.requestedLadder->faceNormal;
			synth.targetYawRad = std::atan2( -input.requestedLadder->faceNormal.y,
											 -input.requestedLadder->faceNormal.x );
			return beginTraversal( synth, input.requestedLadder );
		}
		return false;
	}

	// Resolves directional dodge kind & world direction from CharacterIntent.
	[[nodiscard]] bool tryConsumeDodgeRequest( const CharacterIntent& intent ) noexcept {
		if ( !intent.dodgePressed ) {
			return false;
		}
		const V3 fwd3 = movement_detail::forwardFromYaw( state_.yawRad );
		const V3 right3 = movement_detail::rightFromYaw( state_.yawRad );
		const V2 fwd2{ fwd3.x, fwd3.y };
		const V2 right2{ right3.x, right3.y };
		const float moveLen = simd_length( intent.moveWorldXY );
		const bool hasMove = ( moveLen >= cfg_.minAnalogMoveThreshold );
		const V2 moveDir = hasMove ? ( intent.moveWorldXY * ( 1.0f / moveLen ) ) : fwd2;

		DodgeKind kind = intent.explicitDodgeKind;
		if ( kind == DodgeKind::None ) {
			if ( !hasMove ) {
				kind = DodgeKind::Backstep;
			} else if ( intent.hasExplicitFacing ) {
				const float fwdComp = simd_dot( moveDir, fwd2 );
				const float rightComp = simd_dot( moveDir, right2 );
				if ( std::abs( rightComp ) > std::abs( fwdComp ) ) {
					kind = ( rightComp >= 0.0f ) ? DodgeKind::SidestepRight : DodgeKind::SidestepLeft;
				} else if ( fwdComp < -0.35f ) {
					kind = DodgeKind::Backstep;
				} else {
					kind = DodgeKind::Roll;
				}
			} else {
				kind = DodgeKind::Roll;
			}
		}

		V2 dodgeDir = fwd2;
		switch ( kind ) {
			case DodgeKind::None:
				return false;
			case DodgeKind::Roll:
				dodgeDir = hasMove ? moveDir : fwd2;
				break;
			case DodgeKind::SidestepLeft:
				dodgeDir = -right2;
				break;
			case DodgeKind::SidestepRight:
				dodgeDir = right2;
				break;
			case DodgeKind::Backstep:
				dodgeDir = -fwd2;
				break;
		}
		return beginDodge( kind, dodgeDir );
	}

	void updateBlendSpaceAndGait( GaitKind desiredGait, float effJogCmS, float effRunCmS,
								  float effDashCmS ) noexcept {
		const float horizSpeedCmS = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y );
		const float refSpeedCmS = ( state_.mode == MovementMode::Crouched )
									  ? std::max( 1.0f, body_.crouchSpeedCmS )
									  : std::max( 1.0f, body_.dashSpeedCmS );
		state_.localSpeedRatio01 = movement_detail::clamp01( horizSpeedCmS / refSpeedCmS );
		if ( horizSpeedCmS > 1.0f ) {
			const float travelYaw = std::atan2( state_.velocityCmS.y, state_.velocityCmS.x );
			state_.localMoveAngleRad = movement_detail::wrapAnglePi( travelYaw - state_.yawRad );
		} else {
			state_.localMoveAngleRad = 0.0f;
		}

		if ( state_.mode == MovementMode::Crouched ) {
			state_.gait = ( horizSpeedCmS < 5.0f ) ? GaitKind::CrouchIdle : GaitKind::CrouchWalk;
			return;
		}
		if ( state_.mode == MovementMode::Grounded ) {
			if ( horizSpeedCmS < 5.0f ) {
				state_.gait = GaitKind::Idle;
			} else if ( desiredGait == GaitKind::Dash && horizSpeedCmS >= 0.85f * effRunCmS ) {
				state_.gait = GaitKind::Dash;
			} else if ( horizSpeedCmS <= 0.5f * ( body_.walkSpeedCmS + effJogCmS ) ) {
				state_.gait = GaitKind::Walk;
			} else if ( horizSpeedCmS <= 0.5f * ( effJogCmS + effRunCmS ) ) {
				state_.gait = GaitKind::Jog;
			} else if ( horizSpeedCmS <= 0.5f * ( effRunCmS + effDashCmS ) ) {
				state_.gait = GaitKind::Run;
			} else {
				state_.gait = GaitKind::Dash;
			}
			return;
		}
		if ( horizSpeedCmS < 5.0f ) {
			state_.gait = state_.crouched ? GaitKind::CrouchIdle : GaitKind::Idle;
		}
	}

	// Grounded & Crouched locomotion step (crouch/uncrouch, analog speeds, pivot, slopes, stairs, jump).
	void stepGroundedOrCrouched( const SceneQueryWorld& world, const CharacterMoveStepInput& input,
								 float dtSec, float speedExertionScale, float jumpExertionScale ) {
		const CharacterIntent& intent = input.intent;
		const float cosMaxSlope = cosMaxWalkableSlope();
		const float prevFeetZ = state_.feetPositionCm.z;
		const float prevHorizSpeedMs = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ) * 0.01f;

		// 1. Crouch / uncrouch state machine with overhead ceiling clearance verification
		if ( intent.crouchTogglePressed ) {
			crouchToggled_ = !crouchToggled_;
		}
		bool wantCrouch = intent.crouchHeld || crouchToggled_;
		if ( wantCrouch && !intent.crouchHeld && ( intent.dashPressed || intent.sprintHeld ) &&
			 canStandUp( world, input.collisionLayerMask ) ) {
			crouchToggled_ = false;
			wantCrouch = false;
		}

		if ( wantCrouch && !state_.crouched ) {
			state_.crouched = true;
			state_.currentHalfHeightCm = body_.crouchedHalfHeightCm;
		} else if ( !wantCrouch && state_.crouched ) {
			if ( canStandUp( world, input.collisionLayerMask ) ) {
				state_.crouched = false;
				state_.currentHalfHeightCm = body_.standingHalfHeightCm;
			} else {
				state_.blockedUncrouch = true;
			}
		}
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.mode = state_.crouched ? MovementMode::Crouched : MovementMode::Grounded;

		// 2. Moving-platform carry (evaluated before active locomotion so carry is passive transport)
		applyMovingPlatformCarry( world, input.platform, input.collisionLayerMask );

		// 3. Analog speed curve & directional speed scaling
		const float rawLen = simd_length( intent.moveWorldXY );
		const float mag01 = ( rawLen <= 1e-6f )
								? 0.0f
								: ( ( intent.moveMagnitude01 > 0.0f )
										? movement_detail::clamp01( intent.moveMagnitude01 )
										: movement_detail::clamp01( rawLen ) );
		const V2 moveDirXY = ( rawLen > 1e-6f ) ? ( intent.moveWorldXY * ( 1.0f / rawLen ) ) : V2{ 0.0f, 0.0f };

		const float effJog = std::max( body_.walkSpeedCmS, body_.jogSpeedCmS * speedExertionScale );
		const float effRun = std::max( body_.walkSpeedCmS, body_.runSpeedCmS * speedExertionScale );
		const float effDash = std::max( effRun, body_.dashSpeedCmS * speedExertionScale );

		float targetSpeedCmS = 0.0f;
		GaitKind desiredGait = state_.crouched ? GaitKind::CrouchIdle : GaitKind::Idle;

		if ( mag01 >= cfg_.minAnalogMoveThreshold ) {
			if ( state_.crouched ) {
				const float t = movement_detail::clamp01(
					( mag01 - cfg_.minAnalogMoveThreshold ) /
					std::max( 1e-4f, 1.0f - cfg_.minAnalogMoveThreshold ) );
				targetSpeedCmS = body_.crouchSpeedCmS * t;
				desiredGait = GaitKind::CrouchWalk;
			} else if ( intent.dashPressed ) {
				targetSpeedCmS = effDash;
				desiredGait = GaitKind::Dash;
			} else if ( intent.sprintHeld && mag01 >= cfg_.jogToRunThreshold01 ) {
				targetSpeedCmS = effDash;
				desiredGait = GaitKind::Dash;
			} else if ( intent.sprintHeld && mag01 >= cfg_.walkToJogThreshold01 ) {
				const float span = std::max( 1e-4f, cfg_.jogToRunThreshold01 - cfg_.walkToJogThreshold01 );
				const float t = movement_detail::clamp01( ( mag01 - cfg_.walkToJogThreshold01 ) / span );
				targetSpeedCmS = effJog + ( effRun - effJog ) * t;
				desiredGait = GaitKind::Run;
			} else if ( mag01 <= cfg_.walkToJogThreshold01 ) {
				const float span = std::max( 1e-4f, cfg_.walkToJogThreshold01 - cfg_.minAnalogMoveThreshold );
				const float t = movement_detail::clamp01( ( mag01 - cfg_.minAnalogMoveThreshold ) / span );
				targetSpeedCmS = body_.walkSpeedCmS * ( 0.25f + 0.75f * t );
				desiredGait = GaitKind::Walk;
			} else if ( mag01 <= cfg_.jogToRunThreshold01 ) {
				const float span = std::max( 1e-4f, cfg_.jogToRunThreshold01 - cfg_.walkToJogThreshold01 );
				const float t = movement_detail::clamp01( ( mag01 - cfg_.walkToJogThreshold01 ) / span );
				targetSpeedCmS = body_.walkSpeedCmS + ( effJog - body_.walkSpeedCmS ) * t;
				desiredGait = GaitKind::Jog;
			} else {
				const float span = std::max( 1e-4f, 1.0f - cfg_.jogToRunThreshold01 );
				const float t = movement_detail::clamp01( ( mag01 - cfg_.jogToRunThreshold01 ) / span );
				targetSpeedCmS = effJog + ( effRun - effJog ) * t;
				desiredGait = GaitKind::Run;
			}

			if ( intent.hasExplicitFacing ) {
				const float faceYaw = movement_detail::wrapAnglePi( intent.desiredFacingYawRad );
				const V2 faceFwd{ std::cos( faceYaw ), std::sin( faceYaw ) };
				const float fwdDot = std::clamp( simd_dot( moveDirXY, faceFwd ), -1.0f, 1.0f );
				const float dirScale =
					( fwdDot >= 0.0f )
						? ( body_.strafeSpeedScale + ( 1.0f - body_.strafeSpeedScale ) * fwdDot )
						: ( body_.strafeSpeedScale +
							( body_.backwardSpeedScale - body_.strafeSpeedScale ) * ( -fwdDot ) );
				targetSpeedCmS *= dirScale;
			}
		}

		// 4. Pivot turn detection & smooth horizontal acceleration / deceleration
		const V2 curVelXY{ state_.velocityCmS.x, state_.velocityCmS.y };
		const float curSpeedCmS = simd_length( curVelXY );
		if ( mag01 >= cfg_.minAnalogMoveThreshold && curSpeedCmS >= 0.35f * body_.walkSpeedCmS ) {
			const V2 curDir = curVelXY * ( 1.0f / curSpeedCmS );
			const float turnAngle = std::acos( std::clamp( simd_dot( curDir, moveDirXY ), -1.0f, 1.0f ) );
			if ( turnAngle >= cfg_.pivotTurnAngleRad ) {
				state_.pivotTurnTriggered = true;
			}
		}

		const V2 desiredVelXY = moveDirXY * targetSpeedCmS;
		float accelCmS2 = cfg_.groundAccelCmS2;
		if ( mag01 < cfg_.minAnalogMoveThreshold || state_.pivotTurnTriggered ||
			 simd_dot( curVelXY, desiredVelXY ) < 0.0f ) {
			accelCmS2 = cfg_.groundDecelCmS2;
		} else if ( state_.crouched ) {
			accelCmS2 = cfg_.crouchAccelCmS2;
		}

		const V2 dv = desiredVelXY - curVelXY;
		const float dvLen = simd_length( dv );
		const float maxStep = accelCmS2 * dtSec;
		const V2 nextVelXY = ( dvLen <= maxStep ) ? desiredVelXY : ( curVelXY + dv * ( maxStep / dvLen ) );

		// 5. Smooth facing yaw update
		if ( intent.hasExplicitFacing ) {
			state_.yawRad = movement_detail::stepYawToward( state_.yawRad, intent.desiredFacingYawRad,
															cfg_.turnRateRadPerSec * dtSec );
		} else if ( mag01 >= cfg_.minAnalogMoveThreshold ) {
			const float targetYaw = std::atan2( moveDirXY.y, moveDirXY.x );
			state_.yawRad =
				movement_detail::stepYawToward( state_.yawRad, targetYaw, cfg_.turnRateRadPerSec * dtSec );
		}

		// 6. Buffered jump takeoff (checks overhead clearance if crouched)
		const bool consumeBufferedJump =
			( state_.jumpBufferTimerSec > 0.0f || pendingBufferedJumpOnLand_ ) && !state_.onSteepSlope;
		pendingBufferedJumpOnLand_ = false;
		if ( consumeBufferedJump ) {
			bool jumpClear = true;
			if ( state_.crouched ) {
				if ( canStandUp( world, input.collisionLayerMask ) ) {
					state_.crouched = false;
					crouchToggled_ = false;
					state_.currentHalfHeightCm = body_.standingHalfHeightCm;
				} else {
					state_.blockedUncrouch = true;
					jumpClear = false;
				}
			}
			if ( jumpClear ) {
				const float jumpSpeedCmS = body_.jumpTakeoffSpeedCmS * jumpExertionScale;
				const float vzPrev = jumpSpeedCmS;
				const float vzNext = std::max( -cfg_.terminalFallSpeedCmS, vzPrev - cfg_.gravityCmS2 * dtSec );
				const float launchDz = 0.5f * ( vzPrev + vzNext ) * dtSec;
				const V2 launchDeltaXY =
					movement_detail::exactRampDeltaXY( curVelXY, nextVelXY, accelCmS2, dtSec );

				state_.velocityCmS = V3{ nextVelXY.x, nextVelXY.y, vzNext };
				state_.grounded = false;
				state_.onSteepSlope = false;
				state_.supportColliderId = 0u;
				state_.mode = MovementMode::Airborne;
				state_.jumpLaunchedThisTick = true;
				state_.jumpBufferTimerSec = 0.0f;
				state_.coyoteTimerSec = 0.0f;
				state_.airborneTimeSec = dtSec;
				launchedByJump_ = true;
				jumpCutActive_ = false;

				const V3 launchDelta{ launchDeltaXY.x, launchDeltaXY.y, launchDz };
				const CharacterCapsule launchCap =
					ensureCapsuleSeparated( world, activeCapsule(), input.collisionLayerMask );
				const CharacterMoveResult launchRes = world.moveCharacterCapsule(
					launchCap, launchDelta, false, workspace_, input.collisionLayerMask );
				state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
					launchRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
				if ( launchRes.collided && launchRes.achievedDeltaCm.z < launchDelta.z * 0.5f ) {
					state_.velocityCmS.z = 0.0f;
					launchedByJump_ = false;
				}

				const float vJumpMs = jumpSpeedCmS * 0.01f;
				const float jumpWorkJ = 0.5f * totalMassKg() * vJumpMs * vJumpMs;
				constexpr float kTakeoffPushDurationSec = 0.22f;
				state_.mechanicalPowerDemandW = jumpWorkJ / kTakeoffPushDurationSec;
				updateBlendSpaceAndGait( desiredGait, effJog, effRun, effDash );
				return;
			}
		}

		// 7. Build requested capsule delta (exact ramp integral + optional partial root-motion blending)
		const V2 rampDeltaXY = movement_detail::exactRampDeltaXY( curVelXY, nextVelXY, accelCmS2, dtSec );
		V3 requestedDeltaCm{ rampDeltaXY.x, rampDeltaXY.y, 0.0f };
		const float tAuth = movement_detail::clamp01( input.rootMotion.translationAuthority01 );
		if ( tAuth > 0.0f ) {
			requestedDeltaCm = requestedDeltaCm * ( 1.0f - tAuth ) + input.rootMotion.deltaWorldCm * tAuth;
		}
		const float rAuth = movement_detail::clamp01( input.rootMotion.rotationAuthority01 );
		if ( rAuth > 0.0f ) {
			state_.yawRad =
				movement_detail::wrapAnglePi( state_.yawRad + input.rootMotion.deltaYawRad * rAuth );
		}

		// 8. Execute SceneQueryWorld collide-and-slide with stair step-up & step-down snap
		const CharacterCapsule startCap =
			ensureCapsuleSeparated( world, activeCapsule(), input.collisionLayerMask );
		const CharacterMoveResult moveRes = world.moveCharacterCapsule(
			startCap, requestedDeltaCm, true, workspace_, input.collisionLayerMask );
		state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
			moveRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
		state_.steppedUp = moveRes.steppedUp;
		state_.snappedDown = moveRes.snappedDown;
		state_.stepHeightCm = moveRes.stepHeightCm;

		if ( moveRes.grounded && moveRes.groundNormal.z >= cosMaxSlope ) {
			state_.grounded = true;
			state_.onSteepSlope = false;
			state_.groundNormal = moveRes.groundNormal;
			state_.groundSlopeRad = std::acos( std::clamp( moveRes.groundNormal.z, -1.0f, 1.0f ) );
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.airborneTimeSec = 0.0f;

			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;

			if ( moveRes.collided && !moveRes.steppedUp ) {
				state_.velocityCmS = V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec,
										 0.0f };
			} else {
				state_.velocityCmS = V3{ nextVelXY.x, nextVelXY.y, 0.0f };
			}
		} else {
			// Check whether the character stepped onto a non-walkable steep slope or off a ledge
			const SupportProbeResult probe =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			if ( isTrueSteepSlopeUnderFeet( world, state_.feetPositionCm, state_.currentRadiusCm, cosMaxSlope, probe,
											input.collisionLayerMask ) ) {
				state_.grounded = false;
				state_.onSteepSlope = true;
				state_.groundNormal = probe.hit.normal;
				state_.groundSlopeRad = std::acos( std::clamp( probe.hit.normal.z, -1.0f, 1.0f ) );
				state_.supportColliderId = probe.hit.colliderId;
				state_.coyoteTimerSec = 0.0f;
				state_.airborneTimeSec = 0.0f;

				const V3 downSlope = movement_detail::steepestDescentDir( probe.hit.normal );
				V3 slideVel{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec, 0.0f };
				const float intoSlope = simd_dot( slideVel, probe.hit.normal );
				if ( intoSlope < 0.0f ) {
					slideVel -= intoSlope * probe.hit.normal;
				}
				slideVel += downSlope *
							( cfg_.steepSlopeSlideAccelCmS2 * std::sin( state_.groundSlopeRad ) * dtSec );
				state_.velocityCmS = slideVel;
				state_.mode = MovementMode::Airborne;
				launchedByJump_ = false;
				jumpCutActive_ = false;
			} else {
				state_.grounded = false;
				state_.onSteepSlope = false;
				state_.supportColliderId = 0u;
				state_.groundNormal = V3{ 0.0f, 0.0f, 1.0f };
				state_.groundSlopeRad = 0.0f;
				state_.coyoteTimerSec = cfg_.coyoteTimeSec;
				state_.airborneTimeSec = 0.0f;
				state_.velocityCmS =
					V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec, 0.0f };
				state_.mode = MovementMode::Airborne;
				launchedByJump_ = false;
				jumpCutActive_ = false;
			}
		}

		// 9. Physically grounded mechanical power demand (Watts)
		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vHorizMs = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ) * 0.01f;
		const float vUpMs = std::max( 0.0f, ( state_.feetPositionCm.z - prevFeetZ ) / dtSec ) * 0.01f;
		const float speedFrac = movement_detail::clamp01( vHorizMs / std::max( 0.5f, body_.dashSpeedCmS * 0.01f ) );
		const float mechCostPerKgM = state_.crouched ? 1.35f : ( 0.65f + 0.80f * speedFrac );
		constexpr float kHalfRhoCdA = 0.5f * 1.225f * 0.60f;
		const float pLoco = m * mechCostPerKgM * vHorizMs + kHalfRhoCdA * vHorizMs * vHorizMs * vHorizMs;
		const float pClimb = ( vUpMs > 0.01f ) ? ( m * g * vUpMs ) : 0.0f;
		const float posAccelMs2 = std::max( 0.0f, ( vHorizMs - prevHorizSpeedMs ) / dtSec );
		const float pAccel = m * vHorizMs * posAccelMs2;
		state_.mechanicalPowerDemandW = std::max( 0.0f, pLoco + pClimb + pAccel );

		updateBlendSpaceAndGait( desiredGait, effJog, effRun, effDash );
	}

	// Airborne step (coyote jump, variable jump-cut, apex hang-time, air control, steep slope, landing).
	void stepAirborne( const SceneQueryWorld& world, const CharacterMoveStepInput& input, float dtSec,
					   float speedExertionScale, float jumpExertionScale ) {
		const CharacterIntent& intent = input.intent;
		const float cosMaxSlope = cosMaxWalkableSlope();

		if ( intent.crouchTogglePressed ) {
			crouchToggled_ = !crouchToggled_;
		}

		// 1. Coyote-time jump takeoff before timers expire
		float jumpPowerW = 0.0f;
		if ( state_.coyoteTimerSec > 0.0f && state_.jumpBufferTimerSec > 0.0f && !state_.onSteepSlope ) {
			bool jumpClear = true;
			if ( state_.crouched ) {
				if ( canStandUp( world, input.collisionLayerMask ) ) {
					state_.crouched = false;
					crouchToggled_ = false;
					state_.currentHalfHeightCm = body_.standingHalfHeightCm;
				} else {
					state_.blockedUncrouch = true;
					jumpClear = false;
				}
			}
			if ( jumpClear ) {
				const float jumpSpeedCmS = body_.jumpTakeoffSpeedCmS * jumpExertionScale;
				state_.velocityCmS.z = jumpSpeedCmS;
				state_.jumpLaunchedThisTick = true;
				state_.coyoteTimerSec = 0.0f;
				state_.jumpBufferTimerSec = 0.0f;
				launchedByJump_ = true;
				jumpCutActive_ = false;
				const float vJumpMs = jumpSpeedCmS * 0.01f;
				jumpPowerW = ( 0.5f * totalMassKg() * vJumpMs * vJumpMs ) / 0.22f;
			}
		}

		state_.coyoteTimerSec = std::max( 0.0f, state_.coyoteTimerSec - dtSec );
		state_.airborneTimeSec += dtSec;

		// 2. Air steering control (preserves dash-jump momentum when holding forward)
		const float rawLen = simd_length( intent.moveWorldXY );
		const float mag01 = ( rawLen <= 1e-6f )
								? 0.0f
								: ( ( intent.moveMagnitude01 > 0.0f )
										? movement_detail::clamp01( intent.moveMagnitude01 )
										: movement_detail::clamp01( rawLen ) );
		const V2 moveDirXY = ( rawLen > 1e-6f ) ? ( intent.moveWorldXY * ( 1.0f / rawLen ) ) : V2{ 0.0f, 0.0f };

		const V2 prevHorizVel{ state_.velocityCmS.x, state_.velocityCmS.y };
		V2 horizVel = prevHorizVel;
		const float airAccelCmS2 = cfg_.groundAccelCmS2 * cfg_.airControlFactor;
		if ( mag01 >= cfg_.minAnalogMoveThreshold ) {
			const float baseAirSpeed = body_.runSpeedCmS * mag01 * speedExertionScale;
			const float alongSpeed = std::min( body_.dashSpeedCmS, simd_dot( horizVel, moveDirXY ) );
			const float desiredSpeed = std::max( baseAirSpeed, alongSpeed );
			const V2 desiredVel = moveDirXY * desiredSpeed;
			const V2 dv = desiredVel - horizVel;
			const float dvLen = simd_length( dv );
			const float maxAirStep = airAccelCmS2 * dtSec;
			horizVel = ( dvLen <= maxAirStep ) ? desiredVel : ( horizVel + dv * ( maxAirStep / dvLen ) );
		}

		if ( intent.hasExplicitFacing ) {
			state_.yawRad = movement_detail::stepYawToward( state_.yawRad, intent.desiredFacingYawRad,
															cfg_.turnRateRadPerSec * dtSec );
		} else if ( mag01 >= cfg_.minAnalogMoveThreshold ) {
			const float targetYaw = std::atan2( moveDirXY.y, moveDirXY.x );
			state_.yawRad = movement_detail::stepYawToward(
				state_.yawRad, targetYaw, cfg_.turnRateRadPerSec * cfg_.airControlFactor * dtSec );
		}

		// 3. Variable jump-cut + apex hang-time gravity modulation
		if ( launchedByJump_ && !intent.jumpHeld && state_.velocityCmS.z > 0.0f ) {
			jumpCutActive_ = true;
		}
		if ( state_.velocityCmS.z <= 0.0f ) {
			launchedByJump_ = false;
			jumpCutActive_ = false;
		}

		float gravScale = 1.0f;
		if ( jumpCutActive_ && state_.velocityCmS.z > 0.0f ) {
			gravScale *= cfg_.jumpCutGravityMultiplier;
		} else if ( std::abs( state_.velocityCmS.z ) <= cfg_.apexSpeedThresholdCmS ) {
			gravScale *= cfg_.apexGravityScale;
		}

		const float effGravity = cfg_.gravityCmS2 * gravScale;
		const float vzPrev = state_.velocityCmS.z;
		const float vzNext = std::max( -cfg_.terminalFallSpeedCmS, vzPrev - effGravity * dtSec );
		float dz = 0.5f * ( vzPrev + vzNext ) * dtSec;
		state_.velocityCmS = V3{ horizVel.x, horizVel.y, vzNext };

		// 4. Steep-slope contact slide-off
		CharacterCapsule airCap = activeCapsule();
		const SupportProbeResult preProbe =
			probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
		if ( probeContactsSurface( preProbe ) && preProbe.hit.normal.z > 0.05f &&
			 preProbe.hit.normal.z < cosMaxSlope && state_.velocityCmS.z <= 5.0f ) {
			state_.onSteepSlope = true;
			state_.groundNormal = preProbe.hit.normal;
			state_.groundSlopeRad = std::acos( std::clamp( preProbe.hit.normal.z, -1.0f, 1.0f ) );
			state_.supportColliderId = preProbe.hit.colliderId;

			const V3 slopeN = preProbe.hit.normal;
			const V3 downSlope = movement_detail::steepestDescentDir( slopeN );
			// Cancel any horizontal push directed uphill into the steep slope so air control cannot stick.
			const float hLen = std::hypot( slopeN.x, slopeN.y );
			if ( hLen > 1e-4f ) {
				const V2 horizSlopeN{ slopeN.x / hLen, slopeN.y / hLen };
				const float horizIntoSlope = state_.velocityCmS.x * horizSlopeN.x + state_.velocityCmS.y * horizSlopeN.y;
				if ( horizIntoSlope < 0.0f ) {
					state_.velocityCmS.x -= horizIntoSlope * horizSlopeN.x;
					state_.velocityCmS.y -= horizIntoSlope * horizSlopeN.y;
				}
			}
			const float intoSlope = simd_dot( state_.velocityCmS, slopeN );
			if ( intoSlope < 0.0f ) {
				state_.velocityCmS -= intoSlope * slopeN;
			}
			if ( state_.velocityCmS.z > 0.0f ) {
				state_.velocityCmS.z = 0.0f;
			}
			state_.velocityCmS +=
				downSlope * ( cfg_.steepSlopeSlideAccelCmS2 * std::sin( state_.groundSlopeRad ) * dtSec );
			const float speedSq = simd_length_squared( state_.velocityCmS );
			if ( speedSq > cfg_.terminalFallSpeedCmS * cfg_.terminalFallSpeedCmS ) {
				state_.velocityCmS *= ( cfg_.terminalFallSpeedCmS / std::sqrt( speedSq ) );
			}
			dz = state_.velocityCmS.z * dtSec;
			if ( world.minDistanceToScene( airCap, input.collisionLayerMask ) <= 0.0f ) {
				const float sep = std::max( 0.05f, world.config().characterSkinWidthCm + 0.05f );
				CharacterCapsule nudged = airCap;
				nudged.centerCm += slopeN * sep;
				if ( world.minDistanceToScene( nudged, input.collisionLayerMask ) > 0.0f ) {
					airCap = nudged;
				}
			}
		} else {
			state_.onSteepSlope = false;
		}

		// 5. Sweep capsule & resolve landing / ceiling contact
		const float preImpactDownSpeed = std::max( 0.0f, -state_.velocityCmS.z );
		const V2 airDeltaXY =
			state_.onSteepSlope
				? V2{ state_.velocityCmS.x * dtSec, state_.velocityCmS.y * dtSec }
				: movement_detail::exactRampDeltaXY( prevHorizVel, horizVel, airAccelCmS2, dtSec );
		const V3 airDelta{ airDeltaXY.x, airDeltaXY.y, dz };
		const CharacterMoveResult moveRes = world.moveCharacterCapsule(
			airCap, airDelta, false, workspace_, input.collisionLayerMask );
		state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
			moveRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );

		if ( state_.velocityCmS.z > 0.0f && moveRes.collided && moveRes.achievedDeltaCm.z < airDelta.z * 0.5f ) {
			state_.velocityCmS.z = 0.0f;
			launchedByJump_ = false;
			jumpCutActive_ = false;
		}

		if ( moveRes.grounded && moveRes.groundNormal.z >= cosMaxSlope && state_.velocityCmS.z <= 1e-3f ) {
			state_.grounded = true;
			state_.onSteepSlope = false;
			state_.landedThisTick = true;
			state_.landingImpactSpeedCmS = preImpactDownSpeed;
			state_.hardLandedThisTick = ( preImpactDownSpeed >= cfg_.hardLandingSpeedCmS );
			state_.groundNormal = moveRes.groundNormal;
			state_.groundSlopeRad = std::acos( std::clamp( moveRes.groundNormal.z, -1.0f, 1.0f ) );
			state_.velocityCmS.z = 0.0f;
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.airborneTimeSec = 0.0f;
			launchedByJump_ = false;
			jumpCutActive_ = false;

			if ( state_.jumpBufferTimerSec > 0.0f ) {
				// Latch buffered jump across the landing tick boundary so a subsequent variable-dt
				// frame cannot decrement away an already-earned buffered jump before grounded takeoff.
				pendingBufferedJumpOnLand_ = true;
				state_.jumpBufferTimerSec = std::max( state_.jumpBufferTimerSec, dtSec * 1.25f );
			}

			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;

			const bool wantCrouch = intent.crouchHeld || crouchToggled_;
			if ( wantCrouch ) {
				state_.crouched = true;
				state_.currentHalfHeightCm = body_.crouchedHalfHeightCm;
				state_.mode = MovementMode::Crouched;
			} else if ( state_.crouched && !canStandUp( world, input.collisionLayerMask ) ) {
				state_.blockedUncrouch = true;
				state_.mode = MovementMode::Crouched;
			} else {
				state_.crouched = false;
				state_.currentHalfHeightCm = body_.standingHalfHeightCm;
				state_.mode = MovementMode::Grounded;
			}
		} else {
			if ( moveRes.collided ) {
				state_.velocityCmS.x = moveRes.achievedDeltaCm.x / dtSec;
				state_.velocityCmS.y = moveRes.achievedDeltaCm.y / dtSec;
			}
			const SupportProbeResult postProbe =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			if ( isTrueSteepSlopeUnderFeet( world, state_.feetPositionCm, state_.currentRadiusCm, cosMaxSlope,
											postProbe, input.collisionLayerMask ) ) {
				state_.onSteepSlope = true;
				state_.groundNormal = postProbe.hit.normal;
				state_.groundSlopeRad = std::acos( std::clamp( postProbe.hit.normal.z, -1.0f, 1.0f ) );
				state_.supportColliderId = postProbe.hit.colliderId;
			} else {
				state_.onSteepSlope = false;
				state_.supportColliderId = 0u;
			}
		}

		// 6. Mechanical power in air (takeoff impulse + landing absorption / light postural bracing)
		const float landingAbsorbW =
			state_.landedThisTick ? ( 0.25f * totalMassKg() * ( preImpactDownSpeed * 0.01f ) *
									  ( preImpactDownSpeed * 0.01f ) / 0.20f )
								  : 0.0f;
		state_.mechanicalPowerDemandW = std::max( 0.0f, jumpPowerW + landingAbsorbW + 15.0f * mag01 );
		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

	// Hanging step (holds ledge lip, shimmy left/right along wall tangent, pull-up to Mantling, drop).
	void stepHanging( const SceneQueryWorld& world, const CharacterMoveStepInput& input, float dtSec,
					  float speedExertionScale ) {
		const CharacterIntent& intent = input.intent;
		const V3 nWall = movement_detail::normalizeXYOr( state_.activeTraversal.wallNormal,
														 -movement_detail::forwardFromYaw( state_.yawRad ) );
		// Character faces into the wall (-nWall); right tangent is (-nWall) x +Z = (-nWall.y, nWall.x, 0).
		const V3 rightDir{ -nWall.y, nWall.x, 0.0f };
		state_.yawRad = std::atan2( -nWall.y, -nWall.x );
		state_.grounded = false;
		state_.onSteepSlope = false;
		state_.coyoteTimerSec = 0.0f;

		// 1. Release / drop to Airborne
		if ( intent.dropOrReleasePressed || intent.crouchHeld || intent.crouchTogglePressed ) {
			state_.mode = MovementMode::Airborne;
			state_.hangStyle = HangStyle::None;
			state_.velocityCmS = V3{ nWall.x * 35.0f, nWall.y * 35.0f, -20.0f };
			state_.airborneTimeSec = 0.0f;
			launchedByJump_ = false;
			jumpCutActive_ = false;
			state_.mechanicalPowerDemandW = 0.0f;
			updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
			return;
		}

		// 2. Pull-up transition to Mantling
		const bool requestPullUp =
			intent.jumpPressed || intent.traversalPressed || intent.climbVerticalAxis > 0.5f ||
			( input.requestedTraversal != nullptr &&
			  input.requestedTraversal->kind == TraversalOpportunityKind::Mantle );
		if ( requestPullUp && state_.activeTraversal.canPullUp ) {
			state_.activeTraversal.kind = TraversalOpportunityKind::Mantle;
			state_.activeTraversal.approachPosCm = state_.feetPositionCm;
			if ( simd_length_squared( state_.activeTraversal.landingPosCm - state_.activeTraversal.edgePointCm ) <
				 1.0f ) {
				state_.activeTraversal.landingPosCm =
					state_.activeTraversal.edgePointCm - nWall * ( body_.capsuleRadiusCm + 16.0f );
			}
			const float minApexZ =
				std::max( state_.activeTraversal.edgePointCm.z, state_.activeTraversal.landingPosCm.z ) + 12.0f;
			if ( state_.activeTraversal.clearanceApexCm.z < minApexZ ) {
				state_.activeTraversal.clearanceApexCm =
					V3{ state_.activeTraversal.edgePointCm.x, state_.activeTraversal.edgePointCm.y, minApexZ };
			}
			state_.activeTraversal.targetYawRad = state_.yawRad;
			traversalStartPosCm_ = state_.feetPositionCm;
			traversalStartYawRad_ = state_.yawRad;
			state_.traversalNormalizedTime = 0.0f;
			state_.traversalDurationSec = cfg_.hangPullUpDurationSec;
			state_.hangStyle = HangStyle::None;
			state_.mode = MovementMode::Mantling;
			stepVaultOrMantle( world, input, dtSec );
			return;
		}

		// 3. Lateral shimmy along ledge tangent with world edge & obstacle clamping
		float latAxis = 0.0f;
		if ( std::abs( intent.shimmyLateralAxis ) >= cfg_.minAnalogMoveThreshold ) {
			latAxis = std::clamp( intent.shimmyLateralAxis, -1.0f, 1.0f );
		} else if ( simd_length( intent.moveWorldXY ) >= cfg_.minAnalogMoveThreshold ) {
			const V3 mv3{ intent.moveWorldXY.x, intent.moveWorldXY.y, 0.0f };
			latAxis = std::clamp( simd_dot( mv3, rightDir ), -1.0f, 1.0f );
		}

		const bool allowedDir =
			( latAxis < 0.0f ) ? state_.activeTraversal.canShimmyLeft : state_.activeTraversal.canShimmyRight;
		float achievedLatCm = 0.0f;
		if ( std::abs( latAxis ) >= cfg_.minAnalogMoveThreshold && allowedDir ) {
			const float shimmySpeed = body_.shimmySpeedCmS * speedExertionScale;
			const V3 stepDelta = rightDir * ( latAxis * shimmySpeed * dtSec );
			const V3 nextEdge = state_.activeTraversal.edgePointCm + stepDelta;

			bool ledgeContinues = true;
			if ( world.colliderCount() > 0u ) {
				RayQuery ledgeRay{};
				ledgeRay.originCm = nextEdge - nWall * 8.0f + V3{ 0.0f, 0.0f, 20.0f };
				ledgeRay.dir = V3{ 0.0f, 0.0f, -1.0f };
				ledgeRay.maxDistCm = 40.0f;
				ledgeRay.layerMask = input.collisionLayerMask;
				const SceneQueryHit ledgeHit = world.raycastClosest( ledgeRay );
				ledgeContinues =
					ledgeHit.hit && ( std::abs( ledgeHit.pointCm.z - nextEdge.z ) <= 15.0f );
			}

			if ( ledgeContinues ) {
				const CharacterMoveResult shimmyRes = world.moveCharacterCapsule(
					activeCapsule(), stepDelta, false, workspace_, input.collisionLayerMask );
				achievedLatCm = simd_dot( shimmyRes.achievedDeltaCm, rightDir );
				if ( std::abs( achievedLatCm ) > 1e-4f ) {
					const V3 shift = rightDir * achievedLatCm;
					state_.activeTraversal.edgePointCm += shift;
					state_.activeTraversal.leftHandAnchorCm += shift;
					state_.activeTraversal.rightHandAnchorCm += shift;
					state_.activeTraversal.clearanceApexCm += shift;
					state_.activeTraversal.landingPosCm += shift;
				}
			}
		}

		state_.feetPositionCm = hangFeetForEdge( state_.activeTraversal.edgePointCm, nWall );
		state_.velocityCmS = rightDir * ( achievedLatCm / dtSec );

		// Re-probe braced vs free hang support below feet
		if ( world.colliderCount() > 0u ) {
			RayQuery wallRay{};
			wallRay.originCm = state_.feetPositionCm + V3{ 0.0f, 0.0f, 40.0f };
			wallRay.dir = -nWall;
			wallRay.maxDistCm = cfg_.hangWallOffsetCm + 24.0f;
			wallRay.layerMask = input.collisionLayerMask;
			const SceneQueryHit braceHit = world.raycastClosest( wallRay );
			state_.hangStyle = braceHit.hit ? HangStyle::Braced : HangStyle::Free;
		} else if ( state_.hangStyle == HangStyle::None ) {
			state_.hangStyle = HangStyle::Free;
		}

		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vShimmyMs = std::abs( achievedLatCm / dtSec ) * 0.01f;
		state_.mechanicalPowerDemandW = m * g * 0.22f + m * 2.2f * vShimmyMs;
		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

	// Climbing step (ladder up/down, smooth rung tracking, top/bottom dismount, quick-drop release).
	void stepClimbing( const SceneQueryWorld& world, const CharacterMoveStepInput& input, float dtSec,
					   float speedExertionScale ) {
		const CharacterIntent& intent = input.intent;
		const LadderDescriptor& lad = state_.activeLadder;
		const V3 nFace = movement_detail::normalizeXYOr( lad.faceNormal,
														 -movement_detail::forwardFromYaw( state_.yawRad ) );
		const float targetYaw = std::atan2( -nFace.y, -nFace.x );
		state_.yawRad =
			movement_detail::stepYawToward( state_.yawRad, targetYaw, cfg_.turnRateRadPerSec * dtSec );
		state_.grounded = false;
		state_.onSteepSlope = false;
		state_.coyoteTimerSec = 0.0f;

		// 1. Quick-drop release to Airborne
		if ( intent.dropOrReleasePressed ) {
			state_.mode = MovementMode::Airborne;
			state_.velocityCmS = V3{ nFace.x * 65.0f, nFace.y * 65.0f, -25.0f };
			state_.airborneTimeSec = 0.0f;
			launchedByJump_ = false;
			jumpCutActive_ = false;
			state_.mechanicalPowerDemandW = 0.0f;
			updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
			return;
		}

		const float zMin = lad.bottomCenterCm.z;
		const float zMax = std::max( zMin + 1.0f, lad.topCenterCm.z );
		const float ladderSpan = zMax - zMin;
		const float rungSpacing = std::max( 5.0f, lad.rungSpacingCm );
		const uint32_t totalRungs =
			( lad.rungCount > 0u )
				? lad.rungCount
				: std::max( 1u, static_cast<uint32_t>( std::round( ladderSpan / rungSpacing ) ) );

		// 2. Vertical climb axis (dedicated axis or stick projected onto ladder facing)
		float climbAxis = 0.0f;
		if ( std::abs( intent.climbVerticalAxis ) >= cfg_.minAnalogMoveThreshold ) {
			climbAxis = std::clamp( intent.climbVerticalAxis, -1.0f, 1.0f );
		} else if ( simd_length( intent.moveWorldXY ) >= cfg_.minAnalogMoveThreshold ) {
			const V3 mv3{ intent.moveWorldXY.x, intent.moveWorldXY.y, 0.0f };
			climbAxis = std::clamp( simd_dot( mv3, -nFace ), -1.0f, 1.0f );
		}

		const float climbSpeed = body_.climbSpeedCmS * speedExertionScale;
		const float dz = climbAxis * climbSpeed * dtSec;
		const V3 prevFeetPos = state_.feetPositionCm;

		state_.ladderHeightCm += dz;

		// 3. Top dismount onto top landing deck
		if ( climbAxis > 0.0f && state_.ladderHeightCm >= ladderSpan ) {
			V3 topLanding = lad.topCenterCm - nFace * cfg_.ladderDismountTopOffsetCm;
			if ( world.colliderCount() > 0u ) {
				RayQuery topRay{};
				topRay.originCm = topLanding + V3{ 0.0f, 0.0f, 40.0f };
				topRay.dir = V3{ 0.0f, 0.0f, -1.0f };
				topRay.maxDistCm = 80.0f;
				topRay.layerMask = input.collisionLayerMask;
				const SceneQueryHit topHit = world.raycastClosest( topRay );
				if ( topHit.hit ) {
					topLanding.z = topHit.pointCm.z;
				}
			}
			state_.ladderHeightCm = ladderSpan;
			state_.activeTraversal.ladderRungIndex = totalRungs;
			state_.activeTraversal.ladderRungZCm = zMax;
			state_.feetPositionCm = topLanding;

			CharacterCapsule landCap = activeCapsule();
			landCap.centerCm = movement_detail::capsuleCenterFromFeet(
				topLanding + V3{ 0.0f, 0.0f, 2.0f }, state_.currentRadiusCm, state_.currentHalfHeightCm );
			const CharacterMoveResult settleRes = world.moveCharacterCapsule(
				landCap, V3{ 0.0f, 0.0f, -6.0f }, true, workspace_, input.collisionLayerMask );
			if ( settleRes.grounded ) {
				state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
					settleRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
				state_.groundNormal = settleRes.groundNormal;
				state_.groundSlopeRad = std::acos( std::clamp( settleRes.groundNormal.z, -1.0f, 1.0f ) );
			} else {
				state_.groundNormal = V3{ 0.0f, 0.0f, 1.0f };
				state_.groundSlopeRad = 0.0f;
			}
			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;
			state_.grounded = true;
			state_.mode = MovementMode::Grounded;
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.velocityCmS = V3{ -nFace.x * ( body_.walkSpeedCmS * 0.5f ),
									 -nFace.y * ( body_.walkSpeedCmS * 0.5f ), 0.0f };
			state_.mechanicalPowerDemandW = totalMassKg() * gravityMps2() * ( climbSpeed * 0.01f );
			updateBlendSpaceAndGait( GaitKind::Walk, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
			return;
		}

		// 4. Bottom dismount onto ground
		if ( climbAxis < 0.0f && state_.ladderHeightCm <= 2.0f ) {
			state_.ladderHeightCm = 0.0f;
			state_.activeTraversal.ladderRungIndex = 0u;
			state_.activeTraversal.ladderRungZCm = zMin;
			const V3 bottomExit = lad.bottomCenterCm + nFace * lad.standOffsetCm;
			state_.feetPositionCm = bottomExit;

			CharacterCapsule landCap = activeCapsule();
			landCap.centerCm = movement_detail::capsuleCenterFromFeet(
				bottomExit + V3{ 0.0f, 0.0f, 2.0f }, state_.currentRadiusCm, state_.currentHalfHeightCm );
			const CharacterMoveResult settleRes = world.moveCharacterCapsule(
				landCap, V3{ 0.0f, 0.0f, -10.0f }, true, workspace_, input.collisionLayerMask );
			if ( settleRes.grounded ) {
				state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
					settleRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
				state_.groundNormal = settleRes.groundNormal;
				state_.groundSlopeRad = std::acos( std::clamp( settleRes.groundNormal.z, -1.0f, 1.0f ) );
			}
			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;
			state_.grounded = true;
			state_.mode = MovementMode::Grounded;
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.velocityCmS = {};
			state_.mechanicalPowerDemandW = totalMassKg() * gravityMps2() * 0.2f;
			updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
			return;
		}

		// 5. Continuous rung tracking & smooth XY snap onto ladder standOffset
		state_.ladderHeightCm = std::clamp( state_.ladderHeightCm, 0.0f, ladderSpan );
		const uint32_t rungIdx =
			std::min( totalRungs, static_cast<uint32_t>( std::round( state_.ladderHeightCm / rungSpacing ) ) );
		state_.activeTraversal.ladderRungIndex = rungIdx;
		state_.activeTraversal.ladderRungZCm = zMin + static_cast<float>( rungIdx ) * rungSpacing;

		const float frac = movement_detail::clamp01( state_.ladderHeightCm / ladderSpan );
		const V3 spinePos = lad.bottomCenterCm + ( lad.topCenterCm - lad.bottomCenterCm ) * frac;
		const V3 targetPos{ spinePos.x + nFace.x * lad.standOffsetCm, spinePos.y + nFace.y * lad.standOffsetCm,
							zMin + state_.ladderHeightCm };
		const V2 xyDiff{ targetPos.x - prevFeetPos.x, targetPos.y - prevFeetPos.y };
		const float xyDist = simd_length( xyDiff );
		const float maxSnap = cfg_.ladderSnapSpeedCmS * dtSec;
		const V2 nextXY = ( xyDist <= maxSnap || xyDist <= 1e-6f )
							  ? V2{ targetPos.x, targetPos.y }
							  : ( V2{ prevFeetPos.x, prevFeetPos.y } + xyDiff * ( maxSnap / xyDist ) );
		state_.feetPositionCm = V3{ nextXY.x, nextXY.y, targetPos.z };
		state_.velocityCmS = ( state_.feetPositionCm - prevFeetPos ) / dtSec;

		// 6. Physically grounded climbing power (gravitational lift + isometric grip / eccentric descent)
		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vzMs = state_.velocityCmS.z * 0.01f;
		const float pUp = ( vzMs > 0.0f ) ? ( m * g * vzMs ) : ( m * g * 0.25f * std::abs( vzMs ) );
		state_.mechanicalPowerDemandW = std::max( 0.0f, m * g * 0.18f + pUp );
		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

	// Vaulting & Mantling step (smooth monotonic anchor arc -> collision-safe landing -> Grounded).
	void stepVaultOrMantle( const SceneQueryWorld& world, const CharacterMoveStepInput& input, float dtSec ) {
		const bool isVault = ( state_.mode == MovementMode::Vaulting );
		const float dur = std::max( 0.05f, state_.traversalDurationSec );
		const float nextT = std::min( 1.0f, state_.traversalNormalizedTime + dtSec / dur );
		const float smooth = nextT * nextT * ( 3.0f - 2.0f * nextT );
		// Vaults keep livelier mid-entry/exit speed; mantles ease softly at both ends.
		const float u = isVault ? ( 0.45f * nextT + 0.55f * smooth ) : smooth;

		const V3 prevPos = state_.feetPositionCm;
		const V3 arcPos = movement_detail::evalQuadraticAnchorArc(
			traversalStartPosCm_, state_.activeTraversal.clearanceApexCm, state_.activeTraversal.landingPosCm, u );

		state_.feetPositionCm = arcPos;
		state_.velocityCmS = ( arcPos - prevPos ) / dtSec;
		const float yawSpan = movement_detail::wrapAnglePi( state_.activeTraversal.targetYawRad -
															traversalStartYawRad_ );
		state_.yawRad = movement_detail::wrapAnglePi( traversalStartYawRad_ + yawSpan * u );
		state_.traversalNormalizedTime = nextT;
		state_.grounded = false;
		state_.onSteepSlope = false;

		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vHorizMs = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ) * 0.01f;
		const float vUpMs = std::max( 0.0f, state_.velocityCmS.z * 0.01f );
		state_.mechanicalPowerDemandW = std::max( 0.0f, m * g * vUpMs + m * ( 1.8f * vHorizMs + 0.35f * g ) );

		if ( nextT >= 1.0f - 1e-6f ) {
			V3 finalFeet = state_.activeTraversal.landingPosCm;
			bool requireCrouch = false;
			if ( !hasStandingClearanceAt( world, finalFeet, body_.crouchedHalfHeightCm,
										  input.collisionLayerMask ) ) {
				requireCrouch = true;
			}
			state_.crouched = requireCrouch;
			state_.currentHalfHeightCm =
				requireCrouch ? body_.crouchedHalfHeightCm : body_.standingHalfHeightCm;

			// Collision-safe final settlement onto landing surface
			CharacterCapsule landCap = activeCapsule();
			landCap.centerCm = movement_detail::capsuleCenterFromFeet(
				finalFeet + V3{ 0.0f, 0.0f, 2.0f }, state_.currentRadiusCm, state_.currentHalfHeightCm );
			if ( world.minDistanceToScene( landCap, input.collisionLayerMask ) < 0.0f ) {
				landCap.centerCm.z += 8.0f;
			}
			const CharacterMoveResult settleRes = world.moveCharacterCapsule(
				landCap, V3{ 0.0f, 0.0f, -12.0f }, true, workspace_, input.collisionLayerMask );
			if ( settleRes.grounded ) {
				state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
					settleRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
				state_.groundNormal = settleRes.groundNormal;
				state_.groundSlopeRad = std::acos( std::clamp( settleRes.groundNormal.z, -1.0f, 1.0f ) );
			} else {
				state_.feetPositionCm = finalFeet;
				state_.groundNormal = movement_detail::normalize3DOr( state_.activeTraversal.landingNormal,
																	  V3{ 0.0f, 0.0f, 1.0f } );
				state_.groundSlopeRad = std::acos( std::clamp( state_.groundNormal.z, -1.0f, 1.0f ) );
			}

			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;
			state_.grounded = true;
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.airborneTimeSec = 0.0f;
			state_.mode = state_.crouched ? MovementMode::Crouched : MovementMode::Grounded;

			if ( isVault ) {
				const V3 vaultDir = movement_detail::normalizeXYOr(
					state_.activeTraversal.landingPosCm - traversalStartPosCm_,
					movement_detail::forwardFromYaw( state_.yawRad ) );
				const float exitSpeed = std::max( body_.jogSpeedCmS, vaultEntrySpeedCmS_ * 0.90f );
				state_.velocityCmS = V3{ vaultDir.x * exitSpeed, vaultDir.y * exitSpeed, 0.0f };
			} else {
				const float hasInput =
					( simd_length( input.intent.moveWorldXY ) >= cfg_.minAnalogMoveThreshold ) ? 1.0f : 0.0f;
				const V3 fwd = movement_detail::forwardFromYaw( state_.yawRad );
				state_.velocityCmS = fwd * ( body_.walkSpeedCmS * 0.35f * hasInput );
			}
		}

		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

	// Dodging step (smooth cubic ease-out burst swept through SceneQueryWorld to prevent tunneling).
	void stepDodging( const SceneQueryWorld& world, const CharacterMoveStepInput& input, float dtSec ) {
		const float dur = std::max( 0.05f, state_.dodgeDurationSec );
		const float cosMaxSlope = cosMaxWalkableSlope();

		applyMovingPlatformCarry( world, input.platform, input.collisionLayerMask );

		dodgeElapsedSec_ += dtSec;
		const float u = movement_detail::clamp01( dodgeElapsedSec_ / dur );
		const float inv = 1.0f - u;
		const float progress = 1.0f - inv * inv * inv; // Smooth cubic ease-out
		const float deltaProgress = std::max( 0.0f, progress - state_.dodgePrevProgress );
		state_.dodgePrevProgress = progress;

		V3 reqDelta = state_.dodgeDirXY * ( deltaProgress * state_.dodgeDistanceCm );
		if ( !state_.grounded ) {
			state_.velocityCmS.z = std::max( -cfg_.terminalFallSpeedCmS,
											 state_.velocityCmS.z - cfg_.gravityCmS2 * dtSec );
			reqDelta.z = state_.velocityCmS.z * dtSec;
		}

		const CharacterCapsule dodgeCap =
			ensureCapsuleSeparated( world, activeCapsule(), input.collisionLayerMask );
		const CharacterMoveResult moveRes = world.moveCharacterCapsule(
			dodgeCap, reqDelta, state_.grounded, workspace_, input.collisionLayerMask );
		state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
			moveRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
		state_.steppedUp = moveRes.steppedUp;
		state_.snappedDown = moveRes.snappedDown;
		state_.stepHeightCm = moveRes.stepHeightCm;

		const bool nowGrounded = moveRes.grounded && ( moveRes.groundNormal.z >= cosMaxSlope );
		state_.grounded = nowGrounded;
		if ( nowGrounded ) {
			state_.groundNormal = moveRes.groundNormal;
			state_.groundSlopeRad = std::acos( std::clamp( moveRes.groundNormal.z, -1.0f, 1.0f ) );
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.airborneTimeSec = 0.0f;
			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;
			state_.velocityCmS = V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec, 0.0f };
		} else {
			state_.supportColliderId = 0u;
			state_.velocityCmS = V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec,
									 state_.velocityCmS.z };
		}

		if ( input.intent.hasExplicitFacing && state_.activeDodge != DodgeKind::Roll ) {
			state_.yawRad = movement_detail::stepYawToward( state_.yawRad, input.intent.desiredFacingYawRad,
															cfg_.turnRateRadPerSec * dtSec );
		}

		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vHorizMs = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ) * 0.01f;
		state_.mechanicalPowerDemandW = std::max( 0.0f, m * ( 2.6f * vHorizMs + 0.5f * g ) );

		if ( u >= 1.0f - 1e-6f ) {
			state_.activeDodge = DodgeKind::None;
			if ( state_.grounded ) {
				const bool wantCrouch = input.intent.crouchHeld || crouchToggled_;
				if ( wantCrouch ) {
					state_.crouched = true;
					state_.currentHalfHeightCm = body_.crouchedHalfHeightCm;
					state_.mode = MovementMode::Crouched;
				} else if ( state_.crouched && !canStandUp( world, input.collisionLayerMask ) ) {
					state_.blockedUncrouch = true;
					state_.mode = MovementMode::Crouched;
				} else {
					state_.crouched = false;
					state_.currentHalfHeightCm = body_.standingHalfHeightCm;
					state_.mode = MovementMode::Grounded;
				}
			} else {
				state_.mode = MovementMode::Airborne;
			}
		}

		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

	// RootMotionLocked step (combat lunges, cuts, sweeps, stabs, parries swept through collision).
	void stepRootMotionLocked( const SceneQueryWorld& world, const CharacterMoveStepInput& input,
							   float dtSec ) {
		const float cosMaxSlope = cosMaxWalkableSlope();
		const float prevFeetZ = state_.feetPositionCm.z;

		applyMovingPlatformCarry( world, input.platform, input.collisionLayerMask );

		const float tAuth = ( input.rootMotion.translationAuthority01 > 0.0f )
								? movement_detail::clamp01( input.rootMotion.translationAuthority01 )
								: 1.0f;
		const float rAuth = ( input.rootMotion.rotationAuthority01 > 0.0f )
								? movement_detail::clamp01( input.rootMotion.rotationAuthority01 )
								: 1.0f;

		state_.yawRad = movement_detail::wrapAnglePi( state_.yawRad + input.rootMotion.deltaYawRad * rAuth );

		V3 reqDelta = input.rootMotion.deltaWorldCm * tAuth;
		if ( !input.rootMotion.ignoreGravity ) {
			if ( !state_.grounded ) {
				state_.velocityCmS.z = std::max( -cfg_.terminalFallSpeedCmS,
												 state_.velocityCmS.z - cfg_.gravityCmS2 * dtSec );
				reqDelta.z += state_.velocityCmS.z * dtSec;
			} else {
				state_.velocityCmS.z = 0.0f;
			}
		} else {
			state_.velocityCmS.z = 0.0f;
		}

		const bool snapToGround = state_.grounded && !input.rootMotion.ignoreGravity && reqDelta.z <= 1e-4f;
		const CharacterCapsule rmCap =
			ensureCapsuleSeparated( world, activeCapsule(), input.collisionLayerMask );
		const CharacterMoveResult moveRes = world.moveCharacterCapsule(
			rmCap, reqDelta, snapToGround, workspace_, input.collisionLayerMask );
		state_.feetPositionCm = movement_detail::feetFromCapsuleCenter(
			moveRes.finalCenterCm, state_.currentRadiusCm, state_.currentHalfHeightCm );
		state_.steppedUp = moveRes.steppedUp;
		state_.snappedDown = moveRes.snappedDown;
		state_.stepHeightCm = moveRes.stepHeightCm;

		const bool nowGrounded =
			!input.rootMotion.ignoreGravity && moveRes.grounded && ( moveRes.groundNormal.z >= cosMaxSlope );
		state_.grounded = nowGrounded;
		if ( nowGrounded ) {
			state_.groundNormal = moveRes.groundNormal;
			state_.groundSlopeRad = std::acos( std::clamp( moveRes.groundNormal.z, -1.0f, 1.0f ) );
			state_.coyoteTimerSec = cfg_.coyoteTimeSec;
			state_.airborneTimeSec = 0.0f;
			const SupportProbeResult sup =
				probeSupportBelow( world, state_.feetPositionCm, state_.currentRadiusCm, input.collisionLayerMask );
			state_.supportColliderId = sup.hit.hit ? sup.hit.colliderId : 0u;
			state_.velocityCmS = V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec, 0.0f };
		} else {
			state_.supportColliderId = 0u;
			state_.velocityCmS = V3{ moveRes.achievedDeltaCm.x / dtSec, moveRes.achievedDeltaCm.y / dtSec,
									 input.rootMotion.ignoreGravity ? ( moveRes.achievedDeltaCm.z / dtSec )
																	: state_.velocityCmS.z };
		}

		const float m = totalMassKg();
		const float g = gravityMps2();
		const float vHorizMs = std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ) * 0.01f;
		const float vUpMs = std::max( 0.0f, ( state_.feetPositionCm.z - prevFeetZ ) / dtSec ) * 0.01f;
		state_.mechanicalPowerDemandW = std::max( 0.0f, m * ( 1.5f * vHorizMs + g * vUpMs ) );

		updateBlendSpaceAndGait( GaitKind::Idle, body_.jogSpeedCmS, body_.runSpeedCmS, body_.dashSpeedCmS );
	}

public:
	CharacterMovementController() {
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm = body_.standingHalfHeightCm;
		workspace_.activePlanes.reserve( 32u );
		workspace_.candidateIndices.reserve( 256u );
	}

	explicit CharacterMovementController( const CharacterMovementControllerConfig& cfg,
										  const CharacterBodySpec& body = {} )
		: cfg_( cfg ), body_( body ) {
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm = body_.standingHalfHeightCm;
		workspace_.activePlanes.reserve( 32u );
		workspace_.candidateIndices.reserve( 256u );
	}

	void configure( const CharacterMovementControllerConfig& cfg ) noexcept { cfg_ = cfg; }

	void setBodySpec( const CharacterBodySpec& body ) noexcept {
		body_ = body;
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm =
			state_.crouched ? body_.crouchedHalfHeightCm : body_.standingHalfHeightCm;
	}

	void reserveWorkspace( const ScrewCcdAndSceneQueriesConfig& physCfg ) { workspace_.reserve( physCfg ); }

	void reset( V3 feetPosCm, float yawRad = 0.0f, bool grounded = true ) noexcept {
		state_ = CharacterMovementState{};
		state_.feetPositionCm = feetPosCm;
		state_.yawRad = movement_detail::wrapAnglePi( yawRad );
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm = body_.standingHalfHeightCm;
		state_.grounded = grounded;
		state_.mode = grounded ? MovementMode::Grounded : MovementMode::Airborne;
		state_.coyoteTimerSec = grounded ? cfg_.coyoteTimeSec : 0.0f;
		crouchToggled_ = false;
		launchedByJump_ = false;
		jumpCutActive_ = false;
		pendingBufferedJumpOnLand_ = false;
		traversalStartPosCm_ = feetPosCm;
		traversalStartYawRad_ = state_.yawRad;
		vaultEntrySpeedCmS_ = 0.0f;
		dodgeElapsedSec_ = 0.0f;
	}

	[[nodiscard]] const CharacterMovementControllerConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const CharacterBodySpec& bodySpec() const noexcept { return body_; }
	[[nodiscard]] const CharacterMovementState& state() const noexcept { return state_; }

	[[nodiscard]] CharacterCapsule activeCapsule() const noexcept {
		CharacterCapsule cap{};
		cap.radiusCm = state_.currentRadiusCm;
		cap.halfHeightCm = state_.currentHalfHeightCm;
		cap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
		cap.centerCm = movement_detail::capsuleCenterFromFeet( state_.feetPositionCm, state_.currentRadiusCm,
															   state_.currentHalfHeightCm );
		return cap;
	}

	[[nodiscard]] bool canStandUp( const SceneQueryWorld& world, uint32_t layerMask = ~0u ) const noexcept {
		if ( !state_.crouched ) {
			return true;
		}
		return hasStandingClearanceAt( world, state_.feetPositionCm, state_.currentHalfHeightCm, layerMask );
	}

	bool beginTraversal( const TraversalOpportunity& opp, const LadderDescriptor* ladder = nullptr ) noexcept {
		if ( state_.mode == MovementMode::RagdollRecovery || opp.kind == TraversalOpportunityKind::None ||
			 opp.kind == TraversalOpportunityKind::DropOff ) {
			return false;
		}

		state_.activeTraversal = opp;
		state_.activeDodge = DodgeKind::None;
		state_.grounded = false;
		state_.onSteepSlope = false;
		state_.coyoteTimerSec = 0.0f;
		state_.jumpBufferTimerSec = 0.0f;
		launchedByJump_ = false;
		jumpCutActive_ = false;
		crouchToggled_ = false;
		state_.crouched = false;
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm = body_.standingHalfHeightCm;

		switch ( opp.kind ) {
			case TraversalOpportunityKind::Vault:
			case TraversalOpportunityKind::Mantle: {
				const bool isVault = ( opp.kind == TraversalOpportunityKind::Vault );
				traversalStartPosCm_ = state_.feetPositionCm;
				traversalStartYawRad_ = state_.yawRad;
				vaultEntrySpeedCmS_ =
					std::clamp( std::hypot( state_.velocityCmS.x, state_.velocityCmS.y ), body_.jogSpeedCmS,
								body_.dashSpeedCmS );
				if ( simd_length_squared( state_.activeTraversal.clearanceApexCm ) <= 1e-6f &&
					 simd_length_squared( state_.activeTraversal.landingPosCm - traversalStartPosCm_ ) > 1.0f ) {
					V3 apex = 0.5f * ( traversalStartPosCm_ + state_.activeTraversal.landingPosCm );
					apex.z = std::max( state_.activeTraversal.edgePointCm.z,
									   std::max( traversalStartPosCm_.z, state_.activeTraversal.landingPosCm.z ) ) +
							 18.0f;
					state_.activeTraversal.clearanceApexCm = apex;
				}
				state_.traversalNormalizedTime = 0.0f;
				state_.traversalDurationSec =
					isVault ? cfg_.vaultDefaultDurationSec : cfg_.mantleDefaultDurationSec;
				state_.hangStyle = HangStyle::None;
				state_.mode = isVault ? MovementMode::Vaulting : MovementMode::Mantling;
				state_.modeElapsedSec = 0.0f;
				return true;
			}
			case TraversalOpportunityKind::LedgeCatch:
			case TraversalOpportunityKind::LedgeDropToHang: {
				const V3 nWall = movement_detail::normalizeXYOr(
					opp.wallNormal, -movement_detail::forwardFromYaw( state_.yawRad ) );
				state_.activeTraversal.wallNormal = nWall;
				state_.yawRad = std::atan2( -nWall.y, -nWall.x );
				state_.feetPositionCm = hangFeetForEdge( opp.edgePointCm, nWall );
				state_.velocityCmS = {};
				state_.hangStyle = ( opp.hangStyle != HangStyle::None ) ? opp.hangStyle : HangStyle::Free;
				state_.traversalNormalizedTime = 0.0f;
				state_.traversalDurationSec = 0.0f;
				state_.mode = MovementMode::Hanging;
				state_.modeElapsedSec = 0.0f;
				return true;
			}
			case TraversalOpportunityKind::LadderMountBottom:
			case TraversalOpportunityKind::LadderMountTop:
			case TraversalOpportunityKind::LadderAirCatch: {
				if ( ladder != nullptr ) {
					state_.activeLadder = *ladder;
				} else {
					LadderDescriptor synth{};
					synth.ladderId = opp.surfaceId;
					synth.faceNormal = movement_detail::normalizeXYOr(
						opp.wallNormal, -movement_detail::forwardFromYaw( state_.yawRad ) );
					synth.bottomCenterCm = V3{ opp.edgePointCm.x, opp.edgePointCm.y,
											   std::min( state_.feetPositionCm.z, opp.edgePointCm.z ) };
					synth.topCenterCm = V3{ opp.edgePointCm.x, opp.edgePointCm.y,
											std::max( opp.edgePointCm.z, opp.landingPosCm.z ) };
					synth.standOffsetCm = cfg_.hangWallOffsetCm + 6.0f;
					state_.activeLadder = synth;
				}
				const float zMin = state_.activeLadder.bottomCenterCm.z;
				const float zMax = std::max( zMin + 1.0f, state_.activeLadder.topCenterCm.z );
				const float span = zMax - zMin;
				if ( opp.kind == TraversalOpportunityKind::LadderMountTop ) {
					state_.ladderHeightCm = std::max( 0.0f, span - std::min( 20.0f, 0.25f * span ) );
				} else {
					state_.ladderHeightCm = std::clamp( state_.feetPositionCm.z - zMin, 0.0f, span );
				}
				state_.velocityCmS = {};
				state_.hangStyle = HangStyle::None;
				state_.mode = MovementMode::Climbing;
				state_.modeElapsedSec = 0.0f;
				return true;
			}
			case TraversalOpportunityKind::None:
			case TraversalOpportunityKind::DropOff:
				return false;
		}
		return false;
	}

	bool beginDodge( DodgeKind kind, V2 worldDirXY ) noexcept {
		if ( kind == DodgeKind::None ) {
			return false;
		}
		if ( state_.mode == MovementMode::RagdollRecovery || state_.mode == MovementMode::Vaulting ||
			 state_.mode == MovementMode::Mantling || state_.mode == MovementMode::Hanging ||
			 state_.mode == MovementMode::Climbing ) {
			return false;
		}

		V3 fallbackDir = movement_detail::forwardFromYaw( state_.yawRad );
		float distCm = body_.rollDistanceCm;
		float durSec = body_.rollDurationSec;
		switch ( kind ) {
			case DodgeKind::None:
				return false;
			case DodgeKind::Roll:
				fallbackDir = movement_detail::forwardFromYaw( state_.yawRad );
				distCm = body_.rollDistanceCm;
				durSec = body_.rollDurationSec;
				break;
			case DodgeKind::SidestepLeft:
				fallbackDir = movement_detail::leftFromYaw( state_.yawRad );
				distCm = body_.sidestepDistanceCm;
				durSec = body_.sidestepDurationSec;
				break;
			case DodgeKind::SidestepRight:
				fallbackDir = movement_detail::rightFromYaw( state_.yawRad );
				distCm = body_.sidestepDistanceCm;
				durSec = body_.sidestepDurationSec;
				break;
			case DodgeKind::Backstep:
				fallbackDir = -movement_detail::forwardFromYaw( state_.yawRad );
				distCm = body_.backstepDistanceCm;
				durSec = body_.backstepDurationSec;
				break;
		}

		const V2 dir2 = movement_detail::normalize2DOr( worldDirXY, V2{ fallbackDir.x, fallbackDir.y } );
		state_.mode = MovementMode::Dodging;
		state_.activeDodge = kind;
		state_.dodgeDirXY = V3{ dir2.x, dir2.y, 0.0f };
		state_.dodgeDistanceCm = std::max( 1.0f, distCm );
		state_.dodgeDurationSec = std::max( 0.05f, durSec );
		state_.dodgePrevProgress = 0.0f;
		state_.modeElapsedSec = 0.0f;
		dodgeElapsedSec_ = 0.0f;
		launchedByJump_ = false;
		jumpCutActive_ = false;
		if ( kind == DodgeKind::Roll ) {
			state_.yawRad = std::atan2( dir2.y, dir2.x );
		}
		return true;
	}

	void enterRagdollRecovery() noexcept {
		state_.mode = MovementMode::RagdollRecovery;
		state_.velocityCmS = {};
		state_.angularVelocityRadS = 0.0f;
		state_.activeDodge = DodgeKind::None;
		state_.hangStyle = HangStyle::None;
		state_.coyoteTimerSec = 0.0f;
		state_.jumpBufferTimerSec = 0.0f;
		state_.mechanicalPowerDemandW = 0.0f;
		state_.modeElapsedSec = 0.0f;
		launchedByJump_ = false;
		jumpCutActive_ = false;
	}

	void exitRagdollRecovery( V3 feetPosCm, float yawRad ) noexcept {
		state_.feetPositionCm = feetPosCm;
		state_.yawRad = movement_detail::wrapAnglePi( yawRad );
		state_.velocityCmS = {};
		state_.angularVelocityRadS = 0.0f;
		state_.crouched = false;
		crouchToggled_ = false;
		state_.currentRadiusCm = body_.capsuleRadiusCm;
		state_.currentHalfHeightCm = body_.standingHalfHeightCm;
		state_.grounded = true;
		state_.onSteepSlope = false;
		state_.activeDodge = DodgeKind::None;
		state_.hangStyle = HangStyle::None;
		state_.coyoteTimerSec = cfg_.coyoteTimeSec;
		state_.airborneTimeSec = 0.0f;
		state_.mode = MovementMode::Grounded;
		state_.modeElapsedSec = 0.0f;
	}

	const CharacterMovementState& step( const SceneQueryWorld& world, const CharacterMoveStepInput& input,
										float dtSec ) {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return state_;
		}

		// Reset single-tick event pulses
		state_.steppedUp = false;
		state_.snappedDown = false;
		state_.blockedUncrouch = false;
		state_.landedThisTick = false;
		state_.hardLandedThisTick = false;
		state_.jumpLaunchedThisTick = false;
		state_.pivotTurnTriggered = false;
		state_.stepHeightCm = 0.0f;
		state_.landingImpactSpeedCmS = 0.0f;
		state_.mechanicalPowerDemandW = 0.0f;

		const MovementMode prevMode = state_.mode;
		const float prevYawRad = state_.yawRad;

		// Hold ragdoll recovery untouched until exitRagdollRecovery() is explicitly called
		if ( state_.mode == MovementMode::RagdollRecovery ) {
			state_.velocityCmS = {};
			state_.angularVelocityRadS = 0.0f;
			state_.localSpeedRatio01 = 0.0f;
			state_.localMoveAngleRad = 0.0f;
			state_.modeElapsedSec += dtSec;
			return state_;
		}

		// Gentle fatigue scaling from PhysiologyExertionSystem (never blocks basic locomotion)
		const float cap01 = movement_detail::clamp01( input.exertionCapacity01 );
		const float speedExertionScale =
			cfg_.exertionSpeedFloorScale + ( 1.0f - cfg_.exertionSpeedFloorScale ) * cap01;
		const float jumpExertionScale =
			cfg_.exertionJumpFloorScale + ( 1.0f - cfg_.exertionJumpFloorScale ) * cap01;

		// Update jump buffer timer
		if ( input.intent.jumpPressed ) {
			state_.jumpBufferTimerSec = cfg_.jumpBufferSec;
		} else {
			state_.jumpBufferTimerSec = std::max( 0.0f, state_.jumpBufferTimerSec - dtSec );
		}

		// Enter or exit RootMotionLocked around combat actions
		if ( state_.mode == MovementMode::RootMotionLocked && !input.allowRootMotionLock ) {
			state_.mode = state_.grounded ? ( state_.crouched ? MovementMode::Crouched : MovementMode::Grounded )
										  : MovementMode::Airborne;
		} else if ( input.allowRootMotionLock &&
					( state_.mode == MovementMode::Grounded || state_.mode == MovementMode::Crouched ||
					  state_.mode == MovementMode::Airborne || state_.mode == MovementMode::Dodging ) ) {
			state_.activeDodge = DodgeKind::None;
			state_.mode = MovementMode::RootMotionLocked;
		}

		// Handle requested traversal / mid-air catch / dodge transitions from free locomotion modes
		if ( state_.mode == MovementMode::Grounded || state_.mode == MovementMode::Crouched ||
			 state_.mode == MovementMode::Airborne ) {
			if ( !tryConsumeTraversalRequest( input ) ) {
				if ( state_.mode == MovementMode::Grounded || state_.mode == MovementMode::Crouched ) {
					(void)tryConsumeDodgeRequest( input.intent );
				}
			}
		}

		// Dispatch active MovementMode
		switch ( state_.mode ) {
			case MovementMode::Grounded:
			case MovementMode::Crouched:
				stepGroundedOrCrouched( world, input, dtSec, speedExertionScale, jumpExertionScale );
				break;
			case MovementMode::Airborne:
				stepAirborne( world, input, dtSec, speedExertionScale, jumpExertionScale );
				break;
			case MovementMode::Hanging:
				stepHanging( world, input, dtSec, speedExertionScale );
				break;
			case MovementMode::Climbing:
				stepClimbing( world, input, dtSec, speedExertionScale );
				break;
			case MovementMode::Vaulting:
			case MovementMode::Mantling:
				stepVaultOrMantle( world, input, dtSec );
				break;
			case MovementMode::Dodging:
				stepDodging( world, input, dtSec );
				break;
			case MovementMode::RootMotionLocked:
				stepRootMotionLocked( world, input, dtSec );
				break;
			case MovementMode::RagdollRecovery:
				break;
		}

		state_.angularVelocityRadS = movement_detail::wrapAnglePi( state_.yawRad - prevYawRad ) / dtSec;
		if ( state_.mode == prevMode ) {
			state_.modeElapsedSec += dtSec;
		} else {
			state_.modeElapsedSec = 0.0f;
		}
		return state_;
	}
};

} // namespace engine::character
