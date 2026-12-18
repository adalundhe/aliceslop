#pragma once

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::tracks {

// ============================================================================
// Smart Follow Framing, Predictive Multi-Whisker Anti-Occlusion,
// Survival-Horror OTS <-> First-Person Tension Camera & Precision Boss Lock-On
//
// Design invariants:
//  - Strictly opt-in (0 B overhead when unattached)
//  - World space: right-handed Z-up, centimetres (cm), exact OrraMetal parity
//  - Zero arbitrary caps (whisker count & group target count configured via JSON
//    and grow cleanly upward if exceeded)
//  - Zero steady-state heap allocations during per-frame evaluation
// ============================================================================

inline constexpr float kFollowPi = 3.14159265358979323846f;
inline constexpr float kFollowTwoPi = 6.28318530717958647692f;

namespace follow_detail {

[[nodiscard]] inline float wrapAngleRad( float angleRad ) noexcept {
	float a = std::fmod( angleRad + kFollowPi, kFollowTwoPi );
	if ( a < 0.0f ) {
		a += kFollowTwoPi;
	}
	return a - kFollowPi;
}

[[nodiscard]] inline float smootherstep01( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
}

[[nodiscard]] inline simd_float3 forwardFromYawPitch( float yawRad, float pitchRad ) noexcept {
	const float cp = std::cos( pitchRad );
	const float sp = std::sin( pitchRad );
	const float cy = std::cos( yawRad );
	const float sy = std::sin( yawRad );
	return simd_normalize( simd_float3{ cp * cy, cp * sy, sp } );
}

[[nodiscard]] inline simd_float3 rightFromForward( simd_float3 forwardDir ) noexcept {
	const simd_float3 upHint = ( std::abs( forwardDir.z ) > 0.9995f ) ? simd_float3{ 0.0f, 1.0f, 0.0f }
																	  : simd_float3{ 0.0f, 0.0f, 1.0f };
	return simd_normalize( simd_cross( upHint, forwardDir ) );
}

// Projects worldPointCm into pose NDC (x in [-1,+1] right, y in [-1,+1] up).
// Returns false if behind camera near plane.
[[nodiscard]] inline bool projectToNdc( const CameraPose& pose, float viewportAspect, simd_float3 worldPointCm,
										simd_float2& outNdc, float& outDepthCm ) noexcept {
	const simd_float3 rel = worldPointCm - pose.positionCm;
	const float zView = simd_dot( pose.forward(), rel );
	outDepthCm = zView;
	if ( zView <= std::max( pose.lens.nearPlaneCm, 0.1f ) ) {
		outNdc = simd_float2{ 0.0f, 0.0f };
		return false;
	}
	const float xView = simd_dot( pose.right(), rel );
	const float yView = simd_dot( pose.up(), rel );
	const float sx = pose.lens.horizontalFocalScale();
	const float sy = sx * std::max( viewportAspect, 0.1f );
	outNdc = simd_float2{ ( xView * sx ) / zView, ( yView * sy ) / zView };
	return true;
}

} // namespace follow_detail

// ============================================================================
// Mirrored Strict Configuration
// (Camera/TracksAndFollow/smart_follow_and_framing_config.json)
// ============================================================================
struct SmartFollowAndFramingConfig {
	struct FollowFramingConfig {
		float desiredArmLengthCm = 300.0f;
		float minArmLengthCm = 38.0f;
		float pivotHeightCm = 148.0f;
		float shoulderOffsetCm = 36.0f;
		float shoulderSwapOmega = 10.0f;
		float deadZoneNdcX = 0.12f;
		float deadZoneNdcY = 0.10f;
		float softZoneNdcX = 0.42f;
		float softZoneNdcY = 0.38f;
		float softZoneTrackingOmega = 9.0f;
		float hardEdgeTrackingOmega = 24.0f;
		float velocityLookAheadSec = 0.28f;
		float maxLookAheadCm = 95.0f;
		float lookAheadOmega = 6.0f;
		float slopePitchGain = 0.45f;
		float slopePitchMaxRad = 0.35f;
		float slopePitchOmega = 5.0f;
		float baseFocalLengthMm = 35.0f;
		float baseApertureFStop = 2.8f;
		float sensorWidthMm = 36.0f;
	};

	struct MultiWhiskerOcclusionConfig {
		uint32_t whiskerCount = 7u;
		float whiskerSpreadRad = 0.24f;
		float whiskerLateralOffsetCm = 22.0f;
		float whiskerVerticalOffsetCm = 18.0f;
		float probeRadiusCm = 15.0f;
		float thinObstacleGraceSec = 0.28f;
		float minOccluderWidthCm = 32.0f;
		float maxLateralSlideCm = 65.0f;
		float maxVerticalSlideCm = 35.0f;
		float slideOmega = 14.0f;
		float pullInOmega = 40.0f;
		float recoverOmega = 7.5f;
		float nearFadeStartCm = 85.0f;
		float nearFadeEndCm = 28.0f;
	};

	struct SurvivalHorrorConfig {
		float otsArmLengthCm = 135.0f;
		float otsShoulderRightCm = 44.0f;
		float otsPivotHeightCm = 154.0f;
		float otsFocalLengthMm = 45.0f;
		float fpEyeHeightCm = 164.0f;
		float fpEyeForwardCm = 8.0f;
		float fpFocalLengthMm = 28.0f;
		float perspectiveBlendOmega = 11.0f;
		float aimLagOmega = 14.0f;
		float aimLagMaxRad = 0.18f;
		float fearBreathingBaseHz = 0.28f;
		float fearBreathingMaxHz = 0.95f;
		float fearSwayPitchRad = 0.018f;
		float fearSwayYawRad = 0.014f;
		float fearDutchMaxRad = 0.065f;
		float corridorCompressWidthCm = 160.0f;
		float corridorMinShoulderScale = 0.25f;
		float cornerLeanOffsetCm = 42.0f;
		float cornerLeanRollRad = 0.11f;
		float cornerLeanOmega = 12.0f;
	};

	struct BossLockOnConfig {
		float baseArmLengthCm = 330.0f;
		float maxArmLengthCm = 760.0f;
		float cameraHeightOffsetCm = 175.0f;
		float frustumFillMargin = 0.78f;
		float maxYawRateRadPerSec = 3.2f;
		float maxPitchRateRadPerSec = 2.8f;
		float minPitchRad = -0.65f;
		float maxPitchRad = 0.85f;
		float overheadZenithConeRad = 0.42f;
		float strafeRecenterBias = 0.35f;
		float defaultPunchZoomMm = 10.0f;
		float defaultPunchPullCm = 48.0f;
		float defaultPunchDurationSec = 0.38f;
		float carriedMassRefKg = 60.0f;
		float carriedMassMaxSwayCm = 7.5f;
		float carriedMassMaxRollRad = 0.032f;
		float carriedMassStrideHz = 1.85f;
	};

	uint32_t maxGroupTargets = 8u;
	FollowFramingConfig followFraming{};
	MultiWhiskerOcclusionConfig multiWhiskerOcclusion{};
	SurvivalHorrorConfig survivalHorror{};
	BossLockOnConfig bossLockOn{};

	[[nodiscard]] static engine::core::ConfigResult<SmartFollowAndFramingConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SmartFollowAndFramingConfig cfg{};
		cfg.maxGroupTargets = r.requireUintAtLeast( "max_group_targets", 1u );

		r.requireObject( "follow_framing", [&]( engine::core::ConfigReader& f ) {
			cfg.followFraming.desiredArmLengthCm = f.requireFloat( "desired_arm_length_cm", 20.0f, 5000.0f );
			cfg.followFraming.minArmLengthCm = f.requireFloat( "min_arm_length_cm", 5.0f, 1000.0f );
			cfg.followFraming.pivotHeightCm = f.requireFloat( "pivot_height_cm", 0.0f, 1000.0f );
			cfg.followFraming.shoulderOffsetCm = f.requireFloat( "shoulder_offset_cm", 0.0f, 300.0f );
			cfg.followFraming.shoulderSwapOmega = f.requireFloat( "shoulder_swap_omega", 0.5f, 100.0f );
			cfg.followFraming.deadZoneNdcX = f.requireFloat( "dead_zone_ndc_x", 0.0f, 0.85f );
			cfg.followFraming.deadZoneNdcY = f.requireFloat( "dead_zone_ndc_y", 0.0f, 0.85f );
			cfg.followFraming.softZoneNdcX = f.requireFloat( "soft_zone_ndc_x", 0.01f, 0.98f );
			cfg.followFraming.softZoneNdcY = f.requireFloat( "soft_zone_ndc_y", 0.01f, 0.98f );
			cfg.followFraming.softZoneTrackingOmega =
				f.requireFloat( "soft_zone_tracking_omega", 0.5f, 100.0f );
			cfg.followFraming.hardEdgeTrackingOmega =
				f.requireFloat( "hard_edge_tracking_omega", 0.5f, 200.0f );
			cfg.followFraming.velocityLookAheadSec = f.requireFloat( "velocity_look_ahead_sec", 0.0f, 3.0f );
			cfg.followFraming.maxLookAheadCm = f.requireFloat( "max_look_ahead_cm", 0.0f, 1000.0f );
			cfg.followFraming.lookAheadOmega = f.requireFloat( "look_ahead_omega", 0.5f, 100.0f );
			cfg.followFraming.slopePitchGain = f.requireFloat( "slope_pitch_gain", 0.0f, 2.0f );
			cfg.followFraming.slopePitchMaxRad = f.requireFloat( "slope_pitch_max_rad", 0.0f, 1.2f );
			cfg.followFraming.slopePitchOmega = f.requireFloat( "slope_pitch_omega", 0.5f, 100.0f );
			cfg.followFraming.baseFocalLengthMm = f.requireFloat( "base_focal_length_mm", 12.0f, 600.0f );
			cfg.followFraming.baseApertureFStop = f.requireFloat( "base_aperture_fstop", 0.7f, 64.0f );
			cfg.followFraming.sensorWidthMm = f.requireFloat( "sensor_width_mm", 8.0f, 100.0f );
		} );

		r.requireObject( "multi_whisker_occlusion", [&]( engine::core::ConfigReader& w ) {
			cfg.multiWhiskerOcclusion.whiskerCount = w.requireUintAtLeast( "whisker_count", 3u );
			cfg.multiWhiskerOcclusion.whiskerSpreadRad = w.requireFloat( "whisker_spread_rad", 0.02f, 1.2f );
			cfg.multiWhiskerOcclusion.whiskerLateralOffsetCm =
				w.requireFloat( "whisker_lateral_offset_cm", 1.0f, 200.0f );
			cfg.multiWhiskerOcclusion.whiskerVerticalOffsetCm =
				w.requireFloat( "whisker_vertical_offset_cm", 1.0f, 200.0f );
			cfg.multiWhiskerOcclusion.probeRadiusCm = w.requireFloat( "probe_radius_cm", 1.0f, 150.0f );
			cfg.multiWhiskerOcclusion.thinObstacleGraceSec =
				w.requireFloat( "thin_obstacle_grace_sec", 0.0f, 5.0f );
			cfg.multiWhiskerOcclusion.minOccluderWidthCm =
				w.requireFloat( "min_occluder_width_cm", 2.0f, 300.0f );
			cfg.multiWhiskerOcclusion.maxLateralSlideCm =
				w.requireFloat( "max_lateral_slide_cm", 0.0f, 400.0f );
			cfg.multiWhiskerOcclusion.maxVerticalSlideCm =
				w.requireFloat( "max_vertical_slide_cm", 0.0f, 300.0f );
			cfg.multiWhiskerOcclusion.slideOmega = w.requireFloat( "slide_omega", 0.5f, 100.0f );
			cfg.multiWhiskerOcclusion.pullInOmega = w.requireFloat( "pull_in_omega", 1.0f, 200.0f );
			cfg.multiWhiskerOcclusion.recoverOmega = w.requireFloat( "recover_omega", 0.5f, 100.0f );
			cfg.multiWhiskerOcclusion.nearFadeStartCm = w.requireFloat( "near_fade_start_cm", 10.0f, 500.0f );
			cfg.multiWhiskerOcclusion.nearFadeEndCm = w.requireFloat( "near_fade_end_cm", 1.0f, 400.0f );
		} );

		r.requireObject( "survival_horror", [&]( engine::core::ConfigReader& s ) {
			cfg.survivalHorror.otsArmLengthCm = s.requireFloat( "ots_arm_length_cm", 25.0f, 1000.0f );
			cfg.survivalHorror.otsShoulderRightCm = s.requireFloat( "ots_shoulder_right_cm", -200.0f, 200.0f );
			cfg.survivalHorror.otsPivotHeightCm = s.requireFloat( "ots_pivot_height_cm", 0.0f, 500.0f );
			cfg.survivalHorror.otsFocalLengthMm = s.requireFloat( "ots_focal_length_mm", 12.0f, 600.0f );
			cfg.survivalHorror.fpEyeHeightCm = s.requireFloat( "fp_eye_height_cm", 50.0f, 400.0f );
			cfg.survivalHorror.fpEyeForwardCm = s.requireFloat( "fp_eye_forward_cm", -50.0f, 50.0f );
			cfg.survivalHorror.fpFocalLengthMm = s.requireFloat( "fp_focal_length_mm", 12.0f, 600.0f );
			cfg.survivalHorror.perspectiveBlendOmega =
				s.requireFloat( "perspective_blend_omega", 0.5f, 100.0f );
			cfg.survivalHorror.aimLagOmega = s.requireFloat( "aim_lag_omega", 0.5f, 100.0f );
			cfg.survivalHorror.aimLagMaxRad = s.requireFloat( "aim_lag_max_rad", 0.0f, 1.0f );
			cfg.survivalHorror.fearBreathingBaseHz = s.requireFloat( "fear_breathing_base_hz", 0.05f, 5.0f );
			cfg.survivalHorror.fearBreathingMaxHz = s.requireFloat( "fear_breathing_max_hz", 0.1f, 10.0f );
			cfg.survivalHorror.fearSwayPitchRad = s.requireFloat( "fear_sway_pitch_rad", 0.0f, 0.3f );
			cfg.survivalHorror.fearSwayYawRad = s.requireFloat( "fear_sway_yaw_rad", 0.0f, 0.3f );
			cfg.survivalHorror.fearDutchMaxRad = s.requireFloat( "fear_dutch_max_rad", 0.0f, 0.5f );
			cfg.survivalHorror.corridorCompressWidthCm =
				s.requireFloat( "corridor_compress_width_cm", 40.0f, 1000.0f );
			cfg.survivalHorror.corridorMinShoulderScale =
				s.requireFloat( "corridor_min_shoulder_scale", 0.0f, 1.0f );
			cfg.survivalHorror.cornerLeanOffsetCm = s.requireFloat( "corner_lean_offset_cm", 0.0f, 150.0f );
			cfg.survivalHorror.cornerLeanRollRad = s.requireFloat( "corner_lean_roll_rad", 0.0f, 0.5f );
			cfg.survivalHorror.cornerLeanOmega = s.requireFloat( "corner_lean_omega", 0.5f, 100.0f );
		} );

		r.requireObject( "boss_lock_on", [&]( engine::core::ConfigReader& b ) {
			cfg.bossLockOn.baseArmLengthCm = b.requireFloat( "base_arm_length_cm", 40.0f, 5000.0f );
			cfg.bossLockOn.maxArmLengthCm = b.requireFloat( "max_arm_length_cm", 40.0f, 10000.0f );
			cfg.bossLockOn.cameraHeightOffsetCm = b.requireFloat( "camera_height_offset_cm", 0.0f, 1000.0f );
			cfg.bossLockOn.frustumFillMargin = b.requireFloat( "frustum_fill_margin", 0.35f, 0.96f );
			cfg.bossLockOn.maxYawRateRadPerSec = b.requireFloat( "max_yaw_rate_rad_per_sec", 0.2f, 30.0f );
			cfg.bossLockOn.maxPitchRateRadPerSec = b.requireFloat( "max_pitch_rate_rad_per_sec", 0.2f, 30.0f );
			cfg.bossLockOn.minPitchRad = b.requireFloat( "min_pitch_rad", -1.45f, 0.0f );
			cfg.bossLockOn.maxPitchRad = b.requireFloat( "max_pitch_rad", 0.0f, 1.45f );
			cfg.bossLockOn.overheadZenithConeRad = b.requireFloat( "overhead_zenith_cone_rad", 0.05f, 1.2f );
			cfg.bossLockOn.strafeRecenterBias = b.requireFloat( "strafe_recenter_bias", 0.0f, 2.0f );
			cfg.bossLockOn.defaultPunchZoomMm = b.requireFloat( "default_punch_zoom_mm", 0.0f, 100.0f );
			cfg.bossLockOn.defaultPunchPullCm = b.requireFloat( "default_punch_pull_cm", 0.0f, 300.0f );
			cfg.bossLockOn.defaultPunchDurationSec =
				b.requireFloat( "default_punch_duration_sec", 0.05f, 3.0f );
			cfg.bossLockOn.carriedMassRefKg = b.requireFloat( "carried_mass_ref_kg", 1.0f, 500.0f );
			cfg.bossLockOn.carriedMassMaxSwayCm = b.requireFloat( "carried_mass_max_sway_cm", 0.0f, 50.0f );
			cfg.bossLockOn.carriedMassMaxRollRad = b.requireFloat( "carried_mass_max_roll_rad", 0.0f, 0.3f );
			cfg.bossLockOn.carriedMassStrideHz = b.requireFloat( "carried_mass_stride_hz", 0.2f, 10.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SmartFollowAndFramingConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<SmartFollowAndFramingConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SmartFollowAndFramingConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SmartFollowAndFramingConfig>(
			"Camera/TracksAndFollow/SmartFollowAndFraming" );
	}
};

// ============================================================================
// MultiWhiskerOcclusionSolver: Predictive Multi-Whisker Anti-Occlusion
//  - Configurable N whiskers (default 7, supports 5..9+ with 0 arbitrary caps)
//  - Thin-Obstacle / Lamppost Rejection (grace window + lateral span test)
//  - Predictive Lateral & Vertical Corner Slide (beats head-slam spring arms!)
//  - Near-Clip Subject Fade Signal (`subjectFadeAlpha` in [1..0])
//  - Zero steady-state heap allocations!
// ============================================================================
struct OcclusionSolveResult {
	simd_float3 resolvedEyeCm{ 0.0f, 0.0f, 150.0f };
	float effectiveArmLengthCm = 300.0f;
	float lateralSlideCm = 0.0f;
	float verticalSlideCm = 0.0f;
	float subjectFadeAlpha = 1.0f;
	bool thinObstacleRejected = false;
	bool centerHit = false;
	uint32_t leftBlockedCount = 0u;
	uint32_t rightBlockedCount = 0u;
	uint32_t whiskersFired = 0u;
};

class MultiWhiskerOcclusionSolver {
	struct WhiskerSpec {
		float lateralOriginScale = 0.0f;  // Multiplier on whiskerLateralOffsetCm
		float verticalOriginScale = 0.0f; // Multiplier on whiskerVerticalOffsetCm
		float yawSpreadScale = 0.0f;	  // Multiplier on whiskerSpreadRad (+right, -left)
		float pitchSpreadScale = 0.0f;	  // Multiplier on whiskerSpreadRad (+up, -down)
		int8_t lateralSide = 0;			  // -1 left, 0 center, +1 right
		int8_t verticalSide = 0;		  // -1 down, 0 center, +1 up
		bool isInnerFlank = false;		  // Used for thin-obstacle width rejection
	};

	SmartFollowAndFramingConfig::MultiWhiskerOcclusionConfig cfg_{};
	std::vector<WhiskerSpec> whiskers_{};
	[[nodiscard]] float subjectFade( float distance ) const noexcept {
		const float span = std::max( cfg_.nearFadeStartCm - cfg_.nearFadeEndCm, 1.f );
		return follow_detail::smootherstep01( ( distance - cfg_.nearFadeEndCm ) / span );
	}
	// Integrate the offset from the requested arm. Rounding a small recovery
	// step into the full arm length every tick can leave it permanently short.
	float armOffsetCm_ = 0.f;
	float requestedArmDistCm_ = 300.0f;
	float armVelCm_ = 0.0f;
	float currentLateralSlideCm_ = 0.0f;
	float lateralSlideVelCm_ = 0.0f;
	float currentVerticalSlideCm_ = 0.0f;
	float verticalSlideVelCm_ = 0.0f;
	float thinHitDurationSec_ = 0.0f;
	bool initialized_ = false;
	bool pendingReset_ = false;

	void rebuildWhiskerLayout() {
		const uint32_t count = std::max( cfg_.whiskerCount, 3u );
		whiskers_.clear();
		whiskers_.reserve( count );

		// Whisker 0: Center primary probe
		whiskers_.push_back( WhiskerSpec{ 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, false } );

		// Whiskers 1 & 2: Inner left / right flanking probes (sized to span minOccluderWidthCm)
		whiskers_.push_back( WhiskerSpec{ -1.0f, 0.0f, -0.35f, 0.0f, -1, 0, true } );
		whiskers_.push_back( WhiskerSpec{ +1.0f, 0.0f, +0.35f, 0.0f, +1, 0, true } );

		// Whiskers 3 & 4: Outer left / right predictive corner probes
		if ( count >= 5u ) {
			whiskers_.push_back( WhiskerSpec{ -1.25f, 0.0f, -1.0f, 0.0f, -1, 0, false } );
			whiskers_.push_back( WhiskerSpec{ +1.25f, 0.0f, +1.0f, 0.0f, +1, 0, false } );
		}

		// Whiskers 5 & 6: Upper / lower vertical clearance probes
		if ( count >= 7u ) {
			whiskers_.push_back( WhiskerSpec{ 0.0f, +1.0f, 0.0f, +0.75f, 0, +1, false } );
			whiskers_.push_back( WhiskerSpec{ 0.0f, -1.0f, 0.0f, -0.75f, 0, -1, false } );
		}

		// Whiskers 7 & 8: Upper-left / upper-right diagonal corner probes
		if ( count >= 9u ) {
			whiskers_.push_back( WhiskerSpec{ -0.9f, +0.8f, -0.75f, +0.60f, -1, +1, false } );
			whiskers_.push_back( WhiskerSpec{ +0.9f, +0.8f, +0.75f, +0.60f, +1, +1, false } );
		}

		// Arbitrary additional ring whiskers when user overrides whisker_count > 9
		const uint32_t built = static_cast<uint32_t>( whiskers_.size() );
		if ( count > built ) {
			const uint32_t extra = count - built;
			for ( uint32_t i = 0u; i < extra; ++i ) {
				const float theta =
					( static_cast<float>( i ) + 0.5f ) * ( kFollowTwoPi / static_cast<float>( extra ) );
				const float cx = std::cos( theta );
				const float sy = std::sin( theta );
				const int8_t latSide = ( cx < -0.2f ) ? int8_t( -1 ) : ( ( cx > 0.2f ) ? int8_t( +1 ) : 0 );
				const int8_t vertSide = ( sy < -0.2f ) ? int8_t( -1 ) : ( ( sy > 0.2f ) ? int8_t( +1 ) : 0 );
				whiskers_.push_back(
					WhiskerSpec{ cx * 1.1f, sy * 1.1f, cx * 0.9f, sy * 0.9f, latSide, vertSide, false } );
			}
		}
	}

public:
	MultiWhiskerOcclusionSolver() { rebuildWhiskerLayout(); }

	explicit MultiWhiskerOcclusionSolver(
		const SmartFollowAndFramingConfig::MultiWhiskerOcclusionConfig& cfg ) {
		configure( cfg );
	}

	void configure( const SmartFollowAndFramingConfig::MultiWhiskerOcclusionConfig& cfg ) {
		cfg_ = cfg;
		rebuildWhiskerLayout();
	}

	void reset( float initialArmDistCm ) noexcept {
		requestedArmDistCm_ = initialArmDistCm;
		armOffsetCm_ = 0.f;
		armVelCm_ = 0.0f;
		currentLateralSlideCm_ = 0.0f;
		lateralSlideVelCm_ = 0.0f;
		currentVerticalSlideCm_ = 0.0f;
		verticalSlideVelCm_ = 0.0f;
		thinHitDurationSec_ = 0.0f;
		pendingReset_ = true;
		initialized_ = true;
	}

	[[nodiscard]] uint32_t whiskerCount() const noexcept { return static_cast<uint32_t>( whiskers_.size() ); }
	// The final scene cast can impose a tighter limit than the whisker fan.
	// Rebase only the axial spring. Retain corner slide and thin-hit history.
	void acceptClearance( simd_float3 pivotCm, simd_float3 eyeCm, OcclusionSolveResult& contact,
						  bool commit ) noexcept {
		const float actual = simd_distance( eyeCm, pivotCm );
		const float proposed = contact.effectiveArmLengthCm;
		// A rail can raise the eye without shortening the arm. Allow for
		// roundoff at the absolute coordinates of the collision query.
		const float scale = std::max( proposed, simd_reduce_max( simd_abs( pivotCm ) ) );
		if ( commit && proposed > 0.f &&
			 proposed - actual > 4.f * std::numeric_limits<float>::epsilon() * scale ) {
			armOffsetCm_ = currentArmDistCm() * ( actual / proposed ) - requestedArmDistCm_;
			armVelCm_ = std::min( 0.f, armVelCm_ );
		}
		contact.effectiveArmLengthCm = actual;
		contact.resolvedEyeCm = eyeCm;
		contact.subjectFadeAlpha = subjectFade( actual );
	}

	[[nodiscard]] float currentArmDistCm() const noexcept { return requestedArmDistCm_ + armOffsetCm_; }
	[[nodiscard]] float currentLateralSlideCm() const noexcept { return currentLateralSlideCm_; }
	[[nodiscard]] float currentVerticalSlideCm() const noexcept { return currentVerticalSlideCm_; }

	[[nodiscard]] OcclusionSolveResult solve( simd_float3 pivotCm, simd_float3 desiredEyeCm,
											  simd_float3 rightDir, simd_float3 upDir, float minArmLengthCm,
											  float dtSec, const CameraCollisionQuery& collision ) noexcept {
		OcclusionSolveResult out{};
		const simd_float3 armVec = desiredEyeCm - pivotCm;
		const float desiredDist = simd_length( armVec );
		if ( desiredDist <= 1e-4f ) {
			out.resolvedEyeCm = desiredEyeCm;
			out.effectiveArmLengthCm = 0.0f;
			out.subjectFadeAlpha = 0.0f;
			return out;
		}
		const simd_float3 armDir = armVec / desiredDist;
		(void)minArmLengthCm;

		if ( !initialized_ ) {
			reset( desiredDist );
		}

		// Cast all configured whiskers with 0 heap allocations.
		const float innerOffset =
			std::max( cfg_.whiskerLateralOffsetCm, 0.5f * cfg_.minOccluderWidthCm + 2.0f );
		const float probeMaxDist = desiredDist + cfg_.probeRadiusCm;

		bool centerHit = false;
		float centerHitDist = probeMaxDist;
		bool innerLeftClear = true;
		bool innerRightClear = true;
		float innerLeftHitDist = probeMaxDist;
		float innerRightHitDist = probeMaxDist;

		float leftPressureSum = 0.0f;
		float rightPressureSum = 0.0f;
		float topPressureSum = 0.0f;
		float bottomPressureSum = 0.0f;
		uint32_t leftCount = 0u;
		uint32_t rightCount = 0u;
		uint32_t topCount = 0u;
		uint32_t bottomCount = 0u;
		uint32_t leftBlocked = 0u;
		uint32_t rightBlocked = 0u;

		for ( size_t i = 0u; i < whiskers_.size(); ++i ) {
			const WhiskerSpec& ws = whiskers_[i];
			const float latOff = ws.isInnerFlank ? ( ws.lateralOriginScale * innerOffset )
												 : ( ws.lateralOriginScale * cfg_.whiskerLateralOffsetCm );
			const float vertOff = ws.verticalOriginScale * cfg_.whiskerVerticalOffsetCm;
			const simd_float3 origin = pivotCm + rightDir * latOff + upDir * vertOff;

			const float yawAngle = ws.yawSpreadScale * cfg_.whiskerSpreadRad;
			const float pitchAngle = ws.pitchSpreadScale * cfg_.whiskerSpreadRad;
			const simd_float3 rayDir =
				simd_normalize( armDir + rightDir * std::tan( yawAngle ) + upDir * std::tan( pitchAngle ) );

			float hitDist = probeMaxDist;
			const bool hit = collision.raycast( origin, rayDir, probeMaxDist, hitDist );
			++out.whiskersFired;

			const float blockedFrac =
				hit ? std::clamp( 1.0f - ( hitDist - cfg_.probeRadiusCm ) / std::max( desiredDist, 1.0f ), 0.0f,
								  1.0f )
					: 0.0f;

			if ( i == 0u ) {
				centerHit = hit;
				if ( hit ) {
					centerHitDist = hitDist;
				}
			} else if ( ws.isInnerFlank && ws.lateralSide < 0 ) {
				if ( hit ) {
					innerLeftClear = false;
					innerLeftHitDist = hitDist;
				}
			} else if ( ws.isInnerFlank && ws.lateralSide > 0 ) {
				if ( hit ) {
					innerRightClear = false;
					innerRightHitDist = hitDist;
				}
			}

			if ( ws.lateralSide < 0 ) {
				++leftCount;
				leftPressureSum += blockedFrac;
				if ( hit ) {
					++leftBlocked;
				}
			} else if ( ws.lateralSide > 0 ) {
				++rightCount;
				rightPressureSum += blockedFrac;
				if ( hit ) {
					++rightBlocked;
				}
			}
			if ( ws.verticalSide > 0 ) {
				++topCount;
				topPressureSum += blockedFrac;
			} else if ( ws.verticalSide < 0 ) {
				++bottomCount;
				bottomPressureSum += blockedFrac;
			}
		}

		const float leftPressure =
			( leftCount > 0u ) ? ( leftPressureSum / static_cast<float>( leftCount ) ) : 0.0f;
		const float rightPressure =
			( rightCount > 0u ) ? ( rightPressureSum / static_cast<float>( rightCount ) ) : 0.0f;
		const float topPressure =
			( topCount > 0u ) ? ( topPressureSum / static_cast<float>( topCount ) ) : 0.0f;
		const float bottomPressure =
			( bottomCount > 0u ) ? ( bottomPressureSum / static_cast<float>( bottomCount ) ) : 0.0f;

		// 1. Thin-Obstacle / Lamppost Rejection:
		// If center hits, but both inner flanking probes pass cleanly past the obstacle
		// (clear or hitting substantially further behind it), ignore during grace window!
		bool thinRejected = false;
		if ( centerHit ) {
			const float clearanceMargin = cfg_.probeRadiusCm * 2.0f;
			const bool leftPassesPast =
				innerLeftClear || ( innerLeftHitDist > centerHitDist + clearanceMargin );
			const bool rightPassesPast =
				innerRightClear || ( innerRightHitDist > centerHitDist + clearanceMargin );
			if ( leftPassesPast && rightPassesPast ) {
				if ( dtSec > 0.0f ) {
					thinHitDurationSec_ += dtSec;
				}
				if ( thinHitDurationSec_ <= cfg_.thinObstacleGraceSec ) {
					thinRejected = true;
				}
			} else if ( dtSec > 0.0f ) {
				thinHitDurationSec_ = 0.0f;
			}
		} else if ( dtSec > 0.0f ) {
			thinHitDurationSec_ = 0.0f;
		}

		// 2. Predictive Lateral / Vertical Corner Slide:
		// Smoothly ramp slide targets from a gentle deadband [0.05..0.35] driven
		// continuously by pressure bias so whisker edge grazes never step-jump.
		float targetLateralSlide = 0.0f;
		if ( !thinRejected && cfg_.maxLateralSlideCm > 1e-3f ) {
			const float netLateralBias = leftPressure - rightPressure; // >0 => left blocked => slide right (+)
			const float absBias = std::abs( netLateralBias );
			if ( absBias > 0.05f ) {
				const float dirSign = ( netLateralBias >= 0.0f ) ? 1.0f : -1.0f;
				const float ramp = follow_detail::smootherstep01( ( absBias - 0.05f ) / 0.30f );
				const float mag = std::clamp( absBias * 1.45f, 0.0f, 1.0f );
				targetLateralSlide = dirSign * ramp * mag * cfg_.maxLateralSlideCm;
			}
		}

		float targetVerticalSlide = 0.0f;
		if ( !thinRejected && cfg_.maxVerticalSlideCm > 1e-3f ) {
			const float netVertBias = bottomPressure - topPressure; // >0 => floor close => lift up (+)
			const float absVertBias = std::abs( netVertBias );
			if ( absVertBias > 0.05f ) {
				const float vertSign = ( netVertBias >= 0.0f ) ? 1.0f : -1.0f;
				const float vertRamp = follow_detail::smootherstep01( ( absVertBias - 0.05f ) / 0.30f );
				const float vertMag = std::clamp( absVertBias * 1.25f, 0.0f, 1.0f );
				targetVerticalSlide = vertSign * vertRamp * vertMag * cfg_.maxVerticalSlideCm;
			}
		}

		// Preserve smoothed spring state on zero/non-positive dt redraws (never teleport!).
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring( currentLateralSlideCm_, lateralSlideVelCm_,
																targetLateralSlide, cfg_.slideOmega, dtSec );
			engine::camera::detail::stepCriticallyDampedSpring( currentVerticalSlideCm_, verticalSlideVelCm_,
																targetVerticalSlide, cfg_.slideOmega, dtSec );
		}

		// 3. Verify Slid Candidate Eye Position Against Collision Geometry!
		// Prevents wall clipping while continuously blending center vs slid clearance
		// across [0..15 cm] of slide so there is zero boundary chatter.
		const simd_float3 slideOffset = rightDir * currentLateralSlideCm_ + upDir * currentVerticalSlideCm_;
		const simd_float3 slidDesiredEye = desiredEyeCm + slideOffset;
		const simd_float3 slidArmVec = slidDesiredEye - pivotCm;
		const float slidDesiredDist = simd_length( slidArmVec );
		const simd_float3 slidArmDir = ( slidDesiredDist > 1e-4f ) ? ( slidArmVec / slidDesiredDist ) : armDir;

		float allowedDist = desiredDist;
		float safeDist = slidDesiredDist;
		if ( !thinRejected ) {
			float slidAllowed = desiredDist;
			float slidHitDist = slidDesiredDist + cfg_.probeRadiusCm;
			const bool slidHit = collision.raycast( pivotCm, slidArmDir, slidHitDist, slidHitDist );
			if ( slidHit ) {
				// Probe clearance is measured on the slid ray. The spring stores
				// axial reach, so its target must use the same projection.
				safeDist = std::clamp( slidHitDist - cfg_.probeRadiusCm, 0.0f, slidDesiredDist );
				slidAllowed = desiredDist * ( safeDist / std::max( slidDesiredDist, 1e-4f ) );
			}
			const float centerAllowed =
				centerHit ? std::clamp( centerHitDist - cfg_.probeRadiusCm, 0.0f, desiredDist ) : desiredDist;
			const float slideMagCm = std::hypot( currentLateralSlideCm_, currentVerticalSlideCm_ );
			const float slideBlend = follow_detail::smootherstep01( slideMagCm / 15.0f );
			const float blendedAllowed = centerAllowed + ( slidAllowed - centerAllowed ) * slideBlend;
			allowedDist = std::min( slidAllowed, blendedAllowed );
		}

		if ( dtSec > 0.0f ) {
			// The spring recovers from an obstruction. At full extension the
			// requested arm already contains the operator's zoom and must not
			// acquire a second time response from the collision solver.
			const float arm = currentArmDistCm();
			if ( allowedDist == desiredDist && ( arm == requestedArmDistCm_ || arm >= desiredDist ) ) {
				armOffsetCm_ = 0.f;
				armVelCm_ = 0.f;
			} else if ( allowedDist < arm ) {
				const float decay = std::exp( -std::max( cfg_.pullInOmega, 1.0f ) * dtSec );
				armOffsetCm_ = ( allowedDist - desiredDist ) + ( arm - allowedDist ) * decay;
				armVelCm_ *= decay;
			} else {
				// Preserve the physical reach when the operator changes the request.
				armOffsetCm_ += requestedArmDistCm_ - desiredDist;
				engine::camera::detail::stepCriticallyDampedSpring( armOffsetCm_, armVelCm_, allowedDist - desiredDist,
																	cfg_.recoverOmega, dtSec );
			}
			if ( armOffsetCm_ > 0.f ) {
				armOffsetCm_ = 0.f;
				armVelCm_ = std::min( 0.f, armVelCm_ );
			} else if ( armOffsetCm_ < -desiredDist ) {
				armOffsetCm_ = -desiredDist;
				armVelCm_ = std::max( 0.f, armVelCm_ );
			}
			requestedArmDistCm_ = desiredDist;
		}
		// The hard stop and spring use the same axial coordinate. A later
		// release must start at the visible stop, even on a narrow obstacle.
		if ( ( pendingReset_ || dtSec > 0.f ) && safeDist < slidDesiredDist && slidDesiredDist > 1.e-4f ) {
			const float limit = desiredDist * ( safeDist / slidDesiredDist );
			if ( currentArmDistCm() > limit ) {
				armOffsetCm_ = limit - requestedArmDistCm_;
				armVelCm_ = std::min( 0.f, armVelCm_ );
			}
		}
		pendingReset_ = false;
		const float armScale = currentArmDistCm() / std::max( desiredDist, 1e-4f );
		const float reach = std::min( slidDesiredDist * armScale, safeDist );
		const auto resolvedEye = reach == slidDesiredDist ? slidDesiredEye : pivotCm + slidArmDir * reach;
		const float effectiveDist = simd_length( resolvedEye - pivotCm );

		out.resolvedEyeCm = resolvedEye;
		out.effectiveArmLengthCm = effectiveDist;
		out.lateralSlideCm = currentLateralSlideCm_;
		out.verticalSlideCm = currentVerticalSlideCm_;
		out.subjectFadeAlpha = subjectFade( effectiveDist );
		out.thinObstacleRejected = thinRejected;
		out.centerHit = centerHit;
		out.leftBlockedCount = leftBlocked;
		out.rightBlockedCount = rightBlocked;
		return out;
	}
};

// ============================================================================
// ScreenSpaceFollowController: Dead-Zone / Soft-Zone Composition,
// Velocity Look-Ahead, Smooth Shoulder Swap & Slope Pitch Framing
// ============================================================================
struct SmartFollowInputs {
	simd_float3 subjectPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 subjectVelCmPerSec{ 0.0f, 0.0f, 0.0f };
	float yawRad = 0.0f;
	float pitchRad = -0.15f;
	float shoulderSide = 1.0f;	 // -1.0 = left shoulder, +1.0 = right shoulder
	float groundSlopeRad = 0.0f; // + uphill, - downhill
	float viewportAspect = 16.0f / 9.0f;
	CameraCollisionQuery collision{};
};

struct SmartFollowResult {
	CameraPose pose{};
	OcclusionSolveResult occlusion{};
	simd_float2 subjectNdc{ 0.0f, 0.0f };
	float activeShoulderSide = 1.0f;
	float activeSlopePitchBiasRad = 0.0f;
	bool insideDeadZone = false;
};

class ScreenSpaceFollowController {
	SmartFollowAndFramingConfig::FollowFramingConfig cfg_{};
	MultiWhiskerOcclusionSolver occlusion_{};
	simd_float3 trackedPivotCm_{ 0.0f, 0.0f, 148.0f };
	simd_float3 pivotVelCm_{ 0.0f, 0.0f, 0.0f };
	simd_float3 lookAheadOffsetCm_{ 0.0f, 0.0f, 0.0f };
	simd_float3 lookAheadVelCm_{ 0.0f, 0.0f, 0.0f };
	float currentShoulderSide_ = 1.0f;
	float shoulderSideVel_ = 0.0f;
	float currentSlopePitchBias_ = 0.0f;
	float slopePitchVel_ = 0.0f;
	CameraPose lastPose_{};
	bool initialized_ = false;

public:
	ScreenSpaceFollowController() = default;

	explicit ScreenSpaceFollowController( const SmartFollowAndFramingConfig& cfg ) { configure( cfg ); }

	void configure( const SmartFollowAndFramingConfig& cfg ) {
		cfg_ = cfg.followFraming;
		occlusion_.configure( cfg.multiWhiskerOcclusion );
	}

	void reset( simd_float3 subjectPosCm, float yawRad = 0.0f, float pitchRad = -0.15f,
				float shoulderSide = 1.0f ) noexcept {
		trackedPivotCm_ = subjectPosCm + simd_float3{ 0.0f, 0.0f, cfg_.pivotHeightCm };
		pivotVelCm_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		lookAheadOffsetCm_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		lookAheadVelCm_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		currentShoulderSide_ = std::clamp( shoulderSide, -1.0f, 1.0f );
		shoulderSideVel_ = 0.0f;
		currentSlopePitchBias_ = 0.0f;
		slopePitchVel_ = 0.0f;
		occlusion_.reset( cfg_.desiredArmLengthCm );

		const simd_float3 lookDir = follow_detail::forwardFromYawPitch( yawRad, pitchRad );
		const simd_float3 rightDir = follow_detail::rightFromForward( lookDir );
		const simd_float3 eye = trackedPivotCm_ + rightDir * ( currentShoulderSide_ * cfg_.shoulderOffsetCm ) -
								lookDir * cfg_.desiredArmLengthCm;
		CameraLens lens{ cfg_.baseFocalLengthMm,
						 cfg_.sensorWidthMm,
						 cfg_.baseApertureFStop,
						 cfg_.desiredArmLengthCm,
						 2.0f,
						 100000.0f };
		lastPose_ = CameraPose::lookAt( eye, trackedPivotCm_ + lookDir * 250.0f, lens );
		initialized_ = true;
	}

	[[nodiscard]] MultiWhiskerOcclusionSolver& occlusionSolver() noexcept { return occlusion_; }
	[[nodiscard]] const MultiWhiskerOcclusionSolver& occlusionSolver() const noexcept { return occlusion_; }

	[[nodiscard]] SmartFollowResult update( const SmartFollowInputs& in, float dtSec ) noexcept {
		SmartFollowResult out{};
		const simd_float3 rawPivot = in.subjectPosCm + simd_float3{ 0.0f, 0.0f, cfg_.pivotHeightCm };
		if ( !initialized_ ) {
			reset( in.subjectPosCm, in.yawRad, in.pitchRad, in.shoulderSide );
		}

		// 1. Velocity look-ahead spring
		simd_float3 rawLookAhead = in.subjectVelCmPerSec * cfg_.velocityLookAheadSec;
		const float laLen = simd_length( rawLookAhead );
		if ( laLen > cfg_.maxLookAheadCm && laLen > 1e-4f ) {
			rawLookAhead *= ( cfg_.maxLookAheadCm / laLen );
		}
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring3( lookAheadOffsetCm_, lookAheadVelCm_,
																 rawLookAhead, cfg_.lookAheadOmega, dtSec );
		} else {
			lookAheadOffsetCm_ = rawLookAhead;
		}

		// 2. Smooth shoulder swap & slope pitch bias
		const float targetShoulder = std::clamp( in.shoulderSide, -1.0f, 1.0f );
		const float targetSlopePitch = std::clamp( in.groundSlopeRad * cfg_.slopePitchGain,
												   -cfg_.slopePitchMaxRad, cfg_.slopePitchMaxRad );
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring( currentShoulderSide_, shoulderSideVel_,
																targetShoulder, cfg_.shoulderSwapOmega, dtSec );
			engine::camera::detail::stepCriticallyDampedSpring( currentSlopePitchBias_, slopePitchVel_,
																targetSlopePitch, cfg_.slopePitchOmega, dtSec );
		} else {
			currentShoulderSide_ = targetShoulder;
			currentSlopePitchBias_ = targetSlopePitch;
		}

		// 3. Screen-Space Dead-Zone & Soft-Zone Framing
		// Project the shoulder-anchored subject pivot into lastPose_ so the dead-zone
		// is centered on the character's authored resting screen position (even with OTS offset).
		const simd_float3 anchoredSubjectPivot =
			rawPivot + lastPose_.right() * ( currentShoulderSide_ * cfg_.shoulderOffsetCm );
		simd_float2 ndc{ 0.0f, 0.0f };
		float depthCm = cfg_.desiredArmLengthCm;
		const bool inFront =
			follow_detail::projectToNdc( lastPose_, in.viewportAspect, anchoredSubjectPivot, ndc, depthCm );
		const float absX = inFront ? std::abs( ndc.x ) : 2.0f;
		const float absY = inFront ? std::abs( ndc.y ) : 2.0f;
		const bool insideDead = ( absX <= cfg_.deadZoneNdcX ) && ( absY <= cfg_.deadZoneNdcY ) &&
								( simd_length( in.subjectVelCmPerSec ) < 1.0f );
		out.insideDeadZone = insideDead;

		auto zoneWeight = []( float absCoord, float deadZ, float softZ ) noexcept -> float {
			if ( absCoord <= deadZ ) {
				return 0.0f;
			}
			const float span = std::max( softZ - deadZ, 0.01f );
			return follow_detail::smootherstep01( ( absCoord - deadZ ) / span );
		};

		const float wx = zoneWeight( absX, cfg_.deadZoneNdcX, cfg_.softZoneNdcX );
		const float wy = zoneWeight( absY, cfg_.deadZoneNdcY, cfg_.softZoneNdcY );
		const float maxW = std::max( wx, wy );

		const bool pastSoft = ( absX > cfg_.softZoneNdcX ) || ( absY > cfg_.softZoneNdcY ) || !inFront;
		const float velDrive = std::clamp( simd_length( in.subjectVelCmPerSec ) / 150.0f, 0.0f, 1.0f );
		const float effectiveW = std::max( maxW, velDrive * 0.65f );

		if ( !insideDead && effectiveW > 1e-4f && dtSec > 0.0f ) {
			const float omega = pastSoft ? cfg_.hardEdgeTrackingOmega
										 : ( cfg_.softZoneTrackingOmega * std::max( effectiveW, 0.15f ) );
			engine::camera::detail::stepCriticallyDampedSpring3( trackedPivotCm_, pivotVelCm_,
																 rawPivot + lookAheadOffsetCm_, omega, dtSec );
		} else if ( dtSec > 0.0f ) {
			// Gently bleed out pivot velocity inside dead-zone for rock-steady framing
			pivotVelCm_ *= std::exp( -cfg_.softZoneTrackingOmega * dtSec );
		}

		// 4. Compose Shoulder Pivot & Multi-Whisker Anti-Occlusion
		const float effectivePitch = std::clamp( in.pitchRad + currentSlopePitchBias_, -1.42f, 1.42f );
		const simd_float3 lookDir = follow_detail::forwardFromYawPitch( in.yawRad, effectivePitch );
		const simd_float3 rightDir = follow_detail::rightFromForward( lookDir );
		const simd_float3 upDir = simd_cross( lookDir, rightDir );

		const simd_float3 shoulderPivot =
			trackedPivotCm_ + rightDir * ( currentShoulderSide_ * cfg_.shoulderOffsetCm );
		const simd_float3 desiredEye = shoulderPivot - lookDir * cfg_.desiredArmLengthCm;

		out.occlusion = occlusion_.solve( shoulderPivot, desiredEye, rightDir, upDir, cfg_.minArmLengthCm,
										  dtSec, in.collision );

		CameraLens lens{};
		lens.focalLengthMm = cfg_.baseFocalLengthMm;
		lens.sensorWidthMm = cfg_.sensorWidthMm;
		lens.apertureFStop = cfg_.baseApertureFStop;
		lens.focusDistanceCm = std::max( out.occlusion.effectiveArmLengthCm, 25.0f );
		lens.nearPlaneCm = 2.0f;
		lens.farPlaneCm = 100000.0f;

		const simd_float3 aimTarget = shoulderPivot + lookDir * 280.0f;
		out.pose = CameraPose::lookAt( out.occlusion.resolvedEyeCm, aimTarget, lens );
		(void)follow_detail::projectToNdc( out.pose, in.viewportAspect, rawPivot, out.subjectNdc, depthCm );
		out.activeShoulderSide = currentShoulderSide_;
		out.activeSlopePitchBiasRad = currentSlopePitchBias_;
		lastPose_ = out.pose;
		return out;
	}
};

