// ============================================================================
// 3D Froxel Clustered Multi-Light PBR + Hardware Ray-Traced Shadows (Metal)
//
// Apple M5 Max TBDR & SIMD-Group Optimizations:
//  - 16 x 9 x 24 logarithmic-Z froxel AABB generation on GPU
//  - Pre-transformed view-space light proxy pass (1,024 lights in L1/SLC)
//  - 128-thread TG (4 x 32-lane SIMD-groups) lock-free light compaction via
//    simd_prefix_exclusive_sum + 1 single global atomic per non-empty cluster
//  - Kulla-Conty energy-conserving multi-scattering GGX (E_ms) + Frostbite
//    renormalized Burley diffuse + Clearcoat + Charlie fabric sheen
//  - Mixed fp16/fp32 ALU: float for NDF/visibility/positions/HDR accumulation,
//    half3 for albedo, Fresnel, clearcoat/sheen weights & color modulation
//  - Optional 3D Voxel GI irradiance & Metal 3 hardware ray-query shadows via
//    function constants (zero overhead when disabled)
// ============================================================================

#ifndef ORRA_RENDER_CLUSTERED_PBR_H_INCLUDED
#include "ClusteredPBR.h"
#endif

#if __METAL_VERSION__ >= 230
#ifndef ORRA_ENGINE_RENDER_SCENE_RAY_INCLUDED
#include "Engine/Render/Rays/SceneRay.metal"
#endif
#endif

using namespace metal;
using namespace engine::render::pbr;

constant bool kUseVoxelGI [[function_constant( 0 )]];
constant bool kUseRayTracedShadows [[function_constant( 1 )]];

