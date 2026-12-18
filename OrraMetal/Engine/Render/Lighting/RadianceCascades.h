#pragma once
#ifndef ORRA_RENDER_LIGHTING_RADIANCE_CASCADES_H
#define ORRA_RENDER_LIGHTING_RADIANCE_CASCADES_H

// ============================================================================
// Radiance Cascades Global Illumination (Alexander Sannikov 2023-2025)
//
// Penumbra Theorem Invariant across every cascade c in [0, numCascades):
//   spatial_probes(c) * angular_bins(c) = W0 * H0 * M0^2 = CONSTANT
//   - Probe grid in XY halves per cascade:   (W_c, H_c) = (W0 >> c, H0 >> c)
//   - Octahedral S^2 angular grid doubles:   M_c = M0 << c  (A_c = M_c^2 = 4^c * M0^2)
//   - Interval length scales by 4^c:         [t_start(c), t_end(c)] with exact continuity
//   - Bilinear Fix: traces exact probe-to-parent-endpoint segments A -> B_k to eliminate
//     light leaking across thin dynamic occluders while preserving razor-sharp contact
//     shadows and smooth area-light penumbras in 1 frame with zero noise & zero TAA lag.
//
// OrraMetal coordinate conventions:
//   - Right-handed Z-up (+Z zenith, +X forward, +Y lateral), units in centimetres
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

#ifdef __METAL_VERSION__
using RcF2 = float2;
using RcF3 = float3;
using RcF4 = float4;
using RcU4 = uint4;
#define ORRA_RC_CONST constant
#else
using RcF2 = simd_float2;
using RcF3 = simd_float3;
using RcF4 = simd_float4;
using RcU4 = simd_uint4;
#define ORRA_RC_CONST inline constexpr
#endif

ORRA_RC_CONST float kRcPi = 3.14159265358979323846f;
ORRA_RC_CONST float kRcTwoPi = 6.28318530717958647692f;
ORRA_RC_CONST float kRcInvPi = 0.31830988618379067154f;
ORRA_RC_CONST float kRcEps = 1e-5f;

ORRA_RC_CONST uint32_t kRcMaxCascades = 6u;
ORRA_RC_CONST uint32_t kRcMaxPrimitives = 512u;

enum RcPrimitiveType : uint32_t {
	kRcPrimBox = 0u,	 // Axis-aligned box (walls, pillars, destructible masonry)
	kRcPrimSphere = 1u,	 // Sphere (orbs, torches, explosions, area light proxies)
	kRcPrimCapsule = 2u, // Vertical/oriented capsule (columns, lamp posts, character blockers)
};

enum RcPrimitiveFlags : uint32_t {
	kRcFlagNone = 0u,
	kRcFlagOccluder = 1u << 0,
	kRcFlagEmissive = 1u << 1,
	kRcFlagDynamic = 1u << 2,
};

enum RcUniformFlags : uint32_t {
	kRcUniformNone = 0u,
	kRcUniformBilinearFix = 1u << 0,
	kRcUniformMultiBounce = 1u << 1,
	kRcUniformHasSky = 1u << 2,
};

// Dynamic analytic scene primitive (64 bytes, 16-byte aligned, cache-line friendly).
// Box:     centerRadius.xyz = center (cm), halfExtentType.xyz = half-extents (cm)
// Sphere:  centerRadius.xyz = center (cm), centerRadius.w = radius (cm)
// Capsule: centerRadius.xyz = endpoint A (cm), centerRadius.w = radius (cm),
//          halfExtentType.xyz = endpoint B (cm)
struct RcPrimitive {
	RcF4 centerRadius;	 // xyz = center or endpoint A (cm), w = radius (cm)
	RcF4 halfExtentType; // xyz = half-extents or endpoint B (cm), w = RcPrimitiveType as float
	RcF4 albedoFlags;	 // rgb = diffuse albedo [0..1], w = RcPrimitiveFlags bitmask as float
	RcF4 emissiveRough;	 // rgb = linear HDR emission radiance, w = roughness [0..1]
};
static_assert( sizeof( RcPrimitive ) == 64, "RcPrimitive must be 64 bytes" );

// Uniform parameters for Radiance Cascades trace/merge and diffuse/glossy resolve.
struct RcUniforms {
	RcF4 worldOriginCm;	   // xyz = probe volume lower corner (cm), w = cascade0RangeCm (r0)
	RcF4 worldSpanCm;	   // xyz = probe volume span (cm), w = multiBounceGain [0..1]
	RcU4 baseGridMeta;	   // x = W0, y = H0, z = D0 (slices), w = M0 (cascade 0 oct dim)
	RcU4 cascadeMeta;	   // x = currentCascade, y = numCascades, z = primitiveCount, w = RcUniformFlags
	RcF4 skyZenithColor;   // rgb = upper hemisphere sky radiance, w = skyIntensity
	RcF4 skyHorizonColor;  // rgb = horizon/ground bounce radiance, w = normalBiasCm
	RcF4 prevFeedbackMeta; // x = hasPrevIrradiance (0/1), y = glossyProbeCascade, z = frameIndex, w = reserved
};
static_assert( sizeof( RcUniforms ) == 112, "RcUniforms layout mismatch" );

// Query point for arbitrary 3D world-space diffuse + glossy GI evaluation.
struct RcQuery {
	RcF4 worldPosRough; // xyz = world position (cm), w = perceptual roughness [0..1]
	RcF4 normalPad;		// xyz = unit surface normal (Z-up), w = normalOffsetCm
	RcF4 viewDirPad;	// xyz = unit view direction toward camera, w = reserved
};
static_assert( sizeof( RcQuery ) == 48, "RcQuery layout mismatch" );

