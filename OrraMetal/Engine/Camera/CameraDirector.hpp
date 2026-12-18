#pragma once

#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Camera/PhysicalLens.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <simd/simd.h>
#include <span>
#include <string_view>
#include <vector>

namespace engine::camera {

// ============================================================================
// Blendable Priority Camera Stack, Procedural Trauma/Recoil Shake &
// Deterministic Multi-Track Cinematic Sequencer
//
// Coordinate conventions (exact OrraMetal parity):
//  - Right-handed Z-up (+Z up, +X forward, centimetre units)
//  - Camera local basis: +X right, +Y up, +Z forward (matches GpuVisibility.hpp)
//  - Reversed-Z perspective projection: near -> 1.0, far -> 0.0
//  - Zero per-frame heap allocations on steady-state camera & sequencer updates
// ============================================================================

inline constexpr float kCamPi = 3.14159265358979323846f;
inline constexpr uint32_t kMaxCameraLayers = 16u;
inline constexpr uint32_t kInvalidCameraLayer = UINT32_MAX;

// Typed EventBus cue emitted by the Deterministic Cinematic Sequencer.
struct CinematicCueEvent {
	static constexpr size_t kRingCapacity = 128;
	uint32_t sequenceId = 0u;
	uint32_t cueId = 0u;
	uint32_t frameIndex = 0u;
	float param0 = 0.0f;
	float param1 = 0.0f;
	float timeSec = 0.0f;
};

// Physically parameterized cinema lens (directly drives PostProcess CoC & FOV).
struct CameraLens {
	float focalLengthMm = 35.0f;	// 35 mm cinema prime (e.g. 24..85 mm)
	float sensorWidthMm = 36.0f;	// Full-frame 35 mm sensor gate
	float apertureFStop = 2.8f;		// Physical f-number (f/1.4 .. f/16)
	float focusDistanceCm = 350.0f; // Physical focus plane distance (cm)
	float nearPlaneCm = 2.0f;
	float farPlaneCm = 100000.0f;

	float horizontalFocalScale() const noexcept {
		return ( 2.0f * std::max( focalLengthMm, 1.0f ) ) / std::max( sensorWidthMm, 1.0f );
	}

	float horizontalFovRad() const noexcept {
		return 2.0f * std::atan( std::max( sensorWidthMm, 1.0f ) / ( 2.0f * std::max( focalLengthMm, 1.0f ) ) );
	}

	float verticalFovRad( float aspect ) const noexcept {
		const float safeAspect = std::max( aspect, 0.1f );
		return 2.0f * std::atan( std::tan( 0.5f * horizontalFovRad() ) / safeAspect );
	}

	// Exact thin-lens Circle of Confusion radius in pixels at target depth (cm).
	float circleOfConfusionRadiusPx( float depthCm, uint32_t viewportWidthPx ) const noexcept {
		const float depthMm = std::max( depthCm * 10.0f, 10.0f );
		const float focusMm = std::max( focusDistanceCm * 10.0f, focalLengthMm + 10.0f );
		const float f = std::max( focalLengthMm, 1.0f );
		const float apertureMm = f / std::max( apertureFStop, 0.7f );
		const float cocMm = apertureMm * ( f / ( focusMm - f ) ) * ( std::abs( depthMm - focusMm ) / depthMm );
		const float pxPerMm = static_cast<float>( viewportWidthPx ) / std::max( sensorWidthMm, 1.0f );
		return cocMm * pxPerMm * 0.5f;
	}

	[[nodiscard]] PhysicalLensState toPhysicalLens( const PhysicalLensState& base = {} ) const noexcept {
		PhysicalLensState out = base;
		out.sensor.widthMm = std::max( sensorWidthMm, 4.0f );
		out.focalLengthMm = std::clamp( focalLengthMm, kLensMinFocalMm, kLensMaxFocalMm );
		out.targetFocalMm = out.focalLengthMm;
		out.apertureFStop = std::clamp( apertureFStop, 0.7f, 64.0f );
		out.focusDistanceM = std::max( focusDistanceCm * 0.01f, 0.1f );
		out.nearPlaneCm = nearPlaneCm;
		out.farPlaneCm = farPlaneCm;
		return out;
	}

