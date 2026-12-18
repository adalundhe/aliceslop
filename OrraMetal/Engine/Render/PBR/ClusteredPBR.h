#pragma once
#ifndef ORRA_RENDER_CLUSTERED_PBR_H_INCLUDED
#define ORRA_RENDER_CLUSTERED_PBR_H_INCLUDED

// ============================================================================
// 3D Froxel Clustered Multi-Light PBR + Hardware Ray-Traced Shadows ABI
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z up, +X forward, centimetre units)
//  - View space: +X right, +Y up, +Z forward (viewZ > 0 in front of camera)
//  - Reversed-Z NDC depth: near = 1.0, far = 0.0
//  - 16 x 9 x 24 = 3,456 logarithmic-Z froxel clusters
//  - Up to 1,024 dynamic point / spot / sphere-area lights per frame
//  - Kulla-Conty energy-conserving multi-scattering GGX + Frostbite Burley
//    diffuse + dielectric clearcoat + Charlie fabric sheen
// ============================================================================

#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Microfacet.h"
#endif

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PBR_FLOAT2 float2
#define ORRA_PBR_FLOAT3 float3
#define ORRA_PBR_FLOAT4 float4
#define ORRA_PBR_UINT4 uint4
#define ORRA_PBR_FLOAT4X4 float4x4
#define ORRA_PBR_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_PBR_FLOAT2 simd_float2
#define ORRA_PBR_FLOAT3 simd_float3
#define ORRA_PBR_FLOAT4 simd_float4
#define ORRA_PBR_UINT4 simd_uint4
#define ORRA_PBR_FLOAT4X4 simd_float4x4
#define ORRA_PBR_CONST inline constexpr
#endif

namespace engine {
namespace render {
namespace pbr {

ORRA_PBR_CONST uint32_t kClusterDimX = 16u;
ORRA_PBR_CONST uint32_t kClusterDimY = 9u;
ORRA_PBR_CONST uint32_t kClusterDimZ = 24u;
ORRA_PBR_CONST uint32_t kClusterTotalCount = kClusterDimX * kClusterDimY * kClusterDimZ; // 3,456
ORRA_PBR_CONST uint32_t kClusterMaxLights = 1024u;
ORRA_PBR_CONST uint32_t kClusterMaxLightsPerCluster = 128u;
ORRA_PBR_CONST uint32_t kClusterMaxLightIndices = kClusterTotalCount * 64u; // 221,184 indices
#ifndef __METAL_VERSION__
static_assert( ( kClusterMaxLightsPerCluster % 32u ) == 0u,
			   "kClusterMaxLightsPerCluster must be a multiple of 32" );
#endif

ORRA_PBR_CONST float kPbrPi = 3.14159265358979323846f;
ORRA_PBR_CONST float kPbrInvPi = 0.31830988618379067154f;

enum ClusterLightType : uint32_t {
	kClusterLightPoint = 0u,
	kClusterLightSpot = 1u,
	kClusterLightAreaSphere = 2u,
};

enum ClusterPbrFuncConst : uint32_t {
	kClusterConstUseVoxelGI = 0u,
	kClusterConstUseRayShadows = 1u,
};

enum ClusterPbrFlags : uint32_t {
	kClusterFlagNone = 0u,
	kClusterFlagUseVoxelGI = 1u << 0u,
	kClusterFlagUseRayShadows = 1u << 1u,
};

// Dynamic point / spot / sphere-area light in world centimetres (64 bytes).
// Intensity is physically calibrated in candela (cd = lm / sr); distances are
// converted to metres internally for inverse-square falloff with smooth windowing.
struct ClusterLight {
	ORRA_PBR_FLOAT4 posRadiusCm;	// xyz = world position (cm), w = influence radius (cm)
	ORRA_PBR_FLOAT4 colorIntensity; // rgb = linear color, w = luminous intensity (cd)
	ORRA_PBR_FLOAT4 dirCosOuter;	// xyz = unit spot axis (pointing from light), w = cos(outerAngle)
	ORRA_PBR_FLOAT4 spotAreaParams; // x = cos(innerAngle), y = sphereRadiusCm, z = float(type), w = shadowFlag
};
static_assert( sizeof( ClusterLight ) == 64, "ClusterLight ABI must be 64 bytes" );

// Pre-transformed view-space light culling proxy (32 bytes).
struct ClusterLightView {
	ORRA_PBR_FLOAT4 viewPosRadiusCm; // xyz = view-space position (cm), w = radius (cm)
	ORRA_PBR_FLOAT4 viewDirCosOuter; // xyz = view-space spot axis, w = cos(outerAngle)
};
static_assert( sizeof( ClusterLightView ) == 32, "ClusterLightView ABI must be 32 bytes" );

// Tight view-space cluster froxel AABB (32 bytes).
struct ClusterAabb {
	ORRA_PBR_FLOAT4 minViewCm; // xyz = view min (cm), w = zNearSliceCm
	ORRA_PBR_FLOAT4 maxViewCm; // xyz = view max (cm), w = zFarSliceCm
};
static_assert( sizeof( ClusterAabb ) == 32, "ClusterAabb ABI must be 32 bytes" );

// Per-cluster slice inside compacted global light index buffer (8 bytes).
struct ClusterRange {
	uint32_t offset;
	uint32_t count;
};
static_assert( sizeof( ClusterRange ) == 8, "ClusterRange ABI must be 8 bytes" );

// Frame uniforms for cluster AABB build, light culling, and PBR shading (384 bytes).
struct ClusteredPbrUniforms {
	ORRA_PBR_FLOAT4X4 viewMat;
	ORRA_PBR_FLOAT4X4 projMat;
	ORRA_PBR_FLOAT4X4 invProjMat;
	ORRA_PBR_FLOAT4X4 invViewProjMat;

