#pragma once
#ifndef ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_HPP
#define ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_HPP

// Complete Cinema/Soundstage Lighting Tracking, Motion-Control Rigs & Four-Pillar
// Composable Lighting Parameter Automation Engine (Location + Event/Trigger +
// Temporal + Effect-Based Automation) + DMX-512 Show Control & Photometric Solvers.
//
// Invariants:
//  - Pure C++20 (-std=c++20), zero __OBJC__ dependencies, zero Game/ includes
//  - Reuses engine::camera::tracks::CameraSplineTrack (5-pt Gauss-Legendre splines)
//  - Packs directly to 128-byte engine::render::lighting::AreaLightGpuRecord
//  - Opt-in zero-cost when idle; strictly 0 steady-state heap allocations per frame
//  - Deterministic scrub parity for timelines, tracks, curves, and practical modulators

#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::render::lighting::tracks {

using ArcLengthSpline = engine::camera::tracks::CameraSplineTrack;
using LightingSplineKnot = engine::camera::tracks::SplineTrackKnot;
using LightingSplineSample = engine::camera::tracks::SplineTrackSample;
using LightingSplineCurveType = engine::camera::tracks::SplineCurveType;
using LightingTrackWrap = engine::camera::tracks::DollyPlaybackWrap;
using LightingCollisionQuery = engine::camera::CameraCollisionQuery;

// Compile-time FNV-1a 32-bit hash for zero-allocation named event IDs.
[[nodiscard]] constexpr uint32_t hashLightingEventName( std::string_view name ) noexcept {
	uint32_t h = 2166136261u;
	for ( const char ch : name ) {
		h ^= static_cast<uint32_t>( static_cast<unsigned char>( ch ) );
		h *= 16777619u;
	}
	return ( h == 0u ) ? 1u : h;
}

// ============================================================================
// Mirrored Strict Configuration
// (Engine/Config/Render/Lighting/TracksAndAutomation/lighting_track_and_automation_config.json)
// ============================================================================
struct LightingTrackAndAutomationConfig {
	struct TrackRigConfig {
		float defaultTrolleySpeedCmPerSec = 150.0f;
		float easeInFraction = 0.15f;
		float easeOutFraction = 0.15f;
		float projectedSearchWindowCm = 350.0f;
		uint32_t projectedCoarseSamples = 24u;
		uint32_t projectedGoldenIterations = 12u;
		float projectedMaxStepCm = 45.0f;
		float projectedTrackingOmega = 10.0f;
		float projectedDeadbandCm = 3.0f;
		float craneMinGroundClearanceCm = 60.0f;
		float craneBlendOmega = 3.0f;
	};

	struct FollowRigConfig {
		float defaultRembrandtAzimuthDeg = 45.0f;
		float defaultRembrandtElevationDeg = 35.0f;
		float defaultRembrandtDistanceCm = 240.0f;
		float defaultRimAzimuthOffsetDeg = 155.0f;
		float defaultRimElevationDeg = 30.0f;
		float defaultRimDistanceCm = 220.0f;
		float defaultEyeCatchlightDistanceCm = 140.0f;
		float defaultFollowOmega = 12.0f;
		float collisionPullInMarginCm = 20.0f;
		float minStandoffDistanceCm = 35.0f;
		float pendulumLengthCm = 45.0f;
		float pendulumDampingRatio = 0.18f;
		float pendulumMaxAngleDeg = 55.0f;
	};

	struct YokeServoConfig {
		float defaultMaxPanSpeedDegPerSec = 180.0f;
		float defaultMaxTiltSpeedDegPerSec = 150.0f;
		float defaultMaxPanAccelDegPerSec2 = 540.0f;
		float defaultMaxTiltAccelDegPerSec2 = 480.0f;
		float defaultPanLimitMinDeg = -270.0f;
		float defaultPanLimitMaxDeg = 270.0f;
		float defaultTiltLimitMinDeg = -120.0f;
		float defaultTiltLimitMaxDeg = 120.0f;
	};

	struct PhotometricsConfig {
		float tungstenTauHeatSec = 0.085f;
		float tungstenTauCoolSec = 0.28f;
		float tungstenFullCctK = 3200.0f;
		float tungstenMinGlowCctK = 1850.0f;
		float tungstenWarmShiftExponent = 0.65f;
		float hmiRampTauSec = 0.35f;
		float defaultMaxFixtureCandela = 500000.0f;
		float defaultKeyToFillRatio = 4.0f;
		float minColorTempK = 1800.0f;
		float maxColorTempK = 15000.0f;
	};

	struct DmxShowControlConfig {
		float defaultUpFadeSec = 2.0f;
		float defaultDownFadeSec = 3.0f;
		DimmerCurveProfile defaultDimmerCurve = DimmerCurveProfile::Cie1931Perceptual;
		bool allowAutoFollow = true;
		float blackoutFadeSec = 0.0f;
	};

	struct SpatialVolumesConfig {
		float defaultFeatherMarginCm = 150.0f;
		float blendEpsilon = 1e-4f;
		uint32_t corridorProjectionSamples = 24u;
	};

	struct EffectAutomationConfig {
		float defaultAttackSec = 0.05f;
		float defaultReleaseSec = 0.35f;
		float brownoutNominalVoltage01 = 1.0f;
		float brownoutCriticalVoltage01 = 0.65f;
		float blastImpulseScale = 0.00018f;
	};

	uint32_t maxRigs = 128u;
	uint32_t maxAutomationLanes = 256u;
	uint32_t maxSpatialVolumes = 64u;
	uint32_t maxTriggers = 128u;
	uint32_t maxDmxCues = 128u;
	uint32_t maxEffectBindings = 128u;
	uint32_t maxCueEventQueue = 128u;

	TrackRigConfig trackRig{};
	FollowRigConfig followRig{};
	YokeServoConfig yokeServo{};
	PhotometricsConfig photometrics{};
	DmxShowControlConfig dmxShowControl{};
	SpatialVolumesConfig spatialVolumes{};
	EffectAutomationConfig effectAutomation{};

	[[nodiscard]] static DimmerCurveProfile parseDimmerCurve( std::string_view name, bool& ok ) noexcept {
		ok = true;
		if ( name == "linear" ) {
			return DimmerCurveProfile::Linear;
		}
		if ( name == "s_curve" ) {
			return DimmerCurveProfile::SCurve;
		}
		if ( name == "cie_1931_perceptual" ) {
			return DimmerCurveProfile::Cie1931Perceptual;
		}
		if ( name == "square_law" ) {
			return DimmerCurveProfile::SquareLaw;
		}
		ok = false;
		return DimmerCurveProfile::Cie1931Perceptual;
	}

	[[nodiscard]] static engine::core::ConfigResult<LightingTrackAndAutomationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		LightingTrackAndAutomationConfig cfg{};

		cfg.maxRigs = r.requireUintAtLeast( "max_rigs", 1u );
		cfg.maxAutomationLanes = r.requireUintAtLeast( "max_automation_lanes", 1u );
		cfg.maxSpatialVolumes = r.requireUintAtLeast( "max_spatial_volumes", 1u );
		cfg.maxTriggers = r.requireUintAtLeast( "max_triggers", 1u );
		cfg.maxDmxCues = r.requireUintAtLeast( "max_dmx_cues", 1u );
		cfg.maxEffectBindings = r.requireUintAtLeast( "max_effect_bindings", 1u );
		cfg.maxCueEventQueue = r.requireUintAtLeast( "max_cue_event_queue", 4u );

		r.requireObject( "track_rig", [&]( engine::core::ConfigReader& t ) {
			cfg.trackRig.defaultTrolleySpeedCmPerSec =
				t.requireFloat( "default_trolley_speed_cm_per_sec", 0.1f, 50000.0f );
			cfg.trackRig.easeInFraction = t.requireFloat( "ease_in_fraction", 0.0f, 0.49f );
			cfg.trackRig.easeOutFraction = t.requireFloat( "ease_out_fraction", 0.0f, 0.49f );
			cfg.trackRig.projectedSearchWindowCm =
				t.requireFloat( "projected_search_window_cm", 10.0f, 50000.0f );
			cfg.trackRig.projectedCoarseSamples = t.requireUintAtLeast( "projected_coarse_samples", 4u );
			cfg.trackRig.projectedGoldenIterations = t.requireUintAtLeast( "projected_golden_iterations", 2u );
			cfg.trackRig.projectedMaxStepCm = t.requireFloat( "projected_max_step_cm", 1.0f, 5000.0f );
			cfg.trackRig.projectedTrackingOmega = t.requireFloat( "projected_tracking_omega", 0.5f, 100.0f );
			cfg.trackRig.projectedDeadbandCm = t.requireFloat( "projected_deadband_cm", 0.0f, 200.0f );
			cfg.trackRig.craneMinGroundClearanceCm =
				t.requireFloat( "crane_min_ground_clearance_cm", 5.0f, 1000.0f );
			cfg.trackRig.craneBlendOmega = t.requireFloat( "crane_blend_omega", 0.1f, 50.0f );
		} );

		r.requireObject( "follow_rig", [&]( engine::core::ConfigReader& f ) {
			cfg.followRig.defaultRembrandtAzimuthDeg =
				f.requireFloat( "default_rembrandt_azimuth_deg", -180.0f, 180.0f );
			cfg.followRig.defaultRembrandtElevationDeg =
				f.requireFloat( "default_rembrandt_elevation_deg", -85.0f, 85.0f );
			cfg.followRig.defaultRembrandtDistanceCm =
				f.requireFloat( "default_rembrandt_distance_cm", 20.0f, 10000.0f );
			cfg.followRig.defaultRimAzimuthOffsetDeg =
				f.requireFloat( "default_rim_azimuth_offset_deg", -180.0f, 180.0f );
			cfg.followRig.defaultRimElevationDeg = f.requireFloat( "default_rim_elevation_deg", -85.0f, 85.0f );
			cfg.followRig.defaultRimDistanceCm = f.requireFloat( "default_rim_distance_cm", 20.0f, 10000.0f );
			cfg.followRig.defaultEyeCatchlightDistanceCm =
				f.requireFloat( "default_eye_catchlight_distance_cm", 15.0f, 5000.0f );
			cfg.followRig.defaultFollowOmega = f.requireFloat( "default_follow_omega", 0.0f, 200.0f );
			cfg.followRig.collisionPullInMarginCm =
				f.requireFloat( "collision_pull_in_margin_cm", 0.0f, 500.0f );
			cfg.followRig.minStandoffDistanceCm = f.requireFloat( "min_standoff_distance_cm", 5.0f, 1000.0f );
			cfg.followRig.pendulumLengthCm = f.requireFloat( "pendulum_length_cm", 5.0f, 1000.0f );
			cfg.followRig.pendulumDampingRatio = f.requireFloat( "pendulum_damping_ratio", 0.01f, 5.0f );
			cfg.followRig.pendulumMaxAngleDeg = f.requireFloat( "pendulum_max_angle_deg", 5.0f, 89.0f );
		} );

		r.requireObject( "yoke_servo", [&]( engine::core::ConfigReader& y ) {
			cfg.yokeServo.defaultMaxPanSpeedDegPerSec =
				y.requireFloat( "default_max_pan_speed_deg_per_sec", 1.0f, 2000.0f );
			cfg.yokeServo.defaultMaxTiltSpeedDegPerSec =
				y.requireFloat( "default_max_tilt_speed_deg_per_sec", 1.0f, 2000.0f );
			cfg.yokeServo.defaultMaxPanAccelDegPerSec2 =
				y.requireFloat( "default_max_pan_accel_deg_per_sec2", 1.0f, 20000.0f );
			cfg.yokeServo.defaultMaxTiltAccelDegPerSec2 =
				y.requireFloat( "default_max_tilt_accel_deg_per_sec2", 1.0f, 20000.0f );
			cfg.yokeServo.defaultPanLimitMinDeg = y.requireFloat( "default_pan_limit_min_deg", -720.0f, 0.0f );
			cfg.yokeServo.defaultPanLimitMaxDeg = y.requireFloat( "default_pan_limit_max_deg", 0.0f, 720.0f );
			cfg.yokeServo.defaultTiltLimitMinDeg =
				y.requireFloat( "default_tilt_limit_min_deg", -180.0f, 0.0f );
			cfg.yokeServo.defaultTiltLimitMaxDeg = y.requireFloat( "default_tilt_limit_max_deg", 0.0f, 180.0f );
		} );

		r.requireObject( "photometrics", [&]( engine::core::ConfigReader& p ) {
			cfg.photometrics.tungstenTauHeatSec = p.requireFloat( "tungsten_tau_heat_sec", 0.001f, 10.0f );
			cfg.photometrics.tungstenTauCoolSec = p.requireFloat( "tungsten_tau_cool_sec", 0.001f, 10.0f );
			cfg.photometrics.tungstenFullCctK = p.requireFloat( "tungsten_full_cct_k", 2000.0f, 6500.0f );
			cfg.photometrics.tungstenMinGlowCctK =
				p.requireFloat( "tungsten_min_glow_cct_k", 1200.0f, 3000.0f );
			cfg.photometrics.tungstenWarmShiftExponent =
				p.requireFloat( "tungsten_warm_shift_exponent", 0.1f, 3.0f );
			cfg.photometrics.hmiRampTauSec = p.requireFloat( "hmi_ramp_tau_sec", 0.001f, 30.0f );
			cfg.photometrics.defaultMaxFixtureCandela =
				p.requireFloat( "default_max_fixture_candela", 1.0f, 1e9f );
			cfg.photometrics.defaultKeyToFillRatio = p.requireFloat( "default_key_to_fill_ratio", 1.0f, 64.0f );
			cfg.photometrics.minColorTempK = p.requireFloat( "min_color_temp_k", 1000.0f, 5000.0f );
			cfg.photometrics.maxColorTempK = p.requireFloat( "max_color_temp_k", 6000.0f, 30000.0f );
		} );

		r.requireObject( "dmx_show_control", [&]( engine::core::ConfigReader& d ) {
			cfg.dmxShowControl.defaultUpFadeSec = d.requireFloat( "default_up_fade_sec", 0.0f, 600.0f );
			cfg.dmxShowControl.defaultDownFadeSec = d.requireFloat( "default_down_fade_sec", 0.0f, 600.0f );
			const std::string curveStr = d.requireString( "default_dimmer_curve" );
			bool curveOk = false;
			cfg.dmxShowControl.defaultDimmerCurve = parseDimmerCurve( curveStr, curveOk );
			if ( !curveOk && d.ok() ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "default_dimmer_curve",
						"unknown default_dimmer_curve '" + curveStr + "'" );
			}
			cfg.dmxShowControl.allowAutoFollow = d.requireBool( "allow_auto_follow" );
			cfg.dmxShowControl.blackoutFadeSec = d.requireFloat( "blackout_fade_sec", 0.0f, 60.0f );
		} );

		r.requireObject( "spatial_volumes", [&]( engine::core::ConfigReader& s ) {
			cfg.spatialVolumes.defaultFeatherMarginCm =
				s.requireFloat( "default_feather_margin_cm", 0.0f, 10000.0f );
			cfg.spatialVolumes.blendEpsilon = s.requireFloat( "blend_epsilon", 1e-7f, 0.1f );
			cfg.spatialVolumes.corridorProjectionSamples =
				s.requireUintAtLeast( "corridor_projection_samples", 4u );
		} );

		r.requireObject( "effect_automation", [&]( engine::core::ConfigReader& e ) {
			cfg.effectAutomation.defaultAttackSec = e.requireFloat( "default_attack_sec", 0.0f, 30.0f );
			cfg.effectAutomation.defaultReleaseSec = e.requireFloat( "default_release_sec", 0.0f, 60.0f );
			cfg.effectAutomation.brownoutNominalVoltage01 =
				e.requireFloat( "brownout_nominal_voltage_01", 0.5f, 1.5f );
			cfg.effectAutomation.brownoutCriticalVoltage01 =
				e.requireFloat( "brownout_critical_voltage_01", 0.05f, 0.99f );
			cfg.effectAutomation.blastImpulseScale = e.requireFloat( "blast_impulse_scale", 0.0f, 1.0f );
		} );

		if ( r.ok() ) {
			if ( cfg.trackRig.easeInFraction + cfg.trackRig.easeOutFraction > 0.98f ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "track_rig.ease_in_fraction",
						"ease_in_fraction + ease_out_fraction must not exceed 0.98" );
			}
			if ( cfg.photometrics.tungstenMinGlowCctK >= cfg.photometrics.tungstenFullCctK ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "photometrics.tungsten_min_glow_cct_k",
						"tungsten_min_glow_cct_k must be strictly less than tungsten_full_cct_k" );
			}
			if ( cfg.photometrics.minColorTempK >= cfg.photometrics.maxColorTempK ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "photometrics.min_color_temp_k",
						"min_color_temp_k must be strictly less than max_color_temp_k" );
			}
			if ( cfg.effectAutomation.brownoutCriticalVoltage01 >=
				 cfg.effectAutomation.brownoutNominalVoltage01 ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation,
						"effect_automation.brownout_critical_voltage_01",
						"brownout_critical_voltage_01 must be strictly less than brownout_nominal_voltage_01" );
			}
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<LightingTrackAndAutomationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<LightingTrackAndAutomationConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const LightingTrackAndAutomationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<LightingTrackAndAutomationConfig>(
			"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation" );
	}
};

// ============================================================================
// Pure Dimmer Curves, Effect Transfer Curves & Procedural Practical Modulators
// ============================================================================
[[nodiscard]] inline float evaluateDimmerCurve( float u01, DimmerCurveProfile profile ) noexcept {
	const float u = std::clamp( u01, 0.0f, 1.0f );
	switch ( profile ) {
		case DimmerCurveProfile::Linear:
			return u;
		case DimmerCurveProfile::SCurve:
			return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
		case DimmerCurveProfile::Cie1931Perceptual: {
			// IEC 62386 / CIE 1931 perceived lightness to relative luminance transfer.
			const float lStar = u * 100.0f;
			if ( lStar <= 8.0f ) {
				return lStar / 903.296296f;
			}
			const float f = ( lStar + 16.0f ) / 116.0f;
			return std::clamp( f * f * f, 0.0f, 1.0f );
		}
		case DimmerCurveProfile::SquareLaw:
			return u * u;
	}
	return u;
}

[[nodiscard]] inline float evaluateEffectTransferCurve( float x01, EffectTransferCurve curve,
														float exponent = 2.0f, float knee01 = 0.3f ) noexcept {
	const float x = std::clamp( x01, 0.0f, 1.0f );
	switch ( curve ) {
		case EffectTransferCurve::Linear:
			return x;
		case EffectTransferCurve::Smoothstep:
			return x * x * ( 3.0f - 2.0f * x );
		case EffectTransferCurve::Power:
			return std::pow( x, std::max( exponent, 0.05f ) );
		case EffectTransferCurve::Log: {
			const float k = std::max( exponent, 0.25f );
			const float scale = std::exp2( k ) - 1.0f;
			return std::clamp( std::log2( 1.0f + x * scale ) / k, 0.0f, 1.0f );
		}
		case EffectTransferCurve::ThresholdKnee: {
			const float kn = std::clamp( knee01, 0.0f, 0.99f );
			if ( x <= kn ) {
				return 0.0f;
			}
			const float u = std::clamp( ( x - kn ) / std::max( 1.0f - kn, 1e-4f ), 0.0f, 1.0f );
			return u * u * ( 3.0f - 2.0f * u );
		}
	}
	return x;
}

struct PracticalModulatorOutput {
	float intensityMultiplier = 1.0f;
	float cctDeltaK = 0.0f;
	float duvDelta = 0.0f;
	simd_float3 colorMultiplierRgb{ 1.0f, 1.0f, 1.0f };
	float rotationDegDelta = 0.0f;
};

