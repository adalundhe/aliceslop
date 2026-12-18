#pragma once

#include "Engine/Camera/Frontier/GenreCamerasAndFrontierCinematics.h"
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
#include <utility>
#include <vector>

namespace engine::camera::frontier {

// ============================================================================
// Internal Math, Optics, Quaternion, Spline & Projection Helpers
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

[[nodiscard]] inline simd_float2 safeNormalize2( simd_float2 v, simd_float2 fallback ) noexcept {
	if ( !std::isfinite( v.x ) || !std::isfinite( v.y ) ) {
		return fallback;
	}
	const float lenSq = v.x * v.x + v.y * v.y;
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
	const float d = simd_dot( ref.vector, q.vector );
	return ( d < 0.0f ) ? simd_quaternion( -q.vector ) : q;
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

[[nodiscard]] inline simd_quatf quatLog( simd_quatf q ) noexcept {
	const simd_quatf nq = safeNormalizeQuat( q );
	const simd_float3 v = simd_make_float3( nq.vector.x, nq.vector.y, nq.vector.z );
	const float vLen = simd_length( v );
	const float w = std::clamp( nq.vector.w, -1.0f, 1.0f );
	if ( vLen < 1e-6f ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	const float theta = std::atan2( vLen, w );
	const simd_float3 scaled = v * ( theta / vLen );
	return simd_quaternion( scaled.x, scaled.y, scaled.z, 0.0f );
}

[[nodiscard]] inline simd_quatf quatExp( simd_quatf q ) noexcept {
	const simd_float3 v = simd_make_float3( q.vector.x, q.vector.y, q.vector.z );
	const float theta = simd_length( v );
	if ( theta < 1e-6f ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float s = std::sin( theta ) / theta;
	const float c = std::cos( theta );
	return safeNormalizeQuat( simd_quaternion( v.x * s, v.y * s, v.z * s, c ) );
}

[[nodiscard]] inline simd_quatf squadIntermediate( simd_quatf qPrev, simd_quatf qCur,
												   simd_quatf qNext ) noexcept {
	const simd_quatf c = safeNormalizeQuat( qCur );
	const simd_quatf a0 = alignQuatHemisphere( c, safeNormalizeQuat( qPrev ) );
	const simd_quatf a2 = alignQuatHemisphere( c, safeNormalizeQuat( qNext ) );
	const simd_quatf invC = simd_inverse( c );
	const simd_quatf l1 = quatLog( simd_mul( invC, a2 ) );
	const simd_quatf l0 = quatLog( simd_mul( invC, a0 ) );
	const simd_float4 avg = -0.25f * ( l1.vector + l0.vector );
	return safeNormalizeQuat( simd_mul( c, quatExp( simd_quaternion( avg ) ) ) );
}

[[nodiscard]] inline simd_quatf squadInterpolate( simd_quatf q0, simd_quatf q1, simd_quatf s0, simd_quatf s1,
												  float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	const simd_quatf a = safeSlerp( q0, q1, u );
	const simd_quatf b = safeSlerp( s0, s1, u );
	return safeSlerp( a, b, 2.0f * u * ( 1.0f - u ) );
}

[[nodiscard]] inline float wrapAngleRad( float a ) noexcept {
	if ( !std::isfinite( a ) ) {
		return 0.0f;
	}
	float r = std::fmod( a + kFrontierPi, kFrontierTwoPi );
	if ( r < 0.0f ) {
		r += kFrontierTwoPi;
	}
	return r - kFrontierPi;
}

[[nodiscard]] inline float smoothstepCubic( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	return u * u * ( 3.0f - 2.0f * u );
}

[[nodiscard]] inline float smootherstepQuintic( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	return u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );
}

inline void stepCriticallyDampedSpring( float& value, float& velocity, float target, float omega,
										float dt ) noexcept {
	if ( dt <= 0.0f || !std::isfinite( dt ) ) {
		return;
	}
	const float w = std::max( omega, 1e-3f );
	const float d = value - target;
	const float e = std::exp( -w * dt );
	const float nextD = ( d + ( velocity + w * d ) * dt ) * e;
	const float nextV = ( velocity - ( velocity + w * d ) * w * dt ) * e;
	value = target + nextD;
	velocity = nextV;
}

inline void stepCriticallyDampedSpring3( simd_float3& value, simd_float3& velocity, simd_float3 target,
										 float omega, float dt ) noexcept {
	float x = value.x, y = value.y, z = value.z;
	float vx = velocity.x, vy = velocity.y, vz = velocity.z;
	stepCriticallyDampedSpring( x, vx, target.x, omega, dt );
	stepCriticallyDampedSpring( y, vy, target.y, omega, dt );
	stepCriticallyDampedSpring( z, vz, target.z, omega, dt );
	value = simd_make_float3( x, y, z );
	velocity = simd_make_float3( vx, vy, vz );
}

inline void stepCriticallyDampedAngleRad( float& angleRad, float& velRadps, float targetRad, float omega,
										  float dt ) noexcept {
	if ( dt <= 0.0f || !std::isfinite( dt ) ) {
		return;
	}
	const float delta = wrapAngleRad( targetRad - angleRad );
	float err = -delta;
	stepCriticallyDampedSpring( err, velRadps, 0.0f, omega, dt );
	angleRad = wrapAngleRad( targetRad + err );
}

[[nodiscard]] inline float verticalFovDegFromFocalLengthMm( float focalLengthMm, float sensorWidthMm,
															float aspectRatio ) noexcept {
	const float safeFocal = std::max( focalLengthMm, 1.0f );
	const float safeSensorW = std::max( sensorWidthMm, 1.0f );
	const float safeAspect = std::max( aspectRatio, 0.1f );
	const float sensorH = safeSensorW / safeAspect;
	const float fovRad = 2.0f * std::atan( sensorH / ( 2.0f * safeFocal ) );
	return std::clamp( fovRad * kFrontierRadToDeg, 1.0f, 175.0f );
}

[[nodiscard]] inline float focalLengthMmFromVerticalFovDeg( float verticalFovDeg, float sensorWidthMm,
															float aspectRatio ) noexcept {
	const float safeFovRad = std::clamp( verticalFovDeg, 1.0f, 175.0f ) * kFrontierDegToRad;
	const float safeSensorW = std::max( sensorWidthMm, 1.0f );
	const float safeAspect = std::max( aspectRatio, 0.1f );
	const float sensorH = safeSensorW / safeAspect;
	const float halfTan = std::max( std::tan( 0.5f * safeFovRad ), 1e-4f );
	return sensorH / ( 2.0f * halfTan );
}

[[nodiscard]] inline simd_float3 forwardFromYawPitchRad( float yawRad, float pitchRad ) noexcept {
	const float cp = std::cos( pitchRad );
	const float sp = std::sin( pitchRad );
	const float cy = std::cos( yawRad );
	const float sy = std::sin( yawRad );
	return safeNormalize3( simd_make_float3( cp * cy, cp * sy, sp ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
}

// Right-handed camera local basis: +X right, +Y up, -Z forward (det([r, u, -f]) == +1).
[[nodiscard]] inline simd_quatf makeLookRotation( simd_float3 forwardDir, float rollRad = 0.0f ) noexcept {
	const simd_float3 f = safeNormalize3( forwardDir, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 upHint = ( std::abs( f.z ) > 0.9995f ) ? simd_make_float3( 0.0f, 1.0f, 0.0f )
															 : simd_make_float3( 0.0f, 0.0f, 1.0f );
	const simd_float3 r = safeNormalize3( simd_cross( f, upHint ), simd_make_float3( 0.0f, -1.0f, 0.0f ) );
	const simd_float3 u = safeNormalize3( simd_cross( r, f ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3x3 basis = simd_matrix( r, u, -f );
	simd_quatf q = safeNormalizeQuat( simd_quaternion( basis ) );
	if ( std::abs( rollRad ) > 1e-6f && std::isfinite( rollRad ) ) {
		const simd_quatf rollQ = simd_quaternion( rollRad, simd_make_float3( 0.0f, 0.0f, -1.0f ) );
		q = safeNormalizeQuat( simd_mul( q, rollQ ) );
	}
	return q;
}

[[nodiscard]] inline CameraFrameOutput
buildCameraFrameFromQuat( simd_float3 positionM, simd_quatf rotation, float verticalFovDeg, float sensorWidthMm,
						  float apertureFStop, float focusDistanceM, float rollRad, float nearPlaneM,
						  float farPlaneM, float aspectRatio, GenreCameraKind rigKind, uint32_t shotId = 0u,
						  uint32_t flags = kCameraFlagNone ) noexcept {
	CameraFrameOutput out{};
	const simd_float3 safePos = isFinite3( positionM ) ? positionM : simd_make_float3( 0.0f, 0.0f, 0.0f );
	const simd_quatf safeQ = safeNormalizeQuat( rotation );
	const simd_float3 r = safeNormalize3( simd_act( safeQ, simd_make_float3( 1.0f, 0.0f, 0.0f ) ),
										  simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 u = safeNormalize3( simd_act( safeQ, simd_make_float3( 0.0f, 1.0f, 0.0f ) ),
										  simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	const simd_float3 f = safeNormalize3( simd_act( safeQ, simd_make_float3( 0.0f, 0.0f, -1.0f ) ),
										  simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	const float safeFov = std::isfinite( verticalFovDeg ) ? std::clamp( verticalFovDeg, 1.0f, 175.0f ) : 45.0f;
	const float safeSensor = std::isfinite( sensorWidthMm ) ? std::max( sensorWidthMm, 1.0f ) : 36.0f;
	const float safeAspect = std::isfinite( aspectRatio ) ? std::max( aspectRatio, 0.1f ) : ( 16.0f / 9.0f );
	const float focalMm = focalLengthMmFromVerticalFovDeg( safeFov, safeSensor, safeAspect );
	const float safeAperture = std::isfinite( apertureFStop ) ? std::clamp( apertureFStop, 0.5f, 64.0f ) : 2.8f;
	const float safeFocus = std::isfinite( focusDistanceM ) ? std::max( focusDistanceM, 0.05f ) : 5.0f;
	const float safeRoll = std::isfinite( rollRad ) ? rollRad : 0.0f;
	const float safeNear = std::isfinite( nearPlaneM ) ? std::max( nearPlaneM, 0.001f ) : 0.05f;
	const float safeFar = std::isfinite( farPlaneM ) ? std::max( farPlaneM, safeNear + 1.0f ) : 2500.0f;

	out.positionAndFov = simd_make_float4( safePos.x, safePos.y, safePos.z, safeFov );
	out.forwardAndFocal = simd_make_float4( f.x, f.y, f.z, focalMm );
	out.rightAndAperture = simd_make_float4( r.x, r.y, r.z, safeAperture );
	out.upAndFocus = simd_make_float4( u.x, u.y, u.z, safeFocus );
	out.rotationQuat = safeQ.vector;
	out.opticsAndPlanes = simd_make_float4( safeSensor, safeRoll, safeNear, safeFar );
	out.aspectRatio = safeAspect;
	out.rigKind = static_cast<uint32_t>( rigKind );
	out.shotId = shotId;
	out.flags = flags;
	return out;
}

[[nodiscard]] inline CameraFrameOutput
buildCameraFrameLookAt( simd_float3 eyeM, simd_float3 targetM, float verticalFovDeg, float sensorWidthMm,
						float apertureFStop, float focusDistanceM, float rollRad, float nearPlaneM,
						float farPlaneM, float aspectRatio, GenreCameraKind rigKind, uint32_t shotId = 0u,
						uint32_t flags = kCameraFlagNone ) noexcept {
	const simd_float3 fwd = safeNormalize3( targetM - eyeM, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_quatf rot = makeLookRotation( fwd, rollRad );
	return buildCameraFrameFromQuat( eyeM, rot, verticalFovDeg, sensorWidthMm, apertureFStop, focusDistanceM,
									 rollRad, nearPlaneM, farPlaneM, aspectRatio, rigKind, shotId, flags );
}

[[nodiscard]] inline CameraFrameOutput blendCameraFrames( const CameraFrameOutput& a,
														  const CameraFrameOutput& b, float weight,
														  GenreCameraKind rigKind, uint32_t shotId,
														  uint32_t flags ) noexcept {
	const float u = std::clamp( weight, 0.0f, 1.0f );
	const simd_float3 pos = a.positionM() + ( b.positionM() - a.positionM() ) * u;
	const simd_quatf rot = safeSlerp( a.quaternion(), b.quaternion(), u );
	const float fov = a.verticalFovDeg() + ( b.verticalFovDeg() - a.verticalFovDeg() ) * u;
	const float sensor = a.sensorWidthMm() + ( b.sensorWidthMm() - a.sensorWidthMm() ) * u;
	const float aperture = a.apertureFStop() + ( b.apertureFStop() - a.apertureFStop() ) * u;
	const float focus = a.focusDistanceM() + ( b.focusDistanceM() - a.focusDistanceM() ) * u;
	const float roll = a.rollRad() + ( b.rollRad() - a.rollRad() ) * u;
	const float nearP = a.nearPlaneM() + ( b.nearPlaneM() - a.nearPlaneM() ) * u;
	const float farP = a.farPlaneM() + ( b.farPlaneM() - a.farPlaneM() ) * u;
	const float aspect = a.aspectRatio + ( b.aspectRatio - a.aspectRatio ) * u;
	return buildCameraFrameFromQuat( pos, rot, fov, sensor, aperture, focus, roll, nearP, farP, aspect, rigKind,
									 shotId, flags );
}

[[nodiscard]] inline simd_float3 evalCubicHermite3( simd_float3 p0, simd_float3 m0, simd_float3 p1,
													simd_float3 m1, double u ) noexcept {
	const double t = std::clamp( u, 0.0, 1.0 );
	const double t2 = t * t;
	const double t3 = t2 * t;
	const float h00 = static_cast<float>( 2.0 * t3 - 3.0 * t2 + 1.0 );
	const float h10 = static_cast<float>( t3 - 2.0 * t2 + t );
	const float h01 = static_cast<float>( -2.0 * t3 + 3.0 * t2 );
	const float h11 = static_cast<float>( t3 - t2 );
	return p0 * h00 + m0 * h10 + p1 * h01 + m1 * h11;
}

[[nodiscard]] inline float evalCubicHermite1( float p0, float m0, float p1, float m1, double u ) noexcept {
	const double t = std::clamp( u, 0.0, 1.0 );
	const double t2 = t * t;
	const double t3 = t2 * t;
	const double h00 = 2.0 * t3 - 3.0 * t2 + 1.0;
	const double h10 = t3 - 2.0 * t2 + t;
	const double h01 = -2.0 * t3 + 3.0 * t2;
	const double h11 = t3 - t2;
	return static_cast<float>( h00 * double( p0 ) + h10 * double( m0 ) + h01 * double( p1 ) +
							   h11 * double( m1 ) );
}

// Barry-Goldman centripetal Catmull-Rom evaluation (zero cusps or self-intersections).
[[nodiscard]] inline simd_float3 evalCentripetalCatmullRom3( simd_float3 p0, simd_float3 p1, simd_float3 p2,
															 simd_float3 p3, double u, float alpha ) noexcept {
	const double clampedU = std::clamp( u, 0.0, 1.0 );
	const double a = std::clamp( double( alpha ), 0.0, 1.0 );
	auto knotDelta = [&]( simd_float3 lhs, simd_float3 rhs ) noexcept -> double {
		const double dist = double( simd_length( rhs - lhs ) );
		if ( dist <= 1e-6 ) {
			return 1e-3;
		}
		return std::pow( dist, a );
	};
	const double t0 = 0.0;
	const double t1 = t0 + knotDelta( p0, p1 );
	const double t2 = t1 + knotDelta( p1, p2 );
	const double t3 = t2 + knotDelta( p2, p3 );
	const double t = t1 + ( t2 - t1 ) * clampedU;

	auto lerpAt = []( simd_float3 v0, simd_float3 v1, double ta, double tb,
					  double tv ) noexcept -> simd_float3 {
		const double denom = tb - ta;
		if ( std::abs( denom ) <= 1e-9 ) {
			return v0;
		}
		const float w = static_cast<float>( ( tv - ta ) / denom );
		return v0 + ( v1 - v0 ) * w;
	};

	const simd_float3 a1 = lerpAt( p0, p1, t0, t1, t );
	const simd_float3 a2 = lerpAt( p1, p2, t1, t2, t );
	const simd_float3 a3 = lerpAt( p2, p3, t2, t3, t );
	const simd_float3 b1 = lerpAt( a1, a2, t0, t2, t );
	const simd_float3 b2 = lerpAt( a2, a3, t1, t3, t );
	return lerpAt( b1, b2, t1, t2, t );
}

[[nodiscard]] inline float evalCatmullRom1( float p0, float p1, float p2, float p3, double u ) noexcept {
	const float m1 = 0.5f * ( p2 - p0 );
	const float m2 = 0.5f * ( p3 - p1 );
	return evalCubicHermite1( p1, m1, p2, m2, u );
}

} // namespace detail

// ============================================================================
// Strict Mirrored Configuration
// Engine/Config/Camera/Frontier/genre_cameras_and_frontier_cinematics_config.json
// ============================================================================
struct GenreCamerasAndFrontierCinematicsConfig {
	struct LimitsConfig {
		uint32_t maxTwinStickTargets = 64u;
		uint32_t maxSequencerTracks = 32u;
		uint32_t maxSequencerKeyframes = 2048u;
		uint32_t maxCutSegments = 256u;
		uint32_t maxCueKeyframes = 512u;
		uint32_t maxTimeDilationKeys = 128u;
		uint32_t maxSubSequences = 32u;
		uint32_t maxSubSequenceDepth = 8u;
		uint32_t maxTakeSamples = 16384u;
		uint32_t maxTakeTracks = 16u;
		uint32_t maxDialogueParticipants = 8u;
		uint32_t maxPhotoObstacles = 64u;
	};

	struct OpticsDefaultsConfig {
		float sensorWidthMm = 36.0f;
		float nearPlaneM = 0.05f;
		float farPlaneM = 2500.0f;
		float defaultAspectRatio = 1.7777778f;
		float defaultApertureFStop = 2.8f;
		float defaultFocusDistanceM = 5.0f;
	};

	struct SideScroller25DConfig {
		float cameraDepthM = 14.0f;
		float verticalFovDeg = 42.0f;
		float deadzoneHalfWidthM = 1.6f;
		float deadzoneHalfHeightM = 1.1f;
		float deadzoneHysteresisM = 0.25f;
		float lookAheadDistanceM = 2.4f;
		float lookAheadFlipDistanceM = 0.45f;
		float lookAheadOmega = 6.0f;
		float horizontalTrackOmega = 9.5f;
		float verticalTrackOmega = 7.5f;
		float platformSnapOmega = 10.0f;
		float airborneSoftZoneUpM = 2.6f;
		float airborneSoftZoneDownM = 1.8f;
		float verticalFramingOffsetM = 1.2f;
	};

	struct IsometricRtsConfig {
		float minAltitudeM = 10.0f;
		float maxAltitudeM = 65.0f;
		float closePitchDeg = -36.0f;
		float farPitchDeg = -74.0f;
		float closeFovDeg = 48.0f;
		float farFovDeg = 36.0f;
		float defaultZoom01 = 0.35f;
		float zoomOmega = 11.0f;
		float panAccelMps2 = 85.0f;
		float panMaxSpeedMps = 32.0f;
		float panDragPerSec = 8.5f;
		float edgePanMarginUv = 0.04f;
		float yawSnapIncrementDeg = 45.0f;
		float yawOrbitOmega = 12.0f;
		float minTerrainClearanceM = 3.5f;
	};

	struct TopDownTwinStickConfig {
		float minAltitudeM = 12.0f;
		float maxAltitudeM = 42.0f;
		float pitchDeg = -68.0f;
		float verticalFovDeg = 46.0f;
		float aimLeadFraction = 0.32f;
		float aimAsymmetricForwardBias = 1.25f;
		float maxAimLeadM = 5.5f;
		float positionOmega = 11.0f;
		float zoomOmega = 6.5f;
		float framingPaddingFraction = 0.22f;
	};

	struct DynamicSplitScreenConfig {
		float mergeDistanceM = 8.0f;
		float splitDistanceM = 14.0f;
		float blendOmega = 8.0f;
		float sharedCameraPitchDeg = -52.0f;
		float sharedCameraFovDeg = 48.0f;
		float sharedMinDistanceM = 12.0f;
		float sharedMaxDistanceM = 34.0f;
		float individualCameraDistanceM = 13.5f;
		float framingPaddingFraction = 0.25f;
		float dividerWidthPx = 3.0f;
	};

	struct VehicleRigConfig {
		float baseFovDeg = 58.0f;
		float maxSpeedFovBoostDeg = 24.0f;
		float fovMaxSpeedMps = 75.0f;
		float fovResponseExponent = 1.15f;
		float fovOmega = 8.5f;
		float chaseDistanceM = 6.2f;
		float chaseHeightM = 2.1f;
		float chaseLookAheadM = 4.0f;
		float chasePosOmega = 10.5f;
		float driftYawLagOmega = 4.2f;
		float slipLookIntoTurnGain = 0.68f;
		float maxSlipAngleDeg = 42.0f;
		simd_float3 cockpitLocalOffsetM = simd_make_float3( 0.35f, -0.38f, 1.18f );
		simd_float3 hoodLocalOffsetM = simd_make_float3( 1.45f, 0.0f, 1.05f );
		float cockpitGforceLongGainMPerG = 0.045f;
		float cockpitGforceLatGainMPerG = 0.038f;
		float cockpitGforceVertGainMPerG = 0.025f;
		float cockpitHeadMaxOffsetM = 0.14f;
		float cockpitHeadOmega = 14.0f;
		float cockpitHeadDamping = 0.78f;
		float cockpitRollPerLatGDeg = 3.2f;
	};

	struct PhotoModeConfig {
		float flySpeedMps = 6.0f;
		float flyFastMultiplier = 3.0f;
		float flyDampingOmega = 14.0f;
		float orbitMinRadiusM = 0.6f;
		float orbitMaxRadiusM = 25.0f;
		float orbitDefaultRadiusM = 3.2f;
		float maxTetherRadiusM = 30.0f;
		float collisionSphereRadiusM = 0.35f;
		float minFocalLengthMm = 14.0f;
		float maxFocalLengthMm = 200.0f;
		float minApertureFStop = 1.2f;
		float maxApertureFStop = 22.0f;
		float minFocusDistanceM = 0.2f;
		float maxFocusDistanceM = 500.0f;
		float maxRollDeg = 180.0f;
		float guideLineOpacity = 0.65f;
		float guideLineThicknessPx = 1.5f;
	};

	struct SequencerConfig {
		uint32_t defaultFpsNumerator = 60u;
		uint32_t defaultFpsDenominator = 1u;
		float catmullRomAlpha = 0.5f;
		float minTimeDilation = 0.01f;
		float maxTimeDilation = 16.0f;
		ScrubCuePolicy defaultCuePolicy = kScrubCueForwardOnly;
	};

	struct DialogueDirectorConfig {
		float preferredLineSideSign = 1.0f;
		float minLineOfActionMarginM = 0.35f;
		float otsBackOffsetM = 1.15f;
		float otsSideOffsetM = 0.68f;
		float otsEyeOffsetM = 0.04f;
		float otsFocalLengthMm = 50.0f;
		float otsApertureFStop = 2.2f;
		float closeupDistanceM = 1.35f;
		float closeupAngleOffAxisDeg = 24.0f;
		float closeupFocalLengthMm = 85.0f;
		float closeupApertureFStop = 2.0f;
		float twoShotFocalLengthMm = 35.0f;
		float twoShotApertureFStop = 4.0f;
		float twoShotMarginFraction = 0.28f;
		float minShotHoldSec = 1.1f;
		float turnCutDelaySec = 0.12f;
		float reactionInsertCadenceSec = 4.5f;
		float reactionInsertDurationSec = 1.6f;
		float leadRoomFraction = 0.14f;
	};

	struct TakeRecorderConfig {
		uint32_t sampleRateHz = 60u;
		float positionDedupEpsilonM = 0.0f;
		float rotationDedupEpsilonRad = 0.0f;
		CurveInterpMode defaultBakeInterp = kCurveInterpCatmullRom;
	};

	uint32_t schemaVersion = 1u;
	LimitsConfig limits{};
	OpticsDefaultsConfig optics{};
	SideScroller25DConfig sideScroller{};
	IsometricRtsConfig isometricRts{};
	TopDownTwinStickConfig twinStick{};
	DynamicSplitScreenConfig splitScreen{};
	VehicleRigConfig vehicle{};
	PhotoModeConfig photoMode{};
	SequencerConfig sequencer{};
	DialogueDirectorConfig dialogue{};
	TakeRecorderConfig takeRecorder{};

	[[nodiscard]] static ScrubCuePolicy parseCuePolicy( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "forward_only" ) {
			return kScrubCueForwardOnly;
		}
		if ( s == "bidirectional" ) {
			return kScrubCueBidirectional;
		}
		if ( s == "suppress" ) {
			return kScrubCueSuppress;
		}
		ok = false;
		return kScrubCueForwardOnly;
	}

	[[nodiscard]] static CurveInterpMode parseInterpMode( std::string_view s, bool& ok ) noexcept {
		ok = true;
		if ( s == "step" ) {
			return kCurveInterpStep;
		}
		if ( s == "linear" ) {
			return kCurveInterpLinear;
		}
		if ( s == "cubic_hermite" ) {
			return kCurveInterpCubicHermite;
		}
		if ( s == "catmull_rom" ) {
			return kCurveInterpCatmullRom;
		}
		ok = false;
		return kCurveInterpCatmullRom;
	}

	[[nodiscard]] static engine::core::ConfigResult<GenreCamerasAndFrontierCinematicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		GenreCamerasAndFrontierCinematicsConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );

		r.requireObject( "limits", [&]( engine::core::ConfigReader& lim ) {
			cfg.limits.maxTwinStickTargets = lim.requireUintAtLeast( "max_twin_stick_targets", 1u );
			cfg.limits.maxSequencerTracks = lim.requireUintAtLeast( "max_sequencer_tracks", 1u );
			cfg.limits.maxSequencerKeyframes = lim.requireUintAtLeast( "max_sequencer_keyframes", 2u );
			cfg.limits.maxCutSegments = lim.requireUintAtLeast( "max_cut_segments", 1u );
			cfg.limits.maxCueKeyframes = lim.requireUintAtLeast( "max_cue_keyframes", 1u );
			cfg.limits.maxTimeDilationKeys = lim.requireUintAtLeast( "max_time_dilation_keys", 1u );
			cfg.limits.maxSubSequences = lim.requireUintAtLeast( "max_sub_sequences", 1u );
			cfg.limits.maxSubSequenceDepth = lim.requireUint( "max_sub_sequence_depth", 1u, 32u );
			cfg.limits.maxTakeSamples = lim.requireUintAtLeast( "max_take_samples", 2u );
			cfg.limits.maxTakeTracks = lim.requireUintAtLeast( "max_take_tracks", 1u );
			cfg.limits.maxDialogueParticipants = lim.requireUintAtLeast( "max_dialogue_participants", 2u );
			cfg.limits.maxPhotoObstacles = lim.requireUintAtLeast( "max_photo_obstacles", 1u );
		} );

		r.requireObject( "optics_defaults", [&]( engine::core::ConfigReader& o ) {
			cfg.optics.sensorWidthMm = o.requireFloat( "sensor_width_mm", 4.0f, 100.0f );
			cfg.optics.nearPlaneM = o.requireFloat( "near_plane_m", 0.001f, 10.0f );
			cfg.optics.farPlaneM = o.requireFloat( "far_plane_m", 10.0f, 1000000.0f );
			cfg.optics.defaultAspectRatio = o.requireFloat( "default_aspect_ratio", 0.5f, 4.0f );
			cfg.optics.defaultApertureFStop = o.requireFloat( "default_aperture_fstop", 0.7f, 64.0f );
			cfg.optics.defaultFocusDistanceM = o.requireFloat( "default_focus_distance_m", 0.05f, 10000.0f );
			if ( o.ok() && cfg.optics.farPlaneM <= cfg.optics.nearPlaneM ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "far_plane_m",
						"far_plane_m must exceed near_plane_m" );
			}
		} );

		r.requireObject( "side_scroller_25d", [&]( engine::core::ConfigReader& s ) {
			cfg.sideScroller.cameraDepthM = s.requireFloat( "camera_depth_m", 1.0f, 200.0f );
			cfg.sideScroller.verticalFovDeg = s.requireFloat( "vertical_fov_deg", 10.0f, 120.0f );
			cfg.sideScroller.deadzoneHalfWidthM = s.requireFloat( "deadzone_half_width_m", 0.0f, 50.0f );
			cfg.sideScroller.deadzoneHalfHeightM = s.requireFloat( "deadzone_half_height_m", 0.0f, 50.0f );
			cfg.sideScroller.deadzoneHysteresisM = s.requireFloat( "deadzone_hysteresis_m", 0.0f, 10.0f );
			cfg.sideScroller.lookAheadDistanceM = s.requireFloat( "look_ahead_distance_m", 0.0f, 30.0f );
			cfg.sideScroller.lookAheadFlipDistanceM =
				s.requireFloat( "look_ahead_flip_distance_m", 0.0f, 20.0f );
			cfg.sideScroller.lookAheadOmega = s.requireFloat( "look_ahead_omega", 0.5f, 60.0f );
			cfg.sideScroller.horizontalTrackOmega = s.requireFloat( "horizontal_track_omega", 0.5f, 60.0f );
			cfg.sideScroller.verticalTrackOmega = s.requireFloat( "vertical_track_omega", 0.5f, 60.0f );
			cfg.sideScroller.platformSnapOmega = s.requireFloat( "platform_snap_omega", 0.5f, 60.0f );
			cfg.sideScroller.airborneSoftZoneUpM = s.requireFloat( "airborne_soft_zone_up_m", 0.0f, 30.0f );
			cfg.sideScroller.airborneSoftZoneDownM = s.requireFloat( "airborne_soft_zone_down_m", 0.0f, 30.0f );
			cfg.sideScroller.verticalFramingOffsetM =
				s.requireFloat( "vertical_framing_offset_m", -20.0f, 20.0f );
		} );

		r.requireObject( "isometric_rts", [&]( engine::core::ConfigReader& ir ) {
			cfg.isometricRts.minAltitudeM = ir.requireFloat( "min_altitude_m", 1.0f, 500.0f );
			cfg.isometricRts.maxAltitudeM = ir.requireFloat( "max_altitude_m", 2.0f, 2000.0f );
			cfg.isometricRts.closePitchDeg = ir.requireFloat( "close_pitch_deg", -88.0f, -5.0f );
			cfg.isometricRts.farPitchDeg = ir.requireFloat( "far_pitch_deg", -89.0f, -10.0f );
			cfg.isometricRts.closeFovDeg = ir.requireFloat( "close_fov_deg", 15.0f, 110.0f );
			cfg.isometricRts.farFovDeg = ir.requireFloat( "far_fov_deg", 15.0f, 110.0f );
			cfg.isometricRts.defaultZoom01 = ir.requireFloat( "default_zoom_01", 0.0f, 1.0f );
			cfg.isometricRts.zoomOmega = ir.requireFloat( "zoom_omega", 0.5f, 60.0f );
			cfg.isometricRts.panAccelMps2 = ir.requireFloat( "pan_accel_mps2", 1.0f, 1000.0f );
			cfg.isometricRts.panMaxSpeedMps = ir.requireFloat( "pan_max_speed_mps", 0.5f, 500.0f );
			cfg.isometricRts.panDragPerSec = ir.requireFloat( "pan_drag_per_sec", 0.2f, 60.0f );
			cfg.isometricRts.edgePanMarginUv = ir.requireFloat( "edge_pan_margin_uv", 0.0f, 0.45f );
			cfg.isometricRts.yawSnapIncrementDeg = ir.requireFloat( "yaw_snap_increment_deg", 5.0f, 180.0f );
			cfg.isometricRts.yawOrbitOmega = ir.requireFloat( "yaw_orbit_omega", 0.5f, 60.0f );
			cfg.isometricRts.minTerrainClearanceM = ir.requireFloat( "min_terrain_clearance_m", 0.2f, 100.0f );
			if ( ir.ok() && cfg.isometricRts.maxAltitudeM <= cfg.isometricRts.minAltitudeM ) {
				ir.fail( engine::core::ConfigErrorCode::RangeViolation, "max_altitude_m",
						 "max_altitude_m must exceed min_altitude_m" );
			}
			if ( ir.ok() && cfg.isometricRts.farPitchDeg >= cfg.isometricRts.closePitchDeg ) {
				ir.fail( engine::core::ConfigErrorCode::RangeViolation, "far_pitch_deg",
						 "far_pitch_deg must be steeper (more negative) than close_pitch_deg" );
			}
		} );

		r.requireObject( "top_down_twin_stick", [&]( engine::core::ConfigReader& ts ) {
			cfg.twinStick.minAltitudeM = ts.requireFloat( "min_altitude_m", 1.0f, 200.0f );
			cfg.twinStick.maxAltitudeM = ts.requireFloat( "max_altitude_m", 2.0f, 500.0f );
			cfg.twinStick.pitchDeg = ts.requireFloat( "pitch_deg", -89.0f, -20.0f );
			cfg.twinStick.verticalFovDeg = ts.requireFloat( "vertical_fov_deg", 15.0f, 110.0f );
			cfg.twinStick.aimLeadFraction = ts.requireFloat( "aim_lead_fraction", 0.0f, 1.0f );
			cfg.twinStick.aimAsymmetricForwardBias =
				ts.requireFloat( "aim_asymmetric_forward_bias", 0.5f, 3.0f );
			cfg.twinStick.maxAimLeadM = ts.requireFloat( "max_aim_lead_m", 0.0f, 50.0f );
			cfg.twinStick.positionOmega = ts.requireFloat( "position_omega", 0.5f, 60.0f );
			cfg.twinStick.zoomOmega = ts.requireFloat( "zoom_omega", 0.5f, 60.0f );
			cfg.twinStick.framingPaddingFraction = ts.requireFloat( "framing_padding_fraction", 0.0f, 2.0f );
			if ( ts.ok() && cfg.twinStick.maxAltitudeM <= cfg.twinStick.minAltitudeM ) {
				ts.fail( engine::core::ConfigErrorCode::RangeViolation, "max_altitude_m",
						 "max_altitude_m must exceed min_altitude_m" );
			}
		} );

		r.requireObject( "dynamic_split_screen", [&]( engine::core::ConfigReader& sp ) {
			cfg.splitScreen.mergeDistanceM = sp.requireFloat( "merge_distance_m", 0.5f, 200.0f );
			cfg.splitScreen.splitDistanceM = sp.requireFloat( "split_distance_m", 1.0f, 400.0f );
			cfg.splitScreen.blendOmega = sp.requireFloat( "blend_omega", 0.5f, 60.0f );
			cfg.splitScreen.sharedCameraPitchDeg = sp.requireFloat( "shared_camera_pitch_deg", -89.0f, -10.0f );
			cfg.splitScreen.sharedCameraFovDeg = sp.requireFloat( "shared_camera_fov_deg", 15.0f, 110.0f );
			cfg.splitScreen.sharedMinDistanceM = sp.requireFloat( "shared_min_distance_m", 1.0f, 200.0f );
			cfg.splitScreen.sharedMaxDistanceM = sp.requireFloat( "shared_max_distance_m", 2.0f, 500.0f );
			cfg.splitScreen.individualCameraDistanceM =
				sp.requireFloat( "individual_camera_distance_m", 1.0f, 200.0f );
			cfg.splitScreen.framingPaddingFraction = sp.requireFloat( "framing_padding_fraction", 0.0f, 2.0f );
			cfg.splitScreen.dividerWidthPx = sp.requireFloat( "divider_width_px", 0.0f, 32.0f );
			if ( sp.ok() && cfg.splitScreen.splitDistanceM <= cfg.splitScreen.mergeDistanceM ) {
				sp.fail( engine::core::ConfigErrorCode::RangeViolation, "split_distance_m",
						 "split_distance_m must exceed merge_distance_m" );
			}
			if ( sp.ok() && cfg.splitScreen.sharedMaxDistanceM <= cfg.splitScreen.sharedMinDistanceM ) {
				sp.fail( engine::core::ConfigErrorCode::RangeViolation, "shared_max_distance_m",
						 "shared_max_distance_m must exceed shared_min_distance_m" );
			}
		} );

		r.requireObject( "vehicle_rig", [&]( engine::core::ConfigReader& v ) {
			cfg.vehicle.baseFovDeg = v.requireFloat( "base_fov_deg", 25.0f, 110.0f );
			cfg.vehicle.maxSpeedFovBoostDeg = v.requireFloat( "max_speed_fov_boost_deg", 0.0f, 55.0f );
			cfg.vehicle.fovMaxSpeedMps = v.requireFloat( "fov_max_speed_mps", 5.0f, 300.0f );
			cfg.vehicle.fovResponseExponent = v.requireFloat( "fov_response_exponent", 0.25f, 4.0f );
			cfg.vehicle.fovOmega = v.requireFloat( "fov_omega", 0.5f, 60.0f );
			cfg.vehicle.chaseDistanceM = v.requireFloat( "chase_distance_m", 1.5f, 30.0f );
			cfg.vehicle.chaseHeightM = v.requireFloat( "chase_height_m", 0.3f, 15.0f );
			cfg.vehicle.chaseLookAheadM = v.requireFloat( "chase_look_ahead_m", 0.0f, 30.0f );
			cfg.vehicle.chasePosOmega = v.requireFloat( "chase_pos_omega", 0.5f, 60.0f );
			cfg.vehicle.driftYawLagOmega = v.requireFloat( "drift_yaw_lag_omega", 0.5f, 60.0f );
			cfg.vehicle.slipLookIntoTurnGain = v.requireFloat( "slip_look_into_turn_gain", 0.0f, 2.0f );
			cfg.vehicle.maxSlipAngleDeg = v.requireFloat( "max_slip_angle_deg", 5.0f, 80.0f );
			const engine::core::ConfigVec3 cockpitV = v.requireVec3( "cockpit_local_offset_m", -10.0f, 10.0f );
			cfg.vehicle.cockpitLocalOffsetM = simd_make_float3( cockpitV.x, cockpitV.y, cockpitV.z );
			const engine::core::ConfigVec3 hoodV = v.requireVec3( "hood_local_offset_m", -10.0f, 10.0f );
			cfg.vehicle.hoodLocalOffsetM = simd_make_float3( hoodV.x, hoodV.y, hoodV.z );
			cfg.vehicle.cockpitGforceLongGainMPerG =
				v.requireFloat( "cockpit_gforce_long_gain_m_per_g", 0.0f, 0.25f );
			cfg.vehicle.cockpitGforceLatGainMPerG =
				v.requireFloat( "cockpit_gforce_lat_gain_m_per_g", 0.0f, 0.25f );
			cfg.vehicle.cockpitGforceVertGainMPerG =
				v.requireFloat( "cockpit_gforce_vert_gain_m_per_g", 0.0f, 0.25f );
			cfg.vehicle.cockpitHeadMaxOffsetM = v.requireFloat( "cockpit_head_max_offset_m", 0.01f, 0.5f );
			cfg.vehicle.cockpitHeadOmega = v.requireFloat( "cockpit_head_omega", 1.0f, 80.0f );
			cfg.vehicle.cockpitHeadDamping = v.requireFloat( "cockpit_head_damping", 0.2f, 2.0f );
			cfg.vehicle.cockpitRollPerLatGDeg = v.requireFloat( "cockpit_roll_per_lat_g_deg", 0.0f, 15.0f );
		} );

		r.requireObject( "photo_mode", [&]( engine::core::ConfigReader& p ) {
			cfg.photoMode.flySpeedMps = p.requireFloat( "fly_speed_mps", 0.2f, 100.0f );
			cfg.photoMode.flyFastMultiplier = p.requireFloat( "fly_fast_multiplier", 1.0f, 10.0f );
			cfg.photoMode.flyDampingOmega = p.requireFloat( "fly_damping_omega", 0.5f, 60.0f );
			cfg.photoMode.orbitMinRadiusM = p.requireFloat( "orbit_min_radius_m", 0.1f, 50.0f );
			cfg.photoMode.orbitMaxRadiusM = p.requireFloat( "orbit_max_radius_m", 0.5f, 500.0f );
			cfg.photoMode.orbitDefaultRadiusM = p.requireFloat( "orbit_default_radius_m", 0.2f, 200.0f );
			cfg.photoMode.maxTetherRadiusM = p.requireFloat( "max_tether_radius_m", 1.0f, 1000.0f );
			cfg.photoMode.collisionSphereRadiusM = p.requireFloat( "collision_sphere_radius_m", 0.05f, 5.0f );
			cfg.photoMode.minFocalLengthMm = p.requireFloat( "min_focal_length_mm", 4.0f, 100.0f );
			cfg.photoMode.maxFocalLengthMm = p.requireFloat( "max_focal_length_mm", 20.0f, 1200.0f );
			cfg.photoMode.minApertureFStop = p.requireFloat( "min_aperture_fstop", 0.7f, 16.0f );
			cfg.photoMode.maxApertureFStop = p.requireFloat( "max_aperture_fstop", 2.0f, 64.0f );
			cfg.photoMode.minFocusDistanceM = p.requireFloat( "min_focus_distance_m", 0.05f, 20.0f );
			cfg.photoMode.maxFocusDistanceM = p.requireFloat( "max_focus_distance_m", 1.0f, 10000.0f );
			cfg.photoMode.maxRollDeg = p.requireFloat( "max_roll_deg", 0.0f, 180.0f );
			cfg.photoMode.guideLineOpacity = p.requireFloat( "guide_line_opacity", 0.0f, 1.0f );
			cfg.photoMode.guideLineThicknessPx = p.requireFloat( "guide_line_thickness_px", 0.5f, 12.0f );
			if ( p.ok() && cfg.photoMode.orbitMaxRadiusM <= cfg.photoMode.orbitMinRadiusM ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "orbit_max_radius_m",
						"orbit_max_radius_m must exceed orbit_min_radius_m" );
			}
			if ( p.ok() && cfg.photoMode.maxFocalLengthMm <= cfg.photoMode.minFocalLengthMm ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "max_focal_length_mm",
						"max_focal_length_mm must exceed min_focal_length_mm" );
			}
			if ( p.ok() && cfg.photoMode.maxApertureFStop <= cfg.photoMode.minApertureFStop ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "max_aperture_fstop",
						"max_aperture_fstop must exceed min_aperture_fstop" );
			}
			if ( p.ok() && cfg.photoMode.maxFocusDistanceM <= cfg.photoMode.minFocusDistanceM ) {
				p.fail( engine::core::ConfigErrorCode::RangeViolation, "max_focus_distance_m",
						"max_focus_distance_m must exceed min_focus_distance_m" );
			}
		} );

		r.requireObject( "sequencer", [&]( engine::core::ConfigReader& seq ) {
			cfg.sequencer.defaultFpsNumerator = seq.requireUint( "default_fps_numerator", 1u, 100000u );
			cfg.sequencer.defaultFpsDenominator = seq.requireUint( "default_fps_denominator", 1u, 10000u );
			cfg.sequencer.catmullRomAlpha = seq.requireFloat( "catmull_rom_alpha", 0.0f, 1.0f );
			cfg.sequencer.minTimeDilation = seq.requireFloat( "min_time_dilation", 0.001f, 1.0f );
			cfg.sequencer.maxTimeDilation = seq.requireFloat( "max_time_dilation", 1.0f, 128.0f );
			const std::string polStr = seq.requireString( "default_cue_policy", false );
			bool polOk = false;
			cfg.sequencer.defaultCuePolicy = parseCuePolicy( polStr, polOk );
			if ( !polOk && seq.ok() ) {
				seq.fail( engine::core::ConfigErrorCode::RangeViolation, "default_cue_policy",
						  "unknown default_cue_policy '" + polStr + "'" );
			}
			if ( seq.ok() && cfg.sequencer.maxTimeDilation <= cfg.sequencer.minTimeDilation ) {
				seq.fail( engine::core::ConfigErrorCode::RangeViolation, "max_time_dilation",
						  "max_time_dilation must exceed min_time_dilation" );
			}
		} );

		r.requireObject( "dialogue_director", [&]( engine::core::ConfigReader& d ) {
			cfg.dialogue.preferredLineSideSign = d.requireFloat( "preferred_line_side_sign", -1.0f, 1.0f );
			if ( d.ok() && std::abs( cfg.dialogue.preferredLineSideSign ) < 0.5f ) {
				d.fail( engine::core::ConfigErrorCode::RangeViolation, "preferred_line_side_sign",
						"preferred_line_side_sign must be -1.0 or +1.0" );
			}
			cfg.dialogue.preferredLineSideSign = ( cfg.dialogue.preferredLineSideSign >= 0.0f ) ? 1.0f : -1.0f;
			cfg.dialogue.minLineOfActionMarginM = d.requireFloat( "min_line_of_action_margin_m", 0.05f, 5.0f );
			cfg.dialogue.otsBackOffsetM = d.requireFloat( "ots_back_offset_m", 0.25f, 6.0f );
			cfg.dialogue.otsSideOffsetM = d.requireFloat( "ots_side_offset_m", 0.15f, 4.0f );
			cfg.dialogue.otsEyeOffsetM = d.requireFloat( "ots_eye_offset_m", -0.5f, 0.5f );
			cfg.dialogue.otsFocalLengthMm = d.requireFloat( "ots_focal_length_mm", 18.0f, 200.0f );
			cfg.dialogue.otsApertureFStop = d.requireFloat( "ots_aperture_fstop", 1.0f, 22.0f );
			cfg.dialogue.closeupDistanceM = d.requireFloat( "closeup_distance_m", 0.4f, 6.0f );
			cfg.dialogue.closeupAngleOffAxisDeg = d.requireFloat( "closeup_angle_off_axis_deg", 5.0f, 75.0f );
			cfg.dialogue.closeupFocalLengthMm = d.requireFloat( "closeup_focal_length_mm", 24.0f, 250.0f );
			cfg.dialogue.closeupApertureFStop = d.requireFloat( "closeup_aperture_fstop", 1.0f, 22.0f );
			cfg.dialogue.twoShotFocalLengthMm = d.requireFloat( "two_shot_focal_length_mm", 14.0f, 135.0f );
			cfg.dialogue.twoShotApertureFStop = d.requireFloat( "two_shot_aperture_fstop", 1.0f, 22.0f );
			cfg.dialogue.twoShotMarginFraction = d.requireFloat( "two_shot_margin_fraction", 0.05f, 1.5f );
			cfg.dialogue.minShotHoldSec = d.requireFloat( "min_shot_hold_sec", 0.1f, 30.0f );
			cfg.dialogue.turnCutDelaySec = d.requireFloat( "turn_cut_delay_sec", 0.0f, 3.0f );
			cfg.dialogue.reactionInsertCadenceSec =
				d.requireFloat( "reaction_insert_cadence_sec", 0.5f, 60.0f );
			cfg.dialogue.reactionInsertDurationSec =
				d.requireFloat( "reaction_insert_duration_sec", 0.2f, 20.0f );
			cfg.dialogue.leadRoomFraction = d.requireFloat( "lead_room_fraction", 0.0f, 0.45f );
		} );

		r.requireObject( "take_recorder", [&]( engine::core::ConfigReader& tr ) {
			cfg.takeRecorder.sampleRateHz = tr.requireUint( "sample_rate_hz", 1u, 1000u );
			cfg.takeRecorder.positionDedupEpsilonM = tr.requireFloat( "position_dedup_epsilon_m", 0.0f, 1.0f );
			cfg.takeRecorder.rotationDedupEpsilonRad =
				tr.requireFloat( "rotation_dedup_epsilon_rad", 0.0f, 0.5f );
			const std::string interpStr = tr.requireString( "default_bake_interp", false );
			bool interpOk = false;
			cfg.takeRecorder.defaultBakeInterp = parseInterpMode( interpStr, interpOk );
			if ( !interpOk && tr.ok() ) {
				tr.fail( engine::core::ConfigErrorCode::RangeViolation, "default_bake_interp",
						 "unknown default_bake_interp '" + interpStr + "'" );
			}
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<GenreCamerasAndFrontierCinematicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<GenreCamerasAndFrontierCinematicsConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<GenreCamerasAndFrontierCinematicsConfig>
	fromJsonString( std::string_view jsonText, std::string_view virtualPath = "<memory>" ) {
		auto doc = engine::core::parseConfigJson( jsonText, virtualPath );
		if ( !doc ) {
			return engine::core::configErr<GenreCamerasAndFrontierCinematicsConfig>( std::move( doc ).error() );
		}
		if ( !doc.value().isObject() ) {
			return engine::core::configErr<GenreCamerasAndFrontierCinematicsConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::TypeMismatch,
				std::string( virtualPath ),
				{},
				doc.value().line(),
				doc.value().column(),
				"root JSON value must be an object",
			} );
		}
		return fromConfig( doc.value().asObject(), virtualPath );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GenreCamerasAndFrontierCinematicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GenreCamerasAndFrontierCinematicsConfig>(
			"Camera/Frontier/GenreCamerasAndFrontierCinematics" );
	}
};

// ============================================================================
// 1. 2.5D / Side-Scroller Camera Rig
//    Hysteresis deadzone window, directional look-ahead lead, vertical
//    platform-snap grounding, and frustum-aware room-bounds clamping.
//    World plane: +X horizontal travel, +Z vertical elevation, camera at -Y.
// ============================================================================
struct SideScroller25DInput {
	simd_float3 targetPositionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 targetVelocityMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float facingSign = 0.0f; // -1 left, +1 right, 0 = infer from travel
	float platformGroundZM = 0.0f;
	bool isGrounded = true;
	bool hasRoomBounds = false;
	float roomMinXM = -100.0f;
	float roomMaxXM = 100.0f;
	float roomMinZM = -50.0f;
	float roomMaxZM = 50.0f;
	float aspectRatio = 1.7777778f;
};

class SideScroller25DRig {
public:
	SideScroller25DRig() = default;

	explicit SideScroller25DRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.sideScroller;
		optics_ = cfg.optics;
	}

	void reset( simd_float3 targetPosM, float aspectRatio = 0.0f ) noexcept {
		const float aspect = ( aspectRatio > 0.1f ) ? aspectRatio : optics_.defaultAspectRatio;
		deadzoneCenterX_ = targetPosM.x;
		deadzoneCenterZ_ = targetPosM.z + cfg_.verticalFramingOffsetM;
		focusX_ = targetPosM.x;
		focusZ_ = targetPosM.z + cfg_.verticalFramingOffsetM;
		focusVelX_ = 0.0f;
		focusVelZ_ = 0.0f;
		lookAheadCurrentX_ = 0.0f;
		lookAheadVelX_ = 0.0f;
		lookAheadTargetX_ = 0.0f;
		lastAnchorTargetX_ = targetPosM.x;
		trackingX_ = false;
		trackingZ_ = false;
		latchedFacing_ = 0.0f;
		groundedAnchorZ_ = targetPosM.z;
		planeYM_ = targetPosM.y;
		initialized_ = true;
		output_ = buildFrame( focusX_, focusZ_, aspect, kCameraFlagNone );
	}

	[[nodiscard]] const CameraFrameOutput& step( const SideScroller25DInput& in, float dtSec ) noexcept {
		if ( !initialized_ ) {
			reset( in.targetPositionM, in.aspectRatio );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;
		planeYM_ = std::isfinite( in.targetPositionM.y ) ? in.targetPositionM.y : planeYM_;
		const float targetX = std::isfinite( in.targetPositionM.x ) ? in.targetPositionM.x : deadzoneCenterX_;
		const float targetZ = std::isfinite( in.targetPositionM.z ) ? in.targetPositionM.z : groundedAnchorZ_;

		const float halfW = std::max( cfg_.deadzoneHalfWidthM, 0.0f );
		const float hyst = std::clamp( cfg_.deadzoneHysteresisM, 0.0f, halfW );
		const float dx = targetX - deadzoneCenterX_;

		// Horizontal deadzone with hysteresis band: zero motion strictly inside window.
		if ( !trackingX_ ) {
			if ( dx > halfW ) {
				deadzoneCenterX_ = targetX - halfW;
				trackingX_ = true;
				latchedFacing_ = 1.0f;
				lastAnchorTargetX_ = targetX;
			} else if ( dx < -halfW ) {
				deadzoneCenterX_ = targetX + halfW;
				trackingX_ = true;
				latchedFacing_ = -1.0f;
				lastAnchorTargetX_ = targetX;
			}
		} else {
			if ( dx > halfW ) {
				deadzoneCenterX_ = targetX - halfW;
				latchedFacing_ = 1.0f;
				lastAnchorTargetX_ = targetX;
			} else if ( dx < -halfW ) {
				deadzoneCenterX_ = targetX + halfW;
				latchedFacing_ = -1.0f;
				lastAnchorTargetX_ = targetX;
			} else if ( std::abs( dx ) <= std::max( halfW - hyst, 0.0f ) ) {
				trackingX_ = false;
			}
		}

		// Directional look-ahead engages only once travel exits deadzone or surpasses flip distance.
		const float desiredDir = ( std::abs( in.facingSign ) > 0.5f )
									 ? ( in.facingSign > 0.0f ? 1.0f : -1.0f )
									 : ( ( std::abs( in.targetVelocityMps.x ) > 0.25f )
											 ? ( in.targetVelocityMps.x > 0.0f ? 1.0f : -1.0f )
											 : latchedFacing_ );
		if ( trackingX_ && std::abs( desiredDir ) > 0.5f ) {
			if ( std::abs( targetX - lastAnchorTargetX_ ) >= cfg_.lookAheadFlipDistanceM ||
				 desiredDir == latchedFacing_ ) {
				latchedFacing_ = desiredDir;
				lookAheadTargetX_ = latchedFacing_ * cfg_.lookAheadDistanceM;
			}
		}

		if ( std::abs( lookAheadTargetX_ - lookAheadCurrentX_ ) > 1e-6f ||
			 std::abs( lookAheadVelX_ ) > 1e-6f ) {
			detail::stepCriticallyDampedSpring( lookAheadCurrentX_, lookAheadVelX_, lookAheadTargetX_,
												cfg_.lookAheadOmega, dt );
		}
		const float desiredFocusX = deadzoneCenterX_ + lookAheadCurrentX_;
		if ( std::abs( desiredFocusX - focusX_ ) > 1e-6f || std::abs( focusVelX_ ) > 1e-6f ) {
			detail::stepCriticallyDampedSpring( focusX_, focusVelX_, desiredFocusX, cfg_.horizontalTrackOmega,
												dt );
		}

		// Vertical platform-snap grounding & airborne soft-zone hysteresis.
		float desiredFocusZ = deadzoneCenterZ_;
		float vertOmega = cfg_.verticalTrackOmega;
		if ( in.isGrounded ) {
			const float groundZ = std::isfinite( in.platformGroundZM ) ? in.platformGroundZM : targetZ;
			const float dzGround = std::abs( groundZ - groundedAnchorZ_ );
			if ( dzGround > 1e-4f || trackingZ_ ) {
				groundedAnchorZ_ = groundZ;
				deadzoneCenterZ_ = groundedAnchorZ_ + cfg_.verticalFramingOffsetM;
				desiredFocusZ = deadzoneCenterZ_;
				vertOmega = cfg_.platformSnapOmega;
				trackingZ_ = false;
			}
		} else {
			const float baseZ = groundedAnchorZ_;
			const float halfH = std::max( cfg_.deadzoneHalfHeightM, 0.0f );
			const float upperLimit = baseZ + std::max( halfH, cfg_.airborneSoftZoneUpM );
			const float lowerLimit = baseZ - std::max( halfH, cfg_.airborneSoftZoneDownM );
			if ( targetZ > upperLimit ) {
				deadzoneCenterZ_ = ( targetZ - ( upperLimit - baseZ ) ) + cfg_.verticalFramingOffsetM;
				desiredFocusZ = deadzoneCenterZ_;
				trackingZ_ = true;
			} else if ( targetZ < lowerLimit ) {
				deadzoneCenterZ_ = ( targetZ + ( baseZ - lowerLimit ) ) + cfg_.verticalFramingOffsetM;
				desiredFocusZ = deadzoneCenterZ_;
				trackingZ_ = true;
			}
		}

		if ( std::abs( desiredFocusZ - focusZ_ ) > 1e-6f || std::abs( focusVelZ_ ) > 1e-6f ) {
			detail::stepCriticallyDampedSpring( focusZ_, focusVelZ_, desiredFocusZ, vertOmega, dt );
		}

		// Frustum-aware room-bounds clamping at gameplay depth plane.
		float finalX = focusX_;
		float finalZ = focusZ_;
		uint32_t flags = kCameraFlagNone;
		if ( in.hasRoomBounds && in.roomMaxXM > in.roomMinXM && in.roomMaxZM > in.roomMinZM ) {
			const float halfVisZ =
				cfg_.cameraDepthM * std::tan( 0.5f * cfg_.verticalFovDeg * kFrontierDegToRad );
			const float halfVisX = halfVisZ * aspect;

			const float roomW = in.roomMaxXM - in.roomMinXM;
			const float clampedX = ( roomW <= 2.0f * halfVisX )
									   ? ( 0.5f * ( in.roomMinXM + in.roomMaxXM ) )
									   : std::clamp( finalX, in.roomMinXM + halfVisX, in.roomMaxXM - halfVisX );
			const float roomH = in.roomMaxZM - in.roomMinZM;
			const float clampedZ = ( roomH <= 2.0f * halfVisZ )
									   ? ( 0.5f * ( in.roomMinZM + in.roomMaxZM ) )
									   : std::clamp( finalZ, in.roomMinZM + halfVisZ, in.roomMaxZM - halfVisZ );

			if ( std::abs( clampedX - finalX ) > 1e-5f || std::abs( clampedZ - finalZ ) > 1e-5f ) {
				flags |= kCameraFlagBoundsClamped;
			}
			finalX = clampedX;
			finalZ = clampedZ;
		}

		output_ = buildFrame( finalX, finalZ, aspect, flags );
		return output_;
	}

	[[nodiscard]] float deadzoneCenterX() const noexcept { return deadzoneCenterX_; }
	[[nodiscard]] float deadzoneCenterZ() const noexcept { return deadzoneCenterZ_; }
	[[nodiscard]] float lookAheadOffsetX() const noexcept { return lookAheadCurrentX_; }
	[[nodiscard]] bool isTrackingHorizontal() const noexcept { return trackingX_; }
	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	[[nodiscard]] CameraFrameOutput buildFrame( float xM, float zM, float aspect,
												uint32_t flags ) const noexcept {
		const simd_float3 targetM = simd_make_float3( xM, planeYM_, zM );
		const simd_float3 eyeM = simd_make_float3( xM, planeYM_ - cfg_.cameraDepthM, zM );
		return detail::buildCameraFrameLookAt( eyeM, targetM, cfg_.verticalFovDeg, optics_.sensorWidthMm,
											   optics_.defaultApertureFStop, cfg_.cameraDepthM, 0.0f,
											   optics_.nearPlaneM, optics_.farPlaneM, aspect,
											   kGenreCameraSideScroller25D, 0u, flags );
	}

	GenreCamerasAndFrontierCinematicsConfig::SideScroller25DConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	float deadzoneCenterX_ = 0.0f;
	float deadzoneCenterZ_ = 0.0f;
	float focusX_ = 0.0f;
	float focusZ_ = 0.0f;
	float focusVelX_ = 0.0f;
	float focusVelZ_ = 0.0f;
	float lookAheadCurrentX_ = 0.0f;
	float lookAheadVelX_ = 0.0f;
	float lookAheadTargetX_ = 0.0f;
	float lastAnchorTargetX_ = 0.0f;
	float latchedFacing_ = 0.0f;
	float groundedAnchorZ_ = 0.0f;
	float planeYM_ = 0.0f;
	bool trackingX_ = false;
	bool trackingZ_ = false;
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 2. Isometric / RTS Tactical Camera Rig
//    Edge/WASD pan, inertia glide, strictly monotonic altitude-coupled
//    pitch & FOV zoom curves, orbital yaw snap, terrain-height & map bounds clamp.
// ============================================================================
struct IsometricRtsInput {
	simd_float2 wasdPanInput = simd_make_float2( 0.0f, 0.0f ); // x = right, y = forward in [-1, 1]
	simd_float2 cursorUv = simd_make_float2( 0.5f, 0.5f );	   // [0, 1]^2 (u left->right, v bottom->top)
	bool enableEdgePan = false;
	float zoomDelta = 0.0f;		  // + zooms out (higher altitude), - zooms in
	int32_t yawSnapStepDelta = 0; // discrete orbital snap ticks
	float freeOrbitYawDeltaRad = 0.0f;
	bool hasMapBounds = false;
	float mapMinXM = -500.0f;
	float mapMaxXM = 500.0f;
	float mapMinYM = -500.0f;
	float mapMaxYM = 500.0f;
	float focusTerrainHeightM = 0.0f;
	float eyeTerrainHeightM = 0.0f;
	float aspectRatio = 1.7777778f;
};

class IsometricRtsRig {
public:
	IsometricRtsRig() = default;

	explicit IsometricRtsRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.isometricRts;
		optics_ = cfg.optics;
		zoom01_ = cfg_.defaultZoom01;
		targetZoom01_ = cfg_.defaultZoom01;
	}

	void reset( simd_float3 groundFocusM, float yawDeg, float zoom01, float aspectRatio = 0.0f ) noexcept {
		const float aspect = ( aspectRatio > 0.1f ) ? aspectRatio : optics_.defaultAspectRatio;
		focusXY_ = simd_make_float2( groundFocusM.x, groundFocusM.y );
		panVelXY_ = simd_make_float2( 0.0f, 0.0f );
		yawRad_ = detail::wrapAngleRad( yawDeg * kFrontierDegToRad );
		targetYawRad_ = yawRad_;
		yawVelRadps_ = 0.0f;
		zoom01_ = std::clamp( zoom01, 0.0f, 1.0f );
		targetZoom01_ = zoom01_;
		zoomVel_ = 0.0f;
		initialized_ = true;
		output_ = evaluatePose( groundFocusM.z, groundFocusM.z, aspect, kCameraFlagNone );
	}

	void snapYawStep( int32_t stepDelta ) noexcept {
		const float incRad = std::max( cfg_.yawSnapIncrementDeg, 1.0f ) * kFrontierDegToRad;
		const float snappedSteps = std::round( targetYawRad_ / incRad ) + static_cast<float>( stepDelta );
		targetYawRad_ = detail::wrapAngleRad( snappedSteps * incRad );
	}

	void setTargetZoom01( float zoom01 ) noexcept { targetZoom01_ = std::clamp( zoom01, 0.0f, 1.0f ); }
	void setTargetYawDeg( float yawDeg ) noexcept {
		targetYawRad_ = detail::wrapAngleRad( yawDeg * kFrontierDegToRad );
	}

	[[nodiscard]] float altitudeForZoom( float z01 ) const noexcept {
		const float u = std::clamp( z01, 0.0f, 1.0f );
		return cfg_.minAltitudeM + ( cfg_.maxAltitudeM - cfg_.minAltitudeM ) * u;
	}

	// Strictly monotonic steeper downward pitch as z01 increases from 0 -> 1.
	[[nodiscard]] float pitchDegForZoom( float z01 ) const noexcept {
		const float u = std::clamp( z01, 0.0f, 1.0f );
		const float shaped = 0.7f * u + 0.3f * u * u;
		return cfg_.closePitchDeg + ( cfg_.farPitchDeg - cfg_.closePitchDeg ) * shaped;
	}

	[[nodiscard]] float fovDegForZoom( float z01 ) const noexcept {
		const float u = std::clamp( z01, 0.0f, 1.0f );
		return cfg_.closeFovDeg + ( cfg_.farFovDeg - cfg_.closeFovDeg ) * u;
	}

	template <class TerrainFn>
	[[nodiscard]] const CameraFrameOutput& step( const IsometricRtsInput& in, float dtSec,
												 TerrainFn&& terrainHeightAt ) noexcept {
		if ( !initialized_ ) {
			reset( simd_make_float3( 0.0f, 0.0f, in.focusTerrainHeightM ), 45.0f, cfg_.defaultZoom01,
				   in.aspectRatio );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;

		if ( in.yawSnapStepDelta != 0 ) {
			snapYawStep( in.yawSnapStepDelta );
		}
		if ( std::isfinite( in.freeOrbitYawDeltaRad ) && std::abs( in.freeOrbitYawDeltaRad ) > 0.0f ) {
			targetYawRad_ = detail::wrapAngleRad( targetYawRad_ + in.freeOrbitYawDeltaRad );
		}
		if ( std::isfinite( in.zoomDelta ) && std::abs( in.zoomDelta ) > 0.0f ) {
			targetZoom01_ = std::clamp( targetZoom01_ + in.zoomDelta, 0.0f, 1.0f );
		}

		detail::stepCriticallyDampedAngleRad( yawRad_, yawVelRadps_, targetYawRad_, cfg_.yawOrbitOmega, dt );
		detail::stepCriticallyDampedSpring( zoom01_, zoomVel_, targetZoom01_, cfg_.zoomOmega, dt );
		zoom01_ = std::clamp( zoom01_, 0.0f, 1.0f );

		// Combine WASD and optional screen-edge scroll in camera ground-plane basis.
		simd_float2 localInput = simd_make_float2(
			std::isfinite( in.wasdPanInput.x ) ? std::clamp( in.wasdPanInput.x, -1.0f, 1.0f ) : 0.0f,
			std::isfinite( in.wasdPanInput.y ) ? std::clamp( in.wasdPanInput.y, -1.0f, 1.0f ) : 0.0f );
		if ( in.enableEdgePan && cfg_.edgePanMarginUv > 1e-5f ) {
			const float m = cfg_.edgePanMarginUv;
			const float u = std::clamp( in.cursorUv.x, 0.0f, 1.0f );
			const float v = std::clamp( in.cursorUv.y, 0.0f, 1.0f );
			if ( u < m ) {
				localInput.x -= ( m - u ) / m;
			} else if ( u > 1.0f - m ) {
				localInput.x += ( u - ( 1.0f - m ) ) / m;
			}
			if ( v < m ) {
				localInput.y -= ( m - v ) / m;
			} else if ( v > 1.0f - m ) {
				localInput.y += ( v - ( 1.0f - m ) ) / m;
			}
		}
		const float inLen = std::sqrt( localInput.x * localInput.x + localInput.y * localInput.y );
		if ( inLen > 1.0f ) {
			localInput = localInput / inLen;
		}

		const simd_float2 groundFwd = simd_make_float2( std::cos( yawRad_ ), std::sin( yawRad_ ) );
		const simd_float2 groundRight = simd_make_float2( std::sin( yawRad_ ), -std::cos( yawRad_ ) );
		const simd_float2 accelXY =
			( groundRight * localInput.x + groundFwd * localInput.y ) * cfg_.panAccelMps2;

		// Inertia glide with analytical exponential drag.
		panVelXY_ = panVelXY_ + accelXY * dt;
		const float dragFactor = std::exp( -cfg_.panDragPerSec * dt );
		panVelXY_ = panVelXY_ * dragFactor;
		const float speed = std::sqrt( panVelXY_.x * panVelXY_.x + panVelXY_.y * panVelXY_.y );
		const float zoomSpeedScale = 0.65f + 0.85f * zoom01_;
		const float maxSpeed = cfg_.panMaxSpeedMps * zoomSpeedScale;
		if ( speed > maxSpeed && speed > 1e-6f ) {
			panVelXY_ = panVelXY_ * ( maxSpeed / speed );
		}
		focusXY_ = focusXY_ + panVelXY_ * dt;

		uint32_t flags = kCameraFlagNone;
		if ( in.hasMapBounds && in.mapMaxXM > in.mapMinXM && in.mapMaxYM > in.mapMinYM ) {
			const float cx = std::clamp( focusXY_.x, in.mapMinXM, in.mapMaxXM );
			const float cy = std::clamp( focusXY_.y, in.mapMinYM, in.mapMaxYM );
			if ( cx != focusXY_.x ) {
				panVelXY_.x = 0.0f;
				flags |= kCameraFlagBoundsClamped;
			}
			if ( cy != focusXY_.y ) {
				panVelXY_.y = 0.0f;
				flags |= kCameraFlagBoundsClamped;
			}
			focusXY_ = simd_make_float2( cx, cy );
		}

		const float focusGroundZ = terrainHeightAt( focusXY_.x, focusXY_.y );
		const simd_float3 eyeNominal = computeNominalEye( focusGroundZ );
		const float eyeGroundZ = terrainHeightAt( eyeNominal.x, eyeNominal.y );
		output_ = evaluatePose( focusGroundZ, eyeGroundZ, aspect, flags );
		return output_;
	}

	[[nodiscard]] const CameraFrameOutput& step( const IsometricRtsInput& in, float dtSec ) noexcept {
		return step( in, dtSec, [&]( float x, float y ) noexcept -> float {
			const float dx = x - focusXY_.x;
			const float dy = y - focusXY_.y;
			return ( dx * dx + dy * dy < 1e-4f ) ? in.focusTerrainHeightM : in.eyeTerrainHeightM;
		} );
	}

	[[nodiscard]] float currentZoom01() const noexcept { return zoom01_; }
	[[nodiscard]] float currentYawDeg() const noexcept { return yawRad_ * kFrontierRadToDeg; }
	[[nodiscard]] float currentPitchDeg() const noexcept { return pitchDegForZoom( zoom01_ ); }
	[[nodiscard]] simd_float2 currentFocusXY() const noexcept { return focusXY_; }
	[[nodiscard]] simd_float2 currentPanVelocityXY() const noexcept { return panVelXY_; }
	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	[[nodiscard]] simd_float3 computeNominalEye( float focusGroundZ ) const noexcept {
		const float alt = altitudeForZoom( zoom01_ );
		const float pitchRad = pitchDegForZoom( zoom01_ ) * kFrontierDegToRad;
		const simd_float3 fwd = detail::forwardFromYawPitchRad( yawRad_, pitchRad );
		const float downZ = std::max( -fwd.z, 0.1f );
		const float dist = alt / downZ;
		const simd_float3 focusM = simd_make_float3( focusXY_.x, focusXY_.y, focusGroundZ );
		return focusM - fwd * dist;
	}

	[[nodiscard]] CameraFrameOutput evaluatePose( float focusGroundZ, float eyeGroundZ, float aspect,
												  uint32_t flags ) const noexcept {
		const simd_float3 focusM = simd_make_float3( focusXY_.x, focusXY_.y, focusGroundZ );
		simd_float3 eyeM = computeNominalEye( focusGroundZ );
		const float minEyeZ = std::max( focusGroundZ, eyeGroundZ ) + cfg_.minTerrainClearanceM;
		if ( eyeM.z < minEyeZ ) {
			eyeM.z = minEyeZ;
			flags |= kCameraFlagTerrainClamped;
		}
		const float focusDistM = std::max( simd_length( focusM - eyeM ), 0.25f );
		return detail::buildCameraFrameLookAt( eyeM, focusM, fovDegForZoom( zoom01_ ), optics_.sensorWidthMm,
											   optics_.defaultApertureFStop, focusDistM, 0.0f,
											   optics_.nearPlaneM, optics_.farPlaneM, aspect,
											   kGenreCameraIsometricRts, 0u, flags );
	}

	GenreCamerasAndFrontierCinematicsConfig::IsometricRtsConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	simd_float2 focusXY_ = simd_make_float2( 0.0f, 0.0f );
	simd_float2 panVelXY_ = simd_make_float2( 0.0f, 0.0f );
	float yawRad_ = 0.0f;
	float targetYawRad_ = 0.0f;
	float yawVelRadps_ = 0.0f;
	float zoom01_ = 0.35f;
	float targetZoom01_ = 0.35f;
	float zoomVel_ = 0.0f;
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 3. Top-Down Twin-Stick Camera Rig
//    Asymmetric cursor/aim-vector lead + multi-target bounding-box auto-zoom.
// ============================================================================
struct TwinStickTarget {
	simd_float3 positionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float radiusM = 0.5f;
	float weight = 1.0f;
};

struct TopDownTwinStickInput {
	simd_float3 playerPositionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float2 aimVectorWorldXY = simd_make_float2( 0.0f, 0.0f ); // cursor offset from player in metres
	float yawRad = 0.0f;
	float aspectRatio = 1.7777778f;
};

class TopDownTwinStickRig {
public:
	TopDownTwinStickRig() = default;

	explicit TopDownTwinStickRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.twinStick;
		optics_ = cfg.optics;
		maxTargets_ = cfg.limits.maxTwinStickTargets;
		altitudeM_ = cfg_.minAltitudeM;
	}

	void reset( simd_float3 playerPosM, float aspectRatio = 0.0f ) noexcept {
		const float aspect = ( aspectRatio > 0.1f ) ? aspectRatio : optics_.defaultAspectRatio;
		focusM_ = playerPosM;
		focusVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		altitudeM_ = cfg_.minAltitudeM;
		altitudeVel_ = 0.0f;
		lastAimLeadXY_ = simd_make_float2( 0.0f, 0.0f );
		initialized_ = true;
		output_ = buildFrame( 0.0f, aspect );
	}

	[[nodiscard]] const CameraFrameOutput&
	step( const TopDownTwinStickInput& in, std::span<const TwinStickTarget> targets, float dtSec ) noexcept {
		if ( !initialized_ ) {
			reset( in.playerPositionM, in.aspectRatio );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;
		const simd_float3 playerPos = detail::isFinite3( in.playerPositionM ) ? in.playerPositionM : focusM_;

		// Asymmetric cursor/aim-vector lead biased along the active aim axis.
		simd_float2 rawAim =
			simd_make_float2( std::isfinite( in.aimVectorWorldXY.x ) ? in.aimVectorWorldXY.x : 0.0f,
							  std::isfinite( in.aimVectorWorldXY.y ) ? in.aimVectorWorldXY.y : 0.0f );
		const float rawAimLen = std::sqrt( rawAim.x * rawAim.x + rawAim.y * rawAim.y );
		simd_float2 aimLead = simd_make_float2( 0.0f, 0.0f );
		if ( rawAimLen > 1e-4f ) {
			const simd_float2 aimDir = rawAim / rawAimLen;
			const float leadMag =
				std::min( rawAimLen * cfg_.aimLeadFraction * cfg_.aimAsymmetricForwardBias, cfg_.maxAimLeadM );
			aimLead = aimDir * leadMag;
		}
		lastAimLeadXY_ = aimLead;

		// Multi-target weighted centroid & bounding box auto-zoom.
		const size_t targetCount = std::min( targets.size(), static_cast<size_t>( maxTargets_ ) );
		simd_float3 weightedSum = playerPos;
		float totalWeight = 1.0f;
		float minX = playerPos.x;
		float maxX = playerPos.x;
		float minY = playerPos.y;
		float maxY = playerPos.y;

		const simd_float2 leadPointXY = simd_make_float2( playerPos.x + aimLead.x, playerPos.y + aimLead.y );
		minX = std::min( minX, leadPointXY.x );
		maxX = std::max( maxX, leadPointXY.x );
		minY = std::min( minY, leadPointXY.y );
		maxY = std::max( maxY, leadPointXY.y );

		for ( size_t i = 0u; i < targetCount; ++i ) {
			const TwinStickTarget& t = targets[i];
			if ( !detail::isFinite3( t.positionM ) || !std::isfinite( t.weight ) || t.weight <= 0.0f ||
				 !std::isfinite( t.radiusM ) ) {
				continue;
			}
			const float r = std::max( t.radiusM, 0.0f );
			weightedSum = weightedSum + t.positionM * t.weight;
			totalWeight += t.weight;
			minX = std::min( minX, t.positionM.x - r );
			maxX = std::max( maxX, t.positionM.x + r );
			minY = std::min( minY, t.positionM.y - r );
			maxY = std::max( maxY, t.positionM.y + r );
		}

		const simd_float3 groupCentroid = weightedSum / std::max( totalWeight, 1e-4f );
		const simd_float3 targetFocus = simd_make_float3(
			0.5f * ( groupCentroid.x + 0.5f * ( minX + maxX ) ) + aimLead.x * 0.5f,
			0.5f * ( groupCentroid.y + 0.5f * ( minY + maxY ) ) + aimLead.y * 0.5f, playerPos.z );

		const float halfSpanX = 0.5f * ( maxX - minX ) * ( 1.0f + cfg_.framingPaddingFraction );
		const float halfSpanY = 0.5f * ( maxY - minY ) * ( 1.0f + cfg_.framingPaddingFraction );
		const float halfVRad = 0.5f * cfg_.verticalFovDeg * kFrontierDegToRad;
		const float tanV = std::max( std::tan( halfVRad ), 0.05f );
		const float tanH = tanV * aspect;
		const float sinPitch = std::max( std::abs( std::sin( cfg_.pitchDeg * kFrontierDegToRad ) ), 0.2f );

		const float neededAltForX = ( halfSpanX / tanH ) * sinPitch;
		const float neededAltForY = ( halfSpanY / tanV ) * sinPitch;
		const float desiredAlt =
			std::clamp( std::max( neededAltForX, neededAltForY ), cfg_.minAltitudeM, cfg_.maxAltitudeM );

		detail::stepCriticallyDampedSpring3( focusM_, focusVelMps_, targetFocus, cfg_.positionOmega, dt );
		detail::stepCriticallyDampedSpring( altitudeM_, altitudeVel_, desiredAlt, cfg_.zoomOmega, dt );
		altitudeM_ = std::clamp( altitudeM_, cfg_.minAltitudeM, cfg_.maxAltitudeM );

		output_ = buildFrame( std::isfinite( in.yawRad ) ? in.yawRad : 0.0f, aspect );
		return output_;
	}

	[[nodiscard]] float currentAltitudeM() const noexcept { return altitudeM_; }
	[[nodiscard]] simd_float2 currentAimLeadXY() const noexcept { return lastAimLeadXY_; }
	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	[[nodiscard]] CameraFrameOutput buildFrame( float yawRad, float aspect ) const noexcept {
		const float pitchRad = cfg_.pitchDeg * kFrontierDegToRad;
		const simd_float3 fwd = detail::forwardFromYawPitchRad( yawRad, pitchRad );
		const float dist = altitudeM_ / std::max( -fwd.z, 0.1f );
		const simd_float3 eyeM = focusM_ - fwd * dist;
		return detail::buildCameraFrameLookAt(
			eyeM, focusM_, cfg_.verticalFovDeg, optics_.sensorWidthMm, optics_.defaultApertureFStop, dist, 0.0f,
			optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraTopDownTwinStick, 0u, kCameraFlagNone );
	}

	GenreCamerasAndFrontierCinematicsConfig::TopDownTwinStickConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	uint32_t maxTargets_ = 64u;
	simd_float3 focusM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 focusVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float altitudeM_ = 12.0f;
	float altitudeVel_ = 0.0f;
	simd_float2 lastAimLeadXY_ = simd_make_float2( 0.0f, 0.0f );
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 4. Dynamic Split-Screen & Voronoi / Merge Multi-Player Viewport Solver
//    Smoothly merges 2..4 player viewports into one shared frame when close
//    and splits along exact Voronoi bisectors / separation axis when apart.
//    Zero steady-state heap allocations (fixed stack polygon clipper).
// ============================================================================
struct DynamicSplitScreenInput {
	std::array<simd_float3, kMaxSplitScreenPlayers> playerPositionsM{};
	uint32_t playerCount = 2u;
	float cameraYawRad = 0.0f;
	float aspectRatio = 1.7777778f;
};

class DynamicSplitScreenSolver {
public:
	DynamicSplitScreenSolver() = default;

	explicit DynamicSplitScreenSolver( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.splitScreen;
		optics_ = cfg.optics;
	}

	void reset( const DynamicSplitScreenInput& in ) noexcept {
		const uint32_t n = std::clamp( in.playerCount, 1u, kMaxSplitScreenPlayers );
		const float maxSep = computeMaxPairwiseSeparation( in.playerPositionsM, n );
		splitFactor_ = targetSplitFactorForSep( maxSep, n );
		splitFactorVel_ = 0.0f;
		initialized_ = true;
		(void)step( in, 0.0f );
	}

	[[nodiscard]] const SplitScreenUniforms& step( const DynamicSplitScreenInput& in, float dtSec ) noexcept {
		if ( !initialized_ ) {
			reset( in );
		}
		const uint32_t n = std::clamp( in.playerCount, 1u, kMaxSplitScreenPlayers );
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;
		const float yawRad = std::isfinite( in.cameraYawRad ) ? in.cameraYawRad : 0.0f;
		const float pitchRad = cfg_.sharedCameraPitchDeg * kFrontierDegToRad;

		std::array<simd_float3, kMaxSplitScreenPlayers> safePos{};
		simd_float3 centroid = simd_make_float3( 0.0f, 0.0f, 0.0f );
		for ( uint32_t i = 0u; i < n; ++i ) {
			safePos[i] = detail::isFinite3( in.playerPositionsM[i] ) ? in.playerPositionsM[i]
																	 : simd_make_float3( 0.0f, 0.0f, 0.0f );
			centroid = centroid + safePos[i];
		}
		centroid = centroid / static_cast<float>( n );

		const float maxSep = computeMaxPairwiseSeparation( safePos, n );
		const float targetSplit = targetSplitFactorForSep( maxSep, n );
		if ( dt > 0.0f ) {
			detail::stepCriticallyDampedSpring( splitFactor_, splitFactorVel_, targetSplit, cfg_.blendOmega,
												dt );
		} else {
			splitFactor_ = targetSplit;
			splitFactorVel_ = 0.0f;
		}
		splitFactor_ = std::clamp( splitFactor_, 0.0f, 1.0f );

		const simd_float3 camFwd = detail::forwardFromYawPitchRad( yawRad, pitchRad );
		const simd_float3 camRight = detail::safeNormalize3(
			simd_cross( camFwd, simd_make_float3( 0.0f, 0.0f, 1.0f ) ), simd_make_float3( 0.0f, -1.0f, 0.0f ) );
		const simd_float3 camUp =
			detail::safeNormalize3( simd_cross( camRight, camFwd ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );

		const float halfVRad = 0.5f * cfg_.sharedCameraFovDeg * kFrontierDegToRad;
		const float tanV = std::max( std::tan( halfVRad ), 0.05f );
		const float tanH = tanV * aspect;

		float maxScreenSpanX = 0.0f;
		float maxScreenSpanY = 0.0f;
		std::array<simd_float2, kMaxSplitScreenPlayers> projOffsets{};
		float maxProjRadius = 0.0f;

		for ( uint32_t i = 0u; i < n; ++i ) {
			const simd_float3 rel = safePos[i] - centroid;
			const float sx = simd_dot( rel, camRight );
			const float sy = simd_dot( rel, camUp );
			maxScreenSpanX = std::max( maxScreenSpanX, std::abs( sx ) );
			maxScreenSpanY = std::max( maxScreenSpanY, std::abs( sy ) );
			projOffsets[i] = simd_make_float2( sx, sy );
			maxProjRadius = std::max( maxProjRadius, std::sqrt( sx * sx + sy * sy ) );
		}

		const float pad = 1.0f + cfg_.framingPaddingFraction;
		const float sharedDist =
			std::clamp( std::max( ( maxScreenSpanX * pad ) / tanH, ( maxScreenSpanY * pad ) / tanV ),
						cfg_.sharedMinDistanceM, cfg_.sharedMaxDistanceM );
		const simd_float3 sharedEye = centroid - camFwd * sharedDist;
		const CameraFrameOutput sharedCam = detail::buildCameraFrameLookAt(
			sharedEye, centroid, cfg_.sharedCameraFovDeg, optics_.sensorWidthMm, optics_.defaultApertureFStop,
			sharedDist, 0.0f, optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraDynamicSplitScreen, 0u,
			kCameraFlagNone );

		// Zero-initialize output block cleanly.
		uniforms_ = SplitScreenUniforms{};
		uniforms_.activePlayerCount = n;
		uniforms_.splitFactor01 = splitFactor_;
		uniforms_.dividerWidthPx = cfg_.dividerWidthPx * splitFactor_;
		uniforms_.dividerColorRgba = simd_make_float4( 0.05f, 0.05f, 0.06f, splitFactor_ );

		const bool isMerged = ( n == 1u ) || ( splitFactor_ < 1e-3f );
		if ( isMerged ) {
			uniforms_.layoutMode = kSplitLayoutSingleMerged;
			uniforms_.primarySplitAxisAndCenter = simd_make_float4( 1.0f, 0.0f, 0.5f, 0.5f );
			for ( uint32_t i = 0u; i < n; ++i ) {
				SplitScreenViewportSlice& sl = uniforms_.slices[i];
				sl.camera = sharedCam;
				sl.viewportRectUv = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
				sl.seedAndWeight = simd_make_float4( 0.5f, 0.5f, 1.0f, ( i == 0u ) ? 1.0f : 0.0f );
				for ( uint32_t p = 0u; p < kMaxVoronoiHalfPlanesPerPlayer; ++p ) {
					sl.voronoiPlanes[p] = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
				}
			}
			return uniforms_;
		}

		uniforms_.layoutMode = ( n == 2u ) ? kSplitLayoutVoronoi2P
										   : ( ( n == 3u ) ? kSplitLayoutVoronoi3P : kSplitLayoutVoronoi4P );

		// Place normalized Voronoi seeds on screen in [0.15, 0.85]^2 along player separation vectors.
		std::array<simd_float2, kMaxSplitScreenPlayers> seeds{};
		for ( uint32_t i = 0u; i < n; ++i ) {
			simd_float2 dir = simd_make_float2( 0.0f, 0.0f );
			if ( maxProjRadius > 1e-4f ) {
				dir = projOffsets[i] / maxProjRadius;
			} else {
				const float ang = ( kFrontierTwoPi * static_cast<float>( i ) ) / static_cast<float>( n );
				dir = simd_make_float2( std::cos( ang ), std::sin( ang ) );
			}
			seeds[i] = simd_make_float2( std::clamp( 0.5f + 0.25f * dir.x, 0.15f, 0.85f ),
										 std::clamp( 0.5f + 0.25f * dir.y, 0.15f, 0.85f ) );
		}
		// Guarantee pairwise distinct seeds even if two players coincide while a third is far away.
		for ( uint32_t i = 0u; i < n; ++i ) {
			for ( uint32_t j = i + 1u; j < n; ++j ) {
				const simd_float2 diff = seeds[j] - seeds[i];
				if ( diff.x * diff.x + diff.y * diff.y < 1e-6f ) {
					const float ang = kFrontierTwoPi * static_cast<float>( j ) / static_cast<float>( n );
					seeds[j] =
						simd_make_float2( std::clamp( seeds[j].x + 0.02f * std::cos( ang ), 0.1f, 0.9f ),
										  std::clamp( seeds[j].y + 0.02f * std::sin( ang ), 0.1f, 0.9f ) );
				}
			}
		}

		const simd_float2 primaryAxis =
			detail::safeNormalize2( seeds[1] - seeds[0], simd_make_float2( 1.0f, 0.0f ) );
		uniforms_.primarySplitAxisAndCenter = simd_make_float4( primaryAxis.x, primaryAxis.y, 0.5f, 0.5f );

		const float mergeWeight = 1.0f - splitFactor_;
		for ( uint32_t i = 0u; i < n; ++i ) {
			SplitScreenViewportSlice& sl = uniforms_.slices[i];

			// Individual player camera smoothly blended from shared camera via splitFactor_.
			const simd_float3 indivTarget = safePos[i];
			const simd_float3 indivEye = indivTarget - camFwd * cfg_.individualCameraDistanceM;
			const CameraFrameOutput indivCam = detail::buildCameraFrameLookAt(
				indivEye, indivTarget, cfg_.sharedCameraFovDeg, optics_.sensorWidthMm,
				optics_.defaultApertureFStop, cfg_.individualCameraDistanceM, 0.0f, optics_.nearPlaneM,
				optics_.farPlaneM, aspect, kGenreCameraDynamicSplitScreen, i, kCameraFlagNone );
			sl.camera = detail::blendCameraFrames( sharedCam, indivCam, splitFactor_,
												   kGenreCameraDynamicSplitScreen, i, kCameraFlagNone );
			sl.seedAndWeight = simd_make_float4( seeds[i].x, seeds[i].y, mergeWeight, 1.0f );

			// Build exact Voronoi half-planes against all other active players and clip [0,1]^2.
			std::array<simd_float2, 12> polyA = {
				simd_make_float2( 0.0f, 0.0f ),
				simd_make_float2( 1.0f, 0.0f ),
				simd_make_float2( 1.0f, 1.0f ),
				simd_make_float2( 0.0f, 1.0f ),
			};
			std::array<simd_float2, 12> polyB{};
			uint32_t vertCount = 4u;

			uint32_t planeIdx = 0u;
			for ( uint32_t j = 0u; j < n; ++j ) {
				if ( j == i ) {
					continue;
				}
				const simd_float2 normal =
					detail::safeNormalize2( seeds[j] - seeds[i], simd_make_float2( 1.0f, 0.0f ) );
				const simd_float2 mid = ( seeds[i] + seeds[j] ) * 0.5f;
				const float d = normal.x * mid.x + normal.y * mid.y;
				if ( planeIdx < kMaxVoronoiHalfPlanesPerPlayer ) {
					sl.voronoiPlanes[planeIdx] = simd_make_float4( normal.x, normal.y, d, 1.0f );
					++planeIdx;
				}
				vertCount = clipPolygonHalfPlane( polyA, vertCount, normal, d, polyB );
				polyA = polyB;
			}
			while ( planeIdx < kMaxVoronoiHalfPlanesPerPlayer ) {
				sl.voronoiPlanes[planeIdx] = simd_make_float4( 0.0f, 0.0f, 1.0f, 0.0f );
				++planeIdx;
			}

			if ( vertCount > 0u ) {
				float minU = 1.0f, minV = 1.0f, maxU = 0.0f, maxV = 0.0f;
				for ( uint32_t v = 0u; v < vertCount; ++v ) {
					minU = std::min( minU, polyA[v].x );
					minV = std::min( minV, polyA[v].y );
					maxU = std::max( maxU, polyA[v].x );
					maxV = std::max( maxV, polyA[v].y );
				}
				sl.viewportRectUv =
					simd_make_float4( std::clamp( minU, 0.0f, 1.0f ), std::clamp( minV, 0.0f, 1.0f ),
									  std::clamp( maxU, 0.0f, 1.0f ), std::clamp( maxV, 0.0f, 1.0f ) );
			} else {
				sl.viewportRectUv = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
			}
		}

		return uniforms_;
	}

	// Returns owning player index [0..activePlayerCount-1] for normalized viewport UV in [0,1]^2.
	[[nodiscard]] uint32_t classifyScreenUvOwner( simd_float2 uv ) const noexcept {
		if ( uniforms_.layoutMode == kSplitLayoutSingleMerged || uniforms_.activePlayerCount <= 1u ) {
			return 0u;
		}
		for ( uint32_t i = 0u; i < uniforms_.activePlayerCount; ++i ) {
			const SplitScreenViewportSlice& sl = uniforms_.slices[i];
			bool inside = true;
			for ( uint32_t p = 0u; p < kMaxVoronoiHalfPlanesPerPlayer; ++p ) {
				const simd_float4 pl = sl.voronoiPlanes[p];
				if ( pl.w > 0.5f ) {
					if ( pl.x * uv.x + pl.y * uv.y > pl.z + 1e-5f ) {
						inside = false;
						break;
					}
				}
			}
			if ( inside ) {
				return i;
			}
		}
		return 0u;
	}

	[[nodiscard]] const SplitScreenUniforms& currentUniforms() const noexcept { return uniforms_; }
	[[nodiscard]] float currentSplitFactor01() const noexcept { return splitFactor_; }

private:
	[[nodiscard]] static float
	computeMaxPairwiseSeparation( const std::array<simd_float3, kMaxSplitScreenPlayers>& pos,
								  uint32_t n ) noexcept {
		float maxSep = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			for ( uint32_t j = i + 1u; j < n; ++j ) {
				const simd_float3 d = pos[j] - pos[i];
				const float sep = std::sqrt( d.x * d.x + d.y * d.y + d.z * d.z );
				if ( std::isfinite( sep ) ) {
					maxSep = std::max( maxSep, sep );
				}
			}
		}
		return maxSep;
	}

	[[nodiscard]] float targetSplitFactorForSep( float maxSep, uint32_t n ) const noexcept {
		if ( n <= 1u || maxSep <= cfg_.mergeDistanceM ) {
			return 0.0f;
		}
		if ( maxSep >= cfg_.splitDistanceM ) {
			return 1.0f;
		}
		const float span = std::max( cfg_.splitDistanceM - cfg_.mergeDistanceM, 1e-3f );
		return detail::smoothstepCubic( ( maxSep - cfg_.mergeDistanceM ) / span );
	}

	// Sutherland-Hodgman clip against half-plane dot(p, n) <= d in fixed stack array (0 allocs).
	[[nodiscard]] static uint32_t clipPolygonHalfPlane( const std::array<simd_float2, 12>& inPoly,
														uint32_t inCount, simd_float2 n, float d,
														std::array<simd_float2, 12>& outPoly ) noexcept {
		if ( inCount == 0u ) {
			return 0u;
		}
		uint32_t outCount = 0u;
		auto pushVert = [&]( simd_float2 v ) noexcept {
			if ( outCount < outPoly.size() ) {
				outPoly[outCount++] = v;
			}
		};
		for ( uint32_t i = 0u; i < inCount; ++i ) {
			const simd_float2 a = inPoly[i];
			const simd_float2 b = inPoly[( i + 1u ) % inCount];
			const float da = n.x * a.x + n.y * a.y - d;
			const float db = n.x * b.x + n.y * b.y - d;
			const bool inA = ( da <= 1e-6f );
			const bool inB = ( db <= 1e-6f );
			if ( inA && inB ) {
				pushVert( b );
			} else if ( inA && !inB ) {
				const float denom = da - db;
				const float t = ( std::abs( denom ) > 1e-7f ) ? std::clamp( da / denom, 0.0f, 1.0f ) : 0.0f;
				pushVert( a + ( b - a ) * t );
			} else if ( !inA && inB ) {
				const float denom = da - db;
				const float t = ( std::abs( denom ) > 1e-7f ) ? std::clamp( da / denom, 0.0f, 1.0f ) : 0.0f;
				pushVert( a + ( b - a ) * t );
				pushVert( b );
			}
		}
		return outCount;
	}

	GenreCamerasAndFrontierCinematicsConfig::DynamicSplitScreenConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	float splitFactor_ = 0.0f;
	float splitFactorVel_ = 0.0f;
	bool initialized_ = false;
	SplitScreenUniforms uniforms_{};
};

// ============================================================================
// 5. Vehicle Chase / Cockpit / Hood / Drift-Lag Camera Rig
//    Speed-dependent monotonic FOV widening, lateral slip-angle look-into-turn
//    lag, and G-force damped cockpit head-bob & counter-lean.
// ============================================================================
struct VehicleCameraInput {
	simd_float3 chassisPositionM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_quatf chassisRotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ); // local +X fwd, +Y left, +Z up
	simd_float3 linearVelocityMps = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 linearAccelMps2 = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float boostFovBonusDeg = 0.0f;
	float aspectRatio = 1.7777778f;
};

class VehicleCameraRig {
public:
	VehicleCameraRig() = default;

	explicit VehicleCameraRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.vehicle;
		optics_ = cfg.optics;
		currentFovDeg_ = cfg_.baseFovDeg;
	}

	void setMount( VehicleCameraMount mount ) noexcept { mount_ = mount; }
	[[nodiscard]] VehicleCameraMount mount() const noexcept { return mount_; }

	// Strictly monotonic speed-to-FOV target curve.
	[[nodiscard]] float targetFovDegForSpeed( float speedMps, float boostBonusDeg = 0.0f ) const noexcept {
		const float safeSpeed = std::max( std::isfinite( speedMps ) ? speedMps : 0.0f, 0.0f );
		const float u = std::clamp( safeSpeed / std::max( cfg_.fovMaxSpeedMps, 1.0f ), 0.0f, 1.0f );
		const float shaped = std::pow( u, cfg_.fovResponseExponent );
		const float bonus = std::clamp( std::isfinite( boostBonusDeg ) ? boostBonusDeg : 0.0f, 0.0f, 25.0f );
		return std::clamp( cfg_.baseFovDeg + cfg_.maxSpeedFovBoostDeg * shaped + bonus, 20.0f, 145.0f );
	}

	void reset( const VehicleCameraInput& in ) noexcept {
		const simd_quatf q = detail::safeNormalizeQuat( in.chassisRotation );
		const simd_float3 fwd = detail::safeNormalize3( simd_act( q, simd_make_float3( 1.0f, 0.0f, 0.0f ) ),
														simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		chaseYawRad_ = std::atan2( fwd.y, fwd.x );
		chaseYawVel_ = 0.0f;
		chaseEyePosM_ =
			in.chassisPositionM - fwd * cfg_.chaseDistanceM + simd_make_float3( 0.0f, 0.0f, cfg_.chaseHeightM );
		chaseEyeVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		cockpitHeadOffsetLocalM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		cockpitHeadVelLocalMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		cockpitRollRad_ = 0.0f;
		cockpitRollVel_ = 0.0f;
		const float spd = simd_length( in.linearVelocityMps );
		currentFovDeg_ = targetFovDegForSpeed( spd, in.boostFovBonusDeg );
		fovVelDegps_ = 0.0f;
		lastSlipAngleRad_ = 0.0f;
		initialized_ = true;
		(void)step( in, 0.0f );
	}

	[[nodiscard]] const CameraFrameOutput& step( const VehicleCameraInput& in, float dtSec ) noexcept {
		if ( !initialized_ ) {
			reset( in );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;
		const simd_float3 pos = detail::isFinite3( in.chassisPositionM ) ? in.chassisPositionM
																		 : simd_make_float3( 0.0f, 0.0f, 0.0f );
		const simd_quatf rot = detail::safeNormalizeQuat( in.chassisRotation );
		const simd_float3 vel = detail::isFinite3( in.linearVelocityMps )
									? in.linearVelocityMps
									: simd_make_float3( 0.0f, 0.0f, 0.0f );
		const simd_float3 acc =
			detail::isFinite3( in.linearAccelMps2 ) ? in.linearAccelMps2 : simd_make_float3( 0.0f, 0.0f, 0.0f );

		const simd_float3 chassisFwd = detail::safeNormalize3(
			simd_act( rot, simd_make_float3( 1.0f, 0.0f, 0.0f ) ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 chassisLeft = detail::safeNormalize3(
			simd_act( rot, simd_make_float3( 0.0f, 1.0f, 0.0f ) ), simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		const simd_float3 chassisUp = detail::safeNormalize3(
			simd_act( rot, simd_make_float3( 0.0f, 0.0f, 1.0f ) ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );

		// Speed-dependent FOV widening.
		const float speedMps = simd_length( vel );
		const float targetFov = targetFovDegForSpeed( speedMps, in.boostFovBonusDeg );
		if ( dt > 0.0f ) {
			detail::stepCriticallyDampedSpring( currentFovDeg_, fovVelDegps_, targetFov, cfg_.fovOmega, dt );
		} else {
			currentFovDeg_ = targetFov;
			fovVelDegps_ = 0.0f;
		}
		currentFovDeg_ = std::clamp( currentFovDeg_, 20.0f, 145.0f );

		// Compute lateral slip angle beta = atan2(v_left, max(v_fwd, 1 m/s)) clamped to maxSlipAngleDeg.
		const float vFwd = simd_dot( vel, chassisFwd );
		const float vLeft = simd_dot( vel, chassisLeft );
		const float maxSlipRad = cfg_.maxSlipAngleDeg * kFrontierDegToRad;
		const float rawSlipRad =
			( speedMps > 1.0f ) ? std::atan2( vLeft, std::max( std::abs( vFwd ), 1.0f ) ) : 0.0f;
		lastSlipAngleRad_ = std::clamp( rawSlipRad, -maxSlipRad, maxSlipRad );

		// Compute local G-forces (in units of standard gravity).
		const float invG = 1.0f / kFrontierGravityMps2;
		const float gLong = simd_dot( acc, chassisFwd ) * invG;
		const float gLat = simd_dot( acc, chassisLeft ) * invG;
		const float gVert = simd_dot( acc, chassisUp ) * invG;

		// Damped mass-spring cockpit head response (head lags opposite acceleration).
		const simd_float3 targetHeadLocal =
			simd_make_float3( std::clamp( -gLong * cfg_.cockpitGforceLongGainMPerG, -cfg_.cockpitHeadMaxOffsetM,
										  cfg_.cockpitHeadMaxOffsetM ),
							  std::clamp( -gLat * cfg_.cockpitGforceLatGainMPerG, -cfg_.cockpitHeadMaxOffsetM,
										  cfg_.cockpitHeadMaxOffsetM ),
							  std::clamp( -gVert * cfg_.cockpitGforceVertGainMPerG, -cfg_.cockpitHeadMaxOffsetM,
										  cfg_.cockpitHeadMaxOffsetM ) );
		if ( !detail::isFinite3( cockpitHeadOffsetLocalM_ ) ) {
			cockpitHeadOffsetLocalM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		}
		if ( !detail::isFinite3( cockpitHeadVelLocalMps_ ) ) {
			cockpitHeadVelLocalMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		}
		if ( !std::isfinite( cockpitRollRad_ ) ) {
			cockpitRollRad_ = 0.0f;
		}
		if ( !std::isfinite( cockpitRollVel_ ) ) {
			cockpitRollVel_ = 0.0f;
		}
		if ( dt > 0.0f ) {
			const float wn =
				std::max( std::isfinite( cfg_.cockpitHeadOmega ) ? cfg_.cockpitHeadOmega : 14.0f, 0.0f );
			const float zeta =
				std::max( std::isfinite( cfg_.cockpitHeadDamping ) ? cfg_.cockpitHeadDamping : 0.78f, 0.0f );
			// Unconditionally stable implicit Euler damped harmonic oscillator.
			const float wnDt = wn * dt;
			const float denom = 1.0f + 2.0f * zeta * wnDt + wnDt * wnDt;
			cockpitHeadVelLocalMps_ = ( cockpitHeadVelLocalMps_ +
										( wn * wn * dt ) * ( targetHeadLocal - cockpitHeadOffsetLocalM_ ) ) /
									  denom;
			cockpitHeadOffsetLocalM_ = cockpitHeadOffsetLocalM_ + cockpitHeadVelLocalMps_ * dt;
			if ( !detail::isFinite3( cockpitHeadOffsetLocalM_ ) ||
				 !detail::isFinite3( cockpitHeadVelLocalMps_ ) ) {
				cockpitHeadOffsetLocalM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
				cockpitHeadVelLocalMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
			} else {
				const float headLen = simd_length( cockpitHeadOffsetLocalM_ );
				if ( headLen > cfg_.cockpitHeadMaxOffsetM && headLen > 1e-6f ) {
					cockpitHeadOffsetLocalM_ =
						cockpitHeadOffsetLocalM_ * ( cfg_.cockpitHeadMaxOffsetM / headLen );
				}
			}
			const float targetRoll =
				std::clamp( gLat * cfg_.cockpitRollPerLatGDeg * kFrontierDegToRad, -0.35f, 0.35f );
			detail::stepCriticallyDampedSpring( cockpitRollRad_, cockpitRollVel_, targetRoll, wn, dt );
		}

		// Heading & drift-lag yaw.
		const float headingYawRad = std::atan2( chassisFwd.y, chassisFwd.x );
		const float driftTargetYawRad =
			detail::wrapAngleRad( headingYawRad + lastSlipAngleRad_ * cfg_.slipLookIntoTurnGain );
		const float desiredChaseYaw =
			( mount_ == kVehicleMountDriftLag )
				? driftTargetYawRad
				: detail::wrapAngleRad( headingYawRad + 0.35f * lastSlipAngleRad_ * cfg_.slipLookIntoTurnGain );
		const float yawOmega = ( mount_ == kVehicleMountDriftLag ) ? cfg_.driftYawLagOmega : cfg_.chasePosOmega;
		if ( dt > 0.0f ) {
			detail::stepCriticallyDampedAngleRad( chaseYawRad_, chaseYawVel_, desiredChaseYaw, yawOmega, dt );
		} else {
			chaseYawRad_ = desiredChaseYaw;
			chaseYawVel_ = 0.0f;
		}

		switch ( mount_ ) {
			case kVehicleMountCockpit: {
				const simd_float3 localOffset = cfg_.cockpitLocalOffsetM + cockpitHeadOffsetLocalM_;
				const simd_float3 eyeM =
					pos + chassisFwd * localOffset.x + chassisLeft * localOffset.y + chassisUp * localOffset.z;
				const simd_float3 lookDir = detail::safeNormalize3(
					chassisFwd + chassisLeft * ( std::tan( lastSlipAngleRad_ * 0.25f ) ), chassisFwd );
				const simd_float3 lookTarget = eyeM + lookDir * 25.0f;
				output_ = detail::buildCameraFrameLookAt(
					eyeM, lookTarget, currentFovDeg_, optics_.sensorWidthMm, optics_.defaultApertureFStop,
					25.0f, cockpitRollRad_, optics_.nearPlaneM, optics_.farPlaneM, aspect,
					kGenreCameraVehicleRig, kVehicleMountCockpit, kCameraFlagNone );
				break;
			}
			case kVehicleMountHood: {
				const simd_float3 localOffset =
					cfg_.hoodLocalOffsetM + simd_make_float3( 0.0f, 0.0f, cockpitHeadOffsetLocalM_.z * 0.25f );
				const simd_float3 eyeM =
					pos + chassisFwd * localOffset.x + chassisLeft * localOffset.y + chassisUp * localOffset.z;
				const simd_float3 lookTarget = eyeM + chassisFwd * 30.0f;
				output_ = detail::buildCameraFrameLookAt(
					eyeM, lookTarget, currentFovDeg_, optics_.sensorWidthMm, optics_.defaultApertureFStop,
					30.0f, 0.0f, optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraVehicleRig,
					kVehicleMountHood, kCameraFlagNone );
				break;
			}
			case kVehicleMountChase:
			case kVehicleMountDriftLag: {
				const simd_float3 orbitFwd =
					simd_make_float3( std::cos( chaseYawRad_ ), std::sin( chaseYawRad_ ), 0.0f );
				const simd_float3 desiredEye =
					pos - orbitFwd * cfg_.chaseDistanceM + simd_make_float3( 0.0f, 0.0f, cfg_.chaseHeightM );
				if ( dt > 0.0f ) {
					detail::stepCriticallyDampedSpring3( chaseEyePosM_, chaseEyeVelMps_, desiredEye,
														 cfg_.chasePosOmega, dt );
				} else {
					chaseEyePosM_ = desiredEye;
					chaseEyeVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
				}
				const float lookYaw =
					detail::wrapAngleRad( headingYawRad + lastSlipAngleRad_ * cfg_.slipLookIntoTurnGain );
				const simd_float3 lookFwd = simd_make_float3( std::cos( lookYaw ), std::sin( lookYaw ), 0.0f );
				const simd_float3 lookTarget =
					pos + lookFwd * cfg_.chaseLookAheadM + simd_make_float3( 0.0f, 0.0f, 0.9f );
				const float focusDist = std::max( simd_length( lookTarget - chaseEyePosM_ ), 1.0f );
				output_ = detail::buildCameraFrameLookAt(
					chaseEyePosM_, lookTarget, currentFovDeg_, optics_.sensorWidthMm,
					optics_.defaultApertureFStop, focusDist, 0.0f, optics_.nearPlaneM, optics_.farPlaneM,
					aspect, kGenreCameraVehicleRig, static_cast<uint32_t>( mount_ ), kCameraFlagNone );
				break;
			}
		}
		return output_;
	}

	[[nodiscard]] float currentSlipAngleRad() const noexcept { return lastSlipAngleRad_; }
	[[nodiscard]] float currentChaseYawRad() const noexcept { return chaseYawRad_; }
	[[nodiscard]] simd_float3 currentCockpitHeadOffsetLocalM() const noexcept {
		return cockpitHeadOffsetLocalM_;
	}
	[[nodiscard]] float currentCockpitRollRad() const noexcept { return cockpitRollRad_; }
	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	GenreCamerasAndFrontierCinematicsConfig::VehicleRigConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	VehicleCameraMount mount_ = kVehicleMountChase;
	simd_float3 chaseEyePosM_ = simd_make_float3( -6.0f, 0.0f, 2.0f );
	simd_float3 chaseEyeVelMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float chaseYawRad_ = 0.0f;
	float chaseYawVel_ = 0.0f;
	simd_float3 cockpitHeadOffsetLocalM_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 cockpitHeadVelLocalMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float cockpitRollRad_ = 0.0f;
	float cockpitRollVel_ = 0.0f;
	float currentFovDeg_ = 58.0f;
	float fovVelDegps_ = 0.0f;
	float lastSlipAngleRad_ = 0.0f;
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 6. Photo Mode Studio Camera Rig
//    Free 6-DOF fly-cam + orbital turntable + tether/obstacle collision sphere
//    + Rule-of-Thirds / Golden-Ratio framing guides + live aperture/focus/roll.
// ============================================================================
struct PhotoModeObstacleSphere {
	simd_float3 centerM = simd_make_float3( 0.0f, 0.0f, 0.0f );
	float radiusM = 1.0f;
};

struct PhotoModeInput {
	simd_float3 localMoveAxis = simd_make_float3( 0.0f, 0.0f, 0.0f ); // x right, y up, z fwd in [-1, 1]
	float yawDeltaRad = 0.0f;
	float pitchDeltaRad = 0.0f;
	float rollDeltaRad = 0.0f;
	float orbitRadiusDeltaM = 0.0f;
	float turntableSpeedRadps = 0.0f;
	bool fastMove = false;
	bool autoFocusOrbitTarget = false;
	float aspectRatio = 1.7777778f;
};

class PhotoModeStudioRig {
public:
	PhotoModeStudioRig() = default;

	explicit PhotoModeStudioRig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) { applyConfig( cfg ); }

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
		cfg_ = cfg.photoMode;
		optics_ = cfg.optics;
		maxObstacles_ = cfg.limits.maxPhotoObstacles;
		obstacles_.reserve( maxObstacles_ );
		orbitRadiusM_ = std::clamp( cfg_.orbitDefaultRadiusM, cfg_.orbitMinRadiusM, cfg_.orbitMaxRadiusM );
		apertureFStop_ =
			std::clamp( optics_.defaultApertureFStop, cfg_.minApertureFStop, cfg_.maxApertureFStop );
		focusDistanceM_ =
			std::clamp( optics_.defaultFocusDistanceM, cfg_.minFocusDistanceM, cfg_.maxFocusDistanceM );
		focalLengthMm_ = std::clamp( 35.0f, cfg_.minFocalLengthMm, cfg_.maxFocalLengthMm );
	}

	void setControlMode( PhotoModeControlMode mode ) noexcept {
		if ( mode == mode_ ) {
			return;
		}
		mode_ = mode;
		if ( mode_ == kPhotoModeOrbitalTurntable ) {
			const simd_float3 offset = positionM_ - orbitTargetM_;
			const float dist = simd_length( offset );
			orbitRadiusM_ = std::clamp( dist, cfg_.orbitMinRadiusM, cfg_.orbitMaxRadiusM );
			if ( dist > 1e-4f ) {
				const simd_float3 dir = offset / dist;
				orbitAzimuthRad_ = std::atan2( dir.y, dir.x );
				orbitElevationRad_ = std::asin( std::clamp( dir.z, -0.99f, 0.99f ) );
			}
		}
	}

	[[nodiscard]] PhotoModeControlMode controlMode() const noexcept { return mode_; }
	void setGuideKind( CompositionGuideKind kind ) noexcept { guideKind_ = kind; }
	[[nodiscard]] CompositionGuideKind guideKind() const noexcept { return guideKind_; }

	void setApertureFStop( float fStop ) noexcept {
		if ( std::isfinite( fStop ) ) {
			apertureFStop_ = std::clamp( fStop, cfg_.minApertureFStop, cfg_.maxApertureFStop );
		}
	}
	void setFocusDistanceM( float distM ) noexcept {
		if ( std::isfinite( distM ) ) {
			focusDistanceM_ = std::clamp( distM, cfg_.minFocusDistanceM, cfg_.maxFocusDistanceM );
		}
	}
	void setFocalLengthMm( float focalMm ) noexcept {
		if ( std::isfinite( focalMm ) ) {
			focalLengthMm_ = std::clamp( focalMm, cfg_.minFocalLengthMm, cfg_.maxFocalLengthMm );
		}
	}
	void setRollDeg( float rollDeg ) noexcept {
		if ( std::isfinite( rollDeg ) ) {
			rollRad_ = std::clamp( rollDeg, -cfg_.maxRollDeg, cfg_.maxRollDeg ) * kFrontierDegToRad;
		}
	}

	void setMaxObstacles( uint32_t maxObs ) {
		maxObstacles_ = std::max( maxObs, 1u );
		obstacles_.reserve( maxObstacles_ );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addObstacleSphere( simd_float3 centerM, float radiusM ) {
		if ( obstacles_.size() >= static_cast<size_t>( maxObstacles_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				{},
				"max_photo_obstacles",
				0u,
				0u,
				"photo mode obstacle count exceeds configured max_photo_obstacles",
			} );
		}
		const simd_float3 safeCenter =
			detail::isFinite3( centerM ) ? centerM : simd_make_float3( 0.0f, 0.0f, 0.0f );
		const float safeRadius = std::isfinite( radiusM ) ? std::max( radiusM, 0.01f ) : 0.01f;
		obstacles_.push_back( PhotoModeObstacleSphere{ safeCenter, safeRadius } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( obstacles_.size() - 1u ) );
	}

	void clearObstacles() noexcept { obstacles_.clear(); }

	void reset( simd_float3 positionM, simd_float3 orbitTargetM, float aspectRatio = 0.0f ) noexcept {
		const float aspect = ( aspectRatio > 0.1f ) ? aspectRatio : optics_.defaultAspectRatio;
		positionM_ = positionM;
		velocityMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
		orbitTargetM_ = orbitTargetM;
		tetherCenterM_ = orbitTargetM;
		const simd_float3 fwd =
			detail::safeNormalize3( orbitTargetM - positionM, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		yawRad_ = std::atan2( fwd.y, fwd.x );
		pitchRad_ = std::asin( std::clamp( fwd.z, -0.99f, 0.99f ) );
		rollRad_ = 0.0f;

		const simd_float3 off = positionM - orbitTargetM;
		const float dist = simd_length( off );
		orbitRadiusM_ = std::clamp( dist > 1e-3f ? dist : cfg_.orbitDefaultRadiusM, cfg_.orbitMinRadiusM,
									cfg_.orbitMaxRadiusM );
		if ( dist > 1e-4f ) {
			const simd_float3 d = off / dist;
			orbitAzimuthRad_ = std::atan2( d.y, d.x );
			orbitElevationRad_ = std::asin( std::clamp( d.z, -0.99f, 0.99f ) );
		}
		initialized_ = true;
		output_ = buildFrame( aspect, kCameraFlagNone );
	}

	[[nodiscard]] const CameraFrameOutput& step( const PhotoModeInput& in, float dtSec ) noexcept {
		if ( !initialized_ ) {
			reset( simd_make_float3( -3.0f, 0.0f, 1.6f ), simd_make_float3( 0.0f, 0.0f, 1.4f ),
				   in.aspectRatio );
		}
		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.1f );
		const float aspect = ( in.aspectRatio > 0.1f ) ? in.aspectRatio : optics_.defaultAspectRatio;
		const float maxRollRad = cfg_.maxRollDeg * kFrontierDegToRad;

		if ( std::isfinite( in.rollDeltaRad ) ) {
			rollRad_ = std::clamp( rollRad_ + in.rollDeltaRad, -maxRollRad, maxRollRad );
		}

		uint32_t flags = kCameraFlagNone;
		if ( mode_ == kPhotoModeFreeFly6Dof ) {
			if ( std::isfinite( in.yawDeltaRad ) ) {
				yawRad_ = detail::wrapAngleRad( yawRad_ + in.yawDeltaRad );
			}
			if ( std::isfinite( in.pitchDeltaRad ) ) {
				pitchRad_ = std::clamp( pitchRad_ + in.pitchDeltaRad, -1.52f, 1.52f );
			}
			const simd_float3 fwd = detail::forwardFromYawPitchRad( yawRad_, pitchRad_ );
			const simd_quatf rot = detail::makeLookRotation( fwd, rollRad_ );
			const simd_float3 r = simd_act( rot, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
			const simd_float3 u = simd_act( rot, simd_make_float3( 0.0f, 1.0f, 0.0f ) );

			const float speed = cfg_.flySpeedMps * ( in.fastMove ? cfg_.flyFastMultiplier : 1.0f );
			const simd_float3 moveIn =
				detail::isFinite3( in.localMoveAxis ) ? in.localMoveAxis : simd_make_float3( 0.0f, 0.0f, 0.0f );
			const simd_float3 targetVel = ( r * moveIn.x + u * moveIn.y + fwd * moveIn.z ) * speed;
			const float alpha = 1.0f - std::exp( -cfg_.flyDampingOmega * dt );
			velocityMps_ = velocityMps_ + ( targetVel - velocityMps_ ) * alpha;
			positionM_ = positionM_ + velocityMps_ * dt;
		} else {
			if ( std::isfinite( in.yawDeltaRad ) ) {
				orbitAzimuthRad_ = detail::wrapAngleRad( orbitAzimuthRad_ + in.yawDeltaRad );
			}
			if ( std::isfinite( in.turntableSpeedRadps ) ) {
				orbitAzimuthRad_ = detail::wrapAngleRad( orbitAzimuthRad_ + in.turntableSpeedRadps * dt );
			}
			if ( std::isfinite( in.pitchDeltaRad ) ) {
				orbitElevationRad_ = std::clamp( orbitElevationRad_ + in.pitchDeltaRad, -1.45f, 1.45f );
			}
			if ( std::isfinite( in.orbitRadiusDeltaM ) ) {
				orbitRadiusM_ = std::clamp( orbitRadiusM_ + in.orbitRadiusDeltaM, cfg_.orbitMinRadiusM,
											cfg_.orbitMaxRadiusM );
			}
			const float ce = std::cos( orbitElevationRad_ );
			const simd_float3 radial =
				simd_make_float3( ce * std::cos( orbitAzimuthRad_ ), ce * std::sin( orbitAzimuthRad_ ),
								  std::sin( orbitElevationRad_ ) );
			positionM_ = orbitTargetM_ + radial * orbitRadiusM_;
			const simd_float3 fwd =
				detail::safeNormalize3( orbitTargetM_ - positionM_, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
			yawRad_ = std::atan2( fwd.y, fwd.x );
			pitchRad_ = std::asin( std::clamp( fwd.z, -0.99f, 0.99f ) );
		}

		// Tether sphere enforcement.
		const simd_float3 fromTether = positionM_ - tetherCenterM_;
		const float tetherDist = simd_length( fromTether );
		if ( tetherDist > cfg_.maxTetherRadiusM && tetherDist > 1e-5f ) {
			positionM_ = tetherCenterM_ + ( fromTether / tetherDist ) * cfg_.maxTetherRadiusM;
			flags |= kCameraFlagBoundsClamped;
		}

		// Collision sphere push-out against obstacle spheres (zero heap allocs).
		for ( const PhotoModeObstacleSphere& obs : obstacles_ ) {
			const simd_float3 delta = positionM_ - obs.centerM;
			const float dist = simd_length( delta );
			const float minDist = obs.radiusM + cfg_.collisionSphereRadiusM;
			if ( dist < minDist ) {
				const simd_float3 pushDir =
					( dist > 1e-5f ) ? ( delta / dist ) : simd_make_float3( 0.0f, 0.0f, 1.0f );
				positionM_ = obs.centerM + pushDir * minDist;
				flags |= kCameraFlagCollisionClamped;
			}
		}

		if ( in.autoFocusOrbitTarget ) {
			focusDistanceM_ = std::clamp( simd_length( orbitTargetM_ - positionM_ ), cfg_.minFocusDistanceM,
										  cfg_.maxFocusDistanceM );
		}

		output_ = buildFrame( aspect, flags );
		return output_;
	}

	[[nodiscard]] PhotoModeGuideUniforms buildGuideUniforms() const noexcept {
		PhotoModeGuideUniforms u{};
		u.guideKind = static_cast<uint32_t>( guideKind_ );
		u.opacity = cfg_.guideLineOpacity;
		u.lineThicknessPx = cfg_.guideLineThicknessPx;
		u.lensOverride = simd_make_float4( apertureFStop_, focusDistanceM_, focalLengthMm_, rollRad_ );

		auto addLine = [&]( float u0, float v0, float u1, float v1 ) noexcept {
			if ( u.lineCount < kMaxCompositionGuideLines ) {
				u.lines[u.lineCount++] = simd_make_float4( u0, v0, u1, v1 );
			}
		};

		switch ( guideKind_ ) {
			case kCompositionGuideNone:
				break;
			case kCompositionGuideRuleOfThirds: {
				constexpr float kThird = 1.0f / 3.0f;
				constexpr float kTwoThirds = 2.0f / 3.0f;
				addLine( kThird, 0.0f, kThird, 1.0f );
				addLine( kTwoThirds, 0.0f, kTwoThirds, 1.0f );
				addLine( 0.0f, kThird, 1.0f, kThird );
				addLine( 0.0f, kTwoThirds, 1.0f, kTwoThirds );
				break;
			}
			case kCompositionGuideGoldenRatioPhi: {
				const float phiHigh = kFrontierInvGoldenRatio;		 // 0.61803399
				const float phiLow = 1.0f - kFrontierInvGoldenRatio; // 0.38196601
				addLine( phiLow, 0.0f, phiLow, 1.0f );
				addLine( phiHigh, 0.0f, phiHigh, 1.0f );
				addLine( 0.0f, phiLow, 1.0f, phiLow );
				addLine( 0.0f, phiHigh, 1.0f, phiHigh );
				break;
			}
			case kCompositionGuideGoldenSpiral: {
				const float x1 = kFrontierInvGoldenRatio;
				const float y1 = 1.0f - kFrontierInvGoldenRatio;
				const float x2 = x1 + ( 1.0f - x1 ) * ( 1.0f - kFrontierInvGoldenRatio );
				const float y2 = y1 + ( 1.0f - y1 ) * kFrontierInvGoldenRatio;
				addLine( x1, 0.0f, x1, 1.0f );
				addLine( x1, y1, 1.0f, y1 );
				addLine( x2, y1, x2, 1.0f );
				addLine( x1, y2, x2, y2 );
				break;
			}
			case kCompositionGuideDiagonalCross: {
				addLine( 0.0f, 0.0f, 1.0f, 1.0f );
				addLine( 0.0f, 1.0f, 1.0f, 0.0f );
				break;
			}
		}
		return u;
	}

	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	[[nodiscard]] CameraFrameOutput buildFrame( float aspect, uint32_t flags ) const noexcept {
		const float fovDeg =
			detail::verticalFovDegFromFocalLengthMm( focalLengthMm_, optics_.sensorWidthMm, aspect );
		const simd_float3 fwd = detail::forwardFromYawPitchRad( yawRad_, pitchRad_ );
		const simd_quatf rot = detail::makeLookRotation( fwd, rollRad_ );
		return detail::buildCameraFrameFromQuat(
			positionM_, rot, fovDeg, optics_.sensorWidthMm, apertureFStop_, focusDistanceM_, rollRad_,
			optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraPhotoModeStudio, 0u, flags );
	}

	GenreCamerasAndFrontierCinematicsConfig::PhotoModeConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	PhotoModeControlMode mode_ = kPhotoModeFreeFly6Dof;
	CompositionGuideKind guideKind_ = kCompositionGuideRuleOfThirds;
	simd_float3 positionM_ = simd_make_float3( 0.0f, 0.0f, 1.6f );
	simd_float3 velocityMps_ = simd_make_float3( 0.0f, 0.0f, 0.0f );
	simd_float3 orbitTargetM_ = simd_make_float3( 0.0f, 0.0f, 1.4f );
	simd_float3 tetherCenterM_ = simd_make_float3( 0.0f, 0.0f, 1.4f );
	float yawRad_ = 0.0f;
	float pitchRad_ = 0.0f;
	float rollRad_ = 0.0f;
	float orbitRadiusM_ = 3.2f;
	float orbitAzimuthRad_ = 0.0f;
	float orbitElevationRad_ = 0.15f;
	float apertureFStop_ = 2.8f;
	float focusDistanceM_ = 5.0f;
	float focalLengthMm_ = 35.0f;
	uint32_t maxObstacles_ = 64u;
	std::vector<PhotoModeObstacleSphere> obstacles_{};
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 7. Frontier Multi-Track Nonlinear Cinematic Sequencer
//    Camera Cut/Blend track, Transform/Lens Hermite & Centripetal Catmull-Rom
//    splines + SQUAD rotation, Audio/VFX/Event cues (fire strictly once per
//    crossing), Sub-Sequence nesting, and analytic Time-Dilation integration.
//    100% pure stateless tick evaluation -> bit-exact forward/backward/random
//    scrubbing with ZERO steady-state heap allocations!
// ============================================================================
struct FiredSequencerCue {
	int64_t parentTick = 0LL;
	int64_t localTick = 0LL;
	uint32_t sequenceIndex = 0u;
	uint32_t cueId = 0u;
	uint32_t kind = kSequencerCueGameplayEvent;
	uint32_t payloadIndex = 0u;
	float param0 = 0.0f;
	float param1 = 0.0f;
};

[[nodiscard]] inline int64_t secondsToTick( double seconds ) noexcept {
	if ( !std::isfinite( seconds ) ) {
		return 0LL;
	}
	const double clampedSec = std::clamp( seconds, -1.0e11, 1.0e11 );
	return static_cast<int64_t>( std::llround( clampedSec * static_cast<double>( kFrontierTicksPerSecond ) ) );
}

[[nodiscard]] inline double tickToSeconds( int64_t tick ) noexcept {
	return static_cast<double>( tick ) / static_cast<double>( kFrontierTicksPerSecond );
}

[[nodiscard]] inline int64_t frameToTick( int64_t frameIndex, uint32_t fpsNumerator,
										  uint32_t fpsDenominator = 1u ) noexcept {
	const int64_t num = std::max<int64_t>( static_cast<int64_t>( fpsNumerator ), 1LL );
	const int64_t den = std::max<int64_t>( static_cast<int64_t>( fpsDenominator ), 1LL );
	return ( frameIndex * kFrontierTicksPerSecond * den ) / num;
}

class TransformLensTrack {
public:
	TransformLensTrack() = default;

	void reserve( uint32_t maxKeyframes ) {
		maxKeyframes_ = std::max( maxKeyframes, 2u );
		keys_.reserve( maxKeyframes_ );
	}

	void clear() noexcept { keys_.clear(); }
	[[nodiscard]] size_t size() const noexcept { return keys_.size(); }
	[[nodiscard]] uint32_t maxKeyframes() const noexcept { return maxKeyframes_; }
	[[nodiscard]] const std::vector<TransformLensKeyframe>& keyframes() const noexcept { return keys_; }

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addKeyframe( TransformLensKeyframe kf ) {
		if ( keys_.size() >= static_cast<size_t>( maxKeyframes_ ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				{},
				"max_sequencer_keyframes",
				0u,
				0u,
				"keyframe count exceeds configured max_sequencer_keyframes",
			} );
		}
		kf.quatXyzw = detail::safeNormalizeQuat( simd_quaternion( kf.quatXyzw ) ).vector;
		keys_.push_back( kf );
		std::sort( keys_.begin(), keys_.end(),
				   []( const TransformLensKeyframe& a, const TransformLensKeyframe& b ) noexcept {
					   return a.tick < b.tick;
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( keys_.size() - 1u ) );
	}

	// Zero-allocation append for pre-sorted monotonic ticks (used by LiveTakeRecorder bake).
	[[nodiscard]] bool appendSortedNoAlloc( TransformLensKeyframe kf ) noexcept {
		if ( keys_.size() >= maxKeyframes_ || keys_.size() >= keys_.capacity() ||
			 ( !keys_.empty() && kf.tick <= keys_.back().tick ) ) {
			return false;
		}
		kf.quatXyzw = detail::safeNormalizeQuat( simd_quaternion( kf.quatXyzw ) ).vector;
		keys_.push_back( kf );
		return true;
	}

	// Pure stateless evaluation at exact tick (bit-exact deterministic, zero allocs).
	[[nodiscard]] CameraFrameOutput evaluateAtTick( int64_t tick, float catmullRomAlpha, float aspectRatio,
													float nearPlaneM, float farPlaneM, uint32_t shotId,
													uint32_t flags ) const noexcept {
		if ( keys_.empty() ) {
			return detail::buildCameraFrameFromQuat( simd_make_float3( 0.0f, 0.0f, 1.6f ),
													 simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ), 45.0f, 36.0f,
													 2.8f, 5.0f, 0.0f, nearPlaneM, farPlaneM, aspectRatio,
													 kGenreCameraCinematicSequencer, shotId, flags );
		}
		if ( keys_.size() == 1u || tick <= keys_.front().tick ) {
			return keyframeToFrame( keys_.front(), tick, aspectRatio, nearPlaneM, farPlaneM, shotId, flags );
		}
		if ( tick >= keys_.back().tick ) {
			return keyframeToFrame( keys_.back(), tick, aspectRatio, nearPlaneM, farPlaneM, shotId, flags );
		}

		// Binary search for bracketing segment [lo, hi] with keys_[lo].tick <= tick < keys_[hi].tick.
		size_t lo = 0u;
		size_t hi = keys_.size() - 1u;
		while ( lo + 1u < hi ) {
			const size_t mid = lo + ( hi - lo ) / 2u;
			if ( keys_[mid].tick <= tick ) {
				lo = mid;
			} else {
				hi = mid;
			}
		}

		const TransformLensKeyframe& k0 = keys_[lo];
		const TransformLensKeyframe& k1 = keys_[hi];
		if ( tick == k0.tick || k0.interpMode == kCurveInterpStep || k1.tick <= k0.tick ||
			 ( k1.flags & kCameraFlagHardCut ) != 0u ) {
			return keyframeToFrame( k0, tick, aspectRatio, nearPlaneM, farPlaneM, shotId, flags );
		}

		const double segDtTicks = static_cast<double>( k1.tick - k0.tick );
		const double u = std::clamp( static_cast<double>( tick - k0.tick ) / segDtTicks, 0.0, 1.0 );
		const float uf = static_cast<float>( u );

		const simd_float3 p0 = simd_make_float3( k0.posAndFov.x, k0.posAndFov.y, k0.posAndFov.z );
		const simd_float3 p1 = simd_make_float3( k1.posAndFov.x, k1.posAndFov.y, k1.posAndFov.z );
		const simd_quatf q0 = simd_quaternion( k0.quatXyzw );
		const simd_quatf q1 = simd_quaternion( k1.quatXyzw );

		simd_float3 pos = p0;
		simd_quatf rot = q0;
		float fovDeg = k0.posAndFov.w;
		float aperture = k0.outTangentAndAperture.w;
		float focusM = k0.focusRollSensorPad.x;
		float rollRad = k0.focusRollSensorPad.y;
		float sensorW = k0.focusRollSensorPad.z;

		if ( k0.interpMode == kCurveInterpLinear ) {
			pos = p0 + ( p1 - p0 ) * uf;
			rot = detail::safeSlerp( q0, q1, uf );
			fovDeg = k0.posAndFov.w + ( k1.posAndFov.w - k0.posAndFov.w ) * uf;
			aperture =
				k0.outTangentAndAperture.w + ( k1.outTangentAndAperture.w - k0.outTangentAndAperture.w ) * uf;
			focusM = k0.focusRollSensorPad.x + ( k1.focusRollSensorPad.x - k0.focusRollSensorPad.x ) * uf;
			rollRad = k0.focusRollSensorPad.y + ( k1.focusRollSensorPad.y - k0.focusRollSensorPad.y ) * uf;
			sensorW = k0.focusRollSensorPad.z + ( k1.focusRollSensorPad.z - k0.focusRollSensorPad.z ) * uf;
		} else if ( k0.interpMode == kCurveInterpCubicHermite ) {
			const float segSec =
				static_cast<float>( segDtTicks / static_cast<double>( kFrontierTicksPerSecond ) );
			const simd_float3 m0 = simd_make_float3( k0.outTangentAndAperture.x, k0.outTangentAndAperture.y,
													 k0.outTangentAndAperture.z ) *
								   segSec;
			const simd_float3 m1 =
				simd_make_float3( k1.inTangentAndFocal.x, k1.inTangentAndFocal.y, k1.inTangentAndFocal.z ) *
				segSec;
			pos = detail::evalCubicHermite3( p0, m0, p1, m1, u );

			const size_t iPrev = ( lo > 0u && !( k0.flags & kCameraFlagHardCut ) ) ? ( lo - 1u ) : lo;
			const size_t iNext =
				( hi + 1u < keys_.size() && !( keys_[hi + 1u].flags & kCameraFlagHardCut ) ) ? ( hi + 1u ) : hi;
			const simd_quatf s0 = detail::squadIntermediate( simd_quaternion( keys_[iPrev].quatXyzw ), q0, q1 );
			const simd_quatf s1 = detail::squadIntermediate( q0, q1, simd_quaternion( keys_[iNext].quatXyzw ) );
			rot = detail::squadInterpolate( q0, q1, s0, s1, uf );

			fovDeg = detail::evalCatmullRom1( keys_[iPrev].posAndFov.w, k0.posAndFov.w, k1.posAndFov.w,
											  keys_[iNext].posAndFov.w, u );
			aperture =
				detail::evalCatmullRom1( keys_[iPrev].outTangentAndAperture.w, k0.outTangentAndAperture.w,
										 k1.outTangentAndAperture.w, keys_[iNext].outTangentAndAperture.w, u );
			focusM = detail::evalCatmullRom1( keys_[iPrev].focusRollSensorPad.x, k0.focusRollSensorPad.x,
											  k1.focusRollSensorPad.x, keys_[iNext].focusRollSensorPad.x, u );
			rollRad = detail::evalCatmullRom1( keys_[iPrev].focusRollSensorPad.y, k0.focusRollSensorPad.y,
											   k1.focusRollSensorPad.y, keys_[iNext].focusRollSensorPad.y, u );
			sensorW = k0.focusRollSensorPad.z + ( k1.focusRollSensorPad.z - k0.focusRollSensorPad.z ) * uf;
		} else {
			// Centripetal Catmull-Rom + SQUAD rotation.
			const size_t iPrev = ( lo > 0u && !( k0.flags & kCameraFlagHardCut ) ) ? ( lo - 1u ) : lo;
			const size_t iNext =
				( hi + 1u < keys_.size() && !( keys_[hi + 1u].flags & kCameraFlagHardCut ) ) ? ( hi + 1u ) : hi;
			const TransformLensKeyframe& kPrev = keys_[iPrev];
			const TransformLensKeyframe& kNext = keys_[iNext];

			const simd_float3 pPrev =
				( lo > 0u ) ? simd_make_float3( kPrev.posAndFov.x, kPrev.posAndFov.y, kPrev.posAndFov.z )
							: ( p0 + ( p0 - p1 ) );
			const simd_float3 pNext =
				( hi + 1u < keys_.size() )
					? simd_make_float3( kNext.posAndFov.x, kNext.posAndFov.y, kNext.posAndFov.z )
					: ( p1 + ( p1 - p0 ) );

			pos = detail::evalCentripetalCatmullRom3( pPrev, p0, p1, pNext, u, catmullRomAlpha );

			const simd_quatf s0 = detail::squadIntermediate( simd_quaternion( kPrev.quatXyzw ), q0, q1 );
			const simd_quatf s1 = detail::squadIntermediate( q0, q1, simd_quaternion( kNext.quatXyzw ) );
			rot = detail::squadInterpolate( q0, q1, s0, s1, uf );

			fovDeg = detail::evalCatmullRom1( kPrev.posAndFov.w, k0.posAndFov.w, k1.posAndFov.w,
											  kNext.posAndFov.w, u );
			aperture = detail::evalCatmullRom1( kPrev.outTangentAndAperture.w, k0.outTangentAndAperture.w,
												k1.outTangentAndAperture.w, kNext.outTangentAndAperture.w, u );
			focusM = detail::evalCatmullRom1( kPrev.focusRollSensorPad.x, k0.focusRollSensorPad.x,
											  k1.focusRollSensorPad.x, kNext.focusRollSensorPad.x, u );
			rollRad = detail::evalCatmullRom1( kPrev.focusRollSensorPad.y, k0.focusRollSensorPad.y,
											   k1.focusRollSensorPad.y, kNext.focusRollSensorPad.y, u );
			sensorW = k0.focusRollSensorPad.z + ( k1.focusRollSensorPad.z - k0.focusRollSensorPad.z ) * uf;
		}

		return detail::buildCameraFrameFromQuat( pos, rot, fovDeg, sensorW, aperture, focusM, rollRad,
												 nearPlaneM, farPlaneM, aspectRatio,
												 kGenreCameraCinematicSequencer, shotId, flags );
	}

private:
	[[nodiscard]] static CameraFrameOutput keyframeToFrame( const TransformLensKeyframe& k, int64_t tick,
															float aspectRatio, float nearPlaneM,
															float farPlaneM, uint32_t shotId,
															uint32_t flags ) noexcept {
		return detail::buildCameraFrameFromQuat(
			simd_make_float3( k.posAndFov.x, k.posAndFov.y, k.posAndFov.z ), simd_quaternion( k.quatXyzw ),
			k.posAndFov.w, k.focusRollSensorPad.z, k.outTangentAndAperture.w, k.focusRollSensorPad.x,
			k.focusRollSensorPad.y, nearPlaneM, farPlaneM, aspectRatio, kGenreCameraCinematicSequencer, shotId,
			flags | ( tick == k.tick ? k.flags : 0u ) );
	}

	uint32_t maxKeyframes_ = 2048u;
	std::vector<TransformLensKeyframe> keys_{};
};

struct SequenceAsset {
	int64_t durationTicks = 0LL;
	std::vector<TransformLensTrack> cameraTracks{};
	std::vector<CameraCutSegment> cutSegments{};
	std::vector<SequencerCueKeyframe> cues{};
	std::vector<TimeDilationKeyframe> timeDilationKeys{};
	std::vector<SubSequenceClip> subSequences{};

	void reserveLimits( const GenreCamerasAndFrontierCinematicsConfig::LimitsConfig& lim ) {
		cameraTracks.reserve( lim.maxSequencerTracks );
		cutSegments.reserve( lim.maxCutSegments );
		cues.reserve( lim.maxCueKeyframes );
		timeDilationKeys.reserve( lim.maxTimeDilationKeys );
		subSequences.reserve( lim.maxSubSequences );
	}
};

class NonlinearCinematicSequencer {
public:
	NonlinearCinematicSequencer() = default;

	explicit NonlinearCinematicSequencer( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
		limits_ = cfg.limits;
		optics_ = cfg.optics;
		seqCfg_ = cfg.sequencer;
		sequences_.clear();
		sequences_.reserve( limits_.maxSubSequences );
		SequenceAsset root{};
		root.reserveLimits( limits_ );
		sequences_.push_back( std::move( root ) );
		resetCursor( 0LL );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> createSequence( int64_t durationTicks ) {
		if ( sequences_.size() >= static_cast<size_t>( limits_.maxSubSequences ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				{},
				"max_sub_sequences",
				0u,
				0u,
				"sequence count exceeds configured max_sub_sequences",
			} );
		}
		SequenceAsset seq{};
		seq.durationTicks = std::max<int64_t>( durationTicks, 0LL );
		seq.reserveLimits( limits_ );
		sequences_.push_back( std::move( seq ) );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( sequences_.size() - 1u ) );
	}

	void setSequenceDuration( uint32_t sequenceIndex, int64_t durationTicks ) noexcept {
		if ( sequenceIndex < sequences_.size() ) {
			sequences_[sequenceIndex].durationTicks = std::max<int64_t>( durationTicks, 0LL );
		}
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addCameraTrack( uint32_t sequenceIndex ) {
		if ( sequenceIndex >= sequences_.size() ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "sequence_index",
										   0u,
										   0u,
										   "invalid sequence index" } );
		}
		SequenceAsset& seq = sequences_[sequenceIndex];
		if ( seq.cameraTracks.size() >= static_cast<size_t>( limits_.maxSequencerTracks ) ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "max_sequencer_tracks",
										   0u,
										   0u,
										   "camera track count exceeds configured max_sequencer_tracks" } );
		}
		TransformLensTrack trk{};
		trk.reserve( limits_.maxSequencerKeyframes );
		seq.cameraTracks.push_back( std::move( trk ) );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( seq.cameraTracks.size() - 1u ) );
	}

	[[nodiscard]] TransformLensTrack* mutableCameraTrack( uint32_t sequenceIndex,
														  uint32_t trackIndex ) noexcept {
		if ( sequenceIndex >= sequences_.size() ||
			 trackIndex >= sequences_[sequenceIndex].cameraTracks.size() ) {
			return nullptr;
		}
		return &sequences_[sequenceIndex].cameraTracks[trackIndex];
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t>
	addCameraKeyframe( uint32_t sequenceIndex, uint32_t trackIndex, TransformLensKeyframe kf ) {
		TransformLensTrack* trk = mutableCameraTrack( sequenceIndex, trackIndex );
		if ( !trk ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "track_index",
										   0u,
										   0u,
										   "invalid sequence or camera track index" } );
		}
		return trk->addKeyframe( kf );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addCutSegment( uint32_t sequenceIndex,
																	  CameraCutSegment seg ) {
		if ( sequenceIndex >= sequences_.size() ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "sequence_index",
										   0u,
										   0u,
										   "invalid sequence index" } );
		}
		SequenceAsset& seq = sequences_[sequenceIndex];
		if ( seq.cutSegments.size() >= static_cast<size_t>( limits_.maxCutSegments ) ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "max_cut_segments",
										   0u,
										   0u,
										   "cut segment count exceeds configured max_cut_segments" } );
		}
		if ( seg.endTick < seg.startTick ) {
			seg.endTick = seg.startTick;
		}
		seg.blendInTicks = std::max<int64_t>( seg.blendInTicks, 0LL );
		seq.cutSegments.push_back( seg );
		std::sort( seq.cutSegments.begin(), seq.cutSegments.end(),
				   []( const CameraCutSegment& a, const CameraCutSegment& b ) noexcept {
					   return a.startTick < b.startTick;
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( seq.cutSegments.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addCue( uint32_t sequenceIndex,
															   SequencerCueKeyframe cue ) {
		if ( sequenceIndex >= sequences_.size() ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "sequence_index",
										   0u,
										   0u,
										   "invalid sequence index" } );
		}
		SequenceAsset& seq = sequences_[sequenceIndex];
		if ( seq.cues.size() >= static_cast<size_t>( limits_.maxCueKeyframes ) ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "max_cue_keyframes",
										   0u,
										   0u,
										   "cue count exceeds configured max_cue_keyframes" } );
		}
		seq.cues.push_back( cue );
		std::sort( seq.cues.begin(), seq.cues.end(),
				   []( const SequencerCueKeyframe& a, const SequencerCueKeyframe& b ) noexcept {
					   return ( a.tick != b.tick ) ? ( a.tick < b.tick ) : ( a.cueId < b.cueId );
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( seq.cues.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addTimeDilationKey( uint32_t sequenceIndex,
																		   TimeDilationKeyframe kf ) {
		if ( sequenceIndex >= sequences_.size() ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "sequence_index",
										   0u,
										   0u,
										   "invalid sequence index" } );
		}
		SequenceAsset& seq = sequences_[sequenceIndex];
		if ( seq.timeDilationKeys.size() >= static_cast<size_t>( limits_.maxTimeDilationKeys ) ) {
			return engine::core::configErr<uint32_t>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				{},
				"max_time_dilation_keys",
				0u,
				0u,
				"time dilation key count exceeds configured max_time_dilation_keys" } );
		}
		kf.timeScale = std::clamp( std::isfinite( kf.timeScale ) ? kf.timeScale : 1.0f, seqCfg_.minTimeDilation,
								   seqCfg_.maxTimeDilation );
		seq.timeDilationKeys.push_back( kf );
		std::sort( seq.timeDilationKeys.begin(), seq.timeDilationKeys.end(),
				   []( const TimeDilationKeyframe& a, const TimeDilationKeyframe& b ) noexcept {
					   return a.tick < b.tick;
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( seq.timeDilationKeys.size() - 1u ) );
	}

	[[nodiscard]] engine::core::ConfigResult<uint32_t> addSubSequenceClip( uint32_t parentSequenceIndex,
																		   SubSequenceClip clip ) {
		if ( parentSequenceIndex >= sequences_.size() || clip.subSequenceIndex >= sequences_.size() ||
			 clip.subSequenceIndex == parentSequenceIndex ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "sub_sequence_index",
										   0u,
										   0u,
										   "invalid or self-referential sub-sequence clip" } );
		}
		SequenceAsset& seq = sequences_[parentSequenceIndex];
		if ( seq.subSequences.size() >= static_cast<size_t>( limits_.maxSubSequences ) ) {
			return engine::core::configErr<uint32_t>(
				engine::core::ConfigError{ engine::core::ConfigErrorCode::RangeViolation,
										   {},
										   "max_sub_sequences",
										   0u,
										   0u,
										   "sub-sequence clip count exceeds configured max_sub_sequences" } );
		}
		clip.timeScale = std::clamp( std::isfinite( clip.timeScale ) ? clip.timeScale : 1.0,
									 double( seqCfg_.minTimeDilation ), double( seqCfg_.maxTimeDilation ) );
		seq.subSequences.push_back( clip );
		std::sort( seq.subSequences.begin(), seq.subSequences.end(),
				   []( const SubSequenceClip& a, const SubSequenceClip& b ) noexcept {
					   return ( a.priority != b.priority ) ? ( a.priority > b.priority )
														   : ( a.parentStartTick < b.parentStartTick );
				   } );
		return engine::core::configOk<uint32_t>( static_cast<uint32_t>( seq.subSequences.size() - 1u ) );
	}

	void resetCursor( int64_t startTick = 0LL ) noexcept {
		cursorTick_ = startTick;
		wallTimeSec_ = sequenceTickToWallTimeSec( 0u, startTick );
		hasCursor_ = true;
	}

	[[nodiscard]] int64_t currentTick() const noexcept { return cursorTick_; }
	[[nodiscard]] double currentWallTimeSec() const noexcept { return wallTimeSec_; }

	[[nodiscard]] int64_t defaultFrameToTick( int64_t frameIndex ) const noexcept {
		return frameToTick( frameIndex, seqCfg_.defaultFpsNumerator, seqCfg_.defaultFpsDenominator );
	}
	[[nodiscard]] int64_t defaultFrameDurationTicks() const noexcept { return defaultFrameToTick( 1LL ); }
	[[nodiscard]] double defaultFrameRateHz() const noexcept {
		return static_cast<double>( std::max( seqCfg_.defaultFpsNumerator, 1u ) ) /
			   static_cast<double>( std::max( seqCfg_.defaultFpsDenominator, 1u ) );
	}
	[[nodiscard]] CameraFrameOutput evaluateAtFrame( int64_t frameIndex,
													 float aspectRatio = 0.0f ) const noexcept {
		return evaluateAtTick( defaultFrameToTick( frameIndex ), aspectRatio );
	}
	[[nodiscard]] CameraFrameOutput stepFrames( int64_t deltaFrames, std::span<FiredSequencerCue> outCues,
												uint32_t& outCueCount, float aspectRatio = 0.0f ) noexcept {
		return scrubToTick( cursorTick_ + defaultFrameToTick( deltaFrames ), outCues, outCueCount,
							seqCfg_.defaultCuePolicy, aspectRatio );
	}

	// Pure stateless time-dilation query at exact sequence tick.
	[[nodiscard]] float evaluateTimeScaleAtTick( uint32_t sequenceIndex, int64_t tick ) const noexcept {
		if ( sequenceIndex >= sequences_.size() ) {
			return 1.0f;
		}
		const auto& keys = sequences_[sequenceIndex].timeDilationKeys;
		if ( keys.empty() ) {
			return 1.0f;
		}
		if ( keys.size() == 1u || tick <= keys.front().tick ) {
			return keys.front().timeScale;
		}
		if ( tick >= keys.back().tick ) {
			return keys.back().timeScale;
		}
		size_t lo = 0u;
		size_t hi = keys.size() - 1u;
		while ( lo + 1u < hi ) {
			const size_t mid = lo + ( hi - lo ) / 2u;
			if ( keys[mid].tick <= tick ) {
				lo = mid;
			} else {
				hi = mid;
			}
		}
		if ( keys[lo].interpMode == kCurveInterpStep || keys[hi].tick <= keys[lo].tick ) {
			return keys[lo].timeScale;
		}
		const double u =
			static_cast<double>( tick - keys[lo].tick ) / static_cast<double>( keys[hi].tick - keys[lo].tick );
		return static_cast<float>( double( keys[lo].timeScale ) +
								   ( double( keys[hi].timeScale ) - double( keys[lo].timeScale ) ) * u );
	}

	// Exact closed-form integral of d(wall) = d(seq) / timeScale(seq) from tick 0 to targetTick.
	[[nodiscard]] double sequenceTickToWallTimeSec( uint32_t sequenceIndex,
													int64_t targetTick ) const noexcept {
		if ( targetTick <= 0LL ) {
			return 0.0;
		}
		if ( sequenceIndex >= sequences_.size() || sequences_[sequenceIndex].timeDilationKeys.empty() ) {
			return tickToSeconds( targetTick );
		}
		const auto& keys = sequences_[sequenceIndex].timeDilationKeys;
		auto integrateSeg = []( double durSec, double s0, double s1, bool isStep ) noexcept -> double {
			if ( durSec <= 0.0 ) {
				return 0.0;
			}
			const double safeS0 = std::max( s0, 1e-4 );
			const double safeS1 = std::max( s1, 1e-4 );
			if ( isStep || std::abs( safeS1 - safeS0 ) <= 1e-7 ) {
				return durSec / safeS0;
			}
			const double k = ( safeS1 - safeS0 ) / durSec;
			return std::log( safeS1 / safeS0 ) / k;
		};

		double wall = 0.0;
		int64_t segStart = 0LL;
		if ( targetTick <= keys.front().tick ) {
			return integrateSeg( tickToSeconds( targetTick ), keys.front().timeScale, keys.front().timeScale,
								 true );
		}
		if ( keys.front().tick > 0LL ) {
			wall += integrateSeg( tickToSeconds( keys.front().tick ), keys.front().timeScale,
								  keys.front().timeScale, true );
			segStart = keys.front().tick;
		}
		for ( size_t i = 0u; i + 1u < keys.size() && segStart < targetTick; ++i ) {
			const int64_t k1t = keys[i + 1u].tick;
			if ( k1t <= segStart ) {
				continue;
			}
			const int64_t segEnd = std::min( k1t, targetTick );
			const bool isStep = ( keys[i].interpMode == kCurveInterpStep );
			const double sStart = double( evaluateTimeScaleAtTick( sequenceIndex, segStart ) );
			const double sEnd = isStep ? sStart : double( evaluateTimeScaleAtTick( sequenceIndex, segEnd ) );
			wall += integrateSeg( tickToSeconds( segEnd - segStart ), sStart, sEnd, isStep );
			segStart = segEnd;
		}
		if ( segStart < targetTick ) {
			const double tailS = double( keys.back().timeScale );
			wall += integrateSeg( tickToSeconds( targetTick - segStart ), tailS, tailS, true );
		}
		return wall;
	}

	// Exact analytic inverse: maps elapsed wall-clock seconds to exact sequence tick.
	[[nodiscard]] int64_t wallTimeSecToSequenceTick( uint32_t sequenceIndex, double wallSec ) const noexcept {
		if ( wallSec <= 0.0 || !std::isfinite( wallSec ) ) {
			return 0LL;
		}
		if ( sequenceIndex >= sequences_.size() || sequences_[sequenceIndex].timeDilationKeys.empty() ) {
			return secondsToTick( wallSec );
		}
		const auto& keys = sequences_[sequenceIndex].timeDilationKeys;

		auto advanceSeg = []( double remainingWall, double segSeqSec, double s0, double s1, bool isStep,
							  double& outConsumedWall, double& outSeqSec ) noexcept -> bool {
			const double safeS0 = std::max( s0, 1e-4 );
			const double safeS1 = std::max( s1, 1e-4 );
			const double segWall =
				( isStep || std::abs( safeS1 - safeS0 ) <= 1e-7 )
					? ( segSeqSec / safeS0 )
					: ( std::log( safeS1 / safeS0 ) / ( ( safeS1 - safeS0 ) / std::max( segSeqSec, 1e-12 ) ) );
			if ( remainingWall >= segWall ) {
				outConsumedWall = segWall;
				outSeqSec = segSeqSec;
				return false;
			}
			outConsumedWall = remainingWall;
			if ( isStep || std::abs( safeS1 - safeS0 ) <= 1e-7 ) {
				outSeqSec = remainingWall * safeS0;
			} else {
				const double k = ( safeS1 - safeS0 ) / std::max( segSeqSec, 1e-12 );
				const double sReached = safeS0 * std::exp( k * remainingWall );
				outSeqSec = ( sReached - safeS0 ) / k;
			}
			return true;
		};

		double remWall = wallSec;
		double seqSec = 0.0;
		int64_t segStart = 0LL;

		if ( keys.front().tick > 0LL ) {
			double usedW = 0.0;
			double usedS = 0.0;
			if ( advanceSeg( remWall, tickToSeconds( keys.front().tick ), keys.front().timeScale,
							 keys.front().timeScale, true, usedW, usedS ) ) {
				return secondsToTick( seqSec + usedS );
			}
			remWall -= usedW;
			seqSec += usedS;
			segStart = keys.front().tick;
		}

		for ( size_t i = 0u; i + 1u < keys.size(); ++i ) {
			const int64_t k1t = keys[i + 1u].tick;
			if ( k1t <= segStart ) {
				continue;
			}
			const bool isStep = ( keys[i].interpMode == kCurveInterpStep );
			const double s0 = double( evaluateTimeScaleAtTick( sequenceIndex, segStart ) );
			const double s1 = isStep ? s0 : double( keys[i + 1u].timeScale );
			double usedW = 0.0;
			double usedS = 0.0;
			if ( advanceSeg( remWall, tickToSeconds( k1t - segStart ), s0, s1, isStep, usedW, usedS ) ) {
				return secondsToTick( seqSec + usedS );
			}
			remWall -= usedW;
			seqSec += usedS;
			segStart = k1t;
		}

		seqSec += remWall * std::max( double( keys.back().timeScale ), 1e-4 );
		return secondsToTick( seqSec );
	}

	// Pure stateless evaluation at exact tick (bit-exact forward/backward/random scrub parity, 0 allocs).
	[[nodiscard]] CameraFrameOutput evaluateAtTick( int64_t seqTick, float aspectRatio = 0.0f ) const noexcept {
		const float aspect = ( aspectRatio > 0.1f ) ? aspectRatio : optics_.defaultAspectRatio;
		return evaluateSequenceRecursive( 0u, seqTick, aspect, 0u );
	}

	// Deterministic scrub to targetTick firing crossed cues strictly once per crossing (0 allocs).
	[[nodiscard]] CameraFrameOutput scrubToTick( int64_t targetTick, std::span<FiredSequencerCue> outCues,
												 uint32_t& outCueCount, ScrubCuePolicy policy,
												 float aspectRatio = 0.0f ) noexcept {
		outCueCount = 0u;
		if ( !hasCursor_ ) {
			cursorTick_ = targetTick;
			wallTimeSec_ = sequenceTickToWallTimeSec( 0u, targetTick );
			hasCursor_ = true;
			return evaluateAtTick( targetTick, aspectRatio );
		}
		const int64_t prevTick = cursorTick_;
		if ( policy != kScrubCueSuppress && targetTick != prevTick ) {
			const bool forward = ( targetTick > prevTick );
			if ( forward || policy == kScrubCueBidirectional ) {
				collectCrossedCuesRecursive( 0u, prevTick, targetTick, 0LL, 0LL, 1.0, outCues, outCueCount,
											 0u );
			}
		}
		cursorTick_ = targetTick;
		wallTimeSec_ = sequenceTickToWallTimeSec( 0u, targetTick );
		return evaluateAtTick( targetTick, aspectRatio );
	}

	[[nodiscard]] CameraFrameOutput scrubToTick( int64_t targetTick, std::span<FiredSequencerCue> outCues,
												 uint32_t& outCueCount, float aspectRatio = 0.0f ) noexcept {
		return scrubToTick( targetTick, outCues, outCueCount, seqCfg_.defaultCuePolicy, aspectRatio );
	}

	// Advances playback by wall-clock dt using exact analytic time-dilation integration (0 allocs).
	[[nodiscard]] CameraFrameOutput stepWallTime( double dtWallSec, std::span<FiredSequencerCue> outCues,
												  uint32_t& outCueCount, float aspectRatio = 0.0f ) noexcept {
		const double safeDt = std::isfinite( dtWallSec ) ? dtWallSec : 0.0;
		const double nextWall = std::max( 0.0, wallTimeSec_ + safeDt );
		const int64_t nextTick = wallTimeSecToSequenceTick( 0u, nextWall );
		const CameraFrameOutput frame =
			scrubToTick( nextTick, outCues, outCueCount, seqCfg_.defaultCuePolicy, aspectRatio );
		wallTimeSec_ = nextWall;
		return frame;
	}

private:
	[[nodiscard]] static float computeCutBlendWeight( CameraCutBlendMode mode, double u ) noexcept {
		const float uf = static_cast<float>( std::clamp( u, 0.0, 1.0 ) );
		switch ( mode ) {
			case kCutBlendHardCut:
				return 1.0f;
			case kCutBlendLinear:
				return uf;
			case kCutBlendCubicSmoothstep:
				return detail::smoothstepCubic( uf );
			case kCutBlendQuinticC2:
				return detail::smootherstepQuintic( uf );
		}
		return 1.0f;
	}

	[[nodiscard]] CameraFrameOutput evaluateSequenceRecursive( uint32_t sequenceIndex, int64_t localTick,
															   float aspect, uint32_t depth ) const noexcept {
		if ( sequenceIndex >= sequences_.size() ) {
			return detail::buildCameraFrameFromQuat(
				simd_make_float3( 0.0f, 0.0f, 1.6f ), simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ), 45.0f,
				optics_.sensorWidthMm, optics_.defaultApertureFStop, optics_.defaultFocusDistanceM, 0.0f,
				optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraCinematicSequencer );
		}
		const SequenceAsset& seq = sequences_[sequenceIndex];

		// Highest-priority active sub-sequence clip takes precedence when nested within depth limit.
		if ( depth < limits_.maxSubSequenceDepth ) {
			for ( const SubSequenceClip& clip : seq.subSequences ) {
				if ( localTick >= clip.parentStartTick && localTick <= clip.parentEndTick ) {
					const int64_t childTick =
						clip.childOffsetTick +
						static_cast<int64_t>( std::llround(
							static_cast<double>( localTick - clip.parentStartTick ) * clip.timeScale ) );
					CameraFrameOutput subOut =
						evaluateSequenceRecursive( clip.subSequenceIndex, childTick, aspect, depth + 1u );
					subOut.flags |= kCameraFlagSubSequenceActive;
					return subOut;
				}
			}
		}

		// Evaluate active camera cut segment & optional blend-in from previous segment.
		if ( !seq.cutSegments.empty() ) {
			size_t activeIdx = 0u;
			bool found = false;
			for ( size_t i = 0u; i < seq.cutSegments.size(); ++i ) {
				if ( localTick >= seq.cutSegments[i].startTick && localTick <= seq.cutSegments[i].endTick ) {
					activeIdx = i;
					found = true;
				}
			}
			if ( !found ) {
				activeIdx = 0u;
				int64_t bestStartTick = std::numeric_limits<int64_t>::min();
				for ( size_t i = 0u; i < seq.cutSegments.size(); ++i ) {
					if ( seq.cutSegments[i].startTick <= localTick &&
						 seq.cutSegments[i].startTick >= bestStartTick ) {
						bestStartTick = seq.cutSegments[i].startTick;
						activeIdx = i;
					}
				}
			}
			const CameraCutSegment& cur = seq.cutSegments[activeIdx];
			const uint32_t curTrk = cur.cameraTrackIndex;
			const CameraFrameOutput curFrame =
				( curTrk < seq.cameraTracks.size() )
					? seq.cameraTracks[curTrk].evaluateAtTick(
						  localTick, seqCfg_.catmullRomAlpha, aspect, optics_.nearPlaneM, optics_.farPlaneM,
						  cur.shotId,
						  ( cur.blendMode == kCutBlendHardCut && localTick == cur.startTick )
							  ? kCameraFlagHardCut
							  : kCameraFlagNone )
					: detail::buildCameraFrameFromQuat(
						  simd_make_float3( 0.0f, 0.0f, 1.6f ), simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ),
						  45.0f, optics_.sensorWidthMm, optics_.defaultApertureFStop,
						  optics_.defaultFocusDistanceM, 0.0f, optics_.nearPlaneM, optics_.farPlaneM, aspect,
						  kGenreCameraCinematicSequencer, cur.shotId, kCameraFlagNone );

			if ( activeIdx > 0u && cur.blendInTicks > 0LL && cur.blendMode != kCutBlendHardCut &&
				 localTick >= cur.startTick && localTick < cur.startTick + cur.blendInTicks ) {
				const CameraCutSegment& prev = seq.cutSegments[activeIdx - 1u];
				if ( prev.cameraTrackIndex < seq.cameraTracks.size() ) {
					const CameraFrameOutput prevFrame = seq.cameraTracks[prev.cameraTrackIndex].evaluateAtTick(
						localTick, seqCfg_.catmullRomAlpha, aspect, optics_.nearPlaneM, optics_.farPlaneM,
						prev.shotId, kCameraFlagNone );
					const double u = static_cast<double>( localTick - cur.startTick ) /
									 static_cast<double>( cur.blendInTicks );
					const float w =
						computeCutBlendWeight( static_cast<CameraCutBlendMode>( cur.blendMode ), u );
					return detail::blendCameraFrames( prevFrame, curFrame, w, kGenreCameraCinematicSequencer,
													  cur.shotId, kCameraFlagNone );
				}
			}
			return curFrame;
		}

		// Fallback when no cut segments are authored: evaluate track 0 directly.
		if ( !seq.cameraTracks.empty() ) {
			return seq.cameraTracks[0].evaluateAtTick( localTick, seqCfg_.catmullRomAlpha, aspect,
													   optics_.nearPlaneM, optics_.farPlaneM, 0u,
													   kCameraFlagNone );
		}
		return detail::buildCameraFrameFromQuat(
			simd_make_float3( 0.0f, 0.0f, 1.6f ), simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f ), 45.0f,
			optics_.sensorWidthMm, optics_.defaultApertureFStop, optics_.defaultFocusDistanceM, 0.0f,
			optics_.nearPlaneM, optics_.farPlaneM, aspect, kGenreCameraCinematicSequencer );
	}

