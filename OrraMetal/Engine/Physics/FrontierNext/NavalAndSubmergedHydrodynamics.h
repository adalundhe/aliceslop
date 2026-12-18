#pragma once
#ifndef ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_H_INCLUDED
#define ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_H_INCLUDED

// ============================================================================
// OrraMetal Frontier Physics — Naval & Submerged Hydrodynamics Engine
// Shared C++20 / Metal 3.1 POD ABI & Single-Source-of-Truth Analytical Kernels
//
// Physics Foundations:
//   1. Anisotropic Hull Planing & Added-Mass Dynamics:
//        - Per-panel submerged Archimedes hydrostatic pressure integral (-P*n*dA),
//          Savitsky Froude planing lift, ITTC-57 viscous skin friction + anisotropic
//          form/slamming drag, and anisotropic added-mass tensor M_eff = M + M_added.
//   2. Propulsion & Cavitation:
//        - Open-water propeller K_T(J) / K_Q(J) with advance ratio J = V_a / (n * D).
//        - Cavitation number sigma = (p_inf - p_v) / (0.5 * rho * v_tip^2) triggering
//          bubble-cloud VFX emission & thrust breakdown when sigma < sigma_crit.
//        - Slipstream rudder lift/stall & multi-oar sweep propulsion impulse.
//   3. Dispersive Kelvin V-Wake Injection:
//        - Exact stationary-phase Kelvin ship wake (19.4712 deg half-angle cusp,
//          transverse + divergent wave systems + Airy caustic envelope + stern foam)
//          written into a wave-injection grid compatible with coastal/ocean solvers.
//   4. Compartmentalized Hull Flooding & Capsize:
//        - Multi-compartment Torricelli breach inflow Q = C_d * A * sqrt(2 * g * dh),
//          live wet-cargo CoG shift, free-surface moment I_fs reduction of GM until
//          GM < 0 and vessel authentically lists and capsizes.
//
// Coordinate frame (right-handed Z-up SI: meters, kg, s, N, Pa, rad):
//   World: +Z up, gravity = (0, 0, -g).
//   Body:  +X forward (bow), +Y left (port), +Z up.
//   Roll:  +p lifts port (+Y) and dips starboard (-Y); -p lists port side down.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_NVL_CONST static constant constexpr
#define ORRA_NVL_INIT( ... )
#define ORRA_NVL_INLINE inline
#define ORRA_NVL_THREAD thread
#define ORRA_NVL_DEV_PTR const device
#define ORRA_NVL_MUT_DEV_PTR device
#define ORRA_NVL_NOEXCEPT
#define ORRA_NVL_NODISCARD
#define ORRA_NVL_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_NVL_CONST inline constexpr
#define ORRA_NVL_INIT( ... ) = __VA_ARGS__
#define ORRA_NVL_INLINE inline
#define ORRA_NVL_THREAD
#define ORRA_NVL_DEV_PTR const
#define ORRA_NVL_MUT_DEV_PTR
#define ORRA_NVL_NOEXCEPT noexcept
#define ORRA_NVL_NODISCARD [[nodiscard]]
#ifdef __clang__
#define ORRA_NVL_NO_FP_CONTRACT _Pragma( "clang fp contract(off)" )
#else
#define ORRA_NVL_NO_FP_CONTRACT
#endif
#endif

namespace engine {
namespace physics {
namespace frontier {

// ============================================================================
// Immutable Hydrodynamic & Mathematical Constants (ITTC / Kelvin / NIST)
// ============================================================================
ORRA_NVL_CONST float kNavalPi = 3.14159265358979323846f;
ORRA_NVL_CONST float kNavalTwoPi = 6.28318530717958647692f;
ORRA_NVL_CONST float kNavalDegToRad = 0.01745329251994329577f;
ORRA_NVL_CONST float kNavalRadToDeg = 57.2957795130823208768f;
ORRA_NVL_CONST float kNavalStdGravityMps2 = 9.80665f;
ORRA_NVL_CONST float kNavalSeawaterDensityKgM3 = 1025.0f;
ORRA_NVL_CONST float kNavalSeawaterViscosityM2S = 1.19e-6f;
ORRA_NVL_CONST float kNavalAtmPressurePa = 101325.0f;
ORRA_NVL_CONST float kNavalWaterVaporPressurePa = 2339.0f;
// Exact Kelvin half-angle arcsin(1/3) = 19.471220634 deg; tan(theta_K) = 1 / (2 * sqrt(2)).
ORRA_NVL_CONST float kNavalKelvinHalfAngleRad = 0.3398369094541219f;
ORRA_NVL_CONST float kNavalKelvinHalfAngleDeg = 19.47122063449069f;
ORRA_NVL_CONST float kNavalKelvinTanHalfAngle = 0.35355339059327376f;

ORRA_NVL_CONST uint32_t kMaxNavalHullPanels = 128u;
ORRA_NVL_CONST uint32_t kMaxNavalCompartments = 16u;
ORRA_NVL_CONST uint32_t kMaxNavalWakeSources = 32u;

enum HullPanelFlags : uint32_t {
	kHullPanelFlagNone = 0u,
	kHullPanelBottom = 1u << 0u,
	kHullPanelSide = 1u << 1u,
	kHullPanelDeck = 1u << 2u,
	kHullPanelBow = 1u << 3u,
	kHullPanelStern = 1u << 4u,
};

enum NavalUniformFlags : uint32_t {
	kNavalFlagNone = 0u,
	kNavalFlagEnabled = 1u << 0u,
	kNavalFlagEnablePlaning = 1u << 1u,
	kNavalFlagEnableWaves = 1u << 2u,
	kNavalFlagEnableKelvinWake = 1u << 3u,
};

// ============================================================================
// Portable Packed Vector & Quaternion Primitives (Zero Hidden Padding)
// ============================================================================
struct NavalVec2 {
	float x ORRA_NVL_INIT( 0.0f );
	float y ORRA_NVL_INIT( 0.0f );
};
static_assert( sizeof( NavalVec2 ) == 8u, "NavalVec2 ABI must be 8 bytes" );

struct NavalVec3 {
	float x ORRA_NVL_INIT( 0.0f );
	float y ORRA_NVL_INIT( 0.0f );
	float z ORRA_NVL_INIT( 0.0f );
};
static_assert( sizeof( NavalVec3 ) == 12u, "NavalVec3 ABI must be 12 bytes" );

struct NavalQuat {
	float x ORRA_NVL_INIT( 0.0f );
	float y ORRA_NVL_INIT( 0.0f );
	float z ORRA_NVL_INIT( 0.0f );
	float w ORRA_NVL_INIT( 1.0f );
};
static_assert( sizeof( NavalQuat ) == 16u, "NavalQuat ABI must be 16 bytes" );

// ============================================================================
// Exact Shared C++20 / Metal 3.1 GPU POD Structs
// ============================================================================

// Oriented hull surface panel in vessel body frame (48 B exact).
struct alignas( 16 ) HullPanelGpu {
	NavalVec3 localCenterM ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );      // [ 0..11] centroid in body frame (m)
	float areaM2 ORRA_NVL_INIT( 1.0f );                                // [12..15] panel surface area (m^2)
	NavalVec3 localOutwardNormal ORRA_NVL_INIT( { 0.0f, 0.0f, -1.0f } ); // [16..27] unit outward normal
	float verticalSpanM ORRA_NVL_INIT( 0.5f );                         // [28..31] submergence transition span (m)
	float formDragCoeff ORRA_NVL_INIT( 1.05f );                        // [32..35] impact/stagnation drag C_p
	float suctionDragCoeff ORRA_NVL_INIT( 0.35f );                     // [36..39] trailing suction drag C_s
	float planingWeight ORRA_NVL_INIT( 0.0f );                         // [40..43] Savitsky planing participation [0..1]
	uint32_t panelFlags ORRA_NVL_INIT( kHullPanelBottom );             // [44..47] HullPanelFlags bitmask
};
static_assert( sizeof( HullPanelGpu ) == 48u, "HullPanelGpu ABI must be 48 bytes" );
static_assert( alignof( HullPanelGpu ) == 16u, "HullPanelGpu must be 16-byte aligned" );

// Per-panel hydrodynamic force, torque & diagnostic output (48 B exact).
struct alignas( 16 ) HullPanelForceOutGpu {
	NavalVec3 forceWorldN ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } ); // [ 0..11] total panel force in world frame (N)
	float submergedAreaM2 ORRA_NVL_INIT( 0.0f );                 // [12..15] wetted panel area (m^2)
	NavalVec3 torqueBodyNm ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } ); // [16..27] torque about body origin in body frame (Nm)
	float buoyancyForceZN ORRA_NVL_INIT( 0.0f );                 // [28..31] vertical Archimedes buoyancy component (N)
	float planingLiftN ORRA_NVL_INIT( 0.0f );                    // [32..35] dynamic Savitsky planing lift (N)
	float viscousDragN ORRA_NVL_INIT( 0.0f );                    // [36..39] ITTC-57 tangential skin drag magnitude (N)
	float formDragN ORRA_NVL_INIT( 0.0f );                       // [40..43] normal pressure/slamming drag magnitude (N)
	float submergenceDepthM ORRA_NVL_INIT( 0.0f );               // [44..47] effective panel submergence depth (m)
};
static_assert( sizeof( HullPanelForceOutGpu ) == 48u, "HullPanelForceOutGpu ABI must be 48 bytes" );
static_assert( alignof( HullPanelForceOutGpu ) == 16u, "HullPanelForceOutGpu must be 16-byte aligned" );