	[[nodiscard]] static CameraLens fromPhysicalLens( const PhysicalLensState& phys ) noexcept {
		return CameraLens{ phys.effectiveFocalMm(), phys.effectiveSensorWidthMm(),
						   phys.apertureFStop,		phys.focusDistanceM * 100.0f,
						   phys.nearPlaneCm,		phys.farPlaneCm };
	}
};

inline CameraLens lerpLens( const CameraLens& a, const CameraLens& b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	CameraLens out{};
	out.focalLengthMm = a.focalLengthMm + ( b.focalLengthMm - a.focalLengthMm ) * u;
	out.sensorWidthMm = a.sensorWidthMm + ( b.sensorWidthMm - a.sensorWidthMm ) * u;
	out.apertureFStop = a.apertureFStop + ( b.apertureFStop - a.apertureFStop ) * u;
	out.focusDistanceCm = a.focusDistanceCm + ( b.focusDistanceCm - a.focusDistanceCm ) * u;
	out.nearPlaneCm = a.nearPlaneCm + ( b.nearPlaneCm - a.nearPlaneCm ) * u;
	out.farPlaneCm = a.farPlaneCm + ( b.farPlaneCm - a.farPlaneCm ) * u;
	return out;
}

// ============================================================================
// Quaternion & Critically-Damped Spring Math Helpers
// ============================================================================
namespace detail {

inline void stepCriticallyDampedSpring( float& value, float& velocity, float target, float omega,
										float dt ) noexcept {
	if ( dt <= 0.0f ) {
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
	float vx = value.x, vy = value.y, vz = value.z;
	float dx = velocity.x, dy = velocity.y, dz = velocity.z;
	stepCriticallyDampedSpring( vx, dx, target.x, omega, dt );
	stepCriticallyDampedSpring( vy, dy, target.y, omega, dt );
	stepCriticallyDampedSpring( vz, dz, target.z, omega, dt );
	value = simd_float3{ vx, vy, vz };
	velocity = simd_float3{ dx, dy, dz };
}

inline float smoothstepCubic( float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	return u * u * ( 3.0f - 2.0f * u );
}

inline simd_quatf alignHemisphere( simd_quatf ref, simd_quatf q ) noexcept {
	const float d = simd_dot( ref.vector, q.vector );
	return ( d < 0.0f ) ? simd_quaternion( -q.vector ) : q;
}

inline simd_quatf quatLog( simd_quatf q ) noexcept {
	const simd_quatf nq = simd_normalize( q );
	const simd_float3 v = simd_float3{ nq.vector.x, nq.vector.y, nq.vector.z };
	const float vLen = simd_length( v );
	const float w = std::clamp( nq.vector.w, -1.0f, 1.0f );
	if ( vLen < 1e-6f ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	const float theta = std::atan2( vLen, w );
	const simd_float3 scaled = v * ( theta / vLen );
	return simd_quaternion( scaled.x, scaled.y, scaled.z, 0.0f );
}

inline simd_quatf quatExp( simd_quatf q ) noexcept {
	const simd_float3 v = simd_float3{ q.vector.x, q.vector.y, q.vector.z };
	const float theta = simd_length( v );
	if ( theta < 1e-6f ) {
		return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	}
	const float s = std::sin( theta ) / theta;
	const float c = std::cos( theta );
	return simd_normalize( simd_quaternion( v.x * s, v.y * s, v.z * s, c ) );
}

// Shoemake SQUAD tangent control quaternion at keyframe q1 given neighbors q0, q2.
inline simd_quatf squadIntermediate( simd_quatf q0, simd_quatf q1, simd_quatf q2 ) noexcept {
	const simd_quatf a0 = alignHemisphere( q1, q0 );
	const simd_quatf a2 = alignHemisphere( q1, q2 );
	const simd_quatf invQ1 = simd_inverse( q1 );
	const simd_quatf l1 = quatLog( simd_mul( invQ1, a2 ) );
	const simd_quatf l0 = quatLog( simd_mul( invQ1, a0 ) );
	const simd_float4 avg = -0.25f * ( l1.vector + l0.vector );
	return simd_normalize( simd_mul( q1, quatExp( simd_quaternion( avg ) ) ) );
}

inline simd_quatf squadInterpolate( simd_quatf q0, simd_quatf q1, simd_quatf s0, simd_quatf s1,
									float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	const simd_quatf a = simd_slerp( q0, alignHemisphere( q0, q1 ), u );
	const simd_quatf b = simd_slerp( s0, alignHemisphere( s0, s1 ), u );
	return simd_normalize( simd_slerp( a, alignHemisphere( a, b ), 2.0f * u * ( 1.0f - u ) ) );
}

// Deterministic 1D smooth gradient noise for low-nausea organic trauma shake.
inline float gradientNoise1D( float x, uint32_t seed ) noexcept {
	const float xf = std::floor( x );
	const int32_t i0 = static_cast<int32_t>( xf );
	const int32_t i1 = i0 + 1;
	const float f = x - xf;
	const float u = f * f * f * ( f * ( f * 6.0f - 15.0f ) + 10.0f ); // quintic C2 fade

	auto grad = [&]( int32_t idx ) noexcept -> float {
		uint32_t h = static_cast<uint32_t>( idx ) * 747796405u ^ ( seed * 2891336453u );
		h = ( ( h >> ( ( h >> 28u ) + 4u ) ) ^ h ) * 277803737u;
		h = ( h >> 22u ) ^ h;
		return ( static_cast<float>( h & 0x00ffffffu ) * ( 2.0f / 16777216.0f ) ) - 1.0f;
	};

	const float g0 = grad( i0 ) * f;
	const float g1 = grad( i1 ) * ( f - 1.0f );
	return ( g0 + ( g1 - g0 ) * u ) * 2.0f;
}

} // namespace detail

// ============================================================================
// CameraPose: World Position, Orientation Quaternion, Physical Lens & Matrices
// ============================================================================
struct CameraPose {
	simd_float3 positionCm{ 0.0f, 0.0f, 150.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	CameraLens lens{};

	simd_float3 right() const noexcept { return simd_act( rotation, simd_float3{ 1.0f, 0.0f, 0.0f } ); }
	simd_float3 up() const noexcept { return simd_act( rotation, simd_float3{ 0.0f, 1.0f, 0.0f } ); }
	simd_float3 forward() const noexcept { return simd_act( rotation, simd_float3{ 0.0f, 0.0f, 1.0f } ); }

	static simd_quatf lookRotation( simd_float3 eyeCm, simd_float3 targetCm, float rollRad = 0.0f ) noexcept {
		simd_float3 delta = targetCm - eyeCm;
		const float len = simd_length( delta );
		const simd_float3 f = ( len > 1e-5f ) ? ( delta / len ) : simd_float3{ 1.0f, 0.0f, 0.0f };
		const simd_float3 upHint =
			( std::abs( f.z ) > 0.9995f ) ? simd_float3{ 0.0f, 1.0f, 0.0f } : simd_float3{ 0.0f, 0.0f, 1.0f };
		const simd_float3 r = simd_normalize( simd_cross( upHint, f ) );
		const simd_float3 u = simd_cross( f, r );
		const simd_float3x3 basis = simd_matrix( r, u, f );
		simd_quatf q = simd_normalize( simd_quaternion( basis ) );
		if ( std::abs( rollRad ) > 1e-6f ) {
			const simd_quatf rollQ = simd_quaternion( rollRad, simd_float3{ 0.0f, 0.0f, 1.0f } );
			q = simd_normalize( simd_mul( q, rollQ ) );
		}
		return q;
	}

	static CameraPose lookAt( simd_float3 eyeCm, simd_float3 targetCm, const CameraLens& lens = {},
							  float rollRad = 0.0f ) noexcept {
		CameraPose p{};
		p.positionCm = eyeCm;
		p.rotation = lookRotation( eyeCm, targetCm, rollRad );
		p.lens = lens;
		return p;
	}

	// Exact OrraMetal view matrix (rows: right, up, forward).
	simd_float4x4 viewMatrix() const noexcept {
		const simd_float3 r = right();
		const simd_float3 u = up();
		const simd_float3 f = forward();
		return simd_transpose( simd_matrix( simd_make_float4( r, -simd_dot( r, positionCm ) ),
											simd_make_float4( u, -simd_dot( u, positionCm ) ),
											simd_make_float4( f, -simd_dot( f, positionCm ) ),
											simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f } ) );
	}

	// Exact OrraMetal reversed-Z projection matrix (near -> 1.0, far -> 0.0).
	simd_float4x4 reversedZProjMatrix( float aspect ) const noexcept {
		const float scale = lens.horizontalFocalScale();
		const float safeAspect = std::max( aspect, 0.1f );
		const float nearCm = std::max( lens.nearPlaneCm, 0.1f );
		const float farCm = std::max( lens.farPlaneCm, nearCm + 1.0f );
		const float q = -nearCm / ( farCm - nearCm );
		return simd_matrix( simd_float4{ scale, 0.0f, 0.0f, 0.0f },
							simd_float4{ 0.0f, scale * safeAspect, 0.0f, 0.0f },
							simd_float4{ 0.0f, 0.0f, q, 1.0f }, simd_float4{ 0.0f, 0.0f, -farCm * q, 0.0f } );
	}

	simd_float4x4 viewProjMatrix( float aspect ) const noexcept {
		return simd_mul( reversedZProjMatrix( aspect ), viewMatrix() );
	}
};

inline CameraPose blendCameraPose( const CameraPose& a, const CameraPose& b, float t ) noexcept {
	const float u = std::clamp( t, 0.0f, 1.0f );
	CameraPose out{};
	out.positionCm = a.positionCm + ( b.positionCm - a.positionCm ) * u;
	out.rotation =
		simd_normalize( simd_slerp( a.rotation, detail::alignHemisphere( a.rotation, b.rotation ), u ) );
	out.lens = lerpLens( a.lens, b.lens, u );
	return out;
}

// ============================================================================
// Collision Ray/Sphere-Cast Callback Interface (Zero-Allocation Function Ptr)
// ============================================================================
struct CameraCollisionQuery {
	using CastFn = bool ( * )( const void* ctx, simd_float3 originCm, simd_float3 unitDir, float maxDistCm,
							   float& outHitDistCm ) noexcept;
	CastFn cast = nullptr;
	const void* context = nullptr;

	bool raycast( simd_float3 originCm, simd_float3 unitDir, float maxDistCm,
				  float& outHitDistCm ) const noexcept {
		if ( cast == nullptr ) {
			return false;
		}
		return cast( context, originCm, unitDir, maxDistCm, outHitDistCm );
	}
};

// ============================================================================
// Camera Layer Controllers (SpringArm, CombatLockOn, AimOverShoulder)
// ============================================================================
struct FollowSpringArmRig {
	float desiredArmLengthCm = 320.0f;
	float minArmLengthCm = 45.0f;
	float probeRadiusCm = 18.0f;
	float pivotHeightCm = 145.0f;
	float shoulderRightCm = 28.0f;
	float yawRad = 0.0f;
	float pitchRad = -0.18f;
	float followOmega = 14.0f;	   // Critically-damped pivot tracking frequency
	float armRecoverOmega = 10.0f; // Smooth pull-out recovery when obstacle clears
	CameraLens lens{ 35.0f, 36.0f, 2.8f, 320.0f, 2.0f, 100000.0f };

	// Internal persistent spring state
	simd_float3 smoothedPivotCm{ 0.0f, 0.0f, 145.0f };
	simd_float3 pivotVelCm{ 0.0f, 0.0f, 0.0f };
	float currentArmLengthCm = 320.0f;
	float armVelCm = 0.0f;
	bool initialized = false;

	void reset( simd_float3 playerPosCm ) noexcept {
		smoothedPivotCm = playerPosCm + simd_float3{ 0.0f, 0.0f, pivotHeightCm };
		pivotVelCm = simd_float3{ 0.0f, 0.0f, 0.0f };
		currentArmLengthCm = desiredArmLengthCm;
		armVelCm = 0.0f;
		initialized = true;
	}

	CameraPose evaluate( simd_float3 playerPosCm, float dtSec,
						 const CameraCollisionQuery& collision ) noexcept {
		const simd_float3 targetPivot = playerPosCm + simd_float3{ 0.0f, 0.0f, pivotHeightCm };
		if ( !initialized ) {
			reset( playerPosCm );
		} else {
			detail::stepCriticallyDampedSpring3( smoothedPivotCm, pivotVelCm, targetPivot, followOmega, dtSec );
		}

		const float cp = std::cos( pitchRad );
		const float sp = std::sin( pitchRad );
		const float cy = std::cos( yawRad );
		const float sy = std::sin( yawRad );

		// Forward view direction in Z-up (+X at yaw=0, +Y at yaw=pi/2)
		const simd_float3 lookDir = simd_normalize( simd_float3{ cp * cy, cp * sy, sp } );
		const simd_float3 upHint = ( std::abs( lookDir.z ) > 0.9995f ) ? simd_float3{ 0.0f, 1.0f, 0.0f }
																	   : simd_float3{ 0.0f, 0.0f, 1.0f };
		const simd_float3 rightDir = simd_normalize( simd_cross( upHint, lookDir ) );
		const simd_float3 armDir = -lookDir;

		const simd_float3 shoulderPivot = smoothedPivotCm + rightDir * shoulderRightCm;

		// Collision test from pivot outward along armDir: immediate pull-in prevents ANY wall clipping!
		float allowedLength = desiredArmLengthCm;
		float hitDist = desiredArmLengthCm;
		if ( collision.raycast( shoulderPivot, armDir, desiredArmLengthCm + probeRadiusCm, hitDist ) ) {
			allowedLength = std::clamp( hitDist - probeRadiusCm, 0.0f, desiredArmLengthCm );
		}

		if ( allowedLength < currentArmLengthCm ) {
			// Instant collision pull-in (zero frame of geometry clipping!)
			currentArmLengthCm = allowedLength;
			armVelCm = 0.0f;
		} else {
			// Critically-damped smooth arm extension back to desired length
			detail::stepCriticallyDampedSpring( currentArmLengthCm, armVelCm, allowedLength, armRecoverOmega,
												dtSec );
		}

		const simd_float3 eye = shoulderPivot + armDir * currentArmLengthCm;
		CameraLens outLens = lens;
		outLens.focusDistanceCm = currentArmLengthCm;
		return CameraPose::lookAt( eye, shoulderPivot + lookDir * 250.0f, outLens );
	}
};

struct CombatLockOnRig {
	float baseArmLengthCm = 340.0f;
	float maxArmLengthCm = 520.0f;
	float cameraHeightOffsetCm = 185.0f;
	float ruleOfThirdsRightCm = 65.0f; // Places player near left/lower third, target near upper/right third
	float probeRadiusCm = 18.0f;
	CameraLens lens{ 32.0f, 36.0f, 2.8f, 400.0f, 2.0f, 100000.0f };

	CameraPose evaluate( simd_float3 playerPosCm, simd_float3 targetPosCm,
						 const CameraCollisionQuery& collision ) const noexcept {
		const simd_float3 playerFocus = playerPosCm + simd_float3{ 0.0f, 0.0f, 130.0f };
		const simd_float3 targetFocus = targetPosCm + simd_float3{ 0.0f, 0.0f, 135.0f };
		simd_float3 toTarget = targetFocus - playerFocus;
		const float dist = std::max( simd_length( toTarget ), 10.0f );
		const simd_float3 dir = toTarget / dist;
		const simd_float3 flatRaw{ dir.x, dir.y, 0.0f };
		const float flatLen = simd_length( flatRaw );
		const simd_float3 flatDir =
			( flatLen > 1e-4f ) ? ( flatRaw / flatLen ) : simd_float3{ 1.0f, 0.0f, 0.0f };
		const simd_float3 right = simd_normalize( simd_cross( simd_float3{ 0.0f, 0.0f, 1.0f }, flatDir ) );

		// Dynamically extend arm slightly for wider combat spacing so both combatants stay cleanly framed
		const float armLen = std::clamp( baseArmLengthCm + dist * 0.22f, baseArmLengthCm, maxArmLengthCm );
		const simd_float3 desiredEye = playerPosCm - flatDir * armLen + right * ruleOfThirdsRightCm +
									   simd_float3{ 0.0f, 0.0f, cameraHeightOffsetCm };

		simd_float3 eye = desiredEye;
		const simd_float3 pivotToEye = desiredEye - playerFocus;
		const float pivotDist = simd_length( pivotToEye );
		if ( pivotDist > 1e-3f ) {
			float hitDist = pivotDist;
			if ( collision.raycast( playerFocus, pivotToEye / pivotDist, pivotDist + probeRadiusCm,
									hitDist ) ) {
				const float clamped = std::clamp( hitDist - probeRadiusCm, 0.0f, pivotDist );
				eye = playerFocus + ( pivotToEye / pivotDist ) * clamped;
			}
		}

		// Rule-of-thirds look point: weighted 38% toward player, 62% toward locked target
		const simd_float3 lookPoint = playerFocus * 0.38f + targetFocus * 0.62f;
		CameraLens outLens = lens;
		outLens.focusDistanceCm = simd_length( targetFocus - eye );
		return CameraPose::lookAt( eye, lookPoint, outLens );
	}
};

struct AimOverShoulderRig {
	float backOffsetCm = 135.0f;
	float rightOffsetCm = 52.0f;
	float heightOffsetCm = 158.0f;
	float probeRadiusCm = 14.0f;
	CameraLens lens{ 65.0f, 36.0f, 2.0f, 600.0f, 2.0f, 100000.0f };

	CameraPose evaluate( simd_float3 playerPosCm, float yawRad, float pitchRad, float aimFocusDistCm,
						 const CameraCollisionQuery& collision ) const noexcept {
		const float cp = std::cos( pitchRad );
		const float sp = std::sin( pitchRad );
		const float cy = std::cos( yawRad );
		const float sy = std::sin( yawRad );
		const simd_float3 lookDir = simd_normalize( simd_float3{ cp * cy, cp * sy, sp } );
		const simd_float3 upHint = ( std::abs( lookDir.z ) > 0.9995f ) ? simd_float3{ 0.0f, 1.0f, 0.0f }
																	   : simd_float3{ 0.0f, 0.0f, 1.0f };
		const simd_float3 right = simd_normalize( simd_cross( upHint, lookDir ) );

		const simd_float3 pivot = playerPosCm + simd_float3{ 0.0f, 0.0f, heightOffsetCm };
		const simd_float3 desiredEye = pivot - lookDir * backOffsetCm + right * rightOffsetCm;
		simd_float3 eye = desiredEye;

		const simd_float3 arm = desiredEye - pivot;
		const float armDist = simd_length( arm );
		if ( armDist > 1e-3f ) {
			float hitDist = armDist;
			if ( collision.raycast( pivot, arm / armDist, armDist + probeRadiusCm, hitDist ) ) {
				eye = pivot + ( arm / armDist ) * std::clamp( hitDist - probeRadiusCm, 0.0f, armDist );
			}
		}

		CameraLens outLens = lens;
		outLens.focusDistanceCm = std::max( aimFocusDistCm, 50.0f );
		return CameraPose::lookAt( eye, eye + lookDir * 500.0f, outLens );
	}
};

// ============================================================================
// Procedural Trauma-Squared Shake & Directional Recoil Spring
// Driven by CombatImpactEvent / MemberDetachedEvent on engine::events::EventBus
// ============================================================================
class TraumaShake {
public:
	float maxPitchRad = 0.045f; // ~2.6 deg max pitch shake (zero nausea)
	float maxYawRad = 0.040f;
	float maxRollRad = 0.055f;
	float maxTranslateCm = 6.5f;
	float frequencyHz = 14.0f;
	float expDecayRate = 2.4f;	   // Strictly monotonic exponential decay
	float linearDecayRate = 0.35f; // Ensures clean finite convergence to exact 0
	float recoilOmega = 26.0f;

	void reset() noexcept {
		trauma_ = 0.0f;
		timeSec_ = 0.0f;
		recoilOffset_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		recoilVel_ = simd_float3{ 0.0f, 0.0f, 0.0f };
	}

	void addTrauma( float amount ) noexcept {
		if ( amount > 0.0f ) {
			trauma_ = std::clamp( trauma_ + amount, 0.0f, 1.0f );
		}
	}

	void addRecoilImpulse( simd_float3 pitchYawRollImpulseRad ) noexcept {
		recoilVel_ += pitchYawRollImpulseRad;
	}

	// Drains CombatImpactEvent & MemberDetachedEvent from EventBus into physical camera trauma!
	uint32_t consumeEvents( events::EventBus& bus, events::EventCursor<events::CombatImpactEvent>& combatCursor,
							events::EventCursor<events::MemberDetachedEvent>& detachCursor,
							simd_float3 cameraPosCm, float falloffRadiusCm = 1500.0f ) {
		uint32_t count = 0u;
		const float invR = 1.0f / std::max( falloffRadiusCm, 100.0f );

		bus.drainEach( combatCursor, [&]( const events::EventEnvelope<events::CombatImpactEvent>& ev ) {
			const simd_float3 pos{ ev.payload.worldPosCm[0], ev.payload.worldPosCm[1],
								   ev.payload.worldPosCm[2] };
			const float dist = simd_length( pos - cameraPosCm );
			const float att = std::clamp( 1.0f - dist * invR, 0.0f, 1.0f );
			const float energyNorm = std::clamp( ev.payload.energyJ / 400.0f, 0.05f, 1.0f );
			const float parryScale = ( ev.payload.parried != 0u ) ? 0.65f : 1.0f;
			addTrauma( energyNorm * att * parryScale * 0.55f );
			addRecoilImpulse( simd_float3{ 0.12f * energyNorm * att, 0.0f, 0.0f } );
			++count;
		} );

		bus.drainEach( detachCursor, [&]( const events::EventEnvelope<events::MemberDetachedEvent>& ev ) {
			const simd_float3 pos{ ev.payload.worldPosCm[0], ev.payload.worldPosCm[1],
								   ev.payload.worldPosCm[2] };
			const float dist = simd_length( pos - cameraPosCm );
			const float att = std::clamp( 1.0f - dist * invR, 0.0f, 1.0f );
			const float massScale = std::clamp( ev.payload.massKg / 120.0f, 0.1f, 1.0f );
			addTrauma( massScale * att * 0.70f );
			++count;
		} );

		return count;
	}

	void step( float dtSec ) noexcept {
		if ( dtSec <= 0.0f ) {
			return;
		}
		timeSec_ += dtSec;
		if ( trauma_ > 0.0f ) {
			// Exact analytical integral of dT/dt = -a*T - b so trauma decay is tick-rate invariant
			// across 30..240 Hz and irregular variable dt (zero operator-splitting drift).
			const float a = std::max( 0.0f, expDecayRate );
			const float b = std::max( 0.0f, linearDecayRate );
			if ( a > 1e-6f ) {
				const float e = std::exp( -a * dtSec );
				trauma_ = std::max( 0.0f, trauma_ * e - ( b / a ) * ( 1.0f - e ) );
			} else {
				trauma_ = std::max( 0.0f, trauma_ - b * dtSec );
			}
		}
		detail::stepCriticallyDampedSpring3( recoilOffset_, recoilVel_, simd_float3{ 0.0f, 0.0f, 0.0f },
											 recoilOmega, dtSec );
	}

	CameraPose applyToPose( const CameraPose& base ) const noexcept {
		const float shake = trauma_ * trauma_; // Exact trauma^2 response curve!
		if ( shake <= 1e-6f && simd_length( recoilOffset_ ) <= 1e-6f ) {
			return base;
		}
		const float t = timeSec_ * frequencyHz;
		const float pitch = detail::gradientNoise1D( t, 101u ) * maxPitchRad * shake + recoilOffset_.x;
		const float yaw = detail::gradientNoise1D( t, 211u ) * maxYawRad * shake + recoilOffset_.y;
		const float roll = detail::gradientNoise1D( t, 307u ) * maxRollRad * shake + recoilOffset_.z;

		const float tx = detail::gradientNoise1D( t, 409u ) * maxTranslateCm * shake;
		const float ty = detail::gradientNoise1D( t, 521u ) * maxTranslateCm * shake;
		const float tz = detail::gradientNoise1D( t, 631u ) * maxTranslateCm * shake;

		const simd_quatf qPitch = simd_quaternion( pitch, simd_float3{ 1.0f, 0.0f, 0.0f } );
		const simd_quatf qYaw = simd_quaternion( yaw, simd_float3{ 0.0f, 1.0f, 0.0f } );
		const simd_quatf qRoll = simd_quaternion( roll, simd_float3{ 0.0f, 0.0f, 1.0f } );
		const simd_quatf qShake = simd_normalize( simd_mul( simd_mul( qYaw, qPitch ), qRoll ) );

		CameraPose out = base;
		out.rotation = simd_normalize( simd_mul( base.rotation, qShake ) );
		out.positionCm = base.positionCm + base.right() * tx + base.up() * ty + base.forward() * tz;
		return out;
	}

	float trauma() const noexcept { return trauma_; }
	float shakeIntensity() const noexcept { return trauma_ * trauma_; }

private:
	float trauma_ = 0.0f;
	float timeSec_ = 0.0f;
	simd_float3 recoilOffset_{ 0.0f, 0.0f, 0.0f };
	simd_float3 recoilVel_{ 0.0f, 0.0f, 0.0f };
};

// ============================================================================
// Deterministic Multi-Track Cinematic Sequencer
// Tracks:
//  1. Camera Spline Track (Catmull-Rom position + Shoemake Quaternion SQUAD)
//  2. Lens / DOF Focus Pull Track (cubic smoothstep focalLength / fStop / focus)
//  3. Timed EventBus Cue Track (exact timestamp firing during frame stepping)
// Supports exact deterministic frame-stepped scrubbing for 60 fps film captures!
// ============================================================================
class CinematicSequencer {
public:
	struct CameraKeyframe {
		double timeSec = 0.0;
		simd_float3 positionCm{ 0.0f, 0.0f, 150.0f };
		simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	};

	struct LensKeyframe {
		double timeSec = 0.0;
		CameraLens lens{};
	};

	struct CueKeyframe {
		double timeSec = 0.0;
		uint32_t cueId = 0u;
		float param0 = 0.0f;
		float param1 = 0.0f;
	};

	void clear() noexcept {
		camKeys_.clear();
		lensKeys_.clear();
		cueKeys_.clear();
		sequenceId_ = 0u;
		lastSteppedFrame_ = -1;
		lastSteppedFps_ = 0u;
		lastSteppedTimeSec_ = -1.0;
	}

	void setSequenceId( uint32_t id ) noexcept { sequenceId_ = id; }

	void addCameraKeyframe( double timeSec, simd_float3 posCm, simd_quatf rot ) {
		camKeys_.push_back( CameraKeyframe{ timeSec, posCm, simd_normalize( rot ) } );
		std::sort( camKeys_.begin(), camKeys_.end(),
				   []( const CameraKeyframe& a, const CameraKeyframe& b ) { return a.timeSec < b.timeSec; } );
	}

	void addCameraLookAtKeyframe( double timeSec, simd_float3 eyeCm, simd_float3 targetCm,
								  float rollRad = 0.0f ) {
		addCameraKeyframe( timeSec, eyeCm, CameraPose::lookRotation( eyeCm, targetCm, rollRad ) );
	}

	void addLensKeyframe( double timeSec, const CameraLens& lens ) {
		lensKeys_.push_back( LensKeyframe{ timeSec, lens } );
		std::sort( lensKeys_.begin(), lensKeys_.end(),
				   []( const LensKeyframe& a, const LensKeyframe& b ) { return a.timeSec < b.timeSec; } );
	}

	void addEventCue( double timeSec, uint32_t cueId, float param0 = 0.0f, float param1 = 0.0f ) {
		cueKeys_.push_back( CueKeyframe{ timeSec, cueId, param0, param1 } );
		std::sort( cueKeys_.begin(), cueKeys_.end(),
				   []( const CueKeyframe& a, const CueKeyframe& b ) { return a.timeSec < b.timeSec; } );
	}

	// Pure, stateless, bit-exact deterministic evaluation at arbitrary timestamp.
	CameraPose evaluateAtTime( double timeSec ) const noexcept {
		CameraPose pose{};
		pose.positionCm = samplePositionCatmullRom( timeSec );
		pose.rotation = sampleRotationSquad( timeSec );
		pose.lens = sampleLens( timeSec );
		return pose;
	}

	// Deterministic 60 fps (or arbitrary fps) frame scrub -> bit-exact match with linear playback!
	CameraPose evaluateAtFrame( uint32_t frameIndex, uint32_t fps = 60u ) const noexcept {
		const double t = static_cast<double>( frameIndex ) / static_cast<double>( std::max( fps, 1u ) );
		return evaluateAtTime( t );
	}

	// Advances playback to `frameIndex`, emitting any EventBus cues crossed in (prevTime, currTime].
	// Re-evaluating an unchanged timestamp emits nothing; backward seeks update the cursor without
	// re-firing past cues (call resetPlayback() to replay from the start).
	CameraPose stepFrame( uint32_t frameIndex, uint32_t fps, events::EventBus* bus = nullptr,
						  events::DomainId domain = events::kGlobalDomain ) {
		const uint32_t safeFps = std::max( fps, 1u );
		const double currTime = static_cast<double>( frameIndex ) / static_cast<double>( safeFps );
		const double prevTime =
			( lastSteppedFrame_ >= 0 )
				? ( static_cast<double>( lastSteppedFrame_ ) / static_cast<double>( safeFps ) )
				: -1.0;
		const double trackedPrevTime = ( lastSteppedTimeSec_ >= 0.0 ) ? lastSteppedTimeSec_ : prevTime;

		if ( bus != nullptr && ( trackedPrevTime < 0.0 || currTime > trackedPrevTime ) ) {
			const events::SimTimeNs simNs = static_cast<events::SimTimeNs>( currTime * 1e9 );
			for ( const auto& cue : cueKeys_ ) {
				const bool crossed = ( prevTime < 0.0 ) ? ( cue.timeSec <= currTime )
														: ( cue.timeSec > prevTime && cue.timeSec <= currTime );
				const bool crossedTracked = ( lastSteppedFps_ == safeFps || lastSteppedTimeSec_ < 0.0 )
												? crossed
												: ( cue.timeSec > trackedPrevTime && cue.timeSec <= currTime );
				if ( crossedTracked ) {
					CinematicCueEvent ev{};
					ev.sequenceId = sequenceId_;
					ev.cueId = cue.cueId;
					ev.frameIndex = frameIndex;
					ev.param0 = cue.param0;
					ev.param1 = cue.param1;
					ev.timeSec = static_cast<float>( cue.timeSec );
					(void)bus->publishImmediate( simNs, domain, ev );
				}
			}
		}

		lastSteppedFrame_ = static_cast<int64_t>( frameIndex );
		lastSteppedFps_ = safeFps;
		lastSteppedTimeSec_ = currTime;
		return evaluateAtTime( currTime );
	}

	void resetPlayback() noexcept {
		lastSteppedFrame_ = -1;
		lastSteppedFps_ = 0u;
		lastSteppedTimeSec_ = -1.0;
	}

	double durationSec() const noexcept {
		double d = 0.0;
		if ( !camKeys_.empty() ) {
			d = std::max( d, camKeys_.back().timeSec );
		}
		if ( !lensKeys_.empty() ) {
			d = std::max( d, lensKeys_.back().timeSec );
		}
		if ( !cueKeys_.empty() ) {
			d = std::max( d, cueKeys_.back().timeSec );
		}
		return d;
	}

private:
	simd_float3 samplePositionCatmullRom( double timeSec ) const noexcept {
		if ( camKeys_.empty() ) {
			return simd_float3{ 0.0f, 0.0f, 150.0f };
		}
		if ( camKeys_.size() == 1u || timeSec <= camKeys_.front().timeSec ) {
			return camKeys_.front().positionCm;
		}
		if ( timeSec >= camKeys_.back().timeSec ) {
			return camKeys_.back().positionCm;
		}
		size_t seg = 0u;
		for ( size_t i = 0u; i + 1u < camKeys_.size(); ++i ) {
			if ( timeSec >= camKeys_[i].timeSec && timeSec <= camKeys_[i + 1u].timeSec ) {
				seg = i;
				break;
			}
		}
		const double dt = std::max( camKeys_[seg + 1u].timeSec - camKeys_[seg].timeSec, 1e-9 );
		const float u = static_cast<float>( std::clamp( ( timeSec - camKeys_[seg].timeSec ) / dt, 0.0, 1.0 ) );

		const size_t i0 = ( seg > 0u ) ? ( seg - 1u ) : seg;
		const size_t i1 = seg;
		const size_t i2 = seg + 1u;
		const size_t i3 = std::min( seg + 2u, camKeys_.size() - 1u );

		const simd_float3 p0 = camKeys_[i0].positionCm;
		const simd_float3 p1 = camKeys_[i1].positionCm;
		const simd_float3 p2 = camKeys_[i2].positionCm;
		const simd_float3 p3 = camKeys_[i3].positionCm;

		const float u2 = u * u;
		const float u3 = u2 * u;
		return 0.5f * ( ( 2.0f * p1 ) + ( -p0 + p2 ) * u + ( 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 ) * u2 +
						( -p0 + 3.0f * p1 - 3.0f * p2 + p3 ) * u3 );
	}

	simd_quatf sampleRotationSquad( double timeSec ) const noexcept {
		if ( camKeys_.empty() ) {
			return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		}
		if ( camKeys_.size() == 1u || timeSec <= camKeys_.front().timeSec ) {
			return camKeys_.front().rotation;
		}
		if ( timeSec >= camKeys_.back().timeSec ) {
			return camKeys_.back().rotation;
		}
		size_t seg = 0u;
		for ( size_t i = 0u; i + 1u < camKeys_.size(); ++i ) {
			if ( timeSec >= camKeys_[i].timeSec && timeSec <= camKeys_[i + 1u].timeSec ) {
				seg = i;
				break;
			}
		}
		const double dt = std::max( camKeys_[seg + 1u].timeSec - camKeys_[seg].timeSec, 1e-9 );
		const float u = static_cast<float>( std::clamp( ( timeSec - camKeys_[seg].timeSec ) / dt, 0.0, 1.0 ) );

		const size_t i0 = ( seg > 0u ) ? ( seg - 1u ) : seg;
		const size_t i1 = seg;
		const size_t i2 = seg + 1u;
		const size_t i3 = std::min( seg + 2u, camKeys_.size() - 1u );

		const simd_quatf q0 = camKeys_[i0].rotation;
		const simd_quatf q1 = detail::alignHemisphere( q0, camKeys_[i1].rotation );
		const simd_quatf q2 = detail::alignHemisphere( q1, camKeys_[i2].rotation );
		const simd_quatf q3 = detail::alignHemisphere( q2, camKeys_[i3].rotation );

		const simd_quatf s1 = detail::squadIntermediate( q0, q1, q2 );
		const simd_quatf s2 = detail::squadIntermediate( q1, q2, q3 );
		return detail::squadInterpolate( q1, q2, s1, s2, u );
	}

	CameraLens sampleLens( double timeSec ) const noexcept {
		if ( lensKeys_.empty() ) {
			return CameraLens{};
		}
		if ( lensKeys_.size() == 1u || timeSec <= lensKeys_.front().timeSec ) {
			return lensKeys_.front().lens;
		}
		if ( timeSec >= lensKeys_.back().timeSec ) {
			return lensKeys_.back().lens;
		}
		for ( size_t i = 0u; i + 1u < lensKeys_.size(); ++i ) {
			if ( timeSec >= lensKeys_[i].timeSec && timeSec <= lensKeys_[i + 1u].timeSec ) {
				const double dt = std::max( lensKeys_[i + 1u].timeSec - lensKeys_[i].timeSec, 1e-9 );
				const float t = static_cast<float>( ( timeSec - lensKeys_[i].timeSec ) / dt );
				return lerpLens( lensKeys_[i].lens, lensKeys_[i + 1u].lens, detail::smoothstepCubic( t ) );
			}
		}
		return lensKeys_.back().lens;
	}

	std::vector<CameraKeyframe> camKeys_;
	std::vector<LensKeyframe> lensKeys_;
	std::vector<CueKeyframe> cueKeys_;
	uint32_t sequenceId_ = 0u;
	int64_t lastSteppedFrame_ = -1;
	uint32_t lastSteppedFps_ = 0u;
	double lastSteppedTimeSec_ = -1.0;
};

// ============================================================================
// CameraDirector: Stackable Priority-Blended Camera Orchestrator (0 allocs)
// ============================================================================
enum class CameraLayerKind : uint8_t {
	FollowSpringArm = 0,
	CombatLockOn = 1,
	AimOverShoulder = 2,
	CinematicRail = 3,
	Custom = 4,
};

enum class BlendTransitionMode : uint8_t {
	CubicSmoothstep = 0,
	CriticallyDampedSpring = 1,
};

inline constexpr uint32_t kMaxOpticalOverrideSlots = 8u;

// Complete compact optical profile for a cinema camera rig or layer override (< 512 B, 0 allocs).
struct CinemaCameraRigOptics {
	PhysicalLensState lens{};
	OpticalFilterStack filters{};
	FilmStockState film = FilmStockState::preset( FilmStockId::NeutralLinear, 0.0f );
};
static_assert( sizeof( CinemaCameraRigOptics ) <= 512u, "CinemaCameraRigOptics must stay under 512 bytes" );

// Complete standalone cinema camera rig state (< 1 KiB vs UE 5.9 UCineCameraComponent ~32+ KiB!).
struct CinemaCameraRig {
	CameraPose pose{};
	CinemaCameraRigOptics optics{};
	AutofocusPuller autofocus{};
	AutoExposureMeter exposureMeter{};
};
static_assert( sizeof( CinemaCameraRig ) <= 1024u,
			   "CinemaCameraRig must stay under 1 KiB (30x+ leaner than UE 5.9)" );

[[nodiscard]] inline CinemaCameraRigOptics
blendCinemaRigOptics( const CinemaCameraRigOptics& a, const CinemaCameraRigOptics& b, float t ) noexcept {
	CinemaCameraRigOptics out{};
	out.lens = blendPhysicalLens( a.lens, b.lens, t );
	out.filters = blendOpticalFilterStacks( a.filters, b.filters, t );
	out.film = blendFilmStockState( a.film, b.film, t );
	return out;
}

struct CameraLayerSlot {
	CameraLayerKind kind = CameraLayerKind::Custom;
	BlendTransitionMode blendMode = BlendTransitionMode::CriticallyDampedSpring;
	int8_t opticsPoolIndex = -1; // -1 = inherits base rig optics synced from pose.lens
	bool active = false;
	int32_t priority = 0;
	float weight = 0.0f;
	float weightVel = 0.0f;
	float targetWeight = 0.0f;
	float blendRate = 8.0f; // omega (spring) or 1/duration (cubic)
	CameraPose pose{};
};

struct CameraDirectorConfig {
	struct LensConfig {
		float focalLengthMm = 35.0f;
		float sensorWidthMm = 36.0f;
		float apertureFStop = 2.8f;
		float focusDistanceCm = 350.0f;
		float nearPlaneCm = 2.0f;
		float farPlaneCm = 100000.0f;

		CameraLens toLens() const noexcept {
			return CameraLens{ focalLengthMm,	sensorWidthMm, apertureFStop,
							   focusDistanceCm, nearPlaneCm,   farPlaneCm };
		}

		static void readFields( engine::core::ConfigReader& r, LensConfig& l ) {
			l.focalLengthMm = r.requireFloat( "focal_length_mm", 8.0f, 600.0f );
			l.sensorWidthMm = r.requireFloat( "sensor_width_mm", 8.0f, 100.0f );
			l.apertureFStop = r.requireFloat( "aperture_fstop", 0.7f, 64.0f );
			l.focusDistanceCm = r.requireFloat( "focus_distance_cm", 10.0f, 100000.0f );
			l.nearPlaneCm = r.requireFloat( "near_plane_cm", 0.1f, 1000.0f );
			l.farPlaneCm = r.requireFloat( "far_plane_cm", 100.0f, 10000000.0f );
		}
	};

	struct CinemaOpticsConfig {
		SensorFormatId sensorFormat = SensorFormatId::FullFrame_36x24;
		FilmStockId defaultFilmStock = FilmStockId::NeutralLinear;
		float filmBlendWeight = 0.0f;
		float shutterAngleDeg = 180.0f;
		float iso = 800.0f;
		float opticalTransmission = 0.92f;
		float focusBreathingStrength = 0.65f;
		float anamorphicSqueeze = 1.0f;
		float ndOpticalDensity = 0.0f;
		float autofocusOmega = 14.0f;
		float autofocusDampingRatio = 1.0f;
	};

	struct FollowRigConfig {
		float desiredArmLengthCm = 320.0f;
		float minArmLengthCm = 45.0f;
		float probeRadiusCm = 18.0f;
		float pivotHeightCm = 145.0f;
		float shoulderRightCm = 28.0f;
		float pitchRad = -0.18f;
		float followOmega = 14.0f;
		float armRecoverOmega = 10.0f;
		LensConfig lens{ 35.0f, 36.0f, 2.8f, 320.0f, 2.0f, 100000.0f };
	};

	struct CombatLockOnConfig {
		float baseArmLengthCm = 340.0f;
		float maxArmLengthCm = 520.0f;
		float cameraHeightOffsetCm = 185.0f;
		float ruleOfThirdsRightCm = 65.0f;
		float probeRadiusCm = 18.0f;
		LensConfig lens{ 32.0f, 36.0f, 2.8f, 400.0f, 2.0f, 100000.0f };
	};

	struct AimOverShoulderConfig {
		float backOffsetCm = 135.0f;
		float rightOffsetCm = 52.0f;
		float heightOffsetCm = 158.0f;
		float probeRadiusCm = 14.0f;
		LensConfig lens{ 65.0f, 36.0f, 2.0f, 600.0f, 2.0f, 100000.0f };
	};

	struct TraumaShakeConfig {
		float maxPitchRad = 0.045f;
		float maxYawRad = 0.040f;
		float maxRollRad = 0.055f;
		float maxTranslateCm = 6.5f;
		float frequencyHz = 14.0f;
		float expDecayRate = 2.4f;
		float linearDecayRate = 0.35f;
		float recoilOmega = 26.0f;
		float eventFalloffRadiusCm = 1500.0f;
	};

	FollowRigConfig followSpringArm{};
	CombatLockOnConfig combatLockOn{};
	AimOverShoulderConfig aimOverShoulder{};
	TraumaShakeConfig traumaShake{};
	CinemaOpticsConfig cinemaOptics{};
	float defaultBlendRate = 8.0f;
	uint32_t defaultFps = 60u;

	[[nodiscard]] static engine::core::ConfigResult<CameraDirectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		CameraDirectorConfig cfg{};
		cfg.defaultBlendRate = r.requireFloat( "default_blend_rate", 0.1f, 100.0f );
		cfg.defaultFps = r.requireUint( "default_fps", 1u, 480u );
		r.requireObject( "follow_spring_arm", [&]( engine::core::ConfigReader& f ) {
			cfg.followSpringArm.desiredArmLengthCm = f.requireFloat( "desired_arm_length_cm", 20.0f, 5000.0f );
			cfg.followSpringArm.minArmLengthCm = f.requireFloat( "min_arm_length_cm", 5.0f, 2000.0f );
			cfg.followSpringArm.probeRadiusCm = f.requireFloat( "probe_radius_cm", 1.0f, 200.0f );
			cfg.followSpringArm.pivotHeightCm = f.requireFloat( "pivot_height_cm", 0.0f, 1000.0f );
			cfg.followSpringArm.shoulderRightCm = f.requireFloat( "shoulder_right_cm", -500.0f, 500.0f );
			cfg.followSpringArm.pitchRad = f.requireFloat( "pitch_rad", -1.5f, 1.5f );
			cfg.followSpringArm.followOmega = f.requireFloat( "follow_omega", 0.5f, 100.0f );
			cfg.followSpringArm.armRecoverOmega = f.requireFloat( "arm_recover_omega", 0.5f, 100.0f );
			f.requireObject( "lens", [&]( engine::core::ConfigReader& l ) {
				LensConfig::readFields( l, cfg.followSpringArm.lens );
			} );
		} );
		r.requireObject( "combat_lock_on", [&]( engine::core::ConfigReader& c ) {
			cfg.combatLockOn.baseArmLengthCm = c.requireFloat( "base_arm_length_cm", 20.0f, 5000.0f );
			cfg.combatLockOn.maxArmLengthCm = c.requireFloat( "max_arm_length_cm", 20.0f, 8000.0f );
			cfg.combatLockOn.cameraHeightOffsetCm = c.requireFloat( "camera_height_offset_cm", 0.0f, 1000.0f );
			cfg.combatLockOn.ruleOfThirdsRightCm = c.requireFloat( "rule_of_thirds_right_cm", -500.0f, 500.0f );
			cfg.combatLockOn.probeRadiusCm = c.requireFloat( "probe_radius_cm", 1.0f, 200.0f );
			c.requireObject( "lens", [&]( engine::core::ConfigReader& l ) {
				LensConfig::readFields( l, cfg.combatLockOn.lens );
			} );
		} );
		r.requireObject( "aim_over_shoulder", [&]( engine::core::ConfigReader& a ) {
			cfg.aimOverShoulder.backOffsetCm = a.requireFloat( "back_offset_cm", 10.0f, 2000.0f );
			cfg.aimOverShoulder.rightOffsetCm = a.requireFloat( "right_offset_cm", -500.0f, 500.0f );
			cfg.aimOverShoulder.heightOffsetCm = a.requireFloat( "height_offset_cm", 0.0f, 1000.0f );
			cfg.aimOverShoulder.probeRadiusCm = a.requireFloat( "probe_radius_cm", 1.0f, 200.0f );
			a.requireObject( "lens", [&]( engine::core::ConfigReader& l ) {
				LensConfig::readFields( l, cfg.aimOverShoulder.lens );
			} );
		} );
		r.requireObject( "trauma_shake", [&]( engine::core::ConfigReader& t ) {
			cfg.traumaShake.maxPitchRad = t.requireFloat( "max_pitch_rad", 0.0f, 0.5f );
			cfg.traumaShake.maxYawRad = t.requireFloat( "max_yaw_rad", 0.0f, 0.5f );
			cfg.traumaShake.maxRollRad = t.requireFloat( "max_roll_rad", 0.0f, 0.5f );
			cfg.traumaShake.maxTranslateCm = t.requireFloat( "max_translate_cm", 0.0f, 100.0f );
			cfg.traumaShake.frequencyHz = t.requireFloat( "frequency_hz", 0.5f, 120.0f );
			cfg.traumaShake.expDecayRate = t.requireFloat( "exp_decay_rate", 0.05f, 50.0f );
			cfg.traumaShake.linearDecayRate = t.requireFloat( "linear_decay_rate", 0.0f, 20.0f );
			cfg.traumaShake.recoilOmega = t.requireFloat( "recoil_omega", 0.5f, 200.0f );
			cfg.traumaShake.eventFalloffRadiusCm =
				t.requireFloat( "event_falloff_radius_cm", 100.0f, 50000.0f );
		} );
		r.requireObject( "cinema_optics", [&]( engine::core::ConfigReader& o ) {
			const std::string fmtStr = o.requireString( "sensor_format" );
			bool fmtOk = false;
			cfg.cinemaOptics.sensorFormat = PhysicalLensConfig::parseSensorFormat( fmtStr, fmtOk );
			if ( !fmtOk && o.ok() ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "sensor_format",
						"unknown sensor_format '" + fmtStr + "'" );
			}
			const std::string stockStr = o.requireString( "default_film_stock" );
			bool stockOk = false;
			cfg.cinemaOptics.defaultFilmStock =
				OpticalFiltersAndFilmConfig::parseFilmStock( stockStr, stockOk );
			if ( !stockOk && o.ok() ) {
				o.fail( engine::core::ConfigErrorCode::RangeViolation, "default_film_stock",
						"unknown default_film_stock '" + stockStr + "'" );
			}
			cfg.cinemaOptics.filmBlendWeight = o.requireFloat( "film_blend_weight", 0.0f, 1.0f );
			cfg.cinemaOptics.shutterAngleDeg = o.requireFloat( "shutter_angle_deg", 11.25f, 360.0f );
			cfg.cinemaOptics.iso = o.requireFloat( "iso", 25.0f, 409600.0f );
			cfg.cinemaOptics.opticalTransmission = o.requireFloat( "optical_transmission", 0.25f, 1.0f );
			cfg.cinemaOptics.focusBreathingStrength = o.requireFloat( "focus_breathing_strength", -0.5f, 1.5f );
			cfg.cinemaOptics.anamorphicSqueeze = o.requireFloat( "anamorphic_squeeze", 1.0f, 3.0f );
			cfg.cinemaOptics.ndOpticalDensity = o.requireFloat( "nd_optical_density", 0.0f, 3.0f );
			cfg.cinemaOptics.autofocusOmega = o.requireFloat( "autofocus_omega", 0.5f, 100.0f );
			cfg.cinemaOptics.autofocusDampingRatio = o.requireFloat( "autofocus_damping_ratio", 0.35f, 2.0f );
		} );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<CameraDirectorConfig>( std::move( st ).error() );
		return engine::core::configOk<CameraDirectorConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const CameraDirectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<CameraDirectorConfig>( "Camera/CameraDirector" );
	}
};

class CameraDirector {
public:
	CameraDirector() noexcept {
		// Pre-register the 4 canonical stack layers at clean priorities
		layers_[0].kind = CameraLayerKind::FollowSpringArm;
		layers_[0].priority = 10;
		layers_[0].weight = 1.0f;
		layers_[0].targetWeight = 1.0f;
		layers_[0].active = true;

		layers_[1].kind = CameraLayerKind::CombatLockOn;
		layers_[1].priority = 20;
		layers_[1].active = true;

		layers_[2].kind = CameraLayerKind::AimOverShoulder;
		layers_[2].priority = 30;
		layers_[2].active = true;

		layers_[3].kind = CameraLayerKind::CinematicRail;
		layers_[3].priority = 100;
		layers_[3].active = true;
		layerCount_ = 4u;

		baseOptics_.lens = followRig_.lens.toPhysicalLens();
		baseOptics_.film = FilmStockState::preset( FilmStockId::NeutralLinear, 0.0f );
		currentOptics_ = baseOptics_;
		autofocus_.snapToDistanceM( baseOptics_.lens.focusDistanceM );
	}

