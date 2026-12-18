#pragma once
#ifndef ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_HPP_INCLUDED
#define ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_HPP_INCLUDED

// Pure C++20 header-only implementation of OrraMetal's Automation Frontier Lane 4:
//   - Receding-Horizon Model Predictive Control (MPC) & Minimum-Jerk Trajectory Optimizer
//   - Lexicographic Null-Space Priority Constraint Arbitration (Tiers 0..3)
//   - Signal Temporal Logic (STL/CEP) Online Quantitative Robustness & Dwell Evaluator
//   - Compile-Time / Bind-Time Signal-Flow Feedback-Loop Stability Analyzer
//     (Iterative Tarjan SCC + Shifted Perron-Frobenius Spectral Radius + Algebraic Cycle Mitigation)
//   - Bit-Exact Trivially-Copyable POD Scrubbing Snapshots
//   - Console Automation Modes (Read / Touch / Latch / Write / Trim + Iterative RDP Thinning)
//   - MIDI 2.0 32-bit UMP CC Routing + GrandMA3 XML/JSON Cue-List Importer
//   - Extended Cross-Domain Targets & Authoritative Networked Master Cue Tick Sync
//   - Auto-DP / Auto-Scout QA Bot + "Directing by Intent" Semantic Macro Expander
//
// Strictly pure C++20 (no __OBJC__, no Metal, no Game/ includes), mirroring
// OrraMetal/Engine/Config/Core/Automation/predictive_control_stl_console_and_intent_automation_config.json.

#include "Engine/Core/Automation/PredictiveControlStlConsoleAndIntentAutomation.h"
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

// ============================================================================
// Strict Mirrored Config Schema:
//   OrraMetal/Engine/Config/Core/Automation/predictive_control_stl_console_and_intent_automation_config.json
// ============================================================================

struct PredictiveAutomationConfig {
	struct CapacitiesConfig {
		uint32_t maxMpcChannels = 0u;
		uint32_t maxMpcHorizonSteps = 0u;
		uint32_t maxConstraints = 0u;
		uint32_t maxStlSignals = 0u;
		uint32_t maxStlNodes = 0u;
		uint32_t maxStlRingHistory = 0u;
		uint32_t maxDagNodes = 0u;
		uint32_t maxDagEdges = 0u;
		uint32_t maxConsoleTracks = 0u;
		uint32_t maxConsoleKeyframesPerTrack = 0u;
		uint32_t maxConsoleCaptureSamples = 0u;
		uint32_t maxGrandMa3Cues = 0u;
		uint32_t maxNetworkedCuePeers = 0u;
		uint32_t maxNetworkedCueQueue = 0u;
		uint32_t maxQaWaypoints = 0u;
		uint32_t maxIntentMacros = 0u;
		uint32_t maxIntentBindingsPerMacro = 0u;
		uint32_t maxIntentLeafOverrides = 0u;
	};

	struct MpcConfig {
		uint32_t defaultHorizonSteps = 0u;
		float defaultStepDtSec = 0.0f;
		float minHorizonSec = 0.0f;
		float maxHorizonSec = 0.0f;
		float weightTrackingQ = 0.0f;
		float weightControlR = 0.0f;
		float weightJerkJ = 0.0f;
		float weightTerminalP = 0.0f;
		float maxVelocity = 0.0f;
		float maxAcceleration = 0.0f;
		float maxJerk = 0.0f;
		uint32_t solverIterations = 0u;
		float stepSizeSafetyScale = 0.0f;
		float convergenceTolerance = 0.0f;
	};

	struct ArbitrationConfig {
		float wcagMaxFlashesPerSec = 0.0f;
		float wcagMaxLuminanceDelta = 0.0f;
		float wcagMaxAudioPeakSplDb = 0.0f;
		float minWallClearanceCm = 0.0f;
		float nullSpaceProjectionTolerance = 0.0f;
		float feasibilityRelaxationEps = 0.0f;
	};

	struct StlConfig {
		float defaultSampleDtSec = 0.0f;
		float defaultRisingThreshold = 0.0f;
		float defaultFallingHysteresis = 0.0f;
		float defaultCooldownSec = 0.0f;
		float maxWindowSec = 0.0f;
	};

	struct DagStabilityConfig {
		float maxSafeLoopGain = 0.0f;
		float dampingTargetGain = 0.0f;
		uint32_t defaultDelayFrames = 0u;
		bool rejectUndampedPositiveFeedback = true;
	};

	struct ConsoleConfig {
		float rdpThinningEpsilon = 0.0f;
		float touchReleaseReturnSec = 0.0f;
		float trimMaxOffset = 0.0f;
		uint32_t midi2DefaultGroup = 0u;
		uint32_t midi2DefaultChannel = 0u;
	};

	struct NetworkSyncConfig {
		uint32_t serverTickRateHz = 0u;
		uint32_t maxAcceptableTickSkew = 0u;
		uint32_t defaultLeadTicks = 0u;
		uint32_t deterministicRollbackWindowTicks = 0u;
	};

	struct AutoScoutConfig {
		float exposureCorridorMinEv = 0.0f;
		float exposureCorridorMaxEv = 0.0f;
		float minCameraClearanceCm = 0.0f;
		float maxWcagFlashesPerSec = 0.0f;
		float maxLuminanceStepNits = 0.0f;
		float minSubjectContrastRatio = 0.0f;
	};

	struct IntentConfig {
		float defaultBlendDurationSec = 0.0f;
		bool allowLeafOverrides = true;
		float maxIntensityScale = 0.0f;
	};

	uint32_t schemaVersion = 0u;
	bool enabled = false;
	CapacitiesConfig capacities{};
	MpcConfig mpc{};
	ArbitrationConfig arbitration{};
	StlConfig stl{};
	DagStabilityConfig dagStability{};
	ConsoleConfig console{};
	NetworkSyncConfig networkSync{};
	AutoScoutConfig autoScout{};
	IntentConfig intent{};

	[[nodiscard]] MpcHorizonConfig makeDefaultMpcHorizonConfig() const noexcept {
		MpcHorizonConfig h{};
		h.horizonSteps = mpc.defaultHorizonSteps;
		h.stepDtSec = mpc.defaultStepDtSec;
		h.weightTrackingQ = mpc.weightTrackingQ;
		h.weightControlR = mpc.weightControlR;
		h.weightJerkJ = mpc.weightJerkJ;
		h.weightTerminalP = mpc.weightTerminalP;
		h.maxVelocity = mpc.maxVelocity;
		h.maxAcceleration = mpc.maxAcceleration;
		h.maxJerk = mpc.maxJerk;
		h.solverIterations = mpc.solverIterations;
		h.stepSizeSafetyScale = mpc.stepSizeSafetyScale;
		h.convergenceTolerance = mpc.convergenceTolerance;
		h.interpMode = MpcPreviewInterpMode::Linear;
		h.clampToParamTraits = 1u;
		return h;
	}

	[[nodiscard]] static engine::core::ConfigResult<PredictiveAutomationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		PredictiveAutomationConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		constexpr uint32_t kCapUpperSanity = 1000000u;
		r.requireObject( "capacities", [&]( engine::core::ConfigReader& c ) {
			cfg.capacities.maxMpcChannels = c.requireUintAtLeast( "max_mpc_channels", 1u, kCapUpperSanity );
			cfg.capacities.maxMpcHorizonSteps =
				c.requireUintAtLeast( "max_mpc_horizon_steps", 2u, kCapUpperSanity );
			cfg.capacities.maxConstraints = c.requireUintAtLeast( "max_constraints", 1u, kCapUpperSanity );
			cfg.capacities.maxStlSignals = c.requireUintAtLeast( "max_stl_signals", 1u, kCapUpperSanity );
			cfg.capacities.maxStlNodes = c.requireUintAtLeast( "max_stl_nodes", 1u, kCapUpperSanity );
			cfg.capacities.maxStlRingHistory =
				c.requireUintAtLeast( "max_stl_ring_history", 2u, kCapUpperSanity );
			cfg.capacities.maxDagNodes = c.requireUintAtLeast( "max_dag_nodes", 1u, kCapUpperSanity );
			cfg.capacities.maxDagEdges = c.requireUintAtLeast( "max_dag_edges", 1u, kCapUpperSanity );
			cfg.capacities.maxConsoleTracks =
				c.requireUintAtLeast( "max_console_tracks", 1u, kCapUpperSanity );
			cfg.capacities.maxConsoleKeyframesPerTrack =
				c.requireUintAtLeast( "max_console_keyframes_per_track", 2u, kCapUpperSanity );
			cfg.capacities.maxConsoleCaptureSamples =
				c.requireUintAtLeast( "max_console_capture_samples", 2u, kCapUpperSanity );
			cfg.capacities.maxGrandMa3Cues = c.requireUintAtLeast( "max_grandma3_cues", 1u, kCapUpperSanity );
			cfg.capacities.maxNetworkedCuePeers =
				c.requireUintAtLeast( "max_networked_cue_peers", 1u, kCapUpperSanity );
			cfg.capacities.maxNetworkedCueQueue =
				c.requireUintAtLeast( "max_networked_cue_queue", 1u, kCapUpperSanity );
			cfg.capacities.maxQaWaypoints = c.requireUintAtLeast( "max_qa_waypoints", 1u, kCapUpperSanity );
			cfg.capacities.maxIntentMacros = c.requireUintAtLeast( "max_intent_macros", 1u, kCapUpperSanity );
			cfg.capacities.maxIntentBindingsPerMacro =
				c.requireUintAtLeast( "max_intent_bindings_per_macro", 1u, kCapUpperSanity );
			cfg.capacities.maxIntentLeafOverrides =
				c.requireUintAtLeast( "max_intent_leaf_overrides", 1u, kCapUpperSanity );
		} );

		r.requireObject( "mpc", [&]( engine::core::ConfigReader& m ) {
			cfg.mpc.defaultHorizonSteps = m.requireUintAtLeast( "default_horizon_steps", 2u, kCapUpperSanity );
			cfg.mpc.defaultStepDtSec = m.requireFloat( "default_step_dt_sec", 1e-4f, 1.0f );
			cfg.mpc.minHorizonSec = m.requireFloat( "min_horizon_sec", 0.05f, 30.0f );
			cfg.mpc.maxHorizonSec = m.requireFloat( "max_horizon_sec", 0.1f, 60.0f );
			cfg.mpc.weightTrackingQ = m.requireFloatAtLeast( "weight_tracking_q", 0.0f, 1e6f );
			cfg.mpc.weightControlR = m.requireFloatAtLeast( "weight_control_r", 1e-6f, 1e6f );
			cfg.mpc.weightJerkJ = m.requireFloatAtLeast( "weight_jerk_j", 0.0f, 1e6f );
			cfg.mpc.weightTerminalP = m.requireFloatAtLeast( "weight_terminal_p", 0.0f, 1e6f );
			cfg.mpc.maxVelocity = m.requireFloatAtLeast( "max_velocity", 1e-4f, 1e6f );
			cfg.mpc.maxAcceleration = m.requireFloatAtLeast( "max_acceleration", 1e-4f, 1e6f );
			cfg.mpc.maxJerk = m.requireFloatAtLeast( "max_jerk", 1e-4f, 1e7f );
			cfg.mpc.solverIterations = m.requireUintAtLeast( "solver_iterations", 1u, 10000u );
			cfg.mpc.stepSizeSafetyScale = m.requireFloat( "step_size_safety_scale", 0.05f, 1.0f );
			cfg.mpc.convergenceTolerance = m.requireFloat( "convergence_tolerance", 1e-9f, 1.0f );
			if ( m.ok() && cfg.mpc.minHorizonSec >= cfg.mpc.maxHorizonSec ) {
				m.fail( engine::core::ConfigErrorCode::RangeViolation, "max_horizon_sec",
						"max_horizon_sec must exceed min_horizon_sec" );
			}
			if ( m.ok() ) {
				const double defHorizonSec = static_cast<double>( cfg.mpc.defaultHorizonSteps ) *
											 static_cast<double>( cfg.mpc.defaultStepDtSec );
				if ( defHorizonSec + 1e-5 < static_cast<double>( cfg.mpc.minHorizonSec ) ||
					 defHorizonSec - 1e-5 > static_cast<double>( cfg.mpc.maxHorizonSec ) ) {
					m.fail( engine::core::ConfigErrorCode::RangeViolation, "default_horizon_steps",
							"default_horizon_steps * default_step_dt_sec must lie in [min_horizon_sec, "
							"max_horizon_sec]" );
				}
			}
		} );