// ============================================================================
// SurvivalHorrorCameraRig (Resident Evil Requiem Craft):
//  - Continuous perspectiveBlend01 (0.0 = Tight OTS <-> 1.0 = True First-Person)
//  - Aim / Flashlight Micro-Lag Rotational Inertia
//  - Heart-Rate / Fear Breathing Sway + Subtle Tension Dutch Cant
//  - Tight-Corridor Graceful Shoulder Compression & Corner Lean/Peek Offset
// ============================================================================
struct SurvivalHorrorInputs {
	simd_float3 characterPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 headWorldPosCm{ 0.0f, 0.0f, 164.0f };
	bool useExplicitHeadPos = false;
	float aimYawRad = 0.0f;
	float aimPitchRad = 0.0f;
	float perspectiveBlend01 = 0.0f; // 0.0 = Tight OTS, 1.0 = True First-Person Eye Mount
	float shoulderSide = 1.0f;		 // -1 left, +1 right
	float fearIntensity01 = 0.0f;	 // 0 = calm, 1 = high heart-rate dread
	float leanAmount = 0.0f;		 // [-1..+1] corner lean/peek left/right
	float corridorWidthCm = 400.0f;	 // Tight corridor width for graceful shoulder compression
	bool probeCorridorWalls = false; // Optional raycast corridor width measurement
	CameraCollisionQuery collision{};
};