	void collectCrossedCuesRecursive( uint32_t sequenceIndex, int64_t prevLocalTick, int64_t nextLocalTick,
									  int64_t parentOriginTick, int64_t childOffsetTick, double parentRateScale,
									  std::span<FiredSequencerCue> outCues, uint32_t& outCueCount,
									  uint32_t depth ) const noexcept {
		if ( sequenceIndex >= sequences_.size() || prevLocalTick == nextLocalTick ) {
			return;
		}
		const SequenceAsset& seq = sequences_[sequenceIndex];
		const bool forward = ( nextLocalTick > prevLocalTick );

		auto toParentTick = [&]( int64_t childTick ) noexcept -> int64_t {
			if ( depth == 0u ) {
				return childTick;
			}
			return parentOriginTick +
				   static_cast<int64_t>( std::llround( static_cast<double>( childTick - childOffsetTick ) /
													   std::max( parentRateScale, 1e-6 ) ) );
		};

		if ( forward ) {
			for ( const SequencerCueKeyframe& cue : seq.cues ) {
				if ( cue.tick > prevLocalTick && cue.tick <= nextLocalTick ) {
					if ( outCueCount < outCues.size() ) {
						outCues[outCueCount++] = FiredSequencerCue{
							toParentTick( cue.tick ), cue.tick,	  sequenceIndex, cue.cueId, cue.kind,
							cue.payloadIndex,		  cue.param0, cue.param1,
						};
					}
				}
			}
		} else {
			for ( size_t idx = seq.cues.size(); idx > 0u; --idx ) {
				const SequencerCueKeyframe& cue = seq.cues[idx - 1u];
				if ( cue.tick < prevLocalTick && cue.tick >= nextLocalTick ) {
					if ( outCueCount < outCues.size() ) {
						outCues[outCueCount++] = FiredSequencerCue{
							toParentTick( cue.tick ), cue.tick,	  sequenceIndex, cue.cueId, cue.kind,
							cue.payloadIndex,		  cue.param0, cue.param1,
						};
					}
				}
			}
		}

		if ( depth < limits_.maxSubSequenceDepth ) {
			const int64_t spanLo = std::min( prevLocalTick, nextLocalTick );
			const int64_t spanHi = std::max( prevLocalTick, nextLocalTick );
			for ( const SubSequenceClip& clip : seq.subSequences ) {
				if ( clip.parentEndTick < spanLo || clip.parentStartTick > spanHi ) {
					continue;
				}
				const int64_t clampedPrev =
					std::clamp( prevLocalTick, clip.parentStartTick, clip.parentEndTick );
				const int64_t clampedNext =
					std::clamp( nextLocalTick, clip.parentStartTick, clip.parentEndTick );
				int64_t childPrev =
					clip.childOffsetTick +
					static_cast<int64_t>( std::llround(
						static_cast<double>( clampedPrev - clip.parentStartTick ) * clip.timeScale ) );
				const int64_t childNext =
					clip.childOffsetTick +
					static_cast<int64_t>( std::llround(
						static_cast<double>( clampedNext - clip.parentStartTick ) * clip.timeScale ) );
				if ( forward && prevLocalTick < clip.parentStartTick &&
					 nextLocalTick >= clip.parentStartTick ) {
					childPrev = clip.childOffsetTick - 1LL;
				} else if ( !forward && prevLocalTick > clip.parentEndTick &&
							nextLocalTick <= clip.parentEndTick ) {
					childPrev = childPrev + 1LL;
				}
				if ( childPrev == childNext ) {
					continue;
				}
				collectCrossedCuesRecursive( clip.subSequenceIndex, childPrev, childNext, clip.parentStartTick,
											 clip.childOffsetTick, clip.timeScale, outCues, outCueCount,
											 depth + 1u );
			}
		}
	}