namespace modulator_detail {

[[nodiscard]] inline double fractD( double x ) noexcept {
	return x - std::floor( x );
}

[[nodiscard]] inline float hash11( double p ) noexcept {
	double x = fractD( p * 0.1031 );
	x *= x + 33.33;
	x *= x + x;
	return static_cast<float>( fractD( x ) );
}

[[nodiscard]] inline float smoothstep01( float edge0, float edge1, float x ) noexcept {
	const float t = std::clamp( ( x - edge0 ) / std::max( edge1 - edge0, 1e-5f ), 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

} // namespace modulator_detail

// Evaluates any of the 7 built-in procedural practical modulators deterministically (0 heap allocs).
// Pass triggerAgeSec >= 0.0f to drive LightningStormPulse or PassingTrainWindows from a trigger event.
[[nodiscard]] inline PracticalModulatorOutput
evaluatePracticalModulator( PracticalModulatorKind kind, double timeSec, float seed, float intensity01 = 1.0f,
							float triggerAgeSec = -1.0f ) noexcept {
	PracticalModulatorOutput out{};
	const float depth = std::clamp( intensity01, 0.0f, 1.0f );
	if ( kind == PracticalModulatorKind::None || depth <= 1e-6f ) {
		return out;
	}

	const double t = ( std::isfinite( timeSec ) ? timeSec : 0.0 ) + static_cast<double>( seed ) * 13.37;
	constexpr double kTwoPiD = 6.28318530717958647692;

	switch ( kind ) {
		case PracticalModulatorKind::None:
			return out;

		case PracticalModulatorKind::FireCandlePlume: {
			const float s1 = static_cast<float>( std::sin( t * 10.68 ) ) * 0.14f;
			const float s2 = static_cast<float>( std::sin( t * 27.02 + 1.1 ) ) * 0.08f;
			const float s3 = static_cast<float>( std::sin( t * 57.18 + 2.4 ) ) * 0.045f;
			const float gust = static_cast<float>( std::sin( t * 3.1 + 0.7 ) );
			const float dip = ( gust > 0.65f ) ? -( gust - 0.65f ) * 1.15f : 0.0f;
			const float raw = std::clamp( 1.0f + s1 + s2 + s3 + dip, 0.30f, 1.32f );
			out.intensityMultiplier = 1.0f + ( raw - 1.0f ) * depth;
			const float trough = std::max( 0.0f, 1.0f - out.intensityMultiplier );
			out.cctDeltaK = -650.0f * trough;
			return out;
		}

		case PracticalModulatorKind::FluorescentBallastFault: {
			const float mains = static_cast<float>( 0.06 * std::sin( kTwoPiD * 120.0 * t ) +
													0.03 * std::sin( kTwoPiD * 60.0 * t ) );
			const double rateT = t * 3.5;
			const double slotIdx = std::floor( rateT );
			const float slotFrac = static_cast<float>( rateT - slotIdx );
			const float bucket = modulator_detail::hash11( slotIdx + static_cast<double>( seed ) * 17.0 );
			float stutter = 1.0f;
			if ( bucket > 0.74f && slotFrac < 0.28f ) {
				stutter = ( static_cast<float>( modulator_detail::fractD( slotFrac * 16.0 ) ) > 0.45f ) ? 0.10f
																										: 1.08f;
			}
			const float raw = std::clamp( ( 1.0f + mains ) * stutter, 0.08f, 1.18f );
			out.intensityMultiplier = 1.0f + ( raw - 1.0f ) * depth;
			out.duvDelta = 0.008f * depth;
			return out;
		}

		case PracticalModulatorKind::ArcWelderStrobe: {
			const double stepT = t * 48.0;
			const double idx = std::floor( stepT );
			const float f = static_cast<float>( stepT - idx );
			const float h0 = modulator_detail::hash11( idx + static_cast<double>( seed ) * 31.0 );
			const float h1 = modulator_detail::hash11( idx + 1.0 + static_cast<double>( seed ) * 31.0 );
			const float n = h0 + ( h1 - h0 ) * f;
			const float burst = ( std::sin( t * 6.2 + static_cast<double>( seed ) ) > -0.20 ) ? 1.0f : 0.06f;
			const float spike = ( n > 0.58f ) ? ( 1.0f + ( n - 0.58f ) * 3.8f ) : ( n * 0.55f );
			const float raw = std::clamp( burst * spike, 0.02f, 2.60f );
			out.intensityMultiplier = 1.0f + ( raw - 1.0f ) * depth;
			if ( out.intensityMultiplier > 1.10f ) {
				out.cctDeltaK = 3500.0f * depth * std::clamp( out.intensityMultiplier - 1.0f, 0.0f, 1.0f );
			}
			return out;
		}

		case PracticalModulatorKind::LightningStormPulse: {
			const float cycleT =
				( triggerAgeSec >= 0.0f )
					? triggerAgeSec
					: static_cast<float>( modulator_detail::fractD( std::max( t, 0.0 ) * 0.25 ) * 4.0 );
			float env = 0.0f;
			if ( cycleT >= 0.0f && cycleT < 0.65f ) {
				const float s0 = std::exp( -cycleT * 22.0f ) * ( 1.0f - std::exp( -cycleT * 850.0f ) );
				const float dt1 = cycleT - 0.11f;
				const float s1 =
					( dt1 > 0.0f ) ? ( 0.74f * std::exp( -dt1 * 30.0f ) * ( 1.0f - std::exp( -dt1 * 750.0f ) ) )
								   : 0.0f;
				const float dt2 = cycleT - 0.23f;
				const float s2 = ( dt2 > 0.0f ) ? ( 0.42f * std::exp( -dt2 * 38.0f ) ) : 0.0f;
				env = std::clamp( ( s0 + s1 + s2 ) * 1.45f, 0.0f, 1.85f );
			}
			out.intensityMultiplier = 1.0f + ( env - 1.0f ) * depth;
			out.cctDeltaK = 2800.0f * std::min( env, 1.0f ) * depth;
			return out;
		}

		case PracticalModulatorKind::PassingTrainWindows: {
			const double localT = ( triggerAgeSec >= 0.0f ) ? static_cast<double>( triggerAgeSec ) : t;
			const float carPhase = static_cast<float>( modulator_detail::fractD( localT / 4.2 ) );
			float mask = 0.04f;
			if ( carPhase < 0.7857f ) {
				const float winPhase =
					static_cast<float>( modulator_detail::fractD( ( carPhase / 0.7857f ) * 6.0f ) );
				const float rise = modulator_detail::smoothstep01( 0.08f, 0.16f, winPhase );
				const float fall = 1.0f - modulator_detail::smoothstep01( 0.68f, 0.76f, winPhase );
				mask = 0.04f + 0.96f * ( rise * fall );
			}
			out.intensityMultiplier = 1.0f + ( mask - 1.0f ) * depth;
			return out;
		}

		case PracticalModulatorKind::WaterCausticBounce: {
			const float w1 = 0.5f + 0.5f * static_cast<float>( std::sin( t * 2.30 + seed * 1.7 ) );
			const float w2 = 0.5f + 0.5f * static_cast<float>( std::sin( t * 3.71 + 1.9 + seed * 3.1 ) );
			const float w3 = 0.5f + 0.5f * static_cast<float>( std::sin( t * 5.83 + 3.4 + seed * 5.3 ) );
			const float caustic = std::pow( ( w1 * w2 + w2 * w3 + w3 * w1 ) * ( 1.0f / 3.0f ), 1.6f );
			const float raw = std::clamp( 0.52f + 1.15f * caustic, 0.35f, 1.75f );
			out.intensityMultiplier = 1.0f + ( raw - 1.0f ) * depth;
			out.colorMultiplierRgb =
				simd_make_float3( 1.0f - 0.14f * depth, 1.0f - 0.02f * depth, 1.0f + 0.08f * depth );
			return out;
		}

		case PracticalModulatorKind::EmergencyDualBeacon: {
			const double rotPhase = modulator_detail::fractD( t * 2.2 );
			const float ang = static_cast<float>( rotPhase * kTwoPiD );
			const float lobeA = std::pow( std::max( 0.0f, std::cos( ang ) ), 6.0f );
			const float lobeB = std::pow( std::max( 0.0f, -std::cos( ang ) ), 6.0f );
			const float raw = std::clamp( 0.12f + 1.35f * std::max( lobeA, lobeB ), 0.05f, 1.80f );
			out.intensityMultiplier = 1.0f + ( raw - 1.0f ) * depth;
			const simd_float3 colA = simd_make_float3( 1.0f, 0.08f, 0.05f ) * lobeA;
			const simd_float3 colB = simd_make_float3( 0.08f, 0.38f, 1.0f ) * lobeB;
			const simd_float3 baseCol = simd_make_float3( 0.18f, 0.18f, 0.20f );
			const simd_float3 rawCol = colA + colB + baseCol;
			const float maxC = std::max( rawCol.x, std::max( rawCol.y, std::max( rawCol.z, 1e-4f ) ) );
			const simd_float3 normCol = rawCol / maxC;
			out.colorMultiplierRgb = simd_make_float3( 1.0f, 1.0f, 1.0f ) * ( 1.0f - depth ) + normCol * depth;
			out.rotationDegDelta = static_cast<float>( rotPhase * 360.0 );
			return out;
		}
	}
	return out;
}

// ============================================================================
// Pillar 1: Location-Based 3D Spatial Lighting Automation Volumes
// ============================================================================
struct LightingVolumeParamTarget {
	LightingParamId param = LightingParamId::IntensityScalar;
	float targetValue = 1.0f;
	AutomationBlendMode blendMode = AutomationBlendMode::Override;
};

struct LightingAutomationVolume {
	uint32_t volumeId = 0u;
	uint32_t targetRigId = kInvalidLightRigId; // kInvalidLightRigId -> all rigs matching targetGroupMask
	uint32_t targetGroupMask = 0xFFFFFFFFu;
	int32_t priority = 0;
	LightingVolumeShape shape = LightingVolumeShape::Box;
	bool enabled = true;
	bool sampleCameraInsteadOfSubject = false;
	float featherMarginCm = 150.0f;

	simd_float3 centerCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 halfExtentsOrEndCm{ 200.0f, 200.0f, 200.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	float radiusCm = 200.0f;
	float altitudeMinZCm = 0.0f;
	float altitudeMaxZCm = 500.0f;
	const ArcLengthSpline* corridorSpline = nullptr;

	std::array<LightingVolumeParamTarget, kMaxParamsPerVolume> paramTargets{};
	uint32_t paramCount = 0u;

	bool addParamTarget( LightingParamId param, float targetValue,
						 AutomationBlendMode blend = AutomationBlendMode::Override ) noexcept {
		if ( paramCount >= kMaxParamsPerVolume ) {
			return false;
		}
		paramTargets[paramCount++] = LightingVolumeParamTarget{ param, targetValue, blend };
		return true;
	}

	[[nodiscard]] static LightingAutomationVolume makeSphere( uint32_t id, int32_t prio, simd_float3 center,
															  float radius, float featherCm ) noexcept {
		LightingAutomationVolume v{};
		v.volumeId = id;
		v.priority = prio;
		v.shape = LightingVolumeShape::Sphere;
		v.centerCm = center;
		v.radiusCm = std::max( radius, 1.0f );
		v.featherMarginCm = std::max( featherCm, 0.0f );
		return v;
	}

	[[nodiscard]] static LightingAutomationVolume
	makeBox( uint32_t id, int32_t prio, simd_float3 center, simd_float3 halfExtents, float featherCm,
			 simd_quatf rot = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ) ) noexcept {
		LightingAutomationVolume v{};
		v.volumeId = id;
		v.priority = prio;
		v.shape = LightingVolumeShape::Box;
		v.centerCm = center;
		v.halfExtentsOrEndCm = simd_max( halfExtents, simd_make_float3( 1.0f, 1.0f, 1.0f ) );
		const float qLenSq = simd_length_squared( rot.vector );
		v.rotation = ( std::isfinite( qLenSq ) && qLenSq > 1e-8f ) ? simd_normalize( rot )
																   : simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		v.featherMarginCm = std::max( featherCm, 0.0f );
		return v;
	}

	[[nodiscard]] static LightingAutomationVolume makeCapsule( uint32_t id, int32_t prio, simd_float3 pointA,
															   simd_float3 pointB, float radius,
															   float featherCm ) noexcept {
		LightingAutomationVolume v{};
		v.volumeId = id;
		v.priority = prio;
		v.shape = LightingVolumeShape::Capsule;
		v.centerCm = pointA;
		v.halfExtentsOrEndCm = pointB;
		v.radiusCm = std::max( radius, 1.0f );
		v.featherMarginCm = std::max( featherCm, 0.0f );
		return v;
	}

	[[nodiscard]] static LightingAutomationVolume makeSplineCorridor( uint32_t id, int32_t prio,
																	  const ArcLengthSpline* spline,
																	  float radius, float featherCm ) noexcept {
		LightingAutomationVolume v{};
		v.volumeId = id;
		v.priority = prio;
		v.shape = LightingVolumeShape::SplineCorridor;
		v.corridorSpline = spline;
		v.radiusCm = std::max( radius, 1.0f );
		v.featherMarginCm = std::max( featherCm, 0.0f );
		return v;
	}

	[[nodiscard]] static LightingAutomationVolume makeAltitudeBand( uint32_t id, int32_t prio, float minZCm,
																	float maxZCm, float featherCm ) noexcept {
		LightingAutomationVolume v{};
		v.volumeId = id;
		v.priority = prio;
		v.shape = LightingVolumeShape::AltitudeBand;
		v.altitudeMinZCm = std::min( minZCm, maxZCm );
		v.altitudeMaxZCm = std::max( minZCm, maxZCm );
		v.featherMarginCm = std::max( featherCm, 0.0f );
		return v;
	}

	[[nodiscard]] float signedDistanceCm( simd_float3 worldPointCm,
										  uint32_t corridorSamples = 24u ) const noexcept {
		switch ( shape ) {
			case LightingVolumeShape::Sphere:
				return simd_length( worldPointCm - centerCm ) - radiusCm;
			case LightingVolumeShape::Box: {
				const simd_float3 rel = worldPointCm - centerCm;
				const float qLenSq = simd_length_squared( rotation.vector );
				const simd_quatf safeRot = ( std::isfinite( qLenSq ) && qLenSq > 1e-8f )
											   ? simd_normalize( rotation )
											   : simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
				const simd_float3 local = simd_act( simd_inverse( safeRot ), rel );
				const simd_float3 halfExt =
					simd_max( halfExtentsOrEndCm, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
				const simd_float3 q = simd_abs( local ) - halfExt;
				const float outside = simd_length( simd_max( q, simd_make_float3( 0.0f, 0.0f, 0.0f ) ) );
				const float inside = std::min( std::max( q.x, std::max( q.y, q.z ) ), 0.0f );
				return outside + inside;
			}
			case LightingVolumeShape::Capsule: {
				const simd_float3 ab = halfExtentsOrEndCm - centerCm;
				const float abLenSq = simd_length_squared( ab );
				const float t =
					( abLenSq > 1e-6f )
						? std::clamp( simd_dot( worldPointCm - centerCm, ab ) / abLenSq, 0.0f, 1.0f )
						: 0.0f;
				return simd_length( worldPointCm - ( centerCm + ab * t ) ) - radiusCm;
			}
			case LightingVolumeShape::SplineCorridor: {
				if ( corridorSpline == nullptr || corridorSpline->knotCount() == 0u ) {
					return std::numeric_limits<float>::max();
				}
				float distCm = std::numeric_limits<float>::max();
				(void)corridorSpline->projectPointGlobalArcCm( worldPointCm, corridorSamples, 8u, &distCm );
				return distCm - radiusCm;
			}
			case LightingVolumeShape::AltitudeBand:
				return std::max( altitudeMinZCm - worldPointCm.z, worldPointCm.z - altitudeMaxZCm );
		}
		return std::numeric_limits<float>::max();
	}

	// Smooth C2 quintic Hermite feather weight: 1 inside core (sdf <= 0), 0 at sdf >= featherMarginCm.
	[[nodiscard]] float evaluateWeight( simd_float3 worldPointCm,
										uint32_t corridorSamples = 24u ) const noexcept {
		if ( !enabled ) {
			return 0.0f;
		}
		const float sdf = signedDistanceCm( worldPointCm, corridorSamples );
		if ( !std::isfinite( sdf ) ) {
			return 0.0f;
		}
		if ( sdf <= 0.0f ) {
			return 1.0f;
		}
		if ( featherMarginCm <= 1e-5f || sdf >= featherMarginCm ) {
			return 0.0f;
		}
		const float u = 1.0f - ( sdf / featherMarginCm );
		return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
	}
};

// ============================================================================
// Pillar 2: Event / Trigger-Based Automation Rule Descriptor
// ============================================================================
struct LightingTriggerRule {
	uint32_t triggerId = 0u;
	LightingTriggerKind kind = LightingTriggerKind::OnNamedEvent;
	TriggerActionKind action = TriggerActionKind::FireDmxCue;
	TriggerConflictPolicy conflictPolicy = TriggerConflictPolicy::Interrupt;
	bool enabled = true;
	bool oneShot = false;
	float cooldownSec = 0.0f;
	float activeDurationSec = 1.0f;

	uint32_t targetZoneId = 0u;
	float zoneWeightThreshold = 0.5f;
	float zoneWeightHysteresis = 0.1f;

	uint32_t sourceRigId = kInvalidLightRigId;
	float markerArcOrU = 0.0f;
	bool markerUseNormalizedU = false;

	uint32_t eventOrCueId = 0u;

	EffectChannelKind thresholdChannel = EffectChannelKind::PowerGridVoltage01;
	uint32_t thresholdCustomSlot = 0u;
	float thresholdValue = 0.5f;
	float thresholdHysteresis = 0.05f;
	bool triggerBelowThreshold = false;

	uint32_t actionTargetRigId = kInvalidLightRigId;
	uint32_t actionCueId = 0u;
	float actionFadeDurationSec = -1.0f;
	CinemaGelId actionGelId = CinemaGelId::None;
	float actionGelMix01 = 1.0f;
	PracticalModulatorKind actionModulator = PracticalModulatorKind::None;
	float actionPayloadValue = 1.0f;
};

// ============================================================================
// Pillar 3 & Multi-Driver Keyframe Parameter Automation Lane
// ============================================================================
struct AutomationKeyframe {
	float domain = 0.0f;
	float value = 0.0f;
	float inTangent = 0.0f;
	float outTangent = 0.0f;
};

struct LightingAutomationLane {
	uint32_t laneId = 0u;
	uint32_t targetRigId = kInvalidLightRigId;
	uint32_t targetGroupMask = 0xFFFFFFFFu;
	LightingParamId param = LightingParamId::IntensityScalar;
	AutomationDriverKind driver = AutomationDriverKind::ElapsedTimeSec;
	AutomationInterpMode interp = AutomationInterpMode::Linear;
	AutomationBlendMode blend = AutomationBlendMode::Override;
	int32_t priority = 0;
	float layerWeight = 1.0f;
	bool enabled = true;
	bool loopDriver = false;
	float loopPeriod = 0.0f;
	uint32_t driverSourceId = 0u;
	EffectChannelKind driverEffectChannel = EffectChannelKind::AudioBass01;
	std::vector<AutomationKeyframe> keyframes{};

	bool addKeyframe( float domain, float value, float inTan = 0.0f, float outTan = 0.0f ) {
		if ( !std::isfinite( domain ) || !std::isfinite( value ) || !std::isfinite( inTan ) ||
			 !std::isfinite( outTan ) ) {
			return false;
		}
		keyframes.push_back( AutomationKeyframe{ domain, value, inTan, outTan } );
		std::sort( keyframes.begin(), keyframes.end(),
				   []( const AutomationKeyframe& a, const AutomationKeyframe& b ) noexcept {
					   return a.domain < b.domain;
				   } );
		return true;
	}

	// Zero-allocation curve evaluation at scalar driver domain x.
	[[nodiscard]] float evaluateAt( float x ) const noexcept {
		if ( keyframes.empty() ) {
			return 0.0f;
		}
		if ( keyframes.size() == 1u || !std::isfinite( x ) ) {
			return keyframes[0].value;
		}
		float q = x;
		if ( loopDriver && loopPeriod > 1e-5f ) {
			q = std::fmod( q, loopPeriod );
			if ( q < 0.0f ) {
				q += loopPeriod;
			}
		}
		if ( q <= keyframes.front().domain ) {
			return keyframes.front().value;
		}
		if ( q >= keyframes.back().domain ) {
			return keyframes.back().value;
		}

		const auto it = std::upper_bound(
			keyframes.begin(), keyframes.end(), q,
			[]( float val, const AutomationKeyframe& k ) noexcept { return val < k.domain; } );
		const size_t i1 = std::clamp<size_t>( static_cast<size_t>( std::distance( keyframes.begin(), it ) ),
											  size_t( 1u ), keyframes.size() - size_t( 1u ) );
		const size_t i0 = i1 - 1u;
		const AutomationKeyframe& k0 = keyframes[i0];
		const AutomationKeyframe& k1 = keyframes[i1];
		const float span = std::max( k1.domain - k0.domain, 1e-6f );
		const float u = std::clamp( ( q - k0.domain ) / span, 0.0f, 1.0f );

		switch ( interp ) {
			case AutomationInterpMode::Step:
				return k0.value;
			case AutomationInterpMode::Linear:
				return k0.value + ( k1.value - k0.value ) * u;
			case AutomationInterpMode::CubicHermite: {
				const float u2 = u * u;
				const float u3 = u2 * u;
				const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
				const float h10 = u3 - 2.0f * u2 + u;
				const float h01 = -2.0f * u3 + 3.0f * u2;
				const float h11 = u3 - u2;
				return h00 * k0.value + h10 * span * k0.outTangent + h01 * k1.value + h11 * span * k1.inTangent;
			}
			case AutomationInterpMode::CatmullRom: {
				const size_t iPrev = ( i0 > 0u ) ? ( i0 - 1u ) : i0;
				const size_t iNext = ( i1 + 1u < keyframes.size() ) ? ( i1 + 1u ) : i1;
				const AutomationKeyframe& kp = keyframes[iPrev];
				const AutomationKeyframe& kn = keyframes[iNext];
				const float m0 = ( i0 > 0u )
									 ? ( ( k1.value - kp.value ) / std::max( k1.domain - kp.domain, 1e-6f ) )
									 : ( ( k1.value - k0.value ) / span );
				const float m1 = ( i1 + 1u < keyframes.size() )
									 ? ( ( kn.value - k0.value ) / std::max( kn.domain - k0.domain, 1e-6f ) )
									 : ( ( k1.value - k0.value ) / span );
				const float u2 = u * u;
				const float u3 = u2 * u;
				const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
				const float h10 = u3 - 2.0f * u2 + u;
				const float h01 = -2.0f * u3 + 3.0f * u2;
				const float h11 = u3 - u2;
				return h00 * k0.value + h10 * span * m0 + h01 * k1.value + h11 * span * m1;
			}
			case AutomationInterpMode::PerceptualSquareDimmer: {
				const float up = u * u;
				return k0.value + ( k1.value - k0.value ) * up;
			}
			case AutomationInterpMode::LogStops: {
				if ( k0.value > 1e-6f && k1.value > 1e-6f ) {
					const float log0 = std::log2( k0.value );
					const float log1 = std::log2( k1.value );
					return std::exp2( log0 + ( log1 - log0 ) * u );
				}
				return k0.value + ( k1.value - k0.value ) * u;
			}
		}
		return k0.value + ( k1.value - k0.value ) * u;
	}
};

// ============================================================================
// Pillar 4: Effect-Based Automation Binding Descriptor
// ============================================================================
struct EffectAutomationBinding {
	uint32_t bindingId = 0u;
	uint32_t targetRigId = kInvalidLightRigId;
	uint32_t targetGroupMask = 0xFFFFFFFFu;
	EffectChannelKind channel = EffectChannelKind::PowerGridVoltage01;
	uint32_t customChannelSlot = 0u;
	LightingParamId targetParam = LightingParamId::IntensityScalar;
	EffectTransferCurve curve = EffectTransferCurve::Linear;
	AutomationBlendMode blend = AutomationBlendMode::Multiply;
	int32_t priority = 10;
	float inputMin = 0.0f;
	float inputMax = 1.0f;
	bool invertInput = false;
	float outputAtZero = 1.0f;
	float outputAtOne = 0.25f;
	float curveExponent = 2.0f;
	float thresholdKnee01 = 0.3f;
	float attackSec = 0.05f;
	float releaseSec = 0.35f;
	float pendulumImpulseGain = 0.0f;
	bool enabled = true;
};

// ============================================================================
// Motorized Pan/Tilt Moving-Head Yoke Servo
// ============================================================================
struct MovingHeadYokeParams {
	bool enabled = false;
	bool allowMultiTurnWrap = true;
	float maxPanSpeedDps = 180.0f;
	float maxTiltSpeedDps = 150.0f;
	float maxPanAccelDps2 = 540.0f;
	float maxTiltAccelDps2 = 480.0f;
	float panLimitMinDeg = -270.0f;
	float panLimitMaxDeg = 270.0f;
	float tiltLimitMinDeg = -120.0f;
	float tiltLimitMaxDeg = 120.0f;
};

struct MovingHeadYokeServo {
	float yawDeg = 0.0f;
	float pitchDeg = 0.0f;
	float yawVelDps = 0.0f;
	float pitchVelDps = 0.0f;
	bool initialized = false;

	void reset( float initYawDeg, float initPitchDeg ) noexcept {
		yawDeg = initYawDeg;
		pitchDeg = initPitchDeg;
		yawVelDps = 0.0f;
		pitchVelDps = 0.0f;
		initialized = true;
	}

	static void directionToYawPitchDeg( simd_float3 unitDir, float& outYawDeg, float& outPitchDeg,
										float fallbackYawDeg = 0.0f ) noexcept {
		const float horiz = std::hypot( unitDir.x, unitDir.y );
		if ( horiz < 1e-4f ) {
			outYawDeg = fallbackYawDeg;
		} else {
			outYawDeg = std::atan2( unitDir.y, unitDir.x ) * kLightTrackRadToDeg;
		}
		outPitchDeg = std::asin( std::clamp( unitDir.z, -1.0f, 1.0f ) ) * kLightTrackRadToDeg;
	}

	[[nodiscard]] static simd_float3 yawPitchDegToDirection( float yawDegIn, float pitchDegIn ) noexcept {
		const float yr = yawDegIn * kLightTrackDegToRad;
		const float pr = pitchDegIn * kLightTrackDegToRad;
		const float cp = std::cos( pr );
		return detail::safeNormalize3(
			simd_make_float3( cp * std::cos( yr ), cp * std::sin( yr ), std::sin( pr ) ),
			simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	}

	static void stepAxis( float& posDeg, float& velDps, float targetDeg, float minDeg, float maxDeg,
						  float maxSpeedDps, float maxAccelDps2, float dtSec, bool& outClamped ) noexcept {
		const float safeSpeed = std::max( maxSpeedDps, 1.0f );
		const float safeAccel = std::max( maxAccelDps2, 1.0f );
		const float clampedTarget = std::clamp( targetDeg, minDeg, maxDeg );
		if ( std::abs( clampedTarget - targetDeg ) > 1e-4f ) {
			outClamped = true;
		}
		const float err = clampedTarget - posDeg;
		const float maxDv = safeAccel * dtSec;
		const float absErr = std::abs( err );
		if ( absErr <= 1e-4f && std::abs( velDps ) <= maxDv ) {
			const float desiredStopVel = err / std::max( dtSec, 1e-6f );
			velDps = std::clamp( velDps + std::clamp( desiredStopVel - velDps, -maxDv, maxDv ), -safeSpeed,
								 safeSpeed );
			posDeg = std::clamp( posDeg + velDps * dtSec, minDeg, maxDeg );
			if ( std::abs( clampedTarget - posDeg ) <= 1e-4f ) {
				posDeg = clampedTarget;
				velDps = 0.0f;
			}
			return;
		}
		const float signErr = ( err >= 0.0f ) ? 1.0f : -1.0f;
		// Exact discrete-time braking speed solving v*dt + v^2/(2*a) = |err| (zero overshoot & exact accel
		// bound).
		const float brakingSpeed = -maxDv + std::sqrt( maxDv * maxDv + 2.0f * safeAccel * absErr );
		const float stopInOneStep = absErr / std::max( dtSec, 1e-6f );
		const float desiredVel = signErr * std::min( safeSpeed, std::min( brakingSpeed, stopInOneStep ) );
		velDps = std::clamp( velDps + std::clamp( desiredVel - velDps, -maxDv, maxDv ), -safeSpeed, safeSpeed );
		float nextPos = posDeg + velDps * dtSec;
		if ( nextPos < minDeg ) {
			nextPos = minDeg;
			if ( velDps < 0.0f ) {
				velDps = 0.0f;
			}
			outClamped = true;
		} else if ( nextPos > maxDeg ) {
			nextPos = maxDeg;
			if ( velDps > 0.0f ) {
				velDps = 0.0f;
			}
			outClamped = true;
		}
		posDeg = nextPos;
	}

	[[nodiscard]] simd_float3 update( simd_float3 desiredUnitDir, const MovingHeadYokeParams& p, float dtSec,
									  bool& outTravelClamped, bool snapToTarget = false ) noexcept {
		outTravelClamped = false;
		const float priorYawDeg = initialized ? yawDeg : 0.0f;
		float targetYaw = priorYawDeg;
		float targetPitch = 0.0f;
		directionToYawPitchDeg( desiredUnitDir, targetYaw, targetPitch, priorYawDeg );

		if ( !p.enabled ) {
			yawDeg = targetYaw;
			pitchDeg = targetPitch;
			yawVelDps = 0.0f;
			pitchVelDps = 0.0f;
			initialized = true;
			return desiredUnitDir;
		}

		float wrappedTargetYaw = targetYaw;
		if ( p.allowMultiTurnWrap && initialized ) {
			const float kApprox = std::round( ( yawDeg - targetYaw ) / 360.0f );
			float bestDist = std::numeric_limits<float>::max();
			bool foundInRange = false;
			for ( int k = static_cast<int>( kApprox ) - 2; k <= static_cast<int>( kApprox ) + 2; ++k ) {
				const float cand = targetYaw + static_cast<float>( k ) * 360.0f;
				if ( cand >= p.panLimitMinDeg - 1e-4f && cand <= p.panLimitMaxDeg + 1e-4f ) {
					const float d = std::abs( cand - yawDeg );
					if ( d < bestDist ) {
						bestDist = d;
						wrappedTargetYaw = std::clamp( cand, p.panLimitMinDeg, p.panLimitMaxDeg );
						foundInRange = true;
					}
				}
			}
			if ( !foundInRange ) {
				wrappedTargetYaw = std::clamp( targetYaw, p.panLimitMinDeg, p.panLimitMaxDeg );
				outTravelClamped = true;
			}
		} else {
			if ( targetYaw < p.panLimitMinDeg || targetYaw > p.panLimitMaxDeg ) {
				outTravelClamped = true;
			}
			wrappedTargetYaw = std::clamp( targetYaw, p.panLimitMinDeg, p.panLimitMaxDeg );
		}

		const float clampedPitch = std::clamp( targetPitch, p.tiltLimitMinDeg, p.tiltLimitMaxDeg );
		if ( std::abs( clampedPitch - targetPitch ) > 1e-4f ) {
			outTravelClamped = true;
		}

		if ( !initialized || snapToTarget ) {
			yawDeg = wrappedTargetYaw;
			pitchDeg = clampedPitch;
			yawVelDps = 0.0f;
			pitchVelDps = 0.0f;
			initialized = true;
			return yawPitchDegToDirection( yawDeg, pitchDeg );
		}

		if ( dtSec <= 0.0f ) {
			return yawPitchDegToDirection( yawDeg, pitchDeg );
		}

		stepAxis( yawDeg, yawVelDps, wrappedTargetYaw, p.panLimitMinDeg, p.panLimitMaxDeg, p.maxPanSpeedDps,
				  p.maxPanAccelDps2, dtSec, outTravelClamped );
		stepAxis( pitchDeg, pitchVelDps, clampedPitch, p.tiltLimitMinDeg, p.tiltLimitMaxDeg, p.maxTiltSpeedDps,
				  p.maxTiltAccelDps2, dtSec, outTravelClamped );
		return yawPitchDegToDirection( yawDeg, pitchDeg );
	}
};

// ============================================================================
// Lighting Rig Descriptor & Live Scene Frame Inputs
// ============================================================================
struct LightingRigDesc {
	uint32_t rigId = 0u;
	LightingRigKind rigKind = LightingRigKind::StaticFixture;
	GafferModifierKind gafferKind = GafferModifierKind::None;
	LampEmitterTechnology emitterTech = LampEmitterTechnology::LedSolidState;
	LightGroupId groupId = LightGroupId::Key;
	AreaLightShape shape = kAreaShapeRect;
	uint32_t areaFlags = kAreaFlagNone;
	uint64_t channelMask = kLightChannelAll;
	bool enabled = true;
	bool castsShadows = true;

	// Static / anchor transform
	simd_float3 basePositionCm{ 0.0f, 0.0f, 250.0f };
	simd_float3 baseAimTargetCm{ 0.0f, 0.0f, 150.0f };
	simd_float3 subjectAimOffsetCm{ 0.0f, 0.0f, 150.0f };

	// Spatial spline track parameters (TimeSpeedTrolley / SubjectProjectedOverheadCart / DualPathAimRail)
	const ArcLengthSpline* primarySpline = nullptr;
	const ArcLengthSpline* aimSpline = nullptr;
	LightingTrackWrap trackWrap = LightingTrackWrap::Clamp;
	float trolleySpeedCmPerSec = 150.0f;
	bool useEasedNormalizedTime = false;
	float easedDurationSec = 6.0f;
	bool dualRailSyncByArcFraction = true;
	float dualRailAimLeadCm = 0.0f;
	float projectedSubjectLookBlend = 0.85f;
	bool scrubDeterministic = true;

	// CondorCraneBoomRig parameters
	simd_float3 cranePivotCm{ 0.0f, 0.0f, 0.0f };
	bool craneAnchorToSubject = true;
	float craneYawDeg = 0.0f;
	float craneBaseArmCm = 300.0f;
	float craneExtendedArmCm = 900.0f;
	float craneBaseElevationCm = 240.0f;
	float craneExtendedElevationCm = 620.0f;
	float craneBasePitchRad = -0.35f;
	float craneExtendedPitchRad = -0.55f;
	float craneExtension01 = 0.0f;

	// Subject-anchored follow parameters (RembrandtKeyFollow / RimBacklightFollow / EyeCatchlightFollow)
	float followAzimuthDeg = 45.0f;
	float followElevationDeg = 35.0f;
	float followStandoffCm = 240.0f;
	float followSideSign = 1.0f;
	bool rembrandtRelativeToCamera = true;
	float followOmega = 12.0f; // 0 = exact kinematic lock (zero lag)
	simd_float3 eyeCatchlightLocalOffsetCm{ 18.0f, 12.0f, 10.0f };

	// SearchlightSweepRig parameters
	float sweepCenterYawDeg = 0.0f;
	float sweepHalfAngleDeg = 40.0f;
	float sweepPitchDeg = -25.0f;
	float sweepFreqHz = 0.25f;
	float searchlightLockOnRangeCm = 2500.0f;
	float searchlightLockOnConeDeg = 22.0f;
	float searchlightPredictiveLeadSec = 0.25f;

	// PassingVehicleOrTrainSweep parameters
	simd_float3 sweepStartOffsetCm{ -600.0f, 250.0f, 130.0f };
	simd_float3 sweepEndOffsetCm{ 600.0f, 250.0f, 130.0f };
	float sweepSpeedCmPerSec = 400.0f;
	float sweepPeriodSec = 5.0f;
	bool sweepTriggerOnly = false;

	// HandheldLanternPendulum parameters
	simd_float3 carrierHandOffsetCm{ 25.0f, -22.0f, 115.0f };
	float pendulumLengthCm = 45.0f;
	float pendulumDampingRatio = 0.18f;
	float pendulumMaxAngleDeg = 55.0f;
	float walkBobAmplitudeCm = 3.5f;
	float walkBobFreqHz = 1.85f;

	// GafferFlagOrBounceRig parameters
	uint32_t masterKeyRigId = kInvalidLightRigId;
	float gafferAzimuthOffsetDeg = 0.0f;
	float gafferDistanceCm = 140.0f;
	float gafferHeightOffsetCm = 150.0f;
	float scrimDistanceFraction01 = 0.5f;
	float negativeFillAbsorption01 = 0.85f;
	float bounceReflectance01 = 0.85f;

	// Motorized moving-head yoke servo
	MovingHeadYokeParams yoke{};

	// Base photometric, gel, optics & modulator parameters
	float baseIntensityScalar = 1.0f;
	float baseLuminousFluxLm = 3000.0f;
	float baseExposureOffsetEv = 0.0f;
	float baseColorTemperatureK = 5600.0f;
	float baseDuvTint = 0.0f;
	CinemaGelId baseGelA = CinemaGelId::None;
	CinemaGelId baseGelB = CinemaGelId::None;
	float baseGelCrossfade01 = 0.0f;
	float baseGelMix01 = 0.0f;
	float baseSpotInnerConeDeg = 18.0f;
	float baseSpotOuterConeDeg = 35.0f;
	float baseSoftboxWidthCm = 100.0f;
	float baseSoftboxHeightCm = 100.0f;
	float baseDiskRadiusCm = 25.0f;
	float influenceRadiusCm = 2500.0f;
	float baseDiffusionFrost01 = 0.0f;
	simd_float4 baseBarnDoorsDeg{ 0.0f, 0.0f, 0.0f, 0.0f };
	uint16_t iesSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	uint16_t goboSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	uint16_t emitterTexSlice = static_cast<uint16_t>( kAreaInvalidTexSlice );
	float baseGoboRotationDeg = 0.0f;
	float baseGoboRotationSpeedDps = 0.0f;
	float baseGoboFocusBlur01 = 0.0f;
	float goboFovDeg = 55.0f;
	float baseVolumetricScatterGain = 1.0f;
	float baseShadowSoftnessRadiusCm = 10.0f;
	float baseStrobeRateHz = 0.0f;
	float baseTrackSpeedMultiplier = 1.0f;
	float flickerSeed = 0.0f;
	PracticalModulatorKind practicalModulator = PracticalModulatorKind::None;
	float practicalModulatorDepth01 = 1.0f;

	// Photometric coupled locks
	float lockConstantIlluminanceLux = 0.0f; // > 0 solves I(d) = E_target * d^2
	float maxFixtureCandela = 500000.0f;
	uint32_t contrastLockMasterRigId = kInvalidLightRigId;
	float targetKeyToFillRatio = 4.0f;
	ContrastRatioConvention contrastConvention = ContrastRatioConvention::DirectKeyToFill;

	// Tungsten filament overrides (<= 0 uses engine config defaults)
	float tungstenTauHeatSec = 0.0f;
	float tungstenTauCoolSec = 0.0f;
	float tungstenFullCctK = 0.0f;
	float tungstenMinGlowCctK = 0.0f;
};

struct LightingSceneFrameInput {
	simd_float3 subjectPosCm{ 0.0f, 0.0f, 0.0f };
	simd_float3 subjectVelCmPerSec{ 0.0f, 0.0f, 0.0f };
	simd_float3 subjectForwardDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraPosCm{ -300.0f, 0.0f, 165.0f };
	simd_float3 cameraForwardDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraRightDir{ 0.0f, -1.0f, 0.0f };
	simd_float3 cameraUpDir{ 0.0f, 0.0f, 1.0f };
	float groundHeightCm = 0.0f;
	float dtSec = 1.0f / 60.0f;
	uint32_t frameIndex = 0u;
	LightingEffectInputState effects{};
	LightingCollisionQuery collision{};
	engine::events::EventBus* eventBus = nullptr;
};

// ============================================================================
// LightingTrackAndAutomationEngine: Zero-Alloc Unified Soundstage Controller
// ============================================================================
class LightingTrackAndAutomationEngine {
public:
	using LightingCueCallback = void ( * )( void* ctx, const LightingCueEvent& ev ) noexcept;

	LightingTrackAndAutomationEngine() { configure( LightingTrackAndAutomationConfig{} ); }

	explicit LightingTrackAndAutomationEngine( const LightingTrackAndAutomationConfig& cfg ) {
		configure( cfg );
	}

	void configure( const LightingTrackAndAutomationConfig& cfg ) {
		cfg_ = cfg;
		rigs_.reserve( cfg.maxRigs );
		evaluatedStates_.reserve( cfg.maxRigs );
		dmxChannels_.reserve( cfg.maxRigs );
		lanes_.reserve( cfg.maxAutomationLanes );
		volumes_.reserve( cfg.maxSpatialVolumes );
		volumeWeights_.reserve( cfg.maxSpatialVolumes );
		triggers_.reserve( cfg.maxTriggers );
		dmxCues_.reserve( cfg.maxDmxCues );
		dmxCueTargets_.reserve( static_cast<size_t>( cfg.maxDmxCues ) * 4u );
		effectBindings_.reserve( cfg.maxEffectBindings );
		emittedCues_.reserve( cfg.maxCueEventQueue );
		const size_t opCap = static_cast<size_t>( cfg.maxAutomationLanes ) +
							 static_cast<size_t>( cfg.maxSpatialVolumes ) * kMaxParamsPerVolume +
							 static_cast<size_t>( cfg.maxEffectBindings ) + 16u;
		paramOpsScratch_.reserve( opCap );
		groupSubmasters_.fill( 1.0f );
		grandMaster01_ = 1.0f;
		blackoutActive_ = false;
		blackoutGain_ = 1.0f;
	}

	[[nodiscard]] const LightingTrackAndAutomationConfig& config() const noexcept { return cfg_; }

	void clear() noexcept {
		rigs_.clear();
		evaluatedStates_.clear();
		dmxChannels_.clear();
		lanes_.clear();
		volumes_.clear();
		volumeWeights_.clear();
		triggers_.clear();
		dmxCues_.clear();
		dmxCueTargets_.clear();
		effectBindings_.clear();
		emittedCues_.clear();
		pendingEventCount_ = 0u;
		activeCueIndex_ = kInvalidLightRigId;
		activeCueId_ = 0u;
		cueElapsedSec_ = 0.0f;
		cueAutoFollowFired_ = false;
		cueFadeOverrideSec_ = -1.0f;
		groupSubmasters_.fill( 1.0f );
		grandMaster01_ = 1.0f;
		blackoutActive_ = false;
		blackoutGain_ = 1.0f;
		timeCtx_ = LightingTimeContext{};
	}

	// ---- Registration API (Setup Time) ----

	uint32_t addRig( const LightingRigDesc& desc ) {
		if ( desc.rigId == kInvalidLightRigId ) {
			return kInvalidLightRigId;
		}
		if ( cfg_.maxRigs > 0u && rigs_.size() >= cfg_.maxRigs ) {
			return kInvalidLightRigId;
		}
		if ( findRigIndex( desc.rigId ) != kInvalidLightRigId ) {
			return kInvalidLightRigId;
		}

		RigSlot slot{};
		slot.desc = desc;
		if ( slot.desc.rigKind == LightingRigKind::EyeCatchlightFollow ) {
			if ( slot.desc.channelMask == kLightChannelAll ) {
				slot.desc.channelMask = kHeroEyeChannel;
			}
			slot.desc.castsShadows = false;
		}
		if ( slot.desc.maxFixtureCandela <= 0.0f ) {
			slot.desc.maxFixtureCandela = cfg_.photometrics.defaultMaxFixtureCandela;
		}
		slot.filamentThermal01 = std::clamp( slot.desc.baseIntensityScalar, 0.0f, 1.0f );
		slot.craneExtensionState = std::clamp( slot.desc.craneExtension01, 0.0f, 1.0f );
		slot.craneInit = true;
		slot.smoothedPosCm = slot.desc.basePositionCm;
		slot.smoothedAimCm = slot.desc.baseAimTargetCm;
		slot.lastEvaluatedTrackSpeedMult = std::max( slot.desc.baseTrackSpeedMultiplier, 0.01f );
		rigs_.push_back( slot );

		AutomatedLightRigState initState{};
		initState.rigId = slot.desc.rigId;
		initState.rigKind = slot.desc.rigKind;
		initState.gafferKind = slot.desc.gafferKind;
		initState.groupId = slot.desc.groupId;
		initState.shape = slot.desc.shape;
		initState.channelMask = slot.desc.channelMask;
		evaluatedStates_.push_back( initState );

		dmxChannels_.push_back( DmxRigChannelState{} );
		const size_t newIdx = rigs_.size() - 1u;
		initDmxChannelFromRig( newIdx );

		return static_cast<uint32_t>( newIdx );
	}

	bool addSpatialVolume( const LightingAutomationVolume& vol ) {
		if ( cfg_.maxSpatialVolumes > 0u && volumes_.size() >= cfg_.maxSpatialVolumes ) {
			return false;
		}
		for ( const LightingAutomationVolume& existing : volumes_ ) {
			if ( existing.volumeId == vol.volumeId ) {
				return false;
			}
		}
		volumes_.push_back( vol );
		volumeWeights_.push_back( 0.0f );
		ensureParamOpsScratchCapacity();
		return true;
	}

	bool addAutomationLane( const LightingAutomationLane& lane ) {
		if ( cfg_.maxAutomationLanes > 0u && lanes_.size() >= cfg_.maxAutomationLanes ) {
			return false;
		}
		for ( const LightingAutomationLane& existing : lanes_ ) {
			if ( existing.laneId == lane.laneId ) {
				return false;
			}
		}
		lanes_.push_back( lane );
		ensureParamOpsScratchCapacity();
		return true;
	}

	bool addTriggerRule( const LightingTriggerRule& rule ) {
		if ( cfg_.maxTriggers > 0u && triggers_.size() >= cfg_.maxTriggers ) {
			return false;
		}
		for ( const TriggerSlot& existing : triggers_ ) {
			if ( existing.rule.triggerId == rule.triggerId ) {
				return false;
			}
		}
		TriggerSlot slot{};
		slot.rule = rule;
		triggers_.push_back( slot );
		return true;
	}

	bool addEffectBinding( const EffectAutomationBinding& binding ) {
		if ( cfg_.maxEffectBindings > 0u && effectBindings_.size() >= cfg_.maxEffectBindings ) {
			return false;
		}
		for ( const EffectBindingSlot& existing : effectBindings_ ) {
			if ( existing.binding.bindingId == binding.bindingId ) {
				return false;
			}
		}
		EffectBindingSlot slot{};
		slot.binding = binding;
		effectBindings_.push_back( slot );
		ensureParamOpsScratchCapacity();
		return true;
	}

	bool addDmxCue( uint32_t cueId, std::span<const DmxRigCueTarget> targets, float upFadeSec = -1.0f,
					float downFadeSec = -1.0f, float delaySec = 0.0f, float autoFollowSec = -1.0f,
					uint32_t autoFollowNextCueId = 0u,
					DimmerCurveProfile curve = DimmerCurveProfile::Cie1931Perceptual ) {
		if ( cfg_.maxDmxCues > 0u && dmxCues_.size() >= cfg_.maxDmxCues ) {
			return false;
		}
		if ( findCueIndex( cueId ) != kInvalidLightRigId ) {
			return false;
		}
		DmxCueDescriptor desc{};
		desc.cueId = cueId;
		desc.upFadeSec = ( upFadeSec >= 0.0f ) ? upFadeSec : cfg_.dmxShowControl.defaultUpFadeSec;
		desc.downFadeSec = ( downFadeSec >= 0.0f ) ? downFadeSec : cfg_.dmxShowControl.defaultDownFadeSec;
		desc.delaySec = std::max( delaySec, 0.0f );
		desc.autoFollowSec = autoFollowSec;
		desc.autoFollowNextCueId = autoFollowNextCueId;
		desc.dimmerCurve = curve;
		desc.targetOffset = static_cast<uint32_t>( dmxCueTargets_.size() );
		desc.targetCount = static_cast<uint32_t>( targets.size() );
		for ( const DmxRigCueTarget& t : targets ) {
			dmxCueTargets_.push_back( t );
		}
		dmxCues_.push_back( desc );
		return true;
	}

	// ---- Runtime Controls (0 Steady-State Heap Allocations) ----

	void setCueCallback( LightingCueCallback cb, void* ctx ) noexcept {
		cueCallback_ = cb;
		cueCallbackCtx_ = ctx;
	}

	void play() noexcept { timeCtx_.playbackState = TimelinePlaybackState::Playing; }
	void pause() noexcept { timeCtx_.playbackState = TimelinePlaybackState::Paused; }
	void stop() noexcept {
		timeCtx_.playbackState = TimelinePlaybackState::Stopped;
		timeCtx_.timelineElapsedSec = 0.0;
		timeCtx_.musicalBeatPhase = 0.0;
	}
	void setTimeScale( float scale ) noexcept { timeCtx_.timeScale = std::clamp( scale, 0.0f, 32.0f ); }
	void setReversePlayback( bool rev ) noexcept { timeCtx_.reversePlayback = rev; }
	void setWorldTimeOfDayHours( float hours ) noexcept {
		float h = std::fmod( hours, 24.0f );
		if ( h < 0.0f ) {
			h += 24.0f;
		}
		timeCtx_.worldTimeOfDayHours = h;
	}
	void setBpm( float bpm ) noexcept { timeCtx_.bpm = std::clamp( bpm, 20.0f, 300.0f ); }

	[[nodiscard]] const LightingTimeContext& timeContext() const noexcept { return timeCtx_; }

	void setGroupSubmaster( LightGroupId group, float level01 ) noexcept {
		const size_t idx = static_cast<size_t>( group );
		if ( idx < kLightGroupCount ) {
			groupSubmasters_[idx] = std::clamp( level01, 0.0f, 1.0f );
		}
	}

	[[nodiscard]] float groupSubmaster( LightGroupId group ) const noexcept {
		const size_t idx = static_cast<size_t>( group );
		return ( idx < kLightGroupCount ) ? groupSubmasters_[idx] : 1.0f;
	}

	void setGrandMaster( float level01 ) noexcept { grandMaster01_ = std::clamp( level01, 0.0f, 1.0f ); }
	[[nodiscard]] float grandMaster() const noexcept { return grandMaster01_; }

	void setBlackout( bool active ) noexcept {
		blackoutActive_ = active;
		if ( cfg_.dmxShowControl.blackoutFadeSec <= 1e-5f ) {
			blackoutGain_ = active ? 0.0f : 1.0f;
		}
	}
	[[nodiscard]] bool isBlackoutActive() const noexcept { return blackoutActive_; }
	[[nodiscard]] float blackoutGain() const noexcept { return blackoutGain_; }

	bool setRigBaseIntensity( uint32_t rigId, float intensityScalar ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].desc.baseIntensityScalar = std::max( intensityScalar, 0.0f );
		return true;
	}

	bool setRigBasePosition( uint32_t rigId, simd_float3 posCm ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].desc.basePositionCm = posCm;
		rigs_[idx].smoothedPosCm = posCm;
		return true;
	}

	bool setRigBaseAimTarget( uint32_t rigId, simd_float3 aimCm ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].desc.baseAimTargetCm = aimCm;
		rigs_[idx].smoothedAimCm = aimCm;
		return true;
	}

	bool setRigCraneExtension( uint32_t rigId, float extension01 ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].desc.craneExtension01 = std::clamp( extension01, 0.0f, 1.0f );
		return true;
	}

