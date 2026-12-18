#pragma once
#ifndef ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_HPP_INCLUDED
#define ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_HPP_INCLUDED

// Pure C++20 header-only implementation of OrraMetal's UniversalAutomationDirector:
//   - Unified 4-Pillar Automation Core (Location, Event/Trigger, Temporal, Effect)
//   - Deterministic Zero-Alloc Priority/Blend Stack (std::sort introsort + orderKey)
//   - Signal Conditioning (Transfer Curves, A/R Envelope, Critically-Damped Spring,
//     1D Kalman Filter, Schmitt Hysteresis, Quantization) & Sidechain Ducking
//   - Closed-Loop Goal Seekers (Middle-Gray Exposure PID, Silhouette Contrast,
//     Attention Auto-Focus/Auto-Key with human reaction lag, Frame-Budget LOD/VRS)
//   - Engine-Wide MasterCue Show-Control Desk & Predictive Look-Ahead Horizon
//   - All 12 Typed Opt-In Domain Binding Ports (0 B when disabled / unbound)
//   - Non-Bypassable Final-Stage ITU-R BT.1702 / WCAG 2.3.1 Safety & Accessibility Governor
//   - Deterministic GGPO Rollback Snapshot, AtomicSaveJournal Persistence Delta,
//     Live Remote Show-Control Parser, Sandboxed Modding VM Bridge, Zero-Alloc
//     Take-Capture Recorder, and OrraDag A/B Look Comparison Profile
//
// Strictly pure C++20 (no __OBJC__, no Game/ includes), mirroring
// OrraMetal/Engine/Config/Core/Automation/universal_automation_director_config.json.

#include "Engine/Core/Automation/UniversalAutomationDirector.h"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <xlocale.h>
#endif

namespace engine::core::automation {

// Strict Mirrored Config Schema:
//   OrraMetal/Engine/Config/Core/Automation/universal_automation_director_config.json
struct UniversalAutomationDirectorConfig {
	struct CapacitiesConfig {
		uint32_t maxSpatialVolumes = 64u;
		uint32_t maxLandmarks = 32u;
		uint32_t maxTrackMarkers = 64u;
		uint32_t maxTriggerRules = 64u;
		uint32_t maxActiveTriggerActions = 32u;
		uint32_t maxTimelineLanes = 64u;
		uint32_t maxKeyframesPerLane = 128u;
		uint32_t maxEffectRoutes = 64u;
		uint32_t maxSidechainDuckers = 16u;
		uint32_t maxGoalSeekers = 16u;
		uint32_t maxMasterCues = 32u;
		uint32_t maxMasterCueTargets = 256u;
		uint32_t maxActiveMasterCues = 16u;
		uint32_t maxHorizonDirectives = 32u;
		uint32_t maxBlendContributions = 512u;
		uint32_t maxRemoteOverrides = 32u;
		uint32_t maxVmProposalsPerFrame = 32u;
		uint32_t maxTakeFrames = 600u;
	};

	struct TemporalConfig {
		float defaultBpm = 120.0f;
		uint32_t defaultSampleRateHz = 48000u;
		uint32_t defaultBeatsPerBar = 4u;
		uint32_t defaultSubdivisionsPerBeat = 4u;
		double defaultWorldTimeOfDayHours = 12.0;
		double defaultLookAheadHorizonSec = 2.0;
	};

	struct PupillaryReflexConfig {
		bool enabled = true;
		float minDiameterMm = 2.0f;
		float maxDiameterMm = 7.5f;
		float halfSaturationLux = 30.0f;
		float hillExponent = 0.45f;
		float constrictTauSec = 0.25f;
		float dilateTauSec = 1.2f;
	};

	struct BlastFanoutConfig {
		bool enabled = true;
		float overpressureThresholdPa = 500.0f;
		float overpressureReferencePa = 15000.0f;
		float cameraTraumaGain = 1.25f;
		float lightingPendulumGain = 6.5f;
		float gridBrownoutDrop = 0.55f;
		float emArcGain = 0.9f;
		float audioSplBoostDb = 35.0f;
		float hapticRumbleGain = 1.0f;
		float aiHearingMaskDb = 60.0f;
		float aiCrowdPanicGain = 0.95f;
		float ragdollStumbleNs = 320.0f;
	};

	struct SafetyGovernorConfig {
		float maxFlashesPerSec = 3.0f;
		float flashLuminanceDeltaThreshold = 0.10f;
		float maxAudioPeakSplDb = 98.0f;
		bool reducedMotionDefault = false;
		float reducedMotionMaxDutchRollDeg = 3.0f;
		float reducedMotionMaxFovWarpDelta = 0.05f;
		float reducedMotionMaxTrauma01 = 0.15f;
		CvdAccessibilityMode defaultCvdMode = CvdAccessibilityMode::None;
		float defaultCvdStrength01 = 0.0f;
	};

	struct VmBridgeConfig {
		bool enabled = true;
		uint32_t gasBudgetPerFrame = 1000u;
		uint32_t allowedCapabilityMask = 7u;
	};

	uint32_t schemaVersion = 1u;
	bool enabled = true;
	CapacitiesConfig capacities{};
	TemporalConfig temporal{};
	PupillaryReflexConfig pupillaryReflex{};
	BlastFanoutConfig blastFanout{};
	SafetyGovernorConfig safetyGovernor{};
	VmBridgeConfig vmBridge{};

	[[nodiscard]] static CvdAccessibilityMode parseCvdMode( std::string_view name, bool& ok ) noexcept {
		ok = true;
		if ( name == "none" ) {
			return CvdAccessibilityMode::None;
		}
		if ( name == "protanopia" ) {
			return CvdAccessibilityMode::Protanopia;
		}
		if ( name == "deuteranopia" ) {
			return CvdAccessibilityMode::Deuteranopia;
		}
		if ( name == "tritanopia" ) {
			return CvdAccessibilityMode::Tritanopia;
		}
		ok = false;
		return CvdAccessibilityMode::None;
	}

	[[nodiscard]] static engine::core::ConfigResult<UniversalAutomationDirectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		UniversalAutomationDirectorConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		// Note: capacities may exceed fixed POD snapshot limits for non-rollback sessions;
		// captureRollbackSnapshot()/exportPersistenceDelta() explicitly flag & report overflow
		// (never silently truncating) and restore/import reject truncated payloads.
		r.requireObject( "capacities", [&]( engine::core::ConfigReader& c ) {
			cfg.capacities.maxSpatialVolumes = c.requireUint( "max_spatial_volumes", 1u, 1024u );
			cfg.capacities.maxLandmarks = c.requireUint( "max_landmarks", 1u, 1024u );
			cfg.capacities.maxTrackMarkers = c.requireUint( "max_track_markers", 1u, 1024u );
			cfg.capacities.maxTriggerRules = c.requireUint( "max_trigger_rules", 1u, 1024u );
			cfg.capacities.maxActiveTriggerActions = c.requireUint( "max_active_trigger_actions", 1u, 512u );
			cfg.capacities.maxTimelineLanes = c.requireUint( "max_timeline_lanes", 1u, 1024u );
			cfg.capacities.maxKeyframesPerLane = c.requireUint( "max_keyframes_per_lane", 2u, 4096u );
			cfg.capacities.maxEffectRoutes = c.requireUint( "max_effect_routes", 1u, 1024u );
			cfg.capacities.maxSidechainDuckers = c.requireUint( "max_sidechain_duckers", 1u, 256u );
			cfg.capacities.maxGoalSeekers = c.requireUint( "max_goal_seekers", 1u, 128u );
			cfg.capacities.maxMasterCues = c.requireUint( "max_master_cues", 1u, 512u );
			cfg.capacities.maxMasterCueTargets = c.requireUint( "max_master_cue_targets", 1u, 8192u );
			cfg.capacities.maxActiveMasterCues = c.requireUint( "max_active_master_cues", 1u, 128u );
			cfg.capacities.maxHorizonDirectives = c.requireUint( "max_horizon_directives", 1u, 512u );
			cfg.capacities.maxBlendContributions = c.requireUint( "max_blend_contributions", 16u, 16384u );
			cfg.capacities.maxRemoteOverrides = c.requireUint( "max_remote_overrides", 1u, 512u );
			cfg.capacities.maxVmProposalsPerFrame = c.requireUint( "max_vm_proposals_per_frame", 1u, 512u );
			cfg.capacities.maxTakeFrames = c.requireUint( "max_take_frames", 1u, 36000u );
		} );

		r.requireObject( "temporal", [&]( engine::core::ConfigReader& t ) {
			cfg.temporal.defaultBpm = t.requireFloat( "default_bpm", 20.0f, 360.0f );
			cfg.temporal.defaultSampleRateHz = t.requireUint( "default_sample_rate_hz", 8000u, 384000u );
			cfg.temporal.defaultBeatsPerBar = t.requireUint( "default_beats_per_bar", 1u, 16u );
			cfg.temporal.defaultSubdivisionsPerBeat = t.requireUint( "default_subdivisions_per_beat", 1u, 16u );
			cfg.temporal.defaultWorldTimeOfDayHours =
				t.requireDouble( "default_world_time_of_day_hours", 0.0, 24.0 );
			cfg.temporal.defaultLookAheadHorizonSec =
				t.requireDouble( "default_look_ahead_horizon_sec", 0.05, 30.0 );
		} );

		r.requireObject( "pupillary_reflex", [&]( engine::core::ConfigReader& p ) {
			cfg.pupillaryReflex.enabled = p.requireBool( "enabled" );
			cfg.pupillaryReflex.minDiameterMm = p.requireFloat( "min_diameter_mm", 1.5f, 6.0f );
			cfg.pupillaryReflex.maxDiameterMm = p.requireFloat( "max_diameter_mm", 3.0f, 9.0f );
			cfg.pupillaryReflex.halfSaturationLux = p.requireFloat( "half_saturation_lux", 0.1f, 10000.0f );
			cfg.pupillaryReflex.hillExponent = p.requireFloat( "hill_exponent", 0.1f, 3.0f );
			cfg.pupillaryReflex.constrictTauSec = p.requireFloat( "constrict_tau_sec", 0.02f, 5.0f );
			cfg.pupillaryReflex.dilateTauSec = p.requireFloat( "dilate_tau_sec", 0.05f, 15.0f );
			if ( p.ok() && cfg.pupillaryReflex.minDiameterMm >= cfg.pupillaryReflex.maxDiameterMm ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "max_diameter_mm",
						"max_diameter_mm must exceed min_diameter_mm" );
			}
		} );

		r.requireObject( "blast_fanout", [&]( engine::core::ConfigReader& b ) {
			cfg.blastFanout.enabled = b.requireBool( "enabled" );
			cfg.blastFanout.overpressureThresholdPa =
				b.requireFloat( "overpressure_threshold_pa", 1.0f, 100000.0f );
			cfg.blastFanout.overpressureReferencePa =
				b.requireFloat( "overpressure_reference_pa", 10.0f, 500000.0f );
			cfg.blastFanout.cameraTraumaGain = b.requireFloat( "camera_trauma_gain", 0.0f, 5.0f );
			cfg.blastFanout.lightingPendulumGain = b.requireFloat( "lighting_pendulum_gain", 0.0f, 20.0f );
			cfg.blastFanout.gridBrownoutDrop = b.requireFloat( "grid_brownout_drop", 0.0f, 1.0f );
			cfg.blastFanout.emArcGain = b.requireFloat( "em_arc_gain", 0.0f, 2.0f );
			cfg.blastFanout.audioSplBoostDb = b.requireFloat( "audio_spl_boost_db", 0.0f, 80.0f );
			cfg.blastFanout.hapticRumbleGain = b.requireFloat( "haptic_rumble_gain", 0.0f, 2.0f );
			cfg.blastFanout.aiHearingMaskDb = b.requireFloat( "ai_hearing_mask_db", 0.0f, 90.0f );
			cfg.blastFanout.aiCrowdPanicGain = b.requireFloat( "ai_crowd_panic_gain", 0.0f, 2.0f );
			cfg.blastFanout.ragdollStumbleNs = b.requireFloat( "ragdoll_stumble_ns", 0.0f, 500.0f );
			if ( b.ok() &&
				 cfg.blastFanout.overpressureThresholdPa >= cfg.blastFanout.overpressureReferencePa ) {
				b.fail( engine::core::ConfigErrorCode::RangeViolation, "overpressure_reference_pa",
						"overpressure_reference_pa must exceed overpressure_threshold_pa" );
			}
		} );

		r.requireObject( "safety_governor", [&]( engine::core::ConfigReader& s ) {
			cfg.safetyGovernor.maxFlashesPerSec = s.requireFloat( "max_flashes_per_sec", 0.5f, 3.0f );
			cfg.safetyGovernor.flashLuminanceDeltaThreshold =
				s.requireFloat( "flash_luminance_delta_threshold", 0.02f, 0.5f );
			cfg.safetyGovernor.maxAudioPeakSplDb = s.requireFloat( "max_audio_peak_spl_db", 60.0f, 105.0f );
			cfg.safetyGovernor.reducedMotionDefault = s.requireBool( "reduced_motion_default" );
			cfg.safetyGovernor.reducedMotionMaxDutchRollDeg =
				s.requireFloat( "reduced_motion_max_dutch_roll_deg", 0.0f, 30.0f );
			cfg.safetyGovernor.reducedMotionMaxFovWarpDelta =
				s.requireFloat( "reduced_motion_max_fov_warp_delta", 0.0f, 0.5f );
			cfg.safetyGovernor.reducedMotionMaxTrauma01 =
				s.requireFloat( "reduced_motion_max_trauma_01", 0.0f, 1.0f );
			const std::string modeStr = s.requireString( "default_cvd_mode", false );
			cfg.safetyGovernor.defaultCvdStrength01 = s.requireFloat( "default_cvd_strength_01", 0.0f, 1.0f );
			if ( s.ok() ) {
				bool parsedOk = false;
				cfg.safetyGovernor.defaultCvdMode = parseCvdMode( modeStr, parsedOk );
				if ( !parsedOk ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cvd_mode",
							"default_cvd_mode must be one of none, protanopia, deuteranopia, tritanopia" );
				} else if ( cfg.safetyGovernor.defaultCvdMode == CvdAccessibilityMode::None &&
							cfg.safetyGovernor.defaultCvdStrength01 > 0.0f ) {
					s.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cvd_strength_01",
							"default_cvd_strength_01 must be 0.0 when default_cvd_mode is none" );
				}
			}
		} );

		r.requireObject( "vm_bridge", [&]( engine::core::ConfigReader& v ) {
			cfg.vmBridge.enabled = v.requireBool( "enabled" );
			cfg.vmBridge.gasBudgetPerFrame = v.requireUint( "gas_budget_per_frame", 1u, 1000000u );
			cfg.vmBridge.allowedCapabilityMask = v.requireUint( "allowed_capability_mask", 0u, 7u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<UniversalAutomationDirectorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<UniversalAutomationDirectorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const UniversalAutomationDirectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<UniversalAutomationDirectorConfig>(
			"Core/Automation/UniversalAutomationDirector" );
	}
};

// Pure Analytical Math & Wire Serialization Helpers
namespace detail {

[[nodiscard]] inline float pointToSegmentDistCm( Vec3f p, Vec3f a, Vec3f b ) noexcept {
	const Vec3f ab = vecSub( b, a );
	const Vec3f ap = vecSub( p, a );
	const float abLenSq = vecLenSq( ab );
	const float t = ( abLenSq > 1e-8f ) ? clamp01( vecDot( ap, ab ) / abLenSq ) : 0.0f;
	return vecDist( p, vecAdd( a, vecScale( ab, t ) ) );
}

[[nodiscard]] inline float evaluateSpatialVolumeSdfCm( const SpatialVolumeDesc& vol, Vec3f pointCm ) noexcept {
	switch ( vol.shape ) {
		case SpatialVolumeShape::Sphere:
			return vecDist( pointCm, vol.centerCm ) - std::max( vol.radiusCm, 0.01f );
		case SpatialVolumeShape::Box: {
			const Vec3f rel = vecSub( pointCm, vol.centerCm );
			const Vec3f local = quatInverseRotate( vol.rotation, rel );
			const float qx = std::abs( local.x ) - std::max( vol.halfExtentsOrEndCm.x, 0.01f );
			const float qy = std::abs( local.y ) - std::max( vol.halfExtentsOrEndCm.y, 0.01f );
			const float qz = std::abs( local.z ) - std::max( vol.halfExtentsOrEndCm.z, 0.01f );
			const float ox = std::max( qx, 0.0f );
			const float oy = std::max( qy, 0.0f );
			const float oz = std::max( qz, 0.0f );
			const float outside = std::sqrt( ox * ox + oy * oy + oz * oz );
			const float inside = std::min( std::max( qx, std::max( qy, qz ) ), 0.0f );
			return outside + inside;
		}
		case SpatialVolumeShape::Capsule: {
			const float segDist = pointToSegmentDistCm( pointCm, vol.centerCm, vol.halfExtentsOrEndCm );
			return segDist - std::max( vol.radiusCm, 0.01f );
		}
		case SpatialVolumeShape::SplineCorridor: {
			const uint32_t n = std::min( vol.corridorPointCount, kMaxCorridorControlPoints );
			if ( n == 0u ) {
				return 1e9f;
			}
			if ( n == 1u ) {
				return vecDist( pointCm, vol.corridorPointsCm[0] ) - std::max( vol.radiusCm, 0.01f );
			}
			float minDist = 1e9f;
			for ( uint32_t i = 0u; i + 1u < n; ++i ) {
				minDist = std::min( minDist, pointToSegmentDistCm( pointCm, vol.corridorPointsCm[i],
																   vol.corridorPointsCm[i + 1u] ) );
			}
			return minDist - std::max( vol.radiusCm, 0.01f );
		}
		case SpatialVolumeShape::AltitudeBand: {
			const float lo = std::min( vol.minAltitudeCm, vol.maxAltitudeCm );
			const float hi = std::max( vol.minAltitudeCm, vol.maxAltitudeCm );
			if ( pointCm.z < lo ) {
				return lo - pointCm.z;
			}
			if ( pointCm.z > hi ) {
				return pointCm.z - hi;
			}
			return -std::min( pointCm.z - lo, hi - pointCm.z );
		}
	}
	return 1e9f;
}

[[nodiscard]] inline float evaluateSpatialVolumeWeight( const SpatialVolumeDesc& vol, Vec3f cameraPosCm,
														Vec3f subjectPosCm ) noexcept {
	if ( vol.enabled == 0u ) {
		return 0.0f;
	}
	auto weightAt = [&]( Vec3f pt ) noexcept -> float {
		if ( !isFinite3( pt ) ) {
			return 0.0f;
		}
		const float sdf = evaluateSpatialVolumeSdfCm( vol, pt );
		if ( !std::isfinite( sdf ) ) {
			return 0.0f;
		}
		if ( sdf <= 0.0f ) {
			return 1.0f;
		}
		if ( vol.featherMarginCm <= 1e-5f || sdf >= vol.featherMarginCm ) {
			return 0.0f;
		}
		return 1.0f - smoothstep01( sdf / vol.featherMarginCm );
	};

	float raw = 0.0f;
	switch ( vol.probeKind ) {
		case SpatialProbeKind::Camera:
			raw = weightAt( cameraPosCm );
			break;
		case SpatialProbeKind::Subject:
			raw = weightAt( subjectPosCm );
			break;
		case SpatialProbeKind::MaxCameraOrSubject:
			raw = std::max( weightAt( cameraPosCm ), weightAt( subjectPosCm ) );
			break;
	}
	return clamp01( raw ) * clamp01( vol.layerWeight );
}

[[nodiscard]] inline float evaluateCueEase( CueEaseCurve curve, float t01 ) noexcept {
	const float t = clamp01( t01 );
	switch ( curve ) {
		case CueEaseCurve::Linear:
			return t;
		case CueEaseCurve::Smoothstep:
			return smoothstep01( t );
		case CueEaseCurve::CubicInOut:
			return ( t < 0.5f ) ? ( 4.0f * t * t * t )
								: ( 1.0f - 4.0f * ( 1.0f - t ) * ( 1.0f - t ) * ( 1.0f - t ) );
		case CueEaseCurve::Cie1931Perceptual: {
			// CIE 1931 lightness-to-luminance perceptual dimmer law.
			const float lStar = t * 100.0f;
			if ( lStar <= 8.0f ) {
				return lStar / 903.3f;
			}
			const float f = ( lStar + 16.0f ) / 116.0f;
			return clamp01( f * f * f );
		}
		case CueEaseCurve::Step:
			return ( t >= 1.0f ) ? 1.0f : 0.0f;
	}
	return t;
}

[[nodiscard]] inline float evaluateTransferCurve( const SignalConditionerDesc& desc, float rawInput ) noexcept {
	const float span = std::max( desc.inputMax - desc.inputMin, 1e-6f );
	const float u = clamp01( ( rawInput - desc.inputMin ) / span );
	float y = u;
	switch ( desc.transferCurve ) {
		case TransferCurveKind::Linear:
			y = u;
			break;
		case TransferCurveKind::Smoothstep:
			y = smoothstep01( u );
			break;
		case TransferCurveKind::Power:
			y = std::pow( u, std::max( desc.curveExponent, 1e-3f ) );
			break;
		case TransferCurveKind::Log:
			y = std::log1p( u * 9.0f ) / std::log( 10.0f );
			break;
		case TransferCurveKind::ThresholdKnee: {
			const float th = clamp01( desc.kneeThreshold );
			const float halfW = 0.5f * std::max( desc.kneeWidth, 1e-4f );
			const float denom = std::max( 1.0f - th, 1e-4f );
			if ( u <= th - halfW ) {
				y = 0.0f;
			} else if ( u >= th + halfW ) {
				y = clamp01( ( u - th ) / denom );
			} else {
				const float k = clamp01( ( u - ( th - halfW ) ) / ( 2.0f * halfW ) );
				const float targetAtKneeEnd = clamp01( halfW / denom );
				y = k * k * targetAtKneeEnd;
			}
			break;
		}
	}
	return lerpF( desc.outputMin, desc.outputMax, clamp01( y ) );
}

[[nodiscard]] inline float stepSignalConditioner( const SignalConditionerDesc& desc,
												  SignalConditionerState& state, float rawInput,
												  float dtSec ) noexcept {
	const float safeDt = std::isfinite( dtSec ) ? std::max( dtSec, 0.0f ) : 0.0f;
	float val = evaluateTransferCurve( desc, std::isfinite( rawInput ) ? rawInput : desc.inputMin );

	if ( desc.enableKalman != 0u ) {
		if ( state.initialized == 0u ) {
			state.kalmanX = val;
			state.kalmanP = 1.0f;
		} else {
			const float pPred = state.kalmanP + std::max( desc.kalmanProcessNoiseQ, 1e-6f );
			const float kGain = pPred / ( pPred + std::max( desc.kalmanMeasureNoiseR, 1e-6f ) );
			state.kalmanX = state.kalmanX + kGain * ( val - state.kalmanX );
			state.kalmanP = ( 1.0f - kGain ) * pPred;
		}
		val = state.kalmanX;
	}

	if ( desc.enableEnvelope != 0u ) {
		if ( state.initialized == 0u ) {
			state.envelopeValue = val;
		} else if ( safeDt > 0.0f ) {
			const float tau = ( val >= state.envelopeValue ) ? desc.attackTimeSec : desc.releaseTimeSec;
			const float alpha = ( tau <= 1e-5f ) ? 1.0f : ( 1.0f - std::exp( -safeDt / tau ) );
			state.envelopeValue += alpha * ( val - state.envelopeValue );
		}
		val = state.envelopeValue;
	}

	if ( desc.enableSpring != 0u ) {
		if ( state.initialized == 0u ) {
			state.springPos = val;
			state.springVel = 0.0f;
		} else if ( safeDt > 0.0f ) {
			// Exact analytical critically-damped 2nd-order spring (zeta = 1.0 -> zero overshoot).
			const float omega = std::max( desc.springOmegaRadPerSec, 0.1f );
			const float e = std::exp( -omega * safeDt );
			const float d0 = state.springPos - val;
			const float c2 = state.springVel + omega * d0;
			const float poly = d0 + c2 * safeDt;
			state.springPos = val + poly * e;
			state.springVel = ( c2 - omega * poly ) * e;
		}
		val = state.springPos;
	}

	if ( desc.enableSchmittGate != 0u ) {
		if ( state.schmittLatched == 0u && val >= desc.schmittRise ) {
			state.schmittLatched = 1u;
		} else if ( state.schmittLatched != 0u && val <= desc.schmittFall ) {
			state.schmittLatched = 0u;
		}
		val = ( state.schmittLatched != 0u ) ? desc.outputMax : desc.outputMin;
	}

	if ( desc.quantizeStep > 1e-6f ) {
		val = std::round( val / desc.quantizeStep ) * desc.quantizeStep;
	}

	state.initialized = 1u;
	return std::isfinite( val ) ? val : desc.outputMin;
}

[[nodiscard]] inline float evaluateOrganicNoise1D( double x, uint32_t seed ) noexcept {
	auto hashF = [seed]( int64_t i ) noexcept -> float {
		uint64_t h = static_cast<uint64_t>( i ) * 0x9E3779B97F4A7C15ull ^
					 ( static_cast<uint64_t>( seed ) * 0xBF58476D1CE4E5B9ull );
		h ^= h >> 30u;
		h *= 0xBF58476D1CE4E5B9ull;
		h ^= h >> 27u;
		h *= 0x94D049BB133111EBull;
		h ^= h >> 31u;
		return static_cast<float>( ( h & 0xFFFFFFull ) ) / static_cast<float>( 0x7FFFFFull ) - 1.0f;
	};
	const double fl = std::floor( x );
	const int64_t i0 = static_cast<int64_t>( fl );
	const float frac = smoothstep01( static_cast<float>( x - fl ) );
	return lerpF( hashF( i0 ), hashF( i0 + 1 ), frac );
}

[[nodiscard]] inline float evaluateLfo( const TimelineLaneDesc& lane, double shotTimeSec,
										double beatPositionTotal ) noexcept {
	if ( lane.lfoKind == LfoWaveKind::None || std::abs( lane.lfoAmplitude ) <= 1e-7f ) {
		return 0.0f;
	}
	const double driver = ( lane.lfoBeatSynced != 0u ) ? beatPositionTotal : shotTimeSec;
	const double cycles = driver * static_cast<double>( lane.lfoFreqHzOrCyclesPerBeat ) +
						  static_cast<double>( lane.lfoPhaseOffsetRad ) / ( 2.0 * kAutomationPi );
	const double phase = cycles - std::floor( cycles );
	float wave = 0.0f;
	switch ( lane.lfoKind ) {
		case LfoWaveKind::None:
			return 0.0f;
		case LfoWaveKind::Sine:
			wave = std::sin( static_cast<float>( phase ) * kAutomationTwoPiF );
			break;
		case LfoWaveKind::Triangle:
			wave = 1.0f - 4.0f * std::abs( static_cast<float>( phase ) - 0.5f );
			break;
		case LfoWaveKind::Saw:
			wave = 2.0f * static_cast<float>( phase ) - 1.0f;
			break;
		case LfoWaveKind::Square:
			wave = ( phase < 0.5 ) ? 1.0f : -1.0f;
			break;
		case LfoWaveKind::OrganicNoise:
			wave = evaluateOrganicNoise1D( cycles * 2.0, lane.lfoSeed );
			break;
	}
	return wave * lane.lfoAmplitude;
}

[[nodiscard]] inline float evaluateKeyframeCurve( std::span<const AutomationKeyframe> keys, double queryDomain,
												  CurveExtrapolationMode extrap ) noexcept {
	if ( keys.empty() ) {
		return 0.0f;
	}
	if ( keys.size() == 1u ) {
		return keys[0].value;
	}
	const double dMin = keys.front().domain;
	const double dMax = keys.back().domain;
	const double span = dMax - dMin;
	double x = queryDomain;
	if ( span > 1e-9 ) {
		if ( extrap == CurveExtrapolationMode::Loop ) {
			const double rel = std::fmod( x - dMin, span );
			x = dMin + ( ( rel < 0.0 ) ? ( rel + span ) : rel );
		} else if ( extrap == CurveExtrapolationMode::PingPong ) {
			const double period = 2.0 * span;
			double rel = std::fmod( x - dMin, period );
			if ( rel < 0.0 ) {
				rel += period;
			}
			x = ( rel <= span ) ? ( dMin + rel ) : ( dMax - ( rel - span ) );
		}
	}
	if ( x <= dMin ) {
		return keys.front().value;
	}
	if ( x >= dMax ) {
		return keys.back().value;
	}

	size_t segIdx = 0u;
	for ( size_t i = 0u; i + 1u < keys.size(); ++i ) {
		if ( x >= keys[i].domain && x <= keys[i + 1u].domain ) {
			segIdx = i;
			break;
		}
	}
	const AutomationKeyframe& k0 = keys[segIdx];
	const AutomationKeyframe& k1 = keys[segIdx + 1u];
	const double segLen = std::max( k1.domain - k0.domain, 1e-9 );
	const float u = clamp01( static_cast<float>( ( x - k0.domain ) / segLen ) );

	switch ( k0.interp ) {
		case CurveInterpMode::Step:
			return k0.value;
		case CurveInterpMode::Linear:
			return lerpF( k0.value, k1.value, u );
		case CurveInterpMode::CubicHermite: {
			const float u2 = u * u;
			const float u3 = u2 * u;
			const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
			const float h10 = u3 - 2.0f * u2 + u;
			const float h01 = -2.0f * u3 + 3.0f * u2;
			const float h11 = u3 - u2;
			const float s = static_cast<float>( segLen );
			return h00 * k0.value + h10 * k0.outTangent * s + h01 * k1.value + h11 * k1.inTangent * s;
		}
		case CurveInterpMode::CatmullRom: {
			const float p0 = ( segIdx > 0u ) ? keys[segIdx - 1u].value : k0.value;
			const float p1 = k0.value;
			const float p2 = k1.value;
			const float p3 = ( segIdx + 2u < keys.size() ) ? keys[segIdx + 2u].value : k1.value;
			const float u2 = u * u;
			const float u3 = u2 * u;
			return 0.5f * ( ( 2.0f * p1 ) + ( -p0 + p2 ) * u + ( 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 ) * u2 +
							( -p0 + 3.0f * p1 - 3.0f * p2 + p3 ) * u3 );
		}
		case CurveInterpMode::DiopterLinear: {
			const float d0 = 1.0f / std::max( k0.value, 0.05f );
			const float d1 = 1.0f / std::max( k1.value, 0.05f );
			return 1.0f / std::max( lerpF( d0, d1, u ), 1e-4f );
		}
		case CurveInterpMode::LogStops: {
			const float l0 = std::log2( std::max( k0.value, 1e-4f ) );
			const float l1 = std::log2( std::max( k1.value, 1e-4f ) );
			return std::exp2( lerpF( l0, l1, u ) );
		}
	}
	return lerpF( k0.value, k1.value, u );
}

[[nodiscard]] inline float
computePupillaryTargetMm( float cornealLux,
						  const UniversalAutomationDirectorConfig::PupillaryReflexConfig& cfg ) noexcept {
	const float safeLux = std::max( std::isfinite( cornealLux ) ? cornealLux : 0.0f, 0.0f );
	const float ratio = safeLux / std::max( cfg.halfSaturationLux, 1e-4f );
	const float hill = ( ratio > 0.0f ) ? std::pow( ratio, std::max( cfg.hillExponent, 0.05f ) ) : 0.0f;
	return clampF( cfg.minDiameterMm + ( cfg.maxDiameterMm - cfg.minDiameterMm ) / ( 1.0f + hill ),
				   cfg.minDiameterMm, cfg.maxDiameterMm );
}

[[nodiscard]] inline bool parseStackDouble( std::string_view token, double& out ) noexcept {
	if ( token.empty() || token.size() >= 63u ) {
		return false;
	}
	const char c0 = token[0];
	if ( c0 == ' ' || c0 == '\t' || c0 == '\r' || c0 == '\n' ) {
		return false;
	}
	std::array<char, 64> buf{};
	std::memcpy( buf.data(), token.data(), token.size() );
	buf[token.size()] = '\0';
	char* endPtr = nullptr;
#if defined( __APPLE__ )
	const double val = ::strtod_l( buf.data(), &endPtr, LC_C_LOCALE );
#else
	const double val = std::strtod( buf.data(), &endPtr );
#endif
	if ( endPtr != buf.data() + token.size() || !std::isfinite( val ) ) {
		return false;
	}
	out = val;
	return true;
}

[[nodiscard]] inline bool parseStackFloat( std::string_view token, float& out ) noexcept {
	double val = 0.0;
	if ( !parseStackDouble( token, val ) ) {
		return false;
	}
	const float narrowed = static_cast<float>( val );
	if ( !std::isfinite( narrowed ) ) {
		return false;
	}
	out = narrowed;
	return true;
}

[[nodiscard]] inline bool parseStackUint32( std::string_view token, uint32_t& out ) noexcept {
	if ( token.empty() ) {
		return false;
	}
	uint32_t val = 0u;
	const auto [ptr, ec] = std::from_chars( token.data(), token.data() + token.size(), val );
	if ( ec != std::errc{} || ptr != token.data() + token.size() ) {
		return false;
	}
	out = val;
	return true;
}

inline void writeLe16( uint8_t* dst, uint16_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
}

inline void writeLe32( uint8_t* dst, uint32_t v ) noexcept {
	dst[0] = static_cast<uint8_t>( v & 0xFFu );
	dst[1] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
	dst[2] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
	dst[3] = static_cast<uint8_t>( ( v >> 24u ) & 0xFFu );
}

inline void writeLe64( uint8_t* dst, uint64_t v ) noexcept {
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		dst[i] = static_cast<uint8_t>( ( v >> ( 8u * i ) ) & 0xFFull );
	}
}

[[nodiscard]] inline uint16_t readLe16( const uint8_t* src ) noexcept {
	return static_cast<uint16_t>( static_cast<uint32_t>( src[0] ) | ( static_cast<uint32_t>( src[1] ) << 8u ) );
}

[[nodiscard]] inline uint32_t readLe32( const uint8_t* src ) noexcept {
	return static_cast<uint32_t>( src[0] ) | ( static_cast<uint32_t>( src[1] ) << 8u ) |
		   ( static_cast<uint32_t>( src[2] ) << 16u ) | ( static_cast<uint32_t>( src[3] ) << 24u );
}

[[nodiscard]] inline uint64_t readLe64( const uint8_t* src ) noexcept {
	uint64_t v = 0ull;
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		v |= static_cast<uint64_t>( src[i] ) << ( 8u * i );
	}
	return v;
}

