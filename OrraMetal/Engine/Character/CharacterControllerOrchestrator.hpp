#pragma once

// ============================================================================
// OrraMetal Engine-Generic Character Controller Orchestrator
//
// ONE deep-module, zero-boilerplate, fixed-order Player & NPC Character Control
// Orchestrator unifying all Engine locomotion, traversal, kinetic parkour,
// combat timeline, animation graph, motion warping, terrain IK, powered-rig,
// balance, facial rig, controller haptics, and single-exertion systems.
//
// Zero-allocation (steady-state), lock-free, pure C++20.
// Strictly engine-generic: zero game-specific assets, characters, or constants.
// Coordinate convention: right-handed Z-up (+Z up, +X forward at yaw=0,
// centimetres, radians, seconds, kilograms, Watts).
//
// Fixed 6-Stage Deterministic Tick Order:
//   Stage 1: Intent Normalization, Agency & Rigid Platform Sampling
//   Stage 2: Attention, FCS Hard-Lock, Freeflow Soft-Lock, Threat Presence &
//            Calm-Rest Beat Scheduling
//   Stage 3: Traversal Detection, Per-Limb Exertion Gating, Posture/Poise &
//            ActionTimeline Combat/Deflect
//   Stage 4: Unified Movement, Load-Balance & Kinetic Parkour Step +
//            Newton-3rd-Law Dynamic Rigid Push Coupling
//   Stage 5: Animation, Multi-Anchor Warping & Rigging Handoff
//   Stage 6: Single PhysiologyExertion Step + Powered Rig + Balance +
//            Facial Rig + Controller Haptics Synthesis
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Character/CharacterMovementController.hpp"
#include "Engine/Character/TraversalDetector.hpp"
#include "Engine/Character/KineticParkourAndFlow.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Rigid/ParallelSolver.hpp"
#include "Engine/Biomechanics/PhysiologyExertion.hpp"
#include "Engine/Combat/ActionTimeline.hpp"
#include "Engine/Animation/Frontier/AnimGraphCompiler.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp"
#include "Engine/Physics/IK/TerrainIK.hpp"
#include "Engine/Physics/Ragdoll/Frontier/EuphoriaBalanceController.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"
#include "Engine/Input/PlatformInputHub.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::character {

// ============================================================================
// 1. Internal Zero-Allocation Math & Query Helpers (`orchestrator_detail`)
// ============================================================================

