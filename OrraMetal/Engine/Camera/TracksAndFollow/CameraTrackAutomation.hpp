#pragma once

#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Camera/TracksAndFollow/CameraTrackAutomation.h"
#include "Engine/Camera/TracksAndFollow/CameraTrackSystem.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine::camera::tracks {

// ============================================================================
// Strict Mirrored Config Schema:
//   OrraMetal/Engine/Config/Camera/TracksAndFollow/camera_track_automation_config.json
// ============================================================================
struct CameraTrackAutomationConfig {
	struct CapacitiesConfig {
		uint32_t maxLanes = 64u;
		uint32_t maxKeyframesPerLane = 256u;
		uint32_t maxSpatialVolumes = 64u;
		uint32_t maxTrackMarkers = 128u;
		uint32_t maxTriggerRules = 64u;
		uint32_t maxActiveTriggerActions = 32u;
		uint32_t maxEffectBindings = 64u;
		uint32_t cueQueueCapacity = 128u;
	};

	struct ScheimpflugLimitsConfig {
		float maxTiltDeg = 25.0f;
		float maxSwingDeg = 25.0f;
		double minDeterminant = 1e-7;
	};

	struct SpatialVolumesConfig {
		float defaultFeatherMarginCm = 150.0f;
		float activationEpsilon = 1e-4f;
		uint32_t defaultCorridorSamples = 24u;
	};

	struct TemporalDefaultsConfig {
		float defaultBpm = 120.0f;
		double defaultTimeOfDayHours = 12.0;
	};

	uint32_t schemaVersion = 1u;
	bool enabledByDefault = true;
	CapacitiesConfig capacities{};
	FocusServoDynamicsDesc focusServo{};
	ContinuousAfDesc autofocus{};
	ScheimpflugLimitsConfig scheimpflug{};
	DollyZoomDesc dollyZoom{};
	ExposureLockDesc exposureLock{};
	SpatialVolumesConfig spatialVolumes{};
	TemporalDefaultsConfig temporal{};

	[[nodiscard]] static ExposureCompensatorTarget parseExposureCompensator( std::string_view name,
																			 bool& ok ) noexcept {
		ok = true;
		if ( name == "none" ) {
			return ExposureCompensatorTarget::None;
		}
		if ( name == "iso" ) {
			return ExposureCompensatorTarget::IsoSensitivity;
		}
		if ( name == "variable_nd" ) {
			return ExposureCompensatorTarget::VariableNdStops;
		}
		if ( name == "shutter_angle" ) {
			return ExposureCompensatorTarget::ShutterAngleDeg;
		}
		ok = false;
		return ExposureCompensatorTarget::None;
	}

	[[nodiscard]] static engine::core::ConfigResult<CameraTrackAutomationConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		CameraTrackAutomationConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabledByDefault = r.requireBool( "enabled_by_default" );

		r.requireObject( "capacities", [&]( engine::core::ConfigReader& c ) {
			cfg.capacities.maxLanes = c.requireUintAtLeast( "max_lanes", 1u );
			cfg.capacities.maxKeyframesPerLane = c.requireUintAtLeast( "max_keyframes_per_lane", 2u );
			cfg.capacities.maxSpatialVolumes = c.requireUintAtLeast( "max_spatial_volumes", 1u );
			cfg.capacities.maxTrackMarkers = c.requireUintAtLeast( "max_track_markers", 1u );
			cfg.capacities.maxTriggerRules = c.requireUintAtLeast( "max_trigger_rules", 1u );
			cfg.capacities.maxActiveTriggerActions = c.requireUintAtLeast( "max_active_trigger_actions", 1u );
			cfg.capacities.maxEffectBindings = c.requireUintAtLeast( "max_effect_bindings", 1u );
			cfg.capacities.cueQueueCapacity = c.requireUintAtLeast( "cue_queue_capacity", 4u );
		} );

		r.requireObject( "focus_servo", [&]( engine::core::ConfigReader& f ) {
			cfg.focusServo.enableServoDynamics = f.requireBool( "enable_servo_dynamics" );
			cfg.focusServo.barrelTotalSweepDeg = f.requireFloat( "barrel_total_sweep_deg", 10.0f, 1080.0f );
			cfg.focusServo.barrelMinDiopter = f.requireFloat( "barrel_min_diopter", 0.0f, 10.0f );
			cfg.focusServo.barrelMaxDiopter = f.requireFloat( "barrel_max_diopter", 0.1f, 20.0f );
			cfg.focusServo.maxGearVelocityDegPerSec =
				f.requireFloat( "max_gear_velocity_deg_per_sec", 1.0f, 7200.0f );
			cfg.focusServo.maxGearAccelDegPerSec2 =
				f.requireFloat( "max_gear_accel_deg_per_sec2", 1.0f, 100000.0f );
			cfg.focusServo.gearBacklashDeg = f.requireFloat( "gear_backlash_deg", 0.0f, 15.0f );
			cfg.focusServo.focusBreathingCoeff = f.requireFloat( "focus_breathing_coeff", 0.0f, 5.0f );
			cfg.focusServo.compensateFocusBreathing = f.requireBool( "compensate_focus_breathing" );
			if ( f.ok() && cfg.focusServo.barrelMinDiopter >= cfg.focusServo.barrelMaxDiopter ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "barrel_max_diopter",
						"barrel_max_diopter must exceed barrel_min_diopter" );
			}
		} );

		r.requireObject( "autofocus", [&]( engine::core::ConfigReader& a ) {
			cfg.autofocus.predictiveLeadSec = a.requireFloat( "predictive_lead_sec", 0.0f, 1.0f );
			cfg.autofocus.occlusionGraceHoldSec = a.requireFloat( "occlusion_grace_hold_sec", 0.0f, 5.0f );
			cfg.autofocus.occlusionDepthJumpThresholdM =
				a.requireFloat( "occlusion_depth_jump_threshold_m", 0.05f, 100.0f );
			cfg.autofocus.splineHandoffDurationSec =
				a.requireFloat( "spline_handoff_duration_sec", 0.01f, 10.0f );
			cfg.autofocus.trackingOmega = a.requireFloat( "tracking_omega", 0.5f, 120.0f );
		} );

		r.requireObject( "scheimpflug", [&]( engine::core::ConfigReader& s ) {
			cfg.scheimpflug.maxTiltDeg = s.requireFloat( "max_tilt_deg", 0.5f, 60.0f );
			cfg.scheimpflug.maxSwingDeg = s.requireFloat( "max_swing_deg", 0.5f, 60.0f );
			cfg.scheimpflug.minDeterminant = s.requireDouble( "min_determinant", 1e-12, 1e-2 );
		} );

		r.requireObject( "dolly_zoom", [&]( engine::core::ConfigReader& dz ) {
			cfg.dollyZoom.minFocalLengthMm = dz.requireFloat( "min_focal_length_mm", 8.0f, 600.0f );
			cfg.dollyZoom.maxFocalLengthMm = dz.requireFloat( "max_focal_length_mm", 8.0f, 600.0f );
			if ( dz.ok() && cfg.dollyZoom.minFocalLengthMm > cfg.dollyZoom.maxFocalLengthMm ) {
				dz.fail( engine::core::ConfigErrorCode::RangeViolation, "max_focal_length_mm",
						 "max_focal_length_mm must be >= min_focal_length_mm" );
			}
		} );

		r.requireObject( "exposure_lock", [&]( engine::core::ConfigReader& e ) {
			cfg.exposureLock.opticalTransmission =
				e.requireFloat( "default_optical_transmission", 0.25f, 1.0f );
			cfg.exposureLock.frameRateFps = e.requireFloat( "default_frame_rate_fps", 1.0f, 240.0f );
			cfg.exposureLock.minIso = e.requireFloat( "min_iso", 12.5f, 409600.0f );
			cfg.exposureLock.maxIso = e.requireFloat( "max_iso", 12.5f, 409600.0f );
			cfg.exposureLock.minNdStops = e.requireFloat( "min_nd_stops", 0.0f, 12.0f );
			cfg.exposureLock.maxNdStops = e.requireFloat( "max_nd_stops", 0.0f, 12.0f );
			cfg.exposureLock.minShutterAngleDeg = e.requireFloat( "min_shutter_angle_deg", 0.1f, 360.0f );
			cfg.exposureLock.maxShutterAngleDeg = e.requireFloat( "max_shutter_angle_deg", 0.1f, 360.0f );
			const std::vector<std::string> chain = e.requireStringVector( "priority_chain", 3u, 3u, false );
			if ( e.ok() ) {
				for ( size_t i = 0u; i < 3u; ++i ) {
					bool compOk = false;
					cfg.exposureLock.priorityChain[i] = parseExposureCompensator( chain[i], compOk );
					if ( !compOk ) {
						e.fail( engine::core::ConfigErrorCode::RangeViolation, "priority_chain",
								"unknown exposure compensator '" + chain[i] + "'" );
						break;
					}
				}
			}
			if ( e.ok() && cfg.exposureLock.minIso > cfg.exposureLock.maxIso ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "max_iso",
						"max_iso must be >= min_iso" );
			}
			if ( e.ok() && cfg.exposureLock.minNdStops > cfg.exposureLock.maxNdStops ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "max_nd_stops",
						"max_nd_stops must be >= min_nd_stops" );
			}
			if ( e.ok() && cfg.exposureLock.minShutterAngleDeg > cfg.exposureLock.maxShutterAngleDeg ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "max_shutter_angle_deg",
						"max_shutter_angle_deg must be >= min_shutter_angle_deg" );
			}
		} );

		r.requireObject( "spatial_volumes", [&]( engine::core::ConfigReader& sv ) {
			cfg.spatialVolumes.defaultFeatherMarginCm =
				sv.requireFloat( "default_feather_margin_cm", 0.0f, 10000.0f );
			cfg.spatialVolumes.activationEpsilon = sv.requireFloat( "activation_epsilon", 1e-7f, 0.25f );
			cfg.spatialVolumes.defaultCorridorSamples = sv.requireUintAtLeast( "default_corridor_samples", 4u );
		} );

		r.requireObject( "temporal", [&]( engine::core::ConfigReader& t ) {
			cfg.temporal.defaultBpm = t.requireFloat( "default_bpm", 10.0f, 400.0f );
			cfg.temporal.defaultTimeOfDayHours = t.requireDouble( "default_time_of_day_hours", 0.0, 24.0 );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CameraTrackAutomationConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CameraTrackAutomationConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CameraTrackAutomationConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CameraTrackAutomationConfig>(
			"Camera/TracksAndFollow/CameraTrackAutomation" );
	}
};

// ============================================================================
// Pure Mathematical & Optical Solvers (0 Heap Allocations)
// ============================================================================
namespace detail {

[[nodiscard]] inline float quinticSmoothstep01( float u ) noexcept {
	const float t = std::clamp( u, 0.0f, 1.0f );
	return t * t * t * ( t * ( t * 6.0f - 15.0f ) + 10.0f );
}

[[nodiscard]] inline float sanitizeFinite( float value, float fallback ) noexcept {
	return std::isfinite( value ) ? value : fallback;
}

[[nodiscard]] inline float clampCameraParam( CameraParamId id, float value ) noexcept {
	const CameraParamTraits traits = cameraParamTraits( id );
	return std::clamp( sanitizeFinite( value, traits.defaultValue ), traits.minValue, traits.maxValue );
}

[[nodiscard]] inline float blendCameraParamValue( CameraParamId id, float baseVal, float targetVal,
												  float weight01 ) noexcept {
	const float w = std::clamp( weight01, 0.0f, 1.0f );
	const CameraParamTraits traits = cameraParamTraits( id );
	if ( traits.blendInDiopters ) {
		const float d0 = 1.0f / std::max( baseVal, 0.05f );
		const float d1 = 1.0f / std::max( targetVal, 0.05f );
		return 1.0f / std::max( d0 + ( d1 - d0 ) * w, 1e-5f );
	}
	if ( traits.blendInLogStops ) {
		const float l0 = std::log2( std::max( baseVal, 1e-4f ) );
		const float l1 = std::log2( std::max( targetVal, 1e-4f ) );
		return std::exp2( l0 + ( l1 - l0 ) * w );
	}
	return baseVal + ( targetVal - baseVal ) * w;
}

// Solves 3x3 linear system A * x = b in double precision via partial-pivoted Gaussian elimination.
[[nodiscard]] inline bool solveLinear3x3Double( const double A[3][3], const double b[3], double minDet,
												double outX[3] ) noexcept {
	const double det = A[0][0] * ( A[1][1] * A[2][2] - A[1][2] * A[2][1] ) -
					   A[0][1] * ( A[1][0] * A[2][2] - A[1][2] * A[2][0] ) +
					   A[0][2] * ( A[1][0] * A[2][1] - A[1][1] * A[2][0] );
	if ( !std::isfinite( det ) || std::abs( det ) < std::max( minDet, 1e-15 ) ) {
		return false;
	}

	double m[3][4] = {
		{ A[0][0], A[0][1], A[0][2], b[0] },
		{ A[1][0], A[1][1], A[1][2], b[1] },
		{ A[2][0], A[2][1], A[2][2], b[2] },
	};

	for ( int col = 0; col < 3; ++col ) {
		int pivot = col;
		double bestAbs = std::abs( m[col][col] );
		for ( int row = col + 1; row < 3; ++row ) {
			const double cand = std::abs( m[row][col] );
			if ( cand > bestAbs ) {
				bestAbs = cand;
				pivot = row;
			}
		}
		if ( bestAbs < 1e-15 ) {
			return false;
		}
		if ( pivot != col ) {
			for ( int j = col; j < 4; ++j ) {
				std::swap( m[col][j], m[pivot][j] );
			}
		}
		const double invDiag = 1.0 / m[col][col];
		for ( int row = col + 1; row < 3; ++row ) {
			const double factor = m[row][col] * invDiag;
			for ( int j = col + 1; j < 4; ++j ) {
				m[row][j] -= factor * m[col][j];
			}
		}
	}

	for ( int row = 2; row >= 0; --row ) {
		double rhs = m[row][3];
		for ( int j = row + 1; j < 3; ++j ) {
			rhs -= m[row][j] * outX[j];
		}
		outX[row] = rhs / m[row][row];
		if ( !std::isfinite( outX[row] ) ) {
			return false;
		}
	}
	return true;
}

} // namespace detail

// Focus-breathing FOV model: focalLengthEff = f * (1 + breathCoeff * f_m / d_m).
[[nodiscard]] inline float computeEffectiveFocalWithBreathing( float nominalFocalMm, float focusDistanceM,
															   float focusBreathingCoeff ) noexcept {
	const float f = std::max( nominalFocalMm, 1.0f );
	const float b = std::max( focusBreathingCoeff, 0.0f );
	if ( b <= 1e-7f ) {
		return f;
	}
	const float fM = f * 1e-3f;
	const float dM = std::max( focusDistanceM, fM * 1.05f );
	return f * ( 1.0f + b * ( fM / dM ) );
}

// Inverts focalLengthEff = f * (1 + breathCoeff * f_m / d_m) for nominal focal length f.
[[nodiscard]] inline float solveBreathingCompensatedFocalMm( float desiredEffectiveFocalMm,
															 float focusDistanceM, float focusBreathingCoeff,
															 float minFocalMm = 8.0f,
															 float maxFocalMm = 600.0f ) noexcept {
	const float e = std::max( desiredEffectiveFocalMm, 1.0f );
	const float b = std::max( focusBreathingCoeff, 0.0f );
	if ( b <= 1e-7f ) {
		return std::clamp( e, minFocalMm, maxFocalMm );
	}
	const double dM = std::max( static_cast<double>( focusDistanceM ), 0.05 );
	const double k = ( static_cast<double>( b ) * 1e-3 ) / dM;
	const double disc = 1.0 + 4.0 * k * static_cast<double>( e );
	const double f = ( 2.0 * static_cast<double>( e ) ) / ( 1.0 + std::sqrt( std::max( disc, 1.0 ) ) );
	return std::clamp( static_cast<float>( f ), minFocalMm, maxFocalMm );
}

// Analytical Dual-Subject Split-Focus / Hyperfocal Solver:
//   d_opt = 2 * d_near * d_far / (d_near + d_far)
//   N_req = (f^2 / (c_max * (s_o - f))) * ((s_o / 2) * (1/z_near - 1/z_far))
// Guarantees |CoC(d_near)| == |CoC(d_far)| <= c_max when within lens aperture bounds.
[[nodiscard]] inline DualSubjectSplitResult
solveDualSubjectSplitFocus( float nearDistM, float farDistM, float focalLengthMm, float permissibleCocMm,
							float minFStop = 0.7f, float maxFStop = 64.0f ) noexcept {
	DualSubjectSplitResult res{};
	const double fMm = std::max( static_cast<double>( detail::sanitizeFinite( focalLengthMm, 50.0f ) ), 1.0 );
	const double cMax =
		std::max( static_cast<double>( detail::sanitizeFinite( permissibleCocMm, 0.029f ) ), 1e-5 );
	const double loF = std::clamp( static_cast<double>( detail::sanitizeFinite( minFStop, 0.7f ) ), 0.5, 64.0 );
	const double hiF =
		std::clamp( static_cast<double>( detail::sanitizeFinite( maxFStop, 64.0f ) ), loF, 128.0 );
	const double minDistM = std::max( 0.05, ( fMm * 1.02 ) * 1e-3 );

	const double safeNearIn = std::isnan( nearDistM )
								  ? std::max( 3.5, minDistM )
								  : ( std::isinf( nearDistM ) ? ( nearDistM > 0.0f ? 10000.0 : minDistM )
															  : static_cast<double>( nearDistM ) );
	const double safeFarIn =
		std::isnan( farDistM )
			? std::max( 3.5, minDistM )
			: ( std::isinf( farDistM )
					? ( farDistM > 0.0f ? std::numeric_limits<double>::infinity() : minDistM )
					: static_cast<double>( farDistM ) );

	const double dNear = std::clamp( std::min( safeNearIn, safeFarIn ), minDistM, 10000.0 );
	const double dFar = std::max( std::max( safeNearIn, safeFarIn ), dNear );

	const double invNear = 1.0 / dNear;
	const double invFar = std::isfinite( dFar ) ? ( 1.0 / dFar ) : 0.0;
	const double invOpt = 0.5 * ( invNear + invFar );
	const double dOpt = std::max( 1.0 / std::max( invOpt, 1e-6 ), minDistM );

	const double soMm = std::max( dOpt * 1000.0, fMm * 1.02 );
	const double optFocusM = std::max( dOpt, soMm * 1e-3 );
	const double zNearMm = dNear * 1000.0;
	const double zFarMm = dFar * 1000.0;
	const double deltaInvMm =
		0.5 * ( ( 1.0 / zNearMm ) - ( std::isfinite( zFarMm ) ? ( 1.0 / zFarMm ) : 0.0 ) );

	double nReq = 0.0;
	if ( deltaInvMm > 1e-12 ) {
		nReq = ( fMm * fMm * soMm * deltaInvMm ) / ( cMax * ( soMm - fMm ) );
	}
	// Tiny upward rounding safety factor (1e-5) guarantees float32 CoC <= cMax.
	const double nRequiredSafe = std::max( nReq * ( 1.0 + 1e-5 ), loF );
	res.withinLensApertureLimits = ( nRequiredSafe <= hiF );
	const double nClamped = std::clamp( nRequiredSafe, loF, hiF );

	res.optimalFocusDistanceM = static_cast<float>( optFocusM );
	res.requiredApertureFStop = static_cast<float>( nClamped );

	const double pupilMm = fMm / nClamped;
	const double magTerm = fMm / ( soMm - fMm );
	res.nearCocMm = static_cast<float>( pupilMm * magTerm * ( ( zNearMm - soMm ) / zNearMm ) );
	res.farCocMm = std::isfinite( zFarMm )
					   ? static_cast<float>( pupilMm * magTerm * ( ( zFarMm - soMm ) / zFarMm ) )
					   : static_cast<float>( pupilMm * magTerm );
	return res;
}

