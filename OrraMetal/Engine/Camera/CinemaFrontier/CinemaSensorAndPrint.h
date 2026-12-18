#pragma once
#ifndef ORRA_CINEMA_FRONTIER_SENSOR_AND_PRINT_H_INCLUDED
#define ORRA_CINEMA_FRONTIER_SENSOR_AND_PRINT_H_INCLUDED

// ============================================================================
// Shared C++20 / Metal Shading Language (MSL) ABI for Dual-Gain Cinema Sensor,
// Sensor Micro-Textures, Hasselblad Natural Color Solution (HNCS), Leaf/Rotary
// Shutter, True Two-Stage Negative -> DIR -> Push/Pull -> Bleach Bypass ->
// Contact Print Photochemical Pipeline, Dual-Layer Spectral Halation,
// Format-Accurate Silver-Halide Grain & Live DP Assist Overlays
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CS_FLOAT2 float2
#define ORRA_CS_FLOAT3 float3
#define ORRA_CS_FLOAT4 float4
#define ORRA_CS_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_CS_FLOAT2 simd_float2
#define ORRA_CS_FLOAT3 simd_float3
#define ORRA_CS_FLOAT4 simd_float4
#define ORRA_CS_CONST inline constexpr
#endif

namespace engine {
namespace camera {
namespace cinema_frontier {

#ifndef __METAL_VERSION__
ORRA_CS_CONST float kSensorPi = 3.14159265358979323846f;
ORRA_CS_CONST float kSensorLog10Of2 = 0.3010299956639812f;
#endif

enum CinemaSensorSpecialization : uint32_t {
	kCinemaSensorDp = 28u,
	kCinemaFilmOnly = 29u,
	kCinemaLensFlags = 30u,
	kCinemaSensorFlags = 31u
};

enum CinemaSensorFeatureFlags : uint32_t {
	kSensorFlagShotAndReadNoise = 1u << 0u,
	kSensorFlagDualGain = 1u << 1u,
	kSensorFlagPrnu = 1u << 2u,
	kSensorFlagSensorTexture = 1u << 3u,
	kSensorFlagHncs = 1u << 4u,
	kSensorFlagPhotochemicalPrint = 1u << 5u,
	kSensorFlagDualLayerHalation = 1u << 6u,
	kSensorFlagSilverHalideGrain = 1u << 7u,
	kSensorFlagMonochromeStock = 1u << 8u,
	kSensorFlagAspectMatte = 1u << 9u,
	kSensorFlagDpAssistOverlay = 1u << 10u,
	kSensorFlagRollingShutterSkew = 1u << 11u,
	kSensorFlagMicroContrast = 1u << 12u,
};

enum SensorTextureId : uint32_t {
	kSensorTexK445_Default = 0u,
	kSensorTexP429_Nostalgic = 1u,
	kSensorTexG522_Shadow = 2u,
	kSensorTexF568_Deep = 3u,
};

enum CinemaColorPipelineMode : uint32_t {
	kColorPipelineLinearBypass = 0u,
	kColorPipelineHncs = 1u,			   // Hasselblad Natural Color Solution (chromaticity-locked)
	kColorPipelineNegativeToPrint = 2u,	   // True 2-stage Negative -> DIR -> Bleach Bypass -> Print
	kColorPipelineArriRevealDualGain = 3u, // ARRI 17-stop LogC4 -> Display Reveal shoulder
};

enum CinemaShutterType : uint32_t {
	kShutterLeaf = 0u,		// Zero rolling-shutter skew (central lens leaf shutter)
	kShutterRotary180 = 1u, // Mechanical 180-deg cinema mirror shutter
	kShutterElectronicRolling = 2u,
};

enum DpAssistOverlayMode : uint32_t {
	kDpOverlayOff = 0u,
	kDpOverlayFalseColorIre = 1u,
	kDpOverlayZebra70 = 2u,
	kDpOverlayZebra95 = 3u,
	kDpOverlayFocusPeaking = 4u,
};

// Dispatch uniforms for 1/8-res Dual-Layer (Red + Green) Film-Base Halation Extract (32 B)
struct CinemaHalationExtractUniforms {
	uint32_t srcWidth;
	uint32_t srcHeight;
	uint32_t dstWidth;
	uint32_t dstHeight;

	float exposureGain;
	float halationThreshold;
	float redStrength;
	float greenStrength;
};
static_assert( sizeof( CinemaHalationExtractUniforms ) == 32u,
			   "CinemaHalationExtractUniforms ABI must be 32 bytes" );

// Main GPU uniform block for CinemaSensorAndPrint & Combined 4K Composite (384 B = 3 cache lines)
struct CinemaSensorAndPrintUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t frameIndex;
	uint32_t activeFlags;