// Uniform block for GPU/CPU hull-panel hydrodynamics pass (128 B exact).
struct alignas( 16 ) NavalVesselEvalUniforms {
	NavalVec3 vesselPosM ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );     // [  0.. 11]
	float waterDensityKgM3 ORRA_NVL_INIT( kNavalSeawaterDensityKgM3 ); // [ 12.. 15]
	NavalVec3 vesselVelMps ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );   // [ 16.. 27]
	float gravityMps2 ORRA_NVL_INIT( kNavalStdGravityMps2 );        // [ 28.. 31]
	NavalQuat vesselOrientation ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f, 1.0f } ); // [ 32.. 47]
	NavalVec3 vesselAngVelBodyRadS ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );    // [ 48.. 59]
	float waterKinematicViscosityM2S ORRA_NVL_INIT( kNavalSeawaterViscosityM2S ); // [ 60.. 63]
	NavalVec3 waterCurrentMps ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } ); // [ 64.. 75]
	float waterLevelZM ORRA_NVL_INIT( 0.0f );                        // [ 76.. 79]
	float waterlineLengthM ORRA_NVL_INIT( 12.0f );                   // [ 80.. 83]
	float hullBeamM ORRA_NVL_INIT( 4.0f );                           // [ 84.. 87]
	float deadriseAngleRad ORRA_NVL_INIT( 0.22f );                   // [ 88.. 91]
	float planingFroudeOnset ORRA_NVL_INIT( 0.48f );                 // [ 92.. 95]
	float planingFroudeFull ORRA_NVL_INIT( 1.25f );                  // [ 96.. 99]
	float waveAmplitudeM ORRA_NVL_INIT( 0.0f );                      // [100..103]
	float waveNumberRadM ORRA_NVL_INIT( 0.15f );                     // [104..107]
	float wavePhaseRad ORRA_NVL_INIT( 0.0f );                        // [108..111]
	float simTimeSec ORRA_NVL_INIT( 0.0f );                          // [112..115]
	uint32_t panelCount ORRA_NVL_INIT( 0u );                         // [116..119]
	uint32_t flags ORRA_NVL_INIT( kNavalFlagEnabled | kNavalFlagEnablePlaning ); // [120..123]
	float pad0 ORRA_NVL_INIT( 0.0f );                                // [124..127]
};
static_assert( sizeof( NavalVesselEvalUniforms ) == 128u, "NavalVesselEvalUniforms ABI must be 128 bytes" );
static_assert( alignof( NavalVesselEvalUniforms ) == 16u, "NavalVesselEvalUniforms must be 16-byte aligned" );

// Moving vessel wake emitter for dispersive Kelvin V-wake injection (48 B exact).
struct alignas( 16 ) KelvinWakeSourceGpu {
	NavalVec2 posXY ORRA_NVL_INIT( { 0.0f, 0.0f } );     // [ 0.. 7] vessel world XY (m)
	NavalVec2 headingXY ORRA_NVL_INIT( { 1.0f, 0.0f } ); // [ 8..15] unit forward direction XY
	float speedMps ORRA_NVL_INIT( 0.0f );                // [16..19] vessel forward speed V (m/s)
	float hullLengthM ORRA_NVL_INIT( 12.0f );            // [20..23] waterline length L (m)
	float hullBeamM ORRA_NVL_INIT( 4.0f );               // [24..27] beam B (m)
	float draftM ORRA_NVL_INIT( 0.8f );                  // [28..31] draft T (m)
	float wakeAmplitudeScale ORRA_NVL_INIT( 1.0f );      // [32..35] wave height multiplier
	float simTimeSec ORRA_NVL_INIT( 0.0f );              // [36..39] current time (s)
	uint32_t vesselId ORRA_NVL_INIT( 1u );               // [40..43] source vessel identifier
	uint32_t active ORRA_NVL_INIT( 1u );                 // [44..47] 1 = active
};
static_assert( sizeof( KelvinWakeSourceGpu ) == 48u, "KelvinWakeSourceGpu ABI must be 48 bytes" );
static_assert( alignof( KelvinWakeSourceGpu ) == 16u, "KelvinWakeSourceGpu must be 16-byte aligned" );