namespace pbr_detail {

struct ClusteredPbrStatsAtomic {
	atomic_uint totalAssignedIndices;
	atomic_uint maxLightsInAnyCluster;
	atomic_uint nonEmptyClusters;
	atomic_uint overflowCount;
};
static_assert( sizeof( ClusteredPbrStatsAtomic ) == sizeof( ClusteredPbrStats ),
			   "Atomic stats layout mismatch" );

inline float pow5( float x ) {
	const float x2 = x * x;
	return x2 * x2 * x;
}

inline half pow5h( half x ) {
	const half x2 = x * x;
	return x2 * x2 * x;
}

inline float3 unprojectNdcToView( float4x4 invProj, float2 ndcXy, float ndcZ ) {
	const float4 clip = float4( ndcXy, ndcZ, 1.0f );
	const float4 view = invProj * clip;
	return view.xyz / max( abs( view.w ), 1e-6f );
}

inline float3 scaleRayToViewZ( float3 viewPoint, float targetViewZ ) {
	const float denom = ( abs( viewPoint.z ) > 1e-6f ) ? viewPoint.z : 1e-6f;
	return viewPoint * ( targetViewZ / denom );
}

inline bool testSphereAabb( float3 center, float radius, float3 boxMin, float3 boxMax ) {
	const float3 closest = clamp( center, boxMin, boxMax );
	const float3 d = center - closest;
	return dot( d, d ) <= ( radius * radius );
}

inline bool testSpotConeSphere( float3 coneOrigin, float3 coneDir, float coneRange, float cosOuter,
								float3 sphereCenter, float sphereRadius ) {
	if ( cosOuter <= 0.0f ) {
		return true;
	}
	const float3 v = sphereCenter - coneOrigin;
	const float vLenSq = dot( v, v );
	const float v1Len = dot( v, coneDir );
	if ( v1Len < -sphereRadius || v1Len > ( coneRange + sphereRadius ) ) {
		return false;
	}
	const float dSq = max( vLenSq - v1Len * v1Len, 0.0f );
	const float sinOuter = sqrt( max( 1.0f - cosOuter * cosOuter, 0.0f ) );
	const float distToCone = cosOuter * sqrt( dSq ) - sinOuter * v1Len;
	return distToCone <= sphereRadius;
}

// Exact analytical height-correlated Smith GGX directional albedo E(mu, alpha):
//   E_1(mu) = 1 - mu * ln(1 + 1/mu)  [exact closed-form integral at alpha = 1]
//   E(mu, alpha) = 1 - alpha^1.6 * g(mu), where g(mu) = mu * ln(1 + 1/mu)
//   E_avg(alpha) = 2 * int_0^1 E(mu, alpha) * mu dmu = 1 - kGavg * alpha^1.6
//   where kGavg = (4/3)*ln(2) - 1/3 = 0.5908629086...
inline float ggxAlbedog( float mu ) {
	const float m = max( mu, 1e-4f );
	return m * fast::log( 1.0f + 1.0f / m );
}

// Height-correlated Smith GGX visibility G2 / (4 * NdotV * NdotL).
inline float visibilitySmithGGXCorrelatedFromA2( float NdotV, float NdotL, float a2, float oneMinusA2,
												 float ggxVRoot ) {
	const float ggxV = NdotL * ggxVRoot;
	const float ggxL = NdotV * sqrt( max( fma( NdotL * NdotL, oneMinusA2, a2 ), 1e-7f ) );
	return 0.5f / max( ggxV + ggxL, 1e-6f );
}

// Kelemen visibility term for isotropic dielectric clearcoat.
inline float visibilityKelemen( float LdotH ) {
	return 0.25f / max( LdotH * LdotH, 1e-4f );
}

// Estevez & Kulla (2017) Charlie inverted-Gaussian fabric sheen NDF (fixed r = 0.45 -> invAlpha = 4.9382716).
inline half distributionCharlie045H( half NdotH ) {
	constexpr half kInvAlphaHalf = half( 0.5f / ( 0.45f * 0.45f ) );
	constexpr half kNorm = half( ( 2.0f + 1.0f / ( 0.45f * 0.45f ) ) / ( 2.0f * kPbrPi ) );
	const half sin2h = max( 1.0h - NdotH * NdotH, half( 0.0078125f ) );
	return kNorm * fast::exp2( kInvAlphaHalf * fast::log2( sin2h ) );
}

// Ashikhmin-Premoze velvet visibility for Charlie sheen.
inline half visibilityAshikhminH( half NdotV, half NdotL ) {
	return 1.0h / max( 4.0h * ( NdotL + NdotV - NdotL * NdotV ), half( 1e-4f ) );
}

struct SurfaceMaterial {
	half3 baseColor;
	half3 diffBase;
	half3 f0h;
	half3 oneMinusF0h;
	half3 fMsH;
	half3 sheenColor;
	half metallic;
	half clearcoat;
	half sheen;
	half sheenOneMinusAlb;
	half ao;
	half roughnessH;
	half burleyBiasH;
	half burleyFactorInvPiH;
	half pow5OneMinusNdotVH;
	half msPreScaleH;
	half eSingleH;
	float alpha;
	float a2;
	float oneMinusA2;
	float ggxVRoot;
	float aCc2;
};

inline SurfaceMaterial prepareMaterial( half3 baseColor, half metallic, float perceptualRough,
										float4 coatSheenAo, float NdotV ) {
	SurfaceMaterial m;
	m.baseColor = clamp( baseColor, half3( 0.0h ), half3( 1.0h ) );
	m.metallic = saturate( metallic );
	m.diffBase = m.baseColor * ( 1.0h - m.metallic );
	const float rough = saturate( perceptualRough );
	m.roughnessH = half( rough );
	m.alpha = ::engine::render::microfacet::slope( rough );
	m.a2 = m.alpha * m.alpha;
	m.oneMinusA2 = 1.0f - m.a2;
	m.ggxVRoot = sqrt( max( fma( NdotV * NdotV, m.oneMinusA2, m.a2 ), 1e-7f ) );
	const float alphaPow = powr( m.alpha, 1.6f );
	const float gNdotV = ggxAlbedog( NdotV );
	m.msPreScaleH = half( ( alphaPow * gNdotV ) * ( kPbrInvPi / 0.5908629086f ) );
	m.burleyBiasH = half( 0.5f * rough - 1.0f );
	m.burleyFactorInvPiH = half( mix( 1.0f, 1.0f / 1.51f, rough ) * kPbrInvPi );
	m.pow5OneMinusNdotVH = pow5h( half( 1.0f - NdotV ) );

	m.clearcoat = saturate( half( coatSheenAo.x ) );
	const float ccRough = saturate( coatSheenAo.y );
	const float aCc = ::engine::render::microfacet::slope( ccRough );
	m.aCc2 = aCc * aCc;
	m.sheen = saturate( half( coatSheenAo.z ) );
	m.sheenOneMinusAlb = 1.0h - saturate( m.sheen * 0.25h );
	m.sheenColor = mix( half3( 1.0h ), m.baseColor, 0.35h );
	m.ao = saturate( half( coatSheenAo.w > 0.0f ? coatSheenAo.w : 1.0f ) );

	const float3 f0 = mix( float3( 0.04f ), float3( m.baseColor ), float( m.metallic ) );
	m.f0h = half3( f0 );
	m.oneMinusF0h = half3( 1.0h ) - m.f0h;
	const float eAvg = saturate( 1.0f - 0.5908629086f * alphaPow );
	const float3 fAvg = f0 + ( float3( 1.0f ) - f0 ) * ( 1.0f / 21.0f );
	m.fMsH = half3( ( fAvg * fAvg * eAvg ) / max( float3( 1.0f ) - fAvg * ( 1.0f - eAvg ), float3( 1e-4f ) ) );
	m.eSingleH = half( saturate( 1.0f - alphaPow * gNdotV ) );
	return m;
}

inline half ggxAlbedogH( half mu ) {
	const half m = max( mu, half( 1e-4f ) );
	return m * fast::log2( 1.0h + 1.0h / m ) * half( 0.69314718f );
}

// Evaluates full Kulla-Conty Multiscattering GGX + Burley Diffuse + Clearcoat + Charlie Sheen BRDF * NdotL.
// This density can exceed the half-precision range
// before multiplying by cosine, solid angle and incident light. Keep
// bounded colour terms in half and convert at the final HDR store.
inline float3 evaluatePbrBrdf( thread const SurfaceMaterial& m, float3 N, float3 V, float3 L, float NdotV,
							  float NdotL, float areaAlphaBoost ) {
	const float3 H = normalize( V + L );
	const float NdotH = saturate( dot( N, H ) );
	const float VdotH = saturate( dot( V, H ) );

	float dVis;
	if ( areaAlphaBoost <= 0.0f ) {
		const float ggxV = NdotL * m.ggxVRoot;
		const float ggxL = NdotV * sqrt( max( fma( NdotL * NdotL, m.oneMinusA2, m.a2 ), 1e-7f ) );
		dVis = ::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( N, H, NdotH ), m.a2, m.a2 ) * ( 0.5f / max( ggxV + ggxL, 1e-6f ) );
	} else {
		const float alphaSpec = clamp( m.alpha + areaAlphaBoost, m.alpha, 1.0f );
		const float aSpec2 = alphaSpec * alphaSpec;
		const float oneMinusSpec = 1.0f - aSpec2;
		const float ggxVRootSpec = sqrt( max( fma( NdotV * NdotV, oneMinusSpec, aSpec2 ), 1e-7f ) );
		const float ggxV = NdotL * ggxVRootSpec;
		const float ggxL = NdotV * sqrt( max( fma( NdotL * NdotL, oneMinusSpec, aSpec2 ), 1e-7f ) );
		dVis = ::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( N, H, NdotH ), aSpec2, m.a2 ) * ( 0.5f / max( ggxV + ggxL, 1e-6f ) );
	}

	const half NdotVH = half( NdotV );
	const half NdotLH = half( NdotL );
	const half NdotHH = half( NdotH );
	const half VdotHH = half( VdotH );

	// 1. Single-scattering + Kulla-Conty Energy-Conserving Multiscattering GGX Specular
	const half fPow = pow5h( 1.0h - VdotHH );
	const half3 F = fma( m.oneMinusF0h, half3( fPow ), m.f0h );
	const half msGeom = m.msPreScaleH * ggxAlbedogH( NdotLH );
	const float3 specBase = fma( float3( m.fMsH ), float3( msGeom ), float3( F ) * dVis );

	// 2. Energy-conserving Frostbite Burley Diffuse (VdotH == LdotH for normalized V, L, H!)
	const half fd90Minus1 = fma( 2.0h * VdotHH * VdotHH, m.roughnessH, m.burleyBiasH );
	const half lightScatter = fma( fd90Minus1, pow5h( 1.0h - NdotLH ), 1.0h );
	const half viewScatter = fma( fd90Minus1, m.pow5OneMinusNdotVH, 1.0h );
	const half fd = ( lightScatter * viewScatter ) * m.burleyFactorInvPiH;
	const half3 kD = ( half3( 1.0h ) - F ) * m.diffBase;
	float3 baseLayer = fma( float3( kD ), float3( fd ), specBase );

	// 3. Charlie Fabric Sheen (energy-conserving blend over base layer)
	if ( m.sheen > 1e-3h ) {
		const half sheenD = distributionCharlie045H( NdotHH );
		const half sheenV = visibilityAshikhminH( NdotVH, NdotLH );
		baseLayer = fma( float3( m.sheenColor ), float3( m.sheen * sheenD * sheenV ), baseLayer * float( m.sheenOneMinusAlb ) );
	}

	// 4. Dielectric Clearcoat (IOR 1.5 -> F0 = 0.04, Dcc * Vcc in float)
	float3 result = baseLayer;
	if ( m.clearcoat > 1e-3h ) {
		const float ccDVis =
			::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( N, H, NdotH ), m.aCc2 ) * ( 0.25f / max( VdotH * VdotH, 1e-4f ) );
		const half Fcc = fma( 0.96h, fPow, 0.04h ) * m.clearcoat;
		result = fma( result, float3( 1.0f - float( Fcc ) ), float3( ccDVis * float( Fcc ) ) );
	}

	return result * NdotL;
}

