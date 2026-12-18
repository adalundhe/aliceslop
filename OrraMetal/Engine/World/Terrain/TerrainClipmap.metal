#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_WORLD_TERRAIN_CLIPMAP_H
#include "TerrainClipmap.h"
#endif

#ifndef ORRA_PHYSICS_DEFORMATION_NESTED_CLIPMAP_H
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h"
#endif

namespace engine {
namespace world {
namespace terrain {

// Bit-for-bit layout-compatible with MTLQuadTessellationFactorsHalf (12 bytes).
struct ClipmapTessFactorsHalf {
	half edgeTessellationFactor[4];
	half insideTessellationFactor[2];
};

struct ClipmapVertexOut {
	float4 clipPos [[position]];
	float3 worldPosCm;
	float3 worldNormal;
	float2 heightUv;
	float morphFactor;
	float ringIndex;
	float wetness;
	float compaction;
};

struct ClipmapSurfaceSample {
	float heightCm;
	float microDispCm;
	float deformHeightCm;
	float wetness;
	float compaction;
};

// ----------------------------------------------------------------------------
// Procedural Tileable Rock / Gravel / Mud Micro-Displacement Helpers
// ----------------------------------------------------------------------------

inline float2 clipmapHash22( int2 p ) {
	uint3 v = uint3( uint32_t( p.x ), uint32_t( p.y ), uint32_t( p.x * 374761393 + p.y * 668265263 ) );
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v ^= v >> 16u;
	return float2( v.xy & 0x00ffffffu ) * ( 1.0f / 16777216.0f );
}

inline float clipmapValueNoise2D( float2 p ) {
	const int2 i0 = int2( floor( p ) );
	const float2 f = p - float2( i0 );
	const float2 u = f * f * ( 3.0f - 2.0f * f );
	const float a = clipmapHash22( i0 + int2( 0, 0 ) ).x;
	const float b = clipmapHash22( i0 + int2( 1, 0 ) ).x;
	const float c = clipmapHash22( i0 + int2( 0, 1 ) ).x;
	const float d = clipmapHash22( i0 + int2( 1, 1 ) ).x;
	return mix( mix( a, b, u.x ), mix( c, d, u.x ), u.y );
}

// Analytical value noise + exact smoothstep derivatives (du = 6*f*(1-f)): returns (value, dVal/dp.x,
// dVal/dp.y).
inline float3 clipmapValueNoise2DGrad( float2 p ) {
	const int2 i0 = int2( floor( p ) );
	const float2 f = p - float2( i0 );
	const float2 u = f * f * ( 3.0f - 2.0f * f );
	const float2 du = 6.0f * f * ( 1.0f - f );
	const float a = clipmapHash22( i0 + int2( 0, 0 ) ).x;
	const float b = clipmapHash22( i0 + int2( 1, 0 ) ).x;
	const float c = clipmapHash22( i0 + int2( 0, 1 ) ).x;
	const float d = clipmapHash22( i0 + int2( 1, 1 ) ).x;
	const float k1 = b - a;
	const float k2 = c - a;
	const float k3 = a - b - c + d;
	const float val = a + k1 * u.x + k2 * u.y + k3 * u.x * u.y;
	const float ddx = ( k1 + k3 * u.y ) * du.x;
	const float ddy = ( k2 + k3 * u.x ) * du.y;
	return float3( val, ddx, ddy );
}

inline float2 clipmapWorldToHeightUv( float2 worldXYCm, constant ClipmapFrameParams& params ) {
	const float2 span = max( params.heightOriginSpanCm.zw, float2( 1.0f ) );
	return ( worldXYCm - params.heightOriginSpanCm.xy ) / span;
}

inline float clipmapStepToHeightLod( float stepCm, constant ClipmapFrameParams& params,
									 texture2d<float, access::sample> heightTex ) {
	const float texelCm = max( params.heightScaleMeta.w, 1.0f );
	const float maxMip = float( max( heightTex.get_num_mip_levels(), 1u ) - 1u );
	return clamp( log2( max( stepCm / texelCm, 1.0f ) ), 0.0f, maxMip );
}

inline float clipmapSampleBaseHeightCm( float2 worldXYCm, constant ClipmapFrameParams& params,
										texture2d<float, access::sample> heightTex,
										float lodLevel = 0.0f ) {
	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear,
								mip_filter::linear );
	const float2 uv = clipmapWorldToHeightUv( worldXYCm, params );
	const float maxMip = float( max( heightTex.get_num_mip_levels(), 1u ) - 1u );
	const float clampedLod = clamp( lodLevel, 0.0f, maxMip );
	const float2 rawRg = heightTex.sample( clampLin, uv, level( clampedLod ) ).rg;
	// Supports both R32Float heightfields (G == 0) and RG32Float min-max height pyramids
	// (where mip 0 stores (h, h) and coarser mips store (minH, maxH)).
	const bool isMinMaxRg =
		( clampedLod > 1e-4f ) && ( rawRg.y >= rawRg.x ) && ( rawRg.y != 0.0f || rawRg.x == 0.0f );
	const float raw = isMinMaxRg ? ( 0.5f * ( rawRg.x + rawRg.y ) ) : rawRg.x;
	return raw * params.heightScaleMeta.x + params.heightScaleMeta.y;
}

// Evaluates pre-faded procedural micro-displacement value in cm (called only when dist < microFadeEndCm).
inline float clipmapMicroDisplacementPreFadeCm( float2 worldXYCm, float slopeFactor, float ampFadeCm,
												float rawFreq ) {
	const float freq = max( rawFreq, 1e-5f );
	const float2 p = worldXYCm * freq;
	const float n0 = clipmapValueNoise2D( p );
	const float n1 = clipmapValueNoise2D( p * 2.13f + float2( 17.3f, -9.1f ) );
	const float n2 = clipmapValueNoise2D( p * 4.41f + float2( -31.7f, 22.9f ) );

	const float gravel = ( n0 * 0.55f + n1 * 0.30f + n2 * 0.15f ) * 2.0f - 1.0f;
	const float ridge0 = 1.0f - abs( n0 * 2.0f - 1.0f );
	const float ridge1 = 1.0f - abs( n1 * 2.0f - 1.0f );
	const float rock = ( ridge0 * ridge0 * 0.65f + ridge1 * ridge1 * 0.35f ) * 2.0f - 1.0f;

	return mix( gravel, rock, saturate( slopeFactor ) ) * ampFadeCm;
}

// Analytical value + XY gradient (cm, dH/dx, dH/dy) of procedural micro-displacement in ONE noise pass!
inline float3 clipmapMicroDisplacementValGrad( float2 worldXYCm, float slopeFactor, float ampFadeCm,
											   float rawFreq ) {
	const float freq = max( rawFreq, 1e-5f );
	const float2 p = worldXYCm * freq;
	const float3 g0 = clipmapValueNoise2DGrad( p );
	const float3 g1 = clipmapValueNoise2DGrad( p * 2.13f + float2( 17.3f, -9.1f ) );
	const float3 g2 = clipmapValueNoise2DGrad( p * 4.41f + float2( -31.7f, 22.9f ) );

	const float2 dn0 = g0.yz * freq;
	const float2 dn1 = g1.yz * ( 2.13f * freq );
	const float2 dn2 = g2.yz * ( 4.41f * freq );

	const float gravel = ( g0.x * 0.55f + g1.x * 0.30f + g2.x * 0.15f ) * 2.0f - 1.0f;
	const float2 dGravel = ( dn0 * 0.55f + dn1 * 0.30f + dn2 * 0.15f ) * 2.0f;

	const float s0 = g0.x * 2.0f - 1.0f;
	const float s1 = g1.x * 2.0f - 1.0f;
	const float ridge0 = 1.0f - abs( s0 );
	const float ridge1 = 1.0f - abs( s1 );
	const float rock = ( ridge0 * ridge0 * 0.65f + ridge1 * ridge1 * 0.35f ) * 2.0f - 1.0f;
	const float sign0 = ( s0 >= 0.0f ) ? 1.0f : -1.0f;
	const float sign1 = ( s1 >= 0.0f ) ? 1.0f : -1.0f;
	const float2 dRock =
		( dn0 * ( -4.0f * ridge0 * sign0 * 0.65f ) + dn1 * ( -4.0f * ridge1 * sign1 * 0.35f ) ) * 2.0f;

	const float sf = saturate( slopeFactor );
	const float val = mix( gravel, rock, sf ) * ampFadeCm;
	const float2 grad = mix( dGravel, dRock, sf ) * ampFadeCm;
	return float3( val, grad.x, grad.y );
}

// World-space procedural micro-displacement (rock ridges on steep slopes, gravel/mud
// ripples on flat ground). Depends strictly on worldXYCm and camera distance (never
// discrete ring index) so Ring L and Ring L+1 evaluate identically along shared seams.
inline float clipmapMicroDisplacementCm( float2 worldXYCm, float slopeFactor,
										 constant ClipmapFrameParams& params ) {
	const float ampCm = params.microParams.x;
	if ( ampCm <= 1e-5f )
		return 0.0f;
	const float2 camDelta = worldXYCm - params.cameraPosCm.xy;
	const float dist2 = dot( camDelta, camDelta );
	const float fadeEnd = params.microParams.w;
	if ( dist2 >= fadeEnd * fadeEnd )
		return 0.0f;
	const float fade = 1.0f - clipmapSmoothstep( params.microParams.z, fadeEnd, sqrt( dist2 ) );
	if ( fade <= 1e-5f )
		return 0.0f;
	return clipmapMicroDisplacementPreFadeCm( worldXYCm, slopeFactor, ampCm * fade, params.microParams.y );
}

// Samples rolling toroidal local mass-conserving DeformationField + Wetness RT around player.
// RGBA16Float: R = depression (<=0 cm), G = mass-conserving raised rim (>=0 cm),
//              B = pooled surface wetness [0..1], A = snow/mud compaction [0..1].
inline float3 clipmapSampleDeformationState( float2 worldXYCm, constant ClipmapFrameParams& params,
											 texture2d<float, access::sample> deformTex ) {
	if ( params.deformWindowCm.w <= 0.0f || params.deformWindowCm.z <= 1.0f )
		return float3( 0.0f );
	const float extentCm = params.deformWindowCm.z;
	const float halfExt = extentCm * 0.5f;
	const float2 localCm = worldXYCm - params.deformWindowCm.xy;
	const float2 normOffset = abs( localCm ) / halfExt;
	const float maxAxis = max( normOffset.x, normOffset.y );
	if ( maxAxis >= 1.0f )
		return float3( 0.0f );

	const float edgeFade = 1.0f - clipmapSmoothstep( 0.85f, 1.0f, maxAxis );
	const float2 toroidalUv = fract( worldXYCm / extentCm );
	constexpr sampler repeatLin( coord::normalized, address::repeat, filter::linear, mip_filter::linear,
								 max_anisotropy( 16 ) );
	const float4 d = deformTex.sample( repeatLin, toroidalUv, level( 0.0f ) );
	return float3( ( d.r + d.g ) * edgeFade, saturate( d.b ) * edgeFade, saturate( d.a ) * edgeFade );
}

// Authoritative 3-cascade poroelastic deformation channels unpacked from NestedDeformationClipmap.
struct ClipmapNestedDeformChannels {
	float depressCm;	   // <= 0 cm: -(plasticDepthMm + elasticDeflectionMm) * 0.1
	float rimCm;		   // >= 0 cm: rimHeightMm * 0.1
	float squeezedWaterMm; // >= 0 mm: Biot/Darcy squeezed surface water film
	float compaction01;	   // [0..1]
	uint32_t cascadeIndex; // 0 = 1.5 cm, 1 = 6 cm, 2 = 24 cm, 3 = outside all cascades
	float validWeight;	   // [0..1]
};

inline ClipmapNestedDeformChannels
clipmapSampleSingleNestedCascade( float2 worldXYCm, int32_t originCellX, int32_t originCellY, float invPitchCm,
								  uint32_t cascadeIdx, texture2d<float, access::read> stateTex,
								  texture2d<float, access::read> auxTex, thread float& outEdgeDistCells ) {
	ClipmapNestedDeformChannels out;
	out.depressCm = 0.0f;
	out.rimCm = 0.0f;
	out.squeezedWaterMm = 0.0f;
	out.compaction01 = 0.0f;
	out.cascadeIndex = 3u;
	out.validWeight = 0.0f;
	outEdgeDistCells = 0.0f;

	const float maxCoord = float( engine::physics::deformation::multiscale::kNestedGridSize - 1u );
	const float fx = worldXYCm.x * invPitchCm - float( originCellX ) - 0.5f;
	const float fy = worldXYCm.y * invPitchCm - float( originCellY ) - 0.5f;
	if ( fx < 0.0f || fy < 0.0f || fx >= maxCoord || fy >= maxCoord )
		return out;

	outEdgeDistCells = min( min( fx, maxCoord - fx ), min( fy, maxCoord - fy ) );

	const int32_t ix = int32_t( floor( fx ) );
	const int32_t iy = int32_t( floor( fy ) );
	const float tx = fx - float( ix );
	const float ty = fy - float( iy );

	const uint mask = engine::physics::deformation::multiscale::kNestedGridMask;
	const uint x0 = uint( originCellX + ix ) & mask;
	const uint y0 = uint( originCellY + iy ) & mask;
	const uint x1 = ( x0 + 1u ) & mask;
	const uint y1 = ( y0 + 1u ) & mask;

	const float4 st00 = stateTex.read( uint2( x0, y0 ) );
	const float4 st10 = stateTex.read( uint2( x1, y0 ) );
	const float4 st01 = stateTex.read( uint2( x0, y1 ) );
	const float4 st11 = stateTex.read( uint2( x1, y1 ) );
	const float4 st = mix( mix( st00, st10, tx ), mix( st01, st11, tx ), ty );

	const float4 ax00 = auxTex.read( uint2( x0, y0 ) );
	const float4 ax10 = auxTex.read( uint2( x1, y0 ) );
	const float4 ax01 = auxTex.read( uint2( x0, y1 ) );
	const float4 ax11 = auxTex.read( uint2( x1, y1 ) );
	const float4 ax = mix( mix( ax00, ax10, tx ), mix( ax01, ax11, tx ), ty );

	out.depressCm = -max( 0.0f, st.x + st.y ) * kDeformMmToCm;
	out.rimCm = max( 0.0f, ax.x ) * kDeformMmToCm;
	out.squeezedWaterMm = max( 0.0f, ax.y );
	out.compaction01 = saturate( st.z );
	out.cascadeIndex = cascadeIdx;
	out.validWeight = 1.0f;
	return out;
}

inline ClipmapNestedDeformChannels clipmapBlendNestedChannels( ClipmapNestedDeformChannels fine,
															   ClipmapNestedDeformChannels coarse,
															   float wFine ) {
	ClipmapNestedDeformChannels out = fine;
	out.depressCm = mix( coarse.depressCm, fine.depressCm, wFine );
	out.rimCm = mix( coarse.rimCm, fine.rimCm, wFine );
	out.squeezedWaterMm = mix( coarse.squeezedWaterMm, fine.squeezedWaterMm, wFine );
	out.compaction01 = mix( coarse.compaction01, fine.compaction01, wFine );
	out.validWeight = mix( coarse.validWeight, fine.validWeight, wFine );
	return out;
}

// Evaluates the authoritative 3-cascade NestedDeformationClipmap using identical toroidal bilinear
// sampling and `cascade_blend_tiles` cross-cascade blending to `sampleNestedDeformationBatchKernel`.
inline ClipmapNestedDeformChannels clipmapSampleNestedDeformationChannels(
	float2 worldXYCm, constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& u,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2 ) {
	const float blendCells =
		( u.invPitchCm[3] > 0.0f )
			? u.invPitchCm[3]
			: ( u.pitchCm[3] * float( engine::physics::deformation::multiscale::kNestedTileSize ) );

	float edge0 = 0.0f;
	ClipmapNestedDeformChannels s = clipmapSampleSingleNestedCascade(
		worldXYCm, u.originCellX[0], u.originCellY[0], u.invPitchCm[0], 0u, state0, aux0, edge0 );
	if ( s.validWeight > 0.5f ) {
		if ( blendCells > 0.0f && edge0 < blendCells ) {
			float edge1 = 0.0f;
			const ClipmapNestedDeformChannels coarse = clipmapSampleSingleNestedCascade(
				worldXYCm, u.originCellX[1], u.originCellY[1], u.invPitchCm[1], 1u, state1, aux1, edge1 );
			if ( coarse.validWeight > 0.5f )
				s = clipmapBlendNestedChannels( s, coarse, smoothstep( 0.0f, blendCells, edge0 ) );
		}
		return s;
	}

	float edge1 = 0.0f;
	s = clipmapSampleSingleNestedCascade( worldXYCm, u.originCellX[1], u.originCellY[1], u.invPitchCm[1], 1u,
										  state1, aux1, edge1 );
	if ( s.validWeight > 0.5f ) {
		if ( blendCells > 0.0f && edge1 < blendCells ) {
			float edge2 = 0.0f;
			const ClipmapNestedDeformChannels coarse = clipmapSampleSingleNestedCascade(
				worldXYCm, u.originCellX[2], u.originCellY[2], u.invPitchCm[2], 2u, state2, aux2, edge2 );
			if ( coarse.validWeight > 0.5f )
				s = clipmapBlendNestedChannels( s, coarse, smoothstep( 0.0f, blendCells, edge1 ) );
		}
		return s;
	}

	float edge2 = 0.0f;
	return clipmapSampleSingleNestedCascade( worldXYCm, u.originCellX[2], u.originCellY[2], u.invPitchCm[2], 2u,
											 state2, aux2, edge2 );
}

// Samples authoritative 3-cascade NestedDeformationClipmap directly:
// returns float3(netDispCm, wetness01, compaction01), where netDispCm = netDisplacementMm * 0.1f.
inline float3 clipmapSampleNestedDeformation(
	float2 worldXYCm, constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& u,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2 ) {
	const ClipmapNestedDeformChannels ch =
		clipmapSampleNestedDeformationChannels( worldXYCm, u, state0, aux0, state1, aux1, state2, aux2 );
	return float3( ch.depressCm + ch.rimCm, clipmapWaterMmToWetness01( ch.squeezedWaterMm ), ch.compaction01 );
}

// Shared streamed heightfield + distance-gated procedural micro-displacement evaluator: returns (baseH,
// microH).
inline float2 clipmapEvalBaseAndMicroHeightCm( float2 worldXYCm, constant ClipmapFrameParams& params,
											   texture2d<float, access::sample> heightTex,
											   float heightLod = 0.0f ) {
	const float baseH = clipmapSampleBaseHeightCm( worldXYCm, params, heightTex, heightLod );
	float microH = 0.0f;
	const float ampCm = params.microParams.x;
	if ( ampCm > 1e-5f ) {
		const float2 camDelta = worldXYCm - params.cameraPosCm.xy;
		const float dist2 = dot( camDelta, camDelta );
		const float fadeEnd = params.microParams.w;
		if ( dist2 < fadeEnd * fadeEnd ) {
			const float fade = 1.0f - clipmapSmoothstep( params.microParams.z, fadeEnd, sqrt( dist2 ) );
			if ( fade > 1e-5f ) {
				const float eps = max( params.heightScaleMeta.w, 50.0f );
				const float invEps = 1.0f / eps;
				const float hx =
					clipmapSampleBaseHeightCm( worldXYCm + float2( eps, 0.0f ), params, heightTex, heightLod );
				const float hy =
					clipmapSampleBaseHeightCm( worldXYCm + float2( 0.0f, eps ), params, heightTex, heightLod );
				const float grad = length( float2( ( hx - baseH ) * invEps, ( hy - baseH ) * invEps ) );
				const float slopeFactor = saturate( grad * 1.25f );
				microH = clipmapMicroDisplacementPreFadeCm( worldXYCm, slopeFactor, ampCm * fade,
															params.microParams.y );
			}
		}
	}
	return float2( baseH, microH );
}

// Complete terrain surface sample (cm, Z-up): streamed heightfield + distance-gated procedural
// micro-displacement + rolling local mass-conserving footprint & wetness RT.
inline ClipmapSurfaceSample clipmapEvalSurface( float2 worldXYCm, constant ClipmapFrameParams& params,
												texture2d<float, access::sample> heightTex,
												texture2d<float, access::sample> deformTex,
												float heightLod = 0.0f ) {
	const float2 baseMicro = clipmapEvalBaseAndMicroHeightCm( worldXYCm, params, heightTex, heightLod );
	const float3 deform = clipmapSampleDeformationState( worldXYCm, params, deformTex );
	ClipmapSurfaceSample s;
	s.heightCm = baseMicro.x + baseMicro.y + deform.x;
	s.microDispCm = baseMicro.y;
	s.deformHeightCm = deform.x;
	s.wetness = deform.y;
	s.compaction = deform.z;
	return s;
}

// Zero-copy authoritative terrain surface sample reading 3-cascade NestedDeformationClipmap directly
// without requiring an intermediate deformTex sync pass.
inline ClipmapSurfaceSample clipmapEvalSurfaceNested(
	float2 worldXYCm, constant ClipmapFrameParams& params, texture2d<float, access::sample> heightTex,
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2, float heightLod = 0.0f ) {
	const float2 baseMicro = clipmapEvalBaseAndMicroHeightCm( worldXYCm, params, heightTex, heightLod );
	const float3 deform = ( params.deformWindowCm.w > 0.0f )
							  ? clipmapSampleNestedDeformation( worldXYCm, deformLookup, state0, aux0, state1,
																aux1, state2, aux2 )
							  : float3( 0.0f );
	ClipmapSurfaceSample s;
	s.heightCm = baseMicro.x + baseMicro.y + deform.x;
	s.microDispCm = baseMicro.y;
	s.deformHeightCm = deform.x;
	s.wetness = deform.y;
	s.compaction = deform.z;
	return s;
}

inline float clipmapEvalHeightCm( float2 worldXYCm, constant ClipmapFrameParams& params,
								  texture2d<float, access::sample> heightTex,
								  texture2d<float, access::sample> deformTex, float heightLod = 0.0f ) {
	return clipmapEvalSurface( worldXYCm, params, heightTex, deformTex, heightLod ).heightCm;
}

inline float clipmapEvalHeightNestedCm(
	float2 worldXYCm, constant ClipmapFrameParams& params, texture2d<float, access::sample> heightTex,
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2, float heightLod = 0.0f ) {
	return clipmapEvalSurfaceNested( worldXYCm, params, heightTex, deformLookup, state0, aux0, state1, aux1,
									 state2, aux2, heightLod )
		.heightCm;
}

inline float2 clipmapEvalBaseAndMicroGradient( float2 worldXYCm, float eps, constant ClipmapFrameParams& params,
											   texture2d<float, access::sample> heightTex,
											   float heightLod = 0.0f ) {
	const float inv2Eps = 0.5f / eps;
	const float hL = clipmapSampleBaseHeightCm( worldXYCm - float2( eps, 0.0f ), params, heightTex, heightLod );
	const float hR = clipmapSampleBaseHeightCm( worldXYCm + float2( eps, 0.0f ), params, heightTex, heightLod );
	const float hD = clipmapSampleBaseHeightCm( worldXYCm - float2( 0.0f, eps ), params, heightTex, heightLod );
	const float hU = clipmapSampleBaseHeightCm( worldXYCm + float2( 0.0f, eps ), params, heightTex, heightLod );
	float2 dh = float2( ( hR - hL ) * inv2Eps, ( hU - hD ) * inv2Eps );

	const float ampCm = params.microParams.x;
	if ( ampCm > 1e-5f ) {
		const float2 camDelta = worldXYCm - params.cameraPosCm.xy;
		const float dist2 = dot( camDelta, camDelta );
		const float fadeEnd = params.microParams.w;
		if ( dist2 < fadeEnd * fadeEnd ) {
			const float fade = 1.0f - clipmapSmoothstep( params.microParams.z, fadeEnd, sqrt( dist2 ) );
			if ( fade > 1e-5f ) {
				const float slopeFactor = saturate( length( dh ) * 1.25f );
				const float3 microValGrad = clipmapMicroDisplacementValGrad(
					worldXYCm, slopeFactor, ampCm * fade, params.microParams.y );
				dh += microValGrad.yz;
			}
		}
	}
	return dh;
}

// Analytical derivative terrain normal: 4 base height taps + 1 analytical noise derivative eval
// (only inside microFadeEndCm) + local deform gradient (only inside rolling deformation window).
inline float3 clipmapEvalNormal( float2 worldXYCm, float sampleStepCm, constant ClipmapFrameParams& params,
								 texture2d<float, access::sample> heightTex,
								 texture2d<float, access::sample> deformTex, float heightLod = 0.0f ) {
	const float eps = max( sampleStepCm * 0.5f, 25.0f );
	const float inv2Eps = 0.5f / eps;
	float2 dh = clipmapEvalBaseAndMicroGradient( worldXYCm, eps, params, heightTex, heightLod );

	if ( params.deformWindowCm.w > 0.0f && params.deformWindowCm.z > 1.0f ) {
		const float halfExt = params.deformWindowCm.z * 0.5f;
		const float2 normOff = abs( worldXYCm - params.deformWindowCm.xy ) / halfExt;
		if ( max( normOff.x, normOff.y ) < 1.0f ) {
			const float dL =
				clipmapSampleDeformationState( worldXYCm - float2( eps, 0.0f ), params, deformTex ).x;
			const float dR =
				clipmapSampleDeformationState( worldXYCm + float2( eps, 0.0f ), params, deformTex ).x;
			const float dD =
				clipmapSampleDeformationState( worldXYCm - float2( 0.0f, eps ), params, deformTex ).x;
			const float dU =
				clipmapSampleDeformationState( worldXYCm + float2( 0.0f, eps ), params, deformTex ).x;
			dh += float2( ( dR - dL ) * inv2Eps, ( dU - dD ) * inv2Eps );
		}
	}
	return normalize( float3( -dh.x, -dh.y, 1.0f ) );
}

inline float3 clipmapEvalNormalNested(
	float2 worldXYCm, float sampleStepCm, constant ClipmapFrameParams& params,
	texture2d<float, access::sample> heightTex,
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2, float heightLod = 0.0f ) {
	const float eps = max( sampleStepCm * 0.5f, 25.0f );
	float2 dh = clipmapEvalBaseAndMicroGradient( worldXYCm, eps, params, heightTex, heightLod );

	if ( params.deformWindowCm.w > 0.0f ) {
		const ClipmapNestedDeformChannels centerCh = clipmapSampleNestedDeformationChannels(
			worldXYCm, deformLookup, state0, aux0, state1, aux1, state2, aux2 );
		if ( centerCh.validWeight > 0.5f ) {
			const float defEps = max( deformLookup.pitchCm[min( centerCh.cascadeIndex, 2u )], 1.0f );
			const float inv2DefEps = 0.5f / defEps;
			const float dL = clipmapSampleNestedDeformation( worldXYCm - float2( defEps, 0.0f ), deformLookup,
															 state0, aux0, state1, aux1, state2, aux2 )
								 .x;
			const float dR = clipmapSampleNestedDeformation( worldXYCm + float2( defEps, 0.0f ), deformLookup,
															 state0, aux0, state1, aux1, state2, aux2 )
								 .x;
			const float dD = clipmapSampleNestedDeformation( worldXYCm - float2( 0.0f, defEps ), deformLookup,
															 state0, aux0, state1, aux1, state2, aux2 )
								 .x;
			const float dU = clipmapSampleNestedDeformation( worldXYCm + float2( 0.0f, defEps ), deformLookup,
															 state0, aux0, state1, aux1, state2, aux2 )
								 .x;
			dh += float2( ( dR - dL ) * inv2DefEps, ( dU - dD ) * inv2DefEps );
		}
	}
	return normalize( float3( -dh.x, -dh.y, 1.0f ) );
}

// Evaluates vertex (ix, iy) of clipmap ring with exact skirtless T-junction vertex stitching,
// ring-appropriate heightfield mip selection, and synchronized height + normal geomorphing:
//  - Even outer perimeter vertices coincide identically with Ring L+1's inner vertices (at coarseLod).
//  - Odd outer perimeter vertices snap onto exact linear interpolation of Ring L+1's coarse edge,
//    yielding mathematically 0.000 cm cracks and zero T-junction gaps.
inline ClipmapEvaluatedVertex clipmapEvalStitchedVertex( uint32_t ix, uint32_t iy,
														 constant ClipmapRingGpu& ring,
														 constant ClipmapFrameParams& params,
														 texture2d<float, access::sample> heightTex,
														 texture2d<float, access::sample> deformTex ) {
	const float stepCm = ring.originStep.z;
	const float2 worldXY = ring.originStep.xy + float2( float( ix ), float( iy ) ) * stepCm;
	const bool hasOuterParent = ( ring.centerMorph.w > 0.5f );

	const uint32_t edgeDistX = min( ix, kRingGridSize - ix );
	const uint32_t edgeDistY = min( iy, kRingGridSize - iy );
	const uint32_t edgeDist = min( edgeDistX, edgeDistY );

	const float fineLod = clipmapStepToHeightLod( stepCm, params, heightTex );
	const float coarseLod =
		hasOuterParent ? clipmapStepToHeightLod( stepCm * 2.0f, params, heightTex ) : fineLod;

	float morphFactor = 0.0f;
	float finalZ = 0.0f;
	float3 finalNormal = float3( 0.0f, 0.0f, 1.0f );
	ClipmapSurfaceSample surf;

	const bool oddX = ( ( ix & 1u ) != 0u );
	const bool oddY = ( ( iy & 1u ) != 0u );
	const float morphBand = clamp( ring.centerMorph.z, 1.0f, 14.0f );

	if ( hasOuterParent && edgeDist == 0u && ( ( edgeDistX == 0u && oddY ) || ( edgeDistY == 0u && oddX ) ) ) {
		const float2 stepOff = ( edgeDistX == 0u && oddY ) ? float2( 0.0f, stepCm ) : float2( stepCm, 0.0f );
		const float2 pA = worldXY - stepOff;
		const float2 pB = worldXY + stepOff;
		const ClipmapSurfaceSample sA = clipmapEvalSurface( pA, params, heightTex, deformTex, coarseLod );
		const ClipmapSurfaceSample sB = clipmapEvalSurface( pB, params, heightTex, deformTex, coarseLod );
		finalZ = 0.5f * ( sA.heightCm + sB.heightCm );
		surf.heightCm = finalZ;
		surf.deformHeightCm = 0.5f * ( sA.deformHeightCm + sB.deformHeightCm );
		surf.wetness = 0.5f * ( sA.wetness + sB.wetness );
		surf.compaction = 0.5f * ( sA.compaction + sB.compaction );
		surf.microDispCm = 0.5f * ( sA.microDispCm + sB.microDispCm );
		const float3 nA = clipmapEvalNormal( pA, stepCm * 2.0f, params, heightTex, deformTex, coarseLod );
		const float3 nB = clipmapEvalNormal( pB, stepCm * 2.0f, params, heightTex, deformTex, coarseLod );
		finalNormal = normalize( nA + nB );
		morphFactor = 1.0f;
	} else if ( hasOuterParent && edgeDist == 0u ) {
		surf = clipmapEvalSurface( worldXY, params, heightTex, deformTex, coarseLod );
		finalZ = surf.heightCm;
		finalNormal = clipmapEvalNormal( worldXY, stepCm * 2.0f, params, heightTex, deformTex, coarseLod );
		morphFactor = 0.0f;
	} else if ( hasOuterParent && float( edgeDist ) < morphBand ) {
		const float morphAlpha = 1.0f - clipmapSmoothstep( 0.0f, morphBand, float( edgeDist ) );
		if ( oddX || oddY ) {
			surf = clipmapEvalSurface( worldXY, params, heightTex, deformTex, fineLod );
			const float exactZ = surf.heightCm;
			const float3 exactN = clipmapEvalNormal( worldXY, stepCm, params, heightTex, deformTex, fineLod );
			const float2 off = float2( oddX ? stepCm : 0.0f, oddY ? stepCm : 0.0f );
			const float2 pA = worldXY - off;
			const float2 pB = worldXY + off;
			const float coarseZ =
				0.5f * ( clipmapEvalHeightCm( pA, params, heightTex, deformTex, coarseLod ) +
						 clipmapEvalHeightCm( pB, params, heightTex, deformTex, coarseLod ) );
			const float3 coarseN =
				normalize( clipmapEvalNormal( pA, stepCm * 2.0f, params, heightTex, deformTex, coarseLod ) +
						   clipmapEvalNormal( pB, stepCm * 2.0f, params, heightTex, deformTex, coarseLod ) );
			finalZ = mix( exactZ, coarseZ, morphAlpha );
			finalNormal = normalize( mix( exactN, coarseN, morphAlpha ) );
			morphFactor = morphAlpha;
		} else {
			const float sampleLod = mix( fineLod, coarseLod, morphAlpha );
			surf = clipmapEvalSurface( worldXY, params, heightTex, deformTex, sampleLod );
			finalZ = surf.heightCm;
			const float3 exactN = clipmapEvalNormal( worldXY, stepCm, params, heightTex, deformTex, fineLod );
			const float3 coarseN =
				clipmapEvalNormal( worldXY, stepCm * 2.0f, params, heightTex, deformTex, coarseLod );
			finalNormal = normalize( mix( exactN, coarseN, morphAlpha ) );
			morphFactor = morphAlpha;
		}
	} else {
		surf = clipmapEvalSurface( worldXY, params, heightTex, deformTex, fineLod );
		finalZ = surf.heightCm;
		finalNormal = clipmapEvalNormal( worldXY, stepCm, params, heightTex, deformTex, fineLod );
		morphFactor = 0.0f;
	}

	ClipmapEvaluatedVertex outVert;
	outVert.worldPosMorph = float4( worldXY.x, worldXY.y, finalZ, morphFactor );
	outVert.worldNormalRing = float4( finalNormal, ring.originStep.w );
	outVert.surfaceWetness = float4( surf.deformHeightCm, surf.wetness, surf.compaction, surf.microDispCm );
	return outVert;
}

// Zero-copy stitched clipmap ring vertex evaluator reading authoritative 3-cascade
// NestedDeformationClipmap directly (same 0.000 cm T-junction stitching as clipmapEvalStitchedVertex).
inline ClipmapEvaluatedVertex clipmapEvalStitchedVertexNested(
	uint32_t ix, uint32_t iy, constant ClipmapRingGpu& ring, constant ClipmapFrameParams& params,
	texture2d<float, access::sample> heightTex,
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup,
	texture2d<float, access::read> state0, texture2d<float, access::read> aux0,
	texture2d<float, access::read> state1, texture2d<float, access::read> aux1,
	texture2d<float, access::read> state2, texture2d<float, access::read> aux2 ) {
	const float stepCm = ring.originStep.z;
	const float2 worldXY = ring.originStep.xy + float2( float( ix ), float( iy ) ) * stepCm;
	const bool hasOuterParent = ( ring.centerMorph.w > 0.5f );

	const uint32_t edgeDistX = min( ix, kRingGridSize - ix );
	const uint32_t edgeDistY = min( iy, kRingGridSize - iy );
	const uint32_t edgeDist = min( edgeDistX, edgeDistY );

	const float fineLod = clipmapStepToHeightLod( stepCm, params, heightTex );
	const float coarseLod =
		hasOuterParent ? clipmapStepToHeightLod( stepCm * 2.0f, params, heightTex ) : fineLod;

	float morphFactor = 0.0f;
	float finalZ = 0.0f;
	float3 finalNormal = float3( 0.0f, 0.0f, 1.0f );
	ClipmapSurfaceSample surf = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

	const bool oddX = ( ( ix & 1u ) != 0u );
	const bool oddY = ( ( iy & 1u ) != 0u );
	const float morphBand = clamp( ring.centerMorph.z, 1.0f, 14.0f );

	if ( hasOuterParent && edgeDist == 0u && ( ( edgeDistX == 0u && oddY ) || ( edgeDistY == 0u && oddX ) ) ) {
		const float2 stepOff = ( edgeDistX == 0u && oddY ) ? float2( 0.0f, stepCm ) : float2( stepCm, 0.0f );
		const float2 pA = worldXY - stepOff;
		const float2 pB = worldXY + stepOff;
		const ClipmapSurfaceSample sA = clipmapEvalSurfaceNested( pA, params, heightTex, deformLookup, state0,
																  aux0, state1, aux1, state2, aux2, coarseLod );
		const ClipmapSurfaceSample sB = clipmapEvalSurfaceNested( pB, params, heightTex, deformLookup, state0,
																  aux0, state1, aux1, state2, aux2, coarseLod );
		finalZ = 0.5f * ( sA.heightCm + sB.heightCm );
		surf.heightCm = finalZ;
		surf.deformHeightCm = 0.5f * ( sA.deformHeightCm + sB.deformHeightCm );
		surf.wetness = 0.5f * ( sA.wetness + sB.wetness );
		surf.compaction = 0.5f * ( sA.compaction + sB.compaction );
		surf.microDispCm = 0.5f * ( sA.microDispCm + sB.microDispCm );
		const float3 nA = clipmapEvalNormalNested( pA, stepCm * 2.0f, params, heightTex, deformLookup, state0,
												   aux0, state1, aux1, state2, aux2, coarseLod );
		const float3 nB = clipmapEvalNormalNested( pB, stepCm * 2.0f, params, heightTex, deformLookup, state0,
												   aux0, state1, aux1, state2, aux2, coarseLod );
		finalNormal = normalize( nA + nB );
		morphFactor = 1.0f;
	} else if ( hasOuterParent && edgeDist == 0u ) {
		surf = clipmapEvalSurfaceNested( worldXY, params, heightTex, deformLookup, state0, aux0, state1, aux1,
										 state2, aux2, coarseLod );
		finalZ = surf.heightCm;
		finalNormal = clipmapEvalNormalNested( worldXY, stepCm * 2.0f, params, heightTex, deformLookup, state0,
											   aux0, state1, aux1, state2, aux2, coarseLod );
		morphFactor = 0.0f;
	} else if ( hasOuterParent && float( edgeDist ) < morphBand ) {
		const float morphAlpha = 1.0f - clipmapSmoothstep( 0.0f, morphBand, float( edgeDist ) );
		if ( oddX || oddY ) {
			surf = clipmapEvalSurfaceNested( worldXY, params, heightTex, deformLookup, state0, aux0, state1,
											 aux1, state2, aux2, fineLod );
			const float exactZ = surf.heightCm;
			const float3 exactN = clipmapEvalNormalNested( worldXY, stepCm, params, heightTex, deformLookup,
														   state0, aux0, state1, aux1, state2, aux2, fineLod );
			const float2 off = float2( oddX ? stepCm : 0.0f, oddY ? stepCm : 0.0f );
			const float2 pA = worldXY - off;
			const float2 pB = worldXY + off;
			const float coarseZ =
				0.5f * ( clipmapEvalHeightNestedCm( pA, params, heightTex, deformLookup, state0, aux0, state1,
													aux1, state2, aux2, coarseLod ) +
						 clipmapEvalHeightNestedCm( pB, params, heightTex, deformLookup, state0, aux0, state1,
													aux1, state2, aux2, coarseLod ) );
			const float3 coarseN =
				normalize( clipmapEvalNormalNested( pA, stepCm * 2.0f, params, heightTex, deformLookup, state0,
													aux0, state1, aux1, state2, aux2, coarseLod ) +
						   clipmapEvalNormalNested( pB, stepCm * 2.0f, params, heightTex, deformLookup, state0,
													aux0, state1, aux1, state2, aux2, coarseLod ) );
			finalZ = mix( exactZ, coarseZ, morphAlpha );
			finalNormal = normalize( mix( exactN, coarseN, morphAlpha ) );
			morphFactor = morphAlpha;
		} else {
			const float sampleLod = mix( fineLod, coarseLod, morphAlpha );
			surf = clipmapEvalSurfaceNested( worldXY, params, heightTex, deformLookup, state0, aux0, state1,
											 aux1, state2, aux2, sampleLod );
			finalZ = surf.heightCm;
			const float3 exactN = clipmapEvalNormalNested( worldXY, stepCm, params, heightTex, deformLookup,
														   state0, aux0, state1, aux1, state2, aux2, fineLod );
			const float3 coarseN =
				clipmapEvalNormalNested( worldXY, stepCm * 2.0f, params, heightTex, deformLookup, state0, aux0,
										 state1, aux1, state2, aux2, coarseLod );
			finalNormal = normalize( mix( exactN, coarseN, morphAlpha ) );
			morphFactor = morphAlpha;
		}
	} else {
		surf = clipmapEvalSurfaceNested( worldXY, params, heightTex, deformLookup, state0, aux0, state1, aux1,
										 state2, aux2, fineLod );
		finalZ = surf.heightCm;
		finalNormal = clipmapEvalNormalNested( worldXY, stepCm, params, heightTex, deformLookup, state0, aux0,
											   state1, aux1, state2, aux2, fineLod );
		morphFactor = 0.0f;
	}

	ClipmapEvaluatedVertex outVert;
	outVert.worldPosMorph = float4( worldXY.x, worldXY.y, finalZ, morphFactor );
	outVert.worldNormalRing = float4( finalNormal, ring.originStep.w );
	outVert.surfaceWetness = float4( surf.deformHeightCm, surf.wetness, surf.compaction, surf.microDispCm );
	return outVert;
}

inline bool clipmapAabbInFrustum( float3 bMin, float3 bMax, constant TerrF4* planes ) {
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		float3 n = planes[i].xyz;
		float3 pVert = select( bMin, bMax, n >= float3( 0.0f ) );
		if ( dot( n, pVert ) + planes[i].w < 0.0f )
			return false;
	}
	return true;
}

// Horizon-Spanning Hierarchical Min-Max Height Mip Pyramid DDA Shadow Raymarcher (Z-up, cm).
// Hoists UV/texel ray increments and raw heightfield units outside the loop, and advances along
// exact 2^mip cell exits so valley traversal takes ~8-12 steps with zero per-step scale/UV divides!
inline HeightfieldShadowResult clipmapTraceHeightfieldShadow( float3 startWorldCm,
															  constant ClipmapFrameParams& params,
															  texture2d<float, access::sample> heightPyramid ) {
	HeightfieldShadowResult res;
	res.visibility = 1.0f;
	res.steps = 0u;
	res.minClearance = 1.0f;
	res.reserved = 0.0f;

	const float3 sunDir = normalize( params.sunDirRadius.xyz );
	if ( sunDir.z <= 0.002f ) {
		res.visibility = 0.0f;
		res.minClearance = 0.0f;
		return res;
	}
	const float horizLen = length( sunDir.xy );
	if ( horizLen <= 1e-5f )
		return res;

	constexpr sampler clampLin( coord::normalized, address::clamp_to_edge, filter::linear,
								mip_filter::nearest );

	const float texelCm = max( params.heightScaleMeta.w, 25.0f );
	const float maxDistCm = max( params.shadowParams.x, texelCm * 4.0f );
	const float biasCm = max( params.shadowParams.y, 2.0f );
	const int maxMip =
		max( min( int( params.shadowParams.z ), int( heightPyramid.get_num_mip_levels() ) ) - 1, 0 );
	const uint32_t maxSteps = max( uint32_t( params.shadowParams.w ), 32u );
	const float globalMaxZ = params.heightScaleMeta.z;
	const float sunAngRad = max( params.sunDirRadius.w, 0.002f );

	// Hoist UV/mip0-texel DDA increments and raw heightfield units outside the step loop.
	const float hScale = max( params.heightScaleMeta.x, 1e-5f );
	const float invHScale = 1.0f / hScale;
	const float hOffset = params.heightScaleMeta.y;
	const float rawZ0 = ( startWorldCm.z + biasCm - hOffset ) * invHScale;
	const float rawDzPerCm = sunDir.z * invHScale;
	const float rawBias = biasCm * invHScale;
	const float rawGlobalMaxZ = ( globalMaxZ + biasCm - hOffset ) * invHScale;

	const float2 texDims = float2( heightPyramid.get_width(), heightPyramid.get_height() );
	const float2 invTexDims = 1.0f / max( texDims, float2( 1.0f ) );
	const float2 invSpan = 1.0f / max( params.heightOriginSpanCm.zw, float2( 1.0f ) );
	const float2 uv0 = ( startWorldCm.xy - params.heightOriginSpanCm.xy ) * invSpan;
	const float2 dUvPerCm = sunDir.xy * invSpan;
	const float2 p0Tex = uv0 * texDims;
	const float2 dTexPerCm = dUvPerCm * texDims;
	const bool hasDX = ( abs( dTexPerCm.x ) > 1e-9f );
	const bool hasDY = ( abs( dTexPerCm.y ) > 1e-9f );
	const float invDTexX = hasDX ? ( 1.0f / dTexPerCm.x ) : 0.0f;
	const float invDTexY = hasDY ? ( 1.0f / dTexPerCm.y ) : 0.0f;
	const float stepBiasX = ( dTexPerCm.x >= 0.0f ) ? 1.0f : 0.0f;
	const float stepBiasY = ( dTexPerCm.y >= 0.0f ) ? 1.0f : 0.0f;
	const float minStepNudge = texelCm * 0.02f;

	float tCm = texelCm * 0.75f;
	float penumbra = 1.0f;
	int mipIdx = 0;

	for ( uint32_t stepIdx = 0u; stepIdx < maxSteps && tCm < maxDistCm; ++stepIdx ) {
		res.steps = stepIdx + 1u;
		const float rawZ = fma( rawDzPerCm, tCm, rawZ0 );
		if ( rawZ > rawGlobalMaxZ )
			break;
		const float2 pTex = fma( dTexPerCm, float2( tCm ), p0Tex );
		if ( any( pTex < float2( 0.0f ) ) || any( pTex >= texDims ) )
			break;

		if ( mipIdx > 0 ) {
			const float cellTex = float( 1u << uint32_t( mipIdx ) );
			const float invCellTex = ldexp( 1.0f, -mipIdx );
			const float2 cellIdx = floor( pTex * invCellTex );
			const uint2 mipDims =
				uint2( heightPyramid.get_width( uint( mipIdx ) ), heightPyramid.get_height( uint( mipIdx ) ) );
			const uint2 cellCoord = min( uint2( max( cellIdx, float2( 0.0f ) ) ), mipDims - uint2( 1u ) );
			const float2 mmRaw = heightPyramid.read( cellCoord, uint( mipIdx ) ).rg;

			// Guaranteed solid mountain interior occlusion at coarse mip!
			if ( rawZ < mmRaw.r - rawBias ) {
				res.visibility = 0.0f;
				res.minClearance = 0.0f;
				return res;
			}
			// Grazing ridge crest inside [minH, maxH]: refine downward without advancing past ridge.
			if ( rawZ <= mmRaw.g + rawBias ) {
				mipIdx -= 1;
				continue;
			}
			// Guaranteed empty air above entire 2^mip x 2^mip valley block -> exact DDA cell-exit leap!
			const float clearance = ( rawZ - mmRaw.g ) * hScale / max( tCm * sunAngRad, 1.0f );
			penumbra = min( penumbra, saturate( clearance ) );
			const float dtX = hasDX ? ( ( ( cellIdx.x + stepBiasX ) * cellTex - pTex.x ) * invDTexX ) : 1e30f;
			const float dtY = hasDY ? ( ( ( cellIdx.y + stepBiasY ) * cellTex - pTex.y ) * invDTexY ) : 1e30f;
			tCm += max( min( dtX, dtY ), minStepNudge ) + minStepNudge;
			if ( mipIdx < maxMip )
				mipIdx += 1;
		} else {
			const float2 uv = pTex * invTexDims;
			const float exactRaw = heightPyramid.sample( clampLin, uv, level( 0.0f ) ).r;
			if ( rawZ <= exactRaw ) {
				res.visibility = 0.0f;
				res.minClearance = 0.0f;
				return res;
			}
			const float clearance = ( rawZ - exactRaw ) * hScale / max( tCm * sunAngRad, 1.0f );
			penumbra = min( penumbra, saturate( clearance ) );
			const float2 cellIdx = floor( pTex );
			const float dtX = hasDX ? ( ( cellIdx.x + stepBiasX - pTex.x ) * invDTexX ) : 1e30f;
			const float dtY = hasDY ? ( ( cellIdx.y + stepBiasY - pTex.y ) * invDTexY ) : 1e30f;
			tCm += max( min( dtX, dtY ), minStepNudge ) + minStepNudge;
			// Rapidly promote to coarse min-max pyramid once clear of immediate self-shadow neighborhood.
			if ( maxMip > 0 && tCm > texelCm * 2.5f && ( rawZ - exactRaw ) > rawBias * 1.5f )
				mipIdx = 1;
		}
	}
	res.visibility = saturate( penumbra );
	res.minClearance = res.visibility;
	return res;
}

} // namespace terrain
} // namespace world
} // namespace engine

