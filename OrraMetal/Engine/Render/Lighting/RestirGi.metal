// ============================================================================
// Spatiotemporal Reservoir Resampling (ReSTIR DI & ReSTIR GI) Compute Kernels
//
// 5-Stage Unbiased Pipeline on Apple M5 Max (2-buffer ping-pong!):
//   1. restirInitialCandidatesKernel : O(1) Vose Alias / Uniform RIS draw (M_init)
//   2. restirVisibilityPassKernel    : Analytic shadow validation (in-place on bufA)
//   3. restirTemporalReuseKernel     : Motion-vector reprojection + M-clamp +
//                                      Unbiased 2-Reservoir MIS (in-place on bufA!)
//   4. restirSpatialReuseKernel      : K-neighbor Unbiased Pairwise MIS (bufA -> bufB)
//   5. restirFinalShadeKernel        : Evaluates f(Y) * R.W to linear HDR RGBA16F
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_RESTIR_GI_H
#include "RestirGi.h"
#endif

#if __METAL_VERSION__ >= 230
#include <metal_raytracing>
#endif

using namespace metal;
using namespace engine::render::lighting;

constant bool kRestirUseHwRtTlas [[function_constant( 0 )]];

namespace restir_detail {

// Fast, high-entropy PCG-32 PRNG (zero correlation across pixels, frames & passes).
struct Rng {
	uint32_t state;

	inline uint32_t nextUint() {
		state = state * 747796405u + 2891336453u;
		const uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
		return ( word >> 22u ) ^ word;
	}

	inline float nextFloat() { return float( nextUint() >> 8u ) * ( 1.0f / 16777216.0f ); }
};

inline Rng makeRng( uint2 pixel, uint32_t frameIdx, uint32_t passId, uint32_t seed ) {
	uint32_t h = pixel.x * 1973u ^ pixel.y * 9277u ^ frameIdx * 26699u ^ passId * 374761393u ^ seed;
	h = ( h ^ ( h >> 16u ) ) * 0x7feb352du;
	h = ( h ^ ( h >> 15u ) ) * 0x846ca68bu;
	h = h ^ ( h >> 16u );
	Rng r;
	r.state = h | 1u;
	return r;
}

inline bool surfaceValid( RestirSurface s ) {
	return s.posViewDistCm.w > 0.0f && restirUnpackAlphaByte( s.albedoRgba8 ) > 0u;
}

inline RestirReservoir emptyReservoir() {
	RestirReservoir r;
	r.sampleId = kRestirInvalidSample;
	r.weightSum = 0.0f;
	r.W = 0.0f;
	r.targetPdf = 0.0f;
	r.mAndFlags = restirPackMFlags( 0u, kRestirResNone );
	r.giPosXyHalf = 0u;
	r.giPosZNormOct = 0u;
	r.giRadianceRgbe = 0u;
	return r;
}

// Weighted Reservoir Sampling update step (Chao / Bitterli 2020 Algorithm 2).
inline bool updateReservoir( thread RestirReservoir& r, uint32_t sampleId, float w, float targetPdf,
							 uint32_t giPosXyHalf, uint32_t giPosZNormOct, uint32_t giRadRgbe,
							 uint32_t sampleFlags, float u ) {
	if ( !( w > 0.0f ) || !isfinite( w ) ) {
		return false;
	}
	r.weightSum += w;
	if ( u * r.weightSum < w ) {
		r.sampleId = sampleId;
		r.targetPdf = targetPdf;
		r.giPosXyHalf = giPosXyHalf;
		r.giPosZNormOct = giPosZNormOct;
		r.giRadianceRgbe = giRadRgbe;
		const uint32_t curM = restirUnpackM( r.mAndFlags );
		r.mAndFlags = restirPackMFlags( curM, sampleFlags | kRestirResValid );
		return true;
	}
	return false;
}

// Pre-unpacked surface terms hoisted outside inner 32-candidate RIS & spatial loops (100% exact parity!).
struct PreppedSurface {
	float3 pos;
	float3 N;
	float3 V;
	float3 diffuseTerm; // (1 - metallic) * albedo / pi
	float3 f0;
	float ndv;
	float a2;
	float oneMinusA2;
	float ndvSqTerm; // ndv * ndv * (1 - a2) + a2
};

inline PreppedSurface prepSurface( RestirSurface surf, float3 cameraPosCm ) {
	PreppedSurface p;
	p.pos = surf.posViewDistCm.xyz;
	p.N = restirUnpackOct32( surf.normalOct32 );
	const float3 toCam = cameraPosCm - p.pos;
	const float camLenSq = dot( toCam, toCam );
	p.V = ( camLenSq > 1e-12f ) ? ( toCam * rsqrt( camLenSq ) ) : p.N;
	const float3 albedo = restirUnpackRgb8( surf.albedoRgba8 );
	const float2 rm = restirUnpackRoughMetal( surf.roughMetal16 );
	const float rough = saturate( rm.x );
	const float metallic = rm.y;
	const float alpha = ::engine::render::microfacet::slope( rough );
	p.a2 = alpha * alpha;
	p.oneMinusA2 = 1.0f - p.a2;
	p.ndv = clamp( dot( p.N, p.V ), 1e-4f, 1.0f );
	p.ndvSqTerm = sqrt( max( p.ndv * p.ndv * p.oneMinusA2 + p.a2, 1e-7f ) );
	p.f0 = mix( float3( 0.04f ), albedo, metallic );
	p.diffuseTerm = ( 1.0f - metallic ) * albedo * kRestirInvPi;
	return p;
}

inline float evalPreppedTargetPdf( PreppedSurface p, RestirLight light ) {
	const float3 toLight = light.posRadiusCm.xyz - p.pos;
	const float distSqCm = dot( toLight, toLight );
	if ( distSqCm < 1e-4f ) {
		return 0.0f;
	}
	const float radiusCm = light.posRadiusCm.w;
	if ( radiusCm > 0.0f && distSqCm >= radiusCm * radiusCm ) {
		return 0.0f;
	}
	const float ndlRaw = dot( p.N, toLight );
	if ( ndlRaw <= 0.0f ) {
		return 0.0f;
	}
	const float invDist = rsqrt( distSqCm );
	const float ndl = ndlRaw * invDist;
	if ( ndl <= 1e-5f ) {
		return 0.0f;
	}
	const float3 L = toLight * invDist;

	float window = 1.0f;
	if ( radiusCm > 0.0f ) {
		const float r2 = distSqCm / ( radiusCm * radiusCm );
		const float w = clamp( 1.0f - r2 * r2, 0.0f, 1.0f );
		window = w * w;
	}

	float spotAtten = 1.0f;
	const uint32_t lType = restirUnpackAlphaByte( light.colorRgba8 );
	if ( lType == kRestirLightSpot ) {
		const float3 spotDir = restirUnpackOct16( light.dirConePacked & 0xFFFFu );
		const float cosOuter = ( float( ( light.dirConePacked >> 16u ) & 0xFFFFu ) / 65535.0f ) * 2.0f - 1.0f;
		const float cosAngle = -dot( spotDir, L );
		if ( cosAngle <= cosOuter ) {
			return 0.0f;
		}
		spotAtten = clamp( ( cosAngle - cosOuter ) / ( 1.0f - cosOuter + 1e-4f ), 0.0f, 1.0f );
		spotAtten *= spotAtten;
	}

	const float distSqM = distSqCm * 1e-4f;
	const float geomAtten = ( window * spotAtten * ndl ) / ( distSqM + 0.01f );

	const float3 hSum = p.V + L;
	const float hLenSq = dot( hSum, hSum );
	const float3 H = ( hLenSq > 1e-10f ) ? ( hSum * rsqrt( hLenSq ) ) : p.N;
	const float ndh = clamp( dot( p.N, H ), 0.0f, 1.0f );
	const float vdh = clamp( dot( p.V, H ), 0.0f, 1.0f );
	const float D = ::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( p.N, H, ndh ), p.a2 );
	const float ggxV = ndl * p.ndvSqTerm;
	const float ggxL = p.ndv * sqrt( max( ndl * ndl * p.oneMinusA2 + p.a2, 1e-7f ) );
	const float Vis = 0.5f / ( ggxV + ggxL + 1e-6f );