	GenreCamerasAndFrontierCinematicsConfig::LimitsConfig limits_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	GenreCamerasAndFrontierCinematicsConfig::SequencerConfig seqCfg_{};
	std::vector<SequenceAsset> sequences_{};
	int64_t cursorTick_ = 0LL;
	double wallTimeSec_ = 0.0;
	bool hasCursor_ = false;
};

// ============================================================================
// 8. Automated Shot-Reverse-Shot Dialogue Cinematographer
//    Strictly enforces the 180-degree line of action across OTS, Two-Shot,
//    Close-Up, and Reaction-Shot inserts, cutting cleanly on speaker turn
//    cadence with zero steady-state allocations.
// ============================================================================
struct DialogueActorState {
	uint32_t actorId = 0u;
	simd_float3 headPositionM = simd_make_float3( 0.0f, 0.0f, 1.65f );
	simd_float3 forwardDir = simd_make_float3( 1.0f, 0.0f, 0.0f );
	float shoulderWidthM = 0.44f;
};

struct DialogueSceneState {
	DialogueActorState actorA{};
	DialogueActorState actorB{};
	uint32_t activeSpeakerId = 0u;
	float dramaticIntensity01 = 0.0f; // >= 0.75 favors Close-Up over OTS
	bool forceTwoShot = false;
	float aspectRatio = 1.7777778f;
};

