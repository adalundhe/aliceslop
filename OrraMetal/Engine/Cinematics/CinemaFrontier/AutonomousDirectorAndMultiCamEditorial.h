#pragma once
#ifndef ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_H
#define ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_H

// ============================================================================
// OrraMetal Cinema Frontier Lane 2:
//   Autonomous Director, Virtual 1st AC, Live Multi-Cam Switcher &
//   Non-Linear Editorial Conform Engine
//
// Shared Pure C++20 Domain Types, Strict Mirrored Config Schema & ABI
//
// Coordinate & Timebase Conventions (aligned with GenreCamerasAndFrontierCinematics):
//   - World space: right-handed Z-up (+Z up), metres (m)
//   - Camera local basis: +X right, +Y up, -Z forward (det([R, U, -F]) == +1)
//   - Exact rational tick base: 24,000,000 ticks/sec (exact for 24/25/30/60/120
//     and NTSC 23.976 / 29.97 / 59.94)
//   - 100% engine-generic (zero game/project symbols or dependencies)
//   - Zero hardcoded policy caps: all limits & thresholds load strictly from
//     Engine/Config/Cinematics/CinemaFrontier/
//       autonomous_director_and_multi_cam_editorial_config.json
// ============================================================================

#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.h"
#include "Engine/Core/Config.hpp"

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
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::cinematics::cinema_frontier {

// ============================================================================
// Immutable Mathematical & Industry Standard Constants (Zero Policy Limits)
// ============================================================================
inline constexpr float kCinemaPi = 3.14159265358979323846f;
inline constexpr float kCinemaTwoPi = 6.28318530717958647692f;
inline constexpr float kCinemaHalfPi = 1.57079632679489661923f;
inline constexpr float kCinemaDegToRad = 0.01745329251994329577f;
inline constexpr float kCinemaRadToDeg = 57.2957795130823208768f;
inline constexpr float kCinemaGravityMps2 = 9.80665f;
inline constexpr int64_t kCinemaTicksPerSecond = 24'000'000LL;

// Anatomical joint crop band indices & bitmasks matching ActorStagePose::jointHeights[4].
enum ActorJointBand : uint32_t {
	kJointBandAnkle = 0u,
	kJointBandKnee = 1u,
	kJointBandWristHip = 2u,
	kJointBandNeck = 3u,
	kJointBandCount = 4u,
};

inline constexpr uint32_t kJointCropMaskAnkle = 1u << kJointBandAnkle;
inline constexpr uint32_t kJointCropMaskKnee = 1u << kJointBandKnee;
inline constexpr uint32_t kJointCropMaskWristHip = 1u << kJointBandWristHip;
inline constexpr uint32_t kJointCropMaskNeck = 1u << kJointBandNeck;

// ============================================================================
// Core Enumerations
// ============================================================================

enum OperatorRigKind : uint32_t {
	kRigLockedTripod = 0u,
	kRigHandheldShoulder = 1u,
	kRigSteadicamIsoElastic = 2u,
	kRigThreeAxisGimbal = 3u,
	kRigDollyOnRails = 4u,
	kRigTechnocrane = 5u,
	kRigRussianArmVehicle = 6u,
};

enum MultiCamCutKind : uint32_t {
	kCutHard = 0u,
	kCutJCutAudioLead = 1u,
	kCutLCutAudioTrail = 2u,
	kCutMatchOnAction = 3u,
	kCutWhipPanOner = 4u,
	kCutForegroundWipeOner = 5u,
	kCutGameplayHandoff = 6u,
};

enum AspectRatioPreset : uint32_t {
	kAspect137Academy = 0u,
	kAspect143Imax = 1u,
	kAspect166European = 2u,
	kAspect185Flat = 3u,
	kAspect200Univisium = 4u,
	kAspect239Scope = 5u,
};

enum SwitcherControlMode : uint32_t {
	kSwitcherManual = 0u,
	kSwitcherBeatLocked = 1u,
	kSwitcherMatchOnAction = 2u,
	kSwitcherAiGrammarDirector = 3u,
};

enum EnsembleShotScale : uint32_t {
	kShotScaleAutoEnsemble = 0u,
	kShotScaleFullBody = 1u,
	kShotScaleCowboyMid = 2u,
	kShotScaleMediumClose = 3u,
};

enum EditorialTrackKind : uint32_t {
	kTrackVideo = 0u,
	kTrackAudio = 1u,
	kTrackDialogue = 2u,
	kTrackSfx = 3u,
	kTrackMusic = 4u,
};

[[nodiscard]] constexpr float aspectRatioPresetValue( AspectRatioPreset preset ) noexcept {
	switch ( preset ) {
		case kAspect137Academy:
			return 1.37f;
		case kAspect143Imax:
			return 1.43f;
		case kAspect166European:
			return 1.66f;
		case kAspect185Flat:
			return 1.85f;
		case kAspect200Univisium:
			return 2.00f;
		case kAspect239Scope:
			return 2.39f;
	}
	return 2.39f;
}

[[nodiscard]] constexpr std::string_view aspectRatioPresetName( AspectRatioPreset preset ) noexcept {
	switch ( preset ) {
		case kAspect137Academy:
			return "1.37_academy";
		case kAspect143Imax:
			return "1.43_imax";
		case kAspect166European:
			return "1.66_european";
		case kAspect185Flat:
			return "1.85_flat";
		case kAspect200Univisium:
			return "2.00_univisium";
		case kAspect239Scope:
			return "2.39_scope";
	}
	return "2.39_scope";
}

[[nodiscard]] constexpr std::string_view operatorRigKindName( OperatorRigKind kind ) noexcept {
	switch ( kind ) {
		case kRigLockedTripod:
			return "locked_tripod";
		case kRigHandheldShoulder:
			return "handheld_shoulder";
		case kRigSteadicamIsoElastic:
			return "steadicam_iso_elastic";
		case kRigThreeAxisGimbal:
			return "three_axis_gimbal";
		case kRigDollyOnRails:
			return "dolly_on_rails";
		case kRigTechnocrane:
			return "technocrane";
		case kRigRussianArmVehicle:
			return "russian_arm_vehicle";
	}
	return "locked_tripod";
}

// ============================================================================
// Portable Pure-C++20 Vector / Quaternion / Optics Helpers
// ============================================================================
namespace detail {

[[nodiscard]] inline bool isFinite3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

[[nodiscard]] inline bool isFinite4( simd_float4 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ) && std::isfinite( v.w );
}

[[nodiscard]] inline simd_float3 safeNormalize3( simd_float3 v, simd_float3 fallback ) noexcept {
	if ( !isFinite3( v ) ) {
		return fallback;
	}
	const float lenSq = simd_length_squared( v );
	if ( lenSq <= 1e-12f ) {
		return fallback;
	}
	return v / std::sqrt( lenSq );
}

[[nodiscard]] inline simd_quatf safeNormalizeQuat( simd_quatf q ) noexcept {
	if ( !isFinite4( q.vector ) ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float lenSq = simd_length_squared( q.vector );
	if ( lenSq <= 1e-12f ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	return simd_quaternion( q.vector / std::sqrt( lenSq ) );
}

[[nodiscard]] inline simd_quatf alignQuatHemisphere( simd_quatf ref, simd_quatf q ) noexcept {
	return ( simd_dot( ref.vector, q.vector ) < 0.0f ) ? simd_quaternion( -q.vector ) : q;
}

[[nodiscard]] inline simd_quatf safeSlerp( simd_quatf a, simd_quatf b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	const simd_quatf na = safeNormalizeQuat( a );
	const simd_quatf nb = alignQuatHemisphere( na, safeNormalizeQuat( b ) );
	const float d = std::clamp( simd_dot( na.vector, nb.vector ), -1.0f, 1.0f );
	if ( d > 0.9999f ) {
		return safeNormalizeQuat( simd_quaternion( na.vector + ( nb.vector - na.vector ) * u ) );
	}
	return safeNormalizeQuat( simd_slerp( na, nb, u ) );
}

[[nodiscard]] inline simd_quatf quatFromRotationVector( simd_float3 rotVecRad ) noexcept {
	if ( !isFinite3( rotVecRad ) ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float angle = simd_length( rotVecRad );
	if ( angle < 1e-6f ) {
		return safeNormalizeQuat(
			simd_quaternion( 0.5f * rotVecRad.x, 0.5f * rotVecRad.y, 0.5f * rotVecRad.z, 1.0f ) );
	}
	const simd_float3 axis = rotVecRad / angle;
	return safeNormalizeQuat( simd_quaternion( angle, axis ) );
}

[[nodiscard]] inline simd_float3 rotationVectorBetween( simd_quatf fromQ, simd_quatf toQ ) noexcept {
	const simd_quatf qa = safeNormalizeQuat( fromQ );
	const simd_quatf qb = alignQuatHemisphere( qa, safeNormalizeQuat( toQ ) );
	const simd_quatf dq = safeNormalizeQuat( simd_mul( qb, simd_inverse( qa ) ) );
	const simd_float3 v = simd_make_float3( dq.vector.x, dq.vector.y, dq.vector.z );
	const float vLen = simd_length( v );
	if ( vLen < 1e-6f ) {
		return simd_make_float3( 0.0f, 0.0f, 0.0f );
	}
	const float angle = 2.0f * std::atan2( vLen, std::clamp( dq.vector.w, -1.0f, 1.0f ) );
	return v * ( angle / vLen );
}

// Right-handed Z-up camera orientation (+X right, +Y up, -Z forward).
[[nodiscard]] inline simd_quatf makeCameraLookRotation( simd_float3 forwardDir, float rollRad = 0.0f ) noexcept {
	const simd_float3 f = safeNormalize3( forwardDir, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 upHint = ( std::fabs( f.z ) > 0.9995f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
															  : simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 r = safeNormalize3( simd_cross( f, upHint ), simd_make_float3( 0.0f, -1.0f, 0.0f ) );
	const simd_float3 u = safeNormalize3( simd_cross( r, f ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3x3 basis = simd_matrix( r, u, -f );
	simd_quatf q = safeNormalizeQuat( simd_quaternion( basis ) );
	if ( std::fabs( rollRad ) > 1e-6f && std::isfinite( rollRad ) ) {
		const simd_quatf rollQ = simd_quaternion( rollRad, simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		q = safeNormalizeQuat( simd_mul( q, rollQ ) );
	}
	return q;
}

[[nodiscard]] inline float quinticSmootherstep01( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
}

[[nodiscard]] inline float quinticSmootherstepDeriv01( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	const float omt = 1.0f - u;
	return 30.0f * u * u * omt * omt;
}

[[nodiscard]] constexpr uint32_t countBits32( uint32_t v ) noexcept {
	uint32_t c = 0u;
	while ( v != 0u ) {
		v &= ( v - 1u );
		++c;
	}
	return c;
}

} // namespace detail

// ============================================================================
// 1. Domain Types: Camera Pose, Actor Stage Pose, Grammar Audit, Focus Puller
// ============================================================================

struct CinemaCameraPose {
	simd_float3 positionM{ 0.0f, -4.0f, 1.60f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ); // +X right, +Y up, -Z forward
	float focalLengthMm = 35.0f;
	float sensorWidthMm = 36.0f;
	float tStop = 2.8f;
	float focusDistanceM = 4.0f;
	float aspectRatio = 2.39f;
	float rollRad = 0.0f;
	float nearPlaneM = 0.05f;
	float farPlaneM = 2000.0f;

	[[nodiscard]] simd_float3 right() const noexcept {
		return detail::safeNormalize3(
			simd_act( detail::safeNormalizeQuat( rotation ), simd_make_float3( 1.0f, 0.0f, 0.0f ) ),
			simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	}

	[[nodiscard]] simd_float3 up() const noexcept {
		return detail::safeNormalize3(
			simd_act( detail::safeNormalizeQuat( rotation ), simd_make_float3( 0.0f, 1.0f, 0.0f ) ),
			simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	}

	[[nodiscard]] simd_float3 forward() const noexcept {
		return detail::safeNormalize3(
			simd_act( detail::safeNormalizeQuat( rotation ), simd_make_float3( 0.0f, 0.0f, -1.0f ) ),
			simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	}

	[[nodiscard]] float tanHalfHorizontalFov() const noexcept {
		return std::max( sensorWidthMm, 1.0f ) / ( 2.0f * std::max( focalLengthMm, 1.0f ) );
	}

	[[nodiscard]] float tanHalfVerticalFov() const noexcept {
		return tanHalfHorizontalFov() / std::max( aspectRatio, 0.1f );
	}

	[[nodiscard]] float horizontalFovDeg() const noexcept {
		return 2.0f * std::atan( tanHalfHorizontalFov() ) * kCinemaRadToDeg;
	}

	[[nodiscard]] float verticalFovDeg() const noexcept {
		return 2.0f * std::atan( tanHalfVerticalFov() ) * kCinemaRadToDeg;
	}

	[[nodiscard]] bool projectWorldToNdc( simd_float3 worldPointM, simd_float2& outNdc,
										  float& outDepthM ) const noexcept {
		const simd_float3 rel = worldPointM - positionM;
		const float z = simd_dot( rel, forward() );
		outDepthM = z;
		if ( !std::isfinite( z ) || z <= std::max( nearPlaneM, 1e-3f ) ) {
			outNdc = simd_make_float2( 0.0f, 0.0f );
			return false;
		}
		const float x = simd_dot( rel, right() );
		const float y = simd_dot( rel, up() );
		const float th = std::max( tanHalfHorizontalFov(), 1e-4f );
		const float tv = std::max( tanHalfVerticalFov(), 1e-4f );
		outNdc = simd_make_float2( x / ( z * th ), y / ( z * tv ) );
		return std::isfinite( outNdc.x ) && std::isfinite( outNdc.y );
	}

	[[nodiscard]] static CinemaCameraPose lookAt( simd_float3 eyeM, simd_float3 targetM,
												  float focalMm = 35.0f, float sensorW = 36.0f,
												  float aspect = 2.39f, float apertureTStop = 2.8f,
												  float roll = 0.0f ) noexcept {
		CinemaCameraPose p{};
		p.positionM = detail::isFinite3( eyeM ) ? eyeM : simd_make_float3( 0.0f, -4.0f, 1.6f );
		const simd_float3 diff = targetM - p.positionM;
		const float dist = simd_length( diff );
		const simd_float3 fwd =
			( dist > 1e-5f ) ? ( diff / dist ) : simd_make_float3( 0.0f, 1.0f, 0.0f );
		p.rotation = detail::makeCameraLookRotation( fwd, roll );
		p.focalLengthMm = std::max( focalMm, 1.0f );
		p.sensorWidthMm = std::max( sensorW, 1.0f );
		p.tStop = std::clamp( apertureTStop, 0.5f, 64.0f );
		p.focusDistanceM = std::max( dist, 0.1f );
		p.aspectRatio = std::max( aspect, 0.1f );
		p.rollRad = std::isfinite( roll ) ? roll : 0.0f;
		return p;
	}

	[[nodiscard]] engine::camera::frontier::CameraFrameOutput
	toCameraFrameOutput( uint32_t shotId = 0u,
						 uint32_t flags = engine::camera::frontier::kCameraFlagNone ) const noexcept {
		engine::camera::frontier::CameraFrameOutput out{};
		const simd_quatf q = detail::safeNormalizeQuat( rotation );
		const simd_float3 f = forward();
		const simd_float3 r = right();
		const simd_float3 u = up();
		out.positionAndFov = simd_make_float4( positionM.x, positionM.y, positionM.z, verticalFovDeg() );
		out.forwardAndFocal = simd_make_float4( f.x, f.y, f.z, focalLengthMm );
		out.rightAndAperture = simd_make_float4( r.x, r.y, r.z, tStop );
		out.upAndFocus = simd_make_float4( u.x, u.y, u.z, focusDistanceM );
		out.rotationQuat = q.vector;
		out.opticsAndPlanes = simd_make_float4( sensorWidthMm, rollRad, nearPlaneM, farPlaneM );
		out.aspectRatio = aspectRatio;
		out.rigKind = static_cast<uint32_t>( engine::camera::frontier::kGenreCameraCinematicSequencer );
		out.shotId = shotId;
		out.flags = flags;
		return out;
	}

	[[nodiscard]] static CinemaCameraPose
	fromCameraFrameOutput( const engine::camera::frontier::CameraFrameOutput& frame ) noexcept {
		CinemaCameraPose p{};
		p.positionM = frame.positionM();
		p.rotation = detail::safeNormalizeQuat( frame.quaternion() );
		p.focalLengthMm = std::max( frame.focalLengthMm(), 1.0f );
		p.sensorWidthMm = std::max( frame.sensorWidthMm(), 1.0f );
		p.tStop = std::clamp( frame.apertureFStop(), 0.5f, 64.0f );
		p.focusDistanceM = std::max( frame.focusDistanceM(), 0.05f );
		p.aspectRatio = std::max( frame.aspectRatio, 0.1f );
		p.rollRad = frame.rollRad();
		p.nearPlaneM = std::max( frame.nearPlaneM(), 0.001f );
		p.farPlaneM = std::max( frame.farPlaneM(), p.nearPlaneM + 1.0f );
		return p;
	}
};
static_assert( std::is_trivially_copyable_v<CinemaCameraPose>,
			   "CinemaCameraPose must be trivially copyable" );

struct ActorStagePose {
	simd_float3 worldPos{ 0.0f, 0.0f, 0.0f }; // Feet/root world position in Z-up metres
	simd_float3 eyePos{ 0.0f, 0.0f, 1.60f };  // Eye world position in Z-up metres
	simd_float3 lookDir{ 1.0f, 0.0f, 0.0f };  // Unit gaze / facing direction in world space
	float headTopZ = 1.76f;					  // World-Z height of head crown (m)
	// Heights above worldPos.z (m) of forbidden crop joint bands:
	//   [0]=ankles, [1]=knees, [2]=hips/wrists, [3]=neck
	float jointHeights[4]{ 0.10f, 0.50f, 0.90f, 1.44f };
	float speakingWeight01 = 0.0f;
	float threatWeight01 = 0.0f;
	uint32_t actorId = 0u;
	float bodyRadiusM = 0.24f;
	simd_float3 velocityMps{ 0.0f, 0.0f, 0.0f };
};
static_assert( std::is_trivially_copyable_v<ActorStagePose>,
			   "ActorStagePose must be trivially copyable" );

struct FilmGrammarAudit {
	bool violates180Line = false;
	bool violates30DegJumpCut = false;
	float eyelineMismatchDeg = 0.0f;
	uint32_t badJointCropMask = 0u;
	uint32_t silhouetteMergerCount = 0u;
	bool axisBridgeValid = true;
	float grammarScore01 = 1.0f;
	// Diagnostic metrics for telemetry and switcher scoring:
	float cameraAngleDeltaDeg = 0.0f;
	float focalSizeDeltaFrac = 0.0f;
	float signedLineDistanceM = 0.0f;
	bool eyelineOpposedMatch = true;
};
static_assert( std::is_trivially_copyable_v<FilmGrammarAudit>,
			   "FilmGrammarAudit must be trivially copyable" );

struct FocusPullerState {
	float currentFocusM = 3.0f;
	float targetFocusM = 3.0f;
	float motorVelocityMps = 0.0f;
	float motorAccelMps2 = 0.0f;
	float anticipationLeadSec = 0.14f;
	bool rackBeatActive = false;
	float rackProgress01 = 0.0f;
	// Active rack-focus trajectory state:
	float rackStartFocusM = 3.0f;
	float rackEndFocusM = 3.0f;
	float rackElapsedSec = 0.0f;
	float rackDurationSec = 0.65f;
	uint32_t trackedActorId = 0u;
};
static_assert( std::is_trivially_copyable_v<FocusPullerState>,
			   "FocusPullerState must be trivially copyable" );

struct OperatorRigInput {
	float operatorSpeedMps = 0.0f;
	float footstepImpulse = 0.0f;			  // Impulse excitation (m/s equivalent shock)
	float groundRoughness01 = 0.0f;			  // Vehicle/dolly road bump excitation [0..1]
	simd_float3 carrierAccelMps2{ 0.0f, 0.0f, 0.0f }; // Vehicle/crane acceleration in world m/s^2
	float breathStress01 = 0.0f;			  // Exertion multiplier for handheld breathing [0..1]
};
static_assert( std::is_trivially_copyable_v<OperatorRigInput>,
			   "OperatorRigInput must be trivially copyable" );

struct OperatorRigTelemetry {
	simd_float3 positionalOffsetM{ 0.0f, 0.0f, 0.0f };
	float verticalDisplacementM = 0.0f;
	float rollOffsetRad = 0.0f;
	float pitchOffsetRad = 0.0f;
	float suspensionCompressionM = 0.0f;
	OperatorRigKind rigKind = kRigLockedTripod;
};
static_assert( std::is_trivially_copyable_v<OperatorRigTelemetry>,
			   "OperatorRigTelemetry must be trivially copyable" );

// ============================================================================
// 2. Non-Linear Editorial & Virtual Scouting Domain Types
// ============================================================================

struct SpeedRampKeyframe {
	double timelineOffsetSec = 0.0; // Clip-local timeline time in seconds
	double speedMultiplier = 1.0;	// Playback rate multiplier (> 0)
	bool smooth = true;

	[[nodiscard]] bool operator==( const SpeedRampKeyframe& ) const noexcept = default;
};

struct EditorialTakeAlternate {
	std::string takeName{};
	std::string reelName{ "AX" };
	std::string mediaUrl{};
	uint32_t cameraRigId = 0u;
	int64_t sourceOffsetFrames = 0LL;

	[[nodiscard]] bool operator==( const EditorialTakeAlternate& ) const = default;
};

struct EditorialClip {
	uint32_t clipId = 0u;
	std::string clipName{};
	std::string reelName{ "AX" };
	std::string mediaUrl{};
	uint32_t cameraRigId = 0u;
	int64_t sourceInFrame = 0LL;
	int64_t sourceOutFrame = 0LL; // Exclusive out frame: duration = sourceOutFrame - sourceInFrame
	int64_t recordInFrame = 0LL;
	int64_t recordOutFrame = 0LL; // Exclusive out frame: duration = recordOutFrame - recordInFrame
	int64_t handleInFrames = 0LL;
	int64_t handleOutFrames = 0LL;
	int64_t mediaDurationFrames = 0LL;
	MultiCamCutKind transitionInKind = kCutHard;
	int64_t transitionInFrames = 0LL; // Dissolve / wipe duration in frames (0 for hard cut)
	int64_t audioOffsetFrames = 0LL;  // <0 for J-cut audio lead, >0 for L-cut audio trail
	uint32_t activeTakeIndex = 0u;
	std::vector<EditorialTakeAlternate> alternateTakes{};
	std::vector<SpeedRampKeyframe> speedRamps{};

	[[nodiscard]] constexpr int64_t recordDurationFrames() const noexcept {
		return std::max<int64_t>( 0LL, recordOutFrame - recordInFrame );
	}
	[[nodiscard]] constexpr int64_t sourceDurationFrames() const noexcept {
		return std::max<int64_t>( 0LL, sourceOutFrame - sourceInFrame );
	}
};

struct EditorialTrack {
	uint32_t trackId = 0u;
	std::string name{};
	EditorialTrackKind kind = kTrackVideo;
	uint32_t channelIndex = 1u;
	bool muted = false;
	bool locked = false;
	std::vector<EditorialClip> clips{};
};

struct EditorialTimeline {
	std::string title{ "Untitled_Sequence" };
	uint32_t fpsNumerator = 24u;
	uint32_t fpsDenominator = 1u;
	bool dropFrame = false;
	int64_t startTimecodeFrame = 0LL;
	AspectRatioPreset aspectPreset = kAspect239Scope;
	std::vector<EditorialTrack> tracks{};

	[[nodiscard]] constexpr double framesPerSecond() const noexcept {
		return ( fpsDenominator > 0u )
				   ? ( static_cast<double>( fpsNumerator ) / static_cast<double>( fpsDenominator ) )
				   : 24.0;
	}
	[[nodiscard]] constexpr uint32_t nominalFps() const noexcept {
		if ( fpsDenominator == 0u ) {
			return 24u;
		}
		return static_cast<uint32_t>(
			( static_cast<uint64_t>( fpsNumerator ) + static_cast<uint64_t>( fpsDenominator ) / 2ull ) /
			static_cast<uint64_t>( fpsDenominator ) );
	}
};

struct AspectMatteState {
	float currentAspectRatio = 2.39f;
	float startAspectRatio = 2.39f;
	float targetAspectRatio = 2.39f;
	float morphProgress01 = 1.0f;
	bool morphActive = false;
	// Normalized active gate rect inside host viewport: (minU, minV, maxU, maxV) in [0, 1]
	simd_float4 activeGateRectUv{ 0.0f, 0.0f, 1.0f, 1.0f };
	bool isLetterboxed = false;
	bool isPillarboxed = false;
};
static_assert( std::is_trivially_copyable_v<AspectMatteState>,
			   "AspectMatteState must be trivially copyable" );

struct VirtualScoutingSnapshot {
	CinemaCameraPose cameraPose{};
	float focalLengthMm = 35.0f;
	float tStop = 2.8f;
	float aspectRatio = 2.39f;
	float solarHour = 16.5f;
	float latitudeDeg = 34.05f;
	uint32_t dayOfYear = 172u;
	std::string shotLabel{};
	uint32_t lensKitIndex = 0u;
	// Derived astronomical ephemeris readout:
	float solarElevationDeg = 0.0f;
	float solarAzimuthDeg = 0.0f;
	simd_float3 sunDirectionWorld{ 0.0f, 0.0f, 1.0f };
};

// ============================================================================
// 3. Strict Mirrored JSON Config Schema
//    Engine/Config/Cinematics/CinemaFrontier/
//      autonomous_director_and_multi_cam_editorial_config.json
// ============================================================================
struct AutonomousDirectorAndMultiCamEditorialConfig {
	struct LimitsConfig {
		uint32_t maxActors = 32u;
		uint32_t maxCameraRigs = 16u;
		uint32_t maxEditorialTracks = 32u;
		uint32_t maxClipsPerTrack = 512u;
		uint32_t maxTakesPerClip = 16u;
		uint32_t maxSpeedRampKeys = 64u;
		uint32_t maxScoutingSnapshots = 128u;
		uint32_t maxEventQueueSize = 64u;

		[[nodiscard]] bool operator==( const LimitsConfig& ) const noexcept = default;
	};

	struct FilmGrammarConfig {
		float lineOfActionMinMarginM = 0.15f;
		float minCutAngleDeg = 30.0f;
		float minFocalSizeDeltaFrac = 0.20f;
		float maxEyelineMismatchDeg = 18.0f;
		float jointCropBandHalfNdc = 0.055f;
		float silhouetteOverlapThresholdNdc = 0.08f;
		float ensembleTargetHeadroomNdc = 0.12f;
		float ensembleTargetLeadRoomNdc = 0.14f;
		float ensembleMinFocalMm = 18.0f;
		float ensembleMaxFocalMm = 135.0f;
		float ensembleMinPullbackM = 1.2f;
		float ensembleMaxPullbackM = 28.0f;
		float ensembleSensorWidthMm = 36.0f;
		float axisBridgeNeutralYawTolDeg = 12.0f;
		float axisBridgeMaxContinuousStepDeg = 45.0f;
		float penalty180Line = 0.45f;
		float penalty30DegJump = 0.25f;
		float penaltyEyeline = 0.20f;
		float penaltyJointCrop = 0.08f;
		float penaltySilhouetteMerger = 0.07f;

		[[nodiscard]] bool operator==( const FilmGrammarConfig& ) const noexcept = default;
	};

	struct FocusPullerConfig {
		float minFocusDistanceM = 0.30f;
		float maxFocusDistanceM = 150.0f;
		float maxMotorVelocityMps = 6.5f;
		float maxMotorAccelMps2 = 28.0f;
		float maxMotorTorqueNm = 1.8f;
		float lensRingInertiaKgM2 = 0.0045f;
		float ringGearLinearGain = 0.08f;
		float defaultAnticipationLeadSec = 0.14f;
		float rackFocusDurationSec = 0.65f;
		float rackDialogueTriggerWeight = 0.55f;
		float rackThreatTriggerWeight = 0.65f;
		float rackMinDepthDeltaM = 0.35f;

		[[nodiscard]] bool operator==( const FocusPullerConfig& ) const noexcept = default;
	};

	struct OperatorRigConfig {
		float handheldBreathFreqHz = 0.26f;
		float handheldBreathPitchRad = 0.0085f;
		float handheldBreathHeaveM = 0.012f;
		float handheldFootstepImpulseGain = 1.0f;
		float handheldPosOmega = 26.0f;
		float handheldPosDamping = 0.48f;
		float steadicamIsoOmega = 3.2f;
		float steadicamIsoDamping = 0.94f;
		float steadicamFootstepAttenuation = 0.14f;
		float gimbalRotOmega = 16.0f;
		float gimbalRotDamping = 0.98f;
		float gimbalWalkBobGain = 0.42f;
		float dollyRailLateralStiffness = 120.0f;
		float dollyRailChatterAmpM = 0.0005f;
		float technocraneBoomInertiaSec = 0.42f;
		float technocraneBoomDamping = 0.88f;
		float russianArmSuspensionOmega = 4.6f;
		float russianArmSuspensionDamping = 0.72f;
		float russianArmMaxAccelLagM = 0.45f;

		[[nodiscard]] bool operator==( const OperatorRigConfig& ) const noexcept = default;
	};

	struct SwitcherConfig {
		float minShotHoldSec = 0.80f;
		float defaultJCutLeadSec = 0.45f;
		float defaultLCutTrailSec = 0.55f;
		float matchActionMinPeakVelocity = 3.5f;
		float matchActionDropConfirmRatio = 0.96f;
		float matchActionWindowSec = 0.18f;
		float whipPanMinAngVelRadps = 7.5f;
		float whipPanDurationSec = 0.28f;
		float foregroundWipeDurationSec = 0.34f;
		float gameplayHandoffDurationSec = 0.65f;
		float aiGrammarMinAcceptScore = 0.60f;
		float beatLockToleranceSec = 0.04f;

		[[nodiscard]] bool operator==( const SwitcherConfig& ) const noexcept = default;
	};

	struct EditorialConfig {
		uint32_t defaultFpsNum = 24u;
		uint32_t defaultFpsDen = 1u;
		bool defaultDropFrame = false;
		uint32_t defaultHandleFrames = 24u;
		float minSpeedRampMultiplier = 0.05f;
		float maxSpeedRampMultiplier = 16.0f;
		float defaultAspectMorphDurationSec = 1.50f;
		float defaultScoutingLatitudeDeg = 34.05f;
		uint32_t defaultScoutingDayOfYear = 172u;
		std::vector<float> scoutingLensKitFocalMm{};
		std::vector<float> scoutingLensKitMinTStop{};

		[[nodiscard]] bool operator==( const EditorialConfig& ) const = default;
	};

	uint32_t schemaVersion = 1u;
	bool enabled = true;
	LimitsConfig limits{};
	FilmGrammarConfig filmGrammar{};
	FocusPullerConfig focusPuller{};
	OperatorRigConfig operatorRig{};
	SwitcherConfig switcher{};
	EditorialConfig editorial{};

	[[nodiscard]] bool operator==( const AutonomousDirectorAndMultiCamEditorialConfig& ) const = default;

	[[nodiscard]] static engine::core::ConfigResult<AutonomousDirectorAndMultiCamEditorialConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		AutonomousDirectorAndMultiCamEditorialConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& l ) {
			cfg.limits.maxActors = l.requireUintAtLeast( "max_actors", 1u );
			cfg.limits.maxCameraRigs = l.requireUintAtLeast( "max_camera_rigs", 1u );
			cfg.limits.maxEditorialTracks = l.requireUintAtLeast( "max_editorial_tracks", 1u );
			cfg.limits.maxClipsPerTrack = l.requireUintAtLeast( "max_clips_per_track", 1u );
			cfg.limits.maxTakesPerClip = l.requireUintAtLeast( "max_takes_per_clip", 1u );
			cfg.limits.maxSpeedRampKeys = l.requireUintAtLeast( "max_speed_ramp_keys", 1u );
			cfg.limits.maxScoutingSnapshots = l.requireUintAtLeast( "max_scouting_snapshots", 1u );
			cfg.limits.maxEventQueueSize = l.requireUintAtLeast( "max_event_queue_size", 4u );
		} );

		r.requireObject( "film_grammar", [&]( engine::core::ConfigReader& g ) {
			cfg.filmGrammar.lineOfActionMinMarginM =
				g.requireFloatAtLeast( "line_of_action_min_margin_m", 0.0f );
			cfg.filmGrammar.minCutAngleDeg = g.requireFloat( "min_cut_angle_deg", 5.0f, 120.0f );
			cfg.filmGrammar.minFocalSizeDeltaFrac =
				g.requireFloat( "min_focal_size_delta_frac", 0.02f, 2.0f );
			cfg.filmGrammar.maxEyelineMismatchDeg =
				g.requireFloat( "max_eyeline_mismatch_deg", 1.0f, 90.0f );
			cfg.filmGrammar.jointCropBandHalfNdc =
				g.requireFloat( "joint_crop_band_half_ndc", 0.005f, 0.25f );
			cfg.filmGrammar.silhouetteOverlapThresholdNdc =
				g.requireFloat( "silhouette_overlap_threshold_ndc", 0.005f, 0.5f );
			cfg.filmGrammar.ensembleTargetHeadroomNdc =
				g.requireFloat( "ensemble_target_headroom_ndc", 0.02f, 0.45f );
			cfg.filmGrammar.ensembleTargetLeadRoomNdc =
				g.requireFloat( "ensemble_target_lead_room_ndc", 0.0f, 0.45f );
			cfg.filmGrammar.ensembleMinFocalMm = g.requireFloatAtLeast( "ensemble_min_focal_mm", 8.0f );
			cfg.filmGrammar.ensembleMaxFocalMm = g.requireFloatAtLeast( "ensemble_max_focal_mm", 12.0f );
			cfg.filmGrammar.ensembleMinPullbackM = g.requireFloatAtLeast( "ensemble_min_pullback_m", 0.2f );
			cfg.filmGrammar.ensembleMaxPullbackM = g.requireFloatAtLeast( "ensemble_max_pullback_m", 0.5f );
			cfg.filmGrammar.ensembleSensorWidthMm =
				g.requireFloat( "ensemble_sensor_width_mm", 8.0f, 100.0f );
			cfg.filmGrammar.axisBridgeNeutralYawTolDeg =
				g.requireFloat( "axis_bridge_neutral_yaw_tol_deg", 1.0f, 45.0f );
			cfg.filmGrammar.axisBridgeMaxContinuousStepDeg =
				g.requireFloat( "axis_bridge_max_continuous_step_deg", 5.0f, 170.0f );
			cfg.filmGrammar.penalty180Line = g.requireFloat( "penalty_180_line", 0.0f, 1.0f );
			cfg.filmGrammar.penalty30DegJump = g.requireFloat( "penalty_30_deg_jump", 0.0f, 1.0f );
			cfg.filmGrammar.penaltyEyeline = g.requireFloat( "penalty_eyeline", 0.0f, 1.0f );
			cfg.filmGrammar.penaltyJointCrop = g.requireFloat( "penalty_joint_crop", 0.0f, 1.0f );
			cfg.filmGrammar.penaltySilhouetteMerger =
				g.requireFloat( "penalty_silhouette_merger", 0.0f, 1.0f );
			if ( g.ok() && cfg.filmGrammar.ensembleMinFocalMm >= cfg.filmGrammar.ensembleMaxFocalMm ) {
				g.fail( engine::core::ConfigErrorCode::RangeViolation, "ensemble_min_focal_mm",
						"ensemble_min_focal_mm must be strictly less than ensemble_max_focal_mm" );
			}
			if ( g.ok() && cfg.filmGrammar.ensembleMinPullbackM >= cfg.filmGrammar.ensembleMaxPullbackM ) {
				g.fail( engine::core::ConfigErrorCode::RangeViolation, "ensemble_min_pullback_m",
						"ensemble_min_pullback_m must be strictly less than ensemble_max_pullback_m" );
			}
		} );

		r.requireObject( "focus_puller", [&]( engine::core::ConfigReader& f ) {
			cfg.focusPuller.minFocusDistanceM = f.requireFloat( "min_focus_distance_m", 0.05f, 10.0f );
			cfg.focusPuller.maxFocusDistanceM = f.requireFloatAtLeast( "max_focus_distance_m", 1.0f );
			cfg.focusPuller.maxMotorVelocityMps = f.requireFloatAtLeast( "max_motor_velocity_mps", 0.1f );
			cfg.focusPuller.maxMotorAccelMps2 = f.requireFloatAtLeast( "max_motor_accel_mps2", 0.5f );
			cfg.focusPuller.maxMotorTorqueNm = f.requireFloatAtLeast( "max_motor_torque_nm", 0.05f );
			cfg.focusPuller.lensRingInertiaKgM2 =
				f.requireFloatAtLeast( "lens_ring_inertia_kg_m2", 1e-5f );
			cfg.focusPuller.ringGearLinearGain = f.requireFloatAtLeast( "ring_gear_linear_gain", 1e-4f );
			cfg.focusPuller.defaultAnticipationLeadSec =
				f.requireFloat( "default_anticipation_lead_sec", 0.0f, 2.0f );
			cfg.focusPuller.rackFocusDurationSec = f.requireFloat( "rack_focus_duration_sec", 0.05f, 10.0f );
			cfg.focusPuller.rackDialogueTriggerWeight =
				f.requireFloat( "rack_dialogue_trigger_weight", 0.05f, 1.0f );
			cfg.focusPuller.rackThreatTriggerWeight =
				f.requireFloat( "rack_threat_trigger_weight", 0.05f, 1.0f );
			cfg.focusPuller.rackMinDepthDeltaM = f.requireFloatAtLeast( "rack_min_depth_delta_m", 0.01f );
			if ( f.ok() && cfg.focusPuller.minFocusDistanceM >= cfg.focusPuller.maxFocusDistanceM ) {
				f.fail( engine::core::ConfigErrorCode::RangeViolation, "min_focus_distance_m",
						"min_focus_distance_m must be strictly less than max_focus_distance_m" );
			}
		} );

		r.requireObject( "operator_rig", [&]( engine::core::ConfigReader& o ) {
			cfg.operatorRig.handheldBreathFreqHz = o.requireFloat( "handheld_breath_freq_hz", 0.05f, 3.0f );
			cfg.operatorRig.handheldBreathPitchRad =
				o.requireFloat( "handheld_breath_pitch_rad", 0.0f, 0.25f );
			cfg.operatorRig.handheldBreathHeaveM = o.requireFloat( "handheld_breath_heave_m", 0.0f, 0.25f );
			cfg.operatorRig.handheldFootstepImpulseGain =
				o.requireFloatAtLeast( "handheld_footstep_impulse_gain", 0.0f );
			cfg.operatorRig.handheldPosOmega = o.requireFloatAtLeast( "handheld_pos_omega", 1.0f );
			cfg.operatorRig.handheldPosDamping = o.requireFloat( "handheld_pos_damping", 0.05f, 3.0f );
			cfg.operatorRig.steadicamIsoOmega = o.requireFloat( "steadicam_iso_omega", 0.3f, 20.0f );
			cfg.operatorRig.steadicamIsoDamping = o.requireFloat( "steadicam_iso_damping", 0.1f, 3.0f );
			cfg.operatorRig.steadicamFootstepAttenuation =
				o.requireFloat( "steadicam_footstep_attenuation", 0.005f, 1.0f );
			cfg.operatorRig.gimbalRotOmega = o.requireFloatAtLeast( "gimbal_rot_omega", 1.0f );
			cfg.operatorRig.gimbalRotDamping = o.requireFloat( "gimbal_rot_damping", 0.1f, 3.0f );
			cfg.operatorRig.gimbalWalkBobGain = o.requireFloat( "gimbal_walk_bob_gain", 0.0f, 2.0f );
			cfg.operatorRig.dollyRailLateralStiffness =
				o.requireFloatAtLeast( "dolly_rail_lateral_stiffness", 1.0f );
			cfg.operatorRig.dollyRailChatterAmpM =
				o.requireFloat( "dolly_rail_chatter_amp_m", 0.0f, 0.05f );
			cfg.operatorRig.technocraneBoomInertiaSec =
				o.requireFloat( "technocrane_boom_inertia_sec", 0.02f, 5.0f );
			cfg.operatorRig.technocraneBoomDamping =
				o.requireFloat( "technocrane_boom_damping", 0.1f, 3.0f );
			cfg.operatorRig.russianArmSuspensionOmega =
				o.requireFloat( "russian_arm_suspension_omega", 0.5f, 30.0f );
			cfg.operatorRig.russianArmSuspensionDamping =
				o.requireFloat( "russian_arm_suspension_damping", 0.1f, 3.0f );
			cfg.operatorRig.russianArmMaxAccelLagM =
				o.requireFloatAtLeast( "russian_arm_max_accel_lag_m", 0.01f );
			if ( o.ok() && cfg.operatorRig.handheldFootstepImpulseGain > 0.0f &&
				 cfg.operatorRig.steadicamFootstepAttenuation >
					 cfg.operatorRig.handheldFootstepImpulseGain ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "steadicam_footstep_attenuation",
						"steadicam_footstep_attenuation must be <= handheld_footstep_impulse_gain" );
			}
		} );

		r.requireObject( "switcher", [&]( engine::core::ConfigReader& s ) {
			cfg.switcher.minShotHoldSec = s.requireFloat( "min_shot_hold_sec", 0.0f, 30.0f );
			cfg.switcher.defaultJCutLeadSec = s.requireFloat( "default_j_cut_lead_sec", 0.02f, 10.0f );
			cfg.switcher.defaultLCutTrailSec = s.requireFloat( "default_l_cut_trail_sec", 0.02f, 10.0f );
			cfg.switcher.matchActionMinPeakVelocity =
				s.requireFloatAtLeast( "match_action_min_peak_velocity", 0.1f );
			cfg.switcher.matchActionDropConfirmRatio =
				s.requireFloat( "match_action_drop_confirm_ratio", 0.50f, 0.999f );
			cfg.switcher.matchActionWindowSec = s.requireFloat( "match_action_window_sec", 0.01f, 2.0f );
			cfg.switcher.whipPanMinAngVelRadps =
				s.requireFloatAtLeast( "whip_pan_min_ang_vel_radps", 1.0f );
			cfg.switcher.whipPanDurationSec = s.requireFloat( "whip_pan_duration_sec", 0.05f, 3.0f );
			cfg.switcher.foregroundWipeDurationSec =
				s.requireFloat( "foreground_wipe_duration_sec", 0.05f, 3.0f );
			cfg.switcher.gameplayHandoffDurationSec =
				s.requireFloat( "gameplay_handoff_duration_sec", 0.05f, 10.0f );
			cfg.switcher.aiGrammarMinAcceptScore =
				s.requireFloat( "ai_grammar_min_accept_score", 0.0f, 1.0f );
			cfg.switcher.beatLockToleranceSec = s.requireFloat( "beat_lock_tolerance_sec", 0.001f, 0.5f );
		} );

		r.requireObject( "editorial", [&]( engine::core::ConfigReader& e ) {
			cfg.editorial.defaultFpsNum = e.requireUintAtLeast( "default_fps_num", 1u );
			cfg.editorial.defaultFpsDen = e.requireUintAtLeast( "default_fps_den", 1u );
			cfg.editorial.defaultDropFrame = e.requireBool( "default_drop_frame" );
			cfg.editorial.defaultHandleFrames = e.requireUintAtLeast( "default_handle_frames", 0u );
			cfg.editorial.minSpeedRampMultiplier =
				e.requireFloat( "min_speed_ramp_multiplier", 0.001f, 1.0f );
			cfg.editorial.maxSpeedRampMultiplier =
				e.requireFloatAtLeast( "max_speed_ramp_multiplier", 1.0f );
			cfg.editorial.defaultAspectMorphDurationSec =
				e.requireFloat( "default_aspect_morph_duration_sec", 0.05f, 30.0f );
			cfg.editorial.defaultScoutingLatitudeDeg =
				e.requireFloat( "default_scouting_latitude_deg", -90.0f, 90.0f );
			cfg.editorial.defaultScoutingDayOfYear =
				e.requireUint( "default_scouting_day_of_year", 1u, 366u );
			cfg.editorial.scoutingLensKitFocalMm =
				e.requireFloatVector( "scouting_lens_kit_focal_mm", 1u, std::numeric_limits<size_t>::max(),
									  8.0f, std::numeric_limits<float>::max() );
			cfg.editorial.scoutingLensKitMinTStop =
				e.requireFloatVector( "scouting_lens_kit_min_tstop", 1u, std::numeric_limits<size_t>::max(),
									  0.5f, 64.0f );
			if ( e.ok() && cfg.editorial.minSpeedRampMultiplier >= cfg.editorial.maxSpeedRampMultiplier ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "min_speed_ramp_multiplier",
						"min_speed_ramp_multiplier must be strictly less than max_speed_ramp_multiplier" );
			}
			if ( e.ok() && cfg.editorial.scoutingLensKitFocalMm.size() !=
							   cfg.editorial.scoutingLensKitMinTStop.size() ) {
				e.fail( engine::core::ConfigErrorCode::RangeViolation, "scouting_lens_kit_min_tstop",
						"scouting_lens_kit_min_tstop length must match scouting_lens_kit_focal_mm" );
			}
			if ( e.ok() && cfg.editorial.defaultDropFrame ) {
				const bool is2997 =
					( cfg.editorial.defaultFpsNum == 30000u && cfg.editorial.defaultFpsDen == 1001u );
				const bool is5994 =
					( cfg.editorial.defaultFpsNum == 60000u && cfg.editorial.defaultFpsDen == 1001u );
				if ( !is2997 && !is5994 ) {
					e.fail( engine::core::ConfigErrorCode::RangeViolation, "default_drop_frame",
							"default_drop_frame requires 29.97 (30000/1001) or 59.94 (60000/1001)" );
				}
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AutonomousDirectorAndMultiCamEditorialConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<AutonomousDirectorAndMultiCamEditorialConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<AutonomousDirectorAndMultiCamEditorialConfig>
	fromJsonString( std::string_view jsonText, std::string_view virtualPath = "<memory>" ) {
		auto doc = engine::core::parseConfigJson( jsonText, virtualPath );
		if ( !doc ) {
			return engine::core::configErr<AutonomousDirectorAndMultiCamEditorialConfig>(
				std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<AutonomousDirectorAndMultiCamEditorialConfig>(
				engine::core::ConfigError{
					engine::core::ConfigErrorCode::TypeMismatch,
					std::string( virtualPath ),
					{},
					doc.value().line(),
					doc.value().column(),
					"config root JSON value must be an object",
				} );
		}
		return fromConfig( doc.value().asObject(), virtualPath );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AutonomousDirectorAndMultiCamEditorialConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AutonomousDirectorAndMultiCamEditorialConfig>(
			"Cinematics/CinemaFrontier/AutonomousDirectorAndMultiCamEditorial" );
	}
};

} // namespace engine::cinematics::cinema_frontier

#endif // ORRA_ENGINE_CINEMATICS_CINEMA_FRONTIER_AUTONOMOUS_DIRECTOR_H