	const float omv = 1.0f - vdh;
	const float omv2 = omv * omv;
	const float fPow = omv2 * omv2 * omv;
	const float3 F = p.f0 + ( float3( 1.0f ) - p.f0 ) * fPow;
	const float3 brdf = ( float3( 1.0f ) - F ) * p.diffuseTerm + ( D * Vis ) * F;

	const float3 lightRgb = restirUnpackRgb8( light.colorRgba8 );
	return restirLuminance( brdf * lightRgb ) * ( light.intensity * geomAtten );
}

inline float evalSurfaceTargetPdf( RestirSurface surf, float3 cameraPosCm, RestirLight light ) {
	return evalPreppedTargetPdf( prepSurface( surf, cameraPosCm ), light );
}

inline float evalReservoirSamplePrepped( RestirReservoir srcRes, RestirSurface srcSurf, PreppedSurface dstPrep,
										 device const RestirLight* lights, uint32_t lightCount,
										 thread float3& outTargetPosCm, thread float& outJacobian ) {
	const uint32_t flags = restirUnpackFlags( srcRes.mAndFlags );
	if ( ( flags & kRestirResGiBounce ) != 0u ) {
		const float3 samplePos =
			restirUnpackGiPosCm( srcRes.giPosXyHalf, srcRes.giPosZNormOct, srcSurf.posViewDistCm.xyz );
		const float3 sampleN = restirUnpackGiNormal( srcRes.giPosZNormOct );
		const float3 sampleRad = restirUnpackRgb9e5( srcRes.giRadianceRgbe );
		outTargetPosCm = samplePos;
		outJacobian = restirGiShiftJacobian( srcSurf.posViewDistCm.xyz, dstPrep.pos, samplePos, sampleN );
		if ( outJacobian <= 0.0f ) {
			return 0.0f;
		}
		const float3 dir = samplePos - dstPrep.pos;
		const float lenSq = dot( dir, dir );
		if ( lenSq < 1e-4f ) {
			return 0.0f;
		}
		const float ndl = dot( dstPrep.N, dir ) * rsqrt( lenSq );
		if ( ndl <= 1e-5f ) {
			return 0.0f;
		}
		return restirLuminance( dstPrep.diffuseTerm * sampleRad ) * ndl;
	}
	outJacobian = 1.0f;
	if ( srcRes.sampleId >= lightCount ) {
		outTargetPosCm = float3( 0.0f );
		return 0.0f;
	}
	const RestirLight l = lights[srcRes.sampleId];
	outTargetPosCm = l.posRadiusCm.xyz;
	return evalPreppedTargetPdf( dstPrep, l );
}

inline float evalReservoirSampleAtSurface( RestirReservoir srcRes, RestirSurface srcSurf, RestirSurface dstSurf,
										   float3 cameraPosCm, device const RestirLight* lights,
										   uint32_t lightCount, thread float3& outTargetPosCm,
										   thread float& outJacobian ) {
	return evalReservoirSamplePrepped( srcRes, srcSurf, prepSurface( dstSurf, cameraPosCm ), lights, lightCount,
									   outTargetPosCm, outJacobian );
}

inline bool rayBlockedByBox( float3 ro, float3 rd, float maxT, float3 center, float3 halfExt ) {
	const float3 bMin = center - halfExt;
	const float3 bMax = center + halfExt;
	float tMin = 0.0f;
	float tMax = maxT;
	for ( int a = 0; a < 3; ++a ) {
		const float d = rd[a];
		if ( abs( d ) < 1e-7f ) {
			if ( ro[a] < bMin[a] || ro[a] > bMax[a] ) {
				return false;
			}
		} else {
			const float invD = 1.0f / d;
			float t0 = ( bMin[a] - ro[a] ) * invD;
			float t1 = ( bMax[a] - ro[a] ) * invD;
			if ( t0 > t1 ) {
				const float tmp = t0;
				t0 = t1;
				t1 = tmp;
			}
			tMin = max( tMin, t0 );
			tMax = min( tMax, t1 );
			if ( tMin > tMax ) {
				return false;
			}
		}
	}
	return tMax >= 0.0f && tMin <= maxT;
}

inline bool rayBlockedBySphere( float3 ro, float3 rd, float maxT, float3 center, float radius ) {
	const float3 oc = ro - center;
	const float b = dot( oc, rd );
	const float c = dot( oc, oc ) - radius * radius;
	if ( c <= 0.0f ) {
		return true;
	}
	const float disc = b * b - c;
	if ( disc < 0.0f ) {
		return false;
	}
	const float s = sqrt( disc );
	const float t0 = -b - s;
	if ( t0 >= 0.0f && t0 <= maxT ) {
		return true;
	}
	const float t1 = -b + s;
	return t1 >= 0.0f && t1 <= maxT;
}