class AutomatedDialogueDirector {
public:
	AutomatedDialogueDirector() = default;

	explicit AutomatedDialogueDirector( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		applyConfig( cfg );
	}

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) noexcept {
		cfg_ = cfg.dialogue;
		optics_ = cfg.optics;
		maxParticipants_ = std::max( cfg.limits.maxDialogueParticipants, 2u );
		lineSideSign_ = ( cfg_.preferredLineSideSign >= 0.0f ) ? 1.0f : -1.0f;
	}

	[[nodiscard]] uint32_t maxParticipants() const noexcept { return maxParticipants_; }

	// Computes signed horizontal perpendicular distance from line of action A -> B along locked side normal.
	// Positive value guarantees camera strictly remains on the committed 180-degree half-plane!
	[[nodiscard]] float signedLineOfActionDistanceM( simd_float3 cameraPosM, simd_float3 actorAHeadM,
													 simd_float3 actorBHeadM ) const noexcept {
		const simd_float2 axis = computeLineAxisXY( actorAHeadM, actorBHeadM );
		const simd_float2 sideNormal = simd_make_float2( -axis.y * lineSideSign_, axis.x * lineSideSign_ );
		const simd_float2 mid = simd_make_float2( 0.5f * ( actorAHeadM.x + actorBHeadM.x ),
												  0.5f * ( actorAHeadM.y + actorBHeadM.y ) );
		return ( cameraPosM.x - mid.x ) * sideNormal.x + ( cameraPosM.y - mid.y ) * sideNormal.y;
	}

	void beginConversation( const DialogueSceneState& initialState, simd_float3 initialCameraPosM ) noexcept {
		// Lock line-of-action side sign from initial camera placement (or config fallback if on-axis).
		const simd_float2 axis =
			computeLineAxisXY( initialState.actorA.headPositionM, initialState.actorB.headPositionM );
		const simd_float2 leftNormal = simd_make_float2( -axis.y, axis.x );
		const simd_float2 mid = simd_make_float2(
			0.5f * ( initialState.actorA.headPositionM.x + initialState.actorB.headPositionM.x ),
			0.5f * ( initialState.actorA.headPositionM.y + initialState.actorB.headPositionM.y ) );
		const float rawSide =
			( initialCameraPosM.x - mid.x ) * leftNormal.x + ( initialCameraPosM.y - mid.y ) * leftNormal.y;
		if ( std::abs( rawSide ) >= 0.05f ) {
			lineSideSign_ = ( rawSide >= 0.0f ) ? 1.0f : -1.0f;
		} else {
			lineSideSign_ = ( cfg_.preferredLineSideSign >= 0.0f ) ? 1.0f : -1.0f;
		}

		activeShot_ = kDialogueShotEstablishingTwoShot;
		activeSpeakerId_ = initialState.activeSpeakerId;
		pendingSpeakerId_ = initialState.activeSpeakerId;
		pendingTurnElapsedSec_ = 0.0f;
		hasPendingTurn_ = false;
		timeInCurrentShotSec_ = 0.0f;
		speakerMonologueSec_ = 0.0f;
		timeSinceLastReactionSec_ = 0.0f;
		cutCount_ = 0u;
		reactionShotCount_ = 0u;
		initialized_ = true;

		const float aspect =
			( initialState.aspectRatio > 0.1f ) ? initialState.aspectRatio : optics_.defaultAspectRatio;
		output_ = computeShotCamera( activeShot_, initialState.actorA, initialState.actorB, activeSpeakerId_,
									 aspect, kCameraFlagLineOfActionEnforced );
	}

	[[nodiscard]] const CameraFrameOutput& step( const DialogueSceneState& state, float dtSec ) noexcept {
		if ( !initialized_ ) {
			const simd_float2 axis =
				computeLineAxisXY( state.actorA.headPositionM, state.actorB.headPositionM );
			const simd_float2 sideN =
				simd_make_float2( -axis.y * cfg_.preferredLineSideSign, axis.x * cfg_.preferredLineSideSign );
			const simd_float3 mid = ( state.actorA.headPositionM + state.actorB.headPositionM ) * 0.5f;
			beginConversation( state, mid + simd_make_float3( sideN.x * 2.5f, sideN.y * 2.5f, 0.0f ) );
		}

		const float dt = std::clamp( std::isfinite( dtSec ) ? dtSec : 0.0f, 0.0f, 0.25f );
		const float aspect = ( state.aspectRatio > 0.1f ) ? state.aspectRatio : optics_.defaultAspectRatio;

		timeInCurrentShotSec_ += dt;
		speakerMonologueSec_ += dt;
		timeSinceLastReactionSec_ += dt;

		uint32_t frameFlags = kCameraFlagLineOfActionEnforced;
		auto triggerCut = [&]( DialogueShotType nextShot, uint32_t nextSpeaker ) noexcept {
			activeShot_ = nextShot;
			activeSpeakerId_ = nextSpeaker;
			timeInCurrentShotSec_ = 0.0f;
			++cutCount_;
			frameFlags |= kCameraFlagHardCut;
		};

		// Detect speaker turn change with natural reaction-beat delay.
		if ( state.activeSpeakerId != activeSpeakerId_ ) {
			if ( !hasPendingTurn_ || pendingSpeakerId_ != state.activeSpeakerId ) {
				hasPendingTurn_ = true;
				pendingSpeakerId_ = state.activeSpeakerId;
				pendingTurnElapsedSec_ = 0.0f;
			}
			pendingTurnElapsedSec_ += dt;
		} else {
			hasPendingTurn_ = false;
			pendingTurnElapsedSec_ = 0.0f;
		}

		const DialogueShotType desiredSpeakerShot =
			state.forceTwoShot
				? kDialogueShotMediumTwoShot
				: ( ( state.dramaticIntensity01 >= 0.75f ) ? kDialogueShotCloseUpSpeaker
														   : kDialogueShotOverTheShoulderSpeaker );

		if ( state.forceTwoShot && activeShot_ != kDialogueShotMediumTwoShot &&
			 activeShot_ != kDialogueShotEstablishingTwoShot && timeInCurrentShotSec_ >= cfg_.minShotHoldSec ) {
			triggerCut( kDialogueShotMediumTwoShot, state.activeSpeakerId );
		} else if ( hasPendingTurn_ && pendingTurnElapsedSec_ >= cfg_.turnCutDelaySec &&
					timeInCurrentShotSec_ >= cfg_.minShotHoldSec ) {
			hasPendingTurn_ = false;
			pendingTurnElapsedSec_ = 0.0f;
			speakerMonologueSec_ = 0.0f;
			timeSinceLastReactionSec_ = 0.0f;
			triggerCut( desiredSpeakerShot, state.activeSpeakerId );
		} else if ( activeShot_ == kDialogueShotEstablishingTwoShot &&
					timeInCurrentShotSec_ >= cfg_.minShotHoldSec && !state.forceTwoShot ) {
			triggerCut( desiredSpeakerShot, state.activeSpeakerId );
		} else if ( activeShot_ == kDialogueShotReactionListener &&
					timeInCurrentShotSec_ >= cfg_.reactionInsertDurationSec ) {
			timeSinceLastReactionSec_ = 0.0f;
			triggerCut( desiredSpeakerShot, activeSpeakerId_ );
		} else if ( activeShot_ != kDialogueShotReactionListener && !state.forceTwoShot &&
					timeInCurrentShotSec_ >= cfg_.minShotHoldSec &&
					timeSinceLastReactionSec_ >= cfg_.reactionInsertCadenceSec ) {
			++reactionShotCount_;
			timeSinceLastReactionSec_ = 0.0f;
			triggerCut( kDialogueShotReactionListener, activeSpeakerId_ );
		}

		output_ =
			computeShotCamera( activeShot_, state.actorA, state.actorB, activeSpeakerId_, aspect, frameFlags );
		return output_;
	}

	// Deterministic 180-degree-safe framing solver for OTS, Two-Shot, Close-Up & Reaction shots.
	[[nodiscard]] CameraFrameOutput
	computeShotCamera( DialogueShotType shot, const DialogueActorState& actorA,
					   const DialogueActorState& actorB, uint32_t speakerActorId, float aspectRatio,
					   uint32_t flags = kCameraFlagLineOfActionEnforced ) const noexcept {
		const bool speakerIsA = ( speakerActorId == actorA.actorId ) || ( speakerActorId != actorB.actorId );
		const DialogueActorState& speaker = speakerIsA ? actorA : actorB;
		const DialogueActorState& listener = speakerIsA ? actorB : actorA;

		// Canonical axis A -> B and locked 180-degree half-plane normal N_side.
		const simd_float2 axisAB = computeLineAxisXY( actorA.headPositionM, actorB.headPositionM );
		const simd_float2 sideN2 = simd_make_float2( -axisAB.y * lineSideSign_, axisAB.x * lineSideSign_ );
		const simd_float3 sideN3 = simd_make_float3( sideN2.x, sideN2.y, 0.0f );
		const simd_float3 mid = ( actorA.headPositionM + actorB.headPositionM ) * 0.5f;

		const simd_float3 listenerToSpeakerXY = detail::safeNormalize3(
			simd_make_float3( speaker.headPositionM.x - listener.headPositionM.x,
							  speaker.headPositionM.y - listener.headPositionM.y, 0.0f ),
			simd_make_float3( axisAB.x, axisAB.y, 0.0f ) );

		simd_float3 eyeM = mid + sideN3 * 2.5f;
		simd_float3 targetM = speaker.headPositionM;
		float focalMm = cfg_.otsFocalLengthMm;
		float aperture = cfg_.otsApertureFStop;

		switch ( shot ) {
			case kDialogueShotEstablishingTwoShot:
			case kDialogueShotMediumTwoShot: {
				const float actorSpanM =
					std::max( simd_length( actorB.headPositionM - actorA.headPositionM ), 0.6f );
				focalMm = cfg_.twoShotFocalLengthMm;
				aperture = cfg_.twoShotApertureFStop;
				const float vFovRad =
					detail::verticalFovDegFromFocalLengthMm( focalMm, optics_.sensorWidthMm, aspectRatio ) *
					kFrontierDegToRad;
				const float tanHalfH = std::max( std::tan( 0.5f * vFovRad ) * aspectRatio, 0.1f );
				const float scale = ( shot == kDialogueShotEstablishingTwoShot ) ? 1.25f : 1.0f;
				const float neededDist =
					std::max( ( 0.5f * actorSpanM * ( 1.0f + cfg_.twoShotMarginFraction ) * scale ) / tanHalfH,
							  cfg_.minLineOfActionMarginM + 1.2f );
				eyeM = mid + sideN3 * neededDist + simd_make_float3( 0.0f, 0.0f, cfg_.otsEyeOffsetM );
				targetM = mid;
				break;
			}
			case kDialogueShotOverTheShoulderSpeaker: {
				// Place behind listener's outer shoulder strictly on the committed sideN3 half-plane!
				const float sideOff = std::max( cfg_.otsSideOffsetM,
												0.5f * listener.shoulderWidthM + cfg_.minLineOfActionMarginM );
				eyeM = listener.headPositionM - listenerToSpeakerXY * cfg_.otsBackOffsetM + sideN3 * sideOff +
					   simd_make_float3( 0.0f, 0.0f, cfg_.otsEyeOffsetM );
				// Subtle lead room shifting aim slightly toward the listener side of speaker's gaze.
				const float sep = simd_length( speaker.headPositionM - listener.headPositionM );
				targetM = speaker.headPositionM -
						  listenerToSpeakerXY * ( cfg_.leadRoomFraction * std::min( sep, 2.0f ) );
				focalMm = cfg_.otsFocalLengthMm;
				aperture = cfg_.otsApertureFStop;
				break;
			}
			case kDialogueShotCloseUpSpeaker: {
				// Camera angled off the listener->speaker axis strictly into the committed sideN3 half-plane.
				const float offRad = cfg_.closeupAngleOffAxisDeg * kFrontierDegToRad;
				const simd_float3 backDir = detail::safeNormalize3(
					-listenerToSpeakerXY * std::cos( offRad ) + sideN3 * std::sin( offRad ), sideN3 );
				eyeM = speaker.headPositionM + backDir * cfg_.closeupDistanceM +
					   simd_make_float3( 0.0f, 0.0f, cfg_.otsEyeOffsetM * 0.5f );
				targetM = speaker.headPositionM;
				focalMm = cfg_.closeupFocalLengthMm;
				aperture = cfg_.closeupApertureFStop;
				break;
			}
			case kDialogueShotReactionListener: {
				// Reverse reaction angle onto the listener, strictly on the SAME sideN3 half-plane!
				const float offRad = cfg_.closeupAngleOffAxisDeg * kFrontierDegToRad;
				const simd_float3 speakerToListenerXY = -listenerToSpeakerXY;
				const simd_float3 backDir = detail::safeNormalize3(
					-speakerToListenerXY * std::cos( offRad ) + sideN3 * std::sin( offRad ), sideN3 );
				eyeM = listener.headPositionM + backDir * cfg_.closeupDistanceM +
					   simd_make_float3( 0.0f, 0.0f, cfg_.otsEyeOffsetM * 0.5f );
				targetM = listener.headPositionM;
				focalMm = cfg_.closeupFocalLengthMm;
				aperture = cfg_.closeupApertureFStop;
				break;
			}
		}

		// Hard mathematical 180-degree invariant projection: NEVER allow crossing the axis!
		const float signedDist =
			signedLineOfActionDistanceM( eyeM, actorA.headPositionM, actorB.headPositionM );
		if ( signedDist < cfg_.minLineOfActionMarginM ) {
			const float push = cfg_.minLineOfActionMarginM - signedDist;
			eyeM = eyeM + sideN3 * push;
		}

		const float vFovDeg =
			detail::verticalFovDegFromFocalLengthMm( focalMm, optics_.sensorWidthMm, aspectRatio );
		const float focusDistM = std::max( simd_length( targetM - eyeM ), 0.25f );
		return detail::buildCameraFrameLookAt(
			eyeM, targetM, vFovDeg, optics_.sensorWidthMm, aperture, focusDistM, 0.0f, optics_.nearPlaneM,
			optics_.farPlaneM, aspectRatio, kGenreCameraDialogueDirector, static_cast<uint32_t>( shot ),
			flags | kCameraFlagLineOfActionEnforced );
	}

	[[nodiscard]] const CameraFrameOutput& stepGroup( std::span<const DialogueActorState> participants,
													  uint32_t activeSpeakerId, uint32_t listenerActorId,
													  float dramaticIntensity01, bool forceTwoShot,
													  float aspectRatio, float dtSec ) noexcept {
		const size_t count = std::min( participants.size(), static_cast<size_t>( maxParticipants_ ) );
		if ( count == 0u ) {
			return output_;
		}
		DialogueSceneState scene{};
		scene.actorA = participants[0];
		scene.actorB = ( count > 1u ) ? participants[1] : participants[0];
		for ( size_t i = 0u; i < count; ++i ) {
			if ( participants[i].actorId == activeSpeakerId ) {
				scene.actorA = participants[i];
				break;
			}
		}
		bool foundListener = false;
		for ( size_t i = 0u; i < count; ++i ) {
			if ( participants[i].actorId == listenerActorId &&
				 participants[i].actorId != scene.actorA.actorId ) {
				scene.actorB = participants[i];
				foundListener = true;
				break;
			}
		}
		if ( !foundListener ) {
			for ( size_t i = 0u; i < count; ++i ) {
				if ( participants[i].actorId != scene.actorA.actorId ) {
					scene.actorB = participants[i];
					break;
				}
			}
		}
		scene.activeSpeakerId = scene.actorA.actorId;
		scene.dramaticIntensity01 = dramaticIntensity01;
		scene.forceTwoShot = forceTwoShot;
		scene.aspectRatio = aspectRatio;
		return step( scene, dtSec );
	}

	[[nodiscard]] DialogueShotType activeShot() const noexcept { return activeShot_; }
	[[nodiscard]] uint32_t activeSpeakerId() const noexcept { return activeSpeakerId_; }
	[[nodiscard]] float lockedLineSideSign() const noexcept { return lineSideSign_; }
	[[nodiscard]] uint32_t cutCount() const noexcept { return cutCount_; }
	[[nodiscard]] uint32_t reactionShotCount() const noexcept { return reactionShotCount_; }
	[[nodiscard]] float currentSpeakerMonologueSec() const noexcept { return speakerMonologueSec_; }
	[[nodiscard]] const CameraFrameOutput& currentOutput() const noexcept { return output_; }