namespace orchestrator_detail {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTwoPi = 2.0f * kPi;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

[[nodiscard]] inline float clamp01( float v ) noexcept {
	if ( !std::isfinite( v ) ) {
		return 0.0f;
	}
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float sanitizeFinite( float v, float fallback = 0.0f ) noexcept {
	return std::isfinite( v ) ? v : fallback;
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

[[nodiscard]] inline float smoothstep01( float u ) noexcept {
	const float t = clamp01( u );
	return t * t * ( 3.0f - 2.0f * t );
}

[[nodiscard]] inline V3 forwardFromYaw( float yawRad ) noexcept {
	return V3{ std::cos( yawRad ), std::sin( yawRad ), 0.0f };
}

[[nodiscard]] inline V3 leftFromYaw( float yawRad ) noexcept {
	return V3{ -std::sin( yawRad ), std::cos( yawRad ), 0.0f };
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
	const float lenSq = v.x * v.x + v.y * v.y;
	if ( !( lenSq > 1e-10f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( lenSq );
	return V2{ v.x * inv, v.y * inv };
}

[[nodiscard]] inline float horizLength( V3 v ) noexcept {
	return std::hypot( v.x, v.y );
}

[[nodiscard]] inline bool
hasTargetLineOfSight( const engine::physics::collision::frontier::SceneQueryWorld& world, V3 eyePosCm,
					  V3 targetFocusCm, uint32_t layerMask ) noexcept {
	const V3 delta = targetFocusCm - eyePosCm;
	const float dist = simd_length( delta );
	if ( !( dist > 20.0f && std::isfinite( dist ) ) ) {
		return true;
	}
	engine::physics::collision::frontier::RayQuery q{};
	q.originCm = eyePosCm;
	q.dir = delta * ( 1.0f / dist );
	q.maxDistCm = std::max( 1.0f, dist - 12.0f );
	q.layerMask = layerMask;
	const auto hit = world.raycastClosest( q );
	if ( !hit.hit ) {
		return true;
	}
	// Tolerate hits right at the target's own bounding shell.
	return hit.t >= ( dist - 28.0f );
}

[[nodiscard]] inline bool
isGroundedNearFeet( const engine::physics::collision::frontier::SceneQueryWorld& world, V3 feetPosCm,
					float radiusCm, uint32_t layerMask ) noexcept {
	engine::physics::collision::frontier::RayQuery q{};
	const float liftCm = std::max( 6.0f, radiusCm * 0.5f );
	q.originCm = feetPosCm + V3{ 0.0f, 0.0f, liftCm };
	q.dir = V3{ 0.0f, 0.0f, -1.0f };
	q.maxDistCm = liftCm + 10.0f;
	q.layerMask = layerMask;
	const auto hit = world.raycastClosest( q );
	return hit.hit && hit.normal.z >= 0.5f;
}

} // namespace orchestrator_detail

// ============================================================================
// 2. Strict Mirrored Configuration Schema
// (`Engine/Config/Character/character_controller_orchestrator_config.json`)
// ============================================================================

struct CharacterControllerOrchestratorConfig {
	// Lock-on & FCS
	float lockOnMaxRangeCm = 2400.0f;
	float lockOnBreakRangeCm = 3000.0f;
	float lockOnMaxAngleDeg = 65.0f;
	float lockOnLosGraceSec = 1.2f;
	float lockOnLeadPredictionSec = 0.22f;

	// Freeflow directional soft-lock & counter window
	float freeflowMaxRangeCm = 520.0f;
	float freeflowConeHalfAngleDeg = 58.0f;
	float freeflowWarpMaxDistCm = 380.0f;
	float freeflowCounterWindowRangeCm = 340.0f;

	// Threat & calm-rest presence
	float threatCalmDecaySec = 3.5f;
	float calmRestMinExertion01 = 0.22f;
	float exertionRecoveryThreshold01 = 0.38f;
	float calmRestFirstBeatPauseSec = 6.5f;
	float calmRestBeatBlendInSec = 0.42f;
	float calmRestBeatInterruptDecaySec = 0.34f;
	float gazeSmoothRatePerSec = 9.0f;

	// Combat & posture/poise
	float postureMax = 100.0f;
	float postureRecoveryPerSec = 22.0f;
	float postureRecoveryDelaySec = 1.6f;
	float deflectWindowSec = 0.18f;
	float perfectDeflectPostureDamageRatio = 0.25f;
	float combatExertionScaleW = 420.0f;

	// Dynamic rigid push coupling
	float rigidPushImpulseScale = 0.85f;
	float rigidMaxPushMassRatio = 3.0f;
	float rigidPushProbeMarginCm = 3.0f;

	// Controller haptics synthesis
	float footstepHapticGain = 0.18f;
	float hardLandHapticGain = 0.85f;
	float deflectHapticGain = 0.95f;
	float wallKickHapticGain = 0.45f;
	float lowExertionPulseThreshold01 = 0.72f;

	[[nodiscard]] bool operator==( const CharacterControllerOrchestratorConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<CharacterControllerOrchestratorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CharacterControllerOrchestratorConfig c{};

		c.lockOnMaxRangeCm = r.requireFloatAtLeast( "lock_on_max_range_cm", 10.0f );
		c.lockOnBreakRangeCm = r.requireFloatAtLeast( "lock_on_break_range_cm", 10.0f );
		c.lockOnMaxAngleDeg = r.requireFloat( "lock_on_max_angle_deg", 1.0f, 180.0f );
		c.lockOnLosGraceSec = r.requireFloatAtLeast( "lock_on_los_grace_sec", 0.0f );
		c.lockOnLeadPredictionSec = r.requireFloat( "lock_on_lead_prediction_sec", 0.0f, 2.0f );

		c.freeflowMaxRangeCm = r.requireFloatAtLeast( "freeflow_max_range_cm", 10.0f );
		c.freeflowConeHalfAngleDeg = r.requireFloat( "freeflow_cone_half_angle_deg", 1.0f, 180.0f );
		c.freeflowWarpMaxDistCm = r.requireFloatAtLeast( "freeflow_warp_max_dist_cm", 0.0f );
		c.freeflowCounterWindowRangeCm = r.requireFloatAtLeast( "freeflow_counter_window_range_cm", 10.0f );

		c.threatCalmDecaySec = r.requireFloatAtLeast( "threat_calm_decay_sec", 0.05f );
		c.calmRestMinExertion01 = r.requireFloat( "calm_rest_min_exertion_01", 0.0f, 1.0f );
		c.exertionRecoveryThreshold01 = r.requireFloat( "exertion_recovery_threshold_01", 0.0f, 1.0f );
		c.calmRestFirstBeatPauseSec = r.requireFloatAtLeast( "calm_rest_first_beat_pause_sec", 0.0f );
		c.calmRestBeatBlendInSec = r.requireFloatAtLeast( "calm_rest_beat_blend_in_sec", 0.01f );
		c.calmRestBeatInterruptDecaySec = r.requireFloatAtLeast( "calm_rest_beat_interrupt_decay_sec", 0.01f );
		c.gazeSmoothRatePerSec = r.requireFloatAtLeast( "gaze_smooth_rate_per_sec", 0.1f );

		c.postureMax = r.requireFloatAtLeast( "posture_max", 1.0f );
		c.postureRecoveryPerSec = r.requireFloatAtLeast( "posture_recovery_per_sec", 0.0f );
		c.postureRecoveryDelaySec = r.requireFloatAtLeast( "posture_recovery_delay_sec", 0.0f );
		c.deflectWindowSec = r.requireFloat( "deflect_window_sec", 0.0f, 2.0f );
		c.perfectDeflectPostureDamageRatio =
			r.requireFloat( "perfect_deflect_posture_damage_ratio", 0.0f, 1.0f );
		c.combatExertionScaleW = r.requireFloatAtLeast( "combat_exertion_scale_w", 0.0f );

		c.rigidPushImpulseScale = r.requireFloat( "rigid_push_impulse_scale", 0.0f, 4.0f );
		c.rigidMaxPushMassRatio = r.requireFloatAtLeast( "rigid_max_push_mass_ratio", 0.0f );
		c.rigidPushProbeMarginCm = r.requireFloatAtLeast( "rigid_push_probe_margin_cm", 0.0f );

		c.footstepHapticGain = r.requireFloat( "footstep_haptic_gain", 0.0f, 1.0f );
		c.hardLandHapticGain = r.requireFloat( "hard_land_haptic_gain", 0.0f, 1.0f );
		c.deflectHapticGain = r.requireFloat( "deflect_haptic_gain", 0.0f, 1.0f );
		c.wallKickHapticGain = r.requireFloat( "wall_kick_haptic_gain", 0.0f, 1.0f );
		c.lowExertionPulseThreshold01 = r.requireFloat( "low_exertion_pulse_threshold_01", 0.05f, 1.0f );

		if ( r.ok() && c.lockOnBreakRangeCm < c.lockOnMaxRangeCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "lock_on_break_range_cm",
					"lock_on_break_range_cm must be >= lock_on_max_range_cm" );
		}
		if ( r.ok() && c.exertionRecoveryThreshold01 < c.calmRestMinExertion01 ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "exertion_recovery_threshold_01",
					"exertion_recovery_threshold_01 must be >= calm_rest_min_exertion_01" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CharacterControllerOrchestratorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CharacterControllerOrchestratorConfig>( std::move( c ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CharacterControllerOrchestratorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CharacterControllerOrchestratorConfig>(
			"Character/CharacterControllerOrchestrator" );
	}
};

// ============================================================================
// 3. Calm-Rest Spontaneous Gesture Beat Scheduler
// ============================================================================

struct CalmRestBeatSpec {
	uint32_t gestureId = 0u;
	float durationSec = 2.4f;
	float holdAfterSec = 4.5f;
	float side = 0.0f; // -1 left, 0 neutral, +1 right
	float amplitude = 1.0f;
	bool requiresInspectableItem = false;

	[[nodiscard]] bool operator==( const CalmRestBeatSpec& ) const noexcept = default;
};

struct CalmRestBeatState {
	bool active = false;
	uint32_t activeGestureId = 0u;
	uint32_t activeSpecIndex = 0u;
	float blendWeight01 = 0.0f;
	float elapsedSec = 0.0f;
	float normalizedTime01 = 0.0f;
	float side = 0.0f;
	float amplitude = 0.0f;
	bool interrupted = false;
	bool triggeredThisTick = false;
};

// Generic uninterrupted calm-rest gesture beat scheduler with smooth blend-in/out
// and graceful interrupt decay. Never restarts a half-returned gesture while its
// blend weight is still decaying back to neutral.
class CalmRestBeatScheduler {
	std::vector<CalmRestBeatSpec> specs_{};
	CalmRestBeatState state_{};
	float firstBeatPauseSec_ = 6.5f;
	float blendInSec_ = 0.42f;
	float interruptDecaySec_ = 0.34f;
	float pauseRemainingSec_ = 6.5f;
	size_t nextCursor_ = 0u;
	bool wasCalmAndFree_ = false;
	bool decayingOut_ = false;

public:
	CalmRestBeatScheduler() {
		specs_.reserve( 4u );
		// Engine-generic default neutral rest beats (caller may replace with any authored span).
		specs_.push_back( CalmRestBeatSpec{ 1u, 2.4f, 5.2f, -1.0f, 0.85f, false } );
		specs_.push_back( CalmRestBeatSpec{ 2u, 2.8f, 5.8f, 1.0f, 0.90f, false } );
		specs_.push_back( CalmRestBeatSpec{ 3u, 3.1f, 6.4f, 0.0f, 1.00f, true } );
	}

	void configure( float firstBeatPauseSec, float blendInSec, float interruptDecaySec ) noexcept {
		firstBeatPauseSec_ = std::max( 0.0f, orchestrator_detail::sanitizeFinite( firstBeatPauseSec, 6.5f ) );
		blendInSec_ = std::max( 0.01f, orchestrator_detail::sanitizeFinite( blendInSec, 0.42f ) );
		interruptDecaySec_ = std::max( 0.01f, orchestrator_detail::sanitizeFinite( interruptDecaySec, 0.34f ) );
		if ( !state_.active && !decayingOut_ ) {
			pauseRemainingSec_ = std::min( pauseRemainingSec_, firstBeatPauseSec_ );
		}
	}

	void setBeats( std::span<const CalmRestBeatSpec> beats ) {
		specs_.assign( beats.begin(), beats.end() );
		nextCursor_ = 0u;
		reset();
	}

	void addBeat( const CalmRestBeatSpec& beat ) { specs_.push_back( beat ); }

	void clearBeats() noexcept {
		specs_.clear();
		nextCursor_ = 0u;
		reset();
	}

	void reset() noexcept {
		state_ = CalmRestBeatState{};
		pauseRemainingSec_ = firstBeatPauseSec_;
		wasCalmAndFree_ = false;
		decayingOut_ = false;
	}

	[[nodiscard]] const CalmRestBeatState& state() const noexcept { return state_; }
	[[nodiscard]] std::span<const CalmRestBeatSpec> beats() const noexcept { return specs_; }

	const CalmRestBeatState& step( bool calmAndFree, bool hasInspectableItem, float dtSec ) noexcept {
		state_.triggeredThisTick = false;
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return state_;
		}
		const float dt = std::min( dtSec, 0.1f );

		auto stepDecayOut = [&]() noexcept {
			const float decayRate = 1.0f / std::max( 0.01f, interruptDecaySec_ );
			state_.blendWeight01 = std::max( 0.0f, state_.blendWeight01 - decayRate * dt );
			if ( state_.blendWeight01 <= 1e-5f ) {
				state_.blendWeight01 = 0.0f;
				state_.active = false;
				state_.interrupted = false;
				state_.elapsedSec = 0.0f;
				state_.normalizedTime01 = 0.0f;
				decayingOut_ = false;
				pauseRemainingSec_ = firstBeatPauseSec_;
			}
		};

		if ( !calmAndFree ) {
			wasCalmAndFree_ = false;
			if ( state_.active || state_.blendWeight01 > 0.0f ) {
				state_.active = false;
				state_.interrupted = true;
				decayingOut_ = true;
				stepDecayOut();
			} else {
				pauseRemainingSec_ = firstBeatPauseSec_;
			}
			return state_;
		}

		// Never restart a half-returned interrupted gesture: finish returning cleanly to 0 first.
		if ( decayingOut_ ) {
			stepDecayOut();
			if ( !decayingOut_ ) {
				wasCalmAndFree_ = true;
				pauseRemainingSec_ = firstBeatPauseSec_;
			}
			return state_;
		}

		if ( !wasCalmAndFree_ ) {
			wasCalmAndFree_ = true;
			pauseRemainingSec_ = std::max( pauseRemainingSec_, firstBeatPauseSec_ );
		}

		if ( state_.active ) {
			if ( state_.activeSpecIndex >= specs_.size() ) {
				state_.active = false;
				state_.blendWeight01 = 0.0f;
				pauseRemainingSec_ = firstBeatPauseSec_;
				return state_;
			}
			const CalmRestBeatSpec& spec = specs_[state_.activeSpecIndex];
			const float dur = std::max( 0.05f, spec.durationSec );
			state_.elapsedSec += dt;
			state_.normalizedTime01 = orchestrator_detail::clamp01( state_.elapsedSec / dur );

			const float fadeEdge = std::min( blendInSec_, 0.45f * dur );
			if ( state_.elapsedSec >= dur ) {
				state_.active = false;
				state_.blendWeight01 = 0.0f;
				state_.elapsedSec = 0.0f;
				state_.normalizedTime01 = 0.0f;
				state_.interrupted = false;
				pauseRemainingSec_ = std::max( 0.05f, spec.holdAfterSec );
			} else if ( state_.elapsedSec < fadeEdge ) {
				state_.blendWeight01 = orchestrator_detail::smoothstep01( state_.elapsedSec / fadeEdge );
			} else if ( ( dur - state_.elapsedSec ) < fadeEdge ) {
				state_.blendWeight01 =
					orchestrator_detail::smoothstep01( ( dur - state_.elapsedSec ) / fadeEdge );
			} else {
				state_.blendWeight01 = 1.0f;
			}
			return state_;
		}

		// Calm idle wait between beats.
		pauseRemainingSec_ = std::max( 0.0f, pauseRemainingSec_ - dt );
		if ( pauseRemainingSec_ <= 0.0f && !specs_.empty() ) {
			const size_t n = specs_.size();
			bool found = false;
			size_t chosen = 0u;
			for ( size_t offset = 0u; offset < n; ++offset ) {
				const size_t idx = ( nextCursor_ + offset ) % n;
				if ( !specs_[idx].requiresInspectableItem || hasInspectableItem ) {
					chosen = idx;
					found = true;
					break;
				}
			}
			if ( found ) {
				const CalmRestBeatSpec& spec = specs_[chosen];
				state_.active = true;
				state_.activeGestureId = spec.gestureId;
				state_.activeSpecIndex = static_cast<uint32_t>( chosen );
				state_.elapsedSec = 0.0f;
				state_.normalizedTime01 = 0.0f;
				state_.blendWeight01 = 0.0f;
				state_.side = spec.side;
				state_.amplitude = spec.amplitude;
				state_.interrupted = false;
				state_.triggeredThisTick = true;
				nextCursor_ = ( chosen + 1u ) % n;
			} else {
				pauseRemainingSec_ = 0.5f;
			}
		}
		return state_;
	}
};

// ============================================================================
// 4. Freeflow Combat, Posture/Poise & Combat Move Mapping Types
// ============================================================================

struct FreeflowCombatContext {
	uint64_t softLockTargetId = 0u;
	V3 softLockPosCm{};
	V3 gapCloseDeltaCm{};
	float softLockDistCm = 0.0f;
	bool hasSoftLock = false;

	bool canCounterNow = false;
	uint64_t counterTargetId = 0u;
	V3 counterTargetPosCm{};

	bool canEnemyVaultNow = false;
	uint64_t enemyVaultTargetId = 0u;
	V3 enemyVaultTargetPosCm{};
};

struct PostureState {
	float postureCurrent = 0.0f;
	float posture01 = 0.0f;
	bool guardBroken = false;
	bool deflectActive = false;
	bool guarding = false;
	float deflectTimerSec = 0.0f;
	float recoveryDelayTimerSec = 0.0f;
	bool lastDeflectWasPerfect = false;
	bool deflectSucceededThisTick = false;
	bool guardBreakTriggeredThisTick = false;
};

struct IncomingHitResolution {
	bool perfectDeflected = false;
	bool guarded = false;
	bool guardBroken = false;
	float appliedPostureDamage = 0.0f;
};

struct CombatMoveMap {
	uint32_t primaryCutMoveId = engine::combat::kInvalidMoveId;
	uint32_t heavyCutMoveId = engine::combat::kInvalidMoveId;
	uint32_t lungeMoveId = engine::combat::kInvalidMoveId;
	uint32_t sweepMoveId = engine::combat::kInvalidMoveId;
	uint32_t precisionStabMoveId = engine::combat::kInvalidMoveId;
	uint32_t parryMoveId = engine::combat::kInvalidMoveId;
	uint32_t blockHoldMoveId = engine::combat::kInvalidMoveId;

	engine::input::ActionId primaryCutActionId = static_cast<engine::input::ActionId>( PlayerAction::PrimaryAttack );
	engine::input::ActionId heavyCutActionId = static_cast<engine::input::ActionId>( PlayerAction::HeavyAttack );
	engine::input::ActionId lungeActionId = static_cast<engine::input::ActionId>( PlayerAction::LungeOrStab );
	engine::input::ActionId sweepActionId = static_cast<engine::input::ActionId>( PlayerAction::SweepOrSpecial );
	engine::input::ActionId precisionStabActionId = static_cast<engine::input::ActionId>( PlayerAction::LungeOrStab );
	engine::input::ActionId parryActionId = static_cast<engine::input::ActionId>( PlayerAction::ParryOrBlock );
	engine::input::ActionId blockHoldActionId = static_cast<engine::input::ActionId>( PlayerAction::ParryOrBlock );

	[[nodiscard]] uint32_t resolveMoveId( CombatRequestKind kind ) const noexcept {
		switch ( kind ) {
			case CombatRequestKind::None:
				return engine::combat::kInvalidMoveId;
			case CombatRequestKind::PrimaryCut:
				return primaryCutMoveId;
			case CombatRequestKind::HeavyCut:
				return heavyCutMoveId;
			case CombatRequestKind::Lunge:
				return lungeMoveId;
			case CombatRequestKind::Sweep:
				return sweepMoveId;
			case CombatRequestKind::PrecisionStab:
				return precisionStabMoveId;
			case CombatRequestKind::Parry:
				return parryMoveId;
			case CombatRequestKind::BlockHold:
				return blockHoldMoveId;
		}
		return engine::combat::kInvalidMoveId;
	}

	[[nodiscard]] engine::input::ActionId resolveActionId( CombatRequestKind kind ) const noexcept {
		switch ( kind ) {
			case CombatRequestKind::None:
				return engine::input::kInvalidAction;
			case CombatRequestKind::PrimaryCut:
				return primaryCutActionId;
			case CombatRequestKind::HeavyCut:
				return heavyCutActionId;
			case CombatRequestKind::Lunge:
				return lungeActionId;
			case CombatRequestKind::Sweep:
				return sweepActionId;
			case CombatRequestKind::PrecisionStab:
				return precisionStabActionId;
			case CombatRequestKind::Parry:
				return parryActionId;
			case CombatRequestKind::BlockHold:
				return blockHoldActionId;
		}
		return engine::input::kInvalidAction;
	}
};

// ============================================================================
// 5. Zero-Hash AnimGraph Parameter Indices & Optional Subsystem Bindings
// ============================================================================

struct AnimGraphParamIndices {
	int32_t speedNorm = engine::animation::frontier::kInvalidAnimIndex;
	int32_t moveAngleRad = engine::animation::frontier::kInvalidAnimIndex;
	int32_t slopeRad = engine::animation::frontier::kInvalidAnimIndex;
	int32_t movementMode = engine::animation::frontier::kInvalidAnimIndex;
	int32_t extendedMode = engine::animation::frontier::kInvalidAnimIndex;
	int32_t gaitKind = engine::animation::frontier::kInvalidAnimIndex;
	int32_t grounded = engine::animation::frontier::kInvalidAnimIndex;
	int32_t crouched = engine::animation::frontier::kInvalidAnimIndex;
	int32_t prone = engine::animation::frontier::kInvalidAnimIndex;
	int32_t exertion01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t fatigue01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t breathWave01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t calmRestWeight01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t vigilanceWeight01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t flowMomentum01 = engine::animation::frontier::kInvalidAnimIndex;
	int32_t timingGrade = engine::animation::frontier::kInvalidAnimIndex;
	int32_t spineBankRad = engine::animation::frontier::kInvalidAnimIndex;
	int32_t gazeYawRad = engine::animation::frontier::kInvalidAnimIndex;
	int32_t gazePitchRad = engine::animation::frontier::kInvalidAnimIndex;

	// Optional one-shot animation graph event triggers
	int32_t jumpTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t landTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t hardLandTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t dodgeTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t traversalTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t deflectTrigger = engine::animation::frontier::kInvalidAnimIndex;
	int32_t fidgetTrigger = engine::animation::frontier::kInvalidAnimIndex;
};

// Strictly optional non-owning pointers to external scene/world subsystems.
// Any nullptr binding is cleanly skipped with zero overhead.
struct CharacterSubsystemBindings {
	engine::physics::rigid::ParallelPhysicsWorld* rigidWorld = nullptr;
	engine::combat::ActionMoveSet* combatMoveSet = nullptr;
	engine::animation::frontier::AnimGraphInstance* animGraph = nullptr;
	AnimGraphParamIndices animParams{};
	engine::animation::frontier::MultiAnchorMotionWarper* motionWarper = nullptr;
	TraversalRigMapping rigMapping{};
	const engine::animation::SkeletonData* skeleton = nullptr;
	const engine::animation::AnimationClipData* activeTraversalClip = nullptr;
	engine::animation::PoseBuffer* scratchWarpPose = nullptr;
	engine::animation::frontier::FootContactLocker* footLocker = nullptr;
	engine::animation::frontier::TrajectoryPredictor* trajectoryPredictor = nullptr;
	engine::physics::ik::TerrainIkSolver* terrainIk = nullptr;
	engine::rigging::frontier::PoweredAnimationRig* poweredRig = nullptr;
	engine::physics::ragdoll::frontier::EuphoriaBalanceController* balanceController = nullptr;
	engine::rigging::frontier::FacialRigSystem* facialRig = nullptr;
	engine::rigging::frontier::FacialControlInput* facialInputScratch = nullptr;
	engine::rigging::frontier::FacialRigOutput* facialOutputScratch = nullptr;
};

// ============================================================================
// 6. Per-Tick Input Context & Complete Deterministic Tick Result Snapshot
// ============================================================================

struct CharacterTickContext {
	std::span<const TargetCandidate> targets{};
	TerrainSurfaceState terrain{};
	engine::biomechanics::PhysiologyEnvironment physiologyEnv{};
	RootMotionOverride rootMotion{};
	MovingPlatformMotion explicitPlatform{};
	ParkourVerticalIntent parkourVerticalIntent = ParkourVerticalIntent::Neutral;
	float braceLeft01 = 0.0f;
	float braceRight01 = 0.0f;
	bool proneTogglePressed = false;
	bool slidePressed = false;
	bool quickTurn180Pressed = false;
	bool grapplePressed = false;
	bool grappleHeld = false;
	bool boostHeld = false;
	bool quickBoostPressed = false;
	bool assaultBoostHeld = false;
	bool glideHeld = false;
	float verticalAxis = 0.0f;
	bool hasInspectableItem = false;
	uint32_t collisionLayerMask = ~0u;
	bool allowRootMotionLock = false;

	// Optional fine-grained kinetic overrides (safe zero/false defaults)
	float actionTimingErrorSec = 0.0f;
	bool grappleZipRequested = false;
	bool ziplineInteractPressed = false;
	bool boostFlightTogglePressed = false;
	uint32_t hapticDeviceId = 0u;
};

struct CharacterTickResult {
	CharacterMovementState movement{};
	ExtendedKineticState kinetic{};
	LoadBalanceState loadBalance{};
	TraversalDetectionResult traversalOpportunities{};
	ParkourRigContacts rigContacts{};
	TraversalHandoffContract handoff{};
	AttentionAndPresenceState attention{};
	FreeflowCombatContext freeflow{};
	PostureState posture{};
	engine::combat::ActionStepOutput combatAction{};
	engine::biomechanics::CardiopulmonaryThermalState physiology{};
	engine::biomechanics::SkeletonBreathDrive breathDrive{};
	engine::biomechanics::FacialAutonomicDrive facialAutonomic{};
	engine::biomechanics::VocalExertionDrive vocalDrive{};
	float legCapacity01 = 1.0f;
	float leftArmCapacity01 = 1.0f;
	float rightArmCapacity01 = 1.0f;
	float gripCapacity01 = 1.0f;
	float poweredRigTorqueScale01 = 1.0f;
	uint32_t activeWarpAnchorCount = 0u;
	std::array<engine::animation::frontier::WarpAnchorSpec, 8> activeWarpAnchors{};
	engine::input::ControllerHapticOutput haptics{};
	uint64_t tickIndex = 0u;

	// Auxiliary deterministic diagnostics
	CalmRestBeatState calmRestBeat{};
	bool traversalGatedByExertion = false;
	bool pushedDynamicRigidBodyThisTick = false;
	bool footstepPulseThisTick = false;
};

// ============================================================================
// 7. CharacterControllerOrchestrator (ONE Deep-Module Actor Controller)
// ============================================================================

class CharacterControllerOrchestrator {
	using SceneQueryWorld = engine::physics::collision::frontier::SceneQueryWorld;
	using ScrewCcdAndSceneQueriesConfig =
		engine::physics::collision::frontier::ScrewCcdAndSceneQueriesConfig;

	// Canonical 4-compartment exertion layout (legs, left arm, right arm, core/grip)
	static constexpr uint32_t kCompLegs = 0u;
	static constexpr uint32_t kCompLeftArm = 1u;
	static constexpr uint32_t kCompRightArm = 2u;
	static constexpr uint32_t kCompCoreGrip = 3u;
	static constexpr uint32_t kCanonicalCompartmentCount = 4u;

	CharacterControllerOrchestratorConfig cfg_{};
	CharacterArchetypeProfile archetype_ = CharacterArchetypeProfile::agileDancer();
	CharacterBodySpec bodySpec_{};
	CharacterMovementControllerConfig baseMoveCfg_{};

	// Owned core Engine subsystems
	CharacterMovementController movement_{};
	TraversalDetector traversalDetector_{};
	KineticFlowEngine kineticFlow_{};
	LoadBalanceAndFootingSolver loadBalance_{};
	CalmRestBeatScheduler calmRest_{};
	engine::biomechanics::PhysiologyExertionSystem physiology_{};
	engine::combat::ActionTimelineConfig timelineCfg_{};
	engine::combat::ActionTimelineInstance actionTimeline_{};

	// Optional non-owning external bindings & combat mapping
	CharacterSubsystemBindings bindings_{};
	CombatMoveMap combatMoveMap_{};

	// Persistent tick snapshot (returned by const reference, 0 allocs)
	CharacterTickResult lastResult_{};

	// Continuous internal state (zero heap allocations, zero locks)
	uint64_t lockedTargetId_ = 0u;
	float lockOnLosLostTimerSec_ = 0.0f;
	float threatLevel01_ = 0.0f;
	float timeSinceLastThreatSec_ = 60.0f;
	float timeInCalmRestSec_ = 0.0f;
	float smoothedGazeYawRad_ = 0.0f;
	float smoothedGazePitchRad_ = 0.0f;
	float smoothedGazeBlend01_ = 0.0f;

	PostureState posture_{};
	bool prevBlockHeld_ = false;
	bool pendingDeflectEvent_ = false;
	bool pendingDeflectHaptic_ = false;

	V3 prevVelCmS_{};
	bool hasPrevVel_ = false;
	bool prevGrounded_ = true;
	MovementMode prevMovementMode_ = MovementMode::Grounded;
	ExtendedMovementMode prevExtendedMode_ = ExtendedMovementMode::None;
	TraversalOpportunityKind prevTraversalKind_ = TraversalOpportunityKind::None;
	uint64_t prevTraversalSurfaceId_ = 0u;

	bool pendingLaunchVelocity_ = false;
	V3 launchVelocityCmS_{};
	bool launchGrounded_ = false;
	bool prevBoostHeld_ = false;
	bool prevQuickTurn180Active_ = false;

	float strideDistanceAccumCm_ = 0.0f;
	float lowExertionPulsePhaseRad_ = 0.0f;
	bool nextFootIsRight_ = false;
	bool initialized_ = false;
	uint64_t tickIndex_ = 0u;

	// ---- Private Stage Helpers (Strictly Zero Allocations) ----

	void refreshBodyAndDerivedMovement() noexcept {
		bodySpec_ = archetype_.deriveBodySpec();
		const CharacterMovementControllerConfig derivedMove = archetype_.deriveMovementConfig( baseMoveCfg_ );
		movement_.configure( derivedMove );
		movement_.setBodySpec( bodySpec_ );
	}

	void readPerLimbCapacities( float& outLeg, float& outLeftArm, float& outRightArm,
								float& outGrip ) const noexcept {
		const auto caps = physiology_.forceCapacities();
		const auto comps = physiology_.compartments();
		if ( caps.empty() ) {
			outLeg = 1.0f;
			outLeftArm = 1.0f;
			outRightArm = 1.0f;
			outGrip = 1.0f;
			return;
		}
		if ( caps.size() == kCanonicalCompartmentCount ) {
			outLeg = orchestrator_detail::clamp01( caps[kCompLegs] );
			outLeftArm = orchestrator_detail::clamp01( caps[kCompLeftArm] );
			outRightArm = orchestrator_detail::clamp01( caps[kCompRightArm] );
			outGrip = orchestrator_detail::clamp01( caps[kCompCoreGrip] );
			return;
		}

		// Multi-muscle attached rig fallback: aggregate by AnatomicalRegion with zero allocations.
		using engine::biomechanics::AnatomicalRegion;
		float legSum = 0.0f, armSum = 0.0f, gripSum = 0.0f, allSum = 0.0f;
		uint32_t legCnt = 0u, armCnt = 0u, gripCnt = 0u;
		const size_t n = std::min( caps.size(), comps.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			const float c = orchestrator_detail::clamp01( caps[i] );
			allSum += c;
			const auto reg = static_cast<AnatomicalRegion>( comps[i].anatomicalRegion );
			switch ( reg ) {
				case AnatomicalRegion::PelvisHip:
				case AnatomicalRegion::Thigh:
				case AnatomicalRegion::CalfAnkle:
				case AnatomicalRegion::FootDigit:
					legSum += c;
					++legCnt;
					break;
				case AnatomicalRegion::ShoulderArm:
					armSum += c;
					++armCnt;
					break;
				case AnatomicalRegion::ForearmHand:
					gripSum += c;
					++gripCnt;
					break;
				case AnatomicalRegion::Trunk:
				case AnatomicalRegion::HeadNeck:
					break;
			}
		}
		const float fallbackMean = ( n > 0u ) ? ( allSum / static_cast<float>( n ) ) : 1.0f;
		outLeg = ( legCnt > 0u ) ? ( legSum / static_cast<float>( legCnt ) ) : fallbackMean;
		const float meanArm = ( armCnt > 0u ) ? ( armSum / static_cast<float>( armCnt ) ) : fallbackMean;
		outLeftArm = meanArm;
		outRightArm = meanArm;
		outGrip = ( gripCnt > 0u ) ? ( gripSum / static_cast<float>( gripCnt ) ) : meanArm;
	}

	void syncPhysiologyOutputsIntoResult() noexcept {
		lastResult_.physiology = physiology_.state();
		lastResult_.breathDrive = physiology_.exportSkeletonBreathDrive();
		lastResult_.facialAutonomic = physiology_.exportFacialAutonomicDrive();
		lastResult_.vocalDrive = physiology_.exportVocalExertionDrive();
		readPerLimbCapacities( lastResult_.legCapacity01, lastResult_.leftArmCapacity01,
							   lastResult_.rightArmCapacity01, lastResult_.gripCapacity01 );
	}

	[[nodiscard]] V3 currentFeetPosCm() const noexcept {
		return ( kineticFlow_.state().mode != ExtendedMovementMode::None )
				   ? kineticFlow_.state().feetPositionCm
				   : movement_.state().feetPositionCm;
	}

	[[nodiscard]] V3 currentVelocityCmS() const noexcept {
		return ( kineticFlow_.state().mode != ExtendedMovementMode::None )
				   ? kineticFlow_.state().velocityCmS
				   : movement_.state().velocityCmS;
	}

	[[nodiscard]] float currentYawRad() const noexcept {
		return ( kineticFlow_.state().mode != ExtendedMovementMode::None || kineticFlow_.state().quickTurn180Active )
				   ? kineticFlow_.state().yawRad
				   : movement_.state().yawRad;
	}

	// Stage 1: Normalize intent per LocomotionResponseMode & sample dynamic rigid platform motion.
	void stage1NormalizeIntentAndSamplePlatform( const CharacterIntent& rawIntent,
												 const CharacterTickContext& ctx, float dt,
												 CharacterIntent& outIntent,
												 MovingPlatformMotion& outPlatform ) const noexcept {
		outIntent = rawIntent;

		const float rawLen = std::hypot( outIntent.moveWorldXY.x, outIntent.moveWorldXY.y );
		float mag = orchestrator_detail::clamp01( outIntent.moveMagnitude01 );
		if ( mag <= 1e-4f && rawLen > 1e-4f ) {
			mag = std::clamp( rawLen, 0.0f, 1.0f );
		}
		if ( mag > 1e-4f ) {
			// Apply LocomotionResponseMode stick response shaping while preserving full [0, 1] analog range.
			if ( archetype_.responseMode == LocomotionResponseMode::WeightedRealistic && mag < 0.25f ) {
				const float t = mag / 0.25f;
				mag = 0.25f * ( 0.35f * t + 0.65f * t * t );
			} else if ( archetype_.responseMode == LocomotionResponseMode::ResponsiveAlternative && mag < 0.85f ) {
				const float t = mag / 0.85f;
				mag = 0.85f * std::sqrt( t );
			}
			const V2 dir = orchestrator_detail::safeNormalize2D(
				outIntent.moveWorldXY,
				V2{ std::cos( currentYawRad() ), std::sin( currentYawRad() ) } );
			outIntent.moveWorldXY = dir * mag;
			outIntent.moveMagnitude01 = mag;
		} else {
			outIntent.moveWorldXY = V2{ 0.0f, 0.0f };
			outIntent.moveMagnitude01 = 0.0f;
		}

		if ( !archetype_.capabilities.canCrouch ) {
			outIntent.crouchHeld = false;
			outIntent.crouchTogglePressed = false;
		}

		// Moving platform resolution: prefer explicit context platform; else sample dynamic rigid support body.
		outPlatform = ctx.explicitPlatform;
		if ( !outPlatform.active && bindings_.rigidWorld != nullptr &&
			 kineticFlow_.state().mode == ExtendedMovementMode::None && movement_.state().grounded &&
			 movement_.state().supportColliderId != 0u ) {
			const uint32_t slot = bindings_.rigidWorld->findBodySlot( movement_.state().supportColliderId );
			const auto& bodies = bindings_.rigidWorld->storage();
			if ( slot < bodies.count && !bodies.isStatic[slot] ) {
				// ParallelPhysicsWorld stores position in cm, linear velocity in m/s, angular velocity in rad/s!
				const V3 linVelCmS = bodies.velocity( slot ) * 100.0f;
				const V3 angVelRadS = bodies.angularVelocity( slot );
				outPlatform.colliderId = movement_.state().supportColliderId;
				outPlatform.linearDeltaCm = linVelCmS * dt;
				outPlatform.yawDeltaRad = angVelRadS.z * dt;
				outPlatform.pivotWorldCm = bodies.position( slot );
				outPlatform.active = true;
			}
		}
	}

	// Stage 2: FCS hard-lock, Freeflow soft-lock/counter/enemy-vault, threat presence, gaze, CalmRest beats.
	void stage2AttentionLockOnFreeflowAndRest( const SceneQueryWorld& world,
											   const CharacterTickContext& ctx, float dt,
											   CharacterIntent& ioIntent,
											   AttentionAndPresenceState& outAtt,
											   FreeflowCombatContext& outFreeflow,
											   CalmRestBeatState& outBeat ) noexcept {
		outAtt = AttentionAndPresenceState{};
		outFreeflow = FreeflowCombatContext{};

		const V3 feetPos = currentFeetPosCm();
		const V3 curVel = currentVelocityCmS();
		const float curYaw = currentYawRad();
		const V3 fwdXY = orchestrator_detail::forwardFromYaw( curYaw );
		const V3 leftXY = orchestrator_detail::leftFromYaw( curYaw );
		const bool isCrouchedOrProne =
			movement_.state().crouched || ( kineticFlow_.state().mode == ExtendedMovementMode::Prone );
		const float eyeH = isCrouchedOrProne ? bodySpec_.eyeHeightCrouchedCm : bodySpec_.eyeHeightStandingCm;
		const V3 eyePosCm = feetPos + V3{ 0.0f, 0.0f, eyeH };

		auto findTargetById = [&]( uint64_t id ) noexcept -> const TargetCandidate* {
			if ( id == 0u ) {
				return nullptr;
			}
			for ( const TargetCandidate& cand : ctx.targets ) {
				if ( cand.entityId == id ) {
					return &cand;
				}
			}
			return nullptr;
		};

		// 1. Maintain or break active FCS hard lock-on.
		const TargetCandidate* lockedCand = findTargetById( lockedTargetId_ );
		if ( lockedCand == nullptr || !lockedCand->isAlive ) {
			lockedTargetId_ = 0u;
			lockOnLosLostTimerSec_ = 0.0f;
			lockedCand = nullptr;
		} else {
			const float dist = simd_length( lockedCand->worldPosCm - feetPos );
			if ( dist > cfg_.lockOnBreakRangeCm ) {
				lockedTargetId_ = 0u;
				lockOnLosLostTimerSec_ = 0.0f;
				lockedCand = nullptr;
			} else {
				const V3 focusPt = ( simd_length_squared( lockedCand->focusPointCm ) > 1e-4f )
									   ? lockedCand->focusPointCm
									   : ( lockedCand->worldPosCm + V3{ 0.0f, 0.0f, 120.0f } );
				if ( orchestrator_detail::hasTargetLineOfSight( world, eyePosCm, focusPt,
																ctx.collisionLayerMask ) ) {
					lockOnLosLostTimerSec_ = 0.0f;
				} else {
					lockOnLosLostTimerSec_ += dt;
					if ( lockOnLosLostTimerSec_ > cfg_.lockOnLosGraceSec ) {
						lockedTargetId_ = 0u;
						lockOnLosLostTimerSec_ = 0.0f;
						lockedCand = nullptr;
					}
				}
			}
		}

		const float cosLockMaxAngle = std::cos( cfg_.lockOnMaxAngleDeg * orchestrator_detail::kDegToRad );

		// 2. Lock-on toggle & directional target switching.
		if ( ioIntent.lockOnTogglePressed ) {
			if ( lockedTargetId_ != 0u ) {
				lockedTargetId_ = 0u;
				lockOnLosLostTimerSec_ = 0.0f;
				lockedCand = nullptr;
			} else {
				const TargetCandidate* bestCand = nullptr;
				float bestScore = -1e9f;
				for ( const TargetCandidate& cand : ctx.targets ) {
					if ( !cand.isAlive || !cand.isHostile || cand.entityId == 0u ) {
						continue;
					}
					const V3 toT = cand.worldPosCm - feetPos;
					const float dist = simd_length( toT );
					if ( !( dist > 1.0f && dist <= cfg_.lockOnMaxRangeCm ) ) {
						continue;
					}
					const V3 dirXY = orchestrator_detail::safeNormalizeXY( toT, fwdXY );
					const float alignDot = simd_dot( fwdXY, dirXY );
					if ( alignDot < cosLockMaxAngle ) {
						continue;
					}
					const V3 focusPt = ( simd_length_squared( cand.focusPointCm ) > 1e-4f )
										   ? cand.focusPointCm
										   : ( cand.worldPosCm + V3{ 0.0f, 0.0f, 120.0f } );
					const bool losOk = orchestrator_detail::hasTargetLineOfSight( world, eyePosCm, focusPt,
																				  ctx.collisionLayerMask );
					if ( !losOk ) {
						continue;
					}
					const float distNorm = 1.0f - ( dist / std::max( 1.0f, cfg_.lockOnMaxRangeCm ) );
					const float score = 0.60f * alignDot + 0.30f * distNorm + 0.25f * cand.threatWeight01 +
										( cand.isTargetingMe ? 0.15f : 0.0f );
					if ( score > bestScore ) {
						bestScore = score;
						bestCand = &cand;
					}
				}
				if ( bestCand != nullptr ) {
					lockedTargetId_ = bestCand->entityId;
					lockOnLosLostTimerSec_ = 0.0f;
					lockedCand = bestCand;
				}
			}
		} else if ( lockedCand != nullptr && ioIntent.switchTargetDir != 0 ) {
			const V3 curToLockedXY =
				orchestrator_detail::safeNormalizeXY( lockedCand->worldPosCm - feetPos, fwdXY );
			const V3 curRightXY{ curToLockedXY.y, -curToLockedXY.x, 0.0f };
			const float wantSign = ( ioIntent.switchTargetDir > 0 ) ? 1.0f : -1.0f;

			const TargetCandidate* bestSwitch = nullptr;
			float bestScore = -1e9f;
			for ( const TargetCandidate& cand : ctx.targets ) {
				if ( !cand.isAlive || !cand.isHostile || cand.entityId == 0u ||
					 cand.entityId == lockedTargetId_ ) {
					continue;
				}
				const V3 toT = cand.worldPosCm - feetPos;
				const float dist = simd_length( toT );
				if ( !( dist > 1.0f && dist <= cfg_.lockOnMaxRangeCm ) ) {
					continue;
				}
				const V3 dirXY = orchestrator_detail::safeNormalizeXY( toT, curToLockedXY );
				const float lateralDot = simd_dot( dirXY, curRightXY ) * wantSign;
				if ( lateralDot <= 0.05f ) {
					continue;
				}
				const V3 focusPt = ( simd_length_squared( cand.focusPointCm ) > 1e-4f )
									   ? cand.focusPointCm
									   : ( cand.worldPosCm + V3{ 0.0f, 0.0f, 120.0f } );
				if ( !orchestrator_detail::hasTargetLineOfSight( world, eyePosCm, focusPt,
																 ctx.collisionLayerMask ) ) {
					continue;
				}
				const float fwdAlign = simd_dot( dirXY, curToLockedXY );
				const float distNorm = 1.0f - ( dist / std::max( 1.0f, cfg_.lockOnMaxRangeCm ) );
				const float score = 0.55f * fwdAlign - 0.25f * lateralDot + 0.30f * distNorm;
				if ( score > bestScore ) {
					bestScore = score;
					bestSwitch = &cand;
				}
			}
			if ( bestSwitch != nullptr ) {
				lockedTargetId_ = bestSwitch->entityId;
				lockOnLosLostTimerSec_ = 0.0f;
				lockedCand = bestSwitch;
			}
		}

		// Populate FCS velocity-lead lock-on state.
		if ( lockedCand != nullptr ) {
			const V3 leadOffset = lockedCand->velocityCmS * cfg_.lockOnLeadPredictionSec;
			const V3 baseFocus = ( simd_length_squared( lockedCand->focusPointCm ) > 1e-4f )
									 ? lockedCand->focusPointCm
									 : ( lockedCand->worldPosCm + V3{ 0.0f, 0.0f, 120.0f } );
			outAtt.lockOnActive = true;
			outAtt.lockedTargetId = lockedCand->entityId;
			outAtt.lockedTargetPosCm = lockedCand->worldPosCm + leadOffset;
			outAtt.lockedTargetFocusCm = baseFocus + leadOffset;
			outAtt.lockedTargetDistCm = simd_length( lockedCand->worldPosCm - feetPos );

			// Strafe facing toward locked target unless caller passed explicit facing or character is sprinting away.
			if ( !ioIntent.hasExplicitFacing && !ioIntent.sprintHeld &&
				 kineticFlow_.state().mode == ExtendedMovementMode::None ) {
				const V3 toLockedXY = orchestrator_detail::safeNormalizeXY( outAtt.lockedTargetPosCm - feetPos, fwdXY );
				ioIntent.hasExplicitFacing = true;
				ioIntent.desiredFacingYawRad = std::atan2( toLockedXY.y, toLockedXY.x );
			}
		}

		// Quickstep vs Roll disambiguation when locked-on (using freshly resolved lock-on state).
		if ( ioIntent.dodgePressed && ioIntent.explicitDodgeKind == DodgeKind::None ) {
			if ( outAtt.lockOnActive && archetype_.capabilities.useQuickstepWhenLockedOn ) {
				const float lockYaw = ioIntent.hasExplicitFacing ? ioIntent.desiredFacingYawRad : curYaw;
				const V3 lockFwd = orchestrator_detail::forwardFromYaw( lockYaw );
				const V3 lockLeft = orchestrator_detail::leftFromYaw( lockYaw );
				if ( ioIntent.moveMagnitude01 < 0.20f ) {
					ioIntent.explicitDodgeKind = DodgeKind::Backstep;
				} else {
					const V3 move3{ ioIntent.moveWorldXY.x, ioIntent.moveWorldXY.y, 0.0f };
					const V3 moveNorm = orchestrator_detail::safeNormalizeXY( move3, lockFwd );
					const float localFwd = simd_dot( moveNorm, lockFwd );
					const float localLeft = simd_dot( moveNorm, lockLeft );
					if ( localFwd < -0.45f ) {
						ioIntent.explicitDodgeKind = DodgeKind::Backstep;
					} else if ( localLeft > 0.35f ) {
						ioIntent.explicitDodgeKind = DodgeKind::SidestepLeft;
					} else if ( localLeft < -0.35f ) {
						ioIntent.explicitDodgeKind = DodgeKind::SidestepRight;
					} else {
						ioIntent.explicitDodgeKind = DodgeKind::Roll;
					}
				}
			} else {
				ioIntent.explicitDodgeKind =
					( ioIntent.moveMagnitude01 < 0.15f ) ? DodgeKind::Backstep : DodgeKind::Roll;
			}
		}

		// 3. Freeflow directional soft-lock, counter window, enemy-vault candidate & global threat scan.
		const V3 flowDirXY = ( ioIntent.moveMagnitude01 > 0.12f )
								 ? orchestrator_detail::safeNormalizeXY(
									   V3{ ioIntent.moveWorldXY.x, ioIntent.moveWorldXY.y, 0.0f }, fwdXY )
								 : fwdXY;
		const float cosFlowCone =
			std::cos( cfg_.freeflowConeHalfAngleDeg * orchestrator_detail::kDegToRad );

		float bestSoftScore = -1e9f;
		float bestCounterDist = 1e9f;
		float bestVaultDist = 1e9f;
		float maxTargetThreat = 0.0f;
		bool anyTargetingMe = false;
		bool anyDanger = false;
		const TargetCandidate* bestSalientGaze = lockedCand;
		float bestSalientScore = ( lockedCand != nullptr ) ? 10.0f : -1e9f;

		const float enemyVaultRangeCm = std::min( cfg_.freeflowCounterWindowRangeCm, 260.0f );

		for ( const TargetCandidate& cand : ctx.targets ) {
			if ( !cand.isAlive || cand.entityId == 0u ) {
				continue;
			}
			const V3 toT = cand.worldPosCm - feetPos;
			const float dist = simd_length( toT );
			const V3 dirXY = orchestrator_detail::safeNormalizeXY( toT, fwdXY );

			if ( cand.isHostile ) {
				if ( dist <= cfg_.lockOnMaxRangeCm ) {
					maxTargetThreat =
						std::max( maxTargetThreat, orchestrator_detail::clamp01( cand.threatWeight01 ) );
					if ( cand.isTargetingMe ) {
						anyTargetingMe = true;
					}
					if ( cand.isTelegraphingAttack && dist <= cfg_.freeflowMaxRangeCm * 1.25f ) {
						anyDanger = true;
					}
				}

				// Directional Freeflow soft-lock candidate.
				if ( dist > 1.0f && dist <= cfg_.freeflowMaxRangeCm ) {
					const float flowDot = simd_dot( flowDirXY, dirXY );
					if ( flowDot >= cosFlowCone ) {
						const float distNorm = 1.0f - ( dist / std::max( 1.0f, cfg_.freeflowMaxRangeCm ) );
						const float score = 0.58f * flowDot + 0.32f * distNorm + 0.15f * cand.threatWeight01;
						if ( score > bestSoftScore ) {
							bestSoftScore = score;
							outFreeflow.hasSoftLock = true;
							outFreeflow.softLockTargetId = cand.entityId;
							outFreeflow.softLockPosCm = cand.worldPosCm;
							outFreeflow.softLockDistCm = dist;
						}
					}
				}

				// Counter-window candidate (telegraphing hostile in counter range).
				if ( cand.isTelegraphingAttack && dist <= cfg_.freeflowCounterWindowRangeCm &&
					 dist < bestCounterDist ) {
					bestCounterDist = dist;
					outFreeflow.canCounterNow = true;
					outFreeflow.counterTargetId = cand.entityId;
					outFreeflow.counterTargetPosCm = cand.worldPosCm;
				}

				// Combat parkour enemy vault-over candidate.
				if ( archetype_.capabilities.canEnemyVaultOver && dist <= enemyVaultRangeCm &&
					 simd_dot( flowDirXY, dirXY ) >= 0.45f && dist < bestVaultDist ) {
					bestVaultDist = dist;
					outFreeflow.canEnemyVaultNow = true;
					outFreeflow.enemyVaultTargetId = cand.entityId;
					outFreeflow.enemyVaultTargetPosCm = cand.worldPosCm;
				}
			}

			// Salient gaze candidate (even non-hostile entities with threat/attention weight).
			if ( dist > 5.0f && dist <= cfg_.lockOnMaxRangeCm ) {
				const float sal = ( cand.isTelegraphingAttack ? 3.0f : 0.0f ) +
								  ( cand.isTargetingMe ? 1.5f : 0.0f ) + cand.threatWeight01 +
								  0.5f * ( 1.0f - dist / std::max( 1.0f, cfg_.lockOnMaxRangeCm ) );
				if ( sal > bestSalientScore ) {
					bestSalientScore = sal;
					bestSalientGaze = &cand;
				}
			}
		}

		// Fallback soft-lock to hard-locked target if within freeflow range.
		if ( !outFreeflow.hasSoftLock && lockedCand != nullptr &&
			 outAtt.lockedTargetDistCm <= cfg_.freeflowMaxRangeCm ) {
			outFreeflow.hasSoftLock = true;
			outFreeflow.softLockTargetId = lockedCand->entityId;
			outFreeflow.softLockPosCm = outAtt.lockedTargetPosCm;
			outFreeflow.softLockDistCm = outAtt.lockedTargetDistCm;
		}
		if ( outFreeflow.hasSoftLock ) {
			const V3 toSoftXY{ outFreeflow.softLockPosCm.x - feetPos.x,
							   outFreeflow.softLockPosCm.y - feetPos.y, 0.0f };
			const float horizD = orchestrator_detail::horizLength( toSoftXY );
			const float stopGapCm = 2.0f * bodySpec_.capsuleRadiusCm + 28.0f;
			const float closeCm = std::clamp( horizD - stopGapCm, 0.0f, cfg_.freeflowWarpMaxDistCm );
			if ( horizD > 1e-3f && closeCm > 0.0f ) {
				outFreeflow.gapCloseDeltaCm = toSoftXY * ( closeCm / horizD );
			}
		}

		// 4. Threat level decay & ThreatPresenceLevel classification.
		const float combatActiveThreat =
			( !actionTimeline_.isIdle() || ioIntent.blockHeld ) ? 0.30f : 0.0f;
		const float instantThreat = std::max(
			{ maxTargetThreat, anyTargetingMe ? 0.65f : 0.0f, anyDanger ? 1.0f : 0.0f,
			  outAtt.lockOnActive ? 0.55f : 0.0f, combatActiveThreat } );

		if ( instantThreat > 0.05f ) {
			const float riseAlpha = 1.0f - std::exp( -14.0f * dt );
			threatLevel01_ = std::max( instantThreat, threatLevel01_ + ( instantThreat - threatLevel01_ ) * riseAlpha );
			timeSinceLastThreatSec_ = 0.0f;
		} else {
			timeSinceLastThreatSec_ += dt;
			const float decayStep = dt / std::max( 0.05f, cfg_.threatCalmDecaySec );
			threatLevel01_ = std::max( 0.0f, threatLevel01_ - decayStep );
		}

		const float liveExertion01 = std::max( physiology_.state().wholeBodyExertion01,
											   physiology_.state().wholeBodyFatigue01 );
		const float horizSpeedCmS = orchestrator_detail::horizLength( curVel );
		const bool quietStanding =
			( kineticFlow_.state().mode == ExtendedMovementMode::None ) &&
			( movement_.state().mode == MovementMode::Grounded ) && movement_.state().grounded &&
			( horizSpeedCmS < 18.0f ) && ( ioIntent.moveMagnitude01 < 0.05f ) && actionTimeline_.isIdle();

		if ( anyDanger || threatLevel01_ >= 0.80f ) {
			outAtt.presence = ThreatPresenceLevel::ImmediateDanger;
		} else if ( anyTargetingMe || outAtt.lockOnActive || threatLevel01_ >= 0.35f ) {
			outAtt.presence = ThreatPresenceLevel::Targeted;
		} else if ( threatLevel01_ < 0.20f && liveExertion01 >= cfg_.exertionRecoveryThreshold01 ) {
			outAtt.presence = ThreatPresenceLevel::ExertionRecovery;
		} else if ( quietStanding && threatLevel01_ < 0.12f &&
					liveExertion01 <= cfg_.calmRestMinExertion01 ) {
			outAtt.presence = ThreatPresenceLevel::CalmRest;
		} else {
			outAtt.presence = ThreatPresenceLevel::Attentive;
		}

		outAtt.threatLevel01 = orchestrator_detail::clamp01( threatLevel01_ );
		outAtt.beingTargeted = anyTargetingMe;
		outAtt.incomingDanger = anyDanger;
		outAtt.timeSinceLastThreatSec = timeSinceLastThreatSec_;

		if ( outAtt.presence == ThreatPresenceLevel::CalmRest ) {
			timeInCalmRestSec_ += dt;
		} else {
			timeInCalmRestSec_ = 0.0f;
		}
		outAtt.timeInCalmRestSec = timeInCalmRestSec_;

		outAtt.vigilanceWeight01 = orchestrator_detail::clamp01(
			std::max( outAtt.threatLevel01, ( outAtt.presence == ThreatPresenceLevel::Targeted ||
											  outAtt.presence == ThreatPresenceLevel::ImmediateDanger )
												? 0.75f
												: 0.0f ) );
		outAtt.exertionRecoveryWeight01 = orchestrator_detail::clamp01(
			( liveExertion01 - cfg_.calmRestMinExertion01 ) /
			std::max( 0.05f, cfg_.exertionRecoveryThreshold01 - cfg_.calmRestMinExertion01 + 0.25f ) );
		outAtt.calmRestWeight01 =
			( outAtt.presence == ThreatPresenceLevel::CalmRest )
				? orchestrator_detail::clamp01( 1.0f - std::max( outAtt.vigilanceWeight01,
																 outAtt.exertionRecoveryWeight01 ) )
				: 0.0f;

		// 5. Anatomically clamped smoothed gaze (strictly respecting neck limits).
		float targetGazeYaw = 0.0f;
		float targetGazePitch = 0.0f;
		float targetGazeBlend = 0.0f;
		V3 gazeWorld = eyePosCm + fwdXY * 250.0f;

		if ( bestSalientGaze != nullptr ) {
			gazeWorld = ( bestSalientGaze == lockedCand )
							? outAtt.lockedTargetFocusCm
							: ( ( simd_length_squared( bestSalientGaze->focusPointCm ) > 1e-4f )
									? bestSalientGaze->focusPointCm
									: ( bestSalientGaze->worldPosCm + V3{ 0.0f, 0.0f, 120.0f } ) );
			const V3 toGaze = gazeWorld - eyePosCm;
			const float x = simd_dot( toGaze, fwdXY );
			const float y = simd_dot( toGaze, leftXY );
			const float z = toGaze.z;
			const float horiz = std::hypot( x, y );
			const float rawYaw = std::atan2( y, x );
			const float rawPitch = std::atan2( z, std::max( 1.0f, horiz ) );

			const bool inViewingCone =
				std::fabs( rawYaw ) <= ( bodySpec_.neckMaxYawRad * 1.15f ) || outAtt.lockOnActive;
			if ( inViewingCone ) {
				targetGazeYaw = std::clamp( rawYaw, -bodySpec_.neckMaxYawRad, bodySpec_.neckMaxYawRad );
				targetGazePitch =
					std::clamp( rawPitch, -bodySpec_.neckMaxPitchDownRad, bodySpec_.neckMaxPitchUpRad );
				targetGazeBlend = 1.0f;
			}
		}

		const float gazeAlpha = 1.0f - std::exp( -cfg_.gazeSmoothRatePerSec * dt );
		smoothedGazeYawRad_ += ( targetGazeYaw - smoothedGazeYawRad_ ) * gazeAlpha;
		smoothedGazePitchRad_ += ( targetGazePitch - smoothedGazePitchRad_ ) * gazeAlpha;
		smoothedGazeBlend01_ += ( targetGazeBlend - smoothedGazeBlend01_ ) * gazeAlpha;

		// Re-clamp defensively against body neck envelope.
		smoothedGazeYawRad_ =
			std::clamp( smoothedGazeYawRad_, -bodySpec_.neckMaxYawRad, bodySpec_.neckMaxYawRad );
		smoothedGazePitchRad_ =
			std::clamp( smoothedGazePitchRad_, -bodySpec_.neckMaxPitchDownRad, bodySpec_.neckMaxPitchUpRad );

		outAtt.gazeTargetWorldCm = gazeWorld;
		outAtt.gazeYawLocalRad = smoothedGazeYawRad_;
		outAtt.gazePitchLocalRad = smoothedGazePitchRad_;
		outAtt.gazeBlendWeight01 = orchestrator_detail::clamp01( smoothedGazeBlend01_ );

		// 6. Calm-Rest spontaneous beat scheduler.
		const bool calmAndFree = ( outAtt.presence == ThreatPresenceLevel::CalmRest ) &&
								 !ioIntent.crouchHeld && !ioIntent.blockHeld &&
								 ( ioIntent.combatRequest == CombatRequestKind::None ) &&
								 !ioIntent.jumpPressed && !ioIntent.dodgePressed &&
								 !ioIntent.traversalPressed;
		outBeat = calmRest_.step( calmAndFree, ctx.hasInspectableItem, dt );
		outAtt.fidgetTriggeredThisTick = outBeat.triggeredThisTick;
		outAtt.fidgetVariantIndex = outBeat.activeGestureId;
	}

	// Stage 3: Traversal detection, per-limb physiological gating, posture/poise & ActionTimeline combat.
	void stage3TraversalExertionGatingAndCombat( const SceneQueryWorld& world,
												 const CharacterTickContext& ctx,
												 const AttentionAndPresenceState& att,
												 const FreeflowCombatContext& freeflow, float dt,
												 CharacterIntent& ioIntent,
												 TraversalDetectionResult& outTravRes,
												 TraversalOpportunity& outApprovedTraversal,
												 bool& outGatedByExertion,
												 engine::combat::ActionStepOutput& outCombat,
												 RootMotionOverride& outEffectiveRootMotion,
												 bool& outCombatWarpApplied ) noexcept {
		outApprovedTraversal = TraversalOpportunity{};
		outGatedByExertion = false;
		outCombat = engine::combat::ActionStepOutput{};
		outEffectiveRootMotion = ctx.rootMotion;
		outCombatWarpApplied = false;

		float legCap = 1.0f, leftArmCap = 1.0f, rightArmCap = 1.0f, gripCap = 1.0f;
		readPerLimbCapacities( legCap, leftArmCap, rightArmCap, gripCap );

		// 1. Live hang grip failure & pull-up arm gating from real limb capacities.
		if ( movement_.state().mode == MovementMode::Hanging &&
			 kineticFlow_.state().mode == ExtendedMovementMode::None ) {
			if ( gripCap < archetype_.perLimbGripMin01 ) {
				ioIntent.dropOrReleasePressed = true;
				outGatedByExertion = true;
			} else if ( ( ioIntent.climbVerticalAxis > 0.25f || ioIntent.jumpPressed ||
						  ioIntent.traversalPressed ) &&
						( leftArmCap < archetype_.perLimbHaulHandMin01 ||
						  rightArmCap < archetype_.perLimbHaulHandMin01 ) ) {
				ioIntent.climbVerticalAxis = std::min( ioIntent.climbVerticalAxis, 0.0f );
				ioIntent.jumpPressed = false;
				ioIntent.traversalPressed = false;
				outGatedByExertion = true;
			}
		}

		// 2. Environmental traversal detection via shared TraversalDetector.
		const V3 feetPos = currentFeetPosCm();
		const V3 curVel = currentVelocityCmS();
		const float curYaw = currentYawRad();
		const V2 fwdDir =
			( ioIntent.moveMagnitude01 > 0.10f )
				? orchestrator_detail::safeNormalize2D( ioIntent.moveWorldXY,
														V2{ std::cos( curYaw ), std::sin( curYaw ) } )
				: V2{ std::cos( curYaw ), std::sin( curYaw ) };

		const bool autoFlowVault = ( archetype_.agency.vaultPolicy == ParkourTriggerPolicy::AutoFlow ) &&
								   ( ioIntent.sprintHeld || ioIntent.moveMagnitude01 > 0.70f );
		const bool autoFlowLedge = ( archetype_.agency.ledgeCatchPolicy == ParkourTriggerPolicy::AutoFlow ) &&
								   ( movement_.state().mode == MovementMode::Airborne );

		TraversalQueryContext qctx{};
		qctx.feetPositionCm = feetPos;
		qctx.velocityCmS = curVel;
		qctx.forwardDirXY = fwdDir;
		qctx.yawRad = curYaw;
		qctx.currentMode = movement_.state().mode;
		qctx.handAvailability = ioIntent.handAvailability;
		qctx.collisionLayerMask = ctx.collisionLayerMask;
		qctx.wantDropToHang = ioIntent.dropOrReleasePressed ||
							  ( ctx.parkourVerticalIntent == ParkourVerticalIntent::ParkourDown );
		qctx.wantVaultOrClimb = ioIntent.traversalPressed ||
								( ctx.parkourVerticalIntent == ParkourVerticalIntent::ParkourUp ) ||
								autoFlowVault || autoFlowLedge;

		outTravRes = traversalDetector_.detect( world, bodySpec_, qctx );

		// 3. Evaluate traversal request against archetype capabilities, agency, and per-limb physiological floors.
		if ( outTravRes.found && kineticFlow_.state().mode == ExtendedMovementMode::None &&
			 ( movement_.state().mode == MovementMode::Grounded ||
			   movement_.state().mode == MovementMode::Crouched ||
			   movement_.state().mode == MovementMode::Airborne ) ) {
			const TraversalOpportunity& cand = outTravRes.best;
			bool capabilityAllowed = false;
			bool triggerAllowed = false;
			bool limbAllowed = true;

			switch ( cand.kind ) {
				case TraversalOpportunityKind::Vault: {
					capabilityAllowed = archetype_.capabilities.canVault;
					triggerAllowed = ioIntent.traversalPressed ||
									 ( ctx.parkourVerticalIntent == ParkourVerticalIntent::ParkourUp ) ||
									 autoFlowVault;
					float requiredHandCap = std::min( leftArmCap, rightArmCap );
					if ( cand.vaultHand == VaultHandedness::LeftHand ) {
						requiredHandCap = leftArmCap;
					} else if ( cand.vaultHand == VaultHandedness::RightHand ) {
						requiredHandCap = rightArmCap;
					}
					limbAllowed = ( legCap >= archetype_.perLimbVaultMin01 ) &&
								  ( requiredHandCap >= archetype_.perLimbVaultMin01 );
					break;
				}
				case TraversalOpportunityKind::Mantle: {
					capabilityAllowed = archetype_.capabilities.canMantle;
					triggerAllowed = ioIntent.traversalPressed ||
									 ( ctx.parkourVerticalIntent == ParkourVerticalIntent::ParkourUp ) ||
									 autoFlowVault;
					limbAllowed = ( legCap >= archetype_.perLimbHaulLegMin01 ) &&
								  ( std::min( leftArmCap, rightArmCap ) >= archetype_.perLimbHaulHandMin01 ) &&
								  ( gripCap >= archetype_.perLimbGripMin01 );
					break;
				}
				case TraversalOpportunityKind::LedgeCatch:
				case TraversalOpportunityKind::LedgeDropToHang: {
					capabilityAllowed = archetype_.capabilities.canLedgeHang;
					triggerAllowed = ( cand.kind == TraversalOpportunityKind::LedgeDropToHang )
										 ? qctx.wantDropToHang
										 : ( ioIntent.traversalPressed || autoFlowLedge );
					limbAllowed = ( gripCap >= archetype_.perLimbGripMin01 ) &&
								  ( std::min( leftArmCap, rightArmCap ) >=
									archetype_.perLimbHaulHandMin01 * 0.85f );
					break;
				}
				case TraversalOpportunityKind::LadderMountBottom:
				case TraversalOpportunityKind::LadderMountTop:
				case TraversalOpportunityKind::LadderAirCatch: {
					capabilityAllowed = archetype_.capabilities.canClimbLadder;
					triggerAllowed = ioIntent.traversalPressed || ioIntent.interactPressed ||
									 ( cand.kind == TraversalOpportunityKind::LadderAirCatch && autoFlowLedge );
					limbAllowed = ( gripCap >= archetype_.perLimbGripMin01 ) &&
								  ( legCap >= archetype_.perLimbVaultMin01 );
					break;
				}
				case TraversalOpportunityKind::DropOff:
				case TraversalOpportunityKind::None:
					break;
			}

			if ( capabilityAllowed && triggerAllowed ) {
				if ( limbAllowed ) {
					outApprovedTraversal = cand;
				} else {
					outGatedByExertion = true;
				}
			}
		}

		// 4. Posture/poise recovery & deflect timing window.
		posture_.deflectSucceededThisTick = pendingDeflectEvent_;
		pendingDeflectEvent_ = false;
		posture_.guardBreakTriggeredThisTick = false;

		const bool blockRisingEdge = ioIntent.blockHeld && !prevBlockHeld_;
		if ( !posture_.guardBroken &&
			 ( ioIntent.combatRequest == CombatRequestKind::Parry || blockRisingEdge ) ) {
			posture_.deflectTimerSec = cfg_.deflectWindowSec;
		} else {
			posture_.deflectTimerSec = std::max( 0.0f, posture_.deflectTimerSec - dt );
		}
		prevBlockHeld_ = ioIntent.blockHeld;

		posture_.guarding =
			!posture_.guardBroken &&
			( ioIntent.blockHeld || ioIntent.combatRequest == CombatRequestKind::BlockHold );

		posture_.recoveryDelayTimerSec = std::max( 0.0f, posture_.recoveryDelayTimerSec - dt );
		if ( posture_.recoveryDelayTimerSec <= 0.0f && posture_.postureCurrent > 0.0f ) {
			const float fatigueScale = 1.0f - 0.50f * physiology_.state().wholeBodyFatigue01;
			const float guardBonus = posture_.guarding ? 1.25f : 1.0f;
			const float recDelta =
				cfg_.postureRecoveryPerSec * std::max( 0.25f, fatigueScale ) * guardBonus * dt;
			posture_.postureCurrent = std::max( 0.0f, posture_.postureCurrent - recDelta );
			if ( posture_.postureCurrent <= 1e-4f ) {
				posture_.postureCurrent = 0.0f;
				posture_.guardBroken = false;
			}
		}
		posture_.posture01 =
			orchestrator_detail::clamp01( posture_.postureCurrent / std::max( 1.0f, cfg_.postureMax ) );

		// 5. ActionTimeline combat input buffering, execution & motion warp.
		if ( bindings_.combatMoveSet != nullptr ) {
			const float combatArmCap = std::min( leftArmCap, rightArmCap );
			if ( ioIntent.combatRequest != CombatRequestKind::None && !posture_.guardBroken ) {
				const uint32_t moveId = combatMoveMap_.resolveMoveId( ioIntent.combatRequest );
				const engine::input::ActionId actionId =
					combatMoveMap_.resolveActionId( ioIntent.combatRequest );
				const uint8_t priority = ( ioIntent.combatRequest == CombatRequestKind::Parry ) ? 3u : 2u;
				if ( actionId != engine::input::kInvalidAction ) {
					(void)actionTimeline_.buffer().pushAction( actionId, timelineCfg_.defaultInputBufferSec,
															   priority );
				}
				const bool modeAllowsCombat =
					( kineticFlow_.state().mode == ExtendedMovementMode::None ) &&
					( movement_.state().mode == MovementMode::Grounded ||
					  movement_.state().mode == MovementMode::Crouched ||
					  movement_.state().mode == MovementMode::Airborne ||
					  movement_.state().mode == MovementMode::RootMotionLocked );
				if ( actionTimeline_.isIdle() && modeAllowsCombat &&
					 moveId != engine::combat::kInvalidMoveId ) {
					(void)actionTimeline_.startMove( moveId, *bindings_.combatMoveSet );
				}
			}

			outCombat = actionTimeline_.step( dt, 1.0f, *bindings_.combatMoveSet, combatArmCap );

			const bool timelineDeflect = engine::combat::hasWindowFlag(
				outCombat.activeWindowMask, engine::combat::ActionWindowKind::ParryDeflect );
			const bool timelineGuard = engine::combat::hasWindowFlag(
				outCombat.activeWindowMask, engine::combat::ActionWindowKind::Guard );
			posture_.deflectActive = ( posture_.deflectTimerSec > 0.0f ) || timelineDeflect;
			posture_.guarding = posture_.guarding || timelineGuard;

			if ( engine::combat::hasWindowFlag( outCombat.activeWindowMask,
												engine::combat::ActionWindowKind::MotionWarp ) ) {
				const bool hasWarpTarget = att.lockOnActive || freeflow.hasSoftLock;
				if ( hasWarpTarget ) {
					engine::combat::MotionWarpQuery wq{};
					wq.actorPosCm = feetPos;
					wq.actorYawRad = curYaw;
					wq.authoredRootDeltaCm =
						( ctx.rootMotion.translationAuthority01 > 0.0f )
							? ctx.rootMotion.deltaWorldCm
							: ( orchestrator_detail::forwardFromYaw( curYaw ) *
								( bodySpec_.jogSpeedCmS * dt ) );
					wq.authoredYawDeltaRad = ctx.rootMotion.deltaYawRad;
					wq.targetPosCm = att.lockOnActive ? att.lockedTargetPosCm : freeflow.softLockPosCm;
					wq.hasTarget = true;
					wq.groundNormal = movement_.state().groundNormal;
					wq.dtSec = dt;

					const engine::combat::MotionWarpResult wr =
						actionTimeline_.evaluateCurrentWarp( *bindings_.combatMoveSet, wq, timelineCfg_ );
					if ( wr.active ) {
						outEffectiveRootMotion.deltaWorldCm = wr.warpedRootDeltaCm;
						outEffectiveRootMotion.deltaYawRad = wr.warpedYawDeltaRad;
						outEffectiveRootMotion.translationAuthority01 =
							std::max( outEffectiveRootMotion.translationAuthority01, 1.0f );
						outEffectiveRootMotion.rotationAuthority01 =
							std::max( outEffectiveRootMotion.rotationAuthority01, 1.0f );
						outCombatWarpApplied = true;
					}
				}
			}
		} else {
			posture_.deflectActive = ( posture_.deflectTimerSec > 0.0f );
		}
	}

	// Stage 4: Unified Movement, Load-Balance & Kinetic Parkour Step + Dynamic Rigid Push Impulse.
	void stage4MovementKineticAndRigidPush( const SceneQueryWorld& world, const CharacterIntent& intent,
											const CharacterTickContext& ctx,
											const MovingPlatformMotion& platform,
											const TraversalOpportunity& approvedTraversal,
											const FreeflowCombatContext& freeflow,
											const RootMotionOverride& effectiveRootMotion,
											bool combatWarpApplied, float dt,
											CharacterMovementState& outMove,
											ExtendedKineticState& outKinetic,
											LoadBalanceState& outLoadBalance,
											bool& outPushedRigidBody ) noexcept {
		outPushedRigidBody = false;

		const V3 preFeetCm = currentFeetPosCm();
		const V3 preVelCmS = currentVelocityCmS();
		const float preYaw = currentYawRad();
		const V3 accelCmS2 = hasPrevVel_ ? ( ( preVelCmS - prevVelCmS_ ) * ( 1.0f / dt ) ) : V3{};

		float legCap = 1.0f, leftArmCap = 1.0f, rightArmCap = 1.0f, gripCap = 1.0f;
		readPerLimbCapacities( legCap, leftArmCap, rightArmCap, gripCap );

		// Advance owned LoadBalanceAndFootingSolver first so terrain drag & carried mass modulate movement.
		const LoadBalanceState lbPre =
			loadBalance_.step( bodySpec_, ctx.terrain, preVelCmS, accelCmS2, preYaw,
							   movement_.state().groundNormal, ctx.braceLeft01, ctx.braceRight01, dt );
		const float stepExertionCap01 =
			std::clamp( legCap * ( 0.50f + 0.50f * lbPre.effectiveSpeedScale01 ), 0.05f, 1.0f );

		const bool boostToggleEdge =
			ctx.boostFlightTogglePressed || ( ctx.boostHeld && !prevBoostHeld_ &&
											  archetype_.capabilities.canBoostFlight );
		prevBoostHeld_ = ctx.boostHeld;

		auto fillKineticInput = [&]( const CharacterMovementState& baseSnap,
									 bool syncFromBase ) noexcept -> ExtendedKineticInput {
			ExtendedKineticInput kin{};
			kin.intent = intent;
			kin.verticalIntent = ctx.parkourVerticalIntent;
			kin.terrain = ctx.terrain;
			kin.baseMovement = baseSnap;
			kin.syncFromBaseMovement = syncFromBase;
			kin.parkourFlowHeld = intent.sprintHeld || intent.traversalPressed;
			kin.slideOrProneHeld = ctx.slidePressed;
			kin.proneTogglePressed = ctx.proneTogglePressed;
			kin.skillRollPressed = intent.dodgePressed || intent.crouchTogglePressed || ctx.slidePressed;
			kin.quickTurn180Pressed = ctx.quickTurn180Pressed;
			kin.airDashPressed = intent.dashPressed && !baseSnap.grounded;
			kin.grapplePressed = ctx.grapplePressed;
			kin.grappleHeld = ctx.grappleHeld;
			kin.grappleZipRequested =
				ctx.grappleZipRequested ||
				( ctx.grapplePressed && ctx.parkourVerticalIntent == ParkourVerticalIntent::ParkourUp );
			kin.ziplineInteractPressed =
				ctx.ziplineInteractPressed || intent.traversalPressed || intent.interactPressed;
			kin.glideHeld = ctx.glideHeld;
			kin.boostFlightTogglePressed = boostToggleEdge;
			kin.boostHoverHeld = ctx.boostHeld;
			kin.quickBoostPressed = ctx.quickBoostPressed;
			kin.assaultBoostHeld = ctx.assaultBoostHeld;
			kin.verticalFlightAxis = ctx.verticalAxis;
			kin.actionTimingErrorSec = ctx.actionTimingErrorSec;
			kin.braceLeft01 = ctx.braceLeft01;
			kin.braceRight01 = ctx.braceRight01;
			kin.hasEnemyVaultTarget = freeflow.canEnemyVaultNow;
			kin.enemyVaultTargetPosCm = freeflow.enemyVaultTargetPosCm;
			kin.exertionCapacity01 = stepExertionCap01;
			kin.collisionLayerMask = ctx.collisionLayerMask;
			return kin;
		};

		const bool wasExtended = ( kineticFlow_.state().mode != ExtendedMovementMode::None );

		if ( !wasExtended ) {
			// Base CharacterMovementController owns capsule; step it first.
			CharacterMoveStepInput moveIn{};
			moveIn.intent = intent;
			moveIn.rootMotion = effectiveRootMotion;
			moveIn.platform = platform;
			if ( approvedTraversal.kind != TraversalOpportunityKind::None ) {
				moveIn.requestedTraversal = &approvedTraversal;
				moveIn.requestedLadder = traversalDetector_.findLadderById( approvedTraversal.surfaceId );
			}
			moveIn.exertionCapacity01 = stepExertionCap01;
			moveIn.collisionLayerMask = ctx.collisionLayerMask;
			moveIn.allowRootMotionLock = ctx.allowRootMotionLock || combatWarpApplied;

			// Carry over exit momentum cleanly on the first tick after leaving an extended parkour mode.
			if ( pendingLaunchVelocity_ ) {
				moveIn.rootMotion.deltaWorldCm = launchVelocityCmS_ * dt;
				moveIn.rootMotion.deltaYawRad = 0.0f;
				moveIn.rootMotion.translationAuthority01 = 1.0f;
				moveIn.rootMotion.rotationAuthority01 = 0.0f;
				moveIn.rootMotion.ignoreGravity = !launchGrounded_;
				moveIn.allowRootMotionLock = true;
				pendingLaunchVelocity_ = false;
			}

			(void)movement_.step( world, moveIn, dt );

			const ExtendedKineticInput kinIn = fillKineticInput( movement_.state(), true );
			outKinetic = kineticFlow_.step( world, archetype_, kinIn, dt, &traversalDetector_ );

			if ( outKinetic.mode != ExtendedMovementMode::None ) {
				outMove = movement_.state();
				outMove.feetPositionCm = outKinetic.feetPositionCm;
				outMove.velocityCmS = outKinetic.velocityCmS;
				outMove.yawRad = outKinetic.yawRad;
				outMove.currentRadiusCm = outKinetic.currentRadiusCm;
				outMove.currentHalfHeightCm = outKinetic.currentHalfHeightCm;
				outMove.grounded = ( outKinetic.mode == ExtendedMovementMode::Prone ||
									 outKinetic.mode == ExtendedMovementMode::Sliding );
				outMove.crouched = ( outKinetic.mode == ExtendedMovementMode::Prone ||
									 outKinetic.mode == ExtendedMovementMode::Sliding );
				outMove.mode = outMove.grounded ? MovementMode::Crouched : MovementMode::Airborne;
				outMove.mechanicalPowerDemandW = outKinetic.totalMetabolicPowerW;
				outMove.landedThisTick = false;
				outMove.hardLandedThisTick = false;
				outMove.jumpLaunchedThisTick = false;
			} else {
				const bool skillRollTriggered = ( outKinetic.landingImpactMitigation01 > 0.0f );
				const bool kineticOverlayTriggered =
					outKinetic.wallKickTriggeredThisTick || outKinetic.airDashTriggeredThisTick ||
					outKinetic.enemyVaultTriggeredThisTick || outKinetic.grappleReleaseBoostThisTick ||
					skillRollTriggered;
				if ( kineticOverlayTriggered ) {
					const CharacterMovementState preResetSnap = movement_.state();
					const bool stayGrounded =
						!outKinetic.wallKickTriggeredThisTick && !outKinetic.airDashTriggeredThisTick &&
						!outKinetic.grappleReleaseBoostThisTick &&
						( preResetSnap.grounded || outKinetic.enemyVaultTriggeredThisTick || skillRollTriggered );
					movement_.reset( outKinetic.feetPositionCm, outKinetic.yawRad, stayGrounded );
					if ( simd_length_squared( outKinetic.velocityCmS ) > 25.0f ) {
						pendingLaunchVelocity_ = true;
						launchVelocityCmS_ = outKinetic.velocityCmS;
						launchGrounded_ = stayGrounded;
					}
					outMove = movement_.state();
					outMove.velocityCmS = outKinetic.velocityCmS;
					if ( skillRollTriggered ) {
						outMove.landedThisTick = preResetSnap.landedThisTick;
						outMove.hardLandedThisTick = preResetSnap.hardLandedThisTick;
						outMove.landingImpactSpeedCmS = preResetSnap.landingImpactSpeedCmS;
					}
				} else {
					outMove = movement_.state();
					if ( outKinetic.quickTurn180Active || prevQuickTurn180Active_ ) {
						outMove.yawRad = outKinetic.yawRad;
						if ( !outKinetic.quickTurn180Active && prevQuickTurn180Active_ ) {
							const V3 keepVel = outMove.velocityCmS;
							const bool keepGrounded = outMove.grounded;
							movement_.reset( outMove.feetPositionCm, outKinetic.yawRad, keepGrounded );
							if ( simd_length_squared( keepVel ) > 25.0f ) {
								pendingLaunchVelocity_ = true;
								launchVelocityCmS_ = keepVel;
								launchGrounded_ = keepGrounded;
							}
						}
					}
				}
			}
			prevQuickTurn180Active_ = outKinetic.quickTurn180Active;
		} else {
			// KineticFlowEngine owns capsule motion (zero double-stepping).
			const ExtendedKineticInput kinIn = fillKineticInput( movement_.state(), false );
			outKinetic = kineticFlow_.step( world, archetype_, kinIn, dt, &traversalDetector_ );

			if ( outKinetic.mode == ExtendedMovementMode::None ) {
				// Clean exit back into CharacterMovementController with momentum handoff!
				const bool forcedAirborne = outKinetic.wallKickTriggeredThisTick ||
											outKinetic.grappleReleaseBoostThisTick ||
											outKinetic.airDashTriggeredThisTick ||
											( outKinetic.velocityCmS.z > 40.0f );
				const bool groundedExit =
					!forcedAirborne &&
					orchestrator_detail::isGroundedNearFeet( world, outKinetic.feetPositionCm,
															 bodySpec_.capsuleRadiusCm,
															 ctx.collisionLayerMask );
				movement_.reset( outKinetic.feetPositionCm, outKinetic.yawRad, groundedExit );
				if ( simd_length_squared( outKinetic.velocityCmS ) > 25.0f ) {
					pendingLaunchVelocity_ = true;
					launchVelocityCmS_ = outKinetic.velocityCmS;
					launchGrounded_ = groundedExit;
				}
				outMove = movement_.state();
				outMove.velocityCmS = outKinetic.velocityCmS;
			} else {
				outMove = movement_.state();
				outMove.feetPositionCm = outKinetic.feetPositionCm;
				outMove.velocityCmS = outKinetic.velocityCmS;
				outMove.yawRad = outKinetic.yawRad;
				outMove.currentRadiusCm = outKinetic.currentRadiusCm;
				outMove.currentHalfHeightCm = outKinetic.currentHalfHeightCm;
				outMove.grounded = ( outKinetic.mode == ExtendedMovementMode::Prone ||
									 outKinetic.mode == ExtendedMovementMode::Sliding );
				outMove.crouched = ( outKinetic.mode == ExtendedMovementMode::Prone ||
									 outKinetic.mode == ExtendedMovementMode::Sliding );
				outMove.mode = outMove.grounded ? MovementMode::Crouched : MovementMode::Airborne;
				outMove.mechanicalPowerDemandW = outKinetic.totalMetabolicPowerW;
				outMove.landedThisTick = false;
				outMove.hardLandedThisTick = false;
				outMove.jumpLaunchedThisTick = false;
			}
			prevQuickTurn180Active_ = outKinetic.quickTurn180Active;
		}

		// Reconcile load-balance snapshot cleanly.
		outLoadBalance = outKinetic.loadBalance;

		// Newton-3rd-law push coupling against dynamic rigid bodies in ParallelPhysicsWorld.
		if ( bindings_.rigidWorld != nullptr ) {
			const V3 postFeetCm = outMove.feetPositionCm;
			const V3 postVelCmS = outMove.velocityCmS;
			const V3 fwdFallback = orchestrator_detail::forwardFromYaw( outMove.yawRad );
			const bool hasMoveDir = intent.moveMagnitude01 > 0.10f;
			const V3 travelDirXY =
				hasMoveDir
					? orchestrator_detail::safeNormalizeXY(
						  V3{ intent.moveWorldXY.x, intent.moveWorldXY.y, 0.0f }, fwdFallback )
					: orchestrator_detail::safeNormalizeXY( preVelCmS, fwdFallback );

			const float desiredSpeedCmS =
				hasMoveDir ? ( ( intent.sprintHeld ? bodySpec_.runSpeedCmS : bodySpec_.jogSpeedCmS ) *
							   intent.moveMagnitude01 )
						   : orchestrator_detail::horizLength( preVelCmS );
			const float preAlongCmS = simd_dot( preVelCmS, travelDirXY );
			const float approachSpeedCmS = std::max( preAlongCmS, desiredSpeedCmS );

			if ( approachSpeedCmS > 15.0f ) {
				const float capR = std::max( 4.0f, outMove.currentRadiusCm );
				const float capH = std::max( 4.0f, outMove.currentHalfHeightCm );
				const float probeRadius = std::max( 2.0f, capR - 1.5f );
				const float stepDist = std::max(
					simd_length( V3{ postFeetCm.x - preFeetCm.x, postFeetCm.y - preFeetCm.y, 0.0f } ),
					approachSpeedCmS * dt );
				const float probeDist = stepDist + cfg_.rigidPushProbeMarginCm + 2.0f;
				const V3 probeOrigin = preFeetCm + V3{ 0.0f, 0.0f, capR + 0.55f * capH };

				const auto hit = world.sphereCastClosest( probeOrigin, probeRadius,
														  travelDirXY * probeDist, ctx.collisionLayerMask );
				if ( hit.hit && hit.colliderId != 0u ) {
					const uint32_t slot = bindings_.rigidWorld->findBodySlot( hit.colliderId );
					const auto& bodies = bindings_.rigidWorld->storage();
					if ( slot < bodies.count && !bodies.isStatic[slot] && !bodies.isKinematic[slot] &&
						 bodies.invMass[slot] > 0.0f ) {
						const float totalCharMassKg =
							std::max( 1.0f, bodySpec_.bodyMassKg + bodySpec_.carriedMassKg );
						const float bodyMassKg = bodies.massKg[slot];
						const float maxPushableKg = totalCharMassKg * cfg_.rigidMaxPushMassRatio;
						if ( bodyMassKg > 0.0f && bodyMassKg <= maxPushableKg ) {
							const V3 pushNormal = orchestrator_detail::safeNormalizeXY( -hit.normal, travelDirXY );
							const float vCharMps =
								std::max( simd_dot( preVelCmS, pushNormal ),
										  desiredSpeedCmS * std::max( 0.0f, simd_dot( travelDirXY, pushNormal ) ) ) *
								0.01f;
							const float vBodyMps = simd_dot( bodies.velocity( slot ), pushNormal );
							const float relSpeedMps = vCharMps - vBodyMps;
							if ( relSpeedMps > 0.05f ) {
								const float reducedMassKg =
									( totalCharMassKg * bodyMassKg ) / ( totalCharMassKg + bodyMassKg );
								const float maxImpulseNs = totalCharMassKg * 6.0f;
								const float impulseMagNs =
									std::min( maxImpulseNs,
											  reducedMassKg * relSpeedMps * cfg_.rigidPushImpulseScale );
								if ( impulseMagNs > 1e-3f ) {
									bindings_.rigidWorld->applyImpulse( slot, pushNormal * impulseMagNs,
																		hit.pointCm );
									outPushedRigidBody = true;
								}
							}
						}
					}
				}
			}
			prevVelCmS_ = postVelCmS;
			hasPrevVel_ = true;
		} else {
			prevVelCmS_ = outMove.velocityCmS;
			hasPrevVel_ = true;
		}
	}

	// Stage 5: Warp anchor emission, MultiAnchorMotionWarper plan, AnimGraph params, Trajectory/IK/Contacts.
	void stage5AnimationWarpingAndRiggingHandoff( const CharacterIntent& intent,
												  const CharacterMovementState& mv,
												  const ExtendedKineticState& kin,
												  const TraversalDetectionResult& travRes,
												  const AttentionAndPresenceState& att,
												  const PostureState& post, float dt,
												  ParkourRigContacts& outContacts,
												  TraversalHandoffContract& outHandoff,
												  uint32_t& outAnchorCount,
												  std::array<engine::animation::frontier::WarpAnchorSpec, 8>&
													  outAnchors ) noexcept {
		outContacts = kin.rigContacts;
		outHandoff = kin.handoff;
		outAnchorCount = 0u;

		// 1. Emit ordered WarpAnchorSpecs for active or best traversal opportunity.
		const bool inBaseTraversal =
			( mv.mode == MovementMode::Vaulting || mv.mode == MovementMode::Mantling ||
			  mv.mode == MovementMode::Hanging || mv.mode == MovementMode::Climbing );
		const TraversalOpportunity& anchorSource =
			inBaseTraversal ? mv.activeTraversal
							: ( travRes.found ? travRes.best : TraversalOpportunity{} );

		if ( anchorSource.kind != TraversalOpportunityKind::None ) {
			outAnchorCount = traversalDetector_.buildWarpAnchors(
				anchorSource, bindings_.rigMapping,
				std::span<engine::animation::frontier::WarpAnchorSpec>( outAnchors ) );
		}

		// Supplement rig contacts during active base traversal when kinetic engine is idle.
		if ( inBaseTraversal && kin.mode == ExtendedMovementMode::None ) {
			const TraversalOpportunity& opp = mv.activeTraversal;
			outContacts.wallContactNormal = opp.wallNormal;
			outContacts.pelvisArcPosCm = opp.clearanceApexCm;
			if ( opp.kind == TraversalOpportunityKind::Vault ) {
				outContacts.leftHandPosCm = opp.leftHandAnchorCm;
				outContacts.rightHandPosCm = opp.rightHandAnchorCm;
				outContacts.leftHandActive = ( opp.vaultHand == VaultHandedness::LeftHand ||
											   opp.vaultHand == VaultHandedness::TwoHanded );
				outContacts.rightHandActive = ( opp.vaultHand == VaultHandedness::RightHand ||
												opp.vaultHand == VaultHandedness::TwoHanded );
			} else {
				outContacts.leftHandPosCm = opp.leftHandAnchorCm;
				outContacts.rightHandPosCm = opp.rightHandAnchorCm;
				outContacts.leftHandActive = true;
				outContacts.rightHandActive = true;
			}
		}

		// Auto-prepare MultiAnchorMotionWarper upon entering a new traversal clip.
		const bool enteredNewTraversal =
			inBaseTraversal &&
			( mv.activeTraversal.kind != prevTraversalKind_ ||
			  mv.activeTraversal.surfaceId != prevTraversalSurfaceId_ ||
			  prevMovementMode_ != mv.mode );

		if ( enteredNewTraversal && bindings_.motionWarper != nullptr && bindings_.skeleton != nullptr &&
			 bindings_.activeTraversalClip != nullptr && bindings_.scratchWarpPose != nullptr &&
			 outAnchorCount > 0u ) {
			engine::animation::Transform startXform{};
			startXform.pos = mv.feetPositionCm;
			startXform.rot = engine::animation::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, mv.yawRad );
			startXform.scale = V3{ 1.0f, 1.0f, 1.0f };
			(void)bindings_.motionWarper->preparePlan(
				bindings_.skeleton, bindings_.activeTraversalClip, startXform,
				std::span<const engine::animation::frontier::WarpAnchorSpec>( outAnchors.data(),
																			  outAnchorCount ),
				*bindings_.scratchWarpPose, bindings_.rigMapping.rootBone,
				bindings_.rigMapping.leftFootBone, bindings_.rigMapping.rightFootBone );
		}

		// 2. Push normalized parameters & event triggers into attached AnimGraphInstance (0 string hashing).
		if ( bindings_.animGraph != nullptr ) {
			auto* g = bindings_.animGraph;
			const auto& p = bindings_.animParams;
			const float horizSpeed = orchestrator_detail::horizLength( mv.velocityCmS );
			const float speedNorm =
				orchestrator_detail::clamp01( horizSpeed / std::max( 1.0f, bodySpec_.dashSpeedCmS ) );

			g->setParam( p.speedNorm, speedNorm );
			g->setParam( p.moveAngleRad, mv.localMoveAngleRad );
			g->setParam( p.slopeRad, mv.groundSlopeRad );
			g->setParam( p.movementMode, static_cast<float>( static_cast<uint8_t>( mv.mode ) ) );
			g->setParam( p.extendedMode, static_cast<float>( static_cast<uint8_t>( kin.mode ) ) );
			g->setParam( p.gaitKind, static_cast<float>( static_cast<uint8_t>( mv.gait ) ) );
			g->setParam( p.grounded, mv.grounded ? 1.0f : 0.0f );
			g->setParam( p.crouched, mv.crouched ? 1.0f : 0.0f );
			g->setParam( p.prone, ( kin.mode == ExtendedMovementMode::Prone ) ? 1.0f : 0.0f );
			g->setParam( p.exertion01, physiology_.state().wholeBodyExertion01 );
			g->setParam( p.fatigue01, physiology_.state().wholeBodyFatigue01 );
			g->setParam( p.breathWave01, physiology_.state().breathWave01 );
			g->setParam( p.calmRestWeight01, att.calmRestWeight01 );
			g->setParam( p.vigilanceWeight01, att.vigilanceWeight01 );
			g->setParam( p.flowMomentum01, kin.flowMomentum01 );
			g->setParam( p.timingGrade,
						 static_cast<float>( static_cast<uint8_t>( kin.lastTimingGrade ) ) );
			g->setParam( p.spineBankRad, outContacts.spineBankRad );
			g->setParam( p.gazeYawRad, att.gazeYawLocalRad );
			g->setParam( p.gazePitchRad, att.gazePitchLocalRad );

			if ( mv.jumpLaunchedThisTick ) {
				g->fireTrigger( p.jumpTrigger );
			}
			if ( mv.landedThisTick ) {
				g->fireTrigger( p.landTrigger );
			}
			if ( mv.hardLandedThisTick ) {
				g->fireTrigger( p.hardLandTrigger );
			}
			if ( mv.mode == MovementMode::Dodging && prevMovementMode_ != MovementMode::Dodging ) {
				g->fireTrigger( p.dodgeTrigger );
			}
			if ( enteredNewTraversal || kin.modeChangedThisTick ) {
				g->fireTrigger( p.traversalTrigger );
			}
			if ( post.deflectSucceededThisTick ) {
				g->fireTrigger( p.deflectTrigger );
			}
			if ( att.fidgetTriggeredThisTick ) {
				g->fireTrigger( p.fidgetTrigger );
			}
		}

		// 3. Advance TrajectoryPredictor & reset FootContactLocker / TerrainIkSolver cleanly on ground exit.
		if ( bindings_.trajectoryPredictor != nullptr ) {
			const float targetSpeed =
				( intent.sprintHeld ? bodySpec_.runSpeedCmS : bodySpec_.jogSpeedCmS ) *
				intent.moveMagnitude01;
			const V2 desiredVelXY =
				( intent.moveMagnitude01 > 0.02f )
					? ( orchestrator_detail::safeNormalize2D(
							intent.moveWorldXY,
							V2{ std::cos( mv.yawRad ), std::sin( mv.yawRad ) } ) *
						targetSpeed )
					: V2{ 0.0f, 0.0f };
			const float desiredYaw =
				intent.hasExplicitFacing ? intent.desiredFacingYawRad : mv.yawRad;
			if ( tickIndex_ == 1u ) {
				bindings_.trajectoryPredictor->reset( V2{ mv.feetPositionCm.x, mv.feetPositionCm.y },
													  V2{ mv.velocityCmS.x, mv.velocityCmS.y }, mv.yawRad );
			}
			bindings_.trajectoryPredictor->advance( desiredVelXY, desiredYaw, dt );
		}

		const bool leftGroundedSurface =
			( prevGrounded_ && !mv.grounded ) ||
			( kin.mode != ExtendedMovementMode::None && kin.mode != ExtendedMovementMode::Prone &&
			  kin.mode != ExtendedMovementMode::Sliding && prevExtendedMode_ != kin.mode );
		if ( leftGroundedSurface ) {
			if ( bindings_.footLocker != nullptr ) {
				bindings_.footLocker->reset();
			}
			if ( bindings_.terrainIk != nullptr ) {
				bindings_.terrainIk->reset();
			}
		}

		prevGrounded_ = mv.grounded;
		prevMovementMode_ = mv.mode;
		prevExtendedMode_ = kin.mode;
		prevTraversalKind_ = inBaseTraversal ? mv.activeTraversal.kind : TraversalOpportunityKind::None;
		prevTraversalSurfaceId_ = inBaseTraversal ? mv.activeTraversal.surfaceId : 0u;
	}

	// Stage 6: Single PhysiologyExertion step + PoweredRig + Balance + FacialRig + Haptics synthesis.
	void stage6ExertionPoweredRigFacialAndHaptics( const CharacterIntent& intent,
												  const CharacterTickContext& ctx,
												  const CharacterMovementState& mv,
												  const ExtendedKineticState& kin,
												  ExtendedMovementMode preStepExtendedMode,
												  const LoadBalanceState& lb,
												  const ParkourRigContacts& contacts,
												  const AttentionAndPresenceState& att,
												  const PostureState& post,
												  const engine::combat::ActionStepOutput& combatOut,
												  float dt, float& outTorqueScale01,
												  engine::input::ControllerHapticOutput& outHaptics,
												  bool& outFootstepPulse ) noexcept {
		// 1. Assemble per-compartment metabolic & eccentric braking wattage [Legs, LeftArm, RightArm, CoreGrip].
		std::array<float, kCanonicalCompartmentCount> metW{ 0.0f, 0.0f, 0.0f, 0.0f };
		std::array<float, kCanonicalCompartmentCount> eccW{ 0.0f, 0.0f, 0.0f, 0.0f };

		// Only attribute base CharacterMovementController power when KineticFlowEngine is not owning motion.
		const float basePowerW =
			( kin.mode == ExtendedMovementMode::None ) ? std::max( 0.0f, mv.mechanicalPowerDemandW ) : 0.0f;
		switch ( mv.mode ) {
			case MovementMode::Hanging:
				metW[kCompCoreGrip] += basePowerW * 0.55f;
				metW[kCompLeftArm] += basePowerW * 0.225f;
				metW[kCompRightArm] += basePowerW * 0.225f;
				break;
			case MovementMode::Climbing:
			case MovementMode::Mantling:
				metW[kCompLegs] += basePowerW * 0.40f;
				metW[kCompLeftArm] += basePowerW * 0.20f;
				metW[kCompRightArm] += basePowerW * 0.20f;
				metW[kCompCoreGrip] += basePowerW * 0.20f;
				break;
			case MovementMode::Vaulting: {
				metW[kCompLegs] += basePowerW * 0.45f;
				metW[kCompCoreGrip] += basePowerW * 0.15f;
				const float armShare = basePowerW * 0.40f;
				if ( mv.activeTraversal.vaultHand == VaultHandedness::LeftHand ) {
					metW[kCompLeftArm] += armShare;
				} else if ( mv.activeTraversal.vaultHand == VaultHandedness::RightHand ) {
					metW[kCompRightArm] += armShare;
				} else {
					metW[kCompLeftArm] += armShare * 0.5f;
					metW[kCompRightArm] += armShare * 0.5f;
				}
				break;
			}
			case MovementMode::Grounded:
			case MovementMode::Crouched:
			case MovementMode::Airborne:
			case MovementMode::Dodging:
			case MovementMode::RootMotionLocked:
			case MovementMode::RagdollRecovery:
				metW[kCompLegs] += basePowerW * 0.85f;
				metW[kCompCoreGrip] += basePowerW * 0.15f;
				break;
		}

		// Merge kinetic parkour & load-balance power without double-counting base leg locomotion.
		if ( kin.mode != ExtendedMovementMode::None ) {
			metW[kCompLegs] += std::max( 0.0f, contacts.legPowerW );
			metW[kCompLeftArm] += std::max( 0.0f, contacts.leftArmPowerW );
			metW[kCompRightArm] += std::max( 0.0f, contacts.rightArmPowerW );
			metW[kCompCoreGrip] += std::max( 0.0f, contacts.gripPowerW );
		} else {
			metW[kCompLegs] = std::max( metW[kCompLegs], std::max( 0.0f, contacts.legPowerW ) );
			metW[kCompLeftArm] = std::max( metW[kCompLeftArm], std::max( 0.0f, contacts.leftArmPowerW ) );
			metW[kCompRightArm] = std::max( metW[kCompRightArm], std::max( 0.0f, contacts.rightArmPowerW ) );
			metW[kCompCoreGrip] = std::max( metW[kCompCoreGrip], std::max( 0.0f, contacts.gripPowerW ) );
		}
		const float loadExtraW = std::max( 0.0f, lb.extraMetabolicPowerW );
		metW[kCompLegs] += loadExtraW * 0.70f;
		metW[kCompCoreGrip] += loadExtraW * 0.30f;

		// Combat timeline exertion wattage (bounded instantaneous burst on startup + continuous swing curve).
		if ( combatOut.exertionDelta > 0.0f ) {
			const float combatPowerW = std::min(
				2400.0f, ( combatOut.exertionDelta / std::max( dt, 1e-3f ) ) * cfg_.combatExertionScaleW );
			metW[kCompRightArm] += combatPowerW * 0.45f;
			metW[kCompLeftArm] += combatPowerW * 0.20f;
			metW[kCompCoreGrip] += combatPowerW * 0.20f;
			metW[kCompLegs] += combatPowerW * 0.15f;
		}
		if ( post.guarding ) {
			metW[kCompLeftArm] += 12.0f;
			metW[kCompRightArm] += 14.0f;
			metW[kCompCoreGrip] += 10.0f;
		}

		// Eccentric braking power (landing absorption, downhill heel-braking, hard stops).
		const float totalMassKg = std::max( 1.0f, bodySpec_.bodyMassKg + bodySpec_.carriedMassKg );
		if ( mv.landedThisTick && mv.landingImpactSpeedCmS > 80.0f ) {
			const float vImpactMps = mv.landingImpactSpeedCmS * 0.01f;
			const float unmitigated = 1.0f - orchestrator_detail::clamp01( kin.landingImpactMitigation01 );
			const float impactEnergyJ = 0.5f * totalMassKg * vImpactMps * vImpactMps * unmitigated;
			eccW[kCompLegs] += std::min( 2600.0f, impactEnergyJ / 0.14f );
		}
		if ( lb.downhillSkidding ) {
			const float speedMps = orchestrator_detail::horizLength( mv.velocityCmS ) * 0.01f;
			eccW[kCompLegs] += totalMassKg * speedMps * 3.5f;
		}

		// Advance ONE single PhysiologyExertionSystem ONCE per tick!
		engine::biomechanics::PhysiologyStepInput physIn{};
		physIn.env = ctx.physiologyEnv;
		physIn.env.autonomicThreat01 =
			std::max( orchestrator_detail::clamp01( physIn.env.autonomicThreat01 ), att.threatLevel01 );
		if ( physiology_.compartmentCount() == kCanonicalCompartmentCount ) {
			physIn.compartmentMetabolicPowerW = std::span<const float>( metW );
			physIn.compartmentEccentricPowerW = std::span<const float>( eccW );
		} else {
			physIn.globalExternalPowerW = metW[0] + metW[1] + metW[2] + metW[3] + eccW[0] * 0.35f;
		}
		physiology_.step( physIn, dt );
		syncPhysiologyOutputsIntoResult();

		// Refresh current-tick physiology parameters in AnimGraphInstance so animation sees zero 1-frame lag.
		if ( bindings_.animGraph != nullptr ) {
			bindings_.animGraph->setParam( bindings_.animParams.exertion01,
										   lastResult_.physiology.wholeBodyExertion01 );
			bindings_.animGraph->setParam( bindings_.animParams.fatigue01,
										   lastResult_.physiology.wholeBodyFatigue01 );
			bindings_.animGraph->setParam( bindings_.animParams.breathWave01,
										   lastResult_.physiology.breathWave01 );
		}

		// 2. Fatigue-scaled PoweredAnimationRig & EuphoriaBalanceController synchronization.
		const float meanLimbCap = 0.25f * ( lastResult_.legCapacity01 + lastResult_.leftArmCapacity01 +
											lastResult_.rightArmCapacity01 + lastResult_.gripCapacity01 );
		float torqueScale = ( 1.0f - 0.50f * lastResult_.physiology.wholeBodyFatigue01 ) *
							( 0.45f + 0.55f * meanLimbCap );
		if ( post.guardBroken ) {
			torqueScale *= 0.65f;
		}
		outTorqueScale01 = std::clamp( torqueScale, 0.20f, 1.0f );

		if ( bindings_.poweredRig != nullptr && bindings_.poweredRig->isInitialized() ) {
			bindings_.poweredRig->setGlobalEffortScale( outTorqueScale01 );
			bindings_.poweredRig->setSlickGroundFactor(
				std::max( lb.tractionSlip01, orchestrator_detail::clamp01( ctx.terrain.wetness01 ) * 0.50f ) );
			bindings_.poweredRig->setStanceEnabled( mv.grounded &&
													kin.mode == ExtendedMovementMode::None &&
													mv.mode != MovementMode::RagdollRecovery );
		}

		if ( bindings_.balanceController != nullptr ) {
			const auto regime = bindings_.balanceController->regime();
			if ( ( regime == engine::physics::ragdoll::frontier::BalanceRegime::FallBracing ||
				   regime == engine::physics::ragdoll::frontier::BalanceRegime::Limp ) &&
				 mv.mode != MovementMode::RagdollRecovery ) {
				movement_.enterRagdollRecovery();
			}
		}

		// 3. Optional FacialRigSystem gaze, blink, breathing & threat-expression coupling.
		if ( bindings_.facialRig != nullptr && bindings_.facialInputScratch != nullptr &&
			 bindings_.facialOutputScratch != nullptr ) {
			using engine::rigging::frontier::FacsActionUnit;
			auto& fin = *bindings_.facialInputScratch;
			fin.clearAus();

			const float liveExert01 = std::max( lastResult_.physiology.wholeBodyExertion01,
												lastResult_.physiology.wholeBodyFatigue01 );
			fin.targetGazeYawDeg = att.gazeYawLocalRad * orchestrator_detail::kRadToDeg;
			fin.targetGazePitchDeg = att.gazePitchLocalRad * orchestrator_detail::kRadToDeg;
			fin.headAngularVelDegPerSec =
				V2{ mv.angularVelocityRadS * orchestrator_detail::kRadToDeg, 0.0f };
			fin.exertion01 = liveExert01;
			fin.enableRestingMicroSaccades = ( att.presence == ThreatPresenceLevel::CalmRest ||
											   att.presence == ThreatPresenceLevel::Attentive );
			fin.enableSpontaneousBlink = true;
			fin.triggerManualBlink = false;

			const auto& fa = lastResult_.facialAutonomic;
			const float browTension =
				std::max( fa.browTension01 * 0.65f, att.vigilanceWeight01 * 0.55f );
			fin.setSymmetric( FacsActionUnit::AU4_BrowLowerer, browTension );
			fin.setSymmetric( FacsActionUnit::AU7_LidTightener, att.vigilanceWeight01 * 0.45f );
			fin.setSymmetric( FacsActionUnit::AU43_EyesClosed, fa.eyelidFatigueDroop01 * 0.35f );
			fin.setSymmetric( FacsActionUnit::AU38_NostrilDilator, fa.nostrilFlare01 );
			fin.setSymmetric( FacsActionUnit::AU25_LipsPart, fa.mouthBreathOpen01 );
			fin.setSymmetric( FacsActionUnit::AU26_JawDrop, fa.mouthBreathOpen01 * 0.55f );

			const float closedMouthFactor = 1.0f - fa.mouthBreathOpen01;
			if ( post.guarding || !actionTimeline_.isIdle() ) {
				fin.setSymmetric( FacsActionUnit::AU23_LipTightener, 0.45f * closedMouthFactor );
				fin.bilabialClosureCmd = 0.35f * closedMouthFactor;
			} else {
				fin.bilabialClosureCmd = 0.0f;
			}

			bindings_.facialRig->evaluate( fin, dt, *bindings_.facialOutputScratch );
		}

		// 4. Automatic ControllerHapticOutput synthesis (footsteps, landing, deflect, wall-kick, grapple, fatigue).
		outHaptics = engine::input::ControllerHapticOutput{};
		outHaptics.targetDeviceId = ctx.hapticDeviceId;
		outFootstepPulse = false;

		float lowMotor = 0.0f;
		float highMotor = 0.0f;
		float leftTrigMotor = 0.0f;
		float rightTrigMotor = 0.0f;

		// Footsteps via stride-distance phase accumulator while running/walking/wall-running.
		const float horizSpeedCmS = orchestrator_detail::horizLength( mv.velocityCmS );
		const bool canStep =
			( ( mv.grounded && kin.mode == ExtendedMovementMode::None ) ||
			  kin.mode == ExtendedMovementMode::WallRunningLeft ||
			  kin.mode == ExtendedMovementMode::WallRunningRight ) &&
			horizSpeedCmS > 30.0f;
		if ( canStep ) {
			const float standHCm = 2.0f * ( bodySpec_.standingHalfHeightCm + bodySpec_.capsuleRadiusCm );
			const float strideLenCm = std::clamp( 0.42f * standHCm + 0.06f * horizSpeedCmS, 55.0f, 155.0f );
			strideDistanceAccumCm_ += horizSpeedCmS * dt;
			if ( strideDistanceAccumCm_ >= strideLenCm ) {
				strideDistanceAccumCm_ = std::fmod( strideDistanceAccumCm_, strideLenCm );
				outFootstepPulse = true;
				const float speedFrac = orchestrator_detail::clamp01(
					horizSpeedCmS / std::max( 1.0f, bodySpec_.runSpeedCmS ) );
				const float footAmp = cfg_.footstepHapticGain * ( 0.35f + 0.65f * speedFrac );
				lowMotor = std::max( lowMotor, footAmp * 0.65f );
				highMotor = std::max( highMotor, footAmp );
				if ( nextFootIsRight_ ) {
					rightTrigMotor = std::max( rightTrigMotor, footAmp * 0.55f );
				} else {
					leftTrigMotor = std::max( leftTrigMotor, footAmp * 0.55f );
				}
				nextFootIsRight_ = !nextFootIsRight_;
			}
		} else {
			strideDistanceAccumCm_ = 0.0f;
		}

		// Landing impact (mitigated cleanly by Skill-Roll).
		if ( mv.landedThisTick ) {
			const float impactFrac = orchestrator_detail::clamp01(
				mv.landingImpactSpeedCmS / std::max( 100.0f, movement_.config().hardLandingSpeedCmS ) );
			const float unmitigated = 1.0f - orchestrator_detail::clamp01( kin.landingImpactMitigation01 );
			const float landAmp = cfg_.hardLandHapticGain * impactFrac * ( 0.25f + 0.75f * unmitigated );
			lowMotor = std::max( lowMotor, landAmp );
			highMotor = std::max( highMotor, landAmp * ( mv.hardLandedThisTick ? 0.85f : 0.45f ) );
		}

		// Deflect / parry clash impulse.
		if ( post.deflectSucceededThisTick || pendingDeflectHaptic_ ) {
			highMotor = std::max( highMotor, cfg_.deflectHapticGain );
			lowMotor = std::max( lowMotor, cfg_.deflectHapticGain * 0.65f );
			rightTrigMotor = std::max( rightTrigMotor, cfg_.deflectHapticGain * 0.85f );
			pendingDeflectHaptic_ = false;
		}

		// Wall-kick, air-dash, quick-boost & grapple tactile snaps.
		if ( kin.wallKickTriggeredThisTick ) {
			lowMotor = std::max( lowMotor, cfg_.wallKickHapticGain * 0.80f );
			highMotor = std::max( highMotor, cfg_.wallKickHapticGain );
			if ( preStepExtendedMode == ExtendedMovementMode::WallRunningLeft ) {
				leftTrigMotor = std::max( leftTrigMotor, cfg_.wallKickHapticGain );
			} else {
				rightTrigMotor = std::max( rightTrigMotor, cfg_.wallKickHapticGain );
			}
		}
		if ( kin.airDashTriggeredThisTick || kin.quickBoostTriggeredThisTick ||
			 kin.grappleReleaseBoostThisTick ) {
			lowMotor = std::max( lowMotor, cfg_.wallKickHapticGain * 0.75f );
			highMotor = std::max( highMotor, cfg_.wallKickHapticGain * 0.90f );
		}
		if ( kin.modeChangedThisTick &&
			 ( kin.mode == ExtendedMovementMode::GrappleSwinging ||
			   kin.mode == ExtendedMovementMode::GrappleZipping ||
			   kin.mode == ExtendedMovementMode::Ziplining ) ) {
			lowMotor = std::max( lowMotor, 0.32f );
			highMotor = std::max( highMotor, 0.58f );
		}

		// High-exertion / low-capacity heartbeat pulse driven by live cardiac frequency.
		const float fatigueDriver = std::max( lastResult_.physiology.wholeBodyExertion01,
											  lastResult_.physiology.wholeBodyFatigue01 );
		if ( fatigueDriver >= cfg_.lowExertionPulseThreshold01 ) {
			const float hrHz = std::clamp( lastResult_.physiology.heartRateBpm / 60.0f, 0.8f, 3.6f );
			lowExertionPulsePhaseRad_ =
				std::fmod( lowExertionPulsePhaseRad_ + orchestrator_detail::kTwoPi * hrHz * dt,
						   orchestrator_detail::kTwoPi );
			const float excess = orchestrator_detail::clamp01(
				( fatigueDriver - cfg_.lowExertionPulseThreshold01 ) /
				std::max( 0.05f, 1.0f - cfg_.lowExertionPulseThreshold01 ) );
			// Asymmetric double cardiac beat waveform (lub-dub).
			const float lub = std::max( 0.0f, std::sin( lowExertionPulsePhaseRad_ ) );
			const float dub = std::max( 0.0f, std::sin( lowExertionPulsePhaseRad_ - 1.05f ) ) * 0.60f;
			const float beatPeak = std::max( lub, dub );
			const float beatSq = beatPeak * beatPeak;
			const float beatEnv = beatSq * beatSq;
			lowMotor = std::max( lowMotor, beatEnv * excess * 0.42f );
		}

		// DualSense adaptive trigger resistance profiles.
		float leftResist = 0.0f;
		float rightResist = 0.0f;
		if ( post.guarding ) {
			leftResist = std::max( leftResist, 0.35f + 0.50f * post.posture01 );
		}
		if ( ctx.braceLeft01 > 0.01f ) {
			leftResist = std::max( leftResist, orchestrator_detail::clamp01( ctx.braceLeft01 ) * 0.65f );
		}
		if ( kin.mode == ExtendedMovementMode::GrappleSwinging ||
			 kin.mode == ExtendedMovementMode::GrappleZipping ) {
			leftResist = std::max( leftResist, 0.55f );
		}
		if ( ctx.braceRight01 > 0.01f ) {
			rightResist = std::max( rightResist, orchestrator_detail::clamp01( ctx.braceRight01 ) * 0.65f );
		}
		if ( intent.sprintHeld || mv.mode == MovementMode::Climbing || mv.mode == MovementMode::Hanging ||
			 !actionTimeline_.isIdle() ) {
			rightResist = std::max( rightResist,
									fatigueDriver * 0.45f + lb.instability01 * 0.30f );
		}

		outHaptics.lowFreqMotor01 = orchestrator_detail::clamp01( lowMotor );
		outHaptics.highFreqMotor01 = orchestrator_detail::clamp01( highMotor );
		outHaptics.leftTriggerMotor01 = orchestrator_detail::clamp01( leftTrigMotor );
		outHaptics.rightTriggerMotor01 = orchestrator_detail::clamp01( rightTrigMotor );
		outHaptics.leftTriggerResistance01 = orchestrator_detail::clamp01( leftResist );
		outHaptics.rightTriggerResistance01 = orchestrator_detail::clamp01( rightResist );
		outHaptics.leftTriggerStartPos01 = ( outHaptics.leftTriggerResistance01 > 0.01f ) ? 0.15f : 0.0f;
		outHaptics.rightTriggerStartPos01 = ( outHaptics.rightTriggerResistance01 > 0.01f ) ? 0.20f : 0.0f;
		const bool anyHaptic =
			( outHaptics.lowFreqMotor01 > 0.005f || outHaptics.highFreqMotor01 > 0.005f ||
			  outHaptics.leftTriggerMotor01 > 0.005f || outHaptics.rightTriggerMotor01 > 0.005f );
		outHaptics.durationSec = anyHaptic ? 0.06f : 0.0f;
	}

public:
	CharacterControllerOrchestrator() {
		bodySpec_ = archetype_.deriveBodySpec();
	}

	// ---- Zero-Boilerplate Initialization Overloads ----

	// Loads all 6 Engine configs directly from ConfigRegistry and pre-allocates all workspaces
	// so steady-state tick(...) allocates strictly 0 bytes.
	engine::core::ConfigResult<engine::fx::Unit>
	initialize( engine::core::ConfigRegistry& registry,
				const CharacterArchetypeProfile& profile = CharacterArchetypeProfile::agileDancer(),
				uint32_t physiologyCompartments = kCanonicalCompartmentCount ) {
		auto orchCfg = CharacterControllerOrchestratorConfig::loadDefaultConfig( registry );
		if ( !orchCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( orchCfg ).error() );
		}
		auto moveCfg = CharacterMovementControllerConfig::loadDefaultConfig( registry );
		if ( !moveCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( moveCfg ).error() );
		}
		auto travCfg = TraversalDetectorConfig::loadDefaultConfig( registry );
		if ( !travCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( travCfg ).error() );
		}
		auto kinCfg = KineticParkourAndFlowConfig::loadDefaultConfig( registry );
		if ( !kinCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( kinCfg ).error() );
		}
		auto physCfg = engine::biomechanics::PhysiologyExertionConfig::loadDefaultConfig( registry );
		if ( !physCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( physCfg ).error() );
		}
		auto tlCfg = engine::combat::ActionTimelineConfig::loadDefaultConfig( registry );
		if ( !tlCfg ) {
			return engine::core::configErr<engine::fx::Unit>( std::move( tlCfg ).error() );
		}