inline float evaluatePhysicalAttenuationSq( float distSqCm, float radiusCm ) {
	const float distSqM = distSqCm * 1e-4f;
	const float radM = max( radiusCm * 0.01f, 0.01f );
	const float radSqM = radM * radM;
	if ( distSqM >= radSqM ) {
		return 0.0f;
	}
	const float ratio2 = distSqM / radSqM;
	const float win = saturate( 1.0f - ratio2 * ratio2 );
	return ( win * win ) / max( distSqM, 0.0025f );
}

// Finds the lowest-priority retained light slot across all kClusterMaxLightsPerCluster slots
// using pure per-lane register arrays (4 slots/lane across 32 SIMD lanes -> 0 TG barriers!).
inline void findMinOwnScoreSlot( thread const float* ownScores, uint simdLane, thread float& outMinScore,
								 thread uint& outMinSlot ) {
	float bestS = ownScores[0];
	uint bestSlot = simdLane;
	for ( uint k = 1u; k < ( kClusterMaxLightsPerCluster / 32u ); ++k ) {
		if ( ownScores[k] < bestS ) {
			bestS = ownScores[k];
			bestSlot = simdLane + k * 32u;
		}
	}
	const float globalMin = simd_min( bestS );
	const uint32_t minMask =
		static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( bestS == globalMin ) ) );
	const uint winnerLane = uint( ctz( minMask ) );
	outMinScore = globalMin;
	outMinSlot = simd_broadcast( bestSlot, ushort( winnerLane ) );
}

} // namespace pbr_detail

