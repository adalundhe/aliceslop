#pragma once
#ifndef ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_H_INCLUDED
#define ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_H_INCLUDED

// ============================================================================
// OrraMetal Cutting-Edge Pillar 2 — Interactive GPU Foliage & Vegetation Engine
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Single-Source-of-Truth Math
//
// Core Subsystems:
//  1. 4-Level Hierarchical Pivot-Painter Bending:
//     Cascades damped harmonic oscillator rotations from trunk (level 0) ->
//     primary boughs (level 1) -> twigs (level 2) -> high-frequency leaf
//     flutter (level 3), plus static Euler-Bernoulli snow-load gravity droop
//     (theta_droop = clamp(load * leverArm / EI)) and Rankine tornado vortex
//     radial/tangential pull.
//  2. Trample, Elastic Spring-Back & Blast Flattening Field:
//     Stamps character feet, vehicle wheels, and blast shockwaves into a
//     double-buffered 2D grid with outward radial + velocity-aligned bend,
//     damped elastic spring-back (k_spring, c_damp), snow compaction, and
//     permanent heavy crush floor.
//  3. Wind-Advected Rothermel-Inspired Dry-Foliage Fire Propagation:
//     Rothermel (1972) cubic moisture damping eta_M(m / m_x), wind-directional
//     heat advection (downwind >> crosswind > upwind), fuel depletion,
//     permanent scorching, snow melt, and rain/moisture quenching.
//  4. Octahedral Impostor Hemisphere Mapping (dir <-> octUV) + Smooth LOD:
//     Exact, branchless upper-hemisphere octahedral projection (Cigolle 2014)
//     with smoothstep mesh -> crossfade -> octahedral impostor -> cull LOD.
//  5. Botanical Backlit Subsurface Translucency:
//     Beer-Lambert chlorophyll spectral transmission exp(-sigma_rgb * t_eff)
//     coupled with view-light forward scattering lobe peaking when sun is
//     behind the leaf, wet cuticle specular boost, and char darkening.
//
// Coordinate & Unit Conventions (OrraMetal Z-up, SI):
//  - Right-handed Z-up (+Z up in metres), XY ground plane, mass in kg,
//    flexural rigidity EI in N*m^2, time in s, angles in rad, temp in K.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_FV_CONST static constant constexpr
#define ORRA_FV_INIT( x )
#define ORRA_FV_THREAD thread
#define ORRA_FV_DEV_PTR const device
#define ORRA_FV_CONST_REF( T ) constant T&
#define ORRA_FV_NOEXCEPT
#define ORRA_FV_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#define ORRA_FV_CONST inline constexpr
#define ORRA_FV_INIT( x ) = x
#define ORRA_FV_THREAD
#define ORRA_FV_DEV_PTR const
#define ORRA_FV_CONST_REF( T ) const T&
#define ORRA_FV_NOEXCEPT noexcept
#define ORRA_FV_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace foliage {

// ============================================================================
// Immutable Mathematical & Physical Constants (CODATA / SI)
// ============================================================================
ORRA_FV_CONST uint32_t kFoliageInvalidParentIndex = 0xFFFFFFFFu;
ORRA_FV_CONST uint32_t kFoliageMaxHierarchyDepth = 4u;

ORRA_FV_CONST float kFoliagePi = 3.14159265358979323846f;
ORRA_FV_CONST float kFoliageTwoPi = 6.28318530717958647692f;
ORRA_FV_CONST float kFoliageGravityMps2 = 9.80665f;
ORRA_FV_CONST float kFoliageZeroCelsiusKelvin = 273.15f;
ORRA_FV_CONST float kFoliageAmbientTempKelvin = 293.15f;
ORRA_FV_CONST float kFoliageEpsilon = 1.0e-6f;
ORRA_FV_CONST float kFoliageMaxSubstepSec = 0.05f;

// ============================================================================
// Enums & Bitmasks
// ============================================================================
enum PivotHierarchyLevel : uint32_t {
	kPivotLevelTrunk = 0u,
	kPivotLevelPrimaryBough = 1u,
	kPivotLevelTwig = 2u,
	kPivotLevelLeafCard = 3u,
};

enum FoliageLodStage : uint32_t {
	kFoliageLodMesh = 0u,
	kFoliageLodCrossfade = 1u,
	kFoliageLodImpostor = 2u,
	kFoliageLodCulled = 3u,
};

enum FoliageInstanceFlags : uint32_t {
	kFoliageInstanceFlagNone = 0u,
	kFoliageInstanceFlagActive = 1u << 0u,
	kFoliageInstanceFlagColliderEnabled = 1u << 1u,
	kFoliageInstanceFlagIgnited = 1u << 2u,
	kFoliageInstanceFlagSnowCovered = 1u << 3u,
	kFoliageInstanceFlagEvergreen = 1u << 4u,
};

// 16-bit flag mask packed into the upper 16 bits of TrampleStamperGpu::crushAndFlagsPack.
enum TrampleStamperFlags : uint32_t {
	kStamperFlagNone = 0u,
	kStamperFlagActive = 1u << 0u,
	kStamperFlagFootstep = 1u << 1u,
	kStamperFlagVehicleWheel = 1u << 2u,
	kStamperFlagBlastWave = 1u << 3u,
	kStamperFlagHeatSource = 1u << 4u,
	kStamperFlagPermanentCrush = 1u << 5u,
	kStamperFlagSnowPlow = 1u << 6u,
};

enum FoliageFireCellFlags : uint32_t {
	kFireCellFlagNone = 0u,
	kFireCellFlagActive = 1u << 0u,
	kFireCellFlagIgnited = 1u << 1u,
	kFireCellFlagCharred = 1u << 2u,
	kFireCellFlagWetResistant = 1u << 3u,
};

enum FoliageUniformFlags : uint32_t {
	kFoliageUniformFlagNone = 0u,
	kFoliageUniformFlagEnabled = 1u << 0u,
	kFoliageUniformFlagEnableWind = 1u << 1u,
	kFoliageUniformFlagEnableSnowDroop = 1u << 2u,
	kFoliageUniformFlagEnableTrample = 1u << 3u,
	kFoliageUniformFlagEnableFire = 1u << 4u,
	kFoliageUniformFlagEnableVortex = 1u << 5u,
	kFoliageUniformFlagEnableSss = 1u << 6u,
	kFoliageUniformFlagAll = kFoliageUniformFlagEnabled | kFoliageUniformFlagEnableWind |
							 kFoliageUniformFlagEnableSnowDroop | kFoliageUniformFlagEnableTrample |
							 kFoliageUniformFlagEnableFire | kFoliageUniformFlagEnableVortex |
							 kFoliageUniformFlagEnableSss,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact ABI Sizes)
// ============================================================================

// Hierarchical Pivot-Painter branch/leaf node (48 bytes exact).
struct PivotHierarchyNodeGpu {
	float pivotX ORRA_FV_INIT( 0.0f );
	float pivotY ORRA_FV_INIT( 0.0f );
	float pivotZ ORRA_FV_INIT( 0.0f );
	float extentM ORRA_FV_INIT( 1.0f );

	float axisX ORRA_FV_INIT( 0.0f );
	float axisY ORRA_FV_INIT( 0.0f );
	float axisZ ORRA_FV_INIT( 1.0f );
	float bendStiffnessEI ORRA_FV_INIT( 1000.0f );

	uint32_t hierarchyLevel ORRA_FV_INIT( kPivotLevelTrunk );
	uint32_t parentIndex ORRA_FV_INIT( kFoliageInvalidParentIndex );
	float massKg ORRA_FV_INIT( 10.0f );
	float phaseSeed ORRA_FV_INIT( 0.0f );
};
static_assert( sizeof( PivotHierarchyNodeGpu ) == 48u,
			   "PivotHierarchyNodeGpu ABI must be exactly 48 bytes" );

// Per-instance tree / shrub / clump GPU state (64 bytes exact).
struct FoliageInstanceGpu {
	float worldX ORRA_FV_INIT( 0.0f );
	float worldY ORRA_FV_INIT( 0.0f );
	float worldZ ORRA_FV_INIT( 0.0f );
	float scale ORRA_FV_INIT( 1.0f );

	float yawRad ORRA_FV_INIT( 0.0f );
	uint32_t speciesId ORRA_FV_INIT( 0u );
	float lodBlend01 ORRA_FV_INIT( 0.0f );
	float snowLoadKgM2 ORRA_FV_INIT( 0.0f );

	float moisture01 ORRA_FV_INIT( 0.35f );
	float burnState01 ORRA_FV_INIT( 0.0f );
	float fuelRemaining01 ORRA_FV_INIT( 1.0f );
	uint32_t flags ORRA_FV_INIT( kFoliageInstanceFlagActive );

	float canopyRadiusM ORRA_FV_INIT( 2.0f );
	float leafThicknessMm ORRA_FV_INIT( 0.35f );
	float windPhaseSeed ORRA_FV_INIT( 0.0f );
	uint32_t pivotRootIndex ORRA_FV_INIT( 0u );
};
static_assert( sizeof( FoliageInstanceGpu ) == 64u, "FoliageInstanceGpu ABI must be exactly 64 bytes" );

// Per-cell interactive grass/underbrush trample & thermal state (32 bytes exact).
struct TrampleCellGpu {
	float bendDirX ORRA_FV_INIT( 0.0f );
	float bendDirY ORRA_FV_INIT( 0.0f );
	float bendMagnitude01 ORRA_FV_INIT( 0.0f );
	float crushPermanent01 ORRA_FV_INIT( 0.0f );

	float springVelocity ORRA_FV_INIT( 0.0f );
	float scorchChar01 ORRA_FV_INIT( 0.0f );
	float temperatureK ORRA_FV_INIT( kFoliageAmbientTempKelvin );
	float snowDepthM ORRA_FV_INIT( 0.0f );
};
static_assert( sizeof( TrampleCellGpu ) == 32u, "TrampleCellGpu ABI must be exactly 32 bytes" );

// Interactive trample / blast / thermal stamper (32 bytes exact).
//   velXYPack         : 2 x IEEE FP16 (velX, velY) in m/s
//   crushAndFlagsPack : [0..15] unorm16 crushStrength in [0, 1], [16..31] TrampleStamperFlags
struct TrampleStamperGpu {
	float worldX ORRA_FV_INIT( 0.0f );
	float worldY ORRA_FV_INIT( 0.0f );
	float worldZ ORRA_FV_INIT( 0.0f );
	float radiusM ORRA_FV_INIT( 0.5f );

	uint32_t velXYPack ORRA_FV_INIT( 0u );
	uint32_t crushAndFlagsPack ORRA_FV_INIT( 0u );
	float blastImpulse ORRA_FV_INIT( 0.0f );
	float heatK ORRA_FV_INIT( kFoliageAmbientTempKelvin );
};
static_assert( sizeof( TrampleStamperGpu ) == 32u, "TrampleStamperGpu ABI must be exactly 32 bytes" );

// Botanical backlit SSS, wetness, char, and LOD blend output sample (32 bytes exact).
struct BotanicalShadingSample {
	float directIrradiance ORRA_FV_INIT( 0.0f );
	float backlitSssR ORRA_FV_INIT( 0.0f );
	float backlitSssG ORRA_FV_INIT( 0.0f );
	float backlitSssB ORRA_FV_INIT( 0.0f );