		initializeDirect( *orchCfg.value(), *moveCfg.value(), *travCfg.value(), *kinCfg.value(),
						  *physCfg.value(), *tlCfg.value(), profile, physiologyCompartments );
		return engine::core::configOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	// Convenience overload taking an explicit orchestrator config + profile with default engine sub-configs.
	void initialize( const CharacterControllerOrchestratorConfig& cfg,
					 const CharacterArchetypeProfile& profile = CharacterArchetypeProfile::agileDancer(),
					 uint32_t physiologyCompartments = kCanonicalCompartmentCount ) {
		initializeDirect( cfg, CharacterMovementControllerConfig{}, TraversalDetectorConfig{},
						  KineticParkourAndFlowConfig{}, engine::biomechanics::PhysiologyExertionConfig{},
						  engine::combat::ActionTimelineConfig{}, profile, physiologyCompartments );
	}

	// Explicit direct initialization accepting every Engine subsystem config without ConfigRegistry I/O.
	void initializeDirect( const CharacterControllerOrchestratorConfig& cfg,
						   const CharacterMovementControllerConfig& moveCfg,
						   const TraversalDetectorConfig& travCfg,
						   const KineticParkourAndFlowConfig& kinCfg,
						   const engine::biomechanics::PhysiologyExertionConfig& physCfg,
						   const engine::combat::ActionTimelineConfig& timelineCfg,
						   const CharacterArchetypeProfile& profile,
						   uint32_t physiologyCompartments = kCanonicalCompartmentCount ) {
		cfg_ = cfg;
		baseMoveCfg_ = moveCfg;
		archetype_ = profile;
		timelineCfg_ = timelineCfg;

		refreshBodyAndDerivedMovement();
		const ScrewCcdAndSceneQueriesConfig physQueryCfg{};
		movement_.reserveWorkspace( physQueryCfg );

		traversalDetector_.setConfig( travCfg );
		kineticFlow_.configure( kinCfg );
		kineticFlow_.reserveWorkspace( physQueryCfg );
		loadBalance_.configure( kinCfg );

		calmRest_.configure( cfg_.calmRestFirstBeatPauseSec, cfg_.calmRestBeatBlendInSec,
							 cfg_.calmRestBeatInterruptDecaySec );

		const uint32_t compCount = std::max( 1u, physiologyCompartments );
		const float perCompMuscleKg =
			std::max( 0.05f, ( 0.40f * std::max( 5.0f, bodySpec_.bodyMassKg ) ) / static_cast<float>( compCount ) );
		physiology_.initialize( physCfg, bodySpec_.bodyMassKg, compCount, perCompMuscleKg );

		actionTimeline_.configure( timelineCfg_ );
		actionTimeline_.stopMove();

		reset( V3{}, 0.0f, true );
		initialized_ = true;
	}