	explicit CameraDirector( const CameraDirectorConfig& cfg ) noexcept : CameraDirector() {
		for ( uint32_t i = 0u; i < layerCount_; ++i )
			layers_[i].blendRate = cfg.defaultBlendRate;
		followRig_.desiredArmLengthCm = cfg.followSpringArm.desiredArmLengthCm;
		followRig_.minArmLengthCm = cfg.followSpringArm.minArmLengthCm;
		followRig_.probeRadiusCm = cfg.followSpringArm.probeRadiusCm;
		followRig_.pivotHeightCm = cfg.followSpringArm.pivotHeightCm;
		followRig_.shoulderRightCm = cfg.followSpringArm.shoulderRightCm;
		followRig_.pitchRad = cfg.followSpringArm.pitchRad;
		followRig_.followOmega = cfg.followSpringArm.followOmega;
		followRig_.armRecoverOmega = cfg.followSpringArm.armRecoverOmega;
		followRig_.lens = cfg.followSpringArm.lens.toLens();
		followRig_.currentArmLengthCm = cfg.followSpringArm.desiredArmLengthCm;

		combatRig_.baseArmLengthCm = cfg.combatLockOn.baseArmLengthCm;
		combatRig_.maxArmLengthCm = cfg.combatLockOn.maxArmLengthCm;
		combatRig_.cameraHeightOffsetCm = cfg.combatLockOn.cameraHeightOffsetCm;
		combatRig_.ruleOfThirdsRightCm = cfg.combatLockOn.ruleOfThirdsRightCm;
		combatRig_.probeRadiusCm = cfg.combatLockOn.probeRadiusCm;
		combatRig_.lens = cfg.combatLockOn.lens.toLens();

		aimRig_.backOffsetCm = cfg.aimOverShoulder.backOffsetCm;
		aimRig_.rightOffsetCm = cfg.aimOverShoulder.rightOffsetCm;
		aimRig_.heightOffsetCm = cfg.aimOverShoulder.heightOffsetCm;
		aimRig_.probeRadiusCm = cfg.aimOverShoulder.probeRadiusCm;
		aimRig_.lens = cfg.aimOverShoulder.lens.toLens();

		shake_.maxPitchRad = cfg.traumaShake.maxPitchRad;
		shake_.maxYawRad = cfg.traumaShake.maxYawRad;
		shake_.maxRollRad = cfg.traumaShake.maxRollRad;
		shake_.maxTranslateCm = cfg.traumaShake.maxTranslateCm;
		shake_.frequencyHz = cfg.traumaShake.frequencyHz;
		shake_.expDecayRate = cfg.traumaShake.expDecayRate;
		shake_.linearDecayRate = cfg.traumaShake.linearDecayRate;
		shake_.recoilOmega = cfg.traumaShake.recoilOmega;

		baseOptics_.lens = followRig_.lens.toPhysicalLens();
		baseOptics_.lens.sensor = SensorGate::fromFormat( cfg.cinemaOptics.sensorFormat );
		baseOptics_.lens.shutterAngleDeg = cfg.cinemaOptics.shutterAngleDeg;
		baseOptics_.lens.frameRateFps = static_cast<float>( cfg.defaultFps );
		baseOptics_.lens.iso = cfg.cinemaOptics.iso;
		baseOptics_.lens.opticalTransmission = cfg.cinemaOptics.opticalTransmission;
		baseOptics_.lens.focusBreathingStrength = cfg.cinemaOptics.focusBreathingStrength;
		baseOptics_.lens.anamorphicSqueeze = cfg.cinemaOptics.anamorphicSqueeze;
		baseOptics_.filters.clear();
		if ( cfg.cinemaOptics.ndOpticalDensity > 1e-4f ) {
			baseOptics_.filters.push(
				OpticalFilterSlot::makeNeutralDensity( cfg.cinemaOptics.ndOpticalDensity ) );
		}
		baseOptics_.film =
			FilmStockState::preset( cfg.cinemaOptics.defaultFilmStock, cfg.cinemaOptics.filmBlendWeight );
		currentOptics_ = baseOptics_;
		autofocus_.naturalOmega = cfg.cinemaOptics.autofocusOmega;
		autofocus_.dampingRatio = cfg.cinemaOptics.autofocusDampingRatio;
		autofocus_.snapToDistanceM( baseOptics_.lens.focusDistanceM );
	}