private:
	[[nodiscard]] static simd_float2 computeLineAxisXY( simd_float3 a, simd_float3 b ) noexcept {
		return detail::safeNormalize2( simd_make_float2( b.x - a.x, b.y - a.y ),
									   simd_make_float2( 1.0f, 0.0f ) );
	}

	GenreCamerasAndFrontierCinematicsConfig::DialogueDirectorConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	uint32_t maxParticipants_ = 8u;
	float lineSideSign_ = 1.0f;
	DialogueShotType activeShot_ = kDialogueShotEstablishingTwoShot;
	uint32_t activeSpeakerId_ = 0u;
	uint32_t pendingSpeakerId_ = 0u;
	float pendingTurnElapsedSec_ = 0.0f;
	bool hasPendingTurn_ = false;
	float timeInCurrentShotSec_ = 0.0f;
	float speakerMonologueSec_ = 0.0f;
	float timeSinceLastReactionSec_ = 0.0f;
	uint32_t cutCount_ = 0u;
	uint32_t reactionShotCount_ = 0u;
	bool initialized_ = false;
	CameraFrameOutput output_{};
};

// ============================================================================
// 9. Zero-Alloc Live Take Recorder
//    Captures live gameplay camera / actor transforms into deterministic
//    replayable NonlinearCinematicSequencer tracks with zero heap allocations.
// ============================================================================
class LiveTakeRecorder {
public:
	LiveTakeRecorder() = default;