	// Resets actor pose, velocity, traversal, posture, lock-on, and calm-rest state cleanly.
	// Preserves live exertion state unless `resetExertion == true`.
	void reset( V3 feetPosCm, float yawRad = 0.0f, bool grounded = true,
				bool resetExertion = false ) noexcept {
		const float wrappedYaw = orchestrator_detail::wrapAnglePi( yawRad );
		movement_.reset( feetPosCm, wrappedYaw, grounded );
		kineticFlow_.reset( feetPosCm, V3{}, wrappedYaw );
		loadBalance_.reset();
		calmRest_.reset();
		actionTimeline_.stopMove();
		actionTimeline_.buffer().clear();

		lockedTargetId_ = 0u;
		lockOnLosLostTimerSec_ = 0.0f;
		threatLevel01_ = 0.0f;
		timeSinceLastThreatSec_ = 60.0f;
		timeInCalmRestSec_ = 0.0f;
		smoothedGazeYawRad_ = 0.0f;
		smoothedGazePitchRad_ = 0.0f;
		smoothedGazeBlend01_ = 0.0f;

		posture_ = PostureState{};
		prevBlockHeld_ = false;
		pendingDeflectEvent_ = false;
		pendingDeflectHaptic_ = false;

		prevVelCmS_ = V3{};
		hasPrevVel_ = false;
		prevGrounded_ = grounded;
		prevMovementMode_ = movement_.state().mode;
		prevExtendedMode_ = ExtendedMovementMode::None;
		prevTraversalKind_ = TraversalOpportunityKind::None;
		prevTraversalSurfaceId_ = 0u;
		pendingLaunchVelocity_ = false;
		launchVelocityCmS_ = V3{};
		launchGrounded_ = grounded;
		prevBoostHeld_ = false;
		prevQuickTurn180Active_ = false;

		strideDistanceAccumCm_ = 0.0f;
		lowExertionPulsePhaseRad_ = 0.0f;
		nextFootIsRight_ = false;
		tickIndex_ = 0u;

		if ( resetExertion ) {
			const uint32_t compCount = std::max( 1u, physiology_.compartmentCount() );
			const float perCompMuscleKg = std::max(
				0.05f, ( 0.40f * std::max( 5.0f, bodySpec_.bodyMassKg ) ) / static_cast<float>( compCount ) );
			physiology_.initialize( physiology_.config(), bodySpec_.bodyMassKg, compCount, perCompMuscleKg );
		}

		if ( bindings_.footLocker != nullptr ) {
			bindings_.footLocker->reset();
		}
		if ( bindings_.terrainIk != nullptr ) {
			bindings_.terrainIk->reset();
		}
		if ( bindings_.trajectoryPredictor != nullptr ) {
			bindings_.trajectoryPredictor->reset( V2{ feetPosCm.x, feetPosCm.y }, V2{ 0.0f, 0.0f }, wrappedYaw );
		}
		if ( bindings_.balanceController != nullptr ) {
			bindings_.balanceController->reset();
		}

		lastResult_ = CharacterTickResult{};
		lastResult_.movement = movement_.state();
		lastResult_.kinetic = kineticFlow_.state();
		lastResult_.loadBalance = loadBalance_.state();
		syncPhysiologyOutputsIntoResult();
	}