	float wetnessSpecularBoost ORRA_FV_INIT( 0.0f );
	float charDarkening ORRA_FV_INIT( 0.0f );
	float impostorBlendWeight ORRA_FV_INIT( 0.0f );
	float visibility01 ORRA_FV_INIT( 1.0f );
};
static_assert( sizeof( BotanicalShadingSample ) == 32u,
			   "BotanicalShadingSample ABI must be exactly 32 bytes" );

// Per-dispatch foliage simulation uniforms (160 bytes exact).
struct FoliageUniforms {
	float dt ORRA_FV_INIT( 0.0f );
	float timeSec ORRA_FV_INIT( 0.0f );
	float windX ORRA_FV_INIT( 0.0f );
	float windY ORRA_FV_INIT( 0.0f );

	float windZ ORRA_FV_INIT( 0.0f );
	float gustFrequencyHz ORRA_FV_INIT( 0.65f );
	float gustStrength ORRA_FV_INIT( 0.45f );
	float vortexCenterX ORRA_FV_INIT( 0.0f );

	float vortexCenterY ORRA_FV_INIT( 0.0f );
	float vortexCenterZ ORRA_FV_INIT( 0.0f );
	float vortexStrength ORRA_FV_INIT( 0.0f );
	float vortexRadiusM ORRA_FV_INIT( 12.0f );

	float gridOriginX ORRA_FV_INIT( -32.0f );
	float gridOriginY ORRA_FV_INIT( -32.0f );
	float gridSpanM ORRA_FV_INIT( 64.0f );
	uint32_t gridDim ORRA_FV_INIT( 128u );

	uint32_t instanceCount ORRA_FV_INIT( 0u );
	uint32_t stamperCount ORRA_FV_INIT( 0u );
	uint32_t pivotNodeCount ORRA_FV_INIT( 0u );
	uint32_t vertexCount ORRA_FV_INIT( 0u );

	float sunDirX ORRA_FV_INIT( 0.0f );
	float sunDirY ORRA_FV_INIT( 0.70710678f );
	float sunDirZ ORRA_FV_INIT( 0.70710678f );
	float sunIntensity ORRA_FV_INIT( 1.0f );

	float cameraPosX ORRA_FV_INIT( 0.0f );
	float cameraPosY ORRA_FV_INIT( -10.0f );
	float cameraPosZ ORRA_FV_INIT( 2.0f );
	float ambientTempK ORRA_FV_INIT( kFoliageAmbientTempKelvin );

	float ambientMoisture01 ORRA_FV_INIT( 0.35f );
	float rainRateMmHr ORRA_FV_INIT( 0.0f );
	float snowGravityMps2 ORRA_FV_INIT( kFoliageGravityMps2 );
	uint32_t windOctaves ORRA_FV_INIT( 4u );

	float lodImpostorStartM ORRA_FV_INIT( 45.0f );
	float lodImpostorFullM ORRA_FV_INIT( 75.0f );
	float lodCullDistanceM ORRA_FV_INIT( 220.0f );
	float trampleSpringK ORRA_FV_INIT( 6.0f );

	float trampleSpringDamp ORRA_FV_INIT( 4.2f );
	float fireIgnitionTempK ORRA_FV_INIT( 570.0f );
	float fireSpreadRateMps ORRA_FV_INIT( 1.8f );
	uint32_t flags ORRA_FV_INIT( kFoliageUniformFlagAll );
};
static_assert( sizeof( FoliageUniforms ) == 160u, "FoliageUniforms ABI must be exactly 160 bytes" );

// Config-driven physics parameter block passed to CPU & Metal kernels (96 bytes exact).
struct FoliagePhysicsParams {
	float snowDroopStiffnessScale ORRA_FV_INIT( 1.0f );
	float snowMaxDroopRad ORRA_FV_INIT( 1.15f );
	float windDragScale ORRA_FV_INIT( 0.72f );
	float leafFlutterFreqHz ORRA_FV_INIT( 4.5f );

	float leafFlutterAmpRad ORRA_FV_INIT( 0.06f );
	float vortexPullScale ORRA_FV_INIT( 1.2f );
	float tramplePermanentCrushFrac ORRA_FV_INIT( 0.35f );
	float trampleBlastFlatteningGain ORRA_FV_INIT( 0.25f );

	float fireMoistureExtinction ORRA_FV_INIT( 0.45f );
	float fireWindSlopeCoeff ORRA_FV_INIT( 0.35f );
	float fireCombustionTempK ORRA_FV_INIT( 1150.0f );
	float fireHeatReleaseRateKPerS ORRA_FV_INIT( 650.0f );

	float fireFuelBurnRatePerS ORRA_FV_INIT( 0.22f );
	float fireCoolingRatePerS ORRA_FV_INIT( 0.45f );
	float fireRainQuenchScale ORRA_FV_INIT( 0.08f );
	float sssAbsorptionR ORRA_FV_INIT( 3.2f );

	float sssAbsorptionG ORRA_FV_INIT( 0.85f );
	float sssAbsorptionB ORRA_FV_INIT( 5.2f );
	float sssBacklitPower ORRA_FV_INIT( 4.0f );
	float sssBacklitGain ORRA_FV_INIT( 1.15f );

	float wetnessSpecularScale ORRA_FV_INIT( 0.85f );
	float charDarkeningMax ORRA_FV_INIT( 0.88f );
	float lodFadeWidthM ORRA_FV_INIT( 20.0f );
	uint32_t maxColliderBudget ORRA_FV_INIT( 1024u );
};
static_assert( sizeof( FoliagePhysicsParams ) == 96u,
			   "FoliagePhysicsParams ABI must be exactly 96 bytes" );

// Companion per-cell moisture & fuel bed state for Rothermel fire propagation (16 bytes exact).
struct FoliageFireEnvCellGpu {
	float moisture01 ORRA_FV_INIT( 0.35f );
	float fuelRemaining01 ORRA_FV_INIT( 1.0f );
	float burnIntensity01 ORRA_FV_INIT( 0.0f );
	uint32_t cellFlags ORRA_FV_INIT( kFireCellFlagActive );
};
static_assert( sizeof( FoliageFireEnvCellGpu ) == 16u,
			   "FoliageFireEnvCellGpu ABI must be exactly 16 bytes" );

// Per-vertex input for 4-level Pivot-Painter compute evaluation (48 bytes exact).
struct PivotVertexInputGpu {
	float restX ORRA_FV_INIT( 0.0f );
	float restY ORRA_FV_INIT( 0.0f );
	float restZ ORRA_FV_INIT( 0.0f );
	float bendWeight01 ORRA_FV_INIT( 1.0f );

	float normalX ORRA_FV_INIT( 0.0f );
	float normalY ORRA_FV_INIT( 0.0f );
	float normalZ ORRA_FV_INIT( 1.0f );
	float flutterPhase ORRA_FV_INIT( 0.0f );

	uint32_t nodeIndex ORRA_FV_INIT( 0u );
	uint32_t instanceIndex ORRA_FV_INIT( 0u );
	uint32_t flags ORRA_FV_INIT( 0u );
	uint32_t reserved0 ORRA_FV_INIT( 0u );
};
static_assert( sizeof( PivotVertexInputGpu ) == 48u, "PivotVertexInputGpu ABI must be exactly 48 bytes" );

// Per-vertex evaluated world position, normal, total deflection, and snow droop (32 bytes exact).
struct PivotVertexOutputGpu {
	float worldX ORRA_FV_INIT( 0.0f );
	float worldY ORRA_FV_INIT( 0.0f );
	float worldZ ORRA_FV_INIT( 0.0f );
	float totalDeflectionM ORRA_FV_INIT( 0.0f );

	float worldNormalX ORRA_FV_INIT( 0.0f );
	float worldNormalY ORRA_FV_INIT( 0.0f );
	float worldNormalZ ORRA_FV_INIT( 1.0f );
	float droopAngleRad ORRA_FV_INIT( 0.0f );
};
static_assert( sizeof( PivotVertexOutputGpu ) == 32u,
			   "PivotVertexOutputGpu ABI must be exactly 32 bytes" );

// Per-instance octahedral impostor UV & LOD stage output (16 bytes exact).
struct OctahedralImpostorSampleGpu {
	float octU ORRA_FV_INIT( 0.5f );
	float octV ORRA_FV_INIT( 0.5f );
	float distanceM ORRA_FV_INIT( 0.0f );
	uint32_t lodStage ORRA_FV_INIT( kFoliageLodMesh );
};
static_assert( sizeof( OctahedralImpostorSampleGpu ) == 16u,
			   "OctahedralImpostorSampleGpu ABI must be exactly 16 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<PivotHierarchyNodeGpu> &&
			   std::is_standard_layout_v<PivotHierarchyNodeGpu> );
static_assert( std::is_trivially_copyable_v<FoliageInstanceGpu> &&
			   std::is_standard_layout_v<FoliageInstanceGpu> );
static_assert( std::is_trivially_copyable_v<TrampleCellGpu> &&
			   std::is_standard_layout_v<TrampleCellGpu> );
static_assert( std::is_trivially_copyable_v<TrampleStamperGpu> &&
			   std::is_standard_layout_v<TrampleStamperGpu> );
static_assert( std::is_trivially_copyable_v<BotanicalShadingSample> &&
			   std::is_standard_layout_v<BotanicalShadingSample> );
static_assert( std::is_trivially_copyable_v<FoliageUniforms> &&
			   std::is_standard_layout_v<FoliageUniforms> );
static_assert( std::is_trivially_copyable_v<FoliagePhysicsParams> &&
			   std::is_standard_layout_v<FoliagePhysicsParams> );
static_assert( std::is_trivially_copyable_v<FoliageFireEnvCellGpu> &&
			   std::is_standard_layout_v<FoliageFireEnvCellGpu> );
static_assert( std::is_trivially_copyable_v<PivotVertexInputGpu> &&
			   std::is_standard_layout_v<PivotVertexInputGpu> );
static_assert( std::is_trivially_copyable_v<PivotVertexOutputGpu> &&
			   std::is_standard_layout_v<PivotVertexOutputGpu> );
static_assert( std::is_trivially_copyable_v<OctahedralImpostorSampleGpu> &&
			   std::is_standard_layout_v<OctahedralImpostorSampleGpu> );
#endif

