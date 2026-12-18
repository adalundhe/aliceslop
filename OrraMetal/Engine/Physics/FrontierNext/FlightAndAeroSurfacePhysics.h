#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_H_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Flight & Deformable Aerodynamic Surface Physics
// Pure C++20 / Portable POD ABI & Single-Source-of-Truth Analytical Kernels
//
// Physics Foundations:
//   1. Blade-Element & Prandtl Lifting-Line Theory:
//        - Full 360-degree airfoil polar (C_L(alpha), C_D(alpha), C_m(alpha))
//          across attached linear lift, smooth stall break, Viterna-Corrigan
//          post-stall flat-plate regime, and Strouhal post-stall buffet oscillation.
//        - Control-surface deflection (aileron, elevator, rudder, flaps, spoilers).
//        - Prandtl induced drag C_Di = phi_GE * C_L^2 / (pi * e * AR) with
//          Wieselsberger / McCormick ground-effect factor:
//            phi_GE(h/b) = (16 * h / b)^2 / (1 + (16 * h / b)^2).
//   2. Rotorcraft Blade-Element Momentum Theory (BEMT):
//        - Annular & azimuthal blade-element integration with collective & cyclic.
//        - Momentum / Glauert / Leishman Vortex-Ring State (VRS) inflow with
//          thrust-loss & shudder band, plus engine-out autorotation RPM recovery.
//   3. Deformable Aerodynamic Sails, Cloaks, Gliders & Parachutes:
//        - Per-triangle membrane lift + normal pressure drag + canopy billowing
//          driven by live 3D wind shear vectors.
//
// Coordinate frame (right-handed Z-up SI: meters, kg, s, N, Pa, rad):
//   World: +Z up, gravity = (0, 0, -g).
//   Body:  +X forward (nose), +Y left (port), +Z up.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_FLT_CONST static constant constexpr
#define ORRA_FLT_INIT( ... )
#define ORRA_FLT_INLINE inline
#define ORRA_FLT_THREAD thread
#define ORRA_FLT_NOEXCEPT
#define ORRA_FLT_NODISCARD
#define ORRA_FLT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_FLT_CONST inline constexpr
#define ORRA_FLT_INIT( ... ) = __VA_ARGS__
#define ORRA_FLT_INLINE inline
#define ORRA_FLT_THREAD
#define ORRA_FLT_NOEXCEPT noexcept
#define ORRA_FLT_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_FLT_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_FLT_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

// ============================================================================
// Immutable Aerodynamic & Mathematical Constants (ISA / Prandtl / Leishman)
// ============================================================================
ORRA_FLT_CONST float kFlightPi = 3.14159265358979323846f;
ORRA_FLT_CONST float kFlightTwoPi = 6.28318530717958647692f;
ORRA_FLT_CONST float kFlightHalfPi = 1.57079632679489661923f;
ORRA_FLT_CONST float kFlightDegToRad = 0.01745329251994329577f;
ORRA_FLT_CONST float kFlightRadToDeg = 57.2957795130823208768f;
ORRA_FLT_CONST float kFlightStdGravityMps2 = 9.80665f;
ORRA_FLT_CONST float kFlightSeaLevelAirDensityKgM3 = 1.225f;

ORRA_FLT_CONST uint32_t kMaxFlightAeroElements = 24u;
ORRA_FLT_CONST uint32_t kMaxRotorRadialStations = 12u;
ORRA_FLT_CONST uint32_t kMaxRotorAzimuthStations = 12u;

enum FlightControlSurfaceKind : uint32_t {
	kFlightCtrlNone = 0u,
	kFlightCtrlAileronLeft = 1u,
	kFlightCtrlAileronRight = 2u,
	kFlightCtrlElevator = 3u,
	kFlightCtrlRudder = 4u,
	kFlightCtrlFlap = 5u,
	kFlightCtrlSpoiler = 6u,
};

enum AeroClothPatchKind : uint32_t {
	kAeroClothSail = 0u,
	kAeroClothCloak = 1u,
	kAeroClothGliderWing = 2u,
	kAeroClothParachute = 3u,
};

// ============================================================================
// Portable Packed Vector & Quaternion Primitives (Zero Hidden Padding)
// ============================================================================
struct FlightVec3 {
	float x ORRA_FLT_INIT( 0.0f );
	float y ORRA_FLT_INIT( 0.0f );
	float z ORRA_FLT_INIT( 0.0f );
};
static_assert( sizeof( FlightVec3 ) == 12u, "FlightVec3 ABI must be 12 bytes" );

struct FlightQuat {
	float x ORRA_FLT_INIT( 0.0f );
	float y ORRA_FLT_INIT( 0.0f );
	float z ORRA_FLT_INIT( 0.0f );
	float w ORRA_FLT_INIT( 1.0f );
};
static_assert( sizeof( FlightQuat ) == 16u, "FlightQuat ABI must be 16 bytes" );

