#pragma once
#ifndef ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_H_INCLUDED
#define ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_H_INCLUDED

// ============================================================================
// OrraMetal Decima Open-World Crafting — Lane 2
// World Data Layers, One-File-Per-Actor (OFPA), Multi-Resolution Desire-Path
// Traversal Wear & Regrowth Field, and Dynamic Settlement / Ruin Evolution
//
// Shared C++20 / Metal 3.1 POD ABI & Deterministic Portable Physics Functions
//
// Coordinate & Unit Conventions (OrraMetal Z-up, SI):
//  - Right-handed Z-up (+Z altitude in metres), positions in metres,
//    time in simulation days, mass in kilograms, speed in m/s,
//    precipitation in mm/hr, rut depth in metres.
//  - Every GPU POD struct is strictly trivially copyable, standard layout,
//    naturally 4-byte aligned, and verified via static_assert(sizeof(...)).
//  - Every tunable threshold, wear gain, rut cap, regrowth rate, and traction
//    curve parameter arrives from mirrored JSON config via uniform/param PODs
//    so neither C++ nor Metal shaders embed hard-coded policy limits.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_OW_CONST static constant constexpr
#define ORRA_OW_INIT( x )
#define ORRA_OW_DEV_PTR const device
#define ORRA_OW_NOEXCEPT
#define ORRA_OW_NODISCARD
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_OW_CONST inline constexpr
#define ORRA_OW_INIT( x ) = x
#define ORRA_OW_DEV_PTR const
#define ORRA_OW_NOEXCEPT noexcept
#define ORRA_OW_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace world {
namespace openworld {

// ============================================================================
// Immutable Sentinels & Mathematical Guards
// ============================================================================
ORRA_OW_CONST uint32_t kInvalidDataLayerId = 0xFFFFFFFFu;
ORRA_OW_CONST uint32_t kInvalidSettlementIndex = 0xFFFFFFFFu;
ORRA_OW_CONST float kDesirePathEpsilon = 1.0e-5f;

// ============================================================================
// Shared Enums & Bitmasks (uint32_t ABI)
// ============================================================================
enum DataLayerMode : uint32_t {
	kLayerBase = 0u,
	kLayerAdditive = 1u,
	kLayerExclusivePhase = 2u,
	kLayerSeasonalOverlay = 3u,
};

enum FootstepSurfaceTag : uint32_t {
	kSurfGrass = 0u,
	kSurfMud = 1u,
	kSurfPackedDirt = 2u,
	kSurfWornPath = 3u,
};

enum TraversalStampKind : uint32_t {
	kStampFoot = 0u,
	kStampWheel = 1u,
	kStampHoof = 2u,
	kStampCart = 3u,
};

enum TraversalStampFlags : uint32_t {
	kTraversalStampFlagNone = 0u,
	kStampFlagActive = 1u << 0u,
	kStampFlagSprinting = 1u << 1u,
	kStampFlagHeavyLoad = 1u << 2u,
	kStampFlagSlipping = 1u << 3u,
};

enum DesirePathUniformFlags : uint32_t {
	kDesirePathFlagNone = 0u,
	kDesirePathFlagEnabled = 1u << 0u,
	kDesirePathFlagEnableRegrowth = 1u << 1u,
	kDesirePathFlagEnableRainMud = 1u << 2u,
	kDesirePathFlagPreserveCompacted = 1u << 3u,
};

enum CampEvolutionStage : uint32_t {
	kCampAbandonedRuins = 0u,
	kCampScoutFire = 1u,
	kCampOutpost = 2u,
	kCampFortifiedSettlement = 3u,
	kCampOvergrownDecay = 4u,
};

enum DynamicSettlementFlags : uint32_t {
	kSettlementFlagNone = 0u,
	kSettlementFlagActive = 1u << 0u,
	kSettlementFlagSupplied = 1u << 1u,
	kSettlementFlagUnderSiege = 1u << 2u,
	kSettlementFlagAbandoned = 1u << 3u,
	kSettlementFlagReclaimed = 1u << 4u,
};

// ============================================================================
// Shared C++20 / Metal 3.1 GPU POD Structs (Exact ABI Sizes)
// ============================================================================

// Per-texel persistent desire-path wear, rutting, moisture, vegetation,
// traction & acoustic footstep surface classification (32 bytes exact).
struct DesirePathCellGpu {
	float traversalWear01 ORRA_OW_INIT( 0.0f );      // 0 pristine grass -> 0.35 flattened -> 0.7 dirt -> 1.0 trail
	float rutDepthM ORRA_OW_INIT( 0.0f );            // carved depression depth in metres [0, rutMaxDepthM]
	float mudMoisture01 ORRA_OW_INIT( 0.0f );        // soil saturation [0, 1]
	float vegetationRecovery01 ORRA_OW_INIT( 1.0f ); // 1.0 untouched vegetation -> 0.0 bare worn soil
	float tractionMultiplier ORRA_OW_INIT( 0.95f );  // movement traction scale (mud < grass < dirt < worn path)
	uint32_t footstepSurfaceTag ORRA_OW_INIT( kSurfGrass );
	uint32_t cumulativeSteps ORRA_OW_INIT( 0u );
	float lastTouchedDay ORRA_OW_INIT( 0.0f );
};
static_assert( sizeof( DesirePathCellGpu ) == 32u, "DesirePathCellGpu ABI must be exactly 32 bytes" );

// Single world-space traversal contact stamp (32 bytes exact).
struct TraversalStampGpu {
	float worldPosX ORRA_OW_INIT( 0.0f );
	float worldPosY ORRA_OW_INIT( 0.0f );
	float radiusM ORRA_OW_INIT( 0.45f );
	float agentWeightKg ORRA_OW_INIT( 75.0f );
	float speedMps ORRA_OW_INIT( 2.5f );
	float wetness01 ORRA_OW_INIT( 0.0f );
	uint32_t stampKind ORRA_OW_INIT( kStampFoot );
	uint32_t flags ORRA_OW_INIT( kStampFlagActive );
};
static_assert( sizeof( TraversalStampGpu ) == 32u, "TraversalStampGpu ABI must be exactly 32 bytes" );

// Desire-path compute kernel uniform block (96 bytes exact).
struct DesirePathUniforms {
	float worldOriginX ORRA_OW_INIT( -256.0f );
	float worldOriginY ORRA_OW_INIT( -256.0f );
	float worldSpanM ORRA_OW_INIT( 512.0f );
	uint32_t gridDim ORRA_OW_INIT( 128u );