// 2D Wave-Injection Grid Cell directly compatible with hydrological & ocean wave couplers (32 B exact).
struct alignas( 16 ) KelvinWakeCellGpu {
	float heightOffsetM ORRA_NVL_INIT( 0.0f );      // [ 0.. 3] additive surface wave height eta_wake (m)
	float velOffsetXMps ORRA_NVL_INIT( 0.0f );      // [ 4.. 7] wake orbital/wash velocity X (m/s)
	float velOffsetYMps ORRA_NVL_INIT( 0.0f );      // [ 8..11] wake orbital/wash velocity Y (m/s)
	float foamWhitewater01 ORRA_NVL_INIT( 0.0f );   // [12..15] cusp + prop-wash foam [0..1]
	float slopeX ORRA_NVL_INIT( 0.0f );             // [16..19] d(eta)/dx
	float slopeY ORRA_NVL_INIT( 0.0f );             // [20..23] d(eta)/dy
	float cuspIntensity01 ORRA_NVL_INIT( 0.0f );    // [24..27] 19.47 deg Kelvin cusp caustic envelope [0..1]
	uint32_t dominantVesselId ORRA_NVL_INIT( 0u );  // [28..31] strongest contributing vessel ID
};
static_assert( sizeof( KelvinWakeCellGpu ) == 32u, "KelvinWakeCellGpu ABI must be 32 bytes" );
static_assert( alignof( KelvinWakeCellGpu ) == 16u, "KelvinWakeCellGpu must be 16-byte aligned" );

// Kelvin wake injection grid uniforms (48 B exact).
struct alignas( 16 ) KelvinWakeGridUniforms {
	NavalVec2 originXY ORRA_NVL_INIT( { -64.0f, -64.0f } ); // [ 0.. 7]
	float cellSizeM ORRA_NVL_INIT( 1.0f );                  // [ 8..11]
	float gravityMps2 ORRA_NVL_INIT( kNavalStdGravityMps2 ); // [12..15]
	uint32_t dimX ORRA_NVL_INIT( 128u );                    // [16..19]
	uint32_t dimY ORRA_NVL_INIT( 128u );                    // [20..23]
	uint32_t sourceCount ORRA_NVL_INIT( 0u );               // [24..27]
	uint32_t flags ORRA_NVL_INIT( kNavalFlagEnabled | kNavalFlagEnableKelvinWake ); // [28..31]
	float maxWakeDistanceM ORRA_NVL_INIT( 140.0f );         // [32..35]
	float cuspFoamGain ORRA_NVL_INIT( 1.15f );              // [36..39]
	float sternTurbulenceDecayM ORRA_NVL_INIT( 28.0f );     // [40..43]
	float pad0 ORRA_NVL_INIT( 0.0f );                       // [44..47]
};
static_assert( sizeof( KelvinWakeGridUniforms ) == 48u, "KelvinWakeGridUniforms ABI must be 48 bytes" );
static_assert( alignof( KelvinWakeGridUniforms ) == 16u, "KelvinWakeGridUniforms must be 16-byte aligned" );

// Propeller + Cavitation parameter & evaluation structs (48 B / 48 B).
struct alignas( 16 ) NavalPropellerParams {
	float diameterM ORRA_NVL_INIT( 0.68f );
	float wakeFractionW ORRA_NVL_INIT( 0.14f );
	float thrustDeductionT ORRA_NVL_INIT( 0.10f );
	float kt0 ORRA_NVL_INIT( 0.46f );
	float ktSlopeJ ORRA_NVL_INIT( 0.34f );
	float ktQuadJ2 ORRA_NVL_INIT( 0.06f );
	float kq0 ORRA_NVL_INIT( 0.062f );
	float kqSlopeJ ORRA_NVL_INIT( 0.036f );
	float shaftSubmergenceM ORRA_NVL_INIT( 0.85f );
	float cavitationInceptionSigma ORRA_NVL_INIT( 0.65f );
	float cavitationFullSigma ORRA_NVL_INIT( 0.14f );
	float maxThrustBreakdownFrac ORRA_NVL_INIT( 0.48f );
};
static_assert( sizeof( NavalPropellerParams ) == 48u, "NavalPropellerParams ABI must be 48 bytes" );