inline void writeLeFloat( uint8_t* dst, float v ) noexcept {
	const float c = ( v == 0.0f ) ? 0.0f : v;
	uint32_t bits = 0u;
	std::memcpy( &bits, &c, sizeof( bits ) );
	writeLe32( dst, bits );
}

inline void writeLeDouble( uint8_t* dst, double v ) noexcept {
	const double c = ( v == 0.0 ) ? 0.0 : v;
	uint64_t bits = 0ull;
	std::memcpy( &bits, &c, sizeof( bits ) );
	writeLe64( dst, bits );
}

[[nodiscard]] inline float readLeFloat( const uint8_t* src ) noexcept {
	const uint32_t bits = readLe32( src );
	float v = 0.0f;
	std::memcpy( &v, &bits, sizeof( v ) );
	return v;
}

[[nodiscard]] inline double readLeDouble( const uint8_t* src ) noexcept {
	const uint64_t bits = readLe64( src );
	double v = 0.0;
	std::memcpy( &v, &bits, sizeof( v ) );
	return v;
}

} // namespace detail

inline constexpr size_t kPersistenceDeltaWireBytes = 624u;
inline constexpr size_t kMaxPersistenceOneShotBits = 256u;

// Explicit overflow/truncation flag bits stored in AutomationRollbackSnapshot::flags
// and AutomationPersistenceDelta::flags (covered by FNV-1a checksum & wire format).
inline constexpr uint16_t kRollbackFlagTruncatedVolumes = 1u << 0u;
inline constexpr uint16_t kRollbackFlagTruncatedMarkers = 1u << 1u;
inline constexpr uint16_t kRollbackFlagTruncatedTriggers = 1u << 2u;
inline constexpr uint16_t kRollbackFlagTruncatedActiveActions = 1u << 3u;
inline constexpr uint16_t kRollbackFlagTruncatedEffectRoutes = 1u << 4u;
inline constexpr uint16_t kRollbackFlagTruncatedDuckers = 1u << 5u;
inline constexpr uint16_t kRollbackFlagTruncatedGoalSeekers = 1u << 6u;
inline constexpr uint16_t kRollbackFlagTruncatedActiveCues = 1u << 7u;
inline constexpr uint16_t kRollbackFlagTruncatedRemoteOverrides = 1u << 8u;
inline constexpr uint16_t kRollbackFlagAnyTruncatedMask = 0x01FFu;

inline constexpr uint16_t kPersistenceFlagTruncatedTriggers = 1u << 0u;
inline constexpr uint16_t kPersistenceFlagTruncatedMarkers = 1u << 1u;
inline constexpr uint16_t kPersistenceFlagAnyTruncatedMask = 0x0003u;

// UniversalAutomationDirector — Unified 12-Domain 4-Pillar Show-Control Fabric
class UniversalAutomationDirector {
public:
	using Domain1SinkFn = void ( * )( void* ctx, const Domain1ChoreographyOutput& ) noexcept;
	using Domain2SinkFn = void ( * )( void* ctx, const Domain2VirtualProductionOpticsOutput& ) noexcept;
	using Domain3SinkFn = void ( * )( void* ctx, const Domain3WaveOpticsGiSkyOutput& ) noexcept;
	using Domain4SinkFn = void ( * )( void* ctx, const Domain4StreamingLodPacerOutput& ) noexcept;
	using Domain5SinkFn = void ( * )( void* ctx, const Domain5AiSensesMindOutput& ) noexcept;
	using Domain6SinkFn = void ( * )( void* ctx, const Domain6BiomechanicsPhysiologyOutput& ) noexcept;
	using Domain7SinkFn = void ( * )( void* ctx, const Domain7CombatHitStopOutput& ) noexcept;
	using Domain8SinkFn = void ( * )( void* ctx, const Domain8WorldContinuumEmOutput& ) noexcept;
	using Domain9SinkFn = void ( * )( void* ctx, const Domain9AcousticsMusicOutput& ) noexcept;
	using Domain10SinkFn = void ( * )( void* ctx, const Domain10MaterialsSensorOutput& ) noexcept;
	using Domain11SinkFn = void ( * )( void* ctx, const Domain11GameplaySafetyOutput& ) noexcept;
	using Domain12SinkFn = void ( * )( void* ctx, const Domain12SyncControlOutput& ) noexcept;

private:
	struct ParamContribution {
		AutomationParamId param = AutomationParamId::CameraExposureBiasEv;
		BlendMode mode = BlendMode::Override;
		uint8_t pad = 0u;
		int32_t priority = 0;
		uint32_t orderKey = 0u;
		float weight = 1.0f;
		float value = 0.0f;
	};

	struct LaneStorage {
		TimelineLaneDesc desc{};
		uint32_t keyOffset = 0u;
		uint32_t keyCount = 0u;
	};

	UniversalAutomationDirectorConfig config_{};
	bool initialized_ = false;
	bool enabled_ = false;

	// Pre-allocated zero-steady-state-alloc working arenas (strictly 0 B when disabled).
	std::vector<SpatialVolumeDesc> volumes_{};
	std::vector<uint8_t> volumePrevActive_{};
	std::vector<LandmarkDesc> landmarks_{};
	std::vector<TrackMarkerDesc> trackMarkers_{};
	std::vector<uint8_t> markerPrevCrossed_{};
	std::vector<uint8_t> markerOneShotFired_{};
	std::vector<TriggerRuleDesc> triggerRules_{};
	std::vector<uint8_t> triggerOneShotFired_{};
	std::vector<uint8_t> triggerSchmittLatched_{};
	std::vector<float> triggerCooldownRemaining_{};
	std::vector<ActiveTriggerActionState> activeTriggerActions_{};
	std::vector<AutomationEventPacket> pendingEvents_{};
	std::vector<LaneStorage> lanes_{};
	std::vector<AutomationKeyframe> laneKeyframes_{};
	std::vector<EffectRouteDesc> effectRoutes_{};
	std::vector<SignalConditionerState> effectRouteStates_{};
	std::vector<SidechainDuckerDesc> sidechainDuckers_{};
	std::vector<float> duckerEnvelopes_{};
	std::vector<GoalSeekerDesc> goalSeekers_{};
	std::vector<GoalSeekerRuntimeState> goalSeekerStates_{};
	std::vector<MasterCueDesc> masterCues_{};
	std::vector<MasterCueChannelTarget> masterCueTargets_{};
	std::vector<ActiveMasterCueState> activeMasterCues_{};
	std::vector<PredictivePrefetchDirective> horizonDirectives_{};
	std::vector<ParamContribution> contributions_{};
	std::vector<RemoteParamOverride> remoteOverrides_{};
	std::vector<RemoteShowControlCommand> remoteCommandQueue_{};
	std::vector<VmSignalProposal> vmProposals_{};
	std::vector<AutomationTakeFrame> takeFrames_{};

	// Deterministic simulation state
	uint32_t frameIndex_ = 0u;
	double totalSimTimeSec_ = 0.0;
	double prevTrackArcLengthCm_ = 0.0;
	double prevNormalizedTrackU_ = 0.0;
	double prevShotTimeSec_ = 0.0;
	bool hasPrevTrackSample_ = false;
	bool hasSteppedShotOnce_ = false;
	bool scrubbedShotTimeThisFrame_ = false;
	bool shotWrappedForwardThisFrame_ = false;
	bool shotWrappedReverseThisFrame_ = false;
	TemporalMultiClockState clocks_{};
	float pupilDiameterMm_ = 4.2f;
	float hitStopRemainingMs_ = 0.0f;
	double accumulatedDecaySec_ = 0.0;
	float lastWetness01_ = 0.0f;
	float lastOceanBeaufort_ = 2.0f;
	float lastPowerGridVoltage01_ = 1.0f;
	uint32_t vmGasConsumedFrame_ = 0u;
	uint32_t lastFiredCueId_ = 0u;
	int64_t lastFiredCueSampleDrift_ = 0;
	uint64_t lastStateChecksum_ = 0ull;
	bool cutFlushThisFrame_ = false;
	bool takeRecordingActive_ = false;
	uint32_t activeAttentionActorId_ = 0u;
	Vec3f activeAttentionPosCm_{ 0.0f, 0.0f, 150.0f };
	Vec3f lastBlastImpulseDir_{ 1.0f, 0.0f, 0.0f };
	float lastAbMaxDelta_ = 0.0f;

	// Persistent blackboard & A/B profile
	std::array<PersistenceBlackboardEntry, kMaxPersistenceBlackboardEntries> blackboard_{};
	uint32_t blackboardCount_ = 0u;
	AbAutomationProfileSpec abProfile_{};

	// Non-bypassable safety governor profile + runtime state + telemetry
	bool userReducedMotionFloor_ = false;
	bool remoteReducedMotionRequested_ = false;
	SafetyGovernorProfile safetyProfile_{};
	SafetyFlashRuntimeState safetyState_{};
	SafetyGovernorTelemetry safetyTelemetry_{};

	// Resolved flat parameters + 12 opt-in typed domain port outputs & sinks
	std::array<float, kAutomationParamCount> resolvedParams_ = makeDefaultAutomationParams();
	uint16_t boundDomainMask_ = 0u;
	Domain1ChoreographyOutput domain1Out_{};
	Domain2VirtualProductionOpticsOutput domain2Out_{};
	Domain3WaveOpticsGiSkyOutput domain3Out_{};
	Domain4StreamingLodPacerOutput domain4Out_{};
	Domain5AiSensesMindOutput domain5Out_{};
	Domain6BiomechanicsPhysiologyOutput domain6Out_{};
	Domain7CombatHitStopOutput domain7Out_{};
	Domain8WorldContinuumEmOutput domain8Out_{};
	Domain9AcousticsMusicOutput domain9Out_{};
	Domain10MaterialsSensorOutput domain10Out_{};
	Domain11GameplaySafetyOutput domain11Out_{};
	Domain12SyncControlOutput domain12Out_{};

	Domain1SinkFn domain1Sink_ = nullptr;
	void* domain1Ctx_ = nullptr;
	Domain2SinkFn domain2Sink_ = nullptr;
	void* domain2Ctx_ = nullptr;
	Domain3SinkFn domain3Sink_ = nullptr;
	void* domain3Ctx_ = nullptr;
	Domain4SinkFn domain4Sink_ = nullptr;
	void* domain4Ctx_ = nullptr;
	Domain5SinkFn domain5Sink_ = nullptr;
	void* domain5Ctx_ = nullptr;
	Domain6SinkFn domain6Sink_ = nullptr;
	void* domain6Ctx_ = nullptr;
	Domain7SinkFn domain7Sink_ = nullptr;
	void* domain7Ctx_ = nullptr;
	Domain8SinkFn domain8Sink_ = nullptr;
	void* domain8Ctx_ = nullptr;
	Domain9SinkFn domain9Sink_ = nullptr;
	void* domain9Ctx_ = nullptr;
	Domain10SinkFn domain10Sink_ = nullptr;
	void* domain10Ctx_ = nullptr;
	Domain11SinkFn domain11Sink_ = nullptr;
	void* domain11Ctx_ = nullptr;
	Domain12SinkFn domain12Sink_ = nullptr;
	void* domain12Ctx_ = nullptr;

	template <class T> static void releaseVector( std::vector<T>& v ) noexcept { std::vector<T>{}.swap( v ); }

	template <class T> [[nodiscard]] static size_t vectorAllocBytes( const std::vector<T>& v ) noexcept {
		return v.capacity() * sizeof( T );
	}

	void pushContribution( AutomationParamId param, BlendMode mode, int32_t priority, uint32_t orderKey,
						   float weight, float value ) noexcept {
		if ( !std::isfinite( weight ) || !std::isfinite( value ) || weight <= 1e-6f ) {
			return;
		}
		if ( contributions_.size() >= config_.capacities.maxBlendContributions ) {
			return;
		}
		contributions_.push_back( ParamContribution{ param, mode, 0u, priority, orderKey, weight, value } );
	}

	[[nodiscard]] static float blendScalarPhysical( AutomationParamId param, float baseVal, float targetVal,
													float weight01 ) noexcept {
		const float w = clamp01( weight01 );
		const AutomationParamTraits tr = automationParamTraits( param );
		if ( tr.blendInDiopters ) {
			const float d0 = 1.0f / std::max( baseVal, 0.05f );
			const float d1 = 1.0f / std::max( targetVal, 0.05f );
			return 1.0f / std::max( lerpF( d0, d1, w ), 1e-4f );
		}
		if ( tr.blendInLogStops ) {
			const float l0 = std::log2( std::max( baseVal, 1e-4f ) );
			const float l1 = std::log2( std::max( targetVal, 1e-4f ) );
			return std::exp2( lerpF( l0, l1, w ) );
		}
		return lerpF( baseVal, targetVal, w );
	}

	void resolveBlendStack() noexcept {
		resolvedParams_ = makeDefaultAutomationParams();
		if ( contributions_.empty() ) {
			return;
		}
		// Introsort (std::sort) is strictly O(N log N) with 0 heap allocations.
		std::sort( contributions_.begin(), contributions_.end(),
				   []( const ParamContribution& a, const ParamContribution& b ) noexcept {
					   if ( a.param != b.param ) {
						   return static_cast<uint16_t>( a.param ) < static_cast<uint16_t>( b.param );
					   }
					   if ( a.priority != b.priority ) {
						   return a.priority < b.priority;
					   }
					   return a.orderKey < b.orderKey;
				   } );

		size_t i = 0u;
		const size_t n = contributions_.size();
		while ( i < n ) {
			const AutomationParamId pid = contributions_[i].param;
			const size_t pIdx = static_cast<size_t>( pid );
			if ( pIdx >= kAutomationParamCount ) {
				++i;
				continue;
			}
			const AutomationParamTraits tr = automationParamTraits( pid );
			float cur = resolvedParams_[pIdx];

			while ( i < n && contributions_[i].param == pid ) {
				if ( contributions_[i].mode == BlendMode::PriorityWeighted ) {
					float weightedNum = 0.0f;
					float weightedDen = 0.0f;
					float sumWeight = 0.0f;
					while ( i < n && contributions_[i].param == pid &&
							contributions_[i].mode == BlendMode::PriorityWeighted ) {
						const ParamContribution& c = contributions_[i];
						const float w = clamp01( c.weight );
						const float pScale = 1.0f + std::max( static_cast<float>( c.priority ), 0.0f ) * 0.01f;
						const float eff = w * pScale;
						weightedNum += c.value * eff;
						weightedDen += eff;
						sumWeight += w;
						++i;
					}
					if ( weightedDen > 1e-6f ) {
						cur = blendScalarPhysical( pid, cur, weightedNum / weightedDen, clamp01( sumWeight ) );
					}
					continue;
				}

				const ParamContribution& c = contributions_[i++];
				switch ( c.mode ) {
					case BlendMode::Override:
						cur = blendScalarPhysical( pid, cur, c.value, c.weight );
						break;
					case BlendMode::Additive:
						cur += c.value * clamp01( c.weight );
						break;
					case BlendMode::Multiply:
						cur *= lerpF( 1.0f, c.value, clamp01( c.weight ) );
						break;
					case BlendMode::Min:
						cur = lerpF( cur, std::min( cur, c.value ), clamp01( c.weight ) );
						break;
					case BlendMode::Max:
						cur = lerpF( cur, std::max( cur, c.value ), clamp01( c.weight ) );
						break;
					case BlendMode::PriorityWeighted:
						break;
				}
			}

			resolvedParams_[pIdx] =
				std::isnan( cur ) ? tr.defaultValue : clampF( cur, tr.minValue, tr.maxValue );
		}
	}

	void enqueueInternalEvent( TriggerEventKind kind, uint32_t eventId, float payload = 1.0f ) noexcept {
		if ( pendingEvents_.size() < pendingEvents_.capacity() ) {
			pendingEvents_.push_back( AutomationEventPacket{ kind, {}, eventId, 0u, payload } );
		}
	}