	uint32_t stampCount ORRA_OW_INIT( 0u );
	float deltaDays ORRA_OW_INIT( 0.0f );
	float rainRateMmHr ORRA_OW_INIT( 0.0f );
	float regrowthRatePerDay ORRA_OW_INIT( 0.08f );

	float wearGain ORRA_OW_INIT( 0.06f );
	float rutMaxDepthM ORRA_OW_INIT( 0.25f );
	uint32_t flags ORRA_OW_INIT( kDesirePathFlagEnabled | kDesirePathFlagEnableRegrowth |
								 kDesirePathFlagEnableRainMud | kDesirePathFlagPreserveCompacted );
	float currentDay ORRA_OW_INIT( 0.0f );

	float wearThresholdFlattened ORRA_OW_INIT( 0.35f );
	float wearThresholdPackedDirt ORRA_OW_INIT( 0.70f );
	float wearThresholdWornPath ORRA_OW_INIT( 0.85f );
	float mudMoistureThreshold ORRA_OW_INIT( 0.45f );

	float referenceWeightKg ORRA_OW_INIT( 75.0f );
	float referenceSpeedMps ORRA_OW_INIT( 2.5f );
	float mudRutAmplifier ORRA_OW_INIT( 2.5f );
	float compactedPersistenceFactor ORRA_OW_INIT( 0.85f );