	bool resetRigYokeAngles( uint32_t rigId, float yawDeg, float pitchDeg ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].yokeServo.reset( yawDeg, pitchDeg );
		return true;
	}

	bool resetRigFilamentThermal( uint32_t rigId, float thermal01 ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		rigs_[idx].filamentThermal01 = std::clamp( thermal01, 0.0f, 1.0f );
		return true;
	}

	bool resetRigSubjectProjection( uint32_t rigId, simd_float3 subjectPosCm ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId || rigs_[idx].desc.primarySpline == nullptr ) {
			return false;
		}
		rigs_[idx].currentArcCm = rigs_[idx].desc.primarySpline->projectPointGlobalArcCm(
			subjectPosCm, std::max( cfg_.trackRig.projectedCoarseSamples * 2u, 48u ),
			cfg_.trackRig.projectedGoldenIterations );
		rigs_[idx].arcVelCmPerSec = 0.0;
		rigs_[idx].projectedInit = true;
		return true;
	}

	bool setRigGelOverride( uint32_t rigId, CinemaGelId gelId, float mix01 ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		const float clampedMix = std::clamp( mix01, 0.0f, 1.0f );
		rigs_[idx].desc.baseGelA = gelId;
		rigs_[idx].desc.baseGelB = gelId;
		rigs_[idx].desc.baseGelCrossfade01 = 0.0f;
		rigs_[idx].desc.baseGelMix01 = clampedMix;
		const CinemaGelSpec& gs = cinemaGelSpec( gelId );
		DmxRigChannelState& ch = dmxChannels_[idx];
		ch.hasGelTarget = false;
		ch.currentGelRgb = simd_make_float3( gs.transmissionR, gs.transmissionG, gs.transmissionB );
		ch.startGelRgb = ch.currentGelRgb;
		ch.targetGelRgb = ch.currentGelRgb;
		ch.currentGelLuminousTrans = gs.luminousTransmission;
		ch.startGelLuminousTrans = gs.luminousTransmission;
		ch.targetGelLuminousTrans = gs.luminousTransmission;
		ch.currentGelMiredShift = gs.miredShift;
		ch.startGelMiredShift = gs.miredShift;
		ch.targetGelMiredShift = gs.miredShift;
		ch.currentGelDuvShift = gs.duvShift;
		ch.startGelDuvShift = gs.duvShift;
		ch.targetGelDuvShift = gs.duvShift;
		ch.currentGelMix01 = clampedMix;
		ch.startGelMix01 = clampedMix;
		ch.targetGelMix01 = clampedMix;
		return true;
	}

	bool releaseDmxChannel( uint32_t rigId ) noexcept {
		const uint32_t idx = findRigIndex( rigId );
		if ( idx == kInvalidLightRigId ) {
			return false;
		}
		initDmxChannelFromRig( idx );
		return true;
	}

	void resetDmxCueStack() noexcept {
		activeCueIndex_ = kInvalidLightRigId;
		activeCueId_ = 0u;
		cueElapsedSec_ = 0.0f;
		cueAutoFollowFired_ = false;
		cueFadeOverrideSec_ = -1.0f;
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			initDmxChannelFromRig( i );
		}
	}

	bool goDmxCue( uint32_t cueId, float fadeOverrideSec = -1.0f ) noexcept {
		const uint32_t cueIdx = findCueIndex( cueId );
		if ( cueIdx == kInvalidLightRigId ) {
			return false;
		}
		const DmxCueDescriptor& cue = dmxCues_[cueIdx];
		// Snapshot current live values as fade starting points while preserving tracking cue targets.
		for ( DmxRigChannelState& ch : dmxChannels_ ) {
			ch.startDimmer01 = ch.currentDimmer01;
			ch.targetDimmer01 = ch.currentDimmer01;
			ch.startCctK = ch.currentCctK;
			ch.targetCctK = ch.currentCctK;
			ch.startGelRgb = ch.currentGelRgb;
			ch.targetGelRgb = ch.currentGelRgb;
			ch.startGelLuminousTrans = ch.currentGelLuminousTrans;
			ch.targetGelLuminousTrans = ch.currentGelLuminousTrans;
			ch.startGelMiredShift = ch.currentGelMiredShift;
			ch.targetGelMiredShift = ch.currentGelMiredShift;
			ch.startGelDuvShift = ch.currentGelDuvShift;
			ch.targetGelDuvShift = ch.currentGelDuvShift;
			ch.startGelMix01 = ch.currentGelMix01;
			ch.targetGelMix01 = ch.currentGelMix01;
			ch.startOuterConeDeg = ch.currentOuterConeDeg;
			ch.targetOuterConeDeg = ch.currentOuterConeDeg;
		}
		for ( uint32_t i = 0u; i < cue.targetCount; ++i ) {
			const DmxRigCueTarget& t = dmxCueTargets_[cue.targetOffset + i];
			const uint32_t rIdx = findRigIndex( t.rigId );
			if ( rIdx == kInvalidLightRigId ) {
				continue;
			}
			DmxRigChannelState& ch = dmxChannels_[rIdx];
			ch.targetDimmer01 = std::clamp( t.targetDimmer01, 0.0f, 1.0f );
			ch.hasDimmerTarget = true;
			if ( t.targetCctK > 0.0f ) {
				ch.targetCctK = std::clamp( t.targetCctK, cfg_.photometrics.minColorTempK,
											cfg_.photometrics.maxColorTempK );
				ch.hasCctTarget = true;
			}
			if ( t.targetGelMix01 >= 0.0f ) {
				const CinemaGelSpec& gs = cinemaGelSpec( t.targetGel );
				ch.targetGelRgb = simd_make_float3( gs.transmissionR, gs.transmissionG, gs.transmissionB );
				ch.targetGelLuminousTrans = gs.luminousTransmission;
				ch.targetGelMiredShift = gs.miredShift;
				ch.targetGelDuvShift = gs.duvShift;
				ch.targetGelMix01 = std::clamp( t.targetGelMix01, 0.0f, 1.0f );
				ch.hasGelTarget = true;
			}
			if ( t.targetSpotOuterConeDeg > 0.0f ) {
				ch.targetOuterConeDeg = std::clamp( t.targetSpotOuterConeDeg, 1.0f, 89.5f );
				ch.hasConeTarget = true;
			}
		}
		activeCueIndex_ = cueIdx;
		activeCueId_ = cueId;
		cueElapsedSec_ = 0.0f;
		cueAutoFollowFired_ = false;
		cueFadeOverrideSec_ = fadeOverrideSec;
		return true;
	}

	[[nodiscard]] uint32_t activeDmxCueId() const noexcept { return activeCueId_; }

	// External event injection (0 heap allocations).
	bool pushNamedEvent( uint32_t eventId, float payload = 1.0f ) noexcept {
		return enqueueExternalEvent( PendingExternalEvent::Kind::Named, eventId, payload, 0.0f );
	}
	bool pushCameraCueEvent( const LightingCueEvent& ev ) noexcept {
		return enqueueExternalEvent( PendingExternalEvent::Kind::CameraCue, ev.cueId, ev.payloadValue,
									 ev.fadeDurationSec );
	}
	bool pushCombatOrAudioEvent( uint32_t eventId, float intensity = 1.0f ) noexcept {
		return enqueueExternalEvent( PendingExternalEvent::Kind::CombatOrAudio, eventId, intensity, 0.0f );
	}

	// Deterministic timeline scrub: jumps cleanly to targetTimeSec and evaluates all rigs at dt=0.
	void scrubToTime( double targetTimeSec, const LightingSceneFrameInput& scene ) noexcept {
		timeCtx_.timelineElapsedSec = std::max( targetTimeSec, 0.0 );
		timeCtx_.musicalBeatPhase =
			timeCtx_.timelineElapsedSec * ( static_cast<double>( std::max( timeCtx_.bpm, 1.0f ) ) / 60.0 );
		LightingSceneFrameInput scrubScene = scene;
		scrubScene.dtSec = 0.0f;
		evaluateFrameInternal( scrubScene, true );
	}

	// Main zero-allocation per-frame evaluation across all 4 automation pillars & photometric solvers.
	void evaluateFrame( const LightingSceneFrameInput& scene ) noexcept {
		evaluateFrameInternal( scene, false );
	}

	// ---- Zero-Alloc Readout & GPU Packing ----

	[[nodiscard]] size_t rigCount() const noexcept { return rigs_.size(); }
	[[nodiscard]] size_t spatialVolumeCount() const noexcept { return volumes_.size(); }
	[[nodiscard]] size_t automationLaneCount() const noexcept { return lanes_.size(); }
	[[nodiscard]] size_t triggerRuleCount() const noexcept { return triggers_.size(); }
	[[nodiscard]] size_t effectBindingCount() const noexcept { return effectBindings_.size(); }
	[[nodiscard]] size_t dmxCueCount() const noexcept { return dmxCues_.size(); }

	[[nodiscard]] std::span<const AutomatedLightRigState> evaluatedRigStates() const noexcept {
		return std::span<const AutomatedLightRigState>( evaluatedStates_.data(), evaluatedStates_.size() );
	}

	[[nodiscard]] const AutomatedLightRigState* findRigState( uint32_t rigId ) const noexcept {
		const uint32_t idx = findRigIndex( rigId );
		return ( idx != kInvalidLightRigId ) ? &evaluatedStates_[idx] : nullptr;
	}

	[[nodiscard]] float volumeWeight( uint32_t volumeId ) const noexcept {
		for ( size_t i = 0u; i < volumes_.size(); ++i ) {
			if ( volumes_[i].volumeId == volumeId ) {
				return volumeWeights_[i];
			}
		}
		return 0.0f;
	}

	[[nodiscard]] uint32_t triggerFireCount( uint32_t triggerId ) const noexcept {
		for ( const TriggerSlot& t : triggers_ ) {
			if ( t.rule.triggerId == triggerId ) {
				return t.fireCount;
			}
		}
		return 0u;
	}

	[[nodiscard]] std::span<const LightingCueEvent> emittedCueEvents() const noexcept {
		return std::span<const LightingCueEvent>( emittedCues_.data(), emittedCues_.size() );
	}

	// Packs evaluated active rigs directly into caller-provided AreaLightGpuRecord span (0 allocs).
	[[nodiscard]] size_t packAreaLightGpuRecords( std::span<AreaLightGpuRecord> outRecords ) const noexcept {
		size_t written = 0u;
		for ( const AutomatedLightRigState& s : evaluatedStates_ ) {
			if ( written >= outRecords.size() ) {
				break;
			}
			outRecords[written++] = s.toAreaLightGpuRecord();
		}
		return written;
	}

	// Exports PhysicalFieldBus SpectralIlluminantSample records directly into caller span (0 allocs).
	[[nodiscard]] size_t exportSpectralIlluminants(
		std::span<engine::core::fields::SpectralIlluminantSample> outSamples ) const noexcept {
		size_t written = 0u;
		float bestLux = -1.0f;
		size_t dominantIdx = 0u;
		for ( size_t i = 0u; i < evaluatedStates_.size(); ++i ) {
			if ( evaluatedStates_[i].enabled && evaluatedStates_[i].evaluatedSubjectIlluminanceLux > bestLux ) {
				bestLux = evaluatedStates_[i].evaluatedSubjectIlluminanceLux;
				dominantIdx = i;
			}
		}
		for ( size_t i = 0u; i < evaluatedStates_.size(); ++i ) {
			if ( written >= outSamples.size() ) {
				break;
			}
			outSamples[written++] = evaluatedStates_[i].toSpectralIlluminantSample(
				evaluatedStates_[i].rigId, ( i == dominantIdx && bestLux > 0.0f ) );
		}
		return written;
	}