struct SurvivalHorrorResult {
	CameraPose pose{};
	OcclusionSolveResult occlusion{};
	float activePerspectiveBlend01 = 0.0f;
	float aimLagYawRad = 0.0f;
	float aimLagPitchRad = 0.0f;
	float activeDutchRollRad = 0.0f;
	float activeLeanOffsetCm = 0.0f;
	float corridorShoulderScale = 1.0f;
};

class SurvivalHorrorCameraRig {
	SmartFollowAndFramingConfig::SurvivalHorrorConfig cfg_{};
	MultiWhiskerOcclusionSolver occlusion_{};
	float currentPerspectiveBlend_ = 0.0f;
	float perspectiveVel_ = 0.0f;
	float camYawRad_ = 0.0f;
	float camYawVel_ = 0.0f;
	float camPitchRad_ = 0.0f;
	float camPitchVel_ = 0.0f;
	float currentLean_ = 0.0f;
	float leanVel_ = 0.0f;
	float breathPhaseRad_ = 0.0f;
	float sensorWidthMm_ = 36.0f;
	bool initialized_ = false;

public:
	SurvivalHorrorCameraRig() = default;

	explicit SurvivalHorrorCameraRig( const SmartFollowAndFramingConfig& cfg ) { configure( cfg ); }

	void configure( const SmartFollowAndFramingConfig& cfg ) {
		cfg_ = cfg.survivalHorror;
		sensorWidthMm_ = cfg.followFraming.sensorWidthMm;
		occlusion_.configure( cfg.multiWhiskerOcclusion );
	}

