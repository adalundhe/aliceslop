#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_H_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_H_INCLUDED

// ============================================================================
// OrraMetal Open-World Crafting — Hydrological Water-Body Network Engine
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Portable Hydraulics
//
// Features:
//  - Connected open-world water-body network: rivers, streams, lakes, ponds,
//    canals, and tidal ocean coastlines.
//  - Manning open-channel hydraulics + narrow-rapids continuity (Q = A * v)
//    with automatic Froude-driven whitewater rapids foam.
//  - Analytical 2D potential-flow obstacle deflection (exact Joukowski /
//    cylinder doublet superposition -> zero normal penetration on boulders,
//    streamlined bridge piers, and river islands) + downstream von Karman
//    wake velocity deficit, alternating vortex shedding curl, and foam trail.
//  - Elevation-consistent horizontal lake basin evaluation clipped cleanly by
//    terrain elevation (never floats above basin rims).
//  - Automatic waterfall spillway ballistic trajectory evaluator and plunge-
//    pool mist/foam/acoustic-roar/wet-splash zone synthesis.
//  - Dynamic intertidal ocean shoreline & wave run-up swash wet-sand margin.
//
// Coordinate & Unit Conventions (OrraMetal Z-up, SI):
//  - Right-handed Z-up (+Z elevation in metres), positions in metres,
//    velocities in m/s, volumetric discharge in m^3/s, time in seconds,
//    angles in radians, acoustic sound pressure level in dB SPL.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_HW_CONST static constant constexpr
#define ORRA_HW_INIT( x )
#define ORRA_HW_THREAD thread
#define ORRA_HW_DEV_PTR const device
#define ORRA_HW_NOEXCEPT
#define ORRA_HW_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_HW_CONST inline constexpr
#define ORRA_HW_INIT( x ) = x
#define ORRA_HW_THREAD
#define ORRA_HW_DEV_PTR const
#define ORRA_HW_NOEXCEPT noexcept
#define ORRA_HW_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace openworld {

// ============================================================================
// Immutable Physical, Mathematical & Bit-Layout Constants (CODATA / SI)
// ============================================================================
ORRA_HW_CONST uint32_t kHydroInvalidIndex = 0xFFFFFFFFu;
ORRA_HW_CONST uint32_t kHydroShoreStencilRadiusCells = 4u;

ORRA_HW_CONST float kHwTwoPi = 6.28318530717958647692f;
ORRA_HW_CONST float kHwGravityMps2 = 9.80665f;
ORRA_HW_CONST float kHwTwoThirds = 0.66666666666666667f;

#ifndef __METAL_VERSION__
inline constexpr float kHwPi = 3.14159265358979323846f;
inline constexpr float kHwHalfPi = 1.57079632679489661923f;
inline constexpr float kHwFreshWaterDensityKgM3 = 1000.0f;
inline constexpr float kHwSeawaterDensityKgM3 = 1025.0f;
inline constexpr float kHwOneThird = 0.33333333333333333f;
#endif

// ============================================================================
// Enums & Bitmasks
// ============================================================================
enum WaterBodyKind : uint32_t {
	kWaterRiver = 0u,
	kWaterStream = 1u,
	kWaterLake = 2u,
	kWaterPond = 3u,
	kWaterCanal = 4u,
	kWaterOceanCoast = 5u,
	kWaterBodyNone = 255u,
};

enum FlowObstacleKind : uint32_t {
	kObsBoulder = 0u,
	kObsBridgePier = 1u,
	kObsIsland = 2u,
};

enum RiverNodeFlags : uint32_t {
	kRiverNodeFlagNone = 0u,
	kRiverNodeFlagActive = 1u << 0u,
	kRiverNodeFlagSplineStart = 1u << 1u,
	kRiverNodeFlagSplineEnd = 1u << 2u,
	kRiverNodeFlagWaterfallCrest = 1u << 3u,
	kRiverNodeFlagCanalLined = 1u << 4u,
	kRiverNodeFlagTidalEstuary = 1u << 5u,
};

enum LakeBasinFlags : uint32_t {
	kLakeFlagNone = 0u,
	kLakeFlagActive = 1u << 0u,
	kLakeFlagRimClamped = 1u << 1u,
	kLakeFlagTidalConnected = 1u << 2u,
	kLakeFlagOutflowSpillway = 1u << 3u,
};

enum FlowObstacleFlags : uint32_t {
	kObstacleFlagNone = 0u,
	kObstacleFlagActive = 1u << 0u,
	kObstacleFlagElliptical = 1u << 1u,
	kObstacleFlagEmergent = 1u << 2u,
};

enum WaterFlowCellFlags : uint32_t {
	kCellFlagNone = 0u,
	kCellFlagSubmerged = 1u << 8u,
	kCellFlagRapids = 1u << 9u,
	kCellFlagObstacleWake = 1u << 10u,
	kCellFlagWaterfallPlunge = 1u << 11u,
	kCellFlagIntertidalSwash = 1u << 12u,
	kCellFlagOceanTidal = 1u << 13u,
	kCellFlagLakeBasin = 1u << 14u,
};

enum HydrologyUniformFlags : uint32_t {
	kHydroFlagNone = 0u,
	kHydroFlagEnabled = 1u << 0u,
	kHydroFlagHasTerrainHeightfield = 1u << 1u,
	kHydroFlagOceanCoastEnabled = 1u << 2u,
	kHydroFlagIntertidalSwashEnabled = 1u << 3u,
	kHydroFlagObstacleWakeEnabled = 1u << 4u,
};

// ============================================================================
// Portable Packed Vector Primitives (Zero Hidden Padding in C++20 & Metal 3.1)
// ============================================================================
struct HydroVec2 {
	float x ORRA_HW_INIT( 0.0f );
	float y ORRA_HW_INIT( 0.0f );
};
static_assert( sizeof( HydroVec2 ) == 8u, "HydroVec2 ABI must be exactly 8 bytes" );

struct HydroVec3 {
	float x ORRA_HW_INIT( 0.0f );
	float y ORRA_HW_INIT( 0.0f );
	float z ORRA_HW_INIT( 0.0f );
};
static_assert( sizeof( HydroVec3 ) == 12u, "HydroVec3 ABI must be exactly 12 bytes" );

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact ABI Sizes & 16B Alignment)
// ============================================================================

// Connected river / stream / canal spline node (48 bytes exact).
struct alignas( 16 ) RiverNodeGpu {
	HydroVec3 worldPosM ORRA_HW_INIT( {} );                    // [ 0..11] (x, y, waterSurfaceZ) in metres
	float widthM ORRA_HW_INIT( 8.0f );                         // [12..15] wetted channel width (m)
	float bedDepthM ORRA_HW_INIT( 1.5f );                      // [16..19] thalweg bed depth below surface (m)
	float dischargeM3S ORRA_HW_INIT( 12.0f );                  // [20..23] volumetric flow Q (m^3/s)
	float manningRoughness ORRA_HW_INIT( 0.035f );             // [24..27] Manning's n (s / m^(1/3))
	float slopeRad ORRA_HW_INIT( 0.01f );                      // [28..31] local reach slope angle (rad)
	uint32_t flags ORRA_HW_INIT( kRiverNodeFlagActive );       // [32..35] RiverNodeFlags bitmask
	uint32_t splineId ORRA_HW_INIT( 0u );                      // [36..39] connected spline ID
	uint32_t nextNodeIndex ORRA_HW_INIT( kHydroInvalidIndex ); // [40..43] downstream node index or invalid
	uint32_t bodyKind ORRA_HW_INIT( kWaterRiver );             // [44..47] kWaterRiver/kWaterStream/kWaterCanal
};
static_assert( sizeof( RiverNodeGpu ) == 48u, "RiverNodeGpu ABI must be exactly 48 bytes" );
static_assert( alignof( RiverNodeGpu ) == 16u, "RiverNodeGpu must be 16-byte aligned" );

// Elevation-consistent horizontal lake or pond basin descriptor (48 bytes exact).
struct alignas( 16 ) LakeBasinGpu {
	HydroVec2 centerXY ORRA_HW_INIT( {} );                // [ 0.. 7] basin world XY center (m)
	HydroVec2 radiusXY ORRA_HW_INIT( {} );                // [ 8..15] semi-axes rx, ry (m)
	float waterElevationM ORRA_HW_INIT( 0.0f );           // [16..19] strictly horizontal surface Z (m)
	float maxDepthM ORRA_HW_INIT( 4.0f );                 // [20..23] maximum basin depth (m)
	float shorelineBlendM ORRA_HW_INIT( 3.0f );           // [24..27] perimeter shoreline blend band (m)
	float inflowM3S ORRA_HW_INIT( 0.0f );                 // [28..31] cumulative tributary inflow (m^3/s)
	float outflowM3S ORRA_HW_INIT( 0.0f );                // [32..35] cumulative spillway outflow (m^3/s)
	uint32_t basinId ORRA_HW_INIT( 0u );                  // [36..39] unique basin identifier
	uint32_t bodyKind ORRA_HW_INIT( kWaterLake );         // [40..43] kWaterLake or kWaterPond
	uint32_t flags ORRA_HW_INIT( kLakeFlagActive );       // [44..47] LakeBasinFlags bitmask
};
static_assert( sizeof( LakeBasinGpu ) == 48u, "LakeBasinGpu ABI must be exactly 48 bytes" );
static_assert( alignof( LakeBasinGpu ) == 16u, "LakeBasinGpu must be 16-byte aligned" );

