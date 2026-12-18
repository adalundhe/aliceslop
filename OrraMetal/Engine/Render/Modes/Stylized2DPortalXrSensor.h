#pragma once
#ifndef ORRA_RENDER_MODES_STYLIZED_2D_PORTAL_XR_SENSOR_H
#define ORRA_RENDER_MODES_STYLIZED_2D_PORTAL_XR_SENSOR_H

// Shared C++20 / Metal 3.1 POD ABI and exact math/physics equations for
// OrraMetal Render Modes:
//   1. NPR / Stylized Suite (Cel, Hair-Band, Rim, Sobel/Roberts Ink, TAM Hatch, Kuwahara, Halftone)
//   2. 2D Rendering Pipeline (Sprites, 9-Slice, Z-Sort, Ortho/Iso/Hex Tilemaps, 2D Lighting & Shadows)
//   3. 3D Gaussian Splatting (48 B compact splat, EWA Jacobian 2D covariance, tiled compositing)
//   4. Non-Euclidean Portals & Planar Mirrors (Lengyel Metal [0,1] oblique frustum & rigid chains)
//   5. Stereo XR / VisionOS Foveated Rendering (asymmetric eye frusta, IPD/vergence, gaze foveation)
//   6. Multi-Sensor Imaging (Planck 8-14 um LWIR, Gen-3 NVG P43/P45, Sonar, LIDAR, Beer-Lambert X-Ray)

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_MODE_CONST static constant constexpr
#define ORRA_MODE_INLINE inline
#else
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <type_traits>
#define ORRA_MODE_CONST inline constexpr
#define ORRA_MODE_INLINE inline
#endif

#include "Engine/Core/PhysicalFieldBus.h"