	FollowSpringArmRig& followRig() noexcept { return followRig_; }
	const FollowSpringArmRig& followRig() const noexcept { return followRig_; }

	CombatLockOnRig& combatRig() noexcept { return combatRig_; }
	const CombatLockOnRig& combatRig() const noexcept { return combatRig_; }

	AimOverShoulderRig& aimRig() noexcept { return aimRig_; }
	const AimOverShoulderRig& aimRig() const noexcept { return aimRig_; }

	TraumaShake& traumaShake() noexcept { return shake_; }
	const TraumaShake& traumaShake() const noexcept { return shake_; }

	CinematicSequencer& sequencer() noexcept { return sequencer_; }
	const CinematicSequencer& sequencer() const noexcept { return sequencer_; }

	// Bleeding-edge physical lens, matte-box filter stack, film stock & autofocus accessors
	// Base/input optics (mutable configuration for default camera rig)
	PhysicalLensState& physicalLens() noexcept { return baseOptics_.lens; }
	const PhysicalLensState& physicalLens() const noexcept { return baseOptics_.lens; }

	OpticalFilterStack& filterStack() noexcept { return baseOptics_.filters; }
	const OpticalFilterStack& filterStack() const noexcept { return baseOptics_.filters; }

	FilmStockState& filmStock() noexcept { return baseOptics_.film; }
	const FilmStockState& filmStock() const noexcept { return baseOptics_.film; }

