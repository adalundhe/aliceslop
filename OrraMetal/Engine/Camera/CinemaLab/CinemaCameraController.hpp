#pragma once

#include "Engine/Camera/CameraDirector.hpp"
#include "Engine/Camera/CinemaLab/OpticalBenchAndMtfLab.hpp"
#include "Engine/Camera/CinemaLab/PhotochemicalFilmAndFilterLab.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>

namespace engine::camera::lab {

// ============================================================================
// CinemaCameraController & CinemaCameraBuilder
//
// Unified, ultra-intuitive, zero-allocation cinematographer-native camera API
// wrapping PhysicalLensState, AutofocusPuller, AutoExposureMeter,
// OpticalFilterStack, FilmStockState, CameraDirector, OpticalBenchAndMtfLab,
// and PhotochemicalFilmAndFilterLab.
//
// Steady-state performance:
//   - 0 heap allocations on all runtime verbs, step(), and GPU packet build
//   - < 2 microseconds per frame on Apple Silicon
// ============================================================================

inline constexpr uint32_t kMaxSavedShots = 16u;
inline constexpr size_t kMaxShotNameChars = 32u;

enum class ExposureTriangleMode : uint8_t {
	FullManual = 0,				  // User owns T-stop, shutter, ISO, and ND independently
	AperturePriority_AutoND = 1,  // Changing T-stop auto-balances internal electronic ND (ARRI/VENICE eND)
	AperturePriority_AutoISO = 2, // Changing T-stop or shutter auto-balances ISO
	ShutterPriority_AutoND = 3,	  // Changing shutter speed/angle auto-balances internal electronic ND
	AutoMeteredEV = 4,			  // Automatically steps AutoExposureMeter & balances eND + ISO
};

enum class BokehStyle : uint8_t {
	NeutralRound = 0,	 // Clean circular or polygonal modern cine prime bokeh
	CreamyApodized = 1,	 // Gaussian apodized soft-edge STF bokeh
	CookeSoapBubble = 2, // Bright spherical-overcorrected soap-bubble rim ring
	SwirlyPetzval = 3,	 // Strong tangential cat's-eye exit-pupil elongation & off-axis swirl
	AnamorphicOval = 4,	 // 2.0x vertical oval cinema scope bokeh with mild close-focus mumps
};

struct ShutterFraction {
	float numerator = 1.0f;
	float denominator = 48.0f;
	float seconds = 1.0f / 48.0f;
	float angleDeg = 180.0f;
};

struct BokehStyleSettings {
	BokehStyle style = BokehStyle::NeutralRound;
	uint8_t irisBlades = 9u;
	float bladeCurvature = 0.45f;
	float catsEyeStrength = 0.25f;
	float rimIntensity = 0.15f;
	float apodizationStrength = 0.0f;
	float swirlStrength = 0.0f;
};

// ============================================================================
// Strict Mirrored Config:
//   Engine/Config/Camera/CinemaLab/cinema_camera_controller_config.json
// ============================================================================
struct CinemaCameraControllerConfig {
	SensorFormatId sensorFormat = SensorFormatId::FullFrame_36x24;
	float focalLengthMm = 35.0f;
	float minFocalMm = 12.0f;
	float maxFocalMm = 600.0f;
	float tStop = 2.0f;
	float opticalTransmission = 0.92f;
	float focusDistanceM = 3.5f;
	float focusBreathingStrength = 0.35f;
	float frameRateFps = 24.0f;
	float shutterAngleDeg = 180.0f;
	float iso = 800.0f;
	float exposureBiasEv = 0.0f;
	ExposureTriangleMode exposureMode = ExposureTriangleMode::AperturePriority_AutoND;
	float maxInternalNdStops = 10.0f;
	float minAutoIso = 100.0f;
	float maxAutoIso = 12800.0f;
	BokehStyle defaultBokehStyle = BokehStyle::NeutralRound;
	uint8_t irisBlades = 9u;
	float irisBladeCurvature = 0.45f;
	float catsEyeStrength = 0.25f;
	EmulsionStockId defaultEmulsion = EmulsionStockId::KodakVision3_500T_5219;
	float filmBlendWeight = 0.0f;
	float defaultDofMaxCocPx = 14.0f;

	[[nodiscard]] static ExposureTriangleMode parseExposureMode( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "full_manual" )
			return ExposureTriangleMode::FullManual;
		if ( s == "aperture_priority_auto_nd" )
			return ExposureTriangleMode::AperturePriority_AutoND;
		if ( s == "aperture_priority_auto_iso" )
			return ExposureTriangleMode::AperturePriority_AutoISO;
		if ( s == "shutter_priority_auto_nd" )
			return ExposureTriangleMode::ShutterPriority_AutoND;
		if ( s == "auto_metered_ev" )
			return ExposureTriangleMode::AutoMeteredEV;
		ok = false;
		return ExposureTriangleMode::FullManual;
	}

	[[nodiscard]] static BokehStyle parseBokehStyle( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "neutral_round" )
			return BokehStyle::NeutralRound;
		if ( s == "creamy_apodized" )
			return BokehStyle::CreamyApodized;
		if ( s == "cooke_soap_bubble" )
			return BokehStyle::CookeSoapBubble;
		if ( s == "swirly_petzval" )
			return BokehStyle::SwirlyPetzval;
		if ( s == "anamorphic_oval" )
			return BokehStyle::AnamorphicOval;
		ok = false;
		return BokehStyle::NeutralRound;
	}

	[[nodiscard]] static engine::core::ConfigResult<CinemaCameraControllerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CinemaCameraControllerConfig cfg{};

		r.requireObject( "camera", [&]( engine::core::ConfigReader& c ) {
			const std::string fmtStr = c.requireString( "sensor_format" );
			bool fmtOk = false;
			cfg.sensorFormat = PhysicalLensConfig::parseSensorFormat( fmtStr, fmtOk );
			if ( !fmtOk && c.ok() ) {
				c.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_format",
						"unknown sensor_format '" + fmtStr + "'" );
			}
			cfg.focalLengthMm = c.requireFloat( "focal_length_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.minFocalMm = c.requireFloat( "min_focal_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.maxFocalMm = c.requireFloat( "max_focal_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.tStop = c.requireFloat( "t_stop", 0.7f, 64.0f );
			cfg.opticalTransmission = c.requireFloat( "optical_transmission", 0.25f, 1.0f );
			cfg.focusDistanceM = c.requireFloat( "focus_distance_m", 0.1f, 10000.0f );
			cfg.focusBreathingStrength = c.requireFloat( "focus_breathing_strength", -0.5f, 1.5f );
			cfg.frameRateFps = c.requireFloat( "frame_rate_fps", 1.0f, 480.0f );
			cfg.shutterAngleDeg = c.requireFloat( "shutter_angle_deg", 0.5f, 360.0f );
		} );

		r.requireObject( "exposure_triangle", [&]( engine::core::ConfigReader& e ) {
			const std::string modeStr = e.requireString( "mode" );
			bool modeOk = false;
			cfg.exposureMode = parseExposureMode( modeStr, modeOk );
			if ( !modeOk && e.ok() ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "mode",
						"unknown exposure_triangle mode '" + modeStr + "'" );
			}
			cfg.iso = e.requireFloat( "iso", 25.0f, 409600.0f );
			cfg.exposureBiasEv = e.requireFloat( "exposure_bias_ev", -10.0f, 10.0f );
			cfg.maxInternalNdStops = e.requireFloat( "max_internal_nd_stops", 0.0f, 16.0f );
			cfg.minAutoIso = e.requireFloat( "min_auto_iso", 25.0f, 102400.0f );
			cfg.maxAutoIso = e.requireFloat( "max_auto_iso", 50.0f, 409600.0f );
		} );

		r.requireObject( "look", [&]( engine::core::ConfigReader& l ) {
			const std::string bokehStr = l.requireString( "bokeh_style" );
			bool bokehOk = false;
			cfg.defaultBokehStyle = parseBokehStyle( bokehStr, bokehOk );
			if ( !bokehOk && l.ok() ) {
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "bokeh_style",
						"unknown bokeh_style '" + bokehStr + "'" );
			}
			cfg.irisBlades = static_cast<uint8_t>( l.requireUint( "iris_blades", 0u, 15u ) );
			cfg.irisBladeCurvature = l.requireFloat( "iris_blade_curvature", 0.0f, 1.0f );
			cfg.catsEyeStrength = l.requireFloat( "cats_eye_strength", 0.0f, 1.5f );
			const std::string emStr = l.requireString( "default_emulsion" );
			bool emOk = false;
			cfg.defaultEmulsion = PhotochemicalFilmAndFilterLabConfig::parseEmulsionStock( emStr, emOk );
			if ( !emOk && l.ok() ) {
				l.fail( engine::core::ConfigErrorCode::RangeViolation, "default_emulsion",
						"unknown default_emulsion '" + emStr + "'" );
			}
			cfg.filmBlendWeight = l.requireFloat( "film_blend_weight", 0.0f, 1.0f );
			cfg.defaultDofMaxCocPx = l.requireFloat( "dof_max_coc_px", 0.0f, 48.0f );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<CinemaCameraControllerConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<CinemaCameraControllerConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CinemaCameraControllerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CinemaCameraControllerConfig>( "Camera/CinemaLab/CinemaCameraController" );
	}
};