	// ---- Live Archetype, Agency & Response-Mode Modifiers (Zero Allocation) ----

	void setArchetype( const CharacterArchetypeProfile& profile ) noexcept {
		archetype_ = profile;
		refreshBodyAndDerivedMovement();
	}

	void setParkourAgency( const ParkourAgencyProfile& agency ) noexcept {
		archetype_.agency = agency;
	}

	void setLocomotionResponseMode( LocomotionResponseMode mode ) noexcept {
		archetype_.responseMode = mode;
		refreshBodyAndDerivedMovement();
	}

	// ---- Live Station-Change Exertion Serialization (Delegates to PhysiologyExertionSystem) ----

	[[nodiscard]] size_t requiredExertionSerializedBytes() const noexcept {
		return physiology_.requiredSerializedBytes();
	}

	[[nodiscard]] size_t serializeExertionState( std::span<uint8_t> outBuf ) const noexcept {
		size_t bytesWritten = 0u;
		if ( !physiology_.serializeStateInto( std::as_writable_bytes( outBuf ), bytesWritten ) ) {
			return 0u;
		}
		return bytesWritten;
	}

	[[nodiscard]] bool deserializeExertionState( std::span<const uint8_t> inBuf ) noexcept {
		try {
			if ( !physiology_.restoreStateFrom( std::as_bytes( inBuf ) ) ) {
				return false;
			}
			syncPhysiologyOutputsIntoResult();
			return true;
		} catch ( ... ) {
			return false;
		}
	}