	void reset( float initialYawRad = 0.0f, float initialPitchRad = 0.0f,
				float initialPerspective01 = 0.0f ) noexcept {
		camYawRad_ = initialYawRad;
		camYawVel_ = 0.0f;
		camPitchRad_ = initialPitchRad;
		camPitchVel_ = 0.0f;
		currentPerspectiveBlend_ = std::clamp( initialPerspective01, 0.0f, 1.0f );
		perspectiveVel_ = 0.0f;
		currentLean_ = 0.0f;
		leanVel_ = 0.0f;
		breathPhaseRad_ = 0.0f;
		occlusion_.reset( cfg_.otsArmLengthCm );
		initialized_ = true;
	}

	[[nodiscard]] SurvivalHorrorResult update( const SurvivalHorrorInputs& in, float dtSec ) noexcept {
		SurvivalHorrorResult out{};
		if ( !initialized_ ) {
			reset( in.aimYawRad, in.aimPitchRad, in.perspectiveBlend01 );
		}

		// 1. Continuous perspective blend (0 = OTS <-> 1 = True First-Person, zero seam/pop)
		const float targetPersp = std::clamp( in.perspectiveBlend01, 0.0f, 1.0f );
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring(
				currentPerspectiveBlend_, perspectiveVel_, targetPersp, cfg_.perspectiveBlendOmega, dtSec );
			currentPerspectiveBlend_ = std::clamp( currentPerspectiveBlend_, 0.0f, 1.0f );
		} else {
			currentPerspectiveBlend_ = targetPersp;
		}
		// Critically-damped spring is already C2 smooth; avoid double-S-curve peak velocity spikes.
		const float pBlend = currentPerspectiveBlend_;