	explicit LiveTakeRecorder( const GenreCamerasAndFrontierCinematicsConfig& cfg ) { applyConfig( cfg ); }

	void applyConfig( const GenreCamerasAndFrontierCinematicsConfig& cfg ) {
		cfg_ = cfg.takeRecorder;
		optics_ = cfg.optics;
		reserve( cfg.limits.maxTakeSamples, cfg.limits.maxTakeTracks );
	}

	void reserve( uint32_t maxSamples, uint32_t maxTracks = 16u ) {
		maxSamples_ = std::max( maxSamples, 2u );
		maxTracks_ = std::max( maxTracks, 1u );
		samples_.clear();
		sensorWidthsMm_.clear();
		samples_.reserve( maxSamples_ );
		sensorWidthsMm_.reserve( maxSamples_ );
		recordedTrackActorIds_.clear();
		recordedTrackActorIds_.reserve( maxTracks_ );
	}

	void beginTake( int64_t startTick = 0LL ) noexcept {
		samples_.clear();
		sensorWidthsMm_.clear();
		recordedTrackActorIds_.clear();
		takeStartTick_ = startTick;
		lastRecordedTick_ = std::numeric_limits<int64_t>::min();
		recording_ = true;
		droppedSamples_ = 0u;
	}

	void endTake() noexcept { recording_ = false; }