inline bool rayBlockedByOccluder( float3 ro, float3 rd, float maxT, RestirOccluder occ ) {
	if ( occ.halfExtentType.w < 0.5f ) {
		return rayBlockedByBox( ro, rd, maxT, occ.centerRadius.xyz, occ.halfExtentType.xyz );
	}
	return rayBlockedBySphere( ro, rd, maxT, occ.centerRadius.xyz, occ.centerRadius.w );
}

inline bool rayOverlapsBvhAabb( float3 ro, float3 invRd, float maxT, float3 bMin, float3 bMax ) {
	const float3 t0 = ( bMin - ro ) * invRd;
	const float3 t1 = ( bMax - ro ) * invRd;
	const float3 lo = min( t0, t1 );
	const float3 hi = max( t0, t1 );
	const float tNear = max( max( lo.x, lo.y ), max( lo.z, 0.0f ) );
	const float tFar = min( min( hi.x, hi.y ), min( hi.z, maxT ) );
	return tNear <= tFar;
}

inline bool prepShadowRay( float3 surfPosCm, float3 surfN, float3 targetPosCm, float biasCm, thread float3& outRo,
						   thread float3& outRd, thread float& outMaxT ) {
	outRo = surfPosCm + surfN * biasCm;
	const float3 seg = targetPosCm - outRo;
	const float dist = length( seg );
	if ( dist <= biasCm * 2.0f ) {
		return false;
	}
	outRd = seg / dist;
	outMaxT = dist - biasCm;
	return true;
}

#if __METAL_VERSION__ >= 230
inline bool rayBlockedByHwTlas( float3 ro, float3 rd, float maxT, uint32_t rayMask,
								raytracing::instance_acceleration_structure hwTlas ) {
	raytracing::intersector<raytracing::triangle_data, raytracing::instancing> inter;
	inter.assume_geometry_type( raytracing::geometry_type::triangle );
	inter.force_opacity( raytracing::forced_opacity::opaque );
	inter.accept_any_intersection( true );
	const raytracing::ray r( ro, rd, 0.0f, maxT );
	const auto hit = inter.intersect( r, hwTlas, rayMask );
	return hit.type != raytracing::intersection_type::none;
}
#endif

// Returns 1.0 if visible (unoccluded), 0.0 if shadowed by any dynamic occluder.
// Traverses flat preorder BVH2 in O(log N) with zero per-ray stack registers; falls back to
// direct scan for tiny occCount <= 4 or empty BVH. Bit-exact equivalence with linear scan.
inline float traceOccludersBvh( float3 ro, float3 rd, float maxT, device const RestirOccluder* occluders,
								uint32_t occCount, device const RestirOccluderBvhNode* bvhNodes,
								uint32_t bvhNodeCount ) {
	if ( occCount == 0u ) {
		return 1.0f;
	}
	if ( bvhNodeCount == 0u || occCount <= 4u ) {
		for ( uint32_t i = 0u; i < occCount; ++i ) {
			if ( rayBlockedByOccluder( ro, rd, maxT, occluders[i] ) ) {
				return 0.0f;
			}
		}
		return 1.0f;
	}

	const float3 invRd = copysign( 1.0f / max( abs( rd ), float3( 1e-24f ) ), rd );
	uint32_t nodeIdx = 0u;
	while ( nodeIdx < bvhNodeCount ) {
		const RestirOccluderBvhNode node = bvhNodes[nodeIdx];
		if ( !rayOverlapsBvhAabb( ro, invRd, maxT, float3( node.minX, node.minY, node.minZ ),
								  float3( node.maxX, node.maxY, node.maxZ ) ) ) {
			nodeIdx = node.missNext;
			continue;
		}
		const uint32_t primCount = node.leafMeta & 0xFFu;
		if ( primCount > 0u ) {
			const uint32_t primFirst = node.leafMeta >> 8u;
			for ( uint32_t k = 0u; k < primCount; ++k ) {
				if ( rayBlockedByOccluder( ro, rd, maxT, occluders[primFirst + k] ) ) {
					return 0.0f;
				}
			}
			nodeIdx = node.missNext;
		} else {
			++nodeIdx;
		}
	}
	return 1.0f;
}

inline bool geometricallySimilarPrepped( float3 na, float da, RestirSurface b, float normalCosThresh,
										 float relDepthThresh ) {
	if ( !surfaceValid( b ) ) {
		return false;
	}
	const float3 nb = restirUnpackOct32( b.normalOct32 );
	if ( dot( na, nb ) < normalCosThresh ) {
		return false;
	}
	const float db = b.posViewDistCm.w;
	if ( abs( da - db ) > relDepthThresh * max( da, 1.0f ) ) {
		return false;
	}
	return true;
}

inline bool geometricallySimilar( RestirSurface a, RestirSurface b, float normalCosThresh,
								  float relDepthThresh ) {
	return geometricallySimilarPrepped( restirUnpackOct32( a.normalOct32 ), a.posViewDistCm.w, b,
										normalCosThresh, relDepthThresh );
}

// O(1) light draw using Vose's Alias Table (when enabled) or uniform draw.
inline uint32_t sampleLightCandidate( constant RestirUniforms& u, device const RestirLight* lights,
									  device const RestirAliasEntry* aliasTable, thread Rng& rng,
									  thread float& outSourcePdf ) {
	const uint32_t nLights = u.dimsAndCounts.z;
	const uint32_t bucket = min( uint32_t( rng.nextFloat() * float( nLights ) ), nLights - 1u );
	if ( ( u.flagsAndSeed.x & kRestirPassUseAliasTable ) != 0u ) {
		const RestirAliasEntry e = aliasTable[bucket];
		const uint32_t picked = ( rng.nextFloat() < e.prob ) ? bucket : e.alias;
		outSourcePdf = max( lights[picked].samplingPower * u.cameraPosCm.w, 1e-12f );
		return picked;
	}
	outSourcePdf = 1.0f / float( nLights );
	return bucket;
}

} // namespace restir_detail