using namespace engine::world::terrain;

// ============================================================================
// GPU Terrain Clipmap Kernels & Skirtless Vertex Shader
// ============================================================================

// Symmetric geometric patch roughness & tessellation factor helpers used by BOTH adjacent patches
// on every interior shared edge so edgeTessellationFactor[e] == max(self, neighbor) bit-identically!
inline bool clipmapPatchInsideHole( uint32_t px, uint32_t py, constant ClipmapRingGpu& ring ) {
	if ( ring.meta.y == 0u )
		return false;
	const uint32_t cMinX = px * kClipmapPatchCells;
	const uint32_t cMinY = py * kClipmapPatchCells;
	const uint32_t cMaxX = cMinX + kClipmapPatchCells;
	const uint32_t cMaxY = cMinY + kClipmapPatchCells;
	return ( cMinX >= ring.holeBounds.x && cMaxX <= ring.holeBounds.z && cMinY >= ring.holeBounds.y &&
			 cMaxY <= ring.holeBounds.w );
}

inline float clipmapEvalPatchRawTess( uint32_t px, uint32_t py, constant ClipmapRingGpu& ring,
									  constant ClipmapFrameParams& params,
									  texture2d<float, access::sample> heightTex,
									  texture2d<float, access::sample> deformTex, float ringLod,
									  thread float& outMinZ, thread float& outMaxZ,
									  thread float& outRoughnessCm, thread float& outScreenErrorPx ) {
	const float stepCm = ring.originStep.z;
	const uint32_t cMinX = px * kClipmapPatchCells;
	const uint32_t cMinY = py * kClipmapPatchCells;
	const float2 pMin = ring.originStep.xy + float2( float( cMinX ), float( cMinY ) ) * stepCm;
	const float2 pMax =
		ring.originStep.xy + float2( float( cMinX + kClipmapPatchCells ), float( cMinY + kClipmapPatchCells ) ) * stepCm;
	const float2 pMid = 0.5f * ( pMin + pMax );
	const float marginZ = max( params.microParams.x, 25.0f );

	const float h00 = clipmapEvalHeightCm( float2( pMin.x, pMin.y ), params, heightTex, deformTex, ringLod );
	const float h10 = clipmapEvalHeightCm( float2( pMax.x, pMin.y ), params, heightTex, deformTex, ringLod );
	const float h01 = clipmapEvalHeightCm( float2( pMin.x, pMax.y ), params, heightTex, deformTex, ringLod );
	const float h11 = clipmapEvalHeightCm( float2( pMax.x, pMax.y ), params, heightTex, deformTex, ringLod );
	const float hC = clipmapEvalHeightCm( pMid, params, heightTex, deformTex, ringLod );
	const float hL = clipmapEvalHeightCm( float2( pMin.x, pMid.y ), params, heightTex, deformTex, ringLod );
	const float hR = clipmapEvalHeightCm( float2( pMax.x, pMid.y ), params, heightTex, deformTex, ringLod );
	const float hB = clipmapEvalHeightCm( float2( pMid.x, pMin.y ), params, heightTex, deformTex, ringLod );
	const float hT = clipmapEvalHeightCm( float2( pMid.x, pMax.y ), params, heightTex, deformTex, ringLod );

	const float minZ =
		min( min( min( h00, h10 ), min( h01, h11 ) ), min( min( hL, hR ), min( min( hB, hT ), hC ) ) );
	const float maxZ =
		max( max( max( h00, h10 ), max( h01, h11 ) ), max( max( hL, hR ), max( max( hB, hT ), hC ) ) );
	outMinZ = minZ;
	outMaxZ = maxZ;

	const float errC = abs( hC - 0.25f * ( h00 + h10 + h01 + h11 ) );
	const float errL = abs( hL - 0.5f * ( h00 + h01 ) );
	const float errR = abs( hR - 0.5f * ( h10 + h11 ) );
	const float errB = abs( hB - 0.5f * ( h00 + h10 ) );
	const float errT = abs( hT - 0.5f * ( h01 + h11 ) );
	const float roughnessCm = max( errC, max( max( errL, errR ), max( errB, errT ) ) );
	outRoughnessCm = roughnessCm;

	const float3 bMin = float3( pMin.x, pMin.y, minZ - marginZ );
	const float3 bMax = float3( pMax.x, pMax.y, maxZ + marginZ );
	const float3 closestPt = clamp( params.cameraPosCm.xyz, bMin, bMax );
	const float distCm =
		max( length( closestPt - params.cameraPosCm.xyz ), max( params.cameraPosCm.w, 10.0f ) );
	const float focalPx = max( params.lodParams.x, 100.0f );
	const float screenErrorPx = ( roughnessCm * focalPx ) / distCm;
	outScreenErrorPx = screenErrorPx;

	const float targetPx = max( params.lodParams.y, 0.25f );
	const float maxTess = clamp( params.lodParams.z, 1.0f, 64.0f );
	const float roughWeight = max( params.lodParams.w, 0.25f );
	return clamp( 1.0f + ( screenErrorPx / targetPx ) * roughWeight, 1.0f, maxTess );
}

