#pragma once
#ifndef ORRA_RENDER_CHECKERBOARD_TAA_H
#define ORRA_RENDER_CHECKERBOARD_TAA_H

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
namespace taa {

#ifdef __METAL_VERSION__
using Float2 = float2;
using Float3 = float3;
using Float4 = float4;
using Float4x4 = float4x4;
using UInt2 = uint2;
using UInt4 = uint4;
#else
using Float2 = simd_float2;
using Float3 = simd_float3;
using Float4 = simd_float4;
using Float4x4 = simd_float4x4;
using UInt2 = simd_uint2;
using UInt4 = simd_uint4;
#endif

// ============================================================================
// 1. 45-Degree Rotated Checkerboard & TAA Resolve Uniforms (112 bytes)
// ============================================================================
struct CheckerboardUniforms {
	uint32_t displayW;	// Full native display width (e.g. 3840)
	uint32_t displayH;	// Full native display height (e.g. 2160)
	uint32_t internalW; // Current DRS-scaled full width (even, <= displayW)
	uint32_t internalH; // Current DRS-scaled full height (<= displayH)

	uint32_t prevInternalW; // Previous frame DRS-scaled width for exact reprojection
	uint32_t prevInternalH; // Previous frame DRS-scaled height
	uint32_t cbW;			// Half-width checkerboard target width (internalW / 2)
	uint32_t cbH;			// Checkerboard target height (internalH)

	uint32_t frameParity;  // 0 = black squares ((x+y)&1==0), 1 = white squares ((x+y)&1==1)
	uint32_t frameIndex;   // Monotonic frame counter for temporal dithering & blue-noise grain
	uint32_t historyValid; // 0 on first frame or camera cut, 1 when history buffers are valid
	uint32_t uiQuadCount;  // Native-4K UI quads composited strictly after TAA & DRS upscale

	Float2 jitterNdc;	  // Current frame clip-space projection jitter
	Float2 prevJitterNdc; // Previous frame clip-space projection jitter

	float disocclusionDepthThresh; // Relative linear depth jump triggering spatial fallback (e.g. 0.025)
	float velocityRejectionScale;  // History attenuation per pixel of motion (e.g. 0.15)
	float sharpness;			   // Post-TAA / DRS EAS-RCAS sharpening strength [0..1]
	float exposure;				   // Scene-linear exposure gain before AgX/ACES tone mapping

	float filmGrainStrength; // Native-4K blue-noise film grain amplitude
	float historyBlendMin;	 // Minimum history blend on freshly shaded current-parity sites
	float historyBlendMax;	 // Maximum history blend on valid reprojected opposite-parity sites
	float varianceGamma;	 // YCoCg variance AABB sigma multiplier (e.g. 1.25)

	float nearPlaneCm; // Reversed-Z near plane in cm (e.g. 2.0)
	float farPlaneCm;  // Reversed-Z far plane in cm (e.g. 100000.0)
	float pad0;
	float pad1;
};
static_assert( sizeof( CheckerboardUniforms ) == 112, "CheckerboardUniforms ABI size" );

// ============================================================================
// 2. Checkerboard Geometry Input & Draw Uniforms
// ============================================================================
struct CbVertexIn {
	Float4 posMat;		// xyz = model-space position (cm), w = material/pattern ID
	Float4 normRough;	// xyz = unit normal, w = roughness [0..1]
	Float4 albedoAlpha; // rgb = linear albedo, a = opacity / foliage alpha
	Float4 uvAux;		// xy = surface UV, z = wetness [0..1], w = reactive mask [0..1]
};
static_assert( sizeof( CbVertexIn ) == 64, "CbVertexIn ABI size" );

struct CbDrawUniforms {
	Float4x4 model;
	Float4x4 prevModel;
	Float4x4 viewProj;
	Float4x4 prevViewProj;
	Float4 cameraPos;		  // xyz = camera world position (cm), w = reserved
	Float4 lightDirIntensity; // xyz = unit key light direction, w = key intensity
	Float4 lightColorAmbient; // rgb = key light linear RGB, w = ambient term
	Float4 flags; // x = pattern mode, y = alpha-to-coverage enable, z = pattern freq, w = reactive boost
};
static_assert( sizeof( CbDrawUniforms ) == 320, "CbDrawUniforms ABI size" );

// ============================================================================
// 3. Dynamic Resolution Scaling (PID-Smoothed Predictive Budget Controller)
// ============================================================================
struct DrsConfig {
	float targetFrameMs; // 13.5 ms (locked 60 fps) or 6.8 ms (locked 120 fps)
	float minScale;		 // 0.667 (~2560/3840 horizontal)
	float maxScale;		 // 1.0 (full native 4K checkerboard)
	float emaAlpha;		 // Exponential moving average smoothing [0.01..1]