	// ---- Combat Hit Resolution Against Active Deflect / Guard / Posture ----

	[[nodiscard]] IncomingHitResolution applyIncomingHit( float rawPostureDamage,
														  bool unblockable = false ) noexcept {
		IncomingHitResolution res{};
		const float dmg = std::max( 0.0f, orchestrator_detail::sanitizeFinite( rawPostureDamage, 0.0f ) );
		posture_.recoveryDelayTimerSec = cfg_.postureRecoveryDelaySec;

		if ( !unblockable && posture_.deflectActive && !posture_.guardBroken ) {
			res.perfectDeflected = true;
			res.appliedPostureDamage = dmg * cfg_.perfectDeflectPostureDamageRatio;
			// Perfect deflect never breaks the defender's own posture cap.
			posture_.postureCurrent =
				std::min( std::max( 0.0f, cfg_.postureMax - 0.5f ),
						  posture_.postureCurrent + res.appliedPostureDamage );
			posture_.lastDeflectWasPerfect = true;
			posture_.deflectSucceededThisTick = true;
			pendingDeflectEvent_ = true;
			pendingDeflectHaptic_ = true;
			actionTimeline_.notifyParryConfirmed();
		} else if ( !unblockable && posture_.guarding && !posture_.guardBroken ) {
			res.guarded = true;
			res.appliedPostureDamage = dmg;
			posture_.postureCurrent = std::min( cfg_.postureMax, posture_.postureCurrent + dmg );
			posture_.lastDeflectWasPerfect = false;
			if ( posture_.postureCurrent >= cfg_.postureMax ) {
				posture_.guardBroken = true;
				posture_.guardBreakTriggeredThisTick = true;
				res.guardBroken = true;
			}
		} else {
			res.appliedPostureDamage = dmg;
			posture_.postureCurrent = std::min( cfg_.postureMax, posture_.postureCurrent + dmg );
			posture_.lastDeflectWasPerfect = false;
			if ( posture_.postureCurrent >= cfg_.postureMax ) {
				posture_.guardBroken = true;
				posture_.guardBreakTriggeredThisTick = true;
				res.guardBroken = true;
			}
		}

		posture_.posture01 =
			orchestrator_detail::clamp01( posture_.postureCurrent / std::max( 1.0f, cfg_.postureMax ) );
		lastResult_.posture = posture_;
		return res;
	}