// Resolved diffuse irradiance and glossy reflection radiance for a query point.
struct RcQueryResult {
	RcF4 diffuseIrradiance; // rgb = diffuse irradiance E(x, N) (divide by pi for Lambert), w = avgTransmittance
	RcF4 glossyRadiance;	// rgb = glossy reflection radiance L(x, R, rough), w = reserved
};
static_assert( sizeof( RcQueryResult ) == 32, "RcQueryResult layout mismatch" );

// Exact Penumbra-Theorem cascade interval bounds (4^c geometric progression):
//   tStart(0) = 0
//   tStart(c) = r0 * (4^c - 1) / 3
//   tEnd(c)   = r0 * (4^(c+1) - 1) / 3 = tStart(c + 1)
// Guarantees zero gap and zero double-counting across cascade transitions.
inline float rcCascadeStartCm( uint32_t cascadeIdx, float r0Cm ) {
	if ( cascadeIdx == 0u ) {
		return 0.0f;
	}
	const float p4 = float( 1u << ( 2u * cascadeIdx ) );
	return r0Cm * ( p4 - 1.0f ) * ( 1.0f / 3.0f );
}

inline float rcCascadeEndCm( uint32_t cascadeIdx, float r0Cm ) {
	const float p4 = float( 1u << ( 2u * ( cascadeIdx + 1u ) ) );
	return r0Cm * ( p4 - 1.0f ) * ( 1.0f / 3.0f );
}

// Octahedral mapping: uv in [-1, 1]^2 <-> unit direction on S^2 (Z-up).
// Projected areas vary across the octants.
inline RcF3 rcOctDecode( RcF2 e ) {
	const float absX = e.x < 0.0f ? -e.x : e.x;
	const float absY = e.y < 0.0f ? -e.y : e.y;
	float z = 1.0f - absX - absY;
	float x = e.x;
	float y = e.y;
	if ( z < 0.0f ) {
		const float oldX = x;
		const float oldY = y;
		x = ( 1.0f - ( oldY < 0.0f ? -oldY : oldY ) ) * ( oldX >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( oldX < 0.0f ? -oldX : oldX ) ) * ( oldY >= 0.0f ? 1.0f : -1.0f );
	}
	const float invLen = 1.0f / (
#ifdef __METAL_VERSION__
									sqrt( max( x * x + y * y + z * z, 1e-12f ) )
#else
									std::sqrt( std::max( x * x + y * y + z * z, 1e-12f ) )
#endif
								);
	return RcF3{ x * invLen, y * invLen, z * invLen };
}

inline RcF2 rcOctEncode( RcF3 n ) {
	const float absSum =
		( n.x < 0.0f ? -n.x : n.x ) + ( n.y < 0.0f ? -n.y : n.y ) + ( n.z < 0.0f ? -n.z : n.z );
	const float invSum = absSum > 1e-8f ? ( 1.0f / absSum ) : 0.0f;
	float x = n.x * invSum;
	float y = n.y * invSum;
	if ( n.z < 0.0f ) {
		const float oldX = x;
		const float oldY = y;
		x = ( 1.0f - ( oldY < 0.0f ? -oldY : oldY ) ) * ( oldX >= 0.0f ? 1.0f : -1.0f );
		y = ( 1.0f - ( oldX < 0.0f ? -oldX : oldX ) ) * ( oldY >= 0.0f ? 1.0f : -1.0f );
	}
	return RcF2{ x, y };
}

// Compute unit ray direction for angular cell (au, av) in an M x M octahedral grid.
inline RcF3 rcOctCellDir( uint32_t au, uint32_t av, uint32_t angDim ) {
	const float invM = 1.0f / float( angDim );
	const float u = ( ( float( au ) + 0.5f ) * invM ) * 2.0f - 1.0f;
	const float v = ( ( float( av ) + 0.5f ) * invM ) * 2.0f - 1.0f;
	return rcOctDecode( RcF2{ u, v } );
}

// Fast O(1) octahedral direction -> flat angular cell index in [0, angDim * angDim).
inline uint32_t rcOctCellFlatIndex( RcF3 dir, uint32_t angDim ) {
	if ( angDim <= 1u ) {
		return 0u;
	}
	const RcF2 uv = rcOctEncode( dir );
	const float dimF = float( angDim );
	const float fx = ( uv.x * 0.5f + 0.5f ) * dimF;
	const float fy = ( uv.y * 0.5f + 0.5f ) * dimF;
	const uint32_t maxIdx = angDim - 1u;
	const uint32_t ux = ( fx <= 0.0f ) ? 0u : ( fx >= dimF ? maxIdx : uint32_t( fx ) );
	const uint32_t uy = ( fy <= 0.0f ) ? 0u : ( fy >= dimF ? maxIdx : uint32_t( fy ) );
	return uy * angDim + ux;
}

// Probe world center for cascade c probe (px, py, pz).
inline RcF3 rcProbeWorldPos( uint32_t px, uint32_t py, uint32_t pz, uint32_t gridW, uint32_t gridH,
							 uint32_t gridD, RcF3 originCm, RcF3 spanCm ) {
	const float fx = ( float( px ) + 0.5f ) / float( gridW );
	const float fy = ( float( py ) + 0.5f ) / float( gridH );
	const float fz = ( float( pz ) + 0.5f ) / float( gridD );
	return RcF3{ originCm.x + fx * spanCm.x, originCm.y + fy * spanCm.y, originCm.z + fz * spanCm.z };
}

#undef ORRA_RC_CONST

} // namespace lighting
} // namespace render
} // namespace engine

#endif // ORRA_RENDER_LIGHTING_RADIANCE_CASCADES_H