// ============================================================================
// Pass 0 (Optional): Direct GPU G-Buffer Texture -> Packed RestirSurface
// Eliminates per-frame CPU memcpy when feeding StorageModePrivate G-buffers.
// ============================================================================
kernel void restirPackGBufferKernel( constant RestirUniforms& u [[buffer( 0 )]],
									 device RestirSurface* outSurfaces [[buffer( 1 )]],
									 texture2d<float, access::read> texWorldPosDist [[texture( 0 )]],
									 texture2d<half, access::read> texNormalRough [[texture( 1 )]],
									 texture2d<half, access::read> texAlbedoMetal [[texture( 2 )]],
									 texture2d<half, access::read> texMotionPx [[texture( 3 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const uint32_t idx = gid.y * w + gid.x;
	const float4 posDist = texWorldPosDist.read( gid );
	RestirSurface s;
	if ( posDist.w <= 0.0f ) {
		s.posViewDistCm = float4( 0.0f );
		s.normalOct32 = 0u;
		s.albedoRgba8 = 0u;
		s.roughMetal16 = 0u;
		s.motionPx16 = 0u;
		outSurfaces[idx] = s;
		return;
	}
	const float4 nrmRough = float4( texNormalRough.read( gid ) );
	const float4 albMetal = float4( texAlbedoMetal.read( gid ) );
	const float2 motPx = float2( texMotionPx.read( gid ).xy );
	const float nLenSq = dot( nrmRough.xyz, nrmRough.xyz );
	const float3 N = ( nLenSq > 1e-12f ) ? ( nrmRough.xyz * rsqrt( nLenSq ) ) : float3( 0.0f, 0.0f, 1.0f );

	s.posViewDistCm = posDist;
	s.normalOct32 = restirPackOct32( N );
	s.albedoRgba8 = restirPackRgba8( albMetal.x, albMetal.y, albMetal.z, 255u );
	s.roughMetal16 = restirPackRoughMetal( nrmRough.w, albMetal.w );
	s.motionPx16 = restirPackMotionPx( motPx.x, motPx.y );
	outSurfaces[idx] = s;
}

// ============================================================================
// Pass 1: Initial RIS Candidate Generation (M_init candidates -> 1 sample)
// ============================================================================
kernel void restirInitialCandidatesKernel( constant RestirUniforms& u [[buffer( 0 )]],
										   device const RestirSurface* surfaces [[buffer( 1 )]],
										   device const RestirLight* lights [[buffer( 2 )]],
										   device const RestirAliasEntry* aliasTable [[buffer( 3 )]],
										   device RestirReservoir* outRes [[buffer( 4 )]],
										   uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const uint32_t idx = gid.y * w + gid.x;
	const RestirSurface surf = surfaces[idx];
	RestirReservoir r = restir_detail::emptyReservoir();
	const uint32_t nLights = u.dimsAndCounts.z;
	if ( !restir_detail::surfaceValid( surf ) || nLights == 0u ) {
		outRes[idx] = r;
		return;
	}

	const uint32_t mInit = max( u.samplingMeta.x, 1u );
	const restir_detail::PreppedSurface pSurf = restir_detail::prepSurface( surf, u.cameraPosCm.xyz );
	restir_detail::Rng rng = restir_detail::makeRng( gid, u.samplingMeta.w, 1u, u.flagsAndSeed.y );

	for ( uint32_t i = 0u; i < mInit; ++i ) {
		float sourcePdf = 1.0f;
		const uint32_t lightIdx = restir_detail::sampleLightCandidate( u, lights, aliasTable, rng, sourcePdf );
		const float pHat = restir_detail::evalPreppedTargetPdf( pSurf, lights[lightIdx] );
		const float risWeight = ( sourcePdf > 0.0f ) ? ( pHat / sourcePdf ) : 0.0f;
		restir_detail::updateReservoir( r, lightIdx, risWeight, pHat, 0u, 0u, 0u, kRestirResValid,
										rng.nextFloat() );
	}

	const uint32_t flags = restirUnpackFlags( r.mAndFlags );
	// Normalize M_init confidence into 1 "frame-equivalent" unit (Bitterli 2020) while computing exact
	// W = weightSum / (mInit * targetPdf) so temporal M-clamping bounds history in frames cleanly!
	r.mAndFlags = restirPackMFlags( 1u, flags );
	r.W = ( r.targetPdf > 1e-12f ) ? ( r.weightSum / ( float( mInit ) * r.targetPdf ) ) : 0.0f;
	outRes[idx] = r;
}

// ============================================================================
// Pass 2: Visibility Validation Pass (In-Place on bufA, eliminates shadow bias)
// ============================================================================
kernel void restirVisibilityPassKernel( constant RestirUniforms& u [[buffer( 0 )]],
										device const RestirSurface* surfaces [[buffer( 1 )]],
										device const RestirLight* lights [[buffer( 2 )]],
										device const RestirOccluder* occluders [[buffer( 3 )]],
										device RestirReservoir* resBuf [[buffer( 4 )]],
										device const RestirOccluderBvhNode* bvhNodes [[buffer( 5 )]],
#if __METAL_VERSION__ >= 230
										raytracing::instance_acceleration_structure hwTlas
										[[buffer( 6 ), function_constant( kRestirUseHwRtTlas )]],
#endif
										uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
#if __METAL_VERSION__ >= 230
	const bool useHwRt = kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u );
#else
	const bool useHwRt = false;
#endif
	if ( ( u.flagsAndSeed.x & kRestirPassCheckVisibility ) == 0u || ( u.dimsAndCounts.w == 0u && !useHwRt ) ) {
		return;
	}
	const uint32_t idx = gid.y * w + gid.x;
	RestirReservoir r = resBuf[idx];
	if ( r.sampleId == kRestirInvalidSample || r.W <= 0.0f ) {
		return;
	}
	if ( ( restirUnpackFlags( r.mAndFlags ) & kRestirResGiBounce ) != 0u || r.sampleId >= u.dimsAndCounts.z ) {
		return;
	}
	const RestirSurface surf = surfaces[idx];
	if ( !restir_detail::surfaceValid( surf ) ) {
		return;
	}
	const float3 N = restirUnpackOct32( surf.normalOct32 );
	float vis = 1.0f;
	float3 rayRo = float3( 0.0f );
	float3 rayRd = float3( 0.0f );
	float rayMaxT = 0.0f;
	if ( restir_detail::prepShadowRay( surf.posViewDistCm.xyz, N, lights[r.sampleId].posRadiusCm.xyz,
									   u.reuseParams.w, rayRo, rayRd, rayMaxT ) ) {
#if __METAL_VERSION__ >= 230
		if ( kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u ) ) {
			const uint32_t rtMask = ( u.flagsAndSeed.w != 0u ) ? ( u.flagsAndSeed.w & 0xFFu ) : 0xFFu;
			if ( restir_detail::rayBlockedByHwTlas( rayRo, rayRd, rayMaxT, rtMask, hwTlas ) ) {
				vis = 0.0f;
			}
		}
#endif
		if ( vis > 0.5f && u.dimsAndCounts.w > 0u ) {
			vis = restir_detail::traceOccludersBvh( rayRo, rayRd, rayMaxT, occluders, u.dimsAndCounts.w,
													bvhNodes, u.flagsAndSeed.z );
		}
	}
	if ( vis < 0.5f ) {
		// Unbiased shadow rejection: zero W while keeping M intact!
		r.W = 0.0f;
		r.targetPdf = 0.0f;
		r.weightSum = 0.0f;
		r.mAndFlags = restirPackMFlags( restirUnpackM( r.mAndFlags ),
										restirUnpackFlags( r.mAndFlags ) | kRestirResOccluded );
		resBuf[idx] = r;
	}
}

// ============================================================================
// Pass 3: Temporal Reprojection + M-Clamping + Unbiased 2-Reservoir MIS
//         (Updates currResBuf IN-PLACE while reading prevResBuf -> 0 extra VRAM!)
// ============================================================================
kernel void restirTemporalReuseKernel( constant RestirUniforms& u [[buffer( 0 )]],
									   device const RestirSurface* currSurfaces [[buffer( 1 )]],
									   device const RestirSurface* prevSurfaces [[buffer( 2 )]],
									   device const RestirLight* lights [[buffer( 3 )]],
									   device const RestirOccluder* occluders [[buffer( 4 )]],
									   device const RestirReservoir* prevResBuf [[buffer( 5 )]],
									   device RestirReservoir* currResBuf [[buffer( 6 )]],
									   device const RestirOccluderBvhNode* bvhNodes [[buffer( 7 )]],
#if __METAL_VERSION__ >= 230
									   raytracing::instance_acceleration_structure hwTlas
									   [[buffer( 8 ), function_constant( kRestirUseHwRtTlas )]],
#endif
									   uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	if ( ( u.flagsAndSeed.x & ( kRestirPassTemporalReuse | kRestirPassHasHistory ) ) !=
		 ( kRestirPassTemporalReuse | kRestirPassHasHistory ) ) {
		return;
	}

	const uint32_t idx = gid.y * w + gid.x;
	const RestirSurface currSurf = currSurfaces[idx];
	if ( !restir_detail::surfaceValid( currSurf ) ) {
		return;
	}

	const float2 mv = restirUnpackMotionPx( currSurf.motionPx16 );
	if ( !all( isfinite( mv ) ) ) {
		return;
	}
	const int2 prevPx = int2( floor( float2( gid ) - mv + 0.5f ) );
	if ( prevPx.x < 0 || prevPx.y < 0 || prevPx.x >= int32_t( w ) || prevPx.y >= int32_t( h ) ) {
		return;
	}

	const uint32_t prevIdx = uint32_t( prevPx.y ) * w + uint32_t( prevPx.x );
	const RestirSurface prevSurf = prevSurfaces[prevIdx];
	const float3 currN = restirUnpackOct32( currSurf.normalOct32 );
	if ( !restir_detail::geometricallySimilarPrepped( currN, currSurf.posViewDistCm.w, prevSurf,
													  u.reuseParams.y, u.reuseParams.z ) ) {
		return;
	}

	const RestirReservoir rCurr = currResBuf[idx];
	const RestirReservoir rPrev = prevResBuf[prevIdx];
	const uint32_t mCurr = max( restirUnpackM( rCurr.mAndFlags ), 1u );
	const uint32_t mClamp = max( u.samplingMeta.y, 1u );
	const uint32_t mPrev = min( restirUnpackM( rPrev.mAndFlags ), mClamp );
	if ( mPrev == 0u ) {
		return;
	}

#if __METAL_VERSION__ >= 230
	const bool useHwRt = kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u );
#else
	const bool useHwRt = false;
#endif
	const bool checkVis =
		( ( u.flagsAndSeed.x & kRestirPassCheckVisibility ) != 0u ) && ( u.dimsAndCounts.w > 0u || useHwRt );
	const bool unbiasedMis = ( u.flagsAndSeed.x & kRestirPassUnbiasedMis ) != 0u;

	restir_detail::Rng rng = restir_detail::makeRng( gid, u.samplingMeta.w, 3u, u.flagsAndSeed.y );

	RestirReservoir combined = restir_detail::emptyReservoir();

	const uint32_t lightCount = u.dimsAndCounts.z;
	const bool currIsGi = ( restirUnpackFlags( rCurr.mAndFlags ) & kRestirResGiBounce ) != 0u;
	const bool prevIsGi = ( restirUnpackFlags( rPrev.mAndFlags ) & kRestirResGiBounce ) != 0u;

	// 1. Canonical (current frame) reservoir sample y_curr
	if ( rCurr.sampleId != kRestirInvalidSample && rCurr.W > 0.0f && rCurr.targetPdf > 0.0f &&
		 ( currIsGi || rCurr.sampleId < lightCount ) ) {
		float mWeightCurr = float( mCurr ) / float( mCurr + mPrev );
		if ( unbiasedMis ) {
			const restir_detail::PreppedSurface pPrev = restir_detail::prepSurface( prevSurf, u.cameraPosCm.xyz );
			float3 targetPos = float3( 0.0f );
			float jacCurrToPrev = 1.0f;
			float pPrevOfCurr =
				restir_detail::evalReservoirSamplePrepped( rCurr, currSurf, pPrev, lights, lightCount,
														   targetPos, jacCurrToPrev ) *
				jacCurrToPrev;
			if ( checkVis && pPrevOfCurr > 0.0f ) {
				float3 rayRo = float3( 0.0f );
				float3 rayRd = float3( 0.0f );
				float rayMaxT = 0.0f;
				if ( restir_detail::prepShadowRay( pPrev.pos, pPrev.N, targetPos, u.reuseParams.w, rayRo, rayRd,
												   rayMaxT ) ) {
					float vis = 1.0f;
#if __METAL_VERSION__ >= 230
					if ( kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u ) ) {
						const uint32_t rtMask = ( u.flagsAndSeed.w != 0u ) ? ( u.flagsAndSeed.w & 0xFFu ) : 0xFFu;
						if ( restir_detail::rayBlockedByHwTlas( rayRo, rayRd, rayMaxT, rtMask, hwTlas ) ) {
							vis = 0.0f;
						}
					}
#endif
					if ( vis > 0.5f && u.dimsAndCounts.w > 0u ) {
						vis = restir_detail::traceOccludersBvh( rayRo, rayRd, rayMaxT, occluders,
																u.dimsAndCounts.w, bvhNodes, u.flagsAndSeed.z );
					}
					pPrevOfCurr *= vis;
				}
			}
			const float denom = float( mCurr ) * rCurr.targetPdf + float( mPrev ) * pPrevOfCurr;
			mWeightCurr = ( denom > 1e-12f ) ? ( ( float( mCurr ) * rCurr.targetPdf ) / denom ) : 1.0f;
		}
		const float wCurr = mWeightCurr * rCurr.targetPdf * rCurr.W;
		restir_detail::updateReservoir( combined, rCurr.sampleId, wCurr, rCurr.targetPdf, rCurr.giPosXyHalf,
										rCurr.giPosZNormOct, rCurr.giRadianceRgbe,
										restirUnpackFlags( rCurr.mAndFlags ), rng.nextFloat() );
	}

	// 2. Temporal neighbor (previous frame) reservoir sample y_prev
	if ( rPrev.sampleId != kRestirInvalidSample && rPrev.W > 0.0f && rPrev.targetPdf > 0.0f &&
		 ( prevIsGi || rPrev.sampleId < lightCount ) ) {
		const restir_detail::PreppedSurface pCurr = restir_detail::prepSurface( currSurf, u.cameraPosCm.xyz );
		float3 targetPos = float3( 0.0f );
		float jacPrevToCurr = 1.0f;
		float pCurrRaw = restir_detail::evalReservoirSamplePrepped( rPrev, prevSurf, pCurr, lights, lightCount,
																	targetPos, jacPrevToCurr );
		if ( checkVis && pCurrRaw > 0.0f ) {
			float3 rayRo = float3( 0.0f );
			float3 rayRd = float3( 0.0f );
			float rayMaxT = 0.0f;
			if ( restir_detail::prepShadowRay( pCurr.pos, pCurr.N, targetPos, u.reuseParams.w, rayRo, rayRd,
											   rayMaxT ) ) {
				float vis = 1.0f;
#if __METAL_VERSION__ >= 230
				if ( kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u ) ) {
					const uint32_t rtMask = ( u.flagsAndSeed.w != 0u ) ? ( u.flagsAndSeed.w & 0xFFu ) : 0xFFu;
					if ( restir_detail::rayBlockedByHwTlas( rayRo, rayRd, rayMaxT, rtMask, hwTlas ) ) {
						vis = 0.0f;
					}
				}
#endif
				if ( vis > 0.5f && u.dimsAndCounts.w > 0u ) {
					vis = restir_detail::traceOccludersBvh( rayRo, rayRd, rayMaxT, occluders, u.dimsAndCounts.w,
															bvhNodes, u.flagsAndSeed.z );
				}
				pCurrRaw *= vis;
			}
		}
		const float pCurrJacobian = pCurrRaw * jacPrevToCurr;
		if ( pCurrJacobian > 0.0f ) {
			float mWeightPrev = float( mPrev ) / float( mCurr + mPrev );
			if ( unbiasedMis ) {
				const float denom = float( mCurr ) * pCurrJacobian + float( mPrev ) * rPrev.targetPdf;
				mWeightPrev = ( denom > 1e-12f ) ? ( ( float( mPrev ) * rPrev.targetPdf ) / denom ) : 0.0f;
			}
			const float wPrev = mWeightPrev * pCurrJacobian * rPrev.W;
			uint32_t prevGiXy = rPrev.giPosXyHalf;
			uint32_t prevGiZn = rPrev.giPosZNormOct;
			if ( prevIsGi ) {
				restirRepackGiPosRelative( targetPos, currSurf.posViewDistCm.xyz, rPrev.giPosZNormOct, prevGiXy,
										   prevGiZn );
			}
			restir_detail::updateReservoir( combined, rPrev.sampleId, wPrev, pCurrRaw, prevGiXy, prevGiZn,
											rPrev.giRadianceRgbe, restirUnpackFlags( rPrev.mAndFlags ),
											rng.nextFloat() );
		}
	}

	const uint32_t newM = min( mCurr + mPrev, mClamp + 1u );
	combined.mAndFlags = restirPackMFlags( newM, restirUnpackFlags( combined.mAndFlags ) );
	combined.W = ( combined.targetPdf > 1e-12f ) ? ( combined.weightSum / combined.targetPdf ) : 0.0f;
	currResBuf[idx] = combined;
}

