#pragma once
#ifndef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
#define ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED

// ============================================================================
// OrraMetal Shared C++20 / Metal 3.1 Steep Parallax Occlusion Mapping (POM),
// Horizon Self-Shadowing & Virtual Interior Depth Parallax Reprojection
//
// Zero-allocation, grazing-clamped, distance-faded physical relief parallax
// shared across Engine default shading (AaaShadingModels, SubstrateMaterial)
// and scene surfaces. Compiles cleanly under C++20 (-Wall -Wextra -Werror)
// and Metal 3.1 (-std=metal3.1 -fmetal-math-mode=safe -Wall -Werror).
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
namespace parallax {

#ifdef __METAL_VERSION__
using Vec2 = float2;
using Vec3 = float3;
inline float prClamp( float x, float lo, float hi ) { return clamp( x, lo, hi ); }
inline float prAbs( float x ) { return abs( x ); }
inline float prMax( float a, float b ) { return max( a, b ); }
inline float prMin( float a, float b ) { return min( a, b ); }
inline float prDot3( Vec3 a, Vec3 b ) { return dot( a, b ); }
inline float prLen2( Vec2 v ) { return length( v ); }
inline float prSmoothstep( float e0, float e1, float x ) { return smoothstep( e0, e1, x ); }
#else
using Vec2 = simd_float2;
using Vec3 = simd_float3;
inline float prClamp( float x, float lo, float hi ) noexcept { return std::clamp( x, lo, hi ); }
inline float prAbs( float x ) noexcept { return std::fabs( x ); }
inline float prMax( float a, float b ) noexcept { return std::max( a, b ); }
inline float prMin( float a, float b ) noexcept { return std::min( a, b ); }
inline float prDot3( Vec3 a, Vec3 b ) noexcept { return simd_dot( a, b ); }
inline float prLen2( Vec2 v ) noexcept { return simd_length( v ); }
inline float prSmoothstep( float e0, float e1, float x ) noexcept {
	const float denom = prMax( e1 - e0, 1e-6f );
	const float t = prClamp( ( x - e0 ) / denom, 0.0f, 1.0f );
	return t * t * ( 3.0f - 2.0f * t );
}
#endif

struct ParallaxReliefSample {
	Vec2 uv;
	float height01;        // 1.0 = outer surface crown, 0.0 = deepest recess
	float recessDepthCm;   // physical depth below outer plane along -N (cm)
	float selfShadow01;    // 1.0 = lit, 0.0 = occluded by relief ridge
};

// Smooth distance LOD fade so far surfaces skip POM with zero sub-pixel aliasing.
inline float distanceFade( float footprint, float fadeStart, float fadeEnd ) {
	return 1.0f - prSmoothstep( fadeStart, fadeEnd, footprint );
}

// Compute the 3D virtual world point seen along -V behind a planar opening/glass
// at perpendicular interior depth `perpDepthCm` (used for parallax-exact temporal motion!).
inline Vec3 virtualInteriorPoint( Vec3 surfacePosCm, Vec3 viewDirToCam, Vec3 surfaceNormal, float perpDepthCm ) {
	const float cosTheta = prMax( 0.035f, prAbs( prDot3( viewDirToCam, surfaceNormal ) ) );
	const float rayTravelCm = prMax( perpDepthCm, 0.0f ) / cosTheta;
	return surfacePosCm - viewDirToCam * rayTravelCm;
}

// Project view ray V (pointing surface -> camera) into a UV chart using screen-space
// position & UV differentials (exact for arbitrary chart scale and handedness!).
// Returns UV offset per unit physical depth along -N (in same world length units as dPdx/dPdy).
inline Vec2 uvParallaxPerDepth( Vec3 V, Vec3 N, Vec3 dPdx, Vec3 dPdy, Vec2 dUvdx, Vec2 dUvdy,
								float minCosTheta = 0.28f ) {
	const float ndv = prDot3( V, N );
	if ( ndv <= 0.02f ) {
		return Vec2{ 0.0f, 0.0f };
	}
	const Vec3 viewDir = V / prMax( ndv, minCosTheta );
	// Solve viewDirTangent = a * dPdx + b * dPdy in the tangent plane of N:
	//   [dPdx.dPdx  dPdx.dPdy] [a] = [dPdx.V_t]
	//   [dPdx.dPdy  dPdy.dPdy] [b]   [dPdy.V_t]
	const Vec3 vt = viewDir - N * prDot3( viewDir, N );
	const float g00 = prDot3( dPdx, dPdx );
	const float g01 = prDot3( dPdx, dPdy );
	const float g11 = prDot3( dPdy, dPdy );
	const float det = g00 * g11 - g01 * g01;
	if ( prAbs( det ) <= 1e-12f ) {
		return Vec2{ 0.0f, 0.0f };
	}
	const float r0 = prDot3( dPdx, vt );
	const float r1 = prDot3( dPdy, vt );
	const float invDet = 1.0f / det;
	const float a = ( g11 * r0 - g01 * r1 ) * invDet;
	const float b = ( g00 * r1 - g01 * r0 ) * invDet;
	// Going INTO the surface along -V shifts UV by -(a * dUvdx + b * dUvdy) per unit depth!
	return -( dUvdx * a + dUvdy * b );
}

#ifdef __METAL_VERSION__
// Adaptive grazing-clamped Steep POM + secant refinement over a texture2d_array height channel
// (channelSel: 0=R, 3=A). Uses explicit gradient2d so hardware mip LOD stays continuous!
inline ParallaxReliefSample steepPomArray( texture2d_array<float> map, sampler s, uint slice, float2 baseUv,
										   float2 duvDx, float2 duvDy, float2 uvPerCm, float maxDepthCm,
										   float fade01, uint channelSel, uint numSteps = 6u ) {
	ParallaxReliefSample out{ baseUv, 1.0f, 0.0f, 1.0f };
	const float effDepth = maxDepthCm * saturate( fade01 );
	if ( effDepth <= 1e-4f || dot( uvPerCm, uvPerCm ) <= 1e-12f ) {
		return out;
	}
	// Limit total UV displacement to prevent runaway streaks at extreme grazing angles.
	float2 totalDelta = uvPerCm * effDepth;
	const float maxUvSpan = max( length( duvDx ), length( duvDy ) ) * 24.0f + 0.08f;
	const float deltaLen = length( totalDelta );
	if ( deltaLen > maxUvSpan ) {
		totalDelta *= ( maxUvSpan / deltaLen );
	}
	const gradient2d grad( duvDx, duvDy );
	const uint steps = clamp( numSteps, 3u, 12u );
	const float layerStep = 1.0f / float( steps );
	const float2 uvStep = totalDelta * layerStep;

	float curLayer = 0.0f; // 0 = outer surface crown (height 1.0), 1 = full recess (height 0.0)
	float2 curUv = baseUv;
	float4 sampleVal = map.sample( s, curUv, slice, grad );
	float curDepth = 1.0f - saturate( ( channelSel == 0u ) ? sampleVal.r : sampleVal.a );
	float prevDepth = curDepth;
	float prevLayer = 0.0f;

	for ( uint i = 0u; i < steps; ++i ) {
		if ( curLayer >= curDepth ) {
			break;
		}
		prevLayer = curLayer;
		prevDepth = curDepth;
		curUv += uvStep;
		curLayer += layerStep;
		sampleVal = map.sample( s, curUv, slice, grad );
		curDepth = 1.0f - saturate( ( channelSel == 0u ) ? sampleVal.r : sampleVal.a );
	}

	// Exact linear secant interpolation between bracketing height-field samples (zero stair-stepping!).
	const float afterDiff = curDepth - curLayer;
	const float beforeDiff = prevDepth - prevLayer;
	const float denom = afterDiff - beforeDiff;
	const float w = ( abs( denom ) > 1e-5f ) ? saturate( afterDiff / denom ) : 0.0f;
	const float2 prevUv = curUv - uvStep;
	out.uv = mix( curUv, prevUv, w );
	const float hitDepth01 = saturate( mix( curDepth, prevDepth, w ) );
	out.height01 = 1.0f - hitDepth01;
	out.recessDepthCm = hitDepth01 * effDepth;
	return out;
}

// Adaptive grazing-clamped Steep POM + secant refinement over a 2D height map texture.
inline ParallaxReliefSample steepPom2D( texture2d<float> map, sampler s, float2 baseUv, float2 duvDx, float2 duvDy,
										float2 uvPerCm, float maxDepthCm, float fade01, uint channelSel,
										uint numSteps = 6u ) {
	ParallaxReliefSample out{ baseUv, 1.0f, 0.0f, 1.0f };
	const float effDepth = maxDepthCm * saturate( fade01 );
	if ( effDepth <= 1e-4f || dot( uvPerCm, uvPerCm ) <= 1e-12f ) {
		return out;
	}
	float2 totalDelta = uvPerCm * effDepth;
	const float maxUvSpan = max( length( duvDx ), length( duvDy ) ) * 24.0f + 0.08f;
	const float deltaLen = length( totalDelta );
	if ( deltaLen > maxUvSpan ) {
		totalDelta *= ( maxUvSpan / deltaLen );
	}
	const gradient2d grad( duvDx, duvDy );
	const uint steps = clamp( numSteps, 3u, 12u );
	const float layerStep = 1.0f / float( steps );
	const float2 uvStep = totalDelta * layerStep;

	float curLayer = 0.0f;
	float2 curUv = baseUv;
	float4 sampleVal = map.sample( s, curUv, grad );
	float curDepth = 1.0f - saturate( ( channelSel == 0u ) ? sampleVal.r : sampleVal.a );
	float prevDepth = curDepth;
	float prevLayer = 0.0f;

	for ( uint i = 0u; i < steps; ++i ) {
		if ( curLayer >= curDepth ) {
			break;
		}
		prevLayer = curLayer;
		prevDepth = curDepth;
		curUv += uvStep;
		curLayer += layerStep;
		sampleVal = map.sample( s, curUv, grad );
		curDepth = 1.0f - saturate( ( channelSel == 0u ) ? sampleVal.r : sampleVal.a );
	}

	const float afterDiff = curDepth - curLayer;
	const float beforeDiff = prevDepth - prevLayer;
	const float denom = afterDiff - beforeDiff;
	const float w = ( abs( denom ) > 1e-5f ) ? saturate( afterDiff / denom ) : 0.0f;
	const float2 prevUv = curUv - uvStep;
	out.uv = mix( curUv, prevUv, w );
	const float hitDepth01 = saturate( mix( curDepth, prevDepth, w ) );
	out.height01 = 1.0f - hitDepth01;
	out.recessDepthCm = hitDepth01 * effDepth;
	return out;
}
#else
// Portable CPU reference Steep POM evaluator (takes any height01(simd_float2) callable -> 1.0 crown, 0.0 recess).
template <typename HeightFn>
inline ParallaxReliefSample evalSteepPomCpu( Vec2 baseUv, Vec2 uvPerCm, float maxDepthCm, float fade01,
											 HeightFn&& heightFn, uint32_t numSteps = 8u ) {
	ParallaxReliefSample out{ baseUv, 1.0f, 0.0f, 1.0f };
	const float effDepth = maxDepthCm * prClamp( fade01, 0.0f, 1.0f );
	if ( effDepth <= 1e-4f || simd_dot( uvPerCm, uvPerCm ) <= 1e-12f ) {
		return out;
	}
	const uint32_t steps = std::clamp( numSteps, 3u, 16u );
	const float layerStep = 1.0f / float( steps );
	const Vec2 uvStep = ( uvPerCm * effDepth ) * layerStep;

	float curLayer = 0.0f;
	Vec2 curUv = baseUv;
	float curDepth = 1.0f - prClamp( heightFn( curUv ), 0.0f, 1.0f );
	float prevDepth = curDepth;
	float prevLayer = 0.0f;
	for ( uint32_t i = 0u; i < steps; ++i ) {
		if ( curLayer >= curDepth ) {
			break;
		}
		prevLayer = curLayer;
		prevDepth = curDepth;
		curUv += uvStep;
		curLayer += layerStep;
		curDepth = 1.0f - prClamp( heightFn( curUv ), 0.0f, 1.0f );
	}
	const float afterDiff = curDepth - curLayer;
	const float beforeDiff = prevDepth - prevLayer;
	const float denom = afterDiff - beforeDiff;
	const float w = ( prAbs( denom ) > 1e-5f ) ? prClamp( afterDiff / denom, 0.0f, 1.0f ) : 0.0f;
	const Vec2 prevUv = curUv - uvStep;
	out.uv = curUv + ( prevUv - curUv ) * w;
	const float hitDepth01 = prClamp( curDepth + ( prevDepth - curDepth ) * w, 0.0f, 1.0f );
	out.height01 = 1.0f - hitDepth01;
	out.recessDepthCm = hitDepth01 * effDepth;
	return out;
}
#endif

} // namespace parallax
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