		if ( r.ok() && cfg.mpc.defaultHorizonSteps > cfg.capacities.maxMpcHorizonSteps ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "mpc.default_horizon_steps",
					"default_horizon_steps must not exceed capacities.max_mpc_horizon_steps" );
		}

		r.requireObject( "arbitration", [&]( engine::core::ConfigReader& a ) {
			cfg.arbitration.wcagMaxFlashesPerSec = a.requireFloat( "wcag_max_flashes_per_sec", 0.5f, 3.0f );
			cfg.arbitration.wcagMaxLuminanceDelta = a.requireFloat( "wcag_max_luminance_delta", 0.01f, 0.5f );
			cfg.arbitration.wcagMaxAudioPeakSplDb =
				a.requireFloat( "wcag_max_audio_peak_spl_db", 60.0f, 105.0f );
			cfg.arbitration.minWallClearanceCm = a.requireFloatAtLeast( "min_wall_clearance_cm", 0.0f, 1e5f );
			cfg.arbitration.nullSpaceProjectionTolerance =
				a.requireFloat( "null_space_projection_tolerance", 1e-10f, 0.1f );
			cfg.arbitration.feasibilityRelaxationEps =
				a.requireFloat( "feasibility_relaxation_eps", 1e-9f, 0.1f );
		} );

		r.requireObject( "stl", [&]( engine::core::ConfigReader& s ) {
			cfg.stl.defaultSampleDtSec = s.requireFloat( "default_sample_dt_sec", 1e-4f, 10.0f );
			cfg.stl.defaultRisingThreshold = s.requireFloat( "default_rising_threshold", -1e6f, 1e6f );
			cfg.stl.defaultFallingHysteresis = s.requireFloat( "default_falling_hysteresis", -1e6f, 1e6f );
			cfg.stl.defaultCooldownSec = s.requireFloatAtLeast( "default_cooldown_sec", 0.0f, 3600.0f );
			cfg.stl.maxWindowSec = s.requireFloatAtLeast( "max_window_sec", 0.01f, 86400.0f );
			if ( s.ok() && cfg.stl.defaultFallingHysteresis > cfg.stl.defaultRisingThreshold ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "default_falling_hysteresis",
						"default_falling_hysteresis must be <= default_rising_threshold" );
			}
		} );

		r.requireObject( "dag_stability", [&]( engine::core::ConfigReader& d ) {
			cfg.dagStability.maxSafeLoopGain = d.requireFloat( "max_safe_loop_gain", 0.01f, 0.9999f );
			cfg.dagStability.dampingTargetGain = d.requireFloat( "damping_target_gain", 0.01f, 0.999f );
			cfg.dagStability.defaultDelayFrames = d.requireUintAtLeast( "default_delay_frames", 1u, 1024u );
			cfg.dagStability.rejectUndampedPositiveFeedback =
				d.requireBool( "reject_undamped_positive_feedback" );
			if ( d.ok() && cfg.dagStability.dampingTargetGain >= cfg.dagStability.maxSafeLoopGain ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "damping_target_gain",
						"damping_target_gain must be strictly less than max_safe_loop_gain" );
			}
		} );

		r.requireObject( "console", [&]( engine::core::ConfigReader& c ) {
			cfg.console.rdpThinningEpsilon = c.requireFloatAtLeast( "rdp_thinning_epsilon", 1e-7f, 1e4f );
			cfg.console.touchReleaseReturnSec = c.requireFloatAtLeast( "touch_release_return_sec", 0.0f, 60.0f );
			cfg.console.trimMaxOffset = c.requireFloatAtLeast( "trim_max_offset", 0.0f, 1e6f );
			cfg.console.midi2DefaultGroup = c.requireUint( "midi2_default_group", 0u, 15u );
			cfg.console.midi2DefaultChannel = c.requireUint( "midi2_default_channel", 0u, 15u );
		} );

		r.requireObject( "network_sync", [&]( engine::core::ConfigReader& n ) {
			cfg.networkSync.serverTickRateHz = n.requireUint( "server_tick_rate_hz", 10u, 1000u );
			cfg.networkSync.maxAcceptableTickSkew =
				n.requireUintAtLeast( "max_acceptable_tick_skew", 0u, 10000u );
			cfg.networkSync.defaultLeadTicks = n.requireUintAtLeast( "default_lead_ticks", 0u, 10000u );
			cfg.networkSync.deterministicRollbackWindowTicks =
				n.requireUintAtLeast( "deterministic_rollback_window_ticks", 1u, 100000u );
		} );

		r.requireObject( "auto_scout", [&]( engine::core::ConfigReader& q ) {
			cfg.autoScout.exposureCorridorMinEv = q.requireFloat( "exposure_corridor_min_ev", -12.0f, 12.0f );
			cfg.autoScout.exposureCorridorMaxEv = q.requireFloat( "exposure_corridor_max_ev", -12.0f, 12.0f );
			cfg.autoScout.minCameraClearanceCm = q.requireFloatAtLeast( "min_camera_clearance_cm", 0.0f, 1e5f );
			cfg.autoScout.maxWcagFlashesPerSec = q.requireFloat( "max_wcag_flashes_per_sec", 0.5f, 3.0f );
			cfg.autoScout.maxLuminanceStepNits = q.requireFloatAtLeast( "max_luminance_step_nits", 1.0f, 1e6f );
			cfg.autoScout.minSubjectContrastRatio =
				q.requireFloatAtLeast( "min_subject_contrast_ratio", 1.0f, 100.0f );
			if ( q.ok() && cfg.autoScout.exposureCorridorMinEv >= cfg.autoScout.exposureCorridorMaxEv ) {
				q.fail( engine::core::ConfigErrorCode::RangeViolation, "exposure_corridor_max_ev",
						"exposure_corridor_max_ev must exceed exposure_corridor_min_ev" );
			}
		} );

		r.requireObject( "intent", [&]( engine::core::ConfigReader& i ) {
			cfg.intent.defaultBlendDurationSec =
				i.requireFloatAtLeast( "default_blend_duration_sec", 0.0f, 120.0f );
			cfg.intent.allowLeafOverrides = i.requireBool( "allow_leaf_overrides" );
			cfg.intent.maxIntensityScale = i.requireFloat( "max_intensity_scale", 0.1f, 10.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PredictiveAutomationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PredictiveAutomationConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PredictiveAutomationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PredictiveAutomationConfig>(
			"Core/Automation/PredictiveControlStlConsoleAndIntentAutomation" );
	}
};

// ============================================================================
// Pure Analytical Helpers (Distinct Sub-Namespace: Zero Clashes)
// ============================================================================

namespace detail::predictive {

inline constexpr uint64_t kFnv1aOffsetBasis64 = 14695981039346656037ull;

template <class IntT> [[nodiscard]] inline uint64_t fnvHashInt( uint64_t seed, IntT v ) noexcept {
	static_assert( std::is_integral_v<IntT> );
	return fnv1a64Bytes( seed, &v, sizeof( v ) );
}

[[nodiscard]] inline bool parseStrictFiniteDouble( std::string_view token, double& out ) noexcept {
	while ( !token.empty() && ( token.front() == ' ' || token.front() == '\t' ) ) {
		token.remove_prefix( 1u );
	}
	while ( !token.empty() && ( token.back() == ' ' || token.back() == '\t' ) ) {
		token.remove_suffix( 1u );
	}
	if ( token.empty() || token.size() >= 64u ) {
		return false;
	}
	std::array<char, 64> buf{};
	std::memcpy( buf.data(), token.data(), token.size() );
	buf[token.size()] = '\0';
	char* endPtr = nullptr;
	errno = 0;
#if defined( __APPLE__ )
	const double v = ::strtod_l( buf.data(), &endPtr, LC_C_LOCALE );
#else
	const double v = std::strtod( buf.data(), &endPtr );
#endif
	if ( endPtr != buf.data() + token.size() || !std::isfinite( v ) || ( errno == ERANGE && v != 0.0 ) ) {
		return false;
	}
	out = v;
	return true;
}

[[nodiscard]] inline bool parseStrictUint32( std::string_view token, uint32_t& out ) noexcept {
	while ( !token.empty() && ( token.front() == ' ' || token.front() == '\t' ) ) {
		token.remove_prefix( 1u );
	}
	while ( !token.empty() && ( token.back() == ' ' || token.back() == '\t' ) ) {
		token.remove_suffix( 1u );
	}
	if ( token.empty() ) {
		return false;
	}
	uint32_t v = 0u;
	const auto [ptr, ec] = std::from_chars( token.data(), token.data() + token.size(), v );
	if ( ec != std::errc{} || ptr != token.data() + token.size() ) {
		return false;
	}
	out = v;
	return true;
}

struct ParamNameEntry {
	std::string_view name;
	AutomationParamId id;
};

inline constexpr std::array<ParamNameEntry, 36> kNamedAutomationParams = { {
	{ "CameraFocusDistanceM", AutomationParamId::CameraFocusDistanceM },
	{ "CameraFocalLengthMm", AutomationParamId::CameraFocalLengthMm },
	{ "CameraApertureFStop", AutomationParamId::CameraApertureFStop },
	{ "CameraExposureBiasEv", AutomationParamId::CameraExposureBiasEv },
	{ "CameraDutchRollDeg", AutomationParamId::CameraDutchRollDeg },
	{ "CameraFovWarpFactor", AutomationParamId::CameraFovWarpFactor },
	{ "CameraHandheldTrauma01", AutomationParamId::CameraHandheldTrauma01 },
	{ "CameraTrackSpeedMult", AutomationParamId::CameraTrackSpeedMult },
	{ "LightingKeyDimmer01", AutomationParamId::LightingKeyDimmer01 },
	{ "LightingFillDimmer01", AutomationParamId::LightingFillDimmer01 },
	{ "LightingRimDimmer01", AutomationParamId::LightingRimDimmer01 },
	{ "LightingNegativeFill01", AutomationParamId::LightingNegativeFill01 },
	{ "LightingCctKelvin", AutomationParamId::LightingCctKelvin },
	{ "LightingStrobeRateHz", AutomationParamId::LightingStrobeRateHz },
	{ "LightingPendulumImpulse", AutomationParamId::LightingPendulumImpulse },
	{ "HeroEyeCatchlightBoost", AutomationParamId::HeroEyeCatchlightBoost },
	{ "HeroRimAccent01", AutomationParamId::HeroRimAccent01 },
	{ "CinemaHalation01", AutomationParamId::CinemaHalation01 },
	{ "CinemaFilmGrain01", AutomationParamId::CinemaFilmGrain01 },
	{ "CinemaDualIsoGainEv", AutomationParamId::CinemaDualIsoGainEv },
	{ "FilterProMist01", AutomationParamId::FilterProMist01 },
	{ "FilterAnamorphicStreak01", AutomationParamId::FilterAnamorphicStreak01 },
	{ "NubisCloudCoverage01", AutomationParamId::NubisCloudCoverage01 },
	{ "NubisGodRayGapAlign01", AutomationParamId::NubisGodRayGapAlign01 },
	{ "SkyTurbidity", AutomationParamId::SkyTurbidity },
	{ "SkyAuroraIntensity01", AutomationParamId::SkyAuroraIntensity01 },
	{ "StreamPrefetchRadiusM", AutomationParamId::StreamPrefetchRadiusM },
	{ "ClusterLodBias", AutomationParamId::ClusterLodBias },
	{ "DynamicResScale", AutomationParamId::DynamicResScale },
	{ "OceanBeaufortScale", AutomationParamId::OceanBeaufortScale },
	{ "PowerGridVoltage01", AutomationParamId::PowerGridVoltage01 },
	{ "EmArcDischarge01", AutomationParamId::EmArcDischarge01 },
	{ "AcousticPortalAperture01", AutomationParamId::AcousticPortalAperture01 },
	{ "MusicIntensity01", AutomationParamId::MusicIntensity01 },
	{ "AudioMasterPeakSplDb", AutomationParamId::AudioMasterPeakSplDb },
	{ "SurfaceWetnessAccel", AutomationParamId::SurfaceWetnessAccel },
} };

[[nodiscard]] inline bool parseAutomationParamId( std::string_view text, AutomationParamId& out ) noexcept {
	for ( const ParamNameEntry& e : kNamedAutomationParams ) {
		if ( e.name == text ) {
			out = e.id;
			return true;
		}
	}
	uint32_t raw = 0u;
	if ( parseStrictUint32( text, raw ) && raw < static_cast<uint32_t>( kAutomationParamCount ) ) {
		out = static_cast<AutomationParamId>( raw );
		return true;
	}
	return false;
}

[[nodiscard]] inline uint64_t computeNetworkCuePacketChecksum( const NetworkedMasterCuePacket& pkt ) noexcept {
	uint64_t h = kFnv1aOffsetBasis64;
	h = fnvHashInt( h, pkt.cueId );
	h = fnvHashInt( h, pkt.sequenceNumber );
	h = fnvHashInt( h, pkt.issuedAtServerTick );
	h = fnvHashInt( h, pkt.executeAtTick );
	h = fnvHashInt( h, static_cast<uint16_t>( pkt.targetParam ) );
	h = fnvHashInt( h, static_cast<uint8_t>( pkt.extDomain ) );
	h = fnvHashInt( h, pkt.isExtendedTarget );
	h = fnv1a64Float( h, pkt.targetValue );
	h = fnv1a64Float( h, pkt.fadeDurationSec );
	return h;
}

[[nodiscard]] inline uint64_t computeSnapshotChecksum( const AutomationEngineSnapshotPod& s ) noexcept {
	uint64_t h = kFnv1aOffsetBasis64;
	h = fnvHashInt( h, s.magic );
	h = fnvHashInt( h, s.version );
	h = fnvHashInt( h, s.flags );
	h = fnvHashInt( h, s.snapshotTick );
	h = fnv1a64Double( h, s.simTimeSec );

	const uint32_t mpcN = std::min( s.mpcChannelCount, kSnapshotMaxMpcChannels );
	h = fnvHashInt( h, mpcN );
	for ( uint32_t i = 0u; i < mpcN; ++i ) {
		const MpcStatePod& m = s.mpcChannels[i];
		h = fnvHashInt( h, m.channelId );
		h = fnvHashInt( h, static_cast<uint16_t>( m.targetParam ) );
		h = fnvHashInt( h, m.active );
		h = fnvHashInt( h, m.initialized );
		h = fnv1a64Float( h, m.value );
		h = fnv1a64Float( h, m.velocity );
		h = fnv1a64Float( h, m.prevVelocity );
		h = fnv1a64Float( h, m.prevPrevVelocity );
		h = fnv1a64Float( h, m.acceleration );
		h = fnv1a64Float( h, m.jerk );
		h = fnv1a64Float( h, m.lastTarget );
		h = fnv1a64Float( h, m.lastOptimalControl );
		h = fnv1a64Float( h, m.lastObjectiveCost );
		h = fnv1a64Float( h, m.peakAbsJerk );
		h = fnvHashInt( h, m.lastSolverIterations );
		h = fnvHashInt( h, m.stepCount );
	}

	h = fnv1a64Double( h, s.stlSimTimeSec );
	const uint32_t sigN = std::min( s.stlSignalCount, kSnapshotMaxStlSignals );
	const uint32_t ringN = std::min( s.stlRingCount, kSnapshotMaxStlRingSamples );
	const uint32_t monN = std::min( s.stlMonitorCount, kSnapshotMaxStlMonitors );
	h = fnvHashInt( h, sigN );
	h = fnvHashInt( h, ringN );
	h = fnvHashInt( h, s.stlRingWriteHead );
	h = fnvHashInt( h, monN );
	for ( uint32_t i = 0u; i < ringN; ++i ) {
		h = fnv1a64Double( h, s.stlTimestampsSec[i] );
	}
	for ( uint32_t sg = 0u; sg < sigN; ++sg ) {
		for ( uint32_t i = 0u; i < ringN; ++i ) {
			h = fnv1a64Float( h, s.stlSignalSamples[sg * kSnapshotMaxStlRingSamples + i] );
		}
	}
	for ( uint32_t i = 0u; i < monN; ++i ) {
		const StlMonitorRuntimePod& m = s.stlMonitors[i];
		h = fnv1a64Float( h, m.lastRobustness );
		h = fnv1a64Float( h, m.cooldownRemainingSec );
		h = fnvHashInt( h, m.triggerCount );
		h = fnvHashInt( h, m.suppressedByCooldownCount );
		h = fnvHashInt( h, m.latched );
		h = fnvHashInt( h, m.hasEvaluated );
	}

	h = fnv1a64Double( h, s.consolePlayheadSec );
	const uint32_t trN = std::min( s.consoleTrackCount, kSnapshotMaxConsoleTracks );
	h = fnvHashInt( h, trN );
	for ( uint32_t i = 0u; i < trN; ++i ) {
		const ConsoleTrackRuntimePod& t = s.consoleTracks[i];
		h = fnvHashInt( h, t.trackId );
		h = fnvHashInt( h, static_cast<uint16_t>( t.targetParam ) );
		h = fnvHashInt( h, static_cast<uint8_t>( t.mode ) );
		h = fnvHashInt( h, t.active );
		h = fnvHashInt( h, t.isTouched );
		h = fnvHashInt( h, t.latchActive );
		h = fnvHashInt( h, t.punchActive );
		h = fnv1a64Double( h, t.punchInTimeSec );
		h = fnv1a64Double( h, t.lastSampleTimeSec );
		h = fnv1a64Float( h, t.lastOutputValue );
		h = fnv1a64Float( h, t.lastTouchedValue );
		h = fnv1a64Float( h, t.returnStartValue );
		h = fnv1a64Float( h, t.returnElapsedSec );
		h = fnv1a64Float( h, t.trimOffset );
		h = fnvHashInt( h, t.keyframeCount );
		h = fnvHashInt( h, t.capturedSampleCount );
		h = fnvHashInt( h, t.lastThinnedCount );
	}

	h = fnvHashInt( h, s.networkServerTick );
	h = fnvHashInt( h, s.networkCueSequenceCounter );
	const uint32_t peerN = std::min( s.networkPeerCount, kSnapshotMaxNetworkedPeers );
	const uint32_t cueN = std::min( s.networkPendingCueCount, kSnapshotMaxNetworkedCues );
	h = fnvHashInt( h, peerN );
	h = fnvHashInt( h, cueN );
	for ( uint32_t i = 0u; i < peerN; ++i ) {
		const NetworkedCuePeerState& p = s.networkPeers[i];
		h = fnvHashInt( h, p.peerId );
		h = fnvHashInt( h, p.rttTicks );
		h = fnvHashInt( h, p.currentTick );
		h = fnvHashInt( h, p.lastExecutedCueId );
		h = fnvHashInt( h, p.executedCueCount );
		h = fnvHashInt( h, p.lastExecutedTick );
		h = fnvHashInt( h, p.lastTickSkew );
		h = fnvHashInt( h, p.resyncRequired );
		h = fnvHashInt( h, p.active );
	}
	for ( uint32_t i = 0u; i < cueN; ++i ) {
		h = fnvHashInt( h, computeNetworkCuePacketChecksum( s.networkPendingCues[i] ) );
	}

	const ExtendedDomainTargetsOutput& ext = s.extendedTargets;
	h = fnv1a64Float( h, ext.stormFrontIntensity01 );
	h = fnv1a64Float( h, ext.atmosphericChargeKvPerM );
	h = fnv1a64Float( h, ext.precipitationRateMmPerHr );
	h = fnv1a64Float( h, ext.windShearMps );
	h = fnv1a64Float( h, ext.worldDataLayerWeight01 );
	h = fnv1a64Float( h, ext.proceduralStampDensity01 );
	h = fnv1a64Float( h, ext.biomeClimateBlend01 );
	h = fnv1a64Float( h, ext.hydrologyStageElevationM );
	h = fnv1a64Float( h, ext.hydrologyDischargeM3PerS );
	h = fnv1a64Float( h, ext.zoneVolumeOverrideWeight01 );
	h = fnv1a64Float( h, ext.groomStrandStiffnessScale );
	h = fnv1a64Float( h, ext.foliageWindCoupling01 );
	h = fnv1a64Float( h, ext.visBufferClusterLodScale );
	h = fnv1a64Float( h, ext.metalFxTemporalUpscaleRatio );
	h = fnv1a64Float( h, ext.splat4dgsBudgetScale01 );
	h = fnv1a64Float( h, ext.videoToolboxBitrateScale );
	h = fnvHashInt( h, ext.lastAuthoritativeCueTick );
	h = fnvHashInt( h, ext.lastAuthoritativeCueId );
	h = fnvHashInt( h, ext.activeNetworkedCueCount );
	return h;
}

} // namespace detail::predictive

// ============================================================================
// PredictiveAutomationSuite — Zero-Cost Disabled Path, Zero Steady-State Allocs
// ============================================================================

class PredictiveAutomationSuite {
	struct CustomIntentMacro {
		uint32_t macroId = 0u;
		uint32_t bindingOffset = 0u;
		uint32_t bindingCount = 0u;
		uint8_t active = 0u;
	};

	struct RdpSpanItem {
		uint32_t lo = 0u;
		uint32_t hi = 0u;
	};

	PredictiveAutomationConfig cfg_{};
	bool enabled_ = false;
	bool initialized_ = false;
	uint64_t simTick_ = 0ull;
	double simTimeSec_ = 0.0;

	// 1. MPC State & Pre-Allocated Scratch
	std::vector<MpcStatePod> mpcChannels_{};
	std::vector<double> mpcRefValues_{};
	std::vector<double> mpcRefWeights_{};
	std::vector<double> mpcU_{};
	std::vector<double> mpcY_{};
	std::vector<double> mpcUNext_{};
	std::vector<double> mpcPredX_{};
	std::vector<double> mpcGrad_{};
	std::vector<double> mpcD2_{};

	// 2. Lexicographic Priority Constraint Arbitration Storage & Pre-Allocated Scratch
	std::vector<PriorityConstraintRule> constraints_{};
	std::array<uint32_t, kAutomationParamCount> arbParamToLocal_{};
	std::vector<double> arbX_{};
	std::vector<double> arbMin_{};
	std::vector<double> arbMax_{};
	std::vector<PriorityConstraintTier> arbLimitTier_{};
	std::vector<uint8_t> arbClamped_{};
	std::vector<uint8_t> arbOverridden_{};
	std::vector<uint8_t> arbNullSolved_{};
	std::vector<double> arbBasisQ_{}; // Flat M_max * M_max row-major orthonormal basis
	std::vector<double> arbVecA_{};
	std::vector<double> arbVecAPerp_{};
	std::vector<double> arbVecDx_{};

	// 3. Signal Temporal Logic (STL/CEP) Storage & Online Ring
	std::vector<StlFormulaNode> stlNodes_{};
	std::vector<StlMonitorDesc> stlMonitorDescs_{};
	std::vector<StlMonitorRuntimePod> stlMonitorRuntimes_{};
	std::vector<double> stlTimestamps_{};
	std::vector<float> stlSignalRing_{}; // [sigIdx * ringCap + slot]
	std::vector<float> stlNodeRing_{};   // [nodeIdx * ringCap + slot]
	uint32_t stlActiveSignalCount_ = 0u;
	uint32_t stlRingWriteHead_ = 0u;
	uint32_t stlRingCount_ = 0u;
	double stlSimTimeSec_ = 0.0;

	// 4. Signal-Flow DAG Stability Analyzer Storage & Pre-Allocated Scratch
	uint32_t dagNodeCount_ = 0u;
	std::vector<SignalFlowEdge> dagEdges_{};
	std::vector<int32_t> dagHead_{};
	std::vector<int32_t> dagNext_{};
	std::vector<int32_t> dagDisc_{};
	std::vector<int32_t> dagLow_{};
	std::vector<uint8_t> dagOnStack_{};
	std::vector<uint32_t> dagTarjanStack_{};
	std::vector<uint32_t> dagDfsNode_{};
	std::vector<int32_t> dagDfsEdge_{};
	std::vector<uint32_t> dagSccIdOfNode_{};
	std::vector<uint32_t> dagSccMembers_{};
	std::vector<uint32_t> dagSccOffsets_{};
	std::vector<uint32_t> dagInDeg_{};
	std::vector<uint32_t> dagQueue_{};
	std::vector<uint8_t> dagCoreRemoved_{};
	std::vector<double> dagPowerCur_{};
	std::vector<double> dagPowerNext_{};
	std::vector<uint32_t> dagOutDegInScc_{};

	// 5. Console Automation, RDP Scratch, MIDI 2.0 & GrandMA3 Storage
	double consolePlayheadSec_ = 0.0;
	std::vector<ConsoleTrackRuntimePod> consoleTracks_{};
	std::vector<ConsoleKeyPoint> consoleKeyframes_{}; // [trackIdx * maxKeys + i]
	std::vector<ConsoleKeyPoint> consoleCapture_{};   // [trackIdx * maxCapture + i]
	std::vector<ConsoleKeyPoint> consoleMergeScratch_{};
	std::vector<uint8_t> rdpKeepFlags_{};
	std::vector<RdpSpanItem> rdpStack_{};
	std::vector<Midi2ParamBinding> midi2Bindings_{};
	std::vector<GrandMa3CueImportRecord> grandMa3Cues_{};

	// 6. Extended Cross-Domain Targets & Authoritative Networked Master Cues
	ExtendedDomainTargetsOutput extendedTargets_{};
	uint64_t networkServerTick_ = 0ull;
	uint32_t networkCueSeqCounter_ = 0u;
	std::vector<NetworkedCuePeerState> networkPeers_{};
	std::vector<NetworkedMasterCuePacket> networkCueQueue_{};
	std::vector<uint8_t> networkCueDispatched_{}; // [cueIdx * maxPeers + peerIdx]

	// 7. Auto-DP / Auto-Scout QA Bot Storage
	std::vector<AutoScoutWaypointAudit> qaAudits_{};

	// 8. "Directing by Intent" Semantic Macro Expander Storage
	std::vector<CustomIntentMacro> customIntentMacros_{};
	std::vector<ExpandedIntentBinding> customMacroBindings_{};
	std::vector<IntentLeafOverride> intentLeafOverrides_{};
	std::vector<ExpandedIntentBinding> expandedIntentBindings_{};

	// ------------------------------------------------------------------------
	// Internal Helper: MPC Projection onto Box Velocity & Acceleration Bounds
	// ------------------------------------------------------------------------
	static void projectMpcControls( double prevVel, double vMax, double aMaxStep, uint32_t n,
									double* u ) noexcept {
		const double clampedPrev = std::clamp( prevVel, -vMax, vMax );
		for ( uint32_t k = 0u; k < n; ++k ) {
			u[k] = std::clamp( u[k], -vMax, vMax );
		}
		for ( uint32_t k = 0u; k < n; ++k ) {
			const double p = ( k == 0u ) ? clampedPrev : u[k - 1u];
			const double lo = std::max( -vMax, p - aMaxStep );
			const double hi = std::min( vMax, p + aMaxStep );
			u[k] = std::clamp( u[k], lo, hi );
		}
		for ( uint32_t k = n; k > 1u; --k ) {
			const uint32_t idx = k - 2u;
			const double nxt = u[idx + 1u];
			const double lo = std::max( -vMax, nxt - aMaxStep );
			const double hi = std::min( vMax, nxt + aMaxStep );
			u[idx] = std::clamp( u[idx], lo, hi );
		}
		for ( uint32_t k = 0u; k < n; ++k ) {
			const double p = ( k == 0u ) ? clampedPrev : u[k - 1u];
			const double lo = std::max( -vMax, p - aMaxStep );
			const double hi = std::min( vMax, p + aMaxStep );
			u[k] = std::clamp( u[k], lo, hi );
		}
	}

	// ------------------------------------------------------------------------
	// Internal Helper: Evaluate all STL AST nodes at a single ring slot
	// ------------------------------------------------------------------------
	void evaluateStlNodesAtSlot( uint32_t newestSlot, uint32_t validSampleCount ) noexcept {
		const uint32_t ringCap = cfg_.capacities.maxStlRingHistory;
		const uint32_t sigCap = cfg_.capacities.maxStlSignals;
		if ( ringCap == 0u || validSampleCount == 0u ) {
			return;
		}
		const double newestTime = stlTimestamps_[newestSlot];
		const uint32_t oldestSlot = ( newestSlot + ringCap - ( validSampleCount - 1u ) ) % ringCap;
		const double oldestTime = stlTimestamps_[oldestSlot];
		const double availableSpan = std::max( 0.0, newestTime - oldestTime );

		const uint32_t nodeCount = static_cast<uint32_t>( stlNodes_.size() );
		for ( uint32_t ni = 0u; ni < nodeCount; ++ni ) {
			const StlFormulaNode& node = stlNodes_[ni];
			float rho = -1.0f;
			if ( node.enabled == 0u ) {
				stlNodeRing_[static_cast<size_t>( ni ) * ringCap + newestSlot] = -1.0f;
				continue;
			}
			switch ( node.op ) {
				case StlOpKind::AtomGT: {
					const float sig =
						( node.signalSlot < sigCap )
							? stlSignalRing_[static_cast<size_t>( node.signalSlot ) * ringCap + newestSlot]
							: 0.0f;
					rho = std::isfinite( sig ) ? ( sig - node.threshold ) : -1.0f;
					break;
				}
				case StlOpKind::AtomLT: {
					const float sig =
						( node.signalSlot < sigCap )
							? stlSignalRing_[static_cast<size_t>( node.signalSlot ) * ringCap + newestSlot]
							: 0.0f;
					rho = std::isfinite( sig ) ? ( node.threshold - sig ) : -1.0f;
					break;
				}
				case StlOpKind::Not: {
					if ( node.childA < ni ) {
						rho = -stlNodeRing_[static_cast<size_t>( node.childA ) * ringCap + newestSlot];
					}
					break;
				}
				case StlOpKind::And: {
					if ( node.childA < ni && node.childB < ni ) {
						const float ra =
							stlNodeRing_[static_cast<size_t>( node.childA ) * ringCap + newestSlot];
						const float rb =
							stlNodeRing_[static_cast<size_t>( node.childB ) * ringCap + newestSlot];
						rho = std::min( ra, rb );
					}
					break;
				}
				case StlOpKind::Or: {
					if ( node.childA < ni && node.childB < ni ) {
						const float ra =
							stlNodeRing_[static_cast<size_t>( node.childA ) * ringCap + newestSlot];
						const float rb =
							stlNodeRing_[static_cast<size_t>( node.childB ) * ringCap + newestSlot];
						rho = std::max( ra, rb );
					}
					break;
				}
				case StlOpKind::AlwaysWindow:
				case StlOpKind::DwellAtLeast: {
					if ( node.childA < ni ) {
						const double winA = ( node.op == StlOpKind::DwellAtLeast )
												? 0.0
												: std::max( 0.0, static_cast<double>( node.windowStartSec ) );
						const double winB = std::clamp( static_cast<double>( node.windowEndSec ), winA,
														static_cast<double>( cfg_.stl.maxWindowSec ) );
						float minVal = std::numeric_limits<float>::max();
						bool foundAny = false;
						for ( uint32_t k = 0u; k < validSampleCount; ++k ) {
							const uint32_t slot = ( newestSlot + ringCap - k ) % ringCap;
							const double age = newestTime - stlTimestamps_[slot];
							if ( age + 1e-6 < winA ) {
								continue;
							}
							if ( age - 1e-6 > winB ) {
								break;
							}
							const float rv = stlNodeRing_[static_cast<size_t>( node.childA ) * ringCap + slot];
							minVal = std::min( minVal, rv );
							foundAny = true;
						}
						if ( !foundAny ) {
							rho = -1.0f;
						} else if ( availableSpan + 1e-6 < winB ) {
							// Full window/dwell duration has not elapsed since start of recording.
							const float deficit = static_cast<float>( availableSpan - winB );
							rho = std::min( minVal, deficit < -1e-4f ? deficit : -1e-4f );
						} else {
							rho = minVal;
						}
					}
					break;
				}
				case StlOpKind::EventuallyWindow: {
					if ( node.childA < ni ) {
						const double winA = std::max( 0.0, static_cast<double>( node.windowStartSec ) );
						const double winB = std::clamp( static_cast<double>( node.windowEndSec ), winA,
														static_cast<double>( cfg_.stl.maxWindowSec ) );
						float maxVal = -std::numeric_limits<float>::max();
						bool foundAny = false;
						for ( uint32_t k = 0u; k < validSampleCount; ++k ) {
							const uint32_t slot = ( newestSlot + ringCap - k ) % ringCap;
							const double age = newestTime - stlTimestamps_[slot];
							if ( age + 1e-6 < winA ) {
								continue;
							}
							if ( age - 1e-6 > winB ) {
								break;
							}
							const float rv = stlNodeRing_[static_cast<size_t>( node.childA ) * ringCap + slot];
							maxVal = std::max( maxVal, rv );
							foundAny = true;
						}
						rho = foundAny ? maxVal : -1.0f;
					}
					break;
				}
			}
			stlNodeRing_[static_cast<size_t>( ni ) * ringCap + newestSlot] = rho;
		}
	}

	// ------------------------------------------------------------------------
	// Internal Helper: Console Curve Evaluation & RDP Segment Splice
	// ------------------------------------------------------------------------
	[[nodiscard]] float evaluateConsoleCurveInternal( uint32_t trackIdx, double timeSec ) const noexcept {
		const ConsoleTrackRuntimePod& rt = consoleTracks_[trackIdx];
		const uint32_t n = rt.keyframeCount;
		if ( n == 0u ) {
			return automationParamTraits( rt.targetParam ).defaultValue;
		}
		const size_t base = static_cast<size_t>( trackIdx ) * cfg_.capacities.maxConsoleKeyframesPerTrack;
		if ( n == 1u || timeSec <= consoleKeyframes_[base].timeSec ) {
			return consoleKeyframes_[base].value;
		}
		if ( timeSec >= consoleKeyframes_[base + n - 1u].timeSec ) {
			return consoleKeyframes_[base + n - 1u].value;
		}
		uint32_t lo = 0u;
		uint32_t hi = n - 1u;
		while ( lo + 1u < hi ) {
			const uint32_t mid = lo + ( ( hi - lo ) >> 1u );
			if ( consoleKeyframes_[base + mid].timeSec <= timeSec ) {
				lo = mid;
			} else {
				hi = mid;
			}
		}
		const ConsoleKeyPoint& a = consoleKeyframes_[base + lo];
		const ConsoleKeyPoint& b = consoleKeyframes_[base + hi];
		const double dt = b.timeSec - a.timeSec;
		if ( dt <= 1e-12 ) {
			return b.value;
		}
		const float alpha = clamp01( static_cast<float>( ( timeSec - a.timeSec ) / dt ) );
		return lerpF( a.value, b.value, alpha );
	}

	void commitCapturedSegmentToTrack( uint32_t trackIdx ) noexcept {
		ConsoleTrackRuntimePod& rt = consoleTracks_[trackIdx];
		if ( rt.capturedSampleCount == 0u ) {
			return;
		}
		const uint32_t maxKeys = cfg_.capacities.maxConsoleKeyframesPerTrack;
		const uint32_t maxCap = cfg_.capacities.maxConsoleCaptureSamples;
		const size_t capBase = static_cast<size_t>( trackIdx ) * maxCap;
		const size_t keyBase = static_cast<size_t>( trackIdx ) * maxKeys;

		const uint32_t capCount = std::min( rt.capturedSampleCount, maxCap );
		const std::span<const ConsoleKeyPoint> rawSpan( consoleCapture_.data() + capBase, capCount );

		// Thin captured segment into consoleMergeScratch_ prefix first, then merge with preserved keyframes.
		uint32_t thinnedCount = 0u;
		// Reserve second half or temp slice: we use consoleMergeScratch_ sized to 2 * maxKeys.
		const std::span<ConsoleKeyPoint> thinnedOut( consoleMergeScratch_.data(), maxKeys );
		(void)thinKeyframesRdp( rawSpan, cfg_.console.rdpThinningEpsilon, thinnedOut, thinnedCount );
		rt.lastThinnedCount = thinnedCount;

		if ( thinnedCount == 0u ) {
			rt.capturedSampleCount = 0u;
			return;
		}

		const double segStart = thinnedOut[0].timeSec;
		const double segEnd = thinnedOut[thinnedCount - 1u].timeSec;
		const bool hasExistingCurve = ( rt.keyframeCount >= 2u );
		const double origFirstT = hasExistingCurve ? consoleKeyframes_[keyBase].timeSec : segStart;
		const double origLastT =
			hasExistingCurve ? consoleKeyframes_[keyBase + rt.keyframeCount - 1u].timeSec : segEnd;
		const double preAnchorT = segStart - 1e-4;
		const double postOffset =
			( rt.mode == ConsoleWriteMode::Touch )
				? std::max( 1e-4, static_cast<double>( cfg_.console.touchReleaseReturnSec ) )
				: 1e-4;
		const double postAnchorT = segEnd + postOffset;
		const float origBeforeVal =
			hasExistingCurve ? evaluateConsoleCurveInternal( trackIdx, segStart ) : thinnedOut[0].value;
		const float origAfterVal =
			hasExistingCurve ? evaluateConsoleCurveInternal( trackIdx, postAnchorT )
							 : thinnedOut[thinnedCount - 1u].value;

		ConsoleKeyPoint* merged = consoleMergeScratch_.data() + maxKeys;
		uint32_t mergedCount = 0u;

		// 1. Copy existing keyframes strictly before segStart
		for ( uint32_t i = 0u; i < rt.keyframeCount && mergedCount < maxKeys; ++i ) {
			const ConsoleKeyPoint& kp = consoleKeyframes_[keyBase + i];
			if ( kp.timeSec < preAnchorT - 1e-9 ) {
				merged[mergedCount++] = kp;
			}
		}
		// 1b. Insert boundary anchor before punch-in so prior curve remains undisturbed
		if ( hasExistingCurve && preAnchorT > origFirstT + 1e-9 && mergedCount < maxKeys ) {
			if ( mergedCount == 0u || merged[mergedCount - 1u].timeSec < preAnchorT - 1e-9 ) {
				merged[mergedCount++] = ConsoleKeyPoint{ preAnchorT, origBeforeVal, 1u };
			}
		}
		// 2. Insert thinned captured segment
		for ( uint32_t i = 0u; i < thinnedCount && mergedCount < maxKeys; ++i ) {
			merged[mergedCount++] = thinnedOut[i];
		}
		// 2b. Insert post-punch return anchor so curve after punch-out remains undisturbed
		if ( hasExistingCurve && postAnchorT < origLastT - 1e-9 && mergedCount < maxKeys ) {
			merged[mergedCount++] = ConsoleKeyPoint{ postAnchorT, origAfterVal, 1u };
		}
		// 3. Copy existing keyframes strictly after postAnchorT (or segEnd)
		const double resumeAfterT =
			( hasExistingCurve && postAnchorT < origLastT - 1e-9 ) ? postAnchorT : segEnd;
		for ( uint32_t i = 0u; i < rt.keyframeCount && mergedCount < maxKeys; ++i ) {
			const ConsoleKeyPoint& kp = consoleKeyframes_[keyBase + i];
			if ( kp.timeSec > resumeAfterT + 1e-9 ) {
				merged[mergedCount++] = kp;
			}
		}

		for ( uint32_t i = 0u; i < mergedCount; ++i ) {
			consoleKeyframes_[keyBase + i] = merged[i];
		}
		rt.keyframeCount = mergedCount;
		rt.capturedSampleCount = 0u;
	}

	// ------------------------------------------------------------------------
	// Internal Helper: Shifted Perron-Frobenius Spectral Radius on SCC
	// ------------------------------------------------------------------------
	void evaluateSccStabilityMetrics( uint32_t sccId, uint32_t memberBegin, uint32_t memberEnd,
									  double& outSpectralRadius, double& outLoopGain,
									  uint32_t& outCycleLength, bool& outIsSimpleCycle,
									  bool& outHasAlgebraicCycle ) noexcept {
		const uint32_t memberCount = memberEnd - memberBegin;
		outSpectralRadius = 0.0;
		outLoopGain = 0.0;
		outCycleLength = memberCount;
		outIsSimpleCycle = false;
		outHasAlgebraicCycle = false;

		if ( memberCount == 0u ) {
			return;
		}

		// Reset SCC-local degrees and Kahn's zero-delay topological check arrays.
		uint32_t internalEdgeCount = 0u;
		for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
			const uint32_t u = dagSccMembers_[i];
			dagOutDegInScc_[u] = 0u;
			dagInDeg_[u] = 0u;
			dagCoreRemoved_[u] = 0u;
		}
		double simpleCycleProd = 1.0;
		for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
			const uint32_t u = dagSccMembers_[i];
			for ( int32_t eIdx = dagHead_[u]; eIdx != -1; eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
				const SignalFlowEdge& e = dagEdges_[static_cast<size_t>( eIdx )];
				if ( dagSccIdOfNode_[e.toNode] == sccId ) {
					++internalEdgeCount;
					++dagOutDegInScc_[u];
					simpleCycleProd *= std::abs( static_cast<double>( e.gain ) );
					if ( e.delayFrames == 0u ) {
						++dagInDeg_[e.toNode];
					}
				}
			}
		}

		if ( internalEdgeCount == 0u ) {
			return;
		}

		// Check whether every node in the SCC has out-degree == 1 (exact simple cycle).
		bool allOutOne = ( internalEdgeCount == memberCount );
		if ( allOutOne ) {
			for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
				if ( dagOutDegInScc_[dagSccMembers_[i]] != 1u ) {
					allOutOne = false;
					break;
				}
			}
		}
		outIsSimpleCycle = allOutOne;

		// Kahn's topological sort over zero-delay edges inside this SCC.
		uint32_t qHead = 0u;
		uint32_t qTail = 0u;
		for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
			const uint32_t u = dagSccMembers_[i];
			if ( dagInDeg_[u] == 0u ) {
				dagQueue_[qTail++] = u;
			}
		}
		while ( qHead < qTail ) {
			const uint32_t u = dagQueue_[qHead++];
			dagCoreRemoved_[u] = 1u;
			for ( int32_t eIdx = dagHead_[u]; eIdx != -1; eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
				const SignalFlowEdge& e = dagEdges_[static_cast<size_t>( eIdx )];
				if ( dagSccIdOfNode_[e.toNode] == sccId && e.delayFrames == 0u ) {
					if ( dagInDeg_[e.toNode] > 0u ) {
						--dagInDeg_[e.toNode];
						if ( dagInDeg_[e.toNode] == 0u ) {
							dagQueue_[qTail++] = e.toNode;
						}
					}
				}
			}
		}
		outHasAlgebraicCycle = ( qTail < memberCount );

		// Shifted Perron-Frobenius power iteration on B = I + |A_S| (primitive for any SCC!).
		for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
			const uint32_t u = dagSccMembers_[i];
			dagPowerCur_[u] = 1.0;
		}
		double lambdaB = 1.0;
		constexpr uint32_t kPowerIters = 64u;
		for ( uint32_t iter = 0u; iter < kPowerIters; ++iter ) {
			for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
				const uint32_t u = dagSccMembers_[i];
				dagPowerNext_[u] = dagPowerCur_[u]; // Identity term I * v
			}
			for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
				const uint32_t u = dagSccMembers_[i];
				const double vu = dagPowerCur_[u];
				for ( int32_t eIdx = dagHead_[u]; eIdx != -1; eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
					const SignalFlowEdge& e = dagEdges_[static_cast<size_t>( eIdx )];
					if ( dagSccIdOfNode_[e.toNode] == sccId ) {
						dagPowerNext_[e.toNode] += std::abs( static_cast<double>( e.gain ) ) * vu;
					}
				}
			}
			double normSq = 0.0;
			double rayleighNum = 0.0;
			double rayleighDen = 0.0;
			for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
				const uint32_t u = dagSccMembers_[i];
				const double nx = dagPowerNext_[u];
				const double cx = dagPowerCur_[u];
				normSq += nx * nx;
				rayleighNum += cx * nx;
				rayleighDen += cx * cx;
			}
			if ( rayleighDen > 1e-18 ) {
				lambdaB = rayleighNum / rayleighDen;
			}
			if ( normSq <= 1e-24 ) {
				lambdaB = 1.0;
				break;
			}
			const double invNorm = 1.0 / std::sqrt( normSq );
			for ( uint32_t i = memberBegin; i < memberEnd; ++i ) {
				const uint32_t u = dagSccMembers_[i];
				dagPowerCur_[u] = dagPowerNext_[u] * invNorm;
			}
		}

		outSpectralRadius = std::max( 0.0, lambdaB - 1.0 );
		if ( outIsSimpleCycle ) {
			outLoopGain = simpleCycleProd;
		} else {
			outLoopGain = ( outSpectralRadius >= 1.0 )
							  ? std::pow( outSpectralRadius, static_cast<double>( memberCount ) )
							  : outSpectralRadius;
		}
	}

	void applyExtendedFieldTarget( ExtendedAutomationTargetDomain domain, uint8_t fieldSlot,
								   float value ) noexcept {
		if ( !std::isfinite( value ) ) {
			return;
		}
		switch ( domain ) {
			case ExtendedAutomationTargetDomain::WeatherAndAtmosphericElectricity:
				if ( fieldSlot == 0u ) {
					extendedTargets_.stormFrontIntensity01 = clamp01( value );
				} else if ( fieldSlot == 1u ) {
					extendedTargets_.atmosphericChargeKvPerM = clampF( value, 0.0f, 100.0f );
				} else if ( fieldSlot == 2u ) {
					extendedTargets_.precipitationRateMmPerHr = clampF( value, 0.0f, 500.0f );
				} else {
					extendedTargets_.windShearMps = clampF( value, 0.0f, 120.0f );
				}
				break;
			case ExtendedAutomationTargetDomain::DecimaWorldDataLayersAndStamps:
				if ( fieldSlot == 0u ) {
					extendedTargets_.worldDataLayerWeight01 = clamp01( value );
				} else if ( fieldSlot == 1u ) {
					extendedTargets_.proceduralStampDensity01 = clamp01( value );
				} else {
					extendedTargets_.biomeClimateBlend01 = clamp01( value );
				}
				break;
			case ExtendedAutomationTargetDomain::HydrologyAndZoneVolumes:
				if ( fieldSlot == 0u ) {
					extendedTargets_.hydrologyStageElevationM = clampF( value, -100.0f, 500.0f );
				} else if ( fieldSlot == 1u ) {
					extendedTargets_.hydrologyDischargeM3PerS = clampF( value, 0.0f, 100000.0f );
				} else {
					extendedTargets_.zoneVolumeOverrideWeight01 = clamp01( value );
				}
				break;
			case ExtendedAutomationTargetDomain::GroomAndFoliageDynamics:
				if ( fieldSlot == 0u ) {
					extendedTargets_.groomStrandStiffnessScale = clampF( value, 0.05f, 10.0f );
				} else {
					extendedTargets_.foliageWindCoupling01 = clamp01( value );
				}
				break;
			case ExtendedAutomationTargetDomain::VisBufferMetalFx4dgsAndMedia:
				if ( fieldSlot == 0u ) {
					extendedTargets_.visBufferClusterLodScale = clampF( value, 0.25f, 4.0f );
				} else if ( fieldSlot == 1u ) {
					extendedTargets_.metalFxTemporalUpscaleRatio = clampF( value, 0.5f, 1.0f );
				} else if ( fieldSlot == 2u ) {
					extendedTargets_.splat4dgsBudgetScale01 = clamp01( value );
				} else {
					extendedTargets_.videoToolboxBitrateScale = clampF( value, 0.1f, 4.0f );
				}
				break;
			case ExtendedAutomationTargetDomain::AuthoritativeNetworkedMasterCues:
			case ExtendedAutomationTargetDomain::Count:
				break;
		}
	}

	void appendIntentBinding( std::span<ExpandedIntentBinding> outSpan, uint32_t& count,
							  uint32_t& leafOverridesApplied, AutomationParamId param, float targetAtFull,
							  float intensityScale, float blendDurationSec, int32_t priority,
							  BlendMode blendMode, bool applyLeafOverrides ) noexcept {
		if ( count >= static_cast<uint32_t>( outSpan.size() ) ) {
			return;
		}
		const AutomationParamTraits traits = automationParamTraits( param );
		float resolved = clampF( lerpF( traits.defaultValue, targetAtFull, intensityScale ), traits.minValue,
								 traits.maxValue );
		// Enforce WCAG strobe ceiling on macro-expanded intents too.
		if ( param == AutomationParamId::LightingStrobeRateHz ) {
			resolved = std::min( resolved, cfg_.arbitration.wcagMaxFlashesPerSec );
		} else if ( param == AutomationParamId::AudioMasterPeakSplDb ) {
			resolved = std::min( resolved, cfg_.arbitration.wcagMaxAudioPeakSplDb );
		}

		uint8_t overridden = 0u;
		BlendMode finalBlend = blendMode;
		if ( applyLeafOverrides && cfg_.intent.allowLeafOverrides ) {
			for ( const IntentLeafOverride& ov : intentLeafOverrides_ ) {
				if ( ov.enabled != 0u && ov.targetParam == param ) {
					float ovVal = clampF( ov.value, traits.minValue, traits.maxValue );
					if ( param == AutomationParamId::LightingStrobeRateHz ) {
						ovVal = std::min( ovVal, cfg_.arbitration.wcagMaxFlashesPerSec );
					}
					resolved = ovVal;
					finalBlend = ov.blendMode;
					overridden = 1u;
					++leafOverridesApplied;
					break;
				}
			}
		}

		ExpandedIntentBinding b{};
		b.targetParam = param;
		b.isExtendedTarget = 0u;
		b.blendMode = finalBlend;
		b.overriddenByLeaf = overridden;
		b.priority = priority;
		b.baseDefaultValue = traits.defaultValue;
		b.resolvedValue = resolved;
		b.blendDurationSec = blendDurationSec;
		outSpan[count++] = b;
	}

	void appendExtendedIntentBinding( std::span<ExpandedIntentBinding> outSpan, uint32_t& count,
									  ExtendedAutomationTargetDomain extDomain, uint8_t fieldSlot,
									  float baseDefault, float targetAtFull, float intensityScale,
									  float blendDurationSec, int32_t priority ) noexcept {
		if ( count >= static_cast<uint32_t>( outSpan.size() ) ) {
			return;
		}
		ExpandedIntentBinding b{};
		b.extDomain = extDomain;
		b.isExtendedTarget = 1u;
		b.extFieldSlot = fieldSlot;
		b.blendMode = BlendMode::Override;
		b.priority = priority;
		b.baseDefaultValue = baseDefault;
		b.resolvedValue = lerpF( baseDefault, targetAtFull, intensityScale );
		b.blendDurationSec = blendDurationSec;
		outSpan[count++] = b;
	}

