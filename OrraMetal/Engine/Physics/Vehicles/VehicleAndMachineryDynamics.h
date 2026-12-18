#pragma once
#ifndef ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_H_INCLUDED

// Shared pure C++20 / Metal-safe POD ABI and analytical dynamics kernels for
// wheeled vehicles (Pacejka MF6.2), tracked/armored vehicles (Bekker-Wong),
// aviation (fixed-wing thin-airfoil + rotorcraft BEMT/VRS), watercraft
// (Archimedes + Savitsky planing + hydrofoils), and mechanical machinery.
//
// Coordinate frame (right-handed Z-up SI: meters, kg, s, N, Pa, rad):
//   World: +Z up, gravity = (0, 0, -g).
//   Body:  +X forward (nose/bow), +Y left (port), +Z up.
//   Angular velocity in body frame: +p rolls right-side down (+X),
//   +q pitches nose down (+Y left), +r yaws nose left (+Z up).

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_VEH_CONST static constant constexpr
#define ORRA_VEH_INIT( ... )
#define ORRA_VEH_INLINE inline
#define ORRA_VEH_NOEXCEPT
#define ORRA_VEH_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_VEH_CONST inline constexpr
#define ORRA_VEH_INIT( ... ) = __VA_ARGS__
#define ORRA_VEH_INLINE inline
#define ORRA_VEH_NOEXCEPT noexcept
#define ORRA_VEH_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace physics {
namespace vehicles {

#ifdef __METAL_VERSION__
using VehVec3 = metal::float3;
using VehVec4 = metal::float4;
#else
using VehVec3 = simd_float3;
using VehVec4 = simd_float4;
#endif

ORRA_VEH_CONST float kVehiclePi = 3.14159265358979323846f;
ORRA_VEH_CONST float kVehicleTwoPi = 6.28318530717958647692f;
ORRA_VEH_CONST float kVehicleHalfPi = 1.57079632679489661923f;
ORRA_VEH_CONST float kVehicleDegToRad = 0.01745329251994329577f;
ORRA_VEH_CONST float kVehicleRadToDeg = 57.2957795130823208768f;
ORRA_VEH_CONST float kVehicleStdGravityMps2 = 9.80665f;
ORRA_VEH_CONST float kVehicleRpmToRadS = 0.10471975511965977462f;
ORRA_VEH_CONST float kVehicleRadSToRpm = 9.54929658551372014613f;

ORRA_VEH_CONST uint32_t kMaxVehicleWheels = 8u;
ORRA_VEH_CONST uint32_t kMaxEngineTorquePoints = 12u;
ORRA_VEH_CONST uint32_t kMaxTransmissionGears = 10u;
ORRA_VEH_CONST uint32_t kMaxTrackRoadwheelsPerSide = 10u;
ORRA_VEH_CONST uint32_t kMaxAeroSurfaces = 12u;
ORRA_VEH_CONST uint32_t kMaxHullPanels = 32u;
ORRA_VEH_CONST uint32_t kMaxHydrofoils = 8u;
ORRA_VEH_CONST uint32_t kMaxGearStages = 8u;

enum GroundSurfaceKind : uint32_t {
	kGroundSurfaceDryAsphalt = 0u,
	kGroundSurfaceWetAsphalt = 1u,
	kGroundSurfaceGravel = 2u,
	kGroundSurfaceMud = 3u,
	kGroundSurfaceSnow = 4u,
	kGroundSurfaceIce = 5u,
	kGroundSurfaceCustom = 6u,
};

enum DrivetrainLayout : uint32_t {
	kDrivetrainFwd = 0u,
	kDrivetrainRwd = 1u,
	kDrivetrainAwd = 2u,
};

enum DifferentialKind : uint32_t {
	kDifferentialOpen = 0u,
	kDifferentialLimitedSlip = 1u,
	kDifferentialLocked = 2u,
};

enum TransmissionMode : uint32_t {
	kTransmissionAutomatic = 0u,
	kTransmissionManual = 1u,
};

enum AeroControlChannel : uint32_t {
	kAeroControlNone = 0u,
	kAeroControlAileron = 1u,
	kAeroControlElevator = 2u,
	kAeroControlRudder = 3u,
	kAeroControlFlap = 4u,
};

enum AircraftPropulsionKind : uint32_t {
	kPropulsionPropeller = 0u,
	kPropulsionTurbojet = 1u,
};

enum WatercraftPropulsionKind : uint32_t {
	kWaterPropulsionPropeller = 0u,
	kWaterPropulsionWaterjet = 1u,
};

enum PistonFluidKind : uint32_t {
	kPistonFluidHydraulic = 0u,
	kPistonFluidPneumatic = 1u,
};

struct VehQuat {
	float x ORRA_VEH_INIT( 0.0f );
	float y ORRA_VEH_INIT( 0.0f );
	float z ORRA_VEH_INIT( 0.0f );
	float w ORRA_VEH_INIT( 1.0f );
};

namespace detail {

ORRA_VEH_NODISCARD ORRA_VEH_INLINE bool isFiniteFloat( float v ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( v );
#else
	return std::isfinite( v );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vFiniteOr( float v, float fallback ) ORRA_VEH_NOEXCEPT {
	return isFiniteFloat( v ) ? v : fallback;
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vAbs( float v ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::fabs( v );
#else
	return std::fabs( v );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vMin( float a, float b ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vMax( float a, float b ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vClamp( float x, float lo, float hi ) ORRA_VEH_NOEXCEPT {
	return vMin( vMax( x, lo ), hi );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vSqrt( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sqrt( metal::max( 0.0f, x ) );
#else
	return std::sqrt( std::max( 0.0f, x ) );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vSin( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vCos( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vTan( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::tan( x );
#else
	return std::tan( x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vAtan( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::atan( x );
#else
	return std::atan( x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vAtan2( float y, float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vExp( float x ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::exp( x );
#else
	return std::exp( x );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vPow( float a, float b ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::pow( metal::max( 0.0f, a ), b );
#else
	return std::pow( std::max( 0.0f, a ), b );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vSign( float x ) ORRA_VEH_NOEXCEPT {
	return ( x > 0.0f ) ? 1.0f : ( ( x < 0.0f ) ? -1.0f : 0.0f );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float vSmoothstep( float edge0, float edge1, float x ) ORRA_VEH_NOEXCEPT {
	const float span = edge1 - edge0;
	if ( vAbs( span ) <= 1.0e-7f ) {
		return ( x >= edge1 ) ? 1.0f : 0.0f;
	}
	const float t = vClamp( ( x - edge0 ) / span, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE bool isFiniteVec3( VehVec3 v ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( v.x ) && metal::isfinite( v.y ) && metal::isfinite( v.z );
#else
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE bool isFiniteQuat( VehQuat q ) ORRA_VEH_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( q.x ) && metal::isfinite( q.y ) && metal::isfinite( q.z ) && metal::isfinite( q.w );
#else
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z ) && std::isfinite( q.w );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 sanitizeVec3( VehVec3 v ) ORRA_VEH_NOEXCEPT {
	return VehVec3{ vFiniteOr( v.x, 0.0f ), vFiniteOr( v.y, 0.0f ), vFiniteOr( v.z, 0.0f ) };
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float dot3( VehVec3 a, VehVec3 b ) ORRA_VEH_NOEXCEPT {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 cross3( VehVec3 a, VehVec3 b ) ORRA_VEH_NOEXCEPT {
	return VehVec3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float lenSq3( VehVec3 v ) ORRA_VEH_NOEXCEPT {
	return dot3( v, v );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float len3( VehVec3 v ) ORRA_VEH_NOEXCEPT {
	return vSqrt( lenSq3( v ) );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 normalizeOr( VehVec3 v, VehVec3 fallback ) ORRA_VEH_NOEXCEPT {
	const float l2 = lenSq3( v );
	if ( !isFiniteFloat( l2 ) || l2 <= 1.0e-12f ) {
		return fallback;
	}
	const float inv = 1.0f / vSqrt( l2 );
	return VehVec3{ v.x * inv, v.y * inv, v.z * inv };
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehQuat quatIdentity() ORRA_VEH_NOEXCEPT {
	VehQuat q;
	q.x = 0.0f;
	q.y = 0.0f;
	q.z = 0.0f;
	q.w = 1.0f;
	return q;
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehQuat quatNormalize( VehQuat q ) ORRA_VEH_NOEXCEPT {
	if ( !isFiniteQuat( q ) ) {
		return quatIdentity();
	}
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( n2 <= 1.0e-12f ) {
		return quatIdentity();
	}
	const float inv = 1.0f / vSqrt( n2 );
	VehQuat out;
	out.x = q.x * inv;
	out.y = q.y * inv;
	out.z = q.z * inv;
	out.w = q.w * inv;
	return out;
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehQuat quatMul( VehQuat a, VehQuat b ) ORRA_VEH_NOEXCEPT {
	VehQuat out;
	out.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	out.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	out.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	out.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return out;
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehQuat quatConjugate( VehQuat q ) ORRA_VEH_NOEXCEPT {
	VehQuat out;
	out.x = -q.x;
	out.y = -q.y;
	out.z = -q.z;
	out.w = q.w;
	return out;
}

// Rotate vector from local body frame to world frame: v_world = q * v_body * q^-1.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 quatRotate( VehQuat q, VehVec3 v ) ORRA_VEH_NOEXCEPT {
	const VehVec3 u{ q.x, q.y, q.z };
	const VehVec3 t = cross3( u, v ) * 2.0f;
	return v + t * q.w + cross3( u, t );
}

// Rotate vector from world frame into local body frame: v_body = q^-1 * v_world * q.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 quatRotateInv( VehQuat q, VehVec3 v ) ORRA_VEH_NOEXCEPT {
	return quatRotate( quatConjugate( q ), v );
}

// Intrinsic Z-Y-X (yaw, pitch, roll) quaternion matching body frame (+X fwd, +Y left, +Z up).
// Positive yaw turns nose left, positive pitch tilts nose down, positive roll tilts right side down.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehQuat quatFromYawPitchRoll( float yawRad, float pitchRad,
																 float rollRad ) ORRA_VEH_NOEXCEPT {
	const float cy = vCos( 0.5f * yawRad );
	const float sy = vSin( 0.5f * yawRad );
	const float cp = vCos( 0.5f * pitchRad );
	const float sp = vSin( 0.5f * pitchRad );
	const float cr = vCos( 0.5f * rollRad );
	const float sr = vSin( 0.5f * rollRad );
	VehQuat q;
	q.w = cr * cp * cy + sr * sp * sy;
	q.x = sr * cp * cy - cr * sp * sy;
	q.y = cr * sp * cy + sr * cp * sy;
	q.z = cr * cp * sy - sr * sp * cy;
	return quatNormalize( q );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float quatYawRad( VehQuat q ) ORRA_VEH_NOEXCEPT {
	const float sinyCosp = 2.0f * ( q.w * q.z + q.x * q.y );
	const float cosyCosp = 1.0f - 2.0f * ( q.y * q.y + q.z * q.z );
	return vAtan2( sinyCosp, cosyCosp );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float quatPitchRad( VehQuat q ) ORRA_VEH_NOEXCEPT {
	const float sinp = vClamp( 2.0f * ( q.w * q.y - q.z * q.x ), -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return metal::asin( sinp );
#else
	return std::asin( sinp );
#endif
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float quatRollRad( VehQuat q ) ORRA_VEH_NOEXCEPT {
	const float sinrCosp = 2.0f * ( q.w * q.x + q.y * q.z );
	const float cosrCosp = 1.0f - 2.0f * ( q.x * q.x + q.y * q.y );
	return vAtan2( sinrCosp, cosrCosp );
}

} // namespace detail

// Unified 6-DOF rigid body kinematics & accumulator shared across all vehicle domains.
struct RigidBodyKinematics6D {
	VehVec3 positionM ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f } );
	VehVec3 velocityMps ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f } );
	VehQuat orientation ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f, 1.0f } );
	VehVec3 angularVelBodyRadS ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f } );
	VehVec3 inertiaDiagKgM2 ORRA_VEH_INIT( { 600.0f, 2200.0f, 2400.0f } );
	VehVec3 forceAccumWorldN ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f } );
	VehVec3 torqueAccumBodyNm ORRA_VEH_INIT( { 0.0f, 0.0f, 0.0f } );
	float massKg ORRA_VEH_INIT( 1500.0f );
	float linearDragDamping ORRA_VEH_INIT( 0.0f );
	float angularDragDamping ORRA_VEH_INIT( 0.0f );
	float pad0 ORRA_VEH_INIT( 0.0f );
};

ORRA_VEH_INLINE void clearAccumulators( RigidBodyKinematics6D& body ) ORRA_VEH_NOEXCEPT {
	body.forceAccumWorldN = VehVec3{ 0.0f, 0.0f, 0.0f };
	body.torqueAccumBodyNm = VehVec3{ 0.0f, 0.0f, 0.0f };
}

ORRA_VEH_INLINE void addForceWorldAtLocalPoint( RigidBodyKinematics6D& body, VehVec3 forceWorldN,
												VehVec3 localPointM ) ORRA_VEH_NOEXCEPT {
	const VehVec3 f = detail::sanitizeVec3( forceWorldN );
	const VehVec3 r = detail::sanitizeVec3( localPointM );
	body.forceAccumWorldN = body.forceAccumWorldN + f;
	const VehVec3 fBody = detail::quatRotateInv( body.orientation, f );
	body.torqueAccumBodyNm = body.torqueAccumBodyNm + detail::cross3( r, fBody );
}

ORRA_VEH_INLINE void addForceBodyAtLocalPoint( RigidBodyKinematics6D& body, VehVec3 forceBodyN,
											   VehVec3 localPointM ) ORRA_VEH_NOEXCEPT {
	const VehVec3 fBody = detail::sanitizeVec3( forceBodyN );
	const VehVec3 r = detail::sanitizeVec3( localPointM );
	const VehVec3 fWorld = detail::quatRotate( body.orientation, fBody );
	body.forceAccumWorldN = body.forceAccumWorldN + fWorld;
	body.torqueAccumBodyNm = body.torqueAccumBodyNm + detail::cross3( r, fBody );
}

ORRA_VEH_INLINE void addTorqueBody( RigidBodyKinematics6D& body, VehVec3 torqueBodyNm ) ORRA_VEH_NOEXCEPT {
	body.torqueAccumBodyNm = body.torqueAccumBodyNm + detail::sanitizeVec3( torqueBodyNm );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 pointVelocityWorld( const RigidBodyKinematics6D& body,
															   VehVec3 localPointM ) ORRA_VEH_NOEXCEPT {
	const VehVec3 vTangBody = detail::cross3( body.angularVelBodyRadS, localPointM );
	return body.velocityMps + detail::quatRotate( body.orientation, vTangBody );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 pointVelocityBody( const RigidBodyKinematics6D& body,
															  VehVec3 localPointM ) ORRA_VEH_NOEXCEPT {
	const VehVec3 vCoMBody = detail::quatRotateInv( body.orientation, body.velocityMps );
	return vCoMBody + detail::cross3( body.angularVelBodyRadS, localPointM );
}

ORRA_VEH_NODISCARD ORRA_VEH_INLINE VehVec3 localToWorldPoint( const RigidBodyKinematics6D& body,
															  VehVec3 localPointM ) ORRA_VEH_NOEXCEPT {
	return body.positionM + detail::quatRotate( body.orientation, localPointM );
}

// Semi-implicit symplectic Euler 6-DOF integration with body-frame Euler gyroscopic coupling.
ORRA_VEH_INLINE void integrateRigidBody6D( RigidBodyKinematics6D& body, float dtSec,
										   float gravityMps2 ) ORRA_VEH_NOEXCEPT {
	if ( !detail::isFiniteFloat( dtSec ) || !( dtSec > 0.0f ) ) {
		return;
	}
	const float safeMass = detail::vMax( 1.0e-3f, detail::vFiniteOr( body.massKg, 1.0f ) );
	const float invMass = 1.0f / safeMass;
	const VehVec3 I{
		detail::vMax( 1.0e-3f, detail::vFiniteOr( body.inertiaDiagKgM2.x, 1.0f ) ),
		detail::vMax( 1.0e-3f, detail::vFiniteOr( body.inertiaDiagKgM2.y, 1.0f ) ),
		detail::vMax( 1.0e-3f, detail::vFiniteOr( body.inertiaDiagKgM2.z, 1.0f ) ),
	};

	const VehVec3 accelWorld{
		body.forceAccumWorldN.x * invMass,
		body.forceAccumWorldN.y * invMass,
		body.forceAccumWorldN.z * invMass - detail::vFiniteOr( gravityMps2, kVehicleStdGravityMps2 ),
	};
	body.velocityMps = detail::sanitizeVec3( body.velocityMps + accelWorld * dtSec );
	if ( body.linearDragDamping > 0.0f ) {
		const float linDecay = detail::vExp( -body.linearDragDamping * dtSec );
		body.velocityMps = body.velocityMps * linDecay;
	}
	body.positionM = detail::sanitizeVec3( body.positionM + body.velocityMps * dtSec );

	const VehVec3 w = detail::sanitizeVec3( body.angularVelBodyRadS );
	const VehVec3 Iw{ I.x * w.x, I.y * w.y, I.z * w.z };
	const VehVec3 gyro = detail::cross3( w, Iw );
	const VehVec3 netTau = detail::sanitizeVec3( body.torqueAccumBodyNm ) - gyro;
	const VehVec3 alphaBody{ netTau.x / I.x, netTau.y / I.y, netTau.z / I.z };

	VehVec3 nextW = detail::sanitizeVec3( w + alphaBody * dtSec );
	if ( body.angularDragDamping > 0.0f ) {
		const float angDecay = detail::vExp( -body.angularDragDamping * dtSec );
		nextW = nextW * angDecay;
	}
	// Safety cap on angular rate to preserve quaternion fidelity under extreme impulses.
	const float wMag = detail::len3( nextW );
	if ( wMag > 50.0f ) {
		nextW = nextW * ( 50.0f / wMag );
	}
	body.angularVelBodyRadS = nextW;

	// Exact body-frame exponential quaternion step: q(t+dt) = q(t) * exp(0.5 * omega_body * dt).
	const float halfTheta = 0.5f * detail::len3( nextW ) * dtSec;
	VehQuat dq = detail::quatIdentity();
	if ( halfTheta > 1.0e-7f ) {
		const float s = detail::vSin( halfTheta ) / ( 2.0f * halfTheta ) * dtSec;
		dq.x = nextW.x * s;
		dq.y = nextW.y * s;
		dq.z = nextW.z * s;
		dq.w = detail::vCos( halfTheta );
	} else {
		dq.x = 0.5f * nextW.x * dtSec;
		dq.y = 0.5f * nextW.y * dtSec;
		dq.z = 0.5f * nextW.z * dtSec;
		dq.w = 1.0f;
	}
	body.orientation = detail::quatNormalize( detail::quatMul( body.orientation, dq ) );
}

// ============================================================================
// Domain 1: Pacejka Magic Formula 6.2 Combined-Slip Tire Model & Ackermann
// ============================================================================

struct PacejkaMf62Params {
	float fz0N ORRA_VEH_INIT( 4000.0f );

	// Pure longitudinal MF6.2 coefficients
	float pCx1 ORRA_VEH_INIT( 1.65f );
	float pDx1 ORRA_VEH_INIT( 1.08f );
	float pDx2 ORRA_VEH_INIT( -0.10f );
	float pDx3 ORRA_VEH_INIT( 0.15f );
	float pEx1 ORRA_VEH_INIT( 0.12f );
	float pEx2 ORRA_VEH_INIT( 0.05f );
	float pEx3 ORRA_VEH_INIT( 0.0f );
	float pEx4 ORRA_VEH_INIT( 0.0f );
	float pKx1 ORRA_VEH_INIT( 22.0f );
	float pKx2 ORRA_VEH_INIT( -1.5f );
	float pKx3 ORRA_VEH_INIT( 0.0f );

	// Pure lateral MF6.2 coefficients (including camber stiffness pKy6/pKy7)
	float pCy1 ORRA_VEH_INIT( 1.35f );
	float pDy1 ORRA_VEH_INIT( 1.04f );
	float pDy2 ORRA_VEH_INIT( -0.12f );
	float pDy3 ORRA_VEH_INIT( 0.25f );
	float pEy1 ORRA_VEH_INIT( -0.45f );
	float pEy2 ORRA_VEH_INIT( -0.10f );
	float pEy3 ORRA_VEH_INIT( 0.0f );
	float pEy4 ORRA_VEH_INIT( 0.0f );
	float pEy5 ORRA_VEH_INIT( 0.0f );
	float pKy1 ORRA_VEH_INIT( 18.0f );
	float pKy2 ORRA_VEH_INIT( 1.85f );
	float pKy3 ORRA_VEH_INIT( 0.15f );
	float pKy4 ORRA_VEH_INIT( 2.0f );
	float pKy5 ORRA_VEH_INIT( 0.0f );
	float pKy6 ORRA_VEH_INIT( 0.92f );
	float pKy7 ORRA_VEH_INIT( 0.10f );

	// Combined-slip weighting functions G_xa and G_yk
	float rBx1 ORRA_VEH_INIT( 12.0f );
	float rBx2 ORRA_VEH_INIT( 9.0f );
	float rCx1 ORRA_VEH_INIT( 1.05f );
	float rBy1 ORRA_VEH_INIT( 10.5f );
	float rBy2 ORRA_VEH_INIT( 7.5f );
	float rBy3 ORRA_VEH_INIT( 0.0f );
	float rCy1 ORRA_VEH_INIT( 1.05f );

	// Transient relaxation lengths, rolling resistance, pneumatic trail
	float relaxationLengthLongM ORRA_VEH_INIT( 0.22f );
	float relaxationLengthLatM ORRA_VEH_INIT( 0.42f );
	float rollingResistanceCoeff ORRA_VEH_INIT( 0.014f );
	float pneumaticTrailM ORRA_VEH_INIT( 0.032f );
};

struct PacejkaEvalInput {
	float normalLoadN ORRA_VEH_INIT( 0.0f );
	float longSlipRatio ORRA_VEH_INIT( 0.0f );
	float slipAngleRad ORRA_VEH_INIT( 0.0f );
	float camberAngleRad ORRA_VEH_INIT( 0.0f );
	float surfaceFrictionScale ORRA_VEH_INIT( 1.0f );
};

struct PacejkaEvalOutput {
	float fxN ORRA_VEH_INIT( 0.0f );
	float fyN ORRA_VEH_INIT( 0.0f );
	float mzAlignNm ORRA_VEH_INIT( 0.0f );
	float muX ORRA_VEH_INIT( 0.0f );
	float muY ORRA_VEH_INIT( 0.0f );
	float gxa ORRA_VEH_INIT( 1.0f );
	float gyk ORRA_VEH_INIT( 1.0f );
	float combinedUtilization ORRA_VEH_INIT( 0.0f );
};

// Full Pacejka MF6.2 combined-slip tire evaluation with load sensitivity, camber thrust,
// MF6.2 G_xa / G_yk weighting functions, and strict friction-ellipse envelope compliance.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE PacejkaEvalOutput
evaluatePacejkaMf62( const PacejkaMf62Params& p, const PacejkaEvalInput& in ) ORRA_VEH_NOEXCEPT {
	PacejkaEvalOutput out{};
	const float fz = detail::vMax( 0.0f, detail::vFiniteOr( in.normalLoadN, 0.0f ) );
	const float lamMu = detail::vClamp( detail::vFiniteOr( in.surfaceFrictionScale, 1.0f ), 0.02f, 2.5f );
	if ( fz <= 1.0e-3f ) {
		return out;
	}

	const float fz0 = detail::vMax( 100.0f, detail::vFiniteOr( p.fz0N, 4000.0f ) );
	const float dfz = detail::vClamp( ( fz - fz0 ) / fz0, -0.95f, 3.0f );
	const float kappa = detail::vClamp( detail::vFiniteOr( in.longSlipRatio, 0.0f ), -4.0f, 4.0f );
	const float alpha =
		detail::vClamp( detail::vFiniteOr( in.slipAngleRad, 0.0f ), -kVehicleHalfPi, kVehicleHalfPi );
	const float gamma = detail::vClamp( detail::vFiniteOr( in.camberAngleRad, 0.0f ), -0.5f, 0.5f );
	const float gamma2 = gamma * gamma;

	// Pure longitudinal force Fx0(kappa, Fz, gamma)
	const float muX =
		detail::vMax( 0.02f, ( p.pDx1 + p.pDx2 * dfz ) * detail::vMax( 0.2f, 1.0f - p.pDx3 * gamma2 ) * lamMu );
	const float dx = muX * fz;
	const float cx = detail::vMax( 0.2f, p.pCx1 );
	const float kx = detail::vMax( 1.0f, fz * ( p.pKx1 + p.pKx2 * dfz ) * detail::vExp( p.pKx3 * dfz ) );
	const float bx = kx / detail::vMax( 1.0e-3f, cx * dx );
	const float ex = detail::vClamp( ( p.pEx1 + p.pEx2 * dfz + p.pEx3 * dfz * dfz ) *
										 ( 1.0f - p.pEx4 * detail::vSign( kappa ) ),
									 -4.0f, 0.999f );
	const float bxk = bx * kappa;
	const float fx0 = dx * detail::vSin( cx * detail::vAtan( bxk - ex * ( bxk - detail::vAtan( bxk ) ) ) );

	// Pure lateral force Fy0(alpha, Fz, gamma) with camber thrust
	const float muY =
		detail::vMax( 0.02f, ( p.pDy1 + p.pDy2 * dfz ) * detail::vMax( 0.2f, 1.0f - p.pDy3 * gamma2 ) * lamMu );
	const float dy = muY * fz;
	const float cy = detail::vMax( 0.2f, p.pCy1 );
	const float denomKy = detail::vMax( 0.1f, ( p.pKy2 + p.pKy5 * gamma2 ) * fz0 );
	const float kyAlpha =
		detail::vMax( 1.0f, p.pKy1 * fz0 * detail::vSin( p.pKy4 * detail::vAtan( fz / denomKy ) ) *
								detail::vMax( 0.2f, 1.0f - p.pKy3 * detail::vAbs( gamma ) ) );
	const float kyGamma = fz * ( p.pKy6 + p.pKy7 * dfz ) * lamMu;
	const float by = kyAlpha / detail::vMax( 1.0e-3f, cy * dy );
	const float shyGamma = kyGamma * gamma / detail::vMax( 1.0f, kyAlpha );
	const float alphaY = alpha + shyGamma;
	const float ey =
		detail::vClamp( ( p.pEy1 + p.pEy2 * dfz ) *
							( 1.0f + p.pEy5 * gamma2 - ( p.pEy3 + p.pEy4 * gamma ) * detail::vSign( alphaY ) ),
						-4.0f, 0.999f );
	const float bya = by * alphaY;
	const float fy0 = dy * detail::vSin( cy * detail::vAtan( bya - ey * ( bya - detail::vAtan( bya ) ) ) );

	// MF6.2 combined-slip weighting functions G_xa(alpha, kappa) and G_yk(kappa, alpha)
	const float tanAlpha = detail::vTan( detail::vClamp( alpha, -1.45f, 1.45f ) );
	const float bXa = p.rBx1 * detail::vCos( detail::vAtan( p.rBx2 * kappa ) );
	const float gXa = detail::vClamp( detail::vCos( p.rCx1 * detail::vAtan( bXa * tanAlpha ) ), 0.02f, 1.0f );

	const float bYk = p.rBy1 * detail::vCos( detail::vAtan( p.rBy2 * ( tanAlpha - p.rBy3 ) ) );
	const float gYk = detail::vClamp( detail::vCos( p.rCy1 * detail::vAtan( bYk * kappa ) ), 0.02f, 1.0f );

	float fx = fx0 * gXa;
	float fy = fy0 * gYk;

	// Enforce strict Pacejka friction ellipse: (Fx / Dx)^2 + (Fy / Dy)^2 <= 1.
	const float nx = fx / detail::vMax( 1.0e-3f, dx );
	const float ny = fy / detail::vMax( 1.0e-3f, dy );
	const float util = detail::vSqrt( nx * nx + ny * ny );
	if ( util > 1.0f ) {
		const float invU = 1.0f / util;
		fx *= invU;
		fy *= invU;
	}

	// Self-aligning torque Mz = -trail * Fy * cos(atan(bya))
	const float trailFactor = detail::vCos( detail::vAtan( 0.65f * bya ) );
	out.fxN = fx;
	out.fyN = fy;
	out.mzAlignNm = -p.pneumaticTrailM * trailFactor * fy;
	out.muX = muX;
	out.muY = muY;
	out.gxa = gXa;
	out.gyk = gYk;
	out.combinedUtilization = detail::vMin( util, 1.0f );
	return out;
}

// Ackermann steering geometry (+steerRad = left turn: inner left wheel steers sharper than outer right).
ORRA_VEH_INLINE void computeAckermannSteerAngles( float centerSteerRad, float wheelbaseM, float trackWidthM,
												  float ackermannFactor, float& outLeftRad,
												  float& outRightRad ) ORRA_VEH_NOEXCEPT {
	const float steer = detail::vClamp( detail::vFiniteOr( centerSteerRad, 0.0f ), -1.1f, 1.1f );
	const float absSteer = detail::vAbs( steer );
	if ( absSteer < 1.0e-5f || wheelbaseM <= 1.0e-3f || trackWidthM <= 1.0e-3f ) {
		outLeftRad = steer;
		outRightRad = steer;
		return;
	}
	const float rCenter = wheelbaseM / detail::vTan( absSteer );
	const float halfW = 0.5f * trackWidthM;
	const float ack = detail::vClamp( detail::vFiniteOr( ackermannFactor, 1.0f ), 0.0f, 1.0f );
	const float innerAck = detail::vAtan( wheelbaseM / detail::vMax( 0.25f * trackWidthM, rCenter - halfW ) );
	const float outerAck = detail::vAtan( wheelbaseM / ( rCenter + halfW ) );
	const float inner = absSteer + ack * ( innerAck - absSteer );
	const float outer = absSteer + ack * ( outerAck - absSteer );
	if ( steer > 0.0f ) {
		outLeftRad = inner;
		outRightRad = outer;
	} else {
		outLeftRad = -outer;
		outRightRad = -inner;
	}
}

// ============================================================================
// Domain 2: Tracked / Armored Vehicle Bekker-Wong Soil Sinkage & Shear Kernels
// ============================================================================

struct BekkerSoilParams {
	float cohesionPa ORRA_VEH_INIT( 1000.0f );
	float frictionAngleRad ORRA_VEH_INIT( 0.52f );
	float shearDeformationKm ORRA_VEH_INIT( 0.025f );
	float kc ORRA_VEH_INIT( 13190.0f );
	float kphi ORRA_VEH_INIT( 692200.0f );
	float exponentN ORRA_VEH_INIT( 0.85f );
};

// Bekker pressure-sinkage equation: z = (p / (k_c / b + k_phi))^(1/n),
// compaction resistance R_c = b * (k_c / b + k_phi) * z^(n+1) / (n+1).
ORRA_VEH_INLINE void evaluateBekkerSinkageAndCompaction( float normalLoadN, float trackWidthM,
														 float contactLengthM, const BekkerSoilParams& soil,
														 float wetnessSoftening01, float& outSinkageM,
														 float& outCompactionResistanceN ) ORRA_VEH_NOEXCEPT {
	const float fz = detail::vMax( 0.0f, detail::vFiniteOr( normalLoadN, 0.0f ) );
	const float b = detail::vMax( 0.05f, detail::vFiniteOr( trackWidthM, 0.5f ) );
	const float l = detail::vMax( 0.1f, detail::vFiniteOr( contactLengthM, 3.0f ) );
	if ( fz <= 1.0e-3f ) {
		outSinkageM = 0.0f;
		outCompactionResistanceN = 0.0f;
		return;
	}
	const float wetSoft = detail::vClamp( detail::vFiniteOr( wetnessSoftening01, 0.0f ), 0.0f, 0.92f );
	const float softScale = 1.0f - wetSoft;
	const float n = detail::vClamp( detail::vFiniteOr( soil.exponentN, 0.85f ), 0.25f, 2.0f );
	const float kEq = detail::vMax( 500.0f, ( soil.kc / b + soil.kphi ) * softScale );
	const float pressurePa = fz / ( b * l );
	const float zRaw = detail::vPow( pressurePa / kEq, 1.0f / n );
	outSinkageM = detail::vClamp( zRaw, 0.0f, 1.2f );
	outCompactionResistanceN = b * kEq * detail::vPow( outSinkageM, n + 1.0f ) / ( n + 1.0f );
}

// Wong-Janosi-Hanamoto shear stress tau(j) = (c + p * tan(phi)) * (1 - exp(-|j| / K)).
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float
evaluateWongTrackShearStress( float normalPressurePa, float shearDispM,
							  const BekkerSoilParams& soil ) ORRA_VEH_NOEXCEPT {
	const float p = detail::vMax( 0.0f, detail::vFiniteOr( normalPressurePa, 0.0f ) );
	const float j = detail::vAbs( detail::vFiniteOr( shearDispM, 0.0f ) );
	const float kM = detail::vMax( 1.0e-4f, detail::vFiniteOr( soil.shearDeformationKm, 0.025f ) );
	const float tauMax = detail::vMax( 0.0f, soil.cohesionPa ) +
						 p * detail::vTan( detail::vClamp( soil.frictionAngleRad, 0.0f, 1.2f ) );
	return tauMax * ( 1.0f - detail::vExp( -j / kM ) );
}

// ============================================================================
// Domain 3: Aviation Thin-Airfoil Lift/Drag/Stall & Rotorcraft BEMT / VRS
// ============================================================================

struct AirfoilParams {
	float clAlphaPerRad ORRA_VEH_INIT( 5.4f );
	float zeroLiftAlphaRad ORRA_VEH_INIT( -0.035f );
	float stallAlphaPosRad ORRA_VEH_INIT( 0.26f );
	float stallAlphaNegRad ORRA_VEH_INIT( -0.22f );
	float clMax ORRA_VEH_INIT( 1.55f );
	float clMin ORRA_VEH_INIT( -1.15f );
	float cd0 ORRA_VEH_INIT( 0.024f );
	float aspectRatio ORRA_VEH_INIT( 7.5f );
	float oswaldEfficiencyE ORRA_VEH_INIT( 0.80f );
	float flatPlatePeakCd ORRA_VEH_INIT( 1.28f );
	float flapClDelta ORRA_VEH_INIT( 0.55f );
	float flapCdDelta ORRA_VEH_INIT( 0.045f );
	float controlSlopePerRad ORRA_VEH_INIT( 2.8f );
	float cm0 ORRA_VEH_INIT( -0.02f );
};

struct AirfoilEvalOutput {
	float cl ORRA_VEH_INIT( 0.0f );
	float cdInduced ORRA_VEH_INIT( 0.0f );
	float cdProfile ORRA_VEH_INIT( 0.0f );
	float cdTotal ORRA_VEH_INIT( 0.0f );
	float cm ORRA_VEH_INIT( 0.0f );
	float stallFactor01 ORRA_VEH_INIT( 0.0f );
};

// Thin-airfoil linear lift curve with smooth post-stall drop into flat-plate sin(2*alpha) regime
// and lifting-line induced drag CDi = CL^2 / (pi * AR * e).
ORRA_VEH_NODISCARD ORRA_VEH_INLINE AirfoilEvalOutput
evaluateThinAirfoilWithStall( const AirfoilParams& af, float alphaRad, float controlDeflectionRad, float flap01,
							  float postStallBlendRad ) ORRA_VEH_NOEXCEPT {
	AirfoilEvalOutput out{};
	const float a = detail::vClamp( detail::vFiniteOr( alphaRad, 0.0f ), -kVehiclePi, kVehiclePi );
	const float ctrl = detail::vClamp( detail::vFiniteOr( controlDeflectionRad, 0.0f ), -0.75f, 0.75f );
	const float flap = detail::vClamp( detail::vFiniteOr( flap01, 0.0f ), 0.0f, 1.0f );
	const float blendW = detail::vMax( 0.015f, detail::vFiniteOr( postStallBlendRad, 0.08f ) );

	const float aEff = a - af.zeroLiftAlphaRad;
	const float clAttachedRaw = af.clAlphaPerRad * aEff + af.controlSlopePerRad * ctrl + af.flapClDelta * flap;
	const float clAttached = detail::vClamp( clAttachedRaw, af.clMin, af.clMax + af.flapClDelta * flap );

	const float posStall = detail::vSmoothstep( af.stallAlphaPosRad, af.stallAlphaPosRad + blendW, a );
	const float negStall = detail::vSmoothstep( -af.stallAlphaNegRad, -af.stallAlphaNegRad + blendW, -a );
	const float stall = detail::vMax( posStall, negStall );

	// Post-stall flat-plate approximation: CL_post ~ 0.92 * sin(2 * alpha), drops cleanly below CL_max.
	const float clPost = 0.92f * detail::vSin( 2.0f * a ) + 0.25f * ctrl * detail::vCos( a );
	const float cl = clAttached * ( 1.0f - stall ) + clPost * stall;

	const float ar = detail::vMax( 0.5f, detail::vFiniteOr( af.aspectRatio, 7.0f ) );
	const float e = detail::vClamp( detail::vFiniteOr( af.oswaldEfficiencyE, 0.8f ), 0.2f, 1.05f );
	const float cdi = ( cl * cl ) / ( kVehiclePi * ar * e );
	const float sinA = detail::vSin( a );
	const float cdSeparated = af.flatPlatePeakCd * ( sinA * sinA );
	const float cdProf = detail::vMax( 0.002f, af.cd0 ) + af.flapCdDelta * flap + stall * cdSeparated;

	out.cl = cl;
	out.cdInduced = cdi;
	out.cdProfile = cdProf;
	out.cdTotal = cdProf + cdi;
	out.cm = af.cm0 - 0.12f * ctrl - 0.15f * stall * detail::vSign( a );
	out.stallFactor01 = stall;
	return out;
}

// Rotorcraft induced inflow velocity via momentum theory (climb & windmill brake states)
// and Leishman empirical Vortex Ring State (VRS) polynomial for -2 < Vc/vh < 0.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float
evaluateRotorInducedVelocityBemt( float thrustN, float airDensityKgM3, float diskAreaM2, float climbVelMps,
								  float horizSpeedMps, float vrsAdvanceWashoutRatio, float& outVrsSeverity01,
								  float& outHoverInducedVelMps ) ORRA_VEH_NOEXCEPT {
	const float rho = detail::vMax( 0.05f, detail::vFiniteOr( airDensityKgM3, 1.225f ) );
	const float area = detail::vMax( 0.1f, detail::vFiniteOr( diskAreaM2, 50.0f ) );
	const float thrust = detail::vMax( 10.0f, detail::vFiniteOr( thrustN, 10.0f ) );
	const float vh = detail::vSqrt( thrust / ( 2.0f * rho * area ) );
	outHoverInducedVelMps = vh;

	const float vc = detail::vFiniteOr( climbVelMps, 0.0f );
	const float vx = detail::vAbs( detail::vFiniteOr( horizSpeedMps, 0.0f ) );
	const float muZ = vc / detail::vMax( 0.25f, vh );
	const float muX = vx / detail::vMax( 0.25f, vh );

	outVrsSeverity01 = 0.0f;
	if ( muZ >= 0.0f ) {
		// Exact climb / hover momentum theory including forward flight Glauert inflow reduction.
		const float viClimb = -0.5f * vc + detail::vSqrt( 0.25f * vc * vc + vh * vh );
		const float forwardBlend = 1.0f / detail::vSqrt( 1.0f + muX * muX );
		return detail::vMax( 0.1f, viClimb * ( 0.35f + 0.65f * forwardBlend ) );
	}

	if ( muZ <= -2.0f ) {
		// Windmill brake state (autorotation / high-speed vertical descent).
		const float disc = detail::vMax( 0.0f, 0.25f * muZ * muZ - 1.0f );
		const float viRatio = detail::vMax( 0.1f, -0.5f * muZ - detail::vSqrt( disc ) );
		return viRatio * vh;
	}

	// Vortex Ring State (-2 < muZ < 0): Leishman Ch. 2 empirical quartic polynomial
	// vi/vh = k0 + k1*muZ + k2*muZ^2 + k3*muZ^3 + k4*muZ^4, attenuated by forward advance muX.
	const float m2 = muZ * muZ;
	const float m3 = m2 * muZ;
	const float m4 = m2 * m2;
	const float viVrsRatio =
		detail::vClamp( 1.0f - 1.125f * muZ - 1.372f * m2 - 1.718f * m3 - 0.655f * m4, 0.5f, 2.4f );
	const float viGlauert = vh / detail::vSqrt( 1.0f + muX * muX + 0.25f * m2 );

	// Peak VRS occurs around descent ratio -muZ in [0.4, 1.4] at low forward advance speed.
	const float descentRatio = -muZ;
	const float washout = detail::vMax( 0.08f, detail::vFiniteOr( vrsAdvanceWashoutRatio, 0.35f ) );
	const float horizAtten = 1.0f - detail::vSmoothstep( 0.15f * washout, washout, muX );
	const float descentBand = detail::vSmoothstep( 0.20f, 0.65f, descentRatio ) *
							  ( 1.0f - detail::vSmoothstep( 1.45f, 1.95f, descentRatio ) );
	outVrsSeverity01 = detail::vClamp( descentBand * horizAtten, 0.0f, 1.0f );
	return viGlauert * ( 1.0f - horizAtten ) + ( viVrsRatio * vh ) * horizAtten;
}

// ============================================================================
// Domain 4: Watercraft Froude Planing Lift & Waterjet Kernels
// ============================================================================

ORRA_VEH_NODISCARD ORRA_VEH_INLINE float
evaluateFroudePlaningBlend( float speedMps, float waterlineLengthM, float gravityMps2, float fnOnset,
							float fnFull, float& outFroudeNumber ) ORRA_VEH_NOEXCEPT {
	const float v = detail::vMax( 0.0f, detail::vFiniteOr( speedMps, 0.0f ) );
	const float l = detail::vMax( 0.25f, detail::vFiniteOr( waterlineLengthM, 5.0f ) );
	const float g = detail::vMax( 0.1f, detail::vFiniteOr( gravityMps2, kVehicleStdGravityMps2 ) );
	outFroudeNumber = v / detail::vSqrt( g * l );
	return detail::vSmoothstep( fnOnset, detail::vMax( fnOnset + 0.05f, fnFull ), outFroudeNumber );
}

// Savitsky planing lift force for a prismatic hull with deadrise angle beta and trim angle tau.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float evaluateSavitskyPlaningLift( float speedMps, float waterDensityKgM3,
																	  float beamM, float trimRad,
																	  float deadriseRad,
																	  float planingBlend01 ) ORRA_VEH_NOEXCEPT {
	const float v = detail::vMax( 0.0f, detail::vFiniteOr( speedMps, 0.0f ) );
	const float rho = detail::vMax( 100.0f, detail::vFiniteOr( waterDensityKgM3, 1025.0f ) );
	const float b = detail::vMax( 0.1f, detail::vFiniteOr( beamM, 2.0f ) );
	const float blend = detail::vClamp( detail::vFiniteOr( planingBlend01, 0.0f ), 0.0f, 1.0f );
	if ( v <= 0.05f || blend <= 1.0e-5f ) {
		return 0.0f;
	}
	// Effective trim angle (minimum running trim of ~2.5 deg when planing on water surface).
	const float tauDeg = detail::vClamp( detail::vFiniteOr( trimRad, 0.05f ) * kVehicleRadToDeg, 1.5f, 15.0f );
	const float betaDeg =
		detail::vClamp( detail::vFiniteOr( deadriseRad, 0.26f ) * kVehicleRadToDeg, 0.0f, 45.0f );
	// Savitsky C_L0 ~ 0.012 * tau^1.1 (flat plate) reduced by deadrise factor (1 - 0.0065*beta).
	const float cl0 = 0.012f * detail::vPow( tauDeg, 1.1f );
	const float clBeta = detail::vMax( 0.01f, cl0 * ( 1.0f - 0.0065f * betaDeg ) );
	return 0.5f * rho * v * v * b * b * clBeta * blend;
}

// Waterjet momentum thrust: T = m_dot * max(0, v_jet - v_inlet).
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float evaluateWaterjetThrust( float throttleCmd, float inletSpeedMps,
																 float maxMassFlowKgS,
																 float maxJetVelMps ) ORRA_VEH_NOEXCEPT {
	const float cmd = detail::vClamp( detail::vFiniteOr( throttleCmd, 0.0f ), -1.0f, 1.0f );
	const float absCmd = detail::vAbs( cmd );
	if ( absCmd <= 1.0e-5f ) {
		return 0.0f;
	}
	const float mdot = detail::vMax( 0.0f, maxMassFlowKgS ) * absCmd;
	const float vJet = detail::vMax( 0.0f, maxJetVelMps ) * ( 0.25f + 0.75f * absCmd );
	const float vIn = detail::vMax( 0.0f, detail::vFiniteOr( inletSpeedMps, 0.0f ) );
	if ( cmd >= 0.0f ) {
		return mdot * detail::vMax( 0.0f, vJet - vIn );
	}
	// Reverse bucket redirects jet forward at ~65% efficiency.
	return -0.65f * mdot * vJet;
}

// ============================================================================
// Domain 5: Mechanical Machinery Pure Coupling Kernels
// ============================================================================

// Gear mesh coupling with gear ratio N = omega_in / omega_out, angular backlash deadzone,
// and directional mesh efficiency eta in (0, 1] (strictly passive energy dissipation).
ORRA_VEH_INLINE void evaluateGearMeshTorque( float thetaInRad, float omegaInRadS, float thetaOutRad,
											 float omegaOutRadS, float gearRatio, float backlashRad,
											 float meshStiffnessNmRad, float meshDampingNmsRad,
											 float efficiency, float& outTorqueOnInNm, float& outTorqueOnOutNm,
											 float& outMeshPenetrationRad ) ORRA_VEH_NOEXCEPT {
	const float n = detail::vMax( 0.05f, detail::vFiniteOr( gearRatio, 1.0f ) );
	const float halfBacklash = 0.5f * detail::vMax( 0.0f, detail::vFiniteOr( backlashRad, 0.0f ) );
	const float k = detail::vMax( 0.0f, detail::vFiniteOr( meshStiffnessNmRad, 18000.0f ) );
	const float c = detail::vMax( 0.0f, detail::vFiniteOr( meshDampingNmsRad, 45.0f ) );
	const float eta = detail::vClamp( detail::vFiniteOr( efficiency, 0.95f ), 0.1f, 1.0f );

	// Relative tooth angle on input shaft side: delta = theta_in - N * theta_out.
	const float relAngle = detail::vFiniteOr( thetaInRad, 0.0f ) - n * detail::vFiniteOr( thetaOutRad, 0.0f );
	const float relVel = detail::vFiniteOr( omegaInRadS, 0.0f ) - n * detail::vFiniteOr( omegaOutRadS, 0.0f );

	float penetration = 0.0f;
	if ( relAngle > halfBacklash ) {
		penetration = relAngle - halfBacklash;
	} else if ( relAngle < -halfBacklash ) {
		penetration = relAngle + halfBacklash;
	}
	outMeshPenetrationRad = penetration;
	if ( penetration == 0.0f ) {
		outTorqueOnInNm = 0.0f;
		outTorqueOnOutNm = 0.0f;
		return;
	}

	// Elastic + viscous contact torque referred to the input pinion.
	float tauPinion = k * penetration + c * relVel;
	// Teeth only push on the contacted flank (no tensile adhesion across backlash gap).
	if ( penetration > 0.0f ) {
		tauPinion = detail::vMax( 0.0f, tauPinion );
	} else {
		tauPinion = detail::vMin( 0.0f, tauPinion );
	}

	// Power flow direction determines which shaft absorbs the (1 - eta) friction loss:
	// Input driving output (tauPinion * omegaIn >= 0): tau_out = eta * N * tauPinion.
	// Output back-driving input: tau_in absorbs loss (tau_out = N * tauPinion / eta? No,
	// driving side supplies tau_out = N * tauPinion and driven input receives eta * tauPinion).
	if ( tauPinion * omegaInRadS >= 0.0f ) {
		outTorqueOnInNm = -tauPinion;
		outTorqueOnOutNm = eta * n * tauPinion;
	} else {
		outTorqueOnInNm = -eta * tauPinion;
		outTorqueOnOutNm = n * tauPinion;
	}
}

// Capstan / Euler-Eytelwein flat-belt maximum transmissible torque at pulley radius R:
//   T_tight / T_slack <= exp(mu * theta),  T_tight + T_slack = 2 * T0
//   => tau_max = R * 2 * T0 * (exp(mu*theta) - 1) / (exp(mu*theta) + 1).
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float
evaluateCapstanBeltTorqueLimit( float pretensionN, float frictionMu, float wrapAngleRad,
								float pulleyRadiusM ) ORRA_VEH_NOEXCEPT {
	const float t0 = detail::vMax( 0.0f, detail::vFiniteOr( pretensionN, 0.0f ) );
	const float mu = detail::vMax( 0.0f, detail::vFiniteOr( frictionMu, 0.3f ) );
	const float theta = detail::vClamp( detail::vFiniteOr( wrapAngleRad, kVehiclePi ), 0.05f, kVehicleTwoPi );
	const float r = detail::vMax( 1.0e-3f, detail::vFiniteOr( pulleyRadiusM, 0.1f ) );
	const float eMuTheta = detail::vExp( detail::vMin( 20.0f, mu * theta ) );
	return r * 2.0f * t0 * ( eMuTheta - 1.0f ) / ( eMuTheta + 1.0f );
}

// Net hydraulic / pneumatic actuator output force along cylinder axis.
ORRA_VEH_NODISCARD ORRA_VEH_INLINE float
evaluateLinearPistonForce( float capPressurePa, float rodPressurePa, float capAreaM2, float rodAreaM2,
						   float velocityMps, float sealCoulombFrictionN,
						   float viscousDampingNsM ) ORRA_VEH_NOEXCEPT {
	const float pCap = detail::vMax( 0.0f, detail::vFiniteOr( capPressurePa, 0.0f ) );
	const float pRod = detail::vMax( 0.0f, detail::vFiniteOr( rodPressurePa, 0.0f ) );
	const float aCap = detail::vMax( 0.0f, detail::vFiniteOr( capAreaM2, 0.0f ) );
	const float aRod = detail::vMax( 0.0f, detail::vFiniteOr( rodAreaM2, 0.0f ) );
	const float v = detail::vFiniteOr( velocityMps, 0.0f );
	const float fPress = pCap * aCap - pRod * aRod;
	const float fVisc = detail::vMax( 0.0f, viscousDampingNsM ) * v;
	const float fCoul = detail::vMax( 0.0f, sealCoulombFrictionN ) * ( v / detail::vSqrt( v * v + 1.0e-4f ) );
	return fPress - fVisc - fCoul;
}

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<VehQuat> && std::is_standard_layout_v<VehQuat> );
static_assert( std::is_trivially_copyable_v<RigidBodyKinematics6D> &&
			   std::is_standard_layout_v<RigidBodyKinematics6D> );
static_assert( std::is_trivially_copyable_v<PacejkaMf62Params> &&
			   std::is_standard_layout_v<PacejkaMf62Params> );
static_assert( std::is_trivially_copyable_v<PacejkaEvalOutput> &&
			   std::is_standard_layout_v<PacejkaEvalOutput> );
static_assert( std::is_trivially_copyable_v<BekkerSoilParams> && std::is_standard_layout_v<BekkerSoilParams> );
static_assert( std::is_trivially_copyable_v<AirfoilParams> && std::is_standard_layout_v<AirfoilParams> );
static_assert( std::is_trivially_copyable_v<AirfoilEvalOutput> &&
			   std::is_standard_layout_v<AirfoilEvalOutput> );
#endif

} // namespace vehicles
} // namespace physics
} // namespace engine

#undef ORRA_VEH_CONST
#undef ORRA_VEH_INIT
#undef ORRA_VEH_INLINE
#undef ORRA_VEH_NOEXCEPT
#undef ORRA_VEH_NODISCARD

#endif // ORRA_ENGINE_PHYSICS_VEHICLES_VEHICLE_AND_MACHINERY_DYNAMICS_H_INCLUDED