		// 2. Aim / Flashlight Micro-Lag Weight (smoothly trails sharp weapon turns)
		const float yawErr = follow_detail::wrapAngleRad( in.aimYawRad - camYawRad_ );
		if ( dtSec > 0.0f ) {
			float unwrappedYaw = camYawRad_;
			engine::camera::detail::stepCriticallyDampedSpring( unwrappedYaw, camYawVel_, camYawRad_ + yawErr,
																cfg_.aimLagOmega, dtSec );
			const float remYaw = follow_detail::wrapAngleRad( in.aimYawRad - unwrappedYaw );
			if ( std::abs( remYaw ) > cfg_.aimLagMaxRad ) {
				unwrappedYaw = in.aimYawRad - std::copysign( cfg_.aimLagMaxRad, remYaw );
			}
			camYawRad_ = follow_detail::wrapAngleRad( unwrappedYaw );

			engine::camera::detail::stepCriticallyDampedSpring( camPitchRad_, camPitchVel_, in.aimPitchRad,
																cfg_.aimLagOmega, dtSec );
			const float remPitch = in.aimPitchRad - camPitchRad_;
			if ( std::abs( remPitch ) > cfg_.aimLagMaxRad ) {
				camPitchRad_ = in.aimPitchRad - std::copysign( cfg_.aimLagMaxRad, remPitch );
			}
			camPitchRad_ = std::clamp( camPitchRad_, -1.42f, 1.42f );
		} else {
			camYawRad_ = in.aimYawRad;
			camPitchRad_ = std::clamp( in.aimPitchRad, -1.42f, 1.42f );
		}
		out.aimLagYawRad = follow_detail::wrapAngleRad( in.aimYawRad - camYawRad_ );
		out.aimLagPitchRad = in.aimPitchRad - camPitchRad_;

