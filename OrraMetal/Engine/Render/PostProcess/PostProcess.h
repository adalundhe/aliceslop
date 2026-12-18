#pragma once
#ifndef ORRA_RENDER_POST_PROCESS_H_INCLUDED
#define ORRA_RENDER_POST_PROCESS_H_INCLUDED

// ============================================================================
// Physically Based HDR / EDR Post-Processing & Froxel Volumetric Fog ABI
//
// Stack stages:
//  1. 3D Exponential-Depth Froxel Volumetric Fog (160 x 90 x 64):
//     Henyey-Greenstein phase + directional & local lights + analytical
//     front-to-back Beer-Lambert transmittance integration.
//  2. 256-Bin Log2 Luminance Histogram Auto-Exposure:
//     Threadgroup SRAM reduction (1 KiB SRAM, 1 global atomic/bin/TG) +
//     percentile-trimmed temporal eye adaptation (EV100).
//  3. Energy-Conserving Dual-Kawase / Karis-Average Firefly-Free Bloom:
//     6-mip half-res pyramid with Karis-weighted mip 0 + 9-tap tent upsample.
//  4. Physically Based Circular Bokeh DoF + Per-Pixel Velocity Motion Blur +
//     AgX (Sobotka inset/outset) & ACES 2.0 Tone Mapping + Display P3 / Apple
//     XDR EDR Headroom + 3D Grading LUT Composite.
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_PP_FLOAT2 float2
#define ORRA_PP_FLOAT3 float3
#define ORRA_PP_FLOAT4 float4
#define ORRA_PP_UINT4 uint4
#define ORRA_PP_FLOAT4X4 float4x4
#define ORRA_PP_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_PP_FLOAT2 simd_float2
#define ORRA_PP_FLOAT3 simd_float3
#define ORRA_PP_FLOAT4 simd_float4
#define ORRA_PP_UINT4 simd_uint4
#define ORRA_PP_FLOAT4X4 simd_float4x4
#define ORRA_PP_CONST inline constexpr
#endif

namespace engine {
namespace render {
namespace post {

ORRA_PP_CONST uint32_t kFogFroxelW = 160u;
ORRA_PP_CONST uint32_t kFogFroxelH = 90u;
ORRA_PP_CONST uint32_t kFogFroxelD = 64u;
ORRA_PP_CONST uint32_t kFogMaxLocalLights = 128u;
ORRA_PP_CONST uint32_t kHistogramBins = 256u;
ORRA_PP_CONST uint32_t kBloomMaxMips = 6u;
ORRA_PP_CONST uint32_t kGradingLutDim = 32u;

ORRA_PP_CONST float kPostPi = 3.14159265358979323846f;

enum ToneMapperMode : uint32_t {
	kToneMapperAgX = 0u,
	kToneMapperACES2 = 1u,
};

enum OutputColorSpace : uint32_t {
	kColorSpaceRec709Sdr = 0u,
	kColorSpaceDisplayP3Sdr = 1u,
	kColorSpaceDisplayP3Edr = 2u,
};

// Lightweight local point light packet for volumetric fog injection (32 bytes).
struct FogLocalLight {
	ORRA_PP_FLOAT4 posRadiusCm;	   // xyz = world position (cm), w = influence radius (cm)
	ORRA_PP_FLOAT4 colorIntensity; // rgb = linear color, w = luminous intensity (cd)
};
static_assert( sizeof( FogLocalLight ) == 32, "FogLocalLight ABI must be 32 bytes" );

// Froxel Volumetric Fog Uniforms (240 bytes).
struct FroxelFogUniforms {
	ORRA_PP_FLOAT4X4 invViewProj;
	ORRA_PP_FLOAT4X4 viewMat;