	[[nodiscard]] bool isRecording() const noexcept { return recording_; }
	[[nodiscard]] size_t sampleCount() const noexcept { return samples_.size(); }
	[[nodiscard]] uint32_t droppedSampleCount() const noexcept { return droppedSamples_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return maxSamples_; }
	[[nodiscard]] uint32_t maxTracks() const noexcept { return maxTracks_; }
	[[nodiscard]] size_t recordedTrackCount() const noexcept { return recordedTrackActorIds_.size(); }
	[[nodiscard]] uint32_t sampleRateHz() const noexcept { return std::max( cfg_.sampleRateHz, 1u ); }
	[[nodiscard]] int64_t samplePeriodTicks() const noexcept {
		return frameToTick( 1LL, std::max( cfg_.sampleRateHz, 1u ), 1u );
	}
	[[nodiscard]] int64_t lastRecordedTick() const noexcept { return lastRecordedTick_; }

	// Zero-allocation live capture.
	[[nodiscard]] bool recordSample( TakeRecordedSample sample ) noexcept {
		return recordWithGate( sample, optics_.sensorWidthMm );
	}

private:
	[[nodiscard]] bool recordWithGate( TakeRecordedSample sample, float sensorWidthMm ) noexcept {
		if ( !recording_ ) {
			return false;
		}
		// Every baked time is a non-negative, representable int64 offset.
		if ( sample.tick < takeStartTick_ ||
			 static_cast<uint64_t>( sample.tick ) - static_cast<uint64_t>( takeStartTick_ ) >
				 static_cast<uint64_t>( std::numeric_limits<int64_t>::max() ) ||
			 !std::isfinite( sensorWidthMm ) || sensorWidthMm <= 0.f ) {
			++droppedSamples_;
			return false;
		}
		bool knownTrack = false;
		for ( uint32_t id : recordedTrackActorIds_ ) {
			if ( id == sample.actorId ) {
				knownTrack = true;
				break;
			}
		}
		if ( !knownTrack ) {
			const size_t trackCap = std::min<size_t>( maxTracks_, recordedTrackActorIds_.capacity() );
			if ( recordedTrackActorIds_.size() >= trackCap ) {
				++droppedSamples_;
				return false;
			}
		}
		sample.quatXyzw = detail::safeNormalizeQuat( simd_quaternion( sample.quatXyzw ) ).vector;

		// Enforce configured sampleRateHz and optional deduplication against previous sample on same track.
		if ( knownTrack && !samples_.empty() ) {
			const int64_t minPeriodTicks = samplePeriodTicks();
			for ( size_t i = samples_.size(); i > 0u; --i ) {
				const TakeRecordedSample& prev = samples_[i - 1u];
				if ( prev.actorId == sample.actorId ) {
					if ( sample.tick < prev.tick ) {
						++droppedSamples_;
						return false;
					}
					// Coalesce multiple updates at the same instant. A cut must never
					// blend across the sampling interval or the deduplication band.
					if ( sample.tick == prev.tick ) {
						sample.flags |= prev.flags & kCameraFlagHardCut;
						samples_[i - 1u] = sample;
						sensorWidthsMm_[i - 1u] = sensorWidthMm;
						return true;
					}
					if ( sample.flags & kCameraFlagHardCut )
						break;
					if ( minPeriodTicks > 0LL &&
						 static_cast<uint64_t>( sample.tick ) - static_cast<uint64_t>( prev.tick ) <
							 static_cast<uint64_t>( minPeriodTicks ) ) {
						return true;
					}
					if ( cfg_.positionDedupEpsilonM > 0.0f || cfg_.rotationDedupEpsilonRad > 0.0f ) {
						const simd_float3 dp = simd_make_float3( sample.posAndFov.x - prev.posAndFov.x,
																 sample.posAndFov.y - prev.posAndFov.y,
																 sample.posAndFov.z - prev.posAndFov.z );
						const float qDot =
							std::min( 1.0f, std::abs( simd_dot( sample.quatXyzw, prev.quatXyzw ) ) );
						const float dAng = 2.0f * std::acos( qDot );
						if ( simd_length( dp ) <= cfg_.positionDedupEpsilonM &&
							 dAng <= cfg_.rotationDedupEpsilonRad && sample.posAndFov.w == prev.posAndFov.w &&
							 sample.flags == prev.flags && sensorWidthsMm_[i - 1u] == sensorWidthMm &&
							 simd_all( sample.focalApertureFocusRoll == prev.focalApertureFocusRoll ) ) {
							return true;
						}
					}
					break;
				}
			}
		}
		if ( samples_.size() >= maxSamples_ || samples_.size() >= samples_.capacity() ||
			 sensorWidthsMm_.size() >= sensorWidthsMm_.capacity() ) {
			++droppedSamples_;
			return false;
		}
		if ( !knownTrack ) {
			recordedTrackActorIds_.push_back( sample.actorId );
		}
		samples_.push_back( sample );
		sensorWidthsMm_.push_back( sensorWidthMm );
		lastRecordedTick_ = std::max( lastRecordedTick_, sample.tick );
		return true;
	}

public:
	[[nodiscard]] bool recordCameraFrame( int64_t tick, uint32_t actorId,
										  const CameraFrameOutput& frame ) noexcept {
		TakeRecordedSample s{};
		s.tick = tick;
		s.actorId = actorId;
		s.flags = frame.flags;
		s.posAndFov = frame.positionAndFov;
		s.quatXyzw = frame.rotationQuat;
		s.focalApertureFocusRoll = simd_make_float4( frame.focalLengthMm(), frame.apertureFStop(),
													 frame.focusDistanceM(), frame.rollRad() );
		return recordWithGate( s, frame.sensorWidthMm() );
	}