// Potential-flow & von Karman wake obstacle (boulder, bridge pier, island; 32 bytes exact).
struct alignas( 16 ) FlowObstacleGpu {
	HydroVec2 centerXY ORRA_HW_INIT( {} );                                      // [ 0.. 7] obstacle XY center (m)
	float radiusM ORRA_HW_INIT( 2.0f );                                         // [ 8..11] primary radius / semi-major a (m)
	float heightM ORRA_HW_INIT( 3.0f );                                         // [12..15] height above local bed (m)
	float dragCoeff ORRA_HW_INIT( 0.85f );                                      // [16..19] drag coeff C_d (wake/foam)
	uint32_t obstacleKind ORRA_HW_INIT( kObsBoulder );                          // [20..23] FlowObstacleKind
	uint32_t flags ORRA_HW_INIT( kObstacleFlagActive | kObstacleFlagEmergent ); // [24..27] FlowObstacleFlags
	float minorAxisRatio ORRA_HW_INIT( 1.0f );                                  // [28..31] ellipse b/a in (0, 1]
};
static_assert( sizeof( FlowObstacleGpu ) == 32u, "FlowObstacleGpu ABI must be exactly 32 bytes" );
static_assert( alignof( FlowObstacleGpu ) == 16u, "FlowObstacleGpu must be 16-byte aligned" );

// Detected waterfall spillway, ballistic plunge geometry & emitter payload (64 bytes exact).
struct alignas( 16 ) WaterfallSpillwayRecord {
	HydroVec3 crestPosM ORRA_HW_INIT( {} );                  // [ 0..11] waterfall crest brink XYZ (m)
	float crestWidthM ORRA_HW_INIT( 0.0f );                  // [12..15] crest sheet width (m)
	HydroVec3 plungePosM ORRA_HW_INIT( {} );                 // [16..27] ballistic plunge-pool impact XYZ (m)
	float dropHeightM ORRA_HW_INIT( 0.0f );                  // [28..31] vertical drop height H (m)
	float launchSpeedMps ORRA_HW_INIT( 0.0f );               // [32..35] horizontal launch speed v_0 (m/s)
	float dischargeM3S ORRA_HW_INIT( 0.0f );                 // [36..39] spillway volumetric discharge Q (m^3/s)
	float foamIntensity01 ORRA_HW_INIT( 0.0f );              // [40..43] plunge-pool whitewater foam [0..1]
	float mistRadiusM ORRA_HW_INIT( 0.0f );                  // [44..47] buoyant spray/mist emitter radius (m)
	float acousticRoarDb ORRA_HW_INIT( 0.0f );               // [48..51] plunge-pool acoustic roar SPL (dB)
	float wetSplashRadiusM ORRA_HW_INIT( 0.0f );             // [52..55] surrounding wet splash zone radius (m)
	float freeFallTimeSec ORRA_HW_INIT( 0.0f );              // [56..59] ballistic fall time sqrt(2H/g) (s)
	uint32_t sourceNodeIndex ORRA_HW_INIT( kHydroInvalidIndex ); // [60..63] crest RiverNodeGpu index
};
static_assert( sizeof( WaterfallSpillwayRecord ) == 64u,
			   "WaterfallSpillwayRecord ABI must be exactly 64 bytes" );
static_assert( alignof( WaterfallSpillwayRecord ) == 16u,
			   "WaterfallSpillwayRecord must be 16-byte aligned" );

// Baked 2D hydrological flowmap, depth, foam, wetness & curl cell (32 bytes exact).
struct alignas( 16 ) WaterFlowCellGpu {
	float waterSurfaceZ ORRA_HW_INIT( 0.0f );                // [ 0.. 3] water surface elevation Z (m)
	float waterDepthM ORRA_HW_INIT( 0.0f );                  // [ 4.. 7] local water column depth (m)
	HydroVec2 velocityXY ORRA_HW_INIT( {} );                 // [ 8..15] 2D surface flow velocity (m/s)
	float foamWhitewater01 ORRA_HW_INIT( 0.0f );             // [16..19] rapids/wake/surf/plunge foam [0..1]
	float wetShoreline01 ORRA_HW_INIT( 0.0f );               // [20..23] shoreline/swash wetness [0..1]
	float turbulenceCurl ORRA_HW_INIT( 0.0f );               // [24..27] signed 2D vorticity/turbulence (1/s)
	uint32_t bodyKindAndFlags ORRA_HW_INIT( kWaterBodyNone ); // [28..31] [0..7] WaterBodyKind, [8..31] flags
};
static_assert( sizeof( WaterFlowCellGpu ) == 32u, "WaterFlowCellGpu ABI must be exactly 32 bytes" );
static_assert( alignof( WaterFlowCellGpu ) == 16u, "WaterFlowCellGpu must be 16-byte aligned" );

// Hydrology compute uniform block carrying domain, counts, tide/swash & config physics (128 bytes exact).
struct alignas( 16 ) HydrologyUniforms {
	HydroVec2 worldOriginXY ORRA_HW_INIT( {} );              // [  0..  7] domain world XY origin (m)
	float worldSpanM ORRA_HW_INIT( 1024.0f );                // [  8.. 11] domain square world span (m)
	uint32_t gridDim ORRA_HW_INIT( 256u );                   // [ 12.. 15] flowmap grid dimension N (N x N)

	uint32_t riverNodeCount ORRA_HW_INIT( 0u );              // [ 16.. 19] active river node count
	uint32_t lakeCount ORRA_HW_INIT( 0u );                   // [ 20.. 23] active lake basin count
	uint32_t obstacleCount ORRA_HW_INIT( 0u );               // [ 24.. 27] active flow obstacle count
	uint32_t waterfallCount ORRA_HW_INIT( 0u );              // [ 28.. 31] active waterfall spillway count

	float timeSec ORRA_HW_INIT( 0.0f );                      // [ 32.. 35] current simulation time (s)
	float tidalPhaseRad ORRA_HW_INIT( 0.0f );                // [ 36.. 39] semi-diurnal tidal phase (rad)
	float tidalAmplitudeM ORRA_HW_INIT( 1.4f );              // [ 40.. 43] tidal half-range amplitude (m)
	float swashPeriodSec ORRA_HW_INIT( 8.5f );               // [ 44.. 47] wave swash period (s)

	uint32_t flags ORRA_HW_INIT( kHydroFlagNone );           // [ 48.. 51] HydrologyUniformFlags bitmask
	float oceanMeanSeaLevelM ORRA_HW_INIT( 0.0f );           // [ 52.. 55] mean sea level Z_MSL (m)
	float swashZoneWidthM ORRA_HW_INIT( 6.0f );              // [ 56.. 59] wet-shoreline horizontal width (m)
	float swashRunupHeightM ORRA_HW_INIT( 0.65f );           // [ 60.. 63] vertical wave swash run-up (m)

	float swashRetentionMin01 ORRA_HW_INIT( 0.45f );         // [ 64.. 67] persistent swash dampness floor
	float froudeRapidsOnset ORRA_HW_INIT( 0.45f );           // [ 68.. 71] Froude onset for rapids foam
	float froudeRapidsFull ORRA_HW_INIT( 1.15f );            // [ 72.. 75] Froude full whitewater foam
	float foamDecayRate ORRA_HW_INIT( 0.35f );               // [ 76.. 79] spatial foam decay coefficient

	float obstacleWakeLengthScale ORRA_HW_INIT( 6.0f );      // [ 80.. 83] downstream wake length / R
	float obstacleWakeSpread ORRA_HW_INIT( 1.15f );          // [ 84.. 87] transverse wake spread / R
	float obstacleWakeFoamGain ORRA_HW_INIT( 0.85f );        // [ 88.. 91] wake whitewater foam gain
	float obstacleStrouhalNumber ORRA_HW_INIT( 0.20f );      // [ 92.. 95] Strouhal vortex shedding number

	float riverBankBlendM ORRA_HW_INIT( 2.5f );              // [ 96.. 99] smooth bank margin width (m)
	float oceanWaveDirX ORRA_HW_INIT( 1.0f );                // [100..103] unit wave shore propagation X
	float oceanWaveDirY ORRA_HW_INIT( 0.0f );                // [104..107] unit wave shore propagation Y
	float oceanLongshoreDriftMps ORRA_HW_INIT( 0.45f );      // [108..111] longshore coastal drift (m/s)

	float maxRiverSpeedMps ORRA_HW_INIT( 18.0f );            // [112..115] velocity safety ceiling (m/s)
	float minHydraulicDepthM ORRA_HW_INIT( 0.05f );          // [116..119] hydraulic depth floor (m)
	float capillaryWetMarginHeightM ORRA_HW_INIT( 0.35f );   // [120..123] capillary wicking height (m)
	float wetShorelineDecayExp ORRA_HW_INIT( 1.35f );        // [124..127] shoreline wetness decay exponent