	// Evaluated post-blend active optics (mirrors currentPose() semantics!)
	const CinemaCameraRigOptics& currentOptics() const noexcept { return currentOptics_; }
	const PhysicalLensState& currentLens() const noexcept { return currentOptics_.lens; }
	const OpticalFilterStack& currentFilters() const noexcept { return currentOptics_.filters; }
	const FilmStockState& currentFilm() const noexcept { return currentOptics_.film; }

	AutofocusPuller& autofocus() noexcept { return autofocus_; }
	const AutofocusPuller& autofocus() const noexcept { return autofocus_; }

	AutoExposureMeter& exposureMeter() noexcept { return exposureMeter_; }
	const AutoExposureMeter& exposureMeter() const noexcept { return exposureMeter_; }

	void setZoomTargetMm( float desiredFocalMm ) noexcept {
		baseOptics_.lens.setZoomTargetMm( desiredFocalMm );
		zoomOverrideActive_ = true;
	}

	void beginRackFocus( float fromDistM, float toDistM, float durationSec ) noexcept {
		autofocus_.beginRackFocus( fromDistM, toDistM, durationSec );
	}

	void setFilmStock( FilmStockId stockId, float blendWeight = 1.0f ) noexcept {
		baseOptics_.film = FilmStockState::preset( stockId, blendWeight );
	}