	uint32_t colorPipelineMode;
	uint32_t sensorTextureId;
	uint32_t dpOverlayMode;
	uint32_t shutterType;

	// x = fullWellCapacityE, y = lowGainReadNoiseE (HCG shadows), z = highGainReadNoiseE (LCG), w =
	// crossoverLin
	ORRA_CS_FLOAT4 sensorNoise0;
	// x = prnuSigma, y = rollingSkewV, z = exposureGain, w = rollingSkewU
	ORRA_CS_FLOAT4 sensorNoise1;
	// xyz = 1e6 / electrons per unit signal after QE and gain, w = microContrastDelta (microContrast - 1.0)
	ORRA_CS_FLOAT4 sensorQeAndTex;
	// x = texShadowGrainMult, y = texHighlightGrainMult, z = texShadowLift, w = texWarmthShift
	ORRA_CS_FLOAT4 textureGrainParams;

	// x = hncsWhitePoint, y = hncsShoulderPower, z = hncsDesatRate, w = hncsToeStrength
	ORRA_CS_FLOAT4 hncsParams0;
	// xyz = HNCS calibrated matrix row 0, w = hncsMix
	ORRA_CS_FLOAT4 hncsMatRow0;
	// xyz = HNCS calibrated matrix row 1, w = edrHeadroom
	ORRA_CS_FLOAT4 hncsMatRow1;
	// xyz = HNCS calibrated matrix row 2, w = noiseSeedSalt
	ORRA_CS_FLOAT4 hncsMatRow2;

	// Negative Stock H&D Curve: xyz = 4 * adjusted gamma / negative density span, w = negDmin
	ORRA_CS_FLOAT4 negCurve0;
	// xyz = negDmaxRgb - negDmin, w = negMidLog10E
	ORRA_CS_FLOAT4 negCurve1;
	// xy = 2.5 times stock toe and shoulder softness, z = pushPullExposureGain, w = bleachBypassMix
	ORRA_CS_FLOAT4 negCurve2;

	// 3x3 DIR (Developer Inhibitor Releasing) Dye-Coupler Inter-Image Matrix (rows sum to 1.0)
	// w channels pack bleach bypass & print exposure timing
	ORRA_CS_FLOAT4 dirMatRow0; // w = bleachContrastBoost
	ORRA_CS_FLOAT4 dirMatRow1; // w = bleachDesatStrength
	ORRA_CS_FLOAT4 dirMatRow2; // w = printExposureOffsetLog10

	// Contact Print Stock H&D Curve: xyz = 4 * print gamma / density span, w = printDmin
	ORRA_CS_FLOAT4 printCurve0;
	// xyz = printDmaxRgb - printDmin, w = printMidDensityPivot
	ORRA_CS_FLOAT4 printCurve1;
	// xyz = printWhiteBalanceTintRgb, w = 2.5 times print toe softness
	ORRA_CS_FLOAT4 printTintAndToe;

	// xyz = B&W panchromatic spectral weights, w = silverHalideGrainAmplitude (format-scaled!)
	ORRA_CS_FLOAT4 monoWeightsAndGrain;
	// x = reciprocal grain clump size in pixels, y = grainMidtonePeak, z = halationRedStr, w = halationGreenStr
	ORRA_CS_FLOAT4 grainAndHalation0;
	// x = halationThreshold, y = algebraic print midpoint offset, z = halationGreenRadiusPx, w =
	// grainChromaRatio
	ORRA_CS_FLOAT4 halationParams1;

	// Aspect matte safe-frame normalized rect: (minU, minV, maxU, maxV)
	ORRA_CS_FLOAT4 aspectMatteRect;
	// x = matteOpacity (0..1), y = zebraLowIre, z = zebraHighIre, w = focusPeakingGain
	ORRA_CS_FLOAT4 dpAssistParams;
};
static_assert( sizeof( CinemaSensorAndPrintUniforms ) == 384u,
			   "CinemaSensorAndPrintUniforms ABI must be 384 bytes" );

} // namespace cinema_frontier
} // namespace camera
} // namespace engine

#undef ORRA_CS_FLOAT2
#undef ORRA_CS_FLOAT3
#undef ORRA_CS_FLOAT4
#undef ORRA_CS_CONST

#endif // ORRA_CINEMA_FRONTIER_SENSOR_AND_PRINT_H_INCLUDED