	ORRA_PBR_FLOAT4 cameraPosNearCm;	  // xyz = camera world pos (cm), w = nearCm
	ORRA_PBR_FLOAT4 clusterSliceParams;	  // x = farCm, y = sliceScale, z = sliceBias, w = exposure
	ORRA_PBR_FLOAT4 sunDirIntensity;	  // xyz = unit dir toward sun/moon, w = direct illuminance
	ORRA_PBR_FLOAT4 sunColorGiWeight;	  // rgb = sun linear RGB, w = voxel GI weight
	ORRA_PBR_FLOAT4 ambientSkyGround;	  // rgb = fallback ambient sky color, w = ambient intensity
	ORRA_PBR_FLOAT4 voxelGiOriginInvSpan; // xyz = 3D GI volume min corner (cm), w = 1/span (cm^-1)

	ORRA_PBR_UINT4 gridDimsLightCount; // x = 16, y = 9, z = 24, w = activeLightCount
	ORRA_PBR_UINT4 viewportMaxIndices; // x = width, y = height, z = maxLightIndices, w = flags
};
static_assert( sizeof( ClusteredPbrUniforms ) == 384, "ClusteredPbrUniforms ABI must be 384 bytes" );

// Atomic GPU telemetry counters for light clustering verification (16 bytes).
// `overflowCount` records BOTH per-cluster truncations (> kClusterMaxLightsPerCluster)
// and global compacted light-index buffer overflows (zero silent drops!).
struct ClusteredPbrStats {
	uint32_t totalAssignedIndices;
	uint32_t maxLightsInAnyCluster;
	uint32_t nonEmptyClusters;
	uint32_t overflowCount;
};
static_assert( sizeof( ClusteredPbrStats ) == 16, "ClusteredPbrStats ABI must be 16 bytes" );

} // namespace pbr
} // namespace render
} // namespace engine

#undef ORRA_PBR_FLOAT2
#undef ORRA_PBR_FLOAT3
#undef ORRA_PBR_FLOAT4
#undef ORRA_PBR_UINT4
#undef ORRA_PBR_FLOAT4X4
#undef ORRA_PBR_CONST

#endif // ORRA_RENDER_CLUSTERED_PBR_H_INCLUDED