namespace engine {
namespace render {
namespace modes {

#ifdef __METAL_VERSION__
using ModeF2 = float2;
using ModeF3 = float3;
using ModeF4 = float4;
using ModeU4 = uint4;
using ModeF4x4 = float4x4;
#else
using ModeF2 = simd_float2;
using ModeF3 = simd_float3;
using ModeF4 = simd_float4;
using ModeU4 = simd_uint4;
using ModeF4x4 = simd_float4x4;
#endif

// Immutable mathematical, physical (CODATA SI), and structural tile constants.
ORRA_MODE_CONST float kModePi = 3.14159265358979323846f;
ORRA_MODE_CONST float kModeTwoPi = 6.28318530717958647692f;
ORRA_MODE_CONST float kModeHalfPi = 1.57079632679489661923f;
ORRA_MODE_CONST float kModeDegToRad = 0.01745329251994329577f;
ORRA_MODE_CONST float kModeShC1 = 0.4886025119029199f; // sqrt(3 / (4 * pi))
// Planck radiation constants scaled for wavelength in micrometers (um):
//   c1 = 2 * h * c^2 in W * um^4 * m^-2 * sr^-1
//   c2 = (h * c) / k_B in um * K
ORRA_MODE_CONST float kPlanckC1Um = 1.191042972e8f;
ORRA_MODE_CONST float kPlanckC2UmK = 14387.76877f;
ORRA_MODE_CONST float kSpeedOfSoundAirMps = 343.0f;

ORRA_MODE_CONST uint32_t kModeTileSize = 16u;
ORRA_MODE_CONST uint32_t kModeGsMaxTileSplats = 256u;
ORRA_MODE_CONST uint32_t kModeMaxPortalRecursion = 8u;

enum RenderModeBit : uint32_t {
	kRenderModeNone = 0u,
	kRenderModeNpr = 1u << 0u,
	kRenderMode2D = 1u << 1u,
	kRenderMode3DGS = 1u << 2u,
	kRenderModePortal = 1u << 3u,
	kRenderModeXrFoveated = 1u << 4u,
	kRenderModeMultiSensor = 1u << 5u,
	kRenderModeAll = 0x3Fu,
};

enum NprFeatureBit : uint32_t {
	kNprFeatCelToon = 1u << 0u,
	kNprFeatInkOutline = 1u << 1u,
	kNprFeatCrossHatch = 1u << 2u,
	kNprFeatKuwahara = 1u << 3u,
	kNprFeatHalftone = 1u << 4u,
	kNprFeatHairSpecBand = 1u << 5u,
	kNprFeatRimLight = 1u << 6u,
};

enum NprOutlineOperator : uint32_t {
	kNprOutlineSobel = 0u,
	kNprOutlineRoberts = 1u,
};

enum TilemapTopology2D : uint32_t {
	kTileTopologyOrtho = 0u,
	kTileTopologyIsometric = 1u,
	kTileTopologyHexPointy = 2u,
	kTileTopologyHexFlat = 3u,
};

enum Sprite2DFlag : uint32_t {
	kSpriteFlagNone = 0u,
	kSpriteFlagNineSlice = 1u << 0u,
	kSpriteFlagNormalMapped = 1u << 1u,
	kSpriteFlagCastShadow = 1u << 2u,
	kSpriteFlagFlipX = 1u << 3u,
	kSpriteFlagFlipY = 1u << 4u,
};

enum PortalKind : uint32_t {
	kPortalKindPair = 0u,
	kPortalKindPlanarMirror = 1u,
};

enum PortalFlag : uint32_t {
	kPortalFlagNone = 0u,
	kPortalFlagActive = 1u << 0u,
	kPortalFlagTwoSided = 1u << 1u,
};

enum FoveationRateTier : uint32_t {
	kFoveaRate1x1 = 0u,
	kFoveaRate2x2 = 1u,
	kFoveaRate4x4 = 2u,
};

enum SensorModeKind : uint32_t {
	kSensorModeThermalLwir = 0u,
	kSensorModeNvgGen3 = 1u,
	kSensorModeActiveSonar = 2u,
	kSensorModeLidarSweep = 3u,
	kSensorModeXrayBeerLambert = 4u,
};

enum ThermalPalette : uint32_t {
	kThermalPaletteIronbow = 0u,
	kThermalPaletteWhiteHot = 1u,
	kThermalPaletteBlackHot = 2u,
};

enum NvgPhosphorKind : uint32_t {
	kNvgPhosphorP43Green = 0u,
	kNvgPhosphorP45White = 1u,
};

// ============================================================================
// 1. NPR / Stylized Suite Structs
// ============================================================================
struct NprScenePixelGpu {
	ModeF4 albedoAndHairMask; // xyz = linear albedo, w = hair-band mask [0..1]
	ModeF4 normalAndDepth;	  // xyz = unit world/view normal, w = linear camera depth (m)
	ModeF4 tangentAndRough;	  // xyz = unit hair/aniso tangent, w = roughness [0..1]
	ModeF4 viewDirAndNdotL;	  // xyz = unit view dir, w = precomputed NdotL (-2 = compute from lightDir)
};
static_assert( sizeof( NprScenePixelGpu ) == 64, "NprScenePixelGpu must be 64 bytes" );

struct NprParamsGpu {
	ModeU4 dimsAndFlags;	  // x = width, y = height, z = NprFeatureBit mask, w = outlineOp | (celBands << 8)
	ModeF4 celAndRim;		  // x = celSmoothness, y = rimPower, z = rimIntensity, w = hairSpecPower
	ModeF4 outlineThresholds; // x = depthEdgeThresh, y = normalEdgeThresh, z = widthNearPx, w = widthFarPx
	ModeF4 outlineTaperAndHair; // x = taperNearM, y = taperFarM, z = inkStrength, w = hairSpecShift
	ModeF4 hatchAndHalftone;	// x = hatchScalePx, y = hatchStrength, z = halftoneFreqPx, w = halftoneStrength
	ModeF4 kuwaharaAndSpec;		// x = kuwaharaRadiusPx, y = kuwaharaAnisotropy, z = halftoneAngleRad, w =
								// hairSpecStrength
	ModeF4 lightDirAndRimThresh; // xyz = unit light direction, w = rimThreshold
	ModeF4 inkAndShadowTint;	 // xyz = ink RGB, w = celShadowFloor
};
static_assert( sizeof( NprParamsGpu ) == 128, "NprParamsGpu must be 128 bytes" );

// ============================================================================
// 2. 2D Rendering Pipeline Structs
// ============================================================================
struct Sprite2DGpu {
	ModeF4 posSize;			 // xy = center world px, zw = width, height px
	ModeF4 uvRect;			 // xy = atlas uvMin, zw = atlas uvMax
	ModeF4 colorTint;		 // rgba linear tint
	ModeF4 nineSliceBorders; // x = leftPx, y = rightPx, z = bottomPx, w = topPx
	ModeF4 transformMeta;	 // x = rotationRad, y = zOrder, z = parallaxFactor, w = normalBumpScale
	ModeU4 atlasAndFlags;	 // x = atlasId, y = spineLayerId, z = Sprite2DFlag, w = sortOrderIndex
};
static_assert( sizeof( Sprite2DGpu ) == 96, "Sprite2DGpu must be 96 bytes" );

struct Light2DGpu {
	ModeF4 posRadiusIntensity;	 // xy = world 2D pos, z = radiusPx, w = intensity
	ModeF4 colorAndSpotOuterCos; // xyz = linear RGB, w = outerConeCos (<= -1 = omnidirectional point light)
	ModeF4 dirSpotInnerHeight;	 // xy = unit spot dir, z = innerConeCos, w = lightHeightPx
};
static_assert( sizeof( Light2DGpu ) == 48, "Light2DGpu must be 48 bytes" );

struct ShadowOccluder2DGpu {
	ModeF4 segEndpoints;		// xy = endpoint A, zw = endpoint B
	ModeF4 opacitySoftLayerPad; // x = opacity [0..1], y = softRadiusPx, z = layerMaskF, w = reserved
};
static_assert( sizeof( ShadowOccluder2DGpu ) == 32, "ShadowOccluder2DGpu must be 32 bytes" );

struct TileCell2DGpu {
	uint32_t tileId;
	uint32_t flags;
	float elevation;
	float roughness;
};
static_assert( sizeof( TileCell2DGpu ) == 16, "TileCell2DGpu must be 16 bytes" );

struct Scene2DParamsGpu {
	ModeU4 dimsAndCounts;	   // x = width, y = height, z = spriteCount, w = lightCount
	ModeU4 occluderAndTilemap; // x = occluderCount, y = tileCols, z = tileRows, w = TilemapTopology2D
	ModeF4 cameraAndTileSize;  // x = camPosX, y = camPosY, z = tileWidthPx, w = tileHeightPx
	ModeF4 ambientAndShadow;   // xyz = ambient RGB, w = shadowRayBiasPx
	ModeF4 atlasAndZoom;	   // x = atlasCols, y = atlasRows, z = cameraZoom, w = tilemapParallax
};
static_assert( sizeof( Scene2DParamsGpu ) == 80, "Scene2DParamsGpu must be 80 bytes" );

// ============================================================================
// 3. 3D Gaussian Splatting (3DGS) — Compact 48-Byte Splat
// ============================================================================
struct GaussianSplat3DGpu {
	float posX;			   // 0..3: world position X (fp32)
	float posY;			   // 4..7: world position Y (fp32)
	float posZ;			   // 8..11: world position Z (fp32)
	uint16_t scaleXHalf;   // 12..13: scale X (IEEE-754 binary16)
	uint16_t scaleYHalf;   // 14..15: scale Y (IEEE-754 binary16)
	uint16_t scaleZHalf;   // 16..17: scale Z (IEEE-754 binary16)
	uint16_t opacityHalf;  // 18..19: opacity in [0, 1] (IEEE-754 binary16)
	int16_t quatX;		   // 20..21: unit quaternion X (snorm16, / 32767)
	int16_t quatY;		   // 22..23: unit quaternion Y (snorm16, / 32767)
	int16_t quatZ;		   // 24..25: unit quaternion Z (snorm16, / 32767)
	int16_t quatW;		   // 26..27: unit quaternion W (snorm16, / 32767)
	uint16_t dcRHalf;	   // 28..29: SH0 DC red (IEEE-754 binary16)
	uint16_t dcGHalf;	   // 30..31: SH0 DC green (IEEE-754 binary16)
	uint16_t dcBHalf;	   // 32..33: SH0 DC blue (IEEE-754 binary16)
	uint16_t sh1ScaleHalf; // 34..35: shared SH1 peak amplitude scale (IEEE-754 binary16)
	int8_t sh1[9];		   // 36..44: 3 SH1 basis bands x RGB (snorm8, * sh1Scale / 127)
	uint8_t flags;		   // 45: splat flags
	uint8_t lodLevel;	   // 46: LOD level
	uint8_t pad0;		   // 47: explicit padding
};
static_assert( sizeof( GaussianSplat3DGpu ) == 48, "GaussianSplat3DGpu must be exactly 48 bytes" );

struct ProjectedSplat2DGpu {
	ModeF4 screenPosDepthRadius; // xy = screen px, z = view depth (>0), w = 3-sigma radius px
	ModeF4 conicAndOpacity;		 // x = invCovXX, y = invCovXY, z = invCovYY, w = opacity
	ModeF4 colorAndDet;			 // xyz = SH0+SH1 linear RGB, w = covDet
	ModeU4 tileBounds;			 // x = minTileX, y = minTileY, z = maxTileX, w = maxTileY
};
static_assert( sizeof( ProjectedSplat2DGpu ) == 64, "ProjectedSplat2DGpu must be 64 bytes" );

struct GaussianSplatParamsGpu {
	ModeF4x4 viewMatrix;   // 64 B: RH world-to-camera matrix (camera looks down -Z)
	ModeF4x4 projMatrix;   // 64 B: Metal [0, 1] perspective projection matrix
	ModeF4 camPosAndNear;  // xyz = camera world pos, w = nearPlane
	ModeF4 screenAndFocal; // x = width, y = height, z = focalX (px), w = focalY (px)
	ModeF4
		rasterTuning; // x = lowPassFilterEps, y = minAlphaCutoff, z = earlyOutTransmittance, w = maxAlphaClamp
	ModeF4 bgColorAndFov;  // xyz = linear background RGB, w = tanHalfFovClamp
	ModeU4 countsAndTiles; // x = splatCount, y = tilesX, z = tilesY, w = maxSplatsPerTile
};
static_assert( sizeof( GaussianSplatParamsGpu ) == 208, "GaussianSplatParamsGpu must be 208 bytes" );

// ============================================================================
// 4. Non-Euclidean Portals & Planar Mirrors Structs
// ============================================================================
struct PortalDescGpu {
	ModeF4 centerAndHalfW;	 // xyz = world center, w = aperture half-width
	ModeF4 normalAndHalfH;	 // xyz = unit outward normal (+W), w = aperture half-height
	ModeF4 rightAndKind;	 // xyz = unit local right (+U), w = float(PortalKind)
	ModeF4 upAndClipBias;	 // xyz = unit local up (+V), w = oblique clip bias
	ModeF4x4 teleportMatrix; // 64 B: rigid portal pair transform or Householder mirror reflection
	ModeF4 tintAndOpacity;	 // xyz = edge/aperture tint RGB, w = edge border width fraction
	ModeU4 idsAndFlags;		 // x = portalId, y = linkedPortalId, z = stencilRef, w = PortalFlag
};
static_assert( sizeof( PortalDescGpu ) == 160, "PortalDescGpu must be 160 bytes" );

struct PortalSampleInputGpu {
	ModeF4 worldPosAndValid; // xyz = world position of candidate fragment, w = 1 if valid
	ModeF4 colorAndPortalId; // xyz = shaded RGB, w = stencil portal id (0 = base world)
};
static_assert( sizeof( PortalSampleInputGpu ) == 32, "PortalSampleInputGpu must be 32 bytes" );

struct PortalRenderParamsGpu {
	ModeF4x4 virtualViewMatrix; // 64 B: world-to-virtual-camera matrix
	ModeF4x4 obliqueProjMatrix; // 64 B: Lengyel oblique Metal [0, 1] projection matrix
	ModeF4 clipPlaneCam;		// xyz = unit normal into kept region, w = -dot(n, p0)
	ModeF4 tintAndEdge;			// xyz = portal tint RGB, w = recursion attenuation
	ModeU4 dimsAndMeta;			// x = width, y = height, z = recursionDepth, w = activeStencilRef
};
static_assert( sizeof( PortalRenderParamsGpu ) == 176, "PortalRenderParamsGpu must be 176 bytes" );

// ============================================================================
// 5. Stereo XR / VisionOS Foveated Rendering Structs
// ============================================================================
struct XrEyeViewGpu {
	ModeF4x4 viewMatrix;	  // 64 B: per-eye RH view matrix
	ModeF4x4 projMatrix;	  // 64 B: asymmetric off-axis Metal [0, 1] projection
	ModeF4x4 viewProjMatrix;  // 64 B: projMatrix * viewMatrix
	ModeF4 frustumTanLRDU;	  // x = tanLeft, y = tanRight, z = tanDown, w = tanUp
	ModeF4 gazeAndFovea;	  // xy = gaze UV in [0, 1], z = innerRadiusUV, w = midRadiusUV
	ModeF4 rateMultipliers;	  // x = innerRate (1.0), y = midRate (0.5), z = outerRate (0.25), w = ipdMeters
	ModeU4 eyeViewportAndPad; // x = eyeIndex (0=L, 1=R), y = width, z = height, w = tilesX | (tilesY << 16)
};
static_assert( sizeof( XrEyeViewGpu ) == 256, "XrEyeViewGpu must be 256 bytes" );

struct XrFoveaStatsGpu {
	uint32_t innerTiles;
	uint32_t midTiles;
	uint32_t outerTiles;
	uint32_t totalTiles;
};
static_assert( sizeof( XrFoveaStatsGpu ) == 16, "XrFoveaStatsGpu must be 16 bytes" );

// ============================================================================
// 6. Multi-Sensor Imaging Modes Structs
// ============================================================================
struct SensorPixelInputGpu {
	engine::core::fields::ThermalSample thermal; // 0..23: shared PhysicalFieldBus ThermalSample (24 B)
	float emissivity;							 // 24..27: LWIR surface emissivity [0..1]
	float distanceM;							 // 28..31: range from sensor (m)
	float visibleLum;							 // 32..35: linear visible/NIR scene luminance
	float surfaceReflectivity;					 // 36..39: acoustic/LIDAR backscatter reflectivity [0..1]
	float normalDotView;						 // 40..43: |dot(N, V)| incidence factor [0..1]
	float azimuthRad;							 // 44..47: horizontal azimuth angle (rad)
	float elevationRad;							 // 48..51: vertical elevation angle (rad)
	float xrayMuCm2PerG;						 // 52..55: X-ray mass attenuation mu (cm^2/g)
	float xrayDensityGPerCm3;					 // 56..59: material density rho (g/cm^3)
	float xrayThicknessCm;						 // 60..63: path thickness dx (cm)
};
static_assert( sizeof( SensorPixelInputGpu ) == 64, "SensorPixelInputGpu must be 64 bytes" );

struct SensorModeParamsGpu {
	ModeU4 modeAndDims;	 // x = SensorModeKind, y = width, z = height, w = paletteOrPhosphor
	ModeF4 thermalRange; // x = minTempK, y = maxTempK, z = ambientTempK, w = atmExtinctionPerKm
	ModeF4
		thermalBandUm;	// x = lambdaMinUm (8.0), y = lambdaMaxUm (14.0), z = defaultEmissivity, w = netdKelvin
	ModeF4 nvgParams;	// x = tubeGain, y = shotNoiseSigma, z = autoGateCeiling, w = bloomThreshold
	ModeF4 sonarParams; // x = pingRadiusM, y = pulseWidthM, z = maxRangeM, w = absorptionPerM
	ModeF4 lidarParams; // x = sweepAzimuthRad, y = sweepSectorHalfRad, z = elevationRings, w = maxRangeM
	ModeF4
		xrayParams; // x = incidentIntensityI0, y = attenuationScale, z = minTransmittance, w = invertPolarity
	ModeU4 frameSeedAndFlags; // x = frameIndex, y = rngSeed, z = flags, w = reserved
};
static_assert( sizeof( SensorModeParamsGpu ) == 128, "SensorModeParamsGpu must be 128 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<NprScenePixelGpu> && std::is_standard_layout_v<NprScenePixelGpu> );
static_assert( std::is_trivially_copyable_v<NprParamsGpu> && std::is_standard_layout_v<NprParamsGpu> );
static_assert( std::is_trivially_copyable_v<Sprite2DGpu> && std::is_standard_layout_v<Sprite2DGpu> );
static_assert( std::is_trivially_copyable_v<Light2DGpu> && std::is_standard_layout_v<Light2DGpu> );
static_assert( std::is_trivially_copyable_v<ShadowOccluder2DGpu> &&
			   std::is_standard_layout_v<ShadowOccluder2DGpu> );
static_assert( std::is_trivially_copyable_v<TileCell2DGpu> && std::is_standard_layout_v<TileCell2DGpu> );
static_assert( std::is_trivially_copyable_v<Scene2DParamsGpu> && std::is_standard_layout_v<Scene2DParamsGpu> );
static_assert( std::is_trivially_copyable_v<GaussianSplat3DGpu> &&
			   std::is_standard_layout_v<GaussianSplat3DGpu> );
static_assert( std::is_trivially_copyable_v<ProjectedSplat2DGpu> &&
			   std::is_standard_layout_v<ProjectedSplat2DGpu> );
static_assert( std::is_trivially_copyable_v<GaussianSplatParamsGpu> &&
			   std::is_standard_layout_v<GaussianSplatParamsGpu> );
static_assert( std::is_trivially_copyable_v<PortalDescGpu> && std::is_standard_layout_v<PortalDescGpu> );
static_assert( std::is_trivially_copyable_v<PortalSampleInputGpu> &&
			   std::is_standard_layout_v<PortalSampleInputGpu> );
static_assert( std::is_trivially_copyable_v<PortalRenderParamsGpu> &&
			   std::is_standard_layout_v<PortalRenderParamsGpu> );
static_assert( std::is_trivially_copyable_v<XrEyeViewGpu> && std::is_standard_layout_v<XrEyeViewGpu> );
static_assert( std::is_trivially_copyable_v<XrFoveaStatsGpu> && std::is_standard_layout_v<XrFoveaStatsGpu> );
static_assert( std::is_trivially_copyable_v<SensorPixelInputGpu> &&
			   std::is_standard_layout_v<SensorPixelInputGpu> );
static_assert( std::is_trivially_copyable_v<SensorModeParamsGpu> &&
			   std::is_standard_layout_v<SensorModeParamsGpu> );
#endif

// ============================================================================
// Shared Exact Math & Physical Equations (C++20 and Metal 3.1 Parity)
// ============================================================================

ORRA_MODE_INLINE float modeClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

ORRA_MODE_INLINE float modeExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

ORRA_MODE_INLINE float modeSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

ORRA_MODE_INLINE float modeAbs( float x ) {
#ifdef __METAL_VERSION__
	return abs( x );
#else
	return std::fabs( x );
#endif
}

// IEEE-754 binary16 bit conversion (portable pure C++20 and native half cast in Metal).
ORRA_MODE_INLINE float modeHalfBitsToFloat( uint16_t bits ) {
#ifdef __METAL_VERSION__
	return float( as_type<half>( bits ) );
#else
	const uint32_t sign = static_cast<uint32_t>( bits & 0x8000u ) << 16u;
	const uint32_t expBits = static_cast<uint32_t>( ( bits >> 10u ) & 0x1Fu );
	const uint32_t mant = static_cast<uint32_t>( bits & 0x03FFu );
	uint32_t fBits = 0u;
	if ( expBits == 0u ) {
		if ( mant == 0u ) {
			fBits = sign;
		} else {
			uint32_t m = mant;
			int32_t e = -14;
			while ( ( m & 0x0400u ) == 0u ) {
				m <<= 1u;
				--e;
			}
			m &= 0x03FFu;
			fBits = sign | ( static_cast<uint32_t>( e + 127 ) << 23u ) | ( m << 13u );
		}
	} else if ( expBits == 31u ) {
		fBits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		fBits = sign | ( ( expBits + 112u ) << 23u ) | ( mant << 13u );
	}
	float out = 0.0f;
	std::memcpy( &out, &fBits, sizeof( out ) );
	return out;
#endif
}

ORRA_MODE_INLINE uint16_t modeFloatToHalfBits( float v ) {
#ifdef __METAL_VERSION__
	return as_type<uint16_t>( half( v ) );
#else
	uint32_t bits = 0u;
	std::memcpy( &bits, &v, sizeof( bits ) );
	const uint32_t sign = ( bits >> 16u ) & 0x8000u;
	const int32_t exp = static_cast<int32_t>( ( bits >> 23u ) & 0xFFu ) - 127;
	uint32_t mant = bits & 0x007FFFFFu;
	if ( exp == 128 ) {
		return static_cast<uint16_t>( sign | 0x7C00u | ( mant ? ( ( mant >> 13u ) | 1u ) : 0u ) );
	}
	if ( exp > 15 ) {
		return static_cast<uint16_t>( sign | 0x7BFFu ); // saturate to max finite fp16
	}
	if ( exp < -14 ) {
		if ( exp < -24 ) {
			return static_cast<uint16_t>( sign );
		}
		mant |= 0x00800000u;
		const uint32_t shift = static_cast<uint32_t>( -14 - exp + 13 );
		return static_cast<uint16_t>( sign | ( mant >> shift ) );
	}
	const uint32_t hExp = static_cast<uint32_t>( exp + 15 ) << 10u;
	const uint32_t hMant = ( mant + 0x00001000u ) >> 13u;
	if ( hMant == 0x0400u ) {
		return static_cast<uint16_t>( sign | ( hExp + 0x0400u ) );
	}
	return static_cast<uint16_t>( sign | hExp | hMant );
#endif
}

// Planck spectral radiance B_lambda(T) in W * m^-2 * sr^-1 * um^-1.
ORRA_MODE_INLINE float modePlanckSpectralRadianceUm( float lambdaUm, float tempK ) {
	if ( lambdaUm <= 1e-4f || tempK <= 1.0f ) {
		return 0.0f;
	}
	const float x = kPlanckC2UmK / ( lambdaUm * tempK );
	if ( x > 80.0f ) {
		return 0.0f;
	}
	const float l2 = lambdaUm * lambdaUm;
	const float l5 = l2 * l2 * lambdaUm;
	const float denom = l5 * ( modeExp( x ) - 1.0f );
	return denom > 1e-12f ? ( kPlanckC1Um / denom ) : 0.0f;
}

// Exact 8-point Gauss-Legendre band integral of Planck radiance over [lambdaMinUm, lambdaMaxUm].
// Units: W * m^-2 * sr^-1. Strictly monotonically increasing in tempK.
ORRA_MODE_INLINE float modePlanckBandRadianceUm( float tempK, float lambdaMinUm, float lambdaMaxUm ) {
	if ( tempK <= 1.0f || lambdaMaxUm <= lambdaMinUm ) {
		return 0.0f;
	}
	const float mid = 0.5f * ( lambdaMinUm + lambdaMaxUm );
	const float halfSpan = 0.5f * ( lambdaMaxUm - lambdaMinUm );
	// Standard Gauss-Legendre nodes and weights on [-1, 1] (4 symmetric pairs).
	const float x0 = 0.1834346425f;
	const float w0 = 0.3626837834f;
	const float x1 = 0.5255324099f;
	const float w1 = 0.3137066459f;
	const float x2 = 0.7966664774f;
	const float w2 = 0.2223810345f;
	const float x3 = 0.9602898565f;
	const float w3 = 0.1012285363f;

	float sum = 0.0f;
	sum += w0 * ( modePlanckSpectralRadianceUm( mid - halfSpan * x0, tempK ) +
				  modePlanckSpectralRadianceUm( mid + halfSpan * x0, tempK ) );
	sum += w1 * ( modePlanckSpectralRadianceUm( mid - halfSpan * x1, tempK ) +
				  modePlanckSpectralRadianceUm( mid + halfSpan * x1, tempK ) );
	sum += w2 * ( modePlanckSpectralRadianceUm( mid - halfSpan * x2, tempK ) +
				  modePlanckSpectralRadianceUm( mid + halfSpan * x2, tempK ) );
	sum += w3 * ( modePlanckSpectralRadianceUm( mid - halfSpan * x3, tempK ) +
				  modePlanckSpectralRadianceUm( mid + halfSpan * x3, tempK ) );
	return halfSpan * sum;
}

// Radiometric LWIR sensor radiance from PhysicalFieldBus ThermalSample + emissivity + path extinction.
ORRA_MODE_INLINE float modeThermalLwirRadiance( engine::core::fields::ThermalSample sample, float emissivity,
												float distanceM, float ambientTempK, float atmExtinctionPerKm,
												float lambdaMinUm, float lambdaMaxUm ) {
	const float eps = modeClamp( emissivity, 0.0f, 1.0f );
	const float tSurf = sample.temperatureK > 1.0f ? sample.temperatureK : ambientTempK;
	const float tAmb = ambientTempK > 1.0f ? ambientTempK : 290.0f;
	const float radSurf = modePlanckBandRadianceUm( tSurf, lambdaMinUm, lambdaMaxUm );
	const float radAmb = modePlanckBandRadianceUm( tAmb, lambdaMinUm, lambdaMaxUm );
	const float distKm = ( distanceM > 0.0f ? distanceM : 0.0f ) * 0.001f;
	const float extKm = atmExtinctionPerKm > 0.0f ? atmExtinctionPerKm : 0.0f;
	const float tauAtm = modeExp( -extKm * distKm );
	const float leaving = eps * radSurf + ( 1.0f - eps ) * radAmb;
	return tauAtm * leaving + ( 1.0f - tauAtm ) * radAmb;
}

// Smooth ironbow / white-hot / black-hot thermal false-color palette.
ORRA_MODE_INLINE ModeF3 modeThermalPaletteColor( float norm01, uint32_t palette ) {
	const float t = modeClamp( norm01, 0.0f, 1.0f );
	if ( palette == kThermalPaletteWhiteHot ) {
		return ModeF3{ t, t, t };
	}
	if ( palette == kThermalPaletteBlackHot ) {
		const float inv = 1.0f - t;
		return ModeF3{ inv, inv, inv };
	}
	// Monotonic-luminance Ironbow: deep indigo -> magenta -> fiery orange -> bright yellow-white.
	const float r = modeClamp( 1.75f * t - 0.15f, 0.0f, 1.0f );
	const float g = modeClamp( 1.65f * t - 0.55f, 0.0f, 1.0f );
	const float b = modeClamp( 0.85f * ( 1.0f - modeAbs( 2.0f * t - 0.45f ) ) +
								   modeClamp( ( t - 0.80f ) * 5.0f, 0.0f, 1.0f ),
							   0.0f, 1.0f );
	return ModeF3{ r, g, b };
}

// Exact Beer-Lambert X-ray transmittance T = exp(-mu * rho * dx).
ORRA_MODE_INLINE float modeBeerLambertTransmittance( float muCm2PerG, float densityGPerCm3, float thicknessCm,
													 float attenuationScale ) {
	const float opticalDepth =
		( muCm2PerG > 0.0f ? muCm2PerG : 0.0f ) * ( densityGPerCm3 > 0.0f ? densityGPerCm3 : 0.0f ) *
		( thicknessCm > 0.0f ? thicknessCm : 0.0f ) * ( attenuationScale > 0.0f ? attenuationScale : 1.0f );
	return modeExp( -opticalDepth );
}

// Exact 9-slice UV remapping preserving corner pixel borders while stretching interior region.
ORRA_MODE_INLINE float modeEvaluate9SliceAxis( float posPx, float sizePx, float borderLoPx, float borderHiPx ) {
	const float span = ( sizePx > 1e-4f ) ? sizePx : 1.0f;
	const float x = ( posPx > 0.0f ) ? ( ( posPx < span ) ? posPx : span ) : 0.0f;
	const float maxBorder = 0.49f * span;
	const float bLo = ( borderLoPx > 1e-6f ) ? ( ( borderLoPx < maxBorder ) ? borderLoPx : maxBorder ) : 0.0f;
	const float bHi = ( borderHiPx > 1e-6f ) ? ( ( borderHiPx < maxBorder ) ? borderHiPx : maxBorder ) : 0.0f;
	if ( bLo <= 0.0f && bHi <= 0.0f ) {
		return modeClamp( x / span, 0.0f, 1.0f );
	}
	const float uvLo = ( bLo > 0.0f ) ? 0.25f : 0.0f;
	const float uvHi = ( bHi > 0.0f ) ? 0.25f : 0.0f;
	if ( bLo > 0.0f && x < bLo ) {
		return modeClamp( ( x / bLo ) * uvLo, 0.0f, uvLo );
	}
	if ( bHi > 0.0f && x > ( span - bHi ) ) {
		return modeClamp( ( 1.0f - uvHi ) + ( ( x - ( span - bHi ) ) / bHi ) * uvHi, 1.0f - uvHi, 1.0f );
	}
	const float midSpan = ( span - bLo - bHi ) > 1e-4f ? ( span - bLo - bHi ) : 1.0f;
	const float midT = modeClamp( ( x - bLo ) / midSpan, 0.0f, 1.0f );
	return uvLo + midT * ( 1.0f - uvLo - uvHi );
}

ORRA_MODE_INLINE ModeF2 modeEvaluate9SliceUv( ModeF2 localPx, ModeF2 quadSizePx, ModeF4 uvRect,
											  ModeF4 bordersPx ) {
	const float uNorm = modeEvaluate9SliceAxis( localPx.x, quadSizePx.x, bordersPx.x, bordersPx.y );
	const float vNorm = modeEvaluate9SliceAxis( localPx.y, quadSizePx.y, bordersPx.z, bordersPx.w );
	const float uvSpanX = uvRect.z - uvRect.x;
	const float uvSpanY = uvRect.w - uvRect.y;
	return ModeF2{ uvRect.x + uNorm * uvSpanX, uvRect.y + vNorm * uvSpanY };
}

// 2D tile coordinates -> world center position for Orthogonal, Isometric, Pointy-Hex, and Flat-Hex grids.
ORRA_MODE_INLINE ModeF2 modeTileCoordToWorld2D( int32_t col, int32_t row, uint32_t topology, float tileW,
												float tileH ) {
	const float c = float( col );
	const float r = float( row );
	if ( topology == kTileTopologyIsometric ) {
		return ModeF2{ ( c - r ) * ( 0.5f * tileW ), ( c + r ) * ( 0.5f * tileH ) };
	}
	if ( topology == kTileTopologyHexPointy ) {
		const float offset = ( ( row & 1 ) != 0 ) ? ( 0.5f * tileW ) : 0.0f;
		return ModeF2{ c * tileW + offset, r * ( 0.75f * tileH ) };
	}
	if ( topology == kTileTopologyHexFlat ) {
		const float offset = ( ( col & 1 ) != 0 ) ? ( 0.5f * tileH ) : 0.0f;
		return ModeF2{ c * ( 0.75f * tileW ), r * tileH + offset };
	}
	return ModeF2{ ( c + 0.5f ) * tileW, ( r + 0.5f ) * tileH };
}

// Concentric gaze-tracked foveation tier classifier (0=1x1 inner, 1=2x2 mid, 2=4x4 outer).
ORRA_MODE_INLINE uint32_t modeClassifyFoveationTier( ModeF2 uv, ModeF2 gazeUv, float innerRadiusUv,
													 float midRadiusUv ) {
	const float dx = uv.x - gazeUv.x;
	const float dy = uv.y - gazeUv.y;
	const float dist = modeSqrt( dx * dx + dy * dy );
	if ( dist <= innerRadiusUv ) {
		return kFoveaRate1x1;
	}
	if ( dist <= midRadiusUv ) {
		return kFoveaRate2x2;
	}
	return kFoveaRate4x4;
}

} // namespace modes
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_MODES_STYLIZED_2D_PORTAL_XR_SENSOR_H