// ============================================================================
// Pass 4: Spatial Multi-Neighbor Unbiased Pairwise MIS Reuse (bufA -> bufB)
//
// Implements exact Bitterli 2022 / Lin et al. GRIS Pairwise MIS:
//   m_i(y_i) = (M_i * p_hat_i(y_i)) / (M_c * p_hat_c(y_i) + M_sum * p_hat_i(y_i))
//   m_c(y_c) = sum_i (M_i / M_sum) * (M_c * p_hat_c(y_c)) / (M_c * p_hat_c(y_c) + M_sum * p_hat_i(y_c))
// Partition of unity m_c(y) + sum_i m_i(y) == 1 holds identically -> ZERO BIAS!
// ============================================================================
kernel void restirSpatialReuseKernel( constant RestirUniforms& u [[buffer( 0 )]],
									  device const RestirSurface* surfaces [[buffer( 1 )]],
									  device const RestirLight* lights [[buffer( 2 )]],
									  device const RestirOccluder* occluders [[buffer( 3 )]],
									  device const RestirReservoir* inResBuf [[buffer( 4 )]],
									  device RestirReservoir* outResBuf [[buffer( 5 )]],
									  device const RestirOccluderBvhNode* bvhNodes [[buffer( 6 )]],
#if __METAL_VERSION__ >= 230
									  raytracing::instance_acceleration_structure hwTlas
									  [[buffer( 7 ), function_constant( kRestirUseHwRtTlas )]],
#endif
									  uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const uint32_t idx = gid.y * w + gid.x;
	const RestirReservoir rCanon = inResBuf[idx];

	if ( ( u.flagsAndSeed.x & kRestirPassSpatialReuse ) == 0u || u.samplingMeta.z == 0u ) {
		outResBuf[idx] = rCanon;
		return;
	}

	const RestirSurface surfC = surfaces[idx];
	if ( !restir_detail::surfaceValid( surfC ) ) {
		outResBuf[idx] = rCanon;
		return;
	}

	const uint32_t maxK = min( u.samplingMeta.z, 8u );
	const float radius = max( u.reuseParams.x, 1.0f );
	restir_detail::Rng rng = restir_detail::makeRng( gid, u.samplingMeta.w, 4u, u.flagsAndSeed.y );

	// Unpack canonical normal ONCE before neighbor-similarity gather loop.
	const float3 canonN = restirUnpackOct32( surfC.normalOct32 );
	const float canonDepth = surfC.posViewDistCm.w;

	// Gather up to 8 geometrically similar spatial neighbors first so M_sum is exact!
	uint32_t validIdx[8];
	uint32_t validM[8];
	uint32_t validCount = 0u;
	uint32_t mSumNeighbors = 0u;

	const float baseAngle = rng.nextFloat() * 6.2831853f;
	for ( uint32_t k = 0u; k < maxK; ++k ) {
		const float angle = baseAngle + ( float( k ) + rng.nextFloat() ) * ( 6.2831853f / float( maxK ) );
		const float rad = sqrt( max( rng.nextFloat(), 0.04f ) ) * radius;
		const int2 nPx = int2( gid ) + int2( round( cos( angle ) * rad ), round( sin( angle ) * rad ) );
		if ( nPx.x < 0 || nPx.y < 0 || nPx.x >= int32_t( w ) || nPx.y >= int32_t( h ) ) {
			continue;
		}
		const uint32_t nIdx = uint32_t( nPx.y ) * w + uint32_t( nPx.x );
		if ( nIdx == idx ) {
			continue;
		}
		if ( !restir_detail::geometricallySimilarPrepped( canonN, canonDepth, surfaces[nIdx], u.reuseParams.y,
														  u.reuseParams.z ) ) {
			continue;
		}
		const uint32_t nm = restirUnpackM( inResBuf[nIdx].mAndFlags );
		if ( nm == 0u ) {
			continue;
		}
		validIdx[validCount] = nIdx;
		validM[validCount] = nm;
		mSumNeighbors += nm;
		++validCount;
	}

	if ( validCount == 0u || mSumNeighbors == 0u ) {
		outResBuf[idx] = rCanon;
		return;
	}

	// Hoist canonical center-pixel BRDF prep ONCE outside the spatial neighbor loop (1x instead of up to 8x!).
	const restir_detail::PreppedSurface pCanon = restir_detail::prepSurface( surfC, u.cameraPosCm.xyz );

	const uint32_t mCanon = max( restirUnpackM( rCanon.mAndFlags ), 1u );
	const float fMCanon = float( mCanon );
	const float fMSum = float( mSumNeighbors );
#if __METAL_VERSION__ >= 230
	const bool useHwRt = kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u );