private:
	struct RigSlot {
		LightingRigDesc desc{};
		double currentArcCm = 0.0;
		double arcVelCmPerSec = 0.0;
		double dollyDirection = 1.0;
		bool projectedInit = false;

		simd_float3 smoothedPosCm{ 0.0f, 0.0f, 250.0f };
		simd_float3 posVelCm{ 0.0f, 0.0f, 0.0f };
		simd_float3 smoothedAimCm{ 0.0f, 0.0f, 150.0f };
		simd_float3 aimVelCm{ 0.0f, 0.0f, 0.0f };
		bool followInit = false;

		float craneExtensionState = 0.0f;
		float craneExtensionVel = 0.0f;
		bool craneInit = false;

		// HandheldLanternPendulum physical 2D swing state
		float pendThetaX = 0.0f;
		float pendThetaY = 0.0f;
		float pendOmegaX = 0.0f;
		float pendOmegaY = 0.0f;
		simd_float3 prevCarrierVelCm{ 0.0f, 0.0f, 0.0f };
		bool carrierVelInit = false;
		float pendingImpulseX = 0.0f;
		float pendingImpulseY = 0.0f;

		// Searchlight & triggered modulator overrides
		bool searchlightForceLockOn = false;
		bool searchlightAcquired = false;
		float triggeredPulseAgeSec = -1.0f;
		PracticalModulatorKind triggeredModulatorOverride = PracticalModulatorKind::None;
		float sweepTriggerAgeSec = -1.0f;

		// Motorized yoke & filament thermal state
		MovingHeadYokeServo yokeServo{};
		float filamentThermal01 = 1.0f;
		float goboAngleAccumDeg = 0.0f;
		double prevArcCmForTrigger = -1.0;
		float lastEvaluatedTrackSpeedMult = 1.0f;
		float lastGelLuminousTrans = 1.0f;
	};

	struct DmxRigChannelState {
		uint32_t rigId = 0u;
		bool hasDimmerTarget = false;
		float startDimmer01 = 1.0f;
		float targetDimmer01 = 1.0f;
		float currentDimmer01 = 1.0f;
		bool hasCctTarget = false;
		float startCctK = 5600.0f;
		float targetCctK = 5600.0f;
		float currentCctK = 5600.0f;
		bool hasGelTarget = false;
		simd_float3 startGelRgb{ 1.0f, 1.0f, 1.0f };
		simd_float3 targetGelRgb{ 1.0f, 1.0f, 1.0f };
		simd_float3 currentGelRgb{ 1.0f, 1.0f, 1.0f };
		float startGelLuminousTrans = 1.0f;
		float targetGelLuminousTrans = 1.0f;
		float currentGelLuminousTrans = 1.0f;
		float startGelMiredShift = 0.0f;
		float targetGelMiredShift = 0.0f;
		float currentGelMiredShift = 0.0f;
		float startGelDuvShift = 0.0f;
		float targetGelDuvShift = 0.0f;
		float currentGelDuvShift = 0.0f;
		float startGelMix01 = 0.0f;
		float targetGelMix01 = 0.0f;
		float currentGelMix01 = 0.0f;
		bool hasConeTarget = false;
		float startOuterConeDeg = 35.0f;
		float targetOuterConeDeg = 35.0f;
		float currentOuterConeDeg = 35.0f;
	};

	struct TriggerSlot {
		static constexpr uint32_t kMaxBlendInstances = 8u;
		LightingTriggerRule rule{};
		bool armed = true;
		bool hasFiredOnce = false;
		bool insideCondition = false;
		bool active = false;
		float cooldownRemainingSec = 0.0f;
		float localAgeSec = -1.0f;
		std::array<float, kMaxBlendInstances> activeAgesSec{};
		uint32_t activeAgeCount = 0u;
		uint32_t fireCount = 0u;
		uint32_t queuedCount = 0u;
	};

	struct EffectBindingSlot {
		EffectAutomationBinding binding{};
		float envelope01 = 0.0f;
		float prevRawInput = 0.0f;
		bool initialized = false;
	};

	struct PendingExternalEvent {
		enum class Kind : uint8_t { Named = 0u, CameraCue = 1u, CombatOrAudio = 2u };
		Kind kind = Kind::Named;
		uint32_t id = 0u;
		float payload = 0.0f;
		float fadeSec = 0.0f;
	};

	struct ParamBlendOp {
		LightingParamId param = LightingParamId::IntensityScalar;
		AutomationBlendMode blend = AutomationBlendMode::Override;
		int32_t priority = 0;
		uint32_t sourceOrder = 0u;
		float value = 0.0f;
		float weight = 1.0f;
	};

	struct PriorityWeightedGroup {
		bool active = false;
		int32_t minPriority = 0;
		float weightedSum = 0.0f;
		float weightTotal = 0.0f;
		float oneMinusCoverage = 1.0f;

		void reset() noexcept {
			active = false;
			minPriority = 0;
			weightedSum = 0.0f;
			weightTotal = 0.0f;
			oneMinusCoverage = 1.0f;
		}

		void accumulate( int32_t priority, float value, float w ) noexcept {
			if ( !active ) {
				active = true;
				minPriority = priority;
			}
			const float prioScale = 1.0f + std::max( 0.0f, static_cast<float>( priority - minPriority ) );
			const float effW = w * prioScale;
			weightedSum += value * effW;
			weightTotal += effW;
			oneMinusCoverage *= ( 1.0f - w );
		}

		void flushTo( float& dst ) noexcept {
			if ( !active || weightTotal <= 1e-6f ) {
				reset();
				return;
			}
			const float weightedMean = weightedSum / weightTotal;
			const float coverage = std::clamp( 1.0f - oneMinusCoverage, 0.0f, 1.0f );
			dst = dst + ( weightedMean - dst ) * coverage;
			reset();
		}
	};

	void initDmxChannelFromRig( size_t idx ) noexcept {
		const LightingRigDesc& d = rigs_[idx].desc;
		const CinemaGelSample baseGel =
			evaluateCinemaGelCrossfade( d.baseGelA, d.baseGelB, d.baseGelCrossfade01 );
		DmxRigChannelState& ch = dmxChannels_[idx];
		ch = DmxRigChannelState{};
		ch.rigId = d.rigId;
		ch.currentDimmer01 = 1.0f;
		ch.startDimmer01 = 1.0f;
		ch.targetDimmer01 = 1.0f;
		ch.currentCctK = d.baseColorTemperatureK;
		ch.startCctK = d.baseColorTemperatureK;
		ch.targetCctK = d.baseColorTemperatureK;
		ch.currentGelRgb = baseGel.transmissionRgb;
		ch.startGelRgb = baseGel.transmissionRgb;
		ch.targetGelRgb = baseGel.transmissionRgb;
		ch.currentGelLuminousTrans = baseGel.luminousTransmission;
		ch.startGelLuminousTrans = baseGel.luminousTransmission;
		ch.targetGelLuminousTrans = baseGel.luminousTransmission;
		ch.currentGelMiredShift = baseGel.miredShift;
		ch.startGelMiredShift = baseGel.miredShift;
		ch.targetGelMiredShift = baseGel.miredShift;
		ch.currentGelDuvShift = baseGel.duvShift;
		ch.startGelDuvShift = baseGel.duvShift;
		ch.targetGelDuvShift = baseGel.duvShift;
		ch.currentGelMix01 = std::clamp( d.baseGelMix01, 0.0f, 1.0f );
		ch.startGelMix01 = ch.currentGelMix01;
		ch.targetGelMix01 = ch.currentGelMix01;
		ch.currentOuterConeDeg = d.baseSpotOuterConeDeg;
		ch.startOuterConeDeg = d.baseSpotOuterConeDeg;
		ch.targetOuterConeDeg = d.baseSpotOuterConeDeg;
	}

	[[nodiscard]] const TriggerSlot* findTriggerSlot( uint32_t triggerId ) const noexcept {
		for ( const TriggerSlot& ts : triggers_ ) {
			if ( ts.rule.triggerId == triggerId ) {
				return &ts;
			}
		}
		return nullptr;
	}

	void ensureParamOpsScratchCapacity() {
		const size_t needed =
			lanes_.size() + volumes_.size() * kMaxParamsPerVolume + effectBindings_.size() + 16u;
		if ( paramOpsScratch_.capacity() < needed ) {
			paramOpsScratch_.reserve( needed );
		}
	}

	[[nodiscard]] uint32_t findRigIndex( uint32_t rigId ) const noexcept {
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			if ( rigs_[i].desc.rigId == rigId ) {
				return static_cast<uint32_t>( i );
			}
		}
		return kInvalidLightRigId;
	}

	[[nodiscard]] uint32_t findCueIndex( uint32_t cueId ) const noexcept {
		for ( size_t i = 0u; i < dmxCues_.size(); ++i ) {
			if ( dmxCues_[i].cueId == cueId ) {
				return static_cast<uint32_t>( i );
			}
		}
		return kInvalidLightRigId;
	}

	bool enqueueExternalEvent( PendingExternalEvent::Kind kind, uint32_t id, float payload,
							   float fadeSec ) noexcept {
		if ( pendingEventCount_ >= pendingEvents_.size() ) {
			return false;
		}
		pendingEvents_[pendingEventCount_++] = PendingExternalEvent{ kind, id, payload, fadeSec };
		return true;
	}

	void emitCueEvent( uint32_t cueId, uint32_t sourceRigId, float fadeDurationSec, float payloadValue,
					   const LightingSceneFrameInput& scene ) noexcept {
		LightingCueEvent ev{};
		ev.cueId = cueId;
		ev.sourceRigId = sourceRigId;
		ev.sequenceId = 0u;
		ev.flags = 0u;
		ev.fadeDurationSec = fadeDurationSec;
		ev.payloadValue = payloadValue;
		ev.timestampSec = timeCtx_.timelineElapsedSec;
		if ( emittedCues_.size() < emittedCues_.capacity() ) {
			emittedCues_.push_back( ev );
		}
		if ( cueCallback_ != nullptr ) {
			cueCallback_( cueCallbackCtx_, ev );
		}
		if ( scene.eventBus != nullptr ) {
			engine::camera::CinematicCueEvent busEv{};
			busEv.sequenceId = 0u;
			busEv.cueId = cueId;
			busEv.frameIndex = scene.frameIndex;
			busEv.param0 = payloadValue;
			busEv.param1 = fadeDurationSec;
			busEv.timeSec = static_cast<float>( timeCtx_.timelineElapsedSec );
			(void)scene.eventBus->publishImmediate( 0u, engine::events::kGlobalDomain, busEv );
		}
	}

	static float evalEasedFraction( double normT, float easeInFrac, float easeOutFrac ) noexcept {
		const double t = std::clamp( normT, 0.0, 1.0 );
		const double ein = std::clamp( static_cast<double>( easeInFrac ), 0.0, 0.49 );
		const double eout = std::clamp( static_cast<double>( easeOutFrac ), 0.0, 0.49 );
		const double plateau = std::max( 1.0 - ein - eout, 0.0 );
		const double normArea = 0.5 * ein + plateau + 0.5 * eout;
		if ( normArea <= 1e-9 ) {
			return static_cast<float>( t );
		}
		double sFrac = t;
		if ( ein > 1e-9 && t < ein ) {
			const double r = t / ein;
			sFrac = ( ein * r * r * r * ( 1.0 - 0.5 * r ) ) / normArea;
		} else if ( eout > 1e-9 && t > ( 1.0 - eout ) ) {
			const double r = ( 1.0 - t ) / eout;
			sFrac = 1.0 - ( eout * r * r * r * ( 1.0 - 0.5 * r ) ) / normArea;
		} else {
			sFrac = ( 0.5 * ein + ( t - ein ) ) / normArea;
		}
		return static_cast<float>( std::clamp( sFrac, 0.0, 1.0 ) );
	}

	static double wrapArcLength( double s, double totalL, LightingTrackWrap wrap, bool isClosed,
								 double& ioDir ) noexcept {
		if ( totalL <= 1e-9 ) {
			return 0.0;
		}
		if ( isClosed || wrap == LightingTrackWrap::Loop ) {
			double w = std::fmod( s, totalL );
			if ( w < 0.0 ) {
				w += totalL;
			}
			return w;
		}
		if ( wrap == LightingTrackWrap::PingPong ) {
			const double twoL = 2.0 * totalL;
			double w = std::fmod( s, twoL );
			if ( w < 0.0 ) {
				w += twoL;
			}
			if ( w > totalL ) {
				ioDir = -1.0;
				return twoL - w;
			}
			ioDir = 1.0;
			return w;
		}
		return std::clamp( s, 0.0, totalL );
	}

	static void applyParamBlendOp( std::array<float, kLightingParamCount>& params,
								   const ParamBlendOp& op ) noexcept {
		const size_t idx = static_cast<size_t>( op.param );
		if ( idx >= kLightingParamCount ) {
			return;
		}
		const float w = std::clamp( op.weight, 0.0f, 1.0f );
		if ( w <= 1e-6f ) {
			return;
		}
		float& dst = params[idx];
		switch ( op.blend ) {
			case AutomationBlendMode::Override:
			case AutomationBlendMode::PriorityWeighted:
				dst = dst + ( op.value - dst ) * w;
				break;
			case AutomationBlendMode::Additive:
				dst += op.value * w;
				break;
			case AutomationBlendMode::Multiply:
				dst *= ( 1.0f + ( op.value - 1.0f ) * w );
				break;
			case AutomationBlendMode::Min:
				dst = std::min( dst, dst + ( op.value - dst ) * w );
				break;
			case AutomationBlendMode::Max:
				dst = std::max( dst, dst + ( op.value - dst ) * w );
				break;
		}
	}

	void executeTriggerAction( const LightingTriggerRule& r, const LightingSceneFrameInput& scene ) noexcept {
		switch ( r.action ) {
			case TriggerActionKind::FireDmxCue:
				(void)goDmxCue( r.actionCueId, r.actionFadeDurationSec );
				break;
			case TriggerActionKind::TriggerBlackout:
				setBlackout( true );
				break;
			case TriggerActionKind::ReleaseBlackout:
				setBlackout( false );
				break;
			case TriggerActionKind::ShiftGelPreset:
				if ( r.actionTargetRigId != kInvalidLightRigId ) {
					(void)setRigGelOverride( r.actionTargetRigId, r.actionGelId, r.actionGelMix01 );
				} else {
					for ( const RigSlot& rs : rigs_ ) {
						(void)setRigGelOverride( rs.desc.rigId, r.actionGelId, r.actionGelMix01 );
					}
				}
				break;
			case TriggerActionKind::SearchlightLockOn:
				if ( const uint32_t idx = findRigIndex( r.actionTargetRigId ); idx != kInvalidLightRigId ) {
					rigs_[idx].searchlightForceLockOn = true;
				}
				break;
			case TriggerActionKind::SearchlightRelease:
				if ( const uint32_t idx = findRigIndex( r.actionTargetRigId ); idx != kInvalidLightRigId ) {
					rigs_[idx].searchlightForceLockOn = false;
					rigs_[idx].searchlightAcquired = false;
				}
				break;
			case TriggerActionKind::FirePulseModulator:
				if ( const uint32_t idx = findRigIndex( r.actionTargetRigId ); idx != kInvalidLightRigId ) {
					rigs_[idx].triggeredPulseAgeSec = 0.0f;
					rigs_[idx].sweepTriggerAgeSec = 0.0f;
					if ( r.actionModulator != PracticalModulatorKind::None ) {
						rigs_[idx].triggeredModulatorOverride = r.actionModulator;
					}
				}
				break;
			case TriggerActionKind::EmitCueEvent:
				emitCueEvent( r.actionCueId, r.sourceRigId, std::max( r.actionFadeDurationSec, 0.0f ),
							  r.actionPayloadValue, scene );
				break;
			case TriggerActionKind::ActivateTriggerEnvelope:
				break;
		}
	}

	void evaluateTriggers( const LightingSceneFrameInput& scene, float dtSec ) noexcept {
		for ( TriggerSlot& slot : triggers_ ) {
			const LightingTriggerRule& r = slot.rule;
			if ( !r.enabled ) {
				continue;
			}
			if ( slot.cooldownRemainingSec > 0.0f && dtSec > 0.0f ) {
				slot.cooldownRemainingSec = std::max( 0.0f, slot.cooldownRemainingSec - dtSec );
			}
			if ( slot.active && dtSec > 0.0f ) {
				const float durSec = std::max( r.activeDurationSec, 1e-4f );
				uint32_t kept = 0u;
				for ( uint32_t k = 0u; k < slot.activeAgeCount; ++k ) {
					const float nextAge = slot.activeAgesSec[k] + dtSec;
					if ( nextAge < durSec ) {
						slot.activeAgesSec[kept++] = nextAge;
					}
				}
				slot.activeAgeCount = kept;
				if ( slot.activeAgeCount == 0u ) {
					if ( slot.queuedCount > 0u ) {
						--slot.queuedCount;
						slot.activeAgesSec[0] = 0.0f;
						slot.activeAgeCount = 1u;
						slot.localAgeSec = 0.0f;
						++slot.fireCount;
						executeTriggerAction( r, scene );
					} else {
						slot.active = false;
						slot.localAgeSec = -1.0f;
					}
				} else {
					slot.localAgeSec = slot.activeAgesSec[0];
				}
			}

			bool conditionMet = false;
			switch ( r.kind ) {
				case LightingTriggerKind::OnEnterZone: {
					const float w = volumeWeight( r.targetZoneId );
					const float enterTh = std::clamp( r.zoneWeightThreshold, 0.01f, 0.99f );
					const float exitTh = std::max( 0.0f, enterTh - r.zoneWeightHysteresis );
					if ( !slot.insideCondition && w >= enterTh ) {
						slot.insideCondition = true;
						conditionMet = true;
					} else if ( slot.insideCondition && w <= exitTh ) {
						slot.insideCondition = false;
					}
					break;
				}
				case LightingTriggerKind::OnExitZone: {
					const float w = volumeWeight( r.targetZoneId );
					const float enterTh = std::clamp( r.zoneWeightThreshold, 0.01f, 0.99f );
					const float exitTh = std::max( 0.0f, enterTh - r.zoneWeightHysteresis );
					if ( !slot.insideCondition && w >= enterTh ) {
						slot.insideCondition = true;
					} else if ( slot.insideCondition && w <= exitTh ) {
						slot.insideCondition = false;
						conditionMet = true;
					}
					break;
				}
				case LightingTriggerKind::OnTrackMarker: {
					const uint32_t rIdx = findRigIndex( r.sourceRigId );
					if ( rIdx != kInvalidLightRigId ) {
						const double totalL = ( rigs_[rIdx].desc.primarySpline != nullptr )
												  ? rigs_[rIdx].desc.primarySpline->totalArcLengthCm()
												  : 0.0;
						const float curMetric =
							r.markerUseNormalizedU
								? static_cast<float>( ( totalL > 1e-6 ) ? ( rigs_[rIdx].currentArcCm / totalL )
																		: 0.0 )
								: static_cast<float>( rigs_[rIdx].currentArcCm );
						const double prevArc = rigs_[rIdx].prevArcCmForTrigger;
						if ( prevArc >= 0.0 ) {
							const float prevMetric =
								r.markerUseNormalizedU
									? static_cast<float>( ( totalL > 1e-6 ) ? ( prevArc / totalL ) : 0.0 )
									: static_cast<float>( prevArc );
							const bool isLooped = ( rigs_[rIdx].desc.primarySpline != nullptr ) &&
												  ( rigs_[rIdx].desc.primarySpline->isClosedLoop() ||
													rigs_[rIdx].desc.trackWrap == LightingTrackWrap::Loop );
							const float span = r.markerUseNormalizedU ? 1.0f : static_cast<float>( totalL );
							const float m = r.markerArcOrU;
							if ( isLooped && span > 1e-5f &&
								 std::abs( curMetric - prevMetric ) > 0.5f * span ) {
								// Wrap jump: evaluate crossing strictly along wrapped shortest arc in travel
								// dir.
								if ( prevMetric > curMetric ) {
									// Forward wrap across span -> 0: interval (prevMetric, span] U [0,
									// curMetric]
									if ( ( prevMetric < m && m <= span ) || ( m >= 0.0f && m <= curMetric ) ) {
										conditionMet = true;
									}
								} else {
									// Reverse wrap across 0 -> span: interval [0, prevMetric) U [curMetric,
									// span]
									if ( ( m >= 0.0f && m < prevMetric ) || ( m >= curMetric && m <= span ) ) {
										conditionMet = true;
									}
								}
							} else {
								const bool crossedFwd = ( prevMetric < m && curMetric >= m );
								const bool crossedRev = ( prevMetric > m && curMetric <= m );
								if ( crossedFwd || crossedRev ) {
									conditionMet = true;
								}
							}
						}
					}
					break;
				}
				case LightingTriggerKind::OnNamedEvent:
					for ( uint32_t e = 0u; e < pendingEventCount_; ++e ) {
						if ( pendingEvents_[e].kind == PendingExternalEvent::Kind::Named &&
							 pendingEvents_[e].id == r.eventOrCueId ) {
							conditionMet = true;
							break;
						}
					}
					break;
				case LightingTriggerKind::OnCameraCue:
					for ( uint32_t e = 0u; e < pendingEventCount_; ++e ) {
						if ( pendingEvents_[e].kind == PendingExternalEvent::Kind::CameraCue &&
							 pendingEvents_[e].id == r.eventOrCueId ) {
							conditionMet = true;
							break;
						}
					}
					break;
				case LightingTriggerKind::OnCombatOrAudioEvent:
					for ( uint32_t e = 0u; e < pendingEventCount_; ++e ) {
						if ( pendingEvents_[e].kind == PendingExternalEvent::Kind::CombatOrAudio &&
							 pendingEvents_[e].id == r.eventOrCueId ) {
							conditionMet = true;
							break;
						}
					}
					break;
				case LightingTriggerKind::OnThresholdCross: {
					const float val = scene.effects.sampleChannel( r.thresholdChannel, r.thresholdCustomSlot );
					if ( r.triggerBelowThreshold ) {
						if ( !slot.insideCondition && val <= r.thresholdValue ) {
							slot.insideCondition = true;
							conditionMet = true;
						} else if ( slot.insideCondition && val >= r.thresholdValue + r.thresholdHysteresis ) {
							slot.insideCondition = false;
						}
					} else {
						if ( !slot.insideCondition && val >= r.thresholdValue ) {
							slot.insideCondition = true;
							conditionMet = true;
						} else if ( slot.insideCondition && val <= r.thresholdValue - r.thresholdHysteresis ) {
							slot.insideCondition = false;
						}
					}
					break;
				}
			}

			if ( !conditionMet ) {
				continue;
			}
			if ( r.oneShot && slot.hasFiredOnce ) {
				continue;
			}
			if ( slot.cooldownRemainingSec > 0.0f ) {
				continue;
			}

			if ( slot.active ) {
				switch ( r.conflictPolicy ) {
					case TriggerConflictPolicy::IgnoreIfActive:
						continue;
					case TriggerConflictPolicy::Queue:
						if ( slot.queuedCount < 8u ) {
							++slot.queuedCount;
						}
						slot.cooldownRemainingSec = r.cooldownSec;
						continue;
					case TriggerConflictPolicy::Interrupt:
						slot.activeAgesSec[0] = 0.0f;
						slot.activeAgeCount = 1u;
						slot.localAgeSec = 0.0f;
						break;
					case TriggerConflictPolicy::BlendAdditive:
						if ( slot.activeAgeCount < TriggerSlot::kMaxBlendInstances ) {
							slot.activeAgesSec[slot.activeAgeCount++] = 0.0f;
						} else {
							for ( uint32_t k = 1u; k < TriggerSlot::kMaxBlendInstances; ++k ) {
								slot.activeAgesSec[k - 1u] = slot.activeAgesSec[k];
							}
							slot.activeAgesSec[TriggerSlot::kMaxBlendInstances - 1u] = 0.0f;
						}
						slot.localAgeSec = slot.activeAgesSec[0];
						break;
				}
			} else {
				slot.activeAgesSec[0] = 0.0f;
				slot.activeAgeCount = 1u;
				slot.localAgeSec = 0.0f;
			}

			slot.hasFiredOnce = true;
			slot.active = true;
			slot.cooldownRemainingSec = r.cooldownSec;
			++slot.fireCount;
			executeTriggerAction( r, scene );
		}
		pendingEventCount_ = 0u;
	}

	void evaluateEffectBindings( const LightingSceneFrameInput& scene, float dtSec, bool isScrub ) noexcept {
		for ( EffectBindingSlot& slot : effectBindings_ ) {
			const EffectAutomationBinding& b = slot.binding;
			if ( !b.enabled ) {
				continue;
			}
			const float raw = scene.effects.sampleChannel( b.channel, b.customChannelSlot );
			const float span = std::max( b.inputMax - b.inputMin, 1e-6f );
			float x = std::clamp( ( raw - b.inputMin ) / span, 0.0f, 1.0f );
			if ( b.invertInput ) {
				x = 1.0f - x;
			}
			const float shaped = evaluateEffectTransferCurve( x, b.curve, b.curveExponent, b.thresholdKnee01 );

			if ( !slot.initialized || isScrub ) {
				slot.envelope01 = shaped;
				slot.prevRawInput = raw;
				slot.initialized = true;
			} else if ( dtSec > 0.0f ) {
				const float tau =
					( shaped >= slot.envelope01 )
						? ( ( b.attackSec >= 0.0f ) ? b.attackSec : cfg_.effectAutomation.defaultAttackSec )
						: ( ( b.releaseSec >= 0.0f ) ? b.releaseSec : cfg_.effectAutomation.defaultReleaseSec );
				if ( tau <= 1e-5f ) {
					slot.envelope01 = shaped;
				} else {
					const float alpha = 1.0f - std::exp( -dtSec / tau );
					slot.envelope01 += ( shaped - slot.envelope01 ) * alpha;
				}
			}

			// Optional physical swing impulse injection into hanging/pendulum rigs on effect surge.
			if ( b.pendulumImpulseGain > 0.0f && shaped > 1e-4f && dtSec > 0.0f ) {
				const float deltaPush = std::max( raw - slot.prevRawInput, 0.0f );
				const float impulseMag = ( deltaPush > 1e-3f ? deltaPush : ( raw * dtSec ) ) *
										 b.pendulumImpulseGain * cfg_.effectAutomation.blastImpulseScale;
				const simd_float3 dir = detail::safeNormalize3( scene.effects.blastImpulseDir,
																simd_make_float3( 1.0f, 0.0f, 0.0f ) );
				for ( RigSlot& rs : rigs_ ) {
					const bool rigMatch =
						( b.targetRigId == kInvalidLightRigId || rs.desc.rigId == b.targetRigId );
					const bool grpMatch =
						( ( b.targetGroupMask & lightGroupMaskBit( rs.desc.groupId ) ) != 0u );
					if ( rigMatch && grpMatch ) {
						rs.pendingImpulseX += dir.x * impulseMag;
						rs.pendingImpulseY += dir.y * impulseMag;
					}
				}
			}
			if ( dtSec > 0.0f || isScrub ) {
				slot.prevRawInput = raw;
			}
		}
	}

	void stepDmxCueStack( float dtSec ) noexcept {
		if ( activeCueIndex_ == kInvalidLightRigId || activeCueIndex_ >= dmxCues_.size() ) {
			return;
		}
		const DmxCueDescriptor& cue = dmxCues_[activeCueIndex_];
		if ( dtSec > 0.0f ) {
			cueElapsedSec_ += dtSec;
		}
		const bool inDelay = ( cueElapsedSec_ < cue.delaySec );
		const float activeT = inDelay ? 0.0f : ( cueElapsedSec_ - cue.delaySec );
		const float upFade = ( cueFadeOverrideSec_ >= 0.0f ) ? cueFadeOverrideSec_ : cue.upFadeSec;
		const float downFade = ( cueFadeOverrideSec_ >= 0.0f ) ? cueFadeOverrideSec_ : cue.downFadeSec;
		const float colorFade = std::max( std::max( upFade, downFade ), 0.0f );

		for ( DmxRigChannelState& ch : dmxChannels_ ) {
			const float fadeTime = ( ch.targetDimmer01 >= ch.startDimmer01 ) ? upFade : downFade;
			const float uLin =
				inDelay ? 0.0f
						: ( ( fadeTime <= 1e-5f ) ? 1.0f : std::clamp( activeT / fadeTime, 0.0f, 1.0f ) );
			const float uDim = evaluateDimmerCurve( uLin, cue.dimmerCurve );
			ch.currentDimmer01 = ch.startDimmer01 + ( ch.targetDimmer01 - ch.startDimmer01 ) * uDim;

			const float uCol = inDelay
								   ? 0.0f
								   : ( ( colorFade <= 1e-5f )
										   ? 1.0f
										   : evaluateDimmerCurve( std::clamp( activeT / colorFade, 0.0f, 1.0f ),
																  DimmerCurveProfile::SCurve ) );
			if ( ch.hasCctTarget ) {
				ch.currentCctK = ch.startCctK + ( ch.targetCctK - ch.startCctK ) * uCol;
			}
			if ( ch.hasGelTarget ) {
				ch.currentGelRgb = ch.startGelRgb + ( ch.targetGelRgb - ch.startGelRgb ) * uCol;
				ch.currentGelLuminousTrans =
					ch.startGelLuminousTrans + ( ch.targetGelLuminousTrans - ch.startGelLuminousTrans ) * uCol;
				ch.currentGelMiredShift =
					ch.startGelMiredShift + ( ch.targetGelMiredShift - ch.startGelMiredShift ) * uCol;
				ch.currentGelDuvShift =
					ch.startGelDuvShift + ( ch.targetGelDuvShift - ch.startGelDuvShift ) * uCol;
				ch.currentGelMix01 = ch.startGelMix01 + ( ch.targetGelMix01 - ch.startGelMix01 ) * uCol;
			}
			if ( ch.hasConeTarget ) {
				ch.currentOuterConeDeg =
					ch.startOuterConeDeg + ( ch.targetOuterConeDeg - ch.startOuterConeDeg ) * uCol;
			}
		}

		if ( cfg_.dmxShowControl.allowAutoFollow && !cueAutoFollowFired_ && cue.autoFollowSec >= 0.0f &&
			 cueElapsedSec_ >= cue.autoFollowSec ) {
			cueAutoFollowFired_ = true;
			(void)goDmxCue( cue.autoFollowNextCueId );
		}
	}

	[[nodiscard]] float resolveDriverValue( const LightingAutomationLane& lane,
											const AutomatedLightRigState& rigState,
											const LightingSceneFrameInput& scene ) const noexcept {
		switch ( lane.driver ) {
			case AutomationDriverKind::TrackArcLengthCm:
				return rigState.trackArcLengthCm;
			case AutomationDriverKind::NormalizedTrackU:
				return rigState.normalizedTrackU;
			case AutomationDriverKind::ElapsedTimeSec:
				return static_cast<float>( timeCtx_.timelineElapsedSec );
			case AutomationDriverKind::SubjectDistanceM:
				return rigState.subjectDistanceM;
			case AutomationDriverKind::SubjectSpeedMps:
				return simd_length( scene.subjectVelCmPerSec ) * kLightTrackCmToM;
			case AutomationDriverKind::CameraCueOrTimeOfDay:
				return ( lane.driverSourceId != 0u ) ? scene.effects.externalCueSignal
													 : timeCtx_.worldTimeOfDayHours;
			case AutomationDriverKind::AudioOrExternalSignal:
				return ( lane.driverSourceId != 0u ) ? scene.effects.audioSplDb : scene.effects.audioBass01;
			case AutomationDriverKind::TriggerLocalAgeSec: {
				for ( const TriggerSlot& ts : triggers_ ) {
					if ( ts.rule.triggerId == lane.driverSourceId ) {
						return ( ts.localAgeSec >= 0.0f ) ? ts.localAgeSec : 1e6f;
					}
				}
				return 1e6f;
			}
			case AutomationDriverKind::MusicalBeatPhase:
				return static_cast<float>( timeCtx_.musicalBeatPhase );
			case AutomationDriverKind::SpatialZoneWeight:
				return volumeWeight( lane.driverSourceId );
			case AutomationDriverKind::EffectChannelSignal:
				return scene.effects.sampleChannel( lane.driverEffectChannel, lane.driverSourceId );
		}
		return 0.0f;
	}

	void updateRigKinematicsPass1( size_t idx, const LightingSceneFrameInput& scene, float simDtSec,
								   float timelineDtSec, float speedMult, bool isScrub ) noexcept {
		RigSlot& slot = rigs_[idx];
		const LightingRigDesc& d = slot.desc;
		AutomatedLightRigState& out = evaluatedStates_[idx];
		out.collisionPulledIn = false;
		out.searchlightLockedOn = false;

		const simd_float3 subjectTargetCm = scene.subjectPosCm + d.subjectAimOffsetCm;
		simd_float3 desiredPos = d.basePositionCm;
		simd_float3 desiredAim = d.baseAimTargetCm;
		double arcCm = slot.currentArcCm;
		double normU = 0.0;

		switch ( d.rigKind ) {
			case LightingRigKind::StaticFixture:
				desiredPos = d.basePositionCm;
				desiredAim = d.baseAimTargetCm;
				break;

			case LightingRigKind::TimeSpeedTrolley: {
				if ( d.primarySpline != nullptr && d.primarySpline->knotCount() > 0u ) {
					const double totalL = d.primarySpline->totalArcLengthCm();
					if ( d.useEasedNormalizedTime && d.easedDurationSec > 1e-4f ) {
						const double rawNorm =
							timeCtx_.timelineElapsedSec / static_cast<double>( d.easedDurationSec );
						double wrappedNorm = rawNorm;
						if ( d.trackWrap == LightingTrackWrap::Loop || d.primarySpline->isClosedLoop() ) {
							wrappedNorm = rawNorm - std::floor( rawNorm );
						} else if ( d.trackWrap == LightingTrackWrap::PingPong ) {
							double p = std::fmod( rawNorm, 2.0 );
							if ( p < 0.0 ) {
								p += 2.0;
							}
							wrappedNorm = ( p > 1.0 ) ? ( 2.0 - p ) : p;
						} else {
							wrappedNorm = std::clamp( rawNorm, 0.0, 1.0 );
						}
						const float eased = evalEasedFraction( wrappedNorm, cfg_.trackRig.easeInFraction,
															   cfg_.trackRig.easeOutFraction );
						arcCm = static_cast<double>( eased ) * totalL;
					} else if ( ( isScrub || d.scrubDeterministic ) && std::abs( speedMult - 1.0f ) < 1e-4f ) {
						const double rawS =
							timeCtx_.timelineElapsedSec * static_cast<double>( d.trolleySpeedCmPerSec );
						arcCm = wrapArcLength( rawS, totalL, d.trackWrap, d.primarySpline->isClosedLoop(),
											   slot.dollyDirection );
					} else if ( timelineDtSec > 0.0f ) {
						const LightingSplineSample cur =
							d.primarySpline->sampleAtArcLength( slot.currentArcCm );
						const double ds =
							static_cast<double>( d.trolleySpeedCmPerSec * speedMult * cur.speedScale *
												 timelineDtSec ) *
							( timeCtx_.reversePlayback ? -slot.dollyDirection : slot.dollyDirection );
						arcCm = wrapArcLength( slot.currentArcCm + ds, totalL, d.trackWrap,
											   d.primarySpline->isClosedLoop(), slot.dollyDirection );
					}
					slot.currentArcCm = arcCm;
					const LightingSplineSample s = d.primarySpline->sampleAtArcLength( arcCm );
					desiredPos = s.positionCm;
					desiredAim = s.lookAtHintCm;
					normU = ( totalL > 1e-9 ) ? ( arcCm / totalL ) : 0.0;
				}
				break;
			}

			case LightingRigKind::SubjectProjectedOverheadCart: {
				if ( d.primarySpline != nullptr && d.primarySpline->knotCount() > 0u ) {
					const double totalL = d.primarySpline->totalArcLengthCm();
					if ( !slot.projectedInit ) {
						slot.currentArcCm = d.primarySpline->projectPointGlobalArcCm(
							scene.subjectPosCm, std::max( cfg_.trackRig.projectedCoarseSamples * 2u, 48u ),
							cfg_.trackRig.projectedGoldenIterations );
						slot.arcVelCmPerSec = 0.0;
						slot.projectedInit = true;
					}
					if ( totalL > 1e-9 && simDtSec > 0.0f ) {
						const double targetArc = d.primarySpline->projectPointWindowedArcCm(
							scene.subjectPosCm, slot.currentArcCm,
							static_cast<double>( cfg_.trackRig.projectedSearchWindowCm ),
							cfg_.trackRig.projectedCoarseSamples, cfg_.trackRig.projectedGoldenIterations );
						double deltaS = targetArc - slot.currentArcCm;
						if ( d.primarySpline->isClosedLoop() ) {
							if ( deltaS > 0.5 * totalL ) {
								deltaS -= totalL;
							} else if ( deltaS < -0.5 * totalL ) {
								deltaS += totalL;
							}
						}
						if ( std::abs( deltaS ) > static_cast<double>( cfg_.trackRig.projectedDeadbandCm ) ) {
							float stepVal = 0.0f;
							float stepVel = static_cast<float>( slot.arcVelCmPerSec );
							engine::camera::detail::stepCriticallyDampedSpring(
								stepVal, stepVel, static_cast<float>( deltaS ),
								cfg_.trackRig.projectedTrackingOmega, simDtSec );
							const double maxStep = static_cast<double>( cfg_.trackRig.projectedMaxStepCm );
							const double applied =
								std::clamp( static_cast<double>( stepVal ), -maxStep, maxStep );
							slot.currentArcCm += applied;
							slot.arcVelCmPerSec = std::clamp( static_cast<double>( stepVel ),
															  -maxStep / std::max( double( simDtSec ), 1e-4 ),
															  maxStep / std::max( double( simDtSec ), 1e-4 ) );
							if ( d.primarySpline->isClosedLoop() ) {
								slot.currentArcCm = std::fmod( slot.currentArcCm, totalL );
								if ( slot.currentArcCm < 0.0 ) {
									slot.currentArcCm += totalL;
								}
							} else {
								slot.currentArcCm = std::clamp( slot.currentArcCm, 0.0, totalL );
							}
						} else {
							slot.arcVelCmPerSec *=
								std::exp( -static_cast<double>( cfg_.trackRig.projectedTrackingOmega ) *
										  static_cast<double>( simDtSec ) );
						}
					}
					arcCm = slot.currentArcCm;
					const LightingSplineSample s = d.primarySpline->sampleAtArcLength( arcCm );
					desiredPos = s.positionCm;
					const float blend = std::clamp( d.projectedSubjectLookBlend, 0.0f, 1.0f );
					desiredAim = s.lookAtHintCm * ( 1.0f - blend ) + subjectTargetCm * blend;
					normU = ( totalL > 1e-9 ) ? ( arcCm / totalL ) : 0.0;
				}
				break;
			}

			case LightingRigKind::DualPathAimRail: {
				if ( d.primarySpline != nullptr && d.primarySpline->knotCount() > 0u ) {
					const double totalL = d.primarySpline->totalArcLengthCm();
					if ( d.useEasedNormalizedTime && d.easedDurationSec > 1e-4f ) {
						const double rawNorm = std::clamp(
							timeCtx_.timelineElapsedSec / static_cast<double>( d.easedDurationSec ), 0.0, 1.0 );
						normU = static_cast<double>( evalEasedFraction( rawNorm, cfg_.trackRig.easeInFraction,
																		cfg_.trackRig.easeOutFraction ) );
						arcCm = normU * totalL;
					} else if ( isScrub || d.scrubDeterministic ) {
						const double rawS = timeCtx_.timelineElapsedSec *
											static_cast<double>( d.trolleySpeedCmPerSec * speedMult );
						arcCm = wrapArcLength( rawS, totalL, d.trackWrap, d.primarySpline->isClosedLoop(),
											   slot.dollyDirection );
						normU = ( totalL > 1e-9 ) ? ( arcCm / totalL ) : 0.0;
					} else if ( timelineDtSec > 0.0f ) {
						const double ds =
							static_cast<double>( d.trolleySpeedCmPerSec * speedMult * timelineDtSec ) *
							( timeCtx_.reversePlayback ? -slot.dollyDirection : slot.dollyDirection );
						arcCm = wrapArcLength( slot.currentArcCm + ds, totalL, d.trackWrap,
											   d.primarySpline->isClosedLoop(), slot.dollyDirection );
						normU = ( totalL > 1e-9 ) ? ( arcCm / totalL ) : 0.0;
					}
					slot.currentArcCm = arcCm;
					const LightingSplineSample lightSample =
						d.dualRailSyncByArcFraction ? d.primarySpline->sampleAtArcFraction( normU )
													: d.primarySpline->sampleAtNormalizedParam( normU );
					desiredPos = lightSample.positionCm;
					desiredAim = lightSample.lookAtHintCm;
					if ( d.aimSpline != nullptr && d.aimSpline->knotCount() > 0u ) {
						if ( d.dualRailSyncByArcFraction ) {
							const double aimArc = normU * d.aimSpline->totalArcLengthCm() +
												  static_cast<double>( d.dualRailAimLeadCm );
							desiredAim = d.aimSpline->sampleAtArcLength( aimArc ).positionCm;
						} else {
							desiredAim = d.aimSpline->sampleAtNormalizedParam( normU ).positionCm;
						}
					}
				}
				break;
			}

			case LightingRigKind::CondorCraneBoomRig: {
				const float targetExt = std::clamp( d.craneExtension01, 0.0f, 1.0f );
				if ( !slot.craneInit || isScrub ) {
					slot.craneExtensionState = targetExt;
					slot.craneExtensionVel = 0.0f;
					slot.craneInit = true;
				} else if ( simDtSec > 0.0f ) {
					engine::camera::detail::stepCriticallyDampedSpring(
						slot.craneExtensionState, slot.craneExtensionVel, targetExt,
						cfg_.trackRig.craneBlendOmega, simDtSec );
					slot.craneExtensionState = std::clamp( slot.craneExtensionState, 0.0f, 1.0f );
				}
				const float w = slot.craneExtensionState;
				const float wSmooth = w * w * w * ( w * ( w * 6.0f - 15.0f ) + 10.0f );
				const float armLen = d.craneBaseArmCm + ( d.craneExtendedArmCm - d.craneBaseArmCm ) * wSmooth;
				const float elev =
					d.craneBaseElevationCm + ( d.craneExtendedElevationCm - d.craneBaseElevationCm ) * wSmooth;
				const float pitch =
					d.craneBasePitchRad + ( d.craneExtendedPitchRad - d.craneBasePitchRad ) * wSmooth;
				const float yawRad = d.craneYawDeg * kLightTrackDegToRad;
				const simd_float3 boomDir =
					simd_make_float3( std::cos( yawRad ) * std::cos( -pitch ),
									  std::sin( yawRad ) * std::cos( -pitch ), std::sin( -pitch ) );
				const simd_float3 anchor = d.craneAnchorToSubject ? subjectTargetCm : d.cranePivotCm;
				desiredPos = anchor + simd_make_float3( 0.0f, 0.0f, elev ) + boomDir * armLen;
				const float minZ = scene.groundHeightCm + cfg_.trackRig.craneMinGroundClearanceCm;
				if ( desiredPos.z < minZ ) {
					desiredPos.z = minZ;
				}
				desiredAim = anchor;
				break;
			}

			case LightingRigKind::RembrandtKeyFollow:
			case LightingRigKind::RimBacklightFollow: {
				simd_float3 refXY{};
				if ( d.rigKind == LightingRigKind::RembrandtKeyFollow && !d.rembrandtRelativeToCamera ) {
					refXY = simd_make_float3( scene.subjectForwardDir.x, scene.subjectForwardDir.y, 0.0f );
				} else {
					const simd_float3 toCam = scene.cameraPosCm - subjectTargetCm;
					refXY = simd_make_float3( toCam.x, toCam.y, 0.0f );
				}
				refXY = detail::safeNormalize3( refXY, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
				const simd_float3 leftXY =
					detail::safeNormalize3( simd_cross( simd_make_float3( 0.0f, 0.0f, 1.0f ), refXY ),
											simd_make_float3( 0.0f, 1.0f, 0.0f ) );

				const float azDeg = d.followSideSign * d.followAzimuthDeg;
				const float azRad = azDeg * kLightTrackDegToRad;
				const float elRad = std::clamp( d.followElevationDeg, -85.0f, 85.0f ) * kLightTrackDegToRad;
				const simd_float3 horizDir = refXY * std::cos( azRad ) + leftXY * std::sin( azRad );
				const simd_float3 offsetDir =
					horizDir * std::cos( elRad ) + simd_make_float3( 0.0f, 0.0f, std::sin( elRad ) );
				float distCm = std::max( d.followStandoffCm, cfg_.followRig.minStandoffDistanceCm );

				if ( scene.collision.cast != nullptr ) {
					float hitDistCm = distCm;
					if ( scene.collision.raycast( subjectTargetCm, offsetDir, distCm, hitDistCm ) ) {
						const float safeDist = std::max( hitDistCm - cfg_.followRig.collisionPullInMarginCm,
														 cfg_.followRig.minStandoffDistanceCm );
						if ( safeDist < distCm ) {
							distCm = safeDist;
							out.collisionPulledIn = true;
						}
					}
				}
				const simd_float3 targetPos = subjectTargetCm + offsetDir * distCm;
				if ( d.followOmega <= 0.0f || !slot.followInit || isScrub ) {
					slot.smoothedPosCm = targetPos;
					slot.posVelCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
					slot.smoothedAimCm = subjectTargetCm;
					slot.aimVelCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
					slot.followInit = true;
					desiredPos = targetPos;
					desiredAim = subjectTargetCm;
				} else if ( simDtSec > 0.0f ) {
					engine::camera::detail::stepCriticallyDampedSpring3( slot.smoothedPosCm, slot.posVelCm,
																		 targetPos, d.followOmega, simDtSec );
					engine::camera::detail::stepCriticallyDampedSpring3(
						slot.smoothedAimCm, slot.aimVelCm, subjectTargetCm, d.followOmega, simDtSec );
					desiredPos = slot.smoothedPosCm;
					desiredAim = slot.smoothedAimCm;
				} else {
					desiredPos = slot.smoothedPosCm;
					desiredAim = slot.smoothedAimCm;
				}
				break;
			}

			case LightingRigKind::EyeCatchlightFollow: {
				const simd_float3 camFwd =
					detail::safeNormalize3( scene.cameraForwardDir, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
				const simd_float3 camRight =
					detail::safeNormalize3( scene.cameraRightDir, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
				const simd_float3 camUp =
					detail::safeNormalize3( scene.cameraUpDir, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
				desiredPos = scene.cameraPosCm + camRight * d.eyeCatchlightLocalOffsetCm.x +
							 camUp * d.eyeCatchlightLocalOffsetCm.y + camFwd * d.eyeCatchlightLocalOffsetCm.z;
				desiredAim = subjectTargetCm;
				break;
			}

			case LightingRigKind::SearchlightSweepRig: {
				desiredPos = d.basePositionCm;
				const float patrolYawDeg =
					d.sweepCenterYawDeg +
					d.sweepHalfAngleDeg * static_cast<float>( std::sin(
											  timeCtx_.timelineElapsedSec *
											  static_cast<double>( d.sweepFreqHz * kLightTrackTwoPi ) ) );
				const simd_float3 patrolDir =
					MovingHeadYokeServo::yawPitchDegToDirection( patrolYawDeg, d.sweepPitchDeg );
				const simd_float3 toSubj = subjectTargetCm - desiredPos;
				const float distCm = simd_length( toSubj );
				const simd_float3 toSubjDir = detail::safeNormalize3( toSubj, patrolDir );
				const float cosCone =
					std::cos( std::clamp( d.searchlightLockOnConeDeg, 1.0f, 89.0f ) * kLightTrackDegToRad );
				const simd_float3 testBeamDir =
					slot.searchlightAcquired ? detail::safeNormalize3( out.forwardDir, patrolDir ) : patrolDir;
				const bool inRange = ( distCm <= d.searchlightLockOnRangeCm );
				const bool inCone = inRange && ( simd_dot( testBeamDir, toSubjDir ) >= cosCone );
				slot.searchlightAcquired =
					( d.searchlightLockOnRangeCm > 0.0f ) &&
					( slot.searchlightForceLockOn || inCone || ( slot.searchlightAcquired && inRange ) );
				out.searchlightLockedOn = slot.searchlightAcquired;
				if ( slot.searchlightAcquired ) {
					const simd_float3 leadTarget =
						subjectTargetCm +
						scene.subjectVelCmPerSec * std::max( d.searchlightPredictiveLeadSec, 0.0f );
					if ( d.followOmega <= 0.0f || !slot.followInit || isScrub ) {
						slot.smoothedAimCm = leadTarget;
						slot.aimVelCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
						slot.followInit = true;
						desiredAim = leadTarget;
					} else if ( simDtSec > 0.0f ) {
						engine::camera::detail::stepCriticallyDampedSpring3(
							slot.smoothedAimCm, slot.aimVelCm, leadTarget, d.followOmega, simDtSec );
						desiredAim = slot.smoothedAimCm;
					} else {
						desiredAim = slot.smoothedAimCm;
					}
				} else {
					desiredAim = desiredPos + patrolDir * 500.0f;
					slot.smoothedAimCm = desiredAim;
					slot.aimVelCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
					slot.followInit = true;
				}
				break;
			}

			case LightingRigKind::PassingVehicleOrTrainSweep: {
				const simd_float3 travel = d.sweepEndOffsetCm - d.sweepStartOffsetCm;
				const float travelLen = std::max( simd_length( travel ), 1.0f );
				const float sweepDur = travelLen / std::max( d.sweepSpeedCmPerSec * speedMult, 1.0f );
				float frac = 0.0f;
				if ( d.sweepTriggerOnly ) {
					if ( slot.sweepTriggerAgeSec >= 0.0f ) {
						if ( timelineDtSec > 0.0f ) {
							slot.sweepTriggerAgeSec += timelineDtSec;
						}
						frac = std::clamp( slot.sweepTriggerAgeSec / sweepDur, 0.0f, 1.0f );
					}
				} else {
					const float period = std::max( d.sweepPeriodSec, sweepDur );
					const float cycleT = static_cast<float>(
						std::fmod( timeCtx_.timelineElapsedSec, static_cast<double>( period ) ) );
					frac = std::clamp( cycleT / sweepDur, 0.0f, 1.0f );
				}
				desiredPos = d.basePositionCm + d.sweepStartOffsetCm + travel * frac;
				desiredAim = subjectTargetCm;
				break;
			}

			case LightingRigKind::HandheldLanternPendulum: {
				const float L = std::max( d.pendulumLengthCm, 5.0f );
				const float omega0 = std::sqrt( kLightTrackGravityCmPerSec2 / L );
				const float zeta = std::clamp( d.pendulumDampingRatio, 0.01f, 5.0f );
				const float maxRad = std::clamp( d.pendulumMaxAngleDeg, 5.0f, 89.0f ) * kLightTrackDegToRad;

				auto sanitizeAxis = [maxRad]( float& theta, float& omega ) noexcept {
					theta = std::isfinite( theta ) ? std::clamp( theta, -maxRad, maxRad ) : 0.0f;
					omega = std::isfinite( omega ) ? omega : 0.0f;
				};
				sanitizeAxis( slot.pendThetaX, slot.pendOmegaX );
				sanitizeAxis( slot.pendThetaY, slot.pendOmegaY );

				simd_float3 carrierAccelCm{ 0.0f, 0.0f, 0.0f };
				if ( slot.carrierVelInit && simDtSec > 1e-5f ) {
					carrierAccelCm = ( scene.subjectVelCmPerSec - slot.prevCarrierVelCm ) / simDtSec;
					if ( !detail::isFinite3( carrierAccelCm ) ) {
						carrierAccelCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
					}
				}
				if ( !slot.carrierVelInit || simDtSec > 0.0f || isScrub ) {
					slot.prevCarrierVelCm = detail::isFinite3( scene.subjectVelCmPerSec )
												? scene.subjectVelCmPerSec
												: simd_make_float3( 0.0f, 0.0f, 0.0f );
					slot.carrierVelInit = true;
				}

				if ( simDtSec > 0.0f ) {
					if ( std::isfinite( slot.pendingImpulseX ) ) {
						slot.pendOmegaX += slot.pendingImpulseX;
					}
					if ( std::isfinite( slot.pendingImpulseY ) ) {
						slot.pendOmegaY += slot.pendingImpulseY;
					}
					slot.pendingImpulseX = 0.0f;
					slot.pendingImpulseY = 0.0f;

					const float maxSubDt = 1.0f / std::max( 4.0f * omega0, 1.0f );
					const uint32_t subSteps = std::clamp<uint32_t>(
						static_cast<uint32_t>( std::ceil( simDtSec / maxSubDt ) ), 4u, 1024u );
					const float h = simDtSec / static_cast<float>( subSteps );
					const float w0Sq = omega0 * omega0;
					const float dampDenom = 1.0f + 2.0f * zeta * omega0 * h;
					const float invL = 1.0f / L;

					for ( uint32_t s = 0u; s < subSteps; ++s ) {
						const float driveX = -w0Sq * std::sin( slot.pendThetaX ) -
											 ( carrierAccelCm.x * invL ) * std::cos( slot.pendThetaX );
						const float driveY = -w0Sq * std::sin( slot.pendThetaY ) -
											 ( carrierAccelCm.y * invL ) * std::cos( slot.pendThetaY );
						slot.pendOmegaX = ( slot.pendOmegaX + driveX * h ) / dampDenom;
						slot.pendOmegaY = ( slot.pendOmegaY + driveY * h ) / dampDenom;

						float nextX = slot.pendThetaX + slot.pendOmegaX * h;
						if ( nextX > maxRad ) {
							nextX = maxRad;
							if ( slot.pendOmegaX > 0.0f ) {
								slot.pendOmegaX = 0.0f;
							}
						} else if ( nextX < -maxRad ) {
							nextX = -maxRad;
							if ( slot.pendOmegaX < 0.0f ) {
								slot.pendOmegaX = 0.0f;
							}
						}
						float nextY = slot.pendThetaY + slot.pendOmegaY * h;
						if ( nextY > maxRad ) {
							nextY = maxRad;
							if ( slot.pendOmegaY > 0.0f ) {
								slot.pendOmegaY = 0.0f;
							}
						} else if ( nextY < -maxRad ) {
							nextY = -maxRad;
							if ( slot.pendOmegaY < 0.0f ) {
								slot.pendOmegaY = 0.0f;
							}
						}
						slot.pendThetaX = nextX;
						slot.pendThetaY = nextY;
					}
					sanitizeAxis( slot.pendThetaX, slot.pendOmegaX );
					sanitizeAxis( slot.pendThetaY, slot.pendOmegaY );
				}

				const float carrierSpeedMps = simd_length( scene.subjectVelCmPerSec ) * kLightTrackCmToM;
				const float bobScale = std::clamp( carrierSpeedMps / 1.5f, 0.0f, 1.5f );
				const float walkBobZ =
					d.walkBobAmplitudeCm * bobScale *
					static_cast<float>( std::sin( timeCtx_.timelineElapsedSec *
												  static_cast<double>( d.walkBobFreqHz * kLightTrackTwoPi ) ) );
				const simd_float3 pivot =
					scene.subjectPosCm + d.carrierHandOffsetCm + simd_make_float3( 0.0f, 0.0f, walkBobZ );
				const simd_float3 rodDir = detail::safeNormalize3(
					simd_make_float3( std::sin( slot.pendThetaX ), std::sin( slot.pendThetaY ),
									  -std::cos( slot.pendThetaX ) * std::cos( slot.pendThetaY ) ),
					simd_make_float3( 0.0f, 0.0f, -1.0f ) );
				desiredPos = pivot + rodDir * L;
				desiredAim = desiredPos + rodDir * 100.0f;
				out.pendulumAngleXRad = slot.pendThetaX;
				out.pendulumAngleYRad = slot.pendThetaY;
				break;
			}

			case LightingRigKind::GafferFlagOrBounceRig:
				return;
		}

		const simd_float3 rawDir =
			detail::safeNormalize3( desiredAim - desiredPos, simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		bool yokeClamped = false;
		const simd_float3 finalDir = slot.yokeServo.update( rawDir, d.yoke, simDtSec, yokeClamped, isScrub );

		out.positionCm = desiredPos;
		out.aimTargetCm = desiredAim;
		out.forwardDir = finalDir;
		out.yokeYawDeg = slot.yokeServo.yawDeg;
		out.yokePitchDeg = slot.yokeServo.pitchDeg;
		out.yokeTravelClamped = yokeClamped;
		out.trackArcLengthCm = static_cast<float>( arcCm );
		out.normalizedTrackU = static_cast<float>( normU );
		out.subjectDistanceM = std::max( simd_length( subjectTargetCm - desiredPos ) * kLightTrackCmToM, 0.1f );
	}

	void updateGafferRigKinematicsPass2( size_t idx, const LightingSceneFrameInput& scene, float dtSec,
										 bool isScrub ) noexcept {
		RigSlot& slot = rigs_[idx];
		const LightingRigDesc& d = slot.desc;
		if ( d.rigKind != LightingRigKind::GafferFlagOrBounceRig ) {
			return;
		}
		AutomatedLightRigState& out = evaluatedStates_[idx];
		const simd_float3 subjectTargetCm = scene.subjectPosCm + d.subjectAimOffsetCm;

		simd_float3 keyPosCm = d.basePositionCm;
		if ( const uint32_t mIdx = findRigIndex( d.masterKeyRigId ); mIdx != kInvalidLightRigId ) {
			keyPosCm = evaluatedStates_[mIdx].positionCm;
		}
		const simd_float3 subjToKey = keyPosCm - subjectTargetCm;
		const simd_float3 keyDirXY = detail::safeNormalize3( simd_make_float3( subjToKey.x, subjToKey.y, 0.0f ),
															 simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 leftXY =
			detail::safeNormalize3( simd_cross( simd_make_float3( 0.0f, 0.0f, 1.0f ), keyDirXY ),
									simd_make_float3( 0.0f, 1.0f, 0.0f ) );

		simd_float3 desiredPos{};
		if ( d.gafferKind == GafferModifierKind::SilkScrim ) {
			const float frac = std::clamp( d.scrimDistanceFraction01, 0.1f, 0.9f );
			desiredPos = subjectTargetCm + subjToKey * frac;
		} else {
			// Place NegativeFillFlag / BounceCard / CutterFlag opposite the key light (with optional azimuth
			// tweak).
			const float offRad = d.gafferAzimuthOffsetDeg * kLightTrackDegToRad;
			const simd_float3 oppBase = -keyDirXY;
			const simd_float3 placeDir = oppBase * std::cos( offRad ) + leftXY * std::sin( offRad );
			desiredPos = scene.subjectPosCm + simd_make_float3( 0.0f, 0.0f, d.gafferHeightOffsetCm ) +
						 placeDir * std::max( d.gafferDistanceCm, 25.0f );
		}

		const simd_float3 rawDir =
			detail::safeNormalize3( subjectTargetCm - desiredPos, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		bool yokeClamped = false;
		const simd_float3 finalDir = slot.yokeServo.update( rawDir, d.yoke, dtSec, yokeClamped, isScrub );
		out.positionCm = desiredPos;
		out.aimTargetCm = subjectTargetCm;
		out.forwardDir = finalDir;
		out.yokeYawDeg = slot.yokeServo.yawDeg;
		out.yokePitchDeg = slot.yokeServo.pitchDeg;
		out.yokeTravelClamped = yokeClamped;
		out.subjectDistanceM = std::max( simd_length( subjectTargetCm - desiredPos ) * kLightTrackCmToM, 0.1f );
	}

	void evaluateFrameInternal( const LightingSceneFrameInput& scene, bool isScrub ) noexcept {
		emittedCues_.clear();

		const float rawDt = std::isfinite( scene.dtSec ) ? std::max( scene.dtSec, 0.0f ) : 0.0f;
		const bool isPlaying = ( timeCtx_.playbackState == TimelinePlaybackState::Playing );
		const float simDt = ( !isScrub && isPlaying ) ? rawDt : 0.0f;
		const float effDt = ( !isScrub && isPlaying ) ? ( rawDt * timeCtx_.timeScale ) : 0.0f;
		timeCtx_.dtSec = effDt;

		// 1. Multi-Clock Temporal Advance (Pillar 3)
		if ( !isScrub && effDt > 0.0f ) {
			const double signedDt =
				timeCtx_.reversePlayback ? -static_cast<double>( effDt ) : static_cast<double>( effDt );
			timeCtx_.timelineElapsedSec = std::max( 0.0, timeCtx_.timelineElapsedSec + signedDt );
			timeCtx_.musicalBeatPhase =
				timeCtx_.timelineElapsedSec * ( static_cast<double>( std::max( timeCtx_.bpm, 1.0f ) ) / 60.0 );
		}

		// 2. Pillar 1: Evaluate 3D Spatial Automation Volumes
		for ( size_t i = 0u; i < volumes_.size(); ++i ) {
			const simd_float3 samplePt =
				volumes_[i].sampleCameraInsteadOfSubject ? scene.cameraPosCm : scene.subjectPosCm;
			volumeWeights_[i] =
				volumes_[i].evaluateWeight( samplePt, cfg_.spatialVolumes.corridorProjectionSamples );
		}

		// 3. Pillar 4: Advance Effect Envelope Followers & Physical Impulses
		evaluateEffectBindings( scene, simDt, isScrub );

		// 4. Snapshot previous track metrics & Step Rig Kinematics (Pass 1 & Pass 2)
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			const RigSlot& rs = rigs_[i];
			rigs_[i].prevArcCmForTrigger =
				( rs.desc.primarySpline != nullptr && rs.desc.primarySpline->totalArcLengthCm() > 1e-6 )
					? rs.currentArcCm
					: -1.0;
		}
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			updateRigKinematicsPass1( i, scene, simDt, effDt, rigs_[i].lastEvaluatedTrackSpeedMult, isScrub );
		}
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			updateGafferRigKinematicsPass2( i, scene, simDt, isScrub );
		}

		// 5. Pillar 2: Evaluate Triggers (zone enter/exit, track markers, events, camera cues, thresholds)
		if ( !isScrub && isPlaying ) {
			evaluateTriggers( scene, simDt );
		}

		// 6. DMX-512 Cue Stack Crossfade Step & Blackout Fade Ramp
		if ( !isScrub && isPlaying ) {
			stepDmxCueStack( simDt );
		}
		{
			const float blackoutTarget = blackoutActive_ ? 0.0f : 1.0f;
			const float boFade = cfg_.dmxShowControl.blackoutFadeSec;
			if ( boFade <= 1e-5f || isScrub ) {
				blackoutGain_ = blackoutTarget;
			} else if ( simDt > 0.0f ) {
				const float maxStep = simDt / boFade;
				if ( blackoutGain_ < blackoutTarget ) {
					blackoutGain_ = std::min( blackoutTarget, blackoutGain_ + maxStep );
				} else if ( blackoutGain_ > blackoutTarget ) {
					blackoutGain_ = std::max( blackoutTarget, blackoutGain_ - maxStep );
				}
			}
		}

		// 7. Unified Four-Pillar Parameter Automation Blend Stack & Photometric Solvers (Pass 1)
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			RigSlot& slot = rigs_[i];
			const LightingRigDesc& d = slot.desc;
			const DmxRigChannelState& dmx = dmxChannels_[i];
			AutomatedLightRigState& out = evaluatedStates_[i];

			const CinemaGelSample baseGel =
				evaluateCinemaGelCrossfade( d.baseGelA, d.baseGelB, d.baseGelCrossfade01 );

			std::array<float, kLightingParamCount> params{};
			params[static_cast<size_t>( LightingParamId::IntensityScalar )] = d.baseIntensityScalar;
			params[static_cast<size_t>( LightingParamId::LuminousFluxLm )] = d.baseLuminousFluxLm;
			params[static_cast<size_t>( LightingParamId::ExposureOffsetEv )] = d.baseExposureOffsetEv;
			params[static_cast<size_t>( LightingParamId::ColorTemperatureK )] =
				dmx.hasCctTarget ? dmx.currentCctK : d.baseColorTemperatureK;
			params[static_cast<size_t>( LightingParamId::DuvTint )] = d.baseDuvTint;
			params[static_cast<size_t>( LightingParamId::GelTintR )] =
				dmx.hasGelTarget ? dmx.currentGelRgb.x : baseGel.transmissionRgb.x;
			params[static_cast<size_t>( LightingParamId::GelTintG )] =
				dmx.hasGelTarget ? dmx.currentGelRgb.y : baseGel.transmissionRgb.y;
			params[static_cast<size_t>( LightingParamId::GelTintB )] =
				dmx.hasGelTarget ? dmx.currentGelRgb.z : baseGel.transmissionRgb.z;
			params[static_cast<size_t>( LightingParamId::GelMix01 )] =
				dmx.hasGelTarget ? dmx.currentGelMix01 : d.baseGelMix01;
			params[static_cast<size_t>( LightingParamId::SpotInnerConeDeg )] = d.baseSpotInnerConeDeg;
			params[static_cast<size_t>( LightingParamId::SpotOuterConeDeg )] =
				dmx.hasConeTarget ? dmx.currentOuterConeDeg : d.baseSpotOuterConeDeg;
			params[static_cast<size_t>( LightingParamId::SoftboxWidthCm )] = d.baseSoftboxWidthCm;
			params[static_cast<size_t>( LightingParamId::SoftboxHeightCm )] = d.baseSoftboxHeightCm;
			params[static_cast<size_t>( LightingParamId::DiffusionFrost01 )] = d.baseDiffusionFrost01;
			params[static_cast<size_t>( LightingParamId::BarnDoorLeftDeg )] = d.baseBarnDoorsDeg.x;
			params[static_cast<size_t>( LightingParamId::BarnDoorRightDeg )] = d.baseBarnDoorsDeg.y;
			params[static_cast<size_t>( LightingParamId::BarnDoorTopDeg )] = d.baseBarnDoorsDeg.z;
			params[static_cast<size_t>( LightingParamId::BarnDoorBottomDeg )] = d.baseBarnDoorsDeg.w;
			params[static_cast<size_t>( LightingParamId::GoboRotationDeg )] = d.baseGoboRotationDeg;
			params[static_cast<size_t>( LightingParamId::GoboRotationSpeedDps )] = d.baseGoboRotationSpeedDps;
			params[static_cast<size_t>( LightingParamId::GoboFocusBlur01 )] = d.baseGoboFocusBlur01;
			params[static_cast<size_t>( LightingParamId::VolumetricScatterGain )] = d.baseVolumetricScatterGain;
			params[static_cast<size_t>( LightingParamId::ShadowSoftnessRadiusCm )] =
				d.baseShadowSoftnessRadiusCm;
			params[static_cast<size_t>( LightingParamId::StrobeRateHz )] = d.baseStrobeRateHz;
			params[static_cast<size_t>( LightingParamId::TrackSpeedMultiplier )] = d.baseTrackSpeedMultiplier;
			params[static_cast<size_t>( LightingParamId::KeyToFillContrastRatio )] = d.targetKeyToFillRatio;

			// Collect all 4 pillars into pre-reserved paramOpsScratch_ (0 heap allocs!).
			paramOpsScratch_.clear();
			const uint32_t rigGroupBit = lightGroupMaskBit( d.groupId );
			uint32_t orderSeq = 0u;

			// Pillar 1: Feathered 3D Spatial Automation Volumes
			for ( size_t v = 0u; v < volumes_.size(); ++v ) {
				const LightingAutomationVolume& vol = volumes_[v];
				const float w = volumeWeights_[v];
				if ( !( w > cfg_.spatialVolumes.blendEpsilon ) ) {
					continue;
				}
				if ( vol.targetRigId != kInvalidLightRigId && vol.targetRigId != d.rigId ) {
					continue;
				}
				if ( ( vol.targetGroupMask & rigGroupBit ) == 0u ) {
					continue;
				}
				for ( uint32_t p = 0u; p < vol.paramCount; ++p ) {
					if ( paramOpsScratch_.size() < paramOpsScratch_.capacity() ) {
						paramOpsScratch_.push_back(
							ParamBlendOp{ vol.paramTargets[p].param, vol.paramTargets[p].blendMode,
										  vol.priority, orderSeq++, vol.paramTargets[p].targetValue, w } );
					}
				}
			}

			// Pillars 1/2/3: Multi-Driver Keyframe Lanes
			for ( size_t l = 0u; l < lanes_.size(); ++l ) {
				const LightingAutomationLane& lane = lanes_[l];
				if ( !lane.enabled || lane.keyframes.empty() ) {
					continue;
				}
				if ( lane.targetRigId != kInvalidLightRigId && lane.targetRigId != d.rigId ) {
					continue;
				}
				if ( ( lane.targetGroupMask & rigGroupBit ) == 0u ) {
					continue;
				}
				float val = 0.0f;
				if ( lane.driver == AutomationDriverKind::TriggerLocalAgeSec ) {
					const TriggerSlot* ts = findTriggerSlot( lane.driverSourceId );
					if ( ts != nullptr && ts->rule.conflictPolicy == TriggerConflictPolicy::BlendAdditive &&
						 ts->activeAgeCount > 1u ) {
						if ( lane.blend == AutomationBlendMode::Multiply ) {
							val = 1.0f;
							for ( uint32_t inst = 0u; inst < ts->activeAgeCount; ++inst ) {
								val *= lane.evaluateAt( ts->activeAgesSec[inst] );
							}
						} else if ( lane.blend == AutomationBlendMode::Max ) {
							val = lane.evaluateAt( ts->activeAgesSec[0] );
							for ( uint32_t inst = 1u; inst < ts->activeAgeCount; ++inst ) {
								val = std::max( val, lane.evaluateAt( ts->activeAgesSec[inst] ) );
							}
						} else if ( lane.blend == AutomationBlendMode::Min ) {
							val = lane.evaluateAt( ts->activeAgesSec[0] );
							for ( uint32_t inst = 1u; inst < ts->activeAgeCount; ++inst ) {
								val = std::min( val, lane.evaluateAt( ts->activeAgesSec[inst] ) );
							}
						} else {
							for ( uint32_t inst = 0u; inst < ts->activeAgeCount; ++inst ) {
								val += lane.evaluateAt( ts->activeAgesSec[inst] );
							}
						}
					} else {
						val = lane.evaluateAt( resolveDriverValue( lane, out, scene ) );
					}
				} else {
					const float driverVal = resolveDriverValue( lane, out, scene );
					val = lane.evaluateAt( driverVal );
				}
				if ( paramOpsScratch_.size() < paramOpsScratch_.capacity() ) {
					paramOpsScratch_.push_back( ParamBlendOp{ lane.param, lane.blend, lane.priority, orderSeq++,
															  val, lane.layerWeight } );
				}
			}

			// Pillar 4: Effect-Based Automation Bindings
			for ( size_t eb = 0u; eb < effectBindings_.size(); ++eb ) {
				const EffectBindingSlot& eSlot = effectBindings_[eb];
				const EffectAutomationBinding& b = eSlot.binding;
				if ( !b.enabled ) {
					continue;
				}
				if ( b.targetRigId != kInvalidLightRigId && b.targetRigId != d.rigId ) {
					continue;
				}
				if ( ( b.targetGroupMask & rigGroupBit ) == 0u ) {
					continue;
				}
				const float outVal = b.outputAtZero + ( b.outputAtOne - b.outputAtZero ) * eSlot.envelope01;
				if ( paramOpsScratch_.size() < paramOpsScratch_.capacity() ) {
					paramOpsScratch_.push_back(
						ParamBlendOp{ b.targetParam, b.blend, b.priority, orderSeq++, outVal, 1.0f } );
				}
			}

			std::sort( paramOpsScratch_.begin(), paramOpsScratch_.end(),
					   []( const ParamBlendOp& a, const ParamBlendOp& b ) noexcept {
						   if ( a.priority != b.priority ) {
							   return a.priority < b.priority;
						   }
						   return a.sourceOrder < b.sourceOrder;
					   } );

			std::array<PriorityWeightedGroup, kLightingParamCount> pwGroups{};
			for ( const ParamBlendOp& op : paramOpsScratch_ ) {
				const size_t pIdx = static_cast<size_t>( op.param );
				if ( pIdx >= kLightingParamCount ) {
					continue;
				}
				const float w = std::clamp( op.weight, 0.0f, 1.0f );
				if ( !( w > 1e-6f ) || !std::isfinite( op.value ) ) {
					continue;
				}
				if ( op.blend == AutomationBlendMode::PriorityWeighted ) {
					pwGroups[pIdx].accumulate( op.priority, op.value, w );
				} else {
					if ( pwGroups[pIdx].active ) {
						pwGroups[pIdx].flushTo( params[pIdx] );
					}
					applyParamBlendOp( params, op );
				}
			}
			for ( size_t pIdx = 0u; pIdx < kLightingParamCount; ++pIdx ) {
				if ( pwGroups[pIdx].active ) {
					pwGroups[pIdx].flushTo( params[pIdx] );
				}
			}

			// DMX Show Control Dimmer * Group Submaster * Grand Master / Blackout Fade
			const float grpMaster = groupSubmaster( d.groupId );
			const float gm = grandMaster01_ * blackoutGain_;
			const float dmxDimmer = dmx.hasDimmerTarget ? dmx.currentDimmer01 : 1.0f;
			const float automatedIntensity =
				std::max( params[static_cast<size_t>( LightingParamId::IntensityScalar )], 0.0f );
			const float rawDimmerCmd =
				std::clamp( automatedIntensity * dmxDimmer * grpMaster * gm, 0.0f, 100.0f );

			// Tungsten Thermal Filament Lag vs LED Instantaneous / HMI Ramp
			float cctK = std::clamp( params[static_cast<size_t>( LightingParamId::ColorTemperatureK )],
									 cfg_.photometrics.minColorTempK, cfg_.photometrics.maxColorTempK );
			float duv = std::clamp( params[static_cast<size_t>( LightingParamId::DuvTint )], -0.05f, 0.05f );
			float finalIntensity = rawDimmerCmd;

			const float normTargetDim = std::clamp( rawDimmerCmd, 0.0f, 1.0f );
			const float excessGain = ( rawDimmerCmd > 1.0f ) ? rawDimmerCmd : 1.0f;
			if ( d.emitterTech == LampEmitterTechnology::TungstenIncandescent ) {
				const float tauHeat = ( d.tungstenTauHeatSec > 0.0f ) ? d.tungstenTauHeatSec
																	  : cfg_.photometrics.tungstenTauHeatSec;
				const float tauCool = ( d.tungstenTauCoolSec > 0.0f ) ? d.tungstenTauCoolSec
																	  : cfg_.photometrics.tungstenTauCoolSec;
				const float fullCct = ( d.tungstenFullCctK > 0.0f )
										  ? d.tungstenFullCctK
										  : std::min( cctK, cfg_.photometrics.tungstenFullCctK );
				const float minGlowCct = ( d.tungstenMinGlowCctK > 0.0f )
											 ? d.tungstenMinGlowCctK
											 : cfg_.photometrics.tungstenMinGlowCctK;

				if ( simDt > 0.0f && !isScrub ) {
					const float tau = ( normTargetDim >= slot.filamentThermal01 ) ? tauHeat : tauCool;
					const float alpha = 1.0f - std::exp( -simDt / std::max( tau, 1e-4f ) );
					slot.filamentThermal01 += ( normTargetDim - slot.filamentThermal01 ) * alpha;
				} else if ( isScrub ) {
					slot.filamentThermal01 = normTargetDim;
				}
				const float th = std::clamp( slot.filamentThermal01, 0.0f, 1.0f );
				finalIntensity = std::pow( th, 1.25f ) * excessGain;
				const float warmCct =
					minGlowCct + ( std::max( fullCct, minGlowCct ) - minGlowCct ) *
									 std::pow( th, cfg_.photometrics.tungstenWarmShiftExponent );
				cctK = std::clamp( warmCct, cfg_.photometrics.minColorTempK, cfg_.photometrics.maxColorTempK );
			} else if ( d.emitterTech == LampEmitterTechnology::HmiDischarge ) {
				if ( simDt > 0.0f && !isScrub ) {
					const float alpha =
						1.0f - std::exp( -simDt / std::max( cfg_.photometrics.hmiRampTauSec, 1e-4f ) );
					slot.filamentThermal01 += ( normTargetDim - slot.filamentThermal01 ) * alpha;
				} else if ( isScrub ) {
					slot.filamentThermal01 = normTargetDim;
				}
				finalIntensity = std::clamp( slot.filamentThermal01, 0.0f, 1.0f ) * excessGain;
			} else {
				// LedSolidState / FluorescentTube / OpenFlamePractical respond instantaneously to dimmer.
				slot.filamentThermal01 = normTargetDim;
				finalIntensity = rawDimmerCmd;
			}

			// Procedural Practical Modulator & Electronic Strobe
			const PracticalModulatorKind activeMod =
				( slot.triggeredModulatorOverride != PracticalModulatorKind::None )
					? slot.triggeredModulatorOverride
					: d.practicalModulator;
			if ( slot.triggeredPulseAgeSec >= 0.0f && simDt > 0.0f ) {
				slot.triggeredPulseAgeSec += simDt;
			}
			const PracticalModulatorOutput modOut =
				evaluatePracticalModulator( activeMod, timeCtx_.timelineElapsedSec, d.flickerSeed,
											d.practicalModulatorDepth01, slot.triggeredPulseAgeSec );
			finalIntensity *= modOut.intensityMultiplier;
			cctK = std::clamp( cctK + modOut.cctDeltaK, cfg_.photometrics.minColorTempK,
							   cfg_.photometrics.maxColorTempK );
			duv = std::clamp( duv + modOut.duvDelta, -0.05f, 0.05f );

			const float strobeHz =
				std::max( params[static_cast<size_t>( LightingParamId::StrobeRateHz )], 0.0f );
			if ( strobeHz > 0.01f ) {
				const double stPhase =
					modulator_detail::fractD( timeCtx_.timelineElapsedSec * static_cast<double>( strobeHz ) );
				finalIntensity *= ( stPhase < 0.25 ) ? 1.0f : 0.0f;
			}

			// Unified Cinema Gel Application (single RGB filter on un-gelled lamp Planckian RGB +
			// consistent CCT/Duv metadata & calibrated luminous transmission for both base & DMX gels).
			const simd_float3 planckRgb = areaKelvinDuvToLinearRgb( cctK, duv );
			const float gelMix =
				std::clamp( params[static_cast<size_t>( LightingParamId::GelMix01 )], 0.0f, 1.0f );
			const simd_float3 gelRgb = simd_make_float3(
				std::clamp( params[static_cast<size_t>( LightingParamId::GelTintR )], 0.0f, 2.0f ),
				std::clamp( params[static_cast<size_t>( LightingParamId::GelTintG )], 0.0f, 2.0f ),
				std::clamp( params[static_cast<size_t>( LightingParamId::GelTintB )], 0.0f, 2.0f ) );
			const simd_float3 gelFilter =
				simd_make_float3( 1.0f, 1.0f, 1.0f ) * ( 1.0f - gelMix ) + gelRgb * gelMix;
			simd_float3 finalColor =
				simd_make_float3( planckRgb.x * gelFilter.x * modOut.colorMultiplierRgb.x,
								  planckRgb.y * gelFilter.y * modOut.colorMultiplierRgb.y,
								  planckRgb.z * gelFilter.z * modOut.colorMultiplierRgb.z );
			const float finalLum = areaLuminance( finalColor );
			if ( finalLum > 1e-6f ) {
				finalColor /= finalLum;
			}

			const float activeGelLuminousTrans =
				dmx.hasGelTarget ? dmx.currentGelLuminousTrans : baseGel.luminousTransmission;
			const float activeGelMiredShift = dmx.hasGelTarget ? dmx.currentGelMiredShift : baseGel.miredShift;
			const float activeGelDuvShift = dmx.hasGelTarget ? dmx.currentGelDuvShift : baseGel.duvShift;
			const float gelLuminousTransmission =
				1.0f + ( std::clamp( activeGelLuminousTrans, 0.0f, 1.0f ) - 1.0f ) * gelMix;
			slot.lastGelLuminousTrans = gelLuminousTransmission;
			if ( gelMix > 1e-4f ) {
				cctK =
					applyMiredShiftToKelvin( cctK, activeGelMiredShift * gelMix,
											 cfg_.photometrics.minColorTempK, cfg_.photometrics.maxColorTempK );
				duv = std::clamp( duv + activeGelDuvShift * gelMix, -0.05f, 0.05f );
			}

			// Optics, Shaping & Gobo Rotation
			const float softW =
				std::max( params[static_cast<size_t>( LightingParamId::SoftboxWidthCm )], 1.0f );
			const float softH =
				std::max( params[static_cast<size_t>( LightingParamId::SoftboxHeightCm )], 1.0f );
			const float goboSpeed = params[static_cast<size_t>( LightingParamId::GoboRotationSpeedDps )];
			if ( isScrub || d.scrubDeterministic ) {
				slot.goboAngleAccumDeg = static_cast<float>(
					std::fmod( timeCtx_.timelineElapsedSec * static_cast<double>( goboSpeed ), 360.0 ) );
			} else if ( simDt > 0.0f ) {
				slot.goboAngleAccumDeg = std::fmod( slot.goboAngleAccumDeg + goboSpeed * simDt, 360.0f );
			}
			const float goboRotDeg = params[static_cast<size_t>( LightingParamId::GoboRotationDeg )] +
									 slot.goboAngleAccumDeg + modOut.rotationDegDelta;

			simd_float3 basisFwd{}, basisT{}, basisB{};
			detail::buildOrthonormalBasisFromForward( out.forwardDir, goboRotDeg, basisFwd, basisT, basisB );

			// Photometric Intensity & Inverse-Square Constant-Illuminance Distance Lock
			const float fluxLm =
				std::max( params[static_cast<size_t>( LightingParamId::LuminousFluxLm )], 0.0f );
			const float expEv =
				std::clamp( params[static_cast<size_t>( LightingParamId::ExposureOffsetEv )], -20.0f, 20.0f );
			const float evGain = std::exp2( expEv );
			const bool isArea = detail::isAreaEmitterShape( d.shape, d.gafferKind );
			const float diskOrTubeRadiusCm =
				std::max( d.baseDiskRadiusCm, ( d.shape == kAreaShapeTube ) ? 0.25f : 0.5f );
			const float areaM2 =
				detail::computeEmitterAreaM2( d.shape, d.gafferKind, softW, softH, diskOrTubeRadiusCm );
			const float distM = std::max( out.subjectDistanceM, 0.1f );
			const bool isNegativeFlag = ( d.gafferKind == GafferModifierKind::NegativeFillFlag ||
										  d.gafferKind == GafferModifierKind::CutterFlag );
			const float bounceRefl = ( d.gafferKind == GafferModifierKind::BounceCard )
										 ? std::clamp( d.bounceReflectance01, 0.0f, 1.0f )
										 : 1.0f;

			const float effectiveFluxLm = fluxLm * evGain * gelLuminousTransmission;
			float outFluxLm = effectiveFluxLm;
			float peakCd = 0.0f;
			float nits = 0.0f;
			if ( isArea ) {
				nits = photometricLumensToNitsArea( effectiveFluxLm, areaM2 );
				peakCd = nits * areaM2;
			} else {
				peakCd = photometricLumensToCandelaIsotropic( effectiveFluxLm );
				nits = peakCd / areaM2;
			}
			bool clampedIllum = false;

			if ( d.lockConstantIlluminanceLux > 0.0f && !isNegativeFlag ) {
				const float requiredCd = ( bounceRefl > 1e-6f )
											 ? ( d.lockConstantIlluminanceLux * distM * distM / bounceRefl )
											 : 0.0f;
				const float maxCd = std::max( d.maxFixtureCandela, 1.0f ) * gelLuminousTransmission;
				if ( requiredCd > maxCd ) {
					peakCd = maxCd;
					clampedIllum = true;
				} else {
					peakCd = requiredCd;
				}
				if ( isArea ) {
					nits = peakCd / areaM2;
					outFluxLm = peakCd * kLightTrackPi;
				} else {
					outFluxLm = peakCd * ( 4.0f * kLightTrackPi );
					nits = peakCd / areaM2;
				}
			}

			float effLux = 0.0f;
			if ( d.enabled && !isNegativeFlag ) {
				effLux = isArea ? ( ( nits * areaM2 * finalIntensity * bounceRefl ) / ( distM * distM ) )
								: ( ( peakCd * finalIntensity ) / ( distM * distM ) );
			}

			out.rigId = d.rigId;
			out.rigKind = d.rigKind;
			out.gafferKind = d.gafferKind;
			out.groupId = d.groupId;
			out.shape = d.shape;
			out.areaFlags = d.areaFlags;
			out.channelMask = d.channelMask;
			out.enabled = d.enabled;
			out.castsShadows = d.castsShadows;
			out.forwardDir = basisFwd;
			out.tangentDir = basisT;
			out.bitangentDir = basisB;
			out.intensityScalar = finalIntensity;
			out.dimmerCommand01 = normTargetDim;
			out.filamentThermalState01 = slot.filamentThermal01;
			out.luminousFluxLm = outFluxLm;
			out.peakCandela = peakCd;
			out.luminanceNits = nits;
			out.exposureOffsetEv = expEv;
			out.targetIlluminanceLux = d.lockConstantIlluminanceLux;
			out.evaluatedSubjectIlluminanceLux = effLux;
			out.evaluatedKeyToFillRatio =
				std::max( params[static_cast<size_t>( LightingParamId::KeyToFillContrastRatio )], 1.0f );
			out.colorTemperatureK = cctK;
			out.duvTint = duv;
			out.gelTintRgb = gelRgb;
			out.gelMix01 = gelMix;
			out.resolvedLinearColorRgb = finalColor;
			out.spotInnerConeDeg =
				std::clamp( params[static_cast<size_t>( LightingParamId::SpotInnerConeDeg )], 0.5f, 89.0f );
			out.spotOuterConeDeg =
				std::clamp( std::max( params[static_cast<size_t>( LightingParamId::SpotOuterConeDeg )],
									  out.spotInnerConeDeg + 0.5f ),
							1.0f, 89.5f );
			out.softboxWidthCm = softW;
			out.softboxHeightCm = softH;
			out.diskRadiusCm = diskOrTubeRadiusCm;
			out.influenceRadiusCm = d.influenceRadiusCm;
			out.diffusionFrost01 =
				std::clamp( params[static_cast<size_t>( LightingParamId::DiffusionFrost01 )], 0.0f, 1.0f );
			out.barnDoorsDeg = simd_make_float4(
				std::clamp( params[static_cast<size_t>( LightingParamId::BarnDoorLeftDeg )], 0.0f, 85.0f ),
				std::clamp( params[static_cast<size_t>( LightingParamId::BarnDoorRightDeg )], 0.0f, 85.0f ),
				std::clamp( params[static_cast<size_t>( LightingParamId::BarnDoorTopDeg )], 0.0f, 85.0f ),
				std::clamp( params[static_cast<size_t>( LightingParamId::BarnDoorBottomDeg )], 0.0f, 85.0f ) );
			out.iesSlice = d.iesSlice;
			out.goboSlice = d.goboSlice;
			out.emitterTexSlice = d.emitterTexSlice;
			out.goboRotationDeg = goboRotDeg;
			out.goboRotationSpeedDps = goboSpeed;
			out.goboFocusBlur01 =
				std::clamp( params[static_cast<size_t>( LightingParamId::GoboFocusBlur01 )], 0.0f, 1.0f );
			out.goboFovDeg = d.goboFovDeg;
			out.volumetricScatterGain =
				std::max( params[static_cast<size_t>( LightingParamId::VolumetricScatterGain )], 0.0f );
			out.shadowSoftnessRadiusCm =
				std::max( params[static_cast<size_t>( LightingParamId::ShadowSoftnessRadiusCm )], 0.1f );
			out.strobeRateHz = strobeHz;
			out.trackSpeedMultiplier =
				std::max( params[static_cast<size_t>( LightingParamId::TrackSpeedMultiplier )], 0.01f );
			slot.lastEvaluatedTrackSpeedMult = out.trackSpeedMultiplier;
			out.negativeFillAbsorption01 = std::clamp( d.negativeFillAbsorption01, 0.0f, 1.0f );
			out.bounceReflectance01 = std::clamp( d.bounceReflectance01, 0.0f, 1.0f );
			out.flickerSeed = d.flickerSeed;
			out.constantIlluminanceClamped = clampedIllum;
		}

		// 8. Photometric Pass 2: Automated Key-to-Fill Contrast Ratio Lock
		const float pass2Gm = grandMaster01_ * blackoutGain_;
		for ( size_t i = 0u; i < rigs_.size(); ++i ) {
			const LightingRigDesc& d = rigs_[i].desc;
			if ( d.contrastLockMasterRigId == kInvalidLightRigId ) {
				continue;
			}
			const uint32_t mIdx = findRigIndex( d.contrastLockMasterRigId );
			if ( mIdx == kInvalidLightRigId || mIdx == i ) {
				continue;
			}
			AutomatedLightRigState& fillOut = evaluatedStates_[i];
			const AutomatedLightRigState& keyOut = evaluatedStates_[mIdx];
			const float targetRatio = std::max( fillOut.evaluatedKeyToFillRatio, 1.01f );
			const float keyLux = std::max( keyOut.evaluatedSubjectIlluminanceLux, 0.0f );
			const float targetFillLux =
				( d.contrastConvention == ContrastRatioConvention::CombinedHighlightToShadow )
					? ( keyLux / std::max( targetRatio - 1.0f, 1e-4f ) )
					: ( keyLux / targetRatio );

			const float distM = std::max( fillOut.subjectDistanceM, 0.1f );
			const float maxCd = std::max( d.maxFixtureCandela, 1.0f ) * rigs_[i].lastGelLuminousTrans;
			const float fillGate = d.enabled ? ( groupSubmaster( d.groupId ) * pass2Gm ) : 0.0f;
			const float bounceRefl = ( d.gafferKind == GafferModifierKind::BounceCard )
										 ? std::clamp( fillOut.bounceReflectance01, 0.0f, 1.0f )
										 : 1.0f;
			const float effectiveGate = fillGate * bounceRefl;
			if ( effectiveGate <= 1e-6f || targetFillLux <= 0.0f ) {
				fillOut.peakCandela = 0.0f;
				fillOut.luminanceNits = 0.0f;
				fillOut.luminousFluxLm = 0.0f;
				fillOut.intensityScalar = 0.0f;
				fillOut.evaluatedSubjectIlluminanceLux = 0.0f;
				fillOut.evaluatedKeyToFillRatio = 0.0f;
				fillOut.constantIlluminanceClamped = false;
				continue;
			}

			const float reqCd = ( targetFillLux * distM * distM ) / std::max( effectiveGate, 1e-6f );
			const float clampedCd = std::min( reqCd, maxCd );
			const bool fillIsArea = detail::isAreaEmitterShape( fillOut.shape, d.gafferKind );
			const float areaM2 =
				detail::computeEmitterAreaM2( fillOut.shape, d.gafferKind, fillOut.softboxWidthCm,
											  fillOut.softboxHeightCm, fillOut.diskRadiusCm );
			fillOut.peakCandela = clampedCd;
			if ( fillIsArea ) {
				fillOut.luminousFluxLm = clampedCd * kLightTrackPi;
				fillOut.luminanceNits = clampedCd / areaM2;
			} else {
				fillOut.luminousFluxLm = clampedCd * ( 4.0f * kLightTrackPi );
				fillOut.luminanceNits = clampedCd / areaM2;
			}
			fillOut.intensityScalar = fillGate;
			const float achievedFillLux = ( clampedCd * effectiveGate ) / ( distM * distM );
			fillOut.evaluatedSubjectIlluminanceLux = achievedFillLux;
			if ( achievedFillLux > 1e-6f ) {
				fillOut.evaluatedKeyToFillRatio =
					( d.contrastConvention == ContrastRatioConvention::CombinedHighlightToShadow )
						? ( ( keyLux + achievedFillLux ) / achievedFillLux )
						: ( keyLux / achievedFillLux );
			} else {
				fillOut.evaluatedKeyToFillRatio = 0.0f;
			}
			fillOut.constantIlluminanceClamped = ( reqCd > maxCd );
		}
	}

	LightingTrackAndAutomationConfig cfg_{};
	LightingTimeContext timeCtx_{};

	std::vector<RigSlot> rigs_{};
	std::vector<AutomatedLightRigState> evaluatedStates_{};
	std::vector<DmxRigChannelState> dmxChannels_{};
	std::vector<LightingAutomationLane> lanes_{};
	std::vector<LightingAutomationVolume> volumes_{};
	std::vector<float> volumeWeights_{};
	std::vector<TriggerSlot> triggers_{};
	std::vector<DmxCueDescriptor> dmxCues_{};
	std::vector<DmxRigCueTarget> dmxCueTargets_{};
	std::vector<EffectBindingSlot> effectBindings_{};

	mutable std::vector<ParamBlendOp> paramOpsScratch_{};
	std::array<PendingExternalEvent, 64u> pendingEvents_{};
	uint32_t pendingEventCount_ = 0u;
	std::vector<LightingCueEvent> emittedCues_{};

	std::array<float, kLightGroupCount> groupSubmasters_{ { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f } };
	float grandMaster01_ = 1.0f;
	bool blackoutActive_ = false;
	float blackoutGain_ = 1.0f;
	uint32_t activeCueIndex_ = kInvalidLightRigId;
	uint32_t activeCueId_ = 0u;
	float cueElapsedSec_ = 0.0f;
	bool cueAutoFollowFired_ = false;
	float cueFadeOverrideSec_ = -1.0f;

	LightingCueCallback cueCallback_ = nullptr;
	void* cueCallbackCtx_ = nullptr;
};

} // namespace engine::render::lighting::tracks

#endif // ORRA_ENGINE_RENDER_LIGHTING_TRACKS_AND_AUTOMATION_HPP