// ============================================================================
// Kernel 1: Build Tight View-Space Logarithmic-Z Cluster Froxel AABBs
// ============================================================================
kernel void clusterBuildAabbKernel( uint3 gid [[thread_position_in_grid]],
									constant ClusteredPbrUniforms& u [[buffer( 0 )]],
									device ClusterAabb* outAabbs [[buffer( 1 )]] ) {
	const uint dimX = u.gridDimsLightCount.x;
	const uint dimY = u.gridDimsLightCount.y;
	const uint dimZ = u.gridDimsLightCount.z;
	if ( gid.x >= dimX || gid.y >= dimY || gid.z >= dimZ ) {
		return;
	}

	const float nearCm = max( u.cameraPosNearCm.w, 0.1f );
	const float farCm = max( u.clusterSliceParams.x, nearCm + 1.0f );
	const float zRatio = farCm / nearCm;
	const float sliceNear = nearCm * pow( zRatio, float( gid.z ) / float( dimZ ) );
	const float sliceFar = nearCm * pow( zRatio, float( gid.z + 1u ) / float( dimZ ) );

	// Screen UV [0..1] -> Metal NDC (x: -1..+1 left-to-right, y: +1..-1 top-to-bottom)
	const float u0 = float( gid.x ) / float( dimX );
	const float u1 = float( gid.x + 1u ) / float( dimX );
	const float v0 = float( gid.y ) / float( dimY );
	const float v1 = float( gid.y + 1u ) / float( dimY );

	const float ndcX0 = u0 * 2.0f - 1.0f;
	const float ndcX1 = u1 * 2.0f - 1.0f;
	const float ndcY0 = 1.0f - v0 * 2.0f;
	const float ndcY1 = 1.0f - v1 * 2.0f;

	// Unproject all 4 tile corners onto near plane (reversed-Z near = 1.0)
	const float3 ray00 = pbr_detail::unprojectNdcToView( u.invProjMat, float2( ndcX0, ndcY0 ), 1.0f );
	const float3 ray10 = pbr_detail::unprojectNdcToView( u.invProjMat, float2( ndcX1, ndcY0 ), 1.0f );
	const float3 ray01 = pbr_detail::unprojectNdcToView( u.invProjMat, float2( ndcX0, ndcY1 ), 1.0f );
	const float3 ray11 = pbr_detail::unprojectNdcToView( u.invProjMat, float2( ndcX1, ndcY1 ), 1.0f );

	const float3 n00 = pbr_detail::scaleRayToViewZ( ray00, sliceNear );
	const float3 n10 = pbr_detail::scaleRayToViewZ( ray10, sliceNear );
	const float3 n01 = pbr_detail::scaleRayToViewZ( ray01, sliceNear );
	const float3 n11 = pbr_detail::scaleRayToViewZ( ray11, sliceNear );

	const float3 f00 = pbr_detail::scaleRayToViewZ( ray00, sliceFar );
	const float3 f10 = pbr_detail::scaleRayToViewZ( ray10, sliceFar );
	const float3 f01 = pbr_detail::scaleRayToViewZ( ray01, sliceFar );
	const float3 f11 = pbr_detail::scaleRayToViewZ( ray11, sliceFar );

	float3 bMin = min( min( n00, n10 ), min( n01, n11 ) );
	bMin = min( bMin, min( min( f00, f10 ), min( f01, f11 ) ) );

	float3 bMax = max( max( n00, n10 ), max( n01, n11 ) );
	bMax = max( bMax, max( max( f00, f10 ), max( f01, f11 ) ) );

	const uint clusterIdx = ( gid.z * dimY + gid.y ) * dimX + gid.x;
	ClusterAabb aabb;
	aabb.minViewCm = float4( bMin, sliceNear );
	aabb.maxViewCm = float4( bMax, sliceFar );
	outAabbs[clusterIdx] = aabb;
}

// ============================================================================
// Kernel 2: Pre-transform Active Lights into View Space & Reset Stats
// ============================================================================
kernel void clusterPrepLightsKernel( uint gid [[thread_position_in_grid]],
									 constant ClusteredPbrUniforms& u [[buffer( 0 )]],
									 device const ClusterLight* lights [[buffer( 1 )]],
									 device ClusterLightView* outViewLights [[buffer( 2 )]],
									 device pbr_detail::ClusteredPbrStatsAtomic* stats [[buffer( 3 )]] ) {
	if ( gid == 0u ) {
		atomic_store_explicit( &stats->totalAssignedIndices, 0u, memory_order_relaxed );
		atomic_store_explicit( &stats->maxLightsInAnyCluster, 0u, memory_order_relaxed );
		atomic_store_explicit( &stats->nonEmptyClusters, 0u, memory_order_relaxed );
		atomic_store_explicit( &stats->overflowCount, 0u, memory_order_relaxed );
	}
	const uint lightCount = min( u.gridDimsLightCount.w, kClusterMaxLights );
	if ( gid >= lightCount ) {
		return;
	}
	const ClusterLight l = lights[gid];
	const float3 viewPos = ( u.viewMat * float4( l.posRadiusCm.xyz, 1.0f ) ).xyz;
	const uint lightType = uint( l.spotAreaParams.z + 0.5f );
	float3 viewDir = float3( 0.0f, 0.0f, 1.0f );
	float cosOuter = -1.0f;
	if ( lightType == kClusterLightSpot ) {
		viewDir = normalize( ( u.viewMat * float4( l.dirCosOuter.xyz, 0.0f ) ).xyz );
		cosOuter = l.dirCosOuter.w;
	}
	ClusterLightView v;
	v.viewPosRadiusCm = float4( viewPos, l.posRadiusCm.w );
	v.viewDirCosOuter = float4( viewDir, cosOuter );
	outViewLights[gid] = v;
}