// Analytical Auto 3D Scheimpflug Plane-of-Focus Solver:
// Solves kx * x_i + ky * y_i + kz * z_i = 1 in double precision for 3 camera-space points (+X right, +Y up, +Z
// forward, metres) and validates exact signed CoC against cinema_frontier::ScheimpflugFocusPlane.
[[nodiscard]] inline AutoScheimpflugResult
solveAutoScheimpflugThreePoints( simd_float3 p0CamM, simd_float3 p1CamM, simd_float3 p2CamM,
								 float focalLengthMm, float apertureFStop, float sensorWidthMm = 36.0f,
								 float sensorHeightMm = 24.0f, float maxTiltDeg = 25.0f,
								 float maxSwingDeg = 25.0f, double minDeterminant = 1e-7 ) noexcept {
	AutoScheimpflugResult out{};
	if ( p0CamM.z <= 0.02f || p1CamM.z <= 0.02f || p2CamM.z <= 0.02f ) {
		return out;
	}
	const double A[3][3] = {
		{ static_cast<double>( p0CamM.x ), static_cast<double>( p0CamM.y ), static_cast<double>( p0CamM.z ) },
		{ static_cast<double>( p1CamM.x ), static_cast<double>( p1CamM.y ), static_cast<double>( p1CamM.z ) },
		{ static_cast<double>( p2CamM.x ), static_cast<double>( p2CamM.y ), static_cast<double>( p2CamM.z ) },
	};
	const double b[3] = { 1.0, 1.0, 1.0 };
	double k[3] = { 0.0, 0.0, 0.0 };
	if ( !detail::solveLinear3x3Double( A, b, minDeterminant, k ) ) {
		return out;
	}
	if ( k[2] <= 1e-5 ) {
		return out;
	}

	const double fM = std::max( static_cast<double>( focalLengthMm ) * 1e-3, 1e-4 );
	const double swingDeg = std::atan( k[0] * fM ) * ( 180.0 / kAutoPi );
	const double tiltDeg = std::atan( k[1] * fM ) * ( 180.0 / kAutoPi );
	const double focusDistM = 1.0 / k[2];

	if ( !std::isfinite( swingDeg ) || !std::isfinite( tiltDeg ) || !std::isfinite( focusDistM ) ) {
		return out;
	}

	const float clampedTilt = std::clamp( static_cast<float>( tiltDeg ), -maxTiltDeg, maxTiltDeg );
	const float clampedSwing = std::clamp( static_cast<float>( swingDeg ), -maxSwingDeg, maxSwingDeg );
	const float clampedFocus = std::clamp( static_cast<float>( focusDistM ), 0.05f, 10000.0f );

	engine::camera::cinema_frontier::ScheimpflugFocusPlane plane{};
	plane.focusDistanceM = clampedFocus;
	plane.focalLengthMm = std::max( focalLengthMm, 1.0f );
	plane.apertureFStop = std::max( apertureFStop, 0.5f );
	plane.sensorWidthMm = std::max( sensorWidthMm, 4.0f );
	plane.sensorHeightMm = std::max( sensorHeightMm, 3.0f );
	plane.tiltDeg = clampedTilt;
	plane.swingDeg = clampedSwing;

	const float c0 = std::abs( plane.signedCocMmForCameraPoint( p0CamM ) );
	const float c1 = std::abs( plane.signedCocMmForCameraPoint( p1CamM ) );
	const float c2 = std::abs( plane.signedCocMmForCameraPoint( p2CamM ) );

	out.valid = true;
	out.focusDistanceM = clampedFocus;
	out.tiltDeg = clampedTilt;
	out.swingDeg = clampedSwing;
	out.maxPointAbsCocMm = std::max( c0, std::max( c1, c2 ) );
	out.planeCoefficients =
		simd_make_float3( static_cast<float>( k[0] ), static_cast<float>( k[1] ), static_cast<float>( k[2] ) );
	return out;
}

// Dolly-Zoom (Vertigo) Automatic Focal Length Solver.
[[nodiscard]] inline float solveDollyZoomFocalLengthMm( const DollyZoomDesc& cfg, float subjectDistanceM,
														float focusDistanceM,
														float focusBreathingCoeff = 0.0f ) noexcept {
	const float desiredEffMm =
		std::max( cfg.lockedTanHalfFovScale, 0.01f ) * std::max( subjectDistanceM, 0.05f );
	if ( cfg.compensateFocusBreathing && focusBreathingCoeff > 1e-7f ) {
		return solveBreathingCompensatedFocalMm( desiredEffMm, focusDistanceM, focusBreathingCoeff,
												 cfg.minFocalLengthMm, cfg.maxFocalLengthMm );
	}
	return std::clamp( desiredEffMm, cfg.minFocalLengthMm, cfg.maxFocalLengthMm );
}

// Exact ISO 2720 EV100 photometry matching PhysicalLensState::computeEv100.
[[nodiscard]] inline float computeRigEv100( float apertureFStop, float opticalTransmission,
											float shutterAngleDeg, float frameRateFps, float isoSensitivity,
											float variableNdStops, float exposureBiasEv ) noexcept {
	const float tau = std::clamp( opticalTransmission, 0.1f, 1.0f );
	const float tNum = std::max( apertureFStop, 0.5f ) / std::sqrt( tau );
	const float angle = std::clamp( shutterAngleDeg, kMinRotaryShutterDeg, 360.0f );
	const float tSec = std::max( ( angle / 360.0f ) / std::max( frameRateFps, 1.0f ), 1e-6f );
	const float sIso = std::max( isoSensitivity, 12.5f );
	const float ndStops = std::max( variableNdStops, 0.0f );
	return std::log2( ( tNum * tNum ) / tSec ) - std::log2( sIso / 100.0f ) + ndStops - exposureBiasEv;
}

// EV-Locked Constant-Exposure Coupling along configurable compensator priority chain.
inline void applyExposureLockCoupling( const ExposureLockDesc& lockCfg, float apertureFStop,
									   float exposureBiasEv, float& ioIso, float& ioNdStops,
									   float& ioShutterAngleDeg, float& outEv100,
									   float& outResidualStops ) noexcept {
	const float tau = std::clamp( lockCfg.opticalTransmission, 0.1f, 1.0f );
	const float fps = std::max( lockCfg.frameRateFps, 1.0f );
	float curEv =
		computeRigEv100( apertureFStop, tau, ioShutterAngleDeg, fps, ioIso, ioNdStops, exposureBiasEv );
	double deltaEv = static_cast<double>( curEv ) - static_cast<double>( lockCfg.targetEv100 );

	for ( const ExposureCompensatorTarget target : lockCfg.priorityChain ) {
		if ( std::abs( deltaEv ) <= 1e-7 ) {
			break;
		}
		switch ( target ) {
			case ExposureCompensatorTarget::None:
				break;
			case ExposureCompensatorTarget::IsoSensitivity: {
				const double prevIso = std::max( static_cast<double>( ioIso ), 12.5 );
				const double desiredIso = prevIso * std::exp2( deltaEv );
				const double clampedIso = std::clamp( desiredIso, static_cast<double>( lockCfg.minIso ),
													  static_cast<double>( lockCfg.maxIso ) );
				const double absorbed = std::log2( clampedIso / prevIso );
				ioIso = static_cast<float>( clampedIso );
				deltaEv -= absorbed;
				break;
			}
			case ExposureCompensatorTarget::VariableNdStops: {
				const double prevNd = std::max( static_cast<double>( ioNdStops ), 0.0 );
				const double desiredNd = prevNd - deltaEv;
				const double clampedNd = std::clamp( desiredNd, static_cast<double>( lockCfg.minNdStops ),
													 static_cast<double>( lockCfg.maxNdStops ) );
				const double absorbed = prevNd - clampedNd;
				ioNdStops = static_cast<float>( clampedNd );
				deltaEv -= absorbed;
				break;
			}
			case ExposureCompensatorTarget::ShutterAngleDeg: {
				const double prevAngle = std::max( static_cast<double>( ioShutterAngleDeg ),
												   static_cast<double>( kMinRotaryShutterDeg ) );
				const double desiredAngle = prevAngle * std::exp2( deltaEv );
				const double clampedAngle =
					std::clamp( desiredAngle, static_cast<double>( lockCfg.minShutterAngleDeg ),
								static_cast<double>( lockCfg.maxShutterAngleDeg ) );
				const double absorbed = std::log2( clampedAngle / prevAngle );
				ioShutterAngleDeg = static_cast<float>( clampedAngle );
				deltaEv -= absorbed;
				break;
			}
		}
	}

	outEv100 = computeRigEv100( apertureFStop, tau, ioShutterAngleDeg, fps, ioIso, ioNdStops, exposureBiasEv );
	outResidualStops = outEv100 - lockCfg.targetEv100;
}

[[nodiscard]] inline float evaluateAdsrEnvelopeValue( float localAgeSec, float attackSec, float decaySec,
													  float sustainLevel, float holdSec,
													  float releaseSec ) noexcept {
	if ( localAgeSec < 0.0f ) {
		return 0.0f;
	}
	const float a = std::max( attackSec, 0.0f );
	const float d = std::max( decaySec, 0.0f );
	const float h = std::max( holdSec, 0.0f );
	const float rel = std::max( releaseSec, 0.0f );
	const float s = std::clamp( sustainLevel, 0.0f, 1.0f );

	if ( a > 1e-5f && localAgeSec < a ) {
		return localAgeSec / a;
	}
	const float afterA = localAgeSec - a;
	if ( d > 1e-5f && afterA < d ) {
		return 1.0f + ( s - 1.0f ) * ( afterA / d );
	}
	const float afterD = afterA - d;
	if ( afterD < h ) {
		return s;
	}
	const float afterH = afterD - h;
	if ( rel > 1e-5f && afterH < rel ) {
		return s * ( 1.0f - afterH / rel );
	}
	return 0.0f;
}

[[nodiscard]] inline float evaluateEffectTransferCurve( EffectTransferCurve curve, float rawValue,
														float inputMin, float inputMax, float outputMin,
														float outputMax, float exponent, float kneeThreshold,
														float kneeWidth ) noexcept {
	const float span = std::max( inputMax - inputMin, 1e-6f );
	const float n = std::clamp( ( rawValue - inputMin ) / span, 0.0f, 1.0f );
	float y = n;
	switch ( curve ) {
		case EffectTransferCurve::Linear:
			y = n;
			break;
		case EffectTransferCurve::Smoothstep:
			y = n * n * ( 3.0f - 2.0f * n );
			break;
		case EffectTransferCurve::Power:
			y = std::pow( n, std::max( exponent, 1e-3f ) );
			break;
		case EffectTransferCurve::Log:
			y = std::log2( 1.0f + n * 15.0f ) * 0.25f;
			break;
		case EffectTransferCurve::ThresholdKnee: {
			const float thresh = std::clamp( kneeThreshold, 0.0f, 0.99f );
			const float halfK = 0.5f * std::clamp( kneeWidth, 0.0f, 1.0f );
			const float activeSpan = std::max( 1.0f - thresh, 1e-4f );
			if ( halfK <= 1e-5f ) {
				y = ( n <= thresh ) ? 0.0f : ( ( n - thresh ) / activeSpan );
			} else if ( n <= thresh - halfK ) {
				y = 0.0f;
			} else if ( n < thresh + halfK ) {
				const float u = ( n - ( thresh - halfK ) ) / ( 2.0f * halfK );
				y = ( halfK * u * u ) / activeSpan;
			} else {
				y = ( n - thresh ) / activeSpan;
			}
			y = std::clamp( y, 0.0f, 1.0f );
			break;
		}
	}
	return outputMin + ( outputMax - outputMin ) * y;
}

// Signed distance from spatial automation volume core (<= 0 inside core, > 0 outside).
[[nodiscard]] inline float evaluateSpatialVolumeSignedDistanceCm( const SpatialAutomationVolumeDesc& vol,
																  simd_float3 probePosCm ) noexcept {
	switch ( vol.shape ) {
		case AutomationVolumeShape::Sphere:
			return simd_length( probePosCm - vol.centerCm ) - std::max( vol.radiusCm, 1.0f );
		case AutomationVolumeShape::Box: {
			const simd_quatf normRot = ( simd_length_squared( vol.rotation.vector ) > 1e-8f )
										   ? simd_normalize( vol.rotation )
										   : simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
			const simd_quatf invRot = simd_inverse( normRot );
			const simd_float3 local = simd_act( invRot, probePosCm - vol.centerCm );
			const simd_float3 halfExt = simd_max( vol.halfExtentsOrEndCm, simd_float3{ 1.0f, 1.0f, 1.0f } );
			const simd_float3 q = simd_abs( local ) - halfExt;
			const float outside = simd_length( simd_max( q, simd_float3{ 0.0f, 0.0f, 0.0f } ) );
			const float inside = std::min( std::max( q.x, std::max( q.y, q.z ) ), 0.0f );
			return outside + inside;
		}
		case AutomationVolumeShape::Capsule: {
			const simd_float3 a = vol.centerCm;
			const simd_float3 b = vol.halfExtentsOrEndCm;
			const simd_float3 ab = b - a;
			const float abLenSq = simd_length_squared( ab );
			const float t =
				( abLenSq > 1e-8f ) ? std::clamp( simd_dot( probePosCm - a, ab ) / abLenSq, 0.0f, 1.0f ) : 0.0f;
			const simd_float3 closest = a + ab * t;
			return simd_length( probePosCm - closest ) - std::max( vol.radiusCm, 1.0f );
		}
		case AutomationVolumeShape::SplineCorridor: {
			const auto* track = static_cast<const CameraSplineTrack*>( vol.corridorTrackOpaque );
			if ( track == nullptr || track->knotCount() == 0u ) {
				return std::numeric_limits<float>::max();
			}
			float distCm = 0.0f;
			(void)track->projectPointGlobalArcCm( probePosCm, std::max( vol.corridorSamples, 4u ), 8u,
												  &distCm );
			return distCm - std::max( vol.radiusCm, 1.0f );
		}
		case AutomationVolumeShape::AltitudeBand: {
			const float lo = std::min( vol.minAltitudeCm, vol.maxAltitudeCm );
			const float hi = std::max( vol.minAltitudeCm, vol.maxAltitudeCm );
			if ( probePosCm.z < lo ) {
				return lo - probePosCm.z;
			}
			if ( probePosCm.z > hi ) {
				return probePosCm.z - hi;
			}
			return -std::min( probePosCm.z - lo, hi - probePosCm.z );
		}
	}
	return std::numeric_limits<float>::max();
}

[[nodiscard]] inline float evaluateSpatialVolumeWeight( const SpatialAutomationVolumeDesc& vol,
														simd_float3 cameraPosCm,
														simd_float3 subjectPosCm ) noexcept {
	if ( !vol.enabled ) {
		return 0.0f;
	}
	auto weightFromSdf = [&]( float sdfCm ) noexcept -> float {
		if ( sdfCm <= 0.0f ) {
			return 1.0f;
		}
		if ( vol.featherMarginCm <= 1e-5f || sdfCm >= vol.featherMarginCm ) {
			return 0.0f;
		}
		return detail::quinticSmoothstep01( 1.0f - ( sdfCm / vol.featherMarginCm ) );
	};

	switch ( vol.probeSource ) {
		case VolumeProbeSource::CameraPosition:
			return weightFromSdf( evaluateSpatialVolumeSignedDistanceCm( vol, cameraPosCm ) );
		case VolumeProbeSource::SubjectPosition:
			return weightFromSdf( evaluateSpatialVolumeSignedDistanceCm( vol, subjectPosCm ) );
		case VolumeProbeSource::MaxOfCameraOrSubject: {
			const float wCam = weightFromSdf( evaluateSpatialVolumeSignedDistanceCm( vol, cameraPosCm ) );
			const float wSub = weightFromSdf( evaluateSpatialVolumeSignedDistanceCm( vol, subjectPosCm ) );
			return std::max( wCam, wSub );
		}
	}
	return 0.0f;
}

// Type-safe volume factory helpers.
[[nodiscard]] inline SpatialAutomationVolumeDesc
makeSphereAutomationVolume( uint32_t volumeId, int32_t priority, simd_float3 centerCm, float radiusCm,
							float featherMarginCm,
							VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition ) noexcept {
	SpatialAutomationVolumeDesc v{};
	v.volumeId = volumeId;
	v.priority = priority;
	v.shape = AutomationVolumeShape::Sphere;
	v.probeSource = probeSource;
	v.centerCm = centerCm;
	v.radiusCm = std::max( radiusCm, 1.0f );
	v.featherMarginCm = std::max( featherMarginCm, 0.0f );
	return v;
}

[[nodiscard]] inline SpatialAutomationVolumeDesc
makeBoxAutomationVolume( uint32_t volumeId, int32_t priority, simd_float3 centerCm, simd_float3 halfExtentsCm,
						 float featherMarginCm, simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ),
						 VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition ) noexcept {
	SpatialAutomationVolumeDesc v{};
	v.volumeId = volumeId;
	v.priority = priority;
	v.shape = AutomationVolumeShape::Box;
	v.probeSource = probeSource;
	v.centerCm = centerCm;
	v.halfExtentsOrEndCm = simd_max( halfExtentsCm, simd_float3{ 1.0f, 1.0f, 1.0f } );
	v.rotation = simd_normalize( rotation );
	v.featherMarginCm = std::max( featherMarginCm, 0.0f );
	return v;
}

[[nodiscard]] inline SpatialAutomationVolumeDesc
makeCapsuleAutomationVolume( uint32_t volumeId, int32_t priority, simd_float3 pointACm, simd_float3 pointBCm,
							 float radiusCm, float featherMarginCm,
							 VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition ) noexcept {
	SpatialAutomationVolumeDesc v{};
	v.volumeId = volumeId;
	v.priority = priority;
	v.shape = AutomationVolumeShape::Capsule;
	v.probeSource = probeSource;
	v.centerCm = pointACm;
	v.halfExtentsOrEndCm = pointBCm;
	v.radiusCm = std::max( radiusCm, 1.0f );
	v.featherMarginCm = std::max( featherMarginCm, 0.0f );
	return v;
}

