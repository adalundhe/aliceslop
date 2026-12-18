#pragma once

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

#if defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::camera {

// ============================================================================
// Bleeding-Edge Physical Cinema Lens, Sensor Gate, Aperture, Shutter,
// Autofocus Puller & Photometric EV100 Exposure Model
//
// Coordinate & unit conventions (exact OrraMetal parity):
//  - World space: right-handed Z-up, centimetres (cm)
//  - Optical focus distances: metres (m) with explicit cm conversion helpers
//  - Lens & sensor dimensions: millimetres (mm), pixel pitch in micrometres (um)
//  - Reversed-Z projection: near -> 1.0, far (or +inf) -> 0.0
//  - Zero heap allocations on all hot paths; trivially copyable POD state
// ============================================================================

inline constexpr float kLensPi = 3.14159265358979323846f;
inline constexpr float kLensDegToRad = kLensPi / 180.0f;
// Smallest angle available on the cinema controller's continuous pull.
inline constexpr float kMinRotaryShutterDeg = 0.1f;
inline constexpr float kLensMinFocalMm = 12.0f;
inline constexpr float kLensMaxFocalMm = 600.0f;
inline constexpr float kFullFrameDiagonalMm = 43.26661530556787f; // hypot(36, 24)
inline constexpr float kGreenWavelengthUm = 0.55f;				  // Fraunhofer d-line peak (550 nm)
inline constexpr float kNdDensityPerStop = 0.3f;				  // Cinema ND 0.3 = exact 1.000 EV stop
inline constexpr float kIso2720CalibrationK = 1.2f;				  // L_max = 1.2 * 2^EV100

enum class SensorFormatId : uint8_t {
	Super35_3Perf = 0,
	FullFrame_36x24 = 1,
	VistaVision = 2,
	ArriAlexa65 = 3,
	Imax70mm_15Perf = 4,
	MicroFourThirds = 5,
	Custom = 6,
};

enum class ZoomOpticalModel : uint8_t {
	Parfocal = 0,  // Focus distance stays locked throughout continuous zoom travel
	Varifocal = 1, // Zooming induces realistic back-focal plane drift in diopters
};

enum class ShutterReadoutMode : uint8_t {
	Global = 0,				// Simultaneous full-frame electronic/rotary exposure (0 skew)
	RollingTopToBottom = 1, // Progressive CMOS top-to-bottom scanline readout skew
};

enum class LensPresetId : uint8_t {
	Anamorphic40mmT2 = 0,
	CookeS4_50mmT2 = 1,
	MasterPrime35mmT1_3 = 2,
	ParfocalZoom24_70T2_8 = 3,
	Telephoto70_200T2_8 = 4,
	UltraWide16mmT2_8 = 5,
};

enum class AutofocusMode : uint8_t {
	Manual = 0,
	RackFocus = 1,				 // Timed C2 smooth rack focus from start -> target
	ContinuousPhaseDetectAF = 2, // Fast damped eye-AF / lock-on follow-focus motor
	ContrastDetectAF = 3,		 // Subtle contrast-peak hunt micro-overshoot then lock
};

enum class ExposureMeterMode : uint8_t {
	Manual = 0,
	Spot = 1,			  // Central spot circle metering
	CenterWeighted = 2,	  // Gaussian center-weighted metering
	MatrixEvaluative = 3, // Multi-zone evaluative highlight-protected metering
	HistogramTrimmed = 4, // Log2 percentile-trimmed histogram metering
};

// ============================================================================
// Physical Cinema Sensor / Film Gate (32 bytes)
// ============================================================================
struct SensorGate {
	float widthMm = 36.0f;
	float heightMm = 24.0f;
	float pixelPitchUm = 5.95f;
	float baseIso = 800.0f;
	float dynamicRangeStops = 15.5f;
	float readoutTimeMs = 8.0f; // 0 for global shutter; ~6.9 ms Alexa35, ~8 ms VV, ~14.5 ms FF CMOS
	SensorFormatId formatId = SensorFormatId::FullFrame_36x24;
	ShutterReadoutMode shutterMode = ShutterReadoutMode::Global;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;

	[[nodiscard]] float diagonalMm() const noexcept { return std::hypot( widthMm, heightMm ); }

	[[nodiscard]] float aspectRatio() const noexcept {
		return std::max( widthMm, 1.0f ) / std::max( heightMm, 1.0f );
	}

	[[nodiscard]] float cropFactor35mm() const noexcept {
		return kFullFrameDiagonalMm / std::max( diagonalMm(), 1.0f );
	}

	// Zeiss d/1500 perceptual CoC bound floored by sensor Nyquist 2-pixel pitch.
	[[nodiscard]] float standardCocMm() const noexcept {
		const float zeissMm = diagonalMm() / 1500.0f;
		const float nyquistMm = 2.0f * std::max( pixelPitchUm, 0.5f ) * 1e-3f;
		return std::max( zeissMm, nyquistMm );
	}

	[[nodiscard]] static constexpr SensorGate fromFormat( SensorFormatId fmt ) noexcept {
		switch ( fmt ) {
			case SensorFormatId::Super35_3Perf:
				return SensorGate{ 24.89f, 13.86f, 6.48f, 800.0f,
								   15.0f,  6.9f,   fmt,	  ShutterReadoutMode::RollingTopToBottom,
								   0u,	   0u };
			case SensorFormatId::FullFrame_36x24:
				return SensorGate{ 36.00f, 24.00f, 5.95f, 800.0f, 15.5f, 8.0f, fmt, ShutterReadoutMode::Global,
								   0u,	   0u };
			case SensorFormatId::VistaVision:
				return SensorGate{ 37.72f, 25.17f, 5.00f, 800.0f,
								   16.0f,  7.5f,   fmt,	  ShutterReadoutMode::RollingTopToBottom,
								   0u,	   0u };
			case SensorFormatId::ArriAlexa65:
				return SensorGate{ 54.12f, 25.58f, 8.25f, 800.0f,
								   14.5f,  6.5f,   fmt,	  ShutterReadoutMode::RollingTopToBottom,
								   0u,	   0u };
			case SensorFormatId::Imax70mm_15Perf:
				return SensorGate{ 70.41f, 52.63f, 4.50f, 500.0f, 15.5f, 0.0f, fmt, ShutterReadoutMode::Global,
								   0u,	   0u };
			case SensorFormatId::MicroFourThirds:
				return SensorGate{ 17.30f, 13.00f, 3.75f, 400.0f,
								   13.5f,  10.5f,  fmt,	  ShutterReadoutMode::RollingTopToBottom,
								   0u,	   0u };
			case SensorFormatId::Custom:
				break;
		}
		return SensorGate{};
	}
};
static_assert( sizeof( SensorGate ) == 28u );

// ============================================================================
// Fraunhofer Polygonal Iris Diffraction PSF Summary
// ============================================================================
struct DiffractionPsfParams {
	float airyDiskRadiusUm = 0.0f;
	float airyDiskRadiusPx = 0.0f;
	uint32_t spikeCount = 0u;
	float spikeIntensity = 0.0f;
	float rotationRad = 0.0f;
};