	// ---- Fixed-Order 6-Stage Deterministic Per-Tick Step (Zero Allocations, Lock-Free) ----

	const CharacterTickResult& tick( const SceneQueryWorld& world, const CharacterIntent& intent,
									 const CharacterTickContext& ctx, float dtSec ) noexcept {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return lastResult_;
		}
		const float dt = std::min( dtSec, 0.05f );
		++tickIndex_;
		lastResult_.tickIndex = tickIndex_;

		// Stage 1: Intent Normalization, Agency & Rigid Platform Sampling
		CharacterIntent workingIntent{};
		MovingPlatformMotion activePlatform{};
		stage1NormalizeIntentAndSamplePlatform( intent, ctx, dt, workingIntent, activePlatform );

		// Stage 2: Attention, FCS Hard-Lock, Freeflow Soft-Lock, Threat Presence & Calm-Rest Beats
		stage2AttentionLockOnFreeflowAndRest( world, ctx, dt, workingIntent, lastResult_.attention,
											  lastResult_.freeflow, lastResult_.calmRestBeat );

		// Stage 3: Traversal Detection, Per-Limb Exertion Gating, Posture/Poise & ActionTimeline Combat
		TraversalOpportunity approvedTraversal{};
		RootMotionOverride effectiveRootMotion{};
		bool combatWarpApplied = false;
		stage3TraversalExertionGatingAndCombat( world, ctx, lastResult_.attention, lastResult_.freeflow, dt,
												workingIntent, lastResult_.traversalOpportunities,
												approvedTraversal, lastResult_.traversalGatedByExertion,
												lastResult_.combatAction, effectiveRootMotion,
												combatWarpApplied );
		lastResult_.posture = posture_;