	ORRA_PP_FLOAT4 cameraPosNearCm;		// xyz = camera world pos (cm), w = fogNearCm
	ORRA_PP_FLOAT4 fogParams;			// x = fogFarCm, y = baseDensity (m^-1), z = heightFalloff (m^-1), w = g
	ORRA_PP_FLOAT4 fogAlbedoHeightBase; // rgb = single-scatter albedo, w = heightBaseCm
	ORRA_PP_FLOAT4 sunDirIntensity;		// xyz = unit dir toward sun, w = sun illuminance
	ORRA_PP_FLOAT4 sunColorAmbient;		// rgb = sun linear color, w = ambient in-scatter radiance
	ORRA_PP_UINT4 froxelDimsLightCount; // x = 160, y = 90, z = 64, w = localLightCount
	ORRA_PP_FLOAT4 sliceParams;			// x = fogNearCm, y = far/near ratio, z = timeSec, w = noiseAmp
};
static_assert( sizeof( FroxelFogUniforms ) == 240, "FroxelFogUniforms ABI must be 240 bytes" );

// Luminance Histogram & Temporal Auto-Exposure Uniforms (64 bytes).
struct ExposureUniforms {
	float minLog2Lum;
	float maxLog2Lum;
	float invLog2Range;
	float deltaTimeSec;

	float adaptSpeedUp;
	float adaptSpeedDown;
	float keyValue;
	float exposureBiasEV;

	float minEV100;
	float maxEV100;
	float lowPercentile;
	float highPercentile;

	uint32_t width;
	uint32_t height;
	uint32_t resetHistory;
	uint32_t pad0;
};
static_assert( sizeof( ExposureUniforms ) == 64, "ExposureUniforms ABI must be 64 bytes" );

// Persistent GPU Auto-Exposure State (32 bytes).
struct ExposureState {
	float adaptedLum;
	float ev100;
	float exposureScale;
	float avgLog2Lum;

	uint32_t totalPixels;
	uint32_t nonZeroPixels;
	uint32_t pad0;
	uint32_t pad1;
};
static_assert( sizeof( ExposureState ) == 32, "ExposureState ABI must be 32 bytes" );

// Dual-Kawase / Karis Bloom Pass Uniforms (32 bytes).
struct BloomUniforms {
	ORRA_PP_FLOAT2 invSrcSize;
	float threshold;
	float softKnee;

	float filterRadius;
	float intensity;
	uint32_t dstWidth;
	uint32_t dstHeight;
};
static_assert( sizeof( BloomUniforms ) == 32, "BloomUniforms ABI must be 32 bytes" );

// Full Post-Composite Uniforms (96 bytes).
struct PostCompositeUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t toneMapperMode; // ToneMapperMode (0=AgX, 1=ACES2)
	uint32_t colorSpaceMode; // OutputColorSpace (0=Rec709 SDR, 1=DisplayP3 SDR, 2=DisplayP3 EDR)

	float edrHeadroom; // 1.0 for SDR, >1.0 (e.g. 2.0..8.0) on Apple XDR displays
	float bloomIntensity;
	float lutStrength;
	float vignetteStrength;

	float dofFocusDistCm;
	float dofApertureFStop;
	float dofFocalLengthMm;
	float dofSensorWidthMm;

	float dofMaxCoCPx;
	float motionBlurScale;
	float nearPlaneCm;
	float farPlaneCm;

	float fogNearCm;
	float fogFarCm;
	float fogEnable;
	float exposureOverride; // > 0 overrides GPU ExposureState for deterministic tests

	ORRA_PP_FLOAT4 froxelDimsCa; // xyz = froxelW, H, D; w = chromaticAberration
};
static_assert( sizeof( PostCompositeUniforms ) == 96, "PostCompositeUniforms ABI must be 96 bytes" );

} // namespace post
} // namespace render
} // namespace engine

#undef ORRA_PP_FLOAT2
#undef ORRA_PP_FLOAT3
#undef ORRA_PP_FLOAT4
#undef ORRA_PP_UINT4
#undef ORRA_PP_FLOAT4X4
#undef ORRA_PP_CONST

#endif // ORRA_RENDER_POST_PROCESS_H_INCLUDED