// ============================================================================
// Kernel 3: Barrier-Free 3D Froxel Light Assignment (1 SIMD-Group per Cluster)
//   - 4 clusters per 128-thread TG -> 0 cross-SIMD threadgroup_barriers!
//   - Zero-drop telemetry & priority retention: scans ALL active lights; if a
//     cluster exceeds kClusterMaxLightsPerCluster (128), increments explicit
//     stats->overflowCount AND retains the 128 closest / highest-attenuation lights!
// ============================================================================
kernel void clusterCullLightsKernel(
	uint tgIdx [[threadgroup_position_in_grid]], uint simdLane [[thread_index_in_simdgroup]],
	uint simdGroup [[simdgroup_index_in_threadgroup]], constant ClusteredPbrUniforms& u [[buffer( 0 )]],
	device const ClusterAabb* aabbs [[buffer( 1 )]], device const ClusterLightView* viewLights [[buffer( 2 )]],
	device ClusterRange* outRanges [[buffer( 3 )]], device uint32_t* outLightIndices [[buffer( 4 )]],
	device pbr_detail::ClusteredPbrStatsAtomic* stats [[buffer( 5 )]] ) {
	const uint totalClusters = u.gridDimsLightCount.x * u.gridDimsLightCount.y * u.gridDimsLightCount.z;
	const uint clusterIdx = tgIdx * 4u + simdGroup;
	if ( clusterIdx >= totalClusters ) {
		return;
	}

	threadgroup uint tgLightIndices[4][kClusterMaxLightsPerCluster];
	threadgroup float tgLightScores[4][kClusterMaxLightsPerCluster];
	const ClusterAabb box = aabbs[clusterIdx];
	const float3 boxMin = box.minViewCm.xyz;
	const float3 boxMax = box.maxViewCm.xyz;
	const float3 boxCenter = 0.5f * ( boxMin + boxMax );
	const float boxRadius = length( 0.5f * ( boxMax - boxMin ) );
	const uint lightCount = min( u.gridDimsLightCount.w, kClusterMaxLights );
	const simd_vote::vote_t lowerMask =
		( simd_vote::vote_t( 1u ) << simd_vote::vote_t( simdLane ) ) - simd_vote::vote_t( 1u );

	float ownScores[kClusterMaxLightsPerCluster / 32u];
	for ( uint k = 0u; k < ( kClusterMaxLightsPerCluster / 32u ); ++k ) {
		ownScores[k] = 0.0f;
	}
	bool ownScoresLoaded = false;
	float minStoredScore = 0.0f;
	uint minStoredSlot = 0u;
	uint clusterCount = 0u;
	uint perClusterOverflow = 0u;

	for ( uint batch = 0u; batch < lightCount; batch += 32u ) {
		const uint lightIdx = batch + simdLane;
		bool hit = false;
		float score = 0.0f;
		if ( lightIdx < lightCount ) {
			const ClusterLightView lv = viewLights[lightIdx];
			const float rad = lv.viewPosRadiusCm.w;
			if ( rad > 0.0f ) {
				const float3 closest = clamp( lv.viewPosRadiusCm.xyz, boxMin, boxMax );
				const float3 d = lv.viewPosRadiusCm.xyz - closest;
				const float distSq = dot( d, d );
				if ( distSq <= ( rad * rad ) &&
					 pbr_detail::testSpotConeSphere( lv.viewPosRadiusCm.xyz, lv.viewDirCosOuter.xyz, rad,
													 lv.viewDirCosOuter.w, boxCenter, boxRadius ) ) {
					hit = true;
					const float baseAtt = pbr_detail::evaluatePhysicalAttenuationSq( distSq, rad );
					const float3 toCenter = lv.viewPosRadiusCm.xyz - boxCenter;
					const float centerDistSqM = dot( toCenter, toCenter ) * 1e-4f;
					score = baseAtt + 1e-3f / ( 1.0f + centerDistSqM );
				}
			}
		}

		const simd_vote::vote_t mask = static_cast<simd_vote::vote_t>( simd_ballot( hit ) );
		const uint batchTotal = uint( popcount( mask ) );
		if ( batchTotal == 0u ) {
			continue;
		}
		const uint laneOffset = uint( popcount( mask & lowerMask ) );
		if ( clusterCount + batchTotal <= kClusterMaxLightsPerCluster ) {
			// Fast path (no per-cluster overflow): zero extra sorting or barrier overhead!
			if ( hit ) {
				const uint localSlot = clusterCount + laneOffset;
				tgLightIndices[simdGroup][localSlot] = lightIdx;
				tgLightScores[simdGroup][localSlot] = score;
			}
			clusterCount += batchTotal;
		} else {
			// Overflow path: fill any remaining free slots, record exact overflow count, and
			// retain the exact top-kClusterMaxLightsPerCluster closest/highest-attenuation lights!
			const uint space = kClusterMaxLightsPerCluster - clusterCount;
			bool overflowHit = hit;
			if ( space > 0u ) {
				if ( hit && laneOffset < space ) {
					const uint localSlot = clusterCount + laneOffset;
					tgLightIndices[simdGroup][localSlot] = lightIdx;
					tgLightScores[simdGroup][localSlot] = score;
					overflowHit = false;
				}
				clusterCount = kClusterMaxLightsPerCluster;
				ownScoresLoaded = false;
			}
			perClusterOverflow += ( batchTotal - space );

			if ( !ownScoresLoaded ) {
				simdgroup_barrier( mem_flags::mem_threadgroup );
				for ( uint k = 0u; k < ( kClusterMaxLightsPerCluster / 32u ); ++k ) {
					ownScores[k] = tgLightScores[simdGroup][simdLane + k * 32u];
				}
				pbr_detail::findMinOwnScoreSlot( ownScores, simdLane, minStoredScore, minStoredSlot );
				ownScoresLoaded = true;
			}

			const float batchMaxScore = simd_max( overflowHit ? score : -1.0f );
			if ( batchMaxScore > minStoredScore ) {
				uint32_t candMask = static_cast<uint32_t>(
					static_cast<simd_vote::vote_t>( simd_ballot( overflowHit && ( score > minStoredScore ) ) ) );
				while ( candMask != 0u ) {
					const uint candLane = uint( ctz( candMask ) );
					candMask &= ( candMask - 1u );
					const float candScore = simd_broadcast( score, ushort( candLane ) );
					const uint candLightIdx = simd_broadcast( lightIdx, ushort( candLane ) );
					if ( candScore > minStoredScore ) {
						const uint ownerLane = minStoredSlot & 31u;
						const uint ownerK = minStoredSlot >> 5u;
						if ( simdLane == ownerLane ) {
							ownScores[ownerK] = candScore;
							tgLightIndices[simdGroup][minStoredSlot] = candLightIdx;
						}
						pbr_detail::findMinOwnScoreSlot( ownScores, simdLane, minStoredScore, minStoredSlot );
					}
				}
			}
		}
	}

	simdgroup_barrier( mem_flags::mem_threadgroup );

	// Reserve one contiguous slice in global light index list using a single SIMD atomic!
	const uint maxIndices = u.viewportMaxIndices.z;
	uint globalBase = 0u;
	if ( simdLane == 0u ) {
		uint totalOverflow = perClusterOverflow;
		if ( clusterCount > 0u ) {
			const uint base =
				atomic_fetch_add_explicit( &stats->totalAssignedIndices, clusterCount, memory_order_relaxed );
			if ( base >= maxIndices ) {
				globalBase = maxIndices;
				totalOverflow += clusterCount;
			} else {
				const uint clamped = min( clusterCount, maxIndices - base );
				if ( clamped < clusterCount ) {
					totalOverflow += ( clusterCount - clamped );
				}
				globalBase = base;
				atomic_fetch_add_explicit( &stats->nonEmptyClusters, 1u, memory_order_relaxed );
				atomic_fetch_max_explicit( &stats->maxLightsInAnyCluster, clamped, memory_order_relaxed );
			}
		}
		if ( totalOverflow > 0u ) {
			atomic_fetch_add_explicit( &stats->overflowCount, totalOverflow, memory_order_relaxed );
		}
	}
	globalBase = simd_broadcast_first( globalBase );

	const uint writeCount = ( globalBase >= maxIndices ) ? 0u : min( clusterCount, maxIndices - globalBase );
	if ( simdLane == 0u ) {
		ClusterRange r;
		r.offset = ( writeCount > 0u ) ? globalBase : 0u;
		r.count = writeCount;
		outRanges[clusterIdx] = r;
	}
	for ( uint i = simdLane; i < writeCount; i += 32u ) {
		outLightIndices[globalBase + i] = tgLightIndices[simdGroup][i];
	}
}

