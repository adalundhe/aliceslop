#pragma once
#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_HERO_LOOK_DEV_OPTICS_H
#define ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_HERO_LOOK_DEV_OPTICS_H

// ============================================================================
// Feature-Film Hero Corneal Refraction Caustics (Exact Snell IOR = 1.376),
// Anatomical Limbal Ring, Sclera Subsurface Scatter & Art-Directable
// Specular Eye Catchlights (64-Bit Light Linking)
//
// OrraMetal coordinate conventions:
//  - World space: right-handed Z-up, cm units
//  - Eye-local anatomy space: +Z_eye = optical gaze axis, +X_eye = lateral,
//    +Y_eye = superior (up), physical ocular anatomy dimensions in millimeters
//  - 100% generic engine code (namespace engine::render::lighting::cinema_frontier)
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
namespace render {
namespace lighting {
namespace cinema_frontier {

#ifdef __METAL_VERSION__
using HloF2 = float2;
using HloF3 = float3;
using HloF4 = float4;
using HloU4 = uint4;
#define ORRA_HLO_CONST constant
#define ORRA_HLO_THREAD thread
#else
using HloF2 = simd_float2;
using HloF3 = simd_float3;
using HloF4 = simd_float4;
using HloU4 = simd_uint4;
#define ORRA_HLO_CONST inline constexpr
#define ORRA_HLO_THREAD
#endif

ORRA_HLO_CONST float kHloPi = 3.14159265358979323846f;
ORRA_HLO_CONST float kHloTwoPi = 6.28318530717958647692f;
ORRA_HLO_CONST float kHloInvPi = 0.31830988618379067154f;
ORRA_HLO_CONST float kHloDegToRad = 0.01745329251994329577f;

// Standard 64-bit light linking bit matching OrraMetal's eye catchlight channel (1 << 2).
ORRA_HLO_CONST uint64_t kEyeChannelAll = ~uint64_t( 0u );
ORRA_HLO_CONST uint64_t kEyeChannelHeroBody = uint64_t( 1u ) << 1u;
ORRA_HLO_CONST uint64_t kEyeChannelCatchlight = uint64_t( 1u ) << 2u;
ORRA_HLO_CONST uint64_t kEyeChannelEnvironment = uint64_t( 1u ) << 4u;

enum EyeLightShape : uint32_t {
	kEyeLightDirectional = 0u,	// Studio key / directional light source
	kEyeLightRectCard = 1u,		// Rectangular softbox / StageCraft HDR light card
	kEyeLightRingLight = 2u,	// Circular beauty / portrait ring catchlight
	kEyeLightLedDomePanel = 3u, // Curved StageCraft LED volume panel reflection
};

enum EyeLightFlags : uint32_t {
	kEyeLightFlagNone = 0u,
	kEyeLightFlagIlluminatesIris = 1u << 0,
	kEyeLightFlagIlluminatesCatchlight = 1u << 1,
	kEyeLightFlagCatchlightOnly = 1u << 2, // Pure art-directable catchlight (no iris/skin spill)
};

enum EyeOpticsFlags : uint32_t {
	kEyeOpticsNone = 0u,
	kEyeOpticsEnabled = 1u << 0,
	kEyeOpticsCornealCaustics = 1u << 1,
	kEyeOpticsViewParallax = 1u << 2,
	kEyeOpticsLimbalRing = 1u << 3,
	kEyeOpticsScleraSss = 1u << 4,
	kEyeOpticsCatchlights = 1u << 5,
	kEyeOpticsFlatLambertianControl = 1u << 6, // Negative control: bypasses Snell corneal refraction!
};

enum EyeQueryFlags : uint32_t {
	kEyeQueryFlagNone = 0u,
	kEyeQueryFlagDirectIrisProbe = 1u << 0, // Query localXY is directly on iris plane (no view parallax shift)
	kEyeQueryFlagFlatLambertian = 1u << 1,	// Per-query flat Lambertian negative control
	kEyeQueryFlagNonEyeSurface = 1u << 2,	// Unlinked non-eye surface (skin/bg) for catchlight isolation tests
};

// Eye studio / StageCraft catchlight & key light record (96 bytes, 16-byte aligned).
struct EyeLightGpu {
	HloF4
		dirToLightAngularRad; // xyz = unit direction toward light in eye-local frame, w = angular radius (rad)
	HloF4 tangentHalfW;		  // xyz = unit tangent for rect/panel card, w = angular half-width (rad)
	HloF4 bitangentHalfH;	  // xyz = unit bitangent for rect/panel card, w = angular half-height (rad)
	HloF4 colorIntensity;	  // rgb = linear light color, w = illuminance/radiance intensity
	HloF4 catchlightParams;	  // x = catchlightGain, y = ringInnerRatio [0..0.95], z = softnessRad, w = reserved
	HloU4 metaAndChannels;	  // x = shape | (flags << 8), y = channelMaskLo, z = channelMaskHi, w = reserved
};
static_assert( sizeof( EyeLightGpu ) == 96, "EyeLightGpu must be exactly 96 bytes" );

// Uniform ocular anatomy & shading parameters (128 bytes).
struct HeroEyeUniforms {
	HloF4 corneaOptics; // x = corneaIor (1.376), y = corneaF0 (0.025), z = corneaRadiusMm (7.8), w =
						// eyeballRadiusMm (12.0)
	HloF4 irisAnatomy;	// x = irisRadiusMm (5.9), y = anteriorChamberDepthMm (3.1), z = irisConcavityMm (0.42),
						// w = defaultPupilMm (1.8)
	HloF4
		limbalCaustic; // x = limbalWidthMm, y = limbalDarkening, z = causticFocusGain, w = causticJacobianClamp
	HloF4 corneaAndSclera; // x = corneaRoughness, y = scleraSssWrap, z = scleraRoughness, w = reserved
	HloF4 scleraSssTint;   // rgb = vascular subsurface scatter tint, w = ambientEnvFloor
	HloU4 countsFlags;	   // x = lightCount, y = queryCount, z = snellNewtonIters, w = EyeOpticsFlags
	HloF4 reservedA;
	HloF4 reservedB;
};
static_assert( sizeof( HeroEyeUniforms ) == 128, "HeroEyeUniforms must be exactly 128 bytes" );

// Per-point hero eye surface evaluation query in eye-local anatomy space (112 bytes).
struct HeroEyeQuery {
	HloF4 localPosPupilMm; // xy = anterior eye-local offset (mm), z = pupilRadiusOverrideMm (<=0 uses default),
						   // w = reserved
	HloF4 viewDirEyeLocal; // xyz = unit view direction toward camera in eye-local frame, w =
						   // surfaceRoughnessOverride (<=0 default)
	HloF4 irisOuterRgb;	   // rgb = outer iris stroma albedo, w = collaretteRadiusFrac (default 0.48)
	HloF4 irisInnerRgb;	   // rgb = inner peripupillary iris albedo, w = fiberDetailStrength [0..1]
	HloF4 scleraAlbedoNrmX; // rgb = sclera albedo (ivory), w = nonEyeNormal.x (used only for
							// kEyeQueryFlagNonEyeSurface)
	HloF4 nonEyeNormalMeta; // xyz = surface normal for non-eye surface test, w = dielectric F0 override
	HloU4 channelMaskFlags; // x = receiverMaskLo, y = receiverMaskHi, z = EyeQueryFlags, w = reserved
};
static_assert( sizeof( HeroEyeQuery ) == 112, "HeroEyeQuery must be exactly 112 bytes" );

// Detailed hero eye shading result with separated optical channels (64 bytes).
struct HeroEyeResult {
	HloF4
		irisCausticRgb;	 // rgb = Snell-refracted iris stroma + caustic radiance, w = causticConcentrationFactor
	HloF4 scleraSssRgb;	 // rgb = sclera subsurface-scattered radiance, w = limbalRingFactor [0..1]
	HloF4 catchlightRgb; // rgb = art-directable corneal Fresnel specular catchlight, w = corneaFresnelF
	HloF4 totalRgb;		 // rgb = combined hero eye radiance, w = diagnostic region (0=pupil, 1=iris, 2=limbus,
						 // 3=sclera, 4=nonEye)
};
static_assert( sizeof( HeroEyeResult ) == 64, "HeroEyeResult must be exactly 64 bytes" );

// ============================================================================
// Portable CPU / Metal Math & Exact Snell Corneal-to-Iris Caustic Solver
// ============================================================================
inline float hloClamp( float x, float lo, float hi ) {
#ifdef __METAL_VERSION__
	return clamp( x, lo, hi );
#else
	return std::clamp( x, lo, hi );
#endif
}

inline float hloAbs( float x ) {
	return x < 0.0f ? -x : x;
}

inline float hloSqrt( float x ) {
#ifdef __METAL_VERSION__
	return sqrt( x > 0.0f ? x : 0.0f );
#else
	return std::sqrt( x > 0.0f ? x : 0.0f );
#endif
}

inline float hloSin( float x ) {
#ifdef __METAL_VERSION__
	return sin( x );
#else
	return std::sin( x );
#endif
}

inline float hloCos( float x ) {
#ifdef __METAL_VERSION__
	return cos( x );
#else
	return std::cos( x );
#endif
}

inline float hloAtan2( float y, float x ) {
#ifdef __METAL_VERSION__
	return atan2( y, x );
#else
	return std::atan2( y, x );
#endif
}

inline float hloExp( float x ) {
#ifdef __METAL_VERSION__
	return exp( x );
#else
	return std::exp( x );
#endif
}

inline float hloSmoothstep( float e0, float e1, float x ) {
	const float denom = e1 - e0;
	const float t = ( hloAbs( denom ) > 1e-7f ) ? hloClamp( ( x - e0 ) / denom, 0.0f, 1.0f ) : 0.0f;
	return t * t * ( 3.0f - 2.0f * t );
}

inline float hloDot3( HloF3 a, HloF3 b ) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline HloF3 hloNormalize3( HloF3 v ) {
	const float lenSq = hloDot3( v, v );
	if ( lenSq <= 1e-12f ) {
		return HloF3{ 0.0f, 0.0f, 1.0f };
	}
	const float inv = 1.0f / hloSqrt( lenSq );
	return HloF3{ v.x * inv, v.y * inv, v.z * inv };
}

inline float hloLuminance( HloF3 rgb ) {
	return 0.2126f * rgb.x + 0.7152f * rgb.y + 0.0722f * rgb.z;
}

inline bool hloChannelMasksOverlap( uint32_t aLo, uint32_t aHi, uint32_t bLo, uint32_t bHi ) {
	return ( ( aLo & bLo ) | ( aHi & bHi ) ) != 0u;
}

// Schlick Fresnel with physical cornea F0 (~0.025 for IOR 1.376).
inline float hloFresnelSchlick( float cosTheta, float f0 ) {
	const float m = hloClamp( 1.0f - cosTheta, 0.0f, 1.0f );
	const float m2 = m * m;
	return f0 + ( 1.0f - f0 ) * ( m2 * m2 * m );
}

// Convex anterior corneal dome height z(x, y) and outward unit normal N_c(x, y) in eye-local mm.
inline void hloCorneaDomeGeometry( HloF2 xyMm, float corneaRadiusMm, float acdMm, ORRA_HLO_THREAD float& outZMm,
								   ORRA_HLO_THREAD HloF3& outNormal ) {
	const float rc = corneaRadiusMm > 1.0f ? corneaRadiusMm : 7.8f;
	const float r2 = xyMm.x * xyMm.x + xyMm.y * xyMm.y;
	const float maxR2 = rc * rc * 0.96f;
	const float clampedR2 = r2 < maxR2 ? r2 : maxR2;
	const float dz = hloSqrt( rc * rc - clampedR2 );
	const float zCenter = acdMm - rc;
	outZMm = zCenter + dz;
	const float invR = 1.0f / rc;
	outNormal = hloNormalize3( HloF3{ xyMm.x * invR, xyMm.y * invR, dz * invR } );
}

// Recessed concave iris stroma surface height & inward-tilted unit normal N_iris(x, y).
inline void hloConcaveIrisGeometry( HloF2 xyMm, float irisRadiusMm, float concavityMm,
									ORRA_HLO_THREAD float& outZMm, ORRA_HLO_THREAD HloF3& outNormal ) {
	const float ri = irisRadiusMm > 0.5f ? irisRadiusMm : 5.9f;
	const float invRi2 = 1.0f / ( ri * ri );
	const float r2 = xyMm.x * xyMm.x + xyMm.y * xyMm.y;
	const float frac = hloClamp( 1.0f - r2 * invRi2, 0.0f, 1.0f );
	outZMm = -concavityMm * frac;
	// Gradient of S(x,y,z) = z - (concavity/R^2)*(x^2 + y^2) + concavity = 0 tilts inward toward optical axis!
	const float slope = -2.0f * concavityMm * invRi2;
	outNormal = hloNormalize3( HloF3{ slope * xyMm.x, slope * xyMm.y, 1.0f } );
}

// Exact Forward Snell Map F_L(xy_cornea) -> xy_iris (mm) for an incoming light ray with direction -L.
// Returns true if the incoming ray enters the anterior cornea cleanly and intersects the iris bowl.
inline bool hloForwardSnellCorneaToIris( HloF2 xyCorneaMm, HloF3 dirToLight, float corneaIor,
										 float corneaRadiusMm, float acdMm, float irisRadiusMm,
										 float concavityMm, ORRA_HLO_THREAD HloF2& outIrisXyMm,
										 ORRA_HLO_THREAD HloF3& outRefractedRay, ORRA_HLO_THREAD float& outCosI,
										 ORRA_HLO_THREAD float& outNz ) {
	float zDome = 0.0f;
	HloF3 nCornea{ 0.0f, 0.0f, 1.0f };
	hloCorneaDomeGeometry( xyCorneaMm, corneaRadiusMm, acdMm, zDome, nCornea );

	const float cosI = hloDot3( dirToLight, nCornea );
	outCosI = cosI;
	outNz = nCornea.z;
	if ( cosI <= 0.005f ) {
		outIrisXyMm = xyCorneaMm;
		outRefractedRay = HloF3{ 0.0f, 0.0f, -1.0f };
		return false;
	}

	const float eta = 1.0f / ( corneaIor > 1.0f ? corneaIor : 1.376f );
	const float sinT2 = eta * eta * ( 1.0f - cosI * cosI );
	const float cosT = hloSqrt( 1.0f - hloClamp( sinT2, 0.0f, 0.9999f ) );
	const float k = eta * cosI - cosT;
	const HloF3 tRay =
		hloNormalize3( HloF3{ -eta * dirToLight.x + k * nCornea.x, -eta * dirToLight.y + k * nCornea.y,
							  -eta * dirToLight.z + k * nCornea.z } );
	outRefractedRay = tRay;
	if ( tRay.z >= -0.05f ) {
		outIrisXyMm = xyCorneaMm;
		return false;
	}

	// Two-step exact intersection with concave iris bowl z = -concavity * (1 - r^2 / R^2)
	const float t0 = ( 0.0f - zDome ) / tRay.z;
	const HloF2 xy0{ xyCorneaMm.x + t0 * tRay.x, xyCorneaMm.y + t0 * tRay.y };
	float zIris = 0.0f;
	HloF3 unusedN{ 0.0f, 0.0f, 1.0f };
	hloConcaveIrisGeometry( xy0, irisRadiusMm, concavityMm, zIris, unusedN );
	const float t1 = ( zIris - zDome ) / tRay.z;
	outIrisXyMm = HloF2{ xyCorneaMm.x + t1 * tRay.x, xyCorneaMm.y + t1 * tRay.y };
	return true;
}

// Inverse Snell + Exact 2D Ray-Bundle Jacobian Caustic Concentration Solver!
// Finds corneal entry point C* whose refracted ray hits targetIrisXyMm and returns exact
// caustic irradiance factor = (1 - F) * (cosI / N_c.z) / max(|det J|, clamp) * dot(N_iris, -T) *
// limbalAperture.
inline float hloSolveCornealIrisCaustic( HloF2 targetIrisXyMm, HloF3 dirToLight, float corneaIor,
										 float corneaF0, float corneaRadiusMm, float acdMm, float irisRadiusMm,
										 float concavityMm, float jacobianClamp, uint32_t newtonIters,
										 ORRA_HLO_THREAD float& outRawFocusFactor ) {
	outRawFocusFactor = 0.0f;
	if ( dirToLight.z < -0.35f ) {
		return 0.0f;
	}

	// Physics-guided initial corneal entry guess along +L from iris point
	const float projScale = ( 0.65f * acdMm ) / ( dirToLight.z > 0.32f ? dirToLight.z : 0.32f );
	HloF2 xyC{ targetIrisXyMm.x + dirToLight.x * projScale, targetIrisXyMm.y + dirToLight.y * projScale };
	const float maxInitR = irisRadiusMm * 0.90f;
	const float initR = hloSqrt( xyC.x * xyC.x + xyC.y * xyC.y );
	if ( initR > maxInitR ) {
		const float s = maxInitR / initR;
		xyC = HloF2{ xyC.x * s, xyC.y * s };
	}

	const float h = 0.025f; // 25 micron finite-difference step for exact 2x2 Jacobian
	const float maxSolveR = corneaRadiusMm * 0.92f;
	HloF2 hit0 = targetIrisXyMm;
	HloF3 tRay{ 0.0f, 0.0f, -1.0f };
	float cosI = 0.0f;
	float nz = 1.0f;
	float detJ = 1.0f;

	const uint32_t iters = newtonIters > 1u ? ( newtonIters < 12u ? newtonIters : 12u ) : 5u;
	for ( uint32_t it = 0u; it < iters; ++it ) {
		const bool ok0 = hloForwardSnellCorneaToIris( xyC, dirToLight, corneaIor, corneaRadiusMm, acdMm,
													  irisRadiusMm, concavityMm, hit0, tRay, cosI, nz );
		HloF2 hitDx = hit0;
		HloF2 hitDy = hit0;
		HloF3 tmpR{ 0.0f, 0.0f, -1.0f };
		float tmpC = 0.0f;
		float tmpN = 1.0f;
		const bool okX =
			hloForwardSnellCorneaToIris( HloF2{ xyC.x + h, xyC.y }, dirToLight, corneaIor, corneaRadiusMm,
										 acdMm, irisRadiusMm, concavityMm, hitDx, tmpR, tmpC, tmpN );
		const bool okY =
			hloForwardSnellCorneaToIris( HloF2{ xyC.x, xyC.y + h }, dirToLight, corneaIor, corneaRadiusMm,
										 acdMm, irisRadiusMm, concavityMm, hitDy, tmpR, tmpC, tmpN );
		if ( !ok0 || !okX || !okY ) {
			// Pull gently back toward corneal apex where ray enters cleanly
			xyC = HloF2{ xyC.x * 0.72f, xyC.y * 0.72f };
			continue;
		}
		const float j00 = ( hitDx.x - hit0.x ) / h;
		const float j10 = ( hitDx.y - hit0.y ) / h;
		const float j01 = ( hitDy.x - hit0.x ) / h;
		const float j11 = ( hitDy.y - hit0.y ) / h;
		detJ = j00 * j11 - j01 * j10;
		if ( hloAbs( detJ ) < 1e-4f ) {
			break;
		}
		const float ex = targetIrisXyMm.x - hit0.x;
		const float ey = targetIrisXyMm.y - hit0.y;
		if ( ex * ex + ey * ey < 1e-5f ) {
			break;
		}
		const float invDet = 1.0f / detJ;
		float dx = ( j11 * ex - j01 * ey ) * invDet;
		float dy = ( -j10 * ex + j00 * ey ) * invDet;
		const float stepLen = hloSqrt( dx * dx + dy * dy );
		if ( stepLen > 1.25f ) {
			const float sc = 1.25f / stepLen;
			dx *= sc;
			dy *= sc;
		}
		xyC = HloF2{ xyC.x + dx, xyC.y + dy };
		const float rNow = hloSqrt( xyC.x * xyC.x + xyC.y * xyC.y );
		if ( rNow > maxSolveR ) {
			const float sc = maxSolveR / rNow;
			xyC = HloF2{ xyC.x * sc, xyC.y * sc };
		}
	}

	// Final exact forward evaluation & Jacobian verification at converged entry point C*
	const bool okFinal = hloForwardSnellCorneaToIris( xyC, dirToLight, corneaIor, corneaRadiusMm, acdMm,
													  irisRadiusMm, concavityMm, hit0, tRay, cosI, nz );
	if ( !okFinal || cosI <= 0.01f ) {
		return 0.0f;
	}
	const float resErrSq = ( targetIrisXyMm.x - hit0.x ) * ( targetIrisXyMm.x - hit0.x ) +
						   ( targetIrisXyMm.y - hit0.y ) * ( targetIrisXyMm.y - hit0.y );
	if ( resErrSq > 0.16f ) {
		// No unobstructed corneal ray reaches this iris point (limbal shadow!)
		return 0.0f;
	}

	// Smooth physical limbal corneal aperture occlusion: light cannot enter outside transparent cornea r >
	// irisRadiusMm
	const float entryR = hloSqrt( xyC.x * xyC.x + xyC.y * xyC.y );
	const float limbalAperture = 1.0f - hloSmoothstep( irisRadiusMm * 0.94f, irisRadiusMm * 1.03f, entryR );
	if ( limbalAperture <= 1e-4f ) {
		return 0.0f;
	}

	// Recompute exact Jacobian at converged solution
	HloF2 hitDx = hit0;
	HloF2 hitDy = hit0;
	HloF3 tmpR{ 0.0f, 0.0f, -1.0f };
	float tmpC = 0.0f;
	float tmpN = 1.0f;
	if ( hloForwardSnellCorneaToIris( HloF2{ xyC.x + h, xyC.y }, dirToLight, corneaIor, corneaRadiusMm, acdMm,
									  irisRadiusMm, concavityMm, hitDx, tmpR, tmpC, tmpN ) &&
		 hloForwardSnellCorneaToIris( HloF2{ xyC.x, xyC.y + h }, dirToLight, corneaIor, corneaRadiusMm, acdMm,
									  irisRadiusMm, concavityMm, hitDy, tmpR, tmpC, tmpN ) ) {
		const float j00 = ( hitDx.x - hit0.x ) / h;
		const float j10 = ( hitDx.y - hit0.y ) / h;
		const float j01 = ( hitDy.x - hit0.x ) / h;
		const float j11 = ( hitDy.y - hit0.y ) / h;
		detJ = j00 * j11 - j01 * j10;
	}

	const float absDetJ = hloAbs( detJ );
	const float clampedDet = absDetJ > jacobianClamp ? absDetJ : jacobianClamp;
	const float fresnelTrans = 1.0f - hloFresnelSchlick( cosI, corneaF0 );
	const float areaFocus = ( cosI / ( nz > 0.15f ? nz : 0.15f ) ) / clampedDet;
	outRawFocusFactor = areaFocus * limbalAperture;

	// Concave iris stroma normal cosine with incoming refracted ray (-tRay)
	float zIris = 0.0f;
	HloF3 nIris{ 0.0f, 0.0f, 1.0f };
	hloConcaveIrisGeometry( targetIrisXyMm, irisRadiusMm, concavityMm, zIris, nIris );
	const float irisCos = hloClamp( hloDot3( nIris, HloF3{ -tRay.x, -tRay.y, -tRay.z } ), 0.0f, 1.0f );

	return fresnelTrans * areaFocus * irisCos * limbalAperture;
}

} // namespace cinema_frontier
} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_HERO_LOOK_DEV_OPTICS_H