[[nodiscard]] inline SpatialAutomationVolumeDesc makeSplineCorridorAutomationVolume(
	uint32_t volumeId, int32_t priority, const CameraSplineTrack* track, float radiusCm, float featherMarginCm,
	uint32_t corridorSamples = 24u,
	VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition ) noexcept {
	SpatialAutomationVolumeDesc v{};
	v.volumeId = volumeId;
	v.priority = priority;
	v.shape = AutomationVolumeShape::SplineCorridor;
	v.probeSource = probeSource;
	v.corridorTrackOpaque = static_cast<const void*>( track );
	v.radiusCm = std::max( radiusCm, 1.0f );
	v.featherMarginCm = std::max( featherMarginCm, 0.0f );
	v.corridorSamples = std::max( corridorSamples, 4u );
	return v;
}

[[nodiscard]] inline SpatialAutomationVolumeDesc
makeAltitudeBandAutomationVolume( uint32_t volumeId, int32_t priority, float minAltitudeCm, float maxAltitudeCm,
								  float featherMarginCm,
								  VolumeProbeSource probeSource = VolumeProbeSource::CameraPosition ) noexcept {
	SpatialAutomationVolumeDesc v{};
	v.volumeId = volumeId;
	v.priority = priority;
	v.shape = AutomationVolumeShape::AltitudeBand;
	v.probeSource = probeSource;
	v.minAltitudeCm = std::min( minAltitudeCm, maxAltitudeCm );
	v.maxAltitudeCm = std::max( minAltitudeCm, maxAltitudeCm );
	v.featherMarginCm = std::max( featherMarginCm, 0.0f );
	return v;
}

// Interoperability bridges to PhysicalLensState, CameraPose, and ScheimpflugFocusPlane.
inline void applyAutomationStateToPhysicalLens( const AutomatedCameraRigState& state, PhysicalLensState& lens,
												float& outNdOpticalDensity ) noexcept {
	lens.focalLengthMm = std::clamp( state.focalLengthMm, kLensMinFocalMm, kLensMaxFocalMm );
	lens.targetFocalMm = lens.focalLengthMm;
	lens.focusDistanceM = std::max( state.focusDistanceM, 0.05f );
	lens.apertureFStop = std::clamp( state.apertureFStop, 0.7f, 64.0f );
	lens.shutterAngleDeg = std::clamp( state.shutterAngleDeg, kMinRotaryShutterDeg, 360.0f );
	lens.iso = std::clamp( state.isoSensitivity, 12.5f, 409600.0f );
	lens.exposureBiasEv = state.exposureBiasEv;
	lens.anamorphicSqueeze = std::clamp( state.anamorphicSqueeze, 1.0f, 2.5f );
	lens.lensShiftNdcX = state.subjectScreenOffsetX;
	lens.lensShiftNdcY = state.subjectScreenOffsetY;
	outNdOpticalDensity = std::max( state.variableNdStops, 0.0f ) * kNdDensityPerStop;
}

inline void applyAutomationStateToCameraPose( const AutomatedCameraRigState& state,
											  CameraPose& pose ) noexcept {
	pose.lens.focalLengthMm = std::clamp( state.effectiveFocalLengthMm, kLensMinFocalMm, kLensMaxFocalMm );
	pose.lens.apertureFStop = std::clamp( state.apertureFStop, 0.7f, 64.0f );
	pose.lens.focusDistanceCm = std::max( state.focusDistanceM * 100.0f, 5.0f );
	if ( std::abs( state.dutchRollDeg ) > 1e-5f ) {
		const simd_quatf rollQ =
			simd_quaternion( state.dutchRollDeg * kAutoDegToRad, simd_float3{ 0.0f, 0.0f, 1.0f } );
		pose.rotation = simd_normalize( simd_mul( pose.rotation, rollQ ) );
	}
}

[[nodiscard]] inline engine::camera::cinema_frontier::ScheimpflugFocusPlane
toScheimpflugFocusPlane( const AutomatedCameraRigState& state, float sensorWidthMm = 36.0f,
						 float sensorHeightMm = 24.0f ) noexcept {
	engine::camera::cinema_frontier::ScheimpflugFocusPlane p{};
	p.focusDistanceM = std::max( state.focusDistanceM, 0.05f );
	p.focalLengthMm = std::max( state.focalLengthMm, 1.0f );
	p.apertureFStop = std::max( state.apertureFStop, 0.5f );
	p.sensorWidthMm = std::max( sensorWidthMm, 4.0f );
	p.sensorHeightMm = std::max( sensorHeightMm, 3.0f );
	p.tiltDeg = state.scheimpflugTiltDeg;
	p.swingDeg = state.scheimpflugSwingDeg;
	return p;
}

// ============================================================================
// Preston / Cmotion Physical Focus-Servo Dynamics (0 Heap Allocations)
// ============================================================================
class PrestonFocusServo {
public:
	PrestonFocusServo() = default;
	explicit PrestonFocusServo( const FocusServoDynamicsDesc& desc ) noexcept : desc_( desc ) {
		resetToDistanceM( 3.5f );
	}

	void configure( const FocusServoDynamicsDesc& desc ) noexcept { desc_ = desc; }
	[[nodiscard]] const FocusServoDynamicsDesc& desc() const noexcept { return desc_; }

	[[nodiscard]] float distanceMToBarrelDeg( float distM ) const noexcept {
		const float invD = 1.0f / std::max( distM, 0.05f );
		const float spanD = std::max( desc_.barrelMaxDiopter - desc_.barrelMinDiopter, 1e-4f );
		const float frac = std::clamp( ( invD - desc_.barrelMinDiopter ) / spanD, 0.0f, 1.0f );
		return frac * std::max( desc_.barrelTotalSweepDeg, 1.0f );
	}

	[[nodiscard]] float barrelDegToDistanceM( float angleDeg ) const noexcept {
		const float sweep = std::max( desc_.barrelTotalSweepDeg, 1.0f );
		const float frac = std::clamp( angleDeg / sweep, 0.0f, 1.0f );
		const float spanD = std::max( desc_.barrelMaxDiopter - desc_.barrelMinDiopter, 1e-4f );
		const float diopter = desc_.barrelMinDiopter + frac * spanD;
		return 1.0f / std::max( diopter, 1e-4f );
	}

	void resetToDistanceM( float distM ) noexcept {
		const float clamped = std::clamp( distM, 0.05f, 10000.0f );
		const float angle = distanceMToBarrelDeg( clamped );
		motorAngleDeg_ = angle;
		barrelAngleDeg_ = angle;
		motorVelDegPerSec_ = 0.0f;
		currentDistanceM_ = clamped;
	}

	// Advances motor with strict velocity & acceleration clamps and mechanical gear backlash deadband.
	[[nodiscard]] float stepToTargetDistanceM( float targetDistM, float dtSec ) noexcept {
		const float clampedTargetM =
			std::clamp( detail::sanitizeFinite( targetDistM, currentDistanceM_ ), 0.05f, 10000.0f );
		if ( !desc_.enableServoDynamics ) {
			resetToDistanceM( clampedTargetM );
			return currentDistanceM_;
		}
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return currentDistanceM_;
		}

		const float targetAngle = distanceMToBarrelDeg( clampedTargetM );
		const double maxVel = std::max( static_cast<double>( desc_.maxGearVelocityDegPerSec ), 1.0 );
		const double maxAcc = std::max( static_cast<double>( desc_.maxGearAccelDegPerSec2 ), 1.0 );
		const double dt = static_cast<double>( dtSec );
		const double prevMotor = static_cast<double>( motorAngleDeg_ );
		const double prevVel = static_cast<double>( motorVelDegPerSec_ );
		const double target = static_cast<double>( targetAngle );

		const double err = target - prevMotor;
		const double maxDv = maxAcc * dt;
		double desiredVel = 0.0;
		if ( std::abs( err ) > 1e-7 ) {
			// Exact discrete-time trapezoidal deadbeat braking speed so nextVel reaches 0 at target
			// without overshoot or out-of-band velocity snapping.
			const double dir = ( err > 0.0 ) ? 1.0 : -1.0;
			const double dist = std::abs( err );
			const double vAlong = dir * prevVel;
			const double distBudget = dist - 0.5 * vAlong * dt;
			double vTargetAlong = 0.0;
			if ( distBudget > 0.0 ) {
				const double stepUnit = std::max( maxDv * dt, 1e-18 );
				const double u = distBudget / stepUnit;
				const double m = std::floor( 0.5 * ( -1.0 + std::sqrt( 1.0 + 8.0 * u ) ) );
				vTargetAlong = ( ( u + 0.5 * m * ( m + 1.0 ) ) / ( m + 1.0 ) ) * maxDv;
				vTargetAlong = std::min( vTargetAlong, maxVel );
			}
			desiredVel = dir * vTargetAlong;
		}

		const double dv = std::clamp( desiredVel - prevVel, -maxDv, maxDv );
		double nextVel = std::clamp( prevVel + dv, -maxVel, maxVel );
		double nextMotor = prevMotor + 0.5 * ( prevVel + nextVel ) * dt;

		if ( std::abs( target - nextMotor ) <= 1e-5 && std::abs( prevVel ) <= maxDv &&
			 std::abs( nextVel ) <= 1e-4 ) {
			nextMotor = target;
			nextVel = 0.0;
		}

		motorAngleDeg_ =
			std::clamp( static_cast<float>( nextMotor ), 0.0f, std::max( desc_.barrelTotalSweepDeg, 1.0f ) );
		motorVelDegPerSec_ = static_cast<float>( nextVel );

		const float halfLash = 0.5f * std::max( desc_.gearBacklashDeg, 0.0f );
		if ( halfLash <= 1e-6f ) {
			barrelAngleDeg_ = motorAngleDeg_;
		} else if ( motorAngleDeg_ > barrelAngleDeg_ + halfLash ) {
			barrelAngleDeg_ = motorAngleDeg_ - halfLash;
		} else if ( motorAngleDeg_ < barrelAngleDeg_ - halfLash ) {
			barrelAngleDeg_ = motorAngleDeg_ + halfLash;
		}

		currentDistanceM_ = barrelDegToDistanceM( barrelAngleDeg_ );
		return currentDistanceM_;
	}

	[[nodiscard]] float motorAngleDeg() const noexcept { return motorAngleDeg_; }
	[[nodiscard]] float barrelAngleDeg() const noexcept { return barrelAngleDeg_; }
	[[nodiscard]] float gearVelocityDegPerSec() const noexcept { return motorVelDegPerSec_; }
	[[nodiscard]] float currentFocusDistanceM() const noexcept { return currentDistanceM_; }

private:
	FocusServoDynamicsDesc desc_{};
	float motorAngleDeg_ = 0.0f;
	float barrelAngleDeg_ = 0.0f;
	float motorVelDegPerSec_ = 0.0f;
	float currentDistanceM_ = 3.5f;
};

// ============================================================================
// Multi-Driver Programmable Parameter Automation Lane
// ============================================================================
struct AutomationLaneDesc {
	uint32_t laneId = 0u;
	CameraParamId param = CameraParamId::FocalLengthMm;
	AutomationDriverDomain driverDomain = AutomationDriverDomain::TrackArcLengthCm;
	AutomationBlendMode blendMode = AutomationBlendMode::Override;
	CurveExtrapolationMode extrapolation = CurveExtrapolationMode::Clamp;
	int32_t priority = 0;
	float weight = 1.0f;
	bool enabled = true;
	uint32_t boundSourceId = 0u; // volumeId, trigger ruleId, or custom effect slot
	CameraEffectChannel boundEffectChannel = CameraEffectChannel::BlastOverpressurePa;
	simd_float3 landmarkPosCm{ 0.0f, 0.0f, 0.0f };
	LaneModulatorDesc modulator{};
};

class AutomationCurveLane {
public:
	AutomationLaneDesc desc{};
	std::vector<AutomationKeyframe> keyframes{};

	// Runtime crossfade & spring state (never allocates on hot path).
	float activeWeight = 1.0f;
	float targetWeight = 1.0f;
	float weightFadeRatePerSec = 0.0f;
	float springValue = 0.0f;
	float springVelocity = 0.0f;
	bool springInitialized = false;

	void resetRuntimeState() noexcept {
		activeWeight = std::clamp( desc.weight, 0.0f, 1.0f );
		targetWeight = activeWeight;
		weightFadeRatePerSec = 0.0f;
		springValue = 0.0f;
		springVelocity = 0.0f;
		springInitialized = false;
	}

	[[nodiscard]] double mapDomain( double rawDomain ) const noexcept {
		if ( keyframes.size() < 2u ) {
			return rawDomain;
		}
		const double dMin = keyframes.front().domain;
		const double dMax = keyframes.back().domain;
		const double span = dMax - dMin;
		if ( span <= 1e-12 ) {
			return dMin;
		}
		switch ( desc.extrapolation ) {
			case CurveExtrapolationMode::Clamp:
				return std::clamp( rawDomain, dMin, dMax );
			case CurveExtrapolationMode::Loop: {
				double w = std::fmod( rawDomain - dMin, span );
				if ( w < 0.0 ) {
					w += span;
				}
				return dMin + w;
			}
			case CurveExtrapolationMode::PingPong: {
				const double twoSpan = 2.0 * span;
				double w = std::fmod( rawDomain - dMin, twoSpan );
				if ( w < 0.0 ) {
					w += twoSpan;
				}
				if ( w > span ) {
					w = twoSpan - w;
				}
				return dMin + w;
			}
		}
		return std::clamp( rawDomain, dMin, dMax );
	}

	// Zero-allocation O(log K) curve evaluation supporting all 6 interpolation modes.
	[[nodiscard]] float evaluateCurve( double rawDomain ) const noexcept {
		if ( keyframes.empty() ) {
			return cameraParamTraits( desc.param ).defaultValue;
		}
		if ( keyframes.size() == 1u ) {
			return keyframes.front().value;
		}
		const double x = mapDomain( rawDomain );
		if ( x <= keyframes.front().domain ) {
			return keyframes.front().value;
		}
		if ( x >= keyframes.back().domain ) {
			return keyframes.back().value;
		}

		const auto it =
			std::upper_bound( keyframes.begin(), keyframes.end(), x,
							  []( double val, const AutomationKeyframe& k ) { return val < k.domain; } );
		size_t hi = static_cast<size_t>( std::distance( keyframes.begin(), it ) );
		hi = std::clamp<size_t>( hi, 1u, keyframes.size() - 1u );
		const size_t lo = hi - 1u;

		const AutomationKeyframe& k0 = keyframes[lo];
		const AutomationKeyframe& k1 = keyframes[hi];
		const double dx = std::max( k1.domain - k0.domain, 1e-12 );
		const float u = std::clamp( static_cast<float>( ( x - k0.domain ) / dx ), 0.0f, 1.0f );

		switch ( k0.interp ) {
			case CurveInterpMode::Step:
				return k0.value;
			case CurveInterpMode::Linear:
				return k0.value + ( k1.value - k0.value ) * u;
			case CurveInterpMode::CubicHermite: {
				const float u2 = u * u;
				const float u3 = u2 * u;
				const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
				const float h10 = u3 - 2.0f * u2 + u;
				const float h01 = -2.0f * u3 + 3.0f * u2;
				const float h11 = u3 - u2;
				const float m0 = k0.outTangent * static_cast<float>( dx );
				const float m1 = k1.inTangent * static_cast<float>( dx );
				return h00 * k0.value + h10 * m0 + h01 * k1.value + h11 * m1;
			}
			case CurveInterpMode::CatmullRom: {
				const double secant = static_cast<double>( k1.value - k0.value ) / dx;
				double slope0 = secant;
				if ( lo > 0u ) {
					const AutomationKeyframe& kp = keyframes[lo - 1u];
					const double span0 = std::max( k1.domain - kp.domain, 1e-12 );
					slope0 = static_cast<double>( k1.value - kp.value ) / span0;
				}
				double slope1 = secant;
				if ( hi + 1u < keyframes.size() ) {
					const AutomationKeyframe& kn = keyframes[hi + 1u];
					const double span1 = std::max( kn.domain - k0.domain, 1e-12 );
					slope1 = static_cast<double>( kn.value - k0.value ) / span1;
				}
				const float u2 = u * u;
				const float u3 = u2 * u;
				const float h00 = 2.0f * u3 - 3.0f * u2 + 1.0f;
				const float h10 = u3 - 2.0f * u2 + u;
				const float h01 = -2.0f * u3 + 3.0f * u2;
				const float h11 = u3 - u2;
				const float m0 = static_cast<float>( slope0 * dx );
				const float m1 = static_cast<float>( slope1 * dx );
				return h00 * k0.value + h10 * m0 + h01 * k1.value + h11 * m1;
			}
			case CurveInterpMode::DiopterLinear: {
				const float d0 = 1.0f / std::max( k0.value, 1e-4f );
				const float d1 = 1.0f / std::max( k1.value, 1e-4f );
				const float d = d0 + ( d1 - d0 ) * u;
				return 1.0f / std::max( d, 1e-6f );
			}
			case CurveInterpMode::LogStops: {
				const float l0 = std::log2( std::max( k0.value, 1e-6f ) );
				const float l1 = std::log2( std::max( k1.value, 1e-6f ) );
				return std::exp2( l0 + ( l1 - l0 ) * u );
			}
		}
		return k0.value;
	}