#else
	const bool useHwRt = false;
#endif
	const bool checkVis =
		( ( u.flagsAndSeed.x & kRestirPassCheckVisibility ) != 0u ) && ( u.dimsAndCounts.w > 0u || useHwRt );
	const bool unbiasedMis = ( u.flagsAndSeed.x & kRestirPassUnbiasedMis ) != 0u;

	RestirReservoir combined = restir_detail::emptyReservoir();

	// 1. Stream each valid neighbor i using Pairwise MIS weight m_i (lean register footprint!)
	const uint32_t lightCount = u.dimsAndCounts.z;
	float mWeightCanon = 0.0f;
	const bool canonIsGi = ( restirUnpackFlags( rCanon.mAndFlags ) & kRestirResGiBounce ) != 0u;
	const bool canonHasValidSample =
		( rCanon.sampleId != kRestirInvalidSample && rCanon.W > 0.0f && rCanon.targetPdf > 0.0f &&
		  ( canonIsGi || rCanon.sampleId < lightCount ) );

	for ( uint32_t i = 0u; i < validCount; ++i ) {
		const uint32_t nIdx = validIdx[i];
		const float fMi = float( validM[i] );
		const RestirSurface surfI = surfaces[nIdx];
		const RestirReservoir rI = inResBuf[nIdx];

		// Accumulate neighbor i's contribution to canonical Pairwise MIS weight m_c(y_c)
		if ( canonHasValidSample ) {
			if ( unbiasedMis ) {
				const restir_detail::PreppedSurface pI = restir_detail::prepSurface( surfI, u.cameraPosCm.xyz );
				float3 targetPosC = float3( 0.0f );
				float jacCanonToI = 1.0f;
				float pIOfCanon =
					restir_detail::evalReservoirSamplePrepped( rCanon, surfC, pI, lights, lightCount,
															   targetPosC, jacCanonToI ) *
					jacCanonToI;
				if ( checkVis && pIOfCanon > 0.0f ) {
					float3 rayRo = float3( 0.0f );
					float3 rayRd = float3( 0.0f );
					float rayMaxT = 0.0f;
					if ( restir_detail::prepShadowRay( pI.pos, pI.N, targetPosC, u.reuseParams.w, rayRo, rayRd,
													   rayMaxT ) ) {
						float vis = 1.0f;
#if __METAL_VERSION__ >= 230
						if ( kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u ) ) {
							const uint32_t rtMask =
								( u.flagsAndSeed.w != 0u ) ? ( u.flagsAndSeed.w & 0xFFu ) : 0xFFu;
							if ( restir_detail::rayBlockedByHwTlas( rayRo, rayRd, rayMaxT, rtMask, hwTlas ) ) {
								vis = 0.0f;
							}
						}
#endif
						if ( vis > 0.5f && u.dimsAndCounts.w > 0u ) {
							vis = restir_detail::traceOccludersBvh( rayRo, rayRd, rayMaxT, occluders,
																	u.dimsAndCounts.w, bvhNodes,
																	u.flagsAndSeed.z );
						}
						pIOfCanon *= vis;
					}
				}
				const float denomC = fMCanon * rCanon.targetPdf + fMSum * pIOfCanon;
				const float pairC = ( denomC > 1e-12f ) ? ( ( fMCanon * rCanon.targetPdf ) / denomC ) : 1.0f;
				mWeightCanon += ( fMi / fMSum ) * pairC;
			} else {
				mWeightCanon += ( fMi / fMSum ) * ( fMCanon / ( fMCanon + fMSum ) );
			}
		}

		// Evaluate neighbor i's sample y_i at canonical pixel c using hoisted pCanon (with exact shift Jacobian!)
		const bool nIsGi = ( restirUnpackFlags( rI.mAndFlags ) & kRestirResGiBounce ) != 0u;
		if ( rI.sampleId != kRestirInvalidSample && rI.W > 0.0f && rI.targetPdf > 0.0f &&
			 ( nIsGi || rI.sampleId < lightCount ) ) {
			float3 targetPosI = float3( 0.0f );
			float jacIToCanon = 1.0f;
			float pCanonRaw = restir_detail::evalReservoirSamplePrepped( rI, surfI, pCanon, lights, lightCount,
																		 targetPosI, jacIToCanon );
			if ( checkVis && pCanonRaw > 0.0f ) {
				float3 rayRo = float3( 0.0f );
				float3 rayRd = float3( 0.0f );
				float rayMaxT = 0.0f;
				if ( restir_detail::prepShadowRay( pCanon.pos, pCanon.N, targetPosI, u.reuseParams.w, rayRo,
												   rayRd, rayMaxT ) ) {
					float vis = 1.0f;
#if __METAL_VERSION__ >= 230
					if ( kRestirUseHwRtTlas && ( ( u.flagsAndSeed.x & kRestirPassUseHwRtTlas ) != 0u ) ) {
						const uint32_t rtMask = ( u.flagsAndSeed.w != 0u ) ? ( u.flagsAndSeed.w & 0xFFu ) : 0xFFu;
						if ( restir_detail::rayBlockedByHwTlas( rayRo, rayRd, rayMaxT, rtMask, hwTlas ) ) {
							vis = 0.0f;
						}
					}
#endif
					if ( vis > 0.5f && u.dimsAndCounts.w > 0u ) {
						vis = restir_detail::traceOccludersBvh( rayRo, rayRd, rayMaxT, occluders,
																u.dimsAndCounts.w, bvhNodes, u.flagsAndSeed.z );
					}
					pCanonRaw *= vis;
				}
			}
			const float pCanonJacobian = pCanonRaw * jacIToCanon;
			if ( pCanonJacobian > 0.0f ) {
				float mWeightI = fMi / ( fMCanon + fMSum );
				if ( unbiasedMis ) {
					const float denomI = fMCanon * pCanonJacobian + fMSum * rI.targetPdf;
					mWeightI = ( denomI > 1e-12f ) ? ( ( fMi * rI.targetPdf ) / denomI ) : 0.0f;
				}
				const float wI = mWeightI * pCanonJacobian * rI.W;
				uint32_t nGiXy = rI.giPosXyHalf;
				uint32_t nGiZn = rI.giPosZNormOct;
				if ( nIsGi ) {
					restirRepackGiPosRelative( targetPosI, surfC.posViewDistCm.xyz, rI.giPosZNormOct, nGiXy,
											   nGiZn );
				}
				restir_detail::updateReservoir( combined, rI.sampleId, wI, pCanonRaw, nGiXy, nGiZn,
												rI.giRadianceRgbe, restirUnpackFlags( rI.mAndFlags ),
												rng.nextFloat() );
			}
		}
	}

	// 2. Stream canonical sample y_c with exact Pairwise MIS weight m_c(y_c)
	if ( canonHasValidSample ) {
		const float wCanon = mWeightCanon * rCanon.targetPdf * rCanon.W;
		restir_detail::updateReservoir( combined, rCanon.sampleId, wCanon, rCanon.targetPdf, rCanon.giPosXyHalf,
										rCanon.giPosZNormOct, rCanon.giRadianceRgbe,
										restirUnpackFlags( rCanon.mAndFlags ), rng.nextFloat() );
	}

	const uint32_t mCap = max( u.samplingMeta.y, 1u ) * 2u;
	const uint32_t outM = min( mCanon + mSumNeighbors, mCap );
	combined.mAndFlags = restirPackMFlags( outM, restirUnpackFlags( combined.mAndFlags ) );
	combined.W = ( combined.targetPdf > 1e-12f ) ? ( combined.weightSum / combined.targetPdf ) : 0.0f;
	outResBuf[idx] = combined;
}