inline float clipmapEvalNeighborEdgeTess( int32_t nx, int32_t ny, float selfTess, bool hasParent,
										  constant ClipmapRingGpu& ring, constant ClipmapFrameParams& params,
										  texture2d<float, access::sample> heightTex,
										  texture2d<float, access::sample> deformTex, float ringLod ) {
	if ( nx < 0 || ny < 0 || nx >= int32_t( kClipmapPatchesPerSide ) ||
		 ny >= int32_t( kClipmapPatchesPerSide ) ) {
		return hasParent ? 1.0f : selfTess;
	}
	const uint32_t unx = uint32_t( nx );
	const uint32_t uny = uint32_t( ny );
	if ( clipmapPatchInsideHole( unx, uny, ring ) ) {
		return 1.0f;
	}
	float nMinZ = 0.0f;
	float nMaxZ = 0.0f;
	float nRough = 0.0f;
	float nErrPx = 0.0f;
	const float nbrTess = clipmapEvalPatchRawTess( unx, uny, ring, params, heightTex, deformTex, ringLod,
												   nMinZ, nMaxZ, nRough, nErrPx );
	return max( selfTess, nbrTess );
}

// Evaluates screen-space geometric error, terrain roughness, frustum visibility,
// and hardware quad tessellation factors for all patches across the 6 nested rings.
kernel void clipmapEvaluateLod( texture2d<float, access::sample> heightTex [[texture( 0 )]],
								texture2d<float, access::sample> deformTex [[texture( 1 )]],
								constant ClipmapFrameParams& params [[buffer( 0 )]],
								device ClipmapPatchLod* outPatchLod [[buffer( 1 )]],
								device ClipmapTessFactorsHalf* outTessFactors [[buffer( 2 )]],
								uint gid [[thread_position_in_grid]] ) {
	if ( gid >= kClipmapTotalPatches )
		return;
	const uint32_t ringIdx = gid / kClipmapPatchesPerRing;
	const uint32_t localPatch = gid % kClipmapPatchesPerRing;
	const uint32_t px = localPatch % kClipmapPatchesPerSide;
	const uint32_t py = localPatch / kClipmapPatchesPerSide;

	constant ClipmapRingGpu& ring = params.rings[ringIdx];
	const uint32_t cellMinX = px * kClipmapPatchCells;
	const uint32_t cellMinY = py * kClipmapPatchCells;
	const uint32_t cellMaxX = cellMinX + kClipmapPatchCells;
	const uint32_t cellMaxY = cellMinY + kClipmapPatchCells;

	if ( ring.meta.y != 0u ) {
		const bool insideHole = ( cellMinX >= ring.holeBounds.x && cellMaxX <= ring.holeBounds.z &&
								  cellMinY >= ring.holeBounds.y && cellMaxY <= ring.holeBounds.w );
		if ( insideHole ) {
			outPatchLod[gid] = { 0.0f, 0.0f, 0.0f, 0u, 0.0f, 0.0f, ringIdx, localPatch };
			ClipmapTessFactorsHalf zeroF;
			for ( uint32_t e = 0u; e < 4u; ++e )
				zeroF.edgeTessellationFactor[e] = half( 0.0f );
			zeroF.insideTessellationFactor[0] = half( 0.0f );
			zeroF.insideTessellationFactor[1] = half( 0.0f );
			outTessFactors[gid] = zeroF;
			return;
		}
	}

	const float stepCm = ring.originStep.z;
	const float2 pMin = ring.originStep.xy + float2( float( cellMinX ), float( cellMinY ) ) * stepCm;
	const float2 pMax = ring.originStep.xy + float2( float( cellMaxX ), float( cellMaxY ) ) * stepCm;
	const float marginZ = max( params.microParams.x, 25.0f );
	const float coarsePadZ = marginZ + 50.0f;

	// Stage 0 (0 texture fetches): frustum-cull patches outside the horizontal/near-far frustum immediately.
	const float3 colMin = float3( pMin.x, pMin.y, params.heightScaleMeta.y - coarsePadZ );
	const float3 colMax = float3( pMax.x, pMax.y, params.heightScaleMeta.z + coarsePadZ );
	bool coarseVis = clipmapAabbInFrustum( colMin, colMax, params.frustumPlanes );
	float coarseMinZ = colMin.z;
	float coarseMaxZ = colMax.z;

	// Stage 1 (coarse mip read BEFORE 9-point detail roughness eval): tighten Z bounds via min-max pyramid.
	if ( coarseVis ) {
		const int maxMip = max( int( heightTex.get_num_mip_levels() ) - 1, 0 );
		if ( maxMip > 0 ) {
			const float patchSpanCm = float( kClipmapPatchCells ) * stepCm;
			const float texelCm = max( params.heightScaleMeta.w, 1.0f );
			const int coarseMip = clamp( int( ceil( log2( max( patchSpanCm / texelCm, 1.0f ) ) ) ), 0, maxMip );
			const uint2 mipDims =
				uint2( heightTex.get_width( uint( coarseMip ) ), heightTex.get_height( uint( coarseMip ) ) );
			const float2 mipDimsF = float2( mipDims );
			const uint2 maxC = mipDims - uint2( 1u );
			const float2 uvMin = saturate( clipmapWorldToHeightUv( pMin, params ) );
			const float2 uvMax = saturate( clipmapWorldToHeightUv( pMax, params ) );
			const uint2 cMin = min( uint2( floor( uvMin * mipDimsF ) ), maxC );
			const uint2 cMax = min( uint2( floor( uvMax * mipDimsF ) ), maxC );
			float2 mm = heightTex.read( cMin, uint( coarseMip ) ).rg;
			if ( any( cMax != cMin ) ) {
				const float2 mm10 = heightTex.read( uint2( cMax.x, cMin.y ), uint( coarseMip ) ).rg;
				const float2 mm01 = heightTex.read( uint2( cMin.x, cMax.y ), uint( coarseMip ) ).rg;
				const float2 mm11 = heightTex.read( cMax, uint( coarseMip ) ).rg;
				mm = float2( min( min( mm.x, mm10.x ), min( mm01.x, mm11.x ) ),
							 max( max( mm.y, mm10.y ), max( mm01.y, mm11.y ) ) );
			}
			coarseMinZ = mm.x * params.heightScaleMeta.x + params.heightScaleMeta.y;
			coarseMaxZ = mm.y * params.heightScaleMeta.x + params.heightScaleMeta.y;
			coarseVis =
				clipmapAabbInFrustum( float3( pMin.x, pMin.y, coarseMinZ - coarsePadZ ),
									  float3( pMax.x, pMax.y, coarseMaxZ + coarsePadZ ), params.frustumPlanes );
		}
	}

	if ( !coarseVis ) {
		outPatchLod[gid] = { 0.0f, 0.0f, 0.0f, 0u, coarseMinZ, coarseMaxZ, ringIdx, localPatch };
		ClipmapTessFactorsHalf zeroF;
		for ( uint32_t e = 0u; e < 4u; ++e )
			zeroF.edgeTessellationFactor[e] = half( 0.0f );
		zeroF.insideTessellationFactor[0] = half( 0.0f );
		zeroF.insideTessellationFactor[1] = half( 0.0f );
		outTessFactors[gid] = zeroF;
		return;
	}

	const float ringLod = clipmapStepToHeightLod( stepCm, params, heightTex );
	float minZ = 0.0f;
	float maxZ = 0.0f;
	float roughnessCm = 0.0f;
	float screenErrorPx = 0.0f;
	const float rawTess = clipmapEvalPatchRawTess( px, py, ring, params, heightTex, deformTex, ringLod, minZ,
												   maxZ, roughnessCm, screenErrorPx );

	// Use conservative min-max pyramid + displacement bounds for frustum visibility so narrow peaks between
	// the 9 sparse samples are never culled; sparse samples drive tessellation roughness only.
	const float3 aabbMin = float3( pMin.x, pMin.y, min( minZ - marginZ, coarseMinZ - coarsePadZ ) );
	const float3 aabbMax = float3( pMax.x, pMax.y, max( maxZ + marginZ, coarseMaxZ + coarsePadZ ) );

	const bool vis = clipmapAabbInFrustum( aabbMin, aabbMax, params.frustumPlanes );
	const float tessFactor = vis ? rawTess : 0.0f;

	outPatchLod[gid] = { screenErrorPx, roughnessCm, tessFactor, vis ? 1u : 0u,
						 minZ,			maxZ,		 ringIdx,	 localPatch };

	ClipmapTessFactorsHalf tf;
	if ( !vis ) {
		for ( uint32_t e = 0u; e < 4u; ++e )
			tf.edgeTessellationFactor[e] = half( 0.0f );
		tf.insideTessellationFactor[0] = half( 0.0f );
		tf.insideTessellationFactor[1] = half( 0.0f );
	} else {
		const bool hasParent = ( ring.centerMorph.w > 0.5f );
		const int32_t ipx = int32_t( px );
		const int32_t ipy = int32_t( py );
		// Symmetric max(selfEdgeTess, neighborEdgeTess) evaluated identically by both adjacent patches ->
		// zero interior T-junction cracks!
		tf.edgeTessellationFactor[0] = half( clipmapEvalNeighborEdgeTess(
			ipx - 1, ipy, rawTess, hasParent, ring, params, heightTex, deformTex, ringLod ) );
		tf.edgeTessellationFactor[1] = half( clipmapEvalNeighborEdgeTess(
			ipx, ipy - 1, rawTess, hasParent, ring, params, heightTex, deformTex, ringLod ) );
		tf.edgeTessellationFactor[2] = half( clipmapEvalNeighborEdgeTess(
			ipx + 1, ipy, rawTess, hasParent, ring, params, heightTex, deformTex, ringLod ) );
		tf.edgeTessellationFactor[3] = half( clipmapEvalNeighborEdgeTess(
			ipx, ipy + 1, rawTess, hasParent, ring, params, heightTex, deformTex, ringLod ) );
		tf.insideTessellationFactor[0] = half( rawTess );
		tf.insideTessellationFactor[1] = half( rawTess );
	}
	outTessFactors[gid] = tf;
}