		// 3. Fear / Heart-Rate Breathing Sway + Subtle Tension Dutch Cant
		const float fear = std::clamp( in.fearIntensity01, 0.0f, 1.0f );
		const float breathHz =
			cfg_.fearBreathingBaseHz + ( cfg_.fearBreathingMaxHz - cfg_.fearBreathingBaseHz ) * fear;
		if ( dtSec > 0.0f ) {
			breathPhaseRad_ =
				std::fmod( breathPhaseRad_ + kFollowTwoPi * breathHz * dtSec, kFollowTwoPi * 64.0f );
		}
		const float swayScale = 0.2f + 0.8f * fear;
		const float breathPitch = std::sin( breathPhaseRad_ ) * cfg_.fearSwayPitchRad * swayScale;
		const float breathYaw = std::cos( breathPhaseRad_ * 0.5f ) * cfg_.fearSwayYawRad * swayScale;
		const float fearDutch =
			( 0.65f + 0.35f * std::sin( breathPhaseRad_ * 0.35f ) ) * cfg_.fearDutchMaxRad * fear;

		// 4. Corner Lean / Peek Offset
		const float targetLean = std::clamp( in.leanAmount, -1.0f, 1.0f );
		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring( currentLean_, leanVel_, targetLean,
																cfg_.cornerLeanOmega, dtSec );
		} else {
			currentLean_ = targetLean;
		}
		const float leanOffsetCm = currentLean_ * cfg_.cornerLeanOffsetCm;
		const float leanRollRad = currentLean_ * cfg_.cornerLeanRollRad;

		const float finalYaw = follow_detail::wrapAngleRad( camYawRad_ + breathYaw );
		const float finalPitch = std::clamp( camPitchRad_ + breathPitch, -1.44f, 1.44f );
		const float finalRoll = fearDutch + leanRollRad;

		const simd_float3 lookDir = follow_detail::forwardFromYawPitch( finalYaw, finalPitch );
		const simd_float3 rightDir = follow_detail::rightFromForward( lookDir );
		const simd_float3 upDir = simd_cross( lookDir, rightDir );

		// 5. Tight-Corridor Graceful Shoulder Compression
		float measuredCorridorW = in.corridorWidthCm;
		const simd_float3 basePivot = in.characterPosCm + simd_float3{ 0.0f, 0.0f, cfg_.otsPivotHeightCm };
		if ( in.probeCorridorWalls && in.collision.cast != nullptr ) {
			float leftHit = cfg_.corridorCompressWidthCm;
			float rightHit = cfg_.corridorCompressWidthCm;
			const bool hitL =
				in.collision.raycast( basePivot, -rightDir, cfg_.corridorCompressWidthCm, leftHit );
			const bool hitR =
				in.collision.raycast( basePivot, rightDir, cfg_.corridorCompressWidthCm, rightHit );
			if ( hitL || hitR ) {
				measuredCorridorW = std::min( measuredCorridorW, leftHit + rightHit );
			}
		}
		const float corridorRatio =
			std::clamp( measuredCorridorW / std::max( cfg_.corridorCompressWidthCm, 1.0f ), 0.0f, 1.0f );
		const float shoulderScale =
			cfg_.corridorMinShoulderScale +
			( 1.0f - cfg_.corridorMinShoulderScale ) * follow_detail::smootherstep01( corridorRatio );

		// 6. Compute OTS Pose & First-Person Eye Mount, Then Seamlessly Blend
		const float effectiveShoulder =
			std::clamp( in.shoulderSide, -1.0f, 1.0f ) * cfg_.otsShoulderRightCm * shoulderScale;
		const simd_float3 otsPivot = basePivot + rightDir * ( effectiveShoulder + leanOffsetCm );
		const simd_float3 otsDesiredEye = otsPivot - lookDir * cfg_.otsArmLengthCm;

		const simd_float3 fpBaseEye =
			in.useExplicitHeadPos ? in.headWorldPosCm
								  : ( in.characterPosCm + simd_float3{ 0.0f, 0.0f, cfg_.fpEyeHeightCm } );
		simd_float3 fpEye = fpBaseEye + lookDir * cfg_.fpEyeForwardCm + rightDir * leanOffsetCm;
		// Prevent corner lean from clipping into wall even in pure FP
		if ( std::abs( leanOffsetCm ) > 1.0f && in.collision.cast != nullptr ) {
			float leanHit = std::abs( leanOffsetCm ) + 12.0f;
			const simd_float3 leanDir = ( leanOffsetCm >= 0.0f ) ? rightDir : -rightDir;
			if ( in.collision.raycast( fpBaseEye, leanDir, leanHit, leanHit ) ) {
				const float safeLean = std::max( 0.0f, leanHit - 12.0f );
				fpEye = fpBaseEye + lookDir * cfg_.fpEyeForwardCm + leanDir * safeLean;
			}
		}

		// Anti-occlusion applies progressively as camera moves out of eye into OTS
		simd_float3 otsResolvedEye = otsDesiredEye;
		if ( pBlend < 0.999f ) {
			out.occlusion =
				occlusion_.solve( otsPivot, otsDesiredEye, rightDir, upDir, 22.0f, dtSec, in.collision );
			otsResolvedEye = out.occlusion.resolvedEyeCm;
		} else {
			out.occlusion.resolvedEyeCm = fpEye;
			out.occlusion.effectiveArmLengthCm = 0.0f;
			out.occlusion.subjectFadeAlpha = 0.0f;
		}

		const simd_float3 blendedEye = otsResolvedEye * ( 1.0f - pBlend ) + fpEye * pBlend;

		// Log-space focal length blend between OTS (e.g. 45 mm) and FP (e.g. 28 mm)
		const float logFOts = std::log2( std::max( cfg_.otsFocalLengthMm, kLensMinFocalMm ) );
		const float logFFp = std::log2( std::max( cfg_.fpFocalLengthMm, kLensMinFocalMm ) );
		const float focalMm = std::clamp( std::exp2( logFOts + ( logFFp - logFOts ) * pBlend ), kLensMinFocalMm,
										  kLensMaxFocalMm );

		CameraLens lens{};
		lens.focalLengthMm = focalMm;
		lens.sensorWidthMm = sensorWidthMm_;
		lens.apertureFStop = 2.0f;
		lens.focusDistanceCm = 350.0f;
		lens.nearPlaneCm = 2.0f;
		lens.farPlaneCm = 100000.0f;

		out.pose = CameraPose::lookAt( blendedEye, blendedEye + lookDir * 500.0f, lens, finalRoll );
		out.activePerspectiveBlend01 = currentPerspectiveBlend_;
		out.activeDutchRollRad = finalRoll;
		out.activeLeanOffsetCm = leanOffsetCm;
		out.corridorShoulderScale = shoulderScale;
		return out;
	}
};