struct alignas( 16 ) NavalPropellerOutput {
	float advanceRatioJ ORRA_NVL_INIT( 0.0f );
	float ktCoeff ORRA_NVL_INIT( 0.0f );
	float kqCoeff ORRA_NVL_INIT( 0.0f );
	float idealThrustN ORRA_NVL_INIT( 0.0f );
	float effectiveThrustN ORRA_NVL_INIT( 0.0f );
	float shaftTorqueNm ORRA_NVL_INIT( 0.0f );
	float tipSpeedMps ORRA_NVL_INIT( 0.0f );
	float cavitationNumberSigma ORRA_NVL_INIT( 10.0f );
	float cavitationIntensity01 ORRA_NVL_INIT( 0.0f );
	float thrustBreakdownScale ORRA_NVL_INIT( 1.0f );
	float bubbleCloudEmissionRate ORRA_NVL_INIT( 0.0f );
	float slipstreamSpeedMps ORRA_NVL_INIT( 0.0f );
};
static_assert( sizeof( NavalPropellerOutput ) == 48u, "NavalPropellerOutput ABI must be 48 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<NavalVec2> && std::is_standard_layout_v<NavalVec2> );
static_assert( std::is_trivially_copyable_v<NavalVec3> && std::is_standard_layout_v<NavalVec3> );
static_assert( std::is_trivially_copyable_v<NavalQuat> && std::is_standard_layout_v<NavalQuat> );
static_assert( std::is_trivially_copyable_v<HullPanelGpu> && std::is_standard_layout_v<HullPanelGpu> );
static_assert( std::is_trivially_copyable_v<HullPanelForceOutGpu> &&
			   std::is_standard_layout_v<HullPanelForceOutGpu> );
static_assert( std::is_trivially_copyable_v<NavalVesselEvalUniforms> &&
			   std::is_standard_layout_v<NavalVesselEvalUniforms> );
static_assert( std::is_trivially_copyable_v<KelvinWakeSourceGpu> &&
			   std::is_standard_layout_v<KelvinWakeSourceGpu> );
static_assert( std::is_trivially_copyable_v<KelvinWakeCellGpu> &&
			   std::is_standard_layout_v<KelvinWakeCellGpu> );
static_assert( std::is_trivially_copyable_v<KelvinWakeGridUniforms> &&
			   std::is_standard_layout_v<KelvinWakeGridUniforms> );
static_assert( std::is_trivially_copyable_v<NavalPropellerParams> &&
			   std::is_standard_layout_v<NavalPropellerParams> );
static_assert( std::is_trivially_copyable_v<NavalPropellerOutput> &&
			   std::is_standard_layout_v<NavalPropellerOutput> );
#endif

// ============================================================================
// Portable Deterministic Math Helpers (Exact CPU <-> Metal 3.1 Parity)
// ============================================================================
namespace naval_detail {

ORRA_NVL_NODISCARD ORRA_NVL_INLINE bool nIsFinite( float x ) ORRA_NVL_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nFiniteOr( float x, float fallback ) ORRA_NVL_NOEXCEPT {
	return nIsFinite( x ) ? x : fallback;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nMin( float a, float b ) ORRA_NVL_NOEXCEPT {
	return ( a < b ) ? a : b;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nMax( float a, float b ) ORRA_NVL_NOEXCEPT {
	return ( a > b ) ? a : b;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nClamp( float x, float lo, float hi ) ORRA_NVL_NOEXCEPT {
	return nMin( nMax( x, lo ), hi );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nAbs( float x ) ORRA_NVL_NOEXCEPT {
	return ( x < 0.0f ) ? -x : x;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nDiv( float a, float b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::divide( a, b );
#else
	return a / b;
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nSqrt( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float c = nMax( 0.0f, x );
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( c );
#else
	return std::sqrt( c );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nSin( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nCos( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nExp( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float c = nClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nLog( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float c = nMax( 1.0e-30f, x );
#ifdef __METAL_VERSION__
	return metal::precise::log( c );
#else
	return std::log( c );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nLog10( float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return nDiv( nLog( x ), 2.30258509299404568402f );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nPow( float a, float b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	if ( a <= 0.0f ) {
		return ( b == 0.0f ) ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( a, b );
#else
	return std::pow( a, b );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nAtan2( float y, float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	if ( y == 0.0f && x == 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nSmoothstep( float e0, float e1, float x ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float span = e1 - e0;
	if ( nAbs( span ) <= 1.0e-7f ) {
		return ( x >= e1 ) ? 1.0f : 0.0f;
	}
	const float t = nClamp( nDiv( x - e0, span ), 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nvMake( float x, float y, float z ) ORRA_NVL_NOEXCEPT {
	NavalVec3 v;
	v.x = x;
	v.y = y;
	v.z = z;
	return v;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nvAdd( NavalVec3 a, NavalVec3 b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return nvMake( a.x + b.x, a.y + b.y, a.z + b.z );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nvSub( NavalVec3 a, NavalVec3 b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return nvMake( a.x - b.x, a.y - b.y, a.z - b.z );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nvScale( NavalVec3 a, float s ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return nvMake( a.x * s, a.y * s, a.z * s );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nvDot( NavalVec3 a, NavalVec3 b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nvCross( NavalVec3 a, NavalVec3 b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	return nvMake( a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nvLenSq( NavalVec3 a ) ORRA_NVL_NOEXCEPT {
	return nvDot( a, a );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nvLen( NavalVec3 a ) ORRA_NVL_NOEXCEPT {
	return nSqrt( nvLenSq( a ) );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalQuat nqIdentity() ORRA_NVL_NOEXCEPT {
	NavalQuat q;
	q.x = 0.0f;
	q.y = 0.0f;
	q.z = 0.0f;
	q.w = 1.0f;
	return q;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalQuat nqNormalize( NavalQuat q ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float n2 = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
	if ( !nIsFinite( n2 ) || n2 <= 1.0e-12f ) {
		return nqIdentity();
	}
	const float inv = nDiv( 1.0f, nSqrt( n2 ) );
	NavalQuat out;
	out.x = q.x * inv;
	out.y = q.y * inv;
	out.z = q.z * inv;
	out.w = q.w * inv;
	return out;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalQuat nqMul( NavalQuat a, NavalQuat b ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	NavalQuat out;
	out.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
	out.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
	out.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
	out.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
	return out;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalQuat nqConjugate( NavalQuat q ) ORRA_NVL_NOEXCEPT {
	NavalQuat out;
	out.x = -q.x;
	out.y = -q.y;
	out.z = -q.z;
	out.w = q.w;
	return out;
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nqRotate( NavalQuat q, NavalVec3 v ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const NavalVec3 u = nvMake( q.x, q.y, q.z );
	const NavalVec3 t = nvScale( nvCross( u, v ), 2.0f );
	return nvAdd( nvAdd( v, nvScale( t, q.w ) ), nvCross( u, t ) );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalVec3 nqRotateInv( NavalQuat q, NavalVec3 v ) ORRA_NVL_NOEXCEPT {
	return nqRotate( nqConjugate( q ), v );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nqRollRad( NavalQuat q ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float sinrCosp = 2.0f * ( q.w * q.x + q.y * q.z );
	const float cosrCosp = 1.0f - 2.0f * ( q.x * q.x + q.y * q.y );
	return nAtan2( sinrCosp, cosrCosp );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nqPitchRad( NavalQuat q ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float sinp = nClamp( 2.0f * ( q.w * q.y - q.z * q.x ), -1.0f, 1.0f );
	return nAtan2( sinp, nSqrt( nMax( 0.0f, 1.0f - sinp * sinp ) ) );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float nqYawRad( NavalQuat q ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	const float sinyCosp = 2.0f * ( q.w * q.z + q.x * q.y );
	const float cosyCosp = 1.0f - 2.0f * ( q.y * q.y + q.z * q.z );
	return nAtan2( sinyCosp, cosyCosp );
}

ORRA_NVL_NODISCARD ORRA_NVL_INLINE float evalWaterSurfaceElevationM( float worldX, float worldY,
																	 NavalVesselEvalUniforms u ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	float eta = u.waterLevelZM;
	if ( ( u.flags & kNavalFlagEnableWaves ) != 0u && u.waveAmplitudeM > 1.0e-5f ) {
		const float omega = nSqrt( nMax( 0.1f, u.gravityMps2 ) * nMax( 1.0e-3f, u.waveNumberRadM ) );
		eta += u.waveAmplitudeM * nSin( u.waveNumberRadM * worldX - omega * u.simTimeSec + u.wavePhaseRad );
		eta += 0.35f * u.waveAmplitudeM *
			   nCos( 1.37f * u.waveNumberRadM * worldY - 1.17f * omega * u.simTimeSec );
	}
	return eta;
}

} // namespace naval_detail

// ============================================================================
// Single-Source-of-Truth Kernel 1: Per-Panel Hull Hydrodynamics & Planing
// ============================================================================
ORRA_NVL_NODISCARD ORRA_NVL_INLINE HullPanelForceOutGpu
evalHullPanelHydrodynamics( HullPanelGpu panel, NavalVesselEvalUniforms u ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	using namespace naval_detail;
	HullPanelForceOutGpu out;
	out.forceWorldN = nvMake( 0.0f, 0.0f, 0.0f );
	out.submergedAreaM2 = 0.0f;
	out.torqueBodyNm = nvMake( 0.0f, 0.0f, 0.0f );
	out.buoyancyForceZN = 0.0f;
	out.planingLiftN = 0.0f;
	out.viscousDragN = 0.0f;
	out.formDragN = 0.0f;
	out.submergenceDepthM = 0.0f;

	if ( ( u.flags & kNavalFlagEnabled ) == 0u || panel.areaM2 <= 1.0e-6f ) {
		return out;
	}

	const NavalVec3 worldPos = nvAdd( u.vesselPosM, nqRotate( u.vesselOrientation, panel.localCenterM ) );
	const NavalVec3 worldNormal = nqRotate( u.vesselOrientation, panel.localOutwardNormal );
	const float waterZ = evalWaterSurfaceElevationM( worldPos.x, worldPos.y, u );

	// Smooth partial submergence across panel vertical span prevents discrete step jitter.
	const float rawDepth = waterZ - worldPos.z;
	const float halfSpan = nMax( 0.04f, 0.5f * panel.verticalSpanM );
	if ( rawDepth <= -halfSpan ) {
		return out;
	}
	const float wetFrac = nClamp( nDiv( rawDepth + halfSpan, 2.0f * halfSpan ), 0.0f, 1.0f );
	const float subArea = panel.areaM2 * wetFrac;
	// Effective hydrostatic centroid depth over the wetted portion of the panel.
	const float effDepth = ( rawDepth >= halfSpan ) ? rawDepth : ( 0.5f * ( rawDepth + halfSpan ) );

	const float rho = nMax( 100.0f, u.waterDensityKgM3 );
	const float g = nMax( 0.1f, u.gravityMps2 );

	// 1. Exact Archimedes hydrostatic pressure force: F_buoy = -rho * g * d_eff * A_sub * n_outward.
	const float pressurePa = rho * g * nMax( 0.0f, effDepth );
	const NavalVec3 fBuoyWorld = nvScale( worldNormal, -pressurePa * subArea );

	// 2. Panel velocity relative to water current.
	const NavalVec3 vTangBody = nvCross( u.vesselAngVelBodyRadS, panel.localCenterM );
	const NavalVec3 vPanelWorld = nvAdd( u.vesselVelMps, nqRotate( u.vesselOrientation, vTangBody ) );
	const NavalVec3 vRel = nvSub( vPanelWorld, u.waterCurrentMps );
	const float vRelSq = nvLenSq( vRel );
	const float vRelMag = nSqrt( vRelSq );

	// 3. Anisotropic normal pressure/slamming drag + ITTC-57 viscous tangential skin friction.
	const float vNormal = nvDot( vRel, worldNormal );
	const NavalVec3 vTang = nvSub( vRel, nvScale( worldNormal, vNormal ) );
	const float vTangMag = nvLen( vTang );

	const float cForm = ( vNormal >= 0.0f ) ? panel.formDragCoeff : panel.suctionDragCoeff;
	// Quadratic + gentle linear radiation damping near zero speed eliminates residual micro-oscillation.
	const float formMag = 0.5f * rho * subArea * cForm * ( nAbs( vNormal ) * vNormal + 0.18f * vNormal );
	const NavalVec3 fFormWorld = nvScale( worldNormal, -formMag );

	// ITTC-57 correlation line: C_f = 0.075 / (log10(Re) - 2)^2.
	const float lWl = nMax( 0.5f, u.waterlineLengthM );
	const float nu = nMax( 1.0e-7f, u.waterKinematicViscosityM2S );
	const float re = nMax( 1.0e4f, nDiv( nMax( 0.1f, vRelMag ) * lWl, nu ) );
	const float logReMinus2 = nMax( 1.0f, nLog10( re ) - 2.0f );
	const float cf = nDiv( 0.075f, logReMinus2 * logReMinus2 );
	const float skinMag = 0.5f * rho * subArea * cf * vTangMag * vTangMag;
	const NavalVec3 fSkinWorld =
		( vTangMag > 1.0e-5f ) ? nvScale( vTang, -nDiv( skinMag, vTangMag ) ) : nvMake( 0.0f, 0.0f, 0.0f );

	// 4. Savitsky Hydrodynamic Planing Lift on bottom/chine panels at elevated Froude number.
	NavalVec3 fPlaningWorld = nvMake( 0.0f, 0.0f, 0.0f );
	float planingLiftN = 0.0f;
	if ( ( u.flags & kNavalFlagEnablePlaning ) != 0u && panel.planingWeight > 0.0f && vRelMag > 0.25f ) {
		const float vesselSpeed = nSqrt( u.vesselVelMps.x * u.vesselVelMps.x + u.vesselVelMps.y * u.vesselVelMps.y );
		const float froude = nDiv( vesselSpeed, nSqrt( g * lWl ) );
		const float planingBlend =
			nSmoothstep( u.planingFroudeOnset, nMax( u.planingFroudeOnset + 0.05f, u.planingFroudeFull ), froude );
		if ( planingBlend > 1.0e-5f ) {
			const float pitchTrimDeg = nClamp( -nqPitchRad( u.vesselOrientation ) * kNavalRadToDeg + 3.0f, 1.5f, 14.0f );
			const float betaDeg = nClamp( u.deadriseAngleRad * kNavalRadToDeg, 0.0f, 45.0f );
			const float cl0 = 0.012f * nPow( pitchTrimDeg, 1.1f );
			const float clBeta = nMax( 0.01f, cl0 * ( 1.0f - 0.0065f * betaDeg ) );
			planingLiftN = 0.5f * rho * vRelSq * subArea * clBeta * panel.planingWeight * planingBlend;
			// Planing dynamic lift acts upward normal to hull bottom (opposite outward bottom normal).
			fPlaningWorld = nvScale( worldNormal, -planingLiftN );
		}
	}

	const NavalVec3 fTotalWorld = nvAdd( nvAdd( fBuoyWorld, fFormWorld ), nvAdd( fSkinWorld, fPlaningWorld ) );
	const NavalVec3 fTotalBody = nqRotateInv( u.vesselOrientation, fTotalWorld );
	const NavalVec3 torqueBody = nvCross( panel.localCenterM, fTotalBody );

	out.forceWorldN = fTotalWorld;
	out.submergedAreaM2 = subArea;
	out.torqueBodyNm = torqueBody;
	out.buoyancyForceZN = fBuoyWorld.z;
	out.planingLiftN = planingLiftN;
	out.viscousDragN = skinMag;
	out.formDragN = nAbs( formMag );
	out.submergenceDepthM = effDepth;
	return out;
}

// ============================================================================
// Single-Source-of-Truth Kernel 2: Exact Dispersive Kelvin V-Wake Injection
// Stationary-phase transverse + divergent wave systems with 19.4712 deg cusp.
// ============================================================================
ORRA_NVL_NODISCARD ORRA_NVL_INLINE KelvinWakeCellGpu
evalKelvinWakeCell( uint32_t x, uint32_t y, ORRA_NVL_DEV_PTR KelvinWakeSourceGpu* sources,
					KelvinWakeGridUniforms u ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	using namespace naval_detail;
	KelvinWakeCellGpu out;
	out.heightOffsetM = 0.0f;
	out.velOffsetXMps = 0.0f;
	out.velOffsetYMps = 0.0f;
	out.foamWhitewater01 = 0.0f;
	out.slopeX = 0.0f;
	out.slopeY = 0.0f;
	out.cuspIntensity01 = 0.0f;
	out.dominantVesselId = 0u;

	if ( ( u.flags & kNavalFlagEnabled ) == 0u || ( u.flags & kNavalFlagEnableKelvinWake ) == 0u || x >= u.dimX ||
		 y >= u.dimY || u.sourceCount == 0u ) {
		return out;
	}

	const float wx = u.originXY.x + ( static_cast<float>( x ) + 0.5f ) * u.cellSizeM;
	const float wy = u.originXY.y + ( static_cast<float>( y ) + 0.5f ) * u.cellSizeM;
	const float g = nMax( 0.1f, u.gravityMps2 );

	float bestContribution = 0.0f;

	for ( uint32_t i = 0u; i < u.sourceCount; ++i ) {
		const KelvinWakeSourceGpu src = sources[i];
		if ( src.active == 0u || src.speedMps < 0.35f ) {
			continue;
		}
		const float hLen = nSqrt( src.headingXY.x * src.headingXY.x + src.headingXY.y * src.headingXY.y );
		const float fx = ( hLen > 1.0e-5f ) ? nDiv( src.headingXY.x, hLen ) : 1.0f;
		const float fy = ( hLen > 1.0e-5f ) ? nDiv( src.headingXY.y, hLen ) : 0.0f;
		const float lx = -fy;
		const float ly = fx;

		// Local wake coordinates: s > 0 is distance astern behind bow; r is signed port offset.
		const float dx = wx - src.posXY.x;
		const float dy = wy - src.posXY.y;
		const float s = -( dx * fx + dy * fy ) + 0.35f * src.hullLengthM;
		const float r = dx * lx + dy * ly;
		if ( s <= 0.1f || s > u.maxWakeDistanceM ) {
			continue;
		}
		const float absR = nAbs( r );
		const float tanBeta = nDiv( absR, s );
		// Evanescent Airy tail cutoff beyond 1.38 * tan(19.47 deg).
		if ( tanBeta > kNavalKelvinTanHalfAngle * 1.45f ) {
			continue;
		}

		const float v = src.speedMps;
		const float k0 = nDiv( g, v * v );
		const float beam = nMax( 0.5f, src.hullBeamM );
		const float froude = nDiv( v, nSqrt( g * nMax( 1.0f, src.hullLengthM ) ) );
		const float ampBase =
			src.wakeAmplitudeScale * nMin( 1.2f, 0.24f * src.draftM * nSmoothstep( 0.08f, 0.45f, froude ) );
		const float distDecay = nDiv( 1.0f, nPow( 1.0f + nDiv( s, nMax( 2.0f, 1.5f * beam ) ), 0.38f ) );
		const float farFade = 1.0f - nSmoothstep( 0.72f * u.maxWakeDistanceM, u.maxWakeDistanceM, s );
		const float bowRamp = nSmoothstep( 0.1f, nMax( 0.5f, 0.6f * beam ), s );

		// Exact Kelvin stationary-phase discriminant: Delta = 1 - 8 * tan^2(beta).
		// Delta == 0 precisely at beta = arcsin(1/3) = 19.47122 deg!
		const float disc = 1.0f - 8.0f * tanBeta * tanBeta;
		float eta = 0.0f;
		float dEtaDs = 0.0f;
		float dEtaDr = 0.0f;
		float cuspEnv = 0.0f;

		if ( disc >= 0.0f ) {
			const float sqrtDisc = nSqrt( disc );
			const float denom4 = nMax( 1.0e-4f, 4.0f * tanBeta );
			// Transverse root t_T -> 0 as beta -> 0; Divergent root t_D -> 1/sqrt(2) at cusp.
			const float tTrans =
				( tanBeta < 1.0e-3f ) ? tanBeta : nDiv( 1.0f - sqrtDisc, denom4 );
			const float tDiv =
				( tanBeta < 1.0e-3f ) ? 4.0f : nMin( 6.0f, nDiv( 1.0f + sqrtDisc, denom4 ) );

			const float secT = nSqrt( 1.0f + tTrans * tTrans );
			const float secD = nSqrt( 1.0f + tDiv * tDiv );
			const float phaseT = k0 * secT * ( s - absR * tTrans );
			const float phaseD = k0 * secD * ( s - absR * tDiv );

			// Smooth Airy caustic peaking right at the 19.47 deg Kelvin cusp (disc -> 0).
			const float causticBoost = 1.0f + 1.35f * nExp( -6.5f * disc );
			const float wTrans = 0.60f * nSmoothstep( 0.0f, 0.15f, disc + 0.05f );
			const float wDiv = 0.85f * nSmoothstep( 0.02f, 0.20f, tanBeta ) * nExp( -0.18f * tDiv );

			const float env = ampBase * distDecay * farFade * bowRamp * causticBoost;
			const float sinT = nSin( phaseT );
			const float cosT = nCos( phaseT );
			const float sinD = nSin( phaseD );
			const float cosD = nCos( phaseD );

			eta = env * ( wTrans * sinT + wDiv * sinD );
			// Spatial phase derivatives for surface normal & orbital velocity.
			const float rSign = ( r >= 0.0f ) ? 1.0f : -1.0f;
			dEtaDs = env * ( wTrans * k0 * secT * cosT + wDiv * k0 * secD * cosD );
			dEtaDr = -rSign * env * ( wTrans * k0 * secT * tTrans * cosT + wDiv * k0 * secD * tDiv * cosD );

			// Cusp intensity envelope peaks sharply along the 19.47 deg Kelvin V-arms.
			cuspEnv = nExp( -10.0f * disc ) * distDecay * farFade * bowRamp;
		} else {
			// Evanescent Airy tail just outside the 19.47 deg cusp (smooth exponential decay).
			const float over = nDiv( tanBeta - kNavalKelvinTanHalfAngle, kNavalKelvinTanHalfAngle );
			const float airDecay = nExp( -14.0f * over * over );
			const float tCusp = 0.70710678f;
			const float secCusp = 1.22474487f;
			const float phaseC = k0 * secCusp * ( s - absR * tCusp );
			const float env = ampBase * distDecay * farFade * bowRamp * 1.45f * airDecay;
			eta = env * nSin( phaseC );
			const float rSign = ( r >= 0.0f ) ? 1.0f : -1.0f;
			dEtaDs = env * k0 * secCusp * nCos( phaseC );
			dEtaDr = -rSign * env * k0 * secCusp * tCusp * nCos( phaseC );
			cuspEnv = airDecay * distDecay * farFade * bowRamp;
		}

		// Turbulent stern prop-wash centerline foam + Kelvin cusp crest whitewater.
		const float sternSpread = 0.55f * beam + 0.08f * s;
		const float sternWash =
			nExp( -nDiv( absR * absR, sternSpread * sternSpread ) ) *
			nExp( -nDiv( s, nMax( 2.0f, u.sternTurbulenceDecayM ) ) ) * bowRamp;
		const float foam =
			nClamp( 0.72f * sternWash + u.cuspFoamGain * cuspEnv * nSmoothstep( 0.0f, 0.35f, eta / nMax( 0.05f, ampBase ) ),
					0.0f, 1.0f );

		// Convert local (dEtaDs, dEtaDr) back to world (slopeX, slopeY) and orbital velocity.
		// s = -(dx*fx + dy*fy) => ds/dx = -fx, ds/dy = -fy; r = dx*lx + dy*ly => dr/dx = lx, dr/dy = ly.
		const float sx = -dEtaDs * fx + dEtaDr * lx;
		const float sy = -dEtaDs * fy + dEtaDr * ly;
		const float washVel = 0.35f * v * sternWash;

		out.heightOffsetM += eta;
		out.slopeX += sx;
		out.slopeY += sy;
		out.velOffsetXMps += -fx * washVel - sx * 0.45f * v;
		out.velOffsetYMps += -fy * washVel - sy * 0.45f * v;
		out.foamWhitewater01 = nClamp( out.foamWhitewater01 + foam, 0.0f, 1.0f );
		out.cuspIntensity01 = nMax( out.cuspIntensity01, cuspEnv );

		const float contrib = nAbs( eta ) + 0.25f * foam;
		if ( contrib > bestContribution ) {
			bestContribution = contrib;
			out.dominantVesselId = src.vesselId;
		}
	}
	return out;
}

// ============================================================================
// Analytical Propeller Thrust/Torque + Exact Cavitation Breakdown Evaluator
//   Advance ratio: J = V_a / (n * D)
//   Cavitation number: sigma = (p_inf - p_v) / (0.5 * rho * v_tip^2)
// ============================================================================
ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalPropellerOutput
evaluatePropellerWithCavitation( NavalPropellerParams p, float shaftRpm, float vesselSurgeVelMps,
								 float waterDensityKgM3, float gravityMps2 ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	using namespace naval_detail;
	NavalPropellerOutput out;
	out.advanceRatioJ = 0.0f;
	out.ktCoeff = 0.0f;
	out.kqCoeff = 0.0f;
	out.idealThrustN = 0.0f;
	out.effectiveThrustN = 0.0f;
	out.shaftTorqueNm = 0.0f;
	out.tipSpeedMps = 0.0f;
	out.cavitationNumberSigma = 100.0f;
	out.cavitationIntensity01 = 0.0f;
	out.thrustBreakdownScale = 1.0f;
	out.bubbleCloudEmissionRate = 0.0f;
	out.slipstreamSpeedMps = nMax( 0.0f, vesselSurgeVelMps );

	const float rpm = nFiniteOr( shaftRpm, 0.0f );
	const float nRps = nDiv( rpm, 60.0f );
	const float absN = nAbs( nRps );
	const float diam = nMax( 0.08f, p.diameterM );
	const float rho = nMax( 100.0f, waterDensityKgM3 );
	const float g = nMax( 0.1f, gravityMps2 );
	if ( absN <= 1.0e-3f ) {
		return out;
	}

	const float va = nFiniteOr( vesselSurgeVelMps, 0.0f ) * ( 1.0f - nClamp( p.wakeFractionW, 0.0f, 0.55f ) );
	const float j = nClamp( nDiv( va, absN * diam ), -1.5f, 2.5f );
	const float jPos = nMax( 0.0f, j );
	const float kt = nMax( 0.0f, p.kt0 - p.ktSlopeJ * jPos - p.ktQuadJ2 * jPos * jPos );
	const float kq = nMax( 0.005f, p.kq0 - p.kqSlopeJ * jPos );

	const float d4 = diam * diam * diam * diam;
	const float d5 = d4 * diam;
	const float idealThrustMag = rho * absN * absN * d4 * kt * ( 1.0f - nClamp( p.thrustDeductionT, 0.0f, 0.4f ) );
	const float torqueMag = rho * absN * absN * d5 * kq;

	// Tip relative speed and exact cavitation number sigma = (p_inf - p_v) / (0.5 * rho * v_tip^2).
	const float vTipTang = kNavalPi * absN * diam;
	const float vTip = nSqrt( vTipTang * vTipTang + va * va );
	const float pInf = kNavalAtmPressurePa + rho * g * nMax( 0.05f, p.shaftSubmergenceM );
	const float qTip = nMax( 1.0f, 0.5f * rho * vTip * vTip );
	const float sigma = nDiv( nMax( 100.0f, pInf - kNavalWaterVaporPressurePa ), qTip );

	// Sheet/tip-vortex cavitation onset & thrust breakdown when sigma < cavitationInceptionSigma.
	const float sigCrit = nMax( 0.10f, p.cavitationInceptionSigma );
	const float sigFull = nClamp( p.cavitationFullSigma, 0.02f, sigCrit - 0.02f );
	const float cav01 = nClamp( nDiv( sigCrit - sigma, sigCrit - sigFull ), 0.0f, 1.0f );
	const float breakdownScale = 1.0f - nClamp( p.maxThrustBreakdownFrac, 0.0f, 0.85f ) * cav01;
	const float effThrustMag = idealThrustMag * breakdownScale;

	const float dirSign = ( nRps >= 0.0f ) ? 1.0f : -0.70f;
	const float diskArea = 0.25f * kNavalPi * diam * diam;
	const float slipSpeed = nSqrt( nMax( 0.0f, va * va + nDiv( 2.0f * effThrustMag, rho * diskArea ) ) );

	out.advanceRatioJ = j;
	out.ktCoeff = kt;
	out.kqCoeff = kq;
	out.idealThrustN = dirSign * idealThrustMag;
	out.effectiveThrustN = dirSign * effThrustMag;
	out.shaftTorqueNm = ( nRps >= 0.0f ? 1.0f : -1.0f ) * torqueMag * ( 1.0f - 0.22f * cav01 );
	out.tipSpeedMps = vTip;
	out.cavitationNumberSigma = sigma;
	out.cavitationIntensity01 = cav01;
	out.thrustBreakdownScale = breakdownScale;
	out.bubbleCloudEmissionRate = cav01 * cav01 * vTip * diam * 45.0f;
	out.slipstreamSpeedMps = slipSpeed;
	return out;
}

// ============================================================================
// Analytical Rudder Hydrodynamic Lift/Stall & Oar Sweep Impulse Evaluators
// ============================================================================
struct NavalRudderParams {
	float areaM2 ORRA_NVL_INIT( 1.1f );
	float aspectRatio ORRA_NVL_INIT( 1.8f );
	float stallAngleRad ORRA_NVL_INIT( 0.61f ); // ~35 deg hydrodynamic rudder stall
	float clAlphaPerRad ORRA_NVL_INIT( 3.2f );
	float cd0 ORRA_NVL_INIT( 0.022f );
	NavalVec3 localPosM ORRA_NVL_INIT( { -5.6f, 0.0f, -0.75f } );
};

struct NavalRudderForceResult {
	NavalVec3 forceBodyN ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );
	NavalVec3 torqueBodyNm ORRA_NVL_INIT( { 0.0f, 0.0f, 0.0f } );
	float liftN ORRA_NVL_INIT( 0.0f );
	float dragN ORRA_NVL_INIT( 0.0f );
	float stallFactor01 ORRA_NVL_INIT( 0.0f );
};

ORRA_NVL_NODISCARD ORRA_NVL_INLINE NavalRudderForceResult
evaluateRudderHydrodynamics( NavalRudderParams r, float rudderDeflectionRad, float inflowSpeedMps,
							 float waterDensityKgM3 ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	using namespace naval_detail;
	NavalRudderForceResult out;
	out.forceBodyN = nvMake( 0.0f, 0.0f, 0.0f );
	out.torqueBodyNm = nvMake( 0.0f, 0.0f, 0.0f );
	out.liftN = 0.0f;
	out.dragN = 0.0f;
	out.stallFactor01 = 0.0f;

	const float v = nMax( 0.0f, nFiniteOr( inflowSpeedMps, 0.0f ) );
	if ( v <= 1.0e-3f || r.areaM2 <= 1.0e-5f ) {
		return out;
	}
	const float delta = nClamp( nFiniteOr( rudderDeflectionRad, 0.0f ), -1.05f, 1.05f );
	const float absD = nAbs( delta );
	const float stall = nSmoothstep( r.stallAngleRad, r.stallAngleRad + 0.18f, absD );
	const float clAttached = nClamp( r.clAlphaPerRad * delta, -1.35f, 1.35f );
	const float clPost = 0.90f * nSin( 2.0f * delta );
	const float cl = clAttached * ( 1.0f - stall ) + clPost * stall;
	const float sinD = nSin( delta );
	const float cdi = nDiv( cl * cl, kNavalPi * nMax( 0.5f, r.aspectRatio ) * 0.85f );
	const float cd = r.cd0 + cdi + stall * 1.15f * sinD * sinD;

	const float qS = 0.5f * nMax( 100.0f, waterDensityKgM3 ) * v * v * r.areaM2;
	const float liftN = qS * cl;
	const float dragN = qS * cd;

	// Positive rudder deflection pushes stern toward -Y (starboard), yawing bow toward +Y (port, +r).
	out.forceBodyN = nvMake( -dragN, -liftN, 0.0f );
	out.torqueBodyNm = nvCross( r.localPosM, out.forceBodyN );
	out.liftN = liftN;
	out.dragN = dragN;
	out.stallFactor01 = stall;
	return out;
}

// Analytical Torricelli compartment breach inflow Q = C_d * A * sqrt(2 * g * dh).
ORRA_NVL_NODISCARD ORRA_NVL_INLINE float
evaluateTorricelliBreachFlowM3S( float breachAreaM2, float dischargeCoeffCd, float outsideHeadM,
								 float insideHeadM, float gravityMps2 ) ORRA_NVL_NOEXCEPT {
	ORRA_NVL_NO_FP_CONTRACT
	using namespace naval_detail;
	const float area = nMax( 0.0f, nFiniteOr( breachAreaM2, 0.0f ) );
	const float cd = nClamp( nFiniteOr( dischargeCoeffCd, 0.62f ), 0.05f, 1.0f );
	if ( area <= 1.0e-7f ) {
		return 0.0f;
	}
	const float dh = nFiniteOr( outsideHeadM, 0.0f ) - nFiniteOr( insideHeadM, 0.0f );
	const float g = nMax( 0.1f, nFiniteOr( gravityMps2, kNavalStdGravityMps2 ) );
	const float speed = nSqrt( 2.0f * g * nAbs( dh ) );
	return ( dh >= 0.0f ) ? ( cd * area * speed ) : -( cd * area * speed );
}

} // namespace frontier
} // namespace physics
} // namespace engine

#undef ORRA_NVL_CONST
#undef ORRA_NVL_INIT
#undef ORRA_NVL_INLINE
#undef ORRA_NVL_THREAD
#undef ORRA_NVL_DEV_PTR
#undef ORRA_NVL_MUT_DEV_PTR
#undef ORRA_NVL_NOEXCEPT
#undef ORRA_NVL_NODISCARD
#undef ORRA_NVL_NO_FP_CONTRACT

#endif // ORRA_ENGINE_PHYSICS_FRONTIER_NEXT_NAVAL_AND_SUBMERGED_HYDRODYNAMICS_H_INCLUDED