public:
	PredictiveAutomationSuite() noexcept { arbParamToLocal_.fill( kInvalidAutomationHandle ); }

	void resetAll() noexcept {
		enabled_ = false;
		initialized_ = false;
		simTick_ = 0ull;
		simTimeSec_ = 0.0;
		stlActiveSignalCount_ = 0u;
		stlRingWriteHead_ = 0u;
		stlRingCount_ = 0u;
		stlSimTimeSec_ = 0.0;
		dagNodeCount_ = 0u;
		consolePlayheadSec_ = 0.0;
		networkServerTick_ = 0ull;
		networkCueSeqCounter_ = 0u;
		extendedTargets_ = ExtendedDomainTargetsOutput{};
		arbParamToLocal_.fill( kInvalidAutomationHandle );

		auto releaseVec = []( auto& v ) noexcept {
			if ( v.capacity() > 0u ) {
				v.clear();
				v.shrink_to_fit();
			}
		};
		releaseVec( mpcChannels_ );
		releaseVec( mpcRefValues_ );
		releaseVec( mpcRefWeights_ );
		releaseVec( mpcU_ );
		releaseVec( mpcY_ );
		releaseVec( mpcUNext_ );
		releaseVec( mpcPredX_ );
		releaseVec( mpcGrad_ );
		releaseVec( mpcD2_ );
		releaseVec( constraints_ );
		releaseVec( arbX_ );
		releaseVec( arbMin_ );
		releaseVec( arbMax_ );
		releaseVec( arbLimitTier_ );
		releaseVec( arbClamped_ );
		releaseVec( arbOverridden_ );
		releaseVec( arbNullSolved_ );
		releaseVec( arbBasisQ_ );
		releaseVec( arbVecA_ );
		releaseVec( arbVecAPerp_ );
		releaseVec( arbVecDx_ );
		releaseVec( stlNodes_ );
		releaseVec( stlMonitorDescs_ );
		releaseVec( stlMonitorRuntimes_ );
		releaseVec( stlTimestamps_ );
		releaseVec( stlSignalRing_ );
		releaseVec( stlNodeRing_ );
		releaseVec( dagEdges_ );
		releaseVec( dagHead_ );
		releaseVec( dagNext_ );
		releaseVec( dagDisc_ );
		releaseVec( dagLow_ );
		releaseVec( dagOnStack_ );
		releaseVec( dagTarjanStack_ );
		releaseVec( dagDfsNode_ );
		releaseVec( dagDfsEdge_ );
		releaseVec( dagSccIdOfNode_ );
		releaseVec( dagSccMembers_ );
		releaseVec( dagSccOffsets_ );
		releaseVec( dagInDeg_ );
		releaseVec( dagQueue_ );
		releaseVec( dagCoreRemoved_ );
		releaseVec( dagPowerCur_ );
		releaseVec( dagPowerNext_ );
		releaseVec( dagOutDegInScc_ );
		releaseVec( consoleTracks_ );
		releaseVec( consoleKeyframes_ );
		releaseVec( consoleCapture_ );
		releaseVec( consoleMergeScratch_ );
		releaseVec( rdpKeepFlags_ );
		releaseVec( rdpStack_ );
		releaseVec( midi2Bindings_ );
		releaseVec( grandMa3Cues_ );
		releaseVec( networkPeers_ );
		releaseVec( networkCueQueue_ );
		releaseVec( networkCueDispatched_ );
		releaseVec( qaAudits_ );
		releaseVec( customIntentMacros_ );
		releaseVec( customMacroBindings_ );
		releaseVec( intentLeafOverrides_ );
		releaseVec( expandedIntentBindings_ );
	}

	void initialize( const PredictiveAutomationConfig& cfg ) {
		cfg_ = cfg;
		if ( !cfg.enabled ) {
			resetAll();
			return;
		}

		// Clear without freeing if re-initializing, then pre-allocate every buffer up front
		// so ALL steady-state runtime calls perform strictly ZERO heap allocations!
		enabled_ = true;
		initialized_ = true;
		simTick_ = 0ull;
		simTimeSec_ = 0.0;
		stlActiveSignalCount_ = 0u;
		stlRingWriteHead_ = 0u;
		stlRingCount_ = 0u;
		stlSimTimeSec_ = 0.0;
		dagNodeCount_ = 0u;
		consolePlayheadSec_ = 0.0;
		networkServerTick_ = 0ull;
		networkCueSeqCounter_ = 0u;
		extendedTargets_ = ExtendedDomainTargetsOutput{};
		arbParamToLocal_.fill( kInvalidAutomationHandle );

		const auto& cap = cfg_.capacities;

		// 1. MPC
		mpcChannels_.clear();
		mpcChannels_.reserve( cap.maxMpcChannels );
		mpcRefValues_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcRefWeights_.assign( cap.maxMpcHorizonSteps, 1.0 );
		mpcU_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcY_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcUNext_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcPredX_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcGrad_.assign( cap.maxMpcHorizonSteps, 0.0 );
		mpcD2_.assign( cap.maxMpcHorizonSteps, 0.0 );

		// 2. Lexicographic Arbitration (max unique AutomationParamId count = kAutomationParamCount)
		constraints_.clear();
		constraints_.reserve( cap.maxConstraints );
		arbX_.assign( kAutomationParamCount, 0.0 );
		arbMin_.assign( kAutomationParamCount, 0.0 );
		arbMax_.assign( kAutomationParamCount, 0.0 );
		arbLimitTier_.assign( kAutomationParamCount, PriorityConstraintTier::ArtisticStyle );
		arbClamped_.assign( kAutomationParamCount, 0u );
		arbOverridden_.assign( kAutomationParamCount, 0u );
		arbNullSolved_.assign( kAutomationParamCount, 0u );
		arbBasisQ_.assign( kAutomationParamCount * kAutomationParamCount, 0.0 );
		arbVecA_.assign( kAutomationParamCount, 0.0 );
		arbVecAPerp_.assign( kAutomationParamCount, 0.0 );
		arbVecDx_.assign( kAutomationParamCount, 0.0 );

		// 3. STL / CEP
		stlNodes_.clear();
		stlNodes_.reserve( cap.maxStlNodes );
		stlMonitorDescs_.clear();
		stlMonitorDescs_.reserve( cap.maxStlNodes );
		stlMonitorRuntimes_.clear();
		stlMonitorRuntimes_.reserve( cap.maxStlNodes );
		stlTimestamps_.assign( cap.maxStlRingHistory, 0.0 );
		stlSignalRing_.assign( static_cast<size_t>( cap.maxStlSignals ) * cap.maxStlRingHistory, 0.0f );
		stlNodeRing_.assign( static_cast<size_t>( cap.maxStlNodes ) * cap.maxStlRingHistory, -1.0f );

		// 4. Signal-Flow DAG Stability Analyzer
		dagEdges_.clear();
		dagEdges_.reserve( cap.maxDagEdges );
		dagHead_.assign( cap.maxDagNodes, -1 );
		dagNext_.assign( cap.maxDagEdges, -1 );
		dagDisc_.assign( cap.maxDagNodes, -1 );
		dagLow_.assign( cap.maxDagNodes, 0 );
		dagOnStack_.assign( cap.maxDagNodes, 0u );
		dagTarjanStack_.assign( cap.maxDagNodes, 0u );
		dagDfsNode_.assign( cap.maxDagNodes, 0u );
		dagDfsEdge_.assign( cap.maxDagNodes, -1 );
		dagSccIdOfNode_.assign( cap.maxDagNodes, 0u );
		dagSccMembers_.assign( cap.maxDagNodes, 0u );
		dagSccOffsets_.assign( static_cast<size_t>( cap.maxDagNodes ) + 1u, 0u );
		dagInDeg_.assign( cap.maxDagNodes, 0u );
		dagQueue_.assign( cap.maxDagNodes, 0u );
		dagCoreRemoved_.assign( cap.maxDagNodes, 0u );
		dagPowerCur_.assign( cap.maxDagNodes, 0.0 );
		dagPowerNext_.assign( cap.maxDagNodes, 0.0 );
		dagOutDegInScc_.assign( cap.maxDagNodes, 0u );

		// 5. Console Automation, RDP, MIDI 2.0, GrandMA3
		consoleTracks_.clear();
		consoleTracks_.reserve( cap.maxConsoleTracks );
		consoleKeyframes_.assign(
			static_cast<size_t>( cap.maxConsoleTracks ) * cap.maxConsoleKeyframesPerTrack,
			ConsoleKeyPoint{} );
		consoleCapture_.assign( static_cast<size_t>( cap.maxConsoleTracks ) * cap.maxConsoleCaptureSamples,
								ConsoleKeyPoint{} );
		consoleMergeScratch_.assign( static_cast<size_t>( cap.maxConsoleKeyframesPerTrack ) * 2u,
									 ConsoleKeyPoint{} );
		rdpKeepFlags_.assign( cap.maxConsoleCaptureSamples, 0u );
		rdpStack_.assign( cap.maxConsoleCaptureSamples, RdpSpanItem{} );
		midi2Bindings_.clear();
		midi2Bindings_.reserve( cap.maxConsoleTracks );
		grandMa3Cues_.clear();
		grandMa3Cues_.reserve( cap.maxGrandMa3Cues );

		// 6. Authoritative Networked Master Cues
		networkPeers_.clear();
		networkPeers_.reserve( cap.maxNetworkedCuePeers );
		networkCueQueue_.clear();
		networkCueQueue_.reserve( cap.maxNetworkedCueQueue );
		networkCueDispatched_.assign( static_cast<size_t>( cap.maxNetworkedCueQueue ) * cap.maxNetworkedCuePeers,
									  0u );

		// 7. Auto-DP / Auto-Scout QA Bot
		qaAudits_.clear();
		qaAudits_.reserve( cap.maxQaWaypoints );

		// 8. Directing by Intent Semantic Macro Expander
		customIntentMacros_.clear();
		customIntentMacros_.reserve( cap.maxIntentMacros );
		customMacroBindings_.clear();
		customMacroBindings_.reserve( static_cast<size_t>( cap.maxIntentMacros ) *
									  cap.maxIntentBindingsPerMacro );
		intentLeafOverrides_.clear();
		intentLeafOverrides_.reserve( cap.maxIntentLeafOverrides );
		expandedIntentBindings_.assign(
			std::max<size_t>( cap.maxIntentBindingsPerMacro, 32u ), ExpandedIntentBinding{} );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const PredictiveAutomationConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] const ExtendedDomainTargetsOutput& extendedTargets() const noexcept {
		return extendedTargets_;
	}

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		if ( !enabled_ ) {
			return 0u;
		}
		auto vecBytes = []( const auto& v ) noexcept -> size_t {
			using ElemT = typename std::remove_reference_t<decltype( v )>::value_type;
			return v.capacity() * sizeof( ElemT );
		};
		return vecBytes( mpcChannels_ ) + vecBytes( mpcRefValues_ ) + vecBytes( mpcRefWeights_ ) +
			   vecBytes( mpcU_ ) + vecBytes( mpcY_ ) + vecBytes( mpcUNext_ ) + vecBytes( mpcPredX_ ) +
			   vecBytes( mpcGrad_ ) + vecBytes( mpcD2_ ) + vecBytes( constraints_ ) + vecBytes( arbX_ ) +
			   vecBytes( arbMin_ ) + vecBytes( arbMax_ ) + vecBytes( arbLimitTier_ ) + vecBytes( arbClamped_ ) +
			   vecBytes( arbOverridden_ ) + vecBytes( arbNullSolved_ ) + vecBytes( arbBasisQ_ ) +
			   vecBytes( arbVecA_ ) + vecBytes( arbVecAPerp_ ) + vecBytes( arbVecDx_ ) + vecBytes( stlNodes_ ) +
			   vecBytes( stlMonitorDescs_ ) + vecBytes( stlMonitorRuntimes_ ) + vecBytes( stlTimestamps_ ) +
			   vecBytes( stlSignalRing_ ) + vecBytes( stlNodeRing_ ) + vecBytes( dagEdges_ ) +
			   vecBytes( dagHead_ ) + vecBytes( dagNext_ ) + vecBytes( dagDisc_ ) + vecBytes( dagLow_ ) +
			   vecBytes( dagOnStack_ ) + vecBytes( dagTarjanStack_ ) + vecBytes( dagDfsNode_ ) +
			   vecBytes( dagDfsEdge_ ) + vecBytes( dagSccIdOfNode_ ) + vecBytes( dagSccMembers_ ) +
			   vecBytes( dagSccOffsets_ ) + vecBytes( dagInDeg_ ) + vecBytes( dagQueue_ ) +
			   vecBytes( dagCoreRemoved_ ) + vecBytes( dagPowerCur_ ) + vecBytes( dagPowerNext_ ) +
			   vecBytes( dagOutDegInScc_ ) + vecBytes( consoleTracks_ ) + vecBytes( consoleKeyframes_ ) +
			   vecBytes( consoleCapture_ ) + vecBytes( consoleMergeScratch_ ) + vecBytes( rdpKeepFlags_ ) +
			   vecBytes( rdpStack_ ) + vecBytes( midi2Bindings_ ) + vecBytes( grandMa3Cues_ ) +
			   vecBytes( networkPeers_ ) + vecBytes( networkCueQueue_ ) + vecBytes( networkCueDispatched_ ) +
			   vecBytes( qaAudits_ ) + vecBytes( customIntentMacros_ ) + vecBytes( customMacroBindings_ ) +
			   vecBytes( intentLeafOverrides_ ) + vecBytes( expandedIntentBindings_ );
	}

	// ========================================================================
	// 1. Receding-Horizon MPC & Minimum-Jerk Trajectory Optimizer API
	// ========================================================================

	[[nodiscard]] uint32_t addMpcChannel( uint32_t channelId, AutomationParamId targetParam,
										  float initialValue ) noexcept {
		if ( !enabled_ || mpcChannels_.size() >= cfg_.capacities.maxMpcChannels ||
			 !std::isfinite( initialValue ) ) {
			return kInvalidAutomationHandle;
		}
		const AutomationParamTraits traits = automationParamTraits( targetParam );
		MpcStatePod st{};
		st.channelId = channelId;
		st.targetParam = targetParam;
		st.active = 1u;
		st.initialized = 1u;
		st.value = clampF( initialValue, traits.minValue, traits.maxValue );
		st.lastTarget = st.value;
		const uint32_t handle = static_cast<uint32_t>( mpcChannels_.size() );
		mpcChannels_.push_back( st );
		return handle;
	}

	[[nodiscard]] const MpcStatePod* mpcChannelState( uint32_t handle ) const noexcept {
		return ( enabled_ && handle < mpcChannels_.size() ) ? &mpcChannels_[handle] : nullptr;
	}

	[[nodiscard]] MpcStepDiagnostics stepMpcChannel( uint32_t handle, float frameDtSec,
													 std::span<const MpcPreviewPoint> previewPoints,
													 const MpcHorizonConfig* overrideHorizon = nullptr ) noexcept {
		MpcStepDiagnostics diag{};
		if ( !enabled_ || handle >= mpcChannels_.size() || !std::isfinite( frameDtSec ) || frameDtSec <= 0.0f ) {
			return diag;
		}

		MpcStatePod& st = mpcChannels_[handle];
		if ( st.active == 0u ) {
			return diag;
		}

		const MpcHorizonConfig hcfg =
			( overrideHorizon != nullptr ) ? *overrideHorizon : cfg_.makeDefaultMpcHorizonConfig();
		const uint32_t n = std::clamp( hcfg.horizonSteps, 2u, cfg_.capacities.maxMpcHorizonSteps );
		const double h = std::isfinite( hcfg.stepDtSec ) && hcfg.stepDtSec > 1e-5f
							 ? static_cast<double>( hcfg.stepDtSec )
							 : static_cast<double>( cfg_.mpc.defaultStepDtSec );
		const double wqBase = std::max( 0.0, static_cast<double>( hcfg.weightTrackingQ ) );
		const double wr = std::max( 1e-6, static_cast<double>( hcfg.weightControlR ) );
		const double wj = std::max( 0.0, static_cast<double>( hcfg.weightJerkJ ) );
		const double wp = std::max( 0.0, static_cast<double>( hcfg.weightTerminalP ) );
		const double vMax = std::max( 1e-4, static_cast<double>( hcfg.maxVelocity ) );
		const double aMax = std::max( 1e-4, static_cast<double>( hcfg.maxAcceleration ) );
		const double aMaxStep = aMax * h;
		const uint32_t maxIters = std::max( 1u, hcfg.solverIterations );
		const double safetyScale = std::clamp( static_cast<double>( hcfg.stepSizeSafetyScale ), 0.05, 1.0 );
		const double tol = std::max( 1e-9, static_cast<double>( hcfg.convergenceTolerance ) );

		// Resample preview trajectory onto discrete horizon grid t_k = (k + 1) * h.
		const size_t pCount = previewPoints.size();
		size_t pCursor = 0u;
		for ( uint32_t k = 0u; k < n; ++k ) {
			const double tk = static_cast<double>( k + 1u ) * h;
			double targetVal = static_cast<double>( st.lastTarget );
			double targetW = 1.0;
			if ( pCount == 1u ) {
				targetVal = std::isfinite( previewPoints[0].targetValue )
								? static_cast<double>( previewPoints[0].targetValue )
								: targetVal;
				targetW = std::isfinite( previewPoints[0].trackingWeight )
							  ? std::max( 0.0, static_cast<double>( previewPoints[0].trackingWeight ) )
							  : 1.0;
			} else if ( pCount > 1u ) {
				while ( pCursor + 2u < pCount &&
						static_cast<double>( previewPoints[pCursor + 1u].timeOffsetSec ) < tk ) {
					++pCursor;
				}
				const MpcPreviewPoint& p0 = previewPoints[pCursor];
				const MpcPreviewPoint& p1 = previewPoints[pCursor + 1u];
				if ( tk <= static_cast<double>( p0.timeOffsetSec ) ) {
					targetVal = static_cast<double>( p0.targetValue );
					targetW = std::max( 0.0, static_cast<double>( p0.trackingWeight ) );
				} else if ( tk >= static_cast<double>( p1.timeOffsetSec ) ) {
					targetVal = static_cast<double>( p1.targetValue );
					targetW = std::max( 0.0, static_cast<double>( p1.trackingWeight ) );
				} else if ( hcfg.interpMode == MpcPreviewInterpMode::StepHold ) {
					targetVal = static_cast<double>( p0.targetValue );
					targetW = std::max( 0.0, static_cast<double>( p0.trackingWeight ) );
				} else {
					const double dtSeg =
						static_cast<double>( p1.timeOffsetSec ) - static_cast<double>( p0.timeOffsetSec );
					const double alpha =
						( dtSeg > 1e-9 ) ? std::clamp( ( tk - p0.timeOffsetSec ) / dtSeg, 0.0, 1.0 ) : 0.0;
					targetVal = static_cast<double>( p0.targetValue ) +
								( static_cast<double>( p1.targetValue ) - static_cast<double>( p0.targetValue ) ) *
									alpha;
					targetW = std::max(
						0.0, static_cast<double>( p0.trackingWeight ) +
								 ( static_cast<double>( p1.trackingWeight ) -
								   static_cast<double>( p0.trackingWeight ) ) *
									 alpha );
				}
			}
			if ( !std::isfinite( targetVal ) ) {
				targetVal = static_cast<double>( st.value );
			}
			mpcRefValues_[k] = targetVal;
			mpcRefWeights_[k] = std::isfinite( targetW ) ? targetW : 1.0;
		}

		// Critically damped first-difference acceleration weight paired with jerk regularization
		// eliminates underdamped 6th-order biharmonic Gibbs overshoot on step transitions.
		const double wa = ( wj > 0.0 ) ? std::max( 2.0 * std::sqrt( wr * wj ), 0.75 * wj ) : 0.0;

		// Exact analytical Lipschitz bound L >= ||H||_2 for strictly convex quadratic J(u).
		double trackRowSum = 0.0;
		for ( uint32_t k = 0u; k < n; ++k ) {
			const double wqk =
				wqBase * mpcRefWeights_[k] + ( ( k + 1u == n ) ? wp : 0.0 );
			trackRowSum += static_cast<double>( k + 1u ) * wqk;
		}
		const double lipschitz = 2.0 * h * h * trackRowSum + 2.0 * wr + 8.0 * wa + 32.0 * wj;
		const double stepAlpha = ( lipschitz > 1e-12 ) ? ( safetyScale / lipschitz ) : 0.0;

		const double x0 = static_cast<double>( st.value );
		const double vPrev = std::clamp( static_cast<double>( st.velocity ), -vMax, vMax );
		const double vPrevPrev =
			std::clamp( vPrev - static_cast<double>( st.acceleration ) * h, -vMax, vMax );

		// Deterministic initial iterate directly from POD state (guarantees bit-exact snapshot replay!).
		for ( uint32_t k = 0u; k < n; ++k ) {
			mpcU_[k] = vPrev;
			mpcY_[k] = vPrev;
		}
		projectMpcControls( vPrev, vMax, aMaxStep, n, mpcU_.data() );
		for ( uint32_t k = 0u; k < n; ++k ) {
			mpcY_[k] = mpcU_[k];
		}

		double fistaT = 1.0;
		uint32_t itersUsed = 0u;
		bool converged = false;

		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			itersUsed = iter + 1u;

			// Exact trapezoidal state rollout x_{k+1} = x_k + 0.5 * h * (y_{k-1} + y_k)
			// matching the closed-loop trapezoidal plant integrator!
			double xCur = x0;
			for ( uint32_t k = 0u; k < n; ++k ) {
				const double yPrev = ( k == 0u ) ? vPrev : mpcY_[k - 1u];
				xCur += 0.5 * h * ( yPrev + mpcY_[k] );
				mpcPredX_[k] = xCur;
			}

			// Exact adjoint gradient of trapezoidal tracking + control effort
			double suffixGradX = 0.0;
			for ( uint32_t rk = n; rk > 0u; --rk ) {
				const uint32_t k = rk - 1u;
				const double wqk = wqBase * mpcRefWeights_[k] + ( ( k + 1u == n ) ? wp : 0.0 );
				const double gXk = 2.0 * wqk * ( mpcPredX_[k] - mpcRefValues_[k] );
				mpcGrad_[k] = 0.5 * h * gXk + h * suffixGradX + 2.0 * wr * mpcY_[k];
				suffixGradX += gXk;
			}

			// Exact gradient of critically damped first-difference acceleration term sum_k w_a (d^1 y_k)^2
			if ( wa > 0.0 ) {
				for ( uint32_t k = 0u; k < n; ++k ) {
					const double ym1 = ( k >= 1u ) ? mpcY_[k - 1u] : vPrev;
					const double d1Cur = mpcY_[k] - ym1;
					const double d1Next = ( k + 1u < n ) ? ( mpcY_[k + 1u] - mpcY_[k] ) : 0.0;
					mpcGrad_[k] += 2.0 * wa * ( d1Cur - d1Next );
				}
			}

			// Exact gradient of second-difference jerk term sum_k w_j (d^2 y_k)^2
			if ( wj > 0.0 ) {
				for ( uint32_t k = 0u; k < n; ++k ) {
					const double ym1 = ( k >= 1u ) ? mpcY_[k - 1u] : vPrev;
					const double ym2 = ( k >= 2u ) ? mpcY_[k - 2u] : ( ( k == 1u ) ? vPrev : vPrevPrev );
					mpcD2_[k] = mpcY_[k] - 2.0 * ym1 + ym2;
				}
				for ( uint32_t k = 0u; k < n; ++k ) {
					double jg = mpcD2_[k];
					if ( k + 1u < n ) {
						jg -= 2.0 * mpcD2_[k + 1u];
					}
					if ( k + 2u < n ) {
						jg += mpcD2_[k + 2u];
					}
					mpcGrad_[k] += 2.0 * wj * jg;
				}
			}

			// Projected gradient step onto velocity & acceleration box constraints
			for ( uint32_t k = 0u; k < n; ++k ) {
				mpcUNext_[k] = mpcY_[k] - stepAlpha * mpcGrad_[k];
			}
			projectMpcControls( vPrev, vMax, aMaxStep, n, mpcUNext_.data() );

			// Adaptive O'Donoghue-Candes gradient restart + FISTA momentum
			double restartDot = 0.0;
			double maxDelta = 0.0;
			for ( uint32_t k = 0u; k < n; ++k ) {
				const double du = mpcUNext_[k] - mpcU_[k];
				restartDot += ( mpcY_[k] - mpcUNext_[k] ) * du;
				maxDelta = std::max( maxDelta, std::abs( du ) );
			}

			if ( restartDot > 0.0 ) {
				fistaT = 1.0;
				for ( uint32_t k = 0u; k < n; ++k ) {
					mpcU_[k] = mpcUNext_[k];
					mpcY_[k] = mpcUNext_[k];
				}
			} else {
				const double tNext = 0.5 * ( 1.0 + std::sqrt( 1.0 + 4.0 * fistaT * fistaT ) );
				const double beta = ( fistaT - 1.0 ) / tNext;
				for ( uint32_t k = 0u; k < n; ++k ) {
					const double du = mpcUNext_[k] - mpcU_[k];
					mpcY_[k] = mpcUNext_[k] + beta * du;
					mpcU_[k] = mpcUNext_[k];
				}
				fistaT = tNext;
			}

			if ( iter >= 2u && maxDelta <= tol ) {
				converged = true;
				break;
			}
		}

		// Evaluate final objective cost & terminal predicted state
		double objCost = 0.0;
		double xFinal = x0;
		for ( uint32_t k = 0u; k < n; ++k ) {
			const double um1 = ( k >= 1u ) ? mpcU_[k - 1u] : vPrev;
			const double um2 = ( k >= 2u ) ? mpcU_[k - 2u] : ( ( k == 1u ) ? vPrev : vPrevPrev );
			xFinal += 0.5 * h * ( um1 + mpcU_[k] );
			const double wqk = wqBase * mpcRefWeights_[k] + ( ( k + 1u == n ) ? wp : 0.0 );
			const double err = xFinal - mpcRefValues_[k];
			const double d1 = mpcU_[k] - um1;
			const double d2 = mpcU_[k] - 2.0 * um1 + um2;
			objCost += wqk * err * err + wr * mpcU_[k] * mpcU_[k] + wa * d1 * d1 + wj * d2 * d2;
		}

		// Apply receding-horizon first control step with strict velocity, accel, and jerk clamps.
		const double dt = static_cast<double>( frameDtSec );
		const double u0 = mpcU_[0];
		const double rawAccel = ( u0 - static_cast<double>( st.velocity ) ) / h;
		double clampedAccel = std::clamp( rawAccel, -aMax, aMax );
		const bool hitAccelClamp = std::abs( rawAccel ) > aMax + 1e-6;

		if ( hcfg.maxJerk > 0.0f && st.stepCount > 0u ) {
			const double maxJStep = static_cast<double>( hcfg.maxJerk ) * dt;
			const double prevA = static_cast<double>( st.acceleration );
			clampedAccel = std::clamp( clampedAccel, prevA - maxJStep, prevA + maxJStep );
		}

		const double rawVel = static_cast<double>( st.velocity ) + clampedAccel * dt;
		const double newVel = std::clamp( rawVel, -vMax, vMax );
		const bool hitVelClamp = std::abs( rawVel ) > vMax + 1e-6;
		const double actualAccel = ( newVel - static_cast<double>( st.velocity ) ) / dt;
		const double actualJerk = ( actualAccel - static_cast<double>( st.acceleration ) ) / dt;
		double newVal = x0 + 0.5 * ( static_cast<double>( st.velocity ) + newVel ) * dt;
		double finalVel = newVel;

		if ( hcfg.clampToParamTraits != 0u ) {
			const AutomationParamTraits traits = automationParamTraits( st.targetParam );
			if ( newVal < static_cast<double>( traits.minValue ) ) {
				newVal = static_cast<double>( traits.minValue );
				if ( finalVel < 0.0 ) {
					finalVel = 0.0;
				}
			} else if ( newVal > static_cast<double>( traits.maxValue ) ) {
				newVal = static_cast<double>( traits.maxValue );
				if ( finalVel > 0.0 ) {
					finalVel = 0.0;
				}
			}
		}

		st.prevPrevVelocity = st.prevVelocity;
		st.prevVelocity = st.velocity;
		st.velocity = static_cast<float>( finalVel );
		st.acceleration = static_cast<float>( actualAccel );
		st.jerk = static_cast<float>( actualJerk );
		st.peakAbsJerk = std::max( st.peakAbsJerk, std::abs( st.jerk ) );
		st.value = static_cast<float>( newVal );
		st.lastTarget = static_cast<float>( mpcRefValues_[0] );
		st.lastOptimalControl = static_cast<float>( u0 );
		st.lastObjectiveCost = static_cast<float>( objCost );
		st.lastSolverIterations = itersUsed;
		++st.stepCount;

		diag.appliedValue = st.value;
		diag.appliedVelocity = st.velocity;
		diag.appliedAcceleration = st.acceleration;
		diag.appliedJerk = st.jerk;
		diag.objectiveCost = st.lastObjectiveCost;
		diag.predictedTerminalValue = static_cast<float>( xFinal );
		diag.iterationsUsed = itersUsed;
		diag.converged = converged ? 1u : 0u;
		diag.clampedVelocity = hitVelClamp ? 1u : 0u;
		diag.clampedAcceleration = hitAccelClamp ? 1u : 0u;
		diag.valid = 1u;
		return diag;
	}

	// ========================================================================
	// 2. Lexicographic Null-Space Priority Constraint Arbitration API
	// ========================================================================

	void clearConstraints() noexcept { constraints_.clear(); }

	[[nodiscard]] uint32_t addConstraintRule( const PriorityConstraintRule& rule ) noexcept {
		if ( !enabled_ || constraints_.size() >= cfg_.capacities.maxConstraints ) {
			return kInvalidAutomationHandle;
		}
		if ( static_cast<uint8_t>( rule.tier ) >= static_cast<uint8_t>( PriorityConstraintTier::Count ) ) {
			return kInvalidAutomationHandle;
		}
		if ( rule.kind == PriorityConstraintKind::BoxBounds &&
			 ( !std::isfinite( rule.minValue ) || !std::isfinite( rule.maxValue ) ||
			   rule.minValue > rule.maxValue ) ) {
			return kInvalidAutomationHandle;
		}
		if ( ( rule.kind == PriorityConstraintKind::LinearEquality ||
			   rule.kind == PriorityConstraintKind::LinearInequality ) &&
			 ( rule.coupledTermCount == 0u || rule.coupledTermCount > kMaxCoupledConstraintTerms ||
			   !std::isfinite( rule.targetOrRhs ) ) ) {
			return kInvalidAutomationHandle;
		}
		if ( rule.kind == PriorityConstraintKind::TargetGoal && !std::isfinite( rule.targetOrRhs ) ) {
			return kInvalidAutomationHandle;
		}
		if ( rule.kind == PriorityConstraintKind::RateLimit &&
			 ( !std::isfinite( rule.prevReferenceValue ) || !std::isfinite( rule.maxDeltaPerStep ) ||
			   rule.maxDeltaPerStep < 0.0f ) ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t handle = static_cast<uint32_t>( constraints_.size() );
		constraints_.push_back( rule );
		return handle;
	}

	void addDefaultWcagSafetyConstraints() noexcept {
		PriorityConstraintRule strobe{};
		strobe.ruleId = hashAutomationId32( "wcag_strobe_ceiling" );
		strobe.tier = PriorityConstraintTier::HardSafetyWcag;
		strobe.kind = PriorityConstraintKind::BoxBounds;
		strobe.targetParam = AutomationParamId::LightingStrobeRateHz;
		strobe.minValue = 0.0f;
		strobe.maxValue = cfg_.arbitration.wcagMaxFlashesPerSec;
		(void)addConstraintRule( strobe );

		PriorityConstraintRule audioPeak{};
		audioPeak.ruleId = hashAutomationId32( "wcag_audio_spl_ceiling" );
		audioPeak.tier = PriorityConstraintTier::HardSafetyWcag;
		audioPeak.kind = PriorityConstraintKind::BoxBounds;
		audioPeak.targetParam = AutomationParamId::AudioMasterPeakSplDb;
		audioPeak.minValue = 0.0f;
		audioPeak.maxValue = cfg_.arbitration.wcagMaxAudioPeakSplDb;
		(void)addConstraintRule( audioPeak );
	}

	[[nodiscard]] bool solveArbitration( std::span<const AutomationParamId> channels,
										 std::span<const float> initialValues,
										 std::span<ArbitratedChannelResult> outResults,
										 ArbitrationBatchReport& outReport ) noexcept {
		outReport = ArbitrationBatchReport{};
		if ( !enabled_ || channels.empty() || channels.size() != initialValues.size() ||
			 outResults.size() < channels.size() || channels.size() > kAutomationParamCount ) {
			return false;
		}

		const uint32_t m = static_cast<uint32_t>( channels.size() );
		const double nullTol = static_cast<double>( cfg_.arbitration.nullSpaceProjectionTolerance );
		const double feasEps = static_cast<double>( cfg_.arbitration.feasibilityRelaxationEps );

		// Map unique channel AutomationParamIds into local indices 0..m-1.
		for ( uint32_t i = 0u; i < m; ++i ) {
			const uint32_t pid = static_cast<uint32_t>( channels[i] );
			if ( pid >= static_cast<uint32_t>( kAutomationParamCount ) ||
				 arbParamToLocal_[pid] != kInvalidAutomationHandle ) {
				for ( uint32_t j = 0u; j < i; ++j ) {
					arbParamToLocal_[static_cast<uint32_t>( channels[j] )] = kInvalidAutomationHandle;
				}
				return false;
			}
			arbParamToLocal_[pid] = i;
			const AutomationParamTraits traits = automationParamTraits( channels[i] );
			arbMin_[i] = static_cast<double>( traits.minValue );
			arbMax_[i] = static_cast<double>( traits.maxValue );
			const double initV = std::isfinite( initialValues[i] )
									 ? static_cast<double>( initialValues[i] )
									 : static_cast<double>( traits.defaultValue );
			arbX_[i] = std::clamp( initV, arbMin_[i], arbMax_[i] );
			arbLimitTier_[i] = PriorityConstraintTier::ArtisticStyle;
			arbClamped_[i] = 0u;
			arbOverridden_[i] = 0u;
			arbNullSolved_[i] = 0u;
		}

		uint32_t basisRank = 0u;

		auto projectAndSolveLinear = [&]( const double* a, double rhs, bool isInequality,
										  bool lockIntoBasis, PriorityConstraintTier tier ) noexcept {
			double aDotX = 0.0;
			for ( uint32_t c = 0u; c < m; ++c ) {
				aDotX += a[c] * arbX_[c];
				arbVecAPerp_[c] = a[c];
			}
			if ( isInequality && aDotX <= rhs + feasEps ) {
				return;
			}

			// Two-pass Modified Gram-Schmidt projection into the null space of higher-tier equalities.
			for ( uint32_t pass = 0u; pass < 2u; ++pass ) {
				for ( uint32_t r = 0u; r < basisRank; ++r ) {
					double dot = 0.0;
					for ( uint32_t c = 0u; c < m; ++c ) {
						dot += arbBasisQ_[static_cast<size_t>( r ) * m + c] * arbVecAPerp_[c];
					}
					for ( uint32_t c = 0u; c < m; ++c ) {
						arbVecAPerp_[c] -= dot * arbBasisQ_[static_cast<size_t>( r ) * m + c];
					}
				}
			}

			double normSq = 0.0;
			for ( uint32_t c = 0u; c < m; ++c ) {
				normSq += arbVecAPerp_[c] * arbVecAPerp_[c];
			}
			const double norm = std::sqrt( normSq );
			const double residual = rhs - aDotX;

			if ( norm <= nullTol ) {
				if ( std::abs( residual ) > feasEps ) {
					for ( uint32_t c = 0u; c < m; ++c ) {
						if ( std::abs( a[c] ) > nullTol ) {
							arbOverridden_[c] = 1u;
						}
					}
					++outReport.higherTierClamps;
				}
				return;
			}

			const double scale = residual / normSq;
			double tau = 1.0;
			bool blocked = false;
			for ( uint32_t c = 0u; c < m; ++c ) {
				arbVecDx_[c] = scale * arbVecAPerp_[c];
				if ( arbVecDx_[c] > 1e-12 ) {
					const double maxT = ( arbMax_[c] - arbX_[c] ) / arbVecDx_[c];
					if ( maxT < tau - 1e-9 ) {
						tau = std::max( 0.0, maxT );
						blocked = true;
					}
				} else if ( arbVecDx_[c] < -1e-12 ) {
					const double maxT = ( arbMin_[c] - arbX_[c] ) / arbVecDx_[c];
					if ( maxT < tau - 1e-9 ) {
						tau = std::max( 0.0, maxT );
						blocked = true;
					}
				}
			}

			for ( uint32_t c = 0u; c < m; ++c ) {
				arbX_[c] = std::clamp( arbX_[c] + tau * arbVecDx_[c], arbMin_[c], arbMax_[c] );
			}

			if ( blocked ) {
				++outReport.higherTierClamps;
				for ( uint32_t c = 0u; c < m; ++c ) {
					if ( std::abs( a[c] ) > nullTol ) {
						arbClamped_[c] = 1u;
						arbOverridden_[c] = 1u;
					}
				}
			} else {
				if ( basisRank > 0u ) {
					++outReport.nullSpaceSolves;
					for ( uint32_t c = 0u; c < m; ++c ) {
						if ( std::abs( arbVecAPerp_[c] ) > nullTol ) {
							arbNullSolved_[c] = 1u;
						}
					}
				}
				if ( lockIntoBasis && basisRank < m ) {
					const double invNorm = 1.0 / norm;
					for ( uint32_t c = 0u; c < m; ++c ) {
						arbBasisQ_[static_cast<size_t>( basisRank ) * m + c] = arbVecAPerp_[c] * invNorm;
					}
					++basisRank;
				}
			}
			(void)tier;
		};

		// Strict Lexicographic Tier Sweep: 0 (HardSafetyWcag) -> 1 (PhysicalAntiClip) ->
		// 2 (CompositionGrammar) -> 3 (ArtisticStyle)
		for ( uint8_t tierRaw = 0u; tierRaw < static_cast<uint8_t>( PriorityConstraintTier::Count );
			  ++tierRaw ) {
			const auto tier = static_cast<PriorityConstraintTier>( tierRaw );

			// Pass A: BoxBounds and RateLimit tighten feasible intervals [arbMin_, arbMax_]
			for ( const PriorityConstraintRule& rule : constraints_ ) {
				if ( rule.enabled == 0u || rule.tier != tier ) {
					continue;
				}
				if ( rule.kind != PriorityConstraintKind::BoxBounds &&
					 rule.kind != PriorityConstraintKind::RateLimit ) {
					continue;
				}
				const uint32_t pid = static_cast<uint32_t>( rule.targetParam );
				if ( pid >= static_cast<uint32_t>( kAutomationParamCount ) ) {
					continue;
				}
				const uint32_t c = arbParamToLocal_[pid];
				if ( c == kInvalidAutomationHandle ) {
					continue;
				}
				++outReport.rulesEvaluated;

				const double rMin = ( rule.kind == PriorityConstraintKind::BoxBounds )
										? static_cast<double>( rule.minValue )
										: ( static_cast<double>( rule.prevReferenceValue ) -
											static_cast<double>( rule.maxDeltaPerStep ) );
				const double rMax = ( rule.kind == PriorityConstraintKind::BoxBounds )
										? static_cast<double>( rule.maxValue )
										: ( static_cast<double>( rule.prevReferenceValue ) +
											static_cast<double>( rule.maxDeltaPerStep ) );

				const double newMin = std::max( arbMin_[c], rMin );
				const double newMax = std::min( arbMax_[c], rMax );
				if ( newMin <= newMax + feasEps ) {
					const double effMin = std::min( newMin, newMax );
					const double effMax = std::max( newMin, newMax );
					if ( effMin > arbMin_[c] || effMax < arbMax_[c] ) {
						if ( static_cast<uint8_t>( tier ) < static_cast<uint8_t>( arbLimitTier_[c] ) ) {
							arbLimitTier_[c] = tier;
						}
					}
					arbMin_[c] = effMin;
					arbMax_[c] = effMax;
					if ( arbX_[c] < arbMin_[c] || arbX_[c] > arbMax_[c] ) {
						arbX_[c] = std::clamp( arbX_[c], arbMin_[c], arbMax_[c] );
					}
				} else {
					// Conflict with strictly higher tier: higher-tier feasible interval wins!
					arbClamped_[c] = 1u;
					arbOverridden_[c] = 1u;
					++outReport.higherTierClamps;
					const double desiredMid = 0.5 * ( rMin + rMax );
					arbX_[c] = std::clamp( desiredMid, arbMin_[c], arbMax_[c] );
				}
			}

			// Pass B: LinearEquality & LinearInequality in current null space
			for ( const PriorityConstraintRule& rule : constraints_ ) {
				if ( rule.enabled == 0u || rule.tier != tier ) {
					continue;
				}
				if ( rule.kind != PriorityConstraintKind::LinearEquality &&
					 rule.kind != PriorityConstraintKind::LinearInequality ) {
					continue;
				}
				std::fill( arbVecA_.begin(), arbVecA_.begin() + static_cast<std::ptrdiff_t>( m ), 0.0 );
				uint32_t matchedTerms = 0u;
				for ( uint16_t ti = 0u; ti < rule.coupledTermCount; ++ti ) {
					const uint32_t pid = static_cast<uint32_t>( rule.coupledParams[ti] );
					if ( pid < static_cast<uint32_t>( kAutomationParamCount ) &&
						 arbParamToLocal_[pid] != kInvalidAutomationHandle &&
						 std::isfinite( rule.coupledCoeffs[ti] ) ) {
						arbVecA_[arbParamToLocal_[pid]] += static_cast<double>( rule.coupledCoeffs[ti] );
						++matchedTerms;
					}
				}
				if ( matchedTerms == 0u ) {
					continue;
				}
				++outReport.rulesEvaluated;
				const bool isIneq = ( rule.kind == PriorityConstraintKind::LinearInequality );
				projectAndSolveLinear( arbVecA_.data(), static_cast<double>( rule.targetOrRhs ), isIneq,
									   !isIneq, tier );
			}

			// Pass C: TargetGoal solved inside current feasible box & higher-tier null space
			for ( const PriorityConstraintRule& rule : constraints_ ) {
				if ( rule.enabled == 0u || rule.tier != tier ||
					 rule.kind != PriorityConstraintKind::TargetGoal ) {
					continue;
				}
				const uint32_t pid = static_cast<uint32_t>( rule.targetParam );
				if ( pid >= static_cast<uint32_t>( kAutomationParamCount ) ) {
					continue;
				}
				const uint32_t c = arbParamToLocal_[pid];
				if ( c == kInvalidAutomationHandle ) {
					continue;
				}
				++outReport.rulesEvaluated;
				std::fill( arbVecA_.begin(), arbVecA_.begin() + static_cast<std::ptrdiff_t>( m ), 0.0 );
				arbVecA_[c] = 1.0;
				projectAndSolveLinear( arbVecA_.data(), static_cast<double>( rule.targetOrRhs ), false,
									   rule.lockNullSpace != 0u, tier );
			}
		}

		// Populate results & verify invariants
		outReport.channelCount = m;
		outReport.activeNullSpaceRank = basisRank;
		outReport.wcagInvariantPreserved = 1u;
		outReport.antiClipInvariantPreserved = 1u;
		outReport.valid = 1u;

		for ( uint32_t i = 0u; i < m; ++i ) {
			ArbitratedChannelResult& res = outResults[i];
			res = ArbitratedChannelResult{};
			res.param = channels[i];
			res.inputValue = initialValues[i];
			res.resolvedValue = static_cast<float>( arbX_[i] );
			res.feasibleMin = static_cast<float>( arbMin_[i] );
			res.feasibleMax = static_cast<float>( arbMax_[i] );
			res.limitingTier = arbLimitTier_[i];
			res.clampedByHigherTier = arbClamped_[i];
			res.overriddenByHigherTier = arbOverridden_[i];
			res.solvedInNullSpace = arbNullSolved_[i];
			res.valid = 1u;

			if ( channels[i] == AutomationParamId::LightingStrobeRateHz &&
				 res.resolvedValue > cfg_.arbitration.wcagMaxFlashesPerSec + 1e-4f ) {
				outReport.wcagInvariantPreserved = 0u;
			}
			if ( channels[i] == AutomationParamId::AudioMasterPeakSplDb &&
				 res.resolvedValue > cfg_.arbitration.wcagMaxAudioPeakSplDb + 1e-3f ) {
				outReport.wcagInvariantPreserved = 0u;
			}
		}

		// Verify all Tier-0 and Tier-1 BoxBounds held strictly
		for ( const PriorityConstraintRule& rule : constraints_ ) {
			if ( rule.enabled == 0u || rule.kind != PriorityConstraintKind::BoxBounds ) {
				continue;
			}
			const uint32_t pid = static_cast<uint32_t>( rule.targetParam );
			if ( pid >= static_cast<uint32_t>( kAutomationParamCount ) ) {
				continue;
			}
			const uint32_t c = arbParamToLocal_[pid];
			if ( c == kInvalidAutomationHandle ) {
				continue;
			}
			const bool ok = ( arbX_[c] >= static_cast<double>( rule.minValue ) - feasEps &&
							  arbX_[c] <= static_cast<double>( rule.maxValue ) + feasEps );
			if ( !ok ) {
				if ( rule.tier == PriorityConstraintTier::HardSafetyWcag ) {
					outReport.wcagInvariantPreserved = 0u;
				} else if ( rule.tier == PriorityConstraintTier::PhysicalAntiClip ) {
					outReport.antiClipInvariantPreserved = 0u;
				}
			}
		}

		// Clean up sparse lookup table
		for ( uint32_t i = 0u; i < m; ++i ) {
			arbParamToLocal_[static_cast<uint32_t>( channels[i] )] = kInvalidAutomationHandle;
		}
		return true;
	}

	// ========================================================================
	// 3. Signal Temporal Logic (STL/CEP) Online Quantitative Robustness API
	// ========================================================================

	void clearStl() noexcept {
		stlNodes_.clear();
		stlMonitorDescs_.clear();
		stlMonitorRuntimes_.clear();
		stlActiveSignalCount_ = 0u;
		stlRingWriteHead_ = 0u;
		stlRingCount_ = 0u;
		stlSimTimeSec_ = 0.0;
	}

	[[nodiscard]] uint32_t addStlNode( const StlFormulaNode& node ) noexcept {
		if ( !enabled_ || stlNodes_.size() >= cfg_.capacities.maxStlNodes ) {
			return kInvalidStlNodeIndex;
		}
		const uint32_t idx = static_cast<uint32_t>( stlNodes_.size() );
		switch ( node.op ) {
			case StlOpKind::AtomGT:
			case StlOpKind::AtomLT:
				if ( node.signalSlot >= cfg_.capacities.maxStlSignals || !std::isfinite( node.threshold ) ) {
					return kInvalidStlNodeIndex;
				}
				break;
			case StlOpKind::Not:
				if ( node.childA >= idx ) {
					return kInvalidStlNodeIndex;
				}
				break;
			case StlOpKind::And:
			case StlOpKind::Or:
				if ( node.childA >= idx || node.childB >= idx ) {
					return kInvalidStlNodeIndex;
				}
				break;
			case StlOpKind::AlwaysWindow:
			case StlOpKind::EventuallyWindow:
				if ( node.childA >= idx || !std::isfinite( node.windowStartSec ) ||
					 !std::isfinite( node.windowEndSec ) || node.windowStartSec < 0.0f ||
					 node.windowEndSec < node.windowStartSec || node.windowEndSec > cfg_.stl.maxWindowSec ) {
					return kInvalidStlNodeIndex;
				}
				break;
			case StlOpKind::DwellAtLeast:
				if ( node.childA >= idx || !std::isfinite( node.windowEndSec ) ||
					 node.windowEndSec < 0.0f || node.windowEndSec > cfg_.stl.maxWindowSec ) {
					return kInvalidStlNodeIndex;
				}
				break;
		}
		stlNodes_.push_back( node );
		return idx;
	}

	[[nodiscard]] uint32_t addStlMonitor( const StlMonitorDesc& desc ) noexcept {
		if ( !enabled_ || stlMonitorDescs_.size() >= cfg_.capacities.maxStlNodes ||
			 desc.rootNodeIndex >= stlNodes_.size() || !std::isfinite( desc.risingThreshold ) ||
			 !std::isfinite( desc.fallingHysteresis ) || desc.fallingHysteresis > desc.risingThreshold ||
			 !std::isfinite( desc.cooldownSec ) || desc.cooldownSec < 0.0f ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t handle = static_cast<uint32_t>( stlMonitorDescs_.size() );
		stlMonitorDescs_.push_back( desc );
		stlMonitorRuntimes_.push_back( StlMonitorRuntimePod{} );
		return handle;
	}

	[[nodiscard]] uint32_t stepStlSample( float dtSec, std::span<const float> signalValues,
										  std::span<StlEvalResult> outResults ) noexcept {
		if ( !enabled_ || !std::isfinite( dtSec ) || dtSec < 0.0f ) {
			return 0u;
		}
		const uint32_t ringCap = cfg_.capacities.maxStlRingHistory;
		const uint32_t sigCap = cfg_.capacities.maxStlSignals;
		if ( ringCap == 0u || sigCap == 0u ) {
			return 0u;
		}

		stlSimTimeSec_ += static_cast<double>( dtSec );
		simTimeSec_ = std::max( simTimeSec_, stlSimTimeSec_ );
		const uint32_t slot = stlRingWriteHead_;
		stlTimestamps_[slot] = stlSimTimeSec_;

		const uint32_t copySigCount =
			std::min( static_cast<uint32_t>( signalValues.size() ), sigCap );
		stlActiveSignalCount_ = std::max( stlActiveSignalCount_, copySigCount );
		for ( uint32_t s = 0u; s < sigCap; ++s ) {
			const float val = ( s < copySigCount && std::isfinite( signalValues[s] ) ) ? signalValues[s] : 0.0f;
			stlSignalRing_[static_cast<size_t>( s ) * ringCap + slot] = val;
		}

		stlRingWriteHead_ = ( slot + 1u ) % ringCap;
		if ( stlRingCount_ < ringCap ) {
			++stlRingCount_;
		}

		evaluateStlNodesAtSlot( slot, stlRingCount_ );

		const uint32_t monCount = static_cast<uint32_t>( stlMonitorDescs_.size() );
		const uint32_t outCap = static_cast<uint32_t>( outResults.size() );
		uint32_t written = 0u;

		for ( uint32_t mi = 0u; mi < monCount; ++mi ) {
			const StlMonitorDesc& desc = stlMonitorDescs_[mi];
			StlMonitorRuntimePod& rt = stlMonitorRuntimes_[mi];
			rt.cooldownRemainingSec = std::max( 0.0f, rt.cooldownRemainingSec - dtSec );

			StlEvalResult res{};
			res.monitorId = desc.monitorId;
			res.targetCueId = desc.targetCueId;

			if ( desc.enabled != 0u && desc.rootNodeIndex < stlNodes_.size() ) {
				const float rho =
					stlNodeRing_[static_cast<size_t>( desc.rootNodeIndex ) * ringCap + slot];
				res.robustness = rho;
				res.satisfied = ( rho > desc.risingThreshold ) ? 1u : 0u;

				if ( rt.latched == 0u ) {
					if ( rho > desc.risingThreshold ) {
						if ( rt.cooldownRemainingSec <= 1e-6f ) {
							rt.latched = 1u;
							rt.cooldownRemainingSec = desc.cooldownSec;
							++rt.triggerCount;
							res.triggeredThisStep = 1u;
						} else {
							++rt.suppressedByCooldownCount;
							res.suppressedByCooldown = 1u;
						}
					}
				} else {
					if ( rho < desc.fallingHysteresis ) {
						rt.latched = 0u;
					}
				}
				rt.lastRobustness = rho;
				rt.hasEvaluated = 1u;
			}

			res.cooldownRemainingSec = rt.cooldownRemainingSec;
			res.triggerCount = rt.triggerCount;
			res.latched = rt.latched;

			if ( mi < outCap ) {
				outResults[mi] = res;
				++written;
			}
		}
		return written;
	}

	[[nodiscard]] float stlNodeRobustness( uint32_t nodeIndex ) const noexcept {
		if ( !enabled_ || nodeIndex >= stlNodes_.size() || stlRingCount_ == 0u ) {
			return -1.0f;
		}
		const uint32_t ringCap = cfg_.capacities.maxStlRingHistory;
		const uint32_t newestSlot = ( stlRingWriteHead_ + ringCap - 1u ) % ringCap;
		return stlNodeRing_[static_cast<size_t>( nodeIndex ) * ringCap + newestSlot];
	}

	// ========================================================================
	// 4. Signal-Flow Feedback-Loop Stability Analyzer (Tarjan SCC + Spectral)
	// ========================================================================

	void clearSignalFlowGraph() noexcept {
		dagNodeCount_ = 0u;
		dagEdges_.clear();
	}

	[[nodiscard]] uint32_t addSignalFlowNode() noexcept {
		if ( !enabled_ || dagNodeCount_ >= cfg_.capacities.maxDagNodes ) {
			return kInvalidDagNodeIndex;
		}
		return dagNodeCount_++;
	}

	[[nodiscard]] uint32_t addSignalFlowEdge( const SignalFlowEdge& edge ) noexcept {
		if ( !enabled_ || dagEdges_.size() >= cfg_.capacities.maxDagEdges ||
			 edge.fromNode >= dagNodeCount_ || edge.toNode >= dagNodeCount_ ||
			 !std::isfinite( edge.gain ) ) {
			return kInvalidAutomationHandle;
		}
		const uint32_t handle = static_cast<uint32_t>( dagEdges_.size() );
		dagEdges_.push_back( edge );
		return handle;
	}

	[[nodiscard]] const SignalFlowEdge* signalFlowEdge( uint32_t idx ) const noexcept {
		return ( enabled_ && idx < dagEdges_.size() ) ? &dagEdges_[idx] : nullptr;
	}

	[[nodiscard]] FeedbackStabilityReport analyzeSignalFlowStability( bool applyMitigation ) noexcept {
		FeedbackStabilityReport report{};
		if ( !enabled_ ) {
			return report;
		}

		const uint32_t vCount = dagNodeCount_;
		const uint32_t eCount = static_cast<uint32_t>( dagEdges_.size() );
		report.nodeCount = vCount;
		report.edgeCount = eCount;
		report.isAcyclic = 1u;
		report.isStableBeforeMitigation = 1u;
		report.isStableAfterMitigation = 1u;
		report.rejectedUndamped = 0u;

		if ( vCount == 0u ) {
			return report;
		}

		// Build adjacency list over enabled edges in pre-allocated CSR arrays.
		for ( uint32_t i = 0u; i < vCount; ++i ) {
			dagHead_[i] = -1;
			dagDisc_[i] = -1;
			dagLow_[i] = 0;
			dagOnStack_[i] = 0u;
			dagSccIdOfNode_[i] = 0u;
		}
		for ( uint32_t ei = 0u; ei < eCount; ++ei ) {
			const SignalFlowEdge& e = dagEdges_[ei];
			if ( e.enabled == 0u ) {
				dagNext_[ei] = -1;
				continue;
			}
			dagNext_[ei] = dagHead_[e.fromNode];
			dagHead_[e.fromNode] = static_cast<int32_t>( ei );
		}

		// Iterative Tarjan Strongly Connected Components (O(V + E), zero recursion).
		uint32_t timer = 0u;
		uint32_t tarjanTop = 0u;
		uint32_t sccCount = 0u;
		uint32_t memberCursor = 0u;

		for ( uint32_t start = 0u; start < vCount; ++start ) {
			if ( dagDisc_[start] != -1 ) {
				continue;
			}
			dagDisc_[start] = dagLow_[start] = static_cast<int32_t>( timer++ );
			dagTarjanStack_[tarjanTop++] = start;
			dagOnStack_[start] = 1u;
			dagDfsNode_[0] = start;
			dagDfsEdge_[0] = dagHead_[start];
			uint32_t dfsTop = 1u;

			while ( dfsTop > 0u ) {
				const uint32_t u = dagDfsNode_[dfsTop - 1u];
				const int32_t eIdx = dagDfsEdge_[dfsTop - 1u];
				if ( eIdx != -1 ) {
					dagDfsEdge_[dfsTop - 1u] = dagNext_[static_cast<size_t>( eIdx )];
					const uint32_t v = dagEdges_[static_cast<size_t>( eIdx )].toNode;
					if ( dagDisc_[v] == -1 ) {
						dagDisc_[v] = dagLow_[v] = static_cast<int32_t>( timer++ );
						dagTarjanStack_[tarjanTop++] = v;
						dagOnStack_[v] = 1u;
						dagDfsNode_[dfsTop] = v;
						dagDfsEdge_[dfsTop] = dagHead_[v];
						++dfsTop;
					} else if ( dagOnStack_[v] != 0u ) {
						dagLow_[u] = std::min( dagLow_[u], dagDisc_[v] );
					}
				} else {
					if ( dagLow_[u] == dagDisc_[u] ) {
						const uint32_t curScc = sccCount++;
						dagSccOffsets_[curScc] = memberCursor;
						while ( tarjanTop > 0u ) {
							const uint32_t w = dagTarjanStack_[--tarjanTop];
							dagOnStack_[w] = 0u;
							dagSccIdOfNode_[w] = curScc;
							dagSccMembers_[memberCursor++] = w;
							if ( w == u ) {
								break;
							}
						}
					}
					--dfsTop;
					if ( dfsTop > 0u ) {
						const uint32_t parent = dagDfsNode_[dfsTop - 1u];
						dagLow_[parent] = std::min( dagLow_[parent], dagLow_[u] );
					}
				}
			}
		}
		dagSccOffsets_[sccCount] = memberCursor;
		report.sccCount = sccCount;

		const double maxSafeGain = static_cast<double>( cfg_.dagStability.maxSafeLoopGain );
		const double targetGain = static_cast<double>( cfg_.dagStability.dampingTargetGain );

		for ( uint32_t s = 0u; s < sccCount; ++s ) {
			const uint32_t mBegin = dagSccOffsets_[s];
			const uint32_t mEnd = dagSccOffsets_[s + 1u];
			const uint32_t mSize = mEnd - mBegin;

			// Determine if SCC contains at least one internal edge (cycle or self-loop).
			bool hasInternalEdge = ( mSize > 1u );
			if ( !hasInternalEdge && mSize == 1u ) {
				const uint32_t u = dagSccMembers_[mBegin];
				for ( int32_t eIdx = dagHead_[u]; eIdx != -1; eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
					if ( dagEdges_[static_cast<size_t>( eIdx )].toNode == u ) {
						hasInternalEdge = true;
						break;
					}
				}
			}
			if ( !hasInternalEdge ) {
				continue;
			}

			report.isAcyclic = 0u;
			++report.cyclicSccCount;

			double specRadius = 0.0;
			double loopGain = 0.0;
			uint32_t cycleLen = mSize;
			bool isSimple = false;
			bool hasAlgCycle = false;
			evaluateSccStabilityMetrics( s, mBegin, mEnd, specRadius, loopGain, cycleLen, isSimple,
										 hasAlgCycle );

			report.maxObservedSpectralRadius =
				std::max( report.maxObservedSpectralRadius, static_cast<float>( specRadius ) );
			report.maxObservedLoopGainAbs =
				std::max( report.maxObservedLoopGainAbs, static_cast<float>( loopGain ) );

			const bool unstableGain = ( specRadius >= maxSafeGain || loopGain >= maxSafeGain );
			if ( hasAlgCycle ) {
				++report.algebraicCycleCount;
				report.isStableBeforeMitigation = 0u;
			}
			if ( unstableGain ) {
				++report.unstableLoopCount;
				report.isStableBeforeMitigation = 0u;
			}

			if ( !applyMitigation ) {
				if ( hasAlgCycle || unstableGain ) {
					report.isStableAfterMitigation = 0u;
					if ( unstableGain && cfg_.dagStability.rejectUndampedPositiveFeedback ) {
						report.rejectedUndamped = 1u;
					}
				}
				report.postMitigationSpectralRadius =
					std::max( report.postMitigationSpectralRadius, static_cast<float>( specRadius ) );
				report.postMitigationMaxLoopGainAbs =
					std::max( report.postMitigationMaxLoopGainAbs, static_cast<float>( loopGain ) );
				continue;
			}

			// Mitigation 1: Break all 0-delay algebraic cycles by inserting explicit frame delay on canonical edge.
			uint32_t guardSteps = 0u;
			while ( hasAlgCycle && guardSteps <= eCount ) {
				++guardSteps;
				int32_t chosenEdge = -1;
				uint32_t highestEdgeId = 0u;
				for ( uint32_t i = mBegin; i < mEnd; ++i ) {
					const uint32_t u = dagSccMembers_[i];
					if ( dagCoreRemoved_[u] != 0u ) {
						continue;
					}
					for ( int32_t eIdx = dagHead_[u]; eIdx != -1;
						  eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
						const SignalFlowEdge& e = dagEdges_[static_cast<size_t>( eIdx )];
						if ( dagSccIdOfNode_[e.toNode] == s && dagCoreRemoved_[e.toNode] == 0u &&
							 e.delayFrames == 0u ) {
							if ( chosenEdge == -1 || e.edgeId >= highestEdgeId ) {
								chosenEdge = eIdx;
								highestEdgeId = e.edgeId;
							}
						}
					}
				}
				if ( chosenEdge == -1 ) {
					break;
				}
				SignalFlowEdge& targetEdge = dagEdges_[static_cast<size_t>( chosenEdge )];
				targetEdge.delayFrames = cfg_.dagStability.defaultDelayFrames;
				targetEdge.delayInsertedByAnalyzer = 1u;
				++report.delayedEdgeCount;
				evaluateSccStabilityMetrics( s, mBegin, mEnd, specRadius, loopGain, cycleLen, isSimple,
											 hasAlgCycle );
			}

			// Mitigation 2: Damp loop gain so both spectral radius and round-trip loop gain <= dampingTargetGain.
			if ( specRadius >= maxSafeGain || loopGain >= maxSafeGain ) {
				const double scaleSpec =
					( specRadius > 1e-12 ) ? ( targetGain / specRadius ) : 1.0;
				const double scaleLoop =
					( loopGain > 1e-12 )
						? std::pow( targetGain / loopGain, 1.0 / static_cast<double>( std::max( cycleLen, 1u ) ) )
						: 1.0;
				const double scale = std::clamp( std::min( scaleSpec, scaleLoop ), 1e-4, 0.9999 );

				for ( uint32_t i = mBegin; i < mEnd; ++i ) {
					const uint32_t u = dagSccMembers_[i];
					for ( int32_t eIdx = dagHead_[u]; eIdx != -1;
						  eIdx = dagNext_[static_cast<size_t>( eIdx )] ) {
						SignalFlowEdge& e = dagEdges_[static_cast<size_t>( eIdx )];
						if ( dagSccIdOfNode_[e.toNode] == s ) {
							e.gain = static_cast<float>( static_cast<double>( e.gain ) * scale );
							e.dampedByAnalyzer = 1u;
							++report.dampedEdgeCount;
						}
					}
				}
				evaluateSccStabilityMetrics( s, mBegin, mEnd, specRadius, loopGain, cycleLen, isSimple,
											 hasAlgCycle );
			}

			report.postMitigationSpectralRadius =
				std::max( report.postMitigationSpectralRadius, static_cast<float>( specRadius ) );
			report.postMitigationMaxLoopGainAbs =
				std::max( report.postMitigationMaxLoopGainAbs, static_cast<float>( loopGain ) );
			if ( hasAlgCycle || specRadius >= maxSafeGain || loopGain >= maxSafeGain ) {
				report.isStableAfterMitigation = 0u;
			}
		}

		return report;
	}

	// ========================================================================
	// 5. Console Automation (Read/Touch/Latch/Write/Trim + RDP Thinning)
	// ========================================================================

	[[nodiscard]] bool thinKeyframesRdp( std::span<const ConsoleKeyPoint> input, float epsilon,
										 std::span<ConsoleKeyPoint> output,
										 uint32_t& outCount ) noexcept {
		outCount = 0u;
		if ( !enabled_ || input.empty() || !std::isfinite( epsilon ) || epsilon < 0.0f ) {
			return false;
		}
		const uint32_t n = static_cast<uint32_t>( input.size() );
		if ( n > cfg_.capacities.maxConsoleCaptureSamples || output.empty() ) {
			return false;
		}
		if ( n <= 2u ) {
			const uint32_t copyN = std::min( n, static_cast<uint32_t>( output.size() ) );
			for ( uint32_t i = 0u; i < copyN; ++i ) {
				output[i] = input[i];
			}
			outCount = copyN;
			return true;
		}

		for ( uint32_t i = 0u; i < n; ++i ) {
			rdpKeepFlags_[i] = 0u;
		}
		rdpKeepFlags_[0] = 1u;
		rdpKeepFlags_[n - 1u] = 1u;

		uint32_t stackTop = 0u;
		rdpStack_[stackTop++] = RdpSpanItem{ 0u, n - 1u };

		const double eps = static_cast<double>( epsilon );
		while ( stackTop > 0u ) {
			const RdpSpanItem seg = rdpStack_[--stackTop];
			if ( seg.hi <= seg.lo + 1u ) {
				continue;
			}
			const double t0 = input[seg.lo].timeSec;
			const double t1 = input[seg.hi].timeSec;
			const double v0 = static_cast<double>( input[seg.lo].value );
			const double v1 = static_cast<double>( input[seg.hi].value );
			const double dt = t1 - t0;

			double maxErr = -1.0;
			uint32_t bestIdx = seg.lo;
			for ( uint32_t i = seg.lo + 1u; i < seg.hi; ++i ) {
				const double alpha = ( dt > 1e-12 ) ? ( ( input[i].timeSec - t0 ) / dt ) : 0.0;
				const double interp = v0 + ( v1 - v0 ) * alpha;
				const double err = std::abs( static_cast<double>( input[i].value ) - interp );
				if ( err > maxErr ) {
					maxErr = err;
					bestIdx = i;
				}
			}

			if ( maxErr > eps && bestIdx > seg.lo && bestIdx < seg.hi ) {
				rdpKeepFlags_[bestIdx] = 1u;
				if ( stackTop + 2u <= static_cast<uint32_t>( rdpStack_.size() ) ) {
					rdpStack_[stackTop++] = RdpSpanItem{ seg.lo, bestIdx };
					rdpStack_[stackTop++] = RdpSpanItem{ bestIdx, seg.hi };
				}
			}
		}

		const uint32_t outCap = static_cast<uint32_t>( output.size() );
		for ( uint32_t i = 0u; i < n && outCount < outCap; ++i ) {
			if ( rdpKeepFlags_[i] != 0u ) {
				output[outCount++] = input[i];
			}
		}
		return true;
	}

	[[nodiscard]] uint32_t addConsoleTrack( uint32_t trackId, AutomationParamId targetParam,
											ConsoleWriteMode initialMode = ConsoleWriteMode::Read ) noexcept {
		if ( !enabled_ || consoleTracks_.size() >= cfg_.capacities.maxConsoleTracks ) {
			return kInvalidAutomationHandle;
		}
		ConsoleTrackRuntimePod rt{};
		rt.trackId = trackId;
		rt.targetParam = targetParam;
		rt.mode = initialMode;
		rt.active = 1u;
		rt.lastOutputValue = automationParamTraits( targetParam ).defaultValue;
		rt.lastTouchedValue = rt.lastOutputValue;
		const uint32_t handle = static_cast<uint32_t>( consoleTracks_.size() );
		consoleTracks_.push_back( rt );
		return handle;
	}

	[[nodiscard]] bool setConsoleTrackKeyframes( uint32_t trackHandle,
												 std::span<const ConsoleKeyPoint> keyframes ) noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() ||
			 keyframes.size() > cfg_.capacities.maxConsoleKeyframesPerTrack ) {
			return false;
		}
		const size_t base =
			static_cast<size_t>( trackHandle ) * cfg_.capacities.maxConsoleKeyframesPerTrack;
		for ( size_t i = 0u; i < keyframes.size(); ++i ) {
			if ( !std::isfinite( keyframes[i].timeSec ) || !std::isfinite( keyframes[i].value ) ) {
				return false;
			}
			if ( i > 0u && keyframes[i].timeSec < keyframes[i - 1u].timeSec ) {
				return false;
			}
			consoleKeyframes_[base + i] = keyframes[i];
		}
		consoleTracks_[trackHandle].keyframeCount = static_cast<uint32_t>( keyframes.size() );
		return true;
	}

	void setConsoleTrackMode( uint32_t trackHandle, ConsoleWriteMode mode ) noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() ) {
			return;
		}
		ConsoleTrackRuntimePod& rt = consoleTracks_[trackHandle];
		if ( rt.mode != mode ) {
			if ( rt.punchActive != 0u ) {
				commitCapturedSegmentToTrack( trackHandle );
				rt.punchActive = 0u;
				rt.latchActive = 0u;
			}
			rt.mode = mode;
		}
	}

	[[nodiscard]] float stepConsoleTrack( uint32_t trackHandle, double playheadSec, float dtSec,
										  float operatorValue, bool isTouched,
										  float trimDelta = 0.0f ) noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() || !std::isfinite( playheadSec ) ||
			 !std::isfinite( dtSec ) || dtSec < 0.0f ) {
			return 0.0f;
		}
		consolePlayheadSec_ = playheadSec;
		ConsoleTrackRuntimePod& rt = consoleTracks_[trackHandle];
		const AutomationParamTraits traits = automationParamTraits( rt.targetParam );
		const float safeOp = std::isfinite( operatorValue )
								 ? clampF( operatorValue, traits.minValue, traits.maxValue )
								 : rt.lastOutputValue;
		const uint32_t maxCap = cfg_.capacities.maxConsoleCaptureSamples;
		const size_t capBase = static_cast<size_t>( trackHandle ) * maxCap;

		auto recordSample = [&]( double tSec, float v ) noexcept {
			if ( rt.capturedSampleCount < maxCap ) {
				consoleCapture_[capBase + rt.capturedSampleCount++] = ConsoleKeyPoint{ tSec, v, 0u };
			}
			rt.lastSampleTimeSec = tSec;
		};

		float outVal = evaluateConsoleCurveInternal( trackHandle, playheadSec );
		rt.isTouched = isTouched ? 1u : 0u;

		switch ( rt.mode ) {
			case ConsoleWriteMode::Read: {
				rt.punchActive = 0u;
				rt.latchActive = 0u;
				break;
			}
			case ConsoleWriteMode::Touch: {
				if ( isTouched ) {
					if ( rt.punchActive == 0u ) {
						rt.punchActive = 1u;
						rt.punchInTimeSec = playheadSec;
						rt.capturedSampleCount = 0u;
					}
					rt.lastTouchedValue = safeOp;
					rt.returnElapsedSec = cfg_.console.touchReleaseReturnSec;
					recordSample( playheadSec, safeOp );
					outVal = safeOp;
				} else {
					if ( rt.punchActive != 0u ) {
						commitCapturedSegmentToTrack( trackHandle );
						rt.punchActive = 0u;
						rt.returnStartValue = rt.lastTouchedValue;
						rt.returnElapsedSec = 0.0f;
					}
					const float returnDur = cfg_.console.touchReleaseReturnSec;
					if ( returnDur > 1e-6f && rt.returnElapsedSec < returnDur ) {
						rt.returnElapsedSec = std::min( returnDur, rt.returnElapsedSec + dtSec );
						const float alpha = smoothstep01( rt.returnElapsedSec / returnDur );
						const float underlying = evaluateConsoleCurveInternal( trackHandle, playheadSec );
						outVal = lerpF( rt.returnStartValue, underlying, alpha );
					} else {
						outVal = evaluateConsoleCurveInternal( trackHandle, playheadSec );
					}
				}
				break;
			}
			case ConsoleWriteMode::Latch: {
				if ( isTouched ) {
					if ( rt.latchActive == 0u ) {
						rt.latchActive = 1u;
						rt.punchActive = 1u;
						rt.punchInTimeSec = playheadSec;
						rt.capturedSampleCount = 0u;
					}
					rt.lastTouchedValue = safeOp;
				}
				if ( rt.latchActive != 0u ) {
					const float latchedVal = isTouched ? safeOp : rt.lastTouchedValue;
					recordSample( playheadSec, latchedVal );
					outVal = latchedVal;
				}
				break;
			}
			case ConsoleWriteMode::Write: {
				if ( rt.punchActive == 0u ) {
					rt.punchActive = 1u;
					rt.punchInTimeSec = playheadSec;
					rt.capturedSampleCount = 0u;
				}
				rt.lastTouchedValue = safeOp;
				recordSample( playheadSec, safeOp );
				outVal = safeOp;
				break;
			}
			case ConsoleWriteMode::Trim: {
				const float safeDelta = std::isfinite( trimDelta )
											? clampF( trimDelta, -cfg_.console.trimMaxOffset,
													  cfg_.console.trimMaxOffset )
											: 0.0f;
				rt.trimOffset = safeDelta;
				outVal = clampF( outVal + safeDelta, traits.minValue, traits.maxValue );
				if ( isTouched ) {
					if ( rt.punchActive == 0u ) {
						rt.punchActive = 1u;
						rt.punchInTimeSec = playheadSec;
						rt.capturedSampleCount = 0u;
					}
					recordSample( playheadSec, outVal );
				}
				break;
			}
		}

		rt.lastOutputValue = outVal;
		return outVal;
	}

	void stopConsolePass( uint32_t trackHandle ) noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() ) {
			return;
		}
		ConsoleTrackRuntimePod& rt = consoleTracks_[trackHandle];
		if ( rt.punchActive != 0u ) {
			commitCapturedSegmentToTrack( trackHandle );
			rt.punchActive = 0u;
		}
		rt.latchActive = 0u;
		rt.isTouched = 0u;
	}

	[[nodiscard]] const ConsoleTrackRuntimePod* consoleTrackState( uint32_t trackHandle ) const noexcept {
		return ( enabled_ && trackHandle < consoleTracks_.size() ) ? &consoleTracks_[trackHandle] : nullptr;
	}

	[[nodiscard]] std::span<const ConsoleKeyPoint> consoleTrackKeyframes( uint32_t trackHandle ) const noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() ) {
			return {};
		}
		const size_t base =
			static_cast<size_t>( trackHandle ) * cfg_.capacities.maxConsoleKeyframesPerTrack;
		return std::span<const ConsoleKeyPoint>( consoleKeyframes_.data() + base,
												 consoleTracks_[trackHandle].keyframeCount );
	}

	[[nodiscard]] float sampleConsoleTrack( uint32_t trackHandle, double timeSec ) const noexcept {
		if ( !enabled_ || trackHandle >= consoleTracks_.size() || !std::isfinite( timeSec ) ) {
			return 0.0f;
		}
		return evaluateConsoleCurveInternal( trackHandle, timeSec );
	}

	// ========================================================================
	// 6. MIDI 2.0 32-bit UMP Routing & GrandMA3 Show-File Cue Importer
	// ========================================================================

	[[nodiscard]] bool addMidi2Binding( const Midi2ParamBinding& binding ) noexcept {
		if ( !enabled_ || midi2Bindings_.size() >= cfg_.capacities.maxConsoleTracks ||
			 !std::isfinite( binding.minValue ) || !std::isfinite( binding.maxValue ) ||
			 binding.minValue > binding.maxValue ) {
			return false;
		}
		midi2Bindings_.push_back( binding );
		return true;
	}

	[[nodiscard]] bool dispatchMidi2UmpPacket( uint32_t word0, uint32_t word1,
											   AutomationParamId& outParam, float& outMappedValue,
											   Midi2ControlMessage* outDecoded = nullptr ) const noexcept {
		if ( !enabled_ ) {
			return false;
		}
		Midi2ControlMessage msg{};
		if ( !decodeMidi2Ump( word0, word1, msg ) ) {
			return false;
		}
		if ( outDecoded != nullptr ) {
			*outDecoded = msg;
		}
		for ( const Midi2ParamBinding& b : midi2Bindings_ ) {
			if ( b.enabled != 0u && b.group == msg.group && b.channel == msg.channel &&
				 b.controllerIndex == msg.controllerIndex ) {
				outParam = b.targetParam;
				const double mapped = static_cast<double>( b.minValue ) +
									  ( static_cast<double>( b.maxValue ) - static_cast<double>( b.minValue ) ) *
										  msg.normalizedValue01;
				outMappedValue = static_cast<float>( mapped );
				return true;
			}
		}
		return false;
	}

	void clearGrandMa3Cues() noexcept { grandMa3Cues_.clear(); }

	[[nodiscard]] bool importGrandMa3Xml( std::string_view xmlText, uint32_t& outImportedCount ) noexcept {
		outImportedCount = 0u;
		if ( !enabled_ || xmlText.empty() ) {
			return false;
		}

		auto extractAttr = []( std::string_view tagBody, std::string_view attrName,
							   std::string_view& outVal ) noexcept -> bool {
			size_t pos = 0u;
			while ( pos < tagBody.size() ) {
				const size_t found = tagBody.find( attrName, pos );
				if ( found == std::string_view::npos ) {
					return false;
				}
				const bool boundaryBefore =
					( found == 0u || tagBody[found - 1u] == ' ' || tagBody[found - 1u] == '\t' ||
					  tagBody[found - 1u] == '\n' || tagBody[found - 1u] == '\r' );
				size_t after = found + attrName.size();
				if ( !boundaryBefore ) {
					pos = after;
					continue;
				}
				while ( after < tagBody.size() && ( tagBody[after] == ' ' || tagBody[after] == '\t' ) ) {
					++after;
				}
				if ( after >= tagBody.size() || tagBody[after] != '=' ) {
					pos = after;
					continue;
				}
				++after;
				while ( after < tagBody.size() && ( tagBody[after] == ' ' || tagBody[after] == '\t' ) ) {
					++after;
				}
				if ( after >= tagBody.size() || ( tagBody[after] != '"' && tagBody[after] != '\'' ) ) {
					return false;
				}
				const char quote = tagBody[after++];
				const size_t close = tagBody.find( quote, after );
				if ( close == std::string_view::npos ) {
					return false;
				}
				outVal = tagBody.substr( after, close - after );
				return true;
			}
			return false;
		};

		const size_t startSize = grandMa3Cues_.size();
		auto rollbackAndFail = [&]() noexcept -> bool {
			grandMa3Cues_.resize( startSize );
			outImportedCount = 0u;
			return false;
		};

		size_t cursor = 0u;
		while ( cursor < xmlText.size() ) {
			const size_t tagStart = xmlText.find( "<Cue", cursor );
			if ( tagStart == std::string_view::npos ) {
				break;
			}
			const size_t nextChar = tagStart + 4u;
			if ( nextChar < xmlText.size() && xmlText[nextChar] != ' ' && xmlText[nextChar] != '\t' &&
				 xmlText[nextChar] != '\n' && xmlText[nextChar] != '\r' ) {
				cursor = nextChar;
				continue;
			}
			const size_t tagEnd = xmlText.find( '>', nextChar );
			if ( tagEnd == std::string_view::npos ) {
				return rollbackAndFail();
			}
			const std::string_view body = xmlText.substr( nextChar, tagEnd - nextChar );
			cursor = tagEnd + 1u;

			if ( grandMa3Cues_.size() >= cfg_.capacities.maxGrandMa3Cues ) {
				return rollbackAndFail();
			}

			std::string_view numStr{};
			std::string_view paramStr{};
			std::string_view valStr{};
			if ( !extractAttr( body, "number", numStr ) || !extractAttr( body, "param", paramStr ) ||
				 !extractAttr( body, "value", valStr ) ) {
				return rollbackAndFail();
			}

			double cueNum = 0.0;
			double targetVal = 0.0;
			AutomationParamId paramId = AutomationParamId::LightingKeyDimmer01;
			if ( !detail::predictive::parseStrictFiniteDouble( numStr, cueNum ) || cueNum < 0.0 ||
				 !detail::predictive::parseStrictFiniteDouble( valStr, targetVal ) ||
				 !detail::predictive::parseAutomationParamId( paramStr, paramId ) ) {
				return rollbackAndFail();
			}

			GrandMa3CueImportRecord rec{};
			rec.sequenceId = 1u;
			rec.cueNumberMilli = static_cast<uint32_t>( std::llround( cueNum * 1000.0 ) );
			rec.targetParam = paramId;
			rec.targetValue = static_cast<float>( targetVal );
			rec.fadeInSec = 0.0f;
			rec.delaySec = 0.0f;
			rec.followSec = -1.0f;
			rec.isHardCut = 0u;

			std::string_view optStr{};
			if ( extractAttr( body, "sequence", optStr ) ) {
				uint32_t seq = 0u;
				if ( !detail::predictive::parseStrictUint32( optStr, seq ) ) {
					return rollbackAndFail();
				}
				rec.sequenceId = seq;
			}
			if ( extractAttr( body, "fade", optStr ) ) {
				double d = 0.0;
				if ( !detail::predictive::parseStrictFiniteDouble( optStr, d ) || d < 0.0 ) {
					return rollbackAndFail();
				}
				rec.fadeInSec = static_cast<float>( d );
			}
			if ( extractAttr( body, "delay", optStr ) ) {
				double d = 0.0;
				if ( !detail::predictive::parseStrictFiniteDouble( optStr, d ) || d < 0.0 ) {
					return rollbackAndFail();
				}
				rec.delaySec = static_cast<float>( d );
			}
			if ( extractAttr( body, "follow", optStr ) ) {
				double d = 0.0;
				if ( !detail::predictive::parseStrictFiniteDouble( optStr, d ) ) {
					return rollbackAndFail();
				}
				rec.followSec = static_cast<float>( d );
			}
			if ( extractAttr( body, "hard_cut", optStr ) ) {
				rec.isHardCut = ( optStr == "true" || optStr == "1" ) ? 1u : 0u;
			}
			rec.masterCueId = ( rec.sequenceId << 16u ) ^ rec.cueNumberMilli;
			rec.valid = 1u;
			grandMa3Cues_.push_back( rec );
			++outImportedCount;
		}
		return outImportedCount > 0u;
	}

	[[nodiscard]] bool importGrandMa3Json( std::string_view jsonText, uint32_t& outImportedCount ) {
		outImportedCount = 0u;
		if ( !enabled_ || jsonText.empty() ) {
			return false;
		}
		auto parsed = engine::core::parseConfigJson( jsonText, "<grandma3>" );
		if ( !parsed || !parsed.value().isObject() ) {
			return false;
		}
		engine::core::ConfigReader root( parsed.value().asObject(), "<grandma3>" );
		const size_t startSize = grandMa3Cues_.size();
		if ( startSize >= cfg_.capacities.maxGrandMa3Cues ) {
			return false;
		}
		const size_t remainingCap = cfg_.capacities.maxGrandMa3Cues - startSize;

		root.requireObjectArray( "cues", 1u, remainingCap, [&]( size_t, engine::core::ConfigReader& c ) {
			const uint32_t seq = c.requireUintAtLeast( "sequence", 1u, 1000000u );
			const double cueNum = c.requireDoubleAtLeast( "number", 0.0, 100000.0 );
			const std::string paramName = c.requireString( "param", false );
			const float targetVal = c.requireFloat( "value", -1e6f, 1e6f );
			const float fadeSec = c.requireFloatAtLeast( "fade", 0.0f, 3600.0f );
			const float delaySec = c.requireFloatAtLeast( "delay", 0.0f, 3600.0f );
			const float followSec = c.requireFloat( "follow", -1.0f, 3600.0f );
			const bool hardCut = c.requireBool( "hard_cut" );

			AutomationParamId paramId = AutomationParamId::LightingKeyDimmer01;
			if ( c.ok() && !detail::predictive::parseAutomationParamId( paramName, paramId ) ) {
				c.fail( engine::core::ConfigErrorCode::RangeViolation, "param",
						"unknown automation parameter name" );
				return;
			}
			if ( !c.ok() ) {
				return;
			}
			GrandMa3CueImportRecord rec{};
			rec.sequenceId = seq;
			rec.cueNumberMilli = static_cast<uint32_t>( std::llround( cueNum * 1000.0 ) );
			rec.masterCueId = ( seq << 16u ) ^ rec.cueNumberMilli;
			rec.targetParam = paramId;
			rec.targetValue = targetVal;
			rec.fadeInSec = fadeSec;
			rec.delaySec = delaySec;
			rec.followSec = followSec;
			rec.isHardCut = hardCut ? 1u : 0u;
			rec.valid = 1u;
			grandMa3Cues_.push_back( rec );
		} );

		if ( auto st = root.finishStrict(); !st ) {
			grandMa3Cues_.resize( startSize );
			return false;
		}
		outImportedCount = static_cast<uint32_t>( grandMa3Cues_.size() - startSize );
		return outImportedCount > 0u;
	}

	[[nodiscard]] std::span<const GrandMa3CueImportRecord> grandMa3Cues() const noexcept {
		return grandMa3Cues_;
	}

	[[nodiscard]] bool exportGrandMa3ToMasterCue( uint32_t recordIndex, MasterCueDesc& outCue,
												  MasterCueChannelTarget& outTarget ) const noexcept {
		if ( !enabled_ || recordIndex >= grandMa3Cues_.size() ) {
			return false;
		}
		const GrandMa3CueImportRecord& rec = grandMa3Cues_[recordIndex];
		if ( rec.valid == 0u ) {
			return false;
		}
		outCue = MasterCueDesc{};
		outCue.cueId = rec.masterCueId;
		outCue.isHardCut = rec.isHardCut;
		outCue.enabled = 1u;
		outCue.autoFollowDelaySec = rec.followSec;

		outTarget = MasterCueChannelTarget{};
		outTarget.param = rec.targetParam;
		outTarget.blendMode = BlendMode::Override;
		outTarget.easeCurve = CueEaseCurve::Cie1931Perceptual;
		outTarget.leadOrDelaySec = rec.delaySec;
		outTarget.fadeDurationSec = rec.fadeInSec;
		outTarget.targetValue = rec.targetValue;
		return true;
	}

	// ========================================================================
	// 7. Authoritative Networked Master Cue Sync API
	// ========================================================================

	void resetNetworkSync( uint64_t initialServerTick = 0ull ) noexcept {
		networkServerTick_ = initialServerTick;
		networkCueSeqCounter_ = 0u;
		networkPeers_.clear();
		networkCueQueue_.clear();
		std::fill( networkCueDispatched_.begin(), networkCueDispatched_.end(), 0u );
	}

	[[nodiscard]] uint32_t registerNetworkedPeer( uint32_t peerId, uint32_t rttTicks,
												  uint64_t initialPeerTick = 0ull ) noexcept {
		if ( !enabled_ || networkPeers_.size() >= cfg_.capacities.maxNetworkedCuePeers ) {
			return kInvalidAutomationHandle;
		}
		NetworkedCuePeerState p{};
		p.peerId = peerId;
		p.rttTicks = rttTicks;
		p.currentTick = initialPeerTick;
		p.active = 1u;
		const uint32_t handle = static_cast<uint32_t>( networkPeers_.size() );
		networkPeers_.push_back( p );
		return handle;
	}

	[[nodiscard]] bool scheduleAuthoritativeCue( uint32_t cueId, AutomationParamId targetParam,
												 float targetValue, float fadeDurationSec,
												 uint32_t requestedLeadTicks,
												 NetworkedMasterCuePacket& outPacket,
												 bool isExtendedTarget = false,
												 ExtendedAutomationTargetDomain extDomain =
													 ExtendedAutomationTargetDomain::AuthoritativeNetworkedMasterCues ) noexcept {
		if ( !enabled_ || networkCueQueue_.size() >= cfg_.capacities.maxNetworkedCueQueue ||
			 !std::isfinite( targetValue ) || !std::isfinite( fadeDurationSec ) || fadeDurationSec < 0.0f ) {
			return false;
		}
		uint32_t maxHalfRtt = 0u;
		for ( const NetworkedCuePeerState& p : networkPeers_ ) {
			if ( p.active != 0u ) {
				maxHalfRtt = std::max( maxHalfRtt, ( p.rttTicks + 1u ) / 2u );
			}
		}
		const uint32_t effLead =
			std::max( std::max( requestedLeadTicks, cfg_.networkSync.defaultLeadTicks ), maxHalfRtt );

		NetworkedMasterCuePacket pkt{};
		pkt.cueId = cueId;
		pkt.sequenceNumber = ++networkCueSeqCounter_;
		pkt.issuedAtServerTick = networkServerTick_;
		pkt.executeAtTick = networkServerTick_ + static_cast<uint64_t>( effLead );
		pkt.targetParam = targetParam;
		pkt.extDomain = extDomain;
		pkt.isExtendedTarget = isExtendedTarget ? 1u : 0u;
		pkt.targetValue = targetValue;
		pkt.fadeDurationSec = fadeDurationSec;
		pkt.payloadChecksumFnv64 = detail::predictive::computeNetworkCuePacketChecksum( pkt );

		const size_t cueIdx = networkCueQueue_.size();
		const size_t maxPeers = cfg_.capacities.maxNetworkedCuePeers;
		for ( size_t pi = 0u; pi < maxPeers; ++pi ) {
			networkCueDispatched_[cueIdx * maxPeers + pi] = 0u;
		}
		networkCueQueue_.push_back( pkt );
		extendedTargets_.activeNetworkedCueCount = static_cast<uint32_t>( networkCueQueue_.size() );
		outPacket = pkt;
		return true;
	}

	[[nodiscard]] NetworkedCueSyncReport advanceAuthoritativeNetworkTick( uint64_t newServerTick ) noexcept {
		NetworkedCueSyncReport rep{};
		if ( !enabled_ ) {
			return rep;
		}
		networkServerTick_ = newServerTick;
		simTick_ = newServerTick;

		const size_t cueCount = networkCueQueue_.size();
		const size_t peerCount = networkPeers_.size();
		const size_t maxPeers = cfg_.capacities.maxNetworkedCuePeers;

		for ( size_t pi = 0u; pi < peerCount; ++pi ) {
			NetworkedCuePeerState& p = networkPeers_[pi];
			if ( p.active == 0u ) {
				continue;
			}
			// Peers synced to authoritative clock advance to newServerTick unless explicitly skewed.
			p.currentTick = newServerTick;
			for ( size_t ci = 0u; ci < cueCount; ++ci ) {
				const NetworkedMasterCuePacket& pkt = networkCueQueue_[ci];
				uint8_t& disp = networkCueDispatched_[ci * maxPeers + pi];
				if ( disp != 0u ) {
					continue;
				}
				if ( p.currentTick >= pkt.executeAtTick ) {
					const int64_t skew = static_cast<int64_t>( p.currentTick - pkt.executeAtTick );
					p.lastExecutedCueId = pkt.cueId;
					p.lastExecutedTick = p.currentTick;
					p.lastTickSkew = skew;
					++p.executedCueCount;
					if ( skew > static_cast<int64_t>( cfg_.networkSync.maxAcceptableTickSkew ) ) {
						p.resyncRequired = 1u;
					}
					disp = 1u;
					++rep.dispatchedThisTickCount;
					extendedTargets_.lastAuthoritativeCueTick = pkt.executeAtTick;
					extendedTargets_.lastAuthoritativeCueId = pkt.cueId;
					if ( pkt.isExtendedTarget != 0u ) {
						applyExtendedFieldTarget( pkt.extDomain, 0u, pkt.targetValue );
					}
				}
			}
		}

		rep.serverTick = networkServerTick_;
		rep.scheduledCueCount = static_cast<uint32_t>( cueCount );
		rep.peerCount = static_cast<uint32_t>( peerCount );
		rep.allPeersTickAligned = 1u;
		rep.anyResyncRequired = 0u;
		rep.maxObservedSkewTicks = 0;
		for ( size_t pi = 0u; pi < peerCount; ++pi ) {
			const NetworkedCuePeerState& p = networkPeers_[pi];
			if ( p.active == 0u ) {
				continue;
			}
			rep.maxObservedSkewTicks = std::max( rep.maxObservedSkewTicks, std::abs( p.lastTickSkew ) );
			if ( p.lastTickSkew != 0 ) {
				rep.allPeersTickAligned = 0u;
			}
			if ( p.resyncRequired != 0u ) {
				rep.anyResyncRequired = 1u;
			}
		}
		rep.valid = 1u;
		return rep;
	}

	[[nodiscard]] bool stepSingleNetworkedPeer( uint32_t peerHandle, uint64_t peerTick,
												uint32_t& outFiredCount ) noexcept {
		outFiredCount = 0u;
		if ( !enabled_ || peerHandle >= networkPeers_.size() ) {
			return false;
		}
		NetworkedCuePeerState& p = networkPeers_[peerHandle];
		if ( p.active == 0u ) {
			return false;
		}
		p.currentTick = peerTick;
		const size_t cueCount = networkCueQueue_.size();
		const size_t maxPeers = cfg_.capacities.maxNetworkedCuePeers;
		for ( size_t ci = 0u; ci < cueCount; ++ci ) {
			const NetworkedMasterCuePacket& pkt = networkCueQueue_[ci];
			uint8_t& disp = networkCueDispatched_[ci * maxPeers + peerHandle];
			if ( disp != 0u ) {
				continue;
			}
			if ( peerTick >= pkt.executeAtTick ) {
				const int64_t skew = static_cast<int64_t>( peerTick - pkt.executeAtTick );
				p.lastExecutedCueId = pkt.cueId;
				p.lastExecutedTick = peerTick;
				p.lastTickSkew = skew;
				++p.executedCueCount;
				if ( skew > static_cast<int64_t>( cfg_.networkSync.maxAcceptableTickSkew ) ) {
					p.resyncRequired = 1u;
				}
				disp = 1u;
				++outFiredCount;
			}
		}
		return true;
	}

	[[nodiscard]] const NetworkedCuePeerState* networkedPeerState( uint32_t peerHandle ) const noexcept {
		return ( enabled_ && peerHandle < networkPeers_.size() ) ? &networkPeers_[peerHandle] : nullptr;
	}

	// ========================================================================
	// 8. Bit-Exact Trivially-Copyable POD Scrubbing Snapshots
	// ========================================================================

	[[nodiscard]] bool captureSnapshot( AutomationEngineSnapshotPod& outSnap ) const noexcept {
		if ( !enabled_ ) {
			return false;
		}
		outSnap = AutomationEngineSnapshotPod{};
		outSnap.magic = kPredictiveSnapshotMagic;
		outSnap.version = kPredictiveSnapshotVersion;
		outSnap.flags = 0u;
		outSnap.snapshotTick = simTick_;
		outSnap.simTimeSec = simTimeSec_;

		// MPC channels
		const uint32_t mpcN =
			std::min( static_cast<uint32_t>( mpcChannels_.size() ), kSnapshotMaxMpcChannels );
		if ( mpcChannels_.size() > kSnapshotMaxMpcChannels ) {
			outSnap.flags |= 1u;
		}
		outSnap.mpcChannelCount = mpcN;
		for ( uint32_t i = 0u; i < mpcN; ++i ) {
			outSnap.mpcChannels[i] = mpcChannels_[i];
		}

		// STL state (copy chronological samples from oldest to newest into snapshot ring)
		outSnap.stlSimTimeSec = stlSimTimeSec_;
		const uint32_t sigN = std::min( stlActiveSignalCount_, kSnapshotMaxStlSignals );
		const uint32_t ringN = std::min( stlRingCount_, kSnapshotMaxStlRingSamples );
		const uint32_t monN =
			std::min( static_cast<uint32_t>( stlMonitorRuntimes_.size() ), kSnapshotMaxStlMonitors );
		if ( stlActiveSignalCount_ > kSnapshotMaxStlSignals || stlRingCount_ > kSnapshotMaxStlRingSamples ||
			 stlMonitorRuntimes_.size() > kSnapshotMaxStlMonitors ) {
			outSnap.flags |= 1u;
		}
		outSnap.stlSignalCount = sigN;
		outSnap.stlRingCount = ringN;
		outSnap.stlRingWriteHead = ringN % kSnapshotMaxStlRingSamples;
		outSnap.stlMonitorCount = monN;

		const uint32_t liveRingCap = cfg_.capacities.maxStlRingHistory;
		if ( ringN > 0u && liveRingCap > 0u ) {
			const uint32_t newestLiveSlot = ( stlRingWriteHead_ + liveRingCap - 1u ) % liveRingCap;
			const uint32_t oldestCopiedSlot = ( newestLiveSlot + liveRingCap - ( ringN - 1u ) ) % liveRingCap;
			for ( uint32_t i = 0u; i < ringN; ++i ) {
				const uint32_t srcSlot = ( oldestCopiedSlot + i ) % liveRingCap;
				outSnap.stlTimestampsSec[i] = stlTimestamps_[srcSlot];
				for ( uint32_t sg = 0u; sg < sigN; ++sg ) {
					outSnap.stlSignalSamples[static_cast<size_t>( sg ) * kSnapshotMaxStlRingSamples + i] =
						stlSignalRing_[static_cast<size_t>( sg ) * liveRingCap + srcSlot];
				}
			}
		}
		for ( uint32_t i = 0u; i < monN; ++i ) {
			outSnap.stlMonitors[i] = stlMonitorRuntimes_[i];
		}

		// Console playhead & tracks
		outSnap.consolePlayheadSec = consolePlayheadSec_;
		const uint32_t trN =
			std::min( static_cast<uint32_t>( consoleTracks_.size() ), kSnapshotMaxConsoleTracks );
		if ( consoleTracks_.size() > kSnapshotMaxConsoleTracks ) {
			outSnap.flags |= 1u;
		}
		outSnap.consoleTrackCount = trN;
		for ( uint32_t i = 0u; i < trN; ++i ) {
			outSnap.consoleTracks[i] = consoleTracks_[i];
		}

		// Networked cue sync
		outSnap.networkServerTick = networkServerTick_;
		outSnap.networkCueSequenceCounter = networkCueSeqCounter_;
		const uint32_t peerN =
			std::min( static_cast<uint32_t>( networkPeers_.size() ), kSnapshotMaxNetworkedPeers );
		const uint32_t cueN =
			std::min( static_cast<uint32_t>( networkCueQueue_.size() ), kSnapshotMaxNetworkedCues );
		if ( networkPeers_.size() > kSnapshotMaxNetworkedPeers ||
			 networkCueQueue_.size() > kSnapshotMaxNetworkedCues ) {
			outSnap.flags |= 1u;
		}
		outSnap.networkPeerCount = peerN;
		outSnap.networkPendingCueCount = cueN;
		for ( uint32_t i = 0u; i < peerN; ++i ) {
			outSnap.networkPeers[i] = networkPeers_[i];
		}
		for ( uint32_t i = 0u; i < cueN; ++i ) {
			outSnap.networkPendingCues[i] = networkCueQueue_[i];
		}

		outSnap.extendedTargets = extendedTargets_;
		outSnap.checksumFnv64 = detail::predictive::computeSnapshotChecksum( outSnap );
		return true;
	}

	[[nodiscard]] bool restoreSnapshot( const AutomationEngineSnapshotPod& snap ) noexcept {
		if ( !enabled_ || snap.magic != kPredictiveSnapshotMagic ||
			 snap.version != kPredictiveSnapshotVersion ) {
			return false;
		}
		if ( snap.checksumFnv64 != detail::predictive::computeSnapshotChecksum( snap ) ) {
			return false;
		}
		if ( snap.mpcChannelCount > std::min( cfg_.capacities.maxMpcChannels, kSnapshotMaxMpcChannels ) ||
			 snap.stlSignalCount > std::min( cfg_.capacities.maxStlSignals, kSnapshotMaxStlSignals ) ||
			 snap.stlRingCount > std::min( cfg_.capacities.maxStlRingHistory, kSnapshotMaxStlRingSamples ) ||
			 snap.stlMonitorCount >
				 std::min( static_cast<uint32_t>( stlMonitorRuntimes_.size() ), kSnapshotMaxStlMonitors ) ||
			 snap.consoleTrackCount >
				 std::min( static_cast<uint32_t>( consoleTracks_.size() ), kSnapshotMaxConsoleTracks ) ||
			 snap.networkPeerCount >
				 std::min( cfg_.capacities.maxNetworkedCuePeers, kSnapshotMaxNetworkedPeers ) ||
			 snap.networkPendingCueCount >
				 std::min( cfg_.capacities.maxNetworkedCueQueue, kSnapshotMaxNetworkedCues ) ) {
			return false;
		}

		simTick_ = snap.snapshotTick;
		simTimeSec_ = snap.simTimeSec;

		// Restore MPC channels
		mpcChannels_.resize( snap.mpcChannelCount );
		for ( uint32_t i = 0u; i < snap.mpcChannelCount; ++i ) {
			mpcChannels_[i] = snap.mpcChannels[i];
		}

		// Restore STL ring & replay node evaluation chronologically for bit-exact temporal windows!
		stlSimTimeSec_ = snap.stlSimTimeSec;
		stlActiveSignalCount_ = snap.stlSignalCount;
		stlRingCount_ = 0u;
		stlRingWriteHead_ = 0u;
		const uint32_t liveRingCap = cfg_.capacities.maxStlRingHistory;
		const uint32_t sigCap = cfg_.capacities.maxStlSignals;

		for ( uint32_t i = 0u; i < snap.stlRingCount; ++i ) {
			const uint32_t slot = stlRingWriteHead_;
			stlTimestamps_[slot] = snap.stlTimestampsSec[i];
			for ( uint32_t sg = 0u; sg < sigCap; ++sg ) {
				stlSignalRing_[static_cast<size_t>( sg ) * liveRingCap + slot] =
					( sg < snap.stlSignalCount )
						? snap.stlSignalSamples[static_cast<size_t>( sg ) * kSnapshotMaxStlRingSamples + i]
						: 0.0f;
			}
			stlRingWriteHead_ = ( slot + 1u ) % liveRingCap;
			++stlRingCount_;
			evaluateStlNodesAtSlot( slot, stlRingCount_ );
		}
		for ( uint32_t i = 0u; i < snap.stlMonitorCount; ++i ) {
			stlMonitorRuntimes_[i] = snap.stlMonitors[i];
		}

		// Restore Console playhead & runtime states
		consolePlayheadSec_ = snap.consolePlayheadSec;
		consoleTracks_.resize( snap.consoleTrackCount );
		for ( uint32_t i = 0u; i < snap.consoleTrackCount; ++i ) {
			consoleTracks_[i] = snap.consoleTracks[i];
		}

		// Restore Networked cue sync
		networkServerTick_ = snap.networkServerTick;
		networkCueSeqCounter_ = snap.networkCueSequenceCounter;
		networkPeers_.resize( snap.networkPeerCount );
		for ( uint32_t i = 0u; i < snap.networkPeerCount; ++i ) {
			networkPeers_[i] = snap.networkPeers[i];
		}
		networkCueQueue_.resize( snap.networkPendingCueCount );
		const size_t maxPeers = cfg_.capacities.maxNetworkedCuePeers;
		for ( uint32_t ci = 0u; ci < snap.networkPendingCueCount; ++ci ) {
			networkCueQueue_[ci] = snap.networkPendingCues[ci];
			for ( uint32_t pi = 0u; pi < snap.networkPeerCount; ++pi ) {
				networkCueDispatched_[static_cast<size_t>( ci ) * maxPeers + pi] =
					( networkPeers_[pi].currentTick >= networkCueQueue_[ci].executeAtTick ) ? 1u : 0u;
			}
		}

		extendedTargets_ = snap.extendedTargets;
		return true;
	}

	// ========================================================================
	// 9. Auto-DP / Auto-Scout QA Bot API
	// ========================================================================

	[[nodiscard]] AutoScoutDailiesReport
	runAutoScoutAudit( std::span<const AutoScoutWaypointSample> waypoints ) noexcept {
		AutoScoutDailiesReport rep{};
		if ( !enabled_ ) {
			return rep;
		}
		qaAudits_.clear();
		const uint32_t n =
			std::min( static_cast<uint32_t>( waypoints.size() ), cfg_.capacities.maxQaWaypoints );
		uint64_t hash = detail::predictive::kFnv1aOffsetBasis64;

		for ( uint32_t i = 0u; i < n; ++i ) {
			const AutoScoutWaypointSample& s = waypoints[i];
			AutoScoutWaypointAudit audit{};
			audit.waypointId = s.waypointId;
			audit.violationMask = kAutoScoutViolationNone;
			audit.suggestedClampedFlashHz = std::min(
				std::isfinite( s.rollingFlashesPerSec ) ? std::max( 0.0f, s.rollingFlashesPerSec ) : 0.0f,
				cfg_.autoScout.maxWcagFlashesPerSec );

			const bool allFinite = isFinite3( s.cameraPosCm ) && std::isfinite( s.wallClearanceCm ) &&
								   std::isfinite( s.measuredExposureEv ) &&
								   std::isfinite( s.rollingFlashesPerSec ) &&
								   std::isfinite( s.luminanceStepNits ) &&
								   std::isfinite( s.subjectContrastRatio );
			if ( !allFinite ) {
				audit.violationMask |= kAutoScoutViolationNonFinite;
				++rep.nonFiniteCount;
			} else {
				rep.minObservedClearanceCm = std::min( rep.minObservedClearanceCm, s.wallClearanceCm );
				rep.maxObservedFlashesPerSec = std::max( rep.maxObservedFlashesPerSec, s.rollingFlashesPerSec );

				// 1. Camera clip / clearance check
				if ( s.cameraClipped != 0u || s.wallClearanceCm < cfg_.autoScout.minCameraClearanceCm ) {
					audit.violationMask |= kAutoScoutViolationCameraClip;
					audit.suggestedPullbackCm =
						std::max( 0.0f, cfg_.autoScout.minCameraClearanceCm - s.wallClearanceCm );
					++rep.cameraClipCount;
				}
				// 2. WCAG 2.3.1 flash rate ceiling check
				if ( s.rollingFlashesPerSec > cfg_.autoScout.maxWcagFlashesPerSec ) {
					audit.violationMask |= kAutoScoutViolationWcagFlash;
					audit.suggestedClampedFlashHz = cfg_.autoScout.maxWcagFlashesPerSec;
					++rep.wcagFlashViolationCount;
				}
				// 3. Luminance spike check
				if ( s.luminanceStepNits > cfg_.autoScout.maxLuminanceStepNits ) {
					audit.violationMask |= kAutoScoutViolationLuminanceSpike;
					++rep.luminanceSpikeCount;
				}
				// 4. Exposure EV corridor check
				if ( s.measuredExposureEv < cfg_.autoScout.exposureCorridorMinEv ) {
					audit.violationMask |= kAutoScoutViolationExposureCorridor;
					audit.suggestedExposureDeltaEv =
						cfg_.autoScout.exposureCorridorMinEv - s.measuredExposureEv;
					rep.maxObservedEvDeviation =
						std::max( rep.maxObservedEvDeviation, std::abs( audit.suggestedExposureDeltaEv ) );
					++rep.exposureCorridorViolationCount;
				} else if ( s.measuredExposureEv > cfg_.autoScout.exposureCorridorMaxEv ) {
					audit.violationMask |= kAutoScoutViolationExposureCorridor;
					audit.suggestedExposureDeltaEv =
						cfg_.autoScout.exposureCorridorMaxEv - s.measuredExposureEv;
					rep.maxObservedEvDeviation =
						std::max( rep.maxObservedEvDeviation, std::abs( audit.suggestedExposureDeltaEv ) );
					++rep.exposureCorridorViolationCount;
				}
				// 5. Subject contrast readability check
				if ( s.subjectContrastRatio < cfg_.autoScout.minSubjectContrastRatio ) {
					audit.violationMask |= kAutoScoutViolationLowContrast;
					++rep.lowContrastCount;
				}
			}

			audit.passed = ( audit.violationMask == kAutoScoutViolationNone ) ? 1u : 0u;
			if ( audit.passed != 0u ) {
				++rep.passedCount;
			} else {
				++rep.failedCount;
			}
			++rep.totalAudited;
			qaAudits_.push_back( audit );

			hash = detail::predictive::fnvHashInt( hash, audit.waypointId );
			hash = detail::predictive::fnvHashInt( hash, audit.violationMask );
			hash = fnv1a64Float( hash, audit.suggestedPullbackCm );
			hash = fnv1a64Float( hash, audit.suggestedExposureDeltaEv );
			hash = fnv1a64Float( hash, audit.suggestedClampedFlashHz );
		}

		if ( rep.totalAudited == 0u ) {
			rep.minObservedClearanceCm = 0.0f;
		}
		rep.reportChecksumFnv64 = hash;
		return rep;
	}

	[[nodiscard]] std::span<const AutoScoutWaypointAudit> autoScoutAudits() const noexcept {
		return qaAudits_;
	}

	// ========================================================================
	// 10. "Directing by Intent" Semantic Macro Expander API
	// ========================================================================

	void clearIntentLeafOverrides() noexcept { intentLeafOverrides_.clear(); }

	[[nodiscard]] bool setIntentLeafOverride( AutomationParamId targetParam, float value,
											  BlendMode blendMode = BlendMode::Override ) noexcept {
		if ( !enabled_ || !std::isfinite( value ) ) {
			return false;
		}
		for ( IntentLeafOverride& ov : intentLeafOverrides_ ) {
			if ( ov.targetParam == targetParam ) {
				ov.value = value;
				ov.blendMode = blendMode;
				ov.enabled = 1u;
				return true;
			}
		}
		if ( intentLeafOverrides_.size() >= cfg_.capacities.maxIntentLeafOverrides ) {
			return false;
		}
		IntentLeafOverride ov{};
		ov.targetParam = targetParam;
		ov.blendMode = blendMode;
		ov.enabled = 1u;
		ov.value = value;
		intentLeafOverrides_.push_back( ov );
		return true;
	}

	[[nodiscard]] bool registerCustomIntentMacro( uint32_t macroId,
												  std::span<const ExpandedIntentBinding> bindings ) noexcept {
		if ( !enabled_ || bindings.empty() ||
			 bindings.size() > cfg_.capacities.maxIntentBindingsPerMacro ||
			 customIntentMacros_.size() >= cfg_.capacities.maxIntentMacros ) {
			return false;
		}
		const size_t offset = customMacroBindings_.size();
		if ( offset + bindings.size() > customMacroBindings_.capacity() ) {
			return false;
		}
		for ( const ExpandedIntentBinding& b : bindings ) {
			if ( !std::isfinite( b.resolvedValue ) ) {
				customMacroBindings_.resize( offset );
				return false;
			}
			customMacroBindings_.push_back( b );
		}
		CustomIntentMacro m{};
		m.macroId = macroId;
		m.bindingOffset = static_cast<uint32_t>( offset );
		m.bindingCount = static_cast<uint32_t>( bindings.size() );
		m.active = 1u;
		customIntentMacros_.push_back( m );
		return true;
	}

	[[nodiscard]] IntentExpansionResult expandDirectorIntent( const DirectorIntentRequest& req,
															  std::span<ExpandedIntentBinding> outBindings ) noexcept {
		IntentExpansionResult res{};
		res.preset = req.preset;
		if ( !enabled_ || outBindings.empty() || !std::isfinite( req.intensity01 ) ) {
			return res;
		}

		const float intensity = clampF( req.intensity01, 0.0f, cfg_.intent.maxIntensityScale );
		const float blendDur = ( std::isfinite( req.blendDurationSec ) && req.blendDurationSec >= 0.0f )
								   ? req.blendDurationSec
								   : cfg_.intent.defaultBlendDurationSec;
		const bool applyOverrides = ( req.applyLeafOverrides != 0u );

		uint32_t count = 0u;
		uint32_t leafApplied = 0u;

		switch ( req.preset ) {
			case DirectorIntentPreset::NoirClimax: {
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraExposureBiasEv,
									 -0.85f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraFocalLengthMm,
									 65.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraApertureFStop,
									 1.8f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingKeyDimmer01,
									 1.45f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingFillDimmer01,
									 0.12f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingRimDimmer01,
									 2.20f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied,
									 AutomationParamId::LightingNegativeFill01, 0.85f, intensity, blendDur,
									 req.priority, BlendMode::Override, applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingCctKelvin,
									 4300.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CinemaFilmGrain01,
									 0.45f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied,
									 AutomationParamId::FilterAnamorphicStreak01, 0.55f, intensity, blendDur,
									 req.priority, BlendMode::Override, applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::MusicIntensity01,
									 0.90f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				break;
			}
			case DirectorIntentPreset::PastoralDawn: {
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraExposureBiasEv,
									 0.35f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraFocalLengthMm,
									 40.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingKeyDimmer01,
									 1.15f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingFillDimmer01,
									 0.72f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingCctKelvin,
									 3200.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::FilterProMist01,
									 0.38f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::NubisCloudCoverage01,
									 0.28f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied,
									 AutomationParamId::NubisGodRayGapAlign01, 0.85f, intensity, blendDur,
									 req.priority, BlendMode::Override, applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::MusicIntensity01,
									 0.22f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendExtendedIntentBinding( outBindings, count,
											 ExtendedAutomationTargetDomain::GroomAndFoliageDynamics, 1u,
											 0.25f, 0.35f, intensity, blendDur, req.priority );
				break;
			}
			case DirectorIntentPreset::SuperstormDread: {
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::CameraExposureBiasEv,
									 -1.15f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied,
									 AutomationParamId::CameraHandheldTrauma01, 0.28f, intensity, blendDur,
									 req.priority, BlendMode::Override, applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingCctKelvin,
									 7400.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::LightingStrobeRateHz,
									 1.5f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::NubisCloudCoverage01,
									 0.96f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::SkyTurbidity, 9.5f,
									 intensity, blendDur, req.priority, BlendMode::Override, applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::OceanBeaufortScale,
									 10.5f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::SurfaceWetnessAccel,
									 14.0f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendIntentBinding( outBindings, count, leafApplied, AutomationParamId::MusicIntensity01,
									 0.92f, intensity, blendDur, req.priority, BlendMode::Override,
									 applyOverrides );
				appendExtendedIntentBinding( outBindings, count,
											 ExtendedAutomationTargetDomain::WeatherAndAtmosphericElectricity,
											 0u, 0.0f, 0.95f, intensity, blendDur, req.priority );
				appendExtendedIntentBinding( outBindings, count,
											 ExtendedAutomationTargetDomain::WeatherAndAtmosphericElectricity,
											 1u, 0.0f, 24.0f, intensity, blendDur, req.priority );
				appendExtendedIntentBinding( outBindings, count,
											 ExtendedAutomationTargetDomain::HydrologyAndZoneVolumes, 0u, 0.0f,
											 2.4f, intensity, blendDur, req.priority );
				break;
			}
			case DirectorIntentPreset::CustomMacro: {
				for ( const CustomIntentMacro& m : customIntentMacros_ ) {
					if ( m.active != 0u && m.macroId == req.customMacroId ) {
						for ( uint32_t i = 0u; i < m.bindingCount; ++i ) {
							const ExpandedIntentBinding& src = customMacroBindings_[m.bindingOffset + i];
							if ( src.isExtendedTarget != 0u ) {
								appendExtendedIntentBinding( outBindings, count, src.extDomain,
															 src.extFieldSlot, src.baseDefaultValue,
															 src.resolvedValue, intensity, blendDur,
															 req.priority );
							} else {
								appendIntentBinding( outBindings, count, leafApplied, src.targetParam,
													 src.resolvedValue, intensity, blendDur, req.priority,
													 src.blendMode, applyOverrides );
							}
						}
						break;
					}
				}
				break;
			}
			case DirectorIntentPreset::Count:
				break;
		}

		// Apply extended bindings to extendedTargets_ and compute deterministic FNV-64 checksum.
		uint64_t hash = detail::predictive::kFnv1aOffsetBasis64;
		hash = detail::predictive::fnvHashInt( hash, static_cast<uint8_t>( req.preset ) );
		hash = detail::predictive::fnvHashInt( hash, count );
		for ( uint32_t i = 0u; i < count; ++i ) {
			const ExpandedIntentBinding& b = outBindings[i];
			if ( b.isExtendedTarget != 0u ) {
				applyExtendedFieldTarget( b.extDomain, b.extFieldSlot, b.resolvedValue );
			}
			hash = detail::predictive::fnvHashInt( hash, static_cast<uint16_t>( b.targetParam ) );
			hash = detail::predictive::fnvHashInt( hash, static_cast<uint8_t>( b.extDomain ) );
			hash = detail::predictive::fnvHashInt( hash, b.isExtendedTarget );
			hash = detail::predictive::fnvHashInt( hash, b.overriddenByLeaf );
			hash = fnv1a64Float( hash, b.resolvedValue );
			hash = fnv1a64Float( hash, b.blendDurationSec );
		}

		res.bindingCount = count;
		res.leafOverridesApplied = leafApplied;
		res.expansionChecksumFnv64 = hash;
		res.deterministicValid = ( count > 0u ) ? 1u : 0u;
		return res;
	}

	[[nodiscard]] IntentExpansionResult expandDirectorIntentInternal( const DirectorIntentRequest& req ) noexcept {
		if ( !enabled_ ) {
			return IntentExpansionResult{};
		}
		return expandDirectorIntent( req, expandedIntentBindings_ );
	}

	[[nodiscard]] std::span<const ExpandedIntentBinding> lastExpandedIntentBindings( uint32_t count ) const noexcept {
		if ( !enabled_ ) {
			return {};
		}
		const size_t n = std::min<size_t>( count, expandedIntentBindings_.size() );
		return std::span<const ExpandedIntentBinding>( expandedIntentBindings_.data(), n );
	}
};

} // namespace engine::core::automation

#endif // ORRA_ENGINE_CORE_AUTOMATION_PREDICTIVE_CONTROL_STL_CONSOLE_AND_INTENT_AUTOMATION_HPP_INCLUDED
