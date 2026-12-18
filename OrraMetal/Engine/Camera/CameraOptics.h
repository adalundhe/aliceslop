#pragma once
#ifndef ORRA_CAMERA_OPTICS_H_INCLUDED
#define ORRA_CAMERA_OPTICS_H_INCLUDED

// ============================================================================
// Shared C++20 / Metal Shading Language (MSL) ABI for OrraMetal Cinema Camera
// Physical Optics, Matte-Box Optical Filters & Photochemical Film Emulation
// ============================================================================

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_CAM_FLOAT2 float2
#define ORRA_CAM_FLOAT3 float3
#define ORRA_CAM_FLOAT4 float4
#define ORRA_CAM_UINT4 uint4
#define ORRA_CAM_CONST constant
#else
#include <cstdint>
#include <simd/simd.h>
#define ORRA_CAM_FLOAT2 simd_float2
#define ORRA_CAM_FLOAT3 simd_float3
#define ORRA_CAM_FLOAT4 simd_float4
#define ORRA_CAM_UINT4 simd_uint4
#define ORRA_CAM_CONST inline constexpr
#endif

namespace engine {
namespace camera {

ORRA_CAM_CONST float kOpticsPi = 3.14159265358979323846f;
#ifndef __METAL_VERSION__
ORRA_CAM_CONST float kOpticsLog10Of2 = 0.3010299956639812f;
#endif

enum CameraSpecialization : uint32_t {
	kCameraSpecializeExtendedModes = 26u,
	kCameraSpecializeCinemaLayers = 27u
};

// SIMD-coherent uniform feature bitmask (zero divergence on Apple Silicon GPU)
enum OpticsActiveFlags : uint32_t {
	kOpticsFlagDistortion = 1u << 0u,
	kOpticsFlagChromaticAberration = 1u << 1u,
	kOpticsFlagDof = 1u << 2u,
	kOpticsFlagSplitDiopter = 1u << 3u,
	kOpticsFlagGraduatedNd = 1u << 4u,
	kOpticsFlagPolarizer = 1u << 5u,
	kOpticsFlagColorGel = 1u << 6u,
	kOpticsFlagIrUv = 1u << 7u,
	kOpticsFlagDiffusion = 1u << 8u,
	kOpticsFlagStreakStar = 1u << 9u,
	kOpticsFlagHalation = 1u << 10u,
	kOpticsFlagFilmStock = 1u << 11u,
	kOpticsFlagFilmGrain = 1u << 12u,
	kOpticsFlagVignette = 1u << 13u,
	kOpticsFlagInfiniteFar = 1u << 14u,
	kOpticsFlagMonochromeStock = 1u << 15u,
	kOpticsFlagSignedDepthAlpha = 1u << 16u,
};

enum OpticsIrUvMode : uint32_t {
	kIrUvNone = 0u,
	kIrUv720nmWood = 1u,
	kIrUv850nmMono = 2u,
	kIrUv365nmUvPass = 3u,
};

enum OpticsStreakMode : uint32_t {
	kStreakNone = 0u,
	kStreakAnamorphic = 1u,
	kStreakStarburst = 2u,
};

enum OpticsFilmTransferMode : uint32_t {
	kFilmTransferHD = 0u,		 // Hurter-Driffield D-LogE photochemical curve
	kFilmTransferArriLogC4 = 1u, // ARRI Reveal / Alexa 35 LogC4 curve
	kFilmTransferRedIPP2 = 2u,	 // RED IPP2 smooth highlight rolloff
	kFilmTransferLinear = 3u,	 // Neutral linear passthrough
};

// Pass 1: 4K HDR+Depth -> 1/4-res RGBA16Float Unified Scene+SignedCoC Prefilter (32 B)
struct CameraOpticsPrefilterUniforms {
	uint32_t srcWidth;
	uint32_t srcHeight;
	uint32_t dstWidth;
	uint32_t dstHeight;

	uint32_t activeFlags;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( CameraOpticsPrefilterUniforms ) == 32u,
			   "CameraOpticsPrefilterUniforms ABI must be 32 bytes" );

// Pass 1b/1c: 1/4->1/8 (Karis highlight extract + Kawase/Streak) & 1/8->1/16 Wide Blur (64 B)
struct CameraOpticsBlurUniforms {
	uint32_t dstWidth;
	uint32_t dstHeight;
	uint32_t streakMode; // OpticsStreakMode
	uint32_t starPointCount;

	ORRA_CAM_FLOAT2 invSrcSize;
	float blurRadius;
	float streakLength;

	float cosStreakAngle;
	float sinStreakAngle;
	float streakBoost;
	uint32_t applyExtractFlags; // non-zero on 1/4->1/8 pass to extract exposed highlights

	float linearExposureGain;
	float glareThreshold;
	float halationThreshold;
	float diffusionLift;
};
static_assert( sizeof( CameraOpticsBlurUniforms ) == 64u, "CameraOpticsBlurUniforms ABI must be 64 bytes" );

// Pass 2: Fused 4K Optical Lens + Matte-Box Filters + Photochemical Film Composite (512 B = 4 cache lines)
struct CameraOpticsUniforms {
	uint32_t width;
	uint32_t height;
	uint32_t frameIndex;
	uint32_t activeFlags;

