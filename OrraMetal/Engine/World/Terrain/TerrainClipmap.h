#pragma once
#ifndef ORRA_WORLD_TERRAIN_CLIPMAP_H
#define ORRA_WORLD_TERRAIN_CLIPMAP_H

// ============================================================================
// Decima Nested Clipmap Terrain Shared CPU/GPU Definitions
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z elevation, XY horizontal ground plane)
//  - World units in centimetres (100 cm = 1 m)
//  - Reversed-Z clip depth (near = 1.0, far = 0.0)
//  - Concentric power-of-two nested rings snapped to world-space integer grid
//    steps with exact skirtless T-junction vertex stitching (0.000 cm cracks).
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace world {
namespace terrain {

#ifdef __METAL_VERSION__
using TerrF2 = float2;
using TerrF3 = float3;
using TerrF4 = float4;
using TerrU2 = uint2;
using TerrU4 = uint4;
using TerrM4 = float4x4;
#define ORRA_TERR_CONST constant
#else
using TerrF2 = simd_float2;
using TerrF3 = simd_float3;
using TerrF4 = simd_float4;
using TerrU2 = simd_uint2;
using TerrU4 = simd_uint4;
using TerrM4 = simd_float4x4;
#define ORRA_TERR_CONST inline constexpr
#endif

ORRA_TERR_CONST uint32_t kClipmapRings = 6u;
ORRA_TERR_CONST uint32_t kRingGridSize = 64u;
ORRA_TERR_CONST uint32_t kRingVertsPerSide = kRingGridSize + 1u;				   // 65
ORRA_TERR_CONST uint32_t kRingVertexCount = kRingVertsPerSide * kRingVertsPerSide; // 4225
ORRA_TERR_CONST uint32_t kClipmapPatchCells = 8u;
ORRA_TERR_CONST uint32_t kClipmapPatchesPerSide = kRingGridSize / kClipmapPatchCells;			   // 8
ORRA_TERR_CONST uint32_t kClipmapPatchesPerRing = kClipmapPatchesPerSide * kClipmapPatchesPerSide; // 64
ORRA_TERR_CONST uint32_t kClipmapTotalPatches = kClipmapRings * kClipmapPatchesPerRing;			   // 384
ORRA_TERR_CONST uint32_t kClipmapSpdMaxMips = 5u; // Max fused mips per SPD pyramid dispatch in 16x16 SRAM

// Per-ring world-snapped transform and inner cutout bounds.
struct ClipmapRingGpu {
	// xy = lower-left world corner of vertex (0,0) in cm, z = cell stepCm, w = ring index (float)
	TerrF4 originStep;
	// xy = snapped world center in cm, z = morph start cells, w = hasOuterParent (1 if ring < 5 else 0)
	TerrF4 centerMorph;
	// x = holeMinX, y = holeMinY, z = holeMaxX, w = holeMaxY (inclusive interior cutout for ring > 0; 0 for
	// ring 0)
	TerrU4 holeBounds;
	// x = ringIndex, y = hasInnerHole (0 or 1), z = indexOffset, w = indexCount
	TerrU4 meta;
};
static_assert( sizeof( ClipmapRingGpu ) == 64, "ClipmapRingGpu layout mismatch" );

// Shared per-frame clipmap terrain parameters (heightfield, micro-displacement, deformation RT, shadows).
struct ClipmapFrameParams {
	TerrM4 viewProj;
	TerrF4 frustumPlanes[6]; // inward-facing normalized planes (xyz = normal, w = d) in cm
	TerrF4 cameraPosCm;		 // xyz = camera pos in cm, w = nearPlaneCm
	// xy = world origin of heightfield UV (0,0) in cm, zw = heightfield world span in cm
	TerrF4 heightOriginSpanCm;
	// x = heightScaleCm (multiplier on sampled texel), y = heightOffsetCm, z = globalMaxHeightCm, w =
	// texelSizeCm
	TerrF4 heightScaleMeta;
	// x = microAmpCm, y = microFreqInvCm (1/wavelengthCm), z = microFadeStartCm, w = microFadeEndCm
	TerrF4 microParams;
	// xy = rolling deformation window center in cm, z = window world extent in cm, w = deformEnabled (>0)
	TerrF4 deformWindowCm;
	// x = focalPixels (viewportHeight / (2 * tan(fovY/2))), y = targetPixelError, z = maxTessFactor, w =
	// roughnessWeight
	TerrF4 lodParams;
	// xyz = normalized sun/moon direction (Z-up), w = sunAngularRadiusRad (e.g. 0.0093 rad)
	TerrF4 sunDirRadius;
	// x = maxShadowDistCm, y = shadowBiasCm, z = heightMipCount, w = maxShadowSteps
	TerrF4 shadowParams;
	ClipmapRingGpu rings[kClipmapRings];
};
static_assert( sizeof( ClipmapFrameParams ) == 672, "ClipmapFrameParams layout mismatch" );

// Per-patch GPU LOD evaluation result (screen-space error + roughness + cull + tessellation).
struct ClipmapPatchLod {
	float screenErrorPx;
	float roughnessCm;
	float tessFactor;
	uint32_t visible; // 1 = visible, 0 = culled or inside inner ring cutout
	float minZCm;
	float maxZCm;
	uint32_t ringIndex;
	uint32_t patchIndex;
};
static_assert( sizeof( ClipmapPatchLod ) == 32, "ClipmapPatchLod layout mismatch" );

// Evaluated world-space terrain vertex record (for GPU verification / compute readback).
struct ClipmapEvaluatedVertex {
	TerrF4 worldPosMorph;	// xyz = world pos in cm (Z-up), w = stitch/geomorph factor [0..1]
	TerrF4 worldNormalRing; // xyz = unit normal (Z-up), w = ringIndex
	TerrF4
		surfaceWetness; // x = deformationHeightCm, y = wetness [0..1], z = compaction [0..1], w = microDispCm
};
static_assert( sizeof( ClipmapEvaluatedVertex ) == 48, "ClipmapEvaluatedVertex layout mismatch" );

// Rolling local mass-conserving footprint / snow / mud deformation stamp.
struct DeformationStamp {
	// xy = world position in cm, zw = normalized forward foot/wheel direction XY
	TerrF4 posDirCm;
	// x = halfLengthCm, y = halfWidthCm, z = depthCm (positive value depresses terrain),
	// w = rimHeightCm (<= 0 auto-solves exact mass-conserving berm height = 0.56 * depthCm!)
	TerrF4 shapeCm;
	// x = wetnessDeposit [0..1], y = compactionDeposit [0..1], zw = reserved
	TerrF4 wetnessMeta;
};
static_assert( sizeof( DeformationStamp ) == 48, "DeformationStamp layout mismatch" );

// Query point for batched long-distance hierarchical min-max heightfield shadow raymarching.
struct HeightfieldShadowQuery {
	TerrF4 worldPosCm; // xyz = surface world position in cm, w = extra normal Z bias in cm
};
static_assert( sizeof( HeightfieldShadowQuery ) == 16, "HeightfieldShadowQuery layout mismatch" );

// Result of batched heightfield shadow raymarch including step-count telemetry.
struct HeightfieldShadowResult {
	float visibility; // [0..1] soft penumbra visibility
	uint32_t steps;	  // hierarchical min-max pyramid steps taken
	float minClearance;
	float reserved;
};
static_assert( sizeof( HeightfieldShadowResult ) == 16, "HeightfieldShadowResult layout mismatch" );

// Exact mass-conservation rim height ratio for elliptical paraboloid bowl (r in [0,1])
// into sinusoidal outer berm (r in [1, 1.55]): H_rim / D = pi / (4 * 0.55 * 2.55) = 0.56000.
ORRA_TERR_CONST float kDeformMassConservingRimRatio = 0.56000f;
ORRA_TERR_CONST float kDeformMmToCm = 0.1f;
ORRA_TERR_CONST float kDeformWetnessPerMm = 1.25f;

// Portable scalar helpers.
inline float clipmapClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float clipmapSaturate( float x ) {
	return clipmapClamp( x, 0.0f, 1.0f );
}

// Maps poroelastic squeezed surface water film thickness (mm) to normalized terrain wetness [0..1].
inline float clipmapWaterMmToWetness01( float squeezedWaterMm ) {
	if ( squeezedWaterMm <= 0.0f )
		return 0.0f;
#ifdef __METAL_VERSION__
	return clipmapSaturate( 1.0f - exp( -squeezedWaterMm * kDeformWetnessPerMm ) );
#else
	return clipmapSaturate( 1.0f - std::exp( -squeezedWaterMm * kDeformWetnessPerMm ) );
#endif
}

inline float clipmapSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( denom > 1e-7f || denom < -1e-7f ) ? clipmapSaturate( ( x - e0 ) / denom ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

// World-space snap spacing for ring L: equals 2 * stepCm(L) == stepCm(L+1),
// guaranteeing ring L's outer perimeter lies strictly on ring L+1's coarse grid lines.
inline float clipmapRingStepCm( float baseStepCm, uint32_t ringIdx ) {
	return baseStepCm * float( 1u << ringIdx );
}

inline float clipmapRingSnapCm( float baseStepCm, uint32_t ringIdx ) {
	return 2.0f * clipmapRingStepCm( baseStepCm, ringIdx );
}

#undef ORRA_TERR_CONST

} // namespace terrain
} // namespace world
} // namespace engine

#endif // ORRA_WORLD_TERRAIN_CLIPMAP_H