// Skirtless clipmap ring vertex shader (bufferless grid indexing via vertex_id + ring index).
vertex ClipmapVertexOut clipmapVertex( uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
									   constant ClipmapFrameParams& params [[buffer( 0 )]],
									   texture2d<float, access::sample> heightTex [[texture( 0 )]],
									   texture2d<float, access::sample> deformTex [[texture( 1 )]] ) {
	const uint32_t ringIdx = min( instanceId, kClipmapRings - 1u );
	const uint32_t ix = vertexId % kRingVertsPerSide;
	const uint32_t iy = vertexId / kRingVertsPerSide;

	ClipmapEvaluatedVertex ev =
		clipmapEvalStitchedVertex( ix, iy, params.rings[ringIdx], params, heightTex, deformTex );

	ClipmapVertexOut outV;
	outV.worldPosCm = ev.worldPosMorph.xyz;
	outV.worldNormal = ev.worldNormalRing.xyz;
	outV.heightUv = clipmapWorldToHeightUv( ev.worldPosMorph.xy, params );
	outV.morphFactor = ev.worldPosMorph.w;
	outV.ringIndex = ev.worldNormalRing.w;
	outV.wetness = ev.surfaceWetness.y;
	outV.compaction = ev.surfaceWetness.z;
	outV.clipPos = params.viewProj * float4( ev.worldPosMorph.xyz, 1.0f );
	return outV;
}