	float moistureDryRatePerDay ORRA_OW_INIT( 0.35f );
	float grassTraction ORRA_OW_INIT( 0.95f );
	float packedDirtTraction ORRA_OW_INIT( 1.12f );
	float wornPathTraction ORRA_OW_INIT( 1.22f );
};
static_assert( sizeof( DesirePathUniforms ) == 96u, "DesirePathUniforms ABI must be exactly 96 bytes" );

// Secondary config-driven soil, rut, moisture & stamp-kind physical parameters (64 bytes exact).
struct DesirePathPhysicsParams {
	float mudTraction ORRA_OW_INIT( 0.68f );
	float rutDragPenalty ORRA_OW_INIT( 0.25f );
	float rainMoistureGain ORRA_OW_INIT( 0.08f );
	float stampMoistureTransfer ORRA_OW_INIT( 0.30f );

	float rutWearRatio ORRA_OW_INIT( 0.06f );
	float rutRecoveryRateScale ORRA_OW_INIT( 0.45f );
	float vegRecoveryRateScale ORRA_OW_INIT( 1.25f );
	float footWearMul ORRA_OW_INIT( 1.0f );

	float wheelWearMul ORRA_OW_INIT( 1.65f );
	float hoofWearMul ORRA_OW_INIT( 1.35f );
	float cartWearMul ORRA_OW_INIT( 2.10f );
	float wheelRutMul ORRA_OW_INIT( 1.80f );

	float hoofRutMul ORRA_OW_INIT( 1.45f );
	float cartRutMul ORRA_OW_INIT( 2.40f );
	float untraveledGraceDays ORRA_OW_INIT( 0.25f );
	float moistureRegrowthBoost ORRA_OW_INIT( 0.85f );
};
static_assert( sizeof( DesirePathPhysicsParams ) == 64u, "DesirePathPhysicsParams ABI must be exactly 64 bytes" );

// Dynamic camp / settlement / ruin evolution node (64 bytes exact).
struct DynamicSettlementNode {
	float worldPosX ORRA_OW_INIT( 0.0f );
	float worldPosY ORRA_OW_INIT( 0.0f );
	float worldPosZ ORRA_OW_INIT( 0.0f );
	float radiusM ORRA_OW_INIT( 32.0f );

	float populationScore ORRA_OW_INIT( 0.0f );
	float supplyFlow01 ORRA_OW_INIT( 0.0f );
	float prosperity01 ORRA_OW_INIT( 0.0f );
	float decayWeathering01 ORRA_OW_INIT( 0.0f );

	uint32_t stage ORRA_OW_INIT( kCampAbandonedRuins );
	uint32_t factionId ORRA_OW_INIT( 0u );
	uint32_t activePropBudget ORRA_OW_INIT( 12u );
	uint32_t flags ORRA_OW_INIT( kSettlementFlagActive );