	[[nodiscard]] float applyModulator( float baseVal, double modTimeSec, double musicalBeatPhase, float dtSec,
										bool deterministicStateless ) noexcept {
		const LaneModulatorDesc& m = desc.modulator;
		if ( m.type == ModulatorType::None ) {
			return baseVal;
		}
		const double clk = m.beatSynced ? musicalBeatPhase : modTimeSec;
		float modSignal = 0.0f;

		switch ( m.type ) {
			case ModulatorType::None:
				return baseVal;
			case ModulatorType::SineLfo: {
				const double phase = 2.0 * kAutoPi * static_cast<double>( m.frequencyHz ) * clk +
									 static_cast<double>( m.phaseOffsetRad );
				modSignal = m.dcOffset + m.amplitude * static_cast<float>( std::sin( phase ) );
				break;
			}
			case ModulatorType::TriangleLfo: {
				double cyc = static_cast<double>( m.frequencyHz ) * clk +
							 static_cast<double>( m.phaseOffsetRad ) / ( 2.0 * kAutoPi );
				cyc -= std::floor( cyc );
				const float tri = 1.0f - 4.0f * std::abs( static_cast<float>( cyc ) - 0.5f );
				modSignal = m.dcOffset + m.amplitude * tri;
				break;
			}
			case ModulatorType::MultiOctaveOrganicNoise: {
				const uint32_t octaves = std::clamp( m.noiseOctaves, 1u, 8u );
				float freq = std::max( m.frequencyHz, 1e-3f );
				float amp = 1.0f;
				float sum = 0.0f;
				float norm = 0.0f;
				for ( uint32_t oct = 0u; oct < octaves; ++oct ) {
					const float sampleX = static_cast<float>( clk * static_cast<double>( freq ) );
					sum += amp * engine::camera::detail::gradientNoise1D( sampleX, m.noiseSeed + oct * 7919u );
					norm += amp;
					amp *= std::clamp( m.noisePersistence, 0.05f, 0.95f );
					freq *= std::max( m.noiseLacunarity, 1.05f );
				}
				const float normalized = ( norm > 1e-6f ) ? ( sum / norm ) : 0.0f;
				modSignal = m.dcOffset + m.amplitude * normalized;
				break;
			}
			case ModulatorType::AdsrEnvelope: {
				const float env =
					evaluateAdsrEnvelopeValue( static_cast<float>( clk ), m.adsrAttackSec, m.adsrDecaySec,
											   m.adsrSustainLevel, m.adsrHoldDurationSec, m.adsrReleaseSec );
				modSignal = m.dcOffset + m.amplitude * env;
				break;
			}
			case ModulatorType::SpringDamperFollower: {
				const float safeTarget = detail::sanitizeFinite( baseVal, 0.0f );
				const float safeDt = std::clamp( detail::sanitizeFinite( dtSec, 0.0f ), 0.0f, 0.25f );
				if ( deterministicStateless || safeDt <= 0.0f ) {
					return safeTarget;
				}
				if ( !springInitialized || !std::isfinite( springValue ) || !std::isfinite( springVelocity ) ) {
					springValue = safeTarget;
					springVelocity = 0.0f;
					springInitialized = true;
					return springValue;
				}
				const float wn = std::clamp( detail::sanitizeFinite( m.springOmega, 10.0f ), 0.25f, 200.0f );
				const float zeta = std::clamp( detail::sanitizeFinite( m.springDamping, 0.9f ), 0.1f, 2.5f );
				const float rawSteps = std::clamp( std::ceil( safeDt * wn * 4.0f ), 1.0f, 16.0f );
				const uint32_t substeps = static_cast<uint32_t>( rawSteps );
				const float h = safeDt / static_cast<float>( substeps );
				const float wn2h = wn * wn * h;
				const float denom = 1.0f + 2.0f * zeta * wn * h + wn2h * h;
				for ( uint32_t s = 0u; s < substeps; ++s ) {
					springVelocity = ( springVelocity + wn2h * ( safeTarget - springValue ) ) / denom;
					springValue += springVelocity * h;
				}
				if ( !std::isfinite( springValue ) || !std::isfinite( springVelocity ) ) {
					springValue = safeTarget;
					springVelocity = 0.0f;
				}
				return springValue;
			}
			case ModulatorType::ExpressionRemap: {
				switch ( m.remapOp ) {
					case ExpressionRemapOp::Clamp:
						return std::clamp( baseVal, m.remapMin, m.remapMax );
					case ExpressionRemapOp::Smoothstep: {
						const float span = std::max( m.remapMax - m.remapMin, 1e-6f );
						const float u = std::clamp( ( baseVal - m.remapMin ) / span, 0.0f, 1.0f );
						return u * u * ( 3.0f - 2.0f * u );
					}
					case ExpressionRemapOp::Pow:
						return std::pow( std::max( baseVal, 0.0f ), std::max( m.remapExponent, 1e-3f ) );
					case ExpressionRemapOp::Inverse: {
						const float floorAbs = std::max( std::abs( m.remapMin ), 1e-5f );
						const float sgn = ( baseVal < 0.0f ) ? -1.0f : 1.0f;
						return sgn / std::max( std::abs( baseVal ), floorAbs );
					}
				}
				return baseVal;
			}
		}

		return m.multiplicative ? ( baseVal * ( 1.0f + modSignal ) ) : ( baseVal + modSignal );
	}
};

// ============================================================================
// CameraTrackAutomationEngine: Unified 4-Pillar Zero-Alloc Automation Engine
//   1. Location-Based   (Track s/u, 3D SDF Volumes, Landmark Proximity, Altitude)
//   2. Event/Trigger    (Zones, Markers, Named Events, Bidirectional Cue Bus, Thresholds)
//   3. Temporal         (Shot Timeline, 24h Time-of-Day, Trigger Age, BPM Beat Clock)
//   4. Effect-Based     (Live Physical/Acoustic/Physiological Effects w/ Attack/Release & Recoil)
//   + Multi-Mode Focus Suite (Preston Servo, Rack Pulls, Occlusion-Safe AF, Split-Focus, 3-Pt Scheimpflug)
//   + Coupled Solvers (Dolly-Zoom Vertigo + EV-Locked Constant Exposure)
// ============================================================================
class CameraTrackAutomationEngine {
public:
	using CueCallback = void ( * )( void* ctx, const AutomationCueEvent& ev ) noexcept;

	CameraTrackAutomationEngine() { configure( CameraTrackAutomationConfig{} ); }

	explicit CameraTrackAutomationEngine( const CameraTrackAutomationConfig& cfg ) { configure( cfg ); }

	void configure( const CameraTrackAutomationConfig& cfg ) {
		cfg_ = cfg;
		enabled_ = cfg.enabledByDefault;
		focusServo_.configure( cfg.focusServo );
		afDesc_ = cfg.autofocus;
		dollyZoom_.minFocalLengthMm = cfg.dollyZoom.minFocalLengthMm;
		dollyZoom_.maxFocalLengthMm = cfg.dollyZoom.maxFocalLengthMm;
		exposureLock_ = cfg.exposureLock;
		exposureLock_.enabled = false;
		clocks_.musicalBpm = cfg.temporal.defaultBpm;
		clocks_.worldTimeOfDayHours = cfg.temporal.defaultTimeOfDayHours;

		lanes_.reserve( cfg.capacities.maxLanes );
		volumes_.reserve( cfg.capacities.maxSpatialVolumes );
		volumeStates_.reserve( cfg.capacities.maxSpatialVolumes );
		markers_.reserve( cfg.capacities.maxTrackMarkers );
		markerStates_.reserve( cfg.capacities.maxTrackMarkers );
		rules_.reserve( cfg.capacities.maxTriggerRules );
		ruleStates_.reserve( cfg.capacities.maxTriggerRules );
		activeActions_.reserve( cfg.capacities.maxActiveTriggerActions );
		effectBindings_.reserve( cfg.capacities.maxEffectBindings );
		effectStates_.reserve( cfg.capacities.maxEffectBindings );

		emittedCues_.reserve( cfg.capacities.cueQueueCapacity );
		incomingCues_.reserve( cfg.capacities.cueQueueCapacity );
		pendingNamedEvents_.reserve( cfg.capacities.cueQueueCapacity );

		const size_t maxContribs =
			static_cast<size_t>( cfg.capacities.maxLanes ) +
			static_cast<size_t>( cfg.capacities.maxSpatialVolumes ) * kMaxVolumeParamOverrides +
			static_cast<size_t>( cfg.capacities.maxActiveTriggerActions ) +
			static_cast<size_t>( cfg.capacities.maxEffectBindings ) + 16u;
		contribScratch_.reserve( maxContribs );
	}

	[[nodiscard]] const CameraTrackAutomationConfig& config() const noexcept { return cfg_; }