namespace flight_detail {

ORRA_FLT_NODISCARD ORRA_FLT_INLINE bool fIsFinite( float x ) ORRA_FLT_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fFiniteOr( float x, float fallback ) ORRA_FLT_NOEXCEPT {
	return fIsFinite( x ) ? x : fallback;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fMin( float a, float b ) ORRA_FLT_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fMax( float a, float b ) ORRA_FLT_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fClamp( float x, float lo, float hi ) ORRA_FLT_NOEXCEPT {
	return fMin( fMax( x, lo ), hi );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fAbs( float x ) ORRA_FLT_NOEXCEPT {
	return ( x < 0.0f ) ? -x : x;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fSign( float x ) ORRA_FLT_NOEXCEPT {
	return ( x > 0.0f ) ? 1.0f : ( ( x < 0.0f ) ? -1.0f : 0.0f );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fDiv( float a, float b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fSqrt( float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float c = fMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( c );
#else
	return std::sqrt( c );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fSin( float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fCos( float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fAtan2( float y, float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	if ( y == 0.0f && x == 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fAsin( float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float c = fClamp( x, -1.0f, 1.0f );
	return fAtan2( c, fSqrt( fMax( 0.0f, 1.0f - c * c ) ) );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fExp( float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float c = fClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float fSmoothstep( float e0, float e1, float x ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float span = e1 - e0;
	if ( fAbs( span ) <= 1.0e-7f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = fClamp( fDiv( x - e0, span ), 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vMake( float x, float y, float z ) ORRA_FLT_NOEXCEPT {
	FlightVec3 v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vAdd( FlightVec3 a, FlightVec3 b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	return vMake( a.x + b.x, a.y + b.y, a.z + b.z );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vSub( FlightVec3 a, FlightVec3 b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	return vMake( a.x - b.x, a.y - b.y, a.z - b.z );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vScale( FlightVec3 a, float s ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	return vMake( a.x * s, a.y * s, a.z * s );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float vDot( FlightVec3 a, FlightVec3 b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vCross( FlightVec3 a, FlightVec3 b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	return vMake( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float vLenSq( FlightVec3 a ) ORRA_FLT_NOEXCEPT {
	return vDot( a, a );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE float vLen( FlightVec3 a ) ORRA_FLT_NOEXCEPT {
	return fSqrt( vLenSq( a ) );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 vNormalizeOr( FlightVec3 a, FlightVec3 fallback ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float l2 = vLenSq( a );
	if ( !fIsFinite( l2 ) || l2 <= 1.0e-12f ) {
		return fallback;
	}
	return vScale( a, fDiv( 1.0f, fSqrt( l2 ) ) );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightQuat qIdentity() ORRA_FLT_NOEXCEPT {
	FlightQuat q;
	q.x = 0.0f;
	q.y = 0.0f;
	q.z = 0.0f;
	q.w = 1.0f;
	return q;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightQuat qNormalize( FlightQuat q ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !fIsFinite( n2 ) || n2 <= 1.0e-12f ) {
		return qIdentity();
	}
	const float inv = fDiv( 1.0f, fSqrt( n2 ) );
	FlightQuat out;
	out.x = q.x * inv;
	out.y = q.y * inv;
	out.z = q.z * inv;
	out.w = q.w * inv;
	return out;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightQuat qMul( FlightQuat a, FlightQuat b ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	FlightQuat out;
	out.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	out.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	out.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	out.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return out;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightQuat qConjugate( FlightQuat q ) ORRA_FLT_NOEXCEPT {
	FlightQuat out;
	out.x = -q.x;
	out.y = -q.y;
	out.z = -q.z;
	out.w = q.w;
	return out;
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 qRotate( FlightQuat q, FlightVec3 v ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	const FlightVec3 u = vMake( q.x, q.y, q.z );
	const FlightVec3 t = vScale( vCross( u, v ), 2.0f );
	return vAdd( vAdd( v, vScale( t, q.w ) ), vCross( u, t ) );
}

ORRA_FLT_NODISCARD ORRA_FLT_INLINE FlightVec3 qRotateInv( FlightQuat q, FlightVec3 v ) ORRA_FLT_NOEXCEPT {
	return qRotate( qConjugate( q ), v );
}

} // namespace flight_detail

// ============================================================================
// Domain 1: Full 360-Degree Airfoil Polar, Prandtl Lifting-Line,
//           Post-Stall Buffet & Wieselsberger Ground Effect
// ============================================================================

struct alignas( 16 ) AirfoilPolar360Params {
	float sectionClAlphaPerRad ORRA_FLT_INIT( 6.10f );     // 2D thin-airfoil lift slope a_0 (~2*pi)
	float zeroLiftAlphaRad ORRA_FLT_INIT( -0.035f );       // zero-lift AoA alpha_0 (cambered airfoil)
	float stallAlphaPosRad ORRA_FLT_INIT( 0.244f );        // positive stall onset (~14 deg)
	float stallAlphaNegRad ORRA_FLT_INIT( -0.210f );       // negative stall onset (~-12 deg)
	float postStallBlendRad ORRA_FLT_INIT( 0.085f );       // stall break transition width (rad)
	float clMax ORRA_FLT_INIT( 1.52f );                    // attached peak C_L
	float clMin ORRA_FLT_INIT( -1.18f );                   // inverted peak C_L
	float cd0 ORRA_FLT_INIT( 0.018f );                     // zero-lift profile drag C_D0
	float aspectRatio ORRA_FLT_INIT( 8.0f );               // finite wing AR = b^2 / S
	float oswaldEfficiencyE ORRA_FLT_INIT( 0.82f );        // span efficiency factor e
	float flatPlatePeakCd ORRA_FLT_INIT( 1.32f );          // 90 deg flat-plate drag coefficient
	float postStallLiftPeak ORRA_FLT_INIT( 0.82f );        // post-stall peak sin(2*alpha) amplitude
	float controlEffectivenessTau ORRA_FLT_INIT( 0.48f );  // control deflection dAlpha0/dDelta
	float flapClDelta ORRA_FLT_INIT( 0.60f );              // full-flap C_L boost
	float flapCdDelta ORRA_FLT_INIT( 0.048f );             // full-flap drag penalty
	float spoilerDragDelta ORRA_FLT_INIT( 0.35f );         // full-spoiler drag & lift dump
	float cm0 ORRA_FLT_INIT( -0.035f );                    // zero-lift pitching moment C_m0
	float buffetClAmplitude ORRA_FLT_INIT( 0.16f );        // post-stall Strouhal lift buffet amplitude
	float buffetStrouhalNumber ORRA_FLT_INIT( 0.21f );     // bluff-body wake Strouhal number St
	float groundEffectMinFactor ORRA_FLT_INIT( 0.32f );    // physical lower bound on phi_GE
};
static_assert( sizeof( AirfoilPolar360Params ) == 80u, "AirfoilPolar360Params ABI must be 80 bytes" );

struct alignas( 16 ) AirfoilPolar360Output {
	float clSteady ORRA_FLT_INIT( 0.0f );
	float clTotal ORRA_FLT_INIT( 0.0f );
	float cdProfile ORRA_FLT_INIT( 0.0f );
	float cdInducedFreeAir ORRA_FLT_INIT( 0.0f );
	float cdInduced ORRA_FLT_INIT( 0.0f );
	float cdTotal ORRA_FLT_INIT( 0.0f );
	float cmTotal ORRA_FLT_INIT( 0.0f );
	float stallFactor01 ORRA_FLT_INIT( 0.0f );
	float groundEffectFactor ORRA_FLT_INIT( 1.0f );
	float buffetClDelta ORRA_FLT_INIT( 0.0f );
	float buffetIntensity01 ORRA_FLT_INIT( 0.0f );
	float effectiveLiftSlope ORRA_FLT_INIT( 0.0f );
};
static_assert( sizeof( AirfoilPolar360Output ) == 48u, "AirfoilPolar360Output ABI must be 48 bytes" );

// Wieselsberger / McCormick ground-effect induced-drag multiplier phi_GE(h/b):
//   phi_GE = (16 * h / b)^2 / (1 + (16 * h / b)^2), approaching 1.0 in free air.
ORRA_FLT_NODISCARD ORRA_FLT_INLINE float
evaluateWieselsbergerGroundEffect( float altitudeAboveGroundM, float wingspanM,
								   float minFactor ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	using namespace flight_detail;
	const float b = fMax( 0.25f, fFiniteOr( wingspanM, 10.0f ) );
	const float h = fFiniteOr( altitudeAboveGroundM, 1000.0f );
	if ( h >= 4.0f * b ) {
		return 1.0f;
	}
	const float hRatio = fMax( 0.02f, fDiv( fMax( 0.0f, h ), b ) );
	const float k = 16.0f * hRatio;
	const float k2 = k * k;
	const float phi = fDiv( k2, 1.0f + k2 );
	return fClamp( phi, fClamp( minFactor, 0.15f, 0.95f ), 1.0f );
}

// Full 360-degree airfoil polar with Prandtl finite-wing lifting-line correction,
// stall break, post-stall Strouhal buffet oscillation, control surfaces & ground effect.
ORRA_FLT_NODISCARD ORRA_FLT_INLINE AirfoilPolar360Output
evaluateAirfoilPolar360( AirfoilPolar360Params p, float alphaRad, float controlDeflectionRad, float flap01,
						 float spoiler01, float altitudeAboveGroundM, float wingspanM, float airspeedMps,
						 float chordM, float simTimeSec ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	using namespace flight_detail;
	AirfoilPolar360Output out;
	out.clSteady = 0.0f;
	out.clTotal = 0.0f;
	out.cdProfile = 0.0f;
	out.cdInducedFreeAir = 0.0f;
	out.cdInduced = 0.0f;
	out.cdTotal = 0.0f;
	out.cmTotal = 0.0f;
	out.stallFactor01 = 0.0f;
	out.groundEffectFactor = 1.0f;
	out.buffetClDelta = 0.0f;
	out.buffetIntensity01 = 0.0f;
	out.effectiveLiftSlope = 0.0f;

	// Wrap alpha cleanly into [-pi, pi] for exact 360-degree polar behavior.
	float alpha = fFiniteOr( alphaRad, 0.0f );
	while ( alpha > kFlightPi ) {
		alpha -= kFlightTwoPi;
	}
	while ( alpha < -kFlightPi ) {
		alpha += kFlightTwoPi;
	}

	const float ctrl = fClamp( fFiniteOr( controlDeflectionRad, 0.0f ), -0.78f, 0.78f );
	const float flap = fClamp( fFiniteOr( flap01, 0.0f ), 0.0f, 1.0f );
	const float spoiler = fClamp( fFiniteOr( spoiler01, 0.0f ), 0.0f, 1.0f );
	const float ar = fMax( 0.5f, fFiniteOr( p.aspectRatio, 8.0f ) );
	const float e = fClamp( fFiniteOr( p.oswaldEfficiencyE, 0.82f ), 0.2f, 1.05f );
	const float phiGe = evaluateWieselsbergerGroundEffect( altitudeAboveGroundM, wingspanM, p.groundEffectMinFactor );

	// Prandtl lifting-line finite-wing lift-curve slope (augmented in ground effect):
	//   a = a_0 / (1 + phi_GE * a_0 / (pi * e * AR)).
	const float a0 = fMax( 1.0f, fFiniteOr( p.sectionClAlphaPerRad, 6.10f ) );
	const float arDenom = kFlightPi * e * ar;
	const float liftSlope = fDiv( a0, 1.0f + fDiv( phiGe * a0, arDenom ) );

	const float alphaEff = alpha - p.zeroLiftAlphaRad + p.controlEffectivenessTau * ctrl;
	const float spoilerLiftScale = 1.0f - 0.55f * spoiler;
	const float clAttachedRaw = ( liftSlope * alphaEff + p.flapClDelta * flap ) * spoilerLiftScale;
	const float clAttached =
		fClamp( clAttachedRaw, p.clMin, ( p.clMax + p.flapClDelta * flap ) * spoilerLiftScale );

	// Smooth positive, negative, and reversed-flow (> 90 deg) stall factor.
	const float blendW = fMax( 0.015f, fFiniteOr( p.postStallBlendRad, 0.085f ) );
	const float posStall = fSmoothstep( p.stallAlphaPosRad, p.stallAlphaPosRad + blendW, alpha );
	const float negStall = fSmoothstep( -p.stallAlphaNegRad, -p.stallAlphaNegRad + blendW, -alpha );
	const float stall = fMax( posStall, negStall );

	// 360-degree post-stall Viterna-Corrigan / flat-plate regime: drops cleanly below clMax,
	// passes smoothly through 0 at +/-90 deg and +/-180 deg.
	const float sinA = fSin( alpha );
	const float cosA = fCos( alpha );
	const float clPost = p.postStallLiftPeak * fSin( 2.0f * alpha ) + 0.22f * ctrl * cosA;
	const float clSteady = clAttached * ( 1.0f - stall ) + clPost * stall;

	// Post-stall Strouhal vortex-shedding buffet oscillation (active when separated & moving).
	const float speed = fMax( 0.0f, fFiniteOr( airspeedMps, 0.0f ) );
	const float chord = fMax( 0.05f, fFiniteOr( chordM, 1.0f ) );
	const float projectedThick = fMax( 0.12f * chord, chord * fAbs( sinA ) );
	const float stFreqHz = fClamp( fDiv( p.buffetStrouhalNumber * speed, projectedThick ), 1.5f, 45.0f );
	const float tSec = fFiniteOr( simTimeSec, 0.0f );
	const float phase = kFlightTwoPi * stFreqHz * tSec;
	// Buffet peaks in post-stall separation band (stall > 0) and decays near 0 or 180 deg.
	const float buffetEnv = stall * fSmoothstep( 0.05f, 0.40f, fAbs( sinA ) ) * fClamp( fDiv( speed, 8.0f ), 0.0f, 1.0f );
	const float buffetWave = 0.65f * fSin( phase ) + 0.35f * fSin( 1.73f * phase + 0.9f );
	const float buffetClDelta = p.buffetClAmplitude * buffetEnv * buffetWave;
	const float clTotal = clSteady + buffetClDelta;

	// Lifting-line induced drag (free air vs Wieselsberger ground effect).
	const float cdiFreeAir = fDiv( clSteady * clSteady, arDenom );
	const float cdiGe = phiGe * cdiFreeAir;

	// Profile + separated flat-plate + flap + spoiler + buffet drag.
	const float cdSeparated = p.flatPlatePeakCd * ( sinA * sinA );
	const float cdProf = fMax( 0.003f, p.cd0 ) + p.flapCdDelta * flap + p.spoilerDragDelta * spoiler +
						 stall * cdSeparated + 0.18f * fAbs( buffetClDelta );

	// Pitching moment shifts aft from 0.25c toward 0.50c in stall (nose-down restoring moment).
	const float cmAttached = p.cm0 - 0.14f * ctrl - 0.10f * flap;
	const float cmPost = -0.25f * sinA * fAbs( sinA ) * fCos( 0.5f * alpha ) - 0.08f * ctrl * cosA;
	const float cmTotal = cmAttached * ( 1.0f - stall ) + cmPost * stall - 0.06f * buffetClDelta;

	out.clSteady = clSteady;
	out.clTotal = clTotal;
	out.cdProfile = cdProf;
	out.cdInducedFreeAir = cdiFreeAir;
	out.cdInduced = cdiGe;
	out.cdTotal = cdProf + cdiGe;
	out.cmTotal = cmTotal;
	out.stallFactor01 = stall;
	out.groundEffectFactor = phiGe;
	out.buffetClDelta = buffetClDelta;
	out.buffetIntensity01 = buffetEnv;
	out.effectiveLiftSlope = liftSlope;
	return out;
}

// ============================================================================
// Domain 2: Rotorcraft Blade-Element Momentum Theory (BEMT),
//           Vortex-Ring State (VRS) & Engine-Out Autorotation
// ============================================================================

struct alignas( 16 ) RotorcraftBemtParams {
	float rotorRadiusM ORRA_FLT_INIT( 5.4f );
	float rootCutoutRatio ORRA_FLT_INIT( 0.16f );
	float bladeChordM ORRA_FLT_INIT( 0.34f );
	float bladeLinearTwistRad ORRA_FLT_INIT( -0.14f ); // washout twist (tip lower pitch than root)
	uint32_t bladeCount ORRA_FLT_INIT( 4u );
	uint32_t radialStations ORRA_FLT_INIT( 8u );
	uint32_t azimuthStations ORRA_FLT_INIT( 8u );
	uint32_t pad0 ORRA_FLT_INIT( 0u );
	float nominalOmegaRadS ORRA_FLT_INIT( 38.0f );     // ~363 RPM
	float rotorInertiaKgM2 ORRA_FLT_INIT( 1450.0f );
	float maxEngineTorqueNm ORRA_FLT_INIT( 24000.0f );
	float tipLossFactorB ORRA_FLT_INIT( 0.97f );       // Prandtl tip-loss factor
	float bladeClAlphaPerRad ORRA_FLT_INIT( 5.75f );
	float bladeClMax ORRA_FLT_INIT( 1.38f );
	float bladeCd0 ORRA_FLT_INIT( 0.011f );
	float bladeInducedDragK ORRA_FLT_INIT( 0.018f );
	float vrsAdvanceWashoutRatio ORRA_FLT_INIT( 0.38f );
	float vrsMaxThrustLossFrac ORRA_FLT_INIT( 0.44f );
	float vrsShudderTorqueNm ORRA_FLT_INIT( 4200.0f );
	float tailRotorArmM ORRA_FLT_INIT( 6.6f );
};
static_assert( sizeof( RotorcraftBemtParams ) == 80u, "RotorcraftBemtParams ABI must be 80 bytes" );

struct alignas( 16 ) RotorcraftControlInput {
	float collectiveRad ORRA_FLT_INIT( 0.14f );       // main rotor collective pitch theta_0
	float cyclicLonRad ORRA_FLT_INIT( 0.0f );         // longitudinal cyclic theta_1s (pitch)
	float cyclicLatRad ORRA_FLT_INIT( 0.0f );         // lateral cyclic theta_1c (roll)
	float engineThrottle01 ORRA_FLT_INIT( 1.0f );     // 0.0 = engine-out autorotation
	float tailPedalCmd ORRA_FLT_INIT( 0.0f );         // [-1, 1] tail rotor yaw command
	float climbVelMps ORRA_FLT_INIT( 0.0f );          // +Z climb, -Z descent (m/s)
	float forwardSpeedMps ORRA_FLT_INIT( 0.0f );      // forward airspeed along disk (m/s)
	float sideSpeedMps ORRA_FLT_INIT( 0.0f );         // lateral airspeed (m/s)
	float airDensityKgM3 ORRA_FLT_INIT( kFlightSeaLevelAirDensityKgM3 );
	float altitudeAboveGroundM ORRA_FLT_INIT( 100.0f );
	float simTimeSec ORRA_FLT_INIT( 0.0f );
	float pad0 ORRA_FLT_INIT( 0.0f );
};
static_assert( sizeof( RotorcraftControlInput ) == 48u, "RotorcraftControlInput ABI must be 48 bytes" );

struct alignas( 16 ) RotorcraftBemtOutput {
	float thrustN ORRA_FLT_INIT( 0.0f );
	float aerodynamicTorqueNm ORRA_FLT_INIT( 0.0f );   // > 0 slows rotor; < 0 drives rotor (autorotation!)
	float engineDriveTorqueNm ORRA_FLT_INIT( 0.0f );
	float netRotorTorqueNm ORRA_FLT_INIT( 0.0f );
	float rollMomentNm ORRA_FLT_INIT( 0.0f );
	float pitchMomentNm ORRA_FLT_INIT( 0.0f );
	float inducedInflowMps ORRA_FLT_INIT( 0.0f );
	float hoverInducedVelMps ORRA_FLT_INIT( 0.0f );
	float vrsSeverity01 ORRA_FLT_INIT( 0.0f );
	float vrsShudderNorm01 ORRA_FLT_INIT( 0.0f );
	float groundEffectThrustGain ORRA_FLT_INIT( 1.0f );
	uint32_t isAutorotating ORRA_FLT_INIT( 0u );
};
static_assert( sizeof( RotorcraftBemtOutput ) == 48u, "RotorcraftBemtOutput ABI must be 48 bytes" );

// Rotorcraft annular + azimuthal BEMT solver with Leishman VRS, ground cushion & autorotation.
ORRA_FLT_NODISCARD ORRA_FLT_INLINE RotorcraftBemtOutput
evaluateRotorcraftBemt( RotorcraftBemtParams p, RotorcraftControlInput ctrl, float rotorOmegaRadS,
						float refWeightN ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	using namespace flight_detail;
	RotorcraftBemtOutput out;
	out.thrustN = 0.0f;
	out.aerodynamicTorqueNm = 0.0f;
	out.engineDriveTorqueNm = 0.0f;
	out.netRotorTorqueNm = 0.0f;
	out.rollMomentNm = 0.0f;
	out.pitchMomentNm = 0.0f;
	out.inducedInflowMps = 0.0f;
	out.hoverInducedVelMps = 0.0f;
	out.vrsSeverity01 = 0.0f;
	out.vrsShudderNorm01 = 0.0f;
	out.groundEffectThrustGain = 1.0f;
	out.isAutorotating = 0u;

	const float omega = fMax( 0.5f, fFiniteOr( rotorOmegaRadS, p.nominalOmegaRadS ) );
	const float radius = fMax( 0.5f, fFiniteOr( p.rotorRadiusM, 5.4f ) );
	const float rho = fMax( 0.05f, fFiniteOr( ctrl.airDensityKgM3, kFlightSeaLevelAirDensityKgM3 ) );
	const float diskArea = kFlightPi * radius * radius;
	const float refThrust = fMax( 500.0f, fFiniteOr( refWeightN, 22000.0f ) );
	const float vh = fSqrt( fDiv( refThrust, 2.0f * rho * diskArea ) );
	out.hoverInducedVelMps = vh;

	const float vc = fFiniteOr( ctrl.climbVelMps, 0.0f );
	const float vHoriz = fSqrt( ctrl.forwardSpeedMps * ctrl.forwardSpeedMps + ctrl.sideSpeedMps * ctrl.sideSpeedMps );
	const float muZ = fDiv( vc, fMax( 0.25f, vh ) );
	const float muX = fDiv( vHoriz, fMax( 0.25f, vh ) );

	// 1. Momentum / VRS / Windmill-Brake induced inflow velocity v_i (downward positive through disk).
	float vi = vh;
	float vrsSev = 0.0f;
	if ( muZ >= 0.0f ) {
		const float viClimb = -0.5f * vc + fSqrt( 0.25f * vc * vc + vh * vh );
		const float fwdBlend = fDiv( 1.0f, fSqrt( 1.0f + muX * muX ) );
		vi = fMax( 0.1f, viClimb * ( 0.35f + 0.65f * fwdBlend ) );
	} else if ( muZ <= -2.0f ) {
		// Deep windmill brake / autorotation descent: upward air drives rotor.
		const float disc = fMax( 0.0f, 0.25f * muZ * muZ - 1.0f );
		const float viRatio = fMax( 0.08f, -0.5f * muZ - fSqrt( disc ) );
		vi = viRatio * vh;
	} else {
		// Vortex-Ring State (-2 < muZ < 0): Leishman empirical quartic polynomial attenuated by muX.
		const float m2 = muZ * muZ;
		const float m3 = m2 * muZ;
		const float m4 = m2 * m2;
		const float viVrsRatio =
			fClamp( 1.0f - 1.125f * muZ - 1.372f * m2 - 1.718f * m3 - 0.655f * m4, 0.35f, 2.4f );
		const float viGlauert = fDiv( vh, fSqrt( 1.0f + muX * muX + 0.25f * m2 ) );
		const float descentRatio = -muZ;
		const float washout = fMax( 0.08f, fFiniteOr( p.vrsAdvanceWashoutRatio, 0.38f ) );
		const float horizAtten = 1.0f - fSmoothstep( 0.15f * washout, washout, muX );
		const float descentBand = fSmoothstep( 0.22f, 0.62f, descentRatio ) *
								  ( 1.0f - fSmoothstep( 1.42f, 1.92f, descentRatio ) );
		vrsSev = fClamp( descentBand * horizAtten, 0.0f, 1.0f );
		vi = viGlauert * ( 1.0f - horizAtten ) + ( viVrsRatio * vh ) * horizAtten;
	}

	// Rotor ground effect (Cheeseman-Bennett: T_IGE / T_OGE = 1 / (1 - (R / (4*z))^2)).
	float geGain = 1.0f;
	const float zAgl = fFiniteOr( ctrl.altitudeAboveGroundM, 100.0f );
	if ( zAgl > 0.1f && zAgl < 2.5f * radius ) {
		const float rz = fClamp( fDiv( radius, 4.0f * fMax( 0.35f * radius, zAgl ) ), 0.0f, 0.60f );
		geGain = fDiv( 1.0f, 1.0f - rz * rz );
		vi *= fDiv( 1.0f, geGain );
	}

	// 2. Annular & Azimuthal Blade-Element Integration (0 allocations, fixed bounded loop).
	const uint32_t nR = ( p.radialStations < 2u )
							? 2u
							: ( ( p.radialStations > kMaxRotorRadialStations ) ? kMaxRotorRadialStations : p.radialStations );
	const uint32_t nPsi = ( p.azimuthStations < 4u )
							  ? 4u
							  : ( ( p.azimuthStations > kMaxRotorAzimuthStations ) ? kMaxRotorAzimuthStations
																				   : p.azimuthStations );
	const float rStart = fClamp( p.rootCutoutRatio, 0.05f, 0.45f ) * radius;
	const float rEnd = fClamp( p.tipLossFactorB, 0.80f, 1.0f ) * radius;
	const float dr = fDiv( rEnd - rStart, static_cast<float>( nR ) );
	const float dPsi = fDiv( kFlightTwoPi, static_cast<float>( nPsi ) );
	const float nb = static_cast<float>( ( p.bladeCount == 0u ) ? 2u : p.bladeCount );
	const float chord = fMax( 0.05f, p.bladeChordM );

	float sumThrust = 0.0f;
	float sumAeroTorque = 0.0f;
	float sumRoll = 0.0f;
	float sumPitch = 0.0f;

	for ( uint32_t ia = 0u; ia < nPsi; ++ia ) {
		const float psi = ( static_cast<float>( ia ) + 0.5f ) * dPsi;
		const float cosPsi = fCos( psi );
		const float sinPsi = fSin( psi );

		for ( uint32_t ir = 0u; ir < nR; ++ir ) {
			const float r = rStart + ( static_cast<float>( ir ) + 0.5f ) * dr;
			const float rNorm = fDiv( r, radius );

			// Tangential & perpendicular velocities at blade station (r, psi).
			// U_P > 0 means downward airflow through disk (climb/hover); U_P < 0 means upward airflow (descent!).
			const float ut = fMax( 0.5f, omega * r + ctrl.forwardSpeedMps * sinPsi + ctrl.sideSpeedMps * cosPsi );
			// Linear inflow gradient across disk in forward flight (Pitt-Peters 1st harmonic).
			const float kxInflow = fClamp( 0.6f * muX, 0.0f, 0.8f );
			const float viLocal = vi * ( 1.0f + kxInflow * rNorm * cosPsi );
			const float up = viLocal + vc;

			const float phi = fAtan2( up, ut );
			const float theta = ctrl.collectiveRad + p.bladeLinearTwistRad * ( rNorm - 0.75f ) +
								ctrl.cyclicLatRad * cosPsi + ctrl.cyclicLonRad * sinPsi;
			const float alpha = fClamp( theta - phi, -0.75f, 0.75f );

			// Blade section airfoil polar with retreating-blade stall drop.
			const float stallPos = fSmoothstep( 0.24f, 0.34f, alpha );
			const float stallNeg = fSmoothstep( 0.24f, 0.34f, -alpha );
			const float bStall = fMax( stallPos, stallNeg );
			const float clLin = fClamp( p.bladeClAlphaPerRad * alpha, -p.bladeClMax, p.bladeClMax );
			const float clPost = 0.85f * fSin( 2.0f * alpha );
			const float cl = clLin * ( 1.0f - bStall ) + clPost * bStall;
			const float sinA = fSin( alpha );
			const float cd = p.bladeCd0 + p.bladeInducedDragK * cl * cl + bStall * 1.15f * sinA * sinA;

			const float qDyn = 0.5f * rho * ( ut * ut + up * up );
			const float cosPhi = fCos( phi );
			const float sinPhi = fSin( phi );
			const float dL = qDyn * chord * cl * dr;
			const float dD = qDyn * chord * cd * dr;

			// Elemental vertical thrust and shaft-retarding drag force (negative when autorotating!).
			const float dT = dL * cosPhi - dD * sinPhi;
			const float dFx = dL * sinPhi + dD * cosPhi;
			const float dQ = r * dFx;

			const float weight = fDiv( nb, static_cast<float>( nPsi ) );
			sumThrust += dT * weight;
			sumAeroTorque += dQ * weight;
			// Azimuthal lift distribution drives cyclic pitch & roll hub moments.
			sumRoll += ( dT * r * sinPsi ) * weight * 0.28f;
			sumPitch += ( dT * r * cosPsi ) * weight * 0.28f;
		}
	}

	// Apply VRS turbulent thrust loss and stochastic multi-harmonic shudder band.
	const float vrsThrustScale = 1.0f - fClamp( p.vrsMaxThrustLossFrac, 0.0f, 0.80f ) * vrsSev;
	const float tSec = fFiniteOr( ctrl.simTimeSec, 0.0f );
	const float shudderWave =
		0.60f * fSin( 14.5f * tSec ) + 0.40f * fCos( 23.1f * tSec + 0.7f );
	const float shudderNorm = vrsSev * fAbs( shudderWave );
	const float thrustFinal = sumThrust * vrsThrustScale * ( 1.0f - 0.12f * vrsSev * shudderWave );

	// Engine governor torque (freewheeling sprag clutch: engine drives only positive torque, never drags rotor).
	const float throttle = fClamp( fFiniteOr( ctrl.engineThrottle01, 0.0f ), 0.0f, 1.0f );
	const float rpmErr = p.nominalOmegaRadS - omega;
	const float govCmd = fClamp( 0.55f + 0.12f * rpmErr, 0.0f, 1.0f );
	const float engineTorque = throttle * p.maxEngineTorqueNm * govCmd;

	// Net shaft torque: engineTorque - sumAeroTorque. During engine-out autorotation,
	// engineTorque == 0 and sumAeroTorque < 0 => netRotorTorqueNm > 0 (RPM rises/sustains!).
	const float netTorque = engineTorque - sumAeroTorque;

	out.thrustN = thrustFinal;
	out.aerodynamicTorqueNm = sumAeroTorque;
	out.engineDriveTorqueNm = engineTorque;
	out.netRotorTorqueNm = netTorque;
	out.rollMomentNm = sumRoll + vrsSev * p.vrsShudderTorqueNm * shudderWave;
	out.pitchMomentNm = sumPitch + vrsSev * p.vrsShudderTorqueNm * 0.85f * fSin( 19.3f * tSec );
	out.inducedInflowMps = vi;
	out.vrsSeverity01 = vrsSev;
	out.vrsShudderNorm01 = shudderNorm;
	out.groundEffectThrustGain = geGain;
	out.isAutorotating = ( throttle <= 0.05f && sumAeroTorque < 0.0f && thrustFinal > 0.0f ) ? 1u : 0u;
	return out;
}

// ============================================================================
// Domain 3: Deformable Aerodynamic Sails, Cloaks, Gliders & Parachutes
//           Per-Triangle Lift, Normal Pressure Drag & Billowing Kernel
// ============================================================================

struct alignas( 16 ) AeroClothMaterialParams {
	float normalDragCoeff ORRA_FLT_INIT( 1.35f );   // C_Dn for canopy/parachute normal drag
	float sailLiftCoeff ORRA_FLT_INIT( 1.45f );     // C_L membrane lifting efficiency for sails/gliders
	float skinFrictionCoeff ORRA_FLT_INIT( 0.025f ); // tangential skin friction C_f
	float porosity01 ORRA_FLT_INIT( 0.02f );        // fabric air permeability [0..0.9]
	float billowingGain ORRA_FLT_INIT( 0.45f );     // canopy inflation pressure boost
	float camberLiftBias ORRA_FLT_INIT( 0.18f );    // asymmetric sail camber lift contribution
	float airDensityKgM3 ORRA_FLT_INIT( kFlightSeaLevelAirDensityKgM3 );
	float areaDensityKgM2 ORRA_FLT_INIT( 0.32f );   // fabric mass per unit area (kg/m^2)
};
static_assert( sizeof( AeroClothMaterialParams ) == 32u, "AeroClothMaterialParams ABI must be 32 bytes" );

struct AeroClothTriangleForce {
	FlightVec3 totalForceN ORRA_FLT_INIT( { 0.0f, 0.0f, 0.0f } );
	FlightVec3 dragForceN ORRA_FLT_INIT( { 0.0f, 0.0f, 0.0f } );
	FlightVec3 liftForceN ORRA_FLT_INIT( { 0.0f, 0.0f, 0.0f } );
	float areaM2 ORRA_FLT_INIT( 0.0f );
	float billowingPressurePa ORRA_FLT_INIT( 0.0f );
};

// Exact per-triangle sail / cloak / glider / parachute aerodynamic force evaluation.
// Computes normal pressure drag, billowing pressure, skin friction, and membrane airfoil lift
// strictly perpendicular to local apparent wind vector.
ORRA_FLT_NODISCARD ORRA_FLT_INLINE AeroClothTriangleForce
evaluateAeroClothTriangle( FlightVec3 p0, FlightVec3 p1, FlightVec3 p2, FlightVec3 triVelMps,
						   FlightVec3 localWindMps, AeroClothMaterialParams mat ) ORRA_FLT_NOEXCEPT {
	ORRA_FLT_NO_FP_CONTRACT
	using namespace flight_detail;
	AeroClothTriangleForce out;
	out.totalForceN = vMake( 0.0f, 0.0f, 0.0f );
	out.dragForceN = vMake( 0.0f, 0.0f, 0.0f );
	out.liftForceN = vMake( 0.0f, 0.0f, 0.0f );
	out.areaM2 = 0.0f;
	out.billowingPressurePa = 0.0f;

	const FlightVec3 e1 = vSub( p1, p0 );
	const FlightVec3 e2 = vSub( p2, p0 );
	const FlightVec3 crossN = vCross( e1, e2 );
	const float crossLen = vLen( crossN );
	if ( crossLen <= 1.0e-7f ) {
		return out;
	}
	const float area = 0.5f * crossLen;
	FlightVec3 normal = vScale( crossN, fDiv( 1.0f, crossLen ) );
	out.areaM2 = area;

	// Relative wind flowing PAST the cloth surface: v_rel = v_wind - v_cloth.
	const FlightVec3 vRel = vSub( localWindMps, triVelMps );
	const float speedSq = vLenSq( vRel );
	if ( speedSq <= 1.0e-8f ) {
		return out;
	}
	const float speed = fSqrt( speedSq );
	const FlightVec3 flowDir = vScale( vRel, fDiv( 1.0f, speed ) );

	// Orient normal to face into the leeward push direction (dot(flowDir, normal) >= 0).
	float sinAlpha = vDot( flowDir, normal );
	if ( sinAlpha < 0.0f ) {
		normal = vScale( normal, -1.0f );
		sinAlpha = -sinAlpha;
	}
	sinAlpha = fClamp( sinAlpha, 0.0f, 1.0f );
	const float cosAlpha = fSqrt( fMax( 0.0f, 1.0f - sinAlpha * sinAlpha ) );
	const float alpha = fAsin( sinAlpha );

	const float solidity = 1.0f - fClamp( mat.porosity01, 0.0f, 0.95f );
	const float qDyn = 0.5f * fMax( 0.05f, mat.airDensityKgM3 ) * speedSq;

	// Normal pressure & billowing force along normal (pushes canopy/parachute downwind & inflates belly).
	// Kirchhoff thin-plate normal force scales as C_Dn * sin(alpha), so its downwind projection along
	// flowDir scales physically as C_Dn * sin^2(alpha) (matching C_Dn at 90 deg and vanishing at 0 deg).
	const float billowMult = 1.0f + fMax( 0.0f, mat.billowingGain ) * sinAlpha;
	const float pressureNormalPa = qDyn * solidity * mat.normalDragCoeff * sinAlpha * billowMult;
	const FlightVec3 fNormal = vScale( normal, pressureNormalPa * area );

	// Tangential viscous skin drag along flowDir.
	const FlightVec3 fSkin = vScale( flowDir, qDyn * mat.skinFrictionCoeff * cosAlpha * cosAlpha * area );

	// Lift vector strictly perpendicular to apparent wind flowDir, pointing toward convex leeward side.
	const FlightVec3 liftRaw = vSub( normal, vScale( flowDir, sinAlpha ) );
	const float liftRawLen = vLen( liftRaw );
	FlightVec3 fLift = vMake( 0.0f, 0.0f, 0.0f );
	float clMembrane = 0.0f;
	if ( liftRawLen > 1.0e-5f ) {
		const FlightVec3 liftDir = vScale( liftRaw, fDiv( 1.0f, liftRawLen ) );
		// Membrane airfoil lift peaks around 25-40 deg AoA and vanishes at 0 deg and 90 deg.
		clMembrane =
			solidity * ( mat.sailLiftCoeff * fSin( 2.0f * alpha ) + mat.camberLiftBias * sinAlpha * cosAlpha );
		fLift = vScale( liftDir, qDyn * area * clMembrane );
	}

	// Finite-membrane vortex-induced drag (Prandtl C_Di = C_L^2 / (pi * e * AR_eff)) along flowDir.
	const float cdInduced = fDiv( clMembrane * clMembrane, kFlightPi * 2.5f );
	const FlightVec3 fInducedDrag = vScale( flowDir, qDyn * area * cdInduced );

	// Decompose normal pressure force into true drag (parallel to flowDir) + pressure-lift (perp to flowDir).
	const float fNormalAlongFlow = vDot( fNormal, flowDir );
	const FlightVec3 fDragTotal = vAdd( vAdd( vScale( flowDir, fNormalAlongFlow ), fSkin ), fInducedDrag );
	const FlightVec3 fNormalPerp = vSub( fNormal, vScale( flowDir, fNormalAlongFlow ) );
	const FlightVec3 fLiftTotal = vAdd( fLift, fNormalPerp );

	out.dragForceN = fDragTotal;
	out.liftForceN = fLiftTotal;
	out.totalForceN = vAdd( fDragTotal, fLiftTotal );
	out.billowingPressurePa = pressureNormalPa;
	return out;
}

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<FlightVec3> && std::is_standard_layout_v<FlightVec3> );
static_assert( std::is_trivially_copyable_v<FlightQuat> && std::is_standard_layout_v<FlightQuat> );
static_assert( std::is_trivially_copyable_v<AirfoilPolar360Params> &&
			   std::is_standard_layout_v<AirfoilPolar360Params> );
static_assert( std::is_trivially_copyable_v<AirfoilPolar360Output> &&
			   std::is_standard_layout_v<AirfoilPolar360Output> );
static_assert( std::is_trivially_copyable_v<RotorcraftBemtParams> &&
			   std::is_standard_layout_v<RotorcraftBemtParams> );
static_assert( std::is_trivially_copyable_v<RotorcraftControlInput> &&
			   std::is_standard_layout_v<RotorcraftControlInput> );
static_assert( std::is_trivially_copyable_v<RotorcraftBemtOutput> &&
			   std::is_standard_layout_v<RotorcraftBemtOutput> );
static_assert( std::is_trivially_copyable_v<AeroClothMaterialParams> &&
			   std::is_standard_layout_v<AeroClothMaterialParams> );
#endif

} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_FLT_CONST
#undef ORRA_FLT_INIT
#undef ORRA_FLT_INLINE
#undef ORRA_FLT_THREAD
#undef ORRA_FLT_NOEXCEPT
#undef ORRA_FLT_NODISCARD
#undef ORRA_FLT_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_FLIGHT_AND_AERO_SURFACE_PHYSICS_H_INCLUDED