	[[nodiscard]] bool isValidLayerHandle( uint32_t slotIdx ) const noexcept {
		return slotIdx != kInvalidCameraLayer && slotIdx < layerCount_;
	}

	[[nodiscard]] uint32_t layerCount() const noexcept { return layerCount_; }

	bool setLayerOptics( uint32_t slotIdx, const CinemaCameraRigOptics& optics ) noexcept {
		if ( !isValidLayerHandle( slotIdx ) ) {
			return false;
		}
		int8_t poolIdx = layers_[slotIdx].opticsPoolIndex;
		if ( poolIdx < 0 ) {
			if ( opticsPoolUsed_ >= kMaxOpticalOverrideSlots ) {
				return false;
			}
			poolIdx = static_cast<int8_t>( opticsPoolUsed_++ );
			layers_[slotIdx].opticsPoolIndex = poolIdx;
		}
		layerOpticsPool_[static_cast<uint32_t>( poolIdx )] = optics;
		return true;
	}

	bool setLayerOptics( CameraLayerKind kind, const CinemaCameraRigOptics& optics ) noexcept {
		for ( uint32_t i = 0u; i < layerCount_; ++i ) {
			if ( layers_[i].kind == kind ) {
				return setLayerOptics( i, optics );
			}
		}
		return false;
	}