	uint32_t settlementId ORRA_OW_INIT( 0u );
	float trafficScore01 ORRA_OW_INIT( 0.0f );
	float daysSinceLastSupply ORRA_OW_INIT( 0.0f );
	float peakProsperity01 ORRA_OW_INIT( 0.0f );
};
static_assert( sizeof( DynamicSettlementNode ) == 64u, "DynamicSettlementNode ABI must be exactly 64 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<DesirePathCellGpu> &&
			   std::is_standard_layout_v<DesirePathCellGpu> );
static_assert( std::is_trivially_copyable_v<TraversalStampGpu> &&
			   std::is_standard_layout_v<TraversalStampGpu> );
static_assert( std::is_trivially_copyable_v<DesirePathUniforms> &&
			   std::is_standard_layout_v<DesirePathUniforms> );
static_assert( std::is_trivially_copyable_v<DesirePathPhysicsParams> &&
			   std::is_standard_layout_v<DesirePathPhysicsParams> );
static_assert( std::is_trivially_copyable_v<DynamicSettlementNode> &&
			   std::is_standard_layout_v<DynamicSettlementNode> );
#endif

// ============================================================================
// Portable Scalar Math Helpers (Bit-Consistent CPU <-> Metal 3.1)
// ============================================================================
namespace desire_detail {

ORRA_OW_NODISCARD inline float owMin( float a, float b ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::min( a, b );
#else
	return std::min( a, b );
#endif
}

ORRA_OW_NODISCARD inline float owMax( float a, float b ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::max( a, b );
#else
	return std::max( a, b );
#endif
}

ORRA_OW_NODISCARD inline float owAbs( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::abs( x );
#else
	return std::abs( x );
#endif
}

ORRA_OW_NODISCARD inline float owClamp( float x, float lo, float hi ) ORRA_OW_NOEXCEPT {
	return owMin( hi, owMax( lo, x ) );
}

ORRA_OW_NODISCARD inline float owSaturate( float x ) ORRA_OW_NOEXCEPT {
	return owClamp( x, 0.0f, 1.0f );
}

ORRA_OW_NODISCARD inline float owSqrt( float x ) ORRA_OW_NOEXCEPT {
#ifdef __METAL_VERSION__
	return metal::precise::sqrt( metal::max( 0.0f, x ) );
#else
	return std::sqrt( std::max( 0.0f, x ) );
#endif
}

ORRA_OW_NODISCARD inline float owExp( float x ) ORRA_OW_NOEXCEPT {
	const float c = owClamp( x, -60.0f, 60.0f );
#ifdef __METAL_VERSION__
	return metal::precise::exp( c );
#else
	return std::exp( c );
#endif
}

ORRA_OW_NODISCARD inline float owPow( float base, float exponent ) ORRA_OW_NOEXCEPT {
	const float b = owMax( base, 0.0f );
	if ( b <= 0.0f ) {
		return 0.0f;
	}
#ifdef __METAL_VERSION__
	return metal::precise::pow( b, exponent );
#else
	return std::pow( b, exponent );
#endif
}

ORRA_OW_NODISCARD inline float owLerp( float a, float b, float t ) ORRA_OW_NOEXCEPT {
	return a + ( b - a ) * t;
}

ORRA_OW_NODISCARD inline float owSmoothstep( float edge0, float edge1, float x ) ORRA_OW_NOEXCEPT {
	const float denom = edge1 - edge0;
	if ( denom <= kDesirePathEpsilon ) {
		return ( x >= edge1 ) ? 1.0f : 0.0f;
	}
	const float t = owSaturate( ( x - edge0 ) / denom );
	return t * t * ( 3.0f - 2.0f * t );
}

ORRA_OW_NODISCARD inline uint32_t desirePathCellIndex( uint32_t gx, uint32_t gy,
													   uint32_t gridDim ) ORRA_OW_NOEXCEPT {
	return gy * gridDim + gx;
}

ORRA_OW_NODISCARD inline float desirePathCellCenterX( uint32_t gx,
													  DesirePathUniforms u ) ORRA_OW_NOEXCEPT {
	const float invDim = ( u.gridDim > 0u ) ? ( 1.0f / float( u.gridDim ) ) : 0.0f;
	return u.worldOriginX + ( float( gx ) + 0.5f ) * u.worldSpanM * invDim;
}

ORRA_OW_NODISCARD inline float desirePathCellCenterY( uint32_t gy,
													  DesirePathUniforms u ) ORRA_OW_NOEXCEPT {
	const float invDim = ( u.gridDim > 0u ) ? ( 1.0f / float( u.gridDim ) ) : 0.0f;
	return u.worldOriginY + ( float( gy ) + 0.5f ) * u.worldSpanM * invDim;
}

ORRA_OW_NODISCARD inline float desirePathStampWearMultiplier( uint32_t stampKind,
															  DesirePathPhysicsParams p )
	ORRA_OW_NOEXCEPT {
	switch ( stampKind ) {
		case kStampWheel:
			return p.wheelWearMul;
		case kStampHoof:
			return p.hoofWearMul;
		case kStampCart:
			return p.cartWearMul;
		case kStampFoot:
		default:
			return p.footWearMul;
	}
}

ORRA_OW_NODISCARD inline float desirePathStampRutMultiplier( uint32_t stampKind,
															 DesirePathPhysicsParams p )
	ORRA_OW_NOEXCEPT {
	switch ( stampKind ) {
		case kStampWheel:
			return p.wheelRutMul;
		case kStampHoof:
			return p.hoofRutMul;
		case kStampCart:
			return p.cartRutMul;
		case kStampFoot:
		default:
			return 1.0f;
	}
}

} // namespace desire_detail

// ============================================================================
// Portable Multi-Stage Desire-Path Surface & Traction Classification
//   - Pristine/flattened dry grass -> kSurfGrass
//   - Wet trampled/churned soil    -> kSurfMud (reduced traction, deep ruts)
//   - Dry bare packed dirt         -> kSurfPackedDirt (raised traction)
//   - Compacted stone-cleared path -> kSurfWornPath (highest dry traction)
// ============================================================================
ORRA_OW_NODISCARD inline DesirePathCellGpu
desirePathClassifySurfaceAndTraction( DesirePathCellGpu cell, DesirePathUniforms u,
									  DesirePathPhysicsParams p ) ORRA_OW_NOEXCEPT {
	const float wear = desire_detail::owSaturate( cell.traversalWear01 );
	const float moist = desire_detail::owSaturate( cell.mudMoisture01 );
	const float maxRut = desire_detail::owMax( u.rutMaxDepthM, kDesirePathEpsilon );
	const float rutNorm = desire_detail::owSaturate( cell.rutDepthM / maxRut );

	cell.traversalWear01 = wear;
	cell.mudMoisture01 = moist;
	cell.rutDepthM = desire_detail::owClamp( cell.rutDepthM, 0.0f, u.rutMaxDepthM );
	cell.vegetationRecovery01 = desire_detail::owSaturate( cell.vegetationRecovery01 );

	// Acoustic & material footstep surface classification.
	const float mudThresholdCompacted = desire_detail::owMin( 0.95f, u.mudMoistureThreshold + 0.35f );
	uint32_t tag = kSurfGrass;
	if ( wear < u.wearThresholdFlattened ) {
		if ( moist >= u.mudMoistureThreshold && wear >= 0.5f * u.wearThresholdFlattened ) {
			tag = kSurfMud;
		} else {
			tag = kSurfGrass;
		}
	} else if ( wear < u.wearThresholdPackedDirt ) {
		tag = ( moist >= u.mudMoistureThreshold ) ? kSurfMud : kSurfGrass;
	} else if ( wear < u.wearThresholdWornPath ) {
		tag = ( moist >= u.mudMoistureThreshold ) ? kSurfMud : kSurfPackedDirt;
	} else {
		tag = ( moist >= mudThresholdCompacted ) ? kSurfMud : kSurfWornPath;
	}
	cell.footstepSurfaceTag = tag;

	// Smooth physical traction curve:
	//   dry grass -> bare packed dirt -> compacted stone-cleared trail rises smoothly;
	//   wet churned soil softens into mud and deep ruts add rolling/footing drag.
	float dryTraction = u.grassTraction;
	if ( wear <= u.wearThresholdPackedDirt ) {
		const float tDirt =
			desire_detail::owSmoothstep( 0.0f, desire_detail::owMax( u.wearThresholdPackedDirt, kDesirePathEpsilon ), wear );
		dryTraction = desire_detail::owLerp( u.grassTraction, u.packedDirtTraction, tDirt );
	} else {
		const float tPath = desire_detail::owSmoothstep( u.wearThresholdPackedDirt, 1.0f, wear );
		dryTraction = desire_detail::owLerp( u.packedDirtTraction, u.wornPathTraction, tPath );
	}

	const float exposedSoil = desire_detail::owSmoothstep( 0.05f, desire_detail::owMax( u.wearThresholdPackedDirt, 0.1f ), wear );
	const float mudActivation = desire_detail::owSmoothstep(
		u.mudMoistureThreshold * 0.5f, desire_detail::owMin( 1.0f, u.mudMoistureThreshold + 0.35f ), moist );
	const float compactionDrainShield = desire_detail::owSmoothstep( u.wearThresholdPackedDirt, 1.0f, wear ) * 0.45f;
	const float effectiveMud = desire_detail::owSaturate( exposedSoil * mudActivation * ( 1.0f - compactionDrainShield ) );

	const float surfaceTraction = desire_detail::owLerp( dryTraction, p.mudTraction, effectiveMud );
	const float rutDrag = p.rutDragPenalty * rutNorm * ( 0.25f + 0.75f * moist );
	cell.tractionMultiplier = desire_detail::owClamp( surfaceTraction - rutDrag, 0.30f, 1.50f );
	return cell;
}

// ============================================================================
// Portable Pass 0: Apply Batch of Traversal Stamps to One Desire-Path Cell
//   Exact bit-consistent logic shared between CPU host and Metal 3.1 kernel
//   `desirePathApplyTraversals`.
// ============================================================================
ORRA_OW_NODISCARD inline DesirePathCellGpu
desirePathApplyTraversalBatch( DesirePathCellGpu cell, float cellCenterX, float cellCenterY,
							   ORRA_OW_DEV_PTR TraversalStampGpu* stamps, DesirePathUniforms u,
							   DesirePathPhysicsParams p ) ORRA_OW_NOEXCEPT {
	if ( ( u.flags & kDesirePathFlagEnabled ) == 0u || u.stampCount == 0u ) {
		return desirePathClassifySurfaceAndTraction( cell, u, p );
	}

	const float refWeight = desire_detail::owMax( u.referenceWeightKg, 1.0f );
	const float refSpeed = desire_detail::owMax( u.referenceSpeedMps, 0.1f );
	const float cellSizeM = ( u.gridDim > 0u ) ? ( u.worldSpanM / float( u.gridDim ) ) : 0.0f;
	const float halfCellM = 0.5f * cellSizeM;

	for ( uint32_t i = 0u; i < u.stampCount; ++i ) {
		const TraversalStampGpu st = stamps[i];
		if ( ( st.flags & kStampFlagActive ) == 0u || st.radiusM <= kDesirePathEpsilon ) {
			continue;
		}
		// Exact stamp-disk to cell-AABB distance: sub-cell boots (e.g. 0.2 m on a 4 m grid) always register
		// in the containing cell (and overlapping edge/corner cells) WITHOUT inflating into 8 m roads!
		const float dx = desire_detail::owAbs( cellCenterX - st.worldPosX );
		const float dy = desire_detail::owAbs( cellCenterY - st.worldPosY );
		const float ox = desire_detail::owMax( dx - halfCellM, 0.0f );
		const float oy = desire_detail::owMax( dy - halfCellM, 0.0f );
		const float r2 = st.radiusM * st.radiusM;
		const float dBox2 = ox * ox + oy * oy;
		if ( dBox2 >= r2 ) {
			continue;
		}

		const float q = desire_detail::owSaturate( desire_detail::owSqrt( dBox2 ) / st.radiusM );
		const float oneMinusQ = 1.0f - q;
		const float falloff = oneMinusQ * oneMinusQ * ( 1.0f + 2.0f * q );
		if ( falloff <= 0.0f ) {
			continue;
		}

		// Area-conserving (st.radiusM / effRadiusM)^2 attenuation for sub-cell footprints so small boots
		// deposit physically scaled wear relative to full-cell footprints while preserving single-step tracking.
		const float effRadiusM = desire_detail::owMax( st.radiusM, halfCellM );
		const float radiusRatio =
			desire_detail::owSaturate( st.radiusM / desire_detail::owMax( effRadiusM, kDesirePathEpsilon ) );
		const float areaScale = desire_detail::owClamp( radiusRatio * radiusRatio, 0.35f, 1.0f );

		const float kindWearMul = desire_detail::desirePathStampWearMultiplier( st.stampKind, p );
		const float kindRutMul = desire_detail::desirePathStampRutMultiplier( st.stampKind, p );

		float wNorm = desire_detail::owMax( 0.1f, st.agentWeightKg / refWeight );
		float vNorm = desire_detail::owMax( 0.1f, st.speedMps / refSpeed );
		float weightFactor = desire_detail::owPow( wNorm, 0.75f );
		float speedFactor = 0.65f + 0.35f * desire_detail::owMin( vNorm, 4.0f );

		if ( ( st.flags & kStampFlagSprinting ) != 0u ) {
			speedFactor *= 1.15f;
		}
		if ( ( st.flags & kStampFlagHeavyLoad ) != 0u ) {
			weightFactor *= 1.25f;
		}

		const float stampWet = desire_detail::owSaturate( st.wetness01 );
		const float updatedMoisture = desire_detail::owSaturate(
			cell.mudMoisture01 +
			stampWet * p.stampMoistureTransfer * falloff * areaScale * ( 1.0f - cell.mudMoisture01 ) );
		cell.mudMoisture01 = updatedMoisture;

		const float contactWet = desire_detail::owMax( updatedMoisture, stampWet );
		const float wetSoftening = 1.0f + 0.45f * contactWet;
		const float dWear =
			u.wearGain * kindWearMul * weightFactor * speedFactor * wetSoftening * falloff * areaScale;

		// Soft saturation preserves sensitivity across repeated footsteps while reaching full 1.0 compaction.
		const float prevWear = desire_detail::owSaturate( cell.traversalWear01 );
		cell.traversalWear01 = desire_detail::owSaturate( prevWear + dWear * ( 1.0f - 0.35f * prevWear ) );

		// Wet mud carves substantially deeper ruts than dry ground via mudRutAmplifier.
		const float mudRutFactor = 1.0f + u.mudRutAmplifier * contactWet;
		const float dRut = p.rutWearRatio * dWear * kindRutMul * mudRutFactor;
		cell.rutDepthM = desire_detail::owClamp( cell.rutDepthM + dRut, 0.0f, u.rutMaxDepthM );

		// Vegetation flattens and clears as traversal wear accumulates.
		const float wearVegCeiling = 1.0f - cell.traversalWear01;
		cell.vegetationRecovery01 = desire_detail::owSaturate( desire_detail::owMin( cell.vegetationRecovery01, wearVegCeiling ) );

		if ( falloff > 0.05f ) {
			cell.cumulativeSteps += 1u;
			cell.lastTouchedDay = u.currentDay;
		}
	}

	return desirePathClassifySurfaceAndTraction( cell, u, p );
}

// ============================================================================
// Portable Pass 1: Organic Multi-Day Regrowth, Rain/Drying & Traction Update
//   Exact bit-consistent logic shared between CPU host and Metal 3.1 kernel
//   `desirePathStepRegrowthAndTraction`.
//   - Lightly trampled grass recovers quickly over untraveled days.
//   - Deep compacted trails persist much longer via `compactedPersistenceFactor`.
//   - Moist soil accelerates organic vegetation regrowth.
// ============================================================================
ORRA_OW_NODISCARD inline DesirePathCellGpu
desirePathStepCellRegrowth( DesirePathCellGpu cell, DesirePathUniforms u,
							DesirePathPhysicsParams p ) ORRA_OW_NOEXCEPT {
	if ( ( u.flags & kDesirePathFlagEnabled ) == 0u ) {
		return desirePathClassifySurfaceAndTraction( cell, u, p );
	}

	const float dtDays = desire_detail::owMax( 0.0f, u.deltaDays );
	if ( dtDays <= 0.0f ) {
		return desirePathClassifySurfaceAndTraction( cell, u, p );
	}

	// 1. Soil moisture balance: exponential drying balanced by precipitation wetting.
	if ( ( u.flags & kDesirePathFlagEnableRainMud ) != 0u ) {
		const float dryDecay = desire_detail::owExp( -desire_detail::owMax( 0.0f, u.moistureDryRatePerDay ) * dtDays );
		const float driedMoisture = desire_detail::owSaturate( cell.mudMoisture01 ) * dryDecay;
		const float rainImpulse =
			desire_detail::owMax( 0.0f, u.rainRateMmHr ) * desire_detail::owMax( 0.0f, p.rainMoistureGain ) * dtDays;
		const float rainWetFraction = 1.0f - desire_detail::owExp( -rainImpulse );
		cell.mudMoisture01 = desire_detail::owSaturate( driedMoisture + rainWetFraction * ( 1.0f - driedMoisture ) );
	}

	// 2. Organic regrowth over untraveled days.
	if ( ( u.flags & kDesirePathFlagEnableRegrowth ) != 0u ) {
		const float ageDays = desire_detail::owMax( 0.0f, u.currentDay - cell.lastTouchedDay );
		if ( cell.cumulativeSteps == 0u && cell.traversalWear01 <= kDesirePathEpsilon ) {
			cell.traversalWear01 = 0.0f;
			cell.rutDepthM = 0.0f;
			cell.vegetationRecovery01 = 1.0f;
		} else if ( ageDays >= p.untraveledGraceDays ) {
			const float wear = desire_detail::owSaturate( cell.traversalWear01 );
			const float moist = desire_detail::owSaturate( cell.mudMoisture01 );
			const float moistureBoost = 1.0f + desire_detail::owMax( 0.0f, p.moistureRegrowthBoost ) * moist;

			float compactionResistance = 1.0f;
			if ( ( u.flags & kDesirePathFlagPreserveCompacted ) != 0u ) {
				compactionResistance =
					desire_detail::owMax( 0.05f, 1.0f - u.compactedPersistenceFactor * ( wear * wear ) );
			}

			const float baseRegrow = desire_detail::owMax( 0.0f, u.regrowthRatePerDay ) * dtDays;
			const float wearDecay = baseRegrow * moistureBoost * compactionResistance;
			const float nextWear = desire_detail::owSaturate( wear - wearDecay );
			cell.traversalWear01 = nextWear;

			const float rutDecay =
				baseRegrow * desire_detail::owMax( 0.0f, p.rutRecoveryRateScale ) * compactionResistance * u.rutMaxDepthM;
			cell.rutDepthM = desire_detail::owClamp( cell.rutDepthM - rutDecay, 0.0f, u.rutMaxDepthM );

			const float targetVeg = 1.0f - nextWear;
			const float vegGain = baseRegrow * desire_detail::owMax( 0.0f, p.vegRecoveryRateScale ) * moistureBoost;
			if ( cell.vegetationRecovery01 < targetVeg ) {
				cell.vegetationRecovery01 = desire_detail::owMin( targetVeg, cell.vegetationRecovery01 + vegGain );
			} else {
				cell.vegetationRecovery01 = targetVeg;
			}
		}
	}

	return desirePathClassifySurfaceAndTraction( cell, u, p );
}

} // namespace openworld
} // namespace world
} // namespace engine

#undef ORRA_OW_CONST
#undef ORRA_OW_INIT
#undef ORRA_OW_DEV_PTR
#undef ORRA_OW_NOEXCEPT
#undef ORRA_OW_NODISCARD

#endif // ORRA_ENGINE_WORLD_OPENWORLD_WORLD_DATA_LAYERS_OFPA_AND_DESIRE_PATHS_H_INCLUDED