		// Stage 4: Unified Movement, Load-Balance & Kinetic Parkour Step + Dynamic Rigid Push Impulse
		stage4MovementKineticAndRigidPush( world, workingIntent, ctx, activePlatform, approvedTraversal,
										   lastResult_.freeflow, effectiveRootMotion, combatWarpApplied, dt,
										   lastResult_.movement, lastResult_.kinetic, lastResult_.loadBalance,
										   lastResult_.pushedDynamicRigidBodyThisTick );

		// Stage 5: Animation, Multi-Anchor Warping & Rigging Handoff
		const ExtendedMovementMode preStepExtendedMode = prevExtendedMode_;
		stage5AnimationWarpingAndRiggingHandoff( workingIntent, lastResult_.movement, lastResult_.kinetic,
												 lastResult_.traversalOpportunities, lastResult_.attention,
												 lastResult_.posture, dt, lastResult_.rigContacts,
												 lastResult_.handoff, lastResult_.activeWarpAnchorCount,
												 lastResult_.activeWarpAnchors );

		// Stage 6: Single PhysiologyExertion Step + Powered Rig + Balance + Facial Rig + Haptics
		stage6ExertionPoweredRigFacialAndHaptics( workingIntent, ctx, lastResult_.movement,
												  lastResult_.kinetic, preStepExtendedMode,
												  lastResult_.loadBalance, lastResult_.rigContacts,
												  lastResult_.attention, lastResult_.posture,
												  lastResult_.combatAction, dt,
												  lastResult_.poweredRigTorqueScale01, lastResult_.haptics,
												  lastResult_.footstepPulseThisTick );

		return lastResult_;
	}

	// ---- Clean Accessors ----

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const CharacterControllerOrchestratorConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const CharacterArchetypeProfile& archetype() const noexcept { return archetype_; }
	[[nodiscard]] const CharacterBodySpec& bodySpec() const noexcept { return bodySpec_; }
	[[nodiscard]] const CharacterTickResult& lastResult() const noexcept { return lastResult_; }

	[[nodiscard]] CharacterMovementController& movement() noexcept { return movement_; }
	[[nodiscard]] const CharacterMovementController& movement() const noexcept { return movement_; }

	[[nodiscard]] TraversalDetector& traversalDetector() noexcept { return traversalDetector_; }
	[[nodiscard]] const TraversalDetector& traversalDetector() const noexcept { return traversalDetector_; }

	[[nodiscard]] KineticFlowEngine& kineticFlow() noexcept { return kineticFlow_; }
	[[nodiscard]] const KineticFlowEngine& kineticFlow() const noexcept { return kineticFlow_; }

	[[nodiscard]] LoadBalanceAndFootingSolver& loadBalance() noexcept { return loadBalance_; }
	[[nodiscard]] const LoadBalanceAndFootingSolver& loadBalance() const noexcept { return loadBalance_; }

	[[nodiscard]] CalmRestBeatScheduler& calmRest() noexcept { return calmRest_; }
	[[nodiscard]] const CalmRestBeatScheduler& calmRest() const noexcept { return calmRest_; }

	[[nodiscard]] engine::biomechanics::PhysiologyExertionSystem& physiology() noexcept { return physiology_; }
	[[nodiscard]] const engine::biomechanics::PhysiologyExertionSystem& physiology() const noexcept {
		return physiology_;
	}

	[[nodiscard]] engine::combat::ActionTimelineInstance& actionTimeline() noexcept { return actionTimeline_; }
	[[nodiscard]] const engine::combat::ActionTimelineInstance& actionTimeline() const noexcept {
		return actionTimeline_;
	}

	[[nodiscard]] CharacterSubsystemBindings& bindings() noexcept { return bindings_; }
	[[nodiscard]] const CharacterSubsystemBindings& bindings() const noexcept { return bindings_; }

	[[nodiscard]] CombatMoveMap& combatMoveMap() noexcept { return combatMoveMap_; }
	[[nodiscard]] const CombatMoveMap& combatMoveMap() const noexcept { return combatMoveMap_; }
};

} // namespace engine::character
