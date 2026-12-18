#pragma once
#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_STAGE_CRAFT_LED_VOLUME_H
#define ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_STAGE_CRAFT_LED_VOLUME_H

// ============================================================================
// ILM StageCraft Curved Cylindrical LED Volume, Overhead "Chicken Coop"
// Ceiling Softbox, Camera-Tracked Inner Frustum, Virtual Gaffer Cards &
// 2D Hierarchical Warp-MIP GPU Importance Sampler
//
// OrraMetal coordinate conventions:
//  - Right-handed Z-up (+Z zenith, +X wall center forward, +Y left), cm units
//  - 100% generic engine code (namespace engine::render::lighting::cinema_frontier)
// ============================================================================

#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif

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
namespace render {
namespace lighting {
namespace cinema_frontier {

#ifdef __METAL_VERSION__
using CfF2 = float2;
using CfF3 = float3;
using CfF4 = float4;
using CfU4 = uint4;
#define ORRA_CF_CONST constant
#define ORRA_CF_THREAD thread
#else
using CfF2 = simd_float2;
using CfF3 = simd_float3;
using CfF4 = simd_float4;
using CfU4 = simd_uint4;
#define ORRA_CF_CONST inline constexpr
#define ORRA_CF_THREAD
#endif

ORRA_CF_CONST float kCfPi = 3.14159265358979323846f;
ORRA_CF_CONST float kCfTwoPi = 6.28318530717958647692f;
ORRA_CF_CONST float kCfHalfPi = 1.57079632679489661923f;
ORRA_CF_CONST float kCfInvPi = 0.31830988618379067154f;
ORRA_CF_CONST float kCfInvFourPi = 0.07957747154594766788f;
ORRA_CF_CONST float kCfDegToRad = 0.01745329251994329577f;
ORRA_CF_CONST float kCfRadToDeg = 57.2957795130823208768f;
ORRA_CF_CONST float kCfCmToM = 0.01f;
ORRA_CF_CONST float kCfMToCm = 100.0f;

// Default channel masks matching OrraMetal 64-bit light linking conventions.
ORRA_CF_CONST uint32_t kCfChannelAllBits = 0xFFFFFFFFu;

enum LedGafferCardType : uint32_t {
	kLedCardHdrLightCard = 0u,			 // Emissive HDR virtual light card placed on LED dome
	kLedCardDuvetyneBlackFlag = 1u,		 // Matte black negative-fill flag cutting wall spill
	kLedCardUnbleachedMuslinBounce = 2u, // Warm soft cotton muslin bounce fill
	kLedCardSilkDiffusionScrim = 3u,	 // Overhead/wall silk diffusion scrim (1/4, 1/2, Full Grid)
};

enum LedSilkDensity : uint32_t {
	kLedSilkQuarter = 0u,  // 1/4 Silk (-0.25 EV, gentle soften)
	kLedSilkHalf = 1u,	   // 1/2 Silk (-0.50 EV, medium soften)
	kLedSilkFullGrid = 2u, // Full Grid Cloth (-1.25 EV, heavy smooth diffusion)
};

enum LedCardPlacementMode : uint32_t {
	kLedPlaceDirection = 0u,	// Aimed at 3D unit dome direction + angular half-extents (rad)
	kLedPlaceCylinderWall = 1u, // Cylinder azimuth (rad) + normalized wall height [0..1]
	kLedPlaceCeiling = 2u,		// Overhead chicken-coop ceiling normalized coords [-1..1]
};

enum LedCardFlags : uint32_t {
	kLedCardFlagNone = 0u,
	kLedCardFlagElliptical = 1u << 0,
	kLedCardFlagVisibleToCamera = 1u << 1,
	kLedCardFlagVisibleToLighting = 1u << 2,
};

enum StageCraftEvalFlags : uint32_t {
	kStageEvalNone = 0u,
	kStageEvalEnabled = 1u << 0,
	kStageEvalInnerFrustumToLighting = 1u << 1,
	kStageEvalLedMoire = 1u << 2,
	kStageEvalOffAxisShift = 1u << 3,
	kStageEvalUniformControl = 1u << 4, // Negative/comparison control: uniform spherical MC
};

enum StageSurfaceRegion : uint32_t {
	kStageRegionOpenBay = 0u,
	kStageRegionCylinderWall = 1u,
	kStageRegionCeiling = 2u,
	kStageRegionFloor = 3u,
};

// Virtual Gaffer Element placed anywhere on the LED dome or ceiling (128 bytes = 1 Apple Silicon cache line).
struct LedGafferCard {
	CfF4 dirOrCoordHalfW; // Direction mode: xyz = unit dir, w = halfWidthRad;
						  // Wall mode: x = azRad, y = elevNorm01, z = 0, w = halfAzRad;
						  // Ceiling mode: x = uNorm[-1..1], y = vNorm[-1..1], z = 0, w = halfU
	CfF4 upOrAxisHalfH;	  // Direction mode: xyz = local up hint, w = halfHeightRad;
						  // Wall/Ceiling mode: w = halfElevNorm or halfV
	CfF4 colorBrightness; // rgb = linear color (post-Kelvin/tint), w = brightness / emission nits
	CfF4 shapingParams;	  // x = strength/opacity [0..1], y = feather01 [0.01..1],
						  // z = kelvin (diagnostic), w = silkDensity (0=1/4, 1=1/2, 2=FullGrid)
	CfU4 meta;			  // x = cardType, y = placementMode, z = flags, w = reserved
	uint32_t channelMaskLo;
	uint32_t channelMaskHi;
	float bounceAmbientDrive; // Extra ambient bounce coupling for muslin cards
	float rotationRad;		  // In-plane card roll rotation (radians)
	CfF4 reservedA;
	CfF4 reservedB;
};
static_assert( sizeof( LedGafferCard ) == 128, "LedGafferCard must be exactly 128 bytes" );

// Camera-tracked virtual frustum & stage geometry uniforms (256 bytes, 16-byte aligned).
struct StageCraftUniforms {
	CfF4 stageOriginRadius;		// xyz = stage floor center (cm), w = wallRadiusCm
	CfF4 wallGeom;				// x = wallHeightCm, y = wallHalfArcRad, z = ceilingRadiusCm, w = timeSec
	CfF4 outerTintBrightness;	// rgb = linear outer wall color tint, w = outerWallBrightness
	CfF4 outerHorizonAndFloor;	// rgb = outer wall horizon gradient tint, w = floorBounceAlbedo
	CfF4 ceilingTintBrightness; // rgb = linear ceiling softbox tint, w = ceilingBrightness
	CfF4 innerTintBrightness;	// rgb = inner frustum plate tint, w = innerFrustumBrightness
	CfF4 camPosOverscan;		// xyz = tracked camera world pos (cm), w = innerFrustumOverscan
	CfF4 camForwardTanX;		// xyz = unit camera forward, w = tan(halfHorizontalFov)
	CfF4 camRightTanY;			// xyz = unit camera right, w = tan(halfVerticalFov)
	CfF4 camUpFeather;			// xyz = unit camera up, w = featherRad
	CfF4 ledHardwareParams;		// x = pixelPitchMm, y = fillFactor, z = offAxisShiftStrength, w = focalMm
	CfU4 dimsA;					// x = wallWidth, y = wallHeight, z = ceilingDim, w = maxMipLevel
	CfU4 dimsB;					// x = innerWidth, y = innerHeight, z = cardCount, w = evalFlags
	CfU4 queryAndSampleCounts;	// x = queryCount, y = samplesPerQuery, z = frameSeed, w = reserved
	CfF4 diffuseEnvAvgRgb;		// rgb = dome average radiance hint for silk diffusion, w = epsFloor
	CfF4 reservedTail;
};
static_assert( sizeof( StageCraftUniforms ) == 256, "StageCraftUniforms must be exactly 256 bytes" );

// Surface lighting evaluation query (80 bytes).
struct StageSurfaceQuery {
	CfF4 posRough;		   // xyz = world position (cm), w = perceptual roughness [0..1]
	CfF4 normalMetal;	   // xyz = unit surface normal, w = metallic [0..1]
	CfF4 viewDirF0;		   // xyz = unit view direction toward camera, w = dielectric F0
	CfF4 albedoSampleSeed; // rgb = linear diffuse albedo [0..1], w = deterministic per-query seed
	CfU4 channelMaskFlags; // x = receiver mask lo32, y = receiver mask hi32, z = localFlags, w = reserved
};
static_assert( sizeof( StageSurfaceQuery ) == 80, "StageSurfaceQuery must be exactly 80 bytes" );

// Evaluated dome illumination result (48 bytes).
struct StageShadeResult {
	CfF4 diffuseRgb;  // rgb = importance-sampled diffuse reflected radiance, w = sampleWeightSum
	CfF4 specularRgb; // rgb = importance-sampled GGX specular reflected radiance, w = avgPdf
	CfF4 totalRgb;	  // rgb = total combined radiance, w = diagnostic luminance
};
static_assert( sizeof( StageShadeResult ) == 48, "StageShadeResult must be exactly 48 bytes" );

// Camera ray query onto physical LED volume wall/ceiling (48 bytes).
struct StageCameraRayQuery {
	CfF4 rayOriginPxPitch; // xyz = ray origin (cm), w = projected pixel footprint scale (mm at 1 m)
	CfF4 rayDirFocal;	   // xyz = unit ray direction, w = reserved
	CfU4 flagsMeta;		   // x = flags, y = reserved, z = reserved, w = reserved
};
static_assert( sizeof( StageCameraRayQuery ) == 48, "StageCameraRayQuery must be exactly 48 bytes" );

// Result of tracing a camera ray onto the LED volume (48 bytes).
struct StageCameraRayResult {
	CfF4 visibleRgb; // rgb = camera-visible LED radiance (with inner frustum + moire/off-axis), w = hitDistCm
	CfF4 innerOuterDiag; // x = innerFrustumMask [0..1], y = moireFactor, z = offAxisAngleRad, w = regionId
	CfF4 innerPlateRgb;	 // rgb = pure tracked inner frustum radiance (for A/B diagnostics), w = offAxisShift
};
static_assert( sizeof( StageCameraRayResult ) == 48, "StageCameraRayResult must be exactly 48 bytes" );

// Warp-MIP 4-level quad-packed threadgroup reduction uniforms (16 bytes).
struct StageWarpMipUniforms {
	uint32_t srcWidth;
	uint32_t srcHeight;
	uint32_t numLevels;
	uint32_t srcSplitMask; // bit 0 = src splitX, bit 1 = src splitY
};
static_assert( sizeof( StageWarpMipUniforms ) == 16, "StageWarpMipUniforms must be exactly 16 bytes" );

// ============================================================================
// Portable CPU / Metal Math & Planckian Blackbody + Duv Helpers
// ============================================================================
inline float cfClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float cfAbs( float x ) {
	return x < 0.0f ? -x : x;
}

inline float cfSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float cfSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float cfCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float cfAcos( float x ) {
	const float c = cfClamp( x, -1.0f, 1.0f );
#ifdef __METAL_VERSION__
	return acos( c );
#else
	return std::acos( c );
#endif
}

inline float cfAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float cfExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float cfExp2( float x ) {
#ifdef __METAL_VERSION__
	return exp2( x );
#else
	return std::exp2( x );
#endif
}

inline float cfSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( cfAbs( denom ) > 1e-7f ) ? cfClamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

inline float cfDot3( CfF3 a, CfF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline CfF3 cfCross3( CfF3 a, CfF3 b ) {
	return CfF3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline CfF3 cfNormalize3( CfF3 v ) {
	const float lenSq = cfDot3( v, v );
	if ( lenSq <= 1e-12f ) {
		return CfF3{ 1.0f, 0.0f, 0.0f };
	}
	const float inv = 1.0f / cfSqrt( lenSq );
	return CfF3{ v.x * inv, v.y * inv, v.z * inv };
}

inline float cfLuminance( CfF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

// Kang et al. (2002) CIE 1931 Planckian locus + CIE 1960 UCS +/-Duv green/magenta tint -> linear Rec.709 RGB
// normalized to unit Rec.709 luminance (0.2126*R + 0.7152*G + 0.0722*B == 1.0).
inline CfF3 cfKelvinDuvToLinearRgb( float kelvin, float duv ) {
	const float T = cfClamp( kelvin, 1667.0f, 25000.0f );
	const float invT = 1000.0f / T;
	const float invT2 = invT * invT;
	const float invT3 = invT2 * invT;

	float xc = 0.0f;
	if ( T <= 4000.0f ) {
		xc = -0.2661239f * invT3 - 0.2343589f * invT2 + 0.8776956f * invT + 0.179910f;
	} else {
		xc = -3.0258469f * invT3 + 2.1070379f * invT2 + 0.2226347f * invT + 0.240390f;
	}

	const float x2 = xc * xc;
	const float x3 = x2 * xc;
	float yc = 0.0f;
	if ( T <= 2222.0f ) {
		yc = -1.1063814f * x3 - 1.34811020f * x2 + 2.18555832f * xc - 0.20219683f;
	} else if ( T <= 4000.0f ) {
		yc = -0.9549476f * x3 - 1.37418593f * x2 + 2.09137015f * xc - 0.16748867f;
	} else {
		yc = 3.0817580f * x3 - 5.87338670f * x2 + 3.75112997f * xc - 0.37001483f;
	}

	// Apply CIE 1960 UCS Duv shift orthogonal to the Planckian locus (+Duv -> green, -Duv -> magenta).
	if ( cfAbs( duv ) > 1e-6f ) {
		const float denomUcs = -2.0f * xc + 12.0f * yc + 3.0f;
		const float u0 = ( 4.0f * xc ) / ( denomUcs > 1e-5f ? denomUcs : 1e-5f );
		const float v0 = ( 6.0f * yc ) / ( denomUcs > 1e-5f ? denomUcs : 1e-5f );
		// Approximate normal to Planckian locus in CIE 1960 (u, v) space
		const float duvClamped = cfClamp( duv, -0.05f, 0.05f );
		const float u1 = u0 - duvClamped * 0.60f;
		const float v1 = v0 + duvClamped * 0.80f;
		const float invD = 1.0f / ( 2.0f * u1 - 8.0f * v1 + 4.0f );
		xc = cfClamp( 3.0f * u1 * invD, 0.05f, 0.75f );
		yc = cfClamp( 2.0f * v1 * invD, 0.05f, 0.75f );
	}

	const float Y = 1.0f;
	const float X = ( yc > 1e-5f ) ? ( Y * xc / yc ) : 1.0f;
	const float Z = ( yc > 1e-5f ) ? ( Y * ( 1.0f - xc - yc ) / yc ) : 1.0f;

	// CIE XYZ -> Linear Rec.709 / sRGB matrix (D65)
	float r = 3.2404542f * X - 1.5371385f * Y - 0.4985314f * Z;
	float g = -0.9692660f * X + 1.8760108f * Y + 0.0415560f * Z;
	float b = 0.0556434f * X - 0.2040259f * Y + 1.0572252f * Z;
	r = r > 0.0f ? r : 0.0f;
	g = g > 0.0f ? g : 0.0f;
	b = b > 0.0f ? b : 0.0f;

	const float lum = cfLuminance( CfF3{ r, g, b } );
	if ( lum <= 1e-6f ) {
		return CfF3{ 1.0f, 1.0f, 1.0f };
	}
	const float invLum = 1.0f / lum;
	return CfF3{ r * invLum, g * invLum, b * invLum };
}

// Equirectangular dome UV <-> Z-up unit direction.
// u in [0, 1) -> phi in [-pi, pi) with u = 0.5 pointing +X (wall center).
// v in [0, 1] -> theta in [0, pi] with v = 0 pointing +Z (ceiling zenith).
inline CfF3 stageDomeUvToDir( CfF2 uv, ORRA_CF_THREAD float& outSinTheta ) {
	const float phi = ( uv.x - 0.5f ) * kCfTwoPi;
	const float theta = cfClamp( uv.y, 1e-4f, 1.0f - 1e-4f ) * kCfPi;
	const float sinT = cfSin( theta );
	const float cosT = cfCos( theta );
	outSinTheta = sinT;
	return CfF3{ sinT * cfCos( phi ), sinT * cfSin( phi ), cosT };
}

inline CfF2 stageDirToDomeUv( CfF3 dir ) {
	const CfF3 d = cfNormalize3( dir );
	const float phi = cfAtan2( d.y, d.x );
	const float theta = cfAcos( d.z );
	return CfF2{ phi / kCfTwoPi + 0.5f, theta * kCfInvPi };
}

// Compute exact Silk Diffusion Scrim transmission (in linear gain) and diffusion soften factor.
inline void stageSilkParameters( uint32_t silkDensity, ORRA_CF_THREAD float& outTransmission,
								 ORRA_CF_THREAD float& outDiffusionBlend ) {
	if ( silkDensity == kLedSilkQuarter ) {
		outTransmission = 0.8408964f; // 2^(-0.25) = -1/4 stop
		outDiffusionBlend = 0.28f;
	} else if ( silkDensity == kLedSilkHalf ) {
		outTransmission = 0.7071068f; // 2^(-0.50) = -1/2 stop
		outDiffusionBlend = 0.54f;
	} else {
		outTransmission = 0.4204482f; // 2^(-1.25) = Full Grid Cloth (-1.25 stops)
		outDiffusionBlend = 0.82f;
	}
}

// Evaluate coverage mask [0..1] of a virtual gaffer card for dome ray direction & cylinder/ceiling coords.
inline float stageEvalGafferCardMask( LedGafferCard card, CfF3 dir, uint32_t region, float wallAzRad,
									  float wallElev01, CfF2 ceilingUvNorm ) {
	const uint32_t mode = card.meta.y;
	const uint32_t flags = card.meta.z;
	const float feather = cfClamp( card.shapingParams.y, 0.01f, 1.0f );
	float lx = 0.0f;
	float ly = 0.0f;
	float hx = 0.1f;
	float hy = 0.1f;

	if ( mode == kLedPlaceDirection ) {
		const CfF3 cDir =
			cfNormalize3( CfF3{ card.dirOrCoordHalfW.x, card.dirOrCoordHalfW.y, card.dirOrCoordHalfW.z } );
		const float cosAng = cfDot3( dir, cDir );
		if ( cosAng <= 0.0f ) {
			return 0.0f;
		}
		CfF3 upHint{ card.upOrAxisHalfH.x, card.upOrAxisHalfH.y, card.upOrAxisHalfH.z };
		if ( cfDot3( upHint, upHint ) < 1e-4f ) {
			upHint = ( cfAbs( cDir.z ) < 0.95f ) ? CfF3{ 0.0f, 0.0f, 1.0f } : CfF3{ 1.0f, 0.0f, 0.0f };
		}
		const CfF3 right = cfNormalize3( cfCross3( upHint, cDir ) );
		const CfF3 up = cfCross3( cDir, right );
		const float invCos = 1.0f / ( cosAng > 0.05f ? cosAng : 0.05f );
		// Gnomonic tangent angles around card center direction
		const float gx = cfAtan2( cfDot3( dir, right ), cosAng );
		const float gy = cfAtan2( cfDot3( dir, up ), cosAng );
		const float cr = cfCos( card.rotationRad );
		const float sr = cfSin( card.rotationRad );
		lx = gx * cr + gy * sr;
		ly = -gx * sr + gy * cr;
		hx = card.dirOrCoordHalfW.w > 1e-4f ? card.dirOrCoordHalfW.w : 1e-4f;
		hy = card.upOrAxisHalfH.w > 1e-4f ? card.upOrAxisHalfH.w : 1e-4f;
		(void)invCos;
	} else if ( mode == kLedPlaceCylinderWall ) {
		if ( region != kStageRegionCylinderWall ) {
			return 0.0f;
		}
		float dAz = wallAzRad - card.dirOrCoordHalfW.x;
		if ( dAz > kCfPi ) {
			dAz -= kCfTwoPi;
		} else if ( dAz < -kCfPi ) {
			dAz += kCfTwoPi;
		}
		const float dEl = wallElev01 - card.dirOrCoordHalfW.y;
		const float cr = cfCos( card.rotationRad );
		const float sr = cfSin( card.rotationRad );
		lx = dAz * cr + dEl * sr;
		ly = -dAz * sr + dEl * cr;
		hx = card.dirOrCoordHalfW.w > 1e-4f ? card.dirOrCoordHalfW.w : 1e-4f;
		hy = card.upOrAxisHalfH.w > 1e-4f ? card.upOrAxisHalfH.w : 1e-4f;
	} else {
		if ( region != kStageRegionCeiling ) {
			return 0.0f;
		}
		const float du = ceilingUvNorm.x - card.dirOrCoordHalfW.x;
		const float dv = ceilingUvNorm.y - card.dirOrCoordHalfW.y;
		const float cr = cfCos( card.rotationRad );
		const float sr = cfSin( card.rotationRad );
		lx = du * cr + dv * sr;
		ly = -du * sr + dv * cr;
		hx = card.dirOrCoordHalfW.w > 1e-4f ? card.dirOrCoordHalfW.w : 1e-4f;
		hy = card.upOrAxisHalfH.w > 1e-4f ? card.upOrAxisHalfH.w : 1e-4f;
	}

	const float nx = cfAbs( lx ) / hx;
	const float ny = cfAbs( ly ) / hy;
	const float inner = cfClamp( 1.0f - feather, 0.0f, 0.99f );

	if ( ( flags & kLedCardFlagElliptical ) != 0u ) {
		const float r = cfSqrt( nx * nx + ny * ny );
		return 1.0f - cfSmoothstep( inner, 1.0f, r );
	}
	const float mx = 1.0f - cfSmoothstep( inner, 1.0f, nx );
	const float my = 1.0f - cfSmoothstep( inner, 1.0f, ny );
	return mx * my;
}

// Compute camera-tracked Inner Frustum mask [0..1] and perspective UV [0..1]^2 for any 3D wall point.
inline float stageProjectInnerFrustum( CfF3 worldPt, StageCraftUniforms u, ORRA_CF_THREAD CfF2& outNdcUv ) {
	const CfF3 camPos{ u.camPosOverscan.x, u.camPosOverscan.y, u.camPosOverscan.z };
	const CfF3 camFwd{ u.camForwardTanX.x, u.camForwardTanX.y, u.camForwardTanX.z };
	const CfF3 camRight{ u.camRightTanY.x, u.camRightTanY.y, u.camRightTanY.z };
	const CfF3 camUp{ u.camUpFeather.x, u.camUpFeather.y, u.camUpFeather.z };

	const CfF3 rel{ worldPt.x - camPos.x, worldPt.y - camPos.y, worldPt.z - camPos.z };
	const float zCam = cfDot3( rel, camFwd );
	if ( zCam <= 1.0f ) {
		outNdcUv = CfF2{ 0.5f, 0.5f };
		return 0.0f;
	}

	const float overscan = cfClamp( u.camPosOverscan.w, 1.0f, 2.0f );
	const float tanX = ( u.camForwardTanX.w > 1e-4f ? u.camForwardTanX.w : 0.5f ) * overscan;
	const float tanY = ( u.camRightTanY.w > 1e-4f ? u.camRightTanY.w : 0.3f ) * overscan;
	const float ndcX = cfDot3( rel, camRight ) / ( zCam * tanX );
	const float ndcY = cfDot3( rel, camUp ) / ( zCam * tanY );
	outNdcUv = CfF2{ 0.5f * ndcX + 0.5f, 0.5f * ndcY + 0.5f };

	const float featherNorm = cfClamp( u.camUpFeather.w / ( tanX > 0.1f ? tanX : 0.1f ), 0.01f, 0.45f );
	const float edgeDist = ( cfAbs( ndcX ) > cfAbs( ndcY ) ) ? cfAbs( ndcX ) : cfAbs( ndcY );
	return 1.0f - cfSmoothstep( 1.0f - featherNorm, 1.0f, edgeDist );
}

} // namespace cinema_frontier
} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_STAGE_CRAFT_LED_VOLUME_H