// Zero-copy skirtless clipmap ring vertex shader reading authoritative 3-cascade
// NestedDeformationClipmap textures directly without an intermediate deformTex sync pass.
vertex ClipmapVertexOut clipmapVertexNested(
	uint vertexId [[vertex_id]], uint instanceId [[instance_id]],
	constant ClipmapFrameParams& params [[buffer( 0 )]],
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup
	[[buffer( 1 )]],
	texture2d<float, access::sample> heightTex [[texture( 0 )]],
	texture2d<float, access::read> state0 [[texture( 1 )]],
	texture2d<float, access::read> aux0 [[texture( 2 )]],
	texture2d<float, access::read> state1 [[texture( 3 )]],
	texture2d<float, access::read> aux1 [[texture( 4 )]],
	texture2d<float, access::read> state2 [[texture( 5 )]],
	texture2d<float, access::read> aux2 [[texture( 6 )]] ) {
	const uint32_t ringIdx = min( instanceId, kClipmapRings - 1u );
	const uint32_t ix = vertexId % kRingVertsPerSide;
	const uint32_t iy = vertexId / kRingVertsPerSide;

	ClipmapEvaluatedVertex ev =
		clipmapEvalStitchedVertexNested( ix, iy, params.rings[ringIdx], params, heightTex, deformLookup, state0,
										 aux0, state1, aux1, state2, aux2 );

	ClipmapVertexOut outV;
	outV.worldPosCm = ev.worldPosMorph.xyz;
	outV.worldNormal = ev.worldNormalRing.xyz;
	outV.heightUv = clipmapWorldToHeightUv( ev.worldPosMorph.xy, params );
	outV.morphFactor = ev.worldPosMorph.w;
	outV.ringIndex = ev.worldNormalRing.w;
	outV.wetness = ev.surfaceWetness.y;
	outV.compaction = ev.surfaceWetness.z;
	outV.clipPos = params.viewProj * float4( ev.worldPosMorph.xyz, 1.0f );
	return outV;
}

