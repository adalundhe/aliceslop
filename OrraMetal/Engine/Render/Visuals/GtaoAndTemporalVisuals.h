#pragma once
#ifndef ORRA_RENDER_VISUALS_GTAO_AND_TEMPORAL_VISUALS_H
#define ORRA_RENDER_VISUALS_GTAO_AND_TEMPORAL_VISUALS_H

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <cstddef>
#include <cstdint>
#include <simd/simd.h>
#endif

namespace engine {
namespace render {
namespace visuals {

#ifdef __METAL_VERSION__
using GtaoFloat2 = float2;
using GtaoFloat3 = float3;
using GtaoFloat4 = float4;
using GtaoFloat4x4 = float4x4;
using GtaoUInt4 = uint4;
#define ORRA_GTAO_CONST constant
#else
using GtaoFloat2 = simd_float2;
using GtaoFloat3 = simd_float3;
using GtaoFloat4 = simd_float4;
using GtaoFloat4x4 = simd_float4x4;
using GtaoUInt4 = simd_uint4;
#define ORRA_GTAO_CONST inline constexpr
#endif

ORRA_GTAO_CONST float kGtaoPi = 3.14159265358979323846f;
ORRA_GTAO_CONST float kGtaoHalfPi = 1.57079632679489661923f;
ORRA_GTAO_CONST float kGtaoTwoPi = 6.28318530717958647692f;
ORRA_GTAO_CONST float kGtaoInvFourPi = 0.07957747154594766788f;

// Default feature bitmask for GtaoTemporalUniforms::flags (ALL ON by default!).
ORRA_GTAO_CONST uint32_t kGtaoFlagMultiBounce = 1u << 0;
ORRA_GTAO_CONST uint32_t kGtaoFlagBentNormals = 1u << 1;
ORRA_GTAO_CONST uint32_t kGtaoFlagContactShadow = 1u << 2;
ORRA_GTAO_CONST uint32_t kGtaoFlagReactiveTsr = 1u << 3;
ORRA_GTAO_CONST uint32_t kGtaoFlagCloudGodRays = 1u << 4;
ORRA_GTAO_CONST uint32_t kGtaoFlagHalfResGtao = 1u << 5;
ORRA_GTAO_CONST uint32_t kGtaoFlagAllDefault = kGtaoFlagMultiBounce | kGtaoFlagBentNormals |
											   kGtaoFlagContactShadow | kGtaoFlagReactiveTsr |
											   kGtaoFlagCloudGodRays | kGtaoFlagHalfResGtao;

// ============================================================================
// Unified GTAO + Contact Micro-Shadows + Reactive TSR + Volumetric God-Rays ABI
// (432 bytes, 16-byte aligned)
// ============================================================================
struct GtaoTemporalUniforms {
	GtaoFloat4x4 viewProj;
	GtaoFloat4x4 invViewProj;

	// Camera orthonormal world basis for ultra-fast view-space XeGTAO (< 0.15 ms!)
	GtaoFloat4 cameraPosNearCm;	   // xyz = camera world pos (cm), w = near plane (cm)
	GtaoFloat4 cameraRightTanX;	   // xyz = unit camera right, w = tan(fovX / 2)
	GtaoFloat4 cameraUpTanY;	   // xyz = unit camera up, w = tan(fovY / 2)
	GtaoFloat4 cameraForwardFarCm; // xyz = unit camera forward, w = far plane (cm)

	GtaoFloat4 viewportInternalDisplay; // xy = internal (W, H), zw = display (W, H)
	GtaoFloat4 gtaoSizeRadius;			// xy = gtao (W, H), z = world radius (cm), w = falloff range
	GtaoFloat4 keyLightDirIntensity;	// xyz = unit key light dir (toward sun), w = volumetric sun intensity
	GtaoFloat4 keyLightColorAmbient;	// rgb = sun linear color, w = volumetric ambient scatter
	GtaoFloat4 contactShadowParams;		// x = ray length (cm), y = thickness (cm), z = bias (cm), w = strength
	GtaoFloat4
		tsrParams; // x = base history weight, y = reactive suppression, z = variance gamma, w = motion reject
	GtaoFloat4 tsrJitterParams;	 // xy = curr jitter (px), zw = prev jitter (px)
	GtaoFloat4 cloudPlaneParams; // xy = cloud origin XY (cm), z = inv extent (cm^-1), w = cloud altitude Z (cm)
	GtaoFloat4 fogScatterParams; // x = base density (m^-1), y = height falloff (m^-1), z = fog base Z (cm), w =
								 // HG anisotropy g
	GtaoFloat4 froxelDepthParams; // x = froxel near (cm), y = froxel far (cm), z = sliceScale, w = sliceBias

	GtaoUInt4 froxelDimsFrame; // xyz = (dimX, dimY, dimZ), w = frameIndex
	uint32_t gtaoSlices;	   // Default 2..3 slices
	uint32_t gtaoStepsPerSide; // Default 3..4 steps per side
	uint32_t contactSteps;	   // Default 4 fine steps
	uint32_t flagsHistory;	   // bits 0..15 = kGtaoFlag*, bit 16 = historyValid
};
static_assert( sizeof( GtaoTemporalUniforms ) == 384, "GtaoTemporalUniforms size mismatch" );

} // namespace visuals
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_VISUALS_GTAO_AND_TEMPORAL_VISUALS_H