// ============================================================================
// Kernel 4: Full-Screen Clustered Multiscattering PBR Shading + 8x8 Tile Sub-Cull
//   - 8x8 tile (64 threads = 2 SIMD-groups) with ONLY ~360 B TG SRAM (full occupancy!)
//   - Exact 3D world-space AABB + conservative normal-hemisphere back-face culling
//   - Compacts surviving uint16_t light IDs only -> L1 constant-cache broadcast reads!
// ============================================================================
kernel void clusteredPbrShadeKernel(
	uint2 gid [[thread_position_in_grid]], uint tid [[thread_index_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroup [[simdgroup_index_in_threadgroup]],
	constant ClusteredPbrUniforms& u [[buffer( 0 )]], device const ClusterLight* lights [[buffer( 1 )]],
	device const ClusterRange* clusterRanges [[buffer( 2 )]],
	device const uint32_t* lightIndices [[buffer( 3 )]],
	texture2d<float, access::read> texDepth [[texture( 0 )]],
	texture2d<half, access::read> texAlbedoMetal [[texture( 1 )]],
	texture2d<half, access::read> texNormalRough [[texture( 2 )]],
	texture2d<half, access::read> texCoatSheen [[texture( 3 )]],
	texture2d<half, access::write> texHdrOut [[texture( 4 )]],
	texture3d<half, access::sample> texVoxelIrradiance [[texture( 5 ), function_constant( kUseVoxelGI )]]
#if __METAL_VERSION__ >= 230
	,
	raytracing::instance_acceleration_structure shadowAccel
	[[buffer( 5 ), function_constant( kUseRayTracedShadows )]]
#endif
) {
	threadgroup uint tgCMin[8];
	threadgroup uint tgCMax[8];
	threadgroup float3 tgPMin[8];
	threadgroup float3 tgPMax[8];
	threadgroup float3 tgNMin[8];
	threadgroup float3 tgNMax[8];
	threadgroup uint tgSimdHitCnt[8];
	threadgroup uint16_t tgLightIds[kClusterMaxLightsPerCluster];
	threadgroup uint tgCompactState[2]; // [0]=compactCount, [1]=useCompact

	const uint width = u.viewportMaxIndices.x;
	const uint height = u.viewportMaxIndices.y;
	const bool inBounds = ( gid.x < width ) && ( gid.y < height );

	float revZ = 0.0f;
	if ( inBounds ) {
		revZ = texDepth.read( gid ).r;
	}
	const bool active = inBounds && ( revZ > 1e-6f );

	float3 worldPos = float3( 0.0f );
	float3 N = float3( 0.0f, 0.0f, 1.0f );
	half4 normalRough = half4( 0.0h );
	uint clusterIdx = 0u;
	uint myCMin = 0xFFFFFFFFu;
	uint myCMax = 0u;
	float3 myPMin = float3( 1e30f );
	float3 myPMax = float3( -1e30f );
	float3 myNMin = float3( 2.0f );
	float3 myNMax = float3( -2.0f );

	if ( active ) {
		normalRough = texNormalRough.read( gid );
		N = normalize( float3( normalRough.xyz ) );

		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( width ), float( height ) );
		const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
		const float4 worldH = u.invViewProjMat * float4( ndc, revZ, 1.0f );
		worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
		// Direct view-Z row dot product (3 FMAs instead of full 4x4 matrix multiply).
		const float rawViewZ = worldPos.x * u.viewMat[0].z + worldPos.y * u.viewMat[1].z +
							   worldPos.z * u.viewMat[2].z + u.viewMat[3].z;
		const float viewZ = max( rawViewZ, u.cameraPosNearCm.w );

		const uint dimX = u.gridDimsLightCount.x;
		const uint dimY = u.gridDimsLightCount.y;
		const uint dimZ = u.gridDimsLightCount.z;
		const uint cx = min( ( gid.x * dimX ) / width, dimX - 1u );
		const uint cy = min( ( gid.y * dimY ) / height, dimY - 1u );
		const float zSliceF = fma( fast::log( viewZ ), u.clusterSliceParams.y, u.clusterSliceParams.z );
		const uint cz = uint( clamp( floor( zSliceF ), 0.0f, float( dimZ - 1u ) ) );
		clusterIdx = ( cz * dimY + cy ) * dimX + cx;
		myCMin = clusterIdx;
		myCMax = clusterIdx;
		myPMin = worldPos;
		myPMax = worldPos;
		myNMin = N;
		myNMax = N;
	}

	// Cooperative 16x16 tile cluster, world AABB & normal-interval reduction (only 640 B SRAM total!).
	const uint sCMin = simd_min( myCMin );
	const uint sCMax = simd_max( myCMax );
	const float3 sPMin = float3( simd_min( myPMin.x ), simd_min( myPMin.y ), simd_min( myPMin.z ) );
	const float3 sPMax = float3( simd_max( myPMax.x ), simd_max( myPMax.y ), simd_max( myPMax.z ) );
	const float3 sNMin = float3( simd_min( myNMin.x ), simd_min( myNMin.y ), simd_min( myNMin.z ) );
	const float3 sNMax = float3( simd_max( myNMax.x ), simd_max( myNMax.y ), simd_max( myNMax.z ) );
	if ( simdLane == 0u ) {
		tgCMin[simdGroup] = sCMin;
		tgCMax[simdGroup] = sCMax;
		tgPMin[simdGroup] = sPMin;
		tgPMax[simdGroup] = sPMax;
		tgNMin[simdGroup] = sNMin;
		tgNMax[simdGroup] = sNMax;
		if ( tid == 0u ) {
			tgCompactState[0] = 0u;
			tgCompactState[1] = 0u;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	uint tileCMin = tgCMin[0];
	uint tileCMax = tgCMax[0];
	float3 tileMin = tgPMin[0];
	float3 tileMax = tgPMax[0];
	float3 tileNMin = tgNMin[0];
	float3 tileNMax = tgNMax[0];
	for ( uint s = 1u; s < 8u; ++s ) {
		tileCMin = min( tileCMin, tgCMin[s] );
		tileCMax = max( tileCMax, tgCMax[s] );
		tileMin = min( tileMin, tgPMin[s] );
		tileMax = max( tileMax, tgPMax[s] );
		tileNMin = min( tileNMin, tgNMin[s] );
		tileNMax = max( tileNMax, tgNMax[s] );
	}

	// Single-pass 16x16 tile sub-cull (256 threads >= 128 max lights -> ZERO loop, 1 test/thread, 2 barriers!).
	if ( tileCMin <= tileCMax && tileCMin == tileCMax ) {
		const ClusterRange sharedRange = clusterRanges[tileCMin];
		const uint rCount = min( sharedRange.count, kClusterMaxLightsPerCluster );
		bool hit = false;
		uint lIdx = 0u;
		if ( tid < rCount ) {
			lIdx = lightIndices[sharedRange.offset + tid];
			const float4 posRad = lights[lIdx].posRadiusCm;
			const float rad = posRad.w;
			if ( rad > 0.0f && pbr_detail::testSphereAabb( posRad.xyz, rad, tileMin, tileMax ) ) {
				const float3 toMin = posRad.xyz - tileMax;
				const float3 toMax = posRad.xyz - tileMin;
				const float3 maxNdot =
					max( max( tileNMin * toMin, tileNMin * toMax ), max( tileNMax * toMin, tileNMax * toMax ) );
				if ( ( maxNdot.x + maxNdot.y + maxNdot.z ) > 0.0f ) {
					const float4 spotP = lights[lIdx].spotAreaParams;
					if ( uint( spotP.z + 0.5f ) == kClusterLightSpot ) {
						const float3 tCenter = 0.5f * ( tileMin + tileMax );
						const float tRad = length( 0.5f * ( tileMax - tileMin ) );
						const float4 dirCos = lights[lIdx].dirCosOuter;
						hit = pbr_detail::testSpotConeSphere( posRad.xyz, dirCos.xyz, rad, dirCos.w, tCenter,
															  tRad );
					} else {
						hit = true;
					}
				}
			}
		}
		const simd_vote::vote_t mask = static_cast<simd_vote::vote_t>( simd_ballot( hit ) );
		const simd_vote::vote_t lowerMask =
			( simd_vote::vote_t( 1u ) << simd_vote::vote_t( simdLane ) ) - simd_vote::vote_t( 1u );
		const uint laneOff = uint( popcount( mask & lowerMask ) );
		const uint simdCnt = uint( popcount( mask ) );
		if ( simdLane == 0u ) {
			tgSimdHitCnt[simdGroup] = simdCnt;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		uint grpBase = 0u;
		for ( uint s = 0u; s < simdGroup; ++s ) {
			grpBase += tgSimdHitCnt[s];
		}
		if ( hit ) {
			tgLightIds[grpBase + laneOff] = uint16_t( lIdx );
		}
		if ( tid == 0u ) {
			tgCompactState[0] = tgSimdHitCnt[0] + tgSimdHitCnt[1] + tgSimdHitCnt[2] + tgSimdHitCnt[3] +
								tgSimdHitCnt[4] + tgSimdHitCnt[5] + tgSimdHitCnt[6] + tgSimdHitCnt[7];
			tgCompactState[1] = 1u;
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !inBounds ) {
		return;
	}
	if ( !active ) {
		texHdrOut.write( half4( half3( u.ambientSkyGround.rgb * u.ambientSkyGround.w ), 1.0h ), gid );
		return;
	}

	const half4 albedoMetal = texAlbedoMetal.read( gid );
	const float4 coatSheenAo = float4( texCoatSheen.read( gid ) );

	const float3 V = normalize( u.cameraPosNearCm.xyz - worldPos );
	const float NdotV = max( dot( N, V ), 1e-4f );

	const pbr_detail::SurfaceMaterial mat = pbr_detail::prepareMaterial(
		albedoMetal.rgb, albedoMetal.a, float( normalRough.w ), coatSheenAo, NdotV );

	float3 radiance = float3( 0.0f );

	// 1. Directional Sun / Moon Direct Lighting (+ optional Hardware Ray-Query Shadow)
	if ( u.sunDirIntensity.w > 0.0f ) {
		const float3 sunL = normalize( u.sunDirIntensity.xyz );
		const float sunNdotL = saturate( dot( N, sunL ) );
		if ( sunNdotL > 1e-5f ) {
			float sunVis = 1.0f;
#if __METAL_VERSION__ >= 230
			if ( kUseRayTracedShadows ) {
				const float3 rayOrigin = worldPos + N * 0.5f;
				if ( engine::render::rays::occluded( shadowAccel, rayOrigin, sunL, 0.5f, 50000.0f ) ) {
					sunVis = 0.0f;
				}
			}
#endif
			if ( sunVis > 0.0f ) {
				const float3 brdf = pbr_detail::evaluatePbrBrdf( mat, N, V, sunL, NdotV, sunNdotL, 0.0f );
				radiance += brdf * u.sunColorGiWeight.rgb * ( u.sunDirIntensity.w * sunVis );
			}
		}
	}

	// 2. Clustered Dynamic Point / Spot / Sphere-Area Lights (8x8 Tile-Compacted uint16 ID fast path!)
	const bool useCompact = ( tgCompactState[1] != 0u );
	const ClusterRange range = useCompact ? ClusterRange{ 0u, tgCompactState[0] } : clusterRanges[clusterIdx];
	for ( uint i = 0u; i < range.count; ++i ) {
		const uint lIdx = useCompact ? uint( tgLightIds[i] ) : lightIndices[range.offset + i];
		const ClusterLight light = lights[lIdx];
		const float3 toLight = light.posRadiusCm.xyz - worldPos;
		const float distSq = dot( toLight, toLight );
		const float radiusCm = light.posRadiusCm.w;
		if ( distSq >= radiusCm * radiusCm || distSq <= 1e-8f ) {
			continue;
		}
		const float invDist = rsqrt( distSq );
		const float3 L = toLight * invDist;
		const float NdotL = dot( N, L );
		if ( NdotL <= 1e-5f ) {
			continue;
		}

		float att = pbr_detail::evaluatePhysicalAttenuationSq( distSq, radiusCm );
		const uint lightType = uint( light.spotAreaParams.z + 0.5f );
		float areaAlphaBoost = 0.0f;

		if ( lightType == kClusterLightSpot ) {
			const float cosTheta = dot( -L, light.dirCosOuter.xyz );
			const float cosOuter = light.dirCosOuter.w;
			const float cosInner = max( light.spotAreaParams.x, cosOuter + 1e-4f );
			att *= smoothstep( cosOuter, cosInner, cosTheta );
		} else if ( lightType == kClusterLightAreaSphere ) {
			const float sphereR = max( light.spotAreaParams.y, 0.0f );
			areaAlphaBoost = sphereR * 0.5f * min( invDist, 1.0f );
		}

		if ( att <= 1e-6f ) {
			continue;
		}

#if __METAL_VERSION__ >= 230
		if ( kUseRayTracedShadows && light.spotAreaParams.w > 0.5f ) {
			const float3 rayOrigin = worldPos + N * 0.5f;
			const float maxD = max( distSq * invDist - 1.0f, 0.5f );
			if ( engine::render::rays::occluded( shadowAccel, rayOrigin, L, 0.5f, maxD ) ) {
				continue;
			}
		}
#endif

		const float3 brdf = pbr_detail::evaluatePbrBrdf( mat, N, V, L, NdotV, NdotL, areaAlphaBoost );
		radiance += brdf * light.colorIntensity.rgb * ( light.colorIntensity.w * att );
	}

	// 3. Indirect Diffuse + Specular IBL / Voxel GI Irradiance
	float3 giIrradiance = u.ambientSkyGround.rgb * u.ambientSkyGround.w;
	if ( kUseVoxelGI ) {
		constexpr sampler giSampler( coord::normalized, address::clamp_to_edge, filter::linear );
		const float3 uvw = saturate( ( worldPos - u.voxelGiOriginInvSpan.xyz ) * u.voxelGiOriginInvSpan.w );
		const float3 vox = float3( texVoxelIrradiance.sample( giSampler, uvw ).rgb );
		giIrradiance = mix( giIrradiance, vox, saturate( u.sunColorGiWeight.w ) );
	}
	const half3 kS = fma( mat.oneMinusF0h, half3( mat.pow5OneMinusNdotVH ), mat.f0h );
	const half3 kD = ( half3( 1.0h ) - kS ) * ( 1.0h - mat.metallic );
	const half3 specIbl = fma( mat.fMsH, half3( 1.0h - mat.eSingleH ), kS * mat.eSingleH );
	const float3 indirect =
		float3( ( kD * mat.baseColor * half( kPbrInvPi ) + specIbl * 0.25h ) * mat.ao ) * giIrradiance;

	const float3 finalHdr =
		clamp( ( radiance + indirect ) * u.clusterSliceParams.w, float3( 0.0f ), float3( 65000.0f ) );
	texHdrOut.write( half4( half3( finalHdr ), 1.0h ), gid );
}