// Compute companion calling the exact same clipmapEvalStitchedVertex for GPU seam verification.
kernel void clipmapEvaluateVertices( constant ClipmapFrameParams& params [[buffer( 0 )]],
									 constant uint32_t& ringIdxIn [[buffer( 1 )]],
									 device ClipmapEvaluatedVertex* outVertices [[buffer( 2 )]],
									 texture2d<float, access::sample> heightTex [[texture( 0 )]],
									 texture2d<float, access::sample> deformTex [[texture( 1 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= kRingVertsPerSide || gid.y >= kRingVertsPerSide )
		return;
	const uint32_t ringIdx = min( ringIdxIn, kClipmapRings - 1u );
	const uint32_t flatIdx = gid.y * kRingVertsPerSide + gid.x;
	outVertices[flatIdx] =
		clipmapEvalStitchedVertex( gid.x, gid.y, params.rings[ringIdx], params, heightTex, deformTex );
}

// Batched world-space terrain surface query via clipmapEvalSurface (deformTex bridge path).
kernel void clipmapEvaluateSurfaceBatch( constant ClipmapFrameParams& params [[buffer( 0 )]],
										 const device float2* queryWorldXYCm [[buffer( 1 )]],
										 device ClipmapEvaluatedVertex* outSamples [[buffer( 2 )]],
										 constant uint32_t& queryCount [[buffer( 3 )]],
										 texture2d<float, access::sample> heightTex [[texture( 0 )]],
										 texture2d<float, access::sample> deformTex [[texture( 1 )]],
										 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const float2 xy = queryWorldXYCm[gid];
	const ClipmapSurfaceSample s = clipmapEvalSurface( xy, params, heightTex, deformTex );
	const float3 n = clipmapEvalNormal( xy, params.rings[0].originStep.z, params, heightTex, deformTex );
	ClipmapEvaluatedVertex outV;
	outV.worldPosMorph = float4( xy.x, xy.y, s.heightCm, 0.0f );
	outV.worldNormalRing = float4( n, 0.0f );
	outV.surfaceWetness = float4( s.deformHeightCm, s.wetness, s.compaction, s.microDispCm );
	outSamples[gid] = outV;
}

// Batched world-space terrain surface query via direct zero-copy 3-cascade clipmapEvalSurfaceNested.
kernel void clipmapEvaluateSurfaceNestedBatch(
	constant ClipmapFrameParams& params [[buffer( 0 )]],
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& deformLookup
	[[buffer( 1 )]],
	const device float2* queryWorldXYCm [[buffer( 2 )]],
	device ClipmapEvaluatedVertex* outSamples [[buffer( 3 )]], constant uint32_t& queryCount [[buffer( 4 )]],
	texture2d<float, access::sample> heightTex [[texture( 0 )]],
	texture2d<float, access::read> state0 [[texture( 1 )]],
	texture2d<float, access::read> aux0 [[texture( 2 )]],
	texture2d<float, access::read> state1 [[texture( 3 )]],
	texture2d<float, access::read> aux1 [[texture( 4 )]],
	texture2d<float, access::read> state2 [[texture( 5 )]],
	texture2d<float, access::read> aux2 [[texture( 6 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const float2 xy = queryWorldXYCm[gid];
	const ClipmapSurfaceSample s = clipmapEvalSurfaceNested( xy, params, heightTex, deformLookup, state0, aux0,
															 state1, aux1, state2, aux2 );
	const float3 n = clipmapEvalNormalNested( xy, params.rings[0].originStep.z, params, heightTex, deformLookup,
											  state0, aux0, state1, aux1, state2, aux2 );
	ClipmapEvaluatedVertex outV;
	outV.worldPosMorph = float4( xy.x, xy.y, s.heightCm, 0.0f );
	outV.worldNormalRing = float4( n, 0.0f );
	outV.surfaceWetness = float4( s.deformHeightCm, s.wetness, s.compaction, s.microDispCm );
	outSamples[gid] = outV;
}

// Authoritative GPU bridge projecting the 3-cascade NestedDeformationClipmap (`state0..2`, `aux0..2`)
// into TerrainClipmap's rolling toroidal `deformTex` (RGBA16Float: R=depressCm<=0, G=rimCm>=0,
// B=wetness01, A=compaction01) so all clipmapEvalSurface / clipmapVertex / clipmapEvaluateLod
// consumers read authoritative poroelastic deformation with zero duplicate stamp simulation.
kernel void clipmapSyncFromNestedDeformation(
	texture2d<float, access::write> deformTex [[texture( 0 )]],
	texture2d<float, access::read> state0 [[texture( 1 )]],
	texture2d<float, access::read> aux0 [[texture( 2 )]],
	texture2d<float, access::read> state1 [[texture( 3 )]],
	texture2d<float, access::read> aux1 [[texture( 4 )]],
	texture2d<float, access::read> state2 [[texture( 5 )]],
	texture2d<float, access::read> aux2 [[texture( 6 )]], constant ClipmapFrameParams& params [[buffer( 0 )]],
	constant engine::physics::deformation::multiscale::NestedClipmapLookupUniforms& lookup [[buffer( 1 )]],
	uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( deformTex.get_width(), deformTex.get_height() );
	if ( any( gid >= dims ) )
		return;
	if ( params.deformWindowCm.w <= 0.0f || params.deformWindowCm.z <= 1.0f ) {
		deformTex.write( float4( 0.0f ), gid );
		return;
	}
	const float extentCm = params.deformWindowCm.z;
	const float2 invDims = 1.0f / max( float2( dims ), float2( 1.0f ) );
	const float2 uv = ( float2( gid ) + 0.5f ) * invDims;
	const float2 winOrigin = params.deformWindowCm.xy - float2( extentCm * 0.5f );
	const float2 originUv = fract( winOrigin / extentCm );
	const float2 relUv = fract( uv - originUv );
	const float2 worldXY = winOrigin + relUv * extentCm;

	const ClipmapNestedDeformChannels ch =
		clipmapSampleNestedDeformationChannels( worldXY, lookup, state0, aux0, state1, aux1, state2, aux2 );
	deformTex.write(
		float4( ch.depressCm, ch.rimCm, clipmapWaterMmToWetness01( ch.squeezedWaterMm ), ch.compaction01 ),
		gid );
}

// Legacy standalone footprint stamper retained for backwards-compatible unit tests.
// Authoritative engine path: NestedDeformationClipmap (`nestedDeformStampKernel` +
// `nestedDeformRelaxKernel`) consumed via `clipmapSyncFromNestedDeformation` or `clipmapEvalSurfaceNested`.
kernel void clipmapStampDeformation( texture2d<float, access::read_write> deformTex [[texture( 0 )]],
									 constant ClipmapFrameParams& params [[buffer( 0 )]],
									 constant DeformationStamp* stamps [[buffer( 1 )]],
									 constant uint32_t& stampCount [[buffer( 2 )]],
									 uint2 gid [[thread_position_in_grid]],
									 uint2 lid [[thread_position_in_threadgroup]],
									 uint2 tgId [[threadgroup_position_in_grid]] ) {
	constexpr uint32_t kMaxTileStamps = 64u;
	threadgroup uint32_t tgStampIndices[kMaxTileStamps];
	threadgroup atomic_uint tgStampCount;

	const uint32_t flatLid = lid.y * 16u + lid.x;
	if ( flatLid == 0u ) {
		atomic_store_explicit( &tgStampCount, 0u, memory_order_relaxed );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint2 dims = uint2( deformTex.get_width(), deformTex.get_height() );
	const float extentCm = max( params.deformWindowCm.z, 1.0f );
	const float invExtentCm = 1.0f / extentCm;
	const float2 invDims = 1.0f / max( float2( dims ), float2( 1.0f ) );
	const float2 tileCenterUv = ( float2( tgId * 16u ) + 8.0f ) * invDims;
	const float2 tileHalfCm = ( 8.0f * invDims ) * extentCm;

	// Cooperative 256-thread toroidal AABB culling across all stamps.
	for ( uint32_t i = flatLid; i < stampCount; i += 256u ) {
		const DeformationStamp st = stamps[i];
		const float radCm = 1.55f * max( max( st.shapeCm.x, 1.0f ), max( st.shapeCm.y, 1.0f ) );
		const float2 stUv = fract( st.posDirCm.xy * invExtentCm );
		float2 dUv = stUv - tileCenterUv;
		dUv -= round( dUv );
		const float2 dCm = abs( dUv ) * extentCm;
		if ( dCm.x <= tileHalfCm.x + radCm && dCm.y <= tileHalfCm.y + radCm ) {
			const uint32_t slot = atomic_fetch_add_explicit( &tgStampCount, 1u, memory_order_relaxed );
			if ( slot < kMaxTileStamps ) {
				tgStampIndices[slot] = i;
			}
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint32_t activeCount = atomic_load_explicit( &tgStampCount, memory_order_relaxed );
	if ( activeCount == 0u || any( gid >= dims ) )
		return;

	const float2 uv = ( float2( gid ) + 0.5f ) * invDims;
	const float2 winOrigin = params.deformWindowCm.xy - float2( extentCm * 0.5f );
	const float2 originUv = fract( winOrigin * invExtentCm );
	const float2 relUv = fract( uv - originUv );
	const float2 worldXY = winOrigin + relUv * extentCm;

	float addDepress = 1e9f;
	float addRim = -1e9f;
	float addWet = 0.0f;
	float addComp = 0.0f;
	bool touched = false;

	const bool useTileList = ( activeCount <= kMaxTileStamps );
	const uint32_t loopCount = useTileList ? activeCount : stampCount;
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const DeformationStamp st = stamps[useTileList ? tgStampIndices[k] : k];
		const float fwdLen = length( st.posDirCm.zw );
		const float2 fwd = ( fwdLen > 1e-5f ) ? ( st.posDirCm.zw / fwdLen ) : float2( 1.0f, 0.0f );
		const float2 right = float2( -fwd.y, fwd.x );
		const float2 delta = worldXY - st.posDirCm.xy;
		const float along = dot( delta, fwd ) / max( st.shapeCm.x, 1.0f );
		const float across = dot( delta, right ) / max( st.shapeCm.y, 1.0f );
		const float r2 = along * along + across * across;
		if ( r2 >= 1.55f * 1.55f )
			continue;
		const float depth = max( st.shapeCm.z, 0.0f );
		const float rimH = ( st.shapeCm.w > 0.0f ) ? st.shapeCm.w : ( depth * kDeformMassConservingRimRatio );
		touched = true;
		if ( r2 < 1.0f ) {
			const float bowl = 1.0f - r2;
			addDepress = min( addDepress, -depth * bowl );
			addWet = max( addWet, saturate( st.wetnessMeta.x ) * bowl );
			addComp = max( addComp, saturate( st.wetnessMeta.y ) * bowl );
		} else {
			const float r = sqrt( r2 );
			const float rimProfile = sin( ( ( r - 1.0f ) * ( 1.0f / 0.55f ) ) * 3.14159265f );
			addRim = max( addRim, rimH * rimProfile );
			addComp = max( addComp, saturate( st.wetnessMeta.y ) * 0.35f * rimProfile );
		}
	}
	if ( !touched )
		return;

	const float4 cur = deformTex.read( gid );
	const float depressCm = min( cur.r, addDepress );
	const float rimCm = max( cur.g, addRim );
	const float wetness = max( cur.b, saturate( addWet ) );
	const float compaction = max( cur.a, saturate( addComp ) );
	deformTex.write( float4( depressCm, rimCm, saturate( wetness ), saturate( compaction ) ), gid );
}

// Temporal snow-fill / mud relaxation & evaporation decay for rolling DeformationField RT.
kernel void clipmapDecayDeformation( texture2d<float, access::read_write> deformTex [[texture( 0 )]],
									 constant float4& decayRates
									 [[buffer( 0 )]], // x=heightDecay, y=wetDecay, z=compDecay, w=dtSec
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( deformTex.get_width(), deformTex.get_height() );
	if ( any( gid >= dims ) )
		return;
	float4 cur = deformTex.read( gid );
	const float dt = max( decayRates.w, 0.0f );
	cur.rg *= exp( -max( decayRates.x, 0.0f ) * dt );
	cur.b *= exp( -max( decayRates.y, 0.0f ) * dt );
	cur.a *= exp( -max( decayRates.z, 0.0f ) * dt );
	deformTex.write( cur, gid );
}

// Generates conservative Min-Max height mip level m from mip level m-1 with exact odd-dimension border fold:
//   R = conservative minimum height in block (enables coarse-mip occluded early-out!)
//   G = conservative maximum height in block (enables coarse-mip empty-valley leaps!)
kernel void clipmapBuildMinMaxHeightMip( texture2d<float, access::read> srcMip [[texture( 0 )]],
										 texture2d<float, access::write> dstMip [[texture( 1 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dstDims = uint2( dstMip.get_width(), dstMip.get_height() );
	if ( any( gid >= dstDims ) )
		return;
	const uint2 srcDims = uint2( srcMip.get_width(), srcMip.get_height() );
	const uint2 maxSrc = srcDims - uint2( 1u );
	const uint2 base = gid * 2u;
	const uint2 p00 = min( base, maxSrc );
	const uint2 p10 = min( base + uint2( 1u, 0u ), maxSrc );
	const uint2 p01 = min( base + uint2( 0u, 1u ), maxSrc );
	const uint2 p11 = min( base + uint2( 1u, 1u ), maxSrc );

	const float2 h00 = srcMip.read( p00 ).rg;
	const float2 h10 = srcMip.read( p10 ).rg;
	const float2 h01 = srcMip.read( p01 ).rg;
	const float2 h11 = srcMip.read( p11 ).rg;

	float2 mm = float2( min( min( h00.x, h10.x ), min( h01.x, h11.x ) ),
						max( max( h00.y, h10.y ), max( h01.y, h11.y ) ) );
	const bool oddX = ( ( srcDims.x & 1u ) != 0u ) && ( srcDims.x > 1u ) && ( gid.x + 1u == dstDims.x );
	const bool oddY = ( ( srcDims.y & 1u ) != 0u ) && ( srcDims.y > 1u ) && ( gid.y + 1u == dstDims.y );
	if ( oddX ) {
		const float2 h20 = srcMip.read( uint2( maxSrc.x, p00.y ) ).rg;
		const float2 h21 = srcMip.read( uint2( maxSrc.x, p01.y ) ).rg;
		mm = float2( min( mm.x, min( h20.x, h21.x ) ), max( mm.y, max( h20.y, h21.y ) ) );
	}
	if ( oddY ) {
		const float2 h02 = srcMip.read( uint2( p00.x, maxSrc.y ) ).rg;
		const float2 h12 = srcMip.read( uint2( p10.x, maxSrc.y ) ).rg;
		mm = float2( min( mm.x, min( h02.x, h12.x ) ), max( mm.y, max( h02.y, h12.y ) ) );
	}
	if ( oddX && oddY ) {
		const float2 h22 = srcMip.read( maxSrc ).rg;
		mm = float2( min( mm.x, h22.x ), max( mm.y, h22.y ) );
	}
	dstMip.write( float4( mm.x, mm.y, 0.0f, 0.0f ), gid );
}

// Folds exact disjoint trailing srcMip strips when an NPOT odd column/row crosses the TG boundary.
inline float2 clipmapFoldTrailingSrcStrips( texture2d<float, access::read> srcMip, uint2 srcDims, uint2 gMip,
											uint2 dstDims, uint32_t mipFootprint, bool oddXCross,
											bool oddYCross, float2 mm ) {
	const uint32_t xStart = gMip.x * mipFootprint;
	const uint32_t yStart = gMip.y * mipFootprint;
	const uint32_t xTileEnd = min( xStart + mipFootprint, srcDims.x );
	const uint32_t yTileEnd = min( yStart + mipFootprint, srcDims.y );
	const uint32_t xEndAll = ( gMip.x + 1u == dstDims.x ) ? srcDims.x : xTileEnd;
	const uint32_t yEndAll = ( gMip.y + 1u == dstDims.y ) ? srcDims.y : yTileEnd;
	if ( oddXCross ) {
		for ( uint32_t sy = yStart; sy < yEndAll; ++sy ) {
			for ( uint32_t sx = xTileEnd; sx < srcDims.x; ++sx ) {
				const float2 h = srcMip.read( uint2( sx, sy ) ).rg;
				mm = float2( min( mm.x, h.x ), max( mm.y, h.y ) );
			}
		}
	}
	if ( oddYCross ) {
		const uint32_t xLimY = oddXCross ? xTileEnd : xEndAll;
		for ( uint32_t sy = yTileEnd; sy < srcDims.y; ++sy ) {
			for ( uint32_t sx = xStart; sx < xLimY; ++sx ) {
				const float2 h = srcMip.read( uint2( sx, sy ) ).rg;
				mm = float2( min( mm.x, h.x ), max( mm.y, h.y ) );
			}
		}
	}
	return mm;
}

// SPD-style multi-mip fused Min-Max Height Pyramid builder (16x16 TG -> up to 5 consecutive mips in SRAM!)
// Eliminates intermediate global-memory round-trips and barriers with exact odd-dimension border folding.
kernel void clipmapBuildMinMaxHeightSpd( texture2d<float, access::read> srcMip [[texture( 0 )]],
										 texture2d<float, access::write> dstMip1 [[texture( 1 )]],
										 texture2d<float, access::write> dstMip2 [[texture( 2 )]],
										 texture2d<float, access::write> dstMip3 [[texture( 3 )]],
										 texture2d<float, access::write> dstMip4 [[texture( 4 )]],
										 texture2d<float, access::write> dstMip5 [[texture( 5 )]],
										 constant uint32_t& mipBatchCount [[buffer( 0 )]],
										 uint2 gid [[thread_position_in_grid]],
										 uint2 lid [[thread_position_in_threadgroup]],
										 uint2 tgId [[threadgroup_position_in_grid]] ) {
	threadgroup float2 tgA[16][16];
	threadgroup float2 tgB[8][8];

	const uint2 srcDims = uint2( srcMip.get_width(), srcMip.get_height() );
	const uint2 d1Dims = uint2( dstMip1.get_width(), dstMip1.get_height() );
	float2 mm1 = float2( 1e30f, -1e30f );
	if ( all( gid < d1Dims ) ) {
		const uint2 maxSrc = srcDims - uint2( 1u );
		const uint2 base = gid * 2u;
		const uint2 p00 = min( base, maxSrc );
		const uint2 p10 = min( base + uint2( 1u, 0u ), maxSrc );
		const uint2 p01 = min( base + uint2( 0u, 1u ), maxSrc );
		const uint2 p11 = min( base + uint2( 1u, 1u ), maxSrc );
		const float2 h00 = srcMip.read( p00 ).rg;
		const float2 h10 = srcMip.read( p10 ).rg;
		const float2 h01 = srcMip.read( p01 ).rg;
		const float2 h11 = srcMip.read( p11 ).rg;
		mm1 = float2( min( min( h00.x, h10.x ), min( h01.x, h11.x ) ),
					  max( max( h00.y, h10.y ), max( h01.y, h11.y ) ) );
		const bool oddX = ( ( srcDims.x & 1u ) != 0u ) && ( srcDims.x > 1u ) && ( gid.x + 1u == d1Dims.x );
		const bool oddY = ( ( srcDims.y & 1u ) != 0u ) && ( srcDims.y > 1u ) && ( gid.y + 1u == d1Dims.y );
		if ( oddX ) {
			const float2 h20 = srcMip.read( uint2( maxSrc.x, p00.y ) ).rg;
			const float2 h21 = srcMip.read( uint2( maxSrc.x, p01.y ) ).rg;
			mm1 = float2( min( mm1.x, min( h20.x, h21.x ) ), max( mm1.y, max( h20.y, h21.y ) ) );
		}
		if ( oddY ) {
			const float2 h02 = srcMip.read( uint2( p00.x, maxSrc.y ) ).rg;
			const float2 h12 = srcMip.read( uint2( p10.x, maxSrc.y ) ).rg;
			mm1 = float2( min( mm1.x, min( h02.x, h12.x ) ), max( mm1.y, max( h02.y, h12.y ) ) );
		}
		if ( oddX && oddY ) {
			const float2 h22 = srcMip.read( maxSrc ).rg;
			mm1 = float2( min( mm1.x, h22.x ), max( mm1.y, h22.y ) );
		}
		dstMip1.write( float4( mm1.x, mm1.y, 0.0f, 0.0f ), gid );
	}
	if ( mipBatchCount <= 1u )
		return;
	tgA[lid.y][lid.x] = mm1;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Mip 2: 8x8 per TG (reads tgA[16][16], folds TG-crossing NPOT trailing strips from srcMip, writes dstMip2 + tgB[8][8])
	const uint2 d2Dims = uint2( dstMip2.get_width(), dstMip2.get_height() );
	if ( lid.x < 8u && lid.y < 8u ) {
		const uint2 g2 = tgId * 8u + lid;
		float2 mm2 = float2( 1e30f, -1e30f );
		if ( all( g2 < d2Dims ) ) {
			const uint32_t maxLX = min( 15u, d1Dims.x - 1u - tgId.x * 16u );
			const uint32_t maxLY = min( 15u, d1Dims.y - 1u - tgId.y * 16u );
			const uint32_t lx0 = lid.x * 2u;
			const uint32_t ly0 = lid.y * 2u;
			const uint32_t lx1 = min( lx0 + 1u, maxLX );
			const uint32_t ly1 = min( ly0 + 1u, maxLY );
			const float2 v00 = tgA[ly0][lx0];
			const float2 v10 = tgA[ly0][lx1];
			const float2 v01 = tgA[ly1][lx0];
			const float2 v11 = tgA[ly1][lx1];
			mm2 = float2( min( min( v00.x, v10.x ), min( v01.x, v11.x ) ),
						  max( max( v00.y, v10.y ), max( v01.y, v11.y ) ) );
			const bool oddX = ( ( d1Dims.x & 1u ) != 0u ) && ( d1Dims.x > 1u ) && ( g2.x + 1u == d2Dims.x );
			const bool oddY = ( ( d1Dims.y & 1u ) != 0u ) && ( d1Dims.y > 1u ) && ( g2.y + 1u == d2Dims.y );
			const bool oddXCross = oddX && ( d1Dims.x > ( tgId.x + 1u ) * 16u );
			const bool oddYCross = oddY && ( d1Dims.y > ( tgId.y + 1u ) * 16u );
			if ( oddX && !oddXCross ) {
				const float2 v20 = tgA[ly0][maxLX];
				const float2 v21 = tgA[ly1][maxLX];
				mm2 = float2( min( mm2.x, min( v20.x, v21.x ) ), max( mm2.y, max( v20.y, v21.y ) ) );
			}
			if ( oddY && !oddYCross ) {
				const float2 v02 = tgA[maxLY][lx0];
				const float2 v12 = tgA[maxLY][lx1];
				mm2 = float2( min( mm2.x, min( v02.x, v12.x ) ), max( mm2.y, max( v02.y, v12.y ) ) );
			}
			if ( oddX && !oddXCross && oddY && !oddYCross ) {
				const float2 v22 = tgA[maxLY][maxLX];
				mm2 = float2( min( mm2.x, v22.x ), max( mm2.y, v22.y ) );
			}
			if ( oddXCross || oddYCross ) {
				mm2 = clipmapFoldTrailingSrcStrips( srcMip, srcDims, g2, d2Dims, 4u, oddXCross, oddYCross, mm2 );
			}
			dstMip2.write( float4( mm2.x, mm2.y, 0.0f, 0.0f ), g2 );
		}
		tgB[lid.y][lid.x] = mm2;
	}
	if ( mipBatchCount <= 2u )
		return;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Mip 3: 4x4 per TG (reads tgB[8][8], folds TG-crossing NPOT trailing strips from srcMip, writes dstMip3 + tgA[4][4])
	const uint2 d3Dims = uint2( dstMip3.get_width(), dstMip3.get_height() );
	if ( lid.x < 4u && lid.y < 4u ) {
		const uint2 g3 = tgId * 4u + lid;
		float2 mm3 = float2( 1e30f, -1e30f );
		if ( all( g3 < d3Dims ) ) {
			const uint32_t maxLX = min( 7u, d2Dims.x - 1u - tgId.x * 8u );
			const uint32_t maxLY = min( 7u, d2Dims.y - 1u - tgId.y * 8u );
			const uint32_t lx0 = lid.x * 2u;
			const uint32_t ly0 = lid.y * 2u;
			const uint32_t lx1 = min( lx0 + 1u, maxLX );
			const uint32_t ly1 = min( ly0 + 1u, maxLY );
			const float2 v00 = tgB[ly0][lx0];
			const float2 v10 = tgB[ly0][lx1];
			const float2 v01 = tgB[ly1][lx0];
			const float2 v11 = tgB[ly1][lx1];
			mm3 = float2( min( min( v00.x, v10.x ), min( v01.x, v11.x ) ),
						  max( max( v00.y, v10.y ), max( v01.y, v11.y ) ) );
			const bool oddX = ( ( d2Dims.x & 1u ) != 0u ) && ( d2Dims.x > 1u ) && ( g3.x + 1u == d3Dims.x );
			const bool oddY = ( ( d2Dims.y & 1u ) != 0u ) && ( d2Dims.y > 1u ) && ( g3.y + 1u == d3Dims.y );
			const bool oddXCross = oddX && ( d2Dims.x > ( tgId.x + 1u ) * 8u );
			const bool oddYCross = oddY && ( d2Dims.y > ( tgId.y + 1u ) * 8u );
			if ( oddX && !oddXCross ) {
				const float2 v20 = tgB[ly0][maxLX];
				const float2 v21 = tgB[ly1][maxLX];
				mm3 = float2( min( mm3.x, min( v20.x, v21.x ) ), max( mm3.y, max( v20.y, v21.y ) ) );
			}
			if ( oddY && !oddYCross ) {
				const float2 v02 = tgB[maxLY][lx0];
				const float2 v12 = tgB[maxLY][lx1];
				mm3 = float2( min( mm3.x, min( v02.x, v12.x ) ), max( mm3.y, max( v02.y, v12.y ) ) );
			}
			if ( oddX && !oddXCross && oddY && !oddYCross ) {
				const float2 v22 = tgB[maxLY][maxLX];
				mm3 = float2( min( mm3.x, v22.x ), max( mm3.y, v22.y ) );
			}
			if ( oddXCross || oddYCross ) {
				mm3 = clipmapFoldTrailingSrcStrips( srcMip, srcDims, g3, d3Dims, 8u, oddXCross, oddYCross, mm3 );
			}
			dstMip3.write( float4( mm3.x, mm3.y, 0.0f, 0.0f ), g3 );
		}
		tgA[lid.y][lid.x] = mm3;
	}
	if ( mipBatchCount <= 3u )
		return;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Mip 4: 2x2 per TG (reads tgA[4][4], folds TG-crossing NPOT trailing strips from srcMip, writes dstMip4 + tgB[2][2])
	const uint2 d4Dims = uint2( dstMip4.get_width(), dstMip4.get_height() );
	if ( lid.x < 2u && lid.y < 2u ) {
		const uint2 g4 = tgId * 2u + lid;
		float2 mm4 = float2( 1e30f, -1e30f );
		if ( all( g4 < d4Dims ) ) {
			const uint32_t maxLX = min( 3u, d3Dims.x - 1u - tgId.x * 4u );
			const uint32_t maxLY = min( 3u, d3Dims.y - 1u - tgId.y * 4u );
			const uint32_t lx0 = lid.x * 2u;
			const uint32_t ly0 = lid.y * 2u;
			const uint32_t lx1 = min( lx0 + 1u, maxLX );
			const uint32_t ly1 = min( ly0 + 1u, maxLY );
			const float2 v00 = tgA[ly0][lx0];
			const float2 v10 = tgA[ly0][lx1];
			const float2 v01 = tgA[ly1][lx0];
			const float2 v11 = tgA[ly1][lx1];
			mm4 = float2( min( min( v00.x, v10.x ), min( v01.x, v11.x ) ),
						  max( max( v00.y, v10.y ), max( v01.y, v11.y ) ) );
			const bool oddX = ( ( d3Dims.x & 1u ) != 0u ) && ( d3Dims.x > 1u ) && ( g4.x + 1u == d4Dims.x );
			const bool oddY = ( ( d3Dims.y & 1u ) != 0u ) && ( d3Dims.y > 1u ) && ( g4.y + 1u == d4Dims.y );
			const bool oddXCross = oddX && ( d3Dims.x > ( tgId.x + 1u ) * 4u );
			const bool oddYCross = oddY && ( d3Dims.y > ( tgId.y + 1u ) * 4u );
			if ( oddX && !oddXCross ) {
				const float2 v20 = tgA[ly0][maxLX];
				const float2 v21 = tgA[ly1][maxLX];
				mm4 = float2( min( mm4.x, min( v20.x, v21.x ) ), max( mm4.y, max( v20.y, v21.y ) ) );
			}
			if ( oddY && !oddYCross ) {
				const float2 v02 = tgA[maxLY][lx0];
				const float2 v12 = tgA[maxLY][lx1];
				mm4 = float2( min( mm4.x, min( v02.x, v12.x ) ), max( mm4.y, max( v02.y, v12.y ) ) );
			}
			if ( oddX && !oddXCross && oddY && !oddYCross ) {
				const float2 v22 = tgA[maxLY][maxLX];
				mm4 = float2( min( mm4.x, v22.x ), max( mm4.y, v22.y ) );
			}
			if ( oddXCross || oddYCross ) {
				mm4 = clipmapFoldTrailingSrcStrips( srcMip, srcDims, g4, d4Dims, 16u, oddXCross, oddYCross, mm4 );
			}
			dstMip4.write( float4( mm4.x, mm4.y, 0.0f, 0.0f ), g4 );
		}
		tgB[lid.y][lid.x] = mm4;
	}
	if ( mipBatchCount <= 4u )
		return;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Mip 5: 1x1 per TG (reads tgB[2][2], folds exact NPOT oddX/oddY trailing strips from srcMip, writes dstMip5)
	const uint2 d5Dims = uint2( dstMip5.get_width(), dstMip5.get_height() );
	if ( lid.x == 0u && lid.y == 0u && all( tgId < d5Dims ) ) {
		const uint32_t maxLX = min( 1u, d4Dims.x - 1u - tgId.x * 2u );
		const uint32_t maxLY = min( 1u, d4Dims.y - 1u - tgId.y * 2u );
		const float2 v00 = tgB[0][0];
		const float2 v10 = tgB[0][maxLX];
		const float2 v01 = tgB[maxLY][0];
		const float2 v11 = tgB[maxLY][maxLX];
		float2 mm5 = float2( min( min( v00.x, v10.x ), min( v01.x, v11.x ) ),
							 max( max( v00.y, v10.y ), max( v01.y, v11.y ) ) );
		const bool oddX = ( ( d4Dims.x & 1u ) != 0u ) && ( d4Dims.x > 1u ) && ( tgId.x + 1u == d5Dims.x );
		const bool oddY = ( ( d4Dims.y & 1u ) != 0u ) && ( d4Dims.y > 1u ) && ( tgId.y + 1u == d5Dims.y );
		if ( oddX || oddY ) {
			mm5 = clipmapFoldTrailingSrcStrips( srcMip, srcDims, tgId, d5Dims, 32u, oddX, oddY, mm5 );
		}
		dstMip5.write( float4( mm5.x, mm5.y, 0.0f, 0.0f ), tgId );
	}
}

// Long-distance horizon-spanning terrain heightfield shadow map raymarcher.
kernel void clipmapHeightfieldShadow( texture2d<float, access::sample> heightPyramid [[texture( 0 )]],
									  texture2d<float, access::write> outShadow [[texture( 1 )]],
									  constant ClipmapFrameParams& params [[buffer( 0 )]],
									  uint2 gid [[thread_position_in_grid]] ) {
	const uint2 dims = uint2( outShadow.get_width(), outShadow.get_height() );
	if ( any( gid >= dims ) )
		return;
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( dims );
	const float2 worldXY = params.heightOriginSpanCm.xy + uv * params.heightOriginSpanCm.zw;
	const float baseZ = clipmapSampleBaseHeightCm( worldXY, params, heightPyramid );
	const HeightfieldShadowResult r =
		clipmapTraceHeightfieldShadow( float3( worldXY.x, worldXY.y, baseZ ), params, heightPyramid );
	outShadow.write( float4( r.visibility, float( r.steps ), r.minClearance, 1.0f ), gid );
}

// Batched world-space heightfield shadow query kernel (arbitrary surface points in cm).
kernel void clipmapHeightfieldShadowBatch( texture2d<float, access::sample> heightPyramid [[texture( 0 )]],
										   constant ClipmapFrameParams& params [[buffer( 0 )]],
										   const device HeightfieldShadowQuery* queries [[buffer( 1 )]],
										   device HeightfieldShadowResult* outResults [[buffer( 2 )]],
										   constant uint32_t& queryCount [[buffer( 3 )]],
										   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const HeightfieldShadowQuery q = queries[gid];
	float3 startCm = q.worldPosCm.xyz + float3( 0.0f, 0.0f, q.worldPosCm.w );
	outResults[gid] = clipmapTraceHeightfieldShadow( startCm, params, heightPyramid );
}