	[[nodiscard]] uint32_t findMasterCueIndex( uint32_t cueId ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( masterCues_.size() ); ++i ) {
			if ( masterCues_[i].cueId == cueId && masterCues_[i].enabled != 0u ) {
				return i;
			}
		}
		return kInvalidAutomationHandle;
	}

	bool armOrFireMasterCueByIndex( uint32_t cueIdx ) noexcept {
		if ( cueIdx >= static_cast<uint32_t>( masterCues_.size() ) ) {
			return false;
		}
		const MasterCueDesc& desc = masterCues_[cueIdx];
		// Reuse existing slot for same cueId or claim inactive slot.
		ActiveMasterCueState* slot = nullptr;
		for ( auto& ac : activeMasterCues_ ) {
			if ( ac.cueIndex == cueIdx ) {
				slot = &ac;
				break;
			}
		}
		if ( !slot ) {
			for ( auto& ac : activeMasterCues_ ) {
				if ( ac.active == 0u && ac.armedWaitingForGrid == 0u ) {
					slot = &ac;
					break;
				}
			}
		}
		if ( !slot && activeMasterCues_.size() < config_.capacities.maxActiveMasterCues ) {
			activeMasterCues_.push_back( ActiveMasterCueState{} );
			slot = &activeMasterCues_.back();
		}
		if ( !slot ) {
			return false;
		}

		*slot = ActiveMasterCueState{};
		slot->cueIndex = cueIdx;

		if ( desc.quantizeGrid == QuantizeGrid::Immediate ) {
			slot->scheduledFireSample = clocks_.musical.samplePosition;
			slot->actualFireSample = clocks_.musical.samplePosition;
			slot->fireDriftSamples = 0;
			slot->elapsedSinceFireSec = 0.0;
			slot->armedWaitingForGrid = 0u;
			slot->active = 1u;
			lastFiredCueId_ = desc.cueId;
			lastFiredCueSampleDrift_ = 0;
			enqueueInternalEvent( TriggerEventKind::OnMasterCue, desc.cueId, 1.0f );
			if ( desc.isHardCut != 0u ) {
				cutFlushThisFrame_ = true;
				slot->cutFlushEmitted = 1u;
			}
		} else {
			uint64_t targetSample = clocks_.musical.samplePosition;
			if ( desc.quantizeGrid == QuantizeGrid::NextSubdivision ) {
				targetSample = clocks_.musical.nextSubdivisionSample;
			} else if ( desc.quantizeGrid == QuantizeGrid::NextBeat ) {
				targetSample = clocks_.musical.nextBeatSample;
			} else if ( desc.quantizeGrid == QuantizeGrid::NextBar ) {
				targetSample = clocks_.musical.nextBarSample;
			}
			slot->scheduledFireSample = targetSample;
			slot->armedWaitingForGrid = 1u;
			slot->active = 0u;
		}
		return true;
	}

	void fireTriggerRule( uint32_t ruleIdx ) noexcept {
		const TriggerRuleDesc& rule = triggerRules_[ruleIdx];
		if ( rule.enabled == 0u ) {
			return;
		}
		if ( rule.oneShot != 0u && triggerOneShotFired_[ruleIdx] != 0u ) {
			return;
		}
		if ( triggerCooldownRemaining_[ruleIdx] > 1e-5f ) {
			return;
		}

		if ( rule.actionType == TriggerActionType::FireMasterCue ) {
			const uint32_t cueIdx = findMasterCueIndex( rule.targetCueOrEventId );
			if ( cueIdx != kInvalidAutomationHandle ) {
				armOrFireMasterCueByIndex( cueIdx );
			}
		} else if ( rule.actionType == TriggerActionType::EmitNamedEvent ) {
			enqueueInternalEvent( TriggerEventKind::OnNamedEvent, rule.targetCueOrEventId, rule.targetValue );
		} else if ( rule.actionType == TriggerActionType::TriggerHitStopMs ) {
			hitStopRemainingMs_ =
				std::max( hitStopRemainingMs_, clampF( rule.hitStopDurationMs, 0.0f, 500.0f ) );
		} else if ( rule.actionType == TriggerActionType::TriggerTemporalFlush ) {
			cutFlushThisFrame_ = true;
		} else if ( rule.actionType == TriggerActionType::ParamEnvelope ) {
			const float totalDur = std::max( rule.attackSec, 0.0f ) + std::max( rule.holdSec, 0.0f ) +
								   std::max( rule.releaseSec, 0.0f );
			uint32_t activeMatch = kInvalidAutomationHandle;
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( activeTriggerActions_.size() ); ++i ) {
				if ( activeTriggerActions_[i].active != 0u && activeTriggerActions_[i].ruleIndex == ruleIdx ) {
					activeMatch = i;
					break;
				}
			}

			if ( activeMatch != kInvalidAutomationHandle ) {
				switch ( rule.conflictPolicy ) {
					case TriggerConflictPolicy::IgnoreIfActive:
						return;
					case TriggerConflictPolicy::Interrupt:
						activeTriggerActions_[activeMatch].elapsedSec = 0.0f;
						activeTriggerActions_[activeMatch].totalDurationSec = std::max( totalDur, 1e-4f );
						activeTriggerActions_[activeMatch].queued = 0u;
						break;
					case TriggerConflictPolicy::Queue:
						activeTriggerActions_[activeMatch].queued = 1u;
						break;
					case TriggerConflictPolicy::BlendAdditive: {
						ActiveTriggerActionState* freeSlot = nullptr;
						for ( auto& a : activeTriggerActions_ ) {
							if ( a.active == 0u ) {
								freeSlot = &a;
								break;
							}
						}
						if ( !freeSlot &&
							 activeTriggerActions_.size() < config_.capacities.maxActiveTriggerActions ) {
							activeTriggerActions_.push_back( ActiveTriggerActionState{} );
							freeSlot = &activeTriggerActions_.back();
						}
						if ( freeSlot ) {
							*freeSlot = ActiveTriggerActionState{ ruleIdx, 0.0f, std::max( totalDur, 1e-4f ),
																  1u,	   0u,	 {} };
						}
						break;
					}
				}
			} else {
				ActiveTriggerActionState* freeSlot = nullptr;
				for ( auto& a : activeTriggerActions_ ) {
					if ( a.active == 0u ) {
						freeSlot = &a;
						break;
					}
				}
				if ( !freeSlot && activeTriggerActions_.size() < config_.capacities.maxActiveTriggerActions ) {
					activeTriggerActions_.push_back( ActiveTriggerActionState{} );
					freeSlot = &activeTriggerActions_.back();
				}
				if ( freeSlot ) {
					*freeSlot =
						ActiveTriggerActionState{ ruleIdx, 0.0f, std::max( totalDur, 1e-4f ), 1u, 0u, {} };
				}
			}
		}

		if ( rule.oneShot != 0u ) {
			triggerOneShotFired_[ruleIdx] = 1u;
		}
		if ( rule.cooldownSec > 0.0f ) {
			triggerCooldownRemaining_[ruleIdx] = rule.cooldownSec;
		}
	}

	void applyRemoteCommandInternal( const RemoteShowControlCommand& cmd ) noexcept {
		switch ( cmd.kind ) {
			case RemoteCommandKind::None:
				break;
			case RemoteCommandKind::SetParamOverride: {
				if ( static_cast<size_t>( cmd.param ) >= kAutomationParamCount || !std::isfinite( cmd.value ) ||
					 !isValidBlendMode( cmd.blendMode ) ) {
					return;
				}
				for ( auto& ov : remoteOverrides_ ) {
					if ( ov.active != 0u && ov.param == cmd.param ) {
						ov.value = cmd.value;
						ov.blendMode = cmd.blendMode;
						ov.priority = cmd.priority;
						return;
					}
				}
				for ( auto& ov : remoteOverrides_ ) {
					if ( ov.active == 0u ) {
						ov = RemoteParamOverride{ cmd.param, cmd.blendMode, 1u, cmd.priority, cmd.value };
						return;
					}
				}
				if ( remoteOverrides_.size() < config_.capacities.maxRemoteOverrides ) {
					remoteOverrides_.push_back(
						RemoteParamOverride{ cmd.param, cmd.blendMode, 1u, cmd.priority, cmd.value } );
				}
				break;
			}
			case RemoteCommandKind::ClearParamOverride:
				for ( auto& ov : remoteOverrides_ ) {
					if ( ov.active != 0u && ov.param == cmd.param ) {
						ov.active = 0u;
					}
				}
				break;
			case RemoteCommandKind::ClearAllOverrides:
				for ( auto& ov : remoteOverrides_ ) {
					ov.active = 0u;
				}
				break;
			case RemoteCommandKind::FireMasterCue: {
				const uint32_t idx = findMasterCueIndex( cmd.targetId );
				if ( idx != kInvalidAutomationHandle ) {
					armOrFireMasterCueByIndex( idx );
				}
				break;
			}
			case RemoteCommandKind::InterruptMasterCue:
				interruptMasterCue( cmd.targetId );
				break;
			case RemoteCommandKind::SetTimeScale:
				if ( std::isfinite( cmd.value ) ) {
					clocks_.shotTimeScale = clampF( cmd.value, 0.0f, 16.0f );
				}
				break;
			case RemoteCommandKind::ScrubShotTime:
				if ( std::isfinite( cmd.timeSec ) ) {
					clocks_.shotTimelineSec = std::max( cmd.timeSec, 0.0 );
					prevShotTimeSec_ = clocks_.shotTimelineSec;
					scrubbedShotTimeThisFrame_ = true;
				}
				break;
			case RemoteCommandKind::SetSafetyReducedMotion:
				if ( std::isfinite( cmd.value ) ) {
					remoteReducedMotionRequested_ = ( cmd.value >= 0.5f );
					safetyProfile_.reducedMotionEnabled =
						( userReducedMotionFloor_ || remoteReducedMotionRequested_ ) ? 1u : 0u;
				}
				break;
			case RemoteCommandKind::SetAbProfileBlend:
				if ( std::isfinite( cmd.value ) ) {
					abProfile_.blend01 = clamp01( cmd.value );
				}
				break;
		}
	}

	[[nodiscard]] static constexpr bool isValidBlendMode( BlendMode mode ) noexcept {
		return static_cast<uint8_t>( mode ) <= static_cast<uint8_t>( BlendMode::PriorityWeighted );
	}

	[[nodiscard]] static constexpr bool isVmBlockedEngineControlParam( AutomationParamId param ) noexcept {
		switch ( param ) {
			case AutomationParamId::TemporalHistoryResetFlag:
			case AutomationParamId::FramePacerTargetFps:
			case AutomationParamId::DynamicResScale:
			case AutomationParamId::HitStopRemainingMs:
			case AutomationParamId::TakeCaptureActive01:
				return true;
			default:
				return false;
		}
	}

	[[nodiscard]] float computeCompositeLuminance01() const noexcept {
		const AutomationParamTraits expTr = automationParamTraits( AutomationParamId::CameraExposureBiasEv );
		const AutomationParamTraits isoTr = automationParamTraits( AutomationParamId::CinemaDualIsoGainEv );
		const float expBias =
			clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::CameraExposureBiasEv )],
					expTr.minValue, expTr.maxValue );
		const float isoGain =
			clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::CinemaDualIsoGainEv )],
					isoTr.minValue, isoTr.maxValue );
		const float expScale = std::exp2( expBias + isoGain );
		const float k = clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::LightingKeyDimmer01 )],
								0.0f, 4.0f );
		const float f = clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::LightingFillDimmer01 )],
								0.0f, 4.0f );
		const float w = clampF(
			resolvedParams_[static_cast<size_t>( AutomationParamId::LedWallBrightnessScale )], 0.0f, 4.0f );
		const float r = clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::LightingRimDimmer01 )],
								0.0f, 6.0f );
		const float c = clampF( resolvedParams_[static_cast<size_t>( AutomationParamId::LedCeilingSoftbox01 )],
								0.0f, 2.0f );
		const float b = clampF(
			resolvedParams_[static_cast<size_t>( AutomationParamId::VolumetricBeamIntensity01 )], 0.0f, 2.0f );
		const float energy =
			( 0.65f * k + 0.20f * f + 0.15f * w + 0.08f * r + 0.08f * c + 0.08f * b ) * expScale;
		return energy / ( 1.0f + energy );
	}

	void applyFinalSafetyGovernor() noexcept {
		safetyTelemetry_ = SafetyGovernorTelemetry{};
		const float maxFlashes = clampF( safetyProfile_.maxFlashesPerSec, 0.5f, 3.0f );
		const double flashWindowSec = ( maxFlashes < 1.0f ) ? ( 1.0 / static_cast<double>( maxFlashes ) ) : 1.0;
		const uint32_t maxFlashesInt =
			( maxFlashes < 1.0f )
				? 1u
				: std::max<uint32_t>( 1u, static_cast<uint32_t>( std::floor( maxFlashes + 1e-6f ) ) );
		const float lumThresh = clampF( safetyProfile_.flashLuminanceDeltaThreshold, 0.02f, 0.5f );

		// 1. Direct strobe-rate ceiling (ITU-R BT.1702 / WCAG 2.3.1 <= 3.0 Hz).
		float& strobeHz = resolvedParams_[static_cast<size_t>( AutomationParamId::LightingStrobeRateHz )];
		if ( strobeHz > maxFlashes ) {
			strobeHz = maxFlashes;
			safetyTelemetry_.strobeRateClamped = 1u;
		}

		// 2. Rolling photosensitive flash-pair limiter over full emitted luminance & exposure.
		uint32_t flashesInWindow = 0u;
		const double windowStart = totalSimTimeSec_ - flashWindowSec;
		const uint32_t safeRingCount = std::min( safetyState_.ringCount, kMaxSafetyFlashTimestamps );
		const uint32_t safeRingHead = safetyState_.ringHead % kMaxSafetyFlashTimestamps;
		for ( uint32_t i = 0u; i < safeRingCount; ++i ) {
			const uint32_t idx =
				( safeRingHead + kMaxSafetyFlashTimestamps - 1u - i ) % kMaxSafetyFlashTimestamps;
			if ( safetyState_.flashTimestampsSec[idx] >= windowStart - 1e-5 ) {
				++flashesInWindow;
			}
		}

		const float rawLum01 = computeCompositeLuminance01();
		if ( safetyState_.initialized == 0u ) {
			safetyState_.prevCompositeLum01 = rawLum01;
			safetyState_.lastSafeLum01 = rawLum01;
			safetyState_.prevDeltaSign = 0;
			safetyState_.initialized = 1u;
		} else {
			const float deltaFromAnchor = rawLum01 - safetyState_.prevCompositeLum01;
			if ( flashesInWindow >= maxFlashesInt ) {
				// Hard lock output strictly within +/- 0.45 * threshold of anchor so NO flash pair >= threshold
				// can occur.
				const float safeBand = 0.45f * lumThresh;
				const float safeLum01 =
					clampF( rawLum01, clampF( safetyState_.prevCompositeLum01 - safeBand, 1e-4f, 0.9995f ),
							clampF( safetyState_.prevCompositeLum01 + safeBand, 1e-4f, 0.9995f ) );
				if ( std::abs( rawLum01 - safeLum01 ) > 1e-4f ) {
					if ( std::abs( deltaFromAnchor ) >= lumThresh ) {
						++safetyState_.flashesSuppressedTotal;
					}
					safetyTelemetry_.luminanceTransitionClamped = 1u;

					float& expBias =
						resolvedParams_[static_cast<size_t>( AutomationParamId::CameraExposureBiasEv )];
					float& isoGain =
						resolvedParams_[static_cast<size_t>( AutomationParamId::CinemaDualIsoGainEv )];
					float& k = resolvedParams_[static_cast<size_t>( AutomationParamId::LightingKeyDimmer01 )];
					float& f = resolvedParams_[static_cast<size_t>( AutomationParamId::LightingFillDimmer01 )];
					float& w =
						resolvedParams_[static_cast<size_t>( AutomationParamId::LedWallBrightnessScale )];
					float& r = resolvedParams_[static_cast<size_t>( AutomationParamId::LightingRimDimmer01 )];
					float& c = resolvedParams_[static_cast<size_t>( AutomationParamId::LedCeilingSoftbox01 )];
					float& b =
						resolvedParams_[static_cast<size_t>( AutomationParamId::VolumetricBeamIntensity01 )];

					const AutomationParamTraits expTr =
						automationParamTraits( AutomationParamId::CameraExposureBiasEv );
					const AutomationParamTraits isoTr =
						automationParamTraits( AutomationParamId::CinemaDualIsoGainEv );
					const AutomationParamTraits kTr =
						automationParamTraits( AutomationParamId::LightingKeyDimmer01 );
					const AutomationParamTraits fTr =
						automationParamTraits( AutomationParamId::LightingFillDimmer01 );
					const AutomationParamTraits wTr =
						automationParamTraits( AutomationParamId::LedWallBrightnessScale );
					const AutomationParamTraits rTr =
						automationParamTraits( AutomationParamId::LightingRimDimmer01 );
					const AutomationParamTraits cTr =
						automationParamTraits( AutomationParamId::LedCeilingSoftbox01 );
					const AutomationParamTraits bTr =
						automationParamTraits( AutomationParamId::VolumetricBeamIntensity01 );

					expBias = clampF( expBias, expTr.minValue, expTr.maxValue );
					isoGain = clampF( isoGain, isoTr.minValue, isoTr.maxValue );
					const float expScale = std::exp2( expBias + isoGain );
					const float rawBaseLight =
						0.65f * k + 0.20f * f + 0.15f * w + 0.08f * r + 0.08f * c + 0.08f * b;
					const float rawEnergy = rawBaseLight * expScale;
					const float safeEnergy = safeLum01 / std::max( 1.0f - safeLum01, 1e-5f );

					if ( safeEnergy < rawEnergy && rawEnergy > 1e-7f ) {
						const float ratio = safeEnergy / rawEnergy;
						k = clampF( k * ratio, kTr.minValue, kTr.maxValue );
						f = clampF( f * ratio, fTr.minValue, fTr.maxValue );
						w = clampF( w * ratio, wTr.minValue, wTr.maxValue );
						r = clampF( r * ratio, rTr.minValue, rTr.maxValue );
						c = clampF( c * ratio, cTr.minValue, cTr.maxValue );
						b = clampF( b * ratio, bTr.minValue, bTr.maxValue );

						const float curBaseLight =
							0.65f * k + 0.20f * f + 0.15f * w + 0.08f * r + 0.08f * c + 0.08f * b;
						const float curEnergy = curBaseLight * std::exp2( expBias + isoGain );
						if ( curEnergy > safeEnergy * 1.001f && curBaseLight > 1e-7f ) {
							const float neededEv = std::log2( std::max( safeEnergy, 1e-7f ) / curBaseLight );
							float deltaEv = neededEv - ( expBias + isoGain );
							const float newExp = clampF( expBias + deltaEv, expTr.minValue, expTr.maxValue );
							deltaEv -= ( newExp - expBias );
							expBias = newExp;
							if ( deltaEv < -1e-5f ) {
								isoGain = clampF( isoGain + deltaEv, isoTr.minValue, isoTr.maxValue );
							}
						}
					} else if ( safeEnergy > rawEnergy ) {
						float deficit = ( safeEnergy - rawEnergy ) / std::max( expScale, 1e-7f );
						auto boostChannel = [&]( float& ch, float weight, const AutomationParamTraits& tr ) {
							if ( deficit > 1e-6f ) {
								const float add =
									std::min( deficit / weight, std::max( tr.maxValue - ch, 0.0f ) );
								ch = clampF( ch + add, tr.minValue, tr.maxValue );
								deficit -= add * weight;
							}
						};
						boostChannel( k, 0.65f, kTr );
						boostChannel( f, 0.20f, fTr );
						boostChannel( w, 0.15f, wTr );
						boostChannel( r, 0.08f, rTr );
						boostChannel( c, 0.08f, cTr );
						boostChannel( b, 0.08f, bTr );

						const float curBaseLight =
							0.65f * k + 0.20f * f + 0.15f * w + 0.08f * r + 0.08f * c + 0.08f * b;
						const float curEnergy = curBaseLight * std::exp2( expBias + isoGain );
						if ( curEnergy < safeEnergy * 0.999f && curBaseLight > 1e-7f ) {
							const float neededEv = std::log2( std::max( safeEnergy, 1e-7f ) / curBaseLight );
							float deltaEv = neededEv - ( expBias + isoGain );
							const float newExp = clampF( expBias + deltaEv, expTr.minValue, expTr.maxValue );
							deltaEv -= ( newExp - expBias );
							expBias = newExp;
							if ( deltaEv > 1e-5f ) {
								isoGain = clampF( isoGain + deltaEv, isoTr.minValue, isoTr.maxValue );
							}
						}
					}
				}
				safetyState_.lastSafeLum01 = computeCompositeLuminance01();
			} else {
				const int8_t curSign = ( deltaFromAnchor >= lumThresh )
										   ? int8_t( 1 )
										   : ( ( deltaFromAnchor <= -lumThresh ) ? int8_t( -1 ) : int8_t( 0 ) );
				if ( curSign != 0 ) {
					safetyState_.prevCompositeLum01 = rawLum01;
					if ( safetyState_.prevDeltaSign != 0 && curSign == -safetyState_.prevDeltaSign ) {
						safetyState_.flashTimestampsSec[safeRingHead] = totalSimTimeSec_;
						safetyState_.ringHead = ( safeRingHead + 1u ) % kMaxSafetyFlashTimestamps;
						if ( safetyState_.ringCount < kMaxSafetyFlashTimestamps ) {
							++safetyState_.ringCount;
						}
						++flashesInWindow;
						safetyState_.prevDeltaSign = 0;
					} else {
						safetyState_.prevDeltaSign = curSign;
					}
				}
				safetyState_.lastSafeLum01 = rawLum01;
			}
		}

		// 3. Reduced-Motion camera Dutch roll, FOV warp, and handheld trauma clamps.
		const bool effectiveReducedMotion = userReducedMotionFloor_ || remoteReducedMotionRequested_;
		safetyProfile_.reducedMotionEnabled = effectiveReducedMotion ? 1u : 0u;
		if ( effectiveReducedMotion ) {
			float& roll = resolvedParams_[static_cast<size_t>( AutomationParamId::CameraDutchRollDeg )];
			const float maxRoll = clampF( safetyProfile_.reducedMotionMaxDutchRollDeg, 0.0f, 30.0f );
			if ( std::abs( roll ) > maxRoll ) {
				roll = clampF( roll, -maxRoll, maxRoll );
				safetyTelemetry_.reducedMotionClamped = 1u;
			}
			float& fovWarp = resolvedParams_[static_cast<size_t>( AutomationParamId::CameraFovWarpFactor )];
			const float maxWarp = clampF( safetyProfile_.reducedMotionMaxFovWarpDelta, 0.0f, 0.5f );
			const float loWarp = 1.0f - maxWarp;
			const float hiWarp = 1.0f + maxWarp;
			if ( fovWarp < loWarp || fovWarp > hiWarp ) {
				fovWarp = clampF( fovWarp, loWarp, hiWarp );
				safetyTelemetry_.reducedMotionClamped = 1u;
			}
			float& trauma = resolvedParams_[static_cast<size_t>( AutomationParamId::CameraHandheldTrauma01 )];
			const float maxTrauma = clamp01( safetyProfile_.reducedMotionMaxTrauma01 );
			if ( trauma > maxTrauma ) {
				trauma = maxTrauma;
				safetyTelemetry_.reducedMotionClamped = 1u;
			}
		}

		// 4. Audio Peak-SPL Ear-Protection Ceiling.
		float& peakSpl = resolvedParams_[static_cast<size_t>( AutomationParamId::AudioMasterPeakSplDb )];
		const float splCap = clampF( safetyProfile_.maxAudioPeakSplDb, 60.0f, 105.0f );
		if ( peakSpl > splCap ) {
			peakSpl = splCap;
			safetyTelemetry_.audioSplClamped = 1u;
		}

		// 5. CVD Daltonization Accessibility Force-Override.
		if ( safetyProfile_.cvdMode != CvdAccessibilityMode::None ) {
			resolvedParams_[static_cast<size_t>( AutomationParamId::CvdDaltonizeStrength01 )] =
				clamp01( safetyProfile_.cvdStrength01 );
			safetyTelemetry_.cvdOverrideForced = 1u;
		}

		safetyTelemetry_.flashesInRolling1Sec = flashesInWindow;
		safetyTelemetry_.flashesSuppressedTotal = safetyState_.flashesSuppressedTotal;
		safetyTelemetry_.effectiveCompositeLuminance01 = computeCompositeLuminance01();
	}

	uint32_t populateAndDispatchDomainPorts() noexcept {
		uint32_t dispatched = 0u;
		auto p = [&]( AutomationParamId id ) noexcept -> float {
			return resolvedParams_[static_cast<size_t>( id )];
		};

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::ChoreographyAndTracks ) ) != 0u ) {
			domain1Out_.cameraFocusDistanceM = p( AutomationParamId::CameraFocusDistanceM );
			domain1Out_.cameraFocalLengthMm = p( AutomationParamId::CameraFocalLengthMm );
			domain1Out_.cameraApertureFStop = p( AutomationParamId::CameraApertureFStop );
			domain1Out_.cameraExposureBiasEv = p( AutomationParamId::CameraExposureBiasEv );
			domain1Out_.cameraDutchRollDeg = p( AutomationParamId::CameraDutchRollDeg );
			domain1Out_.cameraFovWarpFactor = p( AutomationParamId::CameraFovWarpFactor );
			domain1Out_.cameraHandheldTrauma01 = p( AutomationParamId::CameraHandheldTrauma01 );
			domain1Out_.cameraTrackSpeedMult = p( AutomationParamId::CameraTrackSpeedMult );
			domain1Out_.lightingKeyDimmer01 = p( AutomationParamId::LightingKeyDimmer01 );
			domain1Out_.lightingFillDimmer01 = p( AutomationParamId::LightingFillDimmer01 );
			domain1Out_.lightingRimDimmer01 = p( AutomationParamId::LightingRimDimmer01 );
			domain1Out_.lightingNegativeFill01 = p( AutomationParamId::LightingNegativeFill01 );
			domain1Out_.lightingCctKelvin = p( AutomationParamId::LightingCctKelvin );
			domain1Out_.lightingStrobeRateHz = p( AutomationParamId::LightingStrobeRateHz );
			domain1Out_.lightingPendulumImpulse = p( AutomationParamId::LightingPendulumImpulse );
			domain1Out_.npcBlockingSpeedScale = p( AutomationParamId::NpcBlockingSpeedScale );
			domain1Out_.encounterIntensity01 = p( AutomationParamId::EncounterIntensity01 );
			domain1Out_.attentionFocusActorId = activeAttentionActorId_;
			domain1Out_.attentionAimTargetCm = activeAttentionPosCm_;
			if ( domain1Sink_ ) {
				domain1Sink_( domain1Ctx_, domain1Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::VirtualProductionAndOptics ) ) != 0u ) {
			domain2Out_.ledWallRotationDeg = p( AutomationParamId::LedWallRotationDeg );
			domain2Out_.ledWallBrightnessScale = p( AutomationParamId::LedWallBrightnessScale );
			domain2Out_.ledCeilingSoftbox01 = p( AutomationParamId::LedCeilingSoftbox01 );
			domain2Out_.heroEyeCatchlightBoost = p( AutomationParamId::HeroEyeCatchlightBoost );
			domain2Out_.heroRimAccent01 = p( AutomationParamId::HeroRimAccent01 );
			domain2Out_.heroSssScatterScale = p( AutomationParamId::HeroSssScatterScale );
			domain2Out_.lensAnamorphicBreathing01 = p( AutomationParamId::LensAnamorphicBreathing01 );
			domain2Out_.lensPetzvalSwirl01 = p( AutomationParamId::LensPetzvalSwirl01 );
			domain2Out_.lensGlareIntensity01 = p( AutomationParamId::LensGlareIntensity01 );
			domain2Out_.cinemaHalation01 = p( AutomationParamId::CinemaHalation01 );
			domain2Out_.cinemaFilmGrain01 = p( AutomationParamId::CinemaFilmGrain01 );
			domain2Out_.cinemaDualIsoGainEv = p( AutomationParamId::CinemaDualIsoGainEv );
			domain2Out_.filterPolarizerAngleDeg = p( AutomationParamId::FilterPolarizerAngleDeg );
			domain2Out_.filterProMist01 = p( AutomationParamId::FilterProMist01 );
			domain2Out_.filterAnamorphicStreak01 = p( AutomationParamId::FilterAnamorphicStreak01 );
			if ( domain2Sink_ ) {
				domain2Sink_( domain2Ctx_, domain2Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::WaveOpticsGiSkyClouds ) ) != 0u ) {
			domain3Out_.glintPolarizerAngleDeg = p( AutomationParamId::GlintPolarizerAngleDeg );
			domain3Out_.vrsFoveationStrength01 = p( AutomationParamId::VrsFoveationStrength01 );
			domain3Out_.nubisCloudCoverage01 = p( AutomationParamId::NubisCloudCoverage01 );
			domain3Out_.nubisGodRayGapAlign01 = p( AutomationParamId::NubisGodRayGapAlign01 );
			domain3Out_.skyOzoneScale = p( AutomationParamId::SkyOzoneScale );
			domain3Out_.skyTurbidity = p( AutomationParamId::SkyTurbidity );
			domain3Out_.skyAuroraIntensity01 = p( AutomationParamId::SkyAuroraIntensity01 );
			domain3Out_.giFastAdaptationRate =
				cutFlushThisFrame_ ? std::max( p( AutomationParamId::GiFastAdaptationRate ), 12.0f )
								   : p( AutomationParamId::GiFastAdaptationRate );
			const uint8_t flushFlag =
				( cutFlushThisFrame_ || p( AutomationParamId::TemporalHistoryResetFlag ) >= 0.5f ) ? 1u : 0u;
			domain3Out_.taaHistoryReset = flushFlag;
			domain3Out_.restirHistoryFlush = flushFlag;
			domain3Out_.nrcFastAdaptationFlush = flushFlag;
			if ( domain3Sink_ ) {
				domain3Sink_( domain3Ctx_, domain3Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::StreamingLodAndPacer ) ) != 0u ) {
			domain4Out_.streamPrefetchRadiusM = p( AutomationParamId::StreamPrefetchRadiusM );
			domain4Out_.clusterLodBias = p( AutomationParamId::ClusterLodBias );
			domain4Out_.dynamicResScale = p( AutomationParamId::DynamicResScale );
			domain4Out_.framePacerTargetFps = p( AutomationParamId::FramePacerTargetFps );
			uint32_t combinedPso =
				static_cast<uint32_t>( std::max( p( AutomationParamId::PsoWarmPriorityMask ), 0.0f ) );
			domain4Out_.nextPrefetchChunkId = 0ull;
			domain4Out_.nextPrefetchPosCm = Vec3f{ 0.0f, 0.0f, 0.0f };
			domain4Out_.activePrefetchCount = 0u;
			for ( const auto& dir : horizonDirectives_ ) {
				if ( dir.kind == PrefetchDirectiveKind::PrefetchWorldChunkAndMips ) {
					if ( domain4Out_.nextPrefetchChunkId == 0ull ) {
						domain4Out_.nextPrefetchChunkId = dir.destinationChunkId;
						domain4Out_.nextPrefetchPosCm = dir.destinationPosCm;
					}
					++domain4Out_.activePrefetchCount;
				} else if ( dir.kind == PrefetchDirectiveKind::PrewarmShaderPso ) {
					combinedPso |= dir.psoMask;
				} else if ( dir.kind == PrefetchDirectiveKind::TransitionFramePacer &&
							dir.executeThisFrame != 0u && dir.targetFramePacerFps > 0.0f ) {
					domain4Out_.framePacerTargetFps = dir.targetFramePacerFps;
				}
			}
			domain4Out_.psoWarmPriorityMask = combinedPso;
			if ( domain4Sink_ ) {
				domain4Sink_( domain4Ctx_, domain4Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::AiSensesMindNemesisCrowds ) ) != 0u ) {
			domain5Out_.sightVisibilityMult = p( AutomationParamId::AiSightVisibilityMult );
			domain5Out_.hearingMaskingDb = p( AutomationParamId::AiHearingMaskingDb );
			domain5Out_.smellPlumeGain = p( AutomationParamId::AiSmellPlumeGain );
			domain5Out_.suspicionBias = p( AutomationParamId::AiSuspicionBias );
			domain5Out_.crowdPanicWave01 = p( AutomationParamId::AiCrowdPanicWave01 );
			domain5Out_.nemesisPresence01 = p( AutomationParamId::AiNemesisPresence01 );
			if ( domain5Sink_ ) {
				domain5Sink_( domain5Ctx_, domain5Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::BiomechanicsPhysiologyFacs ) ) != 0u ) {
			domain6Out_.pupilDiameterMm = p( AutomationParamId::PupilDiameterMm );
			domain6Out_.facsIntensityScale = p( AutomationParamId::FacsIntensityScale );
			domain6Out_.facsBrowFurrow01 = p( AutomationParamId::FacsBrowFurrow01 );
			domain6Out_.facsBlinkRateHz = p( AutomationParamId::FacsBlinkRateHz );
			domain6Out_.sweatSheen01 = p( AutomationParamId::SweatSheen01 );
			domain6Out_.creatureGaitTempoMult = p( AutomationParamId::CreatureGaitTempoMult );
			domain6Out_.steppedAnimationRateFps = p( AutomationParamId::SteppedAnimationRateFps );
			domain6Out_.ragdollStumbleImpulseNs = p( AutomationParamId::RagdollStumbleImpulseNs );
			domain6Out_.ragdollImpulseDir = lastBlastImpulseDir_;
			if ( domain6Sink_ ) {
				domain6Sink_( domain6Ctx_, domain6Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::CombatHitStopAndBlasts ) ) != 0u ) {
			domain7Out_.combatTimeDilation = p( AutomationParamId::CombatTimeDilation );
			domain7Out_.hitStopRemainingMs = p( AutomationParamId::HitStopRemainingMs );
			domain7Out_.actionPhaseLockWeight01 = p( AutomationParamId::ActionPhaseLockWeight01 );
			domain7Out_.blastShockwaveFanout01 = p( AutomationParamId::BlastShockwaveFanout01 );
			domain7Out_.bloodSplatterRateScale = p( AutomationParamId::BloodSplatterRateScale );
			if ( domain7Sink_ ) {
				domain7Sink_( domain7Ctx_, domain7Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::WorldContinuumEmCollapse ) ) != 0u ) {
			domain8Out_.oceanBeaufortScale = p( AutomationParamId::OceanBeaufortScale );
			domain8Out_.terrainBekkerSoftening01 = p( AutomationParamId::TerrainBekkerSoftening01 );
			domain8Out_.mpmThermalMeltFreeze = p( AutomationParamId::MpmThermalMeltFreeze );
			domain8Out_.powerGridVoltage01 = p( AutomationParamId::PowerGridVoltage01 );
			domain8Out_.emArcDischarge01 = p( AutomationParamId::EmArcDischarge01 );
			domain8Out_.machineryWinchSpeedMps = p( AutomationParamId::MachineryWinchSpeedMps );
			domain8Out_.structuralDecayRateKt = p( AutomationParamId::StructuralDecayRateKt );
			domain8Out_.collapseTrigger01 = p( AutomationParamId::CollapseTrigger01 );
			if ( domain8Sink_ ) {
				domain8Sink_( domain8Ctx_, domain8Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::AcousticsVocalFoleyMusic ) ) != 0u ) {
			domain9Out_.acousticPortalAperture01 = p( AutomationParamId::AcousticPortalAperture01 );
			domain9Out_.acousticRt60Scale = p( AutomationParamId::AcousticRt60Scale );
			domain9Out_.vocalBreathiness01 = p( AutomationParamId::VocalBreathiness01 );
			domain9Out_.foleyWetMossBlend01 = p( AutomationParamId::FoleyWetMossBlend01 );
			domain9Out_.musicIntensity01 = p( AutomationParamId::MusicIntensity01 );
			domain9Out_.musicStemMasterGain01 = p( AutomationParamId::MusicStemMasterGain01 );
			domain9Out_.musicTargetSectionId = static_cast<uint8_t>(
				std::clamp( std::lround( p( AutomationParamId::MusicTargetSectionId ) ), 0l, 6l ) );
			domain9Out_.audioMediumSubmersion01 = p( AutomationParamId::AudioMediumSubmersion01 );
			domain9Out_.audioMasterPeakSplDb = p( AutomationParamId::AudioMasterPeakSplDb );
			domain9Out_.musicSamplePosition = clocks_.musical.samplePosition;
			domain9Out_.musicBarIndex = clocks_.musical.barIndex;
			domain9Out_.musicBeatInBar = clocks_.musical.beatInBar;
			if ( domain9Sink_ ) {
				domain9Sink_( domain9Ctx_, domain9Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::MaterialsDecayExoticSensor ) ) != 0u ) {
			domain10Out_.materialDecayTimelapseMult = p( AutomationParamId::MaterialDecayTimelapseMult );
			domain10Out_.surfaceWetnessAccel = p( AutomationParamId::SurfaceWetnessAccel );
			domain10Out_.exoticEmulsionBlend01 = p( AutomationParamId::ExoticEmulsionBlend01 );
			domain10Out_.exoticEmulsionPresetId = static_cast<uint8_t>(
				std::clamp( std::lround( p( AutomationParamId::ExoticEmulsionPresetId ) ), 0l, 8l ) );
			domain10Out_.multiSensorModeId = static_cast<uint8_t>(
				std::clamp( std::lround( p( AutomationParamId::MultiSensorModeId ) ), 0l, 6l ) );
			domain10Out_.multiSensorSweep01 = p( AutomationParamId::MultiSensorSweep01 );
			domain10Out_.volumetricBeamIntensity01 = p( AutomationParamId::VolumetricBeamIntensity01 );
			domain10Out_.energyShieldRipple01 = p( AutomationParamId::EnergyShieldRipple01 );
			if ( domain10Sink_ ) {
				domain10Sink_( domain10Ctx_, domain10Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::GameplayHapticsSafety ) ) != 0u ) {
			domain11Out_.gasStatusIntensity01 = p( AutomationParamId::GasStatusIntensity01 );
			domain11Out_.puzzleMechanismSignal01 = p( AutomationParamId::PuzzleMechanismSignal01 );
			domain11Out_.hapticRumbleIntensity01 = p( AutomationParamId::HapticRumbleIntensity01 );
			domain11Out_.adaptiveTriggerResist01 = p( AutomationParamId::AdaptiveTriggerResist01 );
			domain11Out_.diegeticUiOpacity01 = p( AutomationParamId::DiegeticUiOpacity01 );
			domain11Out_.cvdDaltonizeStrength01 = p( AutomationParamId::CvdDaltonizeStrength01 );
			domain11Out_.cvdMode = safetyProfile_.cvdMode;
			domain11Out_.safety = safetyTelemetry_;
			if ( domain11Sink_ ) {
				domain11Sink_( domain11Ctx_, domain11Out_ );
			}
			++dispatched;
		}

		if ( ( boundDomainMask_ & domainBit( AutomationDomain::SyncPersistenceRemoteDag ) ) != 0u ) {
			uint32_t activeRemotes = 0u;
			for ( const auto& ov : remoteOverrides_ ) {
				if ( ov.active != 0u ) {
					++activeRemotes;
				}
			}
			domain12Out_.frameIndex = frameIndex_;
			domain12Out_.recordedTakeFrames = static_cast<uint32_t>( takeFrames_.size() );
			domain12Out_.stateChecksumFnv64 = lastStateChecksum_;
			domain12Out_.remoteOverridesActive = activeRemotes;
			domain12Out_.vmGasConsumedFrame = vmGasConsumedFrame_;
			domain12Out_.abProfileBlend01 = p( AutomationParamId::AbProfileBlend01 );
			domain12Out_.abMaxParamDelta = lastAbMaxDelta_;
			domain12Out_.takeRecordingActive = takeRecordingActive_ ? 1u : 0u;
			if ( domain12Sink_ ) {
				domain12Sink_( domain12Ctx_, domain12Out_ );
			}
			++dispatched;
		}

		return dispatched;
	}

	[[nodiscard]] static uint64_t computeSnapshotChecksum( const AutomationRollbackSnapshot& snap ) noexcept {
		uint64_t h = 14695981039346656037ull;
		h = fnv1a64Bytes( h, &snap.magic, sizeof( snap.magic ) );
		h = fnv1a64Bytes( h, &snap.version, sizeof( snap.version ) );
		h = fnv1a64Bytes( h, &snap.flags, sizeof( snap.flags ) );
		h = fnv1a64Bytes( h, &snap.frameIndex, sizeof( snap.frameIndex ) );
		h = fnv1a64Double( h, snap.totalSimTimeSec );
		h = fnv1a64Double( h, snap.clocks.shotTimelineSec );
		h = fnv1a64Double( h, snap.clocks.shotDurationSec );
		h = fnv1a64Float( h, snap.clocks.shotTimeScale );
		const uint8_t pbMode = static_cast<uint8_t>( snap.clocks.playbackMode );
		h = fnv1a64Bytes( h, &pbMode, sizeof( pbMode ) );
		h = fnv1a64Bytes( h, &snap.clocks.loopShotTimeline, sizeof( snap.clocks.loopShotTimeline ) );
		h = fnv1a64Bytes( h, &snap.clocks.advanceMusicalClock, sizeof( snap.clocks.advanceMusicalClock ) );
		h = fnv1a64Double( h, snap.clocks.worldTimeOfDayHours );
		h = fnv1a64Float( h, snap.clocks.worldTimeOfDayRateHoursPerSec );
		h = fnv1a64Bytes( h, &snap.clocks.musical.samplePosition,
						  sizeof( snap.clocks.musical.samplePosition ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.sampleRateHz, sizeof( snap.clocks.musical.sampleRateHz ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.beatsPerBar, sizeof( snap.clocks.musical.beatsPerBar ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.subdivisionsPerBeat,
						  sizeof( snap.clocks.musical.subdivisionsPerBeat ) );
		h = fnv1a64Float( h, snap.clocks.musical.bpm );
		h = fnv1a64Double( h, snap.clocks.musical.fractionalSampleRemainder );
		h = fnv1a64Bytes( h, &snap.clocks.musical.barIndex, sizeof( snap.clocks.musical.barIndex ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.beatInBar, sizeof( snap.clocks.musical.beatInBar ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.subdivisionInBeat,
						  sizeof( snap.clocks.musical.subdivisionInBeat ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.totalBeats, sizeof( snap.clocks.musical.totalBeats ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.totalSubdivisions,
						  sizeof( snap.clocks.musical.totalSubdivisions ) );
		h = fnv1a64Double( h, snap.clocks.musical.beatPhase01 );
		h = fnv1a64Double( h, snap.clocks.musical.barPhase01 );
		h = fnv1a64Double( h, snap.clocks.musical.samplesPerBeatExact );
		h = fnv1a64Double( h, snap.clocks.musical.samplesPerBarExact );
		h = fnv1a64Bytes( h, &snap.clocks.musical.nextSubdivisionSample,
						  sizeof( snap.clocks.musical.nextSubdivisionSample ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.nextBeatSample,
						  sizeof( snap.clocks.musical.nextBeatSample ) );
		h = fnv1a64Bytes( h, &snap.clocks.musical.nextBarSample, sizeof( snap.clocks.musical.nextBarSample ) );
		h = fnv1a64Double( h, snap.prevShotTimeSec );
		h = fnv1a64Bytes( h, &snap.volumePrevActiveBits, sizeof( snap.volumePrevActiveBits ) );
		h = fnv1a64Bytes( h, &snap.markerPrevCrossedBits, sizeof( snap.markerPrevCrossedBits ) );
		h = fnv1a64Bytes( h, &snap.markerOneShotFiredBits, sizeof( snap.markerOneShotFiredBits ) );
		h = fnv1a64Bytes( h, &snap.triggerOneShotFiredBits, sizeof( snap.triggerOneShotFiredBits ) );
		h = fnv1a64Bytes( h, &snap.triggerSchmittLatchedBits, sizeof( snap.triggerSchmittLatchedBits ) );
		for ( float cd : snap.triggerCooldownSec ) {
			h = fnv1a64Float( h, cd );
		}
		h = fnv1a64Bytes( h, &snap.activeTriggerActionCount, sizeof( snap.activeTriggerActionCount ) );
		for ( uint32_t i = 0u; i < std::min( snap.activeTriggerActionCount, kMaxRollbackActiveActions ); ++i ) {
			h = fnv1a64Bytes( h, &snap.activeTriggerActions[i].ruleIndex, sizeof( uint32_t ) );
			h = fnv1a64Float( h, snap.activeTriggerActions[i].elapsedSec );
			h = fnv1a64Float( h, snap.activeTriggerActions[i].totalDurationSec );
			h = fnv1a64Bytes( h, &snap.activeTriggerActions[i].active, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &snap.activeTriggerActions[i].queued, sizeof( uint8_t ) );
		}
		for ( const auto& rs : snap.routeStates ) {
			h = fnv1a64Float( h, rs.envelopeValue );
			h = fnv1a64Float( h, rs.springPos );
			h = fnv1a64Float( h, rs.springVel );
			h = fnv1a64Float( h, rs.kalmanX );
			h = fnv1a64Float( h, rs.kalmanP );
			h = fnv1a64Bytes( h, &rs.schmittLatched, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &rs.initialized, sizeof( uint8_t ) );
		}
		for ( float de : snap.duckerEnvelopes ) {
			h = fnv1a64Float( h, de );
		}
		for ( const auto& gs : snap.goalSeekerStates ) {
			h = fnv1a64Float( h, gs.pidIntegral );
			h = fnv1a64Float( h, gs.pidPrevError );
			h = fnv1a64Float( h, gs.pidOutput );
			h = fnv1a64Float( h, gs.contrastRimDelta );
			h = fnv1a64Float( h, gs.contrastNegFillDelta );
			h = fnv1a64Bytes( h, &gs.activeActorId, sizeof( uint32_t ) );
			h = fnv1a64Bytes( h, &gs.pendingActorId, sizeof( uint32_t ) );
			h = fnv1a64Float( h, gs.pendingTimerSec );
			h = fnv1a64Float( h, gs.switchHoldRemainingSec );
			h = fnv1a64Float( h, gs.focusDistanceM );
			h = fnv1a64Float( h, gs.attentionTargetPosCm.x );
			h = fnv1a64Float( h, gs.attentionTargetPosCm.y );
			h = fnv1a64Float( h, gs.attentionTargetPosCm.z );
			h = fnv1a64Float( h, gs.smoothedGpuMs );
			h = fnv1a64Float( h, gs.governorPressure01 );
			h = fnv1a64Bytes( h, &gs.initialized, sizeof( uint8_t ) );
		}
		h = fnv1a64Bytes( h, &snap.activeCueCount, sizeof( snap.activeCueCount ) );
		for ( uint32_t i = 0u; i < std::min( snap.activeCueCount, kMaxRollbackActiveCues ); ++i ) {
			h = fnv1a64Bytes( h, &snap.activeCues[i].cueIndex, sizeof( uint32_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].scheduledFireSample, sizeof( uint64_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].actualFireSample, sizeof( uint64_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].fireDriftSamples, sizeof( int64_t ) );
			h = fnv1a64Double( h, snap.activeCues[i].elapsedSinceFireSec );
			h = fnv1a64Bytes( h, &snap.activeCues[i].armedWaitingForGrid, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].active, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].autoFollowFired, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &snap.activeCues[i].cutFlushEmitted, sizeof( uint8_t ) );
		}
		h = fnv1a64Float( h, snap.pupilDiameterMm );
		h = fnv1a64Float( h, snap.hitStopRemainingMs );
		h = fnv1a64Bytes( h, &snap.lastFiredCueId, sizeof( uint32_t ) );
		h = fnv1a64Double( h, snap.accumulatedDecaySec );
		h = fnv1a64Double( h, snap.prevTrackArcLengthCm );
		h = fnv1a64Double( h, snap.prevNormalizedTrackU );
		h = fnv1a64Bytes( h, &snap.lastFiredCueSampleDrift, sizeof( int64_t ) );
		h = fnv1a64Bytes( h, &snap.activeAttentionActorId, sizeof( uint32_t ) );
		h = fnv1a64Bytes( h, &snap.hasPrevTrackSample, sizeof( uint8_t ) );
		h = fnv1a64Bytes( h, &snap.hasSteppedShotOnce, sizeof( uint8_t ) );
		h = fnv1a64Bytes( h, &snap.scrubbedShotTimeThisFrame, sizeof( uint8_t ) );
		h = fnv1a64Bytes( h, &snap.remoteReducedMotionRequested, sizeof( uint8_t ) );
		h = fnv1a64Float( h, snap.activeAttentionPosCm.x );
		h = fnv1a64Float( h, snap.activeAttentionPosCm.y );
		h = fnv1a64Float( h, snap.activeAttentionPosCm.z );
		h = fnv1a64Float( h, snap.lastBlastImpulseDir.x );
		h = fnv1a64Float( h, snap.lastBlastImpulseDir.y );
		h = fnv1a64Float( h, snap.lastBlastImpulseDir.z );
		h = fnv1a64Float( h, snap.abProfileBlend01 );
		h = fnv1a64Float( h, snap.lastWetness01 );
		h = fnv1a64Float( h, snap.lastOceanBeaufort );
		h = fnv1a64Float( h, snap.lastPowerGridVoltage01 );
		h = fnv1a64Bytes( h, &snap.remoteOverrideCount, sizeof( snap.remoteOverrideCount ) );
		for ( uint32_t i = 0u; i < std::min( snap.remoteOverrideCount, kMaxRollbackRemoteOverrides ); ++i ) {
			const uint16_t pid = static_cast<uint16_t>( snap.remoteOverrides[i].param );
			const uint8_t bm = static_cast<uint8_t>( snap.remoteOverrides[i].blendMode );
			h = fnv1a64Bytes( h, &pid, sizeof( pid ) );
			h = fnv1a64Bytes( h, &bm, sizeof( bm ) );
			h = fnv1a64Bytes( h, &snap.remoteOverrides[i].active, sizeof( uint8_t ) );
			h = fnv1a64Bytes( h, &snap.remoteOverrides[i].priority, sizeof( int32_t ) );
			h = fnv1a64Float( h, snap.remoteOverrides[i].value );
		}
		h = fnv1a64Bytes( h, &snap.safetyState.ringHead, sizeof( uint32_t ) );
		h = fnv1a64Bytes( h, &snap.safetyState.ringCount, sizeof( uint32_t ) );
		for ( uint32_t i = 0u; i < kMaxSafetyFlashTimestamps; ++i ) {
			h = fnv1a64Double( h, snap.safetyState.flashTimestampsSec[i] );
		}
		h = fnv1a64Float( h, snap.safetyState.prevCompositeLum01 );
		h = fnv1a64Float( h, snap.safetyState.lastSafeLum01 );
		h = fnv1a64Bytes( h, &snap.safetyState.prevDeltaSign, sizeof( int8_t ) );
		h = fnv1a64Bytes( h, &snap.safetyState.initialized, sizeof( uint8_t ) );
		h = fnv1a64Bytes( h, &snap.safetyState.flashesSuppressedTotal, sizeof( uint32_t ) );
		for ( float v : snap.resolvedParams ) {
			h = fnv1a64Float( h, v );
		}
		return h;
	}

	void clearAllDomainSinks() noexcept {
		domain1Sink_ = nullptr;
		domain1Ctx_ = nullptr;
		domain2Sink_ = nullptr;
		domain2Ctx_ = nullptr;
		domain3Sink_ = nullptr;
		domain3Ctx_ = nullptr;
		domain4Sink_ = nullptr;
		domain4Ctx_ = nullptr;
		domain5Sink_ = nullptr;
		domain5Ctx_ = nullptr;
		domain6Sink_ = nullptr;
		domain6Ctx_ = nullptr;
		domain7Sink_ = nullptr;
		domain7Ctx_ = nullptr;
		domain8Sink_ = nullptr;
		domain8Ctx_ = nullptr;
		domain9Sink_ = nullptr;
		domain9Ctx_ = nullptr;
		domain10Sink_ = nullptr;
		domain10Ctx_ = nullptr;
		domain11Sink_ = nullptr;
		domain11Ctx_ = nullptr;
		domain12Sink_ = nullptr;
		domain12Ctx_ = nullptr;
	}

	void resetAllDomainOutputs() noexcept {
		domain1Out_ = Domain1ChoreographyOutput{};
		domain2Out_ = Domain2VirtualProductionOpticsOutput{};
		domain3Out_ = Domain3WaveOpticsGiSkyOutput{};
		domain4Out_ = Domain4StreamingLodPacerOutput{};
		domain5Out_ = Domain5AiSensesMindOutput{};
		domain6Out_ = Domain6BiomechanicsPhysiologyOutput{};
		domain7Out_ = Domain7CombatHitStopOutput{};
		domain8Out_ = Domain8WorldContinuumEmOutput{};
		domain9Out_ = Domain9AcousticsMusicOutput{};
		domain10Out_ = Domain10MaterialsSensorOutput{};
		domain11Out_ = Domain11GameplaySafetyOutput{};
		domain12Out_ = Domain12SyncControlOutput{};
	}

public:
	UniversalAutomationDirector() noexcept = default;

	void shutdown() noexcept {
		initialized_ = false;
		enabled_ = false;
		boundDomainMask_ = 0u;
		clearAllDomainSinks();
		resetAllDomainOutputs();
		releaseVector( volumes_ );
		releaseVector( volumePrevActive_ );
		releaseVector( landmarks_ );
		releaseVector( trackMarkers_ );
		releaseVector( markerPrevCrossed_ );
		releaseVector( markerOneShotFired_ );
		releaseVector( triggerRules_ );
		releaseVector( triggerOneShotFired_ );
		releaseVector( triggerSchmittLatched_ );
		releaseVector( triggerCooldownRemaining_ );
		releaseVector( activeTriggerActions_ );
		releaseVector( pendingEvents_ );
		releaseVector( lanes_ );
		releaseVector( laneKeyframes_ );
		releaseVector( effectRoutes_ );
		releaseVector( effectRouteStates_ );
		releaseVector( sidechainDuckers_ );
		releaseVector( duckerEnvelopes_ );
		releaseVector( goalSeekers_ );
		releaseVector( goalSeekerStates_ );
		releaseVector( masterCues_ );
		releaseVector( masterCueTargets_ );
		releaseVector( activeMasterCues_ );
		releaseVector( horizonDirectives_ );
		releaseVector( contributions_ );
		releaseVector( remoteOverrides_ );
		releaseVector( remoteCommandQueue_ );
		releaseVector( vmProposals_ );
		releaseVector( takeFrames_ );
		config_ = UniversalAutomationDirectorConfig{};
		resolvedParams_ = makeDefaultAutomationParams();
		frameIndex_ = 0u;
		totalSimTimeSec_ = 0.0;
		prevTrackArcLengthCm_ = 0.0;
		prevNormalizedTrackU_ = 0.0;
		prevShotTimeSec_ = 0.0;
		hasPrevTrackSample_ = false;
		hasSteppedShotOnce_ = false;
		scrubbedShotTimeThisFrame_ = false;
		shotWrappedForwardThisFrame_ = false;
		shotWrappedReverseThisFrame_ = false;
		clocks_ = TemporalMultiClockState{};
		pupilDiameterMm_ = 4.2f;
		hitStopRemainingMs_ = 0.0f;
		accumulatedDecaySec_ = 0.0;
		lastWetness01_ = 0.0f;
		lastOceanBeaufort_ = 2.0f;
		lastPowerGridVoltage01_ = 1.0f;
		vmGasConsumedFrame_ = 0u;
		lastFiredCueId_ = 0u;
		lastFiredCueSampleDrift_ = 0;
		lastStateChecksum_ = 0ull;
		cutFlushThisFrame_ = false;
		takeRecordingActive_ = false;
		activeAttentionActorId_ = 0u;
		activeAttentionPosCm_ = Vec3f{ 0.0f, 0.0f, 150.0f };
		lastBlastImpulseDir_ = Vec3f{ 1.0f, 0.0f, 0.0f };
		lastAbMaxDelta_ = 0.0f;
		blackboard_.fill( PersistenceBlackboardEntry{} );
		blackboardCount_ = 0u;
		abProfile_ = AbAutomationProfileSpec{};
		userReducedMotionFloor_ = false;
		remoteReducedMotionRequested_ = false;
		safetyProfile_ = SafetyGovernorProfile{};
		safetyState_ = SafetyFlashRuntimeState{};
		safetyTelemetry_ = SafetyGovernorTelemetry{};
	}

	void initialize( const UniversalAutomationDirectorConfig& cfg ) {
		shutdown();
		config_ = cfg;
		initialized_ = true;
		enabled_ = cfg.enabled;

		if ( !enabled_ ) {
			// Opt-in zero-cost guarantee: strictly 0 B allocated when disabled.
			return;
		}

		const auto& cap = cfg.capacities;
		volumes_.reserve( cap.maxSpatialVolumes );
		volumePrevActive_.reserve( cap.maxSpatialVolumes );
		landmarks_.reserve( cap.maxLandmarks );
		trackMarkers_.reserve( cap.maxTrackMarkers );
		markerPrevCrossed_.reserve( cap.maxTrackMarkers );
		markerOneShotFired_.reserve( cap.maxTrackMarkers );
		triggerRules_.reserve( cap.maxTriggerRules );
		triggerOneShotFired_.reserve( cap.maxTriggerRules );
		triggerSchmittLatched_.reserve( cap.maxTriggerRules );
		triggerCooldownRemaining_.reserve( cap.maxTriggerRules );
		activeTriggerActions_.reserve( cap.maxActiveTriggerActions );
		pendingEvents_.reserve( std::max<uint32_t>( cap.maxTriggerRules * 2u, 64u ) );
		lanes_.reserve( cap.maxTimelineLanes );
		laneKeyframes_.reserve( static_cast<size_t>( cap.maxTimelineLanes ) * cap.maxKeyframesPerLane );
		effectRoutes_.reserve( cap.maxEffectRoutes );
		effectRouteStates_.reserve( cap.maxEffectRoutes );
		sidechainDuckers_.reserve( cap.maxSidechainDuckers );
		duckerEnvelopes_.reserve( cap.maxSidechainDuckers );
		goalSeekers_.reserve( cap.maxGoalSeekers );
		goalSeekerStates_.reserve( cap.maxGoalSeekers );
		masterCues_.reserve( cap.maxMasterCues );
		masterCueTargets_.reserve( cap.maxMasterCueTargets );
		activeMasterCues_.reserve( cap.maxActiveMasterCues );
		horizonDirectives_.reserve( cap.maxHorizonDirectives );
		contributions_.reserve( cap.maxBlendContributions );
		remoteOverrides_.reserve( cap.maxRemoteOverrides );
		remoteCommandQueue_.reserve( cap.maxRemoteOverrides );
		vmProposals_.reserve( cap.maxVmProposalsPerFrame );
		takeFrames_.reserve( cap.maxTakeFrames );

		clocks_ = TemporalMultiClockState{};
		setWorldTimeOfDayHours( cfg.temporal.defaultWorldTimeOfDayHours, 0.0f );
		clocks_.musical.bpm = cfg.temporal.defaultBpm;
		clocks_.musical.sampleRateHz = cfg.temporal.defaultSampleRateHz;
		clocks_.musical.beatsPerBar = cfg.temporal.defaultBeatsPerBar;
		clocks_.musical.subdivisionsPerBeat = cfg.temporal.defaultSubdivisionsPerBeat;
		clocks_.musical.recomputeDerived();

		SafetyGovernorProfile initialSafety{};
		initialSafety.maxFlashesPerSec = cfg.safetyGovernor.maxFlashesPerSec;
		initialSafety.flashLuminanceDeltaThreshold = cfg.safetyGovernor.flashLuminanceDeltaThreshold;
		initialSafety.maxAudioPeakSplDb = cfg.safetyGovernor.maxAudioPeakSplDb;
		initialSafety.reducedMotionEnabled = cfg.safetyGovernor.reducedMotionDefault ? 1u : 0u;
		initialSafety.reducedMotionMaxDutchRollDeg = cfg.safetyGovernor.reducedMotionMaxDutchRollDeg;
		initialSafety.reducedMotionMaxFovWarpDelta = cfg.safetyGovernor.reducedMotionMaxFovWarpDelta;
		initialSafety.reducedMotionMaxTrauma01 = cfg.safetyGovernor.reducedMotionMaxTrauma01;
		initialSafety.cvdMode = cfg.safetyGovernor.defaultCvdMode;
		initialSafety.cvdStrength01 = cfg.safetyGovernor.defaultCvdStrength01;
		remoteReducedMotionRequested_ = false;
		setSafetyProfile( initialSafety );
		safetyState_ = SafetyFlashRuntimeState{};
		safetyTelemetry_ = SafetyGovernorTelemetry{};

		pupilDiameterMm_ = 0.5f * ( cfg.pupillaryReflex.minDiameterMm + cfg.pupillaryReflex.maxDiameterMm );
		hitStopRemainingMs_ = 0.0f;
		accumulatedDecaySec_ = 0.0;
		hasPrevTrackSample_ = false;
		hasSteppedShotOnce_ = false;
		scrubbedShotTimeThisFrame_ = false;
		shotWrappedForwardThisFrame_ = false;
		shotWrappedReverseThisFrame_ = false;
		prevShotTimeSec_ = 0.0;
		blackboardCount_ = 0u;
		abProfile_ = AbAutomationProfileSpec{};
		resolvedParams_ = makeDefaultAutomationParams();
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const UniversalAutomationDirectorConfig& config() const noexcept { return config_; }

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		return vectorAllocBytes( volumes_ ) + vectorAllocBytes( volumePrevActive_ ) +
			   vectorAllocBytes( landmarks_ ) + vectorAllocBytes( trackMarkers_ ) +
			   vectorAllocBytes( markerPrevCrossed_ ) + vectorAllocBytes( markerOneShotFired_ ) +
			   vectorAllocBytes( triggerRules_ ) + vectorAllocBytes( triggerOneShotFired_ ) +
			   vectorAllocBytes( triggerSchmittLatched_ ) + vectorAllocBytes( triggerCooldownRemaining_ ) +
			   vectorAllocBytes( activeTriggerActions_ ) + vectorAllocBytes( pendingEvents_ ) +
			   vectorAllocBytes( lanes_ ) + vectorAllocBytes( laneKeyframes_ ) +
			   vectorAllocBytes( effectRoutes_ ) + vectorAllocBytes( effectRouteStates_ ) +
			   vectorAllocBytes( sidechainDuckers_ ) + vectorAllocBytes( duckerEnvelopes_ ) +
			   vectorAllocBytes( goalSeekers_ ) + vectorAllocBytes( goalSeekerStates_ ) +
			   vectorAllocBytes( masterCues_ ) + vectorAllocBytes( masterCueTargets_ ) +
			   vectorAllocBytes( activeMasterCues_ ) + vectorAllocBytes( horizonDirectives_ ) +
			   vectorAllocBytes( contributions_ ) + vectorAllocBytes( remoteOverrides_ ) +
			   vectorAllocBytes( remoteCommandQueue_ ) + vectorAllocBytes( vmProposals_ ) +
			   vectorAllocBytes( takeFrames_ );
	}

	// 12 Opt-In Domain Port Binding & Pull Accessors
	void setBoundDomainMask( uint16_t mask ) noexcept { boundDomainMask_ = mask & kAllAutomationDomainsMask; }
	void enableDomainPortPull( AutomationDomain domain ) noexcept { boundDomainMask_ |= domainBit( domain ); }
	void unbindDomainPort( AutomationDomain domain ) noexcept {
		boundDomainMask_ &= ~domainBit( domain );
		switch ( domain ) {
			case AutomationDomain::ChoreographyAndTracks:
				domain1Sink_ = nullptr;
				domain1Ctx_ = nullptr;
				break;
			case AutomationDomain::VirtualProductionAndOptics:
				domain2Sink_ = nullptr;
				domain2Ctx_ = nullptr;
				break;
			case AutomationDomain::WaveOpticsGiSkyClouds:
				domain3Sink_ = nullptr;
				domain3Ctx_ = nullptr;
				break;
			case AutomationDomain::StreamingLodAndPacer:
				domain4Sink_ = nullptr;
				domain4Ctx_ = nullptr;
				break;
			case AutomationDomain::AiSensesMindNemesisCrowds:
				domain5Sink_ = nullptr;
				domain5Ctx_ = nullptr;
				break;
			case AutomationDomain::BiomechanicsPhysiologyFacs:
				domain6Sink_ = nullptr;
				domain6Ctx_ = nullptr;
				break;
			case AutomationDomain::CombatHitStopAndBlasts:
				domain7Sink_ = nullptr;
				domain7Ctx_ = nullptr;
				break;
			case AutomationDomain::WorldContinuumEmCollapse:
				domain8Sink_ = nullptr;
				domain8Ctx_ = nullptr;
				break;
			case AutomationDomain::AcousticsVocalFoleyMusic:
				domain9Sink_ = nullptr;
				domain9Ctx_ = nullptr;
				break;
			case AutomationDomain::MaterialsDecayExoticSensor:
				domain10Sink_ = nullptr;
				domain10Ctx_ = nullptr;
				break;
			case AutomationDomain::GameplayHapticsSafety:
				domain11Sink_ = nullptr;
				domain11Ctx_ = nullptr;
				break;
			case AutomationDomain::SyncPersistenceRemoteDag:
				domain12Sink_ = nullptr;
				domain12Ctx_ = nullptr;
				break;
			case AutomationDomain::Count:
				break;
		}
	}
	[[nodiscard]] uint16_t boundDomainMask() const noexcept { return boundDomainMask_; }
	[[nodiscard]] uint32_t boundDomainCount() const noexcept {
		uint32_t c = 0u;
		for ( uint32_t i = 0u; i < kAutomationDomainCount; ++i ) {
			if ( ( boundDomainMask_ & static_cast<uint16_t>( 1u << i ) ) != 0u ) {
				++c;
			}
		}
		return c;
	}

	void bindDomain1Port( Domain1SinkFn fn, void* ctx = nullptr ) noexcept {
		domain1Sink_ = fn;
		domain1Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::ChoreographyAndTracks );
	}
	void bindDomain2Port( Domain2SinkFn fn, void* ctx = nullptr ) noexcept {
		domain2Sink_ = fn;
		domain2Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::VirtualProductionAndOptics );
	}
	void bindDomain3Port( Domain3SinkFn fn, void* ctx = nullptr ) noexcept {
		domain3Sink_ = fn;
		domain3Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::WaveOpticsGiSkyClouds );
	}
	void bindDomain4Port( Domain4SinkFn fn, void* ctx = nullptr ) noexcept {
		domain4Sink_ = fn;
		domain4Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::StreamingLodAndPacer );
	}
	void bindDomain5Port( Domain5SinkFn fn, void* ctx = nullptr ) noexcept {
		domain5Sink_ = fn;
		domain5Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::AiSensesMindNemesisCrowds );
	}
	void bindDomain6Port( Domain6SinkFn fn, void* ctx = nullptr ) noexcept {
		domain6Sink_ = fn;
		domain6Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::BiomechanicsPhysiologyFacs );
	}
	void bindDomain7Port( Domain7SinkFn fn, void* ctx = nullptr ) noexcept {
		domain7Sink_ = fn;
		domain7Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::CombatHitStopAndBlasts );
	}
	void bindDomain8Port( Domain8SinkFn fn, void* ctx = nullptr ) noexcept {
		domain8Sink_ = fn;
		domain8Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::WorldContinuumEmCollapse );
	}
	void bindDomain9Port( Domain9SinkFn fn, void* ctx = nullptr ) noexcept {
		domain9Sink_ = fn;
		domain9Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::AcousticsVocalFoleyMusic );
	}
	void bindDomain10Port( Domain10SinkFn fn, void* ctx = nullptr ) noexcept {
		domain10Sink_ = fn;
		domain10Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::MaterialsDecayExoticSensor );
	}
	void bindDomain11Port( Domain11SinkFn fn, void* ctx = nullptr ) noexcept {
		domain11Sink_ = fn;
		domain11Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::GameplayHapticsSafety );
	}
	void bindDomain12Port( Domain12SinkFn fn, void* ctx = nullptr ) noexcept {
		domain12Sink_ = fn;
		domain12Ctx_ = ctx;
		boundDomainMask_ |= domainBit( AutomationDomain::SyncPersistenceRemoteDag );
	}

	[[nodiscard]] const Domain1ChoreographyOutput& domain1Output() const noexcept { return domain1Out_; }
	[[nodiscard]] const Domain2VirtualProductionOpticsOutput& domain2Output() const noexcept {
		return domain2Out_;
	}
	[[nodiscard]] const Domain3WaveOpticsGiSkyOutput& domain3Output() const noexcept { return domain3Out_; }
	[[nodiscard]] const Domain4StreamingLodPacerOutput& domain4Output() const noexcept { return domain4Out_; }
	[[nodiscard]] const Domain5AiSensesMindOutput& domain5Output() const noexcept { return domain5Out_; }
	[[nodiscard]] const Domain6BiomechanicsPhysiologyOutput& domain6Output() const noexcept {
		return domain6Out_;
	}
	[[nodiscard]] const Domain7CombatHitStopOutput& domain7Output() const noexcept { return domain7Out_; }
	[[nodiscard]] const Domain8WorldContinuumEmOutput& domain8Output() const noexcept { return domain8Out_; }
	[[nodiscard]] const Domain9AcousticsMusicOutput& domain9Output() const noexcept { return domain9Out_; }
	[[nodiscard]] const Domain10MaterialsSensorOutput& domain10Output() const noexcept { return domain10Out_; }
	[[nodiscard]] const Domain11GameplaySafetyOutput& domain11Output() const noexcept { return domain11Out_; }
	[[nodiscard]] const Domain12SyncControlOutput& domain12Output() const noexcept { return domain12Out_; }

	[[nodiscard]] const std::array<float, kAutomationParamCount>& resolvedParams() const noexcept {
		return resolvedParams_;
	}
	[[nodiscard]] float resolvedParam( AutomationParamId id ) const noexcept {
		const size_t idx = static_cast<size_t>( id );
		return ( idx < kAutomationParamCount ) ? resolvedParams_[idx] : 0.0f;
	}

	// 4-Pillar Authoring & Clock Control APIs
	uint32_t addSpatialVolume( const SpatialVolumeDesc& desc ) noexcept {
		if ( !enabled_ || volumes_.size() >= config_.capacities.maxSpatialVolumes ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( volumes_.size() );
		volumes_.push_back( desc );
		volumePrevActive_.push_back( 0u );
		return idx;
	}

	uint32_t addLandmark( const LandmarkDesc& desc ) noexcept {
		if ( !enabled_ || landmarks_.size() >= config_.capacities.maxLandmarks ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( landmarks_.size() );
		landmarks_.push_back( desc );
		return idx;
	}

	uint32_t addTrackMarker( const TrackMarkerDesc& desc ) noexcept {
		if ( !enabled_ || trackMarkers_.size() >= config_.capacities.maxTrackMarkers ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( trackMarkers_.size() );
		trackMarkers_.push_back( desc );
		markerPrevCrossed_.push_back( 0u );
		markerOneShotFired_.push_back( 0u );
		return idx;
	}

	uint32_t addTriggerRule( const TriggerRuleDesc& desc ) noexcept {
		if ( !enabled_ || triggerRules_.size() >= config_.capacities.maxTriggerRules ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( triggerRules_.size() );
		triggerRules_.push_back( desc );
		triggerOneShotFired_.push_back( 0u );
		triggerSchmittLatched_.push_back( 0u );
		triggerCooldownRemaining_.push_back( 0.0f );
		return idx;
	}

	bool rearmTrigger( uint32_t ruleId ) noexcept {
		for ( size_t i = 0u; i < triggerRules_.size(); ++i ) {
			if ( triggerRules_[i].ruleId == ruleId ) {
				triggerOneShotFired_[i] = 0u;
				triggerCooldownRemaining_[i] = 0.0f;
				return true;
			}
		}
		return false;
	}

	void pushEvent( const AutomationEventPacket& ev ) noexcept {
		if ( enabled_ && pendingEvents_.size() < pendingEvents_.capacity() ) {
			pendingEvents_.push_back( ev );
		}
	}

	void pushNamedEvent( uint32_t eventId, float payload = 1.0f ) noexcept {
		pushEvent( AutomationEventPacket{ TriggerEventKind::OnNamedEvent, {}, eventId, 0u, payload } );
	}

	uint32_t addTimelineLane( const TimelineLaneDesc& desc ) noexcept {
		if ( !enabled_ || lanes_.size() >= config_.capacities.maxTimelineLanes ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( lanes_.size() );
		const uint32_t keyOffset = idx * config_.capacities.maxKeyframesPerLane;
		lanes_.push_back( LaneStorage{ desc, keyOffset, 0u } );
		if ( laneKeyframes_.size() <
			 static_cast<size_t>( keyOffset + config_.capacities.maxKeyframesPerLane ) ) {
			laneKeyframes_.resize( static_cast<size_t>( keyOffset + config_.capacities.maxKeyframesPerLane ) );
		}
		return idx;
	}

	bool addLaneKeyframe( uint32_t laneIdx, const AutomationKeyframe& kf ) noexcept {
		if ( !enabled_ || laneIdx >= static_cast<uint32_t>( lanes_.size() ) ) {
			return false;
		}
		LaneStorage& lane = lanes_[laneIdx];
		if ( lane.keyCount >= config_.capacities.maxKeyframesPerLane ) {
			return false;
		}
		AutomationKeyframe* base = laneKeyframes_.data() + lane.keyOffset;
		uint32_t pos = lane.keyCount;
		while ( pos > 0u && base[pos - 1u].domain > kf.domain ) {
			base[pos] = base[pos - 1u];
			--pos;
		}
		base[pos] = kf;
		++lane.keyCount;
		return true;
	}

	uint32_t addEffectRoute( const EffectRouteDesc& desc ) noexcept {
		if ( !enabled_ || effectRoutes_.size() >= config_.capacities.maxEffectRoutes ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( effectRoutes_.size() );
		effectRoutes_.push_back( desc );
		effectRouteStates_.push_back( SignalConditionerState{} );
		return idx;
	}

	uint32_t addSidechainDucker( const SidechainDuckerDesc& desc ) noexcept {
		if ( !enabled_ || sidechainDuckers_.size() >= config_.capacities.maxSidechainDuckers ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( sidechainDuckers_.size() );
		sidechainDuckers_.push_back( desc );
		duckerEnvelopes_.push_back( 0.0f );
		return idx;
	}

	uint32_t addGoalSeeker( const GoalSeekerDesc& desc ) noexcept {
		if ( !enabled_ || goalSeekers_.size() >= config_.capacities.maxGoalSeekers ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t idx = static_cast<uint32_t>( goalSeekers_.size() );
		goalSeekers_.push_back( desc );
		goalSeekerStates_.push_back( GoalSeekerRuntimeState{} );
		return idx;
	}

	uint32_t addMasterCue( const MasterCueDesc& cue,
						   std::span<const MasterCueChannelTarget> targets ) noexcept {
		if ( !enabled_ || masterCues_.size() >= config_.capacities.maxMasterCues ) {
			return kInvalidAutomationHandle;
		}
		if ( masterCueTargets_.size() + targets.size() > config_.capacities.maxMasterCueTargets ) {
			return kInvalidAutomationHandle;
		}
		MasterCueDesc stored = cue;
		stored.targetOffset = static_cast<uint32_t>( masterCueTargets_.size() );
		stored.targetCount = static_cast<uint32_t>( targets.size() );
		for ( const auto& t : targets ) {
			masterCueTargets_.push_back( t );
		}
		const uint32_t idx = static_cast<uint32_t>( masterCues_.size() );
		masterCues_.push_back( stored );
		return idx;
	}

	bool triggerMasterCue( uint32_t cueId ) noexcept {
		if ( !enabled_ ) {
			return false;
		}
		const uint32_t idx = findMasterCueIndex( cueId );
		if ( idx == kInvalidAutomationHandle ) {
			return false;
		}
		return armOrFireMasterCueByIndex( idx );
	}

	bool interruptMasterCue( uint32_t cueId ) noexcept {
		bool interrupted = false;
		for ( auto& ac : activeMasterCues_ ) {
			if ( ac.cueIndex < static_cast<uint32_t>( masterCues_.size() ) &&
				 masterCues_[ac.cueIndex].cueId == cueId ) {
				ac.active = 0u;
				ac.armedWaitingForGrid = 0u;
				interrupted = true;
			}
		}
		return interrupted;
	}

	void setPlaybackMode( TimelinePlaybackMode mode ) noexcept { clocks_.playbackMode = mode; }
	void setShotTimeSec( double sec ) noexcept {
		if ( std::isfinite( sec ) ) {
			clocks_.shotTimelineSec = std::max( sec, 0.0 );
			prevShotTimeSec_ = clocks_.shotTimelineSec;
			scrubbedShotTimeThisFrame_ = true;
		}
	}
	void setShotDurationSec( double durationSec, bool loop ) noexcept {
		clocks_.shotDurationSec = std::max( std::isfinite( durationSec ) ? durationSec : 0.0, 0.0 );
		clocks_.loopShotTimeline = loop ? 1u : 0u;
	}
	void setShotTimeScale( float scale ) noexcept {
		if ( std::isfinite( scale ) ) {
			clocks_.shotTimeScale = clampF( scale, 0.0f, 16.0f );
		}
	}
	void setWorldTimeOfDayHours( double hours, float rateHoursPerSec = 0.0f ) noexcept {
		if ( std::isfinite( hours ) ) {
			double h = std::fmod( hours, 24.0 );
			if ( h < 0.0 ) {
				h += 24.0;
			}
			clocks_.worldTimeOfDayHours = h;
		}
		if ( std::isfinite( rateHoursPerSec ) ) {
			clocks_.worldTimeOfDayRateHoursPerSec = rateHoursPerSec;
		}
	}
	void configureMusicalClock( float bpm, uint32_t sampleRateHz = 48000u, uint32_t beatsPerBar = 4u,
								uint32_t subdivisionsPerBeat = 4u ) noexcept {
		clocks_.musical.bpm = clampF( std::isfinite( bpm ) ? bpm : 120.0f, 20.0f, 360.0f );
		clocks_.musical.sampleRateHz = std::clamp( sampleRateHz, 8000u, 384000u );
		clocks_.musical.beatsPerBar = std::clamp( beatsPerBar, 1u, 16u );
		clocks_.musical.subdivisionsPerBeat = std::clamp( subdivisionsPerBeat, 1u, 16u );
		clocks_.musical.recomputeDerived();
	}
	[[nodiscard]] const TemporalMultiClockState& clocks() const noexcept { return clocks_; }

	[[nodiscard]] bool didShotTimeCrossEvent( double tEvent ) const noexcept {
		if ( !std::isfinite( tEvent ) || tEvent < 0.0 ) {
			return false;
		}
		const double prev = prevShotTimeSec_;
		const double cur = clocks_.shotTimelineSec;
		if ( !hasSteppedShotOnce_ || scrubbedShotTimeThisFrame_ ) {
			if ( std::abs( prev - tEvent ) <= 1e-6 || std::abs( cur - tEvent ) <= 1e-6 ) {
				return true;
			}
		}
		if ( clocks_.playbackMode == TimelinePlaybackMode::Playing ) {
			if ( shotWrappedForwardThisFrame_ && clocks_.shotDurationSec > 1e-6 ) {
				return ( tEvent > prev && tEvent <= clocks_.shotDurationSec + 1e-9 ) ||
					   ( tEvent >= -1e-9 && tEvent <= cur );
			}
			return prev < tEvent && cur >= tEvent;
		}
		if ( clocks_.playbackMode == TimelinePlaybackMode::Reversed ) {
			if ( shotWrappedReverseThisFrame_ && clocks_.shotDurationSec > 1e-6 ) {
				return ( tEvent >= -1e-9 && tEvent < prev ) ||
					   ( tEvent >= cur && tEvent <= clocks_.shotDurationSec + 1e-9 );
			}
			return prev > tEvent && cur <= tEvent;
		}
		return false;
	}

	// Predictive Look-Ahead Event Horizon (Zero Allocation)
	[[nodiscard]] uint32_t
	predictHorizon( double lookAheadSec, std::span<PredictivePrefetchDirective> outDirectives ) const noexcept {
		if ( !enabled_ || !std::isfinite( lookAheadSec ) || lookAheadSec < 0.0 || outDirectives.empty() ) {
			return 0u;
		}
		uint32_t emitted = 0u;
		auto emit = [&]( const PredictivePrefetchDirective& d ) noexcept {
			if ( emitted < static_cast<uint32_t>( outDirectives.size() ) ) {
				outDirectives[emitted++] = d;
			}
		};

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( masterCues_.size() ); ++i ) {
			const MasterCueDesc& cue = masterCues_[i];
			if ( cue.enabled == 0u || cue.scheduledShotTimeSec < 0.0 ) {
				continue;
			}
			// If this cue is already armed on the musical grid, its exact musical countdown is emitted below.
			bool alreadyArmedMusical = false;
			for ( const auto& ac : activeMasterCues_ ) {
				if ( ac.armedWaitingForGrid != 0u && ac.cueIndex == i ) {
					alreadyArmedMusical = true;
					break;
				}
			}
			if ( alreadyArmedMusical ) {
				continue;
			}

			const double tEvent = cue.scheduledShotTimeSec;
			double delta = tEvent - clocks_.shotTimelineSec;
			if ( clocks_.playbackMode == TimelinePlaybackMode::Reversed ) {
				delta = clocks_.shotTimelineSec - tEvent;
				if ( delta < 0.0 && clocks_.loopShotTimeline != 0u && clocks_.shotDurationSec > 1e-6 &&
					 tEvent <= clocks_.shotDurationSec + 1e-9 ) {
					delta = clocks_.shotTimelineSec + ( clocks_.shotDurationSec - tEvent );
				}
			} else if ( delta < 0.0 && clocks_.loopShotTimeline != 0u && clocks_.shotDurationSec > 1e-6 &&
						tEvent <= clocks_.shotDurationSec + 1e-9 ) {
				delta = ( clocks_.shotDurationSec - clocks_.shotTimelineSec ) + tEvent;
			}

			const bool crossed = didShotTimeCrossEvent( tEvent );
			const bool isExactCutFrame = ( cue.quantizeGrid == QuantizeGrid::Immediate ) && crossed;
			const bool inLookAheadWindow = ( delta >= 0.0 && delta <= lookAheadSec + 1e-5 );
			if ( !isExactCutFrame && !inLookAheadWindow ) {
				continue;
			}
			const double timeUntil = isExactCutFrame ? 0.0 : std::max( 0.0, delta );

			if ( cue.destinationChunkId != 0ull ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::PrefetchWorldChunkAndMips,
												   isExactCutFrame ? uint8_t( 1u ) : uint8_t( 0u ),
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   0u,
												   0.0f,
												   timeUntil } );
			}
			if ( cue.requiredPsoMask != 0u ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::PrewarmShaderPso,
												   isExactCutFrame ? uint8_t( 1u ) : uint8_t( 0u ),
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   cue.requiredPsoMask,
												   0.0f,
												   timeUntil } );
			}
			if ( cue.isHardCut != 0u ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::FlushTemporalAndGiHistory,
												   isExactCutFrame ? uint8_t( 1u ) : uint8_t( 0u ),
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   0u,
												   0.0f,
												   timeUntil } );
			}
			if ( cue.targetFramePacerFps > 0.0f ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::TransitionFramePacer,
												   isExactCutFrame ? uint8_t( 1u ) : uint8_t( 0u ),
												   {},
												   cue.cueId,
												   0ull,
												   Vec3f{},
												   0u,
												   cue.targetFramePacerFps,
												   timeUntil } );
			}
		}

		// Also include armed musical-quantized cues awaiting beat/bar fire.
		const double sr = static_cast<double>( std::max( clocks_.musical.sampleRateHz, 1u ) );
		for ( const auto& ac : activeMasterCues_ ) {
			if ( ac.armedWaitingForGrid == 0u || ac.cueIndex >= static_cast<uint32_t>( masterCues_.size() ) ) {
				continue;
			}
			const MasterCueDesc& cue = masterCues_[ac.cueIndex];
			const double deltaSec =
				( ac.scheduledFireSample > clocks_.musical.samplePosition )
					? static_cast<double>( ac.scheduledFireSample - clocks_.musical.samplePosition ) / sr
					: 0.0;
			if ( deltaSec > lookAheadSec ) {
				continue;
			}
			if ( cue.destinationChunkId != 0ull ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::PrefetchWorldChunkAndMips,
												   0u,
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   0u,
												   0.0f,
												   deltaSec } );
			}
			if ( cue.requiredPsoMask != 0u ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::PrewarmShaderPso,
												   0u,
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   cue.requiredPsoMask,
												   0.0f,
												   deltaSec } );
			}
			if ( cue.isHardCut != 0u ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::FlushTemporalAndGiHistory,
												   0u,
												   {},
												   cue.cueId,
												   cue.destinationChunkId,
												   cue.destinationPosCm,
												   0u,
												   0.0f,
												   deltaSec } );
			}
			if ( cue.targetFramePacerFps > 0.0f ) {
				emit( PredictivePrefetchDirective{ PrefetchDirectiveKind::TransitionFramePacer,
												   0u,
												   {},
												   cue.cueId,
												   0ull,
												   Vec3f{},
												   0u,
												   cue.targetFramePacerFps,
												   deltaSec } );
			}
		}

		return emitted;
	}

	[[nodiscard]] std::span<const PredictivePrefetchDirective> lastFrameHorizonDirectives() const noexcept {
		return std::span<const PredictivePrefetchDirective>( horizonDirectives_.data(),
															 horizonDirectives_.size() );
	}

	// Safety Governor, Remote Desk, VM Bridge, A/B Profile, Take Recorder
	void setSafetyProfile( const SafetyGovernorProfile& profile ) noexcept {
		const SafetyGovernorProfile defaults{};
		safetyProfile_ = SafetyGovernorProfile{};
		// Hard ITU-R BT.1702 / WCAG 2.3.1 upper bound cannot be raised above 3.0 flashes/sec.
		safetyProfile_.maxFlashesPerSec = std::isfinite( profile.maxFlashesPerSec )
											  ? clampF( profile.maxFlashesPerSec, 0.5f, 3.0f )
											  : defaults.maxFlashesPerSec;
		safetyProfile_.flashLuminanceDeltaThreshold =
			std::isfinite( profile.flashLuminanceDeltaThreshold )
				? clampF( profile.flashLuminanceDeltaThreshold, 0.02f, 0.5f )
				: defaults.flashLuminanceDeltaThreshold;
		safetyProfile_.maxAudioPeakSplDb = std::isfinite( profile.maxAudioPeakSplDb )
											   ? clampF( profile.maxAudioPeakSplDb, 60.0f, 105.0f )
											   : defaults.maxAudioPeakSplDb;
		safetyProfile_.reducedMotionMaxDutchRollDeg =
			std::isfinite( profile.reducedMotionMaxDutchRollDeg )
				? clampF( profile.reducedMotionMaxDutchRollDeg, 0.0f, 30.0f )
				: defaults.reducedMotionMaxDutchRollDeg;
		safetyProfile_.reducedMotionMaxFovWarpDelta =
			std::isfinite( profile.reducedMotionMaxFovWarpDelta )
				? clampF( profile.reducedMotionMaxFovWarpDelta, 0.0f, 0.5f )
				: defaults.reducedMotionMaxFovWarpDelta;
		safetyProfile_.reducedMotionMaxTrauma01 = std::isfinite( profile.reducedMotionMaxTrauma01 )
													  ? clampF( profile.reducedMotionMaxTrauma01, 0.0f, 1.0f )
													  : defaults.reducedMotionMaxTrauma01;
		safetyProfile_.cvdStrength01 =
			std::isfinite( profile.cvdStrength01 ) ? clamp01( profile.cvdStrength01 ) : defaults.cvdStrength01;
		switch ( profile.cvdMode ) {
			case CvdAccessibilityMode::None:
			case CvdAccessibilityMode::Protanopia:
			case CvdAccessibilityMode::Deuteranopia:
			case CvdAccessibilityMode::Tritanopia:
				safetyProfile_.cvdMode = profile.cvdMode;
				break;
			default:
				safetyProfile_.cvdMode = CvdAccessibilityMode::None;
				break;
		}
		userReducedMotionFloor_ = ( profile.reducedMotionEnabled != 0u );
		safetyProfile_.reducedMotionEnabled =
			( userReducedMotionFloor_ || remoteReducedMotionRequested_ ) ? 1u : 0u;
	}
	[[nodiscard]] const SafetyGovernorProfile& safetyProfile() const noexcept { return safetyProfile_; }
	[[nodiscard]] const SafetyGovernorTelemetry& safetyTelemetry() const noexcept { return safetyTelemetry_; }

	[[nodiscard]] static bool parseRemoteCommandText( std::string_view text,
													  RemoteShowControlCommand& out ) noexcept {
		out = RemoteShowControlCommand{};
		std::array<std::string_view, 3> tokens{};
		size_t tokCount = 0u;
		size_t i = 0u;
		while ( i < text.size() ) {
			while ( i < text.size() &&
					( text[i] == ' ' || text[i] == '\t' || text[i] == '\r' || text[i] == '\n' ) ) {
				++i;
			}
			if ( i >= text.size() ) {
				break;
			}
			if ( tokCount >= tokens.size() ) {
				return false;
			}
			const size_t start = i;
			while ( i < text.size() && text[i] != ' ' && text[i] != '\t' && text[i] != '\r' &&
					text[i] != '\n' ) {
				++i;
			}
			tokens[tokCount++] = text.substr( start, i - start );
		}
		if ( tokCount == 0u ) {
			return false;
		}
		const std::string_view verb = tokens[0];
		if ( verb == "SET_PARAM" && tokCount == 3u ) {
			uint32_t paramIdx = 0u;
			float val = 0.0f;
			if ( !detail::parseStackUint32( tokens[1], paramIdx ) || paramIdx >= kAutomationParamCount ||
				 !detail::parseStackFloat( tokens[2], val ) ) {
				return false;
			}
			out.kind = RemoteCommandKind::SetParamOverride;
			out.param = static_cast<AutomationParamId>( paramIdx );
			out.value = val;
			out.blendMode = BlendMode::Override;
			out.priority = 220;
			return true;
		}
		if ( verb == "CLEAR_PARAM" && tokCount == 2u ) {
			uint32_t paramIdx = 0u;
			if ( !detail::parseStackUint32( tokens[1], paramIdx ) || paramIdx >= kAutomationParamCount ) {
				return false;
			}
			out.kind = RemoteCommandKind::ClearParamOverride;
			out.param = static_cast<AutomationParamId>( paramIdx );
			return true;
		}
		if ( verb == "CLEAR_OVERRIDES" && tokCount == 1u ) {
			out.kind = RemoteCommandKind::ClearAllOverrides;
			return true;
		}
		if ( verb == "FIRE_CUE" && tokCount == 2u ) {
			uint32_t cueId = 0u;
			if ( !detail::parseStackUint32( tokens[1], cueId ) ) {
				return false;
			}
			out.kind = RemoteCommandKind::FireMasterCue;
			out.targetId = cueId;
			return true;
		}
		if ( verb == "INTERRUPT_CUE" && tokCount == 2u ) {
			uint32_t cueId = 0u;
			if ( !detail::parseStackUint32( tokens[1], cueId ) ) {
				return false;
			}
			out.kind = RemoteCommandKind::InterruptMasterCue;
			out.targetId = cueId;
			return true;
		}
		if ( verb == "SCRUB" && tokCount == 2u ) {
			double sec = 0.0;
			if ( !detail::parseStackDouble( tokens[1], sec ) || sec < 0.0 ) {
				return false;
			}
			out.kind = RemoteCommandKind::ScrubShotTime;
			out.timeSec = sec;
			return true;
		}
		if ( verb == "TIME_SCALE" && tokCount == 2u ) {
			float scale = 1.0f;
			if ( !detail::parseStackFloat( tokens[1], scale ) || scale < 0.0f ) {
				return false;
			}
			out.kind = RemoteCommandKind::SetTimeScale;
			out.value = scale;
			return true;
		}
		if ( verb == "AB_BLEND" && tokCount == 2u ) {
			float blend = 0.0f;
			if ( !detail::parseStackFloat( tokens[1], blend ) ) {
				return false;
			}
			out.kind = RemoteCommandKind::SetAbProfileBlend;
			out.value = blend;
			return true;
		}
		return false;
	}

	bool enqueueRemoteCommand( const RemoteShowControlCommand& cmd ) noexcept {
		if ( !enabled_ || remoteCommandQueue_.size() >= config_.capacities.maxRemoteOverrides ) {
			return false;
		}
		remoteCommandQueue_.push_back( cmd );
		return true;
	}

	bool applyRemoteCommandImmediate( const RemoteShowControlCommand& cmd ) noexcept {
		if ( !enabled_ || cmd.kind == RemoteCommandKind::None ) {
			return false;
		}
		applyRemoteCommandInternal( cmd );
		return true;
	}

	[[nodiscard]] VmBridgeStatus submitVmProposal( const VmSignalProposal& proposal ) noexcept {
		if ( !enabled_ || !config_.vmBridge.enabled ) {
			return VmBridgeStatus::Disabled;
		}
		const uint32_t requiredCap = static_cast<uint32_t>( VmAutomationCap::WriteAutomationSignal );
		if ( ( proposal.capabilityMask & requiredCap ) == 0u ||
			 ( proposal.capabilityMask & config_.vmBridge.allowedCapabilityMask ) != proposal.capabilityMask ) {
			return VmBridgeStatus::CapabilityDenied;
		}
		if ( static_cast<size_t>( proposal.param ) >= kAutomationParamCount ||
			 !isValidBlendMode( proposal.blendMode ) ) {
			return VmBridgeStatus::InvalidParam;
		}
		if ( isVmBlockedEngineControlParam( proposal.param ) ) {
			return VmBridgeStatus::CapabilityDenied;
		}
		if ( !std::isfinite( proposal.value ) || !std::isfinite( proposal.weight ) ) {
			return VmBridgeStatus::NonFiniteRejected;
		}
		if ( proposal.weight < 0.0f || proposal.weight > 1.0f ) {
			return VmBridgeStatus::InvalidParam;
		}
		const uint32_t cost = std::max( proposal.gasCost, 1u );
		if ( vmGasConsumedFrame_ > config_.vmBridge.gasBudgetPerFrame ||
			 cost > config_.vmBridge.gasBudgetPerFrame - vmGasConsumedFrame_ ) {
			return VmBridgeStatus::OutOfGas;
		}
		if ( vmProposals_.size() >= config_.capacities.maxVmProposalsPerFrame ) {
			return VmBridgeStatus::QueueFull;
		}
		VmSignalProposal sanitized = proposal;
		sanitized.priority = std::clamp( proposal.priority, -150, 150 );
		const AutomationParamTraits tr = automationParamTraits( proposal.param );
		if ( sanitized.blendMode == BlendMode::Additive ) {
			const float span = std::max( tr.maxValue - tr.minValue, 0.0f );
			sanitized.value = clampF( proposal.value, -span, span );
		} else if ( sanitized.blendMode == BlendMode::Multiply ) {
			sanitized.value = clampF( proposal.value, 0.0f, 4.0f );
		} else {
			sanitized.value = clampF( proposal.value, tr.minValue, tr.maxValue );
		}
		sanitized.weight = clamp01( proposal.weight );
		vmGasConsumedFrame_ += cost;
		vmProposals_.push_back( sanitized );
		return VmBridgeStatus::Ok;
	}

	void setAbProfileSpec( const AbAutomationProfileSpec& spec ) noexcept { abProfile_ = spec; }
	[[nodiscard]] const AbAutomationProfileSpec& abProfileSpec() const noexcept { return abProfile_; }

	void beginTakeRecording() noexcept {
		if ( !enabled_ ) {
			return;
		}
		takeFrames_.clear();
		takeRecordingActive_ = true;
	}

	void endTakeRecording() noexcept { takeRecordingActive_ = false; }

	[[nodiscard]] uint32_t recordedTakeFrameCount() const noexcept {
		return static_cast<uint32_t>( takeFrames_.size() );
	}

	[[nodiscard]] bool replayTakeFrame( uint32_t idx, AutomationTakeFrame& outFrame ) const noexcept {
		if ( idx >= static_cast<uint32_t>( takeFrames_.size() ) ) {
			return false;
		}
		outFrame = takeFrames_[idx];
		return true;
	}

	[[nodiscard]] bool scrubTakeToTime( double shotTimeSec, AutomationTakeFrame& outFrame ) const noexcept {
		if ( takeFrames_.empty() || !std::isfinite( shotTimeSec ) ) {
			return false;
		}
		uint32_t bestIdx = 0u;
		double bestErr = std::abs( takeFrames_[0].shotTimeSec - shotTimeSec );
		for ( uint32_t i = 1u; i < static_cast<uint32_t>( takeFrames_.size() ); ++i ) {
			const double err = std::abs( takeFrames_[i].shotTimeSec - shotTimeSec );
			if ( err < bestErr ) {
				bestErr = err;
				bestIdx = i;
			}
		}
		outFrame = takeFrames_[bestIdx];
		return true;
	}

	// GGPO Rollback Snapshot & AtomicSaveJournal Persistence Delta
	[[nodiscard]] static constexpr bool
	isRollbackSnapshotTruncated( const AutomationRollbackSnapshot& snap ) noexcept {
		return ( snap.flags & kRollbackFlagAnyTruncatedMask ) != 0u;
	}

	[[nodiscard]] static constexpr bool
	isPersistenceDeltaTruncated( const AutomationPersistenceDelta& delta ) noexcept {
		return ( delta.flags & kPersistenceFlagAnyTruncatedMask ) != 0u;
	}

	[[nodiscard]] bool supportsLosslessRollback() const noexcept {
		uint32_t activeRemotes = 0u;
		for ( const auto& ov : remoteOverrides_ ) {
			if ( ov.active != 0u ) {
				++activeRemotes;
			}
		}
		return volumePrevActive_.size() <= kMaxRollbackVolumes &&
			   markerPrevCrossed_.size() <= kMaxRollbackMarkers &&
			   markerOneShotFired_.size() <= kMaxRollbackMarkers &&
			   triggerRules_.size() <= kMaxRollbackTriggers &&
			   activeTriggerActions_.size() <= kMaxRollbackActiveActions &&
			   effectRouteStates_.size() <= kMaxRollbackEffectRoutes &&
			   duckerEnvelopes_.size() <= kMaxRollbackDuckers &&
			   goalSeekerStates_.size() <= kMaxRollbackGoalSeekers &&
			   activeMasterCues_.size() <= kMaxRollbackActiveCues &&
			   activeRemotes <= kMaxRollbackRemoteOverrides;
	}

	[[nodiscard]] bool supportsLosslessPersistence() const noexcept {
		return triggerOneShotFired_.size() <= kMaxPersistenceOneShotBits &&
			   markerOneShotFired_.size() <= kMaxPersistenceOneShotBits;
	}

	// Returns true if the complete runtime state fit losslessly inside AutomationRollbackSnapshot;
	// returns false and sets explicit per-domain kRollbackFlagTruncated* bits in out.flags otherwise.
	bool captureRollbackSnapshot( AutomationRollbackSnapshot& out ) const noexcept {
		out = AutomationRollbackSnapshot{};
		out.magic = kRollbackSnapshotMagic;
		out.version = kRollbackSnapshotVersion;
		out.frameIndex = frameIndex_;
		out.totalSimTimeSec = totalSimTimeSec_;
		out.clocks = clocks_;
		out.prevShotTimeSec = prevShotTimeSec_;

		uint16_t truncationFlags = 0u;
		if ( volumePrevActive_.size() > kMaxRollbackVolumes ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedVolumes );
		}
		for ( size_t i = 0u; i < std::min<size_t>( volumePrevActive_.size(), kMaxRollbackVolumes ); ++i ) {
			if ( volumePrevActive_[i] != 0u ) {
				out.volumePrevActiveBits |= ( uint64_t( 1u ) << i );
			}
		}
		if ( markerPrevCrossed_.size() > kMaxRollbackMarkers ||
			 markerOneShotFired_.size() > kMaxRollbackMarkers ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedMarkers );
		}
		for ( size_t i = 0u; i < std::min<size_t>( markerPrevCrossed_.size(), kMaxRollbackMarkers ); ++i ) {
			if ( markerPrevCrossed_[i] != 0u ) {
				out.markerPrevCrossedBits |= ( uint64_t( 1u ) << i );
			}
			if ( markerOneShotFired_[i] != 0u ) {
				out.markerOneShotFiredBits |= ( uint64_t( 1u ) << i );
			}
		}
		if ( triggerRules_.size() > kMaxRollbackTriggers ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedTriggers );
		}
		for ( size_t i = 0u; i < std::min<size_t>( triggerRules_.size(), kMaxRollbackTriggers ); ++i ) {
			if ( triggerOneShotFired_[i] != 0u ) {
				out.triggerOneShotFiredBits |= ( uint64_t( 1u ) << i );
			}
			if ( triggerSchmittLatched_[i] != 0u ) {
				out.triggerSchmittLatchedBits |= ( uint64_t( 1u ) << i );
			}
			out.triggerCooldownSec[i] = triggerCooldownRemaining_[i];
		}

		if ( activeTriggerActions_.size() > kMaxRollbackActiveActions ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedActiveActions );
		}
		out.activeTriggerActionCount = static_cast<uint32_t>(
			std::min<size_t>( activeTriggerActions_.size(), kMaxRollbackActiveActions ) );
		for ( uint32_t i = 0u; i < out.activeTriggerActionCount; ++i ) {
			out.activeTriggerActions[i] = activeTriggerActions_[i];
		}
		if ( effectRouteStates_.size() > kMaxRollbackEffectRoutes ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedEffectRoutes );
		}
		for ( size_t i = 0u; i < std::min<size_t>( effectRouteStates_.size(), kMaxRollbackEffectRoutes );
			  ++i ) {
			out.routeStates[i] = effectRouteStates_[i];
		}
		if ( duckerEnvelopes_.size() > kMaxRollbackDuckers ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedDuckers );
		}
		for ( size_t i = 0u; i < std::min<size_t>( duckerEnvelopes_.size(), kMaxRollbackDuckers ); ++i ) {
			out.duckerEnvelopes[i] = duckerEnvelopes_[i];
		}
		if ( goalSeekerStates_.size() > kMaxRollbackGoalSeekers ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedGoalSeekers );
		}
		for ( size_t i = 0u; i < std::min<size_t>( goalSeekerStates_.size(), kMaxRollbackGoalSeekers ); ++i ) {
			out.goalSeekerStates[i] = goalSeekerStates_[i];
		}
		if ( activeMasterCues_.size() > kMaxRollbackActiveCues ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedActiveCues );
		}
		out.activeCueCount =
			static_cast<uint32_t>( std::min<size_t>( activeMasterCues_.size(), kMaxRollbackActiveCues ) );
		for ( uint32_t i = 0u; i < out.activeCueCount; ++i ) {
			out.activeCues[i] = activeMasterCues_[i];
		}
		out.pupilDiameterMm = pupilDiameterMm_;
		out.hitStopRemainingMs = hitStopRemainingMs_;
		out.lastFiredCueId = lastFiredCueId_;
		out.accumulatedDecaySec = accumulatedDecaySec_;
		out.prevTrackArcLengthCm = prevTrackArcLengthCm_;
		out.prevNormalizedTrackU = prevNormalizedTrackU_;
		out.lastFiredCueSampleDrift = lastFiredCueSampleDrift_;
		out.activeAttentionActorId = activeAttentionActorId_;
		out.hasPrevTrackSample = hasPrevTrackSample_ ? 1u : 0u;
		out.hasSteppedShotOnce = hasSteppedShotOnce_ ? 1u : 0u;
		out.scrubbedShotTimeThisFrame = scrubbedShotTimeThisFrame_ ? 1u : 0u;
		out.remoteReducedMotionRequested = remoteReducedMotionRequested_ ? 1u : 0u;
		out.activeAttentionPosCm = activeAttentionPosCm_;
		out.lastBlastImpulseDir = lastBlastImpulseDir_;
		out.abProfileBlend01 = abProfile_.blend01;
		out.lastWetness01 = lastWetness01_;
		out.lastOceanBeaufort = lastOceanBeaufort_;
		out.lastPowerGridVoltage01 = lastPowerGridVoltage01_;
		out.remoteOverrideCount = 0u;
		for ( const auto& ov : remoteOverrides_ ) {
			if ( ov.active != 0u ) {
				if ( out.remoteOverrideCount < kMaxRollbackRemoteOverrides ) {
					out.remoteOverrides[out.remoteOverrideCount++] = ov;
				} else {
					truncationFlags =
						static_cast<uint16_t>( truncationFlags | kRollbackFlagTruncatedRemoteOverrides );
				}
			}
		}
		out.flags = truncationFlags;
		out.safetyState = safetyState_;
		out.resolvedParams = resolvedParams_;
		out.checksumFnv64 = computeSnapshotChecksum( out );
		return truncationFlags == 0u;
	}

	[[nodiscard]] bool restoreRollbackSnapshot( const AutomationRollbackSnapshot& snap ) noexcept {
		if ( !enabled_ || snap.magic != kRollbackSnapshotMagic || snap.version != kRollbackSnapshotVersion ) {
			return false;
		}
		if ( isRollbackSnapshotTruncated( snap ) ) {
			return false;
		}
		if ( volumePrevActive_.size() > kMaxRollbackVolumes ||
			 markerPrevCrossed_.size() > kMaxRollbackMarkers ||
			 markerOneShotFired_.size() > kMaxRollbackMarkers ||
			 triggerRules_.size() > kMaxRollbackTriggers ||
			 effectRouteStates_.size() > kMaxRollbackEffectRoutes ||
			 duckerEnvelopes_.size() > kMaxRollbackDuckers ||
			 goalSeekerStates_.size() > kMaxRollbackGoalSeekers ) {
			return false;
		}
		if ( snap.activeTriggerActionCount > kMaxRollbackActiveActions ||
			 snap.activeTriggerActionCount > config_.capacities.maxActiveTriggerActions ||
			 snap.activeCueCount > kMaxRollbackActiveCues ||
			 snap.activeCueCount > config_.capacities.maxActiveMasterCues ||
			 snap.remoteOverrideCount > kMaxRollbackRemoteOverrides ||
			 snap.remoteOverrideCount > config_.capacities.maxRemoteOverrides ||
			 snap.safetyState.ringHead >= kMaxSafetyFlashTimestamps ||
			 snap.safetyState.ringCount > kMaxSafetyFlashTimestamps ) {
			return false;
		}
		if ( !std::isfinite( snap.totalSimTimeSec ) || !std::isfinite( snap.clocks.shotTimelineSec ) ||
			 !std::isfinite( snap.clocks.worldTimeOfDayHours ) || !std::isfinite( snap.prevShotTimeSec ) ) {
			return false;
		}
		for ( uint32_t i = 0u; i < snap.remoteOverrideCount; ++i ) {
			const RemoteParamOverride& ov = snap.remoteOverrides[i];
			if ( static_cast<size_t>( ov.param ) >= kAutomationParamCount || !std::isfinite( ov.value ) ||
				 !isValidBlendMode( ov.blendMode ) ) {
				return false;
			}
		}
		if ( computeSnapshotChecksum( snap ) != snap.checksumFnv64 ) {
			return false;
		}
		frameIndex_ = snap.frameIndex;
		totalSimTimeSec_ = snap.totalSimTimeSec;
		clocks_ = snap.clocks;
		prevShotTimeSec_ = snap.prevShotTimeSec;

		for ( size_t i = 0u; i < volumePrevActive_.size(); ++i ) {
			volumePrevActive_[i] = ( ( snap.volumePrevActiveBits >> i ) & 1ull ) != 0ull ? 1u : 0u;
		}
		for ( size_t i = 0u; i < markerPrevCrossed_.size(); ++i ) {
			markerPrevCrossed_[i] = ( ( snap.markerPrevCrossedBits >> i ) & 1ull ) != 0ull ? 1u : 0u;
			markerOneShotFired_[i] = ( ( snap.markerOneShotFiredBits >> i ) & 1ull ) != 0ull ? 1u : 0u;
		}
		for ( size_t i = 0u; i < triggerRules_.size(); ++i ) {
			triggerOneShotFired_[i] = ( ( snap.triggerOneShotFiredBits >> i ) & 1ull ) != 0ull ? 1u : 0u;
			triggerSchmittLatched_[i] = ( ( snap.triggerSchmittLatchedBits >> i ) & 1ull ) != 0ull ? 1u : 0u;
			triggerCooldownRemaining_[i] = snap.triggerCooldownSec[i];
		}

		activeTriggerActions_.clear();
		for ( uint32_t i = 0u; i < snap.activeTriggerActionCount; ++i ) {
			activeTriggerActions_.push_back( snap.activeTriggerActions[i] );
		}
		for ( size_t i = 0u; i < effectRouteStates_.size(); ++i ) {
			effectRouteStates_[i] = snap.routeStates[i];
		}
		for ( size_t i = 0u; i < duckerEnvelopes_.size(); ++i ) {
			duckerEnvelopes_[i] = snap.duckerEnvelopes[i];
		}
		for ( size_t i = 0u; i < goalSeekerStates_.size(); ++i ) {
			goalSeekerStates_[i] = snap.goalSeekerStates[i];
		}
		activeMasterCues_.clear();
		for ( uint32_t i = 0u; i < snap.activeCueCount; ++i ) {
			activeMasterCues_.push_back( snap.activeCues[i] );
		}
		remoteOverrides_.clear();
		for ( uint32_t i = 0u; i < snap.remoteOverrideCount; ++i ) {
			if ( snap.remoteOverrides[i].active != 0u ) {
				remoteOverrides_.push_back( snap.remoteOverrides[i] );
			}
		}
		pupilDiameterMm_ = snap.pupilDiameterMm;
		hitStopRemainingMs_ = snap.hitStopRemainingMs;
		lastFiredCueId_ = snap.lastFiredCueId;
		accumulatedDecaySec_ = snap.accumulatedDecaySec;
		prevTrackArcLengthCm_ = snap.prevTrackArcLengthCm;
		prevNormalizedTrackU_ = snap.prevNormalizedTrackU;
		lastFiredCueSampleDrift_ = snap.lastFiredCueSampleDrift;
		activeAttentionActorId_ = snap.activeAttentionActorId;
		hasPrevTrackSample_ = ( snap.hasPrevTrackSample != 0u );
		hasSteppedShotOnce_ = ( snap.hasSteppedShotOnce != 0u );
		scrubbedShotTimeThisFrame_ = ( snap.scrubbedShotTimeThisFrame != 0u );
		shotWrappedForwardThisFrame_ = false;
		shotWrappedReverseThisFrame_ = false;
		remoteReducedMotionRequested_ = ( snap.remoteReducedMotionRequested != 0u );
		safetyProfile_.reducedMotionEnabled =
			( userReducedMotionFloor_ || remoteReducedMotionRequested_ ) ? 1u : 0u;
		activeAttentionPosCm_ = snap.activeAttentionPosCm;
		lastBlastImpulseDir_ = snap.lastBlastImpulseDir;
		abProfile_.blend01 = clamp01( snap.abProfileBlend01 );
		lastWetness01_ = clamp01( snap.lastWetness01 );
		lastOceanBeaufort_ = clampF( snap.lastOceanBeaufort, 0.0f, 12.0f );
		lastPowerGridVoltage01_ = clampF( snap.lastPowerGridVoltage01, 0.0f, 1.2f );
		safetyState_ = snap.safetyState;
		resolvedParams_ = snap.resolvedParams;
		lastStateChecksum_ = snap.checksumFnv64;
		pendingEvents_.clear();
		remoteCommandQueue_.clear();
		vmProposals_.clear();
		vmGasConsumedFrame_ = 0u;
		return true;
	}

	[[nodiscard]] uint64_t computeStateChecksum() const noexcept {
		AutomationRollbackSnapshot tmp{};
		(void)captureRollbackSnapshot( tmp );
		return tmp.checksumFnv64;
	}

	bool setPersistentBlackboard( uint64_t keyHash, float value ) noexcept {
		if ( !std::isfinite( value ) || keyHash == 0ull ) {
			return false;
		}
		for ( uint32_t i = 0u; i < blackboardCount_; ++i ) {
			if ( blackboard_[i].keyHash == keyHash ) {
				blackboard_[i].value = value;
				return true;
			}
		}
		if ( blackboardCount_ >= kMaxPersistenceBlackboardEntries ) {
			return false;
		}
		blackboard_[blackboardCount_++] = PersistenceBlackboardEntry{ keyHash, value, 1u };
		return true;
	}

	[[nodiscard]] bool getPersistentBlackboard( uint64_t keyHash, float& outValue ) const noexcept {
		for ( uint32_t i = 0u; i < blackboardCount_; ++i ) {
			if ( blackboard_[i].keyHash == keyHash ) {
				outValue = blackboard_[i].value;
				return true;
			}
		}
		return false;
	}

	// Returns true if all one-shot trigger/marker bits fit losslessly in the 256-bit wire payload;
	// returns false and sets kPersistenceFlagTruncated* bits in out.flags (covered by checksum) otherwise.
	bool exportPersistenceDelta( AutomationPersistenceDelta& out ) const noexcept {
		out = AutomationPersistenceDelta{};
		out.magic = kPersistenceWireMagic;
		out.version = kPersistenceWireVersion;
		uint16_t truncationFlags = 0u;
		if ( triggerOneShotFired_.size() > kMaxPersistenceOneShotBits ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kPersistenceFlagTruncatedTriggers );
		}
		if ( markerOneShotFired_.size() > kMaxPersistenceOneShotBits ) {
			truncationFlags = static_cast<uint16_t>( truncationFlags | kPersistenceFlagTruncatedMarkers );
		}
		out.flags = truncationFlags;
		for ( size_t i = 0u; i < std::min<size_t>( triggerOneShotFired_.size(), kMaxPersistenceOneShotBits );
			  ++i ) {
			if ( triggerOneShotFired_[i] != 0u ) {
				out.oneShotTriggerFiredBits[i / 64u] |= ( uint64_t( 1u ) << ( i % 64u ) );
			}
		}
		for ( size_t i = 0u; i < std::min<size_t>( markerOneShotFired_.size(), kMaxPersistenceOneShotBits );
			  ++i ) {
			if ( markerOneShotFired_[i] != 0u ) {
				out.oneShotMarkerFiredBits[i / 64u] |= ( uint64_t( 1u ) << ( i % 64u ) );
			}
		}
		out.worldTimeOfDayHours = clocks_.worldTimeOfDayHours;
		out.accumulatedDecaySec = accumulatedDecaySec_;
		out.savedWetness01 = lastWetness01_;
		out.savedOceanBeaufort = lastOceanBeaufort_;
		out.savedPowerGridVoltage01 = lastPowerGridVoltage01_;
		out.blackboardCount = blackboardCount_;
		out.blackboard = blackboard_;
		std::array<uint8_t, kPersistenceDeltaWireBytes> wire{};
		(void)serializePersistenceDelta( out, wire );
		out.checksumFnv64 = detail::readLe64( wire.data() + ( kPersistenceDeltaWireBytes - 8u ) );
		return truncationFlags == 0u;
	}

	[[nodiscard]] bool importPersistenceDelta( const AutomationPersistenceDelta& delta ) noexcept {
		if ( !enabled_ || delta.magic != kPersistenceWireMagic || delta.version != kPersistenceWireVersion ||
			 delta.blackboardCount > kMaxPersistenceBlackboardEntries ) {
			return false;
		}
		if ( isPersistenceDeltaTruncated( delta ) ||
			 triggerOneShotFired_.size() > kMaxPersistenceOneShotBits ||
			 markerOneShotFired_.size() > kMaxPersistenceOneShotBits ) {
			return false;
		}
		if ( !std::isfinite( delta.worldTimeOfDayHours ) || !std::isfinite( delta.accumulatedDecaySec ) ||
			 !std::isfinite( delta.savedWetness01 ) || !std::isfinite( delta.savedOceanBeaufort ) ||
			 !std::isfinite( delta.savedPowerGridVoltage01 ) ) {
			return false;
		}
		for ( uint32_t i = 0u; i < delta.blackboardCount; ++i ) {
			if ( !std::isfinite( delta.blackboard[i].value ) ) {
				return false;
			}
		}
		if ( delta.checksumFnv64 != 0ull ) {
			std::array<uint8_t, kPersistenceDeltaWireBytes> wire{};
			if ( serializePersistenceDelta( delta, wire ) != kPersistenceDeltaWireBytes ) {
				return false;
			}
			const uint64_t computedChecksum =
				detail::readLe64( wire.data() + ( kPersistenceDeltaWireBytes - 8u ) );
			if ( computedChecksum != delta.checksumFnv64 ) {
				return false;
			}
		}
		for ( size_t i = 0u; i < triggerOneShotFired_.size(); ++i ) {
			triggerOneShotFired_[i] =
				( ( delta.oneShotTriggerFiredBits[i / 64u] >> ( i % 64u ) ) & 1ull ) != 0ull ? 1u : 0u;
		}
		for ( size_t i = 0u; i < markerOneShotFired_.size(); ++i ) {
			markerOneShotFired_[i] =
				( ( delta.oneShotMarkerFiredBits[i / 64u] >> ( i % 64u ) ) & 1ull ) != 0ull ? 1u : 0u;
		}
		setWorldTimeOfDayHours( delta.worldTimeOfDayHours, clocks_.worldTimeOfDayRateHoursPerSec );
		accumulatedDecaySec_ = std::max( delta.accumulatedDecaySec, 0.0 );
		lastWetness01_ = clamp01( delta.savedWetness01 );
		lastOceanBeaufort_ = clampF( delta.savedOceanBeaufort, 0.0f, 12.0f );
		lastPowerGridVoltage01_ = clampF( delta.savedPowerGridVoltage01, 0.0f, 1.2f );
		blackboard_.fill( PersistenceBlackboardEntry{} );
		blackboardCount_ = delta.blackboardCount;
		for ( uint32_t i = 0u; i < delta.blackboardCount; ++i ) {
			blackboard_[i] = delta.blackboard[i];
		}
		return true;
	}

	[[nodiscard]] static size_t serializePersistenceDelta( const AutomationPersistenceDelta& delta,
														   std::span<uint8_t> dst ) noexcept {
		if ( dst.size() < kPersistenceDeltaWireBytes ) {
			return 0u;
		}
		uint8_t* p = dst.data();
		size_t off = 0u;
		detail::writeLe32( p + off, kPersistenceWireMagic );
		off += 4u;
		detail::writeLe16( p + off, kPersistenceWireVersion );
		off += 2u;
		detail::writeLe16( p + off, delta.flags );
		off += 2u;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			detail::writeLe64( p + off, delta.oneShotTriggerFiredBits[i] );
			off += 8u;
		}
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			detail::writeLe64( p + off, delta.oneShotMarkerFiredBits[i] );
			off += 8u;
		}
		detail::writeLeDouble( p + off, delta.worldTimeOfDayHours );
		off += 8u;
		detail::writeLeDouble( p + off, delta.accumulatedDecaySec );
		off += 8u;
		detail::writeLeFloat( p + off, delta.savedWetness01 );
		off += 4u;
		detail::writeLeFloat( p + off, delta.savedOceanBeaufort );
		off += 4u;
		detail::writeLeFloat( p + off, delta.savedPowerGridVoltage01 );
		off += 4u;
		const uint32_t bbCount = std::min( delta.blackboardCount, kMaxPersistenceBlackboardEntries );
		detail::writeLe32( p + off, bbCount );
		off += 4u;
		for ( uint32_t i = 0u; i < kMaxPersistenceBlackboardEntries; ++i ) {
			if ( i < bbCount ) {
				detail::writeLe64( p + off, delta.blackboard[i].keyHash );
				detail::writeLeFloat( p + off + 8u, delta.blackboard[i].value );
				detail::writeLe32( p + off + 12u, delta.blackboard[i].flags );
			} else {
				std::memset( p + off, 0, 16u );
			}
			off += 16u;
		}
		const uint64_t checksum = fnv1a64Bytes( 14695981039346656037ull, p, off );
		detail::writeLe64( p + off, checksum );
		off += 8u;
		return off;
	}

	[[nodiscard]] static bool deserializePersistenceDelta( std::span<const uint8_t> src,
														   AutomationPersistenceDelta& out ) noexcept {
		if ( src.size() < kPersistenceDeltaWireBytes ) {
			return false;
		}
		const uint8_t* p = src.data();
		const uint32_t magic = detail::readLe32( p );
		const uint16_t version = detail::readLe16( p + 4u );
		if ( magic != kPersistenceWireMagic || version != kPersistenceWireVersion ) {
			return false;
		}
		const uint64_t expectedChecksum = detail::readLe64( p + ( kPersistenceDeltaWireBytes - 8u ) );
		const uint64_t actualChecksum =
			fnv1a64Bytes( 14695981039346656037ull, p, kPersistenceDeltaWireBytes - 8u );
		if ( expectedChecksum != actualChecksum ) {
			return false;
		}

		out = AutomationPersistenceDelta{};
		size_t off = 0u;
		out.magic = magic;
		off += 4u;
		out.version = version;
		off += 2u;
		out.flags = detail::readLe16( p + off );
		off += 2u;
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			out.oneShotTriggerFiredBits[i] = detail::readLe64( p + off );
			off += 8u;
		}
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			out.oneShotMarkerFiredBits[i] = detail::readLe64( p + off );
			off += 8u;
		}
		out.worldTimeOfDayHours = detail::readLeDouble( p + off );
		off += 8u;
		out.accumulatedDecaySec = detail::readLeDouble( p + off );
		off += 8u;
		out.savedWetness01 = detail::readLeFloat( p + off );
		off += 4u;
		out.savedOceanBeaufort = detail::readLeFloat( p + off );
		off += 4u;
		out.savedPowerGridVoltage01 = detail::readLeFloat( p + off );
		off += 4u;
		out.blackboardCount = detail::readLe32( p + off );
		off += 4u;
		if ( out.blackboardCount > kMaxPersistenceBlackboardEntries ) {
			return false;
		}
		for ( uint32_t i = 0u; i < kMaxPersistenceBlackboardEntries; ++i ) {
			out.blackboard[i].keyHash = detail::readLe64( p + off );
			out.blackboard[i].value = detail::readLeFloat( p + off + 8u );
			out.blackboard[i].flags = detail::readLe32( p + off + 12u );
			if ( i < out.blackboardCount && !std::isfinite( out.blackboard[i].value ) ) {
				return false;
			}
			off += 16u;
		}
		out.checksumFnv64 = expectedChecksum;
		return std::isfinite( out.worldTimeOfDayHours ) && std::isfinite( out.accumulatedDecaySec ) &&
			   std::isfinite( out.savedWetness01 ) && std::isfinite( out.savedOceanBeaufort ) &&
			   std::isfinite( out.savedPowerGridVoltage01 );
	}

	// Main Deterministic Zero-Allocation Per-Frame Evaluation Step
	[[nodiscard]] DirectorStepSummary step( const DirectorFrameInput& input ) noexcept {
		DirectorStepSummary summary{};
		if ( !enabled_ ) {
			return summary;
		}

		const float dt = std::isfinite( input.dtSec ) ? clampF( input.dtSec, 0.0f, 0.25f ) : 0.0f;
		frameIndex_ = input.frameIndex;
		totalSimTimeSec_ += static_cast<double>( dt );
		cutFlushThisFrame_ = false;
		contributions_.clear();
		horizonDirectives_.clear();
		uint32_t orderKey = 0u;

		// 0. Process queued live remote show-control commands.
		for ( const auto& rcmd : remoteCommandQueue_ ) {
			applyRemoteCommandInternal( rcmd );
		}
		remoteCommandQueue_.clear();

		// 1. Advance Temporal Multi-Clocks (Shot, 24h Diurnal, Sample-Accurate Musical Clock).
		prevShotTimeSec_ = clocks_.shotTimelineSec;
		shotWrappedForwardThisFrame_ = false;
		shotWrappedReverseThisFrame_ = false;
		const double stepShotDt = static_cast<double>( dt ) * static_cast<double>( clocks_.shotTimeScale );
		if ( clocks_.playbackMode == TimelinePlaybackMode::Playing && stepShotDt > 0.0 ) {
			const double rawNext = clocks_.shotTimelineSec + stepShotDt;
			if ( clocks_.shotDurationSec > 1e-6 ) {
				if ( clocks_.loopShotTimeline != 0u ) {
					if ( rawNext >= clocks_.shotDurationSec ) {
						shotWrappedForwardThisFrame_ = true;
					}
					double wrapped = std::fmod( rawNext, clocks_.shotDurationSec );
					if ( wrapped < 0.0 ) {
						wrapped += clocks_.shotDurationSec;
					}
					clocks_.shotTimelineSec = wrapped;
				} else {
					clocks_.shotTimelineSec = std::clamp( rawNext, 0.0, clocks_.shotDurationSec );
				}
			} else {
				clocks_.shotTimelineSec = rawNext;
			}
		} else if ( clocks_.playbackMode == TimelinePlaybackMode::Reversed && stepShotDt > 0.0 ) {
			const double rawNext = clocks_.shotTimelineSec - stepShotDt;
			if ( clocks_.shotDurationSec > 1e-6 && clocks_.loopShotTimeline != 0u ) {
				if ( rawNext < 0.0 ) {
					shotWrappedReverseThisFrame_ = true;
				}
				double wrapped = std::fmod( rawNext, clocks_.shotDurationSec );
				if ( wrapped < 0.0 ) {
					wrapped += clocks_.shotDurationSec;
				}
				clocks_.shotTimelineSec = wrapped;
			} else {
				clocks_.shotTimelineSec = std::max( 0.0, rawNext );
				if ( clocks_.shotDurationSec > 1e-6 ) {
					clocks_.shotTimelineSec = std::min( clocks_.shotTimelineSec, clocks_.shotDurationSec );
				}
			}
		}

		if ( std::abs( clocks_.worldTimeOfDayRateHoursPerSec ) > 1e-9f ) {
			double tod =
				clocks_.worldTimeOfDayHours + static_cast<double>( clocks_.worldTimeOfDayRateHoursPerSec ) * dt;
			tod = std::fmod( tod, 24.0 );
			if ( tod < 0.0 ) {
				tod += 24.0;
			}
			clocks_.worldTimeOfDayHours = tod;
		}

		if ( clocks_.advanceMusicalClock != 0u ) {
			if ( input.explicitAudioSampleDelta > 0ull ) {
				clocks_.musical.advanceBySamples( input.explicitAudioSampleDelta );
			} else {
				(void)clocks_.musical.advanceBySeconds( static_cast<double>( dt ) );
			}
		}

		if ( hitStopRemainingMs_ > 0.0f ) {
			hitStopRemainingMs_ = std::max( 0.0f, hitStopRemainingMs_ - dt * 1000.0f );
		}

		// 2. Pillar 1 — Location (3D SDF Volumes & Enter/Exit Hysteresis Events).
		uint32_t activeVolumeCount = 0u;
		for ( size_t v = 0u; v < volumes_.size(); ++v ) {
			const SpatialVolumeDesc& vol = volumes_[v];
			const float w = detail::evaluateSpatialVolumeWeight( vol, input.cameraPosCm, input.subjectPosCm );
			const bool wasActive = ( volumePrevActive_[v] != 0u );
			bool nowActive = wasActive;
			if ( !wasActive && w >= vol.enterHysteresis01 ) {
				nowActive = true;
				enqueueInternalEvent( TriggerEventKind::OnEnterVolume, vol.volumeId, w );
			} else if ( wasActive && w <= vol.exitHysteresis01 ) {
				nowActive = false;
				enqueueInternalEvent( TriggerEventKind::OnExitVolume, vol.volumeId, w );
			}
			volumePrevActive_[v] = nowActive ? 1u : 0u;

			if ( w > 1e-5f ) {
				++activeVolumeCount;
				const uint32_t tCount = std::min( vol.targetCount, kMaxVolumeParamTargets );
				for ( uint32_t t = 0u; t < tCount; ++t ) {
					const VolumeParamTarget& tgt = vol.targets[t];
					if ( tgt.enabled != 0u ) {
						pushContribution( tgt.param, tgt.blendMode, vol.priority, ++orderKey, w,
										  tgt.targetValue );
					}
				}
			}
		}

		// 3. Track Markers & Scheduled Timeline MasterCues.
		if ( hasPrevTrackSample_ ) {
			for ( size_t m = 0u; m < trackMarkers_.size(); ++m ) {
				const TrackMarkerDesc& mk = trackMarkers_[m];
				if ( mk.enabled == 0u || ( mk.oneShot != 0u && markerOneShotFired_[m] != 0u ) ) {
					continue;
				}
				double prevV = prevTrackArcLengthCm_;
				double currV = input.trackArcLengthCm;
				if ( mk.domain == TrackMarkerDomain::NormalizedTrackU ) {
					prevV = prevNormalizedTrackU_;
					currV = input.normalizedTrackU;
				} else if ( mk.domain == TrackMarkerDomain::ShotTimeSec ) {
					prevV = prevShotTimeSec_;
					currV = clocks_.shotTimelineSec;
				}
				const bool crossedFwd =
					( mk.triggerOnForward != 0u ) && ( prevV < mk.triggerValue && currV >= mk.triggerValue );
				const bool crossedRev =
					( mk.triggerOnReverse != 0u ) && ( prevV > mk.triggerValue && currV <= mk.triggerValue );
				if ( markerPrevCrossed_[m] == 0u && ( crossedFwd || crossedRev ) ) {
					markerPrevCrossed_[m] = 1u;
					if ( mk.oneShot != 0u ) {
						markerOneShotFired_[m] = 1u;
					}
					enqueueInternalEvent( TriggerEventKind::OnTrackMarker, mk.markerId, mk.payloadValue );
				} else if ( markerPrevCrossed_[m] != 0u &&
							std::abs( currV - mk.triggerValue ) > std::max( mk.hysteresis, 0.0 ) ) {
					markerPrevCrossed_[m] = 0u;
				}
			}
		}
		if ( std::isfinite( input.trackArcLengthCm ) ) {
			prevTrackArcLengthCm_ = input.trackArcLengthCm;
		}
		if ( std::isfinite( input.normalizedTrackU ) ) {
			prevNormalizedTrackU_ = input.normalizedTrackU;
		}
		hasPrevTrackSample_ = true;

		// Auto-fire shot-scheduled MasterCues when shotTimelineSec crosses scheduledShotTimeSec.
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( masterCues_.size() ); ++i ) {
			const MasterCueDesc& cue = masterCues_[i];
			if ( cue.enabled == 0u || cue.scheduledShotTimeSec < 0.0 ) {
				continue;
			}
			if ( didShotTimeCrossEvent( cue.scheduledShotTimeSec ) ) {
				(void)armOrFireMasterCueByIndex( i );
			}
		}

		// Fire any musical-grid-quantized MasterCues whose sample boundary has arrived (0-sample drift)
		// and trigger any ready auto-follow chain cues before Step 4 event dispatch.
		const double sr = static_cast<double>( std::max( clocks_.musical.sampleRateHz, 1u ) );
		const size_t initialCueCount = activeMasterCues_.size();
		for ( size_t ci = 0u; ci < initialCueCount; ++ci ) {
			const uint32_t cueIdx = activeMasterCues_[ci].cueIndex;
			if ( cueIdx >= static_cast<uint32_t>( masterCues_.size() ) ) {
				continue;
			}
			const MasterCueDesc& desc = masterCues_[cueIdx];
			if ( activeMasterCues_[ci].armedWaitingForGrid != 0u &&
				 clocks_.musical.samplePosition >= activeMasterCues_[ci].scheduledFireSample ) {
				ActiveMasterCueState& ac = activeMasterCues_[ci];
				ac.armedWaitingForGrid = 0u;
				ac.active = 1u;
				ac.actualFireSample = clocks_.musical.samplePosition;
				ac.fireDriftSamples = static_cast<int64_t>( ac.actualFireSample ) -
									  static_cast<int64_t>( ac.scheduledFireSample );
				ac.elapsedSinceFireSec =
					static_cast<double>( ac.actualFireSample - ac.scheduledFireSample ) / sr;
				lastFiredCueId_ = desc.cueId;
				lastFiredCueSampleDrift_ = ac.fireDriftSamples;
				enqueueInternalEvent( TriggerEventKind::OnMasterCue, desc.cueId, 1.0f );
				if ( desc.isHardCut != 0u && ac.cutFlushEmitted == 0u ) {
					cutFlushThisFrame_ = true;
					ac.cutFlushEmitted = 1u;
				}
			}
			if ( activeMasterCues_[ci].active != 0u && desc.autoFollowDelaySec >= 0.0f &&
				 activeMasterCues_[ci].autoFollowFired == 0u &&
				 activeMasterCues_[ci].elapsedSinceFireSec >= static_cast<double>( desc.autoFollowDelaySec ) ) {
				activeMasterCues_[ci].autoFollowFired = 1u;
				const uint32_t nextIdx = findMasterCueIndex( desc.autoFollowNextCueId );
				if ( nextIdx != kInvalidAutomationHandle ) {
					(void)armOrFireMasterCueByIndex( nextIdx );
				}
			}
		}

		// 4. Pillar 2 — Event / Trigger Evaluation & Active Action Envelopes.
		for ( size_t r = 0u; r < triggerRules_.size(); ++r ) {
			if ( triggerCooldownRemaining_[r] > 0.0f ) {
				triggerCooldownRemaining_[r] = std::max( 0.0f, triggerCooldownRemaining_[r] - dt );
			}
			const TriggerRuleDesc& rule = triggerRules_[r];
			if ( rule.enabled == 0u ) {
				continue;
			}
			if ( rule.eventKind == TriggerEventKind::OnThresholdCross ) {
				const float v = input.effects.readChannel( rule.thresholdChannel, rule.customSlot );
				const bool wasLatched = ( triggerSchmittLatched_[r] != 0u );
				if ( !wasLatched && v >= rule.riseThreshold ) {
					triggerSchmittLatched_[r] = 1u;
					fireTriggerRule( static_cast<uint32_t>( r ) );
				} else if ( wasLatched && v <= rule.fallThreshold ) {
					triggerSchmittLatched_[r] = 0u;
				}
			}
		}

		// Dispatch pending events (allowing one follow-up pass for chained emitted events).
		for ( int pass = 0; pass < 2 && !pendingEvents_.empty(); ++pass ) {
			const size_t evCount = pendingEvents_.size();
			for ( size_t e = 0u; e < evCount; ++e ) {
				const AutomationEventPacket ev = pendingEvents_[e];
				for ( size_t r = 0u; r < triggerRules_.size(); ++r ) {
					const TriggerRuleDesc& rule = triggerRules_[r];
					if ( rule.enabled == 0u || rule.eventKind != ev.kind ) {
						continue;
					}
					if ( rule.sourceId != 0u && rule.sourceId != ev.eventId ) {
						continue;
					}
					fireTriggerRule( static_cast<uint32_t>( r ) );
				}
			}
			pendingEvents_.erase( pendingEvents_.begin(),
								  pendingEvents_.begin() + static_cast<std::ptrdiff_t>( evCount ) );
		}
		pendingEvents_.clear();

		// Evaluate active trigger action envelopes.
		uint32_t activeTriggerCount = 0u;
		double maxTriggerAgeSec = 0.0;
		for ( auto& act : activeTriggerActions_ ) {
			if ( act.active == 0u || act.ruleIndex >= static_cast<uint32_t>( triggerRules_.size() ) ) {
				continue;
			}
			const TriggerRuleDesc& rule = triggerRules_[act.ruleIndex];
			const float aSec = std::max( rule.attackSec, 0.0f );
			const float hSec = std::max( rule.holdSec, 0.0f );
			const float rSec = std::max( rule.releaseSec, 0.0f );
			float envW = 0.0f;
			if ( act.elapsedSec < aSec && aSec > 1e-5f ) {
				envW = smoothstep01( act.elapsedSec / aSec );
			} else if ( act.elapsedSec <= aSec + hSec ) {
				envW = 1.0f;
			} else if ( rSec > 1e-5f && act.elapsedSec < aSec + hSec + rSec ) {
				envW = 1.0f - smoothstep01( ( act.elapsedSec - aSec - hSec ) / rSec );
			}
			if ( envW > 1e-5f ) {
				++activeTriggerCount;
				maxTriggerAgeSec = std::max( maxTriggerAgeSec, static_cast<double>( act.elapsedSec ) );
				pushContribution( rule.targetParam, rule.actionBlendMode, rule.actionPriority, ++orderKey, envW,
								  rule.targetValue );
			}
			act.elapsedSec += dt;
			if ( act.elapsedSec >= act.totalDurationSec ) {
				if ( act.queued != 0u ) {
					act.elapsedSec = 0.0f;
					act.queued = 0u;
				} else {
					act.active = 0u;
				}
			}
		}

		// 5. Pillar 3 — Temporal Timeline Lanes & LFO Modulators.
		const double exactBeatsTotal =
			static_cast<double>( clocks_.musical.totalBeats ) + clocks_.musical.beatPhase01;
		for ( const auto& lane : lanes_ ) {
			if ( lane.desc.enabled == 0u ) {
				continue;
			}
			double driverVal = clocks_.shotTimelineSec;
			switch ( lane.desc.driver ) {
				case TemporalDriverDomain::ShotTimelineSec:
					driverVal = clocks_.shotTimelineSec;
					break;
				case TemporalDriverDomain::WorldTimeOfDayHours:
					driverVal = clocks_.worldTimeOfDayHours;
					break;
				case TemporalDriverDomain::TriggerLocalAgeSec:
					driverVal = maxTriggerAgeSec;
					break;
				case TemporalDriverDomain::MusicalBeatPhase:
					driverVal = clocks_.musical.beatPhase01;
					break;
				case TemporalDriverDomain::TrackArcLengthCm:
					driverVal = input.trackArcLengthCm;
					break;
				case TemporalDriverDomain::NormalizedTrackU:
					driverVal = input.normalizedTrackU;
					break;
				case TemporalDriverDomain::LandmarkProximityM: {
					float nearestM = 1e6f;
					for ( const auto& lm : landmarks_ ) {
						if ( lm.enabled != 0u &&
							 ( lane.desc.landmarkId == 0u || lm.landmarkId == lane.desc.landmarkId ) ) {
							nearestM = std::min( nearestM, vecDist( input.cameraPosCm, lm.posCm ) * 0.01f );
						}
					}
					driverVal = static_cast<double>( nearestM );
					break;
				}
			}
			float val = 0.0f;
			if ( lane.keyCount > 0u ) {
				const std::span<const AutomationKeyframe> keys( laneKeyframes_.data() + lane.keyOffset,
																lane.keyCount );
				val = detail::evaluateKeyframeCurve( keys, driverVal, lane.desc.extrapolation );
			}
			val += detail::evaluateLfo( lane.desc, clocks_.shotTimelineSec, exactBeatsTotal );
			pushContribution( lane.desc.targetParam, lane.desc.blendMode, lane.desc.priority, ++orderKey,
							  lane.desc.layerWeight, val );
		}

		// 6. Pillar 4 — Effect-Based Continuous Signal Processing Routes.
		for ( size_t i = 0u; i < effectRoutes_.size(); ++i ) {
			const EffectRouteDesc& route = effectRoutes_[i];
			if ( route.enabled == 0u ) {
				continue;
			}
			const float raw = input.effects.readChannel( route.sourceChannel, route.customSlot );
			const float conditioned =
				detail::stepSignalConditioner( route.conditioner, effectRouteStates_[i], raw, dt );
			pushContribution( route.targetParam, route.blendMode, route.priority, ++orderKey, route.layerWeight,
							  conditioned );
		}

		// Built-in Physical Couplings: Pupillary Light Reflex (Domain 6).
		if ( config_.pupillaryReflex.enabled ) {
			const float targetMm =
				detail::computePupillaryTargetMm( input.effects.ambientCornealLux, config_.pupillaryReflex );
			const float tau = ( targetMm < pupilDiameterMm_ ) ? config_.pupillaryReflex.constrictTauSec
															  : config_.pupillaryReflex.dilateTauSec;
			const float alpha =
				( dt <= 0.0f ) ? 0.0f : ( ( tau > 1e-5f ) ? ( 1.0f - std::exp( -dt / tau ) ) : 1.0f );
			pupilDiameterMm_ =
				clampF( pupilDiameterMm_ + alpha * ( targetMm - pupilDiameterMm_ ),
						config_.pupillaryReflex.minDiameterMm, config_.pupillaryReflex.maxDiameterMm );
			pushContribution( AutomationParamId::PupilDiameterMm, BlendMode::Override, 40, ++orderKey, 1.0f,
							  pupilDiameterMm_ );
		}

		// Built-in Physical Couplings: Closed-Loop Blast Fan-Out (Domains 1, 5, 6, 7, 8, 9, 11).
		if ( config_.blastFanout.enabled &&
			 input.effects.blastOverpressurePa > config_.blastFanout.overpressureThresholdPa ) {
			const auto& bf = config_.blastFanout;
			const float b =
				clamp01( ( input.effects.blastOverpressurePa - bf.overpressureThresholdPa ) /
						 std::max( bf.overpressureReferencePa - bf.overpressureThresholdPa, 1.0f ) );
			lastBlastImpulseDir_ = isFinite3( input.effects.blastImpulseDir ) ? input.effects.blastImpulseDir
																			  : Vec3f{ 1.0f, 0.0f, 0.0f };
			pushContribution( AutomationParamId::CameraHandheldTrauma01, BlendMode::Additive, 85, ++orderKey,
							  1.0f, b * bf.cameraTraumaGain );
			pushContribution( AutomationParamId::LightingPendulumImpulse, BlendMode::Additive, 85, ++orderKey,
							  1.0f, b * bf.lightingPendulumGain );
			pushContribution( AutomationParamId::LightingKeyDimmer01, BlendMode::Multiply, 85, ++orderKey, 1.0f,
							  1.0f - b * bf.gridBrownoutDrop * 0.5f );
			pushContribution( AutomationParamId::PowerGridVoltage01, BlendMode::Additive, 85, ++orderKey, 1.0f,
							  -b * bf.gridBrownoutDrop );
			pushContribution( AutomationParamId::EmArcDischarge01, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * bf.emArcGain );
			pushContribution( AutomationParamId::AudioMasterPeakSplDb, BlendMode::Additive, 85, ++orderKey,
							  1.0f, b * bf.audioSplBoostDb );
			pushContribution( AutomationParamId::HapticRumbleIntensity01, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * bf.hapticRumbleGain );
			pushContribution( AutomationParamId::AdaptiveTriggerResist01, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * 0.85f );
			pushContribution( AutomationParamId::AiHearingMaskingDb, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * bf.aiHearingMaskDb );
			pushContribution( AutomationParamId::AiCrowdPanicWave01, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * bf.aiCrowdPanicGain );
			pushContribution( AutomationParamId::AiSuspicionBias, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * 0.9f );
			pushContribution( AutomationParamId::RagdollStumbleImpulseNs, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b * bf.ragdollStumbleNs );
			pushContribution( AutomationParamId::BlastShockwaveFanout01, BlendMode::Max, 85, ++orderKey, 1.0f,
							  b );
			pushContribution( AutomationParamId::BloodSplatterRateScale, BlendMode::Max, 85, ++orderKey, 1.0f,
							  1.0f + b * 2.0f );
		}

		if ( hitStopRemainingMs_ > 0.0f ) {
			pushContribution( AutomationParamId::HitStopRemainingMs, BlendMode::Max, 130, ++orderKey, 1.0f,
							  hitStopRemainingMs_ );
			pushContribution( AutomationParamId::CombatTimeDilation, BlendMode::Min, 130, ++orderKey, 1.0f,
							  0.05f );
		}

		// 7. Sidechain Ducking (Asymmetric Attack/Release Duck or Boost).
		for ( size_t i = 0u; i < sidechainDuckers_.size(); ++i ) {
			const SidechainDuckerDesc& d = sidechainDuckers_[i];
			if ( d.enabled == 0u ) {
				continue;
			}
			const float raw = input.effects.readChannel( d.sidechainChannel, d.customSlot );
			const float safeRaw = std::isfinite( raw ) ? raw : 0.0f;
			const float over = std::max( safeRaw - d.threshold, 0.0f );
			const float norm =
				( over > 0.0f )
					? clamp01( over * std::max( d.ratio, 1.0f ) / std::max( 1.0f - d.threshold, 0.05f ) )
					: 0.0f;
			float& env = duckerEnvelopes_[i];
			const float tau = ( norm >= env ) ? d.attackTimeSec : d.releaseTimeSec;
			const float alpha =
				( dt <= 0.0f ) ? 0.0f : ( ( tau > 1e-5f ) ? ( 1.0f - std::exp( -dt / tau ) ) : 1.0f );
			env = clamp01( env + alpha * ( norm - env ) );

			if ( env > 1e-5f ) {
				const float delta = env * d.maxDuckOrBoostAmount;
				if ( d.blendMode == BlendMode::Multiply ) {
					const float factor =
						d.invertToBoost != 0u ? ( 1.0f + delta ) : std::max( 1.0f - delta, 0.0f );
					pushContribution( d.targetParam, BlendMode::Multiply, d.priority, ++orderKey, 1.0f,
									  factor );
				} else {
					const float signedDelta = ( d.invertToBoost != 0u ) ? delta : -delta;
					pushContribution( d.targetParam, d.blendMode, d.priority, ++orderKey, 1.0f, signedDelta );
				}
			}
		}

		// 8. Closed-Loop Goal Seekers (Middle-Gray PID, Silhouette Contrast, Attention AF, Budget Governor).
		for ( size_t i = 0u; i < goalSeekers_.size(); ++i ) {
			const GoalSeekerDesc& gs = goalSeekers_[i];
			if ( gs.enabled == 0u ) {
				continue;
			}
			GoalSeekerRuntimeState& st = goalSeekerStates_[i];
			switch ( gs.kind ) {
				case GoalSeekerKind::MiddleGrayExposurePid: {
					const float maxEv = clampF( gs.maxExposureAdjustEv, 0.1f, 12.0f );
					if ( std::isfinite( input.effects.subjectLuminanceNits ) &&
						 std::isfinite( gs.targetMiddleGrayReflectance ) &&
						 std::isfinite( gs.referenceWhiteNits ) ) {
						const float targetLum =
							std::max( gs.targetMiddleGrayReflectance * gs.referenceWhiteNits, 1e-3f );
						const float rawSubj = std::max( input.effects.subjectLuminanceNits, 1e-4f );
						if ( dt > 0.0f ) {
							constexpr float kMaxSubDt = 1.0f / 60.0f;
							const uint32_t subSteps =
								std::max<uint32_t>( 1u, static_cast<uint32_t>( std::ceil( dt / kMaxSubDt ) ) );
							const float subDt = dt / static_cast<float>( subSteps );
							const float kp = clampF( gs.pidKp, 0.0f, 100.0f );
							const float ki = clampF( gs.pidKi, 0.0f, 200.0f );
							const float kd = clampF( gs.pidKd, 0.0f, 10.0f );
							const float maxIntegral = ( ki > 1e-4f ) ? ( maxEv / ki ) : maxEv;
							for ( uint32_t s = 0u; s < subSteps; ++s ) {
								const float effLum = rawSubj * std::exp2( st.pidOutput );
								const float errEv = std::log2( targetLum / std::max( effLum, 1e-5f ) );
								const float deriv = ( st.initialized != 0u && subDt > 1e-5f )
														? ( ( errEv - st.pidPrevError ) / subDt )
														: 0.0f;
								const float rateEvPerSec = kp * errEv + ki * st.pidIntegral + kd * deriv;
								const float unclampedOut = st.pidOutput + rateEvPerSec * subDt;
								const float clampedOut = clampF( unclampedOut, -maxEv, maxEv );
								const float satError = clampedOut - unclampedOut;
								if ( std::abs( satError ) > 1e-6f ) {
									st.pidIntegral *= std::exp( -subDt * 12.0f );
								} else {
									st.pidIntegral =
										clampF( st.pidIntegral + errEv * subDt, -maxIntegral, maxIntegral );
								}
								st.pidOutput = clampedOut;
								st.pidPrevError = errEv;
								st.initialized = 1u;
							}
						}
					}
					pushContribution( AutomationParamId::CameraExposureBiasEv, BlendMode::Override, gs.priority,
									  ++orderKey, 1.0f, clampF( st.pidOutput, -maxEv, maxEv ) );
					break;
				}
				case GoalSeekerKind::SilhouetteContrastSeeker: {
					if ( std::isfinite( input.effects.subjectLuminanceNits ) &&
						 std::isfinite( input.effects.backgroundLuminanceNits ) &&
						 std::isfinite( gs.targetContrastRatio ) ) {
						constexpr float kContrastRelaxDeadband = 0.25f;
						const float subj = std::max( input.effects.subjectLuminanceNits, 1e-4f );
						const float bg = std::max( input.effects.backgroundLuminanceNits, 1e-4f );
						const float effHero = subj * ( 1.0f + 0.75f * st.contrastRimDelta );
						const float effBg = std::max( bg * ( 1.0f - 0.65f * st.contrastNegFillDelta ), 1e-4f );
						const float ratio = effHero / effBg;
						const float err = gs.targetContrastRatio - ratio;
						if ( err > 0.0f ) {
							// Target the deadband interior so proportional stepping crosses targetContrastRatio
							// in finite frames and latches without chattering.
							const float driveErr = err + 0.5f * kContrastRelaxDeadband;
							const float stepAmt = gs.contrastGainRate *
												  ( driveErr / std::max( gs.targetContrastRatio, 0.5f ) ) * dt;
							st.contrastRimDelta =
								clampF( st.contrastRimDelta + stepAmt * gs.maxRimBoost, 0.0f, gs.maxRimBoost );
							st.contrastNegFillDelta =
								clampF( st.contrastNegFillDelta + stepAmt * gs.maxNegativeFill, 0.0f,
										gs.maxNegativeFill );
						} else if ( err < -kContrastRelaxDeadband ) {
							const float relax = 0.5f * gs.contrastGainRate * dt;
							st.contrastRimDelta = std::max( 0.0f, st.contrastRimDelta - relax * 0.5f );
							st.contrastNegFillDelta = std::max( 0.0f, st.contrastNegFillDelta - relax * 0.25f );
						}
						st.initialized = 1u;
					}
					if ( st.contrastRimDelta > 1e-5f ) {
						pushContribution( AutomationParamId::LightingRimDimmer01, BlendMode::Additive,
										  gs.priority, ++orderKey, 1.0f, st.contrastRimDelta );
						pushContribution( AutomationParamId::HeroRimAccent01, BlendMode::Additive, gs.priority,
										  ++orderKey, 1.0f, 0.25f * st.contrastRimDelta );
					}
					if ( st.contrastNegFillDelta > 1e-5f ) {
						pushContribution( AutomationParamId::LightingNegativeFill01, BlendMode::Max,
										  gs.priority, ++orderKey, 1.0f, st.contrastNegFillDelta );
					}
					break;
				}
				case GoalSeekerKind::AttentionAutoFocusAutoKey: {
					const uint32_t count =
						std::min( input.effects.attentionCandidateCount, kMaxAttentionCandidates );
					uint32_t bestId = 0u;
					float bestScore = 0.05f;
					for ( uint32_t c = 0u; c < count; ++c ) {
						const ActorAttentionSample& cand = input.effects.attentionCandidates[c];
						if ( !isFinite3( cand.positionCm ) || !std::isfinite( cand.speechRms01 ) ||
							 !std::isfinite( cand.combatTelegraph01 ) ||
							 !std::isfinite( cand.priorityWeight ) ) {
							continue;
						}
						const float score = ( cand.speechRms01 * gs.speechWeight +
											  cand.combatTelegraph01 * gs.combatTelegraphWeight ) *
											std::max( cand.priorityWeight, 0.0f );
						if ( std::isfinite( score ) && score > bestScore ) {
							bestScore = score;
							bestId = cand.actorId;
						}
					}

					if ( st.switchHoldRemainingSec > 0.0f ) {
						st.switchHoldRemainingSec = std::max( 0.0f, st.switchHoldRemainingSec - dt );
					}

					if ( bestId != 0u ) {
						if ( bestId == st.activeActorId ) {
							st.pendingActorId = 0u;
							st.pendingTimerSec = 0.0f;
						} else if ( st.switchHoldRemainingSec <= 1e-5f ) {
							if ( st.pendingActorId == bestId ) {
								st.pendingTimerSec += dt;
							} else {
								st.pendingActorId = bestId;
								st.pendingTimerSec = dt;
							}
							if ( st.pendingTimerSec >= gs.reactionLagSec ) {
								st.activeActorId = bestId;
								st.pendingActorId = 0u;
								st.pendingTimerSec = 0.0f;
								st.switchHoldRemainingSec = gs.minSwitchHoldSec;
							}
						}
					}

					// Locate active actor's latest finite coordinates and slew focus distance smoothly.
					for ( uint32_t c = 0u; c < count; ++c ) {
						const ActorAttentionSample& cand = input.effects.attentionCandidates[c];
						if ( cand.actorId == st.activeActorId && isFinite3( cand.positionCm ) ) {
							st.attentionTargetPosCm = cand.positionCm;
							break;
						}
					}
					if ( st.activeActorId != 0u ) {
						if ( isFinite3( input.cameraPosCm ) && isFinite3( st.attentionTargetPosCm ) ) {
							const float rawDistM =
								vecDist( input.cameraPosCm, st.attentionTargetPosCm ) * 0.01f;
							if ( std::isfinite( rawDistM ) ) {
								const float targetDistM = std::max( rawDistM, 0.1f );
								if ( st.initialized == 0u ) {
									st.focusDistanceM = targetDistM;
								} else {
									const float alpha =
										1.0f - std::exp( -std::max( gs.focusSlewOmega, 0.5f ) * dt );
									st.focusDistanceM += alpha * ( targetDistM - st.focusDistanceM );
								}
								st.initialized = 1u;
							}
						}
						activeAttentionActorId_ = st.activeActorId;
						activeAttentionPosCm_ = st.attentionTargetPosCm;
						pushContribution( AutomationParamId::CameraFocusDistanceM, BlendMode::Override,
										  gs.priority, ++orderKey, 1.0f, st.focusDistanceM );
					}
					break;
				}
				case GoalSeekerKind::FrameBudgetLodVrsGovernor: {
					if ( std::isfinite( input.effects.gpuFrameTimeMs ) ) {
						const float rawGpuMs = std::max( input.effects.gpuFrameTimeMs, 0.1f );
						if ( st.initialized == 0u ) {
							st.smoothedGpuMs = rawGpuMs;
							st.initialized = 1u;
						} else {
							const float alpha = 1.0f - std::exp( -dt / 0.08f );
							st.smoothedGpuMs += alpha * ( rawGpuMs - st.smoothedGpuMs );
						}
						const float fallbackBudget =
							( std::isfinite( gs.targetBudgetMs ) && gs.targetBudgetMs > 1.0f )
								? gs.targetBudgetMs
								: 16.6667f;
						const float budget = ( std::isfinite( input.effects.targetFrameBudgetMs ) &&
											   input.effects.targetFrameBudgetMs > 1.0f )
												 ? input.effects.targetFrameBudgetMs
												 : fallbackBudget;
						const float overRatio = ( st.smoothedGpuMs - budget ) / std::max( budget, 1.0f );
						if ( overRatio > 0.02f ) {
							st.governorPressure01 =
								clamp01( st.governorPressure01 + gs.governorAttackRate * overRatio * dt );
						} else if ( overRatio < -0.05f ) {
							st.governorPressure01 = clamp01( st.governorPressure01 -
															 gs.governorRecoveryRate * ( -overRatio ) * dt );
						}
					}
					if ( st.governorPressure01 > 1e-5f ) {
						pushContribution( AutomationParamId::VrsFoveationStrength01, BlendMode::Max,
										  gs.priority, ++orderKey, 1.0f,
										  st.governorPressure01 * gs.maxVrsStrength01 );
						pushContribution( AutomationParamId::ClusterLodBias, BlendMode::Additive, gs.priority,
										  ++orderKey, 1.0f, st.governorPressure01 * gs.maxClusterLodBias );
						pushContribution( AutomationParamId::DynamicResScale, BlendMode::Min, gs.priority,
										  ++orderKey, 1.0f,
										  lerpF( 1.0f, gs.minDynamicResScale, st.governorPressure01 ) );
					}
					break;
				}
			}
		}

		// 9. MasterCue Show-Control Desk (Pre-Roll Leads, Active Eased Channels & Auto-Follow).
		uint32_t activeMasterCueCount = 0u;
		const size_t cueStateCount = activeMasterCues_.size();
		for ( size_t ci = 0u; ci < cueStateCount; ++ci ) {
			ActiveMasterCueState& ac = activeMasterCues_[ci];
			if ( ac.cueIndex >= static_cast<uint32_t>( masterCues_.size() ) ) {
				continue;
			}
			const MasterCueDesc& desc = masterCues_[ac.cueIndex];

			if ( ac.armedWaitingForGrid != 0u ) {
				// Pre-roll negative-lead targets can begin moving before the quantized cue anchor.
				const double secBeforeAnchor =
					( ac.scheduledFireSample > clocks_.musical.samplePosition )
						? static_cast<double>( ac.scheduledFireSample - clocks_.musical.samplePosition ) / sr
						: 0.0;
				for ( uint32_t t = 0u; t < desc.targetCount; ++t ) {
					const MasterCueChannelTarget& tgt = masterCueTargets_[desc.targetOffset + t];
					if ( tgt.leadOrDelaySec < 0.0f &&
						 secBeforeAnchor <= static_cast<double>( -tgt.leadOrDelaySec ) ) {
						const double localT = static_cast<double>( -tgt.leadOrDelaySec ) - secBeforeAnchor;
						const float frac = ( tgt.fadeDurationSec > 1e-5f )
											   ? static_cast<float>( localT / tgt.fadeDurationSec )
											   : 1.0f;
						const float eased = detail::evaluateCueEase( tgt.easeCurve, frac );
						pushContribution( tgt.param, tgt.blendMode, tgt.priority, ++orderKey, eased,
										  tgt.targetValue );
					}
				}
				++activeMasterCueCount;
				continue;
			}

			if ( ac.active != 0u ) {
				++activeMasterCueCount;
				for ( uint32_t t = 0u; t < desc.targetCount; ++t ) {
					const MasterCueChannelTarget& tgt = masterCueTargets_[desc.targetOffset + t];
					const double localT = ac.elapsedSinceFireSec - static_cast<double>( tgt.leadOrDelaySec );
					if ( localT < 0.0 ) {
						continue;
					}
					const float frac = ( tgt.fadeDurationSec > 1e-5f )
										   ? static_cast<float>( localT / tgt.fadeDurationSec )
										   : 1.0f;
					const float eased = detail::evaluateCueEase( tgt.easeCurve, frac );
					pushContribution( tgt.param, tgt.blendMode, tgt.priority, ++orderKey, eased,
									  tgt.targetValue );
				}
				if ( desc.targetFramePacerFps > 0.0f ) {
					pushContribution( AutomationParamId::FramePacerTargetFps, BlendMode::Override, 115,
									  ++orderKey, 1.0f, desc.targetFramePacerFps );
				}
				ac.elapsedSinceFireSec += static_cast<double>( dt );
			}
		}

		// 10. Predictive Look-Ahead Event Horizon (Prefetch / PSO Warm / Exact Cut Flush).
		horizonDirectives_.resize( config_.capacities.maxHorizonDirectives );
		const uint32_t dirCount = predictHorizon(
			config_.temporal.defaultLookAheadHorizonSec,
			std::span<PredictivePrefetchDirective>( horizonDirectives_.data(), horizonDirectives_.size() ) );
		horizonDirectives_.resize( dirCount );
		for ( uint32_t d = 0u; d < dirCount; ++d ) {
			if ( horizonDirectives_[d].kind == PrefetchDirectiveKind::FlushTemporalAndGiHistory &&
				 horizonDirectives_[d].executeThisFrame != 0u ) {
				cutFlushThisFrame_ = true;
			}
		}
		if ( cutFlushThisFrame_ ) {
			pushContribution( AutomationParamId::TemporalHistoryResetFlag, BlendMode::Override, 180, ++orderKey,
							  1.0f, 1.0f );
		}
		hasSteppedShotOnce_ = true;
		scrubbedShotTimeThisFrame_ = false;
		shotWrappedForwardThisFrame_ = false;
		shotWrappedReverseThisFrame_ = false;

		// 11. OrraDag A/B Look Comparison Profile Layer.
		lastAbMaxDelta_ = 0.0f;
		if ( abProfile_.mode != AbCompareMode::Off ) {
			const float effectiveBlend =
				( abProfile_.mode == AbCompareMode::ProfileA )
					? 0.0f
					: ( ( abProfile_.mode == AbCompareMode::ProfileB ) ? 1.0f : clamp01( abProfile_.blend01 ) );
			pushContribution( AutomationParamId::AbProfileBlend01, BlendMode::Override, abProfile_.priority,
							  ++orderKey, 1.0f, effectiveBlend );
			for ( uint32_t a = 0u; a < std::min( abProfile_.countA, kMaxAbProfileEntries ); ++a ) {
				const AbProfileEntry& ea = abProfile_.profileA[a];
				if ( ea.enabled == 0u ) {
					continue;
				}
				bool foundB = false;
				float valB = ea.value;
				for ( uint32_t b = 0u; b < std::min( abProfile_.countB, kMaxAbProfileEntries ); ++b ) {
					if ( abProfile_.profileB[b].enabled != 0u && abProfile_.profileB[b].param == ea.param ) {
						foundB = true;
						valB = abProfile_.profileB[b].value;
						break;
					}
				}
				if ( foundB ) {
					lastAbMaxDelta_ = std::max( lastAbMaxDelta_, std::abs( valB - ea.value ) );
					const float mixed = blendScalarPhysical( ea.param, ea.value, valB, effectiveBlend );
					pushContribution( ea.param, ea.blendMode, abProfile_.priority, ++orderKey, 1.0f, mixed );
				} else if ( 1.0f - effectiveBlend > 1e-5f ) {
					pushContribution( ea.param, ea.blendMode, abProfile_.priority, ++orderKey,
									  1.0f - effectiveBlend, ea.value );
				}
			}
			for ( uint32_t b = 0u; b < std::min( abProfile_.countB, kMaxAbProfileEntries ); ++b ) {
				const AbProfileEntry& eb = abProfile_.profileB[b];
				if ( eb.enabled == 0u ) {
					continue;
				}
				bool inA = false;
				for ( uint32_t a = 0u; a < std::min( abProfile_.countA, kMaxAbProfileEntries ); ++a ) {
					if ( abProfile_.profileA[a].enabled != 0u && abProfile_.profileA[a].param == eb.param ) {
						inA = true;
						break;
					}
				}
				if ( !inA && effectiveBlend > 1e-5f ) {
					pushContribution( eb.param, eb.blendMode, abProfile_.priority, ++orderKey, effectiveBlend,
									  eb.value );
				}
			}
		}

		// 12. Live Remote Show-Control Overrides & Sandboxed Modding VM Proposals.
		for ( const auto& ov : remoteOverrides_ ) {
			if ( ov.active != 0u ) {
				pushContribution( ov.param, ov.blendMode, ov.priority, ++orderKey, 1.0f, ov.value );
			}
		}
		for ( const auto& vp : vmProposals_ ) {
			pushContribution( vp.param, vp.blendMode, vp.priority, ++orderKey, clamp01( vp.weight ), vp.value );
		}
		vmProposals_.clear();

		if ( takeRecordingActive_ ) {
			pushContribution( AutomationParamId::TakeCaptureActive01, BlendMode::Override, 190, ++orderKey,
							  1.0f, 1.0f );
		}

		// 13. Resolve Unified Zero-Alloc Blend Stack.
		resolveBlendStack();

		// 14. NON-BYPASSABLE Final-Stage Safety & Accessibility Governor (runs LAST!).
		applyFinalSafetyGovernor();

		// Track persistent environmental decay/weather state.
		accumulatedDecaySec_ +=
			static_cast<double>( dt ) *
			static_cast<double>(
				resolvedParams_[static_cast<size_t>( AutomationParamId::MaterialDecayTimelapseMult )] );
		lastWetness01_ = clamp01( input.effects.wetnessAndFog01 );
		lastOceanBeaufort_ = resolvedParams_[static_cast<size_t>( AutomationParamId::OceanBeaufortScale )];
		lastPowerGridVoltage01_ = resolvedParams_[static_cast<size_t>( AutomationParamId::PowerGridVoltage01 )];

		// 15. Compute deterministic 64-bit FNV-1a checksum & record zero-alloc Take Frame.
		lastStateChecksum_ = computeStateChecksum();
		if ( takeRecordingActive_ && takeFrames_.size() < config_.capacities.maxTakeFrames ) {
			takeFrames_.push_back( AutomationTakeFrame{ frameIndex_, 0u, clocks_.shotTimelineSec,
														clocks_.musical.samplePosition, lastStateChecksum_,
														resolvedParams_ } );
		}

		// 16. Populate & Dispatch ONLY Opted-In / Bound Domain Ports.
		const uint32_t dispatched = populateAndDispatchDomainPorts();
		vmGasConsumedFrame_ = 0u;

		summary.frameIndex = frameIndex_;
		summary.activeVolumeCount = activeVolumeCount;
		summary.activeTriggerCount = activeTriggerCount;
		summary.activeMasterCueCount = activeMasterCueCount;
		summary.horizonDirectiveCount = dirCount;
		summary.domainsDispatchedCount = dispatched;
		summary.lastFiredCueId = lastFiredCueId_;
		summary.lastFiredCueSampleDrift = lastFiredCueSampleDrift_;
		summary.stateChecksumFnv64 = lastStateChecksum_;
		summary.enabled = 1u;
		summary.cutFlushFrame = cutFlushThisFrame_ ? 1u : 0u;
		return summary;
	}
};

} // namespace engine::core::automation

#endif // ORRA_ENGINE_CORE_AUTOMATION_UNIVERSAL_AUTOMATION_DIRECTOR_HPP_INCLUDED