	void setEnabled( bool enabled ) noexcept { enabled_ = enabled; }
	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }

	void setBaseParams( const std::array<float, kCameraParamCount>& params ) noexcept { baseParams_ = params; }
	void setBaseParam( CameraParamId id, float value ) noexcept {
		const size_t idx = static_cast<size_t>( id );
		if ( idx < kCameraParamCount ) {
			baseParams_[idx] = detail::clampCameraParam( id, value );
		}
	}
	[[nodiscard]] float baseParam( CameraParamId id ) const noexcept {
		const size_t idx = static_cast<size_t>( id );
		return ( idx < kCameraParamCount ) ? baseParams_[idx] : 0.0f;
	}

	// ------------------------------------------------------------------------
	// Author-Time Graph Registration (Checked Against Config Capacities)
	// ------------------------------------------------------------------------
	[[nodiscard]] engine::core::ConfigResult<uint32_t> addLane( const AutomationLaneDesc& desc ) {
		if ( lanes_.size() >= cfg_.capacities.maxLanes ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_lanes", 0u, 0u,
				"lane count exceeds configured max_lanes=" + std::to_string( cfg_.capacities.maxLanes ) } );
		}
		AutomationCurveLane lane{};
		lane.desc = desc;
		lane.keyframes.reserve( cfg_.capacities.maxKeyframesPerLane );
		lane.resetRuntimeState();
		lanes_.push_back( std::move( lane ) );
		ensureContribScratchCapacity();
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( lanes_.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addKeyframe( uint32_t laneIndex,
																	AutomationKeyframe kf ) {
		if ( laneIndex >= lanes_.size() ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation, "", "laneIndex", 0u,
										   0u, "lane index out of range" } );
		}
		if ( !std::isfinite( kf.domain ) || !std::isfinite( kf.value ) || !std::isfinite( kf.inTangent ) ||
			 !std::isfinite( kf.outTangent ) ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation, "", "keyframe", 0u,
										   0u, "keyframe domain, value, and tangents must be finite" } );
		}
		AutomationCurveLane& lane = lanes_[laneIndex];
		if ( lane.keyframes.size() >= cfg_.capacities.maxKeyframesPerLane ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_keyframes_per_lane", 0u, 0u,
				"keyframe count exceeds configured max_keyframes_per_lane=" +
					std::to_string( cfg_.capacities.maxKeyframesPerLane ) } );
		}
		lane.keyframes.push_back( kf );
		std::sort(
			lane.keyframes.begin(), lane.keyframes.end(),
			[]( const AutomationKeyframe& a, const AutomationKeyframe& b ) { return a.domain < b.domain; } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( lane.keyframes.size() - 1u ) );
	}

	void setLaneWeight( uint32_t laneIndex, float targetWeight01, float crossfadeSec = 0.0f ) noexcept {
		if ( laneIndex >= lanes_.size() ) {
			return;
		}
		AutomationCurveLane& lane = lanes_[laneIndex];
		const float clamped = std::clamp( targetWeight01, 0.0f, 1.0f );
		lane.targetWeight = clamped;
		if ( crossfadeSec <= 1e-5f ) {
			lane.activeWeight = clamped;
			lane.weightFadeRatePerSec = 0.0f;
		} else {
			lane.weightFadeRatePerSec = std::abs( clamped - lane.activeWeight ) / crossfadeSec;
		}
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t>
	addSpatialVolume( const SpatialAutomationVolumeDesc& vol ) {
		if ( volumes_.size() >= cfg_.capacities.maxSpatialVolumes ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_spatial_volumes", 0u, 0u,
				"spatial volume count exceeds configured max_spatial_volumes=" +
					std::to_string( cfg_.capacities.maxSpatialVolumes ) } );
		}
		volumes_.push_back( vol );
		volumeStates_.push_back( VolumeRuntimeState{} );
		ensureContribScratchCapacity();
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( volumes_.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addTrackMarker( const SpatialTrackMarkerDesc& marker ) {
		if ( markers_.size() >= cfg_.capacities.maxTrackMarkers ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_track_markers", 0u, 0u,
				"track marker count exceeds configured max_track_markers=" +
					std::to_string( cfg_.capacities.maxTrackMarkers ) } );
		}
		markers_.push_back( marker );
		markerStates_.push_back( MarkerRuntimeState{} );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( markers_.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addTriggerRule( const AutomationTriggerRuleDesc& rule ) {
		if ( rules_.size() >= cfg_.capacities.maxTriggerRules ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_trigger_rules", 0u, 0u,
				"trigger rule count exceeds configured max_trigger_rules=" +
					std::to_string( cfg_.capacities.maxTriggerRules ) } );
		}
		rules_.push_back( rule );
		ruleStates_.push_back( RuleRuntimeState{} );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( rules_.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t>
	addEffectBinding( const EffectAutomationBindingDesc& desc ) {
		if ( effectBindings_.size() >= cfg_.capacities.maxEffectBindings ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation, "", "capacities.max_effect_bindings", 0u, 0u,
				"effect binding count exceeds configured max_effect_bindings=" +
					std::to_string( cfg_.capacities.maxEffectBindings ) } );
		}
		effectBindings_.push_back( desc );
		effectStates_.push_back( EffectRuntimeState{} );
		ensureContribScratchCapacity();
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( effectBindings_.size() - 1u ) );
	}

	void clearAll() noexcept {
		lanes_.clear();
		volumes_.clear();
		volumeStates_.clear();
		markers_.clear();
		markerStates_.clear();
		rules_.clear();
		ruleStates_.clear();
		activeActions_.clear();
		effectBindings_.clear();
		effectStates_.clear();
		emittedCues_.clear();
		incomingCues_.clear();
		pendingNamedEvents_.clear();
		resetRuntimeState();
	}

	// ------------------------------------------------------------------------
	// Focus Suite, Dolly-Zoom, Exposure Lock & Temporal Controls
	// ------------------------------------------------------------------------
	void setFocusMode( FocusAutomationMode mode ) noexcept { focusMode_ = mode; }
	[[nodiscard]] FocusAutomationMode focusMode() const noexcept { return focusMode_; }

	void configureFocusServo( const FocusServoDynamicsDesc& desc ) noexcept { focusServo_.configure( desc ); }
	[[nodiscard]] const PrestonFocusServo& focusServo() const noexcept { return focusServo_; }
	void resetFocusServoToDistanceM( float distM ) noexcept {
		focusServo_.resetToDistanceM( distM );
		lastEvaluatedFocusM_ = std::clamp( distM, 0.05f, 10000.0f );
	}

	void configureContinuousAf( const ContinuousAfDesc& desc ) noexcept { afDesc_ = desc; }
	[[nodiscard]] AfTrackingState afState() const noexcept { return afState_; }

	void startRackFocusPull( float startDistM, float targetDistM, float durationSec,
							 bool useCurrentAsStart = false ) noexcept {
		focusMode_ = FocusAutomationMode::ProgrammedRackFocus;
		programmedRack_.active = true;
		programmedRack_.startDistM =
			std::clamp( useCurrentAsStart ? lastEvaluatedFocusM_ : startDistM, 0.05f, 10000.0f );
		programmedRack_.targetDistM = std::clamp( targetDistM, 0.05f, 10000.0f );
		programmedRack_.durationSec = std::max( durationSec, 1e-4f );
		programmedRack_.elapsedSec = 0.0f;
	}

	void clearLatchedRackFocus() noexcept { latchedRackFocusActive_ = false; }
	void clearLatchedSpeedRamp() noexcept { latchedSpeedRampActive_ = false; }

	void configureDollyZoom( const DollyZoomDesc& desc ) noexcept { dollyZoom_ = desc; }
	[[nodiscard]] DollyZoomDesc& dollyZoom() noexcept { return dollyZoom_; }
	[[nodiscard]] const DollyZoomDesc& dollyZoom() const noexcept { return dollyZoom_; }

	void configureExposureLock( const ExposureLockDesc& desc ) noexcept { exposureLock_ = desc; }
	[[nodiscard]] ExposureLockDesc& exposureLock() noexcept { return exposureLock_; }
	[[nodiscard]] const ExposureLockDesc& exposureLock() const noexcept { return exposureLock_; }

	void lockExposureAtCurrentBase( float opticalTransmission = -1.0f, float frameRateFps = -1.0f ) noexcept {
		if ( opticalTransmission > 0.0f ) {
			exposureLock_.opticalTransmission = std::clamp( opticalTransmission, 0.1f, 1.0f );
		}
		if ( frameRateFps > 0.0f ) {
			exposureLock_.frameRateFps = std::max( frameRateFps, 1.0f );
		}
		exposureLock_.targetEv100 = computeRigEv100(
			baseParam( CameraParamId::ApertureFStop ), exposureLock_.opticalTransmission,
			baseParam( CameraParamId::ShutterAngleDeg ), exposureLock_.frameRateFps,
			baseParam( CameraParamId::IsoSensitivity ), baseParam( CameraParamId::VariableNdStops ),
			baseParam( CameraParamId::ExposureBiasEv ) );
		exposureLock_.enabled = true;
	}

	// Pillar 3 — Multi-Clock Temporal Controls
	[[nodiscard]] TemporalClockState& clocks() noexcept { return clocks_; }
	[[nodiscard]] const TemporalClockState& clocks() const noexcept { return clocks_; }

	void setPlaybackState( TimelinePlaybackState state ) noexcept { clocks_.playbackState = state; }
	void setShotTimeScale( float scale ) noexcept { clocks_.shotTimeScale = std::clamp( scale, 0.0f, 32.0f ); }
	void scrubShotTimeSec( double timeSec ) noexcept { clocks_.shotTimelineSec = std::max( timeSec, 0.0 ); }
	void setWorldTimeOfDayHours( double hours ) noexcept {
		double h = std::fmod( hours, 24.0 );
		if ( h < 0.0 ) {
			h += 24.0;
		}
		clocks_.worldTimeOfDayHours = h;
	}
	void setMusicalBpm( float bpm ) noexcept { clocks_.musicalBpm = std::clamp( bpm, 10.0f, 400.0f ); }
	void setMusicalBeatPhase( double beatPhase ) noexcept { clocks_.musicalBeatPhase = beatPhase; }

	// Pillar 2 — Bidirectional Cue Bus & Named Event Injection (0 Heap Allocations)
	void setCueCallback( CueCallback cb, void* ctx ) noexcept {
		cueCb_ = cb;
		cueCtx_ = ctx;
	}

	bool pushIncomingCue( const AutomationCueEvent& ev ) noexcept {
		if ( incomingCues_.size() >= cfg_.capacities.cueQueueCapacity ) {
			return false;
		}
		AutomationCueEvent stamped = ev;
		stamped.direction = CueDirection::ExternalToCamera;
		incomingCues_.push_back( stamped );
		return true;
	}

	bool fireNamedEvent( uint32_t eventId, float payloadValue = 1.0f ) noexcept {
		if ( pendingNamedEvents_.size() >= cfg_.capacities.cueQueueCapacity ) {
			return false;
		}
		pendingNamedEvents_.push_back( NamedEventSlot{ eventId, payloadValue } );
		return true;
	}

	[[nodiscard]] std::span<const AutomationCueEvent> emittedCues() const noexcept {
		return std::span<const AutomationCueEvent>( emittedCues_.data(), emittedCues_.size() );
	}

	void resetRuntimeState() noexcept {
		clocks_.shotTimelineSec = 0.0;
		clocks_.musicalBeatPhase = 0.0;
		for ( auto& lane : lanes_ ) {
			lane.resetRuntimeState();
		}
		for ( auto& vs : volumeStates_ ) {
			vs = VolumeRuntimeState{};
		}
		for ( auto& ms : markerStates_ ) {
			ms = MarkerRuntimeState{};
		}
		for ( auto& rs : ruleStates_ ) {
			rs = RuleRuntimeState{};
		}
		activeActions_.clear();
		for ( auto& es : effectStates_ ) {
			es = EffectRuntimeState{};
		}
		emittedCues_.clear();
		incomingCues_.clear();
		pendingNamedEvents_.clear();
		afState_ = AfTrackingState::Unlocked;
		afOcclusionTimerSec_ = 0.0f;
		afLastValidDistM_ = baseParam( CameraParamId::FocusDistanceM );
		afTrackedDiopter_ = 1.0f / std::max( afLastValidDistM_, 0.05f );
		afHandoffStartDiopter_ = afTrackedDiopter_;
		afHandoffElapsedSec_ = 0.0f;
		programmedRack_ = ProgrammedRackState{};
		latchedRackFocusActive_ = false;
		latchedRackFocusM_ = baseParam( CameraParamId::FocusDistanceM );
		latchedRackFocusPriority_ = 100;
		latchedRackFocusBlendMode_ = AutomationBlendMode::Override;
		latchedSpeedRampActive_ = false;
		latchedSpeedRampMult_ = baseParam( CameraParamId::TrackSpeedMultiplier );
		latchedSpeedRampPriority_ = 100;
		latchedSpeedRampBlendMode_ = AutomationBlendMode::Override;
		lastEvaluatedFocusM_ = baseParam( CameraParamId::FocusDistanceM );
		lastEvaluatedSpeedMult_ = baseParam( CameraParamId::TrackSpeedMultiplier );
		focusServo_.resetToDistanceM( baseParam( CameraParamId::FocusDistanceM ) );
	}

	// ------------------------------------------------------------------------
	// Stateful Real-Time Frame Step (0 Steady-State Heap Allocations)
	// ------------------------------------------------------------------------
	[[nodiscard]] AutomatedCameraRigState step( const AutomationFrameInput& input,
												engine::events::EventBus* eventBus = nullptr ) noexcept {
		AutomatedCameraRigState out{};
		out.automationEnabled = enabled_;
		out.params = baseParams_;
		emittedCues_.clear();

		if ( !enabled_ ) {
			incomingCues_.clear();
			pendingNamedEvents_.clear();
			finalizeRigState( out, input, 0.0f, true, false );
			return out;
		}

		const float dt = std::clamp( detail::sanitizeFinite( input.dtSec, 0.0f ), 0.0f, 0.25f );
		advanceTemporalClocks( dt );

		// 1. Evaluate Spatial Automation Volumes & detect enter/exit transitions
		uint32_t activeVolCount = 0u;
		for ( size_t i = 0u; i < volumes_.size(); ++i ) {
			const float w = evaluateSpatialVolumeWeight( volumes_[i], input.cameraPosCm, input.subjectPosCm );
			VolumeRuntimeState& st = volumeStates_[i];
			const bool nowInside = ( w > cfg_.spatialVolumes.activationEpsilon );
			st.enteredThisStep = ( !st.wasInside && nowInside );
			st.exitedThisStep = ( st.wasInside && !nowInside );
			st.wasInside = nowInside;
			st.currentWeight = w;
			if ( nowInside ) {
				++activeVolCount;
			}
		}

		// 2. Evaluate Spatial Track Markers (crossing + hysteresis re-arm)
		for ( size_t i = 0u; i < markers_.size(); ++i ) {
			const SpatialTrackMarkerDesc& m = markers_[i];
			MarkerRuntimeState& st = markerStates_[i];
			st.crossedThisStep = false;
			if ( !m.enabled ) {
				continue;
			}
			const double curVal = sampleTrackMarkerDomain( m.domain, input, clocks_.shotTimelineSec );
			if ( !st.initialized ) {
				st.prevDomainVal = curVal;
				st.initialized = true;
				continue;
			}
			const double hyst = std::max( m.hysteresis, 0.0 );
			if ( !st.armed && !m.oneShot ) {
				const bool rearmFwd = m.triggerOnForward && ( curVal <= m.triggerValue - hyst );
				const bool rearmRev = m.triggerOnReverse && ( curVal >= m.triggerValue + hyst );
				if ( rearmFwd || rearmRev ) {
					st.armed = true;
				}
			}
			if ( st.armed && !( m.oneShot && st.firedOnce ) ) {
				const bool crossFwd =
					m.triggerOnForward && ( st.prevDomainVal < m.triggerValue && curVal >= m.triggerValue );
				const bool crossRev =
					m.triggerOnReverse && ( st.prevDomainVal > m.triggerValue && curVal <= m.triggerValue );
				if ( crossFwd || crossRev ) {
					st.armed = false;
					st.firedOnce = true;
					st.crossedThisStep = true;
					AutomationCueEvent ev{};
					ev.cueId = m.cueId;
					ev.sourceRuleOrMarkerId = m.markerId;
					ev.payloadValue = m.payloadValue;
					ev.fadeDurationSec = m.fadeDurationSec;
					ev.sourceTrackPositionCm = input.trackArcLengthCm;
					ev.shotTimeSec = clocks_.shotTimelineSec;
					ev.frameIndex = input.frameIndex;
					ev.direction = CueDirection::CameraToExternal;
					emitCue( ev, eventBus );
				}
			}
			st.prevDomainVal = curVal;
		}

		// 3. Process Event / Trigger Rules & advance active triggered actions
		processTriggerRulesAndActions( input, dt, eventBus );

		// 4. Advance lane crossfade envelopes
		if ( dt > 0.0f ) {
			for ( auto& lane : lanes_ ) {
				if ( lane.weightFadeRatePerSec > 0.0f ) {
					const float diff = lane.targetWeight - lane.activeWeight;
					const float maxStep = lane.weightFadeRatePerSec * dt;
					if ( std::abs( diff ) <= maxStep ) {
						lane.activeWeight = lane.targetWeight;
						lane.weightFadeRatePerSec = 0.0f;
					} else {
						lane.activeWeight += ( diff > 0.0f ? maxStep : -maxStep );
					}
				}
			}
		}

		// 5. Update Effect-Based Automation (Pillar 4)
		for ( size_t i = 0u; i < effectBindings_.size(); ++i ) {
			updateEffectBindingState( effectBindings_[i], effectStates_[i], input.effects, dt );
		}

		// 6. Gather all 4 pillars into unified priority blend stack (0 allocs)
		contribScratch_.clear();
		uint32_t orderKey = 0u;

		// Pillar 1 & 3: Programmable multi-driver curve lanes
		for ( size_t i = 0u; i < lanes_.size(); ++i ) {
			AutomationCurveLane& lane = lanes_[i];
			if ( !lane.desc.enabled || lane.activeWeight <= 1e-6f ) {
				continue;
			}
			const double domVal = resolveDriverDomainValue( lane.desc.driverDomain, lane.desc.boundSourceId,
															lane.desc.boundEffectChannel,
															lane.desc.landmarkPosCm, input, clocks_, false );
			const float curveVal = lane.evaluateCurve( domVal );
			const double modTime = ( lane.desc.driverDomain == AutomationDriverDomain::TriggerLocalAgeSec )
									   ? domVal
									   : clocks_.shotTimelineSec;
			const float modVal = lane.applyModulator( curveVal, modTime, clocks_.musicalBeatPhase, dt, false );
			pushContrib( contribScratch_,
						 ParamContribution{ lane.desc.param, lane.desc.blendMode, lane.desc.priority,
											orderKey++, modVal, lane.activeWeight } );
		}

		// Pillar 1: 3D Spatial Automation Volumes
		for ( size_t i = 0u; i < volumes_.size(); ++i ) {
			const SpatialAutomationVolumeDesc& vol = volumes_[i];
			const float w = volumeStates_[i].currentWeight * std::clamp( vol.layerWeight, 0.0f, 1.0f );
			if ( w <= cfg_.spatialVolumes.activationEpsilon ) {
				continue;
			}
			const uint32_t count = std::min( vol.overrideCount, kMaxVolumeParamOverrides );
			for ( uint32_t k = 0u; k < count; ++k ) {
				const SpatialVolumeParamTarget& ov = vol.overrides[k];
				if ( !ov.enabled ) {
					continue;
				}
				pushContrib( contribScratch_, ParamContribution{ ov.param, ov.blendMode, vol.priority,
																 orderKey++, ov.targetValue, w } );
			}
		}

		// Pillar 2: Active Trigger Actions (RackFocusPull, AdsrParamPulse, TrackSpeedRamp)
		for ( const ActiveTriggerAction& act : activeActions_ ) {
			if ( !act.active ) {
				continue;
			}
			const AutomationTriggerRuleDesc& rule = rules_[act.ruleIndex];
			if ( rule.actionKind == TriggerActionKind::RackFocusPull ) {
				const float u = std::clamp( act.localAgeSec / std::max( rule.durationSec, 1e-4f ), 0.0f, 1.0f );
				const float s = detail::quinticSmoothstep01( u );
				const float d0 = 1.0f / std::max( act.capturedStartValue, 0.05f );
				const float d1 = 1.0f / std::max( rule.targetValue, 0.05f );
				const float focusM = 1.0f / std::max( d0 + ( d1 - d0 ) * s, 1e-5f );
				pushContrib( contribScratch_,
							 ParamContribution{ CameraParamId::FocusDistanceM, rule.actionBlendMode,
												rule.actionPriority, orderKey++, focusM, 1.0f } );
			} else if ( rule.actionKind == TriggerActionKind::AdsrParamPulse ) {
				const float env =
					evaluateAdsrEnvelopeValue( act.localAgeSec, rule.attackSec, rule.decaySec,
											   rule.sustainLevel, rule.durationSec, rule.releaseSec );
				if ( rule.actionBlendMode == AutomationBlendMode::Additive ) {
					pushContrib( contribScratch_,
								 ParamContribution{ rule.targetParam, AutomationBlendMode::Additive,
													rule.actionPriority, orderKey++, rule.targetValue * env,
													1.0f } );
				} else {
					pushContrib( contribScratch_,
								 ParamContribution{ rule.targetParam, rule.actionBlendMode, rule.actionPriority,
													orderKey++, rule.targetValue, env } );
				}
			} else if ( rule.actionKind == TriggerActionKind::TrackSpeedRamp ) {
				const float u = std::clamp( act.localAgeSec / std::max( rule.durationSec, 1e-4f ), 0.0f, 1.0f );
				const float s = detail::quinticSmoothstep01( u );
				const float val = act.capturedStartValue + ( rule.targetValue - act.capturedStartValue ) * s;
				pushContrib( contribScratch_,
							 ParamContribution{ CameraParamId::TrackSpeedMultiplier, rule.actionBlendMode,
												rule.actionPriority, orderKey++, val, 1.0f } );
			}
		}

		// Hold latched rack focus / speed ramp if a trigger completed and no newer pull/ramp is running
		if ( latchedRackFocusActive_ ) {
			pushContrib( contribScratch_,
						 ParamContribution{ CameraParamId::FocusDistanceM, latchedRackFocusBlendMode_,
											latchedRackFocusPriority_, orderKey++, latchedRackFocusM_, 1.0f } );
		}
		if ( latchedSpeedRampActive_ ) {
			pushContrib( contribScratch_,
						 ParamContribution{ CameraParamId::TrackSpeedMultiplier, latchedSpeedRampBlendMode_,
											latchedSpeedRampPriority_, orderKey++, latchedSpeedRampMult_,
											1.0f } );
		}

		// Pillar 4: Effect-Based Automation Bindings
		for ( size_t i = 0u; i < effectBindings_.size(); ++i ) {
			const EffectAutomationBindingDesc& b = effectBindings_[i];
			if ( !b.enabled || b.layerWeight <= 1e-6f ) {
				continue;
			}
			pushContrib( contribScratch_, ParamContribution{ b.targetParam, b.blendMode, b.priority, orderKey++,
															 effectStates_[i].currentOutput,
															 std::clamp( b.layerWeight, 0.0f, 1.0f ) } );
		}

		applyContributions( contribScratch_, out.params );

		// 7. Coupled Cinematography Solvers (Focus Suite + Preston Servo, Dolly-Zoom, EV-Lock)
		runCoupledSolvers( out, input, dt, false );
		lastEvaluatedSpeedMult_ = out.trackSpeedMultiplier;

		out.activeVolumeCount = activeVolCount;
		out.activeTriggerCount = static_cast<uint32_t>( activeActions_.size() );
		out.emittedCueCount = static_cast<uint32_t>( emittedCues_.size() );
		out.evaluatedShotTimeSec = clocks_.shotTimelineSec;
		out.evaluatedWorldTimeOfDayHours = clocks_.worldTimeOfDayHours;
		out.evaluatedMusicalBeatPhase = clocks_.musicalBeatPhase;
		return out;
	}

	// ------------------------------------------------------------------------
	// Stateless Random-Access Scrub Evaluation (Bit-Exact Scrub Parity, 0 Allocs)
	// ------------------------------------------------------------------------
	[[nodiscard]] AutomatedCameraRigState
	evaluateDeterministic( const AutomationFrameInput& input, double shotTimeSec,
						   double worldTimeOfDayHours = 12.0, double musicalBeatPhase = 0.0 ) const noexcept {
		AutomatedCameraRigState out{};
		out.automationEnabled = enabled_;
		out.params = baseParams_;

		TemporalClockState scrubClock = clocks_;
		scrubClock.shotTimelineSec = shotTimeSec;
		double h = std::fmod( worldTimeOfDayHours, 24.0 );
		if ( h < 0.0 ) {
			h += 24.0;
		}
		scrubClock.worldTimeOfDayHours = h;
		scrubClock.musicalBeatPhase = musicalBeatPhase;

		if ( !enabled_ ) {
			finalizeRigStateConst( out, input, scrubClock, false );
			return out;
		}

		// Evaluate per-parameter with stack fast-path (0 allocs up to 512/param) + dynamic overflow fallback.
		uint32_t activeVolCount = 0u;
		for ( const auto& vol : volumes_ ) {
			if ( evaluateSpatialVolumeWeight( vol, input.cameraPosCm, input.subjectPosCm ) >
				 cfg_.spatialVolumes.activationEpsilon ) {
				++activeVolCount;
			}
		}

		for ( size_t pIdx = 0u; pIdx < kCameraParamCount; ++pIdx ) {
			const CameraParamId paramId = static_cast<CameraParamId>( pIdx );
			std::array<ParamContribution, 512> stackContribs{};
			std::vector<ParamContribution> overflowContribs{};
			size_t count = 0u;
			uint32_t orderKey = 0u;
			auto appendContrib = [&]( const ParamContribution& c ) noexcept {
				if ( overflowContribs.empty() && count < stackContribs.size() ) {
					stackContribs[count++] = c;
					return;
				}
				try {
					if ( overflowContribs.empty() ) {
						overflowContribs.reserve( stackContribs.size() * 2u );
						overflowContribs.insert( overflowContribs.end(), stackContribs.begin(),
												 stackContribs.begin() + static_cast<ptrdiff_t>( count ) );
					}
					overflowContribs.push_back( c );
					count = overflowContribs.size();
				} catch ( ... ) {
				}
			};

			for ( const auto& lane : lanes_ ) {
				if ( !lane.desc.enabled || lane.desc.param != paramId ) {
					continue;
				}
				const float w = std::clamp( lane.desc.weight, 0.0f, 1.0f );
				if ( w <= 1e-6f ) {
					continue;
				}
				const double domVal = resolveDriverDomainValueConst(
					lane.desc.driverDomain, lane.desc.boundSourceId, lane.desc.boundEffectChannel,
					lane.desc.landmarkPosCm, input, scrubClock );
				const float curveVal = lane.evaluateCurve( domVal );
				const float modVal = evaluateStatelessModulator(
					lane.desc.modulator, curveVal, scrubClock.shotTimelineSec, scrubClock.musicalBeatPhase );
				appendContrib( ParamContribution{ paramId, lane.desc.blendMode, lane.desc.priority, orderKey++,
												  modVal, w } );
			}

			for ( const auto& vol : volumes_ ) {
				const float w = evaluateSpatialVolumeWeight( vol, input.cameraPosCm, input.subjectPosCm ) *
								std::clamp( vol.layerWeight, 0.0f, 1.0f );
				if ( w <= cfg_.spatialVolumes.activationEpsilon ) {
					continue;
				}
				const uint32_t ovCount = std::min( vol.overrideCount, kMaxVolumeParamOverrides );
				for ( uint32_t k = 0u; k < ovCount; ++k ) {
					const SpatialVolumeParamTarget& ov = vol.overrides[k];
					if ( !ov.enabled || ov.param != paramId ) {
						continue;
					}
					appendContrib( ParamContribution{ paramId, ov.blendMode, vol.priority, orderKey++,
													  ov.targetValue, w } );
				}
			}

			for ( const auto& b : effectBindings_ ) {
				if ( !b.enabled || b.targetParam != paramId || b.layerWeight <= 1e-6f ) {
					continue;
				}
				const float raw = input.effects.readChannel( b.channel, b.customChannelId );
				const float val =
					evaluateEffectTransferCurve( b.transferCurve, raw, b.inputMin, b.inputMax, b.outputMin,
												 b.outputMax, b.curveExponent, b.kneeThreshold, b.kneeWidth );
				appendContrib( ParamContribution{ paramId, b.blendMode, b.priority, orderKey++, val,
												  std::clamp( b.layerWeight, 0.0f, 1.0f ) } );
			}

			if ( count > 0u ) {
				const std::span<ParamContribution> contribSpan =
					overflowContribs.empty()
						? std::span<ParamContribution>( stackContribs.data(), count )
						: std::span<ParamContribution>( overflowContribs.data(), overflowContribs.size() );
				applySingleParamContributions( contribSpan, paramId, out.params[pIdx] );
			}
		}

		runCoupledSolversConst( out, input, scrubClock );
		out.activeVolumeCount = activeVolCount;
		return out;
	}

	// ------------------------------------------------------------------------
	// Direct Track Integration Helper (Composes cleanly with CameraTrackCart!)
	// ------------------------------------------------------------------------
	[[nodiscard]] AutomatedCameraRigState
	stepWithTrackCart( CameraTrackCart& cart, const CameraSplineTrack& track, AutomationFrameInput input,
					   float baseDollySpeedCmPerSec, CameraPose* outPose = nullptr,
					   engine::events::EventBus* eventBus = nullptr ) noexcept {
		const float speedMult = std::max( lastEvaluatedSpeedMult_, 0.0f );
		cart.setDollySpeedCmPerSec( std::max( baseDollySpeedCmPerSec * speedMult, 0.0f ) );
		CameraPose trackPose = cart.stepTimeSpeedDolly( input.dtSec );
		const double arcCm = cart.currentArcLengthCm();
		const double totalL = std::max( track.totalArcLengthCm(), 1e-9 );
		const SplineTrackSample sample = track.sampleAtArcLength( arcCm );

		input.trackArcLengthCm = arcCm;
		input.normalizedTrackU = std::clamp( arcCm / totalL, 0.0, 1.0 );
		input.cameraPosCm = sample.positionCm;
		input.cameraRotation = trackPose.rotation;

		AutomatedCameraRigState state = step( input, eventBus );
		lastEvaluatedSpeedMult_ = state.trackSpeedMultiplier;

		if ( outPose != nullptr ) {
			simd_float3 aimTarget = sample.lookAtHintCm;
			if ( input.hasSubject ) {
				const float lookBlend = std::clamp( state.lookAtBlendWeight, 0.0f, 1.0f );
				aimTarget = sample.lookAtHintCm * ( 1.0f - lookBlend ) + input.subjectPosCm * lookBlend;
			}
			if ( std::abs( state.aimLeadDistanceCm ) > 1e-4f ) {
				aimTarget += sample.tangentDir * state.aimLeadDistanceCm;
			}
			trackPose.rotation = CameraPose::lookRotation( sample.positionCm, aimTarget, sample.rollRad );
			applyAutomationStateToCameraPose( state, trackPose );
			*outPose = trackPose;
		}
		return state;
	}