	float downstepRate;		  // Base rapid downward step per over-budget frame
	float upstepRate;		  // Steady upward recovery step per comfortable frame
	float downThresholdRatio; // Trigger downscale above targetFrameMs * ratio (e.g. 1.02)
	float upThresholdRatio;	  // Trigger upscale below targetFrameMs * ratio (e.g. 0.85)

	float pidKp;			// Proportional gain on predicted GPU overshoot
	float pidKi;			// Integral gain (anti-windup clamped)
	float pidKd;			// Derivative predictive gain on rising frame-time trend
	float spikeBypassRatio; // Immediate downscale ratio bypassing hysteresis on spikes (e.g. 1.30)

	uint32_t upHysteresisFrames;   // Consecutive comfortable frames before stepping up
	uint32_t downHysteresisFrames; // Consecutive heavy frames before stepping down
	uint32_t alignmentMultiple;	   // Width alignment (e.g. 16 => even internalW & 8-aligned cbW)
	uint32_t scaleVertical;		   // 0 = horizontal-only Decima DRS, 1 = isotropic
};
static_assert( sizeof( DrsConfig ) == 64, "DrsConfig ABI size" );

struct PassTimingsMs {
	float checkerboardMs;
	float resolveMs;
	float hiZReflectMs;
	float tileHairMs;
	float composite4KMs;
	float totalGpuMs;
	float pad0;
	float pad1;
};
static_assert( sizeof( PassTimingsMs ) == 32, "PassTimingsMs ABI size" );

struct DrsTelemetry {
	float currentScale;
	float smoothedGpuMs;
	float predictedGpuMs;
	float lastGpuMs;

	float headroomMs;
	float integralErrorMs;
	float derivativeMs;
	float pad0;

	uint32_t internalW;
	uint32_t internalH;
	uint32_t cbW;
	uint32_t cbH;

	uint32_t consecutiveHeavyFrames;
	uint32_t consecutiveLightFrames;
	uint32_t scaleDownEvents;
	uint32_t scaleUpEvents;

	PassTimingsMs lastPasses;
};
static_assert( sizeof( DrsTelemetry ) == 96, "DrsTelemetry ABI size" );

// ============================================================================
// 4. Decoupled Native-4K UI Quad (Composited Strictly AFTER TAA & DRS)
// ============================================================================
struct UiQuad {
	Float4 rectPx;		// xy = top-left native display pixel, zw = width, height (px)
	Float4 color;		// Linear or sRGB-prepped fill RGBA (alpha = opacity)
	Float4 borderColor; // Crisp 1-pixel SDF border RGBA
	Float4 params; // x = cornerRadiusPx, y = borderWidthPx, z = mode (0=SDF box, 1=reticle, 2=textured), w =
				   // opacity
	Float4 uvRect; // xy = min UV, zw = max UV for textured HUD/glyph mode
};
static_assert( sizeof( UiQuad ) == 80, "UiQuad ABI size" );

// ============================================================================
// 5. Apple Silicon TBDR Tile-Memory K-Buffer Hair & Mesh Shader ABI
// ============================================================================
struct HairMeshletDesc {
	Float4 boundSphere;		 // xyz = world bounding sphere center (cm), w = radius (cm)
	Float4 rootColor;		 // rgb = melanin pigment linear RGB, a = longitudinal roughness sigma
	uint32_t firstKnot;		 // Start index into HairStrandKnot device buffer
	uint32_t strandCount;	 // Strands in this meshlet (<= 8)
	uint32_t knotsPerStrand; // Knots per strand (<= 5)
	uint32_t flags;			 // Bit 0 = eyelash keratin mode, bits 1..7 = LOD band
};
static_assert( sizeof( HairMeshletDesc ) == 48, "HairMeshletDesc ABI size" );

struct HairStrandKnot {
	Float4 posWidth;	  // xyz = current world position (cm), w = physical strand radius (cm)
	Float4 prevPosArc;	  // xyz = previous world position (cm), w = normalized root-to-tip arc [0..1]
	Float4 tangentUptake; // xyz = unit strand tangent, w = dye uptake / alpha scale
};
static_assert( sizeof( HairStrandKnot ) == 48, "HairStrandKnot ABI size" );

struct TileHairUniforms {
	Float4x4 viewProj;
	Float4x4 prevViewProj;
	Float4x4 invViewProj;