	ORRA_CAM_FLOAT4 lensDof0;	 // x=invDepthA, y=invDepthB (invDepth=fma(revZ,A,B)), z=focusCm, w=dofCoeffPx
	ORRA_CAM_FLOAT4 lensDof1;	 // x=maxCocPx, y=bokehAspect, z=irisBlades, w=irisCurvature
	ORRA_CAM_FLOAT4 distortion0; // x=k1, y=k2, z=k3, w=p1
	ORRA_CAM_FLOAT4 distortion1; // x=p2, y=rollingSkewU, z=rollingSkewV, w=viewportAspect
	ORRA_CAM_FLOAT4 caAndWeave;	 // x=caRedScale, y=caBlueScale, z=gateWeaveU, w=gateWeaveV
	ORRA_CAM_FLOAT4 vignetteParams; // x=naturalStr, y=mechStr, z=halfDiagOverFocal, w=catsEyeScale

	ORRA_CAM_FLOAT4 exposureAndSplit0; // x=linearExposureGain, y=nearFocusCm, z=nearDofCoeffPx, w=splitPos
	ORRA_CAM_FLOAT4 splitDiopter1;	   // x=cosAngle, y=sinAngle, z=invSeamSoftness, w=nearSideSign
	ORRA_CAM_FLOAT4 gndParams;		   // x=gndStops, y=horizonElev, z=cosRoll, w=sinRoll
	ORRA_CAM_FLOAT4 gndAndPol0;		   // x=invGndFeather, y=cos2Pol, z=invIor2, w=polSkyFactor
	ORRA_CAM_FLOAT4 pol1;			   // x=polGlareFactor, y=polIor, z=irUvModeF, w=irUvStrength
	ORRA_CAM_FLOAT4 irUvParams;		   // x=woodGain, y=skyDarken, z=falseColorShift, w=filmBlendWeight

	ORRA_CAM_FLOAT4 camForwardAndTanH; // xyz=camForward, w=tanHalfHFov
	ORRA_CAM_FLOAT4 camRightAndTanV;   // xyz=camRight*tanHalfHFov, w=tanHalfVFov
	ORRA_CAM_FLOAT4 camUpAndEdr;	   // xyz=camUp*tanHalfVFov, w=edrHeadroom
	ORRA_CAM_FLOAT4 sunDirAndSpace;	   // xyz=unitSunDir, w=outputColorSpace (0=Rec709,1=P3)

	ORRA_CAM_FLOAT4 gelRow0; // xyz=gelMatRow0*(exposure*gelGain), w=gelFactorGain
	ORRA_CAM_FLOAT4 gelRow1; // xyz=gelMatRow1*(exposure*gelGain), w=diffusionStrength
	ORRA_CAM_FLOAT4 gelRow2; // xyz=gelMatRow2*(exposure*gelGain), w=diffusionShadowLift

	ORRA_CAM_FLOAT4 glareWeights;		 // x=qW, y=eW, z=sW, w=streakIntensity
	ORRA_CAM_FLOAT4 streakTintAndHalStr; // xyz=streakTintRgb, w=halationStrength
	ORRA_CAM_FLOAT4 halTintAndGrainAmp;	 // xyz=halationTintRgb, w=grainAmplitude
	ORRA_CAM_FLOAT4 grainAndFilm0;		 // x=grainScalePx, y=midLog2E, z=toeSlopeLog2, w=shoulderSlopeLog2
	ORRA_CAM_FLOAT4 filmGammaAndDmin;	 // xyz=gammaRgb*contrast, w=dMin
	ORRA_CAM_FLOAT4 filmDmaxAndSat;		 // xyz=dMaxRgb-dMin, w=saturation
	ORRA_CAM_FLOAT4 filmMatRow0;		 // xyz=satBakedFilmMatRow0, w=transferModeF
	ORRA_CAM_FLOAT4 filmMatRow1;		 // xyz=satBakedFilmMatRow1, w=monoWeightR
	ORRA_CAM_FLOAT4 filmMatRow2;		 // xyz=satBakedFilmMatRow2, w=monoWeightG
	ORRA_CAM_FLOAT4 filmExtras; // x=monoWeightB, y=printContrast, z=halationThreshold, w=splitSeamBlurPx

	// CPU-precomputed N-blade polygonal iris bokeh weights for 8-tap Golden-Angle Vogel disk (0 GPU SFU trig!)
	ORRA_CAM_FLOAT4 irisWeights0; // taps 0..3
	ORRA_CAM_FLOAT4 irisWeights1; // taps 4..7
};
static_assert( sizeof( CameraOpticsUniforms ) == 512u, "CameraOpticsUniforms ABI must be 512 bytes" );

} // namespace camera
} // namespace engine

#undef ORRA_CAM_FLOAT2
#undef ORRA_CAM_FLOAT3
#undef ORRA_CAM_FLOAT4
#undef ORRA_CAM_UINT4
#undef ORRA_CAM_CONST

#endif // ORRA_CAMERA_OPTICS_H_INCLUDED