private:
	struct ParamContribution {
		CameraParamId param = CameraParamId::FocusDistanceM;
		AutomationBlendMode blendMode = AutomationBlendMode::Override;
		int32_t priority = 0;
		uint32_t orderKey = 0u;
		float value = 0.0f;
		float weight = 1.0f;
	};

	struct VolumeRuntimeState {
		float currentWeight = 0.0f;
		bool wasInside = false;
		bool enteredThisStep = false;
		bool exitedThisStep = false;
	};

	struct MarkerRuntimeState {
		bool initialized = false;
		bool armed = true;
		bool firedOnce = false;
		bool crossedThisStep = false;
		double prevDomainVal = 0.0;
	};

	struct RuleRuntimeState {
		float cooldownRemainingSec = 0.0f;
		bool firedOnce = false;
		bool thresholdInitialized = false;
		bool thresholdArmed = true;
		double prevThresholdVal = 0.0;
		uint32_t queuedPendingCount = 0u;
		float lastTriggerAgeSec = 0.0f;
		bool hasEverTriggered = false;
	};

	struct ActiveTriggerAction {
		uint32_t ruleIndex = 0u;
		float localAgeSec = 0.0f;
		float totalDurationSec = 0.0f;
		float capturedStartValue = 0.0f;
		float payloadValue = 0.0f;
		bool active = false;
	};

	struct EffectRuntimeState {
		float envelope = 0.0f;
		float springPos = 0.0f;
		float springVel = 0.0f;
		float pulsePhaseRad = 0.0f;
		float currentOutput = 0.0f;
		bool initialized = false;
	};

	struct NamedEventSlot {
		uint32_t eventId = 0u;
		float payloadValue = 0.0f;
	};

	struct ProgrammedRackState {
		bool active = false;
		float startDistM = 3.5f;
		float targetDistM = 3.5f;
		float durationSec = 0.75f;
		float elapsedSec = 0.0f;
	};

	void ensureContribScratchCapacity() {
		const size_t needed = lanes_.size() + volumes_.size() * kMaxVolumeParamOverrides +
							  cfg_.capacities.maxActiveTriggerActions + effectBindings_.size() + 16u;
		if ( contribScratch_.capacity() < needed ) {
			contribScratch_.reserve( needed );
		}
	}

	static void pushContrib( std::vector<ParamContribution>& dst, const ParamContribution& c ) noexcept {
		if ( dst.size() < dst.capacity() ) {
			dst.push_back( c );
		}
	}

	void emitCue( const AutomationCueEvent& ev, engine::events::EventBus* eventBus ) noexcept {
		if ( emittedCues_.size() < emittedCues_.capacity() ) {
			emittedCues_.push_back( ev );
		}
		if ( cueCb_ != nullptr ) {
			cueCb_( cueCtx_, ev );
		}
		if ( eventBus != nullptr ) {
			(void)eventBus->publishImmediate( 0u, engine::events::kGlobalDomain, ev );
		}
	}

	void advanceTemporalClocks( float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return;
		}
		const double dtD = static_cast<double>( dtSec );
		const double scaledDt = dtD * static_cast<double>( std::max( clocks_.shotTimeScale, 0.0f ) );
		switch ( clocks_.playbackState ) {
			case TimelinePlaybackState::Stopped:
			case TimelinePlaybackState::Paused:
				break;
			case TimelinePlaybackState::Playing:
				clocks_.shotTimelineSec += scaledDt;
				if ( clocks_.loopShotTimeline && clocks_.shotDurationSec > 1e-6 ) {
					clocks_.shotTimelineSec = std::fmod( clocks_.shotTimelineSec, clocks_.shotDurationSec );
				}
				break;
			case TimelinePlaybackState::Reversed:
				clocks_.shotTimelineSec -= scaledDt;
				if ( clocks_.loopShotTimeline && clocks_.shotDurationSec > 1e-6 ) {
					clocks_.shotTimelineSec = std::fmod( clocks_.shotTimelineSec, clocks_.shotDurationSec );
					if ( clocks_.shotTimelineSec < 0.0 ) {
						clocks_.shotTimelineSec += clocks_.shotDurationSec;
					}
				} else if ( clocks_.shotTimelineSec < 0.0 ) {
					clocks_.shotTimelineSec = 0.0;
				}
				break;
		}

		if ( std::abs( clocks_.worldTimeOfDayRateHoursPerSec ) > 1e-9f ) {
			double h = std::fmod( clocks_.worldTimeOfDayHours +
									  static_cast<double>( clocks_.worldTimeOfDayRateHoursPerSec ) * dtD,
								  24.0 );
			if ( h < 0.0 ) {
				h += 24.0;
			}
			clocks_.worldTimeOfDayHours = h;
		}

		if ( clocks_.advanceBeatClock && clocks_.playbackState != TimelinePlaybackState::Paused &&
			 clocks_.playbackState != TimelinePlaybackState::Stopped ) {
			const double beatsPerSec = static_cast<double>( std::max( clocks_.musicalBpm, 1.0f ) ) / 60.0;
			const double dir = ( clocks_.playbackState == TimelinePlaybackState::Reversed ) ? -1.0 : 1.0;
			clocks_.musicalBeatPhase += dir * beatsPerSec * scaledDt;
		}
	}

	[[nodiscard]] static double sampleTrackMarkerDomain( TrackMarkerDomain dom,
														 const AutomationFrameInput& input,
														 double shotTimeSec ) noexcept {
		switch ( dom ) {
			case TrackMarkerDomain::ArcLengthCm:
				return input.trackArcLengthCm;
			case TrackMarkerDomain::NormalizedTrackU:
				return input.normalizedTrackU;
			case TrackMarkerDomain::ElapsedTimeSec:
				return shotTimeSec;
		}
		return input.trackArcLengthCm;
	}

	[[nodiscard]] static float computeSubjectDistanceM( const AutomationFrameInput& input,
														bool useAxialDepth = false ) noexcept {
		if ( !input.hasSubject ) {
			return 3.5f;
		}
		const simd_float3 deltaCm = input.subjectPosCm - input.cameraPosCm;
		if ( useAxialDepth ) {
			const simd_quatf normRot = ( simd_length_squared( input.cameraRotation.vector ) > 1e-8f )
										   ? simd_normalize( input.cameraRotation )
										   : simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
			const simd_float3 fwd = simd_act( normRot, simd_float3{ 0.0f, 0.0f, 1.0f } );
			const float axialCm = simd_dot( deltaCm, fwd );
			if ( axialCm > 5.0f ) {
				return axialCm * 0.01f;
			}
		}
		return std::max( simd_length( deltaCm ) * 0.01f, 0.05f );
	}

	[[nodiscard]] double resolveDriverDomainValue( AutomationDriverDomain dom, uint32_t boundSourceId,
												   CameraEffectChannel boundEffectChannel,
												   simd_float3 landmarkPosCm, const AutomationFrameInput& input,
												   const TemporalClockState& clk,
												   bool stateless ) const noexcept {
		switch ( dom ) {
			case AutomationDriverDomain::TrackArcLengthCm:
				return input.trackArcLengthCm;
			case AutomationDriverDomain::NormalizedTrackU:
				return input.normalizedTrackU;
			case AutomationDriverDomain::ElapsedTimeSec:
				return clk.shotTimelineSec;
			case AutomationDriverDomain::SubjectDistanceM:
				return static_cast<double>( computeSubjectDistanceM( input, false ) );
			case AutomationDriverDomain::SubjectSpeedMps:
				return static_cast<double>( simd_length( input.subjectVelCmPerSec ) * 0.01f );
			case AutomationDriverDomain::ExternalScalarSignal:
				return static_cast<double>( input.externalScalarSignal );
			case AutomationDriverDomain::WorldTimeOfDayHours:
				return clk.worldTimeOfDayHours;
			case AutomationDriverDomain::TriggerLocalAgeSec: {
				if ( stateless ) {
					return clk.shotTimelineSec;
				}
				for ( size_t i = 0u; i < rules_.size(); ++i ) {
					if ( rules_[i].ruleId == boundSourceId && ruleStates_[i].hasEverTriggered ) {
						return static_cast<double>( ruleStates_[i].lastTriggerAgeSec );
					}
				}
				return 0.0;
			}
			case AutomationDriverDomain::MusicalBeatPhase:
				return clk.musicalBeatPhase;
			case AutomationDriverDomain::LandmarkProximityM:
				return static_cast<double>( simd_length( input.cameraPosCm - landmarkPosCm ) * 0.01f );
			case AutomationDriverDomain::CameraAltitudeCm:
				return static_cast<double>( input.cameraPosCm.z );
			case AutomationDriverDomain::SpatialVolumeWeight: {
				for ( size_t i = 0u; i < volumes_.size(); ++i ) {
					if ( volumes_[i].volumeId == boundSourceId ) {
						return static_cast<double>(
							stateless ? evaluateSpatialVolumeWeight( volumes_[i], input.cameraPosCm,
																	 input.subjectPosCm )
									  : volumeStates_[i].currentWeight );
					}
				}
				return 0.0;
			}
			case AutomationDriverDomain::EffectChannelValue:
				return static_cast<double>( input.effects.readChannel( boundEffectChannel, boundSourceId ) );
		}
		return 0.0;
	}

	[[nodiscard]] double resolveDriverDomainValueConst( AutomationDriverDomain dom, uint32_t boundSourceId,
														CameraEffectChannel boundEffectChannel,
														simd_float3 landmarkPosCm,
														const AutomationFrameInput& input,
														const TemporalClockState& clk ) const noexcept {
		return resolveDriverDomainValue( dom, boundSourceId, boundEffectChannel, landmarkPosCm, input, clk,
										 true );
	}

	[[nodiscard]] static float evaluateStatelessModulator( const LaneModulatorDesc& m, float baseVal,
														   double shotTimeSec, double beatPhase ) noexcept {
		if ( m.type == ModulatorType::None || m.type == ModulatorType::SpringDamperFollower ) {
			return baseVal;
		}
		const double clk = m.beatSynced ? beatPhase : shotTimeSec;
		float modSignal = 0.0f;
		switch ( m.type ) {
			case ModulatorType::None:
			case ModulatorType::SpringDamperFollower:
				return baseVal;
			case ModulatorType::SineLfo: {
				const double phase = 2.0 * kAutoPi * static_cast<double>( m.frequencyHz ) * clk +
									 static_cast<double>( m.phaseOffsetRad );
				modSignal = m.dcOffset + m.amplitude * static_cast<float>( std::sin( phase ) );
				break;
			}
			case ModulatorType::TriangleLfo: {
				double cyc = static_cast<double>( m.frequencyHz ) * clk +
							 static_cast<double>( m.phaseOffsetRad ) / ( 2.0 * kAutoPi );
				cyc -= std::floor( cyc );
				const float tri = 1.0f - 4.0f * std::abs( static_cast<float>( cyc ) - 0.5f );
				modSignal = m.dcOffset + m.amplitude * tri;
				break;
			}
			case ModulatorType::MultiOctaveOrganicNoise: {
				const uint32_t octaves = std::clamp( m.noiseOctaves, 1u, 8u );
				float freq = std::max( m.frequencyHz, 1e-3f );
				float amp = 1.0f;
				float sum = 0.0f;
				float norm = 0.0f;
				for ( uint32_t oct = 0u; oct < octaves; ++oct ) {
					const float sampleX = static_cast<float>( clk * static_cast<double>( freq ) );
					sum += amp * engine::camera::detail::gradientNoise1D( sampleX, m.noiseSeed + oct * 7919u );
					norm += amp;
					amp *= std::clamp( m.noisePersistence, 0.05f, 0.95f );
					freq *= std::max( m.noiseLacunarity, 1.05f );
				}
				const float normalized = ( norm > 1e-6f ) ? ( sum / norm ) : 0.0f;
				modSignal = m.dcOffset + m.amplitude * normalized;
				break;
			}
			case ModulatorType::AdsrEnvelope: {
				const float env =
					evaluateAdsrEnvelopeValue( static_cast<float>( clk ), m.adsrAttackSec, m.adsrDecaySec,
											   m.adsrSustainLevel, m.adsrHoldDurationSec, m.adsrReleaseSec );
				modSignal = m.dcOffset + m.amplitude * env;
				break;
			}
			case ModulatorType::ExpressionRemap: {
				switch ( m.remapOp ) {
					case ExpressionRemapOp::Clamp:
						return std::clamp( baseVal, m.remapMin, m.remapMax );
					case ExpressionRemapOp::Smoothstep: {
						const float span = std::max( m.remapMax - m.remapMin, 1e-6f );
						const float u = std::clamp( ( baseVal - m.remapMin ) / span, 0.0f, 1.0f );
						return u * u * ( 3.0f - 2.0f * u );
					}
					case ExpressionRemapOp::Pow:
						return std::pow( std::max( baseVal, 0.0f ), std::max( m.remapExponent, 1e-3f ) );
					case ExpressionRemapOp::Inverse: {
						const float floorAbs = std::max( std::abs( m.remapMin ), 1e-5f );
						const float sgn = ( baseVal < 0.0f ) ? -1.0f : 1.0f;
						return sgn / std::max( std::abs( baseVal ), floorAbs );
					}
				}
				return baseVal;
			}
		}
		return m.multiplicative ? ( baseVal * ( 1.0f + modSignal ) ) : ( baseVal + modSignal );
	}

	void launchTriggerAction( uint32_t ruleIndex, float payloadVal, const AutomationFrameInput& input,
							  engine::events::EventBus* eventBus ) noexcept {
		const AutomationTriggerRuleDesc& rule = rules_[ruleIndex];
		RuleRuntimeState& rs = ruleStates_[ruleIndex];

		auto markTriggered = [&]() noexcept {
			rs.firedOnce = true;
			rs.cooldownRemainingSec = std::max( rule.cooldownSec, 0.0f );
			rs.hasEverTriggered = true;
			rs.lastTriggerAgeSec = 0.0f;
		};

		if ( rule.actionKind == TriggerActionKind::EmitCue ) {
			markTriggered();
			AutomationCueEvent ev{};
			ev.cueId = rule.targetLaneOrCueId;
			ev.sourceRuleOrMarkerId = rule.ruleId;
			ev.payloadValue = ( payloadVal != 0.0f ) ? payloadVal : rule.targetValue;
			ev.fadeDurationSec = rule.fadeDurationSec;
			ev.sourceTrackPositionCm = input.trackArcLengthCm;
			ev.shotTimeSec = clocks_.shotTimelineSec;
			ev.frameIndex = input.frameIndex;
			ev.direction = CueDirection::CameraToExternal;
			emitCue( ev, eventBus );
			return;
		}
		if ( rule.actionKind == TriggerActionKind::SwapLayerWeight ) {
			markTriggered();
			for ( size_t l = 0u; l < lanes_.size(); ++l ) {
				if ( lanes_[l].desc.laneId == rule.targetLaneOrCueId ) {
					setLaneWeight( static_cast<uint32_t>( l ), rule.targetValue, rule.durationSec );
				}
			}
			return;
		}
		if ( rule.actionKind == TriggerActionKind::SetFocusMode ) {
			markTriggered();
			if ( rule.focusModeTarget <= static_cast<uint8_t>( FocusAutomationMode::AutoScheimpflug3Point ) ) {
				focusMode_ = static_cast<FocusAutomationMode>( rule.focusModeTarget );
			}
			return;
		}

		// Check conflict policy BEFORE mutating rule runtime state or latched focus/speed state!
		bool hasActiveForRule = false;
		size_t existingIdx = 0u;
		for ( size_t i = 0u; i < activeActions_.size(); ++i ) {
			if ( activeActions_[i].active && activeActions_[i].ruleIndex == ruleIndex ) {
				hasActiveForRule = true;
				existingIdx = i;
				break;
			}
		}

		if ( hasActiveForRule ) {
			switch ( rule.conflictPolicy ) {
				case TriggerConflictPolicy::IgnoreIfActive:
					return;
				case TriggerConflictPolicy::Queue:
					if ( rs.queuedPendingCount < 8u ) {
						++rs.queuedPendingCount;
					}
					return;
				case TriggerConflictPolicy::Interrupt:
				case TriggerConflictPolicy::BlendAdditive:
					break;
			}
		}

		const bool replacingExisting =
			( hasActiveForRule && rule.conflictPolicy == TriggerConflictPolicy::Interrupt );
		if ( !replacingExisting && activeActions_.size() >= cfg_.capacities.maxActiveTriggerActions ) {
			return;
		}

		// Timed action (RackFocusPull, AdsrParamPulse, TrackSpeedRamp)
		ActiveTriggerAction act{};
		act.ruleIndex = ruleIndex;
		act.localAgeSec = 0.0f;
		act.payloadValue = payloadVal;
		act.active = true;

		if ( rule.actionKind == TriggerActionKind::RackFocusPull ) {
			act.totalDurationSec = std::max( rule.durationSec, 1e-4f );
			act.capturedStartValue = rule.useCurrentAsStart ? lastEvaluatedFocusM_ : rule.startValue;
			latchedRackFocusActive_ = false;
		} else if ( rule.actionKind == TriggerActionKind::AdsrParamPulse ) {
			act.totalDurationSec = std::max( rule.attackSec, 0.0f ) + std::max( rule.decaySec, 0.0f ) +
								   std::max( rule.durationSec, 0.0f ) + std::max( rule.releaseSec, 0.0f );
			act.totalDurationSec = std::max( act.totalDurationSec, 1e-4f );
			act.capturedStartValue = rule.startValue;
		} else if ( rule.actionKind == TriggerActionKind::TrackSpeedRamp ) {
			act.totalDurationSec = std::max( rule.durationSec, 1e-4f );
			act.capturedStartValue = rule.useCurrentAsStart ? lastEvaluatedSpeedMult_ : rule.startValue;
			latchedSpeedRampActive_ = false;
		}

		markTriggered();
		if ( replacingExisting ) {
			activeActions_[existingIdx] = act;
		} else {
			activeActions_.push_back( act );
		}
	}

	void processTriggerRulesAndActions( const AutomationFrameInput& input, float dtSec,
										engine::events::EventBus* eventBus ) noexcept {
		// Advance cooldowns and local ages on existing active actions first
		for ( size_t i = 0u; i < ruleStates_.size(); ++i ) {
			RuleRuntimeState& rs = ruleStates_[i];
			if ( rs.cooldownRemainingSec > 0.0f ) {
				rs.cooldownRemainingSec = std::max( rs.cooldownRemainingSec - dtSec, 0.0f );
			}
			if ( rs.hasEverTriggered ) {
				rs.lastTriggerAgeSec += dtSec;
			}
		}

		// Advance currently running actions and retire finished ones (promoting queued ones cleanly)
		size_t remainingActions = activeActions_.size();
		for ( size_t i = 0u; remainingActions > 0u; --remainingActions ) {
			ActiveTriggerAction& act = activeActions_[i];
			act.localAgeSec += dtSec;
			if ( act.localAgeSec >= act.totalDurationSec ) {
				const uint32_t finishedRuleIdx = act.ruleIndex;
				const AutomationTriggerRuleDesc& finishedRule = rules_[finishedRuleIdx];
				if ( finishedRule.actionKind == TriggerActionKind::RackFocusPull ) {
					latchedRackFocusActive_ = true;
					latchedRackFocusM_ = std::clamp( finishedRule.targetValue, 0.05f, 10000.0f );
					latchedRackFocusPriority_ = finishedRule.actionPriority;
					latchedRackFocusBlendMode_ = finishedRule.actionBlendMode;
					lastEvaluatedFocusM_ = latchedRackFocusM_;
				} else if ( finishedRule.actionKind == TriggerActionKind::TrackSpeedRamp ) {
					latchedSpeedRampActive_ = true;
					latchedSpeedRampMult_ = detail::clampCameraParam( CameraParamId::TrackSpeedMultiplier,
																	  finishedRule.targetValue );
					latchedSpeedRampPriority_ = finishedRule.actionPriority;
					latchedSpeedRampBlendMode_ = finishedRule.actionBlendMode;
					lastEvaluatedSpeedMult_ = latchedSpeedRampMult_;
				}
				activeActions_.erase( activeActions_.begin() + static_cast<ptrdiff_t>( i ) );

				RuleRuntimeState& rs = ruleStates_[finishedRuleIdx];
				if ( rs.queuedPendingCount > 0u ) {
					--rs.queuedPendingCount;
					launchTriggerAction( finishedRuleIdx, finishedRule.targetValue, input, eventBus );
				}
			} else {
				++i;
			}
		}

		// Evaluate all trigger rules for firing conditions
		for ( size_t rIdx = 0u; rIdx < rules_.size(); ++rIdx ) {
			const AutomationTriggerRuleDesc& rule = rules_[rIdx];
			RuleRuntimeState& rs = ruleStates_[rIdx];
			if ( !rule.enabled ) {
				continue;
			}
			if ( rule.oneShot && rs.firedOnce ) {
				continue;
			}
			if ( rs.cooldownRemainingSec > 0.0f ) {
				continue;
			}

			bool fired = false;
			float firedPayload = rule.targetValue;

			switch ( rule.triggerKind ) {
				case AutomationTriggerKind::OnEnterZone: {
					for ( size_t v = 0u; v < volumes_.size(); ++v ) {
						if ( volumes_[v].volumeId == rule.sourceId && volumeStates_[v].enteredThisStep ) {
							fired = true;
							break;
						}
					}
					break;
				}
				case AutomationTriggerKind::OnExitZone: {
					for ( size_t v = 0u; v < volumes_.size(); ++v ) {
						if ( volumes_[v].volumeId == rule.sourceId && volumeStates_[v].exitedThisStep ) {
							fired = true;
							break;
						}
					}
					break;
				}
				case AutomationTriggerKind::OnTrackMarker: {
					for ( size_t m = 0u; m < markers_.size(); ++m ) {
						if ( markers_[m].markerId == rule.sourceId && markerStates_[m].crossedThisStep ) {
							fired = true;
							firedPayload = markers_[m].payloadValue;
							break;
						}
					}
					break;
				}
				case AutomationTriggerKind::OnNamedEvent: {
					for ( const NamedEventSlot& ev : pendingNamedEvents_ ) {
						if ( ev.eventId == rule.sourceId ) {
							fired = true;
							firedPayload = ev.payloadValue;
							break;
						}
					}
					break;
				}
				case AutomationTriggerKind::OnCueReceived: {
					for ( const AutomationCueEvent& cue : incomingCues_ ) {
						if ( cue.cueId == rule.sourceId ) {
							fired = true;
							firedPayload = cue.payloadValue;
							break;
						}
					}
					break;
				}
				case AutomationTriggerKind::OnThresholdCross: {
					const double curV = resolveDriverDomainValue(
						rule.thresholdDomain, rule.sourceId, rule.thresholdEffectChannel,
						rule.thresholdLandmarkPosCm, input, clocks_, false );
					if ( !rs.thresholdInitialized ) {
						rs.prevThresholdVal = curV;
						rs.thresholdInitialized = true;
						break;
					}
					const double thresh = static_cast<double>( rule.thresholdValue );
					const double hyst = std::max( static_cast<double>( rule.hysteresis ), 0.0 );
					if ( !rs.thresholdArmed ) {
						if ( rule.triggerOnRisingEdge && curV <= thresh - hyst ) {
							rs.thresholdArmed = true;
						} else if ( !rule.triggerOnRisingEdge && curV >= thresh + hyst ) {
							rs.thresholdArmed = true;
						}
					}
					if ( rs.thresholdArmed ) {
						const bool crossed = rule.triggerOnRisingEdge
												 ? ( rs.prevThresholdVal < thresh && curV >= thresh )
												 : ( rs.prevThresholdVal > thresh && curV <= thresh );
						if ( crossed ) {
							rs.thresholdArmed = false;
							fired = true;
							firedPayload = static_cast<float>( curV );
						}
					}
					rs.prevThresholdVal = curV;
					break;
				}
			}

			if ( fired ) {
				launchTriggerAction( static_cast<uint32_t>( rIdx ), firedPayload, input, eventBus );
			}
		}

		// Drain one-frame incoming queues cleanly (0 heap allocs)
		incomingCues_.clear();
		pendingNamedEvents_.clear();
	}

	static void updateEffectBindingState( const EffectAutomationBindingDesc& b, EffectRuntimeState& st,
										  const CameraEffectInputState& fx, float dtSec ) noexcept {
		if ( !b.enabled ) {
			st.currentOutput = 0.0f;
			return;
		}
		const float safeDt = std::clamp( detail::sanitizeFinite( dtSec, 0.0f ), 0.0f, 0.25f );
		const float raw = detail::sanitizeFinite( fx.readChannel( b.channel, b.customChannelId ), 0.0f );
		const float target = detail::sanitizeFinite(
			evaluateEffectTransferCurve( b.transferCurve, raw, b.inputMin, b.inputMax, b.outputMin, b.outputMax,
										 b.curveExponent, b.kneeThreshold, b.kneeWidth ),
			0.0f );
		if ( !std::isfinite( st.envelope ) ) {
			st.envelope = target;
		}
		const float prevEnv = st.envelope;

		if ( !st.initialized || safeDt <= 0.0f ) {
			st.envelope = target;
			st.springPos = target;
			st.springVel = 0.0f;
			st.initialized = true;
		} else {
			const float tau = ( target > st.envelope ) ? std::max( b.attackTimeSec, 1e-5f )
													   : std::max( b.releaseTimeSec, 1e-5f );
			const float alpha = 1.0f - std::exp( -safeDt / tau );
			st.envelope += ( target - st.envelope ) * alpha;
		}

		float outVal = st.envelope;
		if ( b.enableSpringRecoil && safeDt > 0.0f ) {
			if ( !std::isfinite( st.springPos ) || !std::isfinite( st.springVel ) ) {
				st.springPos = st.envelope;
				st.springVel = 0.0f;
			}
			const float wn = std::clamp( detail::sanitizeFinite( b.springOmega, 18.0f ), 0.5f, 200.0f );
			const float zeta = std::clamp( detail::sanitizeFinite( b.springDamping, 0.45f ), 0.05f, 2.5f );
			const float gain = detail::sanitizeFinite( b.recoilImpulseGain, 0.0f );
			const float risingDelta = std::max( st.envelope - prevEnv, 0.0f );
			if ( risingDelta > 1e-6f && std::abs( gain ) > 1e-6f ) {
				st.springVel += risingDelta * gain * std::max( wn, 1.0f );
			}
			const float rawSteps = std::clamp( std::ceil( safeDt * wn * 4.0f ), 1.0f, 16.0f );
			const uint32_t substeps = static_cast<uint32_t>( rawSteps );
			const float h = safeDt / static_cast<float>( substeps );
			const float wn2h = wn * wn * h;
			const float denom = 1.0f + 2.0f * zeta * wn * h + wn2h * h;
			for ( uint32_t s = 0u; s < substeps; ++s ) {
				st.springVel = ( st.springVel + wn2h * ( st.envelope - st.springPos ) ) / denom;
				st.springPos += st.springVel * h;
			}
			if ( !std::isfinite( st.springPos ) || !std::isfinite( st.springVel ) ) {
				st.springPos = st.envelope;
				st.springVel = 0.0f;
			}
			outVal = st.springPos;
		}

		if ( b.enablePulseOscillator && std::abs( b.pulseAmplitude ) > 1e-6f ) {
			const float freqHz =
				std::max( raw * detail::sanitizeFinite( b.pulseRateScaleHzPerUnit, 0.0f ), 0.0f );
			if ( safeDt > 0.0f ) {
				st.pulsePhaseRad =
					std::fmod( st.pulsePhaseRad + 2.0f * kAutoPiF * freqHz * safeDt, 2.0f * kAutoPiF );
				if ( !std::isfinite( st.pulsePhaseRad ) ) {
					st.pulsePhaseRad = 0.0f;
				}
			}
			const float normScale =
				std::clamp( ( raw - b.inputMin ) / std::max( b.inputMax - b.inputMin, 1e-6f ), 0.0f, 1.0f );
			outVal += b.pulseAmplitude * std::max( normScale, 0.1f ) * std::sin( st.pulsePhaseRad );
		}

		st.currentOutput = detail::sanitizeFinite( outVal, 0.0f );
	}

	static void applySingleParamContributions( std::span<ParamContribution> items, CameraParamId paramId,
											   float& ioValue ) noexcept {
		if ( items.empty() ) {
			return;
		}
		std::sort( items.begin(), items.end(), []( const ParamContribution& a, const ParamContribution& b ) {
			if ( a.priority != b.priority ) {
				return a.priority < b.priority;
			}
			return a.orderKey < b.orderKey;
		} );

		const CameraParamTraits traits = cameraParamTraits( paramId );

		for ( size_t i = 0u; i < items.size(); ) {
			if ( items[i].blendMode == AutomationBlendMode::PriorityWeighted ) {
				size_t runEnd = i;
				int32_t maxPrio = std::numeric_limits<int32_t>::min();
				bool anyValid = false;
				while ( runEnd < items.size() &&
						items[runEnd].blendMode == AutomationBlendMode::PriorityWeighted ) {
					const float w = std::clamp( items[runEnd].weight, 0.0f, 1.0f );
					if ( w > 1e-6f && std::isfinite( items[runEnd].value ) ) {
						maxPrio = std::max( maxPrio, items[runEnd].priority );
						anyValid = true;
					}
					++runEnd;
				}
				if ( anyValid ) {
					double pwWeightedSum = 0.0;
					double pwWeightDenom = 0.0;
					float pwRawWeightSum = 0.0f;
					for ( size_t j = i; j < runEnd; ++j ) {
						const ParamContribution& c = items[j];
						const float w = std::clamp( c.weight, 0.0f, 1.0f );
						if ( w <= 1e-6f || !std::isfinite( c.value ) ) {
							continue;
						}
						const double prioDelta =
							static_cast<double>( c.priority ) - static_cast<double>( maxPrio );
						const double prioScale = std::exp2( std::clamp( prioDelta, -32.0, 0.0 ) * 0.25 );
						const double effW = static_cast<double>( w ) * prioScale;
						double spaceVal = static_cast<double>( c.value );
						if ( traits.blendInDiopters ) {
							spaceVal = 1.0 / std::max( static_cast<double>( c.value ), 0.05 );
						} else if ( traits.blendInLogStops ) {
							spaceVal = std::log2( std::max( static_cast<double>( c.value ), 1e-4 ) );
						}
						pwWeightedSum += spaceVal * effW;
						pwWeightDenom += effW;
						pwRawWeightSum += w;
					}
					if ( pwWeightDenom > 1e-12 ) {
						const double avgSpace = pwWeightedSum / pwWeightDenom;
						float avgVal = static_cast<float>( avgSpace );
						if ( traits.blendInDiopters ) {
							avgVal = static_cast<float>( 1.0 / std::max( avgSpace, 1e-5 ) );
						} else if ( traits.blendInLogStops ) {
							avgVal = static_cast<float>( std::exp2( avgSpace ) );
						}
						const float blendW = std::clamp( pwRawWeightSum, 0.0f, 1.0f );
						ioValue = detail::blendCameraParamValue( paramId, ioValue, avgVal, blendW );
					}
				}
				i = runEnd;
				continue;
			}

			const ParamContribution& c = items[i++];
			const float w = std::clamp( c.weight, 0.0f, 1.0f );
			if ( w <= 1e-6f || !std::isfinite( c.value ) ) {
				continue;
			}

			switch ( c.blendMode ) {
				case AutomationBlendMode::Override:
					ioValue = detail::blendCameraParamValue( paramId, ioValue, c.value, w );
					break;
				case AutomationBlendMode::Additive:
					ioValue += c.value * w;
					break;
				case AutomationBlendMode::Multiply:
					ioValue *= ( 1.0f + ( c.value - 1.0f ) * w );
					break;
				case AutomationBlendMode::Min: {
					const float target = std::min( ioValue, c.value );
					ioValue += ( target - ioValue ) * w;
					break;
				}
				case AutomationBlendMode::Max: {
					const float target = std::max( ioValue, c.value );
					ioValue += ( target - ioValue ) * w;
					break;
				}
				case AutomationBlendMode::PriorityWeighted:
					break;
			}
		}
		ioValue = detail::clampCameraParam( paramId, ioValue );
	}

	static void applyContributions( std::vector<ParamContribution>& items,
									std::array<float, kCameraParamCount>& ioParams ) noexcept {
		if ( items.empty() ) {
			return;
		}
		// Zero-allocation introsort grouped by (param, priority, orderKey)
		std::sort( items.begin(), items.end(), []( const ParamContribution& a, const ParamContribution& b ) {
			if ( a.param != b.param ) {
				return static_cast<uint8_t>( a.param ) < static_cast<uint8_t>( b.param );
			}
			if ( a.priority != b.priority ) {
				return a.priority < b.priority;
			}
			return a.orderKey < b.orderKey;
		} );

		size_t start = 0u;
		while ( start < items.size() ) {
			const CameraParamId p = items[start].param;
			size_t end = start + 1u;
			while ( end < items.size() && items[end].param == p ) {
				++end;
			}
			const size_t pIdx = static_cast<size_t>( p );
			if ( pIdx < kCameraParamCount ) {
				applySingleParamContributions(
					std::span<ParamContribution>( items.data() + start, end - start ), p, ioParams[pIdx] );
			}
			start = end;
		}
	}

	void runCoupledSolvers( AutomatedCameraRigState& out, const AutomationFrameInput& input, float dtSec,
							bool stateless ) noexcept {
		// 1. Multi-Mode Cinema Focus Suite FIRST so Dolly-Zoom sees the frame's solved finalFocusM!
		const float preFocusAperture = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
		const float curveFocusM = out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )];
		float targetFocusM = curveFocusM;

		switch ( focusMode_ ) {
			case FocusAutomationMode::ManualOrCurve:
				afState_ = AfTrackingState::Unlocked;
				break;
			case FocusAutomationMode::ProgrammedRackFocus: {
				afState_ = AfTrackingState::Unlocked;
				if ( programmedRack_.active ) {
					if ( !stateless && dtSec > 0.0f ) {
						programmedRack_.elapsedSec =
							std::min( programmedRack_.elapsedSec + dtSec, programmedRack_.durationSec );
					}
					const float u =
						std::clamp( programmedRack_.elapsedSec / std::max( programmedRack_.durationSec, 1e-4f ),
									0.0f, 1.0f );
					const float s = detail::quinticSmoothstep01( u );
					const float d0 = 1.0f / std::max( programmedRack_.startDistM, 0.05f );
					const float d1 = 1.0f / std::max( programmedRack_.targetDistM, 0.05f );
					targetFocusM = 1.0f / std::max( d0 + ( d1 - d0 ) * s, 1e-5f );
				}
				break;
			}
			case FocusAutomationMode::ContinuousSubjectAF: {
				if ( !input.hasSubject ) {
					afState_ = AfTrackingState::Unlocked;
					targetFocusM = curveFocusM;
					break;
				}
				const simd_float3 predPosCm =
					input.subjectPosCm + input.subjectVelCmPerSec * std::max( afDesc_.predictiveLeadSec, 0.0f );
				const float predDistM = std::max( simd_length( predPosCm - input.cameraPosCm ) * 0.01f, 0.05f );
				const bool depthSpikeOccluded = ( input.measuredDepthSensorM > 0.05f ) &&
												( std::abs( input.measuredDepthSensorM - predDistM ) >
												  afDesc_.occlusionDepthJumpThresholdM );
				const bool occludedNow = input.subjectOccluded || depthSpikeOccluded;

				if ( !occludedNow ) {
					const bool initialAcquire = ( afState_ == AfTrackingState::Unlocked );
					afState_ = AfTrackingState::LockedOnSubject;
					afOcclusionTimerSec_ = 0.0f;
					afLastValidDistM_ = predDistM;
					const float desiredDiopter = 1.0f / predDistM;
					if ( !initialAcquire && dtSec > 0.0f ) {
						const float alpha = 1.0f - std::exp( -std::max( afDesc_.trackingOmega, 0.5f ) * dtSec );
						afTrackedDiopter_ += ( desiredDiopter - afTrackedDiopter_ ) * alpha;
					} else {
						afTrackedDiopter_ = desiredDiopter;
					}
					targetFocusM = 1.0f / std::max( afTrackedDiopter_, 1e-4f );
				} else {
					if ( afState_ == AfTrackingState::LockedOnSubject ||
						 afState_ == AfTrackingState::Unlocked ) {
						afLastValidDistM_ =
							( afState_ == AfTrackingState::Unlocked )
								? std::clamp( curveFocusM, 0.05f, 10000.0f )
								: std::clamp( 1.0f / std::max( afTrackedDiopter_, 1e-4f ), 0.05f, 10000.0f );
						afState_ = AfTrackingState::OcclusionGraceHold;
						afOcclusionTimerSec_ = 0.0f;
					}
					afOcclusionTimerSec_ += dtSec;
					if ( afOcclusionTimerSec_ <= afDesc_.occlusionGraceHoldSec ) {
						afState_ = AfTrackingState::OcclusionGraceHold;
						targetFocusM = std::max( afLastValidDistM_, 0.05f );
					} else {
						if ( afState_ != AfTrackingState::HandoffToSpline ) {
							afState_ = AfTrackingState::HandoffToSpline;
							afHandoffStartDiopter_ = 1.0f / std::max( afLastValidDistM_, 0.05f );
							afHandoffElapsedSec_ = 0.0f;
						}
						afHandoffElapsedSec_ += dtSec;
						const float u = std::clamp( afHandoffElapsedSec_ /
														std::max( afDesc_.splineHandoffDurationSec, 0.01f ),
													0.0f, 1.0f );
						const float s = detail::quinticSmoothstep01( u );
						const float splineD = 1.0f / std::max( curveFocusM, 0.05f );
						afTrackedDiopter_ = afHandoffStartDiopter_ + ( splineD - afHandoffStartDiopter_ ) * s;
						targetFocusM = 1.0f / std::max( afTrackedDiopter_, 1e-4f );
					}
				}
				break;
			}
			case FocusAutomationMode::DualSubjectSplitFocus: {
				afState_ = AfTrackingState::Unlocked;
				if ( input.hasDualSubjects ) {
					const float fMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
					out.dualFocusResult = solveDualSubjectSplitFocus(
						input.nearSubjectDistanceM, input.farSubjectDistanceM, fMm, input.permissibleCocMm );
					targetFocusM = out.dualFocusResult.optimalFocusDistanceM;
					float& ap = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
					ap = detail::clampCameraParam( CameraParamId::ApertureFStop,
												   std::max( ap, out.dualFocusResult.requiredApertureFStop ) );
				}
				break;
			}
			case FocusAutomationMode::AutoScheimpflug3Point: {
				afState_ = AfTrackingState::Unlocked;
				if ( input.hasScheimpflugThreePoints ) {
					const float fMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
					const float fStop = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
					out.scheimpflugResult = solveAutoScheimpflugThreePoints(
						input.scheimpflugPointsCameraM[0], input.scheimpflugPointsCameraM[1],
						input.scheimpflugPointsCameraM[2], fMm, fStop, input.sensorWidthMm,
						input.sensorHeightMm, cfg_.scheimpflug.maxTiltDeg, cfg_.scheimpflug.maxSwingDeg,
						cfg_.scheimpflug.minDeterminant );
					if ( out.scheimpflugResult.valid ) {
						targetFocusM = out.scheimpflugResult.focusDistanceM;
						out.params[static_cast<size_t>( CameraParamId::ScheimpflugTiltDeg )] =
							out.scheimpflugResult.tiltDeg;
						out.params[static_cast<size_t>( CameraParamId::ScheimpflugSwingDeg )] =
							out.scheimpflugResult.swingDeg;
					}
				}
				break;
			}
		}

		// Analytical exact modes (Split-Focus, 3-Point Scheimpflug) bypass servo lag so CoC stays exact.
		float finalFocusM = ( !stateless && focusServo_.desc().enableServoDynamics &&
							  focusMode_ != FocusAutomationMode::DualSubjectSplitFocus &&
							  focusMode_ != FocusAutomationMode::AutoScheimpflug3Point )
								? focusServo_.stepToTargetDistanceM( targetFocusM, dtSec )
								: detail::clampCameraParam( CameraParamId::FocusDistanceM, targetFocusM );

		out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] = finalFocusM;

		// 2. Dolly-Zoom (Vertigo) Automatic Solver using the frame's solved finalFocusM!
		bool dollyZoomCompensatedBreathing = false;
		if ( dollyZoom_.enabled && input.hasSubject ) {
			const float subjDistM = computeSubjectDistanceM( input, dollyZoom_.useAxialCameraDepth );
			const float breathCoeff = focusServo_.desc().focusBreathingCoeff;
			out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )] =
				solveDollyZoomFocalLengthMm( dollyZoom_, subjDistM, finalFocusM, breathCoeff );
			dollyZoomCompensatedBreathing = dollyZoom_.compensateFocusBreathing && ( breathCoeff > 1e-7f );

			// If Dolly-Zoom updated focal length while in focal-dependent analytical focus modes, re-sync
			// aperture / tilt / swing to match the new focal length!
			const float updatedFMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
			if ( focusMode_ == FocusAutomationMode::DualSubjectSplitFocus && input.hasDualSubjects ) {
				out.dualFocusResult = solveDualSubjectSplitFocus(
					input.nearSubjectDistanceM, input.farSubjectDistanceM, updatedFMm, input.permissibleCocMm );
				finalFocusM = detail::clampCameraParam( CameraParamId::FocusDistanceM,
														out.dualFocusResult.optimalFocusDistanceM );
				out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] = finalFocusM;
				float& ap = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
				ap = detail::clampCameraParam(
					CameraParamId::ApertureFStop,
					std::max( preFocusAperture, out.dualFocusResult.requiredApertureFStop ) );
			} else if ( focusMode_ == FocusAutomationMode::AutoScheimpflug3Point &&
						input.hasScheimpflugThreePoints ) {
				out.scheimpflugResult = solveAutoScheimpflugThreePoints(
					input.scheimpflugPointsCameraM[0], input.scheimpflugPointsCameraM[1],
					input.scheimpflugPointsCameraM[2], updatedFMm, preFocusAperture, input.sensorWidthMm,
					input.sensorHeightMm, cfg_.scheimpflug.maxTiltDeg, cfg_.scheimpflug.maxSwingDeg,
					cfg_.scheimpflug.minDeterminant );
				if ( out.scheimpflugResult.valid ) {
					finalFocusM = detail::clampCameraParam( CameraParamId::FocusDistanceM,
															out.scheimpflugResult.focusDistanceM );
					out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] = finalFocusM;
					out.params[static_cast<size_t>( CameraParamId::ScheimpflugTiltDeg )] =
						out.scheimpflugResult.tiltDeg;
					out.params[static_cast<size_t>( CameraParamId::ScheimpflugSwingDeg )] =
						out.scheimpflugResult.swingDeg;
				}
			}
		}

		lastEvaluatedFocusM_ = finalFocusM;
		out.afState = afState_;
		out.focusGearAngleDeg = focusServo_.barrelAngleDeg();
		out.focusGearVelocityDegPerSec = focusServo_.gearVelocityDegPerSec();

		finalizeRigState( out, input, dtSec, stateless, dollyZoomCompensatedBreathing );
	}

	void finalizeRigState( AutomatedCameraRigState& out, const AutomationFrameInput& input, float /*dtSec*/,
						   bool /*stateless*/, bool breathingAlreadyCompensated = false ) noexcept {
		// Apply focus-breathing calculation & optional single-pass breathing compensation
		float& nominalFocalMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
		const float focusM = out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )];
		const float breathCoeff = focusServo_.desc().focusBreathingCoeff;
		if ( !breathingAlreadyCompensated && focusServo_.desc().compensateFocusBreathing &&
			 breathCoeff > 1e-7f ) {
			const float desiredEff = nominalFocalMm;
			nominalFocalMm = solveBreathingCompensatedFocalMm(
				desiredEff, focusM, breathCoeff, dollyZoom_.minFocalLengthMm, dollyZoom_.maxFocalLengthMm );
		}
		out.effectiveFocalLengthMm = computeEffectiveFocalWithBreathing( nominalFocalMm, focusM, breathCoeff );

		// 3. EV-Locked Constant-Exposure Coupling
		const float tau = ( input.opticalTransmission > 0.0f ) ? input.opticalTransmission
															   : exposureLock_.opticalTransmission;
		const float fps = ( input.frameRateFps > 0.0f ) ? input.frameRateFps : exposureLock_.frameRateFps;

		if ( exposureLock_.enabled ) {
			ExposureLockDesc effLock = exposureLock_;
			effLock.opticalTransmission = tau;
			effLock.frameRateFps = fps;
			applyExposureLockCoupling( effLock, out.params[static_cast<size_t>( CameraParamId::ApertureFStop )],
									   out.params[static_cast<size_t>( CameraParamId::ExposureBiasEv )],
									   out.params[static_cast<size_t>( CameraParamId::IsoSensitivity )],
									   out.params[static_cast<size_t>( CameraParamId::VariableNdStops )],
									   out.params[static_cast<size_t>( CameraParamId::ShutterAngleDeg )],
									   out.computedEv100, out.evLockResidualStops );
		} else {
			out.computedEv100 =
				computeRigEv100( out.params[static_cast<size_t>( CameraParamId::ApertureFStop )], tau,
								 out.params[static_cast<size_t>( CameraParamId::ShutterAngleDeg )], fps,
								 out.params[static_cast<size_t>( CameraParamId::IsoSensitivity )],
								 out.params[static_cast<size_t>( CameraParamId::VariableNdStops )],
								 out.params[static_cast<size_t>( CameraParamId::ExposureBiasEv )] );
			out.evLockResidualStops = 0.0f;
		}

		for ( size_t i = 0u; i < kCameraParamCount; ++i ) {
			out.params[i] = detail::clampCameraParam( static_cast<CameraParamId>( i ), out.params[i] );
		}
		out.syncNamedFieldsFromParams( tau );
	}

	void runCoupledSolversConst( AutomatedCameraRigState& out, const AutomationFrameInput& input,
								 const TemporalClockState& scrubClock ) const noexcept {
		// 1. Analytical Focus Suite first so Dolly-Zoom sees the frame's solved focus distance!
		const float preFocusAperture = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
		if ( focusMode_ == FocusAutomationMode::DualSubjectSplitFocus && input.hasDualSubjects ) {
			const float fMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
			out.dualFocusResult = solveDualSubjectSplitFocus(
				input.nearSubjectDistanceM, input.farSubjectDistanceM, fMm, input.permissibleCocMm );
			out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] =
				out.dualFocusResult.optimalFocusDistanceM;
			float& ap = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
			ap = detail::clampCameraParam( CameraParamId::ApertureFStop,
										   std::max( ap, out.dualFocusResult.requiredApertureFStop ) );
		} else if ( focusMode_ == FocusAutomationMode::AutoScheimpflug3Point &&
					input.hasScheimpflugThreePoints ) {
			const float fMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
			const float fStop = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
			out.scheimpflugResult = solveAutoScheimpflugThreePoints(
				input.scheimpflugPointsCameraM[0], input.scheimpflugPointsCameraM[1],
				input.scheimpflugPointsCameraM[2], fMm, fStop, input.sensorWidthMm, input.sensorHeightMm,
				cfg_.scheimpflug.maxTiltDeg, cfg_.scheimpflug.maxSwingDeg, cfg_.scheimpflug.minDeterminant );
			if ( out.scheimpflugResult.valid ) {
				out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] =
					out.scheimpflugResult.focusDistanceM;
				out.params[static_cast<size_t>( CameraParamId::ScheimpflugTiltDeg )] =
					out.scheimpflugResult.tiltDeg;
				out.params[static_cast<size_t>( CameraParamId::ScheimpflugSwingDeg )] =
					out.scheimpflugResult.swingDeg;
			}
		}

		// 2. Dolly-Zoom using solved focus distance (single breathing compensation pass)
		bool dollyZoomCompensatedBreathing = false;
		if ( dollyZoom_.enabled && input.hasSubject ) {
			const float subjDistM = computeSubjectDistanceM( input, dollyZoom_.useAxialCameraDepth );
			const float focusM = out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )];
			const float breathCoeff = focusServo_.desc().focusBreathingCoeff;
			out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )] =
				solveDollyZoomFocalLengthMm( dollyZoom_, subjDistM, focusM, breathCoeff );
			dollyZoomCompensatedBreathing = dollyZoom_.compensateFocusBreathing && ( breathCoeff > 1e-7f );

			const float updatedFMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
			if ( focusMode_ == FocusAutomationMode::DualSubjectSplitFocus && input.hasDualSubjects ) {
				out.dualFocusResult = solveDualSubjectSplitFocus(
					input.nearSubjectDistanceM, input.farSubjectDistanceM, updatedFMm, input.permissibleCocMm );
				out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] =
					out.dualFocusResult.optimalFocusDistanceM;
				float& ap = out.params[static_cast<size_t>( CameraParamId::ApertureFStop )];
				ap = detail::clampCameraParam(
					CameraParamId::ApertureFStop,
					std::max( preFocusAperture, out.dualFocusResult.requiredApertureFStop ) );
			} else if ( focusMode_ == FocusAutomationMode::AutoScheimpflug3Point &&
						input.hasScheimpflugThreePoints ) {
				out.scheimpflugResult = solveAutoScheimpflugThreePoints(
					input.scheimpflugPointsCameraM[0], input.scheimpflugPointsCameraM[1],
					input.scheimpflugPointsCameraM[2], updatedFMm, preFocusAperture, input.sensorWidthMm,
					input.sensorHeightMm, cfg_.scheimpflug.maxTiltDeg, cfg_.scheimpflug.maxSwingDeg,
					cfg_.scheimpflug.minDeterminant );
				if ( out.scheimpflugResult.valid ) {
					out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )] =
						out.scheimpflugResult.focusDistanceM;
					out.params[static_cast<size_t>( CameraParamId::ScheimpflugTiltDeg )] =
						out.scheimpflugResult.tiltDeg;
					out.params[static_cast<size_t>( CameraParamId::ScheimpflugSwingDeg )] =
						out.scheimpflugResult.swingDeg;
				}
			}
		}

		finalizeRigStateConst( out, input, scrubClock, dollyZoomCompensatedBreathing );
	}

	void finalizeRigStateConst( AutomatedCameraRigState& out, const AutomationFrameInput& input,
								const TemporalClockState& scrubClock,
								bool breathingAlreadyCompensated = false ) const noexcept {
		float& nominalFocalMm = out.params[static_cast<size_t>( CameraParamId::FocalLengthMm )];
		const float focusM = out.params[static_cast<size_t>( CameraParamId::FocusDistanceM )];
		const float breathCoeff = focusServo_.desc().focusBreathingCoeff;
		if ( !breathingAlreadyCompensated && focusServo_.desc().compensateFocusBreathing &&
			 breathCoeff > 1e-7f ) {
			const float desiredEff = nominalFocalMm;
			nominalFocalMm = solveBreathingCompensatedFocalMm(
				desiredEff, focusM, breathCoeff, dollyZoom_.minFocalLengthMm, dollyZoom_.maxFocalLengthMm );
		}
		out.effectiveFocalLengthMm = computeEffectiveFocalWithBreathing( nominalFocalMm, focusM, breathCoeff );

		const float tau = ( input.opticalTransmission > 0.0f ) ? input.opticalTransmission
															   : exposureLock_.opticalTransmission;
		const float fps = ( input.frameRateFps > 0.0f ) ? input.frameRateFps : exposureLock_.frameRateFps;

		if ( exposureLock_.enabled ) {
			ExposureLockDesc effLock = exposureLock_;
			effLock.opticalTransmission = tau;
			effLock.frameRateFps = fps;
			applyExposureLockCoupling( effLock, out.params[static_cast<size_t>( CameraParamId::ApertureFStop )],
									   out.params[static_cast<size_t>( CameraParamId::ExposureBiasEv )],
									   out.params[static_cast<size_t>( CameraParamId::IsoSensitivity )],
									   out.params[static_cast<size_t>( CameraParamId::VariableNdStops )],
									   out.params[static_cast<size_t>( CameraParamId::ShutterAngleDeg )],
									   out.computedEv100, out.evLockResidualStops );
		} else {
			out.computedEv100 =
				computeRigEv100( out.params[static_cast<size_t>( CameraParamId::ApertureFStop )], tau,
								 out.params[static_cast<size_t>( CameraParamId::ShutterAngleDeg )], fps,
								 out.params[static_cast<size_t>( CameraParamId::IsoSensitivity )],
								 out.params[static_cast<size_t>( CameraParamId::VariableNdStops )],
								 out.params[static_cast<size_t>( CameraParamId::ExposureBiasEv )] );
			out.evLockResidualStops = 0.0f;
		}

		for ( size_t i = 0u; i < kCameraParamCount; ++i ) {
			out.params[i] = detail::clampCameraParam( static_cast<CameraParamId>( i ), out.params[i] );
		}
		out.syncNamedFieldsFromParams( tau );
		out.focusGearAngleDeg = focusServo_.distanceMToBarrelDeg( out.focusDistanceM );
		out.focusGearVelocityDegPerSec = 0.0f;
		out.afState = AfTrackingState::Unlocked;
		out.evaluatedShotTimeSec = scrubClock.shotTimelineSec;
		out.evaluatedWorldTimeOfDayHours = scrubClock.worldTimeOfDayHours;
		out.evaluatedMusicalBeatPhase = scrubClock.musicalBeatPhase;
	}

	CameraTrackAutomationConfig cfg_{};
	bool enabled_ = true;
	std::array<float, kCameraParamCount> baseParams_ = makeDefaultCameraParams();

	TemporalClockState clocks_{};
	FocusAutomationMode focusMode_ = FocusAutomationMode::ManualOrCurve;
	PrestonFocusServo focusServo_{};
	ContinuousAfDesc afDesc_{};
	DollyZoomDesc dollyZoom_{};
	ExposureLockDesc exposureLock_{};

	AfTrackingState afState_ = AfTrackingState::Unlocked;
	float afOcclusionTimerSec_ = 0.0f;
	float afLastValidDistM_ = 3.5f;
	float afTrackedDiopter_ = 1.0f / 3.5f;
	float afHandoffStartDiopter_ = 1.0f / 3.5f;
	float afHandoffElapsedSec_ = 0.0f;
	ProgrammedRackState programmedRack_{};
	bool latchedRackFocusActive_ = false;
	float latchedRackFocusM_ = 3.5f;
	int32_t latchedRackFocusPriority_ = 100;
	AutomationBlendMode latchedRackFocusBlendMode_ = AutomationBlendMode::Override;
	bool latchedSpeedRampActive_ = false;
	float latchedSpeedRampMult_ = 1.0f;
	int32_t latchedSpeedRampPriority_ = 100;
	AutomationBlendMode latchedSpeedRampBlendMode_ = AutomationBlendMode::Override;
	float lastEvaluatedFocusM_ = 3.5f;
	float lastEvaluatedSpeedMult_ = 1.0f;

	std::vector<AutomationCurveLane> lanes_{};
	std::vector<SpatialAutomationVolumeDesc> volumes_{};
	std::vector<VolumeRuntimeState> volumeStates_{};
	std::vector<SpatialTrackMarkerDesc> markers_{};
	std::vector<MarkerRuntimeState> markerStates_{};
	std::vector<AutomationTriggerRuleDesc> rules_{};
	std::vector<RuleRuntimeState> ruleStates_{};
	std::vector<ActiveTriggerAction> activeActions_{};
	std::vector<EffectAutomationBindingDesc> effectBindings_{};
	std::vector<EffectRuntimeState> effectStates_{};

	std::vector<ParamContribution> contribScratch_{};
	std::vector<AutomationCueEvent> emittedCues_{};
	std::vector<AutomationCueEvent> incomingCues_{};
	std::vector<NamedEventSlot> pendingNamedEvents_{};

	CueCallback cueCb_ = nullptr;
	void* cueCtx_ = nullptr;
};

} // namespace engine::camera::tracks