// ============================================================================
// PrecisionBossLockOnRig (Lies of P + Death Stranding 2 Carried-Mass Craft):
//  - Dynamic bounding-frustum framing for 1..N targets (player + 4.5m towering
//    leaping bosses + flankers) with zero arbitrary target caps!
//  - Anti-Whip-Pan Overhead Guard (strict maxYawRateRadPerSec + zenith cone)
//  - Parry / Fatal-Attack Micro-Zoom Punch-In (`triggerCombatPunch`)
//  - Soft Strafe Auto-Recenter Bias & Heavy Carried-Mass Stride Sway
// ============================================================================
struct FramingTarget {
	simd_float3 positionCm{ 0.0f, 0.0f, 0.0f }; // Base/feet world position
	float heightCm = 180.0f;					// Full vertical stature (e.g. 450 cm towering boss!)
	float boundingRadiusCm = 65.0f;				// Horizontal body radius
	float priorityWeight = 1.0f;				// Primary boss = 1.0, flankers = 0.4..0.7
};

struct BossLockOnInputs {
	simd_float3 playerPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 playerVelCmPerSec{ 0.0f, 0.0f, 0.0f };
	float playerHeightCm = 175.0f;
	float carriedMassKg = 0.0f; // Death Stranding 2 backpack load coupling
	float viewportAspect = 16.0f / 9.0f;
	std::span<const FramingTarget> targets{};
	CameraCollisionQuery collision{};
};

struct BossLockOnResult {
	CameraPose pose{};
	OcclusionSolveResult occlusion{};
	float activeArmLengthCm = 330.0f;
	float activeYawRad = 0.0f;
	float activePitchRad = 0.0f;
	float yawRateRadPerSec = 0.0f;
	float activePunchZoomMm = 0.0f;
	float activePunchPullCm = 0.0f;
	float activeMassSwayRollRad = 0.0f;
	uint32_t targetsFramed = 0u;
	bool allTargetsInsideFrustum = true;
};

class PrecisionBossLockOnRig {
	SmartFollowAndFramingConfig::BossLockOnConfig cfg_{};
	MultiWhiskerOcclusionSolver occlusion_{};
	std::vector<FramingTarget> scratchTargets_{}; // Pre-allocated to maxGroupTargets; grows cleanly if needed
	float baseFocalLengthMm_ = 34.0f;
	float sensorWidthMm_ = 36.0f;
	float currentYawRad_ = 0.0f;
	float currentPitchRad_ = 0.0f;
	float currentArmLenCm_ = 330.0f;
	float armLenVelCm_ = 0.0f;
	float stridePhaseRad_ = 0.0f;

	// Parry / Fatal-Attack Micro-Zoom Punch-In state
	bool punchActive_ = false;
	float punchElapsedSec_ = 0.0f;
	float punchDurationSec_ = 0.38f;
	float punchZoomDeltaMm_ = 0.0f;
	float punchPullCm_ = 0.0f;
	bool initialized_ = false;

	[[nodiscard]] float evalPunchEnvelope() const noexcept {
		if ( !punchActive_ || punchDurationSec_ <= 1e-5f ) {
			return 0.0f;
		}
		const float u = std::clamp( punchElapsedSec_ / punchDurationSec_, 0.0f, 1.0f );
		// Asymmetric snappy punch-in (0 -> 0.22) and smooth C2 return (0.22 -> 1.0)
		constexpr float kPeakFrac = 0.22f;
		if ( u < kPeakFrac ) {
			return follow_detail::smootherstep01( u / kPeakFrac );
		}
		return 1.0f - follow_detail::smootherstep01( ( u - kPeakFrac ) / ( 1.0f - kPeakFrac ) );
	}

public:
	PrecisionBossLockOnRig() { scratchTargets_.reserve( 8u ); }

	explicit PrecisionBossLockOnRig( const SmartFollowAndFramingConfig& cfg ) { configure( cfg ); }

	void configure( const SmartFollowAndFramingConfig& cfg ) {
		cfg_ = cfg.bossLockOn;
		baseFocalLengthMm_ = cfg.followFraming.baseFocalLengthMm;
		sensorWidthMm_ = cfg.followFraming.sensorWidthMm;
		occlusion_.configure( cfg.multiWhiskerOcclusion );
		scratchTargets_.reserve( std::max( cfg.maxGroupTargets, 1u ) );
	}

	void reset( simd_float3 playerPosCm, simd_float3 primaryTargetPosCm ) noexcept {
		const simd_float3 delta = primaryTargetPosCm - playerPosCm;
		const float flatLen = std::hypot( delta.x, delta.y );
		currentYawRad_ = ( flatLen > 1e-3f ) ? std::atan2( delta.y, delta.x ) : 0.0f;
		currentPitchRad_ = 0.0f;
		currentArmLenCm_ = cfg_.baseArmLengthCm;
		armLenVelCm_ = 0.0f;
		stridePhaseRad_ = 0.0f;
		punchActive_ = false;
		punchElapsedSec_ = 0.0f;
		occlusion_.reset( cfg_.baseArmLengthCm );
		initialized_ = true;
	}

	void triggerCombatPunch( float zoomDeltaMm, float fovPullCm, float durationSec ) noexcept {
		punchActive_ = true;
		punchElapsedSec_ = 0.0f;
		punchZoomDeltaMm_ = zoomDeltaMm;
		punchPullCm_ = fovPullCm;
		punchDurationSec_ = std::max( durationSec, 0.05f );
	}

	void triggerDefaultCombatPunch() noexcept {
		triggerCombatPunch( cfg_.defaultPunchZoomMm, cfg_.defaultPunchPullCm, cfg_.defaultPunchDurationSec );
	}

	[[nodiscard]] bool isCombatPunchActive() const noexcept { return punchActive_; }