	[[nodiscard]] CameraOpticsGpuPacket
	buildGpuOpticsPacket( uint32_t width, uint32_t height,
						  simd_float3 unitSunDir = simd_float3{ 0.4f, 0.3f, 0.866f }, uint32_t frameIndex = 0u,
						  simd_float3 camAngularVelRadPerSec = simd_float3{ 0.0f, 0.0f, 0.0f },
						  float exposureOverrideGain = 0.0f ) const noexcept {
		CameraOpticsSceneContext ctx{};
		ctx.unitSunDir = unitSunDir;
		ctx.camAngularVelRadPerSec = camAngularVelRadPerSec;
		ctx.exposureOverrideGain = exposureOverrideGain;
		ctx.frameIndex = frameIndex;
		return buildGpuOpticsPacket( width, height, ctx );
	}

	[[nodiscard]] CameraOpticsGpuPacket buildGpuOpticsPacket( uint32_t width, uint32_t height,
															  CameraOpticsSceneContext ctx ) const noexcept {
		ctx.cameraForward = currentPose_.forward();
		ctx.cameraRight = currentPose_.right();
		ctx.cameraUp = currentPose_.up();
		return buildCameraOpticsGpuPacket( currentOptics_.lens, currentOptics_.filters, currentOptics_.film,
										   width, height, ctx );
	}

	uint32_t addCustomLayer( int32_t priority,
							 BlendTransitionMode mode = BlendTransitionMode::CriticallyDampedSpring,
							 float blendRate = 8.0f ) noexcept {
		if ( layerCount_ >= kMaxCameraLayers ) {
			return kInvalidCameraLayer;
		}
		const uint32_t idx = layerCount_++;
		layers_[idx] = CameraLayerSlot{};
		layers_[idx].kind = CameraLayerKind::Custom;
		layers_[idx].blendMode = mode;
		layers_[idx].priority = priority;
		layers_[idx].blendRate = blendRate;
		layers_[idx].active = true;
		return idx;
	}

	void setLayerTargetWeight( CameraLayerKind kind, float targetW, float blendRate = -1.0f ) noexcept {
		for ( uint32_t i = 0u; i < layerCount_; ++i ) {
			if ( layers_[i].kind == kind ) {
				layers_[i].targetWeight = std::clamp( targetW, 0.0f, 1.0f );
				if ( blendRate > 0.0f ) {
					layers_[i].blendRate = blendRate;
				}
				return;
			}
		}
	}

	void notifyCameraCut() noexcept {
		shake_.reset();
		followRig_.initialized = false;
		cutPending_ = true;
	}

	// A camera cut must take effect even before the first simulation tick
	// and flush stale shake, follow-arm, and autofocus history cleanly.
	void setLayerPose( uint32_t slotIdx, const CameraPose& pose, float targetWeight,
					   bool cut = false ) noexcept {
		if ( isValidLayerHandle( slotIdx ) ) {
			layers_[slotIdx].pose = pose;
			layers_[slotIdx].targetWeight = std::clamp( targetWeight, 0.0f, 1.0f );
			if ( cut ) {
				layers_[slotIdx].weight = layers_[slotIdx].targetWeight;
				layers_[slotIdx].weightVel = 0.0f;
				if ( layers_[slotIdx].targetWeight >= 1.0f ) {
					notifyCameraCut();
				}
			}
		}
	}

	struct UpdateInputs {
		simd_float3 playerPosCm{ 0.0f, 0.0f, 0.0f };
		simd_float3 lockOnTargetCm{ 400.0f, 0.0f, 0.0f };
		float aimFocusDistCm = 500.0f;
		float dtSec = 1.0f / 60.0f;
		double cinematicTimeSec = 0.0;
		bool hasLockOnTarget = false;
		bool isAiming = false;
		bool cinematicActive = false;
		CameraCollisionQuery collision{};
	};

	CameraPose update( const UpdateInputs& in ) noexcept {
		setLayerTargetWeight( CameraLayerKind::FollowSpringArm, 1.0f );
		setLayerTargetWeight( CameraLayerKind::CombatLockOn, in.hasLockOnTarget ? 1.0f : 0.0f );
		setLayerTargetWeight( CameraLayerKind::AimOverShoulder, in.isAiming ? 1.0f : 0.0f );
		setLayerTargetWeight( CameraLayerKind::CinematicRail, in.cinematicActive ? 1.0f : 0.0f );

		// Evaluate built-in rig poses
		for ( uint32_t i = 0u; i < layerCount_; ++i ) {
			auto& slot = layers_[i];
			if ( !slot.active ) {
				continue;
			}
			// Advance smooth transition weight
			if ( slot.blendMode == BlendTransitionMode::CriticallyDampedSpring ) {
				detail::stepCriticallyDampedSpring( slot.weight, slot.weightVel, slot.targetWeight,
													slot.blendRate, in.dtSec );
				slot.weight = std::clamp( slot.weight, 0.0f, 1.0f );
			} else {
				const float delta = slot.targetWeight - slot.weight;
				const float stepMax = std::max( slot.blendRate, 0.1f ) * in.dtSec;
				slot.weight = std::clamp( slot.weight + std::clamp( delta, -stepMax, stepMax ), 0.0f, 1.0f );
			}

			if ( slot.weight <= 1e-4f && slot.targetWeight <= 1e-4f ) {
				continue;
			}

			switch ( slot.kind ) {
				case CameraLayerKind::FollowSpringArm:
					slot.pose = followRig_.evaluate( in.playerPosCm, in.dtSec, in.collision );
					break;
				case CameraLayerKind::CombatLockOn:
					slot.pose = combatRig_.evaluate( in.playerPosCm, in.lockOnTargetCm, in.collision );
					break;
				case CameraLayerKind::AimOverShoulder:
					slot.pose = aimRig_.evaluate( in.playerPosCm, followRig_.yawRad, followRig_.pitchRad,
												  in.aimFocusDistCm, in.collision );
					break;
				case CameraLayerKind::CinematicRail:
					slot.pose = sequencer_.evaluateAtTime( in.cinematicTimeSec );
					break;
				case CameraLayerKind::Custom:
					break;
			}
		}

		// Sort active indices in ascending priority order using stack array (0 allocs)
		std::array<uint32_t, kMaxCameraLayers> order{};
		uint32_t activeCount = 0u;
		for ( uint32_t i = 0u; i < layerCount_; ++i ) {
			if ( layers_[i].active && layers_[i].weight > 1e-4f ) {
				order[activeCount++] = i;
			}
		}
		std::sort( order.begin(), order.begin() + activeCount,
				   [&]( uint32_t a, uint32_t b ) { return layers_[a].priority < layers_[b].priority; } );

		CameraPose blended{};
		CinemaCameraRigOptics blendedOptics = baseOptics_;
		bool anyLayerOpticsOverride = false;

		auto resolveLayerOptics = [&]( const CameraLayerSlot& slot ) noexcept -> CinemaCameraRigOptics {
			if ( slot.opticsPoolIndex >= 0 &&
				 static_cast<uint32_t>( slot.opticsPoolIndex ) < opticsPoolUsed_ ) {
				anyLayerOpticsOverride = true;
				return layerOpticsPool_[static_cast<uint32_t>( slot.opticsPoolIndex )];
			}
			CinemaCameraRigOptics fallback = baseOptics_;
			fallback.lens = slot.pose.lens.toPhysicalLens( baseOptics_.lens );
			return fallback;
		};

		if ( activeCount > 0u ) {
			blended = layers_[order[0]].pose;
			blendedOptics = resolveLayerOptics( layers_[order[0]] );
			for ( uint32_t k = 1u; k < activeCount; ++k ) {
				const auto& slot = layers_[order[k]];
				const float w = ( slot.blendMode == BlendTransitionMode::CubicSmoothstep )
									? detail::smoothstepCubic( slot.weight )
									: slot.weight;
				if ( w <= 0.0f )
					continue;
				const CinemaCameraRigOptics slotOpt = resolveLayerOptics( slot );
				if ( w >= 1.0f ) {
					// Avoid cancellation on cuts between distant coordinates.
					blended = slot.pose;
					blendedOptics = slotOpt;
					anyLayerOpticsOverride = slot.opticsPoolIndex >= 0;
					continue;
				}
				blended = blendCameraPose( blended, slot.pose, w );
				blendedOptics = blendCinemaRigOptics( blendedOptics, slotOpt, w );
			}
		}

		// Motorized continuous optical zoom & follow-focus puller integration (0 heap allocs)
		if ( zoomOverrideActive_ ) {
			baseOptics_.lens.stepZoom( in.dtSec );
			if ( !anyLayerOpticsOverride ) {
				blendedOptics.lens.focalLengthMm = baseOptics_.lens.focalLengthMm;
				blendedOptics.lens.targetFocalMm = baseOptics_.lens.targetFocalMm;
				blendedOptics.lens.focusDistanceM = baseOptics_.lens.focusDistanceM;
				blended.lens.focalLengthMm = blendedOptics.lens.effectiveFocalMm();
			}
		}

		if ( cutPending_ ) {
			autofocus_.snapToDistanceM( blendedOptics.lens.focusDistanceM );
			cutPending_ = false;
		} else if ( autofocus_.mode != AutofocusMode::Manual ) {
			if ( in.hasLockOnTarget && ( autofocus_.mode == AutofocusMode::ContinuousPhaseDetectAF ||
										 autofocus_.mode == AutofocusMode::ContrastDetectAF ) ) {
				autofocus_.setTargetWorldPoint( blended.positionCm, blended.forward(),
												in.lockOnTargetCm + simd_float3{ 0.0f, 0.0f, 135.0f },
												autofocus_.mode );
			}
			const float afDistM = autofocus_.step( in.dtSec );
			blendedOptics.lens.focusDistanceM = afDistM;
			blended.lens.focusDistanceCm = afDistM * 100.0f;
		} else {
			autofocus_.snapToDistanceM( blendedOptics.lens.focusDistanceM );
		}

		if ( anyLayerOpticsOverride ) {
			blended.lens = CameraLens::fromPhysicalLens( blendedOptics.lens );
		}

		currentOptics_ = blendedOptics;
		shake_.step( in.dtSec );
		currentPose_ = shake_.applyToPose( blended );
		return currentPose_;
	}