// ============================================================================
// PhysicalLensState: Ultra-Compact Cinema Optics Model (180 bytes, 0 allocs)
// ============================================================================
struct PhysicalLensState {
	SensorGate sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );

	// Continuous variable focal length & motorized zoom (12 mm .. 600 mm)
	float focalLengthMm = 35.0f;
	float minFocalMm = 12.0f;
	float maxFocalMm = 600.0f;
	float targetFocalMm = 35.0f;
	float zoomVelMmPerSec = 0.0f;
	float zoomOmega = 10.0f;

	// Focus plane & physical focus breathing (Gaussian thin/thick-lens law)
	float focusDistanceM = 3.5f;
	float focusBreathingStrength = 0.65f; // 1.0 = full thin-lens unit focus, 0.0 = telecentric cine prime
	float principalPlaneSepMm = 0.0f;	  // Thick-lens principal plane separation H (mm)
	float varifocalShiftCoeff = 0.08f;	  // Diopter drift per fractional zoom change (varifocal only)

	// Clipping planes (cm, exact OrraMetal units)
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;

	// Physical iris aperture & optical transmission (T-stop = f-stop / sqrt(transmission))
	float apertureFStop = 2.0f;
	float opticalTransmission = 0.92f; // Multi-coated prime ~0.92-0.96, 18-element zoom ~0.82-0.88
	float irisBladeCurvature = 0.25f;  // 0.0 = sharp polygon, 1.0 = pure circle
	float irisRotationRad = 0.0f;

	// Anamorphic optics & mumps
	float anamorphicSqueeze = 1.0f; // 1.0 spherical, 1.33, 1.8, 2.0 Scope
	float anamorphicMumps = 0.0f;	// Close-focus horizontal squeeze falloff on front-anamorphics

	// Brown-Conrady radial (k1, k2, k3) + tangential (p1, p2) distortion
	float distortionK1 = 0.0f;
	float distortionK2 = 0.0f;
	float distortionK3 = 0.0f;
	float distortionP1 = 0.0f;
	float distortionP2 = 0.0f;

	// Abbe-number glass dispersion -> physical lateral & longitudinal CA
	float abbeNumberVd = 64.17f;	 // BK7 crown = 64.17, F2 flint = 36.4, CaF2 APO = 95.0
	float lateralCaStrength = 0.25f; // Scalar multiplier on physical 1/Vd dispersion
	float longitudinalCaStrength = 0.15f;

	// Physical cos^4(theta) natural vignetting & mechanical cat's-eye exit pupil
	float naturalVignetteStrength = 0.65f;
	float mechanicalVignetteStrength = 0.25f;
	float exitPupilOffsetMm = 18.0f;

	// Rotary mechanical shutter & photometric ISO exposure
	float shutterAngleDeg = 180.0f; // 0.1 .. 360 deg (default 180 deg cinema shutter)
	float frameRateFps = 24.0f;
	float iso = 800.0f;
	float exposureBiasEv = 0.0f;

	// Optional sub-pixel TAA / tilt-shift / gate-weave NDC optical shift
	float lensShiftNdcX = 0.0f;
	float lensShiftNdcY = 0.0f;

	// Compact flags
	uint8_t irisBladeCount = 9u; // 0 = circular, 5..15 polygonal blades
	ZoomOpticalModel zoomModel = ZoomOpticalModel::Parfocal;
	uint8_t useInfiniteFarPlane = 0u;
	uint8_t pad0 = 0u;

	// ------------------------------------------------------------------------
	// Continuous Variable Focal Length, Zoom & Gaussian Focus Breathing
	// ------------------------------------------------------------------------
	[[nodiscard]] static float effectiveFocalMm( float nominalFocalMm, float focusDistM,
												 float breathingStrength = 1.0f,
												 float principalPlaneSepMm = 0.0f ) noexcept {
		const float f = std::clamp( nominalFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float soMm = std::max( focusDistM * 1000.0f - principalPlaneSepMm, f * 1.02f );
		// Thin/thick-lens law: 1/f = 1/s_o + 1/s_i  =>  s_i = f * s_o / (s_o - f)
		const float siMm = ( f * soMm ) / ( soMm - f );
		const float fEff = f + breathingStrength * ( siMm - f );
		return std::max( fEff, kLensMinFocalMm * 0.5f );
	}

	[[nodiscard]] float effectiveFocalMm() const noexcept {
		return effectiveFocalMm( focalLengthMm, focusDistanceM, focusBreathingStrength, principalPlaneSepMm );
	}

	// Solve a focus mark for a specified effective focal length. The
	// smaller root of (b - 1) f² + (s + e) f - es = 0 is continuous
	// through b=1 and avoids cancellation at long working distances.
	[[nodiscard]] bool setFramedFocalMm( float effectiveMm ) noexcept {
		if ( !( std::isfinite( effectiveMm ) && effectiveMm > 0.0f ) )
			return false;
		const double d = double( focusDistanceM ) * 1000.0 - principalPlaneSepMm;
		const double e = effectiveMm;
		const double b = focusBreathingStrength;
		const double disc = ( d - e ) * ( d - e ) + 4.0 * b * d * e;
		double f = d > 0.0 && disc >= 0.0 ? ( 2.0 * d * e ) / ( d + e + std::sqrt( disc ) ) : -1.0;
		if ( f > 0.0 && f * 1.02 > d && 1.0 + 50.0 * b > 0.0 )
			f = e / ( 1.0 + 50.0 * b );
		if ( !( f >= minFocalMm && f <= maxFocalMm ) )
			return false;
		const float check =
			effectiveFocalMm( float( f ), focusDistanceM, focusBreathingStrength, principalPlaneSepMm );
		if ( std::abs( check - effectiveMm ) > 1.e-5f * effectiveMm )
			return false;
		focalLengthMm = targetFocalMm = float( f );
		zoomVelMmPerSec = 0.f;
		return true;
	}

	void setFocalLengthMm( float newFocalMm, bool applyVarifocalDrift = true ) noexcept {
		const float lo = std::clamp( minFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float hi = std::clamp( maxFocalMm, lo, kLensMaxFocalMm );
		const float clamped = std::clamp( newFocalMm, lo, hi );
		if ( applyVarifocalDrift && zoomModel == ZoomOpticalModel::Varifocal &&
			 std::abs( clamped - focalLengthMm ) > 1e-5f ) {
			const float fracDelta = ( clamped - focalLengthMm ) / std::max( focalLengthMm, kLensMinFocalMm );
			const float curDiopter = 1.0f / std::max( focusDistanceM, 0.1f );
			const float nextDiopter = std::clamp( curDiopter + varifocalShiftCoeff * fracDelta, 1e-4f, 10.0f );
			focusDistanceM = 1.0f / nextDiopter;
		}
		focalLengthMm = clamped;
		targetFocalMm = clamped;
	}

	void setZoomTargetMm( float desiredFocalMm ) noexcept {
		const float lo = std::clamp( minFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float hi = std::clamp( maxFocalMm, lo, kLensMaxFocalMm );
		targetFocalMm = std::clamp( desiredFocalMm, lo, hi );
	}

	// Zero-allocation critically-damped motorized continuous zoom step.
	void stepZoom( float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return;
		}
		const float prevF = focalLengthMm;
		const float w = std::max( zoomOmega, 0.25f );
		const float d = focalLengthMm - targetFocalMm;
		const float e = std::exp( -w * dtSec );
		const float nextD = ( d + ( zoomVelMmPerSec + w * d ) * dtSec ) * e;
		const float nextV = ( zoomVelMmPerSec - ( zoomVelMmPerSec + w * d ) * w * dtSec ) * e;
		const float lo = std::clamp( minFocalMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float hi = std::clamp( maxFocalMm, lo, kLensMaxFocalMm );
		const float nextF = std::clamp( targetFocalMm + nextD, lo, hi );
		zoomVelMmPerSec = nextV;
		if ( zoomModel == ZoomOpticalModel::Varifocal && std::abs( nextF - prevF ) > 1e-6f ) {
			const float fracDelta = ( nextF - prevF ) / std::max( prevF, kLensMinFocalMm );
			const float curDiopter = 1.0f / std::max( focusDistanceM, 0.1f );
			const float nextDiopter = std::clamp( curDiopter + varifocalShiftCoeff * fracDelta, 1e-4f, 10.0f );
			focusDistanceM = 1.0f / nextDiopter;
		}
		focalLengthMm = nextF;
	}

	// ------------------------------------------------------------------------
	// Anamorphic Squeeze, FoV & Reversed-Z Projection Builders
	// ------------------------------------------------------------------------
	[[nodiscard]] float effectiveAnamorphicSqueeze() const noexcept {
		const float s = std::max( anamorphicSqueeze, 1.0f );
		if ( s <= 1.0001f || anamorphicMumps <= 1e-5f ) {
			return s;
		}
		const float f = std::clamp( focalLengthMm, kLensMinFocalMm, kLensMaxFocalMm );
		const float soMm = std::max( focusDistanceM * 1000.0f, f * 1.5f );
		const float magnification = f / std::max( soMm - f, f * 0.5f );
		return 1.0f + ( s - 1.0f ) / ( 1.0f + anamorphicMumps * magnification );
	}

	[[nodiscard]] float bokehAspectRatio() const noexcept { return effectiveAnamorphicSqueeze(); }

	[[nodiscard]] float effectiveSensorWidthMm() const noexcept {
		return std::max( sensor.widthMm, 1.0f ) * effectiveAnamorphicSqueeze();
	}

	[[nodiscard]] float horizontalFocalScale() const noexcept {
		return ( 2.0f * effectiveFocalMm() ) / effectiveSensorWidthMm();
	}

	[[nodiscard]] float horizontalFovRad() const noexcept {
		return 2.0f * std::atan( effectiveSensorWidthMm() / ( 2.0f * effectiveFocalMm() ) );
	}

	[[nodiscard]] float sensorVerticalFovRad() const noexcept {
		return 2.0f * std::atan( std::max( sensor.heightMm, 1.0f ) / ( 2.0f * effectiveFocalMm() ) );
	}

	[[nodiscard]] float verticalFovRad( float viewportAspect ) const noexcept {
		const float safeAspect = std::max( viewportAspect, 0.1f );
		return 2.0f * std::atan( std::tan( 0.5f * horizontalFovRad() ) / safeAspect );
	}

	[[nodiscard]] float diagonalFovRad() const noexcept {
		const float diag = std::hypot( effectiveSensorWidthMm(), std::max( sensor.heightMm, 1.0f ) );
		return 2.0f * std::atan( diag / ( 2.0f * effectiveFocalMm() ) );
	}

	// Exact OrraMetal reversed-Z finite far-plane projection (near -> 1.0, far -> 0.0).
	[[nodiscard]] simd_float4x4 reversedZFiniteProjMatrix( float viewportAspect ) const noexcept {
		const float sx = horizontalFocalScale();
		const float safeAspect = std::max( viewportAspect, 0.1f );
		const float nearCm = std::max( nearPlaneCm, 0.1f );
		const float farCm = std::max( farPlaneCm, nearCm + 1.0f );
		const float q = -nearCm / ( farCm - nearCm );
		return simd_matrix(
			simd_float4{ sx, 0.0f, 0.0f, 0.0f }, simd_float4{ 0.0f, sx * safeAspect, 0.0f, 0.0f },
			simd_float4{ lensShiftNdcX, lensShiftNdcY, q, 1.0f }, simd_float4{ 0.0f, 0.0f, -farCm * q, 0.0f } );
	}

	// Exact OrraMetal reversed-Z infinite far-plane projection (near -> 1.0, +inf -> 0.0).
	[[nodiscard]] simd_float4x4 reversedZInfiniteProjMatrix( float viewportAspect ) const noexcept {
		const float sx = horizontalFocalScale();
		const float safeAspect = std::max( viewportAspect, 0.1f );
		const float nearCm = std::max( nearPlaneCm, 0.1f );
		return simd_matrix(
			simd_float4{ sx, 0.0f, 0.0f, 0.0f }, simd_float4{ 0.0f, sx * safeAspect, 0.0f, 0.0f },
			simd_float4{ lensShiftNdcX, lensShiftNdcY, 0.0f, 1.0f }, simd_float4{ 0.0f, 0.0f, nearCm, 0.0f } );
	}

	[[nodiscard]] simd_float4x4 reversedZProjMatrix( float viewportAspect ) const noexcept {
		return ( useInfiniteFarPlane != 0u ) ? reversedZInfiniteProjMatrix( viewportAspect )
											 : reversedZFiniteProjMatrix( viewportAspect );
	}

	// ------------------------------------------------------------------------
	// Aperture (T-Stop vs f-Stop), Physical CoC, Hyperfocal & Diffraction
	// ------------------------------------------------------------------------
	[[nodiscard]] float tStop() const noexcept {
		const float tau = std::clamp( opticalTransmission, 0.1f, 1.0f );
		return std::max( apertureFStop, 0.5f ) / std::sqrt( tau );
	}

	void setTStop( float desiredTStop ) noexcept {
		const float tau = std::clamp( opticalTransmission, 0.1f, 1.0f );
		apertureFStop = std::clamp( desiredTStop * std::sqrt( tau ), 0.7f, 64.0f );
	}

	[[nodiscard]] float entrancePupilDiameterMm() const noexcept {
		return effectiveFocalMm() / std::max( apertureFStop, 0.5f );
	}

	// Exact signed Circle-of-Confusion diameter in mm at depthM (<0 foreground, 0 in focus, >0 background).
	[[nodiscard]] float signedCocMm( float depthM ) const noexcept {
		const float f = effectiveFocalMm();
		const float soMm = std::max( focusDistanceM * 1000.0f, f * 1.02f );
		const float zMm = std::max( depthM * 1000.0f, 1.0f );
		const float pupilMm = f / std::max( apertureFStop, 0.5f );
		return pupilMm * ( f / ( soMm - f ) ) * ( ( zMm - soMm ) / zMm );
	}

	[[nodiscard]] float absCocMm( float depthM ) const noexcept { return std::abs( signedCocMm( depthM ) ); }

	// Exact signed Circle-of-Confusion radius in pixels.
	[[nodiscard]] float signedCocRadiusPx( float depthM, uint32_t viewportWidthPx ) const noexcept {
		const float pxPerMm = static_cast<float>( viewportWidthPx ) / std::max( sensor.widthMm, 1.0f );
		return 0.5f * signedCocMm( depthM ) * pxPerMm;
	}

	[[nodiscard]] float absCocRadiusPx( float depthM, uint32_t viewportWidthPx ) const noexcept {
		return std::abs( signedCocRadiusPx( depthM, viewportWidthPx ) );
	}

	// Hyperfocal distance in metres: H = f^2 / (N * c) + f.
	[[nodiscard]] float hyperfocalDistanceM() const noexcept {
		const float f = effectiveFocalMm();
		const float n = std::max( apertureFStop, 0.5f );
		const float c = std::max( sensor.standardCocMm(), 1e-4f );
		return ( ( f * f ) / ( n * c ) + f ) * 0.001f;
	}

	// Near depth-of-field limit in metres (exact inverse of signedCocMm at -c, using H' = H - f).
	[[nodiscard]] float nearDofLimitM() const noexcept {
		const float f = effectiveFocalMm();
		const float hMm = hyperfocalDistanceM() * 1000.0f;
		const float soMm = std::max( focusDistanceM * 1000.0f, f * 1.02f );
		return ( ( ( hMm - f ) * soMm ) / ( ( hMm - f ) + ( soMm - f ) ) ) * 0.001f;
	}

	// Far depth-of-field limit in metres (+infinity when focusDistanceM >= hyperfocalDistanceM).
	[[nodiscard]] float farDofLimitM() const noexcept {
		const float f = effectiveFocalMm();
		const float hMm = hyperfocalDistanceM() * 1000.0f;
		const float soMm = std::max( focusDistanceM * 1000.0f, f * 1.02f );
		if ( soMm >= hMm ) {
			return std::numeric_limits<float>::infinity();
		}
		return ( ( ( hMm - f ) * soMm ) / ( ( hMm - f ) - ( soMm - f ) ) ) * 0.001f;
	}

	// Fraunhofer diffraction Airy disk & N-blade aperture starburst parameters.
	[[nodiscard]] DiffractionPsfParams diffractionPsf( uint32_t viewportWidthPx ) const noexcept {
		DiffractionPsfParams out{};
		const float n = std::max( apertureFStop, 0.5f );
		out.airyDiskRadiusUm = 1.22f * kGreenWavelengthUm * n;
		const float pxPerMm = static_cast<float>( viewportWidthPx ) / std::max( sensor.widthMm, 1.0f );
		out.airyDiskRadiusPx = ( out.airyDiskRadiusUm * 1e-3f ) * pxPerMm;
		if ( irisBladeCount >= 3u ) {
			out.spikeCount = ( ( irisBladeCount & 1u ) == 0u ) ? uint32_t( irisBladeCount )
															   : ( uint32_t( irisBladeCount ) * 2u );
			const float straightness = 1.0f - std::clamp( irisBladeCurvature, 0.0f, 1.0f );
			const float stopDownFactor = std::clamp( ( n - 2.0f ) / 14.0f, 0.0f, 1.0f );
			out.spikeIntensity = straightness * ( 0.15f + 0.85f * stopDownFactor );
		}
		out.rotationRad = irisRotationRad;
		return out;
	}

	// ------------------------------------------------------------------------
	// Brown-Conrady Distortion, Abbe-Number Dispersion & Physical Vignetting
	// ------------------------------------------------------------------------
	[[nodiscard]] simd_float2 distortNormalized( simd_float2 p ) const noexcept {
		const float r2 = p.x * p.x + p.y * p.y;
		const float r4 = r2 * r2;
		const float r6 = r4 * r2;
		const float radial = 1.0f + distortionK1 * r2 + distortionK2 * r4 + distortionK3 * r6;
		const float xy2 = 2.0f * p.x * p.y;
		const float dx = p.x * radial + distortionP1 * xy2 + distortionP2 * ( r2 + 2.0f * p.x * p.x );
		const float dy = p.y * radial + distortionP1 * ( r2 + 2.0f * p.y * p.y ) + distortionP2 * xy2;
		return simd_float2{ dx, dy };
	}

	[[nodiscard]] simd_float2 undistortNormalized( simd_float2 distorted, uint32_t iters = 6u ) const noexcept {
		simd_float2 p = distorted;
		for ( uint32_t i = 0u; i < iters; ++i ) {
			const simd_float2 est = distortNormalized( p );
			const simd_float2 err = distorted - est;
			p += err * 0.85f;
			if ( simd_length_squared( err ) < 1e-12f ) {
				break;
			}
		}
		return p;
	}

	// Abbe-number lateral CA radial UV scales for R (656.3 nm), G (587.6 nm), B (486.1 nm).
	[[nodiscard]] simd_float3 lateralCaScaleRgb() const noexcept {
		const float disp = 1.0f / std::max( abbeNumberVd, 10.0f );
		const float s = lateralCaStrength * disp;
		return simd_float3{ 1.0f + 0.45f * s, 1.0f, 1.0f - 0.55f * s };
	}

	// Abbe-number longitudinal CA axial focal plane offsets in mm (R, G, B).
	[[nodiscard]] simd_float3 longitudinalCaFocusShiftMm() const noexcept {
		const float disp = 1.0f / std::max( abbeNumberVd, 10.0f );
		const float f = effectiveFocalMm();
		const float s = longitudinalCaStrength * f * disp;
		return simd_float3{ +0.45f * s, 0.0f, -0.55f * s };
	}

	// Physical cos^4(theta) off-axis illumination falloff for normalized sensor radius rNorm in [0, 1].
	[[nodiscard]] float naturalCos4Vignette( float radialNorm ) const noexcept {
		const float rMm = std::max( radialNorm, 0.0f ) * ( 0.5f * sensor.diagonalMm() );
		const float fEff = effectiveFocalMm();
		const float cosTheta = fEff / std::hypot( fEff, rMm );
		const float cos2 = cosTheta * cosTheta;
		const float cos4 = cos2 * cos2;
		const float k = std::clamp( naturalVignetteStrength, 0.0f, 1.5f );
		return std::clamp( 1.0f - k * ( 1.0f - cos4 ), 0.0f, 1.0f );
	}

	// Exact overlapping-circle cat's-eye exit-pupil vignetting (vanishes naturally when stopped down).
	[[nodiscard]] float catsEyeExitPupilFraction( float radialNorm ) const noexcept {
		const float k = std::clamp( mechanicalVignetteStrength, 0.0f, 1.5f );
		if ( k <= 1e-5f || radialNorm <= 1e-5f ) {
			return 1.0f;
		}
		const float openFactor = 2.0f / std::max( apertureFStop, 1.0f );
		const float sep =
			std::clamp( radialNorm * ( exitPupilOffsetMm / 30.0f ) * openFactor * k, 0.0f, 1.98f );
		const float halfSep = 0.5f * sep;
		const float overlapArea =
			( 2.0f / kLensPi ) *
			( std::acos( halfSep ) - halfSep * std::sqrt( std::max( 1.0f - halfSep * halfSep, 0.0f ) ) );
		return std::clamp( overlapArea, 0.0f, 1.0f );
	}

	[[nodiscard]] float totalVignetteFactor( float radialNorm ) const noexcept {
		return naturalCos4Vignette( radialNorm ) * catsEyeExitPupilFraction( radialNorm );
	}

	// ------------------------------------------------------------------------
	// Rotary Shutter, Rolling-Shutter Skew & Exact ISO 2720 EV100 Photometry
	// ------------------------------------------------------------------------
	[[nodiscard]] float shutterSpeedSec() const noexcept {
		const float angle = std::clamp( shutterAngleDeg, kMinRotaryShutterDeg, 360.0f );
		return ( angle / 360.0f ) / std::max( frameRateFps, 1.0f );
	}

	[[nodiscard]] float motionBlurShutterFraction() const noexcept {
		return std::clamp( shutterAngleDeg, kMinRotaryShutterDeg, 360.0f ) / 360.0f;
	}

	// Per-frame top-to-bottom scanline UV shear vector during camera pan/tilt angular motion.
	[[nodiscard]] simd_float2 rollingShutterSkewUv( simd_float3 camAngularVelRadPerSec,
													float viewportAspect ) const noexcept {
		if ( sensor.shutterMode != ShutterReadoutMode::RollingTopToBottom || sensor.readoutTimeMs <= 1e-5f ) {
			return simd_float2{ 0.0f, 0.0f };
		}
		const float dtReadout = sensor.readoutTimeMs * 0.001f;
		const float hFov = std::max( horizontalFovRad(), 0.05f );
		const float vFov = std::max( verticalFovRad( viewportAspect ), 0.05f );
		// Camera local basis: +X right (pitch axis), +Y up (yaw axis), +Z forward (roll axis)
		const float skewU = ( camAngularVelRadPerSec.y * dtReadout ) / hFov;
		const float skewV = ( camAngularVelRadPerSec.x * dtReadout ) / vFov;
		return simd_float2{ std::clamp( skewU, -0.25f, 0.25f ), std::clamp( skewV, -0.25f, 0.25f ) };
	}

	[[nodiscard]] static constexpr float ndStopsFromOpticalDensity( float ndOpticalDensity ) noexcept {
		return ( ndOpticalDensity > 0.0f ) ? ( ndOpticalDensity / kNdDensityPerStop ) : 0.0f;
	}

	// Exact ISO 2720 photometric EV100:
	//   Doubling ISO       -> EV100 shifts by -1.000 (linear exposure x2.000)
	//   Opening 1 T-stop   -> EV100 shifts by -1.000 (linear exposure x2.000)
	//   Adding ND 0.3      -> EV100 shifts by +1.000 (linear exposure x0.500)
	[[nodiscard]] float computeEv100( float ndOpticalDensity = 0.0f ) const noexcept {
		const float tNum = std::max( tStop(), 0.5f );
		const float tSec = std::max( shutterSpeedSec(), 1e-6f );
		const float sIso = std::max( iso, 12.5f );
		return std::log2( ( tNum * tNum ) / tSec ) - std::log2( sIso / 100.0f ) +
			   ndStopsFromOpticalDensity( ndOpticalDensity ) - exposureBiasEv;
	}

	[[nodiscard]] float linearExposureMultiplier( float ndOpticalDensity = 0.0f ) const noexcept {
		const float ev100 = computeEv100( ndOpticalDensity );
		return 1.0f / ( kIso2720CalibrationK * std::exp2( ev100 ) );
	}

	// ------------------------------------------------------------------------
	// Iconic Cinema Lens Presets
	// ------------------------------------------------------------------------
	[[nodiscard]] static PhysicalLensState preset( LensPresetId id ) noexcept {
		PhysicalLensState l{};
		switch ( id ) {
			case LensPresetId::Anamorphic40mmT2:
				l.sensor = SensorGate::fromFormat( SensorFormatId::Super35_3Perf );
				l.focalLengthMm = 40.0f;
				l.minFocalMm = 40.0f;
				l.maxFocalMm = 40.0f;
				l.targetFocalMm = 40.0f;
				l.opticalTransmission = 0.88f;
				l.setTStop( 2.0f );
				l.irisBladeCount = 7u;
				l.irisBladeCurvature = 0.15f;
				l.anamorphicSqueeze = 2.0f;
				l.anamorphicMumps = 0.18f;
				l.distortionK1 = -0.055f;
				l.distortionK2 = 0.012f;
				l.abbeNumberVd = 48.0f;
				l.lateralCaStrength = 0.45f;
				l.longitudinalCaStrength = 0.28f;
				l.naturalVignetteStrength = 0.75f;
				l.mechanicalVignetteStrength = 0.55f;
				l.exitPupilOffsetMm = 24.0f;
				l.focusBreathingStrength = 0.85f;
				break;
			case LensPresetId::CookeS4_50mmT2:
				l.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
				l.focalLengthMm = 50.0f;
				l.minFocalMm = 50.0f;
				l.maxFocalMm = 50.0f;
				l.targetFocalMm = 50.0f;
				l.opticalTransmission = 0.93f;
				l.setTStop( 2.0f );
				l.irisBladeCount = 8u;
				l.irisBladeCurvature = 0.45f;
				l.distortionK1 = -0.012f;
				l.abbeNumberVd = 64.17f;
				l.lateralCaStrength = 0.20f;
				l.longitudinalCaStrength = 0.12f;
				l.naturalVignetteStrength = 0.55f;
				l.mechanicalVignetteStrength = 0.25f;
				l.focusBreathingStrength = 0.20f;
				break;
			case LensPresetId::MasterPrime35mmT1_3:
				l.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
				l.focalLengthMm = 35.0f;
				l.minFocalMm = 35.0f;
				l.maxFocalMm = 35.0f;
				l.targetFocalMm = 35.0f;
				l.opticalTransmission = 0.96f;
				l.setTStop( 1.3f );
				l.irisBladeCount = 9u;
				l.irisBladeCurvature = 0.65f;
				l.distortionK1 = -0.004f;
				l.abbeNumberVd = 92.0f; // Apochromatic fluorite low-dispersion glass
				l.lateralCaStrength = 0.06f;
				l.longitudinalCaStrength = 0.04f;
				l.naturalVignetteStrength = 0.45f;
				l.mechanicalVignetteStrength = 0.15f;
				l.focusBreathingStrength = 0.05f;
				break;
			case LensPresetId::ParfocalZoom24_70T2_8:
				l.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
				l.focalLengthMm = 35.0f;
				l.minFocalMm = 24.0f;
				l.maxFocalMm = 70.0f;
				l.targetFocalMm = 35.0f;
				l.zoomModel = ZoomOpticalModel::Parfocal;
				l.opticalTransmission = 0.85f;
				l.setTStop( 2.8f );
				l.irisBladeCount = 9u;
				l.irisBladeCurvature = 0.40f;
				l.distortionK1 = -0.025f;
				l.abbeNumberVd = 60.0f;
				l.lateralCaStrength = 0.25f;
				l.focusBreathingStrength = 0.55f;
				break;
			case LensPresetId::Telephoto70_200T2_8:
				l.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
				l.focalLengthMm = 135.0f;
				l.minFocalMm = 70.0f;
				l.maxFocalMm = 200.0f;
				l.targetFocalMm = 135.0f;
				l.zoomModel = ZoomOpticalModel::Parfocal;
				l.opticalTransmission = 0.84f;
				l.setTStop( 2.8f );
				l.irisBladeCount = 11u;
				l.irisBladeCurvature = 0.55f;
				l.distortionK1 = +0.018f; // Mild telephoto pincushion
				l.abbeNumberVd = 78.0f;
				l.lateralCaStrength = 0.15f;
				l.naturalVignetteStrength = 0.40f;
				l.mechanicalVignetteStrength = 0.30f;
				l.focusBreathingStrength = 0.40f;
				break;
			case LensPresetId::UltraWide16mmT2_8:
				l.sensor = SensorGate::fromFormat( SensorFormatId::FullFrame_36x24 );
				l.focalLengthMm = 16.0f;
				l.minFocalMm = 16.0f;
				l.maxFocalMm = 16.0f;
				l.targetFocalMm = 16.0f;
				l.opticalTransmission = 0.90f;
				l.setTStop( 2.8f );
				l.irisBladeCount = 9u;
				l.irisBladeCurvature = 0.35f;
				l.distortionK1 = -0.095f;
				l.distortionK2 = 0.022f;
				l.abbeNumberVd = 55.0f;
				l.lateralCaStrength = 0.40f;
				l.naturalVignetteStrength = 0.90f;
				l.mechanicalVignetteStrength = 0.25f;
				l.focusBreathingStrength = 0.35f;
				break;
		}
		return l;
	}
};
static_assert( sizeof( PhysicalLensState ) <= 256u, "PhysicalLensState must remain ultra-compact (< 256 B)" );

[[nodiscard]] inline PhysicalLensState blendPhysicalLens( const PhysicalLensState& a,
														  const PhysicalLensState& b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	auto mixF = [&]( float x, float y ) noexcept { return x + ( y - x ) * u; };
	PhysicalLensState out = ( u < 0.5f ) ? a : b;
	out.sensor.widthMm = mixF( a.sensor.widthMm, b.sensor.widthMm );
	out.sensor.heightMm = mixF( a.sensor.heightMm, b.sensor.heightMm );
	out.sensor.pixelPitchUm = mixF( a.sensor.pixelPitchUm, b.sensor.pixelPitchUm );
	out.sensor.baseIso = mixF( a.sensor.baseIso, b.sensor.baseIso );
	out.sensor.dynamicRangeStops = mixF( a.sensor.dynamicRangeStops, b.sensor.dynamicRangeStops );
	out.sensor.readoutTimeMs = mixF( a.sensor.readoutTimeMs, b.sensor.readoutTimeMs );

	// Interpolate focal length in log-space for perceptually uniform optical zoom speed!
	const float logFa = std::log2( std::max( a.focalLengthMm, kLensMinFocalMm ) );
	const float logFb = std::log2( std::max( b.focalLengthMm, kLensMinFocalMm ) );
	out.focalLengthMm = std::clamp( std::exp2( mixF( logFa, logFb ) ), kLensMinFocalMm, kLensMaxFocalMm );
	out.targetFocalMm = out.focalLengthMm;
	out.minFocalMm = std::min( a.minFocalMm, b.minFocalMm );
	out.maxFocalMm = std::max( a.maxFocalMm, b.maxFocalMm );

	// Interpolate focus distance in diopter (1/z) space for optically uniform focus pulls!
	const float da = 1.0f / std::max( a.focusDistanceM, 0.1f );
	const float db = 1.0f / std::max( b.focusDistanceM, 0.1f );
	out.focusDistanceM = 1.0f / std::max( mixF( da, db ), 1e-4f );

	out.focusBreathingStrength = mixF( a.focusBreathingStrength, b.focusBreathingStrength );
	out.principalPlaneSepMm = mixF( a.principalPlaneSepMm, b.principalPlaneSepMm );
	out.nearPlaneCm = mixF( a.nearPlaneCm, b.nearPlaneCm );
	out.farPlaneCm = mixF( a.farPlaneCm, b.farPlaneCm );

	// Interpolate aperture & ISO in stops (log2) for perceptually smooth exposure transitions!
	out.apertureFStop = std::exp2( mixF( std::log2( std::max( a.apertureFStop, 0.5f ) ),
										 std::log2( std::max( b.apertureFStop, 0.5f ) ) ) );
	out.opticalTransmission = mixF( a.opticalTransmission, b.opticalTransmission );
	out.irisBladeCurvature = mixF( a.irisBladeCurvature, b.irisBladeCurvature );
	out.irisRotationRad = mixF( a.irisRotationRad, b.irisRotationRad );

	out.anamorphicSqueeze = mixF( a.anamorphicSqueeze, b.anamorphicSqueeze );
	out.anamorphicMumps = mixF( a.anamorphicMumps, b.anamorphicMumps );
	out.distortionK1 = mixF( a.distortionK1, b.distortionK1 );
	out.distortionK2 = mixF( a.distortionK2, b.distortionK2 );
	out.distortionK3 = mixF( a.distortionK3, b.distortionK3 );
	out.distortionP1 = mixF( a.distortionP1, b.distortionP1 );
	out.distortionP2 = mixF( a.distortionP2, b.distortionP2 );

	out.abbeNumberVd = mixF( a.abbeNumberVd, b.abbeNumberVd );
	out.lateralCaStrength = mixF( a.lateralCaStrength, b.lateralCaStrength );
	out.longitudinalCaStrength = mixF( a.longitudinalCaStrength, b.longitudinalCaStrength );
	out.naturalVignetteStrength = mixF( a.naturalVignetteStrength, b.naturalVignetteStrength );
	out.mechanicalVignetteStrength = mixF( a.mechanicalVignetteStrength, b.mechanicalVignetteStrength );
	out.exitPupilOffsetMm = mixF( a.exitPupilOffsetMm, b.exitPupilOffsetMm );

	out.shutterAngleDeg = mixF( a.shutterAngleDeg, b.shutterAngleDeg );
	out.frameRateFps = mixF( a.frameRateFps, b.frameRateFps );
	out.iso = std::exp2( mixF( std::log2( std::max( a.iso, 12.5f ) ), std::log2( std::max( b.iso, 12.5f ) ) ) );
	out.exposureBiasEv = mixF( a.exposureBiasEv, b.exposureBiasEv );
	out.lensShiftNdcX = mixF( a.lensShiftNdcX, b.lensShiftNdcX );
	out.lensShiftNdcY = mixF( a.lensShiftNdcY, b.lensShiftNdcY );
	return out;
}

// ============================================================================
// Fluent PhysicalLensBuilder (Zero-Allocation Ergonomic Configuration)
// ============================================================================
class PhysicalLensBuilder {
	PhysicalLensState state_{};

public:
	PhysicalLensBuilder() = default;
	explicit PhysicalLensBuilder( LensPresetId presetId ) noexcept
		: state_( PhysicalLensState::preset( presetId ) ) {}

	PhysicalLensBuilder& sensor( SensorFormatId fmt ) noexcept {
		state_.sensor = SensorGate::fromFormat( fmt );
		return *this;
	}
	PhysicalLensBuilder& customSensor( float widthMm, float heightMm, float pixelPitchUm = 5.5f,
									   float readoutMs = 0.0f ) noexcept {
		state_.sensor.formatId = SensorFormatId::Custom;
		state_.sensor.widthMm = std::max( widthMm, 4.0f );
		state_.sensor.heightMm = std::max( heightMm, 3.0f );
		state_.sensor.pixelPitchUm = std::max( pixelPitchUm, 0.5f );
		state_.sensor.readoutTimeMs = std::max( readoutMs, 0.0f );
		state_.sensor.shutterMode =
			( readoutMs > 0.0f ) ? ShutterReadoutMode::RollingTopToBottom : ShutterReadoutMode::Global;
		return *this;
	}
	PhysicalLensBuilder& focalMm( float mm ) noexcept {
		const float clamped = std::clamp( mm, kLensMinFocalMm, kLensMaxFocalMm );
		if ( state_.minFocalMm == state_.maxFocalMm ) {
			state_.minFocalMm = clamped;
			state_.maxFocalMm = clamped;
		} else {
			state_.minFocalMm = std::min( state_.minFocalMm, clamped );
			state_.maxFocalMm = std::max( state_.maxFocalMm, clamped );
		}
		state_.focalLengthMm = clamped;
		state_.targetFocalMm = clamped;
		return *this;
	}
	PhysicalLensBuilder& zoomRangeMm( float minMm, float maxMm,
									  ZoomOpticalModel model = ZoomOpticalModel::Parfocal ) noexcept {
		state_.minFocalMm = std::clamp( minMm, kLensMinFocalMm, kLensMaxFocalMm );
		state_.maxFocalMm = std::clamp( maxMm, state_.minFocalMm, kLensMaxFocalMm );
		state_.zoomModel = model;
		state_.focalLengthMm = std::clamp( state_.focalLengthMm, state_.minFocalMm, state_.maxFocalMm );
		state_.targetFocalMm = state_.focalLengthMm;
		return *this;
	}
	PhysicalLensBuilder& varifocal( float shiftCoeff = 0.08f ) noexcept {
		state_.zoomModel = ZoomOpticalModel::Varifocal;
		state_.varifocalShiftCoeff = shiftCoeff;
		return *this;
	}
	PhysicalLensBuilder& focusDistanceM( float distM ) noexcept {
		state_.focusDistanceM = std::max( distM, 0.1f );
		return *this;
	}
	PhysicalLensBuilder& focusBreathing( float strength ) noexcept {
		state_.focusBreathingStrength = std::clamp( strength, -0.5f, 1.5f );
		return *this;
	}
	PhysicalLensBuilder& fStop( float fNum ) noexcept {
		state_.apertureFStop = std::clamp( fNum, 0.7f, 64.0f );
		return *this;
	}
	PhysicalLensBuilder& tStop( float tNum ) noexcept {
		state_.setTStop( tNum );
		return *this;
	}
	PhysicalLensBuilder& transmission( float tau ) noexcept {
		state_.opticalTransmission = std::clamp( tau, 0.1f, 1.0f );
		return *this;
	}
	PhysicalLensBuilder& irisBlades( uint8_t count, float curvature = 0.25f, float rotRad = 0.0f ) noexcept {
		state_.irisBladeCount = count;
		state_.irisBladeCurvature = std::clamp( curvature, 0.0f, 1.0f );
		state_.irisRotationRad = rotRad;
		return *this;
	}
	PhysicalLensBuilder& anamorphic( float squeeze, float mumps = 0.12f ) noexcept {
		state_.anamorphicSqueeze = std::clamp( squeeze, 1.0f, 3.0f );
		state_.anamorphicMumps = std::clamp( mumps, 0.0f, 1.0f );
		return *this;
	}
	PhysicalLensBuilder& distortion( float k1, float k2 = 0.0f, float k3 = 0.0f, float p1 = 0.0f,
									 float p2 = 0.0f ) noexcept {
		state_.distortionK1 = k1;
		state_.distortionK2 = k2;
		state_.distortionK3 = k3;
		state_.distortionP1 = p1;
		state_.distortionP2 = p2;
		return *this;
	}
	PhysicalLensBuilder& abbeNumber( float vd, float lateralStrength = 0.25f,
									 float longitudinalStrength = 0.15f ) noexcept {
		state_.abbeNumberVd = std::clamp( vd, 15.0f, 120.0f );
		state_.lateralCaStrength = std::max( lateralStrength, 0.0f );
		state_.longitudinalCaStrength = std::max( longitudinalStrength, 0.0f );
		return *this;
	}
	PhysicalLensBuilder& vignetting( float naturalCos4, float mechanicalCatsEye,
									 float exitPupilOffsetMm = 18.0f ) noexcept {
		state_.naturalVignetteStrength = std::clamp( naturalCos4, 0.0f, 1.5f );
		state_.mechanicalVignetteStrength = std::clamp( mechanicalCatsEye, 0.0f, 1.5f );
		state_.exitPupilOffsetMm = std::max( exitPupilOffsetMm, 0.0f );
		return *this;
	}
	PhysicalLensBuilder& shutterAngle( float deg, float fps = 24.0f ) noexcept {
		state_.shutterAngleDeg = std::clamp( deg, kMinRotaryShutterDeg, 360.0f );
		state_.frameRateFps = std::clamp( fps, 1.0f, 480.0f );
		return *this;
	}
	PhysicalLensBuilder& rollingShutterMs( float readoutMs ) noexcept {
		state_.sensor.readoutTimeMs = std::max( readoutMs, 0.0f );
		state_.sensor.shutterMode =
			( readoutMs > 0.0f ) ? ShutterReadoutMode::RollingTopToBottom : ShutterReadoutMode::Global;
		return *this;
	}
	PhysicalLensBuilder& globalShutter() noexcept {
		state_.sensor.readoutTimeMs = 0.0f;
		state_.sensor.shutterMode = ShutterReadoutMode::Global;
		return *this;
	}
	PhysicalLensBuilder& iso( float isoVal, float biasEv = 0.0f ) noexcept {
		state_.iso = std::clamp( isoVal, 25.0f, 409600.0f );
		state_.exposureBiasEv = std::clamp( biasEv, -10.0f, 10.0f );
		return *this;
	}
	PhysicalLensBuilder& infiniteFarPlane( bool enable = true ) noexcept {
		state_.useInfiniteFarPlane = enable ? 1u : 0u;
		return *this;
	}

	[[nodiscard]] PhysicalLensState build() const noexcept { return state_; }
};

// ============================================================================
// Motorized Follow-Focus / Autofocus Puller (Diopter-Space FIZ Motor, 64 B)
// ============================================================================
struct AutofocusPuller {
	float currentDiopter = 1.0f / 3.5f;
	float diopterVel = 0.0f;
	float targetDiopter = 1.0f / 3.5f;
	float rackStartDiopter = 1.0f / 3.5f;
	float rackElapsedSec = 0.0f;
	float rackDurationSec = 0.0f;

	float maxSpeedDioptersPerSec = 4.5f; // Physical FIZ motor speed limit (Preston/cforce class)
	float maxAccelDioptersPerSec2 = 36.0f;
	float naturalOmega = 14.0f; // Servo bandwidth (rad/s)
	float dampingRatio = 1.0f;	// 1.0 = critically damped, 0.75 = subtle human puller overshoot
	float minFocusM = 0.25f;
	float maxFocusM = 1000.0f;
	float contrastHuntPhase = 0.0f;
	float contrastHuntAmp = 0.015f;

	AutofocusMode mode = AutofocusMode::Manual;
	uint8_t locked = 1u;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;

	[[nodiscard]] float clampDiopter( float d ) const noexcept {
		const float dMin = 1.0f / std::max( maxFocusM, 1.0f );
		const float dMax = 1.0f / std::max( minFocusM, 0.05f );
		return std::clamp( d, dMin, dMax );
	}

	[[nodiscard]] float currentFocusDistanceM() const noexcept {
		return 1.0f / std::max( currentDiopter, 1e-5f );
	}

	[[nodiscard]] float targetFocusDistanceM() const noexcept {
		return 1.0f / std::max( targetDiopter, 1e-5f );
	}

	void snapToDistanceM( float distM ) noexcept {
		const float d = clampDiopter( 1.0f / std::max( distM, minFocusM ) );
		currentDiopter = d;
		targetDiopter = d;
		rackStartDiopter = d;
		diopterVel = 0.0f;
		rackElapsedSec = rackDurationSec;
		locked = 1u;
	}

	void beginRackFocus( float fromDistM, float toDistM, float durationSec ) noexcept {
		mode = AutofocusMode::RackFocus;
		rackStartDiopter = clampDiopter( 1.0f / std::max( fromDistM, minFocusM ) );
		targetDiopter = clampDiopter( 1.0f / std::max( toDistM, minFocusM ) );
		currentDiopter = rackStartDiopter;
		diopterVel = 0.0f;
		rackElapsedSec = 0.0f;
		rackDurationSec = std::max( durationSec, 1e-4f );
		locked = 0u;
	}

	void setTargetDistanceM( float distM,
							 AutofocusMode newMode = AutofocusMode::ContinuousPhaseDetectAF ) noexcept {
		mode = newMode;
		const float newTarget = clampDiopter( 1.0f / std::max( distM, minFocusM ) );
		if ( std::abs( newTarget - targetDiopter ) > 5e-3f ) {
			contrastHuntPhase = 0.0f;
			locked = 0u;
		}
		targetDiopter = newTarget;
	}

	void setTargetWorldPoint( simd_float3 cameraPosCm, simd_float3 cameraForward, simd_float3 targetPosCm,
							  AutofocusMode newMode = AutofocusMode::ContinuousPhaseDetectAF ) noexcept {
		const float depthCm = simd_dot( targetPosCm - cameraPosCm, cameraForward );
		const float depthM = std::max( depthCm * 0.01f, minFocusM );
		setTargetDistanceM( depthM, newMode );
	}

	// Deterministic zero-alloc FIZ motor update; returns updated focus distance in metres.
	float step( float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return currentFocusDistanceM();
		}
		if ( mode == AutofocusMode::Manual ) {
			currentDiopter = clampDiopter( targetDiopter );
			diopterVel = 0.0f;
			locked = 1u;
			return currentFocusDistanceM();
		}
		if ( mode == AutofocusMode::RackFocus ) {
			rackElapsedSec = std::min( rackElapsedSec + dtSec, rackDurationSec );
			const float u = std::clamp( rackElapsedSec / std::max( rackDurationSec, 1e-4f ), 0.0f, 1.0f );
			// C2 quintic smootherstep in diopter space (zero jerk at rack start and settle)
			const float s = u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
			const float prev = currentDiopter;
			currentDiopter = clampDiopter( rackStartDiopter + ( targetDiopter - rackStartDiopter ) * s );
			diopterVel = ( currentDiopter - prev ) / dtSec;
			if ( u >= 1.0f - 1e-6f ) {
				locked = 1u;
			}
			return currentFocusDistanceM();
		}

		// Sub-step torque-limited 2nd-order servo for unconditional stability at arbitrary dt
		const uint32_t substeps = ( dtSec > 1.0f / 60.0f ) ? 4u : 2u;
		const float h = dtSec / static_cast<float>( substeps );
		const float w = std::max( naturalOmega, 1.0f );
		const float zeta = std::clamp( dampingRatio, 0.35f, 2.0f );

		float desired = targetDiopter;
		if ( mode == AutofocusMode::ContrastDetectAF && locked == 0u ) {
			contrastHuntPhase += dtSec;
			const float env = std::exp( -6.0f * contrastHuntPhase );
			desired =
				clampDiopter( targetDiopter + contrastHuntAmp * env * std::sin( 24.0f * contrastHuntPhase ) );
		}

		for ( uint32_t s = 0u; s < substeps; ++s ) {
			const float err = desired - currentDiopter;
			float accel = ( w * w ) * err - ( 2.0f * zeta * w ) * diopterVel;
			accel = std::clamp( accel, -maxAccelDioptersPerSec2, maxAccelDioptersPerSec2 );
			diopterVel = std::clamp( diopterVel + accel * h, -maxSpeedDioptersPerSec, maxSpeedDioptersPerSec );
			currentDiopter = clampDiopter( currentDiopter + diopterVel * h );
		}

		if ( std::abs( targetDiopter - currentDiopter ) < 2e-3f && std::abs( diopterVel ) < 5e-3f ) {
			if ( mode != AutofocusMode::ContrastDetectAF || contrastHuntPhase > 0.25f ) {
				locked = 1u;
			}
		} else {
			locked = 0u;
		}
		return currentFocusDistanceM();
	}
};
static_assert( sizeof( AutofocusPuller ) == 60u );

// ============================================================================
// Photometric Auto-Exposure Meter (NEON-Accelerated, 0 Allocs, 48 Bytes)
// ============================================================================
struct AutoExposureMeter {
	float adaptedEv100 = 8.0f;
	float targetEv100 = 8.0f;
	float minEv100 = -4.0f;
	float maxEv100 = 18.0f;
	float adaptSpeedBrightToDark = 1.6f; // Eye/iris opens slower in dark
	float adaptSpeedDarkToBright = 3.5f; // Eye/iris stops down faster in bright glare
	float keyValue = 0.18f;				 // 18% middle-grey photometric target
	float exposureCompEv = 0.0f;
	float lowPercentile = 0.10f;
	float highPercentile = 0.95f;
	float spotRadiusNorm = 0.12f;

	ExposureMeterMode mode = ExposureMeterMode::CenterWeighted;
	uint8_t initialized = 0u;
	uint8_t pad0 = 0u;
	uint8_t pad1 = 0u;

	[[nodiscard]] float ev100FromSceneLuminance( float avgLuma ) const noexcept {
		// Standard ISO 2720 reflected-light meter: EV100 = log2(L_avg * S / K), with S/K = 100/12.5 = 8.0
		const float safeLuma = std::max( avgLuma, 1e-4f );
		const float keyScale = 0.18f / std::max( keyValue, 0.01f );
		const float rawEv = std::log2( safeLuma * 8.0f * keyScale ) - exposureCompEv;
		return std::clamp( rawEv, minEv100, maxEv100 );
	}

	// Zero-allocation NEON-accelerated metering across a 2D linear-luminance grid (e.g. 64x36 downsample).
	[[nodiscard]] float measureGridLuminance( std::span<const float> lumaGrid, uint32_t gridW,
											  uint32_t gridH ) const noexcept {
		if ( lumaGrid.empty() || gridW == 0u || gridH == 0u ||
			 lumaGrid.size() < size_t( gridW ) * size_t( gridH ) ) {
			return 0.18f;
		}

		if ( mode == ExposureMeterMode::HistogramTrimmed ) {
			// Fixed 64-bin stack histogram (zero heap allocs) spanning log2 luminance [-10 .. +16]
			constexpr uint32_t kBins = 64u;
			constexpr float kMinLog = -10.0f;
			constexpr float kMaxLog = 16.0f;
			constexpr float kInvRange = 1.0f / ( kMaxLog - kMinLog );
			std::array<uint32_t, kBins> hist{};
			const size_t total = size_t( gridW ) * size_t( gridH );
			for ( size_t i = 0u; i < total; ++i ) {
				const float l = std::max( lumaGrid[i], 1e-4f );
				const float norm = std::clamp( ( std::log2( l ) - kMinLog ) * kInvRange, 0.0f, 0.9999f );
				++hist[static_cast<uint32_t>( norm * float( kBins ) )];
			}
			const uint64_t loRank =
				static_cast<uint64_t>( float( total ) * std::clamp( lowPercentile, 0.0f, 0.95f ) );
			const uint64_t hiRank = static_cast<uint64_t>(
				float( total ) * std::clamp( highPercentile, lowPercentile + 0.01f, 1.0f ) );
			uint64_t seen = 0u;
			double weightedLogSum = 0.0;
			uint64_t weightCount = 0u;
			for ( uint32_t b = 0u; b < kBins; ++b ) {
				const uint64_t bStart = seen;
				const uint64_t bEnd = seen + hist[b];
				seen = bEnd;
				const uint64_t c0 = std::max( bStart, loRank );
				const uint64_t c1 = std::min( bEnd, hiRank );
				if ( c1 > c0 ) {
					const float binLog =
						kMinLog + ( ( float( b ) + 0.5f ) / float( kBins ) ) * ( kMaxLog - kMinLog );
					weightedLogSum += double( c1 - c0 ) * double( binLog );
					weightCount += ( c1 - c0 );
				}
			}
			const float avgLog =
				( weightCount > 0u ) ? static_cast<float>( weightedLogSum / double( weightCount ) ) : -2.47f;
			return std::exp2( avgLog );
		}

		const float invW = 1.0f / static_cast<float>( gridW );
		const float invH = 1.0f / static_cast<float>( gridH );
		const float spotR2 = std::max( spotRadiusNorm * spotRadiusNorm, 1e-4f );
		double sumWeighted = 0.0;
		double sumWeights = 0.0;

		for ( uint32_t y = 0u; y < gridH; ++y ) {
			const float ny = ( ( float( y ) + 0.5f ) * invH ) * 2.0f - 1.0f;
			const float ny2 = ny * ny;
			const float* row = lumaGrid.data() + size_t( y ) * size_t( gridW );

			uint32_t x = 0u;
#if defined( __aarch64__ )
			if ( mode == ExposureMeterMode::CenterWeighted || mode == ExposureMeterMode::MatrixEvaluative ) {
				float32x4_t accNum = vdupq_n_f32( 0.0f );
				float32x4_t accDen = vdupq_n_f32( 0.0f );
				const float32x4_t vInvW = vdupq_n_f32( invW * 2.0f );
				const float32x4_t vHalfOff = { 0.5f, 1.5f, 2.5f, 3.5f };
				const float32x4_t vOne = vdupq_n_f32( 1.0f );
				const float32x4_t vNy2 = vdupq_n_f32( ny2 );
				const float32x4_t vMinL = vdupq_n_f32( 1e-4f );
				const float32x4_t vMaxL = vdupq_n_f32( 1e4f );
				const float falloff = ( mode == ExposureMeterMode::CenterWeighted ) ? 1.8f : 0.45f;
				const float32x4_t vFall = vdupq_n_f32( falloff );

				for ( ; x + 4u <= gridW; x += 4u ) {
					const float32x4_t vx = vaddq_f32( vdupq_n_f32( float( x ) ), vHalfOff );
					const float32x4_t nx = vsubq_f32( vmulq_f32( vx, vInvW ), vOne );
					const float32x4_t r2 = vmlaq_f32( vNy2, nx, nx );
					// Rational Gaussian-like radial weight 1 / (1 + falloff * r^2) (zero exp calls!)
					const float32x4_t w = vdivq_f32( vOne, vmlaq_f32( vOne, vFall, r2 ) );
					const float32x4_t l = vminq_f32( vmaxq_f32( vld1q_f32( row + x ), vMinL ), vMaxL );
					accNum = vmlaq_f32( accNum, l, w );
					accDen = vaddq_f32( accDen, w );
				}
				sumWeighted += double( vaddvq_f32( accNum ) );
				sumWeights += double( vaddvq_f32( accDen ) );
			}
#endif
			for ( ; x < gridW; ++x ) {
				const float nx = ( ( float( x ) + 0.5f ) * invW ) * 2.0f - 1.0f;
				const float r2 = nx * nx + ny2;
				float w = 1.0f;
				if ( mode == ExposureMeterMode::Spot ) {
					w = ( r2 <= spotR2 ) ? 1.0f : 0.0f;
				} else if ( mode == ExposureMeterMode::CenterWeighted ) {
					w = 1.0f / ( 1.0f + 1.8f * r2 );
				} else if ( mode == ExposureMeterMode::MatrixEvaluative ) {
					w = 1.0f / ( 1.0f + 0.45f * r2 );
				}
				const float l = std::clamp( row[x], 1e-4f, 1e4f );
				sumWeighted += double( l ) * double( w );
				sumWeights += double( w );
			}
		}

		return ( sumWeights > 1e-6 ) ? static_cast<float>( sumWeighted / sumWeights ) : 0.18f;
	}

	float step( float measuredSceneLuma, float dtSec ) noexcept {
		if ( mode == ExposureMeterMode::Manual ) {
			return adaptedEv100;
		}
		targetEv100 = ev100FromSceneLuminance( measuredSceneLuma );
		if ( initialized == 0u || dtSec <= 0.0f ) {
			adaptedEv100 = targetEv100;
			initialized = 1u;
			return adaptedEv100;
		}
		const float speed = ( targetEv100 > adaptedEv100 ) ? adaptSpeedDarkToBright : adaptSpeedBrightToDark;
		const float alpha = 1.0f - std::exp( -std::max( speed, 0.05f ) * dtSec );
		adaptedEv100 = std::clamp( adaptedEv100 + ( targetEv100 - adaptedEv100 ) * alpha, minEv100, maxEv100 );
		return adaptedEv100;
	}

	[[nodiscard]] float linearExposureMultiplier() const noexcept {
		return 1.0f / ( kIso2720CalibrationK * std::exp2( adaptedEv100 ) );
	}
};
static_assert( sizeof( AutoExposureMeter ) == 48u );

// ============================================================================
// Strict Mirrored Config Schema: Engine/Config/Camera/physical_lens_config.json
// ============================================================================
struct PhysicalLensConfig {
	PhysicalLensState defaultLens{};
	AutofocusPuller defaultAutofocus{};
	AutoExposureMeter defaultExposureMeter{};

	[[nodiscard]] static SensorFormatId parseSensorFormat( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "super35_3perf" )
			return SensorFormatId::Super35_3Perf;
		if ( s == "full_frame_36x24" )
			return SensorFormatId::FullFrame_36x24;
		if ( s == "vista_vision" )
			return SensorFormatId::VistaVision;
		if ( s == "arri_alexa_65" )
			return SensorFormatId::ArriAlexa65;
		if ( s == "imax_70mm_15perf" )
			return SensorFormatId::Imax70mm_15Perf;
		if ( s == "micro_four_thirds" )
			return SensorFormatId::MicroFourThirds;
		if ( s == "custom" )
			return SensorFormatId::Custom;
		ok = false;
		return SensorFormatId::FullFrame_36x24;
	}

	[[nodiscard]] static engine::core::ConfigResult<PhysicalLensConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PhysicalLensConfig cfg{};

		r.requireObject( "sensor", [&]( engine::core::ConfigReader& s ) {
			const std::string fmtStr = s.requireString( "format" );
			bool fmtOk = false;
			const SensorFormatId fmtId = parseSensorFormat( fmtStr, fmtOk );
			if ( !fmtOk && s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "format",
						"unknown sensor format '" + fmtStr + "'" );
			}
			cfg.defaultLens.sensor = SensorGate::fromFormat( fmtId );
			cfg.defaultLens.sensor.widthMm = s.requireFloat( "width_mm", 4.0f, 100.0f );
			cfg.defaultLens.sensor.heightMm = s.requireFloat( "height_mm", 3.0f, 80.0f );
			cfg.defaultLens.sensor.pixelPitchUm = s.requireFloat( "pixel_pitch_um", 0.5f, 30.0f );
			cfg.defaultLens.sensor.baseIso = s.requireFloat( "base_iso", 25.0f, 102400.0f );
			cfg.defaultLens.sensor.dynamicRangeStops = s.requireFloat( "dynamic_range_stops", 6.0f, 24.0f );
			cfg.defaultLens.sensor.readoutTimeMs = s.requireFloat( "readout_time_ms", 0.0f, 50.0f );
			const std::string shutterStr = s.requireString( "shutter_readout_mode" );
			if ( shutterStr == "global" ) {
				cfg.defaultLens.sensor.shutterMode = ShutterReadoutMode::Global;
			} else if ( shutterStr == "rolling" ) {
				cfg.defaultLens.sensor.shutterMode = ShutterReadoutMode::RollingTopToBottom;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "shutter_readout_mode",
						"expected 'global' or 'rolling'" );
			}
		} );

		r.requireObject( "optics", [&]( engine::core::ConfigReader& o ) {
			cfg.defaultLens.focalLengthMm =
				o.requireFloat( "focal_length_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.defaultLens.minFocalMm = o.requireFloat( "min_focal_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.defaultLens.maxFocalMm = o.requireFloat( "max_focal_mm", kLensMinFocalMm, kLensMaxFocalMm );
			cfg.defaultLens.targetFocalMm = cfg.defaultLens.focalLengthMm;
			cfg.defaultLens.zoomOmega = o.requireFloat( "zoom_omega", 0.5f, 100.0f );
			const std::string zoomStr = o.requireString( "zoom_model" );
			if ( zoomStr == "parfocal" ) {
				cfg.defaultLens.zoomModel = ZoomOpticalModel::Parfocal;
			} else if ( zoomStr == "varifocal" ) {
				cfg.defaultLens.zoomModel = ZoomOpticalModel::Varifocal;
			} else if ( o.ok() ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "zoom_model",
						"expected 'parfocal' or 'varifocal'" );
			}
			cfg.defaultLens.focusDistanceM = o.requireFloat( "focus_distance_m", 0.1f, 10000.0f );
			cfg.defaultLens.focusBreathingStrength = o.requireFloat( "focus_breathing_strength", -0.5f, 1.5f );
			cfg.defaultLens.principalPlaneSepMm = o.requireFloat( "principal_plane_sep_mm", -50.0f, 100.0f );
			cfg.defaultLens.varifocalShiftCoeff = o.requireFloat( "varifocal_shift_coeff", -1.0f, 1.0f );
			cfg.defaultLens.nearPlaneCm = o.requireFloat( "near_plane_cm", 0.1f, 1000.0f );
			cfg.defaultLens.farPlaneCm = o.requireFloat( "far_plane_cm", 100.0f, 10000000.0f );
			cfg.defaultLens.useInfiniteFarPlane = o.requireBool( "use_infinite_far_plane" ) ? 1u : 0u;
			cfg.defaultLens.apertureFStop = o.requireFloat( "aperture_fstop", 0.7f, 64.0f );
			cfg.defaultLens.opticalTransmission = o.requireFloat( "optical_transmission", 0.25f, 1.0f );
			cfg.defaultLens.irisBladeCount =
				static_cast<uint8_t>( o.requireUint( "iris_blade_count", 0u, 15u ) );
			cfg.defaultLens.irisBladeCurvature = o.requireFloat( "iris_blade_curvature", 0.0f, 1.0f );
			cfg.defaultLens.irisRotationRad = o.requireFloat( "iris_rotation_rad", -kLensPi, kLensPi );
			cfg.defaultLens.anamorphicSqueeze = o.requireFloat( "anamorphic_squeeze", 1.0f, 3.0f );
			cfg.defaultLens.anamorphicMumps = o.requireFloat( "anamorphic_mumps", 0.0f, 1.0f );
			cfg.defaultLens.distortionK1 = o.requireFloat( "distortion_k1", -1.0f, 1.0f );
			cfg.defaultLens.distortionK2 = o.requireFloat( "distortion_k2", -1.0f, 1.0f );
			cfg.defaultLens.distortionK3 = o.requireFloat( "distortion_k3", -1.0f, 1.0f );
			cfg.defaultLens.distortionP1 = o.requireFloat( "distortion_p1", -0.5f, 0.5f );
			cfg.defaultLens.distortionP2 = o.requireFloat( "distortion_p2", -0.5f, 0.5f );
			cfg.defaultLens.abbeNumberVd = o.requireFloat( "abbe_number_vd", 15.0f, 120.0f );
			cfg.defaultLens.lateralCaStrength = o.requireFloat( "lateral_ca_strength", 0.0f, 4.0f );
			cfg.defaultLens.longitudinalCaStrength = o.requireFloat( "longitudinal_ca_strength", 0.0f, 4.0f );
			cfg.defaultLens.naturalVignetteStrength = o.requireFloat( "natural_vignette_strength", 0.0f, 1.5f );
			cfg.defaultLens.mechanicalVignetteStrength =
				o.requireFloat( "mechanical_vignette_strength", 0.0f, 1.5f );
			cfg.defaultLens.exitPupilOffsetMm = o.requireFloat( "exit_pupil_offset_mm", 0.0f, 100.0f );
			cfg.defaultLens.shutterAngleDeg = o.requireFloat( "shutter_angle_deg", 11.25f, 360.0f );
			cfg.defaultLens.frameRateFps = o.requireFloat( "frame_rate_fps", 1.0f, 480.0f );
			cfg.defaultLens.iso = o.requireFloat( "iso", 25.0f, 409600.0f );
			cfg.defaultLens.exposureBiasEv = o.requireFloat( "exposure_bias_ev", -10.0f, 10.0f );
		} );

		r.requireObject( "autofocus", [&]( engine::core::ConfigReader& af ) {
			cfg.defaultAutofocus.maxSpeedDioptersPerSec =
				af.requireFloat( "max_speed_diopters_per_sec", 0.1f, 30.0f );
			cfg.defaultAutofocus.maxAccelDioptersPerSec2 =
				af.requireFloat( "max_accel_diopters_per_sec2", 0.5f, 200.0f );
			cfg.defaultAutofocus.naturalOmega = af.requireFloat( "natural_omega", 0.5f, 100.0f );
			cfg.defaultAutofocus.dampingRatio = af.requireFloat( "damping_ratio", 0.35f, 2.0f );
			cfg.defaultAutofocus.minFocusM = af.requireFloat( "min_focus_m", 0.05f, 10.0f );
			cfg.defaultAutofocus.maxFocusM = af.requireFloat( "max_focus_m", 10.0f, 100000.0f );
			cfg.defaultAutofocus.contrastHuntAmp = af.requireFloat( "contrast_hunt_amp", 0.0f, 0.25f );
		} );

		r.requireObject( "auto_exposure", [&]( engine::core::ConfigReader& ae ) {
			cfg.defaultExposureMeter.minEv100 = ae.requireFloat( "min_ev100", -16.0f, 20.0f );
			cfg.defaultExposureMeter.maxEv100 = ae.requireFloat( "max_ev100", -12.0f, 24.0f );
			cfg.defaultExposureMeter.adaptSpeedBrightToDark =
				ae.requireFloat( "adapt_speed_bright_to_dark", 0.05f, 30.0f );
			cfg.defaultExposureMeter.adaptSpeedDarkToBright =
				ae.requireFloat( "adapt_speed_dark_to_bright", 0.05f, 30.0f );
			cfg.defaultExposureMeter.keyValue = ae.requireFloat( "key_value", 0.01f, 2.0f );
			cfg.defaultExposureMeter.exposureCompEv = ae.requireFloat( "exposure_comp_ev", -10.0f, 10.0f );
			cfg.defaultExposureMeter.lowPercentile = ae.requireFloat( "low_percentile", 0.0f, 0.95f );
			cfg.defaultExposureMeter.highPercentile = ae.requireFloat( "high_percentile", 0.05f, 1.0f );
			cfg.defaultExposureMeter.spotRadiusNorm = ae.requireFloat( "spot_radius_norm", 0.01f, 0.9f );
		} );

		if ( r.ok() && !cfg.defaultLens.useInfiniteFarPlane &&
			 cfg.defaultLens.farPlaneCm < cfg.defaultLens.nearPlaneCm + 1.f )
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "optics.far_plane_cm",
					"finite projection requires at least one centimetre of depth" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhysicalLensConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhysicalLensConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhysicalLensConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhysicalLensConfig>( "Camera/PhysicalLens" );
	}
};

} // namespace engine::camera