	[[nodiscard]] BossLockOnResult update( const BossLockOnInputs& in, float dtSec ) noexcept {
		BossLockOnResult out{};
		const size_t targetCount = in.targets.size();
		if ( targetCount == 0u ) {
			return out;
		}
		if ( !initialized_ ) {
			reset( in.playerPosCm, in.targets[0].positionCm );
		}

		// Copy active targets into pre-allocated scratch (0 allocs when <= maxGroupTargets; grows cleanly if
		// more!)
		if ( targetCount <= scratchTargets_.capacity() ) {
			scratchTargets_.resize( targetCount );
			std::copy( in.targets.begin(), in.targets.end(), scratchTargets_.begin() );
		} else {
			scratchTargets_.assign( in.targets.begin(), in.targets.end() );
		}
		out.targetsFramed = static_cast<uint32_t>( targetCount );

		// 1. Compute weighted framing centroid & primary boss direction
		simd_float3 weightedCenter{ 0.0f, 0.0f, 0.0f };
		float totalWeight = 0.0f;
		const simd_float3 playerMid = in.playerPosCm + simd_float3{ 0.0f, 0.0f, in.playerHeightCm * 0.55f };

		for ( const FramingTarget& tgt : scratchTargets_ ) {
			const float w = std::max( tgt.priorityWeight, 0.05f );
			const simd_float3 tgtMid = tgt.positionCm + simd_float3{ 0.0f, 0.0f, tgt.heightCm * 0.52f };
			weightedCenter += tgtMid * w;
			totalWeight += w;
		}
		weightedCenter /= std::max( totalWeight, 1e-4f );

		const simd_float3 primaryMid =
			scratchTargets_[0].positionCm + simd_float3{ 0.0f, 0.0f, scratchTargets_[0].heightCm * 0.55f };
		const simd_float3 toPrimary = primaryMid - playerMid;
		const float flatDist = std::hypot( toPrimary.x, toPrimary.y );
		const float verticalDelta = toPrimary.z;

		// 2. Anti-Whip-Pan Overhead Zenith Guard + Rate-Limited Yaw Tracking
		const float prevYaw = currentYawRad_;
		const float desiredYaw = ( flatDist > 1e-3f ) ? std::atan2( toPrimary.y, toPrimary.x ) : currentYawRad_;

		// Zenith cone attenuation: if boss leaps almost directly overhead, suppress wild yaw flips!
		const float elevationAngle = std::atan2( std::abs( verticalDelta ), std::max( flatDist, 1.0f ) );
		const float zenithThreshold = 0.5f * kFollowPi - cfg_.overheadZenithConeRad;
		float zenithYawGain = 1.0f;
		if ( elevationAngle > zenithThreshold ) {
			const float frac =
				( elevationAngle - zenithThreshold ) / std::max( cfg_.overheadZenithConeRad, 0.05f );
			zenithYawGain = 1.0f - follow_detail::smootherstep01( frac );
		}

		// Soft strafe auto-recenter bias
		const simd_float3 curFlatFwd{ std::cos( currentYawRad_ ), std::sin( currentYawRad_ ), 0.0f };
		const simd_float3 curFlatRight{ -curFlatFwd.y, curFlatFwd.x, 0.0f };
		const float strafeSpeed = simd_dot( in.playerVelCmPerSec, curFlatRight );
		const float strafeYawBias = ( strafeSpeed / std::max( flatDist, 150.0f ) ) * cfg_.strafeRecenterBias;

		if ( dtSec > 0.0f ) {
			const float rawErr = follow_detail::wrapAngleRad( desiredYaw - currentYawRad_ );
			const float maxYawStep = cfg_.maxYawRateRadPerSec * dtSec;
			const float yawAlpha = 1.0f - std::exp( -8.0f * zenithYawGain * dtSec );
			const float desiredStep = ( rawErr * yawAlpha ) + strafeYawBias * dtSec;
			const float clampedStep = std::clamp( desiredStep, -maxYawStep, maxYawStep );
			currentYawRad_ = follow_detail::wrapAngleRad( currentYawRad_ + clampedStep );
			out.yawRateRadPerSec = std::abs( clampedStep ) / dtSec;
		} else {
			currentYawRad_ = desiredYaw;
			out.yawRateRadPerSec = 0.0f;
		}
		(void)prevYaw;

		// 3. Advance Parry / Fatal-Attack Micro-Zoom Punch-In
		if ( punchActive_ && dtSec > 0.0f ) {
			punchElapsedSec_ += dtSec;
			if ( punchElapsedSec_ >= punchDurationSec_ ) {
				punchActive_ = false;
				punchElapsedSec_ = 0.0f;
			}
		}
		const float punchEnv = evalPunchEnvelope();
		out.activePunchZoomMm = punchZoomDeltaMm_ * punchEnv;
		out.activePunchPullCm = punchPullCm_ * punchEnv;

		// 4. Dynamic Multi-Target Bounding-Frustum Arm Length & Pitch Elevation
		// Computes exact arm distance + elevation pitch so player + 4.5m+ leaping boss + flankers
		// stay inside [-frustumFillMargin, +frustumFillMargin] continuously!
		const float focalMm =
			std::clamp( baseFocalLengthMm_ + out.activePunchZoomMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float sx = ( 2.0f * focalMm ) / std::max( sensorWidthMm_, 4.0f );
		const float safeAspect = std::max( in.viewportAspect, 0.1f );
		const float sy = sx * safeAspect;
		const float halfTanH = 1.0f / std::max( sx, 1e-4f );
		const float halfTanV = 1.0f / std::max( sy, 1e-4f );
		const float usableTanH = halfTanH * cfg_.frustumFillMargin;
		const float usableTanV = halfTanV * cfg_.frustumFillMargin;

		// Compute target pitch from player camera reference to midpoint between player & highest/weighted
		// target
		const simd_float3 flatFwd{ std::cos( currentYawRad_ ), std::sin( currentYawRad_ ), 0.0f };
		const simd_float3 flatRight{ -flatFwd.y, flatFwd.x, 0.0f };

		// Determine bounding vertical & horizontal extents relative to player base
		float minZ = in.playerPosCm.z;
		float maxZ = in.playerPosCm.z + in.playerHeightCm;
		float minHorizX = 0.0f;
		float maxHorizX = 0.0f;
		float minAlongFwd = -40.0f;
		float maxAlongFwd = 40.0f;

		for ( const FramingTarget& tgt : scratchTargets_ ) {
			minZ = std::min( minZ, tgt.positionCm.z );
			maxZ = std::max( maxZ, tgt.positionCm.z + tgt.heightCm );
			const simd_float3 rel = tgt.positionCm - in.playerPosCm;
			const float rx = simd_dot( rel, flatRight );
			const float rf = simd_dot( rel, flatFwd );
			minHorizX = std::min( minHorizX, rx - tgt.boundingRadiusCm );
			maxHorizX = std::max( maxHorizX, rx + tgt.boundingRadiusCm );
			minAlongFwd = std::min( minAlongFwd, rf - tgt.boundingRadiusCm );
			maxAlongFwd = std::max( maxAlongFwd, rf + tgt.boundingRadiusCm );
		}

		const float groupMidZ = 0.5f * ( minZ + maxZ );
		const float groupHalfZ = 0.5f * ( maxZ - minZ ) + 25.0f;
		const float groupHalfX = 0.5f * ( maxHorizX - minHorizX ) + 30.0f;
		const float groupCenterRight = 0.5f * ( minHorizX + maxHorizX );
		const float groupCenterFwd = std::clamp( 0.5f * ( minAlongFwd + maxAlongFwd ), 0.0f, 350.0f );

		const simd_float3 boxFocusPoint = in.playerPosCm + flatFwd * groupCenterFwd +
										  flatRight * ( groupCenterRight * 0.55f ) +
										  simd_float3{ 0.0f, 0.0f, groupMidZ - in.playerPosCm.z };
		const simd_float3 groupFocusPoint = boxFocusPoint * 0.75f + weightedCenter * 0.25f;

		// Required arm length behind player so BOTH horizontal & vertical bounding spans fit in frustum!
		const float reqDistForVertical = ( groupHalfZ / std::max( usableTanV, 0.05f ) ) - groupCenterFwd;
		const float reqDistForHorizontal = ( groupHalfX / std::max( usableTanH, 0.05f ) ) - groupCenterFwd;
		const float reqDistBack =
			std::max( { cfg_.baseArmLengthCm, reqDistForVertical + 75.0f, reqDistForHorizontal + 75.0f } );
		const float targetArmLen = std::clamp( reqDistBack - out.activePunchPullCm,
											   cfg_.baseArmLengthCm * 0.65f, cfg_.maxArmLengthCm );

		if ( dtSec > 0.0f ) {
			engine::camera::detail::stepCriticallyDampedSpring( currentArmLenCm_, armLenVelCm_, targetArmLen,
																7.5f, dtSec );
		} else {
			currentArmLenCm_ = targetArmLen;
		}

		// Compute desired pitch from elevated camera eye toward groupFocusPoint
		const float eyeZ = in.playerPosCm.z + cfg_.cameraHeightOffsetCm;
		const float focusHorizDist = std::max( currentArmLenCm_ + groupCenterFwd, 80.0f );
		const float desiredPitch = std::clamp( std::atan2( groupFocusPoint.z - eyeZ, focusHorizDist ),
											   cfg_.minPitchRad, cfg_.maxPitchRad );
		if ( dtSec > 0.0f ) {
			const float maxPitchStep = cfg_.maxPitchRateRadPerSec * dtSec;
			const float pitchAlpha = 1.0f - std::exp( -8.0f * dtSec );
			const float pitchStep =
				std::clamp( ( desiredPitch - currentPitchRad_ ) * pitchAlpha, -maxPitchStep, maxPitchStep );
			currentPitchRad_ = std::clamp( currentPitchRad_ + pitchStep, cfg_.minPitchRad, cfg_.maxPitchRad );
		} else {
			currentPitchRad_ = desiredPitch;
		}

		// 5. Heavy Carried-Mass Stride Sway (Death Stranding 2 Backpack Load Coupling)
		float massRollRad = 0.0f;
		simd_float3 massSwayOffsetCm{ 0.0f, 0.0f, 0.0f };
		const float horizSpeed = std::hypot( in.playerVelCmPerSec.x, in.playerVelCmPerSec.y );
		const float massFactor =
			std::clamp( in.carriedMassKg / std::max( cfg_.carriedMassRefKg, 1.0f ), 0.0f, 1.5f );
		const float speedFactor = std::clamp( horizSpeed / 220.0f, 0.0f, 1.4f );
		if ( dtSec > 0.0f && speedFactor > 0.02f ) {
			stridePhaseRad_ =
				std::fmod( stridePhaseRad_ + kFollowTwoPi * cfg_.carriedMassStrideHz * speedFactor * dtSec,
						   kFollowTwoPi * 64.0f );
		}
		if ( massFactor > 1e-4f && speedFactor > 0.02f ) {
			const float amp = massFactor * speedFactor;
			const float latBob = std::sin( stridePhaseRad_ ) * cfg_.carriedMassMaxSwayCm * amp;
			const float vertBob =
				std::abs( std::cos( stridePhaseRad_ ) ) * ( cfg_.carriedMassMaxSwayCm * 0.55f ) * amp;
			massSwayOffsetCm = flatRight * latBob + simd_float3{ 0.0f, 0.0f, -vertBob };
			massRollRad = std::sin( stridePhaseRad_ ) * cfg_.carriedMassMaxRollRad * amp;
		}

		// 6. Compose Final Eye + Multi-Whisker Occlusion Guard
		const simd_float3 lookDir = follow_detail::forwardFromYawPitch( currentYawRad_, currentPitchRad_ );
		const simd_float3 rightDir = follow_detail::rightFromForward( lookDir );
		const simd_float3 upDir = simd_cross( lookDir, rightDir );

		const simd_float3 pivot = in.playerPosCm + simd_float3{ 0.0f, 0.0f, cfg_.cameraHeightOffsetCm };
		const simd_float3 desiredEye =
			pivot - flatFwd * currentArmLenCm_ + flatRight * ( groupCenterRight * 0.25f ) + massSwayOffsetCm;

		out.occlusion = occlusion_.solve( pivot, desiredEye, rightDir, upDir, 65.0f, dtSec, in.collision );

		CameraLens lens{};
		lens.focalLengthMm = focalMm;
		lens.sensorWidthMm = sensorWidthMm_;
		lens.apertureFStop = 2.8f;
		lens.focusDistanceCm = std::max( simd_length( primaryMid - out.occlusion.resolvedEyeCm ), 50.0f );
		lens.nearPlaneCm = 2.0f;
		lens.farPlaneCm = 100000.0f;

		// Aim along rate-limited (currentYawRad_, currentPitchRad_) toward framed boss/group
		out.pose = CameraPose::lookAt( out.occlusion.resolvedEyeCm,
									   out.occlusion.resolvedEyeCm + lookDir * 500.0f, lens, massRollRad );
		out.activeArmLengthCm = currentArmLenCm_;
		out.activeYawRad = currentYawRad_;
		out.activePitchRad = currentPitchRad_;
		out.activeMassSwayRollRad = massRollRad;

		// Verify whether every active target centroid & crown are inside frustum
		bool allInside = true;
		for ( const FramingTarget& tgt : scratchTargets_ ) {
			simd_float2 ndcMid{};
			simd_float2 ndcTop{};
			float depth = 0.0f;
			const bool okMid = follow_detail::projectToNdc(
				out.pose, safeAspect, tgt.positionCm + simd_float3{ 0.0f, 0.0f, tgt.heightCm * 0.5f }, ndcMid,
				depth );
			const bool okTop = follow_detail::projectToNdc(
				out.pose, safeAspect, tgt.positionCm + simd_float3{ 0.0f, 0.0f, tgt.heightCm }, ndcTop, depth );
			if ( !okMid || !okTop || std::abs( ndcMid.x ) > 1.0f || std::abs( ndcMid.y ) > 1.0f ||
				 std::abs( ndcTop.x ) > 1.0f || std::abs( ndcTop.y ) > 1.0f ) {
				allInside = false;
				break;
			}
		}
		out.allTargetsInsideFrustum = allInside;
		return out;
	}
};

} // namespace engine::camera::tracks