	float lakeCirculationSpeedScale ORRA_HW_INIT( 0.12f );   // [128..131] lake through-flow circulation scale
	float stepDtSec ORRA_HW_INIT( 1.0f / 60.0f );            // [132..135] simulation frame step dt (s) for decay
	float reservedPad1 ORRA_HW_INIT( 0.0f );                 // [136..139] explicit 16-byte ABI padding
	float reservedPad2 ORRA_HW_INIT( 0.0f );                 // [140..143] explicit 16-byte ABI padding
};
static_assert( sizeof( HydrologyUniforms ) == 144u, "HydrologyUniforms ABI must be exactly 144 bytes" );
static_assert( alignof( HydrologyUniforms ) == 16u, "HydrologyUniforms must be 16-byte aligned" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<HydroVec2> && std::is_standard_layout_v<HydroVec2> );
static_assert( std::is_trivially_copyable_v<HydroVec3> && std::is_standard_layout_v<HydroVec3> );
static_assert( std::is_trivially_copyable_v<RiverNodeGpu> && std::is_standard_layout_v<RiverNodeGpu> );
static_assert( std::is_trivially_copyable_v<LakeBasinGpu> && std::is_standard_layout_v<LakeBasinGpu> );
static_assert( std::is_trivially_copyable_v<FlowObstacleGpu> && std::is_standard_layout_v<FlowObstacleGpu> );
static_assert( std::is_trivially_copyable_v<WaterfallSpillwayRecord> &&
			   std::is_standard_layout_v<WaterfallSpillwayRecord> );
static_assert( std::is_trivially_copyable_v<WaterFlowCellGpu> &&
			   std::is_standard_layout_v<WaterFlowCellGpu> );
static_assert( std::is_trivially_copyable_v<HydrologyUniforms> &&
			   std::is_standard_layout_v<HydrologyUniforms> );
#endif

// ============================================================================
// Portable Bit-Packing & Empty-Cell Helpers
// ============================================================================
ORRA_HW_NODISCARD inline uint32_t packWaterCellMeta( uint32_t bodyKind, uint32_t cellFlags ) ORRA_HW_NOEXCEPT {
	return ( bodyKind & 0xFFu ) | ( cellFlags & 0xFFFFFF00u );
}

ORRA_HW_NODISCARD inline uint32_t unpackWaterCellKind( uint32_t bodyKindAndFlags ) ORRA_HW_NOEXCEPT {
	return bodyKindAndFlags & 0xFFu;
}

ORRA_HW_NODISCARD inline uint32_t unpackWaterCellFlags( uint32_t bodyKindAndFlags ) ORRA_HW_NOEXCEPT {
	return bodyKindAndFlags & 0xFFFFFF00u;
}

ORRA_HW_NODISCARD inline WaterFlowCellGpu makeEmptyWaterFlowCell() ORRA_HW_NOEXCEPT {
	WaterFlowCellGpu c;
	c.waterSurfaceZ = 0.0f;
	c.waterDepthM = 0.0f;
	c.velocityXY.x = 0.0f;
	c.velocityXY.y = 0.0f;
	c.foamWhitewater01 = 0.0f;
	c.wetShoreline01 = 0.0f;
	c.turbulenceCurl = 0.0f;
	c.bodyKindAndFlags = kWaterBodyNone;
	return c;
}