	// Zero-allocation bake into a pre-reserved TransformLensTrack for deterministic replay.
	[[nodiscard]] uint32_t bakeToTransformLensTrack( uint32_t actorId, TransformLensTrack& outTrack,
													 CurveInterpMode interpMode ) const noexcept {
		outTrack.clear();
		uint32_t written = 0u;
		for ( size_t i = 0; i < samples_.size(); ++i ) {
			const auto& s = samples_[i];
			if ( s.actorId != actorId ) {
				continue;
			}
			TransformLensKeyframe kf{};
			kf.tick = s.tick - takeStartTick_;
			kf.interpMode = static_cast<uint32_t>( interpMode );
			kf.flags = s.flags;
			kf.posAndFov = s.posAndFov;
			kf.quatXyzw = s.quatXyzw;
			kf.inTangentAndFocal = simd_make_float4( 0.0f, 0.0f, 0.0f, s.focalApertureFocusRoll.x );
			kf.outTangentAndAperture = simd_make_float4( 0.0f, 0.0f, 0.0f, s.focalApertureFocusRoll.y );
			kf.focusRollSensorPad = simd_make_float4( s.focalApertureFocusRoll.z, s.focalApertureFocusRoll.w,
													  sensorWidthsMm_[i], 0.0f );
			if ( !outTrack.appendSortedNoAlloc( kf ) ) {
				break;
			}
			++written;
		}
		return written;
	}

	[[nodiscard]] uint32_t bakeToTransformLensTrack( uint32_t actorId,
													 TransformLensTrack& outTrack ) const noexcept {
		return bakeToTransformLensTrack( actorId, outTrack, cfg_.defaultBakeInterp );
	}

	[[nodiscard]] std::span<const TakeRecordedSample> recordedSamples() const noexcept { return samples_; }

private:
	GenreCamerasAndFrontierCinematicsConfig::TakeRecorderConfig cfg_{};
	GenreCamerasAndFrontierCinematicsConfig::OpticsDefaultsConfig optics_{};
	uint32_t maxSamples_ = 16384u;
	uint32_t maxTracks_ = 16u;
	int64_t takeStartTick_ = 0LL;
	int64_t lastRecordedTick_ = 0LL;
	bool recording_ = false;
	uint32_t droppedSamples_ = 0u;
	std::vector<uint32_t> recordedTrackActorIds_{};
	std::vector<TakeRecordedSample> samples_{};
	// Keep the public 64-byte record format, including the actor and flags.
	std::vector<float> sensorWidthsMm_{};
};

// ============================================================================
// Opt-In Zero-Cost Frontier Suite Controller
// Performs zero CPU work and zero allocations when activeKind == kGenreCameraNone.
// ============================================================================
struct GenreCameraAndCinematicSuite {
	GenreCameraKind activeKind = kGenreCameraNone;
	SideScroller25DRig* sideScroller = nullptr;
	IsometricRtsRig* isometricRts = nullptr;
	TopDownTwinStickRig* twinStick = nullptr;
	DynamicSplitScreenSolver* splitScreen = nullptr;
	VehicleCameraRig* vehicle = nullptr;
	PhotoModeStudioRig* photoMode = nullptr;
	NonlinearCinematicSequencer* sequencer = nullptr;
	AutomatedDialogueDirector* dialogueDirector = nullptr;
	LiveTakeRecorder* takeRecorder = nullptr;

	[[nodiscard]] bool isEnabled() const noexcept { return activeKind != kGenreCameraNone; }

	[[nodiscard]] bool tryGetActiveOutput( CameraFrameOutput& outFrame ) const noexcept {
		switch ( activeKind ) {
			case kGenreCameraNone:
				return false;
			case kGenreCameraSideScroller25D:
				if ( sideScroller ) {
					outFrame = sideScroller->currentOutput();
					return true;
				}
				return false;
			case kGenreCameraIsometricRts:
				if ( isometricRts ) {
					outFrame = isometricRts->currentOutput();
					return true;
				}
				return false;
			case kGenreCameraTopDownTwinStick:
				if ( twinStick ) {
					outFrame = twinStick->currentOutput();
					return true;
				}
				return false;
			case kGenreCameraDynamicSplitScreen:
				if ( splitScreen ) {
					outFrame = splitScreen->currentUniforms().slices[0].camera;
					return true;
				}
				return false;
			case kGenreCameraVehicleRig:
				if ( vehicle ) {
					outFrame = vehicle->currentOutput();
					return true;
				}
				return false;
			case kGenreCameraPhotoModeStudio:
				if ( photoMode ) {
					outFrame = photoMode->currentOutput();
					return true;
				}
				return false;
			case kGenreCameraCinematicSequencer:
				if ( sequencer ) {
					outFrame = sequencer->evaluateAtTick( sequencer->currentTick() );
					return true;
				}
				return false;
			case kGenreCameraDialogueDirector:
				if ( dialogueDirector ) {
					outFrame = dialogueDirector->currentOutput();
					return true;
				}
				return false;
		}
		return false;
	}
};

} // namespace engine::camera::frontier