// ============================================================================
// Pass 5: Final Unbiased Shading Pass (Evaluates f(Y) * R.W -> HDR RGBA16F)
// ============================================================================
kernel void restirFinalShadeKernel( constant RestirUniforms& u [[buffer( 0 )]],
									device const RestirSurface* surfaces [[buffer( 1 )]],
									device const RestirLight* lights [[buffer( 2 )]],
									device const RestirReservoir* finalResBuf [[buffer( 3 )]],
									texture2d<half, access::write> outHdrTex [[texture( 0 )]],
									uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t w = u.dimsAndCounts.x;
	const uint32_t h = u.dimsAndCounts.y;
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const uint32_t idx = gid.y * w + gid.x;
	const RestirSurface surf = surfaces[idx];
	const RestirReservoir r = finalResBuf[idx];
	float3 radiance = float3( 0.0f );

	if ( restir_detail::surfaceValid( surf ) && r.sampleId != kRestirInvalidSample && r.W > 0.0f ) {
		const float3 pos = surf.posViewDistCm.xyz;
		const float3 N = restirUnpackOct32( surf.normalOct32 );
		const float3 albedo = restirUnpackRgb8( surf.albedoRgba8 );
		const float2 rm = restirUnpackRoughMetal( surf.roughMetal16 );
		const uint32_t rFlags = restirUnpackFlags( r.mAndFlags );
		if ( ( rFlags & kRestirResGiBounce ) != 0u ) {
			const float3 samplePos = restirUnpackGiPosCm( r.giPosXyHalf, r.giPosZNormOct, pos );
			const float3 sampleRad = restirUnpackRgb9e5( r.giRadianceRgbe );
			radiance = restirEvalGiSampleContribution( pos, N, albedo, rm.y, samplePos, sampleRad ) * r.W;
		} else if ( r.sampleId < u.dimsAndCounts.z ) {
			const float3 toCam = u.cameraPosCm.xyz - pos;
			const float camLenSq = dot( toCam, toCam );
			const float3 V = ( camLenSq > 1e-12f ) ? ( toCam * rsqrt( camLenSq ) ) : N;
			const float3 contrib =
				restirEvalLightContribution( pos, N, V, albedo, rm.x, rm.y, lights[r.sampleId] );
			radiance = contrib * r.W;
		}
	}

	outHdrTex.write( half4( float4( clamp( radiance, float3( 0.0f ), float3( 65000.0f ) ), 1.0f ) ), gid );
}