	const CameraPose& currentPose() const noexcept { return currentPose_; }

private:
	std::array<CameraLayerSlot, kMaxCameraLayers> layers_{};
	std::array<CinemaCameraRigOptics, kMaxOpticalOverrideSlots> layerOpticsPool_{};
	uint32_t layerCount_ = 0u;
	uint32_t opticsPoolUsed_ = 0u;
	FollowSpringArmRig followRig_{};
	CombatLockOnRig combatRig_{};
	AimOverShoulderRig aimRig_{};
	TraumaShake shake_{};
	CinematicSequencer sequencer_{};
	CinemaCameraRigOptics baseOptics_{};
	CinemaCameraRigOptics currentOptics_{};
	AutofocusPuller autofocus_{};
	AutoExposureMeter exposureMeter_{};
	CameraPose currentPose_{};
	bool zoomOverrideActive_ = false;
	bool cutPending_ = false;
};

// ============================================================================
// FixedTickCameraInterpolator: Zero-Allocation Sub-Tick Presentation Smoother
// Eliminates cadence beat jitter between fixed simulation ticks and variable
// display refresh intervals while keeping alpha >= 1.0f bit-exact for replay.
// ============================================================================
class FixedTickCameraInterpolator {
public:
	void reset( const CameraPose& pose ) noexcept {
		prevPose_ = pose;
		currPose_ = pose;
		lastPresentedPose_ = pose;
		lastAngularVelRadPerSec_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		initialized_ = true;
		hasPresented_ = true;
	}

	void pushTickPose( const CameraPose& pose, bool cut = false ) noexcept {
		if ( cut || !initialized_ ) {
			reset( pose );
			return;
		}
		prevPose_ = currPose_;
		currPose_ = pose;
	}

	// Refreshes the current tick's solved pose in place (e.g. same-tick pose pass)
	// without shifting prevPose_ or disrupting sub-tick interpolation continuity.
	void updateCurrentTickPose( const CameraPose& pose ) noexcept {
		if ( !initialized_ ) {
			reset( pose );
			return;
		}
		currPose_ = pose;
	}

	// Shifts stored camera-local positions when a world floating origin rebases by deltaCm.
	void shiftOrigin( simd_float3 deltaCm ) noexcept {
		if ( !initialized_ ) {
			return;
		}
		prevPose_.positionCm -= deltaCm;
		currPose_.positionCm -= deltaCm;
		lastPresentedPose_.positionCm -= deltaCm;
	}

	[[nodiscard]] CameraPose sampleAtAlpha( float alpha ) const noexcept {
		if ( !initialized_ ) {
			return currPose_;
		}
		if ( !( alpha < 1.0f ) ) {
			return currPose_;
		}
		if ( alpha <= 0.0f ) {
			return prevPose_;
		}
		return blendCameraPose( prevPose_, currPose_, alpha );
	}

	[[nodiscard]] CameraPose present( float alpha, float frameDtSec, bool cut,
									  simd_float3& outAngularVelRadPerSec ) noexcept {
		const CameraPose presented = sampleAtAlpha( alpha );
		if ( cut || !hasPresented_ || !std::isfinite( frameDtSec ) || frameDtSec <= 1e-6f ) {
			lastAngularVelRadPerSec_ = simd_float3{ 0.0f, 0.0f, 0.0f };
		} else {
			lastAngularVelRadPerSec_ =
				computeLocalAngularVelocity( lastPresentedPose_.rotation, presented.rotation, frameDtSec );
		}
		lastPresentedPose_ = presented;
		hasPresented_ = true;
		outAngularVelRadPerSec = lastAngularVelRadPerSec_;
		return presented;
	}

	[[nodiscard]] bool initialized() const noexcept { return initialized_; }
	[[nodiscard]] const CameraPose& prevTickPose() const noexcept { return prevPose_; }
	[[nodiscard]] const CameraPose& currTickPose() const noexcept { return currPose_; }
	[[nodiscard]] const CameraPose& lastPresentedPose() const noexcept { return lastPresentedPose_; }
	[[nodiscard]] simd_float3 lastAngularVelRadPerSec() const noexcept { return lastAngularVelRadPerSec_; }

private:
	[[nodiscard]] static simd_float3 computeLocalAngularVelocity( simd_quatf prevRot, simd_quatf currRot,
																  float dtSec ) noexcept {
		simd_quatf delta = simd_normalize( simd_mul( simd_inverse( prevRot ), currRot ) );
		if ( delta.vector.w < 0.0f ) {
			delta.vector = -delta.vector;
		}
		const simd_float3 v = simd_float3{ delta.vector.x, delta.vector.y, delta.vector.z };
		const float norm = simd_length( v );
		if ( norm <= 1e-7f ) {
			return simd_float3{ 0.0f, 0.0f, 0.0f };
		}
		const float angle = 2.0f * std::atan2( norm, delta.vector.w );
		return v * ( angle / ( norm * dtSec ) );
	}

	CameraPose prevPose_{};
	CameraPose currPose_{};
	CameraPose lastPresentedPose_{};
	simd_float3 lastAngularVelRadPerSec_{ 0.0f, 0.0f, 0.0f };
	bool initialized_ = false;
	bool hasPresented_ = false;
};

// ============================================================================
// OrbitInputFilter: Zero-Allocation Critically-Damped Orbit / Zoom Smoother
// Eliminates HID mouse/trackpad burst stair-stepping with zero overshoot.
// ============================================================================
class OrbitInputFilter {
public:
	explicit OrbitInputFilter( float omega = 28.0f ) noexcept : omega_( std::max( omega, 0.5f ) ) {}

	void setOmega( float omega ) noexcept { omega_ = std::max( omega, 0.5f ); }
	[[nodiscard]] float omega() const noexcept { return omega_; }

	void snap( float yawRad, float pitchRad, float zoom ) noexcept {
		yaw_ = targetYaw_ = yawRad;
		pitch_ = targetPitch_ = pitchRad;
		zoom_ = targetZoom_ = zoom;
		yawVel_ = 0.0f;
		pitchVel_ = 0.0f;
		zoomVel_ = 0.0f;
		initialized_ = true;
	}

	void setTargets( float yawRad, float pitchRad, float zoom ) noexcept {
		if ( !initialized_ ) {
			snap( yawRad, pitchRad, zoom );
			return;
		}
		targetYaw_ = yawRad;
		targetPitch_ = pitchRad;
		targetZoom_ = zoom;
	}

	void addDeltas( float dYawRad, float dPitchRad, float dZoom, float pitchMinRad = -1.55f,
					float pitchMaxRad = 1.55f, float zoomMin = -1000.0f, float zoomMax = 1000.0f ) noexcept {
		if ( !initialized_ ) {
			snap( 0.0f, 0.0f, 0.0f );
		}
		targetYaw_ += dYawRad;
		targetPitch_ = std::clamp( targetPitch_ + dPitchRad, pitchMinRad, pitchMaxRad );
		targetZoom_ = std::clamp( targetZoom_ + dZoom, zoomMin, zoomMax );
	}

	void step( float dtSec ) noexcept {
		if ( !initialized_ || !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return;
		}
		detail::stepCriticallyDampedSpring( yaw_, yawVel_, targetYaw_, omega_, dtSec );
		detail::stepCriticallyDampedSpring( pitch_, pitchVel_, targetPitch_, omega_, dtSec );
		detail::stepCriticallyDampedSpring( zoom_, zoomVel_, targetZoom_, omega_, dtSec );
	}

	[[nodiscard]] float yaw() const noexcept { return yaw_; }
	[[nodiscard]] float pitch() const noexcept { return pitch_; }
	[[nodiscard]] float zoom() const noexcept { return zoom_; }
	[[nodiscard]] float targetYaw() const noexcept { return targetYaw_; }
	[[nodiscard]] float targetPitch() const noexcept { return targetPitch_; }
	[[nodiscard]] float targetZoom() const noexcept { return targetZoom_; }
	[[nodiscard]] float yawVelocity() const noexcept { return yawVel_; }
	[[nodiscard]] float pitchVelocity() const noexcept { return pitchVel_; }
	[[nodiscard]] float zoomVelocity() const noexcept { return zoomVel_; }
	[[nodiscard]] bool initialized() const noexcept { return initialized_; }

private:
	float omega_ = 28.0f;
	float yaw_ = 0.0f;
	float pitch_ = 0.0f;
	float zoom_ = 0.0f;
	float targetYaw_ = 0.0f;
	float targetPitch_ = 0.0f;
	float targetZoom_ = 0.0f;
	float yawVel_ = 0.0f;
	float pitchVel_ = 0.0f;
	float zoomVel_ = 0.0f;
	bool initialized_ = false;
};

} // namespace engine::camera