// ============================================================================
// Portable Math Utilities (Identical CPU C++20 & Metal 3.1 Semantics)
// ============================================================================
namespace hw_detail {

inline float hwMin( float a, float b ) ORRA_HW_NOEXCEPT {
	return a < b ? a : b;
}

inline float hwMax( float a, float b ) ORRA_HW_NOEXCEPT {
	return a > b ? a : b;
}

inline float hwClamp( float x, float lo, float hi ) ORRA_HW_NOEXCEPT {
	return hwMin( hwMax( x, lo ), hi );
}

inline float hwSaturate( float x ) ORRA_HW_NOEXCEPT {
	return hwClamp( x, 0.0f, 1.0f );
}

inline float hwMix( float a, float b, float t ) ORRA_HW_NOEXCEPT {
	return a + ( b - a ) * t;
}

inline float hwSmoothstep( float edge0, float edge1, float x ) ORRA_HW_NOEXCEPT {
	const float denom = hwMax( edge1 - edge0, 1.0e-6f );
	const float t = hwSaturate( ( x - edge0 ) / denom );
	return t * t * ( 3.0f - 2.0f * t );
}

inline float hwAbs( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

inline float hwSqrt( float x ) ORRA_HW_NOEXCEPT {
	const float safe = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( safe );
#else
	return std::sqrt( safe );
#endif
}

inline float hwSin( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sin( x );
#else
	return std::sin( x );
#endif
}

inline float hwCos( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::cos( x );
#else
	return std::cos( x );
#endif
}

inline float hwTan( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::tan( x );
#else
	return std::tan( x );
#endif
}

inline float hwExp( float x ) ORRA_HW_NOEXCEPT {
	const float cx = hwClamp( x, -80.0f, 80.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( cx );
#else
	return std::exp( cx );
#endif
}

inline float hwLog10Pos( float x ) ORRA_HW_NOEXCEPT {
	const float safe = hwMax( x, 1.0e-20f );
#ifdef __METAL_VERSION__
	return metal::precise::log10( safe );
#else
	return std::log10( safe );
#endif
}

inline float hwPowPos( float base, float exponent ) ORRA_HW_NOEXCEPT {
	const float b = hwMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

inline float hwAtan2( float y, float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float hwCeil( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::ceil( x );
#else
	return std::ceil( x );
#endif
}

inline bool hwIsFinite( float x ) ORRA_HW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

inline float hwFiniteOr( float x, float fallback ) ORRA_HW_NOEXCEPT {
	return hwIsFinite( x ) ? x : fallback;
}

inline uint32_t hwCellIndex( uint32_t x, uint32_t y, uint32_t gridDim ) ORRA_HW_NOEXCEPT {
	return y * gridDim + x;
}

inline HydroVec2 hwCellCenterXY( uint32_t x, uint32_t y, HydrologyUniforms u ) ORRA_HW_NOEXCEPT {
	const float invDim = 1.0f / hwMax( float( u.gridDim ), 1.0f );
	const float cellSize = u.worldSpanM * invDim;
	HydroVec2 p;
	p.x = u.worldOriginXY.x + ( float( x ) + 0.5f ) * cellSize;
	p.y = u.worldOriginXY.y + ( float( y ) + 0.5f ) * cellSize;
	return p;
}

} // namespace hw_detail

// ============================================================================
// Portable Open-Channel Hydraulics, Potential Flow & Ballistic Waterfall Math
// ============================================================================

// Pure Manning open-channel velocity: v = (1 / n) * R_h^(2/3) * S^(1/2).
ORRA_HW_NODISCARD inline float computeManningVelocityMps( float widthM, float depthM, float manningN,
														  float slopeRad, float minDepthM,
														  float maxSpeedMps ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	const float w = hwMax( widthM, 0.25f );
	const float d = hwMax( depthM, hwMax( minDepthM, 0.01f ) );
	const float n = hwMax( manningN, 0.005f );
	const float area = w * d;
	const float wettedPerim = w + 2.0f * d;
	const float rh = area / hwMax( wettedPerim, 1.0e-4f );
	const float safeSlopeRad = hwClamp( slopeRad, 0.0f, 1.48f );
	const float s = hwMax( hwTan( safeSlopeRad ), 0.0f );
	const float v = ( 1.0f / n ) * hwPowPos( rh, kHwTwoThirds ) * hwSqrt( s );
	return hwClamp( hwFiniteOr( v, 0.0f ), 0.0f, hwMax( maxSpeedMps, 0.1f ) );
}

// Coupled Manning + Narrow-Rapids Continuity velocity (Q = A * v).
// - At Manning equilibrium (Q == A * v_Manning), returns v_Manning identically.
// - Through narrow gorge constrictions (W shrinks at constant Q), v_cont = Q / (W * D)
//   accelerates cleanly and raises the Froude number into automatic rapids whitewater!
// - Strictly monotone with slope S, inverse roughness 1/n, discharge Q, and constriction 1/W.
ORRA_HW_NODISCARD inline float computeChannelFlowSpeedMps( float dischargeM3S, float widthM, float depthM,
														   float manningN, float slopeRad, float minDepthM,
														   float maxSpeedMps ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	const float w = hwMax( widthM, 0.25f );
	const float d = hwMax( depthM, hwMax( minDepthM, 0.01f ) );
	const float vManning = computeManningVelocityMps( w, d, manningN, slopeRad, minDepthM, maxSpeedMps );
	if ( dischargeM3S <= 1.0e-5f ) {
		return vManning;
	}
	const float vCont = dischargeM3S / hwMax( w * d, 1.0e-4f );
	if ( vManning <= 1.0e-5f ) {
		return hwClamp( hwFiniteOr( vCont, 0.0f ), 0.0f, hwMax( maxSpeedMps, 0.1f ) );
	}
	const float vCombined = hwPowPos( vCont, 0.65f ) * hwPowPos( vManning, 0.35f );
	return hwClamp( hwFiniteOr( vCombined, 0.0f ), 0.0f, hwMax( maxSpeedMps, 0.1f ) );
}

// Open-channel Froude number: Fr = v / sqrt(g * D).
ORRA_HW_NODISCARD inline float computeFroudeNumber( float speedMps, float depthM,
													float minDepthM ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	const float d = hwMax( depthM, hwMax( minDepthM, 0.01f ) );
	const float cWave = hwSqrt( kHwGravityMps2 * d );
	return hwFiniteOr( hwMax( speedMps, 0.0f ) / hwMax( cWave, 1.0e-4f ), 0.0f );
}

// Instantaneous tidal water surface elevation: Z_tide = Z_MSL + A_tide * sin(phase).
ORRA_HW_NODISCARD inline float computeTidalElevationM( float meanSeaLevelM, float tidalAmplitudeM,
													   float tidalPhaseRad ) ORRA_HW_NOEXCEPT {
	return meanSeaLevelM + tidalAmplitudeM * hw_detail::hwSin( tidalPhaseRad );
}

// Exact ballistic free-fall sheet trajectory at elapsed time tSec in [0, freeFallTimeSec]:
//   x(t) = x_0 + d_x * v_0 * t,  y(t) = y_0 + d_y * v_0 * t,  z(t) = z_0 - 0.5 * g * t^2.
ORRA_HW_NODISCARD inline HydroVec3 evalWaterfallBallisticPoint( WaterfallSpillwayRecord rec,
																float tSec ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	const float dx = rec.plungePosM.x - rec.crestPosM.x;
	const float dy = rec.plungePosM.y - rec.crestPosM.y;
	const float hDist = hwSqrt( dx * dx + dy * dy );
	const float dirX = ( hDist > 1.0e-5f ) ? ( dx / hDist ) : 1.0f;
	const float dirY = ( hDist > 1.0e-5f ) ? ( dy / hDist ) : 0.0f;

	const float tMax = hwMax( rec.freeFallTimeSec, 0.0f );
	const float t = hwClamp( tSec, 0.0f, tMax );

	HydroVec3 p;
	p.x = rec.crestPosM.x + dirX * rec.launchSpeedMps * t;
	p.y = rec.crestPosM.y + dirY * rec.launchSpeedMps * t;
	p.z = rec.crestPosM.z - 0.5f * kHwGravityMps2 * t * t;
	return p;
}

// Exact 2D potential-flow obstacle deflection (Joukowski elliptical cylinder / exact
// circular cylinder doublet) + downstream von Karman wake deficit, vorticity curl & foam.
// Guarantees zero normal penetration (v . n_r == 0) on the obstacle perimeter!
inline void applyPotentialFlowObstacle( float wx, float wy, FlowObstacleGpu obs, HydrologyUniforms u,
										ORRA_HW_THREAD float& depthM, ORRA_HW_THREAD HydroVec2& velXY,
										ORRA_HW_THREAD float& foam01, ORRA_HW_THREAD float& curl,
										ORRA_HW_THREAD float& wet01,
										ORRA_HW_THREAD uint32_t& cellFlags ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	if ( ( obs.flags & kObstacleFlagActive ) == 0u || obs.radiusM <= 1.0e-3f || depthM <= 0.0f ) {
		return;
	}
	const float speed = hwSqrt( velXY.x * velXY.x + velXY.y * velXY.y );
	const float px = wx - obs.centerXY.x;
	const float py = wy - obs.centerXY.y;

	const float a = hwMax( obs.radiusM, 0.1f );
	const bool isEllip = ( ( obs.flags & kObstacleFlagElliptical ) != 0u ) && ( obs.minorAxisRatio < 0.995f );
	const float aspect = isEllip ? hwClamp( obs.minorAxisRatio, 0.25f, 1.0f ) : 1.0f;
	const float b = a * aspect;

	const float ex = ( speed > 1.0e-4f ) ? ( velXY.x / speed ) : 1.0f;
	const float ey = ( speed > 1.0e-4f ) ? ( velXY.y / speed ) : 0.0f;
	const float nx = -ey;
	const float ny = ex;

	// Streamwise (s) and transverse (n) coordinates relative to obstacle center.
	const float s = px * ex + py * ey;
	const float n = px * nx + py * ny;

	// Use rotation-invariant Euclidean radius for circular obstacles so r == a is exact on CPU & GPU.
	const float normEllipSq = isEllip ? ( ( s * s ) / ( a * a ) + ( n * n ) / ( b * b ) )
									  : ( ( px * px + py * py ) / ( a * a ) );
	const float normEllip = hwSqrt( normEllipSq );

	// Emergent solid interior: dry rock / bridge pier / river island footprint.
	const bool emergent = ( ( obs.flags & kObstacleFlagEmergent ) != 0u ) && ( obs.heightM >= depthM );
	if ( normEllip < 1.0f ) {
		if ( emergent ) {
			depthM = 0.0f;
			velXY.x = 0.0f;
			velXY.y = 0.0f;
			foam01 = 0.0f;
			curl = 0.0f;
			const float edgeWet = hwSmoothstep( 0.65f, 1.0f, normEllip );
			wet01 = hwMax( wet01, edgeWet );
			cellFlags &= ~kCellFlagSubmerged;
			cellFlags |= kCellFlagObstacleWake;
		} else if ( depthM > 0.0f ) {
			// Submerged boulder: partial slowing + strong standing pillow wave foam & boil.
			const float subRatio = hwSaturate( obs.heightM / hwMax( depthM, 0.05f ) );
			velXY.x *= ( 1.0f - 0.35f * subRatio );
			velXY.y *= ( 1.0f - 0.35f * subRatio );
			foam01 = hwSaturate( foam01 + 0.55f * subRatio * obs.dragCoeff * hwSmoothstep( 0.3f, 2.0f, speed ) );
			curl += 0.6f * subRatio * obs.dragCoeff * ( speed / a ) * ( n >= 0.0f ? 1.0f : -1.0f );
			cellFlags |= kCellFlagObstacleWake;
		}
		return;
	}

	if ( depthM <= 0.0f || speed <= 1.0e-4f ) {
		return;
	}

	const float wakeLen = a * hwMax( u.obstacleWakeLengthScale, 1.0f );
	const float maxReach = hwMax( 4.0f * a, wakeLen * 2.5f );
	if ( ( px * px + py * py ) > ( maxReach * maxReach ) ) {
		return;
	}

	// Submergence authority weight (1.0 for emergent pier/boulder/island; partial if submerged).
	const float deflectWeight = emergent ? 1.0f : hwSaturate( obs.heightM / hwMax( depthM, 0.05f ) );

	float uPar = speed;
	float uPerp = 0.0f;

	if ( !isEllip ) {
		// Exact circular cylinder doublet potential:
		//   u_par  = U * (1 - (R^2 / r^2) * cos(2*theta))
		//   u_perp = U * (  - (R^2 / r^2) * sin(2*theta))
		const float r2 = hwMax( s * s + n * n, a * a );
		const float invR2 = 1.0f / r2;
		const float a2OverR2 = ( a * a ) * invR2;
		const float cos2t = ( s * s - n * n ) * invR2;
		const float sin2t = ( 2.0f * s * n ) * invR2;
		uPar = speed * ( 1.0f - a2OverR2 * cos2t );
		uPerp = speed * ( -a2OverR2 * sin2t );
	} else {
		// Exact Joukowski conformal potential around streamlined ellipse (a, b):
		//   z = zeta + c^2 / zeta,  R0 = (a + b) / 2,  c^2 = (a^2 - b^2) / 4.
		const float r0 = 0.5f * ( a + b );
		const float c2 = 0.25f * hwMax( a * a - b * b, 0.0f );
		const float wr = ( s * s - n * n ) - 4.0f * c2;
		const float wi = 2.0f * s * n;
		const float wMag = hwSqrt( wr * wr + wi * wi );
		float qr = hwSqrt( hwMax( 0.5f * ( wMag + wr ), 0.0f ) );
		float qi = hwSqrt( hwMax( 0.5f * ( wMag - wr ), 0.0f ) );
		if ( wi < 0.0f ) {
			qi = -qi;
		}
		// Select the exterior sheet (|zeta| >= R0) matching (s, n) direction.
		if ( ( s * qr + n * qi ) < 0.0f ) {
			qr = -qr;
			qi = -qi;
		}
		const float zr = 0.5f * ( s + qr );
		const float zi = 0.5f * ( n + qi );
		// zeta^2 = (zr^2 - zi^2) + i (2 zr zi)
		const float z2r = zr * zr - zi * zi;
		const float z2i = 2.0f * zr * zi;
		const float z2MagSq = hwMax( z2r * z2r + z2i * z2i, 1.0e-8f );
		const float invZ2r = z2r / z2MagSq;
		const float invZ2i = -z2i / z2MagSq;

		const float r0Sq = r0 * r0;
		const float numR = 1.0f - r0Sq * invZ2r;
		const float numI = -r0Sq * invZ2i;
		const float denR = 1.0f - c2 * invZ2r;
		const float denI = -c2 * invZ2i;
		const float denMagSq = hwMax( denR * denR + denI * denI, 1.0e-8f );

		// Complex velocity conj(v) = U * (num / den) => uPar = U * Re(num/den), uPerp = -U * Im(num/den).
		const float qRe = ( numR * denR + numI * denI ) / denMagSq;
		const float qIm = ( numI * denR - numR * denI ) / denMagSq;
		uPar = speed * qRe;
		uPerp = -speed * qIm;
	}

	// Blend ambient velocity to exact potential-flow velocity (exact 1.0 within 4*a,
	// smooth far-field fade across [4*a, 8*a] to avoid abrupt jump or distant cross-obstacle tilt).
	const float rDist = hwSqrt( px * px + py * py );
	const float doubletEnv = 1.0f - hwSmoothstep( 4.0f * a, 8.0f * a, rDist );
	const float potBlend = deflectWeight * doubletEnv;
	const float potVx = uPar * ex + uPerp * nx;
	const float potVy = uPar * ey + uPerp * ny;
	velXY.x = hwMix( velXY.x, potVx, potBlend );
	velXY.y = hwMix( velXY.y, potVy, potBlend );

	// Bow-wave stagnation splash foam on upstream face & downstream von Karman wake!
	if ( ( u.flags & kHydroFlagObstacleWakeEnabled ) != 0u ) {
		const float cd = hwClamp( obs.dragCoeff, 0.0f, 2.5f );
		const float speedGate = hwSmoothstep( 0.25f, 2.2f, speed );

		// Bow stagnation wave foam (upstream s < 0 near front nose).
		if ( s < 0.0f && normEllip < 2.2f ) {
			const float frontCos = hwMax( 0.0f, -s / hwMax( rDist, 1.0e-4f ) );
			const float bowDecay = hwExp( -( normEllip - 1.0f ) / 0.35f );
			const float bowFoam = 0.45f * cd * deflectWeight * speedGate * bowDecay * frontCos *
								  u.obstacleWakeFoamGain;
			foam01 = hwSaturate( foam01 + bowFoam );
		}

		// Downstream von Karman vortex street wake (s > 0).
		if ( s > 0.0f ) {
			const float spread = hwMax( u.obstacleWakeSpread, 0.25f );
			const float sigmaW = b * spread * hwSqrt( 1.0f + 0.35f * ( s / a ) );
			const float ramp = hwSmoothstep( 0.0f, 0.6f * a, s );
			const float axialDecay = hwExp( -s / wakeLen );
			const float transGauss = hwExp( -0.5f * ( n * n ) / hwMax( sigmaW * sigmaW, 1.0e-4f ) );
			const float wakeEnv = ramp * axialDecay * transGauss * deflectWeight;

			if ( wakeEnv > 1.0e-4f ) {
				// Scalar wake velocity deficit preserves zero normal penetration at obstacle boundary!
				const float deficit =
					hwClamp( 0.50f * hwMin( cd, 1.4f ) * wakeEnv * hwExp( -s / ( 2.5f * a ) ), 0.0f, 0.72f );
				velXY.x *= ( 1.0f - deficit );
				velXY.y *= ( 1.0f - deficit );

				// Alternating von Karman shedding vorticity curl (Strouhal frequency f_s = St * U / (2 b)).
				const float st = hwMax( u.obstacleStrouhalNumber, 0.05f );
				const float fShed = st * speed / hwMax( 2.0f * b, 0.2f );
				const float kShed = kHwTwoPi * fShed / hwMax( speed, 0.25f );
				const float shedPhase = kShed * s - kHwTwoPi * fShed * u.timeSec;
				const float shearSign = hwClamp( n / hwMax( sigmaW, 0.1f * b ), -1.5f, 1.5f );
				const float wakeCurl = cd * ( speed / hwMax( b, 0.2f ) ) * wakeEnv *
									   ( 0.65f * hwSin( shedPhase ) + 0.35f * shearSign );
				curl += wakeCurl;

				// Downstream whitewater wake foam trail.
				const float wakeFoam = cd * speedGate * wakeEnv * u.obstacleWakeFoamGain;
				foam01 = hwSaturate( foam01 + wakeFoam );
				cellFlags |= kCellFlagObstacleWake;
			}
		}
	}
}

// ============================================================================
// Single-Source-of-Truth Pass 1 Evaluator (CPU Reference & Metal Kernel)
// ============================================================================
ORRA_HW_NODISCARD inline WaterFlowCellGpu evalHydrologyBakePoint(
	float wx, float wy, float terrainZ, ORRA_HW_DEV_PTR RiverNodeGpu* riverNodes,
	ORRA_HW_DEV_PTR LakeBasinGpu* lakes, ORRA_HW_DEV_PTR FlowObstacleGpu* obstacles,
	ORRA_HW_DEV_PTR WaterfallSpillwayRecord* waterfalls, HydrologyUniforms u ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	WaterFlowCellGpu cell = makeEmptyWaterFlowCell();
	if ( ( u.flags & kHydroFlagEnabled ) == 0u ) {
		return cell;
	}

	const bool hasTerrain = ( u.flags & kHydroFlagHasTerrainHeightfield ) != 0u;

	// 1. Connected river / stream / canal spline evaluation (smooth capsule blending at bends).
	float riverWeightSum = 0.0f;
	float riverSurfZSum = 0.0f;
	float riverDepthMax = 0.0f;
	float riverVelXSum = 0.0f;
	float riverVelYSum = 0.0f;
	float riverFoamMax = 0.0f;
	float riverCurlSum = 0.0f;
	float riverBankWetMax = 0.0f;
	uint32_t riverBestKind = kWaterBodyNone;
	float riverBestWeight = 0.0f;
	bool riverHasRapids = false;

	const float bankBlend = hwMax( u.riverBankBlendM, 0.25f );

	for ( uint32_t i = 0u; i < u.riverNodeCount; ++i ) {
		const RiverNodeGpu n0 = riverNodes[i];
		if ( ( n0.flags & kRiverNodeFlagActive ) == 0u ) {
			continue;
		}
		if ( n0.nextNodeIndex == kHydroInvalidIndex || n0.nextNodeIndex >= u.riverNodeCount ||
			 n0.nextNodeIndex == i ) {
			continue;
		}
		const RiverNodeGpu n1 = riverNodes[n0.nextNodeIndex];
		if ( ( n1.flags & kRiverNodeFlagActive ) == 0u ) {
			continue;
		}

		const float segDx = n1.worldPosM.x - n0.worldPosM.x;
		const float segDy = n1.worldPosM.y - n0.worldPosM.y;
		const float segLenSq = segDx * segDx + segDy * segDy;
		if ( segLenSq <= 1.0e-6f ) {
			continue;
		}
		const float segLen = hwSqrt( segLenSq );
		const float tx = segDx / segLen;
		const float ty = segDy / segLen;
		const float lx = -ty;
		const float ly = tx;

		const float relX = wx - n0.worldPosM.x;
		const float relY = wy - n0.worldPosM.y;
		const float along = relX * tx + relY * ty;
		const float tSeg = hwClamp( along / segLen, 0.0f, 1.0f );

		const float projX = n0.worldPosM.x + segDx * tSeg;
		const float projY = n0.worldPosM.y + segDy * tSeg;
		const float offX = wx - projX;
		const float offY = wy - projY;
		const float dist = hwSqrt( offX * offX + offY * offY );
		const float signedLat = offX * lx + offY * ly;

		const float width = hwMax( hwMix( n0.widthM, n1.widthM, tSeg ), 0.5f );
		const float halfW = 0.5f * width;

		// Track smooth shoreline bank wetness right at and outside channel width (dist >= halfW closes exact boundary seam).
		if ( dist >= halfW && dist <= halfW + bankBlend ) {
			const float surfZBank = hwMix( n0.worldPosM.z, n1.worldPosM.z, tSeg );
			const float dzBank = hasTerrain ? ( terrainZ - surfZBank ) : 0.0f;
			if ( !hasTerrain || dzBank <= u.capillaryWetMarginHeightM + u.swashRunupHeightM ) {
				const float bankFrac = 1.0f - ( dist - halfW ) / bankBlend;
				const float wBank = hwPowPos( hwSaturate( bankFrac ), u.wetShorelineDecayExp );
				riverBankWetMax = hwMax( riverBankWetMax, wBank );
			}
		}

		if ( dist >= halfW ) {
			continue;
		}

		const float uLat = hwSaturate( dist / hwMax( halfW, 1.0e-4f ) );
		const float surfZ = hwMix( n0.worldPosM.z, n1.worldPosM.z, tSeg );
		const float bedDepth = hwMax( hwMix( n0.bedDepthM, n1.bedDepthM, tSeg ), u.minHydraulicDepthM );
		const float discharge = hwMax( hwMix( n0.dischargeM3S, n1.dischargeM3S, tSeg ), 0.0f );
		const float manningN = hwMax( hwMix( n0.manningRoughness, n1.manningRoughness, tSeg ), 0.005f );
		const float dzSeg = hwMax( n0.worldPosM.z - n1.worldPosM.z, 0.0f );
		const float geomSlope = hwAtan2( dzSeg, segLen );
		const float slopeRad = hwMax( hwMix( n0.slopeRad, n1.slopeRad, tSeg ), geomSlope );

		// Parabolic cross-channel bathymetry & velocity profile (deepest & fastest along thalweg).
		const float profileDepth = bedDepth * hwPowPos( hwMax( 1.0f - uLat * uLat, 0.0f ), 0.75f );
		float localDepth = profileDepth;
		if ( hasTerrain ) {
			// Respect sculpted terrain above river surface so banks clip cleanly without floating.
			const float terrainDepth = surfZ - terrainZ;
			if ( terrainDepth <= 0.0f ) {
				// Bank above surface: wet capillary margin only.
				if ( ( terrainZ - surfZ ) <= u.capillaryWetMarginHeightM ) {
					const float capFrac =
						1.0f - ( terrainZ - surfZ ) / hwMax( u.capillaryWetMarginHeightM, 1.0e-4f );
					riverBankWetMax = hwMax( riverBankWetMax, hwPowPos( capFrac, u.wetShorelineDecayExp ) );
				}
				continue;
			}
			localDepth = hwMin( profileDepth, terrainDepth );
		}

		const float bulkSpeed = computeChannelFlowSpeedMps( discharge, width, bedDepth, manningN, slopeRad,
															u.minHydraulicDepthM, u.maxRiverSpeedMps );

		// Subtle bend outer-bank acceleration when next reach curves cleanly.
		float bendShift = 0.0f;
		if ( n1.nextNodeIndex < u.riverNodeCount && n1.nextNodeIndex != n0.nextNodeIndex ) {
			const RiverNodeGpu n2 = riverNodes[n1.nextNodeIndex];
			const float n2Dx = n2.worldPosM.x - n1.worldPosM.x;
			const float n2Dy = n2.worldPosM.y - n1.worldPosM.y;
			const float n2Len = hwSqrt( n2Dx * n2Dx + n2Dy * n2Dy );
			if ( n2Len > 1.0e-4f ) {
				const float crossTurn = tx * ( n2Dy / n2Len ) - ty * ( n2Dx / n2Len );
				// Outer bank is opposite to signed turn direction.
				const float signedU = hwClamp( signedLat / hwMax( halfW, 1.0e-4f ), -1.0f, 1.0f );
				bendShift = hwClamp( -crossTurn * signedU * 0.22f * tSeg, -0.20f, 0.25f );
			}
		}

		const float velFactor = hwClamp( ( 1.15f - 0.55f * uLat * uLat ) * ( 1.0f + bendShift ), 0.30f, 1.45f );
		const float localSpeed = hwMin( bulkSpeed * velFactor, u.maxRiverSpeedMps );

		// Froude number -> automatic rapids whitewater foam!
		const float fr = computeFroudeNumber( localSpeed, localDepth, u.minHydraulicDepthM );
		float rapidsFoam = hwSmoothstep( u.froudeRapidsOnset, u.froudeRapidsFull, fr );
		if ( ( n0.flags & kRiverNodeFlagWaterfallCrest ) != 0u ) {
			rapidsFoam = hwMax( rapidsFoam, 0.85f );
		}
		if ( rapidsFoam > 0.15f ) {
			riverHasRapids = true;
		}

		// Bank shear vorticity (opposite signs on left and right banks).
		const float bankCurl = -1.1f * ( signedLat / hwMax( halfW * halfW, 0.25f ) ) * bulkSpeed;

		// Smooth capsule weight for multi-segment bend intersections.
		const float wSeg = hwMax( 1.0e-4f, ( 1.0f - uLat * uLat ) );
		riverWeightSum += wSeg;
		riverSurfZSum += surfZ * wSeg;
		riverDepthMax = hwMax( riverDepthMax, localDepth );
		riverVelXSum += ( tx * localSpeed ) * wSeg;
		riverVelYSum += ( ty * localSpeed ) * wSeg;
		riverFoamMax = hwMax( riverFoamMax, rapidsFoam );
		riverCurlSum += bankCurl * wSeg;
		if ( wSeg > riverBestWeight ) {
			riverBestWeight = wSeg;
			riverBestKind = n0.bodyKind;
		}
	}

	if ( riverWeightSum > 0.0f && riverDepthMax > 0.0f ) {
		const float invW = 1.0f / riverWeightSum;
		cell.waterSurfaceZ = riverSurfZSum * invW;
		cell.waterDepthM = riverDepthMax;
		cell.velocityXY.x = riverVelXSum * invW;
		cell.velocityXY.y = riverVelYSum * invW;
		cell.foamWhitewater01 = hwSaturate( riverFoamMax );
		cell.wetShoreline01 = 1.0f;
		cell.turbulenceCurl = riverCurlSum * invW;
		uint32_t fl = kCellFlagSubmerged;
		if ( riverHasRapids ) {
			fl |= kCellFlagRapids;
		}
		cell.bodyKindAndFlags = packWaterCellMeta( riverBestKind, fl );
	} else if ( riverBankWetMax > 0.0f ) {
		cell.wetShoreline01 = hwMax( cell.wetShoreline01, riverBankWetMax );
	}

	// 2. Elevation-consistent strictly horizontal Lake & Pond Basin evaluation.
	for ( uint32_t li = 0u; li < u.lakeCount; ++li ) {
		const LakeBasinGpu lake = lakes[li];
		if ( ( lake.flags & kLakeFlagActive ) == 0u || lake.radiusXY.x <= 1.0e-3f ||
			 lake.radiusXY.y <= 1.0e-3f ) {
			continue;
		}
		const float dx = wx - lake.centerXY.x;
		const float dy = wy - lake.centerXY.y;
		const float nx = dx / lake.radiusXY.x;
		const float ny = dy / lake.radiusXY.y;
		const float rho = hwSqrt( nx * nx + ny * ny );
		const float minRadius = hwMin( lake.radiusXY.x, lake.radiusXY.y );
		const float blendFrac = hwClamp( lake.shorelineBlendM / hwMax( minRadius, 0.25f ), 0.02f, 0.50f );

		if ( rho > 1.0f + blendFrac ) {
			continue;
		}

		// Compute strictly terrain-bounded lake depth (never floats above terrain rims!).
		float lakeDepth = 0.0f;
		if ( rho < 1.0f ) {
			const float edgeTaper = 1.0f - hwSmoothstep( 1.0f - blendFrac, 1.0f, rho );
			if ( hasTerrain ) {
				const float geomDepth = lake.waterElevationM - terrainZ;
				if ( geomDepth > 0.0f ) {
					lakeDepth = geomDepth * edgeTaper;
				} else if ( ( terrainZ - lake.waterElevationM ) <= u.capillaryWetMarginHeightM ) {
					const float capFrac =
						1.0f - ( terrainZ - lake.waterElevationM ) / hwMax( u.capillaryWetMarginHeightM, 1.0e-4f );
					cell.wetShoreline01 = hwMax( cell.wetShoreline01,
												 hwPowPos( capFrac, u.wetShorelineDecayExp ) * edgeTaper );
				}
			} else {
				const float bowl = hwMax( 1.0f - rho * rho, 0.0f );
				lakeDepth = hwMax( lake.maxDepthM, 0.0f ) * bowl;
			}
		} else {
			// Just outside ellipse rim: capillary shoreline wetness if terrain near waterline.
			const float rimFrac = 1.0f - ( rho - 1.0f ) / hwMax( blendFrac, 1.0e-4f );
			const float dzRim = hasTerrain ? ( terrainZ - lake.waterElevationM ) : 0.0f;
			if ( !hasTerrain || ( dzRim >= -0.05f && dzRim <= u.capillaryWetMarginHeightM ) ) {
				cell.wetShoreline01 =
					hwMax( cell.wetShoreline01, hwPowPos( hwSaturate( rimFrac ), u.wetShorelineDecayExp ) );
			}
		}

		if ( lakeDepth > 1.0e-5f ) {
			// Lake governs whenever cell was dry or lake water surface is higher/deeper than river mouth.
			if ( cell.waterDepthM <= 0.0f || lake.waterElevationM >= cell.waterSurfaceZ - 0.05f ) {
				cell.waterSurfaceZ = lake.waterElevationM;
				cell.waterDepthM = hwMax( cell.waterDepthM, lakeDepth );
				// Gentle through-flow circulation proportional to net inflow/outflow and configured speed scale.
				const float netQ = 0.5f * ( lake.inflowM3S + lake.outflowM3S );
				if ( netQ > 1.0e-4f && cell.velocityXY.x == 0.0f && cell.velocityXY.y == 0.0f ) {
					const float rawSpeed =
						netQ / hwMax( 2.0f * minRadius * hwMax( lake.maxDepthM, 0.5f ), 1.0f );
					const float circScale = hwMax( u.lakeCirculationSpeedScale, 0.0f );
					const float circMax = hwMin( 0.35f * hwMax( circScale, 1.0f ), u.maxRiverSpeedMps );
					const float circSpeed = hwMin( rawSpeed * circScale, circMax );
					cell.velocityXY.x = circSpeed * ( 1.0f - rho * rho );
					cell.velocityXY.y = 0.0f;
				}
				cell.wetShoreline01 = 1.0f;
				const uint32_t lakeKind = ( lake.bodyKind == kWaterPond ) ? kWaterPond : kWaterLake;
				cell.bodyKindAndFlags = packWaterCellMeta( lakeKind, kCellFlagSubmerged | kCellFlagLakeBasin );
			}
		}
	}

	// 3. Potential-flow obstacle deflection (boulders, bridge piers, river islands) + wake.
	//    Evaluate the nearest obstacle LAST so exact zero normal penetration (v . n == 0)
	//    always holds on every obstacle perimeter even with multiple nearby obstacles!
	if ( u.obstacleCount > 0u ) {
		uint32_t kind = unpackWaterCellKind( cell.bodyKindAndFlags );
		uint32_t fl = unpackWaterCellFlags( cell.bodyKindAndFlags );
		uint32_t nearestIdx = kHydroInvalidIndex;
		float bestNormDistSq = 1.0e30f;
		for ( uint32_t oi = 0u; oi < u.obstacleCount; ++oi ) {
			const FlowObstacleGpu obs = obstacles[oi];
			if ( ( obs.flags & kObstacleFlagActive ) == 0u || obs.radiusM <= 1.0e-3f ) {
				continue;
			}
			const float opx = wx - obs.centerXY.x;
			const float opy = wy - obs.centerXY.y;
			const float oa = hwMax( obs.radiusM, 0.1f );
			const float ndSq = ( opx * opx + opy * opy ) / ( oa * oa );
			if ( ndSq < bestNormDistSq ) {
				bestNormDistSq = ndSq;
				nearestIdx = oi;
			}
		}
		if ( nearestIdx != kHydroInvalidIndex ) {
			for ( uint32_t oi = 0u; oi < u.obstacleCount; ++oi ) {
				if ( oi == nearestIdx ) {
					continue;
				}
				applyPotentialFlowObstacle( wx, wy, obstacles[oi], u, cell.waterDepthM, cell.velocityXY,
											cell.foamWhitewater01, cell.turbulenceCurl, cell.wetShoreline01, fl );
			}
			applyPotentialFlowObstacle( wx, wy, obstacles[nearestIdx], u, cell.waterDepthM, cell.velocityXY,
										cell.foamWhitewater01, cell.turbulenceCurl, cell.wetShoreline01, fl );
		}
		if ( cell.waterDepthM <= 0.0f && ( fl & kCellFlagSubmerged ) == 0u ) {
			kind = kWaterBodyNone;
		}
		cell.bodyKindAndFlags = packWaterCellMeta( kind, fl );
	}

	// 4. Waterfall plunge-pool radial impact foam, turbulence & splash wetness.
	for ( uint32_t wi = 0u; wi < u.waterfallCount; ++wi ) {
		const WaterfallSpillwayRecord wf = waterfalls[wi];
		if ( wf.wetSplashRadiusM <= 1.0e-3f || wf.dropHeightM <= 1.0e-3f ) {
			continue;
		}
		const float dx = wx - wf.plungePosM.x;
		const float dy = wy - wf.plungePosM.y;
		const float dist = hwSqrt( dx * dx + dy * dy );
		if ( dist > wf.wetSplashRadiusM ) {
			continue;
		}

		const float splashFrac = 1.0f - dist / hwMax( wf.wetSplashRadiusM, 1.0e-4f );
		const float mistRad = hwMax( wf.mistRadiusM, 0.25f );
		const float foamEnv = hwExp( -( dist * dist ) / ( 0.65f * mistRad * mistRad ) );
		const float plungeFoam = hwSaturate( wf.foamIntensity01 * foamEnv );
		const float splashWet = hwSaturate( hwPowPos( splashFrac, 0.75f ) * hwMax( wf.foamIntensity01, 0.5f ) );

		cell.foamWhitewater01 = hwSaturate( hwMax( cell.foamWhitewater01, plungeFoam ) );
		cell.wetShoreline01 = hwMax( cell.wetShoreline01, splashWet );

		// Radial outward plunge-pool boil surge inside active pool.
		if ( cell.waterDepthM > 0.0f && dist > 1.0e-3f && dist < mistRad ) {
			const float surgeSpeed = hwMin( 0.28f * hwSqrt( 2.0f * kHwGravityMps2 * wf.dropHeightM ) * foamEnv,
											u.maxRiverSpeedMps * 0.5f );
			cell.velocityXY.x += ( dx / dist ) * surgeSpeed;
			cell.velocityXY.y += ( dy / dist ) * surgeSpeed;
			cell.turbulenceCurl +=
				2.5f * wf.foamIntensity01 * foamEnv * hwSin( 1.5f * dist - 3.0f * u.timeSec );
		}

		const uint32_t kind = unpackWaterCellKind( cell.bodyKindAndFlags );
		const uint32_t fl = unpackWaterCellFlags( cell.bodyKindAndFlags ) | kCellFlagWaterfallPlunge;
		cell.bodyKindAndFlags = packWaterCellMeta( kind, fl );
	}

	// Guarantee finite outputs with bounded speed.
	const float finalSpd = hwSqrt( cell.velocityXY.x * cell.velocityXY.x + cell.velocityXY.y * cell.velocityXY.y );
	if ( finalSpd > u.maxRiverSpeedMps && finalSpd > 1.0e-5f ) {
		const float sCap = u.maxRiverSpeedMps / finalSpd;
		cell.velocityXY.x *= sCap;
		cell.velocityXY.y *= sCap;
	}
	cell.waterSurfaceZ = hwFiniteOr( cell.waterSurfaceZ, 0.0f );
	cell.waterDepthM = hwMax( hwFiniteOr( cell.waterDepthM, 0.0f ), 0.0f );
	cell.velocityXY.x = hwFiniteOr( cell.velocityXY.x, 0.0f );
	cell.velocityXY.y = hwFiniteOr( cell.velocityXY.y, 0.0f );
	cell.foamWhitewater01 = hwSaturate( hwFiniteOr( cell.foamWhitewater01, 0.0f ) );
	cell.wetShoreline01 = hwSaturate( hwFiniteOr( cell.wetShoreline01, 0.0f ) );
	cell.turbulenceCurl = hwFiniteOr( cell.turbulenceCurl, 0.0f );
	return cell;
}

ORRA_HW_NODISCARD inline WaterFlowCellGpu evalHydrologyBakeCell(
	uint32_t x, uint32_t y, ORRA_HW_DEV_PTR float* terrainHeights,
	ORRA_HW_DEV_PTR RiverNodeGpu* riverNodes, ORRA_HW_DEV_PTR LakeBasinGpu* lakes,
	ORRA_HW_DEV_PTR FlowObstacleGpu* obstacles, ORRA_HW_DEV_PTR WaterfallSpillwayRecord* waterfalls,
	HydrologyUniforms u ) ORRA_HW_NOEXCEPT {
	const HydroVec2 p = hw_detail::hwCellCenterXY( x, y, u );
	const uint32_t idx = hw_detail::hwCellIndex( x, y, u.gridDim );
	const float terrainZ =
		( ( u.flags & kHydroFlagHasTerrainHeightfield ) != 0u ) ? terrainHeights[idx] : 0.0f;
	return evalHydrologyBakePoint( p.x, p.y, terrainZ, riverNodes, lakes, obstacles, waterfalls, u );
}

// ============================================================================
// Single-Source-of-Truth Pass 2 Evaluator (Tide, Swash & Wet-Shoreline Margin)
// ============================================================================
ORRA_HW_NODISCARD inline WaterFlowCellGpu evalHydrologyTideSwashCell(
	uint32_t x, uint32_t y, ORRA_HW_DEV_PTR WaterFlowCellGpu* inCells,
	ORRA_HW_DEV_PTR float* terrainHeights, ORRA_HW_DEV_PTR WaterfallSpillwayRecord* waterfalls,
	HydrologyUniforms u ) ORRA_HW_NOEXCEPT {
	using namespace hw_detail;
	const uint32_t idx = hwCellIndex( x, y, u.gridDim );
	WaterFlowCellGpu cell = inCells[idx];
	if ( ( u.flags & kHydroFlagEnabled ) == 0u ) {
		return makeEmptyWaterFlowCell();
	}

	const HydroVec2 p = hwCellCenterXY( x, y, u );
	const bool hasTerrain = ( u.flags & kHydroFlagHasTerrainHeightfield ) != 0u;
	const float terrainZ = hasTerrain ? terrainHeights[idx] : 0.0f;
	const float cellSizeM = u.worldSpanM / hwMax( float( u.gridDim ), 1.0f );

	uint32_t kind = unpackWaterCellKind( cell.bodyKindAndFlags );
	uint32_t fl = unpackWaterCellFlags( cell.bodyKindAndFlags );

	// 1. Dynamic Intertidal Ocean Coastline & Wave Run-Up Swash Margin.
	if ( ( u.flags & kHydroFlagOceanCoastEnabled ) != 0u && hasTerrain ) {
		const float tideZ = computeTidalElevationM( u.oceanMeanSeaLevelM, u.tidalAmplitudeM, u.tidalPhaseRad );
		const float swashPeriod = hwMax( u.swashPeriodSec, 0.5f );
		const float swashWaveNum = kHwTwoPi / hwMax( 4.0f * u.swashZoneWidthM, 1.0f );
		const float phase =
			( kHwTwoPi * u.timeSec / swashPeriod ) + swashWaveNum * ( p.x * u.oceanWaveDirX + p.y * u.oceanWaveDirY );
		const float swashWave01 = 0.5f + 0.5f * hwSin( phase );
		const float swashRunupMax = hwMax( u.swashRunupHeightM, 0.0f );
		const float swashInstantZ = tideZ + swashRunupMax * swashWave01;
		const float swashBandHeight = swashRunupMax + hwMax( u.capillaryWetMarginHeightM, 0.02f );

		if ( terrainZ < tideZ ) {
			// Submerged coastal ocean water (governs if no higher-elevation inland river/lake covers cell).
			if ( cell.waterDepthM <= 0.0f || tideZ > cell.waterSurfaceZ ) {
				const float oceanDepth = tideZ - terrainZ;
				cell.waterSurfaceZ = tideZ;
				cell.waterDepthM = oceanDepth;

				// Shallow surf-zone wave orbital + longshore drift velocity.
				const float shoreProximity = hwExp( -oceanDepth / hwMax( swashRunupMax + 0.75f, 0.5f ) );
				const float orbitalSpeed = ( 2.0f * swashWave01 - 1.0f ) * 0.65f * shoreProximity;
				const float longX = -u.oceanWaveDirY;
				const float longY = u.oceanWaveDirX;
				cell.velocityXY.x = u.oceanWaveDirX * orbitalSpeed + longX * u.oceanLongshoreDriftMps;
				cell.velocityXY.y = u.oceanWaveDirY * orbitalSpeed + longY * u.oceanLongshoreDriftMps;

				// Surf-line breaking whitewater foam near shallow beach transition.
				const float surfFoam = shoreProximity * ( 0.35f + 0.65f * swashWave01 ) *
									   hwSmoothstep( 0.0f, 0.35f, oceanDepth );
				cell.foamWhitewater01 = hwSaturate( hwMax( cell.foamWhitewater01, surfFoam ) );
				cell.wetShoreline01 = 1.0f;
				kind = kWaterOceanCoast;
				fl |= ( kCellFlagSubmerged | kCellFlagOceanTidal );
			}
		} else if ( cell.waterDepthM <= 0.0f && ( u.flags & kHydroFlagIntertidalSwashEnabled ) != 0u ) {
			// Above instantaneous tidal waterline: dynamic swash wash-up & persistent wet-sand band!
			const float elevAboveTide = terrainZ - tideZ;
			if ( elevAboveTide <= swashBandHeight ) {
				const float bandFrac = hwSaturate( 1.0f - elevAboveTide / hwMax( swashBandHeight, 1.0e-4f ) );
				const float decayWet = hwPowPos( bandFrac, u.wetShorelineDecayExp );
				// Swash zone retains persistent dampness above waterline even as wave recedes!
				const float retentionWet =
					( elevAboveTide <= swashRunupMax )
						? hwMax( decayWet, u.swashRetentionMin01 * hwPowPos( bandFrac, 0.35f ) )
						: decayWet;
				float swashWet = retentionWet;
				if ( terrainZ <= swashInstantZ ) {
					swashWet = 1.0f;
					cell.foamWhitewater01 = hwSaturate( hwMax( cell.foamWhitewater01, 0.45f * swashWave01 ) );
				}
				cell.wetShoreline01 = hwMax( cell.wetShoreline01, hwSaturate( swashWet ) );
				fl |= ( kCellFlagIntertidalSwash | kCellFlagOceanTidal );
			}
		}
	}

	// 2. Horizontal shoreline wet-margin stencil around ALL submerged water bodies
	//    (rivers, streams, lakes, ponds, canals, and ocean coast).
	if ( cell.waterDepthM <= 0.0f && u.swashZoneWidthM > 1.0e-3f &&
		 ( u.flags & kHydroFlagIntertidalSwashEnabled ) != 0u ) {
		const uint32_t rawRadius = uint32_t( hwCeil( u.swashZoneWidthM / hwMax( cellSizeM, 1.0e-3f ) ) );
		const int32_t radCells =
			int32_t( rawRadius > kHydroShoreStencilRadiusCells ? kHydroShoreStencilRadiusCells : rawRadius );
		const int32_t ix = int32_t( x );
		const int32_t iy = int32_t( y );
		const int32_t dimI = int32_t( u.gridDim );

		float bestShoreDistM = 1.0e9f;
		float bestNbrSurfZ = terrainZ;
		bool foundSubmerged = false;

		for ( int32_t dy = -radCells; dy <= radCells; ++dy ) {
			const int32_t ny = iy + dy;
			if ( ny < 0 || ny >= dimI ) {
				continue;
			}
			for ( int32_t dx = -radCells; dx <= radCells; ++dx ) {
				if ( dx == 0 && dy == 0 ) {
					continue;
				}
				const int32_t nx = ix + dx;
				if ( nx < 0 || nx >= dimI ) {
					continue;
				}
				const WaterFlowCellGpu nbr = inCells[hwCellIndex( uint32_t( nx ), uint32_t( ny ), u.gridDim )];
				if ( nbr.waterDepthM <= 1.0e-4f ) {
					continue;
				}
				// Smooth sub-cell shoreline crossing interpolation eliminates stair-stepped grid rings along
				// diagonal banks and beaches by solving the linear zero-crossing between dry terrain & wet depth.
				const float dCenterM = hwSqrt( float( dx * dx + dy * dy ) ) * cellSizeM;
				float dM = hwMax( dCenterM - 0.5f * cellSizeM, 0.0f );
				if ( hasTerrain ) {
					const float dryAboveM = hwMax( terrainZ - nbr.waterSurfaceZ, 0.0f );
					const float wetDepthM = hwMax( nbr.waterDepthM, 1.0e-4f );
					const float fracToShore = hwClamp( dryAboveM / hwMax( dryAboveM + wetDepthM, 1.0e-4f ),
													   0.0f, 1.0f );
					dM = dCenterM * fracToShore;
				}
				if ( dM < bestShoreDistM ) {
					bestShoreDistM = dM;
					bestNbrSurfZ = nbr.waterSurfaceZ;
					foundSubmerged = true;
				}
			}
		}

		if ( foundSubmerged && bestShoreDistM <= u.swashZoneWidthM ) {
			const float dzShore = hasTerrain ? hwMax( terrainZ - bestNbrSurfZ, 0.0f ) : 0.0f;
			const float maxShoreHeight = hwMax( u.capillaryWetMarginHeightM + u.swashRunupHeightM, 0.05f );
			if ( !hasTerrain || dzShore <= maxShoreHeight ) {
				const float distFrac = hwSaturate( 1.0f - bestShoreDistM / hwMax( u.swashZoneWidthM, 1.0e-4f ) );
				const float heightFrac = hasTerrain ? hwSaturate( 1.0f - dzShore / maxShoreHeight ) : 1.0f;
				const float marginWet = hwPowPos( distFrac * heightFrac, u.wetShorelineDecayExp );
				if ( marginWet > 1.0e-3f ) {
					cell.wetShoreline01 = hwMax( cell.wetShoreline01, marginWet );
					fl |= kCellFlagIntertidalSwash;
				}
			}
		}
	}

	// 3. Re-assert waterfall plunge-pool mist/splash wetness margin on surrounding dry banks.
	for ( uint32_t wi = 0u; wi < u.waterfallCount; ++wi ) {
		const WaterfallSpillwayRecord wf = waterfalls[wi];
		if ( wf.wetSplashRadiusM <= 1.0e-3f ) {
			continue;
		}
		const float dx = p.x - wf.plungePosM.x;
		const float dy = p.y - wf.plungePosM.y;
		const float dist = hwSqrt( dx * dx + dy * dy );
		if ( dist <= wf.wetSplashRadiusM ) {
			const float splashFrac = hwSaturate( 1.0f - dist / hwMax( wf.wetSplashRadiusM, 1.0e-4f ) );
			const float splashWet = hwSaturate( hwPowPos( splashFrac, 0.75f ) * hwMax( wf.foamIntensity01, 0.5f ) );
			cell.wetShoreline01 = hwMax( cell.wetShoreline01, splashWet );
			fl |= kCellFlagWaterfallPlunge;
		}
	}

	// 4. Frame-rate-independent exponential foam decay on dry/non-submerged residual foam & finiteness guard.
	if ( cell.waterDepthM <= 0.0f && cell.foamWhitewater01 > 0.0f ) {
		const float dt = ( u.stepDtSec > 0.0f ) ? u.stepDtSec : ( 1.0f / 60.0f );
		const float decay = hwExp( -hwMax( u.foamDecayRate, 0.0f ) * dt );
		cell.foamWhitewater01 = hwSaturate( cell.foamWhitewater01 * decay );
	}

	cell.waterSurfaceZ = hwFiniteOr( cell.waterSurfaceZ, 0.0f );
	cell.waterDepthM = hwMax( hwFiniteOr( cell.waterDepthM, 0.0f ), 0.0f );
	cell.velocityXY.x = hwFiniteOr( cell.velocityXY.x, 0.0f );
	cell.velocityXY.y = hwFiniteOr( cell.velocityXY.y, 0.0f );
	cell.foamWhitewater01 = hwSaturate( hwFiniteOr( cell.foamWhitewater01, 0.0f ) );
	cell.wetShoreline01 = hwSaturate( hwFiniteOr( cell.wetShoreline01, 0.0f ) );
	cell.turbulenceCurl = hwFiniteOr( cell.turbulenceCurl, 0.0f );
	cell.bodyKindAndFlags = packWaterCellMeta( kind, fl );
	return cell;
}

} // namespace openworld
} // namespace world
} // namespace engine

#undef ORRA_HW_CONST
#undef ORRA_HW_INIT
#undef ORRA_HW_THREAD
#undef ORRA_HW_DEV_PTR
#undef ORRA_HW_NOEXCEPT
#undef ORRA_HW_NODISCARD

#endif // ORRA_ENGINE_WORLD_OPENWORLD_HYDROLOGICAL_WATER_BODIES_ENGINE_H_INCLUDED