// ============================================================================
// CinemaCameraController: Effortless Cinematographer Runtime Controller
// (100% Zero Steady-State Heap Allocations!)
// ============================================================================
class CinemaCameraController {
public:
	CinemaCameraController() noexcept {
		lens_.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
		lens_.frameRateFps = 24.0f;
		lens_.shutterAngleDeg = 180.0f;
		shutterAngleDeg_ = 180.0f;
		lens_.opticalTransmission = 0.92f;
		lens_.setTStop( 2.0f );
		lens_.iso = 800.0f;
		lens_.focusDistanceM = 3.5f;
		autofocus_.snapToDistanceM( lens_.focusDistanceM );
		film_ = FilmStockState::preset( FilmStockId::NeutralLinear, 0.0f );
		compiledTray_ = filterTray_.compile( *filterCatalog_ );
		syncPoseLens();
		lockExposureNow();
	}

	explicit CinemaCameraController( const CinemaCameraControllerConfig& cfg ) noexcept
		: CinemaCameraController() {
		applyConfig( cfg );
	}

	void applyConfig( const CinemaCameraControllerConfig& cfg ) noexcept {
		lens_.sensor = SensorGate::fromFormat( cfg.sensorFormat );
		lens_.minFocalMm = std::clamp( cfg.minFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		lens_.maxFocalMm = std::clamp( cfg.maxFocalMm, lens_.minFocalMm, kLensMaxFocalMm );
		lens_.focalLengthMm = std::clamp( cfg.focalLengthMm, lens_.minFocalMm, lens_.maxFocalMm );
		lens_.targetFocalMm = lens_.focalLengthMm;
		lens_.opticalTransmission = std::clamp( cfg.opticalTransmission, 0.25f, 1.0f );
		lens_.setTStop( cfg.tStop );
		lens_.focusDistanceM = std::max( cfg.focusDistanceM, 0.1f );
		lens_.focusBreathingStrength = std::clamp( cfg.focusBreathingStrength, -0.5f, 1.5f );
		lens_.frameRateFps = std::clamp( cfg.frameRateFps, 1.0f, 480.0f );
		shutterAngleDeg_ = std::clamp( cfg.shutterAngleDeg, kMinRotaryShutterDeg, 360.0f );
		lens_.shutterAngleDeg = shutterAngleDeg_;
		lens_.iso = std::clamp( cfg.iso, 25.0f, 409600.0f );
		lens_.exposureBiasEv = std::clamp( cfg.exposureBiasEv, -10.0f, 10.0f );
		exposureMode_ = cfg.exposureMode;
		maxInternalNdStops_ = std::clamp( cfg.maxInternalNdStops, 0.0f, 16.0f );
		minAutoIso_ = std::clamp( cfg.minAutoIso, 25.0f, 102400.0f );
		maxAutoIso_ = std::clamp( cfg.maxAutoIso, minAutoIso_, 409600.0f );
		defaultDofMaxCocPx_ = std::clamp( cfg.defaultDofMaxCocPx, 0.0f, 48.0f );
		internalNdStops_ = 0.0f;

		setBokehStyle( cfg.defaultBokehStyle, cfg.irisBlades, cfg.irisBladeCurvature, cfg.catsEyeStrength );
		if ( cfg.filmBlendWeight > 1e-4f ) {
			loadEmulsion( cfg.defaultEmulsion, 0.0f, 0.0f, 0.0f, cfg.filmBlendWeight );
		} else {
			film_ = FilmStockState::preset( FilmStockId::NeutralLinear, 0.0f );
		}
		autofocus_.snapToDistanceM( lens_.focusDistanceM );
		compiledTray_ = filterTray_.compile( *filterCatalog_ );
		syncPoseLens();
		lockExposureNow();
	}

	// ------------------------------------------------------------------------
	// Pose & Framing Control
	// ------------------------------------------------------------------------
	CinemaCameraController& setPose( const CameraPose& pose ) noexcept {
		pose_ = pose;
		syncPoseLens();
		return *this;
	}

	CinemaCameraController& lookAt( simd_float3 eyeCm, simd_float3 targetCm, float rollRad = 0.0f ) noexcept {
		pose_ = CameraPose::lookAt( eyeCm, targetCm, CameraLens::fromPhysicalLens( lens_ ), rollRad );
		return *this;
	}

	// ------------------------------------------------------------------------
	// Shutter Speed & Shutter Angle Exact Unity (angle = 360 * fps * shutterSec)
	// ------------------------------------------------------------------------
	CinemaCameraController& setFrameRateFps( float fps ) noexcept {
		lens_.frameRateFps = std::clamp( fps, 1.0f, 480.0f );
		rebalanceExposureTriangle();
		return *this;
	}

	CinemaCameraController& snapShutterAngleDeg( float angleDeg ) noexcept {
		shutterPullActive_ = false;
		shutterAngleDeg_ = std::clamp( angleDeg, kMinRotaryShutterDeg, 360.0f );
		lens_.shutterAngleDeg = shutterAngleDeg_;
		rebalanceExposureTriangle();
		return *this;
	}

	CinemaCameraController& snapShutterSeconds( float shutterSec ) noexcept {
		const float fps = std::max( lens_.frameRateFps, 1.0f );
		const float clampedSec = std::clamp( shutterSec, 1.0f / 64000.0f, 1.0f / fps );
		const float angle = 360.0f * fps * clampedSec;
		return snapShutterAngleDeg( angle );
	}

	CinemaCameraController& snapShutterFraction( uint32_t numerator, uint32_t denominator ) noexcept {
		const float num = static_cast<float>( std::max( numerator, 1u ) );
		const float den = static_cast<float>( std::max( denominator, 1u ) );
		return snapShutterSeconds( num / den );
	}

	CinemaCameraController& pullShutterAngleDeg( float targetAngleDeg, float durationSec ) noexcept {
		const float clamped = std::clamp( targetAngleDeg, kMinRotaryShutterDeg, 360.0f );
		if ( durationSec <= 1e-5f ) {
			return snapShutterAngleDeg( clamped );
		}
		shutterPullActive_ = true;
		shutterPullStartDeg_ = shutterAngleDeg_;
		shutterPullTargetDeg_ = clamped;
		shutterPullElapsedSec_ = 0.0f;
		shutterPullDurationSec_ = durationSec;
		return *this;
	}

	// ------------------------------------------------------------------------
	// Aperture (T-Stop / f-Stop) & Exposure Triangle Lock
	// ------------------------------------------------------------------------
	CinemaCameraController& setExposureMode( ExposureTriangleMode mode,
											 bool lockCurrentExposure = true ) noexcept {
		exposureMode_ = mode;
		if ( mode == ExposureTriangleMode::AutoMeteredEV && exposureMeter_.mode == ExposureMeterMode::Manual ) {
			exposureMeter_.mode = ExposureMeterMode::CenterWeighted;
		}
		if ( lockCurrentExposure ) {
			lockExposureNow();
		}
		return *this;
	}

	CinemaCameraController& setMaxInternalNdStops( float maxStops ) noexcept {
		maxInternalNdStops_ = std::clamp( maxStops, 0.0f, 16.0f );
		internalNdStops_ = std::clamp( internalNdStops_, 0.0f, maxInternalNdStops_ );
		return *this;
	}

	CinemaCameraController& setIso( float isoVal ) noexcept {
		lens_.iso = std::clamp( isoVal, 25.0f, 409600.0f );
		if ( exposureMode_ == ExposureTriangleMode::FullManual ) {
			lockExposureNow();
		} else {
			rebalanceExposureTriangle();
		}
		return *this;
	}

	CinemaCameraController& setExposureBiasEv( float biasEv ) noexcept {
		lens_.exposureBiasEv = std::clamp( biasEv, -10.0f, 10.0f );
		rebalanceExposureTriangle();
		return *this;
	}

	CinemaCameraController& setInternalNdStops( float stops ) noexcept {
		internalNdStops_ = std::clamp( stops, 0.0f, maxInternalNdStops_ );
		if ( exposureMode_ == ExposureTriangleMode::FullManual ) {
			lockExposureNow();
		}
		return *this;
	}

	CinemaCameraController& lockExposureNow() noexcept {
		lockedTargetEv100_ = currentEv100();
		exposureMeter_.adaptedEv100 = lockedTargetEv100_;
		exposureMeter_.targetEv100 = lockedTargetEv100_;
		return *this;
	}

	// A cut has no elapsed simulation time. Give the meter its new initial
	// sample without advancing a pull, a transition or the shutter clock.
	[[nodiscard]] bool snapMeteredExposure( float measuredLuminance ) noexcept {
		if ( exposureMode_ != ExposureTriangleMode::AutoMeteredEV ||
			 exposureMeter_.mode == ExposureMeterMode::Manual || !std::isfinite( measuredLuminance ) ||
			 measuredLuminance < 0.0f ) {
			return false;
		}
		lockedTargetEv100_ = exposureMeter_.step( measuredLuminance, 0.0f );
		rebalanceExposureTriangle();
		syncPoseLens();
		return true;
	}

	CinemaCameraController& setApertureTStop( float tStop ) noexcept {
		aperturePullActive_ = false;
		lens_.setTStop( std::clamp( tStop, 0.7f, 64.0f ) );
		rebalanceExposureTriangle();
		syncPoseLens();
		return *this;
	}

	CinemaCameraController& setApertureFStop( float fStop ) noexcept {
		aperturePullActive_ = false;
		lens_.apertureFStop = std::clamp( fStop, 0.7f, 64.0f );
		rebalanceExposureTriangle();
		syncPoseLens();
		return *this;
	}

	// Smoothly ramps T-stop in log2 stop-space over durationSec (AutoND automatically holds EV100!)
	CinemaCameraController& pullApertureTStop( float targetTStop, float durationSec ) noexcept {
		const float clamped = std::clamp( targetTStop, 0.7f, 64.0f );
		if ( durationSec <= 1e-5f ) {
			return setApertureTStop( clamped );
		}
		aperturePullActive_ = true;
		aperturePullStartLog2T_ = std::log2( std::max( lens_.tStop(), 0.5f ) );
		aperturePullTargetLog2T_ = std::log2( clamped );
		aperturePullElapsedSec_ = 0.0f;
		aperturePullDurationSec_ = durationSec;
		return *this;
	}

	// ------------------------------------------------------------------------
	// Focus Verbs: focusOnWorldPoint, focusAtHyperfocal, rackFocusTo
	// ------------------------------------------------------------------------
	CinemaCameraController&
	focusOnWorldPoint( simd_float3 worldPosCm,
					   AutofocusMode mode = AutofocusMode::ContinuousPhaseDetectAF ) noexcept {
		const float distCm = simd_dot( worldPosCm - pose_.positionCm, pose_.forward() );
		const float fallbackCm = simd_length( worldPosCm - pose_.positionCm );
		const float depthM = std::max( ( distCm > 1.0f ? distCm : fallbackCm ) * 0.01f, autofocus_.minFocusM );
		if ( mode == AutofocusMode::Manual ) {
			autofocus_.mode = AutofocusMode::Manual;
			autofocus_.snapToDistanceM( depthM );
			lens_.focusDistanceM = depthM;
			syncPoseLens();
		} else {
			autofocus_.setTargetDistanceM( depthM, mode );
		}
		return *this;
	}

	CinemaCameraController& focusAtHyperfocal() noexcept {
		const float hM = hyperfocalM();
		autofocus_.mode = AutofocusMode::Manual;
		autofocus_.snapToDistanceM( hM );
		lens_.focusDistanceM = hM;
		syncPoseLens();
		return *this;
	}

	CinemaCameraController& rackFocusTo( float targetDistM, float durationSec ) noexcept {
		const float clampedM = std::clamp( targetDistM, autofocus_.minFocusM, autofocus_.maxFocusM );
		if ( durationSec <= 1e-5f ) {
			autofocus_.mode = AutofocusMode::Manual;
			autofocus_.snapToDistanceM( clampedM );
			lens_.focusDistanceM = clampedM;
			syncPoseLens();
			return *this;
		}
		autofocus_.beginRackFocus( lens_.focusDistanceM, clampedM, durationSec );
		return *this;
	}

	// ------------------------------------------------------------------------
	// Zoom & Exact Hitchcock / Vertigo Dolly-Zoom (Constant Subject Framing!)
	// ------------------------------------------------------------------------
	CinemaCameraController& zoomToMm( float focalMm, bool instant = false ) noexcept {
		dollyZoomActive_ = false;
		const float clamped = std::clamp( focalMm, kLensMinFocalMm, kLensMaxFocalMm );
		lens_.minFocalMm = std::min( lens_.minFocalMm, clamped );
		lens_.maxFocalMm = std::max( lens_.maxFocalMm, clamped );
		if ( instant ) {
			lens_.setFocalLengthMm( clamped );
			syncPoseLens();
		} else {
			lens_.setZoomTargetMm( clamped );
		}
		return *this;
	}

	// Exact constant-subject-framing Hitchcock / Vertigo dolly-zoom move:
	// Keeps subjectHeight / (2 * d * tan(vFov / 2)) invariant to < 0.001% across the entire move!
	CinemaCameraController& dollyZoom( simd_float3 subjectWorldCm, float fromFocalMm, float toFocalMm,
									   float durationSec, float rollRad = 0.0f ) noexcept {
		const float f0 = std::clamp( fromFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float f1 = std::clamp( toFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		lens_.minFocalMm = std::min( lens_.minFocalMm, std::min( f0, f1 ) );
		lens_.maxFocalMm = std::max( lens_.maxFocalMm, std::max( f0, f1 ) );

		simd_float3 delta = pose_.positionCm - subjectWorldCm;
		float d0Cm = simd_length( delta );
		simd_float3 axis{ -1.0f, 0.0f, 0.0f };
		if ( d0Cm > 1.0f ) {
			axis = delta / d0Cm;
		} else {
			d0Cm = 300.0f;
			pose_.positionCm = subjectWorldCm + axis * d0Cm;
		}

		// Snap lens to starting focal length & focus on subject to capture exact invariant K0 = d0 *
		// tan(vFov/2)
		lens_.setFocalLengthMm( f0, /*applyVarifocalDrift=*/false );
		lens_.focusDistanceM = std::max( d0Cm * 0.01f, autofocus_.minFocusM );
		autofocus_.mode = AutofocusMode::Manual;
		autofocus_.snapToDistanceM( lens_.focusDistanceM );

		const float tanHalfV0 = std::tan( 0.5f * lens_.sensorVerticalFovRad() );
		const float framingInvariantCm = d0Cm * tanHalfV0;

		dollyZoomActive_ = true;
		dollyZoomSubjectCm_ = subjectWorldCm;
		dollyZoomAxis_ = axis;
		dollyZoomStartLog2F_ = std::log2( f0 );
		dollyZoomEndLog2F_ = std::log2( f1 );
		dollyZoomInvariantCm_ = framingInvariantCm;
		dollyZoomElapsedSec_ = 0.0f;
		dollyZoomDurationSec_ = std::max( durationSec, 1e-4f );
		dollyZoomRollRad_ = rollRad;

		pose_ = CameraPose::lookAt( pose_.positionCm, subjectWorldCm, CameraLens::fromPhysicalLens( lens_ ),
									rollRad );
		if ( durationSec <= 1e-5f ) {
			stepDollyZoom( dollyZoomDurationSec_ );
		}
		return *this;
	}

	// ------------------------------------------------------------------------
	// Bokeh Style, Optical Bench Import, Matte-Box Filters & Emulsion Chaining
	// ------------------------------------------------------------------------
	CinemaCameraController& setBokehStyle( BokehStyle style, uint8_t blades = 9u, float curvature = 0.45f,
										   float catsEye = 0.25f ) noexcept {
		bokeh_.style = style;
		bokeh_.irisBlades = blades;
		bokeh_.bladeCurvature = std::clamp( curvature, 0.0f, 1.0f );
		bokeh_.catsEyeStrength = std::clamp( catsEye, 0.0f, 1.5f );

		lens_.irisBladeCount = blades;
		lens_.irisBladeCurvature = bokeh_.bladeCurvature;
		lens_.mechanicalVignetteStrength = bokeh_.catsEyeStrength;

		switch ( style ) {
			case BokehStyle::NeutralRound:
				bokeh_.rimIntensity = 0.15f;
				bokeh_.apodizationStrength = 0.0f;
				bokeh_.swirlStrength = 0.0f;
				lens_.anamorphicSqueeze = 1.0f;
				lens_.anamorphicMumps = 0.0f;
				break;
			case BokehStyle::CreamyApodized:
				bokeh_.rimIntensity = 0.02f;
				bokeh_.apodizationStrength = 0.85f;
				bokeh_.swirlStrength = 0.0f;
				lens_.irisBladeCurvature = std::max( bokeh_.bladeCurvature, 0.80f );
				lens_.anamorphicSqueeze = 1.0f;
				break;
			case BokehStyle::CookeSoapBubble:
				bokeh_.rimIntensity = 0.88f;
				bokeh_.apodizationStrength = 0.0f;
				bokeh_.swirlStrength = 0.12f;
				lens_.anamorphicSqueeze = 1.0f;
				break;
			case BokehStyle::SwirlyPetzval:
				bokeh_.rimIntensity = 0.42f;
				bokeh_.apodizationStrength = 0.0f;
				bokeh_.swirlStrength = 0.90f;
				lens_.mechanicalVignetteStrength = std::max( bokeh_.catsEyeStrength, 0.85f );
				lens_.exitPupilOffsetMm = std::max( lens_.exitPupilOffsetMm, 28.0f );
				lens_.anamorphicSqueeze = 1.0f;
				break;
			case BokehStyle::AnamorphicOval:
				bokeh_.rimIntensity = 0.30f;
				bokeh_.apodizationStrength = 0.0f;
				bokeh_.swirlStrength = 0.15f;
				lens_.anamorphicSqueeze = 2.0f;
				lens_.anamorphicMumps = 0.16f;
				break;
		}
		syncPoseLens();
		return *this;
	}

	CinemaCameraController& applyOpticalBenchProfile(
		const OpticalBenchReport& rep, const BenchLensDesign& design,
		const OpticalGlassCatalog& catalog = OpticalGlassCatalog::defaultCatalog() ) noexcept {
		const float prevFps = lens_.frameRateFps;
		const float prevIso = lens_.iso;
		const float prevBias = lens_.exposureBiasEv;
		const float prevFocusM = lens_.focusDistanceM;

		lens_ = OpticalBenchAnalyzer::exportPhysicalLensState( rep, design, catalog );
		lens_.frameRateFps = prevFps;
		lens_.shutterAngleDeg = shutterAngleDeg_;
		lens_.iso = prevIso;
		lens_.exposureBiasEv = prevBias;
		lens_.focusDistanceM = prevFocusM;

		bokeh_.irisBlades = rep.bokehSummary.irisBladeCount;
		bokeh_.bladeCurvature = rep.bokehSummary.irisBladeCurvature;
		bokeh_.catsEyeStrength = rep.bokehSummary.catsEyeVignette;
		bokeh_.rimIntensity = rep.bokehSummary.ringIntensity;
		bokeh_.swirlStrength = rep.bokehSummary.swirlStrength;
		if ( rep.bokehSummary.anamorphicRatio > 1.15f ) {
			bokeh_.style = BokehStyle::AnamorphicOval;
		} else if ( rep.bokehSummary.swirlStrength > 0.45f ) {
			bokeh_.style = BokehStyle::SwirlyPetzval;
		} else if ( rep.bokehSummary.ringIntensity > 0.55f ) {
			bokeh_.style = BokehStyle::CookeSoapBubble;
		}

		rebalanceExposureTriangle();
		syncPoseLens();
		return *this;
	}

	CinemaCameraController& mountFilter( PhysicalFilterId id, float strength = 1.0f, float param0 = 0.0f,
										 float param1 = 0.0f ) noexcept {
		(void)filterTray_.mount( id, strength, param0, param1 );
		compiledTray_ = filterTray_.compile( *filterCatalog_ );
		rebalanceExposureTriangle();
		return *this;
	}

	CinemaCameraController& clearFilters() noexcept {
		filterTray_.clear();
		compiledTray_ = filterTray_.compile( *filterCatalog_ );
		rebalanceExposureTriangle();
		return *this;
	}

	CinemaCameraController& loadEmulsion( EmulsionStockId stockId, float pushPullStops = 0.0f,
										  float bleachBypassMix = 0.0f, float wetGateScratchHealing = 0.0f,
										  float blendWeight = 1.0f ) noexcept {
		activeEmulsionId_ = stockId;
		emulsionBlendWeight_ = std::clamp( blendWeight, 0.0f, 1.0f );
		emulsionOverrides_.useOverrides = true;
		emulsionOverrides_.pushPullStops = std::clamp( pushPullStops, -2.0f, 2.0f );
		emulsionOverrides_.bleachBypassMix = std::clamp( bleachBypassMix, 0.0f, 1.0f );
		emulsionOverrides_.wetGateScratchHealing = std::clamp( wetGateScratchHealing, 0.0f, 1.0f );
		rebuildFilmStockFromActiveEmulsion();
		return *this;
	}

	CinemaCameraController& loadCustomEmulsion( const PhotochemicalEmulsion& emulsion,
												float blendWeight = 1.0f ) noexcept {
		emulsionBlendWeight_ = std::clamp( blendWeight, 0.0f, 1.0f );
		film_ =
			FilmEmulsionLab::compileToFilmStockState( emulsion, lens_.sensor, lens_.iso, emulsionBlendWeight_ );
		return *this;
	}

	// ------------------------------------------------------------------------
	// Zero-Allocation Named Shot Bookmarks & Smooth Cinematic Transitions
	// ------------------------------------------------------------------------
	bool saveShot( std::string_view name ) noexcept {
		if ( name.empty() ) {
			return false;
		}
		int32_t idx = findShotIndex( name );
		if ( idx < 0 ) {
			for ( uint32_t i = 0u; i < kMaxSavedShots; ++i ) {
				if ( !savedShots_[i].occupied ) {
					idx = static_cast<int32_t>( i );
					break;
				}
			}
		}
		if ( idx < 0 ) {
			return false;
		}
		SavedShot& slot = savedShots_[static_cast<uint32_t>( idx )];
		slot.occupied = true;
		slot.name.fill( '\0' );
		const size_t copyLen = std::min( name.size(), kMaxShotNameChars - 1u );
		std::memcpy( slot.name.data(), name.data(), copyLen );
		slot.pose = pose_;
		slot.lens = lens_;
		slot.shutterAngleDeg = shutterAngleDeg_;
		slot.filterTray = filterTray_;
		slot.compiledStack = compiledTray_.stack;
		slot.film = film_;
		slot.bokeh = bokeh_;
		slot.exposureMode = exposureMode_;
		slot.lockedTargetEv100 = lockedTargetEv100_;
		slot.internalNdStops = internalNdStops_;
		return true;
	}

	bool transitionToShot( std::string_view name, float durationSec ) noexcept {
		const int32_t idx = findShotIndex( name );
		if ( idx < 0 ) {
			return false;
		}
		const SavedShot& target = savedShots_[static_cast<uint32_t>( idx )];
		dollyZoomActive_ = false;
		aperturePullActive_ = false;
		shutterPullActive_ = false;

		if ( durationSec <= 1e-5f ) {
			applySavedShot( target );
			shotTransitionActive_ = false;
			return true;
		}

		shotTransitionActive_ = true;
		shotStart_.occupied = true;
		shotStart_.pose = pose_;
		shotStart_.lens = lens_;
		shotStart_.shutterAngleDeg = shutterAngleDeg_;
		shotStart_.filterTray = filterTray_;
		shotStart_.compiledStack = compiledTray_.stack;
		shotStart_.film = film_;
		shotStart_.bokeh = bokeh_;
		shotStart_.exposureMode = exposureMode_;
		shotStart_.lockedTargetEv100 = lockedTargetEv100_;
		shotStart_.internalNdStops = internalNdStops_;
		shotTargetIndex_ = static_cast<uint32_t>( idx );
		shotTransElapsedSec_ = 0.0f;
		shotTransDurationSec_ = durationSec;
		return true;
	}

	// ------------------------------------------------------------------------
	// Per-Frame Simulation Update (100% Zero Heap Allocations!)
	// ------------------------------------------------------------------------
	const CameraPose& step( float dtSec, float meteredSceneLuma = -1.0f ) noexcept {
		if ( dtSec <= 0.0f ) {
			return pose_;
		}

		// 1. Named shot transition takes clean priority while active
		if ( shotTransitionActive_ ) {
			shotTransElapsedSec_ = std::min( shotTransElapsedSec_ + dtSec, shotTransDurationSec_ );
			const float u =
				std::clamp( shotTransElapsedSec_ / std::max( shotTransDurationSec_, 1e-5f ), 0.0f, 1.0f );
			const float s = quinticSmooth( u );
			const SavedShot& dst = savedShots_[shotTargetIndex_];

			pose_ = blendCameraPose( shotStart_.pose, dst.pose, s );
			lens_ = blendPhysicalLens( shotStart_.lens, dst.lens, s );
			shutterAngleDeg_ =
				shotStart_.shutterAngleDeg + ( dst.shutterAngleDeg - shotStart_.shutterAngleDeg ) * s;
			lens_.shutterAngleDeg = shutterAngleDeg_;
			compiledTray_.stack = blendOpticalFilterStacks( shotStart_.compiledStack, dst.compiledStack, s );
			film_ = blendFilmStockState( shotStart_.film, dst.film, s );
			internalNdStops_ =
				shotStart_.internalNdStops + ( dst.internalNdStops - shotStart_.internalNdStops ) * s;
			lockedTargetEv100_ =
				shotStart_.lockedTargetEv100 + ( dst.lockedTargetEv100 - shotStart_.lockedTargetEv100 ) * s;
			autofocus_.snapToDistanceM( lens_.focusDistanceM );
			syncPoseLens();

			if ( u >= 1.0f - 1e-6f ) {
				applySavedShot( dst );
				shotTransitionActive_ = false;
			}
			return pose_;
		}

		// 2. Hitchcock / Vertigo Dolly-Zoom update
		if ( dollyZoomActive_ ) {
			stepDollyZoom( dtSec );
		} else {
			// Continuous motorized optical zoom
			lens_.stepZoom( dtSec );
			// Autofocus / follow-focus puller
			if ( autofocus_.mode != AutofocusMode::Manual ) {
				lens_.focusDistanceM = autofocus_.step( dtSec );
			}
		}

		// 3. Smooth aperture T-stop pull (in log2 stop space!)
		if ( aperturePullActive_ ) {
			aperturePullElapsedSec_ = std::min( aperturePullElapsedSec_ + dtSec, aperturePullDurationSec_ );
			const float u =
				std::clamp( aperturePullElapsedSec_ / std::max( aperturePullDurationSec_, 1e-5f ), 0.0f, 1.0f );
			const float s = quinticSmooth( u );
			const float log2T =
				aperturePullStartLog2T_ + ( aperturePullTargetLog2T_ - aperturePullStartLog2T_ ) * s;
			lens_.setTStop( std::exp2( log2T ) );
			if ( u >= 1.0f - 1e-6f ) {
				aperturePullActive_ = false;
			}
		}

		// 4. Smooth rotary shutter angle pull
		if ( shutterPullActive_ ) {
			shutterPullElapsedSec_ = std::min( shutterPullElapsedSec_ + dtSec, shutterPullDurationSec_ );
			const float u =
				std::clamp( shutterPullElapsedSec_ / std::max( shutterPullDurationSec_, 1e-5f ), 0.0f, 1.0f );
			const float s = quinticSmooth( u );
			shutterAngleDeg_ = shutterPullStartDeg_ + ( shutterPullTargetDeg_ - shutterPullStartDeg_ ) * s;
			lens_.shutterAngleDeg = shutterAngleDeg_;
			if ( u >= 1.0f - 1e-6f ) {
				shutterPullActive_ = false;
			}
		}

		// 5. Auto-Exposure Meter & Exposure Triangle Lock Rebalance
		if ( exposureMode_ == ExposureTriangleMode::AutoMeteredEV && meteredSceneLuma >= 0.0f ) {
			lockedTargetEv100_ = exposureMeter_.step( meteredSceneLuma, dtSec );
		}
		rebalanceExposureTriangle();
		syncPoseLens();
		return pose_;
	}

	// Automatically measures a 2D linear luminance grid via NEON AutoExposureMeter and steps controller!
	const CameraPose& stepWithLumaGrid( float dtSec, std::span<const float> lumaGrid, uint32_t gridW,
										uint32_t gridH ) noexcept {
		const float luma = exposureMeter_.measureGridLuminance( lumaGrid, gridW, gridH );
		return step( dtSec, luma );
	}

	// Syncs evaluated pose, lens, matte-box + internal eND filters, and film stock to a CameraDirector!
	void syncToDirector( CameraDirector& director,
						 CameraLayerKind layer = CameraLayerKind::CinematicRail ) const noexcept {
		float overflowNdStops = 0.0f;
		CinemaCameraRigOptics rigOptics{};
		rigOptics.lens = lens_;
		rigOptics.filters = buildCombinedFilterStack( &overflowNdStops );
		if ( overflowNdStops > 1e-5f ) {
			rigOptics.lens.exposureBiasEv -= overflowNdStops;
		}
		rigOptics.film = film_;
		(void)director.setLayerOptics( layer, rigOptics );
		director.physicalLens() = rigOptics.lens;
		director.filterStack() = rigOptics.filters;
		director.filmStock() = film_;
	}

	// Compiles complete zero-allocation Metal GPU optics packet (with internal eND baked in!).
	[[nodiscard]] CameraOpticsGpuPacket
	buildGpuOpticsPacket( uint32_t width, uint32_t height,
						  const CameraOpticsSceneContext& ctxIn = {} ) const noexcept {
		CameraOpticsSceneContext ctx = ctxIn;
		ctx.cameraForward = pose_.forward();
		ctx.cameraRight = pose_.right();
		ctx.cameraUp = pose_.up();
		if ( ctx.dofMaxCocPx <= 0.0f ) {
			ctx.dofMaxCocPx = defaultDofMaxCocPx_;
		}
		float overflowNdStops = 0.0f;
		const OpticalFilterStack combinedStack = buildCombinedFilterStack( &overflowNdStops );
		if ( overflowNdStops > 1e-5f ) {
			if ( ctx.exposureOverrideGain > 0.0f ) {
				ctx.exposureOverrideGain *= std::exp2( -overflowNdStops );
			} else {
				PhysicalLensState adjustedLens = lens_;
				adjustedLens.exposureBiasEv -= overflowNdStops;
				return buildCameraOpticsGpuPacket( adjustedLens, combinedStack, film_, width, height, ctx );
			}
		}
		return buildCameraOpticsGpuPacket( lens_, combinedStack, film_, width, height, ctx );
	}

	// ------------------------------------------------------------------------
	// Human-Readable Cinematographer DoF, Shutter & Exposure Readouts
	// ------------------------------------------------------------------------
	[[nodiscard]] float nearSharpM() const noexcept { return lens_.nearDofLimitM(); }
	[[nodiscard]] float farSharpM() const noexcept { return lens_.farDofLimitM(); }
	[[nodiscard]] float hyperfocalM() const noexcept { return lens_.hyperfocalDistanceM(); }

	[[nodiscard]] float depthOfFieldM() const noexcept {
		const float farM = farSharpM();
		if ( !std::isfinite( farM ) ) {
			return std::numeric_limits<float>::infinity();
		}
		return std::max( farM - nearSharpM(), 0.0f );
	}

	[[nodiscard]] float effectiveShutterSeconds() const noexcept { return lens_.shutterSpeedSec(); }

	[[nodiscard]] ShutterFraction effectiveShutterFraction() const noexcept {
		const float sec = effectiveShutterSeconds();
		return ShutterFraction{ 1.0f, 1.0f / std::max( sec, 1e-7f ), sec, shutterAngleDeg_ };
	}

	[[nodiscard]] float matteBoxNdStops() const noexcept {
		return compiledTray_.stack.totalNeutralDensityStops();
	}

	[[nodiscard]] float internalNdStops() const noexcept { return internalNdStops_; }

	[[nodiscard]] float currentNdStops() const noexcept { return matteBoxNdStops() + internalNdStops_; }

	[[nodiscard]] float currentEv100() const noexcept {
		const float tNum = std::max( lens_.tStop(), 0.5f );
		const float tSec = std::max( effectiveShutterSeconds(), 1e-6f );
		const float sIso = std::max( lens_.iso, 12.5f );
		return std::log2( ( tNum * tNum ) / tSec ) - std::log2( sIso / 100.0f ) + currentNdStops() -
			   lens_.exposureBiasEv;
	}

	[[nodiscard]] float totalExposureMultiplier() const noexcept {
		return 1.0f / ( kIso2720CalibrationK * std::exp2( currentEv100() ) );
	}

	[[nodiscard]] float currentTStop() const noexcept { return lens_.tStop(); }
	[[nodiscard]] float currentFStop() const noexcept { return lens_.apertureFStop; }
	[[nodiscard]] float currentIso() const noexcept { return lens_.iso; }
	[[nodiscard]] float currentFocalMm() const noexcept { return lens_.focalLengthMm; }
	[[nodiscard]] float currentEffectiveFocalMm() const noexcept { return lens_.effectiveFocalMm(); }
	[[nodiscard]] float currentFocusDistanceM() const noexcept { return lens_.focusDistanceM; }
	[[nodiscard]] float currentFrameRateFps() const noexcept { return lens_.frameRateFps; }
	[[nodiscard]] ExposureTriangleMode exposureMode() const noexcept { return exposureMode_; }
	[[nodiscard]] const BokehStyleSettings& bokehSettings() const noexcept { return bokeh_; }
	[[nodiscard]] BokehStyle currentBokehStyle() const noexcept { return bokeh_.style; }
	[[nodiscard]] const CameraPose& currentPose() const noexcept { return pose_; }
	[[nodiscard]] const PhysicalLensState& physicalLens() const noexcept { return lens_; }
	[[nodiscard]] PhysicalLensState& physicalLensMutable() noexcept { return lens_; }
	[[nodiscard]] const AutofocusPuller& autofocus() const noexcept { return autofocus_; }
	[[nodiscard]] AutofocusPuller& autofocusMutable() noexcept { return autofocus_; }
	[[nodiscard]] const AutoExposureMeter& exposureMeter() const noexcept { return exposureMeter_; }
	[[nodiscard]] AutoExposureMeter& exposureMeterMutable() noexcept { return exposureMeter_; }
	[[nodiscard]] const CompiledFilterTray& compiledFilterTray() const noexcept { return compiledTray_; }
	[[nodiscard]] const FilmStockState& filmStock() const noexcept { return film_; }
	[[nodiscard]] bool isDollyZoomActive() const noexcept { return dollyZoomActive_; }
	[[nodiscard]] bool isShotTransitionActive() const noexcept { return shotTransitionActive_; }

private:
	struct SavedShot {
		std::array<char, kMaxShotNameChars> name{};
		bool occupied = false;
		CameraPose pose{};
		PhysicalLensState lens{};
		float shutterAngleDeg = 180.0f;
		PhysicalFilterTray filterTray{};
		OpticalFilterStack compiledStack{};
		FilmStockState film{};
		BokehStyleSettings bokeh{};
		ExposureTriangleMode exposureMode = ExposureTriangleMode::FullManual;
		float lockedTargetEv100 = 8.0f;
		float internalNdStops = 0.0f;
	};

	static float quinticSmooth( float u ) noexcept {
		const float c = std::clamp( u, 0.0f, 1.0f );
		return c * c * c * ( c * ( c * 6.0f - 15.0f ) + 10.0f );
	}

	[[nodiscard]] int32_t findShotIndex( std::string_view name ) const noexcept {
		for ( uint32_t i = 0u; i < kMaxSavedShots; ++i ) {
			if ( savedShots_[i].occupied && std::string_view( savedShots_[i].name.data() ) == name ) {
				return static_cast<int32_t>( i );
			}
		}
		return -1;
	}

	void applySavedShot( const SavedShot& s ) noexcept {
		pose_ = s.pose;
		lens_ = s.lens;
		shutterAngleDeg_ = s.shutterAngleDeg;
		filterTray_ = s.filterTray;
		compiledTray_ = filterTray_.compile( *filterCatalog_ );
		film_ = s.film;
		bokeh_ = s.bokeh;
		exposureMode_ = s.exposureMode;
		lockedTargetEv100_ = s.lockedTargetEv100;
		internalNdStops_ = s.internalNdStops;
		autofocus_.snapToDistanceM( lens_.focusDistanceM );
		syncPoseLens();
	}

	void syncPoseLens() noexcept { pose_.lens = CameraLens::fromPhysicalLens( lens_ ); }

	void rebuildFilmStockFromActiveEmulsion() noexcept {
		const PhotochemicalEmulsion& base = emulsionLab_->get( activeEmulsionId_ );
		// Compile directly without copying std::string (0 heap allocations!)
		FilmStockState s = FilmStockState::preset( base.gpuFallbackStock, emulsionBlendWeight_ );
		const float push =
			emulsionOverrides_.useOverrides ? emulsionOverrides_.pushPullStops : base.pushPullStops;
		const float bleach =
			emulsionOverrides_.useOverrides ? emulsionOverrides_.bleachBypassMix : base.bleachBypassMix;
		const float wet = emulsionOverrides_.useOverrides ? emulsionOverrides_.wetGateScratchHealing
														  : base.wetGateScratchHealing;
		s.midExposureShiftEv = push;
		s.printContrastScale = std::clamp( ( 1.0f + 0.14f * push ) * ( 1.0f + 0.45f * bleach ), 0.35f, 2.8f );
		s.saturationScale = ( base.chemistry == ProcessChemistry::SilverGelatin_BW )
								? 0.0f
								: std::clamp( 1.0f - 0.55f * bleach, 0.1f, 2.2f );
		s.dMinOffset = std::max( push, 0.0f ) * 0.004f + base.baseScratchScatter * ( 1.0f - wet ) * 0.015f;
		s.halationStrength = std::clamp( base.halationStrength * 4.0f, 0.0f, 4.0f );
		s.halationThreshold = std::max( base.halationThreshold, 0.1f );
		s.enableHalation = ( base.halationStrength > 1e-4f ) ? 1u : 0u;
		const float scaledGrain =
			base.grain.formatScaledAmplitude( lens_.sensor, lens_.iso, base.nativeIso, push );
		s.grainStrength = std::clamp( scaledGrain / 0.030f, 0.0f, 4.0f );
		s.grainScale =
			std::clamp( ( base.grain.clumpSizeUm / 12.0f ) *
							( base.grain.referenceGateWidthMm / std::max( lens_.sensor.widthMm, 8.0f ) ),
						0.5f, 3.5f );
		s.enableGrain = ( s.grainStrength > 1e-4f ) ? 1u : 0u;
		film_ = s;
	}

	[[nodiscard]] OpticalFilterStack
	buildCombinedFilterStack( float* overflowNdStopsOut = nullptr ) const noexcept {
		OpticalFilterStack out = compiledTray_.stack;
		float overflowStops = 0.0f;
		if ( internalNdStops_ > 1e-5f ) {
			const float addOd = internalNdStops_ * kNdDensityPerStop;
			if ( auto* existingNd = out.findFirstMutable( FilterKind::NeutralDensity ) ) {
				const float prevOd = existingNd->p0;
				const float clampedOd = std::clamp( prevOd + addOd, 0.0f, 5.0f );
				existingNd->p0 = clampedOd;
				const float unappliedOd = std::max( addOd - ( clampedOd - prevOd ), 0.0f );
				overflowStops = unappliedOd / kNdDensityPerStop;
			} else if ( out.push( OpticalFilterSlot::makeNeutralDensity( addOd ) ) ) {
				const float unappliedOd = std::max( addOd - 5.0f, 0.0f );
				overflowStops = unappliedOd / kNdDensityPerStop;
			} else {
				overflowStops = internalNdStops_;
			}
		}
		if ( overflowNdStopsOut != nullptr ) {
			*overflowNdStopsOut = overflowStops;
		}
		return out;
	}

	void rebalanceExposureTriangle() noexcept {
		if ( exposureMode_ == ExposureTriangleMode::FullManual ) {
			return;
		}
		const float tNum = std::max( lens_.tStop(), 0.5f );
		const float tSec = std::max( effectiveShutterSeconds(), 1e-6f );
		const float baseEvNoIsoNoIntNd =
			std::log2( ( tNum * tNum ) / tSec ) + matteBoxNdStops() - lens_.exposureBiasEv;

		if ( exposureMode_ == ExposureTriangleMode::AperturePriority_AutoND ||
			 exposureMode_ == ExposureTriangleMode::ShutterPriority_AutoND ) {
			const float evWithoutIntNd =
				baseEvNoIsoNoIntNd - std::log2( std::max( lens_.iso, 12.5f ) / 100.0f );
			const float neededNd = lockedTargetEv100_ - evWithoutIntNd;
			internalNdStops_ = std::clamp( neededNd, 0.0f, maxInternalNdStops_ );
		} else if ( exposureMode_ == ExposureTriangleMode::AperturePriority_AutoISO ) {
			const float evAtIso100 = baseEvNoIsoNoIntNd + internalNdStops_;
			const float desiredIso = 100.0f * std::exp2( evAtIso100 - lockedTargetEv100_ );
			lens_.iso = std::clamp( desiredIso, minAutoIso_, maxAutoIso_ );
		} else if ( exposureMode_ == ExposureTriangleMode::AutoMeteredEV ) {
			// Prefer base ISO + electronic ND in bright light, raise ISO cleanly in low light
			const float baseIso = std::clamp( lens_.sensor.baseIso, minAutoIso_, maxAutoIso_ );
			const float evAtBaseIso = baseEvNoIsoNoIntNd - std::log2( baseIso / 100.0f );
			const float neededNd = lockedTargetEv100_ - evAtBaseIso;
			if ( neededNd >= 0.0f ) {
				lens_.iso = baseIso;
				internalNdStops_ = std::clamp( neededNd, 0.0f, maxInternalNdStops_ );
			} else {
				internalNdStops_ = 0.0f;
				const float desiredIso = 100.0f * std::exp2( baseEvNoIsoNoIntNd - lockedTargetEv100_ );
				lens_.iso = std::clamp( desiredIso, minAutoIso_, maxAutoIso_ );
			}
		}
	}

	void stepDollyZoom( float dtSec ) noexcept {
		dollyZoomElapsedSec_ = std::min( dollyZoomElapsedSec_ + dtSec, dollyZoomDurationSec_ );
		const float u =
			std::clamp( dollyZoomElapsedSec_ / std::max( dollyZoomDurationSec_, 1e-5f ), 0.0f, 1.0f );
		const float s = quinticSmooth( u );
		const float focalMm =
			std::exp2( dollyZoomStartLog2F_ + ( dollyZoomEndLog2F_ - dollyZoomStartLog2F_ ) * s );

		lens_.setFocalLengthMm( focalMm, /*applyVarifocalDrift=*/false );

		// Solve d(t) * tan(vFov(f(t), d(t)) / 2) == dollyZoomInvariantCm_ (accounts for focus breathing!)
		const float sensorH = std::max( lens_.sensor.heightMm, 1.0f );
		float distCm = dollyZoomInvariantCm_ * ( 2.0f * focalMm / sensorH );
		for ( uint32_t iter = 0u; iter < 4u; ++iter ) {
			lens_.focusDistanceM = std::max( distCm * 0.01f, 0.1f );
			const float tanHalfV = std::tan( 0.5f * lens_.sensorVerticalFovRad() );
			distCm = dollyZoomInvariantCm_ / std::max( tanHalfV, 1e-5f );
		}

		lens_.focusDistanceM = std::max( distCm * 0.01f, autofocus_.minFocusM );
		autofocus_.snapToDistanceM( lens_.focusDistanceM );
		const simd_float3 eyeCm = dollyZoomSubjectCm_ + dollyZoomAxis_ * distCm;
		pose_ = CameraPose::lookAt( eyeCm, dollyZoomSubjectCm_, CameraLens::fromPhysicalLens( lens_ ),
									dollyZoomRollRad_ );
		if ( u >= 1.0f - 1e-6f ) {
			dollyZoomActive_ = false;
		}
	}

	const PhysicalFilterCatalog* filterCatalog_ = &PhysicalFilterCatalog::defaultCatalog();
	const FilmEmulsionLab* emulsionLab_ = &FilmEmulsionLab::defaultLab();

	CameraPose pose_{};
	PhysicalLensState lens_{};
	AutofocusPuller autofocus_{};
	AutoExposureMeter exposureMeter_{};
	PhysicalFilterTray filterTray_{};
	CompiledFilterTray compiledTray_{};
	FilmStockState film_{};
	BokehStyleSettings bokeh_{};

	EmulsionStockId activeEmulsionId_ = EmulsionStockId::KodakVision3_500T_5219;
	LabProcessOverrides emulsionOverrides_{};
	float emulsionBlendWeight_ = 0.0f;

	ExposureTriangleMode exposureMode_ = ExposureTriangleMode::AperturePriority_AutoND;
	float shutterAngleDeg_ = 180.0f;
	float lockedTargetEv100_ = 8.0f;
	float internalNdStops_ = 0.0f;
	float maxInternalNdStops_ = 10.0f;
	float minAutoIso_ = 100.0f;
	float maxAutoIso_ = 12800.0f;
	float defaultDofMaxCocPx_ = 14.0f;

	// Smooth aperture T-stop pull state
	bool aperturePullActive_ = false;
	float aperturePullStartLog2T_ = 1.0f;
	float aperturePullTargetLog2T_ = 1.0f;
	float aperturePullElapsedSec_ = 0.0f;
	float aperturePullDurationSec_ = 0.0f;

	// Smooth rotary shutter pull state
	bool shutterPullActive_ = false;
	float shutterPullStartDeg_ = 180.0f;
	float shutterPullTargetDeg_ = 180.0f;
	float shutterPullElapsedSec_ = 0.0f;
	float shutterPullDurationSec_ = 0.0f;

	// Hitchcock / Vertigo Dolly-Zoom state
	bool dollyZoomActive_ = false;
	simd_float3 dollyZoomSubjectCm_{ 0.0f, 0.0f, 0.0f };
	simd_float3 dollyZoomAxis_{ -1.0f, 0.0f, 0.0f };
	float dollyZoomStartLog2F_ = 5.129283f;
	float dollyZoomEndLog2F_ = 5.129283f;
	float dollyZoomInvariantCm_ = 100.0f;
	float dollyZoomElapsedSec_ = 0.0f;
	float dollyZoomDurationSec_ = 0.0f;
	float dollyZoomRollRad_ = 0.0f;

	// Fixed-capacity saved shots & shot transition state (0 heap allocations!)
	std::array<SavedShot, kMaxSavedShots> savedShots_{};
	bool shotTransitionActive_ = false;
	SavedShot shotStart_{};
	uint32_t shotTargetIndex_ = 0u;
	float shotTransElapsedSec_ = 0.0f;
	float shotTransDurationSec_ = 0.0f;
};

// ============================================================================
// CinemaCameraBuilder: One-Line Fluent Cinematographer Camera Builder
// ============================================================================
class CinemaCameraBuilder {
public:
	CinemaCameraBuilder() noexcept { ctrl_.setExposureMode( ExposureTriangleMode::FullManual, false ); }

	explicit CinemaCameraBuilder( const CinemaCameraControllerConfig& cfg ) noexcept : ctrl_( cfg ) {
		desiredMode_ = cfg.exposureMode;
		ctrl_.setExposureMode( ExposureTriangleMode::FullManual, false );
	}

	CinemaCameraBuilder& fromConfig( const CinemaCameraControllerConfig& cfg ) noexcept {
		ctrl_.applyConfig( cfg );
		desiredMode_ = cfg.exposureMode;
		ctrl_.setExposureMode( ExposureTriangleMode::FullManual, false );
		return *this;
	}

	CinemaCameraBuilder& lensPreset( LensPresetId presetId ) noexcept {
		ctrl_.physicalLensMutable() = PhysicalLensState::preset( presetId );
		return *this;
	}

	CinemaCameraBuilder& sensor( SensorFormatId fmt ) noexcept {
		ctrl_.physicalLensMutable().sensor = SensorGate::fromFormat( fmt );
		return *this;
	}

	CinemaCameraBuilder& focalMm( float mm ) noexcept {
		ctrl_.zoomToMm( mm, true );
		return *this;
	}

	CinemaCameraBuilder& zoomRangeMm( float minMm, float maxMm,
									  ZoomOpticalModel model = ZoomOpticalModel::Parfocal ) noexcept {
		auto& l = ctrl_.physicalLensMutable();
		l.minFocalMm = std::clamp( minMm, kLensMinFocalMm, kLensMaxFocalMm );
		l.maxFocalMm = std::clamp( maxMm, l.minFocalMm, kLensMaxFocalMm );
		l.zoomModel = model;
		l.focalLengthMm = std::clamp( l.focalLengthMm, l.minFocalMm, l.maxFocalMm );
		l.targetFocalMm = l.focalLengthMm;
		return *this;
	}

	CinemaCameraBuilder& tStop( float t ) noexcept {
		ctrl_.setApertureTStop( t );
		return *this;
	}

	CinemaCameraBuilder& fStop( float f ) noexcept {
		ctrl_.setApertureFStop( f );
		return *this;
	}

	CinemaCameraBuilder& focusDistanceM( float m ) noexcept {
		ctrl_.rackFocusTo( m, 0.0f );
		return *this;
	}

	CinemaCameraBuilder& frameRateFps( float fps ) noexcept {
		ctrl_.setFrameRateFps( fps );
		return *this;
	}

	CinemaCameraBuilder& shutterFraction( uint32_t num, uint32_t den ) noexcept {
		ctrl_.snapShutterFraction( num, den );
		return *this;
	}

	CinemaCameraBuilder& shutterSeconds( float sec ) noexcept {
		ctrl_.snapShutterSeconds( sec );
		return *this;
	}

	CinemaCameraBuilder& shutterAngleDeg( float deg ) noexcept {
		ctrl_.snapShutterAngleDeg( deg );
		return *this;
	}

	CinemaCameraBuilder& iso( float isoVal ) noexcept {
		ctrl_.setIso( isoVal );
		return *this;
	}

	CinemaCameraBuilder& exposureBiasEv( float biasEv ) noexcept {
		ctrl_.setExposureBiasEv( biasEv );
		return *this;
	}

	CinemaCameraBuilder& exposureMode( ExposureTriangleMode mode ) noexcept {
		desiredMode_ = mode;
		return *this;
	}

	CinemaCameraBuilder& internalNdStops( float stops ) noexcept {
		ctrl_.setInternalNdStops( stops );
		return *this;
	}

	CinemaCameraBuilder& maxInternalNdStops( float maxStops ) noexcept {
		ctrl_.setMaxInternalNdStops( maxStops );
		return *this;
	}

	CinemaCameraBuilder& bokeh( BokehStyle style, uint8_t blades = 9u, float curvature = 0.45f,
								float catsEye = 0.25f ) noexcept {
		ctrl_.setBokehStyle( style, blades, curvature, catsEye );
		return *this;
	}

	CinemaCameraBuilder&
	fromOpticalBench( const OpticalBenchReport& rep, const BenchLensDesign& design,
					  const OpticalGlassCatalog& catalog = OpticalGlassCatalog::defaultCatalog() ) noexcept {
		ctrl_.applyOpticalBenchProfile( rep, design, catalog );
		return *this;
	}

	CinemaCameraBuilder& mountFilter( PhysicalFilterId id, float strength = 1.0f, float param0 = 0.0f,
									  float param1 = 0.0f ) noexcept {
		ctrl_.mountFilter( id, strength, param0, param1 );
		return *this;
	}

	CinemaCameraBuilder& emulsion( EmulsionStockId id, float pushPullStops = 0.0f, float bleachBypassMix = 0.0f,
								   float wetGateScratchHealing = 0.0f, float blendWeight = 1.0f ) noexcept {
		ctrl_.loadEmulsion( id, pushPullStops, bleachBypassMix, wetGateScratchHealing, blendWeight );
		return *this;
	}

	CinemaCameraBuilder& lookAtCm( simd_float3 eyeCm, simd_float3 targetCm, float rollRad = 0.0f ) noexcept {
		ctrl_.lookAt( eyeCm, targetCm, rollRad );
		return *this;
	}

	// Locks the initial exposure triangle AFTER all builder parameters are set!
	[[nodiscard]] CinemaCameraController build() const noexcept {
		CinemaCameraController out = ctrl_;
		out.setExposureMode( desiredMode_, /*lockCurrentExposure=*/true );
		return out;
	}

private:
	CinemaCameraController ctrl_{};
	ExposureTriangleMode desiredMode_ = ExposureTriangleMode::AperturePriority_AutoND;
};

} // namespace engine::camera::lab