// ============================================================================
// Portable Scalar & Vector Math Helpers (Bit-Consistent CPU <-> Metal 3.1)
// ============================================================================
namespace fv_detail {

ORRA_FV_NODISCARD inline float fvAbs( float x ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::fabs( x );
#else
	return std::fabs( x );
#endif
}

ORRA_FV_NODISCARD inline float fvMin( float a, float b ) ORRA_FV_NOEXCEPT {
	return a < b ? a : b;
}

ORRA_FV_NODISCARD inline float fvMax( float a, float b ) ORRA_FV_NOEXCEPT {
	return a > b ? a : b;
}

ORRA_FV_NODISCARD inline float fvClamp( float x, float lo, float hi ) ORRA_FV_NOEXCEPT {
	return fvMin( fvMax( x, lo ), hi );
}

ORRA_FV_NODISCARD inline float fvSaturate( float x ) ORRA_FV_NOEXCEPT {
	return fvClamp( x, 0.0f, 1.0f );
}

ORRA_FV_NODISCARD inline float fvSqrt( float x ) ORRA_FV_NOEXCEPT {
	const float pos = x > 0.0f ? x : 0.0f;
#ifdef __METAL_VERSION__
	return metal::sqrt( pos );
#else
	return std::sqrt( pos );
#endif
}

ORRA_FV_NODISCARD inline float fvExp( float x ) ORRA_FV_NOEXCEPT {
	const float cx = fvClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return metal::exp( cx );
#else
	return std::exp( cx );
#endif
}

ORRA_FV_NODISCARD inline float fvSin( float x ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::sin( x );
#else
	return std::sin( x );
#endif
}

ORRA_FV_NODISCARD inline float fvCos( float x ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::cos( x );
#else
	return std::cos( x );
#endif
}

inline void fvSinCos( float x, ORRA_FV_THREAD float& outSin,
					  ORRA_FV_THREAD float& outCos ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	outSin = metal::sincos( x, outCos );
#else
	outSin = std::sin( x );
	outCos = std::cos( x );
#endif
}

ORRA_FV_NODISCARD inline float fvFloor( float x ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::floor( x );
#else
	return std::floor( x );
#endif
}

ORRA_FV_NODISCARD inline float fvPowPos( float base, float exponent ) ORRA_FV_NOEXCEPT {
	const float b = fvMax( base, 0.0f );
	if ( b <= 1.0e-20f ) {
		return exponent <= 0.0f ? 1.0f : 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

ORRA_FV_NODISCARD inline float fvSmoothstep( float edge0, float edge1, float x ) ORRA_FV_NOEXCEPT {
	const float denom = edge1 - edge0;
	if ( denom <= kFoliageEpsilon ) {
		return x >= edge1 ? 1.0f : 0.0f;
	}
	const float t = fvSaturate( ( x - edge0 ) / denom );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_FV_NODISCARD inline bool fvIsFinite( float x ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::isfinite( x );
#else
	return std::isfinite( x );
#endif
}

ORRA_FV_NODISCARD inline float fvFiniteOr( float x, float fallback ) ORRA_FV_NOEXCEPT {
	return fvIsFinite( x ) ? x : fallback;
}

ORRA_FV_NODISCARD inline uint32_t fvGridIndex( uint32_t cx, uint32_t cy, uint32_t gridDim ) ORRA_FV_NOEXCEPT {
	return cy * gridDim + cx;
}

// IEEE-754 binary16 bit conversion (bit-identical CPU <-> Metal 3.1).
ORRA_FV_NODISCARD inline uint16_t fvF32ToHalfBits( float x ) ORRA_FV_NOEXCEPT {
	const float safe = fvFiniteOr( x, 0.0f );
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( fvClamp( safe, -65504.0f, 65504.0f ) ) );
#else
	uint32_t bits = 0u;
	const float clamped = fvClamp( safe, -65504.0f, 65504.0f );
	std::memcpy( &bits, &clamped, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127 + 15;
	const uint32_t mant = bits & 0x007FFFFFu;
	if ( exp <= 0 ) {
		if ( exp < -10 ) {
			return static_cast<uint16_t>( sign );
		}
		const uint32_t fullMant = 0x00800000u | mant;
		const uint32_t shift = static_cast<uint32_t>( 14 - exp );
		const uint32_t roundBias = ( ( 1u << ( shift - 1u ) ) - 1u ) + ( ( fullMant >> shift ) & 1u );
		return static_cast<uint16_t>( sign | ( ( fullMant + roundBias ) >> shift ) );
	}
	if ( exp >= 31 ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	const uint32_t roundBias = 0x00000FFFu + ( ( mant >> 13u ) & 1u );
	const uint32_t rounded = ( static_cast<uint32_t>( exp ) << 10u ) + ( ( mant + roundBias ) >> 13u );
	if ( rounded >= 0x7C00u ) {
		return static_cast<uint16_t>( sign | 0x7BFFu );
	}
	return static_cast<uint16_t>( sign | rounded );
#endif
}

ORRA_FV_NODISCARD inline float fvHalfBitsToF32( uint16_t h ) ORRA_FV_NOEXCEPT {
#ifdef __METAL_VERSION__
	return float( as_type<half>( h ) );
#else
	const uint32_t sign = static_cast<uint32_t>( h & 0x8000u ) << 16u;
	const uint32_t exp = ( h >> 10u ) & 0x1Fu;
	const uint32_t mant = h & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			bits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &bits, sizeof( out ) );
	return out;
#endif
}

ORRA_FV_NODISCARD inline uint16_t fvPackUnorm16( float v01 ) ORRA_FV_NOEXCEPT {
	const float s = fvSaturate( fvFiniteOr( v01, 0.0f ) ) * 65535.0f;
	return static_cast<uint16_t>( fvFloor( s + 0.5f ) );
}

ORRA_FV_NODISCARD inline float fvUnpackUnorm16( uint16_t raw ) ORRA_FV_NOEXCEPT {
	return static_cast<float>( raw ) * ( 1.0f / 65535.0f );
}

inline void fvNormalize3( ORRA_FV_THREAD float& x, ORRA_FV_THREAD float& y, ORRA_FV_THREAD float& z,
						  float fallbackX, float fallbackY, float fallbackZ ) ORRA_FV_NOEXCEPT {
	const float lenSq = x * x + y * y + z * z;
	if ( lenSq > 1.0e-12f && fvIsFinite( lenSq ) ) {
		const float invLen = 1.0f / fvSqrt( lenSq );
		x *= invLen;
		y *= invLen;
		z *= invLen;
	} else {
		x = fallbackX;
		y = fallbackY;
		z = fallbackZ;
	}
}

inline void fvRotateRodrigues3( float vx, float vy, float vz, float ax, float ay, float az, float angleRad,
								ORRA_FV_THREAD float& outX, ORRA_FV_THREAD float& outY,
								ORRA_FV_THREAD float& outZ ) ORRA_FV_NOEXCEPT {
	if ( fvAbs( angleRad ) <= 1.0e-7f ) {
		outX = vx;
		outY = vy;
		outZ = vz;
		return;
	}
	float s = 0.0f;
	float c = 1.0f;
	fvSinCos( angleRad, s, c );
	const float oneMinusC = 1.0f - c;
	const float kDotV = ax * vx + ay * vy + az * vz;
	const float cx = ay * vz - az * vy;
	const float cy = az * vx - ax * vz;
	const float cz = ax * vy - ay * vx;
	outX = vx * c + cx * s + ax * kDotV * oneMinusC;
	outY = vy * c + cy * s + ay * kDotV * oneMinusC;
	outZ = vz * c + cz * s + az * kDotV * oneMinusC;
}

// Compute sin/cos once for (axis, angleRad) and rotate both position offset and surface normal.
inline void fvRotateRodrigues3Pair( float vx, float vy, float vz, float nx, float ny, float nz,
									float ax, float ay, float az, float angleRad,
									ORRA_FV_THREAD float& outVx, ORRA_FV_THREAD float& outVy,
									ORRA_FV_THREAD float& outVz, ORRA_FV_THREAD float& outNx,
									ORRA_FV_THREAD float& outNy,
									ORRA_FV_THREAD float& outNz ) ORRA_FV_NOEXCEPT {
	if ( fvAbs( angleRad ) <= 1.0e-7f ) {
		outVx = vx;
		outVy = vy;
		outVz = vz;
		outNx = nx;
		outNy = ny;
		outNz = nz;
		return;
	}
	float s = 0.0f;
	float c = 1.0f;
	fvSinCos( angleRad, s, c );
	const float oneMinusC = 1.0f - c;

	const float kDotV = ax * vx + ay * vy + az * vz;
	const float cvx = ay * vz - az * vy;
	const float cvy = az * vx - ax * vz;
	const float cvz = ax * vy - ay * vx;
	outVx = vx * c + cvx * s + ax * kDotV * oneMinusC;
	outVy = vy * c + cvy * s + ay * kDotV * oneMinusC;
	outVz = vz * c + cvz * s + az * kDotV * oneMinusC;

	const float kDotN = ax * nx + ay * ny + az * nz;
	const float cnx = ay * nz - az * ny;
	const float cny = az * nx - ax * nz;
	const float cnz = ax * ny - ay * nx;
	outNx = nx * c + cnx * s + ax * kDotN * oneMinusC;
	outNy = ny * c + cny * s + ay * kDotN * oneMinusC;
	outNz = nz * c + cnz * s + az * kDotN * oneMinusC;
}

} // namespace fv_detail

// ============================================================================
// Bit-Packing Accessors & POD Builders (Identical CPU & Metal 3.1)
// ============================================================================

ORRA_FV_NODISCARD inline uint32_t packStamperVelXY( float velX, float velY ) ORRA_FV_NOEXCEPT {
	const uint32_t lo = static_cast<uint32_t>( fv_detail::fvF32ToHalfBits( velX ) );
	const uint32_t hi = static_cast<uint32_t>( fv_detail::fvF32ToHalfBits( velY ) );
	return lo | ( hi << 16u );
}

ORRA_FV_NODISCARD inline float stamperVelX( TrampleStamperGpu s ) ORRA_FV_NOEXCEPT {
	return fv_detail::fvHalfBitsToF32( static_cast<uint16_t>( s.velXYPack & 0xFFFFu ) );
}

ORRA_FV_NODISCARD inline float stamperVelY( TrampleStamperGpu s ) ORRA_FV_NOEXCEPT {
	return fv_detail::fvHalfBitsToF32( static_cast<uint16_t>( ( s.velXYPack >> 16u ) & 0xFFFFu ) );
}

ORRA_FV_NODISCARD inline uint32_t packStamperCrushAndFlags( float crushStrength01,
															uint32_t flags ) ORRA_FV_NOEXCEPT {
	const uint32_t c16 = static_cast<uint32_t>( fv_detail::fvPackUnorm16( crushStrength01 ) );
	return c16 | ( ( flags & 0xFFFFu ) << 16u );
}

ORRA_FV_NODISCARD inline float stamperCrushStrength( TrampleStamperGpu s ) ORRA_FV_NOEXCEPT {
	return fv_detail::fvUnpackUnorm16( static_cast<uint16_t>( s.crushAndFlagsPack & 0xFFFFu ) );
}

ORRA_FV_NODISCARD inline uint32_t stamperFlags( TrampleStamperGpu s ) ORRA_FV_NOEXCEPT {
	return ( s.crushAndFlagsPack >> 16u ) & 0xFFFFu;
}

ORRA_FV_NODISCARD inline TrampleStamperGpu
makeTrampleStamper( float worldX, float worldY, float worldZ, float radiusM, float velX, float velY,
					float crushStrength01, float blastImpulse, float heatK, uint32_t flags ) ORRA_FV_NOEXCEPT {
	TrampleStamperGpu s;
	s.worldX = fv_detail::fvFiniteOr( worldX, 0.0f );
	s.worldY = fv_detail::fvFiniteOr( worldY, 0.0f );
	s.worldZ = fv_detail::fvFiniteOr( worldZ, 0.0f );
	s.radiusM = fv_detail::fvMax( fv_detail::fvFiniteOr( radiusM, 0.0f ), 0.0f );
	s.velXYPack = packStamperVelXY( velX, velY );
	s.crushAndFlagsPack = packStamperCrushAndFlags( crushStrength01, flags | kStamperFlagActive );
	s.blastImpulse = fv_detail::fvMax( fv_detail::fvFiniteOr( blastImpulse, 0.0f ), 0.0f );
	s.heatK = fv_detail::fvMax( fv_detail::fvFiniteOr( heatK, kFoliageAmbientTempKelvin ), 0.0f );
	return s;
}

ORRA_FV_NODISCARD inline TrampleCellGpu makeDefaultTrampleCell( float ambientTempK,
																float snowDepthM ) ORRA_FV_NOEXCEPT {
	TrampleCellGpu c;
	c.bendDirX = 0.0f;
	c.bendDirY = 0.0f;
	c.bendMagnitude01 = 0.0f;
	c.crushPermanent01 = 0.0f;
	c.springVelocity = 0.0f;
	c.scorchChar01 = 0.0f;
	c.temperatureK = ambientTempK;
	c.snowDepthM = fv_detail::fvMax( snowDepthM, 0.0f );
	return c;
}

ORRA_FV_NODISCARD inline FoliageFireEnvCellGpu makeDefaultFireEnvCell( float moisture01,
																	   float fuelRemaining01 ) ORRA_FV_NOEXCEPT {
	FoliageFireEnvCellGpu f;
	f.moisture01 = fv_detail::fvSaturate( moisture01 );
	f.fuelRemaining01 = fv_detail::fvSaturate( fuelRemaining01 );
	f.burnIntensity01 = 0.0f;
	f.cellFlags = kFireCellFlagActive;
	return f;
}

// ============================================================================
// 1. Octahedral Impostor Hemisphere Mapping (dir <-> octUV) & Smooth LOD
// ============================================================================

// Exact upper-hemisphere octahedral projection (Z >= 0 in Z-up space -> [0, 1]^2).
inline void encodeOctahedralHemisphere( float dx, float dy, float dz, ORRA_FV_THREAD float& outU,
										ORRA_FV_THREAD float& outV ) ORRA_FV_NOEXCEPT {
	float x = fv_detail::fvFiniteOr( dx, 0.0f );
	float y = fv_detail::fvFiniteOr( dy, 0.0f );
	float z = fv_detail::fvMax( fv_detail::fvFiniteOr( dz, 1.0f ), 0.0f );
	fv_detail::fvNormalize3( x, y, z, 0.0f, 0.0f, 1.0f );
	const float l1 = fv_detail::fvAbs( x ) + fv_detail::fvAbs( y ) + z;
	const float invL1 = l1 > kFoliageEpsilon ? ( 1.0f / l1 ) : 1.0f;
	const float px = x * invL1;
	const float py = y * invL1;
	const float sx = px + py;
	const float sy = px - py;
	outU = fv_detail::fvSaturate( 0.5f * sx + 0.5f );
	outV = fv_detail::fvSaturate( 0.5f * sy + 0.5f );
}

// Exact inverse upper-hemisphere octahedral projection ([0, 1]^2 -> unit Z >= 0 dir).
inline void decodeOctahedralHemisphere( float u, float v, ORRA_FV_THREAD float& outDx,
										ORRA_FV_THREAD float& outDy,
										ORRA_FV_THREAD float& outDz ) ORRA_FV_NOEXCEPT {
	const float sx = fv_detail::fvSaturate( fv_detail::fvFiniteOr( u, 0.5f ) ) * 2.0f - 1.0f;
	const float sy = fv_detail::fvSaturate( fv_detail::fvFiniteOr( v, 0.5f ) ) * 2.0f - 1.0f;
	float px = 0.5f * ( sx + sy );
	float py = 0.5f * ( sx - sy );
	float pz = fv_detail::fvMax( 0.0f, 1.0f - fv_detail::fvAbs( px ) - fv_detail::fvAbs( py ) );
	fv_detail::fvNormalize3( px, py, pz, 0.0f, 0.0f, 1.0f );
	outDx = px;
	outDy = py;
	outDz = pz;
}

// Exact full-sphere octahedral projection (unclamped Z in [-1, 1] -> [0, 1]^2) so cameras looking
// upward beneath overhanging canopies or cliffside trees map smoothly without equator clamping.
inline void encodeOctahedralFullSphere( float dx, float dy, float dz, ORRA_FV_THREAD float& outU,
										ORRA_FV_THREAD float& outV ) ORRA_FV_NOEXCEPT {
	float x = fv_detail::fvFiniteOr( dx, 0.0f );
	float y = fv_detail::fvFiniteOr( dy, 0.0f );
	float z = fv_detail::fvFiniteOr( dz, 1.0f );
	fv_detail::fvNormalize3( x, y, z, 0.0f, 0.0f, 1.0f );
	const float l1 = fv_detail::fvAbs( x ) + fv_detail::fvAbs( y ) + fv_detail::fvAbs( z );
	const float invL1 = l1 > kFoliageEpsilon ? ( 1.0f / l1 ) : 1.0f;
	float px = x * invL1;
	float py = y * invL1;
	if ( z < 0.0f ) {
		const float ox = ( 1.0f - fv_detail::fvAbs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - fv_detail::fvAbs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	outU = fv_detail::fvSaturate( 0.5f * px + 0.5f );
	outV = fv_detail::fvSaturate( 0.5f * py + 0.5f );
}

// Exact inverse full-sphere octahedral projection ([0, 1]^2 -> unit 3D direction across full sphere).
inline void decodeOctahedralFullSphere( float u, float v, ORRA_FV_THREAD float& outDx,
										ORRA_FV_THREAD float& outDy,
										ORRA_FV_THREAD float& outDz ) ORRA_FV_NOEXCEPT {
	float px = fv_detail::fvSaturate( fv_detail::fvFiniteOr( u, 0.5f ) ) * 2.0f - 1.0f;
	float py = fv_detail::fvSaturate( fv_detail::fvFiniteOr( v, 0.5f ) ) * 2.0f - 1.0f;
	float pz = 1.0f - fv_detail::fvAbs( px ) - fv_detail::fvAbs( py );
	if ( pz < 0.0f ) {
		const float ox = ( 1.0f - fv_detail::fvAbs( py ) ) * ( px >= 0.0f ? 1.0f : -1.0f );
		const float oy = ( 1.0f - fv_detail::fvAbs( px ) ) * ( py >= 0.0f ? 1.0f : -1.0f );
		px = ox;
		py = oy;
	}
	fv_detail::fvNormalize3( px, py, pz, 0.0f, 0.0f, 1.0f );
	outDx = px;
	outDy = py;
	outDz = pz;
}

// Smooth crossfade LOD: 3D mesh (0) -> crossfade (0..1) -> octahedral impostor (1) -> cull.
inline void evalFoliageLodCrossfade( float distanceM, ORRA_FV_CONST_REF( FoliageUniforms ) u,
									 ORRA_FV_CONST_REF( FoliagePhysicsParams ) p,
									 ORRA_FV_THREAD float& outBlend01, ORRA_FV_THREAD float& outVisibility01,
									 ORRA_FV_THREAD uint32_t& outLodStage ) ORRA_FV_NOEXCEPT {
	const float d = fv_detail::fvMax( fv_detail::fvFiniteOr( distanceM, 0.0f ), 0.0f );
	const float blend = fv_detail::fvSmoothstep( u.lodImpostorStartM, u.lodImpostorFullM, d );
	const float fadeStart = fv_detail::fvMax( u.lodImpostorFullM, u.lodCullDistanceM - p.lodFadeWidthM );
	const float vis = 1.0f - fv_detail::fvSmoothstep( fadeStart, u.lodCullDistanceM, d );

	outBlend01 = blend;
	outVisibility01 = vis;
	if ( vis <= 1.0e-4f ) {
		outLodStage = kFoliageLodCulled;
	} else if ( blend <= 1.0e-4f ) {
		outLodStage = kFoliageLodMesh;
	} else if ( blend < ( 1.0f - 1.0e-4f ) ) {
		outLodStage = kFoliageLodCrossfade;
	} else {
		outLodStage = kFoliageLodImpostor;
	}
}

// ============================================================================
// 2. Botanical Backlit Subsurface Translucency & Impostor Evaluation
// ============================================================================

// Default camera-facing canopy/impostor normal tilted slightly skyward (Z-up) for batch evaluation.
inline void evalDefaultCanopyNormal( FoliageInstanceGpu inst, ORRA_FV_CONST_REF( FoliageUniforms ) u,
									 ORRA_FV_THREAD float& outNx, ORRA_FV_THREAD float& outNy,
									 ORRA_FV_THREAD float& outNz ) ORRA_FV_NOEXCEPT {
	float vx = u.cameraPosX - inst.worldX;
	float vy = u.cameraPosY - inst.worldY;
	float vz = u.cameraPosZ - inst.worldZ;
	fv_detail::fvNormalize3( vx, vy, vz, 0.0f, -1.0f, 0.0f );
	outNx = 0.70f * vx;
	outNy = 0.70f * vy;
	outNz = 0.70f * vz + 0.30f;
	fv_detail::fvNormalize3( outNx, outNy, outNz, 0.0f, 0.0f, 1.0f );
}

inline void evalBotanicalShadingAndImpostor( FoliageInstanceGpu inst, float leafNormalX, float leafNormalY,
											 float leafNormalZ, ORRA_FV_CONST_REF( FoliageUniforms ) u,
											 ORRA_FV_CONST_REF( FoliagePhysicsParams ) p,
											 ORRA_FV_THREAD BotanicalShadingSample& outShading,
											 ORRA_FV_THREAD OctahedralImpostorSampleGpu& outImpostor )
	ORRA_FV_NOEXCEPT {
	using namespace fv_detail;

	const float toCamX = u.cameraPosX - inst.worldX;
	const float toCamY = u.cameraPosY - inst.worldY;
	const float toCamZ = u.cameraPosZ - inst.worldZ;
	const float distSq = toCamX * toCamX + toCamY * toCamY + toCamZ * toCamZ;
	const float distM = fvSqrt( distSq );

	float vx = 0.0f;
	float vy = -1.0f;
	float vz = 0.0f;
	if ( distSq > 1.0e-12f && fvIsFinite( distSq ) ) {
		const float invDist = 1.0f / distM;
		vx = toCamX * invDist;
		vy = toCamY * invDist;
		vz = toCamZ * invDist;
	}

	// Rotate view vector into instance local frame (-yawRad) for full-sphere octahedral impostor sampling
	// (no localVz >= 0 clamp so looking up from beneath canopy overhangs remains smooth and continuous).
	float sinNegYaw = 0.0f;
	float cosNegYaw = 1.0f;
	fvSinCos( -inst.yawRad, sinNegYaw, cosNegYaw );
	const float localVx = vx * cosNegYaw - vy * sinNegYaw;
	const float localVy = vx * sinNegYaw + vy * cosNegYaw;
	const float localVz = vz;

	float octU = 0.5f;
	float octV = 0.5f;
	encodeOctahedralFullSphere( localVx, localVy, localVz, octU, octV );

	float lodBlend = 0.0f;
	float vis01 = 1.0f;
	uint32_t lodStage = kFoliageLodMesh;
	evalFoliageLodCrossfade( distM, u, p, lodBlend, vis01, lodStage );

	outImpostor.octU = octU;
	outImpostor.octV = octV;
	outImpostor.distanceM = distM;
	outImpostor.lodStage = lodStage;

	// Normalize leaf surface normal and sun direction.
	float nx = leafNormalX;
	float ny = leafNormalY;
	float nz = leafNormalZ;
	fvNormalize3( nx, ny, nz, 0.0f, 0.0f, 1.0f );

	float lx = u.sunDirX;
	float ly = u.sunDirY;
	float lz = u.sunDirZ;
	fvNormalize3( lx, ly, lz, 0.0f, 0.0f, 1.0f );

	const float sunI = fvMax( u.sunIntensity, 0.0f );
	const float burn01 = fvSaturate( inst.burnState01 );
	const float charDark = burn01 * fvSaturate( p.charDarkeningMax );
	const float snowCover01 = fvSaturate( inst.snowLoadKgM2 * 0.025f );

	const float nDotL = nx * lx + ny * ly + nz * lz;
	const float directIrr = sunI * fvMax( 0.0f, nDotL ) * ( 1.0f - charDark ) * ( 1.0f - 0.5f * snowCover01 );

	float sssR = 0.0f;
	float sssG = 0.0f;
	float sssB = 0.0f;
	if ( ( u.flags & kFoliageUniformFlagEnableSss ) != 0u && ( inst.flags & kFoliageInstanceFlagActive ) != 0u ) {
		// Effective optical path through leaf lamina (mm).
		const float baseThickMm = fvMax( inst.leafThicknessMm, 0.05f );
		const float effThickMm = baseThickMm * ( 1.0f + 0.5f * ( 1.0f - fvAbs( nDotL ) ) );

		// Beer-Lambert chlorophyll spectral transmission exp(-sigma_rgb * t_eff).
		const float transR = fvExp( -fvMax( p.sssAbsorptionR, 0.0f ) * effThickMm );
		const float transG = fvExp( -fvMax( p.sssAbsorptionG, 0.0f ) * effThickMm );
		const float transB = fvExp( -fvMax( p.sssAbsorptionB, 0.0f ) * effThickMm );

		// View-light forward scattering lobe: peaks at 1.0 when sun is directly behind leaf (V == -L).
		const float backAlign = fvMax( 0.0f, -( vx * lx + vy * ly + vz * lz ) );
		const float forwardLobe = 0.10f + 0.90f * fvPowPos( backAlign, fvMax( p.sssBacklitPower, 0.5f ) );
		const float backFaceWrap = fvSaturate( 0.30f + 0.70f * fvMax( 0.0f, -nDotL ) );

		const float sssScale = sunI * fvMax( p.sssBacklitGain, 0.0f ) * forwardLobe * backFaceWrap *
							   ( 1.0f - charDark ) * ( 1.0f - 0.65f * snowCover01 );
		sssR = sssScale * transR;
		sssG = sssScale * transG;
		sssB = sssScale * transB;
	}

	const float wetSpec =
		fvSaturate( inst.moisture01 ) * fvMax( p.wetnessSpecularScale, 0.0f ) * ( 1.0f - 0.70f * charDark );

	outShading.directIrradiance = directIrr;
	outShading.backlitSssR = sssR;
	outShading.backlitSssG = sssG;
	outShading.backlitSssB = sssB;
	outShading.wetnessSpecularBoost = wetSpec;
	outShading.charDarkening = charDark;
	outShading.impostorBlendWeight = lodBlend;
	outShading.visibility01 = vis01;
}

// ============================================================================
// 3. 4-Level Hierarchical Pivot-Painter Bending + Snow Droop + Vortex Pull
// ============================================================================

ORRA_FV_NODISCARD inline float evalWindGustHarmonic( float timeSec, float phaseSeed, uint32_t level,
													 uint32_t windOctaves, float gustFrequencyHz,
													 float gustStrength ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	const uint32_t octaves = windOctaves < 1u ? 1u : ( windOctaves > 16u ? 16u : windOctaves );
	float sum = 0.0f;
	float norm = 0.0f;
	float amp = 1.0f;
	const float levelScale = 1.0f + 0.65f * static_cast<float>( level );
	for ( uint32_t k = 0u; k < octaves; ++k ) {
		const float fk = static_cast<float>( k );
		const float freq = fvMax( gustFrequencyHz, 0.01f ) * ( levelScale + 1.37f * fk );
		const float phase = kFoliageTwoPi * freq * timeSec + phaseSeed * ( 1.0f + 0.53f * fk );
		sum += amp * fvSin( phase );
		norm += amp;
		amp *= 0.5f;
	}
	const float wave = norm > kFoliageEpsilon ? ( sum / norm ) : 0.0f;
	return fvMax( 0.15f, 1.0f + fvMax( gustStrength, 0.0f ) * ( 0.35f + 0.65f * wave ) );
}

inline void evalVortexVelocityWorld( float posX, float posY, ORRA_FV_CONST_REF( FoliageUniforms ) u,
									 ORRA_FV_CONST_REF( FoliagePhysicsParams ) p, ORRA_FV_THREAD float& outVx,
									 ORRA_FV_THREAD float& outVy,
									 ORRA_FV_THREAD float& outVz ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	outVx = 0.0f;
	outVy = 0.0f;
	outVz = 0.0f;
	if ( ( u.flags & kFoliageUniformFlagEnableVortex ) == 0u || u.vortexStrength <= kFoliageEpsilon ||
		 u.vortexRadiusM <= kFoliageEpsilon ) {
		return;
	}
	const float rx = posX - u.vortexCenterX;
	const float ry = posY - u.vortexCenterY;
	const float r = fvSqrt( rx * rx + ry * ry );
	if ( r <= 1.0e-4f ) {
		outVz = u.vortexStrength * p.vortexPullScale * 0.5f;
		return;
	}
	const float rn = r / u.vortexRadiusM;
	const float denom = 1.0f + rn * rn;
	const float profile = ( rn / ( denom * fvSqrt( denom ) ) ) * 2.5980762f; // Peak 1.0 at rn = 1/sqrt(2)
	const float mag = u.vortexStrength * fvMax( p.vortexPullScale, 0.0f ) * profile;

	const float invR = 1.0f / r;
	// Radial inward pull toward vortex core + cyclonic tangential swirl + core updraft.
	const float inX = -rx * invR;
	const float inY = -ry * invR;
	const float tanX = -ry * invR;
	const float tanY = rx * invR;

	outVx = mag * ( 0.65f * inX + 0.76f * tanX );
	outVy = mag * ( 0.65f * inY + 0.76f * tanY );
	outVz = mag * 0.35f / denom;
}

// Bilinear lookup of interactive trample bend vector & scorch state at world (wx, wy).
// Returns zero outside the active trample grid domain so distant foliage is never affected by edge cells.
inline void sampleTrampleGridBilinear( float worldX, float worldY,
									   ORRA_FV_DEV_PTR TrampleCellGpu* trampleCells,
									   ORRA_FV_CONST_REF( FoliageUniforms ) u, ORRA_FV_THREAD float& outDirX,
									   ORRA_FV_THREAD float& outDirY, ORRA_FV_THREAD float& outBendMag,
									   ORRA_FV_THREAD float& outScorch ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	outDirX = 0.0f;
	outDirY = 0.0f;
	outBendMag = 0.0f;
	outScorch = 0.0f;
	if ( trampleCells == nullptr || u.gridDim == 0u || u.gridSpanM <= kFoliageEpsilon ) {
		return;
	}
	const float relX = ( worldX - u.gridOriginX ) / u.gridSpanM;
	const float relY = ( worldY - u.gridOriginY ) / u.gridSpanM;
	if ( relX < 0.0f || relX > 1.0f || relY < 0.0f || relY > 1.0f ) {
		return;
	}
	const uint32_t dim = u.gridDim;
	const float maxIdx = static_cast<float>( dim - 1u );
	const float gx = fvClamp( relX * static_cast<float>( dim ) - 0.5f, 0.0f, maxIdx );
	const float gy = fvClamp( relY * static_cast<float>( dim ) - 0.5f, 0.0f, maxIdx );
	const uint32_t x0 = static_cast<uint32_t>( fvFloor( gx ) );
	const uint32_t y0 = static_cast<uint32_t>( fvFloor( gy ) );
	const uint32_t x1 = ( x0 + 1u < dim ) ? ( x0 + 1u ) : x0;
	const uint32_t y1 = ( y0 + 1u < dim ) ? ( y0 + 1u ) : y0;
	const float tx = gx - static_cast<float>( x0 );
	const float ty = gy - static_cast<float>( y0 );

	const float w00 = ( 1.0f - tx ) * ( 1.0f - ty );
	const float w10 = tx * ( 1.0f - ty );
	const float w01 = ( 1.0f - tx ) * ty;
	const float w11 = tx * ty;

	const TrampleCellGpu c00 = trampleCells[fvGridIndex( x0, y0, dim )];
	const TrampleCellGpu c10 = trampleCells[fvGridIndex( x1, y0, dim )];
	const TrampleCellGpu c01 = trampleCells[fvGridIndex( x0, y1, dim )];
	const TrampleCellGpu c11 = trampleCells[fvGridIndex( x1, y1, dim )];

	const float vx = c00.bendDirX * c00.bendMagnitude01 * w00 + c10.bendDirX * c10.bendMagnitude01 * w10 +
					 c01.bendDirX * c01.bendMagnitude01 * w01 + c11.bendDirX * c11.bendMagnitude01 * w11;
	const float vy = c00.bendDirY * c00.bendMagnitude01 * w00 + c10.bendDirY * c10.bendMagnitude01 * w10 +
					 c01.bendDirY * c01.bendMagnitude01 * w01 + c11.bendDirY * c11.bendMagnitude01 * w11;
	const float mag = fvSaturate( c00.bendMagnitude01 * w00 + c10.bendMagnitude01 * w10 +
								  c01.bendMagnitude01 * w01 + c11.bendMagnitude01 * w11 );
	const float scorch = fvSaturate( c00.scorchChar01 * w00 + c10.scorchChar01 * w10 +
									 c01.scorchChar01 * w01 + c11.scorchChar01 * w11 );

	const float vLen = fvSqrt( vx * vx + vy * vy );
	if ( vLen > 1.0e-5f ) {
		const float invV = 1.0f / vLen;
		outDirX = vx * invV;
		outDirY = vy * invV;
	}
	outBendMag = mag;
	outScorch = scorch;
}

ORRA_FV_NODISCARD inline PivotVertexOutputGpu
evalPivotPainterVertex( PivotVertexInputGpu vIn, ORRA_FV_DEV_PTR PivotHierarchyNodeGpu* pivotNodes,
						ORRA_FV_DEV_PTR FoliageInstanceGpu* instances, ORRA_FV_CONST_REF( FoliageUniforms ) u,
						ORRA_FV_CONST_REF( FoliagePhysicsParams ) p,
						ORRA_FV_DEV_PTR TrampleCellGpu* trampleCells = nullptr ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;

	PivotVertexOutputGpu out;
	out.worldX = vIn.restX;
	out.worldY = vIn.restY;
	out.worldZ = vIn.restZ;
	out.totalDeflectionM = 0.0f;
	out.worldNormalX = vIn.normalX;
	out.worldNormalY = vIn.normalY;
	out.worldNormalZ = vIn.normalZ;
	out.droopAngleRad = 0.0f;

	if ( u.instanceCount == 0u || vIn.instanceIndex >= u.instanceCount ) {
		return out;
	}

	const FoliageInstanceGpu inst = instances[vIn.instanceIndex];
	const float scale = fvMax( inst.scale, 1.0e-4f );
	float sinYaw = 0.0f;
	float cosYaw = 1.0f;
	fvSinCos( inst.yawRad, sinYaw, cosYaw );

	// Compute undistorted rest world position for exact total deflection measurement.
	const float restScaledX = vIn.restX * scale;
	const float restScaledY = vIn.restY * scale;
	const float restScaledZ = vIn.restZ * scale;
	const float restWorldX = inst.worldX + ( restScaledX * cosYaw - restScaledY * sinYaw );
	const float restWorldY = inst.worldY + ( restScaledX * sinYaw + restScaledY * cosYaw );
	const float restWorldZ = inst.worldZ + restScaledZ;

	float px = vIn.restX;
	float py = vIn.restY;
	float pz = vIn.restZ;
	float nx = vIn.normalX;
	float ny = vIn.normalY;
	float nz = vIn.normalZ;
	fvNormalize3( nx, ny, nz, 0.0f, 0.0f, 1.0f );

	float accumDroopRad = 0.0f;

	if ( ( u.flags & kFoliageUniformFlagEnabled ) != 0u && ( inst.flags & kFoliageInstanceFlagActive ) != 0u &&
		 u.pivotNodeCount > 0u && vIn.nodeIndex < u.pivotNodeCount ) {
		const float baseWorldWindX = ( u.flags & kFoliageUniformFlagEnableWind ) != 0u ? u.windX : 0.0f;
		const float baseWorldWindY = ( u.flags & kFoliageUniformFlagEnableWind ) != 0u ? u.windY : 0.0f;
		const float baseWorldWindZ = ( u.flags & kFoliageUniformFlagEnableWind ) != 0u ? u.windZ : 0.0f;
		const bool enableSnowDroop =
			( u.flags & kFoliageUniformFlagEnableSnowDroop ) != 0u && inst.snowLoadKgM2 > kFoliageEpsilon;
		const float snowGravity = fvMax( u.snowGravityMps2, 0.0f );
		const float droopStiffScale = fvMax( p.snowDroopStiffnessScale, 1.0e-4f );
		const float maxDroopRad = fvMax( p.snowMaxDroopRad, 0.0f );
		const float windDragScale = fvMax( p.windDragScale, 0.0f );
		const float maxBendAngle = fvMax( p.snowMaxDroopRad, 0.25f );
		const float baseGustFreq = fvMax( u.gustFrequencyHz, 0.01f );

		// Walk up the 4-level pivot hierarchy: leaf (3) -> twig (2) -> bough (1) -> trunk (0).
		// Applying child rotations before parent rotations yields exact rigid kinematic composition:
		//   T_total = R_trunk(P_trunk) o R_bough(P_bough) o R_twig(P_twig) o R_leaf(P_leaf).
		uint32_t curIdx = vIn.nodeIndex;
		for ( uint32_t step = 0u; step < kFoliageMaxHierarchyDepth; ++step ) {
			if ( curIdx >= u.pivotNodeCount ) {
				break;
			}
			const PivotHierarchyNodeGpu node = pivotNodes[curIdx];
			const float levelWeight = ( step == 0u ) ? fvSaturate( vIn.bendWeight01 ) : 1.0f;
			const float extentM = fvMax( node.extentM, 0.05f );
			const float effEI = fvMax( node.bendStiffnessEI * droopStiffScale, 1.0e-3f );
			const float massKg = fvMax( node.massKg, 1.0e-3f );

			float ax = node.axisX;
			float ay = node.axisY;
			float az = node.axisZ;
			fvNormalize3( ax, ay, az, 0.0f, 0.0f, 1.0f );

			// Relative vector from node pivot to current vertex position.
			float rx = px - node.pivotX;
			float ry = py - node.pivotY;
			float rz = pz - node.pivotZ;

			// (a) Static Snow-Load Gravity Droop: theta_droop = clamp(load * leverArm / EI).
			if ( enableSnowDroop ) {
				const float horizProj = fvSqrt( ax * ax + ay * ay );
				if ( horizProj > 1.0e-3f ) {
					// Droop axis = normalize(cross(branchAxis, gravityDown(0, 0, -1))) = (-ay, ax, 0) / horizProj.
					const float invHoriz = 1.0f / horizProj;
					const float droopAxisX = -ay * invHoriz;
					const float droopAxisY = ax * invHoriz;
					const float droopAxisZ = 0.0f;

					const float canopyAreaM2 = extentM * ( 0.40f * extentM ) * ( 0.25f + 0.75f * horizProj );
					const float snowForceN = inst.snowLoadKgM2 * canopyAreaM2 * snowGravity;
					const float leverArmSq = 0.5f * extentM * extentM * horizProj;
					const float rawDroopRad = ( snowForceN * leverArmSq ) / effEI;
					const float thetaDroop = fvClamp( rawDroopRad, 0.0f, maxDroopRad ) * levelWeight;

					accumDroopRad += thetaDroop;
					float nrX = rx;
					float nrY = ry;
					float nrZ = rz;
					float nnX = nx;
					float nnY = ny;
					float nnZ = nz;
					fvRotateRodrigues3Pair( rx, ry, rz, nx, ny, nz, droopAxisX, droopAxisY, droopAxisZ,
											thetaDroop, nrX, nrY, nrZ, nnX, nnY, nnZ );
					rx = nrX;
					ry = nrY;
					rz = nrZ;
					nx = nnX;
					ny = nnY;
					nz = nnZ;
				}
			}

			// (b) Spatially Varying Per-Pivot Damped Harmonic Oscillator Wind Bending (+ Leaf Flutter).
			const float pivScaledX = node.pivotX * scale;
			const float pivScaledY = node.pivotY * scale;
			const float pivWorldX = inst.worldX + ( pivScaledX * cosYaw - pivScaledY * sinYaw );
			const float pivWorldY = inst.worldY + ( pivScaledX * sinYaw + pivScaledY * cosYaw );
			const float pivWorldZ = inst.worldZ + node.pivotZ * scale;

			float pVortVx = 0.0f;
			float pVortVy = 0.0f;
			float pVortVz = 0.0f;
			evalVortexVelocityWorld( pivWorldX, pivWorldY, u, p, pVortVx, pVortVy, pVortVz );
			const float worldWindX = baseWorldWindX + pVortVx;
			const float worldWindY = baseWorldWindY + pVortVy;
			const float worldWindZ = baseWorldWindZ + pVortVz;

			const float localWindX = worldWindX * cosYaw + worldWindY * sinYaw;
			const float localWindY = -worldWindX * sinYaw + worldWindY * cosYaw;
			const float localWindZ = worldWindZ;
			const float baseWindSpeed =
				fvSqrt( localWindX * localWindX + localWindY * localWindY + localWindZ * localWindZ );

			if ( baseWindSpeed > kFoliageEpsilon ) {
				const float invWindSpeed = 1.0f / baseWindSpeed;
				const float wdX = localWindX * invWindSpeed;
				const float wdY = localWindY * invWindSpeed;
				const float wdZ = localWindZ * invWindSpeed;
				const float flutterEnv = fvMin( baseWindSpeed / 12.0f, 1.5f );

				// Traveling-wave spatial gust phase evaluated at each branch pivot's world position
				// (depends strictly on wind direction & pivot coords, never magnitude -> monotonic in speed!).
				const float horizWindLen = fvSqrt( worldWindX * worldWindX + worldWindY * worldWindY );
				const float waveProj =
					( horizWindLen > 1.0e-4f )
						? ( ( pivWorldX * worldWindX + pivWorldY * worldWindY ) / horizWindLen )
						: ( pivWorldX * 0.70710678f + pivWorldY * 0.70710678f );
				const float spatialPhase = waveProj * 0.28f + pivWorldZ * 0.12f;
				const float branchPhaseSeed = node.phaseSeed + inst.windPhaseSeed - spatialPhase;

				// Cantilever beam natural frequency omega_0 = sqrt(3*EI / (m * L^3)).
				const float kEff = ( 3.0f * effEI ) / ( extentM * extentM * extentM );
				const float omega0 = fvSqrt( kEff / massKg );
				const float omegaDrive = kFoliageTwoPi * baseGustFreq *
										 ( 1.0f + 0.5f * static_cast<float>( node.hierarchyLevel ) );
				const float freqRatio = omegaDrive / fvMax( omega0, 0.1f );
				const float zeta = 0.22f + 0.06f * static_cast<float>( node.hierarchyLevel );
				const float rTerm = 1.0f - freqRatio * freqRatio;
				const float dTerm = 2.0f * zeta * freqRatio;
				const float dhoGain = fvClamp( 1.0f / fvSqrt( rTerm * rTerm + dTerm * dTerm + 0.05f ), 0.35f, 1.85f );

				const float gustMult = evalWindGustHarmonic( u.timeSec, branchPhaseSeed, node.hierarchyLevel,
															 u.windOctaves, u.gustFrequencyHz, u.gustStrength );
				const float effWindSpeed = baseWindSpeed * gustMult * dhoGain;

				// Projected wind sail area scales cleanly with branch extent.
				const float sailAreaM2 = extentM * extentM * ( node.hierarchyLevel == kPivotLevelTrunk ? 0.50f : 0.42f );
				const float dragForceN = windDragScale * effWindSpeed * effWindSpeed * sailAreaM2;
				const float rawBendRad = ( dragForceN * 0.5f * extentM * extentM ) / effEI;
				// Smooth elastica saturation bounded by configured max bend angle (strictly monotonic in wind speed).
				float thetaWind = ( maxBendAngle * rawBendRad ) / ( maxBendAngle + rawBendRad );

				// High-frequency aerodynamic leaf flutter at level 3.
				if ( node.hierarchyLevel >= kPivotLevelLeafCard ) {
					const float flutterPhase =
						kFoliageTwoPi * fvMax( p.leafFlutterFreqHz, 0.1f ) * u.timeSec + branchPhaseSeed +
						vIn.flutterPhase;
					thetaWind += p.leafFlutterAmpRad * flutterEnv * ( 0.65f + 0.35f * fvSin( flutterPhase ) );
				}
				thetaWind = fvMax( 0.0f, thetaWind ) * levelWeight;

				// Bend axis = normalize(cross(branchAxis, localWindDir)).
				float bendAxisX = ay * wdZ - az * wdY;
				float bendAxisY = az * wdX - ax * wdZ;
				float bendAxisZ = ax * wdY - ay * wdX;
				const float baLenSq = bendAxisX * bendAxisX + bendAxisY * bendAxisY + bendAxisZ * bendAxisZ;
				if ( baLenSq > 1.0e-6f ) {
					const float invBa = 1.0f / fvSqrt( baLenSq );
					bendAxisX *= invBa;
					bendAxisY *= invBa;
					bendAxisZ *= invBa;
				} else {
					// Wind parallel to branch axis: fall back to horizontal orthogonal axis with attenuated angle.
					bendAxisX = -wdY;
					bendAxisY = wdX;
					bendAxisZ = 0.0f;
					fvNormalize3( bendAxisX, bendAxisY, bendAxisZ, 0.0f, 1.0f, 0.0f );
					thetaWind *= 0.25f;
				}

				float nrX = rx;
				float nrY = ry;
				float nrZ = rz;
				float nnX = nx;
				float nnY = ny;
				float nnZ = nz;
				fvRotateRodrigues3Pair( rx, ry, rz, nx, ny, nz, bendAxisX, bendAxisY, bendAxisZ, thetaWind,
										nrX, nrY, nrZ, nnX, nnY, nnZ );
				rx = nrX;
				ry = nrY;
				rz = nrZ;
				nx = nnX;
				ny = nnY;
				nz = nnZ;
			}

			px = node.pivotX + rx;
			py = node.pivotY + ry;
			pz = node.pivotZ + rz;

			if ( node.parentIndex == kFoliageInvalidParentIndex || node.parentIndex == curIdx ) {
				break;
			}
			curIdx = node.parentIndex;
		}

		// (c) Bilinear Interactive Trample Grid Deformation (when bound and active).
		if ( trampleCells != nullptr && ( u.flags & kFoliageUniformFlagEnableTrample ) != 0u ) {
			float tDirX = 0.0f;
			float tDirY = 0.0f;
			float tBendMag = 0.0f;
			float tScorch = 0.0f;
			sampleTrampleGridBilinear( restWorldX, restWorldY, trampleCells, u, tDirX, tDirY, tBendMag, tScorch );
			(void)tScorch;
			if ( tBendMag > 1.0e-4f ) {
				const float localTDX = tDirX * cosYaw + tDirY * sinYaw;
				const float localTDY = -tDirX * sinYaw + tDirY * cosYaw;
				float tAxisX = -localTDY;
				float tAxisY = localTDX;
				float tAxisZ = 0.0f;
				fvNormalize3( tAxisX, tAxisY, tAxisZ, 0.0f, 1.0f, 0.0f );
				const float thetaTrample =
					fvClamp( tBendMag * maxBendAngle, 0.0f, maxBendAngle ) * fvSaturate( vIn.bendWeight01 );
				if ( thetaTrample > 1.0e-5f ) {
					float npX = px;
					float npY = py;
					float npZ = pz;
					float nnX = nx;
					float nnY = ny;
					float nnZ = nz;
					fvRotateRodrigues3Pair( px, py, pz, nx, ny, nz, tAxisX, tAxisY, tAxisZ, thetaTrample,
											npX, npY, npZ, nnX, nnY, nnZ );
					px = npX;
					py = npY;
					pz = npZ;
					nx = nnX;
					ny = nnY;
					nz = nnZ;
				}
			}
		}
	}

	// Transform displaced local position & normal into world space.
	const float dispScaledX = px * scale;
	const float dispScaledY = py * scale;
	const float dispScaledZ = pz * scale;
	const float worldX = inst.worldX + ( dispScaledX * cosYaw - dispScaledY * sinYaw );
	const float worldY = inst.worldY + ( dispScaledX * sinYaw + dispScaledY * cosYaw );
	const float worldZ = inst.worldZ + dispScaledZ;

	float wnX = nx * cosYaw - ny * sinYaw;
	float wnY = nx * sinYaw + ny * cosYaw;
	float wnZ = nz;
	fvNormalize3( wnX, wnY, wnZ, 0.0f, 0.0f, 1.0f );

	const float dx = worldX - restWorldX;
	const float dy = worldY - restWorldY;
	const float dz = worldZ - restWorldZ;

	out.worldX = worldX;
	out.worldY = worldY;
	out.worldZ = worldZ;
	out.totalDeflectionM = fvSqrt( dx * dx + dy * dy + dz * dz );
	out.worldNormalX = wnX;
	out.worldNormalY = wnY;
	out.worldNormalZ = wnZ;
	out.droopAngleRad = accumDroopRad;
	return out;
}

// ============================================================================
// 4. Trample, Elastic Spring-Back, Blast Flattening & Rothermel Fire Step
// ============================================================================

// Rothermel (1972) cubic dead-fuel moisture damping coefficient eta_M in [0, 1].
ORRA_FV_NODISCARD inline float evalRothermelMoistureDamping( float moisture01,
															 float moistureExtinction01 ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	const float mx = fvMax( moistureExtinction01, 0.05f );
	const float rM = fvClamp( fvMax( moisture01, 0.0f ) / mx, 0.0f, 1.0f );
	const float eta = 1.0f - 2.59f * rM + 5.11f * rM * rM - 3.52f * rM * rM * rM;
	return fvSaturate( eta );
}

// Shared single-source-of-truth helpers invoked by both CPU `stepTrampleAndFireCell`
// and the 16x16 tiled threadgroup-SRAM Metal `foliageStepTrampleAndFire` kernel.
inline void applyTrampleStamperToCell( TrampleStamperGpu st, float wx, float wy, bool enableTrample,
									   bool enableFire, ORRA_FV_CONST_REF( FoliageUniforms ) u,
									   ORRA_FV_CONST_REF( FoliagePhysicsParams ) p,
									   ORRA_FV_THREAD float& dirX, ORRA_FV_THREAD float& dirY,
									   ORRA_FV_THREAD float& bendMag, ORRA_FV_THREAD float& crushPerm,
									   ORRA_FV_THREAD float& springVel, ORRA_FV_THREAD float& snowDepth,
									   ORRA_FV_THREAD float& tempK ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	const uint32_t sFlags = stamperFlags( st );
	if ( ( sFlags & kStamperFlagActive ) == 0u || st.radiusM <= kFoliageEpsilon ) {
		return;
	}
	const float dx = wx - st.worldX;
	const float dy = wy - st.worldY;
	const float distSq = dx * dx + dy * dy;
	const float radiusSq = st.radiusM * st.radiusM;
	if ( distSq >= radiusSq ) {
		return;
	}
	const float dist = fvSqrt( distSq );
	const float radialT = fvSaturate( 1.0f - dist / st.radiusM );
	const float falloff = radialT * radialT * ( 3.0f - 2.0f * radialT );

	if ( enableTrample ) {
		const float sVx = stamperVelX( st );
		const float sVy = stamperVelY( st );
		float outDirX = 1.0f;
		float outDirY = 0.0f;
		if ( dist > 1.0e-4f ) {
			outDirX = dx / dist;
			outDirY = dy / dist;
		} else {
			const float vLen = fvSqrt( sVx * sVx + sVy * sVy );
			if ( vLen > 1.0e-4f ) {
				outDirX = sVx / vLen;
				outDirY = sVy / vLen;
			}
		}
		// Blend outward radial direction with stamper horizontal travel velocity.
		float pushX = outDirX + 0.35f * sVx;
		float pushY = outDirY + 0.35f * sVy;
		const float pushLen = fvSqrt( pushX * pushX + pushY * pushY );
		if ( pushLen > 1.0e-5f ) {
			pushX /= pushLen;
			pushY /= pushLen;
		} else {
			pushX = outDirX;
			pushY = outDirY;
		}

		const float mechStamp = stamperCrushStrength( st ) * falloff;
		const float blastStamp = fvSaturate( st.blastImpulse * p.trampleBlastFlatteningGain ) * falloff;
		const float totalStamp = fvSaturate( fvMax( mechStamp, blastStamp ) );

		if ( totalStamp > 1.0e-5f ) {
			// Weighted directional merge so fresh stamps smoothly re-orient flattened grass.
			float mergedX = dirX * bendMag * 0.25f + pushX * totalStamp;
			float mergedY = dirY * bendMag * 0.25f + pushY * totalStamp;
			const float mLen = fvSqrt( mergedX * mergedX + mergedY * mergedY );
			if ( mLen > 1.0e-5f ) {
				dirX = mergedX / mLen;
				dirY = mergedY / mLen;
			} else {
				dirX = pushX;
				dirY = pushY;
			}
			if ( totalStamp > bendMag ) {
				bendMag = totalStamp;
				springVel = fvMax( springVel, 0.0f );
			}

			const float wheelBoost = ( ( sFlags & kStamperFlagVehicleWheel ) != 0u ) ? 1.5f : 1.0f;
			const float permRatio = fvSaturate( p.tramplePermanentCrushFrac * wheelBoost );
			if ( ( sFlags & ( kStamperFlagPermanentCrush | kStamperFlagVehicleWheel | kStamperFlagBlastWave ) ) != 0u ||
				 totalStamp > 0.20f ) {
				const float permTarget = fvSaturate( totalStamp * permRatio );
				crushPerm = fvMax( crushPerm, permTarget );
				bendMag = fvMax( bendMag, crushPerm );
			}

			if ( snowDepth > 0.0f ) {
				const float plowScale = ( ( sFlags & kStamperFlagSnowPlow ) != 0u ) ? 0.90f : 0.60f;
				snowDepth = fvMax( 0.0f, snowDepth * ( 1.0f - plowScale * totalStamp ) );
			}
		}
	}

	// Thermal igniter / blast flash heat stamp (gated by enableFire, independent of trample!).
	if ( enableFire && ( ( sFlags & kStamperFlagHeatSource ) != 0u || st.heatK > u.ambientTempK + 5.0f ) &&
		 st.heatK > u.ambientTempK ) {
		const float stampedTemp = u.ambientTempK + ( st.heatK - u.ambientTempK ) * falloff;
		tempK = fvMax( tempK, stampedTemp );
	}
}

ORRA_FV_NODISCARD inline float
evalRothermelNeighborHeat( int32_t ox, int32_t oy, float nbTempK, float nbBurnInt, float selfTempK,
						   float cellSizeM, float etaM, float dt, ORRA_FV_CONST_REF( FoliageUniforms ) u,
						   ORRA_FV_CONST_REF( FoliagePhysicsParams ) p ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;
	if ( nbTempK <= selfTempK + 0.5f && nbBurnInt <= 0.01f ) {
		return 0.0f;
	}
	// Unit vector from burning neighbor toward current cell: (-ox, -oy) / len.
	const float dCellUnits = ( ox != 0 && oy != 0 ) ? 1.41421356f : 1.0f;
	const float toSelfX = static_cast<float>( -ox ) / dCellUnits;
	const float toSelfY = static_cast<float>( -oy ) / dCellUnits;
	const float distM = dCellUnits * cellSizeM;

	const float windDot = toSelfX * u.windX + toSelfY * u.windY;
	const float phiWind = ( windDot >= 0.0f ) ? ( 1.0f + fvMax( p.fireWindSlopeCoeff, 0.0f ) * windDot )
											  : ( 1.0f / ( 1.0f + 0.45f * ( -windDot ) ) );

	const float deltaT = fvMax( 0.0f, nbTempK - selfTempK );
	const float activeFactor = 0.10f + 0.90f * fvSaturate( nbBurnInt );
	const float spreadFactor = ( fvMax( u.fireSpreadRateMps, 0.0f ) * phiWind ) / fvMax( distM, 0.05f );
	const float moisturePass = 0.08f + 0.92f * etaM;
	return deltaT * activeFactor * spreadFactor * moisturePass * dt;
}

inline void finalizeTrampleAndFireCell( float dt, bool enableTrample, bool enableFire, float neighborHeatGainK,
										float etaM, float effMoisture, float effIgnitionTempK,
										ORRA_FV_CONST_REF( FoliageUniforms ) u,
										ORRA_FV_CONST_REF( FoliagePhysicsParams ) p, float dirX, float dirY,
										float bendMag, float crushPerm, float springVel, float scorch, float tempK,
										float snowDepth, float moisture, float fuelRem, float burnInt,
										uint32_t cellFlags, ORRA_FV_THREAD TrampleCellGpu& outCell,
										ORRA_FV_THREAD FoliageFireEnvCellGpu& outFireEnv ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;

	if ( enableTrample && bendMag <= 1.0e-4f ) {
		dirX = 0.0f;
		dirY = 0.0f;
	}

	if ( enableFire ) {
		const float maxGain = fvMax( 0.0f, p.fireCombustionTempK - tempK );
		tempK += fvMin( neighborHeatGainK, maxGain );

		// Heat melts snow cover above 0 C and absorbs latent heat.
		if ( snowDepth > 0.0f && tempK > kFoliageZeroCelsiusKelvin ) {
			const float meltDelta = fvMin( snowDepth, ( tempK - kFoliageZeroCelsiusKelvin ) * 0.0005f * dt );
			snowDepth = fvMax( 0.0f, snowDepth - meltDelta );
			tempK = fvMax( kFoliageZeroCelsiusKelvin, tempK - meltDelta * 400.0f );
		}

		// Sustained combustion when above effective ignition temperature with dry-enough fuel.
		if ( tempK >= effIgnitionTempK && fuelRem > 1.0e-3f && etaM > 0.02f ) {
			const float excess01 = fvSaturate( ( tempK - effIgnitionTempK ) / 180.0f + 0.35f );
			const float fuelFactor = fvSaturate( fuelRem * 3.0f );
			burnInt = fvSaturate( etaM * excess01 * fuelFactor );

			tempK = fvMin( p.fireCombustionTempK, tempK + p.fireHeatReleaseRateKPerS * burnInt * dt );

			const float fuelConsumed = fvMin( fuelRem, p.fireFuelBurnRatePerS * burnInt * dt );
			fuelRem = fvMax( 0.0f, fuelRem - fuelConsumed );
			scorch = fvSaturate( scorch + fuelConsumed * 1.15f );

			// Evaporate residual moisture during active pyrolysis.
			moisture = fvMax( 0.0f, moisture - 0.15f * burnInt * dt );

			cellFlags |= kFireCellFlagIgnited;
			cellFlags &= ~kFireCellFlagWetResistant;
			if ( scorch > 0.25f ) {
				cellFlags |= kFireCellFlagCharred;
			}
		} else {
			burnInt = fvMax( 0.0f, burnInt - ( 2.5f + effMoisture * 4.5f ) * dt );
			const float coolRate =
				p.fireCoolingRatePerS * ( 1.0f + effMoisture * 2.5f + u.rainRateMmHr * p.fireRainQuenchScale );
			tempK = u.ambientTempK + ( tempK - u.ambientTempK ) * fvExp( -coolRate * dt );
			cellFlags &= ~kFireCellFlagIgnited;
			if ( etaM <= 0.02f ) {
				cellFlags |= kFireCellFlagWetResistant;
			}
		}
	}

	outCell.bendDirX = fvFiniteOr( dirX, 0.0f );
	outCell.bendDirY = fvFiniteOr( dirY, 0.0f );
	outCell.bendMagnitude01 = fvSaturate( bendMag );
	outCell.crushPermanent01 = fvSaturate( crushPerm );
	outCell.springVelocity = fvFiniteOr( springVel, 0.0f );
	outCell.scorchChar01 = fvSaturate( scorch );
	outCell.temperatureK = fvMax( fvFiniteOr( tempK, u.ambientTempK ), 1.0f );
	outCell.snowDepthM = fvMax( fvFiniteOr( snowDepth, 0.0f ), 0.0f );

	outFireEnv.moisture01 = fvSaturate( moisture );
	outFireEnv.fuelRemaining01 = fvSaturate( fuelRem );
	outFireEnv.burnIntensity01 = fvSaturate( burnInt );
	outFireEnv.cellFlags = cellFlags;
}

inline void stepTrampleAndFireCell( uint32_t cx, uint32_t cy, ORRA_FV_DEV_PTR TrampleCellGpu* inCells,
									ORRA_FV_DEV_PTR FoliageFireEnvCellGpu* inFireEnv,
									ORRA_FV_DEV_PTR TrampleStamperGpu* stampers,
									ORRA_FV_CONST_REF( FoliageUniforms ) u,
									ORRA_FV_CONST_REF( FoliagePhysicsParams ) p,
									ORRA_FV_THREAD TrampleCellGpu& outCell,
									ORRA_FV_THREAD FoliageFireEnvCellGpu& outFireEnv ) ORRA_FV_NOEXCEPT {
	using namespace fv_detail;

	const uint32_t dim = u.gridDim;
	const uint32_t idx = fvGridIndex( cx, cy, dim );
	const TrampleCellGpu prev = inCells[idx];
	const FoliageFireEnvCellGpu prevEnv = inFireEnv[idx];

	if ( ( u.flags & kFoliageUniformFlagEnabled ) == 0u || u.dt <= 0.0f || dim == 0u ) {
		outCell = prev;
		outFireEnv = prevEnv;
		return;
	}

	const float dt = fvClamp( u.dt, 0.0f, kFoliageMaxSubstepSec );
	const float cellSizeM = fvMax( u.gridSpanM / static_cast<float>( dim ), 1.0e-3f );
	const float wx = u.gridOriginX + ( static_cast<float>( cx ) + 0.5f ) * cellSizeM;
	const float wy = u.gridOriginY + ( static_cast<float>( cy ) + 0.5f ) * cellSizeM;

	float dirX = prev.bendDirX;
	float dirY = prev.bendDirY;
	float crushPerm = fvSaturate( prev.crushPermanent01 );
	float bendMag = fvClamp( prev.bendMagnitude01, crushPerm, 1.0f );
	float springVel = fvFiniteOr( prev.springVelocity, 0.0f );
	float scorch = fvSaturate( prev.scorchChar01 );
	float tempK = fvMax( fvFiniteOr( prev.temperatureK, u.ambientTempK ), 1.0f );
	float snowDepth = fvMax( fvFiniteOr( prev.snowDepthM, 0.0f ), 0.0f );

	float moisture = fvSaturate( fvFiniteOr( prevEnv.moisture01, u.ambientMoisture01 ) );
	float fuelRem = fvSaturate( fvFiniteOr( prevEnv.fuelRemaining01, 1.0f ) );
	float burnInt = fvSaturate( fvFiniteOr( prevEnv.burnIntensity01, 0.0f ) );
	const uint32_t cellFlags = prevEnv.cellFlags | kFireCellFlagActive;

	const bool enableTrample = ( u.flags & kFoliageUniformFlagEnableTrample ) != 0u;
	const bool enableFire = ( u.flags & kFoliageUniformFlagEnableFire ) != 0u;

	// (a) Elastic Damped Spring-Back toward permanent crush floor.
	if ( enableTrample ) {
		const float elasticDisp = fvMax( 0.0f, bendMag - crushPerm );
		const float accel = -u.trampleSpringK * elasticDisp - u.trampleSpringDamp * springVel;
		springVel = fvClamp( springVel + accel * dt, -20.0f, 20.0f );
		float nextElastic = elasticDisp + springVel * dt;
		if ( nextElastic <= 0.0f ) {
			nextElastic = 0.0f;
			springVel = 0.0f;
		}
		bendMag = fvClamp( crushPerm + nextElastic, crushPerm, 1.0f );
	}

	// (b) Stamp character feet, vehicle wheels, blast waves (trample), and heat sources (fire).
	if ( ( enableTrample || enableFire ) && u.stamperCount > 0u ) {
		for ( uint32_t s = 0u; s < u.stamperCount; ++s ) {
			applyTrampleStamperToCell( stampers[s], wx, wy, enableTrample, enableFire, u, p, dirX, dirY,
									   bendMag, crushPerm, springVel, snowDepth, tempK );
		}
	}

	// (c) Wind-Advected Rothermel-Inspired Dry-Foliage Fire Propagation.
	float neighborHeatGainK = 0.0f;
	float effMoisture = moisture;
	float etaM = 0.0f;
	float effIgnitionTempK = u.fireIgnitionTempK;
	if ( enableFire ) {
		if ( u.rainRateMmHr > 0.0f ) {
			moisture = fvSaturate( moisture + u.rainRateMmHr * p.fireRainQuenchScale * dt );
		}
		effMoisture = fvSaturate( moisture + fvMin( snowDepth * 2.5f, 0.80f ) );
		etaM = evalRothermelMoistureDamping( effMoisture, p.fireMoistureExtinction );
		effIgnitionTempK = u.fireIgnitionTempK + effMoisture * 260.0f;

		const int32_t icx = static_cast<int32_t>( cx );
		const int32_t icy = static_cast<int32_t>( cy );
		const int32_t idim = static_cast<int32_t>( dim );

		for ( int32_t oy = -1; oy <= 1; ++oy ) {
			const int32_t ny = icy + oy;
			if ( ny < 0 || ny >= idim ) {
				continue;
			}
			for ( int32_t ox = -1; ox <= 1; ++ox ) {
				if ( ox == 0 && oy == 0 ) {
					continue;
				}
				const int32_t nx = icx + ox;
				if ( nx < 0 || nx >= idim ) {
					continue;
				}
				const uint32_t nbIdx = fvGridIndex( static_cast<uint32_t>( nx ), static_cast<uint32_t>( ny ), dim );
				neighborHeatGainK += evalRothermelNeighborHeat( ox, oy, inCells[nbIdx].temperatureK,
																inFireEnv[nbIdx].burnIntensity01, tempK, cellSizeM,
																etaM, dt, u, p );
			}
		}
	}

	finalizeTrampleAndFireCell( dt, enableTrample, enableFire, neighborHeatGainK, etaM, effMoisture,
								effIgnitionTempK, u, p, dirX, dirY, bendMag, crushPerm, springVel, scorch, tempK,
								snowDepth, moisture, fuelRem, burnInt, cellFlags, outCell, outFireEnv );
}

} // namespace foliage
} // namespace world
} // namespace engine

#undef ORRA_FV_CONST
#undef ORRA_FV_INIT
#undef ORRA_FV_THREAD
#undef ORRA_FV_DEV_PTR
#undef ORRA_FV_CONST_REF
#undef ORRA_FV_NOEXCEPT
#undef ORRA_FV_NODISCARD

#endif // ORRA_ENGINE_WORLD_FOLIAGE_FOLIAGE_AND_VEGETATION_ENGINE_H_INCLUDED