	Float4 cameraPosFocal;		  // xyz = camera world pos (cm), w = focal distance in pixels
	Float4 frustumPlanes[6];	  // 6 inward-facing normalized world-space frustum planes
	Float4 lightDirIntensity;	  // xyz = unit key light direction, w = key intensity
	Float4 lightColorAmbient;	  // rgb = key light linear color, w = ambient sky weight
	Float4 skyAmbientColor;		  // rgb = broad indirect sky + gas ambient radiance, w = exposure
	Float4 volumeOriginInvExtent; // xyz = 3D transmittance volume min corner (cm), w = 1/extent (cm^-1)
	Float4 viewportFocus; // xy = target width, height; z = focus distance (cm); w = min projected radius (px)

	uint32_t meshletCount;
	uint32_t frameIndex;
	float transmittanceScale; // Optical extinction multiplier for 4-tap pre-filtered mip query
	float nearPlaneCm;
};
static_assert( sizeof( TileHairUniforms ) == 400, "TileHairUniforms ABI size" );

// ============================================================================
// 6. Half-Res Stochastic Hi-Z Screen-Space Reflections & Denoiser ABI
// ============================================================================
struct HiZReflectUniforms {
	Float4x4 viewProj;
	Float4x4 invViewProj;
	Float4x4 viewMat;
	Float4x4 prevViewProj;

	Float4 cameraPosTime; // xyz = camera world pos (cm), w = normalized time-of-day [0..1] across 4 key-times
	Float4 viewportFullHalf;		// xy = full res (W, H), zw = half res (halfW, halfH)
	Float4 skyZenithFilm;			// rgb = zenith radiance, w = registered liquid film roughness
	Float4 skyHorizon;				// rgb = horizon radiance, w = irradiance volume exposure
	Float4 irradianceOriginInvSpan; // xyz = 3D irradiance volume min corner (cm), w = 1/span (cm^-1)

	float nearPlaneCm;
	float farPlaneCm;
	float roughnessCutoff; // Early-out dry/rough cutoff (default 0.55)
	float wetnessFloor;	   // Early-out wetness floor (default 0.05)

	float thicknessCm;		 // Screen-space hit depth thickness tolerance (cm)
	float maxRayDistCm;		 // Max Hi-Z trace distance (cm)
	float temporalWeight;	 // Temporal accumulation weight in denoiser [0..0.95]
	float spatialSigmaDepth; // Bilateral depth sensitivity

	uint32_t hiZMipCount; // Number of Hi-Z mip levels available
	uint32_t maxSteps;	  // Up to 32 adaptive hierarchical steps
	uint32_t frameIndex;  // Frame index for spatio-temporal GGX VNDF noise
	uint32_t historyValid;
};
static_assert( sizeof( HiZReflectUniforms ) == 384, "HiZReflectUniforms ABI size" );

} // namespace taa
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_CHECKERBOARD_TAA_H
